#include "Texture.h"
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <fstream>

#ifndef GL_TEXTURE_MAX_ANISOTROPY
#define GL_TEXTURE_MAX_ANISOTROPY 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY
#define GL_MAX_TEXTURE_MAX_ANISOTROPY 0x84FF
#endif

namespace Tex {

static std::vector<GLuint> g_mipTextures;
static int g_filter = ANISOTROPIC;

const char* filterName(int f) {
    static const char* n[] = { "Nearest (no mipmaps)", "Bilinear (no mipmaps)", "Trilinear mipmaps", "Trilinear + 16x anisotropic" };
    return n[f % FILTER_COUNT];
}

static void applyFilter(GLuint t, int mode) {
    glBindTexture(GL_TEXTURE_2D, t);
    float maxAniso = 1.0f;
    if (GLAD_GL_EXT_texture_filter_anisotropic || GLAD_GL_ARB_texture_filter_anisotropic)
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxAniso);
    switch (mode) {
    case NEAREST:   glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); break;
    case BILINEAR:  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); break;
    default:        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); break;
    }
    if (maxAniso > 1.0f)
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY, mode == ANISOTROPIC ? glm::min(16.0f, maxAniso) : 1.0f);
}

void setFilterMode(int mode) {
    g_filter = mode;
    for (GLuint t : g_mipTextures) applyFilter(t, mode);
}

GLuint create(int w, int h, const std::vector<unsigned char>& rgba, bool srgb, bool repeat) {
    GLuint t; glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (repeat) { g_mipTextures.push_back(t); applyFilter(t, g_filter); }
    else applyFilter(t, TRILINEAR);
    return t;
}

GLuint solid(glm::vec3 c) {
    std::vector<unsigned char> d = { (unsigned char)(c.r * 255), (unsigned char)(c.g * 255), (unsigned char)(c.b * 255), 255 };
    return create(1, 1, d, true);
}
GLuint flatNormal() {
    std::vector<unsigned char> d = { 128, 128, 255, 255 };
    return create(1, 1, d, false);
}

float hash2(int x, int y, int seed) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / float(0xFFFFFF);
}
static inline int wrapi(int a, int p) { int r = a % p; return r < 0 ? r + p : r; }
float noise(float x, float y, int px, int py, int seed) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - xi, fy = y - yi;
    float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    int x0 = wrapi(xi, px), x1 = wrapi(xi + 1, px), y0 = wrapi(yi, py), y1 = wrapi(yi + 1, py);
    float a = hash2(x0, y0, seed), b = hash2(x1, y0, seed), c = hash2(x0, y1, seed), d = hash2(x1, y1, seed);
    return glm::mix(glm::mix(a, b, u), glm::mix(c, d, u), v);
}
float noise(float x, float y, int period, int seed) { return noise(x, y, period, period, seed); }
float fbm(float x, float y, int oct, int px, int py, int seed) {
    float sum = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; ++i) {
        sum += amp * noise(x, y, px, py, seed + i * 17);
        norm += amp; amp *= 0.5f; x *= 2; y *= 2; px *= 2; py *= 2;
    }
    return sum / norm;
}
float fbm(float x, float y, int oct, int period, int seed) { return fbm(x, y, oct, period, period, seed); }

struct Img {
    int w, h; std::vector<glm::vec3> col; std::vector<float> height;
    Img(int s) : w(s), h(s), col(s * s), height(s * s, 0.0f) {}
};

static std::vector<unsigned char> toRGBA(const std::vector<glm::vec3>& c) {
    std::vector<unsigned char> d(c.size() * 4);
    for (size_t i = 0; i < c.size(); ++i) {
        glm::vec3 v = glm::clamp(c[i], 0.0f, 1.0f);
        d[i * 4 + 0] = (unsigned char)(v.r * 255 + 0.5f);
        d[i * 4 + 1] = (unsigned char)(v.g * 255 + 0.5f);
        d[i * 4 + 2] = (unsigned char)(v.b * 255 + 0.5f);
        d[i * 4 + 3] = 255;
    }
    return d;
}

