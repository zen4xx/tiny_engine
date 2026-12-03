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

    createDescriptorPool(&scene_data.descriptorPool, static_cast<uint32_t>(objects.size()) + 1, allocator, device);
    createDescriptorSets(scene_data.descriptorSets, descriptor_set_layout, static_cast<uint32_t>(objects.size()) + 1, scene_data.descriptorPool, device);
    int i = 0;
    for (auto it = objects.begin(); it != objects.end(); ++it)
    {
        addDescriptorSet(scene_data.descriptorSets[i], scene_data.uniformBuffer, it->textureImageView, it->metalRoughnessImageView, it->normalImageView, *it->sampler, shadow_view, shadow_sampler, scene_data.skyboxView, scene_data.skyboxSampler, device);
        it->dc_index = i;
        ++i;
    }

    createSkyboxDescriptorSet(scene_data.skyboxPool, scene_data.skyboxSet, descriptor_set_layout, scene_data.uniformBuffer, scene_data.skyboxView, scene_data.skyboxSampler, device);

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

    if (scene_data.uniformBufferMemory != VK_NULL_HANDLE && scene_data.uniformBufferMapped != nullptr)
    {
        vmaUnmapMemory(allocator, scene_data.uniformBufferMemory);
        scene_data.uniformBufferMapped = nullptr;
    }
    
    if (scene_data.uniformBuffer != VK_NULL_HANDLE)
    {
        vmaDestroyBuffer(allocator, scene_data.uniformBuffer, scene_data.uniformBufferMemory);
    }

    if (scene_data.skyboxView != VK_NULL_HANDLE)
        vkDestroyImageView(device, scene_data.skyboxView, nullptr);
    if (scene_data.skyboxImage != VK_NULL_HANDLE)
        vmaDestroyImage(allocator, scene_data.skyboxImage, scene_data.skyboxMemory);
    if (scene_data.skyboxSampler != VK_NULL_HANDLE)
        vkDestroySampler(device, scene_data.skyboxSampler, nullptr);

    destroySkybox(skybox, device);

    destroySkyboxDescriptorSet(scene_data.skyboxPool, device);
    scene_data.skyboxPool = VK_NULL_HANDLE;

    destroyDescriptorPool(device);

    isDeleted = 1;
}