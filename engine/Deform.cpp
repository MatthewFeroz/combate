#include "Deform.hpp"
#include <array>
#include <span>
#include <vector>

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

struct UnpackedSupport {
    Vec pos;
    Vec normal;
    Vec delta;
    float ribs;
    float c0Scale;
    float w[4];
    uint8_t b[4];
    uint8_t count;
    uint8_t side;
    uint8_t mode; // 0=bend, 1=reach, 2=grip
    uint8_t hasCorr;
};

struct Plain4 {
    Vec pos;
    float w[4];
    uint8_t b[4];
};
struct Plain4Exp {
    Vec normal;
    float ribs;
};

struct SupportTable {
    std::vector<UnpackedSupport> plain1; // hasCorr == 0, count == 1
    std::vector<Plain4> plain4;          // hasCorr == 0, count == 4 (compact 32 B)
    std::vector<Plain4Exp> plain4Exp;    // parallel array only read when expansion != 0
    std::vector<UnpackedSupport> plainN; // hasCorr == 0, count == 2 or 3
    std::vector<UnpackedSupport> corr;   // hasCorr != 0
    std::vector<uint8_t> usedBones;
    explicit SupportTable(std::span<const SupportPoint> src) {
        std::array<bool,skinCount> used{};
        struct Temp4 { Plain4 p; Plain4Exp e; };
        std::vector<Temp4> tmp4;
        tmp4.reserve(src.size());
        corr.reserve(src.size()/2);
        for(const auto &s:src) {
            UnpackedSupport u{};
            u.pos={s.position[0]*.0001f,s.position[1]*.0001f,s.position[2]*.0001f};
            u.normal={s.normal[0]*(1.f/127),s.normal[1]*(1.f/127),s.normal[2]*(1.f/127)};
            u.delta={s.correction[1]*.0002f,s.correction[2]*.0002f,s.correction[3]*.0002f};
            u.ribs=ramp(1.03f,1.31f,u.pos.y)*(1-ramp(1.4f,1.54f,u.pos.y))*(1-ramp(.13f,.24f,std::abs(u.pos.x)));
            u.c0Scale=s.correction[0]*.0002f;
            u.side=s.position[0]<=0?1:0;
            u.mode=s.correction[4]>88?2:(s.correction[4]>29?1:0);
            u.hasCorr=(s.correction[0]||s.correction[1]||s.correction[2]||s.correction[3])?1:0;
            u.count=0;
            for(int slot=0;slot<4&&s.weights[slot];slot++) {
                u.b[slot]=s.bones[slot];
                u.w[slot]=s.weights[slot]/255.f;
                used[s.bones[slot]]=true;
                u.count++;
            }
            if(u.hasCorr) corr.push_back(u);
            else if(u.count==4) tmp4.push_back({{u.pos,{u.w[0],u.w[1],u.w[2],u.w[3]},{u.b[0],u.b[1],u.b[2],u.b[3]}},{u.normal,u.ribs}});
            else if(u.count==1) plain1.push_back(u);
            else plainN.push_back(u);
        }
        std::sort(tmp4.begin(),tmp4.end(),[](const Temp4 &a,const Temp4 &b) {
            for(int i=0;i<4;i++) if(a.p.b[i]!=b.p.b[i]) return a.p.b[i]<b.p.b[i];
            return false;
        });
        plain4.reserve(tmp4.size());
        plain4Exp.reserve(tmp4.size());
        for(const auto &t:tmp4) { plain4.push_back(t.p); plain4Exp.push_back(t.e); }
        for(int b=0;b<skinCount;b++) if(used[b]) usedBones.push_back(uint8_t(b));
    }
};

const SupportTable &supportTable(int id) {
    static const SupportTable table0{std::span<const SupportPoint>(surface0)};
    static const SupportTable table1{std::span<const SupportPoint>(surface1)};
    return id?table1:table0;
}

inline float alignSign(float alignment) {
    if(alignment>=.105f) return 1.f;
    if(alignment<=-.105f) return -1.f;
    return 2*ramp(-.105f,.105f,alignment)-1;
}

