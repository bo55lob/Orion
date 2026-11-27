#pragma once

// Interleaved vertex data shared by CPU mesh data and the Vulkan pipeline.
struct Vertex {
    float position[3];
    float color[3];
};
