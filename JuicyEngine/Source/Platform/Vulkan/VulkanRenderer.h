#pragma once

#include <cstdint>
#include <memory>
#include <glm/mat4x4.hpp>
#include <vulkan/vulkan.h>
#include "VulkanPipeline.h"

namespace JuicyEngine
{
class VulkanContext;
class VulkanMeshLibrary;
class VulkanRenderCommandBuffer;
class VulkanRenderTarget;
class VulkanRenderer
{
public: 
    VulkanRenderer(VulkanContext& context, VulkanMeshLibrary& meshLibrary);
    ~VulkanRenderer();

    VulkanRenderer(const VulkanRenderer&) = delete;
    VulkanRenderer& operator=(const VulkanRenderer&) = delete;

    void Init(uint32_t framesInFlight);
    void Shutdown();

    void CreateViewportPipeline(VulkanRenderTarget& viewportRT);
    void DestroyViewportPipeline();

    void UpdateUniforms(uint32_t frameIndex, const glm::mat4& view,
                        const glm::mat4& proj, const glm::mat4& lightSpace);

    void RecordShadowPass(VulkanRenderCommandBuffer& cb, uint32_t frameIndex);
    void RecordMeshes(VulkanRenderCommandBuffer& cb, VulkanRenderTarget& viewportRT,
                      uint32_t frameIndex, const glm::mat4& lightSpace);

    VkDescriptorSetLayout GetSceneSetLayout() const;
    VkDescriptorSetLayout GetShadowSetLayout() const;
    VkDescriptorImageInfo GetShadowMapImageInfo() const;

private:
    void CreateSceneDescriptorSetLayout();
    void DestroySceneDescriptorSetLayout();
    void CreateShadowDescriptorSetLayout();
    void DestroyShadowDescriptorSetLayout();
    void CreateShadowResources();

private:
    VulkanContext& m_Context;
    VulkanMeshLibrary& m_MeshLibrary;

    uint32_t m_FramesInFlight = 0;

    std::unique_ptr<VulkanRenderTarget> m_ShadowMapRT;
    VulkanPipeline m_ShadowPipeline;
    VulkanPipeline m_ViewportPipeline;

    VkDescriptorSetLayout m_SceneDescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_ShadowDescriptorSetLayout = VK_NULL_HANDLE;

};
}