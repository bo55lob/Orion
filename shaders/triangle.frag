#version 450

layout(location = 0) in vec3 vertexColor;
layout(location = 1) in vec3 worldNormal;
layout(location = 2) in vec3 worldPosition;
layout(location = 3) in vec4 materialProperties;
layout(location = 4) in vec3 viewDirection;
layout(location = 0) out vec4 outColor;

vec3 materialTint(float paletteIndex) {
    int index = int(clamp(floor(paletteIndex + 0.5), 0.0, 7.0));
    if (index == 1) return vec3(0.95, 0.16, 0.12);
    if (index == 2) return vec3(0.12, 0.78, 0.36);
    if (index == 3) return vec3(0.14, 0.38, 0.95);
    if (index == 4) return vec3(1.00, 0.68, 0.12);
    if (index == 5) return vec3(0.62, 0.25, 0.95);
    if (index == 6) return vec3(0.08, 0.82, 0.86);
    if (index == 7) return vec3(0.22, 0.25, 0.30);
    return vec3(1.0);
}

float checkerPattern(vec2 coordinate, float tileSize) {
    vec2 cell = floor(coordinate / tileSize);
    return mod(cell.x + cell.y, 2.0);
}

void main() {
    vec3 normal = normalize(worldNormal);
    vec3 lightDirection = normalize(vec3(-0.45, 0.85, 0.55));

    bool isFloor = vertexColor.r < 0.23 && vertexColor.g < 0.31 &&
                   vertexColor.b < 0.36 && normal.y > 0.98;
    vec3 litColor;
    if (isFloor) {
        float diffuse = max(dot(normal, lightDirection), 0.0);
        litColor = vertexColor * (0.22 + diffuse * 0.78);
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
        vec3 albedo = vertexColor * materialTint(materialProperties.x);
        float roughness = clamp(materialProperties.y, 0.05, 1.0);
        float metallic = clamp(materialProperties.z, 0.0, 1.0);
        float diffuse = max(dot(normal, lightDirection), 0.0);
        vec3 halfwayVector = lightDirection + normalize(viewDirection);
        vec3 halfwayDirection = dot(halfwayVector, halfwayVector) > 0.0001
            ? normalize(halfwayVector) : normal;
        float specularPower = mix(128.0, 4.0, roughness * roughness);
        float specularHighlight = pow(
            max(dot(normal, halfwayDirection), 0.0), specularPower);
        vec3 specularColour = mix(vec3(0.04), albedo, metallic);
        vec3 diffuseColour = albedo * (1.0 - metallic);
        litColor = albedo * (0.22 * (1.0 - metallic)) +
            diffuseColour * diffuse * 0.78 +
            specularColour * specularHighlight * (1.0 - roughness * 0.55);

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
