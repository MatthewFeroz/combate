#include "Fight.hpp"
#include "Game.hpp"
#include "MoveData.hpp"
#include "InputBuffer.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace fl;

namespace {
bool loadRigFile(const char *path, Rig &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    in.read(reinterpret_cast<char *>(&out), sizeof(Rig));
    return in.gcount() == sizeof(Rig);
}

bool loadRigs(Rig (&rigs)[2]) {
    if (loadRigFile("assets/grappler.rig", rigs[0]) && loadRigFile("assets/striker.rig", rigs[1])) return true;
    if (loadRigFile("../assets/grappler.rig", rigs[0]) && loadRigFile("../assets/striker.rig", rigs[1])) return true;
    return false;
}

uint64_t hashFight(const Fight &f) {
    uint64_t h = 14695981039346656037ULL;
    auto mix = [&](const void *p, size_t n) {
        const uint8_t *b = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ULL;
    };
    mix(&f.frame, sizeof(f.frame));
    mix(&f.freeze, sizeof(f.freeze));
    mix(&f.winner, sizeof(f.winner));
    for (const auto &p : f.player) {
        mix(&p.pos, sizeof(p.pos));
        mix(&p.velocity, sizeof(p.velocity));
        mix(&p.forward, sizeof(p.forward));
        mix(&p.vitality, sizeof(p.vitality));
        mix(&p.balance, sizeof(p.balance));
        mix(&p.fsmState, sizeof(p.fsmState));
        mix(&p.pose.at, sizeof(p.pose.at));
    }
    return h;
}

float maxLimbErrorMm(const Fighter &f, const Rig &rig) {
    static constexpr int pairs[][2] = {
        {Shoulder, Elbow}, {Elbow, Wrist}, {RShoulder, RElbow}, {RElbow, RWrist},
        {Hip, Knee}, {Knee, Ankle}, {RHip, RKnee}, {RKnee, RAnkle}
    };
    float worst = 0.f;
    for (auto &pair : pairs) {
        float actual = length(f.pose.at[pair[1]] - f.pose.at[pair[0]]);
        float expected = rig.span(pair[0], pair[1]);
        worst = std::max(worst, std::abs(actual - expected) * 1000.f);
    }
    return worst;
}

struct TestResult {
    const char *name;
    bool ok = false;
    double ms = 0.0;
    std::string detail;
};

int runTests(const Rig (&rigs)[2]) {
    auto t0All = std::chrono::steady_clock::now();
    struct TestCase {
        const char *name;
        std::function<bool(std::string &)> fn;
    };

    std::vector<TestCase> cases = {
        {"jab_clean_both_rigs", [&](std::string &out) {
            float maxErr = 0.f;
            for (bool swapped : {false, true}) {
                Fight f;
                f.reset(rigs, 1.12f, swapped);
                bool hit = false;
                for (int i = 0; i < 30; ++i) {
                    f.tick(i == 0 ? Jab : 0, 0);
                    maxErr = std::max(maxErr, maxLimbErrorMm(f.player[0], rigs[f.player[0].id]));
                    if (f.last.frame == f.frame - 1 && (f.last.result == Hit || f.last.result == Counter)) hit = true;
                }
                if (!hit) { out = swapped ? "swapped jab missed" : "normal jab missed"; return false; }
            }
            if (maxErr > 0.05f) { out = "limb err " + std::to_string(maxErr) + " mm"; return false; }
            char buf[96]; std::snprintf(buf, sizeof(buf), "both rigs hit, max limb err=%.6f mm", maxErr);
            out = buf;
            return true;
        }},
        {"high_guard_blocks_cross", [&](std::string &out) {
            for (bool swapped : {false, true}) {
                Fight f;
                f.reset(rigs, 1.22f, swapped);
                bool blocked = false;
                for (int i = 0; i < 32; ++i) {
                    f.tick(i == 0 ? Cross : 0, Guard);
                    if (f.last.frame == f.frame - 1 && f.last.result == Blocked) blocked = true;
                }
                if (!blocked || f.player[1].vitality < maxVitality - 0.01f) { out = "guard failed or leaked health"; return false; }
            }
            out = "both rigs blocked with zero health leak";
            return true;
        }},
        {"crouch_evades_jab", [&](std::string &out) {
            for (bool swapped : {false, true}) {
                Fight f;
                f.reset(rigs, 1.12f, swapped);
                for (int i = 0; i < 6; ++i) f.tick(0, Duck);
                for (int i = 0; i < 24; ++i) {
                    f.tick(i == 0 ? Jab : 0, Duck);
                    if (f.player[1].vitality < maxVitality - 0.01f) { out = "jab hit crouching defender"; return false; }
                }
            }
            out = "crouch evaded high jab on both rigs";
            return true;
        }},
        {"unreachable_strike_misses", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 2.50f, false);
            for (int i = 0; i < 45; ++i) f.tick(i == 0 ? (Right | Kick) : 0, 0);
            if (f.player[1].vitality < maxVitality - 0.01f) { out = "out-of-range push kick landed"; return false; }
            out = "out-of-range push kick missed cleanly";
            return true;
        }},
        {"low_kick_guard_rules", [&](std::string &out) {
            Fight f1, f2;
            f1.reset(rigs, 1.22f, false);
            f2.reset(rigs, 1.22f, false);
            for (int i = 0; i < 8; ++i) { f1.tick(0, Guard); f2.tick(0, Guard | Duck); }
            bool hitHigh = false, blkLow = false;
            for (int i = 0; i < 30; ++i) {
                f1.tick(i == 0 ? Low : 0, Guard);
                f2.tick(i == 0 ? Low : 0, Guard | Duck);
                if (f1.last.frame == f1.frame - 1 && f1.last.result == Hit) hitHigh = true;
                if (f2.last.frame == f2.frame - 1 && f2.last.result == Blocked) blkLow = true;
            }
            if (!hitHigh || !blkLow) { out = "low kick guard mismatch"; return false; }
            out = "low kick hits standing guard and is blocked by low guard";
            return true;
        }},
        {"boxing_string_121", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 1.05f, false);
            int hits = 0;
            for (int i = 0; i < 90; ++i) {
                uint16_t k = (i == 0) ? Jab : (i == 13) ? Cross : (i == 28) ? Jab : 0;
                f.tick(k, 0);
                if (f.last.frame == f.frame - 1 && (f.last.result == Hit || f.last.result == Counter || f.last.result == Knockout)) hits++;
            }
            if (hits < 3) { out = "only " + std::to_string(hits) + " hits landed"; return false; }
            out = "1-2-1 landed all 3 punches";
            return true;
        }},
        {"sasae_throw_and_ground_support", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 0.72f, false);
            bool grabbed = false, landed = false;
            float minY = 10.f;
            for (int i = 0; i < 160; ++i) {
                f.tick(i == 0 ? (Left | Throw) : 0, 0);
                if (f.tie.owner == 0 && f.tie.move == Sasae) grabbed = true;
                if (f.player[1].doll.active && f.player[1].doll.ground >= 0.f) landed = true;
                minY = std::min(minY, f.player[1].pose.at[Root].y);
            }
            if (!grabbed || !landed || minY < 0.05f) {
                out = "sasae failed: grabbed=" + std::to_string(grabbed) + " landed=" + std::to_string(landed) + " minY=" + std::to_string(minY);
                return false;
            }
            char buf[96]; std::snprintf(buf, sizeof(buf), "sasae grab -> fall -> floor support OK (minRootY=%.4f m)", minY);
            out = buf;
            return true;
        }},
        {"determinism_bit_exact", [&](std::string &out) {
            auto run = [&]() {
                Fight f;
                f.reset(rigs, 1.18f, false);
                for (int i = 0; i < 120; ++i) {
                    uint16_t a = (i == 0) ? Jab : (i == 35) ? (Right | Kick) : 0;
                    uint16_t b = (i >= 18 && i <= 28) ? Guard : (i == 50) ? Cross : 0;
                    f.tick(a, b);
                }
                return hashFight(f);
            };
            uint64_t h1 = run(), h2 = run();
            if (h1 != h2) { out = "hash divergence"; return false; }
            char buf[96]; std::snprintf(buf, sizeof(buf), "bit-exact 240Hz parity (hash=%016llx)", static_cast<unsigned long long>(h1));
            out = buf;
            return true;
        }},
        {"input_buffer_chords_and_12f", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 1.32f, false);
            // 3-frame fresh-edge chord leniency: tap Right on tick 0, press Kick on tick 1 -> Push kick
            f.tick(Right, 0);
            f.tick(Kick, 0);
            if (f.player[0].move != Push) {
                out = std::string("expected Push from Right->Kick chord, got ") + moveDef(f.player[0].move).name;
                return false;
            }
            // Release Duck after long crouch -> standing Cross (must NOT bleed into BodyCross!)
            Fight fCrouch;
            fCrouch.reset(rigs, 1.22f, false);
            for (int i = 0; i < 10; ++i) fCrouch.tick(Duck, 0);
            fCrouch.tick(Cross, 0);
            if (fCrouch.player[0].move != Drive) {
                out = std::string("stale crouch bled into Cross -> got ") + moveDef(fCrouch.player[0].move).name;
                return false;
            }
            // 6-frame attack buffering during late blockstun (preserving grab/escape timing)
            Fight f2;
            f2.reset(rigs, 1.12f, false);
            for (int i = 0; i < 20; ++i) f2.tick(i == 0 ? Jab : 0, Guard);
            if (f2.player[1].guardStun <= 0 || f2.player[1].guardStun > 6) {
                out = "expected P2 late blockstun (1..6), got " + std::to_string(f2.player[1].guardStun);
                return false;
            }
            f2.tick(0, Jab); // Buffer Jab during late blockstun
            bool fired = false;
            for (int i = 0; i < 10; ++i) {
                f2.tick(0, 0);
                if (f2.player[1].move == Lead) { fired = true; break; }
            }
            if (!fired) { out = "buffered Jab did not fire out of blockstun"; return false; }
            out = "3F chord + clean stand-up punish + 6F blockstun buffer verified";
            return true;
        }},
        {"dash_forward_and_backdash_fsm", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 1.60f, false);
            float startGap = f.separation();
            f.tick(Right, 0); f.tick(0, 0); f.tick(Right, 0);
            bool sawFwd = false;
            float maxErr = 0.f;
            for (int i = 0; i < 12; ++i) {
                f.tick(0, 0);
                if (f.player[0].fsmState == FighterState::DashForward) sawFwd = true;
                maxErr = std::max(maxErr, maxLimbErrorMm(f.player[0], rigs[0]));
            }
            float midGap = f.separation();
            f.tick(Left, 0); f.tick(0, 0); f.tick(Left, 0);
            bool sawBack = false;
            for (int i = 0; i < 12; ++i) {
                f.tick(0, 0);
                if (f.player[0].fsmState == FighterState::DashBack) sawBack = true;
                maxErr = std::max(maxErr, maxLimbErrorMm(f.player[0], rigs[0]));
            }
            float endGap = f.separation();
            if (!sawFwd || !sawBack || midGap >= startGap - 0.15f || endGap <= midGap + 0.15f || maxErr > 0.05f) {
                out = "dash FSM/displacement failed";
                return false;
            }
            char buf[120];
            std::snprintf(buf, sizeof(buf), "gap %.2f->%.2f->%.2f m, max limb err=%.4f mm", startGap, midGap, endGap, maxErr);
            out = buf;
            return true;
        }},
        {"sidestep_vs_linear_and_homing", [&](std::string &out) {
            // Double-tap Far sidestep evades linear Push kick, while Homing Lead Hook tracks and lands
            Fight fLin, fHom;
            fLin.reset(rigs, 1.26f, false);
            fHom.reset(rigs, 0.88f, false);
            fLin.tick(0, Far); fLin.tick(0, 0); fLin.tick(0, Far);
            fHom.tick(0, Far); fHom.tick(0, 0); fHom.tick(0, Far);
            bool sawStep = false, linHit = false, homHit = false;
            float maxZ = 0.f;
            for (int i = 0; i < 36; ++i) {
                fLin.tick(i == 2 ? (Right | Kick) : 0, 0);
                fHom.tick(i == 1 ? (Left | Jab) : 0, 0);
                if (fLin.player[1].fsmState == FighterState::Sidestep) sawStep = true;
                maxZ = std::max(maxZ, std::abs(fLin.player[1].pos.z));
                if (fLin.player[1].vitality < maxVitality - 0.01f) linHit = true;
                if (fHom.player[1].vitality < maxVitality - 0.01f) homHit = true;
            }
            if (!sawStep || linHit || !homHit) {
                out = "step=" + std::to_string(sawStep) + " linHit=" + std::to_string(linHit) + " homHit=" + std::to_string(homHit);
                return false;
            }
            char buf[96]; std::snprintf(buf, sizeof(buf), "sidestep z=%.2fm evaded Push, Homing Hook caught", maxZ);
            out = buf;
            return true;
        }},
        {"physical_evasion_and_contact_truth", [&](std::string &out) {
            // Verify evadeWindow tags fire AND physical 3D contact decides (no phantom low-kick phase-through on exposed thigh!)
            Fight fHi;
            fHi.reset(rigs, 1.12f, false);
            bool p2CrushedTag = false;
            for (int i = 0; i < 35; ++i) {
                fHi.tick(i == 4 ? Jab : 0, i == 0 ? (Duck | Cross) : 0);
                if (fHi.player[1].isCrushingHigh()) p2CrushedTag = true;
            }
            // Push kick raising rear leg while standing support thigh is still exposed to low kick -> real 3D contact must resolve (Hit/Counter/Clash), never silently skipped
            Fight fPushLow;
            fPushLow.reset(rigs, 1.22f, false);
            bool physicalContact = false, pushLowTag = false;
            for (int i = 0; i < 35; ++i) {
                fPushLow.tick(i == 0 ? Low : 0, i == 4 ? (Left | Kick) : 0);
                if (fPushLow.player[1].isCrushingLow()) pushLowTag = true;
                if (fPushLow.last.frame == fPushLow.frame - 1 &&
                    (fPushLow.last.result == Hit || fPushLow.last.result == Counter || fPushLow.last.result == Clash))
                    physicalContact = true;
            }
            if (!p2CrushedTag || !pushLowTag || !physicalContact) {
                out = "p2CrushedTag=" + std::to_string(p2CrushedTag) + " pushLowTag=" + std::to_string(pushLowTag) +
                      " physicalContact=" + std::to_string(physicalContact);
                return false;
            }
            out = "evade metadata active while real 3D contact resolves exposed thigh hits";
            return true;
        }},
        {"counter_hit_stagger_reaction", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 1.22f, false);
            bool sawStagger = false;
            for (int i = 0; i < 40; ++i) {
                f.tick(i == 0 ? Cross : 0, i == 11 ? Cross : 0);
                if (f.player[1].fsmState == FighterState::CounterStagger) sawStagger = true;
            }
            if (!sawStagger) { out = "Cross CH did not enter FighterState::CounterStagger"; return false; }
            out = "Cross counter-hit triggered FighterState::CounterStagger + bonus hitstop";
            return true;
        }},
        {"dash_cancel_out_of_jab", [&](std::string &out) {
            Fight f;
            f.reset(rigs, 1.12f, false);
            bool sawCancelDash = false;
            for (int i = 0; i < 35; ++i) {
                uint16_t k = 0;
                if (i == 0) k = Jab;
                else if (i == 16) k = Right;
                else if (i == 18) k = Right;
                f.tick(k, Guard);
                if (i >= 18 && f.player[0].fsmState == FighterState::DashForward) sawCancelDash = true;
            }
            if (!sawCancelDash) { out = "Jab did not dash-cancel on block"; return false; }
            out = "Jab cancelWindow -> DashForward verified on block";
            return true;
        }}
    };

    // Run independent tests in parallel, then run global MoveTable JSON hot-reload test serially
    std::vector<TestResult> results(cases.size());
    std::vector<std::thread> threads;
    for (size_t i = 0; i < cases.size(); ++i) {
        threads.emplace_back([&, i]() {
            auto t0 = std::chrono::steady_clock::now();
            results[i].name = cases[i].name;
            results[i].ok = cases[i].fn(results[i].detail);
            results[i].ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        });
    }
    for (auto &th : threads) th.join();

    // Serial global MoveTable JSON save/reload roundtrip test
    TestResult jsonRes{"move_table_json_hot_reload", false, 0.0, ""};
    {
        auto t0 = std::chrono::steady_clock::now();
        MoveTable backup = moveTable();
        std::string err;
        const std::string tmp = "/tmp/combate_local_moves_test.json";
        bool ok = moveTable().setField(Lead, "startup", "6", &err) &&
                  moveTable().saveJsonFile(tmp, &err);
        if (ok) {
            moveTable() = MoveTable::makeDefaults();
            ok = moveTable().loadJsonFile(tmp, &err) && moveDef(Lead).startup == 6;
        }
        std::remove(tmp.c_str());
        moveTable() = backup;
        jsonRes.ok = ok;
        jsonRes.detail = ok ? "JSON save/reload roundtrip exact (Lead 9->6)" : ("failed: " + err);
        jsonRes.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    results.push_back(std::move(jsonRes));

    int passed = 0;
    for (const auto &r : results) {
        if (r.ok) passed++;
        std::printf("[%s] %-34s %5.2f ms  %s\n", r.ok ? "PASS" : "FAIL", r.name, r.ms, r.detail.c_str());
    }
    double totalMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0All).count();
    std::printf("--- %d/%zu GameTests passed in %.2f ms (parallel) ---\n", passed, results.size(), totalMs);
    return passed == int(results.size()) ? 0 : 1;
}
}

int main(int argc, char **argv) {
    Rig rigs[2];
    if (!loadRigs(rigs)) {
        std::fprintf(stderr, "Missing assets/grappler.rig or assets/striker.rig\n");
        return 1;
    }
    std::string cmd = argc > 1 ? argv[1] : "test";
    if (cmd == "test") return runTests(rigs);
    if (cmd == "save-moves") {
        std::string path = argc > 2 ? argv[2] : "assets/moves.json";
        std::string err;
        if (!moveTable().saveJsonFile(path, &err)) {
            std::fprintf(stderr, "Error: %s\n", err.c_str());
            return 1;
        }
        std::printf("Saved %s (%d moves, table v%llu)\n", path.c_str(), int(MoveCount) - 1,
                    static_cast<unsigned long long>(moveTable().version));
        return 0;
    }
    if (cmd == "move" && argc > 2) {
        Move m = findMoveByName(argv[2]);
        if (m == MoveCount) { std::fprintf(stderr, "Unknown move: %s\n", argv[2]); return 1; }
        std::printf("%s\n", moveTable().moveToJson(m).c_str());
        return 0;
    }
    std::fprintf(stderr, "Usage: combate-debug [test | save-moves [path] | move <name>]\n");
    return 1;
}
