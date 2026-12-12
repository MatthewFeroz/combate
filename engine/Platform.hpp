#pragma once
#include "Game.hpp"

namespace fl {
enum PadCommand { PadStart=2048, PadSelect=4096, PadPresent=8192 };
void platformInit();
void readPads(int *pads);
void audioStart();
void audioPlay(Cue cue);
void audioEnd();
}
