#include <iostream>

#include "vulkan/VulkanDevice.h"
#include "vulkan/SwapchainManager.h"
#include "vulkan/CommandBufferPool.h"
#include "vulkan/RenderPipelineManager.h"
#include "vulkan/ResourceManager.h"
#include "window/WindowManager.h"

int main() {
    std::cout << "Orion starting...\n";

    WindowManager windowManager;
    if (!windowManager.initialize(800, 600)) {
        return 1;
    }

    VulkanDevice device;
    if (!device.initialize()) {
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    SwapchainManager swapchainManager;
    if (!swapchainManager.initialize(device.getDevice(), 800, 600)) {
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    CommandBufferPool commandBufferPool;
    if (!commandBufferPool.initialize(device.getDevice(),
            device.getGraphicsQueueFamilyIndex(), 2)) {
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    RenderPipelineManager pipelineManager;
    if (!pipelineManager.initialize(device.getDevice())) {
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    ResourceManager resourceManager;
    if (!resourceManager.initialize(device.getDevice())) {
        resourceManager.shutdown();
        pipelineManager.shutdown();
        commandBufferPool.shutdown();
        swapchainManager.shutdown();
        device.shutdown();
        windowManager.shutdown();
        return 1;
    }

    std::cout << "Subsystem initialization completed.\n";
    std::cout << "Orion is running. Close the window to exit.\n";
    std::cout << "Rendering is not implemented yet, so the window will be blank.\n";

    bool running = true;
    SDL_Event event{};
    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT ||
                (event.type == SDL_WINDOWEVENT &&
                 event.window.event == SDL_WINDOWEVENT_CLOSE)) {
                running = false;
            }
        }

        // Avoid busy-spinning while the renderer is still under development.
        SDL_Delay(16);
    }

    resourceManager.shutdown();
    pipelineManager.shutdown();
    commandBufferPool.shutdown();
    swapchainManager.shutdown();
    device.shutdown();
    windowManager.shutdown();

    std::cout << "Orion shutdown complete.\n";
    return 0;
}
