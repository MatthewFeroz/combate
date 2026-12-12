#include "Contact.hpp"

namespace fl {
namespace {
struct SurfaceSweep {
    ContactHull origin,travel;
    int count=64;
    float radius=0;
    SurfaceSweep(Capsule start,Capsule end):count(2),radius(start.radius) {
        origin[0]=start.from;origin[1]=start.to;
        travel[0]=end.from-start.from;travel[1]=end.to-start.to;
    }
    SurfaceSweep(const Pose &from,const Pose &to,int joint,const ContactHull *hull) {
        if(!hull) {count=2;radius=.043f;}
        for(int index=0;index<count;index++) {
            auto position=[&](const Pose &pose) {
                return hull?pose.at[joint]+pose.rotation[joint]*(*hull)[index]:pose.at[joint+index];
            };
            origin[index]=position(from);
            travel[index]=position(to)-origin[index];
        }
    }
    Vec support(Vec axis,float time) const {
        float best=-1.e9f;
        Vec point;
        for(int index=0;index<count;index++) {
            Vec candidate=origin[index]+travel[index]*time;
            float score=dot(candidate,axis);
            if(score>best) {best=score;point=candidate;}
        }
        return point+axis*radius;
    }
};

struct Simplex {
    Vec points[4];
    int size=0;
    Vec line(Vec edge) {
        Vec toward=-points[0];
        if(dot(edge,toward)<=0) {size=1;return toward;}
        size=2;
        return toward-edge*sat(dot(edge,toward)/std::max(1.e-14f,length2(edge)));
    }
    Vec triangle() {
        Vec toward=-points[0],first=points[1]-points[0],second=points[2]-points[0];
        Vec normal=cross(first,second);
        if(dot(cross(normal,second),toward)>0) {
            if(dot(second,toward)>0) {points[1]=points[2];return line(second);}
            return line(first);
        }
        if(dot(cross(first,normal),toward)>0) return line(first);
        size=3;
        if(dot(normal,toward)<0) {std::swap(points[1],points[2]);normal=-normal;}
        return normal;
    }
    Vec insert(Vec point) {
        for(int index=size;index>0;index--) points[index]=points[index-1];
        points[0]=point;
        if(++size==1) return -point;
        if(size==2) return line(points[1]-point);
        if(size==3) return triangle();
        for(int face=0;face<3;face++) {
            Vec first=points[1+face],second=points[1+(face+1)%3],opposite=points[1+(face+2)%3];
            Vec normal=cross(first-point,second-point);
            if(dot(normal,opposite-point)>0) normal=-normal;
            if(dot(normal,-point)>0) {points[1]=first;points[2]=second;return triangle();}
        }
        return {};
    }
};

bool overlaps(const SurfaceSweep &first,const SurfaceSweep &second,float until,Vec axis,Vec &contact) {
    Simplex simplex;
    for(int iteration=0;iteration<24;iteration++) {
        if(length2(axis)<1.e-18f) return true;
        axis=axis/length(axis);
        Vec start=first.support(axis,0),opposing=second.support(-axis,0);
        Vec final=first.support(axis,until),other=second.support(-axis,until);
        if(dot(final-other,axis)>dot(start-opposing,axis)) {start=final;opposing=other;}
        Vec support=start-opposing+axis*.0015f;
        if(dot(support,axis)<0) {contact=(start+opposing)*.5f;return false;}
        axis=simplex.insert(support);
    }
    return false;
}
Contact earliest(const SurfaceSweep &source,const SurfaceSweep &target,Vec axis) {
    Vec contact=target.support(-axis,0);
    if(!overlaps(source,target,1,axis,contact)) return {};
    float low=0,high=1;
    for(int pass=0;pass<7;pass++) {
        float middle=(low+high)*.5f;
        if(overlaps(source,target,middle,axis,contact)) high=middle;
        else low=middle;
    }
    return {contact,high};
}
}

Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final) {
    const Pose &after=fighter.pose;
    int limb=fighter.move==Lead?fighter.leadSide():sideStride-fighter.leadSide();
    int arm=zone>=8?sideStride:0;
    SurfaceSweep target=zone==0?SurfaceSweep(from,to,Head,&opponent.face):
        zone>=6&&zone%2?SurfaceSweep(from,to,Wrist+arm,&opponent.fists[arm?1:0]):SurfaceSweep(initial,final);
    Vec axis=unit((final.from+final.to)*.5f-tip(fighter,after),fighter.forward);
    if(isPunch(fighter.move)) return earliest({before,after,Wrist+limb,&rig.fists[limb?1:0]},target,axis);
    Contact leg=earliest({strikingLeg(fighter,before),strikingLeg(fighter,after)},target,axis);
    if(fighter.move==ShortKnee) return leg;
    Contact shoe=earliest({before,after,Ankle+limb,&rig.shoes[limb?1:0]},target,axis);
    shoe.shoe=true;
    return fighter.move==Push||shoe.fraction<leg.fraction?shoe:leg;
}
}
