#pragma once

#include "Renderer/GpuDebug.h"
#include "vulkan/vulkan.h"
#include <string_view>

namespace JuicyEngine
{
class VulkanDebug;
class VulkanDevice;

class VulkanRenderCommandBuffer : public GpuDebugCommands
{
public:
    void Init(VulkanDevice& Device, VkCommandPool CommandPool, std::string_view DebugName = {});

    void Begin();

    void End();

    void Reset();

    VkCommandBuffer& GetCommandBuffer();

    void BeginDebugLabel(std::string_view Name, DebugColor Color = {}) override;
    void EndDebugLabel() override;
    void InsertDebugLabel(std::string_view Name, DebugColor Color = {}) override;

private:
    VkCommandBuffer CommandBuffer = VK_NULL_HANDLE;
    VkCommandPool CommandPool = VK_NULL_HANDLE;
    const VulkanDebug* m_Debug = nullptr;
};

} // namespace JuicyEngine