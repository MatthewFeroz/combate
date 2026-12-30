#include "Deform.hpp"
#include "Fight.hpp"
#include "JabContact.hpp"
#include "Motion.hpp"
#include <optional>

namespace fl {
Phase Fighter::phaseAt(int age) const {
    if (vitality<=0||body.stopped()) return Finished;
    if (doll.active) return Falling;
    if (stun) return Stunned;
    if (guardStun) return Shield;
    if (move!=Idle) {
        if (age<start(move)) return Windup;
        return age<start(move)+active(move) ? Live : Return;
    }
    return guarding ? Shield : duck>.5f ? Crouched : Free;
}
void Fight::reset(const Rig *models,float distance,bool swapped) {
    reset(models,distance,{int(swapped),int(!swapped)});
}
void Fight::reset(const Rig *models,float distance,std::array<int,2> lineup) {
    *this=Fight{};
    rigs=models;
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        fighter.id=lineup[index];
        fighter.breathPhase=fighter.id?2.46f:-.57f;
        fighter.forward=index?-right:right;
        fighter.pos=-fighter.forward*(distance*.5f);
    }
    for(int index:{0,1}) {
        auto &other=player[1-index];
        const auto *opposing=player[index].stats().lead==other.stats().lead?nullptr:&other.feet[other.leadSide()/sideStride];
        player[index].plant(distance,true,false,0,opposing);
    }
    for (int index:{0,1}) player[index].pose=animate(index,0);
    alignGaze();
}
bool StringInput::queue(Move request,int age) {
    if(route==Unlinked||finish!=Unlinked||(contact>=0&&age-contact>latest)) return false;
    const PunchStep &step=boxing[next==Unlinked?route:next];
    Route follow=request==Lead?step.jab:request==Drive?step.cross:Unlinked;
    if(follow==Unlinked) return false;
    if(next==Unlinked) next=follow;
    else finish=follow;
    return true;
}
constexpr int grabBuffer=18,choiceBuffer=24,crossGrabFrames=5,freshSteps=5;
static Move clinchChoice(const Fighter &fighter,int press,int lean,bool facesRight) {
    if(!fighter.judoka()) return press&Low?ShortKnee:press&Jab?Hook:Idle;
    if(press&Low) return Sasae;
    if(press&Jab) return BodyDrop;
    if(press&Cross) return HipThrow;
    return press&Kick?ShoulderThrow:throwToward(lean,facesRight);
}
static Move throwGuess(int press,int lean,bool facesRight) {
    if(press&(Jab|Cross)) return HipThrow;
    return press&(Low|Kick)?ShortKnee:throwToward(lean,facesRight);
}
static bool stopsThrow(Move guess,Move move) {
    bool punchable=move==BodyDrop||move==HipThrow;
    if(guess==HipThrow) return punchable;
    return guess==ShortKnee?!punchable:guess==move;
}
static void bufferCommand(Fighter &fighter,uint16_t input,Vec axis,Vec toward,const Tie &tie,int index) {
    const int edge=input&~fighter.input,lean=freshLean(input,fighter.input);
    const bool facesTarget=dot(toward,axis)>0;
    Move request=readMove(edge,input,(input&Throw)?facesTarget:dot(fighter.forward,axis)>0);
    uint16_t again=input&~fighter.input&fighter.pressed&(Left|Right);
    Doll &doll=fighter.doll;
    if(doll.active&&doll.rollTime<0&&(again==Left||again==Right)) {
        doll.rollLane=facingKeys(again,dot(toward,axis)>0);
        doll.rollBuffer=10;
        doll.riseTap=doll.tapWindow=0;
    }
    if(doll.riseBuffer>0) doll.riseBuffer--;
    if(edge&(directions|attacks)) doll.riseBuffer=11;
    fighter.pressed|=edge;
    fighter.input=input;
    if(tie.owner>=0&&tie.move==Clinch) {
        Move choice=tie.owner==index?clinchChoice(fighter,edge,lean,facesTarget):throwGuess(edge,lean,!facesTarget);
        if(choice) {fighter.pending=choice;fighter.buffer=choiceBuffer;}
        return;
    }
    if(isGrab(request)) {
        int early=lean?lean:fighter.footwork.held<=freshSteps?leaning(input):0;
        if(fighter.judoka()) request=(input&Cross)||(isCross(fighter.move)&&fighter.stateAge<=crossGrabFrames)?HipThrow:edge&Kick?ShoulderThrow:edge&Jab?BodyDrop:edge&Low?Sasae:throwToward(early,facesTarget);
        if(!request) request=Clinch;
    } else {
        bool reaching=fighter.move==Clinch&&fighter.phase()!=Return;
        bool waiting=fighter.move!=Clinch&&fighter.buffer&&isGrab(fighter.pending);
        Move choice=reaching||waiting?clinchChoice(fighter,edge,lean,facesTarget):Idle;
        if(choice&&(reaching||isGrab(choice))) {
            fighter.pending=choice;
            if(reaching) fighter.buffer=choiceBuffer;
            return;
        }
        if(reaching) return;
    }
    if(request==Idle) return;
    if(fighter.judoka()&&isGrab(request)&&isCross(fighter.move)&&fighter.punches.route==Unlinked&&fighter.stateAge<=crossGrabFrames) {
        fighter.balance=std::min(100.f,fighter.balance+moves[fighter.move].cost);
        fighter.interrupt();
    }
    if((fighter.connected||fighter.phase()!=Return)&&fighter.punches.queue(request,fighter.stateAge)) {
        fighter.buffer=0;
        return;
    }
    fighter.pending=request;
    fighter.buffer=isGrab(request)?grabBuffer:6;
}
static void shortenClinchStep(Fighter &fighter,const Fighter &opponent) {
    FootPlant &step=fighter.feet[fighter.leadSide()/sideStride];
    const FootPlant &support=opponent.feet[opponent.leadSide()/sideStride];
    if(step.grounded()||!support.grounded()) return;
    if(opponent.start(Round)-opponent.stateAge<=fighter.start(Clinch)+1) return;
    Vec pivot=support.position+support.heading*(.149f*opponent.stats().height/1.8f);
    Vec outward=cross(up,opponent.forward)*opponent.stats().lead;
    float depth=dot(step.destination-pivot,fighter.forward);
    float width=dot(pivot-step.destination,outward);
    float room=dot(pivot-step.position,fighter.forward);
    if(depth<=.04f||width<=0||width>=.24f||room<=.245f) return;
    Vec shift=fighter.forward*(depth+.165f)+outward*std::min(.155f,.27f-width);
    float progress=ease(step.phase);
    step.origin+=shift*(progress/(1-progress));
    step.destination-=shift;
}
static void prepareKneeCounter(Fighter &fighter,const Fighter &opponent) {
    int age=fighter.stateAge;
    if(age>2||opponent.stateAge!=0||(opponent.move!=Round&&opponent.move!=Trip)) return;
    FootPlant &support=fighter.feet[fighter.leadSide()/sideStride];
    float remaining=1-support.phase;
    float landing=age+remaining*support.duration*ticksPerSecond;
    float latest=fighter.start(ShortKnee)-3+1.f/slices;
    if(landing<=6||landing>latest) return;
    float spanSquared=length2(support.destination-support.origin);
    bool retreat=dot(opponent.velocity,unit(opponent.pos-fighter.pos))>=.08f;
    bool chase=opponent.move==Round&&fighter.moveRange>=.72f&&retreat&&spanSquared<sq(.04f);
    bool shortStep=spanSquared<sq(.073f)||length2(flat(support.destination-support.position))<sq(.055f);
    bool shuffle=fighter.moveRange>=.94f&&shortStep&&landing<=fighter.start(ShortKnee)-4;
    if(!chase&&!shuffle) return;
    fighter.earlyKneePlant=true;
    support.duration=(4.5f-age)/(remaining*ticksPerSecond);
}
static float advanceBreath(Fighter &fighter) {
    float effort=(100-fighter.balance)*.01f+.71f*fighter.body.adrenaline+.42f*fighter.body.felt();
    fighter.breathPhase+=((fighter.id?1.86f:2.15f)+1.18f*effort)/ticksPerSecond;
    if(fighter.breathPhase>2*pi) fighter.breathPhase-=2*pi;
    return effort;
}
static Vec movementLine(Vec axis,Vec toTarget) {
    Vec line=unit(toTarget,axis);
    return dot(line,axis)<0?-line:line;
}
static bool intoRingEdge(const Fighter &fighter,Vec axis,Vec toTarget) {
    if(length(fighter.pos)<std::nextafter(ringRadius,0.f)) return false;
    Vec normal=unit(fighter.pos);
    Vec direction=unit(movementInput(fighter.input,movementLine(axis,toTarget)));
    return dot(direction,normal)>0&&std::abs(cross(direction,normal).y)<.00003f;
}
static Vec nearestTrunk(const Fighter &fighter,const Fighter &down) {
    const auto &at=down.pose.at;
    Vec ribs=mix(at[Chest],at[Root],.25f),belly=mix(at[Chest],at[Root],.70f);
    Vec line=flat(belly-ribs);
    return mix(ribs,belly,sat(dot(fighter.pos-ribs,line)/std::max(.0001f,length2(line))));
}
static constexpr float downedClearance=.62f;
static Vec nearestSpine(const Fighter &standing,const Fighter &down) {
    float spread=ramp(.015f,.26f,down.doll.timer)*(1-ramp(.36f,.86f,down.doll.ground));
    Vec spine=down.forward*spread;
    return closest(standing.pos,down.pos-spine*.61f,down.pos+spine*.53f);
}
static float stompStep(const Fighter &fighter,const Fighter &down) {
    float room=length(fighter.pos-nearestSpine(fighter,down))-downedClearance;
    float reach=length(flat(nearestTrunk(fighter,down)-fighter.pos));
    return std::clamp(reach-.66f,0.f,std::clamp(room,0.f,.5f));
}
static bool stompable(const Fighter &fighter,const Fighter &down) {
    if(!down.doll.active||!down.doll.canGroundKick()||down.doll.rollTime>=0) return false;
    Vec trunk=nearestTrunk(fighter,down);
    return trunk.y<Fighter::stompHeight&&length(flat(trunk-fighter.pos))-stompStep(fighter,down)<Fighter::stompReach;
}
bool Fight::canStomp(int index) const {
    const Fighter &owner=player[index];
    return winner<0&&pin.owner<0&&tie.owner<0&&!owner.doll.active&&owner.move==Idle&&!owner.stun&&!owner.guardStun&&stompable(owner,player[1-index]);
}
static Vec downedTarget(const Fighter &fighter,const Fighter &opponent) {
    const auto &at=opponent.pose.at;
    if(fighter.stomp()) return nearestTrunk(fighter,opponent);
    bool right=length2(at[RKnee]-fighter.pos)<length2(at[Knee]-fighter.pos);
    int knee=right?RKnee:Knee;
    return fighter.move==Chop?mix(at[knee],at[knee+1],.6f*fighter.groundBias()):mix(at[knee],at[Root],.23f);
}
static void beginFrame(Fighter &fighter,const Fighter &opponent,const Rig &opponentRig,bool playable,const Tuning &tuning,Vec axis) {
    Body &body=fighter.body;
    if(fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime) fighter.doll.active=false;
    float effort=advanceBreath(fighter);
    fighter.sweat=std::min(1.f,fighter.sweat+(.0015f+.012f*effort-.0008f*fighter.sweat)/ticksPerSecond);
    if (playable) body.tick();
    bool groundGrab=opponent.doll.active&&opponent.doll.ground<Doll::rollLimit&&isGrab(fighter.pending);
    auto &punches=fighter.punches;
    bool link=punches.ready(fighter.stateAge);
    bool fresh=fighter.move==Idle&&fighter.buffer&&!groundGrab;
    if (!fighter.doll.active && playable && !fighter.stun && !fighter.guardStun && (link||fresh)) {
        bool chosen=false;
        if(link) {
            fighter.interrupted=fighter.pose;fighter.reactionAge=0;
            punches={punches.next,punches.finish};
            fighter.move=boxing[punches.route].move;
        } else {
            chosen=moves[fighter.pending].afterClinch;
            fighter.move=chosen?Clinch:fighter.pending;
            if(opponent.doll.canGroundKick()&&isKick(fighter.move)) fighter.move=fighter.move==Round||fighter.move==Push?Round:Chop;
            punches={fighter.move==Lead?FirstJab:Unlinked};
        }
        fighter.stateAge=0; fighter.buffer=chosen?choiceBuffer:0; fighter.connected=false;
        fighter.injuryDelay=body.delay(fighter.move,fighter.leadSide());
        fighter.enterTurn=0;
        if(isGrab(fighter.move)) {
            float angle=math::acos(std::clamp(dot(fighter.forward,unit(opponent.pos-fighter.pos)),-1.f,1.f));
            fighter.enterTurn=int(std::ceil(std::max(0.f,angle-.40f)/.087f));
            fighter.injuryDelay+=fighter.enterTurn;
        }
        fighter.contactAge=-1;
        fighter.contactKnee={};
        fighter.earlyKneePlant=false;
        fighter.shoeObstructed=false;
        fighter.gripLackedSupport=false;
        fighter.interruptedMove=Idle;
        fighter.shinCarry={};
        fighter.rebound={};
        fighter.movePower=(.52f+.48f*ramp(0,53,fighter.balance))*body.power(fighter.move,fighter.leadSide());
        float gap=length(opponent.pos-fighter.pos);
        fighter.moveRange=gap;
        float stepScale=ramp(.58f,1.51f,gap);
        if(fighter.move==Lead) stepScale=ramp(.92f,1.29f,gap);
        if(isCross(fighter.move)) stepScale=ramp(fighter.id?.94f:.88f,1.60f,gap);
        if(fighter.move==Round) stepScale=ramp(.57f,1.17f,gap);
        if(fighter.move==Clinch&&opponent.move==Round) shortenClinchStep(fighter,opponent);
        if(fighter.move==ShortKnee) {
            stepScale=ramp(.605f,.806f,gap);
            constexpr float plantTicks=5.f;
            FootPlant &support=fighter.feet[fighter.leadSide()/sideStride];
            float remaining=1-support.phase;
            float landing=remaining*support.duration*ticksPerSecond;
            bool shuffle=stepScale<1&&length2(support.destination-support.origin)<sq(.073f);
            if(shuffle&&opponent.move==Idle&&!opponent.buffer&&
               landing>plantTicks+1&&landing<=fighter.start(ShortKnee)-4) {
                support.duration=plantTicks/(remaining*ticksPerSecond);
            }
        }
        if(link) stepScale=ramp(.72f,1.23f,gap);
        fighter.stepDistance=moves[fighter.move].step*fighter.movePower*stepScale;
        if(fighter.move==Clinch) {
            float carried=std::max(0.f,dot(fighter.velocity,fighter.forward))*.13f;
            fighter.stepDistance=std::max(0.f,std::min(gap-Tie::settled,Tie::lunge)-carried);
        }
        float face=opponentRig.bind[Head].z+opponentRig.eyeLine.z+.0622f*opponent.stats().height/1.77f;
        fighter.aim=opponent.pos+opponent.forward*face;
        fighter.aim.y=opponentRig.bind[Head].y-(fighter.move==Lead&&!link?.009f:.043f);
        if(fighter.move==Hook&&fighter.fromClinch) fighter.aim=opponent.pose.chin()+up*.03f;
        if(fighter.move==BodyCross) {
            fighter.aim.y=opponentRig.bind[Chest].y-.16f;
            Vec head=opponent.pose.chin();
            fighter.aim=mix(fighter.aim,head-up*.03f,1-ramp(.02f,.22f,head.y-fighter.aim.y));
        }
        fighter.lowAngle=0;
        bool downKick=fighter.move==Round&&opponent.doll.canGroundKick();
        if(fighter.move==Chop||downKick) {
            int lead=opponent.leadSide();
            fighter.aim=opponent.pose.at[Knee+lead];
            if(opponent.doll.active&&opponent.doll.ground>=0) {
                float bias=1-ramp(.75f,1.3f,opponent.doll.ground);
                fighter.lowAngle=bias;
                if(downKick&&stompable(fighter,opponent)) fighter.lowAngle=-std::max(.25f,bias);
                fighter.aim=downedTarget(fighter,opponent);
                if(fighter.stomp()) fighter.stepDistance=stompStep(fighter,opponent);
                if(!fighter.stomp()) fighter.stepDistance+=std::clamp(length(flat(fighter.aim-fighter.pos))-.95f,0.f,.2f);
                auto shorten=[](FootPlant &step,float ticks) {
                    float remaining=step.duration*(1-step.phase)*ticksPerSecond;
                    if(remaining<=ticks) return;
                    float scale=ticks/remaining;
                    Vec current=flat(step.position);
                    step.destination=mix(current,step.destination,scale);
                    step.origin=mix(current,step.origin,scale);
                    step.duration*=scale;
                };
                int front=fighter.leadSide()/sideStride;
                shorten(fighter.feet[front],4);
                if(fighter.stomp()) shorten(fighter.feet[1-front],1);
            }
        }
        if((fighter.move==Round&&!downKick)||linearKick(fighter.move)) fighter.aim=opponent.pose.at[Chest];
        if(fighter.move!=Lead) fighter.velocity*=isKick(fighter.move)?.55f:.82f;
        fighter.balance=std::max(0.f,fighter.balance-moves[fighter.move].cost*tuning.scale(Tuning::Cost));
        fighter.regen=34;
    }
    if (fighter.buffer) fighter.buffer--;
    bool rising=fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime-.11f;
    bool free=playable&&(!fighter.doll.active||rising)&&!fighter.stun&&fighter.move==Idle;
    if(free&&!fighter.doll.active&&!fighter.guardStun) {
        fighter.footwork.read(fighter.input,fighter.balance);
        if(fighter.footwork.burst==10) {
            if(intoRingEdge(fighter,axis,opponent.pos-fighter.pos)) fighter.footwork.rejectBurst();
            else {
                fighter.balance-=4;
                fighter.regen=24;
            }
        }
    } else fighter.footwork={};
    fighter.guarding=free && ((fighter.input&Guard)||fighter.guardStun);
    float low=free && (fighter.input&Duck) ? 1.f:0.f;
    if (fighter.guardStun==0) fighter.duck+=std::clamp(low-fighter.duck,-.18f,.22f);
    bool preparingGuard=playable&&fighter.stun>0&&fighter.stun<=3&&(fighter.input&Guard);
    bool trackingKick=fighter.trackingBodyKick(opponent);
    float guardRate=trackingKick?.20f:fighter.guarding?.66f:.32f;
    fighter.block+=std::clamp(float(fighter.guarding||preparingGuard)-fighter.block,trackingKick?-.125f:-.25f,guardRate);
    float check=0;
    if(free&&opponent.move==Chop&&fighter.feet[1-fighter.leadSide()/sideStride].grounded()) {
        int live=opponent.start(Chop);
        check=fighter.block*fighter.duck*ramp(3,live-1,opponent.stateAge)*(1-ramp(live+1,live+13,opponent.stateAge));
    }
    fighter.legCheck+=std::clamp(check-fighter.legCheck,-.18f,.24f);
    if(fighter.reactionAge>4) {
        fighter.recoil*=.882f; fighter.twist*=.865f; fighter.stumble*=.90f; fighter.lean*=.861f;
        fighter.swayBack*=.91f;fighter.neckSnap*=.853f;
    }
    if (fighter.regen>0) fighter.regen--;
    else if (free) fighter.balance=std::min(100.f,fighter.balance+(fighter.guarding?.23f:.49f)*(1-.51f*body.felt())*(1-.35f*body.peak(Ribs,Pelvis))*tuning.scale(Tuning::Regen));
}
void Fighter::face(Vec offset,float maxTurn) {
    float angle=math::atan2(dot(offset,cross(up,forward)),dot(offset,forward));
    forward=unit(yaw(std::clamp(angle,-maxTurn,maxTurn))*forward);
}
static void advance(Fighter &fighter,Vec axis,Vec toTarget,int slice,bool playable,const Tuning &tuning,bool struck) {
    bool mobile=playable && !fighter.stun && !fighter.guardStun;
    if(mobile&&fighter.move==Idle) {
        Vec span=(fighter.feet[0].position-fighter.feet[1].position)*fighter.stats().lead;
        float direction=dot(toTarget,cross(up,fighter.forward))*fighter.stats().lead;
        float margin=direction>0?dot(span,cross(up,fighter.forward))*fighter.stats().lead-.156f:dot(span,fighter.forward)-.248f;
        fighter.face(toTarget,std::clamp(margin,0.f,.0165f));
    } else if(mobile&&isGrab(fighter.move)&&fighter.stateAge<fighter.start(fighter.move)) {
        fighter.face(toTarget,.025f);
    } else if(mobile&&fighter.stomp()&&fighter.stateAge<Fighter::stompPlant) {
        fighter.face(flat(fighter.aim-fighter.pos),.026f);
    } else if(mobile&&fighter.stateAge<3&&!fighter.downKick()) fighter.face(toTarget,.048f);
    uint16_t keys=fighter.input;
    Vec line=movementLine(axis,toTarget);
    float lateral=float(bool(keys&Near))-float(bool(keys&Far));
    Vec wish=movementInput(keys,line);
    bool walking=mobile && fighter.move==Idle;
    if (!walking) wish={};
    float burst=ramp(0,4,fighter.footwork.burst);
    float pace=fighter.stats().speed*((fighter.id?.84f:.78f)+.42f*burst)*tuning.scale(Tuning::Pace);
    pace*=(1-.35f*fighter.duck)*(fighter.guarding?.72f:1.f)*(.78f+.22f*ramp(0,40,fighter.balance));
    if ((keys&(Left|Right))&&dot(wish,fighter.forward)<0) pace*=.90f;
    bool braking=dot(fighter.velocity,wish*pace-fighter.velocity)<0;
    float accel=mobile ? (walking?(braking?20.f:18.5f+9.5f*burst):5.5f) : 7.f;
    if(struck) {
        float pressure=fighter.feet[0].grounded()&&fighter.feet[1].grounded()?1.f:.6f;
        float brace=fighter.guardStun?.53f:.24f;
        accel=gravity*mix(brace*pressure,.72f,ramp(3,10,fighter.reactionAge));
    }
    if(walking&&!braking) accel*=tuning.scale(Tuning::Acceleration);
    if(walking&&lateral!=0) {
        float circling=.46f+.36f*ramp(.74f,1.45f,length(toTarget));
        float across=dot(unit(wish,line),cross(line,up));
        pace*=std::sqrt(1-(1-sq(circling))*sq(across));
        Vec tangent=cross(axis,line);
        float turn=std::clamp(tangent.y,-.13f,.13f);
        fighter.velocity=yaw(turn*.18f)*fighter.velocity;
    }
    if(walking) {
        float load=fighter.limp*fighter.weightShift;
        float injuryPace=(1-.26f*fighter.body.legs())*(1-.12f*fighter.body.felt());
        pace*=std::clamp(injuryPace*(1+.16f*std::max(0.f,load)+.25f*std::min(0.f,load)),.65f,1.f);
        Vec midpoint=flat(fighter.feet[0].position+fighter.feet[1].position)*.5f;
        Vec offset=fighter.pos-midpoint;
        float reach=std::max(dot(offset,wish),dot(offset,unit(fighter.velocity,wish)));
        if(dot(wish,fighter.velocity)>=0) pace*=1-.45f*ramp(.085f,.165f,reach/fighter.stats().height);
    }
    fighter.velocity+=limit(wish*pace-fighter.velocity,stepTime*accel);
    if(walking&&length2(toTarget)<sq(.91f)) {
        Vec inward=unit(toTarget,fighter.forward);
        float closing=std::max(0.f,dot(fighter.velocity,inward));
        float brake=std::sqrt(2*accel*std::max(0.f,length(toTarget)-.61f));
        fighter.velocity-=inward*std::max(0.f,closing-brake);
    }
    fighter.pos+=fighter.velocity*stepTime;
    if (mobile && fighter.move!=Idle && !fighter.connected) {
        float age=fighter.stateAge+slice/float(slices), start=fighter.start(fighter.move);
        float begin=1+fighter.enterTurn;
        bool explosive=fighter.move!=ShortKnee&&!isGrab(fighter.move);
        auto burstPush=[&](float t) {
            if(fighter.stomp()) return ramp(0,start-Fighter::stompDrive,t);
            float u=ramp(begin,start+1,t);
            return explosive?mix(u,u*u,.35f):u;
        };
        float push=burstPush(age+1.f/slices)-burstPush(age);
        float stride=push*fighter.stepDistance;
        if(fighter.move==Clinch&&fighter.moveRange<=Tie::gripRange+Tie::lunge)
            stride=std::min(push*Tie::chase,std::max(0.f,length(toTarget)-Tie::settled));
        fighter.pos+=fighter.forward*stride;
    }
}
static void separate(Fighter &first,Fighter &second,float radius) {
    Vec offset=second.pos-first.pos;
    float distance=length(offset);
    if (distance>=radius) return;
    Vec normal=unit(offset);
    float firstShare=second.stats().kg/(first.stats().kg+second.stats().kg);
    first.pos-=normal*((radius-distance)*firstShare);
    second.pos+=normal*((radius-distance)*(1-firstShare));
    float speed=std::max(0.f,dot(first.velocity-second.velocity,normal));
    first.velocity-=normal*(speed*firstShare);
    second.velocity+=normal*(speed*(1-firstShare));
}
static void boundary(Fighter &fighter) {
    if (length2(fighter.pos)>sq(ringRadius)) {
        Vec normal=unit(fighter.pos);
        fighter.pos=normal*ringRadius;
        fighter.velocity-=normal*(std::max(0.f,dot(fighter.velocity,normal))*1.1f);
    }
}

