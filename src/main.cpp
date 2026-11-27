#include <iostream>
#include "vulkan/VulkanDevice.h"
#include "vulkan/SwapchainManager.h"
#include "vulkan/CommandBufferPool.h"
#include "vulkan/RenderPipelineManager.h"
#include "vulkan/ResourceManager.h"
#include "window/WindowManager.h"

int main() {
    std::cout << "Vulkan Engine Starting..." << std::endl;

    // Initialize SDL window
    WindowManager windowManager;
    windowManager.initialize(800, 600);

    // Initialize Vulkan device
    VulkanDevice device;
    device.initialize();

    // Initialize swapchain
    SwapchainManager swapchainManager;
    swapchainManager.initialize(device.getDevice(), 800, 600);

    // Initialize command buffer pool
    CommandBufferPool commandBufferPool;
    commandBufferPool.initialize(device.getDevice(),
        device.getGraphicsQueueFamilyIndex(),
        2);

    // Initialize render pipeline manager
    RenderPipelineManager pipelineManager;
    pipelineManager.initialize(device.getDevice());

    // Initialize resource manager
    ResourceManager resourceManager;
    resourceManager.initialize(device.getDevice());

    std::cout << "Engine initialized successfully!" << std::endl;

    // Cleanup
    resourceManager.shutdown();
    pipelineManager.shutdown();
    commandBufferPool.shutdown();
    swapchainManager.shutdown();
    device.shutdown();
    windowManager.shutdown();

    std::cout << "Engine shutdown complete." << std::endl;

    return 0;
}