#ifndef SCENE_H
#define SCENE_H
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../include/vk_mem_alloc.h"
#include "../renderer/renderer_util.h"
#include "../renderer/skybox.h"

void delete_object(_Object &obj, VmaAllocator allocator, VkDevice device);

class _Scene
{
public:
    _Scene(VmaAllocator allocator)
    {
        for (int f = 0; f < TINY_ENGINE_MAX_FRAMES_IN_FLIGHT; ++f)
            createUniformBuffer(&scene_data.uniformBuffers[f], &scene_data.uniformBuffersMemory[f], &scene_data.uniformBuffersMapped[f], allocator);
    }

public:
    void createDescriptorSetsForScene(VkExtent2D extent, VmaAllocator allocator, VkDescriptorSetLayout descriptor_set_layout, VkImageView shadow_view, VkSampler shadow_sampler, VkDevice device);
    void destroyDescriptorPool(VkDevice device);
    void deleteScene(VmaAllocator allocator, VkDevice device);

    inline void deleteObject(_Object &obj, VmaAllocator allocator, VkDevice device) { delete_object(obj, allocator, device); };

    inline void setDrawDistance(float distance) { draw_distance = distance; };

public:
    bool isDescriptorSetsCreated = 0;
    bool isDeleted = 0;

    std::vector<_Object> objects;
    float draw_distance = 10;

    EnvSun env{};
    Skybox skybox;

    _SceneData scene_data;
};

#endif