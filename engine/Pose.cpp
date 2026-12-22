#include "JabContact.hpp"
#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"
#include "Anatomy.hpp"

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
static void hookArm(Pose &pose,const Rig &rig,const Fighter &fighter,const StrikeMotion &motion,float gap) {
    int side=fighter.leadSide(),shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    auto &joint=pose.at;
    float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist);
    float span=lower+length(rig.handAxis(side));
    Vec forward=fighter.forward,outward=cross(up,forward)*fighter.stats().lead;
    Vec arm,forearm;
    if(fighter.connected) {
        arm=unit(fighter.contactElbow);
        forearm=unit(fighter.contactPoint-fighter.contactElbow);
    } else {
        Vec reach=fighter.aim-joint[shoulder];
        float standingReach=fighter.judoka()?1.08f:1.13f;
        float overreach=ramp(standingReach+.5f*length(rig.handAxis(side)),standingReach+span,std::min(fighter.moveRange,gap));
        float height=std::clamp(reach.y+.087f*(1-overreach)+.019f*(1-motion.swing),-.12f,mix(.266f,.50f*upper,overreach));
        float lift=std::clamp(height-.023f,-.20f*upper,.727f*upper);
        float a=std::sqrt(sq(upper)-sq(lift));
        float b=std::sqrt(sq(span)-sq(height-lift));
        float across=.060f-dot(joint[shoulder]-fighter.pos,outward);
        float depth=std::max(.115f,dot(reach,forward)+.041f-.208f*(1-motion.swing));
        float spread=math::acos(std::clamp((sq(across)+sq(depth)-sq(a)-sq(b))/(2*a*b),-.59f,.16f+.45f*motion.swing*(1-overreach)));
        float aim=math::atan2(across,depth);
        float arc=aim+math::atan2(b*math::sin(spread),a+b*math::cos(spread));
        arc+=.85f*(.77f-motion.swing);
        auto heading=[&](float angle){return forward*math::cos(angle)+outward*math::sin(angle);};
        arm=(heading(arc)*a+up*lift)/upper;
        forearm=(heading(arc-spread)*b+up*(height-lift))/span;
    }
    Vec guard=joint[elbow]-joint[shoulder];
    Vec ready=unit(joint[wrist]-joint[elbow]);
    float weight=fighter.connected?1-motion.recoil:motion.reach;
    Vec home=guard+ready*span,line=arm*upper+forearm*span;
    float peel=fighter.connected?motion.recoil*math::exp(-4.5f*motion.recoil):0.f;
    Vec withdraw=outward*.54f-forward*.35f+up*.32f;
    float travel=fighter.connected?weight:weight*mix(.67f,1.f,weight);
    Vec returning=mix(home,line,travel)+withdraw*peel;
    Vec axis=unit(returning);
    Vec first=align(home,axis)*unit(guard);
    Vec last=align(line,axis)*arm;
    first=unit(first-axis*dot(first,axis));
    last=unit(last-axis*dot(last,axis));
    float roll=math::atan2(dot(axis,cross(first,last)),dot(first,last));
    Vec pole=turnAround(axis,roll*weight)*first;
    float bend=mix(dot(unit(guard),ready),dot(arm,forearm),travel);
    float lengthArm=std::sqrt(sq(upper)+sq(span)+2*upper*span*bend);
    Vec target=fighter.connected?returning:axis*lengthArm;
    Vec raised=jointIK({},target,pole,upper,span);
    joint[elbow]=joint[shoulder]+raised;
    joint[wrist]=joint[elbow]+unit(target-raised)*lower;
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
static float jointStop(float distance,float limit,float margin) {
    if(distance<=limit-margin) return distance;
    if(distance>=limit+margin) return limit;
    return limit-sq(limit+margin-distance)/(4*margin);
}

static Vec limitSwing(Vec axis,Vec reference,float minimum,Vec fallback) {
    float dotAxis=dot(axis,reference);
    if(dotAxis>=minimum) return axis;
    Vec tangent=axis-reference*dotAxis;
    if(length2(tangent)<1.e-9f) {
        tangent=fallback-reference*dot(fallback,reference);
        if(length2(tangent)<1.e-9f) tangent=cross(reference,std::abs(reference.y)>.9f?right:up);
    }
    return reference*minimum+unit(tangent)*std::sqrt(1-sq(minimum));
}

static Basis jointStep(Basis before,Basis next,float step) {
    Basis delta=next*before.inverse();
    float cosine=.5f*(delta.x.x+delta.y.y+delta.z.z-1);
    if(cosine>=math::cos(step)) return next;
    return partialRotation(delta,step/math::acos(std::max(-1.f,cosine)))*before;
}

static void shoulderTurn(const Rig &rig,Pose &pose,const Pose &prior,int side,Vec collar,Basis carry) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    Vec socket=pose.at[shoulder],upper=pose.at[elbow]-socket,reach=pose.at[wrist]-socket;
    Vec bind=rig.bind[shoulder]-rig.skeleton[side?38:74];
    Basis trunk=pose.rotation[Chest];
    Basis base=align(trunk*bind,socket-collar)*trunk;
    Vec humerus=base*(rig.bind[elbow]-rig.bind[shoulder]);
    Vec radius=base*(rig.bind[wrist]-rig.bind[elbow]);
    Basis rest=jointFrame(humerus,radius);
    auto q=dualQuaternion({jointFrame(upper,reach)*rest.inverse(),{}});
    Vec axis=unit(reach);
    float w=q.scalar,v=dot(q.spin,rest.x);
    float bend=dot(unit(upper),unit(reach-upper));
    float stop=1.57f+.32f*(1-ramp(.15f,.76f,bend));
    Vec previous=align(carry*(prior.at[wrist]-prior.at[shoulder]),axis)*(carry*(prior.at[elbow]-prior.at[shoulder]));
    float travel=.113f*length(cross(axis,upper));
    Vec smooth=followHinge({},reach,upper,previous,travel);
    bool excess=sq(v)>sq(w)*sq(math::tan(.5f*stop));
    if(!excess&&length2(upper-smooth)<1.e-12f) return;
    float best=-1.e6f;
    Vec result=upper;
    if(excess&&bend>.03f) for(float limit:{stop,-stop}) {
        float tangent=math::tan(.5f*limit);
        float a=v-w*tangent;
        float b=dot(axis*w+cross(axis,q.spin),rest.x)+dot(axis,q.spin)*tangent;
        if(a*a+b*b<1.e-9f) continue;
        Vec candidate=turnAround(axis,2*math::atan2(-a,b))*upper;
        float score=dot(candidate,previous+upper*.3f);
        if(score>best) {best=score;result=candidate;}
    }
    result=excess?followHinge({},reach,result,previous,travel):smooth;
    float extended=ramp(.03f,.55f,bend);
    Vec oldForearm=reach-upper;
    if(extended<1&&excess) {
        result=partialRotation(align(upper,result),extended)*upper;
        result=jointIK({},reach,result,length(upper),length(oldForearm));
    }
    if(extended<1) {
        auto swing=dualQuaternion({jointFrame(result,reach)*rest.inverse(),{}});
        if(swing.scalar<0) swing.spin=-swing.spin;
        float twist=2*math::atan2(dot(swing.spin,rest.x),std::abs(swing.scalar));
        float unwind=std::clamp(twist,-stop,stop)-twist;
        reach=result+turnAround(unit(result),unwind)*(reach-result);
        pose.at[wrist]=socket+reach;
    }
    pose.at[elbow]=socket+result;
    pose.rotation[wrist]=align(oldForearm,reach-result)*pose.rotation[wrist];
    rotateArm(pose,rig,side);
}

static void armLimits(const Fighter &body,const Rig &rig,Pose &pose,const Pose &prior,const Pose &start,int side) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    Vec socket=pose.at[shoulder],arm=pose.at[elbow]-socket;
    Vec target=pose.at[wrist],forearm=target-pose.at[elbow];
    float a=rig.span(shoulder,elbow),b=rig.span(elbow,wrist),sum=sq(a)+sq(b),product=2*a*b;
    constexpr float maxBend=147.f*pi/180;
    float shortest=std::sqrt(sum+product*math::cos(maxBend));
    Vec collar=collarPivot(body,rig,pose,side);
    Vec fitted=collar+unit(socket-collar)*fittedBack[body.id].clavicle;
    if(body.doll.active&&length2(socket-fitted)>1.e-12f) {
        Vec pole=align(target-socket,target-fitted)*arm;
        pose.at[shoulder]=socket=fitted;
        pose.at[elbow]=jointIK(socket,target,pole,a,b);
        arm=pose.at[elbow]-socket;
        rotateArm(pose,rig,side);
    }
    float span=fittedBack[body.id].arm;
    auto boundReach=[&](Vec origin,float lo,float hi) {
        Vec delta=target-origin;
        float d=length2(delta);
        if(d<sq(lo+.004f)) target=origin+unit(delta,body.forward)*(-jointStop(-std::sqrt(d),-lo,.004f));
        else if(d>sq(hi)) target=origin+unit(delta,body.forward)*hi;
    };
    boundReach(fitted,shortest,span-.0003f);
    boundReach(socket,shortest,a+b-.0003f);
    auto bendStop=[&](const Pose &previous,float step) {
        float was=length2(previous.at[wrist]-previous.at[shoulder]);
        float now=length2(target-socket);
        float c=std::clamp((was-sum)/product,-1.f,1.f);
        float d=std::clamp((now-sum)/product,-1.f,1.f);
        if(c*d+std::sqrt(std::max(0.f,(1-c*c)*(1-d*d)))>=math::cos(step)) return;
        float flex=math::acos(c)+std::copysign(step,was-now);
        target=socket+unit(target-socket,body.forward)*std::sqrt(sum+product*math::cos(std::clamp(flex,.01f,maxBend)));
    };
    bendStop(prior,0.36f);
    bendStop(start,0.73f);
    if(length2(target-pose.at[wrist])>1.e-12f) {
        Vec pole=align(pose.at[wrist]-socket,target-socket)*arm;
        pose.at[elbow]=jointIK(socket,target,pole,a,b);
        pose.at[wrist]=target;
        rotateArm(pose,rig,side);
        pose.rotation[wrist]=align(forearm,target-pose.at[elbow])*pose.rotation[wrist];
    }
    Basis carry=body.doll.active?pose.rotation[Chest]*prior.rotation[Chest].inverse():Basis{};
    Vec priorArm=carry*(prior.at[elbow]-prior.at[shoulder]);
    if(length2(pose.at[elbow]-socket-priorArm)>.0009f) {
        Vec axis=unit(target-socket);
        Vec previousArm=align(carry*(prior.at[wrist]-prior.at[shoulder]),axis)*priorArm;
        Vec nextArm=pose.at[elbow]-socket;
        float radius=length(cross(axis,nextArm));
        Vec hinge=followHinge(socket,target,pose.at[elbow],socket+previousArm,std::max(.012f,radius*0.36f));
        if(length2(hinge-pose.at[elbow])>1.e-12f) {
            Vec lower=target-pose.at[elbow];
            pose.at[elbow]=hinge;
            rotateArm(pose,rig,side);
            pose.rotation[wrist]=align(lower,target-hinge)*pose.rotation[wrist];
        }
    }
    auto steady=[&](const Pose &source,float cap) {
        Vec next=pose.at[elbow]-socket;
        Vec previous=source.at[elbow]-source.at[shoulder];
        if(body.doll.active) previous=pose.rotation[Chest]*(source.rotation[Chest].inverse()*previous);
        if(dot(next,previous)>=math::cos(cap)*a*a) return;
        Vec directed=followHinge(socket,target,socket+next,socket+previous,.022f);
        if(length2(directed-socket-previous)<length2(next-previous)) {
            pose.at[elbow]=directed;
            pose.rotation[wrist]=align(target-socket-next,target-directed)*pose.rotation[wrist];
            rotateArm(pose,rig,side);
            next=directed-socket;
            if(dot(next,previous)>=math::cos(cap)*a*a) return;
        }
        Vec stop=limitSwing(unit(next),unit(previous),math::cos(cap),body.forward);
        Basis adjust=align(next,stop);
        pose.at[elbow]=socket+adjust*next;
        target=socket+adjust*(target-socket);
        pose.at[wrist]=target;
        for(int j:{shoulder,elbow,wrist}) pose.rotation[j]=adjust*pose.rotation[j];
    };
    steady(prior,0.245f);
    steady(start,0.75f);
    Vec upper=pose.at[elbow]-socket;
    Vec chest=pose.rotation[Chest].z;
    Vec sideAxis=pose.rotation[Chest].x*(side?-1.f:1.f);
    Vec aim=limitSwing(unit(upper),chest,-0.975f,sideAxis);
    aim=limitSwing(aim,-pose.rotation[Chest].y,-0.99f,chest);
    if(length2(aim-unit(upper))>1.e-9f) {
        Basis adjust=align(upper,aim);
        pose.at[elbow]=socket+adjust*upper;
        target=socket+adjust*(target-socket);
        pose.at[wrist]=target;
        for(int j:{shoulder,elbow,wrist}) pose.rotation[j]=adjust*pose.rotation[j];
    }
    shoulderTurn(rig,pose,prior,side,collar,carry);
    target=pose.at[wrist];
    auto wristCone=[&] {
        Vec hand=unit(pose.rotation[wrist]*rig.handAxis(side));
        Vec axis=unit(target-pose.at[elbow]);
        Vec bounded=limitSwing(hand,axis,.205f,pose.rotation[wrist].y);
        if(length2(hand-bounded)>1.e-12f) pose.rotation[wrist]=align(hand,bounded)*pose.rotation[wrist];
    };
    wristCone();
    auto palmRoll=[&]{
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[side?1:0]);
        Basis hand=pose.rotation[wrist]*rest;
        Vec fore=unit(target-pose.at[elbow]);
        Vec neutral=align(fore,hand.x)*(pose.rotation[elbow]*rest.y);
        float roll=math::atan2(dot(hand.x,cross(neutral,hand.y)),dot(neutral,hand.y));
        constexpr float stop=1.78f;
        if(std::abs(roll)>stop) pose.rotation[wrist]=turnAround(hand.x,std::copysign(stop,roll)-roll)*pose.rotation[wrist];
    };
    palmRoll();
    auto turnStop=[&](const Pose &previous,float step) {
        Basis before=previous.rotation[elbow].inverse()*previous.rotation[wrist];
        Basis next=pose.rotation[elbow].inverse()*pose.rotation[wrist];
        Basis change=next*before.inverse();
        if(change.x.x+change.y.y+change.z.z>=1+2*math::cos(step)) return;
        pose.rotation[wrist]=pose.rotation[elbow]*jointStep(before,next,step);
        wristCone();
    };
    turnStop(prior,0.36f);
    turnStop(start,0.685f);
    pose.knuckles[side?1:0]=pose.rotation[wrist]*rig.handAxis(side);
}

