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
layout(location = 1) in vec4 inColor;

layout(location = 0) out vec4 fragColor;

void main() {
    gl_Position = ubo.proj * ubo.view * ubo.model * vec4(inPosition, 1.0);
    fragColor = inColor;
}
#endif

#ifdef FRAG
layout(location = 0) in vec4 fragColor;

layout(location = 0) out vec4 outColor;

void main() {
    if (fragColor.a == 0.0) {
        discard;
    }
    outColor = fragColor;
}
#endif
