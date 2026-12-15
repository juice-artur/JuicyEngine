#pragma once

#include <cstddef>
#include <string>

#include <glm/mat4x4.hpp>

namespace JuicyEngine
{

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
    std::size_t MeshIndex = 0;
};

} // names
