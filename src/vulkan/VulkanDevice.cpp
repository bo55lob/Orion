#include "vulkan/VulkanDevice.h"

#include <SDL_vulkan.h>

#include <cstring>
#include <iostream>
#include <vector>

namespace {
constexpr const char* VALIDATION_LAYER = "VK_LAYER_KHRONOS_validation";

bool hasInstanceLayer(const char* requestedLayer) {
    uint32_t count = 0;
    if (vkEnumerateInstanceLayerProperties(&count, nullptr) != VK_SUCCESS) return false;
    std::vector<VkLayerProperties> layers(count);
    if (vkEnumerateInstanceLayerProperties(&count, layers.data()) != VK_SUCCESS) return false;
    for (const auto& layer : layers) {
        if (std::strcmp(layer.layerName, requestedLayer) == 0) return true;
    }
    return false;
}

bool hasInstanceExtension(const char* requestedExtension) {
    uint32_t count = 0;
    if (vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr) != VK_SUCCESS) return false;
    std::vector<VkExtensionProperties> extensions(count);
    if (vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data()) != VK_SUCCESS) return false;
    for (const auto& extension : extensions) {
        if (std::strcmp(extension.extensionName, requestedExtension) == 0) return true;
    }
    return false;
}

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void*) {
    const char* level = severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT ? "ERROR" :
        severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT ? "WARNING" : "INFO";
    std::cerr << "[Vulkan " << level << "] "
              << (callbackData && callbackData->pMessage ? callbackData->pMessage : "(no message)")
              << '\n';
    return VK_FALSE;
}

VkResult createDebugMessenger(VkInstance instance, VkDebugUtilsMessengerEXT* messenger) {
    auto createFunction = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
    if (!createFunction) return VK_ERROR_EXTENSION_NOT_PRESENT;

    VkDebugUtilsMessengerCreateInfoEXT info{};
    info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    info.pfnUserCallback = debugCallback;
    return createFunction(instance, &info, nullptr, messenger);
}

void destroyDebugMessenger(VkInstance instance, VkDebugUtilsMessengerEXT messenger) {
    auto destroyFunction = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
    if (destroyFunction && messenger != VK_NULL_HANDLE) destroyFunction(instance, messenger, nullptr);
}

bool supportsSwapchainExtension(VkPhysicalDevice candidate) {
    uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, nullptr) != VK_SUCCESS) {
        return false;
    }

    std::vector<VkExtensionProperties> extensions(count);
    if (vkEnumerateDeviceExtensionProperties(candidate, nullptr, &count, extensions.data()) != VK_SUCCESS) {
        return false;
    }

    for (const auto& extension : extensions) {
        if (std::strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) return true;
    }
    return false;
}
}

bool VulkanDevice::initialize(SDL_Window* window) {
    if (!window) {
        std::cerr << "VulkanDevice requires a valid SDL window.\n";
        return false;
    }

    unsigned int extensionCount = 0;
    if (SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, nullptr) != SDL_TRUE) {
        std::cerr << "SDL_Vulkan_GetInstanceExtensions failed: " << SDL_GetError() << '\n';
        return false;
    }

    std::vector<const char*> extensions(extensionCount);
    if (SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, extensions.data()) != SDL_TRUE) {
        std::cerr << "Could not retrieve SDL Vulkan instance extensions: " << SDL_GetError() << '\n';
        return false;
    }

#ifndef NDEBUG
    validationEnabled = hasInstanceLayer(VALIDATION_LAYER);
    if (!validationEnabled) {
        std::cerr << "Vulkan validation layer unavailable; continuing without validation. "
                     "Install the Vulkan SDK to enable VK_LAYER_KHRONOS_validation.\n";
    }
