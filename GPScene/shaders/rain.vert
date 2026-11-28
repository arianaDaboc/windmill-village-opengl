#version 410 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in float aAlpha;
uniform mat4 uViewProj;
uniform vec3 uViewPos;
uniform float uPointScale;
out float vAlpha;
void main() {
    vAlpha = aAlpha;
    gl_Position = uViewProj * vec4(aPos, 1.0);
    float d = length(aPos - uViewPos);
    gl_PointSize = clamp(uPointScale / max(d, 0.5), 1.0, 12.0);
}
