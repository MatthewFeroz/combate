#pragma once
#include "Game.hpp"

namespace fl {
enum PadCommand { PadStart=2048, PadSelect=4096, PadPresent=8192 };
void platformInit();
void readPads(int *pads);
#ifdef __EMSCRIPTEN__
bool initTouch();
extern "C" int touchPortrait();
extern "C" void touchPresented();
uint16_t touchInput();
Menu touchMenu(const Game &game);
#endif
void audioStart();
void audioPlay(Cue cue);
void audioEnd();
}
