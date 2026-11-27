#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <filesystem>
#include <system_error>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "renderer/Scene.h"

// Editor-side utilities deliberately live outside Scene: runtime scene data
// stays lightweight while editor history and diagnostics remain optional.
class SceneHistory {
public:
    explicit SceneHistory(std::size_t maximumSnapshots = 64)
        : capacity(std::max<std::size_t>(maximumSnapshots, 2)) {}

    void record(const Scene& scene) {
        if (!undoStates.empty() && equivalent(undoStates.back(), scene)) return;
        undoStates.push_back(scene);
        trim(undoStates);
        redoStates.clear();
    }

    bool undo(Scene& scene) {
        if (undoStates.empty()) return false;
        redoStates.push_back(scene);
        trim(redoStates);
        scene = undoStates.back();
        undoStates.pop_back();
        return true;
    }

    bool redo(Scene& scene) {
        if (redoStates.empty()) return false;
        undoStates.push_back(scene);
        trim(undoStates);
        scene = redoStates.back();
        redoStates.pop_back();
        return true;
    }

    void clear() {
        undoStates.clear();
        redoStates.clear();
    }

    std::size_t undoCount() const { return undoStates.size(); }
    std::size_t redoCount() const { return redoStates.size(); }
    std::size_t capacityLimit() const { return capacity; }

private:
    std::vector<Scene> undoStates;
    std::vector<Scene> redoStates;
    std::size_t capacity;

    void trim(std::vector<Scene>& states) const {
        if (states.size() > capacity)
            states.erase(states.begin(), states.begin() +
                static_cast<std::ptrdiff_t>(states.size() - capacity));
    }

    static bool close(float a, float b) {
        return std::abs(a - b) < 0.000001f;
    }

    static bool sameVec(Vec3 a, Vec3 b) {
        return close(a.x, b.x) && close(a.y, b.y) && close(a.z, b.z);
    }

    static bool equivalent(const Scene& a, const Scene& b) {
        if (a.getObjectCount() != b.getObjectCount() ||
            a.getSelectedIndex() != b.getSelectedIndex() ||
            a.isAnimationEnabled() != b.isAnimationEnabled()) return false;
        const auto& left = a.getObjects();
        const auto& right = b.getObjects();
        for (std::size_t i = 0; i < left.size(); ++i) {
            if (left[i].mesh != right[i].mesh || left[i].name != right[i].name ||
                left[i].assetPath != right[i].assetPath ||
                left[i].parentIndex != right[i].parentIndex ||
                left[i].collisionLayer != right[i].collisionLayer ||
                left[i].collisionMask != right[i].collisionMask ||
                std::abs(left[i].mass - right[i].mass) >= 0.000001f ||
                std::abs(left[i].restitution - right[i].restitution) >= 0.000001f ||
                std::abs(left[i].friction - right[i].friction) >= 0.000001f ||
                std::abs(left[i].gravityScale - right[i].gravityScale) >= 0.000001f ||
                !sameVec(left[i].transform.position, right[i].transform.position) ||
                !sameVec(left[i].transform.rotation, right[i].transform.rotation) ||
                !sameVec(left[i].transform.scale, right[i].transform.scale) ||
                !sameVec(left[i].rotationSpeed, right[i].rotationSpeed) ||
                !sameVec(left[i].velocity, right[i].velocity) ||
                left[i].physicsEnabled != right[i].physicsEnabled ||
                left[i].visible != right[i].visible ||
                left[i].materialColor != right[i].materialColor ||
                std::abs(left[i].roughness - right[i].roughness) >= 0.000001f ||
                std::abs(left[i].metallic - right[i].metallic) >= 0.000001f) return false;
        }
        return true;
    }
};

namespace SceneDiagnostics {
    struct Bounds {
        Vec3 minimum{0.0f, 0.0f, 0.0f};
        Vec3 maximum{0.0f, 0.0f, 0.0f};
        bool valid = false;

        Vec3 size() const {
            return {maximum.x - minimum.x, maximum.y - minimum.y, maximum.z - minimum.z};
        }

        Vec3 center() const {
            return {(minimum.x + maximum.x) * 0.5f,
                    (minimum.y + maximum.y) * 0.5f,
                    (minimum.z + maximum.z) * 0.5f};
        }
    };

