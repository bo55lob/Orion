#pragma once
#include <vulkan/vulkan.h>
#include <vector>

class VulkanDevice {
public:
    bool initialize();
    VkInstance getInstance() const;
    VkPhysicalDevice getPhysicalDevice() const;
    VkDevice getDevice() const;
    VkQueue getGraphicsQueue() const;
    uint32_t getGraphicsQueueFamilyIndex() const;
    void shutdown();
private:
    VkInstance instance;
    VkPhysicalDevice physicalDevice;
    VkDevice device;
    VkQueue graphicsQueue;
    uint32_t graphicsQueueFamilyIndex;
};