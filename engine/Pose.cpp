#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"

namespace fl {
Basis jointFrame(Vec axis,Vec secondary) {
    Vec along=unit(axis);
    Vec hinge=unit(cross(along,secondary),unit(cross(along,up),front));
    return {along,cross(hinge,along),hinge};
}
Vec shoulderSocket(const Pose &pose,const Rig &rig,int side,Vec offset) {
    Vec base=rig.skeleton[side?38:74];
    Vec collar=pose.rotation[Chest]*(base-rig.bind[Chest]);
    Vec rest=rig.bind[Shoulder+side]-base;
    return pose.at[Chest]+collar+unit(offset-collar,pose.rotation[Chest]*unit(rest))*length(rest);
}
static void hookArm(Pose &pose,const Rig &rig,const Fighter &fighter,const StrikeMotion &motion) {
    int side=fighter.leadSide(),shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    auto &joint=pose.at;
    float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist);
    float hand=fighter.stats().lead;
    Basis chest=pose.rotation[Chest];
    float extension=ramp(.69f,1.06f,fighter.moveRange);
    float sweep=mix(-.04f,.57f,motion.swing);
    Vec across=unit(flat(chest.x*hand*std::cos(sweep)+chest.z*std::sin(sweep)));
    float height=std::clamp((fighter.aim.y-joint[shoulder].y)/(upper+lower+length(rig.handAxis(side))),-.14f,.43f);
    float rise=height-.07f;
    Vec arm=across*std::sqrt(1-sq(rise))+up*rise;
    Vec inward=cross(across,up)*hand;
    Vec lift=unit(up-arm*rise);
    float bend=mix(1.71f,1.14f,extension);
    float roll=std::asin(std::clamp((height+.05f-rise*std::cos(bend))/(lift.y*std::sin(bend)),-.8f,.8f));
    Vec plane=inward*std::cos(roll)+lift*std::sin(roll);
    Vec forearm=arm*std::cos(bend)+plane*std::sin(bend);
    float weight=motion.reach;
    if(fighter.connected) {
        arm=unit(fighter.contactElbow);
        forearm=unit(fighter.contactPoint-fighter.contactElbow);
        weight=1-motion.recoil;
    }
    Vec guard=unit(joint[elbow]-joint[shoulder]);
    Vec ready=unit(joint[wrist]-joint[elbow]);
    Vec raised=unit(mix(guard,arm,weight));
    Vec hinge=cross(guard,arm);
    float arc=std::atan2(length(hinge),dot(guard,arm));
    float guide=fighter.connected?1.f:1-ramp(.38f,.66f,weight);
    if(guide>0&&length2(hinge)>.0001f) {
        Vec swing=turnAround(unit(hinge),arc*weight)*guard;
        raised=unit(mix(raised,swing,guide));
    }
    float startFlex=std::acos(std::clamp(dot(guard,ready),-.8660254f,1.f));
    float finishFlex=std::acos(std::clamp(dot(arm,forearm),-.8660254f,1.f));
    Vec startPlane=align(guard,raised)*unit(ready-guard*dot(guard,ready));
    Vec finishPlane=align(arm,raised)*unit(forearm-arm*dot(arm,forearm));
    float twist=std::atan2(dot(raised,cross(startPlane,finishPlane)),dot(startPlane,finishPlane));
    float flexion=mix(startFlex,finishFlex,weight);
    Vec curled=raised*std::cos(flexion)+turnAround(raised,twist*weight)*startPlane*std::sin(flexion);
    Vec prior=unit(fighter.pose.at[elbow]-fighter.pose.at[shoulder]);
    Vec priorLow=unit(fighter.pose.at[wrist]-fighter.pose.at[elbow]);
    raised=unit(prior+limit(raised-prior,stepTime*17.f));
    curled=unit(priorLow+limit(curled-priorLow,stepTime*22.f));
    joint[elbow]=joint[shoulder]+raised*upper;
    joint[wrist]=joint[elbow]+curled*lower;
}
static Vec clearElbow(Vec shoulder,Vec elbow,Vec target,Vec origin,Vec outside,float width) {
    Vec axis=unit(target-shoulder);
    Vec center=shoulder+axis*dot(elbow-shoulder,axis);
    float radius=length(elbow-center);
    Vec lateral=outside-axis*dot(outside,axis);
    float clearance=width-dot(center-origin,outside);
    if(dot(elbow-origin,outside)>=width||radius<.001f||length2(lateral)<.001f) return elbow;
    float amount=std::clamp(clearance/(length(lateral)*radius),-1.f,.98f);
    lateral=unit(lateral);
    Vec tangent=unit(cross(axis,lateral));
    if(dot(tangent,elbow-center)<0) tangent=-tangent;
    return center+(lateral*amount+tangent*std::sqrt(1-sq(amount)))*radius;
}
static void recoverStraight(Pose &pose,const Fighter &fighter,const Rig &rig,int side,Vec target,float reach,float travel,Vec clearance={}) {
    int shoulder=Shoulder+side,elbow=Elbow+side;
    auto &joint=pose.at;
    float upper=rig.span(shoulder,elbow);
    Vec prior=fighter.pose.at[elbow];
    Vec bend=prior+limit(joint[elbow]-prior,travel);
    Vec away=unit(bend+clearance-target);
    Vec next=target+away*reach;
    if(dot(next-joint[shoulder],away)<=.74f*upper) return;
    Vec collar=joint[Chest]+pose.rotation[Chest]*(rig.skeleton[side?38:74]-rig.bind[Chest]);
    float clavicle=length(joint[shoulder]-collar);
    Vec socket=jointIK(collar,next,joint[shoulder]-collar,clavicle,upper);
    socket=clearElbow(collar,socket,next,next,away,-.80f*upper);
    joint[shoulder]=followHinge(collar,next,socket,fighter.pose.at[shoulder],.010f);
    joint[elbow]=next;
}
static void guideBodyCross(Pose &pose,const Fighter &fighter,const Rig &rig,int side,Vec target,float reach,float across) {
    int shoulder=Shoulder+side,elbow=Elbow+side;
    auto &joint=pose.at;
    float upper=rig.span(shoulder,elbow);
    float fold=dot(unit(joint[elbow]-target),joint[elbow]-joint[shoulder])/upper;
    float low=ramp(.105f,.14f,joint[shoulder].y-fighter.aim.y);
    float weight=low*ramp(.93f,.984f,fold)*ramp(.05f,.08f,across);
    if(weight<=0) return;
    Vec prior=fighter.pose.at[elbow];
    Vec bend=prior+limit(joint[elbow]-prior,.0085f);
    Vec next=target+unit(mix(joint[elbow],bend,weight)-target)*reach;
    Vec collar=joint[Chest]+pose.rotation[Chest]*(rig.skeleton[side?38:74]-rig.bind[Chest]);
    float clavicle=length(joint[shoulder]-collar);
    float span=length(next-collar);
    if(span<std::abs(clavicle-upper)+.001f||span>clavicle+upper-.0003f) return;
    joint[shoulder]=jointIK(collar,next,joint[shoulder]-collar,clavicle,upper);
    joint[elbow]=next;
}
static void rotateArm(Pose &pose,const Rig &rig,int side) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    Vec upper=rig.bind[elbow]-rig.bind[shoulder],lower=rig.bind[wrist]-rig.bind[elbow];
    Vec raised=pose.at[elbow]-pose.at[shoulder],bent=pose.at[wrist]-pose.at[elbow];
    pose.rotation[shoulder]=jointFrame(raised,bent)*jointFrame(upper,lower).inverse();
    pose.rotation[elbow]=jointFrame(bent,raised)*jointFrame(lower,upper).inverse();
}
void rotateLimbs(Pose &pose,const Rig &rig) {
    for (int side : {0,sideStride}) {
        for (int bone : {Hip,Knee}) {
            int index=bone+side;
            Basis base=pose.rotation[Root];
            Vec bindAxis=rig.bind[index+1]-rig.bind[index];
            pose.rotation[index]=align(base*bindAxis,pose.at[index+1]-pose.at[index])*base;
        }
        rotateArm(pose,rig,side);
        int elbow=Elbow+side,wrist=Wrist+side;
        pose.rotation[wrist]=pose.rotation[elbow];
        pose.knuckles[side?1:0]=unit(pose.at[wrist]-pose.at[elbow])*length(rig.handAxis(side));
    }
}

void Fight::alignGaze() {
    for(int pass=0;pass<2;pass++) {
        Vec eyes[2];
        for(int index:{0,1}) {
            const auto &fighter=player[index];
            eyes[index]=fighter.pose.at[Head]+fighter.pose.rotation[Head]*rigs[fighter.id].eyeLine;
        }
        for(int index:{0,1}) {
            auto &fighter=player[index];
            if(fighter.doll.active&&(fighter.vitality<=0||fighter.doll.ground<.85f)) continue;
            Vec toEyes=eyes[1-index]-eyes[index];
            Vec toHead=player[1-index].pose.at[Head]-fighter.pose.at[Head];
            Vec sight=mix(toHead,toEyes,ramp(.24f,.48f,length(flat(toEyes))));
            sight+=fighter.forward*std::max(0.f,.155f-dot(sight,fighter.forward));
            sight=unit(sight,fighter.forward);
            Vec horizontal=unit(flat(sight),fighter.forward);
            float swivel=std::clamp(std::atan2(dot(horizontal,cross(up,fighter.forward)),dot(horizontal,fighter.forward)),-1.05f,1.05f);
            if(pivotThrow(tie.move)) swivel*=1-ramp(2,10,tie.motionAge(tie.age));
            float slope=std::clamp(-std::asin(std::clamp(sight.y,-1.f,1.f)),-.38f,.79f);
            float flinch=sat(1.25f*fighter.recoil);
            float snap=fighter.neckSnap*(1-1.48f*ramp(5,12,fighter.reactionAge));
            Basis tracking=facing(fighter.forward)*yaw(swivel*(1-flinch)+fighter.twist+snap*.35f)*pitch(slope*(1-flinch)-.55f*flinch-.48f*snap);
            Basis gaze=tracking*roll(fighter.lean-.035f*fighter.stats().lead);
            Basis tracked=blendBasis(fighter.interrupted.rotation[Head],gaze,ramp(.1f,3.3f,fighter.reactionAge));
            if(pivotThrow(tie.move)&&index!=tie.owner) {
                float tuck=tie.move==ShoulderThrow?ramp(6,13,tie.motionAge(tie.age)):ramp(10,19,tie.motionAge(tie.age));
                tracked=blendBasis(tracked,fighter.pose.rotation[Chest]*pitch(.38f),tuck);
            }
            fighter.pose.rotation[Head]=fighter.doll.active?blendBasis(fighter.pose.rotation[Head],tracked,ramp(.85f,riseTime,fighter.doll.ground)):tracked;
        }
    }
}

void Fight::updateKneeRelease(int index,Vec kneeStart) {
    Fighter &fighter=player[index];
    int rear=sideStride-fighter.leadSide();
    Vec knee=fighter.pose.at[Knee+rear];
    float &release=fighter.kneeRelease;
    if(fighter.move==ShortKnee&&fighter.phase()==Windup) {
        Vec plant=fighter.feet[rear/sideStride].position;
        float trail=dot(fighter.pos-plant,fighter.forward);
        float lift=strikeMotion(fighter,fighter.stateAge).lift;
        release=ramp(.36f,.55f,trail)*ramp(.16f,.73f,lift);
    } else if((fighter.stun||fighter.doll.active)&&isPunch(last.move)&&last.attacker!=index) {
        if(freeze) release*=1-ramp(0,.14f,length(knee-kneeStart));
        else release=release>.02f?release*.5f:0;
    } else release=0;
    if(release<=0) return;
    const Fighter &other=player[1-index];
    auto zones=targets(other,other.pose);
    for(int part:{1,6,7,8,9}) {
        const Capsule &zone=zones[part];
        float gap=length(knee-closest(knee,zone.from,zone.to))-zone.radius-tipRadius(ShortKnee);
        release=std::min(release,ramp(.01f,.08f,gap));
    }
}

void placeWrist(Pose &pose,const Rig &rig,int side,Vec goal,Vec pole) {
    Vec shoulder=pose.at[Shoulder+side],elbow=pose.at[Elbow+side],wrist=pose.at[Wrist+side];
    pose.at[Elbow+side]=jointIK(shoulder,goal,pole,length(elbow-shoulder),length(wrist-elbow));
    pose.at[Wrist+side]=goal;
    rotateArm(pose,rig,side);
}

