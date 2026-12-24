#pragma once

#include "Renderer/MeshLibrary.h"
#include "Renderer/RenderResource.h"
#include "VulkanMesh.h"


namespace JuicyEngine
{
class VulkanContext;

class VulkanMeshLibrary final : public MeshLibrary
{
public:
    explicit VulkanMeshLibrary(VulkanContext& context);

    void Init(VkDescriptorPool pool,
              VkDescriptorSetLayout sceneLayout,
              VkDescriptorSetLayout shadowLayout,
              uint32_t framesInFlight);

    void Shutdown();
    
    // MeshLibrary - BEGIN
    MeshHandle ImportMesh(const std::filesystem::path& path) override;
    MeshHandle DuplicateMesh(MeshHandle handle) override;
    bool RemoveMesh(MeshHandle handle) override;
    void ClearMeshes() override;
    std::size_t GetMeshCount() const override;
    bool IsMeshValid(MeshHandle handle) const override;
    std::string GetMeshName(MeshHandle handle) const override;
    glm::mat4 GetMeshTransform(MeshHandle handle) const override;
    void SetMeshTransform(MeshHandle handle, const glm::mat4& transform) override;
    // MeshLibrary - END

    VulkanMesh* TryGetRenderMesh(MeshHandle handle);
    std::size_t SlotCount() const { return m_Meshes.size(); }

    uint32_t GetMaxMeshesCount() const
    {
        return MAX_MESHES;
    }

private:
    VulkanContext& m_Context; 
    VkDescriptorPool m_Pool = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_SceneLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout m_ShadowLayout = VK_NULL_HANDLE;
    uint32_t m_FramesInFlight = 0;
    std::vector<std::unique_ptr<VulkanMesh>> m_Meshes;
    static constexpr uint32_t MAX_MESHES = MaxMeshPickingIDs;
};

} //JuicyEngine