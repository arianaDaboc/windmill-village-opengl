#include "Rain.h"
#include "Scene.h"

static const float BOX = 26.0f;
static const float TOP = 18.0f;

void Rain::init(int maxDrops) {
    drops.resize(maxDrops);
    for (auto& d : drops) respawn(d, glm::vec3(0, 5, 0), true);
    auto setup = [](GLuint& a, GLuint& b) {
        glGenVertexArrays(1, &a); glGenBuffers(1, &b);
        glBindVertexArray(a); glBindBuffer(GL_ARRAY_BUFFER, b);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1); glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(3 * sizeof(float)));
        glBindVertexArray(0);
    };
    setup(vao, vbo); setup(svao, svbo);
}

void Rain::respawn(Drop& d, const glm::vec3& cam, bool anyHeight) {
    d.p = cam + glm::vec3((rnd() * 2 - 1) * BOX, anyHeight ? (rnd() * 2 - 1) * TOP : TOP * (0.6f + 0.4f * rnd()), (rnd() * 2 - 1) * BOX);
    d.speed = 9.0f + rnd() * 3.0f;
}

void Rain::update(float dt, const glm::vec3& cam, const glm::vec3& wind, const Scene& scene, bool enabled) {
    intensity = glm::clamp(intensity + (enabled ? dt : -dt) * 0.4f, 0.0f, 1.0f);
    int active = (int)(drops.size() * intensity);
    glm::vec3 drift = glm::vec3(wind.x, 0, wind.z) * 7.0f;
    lastDrift = drift;

    for (int i = 0; i < active; ++i) {
        Drop& d = drops[i];
        glm::vec3 vel = drift + glm::vec3(0, -d.speed, 0);
        d.p += vel * dt;

        glm::vec3 rel = d.p - cam;
        if (rel.x > BOX) d.p.x -= 2 * BOX; else if (rel.x < -BOX) d.p.x += 2 * BOX;
        if (rel.z > BOX) d.p.z -= 2 * BOX; else if (rel.z < -BOX) d.p.z += 2 * BOX;
        if (rel.y < -TOP) { respawn(d, cam, false); continue; }

        float terrainH = scene.heightAt(d.p.x, d.p.z);
        float ground = glm::max(terrainH, scene.waterLevel);
        if (terrainH >= scene.waterLevel) ground = terrainH;
        bool hit = d.p.y < ground;
        if (!hit && d.p.y < 16.0f) hit = scene.pointBlocked(d.p);
        if (hit) {
            if (glm::length(d.p - cam) < 22.0f && rnd() < 0.6f && splashes.size() < 3000)
                splashes.push_back({ glm::vec3(d.p.x, glm::max(d.p.y, ground) + 0.02f, d.p.z), 0.25f });
            respawn(d, cam, false);
        }
    }
    for (size_t i = 0; i < splashes.size();) {
        splashes[i].life -= dt;
        splashes[i].p.y += dt * 0.3f;
        if (splashes[i].life <= 0) { splashes[i] = splashes.back(); splashes.pop_back(); } else ++i;
    }
}

void Rain::draw(const Shader& s, const glm::mat4& viewProj, const glm::vec3& cam, const glm::vec3& color) {
    int active = (int)(drops.size() * intensity);
    if (active == 0 && splashes.empty()) return;
    lineData.clear(); pointData.clear();
    for (int i = 0; i < active; ++i) {
        const Drop& d = drops[i];
        glm::vec3 dir = glm::normalize(lastDrift + glm::vec3(0, -d.speed, 0));
        float len = 0.35f + d.speed * 0.03f;
        glm::vec3 top = d.p - dir * len;
        float a = 0.35f;
        lineData.insert(lineData.end(), { top.x, top.y, top.z, 0.0f, d.p.x, d.p.y, d.p.z, a });
    }
    for (auto& sp : splashes) pointData.insert(pointData.end(), { sp.p.x, sp.p.y, sp.p.z, sp.life / 0.25f * 0.35f });

    s.use();
    s.setMat4("uViewProj", viewProj);
    s.setVec3("uViewPos", cam);
    s.setVec3("uColor", color);
    s.setFloat("uPointScale", 22.0f);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    if (!lineData.empty()) {
        s.setInt("uIsPoint", 0);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, lineData.size() * sizeof(float), lineData.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_LINES, 0, (GLsizei)(lineData.size() / 4));
    }
    if (!pointData.empty()) {
        s.setInt("uIsPoint", 1);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glBindVertexArray(svao); glBindBuffer(GL_ARRAY_BUFFER, svbo);
        glBufferData(GL_ARRAY_BUFFER, pointData.size() * sizeof(float), pointData.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_POINTS, 0, (GLsizei)(pointData.size() / 4));
        glDisable(GL_PROGRAM_POINT_SIZE);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
