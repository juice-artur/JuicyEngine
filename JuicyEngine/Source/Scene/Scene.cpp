#include "jepch.h"
#include "Scene/Scene.h"

#include <algorithm>
#include <utility>

namespace JuicyEngine
{

std::uint64_t Scene::NewID()
{
    return m_NextID++;
}

entt::entity Scene::CreateEntity(std::string Name)
{
    return CreateEntityWithID(NewID(), std::move(Name));
}

entt::entity Scene::CreateEntityWithID(std::uint64_t ID, std::string Name)
{
    const entt::entity Entity = m_Registry.create();
    m_Registry.emplace<IDComponent>(Entity, ID);
    m_Registry.emplace<TagComponent>(Entity, std::move(Name));
    m_Registry.emplace<TransformComponent>(Entity);
    m_Entities.push_back(Entity);

    if (ID >= m_NextID)
        m_NextID = ID + 1;

    return Entity;
}

bool Scene::DestroyEntity(entt::entity Entity)
{
    if (!IsValid(Entity))
        return false;

    m_Entities.erase(std::remove(m_Entities.begin(), m_Entities.end(), Entity), m_Entities.end());
    m_Registry.destroy(Entity);
    return true;
}

entt::entity Scene::DuplicateEntity(entt::entity Source)
{
    if (!IsValid(Source))
        return entt::null;

    const std::string Name = GetTag(Source).Name + " Copy";
    const glm::mat4 Transform = GetTransform(Source).Matrix;
    const MeshRendererComponent* MeshRenderer = TryGetComponent<MeshRendererComponent>(Source);

    const entt::entity Copy = CreateEntity(Name);
    GetTransform(Copy).Matrix = Transform;

    if (MeshRenderer != nullptr)
        AddComponent<MeshRendererComponent>(Copy, *MeshRenderer);

    return Copy;
}

std::vector<entt::entity> Scene::GetEntities() const
{
    return m_Entities;
}

std::size_t Scene::GetEntityCount() const
{
    return m_Entities.size();
}

void Scene::Clear()
{
    m_Registry.clear();
    m_Entities.clear();
    m_NextID = 1;
}

bool Scene::IsValid(entt::entity Entity) const
{
    return m_Registry.valid(Entity);
}

IDComponent& Scene::GetID(entt::entity Entity)
{
    return m_Registry.get<IDComponent>(Entity);
}

const IDComponent& Scene::GetID(entt::entity Entity) const
{
    return m_Registry.get<IDComponent>(Entity);
}

TagComponent& Scene::GetTag(entt::entity Entity)
{
    return m_Registry.get<TagComponent>(Entity);
}

const TagComponent& Scene::GetTag(entt::entity Entity) const
{
    return m_Registry.get<TagComponent>(Entity);
}

TransformComponent& Scene::GetTransform(entt::entity Entity)
{
    return m_Registry.get<TransformComponent>(Entity);
}

const TransformComponent& Scene::GetTransform(entt::entity Entity) const
{
    return m_Registry.get<TransformComponent>(Entity);
}

const MeshRendererComponent* Scene::TryGetMeshRenderer(entt::entity Entity) const
{
    return TryGetComponent<MeshRendererComponent>(Entity);
}

} // namespace JuicyEngine
