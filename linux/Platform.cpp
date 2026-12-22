#include "Platform.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <linux/joystick.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fl {
namespace {
bool hasAssets(const char *dir) {
    char buf[1024];
    std::snprintf(buf, sizeof(buf), "%s/assets/kai.mesh", dir);
    struct stat st{};
    return stat(buf, &st) == 0;
}
}

void platformInit() {
    if (const char *env = std::getenv("COMBATE_ROOT")) {
        if (hasAssets(env) && chdir(env) == 0) return;
    }
    if (hasAssets(".")) return;
    char exe[1024]{};
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n > 0) {
        exe[n] = '\0';
        for (int up = 0; up < 4; ++up) {
            char *slash = std::strrchr(exe, '/');
            if (!slash) break;
            *slash = '\0';
            if (hasAssets(exe) && chdir(exe) == 0) return;
        }
    }
}

void readPads(int *pads) {
    static int fds[2] = {-1, -1};
    static int state[2] = {0, 0};
    static int axisX[2] = {0, 0}, axisY[2] = {0, 0}, lt[2] = {-32767, -32767}, rt[2] = {-32767, -32767};
    static int probeCounter = 0;
    bool reprobe = (probeCounter++ % 120) == 0;
    for (int i = 0; i < 2; ++i) {
        if (fds[i] < 0 && reprobe) {
            char dev[32];
            std::snprintf(dev, sizeof(dev), "/dev/input/js%d", i);
            fds[i] = open(dev, O_RDONLY | O_NONBLOCK);
            if (fds[i] >= 0) state[i] = PadPresent;
        }
        if (fds[i] < 0) {
            pads[i] = 0;
            continue;
        }
        struct js_event ev{};
        while (true) {
            ssize_t r = read(fds[i], &ev, sizeof(ev));
            if (r == ssize_t(sizeof(ev))) {
                uint8_t t = ev.type & ~JS_EVENT_INIT;
                if (t == JS_EVENT_BUTTON) {
                    int bit = 0;
                    switch (ev.number) {
                        case 0: bit = Low; break;
                        case 1: bit = Kick; break;
                        case 2: bit = Jab; break;
                        case 3: bit = Cross; break;
                        case 4: bit = Throw; break;
                        case 5: bit = Guard; break;
                        case 6: bit = PadSelect; break;
                        case 7: bit = PadStart; break;
                        default: break;
                    }
                    if (bit) {
                        if (ev.value) state[i] |= bit;
                        else state[i] &= ~bit;
                    }
                } else if (t == JS_EVENT_AXIS) {
                    if (ev.number == 0 || ev.number == 6) axisX[i] = ev.value;
                    else if (ev.number == 1 || ev.number == 7) axisY[i] = ev.value;
                    else if (ev.number == 2) lt[i] = ev.value;
                    else if (ev.number == 5) rt[i] = ev.value;
                }
            } else {
                if (r == 0) {
                    close(fds[i]);
                    fds[i] = -1;
                    state[i] = 0;
                }
                break;
            }
        }
        if (fds[i] < 0) { pads[i] = 0; continue; }
        int out = state[i] | PadPresent;
        if (axisX[i] < -12000) out |= Left;
        if (axisX[i] > 12000) out |= Right;
        if (axisY[i] < -12000) out |= Far;
        if (axisY[i] > 12000) out |= Near;
        if (lt[i] > 6000) out |= Duck;
        if (rt[i] > 6000) out |= Guard;
        pads[i] = out;
    }
}
}
