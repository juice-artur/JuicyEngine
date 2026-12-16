#include "jepch.h"
#include "Scene/SceneRenderer.h"

#include "Scene/Scene.h"
#include "Renderer/MeshLibrary.h"
#include "Core/Log.h"

#include <vector>
#include "Core/Core.h"

namespace JuicyEngine
{

SceneRenderer::SceneRenderer(Scene& SceneRef, MeshLibrary& Meshes)
    : m_Scene(SceneRef), m_Meshes(Meshes)
{
}

std::filesystem::path SceneRenderer::NormalizeAssetPath(const std::filesystem::path& Path)
{
    if (Path.empty())
        return {};

    std::error_code EC;
    const std::filesystem::path Absolute = std::filesystem::absolute(Path, EC);
    std::filesystem::path Normalized = (EC ? Path : Absolute).lexically_normal();

    const std::filesystem::path Cwd = std::filesystem::current_path(EC);
    if (!EC)
    {
        const std::filesystem::path Relative = Normalized.lexically_relative(Cwd);
        if (!Relative.empty() && *Relative.begin() != std::filesystem::path(".."))
            return Relative.lexically_normal();
    }

    return Normalized;
}

bool SceneRenderer::ReleaseHandle(std::size_t Handle)
{
    return Handle == MeshLibrary::InvalidMesh || !m_Meshes.IsMeshValid(Handle) ||
           m_Meshes.RemoveMesh(Handle);
}

bool SceneRenderer::ReleaseByEntityID(std::uint64_t EntityID)
{
    const auto It = m_Instances.find(EntityID);
    if (It == m_Instances.end())
        return true;

    if (!ReleaseHandle(It->second.MeshHandle))
        return false;

    m_Instances.erase(It);
    return true;
}

void SceneRenderer::Clear()
{
    for (auto It = m_Instances.begin(); It != m_Instances.end();)
    {
        if (ReleaseHandle(It->second.MeshHandle)) It = m_Instances.erase(It);
        else ++It;
    }
    std::erase_if(m_PendingRelease, [this](auto Handle) { return ReleaseHandle(Handle); });
}

void SceneRenderer::Prune()
{
    std::vector<std::uint64_t> ToRemove;
    ToRemove.reserve(m_Instances.size());

    for (const auto& [EntityID, Instance] : m_Instances)
    {
        UNUSED(Instance);
        bool Keep = false;
        m_Scene.ForEach<IDComponent, MeshRendererComponent>(
            [&](entt::entity, IDComponent& ID, MeshRendererComponent&)
            {
                if (ID.Value == EntityID)
                    Keep = true;
            });
        if (!Keep)
            ToRemove.push_back(EntityID);
    }

    for (const auto EntityID : ToRemove)
        ReleaseByEntityID(EntityID);
}

bool SceneRenderer::SetMeshAsset(entt::entity Entity, const std::filesystem::path& AssetPath, bool ApplyImportedTransform)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::filesystem::path Normalized = NormalizeAssetPath(AssetPath);
    if (Normalized.empty())
        return false;

    const std::size_t NewHandle = m_Meshes.ImportMesh(Normalized);
    if (NewHandle == MeshLibrary::InvalidMesh)
    {
        JE_CORE_WARN("SceneRenderer: failed to load mesh asset '{0}'", Normalized.string());
        return false;
    }

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    auto& Instance = m_Instances[EntityID];

    if (Instance.MeshHandle != MeshLibrary::InvalidMesh && Instance.MeshHandle != NewHandle)
    {
        if (!ReleaseHandle(Instance.MeshHandle))
        {
            JE_CORE_WARN("SceneRenderer: failed to remove old mesh instance for entity {}", EntityID);
            if (!ReleaseHandle(NewHandle))
                m_PendingRelease.push_back(NewHandle);
            return false;
        }
    }

    Instance.AssetPath = Normalized;
    Instance.LoadFailed = false;
    Instance.MeshHandle = NewHandle;

    if (ApplyImportedTransform)
        m_Scene.GetTransform(Entity).Matrix = m_Meshes.GetMeshTransform(Instance.MeshHandle);
    else
        m_Meshes.SetMeshTransform(Instance.MeshHandle, m_Scene.GetTransform(Entity).Matrix);

    m_Scene.AddOrReplaceComponent<MeshRendererComponent>(Entity, MeshRendererComponent {Normalized});
    return true;
}

bool SceneRenderer::RemoveMesh(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    const auto It = m_Instances.find(EntityID);
    if (It != m_Instances.end())
    {
        if (!ReleaseHandle(It->second.MeshHandle))
        {
            JE_CORE_WARN("SceneRenderer: failed to remove mesh instance for entity {}", EntityID);
            return false;
        }
        m_Instances.erase(It);
    }

    m_Scene.RemoveComponent<MeshRendererComponent>(Entity);
    return true;
}

bool SceneRenderer::DestroyEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    if (!ReleaseByEntityID(EntityID))
        return false;
    return m_Scene.DestroyEntity(Entity);
}

void SceneRenderer::Sync()
{
    std::erase_if(m_PendingRelease, [this](auto Handle) { return ReleaseHandle(Handle); });
    Prune();

    m_Scene.ForEach<IDComponent, TransformComponent, MeshRendererComponent>(
        [this](entt::entity Entity, IDComponent& ID, TransformComponent& Transform, MeshRendererComponent& Renderer)
        {
            auto& Instance = m_Instances[ID.Value];
            const std::filesystem::path DesiredPath = Renderer.MeshAssetPath.lexically_normal();
            const bool PathChanged = (Instance.AssetPath != DesiredPath);
            const bool MissingInstance = (Instance.MeshHandle == MeshLibrary::InvalidMesh) || (!m_Meshes.IsMeshValid(Instance.MeshHandle));
            const bool NeedsReload = PathChanged || (MissingInstance && !Instance.LoadFailed);

            if (NeedsReload)
            {
                if (DesiredPath.empty())
                {
                    if (!ReleaseHandle(Instance.MeshHandle)) return;
                    Instance.MeshHandle = MeshLibrary::InvalidMesh;
                    Instance.AssetPath.clear();
                    return;
                }
                if (!SetMeshAsset(Entity, DesiredPath))
                {
                    if (Instance.MeshHandle == MeshLibrary::InvalidMesh)
                        Instance.AssetPath = DesiredPath;
                    else
                        Renderer.MeshAssetPath = Instance.AssetPath;
                    Instance.LoadFailed = true;
                }
            }

            if (Instance.MeshHandle != MeshLibrary::InvalidMesh && m_Meshes.IsMeshValid(Instance.MeshHandle))
                m_Meshes.SetMeshTransform(Instance.MeshHandle, Transform.Matrix);
        });
}

entt::entity SceneRenderer::FindEntityByMeshHandle(std::size_t MeshHandle) const
{
    if (MeshHandle == MeshLibrary::InvalidMesh)
        return entt::null;

    for (const auto& [EntityID, Instance] : m_Instances)
    {
        if (Instance.MeshHandle != MeshHandle)
            continue;

        entt::entity Found = entt::null;
        m_Scene.ForEach<IDComponent>(
            [&](entt::entity Entity, IDComponent& ID)
            {
                if (Found == entt::null && ID.Value == EntityID)
                    Found = Entity;
            });
        return Found;
    }

    return entt::null;
}

} // namespace JuicyEngine
