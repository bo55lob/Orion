#pragma once

// Vertex format shared by CPU-side mesh data and the Vulkan pipeline.
struct Vertex {
    float position[2];
    float color[3];
};
