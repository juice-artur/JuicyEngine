#pragma once

#include "Renderer/Pipeline.h"
#include <vulkan/vulkan.h>

namespace JuicyEngine
{
class VulkanContext;

class VulkanPipeline
{
public:
    explicit VulkanPipeline(VulkanContext& Context) : m_Context(Context) {}

    void Create(const GraphicsPipelineDesc& Desc, VkRenderPass RenderPass, VkDescriptorSetLayout DescriptorSetLayout);

    void Shutdown();

    void Bind(VkCommandBuffer CommandBuffer);

    VkDescriptorSetLayout& GetDescriptorSetLayout();

    VkPipelineLayout& GetPipelineLayout();

private:
    static VkShaderStageFlagBits ToVkStage(ShaderStage Stage);

    VulkanContext& m_Context;
    VkPipelineLayout PipelineLayout = VK_NULL_HANDLE;
    VkPipeline Pipeline = VK_NULL_HANDLE;
    VkDescriptorSetLayout DescriptorSetLayoutHandle = VK_NULL_HANDLE;
};
} // namespace JuicyEngine
