#include "Motion.hpp"

namespace fl {
namespace {
struct Sample {float phase,value;};
template<size_t Count> float curve(const Sample (&keys)[Count],float phase) {
    if(phase<=keys[0].phase) return keys[0].value;
    auto slope=[&](size_t index) {
        return (keys[index+1].value-keys[index].value)/(keys[index+1].phase-keys[index].phase);
    };
    auto tangent=[&](size_t index) {
        if(index==0||index==Count-1) return 0.f;
        float left=slope(index-1),rightSlope=slope(index);
        return left*rightSlope<=0?0.f:2*left*rightSlope/(left+rightSlope);
    };
    for(size_t index=1;index<Count;index++) if(phase<=keys[index].phase) {
        float span=keys[index].phase-keys[index-1].phase;
        float ratio=(phase-keys[index-1].phase)/span;
        float bias=mix(tangent(index-1),-tangent(index),ratio);
        return mix(keys[index-1].value,keys[index].value,ease(ratio))+span*ratio*(1-ratio)*bias;
    }
    return keys[Count-1].value;
}
constexpr Sample leadReach[]={{0,0},{.33f,.04f},{.58f,.20f},{.79f,.54f},{1,1}};
constexpr Sample rearReach[]={{0,0},{.37f,.01f},{.64f,.14f},{.81f,.47f},{1,1}};
constexpr Sample kneeFlexion[]={{0,15},{.18f,28},{.36f,60},{.52f,85},{.65f,94},{.79f,83},{.92f,47},{1,23},{1.12f,18}};
constexpr Sample roundFlexion[]={{0,39},{.25f,56},{.46f,85},{.59f,93},{.72f,73},{.84f,42},{.94f,21},{1.06f,16}};
constexpr Sample hipDrive[]={{0,0},{.26f,.13f},{.48f,.33f},{.68f,.66f},{.88f,.95f},{1.07f,1}};
constexpr Sample sweep[]={{0,2.5f},{.27f,2.02f},{.55f,1.30f},{.75f,.86f},{.91f,.35f},{1,0},{1.18f,-.41f}};
constexpr Sample elevation[]={{0,-1.18f},{.24f,-1.09f},{.54f,-.69f},{.76f,-.16f},{.92f,.28f},{1,.38f},{1.18f,.39f}};
constexpr Sample lowElevation[]={{0,-1.18f},{.25f,-1.06f},{.6f,-.71f},{.88f,-.46f},{1,-.41f},{1.18f,-.45f}};
}
StrikeMotion strikeMotion(const Fighter &fighter,float age) {
    StrikeMotion motion;
    Move action=fighter.move;
    if(action==Idle) return motion;
    bool kick=isKick(action);
    float start=fighter.start(action),end=fighter.duration(action);
    float contact=fighter.contactAge>=0?fighter.contactAge:start+moves[action].active;
    motion.load=ramp(0,start*.38f,age)*(1-ramp(start*.38f,start,age));
    motion.recoil=ramp(contact+.15f,mix(contact,end,.72f),age);
    motion.shift=ramp(0,start+.5f,age)*(1-ramp(contact+1,end-1,age));
    float turnStart=action==Lead?mix(.60f,.19f,ramp(.61f,.82f,fighter.moveRange)):.19f;
    motion.turn=ramp(start*turnStart,start+2,age)*(1-ramp(contact+.7f,end-1,age));
    if(linearKick(action)) {
        float returnTime=(age-contact)/(end-contact);
        bool knee=action==ShortKnee;
        float crowd=1-ramp(.65f,knee?.94f:1.47f,fighter.moveRange);
        float delay=crowd*(knee?(fighter.id?2.7f:1.55f):4.75f);
        float phase=std::min(age,contact)/(start+2.f+delay);
        motion.lift=ramp(.11f,knee?.94f:.72f,phase)*(1-ramp(.31f,.96f,returnTime));
        motion.pivot=.24f*ramp(.12f,.87f,phase)*(1-ramp(.12f,.82f,returnTime));
        motion.pelvis=.63f*motion.turn;
        motion.reach=ramp(knee?.38f:.60f,1.05f,phase)*(1-ramp(.02f,.57f,returnTime));
        motion.fold=ramp(.02f,.61f,returnTime);
    } else if(kick) {
        float prep=action==Chop?4.f:5.f;
        float chamber=action==Chop?3.18f*(1-ramp(.61f,1.04f,fighter.moveRange)):
            fighter.id?2.65f*(1-ramp(.77f,1.34f,fighter.moveRange)):2.2f*(1-ramp(.69f,1.25f,fighter.moveRange));
        auto progress=[&](float clock) {
            float hold=chamber*ramp(prep,start-.5f,clock);
            return (clock-hold-prep)/(start+2.6f-prep);
        };
        float phase=progress(age);
        float drive=std::min(phase,progress(contact));
        float returnTime=(age-contact)/(end-contact);
        float open=action==Round?.36f+.64f*ramp(.72f,1.24f,fighter.moveRange):0;
        float rotation=(age-prep)/(start+1.f-prep);
        motion.lift=ramp(0,.40f,phase)*(1-ramp(.36f,.94f,returnTime));
        motion.pivot=ramp(prep,start+.5f,age)*(1-ramp(.19f,.91f,returnTime));
        motion.pelvis=curve(hipDrive,rotation)*(1-ramp(.05f,.86f,returnTime));
        motion.counterArm=ramp(.15f,.96f,rotation)*(1-ramp(.05f,.79f,returnTime));
        motion.counterHand=ramp(.26f,1.02f,rotation)*(1-ramp(.12f,.85f,returnTime));
        motion.fold=ramp(0,.57f,returnTime);
        float arc=curve(sweep,drive);
        if(action==Round) arc+=mix(.33f,.12f,open)*ramp(.45f,.78f,drive)*(1-ramp(.78f,1.02f,drive));
        motion.swing=mix(arc,1.64f,motion.fold);
        float flexion=mix(curve(kneeFlexion,drive),curve(roundFlexion,drive),open);
        motion.bend=mix(flexion*(action==Chop?.82f:1.f),82.f,ramp(0,.43f,returnTime))*pi/180.f;
        motion.reach=mix(action==Round?curve(elevation,drive):curve(lowElevation,drive),-.91f,motion.fold);
        motion.turn=ramp(.14f,1.02f,rotation)*(1-ramp(.02f,.81f,returnTime));
    } else if(isPunch(action)) {
        float proximity=1-ramp(.55f,1.f,length(flat(fighter.aim-fighter.pos)));
        float delay=start*proximity*.56f;
        float phase=(age-delay)/(start+(action==Lead?2.6f:3.6f)-delay);
        motion.reach=(action==Lead?curve(leadReach,phase):curve(rearReach,phase))*(1-motion.recoil);
    } else {
        motion.reach=ramp(start*.17f,start+1,age)*(1-motion.recoil);
    }
    return motion;
}
Vec kickAnkle(const Fighter &fighter,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole) {
    int offset=sideStride-fighter.leadSide();
    float upper=rig.span(Hip+offset,Knee+offset),lower=rig.span(Knee+offset,Ankle+offset);
    if(linearKick(fighter.move)) {
        bool knee=fighter.move==ShortKnee;
        Vec across=cross(up,fighter.forward)*fighter.stats().lead;
        Vec line=unit(fighter.forward+across*(knee?.09f:.045f));
        float height=std::clamp((fighter.aim.y-hip.y-.16f)/(upper+lower),.21f,.50f);
        auto direction=[&](float angle){return line*std::sin(angle)-up*std::cos(angle);};
        pole=unit(line+up*motion.lift-across*.09f);
        Vec travel;
        if(knee) {
            float thigh=mix(.98f,2.05f,motion.reach),shin=mix(-1.12f,-.71f,motion.reach);
            travel=hip+direction(thigh)*upper+direction(shin)*lower;
        } else {
            Vec chamber=hip+line*.176f-up*.218f;
            Vec extension=hip+direction(1.73f+height)*upper+direction(1.41f+height)*lower;
            travel=mix(chamber,extension,motion.reach)+up*(.079f*std::sin(pi*motion.reach));
        }
        Vec swing=mix(planted,travel,motion.lift);
        if(fighter.connected) {
            swing=mix(hip+fighter.contactPoint,swing,motion.fold);
            pole=mix(unit(fighter.contactKnee),pole,motion.fold);
        }
        return swing;
    }
    float reach=std::sqrt(sq(upper)+sq(lower)+2*upper*lower*std::cos(motion.bend));
    Vec forward=fighter.forward,inside=cross(up,forward)*fighter.stats().lead;
    Vec aim=unit(flat(fighter.aim-hip),forward);
    float angle=motion.swing-std::clamp(std::asin(std::clamp(dot(inside,aim),-1.f,1.f)),-.38f,.38f)*motion.turn;
    Vec radial=forward*std::cos(angle)-inside*std::sin(angle);
    Vec tangent=inside*std::cos(angle)+forward*std::sin(angle);
    Vec swing=hip+(radial*std::cos(motion.reach)+up*std::sin(motion.reach))*reach;
    Vec lead=tangent*(.21f+motion.turn*.71f)+up*(1-.61f*motion.turn)+forward*.19f;
    pole=mix(pole,lead,motion.lift);
    if(fighter.connected&&motion.fold<1) {
        float release=ramp(0,.18f,motion.fold);
        Vec axis=unit(fighter.contactPoint);
        Vec hinge=fighter.contactKnee;
        Vec normal=unit(hinge-axis*dot(hinge,axis),pole);
        swing=hip+unit(mix(axis,unit(swing-hip),release))*mix(length(fighter.contactPoint),reach,release);
        pole=mix(normal,pole,release);
    }
    return mix(planted,swing,motion.lift);
}
Basis shoeAxis(Vec shin,Vec pole,Vec forward) {
    Vec along=unit(shin,-up);
    Vec toe=unit(pole-along*dot(pole,along),forward);
    Vec across=unit(cross(-along,toe),cross(up,forward));
    return {across,-along,cross(across,-along)};
}
float soleHeight(Basis rotation,const Rig &rig,int foot) {
    Vec down=rotation.inverse()*-up;
    if(down.y<-.999999f) return rig.bind[Ankle+foot*sideStride].y;
    float clearance=0;
    for(Vec point:rig.shoes[foot]) clearance=std::max(clearance,dot(point,down));
    return clearance+.001f;
}
void placeClinch(Fight &fight,float age) {
    const Tie &tie=fight.tie;
    Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    Vec axis=tie.direction;
    float sign=owner.stats().lead;
    Vec across=cross(up,axis)*sign;
    float engage=ramp(0,9,age);
    if(tie.move==Clinch) {
        Vec pressure=axis*(.017f*std::sin(age*.17f)*engage);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.31f-across*.049f,engage)+pressure;
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.31f+across*.049f,engage)+pressure;
    } else if(tie.move==Trip) {
        float drive=ramp(8,21,age);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.235f-across*.061f,engage)+axis*(.137f*drive);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.26f+across*.046f,engage)+axis*(.20f*drive)+across*(.06f*drive);
        owner.forward=yaw(sign*.17f*drive)*tie.heading[tie.owner];
        other.forward=yaw(-sign*.22f*drive)*tie.heading[1-tie.owner];
    } else {
        float enter=ramp(0,14,age),drive=ramp(7,22,age);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-across*.154f-axis*.065f,enter);
        owner.pos-=across*(.067f*std::sin(pi*enter));
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.264f+across*.032f,engage);
        other.pos+=across*(.407f*drive)-axis*(.51f*drive);
        owner.forward=yaw(sign*(2.06f*enter+.66f*drive))*tie.heading[tie.owner];
        other.forward=yaw(sign*2.31f*drive)*tie.heading[1-tie.owner];
    }
}
void clinchFeet(const Fight &fight,int index,float age,Vec (&feet)[2],Pose &pose) {
    const Tie &tie=fight.tie;
    const Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    int lead=owner.leadSide()/sideStride,caught=other.leadSide()/sideStride;
    Vec axis=tie.direction,side=cross(up,axis)*owner.stats().lead;
    float drive=ramp(9,21,age);
    for(int foot:{0,1}) {
        int ankle=Ankle+foot*sideStride;
        Vec start=tie.soles[index][foot];
        feet[foot]=start;
        if(tie.move==Clinch) continue;
        if(tie.move==Trip) {
            if(index==tie.owner&&foot!=lead) {
                float step=ramp(0,8,age);
                feet[foot]=mix(start,tie.anchor-axis*.294f-side*.19f,step);
                feet[foot].y=start.y+.047f*std::sin(pi*step);
            } else if(index==tie.owner) {
                Vec partner=tie.soles[1-tie.owner][caught];
                float hook=ramp(6,13,age),reap=ramp(12,21,age);
                Vec inside=partner+axis*.11f-side*.156f;
                float arc=std::sin(pi*hook);
                feet[foot]=mix(start,inside,hook)+side*(.228f*reap-.092f*arc)-axis*(.27f*reap+.191f*arc);
                feet[foot].y=start.y+.163f*std::sin(pi*std::sqrt(hook))+.115f*reap;
                pose.rotation[ankle]=pose.rotation[ankle]*yaw(-owner.stats().lead*.62f*hook)*pitch(.61f*hook*hook);
            } else if(foot==caught) {
                float slide=ramp(13,21,age);
                feet[foot]+=side*(.229f*slide)-axis*(.156f*slide)+up*(.14f*slide);
                pose.rotation[ankle]=pose.rotation[ankle]*pitch(-.37f*slide);
            }
        } else if(index==tie.owner) {
            float step=foot==lead?ramp(0,8,age):ramp(7,15,age);
            feet[foot]=mix(start,tie.anchor+side*(foot==lead?-.29f:.055f)+axis*(foot==lead?-.14f:.03f),step);
            feet[foot]-=axis*((foot==lead?.17f:.149f)*std::sin(pi*step));
            feet[foot].y=start.y+.069f*std::sin(pi*step);
            pose.rotation[ankle]=pose.rotation[ankle]*yaw(owner.stats().lead*step*2.62f);
        } else {
            float trail=ramp(foot==caught?8.f:11.f,21,age);
            feet[foot]+=axis*((foot==caught?.21f:.09f)*drive)+side*(.25f*drive)+up*(trail*(foot==caught?.55f:.76f));
            pose.rotation[ankle]=yaw(owner.stats().lead*trail*1.53f)*pose.rotation[ankle]*pitch(.78f*trail);
        }
        feet[foot].y=std::max(feet[foot].y,soleHeight(pose.rotation[ankle],fight.rigs[fight.player[index].id],foot));
    }
}
}
