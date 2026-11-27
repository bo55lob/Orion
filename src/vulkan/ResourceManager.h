#pragma once

#include <cstdint>
#include <vector>
#include <vulkan/vulkan.h>

class ResourceManager {
public:
    bool initialize(VkDevice device);
    VkImageView uploadTexture(const uint8_t* data,
        uint32_t width,
        uint32_t height,
        uint32_t mipLevels,
        VkFormat format,
        VkSampleCountFlagBits samples);
    void shutdown();

private:
    VkDevice device = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkImageView> textures;
};
