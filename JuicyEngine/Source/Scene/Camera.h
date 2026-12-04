#pragma once

#ifndef GLM_FORCE_RADIANS
#define GLM_FORCE_RADIANS
#endif
#ifndef GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#endif

#include <glm/glm.hpp>

namespace JuicyEngine
{

/**
 * Renderer-independent orbit camera.
 *
 * The camera produces a standard view/projection pair. Graphics API specific
 * conventions (for example Vulkan's inverted Y axis) are applied by the
 * renderer backend.
 */
class Camera
{
public:
    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix(float AspectRatio) const;

    void Zoom(float Delta);

    void SetPosition(const glm::vec3& Position);
    void SetTarget(const glm::vec3& Target);
    void SetUp(const glm::vec3& Up);
    void SetFovDegrees(float FovDegrees);
    void SetClipPlanes(float NearPlane, float FarPlane);
    void SetZoomLimits(float MinDistance, float MaxDistance);

    const glm::vec3& GetPosition() const
    {
        return m_Position;
    }
    const glm::vec3& GetTarget() const
    {
        return m_Target;
    }
    float GetFovDegrees() const
    {
        return m_FovDegrees;
    }
    float GetNearPlane() const
    {
        return m_NearPlane;
    }
    float GetFarPlane() const
    {
        return m_FarPlane;
    }
    float GetMinDistance() const
    {
        return m_MinDistance;
    }
    float GetMaxDistance() const
    {
        return m_MaxDistance;
    }

private:
    glm::vec3 m_Position = glm::vec3(0.0f, 2.0f, -6.0f);
    glm::vec3 m_Target = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 m_Up = glm::vec3(0.0f, 1.0f, 0.0f);
    float m_FovDegrees = 60.0f;
    float m_NearPlane = 0.1f;
    float m_FarPlane = 100.0f;
    float m_MinDistance = 1.0f;
    float m_MaxDistance = 50.0f;
};

} // namespace JuicyEngine
