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
layout(location = 2) out vec3 worldPosition;

void main() {
    vec4 worldPosition4 = transform.model * vec4(inPosition, 1.0);
    gl_Position = transform.mvp * vec4(inPosition, 1.0);
    vertexColor = inColor;
    worldNormal = normalize(transpose(inverse(mat3(transform.model))) * inNormal);
    worldPosition = worldPosition4.xyz;
}
