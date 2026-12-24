#include "VulkanSpriteRenderer.h"

#include "Core/Assert.h"
#include "Core/Core.h"
#include "Platform/Vulkan/VulkanBuffer.h"
#include "Platform/Vulkan/VulkanContext.h"
#include "Renderer/Pipeline.h"

#include <algorithm>
#include <array>

namespace JuicyEngine
{
namespace
{
struct CameraData
{
    glm::mat4 View;
    glm::mat4 Proj;
};

struct SpritePushConstants
{
    glm::mat4 Model;
    glm::vec4 Color;
    uint32_t Billboard;
    uint32_t ObjectID;
};
static_assert(sizeof(SpritePushConstants) == 88);
static_assert(offsetof(SpritePushConstants, Model) == 0);
static_assert(offsetof(SpritePushConstants, Color) == 64);
static_assert(offsetof(SpritePushConstants, Billboard) == 80);
static_assert(offsetof(SpritePushConstants, ObjectID) == 84);
} // namespace

VulkanSpriteRenderer::VulkanSpriteRenderer(VulkanContext& context)
    : m_Context(context), m_Pipeline(context)
{
}

VulkanSpriteRenderer::~VulkanSpriteRenderer()
{
    Shutdown();
}

void VulkanSpriteRenderer::Init(uint32_t framesInFlight)
{
    JE_CORE_ASSERT(framesInFlight > 0, "Sprite renderer requires at least one frame in flight!");
    if (m_Initialized)
        return;
    m_FramesInFlight = framesInFlight;

    CreateDescriptorResources();
    CreateQuadBuffers();

    m_CameraBuffers.reserve(framesInFlight);
    for (uint32_t frame = 0; frame < framesInFlight; ++frame)
    {
        BufferDesc Desc {};
        Desc.Size = sizeof(CameraData);
        Desc.DebugName = "Sprite.CameraUBO[" + std::to_string(frame) + "]";
        m_CameraBuffers.push_back(std::make_unique<VulkanUniformBuffer>(m_Context, Desc));
    }
    m_Initialized = true;
}

void VulkanSpriteRenderer::CreateDescriptorResources()
{
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();

    VkDescriptorSetLayoutBinding textureBinding {};
    textureBinding.binding = 0;
    textureBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    textureBinding.descriptorCount = 1;
    textureBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutBinding cameraBinding {};
    cameraBinding.binding = 1;
    cameraBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    cameraBinding.descriptorCount = 1;
    cameraBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    std::array<VkDescriptorSetLayoutBinding, 2> Bindings = {textureBinding, cameraBinding};
    VkDescriptorSetLayoutCreateInfo layoutInfo {};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(Bindings.size());
    layoutInfo.pBindings = Bindings.data();

    VkResult result = vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &m_DescriptorSetLayout);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create sprite descriptor set layout!");
    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, m_DescriptorSetLayout, "Sprite.DescriptorSetLayout");

    const uint32_t setCount = static_cast<uint32_t>(MaxSpriteTextures) * m_FramesInFlight;
    VkDescriptorPoolSize poolSizes[] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, setCount},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, setCount},
    };

    VkDescriptorPoolCreateInfo poolInfo {};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    poolInfo.maxSets = setCount;
    poolInfo.poolSizeCount = static_cast<uint32_t>(std::size(poolSizes));
    poolInfo.pPoolSizes = poolSizes;

    result = vkCreateDescriptorPool(device, &poolInfo, nullptr, &m_DescriptorPool);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create sprite descriptor pool!");
    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_POOL, m_DescriptorPool, "Sprite.DescriptorPool");
}

