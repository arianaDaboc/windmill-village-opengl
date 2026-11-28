#include "Common.h"
#include "Shader.h"
#include "Camera.h"
#include "Scene.h"
#include "Rain.h"
#include <fstream>
#include <cstring>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

using glm::vec3; using glm::mat4;

#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

std::string findAsset(const std::string& rel) {
    const char* prefixes[] = { "", "./", "../", "../../", "../../../", "GPScene/", "../GPScene/" };
    for (auto p : prefixes) {
        std::string path = std::string(p) + rel;
        std::ifstream f(path);
        if (f.good()) return path;
    }
    return rel;
}

struct Atmosphere {
    vec3 sunDir;
    vec3 sunColor;
    vec3 ambient;
    vec3 zenith, horizon, fog;
    float night;
    float lamps;
    float exposure;
    float fogScale;
};
static Atmosphere lerp(const Atmosphere& a, const Atmosphere& b, float t) {
    Atmosphere r;
    r.sunDir = glm::normalize(glm::mix(a.sunDir, b.sunDir, t));
    r.sunColor = glm::mix(a.sunColor, b.sunColor, t);
    r.ambient = glm::mix(a.ambient, b.ambient, t);
    r.zenith = glm::mix(a.zenith, b.zenith, t);
    r.horizon = glm::mix(a.horizon, b.horizon, t);
    r.fog = glm::mix(a.fog, b.fog, t);
    r.night = glm::mix(a.night, b.night, t);
    r.lamps = glm::mix(a.lamps, b.lamps, t);
    r.exposure = glm::mix(a.exposure, b.exposure, t);
    r.fogScale = glm::mix(a.fogScale, b.fogScale, t);
    return r;
}
static const Atmosphere PRESETS[3] = {

    { glm::normalize(vec3(0.45f, 0.75f, 0.35f)), vec3(1.0f, 0.95f, 0.86f) * 3.2f, vec3(0.42f, 0.48f, 0.6f) * 0.8f,
      vec3(0.22f, 0.42f, 0.85f), vec3(0.72f, 0.80f, 0.90f), vec3(0.66f, 0.72f, 0.80f), 0.0f, 0.0f, 0.85f, 0.55f },

    { glm::normalize(vec3(-0.75f, 0.16f, -0.55f)), vec3(1.0f, 0.55f, 0.28f) * 2.6f, vec3(0.32f, 0.3f, 0.4f) * 0.55f,
      vec3(0.10f, 0.14f, 0.36f), vec3(0.95f, 0.52f, 0.30f), vec3(0.50f, 0.40f, 0.42f), 0.55f, 0.8f, 1.1f, 1.0f },

    { glm::normalize(vec3(0.3f, 0.55f, -0.45f)), vec3(0.45f, 0.55f, 0.85f) * 0.55f, vec3(0.06f, 0.08f, 0.14f),
      vec3(0.008f, 0.012f, 0.035f), vec3(0.03f, 0.04f, 0.075f), vec3(0.03f, 0.035f, 0.05f), 1.0f, 1.0f, 1.6f, 1.0f },
};
static const char* PRESET_NAMES[3] = { "Day", "Dusk", "Night" };

struct App {
    GLFWwindow* window = nullptr;
    int width = 1600, height = 900;
    Camera cam;
    Scene scene;
    Rain rain;
    Shader sceneShader, depthShader, skyShader, rainShader, brightShader, blurShader, postShader;

    int renderMode = 0;
    bool flatShading = false, normalMaps = true, textures = true;
    bool shadows = true, fog = true, raining = true, paused = false;
    bool flashlight = false, lampsOn = true, sunOn = true, searchOn = true;
    bool collisions = true, mouseCaptured = true, bloom = true;
    int filterMode = Tex::ANISOTROPIC;
    float fogDensity = 0.008f, windStrength = 0.55f;
    int preset = 1, prevPreset = 1; float presetBlend = 1.0f;

    int selection = -1;
    bool leftDown = false, rightDown = false;
    double lastX = 0, lastY = 0; bool firstMouse = true;

    float time = 0.0f, wetness = 0.6f, flash = 0.0f, nextFlash = 6.0f;
    bool touring = false; float tourT = 0.0f;

    GLuint shadowFBO = 0, shadowTex = 0; int shadowSize = 2048;
    GLuint msFBO = 0, msColor = 0, msDepth = 0, hdrFBO = 0, hdrTex = 0;
    GLuint bloomFBO[2] = { 0, 0 }, bloomTex[2] = { 0, 0 };
    GLuint emptyVAO = 0;
    int samples = 2;

