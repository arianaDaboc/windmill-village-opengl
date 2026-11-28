#pragma once
#include "Common.h"
#include <unordered_map>

class Shader {
public:
    GLuint id = 0;
    bool load(const std::string& vertFile, const std::string& fragFile);
    void use() const { glUseProgram(id); }

    GLint loc(const char* name) const {
        auto it = cache.find(name);
        if (it != cache.end()) return it->second;
        GLint l = glGetUniformLocation(id, name);
        cache.emplace(name, l);
        return l;
    }
    mutable std::unordered_map<std::string, GLint> cache;
    void setInt(const char* n, int v) const { glUniform1i(loc(n), v); }
    void setFloat(const char* n, float v) const { glUniform1f(loc(n), v); }
    void setVec2(const char* n, const glm::vec2& v) const { glUniform2fv(loc(n), 1, glm::value_ptr(v)); }
    void setVec3(const char* n, const glm::vec3& v) const { glUniform3fv(loc(n), 1, glm::value_ptr(v)); }
    void setVec4(const char* n, const glm::vec4& v) const { glUniform4fv(loc(n), 1, glm::value_ptr(v)); }
    void setMat3(const char* n, const glm::mat3& m) const { glUniformMatrix3fv(loc(n), 1, GL_FALSE, glm::value_ptr(m)); }
    void setMat4(const char* n, const glm::mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, glm::value_ptr(m)); }
};
