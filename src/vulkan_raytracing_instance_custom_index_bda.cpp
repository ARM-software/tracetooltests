#include "vulkan_common.h"
#include "vulkan_raytracing_common.h"

#include <array>
#include <cstddef>
#include <cstring>

// glslangValidator -V --target-env vulkan1.2 --vn vulkan_raytracing_instance_custom_index_bda_raygen_spv vulkan_raytracing_instance_custom_index_bda.rgen -o vulkan_raytracing_instance_custom_index_bda.rgen.inc
#include "vulkan_raytracing_instance_custom_index_bda.rgen.inc"
// glslangValidator -V --target-env vulkan1.2 --vn vulkan_raytracing_instance_custom_index_bda_miss_spv vulkan_raytracing_instance_custom_index_bda.rmiss -o vulkan_raytracing_instance_custom_index_bda.rmiss.inc
#include "vulkan_raytracing_instance_custom_index_bda.rmiss.inc"
// glslangValidator -V --target-env vulkan1.2 --vn vulkan_raytracing_instance_custom_index_bda_closesthit_spv vulkan_raytracing_instance_custom_index_bda.rchit -o vulkan_raytracing_instance_custom_index_bda.rchit.inc
#include "vulkan_raytracing_instance_custom_index_bda.rchit.inc"

struct PushConstants
{
	VkDeviceAddress table;
};

struct Resources
{
	std::array<uint32_t, 3> custom_indices{1, 4, 7};
	ray_tracing_common::Context context;
	ray_tracing_common::SimpleAS accel;

	acceleration_structures::Buffer output_buffer;
	acceleration_structures::Buffer address_table;
	acceleration_structures::Buffer sbt_buffer;

	VkDescriptorPool descriptor_pool{VK_NULL_HANDLE};
	VkDescriptorSetLayout descriptor_set_layout{VK_NULL_HANDLE};
	VkDescriptorSet descriptor_set{VK_NULL_HANDLE};
	VkPipelineLayout pipeline_layout{VK_NULL_HANDLE};
	VkPipeline pipeline{VK_NULL_HANDLE};
	VkPipelineShaderStageCreateInfo shader_stages[3]{};
	VkRayTracingShaderGroupCreateInfoKHR shader_groups[3]{};

	VkStridedDeviceAddressRegionKHR raygen_region{};
	VkStridedDeviceAddressRegionKHR miss_region{};
	VkStridedDeviceAddressRegionKHR hit_region{};
	VkStridedDeviceAddressRegionKHR callable_region{};
};

static bool non_arithmetic_indices = false;

static void show_usage()
{
	printf("Use gl_InstanceCustomIndexEXT to select buffer device addresses\n");
	printf("  --non-arithmetic-indices   Use custom indices {1, 4, 6} (default {1, 4, 7})\n");
}

static bool test_cmdopt(int& i, int, char** argv, vulkan_req_t&)
{
	if (strcmp(argv[i], "--non-arithmetic-indices") != 0) return false;
	non_arithmetic_indices = true;
	return true;
}

