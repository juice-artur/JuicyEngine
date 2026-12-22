#include "VulkanRenderer.h"

#include "VulkanContext.h"
#include "VulkanMeshLibrary.h"
#include "VulkanCommandBuffer.h"
#include "VulkanRenderTarget.h"
#include "VulkanUtils.h"
#include "Core/Assert.h"
#include "Core/Core.h"
#include "Renderer/Mesh.h"
#include "Renderer/Pipeline.h"

#include <array>


namespace JuicyEngine
{
namespace
{
constexpr uint32_t ViewportLightSpaceOffset = 16;
}


VulkanRenderer::VulkanRenderer(VulkanContext& context, VulkanMeshLibrary& meshLibrary)
    : m_Context(context), m_MeshLibrary(meshLibrary), m_ShadowPipeline(context), m_ViewportPipeline(context)
{
}

VulkanRenderer::~VulkanRenderer() = default;

void VulkanRenderer::Init(uint32_t framesInFlight)
{
    m_FramesInFlight = framesInFlight;
    CreateSceneDescriptorSetLayout();
    CreateShadowDescriptorSetLayout();
    CreateShadowResources();
}

void VulkanRenderer::Shutdown()
{
    m_ViewportPipeline.Shutdown();
    m_ShadowPipeline.Shutdown();
    m_ShadowMapRT.reset();
    DestroyShadowDescriptorSetLayout();
    DestroySceneDescriptorSetLayout();
}

void VulkanRenderer::CreateSceneDescriptorSetLayout()
{
    VkDescriptorSetLayoutBinding UboLayoutBinding {};
    UboLayoutBinding.binding = 0;
    UboLayoutBinding.descriptorCount = 1;
    UboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    UboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutBinding SamplerLayoutBinding {};
    SamplerLayoutBinding.binding = 1;
    SamplerLayoutBinding.descriptorCount = 1;
    SamplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    SamplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding ShadowMapBinding {};
    ShadowMapBinding.binding = 2;
    ShadowMapBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    ShadowMapBinding.descriptorCount = 1;
    ShadowMapBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    std::array<VkDescriptorSetLayoutBinding, 3> Bindings = {UboLayoutBinding, SamplerLayoutBinding, ShadowMapBinding};

    VkDescriptorSetLayoutCreateInfo LayoutInfo {};
    LayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    LayoutInfo.bindingCount = static_cast<uint32_t>(Bindings.size());
    LayoutInfo.pBindings = Bindings.data();

    auto Result =
        vkCreateDescriptorSetLayout(m_Context.GetDevice()->GetLogicalDevice(), &LayoutInfo, nullptr, &m_SceneDescriptorSetLayout);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create scene descriptor set layout!")
    
    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, m_SceneDescriptorSetLayout, "Scene.DescriptorSetLayout");
}

void VulkanRenderer::DestroySceneDescriptorSetLayout()
{
    if (m_SceneDescriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(m_Context.GetDevice()->GetLogicalDevice(), m_SceneDescriptorSetLayout, nullptr);
        m_SceneDescriptorSetLayout = VK_NULL_HANDLE;
    }
}

void VulkanRenderer::CreateShadowDescriptorSetLayout()
{
    VkDescriptorSetLayoutBinding uboBinding {};
    uboBinding.binding = 0;
    uboBinding.descriptorCount = 1;
    uboBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutCreateInfo info {};
    info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    info.bindingCount = 1;
    info.pBindings = &uboBinding;

    JE_CORE_ASSERT(vkCreateDescriptorSetLayout(
                       m_Context.GetDevice()->GetLogicalDevice(), &info, nullptr, &m_ShadowDescriptorSetLayout) == VK_SUCCESS,
                   "Failed to create shadow descriptor set layout!");

    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, m_ShadowDescriptorSetLayout, "Shadow.DescriptorSetLayout");
}

void VulkanRenderer::DestroyShadowDescriptorSetLayout()
{
    if (m_ShadowDescriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(m_Context.GetDevice()->GetLogicalDevice(), m_ShadowDescriptorSetLayout, nullptr);
        m_ShadowDescriptorSetLayout = VK_NULL_HANDLE;
    }
}

