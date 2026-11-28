#version 410 core

in vec2 vUV;
out vec4 FragColor;
uniform sampler2D uHDR;
uniform sampler2D uBloom;
uniform float uExposure;
uniform float uBloomStrength;

vec3 aces(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 hdr = texture(uHDR, vUV).rgb + texture(uBloom, vUV).rgb * uBloomStrength;
    vec3 c = aces(hdr * uExposure);
    c = pow(c, vec3(1.0 / 2.2));
    vec2 q = vUV - 0.5;
    c *= 1.0 - dot(q, q) * 0.45;
    FragColor = vec4(c, 1.0);
}
