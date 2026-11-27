#include "vulkan/SwapchainManager.h"

#include <SDL_vulkan.h>

#include <algorithm>
#include <iostream>
#include <limits>
#include <vector>

bool SwapchainManager::initialize(VkDevice logicalDevice,
    VkPhysicalDevice physicalDevice, VkSurfaceKHR surface, SDL_Window* window,
    uint32_t width, uint32_t height) {
    if (logicalDevice == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE ||
        surface == VK_NULL_HANDLE || window == nullptr) {
        std::cerr << "SwapchainManager requires a device, physical device, surface, and window.\n";
        return false;
    }
    device = logicalDevice;

    VkSurfaceCapabilitiesKHR capabilities{};
    VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);
    if (result != VK_SUCCESS) {
        std::cerr << "vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed: " << result << '\n';
        shutdown();
        return false;
    }

    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0) {
        std::cerr << "The Vulkan surface does not support color-attachment swapchain images.\n";
        shutdown();
        return false;
    }

    uint32_t formatCount = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
    if (result != VK_SUCCESS || formatCount == 0) {
        std::cerr << "No Vulkan surface formats are available (result " << result << ").\n";
        shutdown();
        return false;
    }
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());
    if (result != VK_SUCCESS) {
        std::cerr << "Could not query Vulkan surface formats: " << result << '\n';
        shutdown();
        return false;
    }

    VkSurfaceFormatKHR surfaceFormat = formats.front();
    for (const auto& available : formats) {
        if (available.format == VK_FORMAT_B8G8R8A8_SRGB &&
            available.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            surfaceFormat = available;
            break;
        }
    }

    uint32_t presentModeCount = 0;
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, nullptr);
    if (result != VK_SUCCESS || presentModeCount == 0) {
        std::cerr << "No Vulkan presentation modes are available (result " << result << ").\n";
        shutdown();
        return false;
    }
    std::vector<VkPresentModeKHR> presentModes(presentModeCount);
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(physicalDevice, surface, &presentModeCount, presentModes.data());
    if (result != VK_SUCCESS || presentModeCount == 0) {
        std::cerr << "Could not query Vulkan presentation modes: " << result << '\n';
        shutdown();
        return false;
    }

    // FIFO is required by Vulkan, but explicitly verify the returned list so
    // an unusual or broken WSI implementation fails with a useful diagnostic.
    const auto fifoMode = std::find(presentModes.begin(),
        presentModes.begin() + presentModeCount, VK_PRESENT_MODE_FIFO_KHR);
    if (fifoMode == presentModes.begin() + presentModeCount) {
        std::cerr << "The Vulkan surface did not report the required FIFO presentation mode.\n";
        shutdown();
        return false;
    }
    const VkPresentModeKHR presentMode = *fifoMode;

    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        extent = capabilities.currentExtent;
    } else {
        int drawableWidth = 0;
        int drawableHeight = 0;
        SDL_Vulkan_GetDrawableSize(window, &drawableWidth, &drawableHeight);
        if (drawableWidth <= 0 || drawableHeight <= 0) {
            drawableWidth = static_cast<int>(width);
            drawableHeight = static_cast<int>(height);
        }
        extent.width = std::clamp(static_cast<uint32_t>(drawableWidth),
            capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(static_cast<uint32_t>(drawableHeight),
            capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }

    uint32_t imageCount = capabilities.minImageCount + 1;
    if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount) {
        imageCount = capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR swapchainInfo{};
    swapchainInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    swapchainInfo.surface = surface;
    swapchainInfo.minImageCount = imageCount;
    swapchainInfo.imageFormat = surfaceFormat.format;
    swapchainInfo.imageColorSpace = surfaceFormat.colorSpace;
    swapchainInfo.imageExtent = extent;
    swapchainInfo.imageArrayLayers = 1;
    swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainInfo.preTransform = capabilities.currentTransform;
    swapchainInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if ((capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0) {
        const VkCompositeAlphaFlagBitsKHR options[] = {
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
        };
        for (const auto option : options) {
            if ((capabilities.supportedCompositeAlpha & option) != 0) {
                swapchainInfo.compositeAlpha = option;
                break;
            }
        }
    }
    swapchainInfo.presentMode = presentMode;
    swapchainInfo.clipped = VK_TRUE;
    swapchainInfo.oldSwapchain = VK_NULL_HANDLE;

    result = vkCreateSwapchainKHR(device, &swapchainInfo, nullptr, &swapchain);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateSwapchainKHR failed: " << result << '\n';
        shutdown();
        return false;
    }

    result = vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, nullptr);
    if (result != VK_SUCCESS || swapchainImageCount == 0) {
        std::cerr << "Could not retrieve swapchain images: " << result << '\n';
        shutdown();
        return false;
    }
    swapchainImages.resize(swapchainImageCount);
    result = vkGetSwapchainImagesKHR(device, swapchain, &swapchainImageCount, swapchainImages.data());
    if (result != VK_SUCCESS) {
        std::cerr << "vkGetSwapchainImagesKHR failed: " << result << '\n';
        shutdown();
        return false;
    }
    swapchainImageFormat = surfaceFormat.format;

    swapchainImageViews.reserve(swapchainImages.size());
    for (const VkImage image : swapchainImages) {
        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = image;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = swapchainImageFormat;
        viewInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;

        VkImageView imageView = VK_NULL_HANDLE;
        result = vkCreateImageView(device, &viewInfo, nullptr, &imageView);
        if (result != VK_SUCCESS) {
            std::cerr << "vkCreateImageView failed: " << result << '\n';
            shutdown();
            return false;
        }
        swapchainImageViews.push_back(imageView);
    }

    // Select a depth format supported for optimal-tiled depth/stencil images.
    const VkFormat depthCandidates[] = {
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_D24_UNORM_S8_UINT
    };
    for (const VkFormat candidate : depthCandidates) {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(physicalDevice, candidate, &properties);
        if ((properties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0) {
            depthFormat = candidate;
            break;
        }
    }
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        std::cerr << "No supported depth attachment format was found.\n";
        shutdown();
        return false;
    }

    VkImageCreateInfo depthImageInfo{};
    depthImageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    depthImageInfo.imageType = VK_IMAGE_TYPE_2D;
    depthImageInfo.extent = { extent.width, extent.height, 1 };
    depthImageInfo.mipLevels = 1;
    depthImageInfo.arrayLayers = 1;
    depthImageInfo.format = depthFormat;
    depthImageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    depthImageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthImageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    depthImageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    depthImageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkPhysicalDeviceMemoryProperties memoryProperties{};
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memoryProperties);
    depthImages.reserve(swapchainImages.size());
    depthImageMemories.reserve(swapchainImages.size());
    depthImageViews.reserve(swapchainImages.size());

    // Each swapchain image gets its own depth target. Frames in flight can
    // otherwise write to one shared depth image concurrently.
    for (size_t imageIndex = 0; imageIndex < swapchainImages.size(); ++imageIndex) {
        VkImage depthImage = VK_NULL_HANDLE;
        result = vkCreateImage(device, &depthImageInfo, nullptr, &depthImage);
        if (result != VK_SUCCESS) {
            std::cerr << "vkCreateImage for depth buffer failed: " << result << '\n';
            shutdown();
            return false;
        }
        depthImages.push_back(depthImage);

        VkMemoryRequirements memoryRequirements{};
        vkGetImageMemoryRequirements(device, depthImage, &memoryRequirements);
        uint32_t memoryType = UINT32_MAX;
        for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i) {
            if ((memoryRequirements.memoryTypeBits & (1u << i)) != 0 &&
                (memoryProperties.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0) {
                memoryType = i;
                break;
            }
        }
        if (memoryType == UINT32_MAX) {
            std::cerr << "No compatible device-local memory type for the depth buffer.\n";
            shutdown();
            return false;
        }

        VkMemoryAllocateInfo allocationInfo{};
        allocationInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocationInfo.allocationSize = memoryRequirements.size;
        allocationInfo.memoryTypeIndex = memoryType;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        result = vkAllocateMemory(device, &allocationInfo, nullptr, &memory);
        if (result != VK_SUCCESS) {
            std::cerr << "Depth buffer memory allocation failed: " << result << '\n';
            shutdown();
            return false;
        }
        depthImageMemories.push_back(memory);

        result = vkBindImageMemory(device, depthImage, memory, 0);
        if (result != VK_SUCCESS) {
            std::cerr << "Binding depth buffer memory failed: " << result << '\n';
            shutdown();
            return false;
        }

        VkImageViewCreateInfo viewInfo{};
        viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        viewInfo.image = depthImage;
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = depthFormat;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        viewInfo.subresourceRange.baseMipLevel = 0;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.baseArrayLayer = 0;
        viewInfo.subresourceRange.layerCount = 1;
        VkImageView view = VK_NULL_HANDLE;
        result = vkCreateImageView(device, &viewInfo, nullptr, &view);
        if (result != VK_SUCCESS) {
            std::cerr << "Creating depth buffer image view failed: " << result << '\n';
            shutdown();
            return false;
        }
        depthImageViews.push_back(view);
    }

    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapchainImageFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 1;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
        VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    const VkAttachmentDescription attachments[] = { colorAttachment, depthAttachment };
    renderPassInfo.attachmentCount = 2;
    renderPassInfo.pAttachments = attachments;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    result = vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateRenderPass failed: " << result << '\n';
        shutdown();
        return false;
    }

    framebuffers.reserve(swapchainImageViews.size());
    for (const VkImageView imageView : swapchainImageViews) {
        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        const VkImageView framebufferAttachments[] = {
            imageView, depthImageViews[framebuffers.size()]
        };
        framebufferInfo.attachmentCount = 2;
        framebufferInfo.pAttachments = framebufferAttachments;
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;

        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        result = vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffer);
        if (result != VK_SUCCESS) {
            std::cerr << "vkCreateFramebuffer failed: " << result << '\n';
            shutdown();
            return false;
        }
        framebuffers.push_back(framebuffer);
    }

    return true;
}

