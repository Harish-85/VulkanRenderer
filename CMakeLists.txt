cmake_minimum_required(VERSION 4.1)
project(VulkanRenderer)

set(CMAKE_CXX_STANDARD 23)

find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

add_executable(VulkanRenderer main.cpp)
target_link_libraries( VulkanRenderer PRIVATE Vulkan::Vulkan glfw glm)



message("test2")

function(add_slang_shader_target TARGET)
    cmake_parse_arguments("SHADER" "" "" "SOURCES" ${ARGN})
    set(SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
    set(ENTRY_POINTS -entry vertMain -entry fragMain)

    message("doing shader comp")
    add_custom_command(
            OUTPUT ${SHADER_DIR}/slang.spv

            COMMAND ${CMAKE_COMMAND} -E make_directory ${SHADER_DIR}
            COMMAND slangc ${SHADER_SOURCES} -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name ${ENTRY_POINTS} -o slang.spv
            WORKING_DIRECTORY ${SHADER_DIR}

            DEPENDS ${SHADER_SOURCES}
            COMMENT "COMPILING SHADERS"
            VERBATIM
    )

    add_custom_target( ${TARGET} DEPENDS ${SHADER_DIR}/slang.spv)

endfunction()

message("starting shader comp")

add_slang_shader_target(SHADERS SOURCES ${CMAKE_SOURCE_DIR}/shaders/shader.slang)
add_dependencies(VulkanRenderer SHADERS)

