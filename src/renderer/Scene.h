#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <cctype>
#include <iomanip>
#include <string>
#include <utility>
#include <vector>

#include "renderer/Transform.h"

// Lightweight CPU-side scene representation. Rendering resources remain owned
// by the renderer, keeping scene data independent of Vulkan handles.
enum class MeshType { Cube, Floor, Sphere, Cylinder, Imported };

struct SceneObject {
    MeshType mesh = MeshType::Cube;
    Transform transform;
    Vec3 rotationSpeed{0.0f, 0.0f, 0.0f};
    Vec3 velocity{0.0f, 0.0f, 0.0f};
    bool physicsEnabled = false;
    bool visible = true;
    std::string name;
    std::string assetPath;
    int parentIndex = -1; // -1 means a root-level object; otherwise an index into Scene::objects.
    uint32_t collisionLayer = 1u;
    uint32_t collisionMask = 0xFFFFFFFFu;
    float mass = 1.0f;
    float restitution = 0.25f;
    float friction = 0.65f;
    float gravityScale = 1.0f;
    uint32_t materialColor = 0;
    float roughness = 0.55f;
    float metallic = 0.0f;
};

class Scene {
public:
    Scene() {
        objects = {
            {MeshType::Floor, {{0.0f, -0.85f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}}, {0.0f, 0.0f, 0.0f}},
            {MeshType::Cube, {{-1.35f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.72f, 0.72f, 0.72f}},
                {0.55f, 0.8f, 0.0f}},
            {MeshType::Cube, {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}},
                {0.3f, -0.65f, 0.15f}},
            {MeshType::Cube, {{1.35f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.72f, 0.72f, 0.72f}},
                {-0.45f, 0.5f, 0.0f}},
            {MeshType::Sphere, {{0.0f, -0.2f, -2.0f}, {0.0f, 0.0f, 0.0f}, {1.25f, 1.25f, 1.25f}},
                {0.0f, 0.35f, 0.0f}},
            {MeshType::Cylinder, {{2.7f, -0.1f, -1.5f}, {0.0f, 0.0f, 0.0f}, {0.9f, 1.1f, 0.9f}},
                {0.0f, 0.45f, 0.0f}}
        };
        std::array<int, 4> nameCounts{};
        for (SceneObject& object : objects) {
            const int meshIndex = static_cast<int>(object.mesh);
            object.name = defaultName(object.mesh, ++nameCounts[static_cast<std::size_t>(meshIndex)]);
        }
    }

    void setAnimationEnabled(bool enabled) { animationEnabled = enabled; }

    bool isAnimationEnabled() const { return animationEnabled; }

    bool addObject(MeshType mesh, Vec3 position) {
        if (objects.size() >= 10000) return false;
        Transform transform;
        transform.position = position;
        transform.scale = mesh == MeshType::Cube
            ? Vec3{0.7f, 0.7f, 0.7f}
            : Vec3{1.0f, 1.0f, 1.0f};
        Vec3 rotationSpeed{0.0f, 0.0f, 0.0f};
        if (mesh == MeshType::Cube) rotationSpeed = {0.35f, 0.6f, 0.2f};
        else if (mesh == MeshType::Sphere) rotationSpeed = {0.0f, 0.45f, 0.0f};
        else if (mesh == MeshType::Cylinder) rotationSpeed = {0.0f, 0.55f, 0.0f};
        SceneObject object{mesh, transform, rotationSpeed};
        int ordinal = 1;
        for (const SceneObject& existing : objects)
            if (existing.mesh == mesh) ++ordinal;
        object.name = uniqueName(defaultName(mesh, ordinal));
        objects.push_back(std::move(object));
        selectedIndex = objects.size() - 1;
        return true;
    }

    bool addImportedObject(const std::string& path, Vec3 position) {
        if (!addObject(MeshType::Imported, position, {1.0f, 1.0f, 1.0f}))
            return false;
        objects.back().assetPath = path;
        return true;
    }

    // Add a primitive with an explicit initial scale, used by editor prefab builders.
    bool addObject(MeshType mesh, Vec3 position, Vec3 initialScale) {
        if (!addObject(mesh, position)) return false;
        objects.back().transform.scale = initialScale;
        return true;
    }

    bool removeLastObject() {
        if (objects.size() <= 1) return false;
        selectIndex(objects.size() - 1);
        return removeSelected();
    }

    // Removing a parent also removes its descendants, preventing orphaned
    // references and matching the ownership semantics of a scene tree.
    bool removeSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        const size_t oldSelection = selectedIndex;
        std::vector<bool> removed(objects.size(), false);
        removed[oldSelection] = true;
        bool changed = true;
        while (changed) {
            changed = false;
            for (size_t i = 1; i < objects.size(); ++i) {
                const int parent = objects[i].parentIndex;
                if (!removed[i] && parent >= 0 &&
                    static_cast<size_t>(parent) < removed.size() &&
                    removed[static_cast<size_t>(parent)]) {
                    removed[i] = true;
                    changed = true;
                }
            }
        }
        std::vector<int> remap(objects.size(), -1);
        std::vector<SceneObject> survivors;
        survivors.reserve(objects.size());
        for (size_t i = 0; i < objects.size(); ++i) {
            if (removed[i]) continue;
            remap[i] = static_cast<int>(survivors.size());
            survivors.push_back(objects[i]);
        }
        for (SceneObject& object : survivors) {
            if (object.parentIndex >= 0) {
                const int mapped = remap[static_cast<size_t>(object.parentIndex)];
                object.parentIndex = mapped;
            }
        }
        objects = std::move(survivors);
        selectedIndex = objects.size() > 1
            ? std::min(oldSelection, objects.size() - 1) : 0;
        previousSelectedIndex = 0;
        return true;
    }

    bool duplicateSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() || objects.size() >= 10000)
            return false;
        SceneObject copy = objects[selectedIndex];
        if (copy.name.size() > 27) copy.name.resize(27);
        copy.name = uniqueName(copy.name + " COPY");
        copy.transform.position.x += 0.8f;
        copy.transform.position.z -= 0.35f;
        objects.push_back(copy);
        selectedIndex = objects.size() - 1;
        return true;
    }

    size_t getObjectCount() const { return objects.size(); }

    size_t getSelectedIndex() const { return selectedIndex; }

    size_t getPreviousSelectedIndex() const { return previousSelectedIndex; }

    int getSelectedCollisionLayerNumber() const {
        if (selectedIndex >= objects.size()) return 0;
        const uint32_t layer = objects[selectedIndex].collisionLayer;
        for (int bit = 0; bit < 32; ++bit)
            if (layer == (1u << bit)) return bit + 1;
        return 0;
    }

    bool cycleSelectedCollisionLayer() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        uint32_t current = objects[selectedIndex].collisionLayer;
        int currentBit = -1;
        for (int bit = 0; bit < 8; ++bit)
            if (current == (1u << bit)) currentBit = bit;
        objects[selectedIndex].collisionLayer = 1u << ((currentBit + 1) % 8);
        return true;
    }

    bool toggleSelectedCollisionMask(int targetLayerNumber) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            targetLayerNumber < 1 || targetLayerNumber > 32) return false;
        const uint32_t bit = 1u << static_cast<uint32_t>(targetLayerNumber - 1);
        objects[selectedIndex].collisionMask ^= bit;
        return (objects[selectedIndex].collisionMask & bit) != 0;
    }

    bool selectedCollisionMaskIncludes(int targetLayerNumber) const {
        if (selectedIndex >= objects.size() ||
            targetLayerNumber < 1 || targetLayerNumber > 32) return false;
        const uint32_t bit = 1u << static_cast<uint32_t>(targetLayerNumber - 1);
        return (objects[selectedIndex].collisionMask & bit) != 0;
    }

    bool resetSelectedCollisionMask() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].collisionMask = 0xFFFFFFFFu;
        return true;
    }

    static bool collisionLayersAllow(const SceneObject& a, const SceneObject& b) {
        return (a.collisionMask & b.collisionLayer) != 0 &&
            (b.collisionMask & a.collisionLayer) != 0;
    }

    float getSelectedMass() const {
        return selectedIndex < objects.size() ? objects[selectedIndex].mass : 1.0f;
    }

    float getSelectedRestitution() const {
        return selectedIndex < objects.size() ? objects[selectedIndex].restitution : 0.25f;
    }

    float getSelectedFriction() const {
        return selectedIndex < objects.size() ? objects[selectedIndex].friction : 0.65f;
    }

    float getSelectedGravityScale() const {
        return selectedIndex < objects.size() ? objects[selectedIndex].gravityScale : 1.0f;
    }

    static const char* materialColorName(uint32_t index) {
        static constexpr const char* names[] = {
            "WHITE", "SCARLET", "EMERALD", "AZURE",
            "GOLD", "VIOLET", "CYAN", "CHARCOAL"
        };
        return index < 8 ? names[index] : "INVALID";
    }

    bool cycleSelectedMaterialColor() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].materialColor =
            (objects[selectedIndex].materialColor + 1u) % 8u;
        return true;
    }

    bool adjustSelectedRoughness(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.roughness = std::clamp(object.roughness + delta, 0.05f, 1.0f);
        return true;
    }

    bool adjustSelectedMetallic(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.metallic = std::clamp(object.metallic + delta, 0.0f, 1.0f);
        return true;
    }

    bool resetSelectedMaterial() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        object.materialColor = 0;
        object.roughness = 0.55f;
        object.metallic = 0.0f;
        return true;
    }

    bool adjustSelectedMass(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.mass = std::clamp(object.mass + delta, 0.05f, 1000.0f);
        return true;
    }

    bool adjustSelectedRestitution(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.restitution = std::clamp(object.restitution + delta, 0.0f, 1.0f);
        return true;
    }

    bool adjustSelectedFriction(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.friction = std::clamp(object.friction + delta, 0.0f, 1.0f);
        return true;
    }

    bool adjustSelectedGravityScale(float delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            !std::isfinite(delta)) return false;
        SceneObject& object = objects[selectedIndex];
        object.gravityScale = std::clamp(object.gravityScale + delta, 0.0f, 4.0f);
        return true;
    }

    size_t getPhysicsBroadphaseCandidates() const { return physicsBroadphaseCandidates; }
    size_t getPhysicsNarrowPhaseTests() const { return physicsNarrowPhaseTests; }
    size_t getPhysicsResolvedCollisions() const { return physicsResolvedCollisions; }
    size_t getPhysicsSubstepsThisUpdate() const { return physicsSubstepsThisUpdate; }

    int getParentIndex(size_t index) const {
        return index < objects.size() ? objects[index].parentIndex : -1;
    }

    bool hasChildren(size_t index) const {
        if (index >= objects.size()) return false;
        for (size_t i = 1; i < objects.size(); ++i)
            if (objects[i].parentIndex == static_cast<int>(index)) return true;
        return false;
    }

    bool parentPreviousSelectionToSelected() {
        if (selectedIndex == previousSelectedIndex ||
            previousSelectedIndex >= objects.size()) return false;
        return setParent(previousSelectedIndex, selectedIndex);
    }

    bool setParent(size_t childIndex, size_t parentIndex) {
        if (childIndex == 0 || parentIndex == 0 || childIndex >= objects.size() ||
            parentIndex >= objects.size() || childIndex == parentIndex ||
            objects[childIndex].physicsEnabled || objects[parentIndex].physicsEnabled) return false;
        int ancestor = static_cast<int>(parentIndex);
        size_t parentDepth = 0;
        constexpr size_t maximumHierarchyDepth = 256;
        while (ancestor >= 0) {
            if (static_cast<size_t>(ancestor) >= objects.size() ||
                static_cast<size_t>(ancestor) == childIndex ||
                ++parentDepth > maximumHierarchyDepth) return false;
            ancestor = objects[static_cast<size_t>(ancestor)].parentIndex;
        }

        // Account for the child's existing descendants as well as the new
        // parent chain. Checking only the parent's ancestry could create a
        // hierarchy deeper than the limit in one operation.
        std::vector<std::vector<size_t>> subtreeChildren(objects.size());
        for (size_t i = 1; i < objects.size(); ++i) {
            const int currentParent = objects[i].parentIndex;
            if (currentParent >= 0 &&
                static_cast<size_t>(currentParent) < objects.size())
                subtreeChildren[static_cast<size_t>(currentParent)].push_back(i);
        }
        std::vector<std::pair<size_t, size_t>> pending{{childIndex, 0}};
        while (!pending.empty()) {
            const auto current = pending.back();
            pending.pop_back();
            if (parentDepth + current.second > maximumHierarchyDepth) return false;
            for (size_t descendant : subtreeChildren[current.first])
                pending.emplace_back(descendant, current.second + 1);
        }
        objects[childIndex].parentIndex = static_cast<int>(parentIndex);
        return true;
    }

    bool unparentSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex < 0) return false;
        objects[selectedIndex].parentIndex = -1;
        return true;
    }

    bool selectParentOfSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex < 0) return false;
        selectIndex(static_cast<size_t>(objects[selectedIndex].parentIndex));
        return true;
    }

    bool selectFirstChildOfSelected() {
        if (selectedIndex >= objects.size()) return false;
        for (size_t i = 1; i < objects.size(); ++i) {
            if (objects[i].parentIndex == static_cast<int>(selectedIndex)) {
                selectIndex(i);
                return true;
            }
        }
        return false;
    }

    Mat4 worldMatrix(size_t index) const {
        if (index >= objects.size()) return Mat4::identity();
        const Mat4 local = objects[index].transform.modelMatrix();
        const int parent = objects[index].parentIndex;
        if (parent < 0 || static_cast<size_t>(parent) >= objects.size())
            return local;
        return worldMatrix(static_cast<size_t>(parent)) * local;
    }

    Vec3 worldPosition(size_t index) const {
        const Mat4 world = worldMatrix(index);
        return {world.values[12], world.values[13], world.values[14]};
    }

    Vec3 worldScale(size_t index) const {
        const Mat4 world = worldMatrix(index);
        auto length = [](float x, float y, float z) {
            return std::sqrt(x * x + y * y + z * z);
        };
        return {
            length(world.values[0], world.values[1], world.values[2]),
            length(world.values[4], world.values[5], world.values[6]),
            length(world.values[8], world.values[9], world.values[10])
        };
    }

    const SceneObject* getSelectedObject() const {
        return selectedIndex < objects.size() ? &objects[selectedIndex] : nullptr;
    }

    void selectNext() {
        if (objects.size() <= 1) return;
        const size_t nextIndex = selectedIndex + 1 >= objects.size() ? 1 : selectedIndex + 1;
        selectIndex(nextIndex);
    }

    void selectIndex(size_t index) {
        if (index < objects.size() && index != selectedIndex) {
            previousSelectedIndex = selectedIndex;
            selectedIndex = index;
        }
    }

    bool renameSelected(const std::string& requestedName) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        std::string cleaned;
        cleaned.reserve(std::min<std::size_t>(requestedName.size(), 32));
        for (unsigned char ch : requestedName) {
            if (cleaned.size() >= 32) break;
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                (ch >= '0' && ch <= '9') || ch == ' ' || ch == '-')
                cleaned.push_back(static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch));
        }
        const auto first = cleaned.find_first_not_of(' ');
        if (first == std::string::npos) return false;
        const auto last = cleaned.find_last_not_of(' ');
        cleaned = cleaned.substr(first, last - first + 1);
        objects[selectedIndex].name = uniqueName(cleaned, selectedIndex);
        return true;
    }

    bool setSelectedTransform(const Transform& transform) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        const float values[] = {
            transform.position.x, transform.position.y, transform.position.z,
            transform.rotation.x, transform.rotation.y, transform.rotation.z,
            transform.scale.x, transform.scale.y, transform.scale.z
        };
        for (float value : values) if (!std::isfinite(value)) return false;
        if (transform.scale.x <= 0.0f || transform.scale.y <= 0.0f ||
            transform.scale.z <= 0.0f) return false;
        objects[selectedIndex].transform = transform;
        return true;
    }

    bool setSelectedCollisionLayerNumber(int layerNumber) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            layerNumber < 1 || layerNumber > 8) return false;
        objects[selectedIndex].collisionLayer = 1u <<
            static_cast<uint32_t>(layerNumber - 1);
        return true;
    }

    bool setSelectedCollisionMaskLayer(int layerNumber, bool enabled) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            layerNumber < 1 || layerNumber > 8) return false;
        const uint32_t bit = 1u << static_cast<uint32_t>(layerNumber - 1);
        if (enabled) objects[selectedIndex].collisionMask |= bit;
        else objects[selectedIndex].collisionMask &= ~bit;
        return true;
    }

    bool setSelectedMaterialColor(uint32_t colorIndex) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            colorIndex >= 8u) return false;
        objects[selectedIndex].materialColor = colorIndex;
        return true;
    }

    void moveSelected(Vec3 delta) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        SceneObject& object = objects[selectedIndex];
        object.transform.position.x += delta.x;
        object.transform.position.y += delta.y;
        object.transform.position.z += delta.z;
    }

    void rotateSelected(float radians) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        objects[selectedIndex].transform.rotation.y += radians;
    }

    void scaleSelected(float amount) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        Vec3& scale = objects[selectedIndex].transform.scale;
        scale.x = std::clamp(scale.x + amount, 0.15f, 4.0f);
        scale.y = std::clamp(scale.y + amount, 0.15f, 4.0f);
        scale.z = std::clamp(scale.z + amount, 0.15f, 4.0f);
    }

    bool snapSelectedTransform() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        constexpr float positionGrid = 0.5f;
        constexpr float rotationGrid = 0.261799388f; // 15 degrees
        constexpr float scaleGrid = 0.25f;
        auto snap = [](float value, float step) { return std::round(value / step) * step; };
        object.transform.position.x = snap(object.transform.position.x, positionGrid);
        object.transform.position.y = snap(object.transform.position.y, positionGrid);
        object.transform.position.z = snap(object.transform.position.z, positionGrid);
        object.transform.rotation.x = snap(object.transform.rotation.x, rotationGrid);
        object.transform.rotation.y = snap(object.transform.rotation.y, rotationGrid);
        object.transform.rotation.z = snap(object.transform.rotation.z, rotationGrid);
        object.transform.scale.x = std::clamp(snap(object.transform.scale.x, scaleGrid), 0.25f, 4.0f);
        object.transform.scale.y = std::clamp(snap(object.transform.scale.y, scaleGrid), 0.25f, 4.0f);
        object.transform.scale.z = std::clamp(snap(object.transform.scale.z, scaleGrid), 0.25f, 4.0f);
        return true;
    }

    void resetSelectedTransform() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        SceneObject& object = objects[selectedIndex];
        object.transform.position = {0.0f, 0.0f, 0.0f};
        object.transform.rotation = {0.0f, 0.0f, 0.0f};
        object.transform.scale = object.mesh == MeshType::Cube
            ? Vec3{0.7f, 0.7f, 0.7f} : Vec3{1.0f, 1.0f, 1.0f};
        object.velocity = {0.0f, 0.0f, 0.0f};
        object.physicsEnabled = false;
    }

    void rotateSelectedAxis(Vec3 radians) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        Transform& transform = objects[selectedIndex].transform;
        transform.rotation.x += radians.x;
        transform.rotation.y += radians.y;
        transform.rotation.z += radians.z;
    }

    void scaleSelectedAxes(Vec3 amount) {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        Vec3& scale = objects[selectedIndex].transform.scale;
        scale.x = std::clamp(scale.x + amount.x, 0.15f, 4.0f);
        scale.y = std::clamp(scale.y + amount.y, 0.15f, 4.0f);
        scale.z = std::clamp(scale.z + amount.z, 0.15f, 4.0f);
    }

    bool toggleSelectedVisibility() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].visible = !objects[selectedIndex].visible;
        return objects[selectedIndex].visible;
    }

    void showAllObjects() {
        for (SceneObject& object : objects) object.visible = true;
    }

    bool isolateSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        for (size_t i = 1; i < objects.size(); ++i)
            objects[i].visible = false;
        objects[selectedIndex].visible = true;
        int ancestor = objects[selectedIndex].parentIndex;
        size_t depth = 0;
        while (ancestor >= 0 && static_cast<size_t>(ancestor) < objects.size() &&
            ++depth <= objects.size()) {
            objects[static_cast<size_t>(ancestor)].visible = true;
            ancestor = objects[static_cast<size_t>(ancestor)].parentIndex;
        }
        if (!objects.empty()) objects[0].visible = true;
        return true;
    }

    bool isSelectedIsolated() const {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        for (size_t i = 1; i < objects.size(); ++i) {
            if (i == selectedIndex || !objects[i].visible) continue;
            int ancestor = objects[selectedIndex].parentIndex;
            size_t depth = 0;
            bool isAncestor = false;
            while (ancestor >= 0 && static_cast<size_t>(ancestor) < objects.size() &&
                ++depth <= objects.size()) {
                if (static_cast<size_t>(ancestor) == i) { isAncestor = true; break; }
                ancestor = objects[static_cast<size_t>(ancestor)].parentIndex;
            }
            if (!isAncestor) return false;
        }
        return true;
    }

    bool isVisibleInHierarchy(size_t index) const {
        if (index >= objects.size()) return false;
        int current = static_cast<int>(index);
        size_t depth = 0;
        while (current >= 0) {
            const size_t currentIndex = static_cast<size_t>(current);
            if (currentIndex >= objects.size() || !objects[currentIndex].visible ||
                ++depth > objects.size()) return false;
            current = objects[currentIndex].parentIndex;
        }
        return true;
    }

    void invertObjectVisibility() {
        for (size_t i = 1; i < objects.size(); ++i)
            objects[i].visible = !objects[i].visible;
    }

    bool groundSelected() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex >= 0) return false;
        SceneObject& object = objects[selectedIndex];
        object.transform.position.y = -0.83f + collisionWorldHalfExtent(selectedIndex).y;
        object.velocity = {0.0f, 0.0f, 0.0f};
        return true;
    }

    bool alignSelectedToOriginX() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].transform.position.x = 0.0f;
        return true;
    }

    bool alignSelectedToOriginY() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].transform.position.y = 0.0f;
        return true;
    }

    bool alignSelectedToOriginZ() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].transform.position.z = 0.0f;
        return true;
    }

    bool resetSelectedRotation() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].transform.rotation = {0.0f, 0.0f, 0.0f};
        return true;
    }

    bool resetSelectedScale() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        objects[selectedIndex].transform.scale = objects[selectedIndex].mesh == MeshType::Cube
            ? Vec3{0.7f, 0.7f, 0.7f} : Vec3{1.0f, 1.0f, 1.0f};
        return true;
    }

    bool mirrorSelectedAcrossX() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        object.transform.position.x = -object.transform.position.x;
        object.transform.rotation.y = -object.transform.rotation.y;
        object.transform.rotation.z = -object.transform.rotation.z;
        return true;
    }

    bool mirrorSelectedAcrossZ() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        object.transform.position.z = -object.transform.position.z;
        object.transform.rotation.x = -object.transform.rotation.x;
        object.transform.rotation.y = -object.transform.rotation.y;
        return true;
    }

    bool rotateSelectedQuarterTurn() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        constexpr float halfPi = 1.570796327f;
        objects[selectedIndex].transform.rotation.y += halfPi;
        return true;
    }

    size_t createSelectedArray(size_t copies, Vec3 offset) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() || copies == 0 ||
            objects.size() + copies > 10000) return 0;
        const SceneObject source = objects[selectedIndex];
        const size_t available = 10000 - objects.size();
        if (copies > available) copies = available;
        for (size_t i = 1; i <= copies; ++i) {
            SceneObject copy = source;
            copy.transform.position.x += offset.x * static_cast<float>(i);
            copy.transform.position.y += offset.y * static_cast<float>(i);
            copy.transform.position.z += offset.z * static_cast<float>(i);
            const std::string suffix = " " + std::to_string(i + 1);
            if (copy.name.size() + suffix.size() > 32)
                copy.name.resize(32 - suffix.size());
            copy.name = uniqueName(copy.name + suffix);
            copy.velocity = {0.0f, 0.0f, 0.0f};
            copy.physicsEnabled = false;
            objects.push_back(std::move(copy));
        }
        selectedIndex = objects.size() - 1;
        return copies;
    }

    // Create a rectangular grid from the selected object. Copies are independent scene objects.
    size_t createSelectedGrid(size_t rows, size_t columns, float spacing) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            rows == 0 || columns == 0 || rows * columns > 256 ||
            objects.size() + rows * columns - 1 > 10000) return 0;
        const SceneObject source = objects[selectedIndex];
        const size_t total = rows * columns;
        for (size_t i = 0; i < total; ++i) {
            if (i == 0) continue;
            SceneObject copy = source;
            const size_t row = i / columns;
            const size_t column = i % columns;
            copy.transform.position.x += static_cast<float>(column) * spacing;
            copy.transform.position.z += static_cast<float>(row) * spacing;
            const std::string suffix = " GRID " + std::to_string(i + 1);
            if (copy.name.size() + suffix.size() > 32)
                copy.name.resize(32 - suffix.size());
            copy.name = uniqueName(copy.name + suffix);
            copy.velocity = {0.0f, 0.0f, 0.0f};
            copy.physicsEnabled = false;
            objects.push_back(std::move(copy));
        }
        selectedIndex = objects.size() - 1;
        return total - 1;
    }

    size_t createSelectedVerticalStack(size_t copies, float spacing) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            copies == 0 || copies > 256 || objects.size() + copies > 10000) return 0;
        const SceneObject source = objects[selectedIndex];
        for (size_t i = 1; i <= copies; ++i) {
            SceneObject copy = source;
            copy.transform.position.y += spacing * static_cast<float>(i);
            const std::string suffix = " LEVEL " + std::to_string(i + 1);
            if (copy.name.size() + suffix.size() > 32)
                copy.name.resize(32 - suffix.size());
            copy.name = uniqueName(copy.name + suffix);
            copy.velocity = {0.0f, 0.0f, 0.0f};
            copy.physicsEnabled = false;
            objects.push_back(std::move(copy));
        }
        selectedIndex = objects.size() - 1;
        return copies;
    }

    size_t createSelectedRadialArray(size_t copies, float radius) {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            copies < 2 || copies > 256 || objects.size() + copies > 10000 ||
            !std::isfinite(radius) || radius <= 0.0f) return 0;
        const SceneObject source = objects[selectedIndex];
        constexpr float twoPi = 6.2831853071795864769f;
        for (size_t i = 0; i < copies; ++i) {
            const float angle = twoPi * static_cast<float>(i) / static_cast<float>(copies);
            SceneObject copy = source;
            copy.transform.position.x += std::cos(angle) * radius;
            copy.transform.position.z += std::sin(angle) * radius;
            copy.transform.rotation.y += angle;
            const std::string suffix = " RADIAL " + std::to_string(i + 1);
            if (copy.name.size() + suffix.size() > 32)
                copy.name.resize(32 - suffix.size());
            copy.name = uniqueName(copy.name + suffix);
            copy.velocity = {0.0f, 0.0f, 0.0f};
            copy.physicsEnabled = false;
            objects.push_back(std::move(copy));
        }
        selectedIndex = objects.size() - 1;
        return copies;
    }

    bool stopSelectedMotion() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        object.rotationSpeed = {0.0f, 0.0f, 0.0f};
        object.velocity = {0.0f, 0.0f, 0.0f};
        object.physicsEnabled = false;
        return true;
    }

    bool toggleSelectedPhysics() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex >= 0) return false;
        SceneObject& object = objects[selectedIndex];
        if (!object.physicsEnabled && hasChildren(selectedIndex)) return false;
        object.physicsEnabled = !object.physicsEnabled;
        object.velocity = {0.0f, 0.0f, 0.0f};
        return object.physicsEnabled;
    }

    bool dropSelectedObject() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex >= 0 || hasChildren(selectedIndex)) return false;
        SceneObject& object = objects[selectedIndex];
        object.transform.position.y += 2.5f;
        object.velocity = {0.0f, 0.0f, 0.0f};
        object.physicsEnabled = true;
        return true;
    }

    bool launchSelectedObject() {
        if (selectedIndex == 0 || selectedIndex >= objects.size() ||
            objects[selectedIndex].parentIndex >= 0 || hasChildren(selectedIndex)) return false;
        SceneObject& object = objects[selectedIndex];
        object.physicsEnabled = true;
        object.velocity = {0.0f, 5.5f, -2.5f};
        return true;
    }

    bool resetSelectedPhysics() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return false;
        SceneObject& object = objects[selectedIndex];
        object.physicsEnabled = false;
        object.velocity = {0.0f, 0.0f, 0.0f};
        return true;
    }

    void toggleSelectedAnimation() {
        if (selectedIndex == 0 || selectedIndex >= objects.size()) return;
        Vec3& speed = objects[selectedIndex].rotationSpeed;
        if (std::abs(speed.x) + std::abs(speed.y) + std::abs(speed.z) > 0.0001f) {
            speed = {0.0f, 0.0f, 0.0f};
            return;
        }
        if (objects[selectedIndex].mesh == MeshType::Cube) speed = {0.35f, 0.6f, 0.2f};
        else if (objects[selectedIndex].mesh == MeshType::Sphere) speed = {0.0f, 0.45f, 0.0f};
        else if (objects[selectedIndex].mesh == MeshType::Cylinder) speed = {0.0f, 0.55f, 0.0f};
    }

    bool save(const char* path) const {
        std::ofstream file(path, std::ios::trunc);
        if (!file) return false;
        file << std::setprecision(9) << "ORION_SCENE 9\n" << objects.size() << '\n';
        for (const SceneObject& object : objects) {
            file << static_cast<int>(object.mesh) << ' '
                 << object.transform.position.x << ' ' << object.transform.position.y << ' ' << object.transform.position.z << ' '
                 << object.transform.rotation.x << ' ' << object.transform.rotation.y << ' ' << object.transform.rotation.z << ' '
                 << object.transform.scale.x << ' ' << object.transform.scale.y << ' ' << object.transform.scale.z << ' '
                 << object.rotationSpeed.x << ' ' << object.rotationSpeed.y << ' ' << object.rotationSpeed.z << ' '
                 << object.velocity.x << ' ' << object.velocity.y << ' ' << object.velocity.z << ' '
                 << (object.physicsEnabled ? 1 : 0) << ' '
                 << (object.visible ? 1 : 0) << ' ' << std::quoted(object.name) << ' ' << std::quoted(object.assetPath) << ' '
                 << object.parentIndex << ' ' << object.collisionLayer << ' '
                 << object.collisionMask << ' ' << object.mass << ' '
                 << object.restitution << ' ' << object.friction << ' '
                 << object.gravityScale << ' '
                 << object.materialColor << ' ' << object.roughness << ' '
                 << object.metallic << '\n';
        }
        return file.good();
    }

    bool load(const char* path) {
        std::ifstream file(path);
        std::string signature;
        unsigned int version = 0;
        size_t count = 0;
        if (!(file >> signature >> version) || signature != "ORION_SCENE" ||
            (version < 1 || version > 9) ||
            !(file >> count) || count == 0 || count > 10000) return false;

        std::vector<SceneObject> loaded;
        loaded.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            int meshValue = -1;
            SceneObject object;
            if (!(file >> meshValue
                >> object.transform.position.x >> object.transform.position.y >> object.transform.position.z
                >> object.transform.rotation.x >> object.transform.rotation.y >> object.transform.rotation.z
                >> object.transform.scale.x >> object.transform.scale.y >> object.transform.scale.z
                >> object.rotationSpeed.x >> object.rotationSpeed.y >> object.rotationSpeed.z)) return false;
            if (version >= 2) {
                int physicsValue = 0;
                if (!(file >> object.velocity.x >> object.velocity.y >> object.velocity.z >> physicsValue) ||
                    (physicsValue != 0 && physicsValue != 1)) return false;
                object.physicsEnabled = physicsValue == 1;
            }
            if (version >= 3) {
                int visibleValue = 0;
                if (!(file >> visibleValue) || (visibleValue != 0 && visibleValue != 1)) return false;
                object.visible = visibleValue == 1;
            }
            if (version >= 4) {
                if (!(file >> std::quoted(object.name))) return false;
                if (object.name.size() > 32 || object.name.empty()) return false;
            }
            if (version >= 5 && !(file >> std::quoted(object.assetPath))) return false;
            if (version >= 6 && !(file >> object.parentIndex)) return false;
            if (version >= 7 &&
                !(file >> object.collisionLayer >> object.collisionMask)) return false;
            if (version >= 8 &&
                !(file >> object.mass >> object.restitution >> object.friction >>
                  object.gravityScale)) return false;
            if (version >= 9 &&
                !(file >> object.materialColor >> object.roughness >> object.metallic))
                return false;
            if (object.materialColor >= 8u ||
                !std::isfinite(object.roughness) || object.roughness < 0.05f ||
                object.roughness > 1.0f ||
                !std::isfinite(object.metallic) || object.metallic < 0.0f ||
                object.metallic > 1.0f) return false;
            if (!std::isfinite(object.mass) || object.mass < 0.05f || object.mass > 1000.0f ||
                !std::isfinite(object.restitution) || object.restitution < 0.0f ||
                object.restitution > 1.0f ||
                !std::isfinite(object.friction) || object.friction < 0.0f ||
                object.friction > 1.0f ||
                !std::isfinite(object.gravityScale) || object.gravityScale < 0.0f ||
                object.gravityScale > 4.0f) return false;
            if (object.collisionLayer == 0 ||
                (object.collisionLayer & (object.collisionLayer - 1u)) != 0) return false;
            if (object.parentIndex < -1 ||
                (object.parentIndex >= 0 && static_cast<size_t>(object.parentIndex) >= count) ||
                object.parentIndex == static_cast<int>(i) ||
                (i == 0 && object.parentIndex >= 0) || object.parentIndex == 0) return false;
            if (meshValue < 0 || meshValue > static_cast<int>(MeshType::Imported)) return false;
            object.mesh = static_cast<MeshType>(meshValue);
            if (object.mesh == MeshType::Imported) {
                if (!isSafeImportedAssetPath(object.assetPath)) return false;
            } else if (!object.assetPath.empty()) {
                return false;
            }
            if (version < 4) object.name = defaultName(object.mesh, static_cast<int>(i + 1));
            const float values[] = {
                object.transform.position.x, object.transform.position.y, object.transform.position.z,
                object.transform.rotation.x, object.transform.rotation.y, object.transform.rotation.z,
                object.transform.scale.x, object.transform.scale.y, object.transform.scale.z,
                object.rotationSpeed.x, object.rotationSpeed.y, object.rotationSpeed.z,
                object.velocity.x, object.velocity.y, object.velocity.z
            };
            for (float value : values) if (!std::isfinite(value)) return false;
            if (object.transform.scale.x <= 0.0f || object.transform.scale.y <= 0.0f ||
                object.transform.scale.z <= 0.0f) return false;
            if (object.mesh == MeshType::Floor && (object.physicsEnabled || i != 0)) return false;
            if (object.parentIndex >= 0 && object.physicsEnabled) return false;
            loaded.push_back(object);
        }
        if (loaded.front().mesh != MeshType::Floor) return false;
        // Reject cycles and invalid references before replacing the active scene.
        for (size_t i = 0; i < loaded.size(); ++i) {
            int ancestor = loaded[i].parentIndex;
            size_t depth = 0;
            while (ancestor >= 0) {
                if (static_cast<size_t>(ancestor) >= loaded.size() ||
                    static_cast<size_t>(ancestor) == i || ++depth > 256)
                    return false;
                ancestor = loaded[static_cast<size_t>(ancestor)].parentIndex;
            }
        }
        // A dynamic body cannot own static children: their inherited movement
        // would bypass the independent-body collision solver.
        for (size_t i = 0; i < loaded.size(); ++i) {
            int ancestor = loaded[i].parentIndex;
            while (ancestor >= 0) {
                if (loaded[static_cast<size_t>(ancestor)].physicsEnabled) return false;
                ancestor = loaded[static_cast<size_t>(ancestor)].parentIndex;
            }
        }
        objects = std::move(loaded);
        // Repair duplicate names from older files and enforce the editor's unique-name invariant.
        for (size_t i = 0; i < objects.size(); ++i)
            objects[i].name = uniqueName(objects[i].name, i);
        selectedIndex = objects.size() > 1 ? 1 : 0;
        previousSelectedIndex = 0;
        simulationAccumulator = 0.0f;
        singleStepRequested = false;
        physicsBroadphaseCandidates = 0;
        physicsNarrowPhaseTests = 0;
        physicsResolvedCollisions = 0;
        physicsSubstepsThisUpdate = 0;
        return true;
    }

    void reset() {
        *this = Scene{};
    }

    bool isSimulationPaused() const { return simulationPaused; }
    void setSimulationPaused(bool paused) {
        simulationPaused = paused;
        simulationAccumulator = 0.0f;
    }
    void toggleSimulationPaused() {
        simulationPaused = !simulationPaused;
        simulationAccumulator = 0.0f;
    }
    void requestSimulationStep() { singleStepRequested = true; }

    void update(float deltaSeconds) {
        constexpr float fixedDelta = 1.0f / 60.0f;
        constexpr int maximumSubsteps = 4;
        physicsBroadphaseCandidates = 0;
        physicsNarrowPhaseTests = 0;
        physicsResolvedCollisions = 0;
        physicsSubstepsThisUpdate = 0;

        if (simulationPaused) {
            if (!singleStepRequested) return;
            singleStepRequested = false;
            simulateStep(fixedDelta);
            physicsSubstepsThisUpdate = 1;
            simulationAccumulator = 0.0f;
            return;
        }

        singleStepRequested = false;
        simulationAccumulator += std::clamp(deltaSeconds, 0.0f, 0.25f);
        int steps = 0;
        while (simulationAccumulator >= fixedDelta && steps < maximumSubsteps) {
            simulateStep(fixedDelta);
            simulationAccumulator -= fixedDelta;
            ++steps;
        }
        physicsSubstepsThisUpdate = static_cast<std::size_t>(steps);
        // Drop excess whole steps after a severe hitch rather than allowing
        // an ever-growing backlog to make the simulation run in slow motion.
        if (steps == maximumSubsteps && simulationAccumulator >= fixedDelta)
            simulationAccumulator = std::fmod(simulationAccumulator, fixedDelta);
    }

    void simulateStep(float dt) {
        if (animationEnabled) {
            for (SceneObject& object : objects) {
                object.transform.rotation.x += object.rotationSpeed.x * dt;
                object.transform.rotation.y += object.rotationSpeed.y * dt;
                object.transform.rotation.z += object.rotationSpeed.z * dt;
            }
        }

        constexpr float gravity = 9.81f;
        constexpr float floorTop = -0.83f;
        for (std::size_t objectIndex = 1; objectIndex < objects.size(); ++objectIndex) {
            SceneObject& object = objects[objectIndex];
            if (!object.physicsEnabled || object.mesh == MeshType::Floor) continue;
            object.velocity.y -= gravity * object.gravityScale * dt;
            object.transform.position.x += object.velocity.x * dt;
            object.transform.position.y += object.velocity.y * dt;
            object.transform.position.z += object.velocity.z * dt;

            const Vec3 half = collisionWorldHalfExtent(objectIndex);
            const float restingHeight = floorTop + half.y;
            constexpr float floorHalfExtent = 12.0f; // Matches the rendered floor mesh.
            const bool overlapsFloorX =
                object.transform.position.x + half.x >= -floorHalfExtent &&
                object.transform.position.x - half.x <= floorHalfExtent;
            const bool overlapsFloorZ =
                object.transform.position.z + half.z >= -floorHalfExtent &&
                object.transform.position.z - half.z <= floorHalfExtent;
            if (!objects.empty() && overlapsFloorX && overlapsFloorZ &&
                object.transform.position.y <= restingHeight + 0.001f &&
                collisionLayersAllow(object, objects[0])) {
                const float penetration = std::max(0.0f, restingHeight - object.transform.position.y);
                resolveCollisionImpulse(object, objects[0], {0.0f, 1.0f, 0.0f}, penetration);
                if (std::abs(object.velocity.y) < 0.08f)
                    object.velocity.y = 0.0f;
                const float groundDamping = std::clamp(object.friction * dt * 4.0f, 0.0f, 1.0f);
                object.velocity.x *= (1.0f - groundDamping);
                object.velocity.z *= (1.0f - groundDamping);
            }
        }

        // Sweep-and-prune broadphase over X-axis intervals.
        std::vector<std::size_t> sweepOrder;
        sweepOrder.reserve(objects.size() > 1 ? objects.size() - 1 : 0);
        bool hasDynamicObjects = false;
        for (std::size_t i = 1; i < objects.size(); ++i) {
            if (objects[i].physicsEnabled) hasDynamicObjects = true;
            sweepOrder.push_back(i);
        }
        if (hasDynamicObjects) {
            std::sort(sweepOrder.begin(), sweepOrder.end(), [&](std::size_t a, std::size_t b) {
                const float minA = worldPosition(a).x - collisionWorldHalfExtent(a).x;
                const float minB = worldPosition(b).x - collisionWorldHalfExtent(b).x;
                return minA == minB ? a < b : minA < minB;
            });
        }

        std::vector<std::pair<std::size_t, std::size_t>> candidatePairs;
        for (std::size_t orderA = 0; hasDynamicObjects && orderA < sweepOrder.size(); ++orderA) {
            const std::size_t firstIndex = sweepOrder[orderA];
            const SceneObject& first = objects[firstIndex];
            const float firstMaxX = worldPosition(firstIndex).x + collisionWorldHalfExtent(firstIndex).x;
            for (std::size_t orderB = orderA + 1; orderB < sweepOrder.size(); ++orderB) {
                const std::size_t secondIndex = sweepOrder[orderB];
                const SceneObject& second = objects[secondIndex];
                const float secondMinX = worldPosition(secondIndex).x - collisionWorldHalfExtent(secondIndex).x;
                if (secondMinX > firstMaxX) break;
                if (!first.physicsEnabled && !second.physicsEnabled) continue;
                candidatePairs.emplace_back(firstIndex, secondIndex);
                ++physicsBroadphaseCandidates;
            }
        }

        // Resolve candidates after collection so corrections cannot invalidate
        // the sorted interval bounds during the sweep.
        for (const auto& candidate : candidatePairs) {
            const std::size_t firstIndex = candidate.first;
            const std::size_t secondIndex = candidate.second;
            const SceneObject& first = objects[firstIndex];
            const SceneObject& second = objects[secondIndex];
            std::size_t aIndex = firstIndex;
            std::size_t bIndex = secondIndex;
            if (first.physicsEnabled && second.physicsEnabled) {
                aIndex = std::min(firstIndex, secondIndex);
                bIndex = std::max(firstIndex, secondIndex);
            } else if (!first.physicsEnabled) {
                aIndex = secondIndex;
                bIndex = firstIndex;
            }
            SceneObject& a = objects[aIndex];
            SceneObject& b = objects[bIndex];
            if (!collisionLayersAllow(a, b)) continue;
            ++physicsNarrowPhaseTests;

            const Vec3 halfA = collisionWorldHalfExtent(aIndex);
            const Vec3 halfB = collisionWorldHalfExtent(bIndex);
            const Vec3 positionA = worldPosition(aIndex);
            const Vec3 positionB = worldPosition(bIndex);
            const Vec3 delta{
                positionA.x - positionB.x,
                positionA.y - positionB.y,
                positionA.z - positionB.z
            };
            const float overlapX = halfA.x + halfB.x - std::abs(delta.x);
            const float overlapY = halfA.y + halfB.y - std::abs(delta.y);
            const float overlapZ = halfA.z + halfB.z - std::abs(delta.z);
            if (overlapX <= 0.0f || overlapY <= 0.0f || overlapZ <= 0.0f) continue;
            ++physicsResolvedCollisions;

            if (overlapY <= overlapX && overlapY <= overlapZ) {
                resolveCollisionImpulse(a, b, {0.0f, delta.y >= 0.0f ? 1.0f : -1.0f, 0.0f}, overlapY);
            } else if (overlapX <= overlapZ) {
                resolveCollisionImpulse(a, b, {delta.x >= 0.0f ? 1.0f : -1.0f, 0.0f, 0.0f}, overlapX);
            } else {
                resolveCollisionImpulse(a, b, {0.0f, 0.0f, delta.z >= 0.0f ? 1.0f : -1.0f}, overlapZ);
            }
        }
    }

    const std::vector<SceneObject>& getObjects() const { return objects; }

    static bool isSafeImportedAssetPath(const std::string& assetPath) {
        if (assetPath.empty() || assetPath.size() > 512) return false;
        const std::filesystem::path normalized =
            std::filesystem::path(assetPath).lexically_normal();
        if (normalized.empty() || normalized.is_absolute() ||
            normalized.has_root_name() || normalized.has_root_directory()) return false;
        const auto first = normalized.begin();
        if (first == normalized.end() || *first != std::filesystem::path("assets"))
            return false;
        std::string extension = normalized.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        return extension == ".obj";
    }

