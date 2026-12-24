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
    const vec2 texel = 1.0 / vec2(textureSize(uTexture, 0));
    const float alpha = texture(uTexture, vUV).a;

    float neighborhood = alpha;
    for (int y = -2; y <= 2; ++y) {
        for (int x = -2; x <= 2; ++x) {
            const vec2 uv = clamp(vUV + vec2(float(x), float(y)) * texel * 1.4,
                                  vec2(0.0), vec2(1.0));
            neighborhood = max(neighborhood, texture(uTexture, uv).a);
        }
    }
    const float outline = clamp(neighborhood - alpha, 0.0, 1.0) * 0.9;
    // white light does not disappear on the white background.
    const vec3 tint = mix(pc.color.rgb, vec3(0.95, 0.65, 0.12), 0.65);
    const float core = alpha * pc.color.a;
    const float outA = core + outline * (1.0 - core);
    const vec3 dark = vec3(0.10, 0.09, 0.08);
    const vec3 rgb = outA > 0.0001
        ? (tint * core + dark * outline * (1.0 - core)) / outA
        : dark;

    outColor = vec4(rgb, outA);
    outObjectID = pc.objectID;
}
