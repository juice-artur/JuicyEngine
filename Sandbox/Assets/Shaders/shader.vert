#version 450

layout(binding = 0) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
} ubo;

layout(push_constant) uniform ViewportVertexPush {
    layout(offset = 16) mat4 lightSpace;
} pc;

layout(location = 2) out vec4 fragLightClip;
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inTexCoord;

layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec2 fragTexCoord;

void main() {
    vec4 worldPos = ubo.model * vec4(inPosition, 1.0);

    gl_Position = ubo.proj * ubo.view * worldPos;
    fragLightClip = pc.lightSpace * worldPos;
    fragColor = inColor;
    fragTexCoord = inTexCoord;
}