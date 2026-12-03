#ifndef RENDERER_UTIL
#define RENDERER_UTIL
#include <atomic>
#include <cstddef>
#include <vulkan/vulkan_core.h>
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <vector>
#include <cstring>
#include <cstdlib>
#include <optional>
#include <memory>
#include <unordered_map>
#include "../include/stb_image.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include "skybox.h"

#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#include "../include/tiny_gltf.h"
#include "../include/vk_mem_alloc.h"

#define TINY_ENGINE_MAX_MSAA_QUALITY 255
#define MAX_POINT_LIGHTS_COUNT 16
#define TINY_ENGINE_MAX_FRAMES_IN_FLIGHT 2

struct QueueFamilyIndices
{
    std::optional<uint32_t> graphicsFamily;
    std::optional<uint32_t> presentFamily;

    bool isComplete()
    {
        return graphicsFamily.has_value() && presentFamily.has_value();
    }
};

struct SwapChainSupportDetails
{
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

struct ThreadData
{
    std::vector<VkCommandBuffer> command_buffers;
    VkCommandPool command_pool;

    bool is_cmd_buffer_recorded;
};

struct Vertex
{
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 texCoord;
    glm::vec4 tangent;

    static VkVertexInputBindingDescription getBindingDescription()
    {
        VkVertexInputBindingDescription description{};
        description.binding = 0;
        description.stride = sizeof(Vertex);
        description.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

        return description;
    }

    static std::array<VkVertexInputAttributeDescription, 4> getAttributeDescriptions()
    {
        std::array<VkVertexInputAttributeDescription, 4> attributeDescriptions{};

        attributeDescriptions[0].binding = 0;
        attributeDescriptions[0].location = 0;
        attributeDescriptions[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributeDescriptions[0].offset = offsetof(Vertex, pos);

        attributeDescriptions[1].binding = 0;
        attributeDescriptions[1].location = 1;
        attributeDescriptions[1].format = VK_FORMAT_R32G32_SFLOAT;
        attributeDescriptions[1].offset = offsetof(Vertex, texCoord);

        attributeDescriptions[2].binding = 0;
        attributeDescriptions[2].location = 2;
        attributeDescriptions[2].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributeDescriptions[2].offset = offsetof(Vertex, normal);

        attributeDescriptions[3].binding = 0;
        attributeDescriptions[3].location = 3;
        attributeDescriptions[3].format = VK_FORMAT_R32G32B32A32_SFLOAT;
        attributeDescriptions[3].offset = offsetof(Vertex, tangent);

        return attributeDescriptions;
    }
};

// _StructName or _ClassName means that a local object

struct _UniformBufferObject
{
    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
    
    alignas(16) glm::vec3 dirLight;
    alignas(16) glm::vec3 dirLightColor; 
    alignas(16) glm::vec3 ambient; 
    
    alignas(16) glm::vec4 point_light_colors[MAX_POINT_LIGHTS_COUNT];
    alignas(16) glm::vec4 point_light_pos[MAX_POINT_LIGHTS_COUNT];

    alignas(4) int point_lights_count;
    float _padding[3];

    alignas(16) glm::mat4 cascadeViewProjMatrices[4];
    alignas(16) glm::vec4 cascadeSplits;
    alignas(16) glm::vec4 cascadeTexelSizes;
};

struct _PushConstantsData
{ 
    glm::mat4 model;
    glm::mat4 lightSpaceMatrix;
};

struct _Object
{
    int dc_index; //descriptor set index 
    std::atomic_bool is_alive;
    _PushConstantsData pc_data;
    
    VkBuffer vertexBuffer;
    VmaAllocation vertexBufferMemory;
    
    VkBuffer indexBuffer;
    VmaAllocation indexBufferMemory;
    
    VkImage textureImage;
    VkImageView textureImageView;
    VmaAllocation textureImageMemory;

    VkImage metalRoughnessImage;
    VkImageView metalRoughnessImageView;
    VmaAllocation metalRoughnessImageMemory;

    VkImage normalImage;
    VkImageView normalImageView;
    VmaAllocation normalImageMemory;

    VkSampler *sampler;
    
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    glm::vec3 localCenter{0.0f};  
    float localRadius{0.0f};

