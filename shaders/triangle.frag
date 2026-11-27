#version 450

layout(location = 0) in vec3 vertexColor;
layout(location = 1) in vec3 worldNormal;
layout(location = 2) in vec3 worldPosition;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform MaterialPushConstants {
    vec4 tint;
} material;

float checkerPattern(vec2 coordinate, float tileSize) {
    vec2 cell = floor(coordinate / tileSize);
    return mod(cell.x + cell.y, 2.0);
}

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 lightDirection = normalize(vec3(-0.45, 0.85, 0.55));
    float diffuse = max(dot(normal, lightDirection), 0.0);
    float ambient = 0.22;
    vec3 baseColor = vertexColor * material.tint.rgb;
    vec3 litColor = baseColor * (ambient + diffuse * 0.78);

    bool isFloor = vertexColor.r < 0.23 && vertexColor.g < 0.31 &&
                   vertexColor.b < 0.36 && normal.y > 0.98;
    if (isFloor) {
        vec2 gridCoordinate = worldPosition.xz;
        vec2 derivative = max(fwidth(gridCoordinate), vec2(0.0001));
        vec2 gridDistance = abs(fract(gridCoordinate - 0.5) - 0.5) / derivative;
        float minorLine = 1.0 - smoothstep(0.65, 1.45, min(gridDistance.x, gridDistance.y));

        vec2 majorCoordinate = gridCoordinate / 4.0;
        vec2 majorDerivative = max(fwidth(majorCoordinate), vec2(0.0001));
        vec2 majorDistance = abs(fract(majorCoordinate - 0.5) - 0.5) / majorDerivative;
        float majorLine = 1.0 - smoothstep(0.65, 1.45, min(majorDistance.x, majorDistance.y));

        litColor = mix(litColor, vec3(0.30, 0.43, 0.48), minorLine * 0.42);
        litColor = mix(litColor, vec3(0.43, 0.57, 0.61), majorLine * 0.62);
    } else {
        // Triplanar-style procedural checkers: project onto the two axes
        // perpendicular to the face normal so the pattern follows each face.
        vec3 blendWeights = pow(abs(normal), vec3(8.0));
        blendWeights /= max(blendWeights.x + blendWeights.y + blendWeights.z, 0.0001);
        float checkX = checkerPattern(worldPosition.yz, 0.28);
        float checkY = checkerPattern(worldPosition.xz, 0.28);
        float checkZ = checkerPattern(worldPosition.xy, 0.28);
        float checker = dot(vec3(checkX, checkY, checkZ), blendWeights);
        float pattern = mix(0.84, 1.08, checker);
        litColor *= pattern;
    }

    outColor = vec4(litColor, 1.0);
}
