#pragma once
#include <vulkan/vulkan.h>
#include <string>
#include <vector>

class RenderPipelineManager {
public:
    bool initialize(VkDevice device);
    VkShaderModule compileAndLoadShader(const std::string& shaderSource,
        VkShaderStageFlagBits stage);
    VkPipelineLayout createPipelineLayout(
        const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts,
        uint32_t pushConstantRangeCount = 0);
    VkPipeline createRenderPipeline(
        VkPipelineLayout pipelineLayout,
        VkShaderModule vertexShader,
        VkShaderModule fragmentShader,
        VkRenderPass renderPass,
        uint32_t width,
        uint32_t height);
    void shutdown();
private:
    VkShaderModule vertexShaderModule;
    VkShaderModule fragmentShaderModule;
    VkPipelineLayout pipelineLayout;
    VkPipeline renderPipeline;
};