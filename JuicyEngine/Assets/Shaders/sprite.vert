#version 450

layout(set = 0, binding = 1) uniform CameraUBO {
    mat4 view;
    mat4 proj;
} camera;

layout(push_constant) uniform VertexPush {
    layout(offset = 0) mat4 model;
    layout(offset = 80) uint billboard;
} pc;

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec2 inUV;

layout(location = 0) out vec2 vUV;

void main() {
    vec3 worldPos;
    if (pc.billboard != 0u) {
        vec3 right = vec3(camera.view[0][0], camera.view[1][0], camera.view[2][0]);
        vec3 up    = vec3(camera.view[0][1], camera.view[1][1], camera.view[2][1]);
        float scaleX = length(pc.model[0].xyz);
        float scaleY = length(pc.model[1].xyz);
        worldPos = pc.model[3].xyz + right * (inPosition.x * scaleX) + up * (inPosition.y * scaleY);
    } else {
        worldPos = (pc.model * vec4(inPosition, 0.0, 1.0)).xyz;
    }

    gl_Position = camera.proj * camera.view * vec4(worldPos, 1.0);
    vUV = inUV;
}
