#pragma once
#include "Common.h"
#include "Mesh.h"
#include "Texture.h"
#include "Shader.h"
#include <memory>

enum MatType { MAT_STANDARD = 0, MAT_TERRAIN = 1, MAT_WATER = 2, MAT_EMISSIVE = 3, MAT_BEAM = 4 };

struct Material {
    TextureSet tex;
    glm::vec3 tint{ 1.0f };
    float specular = 0.2f;
    float shininess = 32.0f;
    int type = MAT_STANDARD;
    glm::vec3 emissive{ 0.0f };
};

struct Part {
    Mesh* mesh = nullptr;
    Material* mat = nullptr;
    glm::mat4 local{ 1.0f };
    bool castShadow = true;
    bool collide = true;
    float sway = 0.0f;
};

struct Entity {
    std::string name;
    glm::vec3 pos{ 0.0f };
    float yaw = 0.0f;
    glm::vec3 scale{ 1.0f };

    glm::vec3 userPos{ 0.0f };
    glm::vec3 userRot{ 0.0f };
    float userScale = 1.0f;

    std::vector<Part> parts;
    bool selectable = false;
    bool blocksRain = false;

    glm::mat4 matrix() const;
};

struct AABB {
    glm::vec3 min, max;
    int entity;
};

struct PointLightData { glm::vec3 pos, color; float constant = 1.0f, linear = 0.09f, quadratic = 0.032f; };

class Scene {
public:
    void build();
    void update(float dt, float time, glm::vec3 wind, const glm::vec3& cameraPos, float nightFactor);
    void draw(const Shader& s, bool depthPass, int selected, const glm::mat4* cullMatrix = nullptr) const;
    void drawBeams(const Shader& s) const;
    void drawWater(const Shader& s) const;

    float heightAt(float x, float z) const;
    float heightExact(float x, float z) const;
    void rebuildColliders();

    glm::vec3 resolveCollision(glm::vec3 p, float radius) const;
    bool pointBlocked(const glm::vec3& p) const;

    std::vector<Entity> entities;
    std::vector<AABB> colliders;
    std::vector<AABB> rainBlockers;
    std::vector<AABB> bounds;
    std::vector<int> selectables;

    std::vector<PointLightData> lampLights;
    glm::vec3 lanternPos{ 0.0f };
    glm::vec3 searchPos{ 0.0f }, searchDir{ 0.0f, -1.0f, 0.0f };
    bool cartBlocked = false;

    Material* windowMat = nullptr;
    Material* bulbMat = nullptr;
    Material* lanternMat = nullptr;
    Material* beamMat = nullptr;
    float lampIntensity = 1.0f;

    TextureSet grassT, dirtT, rockT, cobbleT;
    GLuint splatTex = 0, waterNormalTex = 0;
    float terrainSize = 400.0f;
    float waterLevel = -0.55f;
    glm::vec3 pondCenter{ 34.0f, 0.0f, 22.0f };
    float roadA = 24.0f, roadB = 17.0f;

private:
    std::vector<std::unique_ptr<Mesh>> meshes;
    std::vector<std::unique_ptr<Material>> materials;
    Mesh* newMesh() { meshes.emplace_back(new Mesh()); return meshes.back().get(); }
    Material* newMat() { materials.emplace_back(new Material()); return materials.back().get(); }

    Entity terrain, water;
    std::vector<float> heightGrid;
    int gridRes = 0;
    float gridStep = 1.0f;
    int windmillIdx = -1, cartIdx = -1, searchIdx = -1;
    int capPart = -1, hubPart = -1, bladeFirst = -1, bladeCount = 0;
    std::vector<glm::mat4> bladeLocal;
    std::vector<int> wheelParts;  std::vector<glm::mat4> wheelLocal;
    int beamPart = -1;
    glm::mat4 capLocalBase{ 1.0f }, hubLocalBase{ 1.0f };
    float capYaw = 0.0f, bladeAngle = 0.0f, cartT = 0.0f, wheelAngle = 0.0f, bladeSpeed = 0.0f;
    glm::vec3 lanternLocal{ 0.0f };

    void buildTerrain();
    void buildWindmill(Material* plaster, Material* stone, Material* wood, Material* roof, Material* cloth, Material* metal);
    void addHouse(glm::vec3 pos, float yawDeg, glm::vec3 size, Material* walls, Material* roof, Material* wood, Material* brick);
    void addTree(glm::vec3 pos, bool pine, float s, Material* bark, Material* leaves, Material* pineLeaves, int variant);
    void addLamp(glm::vec3 pos, Material* metal);
    void buildCart(Material* wood, Material* metal, Material* cloth);
    void drawEntity(const Shader& s, const Entity& e, bool depthPass, bool highlight) const;
    glm::vec3 roadPoint(float t) const { return glm::vec3(roadA * std::cos(t), 0.0f, roadB * std::sin(t)); }
};
