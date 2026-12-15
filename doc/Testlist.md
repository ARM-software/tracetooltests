# Test overview

Categories are `representative` for tests based on existing content, `challenge` for tests that push limits, and `coverage` for basic functionality such as a new extension.

## Vulkan tests

| Test name | Category | Description |
| --- | --- | --- |
| `vulkan_address_remap_test_1` | challenge | Remap offsets into a BDA target buffer via compute shader |
| `vulkan_aliasing_1` | challenge | Test of aliased buffer memory |
| `vulkan_aliasing_2` | challenge | Test of aliased buffer memory |
| `vulkan_aliasing_3` | challenge | Test of aliased overlapping buffer memory |
| `vulkan_aliasing_4` | challenge | Test of aliased image memory using mip and layer subresources |
| `vulkan_aliasing_5` | challenge | Test of exact aliased buffer memory at a non-zero offset |
| `vulkan_aliasing_6` | challenge | Alias several buffers at one non-zero memory offset. |
| `vulkan_aliasing_multilevel_containment` | challenge | Test of multi-level aliased buffer memory containment |
| `vulkan_anki_scene2` | representative | Render ray query reflections in an Anki scene. |
| `vulkan_as_1` | coverage | Query acceleration structure features and create an empty TLAS |
| `vulkan_as_2` | coverage | Build multiple BLAS objects and update a TLAS |
| `vulkan_as_3` | coverage | Compact BLAS objects and update a TLAS |
| `vulkan_as_4` | coverage | Bind a TLAS to a compute pipeline |
| `vulkan_as_5` | coverage | Bind a TLAS to a ray tracing pipeline |
| `vulkan_as_6` | challenge | Test of acceleration structures aliasing |
| `vulkan_as_7` | challenge | Build a TLAS from copied BLAS objects and bind an aliased TLAS |
| `vulkan_as_compaction_lifetime` | challenge | Test acceleration structure compaction and storage lifetime. |
| `vulkan_as_khr_opacity_micromap` | coverage | Test VK_KHR_opacity_micromap compaction. |
| `vulkan_as_populate_instance_buffer` | challenge | Populate an instance buffer with BLAS addresses using compute. |
| `vulkan_as_scatter_upload` | challenge | Build a TLAS from a compute-scattered BLAS address. |
| `vulkan_aztec_simulator_slow_compute` | representative | Isolated Aztec compute shader that is slow in the SPIR-V simulator |
| `vulkan_bind_memory2` | coverage | Exercise VK_KHR_bind_memory2 entry points on Vulkan 1.0, optionally with batched binds |
| `vulkan_buffer_bind_lifetime` | challenge | Test Vulkan buffer binding order and object lifetime tracking |
| `vulkan_calibrated_timestamps` | coverage | Exercise VK_KHR_calibrated_timestamps entry points |
| `vulkan_compute_1` | coverage | Test of compute shaders |
| `vulkan_compute_2` | coverage | Test of compute shaders |
| `vulkan_compute_3` | coverage | Test of compute shaders |
| `vulkan_compute_aliasing` | challenge | Test of compute shaders |
| `vulkan_compute_bda_copying_address` | challenge | Test of copying buffer device address |
| `vulkan_compute_bda_copying_address_minimal` | challenge | Reduced test of copying buffer device address |
| `vulkan_compute_bda_pushconstant` | coverage | Use a buffer device address from compute push constants. |
| `vulkan_compute_bda_sc` | coverage | Use buffer device addresses from specialization constants. |
| `vulkan_compute_bda_sc_shader_object` | coverage | Test of buffer device address in shader object specialization constants |
| `vulkan_compute_bda_sc_unhappy` | challenge | Specialization-constant buffer device address edge cases for trace write-out |
| `vulkan_compute_bda_ubo` | coverage | Use a buffer device address from a uniform buffer in compute. |
| `vulkan_compute_descriptor_buffer` | coverage | Test of compute shaders |
| `vulkan_compute_descriptor_heap` | coverage | Compute test using VK_EXT_descriptor_heap |
| `vulkan_compute_device_generated` | coverage | Compute dispatch via VK_EXT_device_generated_commands |
| `vulkan_compute_shader_module_identifier` | coverage | Minimal shader module identifier compute test |
| `vulkan_compute_shader_object` | coverage | Minimal shader object compute test |
| `vulkan_compute_wait` | challenge | Check that host waits include dependent GPU work. |
| `vulkan_conditional_rendering` | coverage | Tests conditional rendering using VK_EXT_conditional_rendering |
| `vulkan_cooperative_matrix` | coverage | Enumerate VK_KHR_cooperative_matrix properties |
| `vulkan_cooperative_matrix_math` | coverage | Run a compute shader with cooperative-matrix arithmetic. |
| `vulkan_copy_commands2` | coverage | Exercise VK_KHR_copy_commands2 entry points on Vulkan 1.1 and 1.2 |
| `vulkan_copying_1` | coverage | Test of copying memory |
| `vulkan_copying_2` | coverage | Test of copying memory |
| `vulkan_copying_3` | coverage | Test of copying memory |
| `vulkan_create_renderpass2` | coverage | Exercise VK_KHR_create_renderpass2 KHR entry points |
| `vulkan_data_graph_optical_flow` | coverage | Single-node VK_ARM_data_graph_optical_flow dispatch with queried formats and cache-enabled session |
| `vulkan_debug_marker` | coverage | Test of VK_EXT_debug_marker extension |
| `vulkan_debug_report` | coverage | Test of VK_EXT_debug_report extension |
| `vulkan_debug_utils` | coverage | Test of VK_EXT_debug_utils extension |
| `vulkan_dedicated_memory` | coverage | Test dedicated device-local buffer allocation with staging. |
| `vulkan_deferred_1` | coverage | Very basic test of deferred API |
| `vulkan_demo_bloom_minimal` | representative | Minimal bloom-style blur using offscreen passes |
| `vulkan_demo_descriptor_buffer_minimal` | coverage | Minimal graphics test using VK_EXT_descriptor_buffer |
| `vulkan_demo_descriptor_heap_minimal` | coverage | Minimal graphics test using VK_EXT_descriptor_heap |
| `vulkan_demo_descriptor_indexing` | coverage | Minimal descriptor indexing demo using VK_EXT_descriptor_indexing |
| `vulkan_demo_graphics_pipeline_library` | coverage | Minimal graphics pipeline library demo using VK_EXT_graphics_pipeline_library |
| `vulkan_descriptor_buffer_double_copy` | challenge | Copy one descriptor payload to two slots. |
| `vulkan_descriptor_buffer_mutable_type` | coverage | Test of mutable descriptor type in descriptor_buffer |
| `vulkan_descriptor_heap_1` | coverage | Minimal test for VK_EXT_descriptor_heap |
| `vulkan_device_fault` | coverage | Exercise VK_KHR_device_fault reports and VK_KHR_shader_abort message retrieval |
| `vulkan_device_fault_ext` | coverage | Exercise VK_EXT_device_fault count and fault-info retrieval |
| `vulkan_device_generated_commands_1` | coverage | Minimal VK_EXT_device_generated_commands query |
| `vulkan_device_local_memory` | coverage | Upload to and read back a device-local buffer. |
| `vulkan_device_memory_report` | coverage | Test of VK_EXT_device_memory_report allocation callbacks |
| `vulkan_display` | coverage | Enumerate displays and create a swapchain surface. |
| `vulkan_draw_parameters_bda` | challenge | Draw-parameter-indexed buffer device address read |
| `vulkan_dynamic_rendering` | coverage | Exercise VK_KHR_dynamic_rendering entry points and structs on Vulkan 1.2 |
| `vulkan_dynamic_vertex_state` | coverage | Tests dynamic vertex input state using VK_EXT_vertex_input_dynamic_state |
| `vulkan_extended_dynamic_state3` | coverage | Validate VK_EXT_extended_dynamic_state3 dynamic commands (EXT/KHR only) |
| `vulkan_external_fence_core_capabilities` | coverage | Query Vulkan 1.1 core external fence capabilities without FD extensions |
| `vulkan_external_fence_fd_capabilities` | coverage | Query external fence FD capabilities and exercise OPAQUE_FD fence import/export |
| `vulkan_external_fence_fd` | coverage | Exercise permanent and temporary OPAQUE_FD fence import and export |
| `vulkan_external_memory_dma_buf` | coverage | Export, import and use a dma buf memory allocation. |
| `vulkan_external_semaphore_fd_2` | coverage | Import a temporary FD semaphore and restore its permanent payload. |
| `vulkan_external_semaphore_fd` | coverage | Exercise permanent OPAQUE_FD timeline semaphore import linkage |
| `vulkan_feature_1` | coverage | Test of unused feature eliminiation |
| `vulkan_feature_2` | coverage | Test of unused feature eliminiation |
| `vulkan_fence_delay` | challenge | Test of fence delay |
| `vulkan_format_query` | challenge | Query optimal image memory requirements across Vulkan formats |
| `vulkan_general` | coverage | Test of general Vulkan calls |
| `vulkan_get_physical_device_properties2` | coverage | Exercise VK_KHR_get_physical_device_properties2 entry points on Vulkan 1.0 |
| `vulkan_graphics_1` | coverage | Test of basic graphics pipeline |
| `vulkan_graphics_multi_draw` | coverage | Graphics pipeline test for VK_EXT_multi_draw |
| `vulkan_headless_surface` | coverage | Create a VK_EXT_headless_surface surface and a VK_KHR_swapchain swapchain |
| `vulkan_host_image_copy` | coverage | Exercise Vulkan 1.4 host memory to image and back |
| `vulkan_host_image_copy_ext` | coverage | Exercise VK_EXT_host_image_copy host memory to image and back |
| `vulkan_init` | coverage | Test of Vulkan initialization |
| `vulkan_linear_optimal_mix` | challenge | Mix buffers and optimal images in one allocation. |
| `vulkan_line_rasterization` | coverage | Tests VK_EXT_line_rasterization |
| `vulkan_maintenance7` | coverage | Test of Vulkan maintenance 7 extension |
| `vulkan_memory_1_1` | coverage | Test of memory management |
| `vulkan_memory_1` | coverage | Test of memory management |
| `vulkan_memory_2_1` | coverage | Test of memory management |
| `vulkan_memory_2` | coverage | Test of memory management |
| `vulkan_memory_budget` | coverage | Test of VK_EXT_memory_budget heap budget reporting |
| `vulkan_memory_mprotect` | challenge | Change page protections on mapped Vulkan memory. |
| `vulkan_memory_tracking_1` | coverage | Test of tracking memory |
| `vulkan_memory_tracking_2` | coverage | Compare concurrent host and GPU writes to a mapped buffer. |
| `vulkan_memory_tracking_race` | challenge | Track memory during a semaphore-ordered GPU write. |
| `vulkan_mesh_1` | coverage | Test of mesh shading basic functions |
| `vulkan_modern_triangle` | coverage | Render a headless triangle with Vulkan 1.4 features. |
| `vulkan_descriptor_buffer_and_heap_quad` | coverage | Render a headless quad with RGB descriptor-buffer and CMY descriptor-heap triangles. |
| `vulkan_multidevice_1` | coverage | Test of multiple devices |
| `vulkan_multiinstance` | coverage | Test of multiple instances |
| `vulkan_multithreaded_swapchain` | coverage | Multithreaded swapchain acquire, submit, present, and command buffer reuse |
| `vulkan_multiview` | coverage | Exercise VK_KHR_multiview feature, properties, and render pass structs |
| `vulkan_nested_commandbuffers` | coverage | Nested secondary command buffers with buffer copy verification |
| `vulkan_opacity_micromap` | coverage | Build, serialize, deserialize, compact, and consume a VK_EXT_opacity_micromap micromap |
| `vulkan_performance_counters` | coverage | Exercise VK_ARM_performance_counters_by_region |
| `vulkan_pipelinecache_1` | coverage | Test of pipeline cache usage |
| `vulkan_pipeline_creation_cache_control` | coverage | Minimal test for VK_EXT_pipeline_creation_cache_control |
| `vulkan_pipeline_executable_properties` | coverage | Query pipeline executable properties/statistics/internal representations |
| `vulkan_pipeline_opacity_micromap` | coverage | Create a pipeline with VK_ARM_pipeline_opacity_micromap disallow flag |
| `vulkan_pnext_chain` | challenge | Test of pnext chain handling |
| `vulkan_present_wait2` | challenge | Exercise VK_KHR_present_wait2 feature support and presentation waiting |
| `vulkan_privatedata` | coverage | Test of private data feature |
| `vulkan_privatedataext` | coverage | Test of private data extension |
| `vulkan_push_descriptor_2` | coverage | Test vkCmdPushDescriptorSetWithTemplate |
| `vulkan_push_descriptor` | coverage | Basic test for VK_KHR_push_descriptor |
| `vulkan_queue_remap_timeline` | challenge | Timeline semaphore forward progress across remapped queues |
| `vulkan_rayquery` | coverage | Minimal ray query graphics pipeline based on rayquery |
| `vulkan_raytracing_1` | coverage | Minimal ray tracing pipeline based on raytracingbasic |
| `vulkan_raytracing_2` | coverage | Minimal ray tracing callable pipeline based on raytracingcallable |
| `vulkan_raytracing_3` | coverage | Minimal ray tracing pipeline using vkCmdTraceRaysIndirect2KHR |
| `vulkan_raytracing_4` | coverage | Minimal ray tracing pipeline using vkCmdSetRayTracingPipelineStackSizeKHR and vkCmdTraceRaysIndirectKHR |
| `vulkan_raytracing_5` | coverage | Procedural ray tracing pipeline covering report/ignore/terminate shader opcodes |
| `vulkan_raytracing_callable_bda` | challenge | Return a buffer device address from a callable shader. |
| `vulkan_raytracing_indirect_noop` | coverage | Minimal no-op ray tracing pipeline using vkCmdTraceRaysIndirect2KHR |
| `vulkan_raytracing_position` | coverage | Ray tracing position fetch test |
| `vulkan_render_pass_striped` | coverage | Exercise VK_ARM_render_pass_striped dynamic rendering stripes and stripe submit |
| `vulkan_shader_core_builtins` | coverage | Query VK_ARM_shader_core_builtins feature and properties |
| `vulkan_shader_core_properties` | coverage | Query VK_ARM_shader_core_properties throughput properties |
| `vulkan_shader_instrumentation` | coverage | Run a compute dispatch with VK_ARM_shader_instrumentation and print metrics |
| `vulkan_stress_1` | challenge | Vulkan stress test |
| `vulkan_strict_sync` | challenge | Strict queue, semaphore, fence, and command buffer synchronization |
| `vulkan_strict_sync_window` | challenge | Strict swapchain image acquisition and presentation synchronization |
| `vulkan_surface_maintenance1` | coverage | Query surface maintenance1 compatibility and scaling capabilities |
| `vulkan_swapchain_maintenance1` | coverage | Exercise VK_EXT_swapchain_maintenance1 present and release paths |
| `vulkan_synchronization2` | coverage | Exercise VK_KHR_synchronization2 KHR commands and structs on Vulkan 1.2 |
| `vulkan_tensors_1` | coverage | Test of ARM tensors extension |
| `vulkan_tensors_2` | coverage | Compute shaders accessing tensors (pre/post process) |
| `vulkan_tensors_3` | coverage | Minimal data graph pipeline using VK_ARM_data_graph |
| `vulkan_tensors_4` | coverage | Minimal data graph constants pipeline using VK_ARM_data_graph |
| `vulkan_tensors_5` | challenge | VK_ARM_tensors tensor/image aliasing with framed shader write readback |
| `vulkan_thread_1` | challenge | Threading test |
| `vulkan_thread_2` | challenge | Threading test |
| `vulkan_thread_3` | challenge | Threading test |
| `vulkan_thread_4` | challenge | Threading test |
| `vulkan_timeline_semaphore_1` | coverage | Basic test of timeline semaphores |
| `vulkan_tool_1` | coverage | Test of tools communications |
| `vulkan_trace_helpers` | coverage | Test of trace helpers extension |
| `vulkan_transform_feedback` | coverage | Exercise VK_EXT_transform_feedback commands and structs |
| `vulkan_updatedescriptor_1` | coverage | Test of descriptor management |
| `vulkan_updatedescriptor_2` | coverage | Test of descriptor management |
| `vulkan_updatedescriptor_3` | coverage | Test vkCmdPushDescriptorSetWithTemplate2KHR |
| `vulkan_vertex_index_bda` | challenge | Vertex-indexed buffer device address store |
| `vulkan_vkquake2` | representative | VkQuake2-inspired multi-pass render loop |
| `vulkan_window_1` | coverage | Test of surface creation |

