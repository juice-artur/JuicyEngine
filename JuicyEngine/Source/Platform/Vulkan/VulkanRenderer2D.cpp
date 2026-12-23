#include "jepch.h"
#include "Platform/Vulkan/VulkanRenderer2D.h"

#include "Core/Assert.h"
#include "Core/Utf8.h"
#include "Platform/Vulkan/VulkanContext.h"
#include "Platform/Vulkan/VulkanUtils.h"
#include "Renderer/Pipeline.h"

#include <cstring>

namespace JuicyEngine
{
namespace
{
constexpr uint32_t kInitialQuadCapacity = 1024;
}

VulkanUiRenderer::VulkanUiRenderer(VulkanContext& context)
    : m_Context(context), m_Pipeline(context)
{
}

VulkanUiRenderer::~VulkanUiRenderer()
{
    Shutdown();
}

void VulkanUiRenderer::Init(uint32_t framesInFlight)
{
    JE_CORE_ASSERT(framesInFlight > 0, "UI renderer requires at least one frame in flight!");
    m_FramesInFlight = framesInFlight;

    m_Vertices.reserve(kInitialQuadCapacity * 4);
    m_Indices.reserve(kInitialQuadCapacity * 6);
    m_DrawRuns.reserve(64);

    CreateDescriptorResources();
    CreateWhiteTexture();
    CreateFrameBuffers(framesInFlight);
}

void VulkanUiRenderer::Shutdown()
{
    const VkDevice device = m_Context.GetDevice() ? m_Context.GetDevice()->GetLogicalDevice() : VK_NULL_HANDLE;
    if (device == VK_NULL_HANDLE)
        return;

    DestroyFrameBuffers();

    m_Pipeline.Shutdown();

    if (m_WhiteSampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(device, m_WhiteSampler, nullptr);
        m_WhiteSampler = VK_NULL_HANDLE;
    }

    m_WhiteTextureImage.reset();
    m_WhiteTexture = VK_NULL_HANDLE;

    if (m_DescriptorPool != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorPool(device, m_DescriptorPool, nullptr);
        m_DescriptorPool = VK_NULL_HANDLE;
    }

    if (m_DescriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(device, m_DescriptorSetLayout, nullptr);
        m_DescriptorSetLayout = VK_NULL_HANDLE;
    }
}

void VulkanUiRenderer::CreateDescriptorResources()
{
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();

    VkDescriptorSetLayoutBinding samplerBinding {};
    samplerBinding.binding = 0;
    samplerBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    samplerBinding.descriptorCount = 1;
    samplerBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutInfo {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;
    layoutInfo.pBindings = &samplerBinding;

    VkResult result = vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &m_DescriptorSetLayout);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create UI descriptor set layout!");
    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, m_DescriptorSetLayout, "UI.DescriptorSetLayout");

    VkDescriptorPoolSize poolSize {};
    poolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    poolSize.descriptorCount = 16;

    VkDescriptorPoolCreateInfo poolInfo {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = 16;
    poolInfo.poolSizeCount = 1;
    poolInfo.pPoolSizes = &poolSize;

    result = vkCreateDescriptorPool(device, &poolInfo, nullptr, &m_DescriptorPool);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create UI descriptor pool!");
    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_POOL, m_DescriptorPool, "UI.DescriptorPool");
}

