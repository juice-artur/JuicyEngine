#include "VulkanContext.h"

#include "VulkanBuffer.h"
#include "jepch.h"
#include "vulkan/vulkan.h"
#include <vulkan/vk_enum_string_helper.h>
#include "VulkanShader.h"
#include "VulkanMesh.h"
#include "Core/Assert.h"
#include "Renderer/Pipeline.h"
#include "Renderer/GLTFMeshLoader.h"
#include "Scene/Camera.h"
#define GLM_FORCE_RADIANS
#include <array>
#include <algorithm>
#include <limits>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "VulkanUtils.h"
#include "Core/Core.h"

#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>

namespace JuicyEngine
{
namespace
{
constexpr uint32_t ViewportLightSpaceOffset = 16;
}
VulkanContext::VulkanContext()
    : SwapChain(*this), ViewportGraphicsPipeline(*this), ShadowGraphicsPipeline(*this), PresentationPipeline(*this),
      RenderPass(std::make_shared<VulkanRenderPass>(*this))
{
}

void VulkanContext::Init(void* Window)
{
    WindowPtr = Window;

    m_DeviceManager = new VulkanDeviceManager();
    m_DeviceManager->Init(Window);

    VkCommandPoolCreateInfo PoolInfo {};
    PoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    PoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    PoolInfo.queueFamilyIndex = GetDevice()->GetQueueFamilyIndices().GraphicsFamily.value();

    auto CreateCommandPoolResult =
        vkCreateCommandPool(GetDevice()->GetLogicalDevice(), &PoolInfo, nullptr, &CommandPool);

    JE_CORE_ASSERT(CreateCommandPoolResult == VK_SUCCESS,
                   "Failed to create command pool: {0}",
                   string_VkResult(CreateCommandPoolResult))

    SwapChain.Init(m_DeviceManager->GetSurface()->GetSurface(), Window);
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SWAPCHAIN_KHR, SwapChain.GetSwapChain(), "Main.Swapchain");
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_COMMAND_POOL, CommandPool, "Main.CommandPool");
    CreateDepthResources();
    RenderPass->CreateRenderPass(SwapChain.GetFormat(), SwapChain.GetSwapChainImageViews(), SwapChain.GetExtent());
    CreateImGuiRenderPass();
    CreateImGuiFramebuffers();
    CommandBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    for (uint32_t i = 0; i < CommandBuffers.size(); ++i)
        CommandBuffers[i].Init(*GetDevice(), CommandPool, "Main.CommandBuffer[" + std::to_string(i) + "]");

    CreateSceneDescriptorSetLayout();

    CreateViewportGraphicsPipeline();
    CreateShadowDescriptorSetLayout();

    VulkanRenderTarget::CreateInfo ShadowMapInfo {};
    ShadowMapInfo.Width = 2048;
    ShadowMapInfo.Height = 2048;
    ShadowMapInfo.ColorFormat = VK_FORMAT_UNDEFINED;
    ShadowMapInfo.DepthFormat = VK_FORMAT_D32_SFLOAT;
    ShadowMapInfo.ExtraDepthUsage = VK_IMAGE_USAGE_SAMPLED_BIT;
    ShadowMapInfo.ShadowSampler = true;
    ShadowMapInfo.DepthFinalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    ShadowMapInfo.CreateImGuiDescriptor = false;
    ShadowMapInfo.ImGuiLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ShadowMapInfo.DebugName = "ShadowMap";

    ShadowMapRT = std::make_unique<VulkanRenderTarget>(*this, ShadowMapInfo);
    CreateShadowMapGraphicsPipeline();
    CreateShadowMapGraphicsPipeline();

    CreateSyncObjects();

    CreateDescriptorPool();
    // Viewport framebuffer created on first use to avoid validation layer issues

    vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());
}

void VulkanContext::SwapBuffers()
{
    if (Skip)
    {
        Skip = false;
        return;
    }

    uint32_t FenceIndex = CurrentSyncIndex;
    uint32_t ImageIndex = RenderPass->SwapChainImageIndex;

    VkSubmitInfo SubmitInfo {};
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore WaitSemaphores[] = {ImageAvailableSemaphores[CurrentAcquireIndex]};
    VkPipelineStageFlags WaitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
    SubmitInfo.waitSemaphoreCount = 1;
    SubmitInfo.pWaitSemaphores = WaitSemaphores;
    SubmitInfo.pWaitDstStageMask = WaitStages;

    SubmitInfo.commandBufferCount = 1;
    SubmitInfo.pCommandBuffers = &CommandBuffers[FenceIndex].GetCommandBuffer();

    VkSemaphore SignalSemaphores[] = {RenderFinishedSemaphores[ImageIndex]};
    SubmitInfo.signalSemaphoreCount = 1;
    SubmitInfo.pSignalSemaphores = SignalSemaphores;

    auto QueueSubmitResult = vkQueueSubmit(GetDevice()->GetGraphicsQueue(), 1, &SubmitInfo, GraphicsFences[FenceIndex]);
    JE_ASSERT(QueueSubmitResult == VK_SUCCESS, "Queue submit failed!")

    if (QueueSubmitResult == VK_SUCCESS)
    {
        m_PickingValid = (m_ViewportRT != nullptr);
    }

    VkPresentInfoKHR PresentInfo {};
    PresentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    PresentInfo.waitSemaphoreCount = 1;
    PresentInfo.pWaitSemaphores = SignalSemaphores;

    VkSwapchainKHR SwapChains[] = {SwapChain.GetSwapChain()};
    PresentInfo.swapchainCount = 1;
    PresentInfo.pSwapchains = SwapChains;

    PresentInfo.pImageIndices = &RenderPass->SwapChainImageIndex;

    auto PresentResult = vkQueuePresentKHR(GetDevice()->GetPresentQueue(), &PresentInfo);
    if (PresentResult == VK_ERROR_OUT_OF_DATE_KHR || PresentResult == VK_SUBOPTIMAL_KHR)
    {
        FramebufferResized = true;
    }
}

void VulkanContext::WaitIdle()
{
    if (m_DeviceManager && m_DeviceManager->GetDevice())
        vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());
}

void VulkanContext::PrepareShutdown()
{
    DestroyViewportFramebuffer();
}