inline float finishFloorY(Vec spin,float scalar,Vec dual,float offset,Vec point) {
    float offsetY=dual.y*scalar-spin.y*offset+(spin.z*dual.x-spin.x*dual.z);
    float cx=spin.y*point.z-spin.z*point.y;
    float cz=spin.x*point.y-spin.y*point.x;
    float turnedY=spin.z*(point.x*scalar+cx)-spin.x*(point.z*scalar+cz);
    return point.y+2*(turnedY+offsetY)/(length2(spin)+sq(scalar));
}

inline float evalFloorY1(const UnpackedSupport &u,const SkinTransform *palette,Vec point) {
    const SkinTransform &j0=palette[u.b[0]];
    float w0=u.w[0];
    return finishFloorY(j0.spin*w0,j0.scalar*w0,j0.dual*w0,j0.offset*w0,point);
}

inline float evalFloorY4Core(const uint8_t b[4],const float w[4],const SkinTransform *palette,Vec point) {
    const SkinTransform &j0=palette[b[0]];
    float w0=w[0];
    Vec spin=j0.spin*w0;
    float scalar=j0.scalar*w0;
    Vec dual=j0.dual*w0;
    float offset=j0.offset*w0;
    {
        const auto &j=palette[b[1]];
        float share=w[1]*alignSign(dot(spin,j.spin)+scalar*j.scalar);
        spin+=j.spin*share;scalar+=j.scalar*share;dual+=j.dual*share;offset+=j.offset*share;
    }
    {
        const auto &j=palette[b[2]];
        float share=w[2]*alignSign(dot(spin,j.spin)+scalar*j.scalar);
        spin+=j.spin*share;scalar+=j.scalar*share;dual+=j.dual*share;offset+=j.offset*share;
    }
    {
        const auto &j=palette[b[3]];
        float share=w[3]*alignSign(dot(spin,j.spin)+scalar*j.scalar);
        spin+=j.spin*share;scalar+=j.scalar*share;dual+=j.dual*share;offset+=j.offset*share;
    }
    return finishFloorY(spin,scalar,dual,offset,point);
}

inline float evalFloorY(const UnpackedSupport &u,const SkinTransform *palette,Vec point) {
    const SkinTransform &j0=palette[u.b[0]];
    float w0=u.w[0];
    Vec spin=j0.spin*w0;
    float scalar=j0.scalar*w0;
    Vec dual=j0.dual*w0;
    float offset=j0.offset*w0;
    for(int slot=1;slot<u.count;slot++) {
        const auto &joint=palette[u.b[slot]];
        float share=u.w[slot]*alignSign(dot(spin,joint.spin)+scalar*joint.scalar);
        spin+=joint.spin*share;scalar+=joint.scalar*share;
        dual+=joint.dual*share;offset+=joint.offset*share;
    }
    return finishFloorY(spin,scalar,dual,offset,point);
}
}

static float axialAngle(Basis from,Basis to,Vec axis) {
    Vec reference=unit(cross(axis,std::abs(axis.y)<.8f?up:front));
    Vec turned=to*(from.inverse()*reference);
    return std::atan2(dot(axis,cross(reference,turned)),dot(reference,turned));
}