void guideArm(Pose &pose,const Rig &rig,int side,Vec target,Vec pole,float weight) {
    int elbow=Elbow+side,wrist=Wrist+side;
    Vec shoulder=pose.at[elbow-1],upper=pose.at[elbow]-shoulder,lower=pose.at[wrist]-pose.at[elbow];
    Vec bend=jointIK(shoulder,target,pole,length(upper),length(lower)+length(rig.handAxis(side)));
    Vec raised=unit(mix(unit(upper),unit(bend-shoulder),weight))*length(upper);
    Vec bent=unit(mix(unit(lower),unit(target-bend),weight))*length(lower);
    pose.at[elbow]=shoulder+raised;
    pose.at[wrist]=pose.at[elbow]+bent;
    rotateArm(pose,rig,side);
    Basis swing=align(lower,bent);
    pose.rotation[wrist]=swing*pose.rotation[wrist];
    pose.knuckles[side?1:0]=swing*pose.knuckles[side?1:0];
}
void Fight::guideClinchHand(int index,float age) {
    Fighter &fighter=player[index];
    const Fighter &other=player[1-index];
    Pose &pose=fighter.pose;
    int lead=fighter.leadSide(),opposite=sideStride-lead;
    fighter.freeClinchElbow=pose.at[Elbow+lead];
    fighter.freeClinchWrist=pose.at[Wrist+lead];
    float release=fighter.start(ShortKnee)+2;
    float hold=ramp(0,4,age)*(1-ramp(release,release+9,age));
    hold*=1-ramp(.69f,.92f,separation());
    if(hold<=0) return;
    const Rig &rig=rigs[fighter.id];
    Vec outward=cross(up,fighter.forward)*fighter.stats().lead;
    Vec shoulder=other.pose.at[Shoulder+opposite];
    float flare=dot(other.pose.at[Elbow+opposite]-shoulder,outward);
    float clearance=std::max(length(rig.handAxis(lead))+.057f,flare+.105f);
    float draw=mix(.135f,.075f,ramp(2,6,age))+.105f*ramp(release,release+4,age);
    Vec target=shoulder+outward*clearance-fighter.forward*draw;
    target.y=std::max({target.y,other.pose.at[Chest].y+.081f,pose.at[Shoulder+lead].y-.235f});
    Vec pole=outward*.17f-up-fighter.forward*.30f;
    guideArm(pose,rig,lead,target,pole,hold);
    int wrist=Wrist+lead,hand=lead?1:0;
    Basis rest=jointFrame(rig.handAxis(lead),rig.palm[hand]);
    Basis grip=jointFrame(pose.at[wrist]-pose.at[wrist-1],-outward-fighter.forward*.36f);
    pose.rotation[wrist]=blendBasis(pose.rotation[wrist],grip*rest.inverse(),hold);
    pose.knuckles[hand]=pose.rotation[wrist]*rig.handAxis(lead);
}
static Vec kneeClearance(const Fighter &source,const Rig &rig,const Pose &pose,int hand) {
    int knee=Knee+sideStride-source.leadSide();
    Vec bend=source.pose.at[knee],wrist=pose.at[Wrist+hand*sideStride];
    if(length2(wrist-bend)>sq(.80f)) return {};
    HandShape fingers=handShape(rig,pose,hand);
    float scale=source.stats().height/1.8f;
    Vec shift;
    for(int bone:{knee-1,knee+1}) {
        Vec end=source.pose.at[bone];
        if(length2(wrist-closest(wrist,bend,end))>sq(.35f)) continue;
        auto separate=[&](Vec point,float radius) {
            Vec axis=closest(point,bend,end);
            float taper=ramp(0,.15f,length(axis-bend));
            float width=(.116f+(bone<knee?.03f:-.039f)*taper)*scale;
            Vec delta=point-axis;
            float depth=width+radius-length(delta);
            if(depth>0&&sq(depth)>length2(shift)) shift=unit(delta,up)*depth;
        };
        separate(wrist,.046f);
        for(const auto &part:fingers) {
            separate(part.from,part.radius);
            separate(part.to,part.radius);
        }
    }
    return shift;
}
void Fight::clearKneeHands(int index,const Pose &previous) {
    const Fighter &source=player[index];
    Fighter &target=player[1-index];
    if(target.doll.active||target.move!=Idle||(target.guarding&&target.duck<=.5f&&!source.connected)) return;
    const Rig &rig=rigs[target.id];
    Pose &pose=target.pose;
    for(int hand:{0,1}) {
        int side=hand*sideStride,wrist=Wrist+side,elbow=wrist-1,shoulder=wrist-2;
        Vec root=pose.at[shoulder];
        auto guide=[&](Vec goal) {
            Vec forearm=pose.at[wrist]-pose.at[elbow];
            Vec hinge=jointIK(root,goal,pose.at[elbow]-root,rig.span(shoulder,elbow),rig.span(elbow,wrist));
            pose.at[elbow]=followHinge(root,goal,hinge,previous.at[elbow],.034f);
            pose.at[wrist]=goal;
            rotateArm(pose,rig,side);
            pose.rotation[wrist]=align(forearm,goal-pose.at[elbow])*pose.rotation[wrist];
            pose.knuckles[hand]=pose.rotation[wrist]*rig.handAxis(side);
        };
        constexpr float step=stepTime*6.5f;
        Vec prior=previous.at[wrist],travel=pose.at[wrist]-prior;
        if(length2(travel)>sq(step)) guide(prior+limit(travel,step));
        for(int pass=0;pass<3;pass++) {
            Vec shift=kneeClearance(source,rig,pose,hand);
            if(length2(shift)<1.e-8f) break;
            guide(pose.at[wrist]+shift);
        }
        if(target.guarding&&target.duck>.5f&&target.duck<1&&!source.connected) limitWrist(pose,previous,rig,side);
    }
}
void limitWrist(Pose &pose,const Pose &previous,const Rig &rig,int side) {
    int wrist=Wrist+side,hand=side?1:0;
    Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
    Basis elbow=pose.rotation[Elbow+side]*rest;
    Basis target=pose.rotation[wrist]*rest,prior=previous.rotation[wrist]*rest;
    Vec axis=target.x,neutral=align(elbow.x,axis)*elbow.y;
    Vec carried=align(prior.x,axis)*prior.y;
    auto turn=[&](Vec from,Vec to){return std::atan2(dot(axis,cross(from,to)),dot(from,to));};
    float angle=turn(neutral,carried)+std::clamp(turn(carried,target.y),-.095f,.095f);
    Vec palm=turnAround(axis,std::clamp(angle,-2.31f,2.31f))*neutral;
    pose.rotation[wrist]=jointFrame(axis,palm)*rest.inverse();
    pose.knuckles[hand]=pose.rotation[wrist]*rig.handAxis(side);
}
void Fight::shoulderGrip(const Pose (&previous)[2],float age) {
    const Fighter &owner=player[tie.owner],&other=player[1-tie.owner];
    int lead=owner.leadSide(),rear=sideStride-lead,caught=other.leadSide();
    const Pose &base=owner.pose,&receiver=other.pose;
    Basis chest=base.rotation[Chest];
    float engage=ramp(0,4,age),draw=ramp(9,20,age);
    Vec out=-chest.x*owner.stats().lead;
    auto place=[&](int index,int side,Vec target,Vec pole,float extra,Vec palm) {
        Fighter &fighter=player[index];
        Pose &pose=fighter.pose;
        const Rig &rig=rigs[fighter.id];
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side,hand=side?1:0;
        Vec socket=pose.at[shoulder];
        float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist);
        float reach=lower+extra;
        float minimum=std::sqrt(sq(upper)+sq(reach)-1.73205f*upper*reach);
        Vec start=pose.at[wrist]+unit(pose.at[wrist]-pose.at[elbow])*extra;
        target=mix(start,target,engage);
        target=socket+unit(target-socket)*std::max(minimum,length(target-socket));
        target=softenReach(socket,target,upper+reach,.038f);
        Vec bend=jointIK(socket,target,mix(unit(pose.at[elbow]-socket),pole,engage),upper,reach);
        pose.at[elbow]=followHinge(socket,target,bend,previous[index].at[elbow],.019f);
        Vec direction=unit(target-pose.at[elbow]);
        pose.at[wrist]=pose.at[elbow]+direction*lower;
        rotateArm(pose,rig,side);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
        Basis prior=previous[index].rotation[wrist]*rest;
        Vec carried=align(prior.x,direction)*prior.y;
        Vec radial=jointFrame(direction,palm).y;
        float roll=std::atan2(dot(direction,cross(carried,radial)),dot(carried,radial));
        pose.rotation[wrist]=jointFrame(direction,turnAround(direction,std::clamp(roll,-.056f,.056f))*carried)*rest.inverse();
        limitWrist(pose,previous[index],rig,side);
        pose.grip[hand]=mix(pose.grip[hand],index==tie.owner?.67f:.32f,engage);
    };
    Vec wrist=base.at[Chest]+out*.038f+chest.y*(.233f-.30f*draw)+chest.z*(.24f+.13f*draw);
    Vec elbowPath=mix(receiver.rotation[Chest]*Vec{-.92f,-.29f,.61f},out*.75f+chest.y*.43f+chest.z*.22f,ramp(5,11,age));
    place(1-tie.owner,caught,wrist,elbowPath,0,-chest.y);
    Vec forearm=receiver.at[Wrist+caught]-receiver.at[Elbow+caught];
    Vec grip=receiver.at[Wrist+caught]-unit(forearm)*.049f;
    Vec lower=unit(base.at[Shoulder+lead]-grip);
    Vec wrap=unit(lower-unit(forearm)*dot(lower,unit(forearm)),-out);
    place(tie.owner,lead,grip+wrap*.067f,-chest.y-out*.74f,length(rigs[owner.id].handAxis(lead)),-wrap);
    Vec upper=mix(receiver.at[Shoulder+caught],receiver.at[Elbow+caught],.81f);
    Vec humerus=unit(receiver.at[Elbow+caught]-receiver.at[Shoulder+caught]);
    Vec palm=out*.88f+chest.z*.79f-chest.y*.38f;
    Vec brace=upper+unit(palm-humerus*dot(palm,humerus),out)*.093f;
    place(tie.owner,rear,brace,out*.65f-chest.y+chest.z*.45f,length(rigs[owner.id].handAxis(rear)),upper-brace);
}
struct TripEntry {
    Vec target,pole;
    float weight=0;
};
static TripEntry tripEntry(const Fight &fight,int index,int side,float fraction,float extend) {
    const Fighter &fighter=fight.player[index],&other=fight.player[1-index];
    bool reaching=fighter.move==Trip,owner=reaching||fight.tie.owner==index;
    bool high=(side==fighter.leadSide())==owner;
    Vec forward=fighter.forward,outward=cross(up,forward)*(side?-1.f:1.f);
    int opposite=sideStride-side;
    float over=0,clearance=0;
    if(high&&owner) {
        const Pose &guard=reaching?other.pose:other.interrupted;
        Vec arm=guard.fist(opposite)-guard.at[Shoulder+opposite];
        float flare=dot(arm,outward);
        over=other.fromClinch?1.f:ramp(.084f,.18f,flare);
        if(reaching&&other.move!=Trip) clearance=ramp(0,.09f,flare)*ramp(.19f,.30f,-dot(arm,forward))*(1-over);
    }
    Vec target=high?other.pose.at[Shoulder+opposite]+outward*(.074f-.105f*over)-forward*.055f+up*(.02f+.094f*over)
        :other.pose.at[Chest]+other.pose.rotation[Chest].z*.061f-forward*.144f+outward*.079f-up*.132f;
    target+=(outward*.094f-forward*.15f)*clearance;
    float weight=1;
    if(reaching) {
        Vec arc=outward*(high?.107f*(1-over):-.047f)-forward*.068f;
        target+=arc*(2*(1-extend));
        weight=1-ramp(.78f,1.04f,fight.separation());
        if(other.move==Trip) {
            float behind=fighter.start(Trip)-fighter.stateAge-(other.start(Trip)-other.stateAge);
            weight*=1-ramp(0,2,behind)*ramp(0,4,other.stateAge+fraction);
        }
    } else if(high&&!owner) {
        Vec start=fighter.interrupted.fist(side)-fighter.interrupted.at[Shoulder+side];
        weight=ramp(-.14f,-.08f,dot(start,outward));
    }
    Vec pole=outward*(high?1.17f:.17f)-up*(high?.68f:1.f)-forward*.30f;
    pole+=up*(1.61f*over*(1-ramp(3,7,fight.tie.age-1+fraction)));
    return {target,pole,weight};
}
static void clinchEntry(Pose &pose,const Rig &rig,const Fighter &fighter,const Fighter &other) {
    Vec sternum=other.pose.at[Chest]+other.pose.rotation[Chest].z*.075f;
    for(int side:{0,sideStride}) {
        int opposite=sideStride-side;
        Vec hand=pose.fist(side);
        Vec guard=closest(hand,other.pose.at[Elbow+opposite],other.pose.fist(opposite));
        float weight=fighter.clinchReach*(1-ramp(.125f,.36f,length(hand-guard)));
        if(weight<=0) continue;
        Vec outward=cross(up,fighter.forward)*(side?-1.f:1.f);
        float outside=dot(hand-guard,outward);
        float over=side==fighter.leadSide()?1.f:other.duck;
        float shift=mix(std::clamp(-.105f-outside,-.116f,0.f),std::clamp(.114f-outside,0.f,.13f),over);
        float draw=mix(.055f,.012f,over);
        if(side==fighter.leadSide()&&other.move==Round) {
            float age=fighter.doll.active?fighter.doll.timer*ticksPerSecond:fighter.stun?fighter.reactionAge:0;
            float retract=ramp(0,2.7f,age);
            float depth=std::clamp(.16f+dot(hand-guard,fighter.forward),0.f,.24f);
            draw+=depth*(1-sq(fighter.clinchReach)*(1-retract));
            shift=(shift+.18f*depth*retract)*(1-ramp(.5f+4*depth,3.8f,age));
        }
        Vec target=hand+outward*shift-fighter.forward*draw;
        Vec surface=closest(target,other.pose.at[Waist],sternum+up*.047f);
        target-=fighter.forward*std::max(0.f,mix(.147f,.184f,over)-length(target-surface));
        Vec shoulder=pose.at[Shoulder+side],upper=pose.at[Elbow+side]-shoulder;
        Vec pole=align(hand-shoulder,target-shoulder)*upper+(outward*.36f-up-fighter.forward*.30f)*.055f;
        guideArm(pose,rig,side,target,pole,weight);
    }
}
static const Pose &releasePose(const Fighter &fighter) {
    return fighter.doll.active?fighter.doll.start:fighter.interrupted;
}
static void clinchGrip(Pose &pose,const Fight &fight,int index) {
    const Fighter &fighter=fight.player[index],&other=fight.player[1-index];
    const Rig &rig=fight.rigs[fighter.id];
    bool owner=index==fight.last.attacker,trip=fight.tie.move==Trip||fight.last.move==Trip;
    float weight=ramp(trip?0:3,Tie::escapeFrames,fight.gripAge);
    if(weight<=0) return;
    float scale=other.stats().height/1.8f;
    for(int side:{0,sideStride}) {
        bool lead=side==fighter.leadSide(),high=lead==owner;
        if(!trip&&!owner&&lead) continue;
        float hand=side?-1.f:1.f;
        Vec outward=cross(up,fighter.forward)*hand;
        Vec target;
        if(trip) {
            Vec anchor={-hand*(high?.164f:.177f),high?.091f:-.07f,high?.144f:.154f};
            bool released=fight.tie.move!=Trip;
            const Pose &contact=released?releasePose(other):other.pose;
            target=contact.at[Chest]+contact.rotation[Chest]*(anchor*scale);
            if(released) {
                target+=pose.fist(side)-releasePose(fighter).fist(side);
                if(high&&!other.doll.active) target+=outward*(.35f*(1-weight));
            }
            float span=rig.span(Shoulder+side,Elbow+side)+rig.span(Elbow+side,Wrist+side)+length(rig.handAxis(side));
            target=softenReach(pose.at[Shoulder+side],target,span,.055f);
        } else {
            Vec offset={hand*(lead?.022f:.06f),high?.007f:-.012f,lead?-.016f:high?.024f:.045f};
            target=pose.fist(side)+other.pose.rotation[Chest]*(offset*scale);
        }
        Vec pole=outward*(high?1.17f:.17f)-up*(high?.68f:1.f)-fighter.forward*.30f;
        guideArm(pose,rig,side,target,pole,weight);
    }
}