static void create_bda_buffers(const vulkan_setup_t& vulkan, Resources& resources)
{
	std::array<uint32_t, 3> initial_output{};
	resources.output_buffer = acceleration_structures::prepare_buffer(
		vulkan,
		sizeof(initial_output),
		initial_output.data(),
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

	std::array<VkDeviceAddress, 8> addresses;
	// Poison unused slots so an accidental dereference is likely to fail.
	addresses.fill(0xfeedfacedeadbeefULL);
	std::array<VkDeviceSize, 3> marked_offsets{};
	std::array<VkMarkingTypeARM, 3> marking_types{};
	std::array<VkMarkingSubTypeARM, 3> sub_types{};
	for (size_t i = 0; i < resources.custom_indices.size(); ++i)
	{
		const uint32_t custom_index = resources.custom_indices[i];
		addresses[custom_index] = resources.output_buffer.address.deviceAddress + i * sizeof(uint32_t);
		marked_offsets[i] = custom_index * sizeof(VkDeviceAddress);
		marking_types[i] = VK_MARKING_TYPE_DEVICE_ADDRESS_ARM;
		sub_types[i].deviceAddressType = VK_DEVICE_ADDRESS_TYPE_BUFFER_ARM;
	}

	VkMarkedOffsetsARM markings{VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr};
	markings.count = static_cast<uint32_t>(marked_offsets.size());
	markings.pOffsets = marked_offsets.data();
	markings.pMarkingTypes = marking_types.data();
	markings.pSubTypes = sub_types.data();
	resources.address_table = acceleration_structures::prepare_buffer(
		vulkan,
		sizeof(addresses),
		addresses.data(),
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		vulkan.has_trace_helpers ? &markings : nullptr);
}

static void create_descriptor_set(const vulkan_setup_t& vulkan, Resources& resources)
{
	VkDescriptorSetLayoutBinding binding{};
	binding.binding = 0;
	binding.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	binding.descriptorCount = 1;
	binding.stageFlags = VK_SHADER_STAGE_RAYGEN_BIT_KHR;

	VkDescriptorSetLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, nullptr};
	layout_info.bindingCount = 1;
	layout_info.pBindings = &binding;
	check(vkCreateDescriptorSetLayout(vulkan.device, &layout_info, nullptr, &resources.descriptor_set_layout));

	VkPushConstantRange push_range{};
	push_range.stageFlags = VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
	push_range.offset = 0;
	push_range.size = sizeof(PushConstants);
	VkPipelineLayoutCreateInfo pipeline_layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, nullptr};
	pipeline_layout_info.setLayoutCount = 1;
	pipeline_layout_info.pSetLayouts = &resources.descriptor_set_layout;
	pipeline_layout_info.pushConstantRangeCount = 1;
	pipeline_layout_info.pPushConstantRanges = &push_range;
	check(vkCreatePipelineLayout(vulkan.device, &pipeline_layout_info, nullptr, &resources.pipeline_layout));

	VkDescriptorPoolSize pool_size{};
	pool_size.type = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	pool_size.descriptorCount = 1;
	VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, nullptr};
	pool_info.maxSets = 1;
	pool_info.poolSizeCount = 1;
	pool_info.pPoolSizes = &pool_size;
	check(vkCreateDescriptorPool(vulkan.device, &pool_info, nullptr, &resources.descriptor_pool));

	VkDescriptorSetAllocateInfo alloc_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, nullptr};
	alloc_info.descriptorPool = resources.descriptor_pool;
	alloc_info.descriptorSetCount = 1;
	alloc_info.pSetLayouts = &resources.descriptor_set_layout;
	check(vkAllocateDescriptorSets(vulkan.device, &alloc_info, &resources.descriptor_set));

	VkWriteDescriptorSetAccelerationStructureKHR as_info{
		VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR, nullptr};
	as_info.accelerationStructureCount = 1;
	as_info.pAccelerationStructures = &resources.accel.tlas.handle;
	VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, &as_info};
	write.dstSet = resources.descriptor_set;
	write.dstBinding = 0;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	vkUpdateDescriptorSets(vulkan.device, 1, &write, 0, nullptr);
}

