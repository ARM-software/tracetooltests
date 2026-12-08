// The second vertex invocation observes BaseInstance=4, BaseVertex=3, and DrawID=1,
// then uses their sum to load a target address from pointer-table slot 8.
#include "vulkan_common.h"

#include <array>
#include <cstddef>
#include <cstring>

// glslangValidator -V --target-env vulkan1.2 --vn draw_parameters_bda_spirv vulkan_draw_parameters_bda.vert -o vulkan_draw_parameters_bda.inc
#include "vulkan_draw_parameters_bda.inc"

struct PushConstants
{
	VkDeviceAddress table;
};

static bool indirect = false;

static void show_usage()
{
	printf("-I/--indirect          Use an indirect multi-draw (default %d)\n", (int)indirect);
}

static bool test_cmdopt(int& i, int argc, char** argv, vulkan_req_t& reqs)
{
	(void)argc;
	if (!match(argv[i], "-I", "--indirect")) return false;
	indirect = true;
	reqs.reqfeat2.features.multiDrawIndirect = VK_TRUE;
	return true;
}

static bool draw_parameters_supported(VkPhysicalDevice physical_device)
{
	VkPhysicalDeviceMultiDrawFeaturesEXT multi_draw { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTI_DRAW_FEATURES_EXT };
	VkPhysicalDeviceVulkan11Features vulkan_11 { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &multi_draw };
	VkPhysicalDeviceFeatures2 features { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &vulkan_11 };
	vkGetPhysicalDeviceFeatures2(physical_device, &features);

	VkPhysicalDeviceMultiDrawPropertiesEXT multi_draw_properties {
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTI_DRAW_PROPERTIES_EXT };
	VkPhysicalDeviceProperties2 properties { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &multi_draw_properties };
	vkGetPhysicalDeviceProperties2(physical_device, &properties);

	return features.features.vertexPipelineStoresAndAtomics &&
		(!indirect || features.features.multiDrawIndirect) &&
		vulkan_11.shaderDrawParameters &&
		multi_draw.multiDraw && multi_draw_properties.maxMultiDrawCount >= 2;
}

static void push_constants(VkCommandBuffer commands, const vulkan_setup_t& vulkan,
	VkPipelineLayout layout, const PushConstants& push)
{
	if (!vulkan.has_trace_helpers)
	{
		vkCmdPushConstants(commands, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push), &push);
		return;
	}

	const VkDeviceSize offset = offsetof(PushConstants, table);
	const VkMarkingTypeARM marking_type = VK_MARKING_TYPE_DEVICE_ADDRESS_ARM;
	VkMarkingSubTypeARM subtype {};
	subtype.deviceAddressType = VK_DEVICE_ADDRESS_TYPE_BUFFER_ARM;
	VkMarkedOffsetsARM markings { VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr };
	markings.count = 1;
	markings.pOffsets = &offset;
	markings.pMarkingTypes = &marking_type;
	markings.pSubTypes = &subtype;

	assert(vulkan.vkCmdPushConstants2);
	VkPushConstantsInfoKHR push_info { VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO_KHR, &markings };
	push_info.layout = layout;
	push_info.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
	push_info.offset = 0;
	push_info.size = sizeof(push);
	push_info.pValues = &push;
	vulkan.vkCmdPushConstants2(commands, &push_info);
}

static void assert_buffer(const vulkan_setup_t& vulkan,
	const acceleration_structures::Buffer& buffer, const char* comment)
{
	if (!vulkan.vkAssertBuffer) return;

	uint32_t checksum = 0;
	VkUpdateBufferInfoARM assert_info {
		VK_STRUCTURE_TYPE_UPDATE_BUFFER_INFO_ARM,
		nullptr,
		buffer.handle,
		0,
		sizeof(uint32_t),
		nullptr
	};
	check(vulkan.vkAssertBuffer(vulkan.device, &assert_info, &checksum, comment));
}

static bool verify_buffer(const vulkan_setup_t& vulkan,
	const acceleration_structures::Buffer& buffer, uint32_t expected, const char* name)
{
	void* mapped = nullptr;
	check(vkMapMemory(vulkan.device, buffer.memory, 0, sizeof(uint32_t), 0, &mapped));
	uint32_t actual = 0;
	memcpy(&actual, mapped, sizeof(actual));
	vkUnmapMemory(vulkan.device, buffer.memory);
	if (actual == expected) return true;

	fprintf(stderr, "%s was %u, expected %u\n", name, actual, expected);
	return false;
}

