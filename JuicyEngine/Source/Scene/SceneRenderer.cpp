#include "jepch.h"
#include "Scene/SceneRenderer.h"

#include "Scene/Scene.h"
#include "Renderer/MeshLibrary.h"
#include "Core/Log.h"

#include <algorithm>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include "Core/Core.h"

namespace JuicyEngine
{

SceneRenderer::SceneRenderer(Scene& SceneRef, MeshLibrary& Meshes, SpriteRenderer& Sprites)
    : m_Scene(SceneRef), m_Meshes(Meshes), m_Sprites(Sprites)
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

bool SceneRenderer::ReleaseSpriteHandle(SpriteRenderer::SpriteHandle Handle)
{
    return Handle == SpriteRenderer::InvalidSprite || !m_Sprites.IsSpriteValid(Handle) ||
           m_Sprites.RemoveSprite(Handle);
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

bool SceneRenderer::ReleaseSpriteByEntityID(std::uint64_t EntityID)
{
    const auto It = m_SpriteInstances.find(EntityID);
    if (It == m_SpriteInstances.end())
        return true;

    if (!ReleaseSpriteHandle(It->second.Handle))
        return false;

    m_SpriteInstances.erase(It);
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

    for (auto It = m_SpriteInstances.begin(); It != m_SpriteInstances.end();)
    {
        if (ReleaseSpriteHandle(It->second.Handle)) It = m_SpriteInstances.erase(It);
        else ++It;
    }
    std::erase_if(m_PendingSpriteRelease, [this](auto Handle) { return ReleaseSpriteHandle(Handle); });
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

    ToRemove.clear();
    ToRemove.reserve(m_SpriteInstances.size());

    for (const auto& [EntityID, Instance] : m_SpriteInstances)
    {
        UNUSED(Instance);
        bool Keep = false;
        m_Scene.ForEach<IDComponent, SpriteRendererComponent>(
            [&](entt::entity, IDComponent& ID, SpriteRendererComponent&)
            {
                if (ID.Value == EntityID)
                    Keep = true;
            });
        if (!Keep)
            ToRemove.push_back(EntityID);
    }

    for (const auto EntityID : ToRemove)
        ReleaseSpriteByEntityID(EntityID);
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

bool SceneRenderer::SetSpriteTexture(entt::entity Entity, const std::filesystem::path& AssetPath)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::filesystem::path Normalized = NormalizeAssetPath(AssetPath);
    if (Normalized.empty())
        return false;

    const auto NewHandle = m_Sprites.ImportSprite(Normalized);
    if (NewHandle == SpriteRenderer::InvalidSprite)
    {
        JE_CORE_WARN("SceneRenderer: failed to load sprite texture '{0}'", Normalized.string());
        return false;
    }

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    auto& Instance = m_SpriteInstances[EntityID];

    if (Instance.Handle != SpriteRenderer::InvalidSprite && Instance.Handle != NewHandle)
    {
        if (!ReleaseSpriteHandle(Instance.Handle))
        {
            JE_CORE_WARN("SceneRenderer: failed to remove old sprite texture for entity {}", EntityID);
            if (!ReleaseSpriteHandle(NewHandle))
                m_PendingSpriteRelease.push_back(NewHandle);
            return false;
        }
    }

    Instance.AssetPath = Normalized;
    Instance.LoadFailed = false;
    Instance.Handle = NewHandle;

    if (auto* Sprite = m_Scene.TryGetComponent<SpriteRendererComponent>(Entity))
        Sprite->TextureAssetPath = Normalized;
    else
        m_Scene.AddComponent<SpriteRendererComponent>(
            Entity, SpriteRendererComponent {{1.0f, 1.0f, 1.0f, 1.0f}, Normalized, false});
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

bool SceneRenderer::RemoveSprite(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    const auto It = m_SpriteInstances.find(EntityID);
    if (It != m_SpriteInstances.end())
    {
        if (!ReleaseSpriteHandle(It->second.Handle))
        {
            JE_CORE_WARN("SceneRenderer: failed to remove sprite texture for entity {}", EntityID);
            return false;
        }
        m_SpriteInstances.erase(It);
    }

    m_Scene.RemoveComponent<SpriteRendererComponent>(Entity);
    return true;
}

bool SceneRenderer::DestroyEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return false;

    const std::uint64_t EntityID = m_Scene.GetID(Entity).Value;
    if (!ReleaseByEntityID(EntityID) || !ReleaseSpriteByEntityID(EntityID))
        return false;
    return m_Scene.DestroyEntity(Entity);
}

void SceneRenderer::Sync()
{
    m_Sprites.SetDebugSpritesEnabled(m_DebugSpritesEnabled);
    std::erase_if(m_PendingRelease, [this](auto Handle) { return ReleaseHandle(Handle); });
    std::erase_if(m_PendingSpriteRelease, [this](auto Handle) { return ReleaseSpriteHandle(Handle); });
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

    m_Sprites.BeginFrame();
    m_Scene.ForEach<IDComponent, TransformComponent, SpriteRendererComponent>(
        [this](entt::entity Entity, IDComponent& ID, TransformComponent& Transform, SpriteRendererComponent& Renderer)
        {
            UNUSED(Entity);
            const std::filesystem::path DesiredPath = NormalizeAssetPath(Renderer.TextureAssetPath);
            auto& Instance = m_SpriteInstances[ID.Value];
            const bool PathChanged = (Instance.AssetPath != DesiredPath);
            const bool MissingInstance = (Instance.Handle == SpriteRenderer::InvalidSprite) ||
                                         (!m_Sprites.IsSpriteValid(Instance.Handle));
            const bool NeedsReload = PathChanged || (MissingInstance && !Instance.LoadFailed);

            if (NeedsReload)
            {
                if (DesiredPath.empty())
                {
                    if (!ReleaseSpriteHandle(Instance.Handle)) return;
                    Instance.Handle = SpriteRenderer::InvalidSprite;
                    Instance.AssetPath.clear();
                    Instance.LoadFailed = false;
                    return;
                }

                const auto NewHandle = m_Sprites.ImportSprite(DesiredPath);
                if (NewHandle != SpriteRenderer::InvalidSprite)
                {
                    if (!ReleaseSpriteHandle(Instance.Handle))
                    {
                        JE_CORE_WARN("SceneRenderer: failed to release old sprite texture for entity {}", ID.Value);
                        if (!ReleaseSpriteHandle(NewHandle))
                            m_PendingSpriteRelease.push_back(NewHandle);
                        Instance.LoadFailed = true;
                        return;
                    }
                    Instance.Handle = NewHandle;
                    Instance.AssetPath = DesiredPath;
                    Instance.LoadFailed = false;
                }
                else
                {
                    Instance.AssetPath = DesiredPath;
                    Instance.LoadFailed = true;
                }
            }

            if (Instance.Handle != SpriteRenderer::InvalidSprite &&
                Instance.Handle < MaxSpriteTextures &&
                m_Sprites.IsSpriteValid(Instance.Handle))
            {
                const std::uint32_t ObjectID = SpriteObjectIDBase + static_cast<std::uint32_t>(Instance.Handle);
                m_Sprites.DrawSprite(Instance.Handle, Transform.Matrix,
                                     Renderer.Color, Renderer.Billboard, ObjectID);
            }
        });

    if (m_DebugSpritesEnabled)
    {
        m_Scene.ForEach<IDComponent, TransformComponent, PointLightComponent>(
            [this](entt::entity, IDComponent&, TransformComponent& Transform, PointLightComponent& Light)
            {
                const glm::vec3 Position = glm::vec3(Transform.Matrix[3]);
                const glm::mat4 Model =
                    glm::scale(glm::translate(glm::mat4(1.0f), Position), glm::vec3(1));
                m_Sprites.DrawDebugSprite(LightGizmoTexture, Model,
                                          glm::vec4(Light.Color, 1.0f), /*Billboard=*/true);
            });
    }
}

entt::entity SceneRenderer::FindEntityByID(std::uint64_t EntityID) const
{
    entt::entity Found = entt::null;
    m_Scene.ForEach<IDComponent>(
        [&](entt::entity Entity, IDComponent& ID)
        {
            if (Found == entt::null && ID.Value == EntityID)
                Found = Entity;
        });
    return Found;
}

entt::entity SceneRenderer::FindEntityByMeshHandle(std::size_t MeshHandle) const
{
    if (MeshHandle == MeshLibrary::InvalidMesh)
        return entt::null;

    for (const auto& [EntityID, Instance] : m_Instances)
    {
        if (Instance.MeshHandle != MeshHandle)
            continue;
        return FindEntityByID(EntityID);
    }

    return entt::null;
}

entt::entity SceneRenderer::FindEntityByObjectID(std::uint32_t ObjectID) const
{
    if (ObjectID == 0)
        return entt::null;

    if (ObjectID >= SpriteObjectIDBase)
    {
        const auto SpriteHandle = ObjectID - SpriteObjectIDBase;
        if (SpriteHandle >= MaxSpriteTextures)
            return entt::null;

        for (const auto& [EntityID, Instance] : m_SpriteInstances)
        {
            if (Instance.Handle == SpriteHandle)
                return FindEntityByID(EntityID);
        }
        return entt::null;
    }

    return FindEntityByMeshHandle(ObjectID - 1);
}

} // namespace JuicyEngine
