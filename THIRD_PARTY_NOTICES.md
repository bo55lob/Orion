# Third-Party Notices

Orion's project code and original assets are licensed under the MIT License in `LICENSE`, except where a file or component states otherwise. Third-party components keep their own licences.

## Dear ImGui

Orion includes the Dear ImGui SDL2 platform backend:

- `src/third_party/imgui_impl_sdl2.cpp`
- `src/third_party/imgui_impl_sdl2.h`

The `vcpkg.json` manifest pins Dear ImGui version `1.93.0` and enables the `docking-experimental` feature, which selects upstream tag [`v1.93.0-docking`](https://github.com/ocornut/imgui/tree/v1.93.0-docking). The two vendored backend files match the files at that tag byte for byte.

- Project: https://github.com/ocornut/imgui
- Licence: MIT
- Copyright: Copyright (c) 2014-2026 Omar Cornut

The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Vulkan-Headers

Orion includes the generated Khronos Vulkan API header at
`src/vulkan/vulkan_core.h`. It matches the upstream [v1.4.369 header](https://github.com/KhronosGroup/Vulkan-Headers/blob/v1.4.369/include/vulkan/vulkan_core.h) byte for byte. The header declares `SPDX-License-Identifier: Apache-2.0 OR MIT`.

- Project: https://github.com/KhronosGroup/Vulkan-Headers
- Copyright: Copyright 2015-2026 The Khronos Group Inc.
- Licence: Apache-2.0 OR MIT

When redistributing this header, keep its copyright and SPDX notices and comply
with one of the listed licences. The MIT option's required notice must be
retained; the Apache-2.0 option has its own conditions.

## SDL2

SDL2 is a build dependency and is obtained through the dependency manager; its
source is not vendored in this repository.

- Project: https://github.com/libsdl-org/SDL
- Licence: zlib
- Licence information: https://www.libsdl.org/license.php

If SDL2 source is included in a distributed package, retain its required
copyright and licence notice.

## Other dependencies

The build also uses the Vulkan SDK / loader and other vcpkg dependencies.
Check the licences supplied with the versions used for a release, especially
if components are bundled with the application.

For the dependency list and build notes, see [DEPENDENCIES.md](DEPENDENCIES.md).
