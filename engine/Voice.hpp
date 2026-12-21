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
    return !game.muted&&game.panel!=Studio&&game.panel!=Title&&game.panel!=Select;
}

struct Landing {
    float age=-1,hard=0,left=0,right=0,tune=1,flat=0;
    float low=0,mid=0,soft=0,sub=0,ring[7]{};
    void start(const Cue& cue,uint32_t seed) {
        *this={};
        age=0;
        hard=sat(cue.hardness);
        left=cue.gain*(1-.6f*cue.pan);
        right=cue.gain*(1+.6f*cue.pan);
        tune=.94f+.12f*float(seed>>24)/255.f;
        flat=cue.region==Torso?1.f:0.f;
    }
    float foam() const {
        float press=(1-std::exp(-210*age))*std::exp(-(flat?21.f:15.f)*age);
        float weight=std::sin(sub)*.74f*press;
        float give=low*4.2f*(1-std::exp(-160*age))*std::exp(-25*age);
        float palm=ramp(.006f,.013f,age)*std::exp(-44*std::max(0.f,age-.013f));
        float breath=low*1.5f*std::exp(-sq((age-.115f)*17));
        return weight+give+(soft-low)*(2.5f+1.2f*flat)*palm+breath;
    }
    float boards(float step,float noise) {
        static constexpr float pitch[]={94,163,241,388,571,883,1420};
        static constexpr float level[]={.44f,.46f,.40f,.31f,.21f,.13f,.08f};
        static constexpr float decay[]={13,15,19,27,39,56,82};
        static constexpr float knock[]={0,.043f,.097f,.171f};
        static constexpr float force[]={1,.46f,.30f,.15f};
        float body=0;
        for(int mode=0;mode<7;++mode) {
            ring[mode]+=2*pi*pitch[mode]*tune*(flat?1.19f:1.f)*step;
            float drive=0;
            for(int hit=0;hit<4;++hit) if(age>=knock[hit]) {
                float t=age-knock[hit];
                drive+=force[hit]*(hit?ramp(0,5,float(mode)):1.f)*(1-std::exp(-2600*t))*std::exp(-decay[mode]*t);
            }
            body+=level[mode]*std::sin(ring[mode])*drive;
        }
        float crack=0;
        for(int hit=0;hit<4;++hit) if(age>=knock[hit]) crack+=force[hit]*std::exp(-(hit?230.f:125.f)*(age-knock[hit]));
        float rattle=ramp(.05f,.10f,age)*std::exp(-9*age)*std::max(0.f,std::sin(2*pi*31*tune*age));
        float boom=.46f*std::sin(sub*1.27f)*(1-std::exp(-900*age))*std::exp(-8*age);
        return boom+.80f*body+(noise-mid)*1.25f*crack+(mid-low)*2.9f*crack+(mid-low)*.62f*rattle*rattle;
    }
    float next(float step,float noise) {
        if(age<0) return 0;
        age+=step;
        if(age>(hard>0?1.1f:.6f)) {age=-1;return 0;}
        low+=sat(step*1150)*(noise-low);
        mid+=sat(step*11500)*(noise-mid);
        soft+=sat(step*4600)*(mid-soft);
        sub+=2*pi*tune*(39+34*std::exp(-34*age))*step;
        float out=0;
        if(hard<1) out+=(1-hard)*foam();
        if(hard>0) out+=hard*boards(step,noise);
        return out;
    }
};

struct Hall {
    static constexpr int combs[]={1687,1931,2053,2251},passes[]={347,113};
    float line[4][2400]{},diffuse[2][400]{},damp[4]{};
    int at[4]{},turn[2]{};
    float left=0,right=0,quiet=1;
    void next(float send) {
        if(send!=0) quiet=0;
        else if(quiet>1.6f) {left=right=0;return;}
        quiet+=1.f/48000;
        float sum[2]{};
        for(int i=0;i<4;++i) {
            float& cell=line[i][at[i]];
            float out=cell;
            damp[i]+=.42f*(out-damp[i]);
            cell=send+.76f*damp[i];
            if(++at[i]==combs[i]) at[i]=0;
            sum[i&1]+=out;
        }
        for(int ch:{0,1}) {
            float& cell=diffuse[ch][turn[ch]];
            float held=cell;
            cell=sum[ch]+.6f*held;
            sum[ch]=held-.6f*cell;
            if(++turn[ch]==passes[ch]) turn[ch]=0;
        }
        left=sum[0];right=sum[1];
    }
};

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
    Landing landings[4]{};
    Hall hall;
    uint32_t seed=5521;
    int cursor=0,fall=0;
    float ringing=0,age=0,phase=0,shade[2]{};
    void start(Cue cue) {
        if(cue.effect==Silence) return;
        float gain=sat(cue.gain);
        if(cue.effect==Ground) {
            landings[fall++].start(cue,seed*2654435761u);
            fall%=std::size(landings);
            return;
        }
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
            float room=0;
            for(auto& landing:landings) if(landing.age>=0) {
                float sample=landing.next(step,noise);
                pair[0]+=sample*landing.left;
                pair[1]+=sample*landing.right;
                room+=sample*(landing.left+landing.right)*mix(.004f,.085f,landing.hard);
            }
            hall.next(room);
            pair[0]+=hall.left;
            pair[1]+=hall.right;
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
