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
        motion.reach=ramp(knee?.38f:mix(.60f,.62f,crowd),1.05f,phase)*(1-ramp(.02f,.57f,returnTime));
        if(!knee) motion.outside=1-ramp(.67f,1.24f,fighter.moveRange);
        else if(fighter.earlyKneePlant) {
            motion.lift*=ramp(3.75f,6.5f,age);
            motion.outside=ramp(6,9,age)*(1-ramp(9.5f,10.75f,age));
        }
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
        if(action==Chop&&fighter.lowAngle>0) motion.lift=ramp(0,.60f,phase)*(1-ramp(.31f,.98f,returnTime));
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
    } else if(action==Hook) {
        float drive=std::min(age,contact);
        float strike=drive/(1.23f+(fighter.id?.11f:.04f)*(1-ramp(.72f,1.12f,fighter.moveRange)));
        motion.reach=ramp(.15f*start,start*1.08f,strike)*(1-motion.recoil);
        motion.swing=ramp(.62f*start,start+4.f,strike);
        motion.turn=ramp(.19f*start,start+2,strike)*(1-ramp(contact+.7f,end-1,age));
        motion.shift=ramp(0,start+.5f,drive)*(1-ramp(contact+1,end-1,age));
        motion.pivot=ramp(.34f*start,start+1.f,drive)*(1-ramp(contact+1,end-2,age));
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
Vec kickAnkle(const Fighter &fighter,const Fighter &other,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole) {
    int offset=sideStride-fighter.leadSide();
    float upper=rig.span(Hip+offset,Knee+offset),lower=rig.span(Knee+offset,Ankle+offset);
    if(linearKick(fighter.move)) {
        bool knee=fighter.move==ShortKnee;
        Vec across=cross(up,fighter.forward)*fighter.stats().lead;
        Vec line=unit(fighter.forward+across*(knee?.09f:.045f));
        float height=std::clamp((fighter.aim.y-hip.y-.16f)/(upper+lower),.21f,.50f);
        auto direction=[&](float angle){return line*std::sin(angle)-up*std::cos(angle);};
        Vec drivePole=unit(line+up*motion.lift-across*.09f);
        pole=knee?mix(drivePole,pole,1-ramp(0,.65f,motion.lift)):drivePole;
        Vec travel;
        if(knee) {
            float thigh=mix(.98f,2.05f,motion.reach),shin=mix(-1.12f,-.71f,motion.reach);
            travel=hip+direction(thigh)*upper+direction(shin)*lower;
        } else {
            float clearance=1-ramp(.04f,.30f,dot(other.pos-fighter.pos,across));
            Vec chamber=hip+line*.176f-up*.218f-across*(.155f*motion.outside*clearance);
            Vec extension=hip+direction(1.73f+height)*upper+direction(1.41f+height)*lower;
            float range=std::max(fighter.moveRange,length(other.pos-fighter.pos));
            float upright=ramp(.615f,.625f,other.pose.at[Waist].y/other.stats().height);
            float crowded=upright*(1-ramp(.67f,.78f,range));
            Vec arc=up*.079f+(up*.03f-line*.18f)*crowded;
            travel=mix(chamber,extension,motion.reach)+arc*std::sin(pi*motion.reach);
        }
        Vec swing=mix(planted,travel,motion.lift);
        if(knee&&motion.outside>0) swing-=across*(.055f*motion.outside);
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
    float incline=motion.reach,highKnee=0;
    if(fighter.move==Chop&&fighter.lowAngle>0) {
        float height=std::clamp(fighter.aim.y,.18f,.42f);
        float downswing=std::atan2(height-hip.y,std::max(.27f,length(flat(fighter.aim-hip))));
        incline=mix(incline,downswing,fighter.lowAngle*ramp(.36f,.92f,motion.turn)*(1-motion.fold));
    }
    if(fighter.move==Round&&fighter.connected) {
        int rear=sideStride-other.leadSide();
        const auto &caught=other.interrupted.at;
        Vec thigh=caught[Knee+rear]-caught[Hip+rear];
        float raised=ramp(.16f,.32f,thigh.y);
        float crowd=1-ramp(.78f,.98f,fighter.moveRange);
        float lateral=dot(thigh,-inside);
        highKnee=crowd*ramp(.36f,.39f,thigh.y)*ramp(.05f,.11f,lateral);
        float crossed=highKnee*ramp(0,.02f,dot(caught[Ankle+rear]-caught[Hip+rear],inside));
        incline+=raised*crowd*.34f*ramp(0,mix(.16f,.13f,crossed),motion.fold)*(1-ramp(.21f,.94f,motion.fold));
        float across=crowd*ramp(.27f,.31f,thigh.y)*ramp(.18f,.24f,lateral);
        float outward=std::max(across,highKnee)*ramp(0,.44f,motion.fold);
        float clearance=outward*(1-ramp(.30f,1.f,motion.fold));
        incline+=mix(.26f*clearance,.40f*outward*motion.lift,highKnee);
        angle+=(.23f+.12f*highKnee)*clearance;
        reach=mix(reach,upper+lower-.006f,clearance*ramp(.82f,.92f,fighter.moveRange));
    }
    Vec radial=forward*std::cos(angle)-inside*std::sin(angle);
    Vec tangent=inside*std::cos(angle)+forward*std::sin(angle);
    Vec swing=hip+(radial*std::cos(incline)+up*std::sin(incline))*reach;
    Vec lead=tangent*(.21f+motion.turn*.71f)+up*(1-.61f*motion.turn)+forward*.19f;
    pole=mix(pole,lead,motion.lift);
    if(fighter.connected&&motion.fold<1) {
        float early=1-sq(1-sat(motion.fold/.22f));
        float release=mix(ramp(0,.18f,motion.fold),early,highKnee);
        Vec axis=unit(fighter.contactPoint);
        Vec hinge=fighter.contactKnee;
        Vec normal=unit(hinge-axis*dot(hinge,axis),pole);
        swing=hip+unit(mix(axis,unit(swing-hip),release))*mix(length(fighter.contactPoint),reach,release);
        pole=mix(normal,pole,release);
    }
    if(fighter.move==Chop&&fighter.lowAngle>0) {
        float fold=motion.fold,span=upper+lower;
        if(fold>0) {
            Vec chamber=-forward*.035f-inside*.225f-up*(span*.65f);
            Vec ankle=mix(fighter.contactPoint,chamber,fold)-forward*(.099f*std::sin(pi*fold));
            Vec axis=unit(ankle);
            Vec start=unit(fighter.contactPoint);
            Vec normal=unit(fighter.contactKnee-start*dot(start,fighter.contactKnee));
            Vec from=align(start,axis)*normal;
            Vec end=forward-inside*.36f;
            Vec to=unit(end-axis*dot(axis,end));
            float twist=std::atan2(dot(axis,cross(from,to)),dot(from,to));
            swing=mix(swing,hip+ankle,fighter.lowAngle);
            pole=mix(pole,turnAround(axis,twist*fold)*from,fighter.lowAngle*motion.lift);
        } else {
            float load=(1-ramp(.24f,.79f,motion.turn))*fighter.lowAngle;
            Vec chamber=hip+(forward*.215f-inside*.41f-up*.65f)*span;
            swing=mix(swing,chamber,load);
            pole=mix(pole,forward-inside*.22f+up*.54f,load*motion.lift);
        }
    }
    return mix(planted,swing,motion.lift);
}
Basis shoeAxis(Vec shin,Vec pole,Vec forward) {
    Vec along=unit(shin,-up);
    Vec toe=unit(pole-along*dot(pole,along),forward);
    Vec across=unit(cross(-along,toe),cross(up,forward));
    return {across,-along,cross(across,-along)};
}
float soleHeight(Basis rotation,const Rig &rig,int foot,float flex) {
    Vec down=rotation.inverse()*-up;
    if(down.y<-.999999f) return rig.bind[Ankle+foot*sideStride].y;
    float clearance=0;
    if(flex>0) {
        Vec ankle=rig.bind[Ankle+foot*sideStride];
        Vec pivot={0,-ankle.y,rig.skeleton[foot?24:8].z-ankle.z};
        Basis bend=pitch(-flex);
        for(Vec point:rig.shoes[foot]) clearance=std::max(clearance,dot(bendToes(point,pivot,bend),down));
    } else for(Vec point:rig.shoes[foot]) clearance=std::max(clearance,dot(point,down));
    return clearance+.001f;
}
static float followThrough(float start,float end,float age,float slope) {
    float phase=sat((age-start)/(end-start));
    return ease(phase)-slope*sq(phase)*(1-phase);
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
    } else if(tie.move==FootSweep) {
        float draw=followThrough(6,21,age,.38f);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.27f-across*.16f,engage)-axis*(.07f*draw);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.21f+across*.11f,engage)-across*(.47f*draw);
        owner.forward=yaw(-sign*.54f*draw)*tie.heading[tie.owner];
        other.forward=yaw(-sign*.91f*draw)*tie.heading[1-tie.owner];
    } else if(tie.move==ShoulderThrow) {
        float enter=ramp(1,10,age),cast=ramp(11,21,age);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.088f-across*.112f,enter)-axis*(.066f*cast);
        float load=(.046f*ramp(1,6,age)+.050f*ramp(8,12,age))*(1-ramp(13,17,age));
        float clear=.255f*cast+.115f*ramp(15,20,age);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.158f+across*.015f,ramp(3,11,age));
        other.pos+=across*clear+axis*(load-.625f*followThrough(12,21,age,1.18f));
        owner.forward=yaw(sign*(2.82f*enter+.24f*cast))*tie.heading[tie.owner];
        other.forward=yaw(sign*pi*ramp(14,21,age))*tie.heading[1-tie.owner];
    } else if(tie.move==Trip) {
        float drive=ramp(8,21,age);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.235f-across*.061f,engage)+axis*(.137f*drive);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.26f+across*.046f,engage)+(axis*.20f+across*.06f)*followThrough(8,21,age,1.f);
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
    float carry=age*sq(1-sat(age/9.f))/ticksPerSecond;
    for(int index:{0,1}) fight.player[index].pos+=tie.entryVelocity[index]*carry;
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
        if(tie.move==FootSweep) {
            float collect=ramp(2,11,age),brush=ramp(10,20,age);
            if(index==tie.owner&&foot==lead) {
                Vec outer=tie.soles[1-tie.owner][caught]+side*.135f;
                feet[foot]=mix(start,outer,collect)+side*(.08f*std::sin(pi*collect)-.40f*brush)-axis*(.07f*brush);
                feet[foot].y=start.y+.052f*std::sin(pi*collect)+.10f*brush;
                pose.rotation[ankle]=pose.rotation[ankle]*yaw(-.72f*collect)*pitch(.32f*brush);
            } else if(index!=tie.owner) {
                float slide=foot==caught?brush:ramp(14,21,age);
                feet[foot]+=side*((foot==caught?-.39f:.08f)*slide)+axis*(.10f*slide)+up*((foot==caught?.18f:.055f)*slide);
                pose.rotation[ankle]=pose.rotation[ankle]*roll(.39f*slide);
            }
        } else if(tie.move==ShoulderThrow) {
            if(index==tie.owner) {
                float step=foot==lead?ramp(0,6,age):ramp(6,11,age);
                Vec plant=tie.anchor+side*(foot==lead?-.29f:.071f)+axis*(foot==lead?-.245f:.018f);
                feet[foot]=mix(start,plant,step)-axis*(.133f*std::sin(pi*step));
                feet[foot].y=start.y+.077f*std::sin(pi*step);
                pose.rotation[ankle]=pose.rotation[ankle]*yaw(owner.stats().lead*step*2.83f);
            } else {
                float lift=ramp(foot==caught?11.4f:13.f,22.5f,age);
                float trail=ramp(12,21,age);
                feet[foot]=mix(start,tie.anchor+axis*(foot==caught?.29f:.38f)+side*(foot==caught?.43f:.142f),trail);
                feet[foot].y=start.y+lift*(foot==caught?1.46f:1.38f);
                pose.rotation[ankle]=yaw(owner.stats().lead*trail*2.74f)*pose.rotation[ankle]*pitch(-1.10f*lift);
            }
        } else if(tie.move==Trip) {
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
                pose.rotation[ankle]=blendBasis(other.interrupted.rotation[ankle],pose.rotation[ankle],slide);
                pose.rotation[ankle]=pose.rotation[ankle]*pitch(-.37f*slide);
            } else {
                float height=fight.rigs[other.id].bind[ankle].y;
                Vec stance=tie.anchor+axis*.55f-side*.22f;
                float lift=.58f*ramp(6,18,age);
                Vec pivot=ballPivot(other.id);
                Basis flatShoe=pose.rotation[ankle];
                pose.rotation[ankle]=flatShoe*pitch(lift);
                pose.forefoot[foot]=lift;
                feet[foot]=mix(flat(start),stance,ramp(0,.12f,start.y-height))+
                    flat(flatShoe*pivot-pose.rotation[ankle]*pivot);
            }
        } else if(index==tie.owner) {
            float step=foot==lead?ramp(0,8,age):ramp(7,15,age);
            feet[foot]=mix(start,tie.anchor+side*(foot==lead?-.29f:.055f)+axis*(foot==lead?-.14f:.03f),step);
            feet[foot]-=axis*((foot==lead?.17f:.149f)*std::sin(pi*step));
            feet[foot].y=start.y+.069f*std::sin(pi*step);
            pose.rotation[ankle]=pose.rotation[ankle]*yaw(owner.stats().lead*step*2.62f);
        } else {
            float trail=ramp(foot==caught?8.f:11.f,21,age);
            if(foot!=caught) {
                float height=fight.rigs[other.id].bind[ankle].y;
                Vec stance=tie.anchor+axis*.46f-side*.18f+up*height;
                feet[foot]=mix(start,stance,ramp(.10f,.36f,start.y-height));
            }
            feet[foot]+=axis*((foot==caught?.21f:.09f)*drive)+side*(.25f*drive)+up*(trail*(foot==caught?.55f:.76f));
            pose.rotation[ankle]=yaw(owner.stats().lead*trail*1.53f)*pose.rotation[ankle]*pitch(.78f*trail);
        }
        feet[foot].y=std::max(feet[foot].y,soleHeight(pose.rotation[ankle],fight.rigs[fight.player[index].id],foot,pose.forefoot[foot]));
    }
}
}
