#pragma once

#include <SDL.h>
#include <vulkan/vulkan.h>
#include <imgui.h>

#include <array>
#include <cstddef>
#include <deque>
#include <string>
#include <vector>

#include "renderer/Camera.h"
#include "renderer/SceneTools.h"

class EditorUI {
public:
    struct ViewportRect {
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        float framebufferScaleX = 1.0f;
        float framebufferScaleY = 1.0f;
        bool valid = false;
    };

    EditorUI(Scene& scene, SceneHistory& history, Camera& camera);
    ~EditorUI();

    EditorUI(const EditorUI&) = delete;
    EditorUI& operator=(const EditorUI&) = delete;

    bool initialize(SDL_Window* window, VkInstance instance,
        VkPhysicalDevice physicalDevice, VkDevice device, VkQueue graphicsQueue,
        uint32_t graphicsQueueFamilyIndex, VkRenderPass renderPass,
        uint32_t swapchainImageCount);
    void shutdown();
    void shutdownVulkanBackend();
    bool initializeVulkanBackend(VkRenderPass renderPass, uint32_t swapchainImageCount);

    // Process every SDL event through the UI platform backend. Returns true
    // when the editor should consume the event instead of viewport controls.
    bool handleEvent(const SDL_Event& event);
    void beginFrame(float deltaSeconds);
    void render(VkCommandBuffer commandBuffer);

    void toggleVisibility();
    bool isVisible() const { return visible && isAvailable(); }
    bool isAvailable() const { return contextCreated && sdlBackendReady && vulkanBackendReady; }
    bool isViewportFocused() const { return viewportFocused; }
    bool isViewportHovered() const { return viewportHovered; }
    ViewportRect getViewportRect() const { return viewportRect; }

    bool consumeImportRequest();
    bool consumeImportAllRequest();
    bool consumeLoadRequest();

    void setPerformanceStats(double cpuFrameMs, double gpuFrameMs,
        bool hasGpuTiming, double framesPerSecond,
        size_t drawCalls, size_t triangles, size_t culledObjects);
    void log(const std::string& message);

private:
    Scene& scene;
    SceneHistory& history;
    Camera& camera;

    SDL_Window* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamilyIndex = UINT32_MAX;

    bool contextCreated = false;
    bool sdlBackendReady = false;
    bool vulkanBackendReady = false;
    bool visible = true;
    bool viewportHovered = false;
    bool viewportFocused = false;
    bool importRequested = false;
    bool importAllRequested = false;
    bool loadRequested = false;
    bool showHierarchy = true;
    bool showInspector = true;
    bool showProject = true;
    bool showConsole = true;
    bool showProfiler = true;
    bool showWorldSettings = true;
    bool showDiagnostics = false;
    bool showScene = true;
    bool autoScrollConsole = true;
    bool resetLayoutRequested = false;

    ViewportRect viewportRect;
    float deltaSeconds = 0.0f;

    std::array<char, 64> nameBuffer{};
    std::array<char, 96> hierarchySearch{};
    std::array<char, 128> consoleFilter{};
    std::string nameBufferOriginal;
    size_t nameBufferSelection = static_cast<size_t>(-1);
    std::string status = "READY";
    std::deque<std::string> consoleLines;

    struct ProjectAsset {
        std::string name;
        std::string type;
        std::string size;
    };
    std::vector<ProjectAsset> projectAssets;
    std::string projectBrowserError;
    Uint64 projectBrowserLastRefresh = 0;
    std::vector<std::string> cachedDiagnostics;
    std::string cachedQualitySummary;
    Uint64 diagnosticsLastRefresh = 0;

    double cpuFrameMs = 0.0;
    double gpuFrameMs = 0.0;
    double framesPerSecond = 0.0;
    size_t drawCalls = 0;
    size_t triangles = 0;
    size_t culledObjects = 0;
    bool hasGpuTiming = false;

    void applyStyle();
    void drawMainMenuBar();
    void drawToolbar();
    void drawDockspace();
    void buildDefaultDockLayout(ImGuiID dockspaceId, const ImVec2& size);
    void drawSceneViewport();
    void drawHierarchy();
    void drawHierarchyNode(size_t index,
        const std::vector<std::vector<size_t>>& children);
    void drawInspector();
    void drawProject();
    void refreshProjectAssets();
    void drawConsole();
    void drawProfiler();
    void drawWorldSettings();
    void drawDiagnostics();
    void drawStatusBar();

    void spawn(MeshType mesh);
    void duplicateSelected();
    void deleteSelected();
    void saveScene();
    void requestLoadScene();
    void focusSelected();
    void frameScene();
    void setStatus(const std::string& message);
    void recordBeforeControlChange();
    void toggleSelectedPhysics(bool enabled);
};
