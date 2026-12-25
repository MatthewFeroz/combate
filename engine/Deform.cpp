#include "Deform.hpp"
#include <limits>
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
    } else if(isGrab(fighter.move)) effort=std::max(effort,pose.grip[side]);
    float recruitment=sat(.16f+.41f*pose.grip[side]+.48f*effort+.17f*fighter.body.adrenaline)*(1-.65f*fighter.body.arm(offset));
    float tension=mix(bend,sat(bend*recruitment+.24f*reach*effort),ramp(.1f,1,tone));
    return {bend,reach,pose.grip[side],tension};
}

namespace {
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

static bool trunkBone(int bone) {
    return bone==1||(bone>=34&&bone<=38)||bone==74||(bone>=110&&bone<=114);
}
namespace {
struct SupportPatch {
    std::array<uint8_t,4> bones{};
    int joints=0,first=0,last=0;
    Vec center,half;
    float radius=0,stretch=0,swell=0,puff=0,anchor=1,share[4]{},overlap[4][4]{};
};
struct PatchedSurface {
    std::vector<SupportPoint> points;
    std::vector<SupportPatch> patches;
};
Vec restPoint(const SupportPoint &point) {return Vec{float(point.position[0]),float(point.position[1]),float(point.position[2])}*.0001f;}
PatchedSurface patchSurface(int id) {
    constexpr int patchSize=16;
    auto surface=supportSurface(id);
    PatchedSurface out{{surface.begin(),surface.end()},{}};
    auto joints=[](const SupportPoint &point) {
        std::array<uint8_t,4> bones{255,255,255,255};
        for(int slot=0;slot<4&&point.weights[slot];slot++) bones[slot]=point.bones[slot];
        return bones;
    };
    std::stable_sort(out.points.begin(),out.points.end(),[&](const auto &a,const auto &b) {
        bool first=trunkBone(a.bones[0]),second=trunkBone(b.bones[0]);
        return first!=second?first:joints(a)<joints(b);
    });
    auto split=[&](auto &self,int first,int last)->void {
        Vec low=restPoint(out.points[first]),high=low;
        for(int i=first;i<last;i++) {
            Vec at=restPoint(out.points[i]);
            low={std::min(low.x,at.x),std::min(low.y,at.y),std::min(low.z,at.z)};
            high={std::max(high.x,at.x),std::max(high.y,at.y),std::max(high.z,at.z)};
        }
        if(last-first>patchSize) {
            Vec size=high-low;
            float Vec::*axis=size.x>=size.y&&size.x>=size.z?&Vec::x:size.y>=size.z?&Vec::y:&Vec::z;
            int middle=(first+last)/2;
            std::stable_sort(out.points.begin()+first,out.points.begin()+last,
                             [&](const auto &a,const auto &b) {return restPoint(a).*axis<restPoint(b).*axis;});
            self(self,first,middle);
            self(self,middle,last);
            return;
        }
        SupportPatch patch;
        patch.bones=joints(out.points[first]);
        while(patch.joints<4&&patch.bones[patch.joints]!=255) patch.joints++;
        patch.first=first;patch.last=last;
        patch.center=(low+high)*.5f;
        patch.half=(high-low)*.5f;
        for(int i=first;i<last;i++) {
            const auto &point=out.points[i];
            const auto &shape=point.correction;
            float normal=length(Vec{float(point.normal[0]),float(point.normal[1]),float(point.normal[2])})/127;
            patch.anchor=std::min(patch.anchor,point.weights[0]/255.f);
            for(int j=0;j<patch.joints;j++) {
                patch.share[j]=std::max(patch.share[j],point.weights[j]/255.f);
                for(int i=0;i<j;i++) patch.overlap[i][j]=std::max(patch.overlap[i][j],point.weights[i]*point.weights[j]/sq(255.f));
            }
            patch.radius=std::max(patch.radius,length(restPoint(point)-patch.center));
            patch.stretch=std::max(patch.stretch,length(Vec{float(shape[1]),float(shape[2]),float(shape[3])})*.0002f);
            patch.swell=std::max(patch.swell,std::abs(shape[0]*.0002f)*normal);
            patch.puff=std::max(patch.puff,.009f*normal);
        }
        out.patches.push_back(patch);
    };
    for(int first=0,last=0;first<int(out.points.size());first=last) {
        while(last<int(out.points.size())&&joints(out.points[last])==joints(out.points[first])) last++;
        split(split,first,last);
    }
    return out;
}
const PatchedSurface patchedSurfaces[]={patchSurface(0),patchSurface(1)};
struct SkinBound {
    const SkinTransform *palette;
    std::array<SkinJoint,skinCount> joints;
    std::array<float,skinCount> size;
    std::array<uint8_t,4> current{};
    float bend[4][4],closest=1;
    bool opposed=false;
    explicit SkinBound(const SkinTransform (&transforms)[skinCount]):palette(transforms) {
        for(int bone=0;bone<skinCount;bone++) {
            const auto &part=transforms[bone];
            float norm=length2(part.spin)+sq(part.scalar);
            auto rotate=[&](Vec value) {return value+cross(part.spin,value*part.scalar+cross(part.spin,value))*(2/norm);};
            joints[bone]={{rotate(right),rotate(up),rotate(front)},(part.dual*part.scalar-part.spin*part.offset+cross(part.spin,part.dual))*(2/norm)};
            size[bone]=std::sqrt(norm);
        }
    }
    void relate(const SupportPatch &patch) {
        float align[4][4];
        current=patch.bones;
        closest=1;
        opposed=false;
        for(int j=1;j<patch.joints;j++) for(int i=0;i<j;i++) {
            const auto &a=palette[patch.bones[i]],&b=palette[patch.bones[j]];
            align[i][j]=(dot(a.spin,b.spin)+a.scalar*b.scalar)/(size[patch.bones[i]]*size[patch.bones[j]]);
            opposed|=i?align[i][j]*align[0][i]*align[0][j]<=0:align[i][j]==0;
            closest=std::min(closest,std::abs(align[i][j]));
            bend[i][j]=std::sqrt(std::max(0.f,1-sq(align[i][j])))+.001f;
        }
        opposed|=closest<.001f;
    }
    float lowest(const SupportPatch &patch,float amount,float tension,float expansion) {
        if(patch.bones!=current) relate(patch);
        if(opposed) return -std::numeric_limits<float>::max();
        float grown=patch.stretch*amount+patch.swell*tension+patch.puff*expansion+.0005f,radius=patch.radius+grown;
        Vec at[4];
        float low[4];
        for(int i=0;i<patch.joints;i++) {
            const auto &joint=joints[patch.bones[i]];
            at[i]=joint.place(patch.center);
            low[i]=at[i].y-std::abs(joint.rotation.x.y)*patch.half.x-std::abs(joint.rotation.y.y)*patch.half.y-std::abs(joint.rotation.z.y)*patch.half.z;
        }
        const bool whole=patch.anchor*closest>.106f;
        const float gain=whole?1.001f/closest:std::numeric_limits<float>::max();
        float lowest=low[0],least=low[0],sag=0;
        for(int j=1;j<patch.joints;j++) {
            lowest-=std::min(1.f,patch.share[j]*gain)*std::max(0.f,low[0]-low[j]);
            least=std::min(least,low[j]);
            for(int i=0;i<j;i++)
                sag+=std::min(.5f,patch.overlap[i][j]*gain)*bend[i][j]*(length(at[i]-at[j])+2*bend[i][j]*radius);
        }
        return std::max(lowest,least)-grown-sag;
    }
};
}
float supportHeight(const Rig &rig,const Fighter &fighter,const Pose &pose,bool trunkOnly) {
    Palette palette=deform(rig,pose);
    SkinTransform transforms[skinCount];
    for(int bone=0;bone<skinCount;bone++) transforms[bone]=dualQuaternion(palette[bone]);
    ArmShape arms[]={armShape(fighter,pose,0),armShape(fighter,pose,1)};
    float lowest=pose.at[Root].y,amount=0,tension=0;
    for(const auto &arm:arms) {
        amount=std::max({amount,std::abs(arm.bend),std::abs(arm.reach),std::abs(arm.grip)});
        tension=std::max(tension,std::abs(arm.tension));
    }
    const auto &surface=patchedSurfaces[fighter.id];
    SkinBound bound(transforms);
    auto measure=[&](const SupportPatch &patch) {
        for(int i=patch.first;i<patch.last;i++) {
            const auto &point=surface.points[i];
            lowest=std::min(lowest,floorPoint(point,transforms,pose.expansion,arms[point.position[0]<=0]));
        }
    };
    std::vector<float> floors(surface.patches.size(),std::numeric_limits<float>::max());
    size_t first=0;
    for(size_t i=0;i<floors.size();i++) {
        const auto &patch=surface.patches[i];
        if(trunkOnly&&!trunkBone(patch.bones[0])) break;
        floors[i]=bound.lowest(patch,amount,tension,std::abs(pose.expansion));
        if(floors[i]<floors[first]) first=i;
    }
    measure(surface.patches[first]);
    floors[first]=std::numeric_limits<float>::max();
    for(size_t i=0;i<floors.size();i++) if(floors[i]<lowest) measure(surface.patches[i]);
    return lowest;
}

static float axialAngle(Basis from,Basis to,Vec axis) {
    Vec reference=unit(cross(axis,std::abs(axis.y)<.8f?up:front));
    Vec turned=to*(from.inverse()*reference);
    return math::atan2(dot(axis,cross(reference,turned)),dot(reference,turned));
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
