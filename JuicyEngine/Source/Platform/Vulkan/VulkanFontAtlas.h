#pragma once

#include "Renderer/BmFont.h"
#include "VulkanTexture2D.h"

#include <memory>
#include <string_view>
#include <vulkan/vulkan.h>

namespace JuicyEngine
{
class VulkanContext;

class VulkanFontAtlas
{
public:
    VulkanFontAtlas(VulkanContext& context,
                    std::filesystem::path fntPath,
                    VkDescriptorSetLayout descriptorSetLayout,
                    VkDescriptorPool descriptorPool,
                    std::string_view debugName = "Ui.FontAtlas");
    ~VulkanFontAtlas();

        VulkanFontAtlas(const VulkanFontAtlas&) = delete;
    VulkanFontAtlas& operator=(const VulkanFontAtlas&) = delete;
    VulkanFontAtlas(VulkanFontAtlas&&) = delete;
    VulkanFontAtlas& operator=(VulkanFontAtlas&&) = delete;

    const BmFont& GetFont() const { return m_Font; }
    VkDescriptorSet GetDescriptorSet() const { return m_DescriptorSet; }
    VkSampler GetSampler() const { return m_Sampler; }
    VulkanTexture2D& GetTexture() const { return *m_Texture; }

private:
    void CreateSampler();
    void CreateDescriptorSet(VkDescriptorSetLayout layout, VkDescriptorPool pool);

private:
    VulkanContext& m_Context;
    BmFont m_Font;
    std::unique_ptr<VulkanTexture2D> m_Texture;

    VkSampler m_Sampler = VK_NULL_HANDLE;
    VkDescriptorSet m_DescriptorSet = VK_NULL_HANDLE;
    VkDescriptorPool m_DescriptorPool = VK_NULL_HANDLE;
    std::string m_DebugName;

};
}