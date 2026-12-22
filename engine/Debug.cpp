#include "Debug.hpp"
#include "Contact.hpp"
#include "Deform.hpp"
#include "Motion.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace fl {
namespace {
std::string fmt(const char *format, ...) {
    char buf[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    return buf;
}

std::string lowerStr(std::string s) {
    for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> splitWords(const std::string &line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string tok;
    while (iss >> tok) tokens.push_back(tok);
    return tokens;
}

uint64_t fnvBytes(uint64_t h, const void *ptr, size_t n) {
    const uint8_t *p = static_cast<const uint8_t *>(ptr);
    for (size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

uint64_t hashFloat(uint64_t h, float v) {
    if (v == 0.f) v = 0.f;
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return fnvBytes(h, &bits, sizeof(bits));
}

uint64_t hashVec(uint64_t h, Vec v) {
    h = hashFloat(h, v.x);
    h = hashFloat(h, v.y);
    return hashFloat(h, v.z);
}

uint64_t hashBasis(uint64_t h, const Basis &b) {
    h = hashVec(h, b.x);
    h = hashVec(h, b.y);
    return hashVec(h, b.z);
}

uint64_t hashPose(uint64_t h, const Pose &p) {
    for (const auto &v : p.at) h = hashVec(h, v);
    for (const auto &r : p.rotation) h = hashBasis(h, r);
    h = hashFloat(h, p.expansion);
    h = hashFloat(h, p.grip[0]);
    h = hashFloat(h, p.grip[1]);
    h = hashVec(h, p.knuckles[0]);
    return hashVec(h, p.knuckles[1]);
}

bool parseBoolOpt(const std::string &s, bool current) {
    std::string v = lowerStr(s);
    if (v == "1" || v == "on" || v == "true" || v == "yes") return true;
    if (v == "0" || v == "off" || v == "false" || v == "no") return false;
    return !current;
}

const char *modeName(Mode m) {
    switch (m) {
        case Lab: return "training";
        case Versus: return "versus";
        case Solo: return "cpu";
    }
    return "unknown";
}

const char *panelName(Panel p) {
    switch (p) {
        case Play: return "play";
        case Pause: return "pause";
        case Help: return "help";
        case Stepping: return "stepping";
        case Title: return "title";
    }
    return "unknown";
}

const char *dummyName(Dummy d) {
    constexpr const char *names[] = {"manual","highguard","lowguard","crouch","guardjab","repeatjab","repeatcross","spar","loop"};
    return (int(d) >= 0 && int(d) < int(std::size(names))) ? names[int(d)] : "manual";
}

int parseSlot(const std::string &s) {
    std::string v = lowerStr(s);
    if (v == "p1" || v == "0" || v == "1" || v == "left") return 0;
    if (v == "p2" || v == "2" || v == "right") return 1;
    return -1;
}

Move parseMoveName(const std::string &raw) {
    std::string s = lowerStr(raw);
    if (s == "off" || s == "none" || s == "idle" || s == "0") return Idle;
    char *end = nullptr;
    long n = std::strtol(s.c_str(), &end, 10);
    if (end && *end == '\0' && n >= 0 && n <= Clinch) return Move(n);
    if (s == "jab" || s == "lead") return Lead;
    if (s == "cross" || s == "drive") return Drive;
    if (s == "bodycross" || s == "body-cross" || s == "body") return BodyCross;
    if (s == "hook" || s == "lead-hook" || s == "leadhook") return Hook;
    if (s == "low" || s == "lowkick" || s == "low-kick" || s == "chop") return Chop;
    if (s == "kick" || s == "bodykick" || s == "body-kick" || s == "round") return Round;
    if (s == "push" || s == "pushkick" || s == "push-kick") return Push;
    if (s == "knee" || s == "shortknee" || s == "short-knee") return ShortKnee;
    if (s == "trip" || s == "insidetrip" || s == "inside-trip") return Trip;
    if (s == "turn" || s == "turnthrow" || s == "turn-throw") return Turn;
    if (s == "clinch" || s == "tie") return Clinch;
    return MoveCount;
}

bool projectClipped(const Camera &lens, const Canvas &ui, Vec a, Vec b, Point &pa, Point &pb) {
    constexpr float nearZ = .12f;
    float da = dot(a - lens.eye, lens.ray);
    float db = dot(b - lens.eye, lens.ray);
    if (da < nearZ && db < nearZ) return false;
    if (da < nearZ) {
        float t = (nearZ - da) / (db - da);
        a = mix(a, b, t);
    } else if (db < nearZ) {
        float t = (nearZ - db) / (da - db);
        b = mix(b, a, t);
    }
    pa = lens.project(a, ui);
    pb = lens.project(b, ui);
    return true;
}

void drawWorldLine(Presentation &renderer, Vec a, Vec b, float stroke, Color color) {
    Point pa, pb;
    if (projectClipped(renderer.lens, renderer.ui, a, b, pa, pb)) {
        renderer.ui.line(pa, pb, stroke, color);
    }
}

void drawWorldArrow(Presentation &renderer, Vec a, Vec b, float stroke, Color color) {
    Point pa, pb;
    if (!projectClipped(renderer.lens, renderer.ui, a, b, pa, pb)) return;
    renderer.ui.line(pa, pb, stroke, color);
    float dx = pb.x - pa.x, dy = pb.y - pa.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 4.f) return;
    float ux = dx / len, uy = dy / len;
    float head = std::min(10.f, len * .35f);
    Point left{pb.x - ux * head - uy * head * .5f, pb.y - uy * head + ux * head * .5f};
    Point rightPt{pb.x - ux * head + uy * head * .5f, pb.y - uy * head - ux * head * .5f};
    renderer.ui.line(pb, left, stroke, color);
    renderer.ui.line(pb, rightPt, stroke, color);
}
}

void DebugStats::record(double frame, double sim, double deform, double hud, double draw) {
    lastFrameMs = frame;
    lastSimMs = sim;
    lastDeformMs = deform;
    lastHudMs = hud;
    lastDrawMs = draw;
    frameMs[cursor] = float(frame);
    simMs[cursor] = float(sim);
    cursor = (cursor + 1) % historySize;
    if (count < historySize) count++;
}

double DebugStats::avgFrameMs() const {
    if (!count) return 0;
    double sum = 0;
    for (int i = 0; i < count; ++i) sum += frameMs[i];
    return sum / count;
}

double DebugStats::p95FrameMs() const {
    if (!count) return 0;
    std::array<float, historySize> tmp{};
    for (int i = 0; i < count; ++i) tmp[i] = frameMs[i];
    std::sort(tmp.begin(), tmp.begin() + count);
    int idx = std::min(count - 1, int(std::ceil(count * 0.95)) - 1);
    return tmp[std::max(0, idx)];
}

double DebugStats::maxFrameMs() const {
    if (!count) return 0;
    float m = 0;
    for (int i = 0; i < count; ++i) m = std::max(m, frameMs[i]);
    return m;
}

double DebugStats::avgSimMs() const {
    if (!count) return 0;
    double sum = 0;
    for (int i = 0; i < count; ++i) sum += simMs[i];
    return sum / count;
}

uint64_t hashFightState(const Fight &f) {
    uint64_t h = 14695981039346656037ULL;
    int ints[] = {f.frame, f.freeze, f.winner, f.finishAge, f.serial,
                  int(f.last.result), int(f.last.move), f.last.attacker, f.last.frame,
                  f.last.advantage, int(f.last.site), f.tie.owner, f.tie.age, int(f.tie.move),
                  f.pin.owner, f.pin.age, f.pin.lane, f.pin.releasing};
    h = fnvBytes(h, ints, sizeof(ints));
    h = hashFloat(h, f.last.damage);
    h = hashFloat(h, f.last.impulse);
    h = hashVec(h, f.last.point);
    for (int i = 0; i < 2; ++i) {
        const Fighter &p = f.player[i];
        int pi[] = {p.id, p.stateAge, p.stun, p.guardStun, int(p.move), int(p.pending),
                    int(p.connected), int(p.guarding), int(p.doll.active), int(p.doll.landed)};
        h = fnvBytes(h, pi, sizeof(pi));
        h = hashVec(h, p.pos);
        h = hashVec(h, p.velocity);
        h = hashVec(h, p.forward);
        h = hashFloat(h, p.vitality);
        h = hashFloat(h, p.balance);
        h = hashFloat(h, p.body.pain);
        h = hashFloat(h, p.body.adrenaline);
        h = hashFloat(h, p.doll.ground);
        h = hashFloat(h, p.doll.angle);
        h = hashPose(h, p.pose);
    }
    return h;
}

const char *phaseName(Phase phase) {
    constexpr const char *names[] = {"Free","Windup","Live","Return","Stunned","Shield","Crouched","Falling","Held","Finished"};
    return (int(phase) >= 0 && int(phase) < int(std::size(names))) ? names[int(phase)] : "?";
}

const char *resultName(Result result) {
    constexpr const char *names[] = {"Quiet","Miss","Hit","Blocked","Crushed","Counter","Broken","Thrown","Knockout","Grabbed","Pinned","Released"};
    return (int(result) >= 0 && int(result) < int(std::size(names))) ? names[int(result)] : "?";
}

uint16_t parseInputTokens(const std::string &spec, bool facesRight) {
    std::string s = lowerStr(spec);
    if (s.empty() || s == "none" || s == "neutral" || s == "0" || s == "clear") return 0;
    // Allow raw numeric bitmask too
    char *end = nullptr;
    unsigned long num = std::strtoul(s.c_str(), &end, 0);
    if (end && *end == '\0') return uint16_t(num);
    uint16_t mask = 0;
    size_t pos = 0;
    while (pos < s.size()) {
        size_t next = s.find_first_of("+|,", pos);
        std::string tok = (next == std::string::npos) ? s.substr(pos) : s.substr(pos, next - pos);
        if (tok == "left" || tok == "l") mask |= Left;
        else if (tok == "right" || tok == "r") mask |= Right;
        else if (tok == "forward" || tok == "fwd" || tok == "f") mask |= facesRight ? Right : Left;
        else if (tok == "back" || tok == "b") mask |= facesRight ? Left : Right;
        else if (tok == "far" || tok == "up") mask |= Far;
        else if (tok == "near" || tok == "down") mask |= Near;
        else if (tok == "guard" || tok == "block") mask |= Guard;
        else if (tok == "duck" || tok == "crouch") mask |= Duck;
        else if (tok == "jab" || tok == "1") mask |= Jab;
        else if (tok == "cross" || tok == "2") mask |= Cross;
        else if (tok == "low" || tok == "lowkick") mask |= Low;
        else if (tok == "kick" || tok == "bodykick") mask |= Kick;
        else if (tok == "throw" || tok == "grab") mask |= Throw;
        if (next == std::string::npos) break;
        pos = next + 1;
    }
    return mask;
}

std::string formatInputMask(uint16_t mask) {
    if (!mask) return "neutral";
    static const std::pair<uint16_t, const char *> bits[] = {
        {Left,"L"},{Right,"R"},{Far,"Far"},{Near,"Near"},
        {Guard,"Guard"},{Duck,"Duck"},{Jab,"Jab"},{Cross,"Cross"},
        {Low,"Low"},{Kick,"Kick"},{Throw,"Throw"}
    };
    std::string out;
    for (auto [b, name] : bits) {
        if (mask & b) {
            if (!out.empty()) out += '+';
            out += name;
        }
    }
    return out;
}

std::string stateJson(const Game &game, const DebugState &dbg) {
    const Fight &f = game.fight;
    uint64_t h = hashFightState(f);
    std::string out;
    out.reserve(1600);
    out += fmt("{\"frame\":%d,\"freeze\":%d,\"winner\":%d,\"separation\":%.4f,\"mode\":\"%s\",\"panel\":\"%s\",\"tickFrozen\":%s,\"tickRate\":%.1f,\"hash\":\"%016llx\",",
               f.frame, f.freeze, f.winner, f.separation(), modeName(game.mode), panelName(game.panel),
               dbg.tickFrozen ? "true" : "false", dbg.tickRate, (unsigned long long)h);
    out += fmt("\"last\":{\"result\":\"%s\",\"move\":\"%s\",\"attacker\":%d,\"frame\":%d,\"damage\":%.3f,\"impulse\":%.3f,\"advantage\":%d,\"site\":\"%s\",\"point\":[%.4f,%.4f,%.4f]},",
               resultName(f.last.result), moves[f.last.move].name, f.last.attacker, f.last.frame,
               f.last.damage, f.last.impulse, f.last.advantage,
               f.last.site < SiteCount ? siteNames[f.last.site] : "None",
               f.last.point.x, f.last.point.y, f.last.point.z);
    out += fmt("\"tie\":{\"owner\":%d,\"age\":%d,\"move\":\"%s\"},\"pin\":{\"owner\":%d,\"age\":%d,\"lane\":%d,\"releasing\":%d},",
               f.tie.owner, f.tie.age, moves[f.tie.move].name, f.pin.owner, f.pin.age, f.pin.lane, f.pin.releasing);
    out += "\"fighters\":[";
    for (int i = 0; i < 2; ++i) {
        const Fighter &p = f.player[i];
        std::string inHist = p.inputBuf.formatHistory(10);
        out += fmt("{\"slot\":%d,\"id\":%d,\"name\":\"%s\",\"state\":\"%s\",\"fsmAge\":%d,"
                   "\"pos\":[%.4f,%.4f,%.4f],\"vel\":[%.4f,%.4f,%.4f],\"forward\":[%.4f,%.4f,%.4f],"
                   "\"move\":\"%s\",\"phase\":\"%s\",\"age\":%d,\"total\":%d,\"vitality\":%.2f,\"balance\":%.2f,"
                   "\"stun\":%d,\"guardStun\":%d,\"guarding\":%s,\"duck\":%.3f,\"connected\":%s,"
                   "\"homing\":%s,\"highCrush\":%s,\"lowCrush\":%s,\"cancelWindow\":%s,\"reaction\":\"%s\","
                   "\"inputHistory\":\"%s\",\"pain\":%.3f,\"adrenaline\":%.3f,\"feetGrounded\":[%s,%s],\"dollActive\":%s,\"dollGround\":%.3f}%s",
                   i, p.id, p.stats().name, fighterStateName(p.state), p.fsmAge,
                   p.pos.x, p.pos.y, p.pos.z,
                   p.velocity.x, p.velocity.y, p.velocity.z,
                   p.forward.x, p.forward.y, p.forward.z,
                   moves[p.move].name, phaseName(p.phase()), p.stateAge, p.move == Idle ? 0 : p.duration(p.move),
                   p.vitality, p.balance, p.stun, p.guardStun,
                   p.guarding ? "true" : "false", p.duck, p.connected ? "true" : "false",
                   p.isHoming() ? "true" : "false", p.isCrushingHigh() ? "true" : "false",
                   p.isCrushingLow() ? "true" : "false", p.inCancelWindow() ? "true" : "false",
                   hitReactionName(p.lastReaction), inHist.c_str(),
                   p.body.pain, p.body.adrenaline,
                   p.feet[0].grounded() ? "true" : "false", p.feet[1].grounded() ? "true" : "false",
                   p.doll.active ? "true" : "false", p.doll.ground,
                   i == 0 ? "," : "");
    }
    out += "]}";
    return out;
}

std::string poseJson(const Game &game, int slot) {
    slot = std::clamp(slot, 0, 1);
    const Fighter &f = game.fight.player[slot];
    const Rig &rig = game.fight.rigs[f.id];
    Pose p = game.fight.displayPose(slot);
    static const char *boneNames[BoneCount] = {
        "Root","Waist","Chest","Neck","Head",
        "Shoulder","Elbow","Wrist","Hip","Knee","Ankle",
        "RShoulder","RElbow","RWrist","RHip","RKnee","RAnkle"
    };
    auto segErrMm = [&](int a, int b) {
        return std::abs(length(p.at[b] - p.at[a]) - rig.span(a, b)) * 1000.f;
    };
    float maxLimbErr = std::max({
        segErrMm(Shoulder, Elbow), segErrMm(Elbow, Wrist),
        segErrMm(RShoulder, RElbow), segErrMm(RElbow, RWrist),
        segErrMm(Hip, Knee), segErrMm(Knee, Ankle),
        segErrMm(RHip, RKnee), segErrMm(RKnee, RAnkle)
    });
    float soleL = p.at[Ankle].y - soleHeight(p.rotation[Ankle], rig, 0);
    float soleR = p.at[RAnkle].y - soleHeight(p.rotation[RAnkle], rig, 1);
    std::string out = fmt("{\"slot\":%d,\"id\":%d,\"frame\":%d,\"maxLimbLengthErrorMm\":%.4f,\"soleClearanceMm\":[%.2f,%.2f],\"bones\":{",
                          slot, f.id, game.fight.frame, maxLimbErr, soleL * 1000.f, soleR * 1000.f);
    for (int b = 0; b < BoneCount; ++b) {
        out += fmt("\"%s\":[%.4f,%.4f,%.4f]%s", boneNames[b], p.at[b].x, p.at[b].y, p.at[b].z, b + 1 < BoneCount ? "," : "");
    }
    out += "}}";
    return out;
}

std::string perfJson(const DebugState &dbg) {
    double avg = dbg.stats.avgFrameMs();
    double fps = avg > 1e-4 ? 1000.0 / avg : 0.0;
    return fmt("{\"backend\":\"%s\",\"res\":[%d,%d],\"samples\":%d,\"fps\":%.1f,\"frameMs\":{\"last\":%.3f,\"avg\":%.3f,\"p95\":%.3f,\"max\":%.3f},"
               "\"mspt\":{\"last\":%.3f,\"avg\":%.3f},\"phasesMs\":{\"sim\":%.3f,\"deform\":%.3f,\"hud\":%.3f,\"draw\":%.3f},"
               "\"gpu\":{\"passes\":%d,\"draws\":%d,\"uniformBytes\":%d,\"uiVerts\":%d,\"uiBudget\":%d}}",
               dbg.stats.backend.c_str(), dbg.stats.width, dbg.stats.height, dbg.stats.samples, fps,
               dbg.stats.lastFrameMs, avg, dbg.stats.p95FrameMs(), dbg.stats.maxFrameMs(),
               dbg.stats.lastSimMs, dbg.stats.avgSimMs(),
               dbg.stats.lastSimMs, dbg.stats.lastDeformMs, dbg.stats.lastHudMs, dbg.stats.lastDrawMs,
               dbg.stats.gpuPasses, dbg.stats.gpuDraws, dbg.stats.gpuUniformBytes, dbg.stats.uiVerts, dbg.stats.uiBudget);
}

std::string executeDebugCommand(const std::string &raw, Game &game, DebugState &dbg, const DebugHooks &hooks) {
    std::string trimmed = raw;
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back()))) trimmed.pop_back();
    if (trimmed.empty()) return "";
    if (trimmed.front() == '/') trimmed.erase(trimmed.begin());
    auto args = splitWords(trimmed);
    if (args.empty()) return "";
    std::string cmd = lowerStr(args[0]);

