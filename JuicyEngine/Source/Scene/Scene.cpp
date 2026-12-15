#include "jepch.h"
#include "Scene/Scene.h"

#include "Renderer/MeshLibrary.h"

#include <stdexcept>

namespace JuicyEngine
{

entt::entity Scene::ImportMesh(
    MeshLibrary& Meshes,
    const std::filesystem::path& Path)
{
    if (Meshes.GetMeshCount() != m_MeshEntities.size())
    {
        throw std::logic_error(
            "Scene and MeshLibrary are out of sync");
    }

    const std::size_t MeshIndex = Meshes.GetMeshCount();

    if (!Meshes.LoadFromFile(Path))
        return entt::null;

    const entt::entity Entity = m_Registry.create();

    m_Registry.emplace<TagComponent>(
        Entity,
        Meshes.GetMeshName(MeshIndex));

    m_Registry.emplace<TransformComponent>(
        Entity,
        Meshes.GetMeshTransform(MeshIndex));

    m_Registry.emplace<MeshRendererComponent>(
        Entity,
        MeshIndex);

    m_MeshEntities.push_back(Entity);

    return Entity;
}

void Scene::Clear(MeshLibrary& Meshes)
{
    Meshes.ClearMeshes();

    m_Registry.clear();
    m_MeshEntities.clear();
}

bool Scene::IsValid(entt::entity Entity) const
{
    return m_Registry.valid(Entity);
}

entt::entity Scene::FindEntityByMeshIndex(std::size_t MeshIndex) const
{
    if (MeshIndex >= m_MeshEntities.size())
        return entt::null;

    const entt::entity Entity = m_MeshEntities[MeshIndex];

    return IsValid(Entity) ? Entity : entt::null;
}

TagComponent& Scene::GetTag(entt::entity Entity)
{
    return m_Registry.get<TagComponent>(Entity);
}

TransformComponent& Scene::GetTransform(entt::entity Entity)
{
    return m_Registry.get<TransformComponent>(Entity);
}

void Scene::SyncTransforms(MeshLibrary& Meshes)
{
    auto View =
        m_Registry.view<TransformComponent, MeshRendererComponent>();

    for (const entt::entity Entity : View)
    {
        const auto& Transform =
            View.get<TransformComponent>(Entity);

        const auto& Renderer =
            View.get<MeshRendererComponent>(Entity);

        Meshes.SetMeshTransform(
            Renderer.MeshIndex,
            Transform.Matrix);
    }
}

std::size_t Scene::GetEntityCount() const
{
    return m_MeshEntities.size();
}

} // namespace JuicyEngine