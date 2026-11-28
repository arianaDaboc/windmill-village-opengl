#pragma once
#include "Common.h"
#include <functional>

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    glm::vec3 tangent;
};

class Mesh {
public:
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
    glm::vec3 bbMin{ 0.0f }, bbMax{ 0.0f };

    void upload(std::vector<Vertex>& verts, const std::vector<unsigned>& idx, bool computeTangents = true);
    void draw() const;
};

namespace Geo {

    void terrain(Mesh& m, float size, int res, const std::function<float(float, float)>& height, float uvScale);
    void box(Mesh& m, glm::vec3 size, float uvScale = 1.0f);
    void cylinder(Mesh& m, float rBottom, float rTop, float h, int seg, bool caps, float uvScale = 1.0f);
    void sphere(Mesh& m, float r, int seg, int rings, const std::function<float(glm::vec3)>& displace = nullptr);
    void torus(Mesh& m, float R, float r, int seg, int sides);
    void prismRoof(Mesh& m, float w, float h, float d, float uvScale = 1.0f);
    void plane(Mesh& m, float sizeX, float sizeZ, int res, float uvScale);
}