VkSwapchainKHR SwapchainManager::getSwapchain() const { return swapchain; }
const std::vector<VkImage>& SwapchainManager::getSwapchainImages() const { return swapchainImages; }
const std::vector<VkImageView>& SwapchainManager::getSwapchainImageViews() const { return swapchainImageViews; }
VkFormat SwapchainManager::getSwapchainImageFormat() const { return swapchainImageFormat; }
const std::vector<VkFramebuffer>& SwapchainManager::getFramebuffers() const { return framebuffers; }
VkRenderPass SwapchainManager::getRenderPass() const { return renderPass; }
VkExtent2D SwapchainManager::getExtent() const { return extent; }
uint32_t SwapchainManager::getCurrentImageIndex() const { return currentImageIndex; }
void SwapchainManager::setCurrentImageIndex(uint32_t index) { currentImageIndex = index; }

void SwapchainManager::shutdown() {
    if (device != VK_NULL_HANDLE) {
        for (VkFramebuffer framebuffer : framebuffers)
            if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(device, framebuffer, nullptr);
        for (VkImageView imageView : swapchainImageViews)
            if (imageView != VK_NULL_HANDLE) vkDestroyImageView(device, imageView, nullptr);
        for (VkImageView view : depthImageViews)
            if (view != VK_NULL_HANDLE) vkDestroyImageView(device, view, nullptr);
        for (VkImage image : depthImages)
            if (image != VK_NULL_HANDLE) vkDestroyImage(device, image, nullptr);
        for (VkDeviceMemory memory : depthImageMemories)
            if (memory != VK_NULL_HANDLE) vkFreeMemory(device, memory, nullptr);
        if (renderPass != VK_NULL_HANDLE) vkDestroyRenderPass(device, renderPass, nullptr);
        if (swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(device, swapchain, nullptr);
    }
    framebuffers.clear();
    swapchainImageViews.clear();
    swapchainImages.clear();
    renderPass = VK_NULL_HANDLE;
    depthFormat = VK_FORMAT_UNDEFINED;
    depthImageViews.clear();
    depthImages.clear();
    depthImageMemories.clear();
    swapchain = VK_NULL_HANDLE;
    swapchainImageFormat = VK_FORMAT_UNDEFINED;
    extent = {};
    currentImageIndex = 0;
    swapchainImageCount = 0;
    device = VK_NULL_HANDLE;
}
