#version 410 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aTangent;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat3 uNormalMat;
uniform mat4 uLightSpace;
uniform float uTime;
uniform vec3  uWind;
uniform float uSway;
uniform float uSwayBaseY;
uniform int   uMatType;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vTangent;
out vec2 vUV;
out vec4 vLightSpacePos;
out vec3 vLocalPos;

vec3 windOffset(vec3 wp) {
    float h = max(wp.y - uSwayBaseY, 0.0);
    float phase = dot(wp.xz, vec2(0.11, 0.17));

    float gust = 0.55 + 0.35 * sin(uTime * 1.7 + phase) + 0.15 * sin(uTime * 4.3 + phase * 3.1);
    float flutter = 0.03 * sin(uTime * 9.0 + dot(wp, vec3(1.3, 2.1, 1.7)));
    vec3 dir = vec3(uWind.x, 0.0, uWind.z);
    return (dir * gust * h * h * 0.012 + vec3(flutter * length(dir))) * uSway;
}

float waveHeight(vec2 p) {
    return 0.05 * sin(dot(p, vec2(0.8, 0.6)) * 1.7 + uTime * 1.9)
         + 0.03 * sin(dot(p, vec2(-0.5, 0.9)) * 2.9 + uTime * 2.7)
         + 0.015 * sin(dot(p, vec2(0.95, -0.3)) * 5.3 + uTime * 4.1);
}

void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vec3 n = normalize(uNormalMat * aNormal);
    vec3 t = normalize(mat3(uModel) * aTangent);

    if (uSway > 0.0) world.xyz += windOffset(world.xyz);

    if (uMatType == 2) {

        float strength = 0.6 + length(uWind) * 1.5;
        world.y += waveHeight(world.xz) * strength;
        float e = 0.05;
        float hx = (waveHeight(world.xz + vec2(e, 0)) - waveHeight(world.xz - vec2(e, 0))) / (2.0 * e) * strength;
        float hz = (waveHeight(world.xz + vec2(0, e)) - waveHeight(world.xz - vec2(0, e))) / (2.0 * e) * strength;
        n = normalize(vec3(-hx, 1.0, -hz));
        t = normalize(vec3(1.0, hx, 0.0));
    }

    vWorldPos = world.xyz;
    vNormal = n;
    vTangent = t;
    vUV = aUV;
    vLocalPos = aPos;
    vLightSpacePos = uLightSpace * world;
    gl_Position = uProj * uView * world;
}
