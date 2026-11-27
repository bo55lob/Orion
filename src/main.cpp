#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <SDL_vulkan.h>

#include "vulkan/VulkanDevice.h"
#include "vulkan/SwapchainManager.h"
#include "vulkan/CommandBufferPool.h"
#include "vulkan/RenderPipelineManager.h"
#include "vulkan/ResourceManager.h"
#include "vulkan/BufferManager.h"
#include "vulkan/GpuProfiler.h"
#include "renderer/Math.h"
#include "renderer/Transform.h"
#include "renderer/Camera.h"
#include "renderer/Scene.h"
#include "renderer/SceneTools.h"
#include "renderer/ObjLoader.h"
#include "renderer/EditorUI.h"
#include "window/WindowManager.h"

namespace {
constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
constexpr Uint64 TARGET_FRAME_TIME_MS = 1000 / 60;

struct FrustumPlane {
    float x, y, z, w;
};

std::array<FrustumPlane, 6> extractFrustumPlanes(const Mat4& viewProjection) {
    const auto& m = viewProjection.values;
    auto row = [&](int r, float sign) {
        return FrustumPlane{
            m[3] + sign * m[r],
            m[7] + sign * m[4 + r],
            m[11] + sign * m[8 + r],
            m[15] + sign * m[12 + r]
        };
    };
    // Vulkan clip depth is 0..w, so the near plane is row 2, not row 3 + row 2.
    return {{
        row(0, 1.0f), row(0, -1.0f),
        row(1, 1.0f), row(1, -1.0f),
        {m[2], m[6], m[10], m[14]},
        row(2, -1.0f)
    }};
}

float objectBoundingRadius(const SceneObject& object, const Mat4& world) {
    if (object.mesh == MeshType::Floor) return 0.0f; // The ground plane is intentionally not culled.

    const float baseHalfExtent = object.mesh == MeshType::Cube ||
        object.mesh == MeshType::Sphere || object.mesh == MeshType::Cylinder ? 0.5f : 1.0f;
    // Transform a conservative local AABB through the complete world basis.
    // This remains safe for parented objects with rotated, non-uniform scales.
    const Vec3 extent{
        baseHalfExtent * (std::abs(world.values[0]) + std::abs(world.values[4]) +
            std::abs(world.values[8])),
        baseHalfExtent * (std::abs(world.values[1]) + std::abs(world.values[5]) +
            std::abs(world.values[9])),
        baseHalfExtent * (std::abs(world.values[2]) + std::abs(world.values[6]) +
            std::abs(world.values[10]))
    };
    return std::sqrt(extent.x * extent.x + extent.y * extent.y + extent.z * extent.z);
}

bool sphereInsideFrustum(const std::array<FrustumPlane, 6>& planes,
                         Vec3 center, float radius) {
    for (const FrustumPlane& plane : planes) {
        const float normalLength = std::sqrt(
            plane.x * plane.x + plane.y * plane.y + plane.z * plane.z);
        const float signedDistance = plane.x * center.x + plane.y * center.y +
            plane.z * center.z + plane.w;
        if (normalLength > 0.000001f && signedDistance < -radius * normalLength)
            return false;
    }
    return true;
}
}

