# Orion

Orion is an experimental C++17 Vulkan 3D engine and scene-editor project built with SDL2.

## Current features

- Vulkan instance/device setup, swapchain recreation, depth buffering, frame synchronization, and a real-time 3D viewport.
- Indexed cube, floor, sphere, and cylinder meshes with vertex normals, directional lighting, procedural surface checkers, a world-space editor grid, and seven per-object material tint presets.
- First-person camera navigation, adjustable field of view, delta-time animation, and a frame-rate cap to avoid unnecessary GPU usage.
- A separate clickable **Orion Editor** window with a selectable scene hierarchy, camera focus on the selected object, object creation/duplication/deletion, three-axis rotation, per-object spin toggling, selected-object focus, automatic scene framing, camera reset, physics controls, undo/redo, and scene save/load.
- Scene validation, object reports, and CSV export.
- Lightweight gravity, floor bounce, approximate axis-aligned object collisions, and controls to drop or toss selected objects.
- Versioned scene files. The loader supports scene format versions 1–3; version 2 added physics state and version 3 stores per-object material presets.

## Build requirements

- CMake 3.24 or newer
- Visual Studio with the **Desktop development with C++** workload, or another C++17 compiler
- Vulkan SDK (Vulkan headers, loader, and shader compiler tools)
- vcpkg for SDL2, or an SDL2 development package discoverable by CMake

## Windows setup

1. Install the Vulkan SDK from the official LunarG website.
2. Install [vcpkg](https://github.com/microsoft/vcpkg) and note its local directory.
3. Open PowerShell at the repository root. The included `vcpkg.json` manifest declares SDL2.

Replace the example path with your actual vcpkg directory:

```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug
.\build\Debug\Orion.exe
```

If the project has already been configured in `build`, update and rebuild with:

```powershell
git pull origin main
cmake --build build --config Debug
.\build\Debug\Orion.exe
```

## Controls

The editor window is the primary way to manipulate scene objects. Press **F10** in the viewport to show or hide it.

- **Viewport:** WASD to move, right mouse button to look, mouse wheel to adjust field of view, Shift to sprint, R to reset the camera, Escape to release the mouse or exit.
- **Editor:** buttons cover object creation, selection, transforms, physics, undo/redo, animation, and scene save/load.
- **Additional keyboard tools:** F2 prints a scene report, F3 exports `orion_scene_objects.csv`, and F4 writes `orion_scene_report.txt`.

Scene files are saved as `orion_scene.txt` in the program's current working directory.

## Current limitations

Orion is still under active development. Its physics are deliberately lightweight: collision uses approximate axis-aligned bounds, so rotated meshes and complex contact behavior are not physically accurate. The editor is a separate SDL window rather than a dockable in-viewport interface. Texture maps, shadows, a general asset pipeline, and a full rigid-body solver remain future work. Current materials are simple colour tints rather than physically based material definitions.
