#include "skybox.h"
#include <cstdint>
#include <cstddef>
#include <vulkan/vulkan_core.h>
#define VMA_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define TINYGLTF_IMPLEMENTATION
#include "renderer_util.h"
#include "../error_handler/error_handler.h"
#include <set>
#include <map>
#include <limits>
#include <algorithm>
#include <string>
#include <fstream>
#include <thread>
#include <iostream>
#include <stdexcept>
#include <glm/gtc/quaternion.hpp>

#ifdef __APPLE__
#ifndef TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
#define TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
#endif
#endif

#define SHADOW_MAP_WIDTH 2048
#define SHADOW_MAP_HEIGHT 2048

std::vector<const char *> getRequiredExtensions(bool isDebug);

std::vector<const char *> required_extensions;

#ifndef TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
const std::vector<const char *> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    VK_EXT_NESTED_COMMAND_BUFFER_EXTENSION_NAME
};
#endif

#ifdef TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
const std::vector<const char *> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};
#endif

void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT &createInfo, PFN_vkDebugUtilsMessengerCallbackEXT debugCallback)
{
    createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    createInfo.pfnUserCallback = debugCallback;
}

/*CREATION AN INSTANCE*/
void createInstance(const char *appName, VkInstance *instance, PFN_vkDebugUtilsMessengerCallbackEXT debugCallback, const std::vector<const char *> &validationLayers, bool isDebug)
{
    required_extensions = getRequiredExtensions(isDebug);

    VkApplicationInfo appInfo{};
    VkInstanceCreateInfo createInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = appName;
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "tiny engine";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_0;

    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    auto extensions = required_extensions;

#ifdef __APPLE__
    extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#endif

    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
    if (isDebug)
    {
        createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
        createInfo.ppEnabledLayerNames = validationLayers.data();

        populateDebugMessengerCreateInfo(debugCreateInfo, debugCallback);
        createInfo.pNext = (VkDebugUtilsMessengerCreateInfoEXT *)&debugCreateInfo;
    }
    else
    {
        createInfo.enabledLayerCount = 0;
        createInfo.pNext = nullptr;
    }

    VkResult res = vkCreateInstance(&createInfo, nullptr, instance);
    if (res != VK_SUCCESS)
        err("Failed to create instance", res);
}
/*VMA*/
void createAllocator(VmaAllocator *allocator, VkInstance instance, VkPhysicalDevice physical_device, VkDevice device)
{
    VmaAllocatorCreateInfo allocatorInfo{};
    allocatorInfo.physicalDevice = physical_device;
    allocatorInfo.device = device;
    allocatorInfo.instance = instance;

    vmaCreateAllocator(&allocatorInfo, allocator);
}

/*VALIDATION LAYERS*/
void setupDebugMessenger(VkInstance instance, VkDebugUtilsMessengerEXT *outMessenger,
                         PFN_vkDebugUtilsMessengerCallbackEXT debugCallback)
{

    if (!outMessenger || !debugCallback)
        return;

    VkDebugUtilsMessengerCreateInfoEXT createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                                 VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                 VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    createInfo.pfnUserCallback = debugCallback;
    createInfo.pUserData = nullptr;

    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");

    if (func != nullptr)
    {
        if (func(instance, &createInfo, nullptr, outMessenger) != VK_SUCCESS)
        {
            err("Failed to set up debug messenger!", 1);
        }
    }
    else
    {
        err("Could not load vkCreateDebugUtilsMessengerEXT", 1);
    }
}

/*UTILS*/
std::vector<const char *> getRequiredExtensions(bool isDebug)
{
    uint32_t glfwExtensionCount = 0;
    const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    std::vector<const char *> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

    if (isDebug)
    {
        extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

#ifdef _WIN32
    extensions.push_back("VK_KHR_win32_surface");
#elif __linux__
    if (std::getenv("WAYLAND_DISPLAY") != nullptr)
        extensions.push_back("VK_KHR_wayland_surface");
    else
        extensions.push_back("VK_KHR_xcb_surface");
#elif __APPLE__
    extensions.push_back("VK_MVK_macos_surface");
#endif

    extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
    extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    extensions.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);

    return extensions;
}

static EnvSun extractSunFromEquirect(const float* px, int w, int h)
{
    auto lum = [](glm::vec3 c){ return glm::dot(c, glm::vec3(0.2126f, 0.7152f, 0.0722f)); };

    float maxL = 0.0f;
    for (int i = 0; i < w * h; ++i)
        maxL = std::max(maxL, lum({px[4*i], px[4*i+1], px[4*i+2]}));

    const float threshold = 0.9f * maxL;

    glm::vec3 sumDir(0), sumCol(0);
    float sumW = 0.0f;
    for (int y = 0; y < h; ++y) {
        float phi = ((y + 0.5f) / h - 0.5f) * glm::pi<float>();
        float cosPhi = std::cos(phi);
        for (int x = 0; x < w; ++x) {
            float theta = ((x + 0.5f) / w - 0.5f) * 2.0f * glm::pi<float>();
            glm::vec3 c(px[4*(y*w+x)], px[4*(y*w+x)+1], px[4*(y*w+x)+2]);
            float L = lum(c);
            if (L < threshold) continue;

            glm::vec3 dir(cosPhi * std::cos(theta), std::sin(phi), cosPhi * std::sin(theta));
            float wgt = L * cosPhi;
            sumDir += dir * wgt;
            sumCol += c * wgt;
            sumW   += wgt;
        }
    }
    EnvSun s;
    if (sumW > 0.0f) {
        s.toSun = glm::normalize(sumDir);
        s.color = sumCol / sumW;
    }
    return s;
}

QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface)
{
    QueueFamilyIndices indices;

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

    int i = 0;
    for (const auto &queueFamily : queueFamilies)
    {
        if (queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT)
        {
            indices.graphicsFamily = i;
        }

        VkBool32 presentSupport = false;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

        if (presentSupport)
        {
            indices.presentFamily = i;
        }

        if (indices.isComplete())
        {
            break;
        }

        ++i;
    }

    return indices;
}

uint32_t findMemoryType(uint32_t type_filter, VkMemoryPropertyFlags properties, VkPhysicalDevice physical_device)
{
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physical_device, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((type_filter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
        {
            return i;
        }
    }

    err("Failed to find suitable memory type", 0);
    return 0;
}

SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device, VkSurfaceKHR surface)
{
    SwapChainSupportDetails details;

    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities);

    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);

    if (formatCount != 0)
    {
        details.formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats.data());
    }
    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);

    if (presentModeCount != 0)
    {
        details.presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, details.presentModes.data());
    }

    return details;
}

VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR> &availableFormats)
{
    for (const auto &availableFormat : availableFormats)
    {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            return availableFormat;
        }
    }

    return availableFormats[0];
}

VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR> &availablePresentModes)
{
    for (const auto &availablePresentMode : availablePresentModes)
    {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR)
        {
            return availablePresentMode;
        }
    }

    return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR &capabilities, GLFWwindow *window)
{
    if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
    {
        return capabilities.currentExtent;
    }
    else
    {
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);

        VkExtent2D actualExtent = {
            static_cast<uint32_t>(width),
            static_cast<uint32_t>(height)};

        actualExtent.width = std::clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        actualExtent.height = std::clamp(actualExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

        return actualExtent;
    }
}

std::optional<std::vector<std::string>> checkDeviceExtensionSupport(VkPhysicalDevice device)
{
    uint32_t extensionCount = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    if (extensionCount > 0)
    {
        vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());
    }

    std::set<std::string> requiredExtensions;
    for (const auto &ext : deviceExtensions)
    {
        requiredExtensions.emplace(ext);
    }

    for (const auto &prop : availableExtensions)
    {
        requiredExtensions.erase(prop.extensionName);
    }

    if (!requiredExtensions.empty())
    {
        std::vector<std::string> missing_extensions(requiredExtensions.begin(), requiredExtensions.end());
        return missing_extensions;
    }

    return std::nullopt;
}

