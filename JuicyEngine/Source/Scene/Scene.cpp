#include "jepch.h"
#include "Scene/Scene.h"

#include "Renderer/MeshLibrary.h"
#include "Core/Assert.h"

#include <algorithm>
#include <utility>

namespace JuicyEngine
{

entt::entity Scene::ImportMesh(
    MeshLibrary& Meshes,
    const std::filesystem::path& Path)
{
    const std::size_t MeshIndex = Meshes.GetMeshSlotCount();

    if (!Meshes.LoadFromFile(Path))
        return entt::null;

    return CreateMeshEntity(
        MeshIndex, Meshes.GetMeshName(MeshIndex), Meshes.GetMeshTransform(MeshIndex));
}

entt::entity Scene::CreateMeshEntity(
    std::size_t MeshIndex, std::string Name, const glm::mat4& Transform)
{
    if (MeshIndex >= m_MeshEntities.size())
        m_MeshEntities.resize(MeshIndex + 1, entt::null);

    JE_CORE_ASSERT(m_MeshEntities[MeshIndex] == entt::null, "Mesh slot already has an entity")

    const entt::entity Entity = m_Registry.create();

    m_Registry.emplace<TagComponent>(
        Entity,
        std::move(Name));

    m_Registry.emplace<TransformComponent>(
        Entity,
        Transform);

    m_Registry.emplace<MeshRendererComponent>(
        Entity,
        MeshIndex);

    m_MeshEntities[MeshIndex] = Entity;

    return Entity;
}

entt::entity Scene::DuplicateEntity(MeshLibrary& Meshes, entt::entity Source)
{
    if (!IsValid(Source))
        return entt::null;

    const auto Tag = m_Registry.get<TagComponent>(Source);
    const auto Transform = m_Registry.get<TransformComponent>(Source);
    const auto Renderer = m_Registry.get<MeshRendererComponent>(Source);
    const auto MeshIndex = Meshes.DuplicateMesh(Renderer.MeshIndex);
    if (!MeshIndex)
        return entt::null;

    Meshes.SetMeshTransform(*MeshIndex, Transform.Matrix);
    return CreateMeshEntity(*MeshIndex, Tag.Name + " Copy", Transform.Matrix);
}

bool Scene::DestroyEntity(MeshLibrary& Meshes, entt::entity Entity)
{
    if (!IsValid(Entity))
        return false;

    const auto MeshIndex = m_Registry.get<MeshRendererComponent>(Entity).MeshIndex;
    if (!Meshes.RemoveMesh(MeshIndex))
        return false;

    m_MeshEntities[MeshIndex] = entt::null;
    m_Registry.destroy(Entity);
    return true;
}

std::vector<entt::entity> Scene::GetEntities() const
{
    std::vector<entt::entity> Entities;
    Entities.reserve(GetEntityCount());
    for (const auto Entity : m_MeshEntities)
    {
        if (IsValid(Entity))
            Entities.push_back(Entity);
    }
    return Entities;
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
    return static_cast<std::size_t>(std::count_if(
        m_MeshEntities.begin(), m_MeshEntities.end(),
        [this](entt::entity Entity) { return IsValid(Entity); }));
}

} // namespace JuicyEngine
