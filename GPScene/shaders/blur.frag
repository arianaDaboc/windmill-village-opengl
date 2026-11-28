#version 410 core

in vec2 vUV;
out vec4 FragColor;
uniform sampler2D uImage;
uniform vec2 uDirection;
void main() {
    float w[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 c = texture(uImage, vUV).rgb * w[0];
    for (int i = 1; i < 5; ++i) {
        c += texture(uImage, vUV + uDirection * float(i) * 1.5).rgb * w[i];
        c += texture(uImage, vUV - uDirection * float(i) * 1.5).rgb * w[i];
    }
    FragColor = vec4(c, 1.0);
}