    _Object() noexcept
        : dc_index(-1),
          is_alive(true),
          pc_data{},
          vertexBuffer(VK_NULL_HANDLE),
          vertexBufferMemory(VK_NULL_HANDLE),
          indexBuffer(VK_NULL_HANDLE),
          indexBufferMemory(VK_NULL_HANDLE),
          textureImage(VK_NULL_HANDLE),
          textureImageView(VK_NULL_HANDLE),
          textureImageMemory(VK_NULL_HANDLE),
          metalRoughnessImage(VK_NULL_HANDLE),
          metalRoughnessImageView(VK_NULL_HANDLE),
          metalRoughnessImageMemory(VK_NULL_HANDLE),
          normalImage(VK_NULL_HANDLE),
          normalImageView(VK_NULL_HANDLE),
          normalImageMemory(VK_NULL_HANDLE),
          sampler(nullptr),
          vertices(),
          indices(),
          localCenter(0.0f),
          localRadius(0.0f)
    {}

    _Object(_Object&& other) noexcept
        : dc_index(other.dc_index),
          is_alive(other.is_alive.load()),
          pc_data(std::move(other.pc_data)),
          vertexBuffer(other.vertexBuffer),
          vertexBufferMemory(other.vertexBufferMemory),
          indexBuffer(other.indexBuffer),
          indexBufferMemory(other.indexBufferMemory),
          textureImage(other.textureImage),
          textureImageView(other.textureImageView),
          textureImageMemory(other.textureImageMemory),
          metalRoughnessImage(other.metalRoughnessImage),
          metalRoughnessImageView(other.metalRoughnessImageView),
          metalRoughnessImageMemory(other.metalRoughnessImageMemory),
          normalImage(other.normalImage),
          normalImageView(other.normalImageView),
          normalImageMemory(other.normalImageMemory),
          sampler(other.sampler),
          vertices(std::move(other.vertices)),
          indices(std::move(other.indices)),
          localCenter(other.localCenter),
          localRadius(other.localRadius)
    {
        other.vertexBuffer = VK_NULL_HANDLE;
        other.vertexBufferMemory = VK_NULL_HANDLE;
        other.indexBuffer = VK_NULL_HANDLE;
        other.indexBufferMemory = VK_NULL_HANDLE;
        other.textureImage = VK_NULL_HANDLE;
        other.textureImageView = VK_NULL_HANDLE;
        other.textureImageMemory = VK_NULL_HANDLE;
        other.metalRoughnessImage = VK_NULL_HANDLE;
        other.metalRoughnessImageView = VK_NULL_HANDLE;
        other.metalRoughnessImageMemory = VK_NULL_HANDLE;
        other.normalImage = VK_NULL_HANDLE;
        other.normalImageView = VK_NULL_HANDLE;
        other.normalImageMemory = VK_NULL_HANDLE;
        other.sampler = nullptr;
    }

    _Object& operator=(_Object&& other) noexcept
    {
        if (this != &other)
        {
            dc_index = other.dc_index;
            is_alive.store(other.is_alive.load());
            pc_data = std::move(other.pc_data);

            vertexBuffer = other.vertexBuffer;
            vertexBufferMemory = other.vertexBufferMemory;
            indexBuffer = other.indexBuffer;
            indexBufferMemory = other.indexBufferMemory;
            textureImage = other.textureImage;
            textureImageView = other.textureImageView;
            textureImageMemory = other.textureImageMemory;
            metalRoughnessImage = other.metalRoughnessImage;
            metalRoughnessImageView = other.metalRoughnessImageView;
            metalRoughnessImageMemory = other.metalRoughnessImageMemory;
            normalImage = other.normalImage;
            normalImageView = other.normalImageView;
            normalImageMemory = other.normalImageMemory;
            sampler = other.sampler;

            vertices = std::move(other.vertices);
            indices = std::move(other.indices);
            localCenter = other.localCenter;
            localRadius = other.localRadius;

            other.vertexBuffer = VK_NULL_HANDLE;
            other.vertexBufferMemory = VK_NULL_HANDLE;
            other.indexBuffer = VK_NULL_HANDLE;
            other.indexBufferMemory = VK_NULL_HANDLE;
            other.textureImage = VK_NULL_HANDLE;
            other.textureImageView = VK_NULL_HANDLE;
            other.textureImageMemory = VK_NULL_HANDLE;
            other.metalRoughnessImage = VK_NULL_HANDLE;
            other.metalRoughnessImageView = VK_NULL_HANDLE;
            other.metalRoughnessImageMemory = VK_NULL_HANDLE;
            other.normalImage = VK_NULL_HANDLE;
            other.normalImageView = VK_NULL_HANDLE;
            other.normalImageMemory = VK_NULL_HANDLE;
            other.sampler = nullptr;
        }
        return *this;
    }

