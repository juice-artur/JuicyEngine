#version 450

layout(binding = 1) uniform sampler2D texSampler;

layout(push_constant) uniform PushConstants {
    uint objectID;
} pc;

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;
layout(location = 1) out uint outObjectID;

void main() {
     outColor = texture(texSampler, fragTexCoord);
     outObjectID = pc.objectID;
}