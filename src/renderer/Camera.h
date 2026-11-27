#pragma once

#include <algorithm>
#include <cmath>

#include "renderer/Math.h"

// First-person camera. Angles are in radians; yaw 0 faces down -Z.
class Camera {
public:
    Vec3 position{4.4f, 3.0f, 6.0f};
    float yaw = -2.508f;
    float pitch = -0.343f;
    float movementSpeed = 4.0f;
    float mouseSensitivity = 0.0025f;

    Vec3 forward() const {
        const float cosPitch = std::cos(pitch);
        return normalize({
            std::cos(yaw) * cosPitch,
            std::sin(pitch),
            std::sin(yaw) * cosPitch
        });
    }

    Vec3 right() const {
        const Vec3 f = forward();
        return normalize({-f.z, 0.0f, f.x});
    }

    void rotateFromMouse(int deltaX, int deltaY) {
        yaw += static_cast<float>(deltaX) * mouseSensitivity;
        pitch -= static_cast<float>(deltaY) * mouseSensitivity;
        constexpr float maxPitch = 1.55334306f;
        pitch = std::clamp(pitch, -maxPitch, maxPitch);
    }

    void focusOn(Vec3 target, float distance = 5.0f) {
        const Vec3 direction = forward();
        position = {
            target.x - direction.x * distance,
            target.y - direction.y * distance,
            target.z - direction.z * distance
        };
    }

    void move(Vec3 direction, float deltaSeconds) {
        position.x += direction.x * movementSpeed * deltaSeconds;
        position.y += direction.y * movementSpeed * deltaSeconds;
        position.z += direction.z * movementSpeed * deltaSeconds;
    }

    Mat4 viewMatrix() const {
        const Vec3 f = forward();
        return Mat4::lookAt(position,
            {position.x + f.x, position.y + f.y, position.z + f.z},
            {0.0f, 1.0f, 0.0f});
    }

private:
    static Vec3 normalize(Vec3 value) {
        const float length = std::sqrt(value.x * value.x +
            value.y * value.y + value.z * value.z);
        if (length <= 0.000001f) return {0.0f, 0.0f, 0.0f};
        return {value.x / length, value.y / length, value.z / length};
    }
};
