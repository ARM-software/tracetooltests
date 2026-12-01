cmake_minimum_required(VERSION 3.22)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED YES)
enable_testing()
project(tracetooltests)
find_package(Threads REQUIRED)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${PROJECT_SOURCE_DIR}/cmake")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CTEST_ARGUMENTS "--output-on-failure")

if(NOT DEFINED WINDOWSYSTEM) # to prevent overwriting toolchain setting
	set(WINDOWSYSTEM "x11" CACHE STRING "Window system to use for build")
	set_property(CACHE WINDOWSYSTEM PROPERTY STRINGS fbdev sdl pbuffers x11)
endif()

if(WINDOWSYSTEM MATCHES "sdl")
	find_package(SDL2 REQUIRED)
	include_directories(${SDL2_INCLUDE_DIRS})
	set(IT_LIBS ${SDL2_LIBRARIES})
	set(IT_DEFINES SDL VULKAN_1_4)
	message(STATUS "Building for SDL2")
elseif (WINDOWSYSTEM MATCHES "fbdev")
	set(IT_DEFINES FBDEV VULKAN_1_4)
	message(STATUS "Building for fbdev")
elseif (WINDOWSYSTEM MATCHES "x11" OR WINDOWSYSTEM MATCHES "X11" OR WINDOWSYSTEM MATCHES "xcb")
	set(IT_DEFINES X11 VK_USE_PLATFORM_XCB_KHR VULKAN_1_4)
	find_package(X11 REQUIRED)
	include_directories(${X11_INCLUDE_DIR})
	set(IT_LIBS ${X11_X11_LIB})
	message(STATUS "Building for X11")
	find_package(XCB REQUIRED)
	set(XCB_LIBRARIES ${XCB_LIBRARIES} ${X11_LIBRARIES})
elseif (WINDOWSYSTEM MATCHES "pbuffers")
	set(IT_DEFINES PBUFFERS VULKAN_1_4)
	message(STATUS "Building for pbuffers")
elseif (WINDOWSYSTEM MATCHES "android")
	set(IT_DEFINES ANDROID VK_USE_PLATFORM_ANDROID_KHR)
	set(NO_GLES "1")
	set(NO_CL "1")
	set(NO_CHAMELEON "1")
	set(ANDROID_LIBRARIES android log)
	message(STATUS "Building for android")
else()
	message(FATAL_ERROR "Invalid window system: ${WINDOWSYSTEM}")
endif()
set(IT_CFLAGS "-Wall -g -std=c++20 -Werror -Wshadow -Wextra -Wno-missing-field-initializers -Wno-unused-parameter")

