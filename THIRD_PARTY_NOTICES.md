# Third-Party Notices

Orion's original source code and original sample assets are licensed under the
MIT License in `LICENSE`, except where a file or component states otherwise.
Third-party components remain subject to their respective licences; Orion's MIT
licence does not replace or override those terms.

## Dear ImGui

Orion includes the Dear ImGui SDL2 platform backend source files:

- `src/third_party/imgui_impl_sdl2.cpp`
- `src/third_party/imgui_impl_sdl2.h`

Dear ImGui is also used as a build dependency. The current `vcpkg.json` manifest
pins the package override to version `1.93.0`. The exact upstream revision of the
vendored SDL2 backend files has not been independently established; verify that
they match this package version before making a release. See
`PROVENANCE_AND_DEPENDENCIES.md` for the audit and follow-up checklist.

- Project: https://github.com/ocornut/imgui
- Licence: MIT
- Copyright: Copyright (c) 2014-2026 Omar Cornut

The MIT licence text applicable to Dear ImGui is reproduced below.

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

Orion vendors the generated Khronos Vulkan API header at
`src/vulkan/vulkan_core.h`. Its file header identifies the copyright holder
and declares `SPDX-License-Identifier: Apache-2.0 OR MIT`.

- Project: https://github.com/KhronosGroup/Vulkan-Headers
- Copyright: Copyright 2015-2026 The Khronos Group Inc.
- Licence: Apache-2.0 OR MIT (dual-licensed; see the SPDX identifier in the
  header)
- Upstream licence information:
  https://github.com/KhronosGroup/Vulkan-Headers/blob/main/LICENSE.md

When redistributing this header, preserve its copyright and SPDX notice and
comply with one of the licences identified by that notice. The MIT option's
required copyright and permission notice must be retained; the Apache-2.0
option carries its own notice and conditions.


For redistributions that rely on the MIT option, include this copyright and
permission notice with the Vulkan header:

The MIT License (MIT)

Copyright (c) 2015-2026 The Khronos Group Inc.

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

## SDL2

SDL2 is a dependency used by Orion's build configuration and is obtained
through the dependency manager; this repository does not indicate that the
SDL2 source itself is vendored.

- Project: https://github.com/libsdl-org/SDL
- Licence: zlib
- Licence information: https://www.libsdl.org/license.php

The SDL2 licence applies to SDL2 itself, not to Orion's original source code.
If SDL2 source code is redistributed with a packaged build, retain its required
copyright and licence notice and mark altered source versions appropriately.

## Other dependencies

Orion's build configuration uses the Vulkan SDK / Vulkan loader and vcpkg
dependencies. Their applicable terms depend on the specific components and
versions installed or distributed. Review the licences supplied with those
components before redistributing binaries or SDK files.

This notice records the third-party material identified in the current tracked
source tree and build manifest. The provenance and dependency review in
`PROVENANCE_AND_DEPENDENCIES.md` identifies items that still require owner
confirmation or version verification. This notice is not a certification that
every transitive dependency, generated binary, historical file, or externally
supplied asset has been audited.
