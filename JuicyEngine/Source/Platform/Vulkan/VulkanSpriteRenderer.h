#pragma once

#include "Renderer/SpriteRenderer.h"
#include "Platform/Vulkan/VulkanCommandBuffer.h"
#include "Platform/Vulkan/VulkanPipeline.h"
#include "Platform/Vulkan/VulkanTexture2D.h"

#include <glm/glm.hpp>
#include <vulkan/vulkan.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <vector>

namespace JuicyEngine
{
class VulkanContext;
class VulkanUniformBuffer;
class VulkanVertexBuffer;
class VulkanIndexBuffer;

class VulkanSpriteRenderer final : public SpriteRenderer
{
public:
    explicit VulkanSpriteRenderer(VulkanContext& context);
    ~VulkanSpriteRenderer() override;

    VulkanSpriteRenderer(const VulkanSpriteRenderer&) = delete;
    VulkanSpriteRenderer& operator=(const VulkanSpriteRenderer&) = delete;

    void Init(uint32_t framesInFlight);
    void CreatePipeline(VkRenderPass renderPass, uint32_t colorAttachmentCount = 2);
    void DestroyPipeline();
    void Shutdown();

    void UpdateCamera(uint32_t frameIndex, const glm::mat4& view, const glm::mat4& proj);
    void Record(VulkanRenderCommandBuffer& cb, uint32_t frameIndex, const glm::vec3& cameraPosition);

    // SpriteRenderer - BEGIN
    SpriteHandle ImportSprite(const std::filesystem::path& Path) override;
    bool RemoveSprite(SpriteHandle Handle) override;
    void ClearSprites() override;
    bool IsSpriteValid(SpriteHandle Handle) const override;
    std::size_t GetSpriteCount() const override;
    void BeginFrame() override;
    void DrawSprite(SpriteHandle Handle,
                    const glm::mat4& Model,
                    const glm::vec4& Color,
                    bool Billboard,
                    std::uint32_t ObjectID) override;
    void SetDebugSpritesEnabled(bool Enabled) override;
    void DrawDebugSprite(const std::filesystem::path& TexturePath,
                         const glm::mat4& Model,
                         const glm::vec4& Color,
                         bool Billboard = true) override;
    // SpriteRenderer - END

    void RecordDebug(VulkanRenderCommandBuffer& cb,
                     uint32_t frameIndex,
                     const glm::vec3& cameraPosition);

private:
    struct TextureEntry
    {
        std::filesystem::path Path;
        std::unique_ptr<VulkanTexture2D> Texture;
        std::vector<VkDescriptorSet> DescriptorSets; // one per frame in flight
        std::size_t RefCount = 0;
    };

    struct SpriteDraw
    {
        SpriteHandle Handle = InvalidSprite;
        glm::mat4 Model {1.0f};
        glm::vec4 Color {1.0f};
        std::uint32_t ObjectID = 0;
        bool Billboard = false;
    };

    struct DebugEntry
    {
        std::filesystem::path Path;
        std::unique_ptr<VulkanTexture2D> Texture;
        std::vector<VkDescriptorSet> DescriptorSets; // one per frame in flight
    };

    struct DebugSpriteDraw
    {
        DebugEntry* Entry = nullptr;
        glm::mat4 Model {1.0f};
        glm::vec4 Color {1.0f};
        bool Billboard = true;
    };

    void CreateDescriptorResources();
    void CreateQuadBuffers();
    void DestroyQuadBuffers();
    void ReleaseEntry(TextureEntry& entry);
    void CreatePipelineInternal(VulkanPipeline& Pipeline,
                                VkRenderPass renderPass,
                                uint32_t colorAttachmentCount,
                                bool writeObjectID,
                                const char* debugName);
    DebugEntry* EnsureDebugTexture(const std::filesystem::path& Path);
    void DestroyDebugTextures();

private:
    VulkanContext& m_Context;
    bool m_Initialized = false;
    uint32_t m_FramesInFlight = 0;

    VkDescriptorSetLayout m_DescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool m_DescriptorPool = VK_NULL_HANDLE;
    VulkanPipeline m_Pipeline;
    VulkanPipeline m_DebugPipeline;

    std::vector<std::unique_ptr<VulkanUniformBuffer>> m_CameraBuffers; // per frame in flight
    std::unique_ptr<VulkanVertexBuffer> m_QuadVertexBuffer;
    std::unique_ptr<VulkanIndexBuffer> m_QuadIndexBuffer;

    std::vector<std::unique_ptr<TextureEntry>> m_Entries; // slot index == SpriteHandle
    std::unordered_map<std::filesystem::path, SpriteHandle> m_PathToHandle;
    std::size_t m_ActiveTextureCount = 0;

    std::vector<SpriteDraw> m_Draws;
    bool m_DebugEnabled = false;
    std::unordered_map<std::filesystem::path, std::unique_ptr<DebugEntry>> m_DebugTextures;
    std::vector<DebugSpriteDraw> m_DebugDraws;
};

} // namespace JuicyEngine
