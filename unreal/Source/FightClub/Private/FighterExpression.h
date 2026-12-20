#pragma once
#include "Game.hpp"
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
    const auto& player=fight.player[slot];
    if(player.vitality<=0) return current;
    if(player.punches.route>FirstJab&&isPunch(player.move)&&player.stateAge<player.start(player.move)) {
        int priorFrame=fight.frame-player.stateAge;
        float carry=1;
        for(int back=std::max(1,player.stateAge);back<=available;back++) {
            const auto& prior=previous(back);
            if(prior.frame>priorFrame) continue;
            if(prior.frame==priorFrame) carry=faceTension(prior,slot);
            break;
        }
        return mix(carry,current,ramp(0,player.start(player.move),player.stateAge));
    }
    if(!available) return current;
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
    float tension=0,relax=0,flinch=0,side=0,brow=0,lift=0,nostrils=0,corner=0,press=0,jaw=0;
    float grit=0,snarl=0,stretch=0;
    struct Eye {
        float shut=0,wide=0,tight=0,cheek=0;
        bool operator==(const Eye&) const=default;
    } eye[2];
    bool operator==(const FaceResponse&) const=default;
};

inline bool wetLid(const Fighter& player,const Rig& rig,int side) {
    Vec eye=rig.bind[Head]+rig.eye(side);
    for(size_t i=0;i<player.cuts.size();i++) {
        const auto& cut=player.cuts[i];
        const auto& mark=player.stains[i];
        if((cut.supply<=0&&cut.bead<=0)||mark.volume<1||mark.normal.z<.35f) continue;
        Vec offset=eye-mark.origin;
        float depth=dot(offset,mark.normal);
        if(depth<-.04f||depth>.035f) continue;
        Vec flat=offset-mark.normal*depth;
        Vec trail=mark.trail-mark.normal*dot(mark.trail,mark.normal);
        float along=sat(dot(flat,trail)/std::max(length2(trail),1.e-8f));
        float radius=std::min(.021f,.0014f+.0017f*std::sqrt(mark.volume));
        float width=radius*(1-.42f*along*sat(length(trail)/radius));
        Vec gap=flat-trail*along;
        if(sq(gap.x/(width+.009f))+sq(gap.y/(width+.003f))+sq(gap.z/width)<1) return true;
    }
    return false;
}

struct FaceMotion {
    float squeeze=0,side=0,eyes=0,startle=0,gasp=0,clench=0,wind=0;
    void receive(const Fighter& target,const Impact& hit,int age) {
        Region zone=strikeRegion(hit);
        if(zone==None) return;
        float load=ramp(0,13,hit.impulse)*(.42f+.58f*ramp(11,41,hit.impulse));
        bool body=zone==Torso,head=zone==Skull;
        float force=load*(zone==Base?.74f:1.f);
        auto pulse=[&](float start,float peak,float hold,float end) {
            return force*ramp(start,peak,age)*(1-ramp(hold,end,age));
        };
        float pinch=body?pulse(4,10,16,31):pulse(-1,3,10,24);
        if(pinch>squeeze) {
            squeeze=pinch;
            side=hit.site==LeftEye?1.f:hit.site==RightEye?-1.f:
                -dot(hit.travel,target.interrupted.rotation[Head].x);
        }
        if(body) {
            startle=std::max(startle,pulse(-1,3,5,10));
            gasp=std::max(gasp,pulse(-1,4,10,23));
        } else if(head) {
            startle=std::max(startle,.62f*pulse(9,14,16,24));
            gasp=std::max(gasp,.63f*pulse(4,10,14,25));
        }
        eyes=std::max(eyes,body?.96f*pulse(5,10,13,20):pulse(-1,2,head?7:4,head?13:10));
        clench=std::max(clench,body?pulse(13,21,26,40):pulse(-1,3,head?6:12,head?12:25));
        wind=std::max(wind,pulse(1,12,36,106));
    }
};

