#include "vulkan/RenderPipelineManager.h"

#include <fstream>
#include <iostream>
#include <iterator>

bool RenderPipelineManager::initialize(VkDevice logicalDevice) {
    if (logicalDevice == VK_NULL_HANDLE) {
        std::cerr << "RenderPipelineManager requires a valid Vulkan device.\n";
        return false;
    }
    device = logicalDevice;
    return true;
}

VkShaderModule RenderPipelineManager::compileAndLoadShader(
    const std::string& shaderPath, VkShaderStageFlagBits stage) {
    (void)stage; // The stage is specified when the shader is attached to a pipeline.

    if (device == VK_NULL_HANDLE) {
        std::cerr << "Cannot load shader before initializing RenderPipelineManager.\n";
        return VK_NULL_HANDLE;
    }

    // Vulkan shader modules require SPIR-V binary, not GLSL source text.
    std::ifstream shaderFile(shaderPath, std::ios::ate | std::ios::binary);
    if (!shaderFile) {
        std::cerr << "Could not open SPIR-V shader: " << shaderPath << '\n';
        return VK_NULL_HANDLE;
    }

    const std::streamsize fileSize = shaderFile.tellg();
    if (fileSize <= 0 || fileSize % 4 != 0) {
        std::cerr << "Invalid SPIR-V shader size: " << shaderPath << '\n';
        return VK_NULL_HANDLE;
    }

    std::vector<uint32_t> code(static_cast<size_t>(fileSize) / sizeof(uint32_t));
    shaderFile.seekg(0);
    if (!shaderFile.read(reinterpret_cast<char*>(code.data()), fileSize)) {
        std::cerr << "Failed to read SPIR-V shader: " << shaderPath << '\n';
        return VK_NULL_HANDLE;
    }

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = static_cast<size_t>(fileSize);
    createInfo.pCode = code.data();

    VkShaderModule shaderModule = VK_NULL_HANDLE;
    const VkResult result = vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateShaderModule failed: " << result << '\n';
        return VK_NULL_HANDLE;
    }
    return shaderModule;
}

VkPipelineLayout RenderPipelineManager::createPipelineLayout(
    const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts,
    uint32_t pushConstantRangeCount) {
    (void)descriptorSetLayouts;
    (void)pushConstantRangeCount;
    std::cerr << "Pipeline layout creation is not implemented yet.\n";
    return VK_NULL_HANDLE;
}

VkPipeline RenderPipelineManager::createRenderPipeline(
    VkPipelineLayout requestedLayout,
    VkShaderModule vertexShader,
    VkShaderModule fragmentShader,
    VkRenderPass renderPass,
    uint32_t width,
    uint32_t height) {
    (void)requestedLayout;
    (void)vertexShader;
    (void)fragmentShader;
    (void)renderPass;
    (void)width;
    (void)height;
    std::cerr << "Graphics pipeline creation is not implemented yet.\n";
    return VK_NULL_HANDLE;
}

void RenderPipelineManager::shutdown() {
    if (device != VK_NULL_HANDLE) {
        if (renderPipeline != VK_NULL_HANDLE) {
            vkDestroyPipeline(device, renderPipeline, nullptr);
        }
        if (pipelineLayout != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        }
        if (vertexShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(device, vertexShaderModule, nullptr);
        }
        if (fragmentShaderModule != VK_NULL_HANDLE) {
            vkDestroyShaderModule(device, fragmentShaderModule, nullptr);
        }
    }
    renderPipeline = VK_NULL_HANDLE;
    pipelineLayout = VK_NULL_HANDLE;
    vertexShaderModule = VK_NULL_HANDLE;
    fragmentShaderModule = VK_NULL_HANDLE;
    device = VK_NULL_HANDLE;
}
