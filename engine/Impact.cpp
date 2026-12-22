#include "Contact.hpp"
#include "Deform.hpp"

namespace fl {
void Reaction::advance() {
    if(length2(spin)+length2(bend)<1.e-9f&&release==0) return;
    spin-=(bend*865.f+spin*34.f)*stepTime;
    bend=limit(bend+spin*stepTime,.43f);
    release=std::max(0.f,release-stepTime*3.9f);
}
void Reaction::apply(Pose &pose) const {
    float angle=length(bend);
    if(angle<.00001f) return;
    Vec axis=bend/angle;
    Basis hinge=turnAround(axis,angle*.58f);
    pose.at[Head]=pose.at[Neck]+hinge*(pose.at[Head]-pose.at[Neck]);
    pose.rotation[Neck]=hinge*pose.rotation[Neck];
    pose.rotation[Head]=turnAround(axis,angle)*pose.rotation[Head];
    for(auto &grip:pose.grip) grip*=1-release*ramp(0,.18f,angle);
}

namespace {
constexpr float dt=1.f/ticksPerSecond;
constexpr float sphere=4.f*pi/3;
Vec tangent(Vec velocity,Vec normal) {return velocity-normal*dot(velocity,normal);}

void deposit(Fighter &fighter,Vec rest,Vec normal,Vec slide,float volume,int frame) {
    auto *dest=&fighter.stains[fighter.cuts.size()];
    for(size_t index=fighter.cuts.size();index<fighter.stains.size();index++) {
        Stain &mark=fighter.stains[index];
        if(mark.volume>0&&length2(mark.origin-rest)<sq(.014f)) {
            mark.volume+=volume;
            mark.frame=frame;
            mark.trail=limit(mark.trail+slide,.049f);
            return;
        }
        if(mark.volume<dest->volume) dest=&mark;
    }
    if(dest->volume<=volume) *dest={rest,normal,slide,volume,frame};
}

void transferMark(Fighter &fighter,const Rig &rig,int bone,const Impact &hit,Vec normal,Vec slide,float volume,int frame) {
    const Pose &pose=fighter.pose;
    Basis inverse=(hit.move==ShortKnee?blendBasis(pose.rotation[bone],pose.rotation[bone-1],.5f):pose.rotation[bone]).inverse();
    Vec rest=rig.bind[bone]+inverse*(hit.point-pose.at[bone]);
    int part=hit.strikingPart;
    if(part>=0&&part%4) {
        auto fingers=articulate(rig,pose,bone==RWrist);
        const SkinJoint &joint=fingers[part+(part>=16)];
        inverse=joint.rotation.inverse();
        rest=inverse*(hit.point-joint.translation);
    }
    deposit(fighter,rest,inverse*normal,inverse*slide,volume,frame);
}

void emit(Fight &fight,Vec point,Vec velocity,float volume) {
    float radius=.001f*math::cbrt(volume/sphere);
    point.y=std::max(radius,point.y);
    fight.drops[fight.nextDrop++%fight.drops.size()]={point,velocity,radius,fight.frame};
    fight.flowing=true;
}

constexpr int anchor[]={Head,Chest,Hip,Knee,RHip,RKnee,Elbow,Wrist,RElbow,RWrist,Shoulder,RShoulder,Root,Ankle,RAnkle,Neck};
using Surfaces=std::array<Capsule,std::size(anchor)>;
Surfaces surfaces(const Fighter &fighter,const Pose &pose) {
    auto zones=targets(fighter,pose);
    Surfaces parts;
    std::copy(zones.begin(),zones.end(),parts.begin());
    float scale=fighter.stats().height/1.8f;
    const auto &joint=pose.at;
    parts[0]={pose.chin()-pose.rotation[Head].y*.026f,pose.chin()+pose.rotation[Head].y*.056f,.084f*scale};
    for(int arm:{0,1}) {
        int side=arm*sideStride;
        parts[10+arm]={joint[Shoulder+side],joint[Elbow+side],.062f*scale};
        parts[13+arm]={joint[Ankle+side],joint[Ankle+side]+pose.rotation[Ankle+side].z*(.157f*scale),.062f*scale};
    }
    parts[12]={joint[Hip],joint[RHip],.108f*scale};
    parts[15]={joint[Neck],joint[Head],.064f*scale};
    return parts;
}

float firstContact(Vec start,Vec end,const Capsule &before,const Capsule &after,float radius) {
    Vec from=start-closest(start,before.from,before.to);
    Vec to=end-closest(end,after.from,after.to);
    Vec delta=to-from;
    float closing=-dot(from,delta);
    if(closing<=0) return 2;
    float gap=length2(from)-sq(before.radius+radius);
    if(gap<=0) return 0;
    float disc=sq(closing)-length2(delta)*gap;
    return disc<0?2:gap/(closing+std::sqrt(disc));
}
}

void Fight::react(const Impact &hit) {
    Fighter &source=player[hit.attacker],&target=player[1-hit.attacker];
    const Rig &rig=rigs[target.id];
    int limb=leadHand(hit.move)?source.leadSide():sideStride-source.leadSide();
    int joint=(isPunch(hit.move)?Wrist:hit.shoe?Ankle:Knee)+limb;
    if(hit.result==Blocked||hit.result==Crushed||hit.region!=Skull) return;
    const Pose &pose=target.pose;
    Vec lever=hit.point-pose.at[Neck];
    float inertia=.175f*target.stats().kg/80.f;
    target.reaction.spin=limit(target.reaction.spin+cross(lever,hit.travel)*(hit.impulse/inertia),22.f);
    target.reaction.release=.78f*sat(.21f+hit.impulse*1.08f/target.stats().kg);
    Basis head=pose.rotation[Head];
    Vec local=head.inverse()*(hit.point-pose.at[Head]);
    Vec normal=unit(local-Vec{0,.067f,.018f}*rig.faceScale(),front);
    Vec outward=head*normal;
    if(float wet=target.sweat*hit.impulse;wet>4) {
        uint32_t mist=uint32_t(frame+7)*22695477u+hit.attacker;
        auto roll=[&](){mist=mist*1664525u+1013904223u;return float(mist>>8)/16777216.f;};
        Vec carry=unit(hit.travel,-outward);
        for(int count=std::min(18,int(wet*.3f));count>0;count--) {
            Vec fan=unit(Vec{roll()-.5f,roll()-.2f,roll()-.5f},up);
            float ahead=.55f+.5f*roll(),aside=.75f*roll();
            Vec direction=unit(carry*ahead+fan*aside,carry);
            Vec velocity=target.velocity+direction*(hit.impulse*(.04f+.07f*roll()));
            spray[nextSpray++%spray.size()]={pose.at[Head]+direction*(.085f*rig.faceScale()),velocity,.0005f+.0009f*roll(),frame};
        }
        flowing=true;
    }
    float compression=sat(-dot(outward,hit.travel));
    Vec slide=tangent(hit.travel,outward);
    float shear=length(slide);
    Vec origin=rig.bind[Head]+local;
    int slot=0;
    bool reopened=false;
    for(int index=0;index<int(target.cuts.size());index++) {
        const auto &spot=target.stains[index];
        if(spot.volume>0&&length2(spot.origin-origin)<sq(.026f)) {slot=index;reopened=true;break;}
        if(spot.volume<target.stains[slot].volume) slot=index;
    }
    float exposure=ramp(.15f,.62f,normal.z);
    float stress=hit.impulse*(.64f+.36f*compression+.31f*shear)+target.body.trauma[hit.site]*.37f;
    float amount=ramp(hit.site==Jaw?18.f:23.f,54.f,stress+(reopened?13.f:0.f))*exposure;
    if(amount<.025f) return;
    auto &spot=target.stains[slot];
    auto &cut=target.cuts[slot];
    if(!reopened) {spot={origin,normal,{}};cut={};}
    float volume=260.f*amount;
    float transfer=volume*(.11f+.14f*compression);
    float scatter=(volume*.29f+cut.bead)*(.32f+.68f*shear);
    float remaining=volume+cut.bead-transfer-scatter;
    cut.bead=remaining*.19f;
    cut.supply+=remaining*.49f;
    spot.volume+=remaining*.32f;
    spot.frame=frame;
    spot.trail=limit(spot.trail+head.inverse()*slide*(amount*.024f),.049f);
    transferMark(source,rigs[source.id],joint,hit,-outward,slide*(-.024f*amount),transfer,frame);
    flowing=true;
    uint32_t seed=uint32_t(frame+1)*1664525u+hit.attacker;
    auto random=[&](){seed=seed*1664525u+1013904223u;return float(seed>>8)/16777216.f;};
    Vec along=unit(slide,head.x),across=cross(outward,along);
    while(scatter>.001f) {
        float share=std::min(scatter,1.1f+12.f*sq(random()));
        float spread=random()*2-1;
        float speed=hit.impulse*(.032f+random()*.044f)/(.75f+.06f*share);
        float ahead=shear+.29f*(random()-.5f),away=.10f+.63f*random();
        Vec direction=unit(along*ahead+across*spread*(.76f-.42f*shear)+outward*away);
        emit(*this,hit.point+outward*.003f,target.velocity+direction*speed,share);
        scatter-=share;
    }
}

void Fight::advanceDrops(const std::array<Pose,2> &before) {
    flowing=false;
    Surfaces start[2],end[2];
    for(int index:{0,1}) {
        Fighter &fighter=player[index];
        const Pose &pose=fighter.pose;
        const Rig &rig=rigs[fighter.id];
        start[index]=surfaces(fighter,before[index]);end[index]=surfaces(fighter,pose);
        Basis head=pose.rotation[Head];
        for(size_t slot=0;slot<fighter.cuts.size();slot++) {
            auto &cut=fighter.cuts[slot];
            auto &spot=fighter.stains[slot];
            if(cut.supply<=0&&cut.bead<=0) continue;
            flowing=true;
            if(spot.frame==frame) continue;
            Vec offset=spot.origin-rig.bind[Head]+spot.trail;
            Vec point=pose.at[Head]+head*offset;
            Vec previous=before[index].at[Head]+before[index].rotation[Head]*offset;
            Vec velocity=(point-previous)/dt;
            Vec normal=head*spot.normal;
            Vec pull=-up*gravity*dt+cut.velocity-velocity;
            cut.velocity=velocity;
            float feed=std::min(cut.supply,dt*(8.f+cut.supply*.96f));
            cut.supply-=feed;
            cut.bead+=feed*.76f;
            spot.volume+=feed*.24f;
            Vec flow=tangent(pull,normal);
            spot.trail=limit(spot.trail+head.inverse()*limit(flow,.31f)*(.009f*ramp(3,19,cut.bead)),.082f);
            bool edge=offset.y<-.015f*rig.faceScale()||length2(spot.trail)>=sq(.077f);
            if(cut.bead>6&&(dot(pull,normal)>.72f||(edge&&cut.bead>=18))) {
                float share=std::min(cut.bead,24.f);
                emit(*this,point+normal*.004f,limit(velocity+pull*.81f,4.6f)+normal*.07f,share);
                cut.bead-=share;
            }
            if(cut.supply==0&&cut.bead>0) {spot.volume+=cut.bead;cut.bead=0;}
        }
    }
    for(auto &drop:drops) {
        if(drop.radius<=0||drop.position.y<=0) continue;
        flowing=true;
        if(drop.frame==frame) continue;
        Vec from=drop.position;
        float drag=.00020f*length(drop.velocity)/drop.radius;
        Vec accel=-up*gravity-drop.velocity*drag;
        Vec to=from+drop.velocity*dt+accel*(.5f*dt*dt);
        drop.velocity+=accel*dt;
        float time=to.y<=drop.radius?sat((from.y-drop.radius)/(from.y-to.y)):1.f;
        int owner=-1,zone=-1;
        for(int index:{0,1}) for(int part=0;part<int(std::size(anchor));part++) {
            float touch=firstContact(from,to,start[index][part],end[index][part],drop.radius);
            if(touch<time) {time=touch;owner=index;zone=part;}
        }
        drop.position=mix(from,to,time);
        if(owner>=0) {
            const auto &initial=start[owner][zone],&surface=end[owner][zone];
            Vec base=mix(initial.from,surface.from,time);
            Vec axis=mix(initial.to,surface.to,time)-base;
            float along=sat(dot(drop.position-base,axis)/std::max(length2(axis),.000001f));
            Vec center=base+axis*along;
            Vec travel=mix(surface.from-initial.from,surface.to-initial.to,along);
            Vec relative=drop.velocity-accel*(dt*(1-time))-travel/dt;
            Vec normal=unit(drop.position-center,-unit(relative));
            Fighter &fighter=player[owner];
            const Pose &prior=before[owner],&pose=fighter.pose;
            float waist=mix(prior.at[Waist].y,pose.at[Waist].y,time);
            int bone=zone==1&&center.y<waist+.08f?Waist:anchor[zone];
            Basis inverse=blendBasis(prior.rotation[bone],pose.rotation[bone],time).inverse();
            Vec pivot=mix(prior.at[bone],pose.at[bone],time);
            Vec rest=rigs[fighter.id].bind[bone]+inverse*(center+normal*surface.radius-pivot);
            float mm=drop.radius*1000;
            Vec streak=limit(tangent(relative,normal)*.004f,.027f);
            deposit(fighter,rest,inverse*normal,inverse*streak,sphere*mm*mm*mm,frame);
            drop.radius=0;
        } else if(to.y<=drop.radius) {
            drop.position.y=0;
            drop.frame=frame;
        }
    }
    for(auto &drop:spray) {
        if(drop.radius<=0) continue;
        flowing=true;
        if(drop.frame==frame) continue;
        Vec accel=-up*gravity-drop.velocity*(.00020f*length(drop.velocity)/drop.radius);
        drop.position+=drop.velocity*dt+accel*(.5f*dt*dt);
        drop.velocity+=accel*dt;
        if(drop.position.y<=0||frame-drop.frame>45) drop.radius=0;
    }
}
}
