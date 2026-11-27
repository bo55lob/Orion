#include "vulkan/CommandBufferPool.h"

#include <iostream>

bool CommandBufferPool::initialize(VkDevice logicalDevice,
                                   uint32_t queueFamilyIndex,
                                   uint32_t frames) {
    if (logicalDevice == VK_NULL_HANDLE || frames == 0) {
        std::cerr << "CommandBufferPool requires a valid device and non-zero frame count.\n";
        return false;
    }

    device = logicalDevice;
    maxFrames = frames;

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VkResult result = vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateCommandPool failed: " << result << '\n';
        commandPool = VK_NULL_HANDLE;
        device = VK_NULL_HANDLE;
        maxFrames = 0;
        return false;
    }

    commandBuffers.resize(maxFrames);
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = maxFrames;

    result = vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data());
    if (result != VK_SUCCESS) {
        std::cerr << "vkAllocateCommandBuffers failed: " << result << '\n';
        shutdown();
        return false;
    }

    return true;
}

VkCommandBuffer CommandBufferPool::getCurrentCommandBuffer() const {
    return commandBuffers.empty() ? VK_NULL_HANDLE : commandBuffers.front();
}

std::vector<VkCommandBuffer> CommandBufferPool::getAllCommandBuffers() const {
    return commandBuffers;
}

void CommandBufferPool::shutdown() {
    if (device != VK_NULL_HANDLE && commandPool != VK_NULL_HANDLE) {
        if (!commandBuffers.empty()) {
            vkFreeCommandBuffers(device, commandPool,
                static_cast<uint32_t>(commandBuffers.size()), commandBuffers.data());
        }
        vkDestroyCommandPool(device, commandPool, nullptr);
    }
    commandBuffers.clear();
    commandPool = VK_NULL_HANDLE;
    device = VK_NULL_HANDLE;
    maxFrames = 0;
}
