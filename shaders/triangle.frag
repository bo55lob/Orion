#version 450

layout(location = 0) in vec3 vertexColor;
layout(location = 1) in vec3 worldNormal;
layout(location = 2) in vec3 worldPosition;
layout(location = 0) out vec4 outColor;

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 lightDirection = normalize(vec3(-0.45, 0.85, 0.55));
    float diffuse = max(dot(normal, lightDirection), 0.0);
    float ambient = 0.22;
    vec3 litColor = vertexColor * (ambient + diffuse * 0.78);

    // The floor has a distinctive dark teal albedo. Shade a world-space grid
    // onto it so the grid remains stable while the camera moves.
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
    }

    outColor = vec4(litColor, 1.0);
}
