#include "VulkanCommandBuffer.h"

#include "VulkanContext.h"
#include "VulkanDevice.h"
#include "Core/Assert.h"

namespace JuicyEngine
{
void VulkanRenderCommandBuffer::Init(VulkanDevice& Device, VkCommandPool InCommandPool, std::string_view DebugName)
{
    m_Debug = &Device.GetDebug();

    VkCommandBufferAllocateInfo AllocInfo {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                           .pNext = VK_NULL_HANDLE,
                                           .commandPool = InCommandPool,
                                           .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                           .commandBufferCount = 1};

    auto Result = vkAllocateCommandBuffers(Device.GetLogicalDevice(), &AllocInfo, &CommandBuffer);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to allocate command buffers!")
    CommandPool = InCommandPool;

    if (!DebugName.empty())
        m_Debug->SetObjectName(VK_OBJECT_TYPE_COMMAND_BUFFER, CommandBuffer, DebugName);
}

void VulkanRenderCommandBuffer::Begin()
{
    VkCommandBufferBeginInfo cmdBufBeginInfo = {};
    cmdBufBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    cmdBufBeginInfo.flags = 0;

    auto Result = vkBeginCommandBuffer(CommandBuffer, &cmdBufBeginInfo);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to begin recording command buffer!")
}

void VulkanRenderCommandBuffer::End()
{
    auto Result = vkEndCommandBuffer(CommandBuffer);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to End recording command buffer!")
}

void VulkanRenderCommandBuffer::Reset()
{
    vkResetCommandBuffer(CommandBuffer, 0);
}

VkCommandBuffer& VulkanRenderCommandBuffer::GetCommandBuffer()
{
    return CommandBuffer;
}

void VulkanRenderCommandBuffer::BeginDebugLabel(std::string_view Name, DebugColor Color)
{
    if (m_Debug)
        m_Debug->BeginLabel(CommandBuffer, Name, Color);
}

void VulkanRenderCommandBuffer::EndDebugLabel()
{
    if (m_Debug)
        m_Debug->EndLabel(CommandBuffer);
}

void VulkanRenderCommandBuffer::InsertDebugLabel(std::string_view Name, DebugColor Color)
{
    if (m_Debug)
        m_Debug->InsertLabel(CommandBuffer, Name, Color);
}
} // namespace JuicyEngine