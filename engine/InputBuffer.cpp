#include "InputBuffer.hpp"
#include "Fight.hpp"

namespace fl {
namespace {
uint8_t encodeNumpad(uint16_t mask, bool facesRight) {
    bool left = (mask & Left) != 0;
    bool right = (mask & Right) != 0;
    int horiz = 0;
    if (left != right) {
        bool fwd = facesRight ? right : left;
        horiz = fwd ? 1 : -1;
    }
    int vert = 0;
    if (mask & Duck) vert = -1;
    else if ((mask & Far) && !(mask & Near)) vert = 1;
    // Standard fighting-game numpad: 5=neutral, 6=fwd, 4=back, 2=crouch, 8=sidestep-far
    return uint8_t(5 + horiz + vert * 3);
}
}

const char *motionCommandName(MotionCommand m) {
    switch (m) {
        case MotionCommand::None: return "None";
        case MotionCommand::DashForward: return "DashFwd";
        case MotionCommand::DashBack: return "DashBack";
        case MotionCommand::SidestepFar: return "StepFar";
        case MotionCommand::SidestepNear: return "StepNear";
    }
    return "None";
}

void InputBuffer::reset() {
    ring = {};
    head = 0;
    count = 0;
    lastRaw = 0;
    pendingMotion = MotionCommand::None;
    motionTTL = 0;
}

void InputBuffer::push(uint16_t input, bool facesRight) {
    uint16_t pressed = uint16_t(input & ~lastRaw);
    uint16_t released = uint16_t(lastRaw & ~input);
    lastRaw = input;
    ring[head] = {input, pressed, released, encodeNumpad(input, facesRight), facesRight};
    head = (head + 1) % capacity;
    if (count < capacity) count++;

    MotionCommand detected = detectMotion();
    if (detected != MotionCommand::None) {
        pendingMotion = detected;
        motionTTL = 6;
    }
}

const InputSample &InputBuffer::at(int framesAgo) const {
    static const InputSample empty{};
    if (count <= 0 || framesAgo < 0 || framesAgo >= count) return empty;
    int idx = (head - 1 - framesAgo + capacity * 2) % capacity;
    return ring[idx];
}

uint16_t InputBuffer::combinedRecentMask(int window) const {
    if (count <= 0) return 0;
    int span = std::min(count, std::max(1, window));
    uint16_t combined = at(0).raw;
    // Allow 1-2 frame leniency for freshly pressed directional + crouch chords (s.pressed),
    // never bleeding a long-held crouch/guard/walk stance that was just released before an attack.
    for (int i = 1; i < span; ++i) {
        const InputSample &s = at(i);
        if ((combined & (Left | Right)) == 0 && (s.pressed & (Left | Right))) {
            combined |= uint16_t(s.pressed & (Left | Right));
        }
        if ((combined & Duck) == 0 && (s.pressed & Duck)) {
            combined |= Duck;
        }
    }
    return combined;
}

MotionCommand InputBuffer::detectMotion() const {
    if (count < 3) return MotionCommand::None;
    const InputSample &now = at(0);
    // Double-tap Forward (6 -> neutral -> 6) or Back (4 -> neutral -> 4)
    // Only trigger on the rising edge of Left or Right (with no attack button pressed on this frame)
    uint16_t fwdBit = now.facesRight ? Right : Left;
    uint16_t backBit = now.facesRight ? Left : Right;
    if (!(now.pressed & attacks)) {
        auto checkDoubleTap = [&](uint16_t bit) -> bool {
            if (!(now.pressed & bit)) return false;
            bool sawGap = false;
            int limit = std::min(count, dashWindow);
            for (int i = 1; i < limit; ++i) {
                const InputSample &s = at(i);
                bool held = (s.raw & bit) != 0;
                if (!sawGap) {
                    if (!held) sawGap = true;
                } else {
                    if (s.pressed & bit) return true;
                }
            }
            return false;
        };
        if (checkDoubleTap(fwdBit)) return MotionCommand::DashForward;
        if (checkDoubleTap(backBit)) return MotionCommand::DashBack;
        // Double-tap Far or Near triggers a crisp 3D Sidestep burst!
        if (checkDoubleTap(Far)) return MotionCommand::SidestepFar;
        if (checkDoubleTap(Near)) return MotionCommand::SidestepNear;
    }
    return MotionCommand::None;
}

MotionCommand InputBuffer::consumeMotion() {
    if (motionTTL <= 0 || pendingMotion == MotionCommand::None) return MotionCommand::None;
    MotionCommand out = pendingMotion;
    pendingMotion = MotionCommand::None;
    motionTTL = 0;
    return out;
}

void InputBuffer::tickTTL() {
    if (motionTTL > 0) {
        if (--motionTTL == 0) pendingMotion = MotionCommand::None;
    }
}

std::string InputBuffer::formatHistory(int maxEntries) const {
    if (count <= 0) return "-";
    std::string out;
    int shown = 0;
    int scan = std::min(count, capacity);
    // Walk oldest -> newest among the last few distinct/active samples
    int start = std::max(0, scan - maxEntries);
    for (int ago = scan - 1; ago >= 0; --ago) {
        const InputSample &s = at(ago);
        if (ago >= start || s.pressed || ago == 0) {
            std::string tok;
            if (s.dir != 5) tok += char('0' + s.dir);
            if (s.raw & Near) tok += 'v';
            if (s.pressed & Jab) tok += 'J';
            if (s.pressed & Cross) tok += 'C';
            if (s.pressed & Low) tok += 'L';
            if (s.pressed & Kick) tok += 'K';
            if (s.pressed & Throw) tok += 'T';
            if (s.raw & Guard) tok += 'G';
            if (tok.empty()) tok = ".";
            if (!out.empty()) out += ' ';
            out += tok;
            if (++shown >= maxEntries) break;
        }
    }
    return out.empty() ? "-" : out;
}
}
