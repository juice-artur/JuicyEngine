#include "jepch.h"
#include "VulkanRenderTarget.h"
#include "VulkanContext.h"
#include "VulkanUtils.h"
#include "Core/Assert.h"

#include <imgui.h>
#include <backends/imgui_impl_vulkan.h>

namespace JuicyEngine
{

VulkanRenderTarget::VulkanRenderTarget(VulkanContext& Context, const CreateInfo& Info)
    : m_Context(Context), Width(Info.Width), Height(Info.Height), 
    ColorFormat(Info.ColorFormat),
    ObjectIDFormat(Info.ObjectIDFormat), 
    DepthFormat(Info.DepthFormat),
    ImGuiLayout(Info.ImGuiLayout), ShadowSampler(Info.ShadowSampler),
    DepthFinalLayout(Info.DepthFinalLayout), m_DebugName(Info.DebugName)
{
    CreateRenderPass();

    if (ColorFormat != VK_FORMAT_UNDEFINED)
    {
        ColorImage = std::make_unique<VulkanImage>(m_Context, Width,
                                                   Height,
                                                   ColorFormat,
                                                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                                       Info.ExtraColorUsage,
                                                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                   m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Color"));
        ColorImage->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_UNDEFINED, Info.ImGuiLayout);
    }

     if (ObjectIDFormat != VK_FORMAT_UNDEFINED)
     {
        ObjectIDImage = std::make_unique<VulkanImage>(m_Context,
                                                        Width,
                                                        Height,
                                                        ObjectIDFormat,
                                                        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | 
                                                        VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                        m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".ObjectID"));

        ObjectIDImage->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
     }

