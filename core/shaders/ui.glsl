#version 450

layout(binding = 0) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec2 iResolution;
    float iTime;
    float padding;
    vec4 light;
    mat4 lightView;
    mat4 lightProj;
} ubo;

struct InstanceData {
    vec4 instanceOffsets;
};

layout(binding = 2) readonly buffer InstanceBuffer {
    InstanceData instances[];
};

#ifdef VERT
layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec2 inDimensions;
layout(location = 4) in vec2 inLocalUV;

layout(location = 0) out vec4 fragColor;
layout(location = 1) out vec2 fragTexCoord;
layout(location = 2) out vec2 fragDimensions;
layout(location = 3) out vec2 fragLocalUV;

void main() {
    gl_Position = ubo.proj * ubo.view * ubo.model * vec4(
        inPosition + instances[gl_InstanceIndex].instanceOffsets.xy,
        0.0,
        1.0);

    fragColor = inColor;
    fragTexCoord = inTexCoord;
    fragDimensions = inDimensions;
    fragLocalUV = inLocalUV;
}
#endif

#ifdef FRAG
layout(binding = 1) uniform sampler2D texSampler;

layout(location = 0) in vec4 fragColor;
layout(location = 1) in vec2 fragTexCoord;
layout(location = 2) in vec2 fragDimensions;
layout(location = 3) in vec2 fragLocalUV;

layout(location = 0) out vec4 outColor;

float sdRoundedBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + vec2(r);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
    if (fragDimensions.x <= 0.0 || fragDimensions.y <= 0.0) {
        vec4 texColor = texture(texSampler, fragTexCoord);
        outColor = texColor * fragColor;
        if (outColor.a < 0.01) discard;
    } else {
        vec2 centerPos = (fragLocalUV - 0.5) * fragDimensions;
        float cornerRadius = min(12.0, min(fragDimensions.x, fragDimensions.y) * 0.5);
        vec2 halfSize = fragDimensions * 0.5;

        float d = sdRoundedBox(centerPos, halfSize, cornerRadius);
        float alpha = 1.0 - smoothstep(-1.0, 1.0, d);

        if (alpha <= 0.0) discard;

        float borderDist = abs(d);
        float borderAlpha = 1.0 - smoothstep(0.0, 2.0, borderDist);
        vec3 borderColor = mix(fragColor.rgb, vec3(1.0), 0.15);

        vec3 finalColor = mix(fragColor.rgb, borderColor, borderAlpha * 0.5);

        outColor = vec4(finalColor, fragColor.a * alpha);
    }
}
#endif
