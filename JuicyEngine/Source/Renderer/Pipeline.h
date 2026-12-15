#pragma once

#include <vulkan/vulkan.h>
#include <string>
#include <vector>

namespace JuicyEngine
{
struct PipelineCreateInfo
{
    VkRenderPass RenderPass = VK_NULL_HANDLE;
    std::vector<VkPipelineShaderStageCreateInfo> VulkanShaderModules;
    uint32_t ColorAttachmentCount = 1;
    std::vector<VkPushConstantRange> PushConstantRanges;
    VkDescriptorSetLayout DescriptorSetLayout = VK_NULL_HANDLE;
    std::string DebugName;
};
} // namespace JuicyEngine
