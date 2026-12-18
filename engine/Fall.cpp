#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"

namespace fl {
namespace {
float seatHeight(const Fighter &fighter) {
    if(fighter.doll.collapse==Collapse::Fold) return fighter.stats().height*.163f;
    if(fighter.doll.collapse==Collapse::Leg) return fighter.stats().height*.165f;
    if(fighter.doll.thrownBy!=Idle) return fighter.id?.152f:.195f;
    float recline=ramp(.96f,1.54f,fighter.doll.angle);
    float side=std::abs(fighter.doll.roll);
    if(fighter.id) return mix(.134f,.145f,recline)+.019f*side;
    return .190f+.022f*std::max(0.f,fighter.doll.roll);
}
constexpr float pinFootReach[]={.66f,.57f};
constexpr float backDepth=.169f;
constexpr float reclined=1.627f;
constexpr float braceStart=.48f,braceLift=rearPlant+.025f;
float postLimit(const Fighter &fighter,const Rig &rig,const Pose &pose,float loadArm,float palmHeight) {
    int rear=sideStride-fighter.leadSide();
    Vec offset=pose.rotation[Chest]*(rig.bind[Shoulder+rear]-rig.bind[Chest])-up*loadArm;
    Vec socket=shoulderSocket(pose,rig,rear,offset);
    Vec reach=fittedShoulder(fighter,rig,pose,rear,socket)-flat(fighter.doll.hands[rear/sideStride]);
    float vertical=std::sqrt(std::max(0.f,sq(fittedBack[fighter.id].arm-.012f)-length2(flat(reach))));
    return reach.y-palmHeight-vertical;
}
Vec fallHeading(const Doll &doll,float time) {
    return unit(mix(doll.heading,doll.aim,ramp(0,.34f,time)),doll.aim);
}
Basis trackWrist(Basis previous,Basis goal) {
    float delta=std::max(length(goal.x-previous.x),length(goal.y-previous.y));
    return delta>.112f?blendBasis(previous,goal,.112f/delta):goal;
}
void integrate(Vec &point,Vec &speed,Vec goal,float strength,float damping,float floor) {
    speed+=((goal-point)*strength-up*gravity-speed*damping)*stepTime;
    point+=speed*stepTime;
    if(point.y<floor) {
        point.y=floor;
        speed=flat(speed)*.91f;
    }
}
Vec hingeAtHeight(Vec root,Vec end,Vec hinge,float height) {
    Vec axis=unit(end-root);
    Vec center=root+axis*dot(hinge-root,axis);
    Vec normal=up-axis*axis.y;
    float radius=length(hinge-center);
    if(length2(normal)<1e-7f||radius<.0001f) return hinge;
    float lift=std::clamp((height-center.y)/(radius*length(normal)),-1.f,1.f);
    normal=unit(normal);
    Vec tangent=cross(axis,normal);
    if(dot(tangent,hinge-center)<0) tangent=-tangent;
    return center+(normal*lift+tangent*std::sqrt(1-sq(lift)))*radius;
}
Vec floorHinge(Vec root,Vec end,Vec hinge,float floor) {
    return hinge.y>=floor?hinge:hingeAtHeight(root,end,hinge,floor);
}
}
bool Fight::canPin(int index) const {
    const Fighter &owner=player[index],&down=player[1-index];
    return winner<0&&pin.owner<0&&tie.owner<0&&!owner.doll.active&&owner.move==Idle&&!owner.stun&&!owner.guardStun&&
        down.doll.canRoll()&&!down.doll.pinUsed&&down.doll.ground>=.08f&&down.vitality>0&&owner.body.can(Clinch,owner.leadSide())&&
        separation()<=1.34f&&dot(owner.forward,unit(down.pos-owner.pos))>.62f;
}
static void startRoll(Fighter &down,Vec axis,int lane) {
    Vec direction=cross(axis,up)*(lane==Far?-1.f:1.f);
    auto &doll=down.doll;
    doll.escape=limit(down.pos+direction*(down.id?.76f:.87f),ringRadius)-down.pos;
    doll.rollSign=dot(direction,cross(up,down.forward))>0?1.f:-1.f;
    doll.rollTime=0;
    down.buffer=0;
    down.balance=std::max(0.f,down.balance-12);
}

void Fight::groundInput() {
    for(int index:{0,1}) {
        Fighter &down=player[index],&owner=player[1-index];
        if(!down.doll.canRoll()) continue;
        int side=down.pressed&(Near|Far);
        if((side==Near||side==Far)&&(down.input&(Near|Far))!=(Near|Far)) {
            startRoll(down,axis,side);
            if(owner.pending>=Trip) owner.buffer=0;
        } else if(owner.buffer&&owner.pending>=Trip&&canPin(1-index)) {
            pin.owner=1-index;pin.origin=owner.pos;
            pin.heading=unit(flat(down.pose.at[Chest])-owner.pos,owner.forward);
            pin.destination=limit(flat(down.pose.at[Chest])-pin.heading*.30f,ringRadius);
            owner.interrupt();owner.velocity={};owner.balance=std::max(0.f,owner.balance-13);
            down.interrupted=down.pose;
            down.doll.pinUsed=true;
            report({Grabbed,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
        }
    }
}

void Fight::advancePin() {
    Fighter &owner=player[pin.owner],&down=player[1-pin.owner];
    for(auto &fighter:player) fighter.body.tick();
    bool settled=pin.age>=Pin::entry;
    bool pressing=settled&&(owner.input&Guard)&&owner.balance>0;
    auto release=[&](bool escaped) {
        pin.escaping=true;
        pin.age=std::min(pin.age,Pin::entry);
        if(escaped) startRoll(down,axis,pin.lane);
        report({escaped?Broken:Released,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
    };
    if(!pin.escaping&&pin.age>0) {
        if(!pin.lane&&(down.pressed&Throw)) {
            pin.lane=down.input&(Near|Far);
            if(pin.lane!=Far&&pin.lane!=Near)
                pin.lane=dot(down.pos,cross(axis,up))>0?Far:Near;
            if(!settled) release(true);
        }
        if(!pin.escaping&&pin.lane&&++pin.bridgeAge>=Pin::bridgeFrames) {
            bool match=(owner.input&(Near|Far))==pin.lane;
            if(!pin.posted&&pressing&&match&&owner.balance>=Pin::postCost) {
                owner.balance-=Pin::postCost;
                pin.posted=true;
                pin.bridgeAge=pin.lane=0;
            } else release(true);
        }
        if(!pin.escaping&&((owner.pressed&Throw)||pin.age>=Pin::limit||
                          (pin.age>=Pin::loose&&!pressing&&!pin.lane))) release(false);
        if(!pin.escaping&&pressing) {
            owner.balance=std::max(0.f,owner.balance-.17f);
            down.balance=std::max(0.f,down.balance-.28f);
            owner.regen=down.regen=32;
        }
    }
    for(int slice=0;slice<slices;slice++) {
        float age=pin.age+(pin.escaping?-1:1)*(slice+1.f)/slices;
        float lift=pin.lane&&!pin.escaping?(pin.lane==Far?-1.f:1.f):0.f;
        pin.bridge+=std::clamp(lift-pin.bridge,-.1f/slices,.1f/slices);
        pin.pressure+=std::clamp(float(pressing&&!pin.escaping)-pin.pressure,-.1f/slices,.1f/slices);
        owner.pos=mix(pin.origin,pin.destination,ramp(0,Pin::entry,age));
        down.pose=pinDefense(age);
        owner.pose=pinPose(age);
    }
    if(pin.escaping) {
        pin.releasing++;
        if(--pin.age<=0) {
            owner.stun=down.doll.rollTime>=0?12:4;
            owner.interrupt();
            owner.plant(separation(),true);
            pin={};
        }
    } else if(++pin.age==Pin::entry) {
        report({Pinned,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
    }
}
Pose Fight::pinDefense(float age) const {
    const Fighter &down=player[1-pin.owner];
    const Rig &rig=rigs[down.id];
    const Pose &start=down.interrupted;
    Pose pose=start;
    auto &joint=pose.at;
    float gather=ramp(1,18,age),drive=ramp(12,Pin::entry,age);
    float strain=drive*std::abs(pin.bridge)*(1-.28f*pin.pressure);
    Vec lateral=cross(up,down.forward);
    Vec driveSide=cross(axis,up);
    float across=dot(driveSide,lateral)*pin.bridge*drive;
    joint[Root]+=up*(strain*.110f)+driveSide*(.082f*pin.bridge*drive);
    Vec spine=start.at[Chest]-start.at[Root];
    float elevation=std::atan2(spine.y,length(flat(spine)));
    float rest=std::asin(std::clamp((backDepth+.009f*std::abs(across)-joint[Root].y)/length(spine),-1.f,1.f));
    float pressure=ramp(6,Pin::entry-2,age);
    Basis settle=turnAround(unit(cross(spine,up),lateral),(rest-elevation)*pressure);
    settle=turnAround(unit(settle*spine),.35f*across)*settle;
    for(int bone:{Waist,Chest,Neck,Head,Shoulder,RShoulder}) {
        joint[bone]=joint[Root]+settle*(start.at[bone]-start.at[Root]);
        pose.rotation[bone]=settle*start.rotation[bone];
    }
    pose.rotation[Head]=pose.rotation[Head]*pitch(.30f*gather)*yaw(.17f*strain);
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=lateral*(foot?-1.f:1.f);
        joint[hip]+=joint[Root]-start.at[Root];
        Vec plant=down.pos+down.forward*pinFootReach[foot]+out*.154f;
        pose.rotation[ankle]=blendBasis(start.rotation[ankle],facing(down.forward),gather);
        plant.y=soleHeight(pose.rotation[ankle],rig,foot);
        joint[ankle]=mix(start.at[ankle],plant,gather);
        joint[ankle].y=std::max(joint[ankle].y,plant.y);
        Vec pole=mix(start.at[knee]-start.at[hip],up+out*.19f,gather);
        joint[knee]=jointIK(joint[hip],joint[ankle],pole,rig.span(hip,knee),rig.span(knee,ankle));
        Vec brace=joint[Chest]+out*.405f+up*(.374f+.033f*strain)+down.forward*.042f;
        Vec bend=jointIK(joint[shoulder],brace,out+down.forward*.43f,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        auto arc=[&](Vec from,Vec to) {
            Vec normal=cross(from,to);
            float angle=std::atan2(length(normal),dot(from,to));
            return turnAround(unit(normal,up),angle*gather)*from;
        };
        joint[elbow]=joint[shoulder]+arc(start.at[elbow]-start.at[shoulder],bend-joint[shoulder]);
        joint[wrist]=joint[elbow]+arc(start.at[wrist]-start.at[elbow],brace-bend);
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int elbow=Elbow+side,wrist=Wrist+side;
        Basis offset=start.rotation[elbow].inverse()*start.rotation[wrist];
        pose.rotation[wrist]=pose.rotation[elbow]*partialRotation(offset,1-gather);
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
    Basis chest=down.pose.rotation[Chest];
    float drop=ramp(2,Pin::entry,age),reach=ramp(1,Pin::entry-2,age);
    float palmHeight=(down.id?.215f:.248f)+.30f*sq(reach)*(1-reach);
    float strain=drop*(std::abs(pin.bridge)-.52f*pin.pressure);
    float seated=(down.id?.404f:.439f)+.054f*strain;
    float rise=pin.escaping?std::sin(pi*drop)*ramp(0,7,pin.releasing):0.f;
    joint[Root]=mix(start.at[Root],owner.pos,ramp(0,8,age));
    joint[Root].y=mix(start.at[Root].y,seated,ramp(0,17,age));
    joint[Root]+=cross(axis,up)*(.056f*pin.bridge*drop)-pin.heading*(.085f*rise);
    rotation[Root]=blendBasis(start.rotation[Root],base*pitch(.43f),drop);
    auto clearance=[&](int side) {
        return start.at[Ankle+side].y-soleHeight(start.rotation[Ankle+side],rig,side!=0);
    };
    int stance=sideStride-owner.leadSide();
    if(clearance(stance)>clearance(owner.leadSide())+.003f) stance=owner.leadSide();
    float transfer=Pin::entry*(stance==owner.leadSide()?.53f:.42f);
    Vec feet=down.pos+down.forward*((pinFootReach[0]+pinFootReach[1])*.5f);
    float straddle=1-ramp(.10f,.185f,std::abs(dot(feet-pin.destination,base.x)));
    float width=.10f*straddle;
    float flare=straddle*(pin.escaping?1.6f:.8f)*(1-ramp(11,pin.escaping?20.f:17.f,age));
    float kneeTravel=.014f+straddle*(.007f+.009f*ramp(16,20,age));
    Vec support=start.at[Ankle+stance];
    Vec offset=rotation[Root]*(rig.bind[Hip+stance]-rig.bind[Root]);
    float span=rig.span(Hip+stance,Knee+stance)+rig.span(Knee+stance,Ankle+stance)-.006f;
    Vec stride=joint[Root]+offset-support;
    float reachLimit=std::sqrt(std::max(0.f,sq(span)-sq(stride.y)));
    joint[Root]-=(flat(stride)-limit(flat(stride),reachLimit))*(1-ramp(transfer,transfer+11,age));
    for(int bone:{Waist,Chest,Neck,Head}) {
        float lean=(bone==Waist?.94f:bone==Chest?1.28f:1.61f)-.092f*strain+.19f*rise;
        rotation[bone]=blendBasis(start.rotation[bone],base*pitch(lean),reach);
        joint[bone]=joint[bone-1]+unit(mix(start.at[bone]-start.at[bone-1],rotation[bone].y*rig.span(bone-1,bone),reach))*rig.span(bone-1,bone);
    }
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side,hip=Hip+side,knee=Knee+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=base.x*(foot?-1.f:1.f);
        float step=side!=stance?ramp(0,transfer,age):ramp(transfer,Pin::entry,age);
        joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        rotation[ankle]=blendBasis(start.rotation[ankle],base*pitch(1.23f),step);
        float lateral=dot(feet-pin.destination,out);
        float crowding=side==stance?ramp(.14f,.19f,lateral)*(1-ramp(.32f,.39f,lateral)):0;
        Vec shoe=pin.destination+out*(.34f+width+.23f*crowding)-pin.heading*.39f;
        shoe.y=soleHeight(rotation[ankle],rig,foot);
        float spread=dot(down.interrupted.at[Ankle+sideStride-side]-pin.destination,out);
        float sweep=width+(side==stance?.24f*crowding:.125f*straddle*ramp(.32f,.44f,spread));
        float lift=side!=stance?.105f:.060f;
        joint[ankle]=mix(start.at[ankle],shoe,step)+(up*lift+out*sweep)*std::sin(pi*step);
        joint[ankle].y=std::max(joint[ankle].y,shoe.y);
        float kneeArc=1.7f*crowding*(1-ramp(.50f,.90f,step));
        Vec pole=mix(start.at[knee]-start.at[hip],pin.heading+out*(.54f+flare+kneeArc)-up*((.64f+.50f*crowding)*drop),step);
        joint[knee]=jointIK(joint[hip],joint[ankle],pole,rig.span(hip,knee),rig.span(knee,ankle));
        float kneeFloor=owner.id?.096f:.103f;
        float load=ramp(13,Pin::entry,age);
        joint[knee]=hingeAtHeight(joint[hip],joint[ankle],joint[knee],mix(joint[knee].y,kneeFloor,load));
        joint[knee]=followHinge(joint[hip],joint[ankle],joint[knee],owner.pose.at[knee],kneeTravel);
        joint[knee]=floorHinge(joint[hip],joint[ankle],joint[knee],kneeFloor);
        joint[shoulder]=shoulderSocket(pose,rig,side,mix(start.at[shoulder]-start.at[Chest],rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]),reach));
        Vec hand=down.pose.at[Chest]+chest*Vec{foot?.124f:-.124f,-.083f,palmHeight};
        joint[wrist]=mix(start.at[wrist],hand,reach)+out*(rise*.108f);
        joint[wrist].y-=std::max(0.f,joint[wrist].y-joint[shoulder].y+.18f)*reach;
        float elbowSpace=lateral<0?1-ramp(.32f,.39f,-lateral):straddle;
        float room=side==stance?0.f:elbowSpace*ramp(3,11,age)*(1-ramp(13,19,age));
        Vec elbowPole=mix(out*.26f-chest.y,out-chest.y*.2f,room);
        Vec bend=mix(start.at[elbow]-start.at[shoulder],elbowPole,reach);
        joint[wrist]=elbowRoom(joint[shoulder],joint[wrist],rig.span(shoulder,elbow),rig.span(elbow,wrist),out);
        joint[elbow]=jointIK(joint[shoulder],joint[wrist],bend,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        joint[elbow]=followHinge(joint[shoulder],joint[wrist],joint[elbow],owner.pose.at[elbow],.018f);
        pose.grip[foot]=mix(start.grip[foot],.09f,reach);
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side,hand=side?1:0;
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
        Vec forearm=unit(joint[wrist]-joint[Elbow+side]);
        Vec fingers=unit(chest*Vec{hand?-.17f:.17f,1,-.21f});
        float extension=std::max(0.f,.15f-dot(forearm,fingers));
        Vec normal=chest.x*(hand?-.41f:.41f)-chest.z;
        Basis palm=jointFrame(fingers+forearm*extension,normal);
        rotation[wrist]=trackWrist(owner.pose.rotation[wrist],blendBasis(start.rotation[wrist],palm*rest.inverse(),reach));
        pose.knuckles[hand]=rotation[wrist]*rig.handAxis(side);
    }
    return pose;
}
static void landingLoad(Fighter &fighter,Site site,float amount) {
    if(fighter.doll.thrownBy!=Idle) {
        amount*=1-.45f*fighter.doll.brace;
        amount=std::min(amount,99.f-fighter.body.trauma[site]);
    }
    fighter.body.load(site,amount);
}
static void landThrow(Fight &fight,int index,int slice,float speed) {
    Fighter &fighter=fight.player[index];
    const Fighter &owner=fight.player[1-index];
    const Doll &doll=fighter.doll;
    Site site=pivotThrow(doll.thrownBy)?Spine:Pelvis;
    float load=doll.landingDamage*.55f*std::min(1.4f,sq(speed/3.8f));
    float damage=std::min(load*(1-.45f*doll.brace),std::max(0.f,fighter.vitality-1));
    landingLoad(fighter,site,load*.87f);
    landingLoad(fighter,sideSite(LShoulder,fighter.leadSide()),load*.70f);
    landingLoad(fighter,sideSite(LUpper,fighter.leadSide()),load*.49f);
    fighter.body.stress(.68f);
    fighter.vitality-=damage;
    fighter.balance=std::max(0.f,fighter.balance-(32.f-12.f*doll.brace)*speed/3.8f);
    fighter.regen=70;
    int riseSlices=int(std::ceil(riseTime/stepTime));
    int advantage=(riseSlices+slice)/slices-std::max(0,owner.remaining()-1);
    fight.report({Thrown,doll.thrownBy,Torso,1-index,0,advantage,damage,doll.landingImpulse,flat(doll.center),site});
}
void Fight::fall(int index,Vec impulse,Move thrownBy) {
    Fighter &fighter=player[index];
    Doll &doll=fighter.doll;
    bool rising=doll.active;
    Vec carried=doll.velocity;
    doll={};doll.active=true;doll.start=fighter.pose;
    doll.center=doll.start.at[Root];
    doll.thrownBy=thrownBy;
    doll.velocity=thrownBy!=Idle?impulse:limit(flat(impulse)*.78f+flat(fighter.velocity)*.16f,1.58f)+up*std::min(0.f,impulse.y);
    doll.heading=fighter.forward;
    Vec across=cross(up,fighter.forward);
    float offset=dot(doll.start.at[Chest]-doll.center,across);
    const auto &received=trade.result!=Quiet&&trade.attacker!=index?trade:last;
    if(rising) doll.velocity=carried;
    bool knockout=received.result==Knockout&&received.attacker!=index&&received.frame==frame;
    if(thrownBy==Idle&&(fighter.body.legsFailed()||(!rising&&knockout))) {
        if(fighter.body.legsFailed()) {
            doll.collapse=Collapse::Leg;
            doll.weakSide=fighter.body.recent>=RightThigh?sideStride:0;
        } else if(received.move==ShortKnee) {
            doll.collapse=Collapse::Fold;
            doll.weakSide=fighter.leadSide();
        }
        if(doll.collapse!=Collapse::None) {
            Vec toward=across*(doll.weakSide?-1.f:1.f);
            doll.velocity=-fighter.forward*std::clamp(-dot(doll.velocity,fighter.forward)*.32f,.12f,.44f);
            doll.velocity+=toward*(doll.collapse==Collapse::Leg?.46f:.12f);
        }
    }
    if(received.result==Knockout&&received.attacker!=index) offset+=dot(received.point-doll.center,across);
    float spin=std::clamp(1.6f*offset,-.39f,.39f);
    doll.aim=rising?fighter.forward:yaw(spin)*unit(-flat(impulse),fighter.forward);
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
    fighter.move=Idle;fighter.punches={};fighter.fromClinch=false;fighter.stun=0;fighter.guardStun=0;fighter.velocity={};
    fighter.guarding=false;fighter.buffer=0;fighter.reactionAge=100;
}
void Fight::solveDoll(int index,Vec opponent,int slice) {
    Fighter &fighter=player[index];
    Doll &doll=fighter.doll;
    if(doll.ground>1.55f) return;
    doll.timer+=stepTime;
    float floor=seatHeight(fighter);
    if(doll.ground<0) {
        if(doll.thrownBy!=Idle) {
            float intent=(fighter.input&Guard)?1.f:0.f;
            doll.brace+=std::clamp(intent-doll.brace,-stepTime*10,stepTime*10);
        }
        if(doll.collapse!=Collapse::None) {
            float brace=1-ramp(floor,floor+.22f,doll.center.y);
            doll.velocity.y*=1-11.f*brace*stepTime;
        }
        float height=std::max(0.f,doll.center.y-floor);
        float descent=.5f*gravity*sq(stepTime)-doll.velocity.y*stepTime;
        if(descent>=height) {
            float speed=std::sqrt(sq(doll.velocity.y)+2*gravity*height);
            float contact=std::clamp((speed+doll.velocity.y)/gravity,0.f,stepTime);
            float rebound=speed*(.105f-.045f*doll.brace);
            doll.landingImpulse=fighter.stats().kg*(speed+rebound);
            doll.center+=flat(doll.velocity)*contact;
            doll.center.y=floor;doll.ground=0;doll.landed|=1u<<Root;
            landingLoad(fighter,Pelvis,std::min(23.f,sq(speed)*.58f));
            if(doll.thrownBy!=Idle&&winner<0) landThrow(*this,index,slice,speed);
            Vec slide=flat(doll.velocity);
            doll.velocity=slide-limit(slide,(speed+rebound)*(.29f+.07f*doll.brace))+up*rebound;
            float remaining=stepTime-contact;
            doll.center+=doll.velocity*remaining-up*(.5f*gravity*sq(remaining));
            doll.velocity.y-=gravity*remaining;
        } else {
            doll.center+=flat(doll.velocity)*stepTime-up*descent;
            doll.velocity.y-=gravity*stepTime;
        }
    } else {
        if(doll.rollTime>=0&&doll.rollTime<rollDuration) {
            float progress=ramp(0,rollDuration,doll.rollTime);
            doll.rollTime+=stepTime;
            Vec slide=doll.escape*(ramp(0,rollDuration,doll.rollTime)-progress);
            doll.center+=slide;
            for(int foot:{0,1}) {doll.shoes[foot]+=slide;doll.hands[foot]+=slide;}
        } else doll.ground+=stepTime;
        Vec before=doll.velocity;
        doll.velocity.y-=gravity*stepTime;
        if(doll.center.y<=floor) doll.velocity-=limit(flat(before),.62f*gravity*stepTime);
        doll.center+=(before+doll.velocity)*(.5f*stepTime);
        if(doll.center.y<=floor) {
            doll.center.y=floor;
            doll.velocity.y=0;
        }
    }
    if(doll.collapse!=Collapse::None) {
        fighter.pos=limit(flat(doll.center),ringRadius);
        doll.center+=fighter.pos-flat(doll.center);
        return;
    }
    if(!(doll.landed&(1u<<Chest))) {
        if(pivotThrow(doll.thrownBy)&&doll.ground<0) {
            float time=(doll.velocity.y+std::sqrt(sq(doll.velocity.y)+2*gravity*(doll.center.y-floor)))/gravity;
            doll.angularSpeed=(reclined-doll.angle)/(time+stepTime);
        } else doll.angularSpeed+=(4.2f+4.4f*std::sin(doll.angle))*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
        if(doll.angle>reclined) {
            doll.angle=reclined;
            if(doll.ground>=0) {
                doll.landed|=1u<<Chest;
                landingLoad(fighter,Spine,std::min(16.f,sq(doll.angularSpeed)*.44f));
                doll.angularSpeed*=-.12f;
            }
        }
    } else {
        doll.angularSpeed+=((reclined-doll.angle)*214-doll.angularSpeed*24)*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
    }
    if(doll.thrownBy==Turn&&doll.ground>=braceStart&&doll.ground-stepTime<braceStart)
        doll.braceFacing=unit(opponent,fighter.forward);
    if(doll.ground>=rearPlant&&doll.ground-stepTime<rearPlant) doll.riseHeight=fighter.pose.at[Root].y;
    if(fighter.vitality>0&&doll.ground>.19f) {
        float track=1-ramp(.5f,bracePlant,doll.ground)+ramp(1.12f,1.37f,doll.ground);
        fighter.face(opponent,.022f*ramp(.19f,.55f,doll.ground)*track);
    } else fighter.forward=fallHeading(doll,doll.timer);
    fighter.pos=limit(flat(doll.center),ringRadius);
    doll.center+=fighter.pos-flat(doll.center);
    Vec across=cross(up,fighter.forward);
    const Rig &rig=rigs[fighter.id];
    float scale=fighter.stats().height/1.8f;
    float buckle=ramp(.04f,.43f,doll.timer);
    float settle=ramp(-.01f,.47f,doll.ground);
    for(int foot:{0,1}) {
        Vec &offset=doll.deflection[foot],&v=doll.deflectionSpeed[foot];
        v-=(offset*525.f+v*33.f)*stepTime;
        offset+=v*stepTime;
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
        Vec &ankle=doll.shoes[foot],&speed=doll.shoeSpeed[foot];
        unsigned planted=1u<<int(Ankle+side);
        if(!(doll.landed&planted)) {
            integrate(ankle,speed,shoe,330*buckle,20,heel);
            if(doll.ground>=0&&ankle.y<=heel+.002f&&speed.y<=0) doll.landed|=planted;
        }
        if(!lead&&fighter.vitality>0&&doll.ground>=bracePlant) {
            if(doll.ground-stepTime<bracePlant) doll.hands[foot]=fighter.pose.at[Wrist+side];
            continue;
        }
        float reachSide=(lead?.275f:.455f)+(foot?-1:1)*doll.roll*.22f;
        Vec hand=fighter.pose.at[Shoulder+side]+out*reachSide+fighter.forward*(lead?.405f:-.039f);
        float brace=doll.brace*(1-ramp(.05f,.33f,doll.ground));
        hand=mix(hand,fighter.pose.at[Shoulder+side]+(out*.43f+fighter.forward*.17f)*scale,brace);
        float wristHeight=fighter.id?.101f:.095f;
        hand.y=std::max(wristHeight,fighter.pose.at[Chest].y-.22f);
        integrate(doll.hands[foot],doll.handSpeed[foot],hand,118*ramp(.01f,.26f,doll.timer),7,wristHeight);
    }
}
static float handFloor(const Rig &rig,const Pose &pose,int hand) {
    float height=pose.at[Wrist+hand*sideStride].y-.035f;
    for(auto &part:handShape(rig,pose,hand)) height=std::min(height,std::min(part.from.y,part.to.y)-part.radius-.008f);
    return mix(height,pose.at[Wrist+hand*sideStride].y-.035f,pose.post[hand]);
}
void Fight::landHands(int index,const Pose &before) {
    Fighter &fighter=player[index];
    const Rig &rig=rigs[fighter.id];
    for(int hand:{0,1}) {
        int side=hand*sideStride,wrist=Wrist+side;
        unsigned flag=1u<<wrist;
        if((fighter.doll.landed&flag)||fighter.pose.at[wrist].y>.24f) continue;
        float height=handFloor(rig,fighter.pose,hand);
        if(height>.0005f) continue;
        float speed=(handFloor(rig,before,hand)-height)/stepTime;
        if(speed<=.9f) continue;
        fighter.doll.landed|=flag;
        landingLoad(fighter,sideSite(LWrist,side),std::min(18.f,sq(speed)*.64f));
    }
}
static void supportHands(Pose &pose,const Rig &rig) {
    bool adjusted=false;
    for(int hand:{0,1}) {
        int wrist=Wrist+sideStride*hand,elbow=wrist-1,shoulder=wrist-2;
        auto &joint=pose.at;
        if(joint[wrist].y>.24f) continue;
        float lift=.0003f-handFloor(rig,pose,hand);
        if(lift<=0) continue;
        joint[wrist].y+=lift;
        Vec pole=joint[elbow]-joint[shoulder];
        Vec bend=jointIK(joint[shoulder],joint[wrist],pole,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        joint[elbow]=floorHinge(joint[shoulder],joint[wrist],bend,.093f);
        adjusted=true;
    }
    if(adjusted) {
        Basis left=pose.rotation[Wrist],rightHand=pose.rotation[RWrist];
        rotateLimbs(pose,rig);
        pose.rotation[Wrist]=left;pose.rotation[RWrist]=rightHand;
        pose.knuckles[0]=left*rig.handAxis(0);pose.knuckles[1]=rightHand*rig.handAxis(sideStride);
    }
}
static Pose collapsePose(const Fighter &fighter,const Rig &rig) {
    const Doll &doll=fighter.doll;
    const Pose &start=doll.start;
    Pose pose=start;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    Basis base=facing(doll.heading);
    float scale=fighter.stats().height/1.8f;
    bool fold=doll.collapse==Collapse::Fold;
    float sign=doll.weakSide?-1.f:1.f;
    float time=doll.timer;
    float drop=sat((start.at[Root].y-doll.center.y)/std::max(.01f,start.at[Root].y-seatHeight(fighter)));
    float enter=ramp(0,.21f,time),settle=ramp(0,.32f,doll.ground);
    float lean=fold?.78f+.47f*drop+.498f*settle:.50f+.23f*drop-.19f*settle;
    float tip=fold?.09f+.16f*settle:.18f+.51f*drop+.77f*settle;
    Basis spine=base*roll(-sign*tip)*pitch(lean);
    joint[Root]=doll.center;
    rotation[Root]=blendBasis(start.rotation[Root],base*roll(-sign*tip*.42f)*pitch(.19f+.25f*drop),enter);
    for(int bone:{Waist,Chest,Neck,Head}) {
        float tuck=bone==Waist?-.16f:bone==Chest?.04f:.24f;
        rotation[bone]=blendBasis(start.rotation[bone],spine*pitch(tuck),enter);
        Vec offset=start.at[bone]-start.at[bone-1];
        joint[bone]=joint[bone-1]+unit(mix(offset,rotation[bone].y*rig.span(bone-1,bone),enter))*rig.span(bone-1,bone);
    }
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        bool weak=side==doll.weakSide;
        float hand=foot?-1.f:1.f;
        Vec out=base.x*hand;
        joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        float release=weak?ramp(.024f,.285f,time):ramp(.285f,.56f,time);
        bool under=weak||fold;
        Basis sole=base*yaw(hand*(under?.32f:.63f))*pitch(under?1.54f:-.46f);
        rotation[ankle]=blendBasis(start.rotation[ankle],sole,release);
        float floor=soleHeight(rotation[ankle],rig,foot);
        Vec shoe=joint[Root]+(out*(under?.224f:.37f)+base.z*(under?-.16f:.47f))*scale;
        shoe.y=floor;
        shoe=mix(start.at[ankle],shoe,release);
        shoe.y=std::max(floor,shoe.y)+.063f*std::sin(pi*release);
        Vec pole=mix(start.at[knee]-start.at[hip],base.z+out*(under?1.02f:.62f)+(under?-up:up)*.76f,release);
        Vec bend=jointIK(joint[hip],shoe,pole,rig.span(hip,knee),rig.span(knee,ankle));
        bend=followHinge(joint[hip],shoe,bend,fighter.pose.at[knee],.032f);
        joint[knee]=floorHinge(joint[hip],shoe,bend,(fold?.079f:.096f)*scale);
        joint[ankle]=shoe;
        Vec socket=rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        joint[shoulder]=shoulderSocket(pose,rig,side,mix(start.at[shoulder]-start.at[Chest],socket,enter));
        Vec guard=joint[Waist]+rotation[Waist]*Vec{hand*.092f,.033f,.20f}*scale;
        Vec brace=joint[Root]+(base.z*(fold?.73f:.37f)+out*(fold?.33f:.56f))*scale;
        brace.y=.066f*scale;
        float catchFall=ramp(fold?.22f:.11f,.49f,time);
        Vec goal=mix(guard,brace,catchFall*(weak||fold?1.f:0.f));
        Vec palm=mix(start.at[wrist],goal,ramp(.015f,.31f,time));
        Vec arm=mix(start.at[elbow]-start.at[shoulder],out-up*.69f-base.z*.42f,enter);
        bend=jointIK(joint[shoulder],palm,arm,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        bend=followHinge(joint[shoulder],palm,bend,fighter.pose.at[elbow],.032f);
        joint[elbow]=floorHinge(joint[shoulder],palm,bend,.093f*scale);
        joint[wrist]=palm;
        pose.grip[foot]=mix(start.grip[foot],weak||fold?.14f:.55f,ramp(.055f,.37f,time));
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        Vec out=base.x*(side?-1.f:1.f);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[side?1:0]);
        Basis prior=fighter.pose.rotation[wrist]*rest;
        Vec forearm=joint[wrist]-joint[wrist-1];
        Basis reach=align(prior.x,forearm)*prior;
        Basis palm=jointFrame(base.z+out*.42f,-up);
        Basis guide=blendBasis(reach,palm,1-ramp(.12f,.34f,joint[wrist].y));
        Basis goal=blendBasis(start.rotation[wrist],guide*rest.inverse(),enter);
        rotation[wrist]=trackWrist(fighter.pose.rotation[wrist],goal);
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
    }
    supportHands(pose,rig);
    return pose;
}
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Pose *standing) {
    const Doll &doll=fighter.doll;
    if(doll.collapse!=Collapse::None) return collapsePose(fighter,rig);
    const Pose &start=doll.start;
    const Pose &guard=standing?*standing:start;
    Pose pose=start;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    float enter=ramp(0,.175f,doll.timer),rest=ramp(1.05f,reclined,doll.angle);
    float ground=standing?doll.ground:-1;
    float sit=ramp(.27f,.76f,ground),gather=ramp(.59f,rearPlant,ground),rise=ramp(rearPlant,riseTime,ground);
    bool rolling=doll.rollTime>=0&&doll.rollTime<rollDuration;
    float rollPhase=std::sin(pi*ramp(0,rollDuration,doll.rollTime))*doll.rollSign;
    float reclinedRoll=rolling?1-ramp(.27f,.39f,ground):0.f;
    float bodyRoll=doll.roll*std::sin(doll.angle)*(1-rest*.65f);
    float lean=mix(-doll.angle,.26f+.44f*ramp(.86f,1.12f,ground),sit)+.303f*std::abs(rollPhase);
    Basis base=facing(fighter.forward);
    float sweepFold=0,remainingTurn=0;
    Basis torso=base;
    if(rolling&&doll.thrownBy==FootSweep) {
        float entry=doll.timer-doll.rollTime;
        Vec heading=fallHeading(doll,entry);
        float lag=std::atan2(dot(base.x,heading),dot(base.z,heading));
        remainingTurn=ramp(.08f,.49f,1-dot(heading,doll.aim));
        if(dot(cross(doll.aim,doll.heading),up)*doll.rollSign>0) {
            sweepFold=ramp(0,.50f,-dot(doll.heading,doll.aim))*(1-ramp(.26f,.34f,entry));
            base=base*yaw(lag*remainingTurn*sweepFold*(1-ramp(0,.40f,doll.rollTime)));
            torso=base;
        } else {
            float blocked=1-ramp(.07f,.28f,length(doll.escape));
            torso=base*yaw(lag*remainingTurn*blocked*.54f*(1-ramp(0,.28f,doll.rollTime)));
        }
    }
    float post=fighter.stats().lead*ramp(.32f,.61f,ground)*(1-ramp(rearPlant,1.24f,ground));
    float tilt=(.70f+.29f*gather)*post;
    Basis spine=torso*pitch(lean)*yaw(bodyRoll*(1-sit)+1.36f*rollPhase-.34f*post)*roll(tilt);
    auto turn=[&](int bone,Basis goal) {return blendBasis(blendBasis(start.rotation[bone],goal,enter),guard.rotation[bone],rise);};
    float drive=ramp(.54f,.85f,ground);
    Vec weight=fighter.forward*(.097f*drive)+base.x*((.082f*drive-.057f)*post);
    joint[Root]=mix(doll.center+up*(.071f*sit+.168f*drive)+weight,guard.at[Root],rise);
    rotation[Root]=turn(Root,base*pitch(lean*.69f)*yaw(bodyRoll*.5f+1.13f*rollPhase-.35f*post)*roll(.22f*tilt));
    float scale=fighter.stats().height/1.89f;
    if(rolling) {
        Basis hip=rotation[Root];
        float support=.193f+.026f*std::abs(hip.x.y)-.024f*hip.y.y-.050f*hip.z.y-.004f*hip.x.y;
        joint[Root].y=mix(joint[Root].y,scale*support,ramp(0,.14f,std::abs(rollPhase)));
    }
    if(doll.thrownBy!=Idle) {
        float upright=ramp(.29f,.67f,ground);
        joint[Root].y+=((fighter.id?.16f:.142f)-seatHeight(fighter))*upright*(1-rise);
        float rollLoad=ramp(0,.62f,std::abs(rollPhase));
        joint[Root].y=std::max(joint[Root].y,seatHeight(fighter)+rollLoad*(fighter.id?.016f:.003f));
    }
    if(doll.ground>=0&&lean<0) {
        float span=rig.span(Root,Waist)+rig.span(Waist,Chest);
        Vec offset=spine.y*span;
        float low=std::min((spine*(rig.bind[Shoulder]-rig.bind[Chest])).y,(spine*(rig.bind[RShoulder]-rig.bind[Chest])).y);
        float clearance=joint[Root].y+offset.y+low;
        float load=std::max(0.f,.139f*scale-clearance);
        spine=turnAround(base.x,load/span)*spine;
    }
    if(lean<0) {
        float span=rig.span(Root,Waist)+rig.span(Waist,Chest);
        float depth=doll.thrownBy==Idle?(fighter.id?.170f+.016f*std::abs(doll.roll):.147f):backDepth+.012f*std::abs(rollPhase);
        float correction=std::max(0.f,depth-joint[Root].y-spine.y.y*span);
        spine=turnAround(unit(cross(spine.y,up),base.x),correction/span)*spine;
    }
    rotation[Waist]=turn(Waist,spine);
    float settle=doll.thrownBy==Idle?ramp(.16f,.42f,doll.ground)*rest:0;
    float arch=fighter.id?0.f:.020f*settle;
    rotation[Chest]=turn(Chest,spine*pitch(.08f*(1-rest)+.13f*sit-arch));
    float tuckHead=doll.brace*(1-ramp(.03f,.35f,doll.ground));
    rotation[Neck]=turn(Neck,spine*roll(-.39f*tilt)*pitch(.235f-(fighter.id?.18f:.04f)*rest-(fighter.id?.65f:.54f)*settle+.19f*tuckHead));
    rotation[Head]=turn(Head,spine*roll(-.66f*tilt)*pitch(.32f-.297f*rest-(fighter.id?.495f:.31f)*settle+.32f*tuckHead)*yaw(doll.roll*1.4f+.24f*post));
    for(int bone:{Waist,Chest,Neck,Head}) {
        int parent=bone-1;
        Vec initial=start.at[bone]-start.at[parent];
        Vec goal=rotation[bone].y*rig.span(bone,parent);
        joint[bone]=joint[parent]+mix(mix(initial,goal,enter),guard.at[bone]-guard.at[parent],rise);
    }
    float postHeight=fighter.id?.0462f:.040f;
    float loadArm=.054f*ramp(.36f,.52f,ground)*(1-ramp(braceLift,1.17f,ground));
    if(ground>=bracePlant) {
        float adjust=joint[Root].y-mix(doll.riseHeight,guard.at[Root].y,rise);
        if(ground<rearPlant) {
            float gap=postLimit(fighter,rig,pose,loadArm,postHeight);
            adjust=.5f*(gap+std::sqrt(sq(gap)+sq(.026f)))*ramp(bracePlant,.65f,ground);
        }
        for(int bone:{Root,Waist,Chest,Neck,Head}) joint[bone].y-=adjust;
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
        float plant=lead?ramp(.29f,.605f,ground):ramp(.62f,rearPlant,ground);
        Vec shoe=mix(doll.shoes[foot],guard.at[ankle],plant);
        bool bracing=!lead&&doll.thrownBy==Turn&&ground>=braceStart;
        float stepLift=0;
        if(bracing&&plant<1) {
            Vec across=cross(up,doll.braceFacing)*hand;
            Vec offset=doll.shoes[foot]-doll.center;
            float crowd=ramp(.36f,.50f,dot(across,offset))*(1-ramp(0,.15f,dot(doll.braceFacing,offset)));
            Vec clear=(across*.53f+doll.braceFacing*.32f)*scale;
            clear+=out*std::max(0.f,.41f*scale-dot(clear,out));
            Vec travel=flat(clear-offset);
            float remainingPivot=ramp(.05f,.30f,-dot(out,doll.braceFacing));
            float step=ramp(braceStart,.64f,ground)*(1-.25f*ramp(.545f-.033f*remainingPivot,.65f,ground));
            float arc=crowd*ramp(.10f,.40f,length(travel))*std::sin(pi*ramp(.55f,.65f,ground));
            shoe+=travel*(crowd*step*(1-plant))+out*(.082f*arc);
            stepLift=.022f*arc*ramp(.565f,bracePlant,ground);
        }
        if(!lead) shoe+=out*(.119f*sq(std::sin(pi*plant)));
        float open=sit*(1-rise);
        Vec pole=mix(start.at[knee]-start.at[hip],up*std::sin(doll.angle)+fighter.forward+out*((lead?.16f:.49f)+.82f*open),enter);
        if(!lead) pole=mix(pole,fighter.forward+out*.24f+up*.17f,ramp(.54f,.79f,ground));
        shoe+=flat(doll.deflection[foot])*(1-plant);
        pole+=doll.deflection[foot]*3.5f;
        pole=mix(pole,guard.at[knee]-guard.at[hip],rise);
        float relax=ramp(.0f,.47f,doll.ground)*(1-plant);
        Basis sole=base*roll(-hand*(lead?.27f:.62f)*relax)*yaw(hand*(lead?.19f:.43f))*pitch(-std::max(0.f,doll.angle)*.82f);
        float heel=(lead?.24f:1.02f)*ramp(lead?.41f:.68f,lead?.63f:.90f,ground)*(1-ramp(1.06f,1.44f,ground));
        pose.forefoot[foot]=start.forefoot[foot]*(1-enter)+guard.forefoot[foot]*plant+heel;
        Basis raised=guard.rotation[ankle]*pitch(heel);
        Basis laid=partialRotation(sole*start.rotation[ankle].inverse(),enter)*start.rotation[ankle];
        rotation[ankle]=partialRotation(raised*laid.inverse(),plant)*laid;
        Vec pivot=ballPivot(fighter.id);
        shoe+=flat(guard.rotation[ankle]*pivot-raised*pivot)*plant;
        float clearance=soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]);
        shoe.y=mix(std::max(shoe.y,clearance),clearance,relax)+stepLift+(lead?.061f:.04f)*std::sin(plant*pi);
        if(rolling) {
            float fold=ramp(.025f,.95f,std::abs(rollPhase));
            Vec tuck=joint[hip]+(fighter.forward*.10f+up*.073f+out*.249f)*scale;
            tuck.y=std::max(clearance+.08f,tuck.y);
            shoe=mix(shoe,tuck,fold);
            pole=mix(pole,up+fighter.forward*.60f+out*.34f,fold);
        }
        bool carriedLeg=pivotThrow(doll.thrownBy)&&doll.ground<.25f;
        if(carriedLeg) shoe=freeAnkle(joint[hip],shoe,rig,side);
        joint[knee]=jointIK(joint[hip],shoe,pole,rig.span(hip,knee),rig.span(knee,ankle));
        Vec previous=fighter.pose.at[knee]-fighter.pose.at[hip];
        Vec carried=align(fighter.pose.at[ankle]-fighter.pose.at[hip],shoe-joint[hip])*previous;
        float travel=.011f+(lead?0.f:.013f*std::abs(post));
        if(carriedLeg) travel=std::min(travel,.078f*length(cross(unit(shoe-joint[hip]),carried)));
        joint[knee]=followHinge(joint[hip],shoe,joint[knee],joint[hip]+carried,travel);
        if(rolling&&lead&&doll.thrownBy==FootSweep) {
            Vec bend=joint[knee]-joint[hip];
            constexpr float travel=.037f;
            if(length2(bend-previous)>sq(travel)) {
                Vec thigh=unit(previous+limit(bend-previous,travel))*rig.span(hip,knee);
                float fold=1-ramp(.08f,.18f,length(shoe-joint[hip]));
                float lower=.022f*fold*ramp(travel,.055f,length(bend-previous));
                float height=std::max(clearance,shoe.y-lower);
                shoe=joint[hip]+align(bend,thigh)*(shoe-joint[hip]);
                joint[knee]=joint[hip]+thigh;
                shoe=hingeAtHeight(joint[hip],joint[knee],shoe,height);
            }
        }
        float kneeHeight=.084f*fighter.stats().height/1.8f;
        if(doll.thrownBy!=Idle) kneeHeight+=(fighter.id?.056f:.052f)*ramp(.58f,.85f,ground);
        joint[knee]=floorHinge(joint[hip],shoe,joint[knee],kneeHeight);
        if(doll.thrownBy!=Idle&&plant<1) {
            Vec shin=unit(shoe-joint[knee],-up);
            Vec toe=unit(rotation[ankle]*pivot);
            float projection=dot(shin,toe);
            float limit=std::clamp(projection,.025f,.928f);
            if(projection!=limit) {
                Vec front=unit(toe-shin*projection,fighter.forward);
                Vec target=shin*limit+front*std::sqrt(1-sq(limit));
                Basis adjust=partialRotation(align(toe,target),enter*(1-ramp(.76f,1.f,plant)));
                rotation[ankle]=adjust*rotation[ankle];
            }
            if(carriedLeg&&shoe.y>clearance+.06f) {
                Basis previousFoot=fighter.pose.rotation[ankle];
                Basis change=rotation[ankle]*previousFoot.inverse();
                float turn=std::acos(std::clamp(.5f*(change.x.x+change.y.y+change.z.z-1),-1.f,1.f));
                if(turn>.084f) rotation[ankle]=partialRotation(change,.084f/turn)*previousFoot;
            }
            if(projection!=limit||carriedLeg) {
                float bottom=soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]);
                float height=shoe.y+std::max(0.f,bottom-clearance);
                shoe.y=mix(height,bottom+shoe.y-clearance,relax);
                Vec guide=joint[knee]-joint[hip];
                joint[knee]=jointIK(joint[hip],shoe,guide,rig.span(hip,knee),rig.span(knee,ankle));
                joint[knee]=floorHinge(joint[hip],shoe,joint[knee],kneeHeight);
            }
        }
        joint[ankle]=shoe;
        Vec initial=start.at[shoulder]-start.at[Chest];
        Vec socket=rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        if(!lead) socket-=up*loadArm;
        joint[shoulder]=shoulderSocket(pose,rig,side,mix(mix(initial,socket,enter),guard.at[shoulder]-guard.at[Chest],rise));
        float release=lead?ramp(.19f,.62f,ground):ramp(braceLift,1.36f,ground);
        float plantHand=lead?0.f:ramp(.27f,bracePlant,ground);
        Vec brace=doll.center+(out*.555f-fighter.forward*.09f)*scale;
        if(bracing&&ground<bracePlant) {
            float angle=std::atan2(-dot(out,doll.braceFacing),dot(fighter.forward,doll.braceFacing));
            float remaining=std::clamp(angle-4.6f*(bracePlant-ground),0.f,.46f);
            float reach=remaining*ramp(braceStart,bracePlant,ground);
            brace+=(fighter.forward*.56f-out*.285f)*(reach*scale);
        }
        if(!lead&&ground>=bracePlant) brace=doll.hands[foot];
        brace.y=postHeight;
        Vec goal=mix(doll.hands[foot],brace,plantHand)+up*(plantHand*(1-plantHand)*.21f);
        Vec hinge=mix(start.at[elbow]-start.at[shoulder],out*.68f-up*.54f-fighter.forward*.28f,enter);
        if(!lead) hinge=mix(hinge,-fighter.forward-up*.4f-out*.12f,plantHand*(1-ramp(braceLift,1.19f,ground)));
        Vec tuck=mix(goal,joint[Chest]+up*.28f+out*.13f,std::abs(rollPhase));
        if(reclinedRoll>0&&hand==doll.rollSign) {
            float reach=sq(rollPhase);
            tuck+=(out*.30f-up*(.37f*reach))*(reach*reclinedRoll);
            if(sweepFold>0) {
                float lift=ramp(0,.075f,doll.rollTime)*(1-ramp(.09f,.23f,doll.rollTime));
                Vec arc=mix(up*.08f-fighter.forward*.15f,up*.25f,remainingTurn);
                float extend=ramp(.23f,.37f,doll.rollTime)*(1-ramp(.37f,rollDuration,doll.rollTime));
                tuck+=arc*(lift*sweepFold);
                tuck+=(out*(.19f*extend-.14f*reach)+up*(.17f*reach))*(remainingTurn*sweepFold);
            }
        } else if(reclinedRoll>0) {
            float fold=ramp(0,rollDuration*.5f,std::min(doll.rollTime,rollDuration-doll.rollTime));
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist);
            Vec carry=joint[Chest]+(up*.75f-out*.15f+fighter.forward*.48f)*span;
            Vec arc=(out*.55f+up*1.08f)*(span*fold*(1-fold));
            tuck=mix(tuck,mix(goal,carry,fold)+arc,reclinedRoll);
            hinge=mix(hinge,rotation[Chest].x*hand-rotation[Chest].y*.36f,fold*reclinedRoll);
        }
        if(!lead&&rolling&&hand==doll.rollSign&&doll.thrownBy!=FootSweep) {
            float reach=ramp(.31f,.39f,ground);
            float arc=ramp(0,.21f,doll.rollTime)*(1-ramp(.34f,rollDuration,doll.rollTime))*reach;
            tuck+=out*(.22f*arc*scale);
        }
        Vec ready=joint[shoulder]+(guard.at[wrist]-guard.at[shoulder]);
        if(lead) ready=mix(ready,joint[Head]+(fighter.forward*.31f+out*.13f-up*.065f)*scale,std::abs(post));
        if(lead) {
            float cover=ramp(.19f,.39f,ground)*(1-ramp(.39f,.70f,ground));
            Vec high=joint[shoulder]+rotation[Chest]*Vec{hand*.092f,-.17f,.295f}*scale;
            tuck=mix(tuck,high,cover);
        }
        Vec handPoint=mix(tuck,ready,release)+out*((lead?.091f:.087f)*std::sin(pi*release));
        if(!lead) {
            handPoint+=up*(.11f*std::sin(pi*ramp(braceLift,1.24f,ground)));
            handPoint+=fighter.forward*(.16f*std::sin(pi*ramp(braceLift,1.36f,ground)));
            if(ground>rearPlant&&ground<1.36f) {
                Vec pivot=fittedShoulder(fighter,rig,pose,side,joint[shoulder]);
                float reach=fittedBack[fighter.id].arm-.012f-.044f*ramp(rearPlant,1.20f,ground);
                Vec gap=handPoint-pivot;
                float excess=length(gap)-reach;
                handPoint-=unit(gap)*(.5f*(excess+std::sqrt(sq(excess)+sq(.016f)))*ramp(rearPlant,.993f,ground)*(1-ramp(1.22f,1.36f,ground)));
            }
        }
        if(rolling) {
            Vec delta=handPoint-joint[shoulder];
            float load=ramp(.02f,.46f,std::abs(rollPhase));
            float room=dot(delta,out);
            handPoint+=out*(.19f*load*(1-ramp(.07f,.26f,room)));
        }
        hinge=mix(hinge,guard.at[elbow]-guard.at[shoulder],release);
        if(lead) {
            float cover=ramp(.26f,.52f,ground)*(1-ramp(1.09f,1.33f,ground));
            Vec bend=rotation[Chest]*Vec{hand*.41f,-1.f,.19f};
            hinge=mix(hinge,bend,cover);
        }
        Vec bend=jointIK(joint[shoulder],handPoint,hinge,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        Vec path=handPoint-joint[shoulder];
        Vec prior=fighter.pose.at[elbow]-fighter.pose.at[shoulder];
        Vec rotated=align(fighter.pose.at[wrist]-fighter.pose.at[shoulder],path)*prior;
        float radius=length(cross(unit(path),bend-joint[shoulder]));
        bend=followHinge(joint[shoulder],handPoint,bend,joint[shoulder]+rotated,std::min(.031f,radius*.09f));
        float elbowFloor=(fighter.id?.099f:.087f)+.019f*(1-ramp(.13f,.21f,joint[shoulder].y));
        if(doll.thrownBy==Turn&&doll.ground<.22f) {
            float upper=rig.span(shoulder,elbow);
            Vec arm=unit(prior+limit(bend-joint[shoulder]-prior,stepTime*7.f))*upper;
            float height=std::min(upper,elbowFloor-joint[shoulder].y);
            if(arm.y<height) arm=unit(flat(arm),out)*std::sqrt(std::max(0.f,sq(upper)-sq(height)))+up*height;
            joint[elbow]=joint[shoulder]+arm;
            handPoint+=joint[elbow]-bend;
        } else joint[elbow]=floorHinge(joint[shoulder],handPoint,bend,elbowFloor);
        joint[wrist]=handPoint;
        float freeArm=lead?1.f:ramp(.11f,.24f,handPoint.y)*(1-ramp(.26f,braceStart,ground));
        if(freeArm>0) fitElbow(fighter,rig,pose,side,enter*freeArm);
        pose.grip[foot]=mix(mix(start.grip[foot],.2f,enter),guard.grip[foot],release);
        pose.grip[foot]*=1-plantHand*(1-release);
        pose.post[foot]=lead?0.f:ramp(.28f,.53f,ground)*(1-ramp(braceLift,1.16f,ground));
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        Vec direction=unit(joint[wrist]-joint[wrist-1]);
        float nearFloor=1-ramp(.11f,.32f,joint[wrist].y);
        Vec outward=base.x*(side?-1.f:1.f);
        Vec fingers=unit(outward*.57f+fighter.forward*(side==fighter.leadSide()?.77f:-.77f)+up*.064f);
        Vec normal=-up;
        if(side!=fighter.leadSide()&&ground>.26f) {
            float open=ramp(.26f,.46f,ground);
            fingers=unit(mix(fingers,outward+fighter.forward*.22f+up*.055f,open));
            if(ground>=bracePlant&&ground<1.17f) {
                Vec planted=unit(fighter.pose.knuckles[side?1:0]);
                fingers=unit(mix(planted,fingers,ramp(braceLift,1.17f,ground)));
            }
            normal=turnAround(fingers,(side?.11f:-.11f)*open)*normal;
        }
        Basis palm=jointFrame(fingers,normal)*jointFrame(rig.handAxis(side),rig.palm[side?1:0]).inverse();
        Basis hand=align(rotation[wrist]*rig.handAxis(side),direction)*rotation[wrist];
        Basis goal=turn(wrist,blendBasis(hand,palm,nearFloor));
        rotation[wrist]=trackWrist(fighter.pose.rotation[wrist],goal);
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
    }
    for(int side:{0,sideStride}) limitWrist(pose,fighter.pose,rig,side);
    supportHands(pose,rig);
    if(doll.thrownBy==Idle&&doll.ground>=0&&doll.ground<.55f) {
        float low=supportHeight(rig,fighter,pose);
        for(int foot:{0,1}) {
            int ankle=Ankle+foot*sideStride;
            low=std::min(low,joint[ankle].y-soleHeight(rotation[ankle],rig,foot)+.001f);
            low=std::min(low,handFloor(rig,pose,foot));
        }
        float correction=(.00065f-low)*(1-ramp(.48f,.55f,doll.ground));
        for(Vec &point:joint) point.y+=correction;
    }
    return pose;
}
}
