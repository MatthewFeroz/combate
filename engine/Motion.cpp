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
    bool clash=length2(fighter.rebound)>0;
    float driveAge=clash?std::min(age,contact):age;
    if(clash) {
        motion.elapsed=std::max(0.f,age-contact)/ticksPerSecond;
        motion.shift=ramp(0,start+.5f,driveAge)*(1-ramp(contact,end-1,age));
        motion.turn=ramp(start*turnStart,start+2,driveAge)*(1-ramp(contact,end-1,age));
        motion.recoil=ramp(contact,mix(contact,end,.53f),age);
    }
    if(linearKick(action)) {
        float returnTime=(age-contact)/(end-contact);
        bool knee=action==ShortKnee;
        float crowd=1-ramp(.65f,knee?.94f:1.47f,fighter.moveRange);
        float delay=crowd*(knee?(fighter.id?2.7f:1.55f):4.75f);
        float phase=std::min(age,contact)/(start+2.f+delay);
        float room=knee?0.f:ramp(.94f,1.20f,fighter.moveRange);
        motion.lift=ramp(mix(.11f,.20f,room),knee?.94f:mix(.72f,.81f,room),phase)*(1-ramp(.31f,.96f,returnTime));
        if(knee&&fighter.judoka()&&!fighter.fromClinch&&!fighter.earlyKneePlant&&age<start) {
            const FootPlant &support=fighter.feet[fighter.leadSide()/sideStride];
            if(!support.walking&&support.duration==5.f/ticksPerSecond) {
                float planted=age-support.duration*ticksPerSecond;
                motion.lift=std::min(motion.lift,sat((planted+.5f)*.18f));
            }
        }
        motion.pivot=.24f*ramp(.12f,.87f,phase)*(1-ramp(.12f,.82f,returnTime));
        motion.pelvis=(knee?.44f:.63f)*motion.turn;
        motion.reach=ramp(knee?.38f:mix(.61f,.62f,crowd),1.05f,phase)*(1-ramp(.02f,.57f,returnTime));
        if(!knee) motion.outside=1-ramp(.67f,1.24f,fighter.moveRange);
        else if(fighter.earlyKneePlant) {
            motion.lift*=ramp(3.75f,6.5f,age);
            motion.outside=ramp(6,9,age)*(1-ramp(9.5f,10.75f,age));
        }
        motion.fold=ramp(.02f,.61f,returnTime);
        if(!knee&&fighter.connected) {
            motion.fold=ramp(.0f,.79f,returnTime);
            motion.lift=std::min(motion.lift,1-ramp(.34f,.84f,returnTime));
        }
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
        float open=action==Round&&!fighter.downKick()?.36f+.64f*ramp(.72f,1.24f,fighter.moveRange):0;
        float rotation=(driveAge-prep)/(start+1.f-prep);
        if(fighter.stomp()) {
            float climb=ramp(0.f,start*.62f,driveAge);
            float smash=ramp(start*.44f,start+2.5f,driveAge);
            motion.lift=ramp(0.f,start*.55f,age)*(1-ramp(.38f,.98f,returnTime));
            motion.turn=climb*(1-ramp(.05f,.85f,returnTime));
            motion.pivot=.18f*motion.turn;
            motion.pelvis=.22f*motion.turn;
            motion.counterArm=.42f*motion.turn;
            motion.counterHand=.45f*motion.turn;
            motion.swing=climb;
            motion.reach=smash;
            motion.fold=ramp(0,.72f,returnTime);
        } else {
            motion.lift=ramp(0,.40f,phase)*(1-ramp(.36f,.94f,returnTime));
            if(fighter.downKick()) motion.lift=ramp(0,.60f,phase)*(1-ramp(.31f,.98f,returnTime));
            motion.pivot=ramp(prep,start+.5f,driveAge)*(1-ramp(.19f,.91f,returnTime));
            motion.pelvis=curve(hipDrive,rotation)*(1-ramp(.05f,.86f,returnTime));
            motion.counterArm=ramp(.15f,.96f,rotation)*(1-ramp(.05f,.79f,returnTime));
            motion.counterHand=ramp(.26f,1.02f,rotation)*(1-ramp(.12f,.85f,returnTime));
            motion.fold=ramp(0,.57f,returnTime);
            float arc=curve(sweep,drive);
            if(action==Round&&!fighter.downKick()) arc+=mix(.33f,.12f,open)*ramp(.45f,.78f,drive)*(1-ramp(.78f,1.02f,drive));
            motion.swing=mix(arc,1.64f,motion.fold);
            float flexion=mix(curve(kneeFlexion,drive),curve(roundFlexion,drive),open);
            motion.bend=mix(flexion*(action==Chop||fighter.downKick()?.82f:1.f),82.f,ramp(0,.43f,returnTime))*pi/180.f;
            motion.reach=mix(action==Round&&!fighter.downKick()?curve(elevation,drive):curve(lowElevation,drive),-.91f,motion.fold);
            motion.turn=ramp(.14f,1.02f,rotation)*(1-ramp(.02f,.81f,returnTime));
        }
    } else if(action==Hook) {
        float drive=std::min(age,contact);
        float prepare=ramp(.25f*start,start+.35f,drive);
        float release=std::ceil(contact);
        float returning=sat((age-release)/((fighter.connected?.68f:.78f)*(end-release)));
        motion.recoil=fighter.connected?mix(ease(returning),1-sq(1-returning),.34f):ease(returning);
        motion.reach=prepare*(1-motion.recoil);
        motion.swing=ramp(.73f*start,start+3.52f,drive);
        float follow=std::min(age,contact+.75f);
        motion.turn=ramp(.35f*start,start+2.2f,follow)*(1-ramp(contact+1,end-1,age));
        motion.shift=ramp(.21f*start,start+1,follow)*(1-ramp(contact+2,end-1,age));
        motion.pivot=ramp(.2f*start,start+1.f,follow)*(1-ramp(contact+2,end-2,age));
    } else if(isPunch(action)) {
        float proximity=1-ramp(.55f,1.f,length(flat(fighter.aim-fighter.pos)));
        float delay=start*proximity*.56f;
        float phase=(age-delay)/(start+(action==Lead?2.6f:3.6f)-delay);
        motion.reach=(action==Lead?curve(leadReach,phase):curve(rearReach,phase))*(1-motion.recoil);
    } else {
        float enter=fighter.enterTurn;
        motion.reach=ramp(enter+(start-enter)*.17f,start+1,age)*(1-motion.recoil);
    }
    return motion;
}
Vec kickAnkle(const Fighter &fighter,const Fighter &other,const StrikeMotion &motion,const Rig &rig,Vec hip,Vec planted,Vec &pole) {
    int offset=sideStride-fighter.leadSide();
    float upper=rig.span(Hip+offset,Knee+offset),lower=rig.span(Knee+offset,Ankle+offset);
    if(linearKick(fighter.move)) {
        bool knee=fighter.move==ShortKnee;
        if(!knee&&fighter.connected) {
            Vec foot=planted;
            Vec home=jointIK(hip,foot,pole,upper,lower)-hip;
            Vec thigh=fighter.contactKnee,shin=fighter.contactPoint-thigh;
            if(length2(fighter.rebound)>0) {
                Basis deflect=kickDeflection(fighter,motion.elapsed);
                thigh=deflect*thigh;
                shin=deflect*shin;
            }
            float drop=motion.fold;
            float upward=ramp(.1f,1.8f,fighter.rebound.y)*ramp(.08f,.34f,fighter.contactKnee.y);
            float clearance=upward*ramp(0,.095f,motion.elapsed)*(1-ramp(.23f,.94f,drop));
            Vec hinge=unit(cross(thigh,shin),cross(up,fighter.forward));
            Vec target=foot-hip-home;
            Vec lateral=cross(up,fighter.forward);
            auto angle=[&](Vec leg) {
                float a=math::atan2(dot(leg,fighter.forward),-leg.y);
                return a<-.5f*pi?a+2*pi:a;
            };
            auto open=[&](Vec leg) {
                return math::asin(std::clamp(dot(unit(leg),lateral),-1.f,1.f));
            };
            auto frame=[&](float flex,float out) {
                Vec line=fighter.forward*math::sin(flex)-up*math::cos(flex);
                return Basis{lateral*math::cos(out)-line*math::sin(out),cross(line,lateral),
                             line*math::cos(out)+lateral*math::sin(out)};
            };
            float begin=angle(thigh),endAngle=angle(home),spread=open(thigh),finish=open(home);
            float flex=mix(begin,endAngle,drop),out=mix(spread,finish,drop);
            if(length2(fighter.rebound)>0) {
                float recoil=math::sin(pi*drop);
                Vec away=unit(flat(fighter.rebound),-fighter.forward);
                out+=dot(away,lateral)*(.14f*recoil+.43f*clearance);
                flex+=.38f*clearance-.32f*recoil*(1-ramp(.95f,2.2f,begin));
            }
            auto twist=[](Basis axes,Vec axis) {
                return math::atan2(dot(axes.y,axis),dot(axes.x,axis));
            };
            Basis swing=frame(flex,out);
            float from=twist(frame(begin,spread),hinge);
            float to=twist(frame(endAngle,finish),unit(cross(home,target),hinge));
            Vec travel=swing.z*upper;
            Vec normal=turnAround(swing.z,mix(from,to,drop))*swing.x;
            float start=math::atan2(length(cross(thigh,shin)),dot(thigh,shin));
            float end=math::atan2(length(cross(home,target)),dot(home,target));
            float curl=ramp(.15f,1.f,drop);
            float fold=mix(start,end,curl)-.34f*clearance+.46f*math::sin(pi*drop)*(1-ramp(.78f,2.25f,start));
            Vec ankle=travel+turnAround(normal,fold)*unit(travel)*lower;
            pole=cross(ankle,normal);
            return hip+ankle;
        }
        Vec across=cross(up,fighter.forward)*fighter.stats().lead;
        Vec line=unit(fighter.forward+across*(knee?.09f:.045f));
        float height=std::clamp((fighter.aim.y-hip.y-.16f)/(upper+lower),.21f,.50f);
        auto direction=[&](float angle){return line*math::sin(angle)-up*math::cos(angle);};
        Vec drivePole=unit(line+up*motion.lift-across*.09f);
        pole=mix(drivePole,pole,1-ramp(0,.65f,motion.lift));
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
            float reach=motion.reach;
            float raise=math::sin(pi*reach);
            travel=mix(chamber,extension,reach)+arc*raise;
            float room=ramp(.94f,1.20f,fighter.moveRange);
            if(room>0) {
                Vec base=planted;
                Vec start=jointIK(hip,base,pole,upper,lower);
                float thigh=mix(2.12f,1.73f+height,reach)+.51f*raise;
                float shin=mix(-.34f,1.41f+height,reach)+.05f*raise;
                auto swing=[&](Vec begin,float end,float bend) {
                    Vec axis=unit(begin);
                    float pitch=math::atan2(dot(axis,line),-axis.y);
                    float open=math::asin(std::clamp(dot(axis,across),-1.f,1.f));
                    float lane=mix(open,bend,motion.lift);
                    return unit(direction(mix(pitch,end,motion.lift))*math::cos(lane)+across*math::sin(lane));
                };
                float lane=motion.outside*clearance*(1-reach);
                Vec upperLeg=swing(start-hip,thigh,-.15f*lane);
                Vec lowerLeg=swing(base-start,shin,-.18f*lane);
                pole=mix(pole,upperLeg,room);
                return mix(mix(planted,travel,motion.lift),hip+upperLeg*upper+lowerLeg*lower,room);
            }
        }
        Vec swing=mix(planted,travel,motion.lift);
        if(knee&&fighter.fromClinch) {
            float open=ramp(0,.70f,motion.lift);
            bool inside=other.stats().lead==fighter.stats().lead;
            pole+=across*((inside?.42f:-.15f)*open*(1-motion.reach));
            swing-=across*((inside?.09f:.105f)*open);
            float angle=fighter.judoka()?(inside?.47f:.37f)*(1-.6f*ramp(.43f,.98f,motion.reach)):.16f;
            Basis lift=turnAround(cross(line,up),angle*open);
            swing=hip+lift*(swing-hip);
            pole=lift*pole;
        }
        if(knee&&motion.outside>0) swing-=across*(.055f*motion.outside);
        if(fighter.connected) {
            swing=mix(hip+fighter.contactPoint,swing,motion.fold);
            pole=mix(unit(fighter.contactKnee),pole,motion.fold);
        }
        return swing;
    }
    if(fighter.stomp()) {
        Vec forward=fighter.forward,inside=cross(up,forward)*fighter.stats().lead;
        float span=upper+lower;
        Vec toAim=fighter.aim-hip;
        Vec flatAim=limit(flat(toAim),span*.76f);
        Vec target=hip+flatAim;
        target.y=std::clamp(fighter.aim.y,.13f,.26f);
        Vec stompOffset=limit(target-hip,span-.014f);
        Vec chamber=hip+flatAim*.38f-inside*(.04f*span)-up*(.38f*span);
        Vec stompPole=unit(forward*1.15f+up*.45f-inside*.14f);
        float liftPhase=ease(motion.swing);
        float drivePhase=mix(ease(motion.reach),motion.reach*motion.reach,.25f);
        Vec swing=mix(planted,chamber,liftPhase);
        swing=mix(swing,hip+stompOffset,drivePhase);
        float back=ease(motion.fold);
        pole=mix(pole,stompPole,liftPhase*(1-back));
        if(motion.fold>0) {
            Vec from=hip+fighter.contactPoint;
            Vec arc=up*(.10f*span*math::sin(pi*back));
            swing=mix(from,planted,back)+arc;
            if(length2(fighter.contactKnee)>1e-6f)
                pole=mix(unit(fighter.contactKnee),pole,back);
        }
        return swing;
    }
    float reach=std::sqrt(sq(upper)+sq(lower)+2*upper*lower*math::cos(motion.bend));
    Vec forward=fighter.forward,inside=cross(up,forward)*fighter.stats().lead;
    Vec aim=unit(flat(fighter.aim-hip),forward);
    float angle=motion.swing-std::clamp(math::asin(std::clamp(dot(inside,aim),-1.f,1.f)),-.38f,.38f)*motion.turn;
    float incline=motion.reach,highKnee=0;
    if(fighter.downKick()) {
        float height=std::clamp(fighter.aim.y,.18f,.42f);
        float downswing=math::atan2(height-hip.y,std::max(.27f,length(flat(fighter.aim-hip))));
        incline=mix(incline,downswing,fighter.groundBias()*ramp(.36f,.92f,motion.turn)*(1-motion.fold));
    }
    if(fighter.move==Round&&!fighter.downKick()&&fighter.connected) {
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
    Vec radial=forward*math::cos(angle)-inside*math::sin(angle);
    Vec tangent=inside*math::cos(angle)+forward*math::sin(angle);
    Vec swing=hip+(radial*math::cos(incline)+up*math::sin(incline))*reach;
    Vec lead=tangent*(.21f+motion.turn*.71f)+up*(1-.61f*motion.turn)+forward*.19f;
    pole=mix(pole,lead,motion.lift);
    if(fighter.connected&&motion.fold<1) {
        float early=1-sq(1-sat(motion.fold/.22f));
        float release=mix(ramp(0,.18f,motion.fold),early,highKnee);
        if(fighter.move==Chop&&!fighter.downKick()) release=mix(release,motion.fold,1-ramp(.73f,1.1f,fighter.moveRange));
        Vec axis=unit(fighter.contactPoint);
        Vec hinge=fighter.contactKnee;
        Vec normal=unit(hinge-axis*dot(hinge,axis),pole);
        swing=hip+unit(mix(axis,unit(swing-hip),release))*mix(length(fighter.contactPoint),reach,release);
        pole=mix(normal,pole,release);
    }
    if(fighter.downKick()) {
        float fold=motion.fold,span=upper+lower;
        if(fold>0) {
            Vec chamber=-forward*.035f-inside*.225f-up*(span*.65f);
            Vec ankle=mix(fighter.contactPoint,chamber,fold)-forward*(.099f*math::sin(pi*fold));
            Vec axis=unit(ankle);
            Vec start=unit(fighter.contactPoint);
            Vec normal=unit(fighter.contactKnee-start*dot(start,fighter.contactKnee));
            Vec from=align(start,axis)*normal;
            Vec end=forward-inside*.36f;
            Vec to=unit(end-axis*dot(axis,end));
            float twist=math::atan2(dot(axis,cross(from,to)),dot(from,to));
            swing=mix(swing,hip+ankle,fighter.groundBias());
            pole=mix(pole,turnAround(axis,twist*fold)*from,fighter.groundBias()*motion.lift);
            if(fighter.move==Round&&fighter.connected&&fold<1&&other.doll.active&&other.doll.ground>Doll::rollLimit) {
                float gather=ramp(Doll::rollLimit,bracePlant,other.doll.ground)*(1-ramp(rearPlant,riseTime,other.doll.ground));
                float pull=gather*(1-sq(1-sat(fold/.28f)))*(1-ramp(.32f,1,fold));
                Vec thigh=unit(fighter.contactKnee);
                thigh.y*=1-ramp(.25f,.8f,std::abs(dot(thigh,inside)));
                Basis withdraw=align(thigh,thigh-forward*(.24f*pull));
                swing=hip+withdraw*(swing-hip);
                pole=withdraw*pole;
            }
        } else {
            float load=(1-ramp(.24f,.79f,motion.turn))*fighter.groundBias();
            Vec chamber=hip+(forward*.215f-inside*.41f-up*.65f)*span;
            swing=mix(swing,chamber,load);
            pole=mix(pole,forward-inside*.22f+up*.54f,load*motion.lift);
        }
    }
    if(length2(fighter.rebound)>0) {
        Basis deflect=kickDeflection(fighter,motion.elapsed);
        swing=hip+deflect*(swing-hip);
        pole=deflect*pole;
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
    if(keyedThrow(tie.move)) {placeThrow(fight,age);return;}
    Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    Vec axis=tie.direction;
    float sign=owner.stats().lead;
    Vec across=cross(up,axis)*sign;
    float engage=ramp(0,9,age);
    if(tie.move==Clinch) {
        Vec pressure=axis*(.017f*math::sin(age*.17f)*engage);
        float room=fight.plum()?.36f:.31f;
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*room-across*.049f,engage)+pressure;
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*room+across*.049f,engage)+pressure;
    } else if(tie.move==FootSweep) {
        float draw=followThrough(6,21,age,.38f);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.39f-across*.04f,engage)-axis*(.11f*draw);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.21f+across*.11f,engage)-across*(.47f*draw);
        owner.forward=yaw(-sign*.54f*draw)*tie.heading[tie.owner];
        other.forward=yaw(-sign*1.12f*draw)*tie.heading[1-tie.owner];
        Vec opening=cross(up,owner.forward)*sign;
        float room=dot(owner.pos-tie.soles[tie.owner][1-owner.leadSide()/sideStride],opening);
        owner.pos+=opening*(std::max(0.f,.118f-room)*ramp(14,21,age));
    } else if(tie.move==Trip) {
        float drive=ramp(8,21,age);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.305f-across*.070f,engage)+axis*(.112f*drive);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.26f+across*.046f,engage)+(axis*.20f+across*.06f)*followThrough(8,21,age,1.f);
        owner.forward=yaw(sign*.17f*drive)*tie.heading[tie.owner];
        other.forward=yaw(-sign*.22f*drive)*tie.heading[1-tie.owner];
    } else if(tie.move==Sasae) {
        SasaeStep step{age};
        float plant=step.plant(),pivot=step.pivot();
        Vec support=tie.anchor-axis*.310f+across*.237f;
        Vec retreat=tie.anchor-axis*.35f+across*.055f;
        owner.pos=mix(mix(tie.origin[tie.owner],retreat,plant),support,ramp(4,16,age));
        owner.pos+=(-axis*.048f+across*.012f)*step.tip();
        float turn=-.41f*plant-1.01f*pivot-.58f*step.tip();
        owner.forward=yaw(sign*turn)*tie.heading[tie.owner];
        Vec load=tie.anchor+axis*.241f-across*.091f;
        float cast=followThrough(14,Tie::sasaeFrames,age,.81f);
        other.pos=mix(tie.origin[1-tie.owner],load,ramp(1,19,age))-(axis*.37f+across*.45f)*cast;
        other.forward=yaw(-sign*(.16f*pivot+2.14f*step.tip()))*tie.heading[1-tie.owner];
    } else {
        float stepIn=ramp(0,8.5f,age);
        float reap=followThrough(11.5f,21,age,.56f);
        owner.pos=mix(tie.origin[tie.owner],tie.anchor-axis*.14f+across*.40f,stepIn)+axis*(.22f*reap);
        other.pos=mix(tie.origin[1-tie.owner],tie.anchor+axis*.32f-across*.18f,engage)+(axis*.20f-across*.06f)*reap;
        owner.forward=yaw(sign*(.14f*stepIn-.28f*reap))*tie.heading[tie.owner];
        other.forward=yaw(sign*(.08f*stepIn-.16f*reap))*tie.heading[1-tie.owner];
    }
    float carry=age*sq(1-sat(age/9.f))/ticksPerSecond;
    for(int index:{0,1}) fight.player[index].pos+=tie.entryVelocity[index]*carry;
}
void clinchFeet(const Fight &fight,int index,float age,Vec (&feet)[2],Pose &pose) {
    const Tie &tie=fight.tie;
    const Fighter &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    int lead=owner.leadSide()/sideStride,caught=other.leadSide()/sideStride;
    Vec axis=tie.direction,side=cross(up,axis)*owner.stats().lead;
    ShoulderPivot pivot{age};
    auto clearance=[&](Basis foot,Basis shoe,Vec reach,Vec away) {
        auto edge=[](const ContactHull &hull,Vec normal) {
            float span=0;
            for(Vec point:hull) span=std::max(span,dot(point,normal));
            return span;
        };
        float width=.25f;
        for(float slope:{-.24f,-.12f,0.f,.12f,.24f}) {
            Vec normal=away+axis*slope;
            float a=edge(fight.rigs[owner.id].shoes[lead],foot.inverse()*-normal);
            float b=edge(fight.rigs[other.id].shoes[caught],shoe.inverse()*normal);
            width=std::min(width,a+b-dot(reach,normal));
        }
        return width;
    };
    for(int foot:{0,1}) {
        int ankle=Ankle+foot*sideStride;
        Vec start=tie.soles[index][foot];
        feet[foot]=start;
        if(tie.move==Clinch) continue;
        if(tie.move==FootSweep) {
            float collect=ramp(1,9,age),brush=ramp(9,19,age);
            if(index==tie.owner&&foot==lead) {
                Vec partner=tie.soles[1-tie.owner][caught];
                Vec away=dot(start-partner,side)<0?-side:side;
                Vec shoe=other.feet[caught].heading;
                Vec reach=(shoe-axis)*.098f;
                float width=clearance(facing(axis),facing(shoe),reach,away);
                Vec outer=partner+away*std::max(.089f,width+(lead==caught?-.001f:.002f))+reach;
                float lane=owner.stats().lead==other.stats().lead?.343f:.282f;
                Vec finish=owner.pos+owner.forward*.155f+cross(up,owner.forward)*(owner.stats().lead*lane);
                feet[foot]=mix(mix(start,outer,collect),finish,brush)+(away*.088f-axis*.087f)*math::sin(pi*brush);
                feet[foot].y=start.y+.058f*math::sin(pi*collect)+.024f*collect+.084f*brush;
                pose.rotation[ankle]=blendBasis(pose.rotation[ankle],facing(axis),collect)*pitch(.26f*brush);
            } else if(index!=tie.owner) {
                float turn=-owner.stats().lead*1.12f;
                Vec cast=yaw(turn)*tie.heading[index];
                Vec outside=cross(up,cast)*(foot?-1.f:1.f);
                float reach=dot(outside,axis)>0?.34f:.17f;
                Vec finish=tie.anchor+axis*.26f-side*.36f+outside*.22f+cast*reach;
                float carry=followThrough(foot==caught?9.f:7.5f,21,age,.64f);
                feet[foot]=mix(start,finish,carry)+axis*(.13f*math::sin(pi*carry));
                feet[foot].y=start.y+(foot==caught?.12f:.054f)*carry+.009f*math::sin(pi*carry);
                if(foot!=caught) {
                    float raised=std::max(0.f,start.y-fight.rigs[other.id].bind[ankle].y);
                    feet[foot].y-=raised*ramp(.04f,.20f,raised)*ramp(1,19,age);
                }
                pose.rotation[ankle]=yaw(turn*carry)*pose.rotation[ankle]*pitch(-.13f*carry);
            } else {
                feet[foot].y=mix(start.y,fight.rigs[owner.id].bind[ankle].y,ramp(0,4,age));
            }
        } else if(tie.move==Trip) {
            if(index==tie.owner&&foot!=lead) {
                float step=ramp(0,7,age);
                feet[foot]=mix(start,tie.anchor-axis*.304f-side*.242f,step);
                feet[foot].y=start.y+.066f*math::sin(pi*step);
                pose.rotation[ankle]=blendBasis(pose.rotation[ankle],facing(axis)*yaw(-owner.stats().lead*.99f),step);
            } else if(index==tie.owner||foot==caught) {
                Vec partner=tie.soles[1-tie.owner][caught];
                Vec away=dot(tie.soles[tie.owner][lead]-partner,side)<0?-side:side;
                float hook=ramp(7,14,age),reap=ramp(14,21,age);
                Vec cast=yaw(-owner.stats().lead*.22f)*tie.heading[1-tie.owner];
                Vec outside=cross(up,cast)*other.stats().lead;
                Vec finish=tie.anchor+axis*.46f+side*.106f+outside*.159f+cast*.423f;
                Vec caughtFoot=mix(partner,finish,reap);
                Basis shoe=other.interrupted.rotation[Ankle+caught*sideStride]*pitch(-.24f*reap);
                if(index==tie.owner) {
                    Vec reach=(flat(shoe.z)-axis)*.068f;
                    float width=clearance(facing(axis)*pitch(.14f),shoe,reach,away);
                    Vec heel=caughtFoot+reach+away*std::max(.089f,width+.002f);
                    feet[foot]=mix(start,heel,hook)+away*(.045f*math::sin(pi*hook));
                    feet[foot].y=start.y+.059f*math::sin(pi*hook)+.038f*hook+.145f*reap;
                    pose.rotation[ankle]=blendBasis(pose.rotation[ankle],facing(axis),hook)*pitch(.14f*hook);
                } else {
                    feet[foot]=caughtFoot;
                    feet[foot].y=start.y+.149f*reap;
                    pose.rotation[ankle]=shoe;
                }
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
        } else if(tie.move==Sasae) {
            SasaeStep step{age};
            float sign=owner.stats().lead;
            float plant=step.plant(),close=step.close(),clear=step.clear();
            Vec block=step.catchPoint(tie,side,lead);
            const Rig &rig=fight.rigs[fight.player[index].id];
            float ground=rig.bind[ankle].y;
            Basis startShoe=fight.player[index].interrupted.rotation[ankle];
            if(index==tie.owner&&foot==lead) {
                Vec base=tie.anchor-axis*.240f+side*.368f;
                feet[foot]=mix(start,base+up*ground,plant)+(up*.064f-axis*.09f)*math::sin(pi*plant);
                pose.rotation[ankle]=blendBasis(startShoe,facing(axis)*yaw(-sign*1.47f),plant);
            } else if(index==tie.owner) {
                Basis prop=facing(axis)*yaw(-sign*1.47f)*roll(sign*1.08f)*pitch(-.17f);
                Vec stop=block-axis*(other.judoka()?.229f:.172f)+side*.116f+up*.223f;
                Vec recover=tie.anchor-axis*.517f-side*.020f+up*ground;
                feet[foot]=mix(mix(start,stop,close),recover,clear);
                feet[foot]+=up*(.093f*math::sin(pi*close)+.03f*math::sin(pi*clear));
                pose.rotation[ankle]=blendBasis(blendBasis(startShoe,prop,close),facing(axis)*yaw(-sign*2.17f),clear);
            } else {
                bool stopped=foot==lead;
                float reach=ramp(4,Tie::blockFrame,age);
                float release=followThrough(stopped?19:16,Tie::sasaeFrames,age,.57f);
                float reachLift=.045f+.094f*ramp(.08f,.40f,length(flat(block-start)));
                Vec front=block+up*(ground+.009f+reachLift*.65f*math::sin(pi*reach));
                Vec past=tie.anchor+axis*(stopped?.493f:.664f)-side*(stopped?.002f:.479f)+up*(stopped?.212f:.474f);
                Vec from=stopped?mix(start,front,reach):start;
                if(!stopped) {
                    float heel=.67f*ramp(8,17,age);
                    Vec ball=ballPivot(other.id);
                    from+=startShoe*(ball-pitch(heel)*ball);
                    startShoe=startShoe*pitch(heel);
                    pose.forefoot[foot]=heel*(1-ramp(16,22,age));
                }
                feet[foot]=mix(from,past,release);
                feet[foot]+=axis*((stopped?.105f:.114f)*math::sin(pi*release));
                Basis shoe=facing(-axis)*yaw(-sign*.22f);
                Basis stepIn=stopped?blendBasis(startShoe,shoe,reach):startShoe;
                pose.rotation[ankle]=yaw(-sign*1.80f*release)*stepIn*pitch(.61f*release);
            }
        } else if(index==tie.owner) {
            float ground=fight.rigs[owner.id].bind[ankle].y;
            if(foot==lead) {
                float step=ramp(0,8.5f,age);
                Vec plant=tie.anchor-axis*.06f+side*.48f+up*ground;
                feet[foot]=mix(start,plant,step)+(up*.07f+side*.16f-axis*.06f)*math::sin(pi*step);
                pose.rotation[ankle]=blendBasis(pose.rotation[ankle],facing(axis)*yaw(owner.stats().lead*.18f),step);
            } else {
                // Beat 1: trail outside with the hip (never crossing opponent's leg); Beat 2: swing cleanly past outer knee; Beat 3: reap back
                float gather=ramp(0,7.0f,age);
                float swing=ramp(5.5f,12.5f,age);
                float reap=followThrough(11.5f,21,age,.52f);
                Vec ready=tie.anchor-axis*.36f+side*.28f+up*ground;
                Vec chamber=tie.anchor+axis*.40f+side*.25f+up*(ground+.34f);
                Vec sweepBack=owner.pos-axis*.56f+side*.22f+up*(ground+.52f);
                Vec pass=tie.anchor+axis*.22f+side*.16f+up*(ground+.20f);
                Vec positioned=mix(start,ready,gather)+up*(.04f*math::sin(pi*gather));
                Vec mid=mix(positioned,chamber,swing)+(up*.05f+side*.06f)*math::sin(pi*swing);
                feet[foot]=mix(mid,sweepBack,reap)+(pass-mix(chamber,sweepBack,.5f))*math::sin(pi*reap);
                Basis cocked=facing(axis)*pitch(-.24f);
                Basis reaped=facing(axis)*pitch(.70f);
                pose.rotation[ankle]=blendBasis(blendBasis(pose.rotation[ankle],cocked,swing),reaped,reap);
            }
        } else {
            float ground=fight.rigs[other.id].bind[ankle].y;
            float hand=foot?-1.f:1.f;
            bool outer=dot(cross(up,tie.heading[index])*hand,side)>0;
            float load=ramp(0,9.5f,age);
            float reap=followThrough(outer?11.5f:12.5f,21,age,.52f);
            Vec braced=tie.anchor+axis*(outer?.31f:.45f)-side*(outer?.10f:.32f)+up*ground;
            Vec swept=other.pos-axis*(outer?.52f:.38f)-side*(outer?.09f:.30f)+up*(ground+(outer?.72f:.52f));
            Vec baseFoot=mix(start,braced,load);
            feet[foot]=mix(baseFoot,swept,reap)+(up*.08f-axis*.08f)*math::sin(pi*reap);
            pose.rotation[ankle]=blendBasis(pose.rotation[ankle],facing(-axis)*pitch(.64f),reap);
        }
        feet[foot].y=std::max(feet[foot].y,soleHeight(pose.rotation[ankle],fight.rigs[fight.player[index].id],foot,pose.forefoot[foot]));
    }
}
}
