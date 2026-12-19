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
            {{31.4f,-36.5f,71.1f},12,13},{{43.1f,-45.2f,52.6f},12,9},{{42.7f,-56,34},12,5},{{36.7f,-68.3f,16.3f},12,1},
            {{8.5f,-62.9f,83.4f},12,13},{{12.6f,-73.4f,67.1f},12,9},{{16.3f,-83.7f,45.8f},12,5},{{16,-85.7f,23.7f},12,1},
            {{19.1f,-56.4f,76.9f},10,13},{{27.1f,-63.9f,59.7f},10,9},{{31.5f,-71.9f,40},10,5},{{30.6f,-76.6f,19.4f},10,1},
            {{33.9f,-50,9.7f},12,0},{{25.4f,-40.2f,0},11,0},{{30.7f,-79.9f,18.9f},9,0}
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
            {{-34.4f,-40.2f,78.3f},13,13},{{-48.5f,-50.7f,57.7f},13,9},{{-47.8f,-62.7f,37.2f},13,5},{{-41,-74.1f,17.4f},13,1},
            {{-9.9f,-66.2f,91.5f},13,13},{{-16.1f,-79.7f,72.4f},13,9},{{-22.7f,-90.7f,49.8f},13,5},{{-22,-93.1f,24.8f},13,1},
            {{-21,-61.1f,83.2f},11,13},{{-32,-68.3f,64.6f},11,9},{{-33.7f,-78.8f,44.5f},11,5},{{-36.4f,-80,18.9f},11,1},
            {{-38.1f,-54.9f,9.7f},13,0},{{-28.8f,-43.9f,0},12,0},{{-33.6f,-86.6f,19.2f},10,0}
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
