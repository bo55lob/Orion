#version 450

// A vertex buffer is unnecessary for this first test: Vulkan supplies the
// vertex index, and the shader generates a full-screen-space triangle.
const vec2 POSITIONS[3] = vec2[](
    vec2(0.0, -0.65),
    vec2(0.65, 0.55),
    vec2(-0.65, 0.55)
);

void main() {
    gl_Position = vec4(POSITIONS[gl_VertexIndex], 0.0, 1.0);
}
