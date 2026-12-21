#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"
#include "Anatomy.hpp"

namespace fl {
namespace {
constexpr float airTwist=.70f,stiffTurn=1.75f;
constexpr float sideSeat[]={.21f,.17f};
constexpr float rollStart=1.f,rollPull=12.f;
float turnTo(Vec from,Vec to) {
    return std::atan2(dot(cross(from,to),up),dot(from,to));
}
float fallTurn(const Doll &doll) {
    return turnTo(doll.heading,doll.aim);
}
float airTurn(const Doll &doll) {
    return std::clamp(fallTurn(doll),-airTwist,airTwist);
}
bool knockedOut(const Fighter &fighter) {
    return fighter.vitality<=0&&fighter.doll.thrownBy==Idle&&fighter.doll.collapse==Collapse::None;
}
float outOnMat(const Fighter &fighter) {
    const Doll &doll=fighter.doll;
    return fighter.vitality<=0&&doll.thrownBy!=Idle?ramp(.27f,.72f,doll.ground):0.f;
}
bool knockedStiff(const Fighter &fighter) {
    return knockedOut(fighter)&&std::abs(fallTurn(fighter.doll))<=stiffTurn;
}
float rollLeft(const Fighter &fighter) {
    const Doll &doll=fighter.doll;
    if(!knockedStiff(fighter)) return 0;
    return doll.ground<0?fallTurn(doll)-airTurn(doll):turnTo(fighter.forward,doll.aim);
}
constexpr float seatLift=.030f;
float seatHeight(const Fighter &fighter) {
    if(fighter.doll.collapse==Collapse::Fold) return fighter.stats().height*.163f;
    if(fighter.doll.collapse==Collapse::Leg) return fighter.stats().height*.165f;
    if(fighter.doll.thrownBy==Sasae&&fighter.judoka()) return .204f;
    if(fighter.doll.thrownBy!=Idle) return fighter.id?.152f+seatLift*outOnMat(fighter):.195f;
    float recline=ramp(.96f,1.54f,fighter.doll.angle);
    float side=std::abs(fighter.doll.roll);
    float seat=fighter.id?mix(.134f,.145f,recline)+seatLift+.019f*side:.190f+.022f*std::max(0.f,fighter.doll.roll);
    float lying=std::sin(rollLeft(fighter));
    if(lying==0) return seat;
    return std::sqrt(sq(seat)*(1-sq(lying))+sq(fighter.id?sideSeat[1]:sideSeat[0])*sq(lying));
}
constexpr float backDepth=.169f;
constexpr float matLift=.033f;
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
struct Tip {
    Vec pivot,back;
    float radius,from,to,start;
    int rear;
    float progress(float angle) const {return sat((angle-start)/std::max(.05f,reclined-start));}
    float lean(float angle) const {return mix(from,to,progress(angle));}
    Vec center(float angle) const {
        float tilt=lean(angle);
        return pivot+(back*std::sin(tilt)+up*std::cos(tilt))*radius;
    }
};
Tip tipOver(const Doll &doll,float floor) {
    const Pose &start=doll.start;
    Tip tip;
    tip.back=-doll.aim;
    float raised=start.at[RAnkle].y-start.at[Ankle].y;
    tip.rear=std::abs(raised)>.08f?raised<0?sideStride:0:dot(start.at[RAnkle]-start.at[Ankle],tip.back)>0?sideStride:0;
    Vec reach=start.at[Root]-start.at[Ankle+tip.rear];
    float along=dot(reach,tip.back);
    tip.pivot=start.at[Root]-tip.back*along-up*reach.y;
    tip.radius=std::max(.01f,std::hypot(along,reach.y));
    tip.from=std::atan2(along,reach.y);
    tip.to=std::acos(std::clamp((floor-tip.pivot.y)/tip.radius,-1.f,1.f));
    Vec spine=unit(start.at[Neck]-start.at[Root],up);
    tip.start=std::atan2(-dot(spine,doll.heading),spine.y);
    return tip;
}
float rebound(float speed,float time) {
    for(int hop=0;hop<3;hop++) {
        speed*=.2f;
        float flight=2*speed/gravity;
        if(time<flight) return speed*time-.5f*gravity*sq(time);
        time-=flight;
    }
    return 0;
}
Basis trackWrist(Basis previous,Basis goal) {
    Basis change=goal*previous.inverse();
    float turn=std::acos(std::clamp(.5f*(change.x.x+change.y.y+change.z.z-1),-1.f,1.f));
    return turn>.112f?partialRotation(change,.112f/turn)*previous:goal;
}
void integrate(Vec &point,Vec &speed,Vec goal,float strength,float damping,float floor,float bounce=0) {
    speed+=((goal-point)*strength-up*gravity-speed*damping)*stepTime;
    point+=speed*stepTime;
    if(point.y<floor) {
        point.y=floor;
        speed=flat(speed)*.91f-up*(std::min(0.f,speed.y)*bounce);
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
using anatomy::degrees;
using anatomy::turnAbout;
using anatomy::humanArm;
using anatomy::humanWrist;
bool Fight::canPin(int index) const {
    const Fighter &owner=player[index],&down=player[1-index];
    return winner<0&&pin.owner<0&&tie.owner<0&&!owner.doll.active&&owner.move==Idle&&!owner.stun&&!owner.guardStun&&
        down.doll.canRoll()&&!down.doll.pinUsed&&down.doll.ground>=.08f&&down.vitality>0&&
        separation()<=1.34f&&dot(owner.forward,unit(down.pos-owner.pos))>.62f;
}
static bool startRoll(Fighter &down,const Fighter &owner,Vec axis,int lane) {
    Vec direction=cross(axis,up)*(lane==Far?-1.f:1.f);
    auto &doll=down.doll;
    float distance=down.id?.76f:.87f;
    bool shoulder=lane==Left||lane==Right;
    if(shoulder) {
        Vec offset=flat(owner.pos-down.pos);
        Vec toward=unit(offset,down.forward);
        Vec outside=cross(up,toward)*down.stats().lead;
        float turn=ramp(2.32f,1.06f,length(offset));
        direction=lane==Right?unit(toward*(1-.30f*turn)+outside*turn):-toward;
        distance=down.stats().height*(lane==Right?.79f-.30f*turn:.68f);
        Vec escape=limit(down.pos+direction*distance,ringRadius)-down.pos;
        if(dot(escape,direction)<.72f*distance||length(offset-closest(offset,{},escape))<std::min(.78f,length(offset))) return false;
        doll.start=down.pose;
    }
    doll.escape=limit(down.pos+direction*distance,ringRadius)-down.pos;
    doll.rollSign=shoulder?down.stats().lead:(dot(direction,cross(up,down.forward))>0?1.f:-1.f);
    doll.rollLane=lane;
    doll.rollTime=0;
    doll.rollBuffer=doll.tapWindow=doll.riseTap=0;
    doll.rising=true;
    down.buffer=0;
    down.balance=std::max(0.f,down.balance-12);
    return true;
}

void Fight::groundInput() {
    for(int index:{0,1}) {
        Fighter &down=player[index],&owner=player[1-index];
        Doll &doll=down.doll;
        if(!doll.active||down.vitality<=0||doll.rollTime>=0) continue;
        if(doll.rollBuffer>0) doll.rollBuffer--;
        int horizontal=down.pressed&(Left|Right);
        if((down.input|down.pressed)&(directions|attacks)) doll.rising=true;
        if(doll.tapWindow&&!--doll.tapWindow) doll.riseTap=0;
        if(horizontal==(Left|Right)) doll.riseTap=doll.tapWindow=0;
        else if(horizontal) {
            int lane=facingKeys(horizontal,dot(owner.pos-down.pos,axis)>0);
            if(doll.riseTap==lane&&doll.tapWindow) {
                doll.rollLane=lane;
                doll.rollBuffer=10;
                doll.riseTap=doll.tapWindow=0;
            } else {
                doll.riseTap=lane;
                doll.tapWindow=10;
            }
        }
        if(!doll.canRoll()) continue;
        if(doll.rollBuffer>0&&startRoll(down,owner,axis,doll.rollLane)) {
            if(isGrab(owner.pending)) owner.buffer=0;
            continue;
        }
        doll.rollBuffer=0;
        if(owner.buffer&&isGrab(owner.pending)&&canPin(1-index)) {
            pin.owner=1-index;pin.origin=owner.pos;
            Vec outside=cross(up,down.forward);
            if(dot(outside,owner.pos-down.pos)<0) outside=-outside;
            pin.heading=unit(-outside-down.forward*.256f);
            pin.destination=limit(down.pos+outside*.428f-down.forward*.259f,ringRadius);
            owner.interrupt();owner.velocity={};owner.balance=std::max(0.f,owner.balance-13);
            down.interrupted=down.pose;
            down.doll.pinUsed=true;
            report({Grabbed,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
        }
    }
}

static void supportHands(Pose &pose,const Rig &rig);
void Fight::advancePin() {
    Fighter &owner=player[pin.owner],&down=player[1-pin.owner];
    for(auto &fighter:player) fighter.body.tick();
    Pose initial[]={owner.pose,down.pose};
    bool settled=pin.age>=Pin::entry;
    bool pressing=settled&&(owner.input&Guard)&&owner.balance>0;
    auto release=[&](bool escaped) {
        pin.escaping=true;
        pin.age=std::min(pin.age,Pin::entry);
        if(escaped) startRoll(down,owner,axis,pin.lane);
        report({escaped?Broken:Released,Clinch,Torso,pin.owner,0,0,0,0,down.pose.at[Chest]});
    };
    if(!pin.escaping&&!pin.lane&&(down.pressed&Throw)) {
        pin.lane=down.input&(Near|Far);
        if(pin.lane!=Far&&pin.lane!=Near) pin.lane=dot(down.pos,cross(axis,up))>0?Far:Near;
    }
    if(!pin.escaping&&pin.age>0) {
        if(pin.lane&&!settled) release(true);
        if(!pin.escaping&&pin.lane&&++pin.bridgeAge>=Pin::bridgeFrames) {
            if(pin.postHeld(owner)) {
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
        Vec previous=owner.pos;
        Pose defense=pinDefense(age);
        jointLimits(down,rigs[down.id],defense,down.pose,initial[1]);
        down.pose=defense;
        Pose next=pinPose(age);
        jointLimits(owner,rigs[owner.id],next,owner.pose,initial[0]);
        supportHands(next,rigs[owner.id]);
        owner.pose=next;
        owner.pos=flat(owner.pose.at[Root])+flat(pin.origin-owner.interrupted.at[Root])*(1-ramp(0,Pin::entry,age));
        owner.velocity=(owner.pos-previous)/stepTime;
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
static float horizontalSpan(float length,float elevation) {
    return std::sqrt(std::max(0.f,sq(length)-sq(elevation)));
}
static Vec pinSide(const Pin &pin,const Fighter &down) {
    Vec lateral=cross(up,down.forward);
    return dot(lateral,pin.destination-down.pos)>0?lateral:-lateral;
}
Pose Fight::pinDefense(float age) const {
    const Fighter &owner=player[pin.owner],&down=player[1-pin.owner];
    const Rig &rig=rigs[down.id];
    const Pose &start=down.interrupted;
    Pose pose=start;
    auto &joint=pose.at;
    float drive=ramp(12,Pin::entry,age);
    float strain=drive*std::abs(pin.bridge)*(1-.28f*pin.pressure);
    Vec lateral=cross(up,down.forward),outside=pinSide(pin,down);
    Vec driveSide=cross(axis,up);
    float across=dot(driveSide,lateral)*pin.bridge*drive;
    joint[Root]+=up*(strain*.11f)+driveSide*(.082f*pin.bridge*drive);
    float pressure=ramp(5,Pin::entry-3,age);
    float cover=ramp(6,14,age)*(1-ramp(14,22,age));
    float sign=dot(outside,lateral);
    float spine=length(rig.bind[Neck]-rig.bind[Root]);
    float lift=std::asin(std::clamp((.308f+.028f*strain-joint[Root].y)/spine,-1.f,1.f));
    Basis supine=facing(down.forward);
    for(int bone:{Root,Waist,Chest,Neck,Head}) {
        Basis rest=supine*pitch(-pi*.5f+lift);
        if(bone==Chest) rest=rest*yaw(sign*.17f-.19f*across);
        if(bone==Neck) rest=supine*pitch(-1.90f)*roll(sign*.32f);
        if(bone==Head) rest=supine*pitch(-1.926f)*yaw(-sign*.31f)*roll(sign*.26f);
        pose.rotation[bone]=blendBasis(start.rotation[bone],rest,pressure);
    }
    seatSpine(rig,pose,{});
    for(int bone:{Waist,Chest,Neck,Head})
        joint[bone]=mix(start.at[bone]+joint[Root]-start.at[Root],joint[bone],ramp(0,7,age));
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        Vec out=lateral*(foot?-1.f:1.f);
        bool near=dot(out,outside)>0;
        float land=near?20.f:16.f;
        float gather=ramp(near?7.f:4.f,land,age);
        float pass=std::sin(pi*ramp(0,land,age));
        Vec clear=-outside*((near?.26f:.138f)*pass);
        Vec offset=pose.rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        joint[hip]=joint[Root]+mix(start.at[hip]-start.at[Root],offset,pressure);
        Vec plant=down.pos+down.forward*(near?0.54f:.441f)+out*(near?0.16f:.24f);
        pose.rotation[ankle]=blendBasis(start.rotation[ankle],supine,gather);
        pose.forefoot[foot]=start.forefoot[foot]*(1-gather);
        plant.y=soleHeight(pose.rotation[ankle],rig,foot,pose.forefoot[foot]);
        float arc=.042f*pass;
        joint[ankle]=mix(start.at[ankle],plant,gather)+clear-down.forward*(.23f*pass)+up*arc;
        joint[ankle].y=std::max(joint[ankle].y,plant.y);
        Vec pole=mix(start.at[knee]-start.at[hip],up+out*(near?-0.06f:.29f),gather)+clear*1.35f;
        joint[knee]=jointIK(joint[hip],joint[ankle],pole,rig.span(hip,knee),rig.span(knee,ankle));
    }
    Vec belt=down.pos+outside*.25f+up*(.614f+.045f*strain)+down.forward*((owner.judoka()?.076f:.018f)-.015f*strain);
    Vec collar=down.pos-outside*(down.id?.182f:.162f)-down.forward*.588f;
    collar.y=.565f+strain*.048f+(owner.id?.006f:0.f);
    auto frameArm=[&](Vec from,Vec to) {
        return partialRotation(align(from,to),ramp(4,18,age))*from;
    };
    for(int side:{0,sideStride}) {
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=lateral*(side?-1.f:1.f);
        bool near=dot(out,outside)>0;
        Vec rest=pose.rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        Vec pull=down.forward*(near?.099f:-.016f)+up*(near?.128f:.032f);
        Vec pivot=shoulderSocket(pose,rig,side,rest+pull*pressure);
        joint[shoulder]=joint[Chest]+mix(start.at[shoulder]-start.at[Chest],pivot-joint[Chest],pressure);
        float span=rig.span(shoulder,elbow);
        Vec brace;
        if(near) {
            brace=unit(out*.16f+up*.27f+down.forward)*span;
        } else {
            float seat=.392f+(down.id?.006f:0.f)+.044f*strain;
            float height=std::clamp(seat-joint[shoulder].y,-span,span);
            brace=unit(out*2.8f+down.forward)*horizontalSpan(span,height)+up*height;
        }
        Vec upper=frameArm(start.at[elbow]-start.at[shoulder],brace);
        float low=std::min(start.at[elbow].y,.088f)-joint[shoulder].y;
        if(upper.y<low) upper=unit(flat(upper),out)*horizontalSpan(span,low)+up*low;
        joint[elbow]=joint[shoulder]+upper;
        Vec post=(near?belt:collar)-joint[shoulder]-brace;
        if(near) post=mix(post,unit(-out*.76f+up*.31f+down.forward*.87f)*length(post),cover);
        Vec lower=frameArm(start.at[wrist]-start.at[elbow],post);
        float flex=std::acos(std::clamp(dot(unit(upper),unit(lower)),-1.f,1.f));
        float space=down.judoka()?2.11f:2.25f;
        if(flex>space) lower=partialRotation(align(lower,upper),(flex-space)/flex*ramp(2,12,age))*lower;
        joint[wrist]=joint[elbow]+lower;
    }
    rotateLimbs(pose,rig);
    for(int hand:{0,1}) {
        int side=hand*sideStride,elbow=Elbow+side,wrist=Wrist+side;
        Basis offset=start.rotation[elbow].inverse()*start.rotation[wrist];
        pose.rotation[wrist]=pose.rotation[elbow]*partialRotation(offset,1-ramp(3,17,age));
        Vec out=lateral*(hand?-1.f:1.f);
        bool near=dot(out,outside)>0;
        Vec fingers=near?unit(up*.16f+out*.96f-down.forward*.25f):unit(-out*.89f+up*.55f-down.forward*.32f);
        Vec normal=near?unit(out*.12f+up*.12f-down.forward):unit(-out-up*.6f-down.forward*.28f);
        if(near) fingers=unit(mix(fingers,-out*.68f+up*.15f+down.forward*.68f,cover));
        float engage=ramp(6,Pin::entry,age);
        Basis palm=jointFrame(fingers,normal)*jointFrame(rig.handAxis(side),rig.palm[hand]).inverse();
        pose.rotation[wrist]=partialRotation(palm*pose.rotation[wrist].inverse(),engage)*pose.rotation[wrist];
        pose.grip[hand]=mix(start.grip[hand],near?.48f:.11f,engage);
        pose.knuckles[hand]=pose.rotation[wrist]*rig.handAxis(side);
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
    Basis base=facing(pin.heading),kneeling=base*pitch(1.101f);
    float drop=ramp(2,Pin::entry,age),reach=ramp(1,Pin::entry-2,age);
    Vec away=pinSide(pin,down);
    float turn=dot(cross(up,down.forward),away);
    float strain=drop*(std::abs(pin.bridge)-.52f*pin.pressure);
    float floor=owner.id?.093f:.101f;
    float femur=rig.span(Hip,Knee);
    float seated=floor+horizontalSpan(femur,femur*(owner.judoka()?.365f:.45f))-(kneeling*(rig.bind[Hip]-rig.bind[Root])).y;
    float leaving=pin.escaping?ramp(0,7,pin.releasing):0.f;
    auto clearance=[&](int side) {
        return start.at[Ankle+side].y-soleHeight(start.rotation[Ankle+side],rig,side!=0,start.forefoot[side!=0]);
    };
    int stance=sideStride-owner.leadSide();
    if(clearance(stance)>clearance(owner.leadSide())+.003f) stance=owner.leadSide();
    constexpr float transfer=4,land=16.8f,flight=land-transfer;
    Vec support=start.at[Ankle+stance];
    float span=rig.span(Hip+stance,Knee+stance)+rig.span(Knee+stance,Ankle+stance)-.006f;
    auto hips=[&](float t) {
        t=std::clamp(t,0.f,float(Pin::entry));
        float g=gravity/sq(float(ticksPerSecond));
        float push=std::min(t,transfer);
        float air=std::clamp(t-transfer,0.f,flight);
        float rest=std::max(0.f,t-land);
        float absorb=rest*(1-.5f*rest/(Pin::entry-land));
        float travel=(.5f*sq(push)/transfer+air+absorb)/(.5f*(Pin::entry+flight));
        float weight=ramp(2,Pin::entry,t);
        Vec point=mix(start.at[Root],pin.destination+up*(seated+.065f*strain),travel);
        point.y+=.5f*g*(travel*flight*(Pin::entry-transfer)-sq(air)-2*flight*absorb);
        point+=(away*.10f-pin.heading*(.065f*leaving))*std::sin(pi*weight);
        point+=cross(axis,up)*(.056f*pin.bridge*weight);
        Basis heading=blendBasis(start.rotation[Root],kneeling,weight);
        Vec offset=heading*(rig.bind[Hip+stance]-rig.bind[Root]);
        Vec stride=point+offset-support;
        Vec allowed=limit(flat(stride),horizontalSpan(span,stride.y));
        point-=(flat(stride)-allowed)*(1-ramp(transfer,transfer+4,t));
        return point;
    };
    Vec touchdown[2],seat[2];
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side;
        Vec out=base.x*(foot?-1.f:1.f);
        Vec offset=kneeling*(rig.bind[hip]-rig.bind[Root]);
        Vec finalHip=pin.destination+up*seated+offset;
        Vec spread=unit(pin.heading*.08f+out);
        if(dot(out,down.forward)<0) spread=unit(spread+pin.heading*.84f);
        float reach=horizontalSpan(rig.span(hip,Knee+side),finalHip.y-floor);
        touchdown[foot]=flat(finalHip)+up*floor+spread*reach;
        seat[foot]=touchdown[foot]-offset;
    }
    joint[Root]=hips(age);
    if(pin.pressure>0||pin.bridge!=0) {
        Vec basePoint=pin.destination+up*seated;
        Vec hinge=unit(seat[1]-seat[0],base.x);
        Vec center=seat[0]+hinge*dot(basePoint-seat[0],hinge);
        Vec reach=joint[Root]+pin.heading*(0.031f*pin.pressure)-center;
        Vec loaded=center+unit(reach-hinge*dot(reach,hinge),up)*length(basePoint-center);
        joint[Root]=mix(joint[Root],loaded,ramp(15,Pin::entry,age));
    }
    rotation[Root]=blendBasis(start.rotation[Root],kneeling,drop);
    for(int bone:{Waist,Chest,Neck,Head}) {
        float lean=bone==Waist?1.405f:bone==Chest?1.708f:bone==Neck?1.259f:.831f;
        if(owner.judoka()) lean-=bone==Waist?.11f:bone==Chest?.015f:0;
        if(bone==Neck||bone==Head) lean-=.402f*ramp(12,19,age);
        lean-=0.18f*strain*ramp(15,Pin::entry,age);
        lean+=.042f*strain+.19f*leaving*std::sin(pi*drop);
        Basis body=base*roll((turn*.234f+pin.bridge*0.036f)*(bone==Waist?.37f:1.f));
        if(bone==Neck||bone==Head) body=body*yaw(turn*(bone==Neck?.077f:.22f));
        rotation[bone]=blendBasis(start.rotation[bone],body*pitch(lean),reach);
    }
    seatSpine(rig,pose,{});
    for(int bone:{Waist,Chest,Neck,Head}) joint[bone]=mix(start.at[bone],joint[bone],ramp(0,6,age));
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side,hip=Hip+side,knee=Knee+side;
        Vec out=base.x*(foot?-1.f:1.f);
        float begin=side==stance?transfer:0.f;
        float progress=sat((age-begin)/(Pin::entry-begin)),edge=std::min(progress,1-progress);
        constexpr float corner=.20f;
        float portion=(edge<corner?sq(edge)/(2*corner):edge-corner*.5f)/(1-corner);
        float step=progress<.5f?portion:1-portion,arc=std::sin(pi*step);
        Vec localHip=rig.bind[hip]-rig.bind[Root];
        joint[hip]=joint[Root]+rotation[Root]*localHip;
        float thigh=rig.span(hip,knee),shin=rig.span(knee,ankle);
        if(step<=0) {
            joint[ankle]=start.at[ankle];
            joint[knee]=jointIK(joint[hip],joint[ankle],start.at[knee]-start.at[hip],thigh,shin);
            continue;
        }
        Vec finalHip=pin.destination+up*seated+kneeling*localHip;
        Vec landing=touchdown[foot];
        float tuck=dot(out,down.forward)<0?1.04f:0.98f;
        Basis shoe=base*pitch(tuck);
        pose.forefoot[foot]=mix(start.forefoot[foot],tuck,step);
        rotation[ankle]=partialRotation(shoe*start.rotation[ankle].inverse(),step)*start.rotation[ankle];
        float heel=soleHeight(shoe,rig,foot,tuck);
        Vec heelBack=unit(out*.09f-pin.heading);
        Vec finalFoot=flat(landing)+heelBack*horizontalSpan(shin,heel-floor)+up*heel;
        if(step>=1) {
            joint[ankle]=finalFoot;
            Vec bend=jointIK(joint[hip],joint[ankle],landing-joint[hip],thigh,shin);
            joint[knee]=floorHinge(joint[hip],joint[ankle],bend,floor);
            continue;
        }
        Vec startFoot=start.at[ankle],startKnee=start.at[knee],startHip=start.at[hip];
        if(side==stance) {
            Basis heading=blendBasis(start.rotation[Root],kneeling,ramp(2,Pin::entry,transfer));
            startHip=hips(transfer)+heading*localHip;
            startKnee=jointIK(startHip,startFoot,startKnee-start.at[hip],thigh,shin);
        }
        auto carry=[&](Vec from,Vec to) {return partialRotation(align(from,to),step)*from;};
        Vec upper=carry(startKnee-startHip,landing-finalHip);
        upper=unit(upper+away*(.05f*arc))*thigh;
        float lift=std::clamp(upper.y,floor-joint[hip].y,thigh);
        joint[knee]=joint[hip]+up*lift+unit(flat(upper),out)*horizontalSpan(thigh,lift);
        Vec from=unit(flat(startFoot-startKnee),-owner.forward);
        float angle=std::atan2(dot(cross(from,heelBack),up),dot(from,heelBack));
        if(dot(from,heelBack)<-.47f&&dot(yaw(angle*.5f)*from,down.forward)<0) angle-=std::copysign(2*pi,angle);
        Vec direction=yaw(angle*(step+.10f*arc))*from;
        Vec goal=mix(startFoot,finalFoot,step)+(away*.12f+down.forward*.11f)*arc;
        direction=unit(mix(direction,unit(flat(goal-joint[knee]),direction),.18f*arc),direction);
        Vec lower=carry(startFoot-startKnee,finalFoot-landing);
        float supportHeight=soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]);
        float minHeight=supportHeight+std::max(0.f,clearance(side))*(1-step)+.085f*arc;
        float height=std::clamp(std::max(minHeight-joint[knee].y,lower.y),-shin,shin);
        joint[ankle]=joint[knee]+up*height+direction*horizontalSpan(shin,height);
    }
    int farSide=turn>0?sideStride:0;
    Vec neck=down.pose.at[Neck],blade=down.pose.at[Shoulder+farSide];
    Vec under=neck+away*.242f-down.forward*.095f;
    under.y=.145f+strain*.046f;
    Vec along=unit(away*1.32f-down.forward);
    Vec lock=mix(neck,blade,.66f)+along*.099f-away*(owner.id?.053f:.017f)-down.forward*.008f;
    lock.y=.058f+std::max(-.006f,strain*.038f);
    float open=ramp(0,17,age),thread=ramp(13,21,age);
    float arc=std::sin(pi*sat(age/Pin::entry));
    for(int hand:{0,1}) {
        int side=hand*sideStride,shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec out=base.x*(hand?-1.f:1.f);
        bool high=dot(out,down.forward)<0;
        Vec reachOut=rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        if(high) {
            reachOut+=away*.164f-up*.251f-down.forward*.156f;
            reachOut=mix(reachOut,under-joint[Chest]+away*.04f,thread*.95f);
            reachOut+=away*((owner.id?.059f:.119f)+.161f*thread)-down.forward*(.046f+(owner.id?.175f:.218f)*thread);
            if(owner.judoka()) reachOut+=(away*.26f-down.forward*.118f-up*.3f)*thread;
        } else {
            reachOut+=down.forward*(.243f+(owner.id?.245f:.305f)*thread)-up*.405f-away*(owner.id?.375f:.47f);
            if(owner.judoka()) reachOut-=(away*.16f+up*.34f)*thread;
        }
        Vec offset=mix(start.at[shoulder]-start.at[Chest],reachOut,reach);
        joint[shoulder]=fittedShoulder(owner,rig,pose,side,shoulderSocket(pose,rig,side,offset));
        float close=ramp(high?14:13,Pin::entry,age);
        Vec anchor=lock-down.forward*(.039f*thread);
        if(high) anchor+=(away*(owner.judoka()?.119f:.068f)-down.forward*(owner.judoka()?.102f:.057f))*thread;
        else anchor+=up*(owner.id?.061f:.032f)-along*(owner.id?.185f:.174f)-away*((owner.judoka()?.084f:.008f)+.024f*down.id)*thread;
        Vec path=down.pos+away*(high?.341f:-.557f)+down.forward*(high?-.662f:-.107f)+up*(high?.168f:.223f);
        Vec middle=mix(start.at[wrist],path,open)+away*((high?.105f:-.085f)*std::sin(pi*open));
        Vec pole;
        if(high) {
            Vec entry=under+away*.066f;
            entry.y=.168f+.038f*strain;
            middle=mix(middle,entry,ramp(11,17,age));
            pole=under-joint[shoulder]+away*.132f+down.forward*.044f+(away*.093f-down.forward*.147f)*thread;
        } else {
            Vec wrap=down.pos-away*.393f+down.forward*(.098f*thread-.065f)+up*.241f;
            pole=mix(-away*.52f+down.forward*.44f-up*.185f,(wrap-joint[shoulder])*2,ramp(11,20,age)*.94f);
        }
        Vec bend=mix(start.at[elbow]-start.at[shoulder],pole,reach);
        Vec target=mix(middle,anchor,close)+up*(.052f*std::sin(pi*open)+.039f*std::sin(pi*close));
        target+=away*((high?.106f:-.14f)*arc);
        target+=up*((high?-.016f:.028f)*std::sin(pi*close));
        float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist);
        if(owner.judoka()) {
            Vec brace=down.pos+away*(high?.278f:-.308f)-down.forward*(high?.716f:.171f)+up*(high?.253f:.305f);
            Vec hinge=joint[shoulder]+unit(brace-joint[shoulder])*upper;
            Vec goal=high?anchor:down.pos-away*.346f-down.forward*.267f+up*.064f;
            Vec contact=hinge+unit(goal-hinge)*lower;
            target=mix(target,contact,close);
            bend=mix(bend,hinge-joint[shoulder],close);
        }
        if(arc>.001f) target=softenReach(joint[shoulder],target,upper+lower+.001f-(high?.037f:.007f)*arc,.085f*arc);
        joint[wrist]=elbowRoom(joint[shoulder],target,upper,lower,out);
        joint[elbow]=jointIK(joint[shoulder],joint[wrist],bend,upper,lower);
        joint[elbow]=followHinge(joint[shoulder],joint[wrist],joint[elbow],owner.pose.at[elbow],.018f);
        float curl=owner.id?(high?.08f:.644f):(high?.096f:.118f);
        pose.grip[hand]=mix(mix(start.grip[hand],.12f,reach),curl,close);
    }
    rotateLimbs(pose,rig);
    for(int hand:{0,1}) {
        int side=hand*sideStride,wrist=Wrist+side,elbow=Elbow+side;
        bool high=dot(base.x*(hand?-1.f:1.f),down.forward)<0;
        Vec toward=unit(flat(joint[Wrist+sideStride-side]-joint[wrist]),high?-along:along);
        Vec crosswise=cross(high?toward:-toward,up);
        Vec grip=toward;
        if(owner.id) grip+=up*(high?-.234f:.242f)+crosswise*(high?-.312f:.272f);
        else grip+=up*(high?-.309f:.342f)+crosswise*(high?-.006f:.139f);
        float twist=owner.id?(high?.38f:.141f):(high?.05f:-.055f);
        Vec normal=(high?up:-up)+crosswise*twist;
        if(!high&&owner.judoka()) {
            grip=-down.forward-away*.19f-up*.62f;
            normal=away*.56f+down.forward*.62f-up;
        }
        Vec forearm=unit(joint[wrist]-joint[elbow]);
        Vec fingers=unit(mix(forearm,unit(grip),thread));
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
        Basis palm=jointFrame(fingers,normal)*rest.inverse();
        Basis initial=start.rotation[elbow].inverse()*start.rotation[wrist];
        Basis target=rotation[elbow].inverse()*palm;
        rotation[wrist]=rotation[elbow]*partialRotation(target*initial.inverse(),reach)*initial;
        pose.knuckles[hand]=rotation[wrist]*rig.handAxis(side);
    }
    if(thread>0) {
        Vec a=down.pose.at[Elbow+farSide],b=down.pose.at[Wrist+farSide],c=down.pose.fist(farSide);
        Basis throat=rotation[Neck],skull=rotation[Head];
        float correction=0,maximum=thread*.429f;
        for(int step=0;step<4&&correction<maximum;step++) {
            float depth=0;
            for(Vec v:rig.face) {
                Vec point=joint[Head]+rotation[Head]*v;
                depth=std::max(depth,.075f-length(point-closest(point,a,b)));
                depth=std::max(depth,.069f-length(point-closest(point,b,c)));
            }
            if(depth<=0) break;
            correction=std::min(maximum,correction+depth*7.7f);
            rotation[Neck]=throat*pitch(-correction);
            rotation[Head]=skull*pitch(-correction*.51f);
            seatHead(rig,pose);
        }
    }
    supportHands(pose,rig);
    return pose;
}
static void landingLoad(Fighter &fighter,Site site,float amount) {
    amount*=injuryScale;
    if(fighter.doll.thrownBy!=Idle) {
        amount*=1-.45f*fighter.doll.brace;
        amount=std::min(amount,99.f-fighter.body.trauma[site]);
    }
    fighter.body.load(site,amount);
}
static void advanceGround(const Doll &doll,float &ground,float &rollTime,bool conscious) {
    float duration=doll.rollLength();
    if(rollTime>=0&&rollTime<duration) {
        if(!conscious&&doll.shoulderRoll()&&rollTime<.42f*duration) {
            rollTime-=stepTime;
            if(rollTime<0) rollTime=-1;
            ground=std::min(ground,.27f);
            return;
        }
        rollTime+=stepTime;
        if(doll.shoulderRoll()) {
            float exit=duration*.74f;
            if(doll.forwardRoll()) ground=std::max(ground,.64f*ramp(duration*.42f,duration,rollTime));
            else ground=std::max(ground,rollTime<exit?Doll::rearPlant*ramp(duration*.40f,duration*.68f,rollTime):Doll::rearPlant+rollTime-exit);
            return;
        }
        float recover=ramp(.24f,rollDuration,rollTime)-ramp(.24f,rollDuration,rollTime-stepTime);
        if(ground<.40f) ground=std::min(.40f,ground+.34f*recover);
        return;
    }
    constexpr float settleStart=.12f,settleEnd=settleStart+8.f/ticksPerSecond;
    bool thrown=doll.thrownBy==FootSweep||doll.thrownBy==Trip||doll.thrownBy==Sasae;
    bool settling=thrown&&!doll.rising&&conscious&&ground>=settleStart&&ground<settleEnd;
    float drive=doll.rising&&conscious?ramp(.06f,.32f,ground)*(1-ramp(.95f,1.4f,ground)):0.f;
    ground+=stepTime*(settling?.5f:1+.35f*drive);
}
int Doll::recoverySlices() const {
    float progress=std::max(0.f,ground),rollClock=rollTime;
    int count=0;
    while(progress<riseTime) {
        advanceGround(*this,progress,rollClock,true);
        ++count;
    }
    return count;
}
static void landThrow(Fight &fight,int index,int slice,float speed,float hard) {
    Fighter &fighter=fight.player[index];
    const Fighter &owner=fight.player[1-index];
    const Doll &doll=fighter.doll;
    const float surface=1.f+hard;
    Site site=pivotThrow(doll.thrownBy)?Spine:Pelvis;
    float load=doll.landingDamage*.55f*std::min(1.4f,sq(speed/3.8f))*surface;
    float floorHp=hard>.5f?0.f:1.f;
    float damage=std::min(load*(1-.45f*doll.brace),std::max(0.f,fighter.vitality-floorHp));
    landingLoad(fighter,site,load*.87f);
    landingLoad(fighter,sideSite(LShoulder,fighter.leadSide()),load*.70f);
    landingLoad(fighter,sideSite(LUpper,fighter.leadSide()),load*.49f);
    fighter.body.stress(.68f*(1.f+.35f*hard));
    fighter.takeDamage(damage,fight.tuning.scale(Tuning::Gray));
    fighter.balance=std::max(0.f,fighter.balance-(32.f-12.f*doll.brace)*(1.f+.35f*hard)*speed/3.8f);
    fighter.regen=70;
    int advantage=(doll.recoverySlices()+slice)/slices-std::max(0,owner.remaining()-1);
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
    if(thrownBy==Idle&&!rising&&knockout) {
        Site site=received.site;
        bool leg=(site>=LThigh&&site<=LFoot)||(site>=RightThigh&&site<=RightFoot);
        bool trunk=site==Ribs||site==Spine||site==Pelvis;
        float pushed=dot(doll.velocity,across);
        if(fighter.body.legsFailed()) {
            doll.collapse=Collapse::Leg;
            doll.weakSide=fighter.body.recent>=RightThigh?sideStride:0;
        } else if(received.move==ShortKnee||trunk||leg) {
            doll.collapse=Collapse::Fold;
            doll.weakSide=received.move==ShortKnee?fighter.leadSide():leg?site>=RightThigh?sideStride:0:pushed<0?sideStride:0;
        }
        if(doll.collapse!=Collapse::None) {
            Vec toward=across*(doll.weakSide?-1.f:1.f);
            float drift=doll.collapse==Collapse::Leg?.46f:received.move==ShortKnee?.12f:std::clamp(std::abs(pushed)*.32f,.12f,.44f);
            doll.velocity=-fighter.forward*std::clamp(-dot(doll.velocity,fighter.forward)*.32f,.12f,.44f);
            doll.velocity+=toward*drift;
        }
    }
    if(received.result==Knockout&&received.attacker!=index) offset+=dot(received.point-doll.center,across);
    float spin=std::clamp(1.6f*offset,-.39f,.39f);
    doll.aim=rising?fighter.forward:yaw(spin)*unit(-flat(impulse),fighter.forward);
    if(thrownBy==FootSweep) doll.aim=yaw(.5f*spin)*doll.heading;
    if(thrownBy==Sasae) doll.aim=unit(mix(doll.heading,doll.aim,.66f),doll.heading);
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

static void clearLanding(Vec &shoe,Vec &velocity,const Fighter &standing,Vec toward) {
    if(shoe.y>.39f||standing.doll.active) return;
    for(int side:{0,sideStride}) {
        if(isKick(standing.move)&&side!=standing.leadSide()) continue;
        Vec heel=standing.pose.at[Ankle+side];
        Vec toe=heel+standing.pose.rotation[Ankle+side].z*.16f;
        if(heel.y>.30f) continue;
        Vec knee=standing.pose.at[Knee+side];
        for(float projection:{0.f,.16f}) {
            Vec point=shoe+toward*projection;
            point.y+=projection;
            Vec axis=closest(point,heel,knee);
            Vec sole=closest(point,heel,toe);
            Vec delta=point-(length2(point-axis)<length2(point-sole)?axis:sole);
            float distance=length(flat(delta));
            float radius=projection>0?.186f:.207f;
            float clearance=std::sqrt(std::max(0.f,sq(radius)-sq(delta.y)));
            if(distance>clearance+.075f) continue;
            Vec normal=unit(flat(delta),-toward);
            float pressure=ramp(.39f,.25f,shoe.y)*ramp(.081f,.008f,distance-clearance);
            float approach=dot(velocity,normal);
            velocity-=normal*(std::min(0.f,approach)*pressure);
            shoe+=normal*(std::clamp(clearance-distance,0.f,.009f)*pressure);
        }
    }
}
void Fight::solveDoll(int index,Vec opponent,int slice) {
    Fighter &fighter=player[index];
    Doll &doll=fighter.doll;
    if(doll.ground>1.55f) return;
    doll.timer+=stepTime;
    float floor=seatHeight(fighter);
    float priorGround=doll.ground;
    bool stiff=knockedStiff(fighter);
    Tip tip=tipOver(doll,floor);
    auto land=[&](float speed) {
        const float hard=floorHardness(doll.center);
        const float surface=1.f+hard;
        float rebound=speed*(.105f+.035f*hard-.045f*doll.brace);
        doll.landingImpulse=fighter.stats().kg*(speed+rebound)*(1.f+.45f*hard);
        doll.center.y=floor;doll.ground=0;doll.landed|=1u<<Root;
        landingLoad(fighter,Pelvis,std::min(23.f,sq(speed)*.58f)*surface);
        if(doll.thrownBy!=Idle&&winner<0) landThrow(*this,index,slice,speed,hard);
        Vec slide=flat(doll.velocity);
        doll.velocity=slide-limit(slide,(speed+rebound)*(.29f+.07f*doll.brace))+up*rebound;
        return rebound;
    };
    if(stiff&&doll.ground<0) {
        float gear=(reclined-tip.start)/std::max(.05f,tip.to-tip.from);
        float pull=1.5f*gravity/fighter.stats().height*std::sin(tip.lean(doll.angle));
        doll.angularSpeed=std::max(.8f,doll.angularSpeed+pull*gear*stepTime);
        doll.angle=std::min(reclined,doll.angle+doll.angularSpeed*stepTime);
        doll.center=tip.center(doll.angle);
        doll.velocity=(doll.center-tip.center(doll.angle-doll.angularSpeed*stepTime))*(1/stepTime);
        if(doll.angle>=reclined) land(std::max(0.f,-doll.velocity.y));
    } else if(doll.ground<0) {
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
            doll.center+=flat(doll.velocity)*contact;
            land(speed);
            float remaining=stepTime-contact;
            doll.center+=doll.velocity*remaining-up*(.5f*gravity*sq(remaining));
            doll.velocity.y-=gravity*remaining;
        } else {
            doll.center+=flat(doll.velocity)*stepTime-up*descent;
            doll.velocity.y-=gravity*stepTime;
        }
    } else {
        float beforeRoll=doll.rollTime;
        if(fighter.vitality<=0||!doll.waiting(fighter.input)) advanceGround(doll,doll.ground,doll.rollTime,fighter.vitality>0);
        if(beforeRoll>=0&&doll.rollTime<0) {
            doll.timer=0;
            doll.heading=doll.aim=fighter.forward;
            doll.rising=false;
        }
        if(beforeRoll!=doll.rollTime) {
            float duration=doll.slideLength();
            float progress=ramp(0,duration,beforeRoll);
            Vec slide=doll.escape*(ramp(0,duration,doll.rollTime)-progress);
            doll.center+=slide;
            for(int foot:{0,1}) {doll.shoes[foot]+=slide;doll.hands[foot]+=slide;}
        }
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
    if(stiff&&priorGround<0) {
    } else if(!(doll.landed&(1u<<Chest))) {
        if(pivotThrow(doll.thrownBy)&&doll.ground<0) {
            float time=(doll.velocity.y+std::sqrt(sq(doll.velocity.y)+2*gravity*(doll.center.y-floor)))/gravity;
            doll.angularSpeed=(reclined-doll.angle)/(time+stepTime);
        } else doll.angularSpeed+=(4.2f+4.4f*std::sin(doll.angle))*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
        if(doll.angle>reclined) {
            doll.angle=reclined;
            if(doll.ground>=0) {
                doll.landed|=1u<<Chest;
                landingLoad(fighter,Spine,std::min(16.f,sq(doll.angularSpeed)*.44f)*(1.f+floorHardness(doll.center)));
                doll.angularSpeed*=-.12f;
            }
        }
    } else {
        doll.angularSpeed+=((reclined-doll.angle)*214-doll.angularSpeed*24)*stepTime;
        doll.angle+=doll.angularSpeed*stepTime;
    }
    if(doll.thrownBy==Sasae&&doll.ground>=braceStart&&priorGround<braceStart)
        doll.braceFacing=unit(opponent,fighter.forward);
    if(doll.ground>=rearPlant&&priorGround<rearPlant) doll.riseHeight=fighter.pose.at[Root].y;
    if(fighter.vitality>0&&doll.ground>.19f) {
        float track=1-ramp(.5f,bracePlant,doll.ground)+ramp(1.12f,1.37f,doll.ground);
        fighter.face(opponent,.022f*ramp(.19f,.55f,doll.ground)*track);
    } else if(!stiff) {
        if(doll.thrownBy==Idle||doll.ground<=.19f) fighter.forward=yaw(fallTurn(doll)*ramp(0,.34f,doll.timer))*doll.heading;
    } else if(doll.ground<0) fighter.forward=yaw(airTurn(doll)*tip.progress(doll.angle))*doll.heading;
    else {
        float left=turnTo(fighter.forward,doll.aim),from=std::abs(fallTurn(doll)-airTurn(doll));
        float speed=std::sqrt(sq(rollStart)+rollPull*std::max(0.f,std::cos(2*left)-std::cos(2*from)));
        float step=std::min(std::abs(left),speed*stepTime);
        Vec front=fighter.forward-doll.aim*dot(fighter.forward,doll.aim);
        if(step>1e-6f) doll.center-=unit(front)*(floor*step);
        fighter.forward=yaw(std::copysign(step,left))*fighter.forward;
    }
    fighter.pos=limit(flat(doll.center),ringRadius);
    doll.center+=fighter.pos-flat(doll.center);
    Vec face=!stiff?fighter.forward:doll.ground<0?yaw(fallTurn(doll)-airTurn(doll))*fighter.forward:doll.aim;
    Vec across=cross(up,face);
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
        Vec shoe=fighter.pos+(out*spread+face*(lead?.71f:.52f))*scale;
        shoe.y=rig.bind[Ankle+side].y;
        Vec hip=fighter.pose.at[Hip+side];
        float reach=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,Ankle+side);
        Vec relaxed=hip+unit(shoe-hip)*reach*(lead?.999f:.985f);
        shoe=mix(shoe,relaxed,stiff?1.f:settle);
        if(stiff&&doll.ground<0) {
            Vec planted=doll.start.at[Ankle+side];
            if(side!=tip.rear) {
                Basis carried=turnAround(cross(up,tip.back),tip.lean(doll.angle)-tip.from)*yaw(airTurn(doll)*tip.progress(doll.angle));
                planted=doll.center+carried*(planted-doll.start.at[Root]);
                Vec beside=hip+doll.shoes[tip.rear/sideStride]-fighter.pose.at[Hip+tip.rear];
                planted=mix(planted,beside,.6f*sq(ramp(.3f,1.f,tip.progress(doll.angle))));
            }
            planted.y=std::max(planted.y,rig.bind[Ankle+side].y);
            shoe=hip+limit(planted-hip,reach*.995f);
        }
        float heel=mix(shoe.y,.078f*scale,ramp(.24f,1.4f,doll.angle));
        Vec &ankle=doll.shoes[foot],&speed=doll.shoeSpeed[foot];
        unsigned planted=1u<<int(Ankle+side);
        if(doll.rollTime>=.19f&&doll.rollTime<=.36f) {
            float tuck=ramp(.19f,.30f,doll.rollTime);
            Vec facing=unit(mix(fighter.forward,unit(opponent,fighter.forward),.55f),fighter.forward);
            Vec outside=cross(up,facing)*(foot?-1.f:1.f);
            Vec landing=fighter.pos+(facing*(lead?.44f:.29f)+outside*(lead?.22f:.36f))*scale+up*heel;
            ankle=mix(ankle,landing,tuck);
            speed={};
            doll.landed|=planted;
        }
        if(!(doll.landed&planted)) {
            float inside=doll.thrownBy!=Idle?ramp(.02f,.24f,-dot(ankle-hip,out)):0;
            shoe.y+=inside*.16f;
            bool dropped=stiff&&doll.ground>=0;
            integrate(ankle,speed,shoe,dropped?8.f:330*buckle,dropped?3.f:20.f,heel);
            if(doll.thrownBy!=Idle&&doll.timer>.01f&&doll.rollTime<.14f)
                clearLanding(ankle,speed,player[1-index],fighter.forward);
            if(doll.ground>=0&&ankle.y<=heel+.002f&&speed.y<=0&&inside==0) doll.landed|=planted;
        }
        if(!lead&&fighter.vitality>0&&doll.ground>=bracePlant) {
            if(priorGround<bracePlant) {
                doll.hands[foot]=doll.shoulderRoll()?doll.center+(out*.555f-fighter.forward*.09f)*(fighter.stats().height/1.89f):fighter.pose.at[Wrist+side];
            }
            continue;
        }
        float reachSide=(lead?.275f:.455f)+(foot?-1:1)*doll.roll*.22f;
        Vec hand=fighter.pose.at[Shoulder+side]+out*reachSide+fighter.forward*(lead?.405f:-.039f);
        float brace=doll.brace*(1-ramp(.05f,.33f,doll.ground));
        hand=mix(hand,fighter.pose.at[Shoulder+side]+(out*.43f+fighter.forward*.17f)*scale,brace);
        float wristHeight=fighter.id?.101f:.095f;
        hand.y=std::max(wristHeight,fighter.pose.at[Chest].y-.22f);
        float slack=knockedOut(fighter)?1.f:outOnMat(fighter);
        bool limp=slack>0;
        if(limp) {
            Vec held=hand;
            Vec socket=fighter.pose.at[Shoulder+side];
            float laid=ramp(.3f,1.4f,doll.angle);
            Vec offset=(out*(lead?.26f:.18f)+face*((lead?.36f:.46f)*laid))*scale;
            float landing=fallTurn(doll)-airTurn(doll);
            if(stiff&&landing!=0&&(landing>0)==(foot==1)) {
                float span=rig.span(Shoulder+side,Elbow+side)+rig.span(Elbow+side,Wrist+side);
                offset=mix(offset,unit(offset)*(.96f*span),ramp(.05f,.25f,std::abs(std::sin(landing))));
            }
            hand=socket+offset;
            hand.y=std::max(wristHeight,socket.y-.55f*scale);
            float room=std::min(dot(hand-fighter.pose.at[Hip+side],out),dot(hand-fighter.pose.at[Knee+side],out));
            hand+=out*std::max(0.f,.17f*scale-room);
            hand=mix(held,hand,slack);
        }
        integrate(doll.hands[foot],doll.handSpeed[foot],hand,118*ramp(.01f,.26f,doll.timer),limp?13:7,wristHeight,limp?.25f:0.f);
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
    pose.expansion=mix(start.expansion,fighter.breath(),ramp(0,.18f,doll.ground));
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
        Vec carried=joint[Chest]+rotation[Chest]*(start.rotation[Chest].inverse()*(start.at[wrist]-start.at[Chest]));
        Vec palm=mix(carried,goal,ramp(.015f,.31f,time));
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
static void shoulderRollPose(Pose &pose,const Fighter &fighter,const Rig &rig) {
    const Doll &doll=fighter.doll;
    bool forward=doll.forwardRoll();
    float t=sat(doll.rollTime/doll.rollLength());
    float weight=ramp(0,forward?.26f:.34f,t)*(1-ramp(forward?.72f:.78f,1,t));
    if(weight<=0) return;
    Vec heading=unit(doll.escape*(forward?1.f:-1.f),fighter.forward);
    auto easeTurn=[](float x) {return x<.18f?sq(x)/.36f:x-.09f;};
    float turn=t<.5f?easeTurn(t)/.82f:1-easeTurn(1-t)/.82f;
    float angle=-pi*.5f+(forward?2.12f*pi:-1.58f*pi)*turn;
    float over=ramp(.02f,.94f,-std::cos(angle+.50f));
    float side=doll.rollSign;
    float scale=fighter.stats().height/1.8f;
    if(!forward) angle-=.22f*ramp(.58f,.88f,t);
    Basis path=facing(heading)*pitch(angle);
    const Pose base=pose;
    const Pose rest=t<.5f?doll.start:base;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    auto turnTo=[&](int bone,Basis goal) {
        return partialRotation(goal*rest.rotation[bone].inverse(),weight)*rest.rotation[bone];
    };
    float open=forward?0.f:ramp(.56f,.88f,t),tucked=1-open;
    float land=forward?0.f:ramp(.51f,.70f,t);
    float reach=forward?0.f:ramp(.38f,.54f,t),squat=forward?0.f:ramp(.54f,.72f,t);
    float curl=mix(mix(.57f,1.15f,ramp(.08f,.42f,t)),.45f,ramp(.60f,.92f,t));
    Basis chest=path*pitch(.57f-.31f*open)*roll(side*(.18f+.87f*over))*yaw(-side*.28f*tucked);
    float lean=side*std::min(.40f,.18f+.87f*over),twist=side*.28f*tucked;
    Basis pelvis=forward?path*roll(side*(.11f+.18f*over)):chest*yaw(twist)*roll(-lean)*pitch(-curl);
    Vec shift{};
    for(int pass=forward?1:0;pass<2;pass++) {
    pose=base;
    if(!forward) joint[Root].y=mix(doll.start.at[Root].y,base.at[Root].y,ramp(.72f,.96f,t));
    else if(t<.5f) joint[Root].y=rest.at[Root].y;
    joint[Root]+=shift;
    rotation[Root]=turnTo(Root,pelvis);
    rotation[Waist]=turnTo(Waist,forward?path*pitch(.26f-.13f*open)*roll(side*(.15f+.42f*over)):pelvis*pitch(.46f*curl)*roll(.5f*lean)*yaw(-.5f*twist));
    rotation[Chest]=turnTo(Chest,chest);
    rotation[Neck]=turnTo(Neck,chest*roll(side*.38f*tucked)*pitch(.52f-.75f*open));
    rotation[Head]=turnTo(Head,chest*roll(side*.48f*tucked)*pitch(.78f+.10f*over-1.25f*open)*yaw(-side*.44f*tucked));
    seatSpine(rig,pose,{});
    for(int bone:{Waist,Chest,Neck,Head}) {
        Vec offset=rest.at[bone]-rest.at[Root];
        Vec transported=rotation[bone]*(rest.rotation[bone].inverse()*offset);
        joint[bone]=mix(joint[Root]+transported,joint[bone],weight);
    }
    Basis palms[2];
    float resting[2]={};
    Vec across=cross(up,heading);
    Vec remaining=doll.escape*(1-ramp(0,doll.slideLength(),doll.rollTime));
    Vec tuckedKnee[2],tuckedAnkle[2];
    auto plantFeet=[&](float raised) {
        for(int foot:{0,1}) {
            int offset=foot*sideStride;
            int hip=Hip+offset,knee=Knee+offset,ankle=Ankle+offset;
            joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
            Vec goal=mix(tuckedAnkle[foot]+up*raised,rest.at[ankle]+remaining,land);
            goal.y=std::max(goal.y,soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]));
            Vec bend=jointIK(joint[hip],goal,tuckedKnee[foot]+up*raised-joint[hip],rig.span(hip,knee),rig.span(knee,ankle));
            joint[knee]=floorHinge(joint[hip],goal,bend,.09f*scale);
            joint[ankle]=goal;
        }
    };
    for(int foot:{0,1}) {
        int offset=foot*sideStride;
        int hip=Hip+offset,knee=Knee+offset,ankle=Ankle+offset;
        int shoulder=Shoulder+offset,elbow=Elbow+offset,wrist=Wrist+offset;
        float hand=foot?-1.f:1.f;
        bool leading=hand==side;
        Basis legs=forward?path*roll(side*.18f):pelvis;
        float flex=2.17f+(leading?.08f:-.10f)+.10f*over;
        float shin=flex-(leading?2.46f:2.24f);
        if(!forward) {
            flex=mix(mix(1.95f+(leading?.07f:-.07f),2.10f,reach),2.06f,squat);
            shin=flex-mix(mix(leading?2.32f:2.14f,1.90f,reach),2.40f,squat);
        }
        joint[hip]=joint[Root]+rotation[Root]*(rig.bind[hip]-rig.bind[Root]);
        Vec thigh=legs*Vec{hand*.26f,-std::cos(flex),std::sin(flex)};
        Vec calf=legs*Vec{hand*.08f,-std::cos(shin),std::sin(shin)};
        Vec previous=rest.at[knee]-rest.at[hip];
        joint[knee]=joint[hip]+unit(mix(unit(previous),unit(thigh),weight))*rig.span(hip,knee);
        joint[ankle]=joint[knee]+unit(mix(unit(rest.at[ankle]-rest.at[knee]),unit(calf),weight))*rig.span(knee,ankle);
        tuckedKnee[foot]=joint[knee];
        tuckedAnkle[foot]=joint[ankle];
        float settle=forward?0.f:ramp(.70f,.88f,t);
        rotation[ankle]=blendBasis(turnTo(ankle,legs*pitch(.22f-shin)*yaw(hand*.20f)),rest.rotation[ankle],settle);
        pose.forefoot[foot]=mix(mix(pose.forefoot[foot]*(1-weight),.95f,reach*weight),rest.forefoot[foot],settle);
        Vec socket=rotation[Chest]*(rig.bind[shoulder]-rig.bind[Chest]);
        joint[shoulder]=shoulderSocket(pose,rig,offset,mix(rest.at[shoulder]-rest.at[Chest],socket,weight));
        float post=ramp(.32f,.99f,std::sin(angle+.46f))*(1-over);
        Vec upper=leading?Vec{-.24f*hand,-.46f,.88f}:Vec{.47f*hand,-.62f,.66f};
        Vec lower=leading?Vec{-.95f*hand,.16f,.17f}:Vec{-.39f*hand,.78f,.43f};
        float a=rig.span(shoulder,elbow),b=rig.span(elbow,wrist);
        Basis frame=rotation[Chest];
        Vec reach=frame*unit(mix(upper,Vec{hand*.24f,-.18f,.89f},post))*a;
        Vec end=reach+frame*unit(mix(lower,Vec{hand*(leading?-.71f:.22f),.38f,.79f},post))*b;
        Basis carry=frame*rest.rotation[Chest].inverse();
        Vec pole=mix(carry*(rest.at[elbow]-rest.at[shoulder]),reach,weight);
        Vec arc=frame*Vec{hand*.103f,-.068f,.182f}*(4*weight*(1-weight));
        Vec target=joint[shoulder]+mix(carry*(rest.at[wrist]-rest.at[shoulder]),end,weight)+arc;
        target=elbowRoom(joint[shoulder],target,a,b,rotation[Chest].x*hand);
        joint[wrist]=softenReach(joint[shoulder],target,a+b,.012f);
        if(!forward&&t>.5f) joint[wrist].y=std::max(joint[wrist].y,fighter.id?.0612f:.055f);
        Vec from=fighter.pose.at[shoulder];
        Vec carried=align(fighter.pose.at[wrist]-from,joint[wrist]-joint[shoulder])*(fighter.pose.at[elbow]-from);
        Vec bend=jointIK(joint[shoulder],joint[wrist],pole,a,b);
        joint[elbow]=followHinge(joint[shoulder],joint[wrist],bend,joint[shoulder]+carried,.024f);
        if(!forward&&t>.5f) joint[elbow]=floorHinge(joint[shoulder],joint[wrist],joint[elbow],.06f*scale);
        humanArm(pose,fighter.pose,rig,offset,0,!forward&&t>.5f?.058f*scale:-1.f);
        Vec forearm=joint[wrist]-joint[elbow];
        if(!forward&&t>.5f) resting[foot]=1-ramp(.11f,.32f,joint[wrist].y);
        Basis palm=blendBasis(jointFrame(forearm,-rotation[Chest].y),jointFrame(unit(flat(forearm),heading),-up),resting[foot])*jointFrame(rig.handAxis(offset),rig.palm[foot]).inverse();
        palms[foot]=trackWrist(fighter.pose.rotation[wrist],turnTo(wrist,palm));
        palms[foot]=blendBasis(palms[foot],palms[foot],0);
        pose.grip[foot]=mix(pose.grip[foot],.36f*(1-post),weight);
        pose.post[foot]=mix(pose.post[foot],post,weight);
    }
    auto setHands=[&] {
        rotateLimbs(pose,rig);
        for(int foot:{0,1}) {
            int offset=foot*sideStride;
            rotation[Wrist+offset]=palms[foot];
            pose.knuckles[foot]=palms[foot]*rig.handAxis(offset);
            if(!forward&&t>.38f) limitWrist(pose,fighter.pose,rig,offset);
            humanWrist(pose,rig,offset,std::max(pose.post[foot],resting[foot]));
        }
    };
    setHands();
    float support=supportHeight(rig,fighter,pose);
    for(int foot:{0,1}) {
        int ankle=Ankle+foot*sideStride;
        support=std::min(support,joint[ankle].y-soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]));
    }
    if(pass) support=std::min({support,handFloor(rig,pose,0),handFloor(rig,pose,1)});
    // Ground the rolling shoulder/back onto the mat during the backward roll instead of floating on a 31cm head bubble.
    float headFloor=(forward?.173f:.110f)*scale;
    float groundedRoll=!forward?ramp(0,.12f,weight)*(1-ramp(.68f,.92f,t)):0.f;
    float lift=std::max(.001f-support,headFloor-joint[Head].y)*ramp(0,.12f,weight);
    if(groundedRoll>0&&support>.002f) {
        float drop=std::min(support-.002f,std::max(0.f,joint[Head].y-headFloor));
        lift-=drop*groundedRoll;
    }
    if(!pass) {
        Vec planted{};
        for(int foot:{0,1}) planted+=flat(rest.at[Ankle+foot*sideStride]+remaining-tuckedAnkle[foot])*.5f;
        Vec pinned=flat(doll.start.at[Shoulder]+doll.start.at[Shoulder+sideStride]-joint[Shoulder]-joint[Shoulder+sideStride])*.5f;
        shift=mix(pinned,planted,land)+up*lift;
        continue;
    }
    for(Vec &p:joint) p.y+=lift;
    if(land>0) {
        plantFeet(lift);
        setHands();
    }
    }
}
Pose fallenPose(const Fighter &fighter,const Rig &rig,const Fighter &other,const Pose *standing) {
    const Doll &doll=fighter.doll;
    if(doll.collapse!=Collapse::None) return collapsePose(fighter,rig);
    const Pose &start=doll.start;
    const Pose &guard=standing?*standing:start;
    Pose pose=start;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    float enter=ramp(0,.175f,doll.timer),rest=ramp(1.05f,reclined,doll.angle);
    float ground=standing?doll.ground:-1;
    float limp=fighter.vitality<=0&&doll.thrownBy==Idle?sq(ramp(.02f,.34f,doll.ground)):outOnMat(fighter);
    float slack=knockedOut(fighter)?1.f:outOnMat(fighter);
    float sit=ramp(.27f,.76f,ground),gather=ramp(.59f,rearPlant,ground),rise=ramp(rearPlant,riseTime,ground);
    bool rolling=!doll.shoulderRoll()&&doll.rollTime>=0&&doll.rollTime<rollDuration;
    float rollPhase=rolling?std::sin(pi*ramp(0,rollDuration,doll.rollTime))*doll.rollSign:0.f;
    float reclinedRoll=rolling?1-ramp(.27f,.39f,ground):0.f;
    float bodyRoll=doll.roll*std::sin(doll.angle)*(1-rest*.65f);
    float lean=mix(-doll.angle,.26f+.44f*ramp(.86f,1.12f,ground),sit)+.303f*std::abs(rollPhase);
    Basis base=facing(fighter.forward);
    float post=fighter.stats().lead*ramp(.32f,.61f,ground)*(1-ramp(rearPlant,1.24f,ground));
    float tilt=(.70f+.29f*gather)*post;
    bool knocked=knockedStiff(fighter);
    float sideways=knocked?std::abs(std::sin(turnTo(fighter.forward,doll.aim))):0.f;
    if(knocked) base=turnAround(cross(up,-doll.aim),-lean)*base*pitch(-lean);
    Vec above=knocked?base.y:up,ahead=knocked?base.z:fighter.forward;
    Basis spine=base*pitch(lean)*yaw(bodyRoll*(1-sit)+1.36f*rollPhase-.34f*post)*roll(tilt);
    auto turn=[&](int bone,Basis goal) {return blendBasis(blendBasis(start.rotation[bone],goal,enter),guard.rotation[bone],rise);};
    float drive=ramp(.54f,.85f,ground);
    Vec weight=fighter.forward*(.097f*drive)+base.x*((.082f*drive-.057f)*post);
    joint[Root]=mix(doll.center+up*(.071f*sit+.168f*drive)+weight,guard.at[Root],rise);
    rotation[Root]=turn(Root,base*pitch(lean*(knocked?1.f:mix(.69f,1.f,limp)))*yaw(bodyRoll*.5f+1.13f*rollPhase-.35f*post)*roll(.22f*tilt));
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
        float load=std::max(0.f,mix(.139f,.072f,sideways)*scale-clearance);
        spine=turnAround(knocked?unit(cross(spine.y,up),base.x):base.x,load/span)*spine;
    }
    if(lean<0) {
        float span=rig.span(Root,Waist)+rig.span(Waist,Chest);
        float depth=doll.thrownBy==Idle?(fighter.id?.170f+.016f*std::abs(doll.roll):.147f):backDepth+.012f*std::abs(rollPhase);
        depth=mix(depth,std::max(depth,.170f)+matLift,slack);
        float correction=std::max(0.f,depth-joint[Root].y-spine.y.y*span);
        spine=turnAround(unit(cross(spine.y,up),base.x),correction/span)*spine;
    }
    rotation[Waist]=turn(Waist,spine);
    float settle=doll.thrownBy==Idle?ramp(.16f,.42f,doll.ground)*rest:outOnMat(fighter);
    float arch=fighter.id?0.f:.020f*settle;
    rotation[Chest]=turn(Chest,spine*pitch(.08f*(1-rest)+.13f*sit-arch));
    float tuckHead=doll.brace*(1-ramp(.03f,.35f,doll.ground));
    float chin=knockedOut(fighter)?mix(.25f,1.f,settle):1.f;
    rotation[Neck]=turn(Neck,spine*roll(-.39f*tilt)*pitch(.235f*chin-(fighter.id?.18f:.04f)*rest-(fighter.id?.65f:.54f)*settle+.19f*tuckHead));
    rotation[Head]=turn(Head,spine*roll(-.66f*tilt)*pitch(.32f*chin-.297f*rest-(fighter.id?.495f:.31f)*settle+.32f*tuckHead)*yaw(doll.roll*1.4f+.24f*post));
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
    float headRest=.134f+matLift*slack;
    if(knockedOut(fighter)&&doll.ground>=0) headRest+=rebound(1.5f*doll.landingImpulse/fighter.stats().kg,doll.ground);
    if(joint[Head].y<headRest) {
        Vec neck=joint[Head]-joint[Neck];
        float lift=std::min(headRest-joint[Neck].y,length(neck));
        joint[Head]=joint[Neck]+up*lift+unit(flat(neck),fighter.forward)*std::sqrt(std::max(0.f,length2(neck)-sq(lift)));
    } else if(knocked&&doll.ground>=0&&sideways>0) {
        Vec neck=joint[Head]-joint[Neck];
        float span=length(neck);
        float height=neck.y-std::min(joint[Head].y-headRest,.6f*span)*sideways*ramp(0,.12f,doll.ground);
        Vec lowered=unit(flat(neck),fighter.forward)*std::sqrt(std::max(0.f,sq(span)-sq(height)))+up*height;
        Basis bend=align(neck,lowered);
        rotation[Neck]=partialRotation(bend,.5f)*rotation[Neck];
        rotation[Head]=bend*rotation[Head];
        joint[Head]=joint[Neck]+lowered;
    }
    pose.expansion=0;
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
        bool bracing=!lead&&doll.thrownBy==Sasae&&ground>=braceStart;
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
            stepLift+=.036f*crowd*std::sin(pi*sat((ground-braceStart)/(.70f-braceStart)));
        }
        if(doll.thrownBy==Sasae&&ground>0&&plant<1) {
            float room=dot(shoe-joint[hip],out);
            float step=ramp(.12f,.37f,ground)*(1-ramp(.40f,1.f,plant));
            float open=std::max(0.f,.046f-room);
            Vec offset=out*(open*step)+up*(std::min(.084f,open)*std::sin(pi*step));
            if(rolling) offset-=limit(offset,5.f*std::min(doll.rollTime,rollDuration-doll.rollTime));
            shoe+=offset;
        }
        if(!lead) shoe+=out*(.119f*sq(std::sin(pi*plant)));
        float open=sit*(1-rise);
        Vec pole=mix(start.at[knee]-start.at[hip],above*std::sin(doll.angle)+ahead+out*((lead?.16f:.49f)+.82f*open),enter);
        if(!lead) pole=mix(pole,fighter.forward+out*.24f+up*.17f,ramp(.54f,.79f,ground));
        shoe+=flat(doll.deflection[foot])*(1-plant);
        pole+=doll.deflection[foot]*3.5f;
        pole=mix(pole,guard.at[knee]-guard.at[hip],rise);
        float relax=ramp(.0f,.47f,doll.ground)*(1-plant);
        Basis sole=base*roll(-hand*(lead?.27f:.62f)*relax)*yaw(hand*mix(lead?.19f:.43f,lead?.75f:.6f,limp))*pitch(-std::max(0.f,doll.angle)*.82f);
        float heel=(lead?.24f:1.02f)*ramp(lead?.41f:.68f,lead?.63f:.90f,ground)*(1-ramp(1.06f,1.44f,ground));
        pose.forefoot[foot]=start.forefoot[foot]*(1-enter)+guard.forefoot[foot]*plant+heel;
        Basis raised=guard.rotation[ankle]*pitch(heel);
        Basis laid=partialRotation(sole*start.rotation[ankle].inverse(),enter)*start.rotation[ankle];
        rotation[ankle]=partialRotation(raised*laid.inverse(),plant)*laid;
        Vec pivot=ballPivot(fighter.id);
        shoe+=flat(guard.rotation[ankle]*pivot-raised*pivot)*plant;
        float clearance=soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot]);
        shoe.y=mix(std::max(shoe.y,clearance),clearance,relax)+stepLift+(lead?.061f:.04f)*std::sin(plant*pi);
        if(!lead&&doll.rollTime>=0) {
            float pushOff=ramp(.589f,.66f,ground)*(1-ramp(.66f,.80f,ground));
            float offset=length(flat(doll.deflection[foot]));
            shoe.y+=.016f*pushOff+std::min(.036f,offset)*.65f*(1-plant);
        }
        if(plant>=1&&fighter.feet[foot].walking)
            shoe.y=std::max(shoe.y,clearance+fighter.feet[foot].position.y);
        if(rolling) {
            float fold=sq(std::sin(pi*sat(doll.rollTime/rollDuration)));
            Vec lane=rotation[Root].x*hand;
            Vec tuck=joint[hip]+(fighter.forward*.205f+up*.082f+out*.255f)*scale;
            tuck.y=std::max(clearance+.08f,tuck.y);
            shoe=mix(shoe,tuck,fold);
            shoe.y+=.032f*std::sin(pi*fold);
            pole=mix(pole,up+fighter.forward*.60f+out*.34f+lane*.62f,fold);
        }
        if(!lead&&doll.thrownBy==Trip) {
            float lift=ramp(.01f,.14f,doll.timer)*(1-ramp(.16f,.37f,doll.timer));
            float gather=1-ramp(.30f,.56f,length(shoe-joint[hip]));
            shoe+=(fighter.forward*.18f+out*.058f+up*.024f)*(lift*gather);
        }
        if(doll.thrownBy!=Idle&&plant<1) {
            float thigh=rig.span(hip,knee),shin=rig.span(knee,ankle);
            float minimum=std::sqrt(sq(thigh)+sq(shin)+2*thigh*shin*std::cos(146.f*pi/180));
            Vec offset=shoe-joint[hip];
            float lateral=dot(offset,out);
            float support=minimum-.005f;
            float opening=sq(support)-sq(dot(offset,fighter.forward))-sq(offset.y);
            float arc=std::sqrt(.5f*(opening+std::sqrt(sq(opening)+sq(.018f))));
            float shift=arc-lateral;
            float bend=ramp(.03f,.20f,doll.timer)*(1-ramp(.84f,1.f,plant));
            float near=1-ramp(.31f,.51f,length(offset));
            if(doll.thrownBy==FootSweep) {
                float gather=ramp(.015f,.15f,doll.timer)*(1-ramp(.32f,.68f,doll.timer));
                float inside=ramp(0,.32f,-lateral)*gather;
                float reach=.29f*scale-dot(offset,fighter.forward);
                shoe+=fighter.forward*(inside*std::max(0.f,reach));
                near*=1-inside;
            }
            shoe+=out*(.5f*(shift+std::sqrt(sq(shift)+sq(.021f)))*bend*near);
        }
        if(plant>0&&plant<1&&shoe.y>clearance+.008f&&!other.doll.active) {
            Vec ball=ballPivot(fighter.id);
            Vec heel=shoe+rotation[ankle]*Vec{0,-.046f,0};
            Vec toe=shoe+rotation[ankle]*Vec{0,ball.y+.018f,ball.z+.04f};
            for(int support:{0,sideStride}) {
                if(isKick(other.move)&&support!=other.leadSide()) continue;
                Vec a=other.pose.at[Ankle+support],b=other.pose.at[Knee+support];
                if(a.y>.2f) continue;
                auto [s,t]=closestFractions(heel,toe,a,b);
                Vec separation=mix(heel,toe,s)-mix(a,b,t);
                float room=(other.id?.069f:.102f)+.056f;
                float steer=ramp(.008f,.044f,shoe.y-clearance)*std::sin(pi*plant);
                float margin=room-length(separation);
                float shift=.5f*(margin+std::sqrt(sq(margin)+sq(.016f)));
                shoe+=unit(flat(separation),out)*(std::min(.037f,shift)*steer);
            }
        }
        if(limp>0) {
            float reach=rig.span(hip,knee)+rig.span(knee,ankle);
            Vec wide=knocked?cross(up,doll.aim)*hand:out;
            float span=std::sqrt(std::max(0.f,sq(reach*.998f)-sq(joint[hip].y-clearance)));
            Vec laid=joint[hip]+unit((knocked?doll.aim:fighter.forward)+wide*(lead?.42f:.14f))*span;
            laid.y=clearance;
            shoe=mix(shoe,laid,limp);
            pole=mix(pole,wide*.6f+above*.8f,limp);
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
            if(doll.rollTime>=0) reach*=1-.87f*ramp(.24f,.44f,remaining);
            brace+=(fighter.forward*.56f-out*.285f)*(reach*scale);
        }
        if(!lead&&ground>=bracePlant) brace=doll.hands[foot];
        if(!lead&&doll.thrownBy==FootSweep&&doll.rollTime>=0&&!doll.shoulderRoll()&&ground<bracePlant)
            brace+=(out*.024f-fighter.forward*.11f)*(scale*ramp(.18f,.43f,doll.rollTime));
        brace.y=postHeight;
        Vec goal=mix(doll.hands[foot],brace,plantHand);
        if(plantHand>0&&plantHand<1) {
            Vec pivot=flat(joint[shoulder]);
            Vec from=flat(doll.hands[foot])-pivot,to=flat(brace)-pivot;
            float first=std::atan2(dot(from,fighter.forward),dot(from,out)),last=std::atan2(dot(to,fighter.forward),dot(to,out));
            float angle=mix(first,last,plantHand),radius=mix(length(from),length(to),plantHand);
            Vec swept=pivot+(out*std::cos(angle)+fighter.forward*std::sin(angle))*radius+up*goal.y;
            goal=mix(goal,swept,ramp(-.5f,0,std::cos(first)));
        }
        goal+=up*(plantHand*(1-plantHand)*.21f);
        Vec hinge=mix(start.at[elbow]-start.at[shoulder],out*.68f-above*.54f-ahead*.28f,enter);
        if(!lead) hinge=mix(hinge,-fighter.forward-up*.4f-out*.12f,plantHand*(1-ramp(braceLift,1.19f,ground)));
        Vec tuck=mix(goal,joint[Chest]+up*.28f+out*.13f,std::abs(rollPhase));
        if(reclinedRoll>0&&hand==doll.rollSign) {
            float reach=sq(rollPhase);
            tuck+=(out*.30f-up*(.37f*reach))*(reach*reclinedRoll);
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
        if(lead) {
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist);
            Vec frame=joint[shoulder]+unit(fighter.forward*.90f+up*.20f+out*.10f)*(span*.92f);
            ready=mix(ready,frame,std::abs(post));
        }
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
        if(doll.thrownBy!=Idle&&ground<.52f) {
            Vec previous=fighter.pose.at[wrist];
            Vec carry=joint[shoulder]-fighter.pose.at[shoulder];
            Vec arm=previous+limit(carry,.005f);
            Vec goal=arm+limit(handPoint-arm,stepTime*5.6f);
            float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist);
            goal=elbowRoom(joint[shoulder],goal,upper,lower,out);
            goal=softenReach(joint[shoulder],goal,upper+lower,.030f);
            if(doll.thrownBy==Sasae&&doll.ground<=0) {
                const auto &prev=fighter.pose.at;
                Vec a=prev[elbow]-prev[shoulder],b=prev[wrist]-prev[elbow];
                float flex=std::acos(std::clamp(dot(unit(a),unit(b)),-1.f,1.f));
                float opening=std::max(0.f,flex-stepTime*26.f);
                float reach=std::sqrt(sq(upper)+sq(lower)+2*upper*lower*std::cos(opening));
                goal=joint[shoulder]+limit(goal-joint[shoulder],reach);
            }
            float free=ramp(.22f,.52f,ground);
            if(rolling) free*=1-ramp(.01f,.13f,std::abs(rollPhase));
            handPoint=mix(goal,handPoint,free);
        }
        if(lead&&other.downKick()&&other.connected&&ground>0) {
            int side=sideStride-other.leadSide();
            Vec knee=other.pose.at[Knee+side],footPoint=other.pose.at[Ankle+side];
            Vec bend=jointIK(joint[shoulder],handPoint,hinge,rig.span(shoulder,elbow),rig.span(elbow,wrist));
            auto [arm,leg]=closestFractions(bend,handPoint,knee,footPoint);
            Vec delta=mix(bend,handPoint,arm)-mix(knee,footPoint,leg);
            float space=(other.id?.075f:.104f)+(fighter.id?.061f:.084f);
            float onset=ramp(0.f,2.5f,other.stateAge-other.contactAge);
            float pressure=ramp(space+.09f,space-.016f,length(delta))*onset;
            Vec recoil=unit(delta,out)*(.088f*pressure);
            handPoint+=recoil;
            hinge+=recoil*4.f;
        }
        Vec bend=jointIK(joint[shoulder],handPoint,hinge,rig.span(shoulder,elbow),rig.span(elbow,wrist));
        Vec path=handPoint-joint[shoulder];
        Vec prior=fighter.pose.at[elbow]-fighter.pose.at[shoulder];
        Vec rotated=align(fighter.pose.at[wrist]-fighter.pose.at[shoulder],path)*prior;
        float radius=length(cross(unit(path),bend-joint[shoulder]));
        bend=followHinge(joint[shoulder],handPoint,bend,joint[shoulder]+rotated,std::min(.031f,radius*.09f));
        float elbowFloor=(fighter.id?.099f:.087f)+.019f*(1-ramp(.13f,.21f,joint[shoulder].y));
        if(doll.thrownBy==Sasae&&doll.ground<.22f) {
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
        humanArm(pose,fighter.pose,rig,side,lead?0.f:std::max(plantHand,1-ramp(.11f,.32f,handPoint.y)),elbowFloor-.002f);
        if(knockedOut(fighter)) joint[elbow]=floorHinge(joint[shoulder],joint[wrist],joint[elbow],elbowFloor);
        pose.grip[foot]=mix(mix(start.grip[foot],.2f,enter),guard.grip[foot],release);
        pose.grip[foot]*=1-plantHand*(1-release);
        if(lead) pose.grip[foot]*=1-.8f*std::abs(post);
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
                Vec planted=unit(flat(fighter.pose.knuckles[side?1:0])+up*.0046f,fingers);
                fingers=unit(mix(planted,fingers,ramp(braceLift,1.17f,ground)));
            }
            normal=turnAround(fingers,(side?.11f:-.11f)*open)*normal;
        }
        Basis palm=jointFrame(fingers,normal)*jointFrame(rig.handAxis(side),rig.palm[side?1:0]).inverse();
        Basis hand=align(rotation[wrist]*rig.handAxis(side),direction)*rotation[wrist];
        float set=pose.post[side?1:0]*ramp(.27f,.47f,ground);
        Basis desired=partialRotation(palm*hand.inverse(),std::max(set,nearFloor))*hand;
        Basis goal=turn(wrist,desired);
        rotation[wrist]=trackWrist(fighter.pose.rotation[wrist],goal);
        Vec axis=unit(rotation[wrist]*rig.handAxis(side));
        float bend=(72+6*pose.post[side?1:0])*pi/180;
        if(dot(axis,direction)<std::cos(bend)) {
            Vec hinge=unit(cross(direction,axis),outward);
            Vec safe=turnAround(hinge,bend)*direction;
            rotation[wrist]=align(axis,safe)*rotation[wrist];
        }
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
    }
    for(int side:{0,sideStride}) {
        float step=doll.thrownBy!=Idle&&ground<.28f?.14f:0;
        limitWrist(pose,fighter.pose,rig,side,step);
        int w=Wrist+side,i=side/sideStride;
        float load=pose.post[i]*ramp(.26f,.48f,ground);
        if(load>0) {
            Vec across=base.x*(side?-1.f:1.f);
            Vec out=unit(flat(pose.knuckles[i]),across);
            Vec axis=unit(out+up*.055f);
            Vec palm=turnAround(axis,side?.11f:-.11f)*-up;
            Basis seat=jointFrame(axis,palm)*jointFrame(rig.handAxis(side),rig.palm[i]).inverse();
            rotation[w]=partialRotation(seat*rotation[w].inverse(),load)*rotation[w];
            pose.knuckles[i]=rotation[w]*rig.handAxis(side);
        }
        humanWrist(pose,rig,side,std::max(pose.post[i],1-ramp(.11f,.32f,joint[w].y)));
    }
    supportHands(pose,rig);
    float touching=knocked&&doll.ground<0?ramp(.25f,.08f,doll.center.y-seatHeight(fighter)):0.f;
    if((doll.thrownBy==Idle&&doll.ground>=0&&doll.ground<.55f)||touching>0) {
        float low=supportHeight(rig,fighter,pose);
        for(int foot:{0,1}) {
            int ankle=Ankle+foot*sideStride;
            low=std::min(low,joint[ankle].y-soleHeight(rotation[ankle],rig,foot)+.001f);
            low=std::min(low,handFloor(rig,pose,foot));
        }
        float correction=doll.ground<0?std::max(0.f,.00065f-low)*touching:(.00065f-low)*(1-ramp(.48f,.55f,doll.ground));
        for(Vec &point:joint) point.y+=correction;
    }
    pose.expansion=mix(fighter.landedBreath(),guard.expansion,rise);
    if(doll.shoulderRoll()) shoulderRollPose(pose,fighter,rig);
    return pose;
}
}
