#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>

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

struct ScriptComponent
{
    std::string TypeID;
};


} // namespace JuicyEngine
