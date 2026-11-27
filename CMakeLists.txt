cmake_minimum_required(VERSION 3.24)

project(Orion LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)
find_package(SDL2 CONFIG REQUIRED)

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
target_link_libraries(Orion PRIVATE Vulkan::Vulkan SDL2::SDL2)

if(MSVC)
    target_compile_options(Orion PRIVATE /W4 /permissive-)
else()
    target_compile_options(Orion PRIVATE -Wall -Wextra -Wpedantic)
endif()