    inline const char* meshName(MeshType mesh) {
        switch (mesh) {
        case MeshType::Cube: return "Cube";
        case MeshType::Floor: return "Floor";
        case MeshType::Sphere: return "Sphere";
        case MeshType::Cylinder: return "Cylinder";
        case MeshType::Imported: return "Imported mesh";
        default: return "Unknown";
        }
    }

    inline bool isAnimated(const SceneObject& object) {
        return std::abs(object.rotationSpeed.x) +
               std::abs(object.rotationSpeed.y) +
               std::abs(object.rotationSpeed.z) > 0.0001f;
    }

    inline bool finiteVec(Vec3 value) {
        return std::isfinite(value.x) && std::isfinite(value.y) &&
               std::isfinite(value.z);
    }

    inline Vec3 absVec(Vec3 value) {
        return {std::abs(value.x), std::abs(value.y), std::abs(value.z)};
    }

    inline Vec3 estimateLocalHalfExtent(MeshType mesh) {
        switch (mesh) {
        case MeshType::Floor: return {12.0f, 0.02f, 12.0f};
        case MeshType::Sphere: return {0.5f, 0.5f, 0.5f};
        case MeshType::Cylinder: return {0.5f, 0.5f, 0.5f};
        case MeshType::Cube: return {0.5f, 0.5f, 0.5f};
        case MeshType::Imported: return {1.0f, 1.0f, 1.0f};
        default: return {0.5f, 0.5f, 0.5f};
        }
    }

    inline Bounds boundsOf(const Scene& scene, std::size_t index) {
        const SceneObject& object = scene.getObjects()[index];
        const Vec3 half = estimateLocalHalfExtent(object.mesh);
        const Mat4 world = scene.worldMatrix(index);
        // Transform the local box by the full world basis. Column lengths alone
        // under-estimate bounds when rotated children inherit non-uniform scale.
        const Vec3 extent{
            std::abs(world.values[0]) * half.x + std::abs(world.values[4]) * half.y +
                std::abs(world.values[8]) * half.z,
            std::abs(world.values[1]) * half.x + std::abs(world.values[5]) * half.y +
                std::abs(world.values[9]) * half.z,
            std::abs(world.values[2]) * half.x + std::abs(world.values[6]) * half.y +
                std::abs(world.values[10]) * half.z
        };
        const Vec3 p = scene.worldPosition(index);
        return {{p.x - extent.x, p.y - extent.y, p.z - extent.z},
                {p.x + extent.x, p.y + extent.y, p.z + extent.z}, true};
    }

    inline Bounds sceneBounds(const Scene& scene) {
        Bounds result;
        for (std::size_t index = 0; index < scene.getObjects().size(); ++index) {
            const Bounds item = boundsOf(scene, index);
            if (!item.valid) continue;
            if (!result.valid) {
                result = item;
                continue;
            }
            result.minimum.x = std::min(result.minimum.x, item.minimum.x);
            result.minimum.y = std::min(result.minimum.y, item.minimum.y);
            result.minimum.z = std::min(result.minimum.z, item.minimum.z);
            result.maximum.x = std::max(result.maximum.x, item.maximum.x);
            result.maximum.y = std::max(result.maximum.y, item.maximum.y);
            result.maximum.z = std::max(result.maximum.z, item.maximum.z);
        }
        return result;
    }

    inline bool objectHasValidTransform(const SceneObject& object) {
        const Transform& t = object.transform;
        return finiteVec(t.position) && finiteVec(t.rotation) &&
            finiteVec(t.scale) && finiteVec(object.rotationSpeed) &&
            finiteVec(object.velocity) &&
            !(object.mesh == MeshType::Floor && object.physicsEnabled) &&
            t.scale.x > 0.0f && t.scale.y > 0.0f && t.scale.z > 0.0f;
    }