int rateDeviceSuitablity(VkPhysicalDevice device, VkSurfaceKHR surface)
{
    VkPhysicalDeviceProperties deviceProperties;
    VkPhysicalDeviceFeatures deviceFeatures;
    vkGetPhysicalDeviceProperties(device, &deviceProperties);
    vkGetPhysicalDeviceFeatures(device, &deviceFeatures);

    QueueFamilyIndices indices = findQueueFamilies(device, surface);

    auto missing = checkDeviceExtensionSupport(device);
    if (missing.has_value())
    {
        std::string msg = "Missing extensions:";
        for (const auto &ext : missing.value())
        {
            msg += " ";
            msg += ext;
        }
        err(msg.c_str(), 1);
    }

    bool swapChainAdequate = false;
    SwapChainSupportDetails swapChainSupport = querySwapChainSupport(device, surface);
    swapChainAdequate = !swapChainSupport.formats.empty() && !swapChainSupport.presentModes.empty();

    VkPhysicalDeviceFeatures supportedFeatures;
    vkGetPhysicalDeviceFeatures(device, &supportedFeatures);

    if (!indices.isComplete() || !swapChainAdequate || !supportedFeatures.samplerAnisotropy)
        return 0;

    int score = 0;
    if (deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        score += 1000;

    score += deviceProperties.limits.maxImageDimension2D;

    return score;
}

VkCommandBuffer beginSingleTimeCommands(VkCommandPool command_pool, VkDevice device)
{
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = command_pool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    return commandBuffer;
}

void endSingleTimeCommands(VkCommandBuffer command_buffer, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device)
{
    vkEndCommandBuffer(command_buffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &command_buffer;

    vkQueueSubmit(graphics_queue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(graphics_queue);

    vkFreeCommandBuffers(device, command_pool, 1, &command_buffer);
}

void copyBuffer(VkBuffer src_buffer, VkBuffer dst_buffer, VkDeviceSize size, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device)
{
    VkCommandBuffer commandBuffer = beginSingleTimeCommands(command_pool, device);

    VkBufferCopy copyRegion{};
    copyRegion.size = size;
    vkCmdCopyBuffer(commandBuffer, src_buffer, dst_buffer, 1, &copyRegion);

    endSingleTimeCommands(commandBuffer, command_pool, graphics_queue, device);
}

void copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device)
{
    VkCommandBuffer commandBuffer = beginSingleTimeCommands(command_pool, device);

    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;

    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.layerCount = 1;

    region.imageOffset = {0, 0, 0};
    region.imageExtent = {
        width,
        height,
        1};

    vkCmdCopyBufferToImage(commandBuffer, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    endSingleTimeCommands(commandBuffer, command_pool, graphics_queue, device);
}

bool hasStencilComponent(VkFormat format)
{
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
}

void transitionImageLayout(VkImage image, VkFormat format, VkImageLayout old_layout, VkImageLayout new_layout, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device)
{
    VkCommandBuffer commandBuffer = beginSingleTimeCommands(command_pool, device);

    VkImageMemoryBarrier barrier{};

    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = old_layout;
    barrier.newLayout = new_layout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;

    VkPipelineStageFlags sourceStage;
    VkPipelineStageFlags destinationStage;

    if (new_layout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL)
    {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        if (hasStencilComponent(format))
            barrier.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
    }
    else
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;

    if (old_layout == VK_IMAGE_LAYOUT_UNDEFINED && new_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    }
    else if (old_layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && new_layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    }
    else if (old_layout == VK_IMAGE_LAYOUT_UNDEFINED && new_layout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL)
    {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        destinationStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    }
    else
        throw std::invalid_argument("unsupported layout transition!");

    vkCmdPipelineBarrier(
        commandBuffer,
        sourceStage, destinationStage,
        0,
        0, nullptr,
        0, nullptr,
        1, &barrier);

    endSingleTimeCommands(commandBuffer, command_pool, graphics_queue, device);
}

void createImage(uint32_t width, uint32_t height, VkFormat format, VkSampleCountFlagBits sample_count, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties, VkImage &image, VmaAllocation &image_memory, VmaAllocator allocator, uint32_t mip_levels=1)
{
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = mip_levels;
    imageInfo.arrayLayers = 1;
    imageInfo.format = format;
    imageInfo.tiling = tiling;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = usage;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.samples = sample_count;

    VmaAllocationCreateInfo allocInfo{};
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocInfo.requiredFlags = properties;

    VkResult res = vmaCreateImage(allocator, &imageInfo, &allocInfo, &image, &image_memory, nullptr);
    if (res != VK_SUCCESS)
        err("Failed to create image", res);
}

VkFormat findSupportedFormat(const std::vector<VkFormat> &candidates, VkImageTiling tiling, VkFormatFeatureFlags features, VkPhysicalDevice physical_device)
{
    for (VkFormat format : candidates)
    {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(physical_device, format, &props);

        if (tiling == VK_IMAGE_TILING_LINEAR && (props.linearTilingFeatures & features) == features)
            return format;
        else if (tiling == VK_IMAGE_TILING_OPTIMAL && (props.optimalTilingFeatures & features))
            return format;
    }
    err("Failed to find supported format", 1);
    return VK_FORMAT_UNDEFINED;
}

VkFormat findDepthFormat(VkPhysicalDevice physical_device)
{
    return findSupportedFormat({VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT}, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT, physical_device);
}

VkSampleCountFlagBits getMaxUsableSampleCount(VkPhysicalDevice physical_device)
{
    VkPhysicalDeviceProperties physicalDeviceProperties;
    vkGetPhysicalDeviceProperties(physical_device, &physicalDeviceProperties);

    VkSampleCountFlags counts = physicalDeviceProperties.limits.framebufferColorSampleCounts & physicalDeviceProperties.limits.framebufferDepthSampleCounts;
    if (counts & VK_SAMPLE_COUNT_64_BIT)
    {
        return VK_SAMPLE_COUNT_64_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_32_BIT)
    {
        return VK_SAMPLE_COUNT_32_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_16_BIT)
    {
        return VK_SAMPLE_COUNT_16_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_8_BIT)
    {
        return VK_SAMPLE_COUNT_8_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_4_BIT)
    {
        return VK_SAMPLE_COUNT_4_BIT;
    }
    if (counts & VK_SAMPLE_COUNT_2_BIT)
    {
        return VK_SAMPLE_COUNT_2_BIT;
    }

    return VK_SAMPLE_COUNT_1_BIT;
}

/*PICK PHYSICAL DEVICE*/
void pickPhysicalDevice(VkInstance *instance, VkPhysicalDevice *physical_device, VkSurfaceKHR surface, bool isDebug)
{
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(*instance, &deviceCount, nullptr);

    if (deviceCount == 0)
    {
        err("Failed to find GPUs with Vulkan support", 1);
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(*instance, &deviceCount, devices.data());

    // ordered map automatically sort candidates by increasing score
    std::multimap<int, VkPhysicalDevice> candidates;

    for (const auto &device : devices)
    {
        int score = rateDeviceSuitablity(device, surface);
        candidates.insert(std::make_pair(score, device));
    }

    if (candidates.rbegin()->first > 0)
    {
        *physical_device = candidates.rbegin()->second;
    }
    else
        err("Failed to find suitable GPU", 1);

    if (isDebug)
    {
        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(*physical_device, &deviceProperties);
        std::cout << "[DEBUG] picked GPU: " << deviceProperties.deviceName << std::endl;
    }
}

/*CREATION LOGICAL DEVICE*/
void createLogicalDevice(VkQueue *graphicsQueue, VkQueue *presentQueue, VkDevice *device, VkPhysicalDevice *physical_device, const std::vector<const char *> &validationLayers, VkSurfaceKHR surface, bool isDebug)
{
    QueueFamilyIndices indices = findQueueFamilies(*physical_device, surface);

    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    std::set<uint32_t> uniqueQueueFamilies = {indices.graphicsFamily.value(), indices.presentFamily.value()};

    float queuePriority = 1.0f;
    for (uint32_t queueFamily : uniqueQueueFamilies)
    {
        VkDeviceQueueCreateInfo queueCreateInfo{};
        queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queueCreateInfo.queueFamilyIndex = queueFamily;
        queueCreateInfo.queueCount = 1;
        queueCreateInfo.pQueuePriorities = &queuePriority;
        queueCreateInfos.push_back(queueCreateInfo);
    }

    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures.samplerAnisotropy = VK_TRUE;

    VkPhysicalDeviceNestedCommandBufferFeaturesEXT nestedCmdBufFeatures = {};
    nestedCmdBufFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_NESTED_COMMAND_BUFFER_FEATURES_EXT;
    nestedCmdBufFeatures.nestedCommandBuffer = VK_TRUE;

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

    createInfo.pNext = &nestedCmdBufFeatures;

    createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();

    createInfo.pEnabledFeatures = &deviceFeatures;

    createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    createInfo.enabledLayerCount = 0;
    // if (isDebug)
    // {
    //     createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
    //     createInfo.ppEnabledLayerNames = validationLayers.data();
    // }
    // else
    //     createInfo.enabledLayerCount = 0;

    if (vkCreateDevice(*physical_device, &createInfo, nullptr, device) != VK_SUCCESS)
        err("Failed to create logical device", 1);

    vkGetDeviceQueue(*device, indices.graphicsFamily.value(), 0, graphicsQueue);
    vkGetDeviceQueue(*device, indices.presentFamily.value(), 0, presentQueue);
}

/*CREATION OF SWAPCHAIN*/
void createSwapChain(VkDevice device, VkPhysicalDevice physical_device, GLFWwindow *window, VkSurfaceKHR surface, VkSwapchainKHR *swap_chain, std::vector<VkImage> &swap_chain_images, VkFormat *format, VkExtent2D *swap_chain_extent)
{
    SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physical_device, surface);

    VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
    VkPresentModeKHR presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);
    VkExtent2D extent = chooseSwapExtent(swapChainSupport.capabilities, window);

    *format = surfaceFormat.format;
    *swap_chain_extent = extent;

    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;

    if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount)
    {
        imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;
    createInfo.minImageCount = imageCount;
    createInfo.imageFormat = surfaceFormat.format;
    createInfo.imageColorSpace = surfaceFormat.colorSpace;
    createInfo.imageExtent = extent;
    createInfo.imageArrayLayers = 1;
    createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

    QueueFamilyIndices indices = findQueueFamilies(physical_device, surface);
    uint32_t queueFamilyIndices[] = {indices.graphicsFamily.value(), indices.presentFamily.value()};

    if (indices.graphicsFamily != indices.presentFamily)
    {
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    }
    else
    {
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        createInfo.queueFamilyIndexCount = 0;
        createInfo.pQueueFamilyIndices = nullptr;
    }

    createInfo.preTransform = swapChainSupport.capabilities.currentTransform;
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    createInfo.presentMode = presentMode;
    createInfo.clipped = VK_TRUE;
    createInfo.oldSwapchain = VK_NULL_HANDLE;

    VkResult res = vkCreateSwapchainKHR(device, &createInfo, nullptr, swap_chain);
    if (res != VK_SUCCESS)
    {
        err("Failed to create swapchain", res);
    }

    vkGetSwapchainImagesKHR(device, *swap_chain, &imageCount, nullptr);
    swap_chain_images.resize(imageCount);
    vkGetSwapchainImagesKHR(device, *swap_chain, &imageCount, swap_chain_images.data());

    *format = surfaceFormat.format;
    *swap_chain_extent = extent;
}

void createImageViews(std::vector<VkImageView> &swap_chain_image_views, std::vector<VkImage> &swap_chain_images, VkFormat format, VkDevice device)
{
    swap_chain_image_views.resize(swap_chain_images.size());
    if (swap_chain_image_views.empty())
        err("Swapchain images is empty", 0);
    for (size_t i = 0; i < swap_chain_images.size(); ++i)
    {

        VkImageViewCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        createInfo.image = swap_chain_images[i];
        createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        createInfo.format = format;
        createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
        createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        createInfo.subresourceRange.baseMipLevel = 0;
        createInfo.subresourceRange.levelCount = 1;
        createInfo.subresourceRange.baseArrayLayer = 0;
        createInfo.subresourceRange.layerCount = 1;

        VkResult res = vkCreateImageView(device, &createInfo, nullptr, &swap_chain_image_views[i]);
        if (res != VK_SUCCESS)
            err("Failed to create image views", res);
    }
}

void createShaderModule(const std::vector<char> &code, VkShaderModule *shader_module, VkDevice device)
{
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    createInfo.pCode = reinterpret_cast<const uint32_t *>(code.data());

    VkResult res = vkCreateShaderModule(device, &createInfo, nullptr, shader_module);
    if (res != VK_SUCCESS)
        err("Failed to create shader module", res);
}

void createGraphicsPipeline(const std::string vertex_shader_path, const std::string frag_shader_path, VkShaderModule *vert_shader_module, VkShaderModule *frag_shader_module, VkDescriptorSetLayout *descriptor_set_layout, std::vector<VkDynamicState> dynamic_states, VkViewport *viewport, VkRect2D *scissor, VkExtent2D extent, VkRenderPass *render_pass, VkPipelineLayout *pipeline_layout, VkPipeline *pipeline, VkSampleCountFlagBits msaa_samples, VkDevice device)
{
    auto vertShaderCode = readFile(vertex_shader_path);
    auto fragShaderCode = readFile(frag_shader_path);

    createShaderModule(vertShaderCode, vert_shader_module, device);
    createShaderModule(fragShaderCode, frag_shader_module, device);

    VkPipelineShaderStageCreateInfo vertShaderStageCreateInfo{};
    vertShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageCreateInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageCreateInfo.module = *vert_shader_module;
    vertShaderStageCreateInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageCreateInfo{};
    fragShaderStageCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageCreateInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageCreateInfo.module = *frag_shader_module;
    fragShaderStageCreateInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageCreateInfo, fragShaderStageCreateInfo};

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamic_states.size());
    dynamicState.pDynamicStates = dynamic_states.data();

    auto bindingDescription = Vertex::getBindingDescription();
    auto attributeDescription = Vertex::getAttributeDescriptions();

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescription.size());
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescription.data();

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    viewport->x = 0.0f;
    viewport->y = 0.0f;
    viewport->width = (float)extent.width;
    viewport->height = (float)extent.height;
    viewport->minDepth = 0.0f;
    viewport->maxDepth = 1.0f;

    scissor->offset = {0, 0};
    scissor->extent = extent;

    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamic_states.size());
    dynamicState.pDynamicStates = dynamic_states.data();

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = scissor;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;
    rasterizer.depthBiasConstantFactor = 0.0f;
    rasterizer.depthBiasClamp = 0.0f;
    rasterizer.depthBiasSlopeFactor = 0.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = msaa_samples; 
    multisampling.minSampleShading = 1.0f;
    multisampling.pSampleMask = nullptr;
    multisampling.alphaToCoverageEnable = VK_FALSE;
    multisampling.alphaToOneEnable = VK_FALSE;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;
    colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
    colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.logicOp = VK_LOGIC_OP_COPY;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;
    colorBlending.blendConstants[0] = 0.0f;
    colorBlending.blendConstants[1] = 0.0f;
    colorBlending.blendConstants[2] = 0.0f;
    colorBlending.blendConstants[3] = 0.0f;

    VkPushConstantRange range = {};
    range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    range.offset = 0;
    range.size = sizeof(_PushConstantsData);

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = descriptor_set_layout;
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &range;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.minDepthBounds = 0.0f;
    depthStencil.maxDepthBounds = 1.0f;
    depthStencil.stencilTestEnable = VK_FALSE;
    depthStencil.front = {};
    depthStencil.back = {};


    VkResult res = vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, pipeline_layout);
    if (res != VK_SUCCESS)
        err("Failed to create pipeline layout", res);

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = *pipeline_layout;
    pipelineInfo.renderPass = *render_pass;
    pipelineInfo.subpass = 0;
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
    pipelineInfo.basePipelineIndex = -1;

    res = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, pipeline);
    if (res != VK_SUCCESS)
        err("Failed to create graphics pipeline", res);
}
std::vector<char> readFile(const std::string &filename)
{
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if (!file.is_open())
        err((std::string("Failed to open file: ") + filename).c_str(), 0);

    size_t fileSize = (size_t)file.tellg();
    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);
    file.close();

    return buffer;
}

