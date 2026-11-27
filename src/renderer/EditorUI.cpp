#include "renderer/EditorUI.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_vulkan.h>

#include "third_party/imgui_impl_sdl2.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <system_error>
#include <utility>

EditorUI::EditorUI(Scene& sceneReference, SceneHistory& sceneHistory, Camera& editorCamera)
    : scene(sceneReference), history(sceneHistory), camera(editorCamera) {}

EditorUI::~EditorUI() {
    shutdown();
}

bool EditorUI::initialize(SDL_Window* mainWindow, VkInstance vulkanInstance,
    VkPhysicalDevice vulkanPhysicalDevice, VkDevice logicalDevice,
    VkQueue queue, uint32_t queueFamily, VkRenderPass renderPass,
    uint32_t swapchainImageCount) {
    if (!mainWindow || vulkanInstance == VK_NULL_HANDLE ||
        vulkanPhysicalDevice == VK_NULL_HANDLE || logicalDevice == VK_NULL_HANDLE ||
        queue == VK_NULL_HANDLE || renderPass == VK_NULL_HANDLE ||
        swapchainImageCount < 2) {
        setStatus("EDITOR INITIALIZATION FAILED: INVALID VULKAN SETUP");
        return false;
    }

    window = mainWindow;
    instance = vulkanInstance;
    physicalDevice = vulkanPhysicalDevice;
    device = logicalDevice;
    graphicsQueue = queue;
    graphicsQueueFamilyIndex = queueFamily;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    contextCreated = true;

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.IniFilename = "orion_editor.ini";
    applyStyle();

    if (!ImGui_ImplSDL2_InitForVulkan(window)) {
        setStatus("EDITOR INITIALIZATION FAILED: SDL2 BACKEND");
        shutdown();
        return false;
    }
    sdlBackendReady = true;

    if (!initializeVulkanBackend(renderPass, swapchainImageCount)) {
        setStatus("EDITOR INITIALIZATION FAILED: VULKAN BACKEND");
        shutdown();
        return false;
    }

    log("Orion editor workspace initialized.");
    log("Dock panels by dragging their tabs. Layout is saved automatically.");
    setStatus("READY");
    return true;
}

bool EditorUI::initializeVulkanBackend(VkRenderPass renderPass,
    uint32_t swapchainImageCount) {
    if (!contextCreated || !sdlBackendReady || device == VK_NULL_HANDLE ||
        renderPass == VK_NULL_HANDLE || swapchainImageCount < 2) return false;

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = VK_API_VERSION_1_0;
    initInfo.Instance = instance;
    initInfo.PhysicalDevice = physicalDevice;
    initInfo.Device = device;
    initInfo.QueueFamily = graphicsQueueFamilyIndex;
    initInfo.Queue = graphicsQueue;
    initInfo.DescriptorPoolSize = 256;
    initInfo.MinImageCount = 2;
    initInfo.ImageCount = swapchainImageCount;
    initInfo.MinAllocationSize = 1024 * 1024;
    initInfo.PipelineInfoMain.RenderPass = renderPass;
    initInfo.PipelineInfoMain.Subpass = 0;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    if (!ImGui_ImplVulkan_Init(&initInfo)) {
        std::cerr << "Dear ImGui Vulkan backend initialization failed.\n";
        return false;
    }

    vulkanBackendReady = true;
    return true;
}

void EditorUI::shutdownVulkanBackend() {
    if (vulkanBackendReady) {
        ImGui_ImplVulkan_Shutdown();
        vulkanBackendReady = false;
    }
}

void EditorUI::shutdown() {
    shutdownVulkanBackend();
    if (sdlBackendReady) {
        ImGui_ImplSDL2_Shutdown();
        sdlBackendReady = false;
    }
    if (contextCreated) {
        ImGui::DestroyContext();
        contextCreated = false;
    }
    window = nullptr;
    instance = VK_NULL_HANDLE;
    physicalDevice = VK_NULL_HANDLE;
    device = VK_NULL_HANDLE;
    graphicsQueue = VK_NULL_HANDLE;
    graphicsQueueFamilyIndex = UINT32_MAX;
    viewportFocused = false;
    viewportHovered = false;
    viewportRect.valid = false;
}

bool EditorUI::handleEvent(const SDL_Event& event) {
    if (!isAvailable()) return false;

    ImGui_ImplSDL2_ProcessEvent(&event);
    if (!visible) return false;

    const ImGuiIO& io = ImGui::GetIO();
    float mouseX = io.MousePos.x;
    float mouseY = io.MousePos.y;
    bool isMouseEvent = false;
    bool isKeyboardEvent = false;

    switch (event.type) {
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        mouseX = static_cast<float>(event.button.x);
        mouseY = static_cast<float>(event.button.y);
        isMouseEvent = true;
        break;
    case SDL_MOUSEMOTION:
        mouseX = static_cast<float>(event.motion.x);
        mouseY = static_cast<float>(event.motion.y);
        isMouseEvent = true;
        break;
    case SDL_MOUSEWHEEL: {
        int currentMouseX = 0;
        int currentMouseY = 0;
        SDL_GetMouseState(&currentMouseX, &currentMouseY);
        mouseX = static_cast<float>(currentMouseX);
        mouseY = static_cast<float>(currentMouseY);
        isMouseEvent = true;
        break;
    }
    case SDL_KEYDOWN:
    case SDL_KEYUP:
    case SDL_TEXTINPUT:
    case SDL_TEXTEDITING:
        isKeyboardEvent = true;
        break;
    default:
        break;
    }

    // Do not infer whether a click belongs to the scene from the last
    // frame's viewport rectangle. Docking/layout changes can make that cached
    // rectangle stale, causing the scene region to overlap other controls.
    // Dear ImGui has already received the event above; let its current capture
    // state decide whether the engine should also process it.
    (void)mouseX;
    (void)mouseY;
    return isMouseEvent ? io.WantCaptureMouse :
        (isKeyboardEvent ? io.WantCaptureKeyboard : false);
}

