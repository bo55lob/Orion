#pragma once

// Interleaved position, albedo colour, and face normal for lit 3D meshes.
struct Vertex {
    float position[3];
    float color[3];
    float normal[3];
};
