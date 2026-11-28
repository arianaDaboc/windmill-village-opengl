#version 410 core
in float vAlpha;
out vec4 FragColor;
uniform vec3 uColor;
uniform bool uIsPoint;
void main() {
    float a = vAlpha;
    if (uIsPoint) {

        vec2 p = gl_PointCoord * 2.0 - 1.0;
        float r = length(p);
        if (r > 1.0) discard;
        a *= smoothstep(1.0, 0.7, r) * smoothstep(0.2, 0.6, r);
    }
    FragColor = vec4(uColor, a);
}
