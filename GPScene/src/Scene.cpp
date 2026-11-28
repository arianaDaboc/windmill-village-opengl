#include "Scene.h"
#include <random>
#include <algorithm>

using glm::vec3; using glm::mat4;

static mat4 T(vec3 p) { return glm::translate(mat4(1.0f), p); }
static mat4 S(vec3 s) { return glm::scale(mat4(1.0f), s); }
static mat4 Rx(float deg) { return glm::rotate(mat4(1.0f), glm::radians(deg), vec3(1, 0, 0)); }
static mat4 Ry(float deg) { return glm::rotate(mat4(1.0f), glm::radians(deg), vec3(0, 1, 0)); }
static mat4 Rz(float deg) { return glm::rotate(mat4(1.0f), glm::radians(deg), vec3(0, 0, 1)); }

static mat4 alignY(vec3 d) {
    d = glm::normalize(d);
    vec3 up(0, 1, 0);
    float c = glm::dot(up, d);
    if (c > 0.9999f) return mat4(1.0f);
    if (c < -0.9999f) return Rx(180.0f);
    vec3 axis = glm::normalize(glm::cross(up, d));
    return glm::rotate(mat4(1.0f), std::acos(c), axis);
}

mat4 Entity::matrix() const {
    return T(pos + userPos) * Ry(yaw + userRot.y) * Rx(userRot.x) * Rz(userRot.z) * S(scale * userScale);
}

float Scene::heightAt(float x, float z) const {
    if (gridRes == 0) return heightExact(x, z);
    float half = terrainSize * 0.5f;
    float gx = glm::clamp((x + half) / gridStep, 0.0f, (float)gridRes - 0.001f);
    float gz = glm::clamp((z + half) / gridStep, 0.0f, (float)gridRes - 0.001f);
    int ix = (int)gx, iz = (int)gz;
    float fx = gx - ix, fz = gz - iz;
    int w = gridRes + 1;
    float a = heightGrid[iz * w + ix], b = heightGrid[iz * w + ix + 1];
    float c = heightGrid[(iz + 1) * w + ix], d = heightGrid[(iz + 1) * w + ix + 1];
    return glm::mix(glm::mix(a, b, fx), glm::mix(c, d, fx), fz);
}

float Scene::heightExact(float x, float z) const {
    float d = std::sqrt(x * x + z * z);

    float hills = (Tex::fbm(x * 0.012f + 10.0f, z * 0.012f + 10.0f, 5, 256, 7) - 0.38f) * 34.0f;
    float mask = glm::smoothstep(48.0f, 115.0f, d) * (1.0f + glm::smoothstep(120.0f, 200.0f, d) * 1.5f);
    float h = hills * mask;
    h += (Tex::noise(x * 0.25f + 300.0f, z * 0.25f + 300.0f, 4096, 5) - 0.5f) * 0.25f;

    float pd = std::sqrt((x - pondCenter.x) * (x - pondCenter.x) + (z - pondCenter.z) * (z - pondCenter.z));
    float k = glm::clamp(1.0f - pd / 12.0f, 0.0f, 1.0f);
    h -= 2.6f * k * k * (3.0f - 2.0f * k);
    return h;
}

void Scene::buildTerrain() {
    Material* m = newMat();
    m->type = MAT_TERRAIN; m->tex = grassT;
    Mesh* mesh = newMesh();
    const int res = 320;
    gridStep = terrainSize / res;
    std::vector<float> grid((res + 1) * (res + 1));
    for (int j = 0; j <= res; ++j)
        for (int i = 0; i <= res; ++i)
            grid[j * (res + 1) + i] = heightExact(-terrainSize * 0.5f + i * gridStep, -terrainSize * 0.5f + j * gridStep);
    heightGrid.swap(grid);
    gridRes = res;
    Geo::terrain(*mesh, terrainSize, res, [this](float x, float z) { return heightAt(x, z); }, 4.0f);
    terrain.name = "Terrain";
    terrain.parts.push_back({ mesh, m, mat4(1.0f), true, false, 0.0f });

    const int N = 512;
    std::vector<unsigned char> d(N * N * 4);
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            float x = (i + 0.5f) / N * terrainSize - terrainSize * 0.5f;
            float z = (j + 0.5f) / N * terrainSize - terrainSize * 0.5f;
            float n = Tex::fbm(x * 0.3f + 500, z * 0.3f + 500, 3, 1024, 3) - 0.5f;

            float f = (x * x) / (roadA * roadA) + (z * z) / (roadB * roadB) - 1.0f;
            glm::vec2 g(2 * x / (roadA * roadA), 2 * z / (roadB * roadB));
            float dist = std::fabs(f) / glm::max(glm::length(g), 1e-4f);
            float road = 1.0f - glm::smoothstep(1.2f, 2.4f, dist + n * 1.2f);
            float pd = glm::length(glm::vec2(x - pondCenter.x, z - pondCenter.z));
            float mud = (1.0f - glm::smoothstep(10.5f, 12.5f, pd + n * 2.0f)) * 0.85f;

            float path = (z > 0 && z < roadB) ? 1.0f - glm::smoothstep(1.0f, 1.8f, std::fabs(x) + n) : 0.0f;
            float r = glm::max(glm::max(road, mud), path);
            float plaza = 1.0f - glm::smoothstep(6.5f, 7.6f, std::sqrt(x * x + z * z) + n * 1.5f);
            d[(j * N + i) * 4 + 0] = (unsigned char)(glm::clamp(r, 0.0f, 1.0f) * 255);

            d[(j * N + i) * 4 + 1] = (unsigned char)(glm::smoothstep(0.35f, 0.7f, Tex::fbm(x * 0.02f + 50, z * 0.02f + 50, 4, 1024, 9)) * 255);
            d[(j * N + i) * 4 + 2] = (unsigned char)(glm::clamp(plaza, 0.0f, 1.0f) * 255);
            d[(j * N + i) * 4 + 3] = 255;
        }
    splatTex = Tex::create(N, N, d, false, false);

    Material* wm = newMat(); wm->type = MAT_WATER;
    Mesh* wmesh = newMesh();
    Geo::plane(*wmesh, 26.0f, 26.0f, 64, 4.0f);
    water.name = "Pond";
    water.pos = vec3(pondCenter.x, waterLevel, pondCenter.z);
    water.parts.push_back({ wmesh, wm, mat4(1.0f), false, false, 0.0f });
}

