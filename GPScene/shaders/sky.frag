#version 410 core

in vec2 vUV;
out vec4 FragColor;

uniform mat4 uInvViewProj;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uZenith;
uniform vec3 uHorizon;
uniform float uNight;
uniform float uCloudCover;
uniform float uTime;
uniform vec2  uWind;
uniform bool  uFogOn;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uFlash;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) { s += a * noise(p); p *= 2.03; a *= 0.5; }
    return s;
}

void main() {
    vec4 ndc = vec4(vUV * 2.0 - 1.0, 1.0, 1.0);
    vec4 w = uInvViewProj * ndc;
    vec3 dir = normalize(w.xyz / w.w);

    float h = clamp(dir.y, 0.0, 1.0);
    vec3 col = mix(uHorizon, uZenith, pow(h, 0.45));
    if (dir.y < 0.0) col = uHorizon * 0.6;

    float sd = max(dot(dir, normalize(uSunDir)), 0.0);
    col += uSunColor * pow(sd, 8.0) * 0.25;
    col += uSunColor * smoothstep(0.9993, 0.9997, sd) * 8.0;

    if (uNight > 0.0 && dir.y > 0.0) {
        vec2 sp = dir.xz / (dir.y + 0.3) * 120.0;
        float st = step(0.997, hash(floor(sp))) * (0.5 + 0.5 * sin(uTime * 3.0 + hash(floor(sp) + 7.0) * 30.0));
        col += vec3(st) * smoothstep(0.6, 1.0, uNight) * (1.0 - uCloudCover) * 1.5;
    }

    if (dir.y > 0.0) {
        vec2 cp = dir.xz / (dir.y + 0.08) * 1.4 + uWind * uTime * 0.03;
        float c = fbm(cp);
        float cover = mix(0.62, 0.25, uCloudCover);
        float a = smoothstep(cover, cover + 0.3, c) * smoothstep(0.0, 0.15, dir.y);
        vec3 cloudCol = mix(uHorizon * 1.1, vec3(0.25), uCloudCover * 0.6) + uSunColor * pow(sd, 4.0) * 0.3;
        col = mix(col, cloudCol, a * 0.9);
    }
    col += vec3(0.7, 0.75, 0.9) * uFlash;

    if (uFogOn) {

        float f = clamp(uFogDensity * 30.0, 0.15, 0.9) * (1.0 - smoothstep(0.0, 0.35, dir.y));
        if (dir.y < 0.0) f = 1.0;
        col = mix(col, uFogColor, f);
    }
    FragColor = vec4(col, 1.0);
}