    std::string shotFile; int shotFrame = -1; int frame = 0; bool requestShot = false;
};
static App app;

static int selectedEntity() { return app.selection >= 0 ? app.scene.selectables[app.selection] : -1; }

static void printHelp() {
    std::printf(
        "\n===================== CONTROLS =====================\n"
        " Camera : W A S D move, Space / C up / down, Shift = faster\n"
        "          mouse = look around (M toggles mouse capture; when free, hold right button to look)\n"
        "          scroll = zoom (field of view)\n"
        " Tour   : T  start / stop the animated camera tour\n"
        " Objects: Tab / Shift+Tab select next / previous object (highlighted), Backspace = reset it\n"
        "          arrows = move X/Z, PageUp/PageDown = move Y, Q/E = rotate (yaw), Z/X = tilt,\n"
        "          + / - = scale, left mouse drag = rotate, Ctrl+scroll = scale\n"
        " Display: 1 solid, 2 wireframe, 3 points, 4 flat (polygonal) / smooth shading\n"
        "          5 texture filtering / LOD mode, 6 normal maps, 7 textures on/off, B bloom\n"
        " Lights : N cycle Day / Dusk / Night, K sun/moon, L street lamps + lantern,\n"
        "          F flashlight (spot), J search light (spot), O shadows\n"
        " Weather: R rain, G fog, [ / ] fog density, , / . wind strength\n"
        " Other  : V collisions, P pause animation, F3 anti-aliasing 2x/4x/off, F12 screenshot, H help, Esc quit\n"
        "====================================================\n\n");
}

