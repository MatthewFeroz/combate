#pragma once
#include "Game.hpp"

namespace fl {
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

inline bool soundEnabled(const Game& game) {
    return !game.muted&&game.panel!=Studio&&game.panel!=Title&&game.panel!=Select&&game.panel!=Lobby;
}

struct RingsideMix {
    struct StrikeVoice {
        Voice base;
        Region site=None;
        float power=0,crack=0,low=0,mid=0,bass=0;
        float next(float step,float noise) {
            float original=base.next(step,noise);
            if(site==None||base.effect==Silence) return original;
            float t=base.age;
            bool torso=site==Torso;
            low+=sat(step*3200)*(noise-low);
            mid+=sat(step*14200)*(noise-mid);
            float edge=mid-low;
            float attack=1-std::exp(-780*t);
            float pitch=(torso?49.f:site==Skull?69.f:59.f)+74*std::exp(-65*t);
            bass+=2*pi*pitch*step;
            float weight=std::sin(bass)+.24f*std::sin(1.96f*bass+.3f);
            float drive=attack*std::exp(-(torso?12.f:17.f)*t);
            float body=drive*(.68f*weight+1.55f*low);
            float snap=(edge*1.35f+.35f*noise)*std::exp(-(torso?102.f:76.f)*t);
            float split=0;
            if(crack>0) {
                float pop=std::exp(-sq((t-.014f)*310))+.63f*std::exp(-sq((t-.030f)*420));
                split=crack*pop*(1.05f*edge+.33f*std::sin(2*pi*376*t));
            }
            float air=torso?2.35f*edge*ramp(.039f,.090f,t)*std::exp(-8.8f*t)*(1-ramp(.35f,.51f,t)):0;
            return .8f*original+power*(body+snap+air)+split;
        }
    } voices[8]{};
    uint32_t seed=5521;
    int cursor=0;
    float ringing=0,age=0,phase=0,shade[2]{};
    void start(Cue cue) {
        if(cue.effect==Silence) return;
        float gain=sat(cue.gain);
        auto& voice=voices[cursor++];
        cursor%=std::size(voices);
        voice={};
        voice.base={cue.effect,gain*(1-cue.pan),gain*(1+cue.pan)};
        if(cue.region==None||(cue.effect!=Strike&&cue.effect!=Fracture)) return;
        voice.site=cue.region;
        voice.power=.44f+.56f*ramp(7,43,cue.impulse);
        if(cue.region==Torso) voice.crack=ramp(30,51,cue.impulse);
        if(cue.region==Skull&&cue.impulse>42) {
            ringing=std::max(ringing*(1-ramp(.14f,.85f,age)),ramp(42,58,cue.impulse));
            age=0;
        }
    }
    static float protect(float x) {
        float excess=std::abs(x)-.72f;
        return excess>0?std::copysign(.72f+.24f*excess/(.24f+excess),x):x;
    }
    void render(float* out,int samples,float step) {
        for(int i=0;i+1<samples;i+=2) {
            seed=1664525u*seed+1013904223u;
            float noise=(seed>>8)/8388608.f-1.f;
            float pair[2]{};
            for(auto& v:voices) if(v.base.effect!=Silence) {
                float sample=v.next(step,noise);
                pair[0]+=sample*v.base.left;
                pair[1]+=sample*v.base.right;
            }
            if(ringing>0) {
                age+=step;
                float envelope=ringing*ramp(.027f,.091f,age)*(1-ramp(.14f,.85f,age));
                phase+=step*(1420+54*std::exp(-8*age));
                phase-=std::floor(phase);
                float tone=.019f*std::sin(2*pi*phase)*envelope;
                for(int ch:{0,1}) {
                    shade[ch]+=sat(5600*step)*(pair[ch]-shade[ch]);
                    pair[ch]=mix(pair[ch],shade[ch]*.58f,.68f*envelope)+tone;
                }
                if(age>=.85f) ringing=0;
            }
            out[i]=protect(pair[0]);
            out[i+1]=protect(pair[1]);
        }
        if(samples%2) out[samples-1]=0;
    }
};
}