static void stepAround(const Fighter &down,FootPlant &foot,float pivot) {
    if(foot.grounded()||!foot.walking||foot.phase>.82f||down.doll.ground<0||down.doll.ground>.62f) return;
    Vec aim=foot.destination;
    Vec forward=foot.endHeading;
    Vec arc=(forward-yaw(pivot)*forward)*.15f;
    for(int side:{0,sideStride}) {
        Vec ankle=down.pose.at[Ankle+side];
        if(ankle.y>.245f) continue;
        Vec shin=mix(ankle,down.pose.at[Knee+side],.32f);
        Vec toes=ankle+down.pose.rotation[Ankle+side].z*.172f;
        for(Vec obstacle:{ankle,shin,toes}) {
            float weight=1-ramp(.23f,.32f,obstacle.y);
            Vec center=flat(obstacle);
            for(Vec check:{Vec{},forward*.10f,forward*.18f,arc}) {
                Vec delta=aim+check-center;
                constexpr float radius=.209f;
                if(length2(delta)>sq(radius)) continue;
                Vec normal=unit(flat(foot.origin-center),-forward);
                normal=unit(unit(delta,normal)+normal*.55f,normal);
                aim+=normal*((radius-dot(delta,normal))*weight);
            }
        }
    }
    float steer=1-ramp(.48f,.82f,foot.phase);
    foot.destination+=limit(aim-foot.destination,stepTime*5.9f*steer);
}
static void clearDowned(Fighter &standing,const Fighter &down) {
    Vec delta=standing.pos-nearestSpine(standing,down);
    Vec normal=unit(delta,unit(standing.pos-down.pos,-standing.forward));
    float gap=downedClearance-length(delta);
    if(down.doll.thrownBy==Sasae&&down.doll.rollTime>=0&&down.doll.ground>.24f) {
        Vec knee=down.pose.at[Knee+down.leadSide()];
        Vec support=standing.pose.at[Knee+standing.leadSide()];
        float reach=ramp(.24f,.49f,down.doll.ground)*(1-ramp(1.0f,1.35f,down.doll.ground));
        float pressure=ramp(.47f,.24f,length(flat(knee-support)))*reach;
        gap+=pressure*.24f;
    }
    if(gap<=0) return;
    if(length2(standing.pos+normal*gap)>sq(ringRadius)) {
        Vec tangent=cross(up,unit(standing.pos));
        if(dot(tangent,normal)<0) tangent=-tangent;
        normal=unit(normal+tangent);
    }
    standing.pos+=normal*std::min(gap,stepTime*2.45f);
    standing.velocity-=normal*std::min(0.f,dot(standing.velocity,normal));
}

