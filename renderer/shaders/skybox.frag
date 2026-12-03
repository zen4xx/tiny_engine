#version 450
layout(location = 0) in vec3 fragDir;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 5) uniform sampler2D skyboxSampler;

const float PI = 3.14159265359;

vec2 VectorToLatLong(vec3 dir) {
    vec2 uv;
    uv.x = atan(dir.z, dir.x) * (0.5 / PI) + 0.5;
    uv.y = 0.5 - asin(clamp(dir.y, -1.0, 1.0)) * (1.0 / PI);
    uv.y = 1 - uv.y;
    return uv;
}

vec3 ACESFilm(vec3 x) {
    float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x*(a*x+b))/(x*(c*x+d)+e), 0.0, 1.0);
}

void main() {
    vec3 color = textureLod(skyboxSampler, VectorToLatLong(normalize(fragDir)), 0.0).rgb;

#ifdef TONE_MAPPING_ACES
    color = ACESFilm(color);
#elif defined(TONE_MAPPING)
    color = color / (color + vec3(1.0));
#endif
#ifdef GAMMA_CORRECTION
    color = pow(color, vec3(1.0 / 2.2));
#endif
    outColor = vec4(color, 1.0);
}