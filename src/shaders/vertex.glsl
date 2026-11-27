#version 450

layout(location = 0) out vec3 fragPos;

layout(location = 0) in vec3 inPos;

void main() {
    fragPos = inPos;
    gl_Position = vec4(inPos, 1.0);
}