void Scene::buildWindmill(Material* plaster, Material* stone, Material* wood, Material* roof, Material* cloth, Material* metal) {
    Entity e; e.name = "Windmill"; e.selectable = true; e.blocksRain = true;
    e.pos = vec3(0.0f, heightAt(0, 0) - 0.05f, 0.0f);

    Mesh* found = newMesh(); Geo::cylinder(*found, 3.8f, 3.6f, 1.0f, 32, true, 1.5f);
    Mesh* tower = newMesh(); Geo::cylinder(*tower, 3.2f, 2.1f, 10.0f, 24, true, 3.0f);
    Mesh* stage = newMesh(); Geo::cylinder(*stage, 4.1f, 4.1f, 0.18f, 32, true, 2.0f);
    Mesh* rail = newMesh(); Geo::torus(*rail, 4.0f, 0.045f, 64, 6);
    Mesh* post = newMesh(); Geo::box(*post, vec3(0.08f, 1.0f, 0.08f), 1.0f);
    Mesh* door = newMesh(); Geo::box(*door, vec3(1.3f, 2.1f, 0.15f), 1.5f);
    Mesh* win = newMesh(); Geo::box(*win, vec3(0.55f, 0.75f, 0.12f), 1.0f);
    Mesh* cap = newMesh(); Geo::sphere(*cap, 2.5f, 32, 16);
    Mesh* hub = newMesh(); Geo::cylinder(*hub, 0.38f, 0.3f, 3.0f, 16, true, 1.0f);
    Mesh* spar = newMesh(); Geo::box(*spar, vec3(0.25f, 9.2f, 0.25f), 1.0f);
    Mesh* sail = newMesh(); Geo::box(*sail, vec3(1.9f, 7.2f, 0.04f), 1.0f);
    Mesh* bar = newMesh(); Geo::box(*bar, vec3(2.1f, 0.08f, 0.1f), 1.0f);
    Mesh* edge = newMesh(); Geo::box(*edge, vec3(0.08f, 7.2f, 0.1f), 1.0f);

    e.parts.push_back({ found, stone, T(vec3(0, -0.3f, 0)) });
    e.parts.push_back({ tower, plaster, T(vec3(0, 0.7f, 0)) });
    e.parts.push_back({ stage, wood, T(vec3(0, 4.0f, 0)), true, false });
    e.parts.push_back({ rail, metal, T(vec3(0, 5.0f, 0)) * Rx(90.0f), true, false });
    for (int i = 0; i < 16; ++i) {
        float a = 360.0f * i / 16;
        e.parts.push_back({ post, metal, Ry(a) * T(vec3(0, 4.6f, 4.0f)), true, false });
    }
    e.parts.push_back({ door, wood, T(vec3(0, 1.75f, 3.08f)) * Rx(-6.3f), true, false });
    float wins[3][2] = { { 30.0f, 3.2f }, { -40.0f, 6.4f }, { 150.0f, 8.4f } };
    for (auto& w : wins) {
        float y = w[1] - 0.7f, r = 3.2f - 1.1f * (y / 10.0f);
        e.parts.push_back({ win, windowMat, Ry(w[0]) * T(vec3(0, w[1], r - 0.02f)) * Rx(-6.3f), false, false });
    }

    capLocalBase = T(vec3(0, 10.6f, 0));
    capPart = (int)e.parts.size();
    e.parts.push_back({ cap, roof, capLocalBase * S(vec3(1.0f, 0.75f, 1.15f)), true, false });
    hubPart = (int)e.parts.size();
    e.parts.push_back({ hub, metal, mat4(1.0f), true, false });
    bladeFirst = (int)e.parts.size();
    for (int i = 0; i < 4; ++i) {
        mat4 R = Rz(90.0f * i);
        auto add = [&](Mesh* m, Material* mt, mat4 l) { bladeLocal.push_back(R * l); e.parts.push_back({ m, mt, mat4(1.0f), true, false }); };
        add(spar, wood, T(vec3(0, 4.8f, 0)));
        add(sail, cloth, T(vec3(1.15f, 5.6f, -0.12f)));
        add(edge, wood, T(vec3(2.15f, 5.6f, 0)));
        for (int k = 0; k < 4; ++k) add(bar, wood, T(vec3(1.1f, 2.4f + k * 2.15f, 0)));
    }
    bladeCount = (int)e.parts.size() - bladeFirst;
    windmillIdx = (int)entities.size();
    entities.push_back(e);
}