void VulkanUiRenderer::CreateWhiteTexture()
{
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();
    const uint32_t pixel = 0xFFFFFFFFu; // RGBA white
    m_WhiteTextureImage = std::make_unique<VulkanTexture2D>(m_Context, &pixel, 1, 1, "UI.WhiteTexture");

    VkSamplerCreateInfo samplerInfo {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;

    VkResult result = vkCreateSampler(device, &samplerInfo, nullptr, &m_WhiteSampler);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create UI white sampler!");
    m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SAMPLER, m_WhiteSampler, "UI.WhiteSampler");

    VkDescriptorSetAllocateInfo allocInfo {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = m_DescriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &m_DescriptorSetLayout;

    result = vkAllocateDescriptorSets(device, &allocInfo, &m_WhiteTexture);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to allocate UI white descriptor set!");

    VkDescriptorImageInfo imageInfo {};
    imageInfo.sampler = m_WhiteSampler;
    imageInfo.imageView = m_WhiteTextureImage->GetImage()->GetImageView();
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet write {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = m_WhiteTexture;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imageInfo;
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

    m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_SET, m_WhiteTexture, "UI.WhiteDescriptorSet");
}

void VulkanUiRenderer::CreatePipeline(VkRenderPass renderPass, uint32_t colorAttachmentCount)
{
    GraphicsPipelineDesc desc {};
    desc.DebugName = "UI.GraphicsPipeline";
    desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/ui.vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/ui.frag.spv"},
    };
    desc.ColorAttachmentCount = colorAttachmentCount;
    desc.DepthTest = false;
    desc.DepthWrite = false;
    desc.BlendEnable = true;
    if (colorAttachmentCount > 1)
    {
        desc.ColorAttachmentBlends.resize(colorAttachmentCount);
        desc.ColorAttachmentBlends[0] = {.BlendEnable = true, .WriteMaskRGBA = true};
        for (uint32_t i = 1; i < colorAttachmentCount; ++i)
            desc.ColorAttachmentBlends[i] = {.BlendEnable = false, .WriteMaskRGBA = false};
    }
    desc.Cull = CullMode::None;
    desc.PushConstants = {
        {ShaderStage::Vertex, 0, static_cast<uint32_t>(sizeof(glm::vec2))},
    };
    desc.VertexBindings = {
        {.Binding = 0, .Stride = sizeof(UiVertex), .InputRate = VertexInputRate::Vertex},
    };
    desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float2, .Offset = static_cast<uint32_t>(offsetof(UiVertex, Position))},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float2, .Offset = static_cast<uint32_t>(offsetof(UiVertex, TexCoord))},
        {.Location = 2, .Binding = 0, .Format = VertexFormat::Float4, .Offset = static_cast<uint32_t>(offsetof(UiVertex, Color))},
    };

    m_Pipeline.Create(desc, renderPass, m_DescriptorSetLayout);
}

void VulkanUiRenderer::DestroyPipeline()
{
    m_Pipeline.Shutdown();
}

void VulkanUiRenderer::CreateFrameBuffers(uint32_t framesInFlight)
{
    m_FrameBuffers.resize(framesInFlight);
    const VkDeviceSize initialVertexBytes = static_cast<VkDeviceSize>(kInitialQuadCapacity * 4 * sizeof(UiVertex));
    const VkDeviceSize initialIndexBytes = static_cast<VkDeviceSize>(kInitialQuadCapacity * 6 * sizeof(uint32_t));
    for (uint32_t i = 0; i < framesInFlight; ++i)
        EnsureBufferCapacity(i, initialVertexBytes, initialIndexBytes);
}

void VulkanUiRenderer::DestroyFrameBuffers()
{
    const VkDevice device = m_Context.GetDevice() ? m_Context.GetDevice()->GetLogicalDevice() : VK_NULL_HANDLE;
    if (device == VK_NULL_HANDLE)
    {
        m_FrameBuffers.clear();
        return;
    }

    for (auto& frame : m_FrameBuffers)
    {
        if (frame.VertexMapped && frame.VertexMemory != VK_NULL_HANDLE)
            vkUnmapMemory(device, frame.VertexMemory);
        if (frame.IndexMapped && frame.IndexMemory != VK_NULL_HANDLE)
            vkUnmapMemory(device, frame.IndexMemory);

        if (frame.VertexBuffer != VK_NULL_HANDLE)
            vkDestroyBuffer(device, frame.VertexBuffer, nullptr);
        if (frame.VertexMemory != VK_NULL_HANDLE)
            vkFreeMemory(device, frame.VertexMemory, nullptr);
        if (frame.IndexBuffer != VK_NULL_HANDLE)
            vkDestroyBuffer(device, frame.IndexBuffer, nullptr);
        if (frame.IndexMemory != VK_NULL_HANDLE)
            vkFreeMemory(device, frame.IndexMemory, nullptr);

        frame = {};
    }
    m_FrameBuffers.clear();
}

