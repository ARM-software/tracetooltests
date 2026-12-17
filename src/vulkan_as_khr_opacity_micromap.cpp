#include "vulkan_raytracing_common.h"

using acceleration_structures::BackedAccelerationStructure;
using acceleration_structures::Buffer;
using ray_tracing_common::Context;

static vulkan_req_t requirements{};

static void show_usage()
{
	printf("-mbf/--micromap-build-frame       End a frame after building the source opacity micromap\n");
	printf("-mcf/--micromap-compaction-frame  End a frame after compacting the micromap and releasing the source\n");
	printf("-bbf/--blas-build-frame           End a frame after building the BLAS with the compacted micromap\n");
	printf("-tbf/--tlas-build-frame           Build a TLAS referencing that BLAS and end a frame after the TLAS build\n");
}

static bool parse_option(int& i, int argc, char** argv, vulkan_req_t& reqs)
{
	if (match(argv[i], "-mbf", "--micromap-build-frame")) reqs.options["micromap-build-frame"] = true;
	else if (match(argv[i], "-mcf", "--micromap-compaction-frame")) reqs.options["micromap-compaction-frame"] = true;
	else if (match(argv[i], "-bbf", "--blas-build-frame")) reqs.options["blas-build-frame"] = true;
	else if (match(argv[i], "-tbf", "--tlas-build-frame")) reqs.options["tlas-build-frame"] = true;
	else return false;
	if (!reqs.options.contains("frame_boundary")) enable_frame_boundary(reqs);
	return true;
}

struct MicromapFeatures
{
	VkPhysicalDeviceOpacityMicromapFeaturesKHR opacity{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_FEATURES_KHR};
	VkPhysicalDeviceDeviceAddressCommandsFeaturesKHR address{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEVICE_ADDRESS_COMMANDS_FEATURES_KHR, &opacity};
	VkPhysicalDeviceAccelerationStructureFeaturesKHR accel{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &address};
};

static bool micromap_supported(VkPhysicalDevice physical)
{
	// Both command-line flags and benchmark settings can add this feature before device selection.
	auto* frame = static_cast<VkPhysicalDeviceFrameBoundaryFeaturesEXT*>(
		find_extension(requirements.extension_features, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAME_BOUNDARY_FEATURES_EXT));
	if (frame) frame->frameBoundary = VK_TRUE;

	MicromapFeatures supported;
	VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &supported.accel};
	vkGetPhysicalDeviceFeatures2(physical, &features);
	if (supported.opacity.micromap && supported.address.deviceAddressCommands && supported.accel.accelerationStructure) return true;
	printf("KHR opacity micromaps with device-address acceleration structures are required\n");
	return false;
}

