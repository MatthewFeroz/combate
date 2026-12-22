#pragma once
#include "MoveData.hpp"
#include <array>
#include <cstdint>
#include <string>

namespace fl {
enum class MotionCommand : uint8_t {
    None,
    DashForward,
    DashBack,
    SidestepFar,
    SidestepNear
};

struct InputSample {
    uint16_t raw = 0;      // Full held bitmask on this tick
    uint16_t pressed = 0;  // Newly pressed edge bits on this tick
    uint16_t released = 0; // Newly released bits on this tick
    uint8_t dir = 5;       // Facing-relative numpad direction (1..9)
    bool facesRight = true;
};

struct InputBuffer {
    static constexpr int capacity = 16;   // 16-tick ring buffer (15-frame lookback + current tick)
    static constexpr int chordWindow = 3; // Simultaneous fresh-edge button/direction leniency frames
    static constexpr int dashWindow = 11; // Max ticks between double-tap presses (e.g. 6 -> 5 -> 6)
    static constexpr int moveHoldMax = 12;// Buffered attack lifetime (Tekken-style 12F buffer)

    std::array<InputSample, capacity> ring{};
    int head = 0;
    int count = 0;
    uint16_t lastRaw = 0;

    MotionCommand pendingMotion = MotionCommand::None;
    int motionTTL = 0;

    void reset();
    void push(uint16_t input, bool facesRight);
    const InputSample &at(int framesAgo) const;

    // Combine current input with fresh directional rising edges from the last chordWindow ticks
    uint16_t combinedRecentMask(int window = chordWindow) const;
    // Recognize double-tap forward/back dash or 3D sidestep burst from ring history
    MotionCommand detectMotion() const;
    MotionCommand consumeMotion();
    void tickTTL();

    std::string formatHistory(int maxEntries = 10) const;
};

const char *motionCommandName(MotionCommand m);
}
