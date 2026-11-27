#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "renderer/Transform.h"

// Lightweight CPU-side scene representation. Rendering resources remain owned
// by the renderer, keeping scene data independent of Vulkan handles.
enum class MeshType { Cube, Floor, Sphere, Cylinder };

struct SceneObject {
    MeshType mesh = MeshType::Cube;
    Transform transform;
    Vec3 rotationSpeed{0.0f, 0.0f, 0.0f};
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
    }

    void setAnimationEnabled(bool enabled) { animationEnabled = enabled; }

    bool isAnimationEnabled() const { return animationEnabled; }

    void addObject(MeshType mesh, Vec3 position) {
        Transform transform;
        transform.position = position;
        transform.scale = mesh == MeshType::Cube
            ? Vec3{0.7f, 0.7f, 0.7f}
            : Vec3{1.0f, 1.0f, 1.0f};
        Vec3 rotationSpeed{0.0f, 0.0f, 0.0f};
        if (mesh == MeshType::Cube) rotationSpeed = {0.35f, 0.6f, 0.2f};
        else if (mesh == MeshType::Sphere) rotationSpeed = {0.0f, 0.45f, 0.0f};
        else if (mesh == MeshType::Cylinder) rotationSpeed = {0.0f, 0.55f, 0.0f};
        objects.push_back({mesh, transform, rotationSpeed});
    }

    bool removeLastObject() {
        if (objects.size() <= 1) return false; // Keep the floor.
        objects.pop_back();
        return true;
    }

    size_t getObjectCount() const { return objects.size(); }

    void update(float deltaSeconds) {
        if (!animationEnabled) return;
        for (SceneObject& object : objects) {
            object.transform.rotation.x += object.rotationSpeed.x * deltaSeconds;
            object.transform.rotation.y += object.rotationSpeed.y * deltaSeconds;
            object.transform.rotation.z += object.rotationSpeed.z * deltaSeconds;
        }
    }

    const std::vector<SceneObject>& getObjects() const { return objects; }

private:
    std::vector<SceneObject> objects;
    bool animationEnabled = true;
};