static void deformBody(Palette &palette,const Rig &rig,const Pose &pose,bool full) {
    const auto &rest=rig.skeleton;
    auto place=[&](int index,Vec pivot,Basis rotation) {
        palette[index]={rotation,pivot-rotation*rest[index]};
    };
    auto copy=[&](int index,int landmark) { place(index,pose.at[landmark],pose.rotation[landmark]); };
    auto between=[&](int index,int first,int second,float fraction) {
        Basis axes=blendBasis(palette[first].rotation,palette[second].rotation,fraction);
        place(index,mix(palette[first].place(rest[index]),palette[second].place(rest[index]),fraction),axes);
    };
    copy(1,Root);copy(36,Waist);copy(37,Chest);
    between(34,1,36,.19f);between(35,1,36,.56f);
    copy(110,Neck);copy(113,Head);
    between(111,110,113,.53f);
    if(full) {
        between(112,37,110,.88f);
        palette[114]=palette[113];
    }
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
        if(full) {
            for(int part=3;part<=6;part++) palette[leg+part]=palette[leg+2];
        } else {
            palette[leg+3]=palette[leg+2];
        }
        twists(leg+7,4,leg+1,leg+2,palette[leg+1].rotation,palette[leg+2].rotation,.15f,.19f);
        twists(leg+11,5,leg,leg+1,palette[1].rotation,palette[leg].rotation,.19f,.2025f);
        copy(arm+1,Shoulder+offset);copy(arm+2,Elbow+offset);
        Vec base=palette[37].place(rest[arm]);
        Vec shoulder=pose.at[Shoulder+offset];
        Basis clavicle=align(palette[37].rotation*(rest[arm+1]-rest[arm]),shoulder-base)*palette[37].rotation;
        place(arm,base,clavicle);
        twists(arm+31,5,arm+1,arm+2,clavicle,palette[arm+1].rotation,.10f,.225f);
        if(full) {
            copy(arm+4,Wrist+offset);
            twists(arm+27,4,arm+2,arm+4,palette[arm+2].rotation,palette[arm+4].rotation,.15f,.215f);
            palette[arm+3]=palette[arm+4];
            auto fingers=articulate(rig,pose,side);
            std::copy(fingers.begin(),fingers.end(),palette.begin()+wristIndex(side)+1);
        }
    }
}

float supportHeight(const Rig &rig,const Fighter &fighter,const Pose &pose) {
    const SupportTable &table=supportTable(fighter.id);
    Palette palette;
    deformBody(palette,rig,pose,false);
    SkinTransform transforms[skinCount];
    for(uint8_t bone:table.usedBones) transforms[bone]=dualQuaternion(palette[bone]);
    ArmShape arms[]={armShape(fighter,pose,0),armShape(fighter,pose,1)};
    float lowest=pose.at[Root].y;
    float expansion=pose.expansion;
    if(expansion==0.f) {
        for(const auto &u:table.plain1) lowest=std::min(lowest,evalFloorY1(u,transforms,u.pos));
        for(const auto &p:table.plain4) lowest=std::min(lowest,evalFloorY4Core(p.b,p.w,transforms,p.pos));
        for(const auto &u:table.plainN) lowest=std::min(lowest,evalFloorY(u,transforms,u.pos));
        for(const auto &u:table.corr) {
            const ArmShape &arm=arms[u.side];
            float amount=u.mode==2?arm.grip:u.mode==1?arm.reach:arm.bend;
            Vec point=u.pos+u.delta*amount+u.normal*(u.c0Scale*arm.tension);
            lowest=std::min(lowest,u.count==4?evalFloorY4Core(u.b,u.w,transforms,point):evalFloorY(u,transforms,point));
        }
    } else {
        for(const auto &u:table.plain1) lowest=std::min(lowest,evalFloorY1(u,transforms,u.pos+u.normal*(.009f*u.ribs*expansion)));
        for(size_t i=0;i<table.plain4.size();i++) {
            const auto &p=table.plain4[i];
            const auto &e=table.plain4Exp[i];
            lowest=std::min(lowest,evalFloorY4Core(p.b,p.w,transforms,p.pos+e.normal*(.009f*e.ribs*expansion)));
        }
        for(const auto &u:table.plainN) lowest=std::min(lowest,evalFloorY(u,transforms,u.pos+u.normal*(.009f*u.ribs*expansion)));
        for(const auto &u:table.corr) {
            const ArmShape &arm=arms[u.side];
            float amount=u.mode==2?arm.grip:u.mode==1?arm.reach:arm.bend;
            Vec point=u.pos+u.delta*amount+u.normal*(u.c0Scale*arm.tension+.009f*u.ribs*expansion);
            lowest=std::min(lowest,u.count==4?evalFloorY4Core(u.b,u.w,transforms,point):evalFloorY(u,transforms,point));
        }
    }
    return lowest;
}

Palette deform(const Rig &rig,const Pose &pose) {
    Palette palette{};
    deformBody(palette,rig,pose,true);
    return palette;
}
}
