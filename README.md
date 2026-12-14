# Orion

Orion is an experimental C++17 Vulkan 3D engine and scene-editor project built with SDL2.

## Current features

- Vulkan instance/device setup, swapchain recreation, depth buffering, frame synchronization, and a real-time 3D viewport.
- Indexed cube, floor, sphere, and cylinder meshes with vertex normals, directional lighting, procedural surface checkers, and a world-space editor grid.
- First-person camera navigation, adjustable field of view, delta-time animation, and a frame-rate cap to avoid unnecessary GPU usage.
- An integrated **Orion Editor** workspace rendered inside the primary Vulkan window. A Unity/Unreal-style dockspace provides a central Scene viewport, tabbed Hierarchy and Project panels, Inspector, Console, Profiler, World Settings, and Diagnostics. Panels can be dragged, resized, docked, tabbed, hidden from the Window menu, and restored to the default layout. The main menu and toolbar provide scene, object, history, and simulation actions.
- Scene validation, object reports, CSV export, unique object names, a 10,000-object scene limit, safe imported-asset paths, missing-import checks, and undo/redo snapshots that track imported asset paths.
- Object isolation, visibility inversion, origin alignment, transform reset, mirroring, arrays (linear, grid, vertical, radial), and scene-grounding tools.
- Parent/child workflows: select a child, select its intended parent, then use **Ctrl+P** or the editor's **PARENT LAST -> CURRENT** action. **Ctrl+Shift+P** unparents the selected object. The editor can navigate to a selected object's parent or first child.
- Fixed 60 Hz physics stepping with up to four catch-up substeps per rendered frame, gravity scaling, 3D velocity integration, mass-weighted collision correction, restitution impulses, and friction response.
- Per-object physics material values: mass, restitution, friction, and gravity scale. Eight selectable collision layers and reciprocal 32-bit collision masks control which bodies interact.
- The integrated Inspector exposes transform, rendering/material, physics, collision-filter and hierarchy controls. Editable values are validated and stored in the scene, and changes integrate with undo/redo.
- Sweep-and-prune physics broadphase sorts object bounds on the X axis before narrow-phase tests, avoiding the previous unconditional all-pairs scan in sparse scenes. Live physics diagnostics show broadphase candidates, narrow-phase tests, and resolved contacts.
- Runtime SPIR-V hot reload with stability detection and transactional pipeline replacement after the Vulkan device is idle; failed reloads preserve the active pipeline and shader modules.
- Live renderer diagnostics including CPU/GPU timing, draw calls, triangle count, visible objects, culled objects, and loaded assets.
- Per-object surface materials with eight base-colour presets, adjustable roughness and metallic response, and shader-side specular highlights. Material values are editable in the inspector, included in undo/redo, checked by scene validation, exported to CSV/reports and stored in scene files.
- Indexed OBJ imports that reuse vertices with matching position/normal indices, reducing duplicate GPU vertex data while preserving flat-shaded faces. Concave polygons use ear-clipping triangulation; malformed normals, degenerate faces, oversized polygons, and oversized meshes are rejected. Imported paths must remain inside `assets/` and use the `.obj` extension.
- Versioned scene files. The current loader reads scene format versions 1 through 9; version 9 stores per-object material colour, roughness and metallic values in addition to parent relationships, collision filters and physics materials, while retaining backwards compatibility with earlier files. Loading validates material and physics ranges, hierarchy structure, object limits and imported asset paths before replacing the active scene.
- A hierarchical scene graph with inherited position, rotation, scale and visibility. Parent transforms affect child rendering, frustum culling and scene bounds; hierarchy operations enforce a 256-level depth limit. Deleting a parent also deletes its descendants. Parented objects use local transforms and cannot run independent dynamic physics or own dynamic descendants.

## Build requirements

- CMake 3.24 or newer
- Visual Studio with the **Desktop development with C++** workload, or another C++17 compiler
- Vulkan SDK (Vulkan headers, loader, and shader compiler tools)
- vcpkg for SDL2 and Dear ImGui (the manifest enables ImGui docking and Vulkan backends)

## Windows setup

