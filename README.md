# Orion

Orion is an experimental C++17 Vulkan engine skeleton using SDL2.

## Requirements

- CMake 3.24 or newer
- Visual Studio with the **Desktop development with C++** workload, or another C++17 compiler
- Vulkan SDK (Vulkan headers, loader, and development tools)
- vcpkg for SDL2, or an SDL2 development package discoverable by CMake

## Windows setup

1. Install the Vulkan SDK from the official LunarG website.
2. Install [vcpkg](https://github.com/microsoft/vcpkg) and note its local directory.
3. Open PowerShell at the repository root. The included `vcpkg.json` manifest declares SDL2.

Replace the example path with your actual vcpkg directory:

```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug
```

If SDL2 is already installed and its CMake package is discoverable, the toolchain file may be omitted. If configuration or compilation fails, copy the full error output.

## Current status

The build setup and merge-conflict markers in several source files have been repaired. This is **not yet a complete renderer**: Vulkan surface creation, swapchain images/views/framebuffers, graphics pipeline creation, texture upload, shader compilation integration, and the frame loop still need implementation. A successful build does not mean Orion can render a frame.