static GLuint normalFromHeight(const Img& im, float strength) {
    std::vector<glm::vec3> n(im.w * im.h);
    for (int y = 0; y < im.h; ++y)
        for (int x = 0; x < im.w; ++x) {
            auto H = [&](int xx, int yy) { return im.height[wrapi(yy, im.h) * im.w + wrapi(xx, im.w)]; };
            float dx = (H(x + 1, y) - H(x - 1, y)) * strength;
            float dy = (H(x, y + 1) - H(x, y - 1)) * strength;
            glm::vec3 nn = glm::normalize(glm::vec3(-dx, -dy, 1.0f));
            n[y * im.w + x] = nn * 0.5f + 0.5f;
        }
    return create(im.w, im.h, toRGBA(n), false);
}

static GLuint tryLoadFile(const char* name) {
    const char* exts[] = { ".png", ".jpg" };
    for (auto e : exts) {
        std::string p = findAsset(std::string("textures/") + name + e);
        std::ifstream test(p); if (!test) continue;
        int w, h, c;
        unsigned char* data = stbi_load(p.c_str(), &w, &h, &c, 4);
        if (!data) continue;
        std::vector<unsigned char> v(data, data + w * h * 4);
        stbi_image_free(data);
        std::printf("  loaded texture file %s (%dx%d)\n", p.c_str(), w, h);
        return create(w, h, v, true);
    }
    return 0;
}

static TextureSet finish(const char* name, Img& im, float normalStrength) {
    TextureSet t;
    t.albedo = tryLoadFile(name);
    if (!t.albedo) t.albedo = create(im.w, im.h, toRGBA(im.col), true);
    t.normal = normalFromHeight(im, normalStrength);
    return t;
}

TextureSet grass(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float large = fbm(u * 4, v * 4, 5, 4, 11);
        float blades = fbm(u * 64, v * 64, 3, 64, 12);
        float streak = noise(u * 256, v * 48, 256, 48, 13);
        glm::vec3 dark(0.09f, 0.16f, 0.05f), light(0.25f, 0.34f, 0.12f), dry(0.38f, 0.36f, 0.18f);
        glm::vec3 c = glm::mix(dark, light, glm::smoothstep(0.3f, 0.8f, blades * 0.6f + streak * 0.4f));
        c = glm::mix(c, dry, glm::smoothstep(0.55f, 0.8f, large) * 0.25f);
        c *= 0.9f + 0.2f * large;
        im.col[y * s + x] = c;
        im.height[y * s + x] = blades * 0.6f + streak * 0.4f;
    }
    return finish("grass", im, 3.0f);
}

TextureSet dirt(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float n = fbm(u * 8, v * 8, 6, 8, 21);
        float pebble = noise(u * 48, v * 48, 48, 22);
        float peb = glm::smoothstep(0.76f, 0.84f, pebble) * 0.8f;
        glm::vec3 c = glm::mix(glm::vec3(0.25f, 0.18f, 0.11f), glm::vec3(0.42f, 0.32f, 0.21f), n);
        c = glm::mix(c, glm::vec3(0.40f, 0.37f, 0.33f) * (0.8f + 0.4f * n), peb);
        im.col[y * s + x] = c;
        im.height[y * s + x] = n * 0.5f + peb * 0.8f;
    }
    return finish("dirt", im, 4.0f);
}

TextureSet rock(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float n = fbm(u * 4, v * 4, 7, 4, 31);
        float ridge = 1.0f - std::fabs(fbm(u * 6, v * 6, 4, 6, 32) * 2.0f - 1.0f);
        float crack = glm::smoothstep(0.92f, 0.98f, ridge);
        glm::vec3 c = glm::mix(glm::vec3(0.28f, 0.27f, 0.25f), glm::vec3(0.55f, 0.53f, 0.50f), n);
        c = glm::mix(c, glm::vec3(0.2f, 0.25f, 0.12f), glm::smoothstep(0.6f, 0.7f, fbm(u * 5, v * 5, 3, 5, 33)) * 0.5f);
        c *= 1.0f - crack * 0.6f;
        im.col[y * s + x] = c;
        im.height[y * s + x] = n - crack * 0.5f;
    }
    return finish("rock", im, 6.0f);
}

