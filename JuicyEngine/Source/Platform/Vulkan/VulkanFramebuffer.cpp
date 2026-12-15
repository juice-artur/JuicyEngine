#include "VulkanFramebuffer.h"
#include "VulkanContext.h"
#include "Core/Assert.h"

namespace JuicyEngine
{

VulkanFramebuffer::VulkanFramebuffer(VulkanContext& Context,
                                     VkRenderPass RenderPass,
                                     VkExtent2D Extent,
                                     const std::vector<VkImageView>& Attachments,
                                     std::string_view DebugName)
    : m_Context(Context), Extent(Extent)
{
    auto Device = m_Context.GetDevice()->GetLogicalDevice();

    VkFramebufferCreateInfo info {};
    info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    info.renderPass = RenderPass;
    info.attachmentCount = static_cast<uint32_t>(Attachments.size());
    info.pAttachments = Attachments.data();
    info.width = Extent.width;
    info.height = Extent.height;
    info.layers = 1;

    VkResult Result = vkCreateFramebuffer(Device, &info, nullptr, &Framebuffer);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create framebuffer!")

    if (!DebugName.empty())
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_FRAMEBUFFER, Framebuffer, DebugName);
}

VulkanFramebuffer::~VulkanFramebuffer()
{
    if (Framebuffer != VK_NULL_HANDLE)
    {
        vkDestroyFramebuffer(m_Context.GetDevice()->GetLogicalDevice(), Framebuffer, nullptr);
    }
}

VulkanFramebuffer::VulkanFramebuffer(VulkanFramebuffer&& Other) noexcept
    : m_Context(Other.m_Context), Framebuffer(Other.Framebuffer), Extent(Other.Extent)
{
    Other.Framebuffer = VK_NULL_HANDLE;
}

VulkanFramebuffer& VulkanFramebuffer::operator=(VulkanFramebuffer&& Other) noexcept
{
    if (this != &Other)
    {
        if (Framebuffer != VK_NULL_HANDLE)
        {
            vkDestroyFramebuffer(m_Context.GetDevice()->GetLogicalDevice(), Framebuffer, nullptr);
        }
        Framebuffer = Other.Framebuffer;
        Extent = Other.Extent;
        Other.Framebuffer = VK_NULL_HANDLE;
    }

    return *this;
}

} // namespace JuicyEngine
