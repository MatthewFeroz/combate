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
        return age<start(move)+moves[move].active ? Live : Return;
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
        fighter.plant(distance,true);
    }
    for (int index:{0,1}) player[index].pose=animate(index,0);
    alignGaze();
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
    Move request=readMove(input&~fighter.input,input,dot(fighter.forward,axis)>0);
    fighter.pressed|=input&~fighter.input;
    fighter.input=input;
    if(request==Idle) return;
    if((fighter.connected||fighter.phase()!=Return)&&fighter.punches.queue(request,fighter.stateAge)) {
        fighter.buffer=0;
        return;
    }
    fighter.pending=request;fighter.buffer=6;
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
    bool groundGrab=opponent.doll.active&&opponent.doll.ground<.48f&&fighter.pending>=Trip;
    auto &punches=fighter.punches;
    bool link=punches.ready(fighter.stateAge);
    bool fresh=fighter.move==Idle&&fighter.buffer&&!groundGrab;
    if (!fighter.doll.active && playable && !fighter.stun && !fighter.guardStun && (link||fresh)) {
        if(link) {
            fighter.interrupted=fighter.pose;fighter.reactionAge=0;
            punches={punches.next,punches.finish};
            fighter.move=boxing[punches.route].move;
        } else {
            fighter.move=fighter.pending;
            punches={fighter.move==Lead?FirstJab:Unlinked};
        }
        fighter.stateAge=0; fighter.buffer=0; fighter.connected=false;
        fighter.injuryDelay=body.delay(fighter.move,fighter.leadSide());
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
        fighter.lowAngle=0;
        if(fighter.move==Chop) {
            int lead=opponent.leadSide();
            fighter.aim=opponent.pose.at[Knee+lead];
            if(opponent.doll.active&&opponent.doll.ground>=0) {
                fighter.lowAngle=1-ramp(.75f,1.3f,opponent.doll.ground);
                fighter.aim=mix(fighter.aim,opponent.pose.at[Ankle+lead],.6f*fighter.lowAngle);
                FootPlant &step=fighter.feet[fighter.leadSide()/sideStride];
                float remaining=step.duration*(1-step.phase);
                if(remaining>4.f/ticksPerSecond) {
                    float scale=4.f/(remaining*ticksPerSecond);
                    Vec current=flat(step.position);
                    step.destination=mix(current,step.destination,scale);
                    step.origin=mix(current,step.origin,scale);
                    step.duration*=scale;
                }
            }
        }
        if(fighter.move==Round||linearKick(fighter.move)) fighter.aim=opponent.pose.at[Chest];
        if(fighter.move!=Lead) fighter.velocity*=isKick(fighter.move)?.22f:.51f;
        fighter.balance=std::max(0.f,fighter.balance-moves[fighter.move].cost);
        fighter.regen=34;
    }
    if (fighter.buffer) fighter.buffer--;
    bool rising=fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime-.11f;
    bool free=playable&&(!fighter.doll.active||rising)&&!fighter.stun&&fighter.move==Idle;
    if(free&&!fighter.doll.active&&!fighter.guardStun) {
        fighter.footwork.read(fighter.input,fighter.balance);
        if(fighter.footwork.burst==10) {
            fighter.balance-=4;
            fighter.regen=24;
        }
    } else fighter.footwork={};
    fighter.guarding=free && ((fighter.input&Guard)||fighter.guardStun);
    float low=free && (fighter.input&Duck) ? 1.f:0.f;
    if (fighter.guardStun==0) fighter.duck+=std::clamp(low-fighter.duck,-.18f,.22f);
    bool preparingGuard=playable&&fighter.stun>0&&fighter.stun<=3&&(fighter.input&Guard);
    fighter.block+=std::clamp(float(fighter.guarding||preparingGuard)-fighter.block,-.25f,fighter.guarding?.66f:.32f);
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
    else if (free) fighter.balance=std::min(100.f,fighter.balance+(fighter.guarding?.23f:.49f)*(1-.51f*body.felt())*(1-.35f*body.peak(Ribs,Pelvis)));
}
void Fighter::face(Vec offset,float maxTurn) {
    float angle=std::atan2(dot(offset,cross(up,forward)),dot(offset,forward));
    forward=unit(yaw(std::clamp(angle,-maxTurn,maxTurn))*forward);
}
static void advance(Fighter &fighter,Vec axis,Vec toTarget,int slice,bool playable) {
    bool mobile=playable && !fighter.stun && !fighter.guardStun;
    if(mobile&&fighter.move==Idle) {
        Vec span=(fighter.feet[0].position-fighter.feet[1].position)*fighter.stats().lead;
        float direction=dot(toTarget,cross(up,fighter.forward))*fighter.stats().lead;
        float margin=direction>0?dot(span,cross(up,fighter.forward))*fighter.stats().lead-.156f:dot(span,fighter.forward)-.248f;
        fighter.face(toTarget,std::clamp(margin,0.f,.0165f));
    } else if(mobile&&fighter.stateAge<3&&!(fighter.move==Chop&&fighter.lowAngle>0)) fighter.face(toTarget,.048f);
    uint16_t keys=fighter.input;
    Vec line=unit(toTarget,axis);
    if(dot(line,axis)<0) line=-line;
    float lateral=float(bool(keys&Near))-float(bool(keys&Far));
    Vec wish=movementInput(keys,line);
    bool walking=mobile && fighter.move==Idle;
    if (!walking) wish={};
    float burst=ramp(0,4,fighter.footwork.burst);
    float pace=fighter.stats().speed*((fighter.id?.63f:.56f)+.30f*burst);
    pace*=(1-.50f*fighter.duck)*(fighter.guarding?.55f:1.f)*(.69f+.31f*ramp(0,40,fighter.balance));
    if ((keys&(Left|Right))&&dot(wish,fighter.forward)<0) pace*=.80f;
    bool braking=dot(fighter.velocity,wish*pace-fighter.velocity)<0;
    float accel=mobile ? (walking?(braking?16.f:13.5f+6.5f*burst):9.f) : 7.f;
    if(walking&&lateral!=0) {
        float circling=.46f+.35f*ramp(.52f,1.64f,length(toTarget));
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
        if(dot(wish,fighter.velocity)>=0) pace*=1-.92f*ramp(.043f,.084f,reach/fighter.stats().height);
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
    Vec desired=jointIK(root,goal,bend-root,thigh,shin);
    Vec joint=root+unit(before.at[knee]+limit(desired-before.at[knee],kneeStep)-root)*thigh;
    goal=joint+unit(goal-joint,-up)*shin;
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
static void continueStrike(Fighter &fighter,const Rig &rig,const Pose &before,Vec kneeStart) {
    if(fighter.move==Idle||fighter.move>=Trip) return;
    Pose &pose=fighter.pose;
    float travel=1;
    constexpr float wristStep=stepTime*13.8f;
    int lead=fighter.leadSide();
    for(int side:{0,sideStride}) {
        Vec step=pose.at[Wrist+side]-before.at[Wrist+side];
        if(side==lead) step+=fighter.jabDeflection;
        travel=std::max(travel,length2(step)/sq(wristStep));
        travel=std::max(travel,length2(pose.at[Ankle+side]-before.at[Ankle+side])/sq(stepTime*16.8f));
        if(fighter.move==Push) travel=std::max(travel,length2(pose.at[Knee+side]-before.at[Knee+side])/sq(stepTime*10.5f));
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
static Impact testContact(const Fight &fight,int index,const Pose (&old)[2]) {
    const Fighter &source=fight.player[index],&target=fight.player[1-index];
    const Pose &oldSource=old[index],&oldTarget=old[1-index];
    const Rig *rigs=fight.rigs;
    bool preparing=source.phase()==Windup&&source.move<Trip&&source.stateAge>=source.start(source.move)*.54f;
    if (source.connected||(!preparing&&source.phase()!=Live)||(target.doll.active&&source.move>=Trip)) return {};
    Move move=source.move;
    const Action &action=moves[move];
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
    Impact earliest;
    for(int order=0;order<10;order++) {
        int part=(order+6)%10;
        bool intercept=part>=6;
        int shield=part>=8?sideStride:0;
        if(intercept) {
            if(!cover||first==2||target.duck>.5f) continue;
        } else if(first==2?part<2:first==1?part>1:part!=0) continue;
        auto &zone=volumes[part];
        float radius=zone.radius+tipRadius(move);
        Vec middle=(zone.from+zone.to)*.5f;
        Vec nearStrike=kick?closest(middle,legNow.from,legNow.to):tipNow;
        float bound=radius+.5f*length(zone.to-zone.from)+(kick?.25f:.14f)+length(tipNow-tipBefore);
        if(length2(middle-nearStrike)>sq(bound)) continue;
        int side=part>=4 ? sideStride:0;
        bool covered=intercept||(first==2&&cover&&target.duck>.5f);
        bool downLow=move==Chop&&target.doll.active;
        Contact surface=downLow?sweepLow(source,rigs[source.id],oldSource,target,rigs[target.id],oldTarget,part):
            sweepStrike(source,rigs[source.id],oldSource,target.id,rigs[target.id],oldTarget,target.pose,part,previous[part],zone,covered);
        float fraction=surface.fraction;
        if(fraction>1||(earliest.result&&fraction>=earliest.fraction)) continue;
        Vec contact=surface.point;
        if(kick&&!surface.shoe&&!downLow&&part>0&&!(intercept&&part%2)) {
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
        Vec receiving=target.doll.active?target.doll.velocity:target.velocity;
        float relative=dot(source.velocity-receiving,source.forward);
        bool fittedJab=move==Lead&&part==0;
        Vec limb=(fittedJab?surface.fistStep+source.jabDeflection:now-before)/stepTime-source.velocity;
        float drive=std::max(dot(limb,source.forward),.66f*length(limb));
        float speed=std::clamp(.86f*drive+2.58f,3.9f,move==Lead?8.5f:10.5f);
        float effective=source.stats().kg*action.mass;
        float support=target.stats().kg*(first==0?.27f:.48f);
        float impulse=effective*support/(effective+support)*std::max(2.5f,speed+relative);
        impulse*=clean*sweet*source.movePower*boxing[source.punches.route].force;
        float factor=first==0?1.69f:part==0?1.41f:first==1?.94f:.67f;
        if(move==Push) factor*=.62f;
        if(move==Drive) factor+=.143f*ramp(1.005f,1.09f,sweet);
        float damage=std::min(135.f,impulse*factor*(counter?1.32f:1.f)*(1+.21f*target.body.felt())/target.stats().toughness);
        Result result=counter?Counter:Hit;
        Site site=part==0?Crown:first==1?(now.y<target.pose.at[Waist].y?Pelvis:Ribs):
            sideSite(std::abs(now.y-target.pose.at[Knee+side].y)<.085f?LKnee:part%2?LShin:LThigh,side);
        if(first==2&&target.doll.active)
            site=sideSite(length(contact-target.pose.at[Knee+side])<.12f?LKnee:
                length(contact-target.pose.at[Ankle+side])<.10f?LAnkle:part%2?LShin:LThigh,side);
        if (covered) {
            float weakness=first==2?target.body.leg(side):target.body.arm(shield)+.55f*target.body.arm(sideStride-shield);
            bool crushed=target.balance<=impulse*(.64f+.24f*weakness);
            result=crushed?Crushed:Blocked;
            damage*=crushed?.38f:0.f;
            if(intercept) {
                Vec elbow=mix(previous[part].from,zone.from,fraction);
                site=sideSite(part%2?LHand:length2(contact-elbow)<sq(.075f)?LElbow:LForearm,shield);
            }
        }
        if(first==2||intercept) damage=0;
        int stun=result==Blocked?(move==Lead?10:13):result==Crushed?37:move==Lead?15:move==Chop||move==Hook?19:24;
        if(result==Hit||result==Counter) {
            if(source.punches.route!=Unlinked) stun=boxing[source.punches.route].hitstun;
        }
        if (counter&&!covered) stun+=6;
        int advantage=stun-source.remaining()+1;
        earliest={result,move,part==0?Skull:Region(first),index,0,advantage,damage,impulse,contact,site,fraction,source.punches.route,stun};
        Vec relativeStep=now-before-((zone.from+zone.to)-(previous[part].from+previous[part].to))*.5f;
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
    fighter.jabDeflection={};
    fighter.punches={};
    fighter.move=Idle; fighter.stateAge=0; fighter.connected=true; fighter.guarding=false;
}
void Fighter::interrupt() {
    interrupted=pose;reactionAge=0;
    interruptedMove=Idle;
    tripTurn=0;
    if(tripFoldTicks<tripFoldFrames) tripFoldTicks=0;
    cancelMove(*this);buffer=0;
}
static void distribute(Fighter &source,Fighter &target,const Impact &impact) {
    Body &striker=source.body,&receiver=target.body;
    int side=leadHand(impact.move)?source.leadSide():sideStride-source.leadSide();
    striker.stress(.10f+impact.impulse*.0026f);
    receiver.stress(.16f+impact.impulse*.0068f);
    bool blocked=impact.result==Blocked||impact.result==Crushed;
    float force=impact.impulse*injuryScale;
    float recoil=force*.55f;
    if (isPunch(impact.move)) {
        striker.loadFinger(side,impact.strikingPart,recoil*(blocked?1.15f:.90f));
        striker.load(sideSite(LHand,side),recoil*(blocked?.54f:.32f));
        striker.load(sideSite(LWrist,side),recoil*.52f);
        striker.load(sideSite(LElbow,side),recoil*.16f);
    } else if(impact.move==ShortKnee) {
        striker.load(sideSite(LKnee,side),recoil*(blocked?.41f:.17f));
    } else {
        striker.load(sideSite(LFoot,side),recoil*(blocked?.66f:.30f));
        striker.load(sideSite(LAnkle,side),recoil*.24f);
        striker.load(sideSite(LShin,side),recoil*.21f);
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
    float previous=target.body.injury(impact.site);
    distribute(source,target,impact);
    impact.localDamage=target.body.injury(impact.site)-previous;
    target.takeDamage(impact.damage);
    target.balance=std::max(0.f,target.balance-impact.impulse*(block?.64f:impact.region==Base?.89f:.33f));
    target.regen=block?51:42;
    Vec direction=source.forward;
    bool hook=impact.move==Hook;
    if(hook) {
        Vec travel=flat(impact.travel);
        float approach=dot(travel,source.forward);
        direction=unit(travel+source.forward*std::max(0.f,.20f-approach),source.forward);
    }
    float shove=impact.impulse*(block?1.25f:2.20f);
    if(impact.move==Push) shove*=2.75f;
    if(target.doll.active) {
        auto& down=target.doll;
        Vec incoming=impact.travel*(impact.impulse/target.stats().kg);
        down.velocity+=flat(incoming);
        if(impact.region==Base) {
            int leg=impact.site>=RightThigh;
            down.deflectionSpeed[leg]+=limit(incoming*3.2f,2.5f);
        }
        int pending=int(std::ceil((riseTime-std::max(0.f,down.ground))/stepTime));
        if(down.rollTime>=0&&down.rollTime<rollDuration) pending+=int(std::ceil((rollDuration-down.rollTime)/stepTime));
        int remaining=(pending+slices-1)/slices;
        impact.advantage=std::max(impact.stunFrames,remaining)-source.remaining()+1;
    } else {
        target.velocity+=direction*(shove/target.stats().kg);
        target.velocity=limit(target.velocity,impact.move==Push?3.46f:2.72f);
    }
    source.velocity-=direction*(shove*(block?.61f:.24f)/source.stats().kg);
    int stun=impact.stunFrames+1;
    float intensity=std::clamp(impact.impulse*1.55f/target.stats().kg,.26f,1.24f);
    float torque=std::clamp(dot(impact.point-target.pose.at[Chest],cross(up,target.forward))*2.1f,-.46f,.46f);
    target.swayBack=intensity*(block?.052f:impact.move==Push?.147f:impact.region==Base?.021f:.078f);
    target.neckSnap=intensity*(block?.16f:impact.region==Skull?.34f:impact.region==Base?-.27f:.39f);
    if (block) {target.guardStun=stun;target.recoil=.19f*intensity;}
    else {
        target.stun=target.stunTotal=std::max(2,stun);
        target.guardStun=0;
        target.wasCounter=impact.result==Counter;
        target.recoil=sat(intensity*(impact.region==Skull?1.27f:impact.move==Push?.85f:.24f));
        target.twist=(source.stats().lead*(leadHand(impact.move)?-.31f:.30f)+torque)*intensity;
        target.stumble=intensity*(impact.region==Skull?.10f:impact.move==Push?.26f:impact.region==Base?.87f:1.08f);
        target.lean=(impact.region==Base?.36f:.11f)*intensity*target.stats().lead;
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
    if (target.vitality<=0||target.body.critical()) impact.result=Knockout;
    int hitstop=impact.result==Knockout?10:(block||hook)?3:impact.move==Lead?4:7;
    fight.freeze=std::max(fight.freeze,hitstop);
    fight.report(impact);
}
void Fighter::takeDamage(float damage) {
    float lost=std::min(damage,vitality);
    vitality-=lost;
    recoverable=vitality>0?std::min(24.f,recoverable+.30f*lost):0.f;
}
void Fight::checkFinish() {
    if (winner>=0) return;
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
    fight.tie={}; fight.freeze=4;
    fight.report({Broken,move,Torso,owner,0,0,0,0,(fight.player[0].pos+fight.player[1].pos)*.5f+up*1.25f});
}
static void handleTie(Fight &fight) {
    Tie &tie=fight.tie;
    Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    bool escape=(other.pressed&Throw);
    if (tie.age<Tie::escapeFrames&&escape) { breakHold(fight); return; }
    if(tie.move==Clinch) {
        if(owner.pressed&Throw) tie.choice=Trip;
        else if(owner.pressed&Low) tie.choice=ShortKnee;
        else if(owner.judoka()&&(owner.pressed&Jab)) tie.choice=FootSweep;
        else if(owner.judoka()&&(owner.pressed&Cross)) tie.choice=ShoulderThrow;
        owner.buffer=other.buffer=0;
        if(++tie.age<=Tie::escapeFrames) return;
        if(tie.age>Tie::choiceFrames) {breakHold(fight);return;}
        if(tie.choice==Idle) return;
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
        if(fighter.recoverable>0&&winner<0&&tie.owner<0&&!fighter.doll.active&&fighter.move==Idle&&
           !fighter.stun&&!fighter.guardStun&&frame-lastContact.frame>=2*ticksPerSecond&&separation()>=1.70f) {
            float recovered=std::min(fighter.recoverable,6.f/ticksPerSecond);
            fighter.vitality=std::min(maxVitality,fighter.vitality+recovered);
            fighter.recoverable-=recovered;
        }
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
        float turnRate=-dot(approach,cross(up,line))/std::max(.25f,length2(line));
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            fighter.reactionAge=std::min(100.f,fighter.reactionAge+1.f/slices);
            if(tie.owner>=0||(fighter.doll.active&&fighter.doll.ground>=bracePlant&&fighter.doll.ground<1.2f)) continue;
            float rate=turnRate;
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
            fighter.plant(forecast,fighter.doll.active&&fighter.doll.ground<bracePlant,hold,rate);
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
            continueStrike(fighter,rigs[fighter.id],old[index],kneeStart[index]);
        }
        for(int index:{0,1}) if(player[index].move==ShortKnee) clearKneeHands(index,old[1-index]);
        if (winner>=0||tie.owner>=0||freeze) continue;
        Impact impacts[2]={testContact(*this,0,old),testContact(*this,1,old)};
        bool yielding[2]{};
        for(int index:{0,1}) if(impacts[index].result&&player[index].phase()==Windup) {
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
                if(fighter.move==Chop&&fighter.lowAngle>0) {
                    int rear=sideStride-fighter.leadSide();
                    fighter.contactPoint=fighter.pose.at[Ankle+rear]-fighter.pose.at[Hip+rear];
                    fighter.contactKnee=fighter.pose.at[Knee+rear]-fighter.pose.at[Hip+rear];
                }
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
}
}
