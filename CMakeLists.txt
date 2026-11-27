cmake_minimum_required(VERSION 3.24)

project(Orion LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(SDL2 CONFIG REQUIRED)

if(TARGET SDL2::SDL2)
    set(ORION_SDL_TARGET SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    set(ORION_SDL_TARGET SDL2::SDL2-static)
else()
    message(FATAL_ERROR
        "SDL2 was found, but it did not define SDL2::SDL2 or SDL2::SDL2-static. "
        "Install SDL2 development files or configure with the vcpkg toolchain.")
endif()

add_executable(Orion
    src/main.cpp
    src/window/WindowManager.cpp
    src/vulkan/VulkanDevice.cpp
    src/vulkan/SwapchainManager.cpp
    src/vulkan/CommandBufferPool.cpp
    src/vulkan/RenderPipelineManager.cpp
    src/vulkan/ResourceManager.cpp
)

target_include_directories(Orion PRIVATE src)
target_compile_definitions(Orion PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(Orion PRIVATE Vulkan::Vulkan ${ORION_SDL_TARGET})

if(MSVC)
    target_compile_options(Orion PRIVATE /W4 /permissive-)
else()
    target_compile_options(Orion PRIVATE -Wall -Wextra -Wpedantic)
endif()