void createRenderPass(VkRenderPass *render_pass, VkPipelineLayout *pipeline_layout, VkFormat swap_chain_image_format, VkSampleCountFlagBits msaa_samples, VkPhysicalDevice physical_device, VkDevice device)
{
    VkAttachmentDescription colorAttachment{};

    colorAttachment.format = swap_chain_image_format;
    colorAttachment.samples = msaa_samples;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription colorAttachmentResolve{};
    colorAttachmentResolve.format = swap_chain_image_format;
    colorAttachmentResolve.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachmentResolve.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachmentResolve.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachmentResolve.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachmentResolve.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachmentResolve.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachmentResolve.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorAttachmentResolveRef{};
    colorAttachmentResolveRef.attachment = 2;
    colorAttachmentResolveRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = findDepthFormat(physical_device);
    depthAttachment.samples = msaa_samples;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 1;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;
    subpass.pResolveAttachments = &colorAttachmentResolveRef;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    std::array<VkAttachmentDescription, 3> attachments = {colorAttachment, depthAttachment, colorAttachmentResolve};

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    VkResult res = vkCreateRenderPass(device, &renderPassInfo, nullptr, render_pass);
    if (res != VK_SUCCESS)
        err("Failed to create render pass", res);
}

void createFramebuffers(std::vector<VkFramebuffer> &framebuffers, std::vector<VkImageView> &swap_chain_image_views, VkRenderPass render_pass, VkExtent2D extent, VkImageView color_image_view, VkImageView depth_image_view, VkDevice device)
{
    framebuffers.resize(swap_chain_image_views.size());
    VkResult res;
    for (size_t i = 0; i < swap_chain_image_views.size(); ++i)
    {
        std::array<VkImageView, 3> attachments = {
            color_image_view,
            depth_image_view,
            swap_chain_image_views[i]
        };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = render_pass;
        framebufferInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
        framebufferInfo.pAttachments = attachments.data();
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;

        res = vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffers[i]);
        if (res != VK_SUCCESS)
        {
            err("Failed to create framebuffers", res);
        }
    }
}

void createCommandPool(VkCommandPool *command_pool, VkSurfaceKHR surface, VkPhysicalDevice physical_device, VkDevice device)
{
    QueueFamilyIndices queueFamilyIndices = findQueueFamilies(physical_device, surface);

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = queueFamilyIndices.graphicsFamily.value();

    VkResult res = vkCreateCommandPool(device, &poolInfo, nullptr, command_pool);
    if (res != VK_SUCCESS)
        err("Failed to create command pool", res);
}

void createCommandBuffers(std::vector<VkCommandBuffer> &command_buffers, VkCommandPool command_pool, int MAX_FRAMES_IN_FLIGHT, VkDevice device)
{
    command_buffers.resize(MAX_FRAMES_IN_FLIGHT);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = command_pool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = static_cast<uint32_t>(command_buffers.size());

    VkResult res = vkAllocateCommandBuffers(device, &allocInfo, command_buffers.data());
    if (res != VK_SUCCESS)
    {
        err("Failed to allocate command buffers", res);
    }
}

void createSecondaryCommandBuffers(std::vector<VkCommandBuffer> &command_buffers, VkCommandPool command_pool, int count, VkDevice device)
{
    command_buffers.resize(count);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = command_pool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_SECONDARY;
    allocInfo.commandBufferCount = count;

    VkResult res = vkAllocateCommandBuffers(device, &allocInfo, command_buffers.data());
    if (res != VK_SUCCESS)
    {
        err("Failed to allocate command buffers", res);
    }
}

#ifndef TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
void recordSecondary(ThreadData *thread, const std::vector<_Object> &objects, const VkExtent2D &extent, const VkRenderPass &render_pass, const VkFramebuffer &framebuffer, const VkPipeline &graphics_pipeline, const VkPipelineLayout &pipeline_layout, uint32_t current_frame, const _SceneData &scene_data, VkDevice device, typename std::vector<_Object>::const_iterator start, typename std::vector<_Object>::const_iterator end)
{
    VkCommandBuffer cmd = thread->command_buffers[current_frame];

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT | VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT;

    VkCommandBufferInheritanceInfo inheritanceInfo{};
    inheritanceInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_INHERITANCE_INFO;
    inheritanceInfo.renderPass = render_pass;
    inheritanceInfo.framebuffer = framebuffer;

    beginInfo.pInheritanceInfo = &inheritanceInfo;

    vkResetCommandBuffer(cmd, 0);
    vkBeginCommandBuffer(cmd, &beginInfo);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline);

    VkViewport viewport{};
    viewport.x = 0.f;
    viewport.y = 0.f;
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.f;
    viewport.maxDepth = 1.f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = extent;
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    glm::mat4 vp = glm::transpose(scene_data.proj * scene_data.view);

    std::array<glm::vec4, 6> frustumPlanes;

    frustumPlanes[0] = vp[3] + vp[0];
    frustumPlanes[1] = vp[3] - vp[0];
    frustumPlanes[2] = vp[3] + vp[1];
    frustumPlanes[3] = vp[3] - vp[1];
    frustumPlanes[4] = vp[3] + vp[2];
    frustumPlanes[5] = vp[3] - vp[2];

    for (auto& p : frustumPlanes) {
        float length = glm::length(glm::vec3(p));
        p /= length;
    }
    
    for (auto it = start; it != end; ++it)
    {

        if(!it->is_alive)
            continue;

        glm::vec3 worldCenter = glm::vec3(it->pc_data.model * glm::vec4(it->localCenter, 1.0f));

        float sx = glm::length(glm::vec3(it->pc_data.model[0]));
        float sy = glm::length(glm::vec3(it->pc_data.model[1]));
        float sz = glm::length(glm::vec3(it->pc_data.model[2]));
        float worldRadius = it->localRadius * std::max({sx, sy, sz});

        bool visible = true;
        for (const auto& p : frustumPlanes) {
            if (glm::dot(glm::vec3(p), worldCenter) + p.w < -worldRadius) {
                visible = false;
                break;
            }
        }

        if (!visible) continue;

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 0, 1, &scene_data.descriptorSets[current_frame * scene_data.descriptorStride + it->dc_index], 0, nullptr);

        vkCmdPushConstants(cmd, pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(it->pc_data), &it->pc_data);
        VkBuffer vertexBuffers[] = {it->vertexBuffer};
        
        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(cmd, 0, 1, vertexBuffers, offsets);
        vkCmdBindIndexBuffer(cmd, it->indexBuffer, 0, VK_INDEX_TYPE_UINT32);

        vkCmdDrawIndexed(cmd, static_cast<uint32_t>(it->indices.size()), 1, 0, 0, 0);
    }

    vkEndCommandBuffer(cmd);

    thread->is_cmd_buffer_recorded = 1;
}
void recordCommandBuffer(VkCommandBuffer command_buffer, std::vector<ThreadData> &threads, const std::vector<_Object> &objects, uint32_t image_index, const VkExtent2D &extent, const VkRenderPass &render_pass, const std::vector<VkFramebuffer> &framebuffers, const VkPipeline &graphics_pipeline, const VkPipelineLayout &pipeline_layout, uint32_t current_frame, const _SceneData &scene_data, VkRenderPass shadow_pass, const std::vector<VkFramebuffer> &shadow_framebuffers, const VkPipeline &shadow_pipeline, const VkPipelineLayout &shadow_layout, const Skybox &skybox, VkDevice device)
{
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0;
    beginInfo.pInheritanceInfo = nullptr;

    VkResult res = vkBeginCommandBuffer(command_buffer, &beginInfo);
    if (res != VK_SUCCESS)
        err("Failed to begin recording command buffer", res);

    for (int cascade = 0; cascade < 4; ++cascade) {
        VkRenderPassBeginInfo shadowRenderPassInfo{};
        shadowRenderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        shadowRenderPassInfo.renderPass = shadow_pass;
        shadowRenderPassInfo.framebuffer = shadow_framebuffers[cascade];
        shadowRenderPassInfo.renderArea.offset = {0, 0};
        shadowRenderPassInfo.renderArea.extent = {SHADOW_MAP_WIDTH, SHADOW_MAP_HEIGHT};

        VkClearValue clearValue;
        clearValue.depthStencil = {1.0f, 0};
        shadowRenderPassInfo.clearValueCount = 1;
        shadowRenderPassInfo.pClearValues = &clearValue;

        vkCmdBeginRenderPass(command_buffer, &shadowRenderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_pipeline);

        VkViewport shadowViewport{};
        shadowViewport.x = 0.0f;
        shadowViewport.y = 0.0f;
        shadowViewport.width = SHADOW_MAP_WIDTH;
        shadowViewport.height = SHADOW_MAP_HEIGHT;
        shadowViewport.minDepth = 0.0f;
        shadowViewport.maxDepth = 1.0f;
        vkCmdSetViewport(command_buffer, 0, 1, &shadowViewport);

        VkRect2D shadowScissor{};
        shadowScissor.offset = {0, 0};
        shadowScissor.extent = {SHADOW_MAP_WIDTH, SHADOW_MAP_HEIGHT};
        vkCmdSetScissor(command_buffer, 0, 1, &shadowScissor);

        glm::mat4 cascadeVP = glm::transpose(scene_data.cascadeViewProjMatrices[cascade]);
        glm::vec4 cascadePlanes[6] = {
            cascadeVP[3] + cascadeVP[0], cascadeVP[3] - cascadeVP[0],
            cascadeVP[3] + cascadeVP[1], cascadeVP[3] - cascadeVP[1],
            cascadeVP[3] + cascadeVP[2], cascadeVP[3] - cascadeVP[2]
        };
        for (auto& p : cascadePlanes) p /= glm::length(glm::vec3(p));

        for (const auto& obj : objects) {
            if (!obj.is_alive) continue;

            glm::vec3 shadowCenter = glm::vec3(obj.pc_data.model * glm::vec4(obj.localCenter, 1.0f));
            float ssx = glm::length(glm::vec3(obj.pc_data.model[0]));
            float ssy = glm::length(glm::vec3(obj.pc_data.model[1]));
            float ssz = glm::length(glm::vec3(obj.pc_data.model[2]));
            float shadowRadius = obj.localRadius * std::max({ssx, ssy, ssz});

            bool inCascade = true;
            for (const auto& p : cascadePlanes) {
                if (glm::dot(glm::vec3(p), shadowCenter) + p.w < -shadowRadius) { inCascade = false; break; }
            }
            if (!inCascade) continue;

            _PushConstantsData pc = obj.pc_data;
            pc.lightSpaceMatrix = scene_data.cascadeViewProjMatrices[cascade];
            
            vkCmdPushConstants(command_buffer, shadow_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(_PushConstantsData), &pc);
            
            vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_layout, 0, 1, &scene_data.descriptorSets[current_frame * scene_data.descriptorStride + obj.dc_index], 0, nullptr);

            VkBuffer vertexBuffers[] = {obj.vertexBuffer};
            VkDeviceSize offsets[] = {0};
            vkCmdBindVertexBuffers(command_buffer, 0, 1, vertexBuffers, offsets);
            vkCmdBindIndexBuffer(command_buffer, obj.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexed(command_buffer, static_cast<uint32_t>(obj.indices.size()), 1, 0, 0, 0);
        }
        vkCmdEndRenderPass(command_buffer);
    }

    _UniformBufferObject ubo{};
    
    ubo.view = scene_data.view;
    ubo.proj = scene_data.proj;
    ubo.dirLight = scene_data.dirLight;
    ubo.ambient = scene_data.ambient;
    ubo.dirLightColor = scene_data.dirLightColor;
    ubo.point_lights_count = scene_data.pointLightsCount;
    
    memcpy(ubo.point_light_colors, scene_data.pointLightColors, sizeof(scene_data.pointLightColors));
    memcpy(ubo.point_light_pos, scene_data.pointLightPos, sizeof(scene_data.pointLightPos));
    
    memcpy(ubo.cascadeViewProjMatrices, scene_data.cascadeViewProjMatrices, sizeof(ubo.cascadeViewProjMatrices));
    ubo.cascadeSplits = scene_data.cascadeSplits;
    ubo.cascadeTexelSizes = scene_data.cascadeTexelSizes;
    memcpy(scene_data.uniformBuffersMapped[current_frame], &ubo, sizeof(ubo));

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = render_pass;
    renderPassInfo.framebuffer = framebuffers[image_index];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = extent;

    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    clearValues[1].depthStencil = {1.0f, 0};

    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(command_buffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE_AND_SECONDARY_COMMAND_BUFFERS_KHR);
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline);

    size_t numThreads = threads.size();
    size_t size = objects.size();
    size_t chunkSize = size / numThreads + 1;

    std::vector<std::thread> local_threads;

    auto it = objects.begin();
    for (size_t i = 0; i < numThreads && it != objects.end(); ++i)
    {
        auto start = it;
        for (size_t j = 0; j < chunkSize && it != objects.end(); ++j)
        {
            ++it;
        }
        local_threads.emplace_back(recordSecondary, &threads[i], std::ref(objects), extent, render_pass, framebuffers[image_index], graphics_pipeline, pipeline_layout, current_frame, scene_data, device, start, it);
    }

    int i = 0;
    for (auto &t : local_threads)
    {
        t.join();
        if (threads[i].is_cmd_buffer_recorded)
        {
            vkCmdExecuteCommands(command_buffer, 1, &threads[i].command_buffers[current_frame]);
            threads[i].is_cmd_buffer_recorded = 0;
        }
        ++i;
    }

    recordSkyboxDraw(command_buffer, skybox, scene_data.skyboxSets[current_frame], pipeline_layout, extent);
    vkCmdEndRenderPass(command_buffer);

    res = vkEndCommandBuffer(command_buffer);
    if (res != VK_SUCCESS)
        err("Failed to record command buffer", res);
}

