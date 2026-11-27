#include "vulkan/BufferManager.h"

#include <array>
#include <cstring>
#include <iostream>
#include <limits>

bool BufferManager::initialize(VkPhysicalDevice selectedPhysicalDevice,
    VkDevice logicalDevice, VkQueue queue, uint32_t queueFamilyIndex) {
    if (selectedPhysicalDevice == VK_NULL_HANDLE || logicalDevice == VK_NULL_HANDLE ||
        queue == VK_NULL_HANDLE || queueFamilyIndex == UINT32_MAX) {
        std::cerr << "BufferManager requires a physical device, logical device, graphics queue, and queue family.\n";
        return false;
    }

    physicalDevice = selectedPhysicalDevice;
    device = logicalDevice;
    graphicsQueue = queue;
    graphicsQueueFamilyIndex = queueFamilyIndex;

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = graphicsQueueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT |
        VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    const VkResult result = vkCreateCommandPool(device, &poolInfo, nullptr, &transferCommandPool);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create buffer upload command pool: " << result << '\n';
        transferCommandPool = VK_NULL_HANDLE;
        device = VK_NULL_HANDLE;
        physicalDevice = VK_NULL_HANDLE;
        graphicsQueue = VK_NULL_HANDLE;
        graphicsQueueFamilyIndex = UINT32_MAX;
        return false;
    }
    return true;
}

uint32_t BufferManager::findMemoryType(uint32_t typeFilter,
    VkMemoryPropertyFlags properties) const {
    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
    for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) != 0 &&
            (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    return UINT32_MAX;
}

