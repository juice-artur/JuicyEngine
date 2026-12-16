#pragma once

#include <cstdint>
#include <filesystem>
#include <unordered_map>
#include <vector>

#include <entt/entt.hpp>

namespace JuicyEngine
{

class MeshLibrary;
class Scene;

class SceneRenderer
{
public:
    SceneRenderer(Scene& SceneRef, MeshLibrary& Meshes);

    bool SetMeshAsset(entt::entity Entity, const std::filesystem::path& AssetPath, bool ApplyImportedTransform = false);

    bool RemoveMesh(entt::entity Entity);

    bool DestroyEntity(entt::entity Entity);

    void Sync();

    void Prune();

    void Clear();

    entt::entity FindEntityByMeshHandle(std::size_t MeshHandle) const;

    static std::filesystem::path NormalizeAssetPath(const std::filesystem::path& Path);

private:
    bool ReleaseByEntityID(std::uint64_t EntityID);
    bool ReleaseHandle(std::size_t Handle);
    std::vector<std::size_t> m_PendingRelease;

private:
    struct Instance
    {
        std::filesystem::path AssetPath;
        std::size_t MeshHandle = static_cast<std::size_t>(-1);
        bool LoadFailed = false;
    };

    Scene& m_Scene;
    MeshLibrary& m_Meshes;
    std::unordered_map<std::uint64_t, Instance> m_Instances;
};

} // namespace JuicyEngine
