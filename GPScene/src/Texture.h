#pragma once
#include "Common.h"

struct TextureSet {
    GLuint albedo = 0;
    GLuint normal = 0;
};

namespace Tex {

    enum Filter { NEAREST = 0, BILINEAR, TRILINEAR, ANISOTROPIC, FILTER_COUNT };
    const char* filterName(int f);
    void setFilterMode(int mode);

    GLuint create(int w, int h, const std::vector<unsigned char>& rgba, bool srgb, bool repeat = true);
    GLuint solid(glm::vec3 c);
    GLuint flatNormal();

    TextureSet grass(int size);
    TextureSet dirt(int size);
    TextureSet rock(int size);
    TextureSet brick(int size);
    TextureSet roofTiles(int size);
    TextureSet woodPlanks(int size);
    TextureSet bark(int size);
    TextureSet leaves(int size);
    TextureSet plaster(int size);
    TextureSet metal(int size);
    TextureSet cloth(int size);
    TextureSet cobble(int size);
    GLuint waterNormal(int size);

    float hash2(int x, int y, int seed);
    float noise(float x, float y, int period, int seed);
    float noise(float x, float y, int periodX, int periodY, int seed);
    float fbm(float x, float y, int octaves, int period, int seed);
    float fbm(float x, float y, int octaves, int periodX, int periodY, int seed);
}
