#pragma once

#include <array>
#include <cmath>

// Small column-major matrix helpers. The layout matches GLSL mat4 and Vulkan
// push constants, avoiding a third-party math dependency for the first 3D scene.
struct Vec3 {
    float x;
    float y;
    float z;
};

struct Mat4 {
    std::array<float, 16> values{};

    static Mat4 identity() {
        Mat4 result{};
        result.values[0] = result.values[5] = result.values[10] = result.values[15] = 1.0f;
        return result;
    }

    static Mat4 translation(Vec3 offset) {
        Mat4 result = identity();
        result.values[12] = offset.x;
        result.values[13] = offset.y;
        result.values[14] = offset.z;
        return result;
    }

    static Mat4 scaling(Vec3 scale) {
        Mat4 result{};
        result.values[0] = scale.x;
        result.values[5] = scale.y;
        result.values[10] = scale.z;
        result.values[15] = 1.0f;
        return result;
    }

    static Mat4 rotationX(float angle) {
        Mat4 result = identity();
        const float c = std::cos(angle), s = std::sin(angle);
        result.values[5] = c;
        result.values[6] = s;
        result.values[9] = -s;
        result.values[10] = c;
        return result;
    }

    static Mat4 rotationY(float angle) {
        Mat4 result = identity();
        const float c = std::cos(angle), s = std::sin(angle);
        result.values[0] = c;
        result.values[2] = -s;
        result.values[8] = s;
        result.values[10] = c;
        return result;
    }

    static Mat4 rotationZ(float angle) {
        Mat4 result = identity();
        const float c = std::cos(angle), s = std::sin(angle);
        result.values[0] = c;
        result.values[1] = s;
        result.values[4] = -s;
        result.values[5] = c;
        return result;
    }

    static Mat4 perspective(float verticalFovRadians, float aspect, float nearPlane, float farPlane) {
        Mat4 result{};
        const float tanHalfFov = std::tan(verticalFovRadians * 0.5f);
        result.values[0] = 1.0f / (aspect * tanHalfFov);
        // Vulkan's positive-height viewport has a downward screen Y axis.
        result.values[5] = -1.0f / tanHalfFov;
        result.values[10] = farPlane / (nearPlane - farPlane);
        result.values[11] = -1.0f;
        result.values[14] = (farPlane * nearPlane) / (nearPlane - farPlane);
        return result;
    }

    static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
        const Vec3 forward = normalize({target.x - eye.x, target.y - eye.y, target.z - eye.z});
        const Vec3 side = normalize(cross(forward, up));
        const Vec3 correctedUp = cross(side, forward);
        Mat4 result = identity();

        result.values[0] = side.x;
        result.values[4] = side.y;
        result.values[8] = side.z;
        result.values[12] = -dot(side, eye);
        result.values[1] = correctedUp.x;
        result.values[5] = correctedUp.y;
        result.values[9] = correctedUp.z;
        result.values[13] = -dot(correctedUp, eye);
        result.values[2] = -forward.x;
        result.values[6] = -forward.y;
        result.values[10] = -forward.z;
        result.values[14] = dot(forward, eye);
        return result;
    }

    friend Mat4 operator*(const Mat4& a, const Mat4& b) {
        Mat4 result{};
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                for (int k = 0; k < 4; ++k) {
                    result.values[column * 4 + row] +=
                        a.values[k * 4 + row] * b.values[column * 4 + k];
                }
            }
        }
        return result;
    }

private:
    static float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    static Vec3 cross(Vec3 a, Vec3 b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }

    static Vec3 normalize(Vec3 v) {
        const float length = std::sqrt(dot(v, v));
        if (length <= 0.000001f) return {0.0f, 0.0f, 0.0f};
        return {v.x / length, v.y / length, v.z / length};
    }
};
