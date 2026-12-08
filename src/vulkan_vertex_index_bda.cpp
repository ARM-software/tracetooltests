// With a raw Lavatube capture, lava-tool -S currently requires full dispatch
// for the vertex shader's gl_VertexIndex-dependent address store.
#include "vulkan_common.h"

#include <cstddef>
#include <cstring>

// glslangValidator -V --target-env vulkan1.2 --vn vertex_index_bda_spirv vulkan_vertex_index_bda.vert -o vulkan_vertex_index_bda.inc
#include "vulkan_vertex_index_bda.inc"

struct PushConstants
{
	VkDeviceAddress table;
	uint64_t value;
};

static bool indirect = false;

static void show_usage()
{
	printf("-I/--indirect          Use an indirect draw (default %d)\n", (int)indirect);
}

static bool test_cmdopt(int& i, int argc, char** argv, vulkan_req_t& reqs)
{
	(void)argc;
	(void)reqs;
	if (!match(argv[i], "-I", "--indirect")) return false;
	indirect = true;
	return true;
}

static bool vertex_address_store_supported(VkPhysicalDevice physical_device)
{
	VkPhysicalDeviceFeatures features;
	vkGetPhysicalDeviceFeatures(physical_device, &features);
	return features.vertexPipelineStoresAndAtomics && features.shaderInt64;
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

int main(int argc, char** argv)
{
	vulkan_req_t req;
	req.apiVersion = VK_API_VERSION_1_2;
	req.minApiVersion = VK_API_VERSION_1_2;
	req.required_queue_flags = VK_QUEUE_GRAPHICS_BIT;
	req.bufferDeviceAddress = true;
	req.device_extensions.push_back(VK_KHR_MAINTENANCE_6_EXTENSION_NAME);
	req.reqfeat2.features.vertexPipelineStoresAndAtomics = VK_TRUE;
	req.reqfeat2.features.shaderInt64 = VK_TRUE;
	req.physical_device_supported = vertex_address_store_supported;
	req.usage = show_usage;
	req.cmdopt = test_cmdopt;
	vulkan_setup_t vulkan = test_init(argc, argv, "vulkan_vertex_index_bda", req);

	VkDeviceAddress addresses[2] = {};
	auto table = acceleration_structures::prepare_buffer(vulkan, sizeof(addresses), addresses,
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	acceleration_structures::Buffer indirect_buffer;
	if (indirect)
	{
		const VkDrawIndirectCommand draw { 2, 1, 0, 0 };
		indirect_buffer = acceleration_structures::prepare_buffer(vulkan, sizeof(draw), &draw,
			VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	}
	const VkDeviceAddress address = table.address.deviceAddress;
	const PushConstants constants { address, 0x123456789abcdef0ull };

	VkShaderModuleCreateInfo shader_info { VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	shader_info.codeSize = sizeof(vertex_index_bda_spirv);
	shader_info.pCode = vertex_index_bda_spirv;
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
		vkCmdDrawIndirect(commands, indirect_buffer.handle, 0, 1, sizeof(VkDrawIndirectCommand));
	}
	else
	{
		vkCmdDraw(commands, 2, 1, 0, 0);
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
	if (vulkan.vkAssertBuffer)
	{
		uint32_t checksum = 0;
		VkUpdateBufferInfoARM assert_info {
			VK_STRUCTURE_TYPE_UPDATE_BUFFER_INFO_ARM,
			nullptr,
			table.handle,
			0,
			sizeof(addresses),
			nullptr
		};
		check(vulkan.vkAssertBuffer(vulkan.device, &assert_info, &checksum,
			"vertex-indexed device address store"));
	}

	int status = 0;
	if (get_env_int("TOOLSTEST_NULL_RUN", 0) == 0)
	{
		void* mapped = nullptr;
		check(vkMapMemory(vulkan.device, table.memory, 0, sizeof(addresses), 0, &mapped));
		memcpy(addresses, mapped, sizeof(addresses));
		vkUnmapMemory(vulkan.device, table.memory);
		if (addresses[0] != constants.value || addresses[1] != constants.value)
		{
			fprintf(stderr, "Expected both vertices to write the push-constant value\n");
			status = 1;
		}
	}

	vkDestroyCommandPool(vulkan.device, pool, nullptr);
	vkDestroyPipeline(vulkan.device, pipeline, nullptr);
	vkDestroyFramebuffer(vulkan.device, framebuffer, nullptr);
	vkDestroyRenderPass(vulkan.device, render_pass, nullptr);
	vkDestroyPipelineLayout(vulkan.device, layout, nullptr);
	vkDestroyShaderModule(vulkan.device, shader, nullptr);
	acceleration_structures::destroy_buffer(vulkan, indirect_buffer);
	acceleration_structures::destroy_buffer(vulkan, table);
	test_done(vulkan);
	return status;
}