#endif

    const bool debugUtilsAvailable = hasInstanceExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if (validationEnabled && debugUtilsAvailable) {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    } else if (validationEnabled) {
        std::cerr << "VK_EXT_debug_utils unavailable; validation output may not be visible.\n";
    }

    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Orion";
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "Orion";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.apiVersion = VK_API_VERSION_1_0;

    VkInstanceCreateInfo instanceInfo{};
    instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    instanceInfo.ppEnabledExtensionNames = extensions.data();
    if (validationEnabled) {
        instanceInfo.enabledLayerCount = 1;
        instanceInfo.ppEnabledLayerNames = &VALIDATION_LAYER;
    }

    VkResult result = vkCreateInstance(&instanceInfo, nullptr, &instance);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateInstance failed: " << result << '\n';
        return false;
    }

    if (validationEnabled && debugUtilsAvailable) {
        result = createDebugMessenger(instance, &debugMessenger);
        if (result != VK_SUCCESS) {
            std::cerr << "Could not create Vulkan debug messenger: " << result << '\n';
            shutdown();
            return false;
        }
    }

    if (SDL_Vulkan_CreateSurface(window, instance, &surface) != SDL_TRUE) {
        std::cerr << "SDL_Vulkan_CreateSurface failed: " << SDL_GetError() << '\n';
        shutdown();
        return false;
    }

    uint32_t deviceCount = 0;
    result = vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    if (result != VK_SUCCESS || deviceCount == 0) {
        std::cerr << "No Vulkan physical devices found (result " << result << ").\n";
        shutdown();
        return false;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    result = vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
    if (result != VK_SUCCESS) {
        std::cerr << "vkEnumeratePhysicalDevices failed: " << result << '\n';
        shutdown();
        return false;
    }

    for (VkPhysicalDevice candidate : devices) {
        if (!supportsSwapchainExtension(candidate)) continue;

        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());

        for (uint32_t i = 0; i < familyCount; ++i) {
            if (families[i].queueCount == 0 ||
                (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) continue;

            VkBool32 canPresent = VK_FALSE;
            result = vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &canPresent);
            if (result == VK_SUCCESS && canPresent == VK_TRUE) {
                physicalDevice = candidate;
                graphicsQueueFamilyIndex = i;
                break;
            }
        }
        if (physicalDevice != VK_NULL_HANDLE) break;
    }

    if (physicalDevice == VK_NULL_HANDLE) {
        std::cerr << "No Vulkan device found with a graphics queue, presentation support, and VK_KHR_swapchain.\n";
        shutdown();
        return false;
    }

    const float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = graphicsQueueFamilyIndex;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;

    const char* deviceExtensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo deviceInfo{};
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;
    deviceInfo.enabledExtensionCount = 1;
    deviceInfo.ppEnabledExtensionNames = deviceExtensions;

    result = vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateDevice failed: " << result << '\n';
        shutdown();
        return false;
    }

    vkGetDeviceQueue(device, graphicsQueueFamilyIndex, 0, &graphicsQueue);
    if (graphicsQueue == VK_NULL_HANDLE) {
        std::cerr << "Could not retrieve the Vulkan graphics queue.\n";
        shutdown();
        return false;
    }
    std::cout << "Selected Vulkan device. Validation: "
              << (validationEnabled ? "enabled" : "disabled") << ".\n";
    return true;
}

VkInstance VulkanDevice::getInstance() const { return instance; }
VkSurfaceKHR VulkanDevice::getSurface() const { return surface; }
VkPhysicalDevice VulkanDevice::getPhysicalDevice() const { return physicalDevice; }
VkDevice VulkanDevice::getDevice() const { return device; }
VkQueue VulkanDevice::getGraphicsQueue() const { return graphicsQueue; }
uint32_t VulkanDevice::getGraphicsQueueFamilyIndex() const { return graphicsQueueFamilyIndex; }

void VulkanDevice::shutdown() {
    if (device != VK_NULL_HANDLE) {
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
        graphicsQueue = VK_NULL_HANDLE;
    }
    if (surface != VK_NULL_HANDLE && instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance, surface, nullptr);
        surface = VK_NULL_HANDLE;
    }
    if (instance != VK_NULL_HANDLE) {
        destroyDebugMessenger(instance, debugMessenger);
        debugMessenger = VK_NULL_HANDLE;
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
    physicalDevice = VK_NULL_HANDLE;
    graphicsQueueFamilyIndex = UINT32_MAX;
    validationEnabled = false;
}
