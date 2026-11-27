#version 450

layout(location = 0) in vec3 vertexColor;
layout(location = 1) in vec3 worldNormal;
layout(location = 0) out vec4 outColor;

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 lightDirection = normalize(vec3(-0.45, 0.85, 0.55));
    float diffuse = max(dot(normal, lightDirection), 0.0);
    float ambient = 0.22;
    vec3 litColor = vertexColor * (ambient + diffuse * 0.78);
    outColor = vec4(litColor, 1.0);
}
