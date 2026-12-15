#pragma once

#include <array>
#include <memory>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#include "VulkanCommandBuffer.h"
#include "VulkanDeviceManager.h"
#include "VulkanPipeline.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderTarget.h"
#include "VulkanSwapChain.h"
#include "VulkanTexture2D.h"
#include "Renderer/GraphicsContext.h"
#include "Renderer/Mesh.h"
#include "Renderer/MeshLibrary.h"
#include "Renderer/Viewport.h"
#include "vulkan/vulkan.h"
#include <filesystem>
#include <cstdint>
#include <string>
#include "VulkanMesh.h"


namespace JuicyEngine
{
class Camera;
class VulkanUniformBuffer;
class VulkanIndexBuffer;
class VulkanVertexBuffer;
class IndexBuffer;
class VertexBuffer;

class VulkanContext : public GraphicsContext, public Viewport, public MeshLibrary
{
public:
    VulkanContext();

    virtual void Init(void* Window) override;
    virtual void SwapBuffers() override;
    virtual void Shutdown() override;
    virtual void Draw() override;
    virtual void WaitIdle() override;
    virtual void PrepareShutdown() override;

    VkDescriptorSetLayout GetSceneDescriptorSetLayout() const { return m_SceneDescriptorSetLayout; }

    // Viewport
    virtual void Resize(uint32_t Width, uint32_t Height) override;
    virtual ViewportSize GetSize() const override;
    virtual uint64_t GetTextureID() const override;
    int32_t PickObject(int32_t X, int32_t Y);

    // MeshLibrary
    virtual bool LoadFromFile(const std::filesystem::path& Path) override;
    void ClearMeshes() override;
    std::size_t GetMeshCount() const override;
    std::size_t GetMeshSlotCount() const override { return m_Meshes.size(); }
    bool IsMeshValid(std::size_t Index) const override;
    std::optional<std::size_t> DuplicateMesh(std::size_t Index) override;
    bool RemoveMesh(std::size_t Index) override;
    virtual glm::mat4 GetMeshTransform(std::size_t Index) const override;
    virtual void SetMeshTransform(std::size_t Index, const glm::mat4& Transform) override;

    std::string GetMeshName(std::size_t Index) const override
    {
        if (!IsMeshValid(Index))
            return {};

        return m_Meshes[Index]->GetName();
    }

    void SetCamera(const Camera& Camera);

    VulkanDevice* GetDevice() const;
    VkInstance GetInstance() const;
    VulkanSwapChain& GetSwapchain();
    std::shared_ptr<VulkanRenderPass> GetRenderPass() const;
    VkRenderPass GetImGuiRenderPass() const;

    VkCommandPool GetCommandPool() const;

    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;
    VulkanContext(VulkanContext&&) = delete;
    VulkanContext& operator=(VulkanContext&&) = delete;

    ~VulkanContext() override;

    VkFormat FindDepthFormat();

    VkImageView GetDepthImageView() const;

    VkDescriptorSet GetViewportDescriptorSet() const;
    void ResizeViewportFramebuffer(uint32_t Width, uint32_t Height);
    void DestroyViewportFramebuffer();
    VkExtent2D GetViewportSize() const;
    
    bool LoadMeshFromFile(const std::filesystem::path& Path);

private:
    void CreateGraphicsPipeline();
    void CreateViewportGraphicsPipeline();

    void CreateSceneDescriptorSetLayout();
    void DestroySceneDescriptorSetLayout();


    void CreateImGuiRenderPass();
    void CreateImGuiFramebuffers();
    void DestroyImGuiFramebuffers();

    void RecordCommandBuffer(VulkanRenderCommandBuffer& CB);

    void RecreateSwapChain();

    void CreateSyncObjects();

    void CreateDescriptorPool();
    void CreateDescriptorSets();

    void CreateDepthResources();
    VkFormat
    FindSupportedFormat(const std::vector<VkFormat>& Candidates, VkImageTiling Tiling, VkFormatFeatureFlags Features);

private:
    VulkanDeviceManager* m_DeviceManager = nullptr;
    VulkanSwapChain SwapChain;
    VulkanPipeline GraphicsPipeline;
    VulkanPipeline ViewportGraphicsPipeline;
    std::shared_ptr<VulkanRenderPass> RenderPass;
    VkCommandPool CommandPool = VK_NULL_HANDLE;
    std::vector<VulkanRenderCommandBuffer> CommandBuffers;

    std::unique_ptr<VulkanImage> DepthImage;
    std::unique_ptr<VulkanImage> ObjectIDImage;

    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;
    static constexpr std::size_t MAX_MESHES = 32;
    std::array<VkDescriptorSet, MAX_FRAMES_IN_FLIGHT> FallbackDescriptorSets {};
    std::vector<VkSemaphore> ImageAvailableSemaphores;
    std::vector<VkSemaphore> RenderFinishedSemaphores;
    std::vector<VkFence> GraphicsFences;
    uint32_t CurrentFrameIndex = 0;
    uint32_t CurrentSyncIndex = 0;
    uint32_t CurrentAcquireIndex = 0;
    VkDescriptorPool DescriptorPool;
    VkRenderPass ImGuiRenderPass = VK_NULL_HANDLE;
    std::vector<std::unique_ptr<VulkanFramebuffer>> ImGuiFramebuffers;
    std::unique_ptr<VulkanRenderTarget> m_ViewportRT;
    void* WindowPtr = nullptr;

    bool Skip = false;
    bool FramebufferResized = false;

    const std::vector<Vertex> Vertices = {{{-2.0f, -2.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
                                          {{2.0f, -2.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                          {{2.0f, 2.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
                                          {{-2.0f, 2.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}},

                                          {{-2.0f, -2.0f, -2.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
                                          {{2.0f, -2.0f, -2.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                          {{2.0f, 2.0f, -2.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
                                          {{-2.0f, 2.0f, -2.0f}, {1.0f, 1.0f, 1.0f}, {0.0f, 1.0f}}};

    const std::vector<uint16_t> Indices = {0, 1, 2, 2, 3, 0, 4, 5, 6, 6, 7, 4};

    std::unique_ptr<VulkanVertexBuffer> VertexBuffer;
    std::unique_ptr<VulkanIndexBuffer> IndexBuffer;
    std::array<std::unique_ptr<VulkanUniformBuffer>, MAX_FRAMES_IN_FLIGHT> FallbackUniformBuffers;
    std::unique_ptr<VulkanTexture2D> Texture;
    
    std::vector<std::unique_ptr<VulkanMesh>> m_Meshes;

    const Camera* m_Camera = nullptr;

    VkDescriptorSetLayout m_SceneDescriptorSetLayout = VK_NULL_HANDLE;

    bool m_PickingValid = false;
};
} // namespace JuicyEngine
