#pragma once

#include <cstdint>
#include <vulkan/vulkan.h>

struct SDL_Window;

class VulkanDevice {
public:
    bool initialize(SDL_Window* window);
    VkInstance getInstance() const;
    VkSurfaceKHR getSurface() const;
    VkPhysicalDevice getPhysicalDevice() const;
    VkDevice getDevice() const;
    VkQueue getGraphicsQueue() const;
    uint32_t getGraphicsQueueFamilyIndex() const;
    void shutdown();

private:
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphicsQueue = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamilyIndex = UINT32_MAX;
    bool validationEnabled = false;
};