void Scene::addHouse(vec3 pos, float yawDeg, vec3 sz, Material* walls, Material* roof, Material* wood, Material* brick) {
    static int count = 0;
    Entity e; e.name = "House " + std::to_string(++count); e.selectable = true; e.blocksRain = true;
    e.pos = vec3(pos.x, heightAt(pos.x, pos.z) - 0.1f, pos.z); e.yaw = yawDeg;
    float w = sz.x, h = sz.y, d = sz.z, rh = w * 0.42f;

    Mesh* wallM = newMesh(); Geo::box(*wallM, vec3(w, h + 0.5f, d), 2.0f);
    Mesh* roofM = newMesh(); Geo::prismRoof(*roofM, w + 0.9f, rh, d + 0.9f, 2.5f);
    Mesh* chim = newMesh(); Geo::box(*chim, vec3(0.65f, 2.2f, 0.65f), 2.0f);
    Mesh* doorM = newMesh(); Geo::box(*doorM, vec3(1.05f, 2.1f, 0.12f), 1.2f);
    Mesh* winF = newMesh(); Geo::box(*winF, vec3(0.8f, 0.95f, 0.08f), 1.0f);
    Mesh* winS = newMesh(); Geo::box(*winS, vec3(0.08f, 0.95f, 0.8f), 1.0f);
    Mesh* frameF = newMesh(); Geo::box(*frameF, vec3(1.0f, 1.15f, 0.06f), 1.0f);
    Mesh* step = newMesh(); Geo::box(*step, vec3(1.6f, 0.25f, 0.7f), 1.0f);

    e.parts.push_back({ wallM, walls, T(vec3(0, (h + 0.5f) * 0.5f - 0.5f, 0)) });
    e.parts.push_back({ roofM, roof, T(vec3(0, h, 0)) });
    e.parts.push_back({ chim, brick, T(vec3(w * 0.22f, h + rh * 0.55f + 0.5f, -d * 0.2f)) });
    e.parts.push_back({ doorM, wood, T(vec3(-w * 0.15f, 1.05f, d * 0.5f + 0.04f)), true, false });
    e.parts.push_back({ step, brick, T(vec3(-w * 0.15f, 0.1f, d * 0.5f + 0.35f)), true, false });
    float wy = h * 0.58f;
    e.parts.push_back({ frameF, wood, T(vec3(w * 0.25f, wy, d * 0.5f + 0.02f)), true, false });
    e.parts.push_back({ winF, windowMat, T(vec3(w * 0.25f, wy, d * 0.5f + 0.04f)), false, false });
    e.parts.push_back({ winF, windowMat, T(vec3(-w * 0.2f, wy, -d * 0.5f - 0.04f)), false, false });
    e.parts.push_back({ winS, windowMat, T(vec3(w * 0.5f + 0.04f, wy, 0)), false, false });
    e.parts.push_back({ winS, windowMat, T(vec3(-w * 0.5f - 0.04f, wy, d * 0.15f)), false, false });
    entities.push_back(e);
}

void Scene::addTree(vec3 pos, bool pine, float s, Material* bark, Material* leaves, Material* pineLeaves, int variant) {
    static Mesh *pTrunk = nullptr, *pCone[4], *dTrunk = nullptr, *crown[3];
    if (!pTrunk) {
        pTrunk = newMesh(); Geo::cylinder(*pTrunk, 0.22f, 0.07f, 7.5f, 10, false, 1.0f);
        for (int i = 0; i < 4; ++i) { pCone[i] = newMesh(); Geo::cylinder(*pCone[i], 2.3f - i * 0.45f, 0.0f, 2.8f - i * 0.2f, 14, true, 1.5f); }
        dTrunk = newMesh(); Geo::cylinder(*dTrunk, 0.32f, 0.16f, 4.2f, 12, false, 1.0f);
        for (int v = 0; v < 3; ++v) {
            crown[v] = newMesh();
            Geo::sphere(*crown[v], 1.9f, 36, 24, [v](vec3 d) {
                return 0.82f + 0.38f * Tex::fbm(d.x * 1.4f + 5 + v * 3, d.z * 1.4f + d.y * 1.1f + 5, 2, 64, 200 + v);
            });
        }
    }
    Entity e; e.name = pine ? "Pine" : "Tree";
    e.pos = vec3(pos.x, heightAt(pos.x, pos.z) - 0.1f, pos.z);
    e.yaw = variant * 47.0f;
    e.scale = vec3(s);
    if (pine) {
        e.parts.push_back({ pTrunk, bark, mat4(1.0f), true, true, 0.6f });
        for (int i = 0; i < 4; ++i)
            e.parts.push_back({ pCone[i], pineLeaves, T(vec3(0, 1.6f + i * 1.45f, 0)), true, false, 0.6f });
    } else {
        e.parts.push_back({ dTrunk, bark, mat4(1.0f), true, true, 0.4f });
        vec3 off[3] = { { 0, 4.8f, 0 }, { 1.0f, 4.0f, 0.5f }, { -0.8f, 4.2f, -0.6f } };
        float sc[3] = { 1.0f, 0.75f, 0.7f };
        for (int i = 0; i < 3; ++i)
            e.parts.push_back({ crown[(variant + i) % 3], leaves, T(off[i]) * S(vec3(sc[i], sc[i] * 0.85f, sc[i])), true, false, 0.4f });
    }
    entities.push_back(e);
}