#endif

#ifdef TINY_ENGINE_NO_SECONDARY_CMD_BUFFERS
void recordCommandBuffer(VkCommandBuffer command_buffer, std::vector<ThreadData> &threads, const std::vector<_Object> &objects, uint32_t image_index, const VkExtent2D &extent, const VkRenderPass &render_pass, const std::vector<VkFramebuffer> &framebuffers, const VkPipeline &graphics_pipeline, const VkPipelineLayout &pipeline_layout, uint32_t current_frame, const _SceneData &scene_data, VkRenderPass shadow_pass, const std::vector<VkFramebuffer> &shadow_framebuffers, const VkPipeline &shadow_pipeline, const VkPipelineLayout &shadow_layout, const Skybox &skybox, VkDevice device);
{
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0;
    beginInfo.pInheritanceInfo = nullptr;

    VkResult res = vkBeginCommandBuffer(command_buffer, &beginInfo);
    if (res != VK_SUCCESS)
        err("Failed to begin recording command buffer", res);

    for (int cascade = 0; cascade < 4; ++cascade) {
        VkRenderPassBeginInfo shadowRenderPassInfo{};
        shadowRenderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        shadowRenderPassInfo.renderPass = shadow_pass;
        shadowRenderPassInfo.framebuffer = shadow_framebuffers[cascade];
        shadowRenderPassInfo.renderArea.offset = {0, 0};
        shadowRenderPassInfo.renderArea.extent = {SHADOW_MAP_WIDTH, SHADOW_MAP_HEIGHT};

        VkClearValue clearValue;
        clearValue.depthStencil = {1.0f, 0};
        shadowRenderPassInfo.clearValueCount = 1;
        shadowRenderPassInfo.pClearValues = &clearValue;

        vkCmdBeginRenderPass(command_buffer, &shadowRenderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_pipeline);

        VkViewport shadowViewport{};
        shadowViewport.x = 0.0f;
        shadowViewport.y = 0.0f;
        shadowViewport.width = SHADOW_MAP_WIDTH;
        shadowViewport.height = SHADOW_MAP_HEIGHT;
        shadowViewport.minDepth = 0.0f;
        shadowViewport.maxDepth = 1.0f;
        vkCmdSetViewport(command_buffer, 0, 1, &shadowViewport);

        VkRect2D shadowScissor{};
        shadowScissor.offset = {0, 0};
        shadowScissor.extent = {SHADOW_MAP_WIDTH, SHADOW_MAP_HEIGHT};
        vkCmdSetScissor(command_buffer, 0, 1, &shadowScissor);

        glm::mat4 cascadeVP = glm::transpose(scene_data.cascadeViewProjMatrices[cascade]);
        glm::vec4 cascadePlanes[6] = {
            cascadeVP[3] + cascadeVP[0], cascadeVP[3] - cascadeVP[0],
            cascadeVP[3] + cascadeVP[1], cascadeVP[3] - cascadeVP[1],
            cascadeVP[3] + cascadeVP[2], cascadeVP[3] - cascadeVP[2]
        };
        for (auto& p : cascadePlanes) p /= glm::length(glm::vec3(p));

        for (const auto& obj : objects) {
            if (!obj.is_alive) continue;

            glm::vec3 shadowCenter = glm::vec3(obj.pc_data.model * glm::vec4(obj.localCenter, 1.0f));
            float ssx = glm::length(glm::vec3(obj.pc_data.model[0]));
            float ssy = glm::length(glm::vec3(obj.pc_data.model[1]));
            float ssz = glm::length(glm::vec3(obj.pc_data.model[2]));
            float shadowRadius = obj.localRadius * std::max({ssx, ssy, ssz});

            bool inCascade = true;
            for (const auto& p : cascadePlanes) {
                if (glm::dot(glm::vec3(p), shadowCenter) + p.w < -shadowRadius) { inCascade = false; break; }
            }
            if (!inCascade) continue;

            _PushConstantsData pc = obj.pc_data;
            pc.lightSpaceMatrix = scene_data.cascadeViewProjMatrices[cascade];
            
            vkCmdPushConstants(command_buffer, shadow_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(_PushConstantsData), &pc);
            
            vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_layout, 0, 1, &scene_data.descriptorSets[current_frame * scene_data.descriptorStride + obj.dc_index], 0, nullptr);

            VkBuffer vertexBuffers[] = {obj.vertexBuffer};
            VkDeviceSize offsets[] = {0};
            vkCmdBindVertexBuffers(command_buffer, 0, 1, vertexBuffers, offsets);
            vkCmdBindIndexBuffer(command_buffer, obj.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexed(command_buffer, static_cast<uint32_t>(obj.indices.size()), 1, 0, 0, 0);
        }
        vkCmdEndRenderPass(command_buffer);
    }

    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = render_pass;
    renderPassInfo.framebuffer = framebuffers[image_index];
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = extent;

    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color = {{0.0f, 0.0f, 0.0f, 1.0f}};
    clearValues[1].depthStencil = {1.0f, 0};

    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(command_buffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline);

    VkViewport viewport{};
    viewport.x = 0.f;
    viewport.y = 0.f;
    viewport.width = static_cast<float>(extent.width);
    viewport.height = static_cast<float>(extent.height);
    viewport.minDepth = 0.f;
    viewport.maxDepth = 1.f;
    vkCmdSetViewport(command_buffer, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = extent;
    vkCmdSetScissor(command_buffer, 0, 1, &scissor);

    _UniformBufferObject ubo;
    ubo.view = scene_data.view;
    ubo.proj = scene_data.proj;
    ubo.dirLight = scene_data.dirLight;
    ubo.ambient = scene_data.ambient;
    ubo.dirLightColor = scene_data.dirLightColor;
    ubo.point_lights_count = scene_data.pointLightsCount;
    memcpy(ubo.point_light_colors, scene_data.pointLightColors, sizeof(scene_data.pointLightColors));
    memcpy(ubo.point_light_pos, scene_data.pointLightPos, sizeof(scene_data.pointLightPos));

    memcpy(ubo.cascadeViewProjMatrices, scene_data.cascadeViewProjMatrices, sizeof(ubo.cascadeViewProjMatrices));
    ubo.cascadeSplits = scene_data.cascadeSplits;
    ubo.cascadeTexelSizes = scene_data.cascadeTexelSizes;
    memcpy(scene_data.uniformBuffersMapped[current_frame], &ubo, sizeof(ubo));

    glm::mat4 vp = glm::transpose(scene_data.proj * scene_data.view);

    std::array<glm::vec4, 6> frustumPlanes;

    frustumPlanes[0] = vp[3] + vp[0];
    frustumPlanes[1] = vp[3] - vp[0];
    frustumPlanes[2] = vp[3] + vp[1];
    frustumPlanes[3] = vp[3] - vp[1];
    frustumPlanes[4] = vp[3] + vp[2];
    frustumPlanes[5] = vp[3] - vp[2];

    for (auto& p : frustumPlanes) {
        float length = glm::length(glm::vec3(p));
        p /= length;
    }

    auto start = objects.begin();
    auto end = objects.end();
    for (auto it = start; it != end; ++it)
    {
        if(!it->is_alive)
            continue;

        glm::vec3 worldCenter = glm::vec3(it->pc_data.model * glm::vec4(it->localCenter, 1.0f));

        float sx = glm::length(glm::vec3(it->pc_data.model[0]));
        float sy = glm::length(glm::vec3(it->pc_data.model[1]));
        float sz = glm::length(glm::vec3(it->pc_data.model[2]));
        float worldRadius = it->localRadius * std::max({sx, sy, sz});

        bool visible = true;
        for (const auto& p : frustumPlanes) {
            if (glm::dot(glm::vec3(p), worldCenter) + p.w < -worldRadius) {
                visible = false;
                break;
            }
        }

        if (!visible) continue;

        vkCmdBindDescriptorSets(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout, 0, 1, &scene_data.descriptorSets[current_frame * scene_data.descriptorStride + it->dc_index], 0, nullptr);

        vkCmdPushConstants(command_buffer, pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(it->pc_data), &it->pc_data);
        VkBuffer vertexBuffers[] = {it->vertexBuffer};
        
        VkDeviceSize offsets[] = {0};
        vkCmdBindVertexBuffers(command_buffer, 0, 1, vertexBuffers, offsets);
        vkCmdBindIndexBuffer(command_buffer, it->indexBuffer, 0, VK_INDEX_TYPE_UINT32);

        vkCmdDrawIndexed(command_buffer, static_cast<uint32_t>(it->indices.size()), 1, 0, 0, 0);
    }

    recordSkyboxDraw(command_buffer, skybox, scene_data.skyboxSets[current_frame], pipeline_layout, extent);

    vkCmdEndRenderPass(command_buffer);

    vkEndCommandBuffer(command_buffer);
}
#endif

void createSyncObjects(std::vector<VkSemaphore> &imageAvailableSemaphores, std::vector<VkSemaphore> &renderFinishedSemaphores, std::vector<VkFence> &inFlightFences, int MAX_FRAMES_IN_FLIGHT, size_t swap_chain_image_count, VkDevice device)
{
    imageAvailableSemaphores.resize(swap_chain_image_count);
    renderFinishedSemaphores.resize(swap_chain_image_count);
    inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);

    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i)
    {
        if (vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS)
        {
            err("Failed to create synchronization objects for a frame", 1);
        }
    }

    for(size_t i = 0; i < swap_chain_image_count; ++i)
    {
        if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailableSemaphores[i]) != VK_SUCCESS ||
            vkCreateSemaphore(device, &semaphoreInfo, nullptr, &renderFinishedSemaphores[i]) != VK_SUCCESS)
        {
           err("Failed to create synchronization objects for a frame", 2);
        }
    }

}