    inline std::vector<std::string> validateScene(const Scene& scene) {
        std::vector<std::string> issues;
        const auto& objects = scene.getObjects();
        if (objects.empty()) {
            issues.emplace_back("Scene contains no objects.");
            return issues;
        }
        if (objects.front().mesh != MeshType::Floor)
            issues.emplace_back("Object zero should be the protected floor.");
        if (scene.getObjectCount() > 10000)
            issues.emplace_back("Scene exceeds the supported 10000 object limit.");
        if (scene.getSelectedIndex() >= scene.getObjectCount())
            issues.emplace_back("Selection index is outside the object list.");
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const SceneObject& object = objects[i];
            if (!objectHasValidTransform(object)) {
                issues.push_back("Object #" + std::to_string(i) +
                    " has an invalid transform, velocity, or rotation speed.");
            }
            if (object.collisionLayer == 0 ||
                (object.collisionLayer & (object.collisionLayer - 1u)) != 0)
                issues.push_back("Object #" + std::to_string(i) +
                    " has an invalid collision layer; exactly one bit must be set.");
            if (!std::isfinite(object.mass) || object.mass < 0.05f || object.mass > 1000.0f ||
                !std::isfinite(object.restitution) || object.restitution < 0.0f ||
                object.restitution > 1.0f ||
                !std::isfinite(object.friction) || object.friction < 0.0f ||
                object.friction > 1.0f ||
                !std::isfinite(object.gravityScale) || object.gravityScale < 0.0f ||
                object.gravityScale > 4.0f)
                issues.push_back("Object #" + std::to_string(i) +
                    " has invalid mass, restitution, friction, or gravity scale.");
            if (object.materialColor >= 8u ||
                !std::isfinite(object.roughness) || object.roughness < 0.05f ||
                object.roughness > 1.0f ||
                !std::isfinite(object.metallic) || object.metallic < 0.0f ||
                object.metallic > 1.0f)
                issues.push_back("Object #" + std::to_string(i) +
                    " has invalid material colour, roughness, or metallic values.");
            if (object.mesh == MeshType::Floor && i != 0)
                issues.push_back("Floor mesh found at non-protected index #" +
                    std::to_string(i) + ".");
            if (object.physicsEnabled && scene.hasChildren(i))
                issues.push_back("Dynamic object #" + std::to_string(i) +
                    " has children; detach them before enabling independent physics.");
            if (object.mesh == MeshType::Imported &&
                !Scene::isSafeImportedAssetPath(object.assetPath))
                issues.push_back("Imported object #" + std::to_string(i) +
                    " has an unsafe or unsupported asset path.");
            if (object.parentIndex >= 0 && object.physicsEnabled)
                issues.push_back("Parented object #" + std::to_string(i) +
                    " has independent physics enabled; unparent it before enabling dynamic physics.");
            if (object.parentIndex >= 0 &&
                static_cast<std::size_t>(object.parentIndex) >= objects.size())
                issues.push_back("Object #" + std::to_string(i) + " has an invalid parent index.");
            if (object.parentIndex == static_cast<int>(i))
                issues.push_back("Object #" + std::to_string(i) + " cannot parent itself.");
            if (object.parentIndex < -1)
                issues.push_back("Object #" + std::to_string(i) + " has an invalid negative parent index.");
            if (object.parentIndex >= 0 &&
                static_cast<std::size_t>(object.parentIndex) < objects.size()) {
                int ancestor = object.parentIndex;
                std::size_t depth = 0;
                while (ancestor >= 0) {
                    if (static_cast<std::size_t>(ancestor) >= objects.size()) {
                        issues.push_back("Object #" + std::to_string(i) +
                            " has an ancestor with an invalid parent index.");
                        break;
                    }
                    if (static_cast<std::size_t>(ancestor) == i) {
                        issues.push_back("Object #" + std::to_string(i) +
                            " is part of a parent cycle.");
                        break;
                    }
                    if (++depth > 256) {
                        issues.push_back("Object #" + std::to_string(i) +
                            " exceeds the maximum hierarchy depth of 256.");
                        break;
                    }
                    ancestor = objects[static_cast<std::size_t>(ancestor)].parentIndex;
                }
            }
            if (object.mesh == MeshType::Imported && !object.assetPath.empty()) {
                std::error_code assetError;
                const bool assetExists = std::filesystem::is_regular_file(
                    std::filesystem::path(object.assetPath), assetError);
                if (assetError || !assetExists)
                    issues.push_back("Imported object #" + std::to_string(i) +
                        " references a missing or inaccessible asset: " + object.assetPath);
            }
            if (object.name.empty())
                issues.push_back("Object #" + std::to_string(i) + " has an empty name.");
            for (std::size_t j = 0; j < i; ++j) {
                if (objects[j].name == object.name) {
                    issues.push_back("Duplicate object name '" + object.name +
                        "' at indices #" + std::to_string(j) + " and #" +
                        std::to_string(i) + ".");
                    break;
                }
            }
        }
        return issues;
    }

    inline std::string vectorString(Vec3 value) {
        std::ostringstream out;
        out << std::fixed << std::setprecision(2)
            << '(' << value.x << ", " << value.y << ", " << value.z << ')';
        return out.str();
    }

    inline std::string objectReport(const SceneObject& object, std::size_t index) {
        std::ostringstream out;
        out << "  #" << std::setw(3) << index << "  "
            << std::left << std::setw(18) << object.name << std::setw(9) << meshName(object.mesh) << std::right
            << " pos=" << vectorString(object.transform.position)
            << " rot=" << vectorString(object.transform.rotation)
            << " scale=" << vectorString(object.transform.scale)
            << " spin=" << (isAnimated(object) ? "on" : "off")
            << " physics=" << (object.physicsEnabled ? "on" : "off")
            << " parent=" << (object.parentIndex >= 0
                ? std::to_string(object.parentIndex) : "root")
            << " layer=" << object.collisionLayer
            << " mask=" << object.collisionMask
            << " mass=" << object.mass
            << " restitution=" << object.restitution
            << " friction=" << object.friction
            << " gravityScale=" << object.gravityScale
            << " material=" << Scene::materialColorName(object.materialColor)
            << " roughness=" << object.roughness
            << " metallic=" << object.metallic << '\n';
        return out.str();
    }


    // Declared here because writeReport is defined before the report builder.
    inline std::string buildReport(const Scene& scene);

    inline bool writeReport(const Scene& scene, const std::string& path) {
        std::ofstream file(path, std::ios::out | std::ios::trunc);
        if (!file) return false;
        file << buildReport(scene);
        file.flush();
        return file.good();
    }

    inline std::string csvEscape(const std::string& value) {
        std::string escaped = "\"";
        for (char character : value) {
            if (character == '"') escaped += "\"\"";
            else escaped += character;
        }
        escaped += '"';
        return escaped;
    }

    inline bool writeObjectCsv(const Scene& scene, const std::string& path) {
        std::ofstream file(path, std::ios::out | std::ios::trunc);
        if (!file) return false;
        file << "index,name,mesh,selected,pos_x,pos_y,pos_z,rot_x,rot_y,rot_z,"
                "scale_x,scale_y,scale_z,spin_x,spin_y,spin_z,animated,physics_enabled,visible,parent,collision_layer,collision_mask,mass,restitution,friction,gravity_scale,material_colour,roughness,metallic\n";
        file << std::fixed << std::setprecision(6);
        const auto& objects = scene.getObjects();
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const SceneObject& object = objects[i];
            file << i << ',' << csvEscape(object.name) << ',' << csvEscape(meshName(object.mesh)) << ','
                 << (i == scene.getSelectedIndex() ? "true" : "false") << ','
                 << object.transform.position.x << ','
                 << object.transform.position.y << ','
                 << object.transform.position.z << ','
                 << object.transform.rotation.x << ','
                 << object.transform.rotation.y << ','
                 << object.transform.rotation.z << ','
                 << object.transform.scale.x << ','
                 << object.transform.scale.y << ','
                 << object.transform.scale.z << ','
                 << object.rotationSpeed.x << ','
                 << object.rotationSpeed.y << ','
                 << object.rotationSpeed.z << ','
                 << (isAnimated(object) ? "true" : "false") << ','
                 << (object.physicsEnabled ? "true" : "false") << ','
                 << (object.visible ? "true" : "false") << ','
                 << object.parentIndex << ','
                 << object.collisionLayer << ','
                 << object.collisionMask << ','
                 << object.mass << ','
                 << object.restitution << ','
                 << object.friction << ','
                 << object.gravityScale << ','
                 << csvEscape(Scene::materialColorName(object.materialColor)) << ','
                 << object.roughness << ','
                 << object.metallic << '\n';
        }
        file.flush();
        return file.good();
    }

    inline std::vector<std::size_t> findLargeObjects(const Scene& scene, float threshold) {
        std::vector<std::size_t> results;
        const float safeThreshold = std::max(threshold, 0.0f);
        const auto& objects = scene.getObjects();
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const Vec3 scale = absVec(scene.worldScale(i));
            if (std::max({scale.x, scale.y, scale.z}) >= safeThreshold)
                results.push_back(i);
        }
        return results;
    }

    inline std::vector<std::size_t> findObjectsFarFromOrigin(const Scene& scene, float radius) {
        std::vector<std::size_t> results;
        const float safeRadius = std::max(radius, 0.0f);
        const float radiusSquared = safeRadius * safeRadius;
        const auto& objects = scene.getObjects();
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const Vec3 p = scene.worldPosition(i);
            if (p.x * p.x + p.y * p.y + p.z * p.z > radiusSquared)
                results.push_back(i);
        }
        return results;
    }

    inline std::string qualitySummary(const Scene& scene) {
        const auto issues = validateScene(scene);
        const auto large = findLargeObjects(scene, 3.0f);
        const auto distant = findObjectsFarFromOrigin(scene, 100.0f);
        std::ostringstream out;
        out << "Scene quality checks:\n";
        out << "  Structural issues: " << issues.size() << '\n';
        out << "  Objects scaled to 3x or more: " << large.size() << '\n';
        out << "  Objects over 100 units from origin: " << distant.size() << '\n';
        if (!large.empty()) {
            out << "  Large object indices:";
            for (std::size_t index : large) out << ' ' << index;
            out << '\n';
        }
        if (!distant.empty()) {
            out << "  Distant object indices:";
            for (std::size_t index : distant) out << ' ' << index;
            out << '\n';
        }
        return out.str();
    }

    inline std::string buildReport(const Scene& scene) {
        std::ostringstream out;
        const Bounds bounds = sceneBounds(scene);
        std::size_t cubes = 0, spheres = 0, cylinders = 0, floors = 0, imported = 0, animated = 0;
        for (const SceneObject& object : scene.getObjects()) {
            switch (object.mesh) {
            case MeshType::Cube: ++cubes; break;
            case MeshType::Sphere: ++spheres; break;
            case MeshType::Cylinder: ++cylinders; break;
            case MeshType::Floor: ++floors; break;
            case MeshType::Imported: ++imported; break;
            }
            if (isAnimated(object)) ++animated;
        }

        out << "\n========== ORION SCENE REPORT ==========\n"
            << "Objects: " << scene.getObjectCount()
            << " | Selected: #" << scene.getSelectedIndex() << '\n'
            << "Animation: " << (scene.isAnimationEnabled() ? "running" : "paused") << '\n'
            << "Mesh inventory: " << cubes << " cubes, " << spheres << " spheres, "
            << cylinders << " cylinders, " << floors << " floors, "
            << imported << " imported meshes\n"
            << "Objects with spin: " << animated << '\n'
            << "Physics broadphase candidates: " << scene.getPhysicsBroadphaseCandidates() << '\n'
            << "Physics narrow-phase tests: " << scene.getPhysicsNarrowPhaseTests() << '\n'
            << "Resolved collision overlaps: " << scene.getPhysicsResolvedCollisions() << '\n';
        if (bounds.valid) {
            out << "Estimated world bounds: " << vectorString(bounds.minimum)
                << " to " << vectorString(bounds.maximum) << '\n'
                << "Approximate dimensions: " << vectorString(bounds.size()) << '\n';
        }

        out << "\n-- Object list --\n";
        for (std::size_t i = 0; i < scene.getObjects().size(); ++i)
            out << objectReport(scene.getObjects()[i], i);

        out << qualitySummary(scene);
        const std::vector<std::string> issues = validateScene(scene);
        out << "\n-- Validation --\n";
        if (issues.empty()) out << "No scene data issues detected.\n";
        else for (const std::string& issue : issues) out << "[!] " << issue << '\n';
        out << "========================================\n";
        return out.str();
    }
}
