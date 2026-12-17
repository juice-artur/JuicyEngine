#include "jepch.h"
#include "Scene/Scene.h"

#include <algorithm>
#include <utility>
#include <atomic>
#include <random>
#include "Core/Core.h"

namespace JuicyEngine
{

std::uint64_t Scene::NewID()
{
    static std::atomic<std::uint64_t> Next {1};
    return Next++;
}

entt::entity Scene::CreateEntity(std::string Name)
{
    return CreateEntityWithID(NewID(), std::move(Name));
}

entt::entity Scene::CreateEntityWithID(std::uint64_t ID, std::string Name)
{
    const entt::entity Entity = m_Registry.create();
    m_Registry.emplace<IDComponent>(Entity, ID, std::string {});
    static std::random_device Random;
    constexpr char Hex[] = "0123456789abcdef";
    std::string UUID;
    for (int Index = 0; Index < 16; ++Index)
    {
        unsigned Byte = Random() & 255u;
        if (Index == 6) Byte = (Byte & 15u) | 64u;
        if (Index == 8) Byte = (Byte & 63u) | 128u;
        if (Index == 4 || Index == 6 || Index == 8 || Index == 10)
            UUID += '-';
        UUID += Hex[Byte >> 4];
        UUID += Hex[Byte & 15];
    }
    m_Registry.get<IDComponent>(Entity).UUID = std::move(UUID);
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

    const entt::entity Copy = CreateEntity(Name);
    GetTransform(Copy).Matrix = Transform;

    try
    {
        for (const auto& [Type, Policy] : m_CopyPolicies)
        {
            UNUSED(Type);
            Policy(*this, Source, *this, Copy);
        }
    }
    catch (...)
    {
        DestroyEntity(Copy);
        throw;
    }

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
    OnRuntimeStop();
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

bool Scene::OnRuntimeStart(const std::filesystem::path& modulePath, std::string& error)
{
    error.clear();
    if (m_IsRunning)
        return true;

    auto scripts = std::make_unique<ScriptRuntime>();
    if (!scripts->Reload(*this, modulePath, error))
        return false;

    m_Scripts = std::move(scripts);

    m_IsRunning = true;
    return true;
}

void Scene::OnRuntimeUpdate(float DeltaTime)
{
    if (!m_IsRunning)
        return;

    m_Scripts->Update(*this, DeltaTime);
}

void Scene::OnRuntimeStop()
{
    m_Scripts.reset();
    m_IsRunning = false;
}

bool Scene::ReloadScripts(const std::filesystem::path& modulePath,
                          std::string& error)
{
    if (!m_IsRunning)
    {
        error = "Scene is not running";
        return false;
    }

    return m_Scripts->Reload(*this, modulePath, error);
}

std::unique_ptr<Scene> Scene::Clone() const
{
    auto Result = std::make_unique<Scene>();

    Result->m_CopyPolicies = m_CopyPolicies;

    for (const auto Source : m_Entities)
    {
        const auto& ID = GetID(Source);

        const auto Destination = Result->CreateEntityWithID(
            ID.Value, GetTag(Source).Name);

        Result->GetID(Destination) = ID;
        Result->GetTransform(Destination) = GetTransform(Source);

        for (const auto& [Type, Policy] : m_CopyPolicies)
        {
            UNUSED(Type);
            Policy(*this, Source, *Result, Destination);
        }
    }

    Result->m_NextID = m_NextID;
    return Result;
}
} // namespace JuicyEngine
