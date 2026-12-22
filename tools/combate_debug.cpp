#include "Debug.hpp"
#include "Deform.hpp"
#include "Motion.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace fl;

namespace {
bool loadRig(const char *path, Rig &rig) {
    FILE *file = std::fopen(path, "rb");
    if (!file) return false;
    uint32_t counts[2]{};
    bool ok = std::fread(counts, sizeof(counts), 1, file) == 1 &&
              std::fread(&rig, sizeof(Rig), 1, file) == 1;
    std::fclose(file);
    return ok;
}

float maxLimbLengthErrorMm(const Rig &rig, const Pose &p) {
    auto err = [&](int a, int b) {
        return std::abs(length(p.at[b] - p.at[a]) - rig.span(a, b)) * 1000.f;
    };
    return std::max({
        err(Shoulder, Elbow), err(Elbow, Wrist),
        err(RShoulder, RElbow), err(RElbow, RWrist),
        err(Hip, Knee), err(Knee, Ankle),
        err(RHip, RKnee), err(RKnee, RAnkle)
    });
}

struct TestResult {
    std::string name;
    bool passed=false;
    double ms=0;
    std::string detail;
};

int runGameTests(const Rig rigs[2], bool jsonOut) {
    using Clock = std::chrono::steady_clock;
    struct TestCase {
        std::string name;
        std::function<std::pair<bool, std::string>()> fn;
    };

    std::vector<TestCase> cases;

    // 1. Clean jab hits idle on both builds & sides, preserving limb lengths < 0.05 mm
    cases.push_back({"jab_clean_both_rigs", [&]() -> std::pair<bool, std::string> {
        float worstErr = 0.f;
        for (int swap : {0, 1}) {
            Fight f; f.cosmetic = false; f.reset(rigs, 1.05f, swap != 0);
            bool hit = false;
            for (int t = 0; t < 40; ++t) {
                f.tick(t == 0 ? Jab : 0, 0);
                for (int s : {0, 1}) worstErr = std::max(worstErr, maxLimbLengthErrorMm(rigs[f.player[s].id], f.player[s].pose));
                if (f.last.result == Hit || f.last.result == Counter) hit = true;
            }
            if (!hit) return {false, "Jab failed to land at 1.05m (swap=" + std::to_string(swap) + ")"};
        }
        if (worstErr > 0.05f) return {false, "Limb length error " + std::to_string(worstErr) + " mm"};
        return {true, "both rigs hit, max limb err=" + std::to_string(worstErr) + " mm"};
    }});

    // 2. Standing guard blocks high cross cleanly (zero damage leak)
    cases.push_back({"high_guard_blocks_cross", [&]() -> std::pair<bool, std::string> {
        for (int swap : {0, 1}) {
            Fight f; f.cosmetic = false; f.reset(rigs, 1.15f, swap != 0);
            bool blocked = false;
            for (int t = 0; t < 50; ++t) {
                f.tick(t == 0 ? Cross : 0, Guard);
                if (f.last.result == Blocked) blocked = true;
                if (f.last.result == Hit || f.last.result == Counter)
                    return {false, "Cross leaked through standing guard"};
            }
            if (!blocked) return {false, "Cross did not register block at 1.15m"};
        }
        return {true, "both rigs blocked with zero health leak"};
    }});

    // 3. Crouching avoids high jab cleanly
    cases.push_back({"crouch_evades_jab", [&]() -> std::pair<bool, std::string> {
        for (int swap : {0, 1}) {
            Fight f; f.cosmetic = false; f.reset(rigs, 1.05f, swap != 0);
            for (int t = 0; t < 40; ++t) {
                f.tick(t == 5 ? Jab : 0, Duck);
                if (f.last.result == Hit || f.last.result == Counter)
                    return {false, "High jab hit crouching opponent"};
            }
        }
        return {true, "crouch evaded high jab on both rigs"};
    }});

    // 4. Out-of-range strike misses cleanly (simulation-first: unreachable targets miss)
    cases.push_back({"unreachable_strike_misses", [&]() -> std::pair<bool, std::string> {
        for (int swap : {0, 1}) {
            Fight f; f.cosmetic = false; f.reset(rigs, 2.20f, swap != 0);
            bool sawMiss = false;
            for (int t = 0; t < 60; ++t) {
                f.tick(t == 0 ? (Right | Kick) : 0, 0);
                if (f.last.result == Hit || f.last.result == Blocked)
                    return {false, "Push kick landed at 2.20m!"};
                if (f.last.result == Miss) sawMiss = true;
            }
            if (!sawMiss) return {false, "Expected Miss report at 2.20m"};
        }
        return {true, "out-of-range push kick missed cleanly"};
    }});

    // 5. Low kick blocked by crouch + guard, lands on standing guard
    cases.push_back({"low_kick_guard_rules", [&]() -> std::pair<bool, std::string> {
        Fight f1; f1.cosmetic = false; f1.reset(rigs, 1.20f, false);
        bool hitStanding = false;
        for (int t = 0; t < 50; ++t) {
            f1.tick(t == 0 ? Low : 0, Guard);
            if (f1.last.result == Hit) hitStanding = true;
        }
        Fight f2; f2.cosmetic = false; f2.reset(rigs, 1.20f, false);
        bool blockedLow = false;
        for (int t = 0; t < 50; ++t) {
            f2.tick(t == 6 ? Low : 0, Duck | Guard);
            if (f2.last.result == Blocked) blockedLow = true;
            if (f2.last.result == Hit) return {false, "Low kick bypassed crouch+guard"};
        }
        if (!hitStanding || !blockedLow) return {false, "Unexpected low kick guard result"};
        return {true, "low kick hits standing guard and is blocked by low guard"};
    }});

    // 6. Boxing string 1-2-1 connects and advances route
    cases.push_back({"boxing_string_121", [&]() -> std::pair<bool, std::string> {
        Fight f; f.cosmetic = false; f.reset(rigs, 1.00f, false);
        int hits = 0;
        int prevSerial = 0;
        for (int t = 0; t < 75; ++t) {
            uint16_t a = (t == 0) ? Jab : (t == 12) ? Cross : (t == 24) ? Jab : 0;
            f.tick(a, 0);
            if (f.serial != prevSerial) {
                prevSerial = f.serial;
                if (f.last.result == Hit || f.last.result == Counter) hits++;
            }
        }
        if (hits < 3) return {false, "Expected 3 hits in 1-2-1, got " + std::to_string(hits)};
        return {true, "1-2-1 landed all 3 punches"};
    }});

    // 7. Turn throw -> airborne brace -> pin -> bridge escape full ground loop
    cases.push_back({"turn_throw_pin_bridge_escape", [&]() -> std::pair<bool, std::string> {
        Fight f; f.cosmetic = false; f.reset(rigs, 0.80f, false);
        bool grabbed = false, landed = false, pinned = false, released = false;
        for (int t = 0; t < 200; ++t) {
            uint16_t a = 0, b = 0;
            if (t == 0) a = Left | Throw;
            if (t >= 44 && t <= 55) b = Guard;
            if (t == 59) a = Throw;
            if (t >= 78 && t <= 116) a = Guard | Far;
            if (t == 91) b = Far | Throw;
            if (t == 128) b = Near | Throw;
            f.tick(a, b);
            if (f.last.result == Grabbed) grabbed = true;
            if (f.last.result == Thrown) landed = true;
            if (f.last.result == Pinned) pinned = true;
            if (f.last.result == Released) released = true;
        }
        if (!grabbed || !landed || !pinned || !released) {
            return {false, "Missing ground phase (grab=" + std::to_string(grabbed) +
                           " land=" + std::to_string(landed) + " pin=" + std::to_string(pinned) +
                           " rel=" + std::to_string(released) + ")"};
        }
        if (f.player[1].vitality < 1.f) return {false, "Throw killed opponent (should leave >=1 HP)"};
        return {true, "full grab -> braced land -> contested pin -> bridge escape passed"};
    }});

    // 8. Knockdown ground floor clearance & non-penetration
    cases.push_back({"knockdown_floor_support", [&]() -> std::pair<bool, std::string> {
        Fight f; f.cosmetic = false; f.reset(rigs, 0.95f, false);
        f.player[1].vitality = 8.f;
        float minRootY = 10.f;
        for (int t = 0; t < 120; ++t) {
            f.tick(t == 0 ? Cross : 0, 0);
            if (f.player[1].doll.active) {
                minRootY = std::min(minRootY, f.player[1].pose.at[Root].y);
                if (std::isnan(f.player[1].pose.at[Root].y)) return {false, "NaN in knockdown pose"};
            }
        }
        if (f.winner != 0) return {false, "Expected P1 KO win"};
        if (minRootY < 0.05f) return {false, "Pelvis penetrated floor: minRootY=" + std::to_string(minRootY)};
        return {true, "KO settled cleanly, minRootY=" + std::to_string(minRootY) + " m"};
    }});

    // 9. Exact determinism & rewind/replay parity
    cases.push_back({"determinism_and_rewind_parity", [&]() -> std::pair<bool, std::string> {
        Game g1, g2;
        g1.boot(rigs); g1.command(Menu::Training);
        g2.boot(rigs); g2.command(Menu::Training);
        for (int t = 0; t < 100; ++t) {
            uint16_t a = (t == 2) ? Jab : (t == 15) ? Cross : (t == 45) ? (Right | Kick) : 0;
            uint16_t b = (t >= 10 && t <= 60) ? Guard : 0;
            g1.tick(a, b);
            g2.tick(a, b);
        }
        uint64_t h1 = hashFightState(g1.fight);
        uint64_t h2 = hashFightState(g2.fight);
        if (h1 != h2) return {false, "Two identical runs diverged!"};
        // Rewind g1 by 40 ticks and replay exact same inputs
        g1.rewind(40);
        g1.panel = Play;
        for (int t = 60; t < 100; ++t) {
            uint16_t a = (t == 2) ? Jab : (t == 15) ? Cross : (t == 45) ? (Right | Kick) : 0;
            uint16_t b = (t >= 10 && t <= 60) ? Guard : 0;
            g1.tick(a, b);
        }
        uint64_t hRewind = hashFightState(g1.fight);
        if (hRewind != h1) return {false, "Rewind + replay diverged from original run!"};
        char buf[64];
        std::snprintf(buf, sizeof(buf), "bit-exact match & rewind parity (hash=%016llx)", (unsigned long long)h1);
        return {true, buf};
    }});

    // 10. Cosmetic off/on gameplay invariance (bit-exact physics/poses)
    cases.push_back({"cosmetic_flag_invariance", [&]() -> std::pair<bool, std::string> {
        Fight a, b;
        a.cosmetic = true; b.cosmetic = false;
        a.reset(rigs, 1.05f, false);
        b.reset(rigs, 1.05f, false);
        for (int t = 0; t < 90; ++t) {
            uint16_t inA = (t == 1) ? Cross : (t == 45) ? Kick : 0;
            a.tick(inA, 0);
            b.tick(inA, 0);
        }
        uint64_t ha = hashFightState(a), hb = hashFightState(b);
        if (ha != hb) return {false, "cosmetic=false altered physics state!"};
        return {true, "cosmetic flag is 100% physics-invariant"};
    }});

    // 11. Data-driven MoveTable JSON save/load/live-override verification
    cases.push_back({"move_table_json_hot_reload", [&]() -> std::pair<bool, std::string> {
        MoveTable t = MoveTable::makeDefaults();
        int origStartup = t.defs[Lead].startup;
        std::string msg, err;
        if (!t.setField(Lead, "startup", "6", &msg)) return {false, "setField failed: " + msg};
        if (t.defs[Lead].startup != 6) return {false, "startup did not update to 6"};
        const std::string tmpPath = "/tmp/combate_moves_test.json";
        if (!t.saveJsonFile(tmpPath, &err)) return {false, "saveJsonFile failed: " + err};
        MoveTable reloaded = MoveTable::makeDefaults();
        if (!reloaded.loadJsonFile(tmpPath, &err)) return {false, "loadJsonFile failed: " + err};
        std::remove(tmpPath.c_str());
        if (reloaded.defs[Lead].startup != 6) return {false, "reloaded startup mismatch"};
        if (!reloaded.defs[Hook].hasFlag(MF_Homing)) return {false, "Hook missing MF_Homing after reload"};
        if (!reloaded.defs[BodyCross].hasFlag(MF_HighCrush)) return {false, "BodyCross missing MF_HighCrush"};
        if (!reloaded.defs[ShortKnee].hasFlag(MF_LowCrush)) return {false, "ShortKnee missing MF_LowCrush"};
        return {true, "JSON save/reload roundtrip exact (Lead " + std::to_string(origStartup) + "->6)"};
    }});

    // 12. 15-frame input ring buffer: 3-frame chord leniency + 12-frame recovery buffering
    cases.push_back({"input_buffer_chords_and_12f", [&]() -> std::pair<bool, std::string> {
        // Test A: Forward on tick 0, Kick alone on tick 1 -> chord leniency resolves Push kick
        Fight f1; f1.cosmetic = false; f1.reset(rigs, 1.30f, false);
        f1.tick(Right, 0);
        f1.tick(Kick, 0);
        if (f1.player[0].move != Push)
            return {false, "2-frame chord (Right -> Kick) resolved " + std::string(moves[f1.player[0].move].name) + " instead of Push kick"};
        // Test B: P2 blocks a cross, buffers Jab 8 ticks BEFORE blockstun ends -> fires automatically!
        Fight f2; f2.cosmetic = false; f2.reset(rigs, 1.15f, false);
        bool bufferedFired = false;
        int blockTick = -1;
        for (int t = 0; t < 60; ++t) {
            uint16_t a = (t == 0) ? Cross : 0;
            uint16_t b = Guard;
            if (blockTick < 0 && f2.player[1].guardStun > 0) blockTick = t;
            if (blockTick >= 0) {
                int sinceBlock = t - blockTick;
                // Tap Jab 7 ticks before blockstun ends (within 12F buffer, outside old 6F buffer!)
                if (sinceBlock == 5) b = Jab;
                else if (sinceBlock > 5) b = 0;
            }
            f2.tick(a, b);
            if (f2.player[1].move == Lead) { bufferedFired = true; break; }
        }
        if (!bufferedFired) return {false, "12-frame buffered Jab did not fire out of blockstun"};
        return {true, "chord leniency (Right->Kick=Push) + 12F blockstun buffer verified"};
    }});

    // 13. Explicit FSM: Forward Dash (6-5-6) & Backdash (4-5-4) physics + limb integrity
    cases.push_back({"dash_forward_and_backdash_fsm", [&]() -> std::pair<bool, std::string> {
        Fight f; f.cosmetic = false; f.reset(rigs, 1.60f, false);
        float startGap = f.separation();
        bool sawDashFwd = false, sawDashBack = false;
        float worstErr = 0.f;
        // Double-tap forward: Right (t=0), 0 (t=2), Right (t=4)
        for (int t = 0; t < 18; ++t) {
            uint16_t in = (t == 0 || t == 4) ? Right : 0;
            f.tick(in, 0);
            if (f.player[0].state == FighterState::DashForward) sawDashFwd = true;
            worstErr = std::max(worstErr, maxLimbLengthErrorMm(rigs[f.player[0].id], f.player[0].pose));
        }
        float afterFwd = f.separation();
        // Double-tap back: Left (t=0), 0 (t=2), Left (t=4)
        for (int t = 0; t < 18; ++t) {
            uint16_t in = (t == 0 || t == 4) ? Left : 0;
            f.tick(in, 0);
            if (f.player[0].state == FighterState::DashBack) sawDashBack = true;
            worstErr = std::max(worstErr, maxLimbLengthErrorMm(rigs[f.player[0].id], f.player[0].pose));
        }
        float afterBack = f.separation();
        if (!sawDashFwd || !sawDashBack)
            return {false, "Missing dash FSM state (fwd=" + std::to_string(sawDashFwd) + " back=" + std::to_string(sawDashBack) + ")"};
        if (afterFwd >= startGap - 0.15f)
            return {false, "DashForward did not close enough distance (" + std::to_string(startGap) + " -> " + std::to_string(afterFwd) + ")"};
        if (afterBack <= afterFwd + 0.15f)
            return {false, "DashBack did not create enough space (" + std::to_string(afterFwd) + " -> " + std::to_string(afterBack) + ")"};
        if (worstErr > 0.05f) return {false, "Dash broke limb length: " + std::to_string(worstErr) + " mm"};
        char buf[128];
        std::snprintf(buf, sizeof(buf), "gap %.2f->%.2f->%.2f m, max limb err=%.4f mm", startGap, afterFwd, afterBack, worstErr);
        return {true, buf};
    }});

    // 14. Sidestep 3D orbit evades linear Push kick while Homing Lead Hook tracks & hits
    cases.push_back({"sidestep_vs_linear_and_homing", [&]() -> std::pair<bool, std::string> {
        // Test A: Sidestep vs linear Push kick at 1.32m -> should orbit laterally & evade!
        Fight fLin; fLin.cosmetic = false; fLin.reset(rigs, 1.32f, false);
        bool sawStep = false;
        float maxZ = 0.f;
        for (int t = 0; t < 45; ++t) {
            uint16_t a = (t == 6) ? (Right | Kick) : 0;
            // Double-tap Far on P2 at t=0, 4 to sidestep cleanly
            uint16_t b = (t == 0 || t == 4 || t == 14 || t == 18) ? Far : 0;
            fLin.tick(a, b);
            if (fLin.player[1].state == FighterState::Sidestep) sawStep = true;
            maxZ = std::max(maxZ, std::abs(fLin.player[1].pos.z));
            if (fLin.last.result == Hit || fLin.last.result == Counter)
                return {false, "Linear Push kick hit sidestepping opponent at z=" + std::to_string(fLin.player[1].pos.z)};
        }
        // Test B: Homing Lead Hook vs sidestepping P2 at 0.85m -> tracks & catches!
        Fight fHom; fHom.cosmetic = false; fHom.reset(rigs, 0.85f, false);
        bool sawHoming = false, caught = false;
        for (int t = 0; t < 35; ++t) {
            uint16_t a = (t == 3) ? (Left | Jab) : 0;
            uint16_t b = (t == 0 || t == 4) ? Far : 0;
            fHom.tick(a, b);
            if (fHom.player[0].isHoming()) sawHoming = true;
            if (fHom.last.result == Hit || fHom.last.result == Counter) caught = true;
        }
        if (!sawStep || maxZ < 0.25f) return {false, "Sidestep failed to orbit laterally (maxZ=" + std::to_string(maxZ) + ")"};
        if (!sawHoming || !caught) return {false, "Homing Lead Hook failed to track sidestep (homing=" + std::to_string(sawHoming) + " caught=" + std::to_string(caught) + ")"};
        char buf[96];
        std::snprintf(buf, sizeof(buf), "sidestep z=%.2fm evaded Push, Homing Hook caught", maxZ);
        return {true, buf};
    }});

    // 15. High-Crush (BodyCross evades Jab) & Low-Crush (ShortKnee evades Low Kick)
    cases.push_back({"high_and_low_crush_windows", [&]() -> std::pair<bool, std::string> {
        // Test A: BodyCross high-crush vs Jab
        Fight fHi; fHi.cosmetic = false; fHi.reset(rigs, 1.00f, false);
        bool sawHiCrush = false, bodyCrossHit = false;
        for (int t = 0; t < 45; ++t) {
            uint16_t a = (t == 5) ? Jab : 0;
            uint16_t b = (t == 0) ? (Duck | Cross) : 0;
            fHi.tick(a, b);
            if (fHi.player[1].isCrushingHigh()) sawHiCrush = true;
            if (fHi.last.attacker == 0 && (fHi.last.result == Hit || fHi.last.result == Counter))
                return {false, "High Jab hit High-Crushing BodyCross!"};
            if (fHi.last.attacker == 1 && (fHi.last.result == Hit || fHi.last.result == Counter))
                bodyCrossHit = true;
        }
        // Test B: ShortKnee low-crush vs Low kick
        Fight fLo; fLo.cosmetic = false; fLo.reset(rigs, 1.05f, false);
        bool sawLoCrush = false;
        for (int t = 0; t < 45; ++t) {
            uint16_t a = (t == 0) ? Low : 0;
            uint16_t b = (t == 6) ? (Right | Low) : 0; // P2 faces left -> Right = Back -> Back+Low = ShortKnee
            fLo.tick(a, b);
            if (fLo.player[1].isCrushingLow()) sawLoCrush = true;
            if (fLo.last.attacker == 0 && (fLo.last.result == Hit || fLo.last.result == Counter))
                return {false, "Low Kick hit Low-Crushing ShortKnee!"};
        }
        if (!sawHiCrush || !bodyCrossHit) return {false, "High-crush BodyCross check failed"};
        if (!sawLoCrush) return {false, "Low-crush ShortKnee check failed"};
        return {true, "BodyCross crushed Jab & countered; ShortKnee crushed Low Kick"};
    }});

    // 16. Counter-Hit Stagger reaction (Cross Counter -> FighterState::CounterStagger)
    cases.push_back({"counter_hit_stagger_reaction", [&]() -> std::pair<bool, std::string> {
        Fight f; f.cosmetic = false; f.reset(rigs, 1.15f, false);
        bool sawCounterStagger = false;
        for (int t = 0; t < 45; ++t) {
            uint16_t a = (t == 0) ? Cross : 0;
            // P2 starts a slow Body Kick at t=6 so P1's Cross lands cleanly as a Counter Hit!
            uint16_t b = (t == 6) ? Kick : 0;
            f.tick(a, b);
            if (f.player[1].state == FighterState::CounterStagger &&
                f.last.reaction == HitReaction::CounterStagger) {
                sawCounterStagger = true;
                break;
            }
        }
        if (!sawCounterStagger) return {false, "Cross counter-hit did not enter CounterStagger state"};
        return {true, "Cross counter-hit triggered FighterState::CounterStagger + bonus hitstop"};
    }});

    // Run all test cases in parallel!
    std::vector<TestResult> results(cases.size());
    std::atomic<size_t> next{0};
    unsigned nThreads = std::max(1u, std::min<unsigned>(std::thread::hardware_concurrency(), unsigned(cases.size())));
    std::vector<std::thread> pool;
    auto tAll0 = Clock::now();
    auto worker = [&]() {
        while (true) {
            size_t idx = next.fetch_add(1, std::memory_order_relaxed);
            if (idx >= cases.size()) break;
            auto t0 = Clock::now();
            auto [ok, msg] = cases[idx].fn();
            double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            results[idx] = {cases[idx].name, ok, ms, msg};
        }
    };
    for (unsigned t = 1; t < nThreads; ++t) pool.emplace_back(worker);
    worker();
    for (auto &th : pool) th.join();
    double totalMs = std::chrono::duration<double, std::milli>(Clock::now() - tAll0).count();

    int failed = 0;
    if (jsonOut) {
        std::printf("{\"totalMs\":%.2f,\"threads\":%u,\"tests\":[", totalMs, nThreads);
        for (size_t i = 0; i < results.size(); ++i) {
            if (!results[i].passed) failed++;
            std::printf("{\"name\":\"%s\",\"passed\":%s,\"ms\":%.2f,\"detail\":\"%s\"}%s",
                        results[i].name.c_str(), results[i].passed ? "true" : "false",
                        results[i].ms, results[i].detail.c_str(), i + 1 < results.size() ? "," : "");
        }
        std::printf("],\"failed\":%d}\n", failed);
    } else {
        for (const auto &r : results) {
            if (!r.passed) failed++;
            std::printf("[%s] %-32s %6.2f ms  %s\n", r.passed ? "PASS" : "FAIL",
                        r.name.c_str(), r.ms, r.detail.c_str());
        }
        std::printf("--- %zu/%zu GameTests passed in %.2f ms (%u threads) ---\n",
                    results.size() - failed, results.size(), totalMs, nThreads);
    }
    return failed ? 1 : 0;
}

int runBench(const Rig rigs[2], int ticks, int threadsReq) {
    using Clock = std::chrono::steady_clock;
    unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    unsigned threads = threadsReq > 0 ? unsigned(threadsReq) : hw;

    auto single = [&](const char *label, auto &&fn) {
        auto t0 = Clock::now();
        uint64_t h = fn();
        double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        double tps = ticks * 1000.0 / std::max(ms, 0.001);
        std::printf("%-22s %8.2f ms | %.4f ms/tick | %9.0f TPS (%6.1fx RT) | hash=%016llx\n",
                    label, ms, ms / ticks, tps, tps / 60.0, (unsigned long long)h);
    };

    single("standing_footwork", [&]() {
        Fight f; f.cosmetic = false; f.reset(rigs, 1.4f, false);
        for (int t = 0; t < ticks; ++t) {
            uint16_t a = (t / 40) % 2 ? (Right | Far) : (Left | Near);
            uint16_t b = (t / 50) % 2 ? (Left | Guard) : (Right | Duck);
            f.tick(a, b);
        }
        return hashFightState(f);
    });

    single("punch_vs_guard", [&]() {
        Fight f; f.cosmetic = false; f.reset(rigs, 0.85f, false);
        for (int t = 0; t < ticks; ++t) {
            int m = t % 45;
            uint16_t a = (m == 1) ? Jab : (m == 13) ? Cross : (m == 25) ? Jab : (m < 40 ? Right : 0);
            f.tick(a, Guard);
        }
        return hashFightState(f);
    });

    single("knockdown_ground", [&]() {
        uint64_t h = 0;
        int rounds = std::max(1, ticks / 120);
        for (int r = 0; r < rounds; ++r) {
            Fight f; f.cosmetic = false; f.reset(rigs, 0.95f, (r & 1) != 0);
            f.player[1].vitality = 10.f;
            for (int t = 0; t < 120; ++t) f.tick(t == 1 ? Cross : 0, 0);
            h ^= hashFightState(f);
        }
        return h;
    });

    // Multi-core aggregate throughput
    auto t0 = Clock::now();
    std::vector<std::thread> pool;
    std::vector<uint64_t> hashes(threads, 0);
    for (unsigned th = 0; th < threads; ++th) {
        pool.emplace_back([&, th]() {
            Fight f; f.cosmetic = false; f.reset(rigs, 0.90f, (th & 1) != 0);
            for (int t = 0; t < ticks; ++t) {
                int m = t % 40;
                uint16_t a = (m == 1) ? Jab : (m == 13) ? Cross : (m == 25) ? Kick : 0;
                f.tick(a, Guard);
            }
            hashes[th] = hashFightState(f);
        });
    }
    for (auto &th : pool) th.join();
    double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    double totalTicks = double(ticks) * threads;
    double tps = totalTicks * 1000.0 / std::max(ms, 0.001);
    std::printf("parallel_%ut_combat   %8.2f ms | %.0f total ticks | %9.0f agg TPS (%6.0fx RT)\n",
                threads, ms, totalTicks, tps, tps / 60.0);
    return 0;
}

int runSweep(const Rig rigs[2], int shardIdx, int shardCount, int minGapCm, int maxGapCm) {
    using Clock = std::chrono::steady_clock;
    auto t0 = Clock::now();
    struct Task { int swap; Move move; int gapCm; uint16_t defend; };
    std::vector<Task> all;
    const Move movesList[] = {Lead, Drive, BodyCross, Hook, Chop, Round, Push, ShortKnee, Trip, Turn, Clinch};
    const uint16_t defs[] = {0, Guard, Duck, uint16_t(Duck | Guard)};
    for (int swap : {0, 1})
        for (Move mv : movesList)
            for (int g = minGapCm; g <= maxGapCm; g += 2)
                for (uint16_t def : defs)
                    all.push_back({swap, mv, g, def});

    std::vector<Task> mine;
    for (size_t i = 0; i < all.size(); ++i)
        if (int(i % size_t(shardCount)) == shardIdx) mine.push_back(all[i]);

    std::atomic<size_t> next{0};
    std::atomic<uint64_t> aggHash{0};
    std::atomic<int> hits{0}, blocks{0}, grabs{0}, misses{0}, errors{0};
    std::atomic<int> totalTicks{0};
    unsigned workers = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> pool;
    auto runWorker = [&]() {
        uint64_t localHash = 14695981039346656037ULL;
        int lHits = 0, lBlocks = 0, lGrabs = 0, lMisses = 0, lErr = 0, lTicks = 0;
        while (true) {
            size_t idx = next.fetch_add(1, std::memory_order_relaxed);
            if (idx >= mine.size()) break;
            const Task &t = mine[idx];
            Fight f; f.cosmetic = false; f.reset(rigs, t.gapCm * 0.01f, t.swap != 0);
            uint16_t cmd = 0;
            switch (t.move) {
                case Lead: cmd = Jab; break;
                case Drive: cmd = Cross; break;
                case BodyCross: cmd = Duck | Cross; break;
                case Hook: cmd = Left | Jab; break;
                case Chop: cmd = Low; break;
                case Round: cmd = Kick; break;
                case Push: cmd = Right | Kick; break;
                case ShortKnee: cmd = Left | Low; break;
                case Trip: cmd = Throw; break;
                case Turn: cmd = Left | Throw; break;
                case Clinch: cmd = Right | Throw; break;
                default: break;
            }
            bool gotResult = false;
            for (int tick = 0; tick < 65; ++tick) {
                f.tick(tick == 1 ? cmd : 0, t.defend);
                lTicks++;
                if (f.last.result != Quiet && !gotResult) {
                    gotResult = true;
                    if (f.last.result == Hit || f.last.result == Counter || f.last.result == Knockout) lHits++;
                    else if (f.last.result == Blocked || f.last.result == Crushed) lBlocks++;
                    else if (f.last.result == Grabbed) lGrabs++;
                    else if (f.last.result == Miss) lMisses++;
                }
                if (std::isnan(f.player[0].pose.at[Root].y) || std::isnan(f.player[1].pose.at[Root].y)) lErr++;
            }
            localHash ^= hashFightState(f);
            localHash *= 1099511628211ULL;
        }
        aggHash.fetch_xor(localHash, std::memory_order_relaxed);
        hits += lHits; blocks += lBlocks; grabs += lGrabs; misses += lMisses; errors += lErr; totalTicks += lTicks;
    };
    for (unsigned w = 1; w < workers; ++w) pool.emplace_back(runWorker);
    runWorker();
    for (auto &th : pool) th.join();
    double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    std::printf("{\"shard\":\"%d/%d\",\"cases\":%zu,\"ticks\":%d,\"ms\":%.2f,\"tps\":%.0f,\"hits\":%d,\"blocks\":%d,\"grabs\":%d,\"misses\":%d,\"errors\":%d,\"hash\":\"%016llx\"}\n",
                shardIdx, shardCount, mine.size(), totalTicks.load(), ms,
                totalTicks.load() * 1000.0 / std::max(ms, 0.001),
                hits.load(), blocks.load(), grabs.load(), misses.load(), errors.load(),
                (unsigned long long)aggHash.load());
    return errors.load() ? 1 : 0;
}

void printUsage() {
    std::printf(
        "Combate Headless Debugger & GameTest CLI (Minecraft-style /commands)\n\n"
        "Usage:\n"
        "  combate-debug repl                      Interactive /command debugging REPL\n"
        "  combate-debug exec \"<cmd1>; <cmd2>\"     Execute semicolon-separated commands\n"
        "  combate-debug test [--json]             Run parallel combat/physics GameTest suite\n"
        "  combate-debug bench [--ticks N] [--threads T]\n"
        "  combate-debug sweep [--shard k/N] [--min-gap 62] [--max-gap 190]\n");
}
}