void VulkanContext::Shutdown()
{
    vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());

    ShadowGraphicsPipeline.Shutdown();
    ShadowMapRT.reset();

    ViewportGraphicsPipeline.Shutdown();
    m_Meshes.clear();

    vkDestroyDescriptorPool(GetDevice()->GetLogicalDevice(), DescriptorPool, nullptr);
    DestroySceneDescriptorSetLayout();
    DestroyShadowDescriptorSetLayout();
    vkDestroyCommandPool(GetDevice()->GetLogicalDevice(), CommandPool, nullptr);

    for (auto Semaphore : ImageAvailableSemaphores)
        vkDestroySemaphore(GetDevice()->GetLogicalDevice(), Semaphore, nullptr);
    for (auto Semaphore : RenderFinishedSemaphores)
        vkDestroySemaphore(GetDevice()->GetLogicalDevice(), Semaphore, nullptr);
    for (auto Fence : GraphicsFences)
        vkDestroyFence(GetDevice()->GetLogicalDevice(), Fence, nullptr);

    RenderPass->Shutdown();
    RenderPass.reset();

    vkDestroyRenderPass(GetDevice()->GetLogicalDevice(), ImGuiRenderPass, nullptr);
    DestroyImGuiFramebuffers();

    m_ViewportRT.reset();

    DepthImage.reset();

    SwapChain.Shutdown();
    PresentationPipeline.Shutdown();
    DestroyPresentationResources();

    m_DeviceManager->Shutdown();
    delete m_DeviceManager;
    m_DeviceManager = nullptr;
}

void VulkanContext::Draw()
{
    if (FramebufferResized)
    {
        vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());
        RecreateSwapChain();
        FramebufferResized = false;
    }

    if (m_PresentationMode == PresentationMode::GameWindow)
    {
        const VkExtent2D Extent = SwapChain.GetExtent();
        if (Extent.width == 0 || Extent.height == 0)
            return;

        if (!m_ViewportRT || m_ViewportRT->GetExtent().width != Extent.width ||
            m_ViewportRT->GetExtent().height != Extent.height)
        {
            ResizeViewportFramebuffer(Extent.width, Extent.height);
        }
    }

    CurrentSyncIndex = CurrentFrameIndex % MAX_FRAMES_IN_FLIGHT;

    vkWaitForFences(GetDevice()->GetLogicalDevice(), 1, &GraphicsFences[CurrentSyncIndex], VK_TRUE, UINT64_MAX);
    vkResetFences(GetDevice()->GetLogicalDevice(), 1, &GraphicsFences[CurrentSyncIndex]);

    CurrentAcquireIndex = CurrentSyncIndex;
    VkResult Result = vkAcquireNextImageKHR(GetDevice()->GetLogicalDevice(),
                                            SwapChain.GetSwapChain(),
                                            UINT64_MAX,
                                            ImageAvailableSemaphores[CurrentAcquireIndex],
                                            VK_NULL_HANDLE,
                                            &RenderPass->SwapChainImageIndex);

    if (Result == VK_ERROR_OUT_OF_DATE_KHR || Result == VK_SUBOPTIMAL_KHR)
    {
        if (CurrentFrameIndex == 0)
        {
            JE_CORE_WARN("Swapchain suboptimal on first frame, skipping...");
            vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());
            RecreateSwapChain();
            Skip = true;
            CurrentFrameIndex++;
            return;
        }
        FramebufferResized = true;
        Skip = true;
        CurrentFrameIndex++;
        return;
    }

    const VkExtent2D Extent = m_ViewportRT ? m_ViewportRT->GetExtent() : SwapChain.GetExtent();
    const float Aspect = Extent.height > 0 ? static_cast<float>(Extent.width) / Extent.height : 1.0f;
    JE_CORE_ASSERT(m_Camera, "VulkanContext::Draw requires a camera. Call SetCamera() first.")

    const glm::mat4 View = m_Camera->GetViewMatrix();
    glm::mat4 Proj = m_Camera->GetProjectionMatrix(Aspect);
    // Vulkan clip space has an inverted Y axis compared to the standard
    // projection produced by the renderer-independent camera.
    Proj[1][1] *= -1.0f;

    //TODO: USE Real src of light
    const glm::vec3 LightDir = glm::normalize(glm::vec3(-0.5f, -1.0f, -0.3f));
    const glm::mat4 LightView = glm::lookAt(-LightDir * 20.0f, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const float OrthoSize = 10.0f;
    const glm::mat4 LightProj = glm::ortho(-OrthoSize, OrthoSize, -OrthoSize, OrthoSize, 0.1f, 50.0f);
    const glm::mat4 LightSpace = LightProj * LightView;

    for (const auto& Mesh : m_Meshes)
    {
        if (Mesh)
        {
            Mesh->UpdateUniforms(CurrentSyncIndex, View, Proj);
            Mesh->UpdateShadowUniforms(CurrentSyncIndex, LightSpace);
        }
    }

    RecordCommandBuffer(CommandBuffers[CurrentSyncIndex], LightSpace);
    vkResetFences(GetDevice()->GetLogicalDevice(), 1, &GraphicsFences[CurrentSyncIndex]);

    CurrentFrameIndex++;
}
VulkanDevice* VulkanContext::GetDevice() const
{
    return m_DeviceManager->GetDevice();
}
VkInstance VulkanContext::GetInstance() const
{
    return m_DeviceManager->GetInstance();
}
VulkanSwapChain& VulkanContext::GetSwapchain()
{
    return SwapChain;
}
std::shared_ptr<VulkanRenderPass> VulkanContext::GetRenderPass() const
{
    return RenderPass;
}
VkRenderPass VulkanContext::GetImGuiRenderPass() const
{
    return ImGuiRenderPass;
}
VkCommandPool VulkanContext::GetCommandPool() const
{
    return CommandPool;
}

VulkanContext::~VulkanContext() {}

