#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

class CommandBufferPool {
public:
    bool initialize(VkDevice device, uint32_t queueFamilyIndex, uint32_t maxFrames);
    VkCommandBuffer getCurrentCommandBuffer() const;
    std::vector<VkCommandBuffer> getAllCommandBuffers() const;
    void shutdown();

private:
    VkDevice device = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers;
    uint32_t maxFrames = 0;
};
