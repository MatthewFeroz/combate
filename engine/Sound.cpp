#include "Platform.hpp"
#include "sokol_audio.h"
#include "sokol_log.h"
#include <atomic>

namespace fl {
namespace {
struct Voice {
    Sound effect=Silence;
    float left=0,right=0,age=0,phase=0,filtered=0;
    float next(float step,float noise) {
        age+=step;
        if(age>.56f) { effect=Silence;return 0; }
        filtered+=.19f*(noise-filtered);
        if(effect==Swing) return 1.2f*filtered*std::exp(-sq((age-.062f)*24));
        if(effect==Bell) return (.26f*std::sin(2*pi*613*age)+.1f*std::sin(2*pi*1510*age))*std::exp(-12*age);
        float pitch=effect==Cover?138:effect==Ground?48:79;
        phase+=step*2*pi*pitch*(.77f+1.15f*std::exp(-55*age));
        float thud=.68f*std::sin(phase)*std::exp(-(effect==Ground?15:24)*age);
        float slap=noise*std::exp(-123*age)*(effect==Cover?.26f:.67f);
        if(effect==Fracture) slap+=noise*.53f*std::exp(-sq((age-.038f)*155));
        return thud+slap+filtered*.77f*std::exp(-17*age);
    }
};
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