void VulkanContext::CreateViewportGraphicsPipeline()
{
    if (!m_ViewportRT)
        return;

    GraphicsPipelineDesc Desc {};
    Desc.DebugName = "Viewport.GraphicsPipeline";
    Desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/frag_viewport.spv"},
    };
    Desc.ColorAttachmentCount = 2;
    Desc.PushConstants = {{ShaderStage::Fragment, 0, static_cast<uint32_t>(sizeof(uint32_t))},
                          {ShaderStage::Vertex, ViewportLightSpaceOffset, static_cast<uint32_t>(sizeof(glm::mat4))}};

    Desc.VertexBindings = {{.Binding = 0, .Stride = sizeof(Vertex), .InputRate = VertexInputRate::Vertex}};

    Desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Position)},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Color)},
        {.Location = 2, .Binding = 0, .Format = VertexFormat::Float2, .Offset = offsetof(Vertex, TexCoord)},
    };

    ViewportGraphicsPipeline.Create(Desc, m_ViewportRT->GetRenderPass(), m_SceneDescriptorSetLayout);
}

void VulkanContext::CreateShadowMapGraphicsPipeline()
{
    if (!ShadowMapRT)
    {
        return;
    }

    GraphicsPipelineDesc Desc {};
    Desc.DebugName = "ShadowMap.GraphicsPipeline";

    Desc.ColorAttachmentCount = 0;

    Desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/simpleDepthShader.vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/simpleDepthShader.frag.spv"},
    };

    Desc.VertexBindings = {{.Binding = 0, .Stride = sizeof(Vertex), .InputRate = VertexInputRate::Vertex}};

    Desc.VertexAttributes = {
        {.Location = 0, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Position)},
        {.Location = 1, .Binding = 0, .Format = VertexFormat::Float3, .Offset = offsetof(Vertex, Color)},
        {.Location = 2, .Binding = 0, .Format = VertexFormat::Float2, .Offset = offsetof(Vertex, TexCoord)},
    };

    Desc.Constant = 1.25;
    Desc.Slope = 1.75;
    Desc.Clamp = 0.0;
    Desc.DepthBiasEnable = true;

    ShadowGraphicsPipeline.Create(Desc, ShadowMapRT->GetRenderPass(), ShadowDescriptorSetLayout);
}

void VulkanContext::CreatePresentationPipeline()
{
    JE_CORE_ASSERT(PresentationSetLayout != VK_NULL_HANDLE, "Presentation descriptor layout is not initialized!");

    GraphicsPipelineDesc Desc {};
    Desc.DebugName = "Presentation.GraphicsPipeline";

    Desc.ShaderStages = {
        {ShaderStage::Vertex, "Assets/Shaders/present.vert.spv"},
        {ShaderStage::Fragment, "Assets/Shaders/present.frag.spv"},
    };

    Desc.ColorAttachmentCount = 1;
    Desc.DepthTest = false;
    Desc.DepthWrite = false;
    Desc.Cull = CullMode::None;

    PresentationPipeline.Create(Desc, RenderPass->GetVulkanRenderPass(), PresentationSetLayout);
}

void VulkanContext::CreateImGuiRenderPass()
{
    VkAttachmentDescription ColorAttachment {};
    ColorAttachment.format = SwapChain.GetFormat();
    ColorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    ColorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    ColorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    ColorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    ColorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    ColorAttachment.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ColorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference ColorAttachmentRef {};
    ColorAttachmentRef.attachment = 0;
    ColorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription Subpass {};
    Subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    Subpass.colorAttachmentCount = 1;
    Subpass.pColorAttachments = &ColorAttachmentRef;

    VkSubpassDependency Dependencies[2] {};
    Dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    Dependencies[0].dstSubpass = 0;
    Dependencies[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependencies[0].srcAccessMask = 0;
    Dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    Dependencies[1].srcSubpass = 0;
    Dependencies[1].dstSubpass = 0;
    Dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    Dependencies[1].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    Dependencies[1].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    Dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    VkRenderPassCreateInfo RenderPassInfo {};
    RenderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    RenderPassInfo.attachmentCount = 1;
    RenderPassInfo.pAttachments = &ColorAttachment;
    RenderPassInfo.subpassCount = 1;
    RenderPassInfo.pSubpasses = &Subpass;
    RenderPassInfo.dependencyCount = 2;
    RenderPassInfo.pDependencies = Dependencies;

    VkResult Result = vkCreateRenderPass(GetDevice()->GetLogicalDevice(), &RenderPassInfo, nullptr, &ImGuiRenderPass);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create ImGui render pass!")
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_RENDER_PASS, ImGuiRenderPass, "ImGui.RenderPass");
}

void VulkanContext::CreateImGuiFramebuffers()
{
    const auto& ImageViews = SwapChain.GetSwapChainImageViews();

    for (size_t i = 0; i < ImageViews.size(); i++)
    {
        ImGuiFramebuffers.push_back(
            std::make_unique<VulkanFramebuffer>(*this,
                                                ImGuiRenderPass,
                                                SwapChain.GetExtent(),
                                                std::vector<VkImageView> {ImageViews[i]},
                                                "ImGui.Framebuffer[" + std::to_string(i) + "]"));
    }
}

void VulkanContext::DestroyImGuiFramebuffers()
{
    ImGuiFramebuffers.clear();
}