void VulkanUiRenderer::EnsureBufferCapacity(uint32_t frameIndex, VkDeviceSize vertexBytes, VkDeviceSize indexBytes)
{
    JE_CORE_ASSERT(frameIndex < m_FrameBuffers.size(), "UI frame buffer index out of range!");
    auto& frame = m_FrameBuffers[frameIndex];
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();

    if (vertexBytes > frame.VertexCapacity)
    {
        if (frame.VertexMapped && frame.VertexMemory != VK_NULL_HANDLE)
            vkUnmapMemory(device, frame.VertexMemory);
        if (frame.VertexBuffer != VK_NULL_HANDLE)
            vkDestroyBuffer(device, frame.VertexBuffer, nullptr);
        if (frame.VertexMemory != VK_NULL_HANDLE)
            vkFreeMemory(device, frame.VertexMemory, nullptr);

        frame.VertexCapacity = std::max(vertexBytes, frame.VertexCapacity * 2);
        RHI::Vulkan::VulkanUtils::CreateBuffer(
            m_Context,
            frame.VertexCapacity,
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            frame.VertexBuffer,
            frame.VertexMemory,
            "UI.VertexBuffer[" + std::to_string(frameIndex) + "]");

        vkMapMemory(device, frame.VertexMemory, 0, frame.VertexCapacity, 0, &frame.VertexMapped);
    }

    if (indexBytes > frame.IndexCapacity)
    {
        if (frame.IndexMapped && frame.IndexMemory != VK_NULL_HANDLE)
            vkUnmapMemory(device, frame.IndexMemory);
        if (frame.IndexBuffer != VK_NULL_HANDLE)
            vkDestroyBuffer(device, frame.IndexBuffer, nullptr);
        if (frame.IndexMemory != VK_NULL_HANDLE)
            vkFreeMemory(device, frame.IndexMemory, nullptr);

        frame.IndexCapacity = std::max(indexBytes, frame.IndexCapacity * 2);
        RHI::Vulkan::VulkanUtils::CreateBuffer(
            m_Context,
            frame.IndexCapacity,
            VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            frame.IndexBuffer,
            frame.IndexMemory,
            "UI.IndexBuffer[" + std::to_string(frameIndex) + "]");

        vkMapMemory(device, frame.IndexMemory, 0, frame.IndexCapacity, 0, &frame.IndexMapped);
    }
}

void VulkanUiRenderer::BeginFrame()
{
    m_Vertices.clear();
    m_Indices.clear();
    m_DrawRuns.clear();
}

void VulkanUiRenderer::DrawQuad(const glm::vec4& rect, const glm::vec4& color)
{
    DrawQuad(rect, m_WhiteTexture, {0.0f, 0.0f, 1.0f, 1.0f}, color);
}

void VulkanUiRenderer::DrawQuad(const glm::vec4& rect, VkDescriptorSet texture,
                                const glm::vec4& color)
{
    DrawQuad(rect, texture, {0.0f, 0.0f, 1.0f, 1.0f}, color);
}

void VulkanUiRenderer::DrawQuad(const glm::vec4& rect, VkDescriptorSet texture,
                                const glm::vec4& uvRect, const glm::vec4& color)
{
    if (rect.z <= 0.0f || rect.w <= 0.0f || color.a <= 0.0f)
        return;

    JE_CORE_ASSERT(texture != VK_NULL_HANDLE, "UI quad has no texture descriptor!");

    const uint32_t baseVertex = static_cast<uint32_t>(m_Vertices.size());

    const float x0 = rect.x;
    const float y0 = rect.y;
    const float x1 = rect.x + rect.z;
    const float y1 = rect.y + rect.w;

    const float u0 = uvRect.x;
    const float v0 = uvRect.y;
    const float u1 = uvRect.x + uvRect.z;
    const float v1 = uvRect.y + uvRect.w;

    m_Vertices.push_back({ {x0, y0}, {u0, v0}, color });
    m_Vertices.push_back({ {x1, y0}, {u1, v0}, color });
    m_Vertices.push_back({ {x1, y1}, {u1, v1}, color });
    m_Vertices.push_back({ {x0, y1}, {u0, v1}, color });

    const uint32_t firstIndex = static_cast<uint32_t>(m_Indices.size());
    m_Indices.push_back(baseVertex + 0);
    m_Indices.push_back(baseVertex + 1);
    m_Indices.push_back(baseVertex + 2);
    m_Indices.push_back(baseVertex + 0);
    m_Indices.push_back(baseVertex + 2);
    m_Indices.push_back(baseVertex + 3);

    if (!m_DrawRuns.empty() && m_DrawRuns.back().Texture == texture)
    {
        m_DrawRuns.back().IndexCount += 6;
    }
    else
    {
        m_DrawRuns.push_back({ firstIndex, 6, texture });
    }
}

