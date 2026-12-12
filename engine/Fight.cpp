#include "Fight.hpp"
#include "Contact.hpp"
#include "Motion.hpp"

namespace fl {
Phase Fighter::phaseAt(int age) const {
    if (vitality<=0) return Finished;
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
    *this=Fight{};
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
}
Move readMove(uint16_t press,uint16_t input,bool facesRight) {
    int direction=input&(Left|Right);
    bool forward=direction==(facesRight?Right:Left),back=direction==(facesRight?Left:Right);
    if (press&Throw) return forward?Clinch:back?Turn:Trip;
    if (press&Cross) return input&Duck?BodyCross:Drive;
    if (press&Jab) return Lead;
    if (press&Kick) return forward?Push:Round;
    if (press&Low) return back?ShortKnee:Chop;
    return Idle;
}
static void bufferCommand(Fighter &fighter,uint16_t input,Vec axis) {
    Move request=readMove(input&~fighter.input,input,dot(fighter.forward,axis)>0);
    fighter.pressed|=input&~fighter.input;
    fighter.input=input;
    if (request!=Idle) { fighter.pending=request; fighter.buffer=6; }
}
static void beginFrame(Fighter &fighter,const Fighter &opponent,const Rig &opponentRig,bool playable) {
    Body &body=fighter.body;
    if(fighter.doll.active&&fighter.vitality>0&&fighter.doll.ground>=riseTime) fighter.doll.active=false;
    float effort=(100-fighter.balance)*.01f+.71f*body.adrenaline+.42f*body.felt();
    fighter.breathPhase+=((fighter.id?1.86f:2.15f)+1.18f*effort)/ticksPerSecond;
    if(fighter.breathPhase>2*pi) fighter.breathPhase-=2*pi;
    if (playable) body.tick();
    if (fighter.buffer&&!body.can(fighter.pending,fighter.leadSide())) fighter.buffer=0;
    bool groundGrab=opponent.doll.active&&opponent.doll.ground<.48f&&fighter.pending>=Trip;
    if (!fighter.doll.active && !groundGrab && playable && !fighter.stun && !fighter.guardStun && fighter.move==Idle && fighter.buffer) {
        fighter.move=fighter.pending;
        fighter.stateAge=0; fighter.buffer=0; fighter.connected=false;
        fighter.contactAge=-1;
        fighter.movePower=(.52f+.48f*ramp(0,53,fighter.balance))*body.power(fighter.move,fighter.leadSide());
        float gap=length(opponent.pos-fighter.pos);
        fighter.moveRange=gap;
        float stepScale=ramp(.58f,1.51f,gap);
        if(fighter.move==Lead) stepScale=ramp(.92f,1.29f,gap);
        if(isCross(fighter.move)) stepScale=ramp(fighter.id?.94f:.88f,1.60f,gap);
        if(fighter.move==Round) stepScale=ramp(.57f,1.17f,gap);
        if(fighter.move==ShortKnee) stepScale=ramp(.605f,.806f,gap);
        fighter.stepDistance=moves[fighter.move].step*fighter.movePower*stepScale;
        fighter.aim=opponent.pos+opponent.forward*(.173f*opponent.stats().height/1.8f);
        fighter.aim.y=opponentRig.bind[Head].y-.043f;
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
    bool free=playable&&(!fighter.doll.active||rising)&&!fighter.stun&&fighter.move==Idle;
    fighter.guarding=free && ((fighter.input&Guard)||fighter.guardStun);
    float low=free && (fighter.input&Duck) ? 1.f:0.f;
    if (fighter.guardStun==0) fighter.duck+=std::clamp(low-fighter.duck,-.18f,.22f);
    fighter.block+=std::clamp(float(fighter.guarding)-fighter.block,-.25f,.32f);
    if(free&&fighter.block>.4f) fighter.guarding=true;
    float check=0;
    if(free&&opponent.move==Chop&&fighter.body.leg(fighter.leadSide())<1) {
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
    if (mobile && (fighter.move==Idle || fighter.stateAge<3)) fighter.face(toTarget,.048f);
    uint16_t keys=fighter.input;
    Vec line=unit(toTarget,axis);
    if(dot(line,axis)<0) line=-line;
    float lateral=float(bool(keys&Near))-float(bool(keys&Far));
    Vec wish=line*(float(bool(keys&Right))-float(bool(keys&Left)))+cross(line,up)*lateral;
    wish=limit(wish,1);
    bool walking=mobile && fighter.move==Idle;
    if (!walking) wish={};
    float pace=fighter.stats().speed*(1-.50f*fighter.duck)*(fighter.guarding?.55f:1.f)*(.69f+.31f*ramp(0,40,fighter.balance));
    pace*=(1-.66f*fighter.body.legs())*(1-.33f*fighter.body.felt());
    if (dot(wish,fighter.forward)<0) pace*=.80f;
    float accel=mobile ? (walking?19.4f:9.f) : 7.f;
    if(walking&&lateral!=0) {
        pace*=.55f+.45f*ramp(.52f,1.55f,length(toTarget));
        Vec tangent=cross(axis,line);
        float turn=std::clamp(tangent.y,-.13f,.13f);
        fighter.velocity=yaw(turn*.18f)*fighter.velocity;
    }
    fighter.velocity+=limit(wish*pace-fighter.velocity,stepTime*accel);
    if(walking&&length2(toTarget)<sq(.91f)) {
        Vec inward=unit(toTarget,fighter.forward);
        float closing=std::max(0.f,dot(fighter.velocity,inward));
        float brake=std::sqrt(2*accel*std::max(0.f,length(toTarget)-.61f));
        fighter.velocity-=inward*std::max(0.f,closing-brake);
    }
    fighter.pos+=fighter.velocity*stepTime;
    float speed=length(fighter.velocity);
    fighter.walking=mix(fighter.walking,walking?sat(speed/1.5f):0.f,.065f);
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
static void continueStrike(Fighter &fighter,const Pose &before) {
    if(fighter.move==Idle||fighter.move>=Trip) return;
    Pose &pose=fighter.pose;
    float travel=1;
    for(int side:{0,sideStride}) {
        travel=std::max(travel,length2(pose.at[Wrist+side]-before.at[Wrist+side])/sq(stepTime*13.8f));
        travel=std::max(travel,length2(pose.at[Ankle+side]-before.at[Ankle+side])/sq(stepTime*16.8f));
    }
    if(travel>1) stopAt(pose,before,1/std::sqrt(travel));
}
static Impact testContact(int index,const Fighter &source,const Fighter &target,const Pose &oldSource,const Pose &oldTarget,const Rig *rigs) {
    bool preparing=source.phase()==Windup&&source.move<Trip&&source.stateAge>=source.start(source.move)*.54f;
    bool waking=target.doll.active&&target.vitality>0&&target.doll.ground>=riseTime-.12f;
    if (source.connected||(!preparing&&source.phase()!=Live)||(target.doll.active&&!waking)) return {};
    Move move=source.move;
    const Action &action=moves[move];
    Vec offset=target.pos-source.pos;
    float aim=dot(source.forward,unit(offset));
    if (aim<.45f) return {};
    if (action.height==Grab) {
        if (length(offset)>.755f*source.stats().height/1.8f || aim<.79f || target.duck>.55f || target.stun||target.guardStun) return {};
        return {Grabbed,move,Torso,index,0,0,0,0,target.pose.at[Chest]};
    }
    Vec tipNow=tip(source,source.pose),tipBefore=tip(source,oldSource);
    auto volumes=targets(target,target.pose),previous=targets(target,oldTarget);
    int first=action.height==LowLine?2:action.height==Mid?1:0;
    bool kick=isKick(move);
    Capsule legNow{},legBefore{};
    if(kick) {legNow=strikingLeg(source,source.pose);legBefore=strikingLeg(source,oldSource);}
    bool faces=dot(target.forward,unit(-offset))>.42f;
    bool cover=target.guarding&&faces&&target.block>.4f;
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
        Contact surface=sweepStrike(source,rigs[source.id],oldSource,rigs[target.id],oldTarget,target.pose,part,previous[part],zone);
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
        int side=part>=4 ? sideStride:0;
        bool covered=intercept||(first==2&&cover&&target.duck>.5f&&target.body.leg(side)<1);
        bool counter=target.phase()==Windup||target.phase()==Live;
        float clean=covered?1.f:1-.55f*ramp(.28f,1.f,alignment/radius);
        float sweet=1;
        if(isPunch(move)) {
            int arm=move==Lead?source.leadSide():sideStride-source.leadSide();
            Vec shoulder=source.pose.at[Shoulder+arm];
            float span=length(source.pose.at[Elbow+arm]-shoulder)+length(now-source.pose.at[Elbow+arm]);
            sweet=.66f+.43f*ramp(.46f,.95f,length(now-shoulder)/span);
        }
        float relative=dot(source.velocity-target.velocity,source.forward);
        Vec limb=(now-before)/stepTime-source.velocity;
        float drive=std::max(dot(limb,source.forward),.66f*length(limb));
        float speed=std::clamp(.86f*drive+2.58f,3.9f,move==Lead?8.5f:10.5f);
        float effective=source.stats().kg*action.mass;
        float support=target.stats().kg*(first==0?.27f:.48f);
        float impulse=effective*support/(effective+support)*std::max(2.5f,speed+relative);
        impulse*=clean*sweet*source.movePower;
        float factor=first==0?1.69f:part==0?1.41f:first==1?.94f:.67f;
        if(move==Push) factor*=.62f;
        if(move==Drive) factor+=.143f*ramp(1.005f,1.09f,sweet);
        float damage=std::min(135.f,impulse*factor*(counter?1.32f:1.f)*(1+.21f*target.body.felt())/target.stats().toughness);
        Result result=counter?Counter:Hit;
        Site site=part==0?(now.y<target.pose.chin().y?Jaw:Crown):first==1?(now.y<target.pose.at[Waist].y?Pelvis:Ribs):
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
        int stun=result==Blocked?(move==Lead?8:13):result==Crushed?37:move==Lead?15:move==Chop?19:24;
        if (counter&&!covered) stun+=6;
        int advantage=stun-source.remaining()+1;
        earliest={result,move,part==0?Skull:Region(first),index,0,advantage,damage,impulse,contact,site,fraction};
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
    serial++;
}
static void cancelMove(Fighter &fighter) {
    fighter.fromClinch=false;
    fighter.move=Idle; fighter.stateAge=0; fighter.connected=true; fighter.guarding=false;
}
void Fighter::interrupt() {
    interrupted=pose;reactionAge=0;
    cancelMove(*this);buffer=0;
}
static void distribute(Fighter &source,Fighter &target,const Impact &impact) {
    float force=impact.impulse;
    Body &striker=source.body,&receiver=target.body;
    int side=impact.move==Lead?source.leadSide():sideStride-source.leadSide();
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
    receiver.load(impact.site,load*(blocked?.78f:impact.region==Base?1.24f:1.06f));
    if (blocked && impact.region!=Base) {
        int arm=impact.site>=RightShoulder?sideStride:0;
        receiver.load(sideSite(LUpper,arm),load*.39f);
        receiver.load(sideSite(LShoulder,arm),load*.27f);
        receiver.load(sideSite(LWrist,arm),load*.37f);
        receiver.load(sideSite(LHand,arm),load*.22f);
    } else if (impact.region==Skull) {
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
    if(isKick(impact.move)) {
        int rear=sideStride-source.leadSide();
        Vec hip=source.pose.at[Hip+rear];
        source.contactPoint=source.pose.at[Ankle+rear]-hip;
        source.contactKnee=source.pose.at[Knee+rear]-hip;
    } else source.contactPoint=tip(source,source.pose);
    source.contactAge=source.stateAge+(slice+impact.fraction)/slices;
    target.interrupted=target.pose;
    target.reactionAge=0;
    bool block=impact.result==Blocked;
    distribute(source,target,impact);
    target.vitality=std::max(0.f,target.vitality-impact.damage);
    target.balance=std::max(0.f,target.balance-impact.impulse*(block?.64f:impact.region==Base?.89f:.33f));
    target.regen=block?51:42;
    Vec direction=source.forward;
    float shove=impact.impulse*(block?1.25f:2.20f);
    if(impact.move==Push) shove*=2.75f;
    target.velocity+=direction*(shove/target.stats().kg);
    target.velocity=limit(target.velocity,impact.move==Push?3.46f:2.72f);
    source.velocity-=direction*(shove*(block?.61f:.24f)/source.stats().kg);
    int stun=impact.advantage+source.duration(impact.move)-source.stateAge;
    float intensity=std::clamp(impact.impulse*1.55f/target.stats().kg,.26f,1.24f);
    float torque=std::clamp(dot(impact.point-target.pose.at[Chest],cross(up,target.forward))*2.1f,-.46f,.46f);
    target.swayBack=intensity*(block?.052f:impact.move==Push?.147f:impact.region==Base?.021f:.078f);
    target.neckSnap=intensity*(block?.16f:impact.region==Skull?.82f:impact.region==Base?-.27f:.39f);
    if (block) {target.guardStun=stun;target.recoil=.19f*intensity;}
    else {
        target.stun=target.stunTotal=std::max(2,stun);
        target.guardStun=0;
        target.wasCounter=impact.result==Counter;
        target.recoil=sat(intensity*(impact.region==Skull?1.27f:impact.move==Push?.85f:.24f));
        target.twist=(source.stats().lead*(impact.move==Lead?-.31f:.30f)+torque)*intensity;
        target.stumble=intensity*(impact.region==Skull?.10f:impact.move==Push?.26f:impact.region==Base?.87f:1.08f);
        target.lean=(impact.region==Base?.36f:.11f)*intensity*target.stats().lead;
    }
    if (target.vitality<=0||target.body.stopped()) impact.result=Knockout;
    fight.freeze=std::max(fight.freeze,impact.result==Knockout?10:block?3:impact.move==Lead?4:7);
    fight.report(impact);
}
void Fight::checkFinish() {
    if (winner>=0) return;
    for (auto &fighter:player) if(fighter.body.stopped()) fighter.vitality=0;
    bool out0=player[0].vitality<=0,out1=player[1].vitality<=0;
    if (!out0&&!out1) return;
    winner=out0&&out1?2:out0?1:0;
    tie={};
    for (int index:{0,1}) {
        Fighter &fighter=player[index];
        if (fighter.vitality<=0&&!fighter.doll.active) {
            const Impact &received=trade.result!=Quiet&&trade.attacker!=index?trade:last;
            Vec travel=received.result==Knockout?player[1-index].forward:-fighter.forward;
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
        owner.buffer=other.buffer=0;
        if(++tie.age<=Tie::escapeFrames) return;
        if(tie.age>Tie::choiceFrames) {breakHold(fight);return;}
        if(tie.choice==Idle||!owner.body.can(tie.choice,owner.leadSide())) return;
        for(int index:{0,1}) {
            Fighter &fighter=fight.player[index];
            fighter.interrupt();
            tie.origin[index]=fighter.pos;
            tie.heading[index]=fighter.forward;
            for(int foot:{0,1}) tie.soles[index][foot]=fighter.pose.at[Ankle+foot*sideStride];
        }
        if(tie.choice==ShortKnee) {
            owner.pending=ShortKnee;owner.buffer=1;
            owner.fromClinch=true;
            fight.tie={};
        } else {
            tie.move=Trip;tie.age=0;
            owner.balance=std::max(0.f,owner.balance-moves[Trip].cost);
            if(escape) breakHold(fight);
        }
        return;
    }
    if (++tie.age<=Tie::holdFrames) return;
    Vec across=cross(up,tie.direction)*owner.stats().lead;
    Vec direction=tie.move==Trip?unit(tie.direction+across*.15f):unit(-tie.direction*.71f+across*.78f);
    float force=owner.stats().kg/other.stats().kg;
    float damage=(tie.move==Turn?49.f:39.f)*force*owner.movePower;
    Site site=tie.move==Turn?Spine:Pelvis;
    other.body.load(site,damage*.87f);
    other.body.load(sideSite(LShoulder,other.leadSide()),damage*.70f);
    other.body.load(sideSite(LUpper,other.leadSide()),damage*.49f);
    owner.body.stress(.32f);other.body.stress(.68f);
    other.vitality=std::max(0.f,other.vitality-damage);
    other.balance=std::max(0.f,other.balance-32.f);
    other.regen=70;
    fight.fall(1-tie.owner,direction*(.94f+force*.45f)-up*(tie.move==Trip?1.06f:1.58f));
    owner.interrupted=owner.pose;owner.reactionAge=0;
    owner.velocity=-direction*1.36f;
    for(int foot:{0,1}) {
        int ankle=Ankle+sideStride*foot;
        FootPlant &plant=owner.feet[foot];
        plant={};plant.position=flat(owner.pose.at[ankle]);
        plant.heading=unit(flat(owner.pose.rotation[ankle].z),owner.forward);
    }
    owner.stun=Tie::releaseStun;fight.freeze=2;
    fight.report({other.vitality?Thrown:Knockout,tie.move,Torso,tie.owner,0,recoveryFrames(other)-owner.stun,damage,force*52,other.pose.at[Root],site});
    fight.tie={}; fight.checkFinish();
}
void Fight::tick(uint16_t first,uint16_t second) {
    bufferCommand(player[0],first,axis); bufferCommand(player[1],second,axis);
    if (freeze) { freeze--; return; }
    if (winner>=0) finishAge++;
    if(winner<0&&tie.owner<0) groundInput();
    if(pin.owner>=0) {
        Fighter &owner=player[pin.owner];
        for(auto &fighter:player) {fighter.pressed=0;fighter.buffer=0;}
        if(winner<0) for(int slice=0;slice<slices;slice++) {
            float age=pin.age+(pin.escaping?-1:1)*(slice+1.f)/slices;
            owner.pos=mix(pin.origin,pin.destination,ramp(0,Pin::entry,age));
            player[1-pin.owner].pose=pinDefense(age);
            owner.pose=pinPose(age);
        }
        if(winner<0&&pin.escaping) {
            if(--pin.age<=0) {
                owner.stun=12;owner.interrupt();owner.plant(separation(),true);
                pin={};
            }
        } else if(winner<0&&++pin.age>=Pin::limit) {
            winner=pin.owner;
            report({Pinned,Clinch,Torso,winner,0,0,0,0,player[1-winner].pose.at[Chest]});
        }
        frame++;
        return;
    }
    if (tie.owner!=-1) handleTie(*this);
    for(int index:{0,1}) {
        player[index].pressed=0;
        auto &opponent=player[1-index];
        beginFrame(player[index],opponent,rigs[opponent.id],winner<0&&tie.owner<0);
    }
    for (int slice=0;slice<slices;slice++) {
        if(tie.owner>=0) placeClinch(*this,tie.age-1+(slice+1.f)/slices);
        Vec line=player[1].pos-player[0].pos;
        for (int index:{0,1}) {
            Fighter &fighter=player[index];
            if (fighter.doll.active) solveDoll(index,index?-line:line);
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
            if(tie.owner<0) fighter.plant(forecast,fighter.doll.active);
        }
        float time=(slice+1.f)/slices;
        Pose next=animate(0,time);
        player[1].pose=animate(1,time);
        player[0].pose=next;
        alignGaze();
        for(int index:{0,1}) {
            auto &fighter=player[index];
            Basis &head=fighter.pose.rotation[Head];
            Basis prior=old[index].rotation[Head];
            float delta=length(head.z-prior.z);
            if(delta>.074f) head=blendBasis(prior,head,.074f/delta);
            continueStrike(fighter,old[index]);
        }
        if (winner>=0||tie.owner>=0||freeze) continue;
        Impact impacts[2]={testContact(0,player[0],player[1],old[0],old[1],rigs),testContact(1,player[1],player[0],old[1],old[0],rigs)};
        for(int index:{0,1}) if(impacts[index].result&&(player[index].phase()==Windup||player[1-index].doll.active)) {
            stopAt(player[index].pose,old[index],impacts[index].fraction);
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
                for(int foot:{0,1}) tie.soles[index][foot]=fighter.pose.at[Ankle+foot*sideStride];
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
            if (!fighter.connected && fighter.stateAge==fighter.start(fighter.move)+moves[fighter.move].active) report({Miss,fighter.move,None,index,0,-fighter.remaining(),0,0,{}});
            if (fighter.stateAge>=fighter.duration(fighter.move)) cancelMove(fighter);
        }
    }
    frame++;
}
}