void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VmaMemoryUsage memory_usage, VmaAllocationCreateInfo *allocCreateInfo, VkBuffer *buffer, VmaAllocation *buffer_memory, VmaAllocator allocator)
{
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VmaAllocationCreateInfo defaultAllocInfo{};
    if (!allocCreateInfo)
    {
        defaultAllocInfo.usage = memory_usage;
        defaultAllocInfo.flags =
            VMA_ALLOCATION_CREATE_MAPPED_BIT |
            VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
        allocCreateInfo = &defaultAllocInfo;
    }

    VmaAllocationInfo allocationInfo;
    VkResult res = vmaCreateBuffer(allocator, &bufferInfo, allocCreateInfo, buffer, buffer_memory, &allocationInfo);
    if (res != VK_SUCCESS)
    {
        err("Failed to create buffer with VMA", res);
    }
}

void cleanupSwapChain(std::vector<VkFramebuffer> &framebuffers, VkSwapchainKHR swap_chain, std::vector<VkImageView> &image_views, VkDevice device)
{
    for (size_t i = 0; i < framebuffers.size(); i++)
    {
        vkDestroyFramebuffer(device, framebuffers[i], nullptr);
    }

    for (size_t i = 0; i < framebuffers.size(); i++)
    {
        vkDestroyImageView(device, image_views[i], nullptr);
    }

    vkDestroySwapchainKHR(device, swap_chain, nullptr);
}

void recreateSwapChain(VkSwapchainKHR *swap_chain, VkRenderPass render_pass, std::vector<VkFramebuffer> &framebuffers, GLFWwindow *window, VkSurfaceKHR surface, std::vector<VkImage> &images, std::vector<VkImageView> &image_views, VkFormat *format, VkExtent2D *extent, VkImageView color_image_view, VkImageView depth_image_view, VkPhysicalDevice physical_device, VkDevice device)
{
    cleanupSwapChain(framebuffers, *swap_chain, image_views, device);

    createSwapChain(device, physical_device, window, surface, swap_chain, images, format, extent);
    createImageViews(image_views, images, *format, device);
    createFramebuffers(framebuffers, image_views, render_pass, *extent, color_image_view, depth_image_view, device);
}

void createVertexBuffer(VkBuffer *vertex_buffer, std::vector<Vertex> vertices, VmaAllocation *vertex_buffer_memory, VkCommandPool command_pool, VkQueue graphics_queue, VmaAllocator allocator, VkPhysicalDevice physical_device, VkDevice device)
{
    VkDeviceSize bufferSize = sizeof(Vertex) * vertices.size();

    VmaAllocationCreateInfo allocCreateInfo{};
    allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
    allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;

    VkBuffer stagingBuffer;
    VmaAllocation stagingBufferMemory;
    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                 VMA_MEMORY_USAGE_AUTO,
                 &allocCreateInfo,
                 &stagingBuffer,
                 &stagingBufferMemory,
                 allocator);

    void *data;
    vmaMapMemory(allocator, stagingBufferMemory, &data);
    memcpy(data, vertices.data(), static_cast<size_t>(bufferSize));
    vmaUnmapMemory(allocator, stagingBufferMemory);

    createBuffer(bufferSize,
                 VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                 VMA_MEMORY_USAGE_AUTO,
                 nullptr,
                 vertex_buffer,
                 vertex_buffer_memory,
                 allocator);

    copyBuffer(stagingBuffer, *vertex_buffer, bufferSize, command_pool, graphics_queue, device);
    vmaDestroyBuffer(allocator, stagingBuffer, stagingBufferMemory);
}

void createIndexBuffer(std::vector<uint32_t> indices, VkBuffer *index_buffer, VmaAllocation *index_buffer_memory, VkCommandPool command_pool, VkQueue graphics_queue, VmaAllocator allocator, VkDevice device)
{
    VkDeviceSize bufferSize = sizeof(uint32_t) * indices.size();

    VkBuffer stagingBuffer;
    VmaAllocation stagingBufferMemory;

    createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO, nullptr, &stagingBuffer, &stagingBufferMemory, allocator);

    void *data;
    vmaMapMemory(allocator, stagingBufferMemory, &data);
    memcpy(data, indices.data(), (size_t)bufferSize);
    vmaUnmapMemory(allocator, stagingBufferMemory);

    createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VMA_MEMORY_USAGE_AUTO, nullptr, index_buffer, index_buffer_memory, allocator);
    copyBuffer(stagingBuffer, *index_buffer, bufferSize, command_pool, graphics_queue, device);

    vmaDestroyBuffer(allocator, stagingBuffer, stagingBufferMemory);
}

void createDescriptorSetLayout(VkDescriptorSetLayout *descriptor_set_layout, VkDevice device)
{
    VkDescriptorSetLayoutBinding uboLayoutBinding{};
    uboLayoutBinding.binding = 0;
    uboLayoutBinding.descriptorCount = 1;
    uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboLayoutBinding.pImmutableSamplers = nullptr;
    uboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding samplerLayoutBinding{};
    samplerLayoutBinding.binding = 1; 
    samplerLayoutBinding.descriptorCount = 1;
    samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    samplerLayoutBinding.pImmutableSamplers = nullptr;
    samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding normalLayoutBinding{};
    normalLayoutBinding.binding = 2; 
    normalLayoutBinding.descriptorCount = 1;
    normalLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    normalLayoutBinding.pImmutableSamplers = nullptr;
    normalLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding mrLayoutBinding{};
    mrLayoutBinding.binding = 3; 
    mrLayoutBinding.descriptorCount = 1;
    mrLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    mrLayoutBinding.pImmutableSamplers = nullptr;
    mrLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding shadowLayoutBinding{};
    shadowLayoutBinding.binding = 4;
    shadowLayoutBinding.descriptorCount = 1;
    shadowLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    shadowLayoutBinding.pImmutableSamplers = nullptr;
    shadowLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding skyboxLayoutBinding{};
    skyboxLayoutBinding.binding = 5;
    skyboxLayoutBinding.descriptorCount = 1;
    skyboxLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    skyboxLayoutBinding.pImmutableSamplers = nullptr;
    skyboxLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    std::array<VkDescriptorSetLayoutBinding, 6> bindings = {uboLayoutBinding, samplerLayoutBinding, normalLayoutBinding, mrLayoutBinding, shadowLayoutBinding, skyboxLayoutBinding};

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
    layoutInfo.pBindings = bindings.data();

    VkResult res = vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, descriptor_set_layout);
    if (res != VK_SUCCESS)
        err("Failed to create descriptor set layout", res);

}

void createUniformBuffer(VkBuffer *uniform_buffer, VmaAllocation *uniform_buffer_memory, void **uniform_buffer_mapped, VmaAllocator allocator)
{
    VkDeviceSize bufferSize = sizeof(_UniformBufferObject);
    createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VMA_MEMORY_USAGE_AUTO, nullptr, uniform_buffer, uniform_buffer_memory, allocator);
    vmaMapMemory(allocator, *uniform_buffer_memory, uniform_buffer_mapped);
}

void createDescriptorPool(VkDescriptorPool *descriptor_pool, uint32_t descriptor_count, VmaAllocator allocator, VkDevice device)
{

    std::array<VkDescriptorPoolSize, 2> poolSizes{};
    
    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    poolSizes[0].descriptorCount = static_cast<uint32_t>(descriptor_count);
    
    poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSizes[1].descriptorCount = static_cast<uint32_t>(descriptor_count) * 5; 

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = static_cast<uint32_t>(descriptor_count);

    VkResult res = vkCreateDescriptorPool(device, &poolInfo, allocator->GetAllocationCallbacks(), descriptor_pool);
    if (res != VK_SUCCESS)
        err("Failed to create descriptor pool", res);
}

void createDescriptorSets(std::vector<VkDescriptorSet> &descriptor_sets, VkDescriptorSetLayout descriptor_set_layout, uint32_t count, VkDescriptorPool descriptor_pool, VkDevice device)
{
    std::vector<VkDescriptorSetLayout> layouts(count, descriptor_set_layout);
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptor_pool;
    allocInfo.descriptorSetCount = static_cast<uint32_t>(count);
    allocInfo.pSetLayouts = layouts.data();

    descriptor_sets.resize(count);
    VkResult res = vkAllocateDescriptorSets(device, &allocInfo, descriptor_sets.data());
    if (res != VK_SUCCESS)
        err("Failed to allocate descriptor sets", res);
}

