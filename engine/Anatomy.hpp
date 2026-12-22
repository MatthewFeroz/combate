#pragma once
#include "Fitted.hpp"
#include <limits>

namespace fl::anatomy {
constexpr float degrees=pi/180;
enum Angle {
    SpineBend,SpineSide,SpineTwist,NeckBend,NeckSide,NeckTwist,
    Shrug,Protract,ArmBehind,ArmAcross,ArmTurn,ElbowBend,ForearmTwist,WristBend,WristSide,
    HipRaise,HipTurn,KneeBend,ToeTurn,AnkleBend,AnkleRoll,
    SideAngles=AnkleRoll-Shrug+1,AngleCount=Shrug+2*SideAngles
};
constexpr const char *names[Shrug+SideAngles]={
    "spine_bend","spine_side","spine_twist","neck_bend","neck_side","neck_twist",
    "shrug","protract","arm_behind","arm_across","arm_turn","elbow_bend","forearm_twist","wrist_bend","wrist_side",
    "hip_raise","hip_turn","knee_bend","toe_turn","ankle_bend","ankle_roll"
};
struct Range {float low,high;};
struct Angles {
    std::array<float,AngleCount> value;
    std::array<Range,AngleCount> range;
    float over(int angle) const {
        float v=value[angle];
        if(std::isnan(v)) return 0;
        return std::max(0.f,std::max(range[angle].low-v,v-range[angle].high));
    }
};
constexpr int sided(int angle,int side) {return angle+(side?SideAngles:0);}

constexpr float spineFlexion=80*degrees,spineExtension=30*degrees,spineSide=35*degrees,spineTwist=45*degrees;
constexpr float neckFlexion=50*degrees,neckExtension=60*degrees,neckSide=45*degrees,neckTwist=80*degrees;
constexpr float shrugUp=40*degrees,shrugDown=10*degrees,protraction=30*degrees,retraction=25*degrees;
constexpr float armBehindLow=60*degrees,armBehindRaised=45*degrees,armAcross=50*degrees;
constexpr float armInward=80*degrees,armOutward=90*degrees,elbowFlexion=150*degrees;
constexpr float forearmTwist=85*degrees,wristFlexion=80*degrees,wristExtension=70*degrees,wristLoaded=90*degrees,wristSide=30*degrees;
constexpr float hipFlexion=130*degrees,hipAbduction=65*degrees,hipExtension=30*degrees,hipAdduction=30*degrees;
constexpr float hipInward=45*degrees,hipOutward=45*degrees,kneeFlexion=155*degrees;
constexpr float toeOut=40*degrees,toeIn=30*degrees;
constexpr float ankleDorsiflexion=38*degrees,anklePlantarflexion=50*degrees,ankleInversion=35*degrees,ankleEversion=15*degrees;

inline float turnAbout(Vec axis,Vec from,Vec to) {
    from=from-axis*dot(from,axis);to=to-axis*dot(to,axis);
    if(length2(from)<1.e-8f||length2(to)<1.e-8f) return 0;
    return math::atan2(dot(axis,cross(from,to)),dot(from,to));
}
inline float armBehindLimit(float raised) {return mix(armBehindLow,armBehindRaised,ramp(35*degrees,58*degrees,raised));}
inline float hipTurn(Basis pelvis,float hand,Vec thigh,Vec shin,float &defined) {
    Vec front=cross(thigh,pelvis.x);
    defined=ramp(.15f,.35f,length(front));
    return defined>0?turnAbout(thigh,-front,shin)*hand:0.f;
}
inline float hipRaiseLimit(float forward,float outward) {
    float size=sq(forward)+sq(outward);
    if(size<1.e-8f) return hipFlexion;
    float a=sq(forward)/size,b=sq(outward)/size;
    return a*(forward>0?hipFlexion:hipExtension)+b*(outward>0?hipAbduction:hipAdduction);
}
inline void trunk(Basis lower,Basis upper,float &bend,float &side,float &twist) {
    Basis local=lower.inverse()*upper;
    Vec axis=local.y;
    bend=math::atan2(axis.z,axis.y);
    side=math::asin(std::clamp(axis.x,-1.f,1.f));
    Vec ahead=align(axis,up)*local.z;
    twist=math::atan2(ahead.x,ahead.z);
}
inline Vec restGirdle(const Fighter &fighter,const Rig &rig,int side) {
    Pose rest;
    rest.at=rig.bind;
    return unit(rig.bind[Shoulder+side]-collarPivot(fighter,rig,rest,side));
}
inline float loadedHand(const Fighter &fighter,const Pose &pose,int side) {
    return std::max(sat(pose.post[side?1:0]),fighter.doll.active?1-ramp(.11f,.32f,pose.at[Wrist+side].y):0.f);
}
constexpr float turnDefined=25*degrees;
inline Angles measure(const Fighter &fighter,const Rig &rig,const Pose &pose) {
    Angles out;
    constexpr float none=std::numeric_limits<float>::quiet_NaN();
    out.value.fill(none);
    auto set=[&](int angle,float value,float low,float high) {out.value[angle]=value;out.range[angle]={low,high};};
    float bend,side,twist;
    trunk(pose.rotation[Root],pose.rotation[Chest],bend,side,twist);
    set(SpineBend,bend,-spineExtension,spineFlexion);
    set(SpineSide,side,-spineSide,spineSide);
    set(SpineTwist,twist,-spineTwist,spineTwist);
    trunk(pose.rotation[Chest],pose.rotation[Head],bend,side,twist);
    set(NeckBend,bend,-neckExtension,neckFlexion);
    set(NeckSide,side,-neckSide,neckSide);
    set(NeckTwist,twist,-neckTwist,neckTwist);
    Basis chest=pose.rotation[Chest],pelvis=pose.rotation[Root];
    for(int s:{0,sideStride}) {
        float hand=s?-1.f:1.f;
        int index=s?1:0;
        auto at=[&](int angle){return sided(angle,s);};
        Vec collar=collarPivot(fighter,rig,pose,s);
        Vec girdle=unit(chest.inverse()*(pose.at[Shoulder+s]-collar)),rest=restGirdle(fighter,rig,s);
        set(at(Shrug),math::asin(std::clamp(girdle.y,-1.f,1.f))-math::asin(std::clamp(rest.y,-1.f,1.f)),-shrugDown,shrugUp);
        set(at(Protract),math::asin(std::clamp(girdle.z,-1.f,1.f))-math::asin(std::clamp(rest.z,-1.f,1.f)),-retraction,protraction);
        Vec upper=unit(pose.at[Elbow+s]-pose.at[Shoulder+s]),fore=unit(pose.at[Wrist+s]-pose.at[Elbow+s]);
        Vec local=chest.inverse()*upper;
        float raised=math::acos(std::clamp(-local.y,-1.f,1.f));
        set(at(ArmBehind),math::asin(std::clamp(-local.z,-1.f,1.f)),-pi,armBehindLimit(raised));
        set(at(ArmAcross),math::asin(std::clamp(-local.x*hand,-1.f,1.f)),-pi,armAcross);
        float flex=math::acos(std::clamp(dot(upper,fore),-1.f,1.f));
        set(at(ElbowBend),flex,0,elbowFlexion);
        if(flex>turnDefined) set(at(ArmTurn),turnAbout(upper,align(-chest.y,upper)*chest.z,fore)*hand,-armOutward,armInward);
        Basis grip=pose.rotation[Wrist+s]*jointFrame(rig.handAxis(s),rig.palm[index]);
        Vec hinge=cross(fore,upper);
        if(flex>8*degrees) set(at(ForearmTwist),turnAbout(fore,unit(hinge)*-hand,(align(grip.x,fore)*grip).y)*hand,-forearmTwist,forearmTwist);
        Vec reach=grip.inverse()*fore;
        set(at(WristBend),math::atan2(reach.y,reach.x),-wristFlexion,mix(wristExtension,wristLoaded,loadedHand(fighter,pose,s)));
        set(at(WristSide),math::asin(std::clamp(reach.z,-1.f,1.f)),-wristSide,wristSide);

        Vec thigh=unit(pose.at[Knee+s]-pose.at[Hip+s]),shin=unit(pose.at[Ankle+s]-pose.at[Knee+s]);
        Vec leg=pelvis.inverse()*thigh;
        set(at(HipRaise),math::acos(std::clamp(-leg.y,-1.f,1.f)),0,hipRaiseLimit(leg.z,leg.x*hand));
        float knee=math::acos(std::clamp(dot(thigh,shin),-1.f,1.f));
        set(at(KneeBend),knee,0,kneeFlexion);
        if(knee>turnDefined) {
            float defined,turn=hipTurn(pelvis,hand,thigh,shin,defined);
            if(defined>=1) set(at(HipTurn),turn,-hipOutward,hipInward);
            Vec toe=pose.rotation[Ankle+s]*ballPivot(fighter.id);
            set(at(ToeTurn),turnAbout(shin,thigh,toe)*hand,-toeIn,toeOut);
        }
        Vec stand=unit(rig.bind[Knee+s]-rig.bind[Ankle+s]),tilt=pose.rotation[Ankle+s].inverse()*-shin;
        set(at(AnkleBend),math::atan2(tilt.z,tilt.y)-math::atan2(stand.z,stand.y),-anklePlantarflexion,ankleDorsiflexion);
        set(at(AnkleRoll),(math::asin(std::clamp(tilt.x,-1.f,1.f))-math::asin(std::clamp(stand.x,-1.f,1.f)))*hand,-ankleEversion,ankleInversion);
    }
    return out;
}

constexpr float margin=2*degrees,solved=.5f*degrees;

inline Basis trunkFrame(float bend,float side,float twist) {
    Vec axis{math::sin(side),math::cos(side)*math::cos(bend),math::cos(side)*math::sin(bend)};
    return align(up,axis)*yaw(twist);
}
inline bool holdTrunk(Basis lower,Basis &upper,float back,float fore,float lean,float turn) {
    float bend,side,twist;
    trunk(lower,upper,bend,side,twist);
    float b=std::clamp(bend,margin-back,fore-margin),s=std::clamp(side,margin-lean,lean-margin),t=std::clamp(twist,margin-turn,turn-margin);
    if(b==bend&&s==side&&t==twist) return false;
    upper=lower*trunkFrame(b,s,t);
    return true;
}
inline float shoulderExcess(Basis chest,float hand,Vec upper,Vec fore) {
    Vec local=chest.inverse()*upper;
    float raised=math::acos(std::clamp(-local.y,-1.f,1.f));
    float behind=math::asin(std::clamp(-local.z,-1.f,1.f)),across=math::asin(std::clamp(-local.x*hand,-1.f,1.f));
    float excess=std::max(0.f,behind-armBehindLimit(raised)+margin)+std::max(0.f,across-armAcross+margin);
    float flex=math::acos(std::clamp(dot(upper,fore),-1.f,1.f));
    float turn=turnAbout(upper,align(-chest.y,upper)*chest.z,fore)*hand;
    return excess+(std::max(0.f,turn-armInward+margin)+std::max(0.f,-turn-armOutward+margin))*ramp(10*degrees,turnDefined,flex);
}
inline float palmTwist(float hand,Vec upper,Vec fore,Basis grip) {
    Vec hinge=cross(fore,upper);
    if(length2(hinge)<1.e-6f) return 0;
    return turnAbout(fore,unit(hinge)*-hand,(align(grip.x,fore)*grip).y)*hand;
}
inline void humanArm(Pose &pose,const Pose &previous,const Rig &rig,int side,float planted,float floor) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    float hand=side?-1.f:1.f;
    auto &joint=pose.at;
    Basis chest=pose.rotation[Chest];
    Vec socket=joint[shoulder];
    float a=rig.span(shoulder,elbow),b=rig.span(elbow,wrist);
    auto excess=[&](Vec bend,Vec end) {
        Vec upper=unit(bend-socket),fore=unit(end-bend);
        float total=shoulderExcess(chest,hand,upper,fore)+std::max(0.f,floor-bend.y)/a;
        float lean=length(flat(fore)),bent=ramp(.14f,.34f,length(cross(fore,upper)));
        if(planted>0&&lean>.1f) {
            float twist=palmTwist(hand,upper,fore,jointFrame(flat(fore),-up));
            total+=planted*bent*ramp(.1f,.3f,lean)*std::max(0.f,std::abs(twist)-forearmTwist+margin);
        }
        return total;
    };
    const float stride=5*degrees;
    float least=excess(joint[elbow],joint[wrist]);
    if(least<=solved) return;
    Vec axis=unit(joint[wrist]-socket),offset=joint[elbow]-socket;
    auto swivel=[&](float angle){return socket+turnAround(axis,angle)*offset;};
    Vec carried=chest*(previous.rotation[Chest].inverse()*(previous.at[elbow]-previous.at[shoulder]));
    float best=0,chosen=0,score=1.e9f;
    bool found=false;
    for(float sign:{1.f,-1.f}) for(int step=1;step<=36;step++) {
        float angle=sign*step*stride,value=excess(swivel(angle),joint[wrist]);
        if(value<least) {least=value;best=angle;}
        if(value>solved) continue;
        float outside=angle-sign*stride,inside=angle;
        for(int pass=0;pass<10;pass++) {
            float middle=.5f*(outside+inside);
            (excess(swivel(middle),joint[wrist])<=solved?inside:outside)=middle;
        }
        float cost=std::abs(inside)*a*.2f+length(swivel(inside)-socket-carried);
        if(cost<score) {score=cost;chosen=inside;found=true;}
        break;
    }
    if(found) {joint[elbow]=swivel(chosen);return;}
    Vec fore=joint[wrist]-swivel(best);
    Vec local=chest.inverse()*unit(swivel(best)-socket);
    for(int pass=0;pass<2;pass++) {
        float back=math::sin(armBehindLimit(math::acos(std::clamp(-local.y,-1.f,1.f)))-margin);
        if(-local.z>back) {
            Vec rest=unit(Vec{local.x,local.y,0},Vec{0,-1,0})*std::sqrt(1-sq(back));
            local={rest.x,rest.y,-back};
        }
        float edge=math::sin(armAcross-margin);
        if(-local.x*hand>edge) {
            Vec rest=unit(Vec{0,local.y,local.z},Vec{0,-1,0})*std::sqrt(1-sq(edge));
            local={-hand*edge,rest.y,rest.z};
        }
    }
    Vec upper=chest*local,bend=socket+upper*a;
    Vec lower=unit(fore);
    float flex=math::acos(std::clamp(dot(upper,lower),-1.f,1.f));
    if(flex>10*degrees) {
        float turn=turnAbout(upper,align(-chest.y,upper)*chest.z,lower)*hand;
        float over=std::max(0.f,turn-armInward+margin)-std::max(0.f,-turn-armOutward+margin);
        lower=turnAround(upper,-over*hand)*lower;
    }
    Vec end=bend+lower*b;
    float drop=joint[wrist].y-bend.y;
    if((planted>.5f||joint[wrist].y<.12f)&&std::abs(drop)<b)
        end=bend+unit(flat(lower),flat(chest.z))*std::sqrt(sq(b)-sq(drop))+up*drop;
    joint[elbow]=bend;
    joint[wrist]=end;
}
inline void humanWrist(Pose &pose,const Rig &rig,int side,float planted) {
    int elbow=Elbow+side,wrist=Wrist+side,index=side?1:0;
    float hand=side?-1.f:1.f;
    Vec upper=unit(pose.at[elbow]-pose.at[elbow-1]),fore=unit(pose.at[wrist]-pose.at[elbow]);
    Vec hinge=cross(fore,upper);
    Basis rest=jointFrame(rig.handAxis(side),rig.palm[index]);
    Basis grip=pose.rotation[wrist]*rest;
    float twistLimit=mix(pi,forearmTwist-margin,ramp(.14f,.34f,length(hinge)));
    Vec medial=unit(hinge,grip.z)*-hand;
    auto twistOf=[&](Basis frame){return turnAbout(fore,medial,(align(frame.x,fore)*frame).y)*hand;};
    Vec level=flat(fore);
    float lean=length(level);
    bool changed=false;
    if(planted>0&&lean>.05f) {
        Vec straight=level/lean;
        float window=math::asin(std::min(1.f,math::sin(wristSide-6*degrees)/lean));
        float start=turnAbout(up,straight,flat(grip.x));
        auto over=[&](float angle){return std::abs(twistOf(turnAround(up,angle-start)*grip))-twistLimit;};
        float angle=std::clamp(start,-window,window);
        if(over(angle)>0) {
            float nearest=angle,least=over(angle);
            bool found=false;
            for(int step=1;step<=24&&!found;step++) for(float sign:{1.f,-1.f}) {
                float trial=angle+sign*step*window/12;
                if(std::abs(trial)>window) continue;
                float value=over(trial);
                if(value<least) {least=value;nearest=trial;}
                if(value>0) continue;
                float outside=trial-sign*window/12,inside=trial;
                for(int pass=0;pass<8;pass++) {
                    float middle=.5f*(outside+inside);
                    (over(middle)<=0?inside:outside)=middle;
                }
                nearest=inside;found=true;
                break;
            }
            angle=nearest;
        }
        if(angle!=start) {grip=turnAround(up,(angle-start)*planted)*grip;changed=true;}
    }
    Vec local=grip.inverse()*fore;
    float twist=twistOf(grip),extension=math::atan2(local.y,local.x),deviation=math::asin(std::clamp(local.z,-1.f,1.f));
    float turned=std::clamp(twist,-twistLimit,twistLimit);
    float extended=std::clamp(extension,margin-wristFlexion,mix(wristExtension,wristLoaded,planted)-margin);
    float deviated=std::clamp(deviation,5*degrees-wristSide,wristSide-5*degrees);
    if(turned!=twist||extended!=extension||deviated!=deviation) {
        Basis neutral=jointFrame(fore,turnAround(fore,turned*hand)*medial);
        Vec fingers=neutral*Vec{math::cos(deviated)*math::cos(extended),-math::cos(deviated)*math::sin(extended),-math::sin(deviated)};
        grip=align(fore,fingers)*neutral;
        changed=true;
    }
    if(!changed) return;
    pose.rotation[wrist]=grip*rest.inverse();
    pose.knuckles[index]=pose.rotation[wrist]*rig.handAxis(side);
}
inline void holdNeck(const Rig &rig,Pose &pose) {
    Basis head=pose.rotation[Head];
    if(!holdTrunk(pose.rotation[Chest],head,neckExtension,neckFlexion,neckSide,neckTwist)) return;
    Basis change=head*pose.rotation[Head].inverse();
    Pose seated=pose;
    seatHead(rig,seated);
    Vec offset=pose.at[Head]-seated.at[Head];
    pose.rotation[Neck]=partialRotation(change,.5f)*pose.rotation[Neck];
    pose.rotation[Head]=head;
    seatHead(rig,pose);
    pose.at[Head]+=change*offset;
}
inline Basis limbTurn(Vec oldNear,Vec oldFar,Vec nextNear,Vec nextFar) {
    Basis swing=align(oldNear,nextNear);
    Vec axis=unit(nextNear);
    float bent=std::min(length(cross(unit(oldNear),unit(oldFar))),length(cross(axis,unit(nextFar))));
    return turnAround(axis,turnAbout(axis,swing*oldFar,nextFar)*ramp(.05f,.2f,bent))*swing;
}
inline void setLimb(Pose &pose,int root,Vec origin,Vec bend,Vec end) {
    Vec a=pose.at[root+1]-pose.at[root],b=pose.at[root+2]-pose.at[root+1];
    Vec c=bend-origin,d=end-bend;
    pose.rotation[root]=limbTurn(a,b,c,d)*pose.rotation[root];
    pose.rotation[root+1]=limbTurn(b,a,d,c)*pose.rotation[root+1];
    pose.at[root]=origin;
    pose.at[root+1]=bend;
    pose.at[root+2]=end;
}
inline float legExcess(Basis pelvis,float hand,Vec thigh,Vec shin) {
    Vec leg=pelvis.inverse()*thigh;
    float raise=math::acos(std::clamp(-leg.y,-1.f,1.f));
    float knee=math::acos(std::clamp(dot(thigh,shin),-1.f,1.f));
    float defined,turn=hipTurn(pelvis,hand,thigh,shin,defined);
    return std::max(0.f,raise-hipRaiseLimit(leg.z,leg.x*hand)+margin)+
        (std::max(0.f,turn-hipInward+margin)+std::max(0.f,-turn-hipOutward+margin))*ramp(10*degrees,turnDefined,knee)*defined;
}
inline void holdLeg(const Rig &rig,Pose &pose,int side) {
    int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
    float hand=side?-1.f:1.f;
    Basis pelvis=pose.rotation[Root];
    Vec socket=pose.at[hip],bend=pose.at[knee],end=pose.at[ankle];
    float span=rig.span(hip,knee),floor=std::min(bend.y,.055f)-.002f;
    auto excess=[&](Vec joint) {
        return legExcess(pelvis,hand,unit(joint-socket),unit(end-joint))+std::max(0.f,floor-joint.y)/span;
    };
    float least=excess(bend);
    if(least<=solved||length2(end-socket)<1.e-6f) return;
    Vec axis=unit(end-socket),offset=bend-socket;
    auto swivel=[&](float angle) {return socket+turnAround(axis,angle)*offset;};
    const float stride=4*degrees,reluctance=.5f;
    float chosen=0;
    bool held=false;
    for(int step=1;step<=45&&reluctance*step*stride<least;step++) for(float sign:{1.f,-1.f}) {
        float angle=sign*step*stride,value=excess(swivel(angle));
        float cost=std::max(0.f,value-solved)+reluctance*std::abs(angle);
        if(cost<least) {least=cost;chosen=angle;held=value<=solved;}
    }
    if(chosen==0) return;
    if(held) {
        float outside=chosen-std::copysign(stride,chosen),angle=chosen;
        for(int pass=0;pass<10;pass++) {
            float middle=.5f*(outside+angle);
            (excess(swivel(middle))<=solved?angle:outside)=middle;
        }
        setLimb(pose,hip,socket,swivel(angle),end);
        return;
    }
    float low=chosen-stride,high=chosen+stride;
    auto cost=[&](float angle) {return excess(swivel(angle))+reluctance*std::abs(angle);};
    for(int pass=0;pass<12;pass++) {
        float first=low+(high-low)/3,second=high-(high-low)/3;
        (cost(first)<cost(second)?high:low)=cost(first)<cost(second)?second:first;
    }
    setLimb(pose,hip,socket,swivel(.5f*(low+high)),end);
}
inline void floorHinge(Pose &pose,int root,float floor) {
    Vec origin=pose.at[root],bend=pose.at[root+1],end=pose.at[root+2];
    if(bend.y>=floor) return;
    Vec axis=unit(end-origin),center=origin+axis*dot(bend-origin,axis),normal=up-axis*axis.y;
    float radius=length(bend-center);
    if(length2(normal)<1e-7f||radius<.0001f) return;
    float lift=std::clamp((floor-center.y)/(radius*length(normal)),-1.f,1.f);
    normal=unit(normal);
    Vec tangent=cross(axis,normal);
    if(dot(tangent,bend-center)<0) tangent=-tangent;
    setLimb(pose,root,origin,center+(normal*lift+tangent*std::sqrt(1-sq(lift)))*radius,end);
}
constexpr float restSlack=.03f;
inline void layLimb(Pose &pose,int root,float hingeFloor,float endFloor,float amount) {
    Vec origin=pose.at[root],bend=pose.at[root+1],end=pose.at[root+2];
    float upper=length(bend-origin),lower=length(end-bend),reach=(upper+lower)*.998f;
    Vec goal=end;
    float raised=end.y-endFloor-restSlack;
    if(raised>0) goal.y-=raised*amount;
    goal=origin+limit(goal-origin,(upper+lower)*.9995f);
    Vec hinge=bend;
    auto sag=[&](Vec tip) {
        hinge=jointIK(origin,tip,bend-origin,upper,lower);
        float line=origin.y+(tip.y-origin.y)*upper/(upper+lower);
        return hinge.y-std::max(hingeFloor,line)-restSlack;
    };
    float held=sag(goal);
    if(held>0) {
        float drop=goal.y-origin.y;
        Vec straight=origin+unit(flat(goal-origin),flat(bend-origin))*std::sqrt(std::max(0.f,sq(reach)-sq(drop)))+up*drop;
        float low=0,high=1;
        for(int step=0;step<8;step++) {
            float middle=.5f*(low+high);
            (sag(mix(goal,straight,middle))>0?low:high)=middle;
        }
        goal=mix(goal,straight,high*amount);
        sag(goal);
    }
    if(raised>0||held>0) setLimb(pose,root,origin,hinge,goal);
}
inline void restLimbs(const Fighter &fighter,const Rig &rig,Pose &pose) {
    const Doll &doll=fighter.doll;
    float from=doll.thrownBy==Idle?.2f:.62f;
    float limp=fighter.vitality<=0&&doll.active?ramp(from,from+.4f,doll.ground):0.f;
    limp*=1-ramp(.15f,.45f,std::abs(pose.rotation[Root].x.y));
    if(limp<=0) return;
    float scale=fighter.stats().height/1.8f;
    for(int side:{0,sideStride}) {
        layLimb(pose,Shoulder+side,.10f,.10f,limp);
        int foot=side/sideStride;
        layLimb(pose,Hip+side,.084f*scale,soleHeight(pose.rotation[Ankle+side],rig,foot,pose.forefoot[foot]),limp);
    }
}
inline void enforce(const Fighter &fighter,const Rig &rig,Pose &pose) {
    restLimbs(fighter,rig,pose);
    holdNeck(rig,pose);
    for(int side:{0,sideStride}) {
        if(fighter.vitality<=0&&fighter.doll.active) floorHinge(pose,Shoulder+side,.085f);
        humanWrist(pose,rig,side,loadedHand(fighter,pose,side));
        holdLeg(rig,pose,side);
        if(fighter.doll.active) floorHinge(pose,Hip+side,.05f);
    }
}
}
