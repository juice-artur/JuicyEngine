#version 450

layout(set = 0, binding = 0) uniform sampler2D uTexture;

layout(push_constant) uniform FragmentPush {
    layout(offset = 64) vec4 color;
    layout(offset = 84) uint objectID;
} pc;

layout(location = 0) in vec2 vUV;

layout(location = 0) out vec4 outColor;
layout(location = 1) out uint outObjectID;

void main() {
    outColor = texture(uTexture, vUV) * pc.color;
    outObjectID = pc.objectID;
}