void EditorUI::beginFrame(float frameDeltaSeconds) {
    deltaSeconds = std::clamp(frameDeltaSeconds, 0.0f, 0.1f);
    viewportFocused = false;
    viewportHovered = false;
    viewportRect.valid = false;
    if (!isAvailable() || !visible) return;

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::GetIO().DeltaTime = deltaSeconds;
    ImGui::NewFrame();

    drawMainMenuBar();
    drawToolbar();
    drawDockspace();

    if (showScene) drawSceneViewport();
    if (showHierarchy) drawHierarchy();
    if (showInspector) drawInspector();
    if (showProject) drawProject();
    if (showConsole) drawConsole();
    if (showProfiler) drawProfiler();
    if (showWorldSettings) drawWorldSettings();
    if (showDiagnostics) drawDiagnostics();
    drawStatusBar();

    ImGui::Render();
}

void EditorUI::render(VkCommandBuffer commandBuffer) {
    if (!isAvailable() || !visible || commandBuffer == VK_NULL_HANDLE) return;
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);
}

void EditorUI::toggleVisibility() {
    visible = !visible;
    if (!visible) {
        viewportFocused = false;
        viewportHovered = false;
        if (window) SDL_SetRelativeMouseMode(SDL_FALSE);
    }
    setStatus(visible ? "EDITOR SHOWN" : "EDITOR HIDDEN - PRESS F10 TO RESTORE");
}

bool EditorUI::consumeImportRequest() {
    const bool requested = importRequested;
    importRequested = false;
    return requested;
}

bool EditorUI::consumeImportAllRequest() {
    const bool requested = importAllRequested;
    importAllRequested = false;
    return requested;
}

bool EditorUI::consumeLoadRequest() {
    const bool requested = loadRequested;
    loadRequested = false;
    return requested;
}

void EditorUI::setPerformanceStats(double frameMs, double gpuMs,
    bool gpuAvailable, double fps, size_t renderedDrawCalls,
    size_t renderedTriangles, size_t culled) {
    cpuFrameMs = std::max(0.0, frameMs);
    gpuFrameMs = std::max(0.0, gpuMs);
    hasGpuTiming = gpuAvailable;
    framesPerSecond = std::max(0.0, fps);
    drawCalls = renderedDrawCalls;
    triangles = renderedTriangles;
    culledObjects = culled;
}

void EditorUI::log(const std::string& message) {
    if (message.empty()) return;
    consoleLines.push_back(message);
    while (consoleLines.size() > 400) consoleLines.pop_front();
}

void EditorUI::setStatus(const std::string& message) {
    status = message;
    log(message);
}

void EditorUI::applyStyle() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(10.0f, 9.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.CellPadding = ImVec2(7.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 5.0f);
    style.ScrollbarSize = 13.0f;
    style.GrabMinSize = 10.0f;
    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.WindowRounding = 6.0f;
    style.ChildRounding = 5.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 5.0f;
    style.DockingSeparatorSize = 3.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = ImVec4(0.88f, 0.91f, 0.95f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.48f, 0.54f, 0.62f, 1.00f);
    colors[ImGuiCol_WindowBg] = ImVec4(0.075f, 0.087f, 0.108f, 1.00f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.065f, 0.075f, 0.094f, 1.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.09f, 0.105f, 0.13f, 0.98f);
    colors[ImGuiCol_Border] = ImVec4(0.16f, 0.19f, 0.24f, 0.72f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.145f, 0.18f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.17f, 0.22f, 0.28f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.19f, 0.27f, 0.34f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.075f, 0.09f, 0.115f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.105f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_MenuBarBg] = ImVec4(0.09f, 0.105f, 0.13f, 1.00f);
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.055f, 0.065f, 0.08f, 1.00f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.22f, 0.27f, 0.33f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.30f, 0.72f, 0.90f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.20f, 0.57f, 0.76f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.28f, 0.72f, 0.91f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.15f, 0.22f, 0.28f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.20f, 0.34f, 0.43f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.16f, 0.43f, 0.56f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.14f, 0.22f, 0.29f, 1.00f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.19f, 0.32f, 0.41f, 1.00f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.17f, 0.40f, 0.53f, 1.00f);
    colors[ImGuiCol_Separator] = ImVec4(0.19f, 0.23f, 0.29f, 1.00f);
    colors[ImGuiCol_SeparatorHovered] = ImVec4(0.27f, 0.55f, 0.68f, 1.00f);
    colors[ImGuiCol_SeparatorActive] = ImVec4(0.30f, 0.68f, 0.84f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.105f, 0.13f, 0.165f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.22f, 0.38f, 0.49f, 1.00f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.15f, 0.25f, 0.32f, 1.00f);
    colors[ImGuiCol_TabSelectedOverline] = ImVec4(0.28f, 0.69f, 0.87f, 1.00f);
    colors[ImGuiCol_DockingPreview] = ImVec4(0.23f, 0.61f, 0.78f, 0.65f);
    colors[ImGuiCol_DockingEmptyBg] = ImVec4(0.045f, 0.055f, 0.07f, 1.00f);
    colors[ImGuiCol_TableHeaderBg] = ImVec4(0.12f, 0.15f, 0.19f, 1.00f);
    colors[ImGuiCol_TableBorderStrong] = ImVec4(0.22f, 0.26f, 0.32f, 1.00f);
    colors[ImGuiCol_TableBorderLight] = ImVec4(0.15f, 0.18f, 0.23f, 1.00f);
    colors[ImGuiCol_PlotLines] = ImVec4(0.27f, 0.67f, 0.84f, 1.00f);
    colors[ImGuiCol_PlotHistogram] = ImVec4(0.26f, 0.64f, 0.78f, 1.00f);
}