void VulkanRenderer::CreateShadowResources()
{
    VulkanRenderTarget::CreateInfo shadowInfo {};
    shadowInfo.Width = 2048;
    shadowInfo.Height = 2048;
    shadowInfo.ColorFormat = VK_FORMAT_UNDEFINED;
    shadowInfo.DepthFormat = VK_FORMAT_D32_SFLOAT;
    shadowInfo.ExtraDepthUsage = VK_IMAGE_USAGE_SAMPLED_BIT;
    shadowInfo.ShadowSampler = true;
    shadowInfo.DepthFinalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    shadowInfo.CreateImGuiDescriptor = false;
    shadowInfo.ImGuiLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    shadowInfo.DebugName = "ShadowMap";

    m_ShadowMapRT = std::make_unique<VulkanRenderTarget>(m_Context, shadowInfo);

    GraphicsPipelineDesc desc {};
    desc.DebugName = "ShadowMap.GraphicsPipeline";
    desc.ColorAttachmentCount = 0;
    desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/simpleDepthShader.vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/simpleDepthShader.frag.spv"},
    };
    desc.VertexBindings = {{.Binding = 0, .Stride = sizeof(Vertex), .InputRate = VertexInputRate::Vertex}};
    desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Position)},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Color)},
        {.Location = 2, .Binding = 0, .Format = VertexFormat::Float2, .Offset = offsetof(Vertex, TexCoord)},
    };
    desc.Constant = 1.25f;
    desc.Slope = 1.75f;
    desc.Clamp = 0.0f;
    desc.DepthBiasEnable = true;

    m_ShadowPipeline.Create(desc, m_ShadowMapRT->GetRenderPass(), m_ShadowDescriptorSetLayout);
}

void VulkanRenderer::CreateViewportPipeline(VulkanRenderTarget& viewportRT)
{
    m_ViewportPipeline.Shutdown();

    GraphicsPipelineDesc desc {};
    desc.DebugName = "Viewport.GraphicsPipeline";
    desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/frag_viewport.spv"},
    };
    desc.ColorAttachmentCount = 2;
    desc.PushConstants = {
        {ShaderStage::Fragment, 0, static_cast<uint32_t>(sizeof(uint32_t))},
        {ShaderStage::Vertex, ViewportLightSpaceOffset, static_cast<uint32_t>(sizeof(glm::mat4))},
    };
    desc.VertexBindings = {{.Binding = 0, .Stride = sizeof(Vertex), .InputRate = VertexInputRate::Vertex}};
    desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Position)},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Color)},
        {.Location = 2, .Binding = 0, .Format = VertexFormat::Float2, .Offset = offsetof(Vertex, TexCoord)},
    };

    m_ViewportPipeline.Create(desc, viewportRT.GetRenderPass(), m_SceneDescriptorSetLayout);
}

void VulkanRenderer::DestroyViewportPipeline()
{
    m_ViewportPipeline.Shutdown();
}

VkDescriptorImageInfo VulkanRenderer::GetShadowMapImageInfo() const
{
    JE_CORE_ASSERT(m_ShadowMapRT, "Shadow map is not initialized");
    VkDescriptorImageInfo info {};
    info.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    info.imageView = m_ShadowMapRT->GetDepthImageView();
    info.sampler = m_ShadowMapRT->GetSampler();
    return info;
}

void VulkanRenderer::UpdateUniforms(uint32_t frameIndex,
                                      const glm::mat4& view,
                                      const glm::mat4& projection,
                                      const glm::mat4& lightSpace)
{
    for (std::size_t i = 0; i < m_MeshLibrary.SlotCount(); ++i)
    {
        auto* mesh = m_MeshLibrary.TryGetRenderMesh(static_cast<MeshLibrary::MeshHandle>(i));
        if (!mesh)
            continue;

        mesh->UpdateUniforms(frameIndex, view, projection);
        mesh->UpdateShadowUniforms(frameIndex, lightSpace);
    }
}

