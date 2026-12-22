#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace fl {
enum Move { Idle, Lead, Drive, BodyCross, Hook, Chop, Round, Push, ShortKnee, Trip, Turn, Clinch, FootSweep, ShoulderThrow, MoveCount };
enum Height { High, Mid, LowLine, Grab };

enum class HitReaction : uint8_t {
    None,
    LightFlinch,
    HeavySnap,
    GutFold,
    PushBack,
    LegBuckle,
    CounterStagger,
    GuardCrush,
    Throw
};

enum MoveFlags : uint32_t {
    MF_None           = 0,
    MF_Homing         = 1u << 0, // Tracks sidestepping opponents through trackingWindow
    MF_HighCrush      = 1u << 1, // Evades High strikes during evadeWindow
    MF_LowCrush       = 1u << 2, // Evades Low strikes during evadeWindow
    MF_CounterStagger = 1u << 3, // Triggers CounterStagger state on Counter Hit
    MF_DashCancel     = 1u << 4, // Allows forward/back dash cancel on connect during cancelWindow
    MF_SidestepCancel = 1u << 5  // Allows sidestep cancel on connect during cancelWindow
};

struct FrameWindow {
    int start = -1;
    int end = -1;
    constexpr bool valid() const { return start >= 0 && end >= start; }
    constexpr bool contains(int age) const { return valid() && age >= start && age <= end; }
};

struct MoveDef {
    Move id = Idle;
    const char *name = "Neutral";
    const char *slug = "neutral";
    Height height = High;
    int startup = 0;
    int active = 0;
    int recovery = 0;
    float step = 0.f;
    float mass = 0.f;
    float cost = 0.f;
    float tipRadius = 0.046f;
    float damageScale = 1.f;
    float counterMult = 1.32f;
    float pushbackHit = 2.20f;
    float pushbackBlock = 1.25f;
    int hitstun = 15;
    int blockstun = 13;
    int counterBonusStun = 6;
    int crushStun = 37;
    int hitstopHit = 7;
    int hitstopBlock = 3;
    int hitstopCounter = 9;
    FrameWindow trackingWindow{0, 2};
    float trackRate = 0.048f; // radians per physics slice
    FrameWindow evadeWindow{-1, -1};
    FrameWindow cancelWindow{-1, -1};
    uint32_t flags = MF_None;
    HitReaction hitReaction = HitReaction::LightFlinch;
    HitReaction counterReaction = HitReaction::HeavySnap;

    constexpr int total() const { return startup + active + recovery; }
    constexpr bool hasFlag(MoveFlags f) const { return (flags & uint32_t(f)) != 0; }
};

struct MoveTable {
    std::array<MoveDef, MoveCount> defs{};
    uint32_t version = 1;
    static MoveTable makeDefaults();
    bool loadJsonFile(const std::string &path, std::string *errorOut = nullptr);
    bool saveJsonFile(const std::string &path, std::string *errorOut = nullptr) const;
    std::string toJson() const;
    std::string moveToJson(Move move) const;
    bool setField(Move move, const std::string &field, const std::string &value, std::string *messageOut = nullptr);
};

MoveTable &moveTable();
inline const MoveDef &moveDef(Move move) {
    int idx = (int(move) >= 0 && int(move) < MoveCount) ? int(move) : 0;
    return moveTable().defs[idx];
}

const char *hitReactionName(HitReaction r);
HitReaction parseHitReaction(const std::string &s, HitReaction fallback = HitReaction::LightFlinch);
const char *heightName(Height h);
std::string formatMoveFlags(uint32_t flags);
Move findMoveByName(const std::string &name);
}
