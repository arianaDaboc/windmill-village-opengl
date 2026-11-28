#pragma once
#include "Common.h"
#include "Shader.h"
class Scene;

class Rain {
public:
    void init(int maxDrops);
    void update(float dt, const glm::vec3& camPos, const glm::vec3& wind, const Scene& scene, bool enabled);
    void draw(const Shader& s, const glm::mat4& viewProj, const glm::vec3& camPos, const glm::vec3& color);
    float intensity = 0.0f;

private:
    struct Drop { glm::vec3 p; float speed; };
    struct Splash { glm::vec3 p; float life; };
    std::vector<Drop> drops;
    std::vector<Splash> splashes;
    std::vector<float> lineData, pointData;
    GLuint vao = 0, vbo = 0, svao = 0, svbo = 0;
    glm::vec3 lastDrift{ 0.0f };
    unsigned rngState = 12345u;
    float rnd() { rngState = rngState * 1664525u + 1013904223u; return (rngState >> 8) / float(1 << 24); }
    void respawn(Drop& d, const glm::vec3& cam, bool anyHeight);
};
