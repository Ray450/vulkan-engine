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

#ifdef VERT
layout(location = 0) in vec3 inPosition;

layout(location = 0) out vec3 fragPos;

void main() {
    // Strip translation from view so skybox stays at infinity
    mat4 viewNoTranslation = mat4(mat3(ubo.view));
    vec4 pos = ubo.proj * viewNoTranslation * vec4(inPosition, 1.0);

    // xyww trick: depth always resolves to 1.0
    gl_Position = pos.xyww;
    fragPos = inPosition;
}
#endif

#ifdef FRAG
layout(binding = 1) uniform samplerCube texSampler;

layout(location = 0) in vec3 fragPos;

layout(location = 0) out vec4 outColor;

void main() {
    outColor = texture(texSampler, fragPos);
}
#endif