void Fight::updateTripTurn(int index) {
    Fighter &fighter=player[index];
    const Fighter &other=player[1-index];
    int recovery=fighter.stateAge-fighter.start(Push)-moves[Push].active;
    int recoveryAtGrab=recovery+other.start(Trip)-other.stateAge;
    bool withdrawing=other.move==Trip&&other.phase()!=Return&&fighter.move==Push&&!fighter.connected
        &&recovery>1&&recoveryAtGrab<8;
    float target=0;
    if(withdrawing||tie.move==Trip) {
        int ankle=Ankle+sideStride-fighter.leadSide();
        Vec offset=fighter.pose.at[ankle]-other.pos;
        float across=fighter.stats().lead*dot(offset,cross(up,fighter.forward));
        float lane=ramp(.01f,.17f,across)*(1-ramp(.28f,.36f,across));
        target=.42f*lane*ramp(.50f,.86f,offset.y)*(1-ramp(.8f,1.f,separation()));
        Vec shin=fighter.pose.at[ankle]-fighter.pose.at[ankle-1];
        if(!withdrawing||dot(shin,fighter.forward)<.18f) target=std::min(target,fighter.tripTurn);
    }
    fighter.tripTurn+=std::clamp(target-fighter.tripTurn,-.045f/slices,.08f/slices);
}
static void tuckTripLeg(Pose &pose,const Fighter &fighter,const Fighter &other) {
    int rear=sideStride-fighter.leadSide(),hip=Hip+rear,knee=Knee+rear,ankle=Ankle+rear;
    Vec thigh=pose.at[knee]-pose.at[hip],shin=pose.at[ankle]-pose.at[knee];
    float sign=fighter.stats().lead;
    Vec lateral=cross(up,fighter.forward);
    float crowd=1-ramp(.10f,.32f,length(pose.at[knee]-pose.at[Elbow+rear]));
    float inward=1-.4f*ramp(-.16f,.18f,dot(pose.at[ankle]-other.pos,fighter.forward));
    Vec lift=lateral*(crowd*1.45f-.4f)-(up*inward+fighter.forward*.1f)*sign;
    Basis swing=turnAround(unit(lift),fighter.tripTurn*length(lift));
    Vec axis=unit(up-fighter.forward+lateral*(sign*.5f));
    Basis tuck=turnAround(axis,sign*fighter.tripTurn*2.35f);
    pose.at[knee]=pose.at[hip]+swing*thigh;
    pose.at[ankle]=pose.at[knee]+tuck*shin;
    pose.rotation[hip]=swing*pose.rotation[hip];
    for(int bone:{knee,ankle}) pose.rotation[bone]=tuck*pose.rotation[bone];
}

void Fight::turnLift(float age) {
    const Fighter &owner=player[tie.owner];
    Fighter &other=player[1-tie.owner];
    float load=ramp(10,18,age)*(1-ramp(18,Tie::holdFrames+9,age));
    if(load<=0) return;
    Vec separation=other.pose.at[Root]-owner.pose.at[Root];
    float rise=.125f+(owner.stats().height-other.stats().height)*.42f;
    float draw=std::clamp(length(flat(separation))-.315f,0.f,.172f*load);
    Vec lift=up*(rise*load)-unit(flat(separation))*draw;
    for(Vec &point:other.pose.at) point+=lift;
    int side=sideStride-owner.leadSide();
    Pose &pose=other.pose;
    Vec shoulder=pose.at[Shoulder+side],hand=pose.fist(side);
    Vec target=hand-lift;
    const Rig &rig=rigs[other.id];
    target=elbowRoom(shoulder,target,rig.span(Shoulder+side,Elbow+side),
        rig.span(Elbow+side,Wrist+side)+length(rig.handAxis(side)),other.forward);
    Vec pole=align(hand-shoulder,target-shoulder)*(pose.at[Elbow+side]-shoulder);
    guideArm(pose,rig,side,target,pole,ramp(0,.35f,load));
}

void Fight::guideTripLeg(int index,float fraction) {
    Fighter &fighter=player[index];
    Pose &result=fighter.pose;
    if(player[1-index].move==Trip||fighter.tripTurn>0) updateTripTurn(index);
    if(fighter.tripTurn>0) tuckTripLeg(result,fighter,player[1-index]);
    if(fighter.tripFoldTicks>0&&fighter.tripFoldTicks<Fighter::tripFoldFrames) {
        int ankle=Ankle+sideStride-fighter.leadSide(),knee=ankle-1;
        Vec shin=result.at[ankle]-result.at[knee];
        float age=Fighter::tripFoldFrames-fighter.tripFoldTicks-1+fraction;
        bool deep=fighter.tripFoldDepth<=.04f;
        float fold=ramp(0,3,age)*(1-ramp(deep?4.5f:3.f,Fighter::tripFoldFrames,age));
        float room=ramp(-.33f,-.07f,dot(shin,fighter.forward));
        Vec lateral=cross(up,fighter.forward);
        float sign=fighter.stats().lead;
        float across=sign*dot(result.at[ankle]-player[1-index].pos,lateral);
        float lane=ramp(0,.16f,across);
        float steer=.75f*lane,angle=.44f;
        if(deep) {
            float outside=ramp(.14f,.17f,fighter.tripFoldAcross);
            float flare=tie.move==Trip?.32f:.57f;
            steer=mix(.5f*lane,-flare*(1-ramp(1,4,age)),outside);
            angle=mix(.51f,.42f,outside);
        }
        Vec axis=lateral-(fighter.forward+up)*(sign*steer);
        Vec thigh=unit(result.at[knee]-result.at[knee-1]);
        float flex=std::acos(std::clamp(dot(thigh,unit(shin)),-1.f,1.f));
        float allowance=std::max(0.f,150.f*pi/180-flex);
        Basis bend=turnAround(unit(axis),std::min(allowance,angle*fold*room));
        result.at[ankle]=result.at[knee]+bend*shin;
        for(int bone:{knee,ankle}) result.rotation[bone]=bend*result.rotation[bone];
    }
}

Pose Fight::displayPose(int index) const {
    const Fighter &fighter=player[index];
    Pose result=fighter.pose;
    if(fighter.clinchReach>0) clinchEntry(result,rigs[fighter.id],fighter,player[1-index]);
    if(gripAge>0&&(last.move==Clinch||last.move==Trip)) clinchGrip(result,*this,index);
    if(fighter.kneeRelease>0) {
        int rear=sideStride-fighter.leadSide();
        Vec hip=result.at[Hip+rear];
        Basis swing=turnAround(cross(fighter.forward,up),.125f*fighter.kneeRelease);
        for(int bone:{Knee+rear,Ankle+rear}) result.at[bone]=hip+swing*(result.at[bone]-hip);
        for(int bone:{Hip+rear,Knee+rear}) result.rotation[bone]=swing*result.rotation[bone];
        return result;
    }
    if(fighter.move!=Round||length2(fighter.shinCarry)==0) return result;
    int release=fighter.stateAge-fighter.start(Round);
    if(release>=5) return result;
    int rear=sideStride-fighter.leadSide(),ankle=Ankle+rear,knee=Knee+rear;
    Vec shin=result.at[ankle]-result.at[knee];
    Basis carry=align(shin,shin+fighter.shinCarry*(1-ramp(1,5,release)));
    result.at[ankle]=result.at[knee]+carry*shin;
    result.rotation[knee]=carry*result.rotation[knee];
    result.rotation[ankle]=carry*result.rotation[ankle];
    if(release<=1) {
        Pose driven=animate(index,0);
        Vec shift=result.at[Shoulder+rear]-driven.at[Shoulder+rear];
        for(int joint:{Shoulder+rear,Elbow+rear,Wrist+rear}) {
            result.at[joint]=driven.at[joint]+shift;
            result.rotation[joint]=driven.rotation[joint];
        }
        result.knuckles[rear?1:0]=driven.knuckles[rear?1:0];
    }
    return result;
}

static void unwindPush(const Fighter &fighter,int knee,Vec restThigh,Vec restShin,Vec hip,Vec &pole,Vec &foot,Basis &shoe) {
    const auto &start=fighter.interrupted.at;
    float side=knee==Knee?1.f:-1.f;
    Vec forward=fighter.forward,outward=cross(up,forward)*side;
    Vec tucked=start[knee+1]-start[knee-1];
    float reach=dot(tucked,forward),lane=dot(tucked,outward);
    float fold=ramp(-.23f,0.f,tucked.y)*(1-ramp(.08f,.21f,reach));
    if(fold==0) return;
    float age=fighter.reactionAge,release=ramp(0,16,age);
    Vec thigh=start[knee]-start[knee-1],shin=start[knee+1]-start[knee];
    Vec arc=(forward*.78f+outward*.48f)*(release*(1-release));
    Vec upper=unit(mix(thigh,restThigh,release)+arc);
    Vec from=align(thigh,forward)*unit(shin),to=align(restThigh,forward)*unit(restShin);
    auto swivel=[&](Vec direction){return std::atan2(dot(direction,outward),-direction.y);};
    auto flexion=[&](Vec direction){return std::acos(std::clamp(dot(direction,forward),-1.f,1.f));};
    float startTurn=swivel(from);
    if(startTurn<-.85f*pi) startTurn+=2*pi;
    float phase=sat(age/12);
    float endTurn=swivel(to);
    float trapped=ramp(-.14f,.04f,tucked.y)*(1-ramp(.06f,.19f,lane));
    float arcLength=length(cross(unit(thigh),shin))*std::abs(startTurn-endTurn);
    float high=ramp(.21f,.29f,tucked.y);
    float extended=high*ramp(.07f,.14f,reach)*ramp(-.15f,-.07f,lane)*(1-ramp(0,7,age));
    float clearance=trapped*(1-extended)*(1-ramp(.76f,1.12f,arcLength));
    float advance=1.80f/std::max(.54f,arcLength)-1;
    float early=phase+advance*phase*sq(1-phase);
    float progress=mix(phase,ease(phase),.52f);
    float turn=mix(startTurn,endTurn,mix(progress,early,clearance));
    float swivelPhase=sat(age/3);
    float freeToe=(1-high)*ramp(-.12f,-.05f,reach);
    float turnOut=mix(ease(swivelPhase),swivelPhase*(1.25f-.25f*swivelPhase),freeToe);
    float untuck=fold*clearance*turnOut*(1-ramp(3,9,age));
    if(untuck>0) shoe=yaw(side*.62f*untuck)*shoe;
    float bend=mix(flexion(from),2.55f,ramp(0,5,age));
    bend=mix(bend,flexion(to),ramp(5,16,age));
    Vec radial=outward*std::sin(turn)-up*std::cos(turn);
    Vec lower=align(forward,upper)*(forward*std::cos(bend)+radial*std::sin(bend));
    Vec raised=upper*length(restThigh);
    pole=mix(pole,raised,fold);
    foot=mix(foot,hip+raised+lower*length(restShin),fold);
}

