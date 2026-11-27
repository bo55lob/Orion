#include "vulkan/RenderPipelineManager.h"

#include "renderer/Vertex.h"

#include <cstddef>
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

VkShaderModule RenderPipelineManager::createShaderModule(
    const std::string& shaderPath, VkShaderStageFlagBits stage) {
    if (device == VK_NULL_HANDLE) {
        std::cerr << "Cannot load shader before initializing RenderPipelineManager.\\n";
        return VK_NULL_HANDLE;
    }
    if (stage != VK_SHADER_STAGE_VERTEX_BIT && stage != VK_SHADER_STAGE_FRAGMENT_BIT) {
        std::cerr << "Unsupported shader stage requested for " << shaderPath << '\\n';
        return VK_NULL_HANDLE;
    }

    std::ifstream shaderFile(shaderPath, std::ios::ate | std::ios::binary);
    if (!shaderFile) {
        std::cerr << "Could not open SPIR-V shader: " << shaderPath << '\\n';
        return VK_NULL_HANDLE;
    }

    const std::streamsize fileSize = shaderFile.tellg();
    if (fileSize < 4 || fileSize % 4 != 0) {
        std::cerr << "Invalid SPIR-V shader size: " << shaderPath << '\\n';
        return VK_NULL_HANDLE;
    }

    std::vector<uint32_t> code(static_cast<size_t>(fileSize) / sizeof(uint32_t));
    shaderFile.seekg(0);
    if (!shaderFile.read(reinterpret_cast<char*>(code.data()), fileSize)) {
        std::cerr << "Failed to read SPIR-V shader: " << shaderPath << '\\n';
        return VK_NULL_HANDLE;
    }
    if (code.front() != 0x07230203u) {
        std::cerr << "Shader does not have the SPIR-V magic number: " << shaderPath << '\\n';
        return VK_NULL_HANDLE;
    }

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = static_cast<size_t>(fileSize);
    createInfo.pCode = code.data();

    VkShaderModule shaderModule = VK_NULL_HANDLE;
    const VkResult result = vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateShaderModule failed for " << shaderPath << ": " << result << '\\n';
        return VK_NULL_HANDLE;
    }
    return shaderModule;
}

VkShaderModule RenderPipelineManager::compileAndLoadShader(
    const std::string& shaderPath, VkShaderStageFlagBits stage) {
    VkShaderModule shaderModule = createShaderModule(shaderPath, stage);
    if (shaderModule == VK_NULL_HANDLE) return VK_NULL_HANDLE;

    VkShaderModule* ownedModule = stage == VK_SHADER_STAGE_VERTEX_BIT
        ? &vertexShaderModule : &fragmentShaderModule;
    if (*ownedModule != VK_NULL_HANDLE)
        vkDestroyShaderModule(device, *ownedModule, nullptr);
    *ownedModule = shaderModule;
    return shaderModule;
}

void RenderPipelineManager::adoptShaderModules(
    VkShaderModule vertexShader, VkShaderModule fragmentShader) {
    if (device == VK_NULL_HANDLE || vertexShader == VK_NULL_HANDLE ||
        fragmentShader == VK_NULL_HANDLE) return;

    if (vertexShaderModule != VK_NULL_HANDLE && vertexShaderModule != vertexShader)
        vkDestroyShaderModule(device, vertexShaderModule, nullptr);
    if (fragmentShaderModule != VK_NULL_HANDLE && fragmentShaderModule != fragmentShader)
        vkDestroyShaderModule(device, fragmentShaderModule, nullptr);
    vertexShaderModule = vertexShader;
    fragmentShaderModule = fragmentShader;
}

VkPipelineLayout RenderPipelineManager::createPipelineLayout(
    const std::vector<VkDescriptorSetLayout>& descriptorSetLayouts,
    const VkPushConstantRange* pushConstantRange) {
    if (device == VK_NULL_HANDLE) {
        std::cerr << "Cannot create a pipeline layout before initialization.\n";
        return VK_NULL_HANDLE;
    }
    VkPipelineLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layoutInfo.setLayoutCount = static_cast<uint32_t>(descriptorSetLayouts.size());
    layoutInfo.pSetLayouts = descriptorSetLayouts.empty() ? nullptr : descriptorSetLayouts.data();
    layoutInfo.pushConstantRangeCount = pushConstantRange == nullptr ? 0u : 1u;
    layoutInfo.pPushConstantRanges = pushConstantRange;

    VkPipelineLayout newLayout = VK_NULL_HANDLE;
    const VkResult result = vkCreatePipelineLayout(device, &layoutInfo, nullptr, &newLayout);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreatePipelineLayout failed: " << result << '\n';
        return VK_NULL_HANDLE;
    }

    if (pipelineLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
    pipelineLayout = newLayout;
    return pipelineLayout;
}

