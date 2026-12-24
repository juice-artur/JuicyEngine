#pragma once

#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <vector>

#include <entt/entt.hpp>

#include "Renderer/SpriteRenderer.h"

namespace JuicyEngine
{

class MeshLibrary;
class Scene;

class SceneRenderer
{
public:
    SceneRenderer(Scene& SceneRef, MeshLibrary& Meshes, SpriteRenderer& Sprites);

    bool SetMeshAsset(entt::entity Entity, const std::filesystem::path& AssetPath, bool ApplyImportedTransform = false);
    bool SetSpriteTexture(entt::entity Entity, const std::filesystem::path& AssetPath);

    bool RemoveMesh(entt::entity Entity);
    bool RemoveSprite(entt::entity Entity);

    bool DestroyEntity(entt::entity Entity);

    void Sync();
    void SetDebugSpritesEnabled(bool Enabled) { m_DebugSpritesEnabled = Enabled; }

    static constexpr const char* LightGizmoTexture = "Assets/Images/icons-light.png";

    void Prune();

    void Clear();

    entt::entity FindEntityByMeshHandle(std::size_t MeshHandle) const;
    entt::entity FindEntityByObjectID(std::uint32_t ObjectID) const;

    static std::filesystem::path NormalizeAssetPath(const std::filesystem::path& Path);

private:
    bool ReleaseByEntityID(std::uint64_t EntityID);
    bool ReleaseHandle(std::size_t Handle);
    bool ReleaseSpriteHandle(SpriteRenderer::SpriteHandle Handle);
    bool ReleaseSpriteByEntityID(std::uint64_t EntityID);
    entt::entity FindEntityByID(std::uint64_t EntityID) const;
    std::vector<std::size_t> m_PendingRelease;
    std::vector<SpriteRenderer::SpriteHandle> m_PendingSpriteRelease;

private:
    struct Instance
    {
        std::filesystem::path AssetPath;
        std::size_t MeshHandle = static_cast<std::size_t>(-1);
        bool LoadFailed = false;
    };

    struct SpriteInstance
    {
        std::filesystem::path AssetPath;
        SpriteRenderer::SpriteHandle Handle = SpriteRenderer::InvalidSprite;
        bool LoadFailed = false;
    };

    Scene& m_Scene;
    MeshLibrary& m_Meshes;
    SpriteRenderer& m_Sprites;
    bool m_DebugSpritesEnabled = true;
    std::unordered_map<std::uint64_t, Instance> m_Instances;
    std::unordered_map<std::uint64_t, SpriteInstance> m_SpriteInstances;
};

} // namespace JuicyEngine
