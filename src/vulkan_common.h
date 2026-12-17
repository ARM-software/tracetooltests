#pragma once

#include <stdint.h>
#include <stdio.h>

#include <cstddef>
#include <cmath>
#include <vector>
#include <string>
#include <variant>
#include <array>
#include <unordered_set>
#include <unordered_map>

#ifdef NDEBUG
#ifdef __clang__
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#else
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#endif
#endif

#include "vulkan_utility.h"
#include "util.h"
#include "vulkan_ext.h"
#include "vulkan_ext_hmw.h"

// ---- Common code ----

#define MAKEINSTANCEPROCADDR(v, name) \
	PFN_ ## name pf_ ## name = (PFN_ ## name)vkGetInstanceProcAddr(v.instance, # name); \
	assert(pf_ ## name);
#define MAKEDEVICEPROCADDR(v, name) \
	PFN_ ## name pf_ ## name = (PFN_ ## name)vkGetDeviceProcAddr(v.device, # name); \
	assert(pf_ ## name);

const char* errorString(const VkResult errorCode);

inline void check(VkResult result)
{
	if (result != VK_SUCCESS)
	{
		fprintf(stderr, "Error 0x%04x: %s\n", result, errorString(result));
	}
	assert(result == VK_SUCCESS);
}

struct vulkan_req_t;
typedef void (*TOOLSTEST_CALLBACK_USAGE)();
typedef bool (*TOOLSTEST_CALLBACK_CMDOPT)(int& i, int argc, char **argv, vulkan_req_t& reqs);
typedef bool (*TOOLSTEST_CALLBACK_PHYSICAL_DEVICE_SUPPORTED)(VkPhysicalDevice physical_device);

struct vulkan_req_t // Vulkan context requirements
{
	VkPhysicalDeviceVulkan14Features reqfeat14 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, nullptr };
	VkPhysicalDeviceVulkan13Features reqfeat13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &reqfeat14 };
	VkPhysicalDeviceVulkan12Features reqfeat12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &reqfeat13 };
	VkPhysicalDeviceVulkan11Features reqfeat11 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &reqfeat12 };
	VkPhysicalDeviceFeatures2 reqfeat2 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &reqfeat11 };
	uint32_t apiVersion = VK_API_VERSION_1_1;
	uint32_t minApiVersion = VK_API_VERSION_1_0; // the minimum required for the test
	uint32_t maxApiVersion = VK_API_VERSION_1_4; // the maximum allowed for the test
	uint32_t queues = 1;
	VkQueueFlags required_queue_flags = 0;
	std::vector<std::string> instance_extensions;
	std::vector<std::string> device_extensions;
	std::vector<VkDriverId> blocked_drivers; // if we know a driver is broken for a particular test
	bool samplerAnisotropy = false;
	bool bufferDeviceAddress = false;
	bool disable_as_create2_option = false;
	TOOLSTEST_CALLBACK_USAGE usage = nullptr;
	TOOLSTEST_CALLBACK_CMDOPT cmdopt = nullptr;
	TOOLSTEST_CALLBACK_PHYSICAL_DEVICE_SUPPORTED physical_device_supported = nullptr;
	VkInstance instance = VK_NULL_HANDLE; // reuse existing instance if non-null
	VkBaseInStructure* extension_features = nullptr;
	uint32_t fence_delay = 0;
	std::unordered_map<std::string, std::variant<int, bool, std::string>> options;
	bool surface = false;
};

struct vulkan_setup_t
{
	VkPhysicalDeviceVulkan14Features hasfeat14 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, nullptr };
	VkPhysicalDeviceVulkan13Features hasfeat13 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &hasfeat14 };
	VkPhysicalDeviceVulkan12Features hasfeat12 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &hasfeat13 };
	VkPhysicalDeviceVulkan11Features hasfeat11 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, &hasfeat12 };
	VkPhysicalDeviceFeatures2 hasfeat2 = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &hasfeat11 };
	VkInstance instance = VK_NULL_HANDLE;
	VkDevice device = VK_NULL_HANDLE;
	VkPhysicalDevice physical = VK_NULL_HANDLE;

	PFN_vkSetDebugUtilsObjectNameEXT vkSetDebugUtilsObjectName = nullptr;
	PFN_vkCmdInsertDebugUtilsLabelEXT vkCmdInsertDebugUtilsLabel = nullptr;
	PFN_vkGetBufferDeviceAddress vkGetBufferDeviceAddress = nullptr;
	PFN_vkSubmitDebugUtilsMessageEXT vkSubmitDebugUtilsMessage = nullptr;

	// trace helpers extension
	PFN_vkAssertBufferARM vkAssertBuffer = nullptr;
	PFN_vkAssertMemoryARM vkAssertMemory = nullptr;
	PFN_vkCmdUpdateBuffer2ARM vkCmdUpdateBuffer2 = nullptr;
	PFN_vkCmdUpdateMemory2ARM vkCmdUpdateMemory2 = nullptr;
	PFN_vkCmdPushConstants2KHR vkCmdPushConstants2 = nullptr;
	uint32_t queue_family_index = 0;

	uint32_t apiVersion = VK_API_VERSION_1_1;
	std::unordered_set<std::string> instance_extensions;
	std::unordered_set<std::string> device_extensions;
	VkPhysicalDeviceProperties device_properties = {};
	VkPhysicalDeviceRayTracingPipelinePropertiesKHR device_ray_tracing_pipeline_properties = {};
	benchmarking bench;
	bool has_trace_helpers = false;
	bool has_explicit_host_updates = false;
	bool garbage_pointers = false;
	bool use_as_create2 = false;
};

