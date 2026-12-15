#include "VulkanUtils.h"

#include "VulkanContext.h"
#include "Core/Assert.h"
#include <string>

namespace JuicyEngine::RHI::Vulkan
{
uint32_t VulkanUtils::FindMemoryType(VulkanContext& Context, uint32_t TypeFilter, VkMemoryPropertyFlags Properties)
{
    VkPhysicalDeviceMemoryProperties MemProperties;
    vkGetPhysicalDeviceMemoryProperties(Context.GetDevice()->GetPhysicalDevice(), &MemProperties);

    for (uint32_t i = 0; i < MemProperties.memoryTypeCount; i++)
    {
        if ((TypeFilter & (1 << i)) && (MemProperties.memoryTypes[i].propertyFlags & Properties) == Properties)
        {
            return i;
        }
    }

    JE_CORE_ASSERT(false, "Failed to find suitable memory type!")
    return 0;
}

VkCommandBuffer VulkanUtils::BeginSingleTimeCommands(VulkanContext& Context)
{
    VkCommandBufferAllocateInfo CmdBufAllocInfo = {};
    CmdBufAllocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    CmdBufAllocInfo.commandPool = Context.GetCommandPool();
    CmdBufAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    CmdBufAllocInfo.commandBufferCount = 1;

    VkCommandBuffer VkCommandBuffer;
    auto AllocResult =
        vkAllocateCommandBuffers(Context.GetDevice()->GetLogicalDevice(), &CmdBufAllocInfo, &VkCommandBuffer);
    JE_CORE_ASSERT(AllocResult == VK_SUCCESS, "Failed to allocate command buffers!")

    VkCommandBufferBeginInfo CmdBufBeginInfo = {};
    CmdBufBeginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    CmdBufBeginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    auto BeginResult = vkBeginCommandBuffer(VkCommandBuffer, &CmdBufBeginInfo);
    JE_CORE_ASSERT(BeginResult == VK_SUCCESS, "Failed to begin command buffer!")

    return VkCommandBuffer;
}

void VulkanUtils::EndSingleTimeCommands(VulkanContext& Context, VkCommandBuffer VkCommandBuffer)
{
    vkEndCommandBuffer(VkCommandBuffer);

    VkSubmitInfo SubmitInfo = {};
    SubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    SubmitInfo.commandBufferCount = 1;
    SubmitInfo.pCommandBuffers = &VkCommandBuffer;

    const VkResult SubmitResult =
        vkQueueSubmit(Context.GetDevice()->GetGraphicsQueue(), 1, &SubmitInfo, VK_NULL_HANDLE);
    JE_CORE_ASSERT(SubmitResult == VK_SUCCESS, "Failed to submit copy command buffer")

    vkQueueWaitIdle(Context.GetDevice()->GetGraphicsQueue());

    vkFreeCommandBuffers(Context.GetDevice()->GetLogicalDevice(), Context.GetCommandPool(), 1, &VkCommandBuffer);
}
void VulkanUtils::CreateBuffer(VulkanContext& Context,
                               VkDeviceSize Size,
                               VkBufferUsageFlags Usage,
                               VkMemoryPropertyFlags Properties,
                               VkBuffer& InBuffer,
                               VkDeviceMemory& InBufferMemory,
                               std::string_view DebugName)
{
    VkBufferCreateInfo BufferInfo = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                     .pNext = nullptr,
                                     .flags = 0,
                                     .size = Size,
                                     .usage = Usage,
                                     .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                     .queueFamilyIndexCount = 0,
                                     .pQueueFamilyIndices = nullptr};

    const auto Result = vkCreateBuffer(Context.GetDevice()->GetLogicalDevice(), &BufferInfo, nullptr, &InBuffer);

    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create Vulkan buffer!")

    if (!DebugName.empty())
    {
        const auto& Debug = Context.GetDevice()->GetDebug();
        Debug.SetObjectName(VK_OBJECT_TYPE_BUFFER, InBuffer, DebugName);
    }

    VkMemoryRequirements MemRequirements;

    vkGetBufferMemoryRequirements(Context.GetDevice()->GetLogicalDevice(), InBuffer, &MemRequirements);

    VkMemoryAllocateInfo AllocInfo = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .pNext = nullptr,
        .allocationSize = MemRequirements.size,
        .memoryTypeIndex = RHI::Vulkan::VulkanUtils::FindMemoryType(Context, MemRequirements.memoryTypeBits, Properties)};

    const auto AllocResult =
        vkAllocateMemory(Context.GetDevice()->GetLogicalDevice(), &AllocInfo, nullptr, &InBufferMemory);

    JE_CORE_ASSERT(AllocResult == VK_SUCCESS, "Failed to allocate vertex buffer memory")

    if (!DebugName.empty())
    {
        const auto& Debug = Context.GetDevice()->GetDebug();
        Debug.SetObjectName(VK_OBJECT_TYPE_DEVICE_MEMORY, InBufferMemory, std::string(DebugName) + ".Memory");
    }

    vkBindBufferMemory(Context.GetDevice()->GetLogicalDevice(), InBuffer, InBufferMemory, 0);
}
} // namespace JuicyEngine::RHI::Vulkan
