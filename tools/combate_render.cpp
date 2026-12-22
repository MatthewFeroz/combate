// Pure headless offscreen Linux EGL renderer for Combate (no X11/monitor required).
// Renders exact frames with optional F3 HUD, F3+B hitboxes/vectors, F3+G grid, clay mode, and multi-angle orbits.
#include "Render.hpp"
#include "Hud.hpp"
#include "Debug.hpp"
#include "PngWrite.hpp"
#include "Platform.hpp"
#define SOKOL_IMPL
#include "sokol_gfx.h"
#include "sokol_log.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace fl;

namespace {
struct ESurface {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    bool init(int w, int h) {
        PFNEGLGETPLATFORMDISPLAYEXTPROC getPlatformDisplay =
            reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
        if (getPlatformDisplay) {
            display = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
        }
        if (display == EGL_NO_DISPLAY) display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display == EGL_NO_DISPLAY) return false;
        EGLint major = 0, minor = 0;
        if (!eglInitialize(display, &major, &minor)) return false;
        if (!eglBindAPI(EGL_OPENGL_ES_API)) return false;
        const EGLint cfgAttribs[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 24,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
            EGL_NONE
        };
        EGLConfig config{};
        EGLint numCfg = 0;
        if (!eglChooseConfig(display, cfgAttribs, &config, 1, &numCfg) || numCfg < 1) {
            const EGLint fallbackAttribs[] = {
                EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
                EGL_DEPTH_SIZE, 24,
                EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                EGL_NONE
            };
            if (!eglChooseConfig(display, fallbackAttribs, &config, 1, &numCfg) || numCfg < 1) return false;
        }
        const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctxAttribs);
        if (context == EGL_NO_CONTEXT) return false;
        const EGLint pbufAttribs[] = { EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE };
        surface = eglCreatePbufferSurface(display, config, pbufAttribs);
        if (surface == EGL_NO_SURFACE) {
            // Try surfaceless current (EGL_KHR_surfaceless_context)
            return eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context) == EGL_TRUE;
        }
        return eglMakeCurrent(display, surface, surface, context) == EGL_TRUE;
    }
    void shutdown() {
        if (display != EGL_NO_DISPLAY) {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
            if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
            eglTerminate(display);
        }
    }
};
}