void Scene::addLamp(vec3 pos, Material* metal) {
    static Mesh *base = nullptr, *pole, *head, *hood, *bulb;
    if (!base) {
        base = newMesh(); Geo::cylinder(*base, 0.25f, 0.16f, 0.45f, 16, true, 1.0f);
        pole = newMesh(); Geo::cylinder(*pole, 0.07f, 0.055f, 4.2f, 12, false, 1.0f);
        head = newMesh(); Geo::cylinder(*head, 0.12f, 0.28f, 0.25f, 12, true, 1.0f);
        hood = newMesh(); Geo::cylinder(*hood, 0.4f, 0.05f, 0.35f, 16, true, 1.0f);
        bulb = newMesh(); Geo::sphere(*bulb, 0.17f, 12, 8);
    }
    Entity e; e.name = "Street lamp " + std::to_string(lampLights.size() + 1); e.selectable = false;
    e.pos = vec3(pos.x, heightAt(pos.x, pos.z) - 0.05f, pos.z);
    e.parts.push_back({ base, metal, mat4(1.0f) });
    e.parts.push_back({ pole, metal, T(vec3(0, 0.4f, 0)) });
    e.parts.push_back({ head, metal, T(vec3(0, 4.55f, 0)), true, false });
    e.parts.push_back({ bulb, bulbMat, T(vec3(0, 4.42f, 0)), false, false });
    e.parts.push_back({ hood, metal, T(vec3(0, 4.75f, 0)), true, false });
    PointLightData l; l.pos = e.pos + vec3(0, 4.4f, 0); l.color = vec3(1.0f, 0.72f, 0.42f) * 5.0f;
    lampLights.push_back(l);
    entities.push_back(e);
}

void Scene::buildCart(Material* wood, Material* metal, Material* cloth) {
    Entity e; e.name = "Cart"; e.selectable = true;
    Mesh* bed = newMesh(); Geo::box(*bed, vec3(2.6f, 0.12f, 1.4f), 1.0f);
    Mesh* side = newMesh(); Geo::box(*side, vec3(2.6f, 0.4f, 0.06f), 1.0f);
    Mesh* end = newMesh(); Geo::box(*end, vec3(0.06f, 0.4f, 1.4f), 1.0f);
    Mesh* shaft = newMesh(); Geo::box(*shaft, vec3(1.8f, 0.08f, 0.08f), 1.0f);
    Mesh* axle = newMesh(); Geo::box(*axle, vec3(0.1f, 0.1f, 1.75f), 1.0f);
    Mesh* rim = newMesh(); Geo::torus(*rim, 0.42f, 0.05f, 32, 8);
    Mesh* whub = newMesh(); Geo::cylinder(*whub, 0.09f, 0.09f, 0.22f, 12, true, 1.0f);
    Mesh* spoke = newMesh(); Geo::box(*spoke, vec3(0.045f, 0.82f, 0.035f), 1.0f);
    Mesh* barrel = newMesh(); Geo::cylinder(*barrel, 0.28f, 0.28f, 0.7f, 18, true, 0.7f);
    Mesh* sack = newMesh(); Geo::sphere(*sack, 0.4f, 16, 10, [](vec3 d) { return 0.9f + 0.15f * Tex::fbm(d.x * 2 + 9, d.z * 2 + d.y + 9, 3, 64, 300); });
    Mesh* lpole = newMesh(); Geo::box(*lpole, vec3(0.05f, 1.2f, 0.05f), 1.0f);
    Mesh* lamp = newMesh(); Geo::sphere(*lamp, 0.12f, 12, 8);
    Mesh* lcap = newMesh(); Geo::cylinder(*lcap, 0.16f, 0.02f, 0.15f, 12, true, 1.0f);

    e.parts.push_back({ bed, wood, T(vec3(0, 0.8f, 0)) });
    e.parts.push_back({ side, wood, T(vec3(0, 1.06f, 0.67f)) });
    e.parts.push_back({ side, wood, T(vec3(0, 1.06f, -0.67f)) });
    e.parts.push_back({ end, wood, T(vec3(1.27f, 1.06f, 0)) });
    e.parts.push_back({ end, wood, T(vec3(-1.27f, 1.06f, 0)) });
    e.parts.push_back({ shaft, wood, T(vec3(2.1f, 0.75f, 0.45f)), true, false });
    e.parts.push_back({ shaft, wood, T(vec3(2.1f, 0.75f, -0.45f)), true, false });
    e.parts.push_back({ axle, metal, T(vec3(0.8f, 0.45f, 0)), true, false });
    e.parts.push_back({ axle, metal, T(vec3(-0.8f, 0.45f, 0)), true, false });

    vec3 centres[4] = { { 0.8f, 0.45f, 0.82f }, { 0.8f, 0.45f, -0.82f }, { -0.8f, 0.45f, 0.82f }, { -0.8f, 0.45f, -0.82f } };
    for (auto& c : centres) {
        auto add = [&](Mesh* m, Material* mt, mat4 l) {
            wheelParts.push_back((int)e.parts.size()); wheelLocal.push_back(l);
            e.parts.push_back({ m, mt, T(c) * l, true, false });
        };
        add(rim, wood, mat4(1.0f));
        add(whub, metal, Rx(90.0f) * T(vec3(0, -0.11f, 0)));
        for (int k = 0; k < 3; ++k) add(spoke, wood, Rz(60.0f * k));
    }
    e.parts.push_back({ barrel, wood, T(vec3(-0.6f, 0.86f, 0.32f)), true, false });
    e.parts.push_back({ barrel, wood, T(vec3(-0.6f, 0.86f, -0.32f)), true, false });
    e.parts.push_back({ sack, cloth, T(vec3(0.45f, 1.1f, 0.1f)) * S(vec3(1.0f, 0.6f, 0.8f)), true, false });
    e.parts.push_back({ lpole, metal, T(vec3(1.22f, 1.45f, 0.6f)), true, false });
    lanternLocal = vec3(1.22f, 2.12f, 0.6f);
    e.parts.push_back({ lamp, lanternMat, T(lanternLocal), false, false });
    e.parts.push_back({ lcap, metal, T(lanternLocal + vec3(0, 0.1f, 0)), true, false });
    cartIdx = (int)entities.size();
    entities.push_back(e);
}