VkPipeline RenderPipelineManager::createRenderPipeline(
    VkPipelineLayout requestedLayout,
    VkShaderModule vertexShader,
    VkShaderModule fragmentShader,
    VkRenderPass renderPass,
    uint32_t width,
    uint32_t height) {
    if (device == VK_NULL_HANDLE || requestedLayout == VK_NULL_HANDLE ||
        vertexShader == VK_NULL_HANDLE || fragmentShader == VK_NULL_HANDLE ||
        renderPass == VK_NULL_HANDLE || width == 0 || height == 0) {
        std::cerr << "Graphics pipeline creation requires valid shaders, layout, render pass, and extent.\n";
        return VK_NULL_HANDLE;
    }

    VkPipelineShaderStageCreateInfo shaderStages[2]{};
    shaderStages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    shaderStages[0].module = vertexShader;
    shaderStages[0].pName = "main";
    shaderStages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    shaderStages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    shaderStages[1].module = fragmentShader;
    shaderStages[1].pName = "main";

    VkVertexInputBindingDescription vertexBinding{};
    vertexBinding.binding = 0;
    vertexBinding.stride = static_cast<uint32_t>(sizeof(Vertex));
    vertexBinding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription vertexAttributes[3]{};
    vertexAttributes[0].location = 0;
    vertexAttributes[0].binding = 0;
    vertexAttributes[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    vertexAttributes[0].offset = static_cast<uint32_t>(offsetof(Vertex, position));
    vertexAttributes[1].location = 1;
    vertexAttributes[1].binding = 0;
    vertexAttributes[1].format = VK_FORMAT_R32G32B32_SFLOAT;
    vertexAttributes[1].offset = static_cast<uint32_t>(offsetof(Vertex, color));
    vertexAttributes[2].location = 2;
    vertexAttributes[2].binding = 0;
    vertexAttributes[2].format = VK_FORMAT_R32G32B32_SFLOAT;
    vertexAttributes[2].offset = static_cast<uint32_t>(offsetof(Vertex, normal));

    VkPipelineVertexInputStateCreateInfo vertexInput{};
    vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInput.vertexBindingDescriptionCount = 1;
    vertexInput.pVertexBindingDescriptions = &vertexBinding;
    vertexInput.vertexAttributeDescriptionCount = 3;
    vertexInput.pVertexAttributeDescriptions = vertexAttributes;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkViewport viewport{};
    viewport.width = static_cast<float>(width);
    viewport.height = static_cast<float>(height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{{0, 0}, {width, height}};

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;
    rasterizer.lineWidth = 1.0f;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.stencilTestEnable = VK_FALSE;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    multisampling.sampleShadingEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
        VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    const VkDynamicState dynamicStates[] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = 2;
    dynamicState.pDynamicStates = dynamicStates;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInput;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = requestedLayout;
    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;

    VkPipeline newPipeline = VK_NULL_HANDLE;
    const VkResult result = vkCreateGraphicsPipelines(
        device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &newPipeline);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateGraphicsPipelines failed: " << result << '\n';
        return VK_NULL_HANDLE;
    }

    if (renderPipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, renderPipeline, nullptr);
    renderPipeline = newPipeline;
    pipelineLayout = requestedLayout;
    return renderPipeline;
}

void RenderPipelineManager::destroyRenderPipeline() {
    if (device != VK_NULL_HANDLE && renderPipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(device, renderPipeline, nullptr);
    }
    renderPipeline = VK_NULL_HANDLE;
}

void RenderPipelineManager::shutdown() {
    if (device != VK_NULL_HANDLE) {
        destroyRenderPipeline();
        if (pipelineLayout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        if (vertexShaderModule != VK_NULL_HANDLE) vkDestroyShaderModule(device, vertexShaderModule, nullptr);
        if (fragmentShaderModule != VK_NULL_HANDLE) vkDestroyShaderModule(device, fragmentShaderModule, nullptr);
    }
    renderPipeline = VK_NULL_HANDLE;
    pipelineLayout = VK_NULL_HANDLE;
    vertexShaderModule = VK_NULL_HANDLE;
    fragmentShaderModule = VK_NULL_HANDLE;
    device = VK_NULL_HANDLE;
}
