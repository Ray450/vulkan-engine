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

const uint PUSH_FLAG_UNLIT = 0u;
const uint PUSH_FLAG_LIT   = 1u;

layout(push_constant) uniform PushConstants {
    uint flags;
} pushData;

#ifdef VERT
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec2 inTexCoord;
layout(location = 3) in vec3 inNormal;
layout(location = 4) in uint inObjectID;

layout(location = 0) out vec3 fragPos;
layout(location = 1) out vec4 fragColor;
layout(location = 2) out vec2 fragTexCoord;
layout(location = 3) out vec3 fragNormal;
layout(location = 4) flat out uint fragObjectID;

void main() {
    vec4 worldPos = ubo.model * vec4(
        inPosition + instances[gl_InstanceIndex].instanceOffsets.xyz,
        1.0);
    gl_Position = ubo.proj * ubo.view * worldPos;
    fragPos = inPosition;
    fragColor = inColor;
    fragTexCoord = inTexCoord;
    fragNormal = mat3(ubo.model) * inNormal;
    fragObjectID = inObjectID;
}
#endif

#ifdef FRAG
layout(binding = 1) uniform sampler2DArray texSampler;

layout(location = 0) in vec3 fragPos;
layout(location = 1) in vec4 fragColor;
layout(location = 2) in vec2 fragTexCoord;
layout(location = 3) in vec3 fragNormal;
layout(location = 4) flat in uint fragObjectID;

layout(location = 0) out vec4 outColor;

void main() {
    vec4 baseColor = texture(texSampler, vec3(fragTexCoord, float(fragObjectID))) * fragColor;
    float shade = 1.0;

    if ((pushData.flags & PUSH_FLAG_LIT) != 0u) {
        float normSq = dot(fragNormal, fragNormal);
        if (normSq > 1e-4 && dot(ubo.light.xyz, ubo.light.xyz) > 1e-4) {
            vec3 N = fragNormal * inversesqrt(normSq);
            vec3 L = normalize(ubo.light.xyz);
            float diff = max(dot(N, L), 0.0);
            shade = clamp(ubo.light.w + (1.0 - ubo.light.w) * diff, 0.0, 1.0);
        }
    }

    outColor = vec4(baseColor.rgb * shade, baseColor.a);
    if (outColor.a == 0.0) {
        discard;
    }
}
#endif