static void create_pipeline(const vulkan_setup_t& vulkan, Resources& resources)
{
	resources.shader_stages[0] = acceleration_structures::prepare_shader_stage_create_info(
		vulkan,
		reinterpret_cast<const uint8_t*>(vulkan_raytracing_instance_custom_index_bda_raygen_spv),
		sizeof(vulkan_raytracing_instance_custom_index_bda_raygen_spv),
		VK_SHADER_STAGE_RAYGEN_BIT_KHR);
	resources.shader_stages[1] = acceleration_structures::prepare_shader_stage_create_info(
		vulkan,
		reinterpret_cast<const uint8_t*>(vulkan_raytracing_instance_custom_index_bda_miss_spv),
		sizeof(vulkan_raytracing_instance_custom_index_bda_miss_spv),
		VK_SHADER_STAGE_MISS_BIT_KHR);
	resources.shader_stages[2] = acceleration_structures::prepare_shader_stage_create_info(
		vulkan,
		reinterpret_cast<const uint8_t*>(vulkan_raytracing_instance_custom_index_bda_closesthit_spv),
		sizeof(vulkan_raytracing_instance_custom_index_bda_closesthit_spv),
		VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR);

	resources.shader_groups[0].sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR;
	resources.shader_groups[0].type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
	resources.shader_groups[0].generalShader = 0;
	resources.shader_groups[0].closestHitShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[0].anyHitShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[0].intersectionShader = VK_SHADER_UNUSED_KHR;

	resources.shader_groups[1].sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR;
	resources.shader_groups[1].type = VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR;
	resources.shader_groups[1].generalShader = 1;
	resources.shader_groups[1].closestHitShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[1].anyHitShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[1].intersectionShader = VK_SHADER_UNUSED_KHR;

	resources.shader_groups[2].sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR;
	resources.shader_groups[2].type = VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR;
	resources.shader_groups[2].generalShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[2].closestHitShader = 2;
	resources.shader_groups[2].anyHitShader = VK_SHADER_UNUSED_KHR;
	resources.shader_groups[2].intersectionShader = VK_SHADER_UNUSED_KHR;

	VkRayTracingPipelineCreateInfoKHR pipeline_info{
		VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR, nullptr};
	pipeline_info.stageCount = 3;
	pipeline_info.pStages = resources.shader_stages;
	pipeline_info.groupCount = 3;
	pipeline_info.pGroups = resources.shader_groups;
	pipeline_info.maxPipelineRayRecursionDepth = 1;
	pipeline_info.layout = resources.pipeline_layout;
	check(resources.context.functions.vkCreateRayTracingPipelinesKHR(
		vulkan.device, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &resources.pipeline));
}

