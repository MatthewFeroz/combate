#include "Fight.hpp"
#include "Contact.hpp"
#include "Motion.hpp"
#include <optional>

namespace fl {
const char *fighterStateName(FighterState state) {
    switch(state) {
        case FighterState::Neutral: return "Neutral";
        case FighterState::Walk: return "Walk";
        case FighterState::Crouch: return "Crouch";
        case FighterState::Guard: return "Guard";
        case FighterState::DashForward: return "DashFwd";
        case FighterState::DashBack: return "DashBack";
        case FighterState::Sidestep: return "Sidestep";
        case FighterState::Startup: return "Startup";
        case FighterState::Active: return "Active";
        case FighterState::Recovery: return "Recovery";
        case FighterState::Blockstun: return "Blockstun";
        case FighterState::Hitstun: return "Hitstun";
        case FighterState::CounterStagger: return "CounterStagger";
        case FighterState::GuardCrush: return "GuardCrush";
        case FighterState::Clinch: return "Clinch";
        case FighterState::Throw: return "Throw";
        case FighterState::Knockdown: return "Knockdown";
        case FighterState::Wakeup: return "Wakeup";
        case FighterState::Pin: return "Pin";
        case FighterState::KO: return "KO";
    }
    return "Neutral";
}

static FighterState classifyFighterState(const Fight &fight,int index) {
    const Fighter &f=fight.player[index];
    if(f.vitality<=0||f.body.visionLost()) return FighterState::KO;
    if(fight.pin.owner>=0) return FighterState::Pin;
    if(fight.tie.owner>=0) return fight.tie.move==Clinch?FighterState::Clinch:FighterState::Throw;
    if(f.doll.active) return f.doll.ground>=.55f?FighterState::Wakeup:FighterState::Knockdown;
    if(f.stun>0) {
        if(f.lastReaction==HitReaction::GuardCrush) return FighterState::GuardCrush;
        if(f.counterStaggerTimer>0||f.lastReaction==HitReaction::CounterStagger) return FighterState::CounterStagger;
        return FighterState::Hitstun;
    }
    if(f.guardStun>0) return FighterState::Blockstun;
    if(f.move!=Idle) {
        int s=f.start(f.move);
        if(f.stateAge<s) return FighterState::Startup;
        return f.stateAge<s+moves[f.move].active?FighterState::Active:FighterState::Recovery;
    }
    if(f.dashTimer>0) return f.dashDir>=0?FighterState::DashForward:FighterState::DashBack;
    if(f.stepTimer>0) return FighterState::Sidestep;
    if(f.guarding) return FighterState::Guard;
    if(f.duck>.5f) return FighterState::Crouch;
    if(length2(f.velocity)>.04f) return FighterState::Walk;
    return FighterState::Neutral;
}

static void syncFighterStates(Fight &fight) {
    for(int index:{0,1}) {
        Fighter &f=fight.player[index];
        FighterState next=classifyFighterState(fight,index);
        if(next!=f.state) { f.state=next; f.fsmAge=0; }
        else f.fsmAge++;
    }
}

Phase Fighter::phaseAt(int age) const {
    if (vitality<=0||body.visionLost()) return Finished;
    if (doll.active) return Falling;
    if (stun) return Stunned;
    if (guardStun) return Shield;
    if (move!=Idle) {
        if (age<start(move)) return Windup;
        return age<start(move)+moves[move].active ? Live : Return;
    }
    return guarding ? Shield : duck>.5f ? Crouched : Free;
}
void Fight::reset(const Rig *models,float distance,bool swapped) {
    bool keepCosmetic=cosmetic;
    uint64_t nextRev=revision+1;
    *this=Fight{};
    cosmetic=keepCosmetic;
    revision=nextRev;
    rigs=models;
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        fighter.id=index^int(swapped);
        fighter.breathPhase=fighter.id?2.46f:-.57f;
        fighter.forward=index?-right:right;
        fighter.pos=-fighter.forward*(distance*.5f);
        fighter.plant(distance,true);
    }
    for (int index:{0,1}) player[index].pose=animate(index,0);
    alignGaze();
    syncFighterStates(*this);
}
Move readMove(uint16_t press,uint16_t input,bool facesRight) {
    int direction=input&(Left|Right);
    bool forward=direction==(facesRight?Right:Left),back=direction==(facesRight?Left:Right);
    if (press&Throw) return forward?Clinch:back?Turn:Trip;
    if (press&Cross) return input&Duck?BodyCross:Drive;
    if (press&Jab) return back?Hook:Lead;
    if (press&Kick) return forward?Push:Round;
    if (press&Low) return back?ShortKnee:Chop;
    return Idle;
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
static void bufferCommand(Fighter &fighter,uint16_t input,Vec axis) {
    bool facesRight=dot(fighter.forward,axis)>0;
    fighter.inputBuf.push(input,facesRight);
    uint16_t edge=uint16_t(input&~fighter.input);
    // 3-frame chord leniency: combine newly pressed attacks with directional/crouch inputs from recent ring entries
    uint16_t chord=(edge&attacks)?fighter.inputBuf.combinedRecentMask(InputBuffer::chordWindow):input;
    Move request=readMove(edge,chord,facesRight);
    fighter.pressed|=edge;
    fighter.input=input;
    if(request==Idle) return;
    if((fighter.connected||fighter.phase()!=Return)&&fighter.punches.queue(request,fighter.stateAge)) {
        fighter.buffer=0;
        return;
    }
    fighter.pending=request;
    fighter.buffer=InputBuffer::moveHoldMax;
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
static void beginFrame(Fighter &fighter,const Fighter &opponent,const Rig &opponentRig,bool playable) {
    Body &body=fighter.body;
    if(fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime) fighter.doll.active=false;
    float effort=(100-fighter.balance)*.01f+.71f*body.adrenaline+.42f*body.felt();
    fighter.breathPhase+=((fighter.id?1.86f:2.15f)+1.18f*effort)/ticksPerSecond;
    if(fighter.breathPhase>2*pi) fighter.breathPhase-=2*pi;
    if (playable) body.tick();
    fighter.inputBuf.tickTTL();
    if(fighter.dashTimer>0) fighter.dashTimer--;
    if(fighter.stepTimer>0) fighter.stepTimer--;
    if(fighter.counterStaggerTimer>0) fighter.counterStaggerTimer--;
    if(fighter.stun==0) fighter.lastReaction=HitReaction::None;
    if (fighter.buffer&&!body.can(fighter.pending,fighter.leadSide())) fighter.buffer=0;
    bool groundGrab=opponent.doll.active&&opponent.doll.ground<.48f&&fighter.pending>=Trip;
    auto &punches=fighter.punches;
    bool link=punches.ready(fighter.stateAge)&&body.can(boxing[punches.next].move,fighter.leadSide());
    // Allow cancelling into dash/sidestep when free or during move's explicit cancelWindow on connect
    bool canMobility=playable&&!fighter.doll.active&&!fighter.stun&&!fighter.guardStun&&body.legs()<1.f;
    bool canDashCancel=canMobility&&fighter.move!=Idle&&fighter.inCancelWindow()&&moveDef(fighter.move).hasFlag(MF_DashCancel);
    bool canStepCancel=canMobility&&fighter.move!=Idle&&fighter.inCancelWindow()&&moveDef(fighter.move).hasFlag(MF_SidestepCancel);
    bool freeForMotion=canMobility&&fighter.move==Idle&&!fighter.isDashing()&&!fighter.isSidestepping();
    if(freeForMotion||canDashCancel||canStepCancel) {
        MotionCommand mc=fighter.inputBuf.pendingMotion;
        bool isDashCmd=(mc==MotionCommand::DashForward||mc==MotionCommand::DashBack);
        bool isStepCmd=(mc==MotionCommand::SidestepFar||mc==MotionCommand::SidestepNear);
        if(isDashCmd&&(freeForMotion||canDashCancel)&&fighter.balance>=4.f) {
            fighter.inputBuf.consumeMotion();
            if(fighter.move!=Idle) { fighter.interrupted=fighter.pose; fighter.reactionAge=0; fighter.move=Idle; fighter.stateAge=0; fighter.punches={}; }
            fighter.dashDir=(mc==MotionCommand::DashForward)?1:-1;
            fighter.dashTimer=(mc==MotionCommand::DashForward)?8:10;
            fighter.stepTimer=0;
            fighter.balance=std::max(0.f,fighter.balance-4.f);
            fighter.regen=24;
        } else if(isStepCmd&&(freeForMotion||canStepCancel)&&fighter.balance>=3.f) {
            fighter.inputBuf.consumeMotion();
            if(fighter.move!=Idle) { fighter.interrupted=fighter.pose; fighter.reactionAge=0; fighter.move=Idle; fighter.stateAge=0; fighter.punches={}; }
            fighter.stepDir=(mc==MotionCommand::SidestepNear)?1:-1;
            fighter.stepTimer=9;
            fighter.dashTimer=0;
            fighter.balance=std::max(0.f,fighter.balance-3.f);
            fighter.regen=22;
        }
    }
    bool dashAttackReady=!fighter.isDashing()||(fighter.dashDir>0&&fighter.dashTimer<=5);
    bool stepAttackReady=!fighter.isSidestepping()||fighter.stepTimer<=6;
    bool fresh=fighter.move==Idle&&fighter.buffer&&!groundGrab&&dashAttackReady&&stepAttackReady;
    if (!fighter.doll.active && playable && !fighter.stun && !fighter.guardStun && (link||fresh)) {
        fighter.dashTimer=0;
        fighter.stepTimer=0;
        if(link) {
            fighter.interrupted=fighter.pose;fighter.reactionAge=0;
            punches={punches.next,punches.finish};
            fighter.move=boxing[punches.route].move;
        } else {
            fighter.move=fighter.pending;
            punches={fighter.move==Lead?FirstJab:Unlinked};
        }
        fighter.stateAge=0; fighter.buffer=0; fighter.connected=false;
        fighter.contactAge=-1;
        fighter.earlyKneePlant=false;
        fighter.shoeObstructed=false;
        fighter.interruptedMove=Idle;
        fighter.shinCarry={};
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
        fighter.aim=opponent.pos+opponent.forward*(.173f*opponent.stats().height/1.8f);
        fighter.aim.y=opponentRig.bind[Head].y-(fighter.move==Lead&&!link?.009f:.043f);
        if(fighter.move==BodyCross) {
            fighter.aim.y=opponentRig.bind[Chest].y-.16f;
            Vec head=opponent.pose.chin();
            fighter.aim=mix(fighter.aim,head-up*.03f,1-ramp(.02f,.22f,head.y-fighter.aim.y));
        }
        if(fighter.move==Chop) fighter.aim=opponent.pose.at[Knee+opponent.leadSide()];
        if(fighter.move==Round||linearKick(fighter.move)) fighter.aim=opponent.pose.at[Chest];
        fighter.velocity*=isKick(fighter.move)?.22f:.51f;
        fighter.balance=std::max(0.f,fighter.balance-moves[fighter.move].cost);
        fighter.regen=34;
    }
    if (fighter.buffer) fighter.buffer--;
    bool rising=fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime-.11f;
    bool free=playable&&(!fighter.doll.active||rising)&&!fighter.stun&&fighter.move==Idle&&!fighter.isDashing()&&!fighter.isSidestepping();
    fighter.guarding=free && ((fighter.input&Guard)||fighter.guardStun);
    float low=free && (fighter.input&Duck);
    if (fighter.guardStun==0) fighter.duck+=std::clamp(low-fighter.duck,-.18f,.22f);
    bool preparingGuard=playable&&fighter.stun>0&&fighter.stun<=3&&(fighter.input&Guard);
    fighter.block+=std::clamp(float(fighter.guarding||preparingGuard)-fighter.block,-.25f,fighter.guarding?.66f:.32f);
    float check=0;
    if(free&&opponent.move==Chop&&fighter.feet[1-fighter.leadSide()/sideStride].grounded()&&fighter.body.leg(fighter.leadSide())<1) {
        int live=opponent.start(Chop);
        check=fighter.block*fighter.duck*ramp(3,live-1,opponent.stateAge)*(1-ramp(live+1,live+13,opponent.stateAge));
    }
    fighter.legCheck+=std::clamp(check-fighter.legCheck,-.18f,.24f);
    if(fighter.reactionAge>4) {
        fighter.recoil*=.882f; fighter.twist*=.865f; fighter.stumble*=.90f; fighter.lean*=.861f;
        fighter.swayBack*=.91f;fighter.neckSnap*=.853f;
    }
    if (fighter.regen>0) fighter.regen--;
    else if (free) fighter.balance=std::min(100.f,fighter.balance+(fighter.guarding?.23f:.49f)*(1-.51f*body.felt())*(1-.35f*body.peak(Ribs,Pelvis)));
}
void Fighter::face(Vec offset,float maxTurn) {
    float angle=std::atan2(dot(offset,cross(up,forward)),dot(offset,forward));
    forward=unit(yaw(std::clamp(angle,-maxTurn,maxTurn))*forward);
}
static void advance(Fighter &fighter,Vec axis,Vec toTarget,int slice,bool playable) {
    bool mobile=playable && !fighter.stun && !fighter.guardStun;
    if (mobile) {
        if (fighter.move==Idle) {
            fighter.face(toTarget,fighter.isSidestepping()?.085f:.048f);
        } else {
            const MoveDef &def=moveDef(fighter.move);
            if (def.trackingWindow.contains(fighter.stateAge)) fighter.face(toTarget,def.trackRate);
        }
    }
    uint16_t keys=fighter.input;
    Vec line=unit(toTarget,axis);
    if(dot(line,axis)<0) line=-line;
    float lateral=float(bool(keys&Near))-float(bool(keys&Far));
    Vec wish=line*(float(bool(keys&Right))-float(bool(keys&Left)))+cross(line,up)*lateral;
    wish=limit(wish,1);
    bool walking=mobile && fighter.move==Idle && !fighter.isDashing() && !fighter.isSidestepping();
    if (!walking) wish={};
    float pace=fighter.stats().speed*(1-.50f*fighter.duck)*(fighter.guarding?.55f:1.f)*(.69f+.31f*ramp(0,40,fighter.balance));
    pace*=(1-.66f*fighter.body.legs())*(1-.33f*fighter.body.felt());
    if ((keys&(Left|Right))&&dot(wish,fighter.forward)<0) pace*=.80f;
    float accel=mobile ? (walking?19.4f:9.f) : 7.f;
    if (mobile && fighter.isDashing()) {
        float total=fighter.dashDir>0?8.f:10.f;
        float progress=1.f-fighter.dashTimer/total;
        float burst=(fighter.dashDir>0?3.9f:3.6f)*std::sin(pi*sat(progress))*(1-.5f*fighter.body.legs());
        Vec desiredVel=fighter.forward*(float(fighter.dashDir)*burst);
        fighter.velocity+=limit(desiredVel-fighter.velocity,stepTime*36.f);
    } else if (mobile && fighter.isSidestepping()) {
        float progress=1.f-fighter.stepTimer/9.f;
        float burst=3.4f*std::sin(pi*sat(progress))*(1-.5f*fighter.body.legs());
        Vec orbitDir=cross(line,up)*float(fighter.stepDir);
        Vec desiredVel=orbitDir*burst;
        fighter.velocity+=limit(desiredVel-fighter.velocity,stepTime*34.f);
    } else {
        if(walking&&lateral!=0) {
            pace*=.55f+.45f*ramp(.52f,1.55f,length(toTarget));
            Vec tangent=cross(axis,line);
            float turn=std::clamp(tangent.y,-.13f,.13f);
            fighter.velocity=yaw(turn*.18f)*fighter.velocity;
        }
        fighter.velocity+=limit(wish*pace-fighter.velocity,stepTime*accel);
    }
    if((walking||fighter.isDashing())&&length2(toTarget)<sq(.91f)) {
        Vec inward=unit(toTarget,fighter.forward);
        float closing=std::max(0.f,dot(fighter.velocity,inward));
        float brake=std::sqrt(2*accel*std::max(0.f,length(toTarget)-.61f));
        fighter.velocity-=inward*std::max(0.f,closing-brake);
    }
    fighter.pos+=fighter.velocity*stepTime;
    float speed=length(fighter.velocity);
    fighter.walking=mix(fighter.walking,(walking||fighter.isDashing()||fighter.isSidestepping())?sat(speed/1.5f):0.f,.065f);
    fighter.stepPhase+=speed*stepTime*9.5f;
    if (mobile && fighter.move!=Idle && !fighter.connected) {
        float age=fighter.stateAge+slice/float(slices), start=fighter.start(fighter.move);
        float push=ramp(1,start+1,age+1.f/slices)-ramp(1,start+1,age);
        fighter.pos+=fighter.forward*(push*fighter.stepDistance);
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
static void clearDowned(Fighter &standing,const Fighter &down) {
    float spread=ramp(.015f,.26f,down.doll.timer)*(1-ramp(.36f,.86f,down.doll.ground));
    Vec spine=down.forward*spread;
    Vec nearest=closest(standing.pos,down.pos-spine*.61f,down.pos+spine*.53f);
    Vec delta=standing.pos-nearest;
    Vec normal=unit(delta,unit(standing.pos-down.pos,-standing.forward));
    float gap=.62f-length(delta);
    if(gap<=0) return;
    if(length2(standing.pos+normal*gap)>sq(ringRadius)) {
        Vec tangent=cross(up,unit(standing.pos));
        if(dot(tangent,normal)<0) tangent=-tangent;
        normal=unit(normal+tangent);
    }
    standing.pos+=normal*std::min(gap,stepTime*2.45f);
    standing.velocity-=normal*std::min(0.f,dot(standing.velocity,normal));
}

static void stopAt(Pose &pose,const Pose &before,float time) {
    if(time>=1) return;
    if(time<=0) {pose=before;return;}
    for(int bone=0;bone<BoneCount;bone++) {
        pose.at[bone]=mix(before.at[bone],pose.at[bone],time);
        pose.rotation[bone]=blendBasis(before.rotation[bone],pose.rotation[bone],time);
    }
    for(int hand:{0,1}) {
        pose.knuckles[hand]=mix(before.knuckles[hand],pose.knuckles[hand],time);
        pose.grip[hand]=mix(before.grip[hand],pose.grip[hand],time);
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
    Vec desired=jointIK(root,goal,bend-root,thigh,shin);
    Vec joint=root+unit(before.at[knee]+limit(desired-before.at[knee],kneeStep)-root)*thigh;
    goal=joint+unit(goal-joint,-up)*shin;
    pose.rotation[hip]=align(bend-root,joint-root)*pose.rotation[hip];
    pose.rotation[knee]=align(shoe-bend,goal-joint)*pose.rotation[knee];
    pose.at[knee]=joint;
    pose.at[ankle]=goal;
}
static void continueStrike(Fighter &fighter,const Pose &before,Vec kneeStart) {
    if(fighter.move==Idle||fighter.move>=Trip) return;
    Pose &pose=fighter.pose;
    float travel=1;
    for(int side:{0,sideStride}) {
        travel=std::max(travel,length2(pose.at[Wrist+side]-before.at[Wrist+side])/sq(stepTime*13.8f));
        travel=std::max(travel,length2(pose.at[Ankle+side]-before.at[Ankle+side])/sq(stepTime*16.8f));
        if(fighter.move==Push) travel=std::max(travel,length2(pose.at[Knee+side]-before.at[Knee+side])/sq(stepTime*10.5f));
    }
    if(travel>1) stopAt(pose,before,1/std::sqrt(travel));
    if(fighter.move==ShortKnee&&!fighter.connected&&fighter.phase()==Live) {
        constexpr float maxTravel=9.f/ticksPerSecond;
        float distance=length(tip(fighter,pose)-kneeStart);
        if(distance>maxTravel) {
            float prior=length(tip(fighter,before)-kneeStart);
            stopAt(pose,before,prior>=maxTravel?0.f:(maxTravel-prior)/(distance-prior));
        }
    }
}
static Impact testContact(const Fight &fight,int index,const Pose (&old)[2]) {
    const Fighter &source=fight.player[index],&target=fight.player[1-index];
    const Pose &oldSource=old[index],&oldTarget=old[1-index];
    const Rig *rigs=fight.rigs;
    bool preparing=source.phase()==Windup&&source.move<Trip&&source.stateAge>=source.start(source.move)*.54f;
    bool waking=target.doll.active&&target.vitality>0&&target.doll.ground>=riseTime-.12f;
    if (source.connected||(!preparing&&source.phase()!=Live)||(target.doll.active&&!waking)) return {};
    Move move=source.move;
    const MoveDef &action=moveDef(move);
    // Data-driven High-Crush & Low-Crush evasion windows
    if(action.height==High&&target.isCrushingHigh()) return {};
    if(action.height==LowLine&&target.isCrushingLow()) return {};
    Vec offset=target.pos-source.pos;
    float aim=dot(source.forward,unit(offset));
    if (aim<.45f) return {};
    if (action.height==Grab) {
        if (aim<.79f || target.duck>.55f || target.stun||target.guardStun) return {};
        Vec point;
        if(!secureGrip(fight,index,point)) return {};
        return {Grabbed,move,Torso,index,0,0,0,0,point};
    }
    Vec tipNow=tip(source,source.pose),tipBefore=tip(source,oldSource);
    auto volumes=targets(target,target.pose),previous=targets(target,oldTarget);
    int first=action.height==LowLine?2:action.height==Mid?1:0;
    bool kick=isKick(move);
    Capsule legNow{},legBefore{};
    if(kick) {legNow=strikingLeg(source,source.pose);legBefore=strikingLeg(source,oldSource);}
    bool faces=dot(target.forward,unit(-offset))>.42f;
    bool cover=target.guarding&&faces;
    bool punch=isPunch(move);
    bool punchHandsReady=false;
    HandShape punchBefore{},punchAfter{};
    Impact earliest;
    for(int order=0;order<10;order++) {
        int part=(order+6)%10;
        bool intercept=part>=6;
        int shield=part>=8?sideStride:0;
        if(intercept) {
            if(!cover||first==2||target.duck>.5f||target.body.arm(shield)>=1) continue;
        } else if(first==2?part<2:first==1?part>1:part!=0) continue;
        auto &zone=volumes[part];
        float radius=zone.radius+tipRadius(move);
        Vec middle=(zone.from+zone.to)*.5f;
        Vec nearStrike=kick?closest(middle,legNow.from,legNow.to):tipNow;
        float bound=radius+.5f*length(zone.to-zone.from)+(kick?.25f:.14f)+length(tipNow-tipBefore);
        if(length2(middle-nearStrike)>sq(bound)) continue;
        int side=part>=4 ? sideStride:0;
        bool covered=intercept||(first==2&&cover&&target.duck>.5f&&target.body.leg(side)<1);
        if(punch&&!punchHandsReady) {
            int arm=leadHand(move)?source.leadSide():sideStride-source.leadSide();
            punchBefore=handShape(rigs[source.id],oldSource,arm!=0);
            punchAfter=handShape(rigs[source.id],source.pose,arm!=0);
            punchHandsReady=true;
        }
        Contact surface=sweepStrike(source,rigs[source.id],oldSource,rigs[target.id],oldTarget,target.pose,part,previous[part],zone,covered,
            punch?&punchBefore:nullptr,punch?&punchAfter:nullptr);
        float fraction=surface.fraction;
        if(fraction>1||(earliest.result&&fraction>=earliest.fraction)) continue;
        Vec contact=surface.point;
        if(kick&&!surface.shoe&&part>0&&!(intercept&&part%2)) {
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
        Vec approach=kick?unit(now-before,source.forward):source.forward;
        float alignment=length(error-approach*dot(error,approach));
        bool counter=target.phase()==Windup||target.phase()==Live;
        float clean=covered?1.f:1-.55f*ramp(.28f,1.f,alignment/radius);
        float sweet=1;
        if(isPunch(move)) {
            int arm=leadHand(move)?source.leadSide():sideStride-source.leadSide();
            Vec shoulder=source.pose.at[Shoulder+arm];
            float span=length(source.pose.at[Elbow+arm]-shoulder)+length(now-source.pose.at[Elbow+arm]);
            float reach=length(now-shoulder)/span;
            sweet=move==Hook?.98f-.37f*ramp(.74f,.98f,reach):.66f+.43f*ramp(.46f,.95f,reach);
        }
        float relative=dot(source.velocity-target.velocity,source.forward);
        Vec limb=(now-before)/stepTime-source.velocity;
        float drive=std::max(dot(limb,source.forward),.66f*length(limb));
        float speed=std::clamp(.86f*drive+2.58f,3.9f,move==Lead?8.5f:10.5f);
        float effective=source.stats().kg*action.mass;
        float support=target.stats().kg*(first==0?.27f:.48f);
        float impulse=effective*support/(effective+support)*std::max(2.5f,speed+relative);
        impulse*=clean*sweet*source.movePower*boxing[source.punches.route].force;
        float factor=first==0?1.69f:part==0?1.41f:first==1?.94f:.67f;
        if(move==Push) factor*=.62f;
        if(move==Drive) factor+=.143f*ramp(1.005f,1.09f,sweet);
        float damage=std::min(135.f,impulse*factor*action.damageScale*(counter?action.counterMult:1.f)*(1+.21f*target.body.felt())/target.stats().toughness);
        Result result=counter?Counter:Hit;
        Site site=part==0?Crown:first==1?(now.y<target.pose.at[Waist].y?Pelvis:Ribs):
            sideSite(std::abs(now.y-target.pose.at[Knee+side].y)<.085f?LKnee:part%2?LShin:LThigh,side);
        if (covered) {
            float weakness=first==2?target.body.leg(side):target.body.arm(shield)+.55f*target.body.arm(sideStride-shield);
            bool crushed=target.balance<=impulse*(.64f+.52f*weakness);
            result=crushed?Crushed:Blocked;
            damage*=crushed?.38f:0.f;
            if(intercept) {
                Vec elbow=mix(previous[part].from,zone.from,fraction);
                site=sideSite(part%2?LHand:length2(contact-elbow)<sq(.075f)?LElbow:LForearm,shield);
            }
        }
        int stun=result==Blocked?action.blockstun:result==Crushed?action.crushStun:action.hitstun;
        if(result==Hit||result==Counter) {
            if(source.punches.route>FirstJab) stun=boxing[source.punches.route].hitstun;
        }
        bool triggersStagger=counter&&!covered&&action.hasFlag(MF_CounterStagger);
        if (counter&&!covered) stun+=action.counterBonusStun;
        int advantage=stun-source.remaining()+1;
        earliest={result,move,part==0?Skull:Region(first),index,0,advantage,damage,impulse,contact,site,fraction,source.punches.route,stun};
        Vec relativeStep=now-before-((zone.from+zone.to)-(previous[part].from+previous[part].to))*.5f;
        earliest.travel=unit(relativeStep,source.forward);
        earliest.strikingPart=surface.strikingPart;
        earliest.guardPart=surface.guardPart;
        earliest.shoe=surface.shoe;
        earliest.reaction=result==Crushed?HitReaction::GuardCrush:(result==Blocked?HitReaction::LightFlinch:(counter?action.counterReaction:action.hitReaction));
        earliest.counterStagger=triggersStagger;
    }
    return earliest;
}

void Fight::report(Impact impact) {
    impact.frame=frame;
    bool simultaneous=last.frame==frame&&last.damage>0&&impact.damage>0&&last.attacker!=impact.attacker;
    trade=simultaneous?last:Impact{};
    last=impact;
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
    fighter.punches={};
    fighter.move=Idle; fighter.stateAge=0; fighter.connected=true; fighter.guarding=false;
    fighter.dashTimer=0; fighter.stepTimer=0;
}
void Fighter::interrupt() {
    interrupted=pose;reactionAge=0;
    interruptedMove=Idle;
    tripTurn=0;
    if(tripFoldTicks<tripFoldFrames) tripFoldTicks=0;
    cancelMove(*this);buffer=0;
}
static void distribute(Fighter &source,Fighter &target,const Impact &impact) {
    float force=impact.impulse;
    Body &striker=source.body,&receiver=target.body;
    int side=leadHand(impact.move)?source.leadSide():sideStride-source.leadSide();
    striker.stress(.10f+force*.0026f);
    receiver.stress(.16f+force*.0068f);
    bool blocked=impact.result==Blocked||impact.result==Crushed;
    if (isPunch(impact.move)) {
        striker.load(sideSite(LHand,side),force*(blocked?1.11f:.84f));
        striker.load(sideSite(LWrist,side),force*.52f);
        striker.load(sideSite(LElbow,side),force*.16f);
    } else if(impact.move==ShortKnee) {
        striker.load(sideSite(LKnee,side),force*(blocked?.41f:.17f));
    } else {
        striker.load(sideSite(LFoot,side),force*(blocked?.66f:.30f));
        striker.load(sideSite(LAnkle,side),force*.24f);
        striker.load(sideSite(LShin,side),force*.21f);
    }
    float load=force/target.stats().toughness;
    receiver.load(impact.site,load*(blocked?.78f:eyeSite(impact.site)?2.24f:impact.region==Base?1.24f:1.06f));
    if (blocked && impact.region!=Base) {
        int arm=impact.site>=RightShoulder?sideStride:0;
        receiver.load(sideSite(LUpper,arm),load*.39f);
        receiver.load(sideSite(LShoulder,arm),load*.27f);
        receiver.load(sideSite(LWrist,arm),load*.37f);
        receiver.load(sideSite(LHand,arm),load*.22f);
    } else if (impact.region==Skull) {
        if(eyeSite(impact.site)) receiver.load(Crown,load*.78f);
        receiver.load(Cervical,load*.42f);
        receiver.load(impact.site==Jaw?Crown:Jaw,load*.37f);
    } else if (impact.region==Torso) {
        receiver.load(Spine,load*.34f);
        receiver.load(impact.site==Ribs?Pelvis:Ribs,load*.31f);
    } else {
        int leg=impact.site>=RightThigh?sideStride:0;
        receiver.load(sideSite(LAnkle,leg),load*.57f);
        receiver.load(sideSite(LFoot,leg),load*.28f);
        receiver.load(sideSite(impact.site==sideSite(LKnee,leg)?LShin:LKnee,leg),load*.37f);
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
        if(impact.move==Push) source.contactShoe=source.pose.rotation[Ankle+rear];
    } else if(impact.move==Hook) {
        int lead=source.leadSide();
        Vec shoulder=source.pose.at[Shoulder+lead];
        source.contactElbow=source.pose.at[Elbow+lead]-shoulder;
        source.contactPoint=source.pose.at[Wrist+lead]-shoulder;
    } else source.contactPoint=tip(source,source.pose);
    source.contactAge=source.stateAge+(slice+impact.fraction)/slices;
    if(target.fromClinch) fight.guideClinchHand(1-impact.attacker,target.stateAge+(slice+impact.fraction)/slices);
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
    if(!block) {
        bool combo=sameSide&&target.stun&&prior.hits>0;
        impact.hits=combo?prior.hits+1:1;
        impact.totalDamage=std::min(impact.damage,target.vitality)+(combo?prior.totalDamage:0);
    }
    fight.react(impact);
    distribute(source,target,impact);
    target.vitality=std::max(0.f,target.vitality-impact.damage);
    target.balance=std::max(0.f,target.balance-impact.impulse*(block?.64f:impact.region==Base?.89f:.33f));
    target.regen=block?51:42;
    Vec direction=source.forward;
    bool hook=impact.move==Hook;
    if(hook) {
        Vec travel=flat(impact.travel);
        float approach=dot(travel,source.forward);
        direction=unit(travel+source.forward*std::max(0.f,.20f-approach),source.forward);
    }
    const MoveDef &def=moveDef(impact.move);
    float shove=impact.impulse*(block?def.pushbackBlock:def.pushbackHit);
    target.velocity+=direction*(shove/target.stats().kg);
    target.velocity=limit(target.velocity,impact.reaction==HitReaction::PushBack?3.46f:2.72f);
    source.velocity-=direction*(shove*(block?.61f:.24f)/source.stats().kg);
    int stun=impact.stunFrames+1;
    float intensity=std::clamp(impact.impulse*1.55f/target.stats().kg,.26f,1.24f);
    float torque=std::clamp(dot(impact.point-target.pose.at[Chest],cross(up,target.forward))*2.1f,-.46f,.46f);
    target.swayBack=intensity*(block?.052f:impact.reaction==HitReaction::PushBack?.147f:impact.region==Base?.021f:.078f);
    target.neckSnap=intensity*(block?.16f:impact.region==Skull?.34f:impact.region==Base?-.27f:.39f);
    target.lastReaction=impact.reaction;
    if (block) {target.guardStun=stun;target.recoil=.19f*intensity;}
    else {
        target.stun=target.stunTotal=std::max(2,stun);
        target.guardStun=0;
        target.wasCounter=impact.result==Counter;
        target.counterStaggerTimer=impact.counterStagger?stun:0;
        target.recoil=sat(intensity*(impact.region==Skull?1.27f:impact.reaction==HitReaction::PushBack?.85f:.24f));
        target.twist=(source.stats().lead*(leadHand(impact.move)?-.31f:.30f)+torque)*intensity;
        target.stumble=intensity*(impact.region==Skull?.10f:impact.reaction==HitReaction::PushBack?.26f:impact.region==Base?.87f:1.08f);
        target.lean=(impact.region==Base?.36f:.11f)*intensity*target.stats().lead;
        if(impact.reaction==HitReaction::GutFold) target.stumble=std::max(target.stumble,intensity*1.22f);
        else if(impact.reaction==HitReaction::CounterStagger) {
            target.recoil=sat(target.recoil*1.25f+.14f);
            target.stumble=std::max(target.stumble,intensity*1.18f);
            target.twist*=1.28f;
        }
    }
    if(hook) {
        float lateral=dot(direction,cross(up,target.forward));
        float back=std::max(0.f,-dot(direction,target.forward));
        float load=intensity*(block?.42f:1.f);
        float moment=cross(impact.point-target.pose.at[Chest],direction).y;
        target.swayBack*=back;
        target.neckSnap*=back;
        target.recoil*=back;
        target.twist=std::clamp(moment*2.4f,-.52f,.52f)*load;
        target.lean=-.47f*lateral*load;
    }
    if (target.vitality<=0||target.body.stopped()) impact.result=Knockout;
    int hitstop=impact.result==Knockout?10:block?def.hitstopBlock:(impact.counterStagger?def.hitstopCounter:def.hitstopHit);
    fight.freeze=std::max(fight.freeze,hitstop);
    fight.report(impact);
}
void Fight::checkFinish() {
    if (winner>=0) return;
    for (auto &fighter:player) if(fighter.body.stopped()) fighter.vitality=0;
    bool out0=player[0].vitality<=0||player[0].body.visionLost(),out1=player[1].vitality<=0||player[1].body.visionLost();
    if (!out0&&!out1) return;
    winner=out0&&out1?2:out0?1:0;
    tie={};
    if(visionStop()) pin={};
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        if(fighter.body.visionLost()&&fighter.vitality>0) fighter.interrupt();
        if (fighter.vitality<=0&&!fighter.doll.active) {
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
    float difference=player[0].vitality-player[1].vitality;
    winner=std::abs(difference)<.01f?2:difference>0?0:1;
    tie={};
}
static void breakHold(Fight &fight) {
    int owner=std::max(0,fight.tie.owner);
    Move move=fight.tie.owner>=0?fight.tie.move:fight.player[owner].move;
    for (auto &fighter:fight.player) {
        fighter.interrupt();fighter.stun=11;fighter.velocity=-fighter.forward*1.6f;
    }
    fight.tie={}; fight.freeze=4;
    fight.report({Broken,move,Torso,owner,0,0,0,0,(fight.player[0].pos+fight.player[1].pos)*.5f+up*1.25f});
}
static void handleTie(Fight &fight) {
    Tie &tie=fight.tie;
    Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    bool escape=(other.pressed&Throw)&&other.body.can(Clinch,other.leadSide());
    if (tie.age<Tie::escapeFrames&&escape) { breakHold(fight); return; }
    if(tie.move==Clinch) {
        if(owner.pressed&Throw) tie.choice=Trip;
        else if(owner.pressed&Low) tie.choice=ShortKnee;
        else if(owner.judoka()&&(owner.pressed&Jab)) tie.choice=FootSweep;
        else if(owner.judoka()&&(owner.pressed&Cross)) tie.choice=ShoulderThrow;
        owner.buffer=other.buffer=0;
        if(++tie.age<=Tie::escapeFrames) return;
        if(tie.age>Tie::choiceFrames) {breakHold(fight);return;}
        if(tie.choice==Idle||!owner.body.can(tie.choice,owner.leadSide())) return;
        if(tie.choice==ShoulderThrow) {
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
        if(tie.choice==ShortKnee) {
            owner.pending=ShortKnee;owner.buffer=1;
            owner.fromClinch=true;
            fight.tie={};
        } else {
            tie.move=tie.choice;tie.age=0;
            if(tie.move!=Trip) {
                tie.anchor=(owner.pos+other.pos)*.5f;
                for(int index:{0,1}) for(int foot:{0,1}) tie.soles[index][foot]=fight.player[index].pose.at[Ankle+foot*sideStride];
            }
            owner.balance=std::max(0.f,owner.balance-moves[tie.move].cost);
            if(escape) breakHold(fight);
        }
        return;
    }
    if(tie.age<tie.duration()) {
        if(tie.age==tie.duration()-1) {
            Pose prior=fight.displayPose(1-tie.owner);
            tie.priorRoot=prior.at[Root];
            for(int foot:{0,1}) {
                tie.priorShoes[foot]=prior.at[Ankle+foot*sideStride];
                tie.priorWrists[foot]=prior.at[Wrist+foot*sideStride];
            }
        }
        tie.age++;
        return;
    }
    bool sweep=tie.move==FootSweep,shoulder=tie.move==ShoulderThrow;
    Vec velocity=(other.pose.at[Root]-tie.priorRoot)*ticksPerSecond;
    Vec direction=unit(flat(velocity),-other.forward);
    float force=owner.stats().kg/other.stats().kg;
    fight.fall(1-tie.owner,velocity,tie.move);
    for(int foot:{0,1}) {
        other.doll.shoeSpeed[foot]=(other.doll.shoes[foot]-tie.priorShoes[foot])*ticksPerSecond;
        other.doll.handSpeed[foot]=(other.doll.hands[foot]-tie.priorWrists[foot])*ticksPerSecond;
    }
    other.doll.landingDamage=(sweep?32.f:shoulder?58.f:tie.move==Turn?49.f:39.f)*force*owner.movePower;
    owner.body.stress(.32f);
    owner.interrupted=owner.pose;owner.reactionAge=0;
    owner.velocity=-direction*(sweep?.43f:1.36f);
    for(int foot:{0,1}) {
        int ankle=Ankle+sideStride*foot;
        FootPlant &plant=owner.feet[foot];
        plant={};plant.position=flat(owner.pose.at[ankle]);
        plant.heading=unit(flat(owner.pose.rotation[ankle].z),owner.forward);
    }
    owner.stun=sweep?11:shoulder?22:Tie::releaseStun;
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
void Fight::tick(uint16_t first,uint16_t second) {
    bufferCommand(player[0],first,axis); bufferCommand(player[1],second,axis);
    if (freeze) { freeze--; return; }
    std::optional<std::array<Pose,2>> prior;
    if(flowing) prior.emplace(std::array<Pose,2>{player[0].pose,player[1].pose});
    if (winner>=0) finishAge++;
    if(winner<0&&tie.owner<0&&pin.owner<0) groundInput();
    if(pin.owner>=0) {
        if(winner<0) advancePin();
        for(auto &fighter:player) {fighter.pressed=0;fighter.buffer=0;}
        if(prior) advanceDrops(*prior);
        frame++;
        revision++;
        syncFighterStates(*this);
        return;
    }
    if (tie.owner!=-1) handleTie(*this);
    if(tie.move==Clinch) gripAge=std::min(tie.age,Tie::escapeFrames);
    else if(tie.move==Trip) {
        if(tie.age>Tie::escapeFrames/2) gripAge=std::min(gripAge+2,Tie::escapeFrames);
    } else gripAge=std::max(0,gripAge-1);
    Vec kneeStart[2];
    for(int index:{0,1}) {
        auto &fighter=player[index];
        auto &opponent=player[1-index];
        fighter.pressed=0;
        if(fighter.tripFoldTicks>0) fighter.tripFoldTicks--;
        beginFrame(fighter,opponent,rigs[opponent.id],winner<0&&tie.owner<0);
        if(fighter.fromClinch&&fighter.stateAge>0) {
            int lead=fighter.leadSide();
            fighter.pose.at[Elbow+lead]=fighter.freeClinchElbow;
            fighter.pose.at[Wrist+lead]=fighter.freeClinchWrist;
        }
        if(fighter.move==ShortKnee) kneeStart[index]=tip(fighter,fighter.pose);
    }
    for(int index:{0,1}) if(player[index].move==ShortKnee) prepareKneeCounter(player[index],player[1-index]);
    for (int slice=0;slice<slices;slice++) {
        Vec priorPosition[2]={player[0].pos,player[1].pos};
        if(tie.owner>=0) placeClinch(*this,tie.motionAge(tie.age-1+(slice+1.f)/slices));
        Vec line=player[1].pos-player[0].pos;
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            if (fighter.doll.active) solveDoll(index,index?-line:line,slice);
            else if (tie.owner<0) advance(fighter,axis,index?-line:line,slice,winner<0);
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
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            fighter.reactionAge=std::min(100.f,fighter.reactionAge+1.f/slices);
            if(tie.owner<0) {
                const Fighter &other=player[1-index];
                bool hold=holdPushSupport(fighter,other,rigs[fighter.id]);
                if(fighter.reactionAge==1.f/slices) {
                    Vec heel=fighter.interrupted.at[Ankle+fighter.leadSide()];
                    fighter.recoverPushPivot=hold&&clearOfShoes(heel,other,.15f);
                }
                fighter.plant(forecast,fighter.doll.active,hold);
            }
        }
        float time=(slice+1.f)/slices;
        Pose next=animate(0,time);
        player[1].pose=animate(1,time);
        player[0].pose=next;
        if(tie.move==ShoulderThrow) shoulderGrip(old,tie.motionAge(tie.age-1+time));
        if(tie.move==Turn) turnLift(tie.age-1+time);
        for(int index:{0,1}) guideTripLeg(index,time);
        float retract[2];
        for(int index:{0,1}) retract[index]=shoeObstruction(player[index],player[1-index],rigs[player[index].id],old[index]);
        alignGaze();
        for(int index:{0,1}) {
            auto &fighter=player[index];
            fighter.reaction.advance();
            fighter.reaction.apply(fighter.pose);
            if(fighter.doll.active) landHands(index,old[index]);
            Basis &head=fighter.pose.rotation[Head];
            Basis prior=old[index].rotation[Head];
            float delta=length(head.z-prior.z);
            if(delta>.074f) head=blendBasis(prior,head,.074f/delta);
            clearRaisedShoe(fighter,rigs[fighter.id],old[index],retract[index]);
            continueStrike(fighter,old[index],kneeStart[index]);
        }
        for(int index:{0,1}) if(player[index].move==ShortKnee) clearKneeHands(index,old[1-index]);
        if (winner>=0||tie.owner>=0||freeze) continue;
        Impact impacts[2]={testContact(*this,0,old),testContact(*this,1,old)};
        for(int index:{0,1}) if(impacts[index].result&&(player[index].phase()==Windup||player[1-index].doll.active)) {
            Fighter &source=player[index];
            int ankle=Ankle+sideStride-source.leadSide();
            Vec intended=source.pose.at[ankle];
            if(source.move==Hook) {
                int side=source.leadSide();
                float fraction=impacts[index].fraction;
                Vec target=mix(old[index].fist(side),source.pose.fist(side),fraction);
                Vec pole=old[index].at[Elbow+side]-source.pose.at[Shoulder+side];
                guideArm(source.pose,rigs[source.id],side,target,pole,1);
            } else stopAt(source.pose,old[index],impacts[index].fraction);
            if(source.move==Round&&source.phase()==Windup) {
                Capsule shin=strikingLeg(source,source.pose);
                Vec lever=shin.from-shin.to;
                float leverage=sat(dot(impacts[index].point-shin.to,lever)/std::max(.0001f,length2(lever)));
                Vec blocked=intended-source.pose.at[ankle];
                source.shinCarry=limit(source.shinCarry+blocked*(.065f*leverage),.044f);
            }
            impacts[index]={};
        }
        bool grab0=impacts[0].result==Grabbed, grab1=impacts[1].result==Grabbed;
        if (grab0&&grab1) { breakHold(*this); break; }
        if ((grab0&&!impacts[1].result)||(grab1&&!impacts[0].result)) {
            int owner=grab1?1:0;
            tie={};tie.owner=owner;tie.move=player[owner].move;
            tie.anchor=(player[0].pos+player[1].pos)*.5f;tie.direction=player[owner].forward;
            bool tech=player[1-owner].move>=Trip && player[1-owner].stateAge<6;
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
                if(fighter.fromClinch) guideClinchHand(index,fighter.stateAge+time);
                fighter.interrupt();fighter.velocity={};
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
    Vec line=unit(player[1].pos-player[0].pos,axis);
    if (dot(line,axis)<0) line=-line;
    if (tie.owner<0 && winner<0) axis=unit(axis+limit(line-axis,.078f));
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        if (fighter.stun) fighter.stun--;
        if (fighter.guardStun) fighter.guardStun--;
        if (fighter.move!=Idle) {
            fighter.stateAge++;
            if(fighter.fromClinch) guideClinchHand(index,fighter.stateAge);
            if (!fighter.connected && fighter.stateAge==fighter.start(fighter.move)+moves[fighter.move].active) {
                Impact miss{Miss,fighter.move,None,index,0,-fighter.remaining(),0,0,{}};
                miss.route=fighter.punches.route;
                report(miss);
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
        } else if(tie.move==Clinch&&tie.owner==index) {
            reach=std::min(reach+.25f,1-ramp(4,Tie::escapeFrames,tie.age));
        } else if(reach>0&&fighter.reactionAge>(last.result==Broken?3:1)) {
            if(other.move==Round&&fighter.doll.active&&fighter.doll.timer<1.5f/ticksPerSecond) continue;
            reach=std::max(0.f,reach-.25f);
        }
    }
    if(prior) advanceDrops(*prior);
    frame++;
    revision++;
    syncFighterStates(*this);
}
}
