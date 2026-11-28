#include "Mesh.h"
#include <cstddef>

void Mesh::upload(std::vector<Vertex>& v, const std::vector<unsigned>& idx, bool computeTangents) {

    if (computeTangents) {
        std::vector<glm::vec3> tan(v.size(), glm::vec3(0.0f));
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            Vertex &a = v[idx[i]], &b = v[idx[i + 1]], &c = v[idx[i + 2]];
            glm::vec3 e1 = b.pos - a.pos, e2 = c.pos - a.pos;
            glm::vec2 d1 = b.uv - a.uv, d2 = c.uv - a.uv;
            float det = d1.x * d2.y - d2.x * d1.y;
            if (std::fabs(det) < 1e-8f) continue;
            glm::vec3 t = (e1 * d2.y - e2 * d1.y) / det;
            tan[idx[i]] += t; tan[idx[i + 1]] += t; tan[idx[i + 2]] += t;
        }
        for (size_t i = 0; i < v.size(); ++i) {
            glm::vec3 n = v[i].normal, t = tan[i];
            t = t - n * glm::dot(n, t);
            if (glm::length(t) < 1e-6f) {
                t = glm::cross(n, std::fabs(n.y) < 0.99f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));
            }
            v[i].tangent = glm::normalize(t);
        }
    }
    bbMin = glm::vec3(1e30f); bbMax = glm::vec3(-1e30f);
    for (auto& x : v) { bbMin = glm::min(bbMin, x.pos); bbMax = glm::max(bbMax, x.pos); }

    if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenBuffers(1, &ebo); }
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vertex), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));
    glBindVertexArray(0);
    indexCount = (GLsizei)idx.size();
}

void Mesh::draw() const {
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
}

namespace Geo {

void terrain(Mesh& m, float size, int res, const std::function<float(float, float)>& height, float uvScale) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    float step = size / res, half = size * 0.5f;
    for (int j = 0; j <= res; ++j)
        for (int i = 0; i <= res; ++i) {
            float x = -half + i * step, z = -half + j * step;

            float e = step;
            float hL = height(x - e, z), hR = height(x + e, z), hD = height(x, z - e), hU = height(x, z + e);
            glm::vec3 n = glm::normalize(glm::vec3(hL - hR, 2.0f * e, hD - hU));
            Vertex vt{};
            vt.pos = { x, height(x, z), z };
            vt.normal = n;
            vt.uv = { x / uvScale, z / uvScale };
            v.push_back(vt);
        }
    for (int j = 0; j < res; ++j)
        for (int i = 0; i < res; ++i) {
            unsigned a = j * (res + 1) + i, b = a + 1, c = a + res + 1, d = c + 1;
            idx.insert(idx.end(), { a, c, b, b, c, d });
        }
    m.upload(v, idx);
}

void plane(Mesh& m, float sx, float sz, int res, float uvScale) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    for (int j = 0; j <= res; ++j)
        for (int i = 0; i <= res; ++i) {
            float x = -sx * 0.5f + sx * i / res, z = -sz * 0.5f + sz * j / res;
            Vertex vt{}; vt.pos = { x, 0, z }; vt.normal = { 0, 1, 0 }; vt.uv = { x / uvScale, z / uvScale };
            v.push_back(vt);
        }
    for (int j = 0; j < res; ++j)
        for (int i = 0; i < res; ++i) {
            unsigned a = j * (res + 1) + i, b = a + 1, c = a + res + 1, d = c + 1;
            idx.insert(idx.end(), { a, c, b, b, c, d });
        }
    m.upload(v, idx);
}

static void addQuad(std::vector<Vertex>& v, std::vector<unsigned>& idx, glm::vec3 p0, glm::vec3 p1, glm::vec3 p2, glm::vec3 p3,
                    glm::vec3 n, glm::vec2 uvSize) {
    unsigned b = (unsigned)v.size();
    Vertex a{}; a.normal = n;
    a.pos = p0; a.uv = { 0, 0 }; v.push_back(a);
    a.pos = p1; a.uv = { uvSize.x, 0 }; v.push_back(a);
    a.pos = p2; a.uv = { uvSize.x, uvSize.y }; v.push_back(a);
    a.pos = p3; a.uv = { 0, uvSize.y }; v.push_back(a);
    idx.insert(idx.end(), { b, b + 1, b + 2, b, b + 2, b + 3 });
}

