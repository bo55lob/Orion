#pragma once
#include <vulkan/vulkan.h>
#include <vector>

class SwapchainManager {
public:
    bool initialize(VkDevice device, uint32_t width, uint32_t height);
    VkSwapchainKHR getSwapchain() const;
    std::vector<VkImage> getSwapchainImages() const;
    std::vector<VkImageView> getSwapchainImageViews() const;
    VkFormat getSwapchainImageFormat() const;
    std::vector<VkFramebuffer> getFramebuffers() const;
    VkRenderPass getRenderPass() const;
    uint32_t getCurrentImageIndex() const;
    void shutdown();
private:
    VkSwapchainKHR swapchain;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    VkFormat swapchainImageFormat;
    std::vector<VkFramebuffer> framebuffers;
    VkRenderPass renderPass;
    uint32_t currentImageIndex;
    uint32_t swapchainImageCount;
};