void stopAt(Pose &pose,const Pose &before,float time) {
    if(time>=1) return;
    if(time<=0) {pose=before;return;}
    for(int bone=0;bone<BoneCount;bone++) {
        pose.at[bone]=mix(before.at[bone],pose.at[bone],time);
        pose.rotation[bone]=blendBasis(before.rotation[bone],pose.rotation[bone],time);
    }
    for(int hand:{0,1}) {
        pose.knuckles[hand]=mix(before.knuckles[hand],pose.knuckles[hand],time);
        pose.grip[hand]=mix(before.grip[hand],pose.grip[hand],time);
        for(int digit=0;digit<5;digit++)
            pose.fingerLoss[hand][digit]=mix(before.fingerLoss[hand][digit],pose.fingerLoss[hand][digit],time);
        pose.post[hand]=mix(before.post[hand],pose.post[hand],time);
        pose.forefoot[hand]=mix(before.forefoot[hand],pose.forefoot[hand],time);
    }
    for(int hinge:{Elbow,RElbow,Knee,RKnee}) {
        int start=hinge-1,end=hinge+1;
        Vec first=pose.at[hinge]-pose.at[start],second=pose.at[end]-pose.at[hinge];
        float upper=length(before.at[hinge]-before.at[start]),lower=length(before.at[end]-before.at[hinge]);
        pose.at[hinge]=jointIK(pose.at[start],pose.at[end],first,upper,lower);
        pose.rotation[start]=align(first,pose.at[hinge]-pose.at[start])*pose.rotation[start];
        pose.rotation[hinge]=align(second,pose.at[end]-pose.at[hinge])*pose.rotation[hinge];
    }
    pose.expansion=mix(before.expansion,pose.expansion,time);
}
static float shoeObstruction(const Fighter &fighter,const Fighter &other,const Rig &rig,const Pose &before) {
    if(fighter.move!=Push||fighter.connected||other.doll.active) return 0;
    const Pose &pose=fighter.pose;
    int side=sideStride-fighter.leadSide(),ankle=Ankle+side;
    Vec shoe=pose.at[ankle];
    if(shoe.y<.20f) return 0;
    Vec prior=before.at[ankle],forward=fighter.forward;
    float radius=.130f*other.stats().height/1.8f;
    float retract=0;
    for(int limb:{0,sideStride}) {
        Vec top=other.pose.at[Hip+limb],bottom=other.pose.at[Knee+limb];
        if(length2(prior-closest(prior,top,bottom))>sq(.51f)) continue;
        Vec leg=bottom-top;
        Vec section=leg-forward*dot(leg,forward);
        float width=std::max(length2(section),.0001f);
        for(Vec sample:rig.shoes[side?1:0]) {
            Vec offset=shoe+pose.rotation[ankle]*sample-top;
            Vec delta=offset-leg*sat(dot(offset,section)/width);
            float depth=dot(delta,forward);
            float overlap=sq(radius)-length2(delta-forward*depth);
            if(overlap>0&&dot(prior+before.rotation[ankle]*sample-top,forward)<0)
                retract=std::max(retract,depth+std::sqrt(overlap));
        }
    }
    return retract;
}
static void clearRaisedShoe(Fighter &fighter,const Rig &rig,const Pose &before,float retract) {
    if(fighter.move!=Push||fighter.connected) return;
    if(retract==0&&!fighter.shoeObstructed) return;
    Pose &pose=fighter.pose;
    int ankle=Ankle+sideStride-fighter.leadSide(),knee=ankle-1,hip=knee-1;
    Vec root=pose.at[hip],bend=pose.at[knee],shoe=pose.at[ankle],prior=before.at[ankle];
    constexpr float footStep=stepTime*10.5f,kneeStep=stepTime*8.6f;
    fighter.shoeObstructed=retract>0||length2(shoe-prior)>sq(footStep)||length2(bend-before.at[knee])>sq(kneeStep);
    if(!fighter.shoeObstructed) return;
    Vec goal=prior+limit(shoe-fighter.forward*retract-prior,footStep);
    float thigh=rig.span(hip,knee),shin=rig.span(knee,ankle);
    float minimum=std::sqrt(sq(thigh)+sq(shin)+2*thigh*shin*math::cos(143.f*pi/180));
    float rise=minimum-length(goal-root);
    goal-=up*(.5f*(rise+std::sqrt(sq(rise)+sq(.017f))));
    Vec desired=jointIK(root,goal,bend-root,thigh,shin);
    Vec joint=root+unit(before.at[knee]+limit(desired-before.at[knee],kneeStep)-root)*thigh;
    Vec leg=unit(joint-root);
    Vec lower=unit(goal-joint,-up);
    float cosine=dot(leg,lower);
    constexpr float bendLimit=-.809017f;
    if(cosine<bendLimit) {
        Vec across=unit(cross(before.at[knee]-before.at[hip],before.at[ankle]-before.at[knee]),pose.rotation[knee].x);
        Vec back=unit(cross(across,leg),-up);
        lower=leg*bendLimit+back*std::sqrt(1-sq(bendLimit));
    }
    goal=joint+lower*shin;
    pose.rotation[hip]=align(bend-root,joint-root)*pose.rotation[hip];
    pose.rotation[knee]=align(shoe-bend,goal-joint)*pose.rotation[knee];
    pose.at[knee]=joint;
    pose.at[ankle]=goal;
}
static void yieldJab(Fighter &fighter,const Fighter &target,const Rig &rig) {
    Pose &pose=fighter.pose;
    int side=fighter.leadSide();
    Vec &wrist=pose.at[Wrist+side];
    Vec start=wrist,pole=pose.at[Elbow+side]-pose.at[Shoulder+side];
    for(int pass=0;pass<3;pass++) {
        Vec correction=jab::deflection(fighter,target);
        if(!length2(correction)) break;
        placeWrist(pose,rig,side,wrist+correction,pole);
    }
    fighter.jabDeflection+=wrist-start;
}
static void shiftArm(Fighter &fighter,const Rig &rig,int hand,Vec wrist,Vec elbow) {
    int side=hand*sideStride;
    Pose &pose=fighter.pose;
    Vec root=pose.at[Shoulder+side],bend=pose.at[Elbow+side]+elbow;
    float span=length(pose.at[Elbow+side]-root)+length(pose.at[Wrist+side]-pose.at[Elbow+side]);
    placeWrist(pose,rig,side,root+limit(pose.at[Wrist+side]+wrist-root,span-.002f),bend-root);
}
static void meetArms(Fight &fight,const Pose old[2],const Pose initial[2]) {
    constexpr float settle=.965f,looseArm=.022f,slack=.004f;
    Vec wrists[2][2],elbows[2][2];
    for(int index:{0,1}) for(int hand:{0,1}) {
        auto &f=fight.player[index];
        int side=hand*sideStride;
        wrists[index][hand]=f.pose.at[Wrist+side];
        elbows[index][hand]=f.pose.at[Elbow+side];
        Vec &wrist=f.wristShift[hand],&elbow=f.elbowShift[hand];
        wrist*=settle;
        elbow*=settle;
        if(f.doll.active||length2(wrist)+length2(elbow)<1.e-8f) wrist=elbow={};
        else shiftArm(f,fight.rigs[f.id],hand,wrist,elbow);
    }
    for(int index:{0,1}) {
        auto &source=fight.player[index],&target=fight.player[1-index];
        if(source.move!=Lead||source.doll.active||target.doll.active||target.guarding) continue;
        int fist=source.leadSide()/sideStride;
        const float give=1/source.mass(Lead),loose=1/(target.stats().kg*looseArm);
        Capsule skull{jab::head(target.pose,target.id),jab::head(target.pose,target.id)+target.pose.rotation[Head].y*.06f,.085f};
        auto links=[](const Fighter &f,int hand) {
            auto arm=keyed::armLinks(f.pose,f.id,hand);
            arm[1].radius=std::min(arm[1].radius,.055f);
            return arm;
        };
        bool held=false;
        for(int pass=0;pass<16;pass++) {
            auto mine=links(source,fist);
            Vec push;
            int from=0,to=0,met=0;
            for(int hand:{0,1}) {
                if(isPunch(target.move)&&!target.connected&&target.phase()!=Return&&hand==(leadHand(target.move)?target.leadSide():sideStride-target.leadSide())/sideStride) continue;
                auto theirs=links(target,hand);
                for(int a:{1,2}) for(int b:{1,2}) {
                    Vec next=keyed::apart(mine[a],theirs[b],-source.forward);
                    if(length2(next)>length2(push)) {push=next;from=a;to=b;met=hand;}
                }
            }
            float depth=length(push);
            if(depth<slack||pass==8) {
                if(held||!pass) break;
                held=true;
                jointLimits(target,fight.rigs[target.id],target.pose,old[1-index],initial[1-index]);
                continue;
            }
            auto theirs=links(target,met);
            auto [s,t]=closestFractions(mine[from].from,mine[from].to,theirs[to].from,theirs[to].to);
            Vec normal=push*(1/depth);
            bool pinned=dot(normal,source.forward)<0&&length2(keyed::apart(theirs[to],skull,normal))>0;
            Vec spoke=unit(target.pose.at[Wrist+met*sideStride]-target.pose.at[Shoulder+met*sideStride]);
            Vec slide=held?normal-spoke*dot(normal,spoke):normal;
            float yield=pinned?0:loose*dot(slide,normal);
            auto move=[&](Fighter &f,int hand,int link,float u,Vec shift) {
                float e=link==2?0:1-u,w=1-.5f*e;
                shift*=1/(sq(w)+.5f*sq(e));
                shiftArm(f,fight.rigs[f.id],hand,shift*w,shift*e);
            };
            float clear=(depth-.5f*slack)/(give+yield);
            move(source,fist,from,s,normal*(clear*give));
            if(!pinned) move(target,met,to,t,slide*(-clear*loose));
        }
    }
    for(int index:{0,1}) for(int hand:{0,1}) {
        auto &f=fight.player[index];
        if(f.doll.active) continue;
        int side=hand*sideStride;
        f.wristShift[hand]=f.pose.at[Wrist+side]-wrists[index][hand];
        f.elbowShift[hand]=f.pose.at[Elbow+side]-elbows[index][hand];
    }
}
static void continueStrike(Fighter &fighter,const Rig &rig,const Pose &before,Vec kneeStart) {
    if(fighter.move==Idle||isGrab(fighter.move)) return;
    Pose &pose=fighter.pose;
    float travel=1;
    constexpr float wristStep=stepTime*13.8f;
    int lead=fighter.leadSide();
    for(int side:{0,sideStride}) {
        Vec step=pose.at[Wrist+side]-before.at[Wrist+side];
        if(side==lead) step+=fighter.jabDeflection;
        travel=std::max(travel,length2(step)/sq(wristStep));
        travel=std::max(travel,length2(pose.at[Ankle+side]-before.at[Ankle+side])/sq(stepTime*16.8f));
        if(fighter.move==Push||(fighter.fromClinch&&fighter.move==ShortKnee))
            travel=std::max(travel,length2(pose.at[Knee+side]-before.at[Knee+side])/sq(stepTime*10.5f));
    }
    if(travel>1) stopAt(pose,before,1/std::sqrt(travel));
    if(length2(fighter.jabDeflection)>0) {
        Vec start=before.at[Wrist+lead],step=pose.at[Wrist+lead]-start;
        if(length2(step)>sq(wristStep))
            placeWrist(pose,rig,lead,start+limit(step,wristStep),pose.at[Elbow+lead]-pose.at[Shoulder+lead]);
    }
    if(fighter.move==ShortKnee&&!fighter.connected&&fighter.phase()==Live) {
        constexpr float maxTravel=9.f/ticksPerSecond;
        float distance=length(tip(fighter,pose)-kneeStart);
        if(distance>maxTravel) {
            float prior=length(tip(fighter,before)-kneeStart);
            stopAt(pose,before,prior>=maxTravel?0.f:(maxTravel-prior)/(distance-prior));
        }
    }
}
static void rotateChain(Pose &pose,int pivot,int end,Basis rotation) {
    Vec origin=pose.at[pivot];
    for(int joint=pivot;joint<=end;joint++) {
        pose.at[joint]=origin+rotation*(pose.at[joint]-origin);
        pose.rotation[joint]=rotation*pose.rotation[joint];
    }
}
static void turnLeg(Pose &pose,int side,Vec correction) {
    float angle=length(correction);
    if(angle>.00001f) rotateChain(pose,Hip+side,Ankle+side,turnAround(correction/angle,std::min(.072f,angle)));
}
static void guideReturningLeg(Fighter &source,const Fighter &target,const Pose &prior) {
    if(!source.connected||!isKick(source.move)||target.doll.active) return;
    int rear=sideStride-source.leadSide(),lead=target.leadSide();
    int knee=Knee+rear,other=Knee+lead;
    Pose &pose=source.pose;
    float lift=ramp(.105f,.24f,std::min(pose.at[knee+1].y,prior.at[knee+1].y));
    if(lift<=0) return;
    Vec joint=target.pose.at[other];
    Vec arm=pose.at[knee]-pose.at[knee-1];
    Vec start=prior.at[knee]-joint;
    Vec normal=unit(start,-source.forward);
    float gap=(source.id?.093f:.108f)+(target.id?.093f:.108f);
    float depth=std::min(gap,length(start)+.008f)-dot(pose.at[knee]-joint,normal);
    if(depth<=0) return;
    Vec torque=cross(arm,normal);
    turnLeg(pose,rear,torque*(lift*depth/(length2(torque)+.001f)));
}
static void absorbKick(Fighter &source,Fighter &target) {
    int knee=Knee+sideStride-source.leadSide();
    Vec bend=source.pose.at[knee];
    const Pose &body=target.pose;
    Vec hip=body.at[Root]+body.rotation[Root].z*.035f;
    Vec rib=body.at[Chest]+body.rotation[Chest].z*.04f;
    Vec offset=closest(bend,hip,rib)-bend;
    float gap=(target.id?.318f:.347f)-length(offset);
    if(gap<=0) return;
    Vec normal=unit(flat(offset),source.forward);
    Vec base=source.pose.at[knee-1];
    Vec turn=cross(bend-base,-unit(offset,normal));
    float lift=ramp(.14f,.29f,source.pose.at[knee+1].y);
    if(lift>0&&length2(turn)>1.e-5f) {
        Basis adjustment=turnAround(unit(turn),std::min(.145f,gap/length(turn))*lift);
        rotateChain(source.pose,knee-1,knee+1,adjustment);
    }
    float rate=std::min(2.2f,24.f*gap)-dot(target.velocity-source.velocity,normal);
    if(rate<=0) return;
    float share=target.stats().kg/(source.stats().kg+target.stats().kg);
    Vec response=normal*std::min(.32f,rate);
    source.velocity-=response*share;
    target.velocity+=response*(1-share);
}
static void recoverLeg(Fighter &fighter,const Rig &rig,const Pose &prior,float lift) {
    if(!fighter.connected&&fighter.move!=Idle) return;
    Pose &pose=fighter.pose;
    auto &p=pose.at;
    const auto &old=prior.at;
    int lead=fighter.leadSide(),side=sideStride-lead,hip=Hip+side,knee=Knee+side,foot=Ankle+side;
    if(fighter.move==Push&&lift>0) {
        Vec out=unit(flat(p[hip]-p[Hip+lead]));
        Vec ball=p[foot]+pose.rotation[foot]*ballPivot(fighter.id);
        Vec base=closest(ball,p[Knee+lead],p[Ankle+lead]);
        float crowding=1-ramp(.17f,.29f,length(ball-base));
        float gap=(.109f-dot(ball-base,out))*crowding*lift;
        Vec twist=cross(ball-p[hip],out);
        if(gap>0&&length2(twist)>.01f) turnLeg(pose,side,twist*(gap/length2(twist)));
    }
    for(int joint:{hip,knee}) {
        Vec leg=p[joint+1]-p[joint],before=old[joint+1]-old[joint];
        if(joint==hip&&fighter.move==Idle&&lift>0) {
            Vec target=old[knee]+limit(p[knee]-old[knee],.029f)-p[hip];
            rotateChain(pose,hip,foot,partialRotation(align(leg,target),ramp(.10f,.18f,old[foot].y)));
            continue;
        }
        float angle=math::acos(std::clamp(dot(unit(before),unit(leg)),-1.f,1.f));
        float cap=joint==hip?.078f:.112f;
        if(angle>cap) rotateChain(pose,joint,foot,partialRotation(align(leg,before),1-cap/angle));
    }
    Vec thigh=unit(p[knee]-p[hip]),shin=unit(p[foot]-p[knee]);
    float flex=math::acos(std::clamp(dot(thigh,shin),-1.f,1.f));
    if(flex>2.50f) rotateChain(pose,knee,foot,turnAround(unit(cross(shin,thigh)),flex-2.50f));
    Vec axis=unit(p[foot]-p[knee]),toe=unit(pose.rotation[foot]*ballPivot(fighter.id));
    float cosine=dot(axis,toe),bounded=std::clamp(cosine,-.18f,.97f);
    if(bounded!=cosine) {
        Vec target=axis*bounded+unit(toe-axis*cosine,fighter.forward)*std::sqrt(1-sq(bounded));
        pose.rotation[foot]=align(toe,target)*pose.rotation[foot];
    }
    int shoe=side/sideStride;
    float y=soleHeight(pose.rotation[foot],rig,shoe,pose.forefoot[shoe]);
    if(p[foot].y<y) {
        Vec upper=p[knee]-p[hip],lower=p[foot]-p[knee];
        p[foot].y=y;
        p[knee]=jointIK(p[hip],p[foot],upper,length(upper),length(lower));
        pose.rotation[hip]=align(upper,p[knee]-p[hip])*pose.rotation[hip];
        pose.rotation[knee]=align(lower,p[foot]-p[knee])*pose.rotation[knee];
    }
}
static void clearGroundKick(Fight &fight,int index,const Pose (&prior)[2]) {
    auto &source=fight.player[index];
    if(source.move!=Round||!source.downKick()||(!source.connected&&source.phase()!=Return)) return;
    const auto &target=fight.player[1-index];
    int rear=sideStride-source.leadSide(),knee=Knee+rear;
    const auto &a=source.pose.at,&b=target.pose.at,&u=prior[index].at,&v=prior[1-index].at;
    float lift=ramp(.12f,.22f,std::min(a[knee+1].y,u[knee+1].y));
    if(lift<=0) return;
    float shin=source.id?.075f:.087f;
    for(int pass=0;pass<2;pass++) {
        float depth=0;
        Vec lever;
        auto avoid=[&](int joint,float radius,float end) {
            auto [x,y]=closestFractions(a[knee],a[knee+1],b[joint],b[joint+1]);
            Vec p=mix(a[knee],a[knee+1],x),q=mix(b[joint],b[joint+1],y);
            float width=shin+mix(radius,end,ramp(.86f,1,y));
            if(length2(p-q)>sq(width+.03f)) return;
            Vec start=mix(u[knee],u[knee+1],x)-mix(v[joint],v[joint+1],y);
            Vec normal=unit(p-q,-source.forward);
            float overlap=std::min(width,length(start)+.004f)-dot(p-q,normal);
            if(overlap<=depth) return;
            depth=overlap;
            lever=cross(p-a[Hip+rear],normal);
        };
        float arm=target.id?.061f:.084f,leg=target.id?.075f:.087f;
        for(int limb:{0,sideStride}) {
            avoid(Hip+limb,target.id?.098f:.108f,leg);
            avoid(Knee+limb,leg,leg*.8f);
            avoid(Elbow+limb,arm,arm*.85f);
        }
        if(depth<=0) return;
        turnLeg(source.pose,rear,lever*(lift*depth/(length2(lever)+.025f)));
    }
}
static void limitPush(Fighter &body,const Fighter &other,const Rig &rig,const Pose &old,const Pose &previous) {
    int side=sideStride-body.leadSide(),hip=Hip+side,knee=Knee+side,foot=Ankle+side;
    Pose &pose=body.pose;
    const Pose &opponent=other.pose;
    if(pose.at[foot].y<.185f) return;
    int lead=other.leadSide();
    float load=ramp(.185f,.35f,pose.at[foot].y);
    for(int pass=0;pass<5;pass++) {
        float deepest=.0001f;
        Vec swing,flex;
        auto check=[&](Vec one,Vec two,Vec priorOne,Vec priorTwo,float radius) {
            auto contact=[&](Vec point,Vec prior,float width) {
                Vec center=closest(point,one,two),delta=point-center;
                if(length2(delta)>=sq(width+.02f)) return;
                Vec offset=prior-closest(prior,priorOne,priorTwo);
                Vec normal=unit(offset,-body.forward);
                float gap=std::min(width,length(offset)+.005f)-dot(delta,normal);
                if(gap<=deepest) return;
                swing=cross(point-pose.at[hip],normal);
                flex=cross(point-pose.at[knee],normal);
                deepest=gap;
            };
            Vec bend=pose.at[knee],ankle=pose.at[foot];
            float along=closestFractions(bend,ankle,one,two)[0];
            contact(mix(bend,ankle,along),mix(old.at[knee],old.at[foot],along),radius+.066f);
            if(length2(pose.at[foot]-closest(pose.at[foot],one,two))>sq(radius+.32f)) return;
            for(Vec sample:rig.shoes[side?1:0]) {
                Vec point=pose.at[foot]+pose.rotation[foot]*sample;
                Vec prior=old.at[foot]+old.rotation[foot]*sample;
                contact(point,prior,radius);
            }
        };
        for(int s:{0,sideStride}) {
            Capsule now=lowerTorso(opponent,other.id,opponent.at[Hip+s]);
            Capsule before=lowerTorso(previous,other.id,previous.at[Hip+s]);
            check(now.from,now.to,before.from,before.to,now.radius+.005f);
        }
        for(int j:{Hip+lead,Knee+lead}) {
            float radius=j==Hip+lead?(other.id?.115f:.125f):.079f;
            check(opponent.at[j],opponent.at[j+1],previous.at[j],previous.at[j+1],radius);
        }
        if(deepest<=.0001f) break;
        float scale=load*deepest/(length2(swing)+.5f*length2(flex)+.001f);
        auto rotate=[&](int pivot,Vec axis) {
            float turn=length(axis);
            if(turn>.00001f) rotateChain(pose,pivot,foot,turnAround(axis/turn,std::min(.035f,turn)));
        };
        rotate(hip,swing*scale);
        rotate(knee,flex*(.5f*scale));
    }
}
static void separateKicks(Fight &fight,const Pose (&prior)[2]) {
    auto &a=fight.player[0],&b=fight.player[1];
    auto action=[](const Fighter &f) {
        return f.move==Idle&&f.reactionAge<20?f.interruptedMove:f.move;
    };
    auto crossed=[](Move one,Move two) {return one==Push&&(two==Round||two==Chop);};
    if(!crossed(action(a),action(b))&&!crossed(action(b),action(a))) return;
    if(a.doll.active||b.doll.active) return;
    if(a.move==Push&&a.connected&&length2(a.rebound)>0) absorbKick(a,b);
    if(b.move==Push&&b.connected&&length2(b.rebound)>0) absorbKick(b,a);
    auto limitPath=[&](int i) {
        auto &body=fight.player[i];
        if(body.move==Push&&body.connected)
            limitPush(body,fight.player[1-i],fight.rigs[body.id],prior[i],prior[1-i]);
    };
    if(a.move!=Idle&&b.move!=Idle&&(!a.connected||!b.connected)) {
        for(int i:{0,1}) limitPath(i);
        return;
    }
    int sides[]={sideStride-a.leadSide(),sideStride-b.leadSide()};
    float lift[2];
    for(int i:{0,1}) {
        int ankle=Ankle+sides[i];
        lift[i]=ramp(.105f,.24f,std::min(prior[i].at[ankle].y,fight.player[i].pose.at[ankle].y));
    }
    for(int pass=0;pass<5;pass++) {
        float deepest=0;
        Vec ca,cb;
        for(int j:{Hip,Knee}) for(int k:{Hip,Knee}) {
            int x=j+sides[0],y=k+sides[1];
            auto [alpha,beta]=closestFractions(a.pose.at[x],a.pose.at[x+1],b.pose.at[y],b.pose.at[y+1]);
            Vec pa=mix(a.pose.at[x],a.pose.at[x+1],alpha),pb=mix(b.pose.at[y],b.pose.at[y+1],beta);
            Vec start=mix(prior[0].at[x],prior[0].at[x+1],alpha)-mix(prior[1].at[y],prior[1].at[y+1],beta);
            Vec normal=unit(start,-a.forward);
            float radius=(j==Hip?(a.id?.122f:.140f):.103f)+(k==Hip?(b.id?.122f:.140f):.103f);
            float depth=std::min(radius,length(start)+.009f)-dot(pa-pb,normal);
            if(depth<=deepest) continue;
            deepest=depth;
            ca=cross(pa-a.pose.at[Hip+sides[0]],normal)*lift[0];
            cb=cross(pb-b.pose.at[Hip+sides[1]],-normal)*lift[1];
        }
        if(deepest<=0) break;
        float scale=deepest/(length2(ca)+length2(cb)+.001f);
        turnLeg(a.pose,sides[0],ca*scale);
        turnLeg(b.pose,sides[1],cb*scale);
    }
    for(int i:{0,1}) {
        auto &fighter=fight.player[i];
        const Rig &rig=fight.rigs[fighter.id];
        limitPath(i);
        recoverLeg(fighter,rig,prior[i],lift[i]);
    }
}
static void meetStrike(Fight &fight,const Pose (&prior)[2],Contact contact,int slice) {
    auto& a=fight.player[0];
    auto& b=fight.player[1];
    const bool kick=isKick(a.move);
    Vec velocity[2],centers[2];
    float mass[2],drive[2];
    for(int i:{0,1}) {
        auto& f=fight.player[i];
        int side=leadHand(f.move)?f.leadSide():sideStride-f.leadSide();
        int middle=(kick?Knee:Elbow)+side;
        auto center=[&](const Pose &pose) {
            if(!kick) return mix(pose.at[Wrist+side],pose.fist(side),.75f);
            Vec knee=pose.at[middle];
            return closest(contact.point,knee,pose.at[middle+1]);
        };
        centers[i]=mix(center(prior[i]),center(f.pose),contact.fraction);
        velocity[i]=(tip(f,f.pose)-tip(f,prior[i]))/stepTime;
        if(kick&&(a.move==Push||b.move==Push)) {
            Vec leg=f.pose.at[middle+1]-f.pose.at[middle];
            float t=sat(dot(contact.point-f.pose.at[middle],leg)/length2(leg));
            velocity[i]=mix(f.pose.at[middle]-prior[i].at[middle],f.pose.at[middle+1]-prior[i].at[middle+1],t)/stepTime;
        }
        mass[i]=f.mass(f.move);
        drive[i]=mass[i]*std::max(0.f,dot(velocity[i],f.forward));
        if(contact.thighWeight>0) {
            auto thigh=[&](const Pose &pose){return mix(pose.at[middle],pose.at[Hip+side],contact.thighShare[i]);};
            Vec before=thigh(prior[i]),after=thigh(f.pose);
            centers[i]=mix(centers[i],mix(before,after,contact.fraction),contact.thighWeight);
            velocity[i]=mix(velocity[i],(after-before)/stepTime,contact.thighWeight);
        }
    }
    Vec relative=velocity[0]-velocity[1],axis=unit(relative,a.forward);
    Vec normal=unit(centers[1]-centers[0],axis);
    bool glance=!kick&&dot(axis,normal)<.80f;
    int leading=drive[1]>drive[0]?1:0;
    if(a.connected||a.phase()==Return) leading=1;
    else if(b.connected||b.phase()==Return) leading=0;
    float closing=std::max(.2f,dot(relative,normal));
    float impulse=1.14f*closing*mass[0]*mass[1]/(mass[0]+mass[1]);
    if(glance) normal=unit(normal-axis*dot(normal,axis),normal);
    for(int i:{0,1}) {
        if(glance&&i==leading) continue;
        auto& f=fight.player[i];
        stopAt(f.pose,prior[i],contact.fraction);
        f.connected=true;
        f.contactAge=f.stateAge+(slice+contact.fraction)/slices;
        float speed=impulse/mass[i];
        speed/=1-contact.thighWeight*contact.thighShare[i];
        Vec away=i?normal:-normal;
        f.velocity+=(contact.thighWeight>0?flat(away):away)*(impulse*.34f/f.stats().kg);
        f.rebound=away*std::min(kick?3.4f:3.f,speed*(kick?.58f:.5f));
        if(kick) {
            int side=sideStride-f.leadSide();
            f.contactPoint=f.pose.at[Ankle+side]-f.pose.at[Hip+side];
            f.contactKnee=f.pose.at[Knee+side]-f.pose.at[Hip+side];
            if(f.move==Push) f.contactShoe=f.pose.rotation[Ankle+side];
            if(contact.thighWeight>0&&contact.fraction<1) {
                Basis deflect=kickDeflection(f,stepTime*(1-contact.fraction));
                Vec hip=f.pose.at[Hip+side];
                f.pose.at[Knee+side]=hip+deflect*f.contactKnee;
                f.pose.at[Ankle+side]=hip+deflect*f.contactPoint;
                for(int joint:{Hip+side,Knee+side,Ankle+side}) f.pose.rotation[joint]=deflect*f.pose.rotation[joint];
            }
        } else if(f.move==Hook) {
            int side=f.leadSide();
            f.contactPoint=f.pose.at[Wrist+side]-f.pose.at[Shoulder+side];
            f.contactElbow=f.pose.at[Elbow+side]-f.pose.at[Shoulder+side];
        } else f.contactPoint=tip(f,f.pose);
    }
    if(!glance) fight.report({Clash,fight.player[leading].move,None,leading,0,0,0,impulse,contact.point,SiteCount,contact.fraction});
}
static float jamPush(Fight &fight,const Pose (&prior)[2],int index,Contact check,int slice) {
    auto &f=fight.player[index],&other=fight.player[1-index];
    int side=sideStride-f.leadSide(),limb=check.guardPart;
    auto &pose=f.pose;
    Vec point=check.point;
    Vec axis=closest(point,other.pose.at[Knee+limb],other.pose.at[Hip+limb]);
    Vec away=unit(point-axis,-f.forward);
    Vec delta=check.shoe?pose.at[Ankle+side]-prior[index].at[Ankle+side]:pose.at[Knee+side]-prior[index].at[Knee+side];
    Vec relative=delta/stepTime-other.velocity;
    if(length2(check.normal)>0) {
        away=check.normal;
        relative=check.relativeStep/stepTime;
    }
    float speed=std::max(.0f,-dot(away,relative));
    float impulse=f.mass(Push)*speed;
    stopAt(pose,prior[index],check.fraction);
    f.connected=true;
    f.contactAge=f.stateAge+(slice+check.fraction)/slices;
    f.contactPoint=pose.at[Ankle+side]-pose.at[Hip+side];
    f.contactKnee=pose.at[Knee+side]-pose.at[Hip+side];
    f.contactShoe=pose.rotation[Ankle+side];
    f.rebound=unit(away-f.forward*.45f,-f.forward)*std::clamp(speed*.72f,.7f,3.9f);
    Vec push=flat(away)*(impulse*.43f);
    f.velocity+=push/f.stats().kg;
    other.velocity-=push/other.stats().kg;
    return impulse;
}
static int hitStun(Move move,Route route,bool counter) {
    int base=route!=Unlinked?boxing[route].hitstun:move==Lead?15:move==Chop||move==Hook?19:24;
    return base+(counter?6:0);
}
static constexpr float minimumStrikeSpeed=3.9f;
struct CrossMotion {
    Vec hand[slices],freeHand[slices],translation;

