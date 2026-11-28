#include "Shader.h"
#include <fstream>
#include <sstream>

static std::string readFile(const std::string& path) {
    std::ifstream f(findAsset(path), std::ios::binary);
    if (!f) { std::fprintf(stderr, "Cannot open shader file: %s\n", path.c_str()); return ""; }
    std::stringstream ss; ss << f.rdbuf();
    return ss.str();
}

static GLuint compile(GLenum type, const std::string& src, const std::string& name) {
    GLuint s = glCreateShader(type);
    const char* c = src.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader compile error in %s:\n%s\n", name.c_str(), log);
    }
    return s;
}

bool Shader::load(const std::string& vertFile, const std::string& fragFile) {
    std::string vs = readFile(vertFile), fs = readFile(fragFile);
    if (vs.empty() || fs.empty()) return false;
    GLuint v = compile(GL_VERTEX_SHADER, vs, vertFile);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs, fragFile);
    id = glCreateProgram();
    glAttachShader(id, v); glAttachShader(id, f);
    glLinkProgram(id);
    GLint ok = 0; glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]; glGetProgramInfoLog(id, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader link error (%s, %s):\n%s\n", vertFile.c_str(), fragFile.c_str(), log);
    }
    glDeleteShader(v); glDeleteShader(f);
    return ok != 0;
}
