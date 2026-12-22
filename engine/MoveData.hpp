#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace fl {
enum Move {
    Idle, Lead, Drive, BodyCross, Hook, Chop, Round, Push, ShortKnee,
    Trip, Sasae, Clinch, FootSweep, ShoulderThrow, MoveCount
};

enum Height { High, Mid, LowLine, Grab };

enum class MotionPath { Rest, Straight, Cross, Hook, Swing, Thrust, Knee, Hold, Turn };

enum class HitReaction : uint8_t {
    None,
    LightFlinch,
    HeavySnap,
    GutFold,
    LegBuckle,
    PushBack,
    CounterStagger,
    GuardCrush,
    Throw
};

enum MoveFlag : uint32_t {
    MF_None           = 0,
    MF_Homing         = 1u << 0, // Tracks 3D sidesteps strongly across trackingWindow
    MF_HighCrush      = 1u << 1, // Evades High strikes during evadeWindow
    MF_LowCrush       = 1u << 2, // Evades Low strikes during evadeWindow
    MF_CounterStagger = 1u << 3, // Inflicts extended CounterStagger reaction on counter-hit
    MF_DashCancel     = 1u << 4, // Cancelable into forward/back dash during cancelWindow on hit/block
    MF_SidestepCancel = 1u << 5  // Cancelable into 3D sidestep during cancelWindow on hit/block
};

struct FrameWindow {
    int start = -1; // Inclusive frame index (stateAge); < 0 disables window
    int end   = -1; // Inclusive frame index
    constexpr bool valid() const { return start >= 0 && end >= start; }
    constexpr bool contains(int frame) const { return valid() && frame >= start && frame <= end; }
};

struct MoveDef {
    Move id = Idle;
    const char *name = "Neutral";
    const char *slug = "neutral";
    MotionPath path = MotionPath::Rest;
    Height height = High;
    uint16_t keys = 0;
    float spacing = 1.22f;

    // Core frame data (60Hz ticks)
    int startup = 0;
    int active = 0;
    int recovery = 0;

    // Physics / stamina / hitbox sizing
    float step = 0.f;
    float mass = 0.f;
    float cost = 0.f;
    uint16_t afterClinch = 0;
    bool grapplerOnly = false;
    float tipRadius = .046f;

    // Damage & impulse scaling
    float damageScale = 1.f;
    float counterMult = 1.32f;
    float pushbackHit = 2.20f;
    float pushbackBlock = 1.25f;

    // Stun & hitstop frame tables
    int hitstun = 15;
    int blockstun = 10;
    int counterBonusStun = 6;
    int crushStun = 37;
    int hitstopHit = 4;
    int hitstopBlock = 3;
    int hitstopCounter = 6;

    // AAA 3D fighter frame windows & properties
    FrameWindow trackingWindow{0, 2};
    float trackRate = .048f;
    FrameWindow evadeWindow{-1, -1};
    FrameWindow cancelWindow{-1, -1};
    uint32_t flags = MF_None;
    HitReaction hitReaction = HitReaction::LightFlinch;
    HitReaction counterReaction = HitReaction::HeavySnap;

    constexpr int total() const { return startup + active + recovery; }
    constexpr bool hasFlag(MoveFlag f) const { return (flags & uint32_t(f)) != 0; }
};

struct MoveTable {
    std::array<MoveDef, MoveCount> defs{};
    uint64_t version = 1;
    std::string sourcePath = "assets/moves.json";

    const MoveDef &operator[](Move m) const { return defs[m]; }
    const MoveDef &operator[](int m) const { return defs[m]; }
    MoveDef &operator[](Move m) { return defs[m]; }

    static MoveTable makeDefaults();
    bool loadJsonFile(const std::string &path, std::string *errorOut = nullptr);
    bool saveJsonFile(const std::string &path, std::string *errorOut = nullptr) const;
    std::string toJson() const;
    std::string moveToJson(Move move) const;
    bool setField(Move move, const std::string &field, const std::string &value, std::string *errorOut = nullptr);
};

// Global active move table (defaults match compiled constants; hot-reloaded from assets/moves.json)
MoveTable &moveTable();
inline const MoveDef &moveDef(Move m) { return moveTable()[m]; }

const char *hitReactionName(HitReaction r);
HitReaction parseHitReaction(const std::string &s);
const char *heightName(Height h);
Move findMoveByName(const std::string &query);
std::string formatMoveFlags(uint32_t flags);
}
