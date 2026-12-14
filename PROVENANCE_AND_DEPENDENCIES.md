# Source Provenance and Dependency Audit

**Audit date:** 2026-12-14  
**Repository:** [bo55lob/Orion](https://github.com/bo55lob/Orion)  
**Scope:** Current tracked source tree and build manifests visible on the default branch. This is a practical engineering audit, not a legal opinion or a certification of authorship.

## Summary

Orion has an MIT licence for the project's own work and a separate third-party notice file. Those files are a useful starting point, but licence headers alone cannot establish who wrote a file or whether all dependency and asset obligations have been met.

No claim is made here that every line has been independently proven to be original. Where provenance cannot be established from repository evidence, the status is recorded as **unverified** rather than assumed.

## File and asset provenance

| Path / group | Current evidence | Status and follow-up |
|---|---|---|
| `src/main.cpp`, `src/renderer/**`, `src/window/**`, `src/vulkan/**` (excluding separately identified vendored files) | Project implementation files in the current tree; absence of third-party headers is not proof of authorship. | Owner should confirm these are original work or identify copied/adapted sections. Search distinctive excerpts against upstream projects if any doubt remains. |
| `shaders/triangle.vert`, `shaders/triangle.frag`, `src/shaders/**` | Shader source is tracked in the project. | Owner should confirm origin and whether any tutorial or sample code was adapted. |
| `assets/model.obj` | Replaced on 2026-12-14 with a newly authored faceted crystal mesh represented directly as OBJ vertices and faces, with no external mesh or texture. | The replacement geometry was authored for this repository in commit [`f9cd6ca`](https://github.com/bo55lob/Orion/commit/f9cd6caaf5115fc061563486afc4a9e40dc0204a). This addresses the uncertainty for the current asset; the previous version remains visible in Git history. |
| `src/third_party/imgui_impl_sdl2.cpp`, `src/third_party/imgui_impl_sdl2.h` | File contents identify them as the Dear ImGui SDL2 platform backend. The build also depends on the vcpkg `imgui` package pinned to version `1.93.0`. | Third-party source, not Orion-original code. Preserve Dear ImGui's licence and confirm the vendored backend files match the declared dependency version before release; their current contents alone do not prove a matching upstream revision. |
| `src/vulkan/vulkan_core.h` | Header identifies Khronos copyright and SPDX expression `Apache-2.0 OR MIT`. | Third-party generated Vulkan header. Preserve its notices and comply with one of the declared licence options. |
| `CMakeLists.txt`, `vcpkg.json`, `.gitignore`, `README.md`, `THIRD_PARTY_NOTICES.md` | Project build and documentation files. | Review adapted snippets, if any, and retain third-party notices where applicable. |

This table records evidence visible in the current tree, not an assertion that authorship has been proven. The repository owner is the only person who can reliably attest to their own creation history when no independent record exists.

## Declared dependencies and licensing

The current `vcpkg.json` manifest declares:

- **SDL2**, with the Vulkan feature enabled. SDL2 is described upstream as zlib-licensed.
- **Dear ImGui**, with `docking-experimental` and `vulkan-binding` features, pinned by the manifest override to `1.93.0`.
- **Vulkan SDK / loader / shader compiler:** found through CMake's `find_package(Vulkan REQUIRED)` and the `glslc` executable. These are supplied externally rather than pinned by the vcpkg manifest.

The repository also vendors `src/vulkan/vulkan_core.h` and the two Dear ImGui SDL2 backend source files. Vendored source and packages downloaded at build time are different categories and should be audited separately.

### Release checklist for dependencies

- [ ] Verify the two vendored Dear ImGui backend files against the exact upstream version/revision used by the manifest. If they do not match, replace them with matching files or document the actual upstream revision and any local modifications.
- [ ] Keep the upstream licence and copyright notices for all vendored code.
- [ ] Record the actual Vulkan SDK version used for each release and review the licences for components included in any installer/package.
- [ ] Generate and review a dependency SBOM for the release; a dependency graph does not necessarily identify every vendored source file or manually installed SDK component.
- [ ] If distributing binaries, include applicable third-party notices alongside the binaries and confirm the packaging process does not omit required licence files.
- [ ] Re-run this review whenever dependencies, bundled source, assets, or packaging change.

## Git history and publishing risks

A current-tree review does not cover files deleted in earlier commits, untracked local files, Git LFS objects, release attachments, or binaries distributed separately. Before publishing:

1. Review the full commit history and inspect any historical files that may have contained secrets, credentials, third-party source, or assets with unclear terms. The commit log includes several commits titled `Remove accidentally tracked Git metadata`; review those diffs and the earlier commits that added that metadata before public release.
2. A limited current-branch code search for common indicators (`PRIVATE KEY`, `AKIA`, and `api_key`) returned no matches. This is not a comprehensive secret scan and does not inspect every historical blob. If a credential was ever committed, revoke/rotate it first; deleting it in a later commit does not make the exposed credential safe.
3. If copyrighted or restricted material was committed, establish permission or remove it. If it remains in Git history and removal is necessary, rewrite history carefully and coordinate with anyone who cloned the repository.
4. Review the exact contents of any release archive or installer separately from the source tree.

## Current conclusion

The licence and notice files improve transparency, but this audit cannot certify legal compliance or prove authorship. The most important unresolved items are the owner's provenance attestation for project-authored files and the sample OBJ, plus confirming the vendored Dear ImGui backend revision matches the declared package. Marking those questions as unresolved is intentional; do not treat an unverified status as proof of infringement or proof of originality.