void Scene::build() {
    std::printf("Generating procedural textures...\n");
    grassT = Tex::grass(1024); dirtT = Tex::dirt(512); rockT = Tex::rock(512); cobbleT = Tex::cobble(512);
    TextureSet brickT = Tex::brick(1024), roofT = Tex::roofTiles(512), woodT = Tex::woodPlanks(512),
               barkT = Tex::bark(512), leavesT = Tex::leaves(512), plasterT = Tex::plaster(512),
               metalT = Tex::metal(256), clothT = Tex::cloth(512);
    waterNormalTex = Tex::waterNormal(512);

    auto mk = [this](TextureSet t, vec3 tint, float spec, float shin) {
        Material* m = newMat(); m->tex = t; m->tint = tint; m->specular = spec; m->shininess = shin; return m;
    };
    Material* brick = mk(brickT, vec3(1.0f), 0.15f, 16.0f);
    Material* plaster = mk(plasterT, vec3(1.0f), 0.1f, 12.0f);
    Material* plasterWarm = mk(plasterT, vec3(1.0f, 0.88f, 0.7f), 0.1f, 12.0f);
    Material* roof = mk(roofT, vec3(1.0f), 0.3f, 32.0f);
    Material* roofSlate = mk(roofT, vec3(0.45f, 0.5f, 0.6f), 0.4f, 48.0f);
    Material* wood = mk(woodT, vec3(1.0f), 0.2f, 24.0f);
    Material* darkWood = mk(woodT, vec3(0.55f, 0.45f, 0.4f), 0.25f, 24.0f);
    Material* bark = mk(barkT, vec3(1.0f), 0.05f, 8.0f);
    Material* leaves = mk(leavesT, vec3(1.0f), 0.06f, 10.0f);
    Material* pineLeaves = mk(leavesT, vec3(0.6f, 0.78f, 0.62f), 0.05f, 10.0f);
    Material* stone = mk(rockT, vec3(1.0f), 0.2f, 24.0f);
    Material* metal = mk(metalT, vec3(1.0f), 0.9f, 96.0f);
    Material* cloth = mk(clothT, vec3(1.0f), 0.05f, 8.0f);

    windowMat = newMat(); windowMat->type = MAT_EMISSIVE;
    bulbMat = newMat(); bulbMat->type = MAT_EMISSIVE;
    lanternMat = newMat(); lanternMat->type = MAT_EMISSIVE;
    beamMat = newMat(); beamMat->type = MAT_BEAM;

    buildTerrain();
    buildWindmill(plaster, stone, wood, roof, cloth, metal);

    struct H { float angle; vec3 size; int style; };
    H houses[] = { { 80, { 7, 3.6f, 6 }, 0 }, { 128, { 6, 3.2f, 5.5f }, 1 }, { 172, { 8, 4.0f, 6.5f }, 0 },
                   { 218, { 6.5f, 3.4f, 5.5f }, 1 }, { 262, { 7.5f, 3.8f, 6 }, 0 }, { 310, { 6, 3.0f, 5 }, 1 } };
    for (auto& h : houses) {
        float a = glm::radians(h.angle);
        vec3 p(roadA * 1.48f * std::cos(a), 0, roadB * 1.62f * std::sin(a));
        float yaw = glm::degrees(std::atan2(-p.x, -p.z));
        addHouse(p, yaw, h.size, h.style ? plasterWarm : brick, h.style ? roofSlate : roof, darkWood, brick);
    }

    for (int k = 0; k < 6; ++k) {
        float t = (k + 0.5f) * glm::two_pi<float>() / 6.0f;
        vec3 p = roadPoint(t);
        vec3 n = glm::normalize(vec3(std::cos(t) / roadA, 0, std::sin(t) / roadB));
        addLamp(p + n * 2.8f, metal);
    }

    buildCart(wood, metal, cloth);

    {
        Entity e; e.name = "Search-light tower"; e.selectable = true;
        e.pos = vec3(-36.0f, heightAt(-36.0f, 20.0f) - 0.1f, 20.0f);
        Mesh* leg = newMesh(); Geo::box(*leg, vec3(0.22f, 8.2f, 0.22f), 1.0f);
        Mesh* plat = newMesh(); Geo::box(*plat, vec3(2.6f, 0.16f, 2.6f), 1.3f);
        Mesh* brace = newMesh(); Geo::box(*brace, vec3(2.1f, 0.12f, 0.12f), 1.0f);
        Mesh* housing = newMesh(); Geo::cylinder(*housing, 0.32f, 0.42f, 0.7f, 16, true, 1.0f);
        Mesh* beam = newMesh(); Geo::cylinder(*beam, 0.4f, 7.0f, 34.0f, 32, false, 34.0f);
        for (int i = 0; i < 4; ++i) {
            float sx = (i & 1) ? 1.0f : -1.0f, sz = (i & 2) ? 1.0f : -1.0f;
            e.parts.push_back({ leg, darkWood, T(vec3(sx * 1.05f, 4.1f, sz * 1.05f)) });
        }
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 2; ++k)
                e.parts.push_back({ brace, darkWood, Ry(90.0f * i) * T(vec3(0, 2.5f + k * 3.0f, 1.05f)), true, false });
        e.parts.push_back({ plat, wood, T(vec3(0, 8.2f, 0)) });
        e.parts.push_back({ housing, metal, mat4(1.0f), true, false });
        beamPart = (int)e.parts.size();
        e.parts.push_back({ beam, beamMat, mat4(1.0f), false, false });
        beamMat->tint = vec3(34.0f, 0, 0);
        searchIdx = (int)entities.size();
        entities.push_back(e);
    }

    {
        Entity e; e.name = "Fence";
        e.pos = vec3(0, heightAt(0, 0) - 0.05f, 0);
        Mesh* post = newMesh(); Geo::box(*post, vec3(0.12f, 1.1f, 0.12f), 1.0f);
        const float R = 10.5f; const int n = 36;
        float seg = glm::two_pi<float>() * R / n;
        Mesh* railM = newMesh(); Geo::box(*railM, vec3(seg + 0.05f, 0.08f, 0.05f), 1.0f);
        for (int i = 0; i < n; ++i) {
            float a0 = 360.0f * i / n, a1 = 360.0f * (i + 1) / n;
            float mid = (a0 + a1) * 0.5f;
            bool gap = std::fabs(mid - 90.0f) < 12.0f;
            float ar = glm::radians(a0);
            if (std::fabs(a0 - 90.0f) > 9.0f)
                e.parts.push_back({ post, darkWood, T(vec3(R * std::cos(ar), 0.55f, R * std::sin(ar))) });
            if (gap) continue;
            float mr = glm::radians(mid);
            float rc = R * std::cos(glm::radians(180.0f / n));
            for (int k = 0; k < 2; ++k)
                e.parts.push_back({ railM, darkWood, T(vec3(rc * std::cos(mr), 0.45f + k * 0.4f, rc * std::sin(mr))) * Ry(-mid - 90.0f), true, false });
        }
        entities.push_back(e);
    }

    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    auto roadDist = [this](float x, float z) {
        float f = x * x / (roadA * roadA) + z * z / (roadB * roadB) - 1.0f;
        glm::vec2 g(2 * x / (roadA * roadA), 2 * z / (roadB * roadB));
        return std::fabs(f) / glm::max(glm::length(g), 1e-4f);
    };
    auto freeSpot = [&](float x, float z, float clearance) {
        if (roadDist(x, z) < 3.5f + clearance) return false;
        if (glm::length(glm::vec2(x, z)) < 12.0f + clearance) return false;
        if (glm::length(glm::vec2(x - pondCenter.x, z - pondCenter.z)) < 13.0f + clearance) return false;
        for (auto& e : entities) {
            if (e.name == "Fence" || e.name == "Windmill") continue;
            if (glm::length(glm::vec2(x - e.pos.x, z - e.pos.z)) < (e.selectable ? 7.0f : 3.0f) + clearance) return false;
        }
        return true;
    };
    int placed = 0, tries = 0;
    while (placed < 130 && tries < 20000) {
        ++tries;
        float a = U(rng) * glm::two_pi<float>();
        float r = placed < 25 ? 28.0f + U(rng) * 20.0f : 45.0f + U(rng) * 75.0f;
        float x = r * std::cos(a), z = r * std::sin(a);
        if (std::fabs(x) > terrainSize * 0.47f || std::fabs(z) > terrainSize * 0.47f) continue;
        if (!freeSpot(x, z, 0.0f)) continue;
        bool pine = r > 55.0f ? U(rng) < 0.7f : U(rng) < 0.3f;
        addTree(vec3(x, 0, z), pine, 0.75f + U(rng) * 0.6f, bark, leaves, pineLeaves, (int)(U(rng) * 7));
        ++placed;
    }

    Mesh* rockM[3];
    for (int v = 0; v < 3; ++v) {
        rockM[v] = newMesh();
        Geo::sphere(*rockM[v], 1.0f, 24, 16, [v](vec3 d) {
            return 0.7f + 0.6f * Tex::fbm(d.x * 1.5f + 20 + v * 7, d.z * 1.5f + d.y * 1.7f + 20, 4, 64, 400 + v);
        });
    }
    placed = 0; tries = 0;
    while (placed < 35 && tries < 5000) {
        ++tries;
        float a = U(rng) * glm::two_pi<float>(), r = 14.0f + U(rng) * 90.0f;
        float x = r * std::cos(a), z = r * std::sin(a);
        bool nearPond = placed < 8;
        if (nearPond) { float pa = U(rng) * 6.283f; x = pondCenter.x + std::cos(pa) * 13.5f; z = pondCenter.z + std::sin(pa) * 13.5f; }
        else if (!freeSpot(x, z, -1.0f)) continue;
        if (roadDist(x, z) < 3.0f) continue;
        Entity e; e.name = "Rock";
        float s = 0.4f + U(rng) * 1.1f;
        e.pos = vec3(x, heightAt(x, z) - s * 0.3f, z);
        e.yaw = U(rng) * 360.0f;
        e.scale = vec3(s * (0.8f + U(rng) * 0.6f), s * (0.5f + U(rng) * 0.4f), s * (0.8f + U(rng) * 0.6f));
        e.parts.push_back({ rockM[placed % 3], stone, mat4(1.0f) });
        entities.push_back(e);
        ++placed;
    }

    for (int i = 0; i < (int)entities.size(); ++i) if (entities[i].selectable) selectables.push_back(i);
    rebuildColliders();
    std::printf("Scene built: %d objects, %d meshes, %d collision boxes.\n", (int)entities.size(), (int)meshes.size(), (int)colliders.size());
}

