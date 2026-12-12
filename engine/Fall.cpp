#include "Motion.hpp"

namespace fl {
namespace {
constexpr float gravity=9.81f;
float seatHeight(const Fighter &fighter) { return fighter.id?.16f:.142f; }
constexpr float reclined=1.627f;
void integrate(Vec &point,Vec &speed,Vec goal,float strength,float damping,float floor) {
    speed+=((goal-point)*strength-up*gravity-speed*damping)*stepTime;
    point+=speed*stepTime;
    if(point.y<floor) {
        point.y=floor;
        speed=flat(speed)*.91f;
    }
}
Vec floorHinge(Vec root,Vec end,Vec hinge,float floor) {
    if(hinge.y>=floor) return hinge;
    Vec axis=unit(end-root);
    Vec center=root+axis*dot(hinge-root,axis);
    Vec normal=up-axis*axis.y;
    float radius=length(hinge-center);
    if(length2(normal)<1e-7f||radius<.0001f) return hinge;
    float lift=std::clamp((floor-center.y)/(radius*length(normal)),-1.f,1.f);
    normal=unit(normal);
    Vec tangent=cross(axis,normal);
    if(dot(tangent,hinge-center)<0) tangent=-tangent;
    return center+(normal*lift+tangent*std::sqrt(1-sq(lift)))*radius;
}
}
bool Fight::canPin(int index) const {
    const Fighter &owner=player[index],&down=player[1-index];
    return winner<0&&pin.owner<0&&tie.owner<0&&!owner.doll.active&&owner.move==Idle&&!owner.stun&&!owner.guardStun&&
        down.doll.canRoll()&&down.doll.ground>=.08f&&down.vitality>0&&owner.body.can(Clinch,owner.leadSide())&&
        separation()<=1.34f&&dot(owner.forward,unit(down.pos-owner.pos))>.62f;
}
void Fight::groundInput() {
    for(int index:{0,1}) {
        Fighter &down=player[index],&owner=player[1-index];
        Doll &doll=down.doll;
        if(!doll.canRoll()) continue;
        bool pinned=pin.owner==1-index;
        int lateral=down.pressed&(Near|Far);
        bool roll=(lateral==Near||lateral==Far)&&(down.input&(Near|Far))!=(Near|Far);
        if((!pinned&&roll)||(pinned&&(down.pressed&Throw))) {
            Vec direction=cross(axis,up)*(lateral==Far?-1.f:1.f);
            if(pinned) {
                pin.escaping=true;
                pin.age=std::min(pin.age,Pin::entry);
                if(!roll&&length2(down.pos+direction)>sq(ringRadius)) direction=-direction;
                report({Broken,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
            }
            doll.escape=limit(down.pos+direction*(down.id?.76f:.87f),ringRadius)-down.pos;
            doll.rollSign=dot(direction,cross(up,down.forward))>0?1.f:-1.f;
            doll.rollTime=0;down.buffer=0;
            down.balance=std::max(0.f,down.balance-12);
            if(owner.pressed&Throw) owner.buffer=0;
        } else if(owner.buffer&&owner.pending>=Trip&&canPin(1-index)) {
            pin.owner=1-index;pin.origin=owner.pos;
            pin.heading=unit(flat(down.pose.at[Chest])-owner.pos,owner.forward);
            pin.destination=limit(flat(down.pose.at[Chest])-pin.heading*.30f,ringRadius);
            owner.interrupt();owner.velocity={};owner.balance=std::max(0.f,owner.balance-13);
            down.interrupted=down.pose;
            report({Grabbed,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
        }
    }
}
Pose Fight::pinDefense(float age) const {
    const Fighter &down=player[1-pin.owner];
    const Rig &rig=rigs[down.id];
    const Pose &start=down.interrupted;
    Pose pose=start;
    auto &joint=pose.at;
    float gather=ramp(1,18,age),drive=ramp(12,22,age);
    float strain=drive*sq(std::sin(age*.29f));
    Vec lateral=cross(up,down.forward);
    joint[Root]+=up*(strain*.046f);
    joint[Waist]+=up*(strain*.026f);
    pose.rotation[Head]=start.rotation[Head]*pitch(.30f*gather)*yaw(.17f*strain);
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=lateral*(foot?-1.f:1.f);
        joint[hip]+=joint[Root]-start.at[Root];
        Vec plant=down.pos+down.forward*(foot?.57f:.66f)+out*.154f;
        pose.rotation[ankle]=blendBasis(start.rotation[ankle],facing(down.forward),gather);
        plant.y=soleHeight(pose.rotation[ankle],rig,foot);
        joint[ankle]=mix(start.at[ankle],plant,gather);
        joint[ankle].y=std::max(joint[ankle].y,plant.y);
        Vec pole=mix(start.at[knee]-start.at[hip],up+out*.19f,gather);
        joint[knee]=jointIK(joint[hip],joint[ankle],pole,rig.span(hip,knee),rig.span(knee,ankle));
        Vec brace=joint[Chest]+out*.21f+up*(.415f+.033f*strain)+down.forward*.052f;
        joint[wrist]=mix(start.at[wrist],brace,gather);
        Vec bend=mix(start.at[elbow]-start.at[shoulder],out+down.forward*.43f,gather);
        joint[elbow]=jointIK(joint[shoulder],joint[wrist],bend,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        joint[elbow]=floorHinge(joint[shoulder],joint[wrist],joint[elbow],.098f);
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        pose.rotation[wrist]=blendBasis(start.rotation[wrist],pose.rotation[wrist],gather);
        pose.knuckles[side?1:0]=pose.rotation[wrist]*rig.handAxis(side);
    }
    return pose;
}
Pose Fight::pinPose(float age) const {
    const Fighter &owner=player[pin.owner],&down=player[1-pin.owner];
    const Rig &rig=rigs[owner.id];
    const Pose &start=owner.interrupted;
    Pose pose=start;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    Basis base=facing(pin.heading);
    float drop=ramp(2,Pin::entry,age),reach=ramp(1,Pin::entry-2,age);
    float strain=drop*sq(std::sin(age*.29f));
    joint[Root]=mix(start.at[Root],owner.pos+up*(.46f+.033f*strain),ramp(0,8,age));
    joint[Root].y=mix(start.at[Root].y,.46f+.033f*strain,drop);
    rotation[Root]=blendBasis(start.rotation[Root],base*pitch(.43f),drop);
    for(int bone:{Waist,Chest,Neck,Head}) {
        float lean=(bone==Waist?.94f:bone==Chest?1.28f:1.61f)-.092f*strain;
        rotation[bone]=blendBasis(start.rotation[bone],base*pitch(lean),reach);
        joint[bone]=joint[bone-1]+mix(start.at[bone]-start.at[bone-1],rotation[bone].y*rig.span(bone-1,bone),reach);
    }
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side,hip=Hip+side,knee=Knee+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=base.x*(foot?-1.f:1.f);
        float step=ramp(foot==owner.leadSide()/sideStride?0:5,Pin::entry,age);
        joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        rotation[ankle]=blendBasis(start.rotation[ankle],base*pitch(1.23f),step);
        Vec shoe=pin.destination+out*.34f-pin.heading*.39f;
        shoe.y=soleHeight(rotation[ankle],rig,foot);
        float lift=side==owner.leadSide()?.165f:.036f;
        joint[ankle]=mix(start.at[ankle],shoe,step)+up*(lift*std::sin(pi*step));
        Vec pole=mix(start.at[knee]-start.at[hip],pin.heading+out*.54f-up*.64f,step);
        joint[knee]=jointIK(joint[hip],joint[ankle],pole,rig.span(hip,knee),rig.span(knee,ankle));
        joint[knee]=floorHinge(joint[hip],joint[ankle],joint[knee],.094f);
        joint[shoulder]=joint[Chest]+mix(start.at[shoulder]-start.at[Chest],rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]),reach);
        joint[wrist]=mix(start.at[wrist],down.pose.at[Chest]+out*.167f+up*.182f,reach);
        Vec bend=mix(start.at[elbow]-start.at[shoulder],out*.78f-pin.heading,reach);
        joint[elbow]=jointIK(joint[shoulder],joint[wrist],bend,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        pose.grip[foot]=mix(start.grip[foot],.28f,reach);
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        rotation[wrist]=blendBasis(start.rotation[wrist],rotation[wrist],reach);
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
    }
    return pose;
}
int recoveryFrames(const Fighter &fighter) {
    const Doll &doll=fighter.doll;
    float height=std::max(0.f,doll.center.y-seatHeight(fighter));
    float speed=doll.velocity.y-.5f*gravity*stepTime;
    float entry=(speed+std::sqrt(sq(speed)+2*gravity*height))/gravity;
    int steps=int(std::ceil(entry/stepTime))+int(std::ceil(riseTime/stepTime));
    return (steps+slices-1)/slices;
}
void Fight::fall(int index,Vec impulse) {
    Fighter &fighter=player[index];
    Doll &doll=fighter.doll;
    doll={};doll.active=true;doll.start=fighter.pose;
    doll.center=doll.start.at[Root];
    doll.velocity=limit(flat(impulse)*.78f+flat(fighter.velocity)*.16f,1.58f)+up*std::min(0.f,impulse.y);
    doll.heading=fighter.forward;
    Vec across=cross(up,fighter.forward);
    float offset=dot(doll.start.at[Chest]-doll.center,across);
    const auto &received=trade.result!=Quiet&&trade.attacker!=index?trade:last;
    if(received.result==Knockout&&received.attacker!=index) offset+=dot(received.point-doll.center,across);
    float spin=std::clamp(1.6f*offset,-.39f,.39f);
    doll.aim=yaw(spin)*unit(-flat(impulse),fighter.forward);
    Vec spine=unit(doll.start.at[Neck]-doll.center,up);
    doll.angle=std::atan2(-dot(spine,doll.heading),spine.y);
    doll.angularSpeed=1.05f+length(doll.velocity)*.49f+.22f*std::abs(spin);
    doll.roll=std::clamp(dot(impulse,across)*.3f+.105f*fighter.stats().lead+spin,-.36f,.36f);
    for(int foot:{0,1}) {
        int side=foot*sideStride;
        doll.shoes[foot]=doll.start.at[Ankle+side];
        doll.hands[foot]=doll.start.at[Wrist+side];
        Vec swing=across*(spin*dot(doll.hands[foot]-doll.center,fighter.forward)*3.4f);
        doll.shoeSpeed[foot]=flat(fighter.velocity)*.18f+flat(doll.shoes[foot]-doll.center)*.38f;
        doll.handSpeed[foot]=impulse*.62f+swing;
    }
    fighter.move=Idle;fighter.fromClinch=false;fighter.stun=0;fighter.guardStun=0;fighter.velocity={};
    fighter.guarding=false;fighter.buffer=0;fighter.reactionAge=100;
}
void Fight::solveDoll(int index,Vec opponent) {
    Fighter &fighter=player[index];
    Doll &doll=fighter.doll;
    if(doll.ground>1.55f) return;
    doll.timer+=stepTime;
    float floor=seatHeight(fighter);
    if(doll.ground<0) {
        doll.velocity.y-=gravity*stepTime;
        doll.center+=doll.velocity*stepTime;
        if(doll.center.y<=floor) {
            doll.center.y=floor;doll.ground=0;doll.landed|=1u<<Root;
            fighter.body.load(Pelvis,std::min(23.f,sq(doll.velocity.y)*.58f));
            doll.velocity=flat(doll.velocity)*.38f;
        }
    } else {
        if(doll.rollTime>=0&&doll.rollTime<.49f) {
            float progress=ramp(0,.49f,doll.rollTime);
            doll.rollTime+=stepTime;
            Vec slide=doll.escape*(ramp(0,.49f,doll.rollTime)-progress);
            doll.center+=slide;
            for(int foot:{0,1}) {doll.shoes[foot]+=slide;doll.hands[foot]+=slide;}
        } else doll.ground+=stepTime;
        doll.velocity*=.927f;
        doll.center+=doll.velocity*stepTime;
    }
    if(!(doll.landed&(1u<<Chest))) {
        doll.angularSpeed+=(4.2f+4.4f*std::sin(doll.angle))*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
        if(doll.angle>reclined) {
            doll.angle=reclined;
            if(doll.ground>=0) {
                doll.landed|=1u<<Chest;
                fighter.body.load(Spine,std::min(16.f,sq(doll.angularSpeed)*.44f));
                doll.angularSpeed*=-.12f;
            }
        }
    } else {
        doll.angularSpeed+=((reclined-doll.angle)*214-doll.angularSpeed*24)*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
    }
    if(fighter.vitality>0&&doll.ground>.19f) fighter.face(opponent,.022f*ramp(.19f,.61f,doll.ground));
    else fighter.forward=unit(mix(doll.heading,doll.aim,ramp(0,.34f,doll.timer)),doll.aim);
    fighter.pos=limit(flat(doll.center),ringRadius);
    doll.center+=fighter.pos-flat(doll.center);
    Vec across=cross(up,fighter.forward);
    const Rig &rig=rigs[fighter.id];
    float scale=fighter.stats().height/1.8f;
    float buckle=ramp(.04f,.43f,doll.timer);
    float settle=ramp(-.01f,.47f,doll.ground);
    for(int foot:{0,1}) {
        int side=foot*sideStride;
        Vec out=foot?-across:across;
        bool lead=side==fighter.leadSide();
        float spread=(lead?.19f:.335f)+(foot?-1:1)*doll.roll*.16f;
        Vec shoe=fighter.pos+(out*spread+fighter.forward*(lead?.71f:.52f))*scale;
        shoe.y=rig.bind[Ankle+side].y;
        Vec hip=fighter.pose.at[Hip+side];
        float reach=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,Ankle+side);
        Vec relaxed=hip+unit(shoe-hip)*reach*(lead?.999f:.985f);
        shoe=mix(shoe,relaxed,settle);
        float heel=mix(shoe.y,.078f*scale,ramp(.24f,1.4f,doll.angle));
        integrate(doll.shoes[foot],doll.shoeSpeed[foot],shoe,330*buckle,20,heel);
        float reachSide=(lead?.275f:.455f)+(foot?-1:1)*doll.roll*.22f;
        Vec hand=fighter.pose.at[Shoulder+side]+out*reachSide+fighter.forward*(lead?.405f:-.039f);
        float wristHeight=fighter.id?.101f:.095f;
        hand.y=std::max(wristHeight,fighter.pose.at[Chest].y-.22f);
        Vec &wrist=doll.hands[foot],&speed=doll.handSpeed[foot];
        float vertical=speed.y;
        integrate(wrist,speed,hand,118*ramp(.01f,.26f,doll.timer),7,wristHeight);
        if(wrist.y<=wristHeight+.001f&&vertical<-.9f&&!(doll.landed&(1u<<(Wrist+side)))) {
            doll.landed|=1u<<(Wrist+side);
            fighter.body.load(sideSite(LWrist,side),std::min(18.f,sq(vertical)*.64f));
        }
    }
}
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Pose *standing) {
    const Doll &doll=fighter.doll;
    const Pose &start=doll.start;
    const Pose &guard=standing?*standing:start;
    Pose pose=start;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    float enter=ramp(0,.175f,doll.timer),rest=ramp(1.05f,reclined,doll.angle);
    float ground=standing?doll.ground:-1;
    float sit=ramp(.27f,.84f,ground),gather=ramp(.59f,1.06f,ground),rise=ramp(.97f,riseTime,ground);
    float rollPhase=std::sin(pi*sat(doll.rollTime/.49f))*doll.rollSign;
    float bodyRoll=doll.roll*std::sin(doll.angle)*(1-rest*.65f);
    float lean=mix(-doll.angle,.51f,sit)+.303f*std::abs(rollPhase);
    Basis base=facing(fighter.forward);
    float braceTurn=fighter.stats().lead*.49f*ramp(.31f,.67f,ground)*(1-ramp(.73f,1.08f,ground));
    Basis spine=base*pitch(lean)*yaw(bodyRoll*(1-sit)+1.36f*rollPhase+braceTurn)*roll(braceTurn*.72f);
    auto turn=[&](int bone,Basis goal) {return blendBasis(blendBasis(start.rotation[bone],goal,enter),guard.rotation[bone],rise);};
    joint[Root]=mix(doll.center+up*(.071f*sit+.221f*gather+.033f*std::abs(rollPhase))+fighter.forward*(.112f*gather)-base.x*(.124f*braceTurn),guard.at[Root],rise);
    rotation[Root]=turn(Root,base*pitch(lean*.69f)*yaw(bodyRoll*.5f+1.13f*rollPhase));
    rotation[Waist]=turn(Waist,spine);
    rotation[Chest]=turn(Chest,spine*pitch(.08f*(1-rest)+.13f*sit));
    rotation[Neck]=turn(Neck,spine*pitch(.235f-(fighter.id?.18f:.04f)*rest));
    rotation[Head]=turn(Head,spine*pitch(.32f-.297f*rest)*yaw(doll.roll*1.4f));
    for(int bone:{Waist,Chest,Neck,Head}) {
        int parent=bone-1;
        Vec initial=start.at[bone]-start.at[parent];
        Vec goal=rotation[bone].y*rig.span(bone,parent);
        joint[bone]=joint[parent]+mix(mix(initial,goal,enter),guard.at[bone]-guard.at[parent],rise);
    }
    if(joint[Head].y<.134f) {
        Vec neck=joint[Head]-joint[Neck];
        float lift=.134f-joint[Neck].y;
        joint[Head]=joint[Neck]+up*lift+unit(flat(neck),fighter.forward)*std::sqrt(std::max(0.f,length2(neck)-sq(lift)));
    }
    pose.expansion=guard.expansion*rise;
    for(int foot:{0,1}) {
        int side=foot*sideStride;
        int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        bool lead=side==fighter.leadSide();
        float hand=foot?-1.f:1.f;
        Vec out=base.x*hand;
        joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        float plant=lead?ramp(.32f,.68f,ground):ramp(.65f,1.10f,ground);
        Vec shoe=mix(doll.shoes[foot],guard.at[ankle],plant)+up*(.061f*std::sin(plant*pi));
        if(!lead) shoe+=out*(.093f*sq(std::sin(pi*plant)));
        shoe+=(up*.18f-fighter.forward*.23f)*std::abs(rollPhase);
        float open=sit*(1-rise);
        Vec pole=mix(start.at[knee]-start.at[hip],up*std::sin(doll.angle)+fighter.forward+out*((lead?.16f:.49f)+.82f*open),enter);
        if(!lead) pole=mix(pole,fighter.forward+out*.51f-up*.05f,ramp(.58f,.82f,ground));
        pole=mix(pole,guard.at[knee]-guard.at[hip],rise);
        float relax=ramp(.0f,.47f,doll.ground)*(1-plant);
        Basis sole=base*roll(-hand*(lead?.27f:.62f)*relax)*yaw(hand*(lead?.19f:.43f))*pitch(-std::max(0.f,doll.angle)*.82f);
        rotation[ankle]=blendBasis(blendBasis(start.rotation[ankle],sole,enter),guard.rotation[ankle],plant);
        float clearance=soleHeight(rotation[ankle],rig,foot);
        shoe.y=mix(std::max(shoe.y,clearance),clearance,relax);
        joint[knee]=jointIK(joint[hip],shoe,pole,rig.span(hip,knee),rig.span(knee,ankle));
        joint[knee]=followHinge(joint[hip],shoe,joint[knee],fighter.pose.at[knee],.032f);
        joint[ankle]=shoe;
        Vec initial=start.at[shoulder]-start.at[Chest];
        Vec socket=rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        joint[shoulder]=joint[Chest]+mix(mix(initial,socket,enter),guard.at[shoulder]-guard.at[Chest],rise);
        Vec brace=doll.center+out*.372f+fighter.forward*.061f;
        brace.y=.079f;
        if(!lead) {
            float reach=rig.span(shoulder,elbow)+rig.span(elbow,wrist)-.005f;
            float horizontal=std::sqrt(std::max(0.f,sq(reach)-sq(joint[shoulder].y-brace.y)));
            brace+=limit(flat(brace-joint[shoulder]),horizontal)-flat(brace-joint[shoulder]);
        }
        float release=lead?ramp(.45f,1.14f,ground):ramp(.72f,1.24f,ground);
        Vec goal=mix(doll.hands[foot],brace,lead?0.f:ramp(.26f,.54f,ground));
        goal=mix(goal,joint[Chest]+up*.28f+out*.13f,std::abs(rollPhase));
        Vec ready=joint[shoulder]+(guard.at[wrist]-guard.at[shoulder]);
        Vec handPoint=mix(goal,ready,release)+out*((lead?.139f:.277f)*std::sin(pi*release));
        Vec hinge=mix(start.at[elbow]-start.at[shoulder],out*.68f-up*.54f-fighter.forward*.28f,enter);
        hinge=mix(hinge,guard.at[elbow]-guard.at[shoulder],release);
        Vec bend=jointIK(joint[shoulder],handPoint,hinge,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        bend=followHinge(joint[shoulder],handPoint,bend,fighter.pose.at[elbow],.031f);
        joint[elbow]=floorHinge(joint[shoulder],handPoint,bend,fighter.id?.099f:.087f);
        joint[wrist]=handPoint;
        pose.grip[foot]=mix(mix(start.grip[foot],.2f,enter),guard.grip[foot],release);
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        Vec direction=unit(joint[wrist]-joint[wrist-1]);
        float nearFloor=1-ramp(.11f,.32f,joint[wrist].y);
        Vec outward=base.x*(side?-1.f:1.f);
        Vec fingers=unit(outward*.57f+fighter.forward*(side==fighter.leadSide()?.77f:-.77f)+up*.064f);
        Basis palm=jointFrame(fingers,-up)*jointFrame(rig.handAxis(side),rig.palm[side?1:0]).inverse();
        Basis hand=align(rotation[wrist]*rig.handAxis(side),direction)*rotation[wrist];
        Basis goal=turn(wrist,blendBasis(hand,palm,nearFloor));
        Basis previous=fighter.pose.rotation[wrist];
        float delta=std::max(length(goal.x-previous.x),length(goal.y-previous.y));
        rotation[wrist]=delta>.112f?blendBasis(previous,goal,.112f/delta):goal;
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
    }
    return pose;
}
}