int main() {
    std::cout << "Orion starting...\n";

    WindowManager windowManager;
    if (!windowManager.initialize(1600, 900)) {
        return 1;
    }

    VulkanDevice device;
    if (!device.initialize(windowManager.getWindow())) {
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    int drawableWidth = 0;
    int drawableHeight = 0;
    SDL_Vulkan_GetDrawableSize(windowManager.getWindow(), &drawableWidth, &drawableHeight);
    if (drawableWidth <= 0 || drawableHeight <= 0) {
        drawableWidth = 1280;
        drawableHeight = 720;
    }

    SwapchainManager swapchainManager;
    if (!swapchainManager.initialize(device.getDevice(), device.getPhysicalDevice(),
            device.getSurface(), windowManager.getWindow(),
            static_cast<uint32_t>(drawableWidth), static_cast<uint32_t>(drawableHeight))) {
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    CommandBufferPool commandBufferPool;
    if (!commandBufferPool.initialize(device.getDevice(),
            device.getGraphicsQueueFamilyIndex(), MAX_FRAMES_IN_FLIGHT)) {
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    RenderPipelineManager pipelineManager;
    if (!pipelineManager.initialize(device.getDevice())) {
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    BufferManager bufferManager;
    ResourceManager resourceManager;
    if (!resourceManager.initialize(device.getDevice())) {
        bufferManager.shutdown();
        resourceManager.shutdown();
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    if (!bufferManager.initialize(device.getPhysicalDevice(), device.getDevice(),
            device.getGraphicsQueue(), device.getGraphicsQueueFamilyIndex()) ||
        !bufferManager.createCubeBuffers() ||
        !bufferManager.createFloorBuffers() ||
        !bufferManager.createSphereBuffers() ||
        !bufferManager.createCylinderBuffers()) {
        std::cerr << "Failed to create GPU mesh buffers.\n";
        bufferManager.shutdown();
        resourceManager.shutdown();
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    const std::string shaderDirectory = ORION_SHADER_DIR;
    VkShaderModule vertexShader = pipelineManager.compileAndLoadShader(
        shaderDirectory + "/triangle.vert.spv", VK_SHADER_STAGE_VERTEX_BIT);
    VkShaderModule fragmentShader = pipelineManager.compileAndLoadShader(
        shaderDirectory + "/triangle.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT);
    VkPushConstantRange transformRange{};
    transformRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    transformRange.offset = 0;
    transformRange.size = sizeof(float) * 32;
    const VkPipelineLayout pipelineLayout = pipelineManager.createPipelineLayout({}, &transformRange);
    VkPipeline graphicsPipeline = pipelineManager.createRenderPipeline(
        pipelineLayout, vertexShader, fragmentShader, swapchainManager.getRenderPass(),
        swapchainManager.getExtent().width, swapchainManager.getExtent().height);

    if (vertexShader == VK_NULL_HANDLE || fragmentShader == VK_NULL_HANDLE ||
        pipelineLayout == VK_NULL_HANDLE || graphicsPipeline == VK_NULL_HANDLE) {
        std::cerr << "Failed to initialise the triangle graphics pipeline.\n";
        bufferManager.shutdown();
        resourceManager.shutdown();
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    const std::string vertexShaderPath = shaderDirectory + "/triangle.vert.spv";
    const std::string fragmentShaderPath = shaderDirectory + "/triangle.frag.spv";
    std::error_code vertexTimeError, fragmentTimeError;
    auto loadedVertexShaderTime = std::filesystem::last_write_time(vertexShaderPath, vertexTimeError);
    auto loadedFragmentShaderTime = std::filesystem::last_write_time(fragmentShaderPath, fragmentTimeError);
    if (vertexTimeError) loadedVertexShaderTime = std::filesystem::file_time_type::min();
    if (fragmentTimeError) loadedFragmentShaderTime = std::filesystem::file_time_type::min();
    auto pendingVertexShaderTime = loadedVertexShaderTime;
    auto pendingFragmentShaderTime = loadedFragmentShaderTime;
    auto lastAttemptedVertexShaderTime = loadedVertexShaderTime;
    auto lastAttemptedFragmentShaderTime = loadedFragmentShaderTime;
    auto shaderChangeDetectedAt = std::chrono::steady_clock::now();
    Uint64 lastShaderPoll = SDL_GetTicks64();

    // Reload only after the compiled SPIR-V files have remained stable. The
    // device is idled before replacing a pipeline that may still be in flight.
    auto reloadShaders = [&](bool force) -> bool {
        std::error_code vertexError, fragmentError;
        const auto vertexTime = std::filesystem::last_write_time(vertexShaderPath, vertexError);
        const auto fragmentTime = std::filesystem::last_write_time(fragmentShaderPath, fragmentError);
        if (vertexError || fragmentError) {
            std::cerr << "Shader reload skipped: could not read shader timestamps.\n";
            return false;
        }

        const auto now = std::chrono::steady_clock::now();
        if (!force) {
            if (vertexTime == loadedVertexShaderTime &&
                fragmentTime == loadedFragmentShaderTime) {
                pendingVertexShaderTime = vertexTime;
                pendingFragmentShaderTime = fragmentTime;
                return false;
            }
            if (vertexTime != pendingVertexShaderTime ||
                fragmentTime != pendingFragmentShaderTime) {
                pendingVertexShaderTime = vertexTime;
                pendingFragmentShaderTime = fragmentTime;
                shaderChangeDetectedAt = now;
                return false;
            }
            if (now - shaderChangeDetectedAt < std::chrono::milliseconds(500))
                return false;
            if (vertexTime == lastAttemptedVertexShaderTime &&
                fragmentTime == lastAttemptedFragmentShaderTime) return false;
        }

        lastAttemptedVertexShaderTime = vertexTime;
        lastAttemptedFragmentShaderTime = fragmentTime;
        if (vkDeviceWaitIdle(device.getDevice()) != VK_SUCCESS) {
            std::cerr << "Shader reload aborted: vkDeviceWaitIdle failed.\n";
            return false;
        }
        const VkShaderModule newVertexShader = pipelineManager.createShaderModule(
            vertexShaderPath, VK_SHADER_STAGE_VERTEX_BIT);
        if (newVertexShader == VK_NULL_HANDLE) {
            std::cerr << "Vertex shader reload failed; the active graphics pipeline was kept.\n";
            return false;
        }
        const VkShaderModule newFragmentShader = pipelineManager.createShaderModule(
            fragmentShaderPath, VK_SHADER_STAGE_FRAGMENT_BIT);
        if (newFragmentShader == VK_NULL_HANDLE) {
            vkDestroyShaderModule(device.getDevice(), newVertexShader, nullptr);
            std::cerr << "Fragment shader reload failed; the active graphics pipeline was kept.\n";
            return false;
        }
        const VkPipeline replacement = pipelineManager.createRenderPipeline(
            pipelineLayout, newVertexShader, newFragmentShader,
            swapchainManager.getRenderPass(), swapchainManager.getExtent().width,
            swapchainManager.getExtent().height);
        if (replacement == VK_NULL_HANDLE) {
            vkDestroyShaderModule(device.getDevice(), newVertexShader, nullptr);
            vkDestroyShaderModule(device.getDevice(), newFragmentShader, nullptr);
            std::cerr << "Graphics pipeline rebuild failed; the previous pipeline remains active.\n";
            return false;
        }

        pipelineManager.adoptShaderModules(newVertexShader, newFragmentShader);
        vertexShader = newVertexShader;
        fragmentShader = newFragmentShader;
        graphicsPipeline = replacement;
        loadedVertexShaderTime = vertexTime;
        loadedFragmentShaderTime = fragmentTime;
        pendingVertexShaderTime = vertexTime;
        pendingFragmentShaderTime = fragmentTime;
        std::cout << "Shaders reloaded and graphics pipeline rebuilt successfully.\n";
        return true;
    };

    std::array<VkSemaphore, MAX_FRAMES_IN_FLIGHT> imageAvailableSemaphores{};
    // Presentation wait semaphores are indexed by swapchain image, not frame.
    // A presentation operation may still be using its semaphore after the
    // graphics fence for that frame has signaled.
    std::vector<VkSemaphore> renderFinishedSemaphores(
        swapchainManager.getSwapchainImages().size(), VK_NULL_HANDLE);
    std::array<VkFence, MAX_FRAMES_IN_FLIGHT> inFlightFences{};

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    bool syncCreationFailed = false;
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (vkCreateSemaphore(device.getDevice(), &semaphoreInfo, nullptr,
                &imageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateFence(device.getDevice(), &fenceInfo, nullptr,
                &inFlightFences[i]) != VK_SUCCESS) {
            std::cerr << "Failed to create Vulkan frame synchronisation objects.\n";
            syncCreationFailed = true;
            break;
        }
    }

    if (!syncCreationFailed) {
        for (VkSemaphore& semaphore : renderFinishedSemaphores) {
            if (vkCreateSemaphore(device.getDevice(), &semaphoreInfo, nullptr, &semaphore) != VK_SUCCESS) {
                std::cerr << "Failed to create swapchain-image presentation semaphores.\n";
                syncCreationFailed = true;
                break;
            }
        }
    }

    if (syncCreationFailed) {
        for (VkFence fence : inFlightFences)
            if (fence != VK_NULL_HANDLE) vkDestroyFence(device.getDevice(), fence, nullptr);
        for (VkSemaphore semaphore : renderFinishedSemaphores)
            if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device.getDevice(), semaphore, nullptr);
        for (VkSemaphore semaphore : imageAvailableSemaphores)
            if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device.getDevice(), semaphore, nullptr);
        bufferManager.shutdown();
        resourceManager.shutdown();
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    const std::vector<VkCommandBuffer> commandBuffers = commandBufferPool.getAllCommandBuffers();
    std::vector<VkFence> imagesInFlight(swapchainManager.getSwapchainImages().size(), VK_NULL_HANDLE);
    std::cout << "Vulkan surface and swapchain initialised.\n";
    GpuProfiler gpuProfiler;
    gpuProfiler.initialize(device.getPhysicalDevice(), device.getDevice(),
        device.getGraphicsQueueFamilyIndex(), MAX_FRAMES_IN_FLIGHT);
    std::cout << "Orion scene ready. Close the window to exit.\n";

    bool running = true;
    bool framebufferResized = false;
    bool mouseCaptured = false;
    uint32_t currentFrame = 0;
    Camera camera;
    Scene scene;
    std::vector<std::string> importedMeshPaths;
    std::vector<std::string> attemptedBatchImportPaths;
    size_t pendingBatchImportEvents = 0;
    SceneHistory sceneHistory;
    EditorUI editorUI(scene, sceneHistory, camera);
    bool editorReady = editorUI.initialize(
        windowManager.getWindow(), device.getInstance(), device.getPhysicalDevice(),
        device.getDevice(), device.getGraphicsQueue(),
        device.getGraphicsQueueFamilyIndex(), swapchainManager.getRenderPass(),
        static_cast<uint32_t>(swapchainManager.getSwapchainImages().size()));
    if (editorReady) {
        std::cout << "Orion integrated editor workspace initialized.\n";
    } else {
        std::cerr << "Orion editor UI initialization failed; continuing with viewport controls.\n";
    }
    auto restoreImportedAssetsFromScene = [&]() {
        namespace fs = std::filesystem;
        size_t restored = 0;
        for (const SceneObject& object : scene.getObjects()) {
            if (object.mesh != MeshType::Imported || object.assetPath.empty()) continue;
            const std::filesystem::path normalized = std::filesystem::path(object.assetPath).lexically_normal();
            std::string assetExtension = normalized.extension().string();
            std::transform(assetExtension.begin(), assetExtension.end(), assetExtension.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            if (normalized.is_absolute() || normalized.empty() ||
                *normalized.begin() != std::filesystem::path("assets") ||
                assetExtension != ".obj") {
                std::cout << "Skipped unsafe or unsupported scene asset path: "
                          << object.assetPath << "\n";
                continue;
            }
            const std::string path = normalized.generic_string();
            if (std::find(importedMeshPaths.begin(), importedMeshPaths.end(), path) !=
                importedMeshPaths.end()) continue;
            ObjMeshData mesh = ObjLoader::load(path);
            if (!mesh.error.empty()) {
                std::cout << "Could not restore scene asset " << path << ": "
                          << mesh.error << "\n";
                continue;
            }
            uint32_t assetIndex = UINT32_MAX;
            if (!bufferManager.createImportedBuffers(mesh.vertices, mesh.indices, assetIndex)) {
                std::cout << "GPU upload failed while restoring scene asset: " << path << "\n";
                continue;
            }
            importedMeshPaths.push_back(path);
            ++restored;
            std::cout << "Restored scene asset [" << assetIndex << "] " << path << "\n";
        }
        std::cout << "Scene asset restoration complete. Newly loaded assets: "
                  << restored << "\n";
    };
    float fieldOfViewDegrees = 45.0f;
    Uint64 previousFrameTime = SDL_GetTicks64();
    Uint64 titleUpdateTime = previousFrameTime;
    uint32_t titleFrameCount = 0;
    std::array<double, 120> frameWorkMs{};
    size_t frameSampleCount = 0;
    size_t frameSampleCursor = 0;
    double currentFrameWorkMs = 0.0;
    size_t previousDrawCalls = 0;
    size_t previousTriangles = 0;
    size_t previousCulledObjects = 0;

    std::cout << "Orion Editor is integrated into this window. Drag panel tabs to rearrange or dock them; Window menu toggles panels.\n"
              << "Scene, Hierarchy, Inspector, Project, Console, Profiler, World Settings and Diagnostics are dockable panels.\n"
              << "F6 imports next OBJ, F7 imports all OBJ files. F11 pauses/resumes simulation; F12 advances one frame while paused. F5 saves; F9 loads scene and restores OBJ assets.\n"
              << "Ctrl+N creates a new scene; Ctrl+Z/Ctrl+Y undo and redo; Ctrl+D duplicates; Delete removes the selected object.\n"
              << "F8 isolates the selected object. Ctrl+Shift+H inverts object visibility. Home grounds the selected object. F1 resets the scene; Ctrl+F1 validates it.\n"
              << "Select a child, then its parent: Ctrl+P attaches the previous selection. Ctrl+Shift+P unparents the current selection.\n"
              << "Ctrl+F5 manually reloads compiled SPIR-V shaders. Rebuild shader sources while Orion runs for automatic hot reload.\n"
              << "Ctrl+Shift+X/Y/Z aligns the selected object to the matching world origin axis. Ctrl+Shift+R resets rotation; Ctrl+Shift+S resets scale.\n"
              << "Ctrl+Shift+M mirrors across world X; Ctrl+Shift+N mirrors across world Z. Ctrl+Shift+T rotates 90 degrees. Ctrl+Shift+D creates a four-copy row.\n"
              << "Ctrl+Alt+G creates a 3x3 grid; Ctrl+Alt+V creates a vertical stack; Ctrl+Alt+R creates a radial array. Ctrl+Alt+F stops selected motion.\n"
              << "F10 hides/shows the integrated editor. Scene navigation: WASD, right mouse to look, wheel to change FOV, Shift to sprint, R to reset camera, Escape to release mouse or exit.\n";

    auto recreateSwapchain = [&]() -> bool {
        int width = 0;
        int height = 0;
        SDL_Vulkan_GetDrawableSize(windowManager.getWindow(), &width, &height);

        while (running && (width == 0 || height == 0)) {
            SDL_Event waitEvent{};
            if (SDL_WaitEvent(&waitEvent) == 0) {
                std::cerr << "SDL_WaitEvent failed: " << SDL_GetError() << '\n';
                return false;
            }
            if (waitEvent.type == SDL_QUIT ||
                (waitEvent.type == SDL_WINDOWEVENT &&
                 waitEvent.window.event == SDL_WINDOWEVENT_CLOSE)) {
                running = false;
                return false;
            }
            SDL_Vulkan_GetDrawableSize(windowManager.getWindow(), &width, &height);
        }
        if (!running) return false;

        if (vkDeviceWaitIdle(device.getDevice()) != VK_SUCCESS) {
            std::cerr << "vkDeviceWaitIdle failed while recreating the swapchain.\n";
            return false;
        }

        // Both renderers own pipelines tied to the current render pass.
        if (editorReady) editorUI.shutdownVulkanBackend();
        pipelineManager.destroyRenderPipeline();
        swapchainManager.shutdown();
        if (!swapchainManager.initialize(device.getDevice(), device.getPhysicalDevice(),
                device.getSurface(), windowManager.getWindow(),
                static_cast<uint32_t>(width), static_cast<uint32_t>(height))) {
            std::cerr << "Swapchain recreation failed.\n";
            return false;
        }
        // Rebuild against the new render pass and extent after a resize.
        graphicsPipeline = pipelineManager.createRenderPipeline(
            pipelineLayout, vertexShader, fragmentShader, swapchainManager.getRenderPass(),
            swapchainManager.getExtent().width, swapchainManager.getExtent().height);
        if (graphicsPipeline == VK_NULL_HANDLE) {
            std::cerr << "Graphics pipeline recreation failed.\n";
            return false;
        }
        if (editorReady && !editorUI.initializeVulkanBackend(
                swapchainManager.getRenderPass(),
                static_cast<uint32_t>(swapchainManager.getSwapchainImages().size()))) {
            std::cerr << "Dear ImGui Vulkan renderer could not be recreated.\n";
            editorReady = false;
        }
        imagesInFlight.assign(swapchainManager.getSwapchainImages().size(), VK_NULL_HANDLE);

        // Recreate presentation semaphores alongside the swapchain because
        // their lifetime and indexing are tied to its images.
        for (VkSemaphore semaphore : renderFinishedSemaphores) {
            if (semaphore != VK_NULL_HANDLE)
                vkDestroySemaphore(device.getDevice(), semaphore, nullptr);
        }
        renderFinishedSemaphores.assign(
            swapchainManager.getSwapchainImages().size(), VK_NULL_HANDLE);
        VkSemaphoreCreateInfo presentationSemaphoreInfo{};
        presentationSemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        for (VkSemaphore& semaphore : renderFinishedSemaphores) {
            if (vkCreateSemaphore(device.getDevice(), &presentationSemaphoreInfo,
                    nullptr, &semaphore) != VK_SUCCESS) {
                std::cerr << "Failed to recreate swapchain-image presentation semaphores.\n";
                return false;
            }
        }
        framebufferResized = false;
        return true;
    };

    while (running) {
        const Uint64 shaderPollNow = SDL_GetTicks64();
        if (shaderPollNow - lastShaderPoll >= 250) {
            lastShaderPoll = shaderPollNow;
            reloadShaders(false);
        }
        const auto preciseFrameStart = std::chrono::steady_clock::now();
        const Uint64 frameStart = SDL_GetTicks64();
        const float deltaSeconds = std::min(
            static_cast<float>(frameStart - previousFrameTime) / 1000.0f, 0.05f);
        previousFrameTime = frameStart;
        scene.update(deltaSeconds);

        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
            // F10 is a global editor command and must work even while an
            // Inspector text field or another UI widget owns keyboard input.
            if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F10) {
                editorUI.handleEvent(event);
                editorUI.toggleVisibility();
                if (mouseCaptured) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    mouseCaptured = false;
                }
                continue;
            }
            const bool editorGeneratedShortcut = event.type == SDL_KEYDOWN &&
                (event.key.keysym.scancode == SDL_SCANCODE_F13 ||
                 event.key.keysym.scancode == SDL_SCANCODE_F14 ||
                 event.key.keysym.scancode == SDL_SCANCODE_F15 ||
                 event.key.keysym.scancode == SDL_SCANCODE_F16);
            if (!editorGeneratedShortcut && editorUI.handleEvent(event)) continue;
            const Uint32 viewportWindowId = SDL_GetWindowID(windowManager.getWindow());
            if ((event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) &&
                event.key.windowID != viewportWindowId) continue;
            if (event.type == SDL_WINDOWEVENT &&
                event.window.windowID != viewportWindowId) continue;
            if ((event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP) &&
                event.button.windowID != viewportWindowId) continue;
            if (event.type == SDL_MOUSEMOTION &&
                event.motion.windowID != viewportWindowId) continue;
            if (event.type == SDL_MOUSEWHEEL &&
                event.wheel.windowID != viewportWindowId) continue;
            if (event.type == SDL_QUIT ||
                (event.type == SDL_WINDOWEVENT &&
                 event.window.event == SDL_WINDOWEVENT_CLOSE)) {
                running = false;
            } else if (event.type == SDL_WINDOWEVENT &&
                (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                 event.window.event == SDL_WINDOWEVENT_RESIZED ||
                 event.window.event == SDL_WINDOWEVENT_RESTORED)) {
                framebufferResized = true;
            } else if (event.type == SDL_MOUSEBUTTONDOWN &&
                event.button.button == SDL_BUTTON_RIGHT && !mouseCaptured) {
                if (SDL_SetRelativeMouseMode(SDL_TRUE) == 0) mouseCaptured = true;
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_n &&
                (event.key.keysym.mod & KMOD_CTRL) &&
                !(event.key.keysym.mod & (KMOD_SHIFT | KMOD_ALT))) {
                sceneHistory.record(scene);
                scene.reset();
                editorUI.log("New scene created.");
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_p && (event.key.keysym.mod & KMOD_CTRL) &&
                (event.key.keysym.mod & KMOD_SHIFT)) {
                sceneHistory.record(scene);
                std::cout << (scene.unparentSelected()
                    ? "Selected object detached from its parent; local transform retained.\n"
                    : "Selected object has no parent.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_p && (event.key.keysym.mod & KMOD_CTRL)) {
                sceneHistory.record(scene);
                std::cout << (scene.parentPreviousSelectionToSelected()
                    ? "Previous selection attached to current selection as its child.\n"
                    : "Select the child first, then its parent; floor and cyclic parenting are not allowed.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_p &&
                !(event.key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_SHIFT))) {
                scene.setAnimationEnabled(!scene.isAnimationEnabled());
                std::cout << "Scene animation "
                          << (scene.isAnimationEnabled() ? "resumed." : "paused.") << '\n';
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.sym == SDLK_1 ||
                 event.key.keysym.sym == SDLK_2 ||
                 event.key.keysym.sym == SDLK_3)) {
                const Vec3 spawnPosition{
                    camera.position.x + camera.forward().x * 3.0f,
                    camera.position.y + camera.forward().y * 3.0f,
                    camera.position.z + camera.forward().z * 3.0f
                };
                const MeshType mesh = event.key.keysym.sym == SDLK_1 ? MeshType::Cube :
                    (event.key.keysym.sym == SDLK_2 ? MeshType::Sphere : MeshType::Cylinder);
                sceneHistory.record(scene);
                if (scene.addObject(mesh, spawnPosition)) {
                    std::cout << "Spawned "
                              << (mesh == MeshType::Cube ? "cube" :
                                  (mesh == MeshType::Sphere ? "sphere" : "cylinder"))
                              << ". Scene objects: " << scene.getObjectCount() << '\n';
                } else {
                    std::cout << "Cannot create object: the 10000-object scene limit was reached.\n";
                }
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_BACKSPACE) {
                sceneHistory.record(scene);
                if (scene.removeLastObject())
                    std::cout << "Removed last scene object. Scene objects: "
                              << scene.getObjectCount() << '\n';
                else
                    std::cout << "The floor cannot be removed.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_DELETE) {
                sceneHistory.record(scene);
                if (scene.removeSelected())
                    std::cout << "Deleted selected object. Scene objects: "
                              << scene.getObjectCount() << '\n';
                else
                    std::cout << "Select a non-floor object before deleting.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_d && (event.key.keysym.mod & KMOD_CTRL) &&
                !(event.key.keysym.mod & KMOD_SHIFT)) {
                sceneHistory.record(scene);
                if (scene.duplicateSelected())
                    std::cout << "Duplicated object; the copy is now selected. Scene objects: "
                              << scene.getObjectCount() << '\n';
                else
                    std::cout << "Cannot duplicate the floor or exceed the scene object limit.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_z && (event.key.keysym.mod & KMOD_CTRL) &&
                !(event.key.keysym.mod & KMOD_SHIFT)) {
                if (sceneHistory.undo(scene))
                    std::cout << "Undo complete. Objects: " << scene.getObjectCount() << '\n';
                else
                    std::cout << "Nothing to undo.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_y && (event.key.keysym.mod & KMOD_CTRL) &&
                !(event.key.keysym.mod & KMOD_SHIFT)) {
                if (sceneHistory.redo(scene))
                    std::cout << "Redo complete. Objects: " << scene.getObjectCount() << '\n';
                else
                    std::cout << "Nothing to redo.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F8) {
                const bool validSelection = scene.getSelectedIndex() != 0 &&
                    scene.getSelectedObject() != nullptr;
                if (validSelection) {
                    sceneHistory.record(scene);
                    if (scene.isSelectedIsolated()) {
                        scene.showAllObjects();
                        std::cout << "Isolation cleared; all objects are visible.\n";
                    } else if (scene.isolateSelected()) {
                        std::cout << "Isolated selected object. Press F8 again to restore visibility.\n";
                    }
                } else {
                    std::cout << "Select a non-floor object to isolate.\n";
                }
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                event.key.keysym.sym == SDLK_h) {
                sceneHistory.record(scene);
                scene.invertObjectVisibility();
                std::cout << "Inverted visibility of all non-floor objects.\n";
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_HOME) {
                sceneHistory.record(scene);
                std::cout << (scene.groundSelected()
                    ? "Selected object placed on the ground.\n" : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                (event.key.keysym.sym == SDLK_x || event.key.keysym.sym == SDLK_y ||
                 event.key.keysym.sym == SDLK_z)) {
                sceneHistory.record(scene);
                bool changed = false;
                if (event.key.keysym.sym == SDLK_x) changed = scene.alignSelectedToOriginX();
                else if (event.key.keysym.sym == SDLK_y) changed = scene.alignSelectedToOriginY();
                else changed = scene.alignSelectedToOriginZ();
                std::cout << (changed ? "Selected object aligned to world origin axis.\n"
                                      : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                (event.key.keysym.sym == SDLK_r || event.key.keysym.sym == SDLK_s)) {
                sceneHistory.record(scene);
                const bool changed = event.key.keysym.sym == SDLK_r
                    ? scene.resetSelectedRotation() : scene.resetSelectedScale();
                std::cout << (changed ? (event.key.keysym.sym == SDLK_r
                    ? "Selected rotation reset.\n" : "Selected scale reset.\n")
                    : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                (event.key.keysym.sym == SDLK_m || event.key.keysym.sym == SDLK_n)) {
                sceneHistory.record(scene);
                const bool changed = event.key.keysym.sym == SDLK_m
                    ? scene.mirrorSelectedAcrossX() : scene.mirrorSelectedAcrossZ();
                std::cout << (changed ? (event.key.keysym.sym == SDLK_m
                    ? "Selected object mirrored across world X.\n" : "Selected object mirrored across world Z.\n")
                    : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                event.key.keysym.sym == SDLK_t) {
                sceneHistory.record(scene);
                std::cout << (scene.rotateSelectedQuarterTurn()
                    ? "Selected object rotated 90 degrees around Y.\n" : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_SHIFT) &&
                event.key.keysym.sym == SDLK_d) {
                sceneHistory.record(scene);
                const size_t created = scene.createSelectedArray(4, {1.5f, 0.0f, 0.0f});
                std::cout << (created > 0 ? "Created " + std::to_string(created) +
                    " copies in a linear X-axis array.\n" : "Could not create array; select an object and check the object limit.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_ALT) &&
                event.key.keysym.sym == SDLK_g) {
                sceneHistory.record(scene);
                const size_t created = scene.createSelectedGrid(3, 3, 1.5f);
                std::cout << (created > 0 ? "Created 3x3 object grid (" + std::to_string(created) +
                    " copies).\n" : "Could not create grid; select an object and check the object limit.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_ALT) &&
                event.key.keysym.sym == SDLK_v) {
                sceneHistory.record(scene);
                const size_t created = scene.createSelectedVerticalStack(5, 1.25f);
                std::cout << (created > 0 ? "Created vertical stack (" + std::to_string(created) +
                    " copies).\n" : "Could not create stack; select an object and check the object limit.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_ALT) &&
                event.key.keysym.sym == SDLK_r) {
                sceneHistory.record(scene);
                const size_t created = scene.createSelectedRadialArray(8, 3.0f);
                std::cout << (created > 0 ? "Created radial array (" + std::to_string(created) +
                    " copies).\n" : "Could not create radial array; select an object and check the object limit.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.mod & KMOD_CTRL) && (event.key.keysym.mod & KMOD_ALT) &&
                event.key.keysym.sym == SDLK_f) {
                sceneHistory.record(scene);
                std::cout << (scene.stopSelectedMotion()
                    ? "Stopped selected object rotation and physics motion.\n"
                    : "Select a non-floor object first.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F1 && (event.key.keysym.mod & KMOD_CTRL)) {
                const auto issues = SceneDiagnostics::validateScene(scene);
                std::cout << "\nORION SCENE VALIDATION: "
                          << (issues.empty() ? "PASS" : std::to_string(issues.size()) + " ISSUE(S)") << '\n';
                for (const std::string& issue : issues) std::cout << "[!] " << issue << '\n';
                if (issues.empty()) std::cout << "No invalid transforms or protected-floor issues detected.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F2) {
                std::cout << SceneDiagnostics::buildReport(scene);
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F3) {
                std::cout << (SceneDiagnostics::writeObjectCsv(scene, "orion_scene_objects.csv")
                    ? "Exported scene objects to orion_scene_objects.csv.\n"
                    : "Failed to export scene CSV.\n");
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F4) {
                std::cout << (SceneDiagnostics::writeReport(scene, "orion_scene_report.txt")
                    ? "Saved diagnostics to orion_scene_report.txt.\n"
                    : "Failed to write scene report.\n");
                std::cout << SceneDiagnostics::qualitySummary(scene);
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_t) {
                sceneHistory.record(scene);
                scene.resetSelectedTransform();
                std::cout << "Selected object's transform reset.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_g) {
                sceneHistory.record(scene);
                scene.toggleSelectedAnimation();
                std::cout << "Selected object spin "
                          << (scene.getSelectedObject() && SceneDiagnostics::isAnimated(*scene.getSelectedObject())
                              ? "enabled.\n" : "disabled.\n");
            } else if (event.type == SDL_MOUSEWHEEL) {
                fieldOfViewDegrees = std::clamp(
                    fieldOfViewDegrees - static_cast<float>(event.wheel.y) * 3.0f,
                    30.0f, 90.0f);
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_TAB) {
                scene.selectNext();
                const SceneObject* selected = scene.getSelectedObject();
                if (selected) {
                    const char* meshName = selected->mesh == MeshType::Cube ? "cube" :
                        (selected->mesh == MeshType::Sphere ? "sphere" :
                        (selected->mesh == MeshType::Cylinder ? "cylinder" : "floor"));
                    std::cout << "Selected " << meshName << " #" << scene.getSelectedIndex()
                              << " at (" << selected->transform.position.x << ", "
                              << selected->transform.position.y << ", "
                              << selected->transform.position.z << ").\n";
                }
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                (event.key.keysym.sym == SDLK_LEFT || event.key.keysym.sym == SDLK_RIGHT ||
                 event.key.keysym.sym == SDLK_UP || event.key.keysym.sym == SDLK_DOWN ||
                 event.key.keysym.sym == SDLK_PAGEUP || event.key.keysym.sym == SDLK_PAGEDOWN ||
                 event.key.keysym.sym == SDLK_q || event.key.keysym.sym == SDLK_e ||
                 event.key.keysym.sym == SDLK_KP_4 || event.key.keysym.sym == SDLK_KP_6 ||
                 event.key.keysym.sym == SDLK_KP_8 || event.key.keysym.sym == SDLK_KP_2 ||
                 event.key.keysym.sym == SDLK_i || event.key.keysym.sym == SDLK_k ||
                 event.key.keysym.sym == SDLK_j || event.key.keysym.sym == SDLK_l ||
                 event.key.keysym.sym == SDLK_u || event.key.keysym.sym == SDLK_o ||
                 event.key.keysym.sym == SDLK_EQUALS || event.key.keysym.sym == SDLK_PLUS ||
                 event.key.keysym.sym == SDLK_MINUS)) {
                sceneHistory.record(scene);
                constexpr float step = 0.12f;
                switch (event.key.keysym.sym) {
                case SDLK_LEFT: scene.moveSelected({-step, 0.0f, 0.0f}); break;
                case SDLK_RIGHT: scene.moveSelected({step, 0.0f, 0.0f}); break;
                case SDLK_UP: scene.moveSelected({0.0f, 0.0f, -step}); break;
                case SDLK_DOWN: scene.moveSelected({0.0f, 0.0f, step}); break;
                case SDLK_PAGEUP: scene.moveSelected({0.0f, step, 0.0f}); break;
                case SDLK_PAGEDOWN: scene.moveSelected({0.0f, -step, 0.0f}); break;
                case SDLK_q: scene.rotateSelected(-0.12f); break;
                case SDLK_e: scene.rotateSelected(0.12f); break;
                case SDLK_KP_4: scene.rotateSelectedAxis({-0.12f, 0.0f, 0.0f}); break;
                case SDLK_KP_6: scene.rotateSelectedAxis({0.12f, 0.0f, 0.0f}); break;
                case SDLK_KP_8: scene.rotateSelectedAxis({0.0f, 0.0f, -0.12f}); break;
                case SDLK_KP_2: scene.rotateSelectedAxis({0.0f, 0.0f, 0.12f}); break;
                case SDLK_i: scene.scaleSelectedAxes({0.0f, 0.08f, 0.0f}); break;
                case SDLK_k: scene.scaleSelectedAxes({0.0f, -0.08f, 0.0f}); break;
                case SDLK_j: scene.scaleSelectedAxes({0.08f, 0.0f, 0.0f}); break;
                case SDLK_l: scene.scaleSelectedAxes({-0.08f, 0.0f, 0.0f}); break;
                case SDLK_u: scene.scaleSelectedAxes({0.0f, 0.0f, 0.08f}); break;
                case SDLK_o: scene.scaleSelectedAxes({0.0f, 0.0f, -0.08f}); break;
                case SDLK_EQUALS:
                case SDLK_PLUS: scene.scaleSelected(0.08f); break;
                case SDLK_MINUS: scene.scaleSelected(-0.08f); break;
                default: break;
                }
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F11) {
                scene.toggleSimulationPaused();
                std::cout << (scene.isSimulationPaused()
                    ? "Simulation paused. Press F12 to advance one frame.\n"
                    : "Simulation resumed.\n");
                
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F12) {
                if (scene.isSimulationPaused()) {
                    scene.requestSimulationStep();
                    std::cout << "Single simulation step queued.\n";
                } else {
                    std::cout << "Pause simulation with F11 before single-stepping.\n";
                }
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F7) {
                namespace fs = std::filesystem;
                std::error_code directoryError;
                size_t queuedImports = 0;
                const size_t remainingSlots = scene.getObjectCount() < 10000
                    ? 10000 - scene.getObjectCount() : 0;
                fs::directory_iterator iterator("assets", directoryError);
                const fs::directory_iterator end;
                while (!directoryError && iterator != end &&
                    queuedImports < remainingSlots) {
                    const fs::directory_entry& entry = *iterator;
                    std::error_code entryError;
                    if (entry.is_regular_file(entryError) && !entryError) {
                        std::string extension = entry.path().extension().string();
                        std::transform(extension.begin(), extension.end(), extension.begin(),
                            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                        const std::string candidate = entry.path().generic_string();
                        const bool alreadyLoaded = std::find(importedMeshPaths.begin(),
                            importedMeshPaths.end(), candidate) != importedMeshPaths.end();
                        const bool alreadyAttempted = std::find(attemptedBatchImportPaths.begin(),
                            attemptedBatchImportPaths.end(), candidate) != attemptedBatchImportPaths.end();
                        if (extension == ".obj" && !alreadyLoaded && !alreadyAttempted)
                            ++queuedImports;
                    }
                    iterator.increment(directoryError);
                }
                const Uint32 viewportId = SDL_GetWindowID(windowManager.getWindow());
                size_t successfullyQueued = 0;
                for (size_t i = 0; i < queuedImports; ++i) {
                    SDL_Event importEvent{};
                    importEvent.type = SDL_KEYDOWN;
                    importEvent.key.windowID = viewportId;
                    importEvent.key.repeat = 0;
                    importEvent.key.keysym.sym = SDLK_F6;
                    // A private synthetic scancode distinguishes batch attempts
                    // from a physical F6 press, so failed assets are skipped once.
                    importEvent.key.keysym.scancode = SDL_SCANCODE_F13;
                    if (SDL_PushEvent(&importEvent) == 1) ++successfullyQueued;
                }
                pendingBatchImportEvents += successfullyQueued;
                std::cout << "Queued batch import for " << successfullyQueued
                          << " new OBJ file(s).\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F6) {
                namespace fs = std::filesystem;
                std::vector<std::string> candidates;
                std::error_code directoryError;
                fs::directory_iterator iterator("assets", directoryError);
                const fs::directory_iterator end;
                while (!directoryError && iterator != end) {
                    const fs::directory_entry& entry = *iterator;
                    std::error_code entryError;
                    if (entry.is_regular_file(entryError) && !entryError) {
                        std::string extension = entry.path().extension().string();
                        std::transform(extension.begin(), extension.end(), extension.begin(),
                            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                        if (extension == ".obj")
                            candidates.push_back(entry.path().generic_string());
                    }
                    iterator.increment(directoryError);
                }
                std::sort(candidates.begin(), candidates.end());
                const bool batchImportEvent =
                    event.key.keysym.scancode == SDL_SCANCODE_F13;
                if (batchImportEvent && pendingBatchImportEvents > 0)
                    --pendingBatchImportEvents;
                std::string path;
                for (const std::string& candidate : candidates) {
                    const bool alreadyLoaded = std::find(importedMeshPaths.begin(),
                        importedMeshPaths.end(), candidate) != importedMeshPaths.end();
                    const bool alreadyAttempted = batchImportEvent &&
                        std::find(attemptedBatchImportPaths.begin(),
                            attemptedBatchImportPaths.end(), candidate) !=
                            attemptedBatchImportPaths.end();
                    if (!alreadyLoaded && !alreadyAttempted) {
                        path = candidate;
                        if (batchImportEvent)
                            attemptedBatchImportPaths.push_back(candidate);
                        break;
                    }
                }
                if (path.empty()) {
                    std::cout << (candidates.empty()
                        ? "No OBJ files found. Put .obj models in the assets/ folder.\n"
                        : "All OBJ files in assets/ are already loaded. Add another .obj file to import it.\n");
                } else if (scene.getObjectCount() >= 10000) {
                    std::cout << "Cannot import another object: the 10000-object scene limit was reached.\n";
                } else {
                    ObjMeshData mesh = ObjLoader::load(path);
                    if (!mesh.error.empty()) {
                        std::cout << "OBJ import failed: " << mesh.error << "\n";
                    } else {
                        uint32_t assetIndex = UINT32_MAX;
                        if (!bufferManager.createImportedBuffers(mesh.vertices, mesh.indices, assetIndex)) {
                            std::cout << "OBJ parsed, but Vulkan GPU upload failed.\n";
                        } else {
                            const Vec3 forward = camera.forward();
                            const Vec3 position{camera.position.x + forward.x * 4.0f,
                                camera.position.y + forward.y * 4.0f,
                                camera.position.z + forward.z * 4.0f};
                            sceneHistory.record(scene);
                            if (scene.addImportedObject(path, position)) {
                                importedMeshPaths.push_back(path);
                                std::cout << "Imported [" << assetIndex << "] " << path << " ("
                                    << mesh.vertices.size() << " vertices, "
                                    << mesh.indices.size() / 3 << " triangles). Loaded assets: "
                                    << importedMeshPaths.size() << '\n';
                            } else {
                                std::cout << "OBJ uploaded but could not be added to the scene.\n";
                            }
                        }
                    }
                }
                if (batchImportEvent && pendingBatchImportEvents == 0)
                    attemptedBatchImportPaths.clear();
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F5 && (event.key.keysym.mod & KMOD_CTRL)) {
                std::cout << (reloadShaders(true)
                    ? "Manual shader reload completed.\n"
                    : "Manual shader reload did not replace the active pipeline.\n");
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F5) {
                std::cout << (scene.save("orion_scene.txt")
                    ? "Scene saved to orion_scene.txt.\n"
                    : "Failed to save scene.\n");
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F9) {
                sceneHistory.record(scene);
                if (scene.load("orion_scene.txt")) {
                    std::cout << "Scene loaded from orion_scene.txt.\n";
                    restoreImportedAssetsFromScene();
                } else {
                    std::cout << "Scene load failed; current scene was kept.\n";
                }
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_F1 &&
                !(event.key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_SHIFT))) {
                sceneHistory.record(scene);
                scene.reset();
                std::cout << "Scene reset to its default layout.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0 &&
                event.key.keysym.sym == SDLK_r) {
                camera = Camera{};
                if (mouseCaptured) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    mouseCaptured = false;
                }
                std::cout << "Camera position and orientation reset.\n";
            } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                if (mouseCaptured) {
                    SDL_SetRelativeMouseMode(SDL_FALSE);
                    mouseCaptured = false;
                } else {
                    running = false;
                }
            } else if (event.type == SDL_MOUSEMOTION && mouseCaptured) {
                camera.rotateFromMouse(event.motion.xrel, event.motion.yrel);
            }
        }
        if (!running) break;

        const double instantaneousFps = deltaSeconds > 0.0001f
            ? 1.0 / static_cast<double>(deltaSeconds) : 0.0;
        editorUI.setPerformanceStats(currentFrameWorkMs,
            gpuProfiler.getLastMilliseconds(),
            gpuProfiler.isEnabled() && gpuProfiler.hasResult(),
            instantaneousFps, previousDrawCalls, previousTriangles, previousCulledObjects);
        editorUI.beginFrame(deltaSeconds);

        const Uint32 viewportId = SDL_GetWindowID(windowManager.getWindow());
        auto enqueueEditorShortcut = [&](SDL_Keycode key, SDL_Scancode marker) {
            SDL_Event shortcut{};
            shortcut.type = SDL_KEYDOWN;
            shortcut.key.windowID = viewportId;
            shortcut.key.repeat = 0;
            shortcut.key.keysym.sym = key;
            shortcut.key.keysym.scancode = marker;
            SDL_PushEvent(&shortcut);
        };
        if (editorUI.consumeImportRequest())
            enqueueEditorShortcut(SDLK_F6, SDL_SCANCODE_F14);
        if (editorUI.consumeImportAllRequest())
            enqueueEditorShortcut(SDLK_F7, SDL_SCANCODE_F15);
        if (editorUI.consumeLoadRequest())
            enqueueEditorShortcut(SDLK_F9, SDL_SCANCODE_F16);

        // Viewport navigation is active only when its docked scene tab has focus.
        if (SDL_GetKeyboardFocus() == windowManager.getWindow() &&
            (editorUI.isViewportFocused() || !editorUI.isVisible() || mouseCaptured)) {
            const Uint8* keys = SDL_GetKeyboardState(nullptr);
            Vec3 movement{0.0f, 0.0f, 0.0f};
            const Vec3 forward = camera.forward();
            const Vec3 right = camera.right();
            if (keys[SDL_SCANCODE_W]) { movement.x += forward.x; movement.z += forward.z; }
            if (keys[SDL_SCANCODE_S]) { movement.x -= forward.x; movement.z -= forward.z; }
            if (keys[SDL_SCANCODE_D]) { movement.x += right.x; movement.z += right.z; }
            if (keys[SDL_SCANCODE_A]) { movement.x -= right.x; movement.z -= right.z; }
            if (keys[SDL_SCANCODE_SPACE]) movement.y += 1.0f;
            if (keys[SDL_SCANCODE_LCTRL] || keys[SDL_SCANCODE_RCTRL]) movement.y -= 1.0f;
            const float movementLength = std::sqrt(
                movement.x * movement.x + movement.y * movement.y + movement.z * movement.z);
            if (movementLength > 0.0001f) {
                movement.x /= movementLength;
                movement.y /= movementLength;
                movement.z /= movementLength;
                const float speedMultiplier = (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) ? 3.0f : 1.0f;
                camera.move(movement, deltaSeconds * speedMultiplier);
            }
        }

        if (vkWaitForFences(device.getDevice(), 1, &inFlightFences[currentFrame],
                VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            std::cerr << "vkWaitForFences failed.\n";
            break;
        }
        gpuProfiler.collect(currentFrame);

        uint32_t imageIndex = 0;
        VkResult result = vkAcquireNextImageKHR(device.getDevice(),
            swapchainManager.getSwapchain(), UINT64_MAX,
            imageAvailableSemaphores[currentFrame], VK_NULL_HANDLE, &imageIndex);

        if (result == VK_ERROR_OUT_OF_DATE_KHR) {
            if (!recreateSwapchain()) break;
            continue;
        }
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
            std::cerr << "vkAcquireNextImageKHR failed: " << result << '\n';
            break;
        }
        const bool acquireSuboptimal = result == VK_SUBOPTIMAL_KHR;

        if (imageIndex >= imagesInFlight.size()) {
            std::cerr << "Vulkan returned a swapchain image index outside the tracked range.\n";
            break;
        }
        if (imagesInFlight[imageIndex] != VK_NULL_HANDLE &&
            vkWaitForFences(device.getDevice(), 1, &imagesInFlight[imageIndex],
                VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            std::cerr << "Waiting for a swapchain image's previous frame failed.\n";
            break;
        }

        if (vkResetFences(device.getDevice(), 1, &inFlightFences[currentFrame]) != VK_SUCCESS) {
            std::cerr << "vkResetFences failed.\n";
            break;
        }

        imagesInFlight[imageIndex] = inFlightFences[currentFrame];

        VkCommandBuffer commandBuffer = commandBuffers[currentFrame];
        if (vkResetCommandBuffer(commandBuffer, 0) != VK_SUCCESS) {
            std::cerr << "vkResetCommandBuffer failed.\n";
            break;
        }

        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
        if (result != VK_SUCCESS) {
            std::cerr << "vkBeginCommandBuffer failed: " << result << '\n';
            break;
        }

        gpuProfiler.begin(commandBuffer, currentFrame);

        VkClearValue clearValues[2]{};
        clearValues[0].color = {{0.025f, 0.045f, 0.085f, 1.0f}};
        clearValues[1].depthStencil = {1.0f, 0};
        VkRenderPassBeginInfo renderPassInfo{};
        renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        renderPassInfo.renderPass = swapchainManager.getRenderPass();
        renderPassInfo.framebuffer = swapchainManager.getFramebuffers()[imageIndex];
        renderPassInfo.renderArea.offset = {0, 0};
        renderPassInfo.renderArea.extent = swapchainManager.getExtent();
        renderPassInfo.clearValueCount = 2;
        renderPassInfo.pClearValues = clearValues;

        vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

        const VkExtent2D swapchainExtent = swapchainManager.getExtent();
        const EditorUI::ViewportRect sceneViewport = editorUI.getViewportRect();
        float renderX = 0.0f;
        float renderY = 0.0f;
        float renderRight = static_cast<float>(swapchainExtent.width);
        float renderBottom = static_cast<float>(swapchainExtent.height);
        if (editorUI.isVisible() && sceneViewport.valid) {
            renderX = sceneViewport.x * sceneViewport.framebufferScaleX;
            renderY = sceneViewport.y * sceneViewport.framebufferScaleY;
            renderRight = (sceneViewport.x + sceneViewport.width) *
                sceneViewport.framebufferScaleX;
            renderBottom = (sceneViewport.y + sceneViewport.height) *
                sceneViewport.framebufferScaleY;
            renderX = std::clamp(renderX, 0.0f, static_cast<float>(swapchainExtent.width));
            renderY = std::clamp(renderY, 0.0f, static_cast<float>(swapchainExtent.height));
            renderRight = std::clamp(renderRight, renderX, static_cast<float>(swapchainExtent.width));
            renderBottom = std::clamp(renderBottom, renderY, static_cast<float>(swapchainExtent.height));
        }
        float renderWidth = renderRight - renderX;
        float renderHeight = renderBottom - renderY;
        if (renderWidth < 1.0f || renderHeight < 1.0f) {
            renderX = renderY = 0.0f;
            renderWidth = static_cast<float>(swapchainExtent.width);
            renderHeight = static_cast<float>(swapchainExtent.height);
            renderRight = renderWidth;
            renderBottom = renderHeight;
        }

        VkViewport viewport{};
        viewport.x = renderX;
        viewport.y = renderY;
        viewport.width = renderWidth;
        viewport.height = renderHeight;
        viewport.minDepth = 0.0f;
        viewport.maxDepth = 1.0f;
        vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

        const int32_t scissorLeft = static_cast<int32_t>(std::floor(renderX));
        const int32_t scissorTop = static_cast<int32_t>(std::floor(renderY));
        const int32_t scissorRight = static_cast<int32_t>(std::ceil(renderRight));
        const int32_t scissorBottom = static_cast<int32_t>(std::ceil(renderBottom));
        VkRect2D scissor{};
        scissor.offset = {scissorLeft, scissorTop};
        scissor.extent = {
            static_cast<uint32_t>(std::max(0, scissorRight - scissorLeft)),
            static_cast<uint32_t>(std::max(0, scissorBottom - scissorTop))
        };
        vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

        const float aspect = renderWidth / renderHeight;
        const Mat4 view = camera.viewMatrix();
        constexpr float degreesToRadians = 0.017453292519943295f;
        const Mat4 projection = Mat4::perspective(
            fieldOfViewDegrees * degreesToRadians, aspect, 0.1f, 100.0f);
        const auto frustumPlanes = extractFrustumPlanes(projection * view);
        size_t frustumCulledObjects = 0;
        size_t renderedDrawCalls = 0;
        size_t renderedTriangles = 0;
        for (size_t objectIndex = 0; objectIndex < scene.getObjects().size(); ++objectIndex) {
            const SceneObject& object = scene.getObjects()[objectIndex];
            if (!scene.isVisibleInHierarchy(objectIndex)) continue;
            const Mat4 world = scene.worldMatrix(objectIndex);
            const Vec3 worldPosition{world.values[12], world.values[13], world.values[14]};
            if (object.mesh != MeshType::Floor &&
                !sphereInsideFrustum(frustumPlanes, worldPosition,
                    objectBoundingRadius(object, world))) {
                ++frustumCulledObjects;
                continue;
            }
            const bool isFloor = object.mesh == MeshType::Floor;
            const bool isSphere = object.mesh == MeshType::Sphere;
            const bool isCylinder = object.mesh == MeshType::Cylinder;
            const bool isImported = object.mesh == MeshType::Imported;
            uint32_t importedAssetIndex = UINT32_MAX;
            if (isImported) {
                const auto found = std::find(importedMeshPaths.begin(), importedMeshPaths.end(), object.assetPath);
                if (found == importedMeshPaths.end()) continue;
                importedAssetIndex = static_cast<uint32_t>(std::distance(importedMeshPaths.begin(), found));
            }
            const VkBuffer vertexBuffer = isImported ? bufferManager.getImportedVertexBuffer(importedAssetIndex) :
                (isFloor ? bufferManager.getFloorVertexBuffer() :
                (isSphere ? bufferManager.getSphereVertexBuffer() :
                (isCylinder ? bufferManager.getCylinderVertexBuffer() : bufferManager.getVertexBuffer())));
            const VkBuffer indexBuffer = isImported ? bufferManager.getImportedIndexBuffer(importedAssetIndex) :
                (isFloor ? bufferManager.getFloorIndexBuffer() :
                (isSphere ? bufferManager.getSphereIndexBuffer() :
                (isCylinder ? bufferManager.getCylinderIndexBuffer() : bufferManager.getIndexBuffer())));
            const uint32_t indexCount = isImported ? bufferManager.getImportedIndexCount(importedAssetIndex) :
                (isFloor ? bufferManager.getFloorIndexCount() :
                (isSphere ? bufferManager.getSphereIndexCount() :
                (isCylinder ? bufferManager.getCylinderIndexCount() : bufferManager.getIndexCount())));
            const VkDeviceSize vertexOffset = 0;
            vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);
            vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0, VK_INDEX_TYPE_UINT32);

            const Mat4& model = world;
            const Mat4 mvp = projection * view * model;

            // The vertex shader only consumes the model matrix's XYZ rows for
            // positions and normals. Its homogeneous row carries compact
            // per-draw data without exceeding Vulkan's 128-byte minimum.
            Mat4 shaderModel = model;
            const Vec3 cameraForward = camera.forward();
            shaderModel.values[3] = cameraForward.x;
            shaderModel.values[7] = cameraForward.y;
            shaderModel.values[11] = cameraForward.z;
            const SceneObject& materialObject = object;
            const uint32_t roughnessByte = static_cast<uint32_t>(std::lround(
                std::clamp(materialObject.roughness, 0.05f, 1.0f) * 255.0f));
            const uint32_t metallicByte = static_cast<uint32_t>(std::lround(
                std::clamp(materialObject.metallic, 0.0f, 1.0f) * 255.0f));
            const uint32_t floorFlag = materialObject.mesh == MeshType::Floor
                ? (1u << 19u) : 0u;
            const uint32_t packedMaterial = 0x3F800000u |
                (materialObject.materialColor & 0x7u) |
                ((roughnessByte & 0xFFu) << 3u) |
                ((metallicByte & 0xFFu) << 11u) |
                floorFlag;
            std::memcpy(&shaderModel.values[15], &packedMaterial, sizeof(packedMaterial));

            std::array<float, 32> pushData{};
            std::copy(mvp.values.begin(), mvp.values.end(), pushData.begin());
            std::copy(shaderModel.values.begin(), shaderModel.values.end(), pushData.begin() + 16);
            vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT,
                0, static_cast<uint32_t>(sizeof(pushData)), pushData.data());
            vkCmdDrawIndexed(commandBuffer, indexCount, 1, 0, 0, 0);
            ++renderedDrawCalls;
            renderedTriangles += static_cast<size_t>(indexCount / 3);
        }
        // Docked panels and tabs are drawn into the primary Vulkan swapchain image.
        editorUI.render(commandBuffer);
        vkCmdEndRenderPass(commandBuffer);
        gpuProfiler.end(commandBuffer, currentFrame);

        result = vkEndCommandBuffer(commandBuffer);
        if (result != VK_SUCCESS) {
            std::cerr << "vkEndCommandBuffer failed: " << result << '\n';
            break;
        }

        const VkPipelineStageFlags waitStages[] = {
            VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
        };
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.waitSemaphoreCount = 1;
        submitInfo.pWaitSemaphores = &imageAvailableSemaphores[currentFrame];
        submitInfo.pWaitDstStageMask = waitStages;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        submitInfo.signalSemaphoreCount = 1;
        submitInfo.pSignalSemaphores = &renderFinishedSemaphores[imageIndex];

        result = vkQueueSubmit(device.getGraphicsQueue(), 1, &submitInfo, inFlightFences[currentFrame]);
        if (result != VK_SUCCESS) {
            std::cerr << "vkQueueSubmit failed: " << result << '\n';
            break;
        }

        VkPresentInfoKHR presentInfo{};
        presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        presentInfo.waitSemaphoreCount = 1;
        presentInfo.pWaitSemaphores = &renderFinishedSemaphores[imageIndex];
        const VkSwapchainKHR swapchains[] = { swapchainManager.getSwapchain() };
        presentInfo.swapchainCount = 1;
        presentInfo.pSwapchains = swapchains;
        presentInfo.pImageIndices = &imageIndex;

        const VkResult presentResult = vkQueuePresentKHR(device.getGraphicsQueue(), &presentInfo);
        const bool shouldRecreate = framebufferResized ||
            acquireSuboptimal ||
            presentResult == VK_ERROR_OUT_OF_DATE_KHR ||
            presentResult == VK_SUBOPTIMAL_KHR;

        if (presentResult != VK_SUCCESS && presentResult != VK_ERROR_OUT_OF_DATE_KHR &&
            presentResult != VK_SUBOPTIMAL_KHR) {
            std::cerr << "vkQueuePresentKHR failed: " << presentResult << '\n';
            break;
        }

        if (shouldRecreate && !recreateSwapchain()) {
            break;
        }
        currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
        previousDrawCalls = renderedDrawCalls;
        previousTriangles = renderedTriangles;
        previousCulledObjects = frustumCulledObjects;

        // Update diagnostics at a low frequency to avoid title-bar work every frame.
        currentFrameWorkMs = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - preciseFrameStart).count();
        frameWorkMs[frameSampleCursor] = currentFrameWorkMs;
        frameSampleCursor = (frameSampleCursor + 1) % frameWorkMs.size();
        frameSampleCount = std::min(frameSampleCount + 1, frameWorkMs.size());
        ++titleFrameCount;
        const Uint64 titleNow = SDL_GetTicks64();
        if (titleNow - titleUpdateTime >= 500) {
            const double elapsedSeconds = static_cast<double>(titleNow - titleUpdateTime) / 1000.0;
            const double fps = static_cast<double>(titleFrameCount) / elapsedSeconds;
            double averageWorkMs = 0.0;
            double peakWorkMs = 0.0;
            for (size_t i = 0; i < frameSampleCount; ++i) {
                averageWorkMs += frameWorkMs[i];
                peakWorkMs = std::max(peakWorkMs, frameWorkMs[i]);
            }
            if (frameSampleCount > 0) averageWorkMs /= static_cast<double>(frameSampleCount);
            size_t visibleObjects = 0;
            for (size_t objectIndex = 0; objectIndex < scene.getObjects().size(); ++objectIndex) {
                if (scene.isVisibleInHierarchy(objectIndex)) ++visibleObjects;
            }
            std::ostringstream diagnostics;
            diagnostics << std::fixed << std::setprecision(1)
                << "Orion | " << static_cast<int>(fps) << " FPS"
                << " | CPU " << averageWorkMs << " ms avg/" << peakWorkMs << " ms peak";
            if (gpuProfiler.isEnabled() && gpuProfiler.hasResult()) {
                diagnostics << " | GPU " << gpuProfiler.getLastMilliseconds() << " ms";
            } else if (!gpuProfiler.isEnabled()) {
                diagnostics << " | GPU timing unavailable";
            }
            diagnostics
                << " | Visible " << visibleObjects << "/" << scene.getObjectCount()
                << " | Culled " << frustumCulledObjects
                << " | Draws " << renderedDrawCalls
                << " | Tris " << renderedTriangles
                << " | Phys " << scene.getPhysicsSubstepsThisUpdate() << " steps "
                << scene.getPhysicsBroadphaseCandidates()
                << "/" << scene.getPhysicsNarrowPhaseTests()
                << "/" << scene.getPhysicsResolvedCollisions()
                << " | Assets " << importedMeshPaths.size()
                << " | " << (scene.isSimulationPaused() ? "PAUSED" : "SIM")
                << " | Selected " << scene.getSelectedIndex()
                << " | FOV " << static_cast<int>(fieldOfViewDegrees) << " deg";
            const std::string title = diagnostics.str();
            SDL_SetWindowTitle(windowManager.getWindow(), title.c_str());
            titleUpdateTime = titleNow;
            titleFrameCount = 0;
        }
        

        // Keep the prototype renderer near 60 FPS instead of burning GPU
        // time producing frames faster than needed. Remove/configure this
        // cap later when the engine has a frame-pacing/settings system.
        const Uint64 frameElapsed = SDL_GetTicks64() - frameStart;
        if (frameElapsed < TARGET_FRAME_TIME_MS) {
            SDL_Delay(static_cast<Uint32>(TARGET_FRAME_TIME_MS - frameElapsed));
        }
    }

    if (mouseCaptured) SDL_SetRelativeMouseMode(SDL_FALSE);
    vkDeviceWaitIdle(device.getDevice());
    editorUI.shutdown();
    gpuProfiler.shutdown();
    for (VkFence fence : inFlightFences)
        if (fence != VK_NULL_HANDLE) vkDestroyFence(device.getDevice(), fence, nullptr);
    for (VkSemaphore semaphore : renderFinishedSemaphores)
        if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device.getDevice(), semaphore, nullptr);
    for (VkSemaphore semaphore : imageAvailableSemaphores)
        if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device.getDevice(), semaphore, nullptr);

    bufferManager.shutdown();
    resourceManager.shutdown();
    pipelineManager.shutdown();
    commandBufferPool.shutdown();
    swapchainManager.shutdown();
    device.shutdown();
    windowManager.shutdown();

    std::cout << "Orion shutdown complete.\n";
    return 0;
}
