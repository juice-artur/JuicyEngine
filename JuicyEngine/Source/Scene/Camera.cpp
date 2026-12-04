#include "Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace JuicyEngine
{

glm::mat4 Camera::GetViewMatrix() const
{
    return glm::lookAt(m_Position, m_Target, m_Up);
}

glm::mat4 Camera::GetProjectionMatrix(float AspectRatio) const
{
    const float SafeAspectRatio = AspectRatio > 0.0f ? AspectRatio : 1.0f;
    return glm::perspective(glm::radians(m_FovDegrees), SafeAspectRatio, m_NearPlane, m_FarPlane);
}

void Camera::Zoom(float Delta)
{
    const glm::vec3 Offset = m_Position - m_Target;
    const float Distance = glm::length(Offset);
    if (Distance < 1e-4f)
        return;

    const float NewDistance =
        std::clamp(Distance * std::exp(-Delta * 0.1f), m_MinDistance, m_MaxDistance);
    m_Position = m_Target + Offset * (NewDistance / Distance);
}

void Camera::SetPosition(const glm::vec3& Position)
{
    m_Position = Position;
}

void Camera::SetTarget(const glm::vec3& Target)
{
    m_Target = Target;
}

void Camera::SetUp(const glm::vec3& Up)
{
    m_Up = Up;
}

void Camera::SetFovDegrees(float FovDegrees)
{
    m_FovDegrees = FovDegrees;
}

void Camera::SetClipPlanes(float NearPlane, float FarPlane)
{
    m_NearPlane = NearPlane;
    m_FarPlane = FarPlane;
}

void Camera::SetZoomLimits(float MinDistance, float MaxDistance)
{
    m_MinDistance = MinDistance;
    m_MaxDistance = MaxDistance;
}

} // namespace JuicyEngine
