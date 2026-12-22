#include "MoveData.hpp"
#include "Fight.hpp"
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace fl {
namespace {
std::string mfmt(const char *format, ...) {
    va_list args;
    va_start(args, format);
    va_list copy;
    va_copy(copy, args);
    int needed = std::vsnprintf(nullptr, 0, format, copy);
    va_end(copy);
    if (needed <= 0) {
        va_end(args);
        return {};
    }
    std::string out(size_t(needed), '\0');
    std::vsnprintf(out.data(), size_t(needed) + 1, format, args);
    va_end(args);
    return out;
}

std::string lowerAscii(std::string s) {
    for (char &c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool parseBoolStr(const std::string &s) {
    std::string v = lowerAscii(s);
    return v == "1" || v == "true" || v == "on" || v == "yes";
}

struct JsonCursor {
    const std::string &src;
    size_t pos = 0;

    void skipWs() {
        while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos]))) pos++;
    }
    bool consume(char ch) {
        skipWs();
        if (pos < src.size() && src[pos] == ch) { pos++; return true; }
        return false;
    }
    bool parseString(std::string &out) {
        skipWs();
        if (pos >= src.size() || src[pos] != '"') return false;
        pos++;
        out.clear();
        while (pos < src.size()) {
            char c = src[pos++];
            if (c == '\\' && pos < src.size()) out.push_back(src[pos++]);
            else if (c == '"') return true;
            else out.push_back(c);
        }
        return false;
    }
    bool parseNumber(double &out) {
        skipWs();
        size_t start = pos;
        if (pos < src.size() && (src[pos] == '-' || src[pos] == '+')) pos++;
        bool digits = false;
        while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) { pos++; digits = true; }
        if (pos < src.size() && src[pos] == '.') {
            pos++;
            while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) { pos++; digits = true; }
        }
        if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
            pos++;
            if (pos < src.size() && (src[pos] == '-' || src[pos] == '+')) pos++;
            while (pos < src.size() && std::isdigit(static_cast<unsigned char>(src[pos]))) pos++;
        }
        if (!digits) { pos = start; return false; }
        out = std::strtod(src.c_str() + start, nullptr);
        return true;
    }
    bool parseWindow(FrameWindow &w) {
        if (!consume('[')) return false;
        double a = -1, b = -1;
        if (!parseNumber(a) || !consume(',') || !parseNumber(b) || !consume(']')) return false;
        w.start = int(a);
        w.end = int(b);
        return true;
    }
    bool skipValue() {
        skipWs();
        if (pos >= src.size()) return false;
        char c = src[pos];
        if (c == '"') { std::string s; return parseString(s); }
        if (c == '{') {
            pos++;
            if (consume('}')) return true;
            while (pos < src.size()) {
                std::string k;
                if (!parseString(k) || !consume(':') || !skipValue()) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (c == '[') {
            pos++;
            if (consume(']')) return true;
            while (pos < src.size()) {
                if (!skipValue()) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
            return false;
        }
        if (src.compare(pos, 4, "true") == 0) { pos += 4; return true; }
        if (src.compare(pos, 5, "false") == 0) { pos += 5; return true; }
        if (src.compare(pos, 4, "null") == 0) { pos += 4; return true; }
        double v = 0;
        return parseNumber(v);
    }
};

uint32_t flagBitByName(const std::string &name) {
    std::string k = lowerAscii(name);
    if (k == "homing") return MF_Homing;
    if (k == "high_crush" || k == "highcrush") return MF_HighCrush;
    if (k == "low_crush" || k == "lowcrush") return MF_LowCrush;
    if (k == "counter_stagger" || k == "counterstagger") return MF_CounterStagger;
    if (k == "dash_cancel" || k == "dashcancel") return MF_DashCancel;
    if (k == "sidestep_cancel" || k == "sidestepcancel") return MF_SidestepCancel;
    return 0;
}
}

const char *hitReactionName(HitReaction r) {
    switch (r) {
        case HitReaction::None: return "None";
        case HitReaction::LightFlinch: return "LightFlinch";
        case HitReaction::HeavySnap: return "HeavySnap";
        case HitReaction::GutFold: return "GutFold";
        case HitReaction::LegBuckle: return "LegBuckle";
        case HitReaction::PushBack: return "PushBack";
        case HitReaction::CounterStagger: return "CounterStagger";
        case HitReaction::GuardCrush: return "GuardCrush";
        case HitReaction::Throw: return "Throw";
    }
    return "None";
}

HitReaction parseHitReaction(const std::string &s) {
    std::string k = lowerAscii(s);
    if (k == "lightflinch" || k == "light") return HitReaction::LightFlinch;
    if (k == "heavysnap" || k == "heavy") return HitReaction::HeavySnap;
    if (k == "gutfold" || k == "gut") return HitReaction::GutFold;
    if (k == "legbuckle" || k == "leg") return HitReaction::LegBuckle;
    if (k == "pushback" || k == "push") return HitReaction::PushBack;
    if (k == "counterstagger" || k == "stagger") return HitReaction::CounterStagger;
    if (k == "guardcrush" || k == "crush") return HitReaction::GuardCrush;
    if (k == "throw") return HitReaction::Throw;
    return HitReaction::None;
}

const char *heightName(Height h) {
    switch (h) {
        case High: return "High";
        case Mid: return "Mid";
        case LowLine: return "Low";
        case Grab: return "Grab";
    }
    return "High";
}

std::string formatMoveFlags(uint32_t flags) {
    if (!flags) return "none";
    std::string out;
    auto add = [&](uint32_t bit, const char *label) {
        if (flags & bit) {
            if (!out.empty()) out += "|";
            out += label;
        }
    };
    add(MF_Homing, "HOMING");
    add(MF_HighCrush, "HI-CRUSH");
    add(MF_LowCrush, "LO-CRUSH");
    add(MF_CounterStagger, "CH-STAGGER");
    add(MF_DashCancel, "DASH-CXL");
    add(MF_SidestepCancel, "STEP-CXL");
    return out;
}

Move findMoveByName(const std::string &query) {
    std::string q = lowerAscii(query);
    if (q.empty()) return MoveCount;
    char *endp = nullptr;
    long num = std::strtol(q.c_str(), &endp, 10);
    if (endp && *endp == '\0' && num >= 0 && num < MoveCount) return Move(num);
    if (q == "jab" || q == "lead") return Lead;
    if (q == "cross" || q == "drive") return Drive;
    if (q == "body" || q == "bodycross" || q == "body-cross" || q == "body_cross") return BodyCross;
    if (q == "hook" || q == "lead-hook" || q == "lead_hook") return Hook;
    if (q == "low" || q == "chop" || q == "lowkick" || q == "low-kick" || q == "low_kick") return Chop;
    if (q == "kick" || q == "round" || q == "bodykick" || q == "body-kick" || q == "body_kick") return Round;
    if (q == "push" || q == "pushkick" || q == "push-kick" || q == "push_kick") return Push;
    if (q == "knee" || q == "shortknee" || q == "short-knee" || q == "short_knee") return ShortKnee;
    if (q == "trip" || q == "insidetrip" || q == "inside-trip" || q == "inside_trip") return Trip;
    if (q == "sasae" || q == "turn" || q == "turnthrow" || q == "turn-throw" || q == "turn_throw") return Sasae;
    if (q == "clinch") return Clinch;
    if (q == "sweep" || q == "footsweep" || q == "foot-sweep" || q == "foot_sweep") return FootSweep;
    if (q == "shoulder" || q == "shoulderthrow" || q == "shoulder-throw" || q == "shoulder_throw") return ShoulderThrow;
    if (q == "idle" || q == "neutral") return Idle;
    const MoveTable &t = moveTable();
    for (int i = 0; i < MoveCount; ++i) {
        if (lowerAscii(t.defs[i].name) == q || lowerAscii(t.defs[i].slug) == q) return Move(i);
    }
    return MoveCount;
}

MoveTable MoveTable::makeDefaults() {
    MoveTable t;
    t.version = 1;
    t.sourcePath = "assets/moves.json";

    auto seed = [&](Move id, const char *slug, float tipR, float pbHit, float pbBlk,
                    int hs, int bs, int cbs, int cs, int hh, int hb, int hc,
                    FrameWindow trackW, float trackR, FrameWindow evadeW, FrameWindow cancelW,
                    uint32_t flags, HitReaction hr, HitReaction cr) {
        const Action &a = moves[id];
        MoveDef d{};
        d.id = a.id;
        d.name = a.name;
        d.slug = slug;
        d.path = a.path;
        d.height = a.height;
        d.keys = a.keys;
        d.spacing = a.spacing;
        d.startup = a.startup;
        d.active = a.active;
        d.recovery = a.recovery;
        d.step = a.step;
        d.mass = a.mass;
        d.cost = a.cost;
        d.afterClinch = a.afterClinch;
        d.grapplerOnly = a.grapplerOnly;
        d.tipRadius = tipR;
        d.damageScale = 1.f;
        d.counterMult = isGrab(id) ? 1.f : 1.32f;
        d.pushbackHit = pbHit;
        d.pushbackBlock = pbBlk;
        d.hitstun = hs;
        d.blockstun = bs;
        d.counterBonusStun = cbs;
        d.crushStun = cs;
        d.hitstopHit = hh;
        d.hitstopBlock = hb;
        d.hitstopCounter = hc;
        d.trackingWindow = trackW;
        d.trackRate = trackR;
        d.evadeWindow = evadeW;
        d.cancelWindow = cancelW;
        d.flags = flags;
        d.hitReaction = hr;
        d.counterReaction = cr;
        t.defs[id] = d;
    };

    seed(Idle, "neutral", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {-1, -1}, 0.f, {-1, -1}, {-1, -1}, MF_None, HitReaction::None, HitReaction::None);

    // Jab: fast linear high poke, dash/sidestep cancelable on contact
    seed(Lead, "jab", .046f, 2.20f, 1.25f, 15, 10, 6, 37, 4, 3, 6,
         {0, 2}, .048f, {-1, -1}, {4, 10}, MF_DashCancel | MF_SidestepCancel,
         HitReaction::LightFlinch, HitReaction::HeavySnap);

    // Cross: heavy straight punch -> CounterStagger on CH, dash-cancelable
    seed(Drive, "cross", .046f, 2.20f, 1.25f, 24, 13, 8, 37, 7, 3, 10,
         {0, 3}, .048f, {-1, -1}, {5, 11}, MF_CounterStagger | MF_DashCancel,
         HitReaction::HeavySnap, HitReaction::CounterStagger);

    // Body cross: dipping mid punch -> HighCrush evade window + GutFold
    seed(BodyCross, "body-cross", .046f, 2.20f, 1.25f, 24, 13, 7, 37, 7, 3, 9,
         {0, 3}, .048f, {5, 19}, {5, 11}, MF_HighCrush | MF_SidestepCancel,
         HitReaction::GutFold, HitReaction::CounterStagger);

    // Lead hook: circular high -> Homing tracking + CounterStagger
    seed(Hook, "lead-hook", .046f, 2.20f, 1.25f, 19, 13, 9, 37, 3, 3, 8,
         {0, 10}, .115f, {-1, -1}, {4, 10}, MF_Homing | MF_CounterStagger,
         HitReaction::HeavySnap, HitReaction::CounterStagger);

    // Low kick: leg buckle
    seed(Chop, "low-kick", .064f, 2.20f, 1.25f, 19, 13, 6, 37, 7, 3, 9,
         {0, 6}, .072f, {-1, -1}, {-1, -1}, MF_None,
         HitReaction::LegBuckle, HitReaction::LegBuckle);

    // Body kick: wide roundhouse -> Homing + GutFold + CounterStagger
    seed(Round, "body-kick", .064f, 2.20f, 1.25f, 24, 13, 9, 37, 7, 3, 10,
         {0, 16}, .105f, {-1, -1}, {-1, -1}, MF_Homing | MF_CounterStagger,
         HitReaction::GutFold, HitReaction::CounterStagger);

    // Push kick: linear front teep -> LowCrush + strong PushBack
    seed(Push, "push-kick", .064f, 2.20f, 1.25f, 24, 13, 6, 37, 7, 3, 9,
         {0, 2}, .048f, {6, 18}, {-1, -1}, MF_LowCrush,
         HitReaction::PushBack, HitReaction::PushBack);

    // Short knee: rising close-range knee -> LowCrush + GutFold + CounterStagger
    seed(ShortKnee, "short-knee", .083f, 2.20f, 1.25f, 24, 13, 9, 37, 7, 3, 10,
         {0, 4}, .065f, {4, 14}, {-1, -1}, MF_LowCrush | MF_CounterStagger,
         HitReaction::GutFold, HitReaction::CounterStagger);

    // Grabs & throws (matching Combate-Local's Sasae / Trip / Clinch / FootSweep / ShoulderThrow)
    seed(Trip, "inside-trip", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {0, 10}, .025f, {-1, -1}, {-1, -1}, MF_None, HitReaction::Throw, HitReaction::Throw);
    seed(Sasae, "sasae", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {0, 13}, .025f, {-1, -1}, {-1, -1}, MF_None, HitReaction::Throw, HitReaction::Throw);
    seed(Clinch, "clinch", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {0, 9}, .025f, {-1, -1}, {-1, -1}, MF_None, HitReaction::Throw, HitReaction::Throw);
    seed(FootSweep, "foot-sweep", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {0, 10}, .025f, {-1, -1}, {-1, -1}, MF_None, HitReaction::Throw, HitReaction::Throw);
    seed(ShoulderThrow, "shoulder-throw", .046f, 0.f, 0.f, 0, 0, 0, 0, 0, 0, 0,
         {-1, -1}, 0.f, {-1, -1}, {-1, -1}, MF_None, HitReaction::Throw, HitReaction::Throw);

    return t;
}

MoveTable &moveTable() {
    static MoveTable instance = []() {
        MoveTable t = MoveTable::makeDefaults();
        if (!t.loadJsonFile("assets/moves.json", nullptr)) {
            t.loadJsonFile("../assets/moves.json", nullptr);
        }
        return t;
    }();
    return instance;
}

std::string MoveTable::moveToJson(Move move) const {
    const MoveDef &d = defs[move];
    std::string flagsArr = "[";
    static const std::pair<uint32_t, const char *> flagList[] = {
        {MF_Homing, "homing"}, {MF_HighCrush, "high_crush"}, {MF_LowCrush, "low_crush"},
        {MF_CounterStagger, "counter_stagger"}, {MF_DashCancel, "dash_cancel"}, {MF_SidestepCancel, "sidestep_cancel"}
    };
    bool first = true;
    for (auto [bit, label] : flagList) {
        if (d.flags & bit) {
            if (!first) flagsArr += ",";
            flagsArr += std::string("\"") + label + "\"";
            first = false;
        }
    }
    flagsArr += "]";
    return mfmt(
        "{\"id\":%d,\"slug\":\"%s\",\"name\":\"%s\",\"height\":\"%s\","
        "\"startup\":%d,\"active\":%d,\"recovery\":%d,\"total\":%d,"
        "\"step\":%.4f,\"mass\":%.4f,\"cost\":%.2f,\"tipRadius\":%.4f,"
        "\"damageScale\":%.3f,\"counterMult\":%.3f,\"pushbackHit\":%.3f,\"pushbackBlock\":%.3f,"
        "\"hitstun\":%d,\"blockstun\":%d,\"counterBonusStun\":%d,\"crushStun\":%d,"
        "\"hitstopHit\":%d,\"hitstopBlock\":%d,\"hitstopCounter\":%d,"
        "\"trackingWindow\":[%d,%d],\"trackRate\":%.4f,"
        "\"evadeWindow\":[%d,%d],\"cancelWindow\":[%d,%d],"
        "\"flags\":%s,\"hitReaction\":\"%s\",\"counterReaction\":\"%s\"}",
        int(d.id), d.slug, d.name, heightName(d.height),
        d.startup, d.active, d.recovery, d.total(),
        d.step, d.mass, d.cost, d.tipRadius,
        d.damageScale, d.counterMult, d.pushbackHit, d.pushbackBlock,
        d.hitstun, d.blockstun, d.counterBonusStun, d.crushStun,
        d.hitstopHit, d.hitstopBlock, d.hitstopCounter,
        d.trackingWindow.start, d.trackingWindow.end, d.trackRate,
        d.evadeWindow.start, d.evadeWindow.end, d.cancelWindow.start, d.cancelWindow.end,
        flagsArr.c_str(), hitReactionName(d.hitReaction), hitReactionName(d.counterReaction));
}

std::string MoveTable::toJson() const {
    std::string out = "{\n  \"schemaVersion\": 1,\n  \"moves\": [\n";
    for (int i = 1; i < MoveCount; ++i) {
        out += "    " + moveToJson(Move(i)) + (i + 1 < MoveCount ? ",\n" : "\n");
    }
    out += "  ]\n}\n";
    return out;
}

bool MoveTable::saveJsonFile(const std::string &path, std::string *errorOut) const {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        if (errorOut) *errorOut = "Cannot open " + path + " for writing";
        return false;
    }
    std::string text = toJson();
    out.write(text.data(), std::streamsize(text.size()));
    return bool(out);
}

