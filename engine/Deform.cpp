#include "Deform.hpp"
#include <span>

namespace fl {
SkinTransform dualQuaternion(const SkinJoint &joint) {
    Basis basis=joint.rotation;
    Vec vector,shift=joint.translation;
    float scalar,trace=basis.x.x+basis.y.y+basis.z.z;
    if(trace>0) {
        scalar=.5f*std::sqrt(1+trace);
        vector=Vec{basis.y.z-basis.z.y,basis.z.x-basis.x.z,basis.x.y-basis.y.x}/(4*scalar);
    } else if(basis.x.x>basis.y.y && basis.x.x>basis.z.z) {
        float divisor=2*std::sqrt(1+basis.x.x-basis.y.y-basis.z.z);
        vector={divisor*.25f,(basis.x.y+basis.y.x)/divisor,(basis.x.z+basis.z.x)/divisor};
        scalar=(basis.y.z-basis.z.y)/divisor;
    } else if(basis.y.y>basis.z.z) {
        float divisor=2*std::sqrt(1+basis.y.y-basis.x.x-basis.z.z);
        vector={(basis.x.y+basis.y.x)/divisor,divisor*.25f,(basis.y.z+basis.z.y)/divisor};
        scalar=(basis.z.x-basis.x.z)/divisor;
    } else {
        float divisor=2*std::sqrt(1+basis.z.z-basis.x.x-basis.y.y);
        vector={(basis.x.z+basis.z.x)/divisor,(basis.y.z+basis.z.y)/divisor,divisor*.25f};
        scalar=(basis.x.y-basis.y.x)/divisor;
    }
    return {vector,scalar,(shift*scalar+cross(shift,vector))*.5f,-.5f*dot(shift,vector)};
}

ArmShape armShape(const Fighter &fighter,const Pose &pose,int side) {
    int offset=side*sideStride,elbow=Elbow+offset;
    Vec upper=unit(pose.at[elbow]-pose.at[elbow-1]);
    Vec lower=unit(pose.at[elbow+1]-pose.at[elbow]);
    float tone=fighter.doll.active?.1f+.9f*ramp(1.04f,1.45f,fighter.doll.ground):1.f;
    float bend=ramp(0,1.56f,1-dot(upper,lower))*tone;
    float reach=ramp(-.13f,.83f,dot(upper,pose.rotation[Chest].z));
    float effort=std::max(fighter.block*.56f,ramp(0,4,fighter.guardStun));
    if(isPunch(fighter.move)&&(fighter.leadSide()==offset)==leadHand(fighter.move)) {
        float start=fighter.start(fighter.move);
        effort=std::max(effort,ramp(0,start,fighter.stateAge)*(1-ramp(start+2,start+12,fighter.stateAge)));
    } else if(fighter.move>=Trip) effort=std::max(effort,pose.grip[side]);
    float recruitment=sat(.16f+.41f*pose.grip[side]+.48f*effort+.17f*fighter.body.adrenaline)*(1-.65f*fighter.body.arm(offset));
    float tension=mix(bend,sat(bend*recruitment+.24f*reach*effort),ramp(.1f,1,tone));
    return {bend,reach,pose.grip[side],tension};
}

namespace {
struct SupportPoint {
    int16_t position[3];
    int8_t normal[3];
    uint8_t bones[4],weights[4];
    int8_t correction[5];
};
#include "support_mesh.h"

float floorPoint(const SupportPoint &sample,const SkinTransform *palette,float expansion,const ArmShape &arm) {
    SkinTransform blend;
    for(int slot=0;slot<4&&sample.weights[slot];slot++) {
        const auto &joint=palette[sample.bones[slot]];
        float alignment=dot(blend.spin,joint.spin)+blend.scalar*joint.scalar;
        float share=(sample.weights[slot]/255.f)*(slot==0?1.f:2*ramp(-.105f,.105f,alignment)-1);
        blend.spin+=joint.spin*share;blend.scalar+=joint.scalar*share;
        blend.dual+=joint.dual*share;blend.offset+=joint.offset*share;
    }
    auto unpack=[](const auto *values,float scale) {
        return Vec{values[0]*scale,values[1]*scale,values[2]*scale};
    };
    Vec point=unpack(sample.position,.0001f),normal=unpack(sample.normal,1.f/127);
    Vec delta=unpack(sample.correction+1,.0002f);
    float ribs=ramp(1.03f,1.31f,point.y)*(1-ramp(1.4f,1.54f,point.y))*(1-ramp(.13f,.24f,std::abs(point.x)));
    float amount=sample.correction[4]>88?arm.grip:sample.correction[4]>29?arm.reach:arm.bend;
    point+=delta*amount+normal*(sample.correction[0]*.0002f*arm.tension+.009f*ribs*expansion);
    Vec spin=blend.spin;
    Vec offset=blend.dual*blend.scalar-spin*blend.offset+cross(spin,blend.dual);
    Vec turned=cross(spin,point*blend.scalar+cross(spin,point));
    return point.y+2*(turned.y+offset.y)/(length2(spin)+sq(blend.scalar));
}
}

float supportHeight(const Rig &rig,const Fighter &fighter,const Pose &pose) {
    Palette palette=deform(rig,pose);
    SkinTransform transforms[skinCount];
    for(int bone=0;bone<skinCount;bone++) transforms[bone]=dualQuaternion(palette[bone]);
    ArmShape arms[]={armShape(fighter,pose,0),armShape(fighter,pose,1)};
    float lowest=pose.at[Root].y;
    auto points=fighter.id?std::span<const SupportPoint>(surface1):std::span<const SupportPoint>(surface0);
    for(const auto &point:points) {
        int side=point.position[0]<=0;
        lowest=std::min(lowest,floorPoint(point,transforms,pose.expansion,arms[side]));
    }
    return lowest;
}

static float axialAngle(Basis from,Basis to,Vec axis) {
    Vec reference=unit(cross(axis,std::abs(axis.y)<.8f?up:front));
    Vec turned=to*(from.inverse()*reference);
    return std::atan2(dot(axis,cross(reference,turned)),dot(reference,turned));
}

Palette deform(const Rig &rig,const Pose &pose) {
    Palette palette{};
    const auto &rest=rig.skeleton;
    auto place=[&](int index,Vec pivot,Basis rotation) {
        palette[index]={rotation,pivot-rotation*rest[index]};
    };
    auto copy=[&](int index,int landmark) {
        palette[index]={pose.rotation[landmark],pose.at[landmark]-pose.rotation[landmark]*rig.bind[landmark]};
    };
    auto between=[&](int index,int first,int second,float fraction) {
        Basis axes=blendBasis(palette[first].rotation,palette[second].rotation,fraction);
        place(index,mix(palette[first].place(rest[index]),palette[second].place(rest[index]),fraction),axes);
    };
    copy(1,Root);copy(36,Waist);copy(37,Chest);
    between(34,1,36,.4f);between(35,1,36,.8f);
    copy(110,Neck);copy(113,Head);
    between(111,110,113,.33f);between(112,36,37,.65f);
    palette[114]=palette[113];
    auto twists=[&](int first,int count,int start,int end,Basis from,Basis to,float begin,float step) {
        Vec axis=unit(palette[end].place(rest[end])-palette[start].place(rest[start]));
        Vec local=rest[end]-rest[start];
        from=align(from*local,axis)*from;
        to=align(to*local,axis)*to;
        float angle=axialAngle(from,to,axis);
        for(int part=0;part<count;part++) {
            int index=first+part;
            Basis rotation=turnAround(axis,angle*(begin+part*step))*from;
            place(index,palette[start].place(rest[index]),rotation);
        }
    };
    for(int side:{0,1}) {
        int offset=side*sideStride,arm=74-36*side,leg=2+16*side;
        copy(leg,Hip+offset);copy(leg+1,Knee+offset);copy(leg+2,Ankle+offset);
        for(int part=3;part<=6;part++) palette[leg+part]=palette[leg+2];
        twists(leg+7,4,leg+1,leg+2,palette[leg+1].rotation,palette[leg+2].rotation,.15f,.19f);
        twists(leg+11,5,leg,leg+1,palette[1].rotation,palette[leg].rotation,.19f,.2025f);
        copy(arm+1,Shoulder+offset);copy(arm+2,Elbow+offset);copy(arm+4,Wrist+offset);
        Vec base=palette[37].place(rest[arm]);
        Vec shoulder=pose.at[Shoulder+offset];
        Basis clavicle=align(palette[37].rotation*(rest[arm+1]-rest[arm]),shoulder-base)*palette[37].rotation;
        place(arm,base,clavicle);
        twists(arm+31,5,arm+1,arm+2,clavicle,palette[arm+1].rotation,.10f,.225f);
        twists(arm+27,4,arm+2,arm+4,palette[arm+2].rotation,palette[arm+4].rotation,.15f,.215f);
        palette[arm+3]=palette[arm+4];
        auto fingers=articulate(rig,pose,side);
        std::copy(fingers.begin(),fingers.end(),palette.begin()+wristIndex(side)+1);
    }
    return palette;
}
}
