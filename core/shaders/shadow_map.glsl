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

const uint PUSH_FLAG_UNLIT       = 0u;
const uint PUSH_FLAG_LIT         = 1u;
const uint PUSH_FLAG_SHADOW_PASS = 2u;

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
layout(location = 5) out vec4 fragPosLightSpace;

void main() {
    fragColor = inColor;
    fragTexCoord = inTexCoord;
    fragNormal = mat3(ubo.model) * inNormal;
    fragPos = inPosition;
    fragObjectID = inObjectID;

    vec3 offset = instances[gl_InstanceIndex].instanceOffsets.xyz;
    vec4 worldPos = ubo.model * vec4(inPosition + offset, 1.0);

    if ((pushData.flags & PUSH_FLAG_SHADOW_PASS) != 0u) {
        gl_Position = ubo.lightProj * ubo.lightView * worldPos;
        fragPosLightSpace = vec4(0.0);
        return;
    }

    gl_Position = ubo.proj * ubo.view * worldPos;
    fragPosLightSpace = ubo.lightProj * ubo.lightView * worldPos;
}
#endif

#ifdef FRAG
layout(binding = 1) uniform sampler2D texSampler;
layout(binding = 3) uniform sampler2D shadowMap;

layout(location = 0) in vec3 fragPos;
layout(location = 1) in vec4 fragColor;
layout(location = 2) in vec2 fragTexCoord;
layout(location = 3) in vec3 fragNormal;
layout(location = 4) flat in uint fragObjectID;
layout(location = 5) in vec4 fragPosLightSpace;

layout(location = 0) out vec4 outColor;

float calculateShadow(vec4 fragLight, vec3 normal, vec3 lightDir) {
    vec3 proj = fragLight.xyz / fragLight.w;
    proj.xy = proj.xy * 0.5 + 0.5;

    if (proj.z > 1.0 || proj.z < 0.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) {
        return 0.0;
    }

    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.001);
    float currentDepth = proj.z;
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, proj.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main() {
    vec4 texColor = texture(texSampler, fragTexCoord);
    vec4 baseColor = texColor * fragColor;

    float shade = 1.0;
    if ((pushData.flags & PUSH_FLAG_LIT) != 0u) {
        float normSq = dot(fragNormal, fragNormal);
        if (normSq > 1e-4 && dot(ubo.light.xyz, ubo.light.xyz) > 1e-4) {
            vec3 N = fragNormal * inversesqrt(normSq);
            vec3 L = normalize(ubo.light.xyz);
            float diff = max(dot(N, L), 0.0);
            float shadow = calculateShadow(fragPosLightSpace, N, L);
            shade = clamp(ubo.light.w + (1.0 - ubo.light.w) * diff * (1.0 - shadow), 0.0, 1.0);
        }
    }

    outColor = vec4(baseColor.rgb * shade, baseColor.a);
    if (outColor.a == 0.0) {
        discard;
    }
}
#endif