    if (DepthFormat != VK_FORMAT_UNDEFINED)
    {
        VkImageUsageFlags DepthUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | Info.ExtraDepthUsage;
        if (ShadowSampler)
            DepthUsage |= VK_IMAGE_USAGE_SAMPLED_BIT;

        DepthImage = std::make_unique<VulkanImage>(m_Context, Width, Height, DepthFormat, DepthUsage,
                                                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                   m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Depth"));
    }

    CreateSampler();

    std::vector<VkImageView> Attachments;
    if (ColorImage)
        Attachments.push_back(ColorImage->GetImageView());
    if (ObjectIDImage)
        Attachments.push_back(ObjectIDImage->GetImageView());
    if (DepthImage)
        Attachments.push_back(DepthImage->GetImageView());

    Framebuffer = std::make_unique<VulkanFramebuffer>(m_Context, RenderPass, VkExtent2D {Width, Height}, Attachments,
                                                      m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Framebuffer"));

    if (Info.CreateImGuiDescriptor)
    {
        HasImGuiDescriptor = true;
        CreateDescriptor();
    }
}

VulkanRenderTarget::~VulkanRenderTarget()
{
    Destroy();
}

VulkanRenderTarget::VulkanRenderTarget(VulkanRenderTarget&& Other) noexcept
    : m_Context(Other.m_Context), Width(Other.Width), Height(Other.Height), 
    ColorFormat(Other.ColorFormat),
    ObjectIDFormat(Other.ObjectIDFormat), 
    DepthFormat(Other.DepthFormat),
    ImGuiLayout(Other.ImGuiLayout), ShadowSampler(Other.ShadowSampler), DepthFinalLayout(Other.DepthFinalLayout),
    m_DebugName(std::move(Other.m_DebugName)),
    RenderPass(Other.RenderPass),
    ColorImage(std::move(Other.ColorImage)),
    ObjectIDImage(std::move(Other.ObjectIDImage)), 
    DepthImage(std::move(Other.DepthImage)),
    Framebuffer(std::move(Other.Framebuffer)), Sampler(Other.Sampler), DescriptorSet(Other.DescriptorSet),
    HasImGuiDescriptor(Other.HasImGuiDescriptor)
{
    Other.RenderPass = VK_NULL_HANDLE;
    Other.Sampler = VK_NULL_HANDLE;
    Other.DescriptorSet = VK_NULL_HANDLE;
    Other.HasImGuiDescriptor = false;
}

VulkanRenderTarget& VulkanRenderTarget::operator=(VulkanRenderTarget&& Other) noexcept
{
    if (this != &Other)
    {
        Destroy();

        Width = Other.Width;
        Height = Other.Height;
        ColorFormat = Other.ColorFormat;
        ObjectIDFormat = Other.ObjectIDFormat;
        DepthFormat = Other.DepthFormat;
        ImGuiLayout = Other.ImGuiLayout;
        ShadowSampler = Other.ShadowSampler;
        RenderPass = Other.RenderPass;
        ColorImage = std::move(Other.ColorImage);
        ObjectIDImage = std::move(Other.ObjectIDImage);
        DepthImage = std::move(Other.DepthImage);
        Framebuffer = std::move(Other.Framebuffer);
        Sampler = Other.Sampler;
        DescriptorSet = Other.DescriptorSet;
        HasImGuiDescriptor = Other.HasImGuiDescriptor;
        DepthFinalLayout = Other.DepthFinalLayout;
        m_DebugName = std::move(Other.m_DebugName);

        Other.RenderPass = VK_NULL_HANDLE;
        Other.Sampler = VK_NULL_HANDLE;
        Other.DescriptorSet = VK_NULL_HANDLE;
        Other.HasImGuiDescriptor = false;
    }
    return *this;
}

void VulkanRenderTarget::Resize(uint32_t InWidth, uint32_t InHeight)
{
    if (InHeight == 0 || InWidth == 0)
        return;
    if (Width == InWidth && Height == InHeight)
        return;

    vkDeviceWaitIdle(m_Context.GetDevice()->GetLogicalDevice());

    const bool HadDescriptor = HasImGuiDescriptor;
    Destroy();
    Width = InWidth;
    Height = InHeight;

    CreateRenderPass();

    if (ColorFormat != VK_FORMAT_UNDEFINED)
    {
        ColorImage = std::make_unique<VulkanImage>(
            m_Context, Width, Height, ColorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Color"));
        ColorImage->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_UNDEFINED, ImGuiLayout);
    }

    if (ObjectIDFormat != VK_FORMAT_UNDEFINED)
    {
        ObjectIDImage = std::make_unique<VulkanImage>(m_Context,
                                                      Width,
                                                      Height,
                                                      ObjectIDFormat,
                                                      VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                      m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".ObjectID"));
        ObjectIDImage->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    }

    if (DepthFormat != VK_FORMAT_UNDEFINED)
    {
        VkImageUsageFlags DepthUsage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        if (ShadowSampler)
            DepthUsage |= VK_IMAGE_USAGE_SAMPLED_BIT;

        DepthImage = std::make_unique<VulkanImage>(m_Context, Width, Height, DepthFormat, DepthUsage,
                                                   VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                   m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Depth"));
    }

    CreateSampler();

    std::vector<VkImageView> Attachments;
    if (ColorImage)
        Attachments.push_back(ColorImage->GetImageView());
    if (ObjectIDImage)
        Attachments.push_back(ObjectIDImage->GetImageView());
    if (DepthImage)
        Attachments.push_back(DepthImage->GetImageView());

    Framebuffer = std::make_unique<VulkanFramebuffer>(m_Context, RenderPass, VkExtent2D {Width, Height}, Attachments,
                                                      m_DebugName.empty() ? std::string_view {} : std::string_view(m_DebugName + ".Framebuffer"));

    if (HadDescriptor)
    {
        HasImGuiDescriptor = true;
        CreateDescriptor();
    }
}

VkFramebuffer VulkanRenderTarget::GetFramebuffer() const
{
    return Framebuffer ? Framebuffer->GetFramebuffer() : VK_NULL_HANDLE;
}

VkImageView VulkanRenderTarget::GetColorImageView() const
{
    return ColorImage ? ColorImage->GetImageView() : VK_NULL_HANDLE;
}

VkImageView VulkanRenderTarget::GetDepthImageView() const
{
    return DepthImage ? DepthImage->GetImageView() : VK_NULL_HANDLE;
}

void VulkanRenderTarget::CreateRenderPass()
{
    auto Device = m_Context.GetDevice()->GetLogicalDevice();

    std::vector<VkAttachmentDescription> Attachments;
    std::vector<VkAttachmentReference> ColorRefs;
    VkAttachmentReference DepthRef {};

    if (ColorFormat != VK_FORMAT_UNDEFINED)
    {
        VkAttachmentDescription ColorAttachment {};
        ColorAttachment.format = ColorFormat;
        ColorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        ColorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ColorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ColorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        ColorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        ColorAttachment.initialLayout = ImGuiLayout;
        ColorAttachment.finalLayout = ImGuiLayout;
        Attachments.push_back(ColorAttachment);

        VkAttachmentReference ColorRef {};
        ColorRef.attachment = 0;
        ColorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ColorRefs.push_back(ColorRef);
    }

     if (ObjectIDFormat != VK_FORMAT_UNDEFINED)
     {
        VkAttachmentDescription ObjectIDAttachment {};
        ObjectIDAttachment.format = ObjectIDFormat;
        ObjectIDAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        ObjectIDAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ObjectIDAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ObjectIDAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        ObjectIDAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        ObjectIDAttachment.initialLayout = VK_IMAGE_LAYOUT_GENERAL;
        ObjectIDAttachment.finalLayout = VK_IMAGE_LAYOUT_GENERAL;
        Attachments.push_back(ObjectIDAttachment);
 
        VkAttachmentReference ObjectIDRef {};
        ObjectIDRef.attachment = static_cast<uint32_t>(Attachments.size()) - 1;
        ObjectIDRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ColorRefs.push_back(ObjectIDRef);
     }

    if (DepthFormat != VK_FORMAT_UNDEFINED)
    {
        VkAttachmentDescription DepthAttachment {};
        DepthAttachment.format = DepthFormat;
        DepthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
        DepthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        DepthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        DepthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        DepthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        DepthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        DepthAttachment.finalLayout = DepthFinalLayout;
        Attachments.push_back(DepthAttachment);

        DepthRef.attachment = static_cast<uint32_t>(ColorRefs.size());
        DepthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    }

    VkSubpassDescription Subpass {};
    Subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    Subpass.colorAttachmentCount = static_cast<uint32_t>(ColorRefs.size());
    Subpass.pColorAttachments = ColorRefs.data();
    if (DepthFormat != VK_FORMAT_UNDEFINED)
        Subpass.pDepthStencilAttachment = &DepthRef;

    VkSubpassDependency Dependency {};
    Dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    Dependency.dstSubpass = 0;
    Dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    Dependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    Dependency.dstStageMask =
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    Dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo RenderPassInfo {};
    RenderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    RenderPassInfo.attachmentCount = static_cast<uint32_t>(Attachments.size());
    RenderPassInfo.pAttachments = Attachments.data();
    RenderPassInfo.subpassCount = 1;
    RenderPassInfo.pSubpasses = &Subpass;
    RenderPassInfo.dependencyCount = 1;
    RenderPassInfo.pDependencies = &Dependency;

    auto Result = vkCreateRenderPass(Device, &RenderPassInfo, nullptr, &RenderPass);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create render target render pass!")

    if (!m_DebugName.empty())
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_RENDER_PASS, RenderPass, m_DebugName + ".RenderPass");
}

void VulkanRenderTarget::CreateSampler()
{
    auto Device = m_Context.GetDevice()->GetLogicalDevice();

    VkSamplerCreateInfo SamplerInfo {};
    SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    SamplerInfo.magFilter = VK_FILTER_LINEAR;
    SamplerInfo.minFilter = VK_FILTER_LINEAR;
    SamplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    SamplerInfo.anisotropyEnable = VK_FALSE;
    SamplerInfo.maxAnisotropy = 1.0f;
    SamplerInfo.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    SamplerInfo.unnormalizedCoordinates = VK_FALSE;
    SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    if (ShadowSampler)
    {
        SamplerInfo.compareEnable = VK_TRUE;
        SamplerInfo.compareOp = VK_COMPARE_OP_LESS;
    }

    auto Result = vkCreateSampler(Device, &SamplerInfo, nullptr, &Sampler);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create render target sampler!")

    if (!m_DebugName.empty())
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SAMPLER, Sampler, m_DebugName + ".Sampler");
}

