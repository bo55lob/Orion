#pragma once
#include <vulkan/vulkan.h>
#include <vector>

class CommandBufferPool {
public:
    bool initialize(VkDevice device, uint32_t queueFamilyIndex, uint32_t maxFrames);
    VkCommandBuffer getCurrentCommandBuffer() const;
    std::vector<VkCommandBuffer> getAllCommandBuffers() const;
    void shutdown();
private:
    VkCommandPool commandPool;
    std::vector<VkCommandBuffer> commandBuffers;
    uint32_t maxFrames;
};