void VulkanRenderer::RecordShadowPass(VulkanRenderCommandBuffer& commandBuffer, uint32_t frameIndex)
{
    if (!m_ShadowMapRT)
        return;

    ScopedGpuLabel label(commandBuffer, "Shadow.Pass");

    VkRenderPassBeginInfo beginInfo {};
    beginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    beginInfo.renderPass = m_ShadowMapRT->GetRenderPass();
    beginInfo.framebuffer = m_ShadowMapRT->GetFramebuffer();
    beginInfo.renderArea.offset = {0, 0};
    beginInfo.renderArea.extent = m_ShadowMapRT->GetExtent();

    std::array<VkClearValue, 1> clearValues {};
    clearValues[0].depthStencil = {1.0f, 0};
    beginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    beginInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(commandBuffer.GetCommandBuffer(), &beginInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport {};
    viewport.width = static_cast<float>(m_ShadowMapRT->GetExtent().width);
    viewport.height = static_cast<float>(m_ShadowMapRT->GetExtent().height);
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer.GetCommandBuffer(), 0, 1, &viewport);

    VkRect2D scissor {.offset = {0, 0}, .extent = m_ShadowMapRT->GetExtent()};
    vkCmdSetScissor(commandBuffer.GetCommandBuffer(), 0, 1, &scissor);

    const VkCommandBuffer cmd = commandBuffer.GetCommandBuffer();
    const VkPipelineLayout layout = m_ShadowPipeline.GetPipelineLayout();
    m_ShadowPipeline.Bind(cmd);

    for (std::size_t i = 0; i < m_MeshLibrary.SlotCount(); ++i)
    {
        auto* mesh = m_MeshLibrary.TryGetRenderMesh(static_cast<MeshLibrary::MeshHandle>(i));
        if (!mesh)
            continue;

        const VkDeviceSize offset = 0;
        VkBuffer vertex = mesh->GetVertexBuffer();
        VkBuffer index = mesh->GetIndexBuffer();
        vkCmdBindVertexBuffers(cmd, 0, 1, &vertex, &offset);
        vkCmdBindIndexBuffer(cmd, index, 0, mesh->GetIndexType());
        VkDescriptorSet set = mesh->GetShadowDescriptorSet(frameIndex);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, nullptr);
        vkCmdDrawIndexed(cmd, mesh->GetIndexCount(), 1, 0, 0, 0);
    }

    vkCmdEndRenderPass(commandBuffer.GetCommandBuffer());
}

void VulkanRenderer::RecordMeshes(VulkanRenderCommandBuffer& commandBuffer,
                                    VulkanRenderTarget& viewportRT,
                                    uint32_t frameIndex,
                                    const glm::mat4& lightSpace)
{
    (void)viewportRT; 

    ScopedGpuLabel label(commandBuffer, "Viewport.Meshes");

    const VkCommandBuffer cmd = commandBuffer.GetCommandBuffer();
    const VkPipelineLayout layout = m_ViewportPipeline.GetPipelineLayout();
    m_ViewportPipeline.Bind(cmd);

    for (std::size_t i = 0; i < m_MeshLibrary.SlotCount(); ++i)
    {
        auto* mesh = m_MeshLibrary.TryGetRenderMesh(static_cast<MeshLibrary::MeshHandle>(i));
        if (!mesh)
            continue;

        const VkDeviceSize offset = 0;
        VkBuffer vertex = mesh->GetVertexBuffer();
        VkBuffer index = mesh->GetIndexBuffer();
        const uint32_t objectID = static_cast<uint32_t>(i + 1);

        vkCmdBindVertexBuffers(cmd, 0, 1, &vertex, &offset);
        vkCmdBindIndexBuffer(cmd, index, 0, mesh->GetIndexType());
        VkDescriptorSet set = mesh->GetDescriptorSet(frameIndex);
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, nullptr);
        vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(uint32_t), &objectID);
        vkCmdPushConstants(cmd,
                           layout,
                           VK_SHADER_STAGE_VERTEX_BIT,
                           ViewportLightSpaceOffset,
                           static_cast<uint32_t>(sizeof(glm::mat4)),
                           &lightSpace);
        vkCmdDrawIndexed(cmd, mesh->GetIndexCount(), 1, 0, 0, 0);
    }
}

VkDescriptorSetLayout VulkanRenderer::GetSceneSetLayout() const
{
    return m_SceneDescriptorSetLayout;
}

VkDescriptorSetLayout VulkanRenderer::GetShadowSetLayout() const
{
    return m_ShadowDescriptorSetLayout;
}
}