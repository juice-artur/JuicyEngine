#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

#include <glm/mat4x4.hpp>

namespace JuicyEngine
{

class MeshLibrary
{
public:
    using MeshHandle = std::size_t;
    static constexpr MeshHandle InvalidMesh = static_cast<MeshHandle>(-1);

    virtual ~MeshLibrary() = default;

    virtual MeshHandle ImportMesh(const std::filesystem::path& Path) = 0;

    virtual MeshHandle DuplicateMesh(MeshHandle Handle) = 0;

    virtual bool RemoveMesh(MeshHandle Handle) = 0;

    virtual void ClearMeshes() = 0;

    virtual std::size_t GetMeshCount() const = 0;
    virtual bool IsMeshValid(MeshHandle Handle) const = 0;

    virtual std::string GetMeshName(MeshHandle Handle) const = 0;
    virtual glm::mat4 GetMeshTransform(MeshHandle Handle) const = 0;
    virtual void SetMeshTransform(MeshHandle Handle, const glm::mat4& Transform) = 0;
};

} // namespace JuicyEngine