void EditorUI::drawMainMenuBar() {
    if (!ImGui::BeginMainMenuBar()) return;

    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New Scene", "Ctrl+N")) {
            history.record(scene);
            scene.reset();
            setStatus("NEW SCENE CREATED");
        }
        if (ImGui::MenuItem("Open Scene", "F9")) requestLoadScene();
        if (ImGui::MenuItem("Save Scene", "F5")) saveScene();
        ImGui::Separator();
        if (ImGui::MenuItem("Import OBJ", "F6")) importRequested = true;
        if (ImGui::MenuItem("Import All OBJ", "F7")) importAllRequested = true;
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) {
            SDL_Event quitEvent{};
            quitEvent.type = SDL_QUIT;
            SDL_PushEvent(&quitEvent);
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z")) {
            setStatus(history.undo(scene) ? "UNDO COMPLETE" : "NOTHING TO UNDO");
        }
        if (ImGui::MenuItem("Redo", "Ctrl+Y")) {
            setStatus(history.redo(scene) ? "REDO COMPLETE" : "NOTHING TO REDO");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D")) duplicateSelected();
        if (ImGui::MenuItem("Delete", "Delete")) deleteSelected();
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Window")) {
        ImGui::MenuItem("Scene", nullptr, &showScene);
        ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy);
        ImGui::MenuItem("Inspector", nullptr, &showInspector);
        ImGui::MenuItem("Project", nullptr, &showProject);
        ImGui::MenuItem("Console", nullptr, &showConsole);
        ImGui::MenuItem("Profiler", nullptr, &showProfiler);
        ImGui::MenuItem("World Settings", nullptr, &showWorldSettings);
        ImGui::MenuItem("Diagnostics", nullptr, &showDiagnostics);
        ImGui::Separator();
        if (ImGui::MenuItem("Reset Editor Layout")) {
            resetLayoutRequested = true;
            setStatus("EDITOR LAYOUT RESET");
        }
        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Help")) {
        ImGui::MenuItem("Viewport Controls", nullptr, false, false);
        ImGui::TextDisabled("WASD move | Right mouse look | Wheel FOV");
        ImGui::TextDisabled("F10 hide editor | F11 pause | F12 single-step");
        ImGui::Separator();
        ImGui::TextDisabled("ORION ENGINE - VULKAN EDITOR");
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void EditorUI::drawToolbar() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    constexpr float toolbarHeight = 40.0f;
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, toolbarHeight));
    ImGui::SetNextWindowViewport(viewport->ID);

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoDocking;
    if (ImGui::Begin("##OrionToolbar", nullptr, flags)) {
        if (ImGui::Button("Save")) saveScene();
        ImGui::SameLine();
        if (ImGui::Button("Undo")) setStatus(history.undo(scene) ? "UNDO COMPLETE" : "NOTHING TO UNDO");
        ImGui::SameLine();
        if (ImGui::Button("Redo")) setStatus(history.redo(scene) ? "REDO COMPLETE" : "NOTHING TO REDO");
        ImGui::SameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine();
        if (ImGui::Button("+ Cube")) spawn(MeshType::Cube);
        ImGui::SameLine();
        if (ImGui::Button("+ Sphere")) spawn(MeshType::Sphere);
        ImGui::SameLine();
        if (ImGui::Button("+ Cylinder")) spawn(MeshType::Cylinder);
        ImGui::SameLine();
        if (ImGui::Button("Duplicate")) duplicateSelected();
        ImGui::SameLine();
        if (ImGui::Button("Delete")) deleteSelected();
        ImGui::SameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine();
        if (ImGui::Button(scene.isSimulationPaused() ? "Play" : "Pause")) {
            scene.toggleSimulationPaused();
            setStatus(scene.isSimulationPaused() ? "SIMULATION PAUSED" : "SIMULATION RUNNING");
        }
        ImGui::SameLine();
        if (ImGui::Button("Step")) {
            if (scene.isSimulationPaused()) {
                scene.requestSimulationStep();
                setStatus("SINGLE PHYSICS STEP QUEUED");
            } else {
                setStatus("PAUSE SIMULATION BEFORE STEPPING");
            }
        }
        ImGui::SameLine();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
        ImGui::SameLine();
        ImGui::TextDisabled("%zu OBJECTS", scene.getObjectCount());
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        ImGui::TextDisabled("%s", scene.isSimulationPaused() ? "PAUSED" : "SIMULATING");
    }
    ImGui::End();
}

void EditorUI::drawDockspace() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    constexpr float toolbarHeight = 40.0f;
    constexpr float statusHeight = 24.0f;
    const ImVec2 dockPosition(viewport->WorkPos.x, viewport->WorkPos.y + toolbarHeight);
    const ImVec2 dockSize(viewport->WorkSize.x,
        std::max(100.0f, viewport->WorkSize.y - toolbarHeight - statusHeight));
    ImGui::SetNextWindowPos(dockPosition);
    ImGui::SetNextWindowSize(dockSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    const ImGuiWindowFlags hostFlags = ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##OrionDockspaceHost", nullptr, hostFlags);

    const ImGuiID dockspaceId = ImGui::GetID("OrionDockspace");
    if (resetLayoutRequested) {
        ImGui::DockBuilderRemoveNode(dockspaceId);
        buildDefaultDockLayout(dockspaceId, dockSize);
        resetLayoutRequested = false;
    } else if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
        buildDefaultDockLayout(dockspaceId, dockSize);
    }
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f),
        ImGuiDockNodeFlags_PassthruCentralNode);

    ImGui::End();
    ImGui::PopStyleVar(3);
}

void EditorUI::buildDefaultDockLayout(ImGuiID dockspaceId, const ImVec2& size) {
    ImGui::DockBuilderAddNode(dockspaceId,
        ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodePos(dockspaceId, ImGui::GetWindowPos());
    ImGui::DockBuilderSetNodeSize(dockspaceId, size);

    ImGuiID dockLeft = 0;
    ImGuiID dockRight = 0;
    ImGuiID dockBottom = 0;
    ImGuiID dockCenter = 0;
    ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.21f,
        &dockLeft, &dockCenter);
    ImGui::DockBuilderSplitNode(dockCenter, ImGuiDir_Right, 0.24f,
        &dockRight, &dockCenter);
    ImGui::DockBuilderSplitNode(dockCenter, ImGuiDir_Down, 0.25f,
        &dockBottom, &dockCenter);

    ImGui::DockBuilderDockWindow("Scene", dockCenter);
    ImGui::DockBuilderDockWindow("Hierarchy", dockLeft);
    ImGui::DockBuilderDockWindow("Project", dockLeft);
    ImGui::DockBuilderDockWindow("Inspector", dockRight);
    ImGui::DockBuilderDockWindow("World Settings", dockRight);
    ImGui::DockBuilderDockWindow("Console", dockBottom);
    ImGui::DockBuilderDockWindow("Profiler", dockBottom);
    ImGui::DockBuilderDockWindow("Diagnostics", dockBottom);
    ImGui::DockBuilderFinish(dockspaceId);
}

