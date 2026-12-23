#pragma once

#include "Renderer/BmFont.h"
#include "Platform/Vulkan/VulkanCommandBuffer.h"
#include "Platform/Vulkan/VulkanPipeline.h"
#include "Platform/Vulkan/VulkanTexture2D.h"

#include <glm/glm.hpp>
#include <vulkan/vulkan.h>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace JuicyEngine
{
class VulkanContext;

struct UiVertex
{
    glm::vec2 Position;
    glm::vec2 TexCoord;
    glm::vec4 Color;
};

struct UiDrawRun
{
    uint32_t FirstIndex = 0;
    uint32_t IndexCount = 0;
    VkDescriptorSet Texture = VK_NULL_HANDLE;
};

class VulkanUiRenderer
{
public:
    explicit VulkanUiRenderer(VulkanContext& context);
    ~VulkanUiRenderer();

    void Init(uint32_t framesInFlight);
    void CreatePipeline(VkRenderPass renderPass, uint32_t colorAttachmentCount = 1);
    void DestroyPipeline();
    void Shutdown();

    void BeginFrame();

    void DrawQuad(const glm::vec4& rect, const glm::vec4& color);
    void DrawQuad(const glm::vec4& rect, VkDescriptorSet texture,
                  const glm::vec4& color = {1.0f, 1.0f, 1.0f, 1.0f});
    void DrawQuad(const glm::vec4& rect, VkDescriptorSet texture,
                  const glm::vec4& uvRect, const glm::vec4& color);

    void DrawText(const BmFont& font, VkDescriptorSet atlasDescriptor,
                  std::string_view text, glm::vec2 topLeft,
                  float lineHeightPx, const glm::vec4& color);

    void Upload(uint32_t frameIndex);
    void Record(VulkanRenderCommandBuffer& cb, uint32_t frameIndex, VkExtent2D viewport);

    VkDescriptorSetLayout GetDescriptorSetLayout() const { return m_DescriptorSetLayout; }
    VkDescriptorPool GetDescriptorPool() const { return m_DescriptorPool; }

private:
    struct FrameBuffers
    {
        VkBuffer VertexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory VertexMemory = VK_NULL_HANDLE;
        VkDeviceSize VertexCapacity = 0;
        void* VertexMapped = nullptr;

        VkBuffer IndexBuffer = VK_NULL_HANDLE;
        VkDeviceMemory IndexMemory = VK_NULL_HANDLE;
        VkDeviceSize IndexCapacity = 0;
        void* IndexMapped = nullptr;
    };

    void CreateDescriptorResources();

    void CreateWhiteTexture();
    void CreateFrameBuffers(uint32_t framesInFlight);
    void DestroyFrameBuffers();
    void EnsureBufferCapacity(uint32_t frameIndex, VkDeviceSize vertexBytes, VkDeviceSize indexBytes);

private:
    VulkanContext& m_Context;

    std::vector<UiVertex>  m_Vertices;
    std::vector<uint32_t>  m_Indices;
    std::vector<UiDrawRun> m_DrawRuns;

    VkDescriptorSetLayout m_DescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool m_DescriptorPool = VK_NULL_HANDLE;
    VulkanPipeline m_Pipeline;

    std::unique_ptr<VulkanTexture2D> m_WhiteTextureImage;
    VkSampler m_WhiteSampler = VK_NULL_HANDLE;
    VkDescriptorSet m_WhiteTexture = VK_NULL_HANDLE;

    std::vector<FrameBuffers> m_FrameBuffers;
    uint32_t m_FramesInFlight = 0;
};
} // namespace JuicyEngine
