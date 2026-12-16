#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#include "VulkanCommandBuffer.h"
#include "VulkanDeviceManager.h"
#include "VulkanPipeline.h"
#include "VulkanRenderPass.h"
#include "VulkanRenderTarget.h"
#include "VulkanSwapChain.h"
#include "VulkanTexture2D.h"
#include "VulkanMesh.h"
#include "Renderer/GraphicsContext.h"
#include "Renderer/Mesh.h"
#include "Renderer/MeshLibrary.h"
#include "Renderer/Viewport.h"
#include "vulkan/vulkan.h"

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
    void SetPresentationMode(PresentationMode Mode) override;

    VkDescriptorSetLayout GetSceneDescriptorSetLayout() const { return m_SceneDescriptorSetLayout; }

    // Viewport
    virtual void Resize(uint32_t Width, uint32_t Height) override;
    virtual ViewportSize GetSize() const override;
    virtual uint64_t GetTextureID() const override;
    int32_t PickObject(int32_t X, int32_t Y) override;

    // MeshLibrary (renderer-owned resources)
    virtual MeshHandle ImportMesh(const std::filesystem::path& Path) override;
    virtual MeshHandle DuplicateMesh(MeshHandle Handle) override;
    virtual bool RemoveMesh(MeshHandle Handle) override;
    virtual void ClearMeshes() override;
    virtual std::size_t GetMeshCount() const override;
    virtual bool IsMeshValid(MeshHandle Handle) const override;
    virtual std::string GetMeshName(MeshHandle Handle) const override;
    virtual glm::mat4 GetMeshTransform(MeshHandle Handle) const override;
    virtual void SetMeshTransform(MeshHandle Handle, const glm::mat4& Transform) override;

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

private:
    void CreateViewportGraphicsPipeline();
    void CreatePresentationPipeline();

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
    VkFormat FindSupportedFormat(const std::vector<VkFormat>& Candidates, VkImageTiling Tiling, VkFormatFeatureFlags Features);
    void CreatePresentationResources();
    void UpdatePresentationDescriptor();
    void DestroyPresentationResources();

private:
    VulkanDeviceManager* m_DeviceManager = nullptr;
    VulkanSwapChain SwapChain;

    VulkanPipeline ViewportGraphicsPipeline;

    VulkanPipeline PresentationPipeline;
    VkDescriptorSetLayout PresentationSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool PresentationDescriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet PresentationDescriptorSet = VK_NULL_HANDLE;
    VkSampler PresentationSampler = VK_NULL_HANDLE;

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
