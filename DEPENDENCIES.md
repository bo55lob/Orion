# Dependencies

Orion is a C++ Vulkan project built with CMake and vcpkg.

## Build dependencies

- [SDL2](https://github.com/libsdl-org/SDL) — windowing and input; zlib licence.
- [Dear ImGui](https://github.com/ocornut/imgui) — editor UI; MIT licence. The vcpkg manifest pins version `1.93.0` and enables `docking-experimental`, which selects the upstream `v1.93.0-docking` tag.
- Vulkan SDK — Vulkan headers/loader and `glslc` shader compiler, found by CMake.

The exact versions installed for SDL2 and the Vulkan SDK depend on the local build environment unless they are pinned separately in the project.

## Third-party source in this repository

- `src/third_party/imgui_impl_sdl2.cpp` and `src/third_party/imgui_impl_sdl2.h` are the Dear ImGui SDL2 platform backend. Both match the upstream [v1.93.0-docking files](https://github.com/ocornut/imgui/tree/v1.93.0-docking/backends) byte for byte.
- `src/vulkan/vulkan_core.h` is a generated Vulkan header from Khronos Vulkan-Headers. It matches the upstream [v1.4.369 header](https://github.com/KhronosGroup/Vulkan-Headers/blob/v1.4.369/include/vulkan/vulkan_core.h) byte for byte.

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for licence and copyright details. Keep the relevant notices when redistributing these files.

## Assets

`assets/model.obj` is a low-poly crystal mesh made directly from OBJ vertices and faces for Orion. It does not rely on an external texture or mesh file.

## Before making a release

- Check that vendored third-party files match their stated upstream versions.
- Review the licences of dependencies included with any distributed build.
- Generate and review a dependency SBOM if a complete list of build dependencies is needed.
- Check the contents of release archives separately from the source repository.