    _Object(const _Object&) = delete;
    _Object& operator=(const _Object&) = delete;
};


struct _SceneData
{
    glm::vec3 dirLight = {0.0f, 0.0f, 0.0f};
    glm::vec3 dirLightColor = {1.0f, 1.0f, 1.0f};
    glm::vec3 ambient = {0.1f, 0.1f, 0.1f};
    
    int pointLightsCount = 0;
    
    glm::vec4 pointLightColors[MAX_POINT_LIGHTS_COUNT] = {};
    glm::vec4 pointLightPos[MAX_POINT_LIGHTS_COUNT] = {};
    
    glm::mat4 view;
    glm::mat4 proj;
    
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;
    uint32_t descriptorStride = 0;
    
    VkBuffer uniformBuffers[TINY_ENGINE_MAX_FRAMES_IN_FLIGHT] = {};
    VmaAllocation uniformBuffersMemory[TINY_ENGINE_MAX_FRAMES_IN_FLIGHT] = {};
    void *uniformBuffersMapped[TINY_ENGINE_MAX_FRAMES_IN_FLIGHT] = {};

    glm::mat4 cascadeViewProjMatrices[4] = { glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f), glm::mat4(1.0f) };
    glm::vec4 cascadeSplits = glm::vec4(0.0f);
    glm::vec4 cascadeTexelSizes = glm::vec4(0.0f);

    VkSampler skyboxSampler = VK_NULL_HANDLE;
    VkImage skyboxImage = VK_NULL_HANDLE;
    VkImageView skyboxView = VK_NULL_HANDLE;
    VmaAllocation skyboxMemory = VK_NULL_HANDLE;

