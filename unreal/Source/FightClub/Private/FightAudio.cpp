#include "Ringside.h"

bool UFightAudio::Init(int32& SampleRate) {
    NumChannels=2;
    Interval=1.f/FMath::Max(1,SampleRate);
    return true;
}

void UFightAudio::PlayCue(fl::Cue Cue) {
    SynthCommand([this,Cue] {
        float Gain=fl::sat(Cue.gain);
        Voices[NextVoice]={Cue.effect,Gain*(1-Cue.pan),Gain*(1+Cue.pan)};
        NextVoice=(NextVoice+1)%8;
    });
}

int32 UFightAudio::OnGenerateAudio(float* Output,int32 Samples) {
    for(int32 Index=0;Index+1<Samples;Index+=2) {
        Seed=1664525u*Seed+1013904223u;
        float Noise=(Seed>>8)/8388608.f-1.f;
        float Left=0,Right=0;
        for(auto& Voice:Voices) if(Voice.effect!=fl::Silence) {
            float Value=Voice.next(Interval,Noise);
            Left+=Value*Voice.left;
            Right+=Value*Voice.right;
        }
        Output[Index]=FMath::Clamp(Left,-.97f,.97f);
        Output[Index+1]=FMath::Clamp(Right,-.97f,.97f);
    }
    return Samples;
}