int main(int argc, char **argv) {
    int width = 1280, height = 720, ticks = 0, study = 0;
    bool f3 = false, hitboxes = false, grid = false, clay = false, fast = true;
    bool swap = false, guard = false, stopOnHit = false;
    float gap = 0.f;
    std::string outPath = "combate_render.png";
    std::vector<float> angles;
    std::vector<std::string> execCmds;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> const char * { return (i + 1 < argc) ? argv[++i] : ""; };
        if (a == "--width") width = std::atoi(next());
        else if (a == "--height") height = std::atoi(next());
        else if (a == "--ticks") ticks = std::atoi(next());
        else if (a == "--study") study = std::atoi(next());
        else if (a == "--gap") gap = float(std::atof(next()));
        else if (a == "--out") outPath = next();
        else if (a == "--f3") f3 = true;
        else if (a == "--hitboxes") hitboxes = true;
        else if (a == "--grid") grid = true;
        else if (a == "--clay") clay = true;
        else if (a == "--full") fast = false;
        else if (a == "--swap") swap = true;
        else if (a == "--guard") guard = true;
        else if (a == "--stop") stopOnHit = true;
        else if (a == "--exec") execCmds.push_back(next());
        else if (a == "--angles") {
            std::string s = next();
            size_t pos = 0;
            while (pos < s.size()) {
                size_t c = s.find(',', pos);
                std::string tok = (c == std::string::npos) ? s.substr(pos) : s.substr(pos, c - pos);
                angles.push_back(float(std::atof(tok.c_str())));
                if (c == std::string::npos) break;
                pos = c + 1;
            }
        }
    }

    platformInit();
    ESurface egl;
    if (!egl.init(width, height)) {
        std::fprintf(stderr, "combate-render: failed to initialize headless EGL/GLES3 context\n");
        return 1;
    }
    const char *glRenderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    std::fprintf(stderr, "[combate-render] EGL GLES3 ready: %s (%dx%d)\n", glRenderer ? glRenderer : "unknown", width, height);

    // Create dedicated GL FBO for offscreen final render + clean glReadPixels
    GLuint fbo = 0, colorTex = 0, depthRb = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glGenTextures(1, &colorTex);
    glBindTexture(GL_TEXTURE_2D, colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
    glGenRenderbuffers(1, &depthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRb);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "combate-render: incomplete FBO\n");
        egl.shutdown();
        return 1;
    }

    sg_environment env{};
    env.defaults.color_format = SG_PIXELFORMAT_RGBA8;
    env.defaults.depth_format = SG_PIXELFORMAT_DEPTH;
    env.defaults.sample_count = 1;

    Renderer renderer;
    renderer.setup(env);
    if (fast) {
        renderer.reflections = false;
        renderer.privacyBlur = false;
    }

    Game game;
    Hud hud;
    DebugState dbg;
    dbg.f3 = f3;
    dbg.hitboxes = hitboxes;
    dbg.grid = grid;
    dbg.stats.backend = std::string("EGL-GLES3 (") + (glRenderer ? glRenderer : "sw") + ")";
    dbg.stats.width = width;
    dbg.stats.height = height;
    dbg.stats.samples = 1;

    game.boot(renderer.rigs);
    game.command(Menu::Training);
    if (swap) game.command(Menu::Swap);
    if (guard) game.command(Menu::Dummy);
    if (study > 0 && study <= Clinch) {
        game.command(studyCommands[study]);
        if (gap >= 0.55f && gap <= 3.0f) { game.studySpacing = gap; game.command(Menu::Reset); }
        if (stopOnHit) game.command(Menu::Catch);
    } else if (gap >= 0.55f && gap <= 3.0f) {
        game.spacing = gap;
        game.command(Menu::Reset);
    }
    if (clay) game.view.clay = true;

    DebugHooks hooks;
    hooks.onResetCamera = [&]() { renderer.distance = 0; };
    for (const auto &cmd : execCmds) {
        std::string resp = executeDebugCommand(cmd, game, dbg, hooks);
        if (!resp.empty()) std::fprintf(stderr, "[combate-render] %s -> %s\n", cmd.c_str(), resp.c_str());
    }

    using Clock = std::chrono::steady_clock;
    auto tSim0 = Clock::now();
    int ran = 0;
    for (int t = 0; t < ticks; ++t) {
        uint16_t in[2]{};
        for (int s : {0, 1}) {
            if (dbg.overrideTicks[s] > 0) {
                in[s] = dbg.overrideInput[s];
                if (--dbg.overrideTicks[s] == 0) dbg.overrideInput[s] = 0;
            }
        }
        game.tick(in[0], in[1]);
        ran++;
        if (stopOnHit && game.panel == Stepping) break;
    }
    double simMs = std::chrono::duration<double, std::milli>(Clock::now() - tSim0).count();

    auto renderToPng = [&](const std::string &path) {
        auto t0 = Clock::now();
        float elapsed = float(game.fight.frame) / ticksPerSecond;
        auto h0 = Clock::now();
        renderer.prepare(game.fight, elapsed, 1.f / 60.f, 0.f, width / float(height), game.view);
        hud.layout(renderer, game);
        if (dbg.f3 || dbg.hitboxes || dbg.grid) drawDebugOverlay(renderer, game, dbg);
        double hudMs = std::chrono::duration<double, std::milli>(Clock::now() - h0).count();

        sg_pass display{};
        display.swapchain.width = width;
        display.swapchain.height = height;
        display.swapchain.sample_count = 1;
        display.swapchain.color_format = SG_PIXELFORMAT_RGBA8;
        display.swapchain.depth_format = SG_PIXELFORMAT_DEPTH;
        display.swapchain.gl.framebuffer = fbo;

        renderer.draw(game.fight, elapsed, display, width, height);
        glFinish();

        sg_stats st = sg_query_stats();
        dbg.stats.gpuPasses = int(st.prev_frame.num_passes);
        dbg.stats.gpuDraws = int(st.prev_frame.num_draw);
        dbg.stats.gpuUniformBytes = int(st.prev_frame.size_apply_uniforms);
        dbg.stats.uiVerts = int(renderer.ui.vertices.size());
        double totalMs = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        dbg.stats.record(totalMs, ran ? simMs / ran : 0.0, renderer.lastDeformMs, hudMs, renderer.lastDrawMs);

        // If F3 is enabled, redraw once so the F3 panel shows live timing numbers from this render!
        if (dbg.f3 && dbg.stats.count == 1) {
            renderer.prepare(game.fight, elapsed, 1.f / 60.f, 0.f, width / float(height), game.view);
            hud.layout(renderer, game);
            drawDebugOverlay(renderer, game, dbg);
            renderer.draw(game.fight, elapsed, display, width, height);
            glFinish();
        }

        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        std::vector<uint8_t> pixels(size_t(width) * size_t(height) * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        bool ok = writePngRgba(path.c_str(), width, height, pixels.data(), true);
        std::fprintf(stderr, "[combate-render] wrote %s (%s, %.1f ms, F%d, hash=%016llx)\n",
                     path.c_str(), ok ? "ok" : "FAIL", totalMs, game.fight.frame,
                     (unsigned long long)hashFightState(game.fight));
        return ok;
    };

    bool allOk = true;
    if (angles.empty()) {
        allOk = renderToPng(outPath);
    } else {
        if (!game.view.focus) game.view.focus = 1;
        size_t dot = outPath.rfind('.');
        std::string stem = (dot == std::string::npos) ? outPath : outPath.substr(0, dot);
        std::string ext = (dot == std::string::npos) ? ".png" : outPath.substr(dot);
        for (float deg : angles) {
            game.view.azimuth = deg * pi / 180.f;
            char suffix[32];
            std::snprintf(suffix, sizeof(suffix), "_az%d", int(deg));
            allOk &= renderToPng(stem + suffix + ext);
        }
    }

    sg_shutdown();
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &colorTex);
    glDeleteRenderbuffers(1, &depthRb);
    egl.shutdown();
    return allOk ? 0 : 1;
}
