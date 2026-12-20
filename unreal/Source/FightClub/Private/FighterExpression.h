#pragma once
#include "Fight.hpp"
#include <vector>

namespace fl {
inline float blinkAt(int frame,int fighter,int slot) {
    int period=fighter?239:211;
    constexpr int offset[]={0,21,-12,7,-18,14,-6};
    int cycle=frame/period;
    int close=(fighter==slot?151:65)+offset[(cycle+slot*3+fighter)%std::size(offset)];
    float tick=float(frame%period-close);
    return ramp(-3,0,tick)*(1-ramp(1,6,tick));
}

inline float matTime(const Fight& fight,int slot) {
    const auto& fall=fight.player[slot].doll;
    if(!fall.pinUsed) return fall.ground;
    if(fight.pin.owner<0) return 1.f;
    return fall.ground+float(fight.pin.age+2*fight.pin.releasing)/ticksPerSecond;
}

inline float grappleEffort(const Fight& fight,int slot) {
    const auto& player=fight.player[slot];
    const auto& other=fight.player[1-slot];
    if(player.vitality<=0) return 0;
    const auto& pin=fight.pin;
    const auto& tie=fight.tie;
    const auto& contact=fight.lastContact;
    int since=fight.frame-contact.frame-1;
    if(tie.owner>=0) {
        float hold=ramp(0,7,since);
        float lift=tie.move==Clinch?0:ramp(0,tie.duration()*.6f,tie.age);
        return tie.owner==slot?1-(.51f-.36f*lift)*hold:(.36f+.18f*lift)*hold;
    }
    if(contact.result==Broken&&!player.doll.active&&!other.doll.active)
        return (contact.attacker==slot?.66f:.36f)*(1-ramp(0,10,since));
    if(player.fromClinch||other.fromClinch) {
        auto& knee=player.fromClinch?player:other;
        return (player.fromClinch?.49f:.36f)*(1-ramp(0,9,knee.stateAge));
    }
    float effort=0;
    if(player.doll.active&&player.doll.thrownBy!=Idle)
        effort=(.54f+.26f*player.doll.brace)*(1-ramp(.035f,.27f,matTime(fight,slot)));
    if(other.doll.active&&other.doll.thrownBy!=Idle&&!other.doll.pinUsed)
        effort=std::max(effort,.85f*(1-ramp(0,.21f,other.doll.timer)));
    if(pin.owner<0) return effort;
    float bridge=std::abs(pin.bridge);
    float load=pin.owner==slot?.18f+.43f*pin.pressure+.20f*bridge:.16f+.16f*pin.pressure+.59f*bridge;
    return std::max(effort,ramp(0,Pin::entry,pin.age)*load);
}

inline float landingFlinch(const Fight& fight,int slot) {
    const auto& player=fight.player[slot];
    const auto& fall=player.doll;
    if(!fall.active||fall.thrownBy==Idle||player.vitality<=0||fall.ground<0) return 0;
    float load=sat(fall.landingImpulse/(player.stats().kg*4.5f))*(1-.45f*fall.brace);
    float age=matTime(fight,slot);
    return load*ramp(0,.05f,age)*(1-ramp(.07f,.29f,age));
}

inline float faceTension(const Fight& fight,int slot) {
    const auto& p=fight.player[slot];
    float strike=p.move==Idle?0:ramp(0,p.start(p.move),p.stateAge)*ramp(0,10,p.remaining());
    return std::max(strike,grappleEffort(fight,slot));
}

template<typename Previous>
float transitionTension(const Fight& fight,int slot,int available,Previous previous) {
    float current=faceTension(fight,slot);
    if(!available||fight.player[slot].vitality<=0) return current;
    const auto& contact=fight.lastContact;
    if(contact.result!=Grabbed&&contact.result!=Broken) return current;
    int elapsed=fight.frame-contact.frame;
    constexpr int blendTicks=7;
    if(elapsed<1||elapsed>=blendTicks) return current;
    for(int back=elapsed;back<=available;back++) {
        const Fight& start=previous(back);
        if(start.frame>contact.frame) continue;
        if(start.frame==contact.frame)
            return mix(faceTension(start,slot),current,ramp(0,blendTicks,elapsed));
        break;
    }
    return current;
}

inline float recordedTension(const std::vector<Fight>& frames,int tick,int slot) {
    return transitionTension(frames[tick],slot,tick,[&](int back)->const Fight& {return frames[tick-back];});
}

struct FaceResponse {
    float relax,shut,flinch,side,brow,nostrils,corner,press,jaw;
    bool operator==(const FaceResponse&) const=default;
};

inline FaceResponse faceResponse(const Fight& fight,int slot,float tension) {
    const auto& player=fight.player[slot];
    bool stopped=player.vitality<=0;
    float age=stopped?fight.finishAge:player.reactionAge;
    float relax=stopped?ramp(0,12,age):0;
    float response=stopped?1.f:sat(player.recoil+player.reaction.release);
    float landing=landingFlinch(fight,slot);
    float flinch=std::max(landing,response*ramp(0,2,age)*(1-ramp(4,17,age)));
    float shut=stopped?ramp(0,3,age):std::max(blinkAt(fight.frame,player.id,slot),flinch);
    const auto& hit=fight.trade.damage>0&&fight.trade.attacker!=slot?fight.trade:fight.lastContact;
    bool received=hit.attacker!=slot&&hit.damage>0&&fight.frame-hit.frame<20;
    float winded=received&&hit.region==Torso?flinch:landing;
    float side=0;
    if(received&&hit.region==Skull)
        side=hit.site==LeftEye?1.f:hit.site==RightEye?-1.f:-dot(hit.travel,player.interrupted.rotation[Head].x);
    float effort=sat(.18f+.43f*tension+.24f*player.body.felt()+.5f*flinch);
    float fatigue=sat(1-player.balance*.01f+.4f*player.body.felt());
    float breath=.5f+.5f*std::sin(player.breathPhase);
    float nostrils=breath*(.08f+.38f*fatigue+.16f*grappleEffort(fight,slot));
    float press=.46f*tension*(1-landing);
    float jaw=(.025f+(.025f+.16f*fatigue)*breath)*(1-tension)+.23f*flinch+.21f*winded;
    return {relax,shut,flinch,side,effort,nostrils,.16f*effort+.24f*winded,press,mix(jaw,.24f,relax)};
}
}
