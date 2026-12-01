// Reduced UE-style bindless descriptor heap test.

#include "vulkan_common.h"

#include "vulkan_descriptor_heap_ue_bindless.inc"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

struct buffer
{
	VkBuffer handle = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	VkDeviceAddress address = 0;
	VkDeviceSize size = 0;
	void *mapped = nullptr;
};

struct descriptor_heap_functions
{
	PFN_vkWriteSamplerDescriptorsEXT write_sampler_descriptors = nullptr;
	PFN_vkWriteResourceDescriptorsEXT write_resource_descriptors = nullptr;
	PFN_vkCmdBindSamplerHeapEXT bind_sampler_heap = nullptr;
	PFN_vkCmdBindResourceHeapEXT bind_resource_heap = nullptr;
	PFN_vkCmdPushDataEXT push_data = nullptr;
};

struct push_data
{
	VkDeviceAddress output_address;
	uint8_t padding[92];
	uint32_t input_descriptor_index;
};

static VkDeviceSize align_up(VkDeviceSize value, VkDeviceSize alignment)
{
	if (alignment == 0)
		return value;
	return ((value + alignment - 1) / alignment) * alignment;
}

static VkDeviceAddress align_up_address(VkDeviceAddress value, VkDeviceSize alignment)
{
	if (alignment == 0)
		return value;
	return ((value + alignment - 1) / alignment) * alignment;
}

static buffer create_buffer(const vulkan_setup_t &vulkan, VkDeviceSize size, VkBufferUsageFlags usage, const char *name)
{
	buffer result{};
	result.size = size;

	VkBufferCreateInfo buffer_info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, nullptr};
	buffer_info.size = size;
	buffer_info.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
	buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	VkResult vk_result = vkCreateBuffer(vulkan.device, &buffer_info, nullptr, &result.handle);
	check(vk_result);

	VkMemoryRequirements memory_requirements{};
	vkGetBufferMemoryRequirements(vulkan.device, result.handle, &memory_requirements);
	VkMemoryAllocateFlagsInfo flags_info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, nullptr};
	flags_info.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
	VkMemoryAllocateInfo allocate_info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, &flags_info};
	allocate_info.allocationSize = memory_requirements.size;
	allocate_info.memoryTypeIndex = get_device_memory_type(memory_requirements.memoryTypeBits,
	                                                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	vk_result = vkAllocateMemory(vulkan.device, &allocate_info, nullptr, &result.memory);
	check(vk_result);
	vk_result = vkBindBufferMemory(vulkan.device, result.handle, result.memory, 0);
	check(vk_result);
	vk_result = vkMapMemory(vulkan.device, result.memory, 0, VK_WHOLE_SIZE, 0, &result.mapped);
	check(vk_result);
	assert(result.mapped);

	VkBufferDeviceAddressInfo address_info{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, nullptr};
	address_info.buffer = result.handle;
	result.address = vulkan.vkGetBufferDeviceAddress(vulkan.device, &address_info);
	assert(result.address != 0);
	test_set_name(vulkan, VK_OBJECT_TYPE_BUFFER, (uint64_t)result.handle, name);
	return result;
}

static void destroy_buffer(const vulkan_setup_t &vulkan, buffer &value)
{
	if (value.mapped)
		vkUnmapMemory(vulkan.device, value.memory);
	if (value.handle)
		vkDestroyBuffer(vulkan.device, value.handle, nullptr);
	if (value.memory)
		testFreeMemory(vulkan, value.memory);
}

