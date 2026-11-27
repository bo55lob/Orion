#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

class WindowManager;

class SwapchainManager {
public:
    SwapchainManager() : device(VK_NULL_HANDLE), window(nullptr) {}
    bool initialize(VkDevice device, uint32_t width, uint32_t height);
    VkSwapchainKHR getSwapchain() const { return swapchain; }
    std::vector<VkImage> getSwapchainImages() const { return swapchainImages; }
    std::vector<VkImageView> getSwapchainImageViews() const { return swapchainImageViews; }
    VkFormat getSwapchainImageFormat() const { return swapchainImageFormat; }
    std::vector<VkFramebuffer> getFramebuffers() const { return framebuffers; }
    VkRenderPass getRenderPass() const { return renderPass; }
    uint32_t getCurrentImageIndex() const { return currentImageIndex; }
    void shutdown();

private:
<<<<<<< Updated upstream
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
=======
    VkDevice device;
    VkInstance instance;
    SDL_Window* window;
    VkSwapchainKHR swapchain;
>>>>>>> Stashed changes
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
    std::vector<VkFramebuffer> framebuffers;
<<<<<<< Updated upstream
    VkRenderPass renderPass = VK_NULL_HANDLE;
    uint32_t currentImageIndex = 0;
    uint32_t swapchainImageCount = 0;
=======
    VkRenderPass renderPass;
    uint32_t currentImageIndex;
    uint32_t swapchainImageCount;
>>>>>>> Stashed changes
};