void box(Mesh& m, glm::vec3 s, float uvScale) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    glm::vec3 h = s * 0.5f;
    float u = 1.0f / uvScale;

    addQuad(v, idx, { -h.x, -h.y, h.z }, { h.x, -h.y, h.z }, { h.x, h.y, h.z }, { -h.x, h.y, h.z }, { 0, 0, 1 }, { s.x * u, s.y * u });
    addQuad(v, idx, { h.x, -h.y, -h.z }, { -h.x, -h.y, -h.z }, { -h.x, h.y, -h.z }, { h.x, h.y, -h.z }, { 0, 0, -1 }, { s.x * u, s.y * u });
    addQuad(v, idx, { h.x, -h.y, h.z }, { h.x, -h.y, -h.z }, { h.x, h.y, -h.z }, { h.x, h.y, h.z }, { 1, 0, 0 }, { s.z * u, s.y * u });
    addQuad(v, idx, { -h.x, -h.y, -h.z }, { -h.x, -h.y, h.z }, { -h.x, h.y, h.z }, { -h.x, h.y, -h.z }, { -1, 0, 0 }, { s.z * u, s.y * u });
    addQuad(v, idx, { -h.x, h.y, h.z }, { h.x, h.y, h.z }, { h.x, h.y, -h.z }, { -h.x, h.y, -h.z }, { 0, 1, 0 }, { s.x * u, s.z * u });
    addQuad(v, idx, { -h.x, -h.y, -h.z }, { h.x, -h.y, -h.z }, { h.x, -h.y, h.z }, { -h.x, -h.y, h.z }, { 0, -1, 0 }, { s.x * u, s.z * u });
    m.upload(v, idx);
}

void cylinder(Mesh& m, float r0, float r1, float h, int seg, bool caps, float uvScale) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    float slope = (r0 - r1) / h;
    float circ = glm::two_pi<float>() * glm::max(r0, r1);
    for (int i = 0; i <= seg; ++i) {
        float a = glm::two_pi<float>() * i / seg;
        float c = std::cos(a), s = std::sin(a);
        glm::vec3 n = glm::normalize(glm::vec3(c, slope, s));
        Vertex b{}; b.normal = n;
        b.pos = { c * r0, 0, s * r0 }; b.uv = { circ * i / seg / uvScale, 0 }; v.push_back(b);
        b.pos = { c * r1, h, s * r1 }; b.uv = { circ * i / seg / uvScale, h / uvScale }; v.push_back(b);
    }
    for (int i = 0; i < seg; ++i) {
        unsigned a = i * 2, b = a + 1, c = a + 2, d = a + 3;
        idx.insert(idx.end(), { a, b, c, c, b, d });
    }
    if (caps) {
        for (int top = 0; top < 2; ++top) {
            float r = top ? r1 : r0; if (r <= 0.0f) continue;
            float y = top ? h : 0.0f;
            glm::vec3 n(0, top ? 1.0f : -1.0f, 0);
            unsigned centre = (unsigned)v.size();
            Vertex cv{}; cv.pos = { 0, y, 0 }; cv.normal = n; cv.uv = { 0.5f, 0.5f }; v.push_back(cv);
            for (int i = 0; i <= seg; ++i) {
                float a = glm::two_pi<float>() * i / seg;
                Vertex e{}; e.pos = { std::cos(a) * r, y, std::sin(a) * r }; e.normal = n;
                e.uv = { 0.5f + 0.5f * std::cos(a) * r / uvScale, 0.5f + 0.5f * std::sin(a) * r / uvScale };
                v.push_back(e);
            }
            for (int i = 0; i < seg; ++i) {
                if (top) idx.insert(idx.end(), { centre, centre + 2 + i, centre + 1 + i });
                else     idx.insert(idx.end(), { centre, centre + 1 + i, centre + 2 + i });
            }
        }
    }
    m.upload(v, idx);
}

