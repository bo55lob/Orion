cmake_minimum_required(VERSION 3.24)

project(Orion LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(SDL2 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

if(TARGET SDL2::SDL2)
    set(ORION_SDL_TARGET SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    set(ORION_SDL_TARGET SDL2::SDL2-static)
else()
    message(FATAL_ERROR
        "SDL2 was found, but it did not define SDL2::SDL2 or SDL2::SDL2-static. "
        "Install SDL2 development files or configure with the vcpkg toolchain.")
endif()

# Compile GLSL into SPIR-V as part of the normal build. Prefer the compiler
# installed with the active Vulkan SDK, then fall back to PATH.
find_program(ORION_GLSLC
    NAMES glslc
    HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
)
if(NOT ORION_GLSLC)
    message(FATAL_ERROR
        "glslc was not found. Install the Vulkan SDK and ensure VULKAN_SDK is set.")
endif()

set(ORION_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${ORION_SHADER_OUTPUT_DIR}")

set(ORION_SHADER_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.vert"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/triangle.frag"
)
set(ORION_SHADER_BINARIES)
foreach(SHADER ${ORION_SHADER_SOURCES})
    get_filename_component(SHADER_NAME "${SHADER}" NAME)
    set(SPIRV "${ORION_SHADER_OUTPUT_DIR}/${SHADER_NAME}.spv")
    add_custom_command(
        OUTPUT "${SPIRV}"
        COMMAND "${ORION_GLSLC}" "${SHADER}" -o "${SPIRV}"
        DEPENDS "${SHADER}"
        COMMENT "Compiling shader ${SHADER_NAME} to SPIR-V"
        VERBATIM
    )
    list(APPEND ORION_SHADER_BINARIES "${SPIRV}")
endforeach()
add_custom_target(OrionShaders DEPENDS ${ORION_SHADER_BINARIES})

add_executable(Orion
    src/main.cpp
    src/renderer/EditorUI.cpp
    src/third_party/imgui_impl_sdl2.cpp
    src/window/WindowManager.cpp
    src/vulkan/VulkanDevice.cpp
    src/vulkan/SwapchainManager.cpp
    src/vulkan/CommandBufferPool.cpp
    src/vulkan/RenderPipelineManager.cpp
    src/vulkan/ResourceManager.cpp
    src/vulkan/BufferManager.cpp
)
add_dependencies(Orion OrionShaders)

target_include_directories(Orion PRIVATE src)
target_compile_definitions(Orion PRIVATE
    SDL_MAIN_HANDLED
    ORION_SHADER_DIR="${ORION_SHADER_OUTPUT_DIR}"
)
target_link_libraries(Orion PRIVATE Vulkan::Vulkan ${ORION_SDL_TARGET} imgui::imgui)

if(MSVC)
    target_compile_options(Orion PRIVATE /W4 /permissive-)
else()
    target_compile_options(Orion PRIVATE -Wall -Wextra -Wpedantic)
endif()
