#include "VulkanMesh.h"

#include "Platform/Vulkan/VulkanContext.h"
#include "Core/Assert.h"
#include "Core/Core.h"

#include <string>

namespace JuicyEngine
{
VulkanMesh::VulkanMesh(VulkanContext& Context,
                       const Mesh& Data,
                       VkDescriptorPool Pool,
                       VkDescriptorSetLayout Layout,
                       VkDescriptorSetLayout ShadowLayout,
                       uint32_t FrameCount)
    : m_Context(Context), m_Pool(Pool), m_IndexCount(static_cast<uint32_t>(Data.Indices.size())),
      m_Model(Data.Transform), m_Name(Data.Name)
{
    JE_CORE_ASSERT(!Data.Vertices.empty() && !Data.Indices.empty(), "Cannot create GPU mesh from empty data")

    const std::string NamePrefix = m_Name.empty() ? "Mesh" : "Mesh." + m_Name;

    BufferDesc VertexDesc {};
    VertexDesc.Size = Data.Vertices.size() * sizeof(Vertex);
    VertexDesc.DebugName = NamePrefix + ".VertexBuffer";
    m_VertexBuffer = std::make_shared<VulkanVertexBuffer>(m_Context, Data.Vertices, VertexDesc);

    BufferDesc IndexDesc {};
    IndexDesc.Size = Data.Indices.size() * sizeof(uint32_t);
    IndexDesc.DebugName = NamePrefix + ".IndexBuffer";
    m_IndexBuffer = std::make_shared<VulkanIndexBuffer>(m_Context, Data.Indices, IndexDesc);

    if (Data.BaseColorTexture.Valid())
    {
        TextureDesc TexDesc {};
        TexDesc.Width = static_cast<uint32_t>(Data.BaseColorTexture.Width);
        TexDesc.Height = static_cast<uint32_t>(Data.BaseColorTexture.Height);
        TexDesc.DebugName = NamePrefix + ".BaseColor";
        m_Texture = std::make_shared<VulkanTexture2D>(m_Context, TexDesc, Data.BaseColorTexture.Pixels.data());
    }
    else
    {
        // fallback: 1x1 white texture
        constexpr uint8_t WhitePixel[4] = {255, 255, 255, 255};
        TextureDesc TexDesc {};
        TexDesc.Width = 1;
        TexDesc.Height = 1;
        TexDesc.DebugName = NamePrefix + ".FallbackWhite";
        m_Texture = std::make_shared<VulkanTexture2D>(m_Context, TexDesc, WhitePixel);
    }

    CreateInstanceResources(Layout, ShadowLayout, FrameCount);
}

VulkanMesh::VulkanMesh(const VulkanMesh& Source,
                       VkDescriptorPool Pool,
                       VkDescriptorSetLayout Layout,
                       VkDescriptorSetLayout ShadowLayout,
                       uint32_t FrameCount)
    : m_Context(Source.m_Context), m_VertexBuffer(Source.m_VertexBuffer), m_IndexBuffer(Source.m_IndexBuffer),
      m_Texture(Source.m_Texture), m_Pool(Pool), m_IndexCount(Source.m_IndexCount), m_Model(Source.m_Model),
      m_Name(Source.m_Name)
{
    CreateInstanceResources(Layout, ShadowLayout, FrameCount);
}

void VulkanMesh::CreateInstanceResources(VkDescriptorSetLayout Layout,
                                         VkDescriptorSetLayout ShadowLayout,
                                         uint32_t FrameCount)
{
    const VkDevice Device = m_Context.GetDevice()->GetLogicalDevice();

    m_UniformBuffers.reserve(FrameCount);
    const std::string NamePrefix = m_Name.empty() ? "Mesh" : "Mesh." + m_Name;
    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
    {
        BufferDesc UboDesc {};
        UboDesc.Size = sizeof(UniformBufferObject);
        UboDesc.DebugName = NamePrefix + ".UBO[" + std::to_string(Frame) + "]";
        m_UniformBuffers.push_back(std::make_unique<VulkanUniformBuffer>(m_Context, UboDesc));
    }

    ShadowUniformBuffers.reserve(FrameCount);
    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
    {
        BufferDesc UboDesc {};
        UboDesc.Size = sizeof(ShadowUniformBufferObject);
        UboDesc.DebugName = NamePrefix + ".ShadowUBO[" + std::to_string(Frame) + "]";
        ShadowUniformBuffers.push_back(std::make_unique<VulkanUniformBuffer>(m_Context, UboDesc));
    }

    ShadowDescriptorSets.resize(FrameCount);
    const std::vector<VkDescriptorSetLayout> ShadowLayouts(FrameCount, ShadowLayout);
    VkDescriptorSetAllocateInfo ShadowAlloc {};
    ShadowAlloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ShadowAlloc.descriptorPool = m_Pool;
    ShadowAlloc.descriptorSetCount = FrameCount;
    ShadowAlloc.pSetLayouts = ShadowLayouts.data();
    JE_CORE_ASSERT(vkAllocateDescriptorSets(Device, &ShadowAlloc, ShadowDescriptorSets.data()) == VK_SUCCESS,
                   "Failed to allocate shadow descriptor sets!");

    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
    {
        VkDescriptorBufferInfo BufferInfo {
            ShadowUniformBuffers[Frame]->GetBuffer(), 0, sizeof(ShadowUniformBufferObject)};
        VkWriteDescriptorSet Write {};
        Write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Write.dstSet = ShadowDescriptorSets[Frame];
        Write.dstBinding = 0;
        Write.descriptorCount = 1;
        Write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        Write.pBufferInfo = &BufferInfo;
        vkUpdateDescriptorSets(Device, 1, &Write, 0, nullptr);
    }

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
    const VkDescriptorImageInfo ShadowMapInfo = m_Context.GetShadowMapImageInfo();

    for (uint32_t Frame = 0; Frame < FrameCount; ++Frame)
    {
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET,
                                                        m_DescriptorSets[Frame],
                                                        NamePrefixForSets + ".DescriptorSet[" + std::to_string(Frame) +
                                                            "]");
        VkDescriptorBufferInfo BufferInfo {m_UniformBuffers[Frame]->GetBuffer(), 0, sizeof(UniformBufferObject)};
        VkWriteDescriptorSet Writes[3] {};
        Writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Writes[0].dstSet = m_DescriptorSets[Frame];
        Writes[0].dstBinding = 0;
        Writes[0].descriptorCount = 1;
        Writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        Writes[0].pBufferInfo = &BufferInfo;

        Writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Writes[2].dstSet = m_DescriptorSets[Frame];
        Writes[2].dstBinding = 2;
        Writes[2].descriptorCount = 1;
        Writes[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        Writes[2].pImageInfo = &ShadowMapInfo;

        Writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Writes[1].dstSet = m_DescriptorSets[Frame];
        Writes[1].dstBinding = 1;
        Writes[1].descriptorCount = 1;
        Writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        Writes[1].pImageInfo = &ImageInfo;

        vkUpdateDescriptorSets(Device, 3, Writes, 0, nullptr);
    }
}

void VulkanMesh::UpdateUniforms(uint32_t FrameIndex, const glm::mat4& View, const glm::mat4& Proj)
{
    UniformBufferObject Ubo {m_Model, View, Proj};
    m_UniformBuffers[FrameIndex]->UploadData(sizeof(Ubo), &Ubo);
}

void VulkanMesh::UpdateShadowUniforms(uint32_t FrameIndex, const glm::mat4& LightSpace)
{
    UNUSED(FrameIndex);
    ShadowUniformBufferObject Ubo {m_Model, LightSpace};
    ShadowUniformBuffers[FrameIndex]->UploadData(sizeof(Ubo), &Ubo);
}

VulkanMesh::~VulkanMesh()
{
    if (!m_DescriptorSets.empty())
        vkFreeDescriptorSets(m_Context.GetDevice()->GetLogicalDevice(),
                             m_Pool,
                             static_cast<uint32_t>(m_DescriptorSets.size()),
                             m_DescriptorSets.data());

    if (!ShadowDescriptorSets.empty())
    {
        vkFreeDescriptorSets(m_Context.GetDevice()->GetLogicalDevice(),
                             m_Pool,
                             static_cast<uint32_t>(ShadowDescriptorSets.size()),
                             ShadowDescriptorSets.data());
    }
}
} // namespace JuicyEngine
