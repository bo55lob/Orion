#pragma once

#include <array>
#include <cstdint>
#include <iostream>
#include <vulkan/vulkan.h>

// Optional, non-blocking GPU timing for the graphics work in each frame.
// Each in-flight frame owns a pair of queries so the CPU never reads a query
// until that frame's fence has signalled.
class GpuProfiler {
public:
    bool initialize(VkPhysicalDevice physicalDevice, VkDevice logicalDevice,
                    uint32_t graphicsQueueFamilyIndex, uint32_t framesInFlight) {
        device = logicalDevice;
        frameCount = framesInFlight;
        if (physicalDevice == VK_NULL_HANDLE || device == VK_NULL_HANDLE ||
            frameCount == 0 || frameCount > MAX_FRAMES) {
            std::cerr << "GPU profiler disabled: invalid Vulkan setup.\n";
            return true;
        }

        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(physicalDevice, &properties);
        timestampPeriodNanoseconds = properties.limits.timestampPeriod;
        if (timestampPeriodNanoseconds <= 0.0f) {
            std::cout << "GPU timestamp profiling unsupported by this device.\n";
            return true;
        }

        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, nullptr);
        if (graphicsQueueFamilyIndex >= familyCount) {
            std::cout << "GPU timestamp profiling disabled: graphics queue family unavailable.\n";
            return true;
        }
        std::array<VkQueueFamilyProperties, 1> unused{};
        (void)unused;
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, families.data());
        timestampValidBits = families[graphicsQueueFamilyIndex].timestampValidBits;
        if (timestampValidBits == 0 && properties.limits.timestampComputeAndGraphics == VK_FALSE) {
            std::cout << "GPU timestamp profiling unsupported by the graphics queue.\n";
            return true;
        }
        if (timestampValidBits == 0) timestampValidBits = 64;

        VkQueryPoolCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        createInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
        createInfo.queryCount = frameCount * 2;
        if (vkCreateQueryPool(device, &createInfo, nullptr, &queryPool) != VK_SUCCESS) {
            std::cerr << "GPU timestamp query pool creation failed; GPU profiling disabled.\n";
            queryPool = VK_NULL_HANDLE;
            return true;
        }

        enabled = true;
        std::cout << "GPU timestamp profiling enabled.\n";
        return true;
    }

    // Call after waiting for this frame slot's fence. Never blocks for GPU work.
    void collect(uint32_t frameIndex) {
        if (!enabled || frameIndex >= frameCount) return;
        const uint32_t firstQuery = frameIndex * 2;
        uint64_t timestamps[2]{};
        const VkResult result = vkGetQueryPoolResults(
            device, queryPool, firstQuery, 2, sizeof(timestamps), timestamps,
            sizeof(uint64_t), VK_QUERY_RESULT_64_BIT);
        if (result != VK_SUCCESS) return;

        uint64_t delta = timestamps[1] - timestamps[0];
        if (timestampValidBits < 64) {
            const uint64_t mask = (uint64_t{1} << timestampValidBits) - 1;
            delta = (timestamps[1] - timestamps[0]) & mask;
        }
        lastMilliseconds = static_cast<double>(delta) *
            static_cast<double>(timestampPeriodNanoseconds) / 1000000.0;
        hasSample = true;
    }

    void begin(VkCommandBuffer commandBuffer, uint32_t frameIndex) const {
        if (!enabled || frameIndex >= frameCount) return;
        const uint32_t firstQuery = frameIndex * 2;
        vkCmdResetQueryPool(commandBuffer, queryPool, firstQuery, 2);
        vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            queryPool, firstQuery);
    }

    void end(VkCommandBuffer commandBuffer, uint32_t frameIndex) const {
        if (!enabled || frameIndex >= frameCount) return;
        vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
            queryPool, frameIndex * 2 + 1);
    }

    bool isEnabled() const { return enabled; }
    bool hasResult() const { return hasSample; }
    double getLastMilliseconds() const { return lastMilliseconds; }

    void shutdown() {
        if (device != VK_NULL_HANDLE && queryPool != VK_NULL_HANDLE) {
            vkDestroyQueryPool(device, queryPool, nullptr);
        }
        queryPool = VK_NULL_HANDLE;
        device = VK_NULL_HANDLE;
        enabled = false;
        hasSample = false;
    }

private:
    static constexpr uint32_t MAX_FRAMES = 8;
    VkDevice device = VK_NULL_HANDLE;
    VkQueryPool queryPool = VK_NULL_HANDLE;
    uint32_t frameCount = 0;
    uint32_t timestampValidBits = 64;
    float timestampPeriodNanoseconds = 0.0f;
    double lastMilliseconds = 0.0;
    bool enabled = false;
    bool hasSample = false;
};
