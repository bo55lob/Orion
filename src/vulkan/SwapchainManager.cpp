#include "vulkan/SwapchainManager.h"

#include <iostream>
#include <vector>

VkDevice g_device = VK_NULL_HANDLE;
VkInstance g_instance = VK_NULL_HANDLE;

<<<<<<< Updated upstream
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

=======
bool SwapchainManager::initialize(VkDevice device, uint32_t width, uint32_t height) {
    device = device;
    g_device = device;
    
    // Find surface format and present mode
    uint32_t surfaceFormatCount = 0;
    vkEnumerateSurfaceFormatKHR(device, window, &surfaceFormatCount, nullptr);
    
    std::vector<VkSurfaceFormatKHR> surfaceFormats(surfaceFormatCount);
    vkEnumerateSurfaceFormatKHR(device, window, &surfaceFormatCount, surfaceFormats.data());
    
    // Choose surface format (prefer SRGB, otherwise fallback)
    VkSurfaceFormatKHR surfaceFormat = VK_NULL_HANDLE;
    for (const auto& format : surfaceFormats) {
        if (format.format == VK_FORMAT_B8G8R8A8_SRGB && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            surfaceFormat = format;
            break;
        }
    }
    
    if (surfaceFormat == VK_NULL_HANDLE) {
        surfaceFormat = surfaceFormats[0];
    }
    
    // Find present mode
    uint32_t presentModeCount = 0;
    vkEnumerateSurfacePresentModes(device, window, &presentModeCount, nullptr);
    
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    vkEnumerateSurfacePresentModes(device, window, &presentModeCount, presentModes.data());
    
    // Choose present mode (prefer immediate, fallback to FIFO)
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    for (const auto& mode : presentModes) {
        if (mode == VK_PRESENT_MODE_IMMEDIATE_KHR) {
            presentMode = mode;
            break;
        }
    }
    
    // Create swapchain
    uint32_t imageCount = 0;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, window, &imageCount, nullptr);
    
    std::vector<VkSurfaceFormatKHR> formats(1);
    formats[0] = surfaceFormat;
    
    std::vector<VkPresentModeKHR> presentModesArray(1);
    presentModesArray[0] = presentMode;
    
    std::vector<VkCompositeAlphaFlagsKHR> alphaModes(1);
    alphaModes[0] = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    
    std::vector<VkImageUsageFlags> usageFlags(1);
    usageFlags[0] = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    
    std::vector<VkImageCreateFlags> createFlags(1);
    createFlags[0] = VK_IMAGE_CREATE_SPLIT_INSTANCE_BIND_REGIONS_BIT;
    
    std::vector<VkColorSpaceKHR> colorSpaces(1);
    colorSpaces[0] = surfaceFormat.colorSpace;
    
    std::vector<VkSurfaceTransformFlagBitsKHR> transformFlags(1);
    transformFlags[0] = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    
    VkSurfaceCapabilitiesKHR capabilities;
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, window, &capabilities);
    
    uint32_t imageCountMax = capabilities.maxImageCount;
    if (imageCountMax == 0) {
        imageCountMax = 2;
    }
    
    uint32_t imageExtentWidth = std::max(capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
    uint32_t imageExtentHeight = std::max(capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    
    VkSurfaceTransformFlagsKHR transformFlag = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    VkExtent2D swapchainExtent = {imageExtentWidth, imageExtentHeight};
    if (swapchainExtent.width > capabilities.currentExtent.width) {
        swapchainExtent.width = capabilities.currentExtent.width;
    }
    if (swapchainExtent.height > capabilities.currentExtent.height) {
        swapchainExtent.height = capabilities.currentExtent.height;
    }
    if (swapchainExtent.width < capabilities.currentExtent.width) {
        swapchainExtent.width = capabilities.currentExtent.width;
    }
    if (swapchainExtent.height < capabilities.currentExtent.height) {
        swapchainExtent.height = capabilities.currentExtent.height;
    }
    
    VkSwapchainCreateInfoKHR swapchainCreateInfo = {};
    swapchainCreateInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchainCreateInfo.surface = window;
    swapchainCreateInfo.minImageCount = imageCountMax;
    swapchainCreateInfo.imageFormat = surfaceFormat.format;
    swapchainCreateInfo.imageColorSpace = surfaceFormat.colorSpace;
    swapchainCreateInfo.imageExtent = swapchainExtent;
    swapchainCreateInfo.imageArrayLayers = 1;
    swapchainCreateInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainCreateInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainCreateInfo.queueFamilyIndexCount = 0;
    swapchainCreateInfo.preTransform = transformFlag;
    swapchainCreateInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapchainCreateInfo.presentMode = presentMode;
    swapchainCreateInfo.clipped = VK_TRUE;
    swapchainCreateInfo.oldSwapchain = VK_NULL_HANDLE;
    
    result = vkCreateSwapchainKHR(device, &swapchainCreateInfo, nullptr, &swapchain);
    
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create swapchain" << std::endl;
        return false;
    }
    
    // Get swapchain images
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, nullptr);
    
    swapchainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapchain, &imageCount, swapchainImages.data());
    
    // Create image views
    swapchainImageViews.resize(imageCount);
    for (uint32_t i = 0; i < imageCount; i++) {
        VkImageViewCreateInfo imageViewCreateInfo = {};
        imageViewCreateInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        imageViewCreateInfo.image = swapchainImages[i];
        imageViewCreateInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        imageViewCreateInfo.format = surfaceFormat.format;
        imageViewCreateInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        imageViewCreateInfo.subresourceLayers = 0;
        imageViewCreateInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        imageViewCreateInfo.subresourceRange.baseMipLevel = 0;
        imageViewCreateInfo.subresourceRange.levelCount = 1;
        imageViewCreateInfo.subresourceRange.baseArrayLayer = 0;
        imageViewCreateInfo.subresourceRange.layerCount = 1;
        
        result = vkCreateImageView(device, &imageViewCreateInfo, nullptr, &swapchainImageViews[i]);
        if (result != VK_SUCCESS) {
            std::cerr << "Failed to create image view" << std::endl;
            return false;
        }
    }
    
    swapchainImageFormat = surfaceFormat.format;
    swapchainImageCount = imageCount;
    
    return true;
}

VkSwapchainKHR SwapchainManager::getSwapchain() const {
    return swapchain;
}

>>>>>>> Stashed changes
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
<<<<<<< Updated upstream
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
=======
    if (renderPass) {
        vkDestroyRenderPass(device, renderPass, nullptr);
        renderPass = VK_NULL_HANDLE;
    }
    
    for (auto framebuffer : framebuffers) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    framebuffers.clear();
    
    for (auto imageView : swapchainImageViews) {
        vkDestroyImageView(device, imageView, nullptr);
    }
    swapchainImageViews.clear();
    
    for (auto image : swapchainImages) {
        vkDestroyImage(device, image, nullptr);
    }
    swapchainImages.clear();
    
    if (swapchain) {
        vkDestroySwapchainKHR(device, swapchain, nullptr);
        swapchain = VK_NULL_HANDLE;
    }
>>>>>>> Stashed changes
}