void sphere(Mesh& m, float r, int seg, int rings, const std::function<float(glm::vec3)>& displace) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    for (int j = 0; j <= rings; ++j) {
        float phi = glm::pi<float>() * j / rings;
        for (int i = 0; i <= seg; ++i) {
            float th = glm::two_pi<float>() * i / seg;
            glm::vec3 d(std::sin(phi) * std::cos(th), std::cos(phi), std::sin(phi) * std::sin(th));

            if (i == seg) d = glm::vec3(std::sin(phi), std::cos(phi), 0.0f);
            float rr = r * (displace ? displace(d) : 1.0f);
            Vertex vt{}; vt.pos = d * rr; vt.normal = d; vt.uv = { (float)i / seg * 2.0f, (float)j / rings };
            v.push_back(vt);
        }
    }
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < seg; ++i) {
            unsigned a = j * (seg + 1) + i, b = a + 1, c = a + seg + 1, d = c + 1;
            idx.insert(idx.end(), { a, b, c, b, d, c });
        }
    if (displace) {

        for (auto& x : v) x.normal = glm::vec3(0.0f);
        for (size_t i = 0; i < idx.size(); i += 3) {
            glm::vec3 n = glm::cross(v[idx[i + 1]].pos - v[idx[i]].pos, v[idx[i + 2]].pos - v[idx[i]].pos);
            for (int k = 0; k < 3; ++k) v[idx[i + k]].normal += n;
        }

        for (int j = 0; j <= rings; ++j) {
            unsigned a = j * (seg + 1), b = a + seg;
            glm::vec3 n = v[a].normal + v[b].normal; v[a].normal = v[b].normal = n;
        }
        for (int p = 0; p <= rings; p += rings) {
            glm::vec3 n(0.0f);
            for (int i = 0; i <= seg; ++i) n += v[p * (seg + 1) + i].normal;
            for (int i = 0; i <= seg; ++i) v[p * (seg + 1) + i].normal = n;
        }
        for (auto& x : v) x.normal = glm::length(x.normal) > 0 ? glm::normalize(x.normal) : glm::normalize(x.pos);
    }
    m.upload(v, idx);
}

void torus(Mesh& m, float R, float r, int seg, int sides) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    for (int i = 0; i <= seg; ++i) {
        float u = glm::two_pi<float>() * i / seg;
        glm::vec3 c(std::cos(u) * R, std::sin(u) * R, 0);
        for (int j = 0; j <= sides; ++j) {
            float w = glm::two_pi<float>() * j / sides;
            glm::vec3 n(std::cos(u) * std::cos(w), std::sin(u) * std::cos(w), std::sin(w));
            Vertex vt{}; vt.pos = c + n * r; vt.normal = n; vt.uv = { (float)i / seg * 8.0f, (float)j / sides };
            v.push_back(vt);
        }
    }
    for (int i = 0; i < seg; ++i)
        for (int j = 0; j < sides; ++j) {
            unsigned a = i * (sides + 1) + j, b = a + 1, c = a + sides + 1, d = c + 1;
            idx.insert(idx.end(), { a, c, b, b, c, d });
        }
    m.upload(v, idx);
}

void prismRoof(Mesh& m, float w, float h, float d, float uvScale) {
    std::vector<Vertex> v; std::vector<unsigned> idx;
    float hw = w * 0.5f, hd = d * 0.5f, u = 1.0f / uvScale;
    float slopeLen = std::sqrt(hw * hw + h * h);
    glm::vec3 nL = glm::normalize(glm::vec3(-h, hw, 0)), nR = glm::normalize(glm::vec3(h, hw, 0));

    addQuad(v, idx, { -hw, 0, hd }, { -hw, 0, -hd }, { 0, h, -hd }, { 0, h, hd }, nL, { d * u, slopeLen * u });
    addQuad(v, idx, { hw, 0, -hd }, { hw, 0, hd }, { 0, h, hd }, { 0, h, -hd }, nR, { d * u, slopeLen * u });

    for (int s = 0; s < 2; ++s) {
        float z = s ? -hd : hd; glm::vec3 n(0, 0, s ? -1.0f : 1.0f);
        unsigned b = (unsigned)v.size();
        Vertex a{}; a.normal = n;
        a.pos = { -hw, 0, z }; a.uv = { 0, 0 }; v.push_back(a);
        a.pos = { hw, 0, z }; a.uv = { w * u, 0 }; v.push_back(a);
        a.pos = { 0, h, z }; a.uv = { hw * u, h * u }; v.push_back(a);
        if (s) idx.insert(idx.end(), { b, b + 2, b + 1 }); else idx.insert(idx.end(), { b, b + 1, b + 2 });
    }
    m.upload(v, idx);
}

}