namespace acceleration_structures
{
	struct functions
	{
		PFN_vkCreateAccelerationStructureKHR create = nullptr;
		PFN_vkCreateAccelerationStructure2KHR create2 = nullptr;
		PFN_vkGetBufferDeviceAddress get_buffer_address = nullptr;
		VkResult vkCreateAccelerationStructureKHR(VkDevice device, const VkAccelerationStructureCreateInfoKHR* info,
			const VkAllocationCallbacks* allocator, VkAccelerationStructureKHR* handle) const;

		PFN_vkGetAccelerationStructureBuildSizesKHR vkGetAccelerationStructureBuildSizesKHR = nullptr;
		PFN_vkGetAccelerationStructureDeviceAddressKHR vkGetAccelerationStructureDeviceAddressKHR = nullptr;
		PFN_vkBuildAccelerationStructuresKHR vkBuildAccelerationStructuresKHR = nullptr;
		PFN_vkCmdBuildAccelerationStructuresKHR vkCmdBuildAccelerationStructuresKHR = nullptr;
		PFN_vkWriteAccelerationStructuresPropertiesKHR vkWriteAccelerationStructuresPropertiesKHR = nullptr;
		PFN_vkCmdWriteAccelerationStructuresPropertiesKHR vkCmdWriteAccelerationStructuresPropertiesKHR = nullptr;
		PFN_vkCopyAccelerationStructureKHR vkCopyAccelerationStructureKHR = nullptr;
		PFN_vkCmdCopyAccelerationStructureKHR vkCmdCopyAccelerationStructureKHR = nullptr;
		PFN_vkDestroyAccelerationStructureKHR vkDestroyAccelerationStructureKHR = nullptr;

		PFN_vkCreateRayTracingPipelinesKHR vkCreateRayTracingPipelinesKHR = nullptr;
		PFN_vkGetRayTracingShaderGroupHandlesKHR vkGetRayTracingShaderGroupHandlesKHR = nullptr;
		PFN_vkGetRayTracingShaderGroupStackSizeKHR vkGetRayTracingShaderGroupStackSizeKHR = nullptr;
		PFN_vkCmdTraceRaysKHR vkCmdTraceRaysKHR = nullptr;
		PFN_vkCmdTraceRaysIndirectKHR vkCmdTraceRaysIndirectKHR = nullptr;
		PFN_vkCmdSetRayTracingPipelineStackSizeKHR vkCmdSetRayTracingPipelineStackSizeKHR = nullptr;
		PFN_vkCmdTraceRaysIndirect2KHR vkCmdTraceRaysIndirect2KHR = nullptr;
	};

	functions query_acceleration_structure_functions(const vulkan_setup_t & vulkan);

	struct Buffer
	{
		VkBuffer handle{ VK_NULL_HANDLE };
		VkDeviceMemory memory{ VK_NULL_HANDLE };
		VkDeviceOrHostAddressConstKHR address{};
	};

	Buffer prepare_buffer(const vulkan_setup_t& vulkan, VkDeviceSize size, const void *data, VkBufferUsageFlags usage, VkMemoryPropertyFlags memory_properties, VkMarkedOffsetsARM* markings = nullptr);
	void destroy_buffer(const vulkan_setup_t& vulkan, Buffer& buffer);
	VkDeviceAddress get_buffer_device_address(const vulkan_setup_t& vulkan, VkBuffer buffer);

	VkPipelineShaderStageCreateInfo prepare_shader_stage_create_info(const vulkan_setup_t & vulkan, const uint8_t * spirv, uint32_t spirv_length, VkShaderStageFlagBits shader_stage);

	struct AccelerationStructure
	{
		VkAccelerationStructureKHR handle{ VK_NULL_HANDLE};
		VkDeviceOrHostAddressConstKHR address{};
	};

	struct BackedAccelerationStructure
	{
		AccelerationStructure as{};
		Buffer storage{};
	};

	void destroy_acceleration_structure(const vulkan_setup_t& vulkan, const functions& funcs, AccelerationStructure& acceleration_structure);
	void destroy_backed_acceleration_structure(const vulkan_setup_t& vulkan, const functions& funcs, BackedAccelerationStructure& acceleration_structure);
	BackedAccelerationStructure create_acceleration_structure(const vulkan_setup_t& vulkan, const functions& funcs,
		VkAccelerationStructureTypeKHR type, VkDeviceSize size);
	VkDeviceAddress get_acceleration_structure_device_address(const vulkan_setup_t& vulkan, const functions& funcs,
		VkAccelerationStructureKHR acceleration_structure);
};

