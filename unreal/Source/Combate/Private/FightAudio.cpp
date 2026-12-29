#include "Ringside.h"

bool UFightAudio::Init(int32& SampleRate) {
    NumChannels=2;
    Interval=1.f/FMath::Max(1,SampleRate);
    return true;
}

void UFightAudio::SetQuiet(bool Quiet) {
    if(Quiet&&!Silenced) SynthCommand([this] { Mixer={}; });
    Silenced=Quiet;
}

void UFightAudio::PlayCue(fl::Cue Cue) {
    if(!Silenced) SynthCommand([this,Cue] { Mixer.start(Cue); });
}

int32 UFightAudio::OnGenerateAudio(float* Output,int32 Samples) {
    Mixer.render(Output,Samples,Interval);
    return Samples;
}