static void legLimits(const Fighter &body,const Rig &rig,Pose &pose,const Pose &start,int side) {
    int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
    Vec thigh=pose.at[knee]-pose.at[hip],shin=pose.at[ankle]-pose.at[knee];
    Vec down=-pose.rotation[Root].y;
    if(dot(unit(thigh),down)<-0.9f&&pose.at[ankle].y>.24f) {
        Vec stop=limitSwing(unit(thigh),down,-0.9f,pose.rotation[Root].z);
        Basis correction=align(thigh,stop);
        thigh=correction*thigh;
        shin=correction*shin;
        pose.at[knee]=pose.at[hip]+thigh;
        pose.at[ankle]=pose.at[knee]+shin;
        for(int j:{hip,knee,ankle}) pose.rotation[j]=correction*pose.rotation[j];
    }
    Vec leg=unit(shin),toe=unit(pose.rotation[ankle]*ballPivot(body.id));
    float angle=dot(leg,toe);
    float lo=-.37f,hi=.993f;
    if(angle<lo||angle>hi) {
        Vec goal=angle<lo?limitSwing(toe,leg,lo,body.forward):limitSwing(toe,-leg,-hi,body.forward);
        pose.rotation[ankle]=align(toe,goal)*pose.rotation[ankle];
        float support=soleHeight(pose.rotation[ankle],rig,side!=0,pose.forefoot[side!=0]);
        if(pose.at[ankle].y<support) pose.at[ankle].y=support;
    }
    Basis oldKnee=start.rotation[hip].inverse()*start.rotation[knee];
    Basis nextKnee=pose.rotation[hip].inverse()*pose.rotation[knee];
    Basis change=nextKnee*oldKnee.inverse();
    if(change.x.x+change.y.y+change.z.z<1+2*math::cos(.74f)) {
        Vec rest=rig.bind[ankle]-rig.bind[knee];
        Vec axis=unit(rig.bind[knee]-rig.bind[hip]);
        Vec was=cross(axis,oldKnee*rest),now=cross(axis,nextKnee*rest);
        if(std::min(length2(was),length2(now))>.0025f) {
            float roll=math::atan2(dot(axis,cross(was,now)),dot(was,now));
            float twist=roll-std::clamp(roll,-0.6f,0.6f);
            pose.rotation[hip]=pose.rotation[hip]*turnAround(axis,twist);
            nextKnee=pose.rotation[hip].inverse()*pose.rotation[knee];
        }
        Basis frame=pose.rotation[hip]*jointStep(oldKnee,nextKnee,.70f);
        pose.rotation[knee]=align(frame*rest,shin)*frame;
    }
    Vec from=pose.at[hip],end=pose.at[ankle];
    float a=rig.span(hip,knee),b=rig.span(knee,ankle);
    float minimum=std::sqrt(sq(a)+sq(b)+2*a*b*math::cos(154.f*pi/180));
    Vec offset=end-from;
    if(length2(offset)<sq(minimum)) {
        Vec direction=unit(offset,-up);
        float lowest=soleHeight(pose.rotation[ankle],rig,side!=0,pose.forefoot[side!=0]);
        float elevation=std::clamp((lowest-from.y)/minimum,-1.f,1.f);
        if(direction.y<elevation) direction=unit(flat(direction),body.forward)*std::sqrt(1-sq(elevation))+up*elevation;
        end=from+direction*minimum;
    }
    if(length2(end-from-thigh-shin)>1.e-12f) {
        pose.at[knee]=jointIK(from,end,thigh,a,b);
        pose.at[ankle]=end;
        pose.rotation[hip]=align(thigh,pose.at[knee]-from)*pose.rotation[hip];
        pose.rotation[knee]=align(shin,end-pose.at[knee])*pose.rotation[knee];
    }
}