void VulkanSpriteRenderer::CreateQuadBuffers()
{
    // Unit quad centered at the origin, lying in the local XY plane.
    // UV origin is top-left (Vulkan image / glTF convention), world +Y is up on screen.
    const std::vector<Vertex> vertices = {
        {{-0.5f, -0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}},
        {{ 0.5f, -0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}},
        {{ 0.5f,  0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.0f}},
        {{-0.5f,  0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},
    };
    const std::vector<uint32_t> indices = {0, 1, 2, 0, 2, 3};

    BufferDesc vertexDesc {};
    vertexDesc.Size = vertices.size() * sizeof(Vertex);
    vertexDesc.DebugName = "Sprite.QuadVertexBuffer";
    m_QuadVertexBuffer = std::make_unique<VulkanVertexBuffer>(m_Context, vertices, vertexDesc);

    BufferDesc indexDesc {};
    indexDesc.Size = indices.size() * sizeof(uint32_t);
    indexDesc.DebugName = "Sprite.QuadIndexBuffer";
    m_QuadIndexBuffer = std::make_unique<VulkanIndexBuffer>(m_Context, indices, indexDesc);
}

void VulkanSpriteRenderer::DestroyQuadBuffers()
{
    m_QuadVertexBuffer.reset();
    m_QuadIndexBuffer.reset();
}

void VulkanSpriteRenderer::CreatePipeline(VkRenderPass renderPass, uint32_t colorAttachmentCount)
{
    JE_CORE_ASSERT(colorAttachmentCount >= 2, "Sprite pipeline requires the ObjectID color attachment!");

    GraphicsPipelineDesc desc {};
    desc.DebugName = "Sprite.GraphicsPipeline";
    desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/sprite.vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/sprite.frag.spv"},
    };
    desc.ColorAttachmentCount = colorAttachmentCount;
    desc.DepthTest = true;
    desc.DepthWrite = false;
    desc.BlendEnable = true;
    desc.ColorAttachmentBlends.resize(colorAttachmentCount);
    desc.ColorAttachmentBlends[0] = {.BlendEnable = true, .WriteMaskRGBA = true};
    // Attachment 1 is the R32_UINT ObjectID target: blending must stay disabled
    // on an integer format, but writes must remain enabled for picking.
    for (uint32_t i = 1; i < colorAttachmentCount; ++i)
        desc.ColorAttachmentBlends[i] = {.BlendEnable = false, .WriteMaskRGBA = true};
    desc.Cull = CullMode::None;
    desc.PushConstants = {
        {.Offset = 0, .Size = sizeof(SpritePushConstants),
         .StageMask = ShaderStageVertexBit | ShaderStageFragmentBit},
    };
    desc.VertexBindings = {
        {.Binding = 0, .Stride = sizeof(Vertex), .InputRate = VertexInputRate::Vertex},
    };
    desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float2, .Offset = static_cast<uint32_t>(offsetof(Vertex, Position))},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float2, .Offset = static_cast<uint32_t>(offsetof(Vertex, TexCoord))},
    };

    m_Pipeline.Create(desc, renderPass, m_DescriptorSetLayout);
}

void VulkanSpriteRenderer::DestroyPipeline()
{
    m_Pipeline.Shutdown();
}

void VulkanSpriteRenderer::Shutdown()
{
    if (!m_Initialized)
        return;
    const auto* deviceManager = m_Context.GetDevice();
    const VkDevice device = deviceManager ? deviceManager->GetLogicalDevice() : VK_NULL_HANDLE;
    if (device == VK_NULL_HANDLE)
        return;

    m_Initialized = false;
    m_Draws.clear();
    ClearSprites();
    DestroyPipeline();
    DestroyQuadBuffers();
    m_CameraBuffers.clear();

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
    m_FramesInFlight = 0;
}

void VulkanSpriteRenderer::UpdateCamera(uint32_t frameIndex, const glm::mat4& view, const glm::mat4& proj)
{
    if (frameIndex >= m_CameraBuffers.size())
        return;

    CameraData data {view, proj};
    m_CameraBuffers[frameIndex]->UploadData(sizeof(data), &data);
}