1. Install the Vulkan SDK from the official LunarG website.
2. Install [vcpkg](https://github.com/microsoft/vcpkg) and note its local directory.
3. Open PowerShell at the repository root. The included `vcpkg.json` manifest declares SDL2 and Dear ImGui with docking and Vulkan support. The SDL2 ImGui platform backend is included in `src/third_party`.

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

The editor is integrated into the main application window. The default layout has the Scene viewport in the centre, Hierarchy and Project tabs on the left, Inspector and World Settings tabs on the right, and Console, Profiler and Diagnostics tabs along the bottom. Drag tabs and panel edges to rearrange the workspace. Use **Window** to show/hide panels or reset the layout; **F10** hides or restores the entire editor UI.

- **Viewport:** WASD to move, right mouse button to look, mouse wheel to adjust field of view, Shift to sprint, R to reset the camera, Escape to release the mouse or exit.
- **Editor:** use the top toolbar and **File/Edit/Window** menus for scene creation, opening/saving, importing assets, primitive creation, duplication/deletion, undo/redo, and simulation. The Hierarchy selects scene objects; the Inspector exposes editable properties. The Project panel browses `assets/` and starts OBJ imports. The Console keeps recent editor status messages; Profiler and Diagnostics expose runtime and scene checks.
- **Physics filters:** use the Inspector's **Collision layer** dropdown and eight **Collision mask** checkboxes. A pair collides only when both objects' masks include the other object's layer.
- **Physics materials:** the Inspector exposes editable **Mass**, **Restitution**, **Friction**, and **Gravity scale** controls, plus dynamic-body, drop, toss and reset actions.
- **Surface materials:** the Inspector's **Base colour** dropdown selects one of eight presets; **Roughness** and **Metallic** sliders adjust the shader response. **Reset Material** restores the neutral surface.

- **Scene shortcuts:** Ctrl+N creates a new scene; Ctrl+Z/Ctrl+Y undo and redo; Ctrl+D duplicates; Delete removes the selected object; F5 saves; F6 imports the next OBJ; F7 imports all OBJ files; F9 loads the saved scene and restores imported assets.
- **Additional tools:** F1 resets the scene; Ctrl+F1 validates it; F2 prints a scene report; F3 exports `orion_scene_objects.csv`; F4 writes `orion_scene_report.txt`; Ctrl+F5 reloads compiled SPIR-V shaders.
- **Scene editing:** F8 isolates the selected object; Ctrl+Shift+H inverts visibility; Home grounds it; Ctrl+Shift+X/Y/Z aligns it with the world origin; Ctrl+Shift+R/S resets rotation/scale; Ctrl+Shift+M/N mirrors it; Ctrl+Shift+T rotates it 90 degrees; Ctrl+Shift+D creates a linear array; Ctrl+Alt+G/V/R creates a grid, vertical stack, or radial array; Ctrl+Alt+F stops its motion; Ctrl+P parents the previous selection to the current selection; Ctrl+Shift+P unparents the current selection.
- **Shader iteration:** edit a shader in `shaders/` and rebuild the shader target while Orion is running. Orion watches the generated SPIR-V files and reloads the graphics pipeline after the files stop changing. A failed reload keeps the previous pipeline active.

Scene files are saved as `orion_scene.txt` in the program's current working directory.

## Current limitations

Orion is still under active development. Its physics are deliberately lightweight: collision uses approximate axis-aligned bounds, so rotated meshes and complex contact behavior are not physically accurate. The editor panels are dockable inside the primary application window; detached panels do not yet create independent operating-system windows, and the Scene viewport currently displays the main renderer rather than a separate render-to-texture view. Texture maps, shadow mapping, a general asset pipeline, and a full rigid-body solver remain future work. The current material workflow uses built-in colour presets and shader parameters rather than imported texture assets.


## Licence

Orion's original source code and original sample assets are licensed under the MIT License; see [LICENSE](LICENSE). Third-party components retain their own licences and notices; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The repository includes a Vulkan header under the dual Apache-2.0 OR MIT licence and the Dear ImGui SDL2 platform backend under MIT.
