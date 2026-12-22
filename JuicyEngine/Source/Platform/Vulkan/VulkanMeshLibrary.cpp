#include "VulkanMeshLibrary.h"
#include "Renderer/GLTFMeshLoader.h"
#include "VulkanContext.h"

namespace JuicyEngine
{
VulkanMeshLibrary::VulkanMeshLibrary(VulkanContext& context) : m_Context(context) {}


void VulkanMeshLibrary::Init(VkDescriptorPool pool,
          VkDescriptorSetLayout sceneLayout,
          VkDescriptorSetLayout shadowLayout,
          uint32_t framesInFlight)
{
    m_Pool = pool;
    m_SceneLayout = sceneLayout;
    m_ShadowLayout = shadowLayout;
    m_FramesInFlight = framesInFlight;
}

VulkanMeshLibrary::MeshHandle VulkanMeshLibrary::ImportMesh(const std::filesystem::path& Path)
{
    if (GetMeshCount() >= MAX_MESHES)
    {
        JE_CORE_WARN("Cannot load mesh '{0}': scene limit of {1} meshes reached", Path.string(), MAX_MESHES);
        return InvalidMesh;
    }

    auto Data = GLTFMeshLoader::Load(Path);
    if (!Data)
        return InvalidMesh;

    auto Mesh = std::make_unique<VulkanMesh>(
        m_Context, *Data, m_Pool, m_SceneLayout, m_ShadowLayout, m_FramesInFlight);
    if (!Mesh->IsValid())
        return InvalidMesh;

    std::size_t Handle = m_Meshes.size();
    for (std::size_t i = 0; i < m_Meshes.size(); ++i)
    {
        if (m_Meshes[i] == nullptr)
        {
            Handle = i;
            break;
        }
    }

    if (Handle == m_Meshes.size())
    {
        if (m_Meshes.size() >= static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            return InvalidMesh;
        m_Meshes.push_back(std::move(Mesh));
    }
    else
    {
        m_Meshes[Handle] = std::move(Mesh);
    }

    return Handle;
}

VulkanMeshLibrary::MeshHandle VulkanMeshLibrary::DuplicateMesh(MeshHandle Handle)
{
    if (!IsMeshValid(Handle) || GetMeshCount() >= MAX_MESHES)
        return InvalidMesh;

    auto Copy = std::make_unique<VulkanMesh>(
        *m_Meshes[Handle], m_Pool, m_SceneLayout, m_ShadowLayout, m_FramesInFlight);
    if (!Copy->IsValid())
        return InvalidMesh;

    std::size_t NewHandle = m_Meshes.size();
    for (std::size_t i = 0; i < m_Meshes.size(); ++i)
    {
        if (m_Meshes[i] == nullptr)
        {
            NewHandle = i;
            break;
        }
    }

    if (NewHandle == m_Meshes.size())
    {
        if (m_Meshes.size() >= static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            return InvalidMesh;
        m_Meshes.push_back(std::move(Copy));
    }
    else
    {
        m_Meshes[NewHandle] = std::move(Copy);
    }

    return NewHandle;
}

bool VulkanMeshLibrary::RemoveMesh(MeshHandle Handle)
{
    if (!IsMeshValid(Handle))
        return false;

    m_Context.WaitIdle();
    m_Meshes[Handle].reset();
    return true;
}

void VulkanMeshLibrary::ClearMeshes()
{
    if (m_Meshes.empty())
        return;

    m_Context.WaitIdle();
    m_Meshes.clear();
}

std::size_t VulkanMeshLibrary::GetMeshCount() const
{
    return static_cast<std::size_t>(
        std::count_if(m_Meshes.begin(), m_Meshes.end(), [](const auto& Mesh) { return Mesh != nullptr; }));
}

bool VulkanMeshLibrary::IsMeshValid(MeshHandle Handle) const
{
    return Handle != InvalidMesh && Handle < m_Meshes.size() && m_Meshes[Handle] != nullptr;
}

std::string VulkanMeshLibrary::GetMeshName(MeshHandle Handle) const
{
    if (!IsMeshValid(Handle))
        return {};
    return m_Meshes[Handle]->GetName();
}

void VulkanMeshLibrary::Shutdown()
{
    m_Meshes.clear();
}

glm::mat4 VulkanMeshLibrary::GetMeshTransform(MeshHandle Handle) const
{
    JE_CORE_ASSERT(IsMeshValid(Handle), "Invalid mesh handle")
    return m_Meshes.at(Handle)->GetTransform();
}

void VulkanMeshLibrary::SetMeshTransform(MeshHandle Handle, const glm::mat4& Transform)
{
    JE_CORE_ASSERT(IsMeshValid(Handle), "Invalid mesh handle")
    m_Meshes.at(Handle)->SetTransform(Transform);
}

VulkanMesh* VulkanMeshLibrary::TryGetRenderMesh(MeshHandle handle)
{
    return IsMeshValid(handle) ? m_Meshes[handle].get() : nullptr;
}

}