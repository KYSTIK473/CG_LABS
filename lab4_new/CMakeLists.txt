cmake_minimum_required(VERSION 3.20)
project(lab4 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Vulkan REQUIRED)
find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin" REQUIRED)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
set(imgui_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
add_library(lab_support STATIC
    third_party/vk-bootstrap/src/VkBootstrap.cpp
    ${imgui_dir}/imgui.cpp
    ${imgui_dir}/imgui_draw.cpp
    ${imgui_dir}/imgui_widgets.cpp
    ${imgui_dir}/imgui_tables.cpp
    ${imgui_dir}/backends/imgui_impl_glfw.cpp
    ${imgui_dir}/backends/imgui_impl_vulkan.cpp)
target_include_directories(lab_support PUBLIC ${imgui_dir} ${imgui_dir}/backends
    third_party/vk-bootstrap/src third_party/vma/include third_party/stb)
target_link_libraries(lab_support PUBLIC glfw Vulkan::Vulkan ${CMAKE_DL_LIBS})


add_executable(${PROJECT_NAME} source/main.cpp source/application.cpp
    source/graphics_internal.cpp source/graphics.cpp source/resources.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE lab_support)
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /utf-8)
endif()

set(runtime_dir "${CMAKE_BINARY_DIR}/$<CONFIG>")
set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${runtime_dir}")
foreach(shader IN ITEMS hexahedron.vert hexahedron.frag shadow.vert)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}")
    set(output "${runtime_dir}/shaders/${shader}.spv")
    add_custom_command(OUTPUT "${output}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${runtime_dir}/shaders"
        COMMAND "${GLSLC}" "${input}" -o "${output}"
        DEPENDS "${input}" VERBATIM)
    list(APPEND resources "${output}")
endforeach()
set(logo_output "${runtime_dir}/assets/mai.png")
add_custom_command(OUTPUT "${logo_output}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${runtime_dir}/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/mai.png" "${logo_output}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/mai.png" VERBATIM)
list(APPEND resources "${logo_output}")
add_custom_target(lab_resources DEPENDS ${resources})
add_dependencies(${PROJECT_NAME} lab_resources)
