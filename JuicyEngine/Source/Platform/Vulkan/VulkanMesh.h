#pragma once

#include "Renderer/Mesh.h"
#include "Platform/Vulkan/VulkanBuffer.h"
#include "Platform/Vulkan/VulkanTexture2D.h"
#include "vulkan/vulkan.h"
#include <string>

namespace JuicyEngine
{
class VulkanContext;

class VulkanMesh
{
public:
    VulkanMesh(VulkanContext& Context,
               const Mesh& Data,
               VkDescriptorPool Pool,
               VkDescriptorSetLayout Layout,
               VkDescriptorSetLayout ShadowLayout,
               uint32_t FrameCount);
               
    VulkanMesh(const VulkanMesh& Source,
               VkDescriptorPool Pool,
               VkDescriptorSetLayout Layout,
               VkDescriptorSetLayout ShadowLayout,
               uint32_t FrameCount);
    ~VulkanMesh();

    VkBuffer GetVertexBuffer() const
    {
        return m_VertexBuffer->GetBuffer();
    }
    VkBuffer GetIndexBuffer() const
    {
        return m_IndexBuffer->GetBuffer();
    }
    VkIndexType GetIndexType() const
    {
        return VK_INDEX_TYPE_UINT32;
    }
    uint32_t GetIndexCount() const
    {
        return m_IndexCount;
    }
    const std::string& GetName() const
    {
        return m_Name;
    }
    bool IsValid() const
    {
        return !m_DescriptorSets.empty();
    }
    VkDescriptorSet GetDescriptorSet(uint32_t FrameIndex) const
    {
        return m_DescriptorSets[FrameIndex];
    }
    void UpdateUniforms(uint32_t FrameIndex, const glm::mat4& View, const glm::mat4& Proj);
    void UpdateShadowUniforms(uint32_t FrameIndex, const glm::mat4& LightSpace);
    VkDescriptorSet GetShadowDescriptorSet(uint32_t FrameIndex) const
    {
        return ShadowDescriptorSets[FrameIndex];
    }

    const glm::mat4& GetTransform() const
    {
        return m_Model;
    }
    void SetTransform(const glm::mat4& Transform)
    {
        m_Model = Transform;
    }

    VulkanMesh(const VulkanMesh&) = delete;
    VulkanMesh& operator=(const VulkanMesh&) = delete;

private:
    void CreateInstanceResources(VkDescriptorSetLayout Layout, VkDescriptorSetLayout ShadowLayout, uint32_t FrameCount);

private:
    VulkanContext& m_Context;
    std::shared_ptr<VulkanVertexBuffer> m_VertexBuffer;
    std::shared_ptr<VulkanIndexBuffer> m_IndexBuffer;
    std::shared_ptr<VulkanTexture2D> m_Texture;
    std::vector<std::unique_ptr<VulkanUniformBuffer>> m_UniformBuffers;
    std::vector<VkDescriptorSet> m_DescriptorSets;

    std::vector<std::unique_ptr<VulkanUniformBuffer>> ShadowUniformBuffers;
    std::vector<VkDescriptorSet> ShadowDescriptorSets;

    VkDescriptorPool m_Pool = VK_NULL_HANDLE;
    uint32_t m_IndexCount = 0;
    glm::mat4 m_Model;
    std::string m_Name;
};
} // namespace JuicyEngine