    if (cmd == "help" || cmd == "?") {
        return "Commands: /tick <freeze|unfreeze|step [N]|rewind [N]|rate <hz>|sprint <N>|query> | "
               "/tp <gap <m>|p1 <x> <z>|p2 <x> <z>|swap|reset> | /input <p1|p2> <tokens> [ticks] | "
               "/move <name> | /move set <name> <field> <val> | /moves save [path] | /reload [path] | /fsm | "
               "/mode <training|versus|cpu> | /study <move|off> [gap] | /dummy <mode> | "
               "/health <p1|p2> <v> | /stamina <p1|p2> <v> | /cam <match|pair|p1|p2> [az] [el] [range] | "
               "/debug <f3|hitboxes|grid|graph|clay|volumes|meter|reflections|shadows|privacy> [on|off] | "
               "/save <name> | /load <name> | /state [json] | /pose <p1|p2> | /perf | /hash | /bench [ticks] | /screenshot <path.png> | /quit";
    }
    if (cmd == "move") {
        if (args.size() < 2) return "Usage: /move <name> | /move set <name> <field> <value>";
        if (lowerStr(args[1]) == "set") {
            if (args.size() < 5) return "Usage: /move set <name> <field> <value>";
            Move m = findMoveByName(args[2]);
            if (m <= Idle || m >= MoveCount) return "Unknown move: " + args[2];
            std::string msg;
            bool ok = moveTable().setField(m, args[3], args[4], &msg);
            if (ok) game.fight.revision++;
            return msg;
        }
        Move m = findMoveByName(args[1]);
        if (m == MoveCount) return "Unknown move: " + args[1];
        return moveTable().moveToJson(m);
    }
    if (cmd == "moves") {
        if (args.size() >= 2 && lowerStr(args[1]) == "save") {
            std::string path = args.size() >= 3 ? args[2] : "assets/moves.json";
            std::string err;
            bool ok = moveTable().saveJsonFile(path, &err);
            return ok ? ("Saved MoveTable to " + path) : ("Save failed: " + err);
        }
        return fmt("MoveTable v%u (%d moves). Use /move <name>, /move set <name> <field> <val>, /moves save, /reload",
                   moveTable().version, MoveCount - 1);
    }
    if (cmd == "reload") {
        std::string path = args.size() >= 2 ? args[1] : "assets/moves.json";
        std::string err;
        bool ok = moveTable().loadJsonFile(path, &err);
        if (ok) game.fight.revision++;
        return ok ? fmt("Hot-reloaded MoveTable v%u from %s", moveTable().version, path.c_str())
                  : ("Reload failed: " + err);
    }
    if (cmd == "fsm") {
        const Fight &f = game.fight;
        std::string out = fmt("{\"frame\":%d,\"moveTableVersion\":%u,\"fighters\":[", f.frame, moveTable().version);
        for (int s : {0, 1}) {
            const Fighter &p = f.player[s];
            std::string hist = p.inputBuf.formatHistory(12);
            out += fmt("{\"slot\":%d,\"state\":\"%s\",\"fsmAge\":%d,\"move\":\"%s\",\"moveAge\":%d,"
                       "\"homing\":%s,\"highCrush\":%s,\"lowCrush\":%s,\"cancel\":%s,\"reaction\":\"%s\","
                       "\"dashTimer\":%d,\"stepTimer\":%d,\"buffer\":%d,\"pending\":\"%s\",\"pendingMotion\":\"%s\",\"inputBuf\":\"%s\"}%s",
                       s, fighterStateName(p.state), p.fsmAge, moves[p.move].name, p.stateAge,
                       p.isHoming() ? "true" : "false", p.isCrushingHigh() ? "true" : "false",
                       p.isCrushingLow() ? "true" : "false", p.inCancelWindow() ? "true" : "false",
                       hitReactionName(p.lastReaction), p.dashTimer, p.stepTimer, p.buffer,
                       moves[p.pending].name, motionCommandName(p.inputBuf.pendingMotion), hist.c_str(),
                       s == 0 ? "," : "");
        }
        out += "]}";
        return out;
    }
    if (cmd == "tick") {
        if (args.size() < 2) return "Usage: /tick <freeze|unfreeze|step [N]|rewind [N]|rate <hz>|sprint <N>|query>";
        std::string sub = lowerStr(args[1]);
        if (sub == "freeze") {
            dbg.tickFrozen = true;
            return fmt("Tick frozen at F%d", game.fight.frame);
        }
        if (sub == "unfreeze" || sub == "resume") {
            dbg.tickFrozen = false;
            if (game.panel == Stepping || game.panel == Pause) game.panel = Play;
            return fmt("Tick unfrozen at F%d (rate %.1f Hz)", game.fight.frame, dbg.tickRate);
        }
        if (sub == "rate") {
            if (args.size() < 3) return fmt("Current tick rate: %.1f Hz", dbg.tickRate);
            double hz = std::clamp(std::atof(args[2].c_str()), 1.0, 2400.0);
            dbg.tickRate = hz;
            game.slow = (hz <= 20.0);
            return fmt("Tick rate set to %.1f Hz", dbg.tickRate);
        }
        if (sub == "step") {
            int n = args.size() >= 3 ? std::clamp(std::atoi(args[2].c_str()), 1, 6000) : 1;
            if (hooks.onStepTicks) {
                hooks.onStepTicks(n);
            } else {
                for (int i = 0; i < n; ++i) {
                    uint16_t in[2]{};
                    for (int s = 0; s < 2; ++s) {
                        if (dbg.overrideTicks[s] > 0) {
                            in[s] = dbg.overrideInput[s];
                            if (--dbg.overrideTicks[s] == 0) dbg.overrideInput[s] = 0;
                        }
                    }
                    game.tick(in[0], in[1], false);
                }
            }
            return fmt("Stepped %d tick(s) -> F%d (freeze=%d, last=%s)", n, game.fight.frame, game.fight.freeze, resultName(game.fight.last.result));
        }
        if (sub == "sprint") {
            int n = args.size() >= 3 ? std::clamp(std::atoi(args[2].c_str()), 1, 100000) : 60;
            auto t0 = std::chrono::steady_clock::now();
            if (hooks.onStepTicks) {
                hooks.onStepTicks(n);
            } else {
                for (int i = 0; i < n; ++i) game.tick(0, 0, false);
            }
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            return fmt("Sprinted %d ticks in %.2f ms (%.3f ms/tick, %.0f TPS) -> F%d", n, ms, ms / n, n * 1000.0 / std::max(ms, 0.001), game.fight.frame);
        }
        if (sub == "rewind") {
            int n = args.size() >= 3 ? std::max(1, std::atoi(args[2].c_str())) : 1;
            int avail = game.available;
            game.rewind(std::min(n, avail));
            if (hooks.onResetCamera) hooks.onResetCamera();
            return fmt("Rewound %d tick(s) -> F%d (history=%d)", std::min(n, avail), game.fight.frame, game.available);
        }
        if (sub == "query") {
            return fmt("F%d | frozen=%s | rate=%.1f Hz | mspt=%.3f ms | hitstop=%d | panel=%s | history=%d",
                       game.fight.frame, dbg.tickFrozen ? "true" : "false", dbg.tickRate, dbg.stats.avgSimMs(),
                       game.fight.freeze, panelName(game.panel), game.available);
        }
        return "Unknown /tick subcommand: " + sub;
    }
    if (cmd == "tp" || cmd == "pos") {
        if (args.size() < 2) return "Usage: /tp gap <m> | p1 <x> <z> | p2 <x> <z> | swap | reset";
        std::string sub = lowerStr(args[1]);
        if (sub == "reset") {
            game.reset(true);
            if (hooks.onResetCamera) hooks.onResetCamera();
            return fmt("Reset match at gap %.2f m (F%d)", game.fight.separation(), game.fight.frame);
        }
        if (sub == "swap") {
            game.command(Menu::Swap);
            if (hooks.onResetCamera) hooks.onResetCamera();
            return fmt("Swapped fighters: P1=%s, P2=%s", game.fight.player[0].stats().name, game.fight.player[1].stats().name);
        }
        if (sub == "gap" && args.size() >= 3) {
            float gap = std::clamp(float(std::atof(args[2].c_str())), 0.55f, 4.0f);
            game.spacing = gap;
            game.studySpacing = gap;
            game.fight.reset(game.fight.rigs, gap, game.swapped);
            if (hooks.onResetCamera) hooks.onResetCamera();
            return fmt("Reset fighters at gap %.2f m", game.fight.separation());
        }
        int slot = parseSlot(sub);
        if (slot >= 0 && args.size() >= 4) {
            float x = std::clamp(float(std::atof(args[2].c_str())), -ringRadius, ringRadius);
            float z = std::clamp(float(std::atof(args[3].c_str())), -ringRadius, ringRadius);
            Fighter &p = game.fight.player[slot];
            Vec delta{x - p.pos.x, 0, z - p.pos.z};
            p.pos.x = x; p.pos.z = z;
            p.velocity = {};
            p.plant(game.fight.separation(), true);
            for (auto &pt : p.pose.at) pt += delta;
            game.fight.revision++;
            return fmt("Moved P%d to (%.2f, %.2f) | separation=%.2f m", slot + 1, x, z, game.fight.separation());
        }
        return "Usage: /tp gap <m> | p1 <x> <z> | p2 <x> <z> | swap | reset";
    }
    if (cmd == "input") {
        if (args.size() >= 2 && lowerStr(args[1]) == "clear") {
            dbg.overrideInput[0] = dbg.overrideInput[1] = 0;
            dbg.overrideTicks[0] = dbg.overrideTicks[1] = 0;
            return "Cleared input overrides";
        }
        if (args.size() < 3) return "Usage: /input <p1|p2> <tokens> [ticks] | /input clear";
        int slot = parseSlot(args[1]);
        if (slot < 0) return "Expected p1 or p2";
        bool facesRight = dot(game.fight.player[slot].forward, game.fight.axis) >= 0;
        uint16_t mask = parseInputTokens(args[2], facesRight);
        int ticks = args.size() >= 4 ? std::clamp(std::atoi(args[3].c_str()), 1, 600) : 1;
        dbg.overrideInput[slot] = mask;
        dbg.overrideTicks[slot] = ticks;
        return fmt("Queued P%d input [%s] (0x%x) for %d tick(s)", slot + 1, formatInputMask(mask).c_str(), mask, ticks);
    }
    if (cmd == "mode") {
        if (args.size() < 2) return fmt("Current mode: %s", modeName(game.mode));
        std::string m = lowerStr(args[1]);
        if (m == "training" || m == "lab") game.command(Menu::Training);
        else if (m == "versus" || m == "local" || m == "2p") game.command(Menu::Local);
        else if (m == "cpu" || m == "solo" || m == "1p") game.command(Menu::Cpu);
        else return "Unknown mode (use training, versus, cpu)";
        if (hooks.onResetCamera) hooks.onResetCamera();
        return fmt("Mode set to %s", modeName(game.mode));
    }
    if (cmd == "study") {
        if (args.size() < 2) return fmt("Current study: %s (gap %.2f m)", moves[game.study].name, game.studySpacing);
        Move m = parseMoveName(args[1]);
        if (m == MoveCount) return "Unknown move: " + args[1];
        if (m == Idle) {
            if (game.study != Idle) game.command(Menu::Study);
            return "Move Study off";
        }
        if (game.mode != Lab) game.command(Menu::Training);
        game.command(studyCommands[m]);
        if (args.size() >= 3) {
            game.studySpacing = std::clamp(float(std::atof(args[2].c_str())), 0.55f, 3.0f);
            game.command(Menu::Reset);
        }
        if (hooks.onResetCamera) hooks.onResetCamera();
        return fmt("Move Study: %s at %.2f m", moves[game.study].name, game.studySpacing);
    }
    if (cmd == "dummy") {
        if (args.size() < 2) return fmt("Current dummy: %s", dummyName(game.dummy));
        std::string d = lowerStr(args[1]);
        constexpr const char *names[] = {"manual","highguard","lowguard","crouch","guardjab","repeatjab","repeatcross","spar","loop"};
        for (int i = 0; i < int(std::size(names)); ++i) {
            if (d == names[i]) {
                game.dummy = Dummy(i);
                return fmt("Dummy set to %s", names[i]);
            }
        }
        return "Unknown dummy (manual, highguard, lowguard, crouch, guardjab, repeatjab, repeatcross, spar, loop)";
    }
    if (cmd == "health" || cmd == "hp") {
        if (args.size() < 3) return "Usage: /health <p1|p2> <0..100>";
        int slot = parseSlot(args[1]);
        if (slot < 0) return "Expected p1 or p2";
        float v = std::clamp(float(std::atof(args[2].c_str())), 0.f, 100.f);
        game.fight.player[slot].vitality = v;
        game.fight.revision++;
        return fmt("P%d health set to %.1f", slot + 1, v);
    }
    if (cmd == "stamina" || cmd == "balance") {
        if (args.size() < 3) return "Usage: /stamina <p1|p2> <0..100>";
        int slot = parseSlot(args[1]);
        if (slot < 0) return "Expected p1 or p2";
        float v = std::clamp(float(std::atof(args[2].c_str())), 0.f, 100.f);
        game.fight.player[slot].balance = v;
        game.fight.revision++;
        return fmt("P%d stamina set to %.1f", slot + 1, v);
    }
    if (cmd == "cam" || cmd == "camera") {
        if (args.size() < 2) return fmt("Camera focus=%d az=%.1f deg el=%.1f deg range=%.2f",
                                        game.view.focus, game.view.azimuth * 180.f / pi, game.view.elevation * 180.f / pi, game.view.range);
        std::string f = lowerStr(args[1]);
        if (f == "match" || f == "0") game.view.focus = 0;
        else if (f == "pair" || f == "orbit" || f == "1") game.view.focus = 1;
        else if (f == "p1" || f == "2") game.view.focus = 2;
        else if (f == "p2" || f == "3") game.view.focus = 3;
        if (args.size() >= 3) game.view.azimuth = float(std::atof(args[2].c_str())) * pi / 180.f;
        if (args.size() >= 4) game.view.elevation = std::clamp(float(std::atof(args[3].c_str())) * pi / 180.f, -.82f, 1.32f);
        if (args.size() >= 5) game.view.range = std::clamp(float(std::atof(args[4].c_str())), .32f, 2.6f);
        return fmt("Camera focus=%d az=%.1f deg el=%.1f deg range=%.2f",
                   game.view.focus, game.view.azimuth * 180.f / pi, game.view.elevation * 180.f / pi, game.view.range);
    }
    if (cmd == "debug") {
        if (args.size() < 2) return fmt("f3=%d hitboxes=%d grid=%d graph=%d clay=%d volumes=%d meter=%d",
                                        dbg.f3, dbg.hitboxes, dbg.grid, dbg.graph, game.view.clay, game.volumes, game.view.meter);
        std::string k = lowerStr(args[1]);
        bool hasVal = args.size() >= 3;
        auto toggle = [&](bool &flag, const char *label) {
            flag = hasVal ? parseBoolOpt(args[2], flag) : !flag;
            return fmt("%s = %s", label, flag ? "on" : "off");
        };
        if (k == "f3" || k == "hud") return toggle(dbg.f3, "f3");
        if (k == "hitboxes" || k == "boxes" || k == "b") return toggle(dbg.hitboxes, "hitboxes");
        if (k == "grid" || k == "g") return toggle(dbg.grid, "grid");
        if (k == "graph" || k == "profiler" || k == "p") return toggle(dbg.graph, "graph");
        if (k == "clay") return toggle(game.view.clay, "clay");
        if (k == "volumes") return toggle(game.volumes, "volumes");
        if (k == "meter") return toggle(game.view.meter, "meter");
        if (k == "reflections" || k == "shadows" || k == "privacy") {
            bool val = hasVal ? parseBoolOpt(args[2], true) : false;
            if (hooks.onRenderOption) hooks.onRenderOption(k, val);
            return fmt("%s = %s", k.c_str(), val ? "on" : "off");
        }
        return "Unknown debug flag: " + k;
    }
    if (cmd == "save") {
        std::string name = args.size() >= 2 ? args[1] : "quick";
        dbg.saves[name] = {game.fight, game.mode, game.panel, game.dummy, game.study, game.swapped,
                           {game.wins[0], game.wins[1]}, game.round, game.timer, game.countdown,
                           game.spacing, game.studySpacing};
        return fmt("Saved state '%s' at F%d (hash=%016llx)", name.c_str(), game.fight.frame,
                   (unsigned long long)hashFightState(game.fight));
    }
    if (cmd == "load") {
        std::string name = args.size() >= 2 ? args[1] : "quick";
        auto it = dbg.saves.find(name);
        if (it == dbg.saves.end()) return "No save slot named '" + name + "'";
        const SaveSlot &s = it->second;
        uint64_t nextRev = game.fight.revision + 1;
        game.fight = s.fight;
        game.fight.revision = nextRev;
        game.mode = s.mode; game.panel = s.panel; game.dummy = s.dummy; game.study = s.study;
        game.swapped = s.swapped; game.wins[0] = s.wins[0]; game.wins[1] = s.wins[1];
        game.round = s.round; game.timer = s.timer; game.countdown = s.countdown;
        game.spacing = s.spacing; game.studySpacing = s.studySpacing;
        if (hooks.onResetCamera) hooks.onResetCamera();
        return fmt("Loaded state '%s' -> F%d (hash=%016llx)", name.c_str(), game.fight.frame,
                   (unsigned long long)hashFightState(game.fight));
    }
    if (cmd == "state") {
        if (args.size() >= 2 && lowerStr(args[1]) == "json") return stateJson(game, dbg);
        const Fight &f = game.fight;
        return fmt("F%d | sep=%.2fm | P1 %s (%s %s HP=%.0f ST=%.0f) | P2 %s (%s %s HP=%.0f ST=%.0f) | last=%s | hash=%016llx",
                   f.frame, f.separation(),
                   f.player[0].stats().name, moves[f.player[0].move].name, phaseName(f.player[0].phase()), f.player[0].vitality, f.player[0].balance,
                   f.player[1].stats().name, moves[f.player[1].move].name, phaseName(f.player[1].phase()), f.player[1].vitality, f.player[1].balance,
                   resultName(f.last.result), (unsigned long long)hashFightState(f));
    }
    if (cmd == "pose") {
        int slot = args.size() >= 2 ? parseSlot(args[1]) : 0;
        return poseJson(game, slot < 0 ? 0 : slot);
    }
    if (cmd == "perf") return perfJson(dbg);
    if (cmd == "hash") return fmt("%016llx", (unsigned long long)hashFightState(game.fight));
    if (cmd == "bench") {
        int ticks = args.size() >= 2 ? std::clamp(std::atoi(args[1].c_str()), 60, 100000) : 1200;
        Fight probe;
        probe.cosmetic = false;
        probe.reset(game.fight.rigs, 0.92f, false);
        auto t0 = std::chrono::steady_clock::now();
        for (int t = 0; t < ticks; ++t) {
            uint16_t a = (t % 30 == 1) ? Jab : ((t % 30 == 13) ? Cross : 0);
            probe.tick(a, Guard);
        }
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return fmt("Bench %d ticks: %.2f ms total | %.4f ms/tick | %.0f TPS (%.1fx realtime) | hash=%016llx",
                   ticks, ms, ms / ticks, ticks * 1000.0 / std::max(ms, 0.001),
                   (ticks * 1000.0 / std::max(ms, 0.001)) / 60.0, (unsigned long long)hashFightState(probe));
    }
    if (cmd == "screenshot" || cmd == "capture") {
        std::string path = args.size() >= 2 ? args[1] : "combate_capture.png";
        if (!hooks.onScreenshot) return "Screenshot not available in headless mode (use combate-render)";
        bool ok = hooks.onScreenshot(path);
        return ok ? ("Saved screenshot: " + path) : ("Failed to save screenshot: " + path);
    }
    if (cmd == "quit" || cmd == "exit") {
        if (hooks.onQuit) hooks.onQuit();
        return "Quitting";
    }
    return "Unknown command '" + cmd + "' (try /help)";
}

