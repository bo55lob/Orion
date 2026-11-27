#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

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
    VkDevice device = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> swapchainImages;
    std::vector<VkImageView> swapchainImageViews;
    VkFormat swapchainImageFormat = VK_FORMAT_UNDEFINED;
    std::vector<VkFramebuffer> framebuffers;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    uint32_t currentImageIndex = 0;
    uint32_t swapchainImageCount = 0;
};