static void create_sbt(const vulkan_setup_t& vulkan, Resources& resources)
{
	const uint32_t handle_size = vulkan.device_ray_tracing_pipeline_properties.shaderGroupHandleSize;
	const uint32_t handle_alignment = vulkan.device_ray_tracing_pipeline_properties.shaderGroupHandleAlignment;
	const uint32_t base_alignment = vulkan.device_ray_tracing_pipeline_properties.shaderGroupBaseAlignment;
	const uint32_t entry_size = static_cast<uint32_t>(aligned_size(handle_size, handle_alignment));
	const uint32_t miss_offset = static_cast<uint32_t>(aligned_size(entry_size, base_alignment));
	const uint32_t hit_offset = static_cast<uint32_t>(aligned_size(miss_offset + entry_size, base_alignment));
	const uint32_t sbt_size = hit_offset + entry_size;

	std::vector<uint8_t> handles(3 * handle_size);
	check(resources.context.functions.vkGetRayTracingShaderGroupHandlesKHR(
		vulkan.device, resources.pipeline, 0, 3, handles.size(), handles.data()));
	resources.sbt_buffer = acceleration_structures::prepare_buffer(
		vulkan,
		sbt_size,
		nullptr,
		VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

	uint8_t* mapped = nullptr;
	check(vkMapMemory(vulkan.device, resources.sbt_buffer.memory, 0, sbt_size, 0,
		reinterpret_cast<void**>(&mapped)));
	memcpy(mapped, handles.data(), handle_size);
	memcpy(mapped + miss_offset, handles.data() + handle_size, handle_size);
	memcpy(mapped + hit_offset, handles.data() + 2 * handle_size, handle_size);
	testFlushMemoryShaderGroupHandles(
		vulkan,
		resources.sbt_buffer.memory,
		0,
		sbt_size,
		{0, miss_offset, hit_offset},
		{
			VK_SHADER_GROUP_SHADER_GENERAL_KHR,
			VK_SHADER_GROUP_SHADER_GENERAL_KHR,
			VK_SHADER_GROUP_SHADER_CLOSEST_HIT_KHR,
		});
	vkUnmapMemory(vulkan.device, resources.sbt_buffer.memory);

	const VkDeviceAddress address = acceleration_structures::get_buffer_device_address(
		vulkan, resources.sbt_buffer.handle);
	resources.raygen_region = {address, entry_size, entry_size};
	resources.miss_region = {address + miss_offset, entry_size, entry_size};
	resources.hit_region = {address + hit_offset, entry_size, entry_size};
}

static void push_table_address(const vulkan_setup_t& vulkan, Resources& resources)
{
	const PushConstants push{resources.address_table.address.deviceAddress};
	if (!vulkan.has_trace_helpers)
	{
		vkCmdPushConstants(resources.context.command_buffer, resources.pipeline_layout,
			VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR, 0, sizeof(push), &push);
		return;
	}

	const VkDeviceSize offset = offsetof(PushConstants, table);
	const VkMarkingTypeARM marking_type = VK_MARKING_TYPE_DEVICE_ADDRESS_ARM;
	VkMarkingSubTypeARM sub_type{};
	sub_type.deviceAddressType = VK_DEVICE_ADDRESS_TYPE_BUFFER_ARM;
	VkMarkedOffsetsARM markings{VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr};
	markings.count = 1;
	markings.pOffsets = &offset;
	markings.pMarkingTypes = &marking_type;
	markings.pSubTypes = &sub_type;
	VkPushConstantsInfoKHR info{VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO_KHR, &markings};
	info.layout = resources.pipeline_layout;
	info.stageFlags = VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR;
	info.offset = 0;
	info.size = sizeof(push);
	info.pValues = &push;
	assert(vulkan.vkCmdPushConstants2);
	vulkan.vkCmdPushConstants2(resources.context.command_buffer, &info);
}

static void trace(const vulkan_setup_t& vulkan, Resources& resources)
{
	VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr};
	check(vkResetCommandBuffer(resources.context.command_buffer, 0));
	check(vkBeginCommandBuffer(resources.context.command_buffer, &begin_info));
	vkCmdBindPipeline(resources.context.command_buffer, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR,
		resources.pipeline);
	vkCmdBindDescriptorSets(resources.context.command_buffer, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR,
		resources.pipeline_layout, 0, 1, &resources.descriptor_set, 0, nullptr);
	push_table_address(vulkan, resources);
	resources.context.functions.vkCmdTraceRaysKHR(
		resources.context.command_buffer,
		&resources.raygen_region,
		&resources.miss_region,
		&resources.hit_region,
		&resources.callable_region,
		static_cast<uint32_t>(resources.custom_indices.size()),
		1,
		1);

	VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr};
	barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
	barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(resources.context.command_buffer,
		VK_PIPELINE_STAGE_RAY_TRACING_SHADER_BIT_KHR,
		VK_PIPELINE_STAGE_HOST_BIT,
		0, 1, &barrier, 0, nullptr, 0, nullptr);
	check(vkEndCommandBuffer(resources.context.command_buffer));

	VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr};
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &resources.context.command_buffer;
	check(vkQueueSubmit(resources.context.queue, 1, &submit, VK_NULL_HANDLE));
	check(vkQueueWaitIdle(resources.context.queue));
}

