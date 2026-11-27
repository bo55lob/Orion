#pragma once

#include <cstdint>
#include <vulkan/vulkan.h>

class VulkanDevice {
public:
    VulkanDevice() : instance(VK_NULL_HANDLE), device(VK_NULL_HANDLE), graphicsQueue(VK_NULL_HANDLE), 
                     graphicsQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED), presentQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED) {}
    bool initialize();
    VkInstance getInstance() const;
    VkPhysicalDevice getPhysicalDevice() const;
    VkDevice getDevice() const;
    VkQueue getGraphicsQueue() const;
    uint32_t getGraphicsQueueFamilyIndex() const;
    uint32_t getPresentQueueFamilyIndex() const;
    void shutdown();

private:
<<<<<<< Updated upstream
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamilyIndex = UINT32_MAX;
=======
    VkInstance instance;
    VkPhysicalDevice physicalDevice;
    VkDevice device;
    VkQueue graphicsQueue;
    uint32_t graphicsQueueFamilyIndex;
    uint32_t presentQueueFamilyIndex;
>>>>>>> Stashed changes
};
