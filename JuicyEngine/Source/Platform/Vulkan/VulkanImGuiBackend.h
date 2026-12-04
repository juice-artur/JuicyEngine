#pragma once

#include "ImGui/ImGuiBackend.h"
#include "vulkan/vulkan.h"

namespace JuicyEngine
{
class Window;
class VulkanContext;

class VulkanImGuiBackend final : public ImGuiBackend
{
public:
    VulkanImGuiBackend(Window& Window, VulkanContext& Context);
    ~VulkanImGuiBackend() override;

    void Init() override;
    void NewFrame() override;
    void Shutdown() override;

private:
    Window& m_Window;
    VulkanContext& m_Context;
    VkDescriptorPool m_DescriptorPool = VK_NULL_HANDLE;
};

} // namespace JuicyEngine
