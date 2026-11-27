# Orion

Orion is an experimental C++ Vulkan engine skeleton using SDL2.

## Requirements

- CMake 3.24 or newer
- A C++17 compiler
- Vulkan SDK / Vulkan loader and headers
- SDL2 development package exposing the CMake target `SDL2::SDL2`

On Windows, install the Vulkan SDK and SDL2 development files, and ensure CMake can discover both packages. If using vcpkg, configure CMake with your vcpkg toolchain file.

## Configure and build

From the repository root:

```powershell
cmake -S . -B build
cmake --build build --config Debug
```

Run the executable from the repository root so relative shader paths (when added) can be resolved consistently.

## Current status

The build configuration and several compile-blocking issues are being repaired on the `fix/build-and-initialization` branch. This is not yet a complete renderer: Vulkan surface creation, swapchain images/views/framebuffers, graphics pipeline creation, texture upload, shader compilation integration, and the frame loop still need implementation. A successful build must not be interpreted as proof that the engine can render a frame.