void VulkanRenderTarget::CreateDescriptor()
{
    if (!ColorImage)
        return;

    DescriptorSet = ImGui_ImplVulkan_AddTexture(Sampler, ColorImage->GetImageView(), ImGuiLayout);
    JE_CORE_ASSERT(DescriptorSet != VK_NULL_HANDLE, "Failed to create render target ImGui descriptor!");
}

void VulkanRenderTarget::Destroy()
{
    if (HasImGuiDescriptor && DescriptorSet != VK_NULL_HANDLE)
    {
        if (ImGui::GetCurrentContext() != nullptr)
            ImGui_ImplVulkan_RemoveTexture(DescriptorSet);
        DescriptorSet = VK_NULL_HANDLE;
        HasImGuiDescriptor = false;
    }

    Framebuffer.reset();
    ColorImage.reset();
    ObjectIDImage.reset();
    DepthImage.reset();

    if (Sampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(m_Context.GetDevice()->GetLogicalDevice(), Sampler, nullptr);
        Sampler = VK_NULL_HANDLE;
    }

    if (RenderPass != VK_NULL_HANDLE)
    {
        vkDestroyRenderPass(m_Context.GetDevice()->GetLogicalDevice(), RenderPass, nullptr);
        RenderPass = VK_NULL_HANDLE;
    }
}

} // namespace JuicyEngine