void drawDebugOverlay(Presentation &renderer, const Game &game, const DebugState &dbg) {
    Canvas &ui = renderer.ui;
    const Fight &fight = game.fight;
    auto project = [&](Vec point) { return renderer.lens.project(point, ui); };

    // Colors (Minecraft F3 inspired: dark translucent backing, crisp readable accents)
    constexpr Color bg = rgb(0x0b1018, 228);
    constexpr Color bgStrong = rgb(0x080c12, 238);
    constexpr Color white = rgb(0xf0f4f8);
    constexpr Color muted = rgb(0xa3b3c6);
    constexpr Color cyan = rgb(0x4de2ff);
    constexpr Color green = rgb(0x5ae67b);
    constexpr Color yellow = rgb(0xf6d04d);
    constexpr Color red = rgb(0xff5252);
    constexpr Color magenta = rgb(0xe86dff);
    constexpr Color orange = rgb(0xff9a3c);

    // 1. F3+G: World floor grid (1 m squares), ring boundary (4.55 m), dojo wall (4.16 m), distance ruler
    if (dbg.grid) {
        constexpr int half = 5;
        for (int i = -half; i <= half; ++i) {
            Color lineCol = (i == 0) ? opacity(white, .42f) : opacity(cyan, .18f);
            float w = (i == 0) ? 1.5f : 1.0f;
            drawWorldLine(renderer, {float(i), 0.002f, float(-half)}, {float(i), 0.002f, float(half)}, w, lineCol);
            drawWorldLine(renderer, {float(-half), 0.002f, float(i)}, {float(half), 0.002f, float(i)}, w, lineCol);
        }
        auto drawCircle = [&](float r, Color col, float width) {
            constexpr int segs = 48;
            for (int s = 0; s < segs; ++s) {
                float a0 = (2.f * pi * s) / segs;
                float a1 = (2.f * pi * (s + 1)) / segs;
                drawWorldLine(renderer, {std::cos(a0) * r, 0.004f, std::sin(a0) * r},
                              {std::cos(a1) * r, 0.004f, std::sin(a1) * r}, width, col);
            }
        };
        drawCircle(ringRadius, opacity(red, .68f), 2.0f);
        drawCircle(ringRadius - 0.39f, opacity(yellow, .45f), 1.4f);
        // World origin axes (X=red, Y=green, Z=cyan)
        drawWorldArrow(renderer, {0, 0.01f, 0}, {0.6f, 0.01f, 0}, 2.0f, red);
        drawWorldArrow(renderer, {0, 0.01f, 0}, {0, 0.6f, 0}, 2.0f, green);
        drawWorldArrow(renderer, {0, 0.01f, 0}, {0, 0.01f, 0.6f}, 2.0f, cyan);
        // Distance ruler between P1 and P2
        Vec p0 = flat(fight.player[0].pos) + up * 0.012f;
        Vec p1 = flat(fight.player[1].pos) + up * 0.012f;
        drawWorldLine(renderer, p0, p1, 2.2f, yellow);
        Point mid = project((p0 + p1) * 0.5f + up * 0.08f);
        std::string sepStr = fmt("%.2f m", fight.separation());
        float tw = ui.measure(sepStr, 12, Bold) + 10;
        ui.rect(mid.x - tw * .5f, mid.y - 14, tw, 18, bgStrong);
        ui.label(sepStr, mid.x, mid.y, 12, yellow, Bold, .5f);
    }

    // 2. F3+B: Enhanced Hitboxes, Hurtboxes, Center-of-Mass, Support Polygon & Velocity Vectors
    if (dbg.hitboxes) {
        for (int slot : {0, 1}) {
            const Fighter &fighter = fight.player[slot];
            Pose pose = fight.displayPose(slot);
            const Rig &rig = fight.rigs[fighter.id];
            auto capsule = [&](Vec start, Vec end, float radius, Color color, int segs = 12) {
                Point first = project(start), last = project(end);
                float size = std::abs(project(start + renderer.lens.axis * radius).x - first.x);
                ui.line(first, last, size * 2, opacity(color, .14f));
                ui.circle(first, size, 1.5f, color, segs);
                ui.circle(last, size, 1.5f, color, segs);
            };
            // Hurtboxes (cyan) & Guard capsules (yellow)
            auto zones = targets(fighter, pose);
            for (int part = 0; part < 10; ++part) {
                bool isGuard = part >= 6;
                if (isGuard && !fighter.guarding) continue;
                capsule(zones[part].from, zones[part].to, zones[part].radius, isGuard ? yellow : opacity(cyan, .78f), 10);
            }
            // Active/windup strike hitbox (red/orange)
            if (fighter.move != Idle) {
                bool live = fighter.visiblePhase() == Live;
                Color hitCol = live ? red : orange;
                if (isPunch(fighter.move)) {
                    int side = leadHand(fighter.move) ? fighter.leadSide() : sideStride - fighter.leadSide();
                    Vec w = pose.at[Wrist + side], f = pose.fist(side);
                    capsule(w, f, tipRadius(fighter.move), hitCol, 12);
                } else if (isKick(fighter.move)) {
                    Capsule leg = strikingLeg(fighter, pose);
                    capsule(leg.from, leg.to, leg.radius, hitCol, 12);
                } else if (fighter.move >= Trip) {
                    auto holds = gripTargets(fight.player[1 - slot], fight.displayPose(1 - slot));
                    for (const auto &h : holds) capsule(h.from, h.to, h.radius, opacity(magenta, .65f), 10);
                }
            }
            // Center of mass (Root) vertical plumb-line to floor + marker
            Vec com = pose.at[Root];
            Vec floorCom = flat(com) + up * 0.005f;
            drawWorldLine(renderer, com, floorCom, 1.8f, green);
            ui.circle(project(com), 4.f, 2.f, green, 10);
            ui.circle(project(floorCom), 5.f, 1.6f, green, 10);
            // Support line between grounded feet + foot plant markers
            Vec fPos[2];
            for (int ft : {0, 1}) {
                int ankle = Ankle + ft * sideStride;
                fPos[ft] = flat(pose.at[ankle]) + up * 0.005f;
                bool g = fighter.feet[ft].grounded();
                ui.circle(project(fPos[ft]), g ? 6.f : 4.f, 1.8f, g ? green : orange, 10);
                if (!g) {
                    drawWorldArrow(renderer, pose.at[ankle], fighter.feet[ft].destination + up * 0.01f, 1.5f, orange);
                }
            }
            if (fighter.feet[0].grounded() && fighter.feet[1].grounded()) {
                drawWorldLine(renderer, fPos[0], fPos[1], 2.0f, opacity(green, .8f));
            }
            // Velocity arrow (from Root)
            Vec vel = fighter.doll.active ? fighter.doll.velocity : fighter.velocity;
            if (length2(vel) > 0.0025f) {
                drawWorldArrow(renderer, com, com + vel * 0.25f, 2.2f, yellow);
            }
            // Facing vector
            drawWorldArrow(renderer, floorCom, floorCom + fighter.forward * 0.35f, 1.4f, opacity(white, .6f));
            (void)rig;
        }
        // Last impact contact point & impulse vector
        if (fight.last.result != Quiet && fight.frame - fight.last.frame <= 30) {
            Vec pt = fight.last.point;
            ui.circle(project(pt), 9.f, 2.f, red, 14);
            if (length2(fight.last.travel) > 1e-6f) {
                drawWorldArrow(renderer, pt, pt + unit(fight.last.travel) * 0.35f, 2.4f, red);
            }
        }
    }

    // 3. F3 Debug Telemetry Panels + Rolling Frame-Time/MSPT Graph
    if (dbg.f3) {
        double avg = dbg.stats.avgFrameMs();
        double fps = avg > 1e-4 ? 1000.0 / avg : 0.0;
        double p95 = dbg.stats.p95FrameMs();
        double maxMs = dbg.stats.maxFrameMs();
        double mspt = dbg.stats.avgSimMs();

        std::vector<std::string> leftLines;
        leftLines.push_back(fmt("Combate Sim [%s %dx%d %dxMSAA]", dbg.stats.backend.c_str(), dbg.stats.width, dbg.stats.height, dbg.stats.samples));
        leftLines.push_back(fmt("FPS: %.0f | Frame: %.2f ms (avg %.2f / p95 %.2f / max %.2f)", fps, dbg.stats.lastFrameMs, avg, p95, maxMs));
        leftLines.push_back(fmt("MSPT: %.3f ms | Phases sim=%.2f def=%.2f hud=%.2f draw=%.2f", mspt,
                                dbg.stats.lastSimMs, dbg.stats.lastDeformMs, dbg.stats.lastHudMs, dbg.stats.lastDrawMs));
        leftLines.push_back(fmt("GPU: %d passes | %d draws | %.1f KB ubo | UI %d/%d verts",
                                dbg.stats.gpuPasses, dbg.stats.gpuDraws, dbg.stats.gpuUniformBytes / 1024.0,
                                dbg.stats.uiVerts, dbg.stats.uiBudget));
        leftLines.push_back(fmt("Tick: F%05d | Freeze: %d | Rate: %.0f Hz%s | Mode: %s (%s)",
                                fight.frame, fight.freeze, dbg.tickRate, dbg.tickFrozen ? " [FROZEN]" : "",
                                modeName(game.mode), panelName(game.panel)));
        leftLines.push_back(fmt("Cam: eye(%.2f,%.2f,%.2f) focus=%d az=%.0f el=%.0f rng=%.2f",
                                renderer.lens.eye.x, renderer.lens.eye.y, renderer.lens.eye.z,
                                game.view.focus, game.view.azimuth * 180.f / pi, game.view.elevation * 180.f / pi, game.view.range));
        leftLines.push_back(fmt("Hash: %016llx | History: %d/600 | MoveTable v%u",
                                (unsigned long long)hashFightState(fight), game.available, moveTable().version));
        leftLines.push_back(fmt("F3:HUD  F3+B:Boxes[%s]  F3+G:Grid[%s]  F3+P:Graph[%s]  `:Console",
                                dbg.hitboxes ? "ON" : "off", dbg.grid ? "ON" : "off", dbg.graph ? "ON" : "off"));

        float xL = 12.f, y = 14.f, lineH = 16.5f;
        for (size_t i = 0; i < leftLines.size(); ++i) {
            float w = ui.measure(leftLines[i], 11.5f, Normal) + 12.f;
            ui.rect(xL - 4, y - 12, w, lineH, bg);
            Color col = (i == 0) ? cyan : (i == 1 && avg > 16.7) ? red : (i == 7) ? muted : white;
            ui.label(leftLines[i], xL + 2, y, 11.5f, col, i == 0 ? Bold : Normal);
            y += lineH + 1.f;
        }

        // Right column: Fighter telemetry & last impact
        std::vector<std::string> rightLines;
        rightLines.push_back(fmt("Separation: %.3f m | Axis: (%.2f, %.2f)", fight.separation(), fight.axis.x, fight.axis.z));
        for (int s : {0, 1}) {
            const Fighter &p = fight.player[s];
            std::string tags;
            if (p.isHoming()) tags += " [HOMING]";
            if (p.isCrushingHigh()) tags += " [HI-CRUSH]";
            if (p.isCrushingLow()) tags += " [LO-CRUSH]";
            if (p.inCancelWindow()) tags += " [CANCEL]";
            if (p.lastReaction != HitReaction::None) tags += std::string(" [") + hitReactionName(p.lastReaction) + "]";
            rightLines.push_back(fmt("P%d %s [%s:%d] pos(%.2f,%.2f) v=%.2f",
                                     s + 1, p.stats().name, fighterStateName(p.state), p.fsmAge, p.pos.x, p.pos.z, length(p.velocity)));
            rightLines.push_back(fmt("  %s %d/%d | HP %.0f ST %.0f | stun %d/%d%s",
                                     moves[p.move].name, p.stateAge, p.move == Idle ? 0 : p.duration(p.move),
                                     p.vitality, p.balance, p.stun, p.guardStun, tags.c_str()));
            rightLines.push_back(fmt("  in[%s] feet[%c%c] duck=%.2f",
                                     p.inputBuf.formatHistory(8).c_str(),
                                     p.feet[0].grounded() ? 'G' : 'A', p.feet[1].grounded() ? 'G' : 'A', p.duck));
        }
        rightLines.push_back(fmt("Last: %s %s (P%d) F%d dmg=%.1f adv=%+d [%s]",
                                 resultName(fight.last.result), moves[fight.last.move].name, fight.last.attacker + 1,
                                 fight.last.frame, fight.last.damage, fight.last.advantage, hitReactionName(fight.last.reaction)));
        if (fight.tie.owner >= 0 || fight.pin.owner >= 0) {
            rightLines.push_back(fmt("Grapple: tie(own=%d %s age=%d) pin(own=%d age=%d lane=%d)",
                                     fight.tie.owner, moves[fight.tie.move].name, fight.tie.age,
                                     fight.pin.owner, fight.pin.age, fight.pin.lane));
        }

        float xR = ui.width - 12.f, yR = 14.f;
        for (size_t i = 0; i < rightLines.size(); ++i) {
            float w = ui.measure(rightLines[i], 11.5f, Normal) + 12.f;
            ui.rect(xR - w + 4, yR - 12, w, lineH, bg);
            Color col = (i == 0) ? yellow : (i == 1 || i == 4) ? cyan : white;
            ui.label(rightLines[i], xR - 2, yR, 11.5f, col, (i == 0 || i == 1 || i == 4) ? Bold : Normal, 1.f);
            yR += lineH + 1.f;
        }

        // Rolling 120-frame Frame-Time & MSPT Bar Graph (bottom-left, Minecraft Alt+F3 style)
        if (dbg.graph && dbg.stats.count > 0) {
            float gW = 248.f, gH = 74.f;
            float gX = 12.f, gY = ui.height - gH - (dbg.consoleOpen ? 46.f : 14.f);
            ui.rect(gX, gY, gW, gH, bgStrong);
            // Reference lines: 16.67 ms (60 fps) & 33.33 ms (30 fps)
            float scaleMs = 33.33f;
            float y60 = gY + gH - (16.67f / scaleMs) * (gH - 16.f);
            ui.rect(gX, y60, gW, 1.f, opacity(yellow, .45f));
            ui.label("Frame ms (60fps line) / MSPT", gX + 6, gY + 12, 10.f, muted);
            int n = dbg.stats.count;
            float barW = (gW - 8.f) / DebugStats::historySize;
            for (int i = 0; i < n; ++i) {
                int idx = (dbg.stats.cursor - n + i + DebugStats::historySize) % DebugStats::historySize;
                float fm = dbg.stats.frameMs[idx];
                float sm = dbg.stats.simMs[idx];
                float hF = std::min(gH - 16.f, (fm / scaleMs) * (gH - 16.f));
                float hS = std::min(gH - 16.f, (sm / scaleMs) * (gH - 16.f));
                Color c = fm <= 8.5f ? green : (fm <= 17.5f ? yellow : red);
                float bx = gX + 4.f + i * barW;
                ui.rect(bx, gY + gH - hF, std::max(1.f, barW - 0.3f), hF, opacity(c, .85f));
                if (hS > 0.5f) ui.rect(bx, gY + gH - hS, std::max(1.f, barW - 0.3f), hS, cyan);
            }
        }
    }

    // 4. Toast message & Minecraft-style bottom `/` Command Bar
    if (!dbg.toast.empty() && dbg.toastTimer > 0.f) {
        float ty = ui.height - (dbg.consoleOpen ? 52.f : 24.f);
        float tw = std::min(ui.width - 24.f, ui.measure(dbg.toast, 12.f, Normal) + 18.f);
        ui.rect(12.f, ty - 16.f, tw, 22.f, bgStrong);
        ui.label(dbg.toast, 20.f, ty, 12.f, green);
    }
    if (dbg.consoleOpen) {
        float cy = ui.height - 34.f;
        ui.rect(10.f, cy, ui.width - 20.f, 26.f, bgStrong);
        ui.rect(10.f, cy, ui.width - 20.f, 1.5f, cyan);
        std::string prompt = "> " + dbg.inputLine + "_";
        ui.label(prompt, 18.f, cy + 18.f, 13.f, white, Bold);
    }
}
}