## GLES tests

| Test name | Category | Description |
| --- | --- | --- |
| `gles_bindbufferrange_1` | coverage | Test of glBindBufferRange |
| `gles_compute_1` | coverage | Test of GLES compute calls |
| `gles_compute_2` | coverage | Test of GLES indirect compute calls |
| `gles_compute_3` | coverage | Test of GLES compute calls with uniform buffers and glCreateShaderProgramv |
| `gles_copy_image_1` | coverage | Test of glCopyImageSubData |
| `gles_draw_1` | coverage | Test of glDrawArrays |
| `gles_draw_2` | coverage | Test of glDrawElements |
| `gles_drawrange_1` | coverage | Test of glDrawRangeElements |
| `gles_drawrange_2` | coverage | Test of glDrawRangeElements |
| `gles_dummy_1` | coverage | Most basic test of GLES calls |
| `gles_extension_pack_es31a` | coverage | Test for presence of Android extension pack |
| `gles_ext_gpu_shader5` | coverage | Test of GL_EXT_gpu_shader5 |
| `gles_ext_tessellation_shader` | coverage | Test of GLES tessellation calls |
| `gles_ext_texture_border_clamp` | coverage | Test of GLES draws with border color |
| `gles_ext_texture_buffer` | coverage | Test of glTexBuffer |
| `gles_ext_texture_cube_map_array` | coverage | Test of GL_TEXTURE_CUBE_MAP_ARRAY |
| `gles_ext_texture_sRGB_decode` | coverage | Test of GL_SRGB8 |
| `gles_geometry_shader_1` | coverage | Test of GLES geometry shaders |
| `gles_imagetex_1` | coverage | Test of glBindImageTexture |
| `gles_indirectdraw_1` | coverage | Test of glDrawArraysIndirect |
| `gles_indirectdraw_2` | coverage | Test of glDrawElementsIndirect |
| `gles_khr_blend_equation_advanced` | coverage | Test of KHR_blend_equation_advanced |
| `gles_khr_debug` | coverage | Test of KHR_debug |
| `gles_multisample_1` | coverage | Test of glTexStorage2DMultisample |
| `gles_multisurface_1` | coverage | Test of multiple window surfaces |
| `gles_multithread_1` | coverage | Test of multi-threading |
| `gles_multithread_2` | coverage | Test of multi-threading |
| `gles_multithread_3` | coverage | Test of multi-threading |
| `gles_oes_sample_shading` | coverage | Test of OES_sample_shading |
| `gles_oes_texture_stencil8` | coverage | Test of OES_texture_stencil8 |
| `gles_programs_1` | coverage | Test of GLES program pipelines |
| `gles_texsubimage3d` | coverage | Test of glTexSubImage3D |
| `gles_uninit_texture_1` | challenge | Test of uninitialized textures |
| `gles_uninit_texture_2` | challenge | Test of uninitialized textures |
| `gles_unused_vertex_attrib` | coverage | Test an optimized-away client-side vertex attribute |
| `gles_vertexbuffer_1` | coverage | Test of glBindVertexBuffer |

## OpenCL tests

| Test name | Category | Description |
| --- | --- | --- |
| `opencl_add_numbers` | coverage | Sum 64 floats using two OpenCL work groups |
| `opencl_api_contract` | coverage | Exercise core and deprecated OpenCL ICD entry points |
| `opencl_basic_1` | coverage | Test of general OpenCL calls |
| `opencl_vulkan_interop_1` | coverage | Test of Vulkan interop |

## LiteRT-LM tests

| Test name | Category | Description |
| --- | --- | --- |
| `litert_minimal` | coverage | Basic test of litert-lm usage |
| `vulkan_llm_pingpong` | challenge | Combined Vulkan and LiteRT-LM demo |
