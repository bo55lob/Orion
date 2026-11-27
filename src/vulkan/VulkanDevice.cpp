#include "vulkan/VulkanDevice.h"

#include <iostream>
#include <vector>
<<<<<<< Updated upstream
=======
#include <cstring>

// Global instance variable
VkInstance g_instance = VK_NULL_HANDLE;
>>>>>>> Stashed changes

bool VulkanDevice::initialize() {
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

<<<<<<< Updated upstream
    VkResult result = vkCreateInstance(&instanceInfo, nullptr, &instance);
=======
    // Enable required extensions
    const char* extensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME,
#ifdef _WIN32
        VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
#else
        VK_KHR_XLIB_SURFACE_EXTENSION_NAME,
#endif
    };

    VkInstanceCreateInfo instanceCreateInfo = {};
    instanceCreateInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instanceCreateInfo.pApplicationInfo = &appInfo;
    instanceCreateInfo.enabledExtensionCount = sizeof(extensions) / sizeof(extensions[0]);
    instanceCreateInfo.ppEnabledExtensionNames = extensions;

    VkResult result = vkCreateInstance(&instanceCreateInfo, nullptr, &instance);
>>>>>>> Stashed changes
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateInstance failed: " << result << '\n';
        return false;
    }

<<<<<<< Updated upstream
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
        uint32_t familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());

        for (uint32_t i = 0; i < familyCount; ++i) {
            if (families[i].queueCount > 0 &&
                (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0) {
                physicalDevice = candidate;
                graphicsQueueFamilyIndex = i;
                break;
            }
        }
        if (physicalDevice != VK_NULL_HANDLE) {
=======
    // Enumerate physical devices
    uint32_t deviceCount;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

    if (deviceCount == 0) {
        std::cerr << "No GPUs found" << std::endl;
        return false;
    }

    std::vector<VkPhysicalDevice> physicalDevices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, physicalDevices.data());

    // Select first available discrete GPU (or first GPU if none)
    for (uint32_t i = 0; i < deviceCount; i++) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(physicalDevices[i], &properties);

        // Prefer discrete GPU, but accept any GPU if none found
        if (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            physicalDevice = physicalDevices[i];
>>>>>>> Stashed changes
            break;
        }
    }

    if (physicalDevice == VK_NULL_HANDLE) {
<<<<<<< Updated upstream
        std::cerr << "No Vulkan device with a graphics-capable queue was found.\n";
        shutdown();
        return false;
    }

    const float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueInfo{};
    queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueInfo.queueFamilyIndex = graphicsQueueFamilyIndex;
    queueInfo.queueCount = 1;
    queueInfo.pQueuePriorities = &queuePriority;
=======
        physicalDevice = physicalDevices[0];
    }

    // Get queue family properties to find graphics and present queues
    uint32_t queueFamilyCount;
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, queueFamilies.data());

    uint32_t graphicsQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    uint32_t presentQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

    // Find queue family with graphics support
    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            graphicsQueueFamilyIndex = i;
            break;
        }
    }

    // Find queue family with present support
    VkSurfaceCapabilitiesKHR surfaceCaps = {};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, VK_NULL_HANDLE, &surfaceCaps);

    for (uint32_t i = 0; i < queueFamilyCount; i++) {
        if (vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, i, VK_NULL_HANDLE) != VK_FALSE) {
            presentQueueFamilyIndex = i;
            break;
        }
    }

    // Use same queue family if possible for both graphics and present
    if (graphicsQueueFamilyIndex != VK_QUEUE_FAMILY_IGNORED && 
        presentQueueFamilyIndex == VK_QUEUE_FAMILY_IGNORED) {
        presentQueueFamilyIndex = graphicsQueueFamilyIndex;
    }

    // Create queue
    std::vector<float> queuePriorities(1, 1.0f);
    VkDeviceQueueCreateInfo queueCreateInfo = {};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = graphicsQueueFamilyIndex;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = queuePriorities.data();

    // Create logical device
    VkDeviceCreateInfo deviceCreateInfo = {};
    deviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceCreateInfo.queueCreateInfoCount = 1;
    deviceCreateInfo.pQueueCreateInfos = &queueCreateInfo;
    deviceCreateInfo.enabledExtensionCount = 0;
    deviceCreateInfo.enabledLayerCount = 0;

    result = vkCreateDevice(physicalDevice, &deviceCreateInfo, nullptr, &device);
    if (result != VK_SUCCESS) {
        std::cerr << "Failed to create Vulkan device" << std::endl;
        return false;
    }

    // Get graphics queue
    vkGetDeviceQueue(device, graphicsQueueFamilyIndex, 0, &graphicsQueue);

    graphicsQueueFamilyIndex = graphicsQueueFamilyIndex;
    presentQueueFamilyIndex = presentQueueFamilyIndex;
>>>>>>> Stashed changes

    VkDeviceCreateInfo deviceInfo{};
    deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueInfo;

    result = vkCreateDevice(physicalDevice, &deviceInfo, nullptr, &device);
    if (result != VK_SUCCESS) {
        std::cerr << "vkCreateDevice failed: " << result << '\n';
        shutdown();
        return false;
    }

    // Queue indices are zero-based; the created queue is queue 0.
    vkGetDeviceQueue(device, graphicsQueueFamilyIndex, 0, &graphicsQueue);
    return graphicsQueue != VK_NULL_HANDLE;
}

VkInstance VulkanDevice::getInstance() const {
    return instance;
}

VkPhysicalDevice VulkanDevice::getPhysicalDevice() const {
    return physicalDevice;
}

VkDevice VulkanDevice::getDevice() const {
    return device;
}

VkQueue VulkanDevice::getGraphicsQueue() const {
    return graphicsQueue;
}

uint32_t VulkanDevice::getGraphicsQueueFamilyIndex() const {
    return graphicsQueueFamilyIndex;
}

uint32_t VulkanDevice::getPresentQueueFamilyIndex() const {
    return presentQueueFamilyIndex;
}

void VulkanDevice::shutdown() {
<<<<<<< Updated upstream
    if (device != VK_NULL_HANDLE) {
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
        graphicsQueue = VK_NULL_HANDLE;
    }
    if (instance != VK_NULL_HANDLE) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
    physicalDevice = VK_NULL_HANDLE;
    graphicsQueueFamilyIndex = UINT32_MAX;
=======
    if (device) {
        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }
    if (instance) {
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }
>>>>>>> Stashed changes
}
