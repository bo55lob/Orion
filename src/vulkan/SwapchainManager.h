#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

struct SDL_Window;

class SwapchainManager {
public:
    bool initialize(VkDevice device, VkPhysicalDevice physicalDevice,
        VkSurfaceKHR surface, SDL_Window* window, uint32_t width, uint32_t height);
    VkSwapchainKHR getSwapchain() const;
    const std::vector<VkImage>& getSwapchainImages() const;
    const std::vector<VkImageView>& getSwapchainImageViews() const;
    VkFormat getSwapchainImageFormat() const;
    const std::vector<VkFramebuffer>& getFramebuffers() const;
    VkRenderPass getRenderPass() const;
    VkExtent2D getExtent() const;
    uint32_t getCurrentImageIndex() const;
    void setCurrentImageIndex(uint32_t index);
    void shutdown();

private:
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D extent{};
    std::vector<VkFramebuffer> framebuffers;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthImageMemory = VK_NULL_HANDLE;
    VkImageView depthImageView = VK_NULL_HANDLE;
    uint32_t currentImageIndex = 0;
    uint32_t swapchainImageCount = 0;
};
