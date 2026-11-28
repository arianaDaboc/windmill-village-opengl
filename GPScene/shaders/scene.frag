#version 410 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vTangent;
in vec2 vUV;
in vec4 vLightSpacePos;
in vec3 vLocalPos;

out vec4 FragColor;

struct DirLight   { vec3 direction; vec3 color; vec3 ambient; };
struct PointLight { vec3 position; vec3 color; float constant; float linear; float quadratic; };
struct SpotLight  { vec3 position; vec3 direction; vec3 color; float cutOff; float outerCutOff;
                    float constant; float linear; float quadratic; };

#define MAX_POINT 8
#define MAX_SPOT 2
uniform DirLight   uDir;
uniform PointLight uPoint[MAX_POINT];
uniform int        uNumPoint;
uniform SpotLight  uSpot[MAX_SPOT];
uniform int        uNumSpot;

uniform int   uMatType;
uniform sampler2D uAlbedo;
uniform sampler2D uNormalMap;
uniform vec3  uTint;
uniform float uSpecular;
uniform float uShininess;
uniform vec3  uEmissive;
uniform vec3  uHighlight;

uniform sampler2D uAlbedo2; uniform sampler2D uNormal2;
uniform sampler2D uAlbedo3; uniform sampler2D uNormal3;
uniform sampler2D uAlbedo4; uniform sampler2D uNormal4;
uniform sampler2D uSplat;
uniform float uTerrainSize;

uniform sampler2D uWaterNormal;
uniform sampler2DShadow uShadowMap;

uniform vec3  uViewPos;
uniform float uTime;
uniform bool  uUseNormalMap;
uniform bool  uUseTextures;
uniform bool  uFlatShading;
uniform bool  uShadowsOn;
uniform bool  uFogOn;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uWetness;
uniform vec3  uSkyZenith;
uniform vec3  uSkyHorizon;

float shadowFactor(vec3 N, vec3 L) {
    if (!uShadowsOn) return 1.0;
    vec3 p = vLightSpacePos.xyz / vLightSpacePos.w;
    p = p * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;

    float bias = max(0.0015 * (1.0 - dot(N, L)), 0.0004);
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));

    float sum = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            sum += texture(uShadowMap, vec3(p.xy + vec2(x, y) * texel, p.z - bias));
    return sum / 9.0;
}

vec3 blinnPhong(vec3 N, vec3 V, vec3 L, vec3 lightColor, vec3 albedo, float spec, float shin) {
    float diff = max(dot(N, L), 0.0);
    vec3 H = normalize(L + V);
    float s = pow(max(dot(N, H), 0.0), shin) * spec * step(0.0, dot(N, L));

    s *= (shin + 8.0) / 25.0;
    return lightColor * (albedo * diff + vec3(s));
}

vec3 shade(vec3 N, vec3 V, vec3 albedo, float spec, float shin, float ao) {
    vec3 L = normalize(-uDir.direction);
    float sh = dot(N, L) > 0.0 ? shadowFactor(normalize(vNormal), L) : 0.0;

    vec3 ambient = uDir.ambient * mix(vec3(0.45, 0.4, 0.35), vec3(1.0), N.y * 0.5 + 0.5) * albedo * ao;
    vec3 c = ambient + blinnPhong(N, V, L, uDir.color, albedo, spec, shin) * sh;

    for (int i = 0; i < uNumPoint; ++i) {
        vec3 d = uPoint[i].position - vWorldPos;
        float dist = length(d);
        if (dist > 30.0) continue;
        float att = smoothstep(30.0, 20.0, dist) / (uPoint[i].constant + uPoint[i].linear * dist + uPoint[i].quadratic * dist * dist);
        c += blinnPhong(N, V, d / dist, uPoint[i].color * att, albedo, spec, shin);
    }
    for (int i = 0; i < uNumSpot; ++i) {
        vec3 d = uSpot[i].position - vWorldPos;
        float dist = length(d);
        vec3 L2 = d / dist;
        float theta = dot(L2, normalize(-uSpot[i].direction));
        float eps = uSpot[i].cutOff - uSpot[i].outerCutOff;
        float cone = clamp((theta - uSpot[i].outerCutOff) / eps, 0.0, 1.0);
        if (cone <= 0.0) continue;
        float att = 1.0 / (uSpot[i].constant + uSpot[i].linear * dist + uSpot[i].quadratic * dist * dist);
        c += blinnPhong(N, V, L2, uSpot[i].color * att * cone, albedo, spec, shin);
    }
    return c;
}

vec3 applyFog(vec3 c, float dist) {
    if (!uFogOn) return c;

    float heightFactor = exp(-max(vWorldPos.y, 0.0) * 0.04);
    float f = 1.0 - exp(-pow(dist * uFogDensity, 2.0) * (0.35 + 0.65 * heightFactor));
    return mix(c, uFogColor, clamp(f, 0.0, 1.0));
}

mat3 tbn(vec3 N) {
    vec3 T = normalize(vTangent - N * dot(N, vTangent));
    vec3 B = cross(N, T);
    return mat3(T, B, N);
}

vec3 unpackNormal(vec4 s) { return normalize(s.xyz * 2.0 - 1.0); }

