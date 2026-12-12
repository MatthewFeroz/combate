#include "Motion.hpp"

namespace fl {
Basis jointFrame(Vec axis,Vec secondary) {
    Vec along=unit(axis);
    Vec hinge=unit(cross(along,secondary),unit(cross(along,up),front));
    return {along,cross(hinge,along),hinge};
}
static Vec softenReach(Vec origin,Vec target,float span,float blend) {
    Vec path=target-origin;
    float start=span-.001f-blend;
    if(length2(path)<=sq(start)) return target;
    return origin+unit(path)*(span-.001f-blend*std::exp((start-length(path))/blend));
}
static Vec clearTorso(Vec shoulder,Vec elbow,Vec target,Vec chest,Vec outside,float width) {
    Vec axis=unit(target-shoulder);
    Vec center=shoulder+axis*dot(elbow-shoulder,axis);
    float radius=length(elbow-center);
    Vec lateral=outside-axis*dot(outside,axis);
    float clearance=width-dot(center-chest,outside);
    if(dot(elbow-chest,outside)>=width||radius<.001f||length2(lateral)<.001f) return elbow;
    float amount=std::clamp(clearance/(length(lateral)*radius),-1.f,.98f);
    lateral=unit(lateral);
    Vec tangent=unit(cross(axis,lateral));
    if(dot(tangent,elbow-center)<0) tangent=-tangent;
    return center+(lateral*amount+tangent*std::sqrt(1-sq(amount)))*radius;
}
void rotateLimbs(Pose &pose,const Rig &rig) {
    for (int side : {0,sideStride}) {
        for (int bone : {Hip,Knee}) {
            int index=bone+side;
            Basis base=pose.rotation[Root];
            Vec bindAxis=rig.bind[index+1]-rig.bind[index];
            pose.rotation[index]=align(base*bindAxis,pose.at[index+1]-pose.at[index])*base;
        }
        int shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        Vec upper=rig.bind[elbow]-rig.bind[shoulder],lower=rig.bind[wrist]-rig.bind[elbow];
        Vec raised=pose.at[elbow]-pose.at[shoulder],bent=pose.at[wrist]-pose.at[elbow];
        pose.rotation[shoulder]=jointFrame(raised,bent)*jointFrame(upper,lower).inverse();
        pose.rotation[elbow]=jointFrame(bent,raised)*jointFrame(lower,upper).inverse();
        pose.rotation[wrist]=pose.rotation[elbow];
        pose.knuckles[side?1:0]=unit(bent)*length(rig.handAxis(side));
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
            if(tie.move==Turn) swivel*=1-ramp(2,10,tie.age);
            float slope=std::clamp(-std::asin(std::clamp(sight.y,-1.f,1.f)),-.38f,.79f);
            float flinch=sat(1.25f*fighter.recoil);
            float snap=fighter.neckSnap*(1-1.48f*ramp(5,12,fighter.reactionAge));
            Basis tracking=facing(fighter.forward)*yaw(swivel*(1-flinch)+fighter.twist+snap*.35f)*pitch(slope*(1-flinch)-.55f*flinch-.48f*snap);
            Basis gaze=tracking*roll(fighter.lean-.035f*fighter.stats().lead);
            Basis tracked=blendBasis(fighter.interrupted.rotation[Head],gaze,ramp(.1f,3.3f,fighter.reactionAge));
            if(tie.move==Turn&&index!=tie.owner) tracked=blendBasis(tracked,fighter.pose.rotation[Chest]*pitch(.38f),ramp(10,19,tie.age));
            fighter.pose.rotation[Head]=fighter.doll.active?blendBasis(fighter.pose.rotation[Head],tracked,ramp(.85f,riseTime,fighter.doll.ground)):tracked;
        }
    }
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
    float wind=motion.load,extend=kicking?motion.turn:motion.reach,coil=motion.turn;
    float transfer=motion.shift,returning=motion.recoil;
    bool tied=tie.owner!=-1, owner=tie.owner==index;
    float heldAge=tie.age-1+fraction;
    float clinch=tied?ramp(0,5,heldAge):0;
    float heave=tied&&tie.move!=Clinch?ramp(9,21,heldAge):0;
    float load=tied?ramp(2,10,heldAge)*(1-heave):0;
    float block=fighter.block, duck=mix(fighter.duck,ease(fighter.duck),.42f);
    float resting=(1-coil)*(1-clinch)*(1-fighter.recoil)*(1-duck);
    float pressure=1-ramp(.78f,1.98f,length(other.pos-fighter.pos));
    float close=(1-ramp(.61f,1.02f,length(other.pos-fighter.pos)))*(1-clinch);
    float shift=resting*(sway*(fighter.id?.022f:.029f)-.011f*pressure)-.024f*wind;
    float inhale=breath*(1-.72f*coil)-coil*.5f;
    pose.expansion=inhale;
    float attackTurn=(action==Lead?-.70f:isCross(action)?1.17f:linearKick(action)?.41f:kicking?.93f:throwing?.52f:0);
    float twist=sign*(-.455f+.12f*block+attackTurn*coil-(isCross(action)?.10f:.035f)*wind+.038f*sway+(fighter.id?.068f:-.064f)*resting)+fighter.twist;
    float dip=.018f+.30f*duck+.029f*wind+.082f*fighter.stumble+.042f*block+.11f*load;
    float tilt=.195f+.34f*duck+.06f*block+.021f*sway-.33f*fighter.recoil+.34f*fighter.stumble-.085f*close;
    if (punching) tilt+=(isCross(action)?.095f:.045f)*coil;
    if(action==BodyCross) {
        float level=ramp(0,10,age)*(1-ramp(fighter.start(action)+2,fighter.duration(action)-4,age));
        dip+=.166f*level;
        tilt+=.155f*level*(1-close);
    }
    if (kicking) tilt-=(action==Round?.53f:.29f)*coil;
    if (tied) {
        twist=mix(twist,sign*(owner?.15f:-.1f),clinch);
        if(tie.move==Clinch) {
            tilt+=(owner?.035f:.085f)*clinch;
            dip-=.067f*load;
        } else if(tie.move==Trip) {
            tilt+=owner?.19f*heave:-.12f*clinch-.70f*heave;
            dip+=owner?.108f*heave:.24f*heave;
        } else {
            tilt+=owner?.57f*heave:-.14f*clinch-1.51f*ramp(6,22,heldAge);
            dip+=owner?.09f*load+.085f*heave:-.094f*heave+.213f*ramp(13,22,heldAge);
        }
    }
    float gait=fighter.stepPhase;
    float limp=fighter.body.leg(0)-fighter.body.leg(sideStride);
    dip+=.058f*std::abs(limp)*(.65f+.35f*std::sin(gait)*fighter.walking);
    tilt+=fighter.body.felt()*.089f+fighter.body.peak(Ribs,Pelvis)*.105f;
    float bob=.004f*inhale-.012f*fighter.walking*std::cos(2*gait)-resting*(.006f*std::sin(cadence*1.76f)+.004f*pressure);
    float rootY=bind[Root].y+scale*(-.055f+bob-dip+.045f*float(kicking)*extend);
    Vec root=fighter.pos+up*rootY+forward*(scale*(shift-.09f*duck+.012f*transfer-.037f*fighter.recoil-.039f*close));
    root-=forward*(fighter.swayBack*ramp(1,5,fighter.reactionAge));
    root+=lateral*(.005f*inhale+sign*(kicking?.125f*motion.lift:.029f*transfer)-.067f*limp+resting*.015f*std::sin(.77f*cadence));
    if(kicking) root+=forward*(.123f*motion.lift);
    float hips=sign*(-.31f+(kicking?1.58f*motion.pelvis:attackTurn*.48f*transfer)-.095f*wind);
    rotation[Root]=frameBase*yaw(hips)*roll(-sign*motion.pelvis*(action==Round?.25f:.11f));
    Vec planted[2];
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side;
        bool lead=side==fighter.leadSide();
        const FootPlant &support=fighter.feet[foot];
        Basis flatShoe=facing(support.heading);
        float pivot=lead&&kicking?sign*1.42f*motion.pivot:!lead&&isCross(action)?sign*.47f*transfer:0.f;
        float heel=lead?.17f*motion.pivot:(isCross(action)?.26f:action==Lead?.09f:0.f)*transfer;
        if(!lead) heel+=duck*.23f;
        rotation[ankle]=flatShoe*yaw(pivot)*pitch(heel);
        Vec ball={0,-bind[ankle].y,.149f*scale};
        Vec footBase=support.position+up*bind[ankle].y+flatShoe*ball-rotation[ankle]*ball;
        if(lead&&fighter.legCheck>0&&!tied) {
            float check=fighter.legCheck;
            footBase+=(up*.172f+forward*.051f+lateral*(sign*.039f))*(check*scale);
            rotation[ankle]=rotation[ankle]*yaw(sign*.31f*check)*pitch(.295f*check);
        }
        footBase.y=std::max(footBase.y,soleHeight(rotation[ankle],rig,foot));
        planted[foot]=footBase;
    }
    if(tied) clinchFeet(*this,index,heldAge,planted,pose);
    if(!tied) for(int foot:{0,1}) {
        int side=foot*sideStride;
        if(kicking&&side!=fighter.leadSide()) continue;
        Vec hipOffset=rotation[Root]*(bind[Hip+side]-bind[Root]);
        Vec span=flat(root+hipOffset-planted[foot]);
        float reach=scale*.42f+(planted[foot].y-bind[Ankle+side].y)*.92f;
        Vec correction=limit(span,reach)-span;
        root+=correction;
    }
    for(int foot:{0,1}) {
        int side=foot*sideStride,ankle=Ankle+side;
        if((kicking&&side!=fighter.leadSide())||(tied&&tie.move==Turn&&!owner)) continue;
        Vec footBase=planted[foot];
        Vec hipOffset=rotation[Root]*(bind[Hip+side]-bind[Root]);
        float reach=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,ankle)-.004f;
        float available=std::sqrt(std::max(.05f,sq(reach)-length2(flat(root+hipOffset-footBase))));
        root.y=std::min(root.y,footBase.y+available-hipOffset.y);
    }
    joint[Root]=root;
    rotation[Waist]=frameBase*pitch(.69f*tilt)*yaw(mix(hips,twist,.49f));
    rotation[Chest]=frameBase*roll(fighter.lean-.12f*sign*duck+sign*coil*(kicking?-.21f:.055f))*pitch(tilt)*yaw(twist);
    joint[Waist]=root+rotation[Waist]*(bind[Waist]-bind[Root]);
    joint[Chest]=joint[Waist]+rotation[Chest]*(bind[Chest]-bind[Waist])+(up*.004f+forward*.005f)*inhale;
    joint[Neck]=joint[Chest]+rotation[Chest]*(bind[Neck]-bind[Chest]);
    float snap=fighter.neckSnap*(1-1.72f*ramp(4,11,fighter.reactionAge));
    rotation[Neck]=frameBase*pitch(.32f+.28f*duck-.38f*fighter.recoil-.84f*snap)*yaw(.31f*twist+.4f*snap);
    if(tie.move==Turn&&!owner) rotation[Neck]=blendBasis(rotation[Neck],rotation[Chest]*pitch(.22f),heave);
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
            foot=kickAnkle(fighter,motion,rig,joint[hip],foot,kneePole);
            foot.y=std::max(foot.y,bind[ankle].y+.108f*motion.lift);
        }
        joint[knee]=jointIK(joint[hip],foot,kneePole,rig.span(hip,knee),rig.span(knee,ankle));
        if(tied) joint[knee]=followHinge(joint[hip],foot,joint[knee],fighter.pose.at[knee],.036f);
        joint[ankle]=foot;
        if(kicking&&!lead) {
            Basis shoe=shoeAxis(foot-joint[knee],kneePole,forward)*pitch(.89f);
            if(linearKick(action)) shoe=frameBase*pitch(action==Push?.43f-1.79f*motion.reach:1.03f);
            rotation[ankle]=blendBasis(rotation[ankle],shoe,motion.lift);
            float clearance=soleHeight(rotation[ankle],rig,side?1:0);
            if(foot.y<clearance) {
                foot.y=clearance;
                joint[knee]=jointIK(joint[hip],foot,kneePole,rig.span(hip,knee),rig.span(knee,ankle));
                joint[ankle]=foot;
            }
        }
        bool strike=punching&&(lead==(action==Lead));
        float protract=strike?coil:throwing?extend:.11f*block;
        Vec socket=joint[Chest]+rotation[Chest]*(bind[shoulder]-bind[Chest]);
        Vec clavicle=joint[Chest]+rotation[Chest]*(rig.skeleton[side?38:74]-bind[Chest]);
        Vec girdle=socket-clavicle;
        Vec raise=forward*(.028f+.069f*protract-.018f*wind)+up*(.007f*inhale+.009f*leadSign*resting+.041f*protract+.016f*block);
        joint[shoulder]=clavicle+unit(girdle+raise)*length(girdle);
        float reach=mix((fighter.id?.251f:.308f)-.060f*pressure+.014f*std::sin(cadence+.72f),.105f,close);
        Vec guard=joint[Head]+frameBase*Vec{hand*(lead?.132f:.137f),lead?(fighter.id?-.042f:-.06f):.002f,lead?reach:.126f}*scale;
        guard+=up*(.01f*std::sin(cadence*1.46f+hand)+.008f*inhale+.012f*pressure);
        guard+=lateral*(.011f*std::sin(cadence*.83f-hand));
        Vec shell=joint[Head]+frameBase*Vec{hand*.078f,.069f,.164f-.025f*close}*scale;
        float coverBody=other.move==Round&&hand==other.stats().lead?block*ramp(3,14,other.stateAge+fraction)*(1-ramp(27,42,other.stateAge+fraction)):0;
        float crowd=1-ramp(.78f,1.32f,length(other.pos-fighter.pos));
        float jam=1-ramp(.61f,.80f,length(other.pos-fighter.pos));
        float taller=sat((other.stats().height-stats.height)/.12f);
        float stretch=ramp(1.38f,1.60f,other.moveRange)*taller;
        float line=-.079f-.17f*crowd-.032f*jam+taller*(.03f+.083f*crowd)+.11f*stretch;
        Vec check=joint[Chest]+frameBase*Vec{hand*(.226f-.058f*stretch),line,.286f-.115f*crowd-.091f*jam+.015f*stretch}*scale;
        if(other.move==BodyCross&&!lead) {
            coverBody=block*ramp(2,11,other.stateAge+fraction)*(1-ramp(20,33,other.stateAge+fraction));
            float highLine=jam*taller;
            check=joint[Chest]+frameBase*Vec{hand*(.045f+.025f*highLine),-.023f+.038f*highLine,.262f-.062f*close+.052f*highLine}*scale;
        }
        if(linearKick(other.move)) {
            float start=other.start(other.move);
            coverBody=block*ramp(1,start*.68f,other.stateAge+fraction)*(1-ramp(start+5,start+15,other.stateAge+fraction));
            bool kneeGuard=other.move==ShortKnee;
            float range=length(other.pos-fighter.pos)+other.stepDistance*ramp(1,start+1,other.stateAge+fraction);
            float height=mix(-.206f,.11f,ramp(.87f,1.53f,range))+.066f*taller;
            height-=taller*.112f*ramp(.85f,1.08f,range)*(1-ramp(1.31f,1.59f,range));
            float lineReach=kneeGuard?.196f+.107f*ramp(.78f,1.f,range):.326f-.141f*crowd;
            check=joint[Waist]+frameBase*Vec{hand*.059f,kneeGuard?-.204f:height,lineReach}*scale;
        }
        shell=mix(shell,check,coverBody);
        guard=mix(guard,shell,block);
        if(!strike&&!tied) guard+=forward*std::max(0.f,.154f*scale-dot(guard-joint[shoulder],forward))*(1-coverBody);
        Vec target=guard;
        if (strike) {
            target+=frameBase*Vec{hand*.009f,-.012f,action==Lead?.006f:-.024f}*wind;
            if(action==BodyCross) target-=forward*(jam*.121f*coil);
            Vec destination=fighter.aim+forward*.048f+lateral*(hand*.013f);
            Vec pathToAim=destination-target;
            float steer=action==Lead?.51f*extend*(1-extend):0;
            target=mix(target,destination,extend)+(pathToAim-forward*dot(forward,pathToAim))*steer;
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist)+length(rig.handAxis(side));
            if(returning>0) target=mix(joint[shoulder]+limit(destination-joint[shoulder],span-.001f),guard,returning);
            target=softenReach(joint[shoulder],target,span,.03f);
            if(fighter.connected) target=mix(fighter.contactPoint,guard,returning)+frameBase*Vec{hand*.019f,-.035f,0}*std::sin(pi*returning);
            target+=forward*std::max(0.f,.106f-dot(target-joint[shoulder],forward));
        } else if (throwing) {
            Vec grip=other.pose.at[Chest]+other.forward*.139f+lateral*(hand*(lead?.148f:.196f))+up*(lead?.059f:-.067f);
            target=mix(target,grip,extend);
        } else {
            Vec tucked=joint[Head]+frameBase*Vec{hand*.158f,-.004f,.089f}*scale;
            if(kicking&&lead) tucked=joint[Head]+frameBase*Vec{hand*.114f,.024f,.137f}*scale;
            target=mix(target,tucked,linearKick(action)?motion.lift:kicking?motion.pivot:.91f*coil);
        }
        if (tied) {
            float turn=tie.move==Turn?ramp(1,12,heldAge):0;
            float sideSign=player[tie.owner].stats().lead;
            float angle=lead?.78f:-1.04f;
            angle=owner?mix(-angle,lead?-1.47f:1.99f,turn):mix(angle,lead?-.92f:-2.81f,turn);
            float release=tie.move==Turn&&owner&&!lead?ramp(14,21,heldAge):0;
            angle=mix(angle,.76f,release);
            Vec surface={sideSign*.244f*std::sin(angle),lead==owner?.084f:-.058f,.199f*std::cos(angle)};
            Vec hold=other.pose.at[Chest]+other.pose.rotation[Chest]*(surface*(other.stats().height/1.8f));
            if(owner&&tie.move==Turn) {
                if(lead) {
                    Vec anchor=rotation[Chest].inverse()*(other.pose.at[Wrist+other.leadSide()]-joint[Chest]);
                    anchor.x=sideSign*std::clamp(anchor.x*sideSign+.045f,-.177f,.14f);
                    anchor.z=std::max(.275f,anchor.z);
                    anchor.y=std::clamp(anchor.y+.033f,-.067f,.124f);
                    hold=mix(hold,joint[Chest]+rotation[Chest]*anchor,ramp(0,8,heldAge));
                } else {
                    hold-=other.pose.rotation[Chest].y*(.12f*turn+.18f*release);
                }
            } else if(tie.move==Turn&&!lead) {
                Vec reach=joint[shoulder]+rotation[Chest]*Vec{hand*.18f,-.19f,.42f}*scale;
                hold=mix(hold,reach,ramp(10,19,heldAge));
            }
            target=mix(target,hold,clinch);
            float span=rig.span(shoulder,elbow)+rig.span(elbow,wrist)+length(rig.handAxis(side));
            target=softenReach(joint[shoulder],target,span,.085f);
        }
        if(fighter.fromClinch&&action==ShortKnee&&lead) {
            float hold=(1-ramp(fighter.start(action),fighter.start(action)+10,age))*(1-ramp(.69f,.92f,length(other.pos-fighter.pos)));
            Vec grip=other.pose.at[Chest]+other.forward*.13f+lateral*(hand*.146f)+up*.081f;
            target=mix(target,grip,hold);
        }
        if(fighter.recoil>0) {
            Vec flinch=joint[shoulder]+rotation[Chest]*Vec{hand*.046f,lead?-.048f:.071f,lead?.338f:.266f}*scale;
            target=mix(target,flinch,fighter.recoil);
        }
        float damage=fighter.body.arm(side);
        Vec hanging=joint[shoulder]+frameBase*Vec{hand*.054f,-.483f,.129f}*scale;
        float releaseArm=strike&&fighter.connected?returning:1.f;
        target=mix(target,hanging,releaseArm*(damage>=1?.99f:damage*.13f*(1-.74f*fighter.body.adrenaline)*(1-extend)));
        Vec pole=-up*(1-.24f*protract)+lateral*(hand*(.17f+.33f*protract))-forward*.30f;
        pole+=forward*(.18f*coverBody)+lateral*(hand*.31f*coverBody);
        if(tied&&tie.move==Turn) {
            Vec bend=rotation[Chest]*Vec{hand*.66f,-.82f,.21f};
            if(owner&&!lead) bend=rotation[Chest]*Vec{hand*.52f,-.82f,-.85f};
            pole=mix(pole,bend,clinch);
        }
        float forearm=rig.span(elbow,wrist),handLength=length(rig.handAxis(side));
        joint[elbow]=jointIK(joint[shoulder],target,pole,rig.span(shoulder,elbow),forearm+handLength);
        Vec outside=rotation[Chest].x*hand;
        float clear=.218f*(1-ramp(.065f,.223f,dot(joint[elbow]-joint[Chest],rotation[Chest].z)));
        if(!tied) joint[elbow]=clearTorso(joint[shoulder],joint[elbow],target,joint[Chest],outside,clear*scale*(1-coverBody));
        if(frame||fraction>0) joint[elbow]=followHinge(joint[shoulder],target,joint[elbow],fighter.pose.at[elbow],.034f);
        joint[wrist]=mix(joint[elbow],target,forearm/(forearm+handLength));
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
    if(fighter.reactionAge<16.f) {
        float rise=sat((bind[Root].y-fighter.interrupted.at[Root].y-.12f)/.21f);
        bool released=last.move>=Trip&&last.attacker==index&&other.doll.active&&fighter.stun;
        float response=ramp(0,released?12.f:6.f+4.f*rise,fighter.reactionAge);
        float travel=std::max(length(fighter.interrupted.at[Ankle]-joint[Ankle]),length(fighter.interrupted.at[RAnkle]-joint[RAnkle]));
        float recover=ramp(0,std::clamp(travel*10.f,6.f+4.f*rise,16.f),fighter.reactionAge);
        for(int bone=0;bone<BoneCount;bone++) {
            float weight=bone==Ankle||bone==RAnkle||bone==Knee||bone==RKnee?recover:response;
            joint[bone]=mix(fighter.interrupted.at[bone],joint[bone],weight);
            rotation[bone]=blendBasis(fighter.interrupted.rotation[bone],rotation[bone],weight);
        }
        Vec originalChest=joint[Chest];
        for(int bone:{Waist,Chest,Neck,Head}) {
            Vec direction=unit(joint[bone]-joint[bone-1],rotation[bone].y);
            joint[bone]=joint[bone-1]+direction*rig.span(bone-1,bone);
        }
        for(int side:{0,sideStride}) for(int bone:{Shoulder,Elbow,Wrist}) joint[bone+side]+=joint[Chest]-originalChest;
        for(int mid:{Elbow,RElbow,Knee,RKnee}) {
            Vec origin=joint[mid-1];
            Vec &end=joint[mid+1];
            if(mid==Elbow||mid==RElbow) {
                Vec lower=unit(end-joint[mid],up);
                joint[mid]=origin+unit(joint[mid]-origin,-up)*rig.span(mid-1,mid);
                end=joint[mid]+lower*rig.span(mid,mid+1);
                continue;
            }
            float airborne=ramp(.14f,.70f,fighter.interrupted.at[mid+1].y);
            end+=(lateral*(mid==Knee?.122f:-.122f)-up*.095f)*(airborne*4.f*recover*(1-recover));
            end.y=std::max(end.y,soleHeight(rotation[mid+1],rig,mid==RKnee));
            joint[mid]=jointIK(origin,end,joint[mid]-origin,rig.span(mid-1,mid),rig.span(mid,mid+1));
            joint[mid]=followHinge(origin,end,joint[mid],fighter.pose.at[mid],.035f);
        }
    }
    rotateLimbs(pose,rig);
    for(int side:{0,sideStride}) {
        int wrist=Wrist+side;
        float hand=side?-1.f:1.f;
        bool strike=punching&&((hand==sign)==(action==Lead));
        Vec facingPalm=-lateral*hand-forward*.36f;
        if(kicking&&side!=fighter.leadSide()) facingPalm+=(forward*.84f-up*.54f)*motion.counterArm;
        Vec palm=mix(facingPalm,-up-lateral*(hand*.12f),strike?extend:0.f);
        Basis rest=jointFrame(rig.handAxis(side),rig.palm[side?1:0]);
        Basis grip=jointFrame(joint[wrist]-joint[wrist-1],palm);
        rotation[wrist]=blendBasis(fighter.interrupted.rotation[wrist],grip*rest.inverse(),ramp(0,6,fighter.reactionAge));
        pose.knuckles[side?1:0]=rotation[wrist]*rig.handAxis(side);
        float curl=tied?.31f:throwing?1-.81f*extend:strike?.96f+.04f*extend:.97f;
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
    if (isPunch(fighter.move)) return pose.fist(fighter.move==Lead?lead:rear);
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
