#include "scene.h"
#include "renderer_util.h"
#include "skybox.h"
#include <vulkan/vulkan_core.h>
#include <vector>

void delete_object(_Object &obj, VmaAllocator allocator, VkDevice device)
{

    if (obj.vertexBuffer != VK_NULL_HANDLE)
    {
        vmaDestroyBuffer(allocator, obj.vertexBuffer, obj.vertexBufferMemory);
    }
        
    if (obj.indexBuffer != VK_NULL_HANDLE)
    {
        vmaDestroyBuffer(allocator, obj.indexBuffer, obj.indexBufferMemory);
    }
        
    if (obj.textureImage != VK_NULL_HANDLE)
    {
        vkDestroyImageView(device, obj.textureImageView, nullptr);
        vmaDestroyImage(allocator, obj.textureImage, obj.textureImageMemory);
    }
        
    if (obj.normalImage != VK_NULL_HANDLE)
    {
        vkDestroyImageView(device, obj.normalImageView, nullptr);
        vmaDestroyImage(allocator, obj.normalImage, obj.normalImageMemory);
    }

    if (obj.metalRoughnessImage != VK_NULL_HANDLE)
    {
        vkDestroyImageView(device, obj.metalRoughnessImageView, nullptr);
        vmaDestroyImage(allocator, obj.metalRoughnessImage, obj.metalRoughnessImageMemory);
    }
}

void _Scene::createDescriptorSetsForScene(VkExtent2D extent, VmaAllocator allocator, VkDescriptorSetLayout descriptor_set_layout, VkImageView shadow_view, VkSampler shadow_sampler, VkDevice device)
{
    scene_data.proj = glm::perspective(glm::radians(45.0f), extent.width / (float)extent.height, 0.1f, draw_distance);

    const uint32_t stride = static_cast<uint32_t>(objects.size()) + 1;
    const uint32_t setCount = stride * TINY_ENGINE_MAX_FRAMES_IN_FLIGHT;
    scene_data.descriptorStride = stride;
    createDescriptorPool(&scene_data.descriptorPool, setCount, allocator, device);
    createDescriptorSets(scene_data.descriptorSets, descriptor_set_layout, setCount, scene_data.descriptorPool, device);
    int i = 0;
    for (auto it = objects.begin(); it != objects.end(); ++it)
    {
        for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
            addDescriptorSet(scene_data.descriptorSets[f * stride + i], scene_data.uniformBuffers[f], it->textureImageView, it->metalRoughnessImageView, it->normalImageView, *it->sampler, shadow_view, shadow_sampler, scene_data.skyboxView, scene_data.skyboxSampler, device);
        it->dc_index = i;
        ++i;
    }

    for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
        createSkyboxDescriptorSet(scene_data.skyboxPools[f], scene_data.skyboxSets[f], descriptor_set_layout, scene_data.uniformBuffers[f], scene_data.skyboxView, scene_data.skyboxSampler, device);

    isDescriptorSetsCreated = 1;
}

void _Scene::destroyDescriptorPool(VkDevice device)
{
    if (scene_data.descriptorPool != VK_NULL_HANDLE)
    {
        scene_data.descriptorSets.clear();

        vkDestroyDescriptorPool(device, scene_data.descriptorPool, nullptr);
        scene_data.descriptorPool = VK_NULL_HANDLE;
    }
}

void _Scene::deleteScene(VmaAllocator allocator, VkDevice device)
{
    for (auto it = objects.begin(); it != objects.end(); ++it)
    {
        delete_object(*it, allocator, device);
    }

    for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
    {
        if (scene_data.uniformBuffersMemory[f] != VK_NULL_HANDLE && scene_data.uniformBuffersMapped[f] != nullptr)
        {
            vmaUnmapMemory(allocator, scene_data.uniformBuffersMemory[f]);
            scene_data.uniformBuffersMapped[f] = nullptr;
        }
    }
    
    for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
    {
        if (scene_data.uniformBuffers[f] != VK_NULL_HANDLE)
        {
            vmaDestroyBuffer(allocator, scene_data.uniformBuffers[f], scene_data.uniformBuffersMemory[f]);
            scene_data.uniformBuffers[f] = VK_NULL_HANDLE;
        }
    }

    if (scene_data.skyboxView != VK_NULL_HANDLE)
        vkDestroyImageView(device, scene_data.skyboxView, nullptr);
    if (scene_data.skyboxImage != VK_NULL_HANDLE)
        vmaDestroyImage(allocator, scene_data.skyboxImage, scene_data.skyboxMemory);
    if (scene_data.skyboxSampler != VK_NULL_HANDLE)
        vkDestroySampler(device, scene_data.skyboxSampler, nullptr);

    destroySkybox(skybox, device);

    for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
    {
        destroySkyboxDescriptorSet(scene_data.skyboxPools[f], device);
        scene_data.skyboxPools[f] = VK_NULL_HANDLE;
    }

    destroyDescriptorPool(device);

    isDeleted = 1;
}