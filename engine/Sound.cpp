#include "Voice.hpp"
#include "Platform.hpp"
#include "sokol_audio.h"
#include "sokol_log.h"
#include <atomic>

namespace fl {
namespace {
std::atomic<uint32_t> event{0};
std::atomic<int> sampleRate{44100};
void stream(float *output,int frames,int channels) {
    static Voice voices[8];
    static int cursor=0;
    static uint32_t seed=5521;
    uint32_t input=event.exchange(0);
    if(input) {
        float gain=((input>>8)&255)/255.f;
        float pan=((input>>16)&255)/127.f-1;
        voices[cursor]={Sound(input&255),gain*(1-pan),gain*(1+pan)};
        cursor=(cursor+1)%8;
    }
    float step=1.f/sampleRate.load(std::memory_order_relaxed);
    for(int frame=0;frame<frames;frame++) {
        float left=0,right=0;
        seed=1664525u*seed+1013904223u;
        float noise=(seed>>8)/8388608.f-1.f;
        for(auto &voice:voices) if(voice.effect!=Silence) {
            float sample=voice.next(step,noise);
            left+=sample*voice.left;right+=sample*voice.right;
        }
        output[frame*channels]=std::clamp(left,-.97f,.97f);
        if(channels>1) output[frame*channels+1]=std::clamp(right,-.97f,.97f);
    }
}
}
void audioStart() {
    saudio_desc setup{};setup.num_channels=2;setup.stream_cb=stream;setup.logger.func=slog_func;
    setup.buffer_frames=512;saudio_setup(setup);
    if(saudio_isvalid()) sampleRate.store(std::max(1,saudio_sample_rate()),std::memory_order_relaxed);
}
void audioPlay(Cue cue) {
    if(cue.effect!=Silence) event.store(uint32_t(cue.effect)|(uint32_t(sat(cue.gain)*255)<<8)|(uint32_t(127*(1+cue.pan))<<16));
}
void audioEnd() {if(saudio_isvalid()) saudio_shutdown();}
}