int main(int argc, char** argv)
{
	VkPhysicalDeviceMultiDrawFeaturesEXT multi_draw_features {
		VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTI_DRAW_FEATURES_EXT, nullptr, VK_TRUE };
	vulkan_req_t req;
	req.apiVersion = VK_API_VERSION_1_2;
	req.minApiVersion = VK_API_VERSION_1_2;
	req.required_queue_flags = VK_QUEUE_GRAPHICS_BIT;
	req.bufferDeviceAddress = true;
	req.device_extensions.push_back(VK_EXT_MULTI_DRAW_EXTENSION_NAME);
	req.device_extensions.push_back(VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
	req.reqfeat2.features.vertexPipelineStoresAndAtomics = VK_TRUE;
	req.reqfeat11.shaderDrawParameters = VK_TRUE;
	req.extension_features = reinterpret_cast<VkBaseInStructure*>(&multi_draw_features);
	req.physical_device_supported = draw_parameters_supported;
	req.usage = show_usage;
	req.cmdopt = test_cmdopt;
	vulkan_setup_t vulkan = test_init(argc, argv, "vulkan_draw_parameters_bda", req);

	const uint32_t zero = 0;
	auto target = acceleration_structures::prepare_buffer(vulkan, sizeof(zero), &zero,
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	auto first_target = acceleration_structures::prepare_buffer(vulkan, sizeof(zero), &zero,
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	auto decoy = acceleration_structures::prepare_buffer(vulkan, sizeof(zero), &zero,
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

	std::array<VkDeviceAddress, 16> addresses;
	addresses.fill(decoy.address.deviceAddress);
	constexpr uint32_t first_index = 4 + 2 + 0;
	constexpr uint32_t expected_index = 4 + 3 + 1;
	addresses[first_index] = first_target.address.deviceAddress;
	addresses[expected_index] = target.address.deviceAddress;
	const std::array<VkDeviceSize, 2> offsets {
		first_index * sizeof(VkDeviceAddress),
		expected_index * sizeof(VkDeviceAddress)
	};
	const std::array<VkMarkingTypeARM, 2> marking_types {
		VK_MARKING_TYPE_DEVICE_ADDRESS_ARM,
		VK_MARKING_TYPE_DEVICE_ADDRESS_ARM
	};
	std::array<VkMarkingSubTypeARM, 2> subtypes {};
	for (uint32_t i = 0; i < subtypes.size(); ++i)
	{
		subtypes[i].deviceAddressType = VK_DEVICE_ADDRESS_TYPE_BUFFER_ARM;
	}
	VkMarkedOffsetsARM address_markings { VK_STRUCTURE_TYPE_MARKED_OFFSETS_ARM, nullptr };
	address_markings.count = offsets.size();
	address_markings.pOffsets = offsets.data();
	address_markings.pMarkingTypes = marking_types.data();
	address_markings.pSubTypes = subtypes.data();
	auto table = acceleration_structures::prepare_buffer(vulkan, sizeof(addresses), addresses.data(),
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &address_markings);
	acceleration_structures::Buffer indirect_buffer;
	if (indirect)
	{
		const VkDrawIndirectCommand draws[2] = {
			{ 1, 1, 2, 4 },
			{ 1, 1, 3, 4 }
		};
		indirect_buffer = acceleration_structures::prepare_buffer(vulkan, sizeof(draws), draws,
			VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	}
	const PushConstants constants { table.address.deviceAddress };

	VkShaderModuleCreateInfo shader_info { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	shader_info.codeSize = sizeof(draw_parameters_bda_spirv);
	shader_info.pCode = draw_parameters_bda_spirv;
	VkShaderModule shader;
	check(vkCreateShaderModule(vulkan.device, &shader_info, nullptr, &shader));

	VkPushConstantRange push_range { VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(constants) };
	VkPipelineLayoutCreateInfo layout_info { VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	layout_info.pushConstantRangeCount = 1;
	layout_info.pPushConstantRanges = &push_range;
	VkPipelineLayout layout;
	check(vkCreatePipelineLayout(vulkan.device, &layout_info, nullptr, &layout));

	VkSubpassDescription subpass {};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	VkRenderPassCreateInfo render_pass_info { VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO };
	render_pass_info.subpassCount = 1;
	render_pass_info.pSubpasses = &subpass;
	VkRenderPass render_pass;
	check(vkCreateRenderPass(vulkan.device, &render_pass_info, nullptr, &render_pass));

	VkFramebufferCreateInfo framebuffer_info { VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO };
	framebuffer_info.renderPass = render_pass;
	framebuffer_info.width = 1;
	framebuffer_info.height = 1;
	framebuffer_info.layers = 1;
	VkFramebuffer framebuffer;
	check(vkCreateFramebuffer(vulkan.device, &framebuffer_info, nullptr, &framebuffer));

	VkPipelineShaderStageCreateInfo stage { VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO };
	stage.stage = VK_SHADER_STAGE_VERTEX_BIT;
	stage.module = shader;
	stage.pName = "main";
	VkPipelineVertexInputStateCreateInfo vertex_input { VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	VkPipelineInputAssemblyStateCreateInfo assembly { VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
	assembly.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
	VkPipelineRasterizationStateCreateInfo rasterization { VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
	rasterization.rasterizerDiscardEnable = VK_TRUE;
	rasterization.lineWidth = 1.0f;
	VkGraphicsPipelineCreateInfo pipeline_info { VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO };
	pipeline_info.stageCount = 1;
	pipeline_info.pStages = &stage;
	pipeline_info.pVertexInputState = &vertex_input;
	pipeline_info.pInputAssemblyState = &assembly;
	pipeline_info.pRasterizationState = &rasterization;
	pipeline_info.layout = layout;
	pipeline_info.renderPass = render_pass;
	VkPipeline pipeline;
	check(vkCreateGraphicsPipelines(vulkan.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline));

	VkCommandPoolCreateInfo pool_info { VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
	pool_info.queueFamilyIndex = vulkan.queue_family_index;
	VkCommandPool pool;
	check(vkCreateCommandPool(vulkan.device, &pool_info, nullptr, &pool));
	VkCommandBufferAllocateInfo allocate_info { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
	allocate_info.commandPool = pool;
	allocate_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	allocate_info.commandBufferCount = 1;
	VkCommandBuffer commands;
	check(vkAllocateCommandBuffers(vulkan.device, &allocate_info, &commands));

	VkCommandBufferBeginInfo begin_info { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	check(vkBeginCommandBuffer(commands, &begin_info));
	VkRenderPassBeginInfo render_begin { VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO };
	render_begin.renderPass = render_pass;
	render_begin.framebuffer = framebuffer;
	render_begin.renderArea.extent = { 1, 1 };
	vkCmdBeginRenderPass(commands, &render_begin, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
	push_constants(commands, vulkan, layout, constants);
	if (indirect)
	{
		vkCmdDrawIndirect(commands, indirect_buffer.handle, 0, 2, sizeof(VkDrawIndirectCommand));
	}
	else
	{
		const VkMultiDrawInfoEXT draws[2] = { { 2, 1 }, { 3, 1 } };
		PFN_vkCmdDrawMultiEXT draw_multi = reinterpret_cast<PFN_vkCmdDrawMultiEXT>(
			vkGetDeviceProcAddr(vulkan.device, "vkCmdDrawMultiEXT"));
		assert(draw_multi);
		draw_multi(commands, 2, draws, 1, 4, sizeof(VkMultiDrawInfoEXT));
	}
	vkCmdEndRenderPass(commands);

	VkMemoryBarrier host_barrier { VK_STRUCTURE_TYPE_MEMORY_BARRIER };
	host_barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
	host_barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
	vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
		0, 1, &host_barrier, 0, nullptr, 0, nullptr);
	check(vkEndCommandBuffer(commands));

	VkQueue queue;
	vkGetDeviceQueue(vulkan.device, vulkan.queue_family_index, 0, &queue);
	VkSubmitInfo submit { VK_STRUCTURE_TYPE_SUBMIT_INFO };
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &commands;
	check(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
	check(vkQueueWaitIdle(queue));
	assert_buffer(vulkan, first_target, "draw-parameter BDA first target");
	assert_buffer(vulkan, target, "draw-parameter BDA target");
	assert_buffer(vulkan, decoy, "draw-parameter BDA decoy");

	int status = 0;
	if (get_env_int("TOOLSTEST_NULL_RUN", 0) == 0)
	{
		const bool first_target_valid = verify_buffer(vulkan, first_target, first_index, "first target");
		const bool target_valid = verify_buffer(vulkan, target, expected_index, "target");
		const bool decoy_valid = verify_buffer(vulkan, decoy, 0, "decoy");
		if (!first_target_valid || !target_valid || !decoy_valid) status = 1;
	}

	vkDestroyCommandPool(vulkan.device, pool, nullptr);
	vkDestroyPipeline(vulkan.device, pipeline, nullptr);
	vkDestroyFramebuffer(vulkan.device, framebuffer, nullptr);
	vkDestroyRenderPass(vulkan.device, render_pass, nullptr);
	vkDestroyPipelineLayout(vulkan.device, layout, nullptr);
	vkDestroyShaderModule(vulkan.device, shader, nullptr);
	acceleration_structures::destroy_buffer(vulkan, indirect_buffer);
	acceleration_structures::destroy_buffer(vulkan, table);
	acceleration_structures::destroy_buffer(vulkan, decoy);
	acceleration_structures::destroy_buffer(vulkan, first_target);
	acceleration_structures::destroy_buffer(vulkan, target);
	test_done(vulkan);
	return status;
}
