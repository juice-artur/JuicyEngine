#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <glm/vec3.hpp>
#include <glm/mat4x4.hpp>

namespace JuicyEngine
{

struct IDComponent
{
    std::uint64_t Value = 0;
    std::string UUID;
};

struct TagComponent
{
    std::string Name;
};

struct TransformComponent
{
    glm::mat4 Matrix {1.0f};
};

struct MeshRendererComponent
{
    std::filesystem::path MeshAssetPath;
};

struct SpriteRendererComponent
{
    glm::vec4 Color {1.0f, 1.0f, 1.0f, 1.0f};
    std::filesystem::path TextureAssetPath;
    bool Billboard = false;
};

struct ScriptComponent
{
    std::string TypeID;
};

struct PointLightComponent
{
    glm::vec3 Color {1.0f};
    float Intensity = 1.0f;
    float Radius = 10.0f;
};

template <typename... Components> struct ComponentGroup
{
};

using AddableComponents = ComponentGroup<MeshRendererComponent, ScriptComponent, PointLightComponent, SpriteRendererComponent>;

template <typename T> constexpr const char* GetComponentName() = delete;

template <> constexpr const char* GetComponentName<IDComponent>()
{
    return "ID";
}
template <> constexpr const char* GetComponentName<TagComponent>()
{
    return "Tag";
}
template <> constexpr const char* GetComponentName<TransformComponent>()
{
    return "Transform";
}
template <> constexpr const char* GetComponentName<MeshRendererComponent>()
{
    return "Mesh Renderer";
}
template <> constexpr const char* GetComponentName<SpriteRendererComponent>()
{
    return "Sprite Renderer";
}

template <> constexpr const char* GetComponentName<ScriptComponent>()
{
    return "Script";
}
template <> constexpr const char* GetComponentName<PointLightComponent>()
{
    return "Point Light";
}

} // namespace JuicyEngine
