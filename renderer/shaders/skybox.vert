#version 450
layout(location = 0) out vec3 fragDir;

layout(set = 0, binding = 0) uniform UniformBufferObject {
    mat4 view;
    mat4 proj;
} ubo;

void main() {
    vec2 ndc = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 1.0, 1.0);

    vec4 v = inverse(ubo.proj) * vec4(ndc, 1.0, 1.0);
    fragDir = mat3(inverse(ubo.view)) * (v.xyz / v.w);
}