void VulkanContext::RecordCommandBuffer(VulkanRenderCommandBuffer& CB, const glm::mat4& LightSpace)
{
    CB.Begin();

    if (ShadowMapRT)
    {

        ScopedGpuLabel Label(CB, "Shadow.Pass");

        VkRenderPassBeginInfo ShadowMapBeginInfo {};
        ShadowMapBeginInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        ShadowMapBeginInfo.renderPass = ShadowMapRT->GetRenderPass();
        ShadowMapBeginInfo.framebuffer = ShadowMapRT->GetFramebuffer();
        ShadowMapBeginInfo.renderArea.offset = {0, 0};
        ShadowMapBeginInfo.renderArea.extent = ShadowMapRT->GetExtent();
        ;

        std::array<VkClearValue, 1> ShadowMapClearValues {};
        ShadowMapClearValues[0].depthStencil = {1.0f, 0};
        ShadowMapBeginInfo.clearValueCount = static_cast<uint32_t>(ShadowMapClearValues.size());
        ShadowMapBeginInfo.pClearValues = ShadowMapClearValues.data();

        vkCmdBeginRenderPass(CB.GetCommandBuffer(), &ShadowMapBeginInfo, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport VP {};
        VP.x = 0.0f;
        VP.y = 0.0f;
        VP.width = static_cast<float>(ShadowMapRT->GetExtent().width);
        VP.height = static_cast<float>(ShadowMapRT->GetExtent().height);
        VP.minDepth = 0.0f;
        VP.maxDepth = 1.0f;
        vkCmdSetViewport(CB.GetCommandBuffer(), 0, 1, &VP);

        VkRect2D ScissorVP {.offset = {0, 0}, .extent = ShadowMapRT->GetExtent()};
        vkCmdSetScissor(CB.GetCommandBuffer(), 0, 1, &ScissorVP);

        const VkCommandBuffer Cmd = CB.GetCommandBuffer();
        const VkPipelineLayout Layout = ShadowGraphicsPipeline.GetPipelineLayout();
        ShadowGraphicsPipeline.Bind(Cmd);

        const auto DrawMesh = [Cmd, Layout](VkBuffer Vertex,
                                            VkBuffer Index,
                                            VkIndexType IndexType,
                                            uint32_t IndexCount,
                                            VkDescriptorSet Set,
                                            uint32_t ObjectID)
        {
            UNUSED(ObjectID);
            const VkDeviceSize Offset = 0;
            vkCmdBindVertexBuffers(Cmd, 0, 1, &Vertex, &Offset);
            vkCmdBindIndexBuffer(Cmd, Index, 0, IndexType);
            vkCmdBindDescriptorSets(Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, Layout, 0, 1, &Set, 0, nullptr);
            vkCmdDrawIndexed(Cmd, IndexCount, 1, 0, 0, 0);
        };

        for (std::size_t MeshIndex = 0; MeshIndex < m_Meshes.size(); ++MeshIndex)
        {
            const auto& Mesh = m_Meshes[MeshIndex];
            if (!Mesh)
                continue;

            DrawMesh(Mesh->GetVertexBuffer(),
                     Mesh->GetIndexBuffer(),
                     Mesh->GetIndexType(),
                     Mesh->GetIndexCount(),
                     Mesh->GetShadowDescriptorSet(CurrentSyncIndex),
                     static_cast<uint32_t>(MeshIndex + 1));
        }

        vkCmdEndRenderPass(CB.GetCommandBuffer());
    }
    if (m_ViewportRT)
    {
        ScopedGpuLabel Label(CB, "Viewport.Pass");

        VkExtent2D VPExtent = m_ViewportRT->GetExtent();

        VkRenderPassBeginInfo ViewportRPInfo {};
        ViewportRPInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        ViewportRPInfo.renderPass = m_ViewportRT->GetRenderPass();
        ViewportRPInfo.framebuffer = m_ViewportRT->GetFramebuffer();
        ViewportRPInfo.renderArea.offset = {0, 0};
        ViewportRPInfo.renderArea.extent = VPExtent;

        std::array<VkClearValue, 3> ViewportClearValues {};
        ViewportClearValues[0].color = {{1.0f, 1.0f, 1.0f, 1.0f}};
        ViewportClearValues[1].depthStencil = {1.0f, 0};
        ViewportClearValues[2].depthStencil = {1.0f, 0};
        ViewportRPInfo.clearValueCount = static_cast<uint32_t>(ViewportClearValues.size());
        ViewportRPInfo.pClearValues = ViewportClearValues.data();

        vkCmdBeginRenderPass(CB.GetCommandBuffer(), &ViewportRPInfo, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport VP {};
        VP.x = 0.0f;
        VP.y = 0.0f;
        VP.width = static_cast<float>(VPExtent.width);
        VP.height = static_cast<float>(VPExtent.height);
        VP.minDepth = 0.0f;
        VP.maxDepth = 1.0f;
        vkCmdSetViewport(CB.GetCommandBuffer(), 0, 1, &VP);

        VkRect2D ScissorVP {.offset = {0, 0}, .extent = VPExtent};
        vkCmdSetScissor(CB.GetCommandBuffer(), 0, 1, &ScissorVP);

        const VkCommandBuffer Cmd = CB.GetCommandBuffer();
        const VkPipelineLayout Layout = ViewportGraphicsPipeline.GetPipelineLayout();
        ViewportGraphicsPipeline.Bind(Cmd);

        const auto DrawMesh = [Cmd, Layout](VkBuffer Vertex,
                                            VkBuffer Index,
                                            VkIndexType IndexType,
                                            uint32_t IndexCount,
                                            VkDescriptorSet Set,
                                            uint32_t ObjectID,
                                            const glm::mat4& LightSpace)
        {
            const VkDeviceSize Offset = 0;
            vkCmdBindVertexBuffers(Cmd, 0, 1, &Vertex, &Offset);
            vkCmdBindIndexBuffer(Cmd, Index, 0, IndexType);
            vkCmdBindDescriptorSets(Cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, Layout, 0, 1, &Set, 0, nullptr);
            vkCmdPushConstants(Cmd, Layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(uint32_t), &ObjectID);
            vkCmdPushConstants(Cmd,
                               Layout,
                               VK_SHADER_STAGE_VERTEX_BIT,
                               ViewportLightSpaceOffset,
                               static_cast<uint32_t>(sizeof(glm::mat4)),
                               &LightSpace);
            vkCmdDrawIndexed(Cmd, IndexCount, 1, 0, 0, 0);
        };

        for (std::size_t MeshIndex = 0; MeshIndex < m_Meshes.size(); ++MeshIndex)
        {
            const auto& Mesh = m_Meshes[MeshIndex];
            if (!Mesh)
                continue;

            DrawMesh(Mesh->GetVertexBuffer(),
                     Mesh->GetIndexBuffer(),
                     Mesh->GetIndexType(),
                     Mesh->GetIndexCount(),
                     Mesh->GetDescriptorSet(CurrentSyncIndex),
                     static_cast<uint32_t>(MeshIndex + 1),
                     LightSpace);
        }

        vkCmdEndRenderPass(CB.GetCommandBuffer());
    }

    {
        ScopedGpuLabel Label(CB, "Main.PresentPass");
        const VkCommandBuffer Cmd = CB.GetCommandBuffer();
        const VkExtent2D Extent = SwapChain.GetExtent();

        RenderPass->Begin(Cmd, Extent);

        if (GetPresentationMode() == PresentationMode::GameWindow && m_ViewportRT)
        {
            VkViewport Viewport {};
            Viewport.width = static_cast<float>(Extent.width);
            Viewport.height = static_cast<float>(Extent.height);
            Viewport.minDepth = 0.0f;
            Viewport.maxDepth = 1.0f;

            VkRect2D Scissor {};
            Scissor.extent = Extent;

            vkCmdSetViewport(Cmd, 0, 1, &Viewport);
            vkCmdSetScissor(Cmd, 0, 1, &Scissor);

            PresentationPipeline.Bind(Cmd);

            vkCmdBindDescriptorSets(Cmd,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    PresentationPipeline.GetPipelineLayout(),
                                    0,
                                    1,
                                    &PresentationDescriptorSet,
                                    0,
                                    nullptr);

            vkCmdDraw(Cmd, 6, 1, 0, 0);
        }

        RenderPass->End(CB.GetCommandBuffer());
    }

    if (m_PresentationMode == PresentationMode::EditorViewport && ImGui::GetCurrentContext() != nullptr &&
        ImGui::GetDrawData())
    {
        ScopedGpuLabel Label(CB, "ImGui.Pass", DebugColor {0.8f, 0.4f, 0.2f, 1.0f});
        VkImageMemoryBarrier Barrier {};
        Barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        Barrier.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        Barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        Barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        Barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        Barrier.image = SwapChain.GetSwapChainImages()[RenderPass->SwapChainImageIndex];
        Barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        Barrier.subresourceRange.baseMipLevel = 0;
        Barrier.subresourceRange.levelCount = 1;
        Barrier.subresourceRange.baseArrayLayer = 0;
        Barrier.subresourceRange.layerCount = 1;
        Barrier.srcAccessMask = VK_ACCESS_MEMORY_READ_BIT;
        Barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

        vkCmdPipelineBarrier(CB.GetCommandBuffer(),
                             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             0,
                             0,
                             nullptr,
                             0,
                             nullptr,
                             1,
                             &Barrier);

        VkRenderPassBeginInfo RenderPassInfo {};
        RenderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        RenderPassInfo.renderPass = ImGuiRenderPass;
        RenderPassInfo.framebuffer = ImGuiFramebuffers[RenderPass->SwapChainImageIndex]->GetFramebuffer();
        RenderPassInfo.renderArea.offset = {0, 0};
        RenderPassInfo.renderArea.extent = SwapChain.GetExtent();
        RenderPassInfo.clearValueCount = 0;

        vkCmdBeginRenderPass(CB.GetCommandBuffer(), &RenderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
        ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), CB.GetCommandBuffer());
        vkCmdEndRenderPass(CB.GetCommandBuffer());
    }

    CB.End();
}

void VulkanContext::CreateSyncObjects()
{
    VkSemaphoreCreateInfo SemaphoreInfo {};
    SemaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo FenceInfo {};
    FenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    FenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    ImageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);
    RenderFinishedSemaphores.resize(SwapChain.GetImageCount());
    GraphicsFences.resize(MAX_FRAMES_IN_FLIGHT);

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
    {
        if (vkCreateSemaphore(GetDevice()->GetLogicalDevice(), &SemaphoreInfo, nullptr, &ImageAvailableSemaphores[i]) !=
            VK_SUCCESS)
        {
            JE_CORE_ASSERT(false, "Failed to create semaphores!")
        }

        const std::string Index = std::to_string(i);
        GetDevice()->GetDebug().SetObjectName(
            VK_OBJECT_TYPE_SEMAPHORE, ImageAvailableSemaphores[i], "Main.ImageAvailableSemaphore[" + Index + "]");
    }

    for (size_t i = 0; i < RenderFinishedSemaphores.size(); ++i)
    {
        const VkResult Result =
            vkCreateSemaphore(GetDevice()->GetLogicalDevice(), &SemaphoreInfo, nullptr, &RenderFinishedSemaphores[i]);

        JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create render-finished semaphore!");

        GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SEMAPHORE,
                                              RenderFinishedSemaphores[i],
                                              "Main.RenderFinishedSemaphore[" + std::to_string(i) + "]");
    }

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
    {
        if (vkCreateFence(GetDevice()->GetLogicalDevice(), &FenceInfo, nullptr, &GraphicsFences[i]) != VK_SUCCESS)
        {
            JE_CORE_ASSERT(false, "Failed to create fences!")
        }

        GetDevice()->GetDebug().SetObjectName(
            VK_OBJECT_TYPE_FENCE, GraphicsFences[i], "Main.InFlightFence[" + std::to_string(i) + "]");
    }
}

