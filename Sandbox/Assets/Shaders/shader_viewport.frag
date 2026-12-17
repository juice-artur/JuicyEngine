#version 450

layout(set = 0, binding = 1) uniform sampler2D texSampler;

layout(push_constant) uniform PushConstants {
    uint objectID;
} pc;

layout(location = 1) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;
layout(location = 1) out uint outObjectID;

layout(set = 0, binding = 2) uniform sampler2DShadow shadowMap;
layout(location = 2) in vec4 fragLightClip;

float shadowVisibility(vec4 lightClip) {
    if (lightClip.w <= 0.0)
    return 1.0;

    vec3 ndc = lightClip.xyz / lightClip.w;
    vec2 uv = ndc.xy * 0.5 + 0.5;

    if (any(lessThan(uv, vec2(0.0))) ||
        any(greaterThan(uv, vec2(1.0))) ||
        ndc.z < 0.0 || ndc.z > 1.0)
    return 1.0;

    return texture(shadowMap, vec3(uv, ndc.z));
}

void main() {
    vec4 albedo = texture(texSampler, fragTexCoord);
    float visibility = shadowVisibility(fragLightClip);

    outColor = vec4(albedo.rgb * mix(0.35, 1.0, visibility), albedo.a);
    outObjectID = pc.objectID;
}