void EditorUI::drawSceneViewport() {
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground;
    if (ImGui::Begin("Scene", &showScene, flags)) {
        ImGui::TextDisabled("PERSPECTIVE");
        ImGui::SameLine();
        ImGui::TextDisabled("|  RIGHT-CLICK + DRAG TO LOOK  |  WASD TO MOVE  |  WHEEL TO ZOOM");
        ImGui::Separator();

        const ImVec2 contentPosition = ImGui::GetCursorScreenPos();
        const ImVec2 contentSize = ImGui::GetContentRegionAvail();
        const ImGuiViewport* mainViewport = ImGui::GetMainViewport();
        const ImVec2 framebufferScale = ImGui::GetIO().DisplayFramebufferScale;
        viewportRect.x = contentPosition.x - mainViewport->Pos.x;
        viewportRect.y = contentPosition.y - mainViewport->Pos.y;
        viewportRect.width = contentSize.x;
        viewportRect.height = contentSize.y;
        viewportRect.framebufferScaleX = std::max(framebufferScale.x, 0.01f);
        viewportRect.framebufferScaleY = std::max(framebufferScale.y, 0.01f);
        viewportRect.valid = contentSize.x > 1.0f && contentSize.y > 1.0f;
        viewportHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);
        viewportFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

        if (contentSize.y > 55.0f) {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + contentSize.y - 28.0f);
            ImGui::TextDisabled("F10 toggles the editor. ESC releases camera capture.");
        }
    } else {
        viewportRect.valid = false;
        viewportFocused = false;
        viewportHovered = false;
    }
    ImGui::End();
}