void main() {
    vec3 V = normalize(uViewPos - vWorldPos);
    float dist = length(uViewPos - vWorldPos);
    vec3 Ng = normalize(vNormal);
    if (dot(Ng, V) < 0.0) Ng = -Ng;
    if (uFlatShading) {

        vec3 fn = normalize(cross(dFdx(vWorldPos), dFdy(vWorldPos)));
        Ng = dot(fn, V) < 0.0 ? -fn : fn;
    }

    if (uMatType == 3) {
        FragColor = vec4(applyFog(uEmissive + uHighlight * 0.3, dist * 0.5), 1.0);
        return;
    }
    if (uMatType == 4) {

        float along = clamp(vLocalPos.y / max(uTint.x, 0.001), 0.0, 1.0);
        float edge = pow(abs(dot(normalize(vNormal), V)), 2.0);
        float a = (1.0 - along) * (1.0 - along) * edge * uSpecular;
        FragColor = vec4(uEmissive * a, a);
        return;
    }

    if (uMatType == 2) {
        vec2 uv = vWorldPos.xz * 0.15;
        vec3 n1 = unpackNormal(texture(uWaterNormal, uv + vec2(uTime * 0.03, uTime * 0.02)));
        vec3 n2 = unpackNormal(texture(uWaterNormal, uv * 1.7 - vec2(uTime * 0.025, -uTime * 0.035)));
        vec3 rip = vec3(0.0);
        if (uWetness > 0.0)
            rip = unpackNormal(texture(uWaterNormal, vWorldPos.xz * 1.3 + vec2(uTime * 0.5, uTime * 0.3))) * uWetness;
        vec3 n = normalize(Ng + vec3(n1.x + n2.x + rip.x, 0.0, n1.y + n2.y + rip.y) * 0.18);
        float fresnel = 0.03 + 0.97 * pow(1.0 - max(dot(n, V), 0.0), 5.0);
        vec3 R = reflect(-V, n);
        vec3 sky = mix(uSkyHorizon, uSkyZenith, clamp(R.y * 1.5, 0.0, 1.0));
        vec3 deep = vec3(0.01, 0.04, 0.05);
        vec3 lit = shade(n, V, deep * 2.0, 1.6, 400.0, 1.0);
        vec3 c = mix(lit, sky, fresnel);
        float alpha = mix(0.75, 1.0, fresnel);
        FragColor = vec4(applyFog(c, dist), alpha);
        return;
    }

    vec3 albedo;
    vec3 nTS = vec3(0, 0, 1);
    float spec = uSpecular, shin = uShininess, ao = 1.0;
    float wetMask = 1.0;

    if (uMatType == 1) {

        vec4 w = texture(uSplat, vWorldPos.xz / uTerrainSize + 0.5);
        float rockW = smoothstep(0.18, 0.35, 1.0 - normalize(vNormal).y);
        vec3 g = texture(uAlbedo, vUV).rgb;

        g *= clamp(0.6 + texture(uAlbedo, vUV * 0.083).g * 4.0, 0.6, 1.4);
        g = mix(g, g * vec3(1.35, 1.15, 0.6), w.g * 0.8);
        vec3 dcol = texture(uAlbedo2, vUV * 1.3).rgb;
        vec3 rcol = texture(uAlbedo3, vUV * 0.5).rgb;
        vec3 ccol = texture(uAlbedo4, vUV * 1.5).rgb;
        vec3 gn = unpackNormal(texture(uNormalMap, vUV));
        vec3 dn = unpackNormal(texture(uNormal2, vUV * 1.3));
        vec3 rn = unpackNormal(texture(uNormal3, vUV * 0.5));
        vec3 cn = unpackNormal(texture(uNormal4, vUV * 1.5));
        albedo = g; nTS = gn;
        albedo = mix(albedo, dcol, w.r); nTS = mix(nTS, dn, w.r);
        albedo = mix(albedo, ccol, w.b); nTS = mix(nTS, cn, w.b);
        albedo = mix(albedo, rcol, rockW); nTS = mix(nTS, rn, rockW);
        spec = mix(0.05, 0.25, max(w.r, w.b));
        wetMask = mix(0.25, 1.0, max(w.r, w.b));
        shin = 24.0;
        if (!uUseTextures) albedo = mix(vec3(0.25, 0.4, 0.15), vec3(0.45, 0.35, 0.25), max(w.r, rockW));
    } else {
        albedo = uUseTextures ? texture(uAlbedo, vUV).rgb * uTint : uTint * 0.6;
        nTS = unpackNormal(texture(uNormalMap, vUV));
    }

    vec3 N = Ng;
    if (uUseNormalMap && !uFlatShading && uUseTextures) N = normalize(tbn(Ng) * normalize(nTS));

    if (uWetness > 0.0) {
        float up = clamp(Ng.y, 0.0, 1.0);
        float wet = uWetness * (0.5 + 0.5 * up) * wetMask;
        if (uMatType != 1) wet *= clamp(uSpecular * 3.0, 0.3, 1.0);
        albedo *= mix(1.0, 0.55, wet);
        spec = mix(spec, max(spec, 0.9), wet);
        shin = mix(shin, 160.0, wet);
        if (uMatType == 1) N = normalize(mix(N, Ng, wet * 0.6));
    }

    vec3 c = shade(N, V, albedo, spec, shin, ao);
    c += uEmissive;
    c += uHighlight * (0.25 + 0.15 * sin(uTime * 6.0));
    FragColor = vec4(applyFog(c, dist), 1.0);
}
