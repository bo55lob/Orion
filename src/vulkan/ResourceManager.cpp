#include "vulkan/ResourceManager.h"

#include <iostream>

bool ResourceManager::initialize(VkDevice logicalDevice) {
    if (logicalDevice == VK_NULL_HANDLE) {
        std::cerr << "ResourceManager requires a valid Vulkan device.\n";
        return false;
    }
    device = logicalDevice;
    return true;
}

VkImageView ResourceManager::uploadTexture(const uint8_t* data,
    uint32_t width,
    uint32_t height,
    uint32_t mipLevels,
    VkFormat format,
    VkSampleCountFlagBits samples) {
    (void)data;
    (void)width;
    (void)height;
    (void)mipLevels;
    (void)format;
    (void)samples;
    std::cerr << "Texture upload is not implemented yet.\n";
    return VK_NULL_HANDLE;
}

void ResourceManager::shutdown() {
    if (device != VK_NULL_HANDLE && descriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(device, descriptorPool, nullptr);
    }
    descriptorPool = VK_NULL_HANDLE;
    textures.clear();
    device = VK_NULL_HANDLE;
}