void addDescriptorSet(VkDescriptorSet descriptor_set, VkBuffer uniform_buffer, VkImageView texture_image_view, VkImageView mr_image_view, VkImageView normal_image_view, VkSampler texture_sampler, VkImageView shadow_view, VkSampler shadow_sampler, VkImageView skybox_view, VkSampler skybox_sampler, VkDevice device)
{
    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = uniform_buffer;
    bufferInfo.offset = 0;
    bufferInfo.range = sizeof(_UniformBufferObject);

    VkDescriptorImageInfo imageInfo{};
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    imageInfo.imageView = texture_image_view;
    imageInfo.sampler = texture_sampler;

    VkDescriptorImageInfo mrInfo{};
    mrInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    mrInfo.imageView = mr_image_view;
    mrInfo.sampler = texture_sampler;

    VkDescriptorImageInfo normalInfo{};
    normalInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    normalInfo.imageView = normal_image_view;
    normalInfo.sampler = texture_sampler;

    VkDescriptorImageInfo shadowImageInfo{};
    shadowImageInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    shadowImageInfo.imageView = shadow_view;
    shadowImageInfo.sampler = shadow_sampler;
    
    VkDescriptorImageInfo skyboxInfo{};
    skyboxInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    skyboxInfo.imageView = skybox_view;
    skyboxInfo.sampler = skybox_sampler;

    std::array<VkWriteDescriptorSet, 6> descriptorWrites{};

    descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[0].dstSet = descriptor_set;
    descriptorWrites[0].dstBinding = 0;
    descriptorWrites[0].dstArrayElement = 0;
    descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    descriptorWrites[0].descriptorCount = 1;
    descriptorWrites[0].pBufferInfo = &bufferInfo;

    descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[1].dstSet = descriptor_set;
    descriptorWrites[1].dstBinding = 1;
    descriptorWrites[1].dstArrayElement = 0;
    descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[1].descriptorCount = 1;
    descriptorWrites[1].pImageInfo = &imageInfo;

    descriptorWrites[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[2].dstSet = descriptor_set;
    descriptorWrites[2].dstBinding = 2;
    descriptorWrites[2].dstArrayElement = 0;
    descriptorWrites[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[2].descriptorCount = 1;
    descriptorWrites[2].pImageInfo = &mrInfo;

    descriptorWrites[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[3].dstSet = descriptor_set;
    descriptorWrites[3].dstBinding = 3;
    descriptorWrites[3].dstArrayElement = 0;
    descriptorWrites[3].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[3].descriptorCount = 1;
    descriptorWrites[3].pImageInfo = &normalInfo;

    descriptorWrites[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[4].dstSet = descriptor_set;
    descriptorWrites[4].dstBinding = 4;
    descriptorWrites[4].dstArrayElement = 0;
    descriptorWrites[4].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[4].descriptorCount = 1;
    descriptorWrites[4].pImageInfo = &shadowImageInfo;

    descriptorWrites[5].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    descriptorWrites[5].dstSet = descriptor_set;
    descriptorWrites[5].dstBinding = 5;
    descriptorWrites[5].dstArrayElement = 0;
    descriptorWrites[5].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    descriptorWrites[5].descriptorCount = 1;
    descriptorWrites[5].pImageInfo = &skyboxInfo;

    vkUpdateDescriptorSets(device, static_cast<uint32_t>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);
}

static uint32_t fullMipLevels(int32_t width, int32_t height)
{
    uint32_t levels = 1;
    while (width > 1 || height > 1)
    {
        width = std::max(width / 2, 1);
        height = std::max(height / 2, 1);
        ++levels;
    }
    return levels;
}

void createTextureImage(const char *texture_path, VkImage &image, VmaAllocation &image_memory, VmaAllocator allocator, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device, uint32_t mip_levels, VkPhysicalDevice physical_device, bool srgb, uint32_t *out_mip_levels)
{
    int texWidth, texHeight, texChannels;
    stbi_uc *pixels = stbi_load(texture_path, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
    if (!pixels)
        err(("Failed to load texture: " + std::string(texture_path)).c_str(), 1);

    VkFormat format = srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;

    uint32_t maxLevels = fullMipLevels(texWidth, texHeight);
    if (mip_levels == 0 || mip_levels > maxLevels)
        mip_levels = maxLevels;

    VkDeviceSize imageSize = static_cast<VkDeviceSize>(texWidth) * texHeight * 4; // rgba

    VkBuffer stagingBuffer;
    VmaAllocation stagingBufferMemory;
    createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO, nullptr, &stagingBuffer, &stagingBufferMemory, allocator);

    void *data;
    vmaMapMemory(allocator, stagingBufferMemory, &data);
    memcpy(data, pixels, static_cast<size_t>(imageSize));
    vmaUnmapMemory(allocator, stagingBufferMemory);
    stbi_image_free(pixels);

    if (mip_levels > 1)
        createImage(texWidth, texHeight, format, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, image, image_memory, allocator, mip_levels);
    else
        createImage(texWidth, texHeight, format, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, image, image_memory, allocator, mip_levels);

    transitionImageLayout(image, format, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, command_pool, graphics_queue, device);
    copyBufferToImage(stagingBuffer, image, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight), command_pool, graphics_queue, device);

    if (mip_levels > 1)
        generateMipmaps(image, format, texWidth, texHeight, mip_levels, device, physical_device, command_pool, graphics_queue);
    else
        transitionImageLayout(image, format, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, command_pool, graphics_queue, device);

    vmaDestroyBuffer(allocator, stagingBuffer, stagingBufferMemory);

    if (out_mip_levels)
        *out_mip_levels = mip_levels;
}

VkFormat createEnvironmentTextureImage(const char *texture_path, VkImage &image, VmaAllocation &image_memory, VmaAllocator allocator, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device, VkPhysicalDevice physical_device, uint32_t &out_mip_levels, EnvSun *env)
{
    int texWidth, texHeight, texChannels;
    float *pixels = stbi_loadf(texture_path, &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
    if (!pixels)
        err(("Failed to load environment texture: " + std::string(texture_path)).c_str(), 1);

    *env = extractSunFromEquirect(pixels, texWidth, texHeight);

    VkFormat format = VK_FORMAT_R32G32B32A32_SFLOAT;
    VkFormatProperties formatProps{};
    vkGetPhysicalDeviceFormatProperties(physical_device, format, &formatProps);
    if (!(formatProps.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT))
        err("R32G32B32A32_SFLOAT does not support linear filtering on this device", 1);

    uint32_t mip_levels = fullMipLevels(texWidth, texHeight);
    VkDeviceSize imageSize = static_cast<VkDeviceSize>(texWidth) * texHeight * 4 * sizeof(float);

    VkBuffer stagingBuffer;
    VmaAllocation stagingBufferMemory;
    createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_AUTO, nullptr, &stagingBuffer, &stagingBufferMemory, allocator);

    void *data;
    vmaMapMemory(allocator, stagingBufferMemory, &data);
    memcpy(data, pixels, static_cast<size_t>(imageSize));
    vmaUnmapMemory(allocator, stagingBufferMemory);
    stbi_image_free(pixels);

    createImage(texWidth, texHeight, format, VK_SAMPLE_COUNT_1_BIT, VK_IMAGE_TILING_OPTIMAL,
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, image, image_memory, allocator, mip_levels);

    transitionImageLayout(image, format, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, command_pool, graphics_queue, device);
    copyBufferToImage(stagingBuffer, image, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight), command_pool, graphics_queue, device);
    generateMipmaps(image, format, texWidth, texHeight, mip_levels, device, physical_device, command_pool, graphics_queue);

    vmaDestroyBuffer(allocator, stagingBuffer, stagingBufferMemory);

    out_mip_levels = mip_levels;
    return format;
}

void createTextureImageView(VkImageView *texture_image_view, VkImage image, VkDevice device, uint32_t mip_levels, VkFormat format)
{
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = format;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = mip_levels;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VkResult res = vkCreateImageView(device, &viewInfo, nullptr, texture_image_view);
    if (res != VK_SUCCESS)
    {
        err("Failed to create texture image view", res);
    }
}

void createTextureSampler(VkSampler *texture_sampler, VkPhysicalDevice physical_device, VkDevice device, uint32_t mip_levels, VkSamplerAddressMode address_u, VkSamplerAddressMode address_v, VkSamplerAddressMode address_w)
{
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;

    samplerInfo.addressModeU = address_u;
    samplerInfo.addressModeV = address_v;
    samplerInfo.addressModeW = address_w;

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_device, &properties);

    samplerInfo.anisotropyEnable = VK_TRUE;
    samplerInfo.maxAnisotropy = properties.limits.maxSamplerAnisotropy;

    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = (mip_levels > 1) ? static_cast<float>(mip_levels - 1) : 0.0f;

    VkResult res = vkCreateSampler(device, &samplerInfo, nullptr, texture_sampler);
    if (res != VK_SUCCESS)
        err("Failed to create texture sampler", res);
}

void createDepthResources(VkImage &depth_image, VmaAllocation &depth_image_memory, VkImageView &depth_image_view, VmaAllocator allocator, VkExtent2D swap_chain_extent, VkQueue graphics_queue, VkCommandPool command_pool, VkSampleCountFlagBits msaa_samples, VkPhysicalDevice physical_device, VkDevice device)
{
    VkFormat depthFormat = findDepthFormat(physical_device);

    createImage(swap_chain_extent.width, swap_chain_extent.height, depthFormat, msaa_samples, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, depth_image, depth_image_memory, allocator);

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = depth_image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = depthFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VkResult res = vkCreateImageView(device, &viewInfo, nullptr, &depth_image_view);
    if (res != VK_SUCCESS)
    {
        err("Failed to create depth image view", res);
    }

    transitionImageLayout(depth_image, depthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, command_pool, graphics_queue, device);
}

void createColorResources(VkImage &color_image, VmaAllocation &color_image_memory, VkImageView &color_image_view, VmaAllocator allocator, VkExtent2D swap_chain_extent, VkFormat swap_chain_image_format, VkQueue graphics_queue, VkCommandPool command_pool, VkSampleCountFlagBits msaa_samples, VkDevice device)
{
    createImage(swap_chain_extent.width, swap_chain_extent.height, swap_chain_image_format, msaa_samples, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, color_image, color_image_memory, allocator);

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = color_image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = swap_chain_image_format;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    VkResult res = vkCreateImageView(device, &viewInfo, nullptr, &color_image_view);
    if (res != VK_SUCCESS)
    {
        err("Failed to create color image view", res);
    }
}

static glm::mat4 getNodeLocalMatrix(const tinygltf::Node& node)
{
    if (!node.matrix.empty())
    {
        glm::mat4 mat(1.0f);
        for (int i = 0; i < 16; ++i)
        {
            mat[i / 4][i % 4] = static_cast<float>(node.matrix[i]);
        }
        return mat;
    }

    glm::vec3 T(0.0f);
    if (!node.translation.empty())
    {
        T = glm::vec3(node.translation[0], node.translation[1], node.translation[2]);
    }

    glm::quat R(1.0f, 0.0f, 0.0f, 0.0f); // w, x, y, z
    if (!node.rotation.empty())
    {
        R = glm::quat(
            static_cast<float>(node.rotation[3]),
            static_cast<float>(node.rotation[0]),
            static_cast<float>(node.rotation[1]),
            static_cast<float>(node.rotation[2])
        );
    }

    glm::vec3 S(1.0f);
    if (!node.scale.empty())
    {
        S = glm::vec3(node.scale[0], node.scale[1], node.scale[2]);
    }

    return glm::translate(glm::mat4(1.0f), T) * glm::mat4_cast(R) * glm::scale(glm::mat4(1.0f), S);
}

static void computeGlobalMatrices(const tinygltf::Model& model, int nodeIndex, const glm::mat4& parentMatrix, std::vector<glm::mat4>& outGlobalMatrices)
{
    const auto& node = model.nodes[nodeIndex];
    glm::mat4 localMatrix = getNodeLocalMatrix(node);
    glm::mat4 globalMatrix = parentMatrix * localMatrix;
    
    outGlobalMatrices[nodeIndex] = globalMatrix;

    for (int childIndex : node.children)
    {
        computeGlobalMatrices(model, childIndex, globalMatrix, outGlobalMatrices);
    }
}

bool loadModel(const std::string &filename, _Object *object)
{
    tinygltf::Model model;
    tinygltf::TinyGLTF loader;
    std::string err_msg;
    std::string warn;

    bool ret = loader.LoadASCIIFromFile(&model, &err_msg, &warn, filename);
    if (!ret)
    {
        std::string error_message = "Failed to load glTF model: " + err_msg;
        err(error_message.c_str(), 1);
        return false;
    }

    std::vector<glm::mat4> nodeGlobalMatrices(model.nodes.size(), glm::mat4(1.0f));
    
    size_t sceneIndex = model.defaultScene >= 0 ? model.defaultScene : 0;
    if (sceneIndex >= 0 && sceneIndex < model.scenes.size())
    {
        const auto& scene = model.scenes[sceneIndex];
        for (int nodeIndex : scene.nodes)
        {
            computeGlobalMatrices(model, nodeIndex, glm::mat4(1.0f), nodeGlobalMatrices);
        }
    }

    size_t baseIndexOffset = object->indices.size();

    for (size_t meshIdx = 0; meshIdx < model.meshes.size(); ++meshIdx)
    {
        const auto &mesh = model.meshes[meshIdx];

        int nodeIdx = -1;
        for (size_t i = 0; i < model.nodes.size(); ++i)
        {
            if (model.nodes[i].mesh == static_cast<int>(meshIdx))
            {
                nodeIdx = static_cast<int>(i);
                break;
            }
        }

        glm::mat4 nodeMatrix = (nodeIdx >= 0) ? nodeGlobalMatrices[nodeIdx] : glm::mat4(1.0f);
        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(nodeMatrix)));

        for (const auto &primitive : mesh.primitives)
        {
            if (primitive.mode != TINYGLTF_MODE_TRIANGLES && primitive.mode != -1) 
            {
                err("Unsupported primitive mode (only TRIANGLES supported)", 1);
                continue;
            }

            if (primitive.attributes.find("POSITION") == primitive.attributes.end() ||
                primitive.attributes.find("TEXCOORD_0") == primitive.attributes.end() ||
                primitive.attributes.find("NORMAL") == primitive.attributes.end())
            {
                err("Missing POSITION, TEXCOORD_0 or NORMAL attribute in primitive", 1);
                continue;
            }

            auto readAttributeData = [&](const tinygltf::Accessor &accessor, 
                                         const tinygltf::Model &mdl,
                                         int components) -> std::vector<float> 
            {
                const tinygltf::BufferView &view = mdl.bufferViews[accessor.bufferView];
                const tinygltf::Buffer &buffer = mdl.buffers[view.buffer];
                const uint8_t *basePtr = buffer.data.data() + view.byteOffset + accessor.byteOffset;
                size_t componentSize = tinygltf::GetComponentSizeInBytes(static_cast<uint32_t>(accessor.componentType));
                size_t stride = view.byteStride != 0 ? view.byteStride : (components * componentSize);
                std::vector<float> result;
                result.reserve(accessor.count * components);
                for (size_t i = 0; i < accessor.count; ++i)
                {
                    const uint8_t *ptr = basePtr + i * stride;
                    if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT)
                    {
                        const float *data = reinterpret_cast<const float*>(ptr);
                        for (int c = 0; c < components; ++c) result.push_back(data[c]);
                    }
                    else if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT)
                    {
                        const uint16_t *data = reinterpret_cast<const uint16_t*>(ptr);
                        for (int c = 0; c < components; ++c) {
                            float val = static_cast<float>(data[c]);
                            if (accessor.normalized) val /= 65535.0f;
                            result.push_back(val);
                        }
                    }
                    else
                    {
                        for (int c = 0; c < components; ++c) result.push_back(0.0f);
                    }
                }
                return result;
            };

            const tinygltf::Accessor &posAcc = model.accessors[primitive.attributes.at("POSITION")];
            const tinygltf::Accessor &texAcc = model.accessors[primitive.attributes.at("TEXCOORD_0")];
            const tinygltf::Accessor &normAcc = model.accessors[primitive.attributes.at("NORMAL")];
            
            std::vector<float> posData = readAttributeData(posAcc, model, 3);
            std::vector<float> texData = readAttributeData(texAcc, model, 2);
            std::vector<float> normData = readAttributeData(normAcc, model, 3);
            
            std::vector<float> tangentData;
            bool hasTangent = primitive.attributes.find("TANGENT") != primitive.attributes.end();
            if (hasTangent) {
                const tinygltf::Accessor &tangAcc = model.accessors[primitive.attributes.at("TANGENT")];
                tangentData = readAttributeData(tangAcc, model, 4);
            }

            size_t vertexStartIdx = object->vertices.size();
            
            for (size_t i = 0; i < posAcc.count; ++i)
            {
                Vertex vertex;

                glm::vec3 rawPos(posData[i*3+0], posData[i*3+1], posData[i*3+2]);
                glm::vec3 rawNorm(normData[i*3+0], normData[i*3+1], normData[i*3+2]);

                glm::vec4 transformedPos = nodeMatrix * glm::vec4(rawPos, 1.0f);
                vertex.pos = glm::vec3(transformedPos) / transformedPos.w;
                vertex.normal = glm::normalize(normalMatrix * rawNorm);

                vertex.texCoord = glm::vec2(texData[i*2+0], texData[i*2+1]);
                
                if (hasTangent && !tangentData.empty()) {
                    glm::vec3 rawTangent(tangentData[i*4+0], tangentData[i*4+1], tangentData[i*4+2]);
                    float handedness = tangentData[i*4+3];
                    glm::vec3 transformedTangent = glm::normalize(normalMatrix * rawTangent);
                    vertex.tangent = glm::vec4(transformedTangent, handedness);
                } else {
                    vertex.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
                }

                object->vertices.push_back(vertex);
            }

            if (primitive.indices >= 0)
            {
                const tinygltf::Accessor &idxAcc = model.accessors[primitive.indices];
                const tinygltf::BufferView &idxView = model.bufferViews[idxAcc.bufferView];
                const tinygltf::Buffer &idxBuffer = model.buffers[idxView.buffer];
                
                const uint8_t *idxBasePtr = idxBuffer.data.data() + idxView.byteOffset + idxAcc.byteOffset;
                size_t idxStride = tinygltf::GetComponentSizeInBytes(static_cast<uint32_t>(idxAcc.componentType));
                
                for (size_t i = 0; i < idxAcc.count; ++i)
                {
                    const uint8_t *ptr = idxBasePtr + i * idxStride;
                    uint32_t index = 0;
                    
                    if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
                        index = *reinterpret_cast<const uint16_t*>(ptr);
                    } else if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) {
                        index = *reinterpret_cast<const uint32_t*>(ptr);
                    } else if (idxAcc.componentType == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
                        index = *reinterpret_cast<const uint8_t*>(ptr);
                    } else {
                        err("Unsupported index component type", 1);
                        continue;
                    }
                    object->indices.push_back(static_cast<uint32_t>(vertexStartIdx + index));
                }
            }
            else
            {
                for (size_t i = 0; i < posAcc.count; ++i) {
                    object->indices.push_back(static_cast<uint32_t>(vertexStartIdx + i));
                }
            }
        }
    }

    for (size_t i = baseIndexOffset; i + 2 < object->indices.size(); i += 3) {
        std::swap(object->indices[i], object->indices[i+1]);
    }

    return true;
}