static descriptor_heap_functions load_descriptor_heap_functions(const vulkan_setup_t &vulkan)
{
	descriptor_heap_functions functions{};
	functions.write_sampler_descriptors =
	    reinterpret_cast<PFN_vkWriteSamplerDescriptorsEXT>(vkGetDeviceProcAddr(vulkan.device, "vkWriteSamplerDescriptorsEXT"));
	functions.write_resource_descriptors =
	    reinterpret_cast<PFN_vkWriteResourceDescriptorsEXT>(vkGetDeviceProcAddr(vulkan.device, "vkWriteResourceDescriptorsEXT"));
	functions.bind_sampler_heap =
	    reinterpret_cast<PFN_vkCmdBindSamplerHeapEXT>(vkGetDeviceProcAddr(vulkan.device, "vkCmdBindSamplerHeapEXT"));
	functions.bind_resource_heap =
	    reinterpret_cast<PFN_vkCmdBindResourceHeapEXT>(vkGetDeviceProcAddr(vulkan.device, "vkCmdBindResourceHeapEXT"));
	functions.push_data = reinterpret_cast<PFN_vkCmdPushDataEXT>(vkGetDeviceProcAddr(vulkan.device, "vkCmdPushDataEXT"));
	assert(functions.write_sampler_descriptors);
	assert(functions.write_resource_descriptors);
	assert(functions.bind_sampler_heap);
	assert(functions.bind_resource_heap);
	assert(functions.push_data);
	return functions;
}