bool MoveTable::loadJsonFile(const std::string &path, std::string *errorOut) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (errorOut) *errorOut = "Cannot open " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string src = ss.str();

    MoveTable loaded = makeDefaults();
    JsonCursor cur{src, 0};
    if (!cur.consume('{')) {
        if (errorOut) *errorOut = "Expected top-level JSON object in " + path;
        return false;
    }
    int countLoaded = 0;
    while (cur.pos < src.size()) {
        if (cur.consume('}')) break;
        std::string key;
        if (!cur.parseString(key) || !cur.consume(':')) {
            if (errorOut) *errorOut = "Malformed key in " + path;
            return false;
        }
        if (key == "moves") {
            if (!cur.consume('[')) {
                if (errorOut) *errorOut = "Expected array for 'moves'";
                return false;
            }
            if (!cur.consume(']')) {
                while (cur.pos < src.size()) {
                    if (!cur.consume('{')) {
                        if (errorOut) *errorOut = "Expected object in 'moves' array";
                        return false;
                    }
                    Move targetMove = MoveCount;
                    MoveDef patch{};
                    bool hasStartup=false,hasActive=false,hasRecovery=false,hasStep=false,hasMass=false,hasCost=false;
                    bool hasTip=false,hasDmg=false,hasCtrM=false,hasPbH=false,hasPbB=false;
                    bool hasHs=false,hasBs=false,hasCbs=false,hasCs=false,hasHh=false,hasHb=false,hasHc=false;
                    bool hasTrackW=false,hasTrackR=false,hasEvadeW=false,hasCancelW=false,hasFlags=false,hasHr=false,hasCr=false;
                    bool hasHeight=false;
                    while (cur.pos < src.size()) {
                        if (cur.consume('}')) break;
                        std::string mk;
                        if (!cur.parseString(mk) || !cur.consume(':')) {
                            if (errorOut) *errorOut = "Malformed move field";
                            return false;
                        }
                        if (mk == "slug" || mk == "name") {
                            std::string sv;
                            if (!cur.parseString(sv)) return false;
                            if (targetMove == MoveCount) {
                                Move found = findMoveByName(sv);
                                if (found != MoveCount) targetMove = found;
                            }
                        } else if (mk == "id") {
                            double dv = 0; if (!cur.parseNumber(dv)) return false;
                            int iv = int(dv);
                            if (iv >= 0 && iv < int(MoveCount)) targetMove = Move(iv);
                        } else if (mk == "height") {
                            std::string sv; if (!cur.parseString(sv)) return false;
                            std::string lh = lowerAscii(sv);
                            if (lh == "high") patch.height = High;
                            else if (lh == "mid") patch.height = Mid;
                            else if (lh == "low" || lh == "lowline") patch.height = LowLine;
                            else if (lh == "grab") patch.height = Grab;
                            hasHeight = true;
                        } else if (mk == "startup") { double v; if (!cur.parseNumber(v)) return false; patch.startup = std::clamp(int(v), 0, 120); hasStartup = true; }
                        else if (mk == "active") { double v; if (!cur.parseNumber(v)) return false; patch.active = std::clamp(int(v), 0, 60); hasActive = true; }
                        else if (mk == "recovery") { double v; if (!cur.parseNumber(v)) return false; patch.recovery = std::clamp(int(v), 0, 120); hasRecovery = true; }
                        else if (mk == "step") { double v; if (!cur.parseNumber(v)) return false; patch.step = float(v); hasStep = true; }
                        else if (mk == "mass") { double v; if (!cur.parseNumber(v)) return false; patch.mass = float(v); hasMass = true; }
                        else if (mk == "cost") { double v; if (!cur.parseNumber(v)) return false; patch.cost = float(v); hasCost = true; }
                        else if (mk == "tipRadius") { double v; if (!cur.parseNumber(v)) return false; patch.tipRadius = float(v); hasTip = true; }
                        else if (mk == "damageScale") { double v; if (!cur.parseNumber(v)) return false; patch.damageScale = float(v); hasDmg = true; }
                        else if (mk == "counterMult") { double v; if (!cur.parseNumber(v)) return false; patch.counterMult = float(v); hasCtrM = true; }
                        else if (mk == "pushbackHit") { double v; if (!cur.parseNumber(v)) return false; patch.pushbackHit = float(v); hasPbH = true; }
                        else if (mk == "pushbackBlock") { double v; if (!cur.parseNumber(v)) return false; patch.pushbackBlock = float(v); hasPbB = true; }
                        else if (mk == "hitstun") { double v; if (!cur.parseNumber(v)) return false; patch.hitstun = std::clamp(int(v), 0, 120); hasHs = true; }
                        else if (mk == "blockstun") { double v; if (!cur.parseNumber(v)) return false; patch.blockstun = std::clamp(int(v), 0, 120); hasBs = true; }
                        else if (mk == "counterBonusStun") { double v; if (!cur.parseNumber(v)) return false; patch.counterBonusStun = std::clamp(int(v), 0, 60); hasCbs = true; }
                        else if (mk == "crushStun") { double v; if (!cur.parseNumber(v)) return false; patch.crushStun = std::clamp(int(v), 0, 120); hasCs = true; }
                        else if (mk == "hitstopHit") { double v; if (!cur.parseNumber(v)) return false; patch.hitstopHit = std::clamp(int(v), 0, 30); hasHh = true; }
                        else if (mk == "hitstopBlock") { double v; if (!cur.parseNumber(v)) return false; patch.hitstopBlock = std::clamp(int(v), 0, 30); hasHb = true; }
                        else if (mk == "hitstopCounter") { double v; if (!cur.parseNumber(v)) return false; patch.hitstopCounter = std::clamp(int(v), 0, 30); hasHc = true; }
                        else if (mk == "trackingWindow") { if (!cur.parseWindow(patch.trackingWindow)) return false; hasTrackW = true; }
                        else if (mk == "trackRate") { double v; if (!cur.parseNumber(v)) return false; patch.trackRate = float(v); hasTrackR = true; }
                        else if (mk == "evadeWindow") { if (!cur.parseWindow(patch.evadeWindow)) return false; hasEvadeW = true; }
                        else if (mk == "cancelWindow") { if (!cur.parseWindow(patch.cancelWindow)) return false; hasCancelW = true; }
                        else if (mk == "flags") {
                            if (!cur.consume('[')) return false;
                            uint32_t fl = 0;
                            if (!cur.consume(']')) {
                                while (cur.pos < src.size()) {
                                    std::string fv;
                                    if (!cur.parseString(fv)) return false;
                                    fl |= flagBitByName(fv);
                                    if (cur.consume(']')) break;
                                    if (!cur.consume(',')) return false;
                                }
                            }
                            patch.flags = fl;
                            hasFlags = true;
                        } else if (mk == "hitReaction") {
                            std::string sv; if (!cur.parseString(sv)) return false;
                            patch.hitReaction = parseHitReaction(sv);
                            hasHr = true;
                        } else if (mk == "counterReaction") {
                            std::string sv; if (!cur.parseString(sv)) return false;
                            patch.counterReaction = parseHitReaction(sv);
                            hasCr = true;
                        } else {
                            if (!cur.skipValue()) return false;
                        }
                        cur.consume(',');
                    }
                    if (targetMove > Idle && targetMove < MoveCount) {
                        MoveDef &dst = loaded.defs[targetMove];
                        if (hasHeight) dst.height = patch.height;
                        if (hasStartup) dst.startup = patch.startup;
                        if (hasActive) dst.active = patch.active;
                        if (hasRecovery) dst.recovery = patch.recovery;
                        if (hasStep) dst.step = patch.step;
                        if (hasMass) dst.mass = patch.mass;
                        if (hasCost) dst.cost = patch.cost;
                        if (hasTip) dst.tipRadius = patch.tipRadius;
                        if (hasDmg) dst.damageScale = patch.damageScale;
                        if (hasCtrM) dst.counterMult = patch.counterMult;
                        if (hasPbH) dst.pushbackHit = patch.pushbackHit;
                        if (hasPbB) dst.pushbackBlock = patch.pushbackBlock;
                        if (hasHs) dst.hitstun = patch.hitstun;
                        if (hasBs) dst.blockstun = patch.blockstun;
                        if (hasCbs) dst.counterBonusStun = patch.counterBonusStun;
                        if (hasCs) dst.crushStun = patch.crushStun;
                        if (hasHh) dst.hitstopHit = patch.hitstopHit;
                        if (hasHb) dst.hitstopBlock = patch.hitstopBlock;
                        if (hasHc) dst.hitstopCounter = patch.hitstopCounter;
                        if (hasTrackW) dst.trackingWindow = patch.trackingWindow;
                        if (hasTrackR) dst.trackRate = patch.trackRate;
                        if (hasEvadeW) dst.evadeWindow = patch.evadeWindow;
                        if (hasCancelW) dst.cancelWindow = patch.cancelWindow;
                        if (hasFlags) dst.flags = patch.flags;
                        if (hasHr) dst.hitReaction = patch.hitReaction;
                        if (hasCr) dst.counterReaction = patch.counterReaction;
                        countLoaded++;
                    }
                    if (cur.consume(']')) break;
                    if (!cur.consume(',')) {
                        if (errorOut) *errorOut = "Expected ',' or ']' in 'moves' array";
                        return false;
                    }
                }
            }
        } else {
            if (!cur.skipValue()) {
                if (errorOut) *errorOut = "Failed skipping field '" + key + "'";
                return false;
            }
        }
        cur.consume(',');
    }
    if (countLoaded == 0) {
        if (errorOut) *errorOut = "No valid move definitions found in " + path;
        return false;
    }
    loaded.version = version + 1;
    loaded.sourcePath = path;
    *this = std::move(loaded);
    return true;
}

