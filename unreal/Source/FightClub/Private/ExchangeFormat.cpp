#include "ExchangeFormat.h"
#include <bit>
#include <type_traits>

namespace fl {
namespace {
struct ExchangeCodec {
    std::vector<uint32_t>& words;
    bool loading,valid=true;
    size_t cursor=0;
    uint32_t format;
    ExchangeCodec(std::vector<uint32_t>& data,bool reading,uint32_t schema=ExchangeFormat::version)
        :words(data),loading(reading),format(schema) {}

    uint32_t word(uint32_t value) {
        if(!loading) words.push_back(value);
        if(cursor>=words.size()) {valid=false;return 0;}
        return words[cursor++];
    }
    void field(int& v) {v=std::bit_cast<int>(word(std::bit_cast<uint32_t>(v)));valid&=v>=-100000000&&v<=100000000;}
    void field(unsigned& v) {v=word(v);}
    void field(uint16_t& v) {auto n=word(v);valid&=n<=UINT16_MAX;v=uint16_t(n);}
    void field(float& v) {v=std::bit_cast<float>(word(std::bit_cast<uint32_t>(v)));valid&=std::isfinite(v)&&std::abs(v)<1.e6f;}
    void field(bool& v) {auto n=word(v);valid&=n<=1;v=n!=0;}
    template<class T> void choice(T& v,int max) {
        auto n=word(uint32_t(v));
        if(n>uint32_t(max)) {valid=false;return;}
        v=static_cast<T>(n);
    }
    void field(Move& v) {choice(v,MoveCount-1);}
    void field(Site& v) {choice(v,SiteCount);}
    void field(Route& v) {choice(v,OneTwoOne);}
    void field(Result& v) {choice(v,Clash);}
    void field(Region& v) {choice(v,None);}
    template<class... T> void fields(T&... values) {(field(values),...);}
    template<class T,size_t N> void field(std::array<T,N>& items) {for(auto& item:items) field(item);}
    template<class T,size_t N> void field(T (&items)[N]) {for(auto& item:items) field(item);}
    void field(Vec& v) {fields(v.x,v.y,v.z);}
    void field(Basis& b) {fields(b.x,b.y,b.z);}
    void field(Tuning& t) {
        field(t.value);
        for(int i=0;i<Tuning::Count;i++) {
            auto r=Tuning::ranges[i];
            valid&=t.value[i]>=r.low&&t.value[i]<=r.high&&(t.value[i]-r.low)%r.step==0;
        }
        if(format>=13) for(const auto& action:moves) if(isStrike(action.id)) {
            auto& edit=t.edits[action.id];
            MoveNumbers numbers=edit.changed()?edited(action.id,edit):MoveNumbers{};
            field(numbers);
            if(!loading||numbers==MoveNumbers{}) continue;
            for(int part=0;part<MoveEdit::Count;part++) valid&=numbers[part]>=std::max(1,MoveEdit::ranges[part].floor)&&numbers[part]<=massScale;
            if(valid) edit=editTo(action.id,numbers);
        }
    }
    void field(Pose& p) {fields(p.at,p.rotation,p.expansion,p.grip,p.fingerLoss,p.forefoot,p.post,p.knuckles);}
    void field(Footwork& f) {fields(f.direction,f.held,f.window,f.burst,f.firm);}
    void field(FootPlant& f) {fields(f.position,f.heading,f.origin,f.destination,f.startHeading,f.endHeading,f.phase,f.duration,f.rise,f.walking);}
    void field(Body& b) {fields(b.trauma,b.fingers,b.adrenaline,b.pain,b.surge,b.recent);}
    void field(StringInput& s) {fields(s.route,s.next,s.finish,s.contact);}
    void field(Stain& s) {fields(s.origin,s.normal,s.trail,s.volume,s.frame);}
    void field(Bleed& b) {fields(b.supply,b.bead,b.velocity);}
    void field(Reaction& r) {fields(r.bend,r.spin,r.release);}
    void field(Doll& d) {
        fields(d.thrownBy,d.landingDamage,d.landingImpulse,d.brace,d.riseFrom,
               d.center,d.velocity,d.heading,d.aim,d.shoes,d.hands,d.shoeSpeed,d.handSpeed,d.deflection,
               d.deflectionSpeed,d.landed,d.active,d.pinUsed,d.timer,d.ground,d.angle,d.angularSpeed,d.roll,
               d.rollTime,d.rollSign,d.escape,d.origin,d.start);
        if(format>=3) {
            fields(d.rollLane,d.rollBuffer,d.rising);
            bool lengthwise=format>=7&&(d.rollLane==Left||d.rollLane==Right);
            valid&=(d.rollLane==0||d.rollLane==Near||d.rollLane==Far||lengthwise)&&d.rollBuffer>=0&&d.rollBuffer<=10;
        }
        if(format>=10) {
            field(d.riseBuffer);
            valid&=d.riseBuffer<=11;
        }
        if(format>=11) fields(d.impactAge,d.pain,d.painSide);
        if(format>=7) {
            fields(d.riseTap,d.tapWindow);
            valid&=(d.riseTap==0||d.riseTap==Left||d.riseTap==Right)&&d.tapWindow>=0&&d.tapWindow<=10;
        }
    }
    void field(Quat& q) {fields(q.v,q.w);}
    void field(RagdollPart& p) {fields(p.at,p.speed,p.spin,p.turn);}
    void field(Ragdoll& r) {fields(r.part,r.socket,r.slack,r.sink,r.age,r.quiet,r.live);}
    void field(Fighter& f) {
        fields(f.body,f.punches,f.reaction,f.stains,f.cuts,f.id,f.pos,f.velocity,f.forward,f.aim,f.contactPoint,
            f.contactKnee,f.contactElbow,f.shinCarry,f.jabDeflection,f.contactShoe,f.freeClinchElbow,
            f.freeClinchWrist,f.feet,f.footwork,f.limp,f.weightShift,f.stepDistance,f.moveRange,f.contactAge,
            f.reactionAge,f.lowAngle,f.kneeRelease,f.clinchReach,f.tripTurn,f.tripFoldTicks,f.tripFoldDepth,
            f.tripFoldAcross,f.duck,f.block,f.legCheck,f.vitality,f.balance,f.recoverable,f.twist,f.recoil,
            f.stumble,f.lean,f.movePower,f.breathPhase,f.neckSnap,f.swayBack,f.injuryDelay,f.stateAge,f.stun,
            f.stunTotal,f.guardStun,f.regen,f.buffer,f.move,f.pending,f.interruptedMove,f.input,f.pressed,
            f.connected,f.guarding,f.wasCounter,f.fromClinch,f.shoeObstructed,f.earlyKneePlant,f.recoverPushPivot,
            f.doll,f.pose,f.interrupted);
        if(format>=2) field(f.rebound);
        if(format>=3) field(f.enterTurn);
        if(format>=4) {
            field(f.sweat);
            valid&=f.sweat>=0&&f.sweat<=1;
        }
        if(format>=6) field(f.gripLackedSupport);
        if(format>=8) field(f.ragdoll);
        if(format>=12) fields(f.wristShift,f.elbowShift);
        valid&=f.id>=0&&f.id<2&&f.stateAge>=0&&length2(f.pos)<10000;
    }
    void field(Impact& h) {
        fields(h.result,h.move,h.region,h.attacker,h.frame,h.advantage,h.damage,h.impulse,h.point,h.site,
               h.fraction,h.route,h.stunFrames,h.hits,h.gap,h.totalDamage,h.trap,h.travel,h.strikingPart,
               h.guardPart,h.shoe,h.localDamage);
        if(format>=5) fields(h.unsupported,h.staminaLoss,h.stringDamage);
        valid&=h.attacker>=0&&h.attacker<2;
    }
    void field(Drop& d) {fields(d.position,d.velocity,d.radius,d.frame);}
    void field(Tie& t) {
        fields(t.choice,t.owner,t.age,t.move,t.anchor,t.direction,t.priorRoot,
               t.origin,t.heading,t.soles,t.entryVelocity);
        valid&=t.owner>=-1&&t.owner<2;
    }
    void field(Pin& p) {
        fields(p.owner,p.age,p.lane,p.bridgeAge,p.releasing,p.escaping,p.posted,p.pressure,p.bridge,
               p.origin,p.destination,p.heading);
        valid&=p.owner>=-1&&p.owner<2;
    }
    void field(Fight& f) {
        fields(f.tuning,f.player,f.drops,f.nextDrop,f.flowing,f.frame,f.freeze,f.winner,f.finishAge,f.serial,
               f.last,f.trade,f.lastContact,f.tie,f.gripAge,f.pin,f.axis);
        if(format>=4) {
            fields(f.spray,f.nextSpray);
            valid&=f.nextSpray>=0;
        }
        if(format>=5) field(f.infiniteHealth);
        if(format>=9) field(f.follow);
        valid&=f.winner>=-1&&f.winner<=2&&f.frame>=0&&f.nextDrop>=0;
    }
    bool transfer(Exchange& take,const Rig* rigs) {
        int count=take.length();
        fields(count,take.marker,take.mode,take.round);
        if(!valid||count<1||count>Exchange::capacity||take.marker<0||take.marker>count||
           take.mode<0||take.mode>2||take.round<1) return false;
        if(loading) {
            take.inputs.resize(count);
            take.recorded.resize(count+1);
        }
        if(int(take.recorded.size())!=count+1) return false;
        for(auto& input:take.inputs) {
            fields(input.first,input.second,input.restartLoop,input.timeout);
            if(format>=2) field(input.clearFootwork);
        }
        for(auto& fight:take.recorded) {
            field(fight);
            if(!valid||(fight.infiniteHealth&&take.mode!=0)||fight.infiniteHealth!=take.recorded.front().infiniteHealth) return false;
            if(loading) {
                fight.rigs=rigs;
                fight.tune(fight.tuning);
            }
            for(int i:{0,1}) if(fight.player[i].id!=take.recorded.front().player[i].id) return false;
        }
        return cursor==words.size()&&words.size()*sizeof(uint32_t)<=ExchangeFormat::maxBytes;
    }
};
}

bool ExchangeFormat::write(Exchange& take,std::vector<uint32_t>& data) {
    data.clear();
    data.reserve((take.recorded.size()+1)*sizeof(Fight)/4);
    return ExchangeCodec{data,false}.transfer(take,nullptr);
}

uint32_t ExchangeFormat::digest(const Fight& fight) {
    std::vector<uint32_t> words;
    words.reserve(sizeof(Fight)/4);
    Fight copy=fight;
    ExchangeCodec{words,false}.field(copy);
    uint64_t hash=0xcbf29ce484222325ull;
    for(uint32_t word:words) {
        hash=(hash^word)*0x100000001b3ull;
        hash^=hash>>29;
    }
    return uint32_t(hash^(hash>>32));
}

bool ExchangeFormat::read(Exchange& take,std::vector<uint32_t>& data,const Rig* rigs,uint32_t revision) {
    Exchange decoded;
    if(!rigs||revision<1||revision>version||!ExchangeCodec{data,true,revision}.transfer(decoded,rigs)) return false;
    take=std::move(decoded);
    return true;
}
}