void Scene::update(float dt, float time, vec3 wind, const vec3& camPos, float night) {
    float windStrength = glm::length(wind);
    Entity& mill = entities[windmillIdx];

    if (windStrength > 0.01f) {
        float target = glm::degrees(std::atan2(-wind.x, -wind.z));
        float diff = std::fmod(target - capYaw + 540.0f, 360.0f) - 180.0f;
        capYaw += diff * glm::min(1.0f, dt * 0.4f);
    }
    bladeSpeed = glm::mix(bladeSpeed, windStrength * 95.0f, glm::min(1.0f, dt * 0.5f));
    bladeAngle = std::fmod(bladeAngle + bladeSpeed * dt, 360.0f);
    mat4 capM = capLocalBase * Ry(capYaw);
    mill.parts[capPart].local = capM * S(vec3(1.0f, 0.75f, 1.15f));
    mill.parts[hubPart].local = capM * T(vec3(0, 0.9f, 1.9f)) * Rx(90.0f);
    mat4 hubM = capM * T(vec3(0, 0.9f, 4.7f)) * Rz(-bladeAngle);
    for (int i = 0; i < bladeCount; ++i) mill.parts[bladeFirst + i].local = hubM * bladeLocal[i];

    Entity& cart = entities[cartIdx];
    vec3 tan(-roadA * std::sin(cartT), 0, roadB * std::cos(cartT));
    float speed = 2.2f;
    vec3 fwd = glm::normalize(tan);
    vec3 ahead = cart.matrix() * glm::vec4(1.6f, 0, 0, 1);

    float dxz = glm::length(glm::vec2(ahead.x - camPos.x, ahead.z - camPos.z));
    cartBlocked = dxz < 2.2f && camPos.y < ahead.y + 3.0f;
    if (!cartBlocked) {
        cartT += speed * dt / glm::length(tan);
        wheelAngle += glm::degrees(speed * dt / 0.47f);
    }
    vec3 p = roadPoint(cartT);

    float hF = heightAt(p.x + fwd.x, p.z + fwd.z), hB = heightAt(p.x - fwd.x, p.z - fwd.z);
    cart.pos = vec3(p.x, (hF + hB) * 0.5f + (cartBlocked ? 0.0f : 0.015f * std::sin(time * 9.0f)), p.z);
    cart.yaw = glm::degrees(std::atan2(-fwd.z, fwd.x));
    for (size_t i = 0; i < wheelParts.size(); ++i) {
        int w = (int)(i / 5);
        vec3 c = (w == 0) ? vec3(0.8f, 0.45f, 0.82f) : (w == 1) ? vec3(0.8f, 0.45f, -0.82f) : (w == 2) ? vec3(-0.8f, 0.45f, 0.82f) : vec3(-0.8f, 0.45f, -0.82f);
        cart.parts[wheelParts[i]].local = T(c) * Rz(-wheelAngle) * wheelLocal[i];
    }
    lanternPos = vec3(cart.matrix() * glm::vec4(lanternLocal, 1.0f));

    Entity& tower = entities[searchIdx];
    mat4 TM = tower.matrix();
    searchPos = vec3(TM * glm::vec4(0, 9.0f, 0, 1));
    vec3 target(std::sin(time * 0.23f) * 20.0f, 0.0f, std::cos(time * 0.31f) * 14.0f);
    searchDir = glm::normalize(target - searchPos);
    mat4 inv = glm::inverse(TM);
    vec3 localDir = glm::normalize(vec3(inv * glm::vec4(searchDir, 0.0f)));
    mat4 aim = T(vec3(0, 9.0f, 0)) * alignY(localDir);
    tower.parts[beamPart - 1].local = aim * T(vec3(0, -0.35f, 0));
    tower.parts[beamPart].local = aim * T(vec3(0, 0.3f, 0));

    windowMat->emissive = vec3(1.0f, 0.62f, 0.28f) * (0.15f + 2.6f * night);
    bulbMat->emissive = vec3(1.0f, 0.8f, 0.5f) * (lampIntensity > 0.0f ? 4.0f + 14.0f * lampIntensity : 0.05f);
    lanternMat->emissive = vec3(1.0f, 0.6f, 0.25f) * (lampIntensity > 0.0f ? 6.0f + 12.0f * lampIntensity : 0.05f);

    rebuildColliders();
}