TextureSet brick(int s) {
    Img im(s);
    const int rows = 16, cols = 8;
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float fy = v * rows; int row = (int)fy;
        float fx = u * cols + (row % 2 ? 0.5f : 0.0f); int col = (int)std::floor(fx);
        float lx = fx - col, ly = fy - row;
        float mortarW = 0.06f;
        float edge = glm::min(glm::min(lx, 1 - lx) * 2.0f, glm::min(ly, 1 - ly));
        float isBrick = glm::smoothstep(mortarW * 0.5f, mortarW, edge);
        float r = hash2(wrapi(col, cols), row, 41);
        float grime = fbm(u * 16, v * 16, 4, 16, 42);
        glm::vec3 b = glm::mix(glm::vec3(0.45f, 0.16f, 0.10f), glm::vec3(0.62f, 0.30f, 0.18f), r);
        b *= 0.75f + 0.45f * grime;
        glm::vec3 m = glm::vec3(0.55f, 0.52f, 0.47f) * (0.8f + 0.3f * grime);
        im.col[y * s + x] = glm::mix(m, b, isBrick);
        im.height[y * s + x] = isBrick * (0.8f + 0.2f * grime);
    }
    return finish("brick", im, 5.0f);
}

TextureSet roofTiles(int s) {
    Img im(s);
    const int rows = 10, cols = 8;
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float fy = v * rows; int row = (int)fy; float ly = fy - row;
        float fx = u * cols + (row % 2 ? 0.5f : 0.0f); int col = (int)std::floor(fx); float lx = fx - col;
        float curve = std::sin(lx * glm::pi<float>());
        float overlap = glm::smoothstep(0.0f, 0.15f, ly);
        float r = hash2(wrapi(col, cols), row, 51);
        float n = fbm(u * 12, v * 12, 4, 12, 52);
        glm::vec3 c = glm::mix(glm::vec3(0.40f, 0.13f, 0.07f), glm::vec3(0.58f, 0.25f, 0.14f), r);
        c *= (0.55f + 0.45f * curve) * (0.5f + 0.5f * overlap) * (0.8f + 0.35f * n);
        c = glm::mix(c, glm::vec3(0.18f, 0.2f, 0.1f), glm::smoothstep(0.65f, 0.8f, n) * 0.5f);
        im.col[y * s + x] = c;
        im.height[y * s + x] = curve * 0.6f + overlap * 0.4f + n * 0.1f;
    }
    return finish("roof", im, 6.0f);
}

TextureSet woodPlanks(int s) {
    Img im(s);
    const int planks = 4;
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float fx = u * planks; int p = (int)fx; float lx = fx - p;
        float r = hash2(p, 0, 61);
        float warp = fbm(u * 4, v * 2, 4, 4, 2, 62 + p);
        float grain = 0.5f + 0.5f * std::sin((lx * 12.0f + warp * 6.0f + r * 10.0f) * glm::pi<float>() * 2.0f);
        float fine = noise(u * 256, v * 16, 256, 16, 63);
        float gap = glm::smoothstep(0.0f, 0.03f, lx) * glm::smoothstep(0.0f, 0.03f, 1 - lx);
        glm::vec3 c = glm::mix(glm::vec3(0.30f, 0.18f, 0.09f), glm::vec3(0.52f, 0.35f, 0.19f), grain * 0.6f + fine * 0.4f);
        c *= (0.75f + 0.4f * r) * (0.3f + 0.7f * gap);
        im.col[y * s + x] = c;
        im.height[y * s + x] = gap * (0.8f + 0.2f * grain);
    }
    return finish("wood", im, 4.0f);
}

TextureSet bark(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float n = fbm(u * 16, v * 2, 5, 16, 2, 71);
        float ridges = 1.0f - std::fabs(noise(u * 24 + n * 3, v * 3, 24, 3, 72) * 2 - 1);
        glm::vec3 c = glm::mix(glm::vec3(0.12f, 0.08f, 0.05f), glm::vec3(0.35f, 0.27f, 0.2f), ridges * 0.7f + n * 0.3f);
        im.col[y * s + x] = c;
        im.height[y * s + x] = ridges;
    }
    return finish("bark", im, 6.0f);
}

