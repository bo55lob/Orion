#include "vulkan/ResourceManager.h"
#include <iostream>

bool ResourceManager::initialize(VkDevice device) {
    return true;
}

VkImageView ResourceManager::uploadTexture(const uint8_t* data,
    uint32_t width,
    uint32_t height,
    uint32_t mipLevels,
    VkFormat format,
    VkSampleCountFlagBits samples) {
    return VkImageView{};
}

void ResourceManager::shutdown() {
    // Cleanup textures
}