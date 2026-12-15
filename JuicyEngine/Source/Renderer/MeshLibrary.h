#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <glm/mat4x4.hpp>

namespace JuicyEngine
{

/**
 * Renderer-independent entry point for loading a mesh into the active scene.
 */
class MeshLibrary
{
public:
    virtual ~MeshLibrary() = default;

    // Append the mesh to the active scene.
    virtual bool LoadFromFile(const std::filesystem::path& Path) = 0;
    virtual void ClearMeshes() = 0;
    virtual std::size_t GetMeshCount() const = 0;
    virtual std::size_t GetMeshSlotCount() const = 0;
    virtual bool IsMeshValid(std::size_t Index) const = 0;
    virtual std::optional<std::size_t> DuplicateMesh(std::size_t Index) = 0;
    virtual bool RemoveMesh(std::size_t Index) = 0;
    virtual std::string GetMeshName(std::size_t Index) const = 0;
    virtual glm::mat4 GetMeshTransform(std::size_t Index) const = 0;
    virtual void SetMeshTransform(std::size_t Index,
        const glm::mat4& Transform) = 0;
};

} // namespace JuicyEngine