static void createRenderTargets() {
    int w = glm::max(app.width, 1), h = glm::max(app.height, 1);
    if (app.msFBO) {
        glDeleteFramebuffers(1, &app.msFBO); glDeleteRenderbuffers(1, &app.msColor); glDeleteRenderbuffers(1, &app.msDepth);
        glDeleteFramebuffers(1, &app.hdrFBO); glDeleteTextures(1, &app.hdrTex);
        glDeleteFramebuffers(2, app.bloomFBO); glDeleteTextures(2, app.bloomTex);
    }

    glGenFramebuffers(1, &app.msFBO); glBindFramebuffer(GL_FRAMEBUFFER, app.msFBO);
    glGenRenderbuffers(1, &app.msColor); glBindRenderbuffer(GL_RENDERBUFFER, app.msColor);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, app.samples, GL_RGBA16F, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, app.msColor);
    glGenRenderbuffers(1, &app.msDepth); glBindRenderbuffer(GL_RENDERBUFFER, app.msDepth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, app.samples, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, app.msDepth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "MSAA framebuffer incomplete\n");

    auto makeTex = [](GLuint& t, int tw, int th) {
        glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, tw, th, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    glGenFramebuffers(1, &app.hdrFBO); glBindFramebuffer(GL_FRAMEBUFFER, app.hdrFBO);
    makeTex(app.hdrTex, w, h);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, app.hdrTex, 0);

    glGenFramebuffers(2, app.bloomFBO);
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, app.bloomFBO[i]);
        makeTex(app.bloomTex[i], w / 2 + 1, h / 2 + 1);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, app.bloomTex[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void createShadowMap() {
    glGenFramebuffers(1, &app.shadowFBO);
    glGenTextures(1, &app.shadowTex);
    glBindTexture(GL_TEXTURE_2D, app.shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, app.shadowSize, app.shadowSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindFramebuffer(GL_FRAMEBUFFER, app.shadowFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, app.shadowTex, 0);
    glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

struct TourKey { vec3 pos, target; };
static const TourKey TOUR[] = {
    { { 0, 6, 55 }, { 0, 6, 0 } },
    { { 30, 5, 40 }, { 34, 0, 22 } },
    { { 45, 3, 10 }, { 20, 2, -10 } },
    { { 25, 2.2f, -30 }, { 0, 8, 0 } },
    { { -15, 14, -28 }, { 0, 10, 0 } },
    { { -38, 10, 5 }, { -36, 8, 20 } },
    { { -30, 4, 40 }, { 0, 3, 15 } },
    { { -8, 2, 22 }, { 0, 2, 0 } },
};
static const int TOUR_N = sizeof(TOUR) / sizeof(TOUR[0]);
static const float TOUR_SEG = 6.0f;

static vec3 catmullRom(vec3 p0, vec3 p1, vec3 p2, vec3 p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) + (-p0 + p2) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}
static void updateTour(float dt) {
    app.tourT += dt;
    float u = app.tourT / TOUR_SEG;
    int i = (int)u % TOUR_N; float t = u - std::floor(u);
    auto K = [](int k) { return TOUR[(k % TOUR_N + TOUR_N) % TOUR_N]; };
    float s = t * t * (3 - 2 * t) * 0.3f + t * 0.7f;
    vec3 p = catmullRom(K(i - 1).pos, K(i).pos, K(i + 1).pos, K(i + 2).pos, s);
    vec3 g = catmullRom(K(i - 1).target, K(i).target, K(i + 1).target, K(i + 2).target, s);
    p.y = glm::max(p.y, app.scene.heightAt(p.x, p.z) + 1.5f);
    app.cam.position = p;
    app.cam.lookAt(g);
}

static void saveScreenshot(const std::string& file) {
    std::vector<unsigned char> px(app.width * app.height * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, app.width, app.height, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    stbi_flip_vertically_on_write(1);
    stbi_write_png(file.c_str(), app.width, app.height, 3, px.data(), app.width * 3);
    std::printf("Saved screenshot %s\n", file.c_str());
}

static void keyCallback(GLFWwindow* w, int key, int, int action, int mods) {
    if (action != GLFW_PRESS) return;
    switch (key) {
    case GLFW_KEY_ESCAPE: glfwSetWindowShouldClose(w, 1); break;
    case GLFW_KEY_1: app.renderMode = 0; break;
    case GLFW_KEY_2: app.renderMode = 1; break;
    case GLFW_KEY_3: app.renderMode = 2; break;
    case GLFW_KEY_4: app.flatShading = !app.flatShading; break;
    case GLFW_KEY_5: app.filterMode = (app.filterMode + 1) % Tex::FILTER_COUNT; Tex::setFilterMode(app.filterMode);
        std::printf("Texture filtering: %s\n", Tex::filterName(app.filterMode)); break;
    case GLFW_KEY_6: app.normalMaps = !app.normalMaps; break;
    case GLFW_KEY_7: app.textures = !app.textures; break;
    case GLFW_KEY_B: app.bloom = !app.bloom; break;
    case GLFW_KEY_N: app.prevPreset = app.preset; app.preset = (app.preset + 1) % 3; app.presetBlend = 0.0f; break;
    case GLFW_KEY_K: app.sunOn = !app.sunOn; break;
    case GLFW_KEY_L: app.lampsOn = !app.lampsOn; break;
    case GLFW_KEY_F: app.flashlight = !app.flashlight; break;
    case GLFW_KEY_J: app.searchOn = !app.searchOn; break;
    case GLFW_KEY_O: app.shadows = !app.shadows; break;
    case GLFW_KEY_R: app.raining = !app.raining; break;
    case GLFW_KEY_G: app.fog = !app.fog; break;
    case GLFW_KEY_LEFT_BRACKET: app.fogDensity = glm::max(0.002f, app.fogDensity - 0.003f); break;
    case GLFW_KEY_RIGHT_BRACKET: app.fogDensity = glm::min(0.08f, app.fogDensity + 0.003f); break;
    case GLFW_KEY_COMMA: app.windStrength = glm::max(0.0f, app.windStrength - 0.1f); break;
    case GLFW_KEY_PERIOD: app.windStrength = glm::min(1.5f, app.windStrength + 0.1f); break;
    case GLFW_KEY_V: app.collisions = !app.collisions; break;
    case GLFW_KEY_P: app.paused = !app.paused; break;
    case GLFW_KEY_T: app.touring = !app.touring; app.tourT = 0.0f; break;
    case GLFW_KEY_H: printHelp(); break;
    case GLFW_KEY_F12: app.requestShot = true; break;
    case GLFW_KEY_F3: {
        GLint maxS = 1; glGetIntegerv(GL_MAX_SAMPLES, &maxS);
        app.samples = app.samples == 2 ? 4 : (app.samples == 4 ? 0 : 2);
        app.samples = glm::min(app.samples, (int)maxS);
        createRenderTargets();
        std::printf("Anti-aliasing: %s\n", app.samples ? (std::to_string(app.samples) + "x MSAA").c_str() : "off");
        break; }
    case GLFW_KEY_M:
        app.mouseCaptured = !app.mouseCaptured;
        glfwSetInputMode(w, GLFW_CURSOR, app.mouseCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        app.firstMouse = true; break;
    case GLFW_KEY_TAB: {
        int n = (int)app.scene.selectables.size();
        if (mods & GLFW_MOD_SHIFT) app.selection = app.selection < 0 ? n - 1 : app.selection - 1;
        else app.selection = app.selection + 1 >= n ? -1 : app.selection + 1;
        int e = selectedEntity();
        std::printf("Selected: %s\n", e >= 0 ? app.scene.entities[e].name.c_str() : "none");
        break; }
    case GLFW_KEY_BACKSPACE: {
        int e = selectedEntity();
        if (e >= 0) { auto& en = app.scene.entities[e]; en.userPos = vec3(0); en.userRot = vec3(0); en.userScale = 1.0f; }
        break; }
    default: break;
    }
}

static void mouseButtonCallback(GLFWwindow*, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT) app.leftDown = action == GLFW_PRESS;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) app.rightDown = action == GLFW_PRESS;
}

static void cursorCallback(GLFWwindow*, double x, double y) {
    if (app.firstMouse) { app.lastX = x; app.lastY = y; app.firstMouse = false; }
    float dx = (float)(x - app.lastX), dy = (float)(y - app.lastY);
    app.lastX = x; app.lastY = y;
    int e = selectedEntity();
    if (app.leftDown && e >= 0) {

        app.scene.entities[e].userRot.y += dx * 0.4f;
        app.scene.entities[e].userRot.x = glm::clamp(app.scene.entities[e].userRot.x + dy * 0.4f, -80.0f, 80.0f);
        return;
    }
    if (!app.touring && (app.mouseCaptured || app.rightDown)) app.cam.rotate(dx, dy);
}

static void scrollCallback(GLFWwindow* w, double, double yoff) {
    int e = selectedEntity();
    bool ctrl = glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS || glfwGetKey(w, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
    if (ctrl && e >= 0) app.scene.entities[e].userScale = glm::clamp(app.scene.entities[e].userScale * (1.0f + 0.08f * (float)yoff), 0.2f, 4.0f);
    else app.cam.zoom((float)yoff);
}

static void framebufferCallback(GLFWwindow*, int w, int h) {
    if (w == 0 || h == 0) return;
    app.width = w; app.height = h;
    createRenderTargets();
}

static void processKeyboard(float dt) {
    GLFWwindow* w = app.window;
    auto down = [w](int k) { return glfwGetKey(w, k) == GLFW_PRESS; };

    if (!app.touring) {
        float sp = app.cam.speed * dt * (down(GLFW_KEY_LEFT_SHIFT) ? 3.0f : 1.0f);
        vec3 f = app.cam.front(), r = app.cam.right();
        vec3 move(0.0f);
        if (down(GLFW_KEY_W)) move += f;
        if (down(GLFW_KEY_S)) move -= f;
        if (down(GLFW_KEY_D)) move += r;
        if (down(GLFW_KEY_A)) move -= r;
        if (down(GLFW_KEY_SPACE)) move.y += 1.0f;
        if (down(GLFW_KEY_C)) move.y -= 1.0f;
        if (glm::length(move) > 0.0f) app.cam.position += glm::normalize(move) * sp;
    }

    int e = selectedEntity();
    if (e >= 0) {
        Entity& en = app.scene.entities[e];
        float m = 5.0f * dt, rot = 60.0f * dt;
        if (down(GLFW_KEY_LEFT)) en.userPos.x -= m;
        if (down(GLFW_KEY_RIGHT)) en.userPos.x += m;
        if (down(GLFW_KEY_UP)) en.userPos.z -= m;
        if (down(GLFW_KEY_DOWN)) en.userPos.z += m;
        if (down(GLFW_KEY_PAGE_UP)) en.userPos.y += m;
        if (down(GLFW_KEY_PAGE_DOWN)) en.userPos.y -= m;
        if (down(GLFW_KEY_Q)) en.userRot.y += rot;
        if (down(GLFW_KEY_E)) en.userRot.y -= rot;
        if (down(GLFW_KEY_Z)) en.userRot.x += rot;
        if (down(GLFW_KEY_X)) en.userRot.x -= rot;
        if (down(GLFW_KEY_EQUAL) || down(GLFW_KEY_KP_ADD)) en.userScale = glm::min(4.0f, en.userScale * (1.0f + dt));
        if (down(GLFW_KEY_MINUS) || down(GLFW_KEY_KP_SUBTRACT)) en.userScale = glm::max(0.2f, en.userScale * (1.0f - dt));
    }
}

static void setLights(const Shader& s, const Atmosphere& atm, float cloud) {
    float sunScale = app.sunOn ? (1.0f - 0.6f * cloud) : 0.0f;
    s.setVec3("uDir.direction", -atm.sunDir);
    s.setVec3("uDir.color", atm.sunColor * sunScale + vec3(0.8f, 0.85f, 1.0f) * app.flash * 4.0f);
    s.setVec3("uDir.ambient", atm.ambient * (1.0f - 0.25f * cloud) + vec3(app.flash * 0.5f));

    int np = 0;
    char buf[64];
    auto point = [&](vec3 pos, vec3 col, float lin, float quad) {
        if (np >= 8) return;
        std::snprintf(buf, sizeof(buf), "uPoint[%d].position", np); s.setVec3(buf, pos);
        std::snprintf(buf, sizeof(buf), "uPoint[%d].color", np); s.setVec3(buf, col);
        std::snprintf(buf, sizeof(buf), "uPoint[%d].constant", np); s.setFloat(buf, 1.0f);
        std::snprintf(buf, sizeof(buf), "uPoint[%d].linear", np); s.setFloat(buf, lin);
        std::snprintf(buf, sizeof(buf), "uPoint[%d].quadratic", np); s.setFloat(buf, quad);
        ++np;
    };
    float lamp = app.lampsOn ? app.scene.lampIntensity : 0.0f;
    if (lamp > 0.0f) {
        float flicker = 1.0f + 0.03f * std::sin(app.time * 23.0f);
        for (auto& l : app.scene.lampLights) point(l.pos, l.color * lamp * flicker, 0.09f, 0.032f);
        float lf = 1.0f + 0.12f * std::sin(app.time * 13.0f) * std::sin(app.time * 7.3f);
        point(app.scene.lanternPos, vec3(1.0f, 0.55f, 0.2f) * 3.0f * lamp * lf, 0.22f, 0.2f);
    }
    s.setInt("uNumPoint", np);

    int ns = 0;
    auto spot = [&](vec3 pos, vec3 dir, vec3 col, float inner, float outer, float lin, float quad) {
        std::snprintf(buf, sizeof(buf), "uSpot[%d].position", ns); s.setVec3(buf, pos);
        std::snprintf(buf, sizeof(buf), "uSpot[%d].direction", ns); s.setVec3(buf, dir);
        std::snprintf(buf, sizeof(buf), "uSpot[%d].color", ns); s.setVec3(buf, col);
        std::snprintf(buf, sizeof(buf), "uSpot[%d].cutOff", ns); s.setFloat(buf, std::cos(glm::radians(inner)));
        std::snprintf(buf, sizeof(buf), "uSpot[%d].outerCutOff", ns); s.setFloat(buf, std::cos(glm::radians(outer)));
        std::snprintf(buf, sizeof(buf), "uSpot[%d].constant", ns); s.setFloat(buf, 1.0f);
        std::snprintf(buf, sizeof(buf), "uSpot[%d].linear", ns); s.setFloat(buf, lin);
        std::snprintf(buf, sizeof(buf), "uSpot[%d].quadratic", ns); s.setFloat(buf, quad);
        ++ns;
    };
    if (app.flashlight)
        spot(app.cam.position + app.cam.right() * 0.25f - app.cam.up() * 0.2f, app.cam.front(), vec3(1.0f, 0.95f, 0.85f) * 7.0f, 12.0f, 19.0f, 0.045f, 0.0075f);
    if (app.searchOn)
        spot(app.scene.searchPos, app.scene.searchDir, vec3(0.9f, 0.95f, 1.0f) * 9.0f, 8.0f, 11.5f, 0.022f, 0.0019f);
    s.setInt("uNumSpot", ns);
}

int main(int argc, char** argv) {
    int startPreset = 1; int startMode = 0; bool startRain = true; bool startTour = false; float startTime = 0.0f;
    vec3 startPos(0, 0, 0); float startYaw = 0, startPitch = 0; bool customPos = false; bool startFlash = false; bool startFlat = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--screenshot" && i + 1 < argc) app.shotFile = argv[++i];
        else if (a == "--frames" && i + 1 < argc) app.shotFrame = std::atoi(argv[++i]);
        else if (a == "--preset" && i + 1 < argc) startPreset = std::atoi(argv[++i]) % 3;
        else if (a == "--mode" && i + 1 < argc) startMode = std::atoi(argv[++i]);
        else if (a == "--norain") startRain = false;
        else if (a == "--tour") startTour = true;
        else if (a == "--flat") startFlat = true;
        else if (a == "--flashlight") startFlash = true;
        else if (a == "--time" && i + 1 < argc) startTime = (float)std::atof(argv[++i]);
        else if (a == "--size" && i + 2 < argc) { app.width = std::atoi(argv[++i]); app.height = std::atoi(argv[++i]); }
        else if (a == "--cam" && i + 5 < argc) {
            startPos = vec3(std::atof(argv[i + 1]), std::atof(argv[i + 2]), std::atof(argv[i + 3]));
            startYaw = (float)std::atof(argv[i + 4]); startPitch = (float)std::atof(argv[i + 5]); i += 5; customPos = true;
        }
    }
    if (app.shotFile.size() && app.shotFrame < 0) app.shotFrame = 5;

    if (!glfwInit()) { std::fprintf(stderr, "GLFW init failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    app.window = glfwCreateWindow(app.width, app.height, "Windmill Village - OpenGL", nullptr, nullptr);
    if (!app.window) { std::fprintf(stderr, "Could not create an OpenGL 4.1 window\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(app.window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::fprintf(stderr, "glad failed\n"); return 1; }
    std::printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    glfwGetFramebufferSize(app.window, &app.width, &app.height);

    glfwSetKeyCallback(app.window, keyCallback);
    glfwSetMouseButtonCallback(app.window, mouseButtonCallback);
    glfwSetCursorPosCallback(app.window, cursorCallback);
    glfwSetScrollCallback(app.window, scrollCallback);
    glfwSetFramebufferSizeCallback(app.window, framebufferCallback);
    if (app.shotFile.empty()) glfwSetInputMode(app.window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    else app.mouseCaptured = false;

    GLint maxSamples = 1; glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    app.samples = glm::clamp(app.samples, 0, (int)maxSamples);

    bool ok = app.sceneShader.load("shaders/scene.vert", "shaders/scene.frag");
    ok &= app.depthShader.load("shaders/depth.vert", "shaders/depth.frag");
    ok &= app.skyShader.load("shaders/fullscreen.vert", "shaders/sky.frag");
    ok &= app.rainShader.load("shaders/rain.vert", "shaders/rain.frag");
    ok &= app.brightShader.load("shaders/fullscreen.vert", "shaders/bright.frag");
    ok &= app.blurShader.load("shaders/fullscreen.vert", "shaders/blur.frag");
    ok &= app.postShader.load("shaders/fullscreen.vert", "shaders/post.frag");
    if (!ok) { std::fprintf(stderr, "Shader loading failed - is the working directory the project folder?\n"); return 1; }

    app.sceneShader.use();
    const char* samplers[] = { "uAlbedo", "uNormalMap", "uShadowMap", "uAlbedo2", "uNormal2", "uAlbedo3", "uNormal3", "uAlbedo4", "uNormal4", "uSplat", "uWaterNormal" };
    for (int i = 0; i < 11; ++i) app.sceneShader.setInt(samplers[i], i);

    app.scene.build();
    app.rain.init(6000);
    createShadowMap();
    createRenderTargets();
    glGenVertexArrays(1, &app.emptyVAO);
    printHelp();

    app.preset = app.prevPreset = startPreset; app.renderMode = startMode; app.raining = startRain;
    app.touring = startTour; app.time = startTime; app.flashlight = startFlash; app.flatShading = startFlat;
    app.wetness = startRain ? 0.8f : 0.0f;
    if (startRain) app.rain.intensity = 1.0f;
    if (customPos) { app.cam.position = startPos; app.cam.yaw = startYaw; app.cam.pitch = startPitch; }

    double last = glfwGetTime(), titleTimer = 0; int fpsFrames = 0; float fps = 0;
    while (!glfwWindowShouldClose(app.window)) {
        double now = glfwGetTime();
        float dt = (float)glm::min(now - last, 0.1);
        if (!app.shotFile.empty()) dt = 1.0f / 30.0f;
        last = now;
        glfwPollEvents();
        processKeyboard(dt);

        float simDt = app.paused ? 0.0f : dt;
        app.time += simDt;
        if (app.touring) updateTour(dt);
        if (app.collisions && !app.touring) {
            app.cam.position = app.scene.resolveCollision(app.cam.position, 0.45f);
            float g = app.scene.heightAt(app.cam.position.x, app.cam.position.z) + 1.0f;
            app.cam.position.y = glm::max(app.cam.position.y, g);
        }
        app.presetBlend = glm::min(1.0f, app.presetBlend + dt / 3.0f);
        Atmosphere atm = lerp(PRESETS[app.prevPreset], PRESETS[app.preset], app.presetBlend * app.presetBlend * (3 - 2 * app.presetBlend));

        float windAngle = 0.9f + 0.7f * std::sin(app.time * 0.05f);
        float gust = 0.85f + 0.15f * std::sin(app.time * 0.7f) * std::sin(app.time * 0.23f);
        vec3 wind = vec3(std::cos(windAngle), 0, std::sin(windAngle)) * app.windStrength * gust;

        app.wetness = glm::clamp(app.wetness + (app.raining ? simDt * 0.05f : -simDt * 0.02f), 0.0f, 0.85f);
        float cloud = app.rain.intensity;

        if (app.rain.intensity > 0.5f && !app.paused) {
            app.nextFlash -= dt;
            if (app.nextFlash <= 0) { app.flash = 1.0f; app.nextFlash = 8.0f + (std::rand() % 1000) * 0.012f; }
        }
        app.flash = glm::max(0.0f, app.flash - dt * 3.5f);
        float flashVal = app.flash * (0.6f + 0.4f * std::sin(app.flash * 40.0f));

        app.scene.lampIntensity = atm.lamps;
        app.scene.update(simDt, app.time, wind, app.cam.position, atm.night);
        app.rain.update(simDt, app.cam.position, wind, app.scene, app.raining);

        float aspect = (float)app.width / (float)glm::max(app.height, 1);
        mat4 view = app.cam.view(), proj = app.cam.projection(aspect);

        vec3 L = atm.sunDir;
        vec3 centre(0, 0, 0);
        mat4 lightView = glm::lookAt(centre + L * 140.0f, centre, vec3(0, 1, 0));
        mat4 lightProj = glm::ortho(-85.0f, 85.0f, -85.0f, 85.0f, 1.0f, 300.0f);
        mat4 lightSpace = lightProj * lightView;
        glEnable(GL_DEPTH_TEST);
        glBindFramebuffer(GL_FRAMEBUFFER, app.shadowFBO);
        glViewport(0, 0, app.shadowSize, app.shadowSize);
        glClear(GL_DEPTH_BUFFER_BIT);
        if (app.shadows) {
            glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(2.0f, 4.0f);
            app.depthShader.use();
            app.depthShader.setMat4("uLightSpace", lightSpace);
            app.depthShader.setFloat("uTime", app.time);
            app.depthShader.setVec3("uWind", wind);
            app.scene.draw(app.depthShader, true, -1, &lightSpace);
            glDisable(GL_POLYGON_OFFSET_FILL);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, app.msFBO);
        glViewport(0, 0, app.width, app.height);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        vec3 grey(glm::dot(atm.horizon, vec3(0.33f)));
        vec3 zenith = glm::mix(atm.zenith, grey * 0.5f, cloud * 0.7f);
        vec3 horizon = glm::mix(atm.horizon, grey * 0.8f, cloud * 0.6f);
        vec3 fogColor = glm::mix(atm.fog, grey * 0.75f, cloud * 0.5f) + vec3(flashVal * 0.2f);
        float fogD = app.fogDensity * atm.fogScale * (1.0f + cloud * 0.8f);

        glDepthMask(GL_FALSE);
        glDisable(GL_DEPTH_TEST);
        app.skyShader.use();
        mat4 rotView = mat4(glm::mat3(view));
        app.skyShader.setMat4("uInvViewProj", glm::inverse(proj * rotView));
        app.skyShader.setVec3("uSunDir", atm.sunDir);
        app.skyShader.setVec3("uSunColor", atm.sunColor * (app.sunOn ? 1.0f - 0.8f * cloud : 0.0f));
        app.skyShader.setVec3("uZenith", zenith);
        app.skyShader.setVec3("uHorizon", horizon);
        app.skyShader.setFloat("uNight", atm.night);
        app.skyShader.setFloat("uCloudCover", cloud);
        app.skyShader.setFloat("uTime", app.time);
        app.skyShader.setVec2("uWind", glm::vec2(wind.x, wind.z));
        app.skyShader.setInt("uFogOn", app.fog);
        app.skyShader.setVec3("uFogColor", fogColor);
        app.skyShader.setFloat("uFogDensity", fogD);
        app.skyShader.setFloat("uFlash", flashVal);
        glBindVertexArray(app.emptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);

        const Shader& S = app.sceneShader;
        S.use();
        S.setMat4("uView", view); S.setMat4("uProj", proj); S.setMat4("uLightSpace", lightSpace);
        S.setVec3("uViewPos", app.cam.position);
        S.setFloat("uTime", app.time);
        S.setVec3("uWind", wind);
        S.setInt("uUseNormalMap", app.normalMaps); S.setInt("uUseTextures", app.textures);
        S.setInt("uFlatShading", app.flatShading); S.setInt("uShadowsOn", app.shadows && app.sunOn);
        S.setInt("uFogOn", app.fog); S.setVec3("uFogColor", fogColor); S.setFloat("uFogDensity", fogD);
        S.setFloat("uWetness", app.wetness);
        S.setVec3("uSkyZenith", zenith); S.setVec3("uSkyHorizon", horizon);
        setLights(S, atm, cloud);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, app.shadowTex);

        GLenum pm = app.renderMode == 1 ? GL_LINE : app.renderMode == 2 ? GL_POINT : GL_FILL;
        glPolygonMode(GL_FRONT_AND_BACK, pm);
        glPointSize(2.0f);
        mat4 viewProj = proj * view;
        app.scene.draw(S, false, selectedEntity(), &viewProj);

        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        app.scene.drawWater(S);

        if (app.searchOn && app.renderMode == 0) {
            app.scene.beamMat->emissive = vec3(0.8f, 0.88f, 1.0f) * (0.08f + 0.25f * cloud + fogD * 6.0f) * (0.4f + atm.night);
            app.scene.beamMat->specular = 1.0f;
            glBlendFunc(GL_ONE, GL_ONE);
            glDepthMask(GL_FALSE);
            app.scene.drawBeams(S);
            glDepthMask(GL_TRUE);
        }
        glDisable(GL_BLEND);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        vec3 rainCol = atm.ambient * 1.2f + atm.sunColor * 0.12f + vec3(0.08f) + vec3(flashVal);
        if (app.lampsOn) rainCol += vec3(0.1f, 0.07f, 0.04f) * atm.lamps;
        app.rain.draw(app.rainShader, proj * view, app.cam.position, rainCol);

        glBindFramebuffer(GL_READ_FRAMEBUFFER, app.msFBO);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, app.hdrFBO);
        glBlitFramebuffer(0, 0, app.width, app.height, 0, 0, app.width, app.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(app.emptyVAO);
        int bw = app.width / 2 + 1, bh = app.height / 2 + 1;
        glViewport(0, 0, bw, bh);
        glBindFramebuffer(GL_FRAMEBUFFER, app.bloomFBO[0]);
        app.brightShader.use(); app.brightShader.setInt("uHDR", 0); app.brightShader.setFloat("uThreshold", 1.2f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, app.hdrTex);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        app.blurShader.use(); app.blurShader.setInt("uImage", 0);
        for (int i = 0; i < 4; ++i) {
            int src = i % 2, dst = 1 - src;
            glBindFramebuffer(GL_FRAMEBUFFER, app.bloomFBO[dst]);
            app.blurShader.setVec2("uDirection", src == 0 ? glm::vec2(1.0f / bw, 0) : glm::vec2(0, 1.0f / bh));
            glBindTexture(GL_TEXTURE_2D, app.bloomTex[src]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, app.width, app.height);
        app.postShader.use();
        app.postShader.setInt("uHDR", 0); app.postShader.setInt("uBloom", 1);
        app.postShader.setFloat("uExposure", atm.exposure);
        app.postShader.setFloat("uBloomStrength", app.bloom ? 0.6f : 0.0f);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, app.hdrTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, app.bloomTex[0]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);

        ++app.frame;
        if (app.requestShot) { saveScreenshot("screenshot_" + std::to_string(app.frame) + ".png"); app.requestShot = false; }
        if (!app.shotFile.empty() && app.frame >= app.shotFrame) { saveScreenshot(app.shotFile); break; }
        glfwSwapBuffers(app.window);

        ++fpsFrames; titleTimer += dt;
        if (titleTimer > 0.25) {
            fps = fpsFrames / (float)titleTimer; fpsFrames = 0; titleTimer = 0;
            int e = selectedEntity();
            const char* modes[] = { "Solid", "Wireframe", "Points" };
            char title[512];
            std::snprintf(title, sizeof(title),
                "Windmill Village | %.0f FPS | %s | %s, %s | %s | Rain %s | Fog %s | Wind %.1f | Selected: %s%s%s | H = help",
                fps, PRESET_NAMES[app.preset], modes[app.renderMode], app.flatShading ? "Flat" : "Smooth",
                Tex::filterName(app.filterMode), app.raining ? "on" : "off", app.fog ? "on" : "off", app.windStrength,
                e >= 0 ? app.scene.entities[e].name.c_str() : "none", app.touring ? " | TOUR" : "",
                app.scene.cartBlocked ? " | cart blocked!" : "");
            glfwSetWindowTitle(app.window, title);
        }
    }
    glfwTerminate();
    return 0;
}
