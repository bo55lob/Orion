#include "vulkan/CommandBufferPool.h"
#include <iostream>

bool CommandBufferPool::initialize(VkDevice device, uint32_t queueFamilyIndex, uint32_t maxFrames) {
    VkCommandPoolCreateInfo poolCreateInfo = {};
    poolCreateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolCreateInfo.queueFamilyIndex = queueFamilyIndex;
    poolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    vkCreateCommandPool(device, &poolCreateInfo, nullptr, &commandPool);

    commandBuffers.resize(maxFrames);
    for (uint32_t i = 0; i < maxFrames; i++) {
        VkCommandBufferAllocateInfo allocInfo = {};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.commandPool = commandPool;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandBufferCount = 1;

        vkAllocateCommandBuffers(device, &allocInfo, &commandBuffers[i]);
    }

    return true;
}

VkCommandBuffer CommandBufferPool::getCurrentCommandBuffer() const {
    return commandBuffers[0];
}

std::vector<VkCommandBuffer> CommandBufferPool::getAllCommandBuffers() const {
    return commandBuffers;
}

void CommandBufferPool::shutdown() {
    vkFreeCommandBuffers(device, commandPool, commandBuffers.size(), commandBuffers.data());
    vkDestroyCommandPool(device, commandPool, nullptr);
}