template<typename Previous>
FaceResponse expression(const Fight& fight,int slot,int available,Previous previous) {
    const auto& player=fight.player[slot];
    const auto& rig=fight.rigs[player.id];
    FaceResponse face;
    face.tension=transitionTension(fight,slot,available,previous);
    FaceMotion motion;
    float reflex[2]{},irritation[2]{};
    bool wet[2]{};
    for(int back=0;back<=std::min(106,available);back++) {
        const auto& sample=back?previous(back):fight;
        if(!sample.serial) break;
        const auto& target=sample.player[slot];
        if(sample.last.frame+1==sample.frame&&(back==available||previous(back+1).serial!=sample.serial)) {
            const auto& hit=sample.last.attacker!=slot?sample.last:sample.trade;
            if(hit.attacker!=slot) motion.receive(target,hit,back);
        }
        if(back>39) continue;
        for(int side:{0,1}) {
            bool now=wetLid(target,rig,side);
            if(now) irritation[side]=std::max(irritation[side],1-ramp(0,12,back));
            if(wet[side]&&!now) {
                float age=back-1;
                float first=ramp(-1,2,age)*(1-ramp(4,10,age));
                float second=ramp(12,15,age)*(1-ramp(16,23,age));
                reflex[side]=std::max(reflex[side],first+.86f*second);
            }
            wet[side]=now;
        }
    }
    bool stopped=player.vitality<=0;
    float relax=stopped?ramp(0,12,fight.finishAge):0;
    float brace=face.tension;
    float strain=sat(1-player.balance*.01f+.54f*player.body.felt()+.27f*player.body.adrenaline);
    float breath=.5f+.5f*std::sin(player.breathPhase);
    float heave=sat(.67f*strain+.65f*motion.wind);
    float landing=landingFlinch(fight,slot);
    float guard=player.guardStun?.27f*ramp(0,2,player.reactionAge)*(1-ramp(3,9,player.reactionAge)):0;
    float pain=std::max({motion.squeeze,landing,guard});
    float gasp=std::max(motion.gasp,.56f*landing);
    float effort=sat(.18f+.58f*brace+.26f*heave+.71f*pain);
    float blink=std::max(blinkAt(fight.frame,player.id,slot),std::max(motion.eyes,landing));
    if(stopped) blink=std::max(blink,ramp(0,3,fight.finishAge));
    face.relax=relax;
    face.flinch=std::max(pain,.75f*gasp);
    face.side=motion.side;
    face.lift=motion.startle*(1-blink);
    face.brow=effort*(1-.9f*face.lift);
    face.nostrils=sat((.08f+.53f*heave+.23f*brace)*breath+.39f*pain+.52f*gasp);
    face.corner=.16f*effort+.27f*pain;
    face.grit=sat(motion.clench+.48f*brace)*(1-gasp);
    face.press=.38f*brace*(1-pain)*(1-gasp);
    face.snarl=sat(.66f*pain+.24f*face.grit+.09f*brace);
    face.stretch=sat(.45f*face.grit+.23f*pain+.33f*gasp);
    float pant=(.025f+.07f*heave+(.025f+.22f*heave)*breath)*(1-.9f*brace);
    float jaw=pant*(1-.86f*face.grit)+(.73f-.32f*pant)*gasp+.055f*pain;
    face.jaw=mix(sat(jaw),.24f,relax);
    for(int i:{0,1}) {
        auto& eye=face.eye[i];
        float injury=ramp(20,100,player.body.trauma[i?RightEye:LeftEye]);
        float bias=(i?-1:1)*face.side;
        eye.shut=std::max({blink,injury,reflex[i],.53f*reflex[1-i]});
        eye.wide=face.lift*(1-eye.shut)*(1-irritation[i]);
        eye.tight=sat(.52f*face.brow+.25f*heave+.27f*pain+.28f*irritation[i])*(1-eye.wide);
        eye.cheek=sat((.24f*brace+(.7f+.26f*bias)*pain+.12f*heave)*(1-relax)+.28f*injury+.23f*irritation[i]);
    }
    return face;
}

inline FaceResponse recordedExpression(const std::vector<Fight>& frames,int tick,int slot) {
    return expression(frames[tick],slot,tick,[&](int back)->const Fight& {return frames[tick-back];});
}

inline FaceResponse liveExpression(const Game& game,int slot) {
    if(game.panel==Studio) return recordedExpression(game.studio.frames(),game.studio.position,slot);
    return expression(game.fight,slot,game.available,[&](int back)->const Fight& {return game.past(back);});
}
}