private:
    static void resolveCollisionImpulse(SceneObject& a, SceneObject& b,
        Vec3 normal, float penetration) {
        const float inverseMassA = a.physicsEnabled ? 1.0f / std::max(a.mass, 0.05f) : 0.0f;
        const float inverseMassB = b.physicsEnabled ? 1.0f / std::max(b.mass, 0.05f) : 0.0f;
        const float inverseMassSum = inverseMassA + inverseMassB;
        if (inverseMassSum <= 0.0f) return;

        constexpr float penetrationSlop = 0.001f;
        constexpr float correctionPercent = 0.8f;
        const float correctionMagnitude =
            std::max(penetration - penetrationSlop, 0.0f) *
            correctionPercent / inverseMassSum;
        a.transform.position.x += normal.x * correctionMagnitude * inverseMassA;
        a.transform.position.y += normal.y * correctionMagnitude * inverseMassA;
        a.transform.position.z += normal.z * correctionMagnitude * inverseMassA;
        b.transform.position.x -= normal.x * correctionMagnitude * inverseMassB;
        b.transform.position.y -= normal.y * correctionMagnitude * inverseMassB;
        b.transform.position.z -= normal.z * correctionMagnitude * inverseMassB;

        const Vec3 relativeVelocity{
            a.velocity.x - b.velocity.x,
            a.velocity.y - b.velocity.y,
            a.velocity.z - b.velocity.z
        };
        const float velocityAlongNormal =
            relativeVelocity.x * normal.x +
            relativeVelocity.y * normal.y +
            relativeVelocity.z * normal.z;
        if (velocityAlongNormal >= 0.0f) return;

        const float restitution = std::sqrt(
            std::clamp(a.restitution, 0.0f, 1.0f) *
            std::clamp(b.restitution, 0.0f, 1.0f));
        const float normalImpulseMagnitude =
            -(1.0f + restitution) * velocityAlongNormal / inverseMassSum;
        const Vec3 normalImpulse{
            normal.x * normalImpulseMagnitude,
            normal.y * normalImpulseMagnitude,
            normal.z * normalImpulseMagnitude
        };
        a.velocity.x += normalImpulse.x * inverseMassA;
        a.velocity.y += normalImpulse.y * inverseMassA;
        a.velocity.z += normalImpulse.z * inverseMassA;
        b.velocity.x -= normalImpulse.x * inverseMassB;
        b.velocity.y -= normalImpulse.y * inverseMassB;
        b.velocity.z -= normalImpulse.z * inverseMassB;

        const Vec3 tangentVelocity{
            relativeVelocity.x - velocityAlongNormal * normal.x,
            relativeVelocity.y - velocityAlongNormal * normal.y,
            relativeVelocity.z - velocityAlongNormal * normal.z
        };
        const float tangentLength = std::sqrt(
            tangentVelocity.x * tangentVelocity.x +
            tangentVelocity.y * tangentVelocity.y +
            tangentVelocity.z * tangentVelocity.z);
        if (tangentLength <= 0.00001f) return;
        const Vec3 tangent{
            tangentVelocity.x / tangentLength,
            tangentVelocity.y / tangentLength,
            tangentVelocity.z / tangentLength
        };
        float frictionImpulseMagnitude = -(
            relativeVelocity.x * tangent.x +
            relativeVelocity.y * tangent.y +
            relativeVelocity.z * tangent.z) / inverseMassSum;
        const float friction = std::sqrt(
            std::clamp(a.friction, 0.0f, 1.0f) *
            std::clamp(b.friction, 0.0f, 1.0f));
        const float maximumFrictionImpulse = normalImpulseMagnitude * friction;
        frictionImpulseMagnitude = std::clamp(
            frictionImpulseMagnitude, -maximumFrictionImpulse, maximumFrictionImpulse);
        const Vec3 frictionImpulse{
            tangent.x * frictionImpulseMagnitude,
            tangent.y * frictionImpulseMagnitude,
            tangent.z * frictionImpulseMagnitude
        };
        a.velocity.x += frictionImpulse.x * inverseMassA;
        a.velocity.y += frictionImpulse.y * inverseMassA;
        a.velocity.z += frictionImpulse.z * inverseMassA;
        b.velocity.x -= frictionImpulse.x * inverseMassB;
        b.velocity.y -= frictionImpulse.y * inverseMassB;
        b.velocity.z -= frictionImpulse.z * inverseMassB;
    }

    static std::string defaultName(MeshType mesh, int ordinal) {
        const char* base = mesh == MeshType::Cube ? "CUBE" :
            (mesh == MeshType::Sphere ? "SPHERE" :
            (mesh == MeshType::Cylinder ? "CYLINDER" :
            (mesh == MeshType::Imported ? "IMPORTED" : "FLOOR")));
        return std::string(base) + " " + std::to_string(ordinal);
    }

    std::string uniqueName(std::string base, size_t ignoredIndex = static_cast<size_t>(-1)) const {
        constexpr size_t maximumNameLength = 32;
        if (base.size() > maximumNameLength) base.resize(maximumNameLength);
        auto exists = [&](const std::string& candidate) {
            for (size_t i = 0; i < objects.size(); ++i)
                if (i != ignoredIndex && objects[i].name == candidate) return true;
            return false;
        };
        if (!exists(base)) return base;

        for (unsigned int suffixNumber = 2; suffixNumber < 1000000; ++suffixNumber) {
            const std::string suffix = " " + std::to_string(suffixNumber);
            const size_t prefixLength = maximumNameLength - suffix.size();
            std::string candidate = base.substr(0, prefixLength) + suffix;
            if (!exists(candidate)) return candidate;
        }
        return base.substr(0, maximumNameLength - 1) + "~";
    }

    static Vec3 collisionLocalHalfExtent(const SceneObject& object) {
        // Built-in primitive meshes are centred in a 1-unit local AABB.
        // Imported meshes are normalized to a maximum dimension of 2 units.
        const float base = object.mesh == MeshType::Imported ? 1.0f : 0.5f;
        return {base, base, base};
    }

    Vec3 collisionWorldHalfExtent(std::size_t index) const {
        if (index >= objects.size()) return {0.0f, 0.0f, 0.0f};
        // worldMatrix already contains this object's local scale. Applying it
        // again here would square the object's scale in its collision bounds.
        const Vec3 local = collisionLocalHalfExtent(objects[index]);
        const Mat4 world = worldMatrix(index);
        return {
            std::abs(world.values[0]) * local.x +
                std::abs(world.values[4]) * local.y +
                std::abs(world.values[8]) * local.z,
            std::abs(world.values[1]) * local.x +
                std::abs(world.values[5]) * local.y +
                std::abs(world.values[9]) * local.z,
            std::abs(world.values[2]) * local.x +
                std::abs(world.values[6]) * local.y +
                std::abs(world.values[10]) * local.z
        };
    }

    std::vector<SceneObject> objects;
    size_t selectedIndex = 1;
    size_t previousSelectedIndex = 0;
    size_t physicsBroadphaseCandidates = 0;
    size_t physicsNarrowPhaseTests = 0;
    size_t physicsResolvedCollisions = 0;
    size_t physicsSubstepsThisUpdate = 0;
    float simulationAccumulator = 0.0f;
    bool animationEnabled = true;
    bool simulationPaused = false;
    bool singleStepRequested = false;
};