void EditorUI::drawHierarchy() {
    if (ImGui::Begin("Hierarchy", &showHierarchy)) {
        ImGui::TextDisabled("SCENE OBJECTS");
        ImGui::SameLine();
        ImGui::TextDisabled("(%zu)", scene.getObjectCount());
        ImGui::Separator();

        if (ImGui::Button("Add Cube")) spawn(MeshType::Cube);
        ImGui::SameLine();
        if (ImGui::Button("Add Sphere")) spawn(MeshType::Sphere);
        ImGui::SameLine();
        if (ImGui::Button("Add Cylinder")) spawn(MeshType::Cylinder);

        const auto& objects = scene.getObjects();
        std::vector<std::vector<size_t>> children(objects.size());
        for (size_t i = 1; i < objects.size(); ++i) {
            const int parent = objects[i].parentIndex;
            if (parent >= 0 && static_cast<size_t>(parent) < objects.size())
                children[static_cast<size_t>(parent)].push_back(i);
        }

        ImGui::Separator();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputTextWithHint("##HierarchySearch", "Search objects by name or type...", hierarchySearch.data(), hierarchySearch.size());
        if (hierarchySearch[0] != '\0') {
            std::string query(hierarchySearch.data());
            std::transform(query.begin(), query.end(), query.begin(),
                [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            size_t matches = 0;
            for (size_t i = 0; i < objects.size(); ++i) {
                const SceneObject& object = objects[i];
                std::string searchable = object.name + " " +
                    (object.mesh == MeshType::Floor ? "world floor" :
                    object.mesh == MeshType::Cube ? "cube" :
                    object.mesh == MeshType::Sphere ? "sphere" :
                    object.mesh == MeshType::Cylinder ? "cylinder" : "imported mesh");
                std::transform(searchable.begin(), searchable.end(), searchable.begin(),
                    [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                if (searchable.find(query) == std::string::npos) continue;
                ++matches;
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(object.name.c_str(), i == scene.getSelectedIndex()))
                    scene.selectIndex(i);
                ImGui::PopID();
            }
            if (matches == 0) ImGui::TextDisabled("No matching objects.");
            ImGui::TextDisabled("%zu matches", matches);
        } else {
            for (size_t i = 0; i < objects.size(); ++i) {
                if (objects[i].parentIndex < 0) drawHierarchyNode(i, children);
            }
        }
    }
    ImGui::End();
}

void EditorUI::drawHierarchyNode(size_t index,
    const std::vector<std::vector<size_t>>& children) {
    const auto& objects = scene.getObjects();
    if (index >= objects.size()) return;
    const SceneObject& object = objects[index];
    const bool hasChildren = index < children.size() && !children[index].empty();
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth |
        ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
        ImGuiTreeNodeFlags_FramePadding;
    if (index == scene.getSelectedIndex()) flags |= ImGuiTreeNodeFlags_Selected;
    if (!hasChildren) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (object.mesh == MeshType::Floor) flags |= ImGuiTreeNodeFlags_DefaultOpen;

    const char* typeLabel = object.mesh == MeshType::Floor ? "[WORLD]" :
        (object.mesh == MeshType::Cube ? "[CUBE]" :
        (object.mesh == MeshType::Sphere ? "[SPHERE]" :
        (object.mesh == MeshType::Cylinder ? "[CYL]" : "[MESH]")));

    ImGui::PushID(static_cast<int>(index));
    const bool open = ImGui::TreeNodeEx("##ObjectNode", flags, "%s  %s%s",
        typeLabel, object.name.c_str(),
        scene.isVisibleInHierarchy(index) ? "" : "  (hidden)");
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
        scene.selectIndex(index);

    if (ImGui::BeginPopupContextItem("ObjectActions")) {
        scene.selectIndex(index);
        if (ImGui::MenuItem("Select")) scene.selectIndex(index);
        if (ImGui::MenuItem("Duplicate", nullptr, false, index != 0))
            duplicateSelected();
        if (ImGui::MenuItem("Delete", nullptr, false, index != 0))
            deleteSelected();
        ImGui::EndPopup();
    }

    if (open && hasChildren) {
        for (size_t child : children[index]) drawHierarchyNode(child, children);
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void EditorUI::drawInspector() {
    if (!ImGui::Begin("Inspector", &showInspector)) {
        ImGui::End();
        return;
    }

    const SceneObject* selected = scene.getSelectedObject();
    const size_t selectedIndex = scene.getSelectedIndex();
    if (!selected) {
        ImGui::TextDisabled("Nothing selected.");
        ImGui::End();
        return;
    }

    if (nameBufferSelection != selectedIndex ||
        (nameBufferOriginal != selected->name && !ImGui::IsAnyItemActive())) {
        nameBuffer.fill('\0');
        std::strncpy(nameBuffer.data(), selected->name.c_str(), nameBuffer.size() - 1);
        nameBufferOriginal = selected->name;
        nameBufferSelection = selectedIndex;
    }

    ImGui::TextDisabled("OBJECT  #%zu", selectedIndex);
    ImGui::SameLine();
    ImGui::TextDisabled("|  %s", SceneDiagnostics::meshName(selected->mesh));
    ImGui::Separator();

    const bool protectedObject = selectedIndex == 0;
    if (protectedObject) ImGui::BeginDisabled();
    if (ImGui::InputText("Name", nameBuffer.data(), nameBuffer.size(),
            ImGuiInputTextFlags_EnterReturnsTrue)) {
        history.record(scene);
        setStatus(scene.renameSelected(nameBuffer.data())
            ? "OBJECT RENAMED" : "NAME NOT CHANGED");
        nameBufferSelection = static_cast<size_t>(-1);
        nameBufferOriginal.clear();
    }
    if (protectedObject) ImGui::EndDisabled();

    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        Transform edited = selected->transform;

        ImGui::BeginDisabled(protectedObject);
        const bool positionChanged = ImGui::DragFloat3(
            "Position", &edited.position.x, 0.025f, -10000.0f, 10000.0f);
        recordBeforeControlChange();
        if (positionChanged) scene.setSelectedTransform(edited);

        Vec3 rotationDegrees{
            edited.rotation.x * 57.2957795131f,
            edited.rotation.y * 57.2957795131f,
            edited.rotation.z * 57.2957795131f
        };
        const bool rotationChanged = ImGui::DragFloat3(
            "Rotation", &rotationDegrees.x, 0.5f, -36000.0f, 36000.0f, "%.1f deg");
        recordBeforeControlChange();
        if (rotationChanged) {
            edited.rotation = {
                rotationDegrees.x * 0.0174532925199f,
                rotationDegrees.y * 0.0174532925199f,
                rotationDegrees.z * 0.0174532925199f
            };
            scene.setSelectedTransform(edited);
        }

        const bool scaleChanged = ImGui::DragFloat3(
            "Scale", &edited.scale.x, 0.025f, 0.01f, 1000.0f, "%.3f");
        recordBeforeControlChange();
        if (scaleChanged) {
            edited.scale.x = std::max(edited.scale.x, 0.01f);
            edited.scale.y = std::max(edited.scale.y, 0.01f);
            edited.scale.z = std::max(edited.scale.z, 0.01f);
            scene.setSelectedTransform(edited);
        }
        ImGui::EndDisabled();

        if (ImGui::Button("Reset Transform") && !protectedObject) {
            history.record(scene);
            scene.resetSelectedTransform();
            setStatus("TRANSFORM RESET");
        }
        ImGui::SameLine();
        if (ImGui::Button("Snap")) {
            history.record(scene);
            setStatus(scene.snapSelectedTransform() ? "TRANSFORM SNAPPED" : "SNAP FAILED");
        }
        if (!protectedObject) {
            if (ImGui::Button("Move to Origin")) {
                history.record(scene);
                scene.alignSelectedToOriginX();
                scene.alignSelectedToOriginY();
                scene.alignSelectedToOriginZ();
                setStatus("OBJECT ALIGNED TO WORLD ORIGIN");
            }
            ImGui::SameLine();
            if (ImGui::Button("Ground")) {
                history.record(scene);
                setStatus(scene.groundSelected() ? "OBJECT GROUNDED" : "GROUNDING FAILED");
            }
        }

        const Vec3 worldPosition = scene.worldPosition(selectedIndex);
        ImGui::TextDisabled("World position: %.2f, %.2f, %.2f",
            worldPosition.x, worldPosition.y, worldPosition.z);
    }

    if (ImGui::CollapsingHeader("Rendering", ImGuiTreeNodeFlags_DefaultOpen)) {
        bool visibleValue = selected->visible;
        if (!protectedObject && ImGui::Checkbox("Visible", &visibleValue)) {
            history.record(scene);
            scene.toggleSelectedVisibility();
        }
        bool animated = SceneDiagnostics::isAnimated(*selected);
        if (!protectedObject && ImGui::Checkbox("Rotation animation", &animated)) {
            history.record(scene);
            scene.toggleSelectedAnimation();
        }

        static const char* paletteNames[] = {
            "White", "Scarlet", "Emerald", "Azure",
            "Gold", "Violet", "Cyan", "Charcoal"
        };
        int colorIndex = static_cast<int>(selected->materialColor);
        if (!protectedObject && ImGui::Combo("Base colour", &colorIndex,
                paletteNames, IM_ARRAYSIZE(paletteNames))) {
            history.record(scene);
            scene.setSelectedMaterialColor(static_cast<uint32_t>(colorIndex));
        }

        float roughness = selected->roughness;
        const bool roughnessChanged = !protectedObject &&
            ImGui::SliderFloat("Roughness", &roughness, 0.05f, 1.0f);
        recordBeforeControlChange();
        if (roughnessChanged)
            scene.adjustSelectedRoughness(roughness - selected->roughness);

        float metallic = selected->metallic;
        const bool metallicChanged = !protectedObject &&
            ImGui::SliderFloat("Metallic", &metallic, 0.0f, 1.0f);
        recordBeforeControlChange();
        if (metallicChanged)
            scene.adjustSelectedMetallic(metallic - selected->metallic);
        if (!protectedObject && ImGui::Button("Reset Material")) {
            history.record(scene);
            scene.resetSelectedMaterial();
            setStatus("MATERIAL RESET");
        }
    }

    if (ImGui::CollapsingHeader("Physics", ImGuiTreeNodeFlags_DefaultOpen)) {
        bool physicsEnabled = selected->physicsEnabled;
        if (!protectedObject && ImGui::Checkbox("Dynamic body", &physicsEnabled))
            toggleSelectedPhysics(physicsEnabled);

        if (!protectedObject) {
            if (ImGui::Button("Drop")) {
                history.record(scene);
                setStatus(scene.dropSelectedObject()
                    ? "OBJECT DROPPED" : "DROP REQUIRES A ROOT OBJECT WITHOUT CHILDREN");
            }
            ImGui::SameLine();
            if (ImGui::Button("Toss")) {
                history.record(scene);
                setStatus(scene.launchSelectedObject()
                    ? "OBJECT TOSSED" : "TOSS REQUIRES A ROOT OBJECT WITHOUT CHILDREN");
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset Physics")) {
                history.record(scene);
                scene.resetSelectedPhysics();
                setStatus("PHYSICS RESET");
            }
        }

        float mass = selected->mass;
        const bool massChanged = !protectedObject &&
            ImGui::DragFloat("Mass", &mass, 0.05f, 0.05f, 1000.0f, "%.2f");
        recordBeforeControlChange();
        if (massChanged) scene.adjustSelectedMass(mass - selected->mass);

        float restitution = selected->restitution;
        const bool restitutionChanged = !protectedObject &&
            ImGui::SliderFloat("Restitution", &restitution, 0.0f, 1.0f);
        recordBeforeControlChange();
        if (restitutionChanged)
            scene.adjustSelectedRestitution(restitution - selected->restitution);

        float friction = selected->friction;
        const bool frictionChanged = !protectedObject &&
            ImGui::SliderFloat("Friction", &friction, 0.0f, 1.0f);
        recordBeforeControlChange();
        if (frictionChanged)
            scene.adjustSelectedFriction(friction - selected->friction);

        float gravityScale = selected->gravityScale;
        const bool gravityChanged = !protectedObject &&
            ImGui::SliderFloat("Gravity scale", &gravityScale, 0.0f, 4.0f);
        recordBeforeControlChange();
        if (gravityChanged)
            scene.adjustSelectedGravityScale(gravityScale - selected->gravityScale);
    }

    if (ImGui::CollapsingHeader("Collision Filtering")) {
        int layer = scene.getSelectedCollisionLayerNumber() - 1;
        const char* layerNames[] = {
            "Layer 1", "Layer 2", "Layer 3", "Layer 4",
            "Layer 5", "Layer 6", "Layer 7", "Layer 8"
        };
        if (!protectedObject && ImGui::Combo("Collision layer", &layer,
                layerNames, IM_ARRAYSIZE(layerNames))) {
            history.record(scene);
            scene.setSelectedCollisionLayerNumber(layer + 1);
        }
        ImGui::TextDisabled("Collides only when both objects include each other's layer.");
        ImGui::Text("Collision mask");
        ImGui::Columns(2, "CollisionMaskColumns", false);
        for (int bit = 1; bit <= 8; ++bit) {
            bool enabled = scene.selectedCollisionMaskIncludes(bit);
            ImGui::PushID(bit);
            if (!protectedObject && ImGui::Checkbox(layerNames[bit - 1], &enabled)) {
                history.record(scene);
                scene.setSelectedCollisionMaskLayer(bit, enabled);
            }
            ImGui::PopID();
            if (bit == 4) ImGui::NextColumn();
        }
        ImGui::Columns(1);
    }

    if (ImGui::CollapsingHeader("Hierarchy")) {
        if (selected->parentIndex >= 0) {
            const auto& objects = scene.getObjects();
            ImGui::Text("Parent: %s",
                objects[static_cast<size_t>(selected->parentIndex)].name.c_str());
            if (ImGui::Button("Select Parent")) scene.selectParentOfSelected();
            ImGui::SameLine();
            if (ImGui::Button("Unparent")) {
                history.record(scene);
                setStatus(scene.unparentSelected() ? "OBJECT UNPARENTED" : "UNPARENT FAILED");
            }
        } else {
            ImGui::TextDisabled("Root object");
        }
        if (ImGui::Button("Parent Previous Selection")) {
            history.record(scene);
            setStatus(scene.parentPreviousSelectionToSelected()
                ? "PREVIOUS SELECTION PARENTED" : "SELECT A CHILD, THEN ITS PARENT");
        }
        ImGui::SameLine();
        if (ImGui::Button("Select Child")) scene.selectFirstChildOfSelected();
    }

    if (selected->mesh == MeshType::Imported) {
        ImGui::Separator();
        ImGui::TextWrapped("Asset: %s", selected->assetPath.c_str());
    }

    ImGui::End();
}

void EditorUI::drawProject() {
    if (ImGui::Begin("Project", &showProject)) {
        if (ImGui::Button("Import Next OBJ")) importRequested = true;
        ImGui::SameLine();
        if (ImGui::Button("Import All")) importAllRequested = true;
        ImGui::SameLine();
        if (ImGui::Button("Refresh")) refreshProjectAssets();

        const Uint64 now = SDL_GetTicks64();
        if (projectBrowserLastRefresh == 0 ||
            now - projectBrowserLastRefresh >= 2000) {
            refreshProjectAssets();
        }

        ImGui::Separator();
        ImGui::TextDisabled("ASSETS/");
        if (!projectBrowserError.empty()) {
            ImGui::TextDisabled("Could not enumerate assets/: %s",
                projectBrowserError.c_str());
        } else if (projectAssets.empty()) {
            ImGui::TextDisabled("No files found in assets/.");
        } else {
            if (ImGui::BeginTable("AssetBrowser", 3,
                    ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV |
                    ImGuiTableFlags_SizingStretchProp |
                    ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 60.0f);
                ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 76.0f);
                ImGui::TableHeadersRow();
                for (const ProjectAsset& asset : projectAssets) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(asset.name.c_str());
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextDisabled("%s", asset.type.c_str());
                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextDisabled("%s", asset.size.c_str());
                }
                ImGui::EndTable();
            }
        }

        size_t importedCount = 0;
        for (const SceneObject& object : scene.getObjects())
            if (object.mesh == MeshType::Imported) ++importedCount;
        ImGui::Separator();
        ImGui::Text("Imported scene objects: %zu", importedCount);
        ImGui::TextDisabled("OBJ assets are uploaded when imported into the scene.");
    }
    ImGui::End();
}

void EditorUI::refreshProjectAssets() {
    namespace fs = std::filesystem;
    projectAssets.clear();
    projectBrowserError.clear();

    std::error_code directoryError;
    fs::directory_iterator iterator("assets", directoryError);
    const fs::directory_iterator end;
    while (!directoryError && iterator != end) {
        std::error_code entryError;
        if (iterator->is_regular_file(entryError) && !entryError) {
            ProjectAsset asset;
            asset.name = iterator->path().filename().string();
            asset.type = iterator->path().extension().string();
            if (asset.type.empty()) asset.type = "FILE";

            std::error_code sizeError;
            const auto bytes = iterator->file_size(sizeError);
            if (sizeError) {
                asset.size = "--";
            } else if (bytes >= 1024u * 1024u) {
                std::ostringstream size;
                size << std::fixed << std::setprecision(1)
                    << static_cast<double>(bytes) / (1024.0 * 1024.0) << " MB";
                asset.size = size.str();
            } else {
                std::ostringstream size;
                size << std::fixed << std::setprecision(1)
                    << static_cast<double>(bytes) / 1024.0 << " KB";
                asset.size = size.str();
            }
            projectAssets.push_back(std::move(asset));
        }
        iterator.increment(directoryError);
    }

    if (directoryError) projectBrowserError = directoryError.message();
    std::sort(projectAssets.begin(), projectAssets.end(),
        [](const ProjectAsset& a, const ProjectAsset& b) {
            return a.name < b.name;
        });
    projectBrowserLastRefresh = SDL_GetTicks64();
}

void EditorUI::drawConsole() {
    if (ImGui::Begin("Console", &showConsole)) {
        if (ImGui::Button("Clear")) consoleLines.clear();
        ImGui::SameLine();
        ImGui::Checkbox("Auto-scroll", &autoScrollConsole);
        ImGui::SameLine();
        if (ImGui::Button("Copy")) {
            std::ostringstream output;
            for (const std::string& line : consoleLines) output << line << '\n';
            ImGui::SetClipboardText(output.str().c_str());
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputTextWithHint("##ConsoleFilter", "Filter console...", consoleFilter.data(), consoleFilter.size());
        ImGui::Separator();
        ImGui::BeginChild("##ConsoleOutput", ImVec2(0.0f, 0.0f),
            ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
        size_t visibleLines = 0;
        for (const std::string& line : consoleLines) {
            if (consoleFilter[0] != '\0' &&
                line.find(consoleFilter.data()) == std::string::npos) continue;
            ++visibleLines;
            const bool isError = line.find("ERROR") != std::string::npos ||
                line.find("FAILED") != std::string::npos;
            const bool isWarning = line.find("WARNING") != std::string::npos;
            const ImVec4 color = isError ? ImVec4(1.0f, 0.38f, 0.34f, 1.0f) :
                (isWarning ? ImVec4(1.0f, 0.76f, 0.30f, 1.0f) :
                ImVec4(0.65f, 0.76f, 0.84f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::TextUnformatted(line.c_str());
            ImGui::PopStyleColor();
        }
        if (consoleLines.empty()) ImGui::TextDisabled("Console is empty.");
        else if (visibleLines == 0) ImGui::TextDisabled("No console entries match the filter.");
        if (autoScrollConsole && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
            ImGui::SetScrollHereY(1.0f);
        ImGui::EndChild();
    }
    ImGui::End();
}

void EditorUI::drawProfiler() {
    if (ImGui::Begin("Profiler", &showProfiler)) {
        ImGui::Text("Frame rate");
        ImGui::SameLine(150.0f);
        ImGui::Text("%.1f FPS", framesPerSecond);
        ImGui::Text("CPU frame time");
        ImGui::SameLine(150.0f);
        ImGui::Text("%.2f ms", cpuFrameMs);
        ImGui::Text("GPU frame time");
        ImGui::SameLine(150.0f);
        if (hasGpuTiming) ImGui::Text("%.2f ms", gpuFrameMs);
        else ImGui::TextDisabled("Unavailable");
        ImGui::Separator();
        ImGui::Text("Draw calls: %zu", drawCalls);
        ImGui::Text("Triangles: %zu", triangles);
        ImGui::Text("Frustum culled: %zu", culledObjects);
        ImGui::Separator();
        ImGui::Text("Physics broadphase: %zu", scene.getPhysicsBroadphaseCandidates());
        ImGui::Text("Physics narrow phase: %zu", scene.getPhysicsNarrowPhaseTests());
        ImGui::Text("Resolved contacts: %zu", scene.getPhysicsResolvedCollisions());
        ImGui::Text("Physics substeps: %zu", scene.getPhysicsSubstepsThisUpdate());
    }
    ImGui::End();
}

void EditorUI::drawWorldSettings() {
    if (ImGui::Begin("World Settings", &showWorldSettings)) {
        ImGui::TextDisabled("SIMULATION");
        bool simulationRunning = !scene.isSimulationPaused();
        if (ImGui::Checkbox("Physics simulation", &simulationRunning)) {
            scene.setSimulationPaused(!simulationRunning);
            setStatus(simulationRunning ? "SIMULATION RESUMED" : "SIMULATION PAUSED");
        }
        ImGui::SameLine();
        if (ImGui::Button("Single Step")) {
            if (scene.isSimulationPaused()) {
                scene.requestSimulationStep();
                setStatus("SINGLE STEP QUEUED");
            } else {
                setStatus("PAUSE SIMULATION BEFORE STEPPING");
            }
        }

        bool animationRunning = scene.isAnimationEnabled();
        if (ImGui::Checkbox("Scene animation", &animationRunning)) {
            history.record(scene);
            scene.setAnimationEnabled(animationRunning);
            setStatus(animationRunning ? "SCENE ANIMATION ENABLED" : "SCENE ANIMATION PAUSED");
        }

        ImGui::Separator();
        ImGui::TextDisabled("CAMERA");
        ImGui::Text("Position: %.2f, %.2f, %.2f",
            camera.position.x, camera.position.y, camera.position.z);
        ImGui::Text("Yaw: %.1f deg", camera.yaw * 57.2957795131f);
        ImGui::Text("Pitch: %.1f deg", camera.pitch * 57.2957795131f);
        if (ImGui::Button("Focus Selected")) focusSelected();
        ImGui::SameLine();
        if (ImGui::Button("Frame Scene")) frameScene();
        if (ImGui::Button("Reset Camera")) {
            camera = Camera{};
            setStatus("CAMERA RESET");
        }

        ImGui::Separator();
        ImGui::TextDisabled("SCENE");
        ImGui::Text("Objects: %zu / 10000", scene.getObjectCount());
        ImGui::Text("Undo states: %zu", history.undoCount());
        ImGui::Text("Redo states: %zu", history.redoCount());
    }
    ImGui::End();
}

void EditorUI::drawDiagnostics() {
    if (ImGui::Begin("Diagnostics", &showDiagnostics)) {
        const Uint64 now = SDL_GetTicks64();
        if (ImGui::Button("Refresh Checks") ||
            diagnosticsLastRefresh == 0 ||
            now - diagnosticsLastRefresh >= 1000) {
            cachedDiagnostics = SceneDiagnostics::validateScene(scene);
            cachedQualitySummary = SceneDiagnostics::qualitySummary(scene);
            diagnosticsLastRefresh = now;
        }

        if (cachedDiagnostics.empty()) {
            ImGui::TextColored(ImVec4(0.30f, 0.82f, 0.55f, 1.0f),
                "SCENE VALIDATION PASSED");
        } else {
            ImGui::TextColored(ImVec4(0.95f, 0.47f, 0.30f, 1.0f),
                "%zu VALIDATION ISSUE(S)", cachedDiagnostics.size());
            for (const std::string& issue : cachedDiagnostics)
                ImGui::BulletText("%s", issue.c_str());
        }

        ImGui::Separator();
        ImGui::TextUnformatted(cachedQualitySummary.c_str());

        if (ImGui::Button("Copy Full Scene Report")) {
            const std::string report = SceneDiagnostics::buildReport(scene);
            ImGui::SetClipboardText(report.c_str());
            setStatus("SCENE REPORT COPIED TO CLIPBOARD");
        }
        ImGui::SameLine();
        if (ImGui::Button("Save Report")) {
            setStatus(SceneDiagnostics::writeReport(scene, "orion_scene_report.txt")
                ? "SCENE REPORT SAVED" : "FAILED TO SAVE SCENE REPORT");
        }
        if (ImGui::Button("Export Object CSV")) {
            setStatus(SceneDiagnostics::writeObjectCsv(scene, "orion_scene_objects.csv")
                ? "SCENE CSV EXPORTED" : "FAILED TO EXPORT SCENE CSV");
        }
    }
    ImGui::End();
}

void EditorUI::drawStatusBar() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    constexpr float statusHeight = 24.0f;
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x,
        viewport->WorkPos.y + viewport->WorkSize.y - statusHeight));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, statusHeight));
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::SetNextWindowBgAlpha(0.96f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##OrionStatusBar", nullptr, flags)) {
        ImGui::TextUnformatted(status.c_str());
        ImGui::SameLine();
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(),
            ImGui::GetWindowWidth() - 220.0f));
        ImGui::TextDisabled("%zu OBJECTS  |  %.0f FPS",
            scene.getObjectCount(), framesPerSecond);
    }
    ImGui::End();
}

