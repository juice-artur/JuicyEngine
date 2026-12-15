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
    entt::entity DuplicateEntity(MeshLibrary& Meshes, entt::entity Source);
    bool DestroyEntity(MeshLibrary& Meshes, entt::entity Entity);
    std::vector<entt::entity> GetEntities() const;

    void Clear(MeshLibrary& Meshes);

    bool IsValid(entt::entity Entity) const;

    entt::entity FindEntityByMeshIndex(std::size_t MeshIndex) const;

    TagComponent& GetTag(entt::entity Entity);
    TransformComponent& GetTransform(entt::entity Entity);

    void SyncTransforms(MeshLibrary& Meshes);

    std::size_t GetEntityCount() const;

private:
    entt::entity CreateMeshEntity(std::size_t MeshIndex, std::string Name, const glm::mat4& Transform);

private:
    entt::registry m_Registry;
    std::vector<entt::entity> m_MeshEntities;
};

} // namespace JuicyEngine
