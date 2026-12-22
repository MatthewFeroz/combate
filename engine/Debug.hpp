#pragma once
#include "Presentation.hpp"
#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace fl {
struct SaveSlot {
    Fight fight;
    Mode mode=Lab;
    Panel panel=Play;
    Dummy dummy=Manual;
    Move study=Idle;
    bool swapped=false;
    int wins[2]{},round=1,timer=3600,countdown=0;
    float spacing=1.22f,studySpacing=1.22f;
};

struct DebugStats {
    static constexpr int historySize = 120;
    std::array<float, historySize> frameMs{};
    std::array<float, historySize> simMs{};
    int cursor=0, count=0;
    double lastFrameMs=0, lastSimMs=0, lastDeformMs=0, lastHudMs=0, lastDrawMs=0;
    int gpuPasses=0, gpuDraws=0, gpuUniformBytes=0, uiVerts=0, uiBudget=131072;
    int width=0, height=0, samples=1;
    std::string backend="Headless";
    void record(double frame, double sim, double deform, double hud, double draw);
    double avgFrameMs() const;
    double p95FrameMs() const;
    double maxFrameMs() const;
    double avgSimMs() const;
};

struct DebugState {
    bool f3=false;
    bool hitboxes=false;   // F3+B: color-coded hitboxes, hurtboxes, CoM, support, velocity vectors
    bool grid=false;       // F3+G: 1m arena floor grid, ring & dojo bounds, distance ruler
    bool graph=true;       // F3+P: rolling 120-frame frame-time / MSPT bar graph
    bool consoleOpen=false;
    bool tickFrozen=false;
    double tickRate=60.0;
    int pendingSteps=0;
    int sprintTicks=0;
    uint16_t overrideInput[2]{};
    int overrideTicks[2]{};
    std::string inputLine;
    std::vector<std::string> history;
    int historyIndex=-1;
    std::string toast;
    float toastTimer=0;
    DebugStats stats;
    std::unordered_map<std::string, SaveSlot> saves;
    void setToast(const std::string &msg, float seconds=4.f) { toast=msg; toastTimer=seconds; }
};

struct DebugHooks {
    std::function<void()> onResetCamera;
    std::function<bool(const std::string &path)> onScreenshot;
    std::function<void(const std::string &key, bool value)> onRenderOption;
    std::function<void()> onQuit;
    std::function<void(int ticks)> onStepTicks;
};

uint64_t hashFightState(const Fight &fight);
uint16_t parseInputTokens(const std::string &spec, bool facesRight);
std::string formatInputMask(uint16_t mask);
const char *phaseName(Phase phase);
const char *resultName(Result result);

std::string stateJson(const Game &game, const DebugState &dbg);
std::string poseJson(const Game &game, int slot);
std::string perfJson(const DebugState &dbg);
std::string executeDebugCommand(const std::string &raw, Game &game, DebugState &dbg, const DebugHooks &hooks={});

void drawDebugOverlay(Presentation &renderer, const Game &game, const DebugState &dbg);
}
