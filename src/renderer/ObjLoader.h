#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <limits>

#include "renderer/Vertex.h"

// Dependency-free Wavefront OBJ reader. Supports positions, normals, polygon
// faces and the v/vt/vn index forms; UVs are ignored by Orion's current vertex format.
struct ObjMeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::string error;
};

class ObjLoader {
public:
    static ObjMeshData load(const std::string& path) {
        ObjMeshData mesh;
        std::ifstream file(path);
        if (!file) {
            mesh.error = "Cannot open OBJ file: " + path;
            return mesh;
        }

        std::vector<std::array<float, 3>> positions;
        std::vector<std::array<float, 3>> normals;
        std::string line;
        size_t lineNumber = 0;

        auto parseIndex = [](const std::string& token, size_t count, int& result) {
            if (token.empty()) return false;
            try {
                size_t used = 0;
                const int raw = std::stoi(token, &used);
                if (used != token.size() || raw == 0) return false;
                const long long resolved = raw > 0 ? static_cast<long long>(raw - 1)
                    : static_cast<long long>(count) + raw;
                if (resolved < 0 || resolved >= static_cast<long long>(count)) return false;
                result = static_cast<int>(resolved);
                return true;
            } catch (...) { return false; }
        };

        struct FaceIndex { int position = -1; int normal = -1; };
        struct VertexKey {
            int position = -1;
            int normal = -1;
            size_t flatFace = 0;
            bool operator==(const VertexKey& other) const noexcept {
                return position == other.position && normal == other.normal &&
                    flatFace == other.flatFace;
            }
        };
        struct VertexKeyHash {
            size_t operator()(const VertexKey& key) const noexcept {
                size_t hash = std::hash<int>{}(key.position);
                hash ^= std::hash<int>{}(key.normal) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                hash ^= std::hash<size_t>{}(key.flatFace) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
                return hash;
            }
        };
        std::unordered_map<VertexKey, uint32_t, VertexKeyHash> vertexLookup;
        size_t triangleSerial = 0;
        constexpr size_t maximumVertices = 3000000;
        constexpr size_t maximumIndices = 9000000;
        constexpr size_t maximumSourceAttributes = 3000000;
        constexpr size_t maximumFaceVertices = 256;
        while (std::getline(file, line)) {
            ++lineNumber;
            std::istringstream stream(line);
            std::string kind;
            stream >> kind;
            if (kind.empty() || kind[0] == '#') continue;
            if (kind == "v") {
                std::array<float, 3> p{};
                if (!(stream >> p[0] >> p[1] >> p[2]) ||
                    !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2])) {
                    mesh.error = "Invalid vertex at line " + std::to_string(lineNumber);
                    return mesh;
                }
                if (positions.size() >= maximumSourceAttributes) {
                    mesh.error = "OBJ exceeds Orion's 3-million source-position limit.";
                    return mesh;
                }
                positions.push_back(p);
            } else if (kind == "vn") {
                std::array<float, 3> n{};
                if (!(stream >> n[0] >> n[1] >> n[2]) ||
                    !std::isfinite(n[0]) || !std::isfinite(n[1]) || !std::isfinite(n[2])) {
                    mesh.error = "Invalid normal at line " + std::to_string(lineNumber);
                    return mesh;
                }
                const double length = std::sqrt(
                    static_cast<double>(n[0]) * n[0] +
                    static_cast<double>(n[1]) * n[1] +
                    static_cast<double>(n[2]) * n[2]);
                if (!std::isfinite(length) || length <= 1e-8) {
                    mesh.error = "Zero-length or invalid normal at line " + std::to_string(lineNumber);
                    return mesh;
                }
                for (float& component : n)
                    component = static_cast<float>(static_cast<double>(component) / length);
                if (normals.size() >= maximumSourceAttributes) {
                    mesh.error = "OBJ exceeds Orion's 3-million source-normal limit.";
                    return mesh;
                }
                normals.push_back(n);
            } else if (kind == "f") {
                std::vector<FaceIndex> face;
                std::string part;
                while (stream >> part) {
                    if (!part.empty() && part[0] == '#') break; // OBJ permits inline face comments.
                    if (face.size() >= maximumFaceVertices) {
                        mesh.error = "OBJ face exceeds Orion's 256-vertex polygon limit at line " +
                            std::to_string(lineNumber);
                        return mesh;
                    }
                    std::string pToken, nToken;
                    const size_t firstSlash = part.find('/');
                    if (firstSlash == std::string::npos) pToken = part;
                    else {
                        pToken = part.substr(0, firstSlash);
                        const size_t secondSlash = part.find('/', firstSlash + 1);
                        if (secondSlash != std::string::npos) nToken = part.substr(secondSlash + 1);
                    }
                    FaceIndex index;
                    if (!parseIndex(pToken, positions.size(), index.position) ||
                        (!nToken.empty() && !parseIndex(nToken, normals.size(), index.normal))) {
                        mesh.error = "Invalid face index at line " + std::to_string(lineNumber);
                        return mesh;
                    }
                    face.push_back(index);
                }
                if (face.size() < 3) {
                    mesh.error = "Face has fewer than three vertices at line " + std::to_string(lineNumber);
                    return mesh;
                }

                // Ear clipping handles concave polygons without the overlapping
                // triangles produced by a simple fan. Project onto the dominant
                // plane of the polygon's Newell normal to preserve its winding.
                double polygonNormal[3]{};
                for (size_t i = 0; i < face.size(); ++i) {
                    const auto& current = positions[face[i].position];
                    const auto& next = positions[face[(i + 1) % face.size()].position];
                    polygonNormal[0] += (static_cast<double>(current[1]) - next[1]) *
                        (static_cast<double>(current[2]) + next[2]);
                    polygonNormal[1] += (static_cast<double>(current[2]) - next[2]) *
                        (static_cast<double>(current[0]) + next[0]);
                    polygonNormal[2] += (static_cast<double>(current[0]) - next[0]) *
                        (static_cast<double>(current[1]) + next[1]);
                }
                int droppedAxis = 0;
                if (std::abs(polygonNormal[1]) > std::abs(polygonNormal[droppedAxis]))
                    droppedAxis = 1;
                if (std::abs(polygonNormal[2]) > std::abs(polygonNormal[droppedAxis]))
                    droppedAxis = 2;
                if (!std::isfinite(polygonNormal[droppedAxis]) ||
                    std::abs(polygonNormal[droppedAxis]) <= std::numeric_limits<double>::min()) {
                    mesh.error = "Degenerate polygon at line " + std::to_string(lineNumber);
                    return mesh;
                }

                auto project = [&](const FaceIndex& index) {
                    const auto& p = positions[index.position];
                    if (droppedAxis == 0) return std::array<double, 2>{p[1], p[2]};
                    if (droppedAxis == 1) return std::array<double, 2>{p[0], p[2]};
                    return std::array<double, 2>{p[0], p[1]};
                };
                std::vector<std::array<double, 2>> projected;
                projected.reserve(face.size());
                double minU = std::numeric_limits<double>::max();
                double minV = std::numeric_limits<double>::max();
                double maxU = std::numeric_limits<double>::lowest();
                double maxV = std::numeric_limits<double>::lowest();
                for (const FaceIndex& index : face) {
                    const auto point = project(index);
                    projected.push_back(point);
                    minU = std::min(minU, point[0]);
                    minV = std::min(minV, point[1]);
                    maxU = std::max(maxU, point[0]);
                    maxV = std::max(maxV, point[1]);
                }
                const double projectedExtent = std::max(maxU - minU, maxV - minV);
                const double epsilon = std::max(
                    std::numeric_limits<double>::min() * 1024.0,
                    projectedExtent * projectedExtent * 1e-12);
                auto cross2 = [](const std::array<double, 2>& a,
                                 const std::array<double, 2>& b,
                                 const std::array<double, 2>& c) {
                    return (b[0] - a[0]) * (c[1] - a[1]) -
                        (b[1] - a[1]) * (c[0] - a[0]);
                };
                double signedAreaTwice = 0.0;
                for (size_t i = 0; i < projected.size(); ++i) {
                    const auto& a = projected[i];
                    const auto& b = projected[(i + 1) % projected.size()];
                    signedAreaTwice += a[0] * b[1] - b[0] * a[1];
                }
                if (std::abs(signedAreaTwice) <= epsilon) {
                    mesh.error = "Degenerate or self-collapsed polygon at line " +
                        std::to_string(lineNumber);
                    return mesh;
                }
                const double winding = signedAreaTwice > 0.0 ? 1.0 : -1.0;
                auto pointInTriangle = [&](const std::array<double, 2>& point,
                    const std::array<double, 2>& a, const std::array<double, 2>& b,
                    const std::array<double, 2>& d) {
                    return cross2(a, b, point) * winding >= -epsilon &&
                        cross2(b, d, point) * winding >= -epsilon &&
                        cross2(d, a, point) * winding >= -epsilon;
                };

                std::vector<size_t> remaining(face.size());
                for (size_t i = 0; i < remaining.size(); ++i) remaining[i] = i;
                std::vector<std::array<FaceIndex, 3>> triangles;
                triangles.reserve(face.size() - 2);
                while (remaining.size() > 3) {
                    bool clippedEar = false;
                    for (size_t i = 0; i < remaining.size(); ++i) {
                        const size_t previous = remaining[(i + remaining.size() - 1) % remaining.size()];
                        const size_t current = remaining[i];
                        const size_t next = remaining[(i + 1) % remaining.size()];
                        const auto& a = projected[previous];
                        const auto& b = projected[current];
                        const auto& d = projected[next];
                        if (cross2(a, b, d) * winding <= epsilon) continue;

                        bool containsVertex = false;
                        for (size_t candidate : remaining) {
                            if (candidate == previous || candidate == current || candidate == next)
                                continue;
                            if (pointInTriangle(projected[candidate], a, b, d)) {
                                containsVertex = true;
                                break;
                            }
                        }
                        if (containsVertex) continue;

                        triangles.push_back({face[previous], face[current], face[next]});
                        remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(i));
                        clippedEar = true;
                        break;
                    }
                    if (!clippedEar) {
                        mesh.error = "Could not triangulate polygon (possibly self-intersecting) at line " +
                            std::to_string(lineNumber);
                        return mesh;
                    }
                }
                triangles.push_back({
                    face[remaining[0]], face[remaining[1]], face[remaining[2]]});

