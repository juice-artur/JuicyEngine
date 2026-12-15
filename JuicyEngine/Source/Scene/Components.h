#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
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
    using MeshHandle = std::size_t;
    static constexpr MeshHandle InvalidMesh = (std::numeric_limits<MeshHandle>::max)();

    MeshHandle MeshHandleValue = InvalidMesh;
};

} // namespace JuicyEngine