void VulkanContext::RecreateSwapChain()
{
    WaitIdle();
    PresentationPipeline.Shutdown();

    for (auto Semaphore : ImageAvailableSemaphores)
        vkDestroySemaphore(GetDevice()->GetLogicalDevice(), Semaphore, nullptr);
    for (auto Semaphore : RenderFinishedSemaphores)
        vkDestroySemaphore(GetDevice()->GetLogicalDevice(), Semaphore, nullptr);
    for (auto Fence : GraphicsFences)
        vkDestroyFence(GetDevice()->GetLogicalDevice(), Fence, nullptr);

    ViewportGraphicsPipeline.Shutdown();
    RenderPass->Shutdown();
    DestroyImGuiFramebuffers();
    SwapChain.Shutdown();

    DepthImage.reset();

    SwapChain.Init(m_DeviceManager->GetSurface()->GetSurface(), WindowPtr);
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SWAPCHAIN_KHR, SwapChain.GetSwapChain(), "Main.Swapchain");
    CreateDepthResources();
    RenderPass->CreateRenderPass(SwapChain.GetFormat(), SwapChain.GetSwapChainImageViews(), SwapChain.GetExtent());
    CreateImGuiFramebuffers();
    CreateViewportGraphicsPipeline();
    CreateSyncObjects();

    if (GetPresentationMode() == PresentationMode::GameWindow)
    {
        CreatePresentationPipeline();

        ViewportGraphicsPipeline.Shutdown();
        DestroyViewportFramebuffer();

        const VkExtent2D Extent = SwapChain.GetExtent();
        ResizeViewportFramebuffer(Extent.width, Extent.height);
    }

    vkResetCommandPool(GetDevice()->GetLogicalDevice(), CommandPool, 0);
}

