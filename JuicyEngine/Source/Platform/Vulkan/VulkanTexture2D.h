#pragma once

#include "VulkanBuffer.h"
#include "VulkanImage.h"
#include "Renderer/RenderResource.h"
#include "vulkan/vulkan.h"
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace JuicyEngine
{
class VulkanContext;

class VulkanTexture2D
{
public:
    VulkanTexture2D(VulkanContext& Context, const std::string& Path, std::string_view DebugName = {});
    VulkanTexture2D(VulkanContext& Context, const TextureFileDesc& Desc);
    VulkanTexture2D(VulkanContext& Context, const void* Pixels, int32_t Width, int32_t Height, std::string_view DebugName = {});
    VulkanTexture2D(VulkanContext& Context, const TextureDesc& Desc, const void* Pixels);
    ~VulkanTexture2D();

    static std::unique_ptr<VulkanTexture2D> TryLoad(VulkanContext& Context,
                                                    const std::filesystem::path& Path,
                                                    std::string_view DebugName = {});

    VkSampler& GetSampler();
    VulkanImage* GetImage();

    VulkanTexture2D(const VulkanTexture2D&) = delete;
    VulkanTexture2D& operator=(const VulkanTexture2D&) = delete;
    VulkanTexture2D(VulkanTexture2D&&) = delete;
    VulkanTexture2D& operator=(VulkanTexture2D&&) = delete;

protected:
    void CreateTextureSampler();
    void UploadData(VkBuffer Buffer);

private:
    void InitFromPixels(const void* Pixels, int32_t Width, int32_t InHeight, std::string_view DebugName = {});

private:
    VulkanContext& m_Context;
    int32_t Width;
    int32_t Height;
    std::unique_ptr<VulkanImage> Image;
    VkSampler TextureSampler;
    std::string m_DebugName;
};
} // namespace JuicyEngine
