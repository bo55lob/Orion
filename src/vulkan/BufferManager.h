#pragma once

#include <cstdint>
#include <vulkan/vulkan.h>

#include "renderer/Vertex.h"
#include <vector>

class BufferManager {
public:
    bool initialize(VkPhysicalDevice physicalDevice, VkDevice device,
        VkQueue graphicsQueue, uint32_t graphicsQueueFamilyIndex);
    bool createCubeBuffers();
    bool createFloorBuffers();
    bool createSphereBuffers();
    bool createCylinderBuffers();
    bool createImportedBuffers(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices, uint32_t& assetIndex);
    VkBuffer getImportedVertexBuffer(uint32_t assetIndex) const;
    VkBuffer getImportedIndexBuffer(uint32_t assetIndex) const;
    uint32_t getImportedIndexCount(uint32_t assetIndex) const;
    VkBuffer getVertexBuffer() const;
    VkBuffer getIndexBuffer() const;
    uint32_t getIndexCount() const;
    VkBuffer getFloorVertexBuffer() const;
    VkBuffer getFloorIndexBuffer() const;
    uint32_t getFloorIndexCount() const;
    VkBuffer getSphereVertexBuffer() const;
    VkBuffer getSphereIndexBuffer() const;
    uint32_t getSphereIndexCount() const;
    VkBuffer getCylinderVertexBuffer() const;
    VkBuffer getCylinderIndexBuffer() const;
    uint32_t getCylinderIndexCount() const;
    void shutdown();

private:
    bool createDeviceLocalBuffer(const void* data, VkDeviceSize size,
        VkBufferUsageFlags usage, VkBuffer& buffer, VkDeviceMemory& memory);
    bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
        VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& memory);
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;

    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamilyIndex = UINT32_MAX;
    VkCommandPool transferCommandPool = VK_NULL_HANDLE;
    VkBuffer vertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
    VkBuffer indexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory = VK_NULL_HANDLE;
    uint32_t indexCount = 0;
    VkBuffer floorVertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory floorVertexMemory = VK_NULL_HANDLE;
    VkBuffer floorIndexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory floorIndexMemory = VK_NULL_HANDLE;
    uint32_t floorIndexCount = 0;
    VkBuffer sphereVertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory sphereVertexMemory = VK_NULL_HANDLE;
    VkBuffer sphereIndexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory sphereIndexMemory = VK_NULL_HANDLE;
    uint32_t sphereIndexCount = 0;
    VkBuffer cylinderVertexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory cylinderVertexMemory = VK_NULL_HANDLE;
    VkBuffer cylinderIndexBuffer = VK_NULL_HANDLE;
    VkDeviceMemory cylinderIndexMemory = VK_NULL_HANDLE;
    uint32_t cylinderIndexCount = 0;
    struct ImportedMeshBuffers {
        VkBuffer vertexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory vertexMemory = VK_NULL_HANDLE;
        VkBuffer indexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory indexMemory = VK_NULL_HANDLE;
        uint32_t indexCount = 0;
    };
    std::vector<ImportedMeshBuffers> importedMeshes;
};
