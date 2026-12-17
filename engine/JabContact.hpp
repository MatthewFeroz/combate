#pragma once
#include "Contact.hpp"
#include "Motion.hpp"

namespace fl::jab {
constexpr float mm=.001f;

struct Sphere {
    Vec center;
    float radius=0;
    int part=-1;
};
struct Measurements {
    Vec hipCenter;
    Vec spine[8];
    Vec collar;
    float clavicle,arm;
    Sphere fist[15],head[14];
};
constexpr Measurements roster[]={
    {
        {0,-12.75f,.91f},
        {{0,33.94f,-.30f},{0,59.64f,13.77f},{0,68.88f,6.85f},{0,95.50f,-6.38f},
         {0,113.71f,-24.91f},{0,160.35f,-24.67f},{0,51.98f,11.36f},{0,53.94f,10.86f}},
        {13.20f,103.45f,-31.16f},174.74f,525.15f,
        {
            {{34,-40,68},12,13},{{49,-42,50},12,9},{{53,-49,30},12,5},{{52,-59,10},12,1},
            {{18,-73,73},12,13},{{26,-79,56},12,9},{{34,-84,34},12,5},{{36,-82,12},12,1},
            {{27,-63,69},10,13},{{38,-65,52},10,9},{{46,-68,32},10,5},{{48,-69,11},10,1},
            {{45,-41,6},12,0},{{35,-32,-3},11,0},{{49,-72,10},9,0}
        },
        {
            {{0,84,2},84},{{0,125,2},72},{{0,91,52},53},{{0,48,36},57},{{0,10,57},53},{{0,-17,72},32},
            {{0,47,118},15},{{0,61,107},17},{{0,40,111},15},
            {{30,42,54},37},{{-30,42,54},37},{{35,84,50},42},{{-35,84,50},42}
        }
    },{
        {0,-.45f,3.70f},
        {{0,43.95f,.31f},{0,73.92f,17.07f},{0,78.77f,7.84f},{0,94.80f,-6.34f},
         {0,122.15f,-26.76f},{0,177.09f,-26.78f},{0,56.51f,12.35f},{0,58.43f,11.77f}},
        {-15.96f,113.23f,-35.50f},187.74f,576.16f,
        {
            {{-37,-44,75},13,13},{{-55,-47,55},13,9},{{-59,-55,33},13,5},{{-57,-64,11},13,1},
            {{-19,-77,81},13,13},{{-30,-85,61},13,9},{{-41,-90,38},13,5},{{-43,-88,13},13,1},
            {{-29,-68,75},11,13},{{-43,-69,57},11,9},{{-49,-75,36},11,5},{{-54,-71,11},11,1},
            {{-50,-45,6},13,0},{{-39,-35,-3},12,0},{{-53,-78,10},10,0}
        },
        {
            {{0,68,7},89},{{0,105,8},76},{{0,82,62},64},{{0,33,57},65},{{0,1,75},58},{{0,-25,85},41},
            {{0,28,127},18},{{0,44,112},23},{{0,21,119},19},
            {{43,21,74},42},{{-43,21,74},42},{{37,68,76},46},{{-37,68,76},46},{{0,-43,109},16}
        }
    }
};

inline Vec chest(const Pose& pose,const Measurements& body) {
    const auto& r=pose.rotation;
    const auto& b=body.spine;
    Vec hips=(pose.at[Hip]+pose.at[RHip])*.5f;
    Vec lower=r[Root]*(b[0]-body.hipCenter)+blendBasis(r[Root],r[Waist],.4f)*b[1]
        +blendBasis(r[Root],r[Waist],.8f)*b[2];
    return hips+(lower+r[Waist]*b[3]+blendBasis(r[Waist],r[Chest],.65f)*b[4])*mm;
}

inline Vec head(const Pose& pose,int id) {
    const auto& r=pose.rotation;
    const auto& b=roster[id].spine;
    Vec neck=r[Chest]*b[5]+r[Neck]*b[6]+blendBasis(r[Neck],r[Head],.33f)*b[7];
    return chest(pose,roster[id])+neck*mm;
}

struct Sample {
    Vec wrist,head;
    Basis handRotation,headRotation;
    bool extending;
};

inline Sample sample(const Pose& pose,const Pose& target,int id,int side,int targetId) {
    const auto& body=roster[id];
    Vec collar=chest(pose,body)+pose.rotation[Chest]*body.collar*mm;
    Vec shoulder=collar+unit(pose.at[Shoulder+side]-collar)*(body.clavicle*mm);
    Vec path=pose.at[Wrist+side]-shoulder;
    float span=(body.arm-.05f)*mm;
    bool extending=length2(path)>sq(span-jabExtensionBand);
    if(extending) path=limit(path,jabReach(length(path),span));
    return {shoulder+path,head(target,targetId),pose.rotation[Wrist+side],target.rotation[Head],extending};
}

inline Vec deflection(const Fighter& source,const Fighter& target) {
    Sample pose=sample(source.pose,target.pose,source.id,source.leadSide(),target.id);
    Vec correction{};
    float deepest=.000001f;
    for(const auto& finger:roster[source.id].fist) {
        Vec point=pose.wrist+pose.handRotation*(finger.center*mm);
        for(const auto& feature:roster[target.id].head) {
            if(!feature.radius) continue;
            Vec offset=point-pose.head-pose.headRotation*(feature.center*mm);
            if(dot(offset,source.forward)>=0) continue;
            float depth=(finger.radius+feature.radius)*mm-length(offset);
            if(depth>deepest) {
                deepest=depth;
                correction=unit(offset)*depth;
            }
        }
    }
    return correction;
}

inline float firstTouch(Vec offset,Vec travel,float radius) {
    float gap=length2(offset)-sq(radius);
    if(gap<=0) return 0;
    float approach=-dot(offset,travel);
    if(approach<=0) return 2;
    float discriminant=sq(approach)-length2(travel)*gap;
    if(discriminant<0) return 2;
    return gap/(approach+std::sqrt(discriminant));
}

inline Contact segment(int id,int targetId,const Sample& from,const Sample& to,const Sample& first,const Sample& last) {
    if(length2(from.wrist-from.head)>sq(.35f+length(to.wrist-from.wrist)+length(to.head-from.head))) return {};
    struct Feature { Vec start,end; float radius; };
    Feature face[std::size(roster[0].head)];
    int count=0;
    for(const auto& feature:roster[targetId].head) {
        if(!feature.radius) continue;
        Vec local=feature.center*mm;
        face[count++]={from.head+from.headRotation*local,to.head+to.headRotation*local,feature.radius};
    }
    Contact hit;
    for(const auto& finger:roster[id].fist) {
        Vec local=finger.center*mm;
        Vec start=from.wrist+from.handRotation*local;
        Vec end=to.wrist+to.handRotation*local;
        for(int i=0;i<count;i++) {
            auto [a,b,radius]=face[i];
            Vec offset=start-a,travel=(end-start)-(b-a);
            float fraction=firstTouch(offset,travel,(finger.radius+radius)*mm);
            if(fraction>1||fraction>=hit.fraction) continue;
            Vec normal=unit(offset+travel*fraction);
            Vec step=last.wrist+last.handRotation*local-(first.wrist+first.handRotation*local);
            hit={mix(a,b,fraction)+normal*(radius*mm),fraction,false,finger.part,-1,step,travel};
        }
    }
    return hit;
}

inline Contact sweep(const Fighter& source,const Pose& before,int targetId,const Pose& from,const Pose& to) {
    int side=source.leadSide(),id=source.id;
    Sample first=sample(before,from,id,side,targetId),last=sample(source.pose,to,id,side,targetId);
    if(!first.extending&&!last.extending) return segment(id,targetId,first,last,first,last);
    constexpr int steps=4;
    Sample prior=first;
    for(int part=1;part<=steps;part++) {
        Sample next=last;
        if(part<steps) {
            float time=float(part)/steps;
            Pose arm=source.pose,face=to;
            stopAt(arm,before,time);
            stopAt(face,from,time);
            next=sample(arm,face,id,side,targetId);
        }
        Contact hit=segment(id,targetId,prior,next,first,last);
        if(hit.fraction<=1) {
            hit.fraction=(part-1+hit.fraction)/steps;
            hit.relativeStep*=float(steps);
            return hit;
        }
        prior=next;
    }
    return {};
}
}