void computeBoundingSphere(_Object& obj) {
    if (obj.vertices.empty()) return;

    glm::vec3 min = obj.vertices[0].pos;
    glm::vec3 max = obj.vertices[0].pos;

    for (const auto& v : obj.vertices) {
        min = glm::min(min, v.pos);
        max = glm::max(max, v.pos);
    }

    obj.localCenter = (min + max) * 0.5f;
    obj.localRadius = glm::length(max - obj.localCenter);
}

void createShadowResources(VkImage& shadowImage, VmaAllocation& shadowImageMemory, VkImageView& shadowImageView, VkImageView shadowLayerImageViews[4], VkSampler& shadowSampler, VkRenderPass& shadowRenderPass, VkFramebuffer shadowFramebuffers[4], VkPhysicalDevice physical_device, VkDevice device, VmaAllocator allocator) {
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = SHADOW_MAP_WIDTH;
    imageInfo.extent.height = SHADOW_MAP_HEIGHT;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 4;
    imageInfo.format = VK_FORMAT_D32_SFLOAT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    
    VmaAllocationCreateInfo allocInfo{};
    allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
    vmaCreateImage(allocator, &imageInfo, &allocInfo, &shadowImage, &shadowImageMemory, nullptr);

    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = shadowImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    viewInfo.format = VK_FORMAT_D32_SFLOAT;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 4;
    vkCreateImageView(device, &viewInfo, nullptr, &shadowImageView);

    for(int i=0; i<4; ++i) {
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.subresourceRange.baseArrayLayer = i;
        viewInfo.subresourceRange.layerCount = 1;
        vkCreateImageView(device, &viewInfo, nullptr, &shadowLayerImageViews[i]);
    }

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
    samplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    samplerInfo.compareEnable = VK_TRUE;
    samplerInfo.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    vkCreateSampler(device, &samplerInfo, nullptr, &shadowSampler);

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = VK_FORMAT_D32_SFLOAT;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 0;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependency.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &depthAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;

    VkSubpassDependency toMain{};
    toMain.srcSubpass = 0;
    toMain.dstSubpass = VK_SUBPASS_EXTERNAL;
    toMain.srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    toMain.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    toMain.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    toMain.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    VkSubpassDependency shadowDependencies[] = {dependency, toMain};

    renderPassInfo.dependencyCount = 2;
    renderPassInfo.pDependencies = shadowDependencies;
    vkCreateRenderPass(device, &renderPassInfo, nullptr, &shadowRenderPass);

    for(int i=0; i<4; ++i) {
        VkFramebufferCreateInfo fbInfo{};
        fbInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbInfo.renderPass = shadowRenderPass;
        fbInfo.attachmentCount = 1;
        fbInfo.pAttachments = &shadowLayerImageViews[i];
        fbInfo.width = SHADOW_MAP_WIDTH;
        fbInfo.height = SHADOW_MAP_HEIGHT;
        fbInfo.layers = 1;
        vkCreateFramebuffer(device, &fbInfo, nullptr, &shadowFramebuffers[i]);
    }
}

