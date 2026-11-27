#pragma once

#include "renderer/Math.h"

// Per-object transform. Matrices are composed in translation * rotation * scale
// order so object-local geometry is scaled and rotated before world positioning.
struct Transform {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotation{0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Mat4 modelMatrix() const {
        const Mat4 rotationMatrix =
            Mat4::rotationY(rotation.y) *
            Mat4::rotationX(rotation.x) *
            Mat4::rotationZ(rotation.z);
        return Mat4::translation(position) * rotationMatrix * Mat4::scaling(scale);
    }
};