void EditorUI::spawn(MeshType mesh) {
    const Vec3 forward = camera.forward();
    const Vec3 position{
        camera.position.x + forward.x * 3.0f,
        camera.position.y + forward.y * 3.0f,
        camera.position.z + forward.z * 3.0f
    };
    history.record(scene);
    setStatus(scene.addObject(mesh, position)
        ? "CREATED " + std::string(SceneDiagnostics::meshName(mesh))
        : "SCENE OBJECT LIMIT REACHED");
}

void EditorUI::duplicateSelected() {
    history.record(scene);
    setStatus(scene.duplicateSelected()
        ? "OBJECT DUPLICATED" : "CANNOT DUPLICATE SELECTED OBJECT");
}

void EditorUI::deleteSelected() {
    history.record(scene);
    setStatus(scene.removeSelected()
        ? "OBJECT DELETED" : "FLOOR CANNOT BE DELETED");
}

void EditorUI::saveScene() {
    setStatus(scene.save("orion_scene.txt")
        ? "SCENE SAVED TO orion_scene.txt" : "SCENE SAVE FAILED");
}

void EditorUI::requestLoadScene() {
    loadRequested = true;
    setStatus("SCENE LOAD REQUESTED");
}

void EditorUI::focusSelected() {
    const size_t selectedIndex = scene.getSelectedIndex();
    if (selectedIndex == 0 || !scene.getSelectedObject()) {
        setStatus("SELECT AN OBJECT FIRST");
        return;
    }
    camera.focusOn(scene.worldPosition(selectedIndex));
    setStatus("CAMERA FOCUSED ON SELECTED OBJECT");
}

