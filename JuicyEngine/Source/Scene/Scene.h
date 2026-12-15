#pragma once

#include "Scene/Components.h"

#include <entt/entt.hpp>

#include <string>
#include <utility>
#include <vector>

namespace JuicyEngine
{

class Scene
{
public:
    entt::entity CreateEntity(std::string Name = "Empty Entity");
    bool DestroyEntity(entt::entity Entity);

    entt::entity DuplicateEntity(entt::entity Source);

    std::vector<entt::entity> GetEntities() const;
    std::size_t GetEntityCount() const;

    void Clear();

    bool IsValid(entt::entity Entity) const;

    template<typename T, typename... Args>
    T& AddComponent(entt::entity Entity, Args&&... args)
    {
        return m_Registry.emplace<T>(Entity, std::forward<Args>(args)...);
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
        if (IsValid(Entity))
            m_Registry.remove<T>(Entity);
    }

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
    entt::registry m_Registry;

    std::vector<entt::entity> m_Entities;
};

} // namespace JuicyEngine