bool MoveTable::setField(Move move, const std::string &field, const std::string &value, std::string *errorOut) {
    if (move <= Idle || move >= MoveCount) {
        if (errorOut) *errorOut = "Invalid move";
        return false;
    }
    MoveDef &d = defs[move];
    std::string f = lowerAscii(field);
    auto parseWin = [&](FrameWindow &w) -> bool {
        size_t sep = value.find_first_of(":,");
        if (sep == std::string::npos) return false;
        w.start = std::atoi(value.substr(0, sep).c_str());
        w.end = std::atoi(value.substr(sep + 1).c_str());
        return true;
    };
    if (f == "startup") d.startup = std::clamp(std::atoi(value.c_str()), 1, 120);
    else if (f == "active") d.active = std::clamp(std::atoi(value.c_str()), 1, 60);
    else if (f == "recovery") d.recovery = std::clamp(std::atoi(value.c_str()), 1, 120);
    else if (f == "step") d.step = std::clamp(float(std::atof(value.c_str())), 0.f, 1.f);
    else if (f == "mass") d.mass = std::clamp(float(std::atof(value.c_str())), 0.f, 1.f);
    else if (f == "cost") d.cost = std::clamp(float(std::atof(value.c_str())), 0.f, 60.f);
    else if (f == "tipradius" || f == "tip") d.tipRadius = std::clamp(float(std::atof(value.c_str())), .01f, .25f);
    else if (f == "damagescale" || f == "damage") d.damageScale = std::clamp(float(std::atof(value.c_str())), 0.f, 5.f);
    else if (f == "countermult") d.counterMult = std::clamp(float(std::atof(value.c_str())), 1.f, 3.f);
    else if (f == "pushbackhit" || f == "pushback") d.pushbackHit = std::clamp(float(std::atof(value.c_str())), 0.f, 12.f);
    else if (f == "pushbackblock") d.pushbackBlock = std::clamp(float(std::atof(value.c_str())), 0.f, 12.f);
    else if (f == "hitstun") d.hitstun = std::clamp(std::atoi(value.c_str()), 0, 120);
    else if (f == "blockstun") d.blockstun = std::clamp(std::atoi(value.c_str()), 0, 120);
    else if (f == "counterbonusstun") d.counterBonusStun = std::clamp(std::atoi(value.c_str()), 0, 60);
    else if (f == "crushstun") d.crushStun = std::clamp(std::atoi(value.c_str()), 0, 120);
    else if (f == "hitstophit" || f == "hitstop") d.hitstopHit = std::clamp(std::atoi(value.c_str()), 0, 30);
    else if (f == "hitstopblock") d.hitstopBlock = std::clamp(std::atoi(value.c_str()), 0, 30);
    else if (f == "hitstopcounter") d.hitstopCounter = std::clamp(std::atoi(value.c_str()), 0, 30);
    else if (f == "trackrate") d.trackRate = std::clamp(float(std::atof(value.c_str())), 0.f, .5f);
    else if (f == "trackingwindow" || f == "track") { if (!parseWin(d.trackingWindow)) { if (errorOut) *errorOut = "Expected start:end"; return false; } }
    else if (f == "evadewindow" || f == "evade") { if (!parseWin(d.evadeWindow)) { if (errorOut) *errorOut = "Expected start:end"; return false; } }
    else if (f == "cancelwindow" || f == "cancel") { if (!parseWin(d.cancelWindow)) { if (errorOut) *errorOut = "Expected start:end"; return false; } }
    else if (f == "hitreaction") d.hitReaction = parseHitReaction(value);
    else if (f == "counterreaction") d.counterReaction = parseHitReaction(value);
    else if (uint32_t bit = flagBitByName(f)) {
        if (parseBoolStr(value)) d.flags |= bit;
        else d.flags &= ~bit;
    } else {
        if (errorOut) *errorOut = "Unknown field '" + field + "'";
        return false;
    }
    version++;
    return true;
}
}