                for (const auto& triIndices : triangles) {
                    const size_t currentTriangle = ++triangleSerial;
                    const auto& a = positions[triIndices[0].position];
                    const auto& b = positions[triIndices[1].position];
                    const auto& c = positions[triIndices[2].position];
                    const double ab[3] = {
                        static_cast<double>(b[0]) - a[0],
                        static_cast<double>(b[1]) - a[1],
                        static_cast<double>(b[2]) - a[2]};
                    const double ac[3] = {
                        static_cast<double>(c[0]) - a[0],
                        static_cast<double>(c[1]) - a[1],
                        static_cast<double>(c[2]) - a[2]};
                    const double normalLength[3] = {
                        ab[1] * ac[2] - ab[2] * ac[1],
                        ab[2] * ac[0] - ab[0] * ac[2],
                        ab[0] * ac[1] - ab[1] * ac[0]};
                    const double length = std::sqrt(
                        normalLength[0] * normalLength[0] +
                        normalLength[1] * normalLength[1] +
                        normalLength[2] * normalLength[2]);
                    if (!std::isfinite(length) || length <= epsilon) {
                        mesh.error = "Degenerate or numerically invalid triangle at line " +
                            std::to_string(lineNumber);
                        return mesh;
                    }
                    const float normal[3] = {
                        static_cast<float>(normalLength[0] / length),
                        static_cast<float>(normalLength[1] / length),
                        static_cast<float>(normalLength[2] / length)};
                    for (const FaceIndex& idx : triIndices) {
                        if (mesh.indices.size() >= maximumIndices) {
                            mesh.vertices.clear();
                            mesh.indices.clear();
                            mesh.error = "OBJ exceeds Orion's 3-million-triangle import limit.";
                            return mesh;
                        }
                        const VertexKey key{
                            idx.position, idx.normal,
                            idx.normal >= 0 ? 0 : currentTriangle
                        };
                        const auto existing = vertexLookup.find(key);
                        if (existing != vertexLookup.end()) {
                            mesh.indices.push_back(existing->second);
                            continue;
                        }
                        if (mesh.vertices.size() >= maximumVertices) {
                            mesh.vertices.clear();
                            mesh.indices.clear();
                            mesh.error = "OBJ exceeds Orion's 3-million-vertex import limit.";
                            return mesh;
                        }
                        const auto& p = positions[idx.position];
                        const std::array<float, 3> n = idx.normal >= 0 ? normals[idx.normal] :
                            std::array<float, 3>{normal[0], normal[1], normal[2]};
                        const uint32_t vertexIndex = static_cast<uint32_t>(mesh.vertices.size());
                        mesh.vertices.push_back({{p[0],p[1],p[2]},
                            {0.72f,0.78f,0.88f},{n[0],n[1],n[2]}});
                        vertexLookup.emplace(key, vertexIndex);
                        mesh.indices.push_back(vertexIndex);
                    }
                }
            }
        }
        if (mesh.vertices.empty() || mesh.indices.empty()) {
            mesh.error = "OBJ contains no renderable faces: " + path;
            return mesh;
        }
        if (mesh.vertices.size() > 3000000) {
            mesh.vertices.clear(); mesh.indices.clear();
            mesh.error = "OBJ exceeds Orion's current 3-million-vertex import limit.";
            return mesh;
        }
        // Centre the model and fit its longest dimension to two world units.
        // Only referenced/rendered vertices define the imported model's bounds.
        // Unused OBJ positions must not shrink the visible geometry during normalization.
        double minimum[3] = {
            mesh.vertices[0].position[0], mesh.vertices[0].position[1],
            mesh.vertices[0].position[2]};
        double maximum[3] = {minimum[0], minimum[1], minimum[2]};
        for (const Vertex& vertex : mesh.vertices) for (int axis = 0; axis < 3; ++axis) {
            minimum[axis] = std::min(minimum[axis], static_cast<double>(vertex.position[axis]));
            maximum[axis] = std::max(maximum[axis], static_cast<double>(vertex.position[axis]));
        }
        const double largest = std::max({
            maximum[0] - minimum[0], maximum[1] - minimum[1], maximum[2] - minimum[2]});
        if (!std::isfinite(largest) || largest < 1e-8) {
            mesh.error = "OBJ model has no measurable size.";
            mesh.vertices.clear();
            mesh.indices.clear();
            return mesh;
        }
        const double scale = 2.0 / largest;
        for (Vertex& vertex : mesh.vertices) for (int axis = 0; axis < 3; ++axis) {
            const double centered = static_cast<double>(vertex.position[axis]) -
                (minimum[axis] + maximum[axis]) * 0.5;
            const double normalized = centered * scale;
            if (!std::isfinite(normalized) ||
                std::abs(normalized) > std::numeric_limits<float>::max()) {
                mesh.error = "OBJ normalization produced an invalid vertex.";
                mesh.vertices.clear();
                mesh.indices.clear();
                return mesh;
            }
            vertex.position[axis] = static_cast<float>(normalized);
        }
        return mesh;
    }
};