    Vec step(const Fight &fight,int index,int slice,float fraction,Vec current,Vec headStep) const {
        const Fighter &fighter=fight.player[index];
        auto planned=[&](float time) {
            return tip(fighter,fight.animate(index,time/slices,fighter.block))+translation*(time-slice-1);
        };
        float time=slice+fraction;
        Vec contact=planned(time),before=planned(time-.5f);
        float closing=dot(contact-planned(time-1)-headStep,fighter.forward)/stepTime;
        Vec incoming=planned(time+.5f)-before;
        Vec follow=planned(time+1)-contact;
        Vec extended=(planned(time+1.5f)-before)*.5f;
        Vec local=mix((follow+extended)*.5f,incoming,ramp(minimumStrikeSpeed,2*minimumStrikeSpeed,closing));

        auto freePosition=[&](int t) {return t>0?freeHand[t-1]:planned(t);};
        Vec start=freePosition(slice-2),middle=freePosition(slice-1),end=freePosition(slice);
        Vec previous=slice>=1?hand[slice-1]:middle;
        Vec earlier=previous-(slice>=2?hand[slice-2]:start);
        Vec prior=hand[slice]-previous;
        auto correction=[&](Vec a,Vec b,Vec freeChange) {
            Vec change=b-a;
            float sustained=dot(b,fighter.forward)-std::abs(dot(change,fighter.forward));
            Vec carry=(b-local)*ramp(0,minimumStrikeSpeed*stepTime,sustained);
            return limit(carry,length(change-freeChange));
        };
        Vec first=correction(earlier,prior,(end-middle)-(middle-start));
        Vec last=correction(prior,current,(freeHand[slice]-end)-(end-middle));
        return local+mix(first,last,fraction);
    }
};
static Impact testContact(const Fight &fight,int index,const Pose (&old)[2],int slice,const CrossMotion &crossMotion) {
    const Fighter &source=fight.player[index],&target=fight.player[1-index];
    const Pose &oldSource=old[index],&oldTarget=old[1-index];
    const Rig *rigs=fight.rigs;
    bool preparing=source.phase()==Windup&&!isGrab(source.move)&&source.stateAge>=source.start(source.move)*(source.move==Push?.31f:.54f);
    if (source.connected||(!preparing&&source.phase()!=Live)||(target.doll.active&&isGrab(source.move))) return {};
    Move move=source.move;
    const Action &action=moves[move];
    Vec offset=target.pos-source.pos;
    float aim=dot(source.forward,unit(offset));
    if (action.height==Grab) {
        if (target.duck>.55f || target.stun||target.guardStun) return {};
        Vec point;
        Impact failed;
        if(!secureGrip(fight,index,point,failed.unsupported)) return failed;
        return {Grabbed,move,Torso,index,0,0,0,0,point};
    }
    if(aim<.45f) return {};
    Vec tipNow=tip(source,source.pose),tipBefore=tip(source,oldSource);
    auto volumes=targets(target,target.pose),previous=targets(target,oldTarget);
    int first=action.height==LowLine?2:action.height==Mid?1:0;
    bool kick=isKick(move);
    Capsule legNow{},legBefore{};
    if(kick) {legNow=strikingLeg(source,source.pose);legBefore=strikingLeg(source,oldSource);}
    bool faces=dot(target.forward,unit(-offset))>.42f;
    bool cover=target.guarding&&faces&&(!target.trackingBodyKick(source)||target.block>=.5f);
    bool lowSweep=source.downKick()&&target.doll.active,stomp=source.stomp()&&lowSweep;
    if(stomp&&!source.stomping()) return {};
    bool exposedKick=move==Round&&!lowSweep&&!cover&&target.move==Push;
    if(exposedKick) {
        int knee=Knee+sideStride-source.leadSide();
        legBefore.from=oldSource.at[knee];
        legNow.from=source.pose.at[knee];
    }
    Impact earliest;
    for(int order=0;order<10;order++) {
        int part=(order+6)%10;
        bool intercept=part>=6;
        int shield=part>=8?sideStride:0;
        bool exposed=intercept&&part%2==0&&exposedKick;
        if(intercept) {
            if(!lowSweep&&!exposed&&(!cover||first==2||target.duck>.5f)) continue;
        } else if(first==2?part<2:first==1?!lowSweep&&part>1:part!=0) continue;
        int line=lowSweep&&!intercept&&part>=2?2:first;
        if(lowSweep&&intercept) line=1;
        auto &zone=volumes[part];
        float radius=zone.radius+tipRadius(move);
        Vec middle=(zone.from+zone.to)*.5f;
        Vec nearStrike=kick?closest(middle,legNow.from,legNow.to):tipNow;
        float bound=radius+.5f*length(zone.to-zone.from)+(kick?.25f:.14f)+length(tipNow-tipBefore);
        if(length2(middle-nearStrike)>sq(bound)) continue;
        int side=part>=4 ? sideStride:0;
        bool covered=(intercept&&cover)||(line==2&&cover&&target.duck>.5f);
        bool downLow=(target.doll.active&&line==2)||(lowSweep&&intercept);
        Contact surface=(downLow||(move==Chop&&side==target.leadSide()))?sweepLow(source,rigs[source.id],oldSource,target,rigs[target.id],oldTarget,part):
            sweepStrike(source,rigs[source.id],oldSource,target.id,rigs[target.id],oldTarget,target.pose,part,previous[part],zone,covered,exposedKick&&part!=0);
        float fraction=surface.fraction;
        if(fraction>1||(earliest.result&&fraction>=earliest.fraction)) continue;
        Vec contact=surface.point;
        bool pinned=stomp&&intercept&&length(contact-closest(contact,volumes[1].from,volumes[1].to))<volumes[1].radius+.12f;
        if(stomp&&intercept&&(!surface.shoe||(!pinned&&target.ragdoll.live))) continue;
        if(kick&&!surface.shoe&&!downLow&&!exposedKick&&part>0&&!(intercept&&part%2)) {
            Vec near=mix(legBefore.from,legNow.from,fraction),far=mix(legBefore.to,legNow.to,fraction);
            Vec initial=mix(previous[part].from,zone.from,fraction),final=mix(previous[part].to,zone.to,fraction);
            Vec onBody=closest(contact,initial,final),onLeg;
            for(int iteration=0;iteration<5;iteration++) {
                onLeg=closest(onBody,near,far);
                onBody=closest(onLeg,initial,final);
            }
            contact=onBody+unit(onLeg-onBody,-source.forward)*zone.radius;
        }
        bool shin=kick&&!surface.shoe;
        Vec now=shin?closest(contact,legNow.from,legNow.to):tipNow;
        float ratio=shin?sat(dot(now-legNow.from,legNow.to-legNow.from)/std::max(.0001f,length2(legNow.to-legNow.from))):0;
        Vec before=shin?mix(legBefore.from,legBefore.to,ratio):tipBefore;
        Vec center=mix(closest(before,previous[part].from,previous[part].to),closest(now,zone.from,zone.to),fraction);
        Vec error=mix(before,now,fraction)-center;
        Vec approach=(kick||move==Hook)?unit(now-before,source.forward):source.forward;
        float alignment=length(error-approach*dot(error,approach));
        bool counter=target.phase()==Windup||target.phase()==Live;
        float clean=covered?1.f:1-.55f*ramp(.28f,1.f,alignment/radius);
        bool liveCross=move==Drive&&part==0&&source.phase()==Live;
        float sweet=1;
        if(isPunch(move)) {
            int arm=leadHand(move)?source.leadSide():sideStride-source.leadSide();
            auto joint=[&](int bone) {
                return liveCross?mix(oldSource.at[bone],source.pose.at[bone],fraction):source.pose.at[bone];
            };
            Vec shoulder=joint(Shoulder+arm),elbow=joint(Elbow+arm);
            Vec fist=liveCross?mix(before,now,fraction):now;
            float span=length(elbow-shoulder)+length(fist-elbow);
            float reach=length(fist-shoulder)/span;
            sweet=move==Hook?.98f-.37f*ramp(.74f,.98f,reach):.66f+.43f*ramp(.46f,.95f,reach);
        }
        Vec receiving=target.doll.active?target.doll.velocity:target.velocity;
        float relative=dot(source.velocity-receiving,source.forward);
        bool fittedJab=move==Lead&&part==0;
        Vec targetStep=((zone.from+zone.to)-(previous[part].from+previous[part].to))*.5f;
        Vec strikeStep=liveCross?crossMotion.step(fight,index,slice,fraction,now-before,targetStep):now-before;
        Vec limb=(fittedJab?surface.fistStep+source.jabDeflection:strikeStep)/stepTime-source.velocity;
        float drive=std::max(dot(limb,source.forward),.66f*length(limb));
        if(move==Hook) {
            Vec toward=unit(center-contact,approach);
            float closing=sat(dot(approach,toward));
            drive=length(limb)*(.46f+.54f*closing);
            relative=dot(source.velocity-receiving,approach);
        }
        float speed=std::clamp(.86f*drive+2.58f,minimumStrikeSpeed,move==Lead?8.5f:10.5f);
        float effective=source.mass(move);
        float support=target.stats().kg*(line==0||(move==Push&&part==0)?.27f:.48f);
        Vec relativeStep=strikeStep-targetStep;
        float incident=std::max(2.5f,speed+relative);
        float load=1;
        if(move==Drive&&part==0&&drive<minimumStrikeSpeed) {
            float closing=dot(relativeStep,source.forward)/stepTime;
            load=mix(sat(closing/incident),1.f,ramp(0,minimumStrikeSpeed,drive));
        }
        if(stomp) load=mix(.2f,1.f,ramp(0,2.5f,-limb.y));
        float impulse=effective*support/(effective+support)*incident*load;
        impulse*=clean*sweet*source.movePower*boxing[source.punches.route].force;
        float factor=line==0?1.69f:part==0?1.41f:line==1?.94f:.33f;
        if(source.stomp()) factor*=1.55f;
        else if(lowSweep) factor*=1.35f;
        if(move==Push) {
            if(!surface.shoe) factor*=.68f*ramp(0.f,6.f,drive);
            else if(part!=0) factor*=.62f;
        }
        if(move==Drive) factor+=.143f*ramp(1.005f,1.09f,sweet);
        float damage=std::min(135.f,impulse*factor*(counter?1.32f:1.f)*(1+.21f*target.body.felt())/target.stats().toughness);
        Result result=counter?Counter:Hit;
        Site site=part==0?Crown:line==1?(now.y<target.pose.at[Waist].y?Pelvis:Ribs):
            sideSite(std::abs(now.y-target.pose.at[Knee+side].y)<.085f?LKnee:part%2?LShin:LThigh,side);
        if(line==2&&target.doll.active)
            site=sideSite(length(contact-target.pose.at[Knee+side])<.12f?LKnee:
                length(contact-target.pose.at[Ankle+side])<.10f?LAnkle:part%2?LShin:LThigh,side);
        if (covered) {
            float weakness=line==2?target.body.leg(side):target.body.arm(shield)+.55f*target.body.arm(sideStride-shield);
            bool crushed=target.balance<=impulse*(.64f+.24f*weakness);
            result=crushed?Crushed:Blocked;
            damage*=crushed?.38f:0.f;
        }
        if(intercept) {
            Vec elbow=mix(previous[part].from,zone.from,fraction);
            site=sideSite(part%2?LHand:length2(contact-elbow)<sq(.075f)?LElbow:LForearm,shield);
        }
        if(stomp&&(intercept||!surface.shoe||!target.doll.canGroundKick())) damage*=pinned?.6f:.35f;
        else if(intercept||(line==2&&(covered||(move!=Chop&&!lowSweep)))) damage=0;
        int stun=result==Blocked?(move==Lead?10:13):result==Crushed?37:hitStun(move,source.punches.route,counter);
        if(load<1) stun=std::max(1,int(std::round(stun*load)));
        int advantage=stun-source.remaining()+1;
        earliest={result,move,part==0?Skull:Region(line),index,0,advantage,damage,impulse,contact,site,fraction,source.punches.route,stun};
        earliest.travel=unit(fittedJab?surface.relativeStep:relativeStep,source.forward);
        earliest.strikingPart=surface.strikingPart;
        earliest.guardPart=surface.guardPart;
        earliest.shoe=surface.shoe;
    }
    return earliest;
}