void VulkanContext::CreateDescriptorPool()
{
    static constexpr uint32_t SetCount = (MAX_MESHES * 2 + 1) * MAX_FRAMES_IN_FLIGHT;

    VkDescriptorPoolSize PoolSizes[] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, SetCount},
                                        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, SetCount}};

    VkDescriptorPoolCreateInfo PoolInfo {};
    PoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    PoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    PoolInfo.poolSizeCount = 2;
    PoolInfo.pPoolSizes = PoolSizes;
    PoolInfo.maxSets = SetCount;

    auto Result = vkCreateDescriptorPool(GetDevice()->GetLogicalDevice(), &PoolInfo, nullptr, &DescriptorPool);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create descriptor pool!")
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_DESCRIPTOR_POOL, DescriptorPool, "Main.DescriptorPool");
}

void VulkanContext::CreateDepthResources()
{
    VkFormat DepthFormat = FindDepthFormat();
    DepthImage = std::make_unique<VulkanImage>(*this,
                                               SwapChain.GetExtent().width,
                                               SwapChain.GetExtent().height,
                                               DepthFormat,
                                               VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                               "Main.Depth");
}
VkFormat VulkanContext::FindDepthFormat()
{
    return FindSupportedFormat({VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT},
                               VK_IMAGE_TILING_OPTIMAL,
                               VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}
VkImageView VulkanContext::GetDepthImageView() const
{
    return DepthImage->GetImageView();
}
VkFormat VulkanContext::FindSupportedFormat(const std::vector<VkFormat>& Candidates,
                                            VkImageTiling Tiling,
                                            VkFormatFeatureFlags Features)
{
    for (VkFormat Format : Candidates)
    {
        VkFormatProperties Props;
        vkGetPhysicalDeviceFormatProperties(GetDevice()->GetPhysicalDevice(), Format, &Props);

        if (Tiling == VK_IMAGE_TILING_LINEAR && (Props.linearTilingFeatures & Features) == Features)
        {
            return Format;
        }
        else if (Tiling == VK_IMAGE_TILING_OPTIMAL && (Props.optimalTilingFeatures & Features) == Features)
        {
            return Format;
        }
    }

    JE_CORE_ASSERT(false, "Failed to find supported format!")
    return VK_FORMAT_UNDEFINED;
}

void VulkanContext::SetCamera(const Camera& Camera)
{
    m_Camera = &Camera;
}

void VulkanContext::Resize(uint32_t Width, uint32_t Height)
{
    ResizeViewportFramebuffer(Width, Height);
}

ViewportSize VulkanContext::GetSize() const
{
    const VkExtent2D Extent = GetViewportSize();
    return {Extent.width, Extent.height};
}

uint64_t VulkanContext::GetTextureID() const
{
    return reinterpret_cast<uint64_t>(GetViewportDescriptorSet());
}

void VulkanContext::DestroyViewportFramebuffer()
{
    m_PickingValid = false;
    m_ViewportRT.reset();
}

void VulkanContext::ResizeViewportFramebuffer(uint32_t Width, uint32_t Height)
{
    if (Width == 0 || Height == 0)
        return;
    if (m_ViewportRT && m_ViewportRT->GetExtent().width == Width && m_ViewportRT->GetExtent().height == Height)
        return;

    m_PickingValid = false;
    vkDeviceWaitIdle(GetDevice()->GetLogicalDevice());

    ViewportGraphicsPipeline.Shutdown();

    const bool IsEditor = GetPresentationMode() == PresentationMode::EditorViewport;

    VulkanRenderTarget::CreateInfo Info {};
    Info.Width = Width;
    Info.Height = Height;
    Info.ColorFormat = SwapChain.GetFormat();
    Info.DepthFormat = FindDepthFormat();
    Info.ObjectIDFormat =
        FindSupportedFormat({VK_FORMAT_R32_UINT}, VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT);
    Info.CreateImGuiDescriptor = IsEditor;
    Info.ImGuiLayout = VK_IMAGE_LAYOUT_GENERAL;
    Info.DebugName = IsEditor ? "Viewport" : "GameVieport";
    m_ViewportRT = std::make_unique<VulkanRenderTarget>(*this, Info);

    CreateViewportGraphicsPipeline();

    if (GetPresentationMode() == PresentationMode::GameWindow)
        UpdatePresentationDescriptor();
}

VkDescriptorSet VulkanContext::GetViewportDescriptorSet() const
{
    return m_ViewportRT ? m_ViewportRT->GetDescriptorSet() : VK_NULL_HANDLE;
}

VkExtent2D VulkanContext::GetViewportSize() const
{
    return m_ViewportRT ? m_ViewportRT->GetExtent() : VkExtent2D {0, 0};
}

int32_t VulkanContext::PickObject(int32_t X, int32_t Y)
{
    if (!m_PickingValid)
        return -1;

    if (!m_ViewportRT)
        return -1;

    const VkExtent2D Extent = m_ViewportRT->GetExtent();
    if (X < 0 || Y < 0 || static_cast<uint32_t>(X) >= Extent.width || static_cast<uint32_t>(Y) >= Extent.height)
        return -1;

    const VkImage ObjectIDSImage = m_ViewportRT->GetObjectIDImage();
    if (ObjectIDSImage == VK_NULL_HANDLE)
        return -1;

    const VkDevice Device = GetDevice()->GetLogicalDevice();

    // Read the last fully rendered frame, which is what ImGui currently shows.
    vkDeviceWaitIdle(Device);

    VkBuffer ReadbackBuffer = VK_NULL_HANDLE;
    VkDeviceMemory ReadbackMemory = VK_NULL_HANDLE;
    RHI::Vulkan::VulkanUtils::CreateBuffer(*this,
                                           sizeof(uint32_t),
                                           VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                           ReadbackBuffer,
                                           ReadbackMemory,
                                           "Picking.ReadbackBuffer");

    const VkCommandBuffer Cmd = RHI::Vulkan::VulkanUtils::BeginSingleTimeCommands(*this);

    VkImageMemoryBarrier Barrier {};
    Barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    Barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    Barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    Barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    Barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    Barrier.image = ObjectIDSImage;
    Barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Barrier.subresourceRange.baseMipLevel = 0;
    Barrier.subresourceRange.levelCount = 1;
    Barrier.subresourceRange.baseArrayLayer = 0;
    Barrier.subresourceRange.layerCount = 1;
    Barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    Barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    vkCmdPipelineBarrier(Cmd,
                         VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         1,
                         &Barrier);

    VkBufferImageCopy Region {};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;
    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = 0;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = 1;
    Region.imageOffset = {X, Y, 0};
    Region.imageExtent = {1, 1, 1};

    vkCmdCopyImageToBuffer(Cmd, ObjectIDSImage, VK_IMAGE_LAYOUT_GENERAL, ReadbackBuffer, 1, &Region);

    RHI::Vulkan::VulkanUtils::EndSingleTimeCommands(*this, Cmd);

    void* Mapped = nullptr;
    const VkResult MapResult = vkMapMemory(Device, ReadbackMemory, 0, sizeof(uint32_t), 0, &Mapped);
    JE_CORE_ASSERT(MapResult == VK_SUCCESS, "Failed to map picking readback memory")

    uint32_t ObjectID = 0;
    std::memcpy(&ObjectID, Mapped, sizeof(uint32_t));
    vkUnmapMemory(Device, ReadbackMemory);

    vkDestroyBuffer(Device, ReadbackBuffer, nullptr);
    vkFreeMemory(Device, ReadbackMemory, nullptr);

    if (ObjectID == 0)
        return -1;

    const uint32_t MeshIndex = ObjectID - 1;
    if (!IsMeshValid(static_cast<MeshHandle>(MeshIndex)))
        return -1;

    return static_cast<int32_t>(MeshIndex);
}

MeshLibrary::MeshHandle VulkanContext::ImportMesh(const std::filesystem::path& Path)
{
    if (GetMeshCount() >= MAX_MESHES)
    {
        JE_CORE_WARN("Cannot load mesh '{0}': scene limit of {1} meshes reached", Path.string(), MAX_MESHES);
        return InvalidMesh;
    }

    auto Data = GLTFMeshLoader::Load(Path);
    if (!Data)
        return InvalidMesh;

    auto Mesh = std::make_unique<VulkanMesh>(
        *this, *Data, DescriptorPool, m_SceneDescriptorSetLayout, ShadowDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT);
    if (!Mesh->IsValid())
        return InvalidMesh;

    // Reuse a freed slot to keep handles compact.
    std::size_t Handle = m_Meshes.size();
    for (std::size_t i = 0; i < m_Meshes.size(); ++i)
    {
        if (m_Meshes[i] == nullptr)
        {
            Handle = i;
            break;
        }
    }

    if (Handle == m_Meshes.size())
    {
        if (m_Meshes.size() >= static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            return InvalidMesh;
        m_Meshes.push_back(std::move(Mesh));
    }
    else
    {
        m_Meshes[Handle] = std::move(Mesh);
    }

    m_PickingValid = false;
    return Handle;
}

std::size_t VulkanContext::GetMeshCount() const
{
    return static_cast<std::size_t>(
        std::count_if(m_Meshes.begin(), m_Meshes.end(), [](const auto& Mesh) { return Mesh != nullptr; }));
}

bool VulkanContext::IsMeshValid(MeshHandle Handle) const
{
    return Handle != InvalidMesh && Handle < m_Meshes.size() && m_Meshes[Handle] != nullptr;
}

MeshLibrary::MeshHandle VulkanContext::DuplicateMesh(MeshHandle Handle)
{
    if (!IsMeshValid(Handle) || GetMeshCount() >= MAX_MESHES)
        return InvalidMesh;

    auto Copy = std::make_unique<VulkanMesh>(
        *m_Meshes[Handle], DescriptorPool, m_SceneDescriptorSetLayout, ShadowDescriptorSetLayout, MAX_FRAMES_IN_FLIGHT);
    if (!Copy->IsValid())
        return InvalidMesh;

    std::size_t NewHandle = m_Meshes.size();
    for (std::size_t i = 0; i < m_Meshes.size(); ++i)
    {
        if (m_Meshes[i] == nullptr)
        {
            NewHandle = i;
            break;
        }
    }

    if (NewHandle == m_Meshes.size())
    {
        if (m_Meshes.size() >= static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            return InvalidMesh;
        m_Meshes.push_back(std::move(Copy));
    }
    else
    {
        m_Meshes[NewHandle] = std::move(Copy);
    }

    m_PickingValid = false;
    return NewHandle;
}

bool VulkanContext::RemoveMesh(MeshHandle Handle)
{
    if (!IsMeshValid(Handle))
        return false;

    WaitIdle();
    m_Meshes[Handle].reset();
    m_PickingValid = false;
    return true;
}

void VulkanContext::ClearMeshes()
{
    m_PickingValid = false;

    if (m_Meshes.empty())
        return;

    WaitIdle();
    m_Meshes.clear();
}

std::string VulkanContext::GetMeshName(MeshHandle Handle) const
{
    if (!IsMeshValid(Handle))
        return {};
    return m_Meshes[Handle]->GetName();
}

void VulkanContext::CreateSceneDescriptorSetLayout()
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
        vkCreateDescriptorSetLayout(GetDevice()->GetLogicalDevice(), &LayoutInfo, nullptr, &m_SceneDescriptorSetLayout);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create scene descriptor set layout!")
    GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, m_SceneDescriptorSetLayout, "Scene.DescriptorSetLayout");
}

void VulkanContext::DestroySceneDescriptorSetLayout()
{
    if (m_SceneDescriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(GetDevice()->GetLogicalDevice(), m_SceneDescriptorSetLayout, nullptr);
        m_SceneDescriptorSetLayout = VK_NULL_HANDLE;
    }
}

void VulkanContext::CreateShadowDescriptorSetLayout()
{
    VkDescriptorSetLayoutBinding Ubo {};
    Ubo.binding = 0;
    Ubo.descriptorCount = 1;
    Ubo.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    Ubo.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

    VkDescriptorSetLayoutCreateInfo LayoutInfo {};
    LayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    LayoutInfo.bindingCount = 1;
    LayoutInfo.pBindings = &Ubo;

    auto Result =
        vkCreateDescriptorSetLayout(GetDevice()->GetLogicalDevice(), &LayoutInfo, nullptr, &ShadowDescriptorSetLayout);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create shadow descriptor set layout!")

    GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, ShadowDescriptorSetLayout, "Shadow.DescriptorSetLayout");
}
void VulkanContext::DestroyShadowDescriptorSetLayout()
{
    if (ShadowDescriptorSetLayout != VK_NULL_HANDLE)
    {
        vkDestroyDescriptorSetLayout(GetDevice()->GetLogicalDevice(), ShadowDescriptorSetLayout, nullptr);
        ShadowDescriptorSetLayout = VK_NULL_HANDLE;
    }
}