SpriteRenderer::SpriteHandle VulkanSpriteRenderer::ImportSprite(const std::filesystem::path& Path)
{
    if (Path.empty())
        return InvalidSprite;

    if (const auto it = m_PathToHandle.find(Path); it != m_PathToHandle.end())
    {
        auto& entry = m_Entries[it->second];
        if (entry)
        {
            ++entry->RefCount;
            return it->second;
        }
        m_PathToHandle.erase(it);
    }

    if (m_ActiveTextureCount >= MaxSpriteTextures)
    {
        JE_CORE_WARN("Cannot load sprite texture '{0}': limit of {1} textures reached",
                     Path.string(), MaxSpriteTextures);
        return InvalidSprite;
    }

    auto texture = VulkanTexture2D::TryLoad(m_Context, Path, "Sprite." + Path.filename().string());
    if (!texture)
    {
        JE_CORE_WARN("SpriteRenderer: failed to load texture '{0}'", Path.string());
        return InvalidSprite;
    }

    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();
    auto entry = std::make_unique<TextureEntry>();
    entry->Path = Path;
    entry->Texture = std::move(texture);
    entry->RefCount = 1;
    entry->DescriptorSets.resize(m_FramesInFlight);

    std::vector<VkDescriptorSetLayout> layouts(m_FramesInFlight, m_DescriptorSetLayout);
    VkDescriptorSetAllocateInfo allocInfo {};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = m_DescriptorPool;
    allocInfo.descriptorSetCount = m_FramesInFlight;
    allocInfo.pSetLayouts = layouts.data();

    const VkResult result =
        vkAllocateDescriptorSets(device, &allocInfo, entry->DescriptorSets.data());
    if (result != VK_SUCCESS)
    {
        JE_CORE_WARN("SpriteRenderer: failed to allocate descriptor sets for '{0}' (code={1})",
                     Path.string(), static_cast<int>(result));
        return InvalidSprite;
    }

    VkDescriptorImageInfo imageInfo {};
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    imageInfo.imageView = entry->Texture->GetImage()->GetImageView();
    imageInfo.sampler = entry->Texture->GetSampler();

    const std::string debugPrefix = "Sprite." + Path.filename().string();
    for (uint32_t frame = 0; frame < m_FramesInFlight; ++frame)
    {
        m_Context.GetDevice()->GetDebug().SetObjectName(
            VK_OBJECT_TYPE_DESCRIPTOR_SET,
            entry->DescriptorSets[frame],
            debugPrefix + ".DescriptorSet[" + std::to_string(frame) + "]");

        VkDescriptorBufferInfo bufferInfo {
            m_CameraBuffers[frame]->GetBuffer(), 0, sizeof(CameraData)};
        VkWriteDescriptorSet writes[2] {};
        writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[0].dstSet = entry->DescriptorSets[frame];
        writes[0].dstBinding = 0;
        writes[0].descriptorCount = 1;
        writes[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[0].pImageInfo = &imageInfo;

        writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[1].dstSet = entry->DescriptorSets[frame];
        writes[1].dstBinding = 1;
        writes[1].descriptorCount = 1;
        writes[1].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[1].pBufferInfo = &bufferInfo;

        vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);
    }

    SpriteHandle slot = m_Entries.size();
    for (std::size_t i = 0; i < m_Entries.size(); ++i)
    {
        if (m_Entries[i] == nullptr)
        {
            slot = i;
            break;
        }
    }
    if (slot == m_Entries.size())
        m_Entries.push_back(std::move(entry));
    else
        m_Entries[slot] = std::move(entry);

    m_PathToHandle[Path] = slot;
    ++m_ActiveTextureCount;
    return slot;
}

bool VulkanSpriteRenderer::RemoveSprite(SpriteHandle Handle)
{
    if (!IsSpriteValid(Handle))
        return false;

    TextureEntry& entry = *m_Entries[Handle];
    if (entry.RefCount > 1)
    {
        --entry.RefCount;
        return true;
    }

    // Copy the path before destroying the entry: entry->Path would be dangling
    // after m_Entries[Handle].reset().
    const std::filesystem::path path = entry.Path;
    ReleaseEntry(entry);
    m_Entries[Handle].reset();
    if (const auto it = m_PathToHandle.find(path);
        it != m_PathToHandle.end() && it->second == Handle)
        m_PathToHandle.erase(it);
    if (m_ActiveTextureCount > 0)
        --m_ActiveTextureCount;
    return true;
}