static float clinchLandingTicks(const Fighter &fighter,const Rig &rig,int rear) {
    int foot=rear/sideStride,ankle=Ankle+rear;
    const FootPlant &plant=fighter.feet[foot];
    if(!plant.grounded()) return 0;
    const Pose &start=fighter.interrupted;
    float clearance=start.at[ankle].y-soleHeight(start.rotation[ankle],rig,foot);
    if(clearance<=.01f||clearance>.085f) return 0;
    float distance=length(flat(plant.position-start.at[ankle]));
    return distance>.15f?distance/.075f:0;
}

Pose Fight::animate(int index,float fraction) const {
    const Fighter &fighter=player[index],&other=player[1-index];
    const Athlete &stats=fighter.stats();
    const Rig &rig=rigs[fighter.id];
    if (fighter.doll.active && (fighter.vitality<=0 || fighter.doll.ground<.19f)) return fallenPose(fighter,rig);
    Pose pose;
    Joints &joint=pose.at;
    auto &rotation=pose.rotation;
    const Joints &bind=rig.bind;
    float scale=stats.height/1.8f, sign=stats.lead;
    Basis frameBase=facing(fighter.forward);
    Vec lateral=frameBase.x, forward=fighter.forward;
    float time=(frame+fraction)/ticksPerSecond;
    float cycle=fighter.breathPhase;
    float breath=(std::sin(cycle)+.16f*std::sin(2*cycle))*(1+.48f*fighter.body.adrenaline);
    float cadence=time*(fighter.id?3.13f:4.38f)+fighter.id*1.36f;
    float sway=.68f*std::sin(cadence)+.32f*std::sin(cadence*.59f+1.3f);
    Move action=fighter.move;
    float age=fighter.stateAge+fraction;
    bool punching=isPunch(action), kicking=isKick(action);
    bool throwing=action>=Trip;
    StrikeMotion motion=strikeMotion(fighter,age);
    if(kicking&&!fighter.connected) {
        const FootPlant &plant=fighter.feet[fighter.leadSide()/sideStride];
        if(!plant.grounded()) motion.lift=0;
    }
    bool downward=action==Chop&&fighter.lowAngle>0;
    float supportLoad=downward?ramp(.5f,10.f,age)*(1-ramp(fighter.duration(action)-17.f,fighter.duration(action)-3.f,age)):motion.lift;
    float wind=motion.load,extend=kicking?motion.turn:motion.reach,coil=motion.turn;
    float transfer=motion.shift,returning=motion.recoil;
    constexpr float stanceTurn=-.455f,jabTurn=-.70f;
    float jammedJab=0;
    if(action==Lead&&fighter.connected&&lastContact.result==Blocked) {
        float depth=dot(fighter.contactPoint-fighter.pos,forward)/scale;
        jammedJab=1-ramp(.32f,.60f,depth);
        const Basis &chest=fighter.pose.rotation[Chest];
        float prior=sign*std::atan2(-dot(chest.x,forward),dot(chest.z,forward));
        float unwound=(prior+stepTime*8.f-stanceTurn)/jabTurn;
        coil=std::min(coil,std::max(unwound,coil*(1-.55f*jammedJab)));
    }
    float jammedFinisher=fighter.punches.route==OneTwoOne?jammedJab:0.f;
    bool tied=tie.owner!=-1, owner=tie.owner==index;
    bool released=!tied&&last.move>=Trip&&last.attacker==index&&other.doll.active&&fighter.stun;
    bool turnRecovery=released&&other.doll.thrownBy==Turn;
    float heldAge=tie.motionAge(tie.age-1+fraction);
    float clinch=tied?ramp(0,5,heldAge):0;
    int rear=sideStride-fighter.leadSide();
    float counterSweep=0;
    bool landingKick=tie.move==Trip&&!owner&&fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.001f;
    if(tie.move==Turn&&!owner) landingKick=fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.10f;
    bool receivingHold=(tie.move==Clinch||tie.move==Trip)&&!owner;
    bool breakingHold=fighter.stun&&last.result==Broken&&(last.move==Clinch||last.move==Trip)&&last.attacker!=index;
    if((receivingHold||breakingHold)&&fighter.reactionAge<Tie::escapeFrames) {
        Vec reach=fighter.interrupted.fist(rear)-fighter.interrupted.at[Shoulder+rear];
        counterSweep=ramp(.16f,.29f,-sign*dot(reach,lateral));
    }
    float heave=tied&&tie.move!=Clinch?ramp(9,21,heldAge):0;
    float load=tied?ramp(2,10,heldAge)*(1-heave):0;
    float block=fighter.block, duck=mix(fighter.duck,ease(fighter.duck),.42f);
    float resting=(1-coil)*(1-clinch)*(1-fighter.recoil)*(1-duck);
    float ready=resting*(1-.8f*block)*(1-motion.lift);
    auto swing=[&](int side) {
        const FootPlant &foot=fighter.feet[side/sideStride];
        return foot.walking&&!foot.grounded()?sq(std::sin(pi*foot.phase))*ramp(.006f,.036f,foot.rise):0.f;
    };
    float loadLead=(swing(rear)-swing(fighter.leadSide()))*ready;
    float advance=dot(fighter.velocity,forward);
    float travel=ramp(.05f,1.32f,length(fighter.velocity))*ready;
    sway*=1-.8f*travel;
    float pressure=1-ramp(.78f,1.98f,length(other.pos-fighter.pos));
    float close=(1-ramp(.61f,1.02f,length(other.pos-fighter.pos)))*(1-clinch);
    float shift=resting*(sway*(fighter.id?.022f:.029f)-.011f*pressure)-.024f*wind;
    float inhale=breath*(1-.72f*coil)-coil*.5f;
    pose.expansion=inhale;
    float attackTurn=(action==Hook?-.49f:action==Lead?jabTurn:isCross(action)?1.17f:linearKick(action)?.41f:kicking?.93f:throwing?.52f:0);
    float twist=sign*(stanceTurn+.12f*block+attackTurn*coil-(isCross(action)?.10f:.035f)*wind+.038f*sway+(fighter.id?.068f:-.064f)*resting)+fighter.twist;
    twist+=sign*((fighter.id?-.06f:-.185f)*ready-.041f*loadLead);
    float shortJab=action==Lead?1-ramp(.75f,1.04f,fighter.moveRange):0.f;
    twist-=sign*jabTurn*.64f*coil*shortJab;
    float bodyCrowding=0;
    if(action==BodyCross&&fighter.connected) {
        float depth=length(flat(fighter.contactPoint-fighter.pos))/scale;
        bodyCrowding=1-ramp(.34f,.46f,depth);
    }
    float jammedCross=0;
    bool blockedCross=action==Drive&&fighter.connected&&lastContact.result==Blocked;
    if(bodyCrowding>0||blockedCross) {
        Vec center=fighter.pos+up*bind[Chest].y;
        float compression=blockedCross?1-ramp(.30f,.39f,length(fighter.contactPoint-center)/scale):bodyCrowding;
        jammedCross=compression*(1-ramp(4,13,age-fighter.contactAge));
        const Basis &chest=fighter.pose.rotation[Chest];
        float prior=std::atan2(-dot(chest.x,forward),dot(chest.z,forward));
        float advance=sign*(twist-prior);
        float unwind=std::clamp(.45f*jammedCross*coil*attackTurn,advance-stepTime*2.f,advance+stepTime*5.f);
        unwind=std::clamp(unwind,0.f,coil*attackTurn);
        twist-=sign*unwind;
        coil-=unwind/attackTurn;
    }
    float dip=.018f+.30f*duck+.029f*wind+.082f*fighter.stumble+.042f*block+.11f*load;
    float tilt=.195f+.34f*duck+.06f*block+.021f*sway-.33f*fighter.recoil+.34f*fighter.stumble-.085f*close;
    if(fighter.body.visionLost()) tilt+=.31f*ramp(0,14,finishAge);
    if (punching) tilt+=(isCross(action)?.095f:.045f-.14f*shortJab)*coil;
    if(action==Lead) tilt+=.085f*ramp(.98f,1.38f,fighter.moveRange)*transfer;
    if(action==BodyCross) {
        float level=ramp(0,10,age)*(1-ramp(fighter.start(action)+2,fighter.duration(action)-4,age));
        dip+=.166f*level;
        tilt+=.155f*level*(1-close);
    }
    if (kicking) tilt-=(action==Round?.53f:.29f)*coil;
    if(action==Chop) dip+=.063f*fighter.lowAngle*motion.turn;
    if (tied) {
        twist=mix(twist,sign*(owner?.15f:-.1f),clinch);
        if(tie.move==Clinch) {
            tilt+=(owner?.035f:.085f)*clinch;
            dip-=.067f*load;
        } else if(tie.move==FootSweep) {
            tilt+=owner?.16f*heave:-.81f*heave;
            twist+=(owner?-.51f:.34f)*heave;
            dip+=owner?.085f*heave:.11f*heave+.18f*sq(sat((heldAge-9)/12));
        } else if(tie.move==ShoulderThrow) {
            float cast=ramp(10,21,heldAge),carry=ramp(10,16,heldAge);
            float descent=std::max(0.f,heldAge-17)*tie.duration()/(Tie::holdFrames*ticksPerSecond);
            tilt+=owner?.16f*load+1.10f*cast:.40f*ramp(3,12,heldAge)+.85f*cast;
            dip+=owner?.047f*load+.089f*cast:-.11f*load-.195f*carry+.5f*gravity*sq(descent)/scale;
            twist+=owner?.32f*std::sin(pi*cast):pi*ramp(14,21,heldAge);
        } else if(tie.move==Trip) {
            tilt+=owner?.19f*heave:-.12f*clinch-.70f*heave;
            dip+=owner?.108f*heave:.11f*heave+.13f*sq(sat((heldAge-9)/12));
        } else {
            tilt+=owner?.57f*heave:-.14f*clinch-1.51f*ramp(6,22,heldAge);
            dip+=owner?.09f*load+.085f*heave:-.094f*heave+.213f*ramp(13,22,heldAge);
        }
    }
    float limp=fighter.limp*(1-clinch)*(1-motion.lift);
    float carry=fighter.weightShift*(1-clinch)*(1-motion.lift);
    float protect=.77f*limp+.59f*carry;
    float loaded=limp*carry;
    dip+=.030f*std::abs(limp)-.043f*loaded;
    tilt+=.075f*std::abs(limp)-.054f*loaded;
    dip+=(fighter.id?.024f:.014f)*ready+.014f*travel;
    tilt+=(fighter.id?.04f:-.056f)*ready+.042f*advance*ready;
    tilt+=fighter.body.felt()*.089f+fighter.body.peak(Ribs,Pelvis)*.105f;
    float bob=.004f*inhale+.006f*std::abs(loadLead)-resting*(.004f*std::sin(cadence*1.76f)+.004f*pressure);
    float rootY=bind[Root].y+scale*(-.055f+bob-dip+.045f*float(kicking)*extend);
    Vec root=fighter.pos+up*rootY+forward*(scale*(shift-.09f*duck+.012f*transfer-.037f*fighter.recoil-.039f*close));
    root-=forward*(fighter.swayBack*ramp(1,5,fighter.reactionAge));
    root+=lateral*(.005f*inhale+sign*(kicking?.125f*supportLoad:.029f*transfer)+resting*.015f*std::sin(.77f*cadence));
    Vec stance=flat(fighter.feet[0].position-fighter.feet[1].position);
    root-=limit(stance,.63f)*(.141f*protect);
    root+=(forward*.008f+lateral*(sign*.010f))*(scale*loadLead);
    if(kicking) root+=forward*(.123f*supportLoad);
    float hips=sign*(-.31f+(kicking?1.58f*motion.pelvis:attackTurn*.48f*transfer)-.095f*wind);
    hips+=sign*((fighter.id?.052f:-.221f)*ready+.064f*loadLead);
    if(action==Hook) hips+=sign*.16f*wind*(1-ramp(.55f,.90f,age/fighter.start(action)));
    rotation[Root]=frameBase*yaw(hips)*roll(.108f*protect-sign*motion.pelvis*(action==Round?.25f:.11f));
    bool carried=tie.move==ShoulderThrow&&!owner;
    if(carried) {
        frameBase=facing(tie.heading[index]);
        rotation[Root]=frameBase*pitch(.79f*tilt*ramp(6,18,heldAge))*yaw(hips*(1-heave)+pi*ramp(14,21,heldAge));
    }
    Vec planted[2];
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side;
        bool lead=side==fighter.leadSide();
        const FootPlant &support=fighter.feet[foot];
        Basis flatShoe=facing(support.heading);
        float pivot=lead&&kicking?sign*1.42f*motion.pivot:!lead&&isCross(action)?sign*.47f*transfer:0.f;
        if(lead&&action==Hook) pivot=-sign*.38f*motion.pivot;
        float heel=lead?.17f*motion.pivot:(isCross(action)?.26f:action==Lead?.09f:0.f)*transfer;
        if(!lead) heel+=duck*.23f;
        float trail=dot(fighter.pos-support.position,forward)*advance;
        float pushOff=ready*((!lead&&fighter.id?.135f:0.f)+.17f*ramp(.12f,.48f,trail)+.11f*swing(side));
        float tender=std::max(0.f,foot?-limp:limp);
        pushOff=mix(pushOff,.18f*ready,tender);
        Basis plant=flatShoe*yaw(pivot)*pitch(heel);
        rotation[ankle]=plant*pitch(pushOff);
        Vec ball={0,-bind[ankle].y,.149f*scale},toe={0,-.092f*scale,.203f*scale};
        Vec footBase=support.position+up*bind[ankle].y+flatShoe*ball-plant*ball;
        footBase+=plant*toe-rotation[ankle]*toe;
        if(!tied&&(action==Idle||downward)) {
            float flex=(heel+pushOff)*(1-ramp(.015f,.063f,support.position.y));
            if(downward&&!lead) flex*=1-motion.lift;
            pose.forefoot[foot]=flex;
            Vec pivotPoint=ballPivot(fighter.id);
            footBase=support.position+flat(flatShoe*pivotPoint-rotation[ankle]*pivotPoint);
            footBase.y+=soleHeight(rotation[ankle],rig,foot,flex);
        }
        if(lead&&fighter.legCheck>0&&!tied) {
            float check=fighter.legCheck;
            footBase+=(up*.172f+forward*.051f+lateral*(sign*.039f))*(check*scale);
            rotation[ankle]=rotation[ankle]*yaw(sign*.31f*check)*pitch(.295f*check);
        }
        footBase.y=std::max(footBase.y,soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]));
        planted[foot]=footBase;
    }
    if(tied) clinchFeet(*this,index,heldAge,planted,pose);
    bool rearFree=kicking&&(action!=ShortKnee||motion.lift>0||age>fighter.start(action));
    if(!tied) for(int foot:{0,1}) {
        int side=foot*sideStride;
        if(rearFree&&side!=fighter.leadSide()) continue;
        Vec hipOffset=rotation[Root]*(bind[Hip+side]-bind[Root]);
        Vec span=flat(root+hipOffset-planted[foot]);
        float reach=scale*.42f+(planted[foot].y-bind[Ankle+side].y)*.92f;
        Vec correction=limit(span,reach)-span;
        root+=correction;
    }
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side;
        if((rearFree&&side!=fighter.leadSide())||(tie.move==Turn&&!owner)) continue;
        Vec footBase=tie.move==Clinch?fighter.interrupted.at[ankle]:planted[foot];
        Vec hipOffset=rotation[Root]*(bind[Hip+side]-bind[Root]);
        float reach=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,ankle)-.004f;
        float available=std::sqrt(std::max(.05f,sq(reach)-length2(flat(root+hipOffset-footBase))));
        float excess=std::max(0.f,root.y+hipOffset.y-footBase.y-available);
        root.y-=excess*(carried?1-ramp(12.f,16.4f,heldAge):1.f);
    }
    joint[Root]=root;
    rotation[Waist]=frameBase*roll(.074f*protect)*pitch((carried?.69f+.31f*heave:.69f)*tilt)*yaw(mix(hips,twist,carried?.49f+.51f*heave:.49f));
    rotation[Chest]=frameBase*roll(fighter.lean+.118f*protect-.12f*sign*duck+sign*(coil*(kicking?-.21f:.055f)-.027f*loadLead))*pitch(tilt)*yaw(twist);
    joint[Waist]=root+rotation[Waist]*(bind[Waist]-bind[Root]);
    joint[Chest]=joint[Waist]+rotation[Chest]*(bind[Chest]-bind[Waist])+(up*.004f+forward*.005f)*inhale;
    joint[Neck]=joint[Chest]+rotation[Chest]*(bind[Neck]-bind[Chest]);
    float snap=fighter.neckSnap*(1-1.72f*ramp(4,11,fighter.reactionAge));
    rotation[Neck]=frameBase*pitch(.32f+.28f*duck-.38f*fighter.recoil-.84f*snap)*yaw(.31f*twist+.4f*snap);
    if(pivotThrow(tie.move)&&!owner) rotation[Neck]=blendBasis(rotation[Neck],rotation[Chest]*pitch(.22f),heave);
    joint[Head]=joint[Neck]+rotation[Neck]*(bind[Head]-bind[Neck]);
    rotation[Head]=frameBase*roll(fighter.lean*1.4f)*yaw(.16f*twist+fighter.twist)*pitch(.085f+.09f*block+.24f*duck-.72f*fighter.recoil+(stats.height-other.stats().height)*.52f);
    for (int side : {0,sideStride}) {
        float hand=side==0?1.f:-1.f;
        bool lead=hand==sign;
        float leadSign=lead?1.f:-1.f;
        int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        joint[hip]=root+rotation[Root]*(bind[hip]-bind[Root]);
        Vec foot=planted[side?1:0];
        Vec kneePole=rotation[ankle].z+lateral*(hand*(lead?.14f:.21f));
        if (kicking && !lead) {
            foot=kickAnkle(fighter,other,motion,rig,joint[hip],foot,kneePole);
            if(!downward) foot.y=std::max(foot.y,bind[ankle].y+.108f*motion.lift);
        }
        bool lifted=tied&&!owner&&pivotThrow(tie.move)&&foot.y>bind[ankle].y+.01f;
        if(lifted) foot=freeAnkle(joint[hip],foot,rig,side);
        joint[knee]=jointIK(joint[hip],foot,kneePole,rig.span(hip,knee),rig.span(knee,ankle));
        if(lifted) {
            Vec old=fighter.pose.at[knee]-fighter.pose.at[hip];
            Vec carried=align(fighter.pose.at[ankle]-fighter.pose.at[hip],foot-joint[hip])*old;
            float radius=length(cross(unit(foot-joint[hip]),joint[knee]-joint[hip]));
            joint[knee]=followHinge(joint[hip],foot,joint[knee],joint[hip]+carried,std::min(.023f,.077f*radius));
        } else if(tied) joint[knee]=followHinge(joint[hip],foot,joint[knee],fighter.pose.at[knee],.036f);
        joint[ankle]=foot;
        if(kicking&&!lead) {
            Basis shoe=shoeAxis(foot-joint[knee],kneePole,forward)*pitch(.89f);
            if(action==Push) {
                float space=length(other.pos-fighter.pos)-fighter.moveRange;
                float tuck=motion.outside*(1-ramp(.04f,.16f,space))*(1-motion.reach)*ramp(.12f,.96f,motion.lift);
                shoe=fighter.connected?blendBasis(fighter.contactShoe,frameBase*pitch(.43f),motion.fold):
                    frameBase*pitch(.43f-1.79f*motion.reach-1.05f*tuck);
            } else if(action==ShortKnee) shoe=frameBase*pitch(1.03f);
            rotation[ankle]=blendBasis(rotation[ankle],shoe,motion.lift);
            float clearance=soleHeight(rotation[ankle],rig,side?1:0,pose.forefoot[side?1:0]);
            if(!linearKick(action)) clearance+=scale*.05f*ramp(0,downward?.38f:.065f,motion.lift)*(1-ramp(.53f,1.f,motion.lift));
            if(foot.y<clearance) {
                foot.y=clearance;
                joint[knee]=jointIK(joint[hip],foot,kneePole,rig.span(hip,knee),rig.span(knee,ankle));
                joint[ankle]=foot;
            }
        }
        bool strike=punching&&(lead==leadHand(action));
        float retract=strike&&bodyCrowding>0?bodyCrowding*ramp(0,.56f,returning):0.f;
        float protract=strike&&action!=Hook?coil*(1-retract):throwing?extend:.11f*block;
        if(strike) protract*=1-.95f*shortJab;
        Vec socket=rotation[Chest]*(bind[shoulder]-bind[Chest]);
        Vec raise=forward*(.028f+.069f*protract-.018f*wind)+up*(.007f*inhale+.009f*leadSign*resting+.041f*protract+.016f*block);
        if(strike&&action==Hook) {
            Vec drive=rotation[Chest]*Vec{0,.021f,.044f}*scale;
            raise=mix(raise,drive,coil);
        }
        if(lead&&action==Idle&&other.move==Chop&&fighter.legCheck>0) {
            Vec incomingKnee=other.pose.at[Knee+sideStride-other.leadSide()];
            Vec approach=(incomingKnee-shoulderSocket(pose,rig,side,socket+raise))/scale;
            float proximity=1-ramp(.21f,.41f,length(approach));
            float shrug=fighter.legCheck*proximity*ramp(0,.11f,dot(approach,forward));
            raise+=(up*.036f-forward*.023f)*(shrug*scale);
        }
        joint[shoulder]=shoulderSocket(pose,rig,side,socket+raise);
        float reach=mix((fighter.id?.251f:.308f)-.060f*pressure+.014f*std::sin(cadence+.72f),.105f,close);
        Vec guard=joint[Head]+frameBase*Vec{hand*(lead?.132f:.137f),lead?(fighter.id?-.042f:-.06f):.002f,lead?reach:.126f}*scale;
        guard+=up*((lead?(fighter.id?.034f:.083f):.050f)*scale*ready);
        guard+=forward*(lead?((fighter.id?.035f:-.017f)*ready+.015f*loadLead)*(1-close):-.012f*ready);
        guard+=up*(.01f*std::sin(cadence*1.46f+hand)+.008f*inhale+.012f*pressure);
        guard+=lateral*(.011f*std::sin(cadence*.83f-hand));
        Vec shell=joint[Head]+frameBase*Vec{hand*.078f,.069f,.164f-.025f*close}*scale;
        float coverBody=0,coverTemple=0,brace=0;
        Vec check=shell;
        Vec gap=fighter.pos-other.pos;
        float distance=length(gap);
        float crowd=1-ramp(.78f,1.32f,distance);
        float jam=1-ramp(.61f,.80f,distance);
        float taller=sat((other.stats().height-stats.height)/.12f);
        if(other.move==Round&&hand==other.stats().lead) {
            float clock=other.stateAge+fraction;
            coverBody=block*ramp(3,14,clock)*(1-ramp(27,42,clock));
            float range=distance+other.stepDistance*ramp(1,other.start(Round)+1,clock);
            float stretch=ramp(1.38f,1.60f,std::max(range,other.moveRange))*taller;
            float lift=std::min(stretch,1-.45f*crowd);
            float line=-.079f-.17f*crowd-.08f*jam+taller*(.03f+.083f*crowd+.048f*jam)+.11f*lift;
            Vec outside={hand*(.226f-.058f*stretch),line,.286f-.115f*crowd-.091f*jam+.015f*stretch};
            float across=-hand*dot(gap,cross(up,other.forward));
            float track=ramp(.015f,.14f,across);
            float reach=ramp(.86f,1.46f,distance);
            Vec low={hand*(.16f-.07f*reach),-.35f+.21f*reach-.07f*jam,.16f+.10f*reach-.06f*jam};
            Vec high={hand*(-.05f+.12f*jam),-.30f+.33f*reach-.055f*jam,.23f+.04f*reach-.12f*jam};
            check=joint[Chest]+frameBase*mix(outside,mix(low,high,taller),track)*scale;
            brace=coverBody*taller*track;
        }
        if(other.move==Drive&&hand==other.stats().lead) {
            float clock=other.stateAge+fraction,start=other.start(Drive);
            float across=-hand*dot(gap,cross(up,other.forward));
            float closeLine=ramp(.015f,.065f,across)*ramp(1,start,clock)*(1-ramp(start+4,start+14,clock));
            shell-=lateral*(hand*.012f*scale*closeLine);
        }
        if(other.move==BodyCross&&!lead) {
            coverBody=block*ramp(2,11,other.stateAge+fraction)*(1-ramp(20,33,other.stateAge+fraction));
            float highLine=jam*taller;
            check=joint[Chest]+frameBase*Vec{hand*(.045f+.025f*highLine),-.023f+.038f*highLine,.262f-.062f*close+.052f*highLine}*scale;
        }
        if(other.move==Hook&&hand!=other.stats().lead) {
            float clock=other.stateAge+fraction;
            float cover=ramp(1,other.start(Hook)*.66f,clock)*(1-ramp(other.start(Hook)+4,other.duration(Hook)-4,clock));
            float closing=other.moveRange-distance;
            float across=hand*dot(gap,cross(up,other.forward));
            float follow=taller*(1-duck)*ramp(.055f,.12f,closing+std::min(0.f,across));
            float width=.149f+.014f*follow+.004f*jam*(1-taller);
            Vec temple=joint[Head]+frameBase*Vec{hand*width,.124f,.081f+.037f*follow}*scale;
            shell=mix(shell,temple,cover);
            coverTemple=cover*block;
        }
        if(linearKick(other.move)) {
            float start=other.start(other.move);
            coverBody=block*ramp(1,start*.68f,other.stateAge+fraction)*(1-ramp(start+5,start+15,other.stateAge+fraction));
            bool kneeGuard=other.move==ShortKnee;
            float range=length(other.pos-fighter.pos)+other.stepDistance*ramp(1,start+1,other.stateAge+fraction);
            float height=mix(-.206f,.11f,ramp(.87f,1.53f,range))+.066f*taller;
            height-=taller*.112f*ramp(.85f,1.08f,range)*(1-ramp(1.31f,1.59f,range));
            if(other.move==Push) {
                float retreat=ramp(.11f,.28f,range-other.moveRange)*(1-ramp(.91f,1.16f,other.moveRange));
                float closing=jam*ramp(.11f,.19f,other.moveRange-range);
                height+=taller*(.09f*retreat-.025f*closing);
            }
            if(other.move==Push&&hand==other.stats().lead) {
                float across=hand*dot(gap,cross(up,other.forward));
                float closing=ramp(.04f,.16f,other.moveRange-range);
                height-=.24f*(1-taller)*ramp(.05f,.15f,across)*closing*crowd*(1-crowd);
            }
            float lineReach=kneeGuard?.196f+.107f*ramp(.78f,1.f,range):.326f-.141f*crowd;
            check=joint[Waist]+frameBase*Vec{hand*.059f,kneeGuard?-.204f:height,lineReach}*scale;
        }
        shell=mix(shell,check,coverBody);
        guard=mix(guard,shell,block);
        float guardDepth=.167f*scale;
        if((!strike||action==Hook)&&!tied) guard+=forward*std::max(0.f,guardDepth-dot(guard-joint[shoulder],forward))*(1-coverBody-coverTemple);
        if(other.move==ShortKnee&&fighter.guarding&&fighter.duck>0&&fighter.duck<=.5f) {
            bool lowering=fighter.input&Duck;
            bool entering=lowering&&fighter.duck<.3f;
            int settleTicks=entering?5:4;
            Vec prior=joint[shoulder]+(fighter.pose.fist(side)-fighter.pose.at[shoulder]);
            if(other.stateAge+settleTicks<other.start(ShortKnee)&&guard.y<prior.y) {
                float depth=dot(guard-joint[shoulder],forward);
                float clearance=.198f*scale*ramp(-.35f,-.15f,prior.y-joint[shoulder].y);
                guard+=forward*std::max(0.f,clearance-depth);
                float speed=!lowering?12.f:entering?8.5f:6.5f;
                guard=prior+limit(guard-prior,stepTime*speed);
            }
        }
        Vec target=guard;
        TripEntry entry;
        if(action==Trip||(tie.move==Trip&&gripAge<Tie::escapeFrames)) entry=tripEntry(*this,index,side,fraction,extend);
        if (strike&&action!=Hook) {
            target+=frameBase*Vec{hand*.009f,-.012f,action==Lead?.006f:-.024f}*wind;
            if(action==BodyCross) target-=forward*(jam*.121f*coil);
            Vec destination=fighter.aim+forward*.048f+lateral*(hand*.013f);
            Vec pathToAim=destination-target;
            float steer=action==Lead?.51f*extend*(1-extend):0;
            target=mix(target,destination,extend)+(pathToAim-forward*dot(forward,pathToAim))*steer;
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist)+length(rig.handAxis(side));
            if(returning>0) target=mix(joint[shoulder]+limit(destination-joint[shoulder],span-.001f),guard,returning);
            target=softenReach(joint[shoulder],target,span,.03f);
            if(fighter.connected) {
                float crowding=jammedJab+jammedCross;
                if(action==BodyCross) crowding*=ramp(0,4,age-fighter.contactAge);
                Vec arc={hand*(.019f+.071f*crowding),-.035f+.115f*crowding,0};
                target=mix(fighter.contactPoint,guard,returning)+frameBase*arc*std::sin(pi*returning);
                if(retract>0) target.y=mix(target.y,guard.y,retract);
            }
            float clearance=mix(.106f,guardDepth,jammedFinisher*returning);
            target+=forward*std::max(0.f,clearance-dot(target-joint[shoulder],forward));
        } else if(strike) {
            target+=lateral*(hand*.054f*wind)+up*(.021f*wind);
        } else if (throwing) {
            Vec grip=other.pose.at[Chest]+other.forward*.139f+lateral*(hand*(lead?.148f:.196f))+up*(lead?.059f:-.067f);
            if(entry.weight>0) grip=mix(grip,entry.target,entry.weight);
            target=mix(target,grip,extend);
        } else {
            Vec tucked=joint[Head]+frameBase*Vec{hand*.158f,-.004f,.089f}*scale;
            if(action==Hook) tucked=joint[Head]+frameBase*Vec{hand*.128f,.015f,.104f}*scale;
            if(kicking&&lead) tucked=joint[Head]+frameBase*Vec{hand*.114f,.024f,.137f}*scale;
            target=mix(target,tucked,linearKick(action)?motion.lift:kicking?motion.pivot:.91f*coil);
        }
        if (tied) {
            float turn=pivotThrow(tie.move)?ramp(1,12,heldAge):0;
            float sideSign=player[tie.owner].stats().lead;
            float angle=lead?.78f:-1.04f;
            angle=owner?mix(-angle,lead?-1.47f:1.99f,turn):mix(angle,lead?-.92f:-2.81f,turn);
            float release=pivotThrow(tie.move)&&owner&&!lead?ramp(14,21,heldAge):0;
            angle=mix(angle,.76f,release);
            Vec surface={sideSign*.244f*std::sin(angle),lead==owner?.084f:-.058f,.199f*std::cos(angle)};
            Vec hold=other.pose.at[Chest]+other.pose.rotation[Chest]*(surface*(other.stats().height/1.8f));
            if(entry.weight>0) hold=mix(hold,entry.target,entry.weight*(1-ramp(4,Tie::escapeFrames,heldAge)));
            if(tie.move==ShoulderThrow&&(owner||lead)) {
                hold=fighter.interrupted.fist(side);
            } else if(owner&&tie.move==Turn) {
                if(lead) {
                    Vec anchor=rotation[Chest].inverse()*(other.pose.at[Wrist+other.leadSide()]-joint[Chest]);
                    anchor.x=sideSign*std::clamp(anchor.x*sideSign+.045f,-.177f,.14f);
                    anchor.z=std::max(.275f,anchor.z);
                    anchor.y=std::clamp(anchor.y+.033f,-.067f,.124f);
                    hold=mix(hold,joint[Chest]+rotation[Chest]*anchor,ramp(0,8,heldAge));
                } else {
                    hold-=other.pose.rotation[Chest].y*(.12f*turn+.18f*release);
                    Vec guide=rotation[Chest].inverse()*(hold-joint[Chest]);
                    guide.x=hand*std::max(.34f*scale,hand*guide.x);
                    guide.z=std::max(.20f*scale,guide.z);
                    Vec clear={hand*.31f,-.15f,.36f};
                    hold=mix(hold,joint[Chest]+rotation[Chest]*mix(guide,clear*scale,release),turn);
                }
            } else if(pivotThrow(tie.move)&&!lead) {
                Vec reach=joint[shoulder]+rotation[Chest]*Vec{hand*.18f,-.19f,.42f}*scale;
                hold=mix(hold,reach,ramp(10,19,heldAge));
            }
            target=mix(target,hold,lead?clinch:mix(clinch,1.f,counterSweep));
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist)+length(rig.handAxis(side));
            if(carried&&!lead) {
                Vec arm=target-joint[shoulder];
                target=joint[shoulder]+unit(arm)*std::max(.194f*scale,length(arm));
            }
            target=softenReach(joint[shoulder],target,span,.085f);
        }
        if(fighter.fromClinch&&action==ShortKnee&&lead) {
            float hold=(1-ramp(fighter.start(action),fighter.start(action)+10,age))*(1-ramp(.69f,.92f,length(other.pos-fighter.pos)));
            Vec grip=other.pose.at[Chest]+other.forward*.13f+lateral*(hand*.146f)+up*.081f;
            target=mix(target,grip,hold);
        }
        if(fighter.recoil>0) {
            Vec flinch=joint[shoulder]+rotation[Chest]*Vec{hand*.046f,lead?-.048f:.071f,lead?.338f:.266f}*scale;
            target=mix(target,flinch,fighter.recoil*(1-block));
        }
        if(fighter.body.visionLost()&&fighter.body.trauma[side?RightEye:LeftEye]>=100) {
            Vec cover=joint[Head]+rotation[Head]*(rig.eye(side)+Vec{hand*.024f,.002f,.049f});
            target=mix(target,cover,ramp(2,17,finishAge));
        }
        float damage=fighter.body.arm(side);
        Vec hanging=joint[shoulder]+frameBase*Vec{hand*.054f,-.483f,.129f}*scale;
        float releaseArm=strike&&fighter.connected?returning:1.f;
        target=mix(target,hanging,releaseArm*damage*.13f*(1-.74f*fighter.body.adrenaline)*(1-extend)*(1-block));
        Vec pole=-up*(1-.24f*protract)+lateral*(hand*(.17f+.33f*protract))-forward*.30f;
        pole+=forward*(.18f*coverBody)+lateral*(hand*.31f*coverBody);
        pole+=(forward*(.72f-.34f*crowd)-lateral*(hand*.25f))*brace;
        float raisedGuard=fighter.legCheck*ramp(.66f,.98f,duck);
        bool checking=action==Idle&&other.move==Chop&&(raisedGuard>0||fighter.guardStun);
        if(checking) {
            float check=raisedGuard*(1-ramp(1.16f,1.56f,distance))*(lead?1.f:crowd);
            target+=frameBase*Vec{hand*.018f,.073f,0}*(check*scale);
            pole+=lateral*(hand*.56f*check);
        }
        if(entry.weight>0) pole=mix(pole,entry.pole,entry.weight*(tied?clinch:extend));
        if(tied&&pivotThrow(tie.move)) {
            Vec bend=rotation[Chest]*Vec{hand*.66f,-.82f,.21f};
            if(owner&&!lead&&tie.move==Turn) bend=rotation[Chest]*Vec{hand*.65f,-.93f,-.28f};
            pole=mix(pole,bend,clinch);
        }
        float forearm=rig.span(elbow,wrist),handLength=length(rig.handAxis(side));
        target=elbowRoom(joint[shoulder],target,rig.span(shoulder,elbow),forearm+handLength,forward);
        joint[elbow]=jointIK(joint[shoulder],target,pole,rig.span(shoulder,elbow),forearm+handLength);
        Vec outside=rotation[Chest].x*hand;
        float clear=.218f*(1-ramp(.065f,.223f,dot(joint[elbow]-joint[Chest],rotation[Chest].z)));
        if(!tied) joint[elbow]=clearElbow(joint[shoulder],joint[elbow],target,joint[Chest],outside,clear*scale*(1-coverBody));
        float travel=checking?.018f:.034f;
        if(strike&&blockedCross&&age-fighter.contactAge<17) {
            float middle=.5f*forearm/(forearm+handLength);
            float release=age-fighter.contactAge;
            float swivel=1-ramp(.1f,.5f,jammedCross);
            float deflect=swivel*(1-ramp(5,9,release));
            float spacing=.050f*(scale+other.stats().height/1.8f);
            if(deflect>0) for(int arm:{0,sideStride}) {
                Vec point=mix(joint[elbow],target,middle);
                Vec gap=point-closest(point,other.pose.at[Elbow+arm],other.pose.at[Wrist+arm]);
                float overlap=spacing-length(gap);
                if(overlap<=0) continue;
                float shift=deflect*overlap/(1-middle);
                joint[elbow]=clearElbow(joint[shoulder],joint[elbow],target,joint[elbow],unit(gap,-forward),shift);
            }
            float returnStep=mix(.006f,.004f,ramp(2,4,release));
            travel=mix(travel,returnStep,swivel*(1-ramp(12,17,release)));
        }
        if(strike&&jammedJab>0) travel=mix(travel,.008f,jammedJab*(1-ramp(5,10,age-fighter.contactAge)));
        if(tie.move==Turn&&!owner) {
            const auto &lastPose=fighter.pose.at;
            Vec prior=lastPose[elbow]-lastPose[shoulder];
            Vec axis=lastPose[wrist]-lastPose[shoulder];
            Vec carried=joint[shoulder]+align(axis,target-joint[shoulder])*prior;
            joint[elbow]=followHinge(joint[shoulder],target,joint[elbow],carried,.016f);
        } else if((frame||fraction>0)&&!(strike&&action==Hook)&&!turnRecovery) {
            joint[elbow]=followHinge(joint[shoulder],target,joint[elbow],fighter.pose.at[elbow],travel);
        }
        if(strike&&jammedFinisher>0&&age-fighter.contactAge<5) {
            constexpr float step=.015f;
            float release=age-fighter.contactAge;
            if(release<3&&length2(joint[elbow]-fighter.pose.at[elbow])>sq(stepTime*5.5f)) {
                float sweep=1-ramp(1.5f,3,release);
                recoverStraight(pose,fighter,rig,side,target,forearm+handLength,step,lateral*(hand*.014f*sweep));
            }
            Vec prior=fighter.pose.at[shoulder];
            Vec delta=joint[shoulder]-prior;
            if(length2(delta)>sq(step)) {
                Vec offset=prior+limit(delta,step)-joint[Chest];
                joint[shoulder]=shoulderSocket(pose,rig,side,offset);
                Vec bend=joint[elbow]-joint[shoulder];
                joint[elbow]=jointIK(joint[shoulder],target,bend,rig.span(shoulder,elbow),forearm+handLength);
            }
        }
        if(strike&&action==BodyCross) {
            if(fighter.connected) recoverStraight(pose,fighter,rig,side,target,forearm+handLength,mix(travel,.011f,jammedCross));
            else guideBodyCross(pose,fighter,rig,side,target,forearm+handLength,hand*dot(fighter.aim-other.pos,lateral));
        }
        joint[wrist]=mix(joint[elbow],target,forearm/(forearm+handLength));
        if(strike&&action==Hook) hookArm(pose,rig,fighter,motion);
        if(kicking&&!lead&&!linearKick(action)) {
            Vec arm=unit(frameBase*Vec{hand*.68f,-.54f,-.58f});
            Vec lower=unit(frameBase*Vec{hand*.74f,-.62f,-.16f});
            Vec reachArm=unit(mix(unit(joint[elbow]-joint[shoulder]),arm,motion.counterArm));
            Vec sweep=lateral*(hand*.58f)+forward*.49f;
            Vec reachWrist=unit(mix(unit(joint[wrist]-joint[elbow]),lower,motion.counterHand)+sweep*std::sin(pi*motion.counterHand));
            joint[elbow]=joint[shoulder]+reachArm*rig.span(shoulder,elbow);
            joint[wrist]=joint[elbow]+reachWrist*forearm;
        }
    }
    Vec targetForearm=joint[Wrist+rear]-joint[Elbow+rear];
    float sweepTime=fighter.reactionAge/Tie::escapeFrames;
    float sweepArc=mix(sweepTime,ease(sweepTime),.2f);
    float tripReturn=0;
    if(fighter.reactionAge<16.f&&!fighter.doll.active) {
        if(fighter.interruptedMove==Trip) {
            Vec reach=fighter.interrupted.at[Wrist+rear]-fighter.interrupted.at[Shoulder+rear];
            float extension=dot(reach,forward)/scale;
            if(last.move==Push) {
                Vec recoil=fighter.interrupted.at[Shoulder+rear]-joint[Shoulder+rear];
                float pull=ramp(.32f,.52f,dot(recoil,forward)/scale);
                extension+=std::clamp(.41f-extension,0.f,.16f)*pull;
            }
            tripReturn=ramp(.34f,.47f,extension)*ramp(1.5f,4.5f,fighter.reactionAge);
        }
        float rise=sat((bind[Root].y-fighter.interrupted.at[Root].y-.12f)/.21f);
        bool escapedKick=!tied&&last.result==Broken&&last.attacker!=index&&(last.move==Trip||last.move==Turn);
        float airborneKick=(landingKick||escapedKick)?ramp(.19f,.76f,fighter.interrupted.at[Ankle+rear].y):0;
        float response=ramp(0,released?12.f:6.f+std::max(4.f*rise,(escapedKick?6.f:4.f)*airborneKick),fighter.reactionAge);
        float travel=std::max(length(fighter.interrupted.at[Ankle]-joint[Ankle]),length(fighter.interrupted.at[RAnkle]-joint[RAnkle]));
        float duration=travel*(tie.move==Clinch||landingKick?11.5f:10.f);
        float recoveryTime=std::max((landingKick?9.f:6.f)+4.f*rise,6.f+(escapedKick?9.5f:8.f)*airborneKick);
        float recover=ramp(0,std::clamp(duration,recoveryTime,16.f),fighter.reactionAge);
        bool recoverKick=(fighter.interruptedMove==Chop||fighter.interruptedMove==Round)&&recover<1&&fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.005f;
        Vec restThigh=joint[Knee+rear]-joint[Hip+rear],restShin=joint[Ankle+rear]-joint[Knee+rear];
        Vec upperArm=joint[Elbow+rear]-joint[Shoulder+rear];
        float landingTicks=other.fromClinch&&last.result==Grabbed&&action==Idle?clinchLandingTicks(fighter,rig,rear):0;
        float landing=landingTicks>0?sat(fighter.reactionAge/landingTicks):1;
        Joints targetPose;
        if(turnRecovery) targetPose=joint;
        for(int bone=0;bone<BoneCount;bone++) {
            float weight=bone==Ankle||bone==RAnkle||bone==Knee||bone==RKnee?recover:response;
            if(recoverKick&&bone==Ankle+fighter.leadSide()) weight=response;
            if((bone==Ankle||bone==RAnkle)&&!recoverKick&&!tied&&!released&&action==Idle&&last.result!=Broken) {
                float ground=soleHeight(fighter.interrupted.rotation[bone],rig,bone==RAnkle);
                const FootPlant &support=fighter.feet[bone==RAnkle];
                if(fighter.interrupted.at[bone].y<=ground+.01f) {
                    weight=1;
                    constexpr float pivotTicks=3;
                    if(fighter.recoverPushPivot&&bone==Ankle+fighter.leadSide()&&fighter.reactionAge<pivotTicks) {
                        Vec ball={0,-bind[bone].y,.149f*scale};
                        float release=ramp(0,pivotTicks,fighter.reactionAge);
                        Basis shoe=blendBasis(fighter.interrupted.rotation[bone],rotation[bone],release);
                        joint[bone]+=rotation[bone]*ball-shoe*ball;
                        rotation[bone]=shoe;
                    }
                } else if(fighter.interrupted.at[bone].y<=ground+.085f) weight=std::max(weight,ramp(.32f,1.f,support.phase));
                if(landingTicks>0) {
                    float step=bone==Ankle+rear?1-sq(1-landing):ramp(.65f*landingTicks,landingTicks+2.5f,fighter.reactionAge);
                    weight=std::min(weight,step);
                }
            }
            joint[bone]=mix(fighter.interrupted.at[bone],joint[bone],weight);
            rotation[bone]=blendBasis(fighter.interrupted.rotation[bone],rotation[bone],weight);
        }
        Vec originalChest=joint[Chest];
        for(int bone:{Waist,Chest,Neck,Head}) {
            Vec direction=unit(joint[bone]-joint[bone-1],rotation[bone].y);
            joint[bone]=joint[bone-1]+direction*rig.span(bone-1,bone);
        }
        for(int side:{0,sideStride}) {
            Vec socket=shoulderSocket(pose,rig,side,joint[Shoulder+side]-originalChest);
            Vec shift=socket-joint[Shoulder+side];
            for(int bone:{Shoulder,Elbow,Wrist}) joint[bone+side]+=shift;
        }
        for(int mid:{Elbow,RElbow,Knee,RKnee}) {
            Vec origin=joint[mid-1];
            Vec &end=joint[mid+1];
            if(mid==Elbow||mid==RElbow) {
                Vec upper=joint[mid]-origin;
                Vec lower=end-joint[mid];
                if(turnRecovery) {
                    const auto &start=fighter.interrupted.at;
                    Vec u0=start[mid]-start[mid-1],v0=start[mid+1]-start[mid];
                    Vec u1=targetPose[mid]-targetPose[mid-1],v1=targetPose[mid+1]-targetPose[mid];
                    Basis from=jointFrame(u0,v0),to=jointFrame(u1,v1);
                    Basis arm=partialRotation(to*from.inverse(),response)*from;
                    auto flex=[](Vec a,Vec b){return std::atan2(length(cross(a,b)),dot(a,b));};
                    float bend=mix(flex(u0,v0),flex(u1,v1),response);
                    upper=arm.x;
                    lower=arm.x*std::cos(bend)+arm.y*std::sin(bend);
                }
                float swingWeight=std::max(counterSweep,tripReturn);
                if(swingWeight>0&&mid==Elbow+rear) {
                    float progress=tripReturn>0?ramp(0,11,fighter.reactionAge):sweepArc;
                    auto swing=[&](int bone,Vec target,Vec current) {
                        Vec start=fighter.interrupted.at[bone]-fighter.interrupted.at[bone-1];
                        Vec axis=cross(start,target);
                        float angle=std::atan2(length(axis),dot(start,target));
                        return mix(current,turnAround(unit(axis),angle*progress)*start,swingWeight);
                    };
                    upper=swing(mid,upperArm,upper);
                    lower=swing(mid+1,targetForearm,lower);
                }
                if(mid==Elbow+rear&&other.move==Round&&other.connected&&fighter.interruptedMove==Push) {
                    Vec kneeOffset=fighter.interrupted.at[Knee+rear]-fighter.interrupted.at[mid];
                    Vec shin=unit(other.contactPoint-other.contactKnee);
                    float lift=ramp(.86f,.89f,dot(shin,other.forward))*ramp(.05f,.09f,kneeOffset.y);
                    lift*=1-ramp(.19f,.28f,length(kneeOffset)/scale);
                    lift*=1-ramp(.80f,.96f,other.moveRange);
                    lift*=ramp(0,5,fighter.reactionAge)*(1-ramp(5,11,fighter.reactionAge));
                    if(lift>0) {
                        Vec outward=lateral*(rear?-1.f:1.f);
                        upper=mix(unit(upper),unit(outward*.42f+forward*.90f-up*.08f),lift);
                        lower=mix(unit(lower),unit(up*.80f-outward*.34f+forward*.25f),lift);
                    }
                }
                joint[mid]=origin+unit(upper,-up)*rig.span(mid-1,mid);
                end=joint[mid]+unit(lower,up)*rig.span(mid,mid+1);
                if(mid==Elbow+rear&&fighter.interruptedMove==Trip&&last.move==Drive&&fighter.reactionAge>3) {
                    Vec prior=fighter.pose.at[mid+1];
                    float step=10.8f*scale*stepTime;
                    Vec advance=end-prior;
                    if(length2(advance)>sq(step)) {
                        int arm=sideStride-other.leadSide();
                        Vec hand=fighter.pose.fist(rear);
                        Vec guard=closest(hand,other.pose.at[Elbow+arm],other.pose.fist(arm));
                        if(length2(hand-guard)>sq(.13f)) {
                            Vec target=prior+limit(advance,step);
                            end=joint[mid]+unit(target-joint[mid],up)*rig.span(mid,mid+1);
                        }
                    }
                }
                continue;
            }
            int foot=mid==RKnee;
            bool replant=landingKick&&mid==Knee+rear;
            float airborne=ramp(.14f,replant?.55f:.70f,fighter.interrupted.at[mid+1].y);
            Vec outward=foot?-lateral:lateral;
            float arc=airborne*4.f*recover*(1-recover);
            Vec clearance=outward*(replant?.24f:.122f);
            float unwind=0;
            bool escaping=!tied&&last.result==Broken&&(last.move==Turn||last.move==Trip)&&mid==Knee+rear;
            if(escaping) {
                Vec start=fighter.interrupted.at[mid+1]-other.interrupted.at[Root];
                float lane=dot(start,outward);
                clearance=outward*mix(-.30f,.24f,ramp(-.14f,.04f,lane));
                if(last.move==Trip) clearance-=forward*.09f;
            }
            if(tie.move==Clinch&&!owner&&mid==Knee+rear) {
                Vec shin=fighter.interrupted.at[mid+1]-fighter.interrupted.at[mid];
                Vec plant=other.interrupted.at[Ankle+other.leadSide()]-tie.origin[tie.owner];
                float crowd=ramp(0,.06f,dot(plant,outward));
                float outside=ramp(.80f,.92f,dot(unit(shin),outward));
                float sweep=ramp(0,3,heldAge)*(1-ramp(3,6,heldAge));
                Vec draw=outward*(.060f*crowd*outside*sweep*airborne);
                end+=draw;
                joint[mid]+=draw;
            }
            if(replant&&tie.move==Turn) {
                Vec start=fighter.interrupted.at[mid+1]-tie.origin[tie.owner];
                float across=-sign*dot(start,cross(up,tie.direction));
                float crossed=ramp(.12f,.22f,across);
                clearance=mix(clearance,tie.direction*.13f-outward*.26f,crossed);
                unwind=ramp(.12f,.17f,across)*ramp(6,10,heldAge);
                float depth=dot(start,tie.direction);
                float crowd=ramp(.05f,.18f,depth)*(1-ramp(.27f,.35f,depth));
                float draw=ramp(0,1.8f,heldAge)*(1-ramp(3,8,heldAge));
                float legReach=length(fighter.interrupted.at[mid+1]-fighter.interrupted.at[mid-1]);
                float room=ramp(.235f,.345f,legReach)*(1-ramp(.035f,.15f,across));
                end+=tie.direction*(.10f*crowd*draw*airborne*room);
                float wrap=crossed*ramp(.46f,.54f,legReach)*ramp(0,.08f,depth);
                float sweep=ramp(0,2,heldAge)*(1-ramp(3.5f,6,heldAge));
                Vec aroundHip=tie.direction-cross(up,tie.direction)*sign;
                end+=aroundHip*(.10f*wrap*sweep*airborne);
            }
            end+=(clearance-up*(escaping?.015f:.095f))*arc;
            Vec pole=joint[mid]-origin;
            if(replant||escaping) pole+=clearance*arc;
            if(unwind>0) {
                Vec outside=cross(up,tie.direction)*sign;
                Vec sweep=mix(tie.direction,outside,ramp(9,17,heldAge));
                pole=mix(pole,sweep*.5f,unwind);
            }
            if(replant&&last.move==Trip) {
                Vec start=fighter.interrupted.at[mid+1]-tie.origin[tie.owner];
                float reach=dot(start,tie.direction);
                float across=sign*dot(start,cross(up,tie.heading[index]));
                float crossed=ramp(.02f,.17f,across-std::max(0.f,reach));
                float fold=sat(heldAge/(5+6*std::max(0.f,-reach)));
                float tuck=mix(fold,ease(fold),.5f);
                float depth=dot(end-other.pos,tie.direction);
                float room=.28f+.17f*ramp(4.5f,9.5f,heldAge);
                float bend=airborne*4*tuck*(1-tuck);
                end+=tie.direction*(crossed*airborne*tuck*std::max(0.f,room-depth));
                end-=(outward*.075f+up*.055f)*(crossed*bend*ramp(.85f,1.1f,start.y));
                pole+=(outward*(bend+arc)-up*(.6f*bend))*(crossed*.2f);
                rotation[mid+1]=yaw(-sign*.88f*crossed*tuck*arc)*rotation[mid+1];
            }
            float floor=soleHeight(rotation[mid+1],rig,foot);
            if(recoverKick&&mid==Knee+fighter.leadSide()) {
                Vec ball={0,-bind[mid+1].y,.149f*scale};
                Vec anchor=fighter.interrupted.at[mid+1]+fighter.interrupted.rotation[mid+1]*ball;
                Vec target=planted[foot]+facing(fighter.feet[foot].heading)*ball;
                Vec shift=target-anchor;
                float hold=1-ramp(.48f,1.f,recover);
                end=target-limit(shift,.095f*scale)*hold-rotation[mid+1]*ball;
                if(fighter.interruptedMove==Round) end.y=floor;
            }
            if(tie.move==Clinch) {
                Vec ball={0,-bind[mid+1].y,.149f*scale};
                Vec from=fighter.interrupted.rotation[mid+1]*ball,to=facing(fighter.feet[foot].heading)*ball;
                if(mid==Knee+fighter.leadSide()) end+=mix(from,to,recover)-rotation[mid+1]*ball;
                float stride=length(flat(planted[foot]+to-fighter.interrupted.at[mid+1]-from));
                floor+=std::min(.045f,.42f*stride)*4.f*recover*(1-recover);
            }
            if(fighter.interruptedMove==Push&&mid==Knee+rear) unwindPush(fighter,mid,restThigh,restShin,origin,pole,end,rotation[mid+1]);
            if(landing<1) {
                if(mid==Knee+rear) end.y+=.024f*landing*(1-landing);
                else end.y=mix(floor,end.y,ramp(.65f,1.f,landing));
            }
            if(recoverKick&&fighter.interruptedMove==Round&&mid==Knee+rear) {
                float lift=fighter.interrupted.at[mid+1].y-soleHeight(fighter.interrupted.rotation[mid+1],rig,foot);
                end.y=std::max(end.y,floor+std::max(0.f,lift)*(1-recover));
            }
            end.y=std::max(end.y,floor);
            float thigh=rig.span(mid-1,mid),shin=rig.span(mid,mid+1);
            if(recoverKick&&mid==Knee+rear) {
                float slack=thigh+shin-length(fighter.interrupted.at[mid+1]-fighter.interrupted.at[mid-1]);
                float reserve=std::min(.065f*scale,slack)*4*recover*(1-recover);
                end=origin+limit(end-origin,thigh+shin-reserve);
            }
            Vec prior=fighter.pose.at[mid];
            if(unwind>0) {
                Vec hipTravel=origin-fighter.pose.at[mid-1];
                Vec ankleTravel=end-fighter.pose.at[mid+1];
                prior+=(hipTravel+ankleTravel)*(.5f*unwind);
            }
            bool carriedFoot=(replant||escaping)&&airborne>0;
            if(escaping&&airborne>0) {
                float minimum=sq(thigh)+sq(shin)+2*thigh*shin*std::cos(150.f*pi/180);
                if(length2(end-origin)<minimum) end=origin+unit(end-origin,-up)*std::sqrt(minimum);
            }
            joint[mid]=jointIK(origin,end,pole,thigh,shin);
            float hingeTravel=carriedFoot?mix(.019f,.030f*scale,unwind):.035f;
            joint[mid]=followHinge(origin,end,joint[mid],prior,hingeTravel);
            if(escaping&&airborne>0&&end.y>floor+.015f) {
                float step=mix(.036f,.026f,ramp(.015f,.16f,end.y-floor));
                Vec advance=joint[mid]-prior;
                if(length2(advance)>sq(step)) {
                    joint[mid]=origin+unit(prior+limit(advance,step)-origin)*thigh;
                    end=joint[mid]+unit(end-joint[mid],-up)*shin;
                }
            }
        }
    }
    if(!tied) for(int side:{0,sideStride}) fitElbow(fighter,rig,pose,side);
    rotateLimbs(pose,rig);
    if(action==Push||fighter.interruptedMove==Push) {
        int hip=Hip+rear,knee=Knee+rear;
        Vec thigh=unit(joint[knee]-joint[hip]),shin=unit(joint[knee+1]-joint[knee]);
        Vec hinge=cross(thigh,shin);
        float tracking=ramp(-.87f,-.28f,thigh.y)*ramp(.05f,.28f,length(hinge));
        for(int bone:{hip,knee}) {
            Vec axis=joint[bone+1]-joint[bone];
            Vec rest=bind[bone+1]-bind[bone];
            Vec across=mix(rotation[bone].x,unit(hinge),tracking);
            rotation[bone]=jointFrame(axis,across)*jointFrame(rest,right).inverse();
        }
    }
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        float hand=side?-1.f:1.f;
        bool strike=punching&&((hand==sign)==leadHand(action));
        Vec facingPalm=-lateral*hand-forward*.36f;
        if(kicking&&side!=fighter.leadSide()) facingPalm+=(forward*.84f-up*.54f)*motion.counterArm;
        Vec palm=mix(facingPalm,-up-lateral*(hand*.12f),strike?extend*(1-jammedJab):0.f);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[side?1:0]);
        Basis grip=jointFrame(joint[wrist]-joint[wrist-1],palm);
        rotation[wrist]=blendBasis(fighter.interrupted.rotation[wrist],grip*rest.inverse(),ramp(0,6,fighter.reactionAge));
        if(strike&&action==BodyCross&&fighter.connected) {
            Vec upper=joint[Shoulder+side]-joint[Elbow+side];
            Vec lower=joint[wrist]-joint[Elbow+side];
            if(dot(unit(upper),unit(lower))>.88f) limitWrist(pose,fighter.pose,rig,side);
        }
        if(side==rear&&tripReturn>0) {
            rotation[wrist]=blendBasis(rotation[wrist],grip*rest.inverse(),tripReturn);
            limitWrist(pose,fighter.pose,rig,side);
        }
        if(side==rear&&counterSweep>0) {
            Basis start=fighter.interrupted.rotation[wrist]*rest;
            Vec from=align(start.x,grip.x)*start.y;
            Vec to=align(targetForearm,grip.x)*jointFrame(targetForearm,palm).y;
            float roll=std::atan2(dot(grip.x,cross(from,to)),dot(from,to));
            Basis handFrame=jointFrame(grip.x,turnAround(grip.x,roll*sweepArc)*from);
            rotation[wrist]=blendBasis(rotation[wrist],handFrame*rest.inverse(),counterSweep);
        }
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
        float curl=tied?.31f:throwing?1-.81f*extend:strike?.96f+.04f*extend:.97f;
        int indexHand=side!=0;
        curl*=1-.19f*ramp(42.f,100.f,fighter.body.trauma[sideSite(LHand,side)]);
        for(int digit=0;digit<5;digit++) {
            float loss=.36f*ramp(35.f,100.f,fighter.body.fingers[indexHand][digit]);
            float prior=fighter.pose.fingerLoss[indexHand][digit];
            pose.fingerLoss[indexHand][digit]=prior+std::clamp(loss-prior,-.012f,.012f);
        }
        if(fighter.body.visionLost()&&fighter.body.trauma[side?RightEye:LeftEye]>=100) curl=mix(curl,.31f,ramp(2,17,finishAge));
        if(fighter.fromClinch&&side==fighter.leadSide()) curl=mix(.31f,.97f,returning);
        pose.grip[side?1:0]=mix(fighter.interrupted.grip[side?1:0],curl,ramp(0,6,fighter.reactionAge));
    }
    return fighter.doll.active?fallenPose(fighter,rig,&pose):pose;
}