glm::mat4 VulkanContext::GetMeshTransform(MeshHandle Handle) const
{
    JE_CORE_ASSERT(IsMeshValid(Handle), "Invalid mesh handle")
    return m_Meshes.at(Handle)->GetTransform();
}

void VulkanContext::SetMeshTransform(MeshHandle Handle, const glm::mat4& Transform)
{
    JE_CORE_ASSERT(IsMeshValid(Handle), "Invalid mesh handle")
    m_Meshes.at(Handle)->SetTransform(Transform);
}

void VulkanContext::SetPresentationMode(PresentationMode Mode)
{
    if (GetPresentationMode() == Mode)
        return;

    GraphicsContext::SetPresentationMode(Mode);

    DestroyViewportFramebuffer();

    if (GetPresentationMode() == PresentationMode::GameWindow)
    {
        CreatePresentationResources();
        CreatePresentationPipeline();

        const VkExtent2D Extent = SwapChain.GetExtent();
        ResizeViewportFramebuffer(Extent.width, Extent.height);
    }
}

void VulkanContext::CreatePresentationResources()
{
    if (PresentationSetLayout != VK_NULL_HANDLE)
        return;

    const VkDevice Device = GetDevice()->GetLogicalDevice();

    VkDescriptorSetLayoutBinding Binding {};
    Binding.binding = 0;
    Binding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    Binding.descriptorCount = 1;
    Binding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo LayoutInfo {};
    LayoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    LayoutInfo.bindingCount = 1;
    LayoutInfo.pBindings = &Binding;

    JE_CORE_ASSERT(vkCreateDescriptorSetLayout(Device, &LayoutInfo, nullptr, &PresentationSetLayout) == VK_SUCCESS,
                   "Failed to create presentation descriptor set layout!");

    GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, PresentationSetLayout, "Presentation.DescriptorSetLayout");

    VkSamplerCreateInfo SamplerInfo {};
    SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    SamplerInfo.magFilter = VK_FILTER_LINEAR;
    SamplerInfo.minFilter = VK_FILTER_LINEAR;
    SamplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.anisotropyEnable = VK_FALSE;
    SamplerInfo.maxAnisotropy = 1.0f;
    SamplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    SamplerInfo.unnormalizedCoordinates = VK_FALSE;
    SamplerInfo.compareEnable = VK_FALSE;
    SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    JE_CORE_ASSERT(vkCreateSampler(Device, &SamplerInfo, nullptr, &PresentationSampler) == VK_SUCCESS,
                   "Failed to create presentation sampler!");
    GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SAMPLER, PresentationSampler, "Presentation.Sampler");

    VkDescriptorPoolSize PoolSize {};
    PoolSize.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    PoolSize.descriptorCount = 1;

    VkDescriptorPoolCreateInfo PoolInfo {};
    PoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    PoolInfo.maxSets = 1;
    PoolInfo.poolSizeCount = 1;
    PoolInfo.pPoolSizes = &PoolSize;

    JE_CORE_ASSERT(vkCreateDescriptorPool(Device, &PoolInfo, nullptr, &PresentationDescriptorPool) == VK_SUCCESS,
                   "Failed to create presentation descriptor pool!");
    GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_POOL, PresentationDescriptorPool, "Presentation.DescriptorPool");

    VkDescriptorSetAllocateInfo AllocateInfo {};
    AllocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    AllocateInfo.descriptorPool = PresentationDescriptorPool;
    AllocateInfo.descriptorSetCount = 1;
    AllocateInfo.pSetLayouts = &PresentationSetLayout;

    const VkResult Result = vkAllocateDescriptorSets(Device, &AllocateInfo, &PresentationDescriptorSet);

    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to allocate presentation descriptor set!");
}

