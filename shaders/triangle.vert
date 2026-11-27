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
layout(location = 3) out vec4 materialProperties;
layout(location = 4) out vec3 viewDirection;

void main() {
    vec4 worldPosition4 = transform.model * vec4(inPosition, 1.0);
    gl_Position = transform.mvp * vec4(inPosition, 1.0);
    vertexColor = inColor;
    worldNormal = normalize(transpose(inverse(mat3(transform.model))) * inNormal);
    worldPosition = worldPosition4.xyz;

    // The model matrix's otherwise-unused homogeneous row carries compact
    // per-object material bits and the view direction.
    uint packedMaterial = floatBitsToUint(transform.model[3][3]) & 0x007FFFFFu;
    float paletteIndex = float(packedMaterial & 0x7u);
    float roughness = float((packedMaterial >> 3u) & 0xFFu) / 255.0;
    float metallic = float((packedMaterial >> 11u) & 0xFFu) / 255.0;
    float isFloor = float((packedMaterial >> 19u) & 0x1u);
    materialProperties = vec4(paletteIndex, roughness, metallic, isFloor);
    viewDirection = normalize(-vec3(
        transform.model[0][3], transform.model[1][3], transform.model[2][3]));
}