static Buffer upload_input(const vulkan_setup_t& vulkan, const void* data, VkDeviceSize size, VkDeviceSize alignment,
	VkDeviceAddress& address, VkDeviceSize blas_reference_offset = VK_WHOLE_SIZE)
{
	Buffer buffer = acceleration_structures::prepare_buffer(vulkan, size + alignment - 1, nullptr,
		VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
	address = aligned_size(buffer.address.deviceAddress, alignment);
	const VkDeviceSize offset = address - buffer.address.deviceAddress;
	void* mapped;
	VkResult result = vkMapMemory(vulkan.device, buffer.memory, 0, VK_WHOLE_SIZE, 0, &mapped);
	check(result);
	memcpy(static_cast<uint8_t*>(mapped) + offset, data, size);
	if (blas_reference_offset != VK_WHOLE_SIZE)
		testFlushMemoryDeviceAddresses(vulkan, buffer.memory, 0, VK_WHOLE_SIZE, {offset + blas_reference_offset},
			VK_DEVICE_ADDRESS_TYPE_ACCELERATION_STRUCTURE_ARM, vulkan.has_explicit_host_updates);
	else if (vulkan.has_explicit_host_updates)
		testFlushMemory(vulkan, buffer.memory, 0, VK_WHOLE_SIZE, true);
	vkUnmapMemory(vulkan.device, buffer.memory);
	return buffer;
}

static BackedAccelerationStructure create_structure(const vulkan_setup_t& vulkan, PFN_vkCreateAccelerationStructure2KHR create,
	VkAccelerationStructureTypeKHR type, VkDeviceSize size, const char* name)
{
	BackedAccelerationStructure object{};
	object.storage = acceleration_structures::prepare_buffer(vulkan, size + 255, nullptr,
		VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VkAccelerationStructureCreateInfo2KHR info{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_2_KHR};
	info.type = type;
	info.addressRange = {aligned_size(object.storage.address.deviceAddress, 256), size};
	VkResult result = create(vulkan.device, &info, nullptr, &object.as.handle);
	check(result);
	test_set_name(vulkan, VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR, (uint64_t)object.as.handle, name);
	return object;
}

static BackedAccelerationStructure record_build(const vulkan_setup_t& vulkan, const Context& ctx, PFN_vkCreateAccelerationStructure2KHR create,
	VkAccelerationStructureTypeKHR type, const VkAccelerationStructureGeometryKHR& geometry,
	VkDeviceSize scratch_alignment, Buffer& scratch, const char* name)
{
	const bool micromap = type == VK_ACCELERATION_STRUCTURE_TYPE_OPACITY_MICROMAP_KHR;
	VkAccelerationStructureBuildGeometryInfoKHR build{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
	build.type = type;
	build.flags = micromap ? VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_COMPACTION_BIT_KHR : 0;
	build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	build.geometryCount = 1;
	build.pGeometries = &geometry;
	const VkAccelerationStructureBuildRangeInfoKHR single_primitive{1};
	const VkAccelerationStructureBuildRangeInfoKHR* range = micromap ? nullptr : &single_primitive;
	VkAccelerationStructureBuildSizesInfoKHR sizes{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
	ctx.functions.vkGetAccelerationStructureBuildSizesKHR(vulkan.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
		&build, range ? &range->primitiveCount : nullptr, &sizes);
	auto object = create_structure(vulkan, create, build.type, sizes.accelerationStructureSize, name);
	if (sizes.buildScratchSize)
	{
		scratch = acceleration_structures::prepare_buffer(vulkan, sizes.buildScratchSize + scratch_alignment - 1, nullptr,
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
		build.scratchData.deviceAddress = aligned_size(scratch.address.deviceAddress, scratch_alignment);
	}
	build.dstAccelerationStructure = object.as.handle;
	ctx.functions.vkCmdBuildAccelerationStructuresKHR(ctx.command_buffer, 1, &build, &range);
	return object;
}

static void build_read_barrier(VkCommandBuffer cmd)
{
	VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
	barrier.srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
	barrier.dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;
	vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
		0, 1, &barrier, 0, nullptr, 0, nullptr);
}

static void submit_and_wait(const Context& ctx)
{
	VkResult result = vkEndCommandBuffer(ctx.command_buffer);
	check(result);
	VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
	submit.commandBufferCount = 1;
	submit.pCommandBuffers = &ctx.command_buffer;
	result = vkQueueSubmit(ctx.queue, 1, &submit, VK_NULL_HANDLE);
	check(result);
	result = vkQueueWaitIdle(ctx.queue);
	check(result);
}

static void end_frame(VkQueue queue, uint64_t frame_id)
{
	VkFrameBoundaryEXT frame{VK_STRUCTURE_TYPE_FRAME_BOUNDARY_EXT};
	frame.flags = VK_FRAME_BOUNDARY_FRAME_END_BIT_EXT;
	frame.frameID = frame_id;
	VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO, &frame};
	VkResult result = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE);
	check(result);
	result = vkQueueWaitIdle(queue);
	check(result);
}

static void build_tlas(const vulkan_setup_t& vulkan, const Context& ctx, PFN_vkCreateAccelerationStructure2KHR create,
	VkAccelerationStructureKHR blas, VkDeviceSize scratch_alignment)
{
	VkAccelerationStructureInstanceKHR instance{};
	instance.transform = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
	instance.mask = 0xff;
	instance.accelerationStructureReference = acceleration_structures::get_acceleration_structure_device_address(vulkan, ctx.functions, blas);
	VkAccelerationStructureGeometryKHR geometry{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
	geometry.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
	geometry.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
	Buffer instances = upload_input(vulkan, &instance, sizeof(instance), 16, geometry.geometry.instances.data.deviceAddress,
		offsetof(VkAccelerationStructureInstanceKHR, accelerationStructureReference));

	VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
	VkResult result = vkBeginCommandBuffer(ctx.command_buffer, &begin);
	check(result);
	Buffer scratch;
	auto tlas = record_build(vulkan, ctx, create, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, geometry,
		scratch_alignment, scratch, "TLAS with micromapped BLAS");
	submit_and_wait(ctx);
	destroy_backed_acceleration_structure(vulkan, ctx.functions, tlas);
	destroy_buffer(vulkan, scratch);
	destroy_buffer(vulkan, instances);
}

int main(int argc, char** argv)
{
	MicromapFeatures required;
	required.opacity.micromap = VK_TRUE;
	required.address.deviceAddressCommands = VK_TRUE;
	required.accel.accelerationStructure = VK_TRUE;
	requirements.apiVersion = requirements.minApiVersion = VK_API_VERSION_1_3;
	requirements.required_queue_flags = VK_QUEUE_COMPUTE_BIT;
	requirements.bufferDeviceAddress = true;
	requirements.disable_as_create2_option = true; // Always uses vkCreateAccelerationStructure2KHR.
	requirements.device_extensions = {VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
		VK_KHR_DEVICE_ADDRESS_COMMANDS_EXTENSION_NAME, VK_KHR_OPACITY_MICROMAP_EXTENSION_NAME};
	requirements.extension_features = reinterpret_cast<VkBaseInStructure*>(&required.accel);
	requirements.physical_device_supported = micromap_supported;
	requirements.usage = show_usage;
	requirements.cmdopt = parse_option;
	vulkan_setup_t vulkan = test_init(argc, argv, "vulkan_as_khr_opacity_micromap", requirements);
	const bool tlas_build_frame = requirements.options.contains("tlas-build-frame");
	MAKEDEVICEPROCADDR(vulkan, vkCreateAccelerationStructure2KHR);

	constexpr VkMicromapUsageKHR usage{1, 6, VK_OPACITY_MICROMAP_FORMAT_2_STATE_KHR};
	VkPhysicalDeviceOpacityMicromapPropertiesKHR opacity_props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_OPACITY_MICROMAP_PROPERTIES_KHR};
	VkPhysicalDeviceAccelerationStructurePropertiesKHR as_props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR, &opacity_props};
	VkPhysicalDeviceProperties2 props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &as_props};
	vkGetPhysicalDeviceProperties2(vulkan.physical, &props);
	if (opacity_props.maxOpacity2StateSubdivisionLevel < usage.subdivisionLevel || opacity_props.maxMicromapTriangles < usage.count)
	{
		test_done(vulkan);
		return 77;
	}

	Context ctx{};
	ctx.functions = acceleration_structures::query_acceleration_structure_functions(vulkan);
	VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
	pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
	pool.queueFamilyIndex = vulkan.queue_family_index;
	VkResult result = vkCreateCommandPool(vulkan.device, &pool, nullptr, &ctx.command_pool);
	check(result);
	VkCommandBufferAllocateInfo allocate{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, nullptr, ctx.command_pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
	result = vkAllocateCommandBuffers(vulkan.device, &allocate, &ctx.command_buffer);
	check(result);
	vkGetDeviceQueue(vulkan.device, vulkan.queue_family_index, 0, &ctx.queue);

	VkQueryPoolCreateInfo query_info{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
	query_info.queryType = VK_QUERY_TYPE_ACCELERATION_STRUCTURE_COMPACTED_SIZE_KHR;
	query_info.queryCount = 1;
	VkQueryPool query;
	result = vkCreateQueryPool(vulkan.device, &query_info, nullptr, &query);
	check(result);

	// Most microtriangles share an opacity state, giving the driver an opportunity to compact the map.
	// The opacity data and the triangle array each start at a 128-byte-aligned device address.
	struct Input
	{
		uint8_t opacity[(1u << (2 * usage.subdivisionLevel)) / 8];
		VkMicromapTriangleKHR triangle;
		float vertices[3][3];
	};
	Input input{{}, {0, usage.subdivisionLevel, usage.format}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
	memset(input.opacity, 0xff, sizeof(input.opacity) / 2);
	static_assert(offsetof(Input, triangle) % 128 == 0);
	VkDeviceAddress input_address;
	Buffer inputs = upload_input(vulkan, &input, sizeof(input), 128, input_address);

	VkAccelerationStructureGeometryMicromapDataKHR data{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_MICROMAP_DATA_KHR};
	data.usageCountsCount = 1;
	data.pUsageCounts = &usage;
	data.data = input_address;
	data.triangleArray = input_address + offsetof(Input, triangle);
	data.triangleArrayStride = sizeof(input.triangle);
	VkAccelerationStructureGeometryKHR geometry{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR, &data};
	geometry.geometryType = VK_GEOMETRY_TYPE_MICROMAP_KHR;

	uint64_t frame_id = 0;
	bench_start_iteration(vulkan.bench);
	VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
	result = vkBeginCommandBuffer(ctx.command_buffer, &begin);
	check(result);
	vkCmdResetQueryPool(ctx.command_buffer, query, 0, 1);
	Buffer micromap_scratch;
	const auto micromap_type = VK_ACCELERATION_STRUCTURE_TYPE_OPACITY_MICROMAP_KHR;
	auto source = record_build(vulkan, ctx, pf_vkCreateAccelerationStructure2KHR, micromap_type, geometry,
		as_props.minAccelerationStructureScratchOffsetAlignment, micromap_scratch, "Source opacity micromap");
	build_read_barrier(ctx.command_buffer);
	ctx.functions.vkCmdWriteAccelerationStructuresPropertiesKHR(ctx.command_buffer, 1, &source.as.handle, query_info.queryType, query, 0);
	submit_and_wait(ctx);

	VkDeviceSize compacted_size = 0;
	result = vkGetQueryPoolResults(vulkan.device, query, 0, 1, sizeof(compacted_size), &compacted_size, sizeof(compacted_size), VK_QUERY_RESULT_64_BIT);
	check(result);
	if (get_env_int("TOOLSTEST_NULL_RUN", 0) == 0) assert(compacted_size > 0);
	if (requirements.options.contains("micromap-build-frame")) end_frame(ctx.queue, frame_id++);
	auto compact = create_structure(vulkan, pf_vkCreateAccelerationStructure2KHR, micromap_type, compacted_size, "Compacted opacity micromap");

	result = vkBeginCommandBuffer(ctx.command_buffer, &begin);
	check(result);
	VkCopyAccelerationStructureInfoKHR copy{VK_STRUCTURE_TYPE_COPY_ACCELERATION_STRUCTURE_INFO_KHR};
	copy.src = source.as.handle;
	copy.dst = compact.as.handle;
	copy.mode = VK_COPY_ACCELERATION_STRUCTURE_MODE_COMPACT_KHR;
	ctx.functions.vkCmdCopyAccelerationStructureKHR(ctx.command_buffer, &copy);
	build_read_barrier(ctx.command_buffer);
	submit_and_wait(ctx);
	destroy_backed_acceleration_structure(vulkan, ctx.functions, source);
	destroy_buffer(vulkan, micromap_scratch);
	if (requirements.options.contains("micromap-compaction-frame")) end_frame(ctx.queue, frame_id++);

	VkAccelerationStructureTrianglesOpacityMicromapKHR attachment{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_TRIANGLES_OPACITY_MICROMAP_KHR};
	attachment.indexType = VK_INDEX_TYPE_NONE_KHR;
	attachment.micromap = compact.as.handle;
	VkAccelerationStructureGeometryKHR triangle{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
	triangle.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
	triangle.geometry.triangles = {VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR, &attachment};
	triangle.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
	triangle.geometry.triangles.vertexData.deviceAddress = input_address + offsetof(Input, vertices);
	triangle.geometry.triangles.vertexStride = sizeof(input.vertices[0]);
	triangle.geometry.triangles.maxVertex = 2;
	triangle.geometry.triangles.indexType = VK_INDEX_TYPE_NONE_KHR;
	Buffer blas_scratch;
	result = vkBeginCommandBuffer(ctx.command_buffer, &begin);
	check(result);
	auto blas = record_build(vulkan, ctx, pf_vkCreateAccelerationStructure2KHR, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, triangle,
		as_props.minAccelerationStructureScratchOffsetAlignment, blas_scratch, "Triangle BLAS with compacted opacity micromap");
	if (tlas_build_frame) build_read_barrier(ctx.command_buffer);
	submit_and_wait(ctx);

	if (vulkan.vkAssertBuffer)
	{
		uint32_t checksum = 0;
		VkUpdateBufferInfoARM expected{VK_STRUCTURE_TYPE_UPDATE_BUFFER_INFO_ARM, nullptr, inputs.handle, input_address - inputs.address.deviceAddress, sizeof(input), &input};
		result = vulkan.vkAssertBuffer(vulkan.device, &expected, &checksum, "Opacity bits, micromap triangle and BLAS vertices");
		check(result);
	}

	if (requirements.options.contains("blas-build-frame")) end_frame(ctx.queue, frame_id++);
	if (tlas_build_frame)
	{
		build_tlas(vulkan, ctx, pf_vkCreateAccelerationStructure2KHR, blas.as.handle, as_props.minAccelerationStructureScratchOffsetAlignment);
		end_frame(ctx.queue, frame_id);
	}
	bench_stop_iteration(vulkan.bench);

	destroy_backed_acceleration_structure(vulkan, ctx.functions, blas);
	destroy_backed_acceleration_structure(vulkan, ctx.functions, compact);
	destroy_buffer(vulkan, blas_scratch);
	destroy_buffer(vulkan, inputs);
	vkDestroyQueryPool(vulkan.device, query, nullptr);
	ray_tracing_common::destroy_context(vulkan, ctx);
	test_done(vulkan);
	return 0;
}
