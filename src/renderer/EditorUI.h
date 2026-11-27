#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <iomanip>
#include <sstream>
#include <vector>

#include <SDL.h>

#include "renderer/Camera.h"
#include "renderer/Scene.h"
#include "renderer/SceneTools.h"

// A small, dependency-free editor window. Keeping the UI in its own SDL
// window lets the Vulkan viewport remain fully Vulkan-rendered.
class EditorUI {
public:
    EditorUI(Scene& scene, SceneHistory& history, Camera& camera)
        : scene(scene), history(history), camera(camera) {
        window = SDL_CreateWindow("Orion Editor",
            SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
            440, 1080, SDL_WINDOW_RESIZABLE);
        if (window) {
            renderer = SDL_CreateRenderer(window, -1,
                SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
            if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        }
        if (window && renderer) {
            SDL_SetWindowMinimumSize(window, 380, 980);
            windowId = SDL_GetWindowID(window);
            available = true;
            setStatus("READY - SELECT AN OBJECT");
        } else {
            if (renderer) SDL_DestroyRenderer(renderer);
            if (window) SDL_DestroyWindow(window);
            renderer = nullptr;
            window = nullptr;
        }
    }

    ~EditorUI() { shutdown(); }

    void shutdown() {
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        renderer = nullptr;
        window = nullptr;
        windowId = 0;
        available = false;
    }

    EditorUI(const EditorUI&) = delete;
    EditorUI& operator=(const EditorUI&) = delete;

    bool isAvailable() const { return available; }

    bool consumeImportRequest() {
        const bool requested = importRequested;
        importRequested = false;
        return requested;
    }
    bool consumeImportAllRequest() {
        const bool requested = importAllRequested;
        importAllRequested = false;
        return requested;
    }
    bool consumeLoadRequest() {
        const bool requested = loadRequested;
        loadRequested = false;
        return requested;
    }

    void toggleVisibility() {
        if (!available) return;
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) {
            SDL_ShowWindow(window);
        } else {
            if (renaming) {
                renaming = false;
                SDL_StopTextInput();
                setStatus("RENAME CANCELLED");
            }
            SDL_HideWindow(window);
        }
    }

