#include "VulkanMesh.h"

#include "Platform/Vulkan/VulkanContext.h"
#include "Core/Assert.h"
#include <string>

namespace JuicyEngine
{
VulkanMesh::VulkanMesh(VulkanContext& Context,
                       const Mesh& Data,
                       VkDescriptorPool Pool,
                       VkDescriptorSetLayout Layout,
                       uint32_t FrameCount)
    : m_Context(Context), m_Pool(Pool), m_IndexCount(static_cast<uint32_t>(Data.Indices.size())),
      m_Model(Data.Transform),
      m_Name(Data.Name)
{
    JE_CORE_ASSERT(!Data.Vertices.empty() && !Data.Indices.empty(), "Cannot create GPU mesh from empty data")

    const std::string NamePrefix = m_Name.empty() ? "Mesh" : "Mesh." + m_Name;

    m_VertexBuffer = std::make_shared<VulkanVertexBuffer>(m_Context, Data.Vertices, NamePrefix + ".VertexBuffer");
    m_IndexBuffer = std::make_shared<VulkanIndexBuffer>(m_Context, Data.Indices, NamePrefix + ".IndexBuffer");

    if (Data.BaseColorTexture.Valid())
    {
        m_Texture = std::make_shared<VulkanTexture2D>(m_Context,
                                                       Data.BaseColorTexture.Pixels.data(),
                                                      Data.BaseColorTexture.Width,
                                                      Data.BaseColorTexture.Height,
                                                      NamePrefix + ".BaseColor");
    }
    else
    {
        // fallback: 1x1 white texture
        constexpr uint8_t WhitePixel[4] = {255, 255, 255, 255};
        m_Texture = std::make_shared<VulkanTexture2D>(m_Context, WhitePixel, 1, 1, NamePrefix + ".FallbackWhite");
    }

    CreateInstanceResources(Layout, FrameCount);
}

VulkanMesh::VulkanMesh(const VulkanMesh& Source,
                       VkDescriptorPool Pool,
                       VkDescriptorSetLayout Layout,
                       uint32_t FrameCount)
    : m_Context(Source.m_Context),
      m_VertexBuffer(Source.m_VertexBuffer),
      m_IndexBuffer(Source.m_IndexBuffer),
      m_Texture(Source.m_Texture),
      m_Pool(Pool),
      m_IndexCount(Source.m_IndexCount),
      m_Model(Source.m_Model),
      m_Name(Source.m_Name)
{
    CreateInstanceResources(Layout, FrameCount);
}

void VulkanMesh::CreateInstanceResources(VkDescriptorSetLayout Layout, uint32_t FrameCount)
{
    const VkDevice Device = m_Context.GetDevice()->GetLogicalDevice();

    m_UniformBuffers.reserve(FrameCount);
    const std::string NamePrefix = m_Name.empty() ? "Mesh" : "Mesh." + m_Name;
    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
        m_UniformBuffers.push_back(std::make_unique<VulkanUniformBuffer>(m_Context, static_cast<int>(sizeof(UniformBufferObject)),
                                                                         NamePrefix + ".UBO[" + std::to_string(Frame) + "]"));

    const std::vector<VkDescriptorSetLayout> Layouts(FrameCount, Layout);
    m_DescriptorSets.resize(FrameCount);
    VkDescriptorSetAllocateInfo AllocateInfo {};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    AllocateInfo.descriptorPool = m_Pool;
    AllocateInfo.descriptorSetCount = FrameCount;
    AllocateInfo.pSetLayouts = Layouts.data();

    const VkResult Result = vkAllocateDescriptorSets(Device, &AllocateInfo, m_DescriptorSets.data());
    if (Result != VK_SUCCESS)
    {
        JE_CORE_ERROR("Failed to allocate descriptor sets for mesh '{0}' (code={1})", m_Name, static_cast<int>(Result));
        m_DescriptorSets.clear();
        return;
    }

    VkDescriptorImageInfo ImageInfo {};
    ImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    ImageInfo.imageView = m_Texture->GetImage()->GetImageView();
    ImageInfo.sampler = m_Texture->GetSampler();

    const std::string NamePrefixForSets = m_Name.empty() ? "Mesh" : "Mesh." + m_Name;
    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
    {
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, m_DescriptorSets[Frame],
                                                        NamePrefixForSets + ".DescriptorSet[" + std::to_string(Frame) + "]");
        VkDescriptorBufferInfo BufferInfo {m_UniformBuffers[Frame]->GetBuffer(), 0, sizeof(UniformBufferObject)};
        VkWriteDescriptorSet Writes[2] {};
        Writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Writes[0].dstSet = m_DescriptorSets[Frame];
        Writes[0].dstBinding = 0;
        Writes[0].descriptorCount = 1;
        Writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        Writes[0].pBufferInfo = &BufferInfo;

        Writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Writes[1].dstSet = m_DescriptorSets[Frame];
        Writes[1].dstBinding = 1;
        Writes[1].descriptorCount = 1;
        Writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        Writes[1].pImageInfo = &ImageInfo;

        vkUpdateDescriptorSets(Device, 2, Writes, 0, nullptr);
    }
}

void VulkanMesh::UpdateUniforms(uint32_t FrameIndex, const glm::mat4& View, const glm::mat4& Proj)
{
    UniformBufferObject Ubo {m_Model, View, Proj};
    m_UniformBuffers[FrameIndex]->UploadData(sizeof(Ubo), &Ubo);
}

VulkanMesh::~VulkanMesh()
{
    if (!m_DescriptorSets.empty())
        vkFreeDescriptorSets(m_Context.GetDevice()->GetLogicalDevice(), m_Pool,
                             static_cast<uint32_t>(m_DescriptorSets.size()), m_DescriptorSets.data());
}
} // namespace JuicyEngine
