#pragma once

#include "Scene/Components.h"

#include <entt/entt.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <unordered_map>
#include <memory>
#include "Scripting/ScriptRuntime.h"

namespace JuicyEngine
{

class Scene
{
    
using CopyPolicy = std::function<void(
    const Scene& SourceScene,
    entt::entity SourceEntity,
    Scene& DestinationScene,
    entt::entity DestinationEntity)>;
public:
    entt::entity CreateEntity(std::string Name = "Empty Entity");
    entt::entity CreateEntityWithID(std::uint64_t ID, std::string Name = "Empty Entity");
    bool DestroyEntity(entt::entity Entity);

    entt::entity DuplicateEntity(entt::entity Source);

    std::vector<entt::entity> GetEntities() const;
    std::size_t GetEntityCount() const;

    void Clear();

    bool IsValid(entt::entity Entity) const;

    std::unique_ptr<Scene> Clone() const;

    bool OnRuntimeStart(const std::filesystem::path& modulePath, std::string& error);
    void OnRuntimeUpdate(float DeltaTime);
    void OnRuntimeStop();
    bool ReloadScripts(const std::filesystem::path& modulePath, std::string& error);

    bool IsRunning() const { return m_IsRunning; }

    template<typename T, typename... Args>
    T& AddComponent(entt::entity Entity, Args&&... args)
    {
        RegisterCopy<T>();
        static_assert(!std::is_same_v<T, IDComponent>, "IDComponent is managed by Scene");
        static_assert(!std::is_same_v<T, TagComponent>, "TagComponent is managed by Scene");
        static_assert(!std::is_same_v<T, TransformComponent>, "TransformComponent is managed by Scene");
        return m_Registry.emplace<T>(Entity, std::forward<Args>(args)...);
    }

    template<typename T, typename... Args>
    T& AddOrReplaceComponent(entt::entity Entity, Args&&... args)
    {
        RegisterCopy<T>();
        static_assert(!std::is_same_v<T, IDComponent>, "IDComponent is managed by Scene");
        static_assert(!std::is_same_v<T, TagComponent>, "TagComponent is managed by Scene");
        static_assert(!std::is_same_v<T, TransformComponent>, "TransformComponent is managed by Scene");
        return m_Registry.emplace_or_replace<T>(Entity, std::forward<Args>(args)...);
    }

    template<typename T>
    bool HasComponent(entt::entity Entity) const
    {
        return IsValid(Entity) && m_Registry.all_of<T>(Entity);
    }

    template<typename T>
    T& GetComponent(entt::entity Entity)
    {
        return m_Registry.get<T>(Entity);
    }

    template<typename T>
    const T& GetComponent(entt::entity Entity) const
    {
        return m_Registry.get<T>(Entity);
    }

    template<typename T>
    T* TryGetComponent(entt::entity Entity)
    {
        return IsValid(Entity) ? m_Registry.try_get<T>(Entity) : nullptr;
    }

    template<typename T>
    const T* TryGetComponent(entt::entity Entity) const
    {
        return IsValid(Entity) ? m_Registry.try_get<T>(Entity) : nullptr;
    }

    template<typename T>
    void RemoveComponent(entt::entity Entity)
    {
        static_assert(!std::is_same_v<T, IDComponent>, "IDComponent cannot be removed");
        static_assert(!std::is_same_v<T, TagComponent>, "TagComponent cannot be removed");
        static_assert(!std::is_same_v<T, TransformComponent>, "TransformComponent cannot be removed");
        if (IsValid(Entity))
            m_Registry.remove<T>(Entity);
    }

    template<typename T>
    void CopyComponentIfExists(entt::entity Source, entt::entity Destination)
    {
        if (const auto* Component = TryGetComponent<T>(Source))
            AddOrReplaceComponent<T>(Destination, *Component);
    }

    IDComponent& GetID(entt::entity Entity);
    const IDComponent& GetID(entt::entity Entity) const;

    TagComponent& GetTag(entt::entity Entity);
    const TagComponent& GetTag(entt::entity Entity) const;

    TransformComponent& GetTransform(entt::entity Entity);
    const TransformComponent& GetTransform(entt::entity Entity) const;

    const MeshRendererComponent* TryGetMeshRenderer(entt::entity Entity) const;

    template<typename... Components, typename Func>
    void ForEach(Func&& fn)
    {
        auto View = m_Registry.view<Components...>();
        for (const entt::entity Entity : View)
            fn(Entity, View.template get<Components>(Entity)...);
    }

    template<typename... Components, typename Func>
    void ForEach(Func&& fn) const
    {
        auto View = m_Registry.view<Components...>();
        for (const entt::entity Entity : View)
            fn(Entity, View.template get<Components>(Entity)...);
    }

private:
    // Optional components have value-copy semantics. Owning/non-copyable runtime
    // resources belong in systems, not in scene components.
    template<typename T>
    void RegisterCopy()
    {
        static_assert(
        std::is_copy_constructible_v<T>,
        "Scene components must support value copying");

    m_CopyPolicies.try_emplace(
        entt::type_hash<T>::value(),
        [](const Scene& SourceScene,
           entt::entity SourceEntity,
           Scene& DestinationScene,
           entt::entity DestinationEntity)
        {
            if (const auto* Value =
                    SourceScene.TryGetComponent<T>(SourceEntity))
            {
                const T Copy = *Value;
                DestinationScene.m_Registry.emplace<T>(
                    DestinationEntity, Copy);
            }
        });
    }
    std::unordered_map<entt::id_type, CopyPolicy> m_CopyPolicies;
    std::uint64_t NewID();

private:
    entt::registry m_Registry;
    std::vector<entt::entity> m_Entities;
    std::uint64_t m_NextID = 1;

    bool m_IsRunning = false;
    std::unique_ptr<ScriptRuntime> m_Scripts;
};

} // namespace JuicyEngine