int main(int argc, char **argv)
{
	VkPhysicalDeviceMaintenance5FeaturesKHR maintenance5_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_5_FEATURES_KHR, nullptr,
	                                                              VK_TRUE};
	VkPhysicalDeviceDescriptorIndexingFeatures descriptor_indexing_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES,
	                                                                        &maintenance5_features};
	descriptor_indexing_features.runtimeDescriptorArray = VK_TRUE;
	VkPhysicalDeviceDescriptorHeapFeaturesEXT descriptor_heap_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_FEATURES_EXT,
	                                                                   &descriptor_indexing_features, VK_TRUE, VK_FALSE};
	vulkan_req_t reqs{};
	reqs.apiVersion = VK_API_VERSION_1_3;
	reqs.minApiVersion = VK_API_VERSION_1_3;
	reqs.required_queue_flags = VK_QUEUE_COMPUTE_BIT;
	reqs.bufferDeviceAddress = true;
	reqs.device_extensions.push_back(VK_KHR_MAINTENANCE_5_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME);
	reqs.device_extensions.push_back(VK_EXT_DESCRIPTOR_HEAP_EXTENSION_NAME);
	reqs.extension_features = reinterpret_cast<VkBaseInStructure *>(&descriptor_heap_features);
	vulkan_setup_t vulkan = test_init(argc, argv, "vulkan_descriptor_heap_ue_bindless", reqs);

	descriptor_heap_functions functions = load_descriptor_heap_functions(vulkan);
	VkPhysicalDeviceDescriptorHeapPropertiesEXT heap_properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_HEAP_PROPERTIES_EXT, nullptr};
	VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &heap_properties};
	vkGetPhysicalDeviceProperties2(vulkan.physical, &properties);
	assert(heap_properties.bufferDescriptorSize > 0);
	assert(heap_properties.samplerDescriptorSize > 0);
	assert(heap_properties.bufferDescriptorSize <= UINT32_MAX);

	const uint32_t input_descriptor_index = 1;
	const uint32_t addend_descriptor_index = 2;
	const VkDeviceSize input_descriptor_offset = input_descriptor_index * heap_properties.bufferDescriptorSize;
	const VkDeviceSize addend_descriptor_offset = addend_descriptor_index * heap_properties.bufferDescriptorSize;
	const VkDeviceSize resource_reserved_offset = align_up(3 * heap_properties.bufferDescriptorSize, heap_properties.resourceHeapAlignment);
	const VkDeviceSize resource_heap_size = resource_reserved_offset + heap_properties.minResourceHeapReservedRange;
	assert(resource_heap_size <= heap_properties.maxResourceHeapSize);
	const VkDeviceSize sampler_reserved_offset = align_up(heap_properties.samplerDescriptorSize, heap_properties.samplerHeapAlignment);
	const VkDeviceSize sampler_heap_size = sampler_reserved_offset + heap_properties.minSamplerHeapReservedRange;
	assert(sampler_heap_size <= heap_properties.maxSamplerHeapSize);

	buffer resource_heap = create_buffer(vulkan, resource_heap_size + std::max(heap_properties.resourceHeapAlignment, VkDeviceSize(1)) - 1,
	                                     VK_BUFFER_USAGE_DESCRIPTOR_HEAP_BIT_EXT, "ue_bindless_resource_heap");
	buffer sampler_heap = create_buffer(vulkan, sampler_heap_size + std::max(heap_properties.samplerHeapAlignment, VkDeviceSize(1)) - 1,
	                                    VK_BUFFER_USAGE_DESCRIPTOR_HEAP_BIT_EXT, "ue_bindless_sampler_heap");
	const VkDeviceAddress resource_heap_base = align_up_address(resource_heap.address, heap_properties.resourceHeapAlignment);
	const VkDeviceAddress sampler_heap_base = align_up_address(sampler_heap.address, heap_properties.samplerHeapAlignment);
	const VkDeviceSize resource_heap_map_offset = resource_heap_base - resource_heap.address;
	const VkDeviceSize sampler_heap_map_offset = sampler_heap_base - sampler_heap.address;
	assert(resource_heap_map_offset + resource_heap_size <= resource_heap.size);
	assert(sampler_heap_map_offset + sampler_heap_size <= sampler_heap.size);
	assert(resource_heap_map_offset + addend_descriptor_offset + heap_properties.bufferDescriptorSize <= resource_heap.size);

	buffer input = create_buffer(vulkan, sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "ue_bindless_input");
	buffer addend = create_buffer(vulkan, sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "ue_bindless_addend");
	buffer output = create_buffer(vulkan, sizeof(uint32_t), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, "ue_bindless_output");
	buffer indirect =
	    create_buffer(vulkan, sizeof(VkDispatchIndirectCommand), VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, "ue_bindless_indirect_dispatch");
	*static_cast<uint32_t *>(input.mapped) = 40;
	*static_cast<uint32_t *>(addend.mapped) = 2;
	*static_cast<uint32_t *>(output.mapped) = 0;
	*static_cast<VkDispatchIndirectCommand *>(indirect.mapped) = {1, 1, 1};
	testFlushMemory(vulkan, input.memory, 0, VK_WHOLE_SIZE);
	testFlushMemory(vulkan, addend.memory, 0, VK_WHOLE_SIZE);
	testFlushMemory(vulkan, output.memory, 0, VK_WHOLE_SIZE);
	testFlushMemory(vulkan, indirect.memory, 0, VK_WHOLE_SIZE);

	VkDeviceAddressRangeEXT input_range{input.address, input.size};
	VkResourceDescriptorInfoEXT input_descriptor{VK_STRUCTURE_TYPE_RESOURCE_DESCRIPTOR_INFO_EXT, nullptr};
	input_descriptor.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	input_descriptor.data.pAddressRange = &input_range;
	VkHostAddressRangeEXT resource_descriptor_range{};
	resource_descriptor_range.address = static_cast<uint8_t *>(resource_heap.mapped) + resource_heap_map_offset + input_descriptor_offset;
	resource_descriptor_range.size = static_cast<size_t>(heap_properties.bufferDescriptorSize);
	VkResult result = functions.write_resource_descriptors(vulkan.device, 1, &input_descriptor, &resource_descriptor_range);
	check(result);
	VkDeviceAddressRangeEXT addend_range{addend.address, addend.size};
	VkResourceDescriptorInfoEXT addend_descriptor{VK_STRUCTURE_TYPE_RESOURCE_DESCRIPTOR_INFO_EXT, nullptr};
	addend_descriptor.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	addend_descriptor.data.pAddressRange = &addend_range;
	VkHostAddressRangeEXT addend_descriptor_range{};
	addend_descriptor_range.address = static_cast<uint8_t *>(resource_heap.mapped) + resource_heap_map_offset + addend_descriptor_offset;
	addend_descriptor_range.size = static_cast<size_t>(heap_properties.bufferDescriptorSize);
	result = functions.write_resource_descriptors(vulkan.device, 1, &addend_descriptor, &addend_descriptor_range);
	check(result);

	VkSamplerCreateInfo sampler_info{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO, nullptr};
	sampler_info.magFilter = VK_FILTER_NEAREST;
	sampler_info.minFilter = VK_FILTER_NEAREST;
	sampler_info.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
	sampler_info.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	sampler_info.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	sampler_info.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	sampler_info.maxLod = 1.0f;
	VkHostAddressRangeEXT sampler_descriptor_range{};
	sampler_descriptor_range.address = static_cast<uint8_t *>(sampler_heap.mapped) + sampler_heap_map_offset;
	sampler_descriptor_range.size = static_cast<size_t>(heap_properties.samplerDescriptorSize);
	result = functions.write_sampler_descriptors(vulkan.device, 1, &sampler_info, &sampler_descriptor_range);
	check(result);

	testFlushMemoryDescriptors(vulkan, resource_heap.memory, 0, VK_WHOLE_SIZE,
	                           {resource_heap_map_offset + input_descriptor_offset, resource_heap_map_offset + addend_descriptor_offset},
	                           {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER}, true,
	                           {VK_MARKING_TYPE_DESCRIPTOR_ARM, VK_MARKING_TYPE_DESCRIPTOR_ARM});
	testFlushMemoryDescriptors(vulkan, sampler_heap.memory, 0, VK_WHOLE_SIZE, {sampler_heap_map_offset}, {VK_DESCRIPTOR_TYPE_SAMPLER}, true,
	                           {VK_MARKING_TYPE_DESCRIPTOR_ARM});

	VkShaderModuleCreateInfo shader_info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, nullptr};
	shader_info.codeSize = vulkan_descriptor_heap_ue_bindless_spirv_len;
	shader_info.pCode = reinterpret_cast<const uint32_t *>(vulkan_descriptor_heap_ue_bindless_spirv);
	VkShaderModule shader = VK_NULL_HANDLE;
	result = vkCreateShaderModule(vulkan.device, &shader_info, nullptr, &shader);
	check(result);

	std::array<VkDescriptorSetAndBindingMappingEXT, 3> mappings{};
	mappings[0].sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_AND_BINDING_MAPPING_EXT;
	mappings[0].descriptorSet = 2;
	mappings[0].firstBinding = 0;
	mappings[0].bindingCount = 1;
	mappings[0].resourceMask = VK_SPIRV_RESOURCE_TYPE_READ_WRITE_STORAGE_BUFFER_BIT_EXT;
	mappings[0].source = VK_DESCRIPTOR_MAPPING_SOURCE_PUSH_ADDRESS_EXT;
	mappings[0].sourceData.pushAddressOffset = 32;
	mappings[1].sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_AND_BINDING_MAPPING_EXT;
	mappings[1].descriptorSet = 2;
	mappings[1].firstBinding = 1;
	mappings[1].bindingCount = 1;
	mappings[1].resourceMask = VK_SPIRV_RESOURCE_TYPE_READ_ONLY_STORAGE_BUFFER_BIT_EXT;
	mappings[1].source = VK_DESCRIPTOR_MAPPING_SOURCE_HEAP_WITH_PUSH_INDEX_EXT;
	mappings[1].sourceData.pushIndex.heapOffset = 0;
	mappings[1].sourceData.pushIndex.pushOffset = 100;
	mappings[1].sourceData.pushIndex.heapIndexStride = static_cast<uint32_t>(heap_properties.bufferDescriptorSize);
	mappings[1].sourceData.pushIndex.heapArrayStride = 0;
	mappings[2].sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_AND_BINDING_MAPPING_EXT;
	mappings[2].descriptorSet = 2;
	mappings[2].firstBinding = 2;
	mappings[2].bindingCount = 1;
	mappings[2].resourceMask = VK_SPIRV_RESOURCE_TYPE_READ_ONLY_STORAGE_BUFFER_BIT_EXT;
	mappings[2].source = VK_DESCRIPTOR_MAPPING_SOURCE_HEAP_WITH_CONSTANT_OFFSET_EXT;
	mappings[2].sourceData.constantOffset.heapOffset = static_cast<uint32_t>(addend_descriptor_offset);
	mappings[2].sourceData.constantOffset.heapArrayStride = static_cast<uint32_t>(heap_properties.bufferDescriptorSize);
	VkShaderDescriptorSetAndBindingMappingInfoEXT mapping_info{VK_STRUCTURE_TYPE_SHADER_DESCRIPTOR_SET_AND_BINDING_MAPPING_INFO_EXT,
	                                                           nullptr, static_cast<uint32_t>(mappings.size()), mappings.data()};
	VkPipelineShaderStageCreateInfo stage_info{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, &mapping_info};
	stage_info.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	stage_info.module = shader;
	stage_info.pName = "main";
	VkPipelineCreateFlags2CreateInfo flags_info{VK_STRUCTURE_TYPE_PIPELINE_CREATE_FLAGS_2_CREATE_INFO, nullptr};
	flags_info.flags = VK_PIPELINE_CREATE_2_DESCRIPTOR_HEAP_BIT_EXT;
	VkComputePipelineCreateInfo pipeline_info{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, &flags_info};
	pipeline_info.stage = stage_info;
	pipeline_info.layout = VK_NULL_HANDLE;
	VkPipeline pipeline = VK_NULL_HANDLE;
	result = vkCreateComputePipelines(vulkan.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline);
	check(result);

	VkCommandPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, nullptr};
	pool_info.queueFamilyIndex = vulkan.queue_family_index;
	VkCommandPool command_pool = VK_NULL_HANDLE;
	result = vkCreateCommandPool(vulkan.device, &pool_info, nullptr, &command_pool);
	check(result);
	VkCommandBufferAllocateInfo command_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr};
	command_info.commandPool = command_pool;
	command_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	command_info.commandBufferCount = 1;
	VkCommandBuffer command_buffer = VK_NULL_HANDLE;
	result = vkAllocateCommandBuffers(vulkan.device, &command_info, &command_buffer);
	check(result);
	VkCommandBufferBeginInfo begin_info{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, nullptr};
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	result = vkBeginCommandBuffer(command_buffer, &begin_info);
	check(result);

	VkBindHeapInfoEXT sampler_bind_info{VK_STRUCTURE_TYPE_BIND_HEAP_INFO_EXT, nullptr};
	sampler_bind_info.heapRange = {sampler_heap_base, sampler_heap_size};
	sampler_bind_info.reservedRangeOffset = sampler_reserved_offset;
	sampler_bind_info.reservedRangeSize = heap_properties.minSamplerHeapReservedRange;
	functions.bind_sampler_heap(command_buffer, &sampler_bind_info);
	VkBindHeapInfoEXT resource_bind_info{VK_STRUCTURE_TYPE_BIND_HEAP_INFO_EXT, nullptr};
	resource_bind_info.heapRange = {resource_heap_base, resource_heap_size};
	resource_bind_info.reservedRangeOffset = resource_reserved_offset;
	resource_bind_info.reservedRangeSize = heap_properties.minResourceHeapReservedRange;
	functions.bind_resource_heap(command_buffer, &resource_bind_info);

	VkMarkingTypeARM output_marking_type = VK_MARKING_TYPE_DEVICE_ADDRESS_ARM;
	VkMarkingSubTypeARM output_sub_type{};
	output_sub_type.deviceAddressType = VK_DEVICE_ADDRESS_TYPE_BUFFER_ARM;
	VkDeviceSize output_marked_offset = 0;
	VkMarkedOffsetsARM output_markings{VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr};
	output_markings.count = 1;
	output_markings.pMarkingTypes = &output_marking_type;
	output_markings.pSubTypes = &output_sub_type;
	output_markings.pOffsets = &output_marked_offset;
	VkPushDataInfoEXT output_push_info{VK_STRUCTURE_TYPE_PUSH_DATA_INFO_EXT, vulkan.has_trace_helpers ? &output_markings : nullptr};
	output_push_info.offset = 32;
	output_push_info.data.address = &output.address;
	output_push_info.data.size = sizeof(output.address);
	functions.push_data(command_buffer, &output_push_info);

	VkMarkingTypeARM input_marking_type = VK_MARKING_TYPE_DESCRIPTOR_OFFSET_ARM;
	VkMarkingSubTypeARM input_sub_type{};
	input_sub_type.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	VkDeviceSize input_marked_offset = 0;
	VkMarkedOffsetsARM input_markings{VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr};
	input_markings.count = 1;
	input_markings.pMarkingTypes = &input_marking_type;
	input_markings.pSubTypes = &input_sub_type;
	input_markings.pOffsets = &input_marked_offset;
	VkPushDataInfoEXT input_push_info{VK_STRUCTURE_TYPE_PUSH_DATA_INFO_EXT, vulkan.has_trace_helpers ? &input_markings : nullptr};
	input_push_info.offset = 100;
	input_push_info.data.address = &input_descriptor_index;
	input_push_info.data.size = sizeof(input_descriptor_index);
	functions.push_data(command_buffer, &input_push_info);

	vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
	vkCmdDispatchIndirect(command_buffer, indirect.handle, 0);
	VkMemoryBarrier memory_barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER, nullptr};
	memory_barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
	memory_barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(command_buffer, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &memory_barrier, 0,
	                     nullptr, 0, nullptr);
	result = vkEndCommandBuffer(command_buffer);
	check(result);

	VkQueue queue = VK_NULL_HANDLE;
	vkGetDeviceQueue(vulkan.device, vulkan.queue_family_index, 0, &queue);
	assert(queue);
	bench_start_iteration(vulkan.bench);
	VkSubmitInfo submit_info{VK_STRUCTURE_TYPE_SUBMIT_INFO, nullptr};
	submit_info.commandBufferCount = 1;
	submit_info.pCommandBuffers = &command_buffer;
	result = vkQueueSubmit(queue, 1, &submit_info, VK_NULL_HANDLE);
	check(result);
	result = vkQueueWaitIdle(queue);
	check(result);
	bench_stop_iteration(vulkan.bench);

	if (vulkan.vkAssertBuffer)
	{
		VkUpdateBufferInfoARM assert_info{VK_STRUCTURE_TYPE_UPDATE_BUFFER_INFO_ARM, nullptr};
		assert_info.dstBuffer = output.handle;
		assert_info.dataSize = output.size;
		uint32_t checksum = 0;
		result = vulkan.vkAssertBuffer(vulkan.device, &assert_info, &checksum, "UE bindless output");
		check(result);
	}
	if (get_env_int("TOOLSTEST_NULL_RUN", 0) == 0)
		assert(*static_cast<uint32_t *>(output.mapped) == 42);

	vkDestroyCommandPool(vulkan.device, command_pool, nullptr);
	vkDestroyPipeline(vulkan.device, pipeline, nullptr);
	vkDestroyShaderModule(vulkan.device, shader, nullptr);
	destroy_buffer(vulkan, output);
	destroy_buffer(vulkan, input);
	destroy_buffer(vulkan, indirect);
	destroy_buffer(vulkan, addend);
	destroy_buffer(vulkan, sampler_heap);
	destroy_buffer(vulkan, resource_heap);
	test_done(vulkan);
	return 0;
}