    VkDescriptorPool skyboxPool = VK_NULL_HANDLE; 
    VkDescriptorSet skyboxSet = VK_NULL_HANDLE;
    VkDescriptorPool skyboxPools[TINY_ENGINE_MAX_FRAMES_IN_FLIGHT] = {};
    VkDescriptorSet skyboxSets[TINY_ENGINE_MAX_FRAMES_IN_FLIGHT] = {};
};

struct EnvSun {
    glm::vec3 toSun{0, 1, 0};
    glm::vec3 color{1};
};

bool loadModel(const std::string &filename, _Object *object);

void createInstance(const char *appName, VkInstance *instance, PFN_vkDebugUtilsMessengerCallbackEXT debugCallback, const std::vector<const char *> &validationLayers, bool isDebug);
void setupDebugMessenger(VkInstance instance, VkDebugUtilsMessengerEXT *outMessenger,
                         PFN_vkDebugUtilsMessengerCallbackEXT debugCallback);
void pickPhysicalDevice(VkInstance *instance, VkPhysicalDevice *physical_device, VkSurfaceKHR surface, bool isDebug);
void createLogicalDevice(VkQueue *graphicsQueue, VkQueue *presentQueue, VkDevice *device, VkPhysicalDevice *physical_device, const std::vector<const char *> &validationLayers, VkSurfaceKHR surface, bool isDebug);
void createSwapChain(VkDevice device, VkPhysicalDevice physical_device, GLFWwindow *window, VkSurfaceKHR surface, VkSwapchainKHR *swap_chain, std::vector<VkImage> &swap_chain_images, VkFormat *format, VkExtent2D *swap_chain_extent);
void createImageViews(std::vector<VkImageView> &swap_chain_image_views, std::vector<VkImage> &swap_chain_images, VkFormat format, VkDevice device);
void createGraphicsPipeline(const std::string vertex_shader_path, const std::string frag_shader_path, VkShaderModule *vert_shader_module, VkShaderModule *frag_shader_module, VkDescriptorSetLayout *descriptor_set_layout, std::vector<VkDynamicState> dynamic_states, VkViewport *viewport, VkRect2D *scissor, VkExtent2D extent, VkRenderPass *render_pass, VkPipelineLayout *pipeline_layout, VkPipeline *pipeline, VkSampleCountFlagBits msaa_samples, VkDevice device);
void createRenderPass(VkRenderPass *render_pass, VkPipelineLayout *pipeline_layout, VkFormat swap_chain_image_format, VkSampleCountFlagBits msaa_samples, VkPhysicalDevice physical_device, VkDevice device);
void createFramebuffers(std::vector<VkFramebuffer> &framebuffers, std::vector<VkImageView> &swap_chain_image_views, VkRenderPass render_pass, VkExtent2D extent, VkImageView color_image_view, VkImageView depth_image_view, VkDevice device);
void createCommandPool(VkCommandPool *command_pool, VkSurfaceKHR surface, VkPhysicalDevice physical_device, VkDevice device);
void createCommandBuffers(std::vector<VkCommandBuffer> &command_buffers, VkCommandPool command_pool, int count, VkDevice device);
void createSecondaryCommandBuffers(std::vector<VkCommandBuffer> &command_buffers, VkCommandPool command_pool, int count, VkDevice device);
void createSyncObjects(std::vector<VkSemaphore> &imageAvailableSemaphores, std::vector<VkSemaphore> &renderFinishedSemaphores, std::vector<VkFence> &inFlightFences, int MAX_FRAMES_IN_FLIGHT, size_t swap_chain_image_count, VkDevice device);
void recordCommandBuffer(VkCommandBuffer command_buffer, std::vector<ThreadData> &threads, const std::vector<_Object> &objects, uint32_t image_index, const VkExtent2D &extent, const VkRenderPass &render_pass, const std::vector<VkFramebuffer> &framebuffers, const VkPipeline &graphics_pipeline, const VkPipelineLayout &pipeline_layout, uint32_t current_frame, const _SceneData &scene_data, VkRenderPass shadow_pass, const std::vector<VkFramebuffer> &shadow_framebuffers, const VkPipeline &shadow_pipeline, const VkPipelineLayout &shadow_layout, const Skybox &skybox, VkDevice device);
void recreateSwapChain(VkSwapchainKHR *swap_chain, VkRenderPass render_pass, std::vector<VkFramebuffer> &framebuffers, GLFWwindow *window, VkSurfaceKHR surface, std::vector<VkImage> &images, std::vector<VkImageView> &image_views, VkFormat *format, VkExtent2D *extent, VkImageView color_image_view, VkImageView depth_image_view, VkPhysicalDevice physical_device, VkDevice device);
void createVertexBuffer(VkBuffer *vertex_buffer, std::vector<Vertex> vertices, VmaAllocation *vertex_buffer_memory, VkCommandPool command_pool, VkQueue graphics_queue, VmaAllocator allocator, VkPhysicalDevice physical_device, VkDevice device);
void createAllocator(VmaAllocator *allocator, VkInstance instance, VkPhysicalDevice physical_device, VkDevice device);
void createIndexBuffer(std::vector<uint32_t> indices, VkBuffer *index_buffer, VmaAllocation *index_buffer_memory, VkCommandPool command_pool, VkQueue graphics_queue, VmaAllocator allocator, VkDevice device);
void createDescriptorSetLayout(VkDescriptorSetLayout *descriptor_set_layout, VkDevice device);
void createUniformBuffer(VkBuffer *uniform_buffer, VmaAllocation *uniform_buffer_memory, void **uniform_buffer_mapped, VmaAllocator allocator);
void createDescriptorPool(VkDescriptorPool *descriptor_pool, uint32_t descriptor_count, VmaAllocator allocator, VkDevice device);
void addDescriptorSet(VkDescriptorSet descriptor_set, VkBuffer uniform_buffer, VkImageView texture_image_view, VkImageView mr_image_view, VkImageView normal_image_view, VkSampler texture_sampler, VkImageView shadow_view, VkSampler shadow_sampler, VkImageView skybox_view, VkSampler skybox_sampler, VkDevice device);
void createDescriptorSets(std::vector<VkDescriptorSet> &descriptor_sets, VkDescriptorSetLayout descriptor_set_layout, uint32_t count, VkDescriptorPool descriptor_pool, VkDevice device);
void createTextureImage(const char *texture_path, VkImage &image, VmaAllocation &image_memory, VmaAllocator allocator, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device, uint32_t mip_levels=1, VkPhysicalDevice physical_device=VK_NULL_HANDLE, bool srgb=true, uint32_t *out_mip_levels=nullptr);
VkFormat createEnvironmentTextureImage(const char *texture_path, VkImage &image, VmaAllocation &image_memory, VmaAllocator allocator, VkCommandPool command_pool, VkQueue graphics_queue, VkDevice device, VkPhysicalDevice physical_device, uint32_t &out_mip_levels, EnvSun* env);
void createTextureImageView(VkImageView *texture_image_view, VkImage image, VkDevice device, uint32_t mip_levels=1, VkFormat format=VK_FORMAT_R8G8B8A8_SRGB);
void createTextureSampler(VkSampler *texture_sampler, VkPhysicalDevice physical_device, VkDevice device, uint32_t mip_levels=1, VkSamplerAddressMode address_u=VK_SAMPLER_ADDRESS_MODE_REPEAT, VkSamplerAddressMode address_v=VK_SAMPLER_ADDRESS_MODE_REPEAT, VkSamplerAddressMode address_w=VK_SAMPLER_ADDRESS_MODE_REPEAT);
void createDepthResources(VkImage &depth_image, VmaAllocation &depth_image_memory, VkImageView &depth_image_view, VmaAllocator allocator, VkExtent2D swap_chain_extent, VkQueue graphics_queue, VkCommandPool command_pool, VkSampleCountFlagBits msaa_samples, VkPhysicalDevice physical_device, VkDevice device);
void createColorResources(VkImage &color_image, VmaAllocation &color_image_memory, VkImageView &color_image_view, VmaAllocator allocator, VkExtent2D swap_chain_extent, VkFormat swap_chain_image_format, VkQueue graphics_queue, VkCommandPool command_pool, VkSampleCountFlagBits msaa_samples, VkDevice device);
void computeBoundingSphere(_Object& obj);
void createShadowResources(VkImage& shadowImage, VmaAllocation& shadowImageMemory, VkImageView& shadowImageView, VkImageView shadowLayerImageViews[4], VkSampler& shadowSampler, VkRenderPass& shadowRenderPass, VkFramebuffer shadowFramebuffers[4], VkPhysicalDevice physical_device, VkDevice device, VmaAllocator allocator);
void createShadowPipeline(const std::string vertex_shader_path, VkPipelineLayout *pipeline_layout, VkRenderPass render_pass, VkPipeline *pipeline, VkDevice device);
void updateCSMData(glm::mat4* cascadeViewProjMatrices, glm::vec4* cascadeSplits, glm::vec4* cascadeTexelSizes, glm::mat4 view, glm::mat4 proj, glm::vec3 lightDir, float nearPlane, float farPlane, glm::vec3 sceneMin, glm::vec3 sceneMax);
void createShadowPipeline(const std::string vertex_shader_path, const std::string frag_shader_path, VkShaderModule *shadow_vert_shader_module, VkShaderModule *shadow_frag_shader_module, VkDescriptorSetLayout *descriptor_set_layout, std::vector<VkDynamicState> dynamic_states, VkPipelineLayout *pipeline_layout, VkPipeline *pipeline, VkRenderPass shadow_render_pass, VkDevice device);
void generateMipmaps(VkImage image, VkFormat imageFormat, int32_t texWidth, int32_t texHeight, uint32_t mipLevels, VkDevice device, VkPhysicalDevice physicalDevice, VkCommandPool commandPool, VkQueue graphicsQueue);

VkSampleCountFlagBits getMaxUsableSampleCount(VkPhysicalDevice physical_device);

std::vector<char> readFile(const std::string &filename);
#endif