# Orion

Orion is an experimental C++17 Vulkan engine skeleton using SDL2.

## Requirements

- CMake 3.24 or newer
- Visual Studio 2022/2026 with the **Desktop development with C++** workload, or another C++17 compiler
- Vulkan SDK (includes Vulkan headers, loader, and validation tools)
- vcpkg for the SDL2 dependency (or an SDL2 development package discoverable by CMake)

## Windows setup

1. Install the Vulkan SDK from the official LunarG website.
2. Install [vcpkg](https://github.com/microsoft/vcpkg) and note its local directory.
3. Open a PowerShell terminal at the Orion repository root.

The repository includes a vcpkg manifest for SDL2. Replace the example path below with your actual vcpkg directory:

```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug
```

If SDL2 is already installed and its CMake package is discoverable, the toolchain file can be omitted. If configuration fails, copy the complete CMake error output; it usually identifies which dependency or package configuration is missing.

## Current status

The `fix/build-and-initialization` branch addresses several compile blockers and adds CMake configuration. It is **not yet a complete renderer**: Vulkan surface creation, swapchain images/views/framebuffers, graphics pipeline creation, texture upload, shader compilation integration, and the frame loop still need implementation. A successful build does not yet mean Orion can render a frame.