void Scene::rebuildColliders() {
    colliders.clear();
    rainBlockers.clear();
    bounds.assign(entities.size(), AABB{ vec3(1e30f), vec3(-1e30f), 0 });
    for (int i = 0; i < (int)entities.size(); ++i) {
        const Entity& e = entities[i];
        mat4 M = e.matrix();
        AABB& eb = bounds[i];
        eb.entity = i;
        for (auto& p : e.parts) {
            mat4 W = M * p.local;
            vec3 mn(1e30f), mx(-1e30f);
            for (int c = 0; c < 8; ++c) {
                vec3 corner((c & 1) ? p.mesh->bbMax.x : p.mesh->bbMin.x,
                            (c & 2) ? p.mesh->bbMax.y : p.mesh->bbMin.y,
                            (c & 4) ? p.mesh->bbMax.z : p.mesh->bbMin.z);
                vec3 w = vec3(W * glm::vec4(corner, 1.0f));
                mn = glm::min(mn, w); mx = glm::max(mx, w);
            }
            eb.min = glm::min(eb.min, mn); eb.max = glm::max(eb.max, mx);
            if (!p.collide) continue;
            colliders.push_back({ mn, mx, i });
            if (e.blocksRain) rainBlockers.push_back({ mn, mx, i });
        }
        float pad = 0.0f;
        for (auto& p : e.parts) pad = glm::max(pad, p.sway);
        eb.min -= vec3(pad * 2.0f); eb.max += vec3(pad * 2.0f);
    }
}

