#include "vulkan/SwapchainManager.h"

#include <iostream>

bool SwapchainManager::initialize(VkDevice logicalDevice, uint32_t width, uint32_t height) {
    (void)width;
    (void)height;

    if (logicalDevice == VK_NULL_HANDLE) {
        std::cerr << "SwapchainManager requires a valid Vulkan device.\n";
        return false;
    }
    device = logicalDevice;

    // This is a valid minimal render pass, not a complete swapchain yet.
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = VK_FORMAT_B8G8R8A8_UNORM;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    const VkResult result = vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateRenderPass failed: " << result << '\n';
        renderPass = VK_NULL_HANDLE;
        device = VK_NULL_HANDLE;
        return false;
    }

    std::cerr << "Note: swapchain creation is not implemented yet.\n";
    return true;
}

VkSwapchainKHR SwapchainManager::getSwapchain() const {
    return swapchain;
}

std::vector<VkImage> SwapchainManager::getSwapchainImages() const {
    return swapchainImages;
}

std::vector<VkImageView> SwapchainManager::getSwapchainImageViews() const {
    return swapchainImageViews;
}

VkFormat SwapchainManager::getSwapchainImageFormat() const {
    return swapchainImageFormat;
}

std::vector<VkFramebuffer> SwapchainManager::getFramebuffers() const {
    return framebuffers;
}

VkRenderPass SwapchainManager::getRenderPass() const {
    return renderPass;
}

uint32_t SwapchainManager::getCurrentImageIndex() const {
    return currentImageIndex;
}

void SwapchainManager::shutdown() {
    if (device != VK_NULL_HANDLE) {
        for (VkFramebuffer framebuffer : framebuffers) {
            if (framebuffer != VK_NULL_HANDLE) {
                vkDestroyFramebuffer(device, framebuffer, nullptr);
            }
        }
        for (VkImageView imageView : swapchainImageViews) {
            if (imageView != VK_NULL_HANDLE) {
                vkDestroyImageView(device, imageView, nullptr);
            }
        }
        if (renderPass != VK_NULL_HANDLE) {
            vkDestroyRenderPass(device, renderPass, nullptr);
        }
        if (swapchain != VK_NULL_HANDLE) {
            vkDestroySwapchainKHR(device, swapchain, nullptr);
        }
    }
    framebuffers.clear();
    swapchainImageViews.clear();
    swapchainImages.clear();
    renderPass = VK_NULL_HANDLE;
    swapchain = VK_NULL_HANDLE;
    swapchainImageFormat = VK_FORMAT_UNDEFINED;
    currentImageIndex = 0;
    swapchainImageCount = 0;
    device = VK_NULL_HANDLE;
}