void VulkanSpriteRenderer::ReleaseEntry(TextureEntry& entry)
{
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();
    if (!entry.DescriptorSets.empty() && m_DescriptorPool != VK_NULL_HANDLE)
    {
        m_Context.WaitIdle();
        vkFreeDescriptorSets(device, m_DescriptorPool,
                             static_cast<uint32_t>(entry.DescriptorSets.size()),
                             entry.DescriptorSets.data());
    }
    entry.DescriptorSets.clear();
    entry.Texture.reset();
}

void VulkanSpriteRenderer::ClearSprites()
{
    for (auto& entry : m_Entries)
    {
        if (entry)
            ReleaseEntry(*entry);
    }
    m_Entries.clear();
    m_PathToHandle.clear();
    m_ActiveTextureCount = 0;
}

bool VulkanSpriteRenderer::IsSpriteValid(SpriteHandle Handle) const
{
    return Handle != InvalidSprite && Handle < m_Entries.size() && m_Entries[Handle] != nullptr;
}

std::size_t VulkanSpriteRenderer::GetSpriteCount() const
{
    return m_ActiveTextureCount;
}

void VulkanSpriteRenderer::BeginFrame()
{
    m_Draws.clear();
}

void VulkanSpriteRenderer::DrawSprite(SpriteHandle Handle,
                                      const glm::mat4& Model,
                                      const glm::vec4& Color,
                                      bool Billboard,
                                      std::uint32_t ObjectID)
{
    if (!IsSpriteValid(Handle) || ObjectID < SpriteObjectIDBase ||
        ObjectID >= SpriteObjectIDBase + static_cast<std::uint32_t>(MaxSpriteTextures))
        return;

    m_Draws.push_back({Handle, Model, Color, ObjectID, Billboard});
}

void VulkanSpriteRenderer::Record(VulkanRenderCommandBuffer& cb,
                                  uint32_t frameIndex,
                                  const glm::vec3& cameraPosition)
{
    if (m_Draws.empty() || frameIndex >= m_FramesInFlight)
        return;

    // Back-to-front ordering for correct alpha blending with depth writes disabled.
    std::stable_sort(m_Draws.begin(), m_Draws.end(),
                     [&](const SpriteDraw& a, const SpriteDraw& b)
                     {
                         const glm::vec3 da = glm::vec3(a.Model[3]) - cameraPosition;
                         const glm::vec3 db = glm::vec3(b.Model[3]) - cameraPosition;
                         return glm::dot(da, da) > glm::dot(db, db);
                     });

    ScopedGpuLabel label(cb, "Viewport.Sprites", DebugColor {0.9f, 0.6f, 0.2f, 1.0f});
    const VkCommandBuffer cmd = cb.GetCommandBuffer();
    const VkPipelineLayout layout = m_Pipeline.GetPipelineLayout();
    m_Pipeline.Bind(cmd);

    const VkDeviceSize offset = 0;
    const VkBuffer vertex = m_QuadVertexBuffer->GetBuffer();
    const VkBuffer index = m_QuadIndexBuffer->GetBuffer();
    vkCmdBindVertexBuffers(cmd, 0, 1, &vertex, &offset);
    vkCmdBindIndexBuffer(cmd, index, 0, VK_INDEX_TYPE_UINT32);

    for (const SpriteDraw& draw : m_Draws)
    {
        if (!IsSpriteValid(draw.Handle))
            continue;

        const VkDescriptorSet set = m_Entries[draw.Handle]->DescriptorSets[frameIndex];
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 0, nullptr);

        const SpritePushConstants Push {
            draw.Model,
            draw.Color,
            draw.Billboard ? 1u : 0u,
            draw.ObjectID,
        };
        vkCmdPushConstants(cmd, layout,
                           VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                           0, sizeof(Push), &Push);
        vkCmdDrawIndexed(cmd, 6, 1, 0, 0, 0);
    }
}

} // namespace JuicyEngine