void updateCSMData(glm::mat4* cascadeViewProjMatrices, glm::vec4* cascadeSplits, glm::vec4* cascadeTexelSizes, glm::mat4 view, glm::mat4 proj, glm::vec3 lightDir, float nearPlane, float farPlane, glm::vec3 sceneMin, glm::vec3 sceneMax)
{
    for (int i = 0; i < 4; ++i) cascadeViewProjMatrices[i] = glm::mat4(1.0f);
    *cascadeSplits = glm::vec4(farPlane);
    *cascadeTexelSizes = glm::vec4(0.0f);
    if (glm::dot(lightDir, lightDir) < 1e-8f || farPlane <= nearPlane) return;

    const float lambda = 0.5f;
    float splits[4];
    for (int i = 0; i < 4; i++) {
        float p = (float)(i + 1) / 4.0f;
        float log_val = nearPlane * std::pow(farPlane / nearPlane, p);
        float uniform = nearPlane + (farPlane - nearPlane) * p;
        splits[i] = lambda * log_val + (1.0f - lambda) * uniform;
    }
    *cascadeSplits = glm::vec4(splits[0], splits[1], splits[2], splits[3]);

    const glm::vec3 lightDirNorm = glm::normalize(lightDir);
    const glm::mat4 invView = glm::inverse(view);
    const glm::vec3 camPos = glm::vec3(invView[3]);

    const float tanHalfFovY = std::abs(1.0f / proj[1][1]);
    const float fovY = 2.0f * std::atan(tanHalfFovY);
    const float aspect = std::abs(proj[1][1] / proj[0][0]);

    for (int i = 0; i < 4; i++) {
        const float n = (i == 0) ? nearPlane : splits[i - 1];
        const float f = splits[i];

        glm::mat4 cascadeProj = glm::perspective(fovY, aspect, n, f);
        glm::mat4 invCascadeProj = glm::inverse(cascadeProj);

        glm::vec4 frustumCorners[8] = {
            glm::vec4(-1.0f, -1.0f, 0.0f, 1.0f), glm::vec4( 1.0f, -1.0f, 0.0f, 1.0f),
            glm::vec4( 1.0f,  1.0f, 0.0f, 1.0f), glm::vec4(-1.0f,  1.0f, 0.0f, 1.0f),
            glm::vec4(-1.0f, -1.0f, 1.0f, 1.0f), glm::vec4( 1.0f, -1.0f, 1.0f, 1.0f),
            glm::vec4( 1.0f,  1.0f, 1.0f, 1.0f), glm::vec4(-1.0f,  1.0f, 1.0f, 1.0f)
        };
        for (int j = 0; j < 8; ++j) {
            glm::vec4 c = invCascadeProj * frustumCorners[j];
            frustumCorners[j] = c / c.w;
        }

        glm::vec3 center(0.0f);
        for (int j = 0; j < 8; ++j)
            center += glm::vec3(invView * frustumCorners[j]);
        center /= 8.0f;

        float radius = 0.0f;
        for (int j = 0; j < 8; ++j)
            radius = glm::max(radius, glm::length(glm::vec3(invView * frustumCorners[j]) - center));
        radius = std::ceil(radius * 16.0f) / 16.0f;
        radius = glm::max(radius, 1e-3f);

        const glm::vec3 up = (std::abs(lightDirNorm.y) > 0.99f) ? glm::vec3(0.0f, 0.0f, 1.0f)
                                                                : glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 lightEye = center - lightDirNorm * radius;
        const glm::mat4 lightView = glm::lookAt(lightEye, center, up);

        float zMin = 0.0f;
        float zMax = 2.0f * radius;
        for (int c = 0; c < 8; ++c) {
            glm::vec3 corner((c & 1) ? sceneMax.x : sceneMin.x,
                             (c & 2) ? sceneMax.y : sceneMin.y,
                             (c & 4) ? sceneMax.z : sceneMin.z);
            float d = -glm::vec3(lightView * glm::vec4(corner, 1.0f)).z;
            zMin = glm::min(zMin, d);
            zMax = glm::max(zMax, d);
        }
        const float margin = 1.0f + 0.01f * (zMax - zMin);
        zMin -= margin;
        zMax += margin;

        glm::mat4 lightOrtho = glm::ortho(-radius, radius, -radius, radius, zMin, zMax);

        // texel snapping: ortho[3][0..1] is an NDC offset, so 2/W is correct
        const glm::mat4 lightViewProj = lightOrtho * lightView;
        glm::vec4 shadowCamPos = lightViewProj * glm::vec4(camPos, 1.0f);
        glm::vec2 shadowPixelPos = glm::vec2(shadowCamPos.x, shadowCamPos.y) * (float)SHADOW_MAP_WIDTH / 2.0f;
        glm::vec2 pixelOffset = glm::round(shadowPixelPos) - shadowPixelPos;
        glm::vec2 ndcOffset = pixelOffset * (2.0f / (float)SHADOW_MAP_WIDTH);
        lightOrtho[3][0] += ndcOffset.x;
        lightOrtho[3][1] += ndcOffset.y;

        cascadeViewProjMatrices[i] = lightOrtho * lightView;
        (*cascadeTexelSizes)[i] = 2.0f * radius / (float)SHADOW_MAP_WIDTH;
    }
}

void createShadowPipeline(const std::string vertex_shader_path, const std::string frag_shader_path, VkShaderModule *shadow_vert_shader_module, VkShaderModule *shadow_frag_shader_module, VkDescriptorSetLayout *descriptor_set_layout, std::vector<VkDynamicState> dynamic_states, VkPipelineLayout *pipeline_layout, VkPipeline *pipeline, VkRenderPass shadow_render_pass, VkDevice device)
{
    auto vertShaderCode = readFile(vertex_shader_path);
    auto fragShaderCode = readFile(frag_shader_path);

    createShaderModule(vertShaderCode, shadow_vert_shader_module, device);
    createShaderModule(fragShaderCode, shadow_frag_shader_module, device);

    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = *shadow_vert_shader_module;
    vertShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = *shadow_frag_shader_module;
    fragShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkVertexInputBindingDescription shadowBindingDesc{};
    shadowBindingDesc.binding = 0;
    shadowBindingDesc.stride = sizeof(Vertex);
    shadowBindingDesc.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription shadowAttributeDesc{};
    shadowAttributeDesc.binding = 0;
    shadowAttributeDesc.location = 0;
    shadowAttributeDesc.format = VK_FORMAT_R32G32B32_SFLOAT;
    shadowAttributeDesc.offset = offsetof(Vertex, pos);

    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.pVertexBindingDescriptions = &shadowBindingDesc;
    vertexInputInfo.vertexAttributeDescriptionCount = 1;
    vertexInputInfo.pVertexAttributeDescriptions = &shadowAttributeDesc;

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = nullptr;
    viewportState.scissorCount = 1;
    viewportState.pScissors = nullptr;

    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    
    rasterizer.depthBiasEnable = VK_TRUE;
    rasterizer.depthBiasConstantFactor = 1.25f;
    rasterizer.depthBiasSlopeFactor = 2.0f;
    rasterizer.depthBiasClamp = 0.0f;

    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo depthStencil{};
    depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depthStencil.depthTestEnable = VK_TRUE;
    depthStencil.depthWriteEnable = VK_TRUE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    depthStencil.depthBoundsTestEnable = VK_FALSE;
    depthStencil.stencilTestEnable = VK_FALSE;

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamic_states.size());
    dynamicState.pDynamicStates = dynamic_states.data();

    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = descriptor_set_layout;

    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    pushConstantRange.offset = 0;
    pushConstantRange.size = sizeof(_PushConstantsData);
    
    pipelineLayoutInfo.pushConstantRangeCount = 1;
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, pipeline_layout) != VK_SUCCESS) {
        err("Failed to create shadow pipeline layout", 1);
    }

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 0;
    colorBlending.pAttachments = nullptr;

    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = *pipeline_layout;
    
    pipelineInfo.renderPass = shadow_render_pass;
    pipelineInfo.subpass = 0;
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, pipeline) != VK_SUCCESS) {
        err("Failed to create shadow graphics pipeline", 1);
    }
}

void generateMipmaps(VkImage image, VkFormat imageFormat, int32_t texWidth, int32_t texHeight, uint32_t mipLevels, VkDevice device, VkPhysicalDevice physicalDevice, VkCommandPool commandPool, VkQueue graphicsQueue)
{
    VkFormatProperties formatProperties;
    vkGetPhysicalDeviceFormatProperties(physicalDevice, imageFormat, &formatProperties);
    if (!(formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
        err("Texture format does not support linear filtering for mipmaps", 1);
    }

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.image = image;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;
    barrier.subresourceRange.baseMipLevel = 1;
    barrier.subresourceRange.levelCount = mipLevels - 1;

    barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.srcAccessMask = 0;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vkCmdPipelineBarrier(
        commandBuffer,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
        0, nullptr, 0, nullptr, 1, &barrier);

    int32_t mipWidth = texWidth;
    int32_t mipHeight = texHeight;

    for (uint32_t i = 1; i < mipLevels; i++) {
        barrier.subresourceRange.baseMipLevel = i - 1;
        barrier.subresourceRange.levelCount = 1;
        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

        vkCmdPipelineBarrier(
            commandBuffer,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
            0, nullptr, 0, nullptr, 1, &barrier);

        VkImageBlit blit{};
        blit.srcOffsets[0] = { 0, 0, 0 };
        blit.srcOffsets[1] = { mipWidth, mipHeight, 1 };
        blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.srcSubresource.mipLevel = i - 1;
        blit.srcSubresource.baseArrayLayer = 0;
        blit.srcSubresource.layerCount = 1;

        blit.dstOffsets[0] = { 0, 0, 0 };
        blit.dstOffsets[1] = { mipWidth > 1 ? mipWidth / 2 : 1, mipHeight > 1 ? mipHeight / 2 : 1, 1 };
        blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.dstSubresource.mipLevel = i;
        blit.dstSubresource.baseArrayLayer = 0;
        blit.dstSubresource.layerCount = 1;

        vkCmdBlitImage(
            commandBuffer,
            image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1, &blit,
            VK_FILTER_LINEAR);

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

        vkCmdPipelineBarrier(
            commandBuffer,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
            0, nullptr, 0, nullptr, 1, &barrier);

        if (mipWidth > 1) mipWidth /= 2;
        if (mipHeight > 1) mipHeight /= 2;
    }

    barrier.subresourceRange.baseMipLevel = mipLevels - 1;
    barrier.subresourceRange.levelCount = 1;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vkCmdPipelineBarrier(
        commandBuffer,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0,
        0, nullptr, 0, nullptr, 1, &barrier);

    vkEndCommandBuffer(commandBuffer);

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    VkFence fence;
    vkCreateFence(device, &fenceInfo, nullptr, &fence);

    vkQueueSubmit(graphicsQueue, 1, &submitInfo, fence);
    vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);

    vkDestroyFence(device, fence, nullptr);
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
}