void EditorUI::frameScene() {
    SceneDiagnostics::Bounds bounds;
    for (size_t index = 1; index < scene.getObjects().size(); ++index) {
        const SceneDiagnostics::Bounds objectBounds =
            SceneDiagnostics::boundsOf(scene, index);
        if (!objectBounds.valid) continue;
        if (!bounds.valid) {
            bounds = objectBounds;
            continue;
        }
        bounds.minimum.x = std::min(bounds.minimum.x, objectBounds.minimum.x);
        bounds.minimum.y = std::min(bounds.minimum.y, objectBounds.minimum.y);
        bounds.minimum.z = std::min(bounds.minimum.z, objectBounds.minimum.z);
        bounds.maximum.x = std::max(bounds.maximum.x, objectBounds.maximum.x);
        bounds.maximum.y = std::max(bounds.maximum.y, objectBounds.maximum.y);
        bounds.maximum.z = std::max(bounds.maximum.z, objectBounds.maximum.z);
    }
    if (!bounds.valid) {
        setStatus("NO OBJECTS TO FRAME");
        return;
    }
    const Vec3 center = bounds.center();
    const Vec3 dimensions = bounds.size();
    const float diagonal = std::sqrt(
        dimensions.x * dimensions.x +
        dimensions.y * dimensions.y +
        dimensions.z * dimensions.z);
    const float distance = std::max(5.0f, diagonal * 1.35f + 2.0f);
    camera.focusOn(center, distance);
    setStatus("CAMERA FRAMED TO SCENE");
}

void EditorUI::recordBeforeControlChange() {
    if (ImGui::IsItemActivated()) history.record(scene);
}

void EditorUI::toggleSelectedPhysics(bool enabled) {
    const SceneObject* selected = scene.getSelectedObject();
    if (!selected || scene.getSelectedIndex() == 0) {
        setStatus("SELECT A NON-FLOOR OBJECT FIRST");
        return;
    }
    if (selected->physicsEnabled == enabled) return;
    if (enabled && (selected->parentIndex >= 0 ||
        scene.hasChildren(scene.getSelectedIndex()))) {
        setStatus("UNPARENT OBJECT AND REMOVE CHILDREN BEFORE DYNAMIC PHYSICS");
        return;
    }
    history.record(scene);
    const bool nowEnabled = scene.toggleSelectedPhysics();
    setStatus(nowEnabled == enabled
        ? (enabled ? "DYNAMIC PHYSICS ENABLED" : "DYNAMIC PHYSICS DISABLED")
        : "PHYSICS CHANGE REJECTED");
}