std::array<Capsule,10> targets(const Fighter &fighter,const Pose &pose) {
    const auto &joint=pose.at;
    float scale=fighter.stats().height/1.8f;
    Vec face=pose.chin(),sternum=joint[Chest]+pose.rotation[Chest].z*.075f;
    return {{ {face-up*.029f,face+up*.05f,.086f*scale},
        {joint[Waist]+pose.rotation[Waist].z*.055f,sternum+up*.047f,.139f*scale},
        {joint[Hip],joint[Knee],.099f*scale},{joint[Knee],joint[Ankle],.067f*scale},
        {joint[RHip],joint[RKnee],.099f*scale},{joint[RKnee],joint[RAnkle],.067f*scale},
        {joint[Elbow],joint[Wrist],.043f*scale},{joint[Wrist],pose.fist(0),.051f*scale},
        {joint[RElbow],joint[RWrist],.043f*scale},{joint[RWrist],pose.fist(sideStride),.051f*scale} }};
}
Vec tip(const Fighter &fighter,const Pose &pose) {
    int lead=fighter.leadSide(),rear=sideStride-lead;
    if (isPunch(fighter.move)) return pose.fist(leadHand(fighter.move)?lead:rear);
    if (fighter.move==ShortKnee) return pose.at[Knee+rear];
    if (isKick(fighter.move)) return pose.at[Ankle+rear]+pose.rotation[Ankle+rear]*Vec{0,-.03f,.124f};
    return (pose.at[Wrist]+pose.at[RWrist])*.5f;
}
float tipRadius(Move move) { return move==ShortKnee?.083f:isKick(move)?.064f:.046f; }
Capsule strikingLeg(const Fighter &fighter,const Pose &pose) {
    int rear=sideStride-fighter.leadSide();
    Vec ankle=pose.at[Ankle+rear],knee=pose.at[Knee+rear];
    if(fighter.move==ShortKnee) return {knee,mix(knee,ankle,.12f),tipRadius(fighter.move)};
    return {mix(knee,ankle,.30f),ankle,tipRadius(fighter.move)};
}

}
