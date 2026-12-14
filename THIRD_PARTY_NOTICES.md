# Third-Party Notices

Orion's own original source code is licensed under the MIT License in `LICENSE`.
Third-party components remain subject to their respective licences; the Orion MIT
licence does not replace or override those terms.

## Dear ImGui

Orion includes the Dear ImGui SDL2 platform backend source at
`src/third_party/imgui_impl_sdl2.cpp`. Dear ImGui is also used as a build
dependency.

- Project: https://github.com/ocornut/imgui
- Licence: MIT
- Copyright: Copyright (c) 2014-2026 Omar Cornut

The MIT licence text applicable to this component is reproduced below.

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

Orion's build configuration also uses the Vulkan SDK / Vulkan headers and
libraries. Their applicable terms depend on the particular components and
distribution used. Review the licences supplied with the SDK and any binaries
you redistribute. This notice is not a claim that every transitive dependency
or distributed binary has been exhaustively audited.
