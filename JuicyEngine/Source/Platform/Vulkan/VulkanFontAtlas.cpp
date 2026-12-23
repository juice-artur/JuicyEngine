#include "jepch.h"
#include "VulkanFontAtlas.h"

#include "VulkanContext.h"
#include "Core/Assert.h"

namespace JuicyEngine
{
VulkanFontAtlas::VulkanFontAtlas(VulkanContext& context,
                                 std::filesystem::path fntPath,
                                 VkDescriptorSetLayout descriptorSetLayout,
                                 VkDescriptorPool descriptorPool,
                                 std::string_view debugName)
    : m_Context(context)
    , m_Font(std::move(fntPath))
    , m_DescriptorPool(descriptorPool)
    , m_DebugName(debugName)
{
    JE_CORE_ASSERT(descriptorSetLayout != VK_NULL_HANDLE, "Font atlas requires a descriptor set layout!");
    JE_CORE_ASSERT(descriptorPool != VK_NULL_HANDLE, "Font atlas requires a descriptor pool!");

    m_Texture = std::make_unique<VulkanTexture2D>(
        m_Context,
        m_Font.GetPagePath().string(),
        std::string(m_DebugName) + ".Texture");

    CreateSampler();
    CreateDescriptorSet(descriptorSetLayout, descriptorPool);
}

VulkanFontAtlas::~VulkanFontAtlas()
{
    const VkDevice device = m_Context.GetDevice()->GetLogicalDevice();

    if (m_DescriptorSet != VK_NULL_HANDLE && m_DescriptorPool != VK_NULL_HANDLE)
    {
        // vkFreeDescriptorSets(device, m_DescriptorPool, 1, &m_DescriptorSet);
        m_DescriptorSet = VK_NULL_HANDLE;
    }

    if (m_Sampler != VK_NULL_HANDLE)
    {
        vkDestroySampler(device, m_Sampler, nullptr);
        m_Sampler = VK_NULL_HANDLE;
    }

    m_Texture.reset();
}

void VulkanFontAtlas::CreateSampler()
{
    VkSamplerCreateInfo samplerInfo {};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_NEAREST;
    samplerInfo.minFilter = VK_FILTER_NEAREST;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.mipLodBias = 0.0f;
    samplerInfo.anisotropyEnable = VK_FALSE;
    samplerInfo.maxAnisotropy = 1.0f;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 0.0f;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;

    const VkResult result = vkCreateSampler(m_Context.GetDevice()->GetLogicalDevice(), &samplerInfo, nullptr, &m_Sampler);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create font atlas sampler!");

    m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SAMPLER, m_Sampler, std::string(m_DebugName) + ".Sampler");
}

void VulkanFontAtlas::CreateDescriptorSet(VkDescriptorSetLayout layout, VkDescriptorPool pool)
{
    VkDescriptorSetAllocateInfo allocateInfo {};
    allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocateInfo.descriptorPool = pool;
    allocateInfo.descriptorSetCount = 1;
    allocateInfo.pSetLayouts = &layout;

    const VkResult allocResult = vkAllocateDescriptorSets(m_Context.GetDevice()->GetLogicalDevice(), &allocateInfo, &m_DescriptorSet);
    JE_CORE_ASSERT(allocResult == VK_SUCCESS, "Failed to allocate font atlas descriptor set!");

    VkDescriptorImageInfo imageInfo {};
    imageInfo.sampler = m_Sampler;
    imageInfo.imageView = m_Texture->GetImage()->GetImageView();
    imageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkWriteDescriptorSet write {};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = m_DescriptorSet;
    write.dstBinding = 0;
    write.dstArrayElement = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = &imageInfo;

    vkUpdateDescriptorSets(m_Context.GetDevice()->GetLogicalDevice(), 1, &write, 0, nullptr);

    m_Context.GetDevice()->GetDebug().SetObjectName(
        VK_OBJECT_TYPE_DESCRIPTOR_SET, m_DescriptorSet, std::string(m_DebugName) + ".DescriptorSet");
}
}