static int verify(const vulkan_setup_t& vulkan, const Resources& resources)
{
	if (vulkan.vkAssertBuffer)
	{
		uint32_t checksum = 0;
		VkUpdateBufferInfoARM info{VK_STRUCTURE_TYPE_UPDATE_BUFFER_INFO_ARM, nullptr};
		info.dstBuffer = resources.output_buffer.handle;
		info.dstOffset = 0;
		info.dataSize = resources.custom_indices.size() * sizeof(uint32_t);
		check(vulkan.vkAssertBuffer(vulkan.device, &info, &checksum,
			"instance custom indices selected all BDA targets"));
	}

	if (get_env_int("TOOLSTEST_NULL_RUN", 0) != 0) return 0;
	std::array<uint32_t, 3> output{};
	void* mapped = nullptr;
	check(vkMapMemory(vulkan.device, resources.output_buffer.memory, 0, sizeof(output), 0, &mapped));
	memcpy(output.data(), mapped, sizeof(output));
	vkUnmapMemory(vulkan.device, resources.output_buffer.memory);

	for (size_t i = 0; i < resources.custom_indices.size(); ++i)
	{
		const uint32_t expected = 0xc0000000u | resources.custom_indices[i];
		if (output[i] != expected)
		{
			fprintf(stderr, "Output %zu was 0x%08x, expected 0x%08x\n", i, output[i], expected);
			return 1;
		}
	}
	return 0;
}

static void cleanup(const vulkan_setup_t& vulkan, Resources& resources)
{
	vkDestroyPipeline(vulkan.device, resources.pipeline, nullptr);
	vkDestroyPipelineLayout(vulkan.device, resources.pipeline_layout, nullptr);
	vkDestroyDescriptorPool(vulkan.device, resources.descriptor_pool, nullptr);
	vkDestroyDescriptorSetLayout(vulkan.device, resources.descriptor_set_layout, nullptr);
	for (VkPipelineShaderStageCreateInfo& stage : resources.shader_stages)
	{
		vkDestroyShaderModule(vulkan.device, stage.module, nullptr);
	}
	acceleration_structures::destroy_buffer(vulkan, resources.sbt_buffer);
	acceleration_structures::destroy_buffer(vulkan, resources.address_table);
	acceleration_structures::destroy_buffer(vulkan, resources.output_buffer);
	ray_tracing_common::destroy_simple_triangle_as(vulkan, resources.context, resources.accel);
	ray_tracing_common::destroy_context(vulkan, resources.context);
}

int main(int argc, char** argv)
{
	vulkan_req_t reqs;
	VkPhysicalDeviceRayTracingPipelineFeaturesKHR ray_tracing_features{
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR, nullptr};
	VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_features{
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &ray_tracing_features};
	ray_tracing_features.rayTracingPipeline = VK_TRUE;
	acceleration_features.accelerationStructure = VK_TRUE;
	reqs.device_extensions.push_back(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_KHR_SPIRV_1_4_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
	reqs.bufferDeviceAddress = true;
	reqs.reqfeat12.bufferDeviceAddress = VK_TRUE;
	reqs.reqfeat12.descriptorIndexing = VK_TRUE;
	reqs.extension_features = reinterpret_cast<VkBaseInStructure*>(&acceleration_features);
	reqs.apiVersion = VK_API_VERSION_1_2;
	reqs.minApiVersion = VK_API_VERSION_1_2;
	reqs.queues = 1;
	reqs.usage = show_usage;
	reqs.cmdopt = test_cmdopt;

	vulkan_setup_t vulkan = test_init(argc, argv,
		"vulkan_raytracing_instance_custom_index_bda", reqs);
	Resources resources{};
	if (non_arithmetic_indices) resources.custom_indices = {1, 4, 6};
	ray_tracing_common::init_context(vulkan, resources.context);
	create_bda_buffers(vulkan, resources);
	ray_tracing_common::build_simple_triangle_as(vulkan, resources.context, resources.accel,
		std::vector<uint32_t>(resources.custom_indices.begin(), resources.custom_indices.end()));
	create_descriptor_set(vulkan, resources);
	create_pipeline(vulkan, resources);
	create_sbt(vulkan, resources);
	trace(vulkan, resources);
	const int result = verify(vulkan, resources);
	cleanup(vulkan, resources);
	test_done(vulkan);
	return result;
}