    // Returns true when the event belongs to the editor window and should not
    // be interpreted as input for the Vulkan viewport.
    bool handleEvent(const SDL_Event& event) {
        if (!available) return false;
        Uint32 eventWindow = 0;
        if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP)
            eventWindow = event.button.windowID;
        else if (event.type == SDL_MOUSEMOTION)
            eventWindow = event.motion.windowID;
        else if (event.type == SDL_MOUSEWHEEL)
            eventWindow = event.wheel.windowID;
        else if (event.type == SDL_WINDOWEVENT)
            eventWindow = event.window.windowID;
        else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)
            eventWindow = event.key.windowID;
        else if (event.type == SDL_TEXTINPUT)
            eventWindow = event.text.windowID;
        if (eventWindow != windowId) return false;

        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE) {
            if (renaming) {
                renaming = false;
                SDL_StopTextInput();
                setStatus("RENAME CANCELLED");
            }
            SDL_HideWindow(window);
            return true;
        }
        if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_EXPOSED) {
            draw();
            return true;
        }
        if (renaming && event.type == SDL_TEXTINPUT) {
            for (const unsigned char ch : std::string(event.text.text)) {
                if (renameBuffer.size() >= 32) break;
                if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-')
                    renameBuffer.push_back(static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch));
            }
            draw();
            return true;
        }
        if (renaming && event.type == SDL_KEYDOWN) {
            if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
                history.record(scene);
                setStatus(scene.renameSelected(renameBuffer) ? "OBJECT RENAMED" : "NAME CANNOT BE EMPTY");
                renaming = false;
                SDL_StopTextInput();
            } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                renaming = false;
                SDL_StopTextInput();
                setStatus("RENAME CANCELLED");
            } else if (event.key.keysym.sym == SDLK_BACKSPACE && !renameBuffer.empty()) {
                renameBuffer.pop_back();
            }
            draw();
            return true;
        }
        if (renaming && event.type == SDL_MOUSEBUTTONDOWN) return true;
        if (event.type == SDL_MOUSEMOTION) {
            mouseX = event.motion.x;
            mouseY = event.motion.y;
            return true;
        }
        if (event.type == SDL_MOUSEWHEEL) {
            int currentWidth = 0, currentHeight = 0;
            SDL_GetWindowSize(window, &currentWidth, &currentHeight);
            if (mouseX >= 12 && mouseX < currentWidth - 12 &&
                mouseY >= 68 && mouseY < 138) {
                const int direction = event.wheel.y > 0 ? -1 : (event.wheel.y < 0 ? 1 : 0);
                const size_t maxFirst = scene.getObjectCount() > 2 ? scene.getObjectCount() - 2 : 0;
                if (direction < 0 && hierarchyFirst > 0) --hierarchyFirst;
                else if (direction > 0 && hierarchyFirst < maxFirst) ++hierarchyFirst;
                draw();
            } else if (mouseX >= 12 && mouseX < currentWidth - 12 &&
                mouseY >= 228 && mouseY < currentHeight - 80) {
                panelScroll = std::clamp(panelScroll - event.wheel.y * 48, 0, maxPanelScroll);
                draw();
            }
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            mouseX = event.button.x;
            mouseY = event.button.y;
            const auto& objects = scene.getObjects();
            const size_t visibleRows = 2;
            const size_t maxFirst = objects.size() > visibleRows ? objects.size() - visibleRows : 0;
            hierarchyFirst = std::min(hierarchyFirst, maxFirst);
            if (mouseY >= 94 && mouseY < 136) {
                const int row = (mouseY - 94) / 21;
                const size_t index = hierarchyFirst + static_cast<size_t>(row);
                if (row >= 0 && index < objects.size()) {
                    scene.selectIndex(index);
                    setStatus("SELECTED " + objects[index].name);
                    draw();
                    return true;
                }
            }
            int currentWidth = 0, currentHeight = 0;
            SDL_GetWindowSize(window, &currentWidth, &currentHeight);
            const bool inToolViewport = mouseY >= 228 && mouseY < currentHeight - 80 &&
                mouseX >= 12 && mouseX < currentWidth - 12;
            const bool inFixedControls = (mouseY >= 72 && mouseY < 90) ||
                (mouseY >= 204 && mouseY < 222);
            if (inToolViewport || inFixedControls) {
                for (const Button& button : buttons) {
                    if (mouseX >= button.x && mouseX < button.x + button.w &&
                        mouseY >= button.y && mouseY < button.y + button.h) {
                        execute(button.action);
                        draw();
                        break;
                    }
                }
            }
            return true;
        }
        if (event.type == SDL_MOUSEBUTTONUP) return true;
        return true;
    }

    void draw() {
        if (!available || (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) return;
        int width = 0, height = 0;
        SDL_GetRendererOutputSize(renderer, &width, &height);
        if (width <= 0 || height <= 0) return;

        buttons.clear();
        SDL_SetRenderDrawColor(renderer, 18, 21, 29, 255);
        SDL_RenderClear(renderer);
        fill(0, 0, width, 58, 27, 32, 43);
        text(18, 12, "ORION EDITOR", 3, 235, 241, 255);
        text(19, 38, "VULKAN SCENE TOOLS", 1, 117, 177, 215);

        fill(12, 68, width - 24, 134, 28, 34, 47);
        text(22, 77, "SCENE HIERARCHY", 1, 117, 177, 215);
        const auto& objects = scene.getObjects();
        int listY = 96;
        const int visibleRows = 2;
        const size_t maxFirst = objects.size() > static_cast<size_t>(visibleRows)
            ? objects.size() - static_cast<size_t>(visibleRows) : 0;
        hierarchyFirst = std::min(hierarchyFirst, maxFirst);
        const size_t first = hierarchyFirst;
        const size_t last = std::min(objects.size(), first + static_cast<size_t>(visibleRows));
        for (size_t i = first; i < last; ++i) {
            const bool selected = i == scene.getSelectedIndex();
            if (selected) fill(18, listY - 2, width - 36, 18, 48, 89, 126);
            const std::string name = objects[i].name;
            std::size_t hierarchyDepth = 0;
            int parent = objects[i].parentIndex;
            while (parent >= 0 && static_cast<size_t>(parent) < objects.size() &&
                ++hierarchyDepth <= 256) {
                parent = objects[static_cast<size_t>(parent)].parentIndex;
            }
            const std::string hierarchyPrefix = std::string(std::min<size_t>(hierarchyDepth, 4) * 2, ' ') +
                (hierarchyDepth > 0 ? "> " : "");
            const std::string visibility = scene.isVisibleInHierarchy(i) ? "" : " HIDDEN";
            text(24, listY, (selected ? "> " : "  ") + hierarchyPrefix + name +
                " #" + std::to_string(i) + visibility,
                1, selected ? 255 : 195, selected ? 255 : 205, selected ? 255 : 220);
            listY += 21;
        }

        // Compact live inspector: read-only values update as the selected object moves.
        const SceneObject* inspected = scene.getSelectedObject();
        if (inspected) {
            auto compactVec = [](Vec3 value) {
                std::ostringstream out;
                out << std::fixed << std::setprecision(1)
                    << value.x << "," << value.y << "," << value.z;
                return out.str();
            };
            const std::string parentInfo = inspected->parentIndex >= 0
                ? " CHILD OF " + scene.getObjects()[static_cast<size_t>(inspected->parentIndex)].name
                : " ROOT";
            text(22, 143, (renaming ? "NAME " + renameBuffer + "_" : "NAME " + inspected->name) + parentInfo,
                1, 171, 205, 222);
            text(22, 154, "LOCAL " + compactVec(inspected->transform.position),
                1, 171, 205, 222);
            text(22, 165, "ROT " + compactVec(inspected->transform.rotation) +
                " SCL " + compactVec(inspected->transform.scale) +
                " LAYER " + std::to_string(scene.getSelectedCollisionLayerNumber()),
                1, 171, 205, 222);
            std::ostringstream physicsValues;
            physicsValues << std::fixed << std::setprecision(2)
                << "MASS " << inspected->mass
                << " BOUNCE " << inspected->restitution;
            text(22, 176, physicsValues.str(), 1, 171, 205, 222);
            std::ostringstream surfaceValues;
            surfaceValues << std::fixed << std::setprecision(2)
                << "FRICTION " << inspected->friction
                << " GRAVITY " << inspected->gravityScale;
            text(22, 187, surfaceValues.str(), 1, 171, 205, 222);
        }

        // Keep the three fixed controls separate even at the editor's minimum width.
        const int pauseX = 16;
        const int importAllX = 134;
        const int importX = 252;
        const int fixedButtonWidth = 110;
        const bool pauseHover = mouseX >= pauseX && mouseX < pauseX + fixedButtonWidth &&
            mouseY >= 72 && mouseY < 90;
        fill(pauseX, 72, fixedButtonWidth, 18, pauseHover ? 54 : 36,
            pauseHover ? 105 : 45, pauseHover ? 145 : 58);
        const std::string pauseLabel = scene.isSimulationPaused() ? "RESUME (F11)" : "PAUSE (F11)";
        text(pauseX + 5, 78, pauseLabel, 1, 235, 241, 248);
        buttons.push_back({pauseX, 72, fixedButtonWidth, 18, pauseLabel, Action::ToggleSimulation});
        const bool importAllHover = mouseX >= importAllX && mouseX < importAllX + fixedButtonWidth &&
            mouseY >= 72 && mouseY < 90;
        fill(importAllX, 72, fixedButtonWidth, 18, importAllHover ? 54 : 36,
            importAllHover ? 105 : 45, importAllHover ? 145 : 58);
        text(importAllX + 5, 78, "IMPORT ALL (F7)", 1, 235, 241, 248);
        buttons.push_back({importAllX, 72, fixedButtonWidth, 18, "IMPORT ALL (F7)", Action::ImportAllObj});
        const bool importHover = mouseX >= importX && mouseX < importX + fixedButtonWidth &&
            mouseY >= 72 && mouseY < 90;
        fill(importX, 72, fixedButtonWidth, 18, importHover ? 54 : 36,
            importHover ? 105 : 45, importHover ? 145 : 58);
        text(importX + 5, 78, "IMPORT OBJ (F6)", 1, 235, 241, 248);
        buttons.push_back({importX, 72, fixedButtonWidth, 18, "IMPORT OBJ (F6)", Action::ImportNextObj});
        const std::string renameLabel = renaming ? "ENTER SAVE / ESC CANCEL" : "RENAME SELECTED";
        fill(16, 204, width - 32, 18, renaming ? 48 : 36, renaming ? 89 : 45, renaming ? 126 : 58);
        text(22, 209, renameLabel, 1, 235, 241, 248);
        buttons.push_back({16, 204, width - 32, 18, renameLabel, Action::RenameSelected});
        SDL_Rect contentClip{0, 228, width, std::max(0, height - 308)};
        SDL_RenderSetClipRect(renderer, &contentClip);
        int y = 230;
        section(width, y, "CREATE");
        y += 23;
        addButton(width, y, "ADD CUBE", Action::SpawnCube);
        addButton(width, y, "ADD SPHERE", Action::SpawnSphere);
        y += 36;
        addButton(width, y, "ADD CYLINDER", Action::SpawnCylinder);
        addButton(width, y, "DUPLICATE", Action::Duplicate);
        y += 36;
        addButton(width, y, "CUBE STACK", Action::BuildCubeStack);
        addButton(width, y, "PILLAR PAIR", Action::BuildPillarPair);
        y += 36;
        addButton(width, y, "ARCHWAY", Action::BuildArchway);
        addButton(width, y, "STAIRS", Action::BuildStairs);
        y += 22;

        section(width, y, "SELECTION");
        y += 23;
        addButton(width, y, "PREVIOUS", Action::SelectPrevious);
        addButton(width, y, "NEXT", Action::SelectNext);
        y += 36;
        addButton(width, y, "DELETE OBJECT", Action::DeleteSelected);
        addButton(width, y, "RESET TRANSFORM", Action::ResetTransform);
        y += 36;
        const SceneObject* visibilityTarget = scene.getSelectedObject();
        addButton(width, y, visibilityTarget && !visibilityTarget->visible ? "SHOW OBJECT" : "HIDE OBJECT", Action::ToggleVisibility);
        addButton(width, y, "SHOW ALL", Action::ShowAllObjects);
        y += 22;

        section(width, y, "TRANSFORM");
        y += 23;
        addButton(width, y, "MOVE LEFT", Action::MoveLeft);
        addButton(width, y, "MOVE RIGHT", Action::MoveRight);
        y += 36;
        addButton(width, y, "MOVE FORWARD", Action::MoveForward);
        addButton(width, y, "MOVE BACK", Action::MoveBack);
        y += 36;
        addButton(width, y, "ROTATE -Y", Action::RotateLeft);
        addButton(width, y, "ROTATE +Y", Action::RotateRight);
        y += 36;
        addButton(width, y, "ROTATE X", Action::RotateX);
        addButton(width, y, "ROTATE Z", Action::RotateZ);
        y += 36;
        addButton(width, y, "TOGGLE SPIN", Action::ToggleSpin);
        addButton(width, y, "FOCUS SELECTED", Action::FocusSelected);
        y += 36;
        addButton(width, y, "FRAME SCENE", Action::FrameScene);
        addButton(width, y, "RESET CAMERA", Action::ResetCamera);
        y += 36;
        addButton(width, y, "PARENT LAST -> CURRENT", Action::ParentPreviousToSelected);
        addButton(width, y, "UNPARENT SELECTED", Action::UnparentSelected);
        y += 36;
        addButton(width, y, "SELECT PARENT", Action::SelectParent);
        addButton(width, y, "SELECT FIRST CHILD", Action::SelectChild);
        y += 36;
        const SceneObject* selectedForPhysics = scene.getSelectedObject();
        addButton(width, y,
            selectedForPhysics && selectedForPhysics->physicsEnabled ? "PHYSICS OFF" : "PHYSICS ON",
            Action::TogglePhysics);
        addButton(width, y, "DROP OBJECT", Action::DropObject);
        y += 30;
        addButton(width, y, "TOSS OBJECT", Action::LaunchObject);
        addButton(width, y, "RESET PHYSICS", Action::ResetPhysics);
        y += 30;
        addButton(width, y, "MASS -", Action::DecreaseMass);
        addButton(width, y, "MASS +", Action::IncreaseMass);
        y += 30;
        addButton(width, y, "BOUNCE -", Action::DecreaseRestitution);
        addButton(width, y, "BOUNCE +", Action::IncreaseRestitution);
        y += 30;
        addButton(width, y, "FRICTION -", Action::DecreaseFriction);
        addButton(width, y, "FRICTION +", Action::IncreaseFriction);
        y += 30;
        addButton(width, y, "GRAVITY -", Action::DecreaseGravityScale);
        addButton(width, y, "GRAVITY +", Action::IncreaseGravityScale);
        y += 30;
        addButton(width, y, "LAYER " + std::to_string(scene.getSelectedCollisionLayerNumber()) + " NEXT",
            Action::CycleCollisionLayer);
        addButton(width, y, "MASK TARGET " + std::to_string(collisionMaskTargetLayer) + " NEXT",
            Action::CycleCollisionMaskTarget);
        y += 30;
        addButton(width, y, scene.selectedCollisionMaskIncludes(collisionMaskTargetLayer) ?
            "MASK " + std::to_string(collisionMaskTargetLayer) + " ON" :
            "MASK " + std::to_string(collisionMaskTargetLayer) + " OFF",
            Action::ToggleCollisionMaskTarget);
        addButton(width, y, "RESET MASK ALL", Action::ResetCollisionMask);
        y += 30;
        addButton(width, y, "SCALE DOWN", Action::ScaleDown);
        addButton(width, y, "SCALE UP", Action::ScaleUp);
        y += 28;
        const char* stepLabel = stepMode == 0 ? "STEP: FINE" :
            (stepMode == 1 ? "STEP: NORMAL" : "STEP: LARGE");
        addButton(width, y, stepLabel, Action::CycleStepMode);
        addButton(width, y, "SNAP SELECTED", Action::SnapSelected);
        y += 28;

        section(width, y, "SURFACE MATERIAL");
        y += 23;
        const SceneObject* materialTarget = scene.getSelectedObject();
        const std::string materialLabel = materialTarget
            ? "BASE: " + std::string(Scene::materialColorName(materialTarget->materialColor))
            : "BASE COLOUR";
        addButton(width, y, materialLabel, Action::CycleMaterialColor);
        addButton(width, y, "RESET MATERIAL", Action::ResetMaterial);
        y += 30;
        std::ostringstream roughnessText;
        roughnessText << std::fixed << std::setprecision(2)
            << "ROUGH " << (materialTarget ? materialTarget->roughness : 0.55f);
        addButton(width, y, roughnessText.str() + " -", Action::DecreaseRoughness);
        addButton(width, y, roughnessText.str() + " +", Action::IncreaseRoughness);
        y += 30;
        std::ostringstream metallicText;
        metallicText << std::fixed << std::setprecision(2)
            << "METAL " << (materialTarget ? materialTarget->metallic : 0.0f);
        addButton(width, y, metallicText.str() + " -", Action::DecreaseMetallic);
        addButton(width, y, metallicText.str() + " +", Action::IncreaseMetallic);
        y += 28;

        section(width, y, "HISTORY & SCENE");
        y += 23;
        addButton(width, y, "UNDO", Action::Undo);
        addButton(width, y, "REDO", Action::Redo);
        y += 36;
        addButton(width, y, "SAVE SCENE", Action::Save);
        addButton(width, y, "LOAD SCENE", Action::Load);
        y += 36;
        addButton(width, y, "RESET SCENE", Action::ResetScene);
        addButton(width, y, scene.isAnimationEnabled() ? "PAUSE ANIM" : "PLAY ANIM", Action::ToggleAnimation);
        y += 43;

        SDL_RenderSetClipRect(renderer, nullptr);
        maxPanelScroll = std::max(0, y - (height - 80));
        panelScroll = std::clamp(panelScroll, 0, maxPanelScroll);
        const int footerY = height - 65;
        fill(12, footerY, width - 24, height - footerY - 12, 28, 34, 47);
        text(20, footerY + 8, "STATUS", 1, 117, 177, 215);
        text(20, footerY + 27, status, 1, 222, 229, 239);
        SDL_RenderPresent(renderer);
    }

private:
    enum class Action {
        ImportNextObj, ImportAllObj, ToggleSimulation, SpawnCube, SpawnSphere, SpawnCylinder, BuildCubeStack, BuildPillarPair, BuildArchway, BuildStairs, Duplicate, RenameSelected,
        SelectPrevious, SelectNext, DeleteSelected, ResetTransform, FocusSelected,
        MoveLeft, MoveRight, MoveForward, MoveBack, RotateLeft, RotateRight, RotateX, RotateZ, ToggleSpin, FrameScene, ResetCamera, ParentPreviousToSelected, UnparentSelected, SelectParent, SelectChild, SaveView1, LoadView1, SaveView2, LoadView2,
        TogglePhysics, DropObject, LaunchObject, ResetPhysics,
        DecreaseMass, IncreaseMass, DecreaseRestitution, IncreaseRestitution,
        DecreaseFriction, IncreaseFriction, DecreaseGravityScale, IncreaseGravityScale,
        CycleCollisionLayer, CycleCollisionMaskTarget, ToggleCollisionMaskTarget, ResetCollisionMask, ToggleVisibility, ShowAllObjects,
        ScaleDown, ScaleUp, CycleStepMode, SnapSelected,
        CycleMaterialColor, ResetMaterial, DecreaseRoughness, IncreaseRoughness,
        DecreaseMetallic, IncreaseMetallic,
        Undo, Redo, Save, Load, ResetScene, ToggleAnimation
    };

    struct Button { int x, y, w, h; std::string label; Action action; };

    Scene& scene;
    SceneHistory& history;
    Camera& camera;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    Uint32 windowId = 0;
    bool available = false;
    int mouseX = -1, mouseY = -1;
    size_t hierarchyFirst = 0;
    bool importRequested = false;
    bool importAllRequested = false;
    bool loadRequested = false;
    std::string status = "READY";
    std::vector<Button> buttons;
    int stepMode = 1; // 0=fine, 1=normal, 2=large
    int collisionMaskTargetLayer = 1;
    int panelScroll = 0;
    int maxPanelScroll = 0;
    bool renaming = false;
    std::string renameBuffer;
    std::array<Camera, 2> cameraBookmarks{};
    std::array<bool, 2> cameraBookmarkValid{ false, false };

    static std::string meshName(MeshType mesh) {
        switch (mesh) {
        case MeshType::Cube: return "CUBE";
        case MeshType::Sphere: return "SPHERE";
        case MeshType::Cylinder: return "CYLINDER";
        case MeshType::Floor: return "FLOOR";
        }
        return "UNKNOWN";
    }

    void setStatus(const std::string& message) { status = message; }

    void fill(int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b) {
        SDL_Rect rect{x, y, w, h};
        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
        SDL_RenderFillRect(renderer, &rect);
    }

    static std::array<unsigned char, 7> glyph(char ch) {
        switch (ch) {
        case 'A': return {14,17,17,31,17,17,17};
        case 'B': return {30,17,17,30,17,17,30};
        case 'C': return {14,17,16,16,16,17,14};
        case 'D': return {30,17,17,17,17,17,30};
        case 'E': return {31,16,16,30,16,16,31};
        case 'F': return {31,16,16,30,16,16,16};
        case 'G': return {14,17,16,23,17,17,15};
        case 'H': return {17,17,17,31,17,17,17};
        case 'I': return {14,4,4,4,4,4,14};
        case 'J': return {7,2,2,2,18,18,12};
        case 'K': return {17,18,20,24,20,18,17};
        case 'L': return {16,16,16,16,16,16,31};
        case 'M': return {17,27,21,21,17,17,17};
        case 'N': return {17,25,25,21,19,19,17};
        case 'O': return {14,17,17,17,17,17,14};
        case 'P': return {30,17,17,30,16,16,16};
        case 'Q': return {14,17,17,17,21,18,13};
        case 'R': return {30,17,17,30,20,18,17};
        case 'S': return {15,16,16,14,1,1,30};
        case 'T': return {31,4,4,4,4,4,4};
        case 'U': return {17,17,17,17,17,17,14};
        case 'V': return {17,17,17,17,17,10,4};
        case 'W': return {17,17,17,21,21,21,10};
        case 'X': return {17,17,10,4,10,17,17};
        case 'Y': return {17,17,10,4,4,4,4};
        case 'Z': return {31,1,2,4,8,16,31};
        case '0': return {14,17,19,21,25,17,14};
        case '1': return {4,12,4,4,4,4,14};
        case '2': return {14,17,1,2,4,8,31};
        case '3': return {30,1,1,14,1,1,30};
        case '4': return {2,6,10,18,31,2,2};
        case '5': return {31,16,16,30,1,1,30};
        case '6': return {14,16,16,30,17,17,14};
        case '7': return {31,1,2,4,8,8,8};
        case '8': return {14,17,17,14,17,17,14};
        case '9': return {14,17,17,15,1,1,14};
        case '-': return {0,0,0,31,0,0,0};
        case '+': return {0,4,4,31,4,4,0};
        case '>': return {16,8,4,2,4,8,16};
        case '#': return {10,31,10,10,31,10,0};
        default: return {0,0,0,0,0,0,0};
        }
    }

    void text(int x, int y, const std::string& value, int scale,
              Uint8 r, Uint8 g, Uint8 b) {
        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
        int cursor = x;
        for (char raw : value) {
            const char ch = raw >= 'a' && raw <= 'z' ? static_cast<char>(raw - 'a' + 'A') : raw;
            const auto rows = glyph(ch);
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if ((rows[row] & (1u << (4 - col))) != 0) {
                        SDL_Rect pixel{cursor + col * scale, y + row * scale, scale, scale};
                        SDL_RenderFillRect(renderer, &pixel);
                    }
                }
            }
            cursor += 6 * scale;
        }
    }

    void section(int width, int y, const std::string& label) {
        y -= panelScroll;
        text(16, y, label, 1, 117, 177, 215);
        SDL_SetRenderDrawColor(renderer, 55, 66, 82, 255);
        SDL_RenderDrawLine(renderer, 16, y + 14, width - 16, y + 14);
    }

    void addButton(int width, int y, const std::string& label, Action action) {
        y -= panelScroll;
        const int margin = 16;
        const int gap = 8;
        const int buttonWidth = (width - margin * 2 - gap) / 2;
        const bool hovered = mouseX >= (buttons.size() % 2 == 0 ? margin : margin + buttonWidth + gap) &&
            mouseX < (buttons.size() % 2 == 0 ? margin + buttonWidth : width - margin) &&
            mouseY >= y && mouseY < y + 29;
        const int x = buttons.size() % 2 == 0 ? margin : margin + buttonWidth + gap;
        fill(x, y, buttonWidth, 29, hovered ? 54 : 36, hovered ? 105 : 45, hovered ? 145 : 58);
        text(x + 8, y + 10, label, 1, 235, 241, 248);
        buttons.push_back({x, y, buttonWidth, 29, label, action});
    }

    void buildPrefab(Action action) {
        const size_t requiredObjects = action == Action::BuildCubeStack ? 4 :
            (action == Action::BuildPillarPair ? 2 :
            (action == Action::BuildArchway ? 3 : 5));
        if (scene.getObjectCount() + requiredObjects > 10000) {
            setStatus("SCENE OBJECT LIMIT REACHED");
            return;
        }
        const Vec3 forward = camera.forward();
        const Vec3 right = camera.right();
        const Vec3 anchor{
            camera.position.x + forward.x * 4.0f,
            -0.83f,
            camera.position.z + forward.z * 4.0f
        };
        auto at = [&](float x, float y, float z) {
            return Vec3{
                anchor.x + right.x * x + forward.x * z,
                anchor.y + y,
                anchor.z + right.z * x + forward.z * z
            };
        };
        history.record(scene);
        if (action == Action::BuildCubeStack) {
            for (int i = 0; i < 4; ++i)
                scene.addObject(MeshType::Cube, at(0.0f, 0.21f + i * 0.42f, 0.0f), {0.42f, 0.42f, 0.42f});
            setStatus("FOUR-CUBE STACK CREATED");
        } else if (action == Action::BuildPillarPair) {
            scene.addObject(MeshType::Cylinder, at(-0.8f, 0.5f, 0.0f), {0.28f, 1.0f, 0.28f});
            scene.addObject(MeshType::Cylinder, at(0.8f, 0.5f, 0.0f), {0.28f, 1.0f, 0.28f});
            setStatus("PILLAR PAIR CREATED");
        } else if (action == Action::BuildArchway) {
            scene.addObject(MeshType::Cube, at(-0.8f, 0.45f, 0.0f), {0.25f, 0.9f, 0.3f});
            scene.addObject(MeshType::Cube, at(0.8f, 0.45f, 0.0f), {0.25f, 0.9f, 0.3f});
            scene.addObject(MeshType::Cube, at(0.0f, 1.91f, 0.0f), {1.05f, 0.22f, 0.32f});
            setStatus("ARCHWAY CREATED");
        } else {
            for (int i = 0; i < 5; ++i)
                scene.addObject(MeshType::Cube, at(0.0f, 0.11f + i * 0.22f, -i * 0.68f), {0.65f, 0.22f, 0.42f});
            setStatus("FIVE-STEP STAIRCASE CREATED");
        }
    }

    void execute(Action action) {
        const float moveStep = stepMode == 0 ? 0.05f : (stepMode == 1 ? 0.25f : 0.75f);
        const float turnStep = stepMode == 0 ? 0.035f : (stepMode == 1 ? 0.15f : 0.45f);
        const float scaleStep = stepMode == 0 ? 0.02f : (stepMode == 1 ? 0.08f : 0.25f);
        switch (action) {
        case Action::ImportNextObj:
            importRequested = true;
            setStatus("IMPORTING NEXT OBJ FROM ASSETS");
            break;
        case Action::ImportAllObj:
            importAllRequested = true;
            setStatus("IMPORTING ALL OBJ FILES");
            break;
        case Action::ToggleSimulation:
            scene.toggleSimulationPaused();
            setStatus(scene.isSimulationPaused() ? "SIMULATION PAUSED - F12 TO STEP" : "SIMULATION RESUMED");
            break;
        case Action::SpawnCube:
        case Action::SpawnSphere:
        case Action::SpawnCylinder: {
            const MeshType mesh = action == Action::SpawnCube ? MeshType::Cube :
                (action == Action::SpawnSphere ? MeshType::Sphere : MeshType::Cylinder);
            const Vec3 forward = camera.forward();
            const Vec3 position{camera.position.x + forward.x * 3.0f,
                camera.position.y + forward.y * 3.0f, camera.position.z + forward.z * 3.0f};
            history.record(scene);
            setStatus(scene.addObject(mesh, position)
                ? "OBJECT CREATED" : "SCENE OBJECT LIMIT REACHED");
            break;
        }
        case Action::RenameSelected: {
            if (scene.getSelectedIndex() == 0 || !scene.getSelectedObject()) {
                setStatus("SELECT AN OBJECT FIRST");
            } else {
                renameBuffer = scene.getSelectedObject()->name;
                renaming = true;
                SDL_StartTextInput();
                setStatus("TYPE A NAME AND PRESS ENTER");
            }
            break;
        }
        case Action::BuildCubeStack:
        case Action::BuildPillarPair:
        case Action::BuildArchway:
        case Action::BuildStairs:
            buildPrefab(action);
            break;
        case Action::Duplicate:
            history.record(scene);
            setStatus(scene.duplicateSelected() ? "OBJECT DUPLICATED" : "CANNOT DUPLICATE");
            break;
        case Action::SelectPrevious:
            if (scene.getObjectCount() > 1) {
                // selectNext cycles through every non-floor object. Advancing
                // N-2 times is equivalent to moving backwards once.
                const size_t steps = scene.getObjectCount() - 2;
                for (size_t i = 0; i < steps; ++i) scene.selectNext();
                setStatus("SELECTION CHANGED");
            }
            break;
        case Action::SelectNext:
            scene.selectNext(); setStatus("SELECTION CHANGED"); break;
        case Action::DeleteSelected:
            history.record(scene);
            setStatus(scene.removeSelected() ? "OBJECT DELETED" : "FLOOR CANNOT BE DELETED");
            break;
        case Action::ResetTransform:
            history.record(scene); scene.resetSelectedTransform(); setStatus("TRANSFORM RESET"); break;
        case Action::RotateX:
            history.record(scene); scene.rotateSelectedAxis({turnStep, 0.0f, 0.0f}); setStatus("ROTATED X"); break;
        case Action::RotateZ:
            history.record(scene); scene.rotateSelectedAxis({0.0f, 0.0f, turnStep}); setStatus("ROTATED Z"); break;
        case Action::ToggleSpin:
            history.record(scene); scene.toggleSelectedAnimation(); setStatus("OBJECT SPIN TOGGLED"); break;
        case Action::ToggleVisibility:
            if (scene.getSelectedIndex() == 0) {
                setStatus("FLOOR CANNOT BE HIDDEN");
            } else if (const SceneObject* selected = scene.getSelectedObject()) {
                history.record(scene);
                const bool visible = scene.toggleSelectedVisibility();
                setStatus(visible ? "OBJECT SHOWN" : "OBJECT HIDDEN");
            }
            break;
        case Action::ShowAllObjects:
            history.record(scene);
            scene.showAllObjects();
            setStatus("ALL OBJECTS SHOWN");
            break;
        case Action::FrameScene: {
            const auto& objects = scene.getObjects();
            bool found = false;
            Vec3 minimum{0.0f, 0.0f, 0.0f};
            Vec3 maximum{0.0f, 0.0f, 0.0f};
            for (size_t objectIndex = 0; objectIndex < objects.size(); ++objectIndex) {
                const SceneObject& object = objects[objectIndex];
                if (object.mesh == MeshType::Floor) continue;
                const Vec3 p = scene.worldPosition(objectIndex);
                if (!found) { minimum = maximum = p; found = true; }
                else {
                    minimum.x = std::min(minimum.x, p.x); minimum.y = std::min(minimum.y, p.y); minimum.z = std::min(minimum.z, p.z);
                    maximum.x = std::max(maximum.x, p.x); maximum.y = std::max(maximum.y, p.y); maximum.z = std::max(maximum.z, p.z);
                }
            }
            if (!found) {
                setStatus("NO OBJECTS TO FRAME");
            } else {
                const Vec3 center{(minimum.x + maximum.x) * 0.5f, (minimum.y + maximum.y) * 0.5f, (minimum.z + maximum.z) * 0.5f};
                const float dx = maximum.x - minimum.x, dy = maximum.y - minimum.y, dz = maximum.z - minimum.z;
                const float distance = std::max(5.0f, std::sqrt(dx * dx + dy * dy + dz * dz) * 1.35f + 2.0f);
                camera.focusOn(center, distance);
                setStatus("CAMERA FRAMED TO SCENE");
            }
            break;
        }
        case Action::ResetCamera:
            camera = Camera{};
            setStatus("CAMERA RESET");
            break;
        case Action::SaveView1:
        case Action::SaveView2: {
            const size_t slot = action == Action::SaveView1 ? 0 : 1;
            cameraBookmarks[slot] = camera;
            cameraBookmarkValid[slot] = true;
            setStatus(slot == 0 ? "CAMERA VIEW 1 SAVED" : "CAMERA VIEW 2 SAVED");
            break;
        }
        case Action::LoadView1:
        case Action::LoadView2: {
            const size_t slot = action == Action::LoadView1 ? 0 : 1;
            if (cameraBookmarkValid[slot]) {
                camera = cameraBookmarks[slot];
                setStatus(slot == 0 ? "CAMERA VIEW 1 RESTORED" : "CAMERA VIEW 2 RESTORED");
            } else {
                setStatus(slot == 0 ? "SAVE VIEW 1 FIRST" : "SAVE VIEW 2 FIRST");
            }
            break;
        }
        case Action::ParentPreviousToSelected:
            history.record(scene);
            setStatus(scene.parentPreviousSelectionToSelected()
                ? "PREVIOUS SELECTION BECAME CHILD OF CURRENT OBJECT"
                : "SELECT CHILD FIRST, THEN PARENT");
            break;
        case Action::UnparentSelected:
            history.record(scene);
            setStatus(scene.unparentSelected()
                ? "OBJECT UNPARENTED - LOCAL TRANSFORM RETAINED" : "SELECTED OBJECT HAS NO PARENT");
            break;
        case Action::SelectParent:
            setStatus(scene.selectParentOfSelected() ? "PARENT SELECTED" : "NO PARENT FOR SELECTED OBJECT");
            break;
        case Action::SelectChild:
            setStatus(scene.selectFirstChildOfSelected() ? "FIRST CHILD SELECTED" : "NO CHILD OBJECTS FOUND");
            break;
        case Action::FocusSelected: {
            const SceneObject* selected = scene.getSelectedObject();
            if (!selected || scene.getSelectedIndex() == 0) {
                setStatus("SELECT AN OBJECT FIRST");
            } else {
                camera.focusOn(scene.worldPosition(scene.getSelectedIndex()));
                setStatus("CAMERA FOCUSED");
            }
            break;
        }
        case Action::MoveLeft: history.record(scene); scene.moveSelected({-moveStep,0,0}); setStatus("MOVED LEFT"); break;
        case Action::MoveRight: history.record(scene); scene.moveSelected({moveStep,0,0}); setStatus("MOVED RIGHT"); break;
        case Action::MoveForward: history.record(scene); scene.moveSelected({0,0,-moveStep}); setStatus("MOVED FORWARD"); break;
        case Action::MoveBack: history.record(scene); scene.moveSelected({0,0,moveStep}); setStatus("MOVED BACK"); break;
        case Action::RotateLeft: history.record(scene); scene.rotateSelected(-turnStep); setStatus("ROTATED"); break;
        case Action::RotateRight: history.record(scene); scene.rotateSelected(turnStep); setStatus("ROTATED"); break;
        case Action::TogglePhysics:
        case Action::DropObject:
        case Action::LaunchObject:
            if (scene.getSelectedIndex() == 0 || !scene.getSelectedObject()) {
                setStatus("SELECT AN OBJECT FIRST");
            } else if (scene.getSelectedObject()->parentIndex >= 0) {
                setStatus("UNPARENT BEFORE USING INDEPENDENT PHYSICS");
            } else {
                history.record(scene);
                if (action == Action::TogglePhysics) {
                    if (scene.getSelectedObject()->physicsEnabled) {
                        scene.toggleSelectedPhysics();
                        setStatus("PHYSICS DISABLED");
                    } else if (scene.hasChildren(scene.getSelectedIndex())) {
                        setStatus("REMOVE CHILDREN BEFORE ENABLING PHYSICS");
                    } else {
                        setStatus(scene.toggleSelectedPhysics()
                            ? "PHYSICS ENABLED" : "PHYSICS COULD NOT BE ENABLED");
                    }
                } else if (scene.hasChildren(scene.getSelectedIndex())) {
                    setStatus("REMOVE CHILDREN BEFORE DYNAMIC PHYSICS");
                } else if (action == Action::DropObject) {
                    setStatus(scene.dropSelectedObject() ? "DROPPED - GRAVITY ENABLED" : "DROP FAILED");
                } else {
                    setStatus(scene.launchSelectedObject() ? "OBJECT TOSSED" : "TOSS FAILED");
                }
            }
            break;
        case Action::ResetPhysics:
            if (scene.getSelectedIndex() == 0 || !scene.getSelectedObject()) {
                setStatus("SELECT AN OBJECT FIRST");
            } else {
                history.record(scene);
                setStatus(scene.resetSelectedPhysics() ? "PHYSICS RESET" : "RESET FAILED");
            }
            break;
        case Action::DecreaseMass:
        case Action::IncreaseMass:
            history.record(scene);
            setStatus(scene.adjustSelectedMass(action == Action::IncreaseMass ? 0.25f : -0.25f)
                ? "MASS UPDATED" : "SELECT AN OBJECT FIRST");
            break;
        case Action::DecreaseRestitution:
        case Action::IncreaseRestitution:
            history.record(scene);
            setStatus(scene.adjustSelectedRestitution(
                action == Action::IncreaseRestitution ? 0.05f : -0.05f)
                ? "RESTITUTION UPDATED" : "SELECT AN OBJECT FIRST");
            break;
        case Action::DecreaseFriction:
        case Action::IncreaseFriction:
            history.record(scene);
            setStatus(scene.adjustSelectedFriction(
                action == Action::IncreaseFriction ? 0.05f : -0.05f)
                ? "FRICTION UPDATED" : "SELECT AN OBJECT FIRST");
            break;
        case Action::DecreaseGravityScale:
        case Action::IncreaseGravityScale:
            history.record(scene);
            setStatus(scene.adjustSelectedGravityScale(
                action == Action::IncreaseGravityScale ? 0.25f : -0.25f)
                ? "GRAVITY SCALE UPDATED" : "SELECT AN OBJECT FIRST");
            break;
        case Action::CycleCollisionLayer:
            history.record(scene);
            setStatus(scene.cycleSelectedCollisionLayer()
                ? "COLLISION LAYER " + std::to_string(scene.getSelectedCollisionLayerNumber())
                : "SELECT AN OBJECT FIRST");
            break;
        case Action::CycleCollisionMaskTarget:
            collisionMaskTargetLayer = collisionMaskTargetLayer % 8 + 1;
            setStatus("COLLISION MASK TARGET LAYER " + std::to_string(collisionMaskTargetLayer));
            break;
        case Action::ToggleCollisionMaskTarget:
            if (scene.getSelectedIndex() == 0 || !scene.getSelectedObject()) {
                setStatus("SELECT A NON-FLOOR OBJECT FIRST");
            } else {
                history.record(scene);
                setStatus(scene.toggleSelectedCollisionMask(collisionMaskTargetLayer)
                    ? "MASK ENABLED FOR LAYER " + std::to_string(collisionMaskTargetLayer)
                    : "MASK DISABLED FOR LAYER " + std::to_string(collisionMaskTargetLayer));
            }
            break;
        case Action::ResetCollisionMask:
            history.record(scene);
            setStatus(scene.resetSelectedCollisionMask()
                ? "ALL COLLISION MASK LAYERS ENABLED" : "SELECT A NON-FLOOR OBJECT FIRST");
            break;
        case Action::CycleMaterialColor:
            history.record(scene);
            setStatus(scene.cycleSelectedMaterialColor()
                ? "BASE COLOUR: " + std::string(Scene::materialColorName(
                    scene.getSelectedObject()->materialColor))
                : "SELECT A NON-FLOOR OBJECT FIRST");
            break;
        case Action::ResetMaterial:
            history.record(scene);
            setStatus(scene.resetSelectedMaterial()
                ? "MATERIAL RESET" : "SELECT A NON-FLOOR OBJECT FIRST");
            break;
        case Action::DecreaseRoughness:
        case Action::IncreaseRoughness:
            history.record(scene);
            setStatus(scene.adjustSelectedRoughness(
                action == Action::IncreaseRoughness ? 0.05f : -0.05f)
                ? "ROUGHNESS UPDATED" : "SELECT A NON-FLOOR OBJECT FIRST");
            break;
        case Action::DecreaseMetallic:
        case Action::IncreaseMetallic:
            history.record(scene);
            setStatus(scene.adjustSelectedMetallic(
                action == Action::IncreaseMetallic ? 0.05f : -0.05f)
                ? "METALLIC UPDATED" : "SELECT A NON-FLOOR OBJECT FIRST");
            break;
        case Action::ScaleDown: history.record(scene); scene.scaleSelected(-scaleStep); setStatus("SCALED DOWN"); break;
        case Action::ScaleUp: history.record(scene); scene.scaleSelected(scaleStep); setStatus("SCALED UP"); break;
        case Action::CycleStepMode:
            stepMode = (stepMode + 1) % 3;
            setStatus(stepMode == 0 ? "FINE TRANSFORM STEPS" :
                (stepMode == 1 ? "NORMAL TRANSFORM STEPS" : "LARGE TRANSFORM STEPS"));
            break;
        case Action::SnapSelected:
            if (scene.getSelectedIndex() == 0 || !scene.getSelectedObject()) {
                setStatus("SELECT AN OBJECT FIRST");
            } else {
                history.record(scene);
                setStatus(scene.snapSelectedTransform() ? "POSITION, ROTATION AND SCALE SNAPPED" : "SNAP FAILED");
            }
            break;
        case Action::Undo: setStatus(history.undo(scene) ? "UNDO COMPLETE" : "NOTHING TO UNDO"); break;
        case Action::Redo: setStatus(history.redo(scene) ? "REDO COMPLETE" : "NOTHING TO REDO"); break;
        case Action::Save: setStatus(scene.save("orion_scene.txt") ? "SCENE SAVED" : "SAVE FAILED"); break;
        case Action::Load:
            loadRequested = true;
            setStatus("LOADING SCENE AND RESTORING ASSETS");
            break;
        case Action::ResetScene: history.record(scene); scene.reset(); setStatus("SCENE RESET"); break;
        case Action::ToggleAnimation:
            scene.setAnimationEnabled(!scene.isAnimationEnabled());
            setStatus(scene.isAnimationEnabled() ? "ANIMATION PLAYING" : "ANIMATION PAUSED");
            break;
        }
    }
};