TextureSet leaves(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float clump = fbm(u * 6, v * 6, 4, 6, 81);
        float leaf = fbm(u * 24, v * 24, 3, 24, 82);
        float t = glm::smoothstep(0.25f, 0.75f, leaf * 0.55f + clump * 0.45f);
        glm::vec3 c = glm::mix(glm::vec3(0.07f, 0.15f, 0.04f), glm::vec3(0.17f, 0.30f, 0.08f), t);
        c = glm::mix(c, glm::vec3(0.26f, 0.30f, 0.09f), glm::smoothstep(0.62f, 0.85f, clump) * 0.25f);
        im.col[y * s + x] = c;
        im.height[y * s + x] = leaf * 0.6f + clump * 0.4f;
    }
    return finish("leaves", im, 1.5f);
}

TextureSet plaster(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float n = fbm(u * 8, v * 8, 6, 8, 91);
        float stain = fbm(u * 2, v * 6, 4, 2, 6, 92);
        glm::vec3 c = glm::vec3(0.80f, 0.76f, 0.68f) * (0.85f + 0.2f * n);
        c = glm::mix(c, glm::vec3(0.55f, 0.52f, 0.45f), glm::smoothstep(0.5f, 0.85f, stain) * 0.3f);
        im.col[y * s + x] = c;
        im.height[y * s + x] = n;
    }
    return finish("plaster", im, 2.0f);
}

TextureSet metal(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float brushed = noise(u * 4, v * 128, 4, 128, 101);
        float rust = glm::smoothstep(0.6f, 0.75f, fbm(u * 6, v * 6, 5, 6, 102));
        glm::vec3 c = glm::vec3(0.20f, 0.21f, 0.22f) * (0.8f + 0.4f * brushed);
        c = glm::mix(c, glm::vec3(0.35f, 0.16f, 0.06f), rust);
        im.col[y * s + x] = c;
        im.height[y * s + x] = brushed * 0.3f + rust * 0.5f;
    }
    return finish("metal", im, 2.0f);
}

TextureSet cloth(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        float wx = std::sin(u * 128 * glm::pi<float>()), wy = std::sin(v * 128 * glm::pi<float>());
        float weave = 0.5f + 0.25f * (wx * (wy > 0 ? 1.0f : -1.0f)) + 0.25f * wy;
        float dirtN = fbm(u * 4, v * 4, 5, 4, 111);
        glm::vec3 c = glm::vec3(0.78f, 0.72f, 0.60f) * (0.8f + 0.2f * weave);
        c *= 0.7f + 0.4f * dirtN;
        im.col[y * s + x] = c;
        im.height[y * s + x] = weave;
    }
    return finish("cloth", im, 1.5f);
}

TextureSet cobble(int s) {

    Img im(s);
    const int cells = 8;
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s * cells, v = (float)y / s * cells;
        int cx = (int)u, cy = (int)v;
        float d1 = 10, d2 = 10; int best = 0;
        for (int j = -1; j <= 1; ++j) for (int i = -1; i <= 1; ++i) {
            int gx = cx + i, gy = cy + j;
            float px = gx + 0.2f + 0.6f * hash2(wrapi(gx, cells), wrapi(gy, cells), 121);
            float py = gy + 0.2f + 0.6f * hash2(wrapi(gx, cells), wrapi(gy, cells), 122);
            float d = std::sqrt((u - px) * (u - px) + (v - py) * (v - py));
            if (d < d1) { d2 = d1; d1 = d; best = wrapi(gx, cells) * 31 + wrapi(gy, cells); } else if (d < d2) d2 = d;
        }
        float edge = glm::smoothstep(0.02f, 0.12f, d2 - d1);
        float r = hash2(best, 0, 123);
        float n = fbm((float)x / s * 16, (float)y / s * 16, 4, 16, 124);
        glm::vec3 c = glm::mix(glm::vec3(0.30f, 0.29f, 0.27f), glm::vec3(0.52f, 0.49f, 0.45f), r) * (0.8f + 0.3f * n);
        c = glm::mix(glm::vec3(0.15f, 0.12f, 0.09f), c, edge);
        im.col[y * s + x] = c;
        im.height[y * s + x] = edge * (1.0f - d1 * 0.5f);
    }
    return finish("cobble", im, 5.0f);
}

GLuint waterNormal(int s) {
    Img im(s);
    for (int y = 0; y < s; ++y) for (int x = 0; x < s; ++x) {
        float u = (float)x / s, v = (float)y / s;
        im.height[y * s + x] = fbm(u * 8, v * 8, 5, 8, 131);
    }
    return normalFromHeight(im, 3.0f);
}

}
