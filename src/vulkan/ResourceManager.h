#pragma once
#include <vulkan/vulkan.h>
#include <vector>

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
    VkDescriptorPool descriptorPool;
    std::vector<VkImageView> textures;
};