vec3 Scene::resolveCollision(vec3 p, float r) const {
    for (int iter = 0; iter < 2; ++iter)
        for (auto& b : colliders) {
            vec3 c = glm::clamp(p, b.min, b.max);
            vec3 d = p - c;
            float dist2 = glm::dot(d, d);
            if (dist2 >= r * r) continue;
            if (dist2 > 1e-8f) {
                float dist = std::sqrt(dist2);
                p += d / dist * (r - dist);
            } else {

                vec3 toMin = p - b.min, toMax = b.max - p;
                float best = toMin.x; vec3 n(-1, 0, 0);
                if (toMax.x < best) { best = toMax.x; n = vec3(1, 0, 0); }
                if (toMin.y < best) { best = toMin.y; n = vec3(0, -1, 0); }
                if (toMax.y < best) { best = toMax.y; n = vec3(0, 1, 0); }
                if (toMin.z < best) { best = toMin.z; n = vec3(0, 0, -1); }
                if (toMax.z < best) { best = toMax.z; n = vec3(0, 0, 1); }
                p += n * (best + r);
            }
        }
    return p;
}

bool Scene::pointBlocked(const vec3& p) const {
    for (auto& b : rainBlockers) {
        if (p.x > b.min.x && p.x < b.max.x && p.y > b.min.y && p.y < b.max.y && p.z > b.min.z && p.z < b.max.z) return true;
    }
    return false;
}

static void bindMaterial(const Shader& s, const Material* m) {
    s.setInt("uMatType", m->type);
    s.setVec3("uTint", m->tint);
    s.setFloat("uSpecular", m->specular);
    s.setFloat("uShininess", m->shininess);
    s.setVec3("uEmissive", m->emissive);
    if (m->tex.albedo) { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m->tex.albedo); }
    if (m->tex.normal) { glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m->tex.normal); }
}

void Scene::drawEntity(const Shader& s, const Entity& e, bool depthPass, bool highlight) const {
    mat4 M = e.matrix();
    if (!depthPass) s.setVec3("uHighlight", highlight ? vec3(0.9f, 0.6f, 0.1f) : vec3(0.0f));
    s.setFloat("uSwayBaseY", e.pos.y + e.userPos.y);
    for (auto& p : e.parts) {
        if (p.mat->type == MAT_BEAM) continue;
        if (depthPass && !p.castShadow) continue;
        mat4 W = M * p.local;
        s.setMat4("uModel", W);
        s.setFloat("uSway", p.sway);
        if (!depthPass) {
            s.setMat3("uNormalMat", glm::transpose(glm::inverse(glm::mat3(W))));
            bindMaterial(s, p.mat);
        }
        p.mesh->draw();
    }
}

static bool boxVisible(const mat4& m, const AABB& b) {
    glm::vec4 planes[6];
    for (int i = 0; i < 3; ++i) {
        planes[i * 2]     = glm::vec4(m[0][3] + m[0][i], m[1][3] + m[1][i], m[2][3] + m[2][i], m[3][3] + m[3][i]);
        planes[i * 2 + 1] = glm::vec4(m[0][3] - m[0][i], m[1][3] - m[1][i], m[2][3] - m[2][i], m[3][3] - m[3][i]);
    }
    for (auto& pl : planes) {
        vec3 pv(pl.x > 0 ? b.max.x : b.min.x, pl.y > 0 ? b.max.y : b.min.y, pl.z > 0 ? b.max.z : b.min.z);
        if (pl.x * pv.x + pl.y * pv.y + pl.z * pv.z + pl.w < 0.0f) return false;
    }
    return true;
}

void Scene::draw(const Shader& s, bool depthPass, int selected, const mat4* cull) const {
    if (!depthPass) {
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, dirtT.albedo);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, dirtT.normal);
        glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, rockT.albedo);
        glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, rockT.normal);
        glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, cobbleT.albedo);
        glActiveTexture(GL_TEXTURE8); glBindTexture(GL_TEXTURE_2D, cobbleT.normal);
        glActiveTexture(GL_TEXTURE9); glBindTexture(GL_TEXTURE_2D, splatTex);
        glActiveTexture(GL_TEXTURE10); glBindTexture(GL_TEXTURE_2D, waterNormalTex);
        s.setFloat("uTerrainSize", terrainSize);
    }
    drawEntity(s, terrain, depthPass, false);
    for (int i = 0; i < (int)entities.size(); ++i) {
        if (cull && i < (int)bounds.size() && !boxVisible(*cull, bounds[i])) continue;
        drawEntity(s, entities[i], depthPass, i == selected);
    }
}

void Scene::drawWater(const Shader& s) const { drawEntity(s, water, false, false); }

void Scene::drawBeams(const Shader& s) const {
    const Entity& e = entities[searchIdx];
    const Part& p = e.parts[beamPart];
    mat4 W = e.matrix() * p.local;
    s.setMat4("uModel", W);
    s.setMat3("uNormalMat", glm::transpose(glm::inverse(glm::mat3(W))));
    s.setFloat("uSway", 0.0f);
    s.setVec3("uHighlight", vec3(0.0f));
    bindMaterial(s, p.mat);
    p.mesh->draw();
}
