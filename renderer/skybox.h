#ifndef SKYBOX_H
#define SKYBOX_H

#include <vulkan/vulkan_core.h>
#include <string>

struct Skybox
{
    VkShaderModule vertModule = VK_NULL_HANDLE;
    VkShaderModule fragModule = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

void createSkybox(Skybox &skybox, const std::string &vert_spv_path, const std::string &frag_spv_path, VkDescriptorSetLayout descriptorSetLayout, VkPipelineLayout pipelineLayout, VkRenderPass renderPass, VkSampleCountFlagBits msaaSamples, VkDevice device);
void destroySkybox(Skybox &skybox, VkDevice device);
void createSkyboxDescriptorSet(VkDescriptorPool &outPool, VkDescriptorSet &outSet, VkDescriptorSetLayout layout, VkBuffer uniformBuffer, VkImageView skyboxView, VkSampler skyboxSampler, VkDevice device);
void destroySkyboxDescriptorSet(VkDescriptorPool pool, VkDevice device);
void recordSkyboxDraw(VkCommandBuffer cmd, const Skybox &skybox, VkDescriptorSet skyboxSet, VkPipelineLayout pipelineLayout, VkExtent2D extent);

#endif