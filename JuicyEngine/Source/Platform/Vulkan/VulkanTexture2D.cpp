#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "VulkanTexture2D.h"
#include "VulkanContext.h"
#include "VulkanUtils.h"
#include "Core/Assert.h"

#include <stb_image.h>

namespace JuicyEngine
{
VulkanTexture2D::VulkanTexture2D(VulkanContext& Context, const std::string& Path, std::string_view DebugName)
    : m_Context(Context), m_DebugName(DebugName.empty() ? Path : std::string(DebugName))
{
    int TexChannels = 0;
    stbi_uc* Pixels = stbi_load(Path.c_str(), &Width, &Height, &TexChannels, STBI_rgb_alpha);
    JE_CORE_ASSERT(Pixels, "Failed to load texture image!")

    InitFromPixels(Pixels, Width, Height, m_DebugName);
    stbi_image_free(Pixels);
}

VulkanTexture2D::VulkanTexture2D(VulkanContext& Context, const TextureFileDesc& Desc)
    : VulkanTexture2D(Context, Desc.Path, Desc.DebugName.empty() ? std::string_view(Desc.Path) : std::string_view(Desc.DebugName))
{
}

VulkanTexture2D::VulkanTexture2D(VulkanContext& Context, const void* Pixels, int32_t InWidth, int32_t InHeight, std::string_view DebugName)
    : m_Context(Context), m_DebugName(DebugName)
{
    InitFromPixels(Pixels, InWidth, InHeight, m_DebugName);
}

VulkanTexture2D::VulkanTexture2D(VulkanContext& Context, const TextureDesc& Desc, const void* Pixels)
    : VulkanTexture2D(Context, Pixels, static_cast<int32_t>(Desc.Width), static_cast<int32_t>(Desc.Height), Desc.DebugName)
{
}

VulkanTexture2D::~VulkanTexture2D()
{
    vkDestroySampler(m_Context.GetDevice()->GetLogicalDevice(), TextureSampler, nullptr);
}

std::unique_ptr<VulkanTexture2D> VulkanTexture2D::TryLoad(VulkanContext& Context,
                                                          const std::filesystem::path& Path,
                                                          std::string_view DebugName)
{
    int TexChannels = 0;
    int LoadWidth = 0;
    int LoadHeight = 0;
    stbi_uc* Pixels = stbi_load(Path.string().c_str(), &LoadWidth, &LoadHeight, &TexChannels, STBI_rgb_alpha);
    if (!Pixels)
        return nullptr;

    auto Texture = std::make_unique<VulkanTexture2D>(
        Context, Pixels, LoadWidth, LoadHeight,
        DebugName.empty() ? std::string_view(Path.string()) : DebugName);
    stbi_image_free(Pixels);
    return Texture;
}

void VulkanTexture2D::CreateTextureSampler()
{
    VkPhysicalDeviceProperties Properties {};
    vkGetPhysicalDeviceProperties(m_Context.GetDevice()->GetPhysicalDevice(), &Properties);

    VkSamplerCreateInfo SamplerInfo {};
    SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    SamplerInfo.magFilter = VK_FILTER_LINEAR;
    SamplerInfo.minFilter = VK_FILTER_LINEAR;
    SamplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    SamplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    SamplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    SamplerInfo.anisotropyEnable = VK_TRUE;
    SamplerInfo.maxAnisotropy = Properties.limits.maxSamplerAnisotropy;
    SamplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    SamplerInfo.unnormalizedCoordinates = VK_FALSE;
    SamplerInfo.compareEnable = VK_FALSE;
    SamplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    auto Result = vkCreateSampler(m_Context.GetDevice()->GetLogicalDevice(), &SamplerInfo, nullptr, &TextureSampler);
    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create texture sampler!")

    if (!m_DebugName.empty())
    {
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_SAMPLER, TextureSampler, m_DebugName + ".Sampler");
    }
}

void VulkanTexture2D::UploadData(VkBuffer Buffer)
{
    VkCommandBuffer CommandBuffer = RHI::Vulkan::VulkanUtils::BeginSingleTimeCommands(m_Context);

    VkBufferImageCopy Region {};
    Region.bufferOffset = 0;
    Region.bufferRowLength = 0;
    Region.bufferImageHeight = 0;
    Region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    Region.imageSubresource.mipLevel = 0;
    Region.imageSubresource.baseArrayLayer = 0;
    Region.imageSubresource.layerCount = 1;
    Region.imageOffset = {0, 0, 0};
    Region.imageExtent = {.width = (uint32_t) Width, .height = (uint32_t) Height, .depth = 1};

    vkCmdCopyBufferToImage(CommandBuffer, Buffer, Image->GetImage(), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);

    RHI::Vulkan::VulkanUtils::EndSingleTimeCommands(m_Context, CommandBuffer);
}

void VulkanTexture2D::InitFromPixels(const void* Pixels, int32_t InWidth, int32_t InHeight, std::string_view DebugName)
{
    Width = InWidth;
    Height = InHeight;
    JE_CORE_ASSERT(Pixels && Width > 0 && Height > 0, "Invalid texture data!")

    const int32_t ImageSize = Width * Height * 4;

    VkBuffer StagingBuffer;
    VkDeviceMemory StagingBufferMemory;
    RHI::Vulkan::VulkanUtils::CreateBuffer(m_Context,
                                            ImageSize,
                                            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                            StagingBuffer,
                                            StagingBufferMemory,
                                            DebugName.empty() ? std::string_view {} : std::string(DebugName) + ".Staging");

    void* Data = nullptr;
    vkMapMemory(m_Context.GetDevice()->GetLogicalDevice(), StagingBufferMemory, 0, ImageSize, 0, &Data);
    memcpy(Data, Pixels, static_cast<size_t>(ImageSize));
    vkUnmapMemory(m_Context.GetDevice()->GetLogicalDevice(), StagingBufferMemory);

    Image.reset(new VulkanImage(m_Context,
                                Width,
                                Height,
                                VK_FORMAT_R8G8B8A8_SRGB,
                                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                DebugName));

    Image->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    UploadData(StagingBuffer);
    Image->TransitionLayoutImmediate(VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    vkDestroyBuffer(m_Context.GetDevice()->GetLogicalDevice(), StagingBuffer, nullptr);
    vkFreeMemory(m_Context.GetDevice()->GetLogicalDevice(), StagingBufferMemory, nullptr);
    CreateTextureSampler();
}

VkSampler& VulkanTexture2D::GetSampler()
{
    return TextureSampler;
}

VulkanImage* VulkanTexture2D::GetImage()
{
    return Image.get();
}
} // namespace JuicyEngine