bool BufferManager::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
    VkMemoryPropertyFlags properties, VkBuffer& buffer, VkDeviceMemory& memory) {
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkResult result = vkCreateBuffer(device, &bufferInfo, nullptr, &buffer);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateBuffer failed: " << result << '\n';
        buffer = VK_NULL_HANDLE;
        return false;
    }

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, buffer, &requirements);
    const uint32_t memoryType = findMemoryType(requirements.memoryTypeBits, properties);
    if (memoryType == UINT32_MAX) {
        std::cerr << "No Vulkan memory type satisfies the requested buffer properties.\n";
        vkDestroyBuffer(device, buffer, nullptr);
        buffer = VK_NULL_HANDLE;
        return false;
    }

    VkMemoryAllocateInfo allocationInfo{};
    allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocationInfo.allocationSize = requirements.size;
    allocationInfo.memoryTypeIndex = memoryType;
    result = vkAllocateMemory(device, &allocationInfo, nullptr, &memory);
    if (result != VK_SUCCESS) {
        std::cerr << "vkAllocateMemory for buffer failed: " << result << '\n';
        vkDestroyBuffer(device, buffer, nullptr);
        buffer = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
        return false;
    }

    result = vkBindBufferMemory(device, buffer, memory, 0);
    if (result != VK_SUCCESS) {
        std::cerr << "vkBindBufferMemory failed: " << result << '\n';
        vkFreeMemory(device, memory, nullptr);
        vkDestroyBuffer(device, buffer, nullptr);
        buffer = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

bool BufferManager::createDeviceLocalBuffer(const void* data, VkDeviceSize size,
    VkBufferUsageFlags usage, VkBuffer& buffer, VkDeviceMemory& memory) {
    if (data == nullptr || size == 0 || transferCommandPool == VK_NULL_HANDLE) {
        std::cerr << "Invalid data or upload state for device-local buffer.\n";
        return false;
    }

    VkBuffer stagingBuffer = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    if (!createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            stagingBuffer, stagingMemory)) {
        return false;
    }

    void* mapped = nullptr;
    VkResult result = vkMapMemory(device, stagingMemory, 0, size, 0, &mapped);
    if (result != VK_SUCCESS) {
        std::cerr << "vkMapMemory for staging buffer failed: " << result << '\n';
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        return false;
    }
    std::memcpy(mapped, data, static_cast<size_t>(size));
    vkUnmapMemory(device, stagingMemory);

    if (!createBuffer(size, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, buffer, memory)) {
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        return false;
    }

    VkCommandBufferAllocateInfo allocationInfo{};
    allocationInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocationInfo.commandPool = transferCommandPool;
    allocationInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocationInfo.commandBufferCount = 1;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    result = vkAllocateCommandBuffers(device, &allocationInfo, &commandBuffer);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to allocate buffer upload command buffer: " << result << '\n';
        vkDestroyBuffer(device, buffer, nullptr);
        vkFreeMemory(device, memory, nullptr);
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        buffer = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
        return false;
    }

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
    if (result == VK_SUCCESS) {
        VkBufferCopy copyRegion{};
        copyRegion.size = size;
        vkCmdCopyBuffer(commandBuffer, stagingBuffer, buffer, 1, &copyRegion);
        result = vkEndCommandBuffer(commandBuffer);
    }

    if (result == VK_SUCCESS) {
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        result = vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
        if (result == VK_SUCCESS) result = vkQueueWaitIdle(graphicsQueue);
    }

    vkFreeCommandBuffers(device, transferCommandPool, 1, &commandBuffer);
    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);

    if (result != VK_SUCCESS) {
        std::cerr << "GPU buffer upload failed: " << result << '\n';
        vkDestroyBuffer(device, buffer, nullptr);
        vkFreeMemory(device, memory, nullptr);
        buffer = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

bool BufferManager::createCubeBuffers() {
    if (device == VK_NULL_HANDLE || vertexBuffer != VK_NULL_HANDLE || indexBuffer != VK_NULL_HANDLE) {
        std::cerr << "BufferManager is not ready for cube buffer creation.\\n";
        return false;
    }

    // Four independent vertices per face preserve hard edges in the normals.
    constexpr std::array<Vertex, 24> vertices{{
        // Back (-Z)
        {{-0.5f,-0.5f,-0.5f},{0.95f,0.30f,0.22f},{0,0,-1}},
        {{ 0.5f,-0.5f,-0.5f},{0.95f,0.30f,0.22f},{0,0,-1}},
        {{ 0.5f, 0.5f,-0.5f},{0.95f,0.30f,0.22f},{0,0,-1}},
        {{-0.5f, 0.5f,-0.5f},{0.95f,0.30f,0.22f},{0,0,-1}},
        // Front (+Z)
        {{-0.5f,-0.5f, 0.5f},{0.25f,0.72f,1.00f},{0,0,1}},
        {{ 0.5f,-0.5f, 0.5f},{0.25f,0.72f,1.00f},{0,0,1}},
        {{ 0.5f, 0.5f, 0.5f},{0.25f,0.72f,1.00f},{0,0,1}},
        {{-0.5f, 0.5f, 0.5f},{0.25f,0.72f,1.00f},{0,0,1}},
        // Bottom (-Y)
        {{-0.5f,-0.5f,-0.5f},{0.95f,0.62f,0.20f},{0,-1,0}},
        {{ 0.5f,-0.5f,-0.5f},{0.95f,0.62f,0.20f},{0,-1,0}},
        {{ 0.5f,-0.5f, 0.5f},{0.95f,0.62f,0.20f},{0,-1,0}},
        {{-0.5f,-0.5f, 0.5f},{0.95f,0.62f,0.20f},{0,-1,0}},
        // Top (+Y)
        {{-0.5f, 0.5f,-0.5f},{0.35f,0.95f,0.48f},{0,1,0}},
        {{ 0.5f, 0.5f,-0.5f},{0.35f,0.95f,0.48f},{0,1,0}},
        {{ 0.5f, 0.5f, 0.5f},{0.35f,0.95f,0.48f},{0,1,0}},
        {{-0.5f, 0.5f, 0.5f},{0.35f,0.95f,0.48f},{0,1,0}},
        // Left (-X)
        {{-0.5f,-0.5f,-0.5f},{0.72f,0.35f,0.95f},{-1,0,0}},
        {{-0.5f,-0.5f, 0.5f},{0.72f,0.35f,0.95f},{-1,0,0}},
        {{-0.5f, 0.5f, 0.5f},{0.72f,0.35f,0.95f},{-1,0,0}},
        {{-0.5f, 0.5f,-0.5f},{0.72f,0.35f,0.95f},{-1,0,0}},
        // Right (+X)
        {{ 0.5f,-0.5f,-0.5f},{0.98f,0.82f,0.28f},{1,0,0}},
        {{ 0.5f,-0.5f, 0.5f},{0.98f,0.82f,0.28f},{1,0,0}},
        {{ 0.5f, 0.5f, 0.5f},{0.98f,0.82f,0.28f},{1,0,0}},
        {{ 0.5f, 0.5f,-0.5f},{0.98f,0.82f,0.28f},{1,0,0}}
    }};
    constexpr std::array<uint32_t, 36> indices{{
        0,1,2, 0,2,3,
        4,5,6, 4,6,7,
        8,9,10, 8,10,11,
        12,13,14, 12,14,15,
        16,17,18, 16,18,19,
        20,21,22, 20,22,23
    }};

    if (!createDeviceLocalBuffer(vertices.data(), sizeof(vertices),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertexBuffer, vertexMemory)) {
        return false;
    }
    if (!createDeviceLocalBuffer(indices.data(), sizeof(indices),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT, indexBuffer, indexMemory)) {
        vkDestroyBuffer(device, vertexBuffer, nullptr);
        vkFreeMemory(device, vertexMemory, nullptr);
        vertexBuffer = VK_NULL_HANDLE;
        vertexMemory = VK_NULL_HANDLE;
        return false;
    }
    indexCount = static_cast<uint32_t>(indices.size());
    return true;
}

 
bool BufferManager::createFloorBuffers() {
    if (device == VK_NULL_HANDLE || floorVertexBuffer != VK_NULL_HANDLE ||
        floorIndexBuffer != VK_NULL_HANDLE) {
        std::cerr << "BufferManager is not ready for floor buffer creation.\\n";
        return false;
    }

    constexpr std::array<Vertex, 4> vertices{{
        {{-12.0f, 0.0f, -12.0f}, {0.20f, 0.28f, 0.32f}, {0.0f, 1.0f, 0.0f}},
        {{ 12.0f, 0.0f, -12.0f}, {0.20f, 0.28f, 0.32f}, {0.0f, 1.0f, 0.0f}},
        {{ 12.0f, 0.0f,  12.0f}, {0.20f, 0.28f, 0.32f}, {0.0f, 1.0f, 0.0f}},
        {{-12.0f, 0.0f,  12.0f}, {0.20f, 0.28f, 0.32f}, {0.0f, 1.0f, 0.0f}}
    }};
    constexpr std::array<uint32_t, 6> indices{{0, 2, 1, 0, 3, 2}};

    if (!createDeviceLocalBuffer(vertices.data(), sizeof(vertices),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, floorVertexBuffer, floorVertexMemory)) {
        return false;
    }
    if (!createDeviceLocalBuffer(indices.data(), sizeof(indices),
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT, floorIndexBuffer, floorIndexMemory)) {
        vkDestroyBuffer(device, floorVertexBuffer, nullptr);
        vkFreeMemory(device, floorVertexMemory, nullptr);
        floorVertexBuffer = VK_NULL_HANDLE;
        floorVertexMemory = VK_NULL_HANDLE;
        return false;
    }
    floorIndexCount = static_cast<uint32_t>(indices.size());
    return true;
}

VkBuffer BufferManager::getFloorVertexBuffer() const { return floorVertexBuffer; }
VkBuffer BufferManager::getFloorIndexBuffer() const { return floorIndexBuffer; }
uint32_t BufferManager::getFloorIndexCount() const { return floorIndexCount; }

VkBuffer BufferManager::getVertexBuffer() const { return vertexBuffer; }
VkBuffer BufferManager::getIndexBuffer() const { return indexBuffer; }
uint32_t BufferManager::getIndexCount() const { return indexCount; }

void BufferManager::shutdown() {
    if (device != VK_NULL_HANDLE) {
        if (floorIndexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, floorIndexBuffer, nullptr);
        if (floorIndexMemory != VK_NULL_HANDLE) vkFreeMemory(device, floorIndexMemory, nullptr);
        if (floorVertexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, floorVertexBuffer, nullptr);
        if (floorVertexMemory != VK_NULL_HANDLE) vkFreeMemory(device, floorVertexMemory, nullptr);
        if (indexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, indexBuffer, nullptr);
        if (indexMemory != VK_NULL_HANDLE) vkFreeMemory(device, indexMemory, nullptr);
        if (vertexBuffer != VK_NULL_HANDLE) vkDestroyBuffer(device, vertexBuffer, nullptr);
        if (vertexMemory != VK_NULL_HANDLE) vkFreeMemory(device, vertexMemory, nullptr);
        if (transferCommandPool != VK_NULL_HANDLE) vkDestroyCommandPool(device, transferCommandPool, nullptr);
    }
    indexBuffer = VK_NULL_HANDLE;
    indexMemory = VK_NULL_HANDLE;
    vertexBuffer = VK_NULL_HANDLE;
    vertexMemory = VK_NULL_HANDLE;
    transferCommandPool = VK_NULL_HANDLE;
    indexCount = 0;
    floorIndexCount = 0;
    floorIndexBuffer = VK_NULL_HANDLE;
    floorIndexMemory = VK_NULL_HANDLE;
    floorVertexBuffer = VK_NULL_HANDLE;
    floorVertexMemory = VK_NULL_HANDLE;
    graphicsQueue = VK_NULL_HANDLE;
    physicalDevice = VK_NULL_HANDLE;
    device = VK_NULL_HANDLE;
    graphicsQueueFamilyIndex = UINT32_MAX;
}