/// Consistent top header for any extension struct. Used to iterate them and handle the ones we recognize.
struct dummy_ext { VkStructureType sType; dummy_ext* pNext; };

vulkan_setup_t test_init(int argc, char** argv, const std::string& testname, vulkan_req_t& reqs);
void test_done(vulkan_setup_t& vulkan, bool shared_instance = false);
uint32_t get_device_memory_type(uint32_t type_filter, VkMemoryPropertyFlags properties);
void test_set_name(const vulkan_setup_t& vulkan, VkObjectType type, uint64_t handle, const char* name);
/// Add a test marker. Requires VK_EXT_debug_utils, but you do not need to add this to requirements yourself. It is added automatically and this is a no-op if it is not present.
void test_marker(const vulkan_setup_t& vulkan, const std::string& text);
/// As above, but also draws attention to a particular Vulkan object.
void test_marker_mention(const vulkan_setup_t& vulkan, const std::string& text, VkObjectType type, uint64_t handle);

uint32_t testAllocateBufferMemory(const vulkan_setup_t& vulkan, const std::vector<VkBuffer>& buffers, std::vector<VkDeviceMemory>& memory, bool deviceaddress, bool dedicated, bool pattern, const char* name);
void testBindBufferMemory(const vulkan_setup_t& vulkan, const std::vector<VkBuffer>& buffers, VkDeviceMemory memory, VkDeviceSize offset, const char* name = nullptr);
void testCmdCopyBuffer(const vulkan_setup_t& vulkan, VkCommandBuffer cmdbuf, const std::vector<VkBuffer>& origin, const std::vector<VkBuffer>& target, VkDeviceSize size);
void testFreeMemory(const vulkan_setup_t& vulkan, VkDeviceMemory memory);
void testFlushMemory(const vulkan_setup_t& vulkan, VkDeviceMemory memory, VkDeviceSize offset, VkDeviceSize size = VK_WHOLE_SIZE, bool extra = false, VkMarkedOffsetsARM* markings = nullptr);
void testFlushMemoryDeviceAddresses(const vulkan_setup_t& vulkan, VkDeviceMemory memory, VkDeviceSize offset, VkDeviceSize size,
		const std::vector<VkDeviceSize>& marked_offsets, VkDeviceAddressTypeARM device_address_type, bool extra = true);
void testFlushMemoryShaderGroupHandles(const vulkan_setup_t& vulkan, VkDeviceMemory memory, VkDeviceSize offset, VkDeviceSize size,
		const std::vector<VkDeviceSize>& marked_offsets, const std::vector<VkShaderGroupShaderKHR>& shader_group_types, bool extra = true);
void testFlushMemoryDescriptors(const vulkan_setup_t& vulkan, VkDeviceMemory memory, VkDeviceSize offset, VkDeviceSize size,
		const std::vector<VkDeviceSize>& marked_offsets, const std::vector<VkDescriptorType>& descriptor_types, bool extra = true,
		const std::vector<VkMarkingTypeARM>& marking_types = {});

/// Adds a dummy queue submit with a pipeline barrier that references the passed buffers in order to make tools not ignore them.
void testQueueBuffer(const vulkan_setup_t& vulkan, VkQueue queue, const std::vector<VkBuffer>& buffers);

/// Copy one buffer into another
void testCopyBuffer(const vulkan_setup_t& vulkan, VkQueue queue, VkBuffer target, VkBuffer origin, VkDeviceSize size);

/// Select which GPU to use
void select_gpu(int chosen_gpu);

/// Takes an RGBA/BGRA8888 or R32G32B32A32_SFLOAT image and saves it to disk as PNG
void test_save_image(const vulkan_setup_t& vulkan, const char* filename, VkDeviceMemory memory, uint32_t offset, uint32_t width, uint32_t height,
                     VkFormat format = VK_FORMAT_R32G32B32A32_SFLOAT);

bool enable_frame_boundary(vulkan_req_t& reqs);

// Build a simple RGBA checkerboard for mock textures or tests.
std::vector<uint8_t> make_checker(uint32_t width, uint32_t height,
                                  const std::array<uint8_t, 4>& a,
                                  const std::array<uint8_t, 4>& b,
                                  uint32_t tile = 8);
// Build a vertical RGBA gradient (top -> bottom) for mock textures or tests.
std::vector<uint8_t> make_gradient(uint32_t width, uint32_t height,
                                   const std::array<uint8_t, 4>& top,
                                   const std::array<uint8_t, 4>& bottom);

static inline std::vector<uint32_t> copy_shader(unsigned char* arr, uint32_t size)
{
	std::vector<uint32_t> code;
	const uint32_t code_size = (size + 3) / 4;
	code.resize(code_size);
	memcpy(code.data(), arr, size);
	return code;
}
