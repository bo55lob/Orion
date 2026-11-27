#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec3 inNormal;

layout(push_constant) uniform TransformPushConstants {
    mat4 mvp;
    mat4 model;
} transform;

layout(location = 0) out vec3 vertexColor;
layout(location = 1) out vec3 worldNormal;

void main() {
    gl_Position = transform.mvp * vec4(inPosition, 1.0);
    vertexColor = inColor;
    worldNormal = normalize(mat3(transform.model) * inNormal);
}