void jointLimits(const Fighter &body,const Rig &rig,Pose &pose,const Pose &prior,const Pose &start) {
    for(int side:{0,sideStride}) {
        armLimits(body,rig,pose,prior,start,side);
        legLimits(body,rig,pose,start,side);
    }
    anatomy::enforce(body,rig,pose);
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
            float swivel=std::clamp(math::atan2(dot(horizontal,cross(up,fighter.forward)),dot(horizontal,fighter.forward)),-1.05f,1.05f);
            if(pivotThrow(tie.move)) swivel*=1-ramp(2,10,tie.motionAge(tie.age));
            float slope=std::clamp(-math::asin(std::clamp(sight.y,-1.f,1.f)),-.38f,.79f);
            float flinch=sat(1.25f*fighter.recoil);
            float snap=fighter.neckSnap*(1-1.48f*ramp(5,12,fighter.reactionAge));
            Basis tracking=facing(fighter.forward)*yaw(swivel*(1-flinch)+fighter.twist+snap*.35f)*pitch(slope*(1-flinch)-.55f*flinch-.48f*snap);
            Basis gaze=tracking*roll(fighter.lean-.035f*fighter.stats().lead);
            Basis tracked=blendBasis(fighter.interrupted.rotation[Head],gaze,ramp(.1f,3.3f,fighter.reactionAge));
            if(pivotThrow(tie.move)&&index!=tie.owner) {
                float tuck=tie.move==ShoulderThrow?ramp(6,13,tie.motionAge(tie.age)):ramp(10,19,tie.motionAge(tie.age));
                tracked=blendBasis(tracked,fighter.pose.rotation[Chest]*pitch(.38f),tuck);
            }
            tracked=blendBasis(tracked,fighter.pose.rotation[Neck]*pitch(.10f),plumBow(index,0));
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
    float span=rig.span(Shoulder+lead,Elbow+lead)+rig.span(Elbow+lead,Wrist+lead);
    target=softenReach(pose.at[Shoulder+lead],target,span-.018f,.048f);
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
void limitWrist(Pose &pose,const Pose &previous,const Rig &rig,int side,float localStep) {
    int wrist=Wrist+side,hand=side?1:0;
    Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
    Basis elbow=pose.rotation[Elbow+side]*rest;
    Basis target=pose.rotation[wrist]*rest,prior=previous.rotation[wrist]*rest;
    Vec axis=target.x,neutral=align(elbow.x,axis)*elbow.y;
    Vec carried=align(prior.x,axis)*prior.y;
    auto turn=[&](Vec from,Vec to){return math::atan2(dot(axis,cross(from,to)),dot(from,to));};
    float angle=turn(neutral,carried)+std::clamp(turn(carried,target.y),-.095f,.095f);
    Vec palm=turnAround(axis,std::clamp(angle,-2.31f,2.31f))*neutral;
    pose.rotation[wrist]=jointFrame(axis,palm)*rest.inverse();
    if(localStep>0) {
        int forearm=Elbow+side;
        Basis start=previous.rotation[forearm].inverse()*previous.rotation[wrist];
        Basis goal=pose.rotation[forearm].inverse()*pose.rotation[wrist];
        Basis change=goal*start.inverse();
        float amount=math::acos(std::clamp(.5f*(change.x.x+change.y.y+change.z.z-1),-1.f,1.f));
        if(amount>localStep)
            pose.rotation[wrist]=pose.rotation[forearm]*partialRotation(change,localStep/amount)*start;
    }
    pose.knuckles[hand]=pose.rotation[wrist]*rig.handAxis(side);
}
void Fight::shoulderGrip(const Pose (&previous)[2],float age) {
    const Fighter &owner=player[tie.owner],&other=player[1-tie.owner];
    int lead=owner.leadSide(),rear=sideStride-lead;
    Vec sideAxis=cross(up,tie.direction)*owner.stats().lead;
    const Pose &base=owner.pose,&receiver=other.pose;
    int nearArm=dot(receiver.at[Shoulder]-base.at[Chest],sideAxis)>0?0:sideStride;
    Basis chest=base.rotation[Chest],oppChest=receiver.rotation[Chest];
    float engage=ramp(0,4.5f,age),reap=ramp(9.5f,20.f,age),open=ramp(12.f,20.f,age);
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
        pose.at[elbow]=followHinge(socket,target,bend,previous[index].at[elbow],.020f);
        Vec direction=unit(target-pose.at[elbow]);
        pose.at[wrist]=pose.at[elbow]+direction*lower;
        rotateArm(pose,rig,side);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[hand]);
        Basis prior=previous[index].rotation[wrist]*rest;
        Vec carried=align(prior.x,direction)*prior.y;
        Vec radial=jointFrame(direction,palm).y;
        float roll=math::atan2(dot(direction,cross(carried,radial)),dot(carried,radial));
        pose.rotation[wrist]=jointFrame(direction,turnAround(direction,std::clamp(roll,-.060f,.060f))*carried)*rest.inverse();
        limitWrist(pose,previous[index],rig,side);
        pose.grip[hand]=mix(pose.grip[hand],index==tie.owner?.72f:.22f*(1-open),engage);
    };
    int farArm=sideStride-nearArm;
    float release=ramp(14.f,20.f,age);
    // Opponent's near arm pulled cleanly outside thrower's lead hip
    Vec oppSleeve=base.at[Chest]+sideAxis*(.36f+.08f*reap)-up*(.04f+.22f*reap)+tie.direction*(.22f+.08f*reap);
    Vec oppPole=sideAxis*.95f-up*.35f+tie.direction*.25f;
    place(1-tie.owner,nearArm,oppSleeve,oppPole,0,-sideAxis);
    // Opponent's far arm stays cleanly outside their own far shoulder, then opens into breakfall
    Vec farSocket=receiver.at[Shoulder+farArm];
    Vec frameHand=mix(farSocket+oppChest.z*.32f-sideAxis*.12f-up*.04f,
        farSocket+oppChest.z*.24f-sideAxis*.36f-up*.08f,open);
    Vec framePole=-sideAxis*.95f-up*.35f+oppChest.z*.40f;
    place(1-tie.owner,farArm,frameHand,framePole,0,sideAxis);
    // Thrower's lead hand grips opponent's sleeve/wrist on the outside
    Vec sleeveGrip=receiver.at[Wrist+nearArm]-unit(receiver.at[Wrist+nearArm]-receiver.at[Elbow+nearArm])*.045f+sideAxis*.070f;
    place(tie.owner,lead,sleeveGrip,sideAxis*.90f-up*.55f-chest.z*.25f,length(rigs[owner.id].handAxis(lead)),-sideAxis);
    // Thrower's rear hand grips opponent's near-side collar with elbow clear outside the torso
    Vec collar=receiver.at[Chest]+oppChest.z*(.27f+.10f*release)+oppChest.y*(.11f+.08f*release)+sideAxis*.18f;
    place(tie.owner,rear,collar,sideAxis*.32f-up*.30f-tie.direction*.78f,length(rigs[owner.id].handAxis(rear)),-oppChest.z);
}
static bool outsideTie(const Fighter &fighter,const Fighter &other,int side) {
    bool posted=other.fromClinch&&other.move==ShortKnee;
    return side!=fighter.leadSide()&&!fighter.judoka()&&!other.judoka()&&!posted;
}
static Vec tricepsGrip(const Capsule &arm,Vec forward,int side) {
    Vec axis=unit(arm.to-arm.from);
    Vec outward=cross(up,forward)*(side?-1.f:1.f);
    Vec approach=outward-forward*.55f;
    Vec normal=unit(approach-axis*dot(axis,approach),outward);
    return mix(arm.from,arm.to,.61f)+normal*(arm.radius+.034f);
}
static Vec gripSurface(const Fighter &fighter,const Fighter &other,Vec shoulder,int side,Vec approach) {
    Vec forward=unit(flat(other.pos-fighter.pos),fighter.forward);
    Vec outward=cross(up,forward)*(side?-1.f:1.f);
    const Pose &pose=other.pose;
    if(fighter.move==Clinch&&outsideTie(fighter,other,side))
        return tricepsGrip(gripTargets(other,pose)[side?2:3],forward,side);
    Vec center=pose.at[Chest]+pose.rotation[Chest].z*.075f;
    bool lead=side==fighter.leadSide();
    float scale=other.stats().height/1.8f;
    if(fighter.move==Sasae) {
        int arm=sideStride-side;
        Vec elbow=pose.at[Elbow+arm],upper=pose.at[Shoulder+arm];
        Vec target=mix(upper,elbow,.82f);
        Vec toward=unit(shoulder-target,-forward);
        Vec normal=unit(toward*.78f-up*.94f+outward*(lead?.36f:.91f));
        return target+normal*(other.judoka()?.150f:.12f);
    }
    Vec desired=center+(outward*(lead?.146f:.106f)+up*(lead?.054f:-.067f))*scale;
    Vec goal=desired-forward*.14f;
    float best=1.e4f;
    for(const auto &zone:gripTargets(other,pose)) {
        Vec shaft=zone.to-zone.from;
        Vec shadow=shaft-forward*dot(shaft,forward);
        float t=sat(dot(desired-zone.from,shadow)/std::max(.0001f,length2(shadow)));
        Vec axis=zone.from+shaft*t;
        Vec normal=unit(desired-axis-forward*(dot(desired-axis,forward)+zone.radius*.64f),-forward);
        Vec point=axis+normal*(zone.radius+.038f);
        float across=dot(point-center,outward);
        float score=length2(point-desired)+.19f*length2(point-shoulder)+
            .15f*length2(point-approach)+3*sq(std::max(0.f,.071f-across));
        if(score<best) {goal=point;best=score;}
    }
    for(int pass=0;pass<2;pass++) for(const auto& zone:gripTargets(other,pose)) {
        Vec near=closest(goal,zone.from,zone.to),delta=goal-near;
        float depth=zone.radius+.032f-length(delta);
        if(depth>0) goal+=unit(delta,-forward)*depth;
    }
    return goal;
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
        float close=ramp(.59f,.94f,strikeMotion(fighter,fighter.stateAge).reach);
        float weight=fighter.clinchReach*(1-close)*(1-ramp(.125f,.36f,length(hand-guard)));
        if(weight<=0) continue;
        Vec outward=cross(up,fighter.forward)*(side?-1.f:1.f);
        float outside=dot(hand-guard,outward);
        float over=side==fighter.leadSide()||outsideTie(fighter,other,side)?1.f:other.duck;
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
static void clinchGrip(Pose &pose,const Fight &fight,int index,int frames) {
    const Fighter &fighter=fight.player[index],&other=fight.player[1-index];
    const Rig &rig=fight.rigs[fighter.id];
    bool owner=index==fight.last.attacker,trip=fight.tie.move==Trip||fight.last.move==Trip;
    float weight=ramp(trip?0:3,Tie::escapeFrames,frames);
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

static Vec clearFingers(const HandShape &hand,const Capsule &part,Vec shift,Vec fallback,float margin) {
    Vec move;
    float best=0;
    for(const auto &finger:hand) {
        Vec sample=finger.to+shift;
        Vec gap=sample-closest(sample,part.from,part.to);
        float cut=part.radius+margin+finger.radius-length(gap);
        if(cut>best) {
            best=cut;
            move=unit(gap,fallback)*cut;
        }
    }
    return move;
}

static void carryArm(Pose &pose,const Pose &prior,const Rig &rig,int side,Vec goal,Vec pole,Vec forward) {
    int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    Vec base=pose.at[shoulder],lower=pose.at[wrist]-pose.at[elbow];
    float upper=rig.span(shoulder,elbow),forearm=rig.span(elbow,wrist);
    goal=softenReach(base,elbowRoom(base,goal,upper,forearm,forward),upper+forearm,.028f);
    Vec upperBefore=prior.at[elbow]-prior.at[shoulder],lowerBefore=prior.at[wrist]-prior.at[elbow];
    float flex=math::acos(std::clamp(dot(unit(upperBefore),unit(lowerBefore)),-1.f,1.f));
    float opening=std::clamp(flex-stepTime*26.f,0.f,2.46f);
    float closing=std::min(2.46f,flex+stepTime*26.f);
    float sum=sq(upper)+sq(forearm),product=2*upper*forearm;
    float span=length2(goal-base);
    float reach=std::clamp(span,sum+product*math::cos(closing),sum+product*math::cos(opening));
    if(reach!=span) goal=base+unit(goal-base)*std::sqrt(reach);
    Vec bend=jointIK(base,goal,pole,upper,forearm);
    Vec carried=align(prior.at[wrist]-prior.at[shoulder],goal-base)*upperBefore;
    bend=followHinge(base,goal,bend,base+carried,.014f);
    Vec next=bend-base;
    float rotation=math::acos(std::clamp(dot(unit(next),unit(upperBefore)),-1.f,1.f));
    if(rotation>.086f) {
        Basis correction=partialRotation(align(next,upperBefore),1-.086f/rotation);
        bend=base+correction*next;
        goal=base+correction*(goal-base);
    }
    pose.at[elbow]=bend;
    pose.at[wrist]=goal;
    rotateArm(pose,rig,side);
    pose.rotation[wrist]=align(lower,goal-bend)*pose.rotation[wrist];
    limitWrist(pose,prior,rig,side,.132f);
}

static bool upperArmTie(const Fight &fight,int index,int side) {
    const Fighter &owner=fight.player[index];
    return fight.tie.move==Clinch&&fight.tie.owner==index&&outsideTie(owner,fight.player[1-index],side);
}
void Fight::fitGrip(int index,const Pose &prior,float time) {
    auto &owner=player[index];
    const auto &other=player[1-index];
    const Rig &rig=rigs[owner.id];
    Pose &pose=owner.pose;
    bool caught=tie.owner==index;
    float age=(caught?tie.age:owner.stateAge-owner.start(owner.move))+time-1;
    float release=caught?(tie.move==Sasae?21.f:float(tie.duration()-4)):float(moves[owner.move].active);
    float load=caught?1-ramp(release,tie.duration(),age):ramp(-6,-1,age)*(1-ramp(release,release+5,age));
    if(load<=0) return;
    auto zones=gripClothing(other,other.pose);
    for(int side:{0,sideStride}) {
        int elbow=Elbow+side,wrist=Wrist+side,shoulder=Shoulder+side;
        Vec start=prior.at[wrist]+limit(pose.at[shoulder]-prior.at[shoulder],.011f);
        int h=side!=0;
        if(!caught) {
            auto shape=handShape(rig,pose,h);
            auto initial=fingerContact(shape,zones,-owner.forward);
            if(initial.gap>=-.012f) continue;
            Vec origin=pose.at[wrist];
            Vec direction=unit(pose.at[shoulder]-origin-owner.forward*.33f+initial.normal*.31f);
            float back=0;
            for(int pass=0;pass<5;pass++) {
                float press=std::clamp(initial.second-initial.gap+.003f,.012f,.018f);
                float step=std::min(.16f-back,-initial.gap-press);
                if(step<.0003f) break;
                back+=step;
                for(auto &pad:shape) { pad.from+=direction*step;pad.to+=direction*step; }
                initial=fingerContact(shape,zones,-owner.forward);
            }
            Vec target=origin+direction*(back*load);
            target=start+limit(target-start,stepTime*7.3f);
            Vec pole=pose.at[elbow]-pose.at[shoulder];
            float a=rig.span(shoulder,elbow),b=rig.span(elbow,wrist);
            pose.at[wrist]=elbowRoom(pose.at[shoulder],target,a,b,owner.forward);
            pose.at[elbow]=jointIK(pose.at[shoulder],pose.at[wrist],pole,a,b);
            rotateArm(pose,rig,side);
            continue;
        }
        float curl=other.judoka()?.61f:.48f;
        if(upperArmTie(*this,index,side)) curl=mix(curl,.67f,ramp(3,Tie::escapeFrames,age));
        pose.grip[h]=mix(pose.grip[h],curl,load);
        auto surface=fingerContact(handShape(rig,pose,h),zones,-owner.forward);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[h]);
        Vec hand=unit(pose.at[wrist]-pose.at[elbow]);
        Vec tangent=hand-surface.normal*(dot(hand,surface.normal)*.88f);
        Basis press=jointFrame(tangent,-surface.normal)*rest.inverse();
        pose.rotation[wrist]=blendBasis(pose.rotation[wrist],press,load*.83f);
        limitWrist(pose,prior,rig,side,.132f);
        for(int pass=0;pass<2;pass++) {
            auto hit=fingerContact(handShape(rig,pose,side!=0),zones,-owner.forward);
            float depth=std::clamp(hit.second-hit.gap+.001f,.003f,other.judoka()?.013f:.009f);
            if(std::abs(hit.gap+depth)<.0005f) break;
            Vec move=-hit.normal*((hit.gap+depth)*load);
            Vec goal=start+limit(pose.at[wrist]+limit(move,.055f)-start,stepTime*7.3f);
            Vec pole=pose.at[elbow]-pose.at[shoulder];
            carryArm(pose,prior,rig,side,goal,pole,owner.forward);
        }
    }
}

void Fight::sasaeGrip(const Pose (&previous)[2],float age) {
    Fighter &owner=player[tie.owner],&other=player[1-tie.owner];
    const Pose &a=owner.pose,&b=other.pose;
    int lead=owner.leadSide(),rear=sideStride-lead;
    float sign=owner.stats().lead,engage=ramp(0,7,age);
    Vec line=tie.direction,side=cross(up,line)*sign;
    SasaeStep step{age};
    auto take=[&](int index,int slot,Vec aim,Vec pole,Vec palm,float curl) {
        Fighter &fighter=player[index];
        const Rig &rig=rigs[fighter.id];
        Pose &pose=fighter.pose;
        int wrist=Wrist+slot,elbow=Elbow+slot,shoulder=Shoulder+slot,hand=slot?1:0;
        const Pose &prior=previous[index];
        Vec socket=pose.at[shoulder];
        float upper=rig.span(shoulder,elbow),lower=rig.span(elbow,wrist),extra=length(rig.handAxis(slot));
        Vec source=fighter.interrupted.fist(slot);
        Vec goal=mix(source,aim,engage);
        Vec start=prior.at[wrist]+limit(socket-prior.at[shoulder],.011f);
        bool pulling=index==tie.owner;
        const Fighter &partner=player[1-index];
        auto shapes=gripTargets(partner,partner.pose);
        auto parts=targets(partner,partner.pose);
        Vec target=goal;
        Vec bend=jointIK(socket,target,pole,upper,lower+extra);
        target=bend+unit(target-bend)*lower;
        Vec preferred=unit(pole);
        const float kit=partner.judoka()?.028f:.006f;
        for(int pass=0;pass<4;pass++) {
            Vec correction,swivel;
            auto clear=[&](Capsule part,float margin) {
                auto push=[&](Vec sample,float radius,float t) {
                    Vec gap=sample-closest(sample,part.from,part.to);
                    float cut=radius+part.radius+margin-length(gap);
                    if(cut<=0) return;
                    Vec shift=unit(gap,preferred)*cut;
                    if(t>0&&length2(correction)<sq(cut*t)) correction=shift*t;
                    if(t<1&&length2(swivel)<sq(cut*(1-t))) swivel=shift*(1-t);
                };
                Vec axis=unit(target-bend);
                push(target+axis*(extra+.020f),.058f,1);
                push(target,.051f,1);
                float at=closestFractions(bend,target,part.from,part.to)[0];
                push(mix(bend,target,at),fighter.judoka()?.086f:.055f,at);
                push(bend,fighter.judoka()?.091f:.058f,0);
            };
            clear(parts[0],.035f);
            clear(shapes[0],kit+.038f);
            clear(shapes[1],kit+.01f);
            if(pulling) {
                int opposite=slot?0:1;
                clear(shapes[2+opposite],kit);
                clear(parts[6+2*opposite],kit+.009f);
                clear(parts[7+2*opposite],.009f);
            }
            target+=correction*.92f;
            Vec path=bend-socket+swivel*1.3f;
            target=softenReach(socket,elbowRoom(socket,target,upper,lower,fighter.forward),upper+lower,.026f);
            bend=jointIK(socket,target,path,upper,lower);
        }
        target=start+limit(target-start,stepTime*6.7f);
        carryArm(pose,prior,rig,slot,target,bend-socket,fighter.forward);
        Basis rest=jointFrame(rig.handAxis(slot),rig.palm[hand]);
        Vec axis=pose.at[wrist]-pose.at[elbow];
        pose.rotation[wrist]=jointFrame(axis,palm)*rest.inverse();
        limitWrist(pose,prior,rig,slot,.132f);
        pose.grip[hand]=mix(fighter.interrupted.grip[hand],curl,engage);
    };
    for(int slot:{lead,rear}) {
        bool lifted=slot==rear;
        int facingSide=sideStride-slot;
        Vec out=lifted?side:-side;
        Vec shoulder=a.at[Shoulder+facingSide];
        Vec over=shoulder+out*.037f+line*.12f+up*(lifted?.106f:.120f);
        float release=lifted?ramp(16,25,age):ramp(15,30,age);
        Basis trunk=b.rotation[Chest];
        float hand=slot?-1.f:1.f;
        Vec frame=b.at[Shoulder+slot]+trunk*Vec{hand*(lifted?.36f:.13f),lifted?.085f:-.08f,.379f};
        Vec pole=mix(out*.51f+up*(lifted?.66f:.08f)-line*.23f,trunk*Vec{hand*.73f,-.36f,.32f},release);
        take(1-tie.owner,slot,mix(over,frame,release),pole,-out,.36f);
    }
    Vec shoulder=b.at[Shoulder+rear];
    Vec lift=shoulder-b.rotation[Chest].x*(sign*.149f)+line*.055f-up*.066f;
    Vec high=mix(a.at[Chest]+line*.34f+side*.201f-up*.112f,lift,ramp(5,13,age));
    Vec away=a.rotation[Chest].x*sign;
    Vec finish=a.at[Shoulder+lead]+a.rotation[Chest]*Vec{sign*.156f,-.367f,.335f};
    take(tie.owner,lead,mix(high,finish,ramp(19,26,age)),away*.52f-up,-away+up*.45f,.56f);
    Vec arm=b.at[Elbow+lead]-b.at[Shoulder+lead];
    Vec control=b.at[Shoulder+lead]+arm*.72f;
    Vec wrap=mix(-side*.62f-up,unit(a.at[Shoulder+rear]-control)-up*.5f,step.tip());
    Vec normal=unit(wrap-unit(arm)*dot(wrap,unit(arm)),-side);
    Vec handle=control+normal*(other.judoka()?.141f:.108f);
    take(tie.owner,rear,handle,-away*.67f-up*.98f,-normal,.69f);
}

void Fight::holdArms(int index,const Pose &prior,const Pose &opponent) {
    Fighter &fighter=player[index];
    const Fighter &other=player[1-index];
    const Rig &rig=rigs[fighter.id];
    Pose &pose=fighter.pose;
    int frames=tie.gripFrames();
    if(frames>0) clinchGrip(pose,*this,index,frames);
    auto grip=gripTargets(other,opponent);
    auto parts=targets(other,opponent);
    float scale=other.stats().height/1.8f;
    grip[0].radius+=other.id?.018f:.039f;
    grip[1].radius+=.027f;
    parts[0].radius+=.029f;
    Capsule own=targets(fighter,pose)[0];
    own.radius+=.034f;
    Vec advance=other.pose.at[Chest]-opponent.at[Chest];
    auto move=[&](Capsule &part) {part.from+=advance;part.to+=advance;};
    for(auto &part:grip) move(part);
    for(int zone:{0,6,7,8,9}) move(parts[zone]);
    float travel=stepTime*5.1f;
    float horizon=5.f;
    for(int side:{0,sideStride}) {
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec base=pose.at[shoulder],hand=pose.at[wrist];
        Vec carry=prior.at[wrist]+limit(base-prior.at[shoulder],.008f);
        Vec shift=carry+limit(hand-carry,travel*horizon)-hand;
        auto fingers=handShape(rig,pose,side/sideStride);
        for(auto &part:grip) shift+=clearFingers(fingers,part,shift,-fighter.forward,.004f*scale);
        for(int zone:{6,7,8,9,0}) shift+=clearFingers(fingers,parts[zone],shift,-fighter.forward,.004f*scale);
        shift+=clearFingers(fingers,own,shift,fighter.forward,.004f*scale);
        Vec guide=prior.at[elbow]+limit(pose.at[elbow]-prior.at[elbow],.112f);
        for(auto &part:{grip[0],grip[2],grip[3],parts[6],parts[7],parts[8],parts[9]}) {
            for(float fraction:{0.f,.35f,.72f}) {
                Vec sample=mix(guide,hand+shift,fraction);
                Vec gap=sample-closest(sample,part.from,part.to);
                float depth=part.radius+mix(.06f,.037f,fraction)-length(gap);
                if(depth<=0) continue;
                Vec correction=unit(gap,-fighter.forward)*depth;
                guide+=correction*(1-fraction);
                shift+=correction*fraction;
            }
        }
        Vec goal=carry+limit(hand+shift-carry,travel);
        if(upperArmTie(*this,index,side)) {
            const auto &arm=grip[side?2:3];
            Vec hold=tricepsGrip(arm,fighter.forward,side);
            Vec target=hold-prior.knuckles[side!=0];
            goal=mix(goal,carry+limit((target-carry)/horizon,travel),ramp(0,Tie::escapeFrames,frames));
        }
        carryArm(pose,prior,rig,side,goal,guide-base,fighter.forward);
    }
}

bool Fight::plum() const {return tie.owner>=0&&tie.move==Clinch&&!player[tie.owner].judoka();}

bool Fight::plumStrike(int index) const {
    const Fighter &fighter=player[index];
    return tie.owner<0&&fighter.fromClinch&&!fighter.judoka()&&(fighter.move==ShortKnee||fighter.move==Hook);
}

float Fight::plumBow(int index,float fraction) const {
    if(plum()) return index==tie.owner?0.f:ramp(4,15,tie.age-1+fraction);
    if(!plumStrike(1-index)||player[index].doll.active) return 0;
    const Fighter &holder=player[1-index];
    float landed=holder.start(holder.move)+1;
    return 1-ramp(landed,landed+10,holder.stateAge+fraction);
}

void Fight::plumArms(int index,const Pose &prior,float age) {
    Fighter &fighter=player[index];
    const Fighter &other=player[1-index];
    const Rig &rig=rigs[fighter.id];
    Pose &pose=fighter.pose;
    bool striking=tie.owner<0,holding=striking||index==tie.owner;
    Vec skull=jab::head(other.pose,other.id);
    const Basis &turn=other.pose.rotation[Head];
    float scale=other.stats().height/1.8f;
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side,shoulder=Shoulder+side,h=side!=0;
        bool punching=striking&&fighter.move==Hook&&side==fighter.leadSide();
        float free=0;
        if(striking) {
            float landed=fighter.start(fighter.move)+1;
            free=punching?ramp(1,8,age):ramp(landed,landed+9,age);
            free=std::max(free,ramp(.86f,1.05f,separation()));
            if(free>=1) continue;
        }
        Vec outward=cross(up,fighter.forward)*(side?-1.f:1.f);
        Vec palm,fingers,center,pole;
        if(holding) {
            float wrap=striking?1-ramp(0,.8f,free):ramp(1,13,age);
            float around=mix(.80f,2.86f,wrap);
            Vec beside=turn.x*(dot(turn.x,outward)<0?-1.f:1.f);
            Vec radial=beside*math::sin(around)+turn.z*math::cos(around);
            float near=side==fighter.leadSide()?.118f:.140f;
            float clearance=mix(.180f,near,striking?wrap:ramp(8,15,age));
            center=skull+radial*(clearance*scale)+turn.y*(mix(-.02f,.055f,wrap)*scale);
            fingers=unit(beside*math::cos(around)-turn.z*math::sin(around)+turn.y*.45f);
            palm=-radial;
            pole=outward*.34f-up-fighter.forward*.12f;
        } else {
            center=other.pose.at[Root]+up*(.10f*scale)+outward*(.20f*scale)-fighter.forward*(.125f*scale);
            fingers=unit(fighter.forward*.8f+up*.35f-outward*.15f);
            palm=-outward;
            pole=outward*.55f-up*.8f-fighter.forward*.5f;
        }
        Vec hand=center-fingers*length(rig.handAxis(side));
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[h]);
        Basis loose=pose.rotation[wrist];
        if(striking) {
            float ease=ramp(.25f,1,free);
            hand=mix(hand,pose.at[wrist],ease);
            pole=mix(unit(pole),unit(pose.at[Elbow+side]-pose.at[shoulder]),ease);
        }
        Vec carry=prior.at[wrist]+limit(pose.at[shoulder]-prior.at[shoulder],.011f);
        Vec goal=carry+limit(hand-carry,stepTime*(punching?9.f:6.f));
        carryArm(pose,prior,rig,side,goal,pole,fighter.forward);
        float turned=striking?1-free:ramp(3,11,age);
        pose.rotation[wrist]=blendBasis(striking?loose:pose.rotation[wrist],jointFrame(fingers,palm)*rest.inverse(),turned);
        limitWrist(pose,prior,rig,side,.132f);
        pose.knuckles[h]=pose.rotation[wrist]*rig.handAxis(side);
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

void Fight::propStep(float age) {
    float weight=ramp(15,Tie::blockFrame,age)*(1-ramp(19,21,age));
    if(weight<=0) return;
    Fighter &owner=player[tie.owner];
    const Rig &rig=rigs[owner.id];
    int side=sideStride-owner.leadSide();
    int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
    float gap=sasaeGap(*this);
    if(std::abs(gap)>.095f) return;
    Pose &pose=owner.pose;
    Vec start=pose.at[hip],before=pose.at[ankle];
    Vec goal=before+tie.direction*(weight*gap);
    Vec pole=align(before-start,goal-start)*(pose.at[knee]-start);
    pose.at[knee]=jointIK(start,goal,pole,rig.span(hip,knee),rig.span(knee,ankle));
    pose.at[ankle]=goal;
    for(int joint:{hip,knee}) {
        Vec rest=pose.rotation[joint]*(rig.bind[joint+1]-rig.bind[joint]);
        pose.rotation[joint]=align(rest,pose.at[joint+1]-pose.at[joint])*pose.rotation[joint];
    }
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
        float flex=math::acos(std::clamp(dot(thigh,unit(shin)),-1.f,1.f));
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
    if(gripAge>0&&(last.move==Clinch||last.move==Trip)) clinchGrip(result,*this,index,gripAge);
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
    auto swivel=[&](Vec direction){return math::atan2(dot(direction,outward),-direction.y);};
    auto flexion=[&](Vec direction){return math::acos(std::clamp(dot(direction,forward),-1.f,1.f));};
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
    Vec radial=outward*math::sin(turn)-up*math::cos(turn);
    Vec lower=align(forward,upper)*(forward*math::cos(bend)+radial*math::sin(bend));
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

Pose Fight::animate(int index,float fraction,float priorCover) const {
    const Fighter &fighter=player[index],&other=player[1-index];
    const Athlete &stats=fighter.stats();
    const Rig &rig=rigs[fighter.id];
    if (fighter.ragdoll.live) return fighter.pose;
    if (fighter.doll.active && (fighter.vitality<=0 || fighter.doll.ground<.19f)) return fallenPose(fighter,rig,other);
    Pose pose;
    Joints &joint=pose.at;
    auto &rotation=pose.rotation;
    const Joints &bind=rig.bind;
    float scale=stats.height/1.8f, sign=stats.lead;
    Basis frameBase=facing(fighter.forward);
    Vec lateral=frameBase.x, forward=fighter.forward;
    float time=(frame+fraction)/ticksPerSecond;
    float breath=fighter.breath();
    float cadence=time*(fighter.id?3.13f:4.38f)+fighter.id*1.36f;
    float sway=.68f*math::sin(cadence)+.32f*math::sin(cadence*.59f+1.3f);
    Move action=fighter.move;
    float age=fighter.stateAge+fraction;
    bool punching=isPunch(action), kicking=isKick(action);
    bool throwing=isGrab(action);
    StrikeMotion motion=strikeMotion(fighter,age);
    if(kicking&&!fighter.connected) {
        const FootPlant &plant=fighter.feet[fighter.leadSide()/sideStride];
        if(!plant.grounded()) motion.lift=0;
    }
    bool downward=fighter.downKick();
    float supportLoad=downward?ramp(.5f,10.f,age)*(1-ramp(fighter.duration(action)-17.f,fighter.duration(action)-3.f,age)):motion.lift;
    float wind=motion.load,extend=kicking?motion.turn:motion.reach,coil=motion.turn;
    float transfer=motion.shift,returning=motion.recoil;
    constexpr float stanceTurn=-.455f,jabTurn=-.70f;
    float jammedJab=0;
    if(action==Lead&&fighter.connected&&lastContact.result==Blocked) {
        float depth=dot(fighter.contactPoint-fighter.pos,forward)/scale;
        jammedJab=1-ramp(.32f,.60f,depth);
        const Basis &chest=fighter.pose.rotation[Chest];
        float prior=sign*math::atan2(-dot(chest.x,forward),dot(chest.z,forward));
        float unwound=(prior+stepTime*8.f-stanceTurn)/jabTurn;
        coil=std::min(coil,std::max(unwound,coil*(1-.55f*jammedJab)));
    }
    float jammedFinisher=fighter.punches.route==OneTwoOne?jammedJab:0.f;
    bool tied=tie.owner!=-1, owner=tie.owner==index;
    bool released=!tied&&isGrab(last.move)&&last.attacker==index&&other.doll.active&&fighter.stun;
    bool turnRecovery=released&&(other.doll.thrownBy==Sasae||keyedThrow(other.doll.thrownBy));
    const auto* impact=received(index);
    bool hitRecovery=!tied&&action==Idle&&fighter.stun&&fighter.reactionAge<12&&impact&&
        isPunch(impact->move)&&!isKick(fighter.interruptedMove)&&!isGrab(fighter.interruptedMove);
    bool recoverArms=turnRecovery||hitRecovery;
    float heldAge=tie.motionAge(tie.age-1+fraction);
    float bow=plumBow(index,fraction)*(1-ramp(0,.8f,fighter.duck));
    float clinch=tied?ramp(0,5,heldAge):bow;
    int rear=sideStride-fighter.leadSide();
    float counterSweep=0;
    bool landingKick=tie.move==Trip&&!owner&&fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.001f;
    if(tie.move==Sasae&&!owner) landingKick=fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.10f;
    bool receivingHold=(tie.move==Clinch||tie.move==Trip)&&!owner;
    bool breakingHold=fighter.stun&&last.result==Broken&&(last.move==Clinch||last.move==Trip)&&last.attacker!=index;
    if((receivingHold||breakingHold)&&fighter.reactionAge<Tie::escapeFrames) {
        Vec reach=fighter.interrupted.fist(rear)-fighter.interrupted.at[Shoulder+rear];
        counterSweep=ramp(.16f,.29f,-sign*dot(reach,lateral));
    }
    SasaeStep sasae{heldAge};
    float heave=tied&&tie.move!=Clinch?ramp(9,21,heldAge):0;
    if(tie.move==Sasae) heave=sasae.tip();
    float load=tied?ramp(2,10,heldAge)*(1-heave):bow;
    float block=fighter.block;
    bool trackingKick=fighter.trackingBodyKick(other);
    if(trackingKick||(moves[other.move].height==High&&priorCover<block)) block=mix(priorCover,block,fraction);
    float duck=mix(fighter.duck,ease(fighter.duck),.42f);
    float resting=(1-coil)*(1-clinch)*(1-duck);
    float ready=resting*(1-.8f*block)*(1-motion.lift);
    auto swing=[&](int side) {
        const FootPlant &foot=fighter.feet[side/sideStride];
        return foot.walking&&!foot.grounded()?sq(math::sin(pi*foot.phase))*ramp(.006f,.036f,foot.rise):0.f;
    };
    float loadLead=(swing(rear)-swing(fighter.leadSide()))*ready;
    float advance=dot(fighter.velocity,forward);
    float travel=ramp(.05f,1.32f,length(fighter.velocity))*ready;
    sway*=1-.8f*travel;
    float pressure=1-ramp(.78f,1.98f,length(other.pos-fighter.pos));
    float close=(1-ramp(.61f,1.02f,length(other.pos-fighter.pos)))*(1-clinch);
    float pocket=(1-ramp(.695f,.96f,length(other.pos-fighter.pos)))*(1-clinch);
    auto neutral=[fraction](const Fighter &body,float frames) {
        if(body.move==Idle) return 1.f;
        float clock=body.stateAge+fraction;
        return 1-ramp(0,frames,std::min(clock,body.duration(body.move)-clock));
    };
    float incoming=neutral(other,6-4*block+3*pocket*(1-block));
    float relaxed=incoming/(1+3*pocket*(1-incoming));
    float openGuard=neutral(fighter,6)*relaxed*(1-duck)*(1-clinch);
    float makeRoom=pocket*(1-coil)*(1-duck);
    float relaxedGuard=pocket*openGuard*(1-block);
    float shoulderTuck=makeRoom*(1-.75f*openGuard*(1-.25f*block));
    float shift=resting*(sway*(fighter.id?.022f:.029f)-.011f*pressure)-.024f*wind;
    float inhale=breath*(1-.72f*coil)-coil*.5f;
    pose.expansion=inhale;
    float attackTurn=(action==Hook?-.23f:action==Lead?jabTurn:isCross(action)?1.17f:linearKick(action)?.41f:kicking?.93f:throwing?.52f:0);
    float twist=sign*(stanceTurn+.12f*block+attackTurn*coil-(isCross(action)?.10f:.035f)*wind+.038f*sway+(fighter.id?.068f:-.064f)*resting)+fighter.twist;
    twist+=sign*((fighter.id?-.06f:-.185f)*ready-.041f*loadLead);
    twist+=sign*(fighter.id?.24f:.405f)*shoulderTuck;
    if(action==Hook) twist+=sign*.24f*wind;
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
        float prior=math::atan2(-dot(chest.x,forward),dot(chest.z,forward));
        float advance=sign*(twist-prior);
        float unwind=std::clamp(.45f*jammedCross*coil*attackTurn,advance-stepTime*2.f,advance+stepTime*5.f);
        unwind=std::clamp(unwind,0.f,coil*attackTurn);
        twist-=sign*unwind;
        coil-=unwind/attackTurn;
    }
    float dip=.018f+.30f*duck+.029f*wind+.082f*fighter.stumble+.042f*block+.11f*load;
    dip-=.17f*fighter.legCheck;
    float tilt=.255f+.34f*duck+.06f*block+.021f*sway-.33f*fighter.recoil+.34f*fighter.stumble-.085f*close;
    if(fighter.body.visionLost()) tilt+=.31f*ramp(0,14,finishAge);
    if(action==Hook) {dip-=.012f*coil;tilt-=.074f*coil;}
    if (punching) tilt+=(isCross(action)?.095f:.045f-.14f*shortJab)*coil;
    if(action==Lead) tilt+=.085f*ramp(.98f,1.38f,fighter.moveRange)*transfer;
    if(action==BodyCross) {
        float level=ramp(0,10,age)*(1-ramp(fighter.start(action)+2,fighter.duration(action)-4,age));
        dip+=.166f*level;
        tilt+=.155f*level*(1-close);
    }
    if (kicking) tilt-=(action==Round&&!downward?.53f:.29f)*coil;
    float extensionRoom=action==Push?ramp(.81f,1.18f,fighter.moveRange):0;
    if(throwing) tilt+=.045f*ramp(.25f,.9f,dot(other.forward,forward))*extend;
    if(action==Push) tilt-=mix(.38f,.58f,extensionRoom)*motion.lift;
    if(downward) dip+=.063f*fighter.groundBias()*motion.turn;
    tilt+=(tied?.46f:.545f)*bow;
    float drawn=!tied&&other.move==ShortKnee?ramp(1,9,other.stateAge+fraction):0;
    shift-=(.13f-.10f*drawn)*bow;
    tilt+=.07f*drawn*bow;
    if(!tied) dip-=.067f*bow;
    if (tied) {
        twist=mix(twist,sign*(owner?.15f:-.1f),clinch);
        if(tie.move==Clinch) {
            tilt+=(owner?plum()?-.05f:.035f:.085f)*clinch;
            dip-=.067f*load;
        } else if(tie.move==FootSweep) {
            tilt+=owner?.16f*heave:-.81f*heave;
            twist+=(owner?-.51f:.34f)*heave;
            dip+=owner?.032f*heave-.081f*load:.11f*heave+.18f*sq(sat((heldAge-9)/12))-.069f*load*(1-ramp(14,19,heldAge));
        } else if(tie.move==ShoulderThrow) {
            float stepIn=ramp(0,8.0f,heldAge),swing=ramp(6.5f,13.0f,heldAge)*(1-ramp(13.0f,17.0f,heldAge));
            float reap=ramp(12.5f,21,heldAge);
            float drop=ramp(13.0f,21,heldAge);
            float descent=std::max(0.f,heldAge-13.5f)*tie.duration()/(Tie::holdFrames*ticksPerSecond);
            tilt+=owner?.08f*stepIn+1.12f*reap:-.16f*stepIn-1.40f*reap;
            dip+=owner?.045f*stepIn+.13f*reap:.02f*stepIn+.18f*drop*drop+.55f*gravity*sq(descent)/scale;
            if(owner) twist+=sign*(.18f*swing-.32f*reap);
            else twist-=sign*.14f*reap;
        } else if(tie.move==Trip) {
            tilt+=owner?.19f*heave:-.12f*clinch-.70f*heave;
            dip+=owner?-.027f*heave-.090f*load:.11f*heave+.13f*sq(sat((heldAge-9)/12))-.088f*load*(1-ramp(13,19,heldAge));
        } else if(tie.move==Sasae) {
            float time=std::max(0.f,heldAge-15.f)/ticksPerSecond;
            dip-=.11f*load+.04f*ramp(0,14,heldAge);
            tilt+=owner?-.20f*sasae.pivot()+.78f*heave:0.f;
            dip+=owner?.010f*load+.055f*heave:.5f*gravity*sq(time)/scale;
            if(owner) twist-=sign*(.31f*sasae.pivot()-.20f*heave);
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
    float bob=.004f*inhale+.006f*std::abs(loadLead)-resting*(.004f*math::sin(cadence*1.76f)+.004f*pressure);
    float rootY=bind[Root].y+scale*(-.055f+bob-dip+.045f*float(kicking)*extend);
    Vec root=fighter.pos+up*rootY+forward*(scale*(shift-.09f*duck+.012f*transfer-.037f*fighter.recoil-.039f*close));
    root-=forward*(fighter.swayBack*ramp(1,5,fighter.reactionAge));
    root+=lateral*(.005f*inhale+sign*(kicking?.125f*supportLoad:.029f*transfer)+resting*.015f*math::sin(.77f*cadence));
    Vec stance=flat(fighter.feet[0].position-fighter.feet[1].position);
    root-=limit(stance,.63f)*(.141f*protect);
    root+=(forward*.008f+lateral*(sign*.010f))*(scale*loadLead);
    if(kicking) {
        float balance=.12f*extensionRoom*(1-ramp(.25f,.93f,motion.reach));
        root+=forward*((.123f-balance)*supportLoad);
    }
    if(action==ShortKnee) root+=(forward*.023f+lateral*(sign*.014f))*(scale*motion.turn);
    float hipTurn=kicking?1.58f*motion.pelvis:attackTurn*.48f*transfer,hipShare=1;
    if(kicking&&!linearKick(action)) {
        float allowed=std::max(0.f,mix(2.6f,2.055f,motion.lift)-motion.swing);
        if(hipTurn>allowed) {hipShare=allowed/hipTurn;hipTurn=allowed;}
    }
    float hips=sign*(-.31f+hipTurn-.095f*wind);
    hips+=sign*((fighter.id?.052f:-.221f)*ready+.064f*loadLead);
    if(other.move==ShortKnee&&other.fromClinch) hips=mix(hips,sign*-.06f,ramp(1,7,other.stateAge+fraction)*(1-ramp(13,21,other.stateAge+fraction)));
    if(action==Hook) {
        float pivot=motion.pivot;
        hips+=sign*(.23f*wind-(fighter.id?.13f:.34f)*pivot);
        root+=forward*(.016f*wind+(.024f+.035f*ramp(.76f,1.f,fighter.moveRange))*pivot)+lateral*(sign*(.016f*wind-.038f*pivot));
    }
    float coupling=fighter.feet[0].grounded()&&fighter.feet[1].grounded()?.30f:.48f;
    if(auto hit=received(index);hit&&fighter.reactionAge<24) {
        float twistAtImpact=hit->yawResponse(fighter.interrupted.at[Root],stats);
        float fade=1-ramp(4,19,fighter.reactionAge);
        hips+=twistAtImpact*coupling*ramp(0,4,fighter.reactionAge)*fade;
    }
    rotation[Root]=frameBase*pitch(.69f*tilt)*yaw(hips)*roll(.108f*protect-sign*motion.pelvis*(fighter.stomp()?.08f:downward?action==Round?.25f:.11f:action==Round?.68f:action==Chop?.28f:.11f));
    bool clinchKnee=action==ShortKnee&&fighter.fromClinch;
    if(clinchKnee) {
        float gather=1-ramp(.73f,.92f,fighter.moveRange);
        float entry=other.move==Clinch?other.stateAge+fraction:0.f;
        float closing=ramp(0,5,entry)*(1-ramp(2,6,age-entry));
        float drive=motion.reach-(fighter.judoka()?.27f:.139f)*math::sin(pi*motion.reach);
        float reach=fighter.judoka()?-.065f:mix(.01f,.155f,closing);
        if(!fighter.judoka()) drive=mix(drive,motion.reach,closing);
        float space=fighter.judoka()?0.f:std::max(0.f,length(other.pos-fighter.pos)-fighter.moveRange);
        float tuck=(mix(fighter.judoka()?.374f:.31f,reach,drive)*gather-std::min(space,.13f)*drive)*supportLoad;
        if(fighter.connected) {
            Vec hip=root+rotation[Root]*(bind[Hip+rear]-bind[Root]);
            float held=dot(hip+fighter.contactKnee-fighter.aim,forward);
            tuck=mix(held,tuck,motion.fold)+.047f*math::sin(pi*motion.fold);
        }
        root-=forward*tuck;
    }
    bool carried=tie.move==ShoulderThrow&&!owner;
    ShoulderPivot throwPivot{heldAge};
    Basis wheel;
    if(tie.move==Sasae) {
        float spin=player[tie.owner].stats().lead;
        hips=mix(hips,owner?.18f*spin:.12f*spin,clinch);
        if(!owner) {
            Vec path=yaw(spin*(.44f+.41f*heave))*-tie.direction;
            float angle=.27f*ramp(3,18,heldAge)+.81f*heave;
            Vec axle=cross(up,path);
            wheel=turnAround(axle,angle);
            frameBase=wheel*facing(forward);
            tilt*=1-clinch;
            twist=mix(twist,-.25f*spin*math::sin(pi*sasae.pivot()),clinch);
            rotation[Root]=turnAround(axle,.68f*angle)*facing(forward)*yaw(hips);
        } else rotation[Root]=frameBase*pitch(.54f*tilt)*yaw(hips);
    }
    if(carried) {
        rotation[Root]=frameBase*pitch(.84f*tilt)*yaw(hips);
    }
    Vec planted[2];
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side;
        bool lead=side==fighter.leadSide();
        const FootPlant &support=fighter.feet[foot];
        Basis flatShoe=facing(support.heading);
        float pivot=lead&&kicking?sign*1.42f*motion.pivot*hipShare:!lead&&isCross(action)?sign*.47f*transfer:0.f;
        if(lead&&kicking) {
            const auto &otherFoot=other.feet[other.leadSide()/sideStride];
            Vec gap=otherFoot.position+otherFoot.heading*ballPivot(other.id).z-support.position-support.heading*ballPivot(fighter.id).z;
            float traffic=(1-ramp(.25f,.39f,length(flat(gap))))*ramp(.06f,.18f,-sign*dot(gap,lateral));
            pivot*=1-.36f*traffic;
        }
        if(lead&&action==Hook) pivot=-sign*.61f*motion.pivot;
        float heel=lead?.17f*motion.pivot:(isCross(action)?.26f:action==Lead?.09f:0.f)*transfer;
        if(!lead) heel+=duck*.23f;
        float trail=dot(fighter.pos-support.position,forward)*advance;
        float pushOff=ready*((!lead&&fighter.id?.135f:0.f)+.17f*ramp(.12f,.48f,trail)+.11f*swing(side));
        float tender=std::max(0.f,foot?-limp:limp);
        pushOff=mix(pushOff,.18f*ready,tender);
        if(tie.move==FootSweep||pivotThrow(tie.move)) pushOff=0;
        Basis plant=flatShoe*yaw(pivot)*pitch(heel);
        rotation[ankle]=plant*pitch(pushOff);
        Vec ball={0,-bind[ankle].y,.149f*scale},toe={0,-.092f*scale,.203f*scale};
        Vec footBase=support.position+up*bind[ankle].y+flatShoe*ball-plant*ball;
        footBase+=plant*toe-rotation[ankle]*toe;
        if(!tied&&(action==Idle||action==Hook||downward||(lead&&kicking))) {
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
        if(rearFree&&side!=fighter.leadSide()) continue;
        if(tie.move==Sasae&&!owner&&heldAge>16) continue;
        Vec footBase=tie.move==Clinch?fighter.interrupted.at[ankle]:planted[foot];
        Vec hipOffset=rotation[Root]*(bind[Hip+side]-bind[Root]);
        float reach=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,ankle)-.004f;
        float available=std::sqrt(std::max(.05f,sq(reach)-length2(flat(root+hipOffset-footBase))));
        float excess=std::max(0.f,root.y+hipOffset.y-footBase.y-available);
        root.y-=excess*(carried?1-ramp(12.f,16.4f,heldAge):1.f);
    }
    joint[Root]=root;
    rotation[Waist]=frameBase*roll(.074f*protect-(downward?0.f:sign*motion.pelvis*(action==Round?.34f:action==Chop?.14f:0.f)))*pitch((carried?.69f+.31f*heave:.69f)*tilt)*yaw(mix(hips,twist,carried?.49f+.51f*heave:.49f));
    rotation[Chest]=frameBase*roll(fighter.lean+.118f*protect-.12f*sign*duck+sign*(coil*(kicking?-.21f:.055f)-.027f*loadLead))*pitch(tilt)*yaw(twist);
    float snap=fighter.neckSnap*(1-1.72f*ramp(4,11,fighter.reactionAge));
    rotation[Neck]=frameBase*pitch(.32f+.28f*duck-.38f*fighter.recoil-.84f*snap)*yaw(.31f*twist+.4f*snap);
    rotation[Neck]=rotation[Neck]*pitch(.26f*bow);
    if(pivotThrow(tie.move)&&!owner) rotation[Neck]=blendBasis(rotation[Neck],rotation[Chest]*pitch(.22f),heave);
    rotation[Head]=frameBase*roll(fighter.lean*1.4f)*yaw(.16f*twist+fighter.twist)*pitch(.085f+.09f*block+.24f*duck-.72f*fighter.recoil+(stats.height-other.stats().height)*.52f);
    seatSpine(rig,pose,(up*.004f+forward*.005f)*inhale);
    if(!trackingKick) block=fighter.block;
    for (int side : {0,sideStride}) {
        float hand=side==0?1.f:-1.f;
        bool lead=hand==sign;
        float leadSign=lead?1.f:-1.f;
        int hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        joint[hip]=root+rotation[Root]*(bind[hip]-bind[Root]);
        Vec foot=planted[side?1:0];
        Vec kneePole=rotation[ankle].z+lateral*(hand*(lead?.14f:.21f));
        if(lead&&!tied&&stats.lead!=other.stats().lead&&!fighter.doll.active&&!other.doll.active) {
            Vec near=other.feet[other.leadSide()/sideStride].position;
            float closeRange=1-ramp(.72f,.98f,length(other.pos-fighter.pos));
            float weight=(1-ramp(.18f,.47f,std::abs(dot(near-foot,forward))))*closeRange;
            kneePole-=lateral*(.21f*weight);
        }
        if(lead&&clinchKnee) kneePole+=lateral*(hand*(fighter.judoka()?.63f:.17f)*supportLoad);
        if(lead&&other.move==ShortKnee&&other.fromClinch) {
            float open=ramp(1,7,other.stateAge+fraction)*(1-ramp(13,21,other.stateAge+fraction));
            if(stats.lead!=other.stats().lead) {
                Vec support=other.feet[other.leadSide()/sideStride].position;
                open*=ramp(.12f,.255f,dot(support-foot,forward));
            }
            kneePole+=lateral*(hand*.91f*open);
        }
        if(lead&&(tie.move==Clinch||tie.move==Trip)) {
            Vec gap=tie.soles[index][side/sideStride]-tie.soles[1-index][other.leadSide()/sideStride];
            float lane=dot(gap,cross(up,tie.heading[index]));
            bool outside=lane*hand>0;
            float steer=owner?(outside?.87f:.37f):(outside?.37f:.68f);
            Vec track=yaw(std::copysign(tie.move==Clinch?.56f:steer,lane))*tie.heading[index];
            if(owner&&tie.move==Clinch&&other.interruptedMove==ShortKnee) {
                float room=ramp(.17f,.29f,length(flat(gap)));
                float brace=(1-ramp(4,12,heldAge))*room;
                track=mix(track,yaw(hand*.76f)*tie.heading[index],brace);
            }
            if(!owner&&tie.move==Trip) track+=lateral*(hand*.21f*ramp(12,21,heldAge));
            kneePole=mix(kneePole,track,ramp(0,6,heldAge));
        }
        if(tie.move==Trip&&!lead) {
            Vec track=yaw(hand*(owner?1.18f:1.15f))*tie.heading[index];
            kneePole=mix(kneePole,track,ramp(0,9,heldAge));
        }
        if(tie.move==FootSweep&&owner&&!lead) kneePole+=lateral*(hand*.23f*ramp(6,14,heldAge));
        if(tie.move==FootSweep&&lead) {
            Vec gap=tie.soles[index][side/sideStride]-tie.soles[1-index][other.leadSide()/sideStride];
            float gather=std::copysign(owner?.85f:.74f,dot(gap,cross(up,tie.heading[index])));
            float finish=player[tie.owner].stats().lead*(owner?-.54f:-1.12f)+hand*(owner?.75f:.16f);
            if(stats.lead==other.stats().lead) finish+=hand*(owner?.17f:.12f);
            Vec track=yaw(mix(gather,finish,ramp(7,21,heldAge)))*tie.heading[index];
            kneePole=mix(kneePole,track,ramp(0,5.5f,heldAge));
        }
        if(tie.move==Sasae) {
            float spin=player[tie.owner].stats().lead;
            Vec track;
            if(owner) {
                float path=lead?.17f-1.59f*ramp(3,12,heldAge):-.93f-1.11f*sasae.close()-.34f*sasae.clear();
                track=yaw(spin*path)*tie.direction;
            } else {
                bool stopped=side==other.leadSide();
                Vec away=yaw(spin*(stopped?.76f:-.19f))*tie.heading[index];
                Vec exit=rotation[Root].z+rotation[Root].x*(hand*.22f);
                track=mix(away,exit+up*.47f,ramp(17,30,heldAge));
            }
            kneePole=mix(kneePole,track,ramp(0,6,heldAge));
        }
        if(tie.move==ShoulderThrow) {
            Vec track=forward+lateral*(hand*.20f);
            if(owner&&!lead) {
                Vec leg=unit(foot-joint[hip]);
                track=mix(forward+up*.35f,up*dot(leg,forward)-forward*leg.y,ramp(8,13,heldAge));
            } else if(!owner) {
                track=mix(forward+lateral*(hand*.22f),forward+up*.65f,ramp(9.5f,20.f,heldAge));
            }
            kneePole=mix(kneePole,track,ramp(0,3.f,heldAge));
        }
        if (kicking && !lead) {
            foot=kickAnkle(fighter,other,motion,rig,joint[hip],foot,kneePole);
            if(action==Round&&fighter.connected&&!downward&&lastContact.attacker==index&&lastContact.result==Blocked&&
               lastContact.move==Round&&lastContact.site==sideSite(LElbow,fighter.leadSide())&&motion.fold<1) {
                float elapsed=std::max(0.f,age-fighter.contactAge)/ticksPerSecond;
                float speed=lastContact.impulse/(stats.kg*moves[Round].mass);
                float recoil=std::min(3.4f,speed*.75f)*elapsed*math::exp(-14*elapsed)*(1-motion.fold);
                Basis response=align(fighter.contactKnee,fighter.contactKnee-lastContact.travel*recoil);
                foot=joint[hip]+response*(foot-joint[hip]);
                kneePole=response*kneePole;
            }
            if(!downward) foot.y=std::max(foot.y,bind[ankle].y+.108f*motion.lift);
        }
        if(action==Push&&!lead) {
            Vec hipPoint=joint[hip],anklePoint=foot;
            Vec thigh=jointIK(hipPoint,anklePoint,kneePole,rig.span(hip,knee),rig.span(knee,ankle))-hipPoint;
            float angle=math::atan2(dot(thigh,forward),-thigh.y);
            if(angle<-.5f*pi) angle+=2*pi;
            float limit=2.25f-.65f*tilt;
            if(angle>limit-.15f) {
                float flexion=limit-.15f*math::exp((limit-angle)/.15f-1.f);
                Basis lower=turnAround(lateral,angle-flexion);
                foot=hipPoint+lower*(anklePoint-hipPoint);
                kneePole=lower*thigh;
            }
        }
        bool lifted=carried&&foot.y>bind[ankle].y+.01f;
        if(tie.move==Sasae&&!owner&&foot.y>bind[ankle].y+.01f)
            foot=freeAnkle(joint[hip],foot,rig,side);
        if(lifted) {
            foot=freeAnkle(joint[hip],foot,rig,side);
        }
        joint[knee]=jointIK(joint[hip],foot,kneePole,rig.span(hip,knee),rig.span(knee,ankle));
        if(lifted) {
            Vec old=fighter.pose.at[knee]-fighter.pose.at[hip];
            Vec carried=align(fighter.pose.at[ankle]-fighter.pose.at[hip],foot-joint[hip])*old;
            float radius=length(cross(unit(foot-joint[hip]),joint[knee]-joint[hip]));
            joint[knee]=followHinge(joint[hip],foot,joint[knee],joint[hip]+carried,std::min(.023f,.077f*radius));
        } else if(tied) joint[knee]=followHinge(joint[hip],foot,joint[knee],fighter.pose.at[knee],pivotThrow(tie.move)?.030f:.036f);
        joint[ankle]=foot;
        if(lifted) {
            Basis shoe=shoeAxis(foot-joint[knee],joint[knee]-joint[hip],forward)*pitch(.30f);
            Basis before=fighter.pose.rotation[ankle];
            Basis target=blendBasis(rotation[ankle],shoe,ramp(9,12,heldAge)*ramp(.11f,.26f,foot.y));
            Basis change=target*before.inverse();
            float travel=math::acos(std::clamp(.5f*(change.x.x+change.y.y+change.z.z-1),-1.f,1.f));
            rotation[ankle]=partialRotation(change,std::min(1.f,.072f/std::max(.001f,travel)))*before;
            float floor=soleHeight(rotation[ankle],rig,side?1:0)+ramp(6,9,heldAge)*.021f;
            if(foot.y<floor) {
                foot.y=floor;
                Vec raised=jointIK(joint[hip],foot,joint[knee]-joint[hip],rig.span(hip,knee),rig.span(knee,ankle));
                joint[knee]=followHinge(joint[hip],foot,raised,joint[knee],.02f);
                joint[ankle]=foot;
            }
        }
        if(tie.move==Sasae&&!owner) {
            Basis shoe=shoeAxis(foot-joint[knee],joint[knee]-joint[hip],forward)*pitch(.34f);
            float swing=ramp(17,Tie::sasaeFrames,heldAge)*ramp(.02f,.145f,foot.y-bind[ankle].y);
            rotation[ankle]=blendBasis(rotation[ankle],shoe,swing);
        }
        if(tie.move==FootSweep&&!owner&&!lead&&foot.y>bind[ankle].y) {
            Vec shin=unit(foot-joint[knee]);
            Vec toe=unit(rotation[ankle]*ballPivot(fighter.id));
            float bend=math::acos(std::clamp(dot(shin,toe),-1.f,1.f));
            float free=ramp(.005f,.045f,foot.y-bind[ankle].y);
            if(bend>1.6f) {
                Vec axis=unit(cross(toe,shin),lateral);
                float turn=(bend-1.6f)*free;
                Basis shoe=turnAround(axis,turn)*rotation[ankle];
                float lift=foot.y-soleHeight(rotation[ankle],rig,side?1:0);
                float drop=soleHeight(shoe,rig,side?1:0)-foot.y+lift;
                if(drop>0) turn*=sat((lift-.013f*free)/drop);
                rotation[ankle]=turnAround(axis,turn)*rotation[ankle];
            }
        }
        if(kicking&&!lead) {
            Basis shoe=shoeAxis(foot-joint[knee],joint[knee]-joint[hip],forward)*pitch(.89f);
            if(action==Push) {
                float space=length(other.pos-fighter.pos)-fighter.moveRange;
                float tuck=motion.outside*(1-ramp(.04f,.16f,space))*(1-motion.reach)*ramp(.12f,.96f,motion.lift);
                shoe=fighter.connected?blendBasis(fighter.contactShoe,frameBase*pitch(.43f),motion.fold):
                    frameBase*pitch(.43f-1.79f*motion.reach-1.05f*tuck);
            } else if(action==ShortKnee) shoe=frameBase*pitch(1.03f);
            else if(fighter.stomp()) shoe=frameBase*pitch(.05f);
            rotation[ankle]=blendBasis(rotation[ankle],shoe,motion.lift);
            if(action==Push) {
                Vec shin=unit(foot-joint[knee]);
                Vec toe=unit(rotation[ankle]*ballPivot(fighter.id));
                float projected=dot(shin,toe);
                float clamped=std::clamp(projected,-.1f,.935f);
                if(clamped!=projected) {
                    Vec forwardToe=unit(toe-shin*projected,forward);
                    Vec goal=shin*clamped+forwardToe*std::sqrt(1-sq(clamped));
                    rotation[ankle]=partialRotation(align(toe,goal),ramp(.04f,.29f,motion.lift))*rotation[ankle];
                }
            }
            float clearance=soleHeight(rotation[ankle],rig,side?1:0,pose.forefoot[side?1:0]);
            if(downward) clearance+=scale*.018f*sq(motion.lift);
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
            Vec drive=(up*.090f+rotation[Chest].z*.072f)*scale;
            raise=mix(raise,drive,std::max(extend,coil));
        }
        if(lead&&action==Idle&&other.move==Chop&&fighter.legCheck>0) {
            Vec incomingKnee=other.pose.at[Knee+sideStride-other.leadSide()];
            Vec approach=(incomingKnee-shoulderSocket(pose,rig,side,socket+raise))/scale;
            float proximity=1-ramp(.21f,.41f,length(approach));
            float shrug=fighter.legCheck*proximity*ramp(0,.11f,dot(approach,forward));
            raise+=(up*.036f-forward*.023f)*(shrug*scale);
        }
        if(lead) raise+=(up*.044f-forward*.051f)*shoulderTuck-forward*(.034f*relaxedGuard);
        joint[shoulder]=shoulderSocket(pose,rig,side,socket+raise);
        float reach=mix((fighter.id?.251f:.308f)-.060f*pressure+.014f*math::sin(cadence+.72f),.105f,close);
        Vec guard=joint[Head]+frameBase*Vec{hand*(lead?.132f:.137f),lead?(fighter.id?-.042f:-.06f):.002f,lead?reach:.126f}*scale;
        guard+=up*((lead?(fighter.id?.034f:.083f):.050f)*scale*ready);
        guard+=forward*(lead?((fighter.id?.035f:-.017f)*ready+.015f*loadLead)*(1-close):-.012f*ready);
        guard+=up*(.01f*math::sin(cadence*1.46f+hand)+.008f*inhale+.012f*pressure);
        guard+=lateral*(.011f*math::sin(cadence*.83f-hand));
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
            coverBody=block*ramp(1,10,clock)*(1-ramp(27,42,clock));
            // Thai/MMA vertical forearm wall: keep hand high (chin/temple) while elbow seals ribs/hip across all ranges.
            float range=distance+other.stepDistance*ramp(1,other.start(Round)+1,clock);
            float stretch=ramp(1.15f,1.62f,std::max(range,other.moveRange));
            float across=-hand*dot(gap,cross(up,other.forward));
            float track=ramp(.015f,.14f,across);
            float handY=mix(.02f,.22f,stretch)+.06f*taller-.08f*jam-.09f*(1-taller)*crowd;
            Vec wallOutside={hand*(.195f-.035f*stretch),handY,.245f-.075f*crowd-.045f*jam};
            Vec wallTrack={hand*(.110f-.035f*taller),handY-.02f,.230f-.065f*crowd-.045f*jam};
            check=joint[Chest]+frameBase*mix(wallOutside,wallTrack,track)*scale;
            if(fighter.guardStun&&other.connected&&impact&&impact->result==Blocked&&impact->move==Round&&impact->site==sideSite(LElbow,side)) {
                Vec caught=joint[shoulder]+(fighter.interrupted.fist(side)-fighter.interrupted.at[shoulder]);
                float release=ramp(0,impact->stunFrames,fighter.reactionAge);
                float remaining=1-ramp(27,42,other.stateAge+fighter.guardStun);
                coverBody=mix(coverBody,block*remaining,release);
                check=mix(caught,check,release);
            }
            brace=coverBody*(.65f+.35f*taller);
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
            float width=.141f+.014f*follow+.025f*jam*(1-taller);
            Vec temple=joint[Head]+frameBase*Vec{hand*width,.124f,.092f+.037f*follow+.031f*jam}*scale;
            shell=mix(shell,temple,cover);
            coverTemple=cover*block;
        }
        if(linearKick(other.move)) {
            float start=other.start(other.move);
            coverBody=block*ramp(1,start*.68f,other.stateAge+fraction)*(1-ramp(start+5,start+15,other.stateAge+fraction));
            bool kneeGuard=other.move==ShortKnee;
            float range=length(other.pos-fighter.pos)+other.stepDistance*ramp(1,start+1,other.stateAge+fraction);
            float height=mix(-.266f,.05f,ramp(.87f,1.53f,range))+.066f*taller;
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
        if(lead) guard+=(-forward*.044f+lateral*(hand*.024f))*(makeRoom*(1-block));
        float guardDepth=(.167f-(lead?.037f:0.f)*makeRoom)*scale;
        if((!strike||action==Hook)&&!tied) guard+=forward*std::max(0.f,guardDepth-dot(guard-joint[shoulder],forward))*(1-coverBody-coverTemple);
        if(lead) {
            float depth=dot(guard-fighter.pos,forward);
            float clearance=fighter.id?.070f:.058f;
            float reachLimit=distance*.5f-clearance;
            float natural=dot(joint[Head]-fighter.pos,forward)+scale*(fighter.id?.225f:.248f);
            guard+=(forward*(jointStop(natural,reachLimit,.045f)-depth)
                   -up*(.041f*scale))*relaxedGuard;
        }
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
        if(action==Trip||(tie.move==Trip&&tie.gripFrames()<Tie::escapeFrames)) entry=tripEntry(*this,index,side,fraction,extend);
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
                target=mix(fighter.contactPoint,guard,returning)+frameBase*arc*math::sin(pi*returning);
                if(length2(fighter.rebound)>0) {
                    float t=motion.elapsed;
                    target+=fighter.rebound*(t*math::exp(-19*t)*(1-returning));
                }
                if(retract>0) target.y=mix(target.y,guard.y,retract);
            }
            float clearance=mix(.106f,guardDepth,jammedFinisher*returning);
            target+=forward*std::max(0.f,clearance-dot(target-joint[shoulder],forward));
        } else if(strike) {
            target+=lateral*(hand*.054f*wind)+up*(.021f*wind);
        } else if (throwing) {
            Vec grip=other.pose.at[Chest]+other.forward*.139f+lateral*(hand*(lead?.148f:.196f))+up*(lead?.059f:-.067f);
            if(entry.weight>0) grip=mix(grip,entry.target,entry.weight);
            float steer=ramp(.14f,.84f,extend);
            grip=mix(grip,gripSurface(fighter,other,joint[shoulder],side,grip),steer);
            target=mix(target,grip,extend);
            if(action==Clinch&&outsideTie(fighter,other,side)) {
                int opposite=sideStride-side;
                Vec arm=closest(target,other.pose.at[Elbow+opposite],other.pose.fist(opposite));
                Vec outside=lateral*hand;
                float span=length(rig.handAxis(side));
                float room=std::clamp(span+.052f-dot(target-arm,outside),0.f,span);
                target+=outside*(room*ramp(.14f,.61f,extend)*(1-ramp(.84f,1.f,extend)));
            }
            if(action==Sasae) target+=lateral*(hand*.12f*math::sin(pi*extend))-up*(.114f*math::sin(pi*extend));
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
            Vec surface={sideSign*.244f*math::sin(angle),lead==owner?.084f:-.058f,.199f*math::cos(angle)};
            Vec hold=other.pose.at[Chest]+other.pose.rotation[Chest]*(surface*(other.stats().height/1.8f));
            if(entry.weight>0) hold=mix(hold,entry.target,entry.weight*(1-ramp(4,Tie::escapeFrames,heldAge)));
            if((tie.move==ShoulderThrow&&(owner||lead))||tie.move==Sasae) {
                hold=fighter.interrupted.fist(side);
            } else if(tie.move==ShoulderThrow&&!lead) {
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
        if(fighter.fromClinch&&fighter.judoka()&&action==ShortKnee&&lead) {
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
        if(lead) {
            pole+=(lateral*(hand*.24f)-forward*.45f)*makeRoom;
            pole=mix(pole,-up+lateral*(hand*.22f)-forward*.52f,relaxedGuard);
        }
        pole+=forward*(.22f*coverBody)+lateral*(hand*.34f*coverBody)-up*(other.move==Round?.72f*coverBody:0.f);
        pole+=forward*(.6f*coverTemple);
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
            if(tie.move==Sasae&&!owner) bend=rotation[Chest]*Vec{hand*.73f,-.36f,.32f};
            pole=mix(pole,bend,clinch);
        }
        float forearm=rig.span(elbow,wrist),handLength=length(rig.handAxis(side));
        target=elbowRoom(joint[shoulder],target,rig.span(shoulder,elbow),forearm+handLength,forward);
        joint[elbow]=jointIK(joint[shoulder],target,pole,rig.span(shoulder,elbow),forearm+handLength);
        Vec outside=rotation[Chest].x*hand;
        float frontRoom=dot(joint[elbow]-joint[Chest],rotation[Chest].z);
        float clear=.218f*(1-ramp(.065f,.223f,frontRoom));
        if(lead) clear=std::max(clear,.195f*makeRoom*(1-ramp(.136f,.249f,frontRoom)));
        if(!tied) joint[elbow]=clearElbow(joint[shoulder],joint[elbow],target,joint[Chest],outside,clear*scale*(1-coverBody));
        float travel=checking?.018f:.034f;
        if(action==Idle&&!tied&&fighter.guarding&&isPunch(other.move)) travel=.014f;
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
        if(tie.move==Sasae&&!owner) {
            const auto &lastPose=fighter.pose.at;
            Vec prior=lastPose[elbow]-lastPose[shoulder];
            Vec axis=lastPose[wrist]-lastPose[shoulder];
            Vec carried=joint[shoulder]+align(axis,target-joint[shoulder])*prior;
            joint[elbow]=followHinge(joint[shoulder],target,joint[elbow],carried,.016f);
        } else if((frame||fraction>0)&&!(strike&&action==Hook)&&!recoverArms) {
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
        if(trackingKick&&hand==other.stats().lead&&(block>0||priorCover>0)&&!tied&&!fighter.stun) {
            const auto &prior=fighter.pose.at;
            Vec upper=prior[elbow]-prior[shoulder],lower=prior[wrist]-prior[elbow];
            Vec nextUpper=joint[elbow]-joint[shoulder],nextLower=joint[wrist]-joint[elbow];
            float distanceToGuard=std::max(length(nextUpper-upper),length(nextUpper+nextLower-upper-lower));
            float step=stepTime*9.5f*scale;
            if(distanceToGuard>step) {
                float t=step/distanceToGuard;
                joint[elbow]=joint[shoulder]+unit(mix(upper,nextUpper,t))*rig.span(shoulder,elbow);
                joint[wrist]=joint[elbow]+unit(mix(lower,nextLower,t))*forearm;
            }
        }
        if(strike&&action==Hook) hookArm(pose,rig,fighter,motion,length(flat(other.pos-fighter.pos)));
        if(kicking&&!lead&&!linearKick(action)) {
            Vec arm=unit(frameBase*Vec{hand*.68f,-.54f,-.58f});
            Vec lower=unit(frameBase*Vec{hand*.74f,-.62f,-.16f});
            Vec reachArm=unit(mix(unit(joint[elbow]-joint[shoulder]),arm,motion.counterArm));
            Vec sweep=lateral*(hand*.58f)+forward*.49f;
            Vec reachWrist=unit(mix(unit(joint[wrist]-joint[elbow]),lower,motion.counterHand)+sweep*math::sin(pi*motion.counterHand));
            Vec prior=fighter.pose.at[wrist]-fighter.pose.at[elbow];
            Vec carried=align(fighter.pose.at[elbow]-fighter.pose.at[shoulder],reachArm)*unit(prior);
            float turn=math::acos(std::clamp(dot(carried,reachWrist),-1.f,1.f));
            if(turn>.126f) reachWrist=partialRotation(align(carried,reachWrist),.126f/turn)*carried;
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
        bool escapedKick=!tied&&last.result==Broken&&last.attacker!=index&&(last.move==Trip||last.move==Sasae);
        float airborneKick=(landingKick||escapedKick)?ramp(.19f,.76f,fighter.interrupted.at[Ankle+rear].y):0;
        bool caughtKnee=tie.move==Clinch&&!owner&&fighter.interruptedMove==ShortKnee;
        float response=ramp(0,released?12.f:caughtKnee?9.f:6.f+std::max(4.f*rise,(escapedKick?6.f:4.f)*airborneKick),fighter.reactionAge);
        float travel=std::max(length(fighter.interrupted.at[Ankle]-joint[Ankle]),length(fighter.interrupted.at[RAnkle]-joint[RAnkle]));
        float duration=travel*(tie.move==Clinch||landingKick?11.5f:10.f);
        float recoveryTime=std::max((landingKick?9.f:6.f)+4.f*rise,6.f+(escapedKick?9.5f:8.f)*airborneKick);
        if(isKick(fighter.interruptedMove)&&isKick(other.move)) recoveryTime=std::max(recoveryTime,11.f);
        if(caughtKnee) recoveryTime=std::max(recoveryTime,12.f*ramp(.17f,.70f,fighter.interrupted.at[Ankle+rear].y));
        float recover=ramp(0,std::clamp(duration,recoveryTime,16.f),fighter.reactionAge);
        bool unpivot=!tied&&last.result==Broken&&fighter.interruptedMove==Sasae;
        bool recoverKick=(fighter.interruptedMove==Chop||fighter.interruptedMove==Round)&&recover<1&&fighter.interrupted.at[Ankle+rear].y>bind[Ankle+rear].y+.005f;
        Vec restThigh=joint[Knee+rear]-joint[Hip+rear],restShin=joint[Ankle+rear]-joint[Knee+rear];
        Vec upperArm=joint[Elbow+rear]-joint[Shoulder+rear];
        float landingTicks=other.fromClinch&&last.result==Grabbed&&action==Idle?clinchLandingTicks(fighter,rig,rear):0;
        float landing=landingTicks>0?sat(fighter.reactionAge/landingTicks):1;
        Joints targetPose;
        if(recoverArms) targetPose=joint;
        for(int bone=0;bone<BoneCount;bone++) {
            float weight=bone==Ankle||bone==RAnkle||bone==Knee||bone==RKnee?recover:response;
            if(pivotThrow(tie.move)&&owner&&(bone==Knee||bone==RKnee||bone==Ankle||bone==RAnkle)) weight=ramp(0,2.5f,heldAge);
            if(landingKick&&tie.move==Sasae&&(bone==Knee+rear||bone==Ankle+rear)) weight=ramp(0,10,heldAge);
            if(recoverKick&&bone==Ankle+fighter.leadSide()) weight=response;
            if(clinchKnee&&(bone==Ankle||bone==RAnkle))
                weight=bone==Ankle+rear?recover*ramp(3.5f,6.f,age):1.f;
            bool returningPush=fighter.interruptedMove==Push&&bone==Ankle+rear;
            if((bone==Ankle||bone==RAnkle)&&!returningPush&&!recoverKick&&!tied&&!released&&action==Idle&&last.result!=Broken) {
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
            if(unpivot&&(bone==Knee+fighter.leadSide()||bone==Ankle+fighter.leadSide())) weight=ramp(0,10,fighter.reactionAge);
            joint[bone]=mix(fighter.interrupted.at[bone],joint[bone],weight);
            Basis from=fighter.interrupted.rotation[bone];
            if(unpivot&&bone==Ankle+fighter.leadSide()) {
                rotation[bone]=partialRotation(rotation[bone]*from.inverse(),weight)*from;
                float step=ramp(.012f,.15f,length(flat(planted[bone==RAnkle]-fighter.interrupted.at[bone]))+.1f*length(rotation[bone].z-from.z));
                joint[bone].y+=.058f*step*4*weight*(1-weight);
            } else rotation[bone]=blendBasis(from,rotation[bone],weight);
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
                if(recoverArms) {
                    float follow=hitRecovery?ramp(0,10,fighter.reactionAge):response;
                    const auto &start=fighter.interrupted.at;
                    Vec u0=start[mid]-start[mid-1],v0=start[mid+1]-start[mid];
                    Vec u1=targetPose[mid]-targetPose[mid-1],v1=targetPose[mid+1]-targetPose[mid];
                    Basis from=jointFrame(u0,v0),to=jointFrame(u1,v1);
                    Basis arm=partialRotation(to*from.inverse(),follow)*from;
                    auto flex=[](Vec a,Vec b){return math::atan2(length(cross(a,b)),dot(a,b));};
                    float bend=mix(flex(u0,v0),flex(u1,v1),follow);
                    upper=arm.x;
                    lower=arm.x*math::cos(bend)+arm.y*math::sin(bend);
                }
                float swingWeight=std::max(counterSweep,tripReturn);
                if(swingWeight>0&&mid==Elbow+rear) {
                    float progress=tripReturn>0?ramp(0,11,fighter.reactionAge):sweepArc;
                    auto swing=[&](int bone,Vec target,Vec current) {
                        Vec start=fighter.interrupted.at[bone]-fighter.interrupted.at[bone-1];
                        Vec axis=cross(start,target);
                        float angle=math::atan2(length(axis),dot(start,target));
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
            bool escaping=!tied&&last.result==Broken&&(last.move==Sasae||last.move==Trip)&&mid==Knee+rear;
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
                if(caughtKnee) {
                    bool inside=fighter.stats().lead==other.stats().lead;
                    end-=(forward*(inside?.18f:.08f)-up*.076f)*arc;
                    if(inside) {
                        end-=outward*(.095f*arc);
                        float tuck=mix(fighter.judoka()?.22f:.17f,.06f,ramp(.12f,.38f,recover));
                        joint[mid]-=outward*(tuck*arc);
                    }
                }
            }
            end+=(clearance-up*(escaping?.015f:.095f))*arc;
            Vec pole=joint[mid]-origin;
            if(replant||escaping) pole+=clearance*arc;
            if(released&&mid==Knee+fighter.leadSide()&&other.doll.thrownBy==FootSweep) {
                float step=ramp(0,4,fighter.reactionAge)*(1-ramp(6,12,fighter.reactionAge));
                pole+=outward*(.128f*step);
            }
            if(released&&mid==Knee+fighter.leadSide()&&other.doll.thrownBy==Trip) {
                Vec gap=fighter.interrupted.at[mid]-other.doll.start.at[mid];
                float step=ramp(0,4,fighter.reactionAge)*(1-ramp(7,14,fighter.reactionAge));
                pole+=outward*(.12f*step*ramp(.04f,.20f,dot(gap,outward)));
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
            if(replant&&tie.move==Sasae) floor+=airborne*.068f*ramp(0,6,heldAge)*(1-ramp(9,14,heldAge));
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
            bool carriedFoot=(replant||escaping)&&airborne>0;
            if(escaping&&airborne>0) {
                float minimum=sq(thigh)+sq(shin)+2*thigh*shin*math::cos(150.f*pi/180);
                if(length2(end-origin)<minimum) end=origin+unit(end-origin,-up)*std::sqrt(minimum);
            }
            joint[mid]=jointIK(origin,end,pole,thigh,shin);
            float hingeTravel=pivotThrow(tie.move)&&owner?.030f:carriedFoot?.019f:.035f;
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
    bool guided=action==Push||fighter.interruptedMove==Push;
    if(guided||(!tied&&!released&&action==Idle&&length2(fighter.contactKnee)>0)) {
        int hip=Hip+rear,knee=Knee+rear;
        Vec thigh=unit(joint[knee]-joint[hip]),shin=unit(joint[knee+1]-joint[knee]);
        Vec hinge=cross(thigh,shin);
        float tracking=guided?ramp(-.87f,-.28f,thigh.y)*ramp(.05f,.28f,length(hinge)):0.f;
        for(int bone:{hip,knee}) {
            Vec axis=joint[bone+1]-joint[bone];
            Vec rest=bind[bone+1]-bind[bone];
            Vec across=mix(rotation[bone].x,unit(hinge),tracking);
            Basis frame=jointFrame(axis,across)*jointFrame(rest,right).inverse();
            Vec prior=fighter.pose.rotation[bone].x;
            Vec carry=align(fighter.pose.at[bone+1]-fighter.pose.at[bone],axis)*prior;
            float angle=math::atan2(dot(unit(axis),cross(carry,frame.x)),dot(carry,frame.x));
            if(guided||std::abs(angle)>.075f) rotation[bone]=turnAround(unit(axis),std::clamp(angle,-.052f,.052f)-angle)*frame;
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
        if(!tied&&fighter.stun&&isKick(fighter.interruptedMove)) {
            rotation[wrist]=grip*rest.inverse();
            limitWrist(pose,fighter.pose,rig,side,.125f);
        }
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
            float roll=math::atan2(dot(grip.x,cross(from,to)),dot(from,to));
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
        if(fighter.fromClinch&&(side==fighter.leadSide()?action==ShortKnee:!fighter.judoka())) curl=mix(.31f,.97f,returning);
        pose.grip[side?1:0]=mix(fighter.interrupted.grip[side?1:0],curl,ramp(0,6,fighter.reactionAge));
    }
    return fighter.doll.active?fallenPose(fighter,rig,other,&pose):pose;
}

std::array<Capsule,10> targets(const Fighter &fighter,const Pose &pose) {
    const auto &joint=pose.at;
    float scale=fighter.stats().height/1.8f;
    float growth=.5f*fighter.ribTravel(pose);
    Vec face=pose.chin(),sternum=joint[Chest]+pose.rotation[Chest].z*(.075f+growth);
    return {{ {face-up*.029f,face+up*.05f,.086f*scale},
        {joint[Waist]+pose.rotation[Waist].z*(.055f+growth),sternum+up*.047f,.139f*scale+growth},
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
    if(fighter.move==Push||fighter.downKick()) return {knee,ankle,tipRadius(fighter.move)};
    return {mix(knee,ankle,.30f),ankle,tipRadius(fighter.move)};
}

}