set(CHAMELEON_DEFAULT_GPU_PATH "${PROJECT_SOURCE_DIR}/share/chameleon/devices/Mali-G1-Ultra")
set(CHAMELEON_DEFAULT_OPENCL_GPU_PATH "${PROJECT_SOURCE_DIR}/share/chameleon/devices/Mali-G715")
set(CHAMELEON_VULKANCORE_1_4_GPU_PATH "${PROJECT_SOURCE_DIR}/share/chameleon/devices/VulkanCore-1.4")
set(CHAMELEON_JSONCPP_DIR "${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/tools/buildHeaders/jsoncpp/dist")
set(CHAMELEON_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set(CHAMELEON_ICD_JSON "${CMAKE_CURRENT_BINARY_DIR}/chameleon_icd.json")
set(CHAMELEON_OPENCL_ICD "${CMAKE_CURRENT_BINARY_DIR}/chameleon_opencl.icd")

find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(TRACETOOLTESTS_TOSTRING_OUTPUTS
	${CHAMELEON_GENERATED_DIR}/tostring.cpp
	${CHAMELEON_GENERATED_DIR}/tostring.h
)

add_custom_command(
	OUTPUT ${TRACETOOLTESTS_TOSTRING_OUTPUTS}
	COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/tostring.py
	WORKING_DIRECTORY ${CHAMELEON_GENERATED_DIR}
	DEPENDS
		${PROJECT_SOURCE_DIR}/scripts/tostring.py
		${PROJECT_SOURCE_DIR}/scripts/vulkan_spec.py
		${PROJECT_SOURCE_DIR}/scripts/opencl_spec.py
		${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/registry/vk.xml
		${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/registry/video.xml
		${PROJECT_SOURCE_DIR}/external/OpenCL-Docs/xml/cl.xml
	VERBATIM
)

add_custom_target(tracetooltests_tostring_codegen DEPENDS ${TRACETOOLTESTS_TOSTRING_OUTPUTS})

if (SANITIZE)
	# before running test with sanitizer, recommend to run these two:
	# export LSAN_OPTIONS='detect_leaks=0'
	# export ASAN_OPTIONS='symbolize=1,abort_on_error=1'
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fstack-protector-all -fsanitize=${SANITIZE} -fsanitize-undefined-trap-on-error -fuse-ld=gold")
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fstack-protector-all -fsanitize=${SANITIZE} -fsanitize-undefined-trap-on-error -fuse-ld=gold")
endif()

set(LIB_DIRS "") # set this if you have cross-compiling issues
set(SYMLINK_DIR "$ENV{HOME}/.local/share/benchmarking")
install(DIRECTORY DESTINATION "${SYMLINK_DIR}")

if (NOT NO_GLES MATCHES "1")
add_library(gles_common STATIC src/util.cpp src/util.h src/gles_common.cpp src/gles_common.h)
target_link_libraries(gles_common PRIVATE -Wl,--add-needed EGL GLESv2 Threads::Threads ${IT_LIBS} ${ANDROID_LIBRARIES})
target_link_directories(gles_common PRIVATE ${LIB_DIRS})
target_compile_definitions(gles_common PUBLIC ${IT_DEFINES})
set_target_properties(gles_common PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
target_include_directories(gles_common PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${GLES_HEADERS} ${EGL_HEADERS})
endif ()

function(gles_test test_name)
	add_executable(gles_${ARGV0} src/gles_${ARGV0}.cpp)
	target_link_libraries(gles_${ARGV0} PRIVATE -Wl,--add-needed gles_common)
	target_compile_definitions(gles_${ARGV0} PUBLIC ${IT_DEFINES})
	set_target_properties(gles_${ARGV0} PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
	target_include_directories(gles_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${GLES_HEADERS} ${EGL_HEADERS})
	install(TARGETS gles_${ARGV0} DESTINATION tests)
	add_test(NAME gles_test_${ARGV0} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/gles_${ARGV0})
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/gles_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/gles_${ARGV0}.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/gles_${ARGV0}.bench ${SYMLINK_DIR}/gles_${ARGV0}.bench)")
endfunction()

if (NOT NO_VULKAN MATCHES "1")
find_package(Vulkan REQUIRED)
add_library(glm_headers INTERFACE)
target_include_directories(glm_headers INTERFACE ${PROJECT_SOURCE_DIR}/external/glm)
add_library(vulkan_common STATIC src/vulkan_common.cpp src/vulkan_common.h src/vulkan_compute_common.cpp src/vulkan_compute_common.h
	src/vulkan_graphics_common.cpp src/vulkan_graphics_common.h src/vulkan_window_common.cpp src/vulkan_window_common.h
	src/vulkan_raytracing_common.cpp src/vulkan_raytracing_common.h src/util.cpp src/util.h)
target_link_libraries(vulkan_common PUBLIC glm_headers PRIVATE ${Vulkan_LIBRARY} Threads::Threads ${IT_LIBS} ${XCB_LIBRARIES} ${ANDROID_LIBRARIES})
target_link_directories(vulkan_common PRIVATE ${LIB_DIRS})
target_compile_definitions(vulkan_common PUBLIC ${IT_DEFINES})
set_target_properties(vulkan_common PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
target_include_directories(vulkan_common PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)
endif ()

function(chameleon_icd_test test_name test_exe)
	add_test(NAME chameleon_icd_${ARGV0} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6} ${ARGV7})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(chameleon_icd_${ARGV0} PROPERTIES
		SKIP_RETURN_CODE 77
		ENVIRONMENT "TOOLSTEST_NULL_RUN=1;VK_DRIVER_FILES=${CHAMELEON_ICD_JSON};VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};CHAMELEON_GPU=${CHAMELEON_DEFAULT_GPU_PATH}"
		LABELS "chameleon;icd")
endfunction()

function(chameleon_icd_window_test test_name test_exe)
	add_test(NAME chameleon_icd_${ARGV0} COMMAND xvfb-run -a ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6} ${ARGV7})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(chameleon_icd_${ARGV0} PROPERTIES
		SKIP_RETURN_CODE 77
		ENVIRONMENT "TOOLSTEST_NULL_RUN=1;VK_DRIVER_FILES=${CHAMELEON_ICD_JSON};VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};CHAMELEON_GPU=${CHAMELEON_DEFAULT_GPU_PATH}"
		LABELS "chameleon;icd")
endfunction()

function(vulkan_test_build test_name)
	add_executable(vulkan_${ARGV0} src/vulkan_${ARGV0}.cpp)
	target_link_libraries(vulkan_${ARGV0} PRIVATE vulkan_common)
	target_compile_definitions(vulkan_${ARGV0} PUBLIC ${IT_DEFINES})
	set_target_properties(vulkan_${ARGV0} PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
	target_link_directories(vulkan_${ARGV0} PRIVATE ${LIB_DIRS})
	target_include_directories(vulkan_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include)
	install(TARGETS vulkan_${ARGV0} DESTINATION tests)
endfunction()

function(vulkan_test test_name)
	vulkan_test_build(${ARGV0})
	add_test(NAME vulkan_${ARGV0} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV0})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(vulkan_${ARGV0} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${TRACETOOLTESTS_TEST_ARGUMENTS}")
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/vulkan_${ARGV0}.bench ${SYMLINK_DIR}/vulkan_${ARGV0}.bench)")
	target_include_directories(vulkan_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)
	if (NOT NO_CHAMELEON MATCHES "1")
		chameleon_icd_test(${ARGV0} ${ARGV0} ${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6})
	endif()
endfunction()

function(vulkan_window_test test_name)
	vulkan_test_build(${ARGV0})
	add_test(NAME vulkan_${ARGV0} COMMAND xvfb-run -a ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV0})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(vulkan_${ARGV0} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${TRACETOOLTESTS_TEST_ARGUMENTS}")
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/vulkan_${ARGV0}.bench ${SYMLINK_DIR}/vulkan_${ARGV0}.bench)")
	target_include_directories(vulkan_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)
	if (NOT NO_CHAMELEON MATCHES "1")
		chameleon_icd_window_test(${ARGV0} ${ARGV0} ${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6})
	endif()
endfunction()

function(vulkan_tensor_test test_name)
	vulkan_test_build(${ARGV0})
	add_test(NAME vulkan_${ARGV0} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV0})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(vulkan_${ARGV0} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_ML_Graph_Emulation:VK_LAYER_ML_Tensor_Emulation:VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${TRACETOOLTESTS_TEST_ARGUMENTS}")
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_${ARGV0}.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/vulkan_${ARGV0}.bench ${SYMLINK_DIR}/vulkan_${ARGV0}.bench)")
	target_include_directories(vulkan_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)
	if (NOT NO_CHAMELEON MATCHES "1")
		chameleon_icd_test(${ARGV0} ${ARGV0} ${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6})
	endif()
endfunction()

function(vulkan_test_extra test_name test_exe)
	add_test(NAME vulkan_${ARGV0} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6} ${ARGV7})
	set(ENABLE_JSON "{\"target\": \"vulkan_${ARGV0}\"}")
	set_tests_properties(vulkan_${ARGV0} PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${TRACETOOLTESTS_TEST_ARGUMENTS}")
	if (NOT NO_CHAMELEON MATCHES "1")
		chameleon_icd_test(${ARGV0} ${ARGV1} ${ARGV2} ${ARGV3} ${ARGV4} ${ARGV5} ${ARGV6} ${ARGV7})
	endif()
endfunction()

if (NOT NO_GLES MATCHES "1")
gles_test(dummy_1)
gles_test(multisurface_1)
gles_test(multithread_1)
gles_test(multithread_2)
gles_test(multithread_3)
gles_test(bindbufferrange_1)
gles_test(compute_1)
gles_test(compute_2)
gles_test(compute_3)
gles_test(programs_1)
gles_test(imagetex_1)
gles_test(indirectdraw_1)
gles_test(indirectdraw_2)
gles_test(drawrange_1)
gles_test(drawrange_2)
gles_test(draw_1)
gles_test(draw_2)
gles_test(unused_vertex_attrib)
gles_test(multisample_1)
gles_test(vertexbuffer_1)
gles_test(khr_debug)
gles_test(extension_pack_es31a)
gles_test(copy_image_1)
gles_test(geometry_shader_1)
gles_test(khr_blend_equation_advanced)
gles_test(oes_sample_shading)
gles_test(ext_texture_border_clamp)
gles_test(oes_texture_stencil8)
gles_test(ext_gpu_shader5)
gles_test(ext_texture_sRGB_decode)
gles_test(ext_texture_buffer)
gles_test(ext_texture_cube_map_array)
gles_test(uninit_texture_1)
gles_test(uninit_texture_2)
gles_test(texsubimage3d)
endif()

if (NOT NO_VULKAN MATCHES "1")
vulkan_test(general)
vulkan_test(get_physical_device_properties2)
vulkan_test(format_query)
vulkan_test(bind_memory2)
vulkan_test(copy_commands2)
vulkan_test(create_renderpass2)
vulkan_test(multiview)
vulkan_test(synchronization2)
vulkan_test(strict_sync)
if (NOT WINDOWSYSTEM MATCHES "android")
vulkan_window_test(strict_sync_window)
endif()
vulkan_test(transform_feedback)
vulkan_test(shader_core_properties)
vulkan_test(shader_core_builtins)
vulkan_test(shader_instrumentation)
vulkan_test(device_fault)
vulkan_test(device_fault_ext)
if (NOT NO_CHAMELEON MATCHES "1")
	set_tests_properties(chameleon_icd_device_fault chameleon_icd_device_fault_ext PROPERTIES
		ENVIRONMENT_MODIFICATION "TOOLSTEST_NULL_RUN=set:0;CHAMELEON_DEVICE_LOST_AT_SUBMIT=set:0")
endif()
vulkan_test(opacity_micromap)
vulkan_test(pipeline_opacity_micromap)
vulkan_test_extra(general_test_2 general -V 2)
vulkan_test_extra(general_test_3 general -V 3)
vulkan_test(privatedata)
vulkan_test(privatedataext)
vulkan_test(init)
vulkan_test(copying_1)
vulkan_test_extra(copying_1_test_0_0 copying_1 -q 0 -m 0)
vulkan_test_extra(copying_1_test_1_0 copying_1 -q 1 -m 0 -c 5)
vulkan_test_extra(copying_1_test_2_0 copying_1 -q 2 -m 0)
vulkan_test_extra(copying_1_test_3_0 copying_1 -q 3 -m 0)
vulkan_test_extra(copying_1_test_4_0 copying_1 -q 4 -m 0)
vulkan_test_extra(copying_1_test_0_1 copying_1 -q 0 -m 1 -c 7)
vulkan_test_extra(copying_1_test_0_2 copying_1 -q 0 -m 0 -f 1)
vulkan_test_extra(copying_1_test_0_3 copying_1 -q 0 -m 2)
vulkan_test_extra(copying_1_test_0_4 copying_1 -q 0 -m 1 -DA)
vulkan_test_extra(copying_1_test_1_1 copying_1 -q 1 -m 1)
vulkan_test_extra(copying_1_test_2_1 copying_1 -q 2 -m 1)
vulkan_test_extra(copying_1_test_3_1 copying_1 -q 3 -m 1)
vulkan_test_extra(copying_1_test_4_1 copying_1 -q 4 -m 1)
vulkan_test_extra(copying_1_test_1_2 copying_1 -q 1 -m 2)
vulkan_test_extra(copying_1_test_2_2 copying_1 -q 2 -m 2)
vulkan_test_extra(copying_1_test_3_2 copying_1 -q 3 -m 2)
vulkan_test_extra(copying_1_test_4_2 copying_1 -q 4 -m 2 -b 1000)
vulkan_test_extra(copying_1_test_5_2 copying_1 -q 5 -m 1 -b 1000)
vulkan_test_extra(copying_1_test_6_0 copying_1 -V 0)
vulkan_test_extra(copying_1_test_6_1 copying_1 -V 2)
vulkan_test_extra(copying_1_test_6_2 copying_1 -V 2 -B -DA)
vulkan_test_extra(copying_1_test_6_3 copying_1 -V 3)

vulkan_test(thread_1)
vulkan_test(thread_2)
vulkan_test(thread_3)
vulkan_test(thread_4)
vulkan_test(memory_1)
vulkan_test(memory_1_1)
vulkan_test_extra(memory_1_1_test_3 memory_1_1 -V 3)
vulkan_test(memory_2)
vulkan_test(memory_2_1)
vulkan_test(dedicated_memory)
vulkan_test(linear_optimal_mix)
vulkan_test(as_1)
vulkan_test(as_2)
vulkan_test(as_3)
vulkan_test(as_populate_instance_buffer)
vulkan_test_extra(as_populate_instance_buffer_device_local as_populate_instance_buffer -dl)
vulkan_test(as_scatter_upload)
vulkan_test(as_4)
vulkan_test(as_5)
vulkan_test(as_6)
vulkan_test(as_7)
vulkan_test_build(as_compaction_lifetime)
vulkan_test(raytracing_1)
vulkan_test(raytracing_2)
vulkan_test(raytracing_3)
vulkan_test(raytracing_4)
vulkan_test(raytracing_5)
vulkan_test(raytracing_indirect_noop)
vulkan_test(raytracing_callable_bda)
vulkan_test(rayquery)
vulkan_test(raytracing_position)

vulkan_test(copying_2)
vulkan_test_extra(copying_2_test_0_0_0 copying_2 -q 0 -f 0 -m 0 -t 3)
vulkan_test_extra(copying_2_test_0_0_1 copying_2 -q 0 -f 0 -m 1 -t 3)
vulkan_test_extra(copying_2_test_0_0_2 copying_2 -q 0 -f 0 -m 2 -t 3)
vulkan_test_extra(copying_2_test_1_0_0 copying_2 -q 1 -f 0 -m 0 -t 3)
vulkan_test_extra(copying_2_test_1_1_0 copying_2 -q 1 -f 0 -m 1 -c 5 -t 3)
vulkan_test_extra(copying_2_test_1_1_1 copying_2 -q 1 -f 0 -m 2 -b 1000 -t 3)
vulkan_test_extra(copying_2_test_2_0_0 copying_2 -V 3) # vulkan 1.3 required

vulkan_test(copying_3)
vulkan_test_extra(copying_3_test_0 copying_3 -c 0 -t 3)
vulkan_test_extra(copying_3_test_1 copying_3 -c 1 -t 3)
vulkan_test_extra(copying_3_test_2 copying_3 -c 2 -t 3)

vulkan_test(nested_commandbuffers)

vulkan_test(tool_1)
vulkan_test(feature_1)
vulkan_test(feature_2)
vulkan_test(debug_marker)
vulkan_test(debug_report)
vulkan_test(debug_utils)

vulkan_test(compute_1)
add_custom_command(TARGET vulkan_compute_1 PRE_BUILD COMMAND rm -f test.bin)
vulkan_test_extra(vulkan_compute_1_test_0 compute_1 -pc) # pipelinecache, only use
vulkan_test_extra(vulkan_compute_1_test_1 compute_1 -pc -pcf ${CMAKE_CURRENT_BINARY_DIR}/test.bin) # +save
vulkan_test_extra(vulkan_compute_1_test_2 compute_1 -pc -pcf ${CMAKE_CURRENT_BINARY_DIR}/test.bin) # +read
vulkan_test_extra(vulkan_compute_1_test_3 compute_1 -I) # indirect
vulkan_test_extra(vulkan_compute_1_test_4 compute_1 -I -ioff 7) # indirect, offset
vulkan_test_extra(vulkan_compute_1_test_5 compute_1 -i) # image output

vulkan_test(compute_2)
vulkan_test_extra(vulkan_compute_2_test_0 compute_2 -q 1 -s 1)
vulkan_test_extra(vulkan_compute_2_test_m5 compute_2 -m5)
vulkan_test_extra(vulkan_compute_2_test_V4 compute_2 -V 4)

vulkan_test(compute_3)
vulkan_test_extra(vulkan_compute_3_test_0 compute_3 --times 3) # repeat
vulkan_test(compute_wait)
vulkan_test_extra(compute_wait_fence-status compute_wait --wait-type fence-status)
vulkan_test_extra(compute_wait_wait-fences compute_wait --wait-type wait-fences)
vulkan_test_extra(compute_wait_wait-semaphores compute_wait --wait-type wait-semaphores)
vulkan_test_extra(compute_wait_query-pool compute_wait --wait-type query-pool)
vulkan_test(memory_tracking_race)
vulkan_test_extra(memory_tracking_race_timeline memory_tracking_race --sync-type timeline-semaphore)
vulkan_test_extra(memory_tracking_race_barrier memory_tracking_race --sync-type pipeline-barrier)
vulkan_test_extra(memory_tracking_race_event memory_tracking_race --sync-type event)

vulkan_test(compute_device_generated)

vulkan_test(compute_shader_object)
vulkan_test(compute_bda_sc_shader_object)
vulkan_test_extra(compute_bda_sc_shader_object_multi_create_info compute_bda_sc_shader_object --multi-create-info)
vulkan_test(compute_shader_module_identifier)

vulkan_test(compute_descriptor_buffer)
vulkan_test(compute_descriptor_heap)
vulkan_test(descriptor_heap_ue_bindless)
vulkan_test(descriptor_heap_ue_raytracing)
vulkan_test(descriptor_buffer_double_copy)
vulkan_test(descriptor_heap_1)
vulkan_test(modern_triangle)
vulkan_test_extra(modern_triangle_address_commands modern_triangle -ac)
vulkan_test(descriptor_buffer_mutable_type)
vulkan_test(aztec_simulator_slow_compute)

vulkan_test(compute_aliasing)
vulkan_test(compute_bda_sc) # buffer device address through specialization constants
vulkan_test(compute_bda_sc_unhappy) # specialization constant BDA trace write-out edge cases
vulkan_test_extra(compute_bda_sc_unhappy_multi_create_info compute_bda_sc_unhappy --multi-create-info)
vulkan_test_extra(compute_bda_sc_unhappy_stage_pnext compute_bda_sc_unhappy --stage-pnext)
vulkan_test(compute_bda_pushconstant) # buffer device address through push constants
vulkan_test(compute_bda_ubo) # buffer device address through uniform buffer objects
vulkan_test_extra(compute_bda_ubo_1_test_1 compute_bda_ubo --ssbo)
vulkan_test(compute_bda_copying_address) # copying buffer device address
vulkan_test_extra(compute_bda_copying_address_gpu_driven compute_bda_copying_address --gpu-driven)
vulkan_test(compute_bda_copying_address_minimal) # reduced copying buffer device address repro
vulkan_test(deferred_1)
vulkan_test(pipelinecache_1)
vulkan_test(multidevice_1)
vulkan_test(multiinstance)
vulkan_test(stress_1)
vulkan_test(pnext_chain)
vulkan_test(mesh_1)
vulkan_test(aliasing_1)
vulkan_test(aliasing_2)
vulkan_test(aliasing_3)
vulkan_test(aliasing_4)
vulkan_test(aliasing_5)
vulkan_test(aliasing_6)
vulkan_test(render_pass_striped)
vulkan_test(buffer_bind_lifetime)
vulkan_test(timeline_semaphore_1)
vulkan_test(external_fence_fd)
vulkan_test(external_fence_fd_capabilities)
vulkan_test(external_fence_core_capabilities)
vulkan_test(external_memory_dma_buf)
vulkan_test(external_semaphore_fd)
vulkan_test(external_semaphore_fd_2)
vulkan_test(fence_delay)
vulkan_test(updatedescriptor_1)
vulkan_test(updatedescriptor_2)
vulkan_test(updatedescriptor_3)
vulkan_test(push_descriptor)
vulkan_test(push_descriptor_2)
if (NOT WINDOWSYSTEM MATCHES "android")
vulkan_test(host_image_copy)
endif()
vulkan_test(host_image_copy_ext)
vulkan_test(extended_dynamic_state3)
vulkan_test(dynamic_vertex_state)
vulkan_test(dynamic_rendering)
vulkan_test(device_generated_commands_1)
vulkan_test(pipeline_executable_properties)
vulkan_tensor_test(tensors_1)
vulkan_tensor_test(tensors_2)
vulkan_tensor_test(tensors_3)
vulkan_tensor_test(tensors_4)
vulkan_tensor_test(tensors_5)
vulkan_test(data_graph_optical_flow)
vulkan_test(pipeline_creation_cache_control)
vulkan_test(graphics_1)
vulkan_test(graphics_multi_draw)
vulkan_test(vkquake2)
vulkan_test(maintenance7)
vulkan_test(trace_helpers)
vulkan_test(anki_scene2)
vulkan_test(memory_tracking_1)
vulkan_test(memory_tracking_2)
vulkan_test_extra(memory_tracking_2_fill memory_tracking_2 --fill-buffer)
vulkan_test(device_memory_report)
vulkan_test(memory_budget)
vulkan_test(aliasing_multilevel_containment)
vulkan_test(device_local_memory)
vulkan_test(calibrated_timestamps)
vulkan_test(performance_counters)
vulkan_test(queue_remap_timeline)
vulkan_test_extra(queue_remap_timeline_3 queue_remap_timeline --queue-count 3)
vulkan_test(line_rasterization)

if (NOT MOCK_DRIVER MATCHES "1")
vulkan_test(cooperative_matrix)
vulkan_test(cooperative_matrix_math)
vulkan_test(address_remap_test_1)
vulkan_test(conditional_rendering)
endif()

vulkan_test(demo_bloom_minimal)
vulkan_test(demo_descriptor_buffer_minimal)
vulkan_test(demo_descriptor_heap_minimal)
vulkan_test(demo_descriptor_indexing)
vulkan_test(demo_graphics_pipeline_library)

if (NOT WINDOWSYSTEM MATCHES "android")
vulkan_window_test(window_1)
vulkan_window_test(multithreaded_swapchain)
vulkan_test(display)
vulkan_test(headless_surface)
vulkan_window_test(swapchain_maintenance1)
vulkan_window_test(surface_maintenance1)
vulkan_window_test(present_wait2)
endif()

# These are only built, not automatically run as part of the test suite
vulkan_test_build(memory_mprotect)

find_path(LITERT_LM_INCLUDE_DIR NAMES c/engine.h litert-lm/engine.h engine.h
	HINTS /opt/litert-lm/include $ENV{LITERT_LM_ROOT}/include
)
find_library(LITERT_LM_LIBRARY NAMES litert-lm
	HINTS /opt/litert-lm/lib $ENV{LITERT_LM_ROOT}/lib
)

if (LITERT_LM_INCLUDE_DIR AND LITERT_LM_LIBRARY)
	message(STATUS "Found LiteRT-LM: ${LITERT_LM_LIBRARY}")

	add_library(litert_common STATIC
		src/litert_common.cpp
		src/litert_common.h
		src/util.cpp
		src/util.h
	)
	target_include_directories(litert_common PUBLIC
		${PROJECT_SOURCE_DIR}
		${PROJECT_SOURCE_DIR}/src
		${PROJECT_SOURCE_DIR}/include
		${LITERT_LM_INCLUDE_DIR}
	)
	target_link_libraries(litert_common PUBLIC ${LITERT_LM_LIBRARY} Threads::Threads)
	set_target_properties(litert_common PROPERTIES BUILD_RPATH "/opt/litert-lm/lib;${LITERT_LM_INCLUDE_DIR}/../lib")

	function(litert_test_build test_name)
		add_executable(litert_${ARGV0} src/litert_${ARGV0}.cpp)
		target_link_libraries(litert_${ARGV0} PRIVATE litert_common)
		target_compile_definitions(litert_${ARGV0} PUBLIC ${IT_DEFINES})
		set_target_properties(litert_${ARGV0} PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
		target_include_directories(litert_${ARGV0} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/src)
		install(TARGETS litert_${ARGV0} DESTINATION tests)
	endfunction()

	function(litert_test test_name)
		litert_test_build(${ARGV0})
		add_test(NAME litert_${ARGV0}_gpu COMMAND ${CMAKE_CURRENT_BINARY_DIR}/litert_${ARGV0} --backend gpu)
		add_test(NAME litert_${ARGV0}_cpu COMMAND ${CMAKE_CURRENT_BINARY_DIR}/litert_${ARGV0} --backend cpu)
		set(ENABLE_JSON "{\"target\": \"litert_${ARGV0}\"}")
		set_tests_properties(litert_${ARGV0}_gpu PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${LITERT_TEST_ARGUMENTS}")
		set_tests_properties(litert_${ARGV0}_cpu PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${LITERT_TEST_ARGUMENTS}")
		file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/litert_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
		install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/litert_${ARGV0}.bench DESTINATION tests)
		install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/litert_${ARGV0}.bench ${SYMLINK_DIR}/litert_${ARGV0}.bench)")
	endfunction()

	litert_test(minimal)

	vulkan_test_build(llm_pingpong)
	target_link_libraries(vulkan_llm_pingpong PRIVATE litert_common)
	add_test(NAME vulkan_llm_pingpong COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_llm_pingpong)
	set(ENABLE_JSON "{\"target\": \"vulkan_llm_pingpong\"}")
	set_tests_properties(vulkan_llm_pingpong PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};${TRACETOOLTESTS_TEST_ARGUMENTS}")
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_llm_pingpong.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/vulkan_llm_pingpong.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/vulkan_llm_pingpong.bench ${SYMLINK_DIR}/vulkan_llm_pingpong.bench)")
else()
	message(STATUS "LiteRT-LM not found. Skipping litert tests and vulkan_llm_pingpong.")
endif()

add_executable(vulkan_featuretest src/vulkan_feature.cpp src/usagetracker/vulkan_feature_detect.h src/usagetracker/vulkan_feature_detect.cpp)
target_link_libraries(vulkan_featuretest Threads::Threads)
set_target_properties(vulkan_featuretest PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
add_test(NAME vulkan_feature_test COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_featuretest)
set_tests_properties(vulkan_feature_test PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "${TRACETOOLTESTS_TEST_ARGUMENTS}")
target_include_directories(vulkan_featuretest PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)

if (NOT NO_CHAMELEON MATCHES "1")
if(CMAKE_NM)
	set(CHAMELEON_NM_EXECUTABLE "${CMAKE_NM}")
else()
	find_program(CHAMELEON_NM_EXECUTABLE NAMES nm llvm-nm REQUIRED)
endif()

file(STRINGS "${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include/vulkan/vulkan_core.h" VULKAN_HEADER_VERSION_LINE REGEX "^#define VK_HEADER_VERSION [0-9]+$")
string(REGEX MATCH "[0-9]+$" CHAMELEON_VULKAN_HEADER_PATCH "${VULKAN_HEADER_VERSION_LINE}")
set(CHAMELEON_ICD_API_VERSION "1.4.${CHAMELEON_VULKAN_HEADER_PATCH}")
math(EXPR CHAMELEON_ICD_LIBRARY_ARCH_BITS "${CMAKE_SIZEOF_VOID_P} * 8")
set(CHAMELEON_ICD_LIBRARY_ARCH "${CHAMELEON_ICD_LIBRARY_ARCH_BITS}")
set(CHAMELEON_ICD_LIBRARY_PATH "${CMAKE_CURRENT_BINARY_DIR}/libchameleon_icd.so")
configure_file(${PROJECT_SOURCE_DIR}/cmake/chameleon_icd.json.in ${CHAMELEON_ICD_JSON} @ONLY)

set(CHAMELEON_AUTOGEN_OUTPUTS
	${CHAMELEON_GENERATED_DIR}/vulkan_auto.cpp
	${CHAMELEON_GENERATED_DIR}/vulkan_auto.h
	${CHAMELEON_GENERATED_DIR}/vkjson.cpp
	${CHAMELEON_GENERATED_DIR}/vkjson.h
)

add_custom_command(
	OUTPUT ${CHAMELEON_AUTOGEN_OUTPUTS}
	COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/chameleon_gen.py
	COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/json.py
	WORKING_DIRECTORY ${CHAMELEON_GENERATED_DIR}
	DEPENDS
		${PROJECT_SOURCE_DIR}/scripts/chameleon_gen.py
		${PROJECT_SOURCE_DIR}/scripts/json.py
		${PROJECT_SOURCE_DIR}/scripts/vulkan_spec.py
		${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/registry/vk.xml
		${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/registry/video.xml
	VERBATIM
)

add_custom_target(chameleon_codegen DEPENDS ${CHAMELEON_AUTOGEN_OUTPUTS})
add_dependencies(chameleon_codegen tracetooltests_tostring_codegen)

set(CHAMELEON_COMMON_SOURCES
	src/chameleon/json_util.cpp
	src/chameleon/json_util.h
	src/chameleon/util.cpp
	src/chameleon/util.h
	src/chameleon/vulkan_defs.cpp
	src/chameleon/vulkan_defs.h
	src/chameleon/vulkan.cpp
	src/chameleon/commandbuffer.cpp
	src/chameleon/commandbuffer.h
	${CHAMELEON_GENERATED_DIR}/vulkan_auto.cpp
	${CHAMELEON_GENERATED_DIR}/vulkan_auto.h
	${CHAMELEON_GENERATED_DIR}/vkjson.cpp
	${CHAMELEON_GENERATED_DIR}/vkjson.h
)

set(CHAMELEON_FULL_SOURCES
	${CHAMELEON_COMMON_SOURCES}
	src/chameleon/vulkan_print.cpp
	src/chameleon/vulkan_print.h
	${CHAMELEON_GENERATED_DIR}/tostring.cpp
	${CHAMELEON_GENERATED_DIR}/tostring.h
)

set(CHAMELEON_INCLUDE_DIRS
	${CHAMELEON_GENERATED_DIR}
	${PROJECT_SOURCE_DIR}/src/chameleon
	${PROJECT_SOURCE_DIR}/include
	${PROJECT_SOURCE_DIR}
	${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include
	${PROJECT_SOURCE_DIR}/external/OpenCL-Headers
	${CHAMELEON_JSONCPP_DIR}
)

set(CHAMELEON_PLATFORM_DEFINES VK_USE_PLATFORM_XCB_KHR VK_USE_PLATFORM_XLIB_KHR VK_USE_PLATFORM_WAYLAND_KHR)
set(CHAMELEON_COMPILE_OPTIONS
	-Wall
	-g
	-std=c++20
	-Werror
	-Wshadow
	-fvisibility=hidden
	-fno-strict-aliasing
	-Wno-unused-variable
	-Wno-unused-but-set-variable
)
if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
	set_source_files_properties(${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp PROPERTIES COMPILE_OPTIONS "-Wno-shadow;-Wno-error=shadow;-Wno-maybe-uninitialized;-Wno-error=maybe-uninitialized")
else()
	set_source_files_properties(${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp PROPERTIES COMPILE_OPTIONS "-Wno-shadow;-Wno-error=shadow")
endif()

add_library(chameleon_icd SHARED ${CHAMELEON_FULL_SOURCES} ${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp)
add_dependencies(chameleon_icd chameleon_codegen)
target_compile_options(chameleon_icd PRIVATE ${CHAMELEON_COMPILE_OPTIONS})
target_compile_definitions(chameleon_icd PRIVATE CHAMELEON_DEFAULT_GPU_PATH="${CHAMELEON_DEFAULT_GPU_PATH}" ${CHAMELEON_PLATFORM_DEFINES})
target_include_directories(chameleon_icd PRIVATE ${CHAMELEON_INCLUDE_DIRS})
target_link_options(chameleon_icd PRIVATE -Wl,-Bsymbolic-functions -Wl,--no-undefined)
set_target_properties(chameleon_icd PROPERTIES OUTPUT_NAME chameleon_icd)

add_library(chameleon_icd_light SHARED ${CHAMELEON_COMMON_SOURCES} ${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp)
add_dependencies(chameleon_icd_light chameleon_codegen)
target_compile_options(chameleon_icd_light PRIVATE ${CHAMELEON_COMPILE_OPTIONS})
target_compile_definitions(chameleon_icd_light PRIVATE FAST CHAMELEON_DEFAULT_GPU_PATH="${CHAMELEON_DEFAULT_GPU_PATH}" ${CHAMELEON_PLATFORM_DEFINES})
target_include_directories(chameleon_icd_light PRIVATE ${CHAMELEON_INCLUDE_DIRS})
target_link_options(chameleon_icd_light PRIVATE -Wl,-Bsymbolic-functions -Wl,--no-undefined)
set_target_properties(chameleon_icd_light PROPERTIES OUTPUT_NAME chameleon_icd_light)

add_executable(chameleon_loader_icd_smoketest src/chameleon/loader_icd_smoketest.cpp)
add_dependencies(chameleon_loader_icd_smoketest chameleon_icd)
target_include_directories(chameleon_loader_icd_smoketest PRIVATE ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include)
target_link_libraries(chameleon_loader_icd_smoketest PRIVATE ${CMAKE_DL_LIBS})
target_compile_options(chameleon_loader_icd_smoketest PRIVATE -Wall -g -std=c++20 -Werror)
add_test(NAME chameleon_loader_icd_smoke COMMAND ${CMAKE_CURRENT_BINARY_DIR}/chameleon_loader_icd_smoketest)
set_tests_properties(chameleon_loader_icd_smoke PROPERTIES ENVIRONMENT "VK_DRIVER_FILES=${CHAMELEON_ICD_JSON};CHAMELEON_GPU=${CHAMELEON_DEFAULT_GPU_PATH}" LABELS "chameleon;icd")

add_executable(chameleon_device_fault_test src/chameleon/device_fault_test.cpp)
add_dependencies(chameleon_device_fault_test chameleon_icd)
target_include_directories(chameleon_device_fault_test PRIVATE ${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include)
target_link_libraries(chameleon_device_fault_test PRIVATE ${Vulkan_LIBRARY})
target_compile_options(chameleon_device_fault_test PRIVATE -Wall -g -std=c++20 -Werror)
add_test(NAME chameleon_device_fault COMMAND ${CMAKE_CURRENT_BINARY_DIR}/chameleon_device_fault_test)
set_tests_properties(chameleon_device_fault PROPERTIES ENVIRONMENT "VK_DRIVER_FILES=${CHAMELEON_ICD_JSON};CHAMELEON_GPU=${CHAMELEON_DEFAULT_GPU_PATH}" LABELS "chameleon;icd")

add_test(NAME chameleon_vulkancore_1_4_general COMMAND ${CMAKE_CURRENT_BINARY_DIR}/vulkan_general --gpu)
set(ENABLE_JSON "{\"target\": \"chameleon_vulkancore_1_4_general\"}")
set_tests_properties(chameleon_vulkancore_1_4_general PROPERTIES
	SKIP_RETURN_CODE 77
	ENVIRONMENT "VK_DRIVER_FILES=${CHAMELEON_ICD_JSON};VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation;BENCHMARKING_ENABLE_JSON=${ENABLE_JSON};CHAMELEON_GPU=${CHAMELEON_VULKANCORE_1_4_GPU_PATH};${TRACETOOLTESTS_TEST_ARGUMENTS}"
	LABELS "chameleon;icd")

add_custom_target(chameleon DEPENDS
	chameleon_icd
	chameleon_icd_light
	chameleon_loader_icd_smoketest
	chameleon_device_fault_test
	chameleon_icd_init
	chameleon_icd_general
	chameleon_icd_multiinstance
	chameleon_icd_window_1
)

add_custom_target(chameleon_validate ALL
	COMMAND ${CMAKE_COMMAND} -DNM_EXECUTABLE=${CHAMELEON_NM_EXECUTABLE} -DINPUT_LIB=$<TARGET_FILE:chameleon_icd> -P ${PROJECT_SOURCE_DIR}/cmake/validate_chameleon_symbols.cmake
	COMMAND ${CMAKE_COMMAND} -DNM_EXECUTABLE=${CHAMELEON_NM_EXECUTABLE} -DINPUT_LIB=$<TARGET_FILE:chameleon_icd_light> -P ${PROJECT_SOURCE_DIR}/cmake/validate_chameleon_symbols.cmake
	DEPENDS chameleon_icd chameleon_icd_light
	USES_TERMINAL
	VERBATIM
)

endif() # chameleon
endif() # vulkan

if (NOT NO_CL MATCHES "1" AND NOT NO_CHAMELEON MATCHES "1")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
if(CMAKE_NM)
	set(CHAMELEON_OPENCL_NM_EXECUTABLE "${CMAKE_NM}")
else()
	find_program(CHAMELEON_OPENCL_NM_EXECUTABLE NAMES nm llvm-nm REQUIRED)
endif()

set(CHAMELEON_OPENCL_LIBRARY_PATH "${CMAKE_CURRENT_BINARY_DIR}/libchameleon_opencl.so")
configure_file(${PROJECT_SOURCE_DIR}/cmake/chameleon_opencl.icd.in ${CHAMELEON_OPENCL_ICD} @ONLY)

set(CHAMELEON_OPENCL_AUTOGEN_OUTPUTS
	${CHAMELEON_GENERATED_DIR}/opencl_auto.cpp
	${CHAMELEON_GENERATED_DIR}/opencl_auto.h
)
add_custom_command(
	OUTPUT ${CHAMELEON_OPENCL_AUTOGEN_OUTPUTS}
	COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/scripts/opencl_gen.py
	WORKING_DIRECTORY ${CHAMELEON_GENERATED_DIR}
	DEPENDS
		${PROJECT_SOURCE_DIR}/scripts/opencl_gen.py
		${PROJECT_SOURCE_DIR}/scripts/opencl_spec.py
		${PROJECT_SOURCE_DIR}/external/OpenCL-Docs/xml/cl.xml
	VERBATIM
)
add_custom_target(chameleon_opencl_codegen DEPENDS ${CHAMELEON_OPENCL_AUTOGEN_OUTPUTS})

set(CHAMELEON_OPENCL_COMPILE_OPTIONS
	-Wall
	-g
	-std=c++20
	-Werror
	-Wshadow
	-fvisibility=hidden
	-Wno-deprecated-declarations
)
if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
	set_source_files_properties(${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp PROPERTIES COMPILE_OPTIONS "-Wno-shadow;-Wno-error=shadow;-Wno-maybe-uninitialized;-Wno-error=maybe-uninitialized")
else()
	set_source_files_properties(${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp PROPERTIES COMPILE_OPTIONS "-Wno-shadow;-Wno-error=shadow")
endif()

add_library(chameleon_opencl_icd SHARED
	src/chameleon/opencl.cpp
	src/chameleon/opencl_defs.h
	src/chameleon/json_util.cpp
	src/chameleon/json_util.h
	${CHAMELEON_OPENCL_AUTOGEN_OUTPUTS}
	${TRACETOOLTESTS_TOSTRING_OUTPUTS}
	${CHAMELEON_JSONCPP_DIR}/jsoncpp.cpp
)
add_dependencies(chameleon_opencl_icd chameleon_opencl_codegen tracetooltests_tostring_codegen)
target_compile_options(chameleon_opencl_icd PRIVATE ${CHAMELEON_OPENCL_COMPILE_OPTIONS})
target_compile_definitions(chameleon_opencl_icd PRIVATE CL_TARGET_OPENCL_VERSION=300 CHAMELEON_DEFAULT_OPENCL_GPU_PATH="${CHAMELEON_DEFAULT_OPENCL_GPU_PATH}")
target_include_directories(chameleon_opencl_icd PRIVATE
	${CHAMELEON_GENERATED_DIR}
	${PROJECT_SOURCE_DIR}/src/chameleon
	${PROJECT_SOURCE_DIR}/include
	${PROJECT_SOURCE_DIR}/external/OpenCL-Headers
	${PROJECT_SOURCE_DIR}/external/Vulkan-Headers/include
	${CHAMELEON_JSONCPP_DIR}
)
target_link_options(chameleon_opencl_icd PRIVATE -Wl,-Bsymbolic-functions -Wl,--no-undefined)
set_target_properties(chameleon_opencl_icd PROPERTIES OUTPUT_NAME chameleon_opencl)

add_executable(chameleon_opencl_loader_icd_smoketest src/chameleon/opencl_loader_icd_smoketest.cpp)
add_dependencies(chameleon_opencl_loader_icd_smoketest chameleon_opencl_icd)
target_compile_definitions(chameleon_opencl_loader_icd_smoketest PRIVATE CL_TARGET_OPENCL_VERSION=300)
target_compile_options(chameleon_opencl_loader_icd_smoketest PRIVATE -Wall -g -std=c++20 -Werror -Wno-deprecated-declarations)
target_include_directories(chameleon_opencl_loader_icd_smoketest PRIVATE ${PROJECT_SOURCE_DIR}/external/OpenCL-Headers)
target_link_libraries(chameleon_opencl_loader_icd_smoketest PRIVATE OpenCL)
add_test(NAME chameleon_opencl_loader_icd_smoke COMMAND ${CMAKE_CURRENT_BINARY_DIR}/chameleon_opencl_loader_icd_smoketest)
set_tests_properties(chameleon_opencl_loader_icd_smoke PROPERTIES
	ENVIRONMENT "OCL_ICD_VENDORS=${CHAMELEON_OPENCL_ICD};CHAMELEON_GPU=${CHAMELEON_DEFAULT_OPENCL_GPU_PATH}"
	LABELS "chameleon;opencl;icd")

add_custom_target(chameleon_opencl DEPENDS chameleon_opencl_icd chameleon_opencl_loader_icd_smoketest)
add_custom_target(chameleon_opencl_validate ALL
	COMMAND ${CMAKE_COMMAND} -DNM_EXECUTABLE=${CHAMELEON_OPENCL_NM_EXECUTABLE} -DINPUT_LIB=$<TARGET_FILE:chameleon_opencl_icd> -P ${PROJECT_SOURCE_DIR}/cmake/validate_chameleon_opencl_symbols.cmake
	DEPENDS chameleon_opencl_icd
	USES_TERMINAL
	VERBATIM
)
endif()

function(cl_test_build test_name cl_version)
	add_executable(opencl_${ARGV0}_v${ARGV1} src/opencl_${ARGV0}.cpp src/opencl_common.cpp src/opencl_common.h src/util.cpp src/util.h)
	target_link_libraries(opencl_${ARGV0}_v${ARGV1} PRIVATE OpenCL Threads::Threads)
	target_compile_definitions(opencl_${ARGV0}_v${ARGV1} PUBLIC ${IT_DEFINES} CL_TARGET_OPENCL_VERSION=${ARGV1})
	set_target_properties(opencl_${ARGV0}_v${ARGV1} PROPERTIES COMPILE_FLAGS ${IT_CFLAGS})
	target_include_directories(opencl_${ARGV0}_v${ARGV1} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/OpenCL-Headers)
	install(TARGETS opencl_${ARGV0}_v${ARGV1} DESTINATION tests)
endfunction()

function(cl_test test_name cl_version)
	cl_test_build(${ARGV0} ${ARGV1})
	add_test(NAME opencl_${ARGV0}_v${ARGV1}_gpu COMMAND ${CMAKE_CURRENT_BINARY_DIR}/opencl_${ARGV0}_v${ARGV1} --gpu)
	add_test(NAME opencl_${ARGV0}_v${ARGV1}_cpu COMMAND ${CMAKE_CURRENT_BINARY_DIR}/opencl_${ARGV0}_v${ARGV1} --cpu)
	set(ENABLE_JSON "{\"target\": \"opencl_${ARGV0}\"}")
	set_tests_properties(opencl_${ARGV0}_v${ARGV1}_gpu PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "BENCHMARKING_ENABLE_JSON=${ENABLE_JSON}")
	set_tests_properties(opencl_${ARGV0}_v${ARGV1}_cpu PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "BENCHMARKING_ENABLE_JSON=${ENABLE_JSON}")
	file(COPY ${PROJECT_SOURCE_DIR}/benchmarking/opencl_${ARGV0}.bench DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
	install(FILES ${PROJECT_SOURCE_DIR}/benchmarking/opencl_${ARGV0}.bench DESTINATION tests)
	install(CODE "execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_INSTALL_PREFIX}/tests/opencl_${ARGV0}.bench ${SYMLINK_DIR}/opencl_${ARGV0}.bench)")
	target_include_directories(opencl_${ARGV0}_v${ARGV1} PUBLIC ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/external/OpenCL-Headers ${PROJECT_SOURCE_DIR}/external/SPIRV-Headers/include)
endfunction()

function(cl_vulkan_test test_name cl_version)
	cl_test(${ARGV0} ${ARGV1})
	target_link_libraries(opencl_${ARGV0}_v${ARGV1} PRIVATE vulkan_common ${Vulkan_LIBRARY})
endfunction()

if (NOT NO_CL MATCHES "1")
cl_test(basic_1 100) # Simple OpenCL 1.0 test
cl_test(basic_1 200) # Simple OpenCL 2.0 test
cl_test(basic_1 300) # Simple OpenCL 3.0 test
cl_test(api_contract 300) # OpenCL ICD object and deprecated entry-point contract
cl_test(add_numbers 300) # Sum 64 floats using work-group local memory
target_compile_options(opencl_api_contract_v300 PRIVATE -Wno-deprecated-declarations)
if (NOT NO_VULKAN MATCHES "1")
cl_vulkan_test(vulkan_interop_1 300)
endif()
if (NOT NO_CHAMELEON MATCHES "1")
foreach(CL_VERSION 100 200 300)
	add_test(NAME chameleon_opencl_basic_v${CL_VERSION} COMMAND ${CMAKE_CURRENT_BINARY_DIR}/opencl_basic_1_v${CL_VERSION} --gpu)
	set_tests_properties(chameleon_opencl_basic_v${CL_VERSION} PROPERTIES
		ENVIRONMENT "OCL_ICD_VENDORS=${CHAMELEON_OPENCL_ICD};CHAMELEON_GPU=${CHAMELEON_DEFAULT_OPENCL_GPU_PATH};TOOLSTEST_NULL_RUN=1"
		LABELS "chameleon;opencl;icd")
endforeach()
add_dependencies(chameleon_opencl
	opencl_basic_1_v100
	opencl_basic_1_v200
	opencl_basic_1_v300
	opencl_api_contract_v300)
add_test(NAME chameleon_opencl_api_contract COMMAND ${CMAKE_CURRENT_BINARY_DIR}/opencl_api_contract_v300 --gpu)
set_tests_properties(chameleon_opencl_api_contract PROPERTIES
	ENVIRONMENT "OCL_ICD_VENDORS=${CHAMELEON_OPENCL_ICD};CHAMELEON_GPU=${CHAMELEON_DEFAULT_OPENCL_GPU_PATH};TOOLSTEST_NULL_RUN=0"
	LABELS "chameleon;opencl;icd")
endif()
endif()
