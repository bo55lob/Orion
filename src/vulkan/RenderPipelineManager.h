#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>

class RenderPipelineManager {
public:
    bool initialize(VkDevice device);
    VkShaderModule compileAndLoadShader(const std::string& shaderPath,
        VkShaderStageFlagBits stage);
    // Creates a temporary module without changing the currently installed shader set.
    VkShaderModule createShaderModule(const std::string& shaderPath,
        VkShaderStageFlagBits stage);
    // Adopts a complete replacement pair after its graphics pipeline is created successfully.
    void adoptShaderModules(VkShaderModule vertexShader, VkShaderModule fragmentShader);
    VkPipelineLayout createPipelineLayout(
        const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts,
        const VkPushConstantRange* pushConstantRange = nullptr);
    VkPipeline createRenderPipeline(
        VkPipelineLayout pipelineLayout,
        VkShaderModule vertexShader,
        VkShaderModule fragmentShader,
        VkRenderPass renderPass,
        uint32_t width,
        uint32_t height);
    void destroyRenderPipeline();
    void shutdown();

private:
    VkDevice device = VK_NULL_HANDLE;
    VkShaderModule vertexShaderModule = VK_NULL_HANDLE;
    VkShaderModule fragmentShaderModule = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline renderPipeline = VK_NULL_HANDLE;
};
