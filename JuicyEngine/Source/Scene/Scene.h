#pragma once

#include "Scene/Components.h"

#include <entt/entt.hpp>

#include <filesystem>
#include <vector>

namespace JuicyEngine
{

class MeshLibrary;

class Scene
{
public:
    entt::entity ImportMesh(MeshLibrary& Meshes, const std::filesystem::path& Path);

    void Clear(MeshLibrary& Meshes);

    bool IsValid(entt::entity Entity) const;

    entt::entity FindEntityByMeshIndex(std::size_t MeshIndex) const;

    TagComponent& GetTag(entt::entity Entity);
    TransformComponent& GetTransform(entt::entity Entity);

    void SyncTransforms(MeshLibrary& Meshes);

    std::size_t GetEntityCount() const;

private:
    entt::registry m_Registry;
    std::vector<entt::entity> m_MeshEntities;
};

} // namespace JuicyEngine