void VulkanUiRenderer::DrawText(const BmFont& font,
                                VkDescriptorSet atlasDescriptor,
                                std::string_view text,
                                glm::vec2 topLeft,
                                float lineHeightPx,
                                const glm::vec4& color)
{
    const float scale = lineHeightPx / font.GetLineHeight();
    float cursorX = topLeft.x;
    float cursorY = topLeft.y;
    char32_t prev = 0;

    for (char32_t cp : Utf8::View(text))
    {
        if (cp == U'\r')
            continue;
        if (cp == U'\n')
        {
            cursorX = topLeft.x;
            cursorY += lineHeightPx;
            prev = 0;
            continue;
        }

        const BmGlyph* glyph = font.FindGlyph(cp);
        if (!glyph)
            glyph = font.FindGlyph(U'?');
        if (!glyph)
        {
            prev = 0;
            continue;
        }

        if (prev != 0)
            cursorX += font.GetKerning(prev, cp) * scale;

        DrawQuad(
            { cursorX + glyph->XOffset * scale,
              cursorY + glyph->YOffset * scale,
              glyph->Width  * scale,
              glyph->Height * scale },
            atlasDescriptor,
            { glyph->X / font.GetScaleW(),
              glyph->Y / font.GetScaleH(),
              glyph->Width / font.GetScaleW(),
              glyph->Height / font.GetScaleH() },
            color);

        cursorX += glyph->XAdvance * scale;
        prev = cp;
    }
}

void VulkanUiRenderer::Upload(uint32_t frameIndex)
{
    if (m_DrawRuns.empty() || m_Vertices.empty() || m_Indices.empty())
        return;

    JE_CORE_ASSERT(frameIndex < m_FrameBuffers.size(), "UI upload frame index out of range!");
    const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(m_Vertices.size() * sizeof(UiVertex));
    const VkDeviceSize indexBytes = static_cast<VkDeviceSize>(m_Indices.size() * sizeof(uint32_t));
    EnsureBufferCapacity(frameIndex, vertexBytes, indexBytes);

    auto& frame = m_FrameBuffers[frameIndex];
    std::memcpy(frame.VertexMapped, m_Vertices.data(), static_cast<size_t>(vertexBytes));
    std::memcpy(frame.IndexMapped, m_Indices.data(), static_cast<size_t>(indexBytes));
}

void VulkanUiRenderer::Record(VulkanRenderCommandBuffer& cb, uint32_t frameIndex, VkExtent2D viewport)
{
    if (m_DrawRuns.empty() || m_Vertices.empty() || m_Indices.empty())
        return;
    
    ScopedGpuLabel UiLabel(cb, "Viewport.UI", DebugColor {0.2f, 0.7f, 0.9f, 1.0f});
    JE_CORE_ASSERT(frameIndex < m_FrameBuffers.size(), "UI record frame index out of range!");
    auto& frame = m_FrameBuffers[frameIndex];
    const VkCommandBuffer cmd = cb.GetCommandBuffer();

    m_Pipeline.Bind(cmd);

    VkViewport vp {};
    vp.x = 0.0f;
    vp.y = 0.0f;
    vp.width = static_cast<float>(viewport.width);
    vp.height = static_cast<float>(viewport.height);
    vp.minDepth = 0.0f;
    vp.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &vp);

    VkRect2D scissor {};
    scissor.offset = {0, 0};
    scissor.extent = viewport;
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    const glm::vec2 viewportSize {static_cast<float>(viewport.width), static_cast<float>(viewport.height)};
    vkCmdPushConstants(cmd,
                       m_Pipeline.GetPipelineLayout(),
                       VK_SHADER_STAGE_VERTEX_BIT,
                       0,
                       static_cast<uint32_t>(sizeof(glm::vec2)),
                       &viewportSize);

    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &frame.VertexBuffer, &offset);
    vkCmdBindIndexBuffer(cmd, frame.IndexBuffer, 0, VK_INDEX_TYPE_UINT32);

    for (const UiDrawRun& run : m_DrawRuns)
    {
        vkCmdBindDescriptorSets(cmd,
                                VK_PIPELINE_BIND_POINT_GRAPHICS,
                                m_Pipeline.GetPipelineLayout(),
                                0,
                                1,
                                &run.Texture,
                                0,
                                nullptr);
        vkCmdDrawIndexed(cmd, run.IndexCount, 1, run.FirstIndex, 0, 0);
    }
}
} // namespace JuicyEngine