void VulkanContext::UpdatePresentationDescriptor()
{
    if (!m_ViewportRT || PresentationDescriptorSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorImageInfo ImageInfo {};
    ImageInfo.sampler = PresentationSampler;
    ImageInfo.imageView = m_ViewportRT->GetColorImageView();
    ImageInfo.imageLayout = VK_IMAGE_LAYOUT_GENERAL;

    VkWriteDescriptorSet Write {};
    Write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    Write.dstSet = PresentationDescriptorSet;
    Write.dstBinding = 0;
    Write.descriptorCount = 1;
    Write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    Write.pImageInfo = &ImageInfo;

    vkUpdateDescriptorSets(GetDevice()->GetLogicalDevice(), 1, &Write, 0, nullptr);
}

void VulkanContext::DestroyPresentationResources()
{
    const VkDevice Device = GetDevice()->GetLogicalDevice();

    if (PresentationDescriptorPool != VK_NULL_HANDLE)
        vkDestroyDescriptorPool(Device, PresentationDescriptorPool, nullptr);

    if (PresentationSampler != VK_NULL_HANDLE)
        vkDestroySampler(Device, PresentationSampler, nullptr);

    if (PresentationSetLayout != VK_NULL_HANDLE)
        vkDestroyDescriptorSetLayout(Device, PresentationSetLayout, nullptr);

    PresentationDescriptorPool = VK_NULL_HANDLE;
    PresentationDescriptorSet = VK_NULL_HANDLE;
    PresentationSampler = VK_NULL_HANDLE;
    PresentationSetLayout = VK_NULL_HANDLE;
}

VkDescriptorSet VulkanContext::GetShadowDescriptorSet(uint32_t FrameIndex) const
{
    UNUSED(FrameIndex);
    return ShadowMapRT ? ShadowMapRT->GetDescriptorSet() : VK_NULL_HANDLE;
}

VkDescriptorImageInfo VulkanContext::GetShadowMapImageInfo() const
{
    return VkDescriptorImageInfo {
        ShadowMapRT->GetSampler(), ShadowMapRT->GetDepthImageView(), VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
}
} // namespace JuicyEngine