void Fight::report(Impact impact) {
    impact.frame=frame;
    bool simultaneous=last.frame==frame&&last.hits>0&&impact.hits>0&&last.attacker!=impact.attacker;
    bool sameTick=last.frame==frame&&last.attacker!=impact.attacker&&last.result!=Quiet;
    trade=sameTick?last:Impact{};
    last=impact;
    if(sameTick&&last.result==Miss&&trade.result!=Miss) std::swap(last,trade);
    if(simultaneous) {
        if((trade.result==Knockout&&last.result!=Knockout)||
           ((trade.result==Knockout)==(last.result==Knockout)&&trade.damage>last.damage)) std::swap(last,trade);
        last.advantage=player[trade.attacker].stun-player[last.attacker].stun;
        trade.advantage=-last.advantage;
    }
    if(last.result!=Miss) lastContact=last;
    serial++;
}
static void cancelMove(Fighter &fighter) {
    fighter.fromClinch=false;
    fighter.gripLackedSupport=false;
    fighter.rebound={};
    fighter.jabDeflection={};
    fighter.punches={};
    fighter.move=Idle; fighter.stateAge=0; fighter.connected=true; fighter.guarding=false;
}
void Fighter::interrupt() {
    interrupted=pose;reactionAge=0;
    clearShift();
    interruptedMove=Idle;
    tripTurn=0;
    if(tripFoldTicks<tripFoldFrames) tripFoldTicks=0;
    cancelMove(*this);buffer=0;
}
static void distribute(Fighter &source,Fighter &target,const Impact &impact,float injury) {
    Body &striker=source.body,&receiver=target.body;
    int side=leadHand(impact.move)?source.leadSide():sideStride-source.leadSide();
    striker.stress(.10f+impact.impulse*.0026f);
    receiver.stress(.16f+impact.impulse*.0068f);
    bool blocked=impact.result==Blocked||impact.result==Crushed;
    float force=impact.impulse*injuryScale*injury;
    if(blocked) {
        float recoil=force*.55f;
        if (isPunch(impact.move)) {
            striker.loadFinger(side,impact.strikingPart,recoil*1.15f);
            striker.load(sideSite(LHand,side),recoil*.54f);
            striker.load(sideSite(LWrist,side),recoil*.52f);
            striker.load(sideSite(LElbow,side),recoil*.16f);
        } else if(impact.move==ShortKnee||(impact.move==Push&&!impact.shoe)) {
            striker.load(sideSite(LKnee,side),recoil*.41f);
        } else {
            striker.load(sideSite(LFoot,side),recoil*.66f);
            striker.load(sideSite(LAnkle,side),recoil*.24f);
            striker.load(sideSite(LShin,side),recoil*.21f);
        }
    }
    float load=force/target.stats().toughness;
    if(blocked&&impact.region!=Base) load*=.60f;
    float direct=impact.region==Base?(blocked?.32f:.65f):blocked?.78f:eyeSite(impact.site)?2.24f:1.06f;
    receiver.load(impact.site,load*direct);
    if (blocked && impact.region!=Base) {
        int arm=impact.site>=RightShoulder?sideStride:0;
        receiver.loadFinger(arm,impact.guardPart,load*.78f);
        receiver.load(sideSite(LUpper,arm),load*.39f);
        receiver.load(sideSite(LShoulder,arm),load*.27f);
        receiver.load(sideSite(LWrist,arm),load*.37f);
        if(impact.site!=sideSite(LHand,arm)) receiver.load(sideSite(LHand,arm),load*.22f);
    } else if(impact.site==LForearm||impact.site==RightForearm||impact.site==LElbow||impact.site==RightElbow||
              impact.site==LHand||impact.site==RightHand) {
        int arm=impact.site>=RightShoulder?sideStride:0;
        receiver.load(sideSite(LUpper,arm),load*.39f);
        receiver.load(sideSite(LShoulder,arm),load*.27f);
    } else if (impact.region==Skull) {
        if(eyeSite(impact.site)) receiver.load(Crown,load*.78f);
        receiver.load(Cervical,load*.42f);
        receiver.load(impact.site==Jaw?Crown:Jaw,load*.37f);
    } else if (impact.region==Torso) {
        receiver.load(Spine,load*.34f);
        receiver.load(impact.site==Ribs?Pelvis:Ribs,load*.31f);
    } else {
        int leg=impact.site>=RightThigh?sideStride:0;
        receiver.load(sideSite(LAnkle,leg),load*.26f);
        receiver.load(sideSite(LFoot,leg),load*.17f);
        receiver.load(sideSite(impact.site==sideSite(LKnee,leg)?LShin:LKnee,leg),load*.23f);
    }
}
static void applyHit(Fight &fight,Impact impact,int slice) {
    Fighter &source=fight.player[impact.attacker],&target=fight.player[1-impact.attacker];
    source.connected=true;
    if(source.punches.route!=Unlinked) source.punches.contact=source.stateAge;
    if(isKick(impact.move)) {
        int rear=sideStride-source.leadSide();
        Vec hip=source.pose.at[Hip+rear];
        source.contactPoint=source.pose.at[Ankle+rear]-hip;
        source.contactKnee=source.pose.at[Knee+rear]-hip;
        if(source.fromClinch&&impact.move==ShortKnee) source.aim=source.pose.at[Knee+rear];
        if(impact.move==Push) source.contactShoe=source.pose.rotation[Ankle+rear];
        if(impact.move==Chop&&!target.doll.active) {
            Vec away=unit(source.pose.at[Knee+rear]-impact.point,-source.forward);
            float speed=impact.impulse/source.mass(impact.move);
            source.rebound=unit(away*.8f-impact.travel)*std::min(speed*.75f,3.4f);
        }
    } else if(impact.move==Hook) {
        int lead=source.leadSide();
        Vec shoulder=source.pose.at[Shoulder+lead];
        source.contactElbow=source.pose.at[Elbow+lead]-shoulder;
        source.contactPoint=source.pose.at[Wrist+lead]-shoulder;
    } else source.contactPoint=tip(source,source.pose);
    source.contactAge=source.stateAge+(slice+impact.fraction)/slices;
    if(target.fromClinch&&target.judoka()) fight.guideClinchHand(1-impact.attacker,target.stateAge+(slice+impact.fraction)/slices);
    source.clearShift();
    target.clearShift();
    target.interrupted=target.pose;
    target.interruptedMove=target.move;
    target.reactionAge=0;
    bool block=impact.result==Blocked;
    if(impact.region==Skull&&!block&&impact.result!=Crushed) impact.site=faceSite(fight.rigs[target.id],target.pose,impact.point);
    const Impact &prior=fight.lastContact;
    bool sameSide=prior.attacker==impact.attacker&&prior.stunFrames>0;
    if(sameSide&&impact.route>FirstJab) {
        impact.gap=std::max(0,fight.frame-prior.frame-prior.stunFrames);
        impact.trap=prior.result==Blocked&&impact.result==Counter&&target.move==Lead&&target.phase()==Windup&&target.stateAge+1==impact.gap;
    }
    impact.damage*=fight.tuning.scale(Tuning::Damage);
    if(!block) {
        bool combo=sameSide&&target.stun&&prior.hits>0;
        impact.hits=combo?prior.hits+1:1;
        impact.totalDamage=std::min(impact.damage,target.vitality)+(combo?prior.totalDamage:0);
    }
    if(impact.route!=Unlinked) {
        impact.stringDamage=std::min(impact.damage,target.vitality);
        if(sameSide&&impact.route>FirstJab&&
           (boxing[prior.route].jab==impact.route||boxing[prior.route].cross==impact.route))
            impact.stringDamage+=prior.stringDamage;
    }
    fight.react(impact);
    float previous=target.body.injury(impact.site);
    distribute(source,target,impact,fight.tuning.scale(Tuning::Injury));
    impact.localDamage=target.body.injury(impact.site)-previous;
    target.takeDamage(impact.damage,fight.tuning.scale(Tuning::Gray));
    impact.staminaLoss=std::min(target.balance,impact.impulse*(block?.64f:impact.region==Base?.89f:.33f));
    target.balance-=impact.staminaLoss;
    target.regen=block?51:42;
    bool hook=impact.move==Hook;
    Vec momentum=impact.travel*impact.impulse;
    Vec shove=flat(momentum);
    float mass=target.stats().kg;
    if(target.doll.active) {
        auto& down=target.doll;
        Vec incoming=momentum/mass;
        down.velocity+=flat(incoming);
        if(target.ragdoll.live&&target.vitality>0) joltBody(target,impact);
        if(impact.region==Base) {
            int leg=impact.site>=RightThigh;
            down.deflectionSpeed[leg]+=limit(incoming*3.2f,2.5f);
        }
        if(source.downKick()) {
            Vec away=unit(source.pose.at[Hip+sideStride-source.leadSide()]-impact.point,-source.forward);
            float speed=impact.impulse/source.mass(impact.move);
            source.rebound=unit(away*.4f-impact.travel)*std::min(speed*.63f,3.4f);
        }
        int remaining=(down.recoverySlices()+slices-1)/slices;
        impact.advantage=std::max(impact.stunFrames,remaining)-source.remaining()+1;
    } else {
        target.velocity+=shove/mass;
    }
    source.velocity-=shove/source.stats().kg;
    int stun=impact.stunFrames+1;
    float intensity=std::min(1.24f,impact.impulse*1.55f/mass);
    float back=std::max(0.f,-dot(impact.travel,target.forward))*intensity;
    const auto& body=target.pose.at;
    float brace=block?.46f:1.f;
    float scale=target.stats().height;
    float response=brace*5.f/ticksPerSecond;
    float rollInertia=mass*.55f*sq(.218f*scale);
    target.twist=impact.yawResponse(body[Chest],target.stats());
    target.lean=std::clamp(response*dot(cross(impact.point-body[Root],momentum),target.forward)/rollInertia,-.34f,.34f);
    target.swayBack=back*(block?.012f:impact.move==Push?.044f:impact.region==Base?.008f:.024f);
    target.neckSnap=back*(block?.16f:impact.region==Skull?.34f:impact.region==Base?-.27f:.39f);
    if (block) {target.guardStun=stun;target.recoil=.19f*back;}
    else {
        target.stun=target.stunTotal=std::max(2,stun);
        target.guardStun=0;
        target.wasCounter=impact.result==Counter;
        target.recoil=sat(back*(impact.region==Skull?1.27f:impact.move==Push?.85f:.24f));
        target.stumble=intensity*(impact.region==Skull?.10f:impact.move==Push?.22f:impact.region==Base?.80f:.73f);
    }
    if(!fight.infiniteHealth&&(target.vitality<=0||target.body.critical())) impact.result=Knockout;
    int hitstop=impact.result==Knockout?10:(block||hook)?3:impact.move==Lead?4:7;
    if(impact.move==Drive&&(impact.result==Hit||impact.result==Counter)) {
        int full=hitStun(impact.move,impact.route,impact.result==Counter);
        hitstop=std::max(1,(hitstop*impact.stunFrames+full/2)/full);
    }
    fight.freeze=std::max(fight.freeze,hitstop);
    fight.report(impact);
}
void Fighter::takeDamage(float damage,float gray) {
    float lost=std::min(damage,vitality);
    vitality-=lost;
    recoverable=vitality>0?std::min(24.f,recoverable+gray*lost):0.f;
}
void Fight::checkFinish() {
    if (winner>=0) return;
    if(infiniteHealth) {
        for(auto &fighter:player) {
            fighter.vitality=maxVitality;
            fighter.recoverable=0;
            auto &body=fighter.body;
            body.trauma={};
            body.fingers[0]=body.fingers[1]={};
            body.recent=SiteCount;
            body.pain=0;
        }
        return;
    }
    for (auto &fighter:player) if(fighter.body.critical()) fighter.vitality=fighter.recoverable=0;
    bool out0=player[0].phase()==Finished,out1=player[1].phase()==Finished;
    if (!out0&&!out1) return;
    winner=out0&&out1?2:out0?1:0;
    tie={};
    if(visionStop()) pin={};
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        if(fighter.body.visionLost()&&fighter.vitality>0) fighter.interrupt();
        if (fighter.vitality<=0&&(!fighter.doll.active||fighter.doll.ground>=.27f)) {
            const Impact &received=trade.result!=Quiet&&trade.attacker!=index?trade:last;
            Vec forward=player[1-index].forward;
            Vec travel=received.result==Knockout?flat(received.travel):-fighter.forward;
            travel=unit(travel+forward*std::max(0.f,.38f-dot(travel,forward)),forward);
            float momentum=std::min(1.55f,received.impulse/fighter.stats().kg);
            fall(index,travel*(.61f+momentum)+cross(up,travel)*(.24f*fighter.stats().lead));
        }
    }
}
void Fight::timeout() {
    if (winner!=-1) return;
    auto score=[](const Fighter &fighter) {
        return fighter.vitality-20.f*(fighter.body.leg(0)+fighter.body.leg(sideStride));
    };
    float difference=score(player[0])-score(player[1]);
    winner=std::abs(difference)<.01f?2:difference>0?0:1;
    tie={};
}
static void breakHold(Fight &fight) {
    int owner=std::max(0,fight.tie.owner);
    Move move=fight.tie.owner>=0?fight.tie.move:fight.player[owner].move;
    for (auto &fighter:fight.player) {
        fighter.interrupt();fighter.stun=11;fighter.velocity=-fighter.forward*1.6f;
    }
    if(move==Sasae&&fight.tie.age>0) {
        Fighter &thrower=fight.player[owner];
        thrower.interruptedMove=Sasae;
        int lead=thrower.leadSide()/sideStride;
        Vec away=unit(thrower.pos-fight.player[1-owner].pos,-thrower.forward);
        thrower.velocity=away*1.6f;
        for(int foot:{0,1}) {
            FootPlant &plant=thrower.feet[foot];
            int ankle=Ankle+foot*sideStride;
            if(foot!=lead) {
                plant.position=flat(thrower.pose.at[ankle]);
                plant.heading=unit(flat(thrower.pose.rotation[ankle].z),plant.heading);
            }
            plant.phase=1;
        }
    }
    fight.tie={}; fight.freeze=4;
    fight.report({Broken,move,Torso,owner,0,0,0,0,(fight.player[0].pos+fight.player[1].pos)*.5f+up*1.25f});
}
static void turnHead(Fighter &fighter,const Pose &prior) {
    constexpr float steady=.022f,knocked=.074f,comfortable=.45f;
    Basis &head=fighter.pose.rotation[Head],&neck=fighter.pose.rotation[Neck];
    const Basis &before=prior.rotation[Head];
    float jolt=fighter.jolt(),delta=length(head.z-before.z);
    if(delta>knocked) head=blendBasis(before,head,knocked/delta);
    if(fighter.doll.active||jolt>=1) return;
    Basis carried=fighter.pose.rotation[Chest]*prior.rotation[Chest].inverse()*before;
    const Basis &from=turnBetween(carried,head)<turnBetween(before,head)?carried:before;
    float turn=turnBetween(from,head),most=mix(steady,knocked,jolt);
    if(turn>most) head=partialRotation(head*from.inverse(),most/turn)*from;
    float strain=turnBetween(neck,head);
    if(strain>comfortable) neck=partialRotation(head*neck.inverse(),.5f*(1-jolt)*(1-comfortable/strain))*neck;
}
static void plantFeet(Fighter &fighter) {
    for(int foot:{0,1}) {
        int ankle=Ankle+sideStride*foot;
        FootPlant &plant=fighter.feet[foot];
        plant={};plant.position=flat(fighter.pose.at[ankle]);
        plant.heading=unit(flat(fighter.pose.rotation[ankle].z),fighter.forward);
    }
}
static void followThrow(Fight &fight,const Pose (&prior)[2]) {
    Fighter &owner=fight.player[fight.follow.owner];
    if(fight.tie.owner>=0||!owner.stun||owner.doll.active) {fight.follow={};return;}
    owner.pose=throwPose(fight,fight.follow,fight.follow.age+owner.reactionAge,prior)[fight.follow.owner];
    plantFeet(owner);
    if(owner.reactionAge<fight.follow.finish()) return;
    owner.interrupted=owner.pose;
    owner.reactionAge=0;
    fight.follow={};
}
static void handleTie(Fight &fight) {
    Tie &tie=fight.tie;
    Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    if(tie.move==Clinch) {
        if(tie.age<Tie::breakFrames&&(other.pressed&Throw)) {breakHold(fight);return;}
        bool facesRight=dot(other.pos-owner.pos,fight.axis)>0;
        if(owner.buffer) tie.choice=owner.pending;
        else if(tie.choice==Idle&&tie.age>=Tie::settleFrames) tie.choice=clinchChoice(owner,owner.input&Cross,leaning(owner.input),facesRight);
        owner.buffer=0;
        bool matching=other.buffer&&throwGuess(other.input,leaning(other.input),facesRight)==other.pending;
        other.buffer=matching?2:0;
        if(++tie.age<=Tie::breakFrames) return;
        if(tie.age>Tie::choiceFrames) {breakHold(fight);return;}
        if(tie.choice==Idle) return;
        bool strike=!isGrab(tie.choice);
        if(!strike) {
            if(matching&&stopsThrow(other.pending,tie.choice)) {breakHold(fight);return;}
            Pose first=fight.displayPose(0);
            fight.player[1].pose=fight.displayPose(1);
            fight.player[0].pose=first;
            fight.gripAge=0;
        }
        for(int index:{0,1}) {
            Fighter &fighter=fight.player[index];
            fighter.interrupt();
            tie.origin[index]=fighter.pos;
            tie.heading[index]=fighter.forward;
            tie.entryVelocity[index]={};
        }
        if(strike) {
            owner.pending=tie.choice;owner.buffer=1;
            owner.fromClinch=tie.choice==ShortKnee||tie.choice==Hook;
            fight.tie={};
        } else {
            tie.move=tie.choice;tie.age=0;
            if(tie.move!=Trip) {
                tie.anchor=(owner.pos+other.pos)*.5f;
                for(int index:{0,1}) for(int foot:{0,1}) tie.soles[index][foot]=fight.player[index].pose.at[Ankle+foot*sideStride];
            }
            owner.balance=std::max(0.f,owner.balance-moves[tie.move].cost*fight.tuning.scale(Tuning::Cost));
        }
        return;
    }
    if(tie.move==Sasae&&tie.age==Tie::blockFrame) {
        int planted=owner.leadSide();
        float floor=soleHeight(owner.pose.rotation[Ankle+planted],fight.rigs[owner.id],planted!=0);
        if(owner.pose.at[Ankle+planted].y>floor+.006f||std::abs(sasaeGap(fight))>.008f) {
            breakHold(fight);
            return;
        }
    }
    if(tie.age<tie.duration()) {
        if(tie.age==tie.duration()-1) {
            Pose prior=fight.displayPose(1-tie.owner);
            tie.priorRoot=prior.at[Root];
        }
        tie.age++;
        return;
    }
    bool sweep=tie.move==FootSweep;
    if(fight.gripAge>0) {
        Pose pose=fight.displayPose(0);
        fight.player[1].pose=fight.displayPose(1);
        fight.player[0].pose=pose;
        fight.gripAge=0;
    }
    Vec velocity=(other.pose.at[Root]-tie.priorRoot)*ticksPerSecond;
    Vec direction=unit(flat(velocity),-other.forward);
    float force=owner.stats().kg/other.stats().kg;
    fight.fall(1-tie.owner,velocity,tie.move);
    other.doll.landingDamage=(sweep?47.f:tie.move==ShoulderThrow?170.f:tie.move==Sasae?52.f:tie.move==BodyDrop?55.f:tie.move==HipThrow?125.f:92.f)*force*owner.movePower;
    owner.body.stress(.32f);
    owner.interrupted=owner.pose;owner.reactionAge=0;
    owner.velocity=tie.move==Sasae?-flat(velocity)*(.18f/force):-direction*(sweep?.43f:1.36f);
    plantFeet(owner);
    if(keyedThrow(tie.move)) {fight.follow=tie;owner.velocity={};}
    owner.stun=keyedThrow(tie.move)?tie.finish()+Tie::releaseStun:sweep?11:tie.move==Sasae?13:Tie::releaseStun;
    fight.tie={};
}
static bool clearOfShoes(Vec point,const Fighter &other,float radius) {
    for(int foot:{Ankle,RAnkle}) {
        Vec heel=other.pose.at[foot];
        Vec ball=heel+other.pose.rotation[foot].z*(.149f*other.stats().height/1.8f);
        if(length2(point-closest(point,heel,ball))<sq(radius)) return false;
    }
    return true;
}
static bool holdPushSupport(const Fighter &fighter,const Fighter &other,const Rig &rig) {
    if(fighter.interruptedMove!=Push||fighter.reactionAge>16||fighter.doll.active) return false;
    if(length2(fighter.pos-other.pos)<sq(.70f)) return false;
    if(!fighter.feet[0].grounded()||!fighter.feet[1].grounded()||length2(fighter.velocity)>=sq(.75f)) return false;
    int lead=fighter.leadSide()/sideStride,rear=1-lead;
    int hip=Hip+rear*sideStride,ankle=Ankle+rear*sideStride;
    if(fighter.interrupted.at[ankle].y<fighter.interrupted.at[hip].y-.20f) return false;
    const Pose &pose=fighter.pose;
    if(pose.at[ankle].y<=soleHeight(pose.rotation[ankle],rig,rear)+.003f) return false;
    const FootPlant &support=fighter.feet[lead];
    Vec pivot=support.position+support.heading*(.149f*fighter.stats().height/1.8f);
    return clearOfShoes(pivot,other,.215f);
}
static float guardClearance(const Fighter &fighter,const Rig &rig,Vec head,int hand,Vec axis) {
    const auto &pose=fighter.pose;
    if(length2(pose.fist(hand*sideStride)-head)>sq(.28f)) return 0;
    auto shape=handShape(rig,pose,hand);
    Vec lo=shape.front().from,hi=lo;
    float widest=0;
    for(const auto &part:shape) {
        widest=std::max(widest,part.radius);
        for(Vec p:{part.from,part.to}) {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
    }
    float depth=0;
    for(auto& feature:jab::roster[fighter.id].head) if(feature.radius>0) {
        Vec point=head+pose.rotation[Head]*feature.center*.001f;
        Vec nearest{std::clamp(point.x,lo.x,hi.x),std::clamp(point.y,lo.y,hi.y),std::clamp(point.z,lo.z,hi.z)};
        if(length2(nearest-point)>sq(feature.radius*.001f+widest+.010f)) continue;
        for(auto& part:shape) {
            Vec delta=closest(point,part.from,part.to)-point;
            float radius=feature.radius*.001f+part.radius+.009f;
            float gap=sq(radius)-length2(delta);
            if(gap<=0) continue;
            float along=std::max(0.f,dot(axis,delta));
            depth=std::max(depth,std::sqrt(sq(along)+gap)-along);
        }
    }
    return depth;
}
static void clearGuard(Fighter &fighter,const Rig &rig,const Fighter &other,const Pose &prior) {
    auto &pose=fighter.pose;
    bool watching=other.doll.active&&(fighter.move==Idle||fighter.move==Chop||fighter.downKick());
    if(!watching&&(fighter.block<=0||fighter.move!=Idle)) return;
    Vec head=jab::head(pose,fighter.id);
    if(watching) {
        for(int hand:{0,1}) {
            int side=hand*sideStride;
            Vec out=cross(up,fighter.forward)*(hand?-1.f:1.f);
            Vec axis=unit(out+fighter.forward*.3f);
            for(int pass=0;pass<2;pass++) {
                float depth=guardClearance(fighter,rig,head,hand,axis);
                if(depth<=0) break;
                Vec pole=pose.at[Elbow+side]-pose.at[Shoulder+side];
                guideArm(pose,rig,side,pose.fist(side)+axis*std::min(.055f,depth),pole,1);
            }
        }
    } else {
        float gap=std::max(guardClearance(fighter,rig,head,0,fighter.forward),guardClearance(fighter,rig,head,1,fighter.forward));
        float tuck=std::min(.37f,gap/.081f)*fighter.block*(1-fighter.duck);
        auto &neck=pose.rotation[Neck];
        Vec axis=cross(up,fighter.forward);
        float priorBend=math::atan2(dot(axis,cross(prior.rotation[Neck].y,neck.y)),dot(prior.rotation[Neck].y,neck.y));
        float bend=std::clamp(tuck,std::max(0.f,priorBend-.035f),std::max(0.f,priorBend+.042f));
        if(bend>0) neck=turnAround(axis,-bend)*neck;
    }
}
void Fight::tick(uint16_t first,uint16_t second) {
    Vec toward=player[1].pos-player[0].pos;
    bufferCommand(player[0],first,axis,toward,tie,0);
    bufferCommand(player[1],second,axis,-toward,tie,1);
    if (freeze) { freeze--; return; }
    std::optional<std::array<Pose,2>> prior;
    if(flowing) prior.emplace(std::array<Pose,2>{player[0].pose,player[1].pose});
    if (winner>=0) finishAge++;
    if(winner<0&&tie.owner<0&&pin.owner<0) groundInput();
    if(pin.owner>=0) {
        int top=pin.owner;
        for(auto &fighter:player) advanceBreath(fighter);
        if(winner<0) advancePin();
        auto &down=player[1-top];
        float load=ramp(5,Pin::entry,pin.age)*(.28f+.33f*pin.pressure);
        down.pose.expansion=down.landedBreath()*(1-load);
        player[top].pose.expansion=player[top].breath();
        for(auto &fighter:player) {fighter.pressed=0;fighter.buffer=0;}
        if(prior) advanceDrops(*prior);
        frame++;
        return;
    }
    if (tie.owner!=-1) handleTie(*this);
    gripAge=tie.owner>=0?0:std::max(0,gripAge-1);
    Vec kneeStart[2];
    float guardStart[]={player[0].block,player[1].block};
    for(int index:{0,1}) {
        auto &fighter=player[index];
        auto &opponent=player[1-index];
        fighter.pressed=0;
        if(fighter.tripFoldTicks>0) fighter.tripFoldTicks--;
        beginFrame(fighter,opponent,rigs[opponent.id],winner<0&&tie.owner<0,tuning,axis);
        if(fighter.recoverable>0&&winner<0&&tie.owner<0&&!fighter.doll.active&&fighter.move==Idle&&
           !fighter.stun&&!fighter.guardStun&&frame-lastContact.frame>=2*ticksPerSecond&&separation()>=1.70f) {
            float recovered=std::min(fighter.recoverable,float(tuning.value[Tuning::Healing])/ticksPerSecond);
            fighter.vitality=std::min(maxVitality,fighter.vitality+recovered);
            fighter.recoverable-=recovered;
        }
        if(fighter.fromClinch&&fighter.judoka()&&fighter.stateAge>0) {
            int lead=fighter.leadSide();
            fighter.pose.at[Elbow+lead]=fighter.freeClinchElbow;
            fighter.pose.at[Wrist+lead]=fighter.freeClinchWrist;
        }
        if(fighter.move==ShortKnee) kneeStart[index]=tip(fighter,fighter.pose);
    }
    for(int index:{0,1}) if(player[index].move==ShortKnee) prepareKneeCounter(player[index],player[1-index]);
    Pose initial[]={player[0].pose,player[1].pose};
    CrossMotion crossMotion[2];
    for (int slice=0;slice<slices;slice++) {
        Vec priorPosition[2]={player[0].pos,player[1].pos};
        bool struck[2]{};
        if(tie.owner>=0) placeClinch(*this,tie.motionAge(tie.age-1+(slice+1.f)/slices));
        Vec line=player[1].pos-player[0].pos;
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            if (fighter.doll.active) solveDoll(index,index?-line:line,slice);
            else if (tie.owner<0) {
                struck[index]=(fighter.guardStun||fighter.stun)&&fighter.reactionAge<16&&received(index);
                advance(fighter,axis,index?-line:line,slice,winner<0,tuning,struck[index]);
            }
        }
        checkFinish();
        if(tie.owner<0) {
            bool firstDown=player[0].doll.active,secondDown=player[1].doll.active;
            if(!firstDown&&!secondDown) separate(player[0],player[1],.61f+.105f*std::min(player[0].duck,player[1].duck));
            else if(firstDown!=secondDown) clearDowned(player[firstDown?1:0],player[firstDown?0:1]);
        }
        Pose old[2]={player[0].pose,player[1].pose};
        for(auto &fighter:player) boundary(fighter);
        Vec approach=player[0].velocity-player[1].velocity;
        float forecast=separation()-std::clamp(dot(unit(line),approach)*.115f,0.f,.32f);
        float turnRate=-dot(approach,cross(up,line))/std::max(.25f,length2(line));
        const FootPlant leadFeet[]={player[0].feet[player[0].leadSide()/sideStride],player[1].feet[player[1].leadSide()/sideStride]};
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            fighter.reactionAge=std::min(100.f,fighter.reactionAge+1.f/slices);
            if(struck[index]) {
                Vec motion=fighter.pos-priorPosition[index];
                for(int bone=0;bone<BoneCount;++bone)
                    if(bone!=Ankle&&bone!=RAnkle&&bone!=Knee&&bone!=RKnee) fighter.interrupted.at[bone]+=motion;
            }
            if(tie.owner>=0||follow.owner==index||(fighter.doll.active&&fighter.doll.ground>=bracePlant)) continue;
            if(last.result==Broken&&fighter.interruptedMove==Sasae&&fighter.stun&&fighter.reactionAge<=10) {
                fighter.face(index?-line:line,.033f);
                continue;
            }
            float rate=turnRate;
            if(fighter.enterTurn>0&&isGrab(fighter.move)&&fighter.stateAge<fighter.enterTurn) {
                float turn=dot(unit(index?-line:line),cross(up,fighter.forward));
                rate=std::copysign(5.6f,turn);
            }
            if(fighter.move==Idle&&!fighter.doll.active) {
                Vec toward=unit(index?-line:line);
                rate+=dot(toward,cross(up,fighter.forward))*8.f;
            }
            const Fighter &other=player[1-index];
            bool hold=holdPushSupport(fighter,other,rigs[fighter.id]);
            if(fighter.reactionAge==1.f/slices) {
                Vec heel=fighter.interrupted.at[Ankle+fighter.leadSide()];
                fighter.recoverPushPivot=hold&&clearOfShoes(heel,other,.15f);
            }
            fighter.plant(forecast,fighter.doll.active&&fighter.doll.ground<bracePlant,hold,rate,
                          fighter.stats().lead==other.stats().lead?nullptr:&leadFeet[1-index]);
            if(other.doll.active&&!fighter.doll.active) {
                int lead=fighter.leadSide()/sideStride;
                stepAround(other,fighter.feet[lead],1.42f*fighter.stats().lead);
                stepAround(other,fighter.feet[1-lead],0);
            }
        }
        float time=(slice+1.f)/slices;
        Pose next=animate(0,time,guardStart[0]);
        player[1].pose=animate(1,time,guardStart[1]);
        player[0].pose=next;
        for(int index:{0,1}) if(player[index].move==Drive) {
            crossMotion[index].hand[slice]=tip(player[index],old[index]);
            crossMotion[index].freeHand[slice]=tip(player[index],player[index].pose);
            crossMotion[index].translation=player[index].pos-priorPosition[index];
        }
        const bool keyed=tie.owner>=0&&keyedThrow(tie.move);
        if(keyed) {
            auto poses=throwPose(*this,tie,tie.age-1+time,old);
            for(int index:{0,1}) player[index].pose=poses[index];
        }
        if(follow.owner>=0) followThrow(*this,old);
        if(tie.move==Sasae) propStep(tie.age-1+time);
        if(!keyed) for(int index:{0,1}) guideTripLeg(index,time);
        if(tie.move==Sasae) sasaeGrip(old,tie.age-1+time);
        else if(plum())
            for(int index:{0,1}) plumArms(index,old[index],tie.age-1+time);
        else if(tie.owner>=0&&!keyed)
            for(int index:{0,1}) holdArms(index,old[index],old[1-index]);
        if(tie.owner>=0) {
            if(!keyed&&!plum()) fitGrip(tie.owner,old[tie.owner],time);
        } else for(int index:{0,1}) {
            if(isGrab(player[index].move)&&!player[1-index].doll.active) fitGrip(index,old[index],time);
            if(plumStrike(index)) plumArms(index,old[index],player[index].stateAge+time);
        }
        float retract[2];
        for(int index:{0,1}) retract[index]=shoeObstruction(player[index],player[1-index],rigs[player[index].id],old[index]);
        if(!keyed) alignGaze();
        for(int index:{0,1}) {
            auto &fighter=player[index];
            fighter.reaction.advance();
            fighter.reaction.apply(fighter.pose);
            if(fighter.doll.active) landHands(index,old[index]);
            turnHead(fighter,old[index]);
            if(!fighter.doll.active) {
                if(tie.owner<0&&pin.owner<0) clearGuard(fighter,rigs[fighter.id],player[1-index],old[index]);
                seatHead(rigs[fighter.id],fighter.pose);
            }
            clearRaisedShoe(fighter,rigs[fighter.id],old[index],retract[index]);
            continueStrike(fighter,rigs[fighter.id],old[index],kneeStart[index]);
        }
        separateKicks(*this,old);
        for(int index:{0,1}) clearGroundKick(*this,index,old);
        for(int index:{0,1}) guideReturningLeg(player[index],player[1-index],old[index]);
        for(int index:{0,1}) if(player[index].move==ShortKnee) clearKneeHands(index,old[1-index]);
        if(tie.owner<0&&follow.owner<0&&winner<0) meetArms(*this,old,initial);
        for(int index:{0,1}) {
            auto &body=player[index];
            const Rig &rig=rigs[body.id];
            if(body.ragdoll.live) {
                body.pose=bodyPose(body.ragdoll,rig,body.id,old[index]);
                body.pose.expansion=mix(old[index].expansion,body.landedBreath(),mix(.02f,1.f,body.settled()));
                continue;
            }
            bool leaving=body.doll.active&&body.ragdoll.age<leaveTime;
            if(leaving) {
                body.pose=leaveBody(body.ragdoll,rig,body.id,body.pose);
                clearMat(body.pose,rig,body);
                body.interrupted=old[index];
            }
            bool throwing=isGrab(last.move)&&last.attacker==index&&body.reactionAge<40&&(body.move==Idle||body.stateAge<5);
            if(!leaving&&(tie.owner>=0||throwing)) steadyArms(body.ragdoll,rig,body.pose,old[index]);
            jointLimits(body,rig,body.pose,old[index],initial[index]);
            if(leaving) clearMat(body.pose,rig,body);
            if(!leaving) trackBody(body.ragdoll,rig,body.id,body.pose,old[index],stepTime);
        }
        if (winner>=0||tie.owner>=0||freeze) continue;
        Impact impacts[2]={testContact(*this,0,old,slice,crossMotion[0]),testContact(*this,1,old,slice,crossMotion[1])};
        for(int index:{0,1}) player[index].gripLackedSupport|=impacts[index].unsupported;
        Contact clash=sweepClash(*this,old);
        Contact check[2]={checkPush(*this,old,0),checkPush(*this,old,1)};
        float jam=std::min(check[0].fraction,check[1].fraction);
        if(jam<=1&&jam<clash.fraction&&jam<=impacts[0].fraction&&jam<=impacts[1].fraction) {
            int first=check[0].fraction<=check[1].fraction?0:1;
            float impulse=jamPush(*this,old,first,check[first],slice);
            report({Clash,Push,Base,first,0,0,0,impulse,check[first].point,SiteCount,jam});
            impacts[first]={};
            int other=1-first;
            if(check[other].fraction<=1&&check[other].fraction<=impacts[other].fraction) {
                jamPush(*this,old,other,check[other],slice);
                continue;
            }
            if(!impacts[other].result) continue;
            impacts[other]=testContact(*this,other,old,slice,crossMotion[other]);
        } else if(clash.fraction<=1&&
           (player[0].phase()==Windup||clash.fraction<=impacts[0].fraction)&&
           (player[1].phase()==Windup||clash.fraction<=impacts[1].fraction)) {
            meetStrike(*this,old,clash,slice);
            continue;
        }
        bool yielding[2]{};
        for(int index:{0,1}) {
            Fighter &source=player[index];
            if(!impacts[index].result||source.phase()!=Windup||source.move==Push||source.move==Hook) continue;
            if(source.downKick()&&player[1-index].doll.active) continue;
            int ankle=Ankle+sideStride-source.leadSide();
            Vec intended=source.pose.at[ankle];
            stopAt(source.pose,old[index],impacts[index].fraction);
            if(source.move==Round&&!source.downKick()&&player[1-index].move!=Push) {
                Capsule shin=strikingLeg(source,source.pose);
                Vec lever=shin.from-shin.to;
                float leverage=sat(dot(impacts[index].point-shin.to,lever)/std::max(.0001f,length2(lever)));
                Vec blocked=intended-source.pose.at[ankle];
                source.shinCarry=limit(source.shinCarry+blocked*(.065f*leverage),.044f);
            }
            yielding[index]=source.move==Lead&&source.phase()==Windup&&impacts[index].region==Skull&&impacts[index].result!=Blocked;
            if(yielding[index]) source.jabDeflection*=1-impacts[index].fraction;
            impacts[index]={};
        }
        for(int index:{0,1}) {
            Fighter &source=player[index];
            if(yielding[index]) yieldJab(source,player[1-index],rigs[source.id]);
            else source.jabDeflection={};
        }
        bool grab0=impacts[0].result==Grabbed, grab1=impacts[1].result==Grabbed;
        if (grab0&&grab1) { breakHold(*this); break; }
        if ((grab0&&!impacts[1].result)||(grab1&&!impacts[0].result)) {
            int owner=grab1?1:0;
            tie={};tie.owner=owner;tie.move=player[owner].move;
            tie.anchor=(player[0].pos+player[1].pos)*.5f;tie.direction=player[owner].forward;
            auto& grabber=player[owner];
            if(tie.move==Clinch) {
                grabber.pose=displayPose(owner);
                grabber.clinchReach=0;
            }
            if(grabber.buffer) tie.choice=grabber.pending;
            bool tech=isGrab(player[1-owner].move) && player[1-owner].stateAge<6;
            for(int index:{0,1}) {
                auto &fighter=player[index];
                tie.origin[index]=fighter.pos;tie.heading[index]=fighter.forward;
                tie.entryVelocity[index]=(fighter.pos-priorPosition[index])/stepTime;
                for(int foot:{0,1}) {
                    int ankle=Ankle+foot*sideStride;
                    Vec &plant=tie.soles[index][foot];
                    plant=fighter.pose.at[ankle];
                    float height=rigs[fighter.id].bind[ankle].y;
                    if(tie.move==Clinch&&plant.y>height+.001f) {
                        Vec stance=tie.anchor+tie.direction*(index==owner?-.31f:.31f);
                        plant=stance+limit(flat(fighter.feet[foot].position-stance),.32f)+up*height;
                    }
                }
                if(tie.move==Trip&&fighter.move==Push&&fighter.phase()!=Return) {
                    Vec offset=fighter.pose.at[Ankle+sideStride-fighter.leadSide()]-player[owner].pos;
                    float depth=dot(offset,tie.direction);
                    if(depth>-.04f&&depth<.30f) {
                        fighter.tripFoldTicks=Fighter::tripFoldFrames;
                        fighter.tripFoldDepth=depth;
                        fighter.tripFoldAcross=fighter.stats().lead*dot(offset,cross(up,fighter.forward));
                    }
                }
                if(fighter.fromClinch&&fighter.judoka()) guideClinchHand(index,fighter.stateAge+time);
                bool knee=tie.move==Clinch&&fighter.fromClinch&&fighter.move==ShortKnee;
                fighter.interrupt();fighter.velocity={};
                if(knee) fighter.interruptedMove=ShortKnee;
            }
            if (tech) breakHold(*this); else report(impacts[owner]);
            break;
        }
        float stop=std::min(impacts[0].fraction,impacts[1].fraction);
        for(int index:{0,1}) stopAt(player[index].pose,old[index],stop);
        for (Impact impact:impacts) if (impact.result&&impact.result!=Grabbed&&impact.fraction<=stop+.005f) applyHit(*this,impact,slice);
        for (auto &fighter:player) if (fighter.stun&&fighter.move!=Idle) cancelMove(fighter);
        checkFinish();
        if(freeze) break;
    }
    Vec line=movementLine(axis,player[1].pos-player[0].pos);
    if (tie.owner<0 && winner<0) axis=unit(axis+limit(line-axis,.078f));
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        if (fighter.stun) fighter.stun--;
        if (fighter.guardStun) fighter.guardStun--;
        if (fighter.move!=Idle) {
            fighter.stateAge++;
            Fighter &target=player[1-index];
            if(fighter.stomp()) target.ragdoll.quiet=0;
            if(fighter.downKick()&&target.ragdoll.live&&fighter.stateAge<fighter.start(fighter.move)-3)
                fighter.aim+=limit(downedTarget(fighter,target)-fighter.aim,.02f);
            if(fighter.fromClinch&&fighter.judoka()) guideClinchHand(index,fighter.stateAge);
            if (!fighter.connected && fighter.stateAge==fighter.start(fighter.move)+fighter.active(fighter.move)) {
                if(fighter.downKick()) {
                    int rear=sideStride-fighter.leadSide();
                    fighter.contactPoint=fighter.pose.at[Ankle+rear]-fighter.pose.at[Hip+rear];
                    fighter.contactKnee=fighter.pose.at[Knee+rear]-fighter.pose.at[Hip+rear];
                }
                Impact miss{Miss,fighter.move,None,index,0,-fighter.remaining(),0,0,{}};
                miss.route=fighter.punches.route;
                miss.unsupported=fighter.gripLackedSupport;
                report(miss);
                if(isGrab(fighter.move)) fighter.buffer=0;
            }
            if (fighter.stateAge>=fighter.duration(fighter.move)) cancelMove(fighter);
        }
        if(fighter.move==ShortKnee||fighter.kneeRelease>0) updateKneeRelease(index,kneeStart[index]);
    }
    for(int index:{0,1}) {
        Fighter &fighter=player[index];
        const Fighter &other=player[1-index];
        float &reach=fighter.clinchReach;
        if(fighter.move==Clinch) {
            int untilGrab=fighter.start(Clinch)-fighter.stateAge;
            bool incoming=other.move!=Idle&&other.phase()!=Return&&other.start(other.move)-other.stateAge<=untilGrab;
            if(reach==0&&incoming&&other.move!=Round) continue;
            reach=std::min(reach+.25f,ramp(0,.57f,strikeMotion(fighter,fighter.stateAge).reach));
        } else if(reach>0&&fighter.reactionAge>(last.result==Broken?3:1)) {
            if(other.move==Round&&fighter.doll.active&&fighter.doll.timer<1.5f/ticksPerSecond) continue;
            reach=std::max(0.f,reach-.25f);
        }
    }
    if(prior) advanceDrops(*prior);
    frame++;
}
}
