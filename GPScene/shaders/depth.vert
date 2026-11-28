#version 410 core

layout(location = 0) in vec3 aPos;
uniform mat4 uModel;
uniform mat4 uLightSpace;
uniform float uTime;
uniform vec3  uWind;
uniform float uSway;
uniform float uSwayBaseY;

vec3 windOffset(vec3 wp) {
    float h = max(wp.y - uSwayBaseY, 0.0);
    float phase = dot(wp.xz, vec2(0.11, 0.17));
    float gust = 0.55 + 0.35 * sin(uTime * 1.7 + phase) + 0.15 * sin(uTime * 4.3 + phase * 3.1);
    float flutter = 0.03 * sin(uTime * 9.0 + dot(wp, vec3(1.3, 2.1, 1.7)));
    vec3 dir = vec3(uWind.x, 0.0, uWind.z);
    return (dir * gust * h * h * 0.012 + vec3(flutter * length(dir))) * uSway;
}

void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    if (uSway > 0.0) world.xyz += windOffset(world.xyz);
    gl_Position = uLightSpace * world;
}