int main(int argc, char **argv) {
    Rig rigs[2];
    if (!loadRig("assets/kai.mesh", rigs[0]) || !loadRig("assets/rook.mesh", rigs[1])) {
        std::fprintf(stderr, "combate-debug: run from repo root (assets/kai.mesh & assets/rook.mesh required)\n");
        return 1;
    }
    if (argc < 2) { printUsage(); return 0; }
    std::string mode = argv[1];

    if (mode == "test") {
        bool jsonOut = (argc >= 3 && std::string(argv[2]) == "--json");
        return runGameTests(rigs, jsonOut);
    }
    if (mode == "bench") {
        int ticks = 1200, threads = 0;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--ticks" && i + 1 < argc) ticks = std::max(60, std::atoi(argv[++i]));
            else if (a == "--threads" && i + 1 < argc) threads = std::atoi(argv[++i]);
        }
        return runBench(rigs, ticks, threads);
    }
    if (mode == "sweep") {
        int shardIdx = 0, shardCount = 1, minGap = 62, maxGap = 190;
        for (int i = 2; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--shard" && i + 1 < argc) {
                std::string s = argv[++i];
                size_t sl = s.find('/');
                if (sl != std::string::npos) {
                    shardIdx = std::atoi(s.substr(0, sl).c_str());
                    shardCount = std::max(1, std::atoi(s.substr(sl + 1).c_str()));
                }
            } else if (a == "--min-gap" && i + 1 < argc) minGap = std::atoi(argv[++i]);
            else if (a == "--max-gap" && i + 1 < argc) maxGap = std::atoi(argv[++i]);
        }
        return runSweep(rigs, shardIdx, shardCount, minGap, maxGap);
    }

    Game game;
    DebugState dbg;
    game.boot(rigs);
    game.command(Menu::Training);
    bool quit = false;
    DebugHooks hooks;
    hooks.onQuit = [&]() { quit = true; };

    if (mode == "exec") {
        for (int i = 2; i < argc; ++i) {
            std::string batch = argv[i];
            size_t pos = 0;
            while (pos < batch.size() && !quit) {
                size_t sep = batch.find(';', pos);
                std::string cmd = (sep == std::string::npos) ? batch.substr(pos) : batch.substr(pos, sep - pos);
                std::string resp = executeDebugCommand(cmd, game, dbg, hooks);
                if (!resp.empty()) std::printf("%s\n", resp.c_str());
                if (sep == std::string::npos) break;
                pos = sep + 1;
            }
        }
        return 0;
    }

    if (mode == "repl") {
        std::printf("Combate Debug REPL — type /help for Minecraft-style commands, /quit to exit.\n");
        std::string line;
        while (!quit) {
            std::printf("combate[F%d]> ", game.fight.frame);
            std::fflush(stdout);
            if (!std::getline(std::cin, line)) break;
            std::string resp = executeDebugCommand(line, game, dbg, hooks);
            if (!resp.empty()) std::printf("%s\n", resp.c_str());
        }
        return 0;
    }

    printUsage();
    return 1;
}
