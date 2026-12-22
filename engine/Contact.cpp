#include "Contact.hpp"
#include "Deform.hpp"

namespace fl {
Site faceSite(const Rig &rig,const Pose &pose,Vec point) {
    float scale=rig.faceScale();
    Vec contact=pose.rotation[Head].inverse()*(point-pose.at[Head]);
    Site site=contact.y<.05f*scale?Jaw:Crown;
    float nearest=1.f;
    for(int side:{0,1}) {
        Vec offset=(contact-rig.eye(side))/scale;
        float score=sq(offset.x/.020f)+sq(offset.y/.007f)+sq(offset.z/.022f);
        if(score<nearest) {nearest=score;site=side?RightEye:LeftEye;}
    }
    return site;
}
HandShape handShape(const Rig &rig,const Pose &pose,int hand) {
    auto fingers=articulate(rig,pose,hand);
    auto joint=[&](int part) {return fingers[part].place(rig.skeleton[wristIndex(hand)+1+part]);};
    Vec wrist=pose.at[Wrist+hand*sideStride];
    float scale=length(rig.handAxis(hand*sideStride))/.089467f;
    HandShape shape;
    constexpr int knuckles[]={1,5,9,13,18};
    constexpr float widths[][4]={{9,8,7,2.55f},{9,8.75f,7.5f,2.15f},{9.5f,9,7.75f,2.1f},{11,9,7.5f,2.25f},{18,11,10,1.35f}};
    for(int digit=0;digit<5;digit++) {
        int base=knuckles[digit];
        float mm=.001f*scale;
        Vec knuckle=joint(base);
        Vec root=digit==4?joint(17):wrist+(knuckle-joint(9))*.54f;
        shape[4*digit]={root,knuckle,(digit==0?.014f:.016f)*scale};
        for(int segment=0;segment<3;segment++) {
            Vec start=joint(base+segment),end=joint(base+segment+1);
            float radius=widths[digit][segment]*mm;
            if(segment==2) end-=unit(end-start)*(radius-widths[digit][3]*mm);
            shape[4*digit+segment+1]={start,end,radius};
        }
    }
    return shape;
}
std::array<Capsule,4> gripTargets(const Fighter &fighter,const Pose &pose) {
    float scale=fighter.stats().height/1.8f;
    return {{targets(fighter,pose)[1],
        {pose.at[Shoulder],pose.at[RShoulder],.082f*scale},
        {pose.at[Shoulder],pose.at[Elbow],.065f*scale},
        {pose.at[RShoulder],pose.at[RElbow],.065f*scale}}};
}

bool secureGrip(const Fight &fight,int index,Vec &point) {
    const auto &fighter=fight.player[index],&other=fight.player[1-index];
    const auto &rig=fight.rigs[fighter.id];
    Pose pose=fight.displayPose(index);
    Pose opponent=fight.displayPose(1-index);
    Vec base=other.pos+other.velocity*(4.f/ticksPerSecond);
    float leg=rig.span(Hip,Knee)+rig.span(Knee,Ankle);
    bool supported=false;
    for(int foot:{0,1}) {
        Vec reach=flat(base-pose.at[Ankle+foot*sideStride]);
        if(fighter.feet[foot].grounded()&&length2(reach)<=sq(leg*.78f)) supported=true;
    }
    if(!supported) return false;
    auto zones=gripTargets(other,opponent);
    Vec contactSum{};
    int samples=0;
    for(int side:{fighter.leadSide(),sideStride-fighter.leadSide()}) {
        Vec shoulder=pose.at[Shoulder+side],wrist=pose.at[Wrist+side];
        float span=rig.span(Shoulder+side,Elbow+side)+rig.span(Elbow+side,Wrist+side);
        if(length2(wrist-shoulder)>sq(span*.94f)) return false;
        auto hand=handShape(rig,pose,side!=0);
        float best=1.f;
        int contacts=0;
        bool lead=side==fighter.leadSide();
        for(int finger=0;finger<5;finger++) {
            bool touches=false;
            for(int segment:{0,1}) {
                const auto &part=hand[4*finger+segment];
                for(const auto &zone:zones) {
                    Vec axis=closest(part.to,zone.from,zone.to);
                    float gap=length(part.to-axis)-zone.radius-part.radius;
                    best=std::min(best,gap);
                    if(gap>0) continue;
                    touches=true;
                    if(!lead) continue;
                    Vec normal=unit(part.to-axis,-fighter.forward);
                    contactSum+=mix(axis+normal*zone.radius,part.to-normal*part.radius,.5f);
                    samples++;
                }
            }
            if(touches) contacts++;
        }
        if(lead?contacts<2:best>length(rig.handAxis(side))*.5f) return false;
    }
    point=contactSum/float(samples);
    return true;
}
namespace {
struct CapsuleSweep {
    static constexpr bool isCapsule = true;
    Vec origin0,origin1,travel0,travel1;
    float radius=0,flare=0;
    float segLen=0,maxTravel=0;
    CapsuleSweep()=default;
    CapsuleSweep(Capsule start,Capsule end,float widening=0)
        : origin0(start.from),origin1(start.to),
          travel0(end.from-start.from),travel1(end.to-start.to),
          radius(start.radius),flare(widening),
          segLen(length(start.to-start.from)),
          maxTravel(std::max(length(travel0),length(travel1))) {}
    Vec support(Vec axis,float time) const {
        Vec first=origin0+travel0*time,second=origin1+travel1*time+axis*flare;
        return (dot(second,axis)>dot(first,axis)?second:first)+axis*radius;
    }
};

struct HullSweep {
    static constexpr bool isCapsule = false;
    ContactHull origin,travel;
    static constexpr int count=64;
    float radius=0;
    Vec boundCenter;
    float boundRadius=0;
    HullSweep(const Pose &from,const Pose &to,int joint,const ContactHull &hull) {
        Vec sum{};
        const Vec fromAt=from.at[joint],toAt=to.at[joint];
        const Basis &fromRot=from.rotation[joint],&toRot=to.rotation[joint];
        for(int index=0;index<count;index++) {
            Vec a=fromAt+fromRot*hull[index];
            Vec b=toAt+toRot*hull[index];
            origin[index]=a;
            travel[index]=b-a;
            sum+=a+b;
        }
        boundCenter=sum*(1.f/(2*count));
        float maxR2=0;
        for(int index=0;index<count;index++) {
            Vec a=origin[index],b=a+travel[index];
            maxR2=std::max(maxR2,std::max(length2(a-boundCenter),length2(b-boundCenter)));
        }
        boundRadius=std::sqrt(maxR2);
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
    Vec witness[4];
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
            if(dot(second,toward)>0) {points[1]=points[2];witness[1]=witness[2];return line(second);}
            return line(first);
        }
        if(dot(cross(first,normal),toward)>0) return line(first);
        size=3;
        if(dot(normal,toward)<0) {std::swap(points[1],points[2]);std::swap(witness[1],witness[2]);normal=-normal;}
        return normal;
    }
    Vec insert(Vec point,Vec onTarget) {
        for(int index=size;index>0;index--) {points[index]=points[index-1];witness[index]=witness[index-1];}
        points[0]=point;witness[0]=onTarget;
        if(++size==1) return -point;
        if(size==2) return line(points[1]-point);
        if(size==3) return triangle();
        for(int face=0;face<3;face++) {
            Vec first=points[1+face],second=points[1+(face+1)%3],opposite=points[1+(face+2)%3];
            Vec normal=cross(first-point,second-point);
            if(dot(normal,opposite-point)>0) normal=-normal;
            if(dot(normal,-point)>0) {
                Vec prior=witness[1+face];
                witness[2]=witness[1+(face+1)%3];witness[1]=prior;
                points[1]=first;points[2]=second;return triangle();
            }
        }
        return {};
    }
};

template<class A,class B>
bool overlaps(const A &first,const B &second,float until,Vec axis,Vec &contact) {
    Simplex simplex;
    for(int iteration=0;iteration<24;iteration++) {
        if(length2(axis)<1.e-18f) return true;
        axis=axis/length(axis);
        Vec start=first.support(axis,0),opposing=second.support(-axis,0);
        Vec final=first.support(axis,until),other=second.support(-axis,until);
        if(dot(final-other,axis)>dot(start-opposing,axis)) {start=final;opposing=other;}
        Vec support=start-opposing+axis*.0015f;
        if(dot(support,axis)<0) {contact=(start+opposing)*.5f;return false;}
        axis=simplex.insert(support,opposing);
    }
    return false;
}
template<class A,class B>
Vec nearestSurface(const A &source,const B &target,float time,Vec axis) {
    Simplex simplex;
    Vec contact,nearest;
    float distance=1.e9f;
    for(int iteration=0;iteration<24;iteration++) {
        axis=unit(axis);
        Vec onTarget=target.support(-axis,time);
        Vec point=source.support(axis,time)-axis*source.radius-onTarget;
        if(simplex.size&&dot(point-nearest,axis)<.000001f) break;
        int added=simplex.size;
        simplex.points[added]=point;
        simplex.witness[added]=onTarget;
        float prior=distance;
        int edge=-1,face=-1;
        auto consider=[&](Vec candidate,Vec witness,int second,int third) {
            float gap=length2(candidate);
            if(gap>=distance) return;
            nearest=candidate;contact=witness;distance=gap;
            edge=second;face=third;
        };
        consider(point,onTarget,-1,-1);
        for(int second=0;second<added;second++) {
            Vec first=simplex.points[second]-point;
            float along=sat(-dot(point,first)/std::max(1.e-14f,length2(first)));
            consider(point+first*along,mix(onTarget,simplex.witness[second],along),second,-1);
            for(int third=second+1;third<added;third++) {
                Vec other=simplex.points[third]-point,normal=cross(first,other);
                float area=length2(normal);
                if(area<1.e-18f) continue;
                float left=dot(cross(-point,other),normal)/area;
                float right=dot(cross(first,-point),normal)/area;
                if(left<0||right<0||left+right>1) continue;
                Vec witness=onTarget*(1-left-right)+simplex.witness[second]*left+simplex.witness[third]*right;
                consider(point+first*left+other*right,witness,second,third);
            }
        }
        if(distance>=prior||distance<1.e-16f) break;
        simplex.size=0;
        for(int index:{edge,face,added}) if(index>=0) {
            simplex.points[simplex.size]=simplex.points[index];
            simplex.witness[simplex.size++]=simplex.witness[index];
        }
        axis=-nearest;
    }
    return contact;
}
template<class A,class B>
bool separated(const A &source,const B &target) {
    if constexpr (A::isCapsule && B::isCapsule) {
        Vec gap=source.origin0-target.origin0;
        float bound=source.radius+source.flare+target.radius+target.flare+.0015f+source.segLen+target.segLen+source.maxTravel+target.maxTravel;
        return length2(gap)>sq(bound);
    } else if constexpr (A::isCapsule && !B::isCapsule) {
        Vec gap=source.origin0-target.boundCenter;
        float bound=source.radius+source.flare+target.radius+target.boundRadius+.002f+source.segLen+source.maxTravel;
        return length2(gap)>sq(bound);
    } else if constexpr (!A::isCapsule && B::isCapsule) {
        Vec gap=source.boundCenter-target.origin0;
        float bound=source.radius+source.boundRadius+target.radius+target.flare+.002f+target.segLen+target.maxTravel;
        return length2(gap)>sq(bound);
    } else {
        Vec gap=source.boundCenter-target.boundCenter;
        float bound=source.radius+source.boundRadius+target.radius+target.boundRadius+.002f;
        return length2(gap)>sq(bound);
    }
}
template<class A,class B>
Contact earliest(const A &source,const B &target,Vec axis) {
    if(separated(source,target)) return {};
    Vec contact{};
    if(!overlaps(source,target,1,axis,contact)) return {};
    float low=0,high=1;
    bool missed=false;
    for(int pass=0;pass<7;pass++) {
        float middle=(low+high)*.5f;
        if(overlaps(source,target,middle,axis,contact)) high=middle;
        else {low=middle;missed=true;}
    }
    if constexpr (A::isCapsule) contact=nearestSurface(source,target,high,axis);
    else if(!missed) contact=target.support(-axis,0);
    return {contact,high};
}
struct HandBounds {
    Vec center;
    float radius=0;
};
HandBounds boundSweeps(const std::array<CapsuleSweep,20> &sweeps) {
    Vec sum{};
    for(const auto &s:sweeps) sum+=s.origin0+s.origin1+s.travel0*.5f+s.travel1*.5f;
    Vec center=sum*(1.f/40.f);
    float maxR=0;
    for(const auto &s:sweeps) {
        Vec e0=s.origin0+s.travel0,e1=s.origin1+s.travel1;
        float d=std::sqrt(std::max({length2(s.origin0-center),length2(s.origin1-center),length2(e0-center),length2(e1-center)}));
        maxR=std::max(maxR,d+s.radius+s.flare);
    }
    return {center,maxR};
}
}

Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final,bool covered,
    const HandShape *strikerBefore,const HandShape *strikerAfter) {
    const Pose &after=fighter.pose;
    int limb=leadHand(fighter.move)?fighter.leadSide():sideStride-fighter.leadSide();
    Vec axis=unit((final.from+final.to)*.5f-tip(fighter,after),fighter.forward);
    bool guardHand=zone==7||zone==9;
    std::array<CapsuleSweep,20> guardSweeps;
    HandBounds guardBound{};
    if(guardHand) {
        HandShape start=handShape(opponent,from,zone==9);
        HandShape end=handShape(opponent,to,zone==9);
        for(int finger=0;finger<20;finger++) guardSweeps[finger]=CapsuleSweep(start[finger],end[finger]);
        guardBound=boundSweeps(guardSweeps);
    }
    Contact hit;
    auto testAgainst=[&](const auto &source,const auto &receiver,int part,int guard,bool shoe) {
        Contact next=earliest(source,receiver,axis);
        if(next.fraction>=hit.fraction) return;
        if(shoe&&fighter.move==Chop&&covered) next.point=nearestSurface(source,receiver,next.fraction,axis);
        hit={next.point,next.fraction,shoe,part,guard};
    };
    if(guardHand) {
        auto strike=[&](const auto &source,int part,bool shoe=false) {
            for(int finger=0;finger<20;finger++) testAgainst(source,guardSweeps[finger],part,finger,shoe);
        };
        if(isPunch(fighter.move)) {
            HandShape localFirst,localLast;
            const HandShape &first=strikerBefore?*strikerBefore:(localFirst=handShape(rig,before,limb!=0));
            const HandShape &last=strikerAfter?*strikerAfter:(localLast=handShape(rig,after,limb!=0));
            std::array<CapsuleSweep,20> punchSweeps;
            for(int part=0;part<20;part++) punchSweeps[part]=CapsuleSweep(first[part],last[part]);
            HandBounds punchBound=boundSweeps(punchSweeps);
            if(length2(punchBound.center-guardBound.center)>sq(punchBound.radius+guardBound.radius+.002f)) return hit;
            for(int part=0;part<20;part++) {
                const auto &s=punchSweeps[part];
                float b=s.radius+s.flare+guardBound.radius+.002f+s.segLen+s.maxTravel;
                if(length2(s.origin0-guardBound.center)>sq(b)) continue;
                strike(s,part);
            }
        } else {
            if(fighter.move==ShortKnee&&zone>=6) {
                float scale=fighter.stats().height/1.8f;
                auto thigh=[&](const Pose &pose) {
                    Vec knee=pose.at[Knee+limb];
                    return Capsule{knee,mix(knee,pose.at[Hip+limb],.36f),.119f*scale};
                };
                strike(CapsuleSweep(thigh(before),thigh(after),.018f*scale),-1);
            }
            if(fighter.move!=Push) strike(CapsuleSweep(strikingLeg(fighter,before),strikingLeg(fighter,after)),-1);
            if(fighter.move!=ShortKnee) {
                HullSweep shoeSweep(before,after,Ankle+limb,rig.shoes[limb?1:0]);
                if(length2(shoeSweep.boundCenter-guardBound.center)<=sq(shoeSweep.boundRadius+guardBound.radius+.002f))
                    strike(shoeSweep,-1,true);
            }
        }
    } else if(zone==0) {
        HullSweep target(from,to,Head,opponent.face);
        auto strike=[&](const auto &source,int part,bool shoe=false) { testAgainst(source,target,part,-1,shoe); };
        if(isPunch(fighter.move)) {
            HandShape localFirst,localLast;
            const HandShape &first=strikerBefore?*strikerBefore:(localFirst=handShape(rig,before,limb!=0));
            const HandShape &last=strikerAfter?*strikerAfter:(localLast=handShape(rig,after,limb!=0));
            for(int part=0;part<20;part++) strike(CapsuleSweep(first[part],last[part]),part);
        } else {
            if(fighter.move!=Push) strike(CapsuleSweep(strikingLeg(fighter,before),strikingLeg(fighter,after)),-1);
            if(fighter.move!=ShortKnee) strike(HullSweep(before,after,Ankle+limb,rig.shoes[limb?1:0]),-1,true);
        }
    } else {
        CapsuleSweep target(initial,final);
        auto strike=[&](const auto &source,int part,bool shoe=false) { testAgainst(source,target,part,-1,shoe); };
        if(isPunch(fighter.move)) {
            HandShape localFirst,localLast;
            const HandShape &first=strikerBefore?*strikerBefore:(localFirst=handShape(rig,before,limb!=0));
            const HandShape &last=strikerAfter?*strikerAfter:(localLast=handShape(rig,after,limb!=0));
            for(int part=0;part<20;part++) strike(CapsuleSweep(first[part],last[part]),part);
        } else {
            if(fighter.move==ShortKnee&&zone>=6) {
                float scale=fighter.stats().height/1.8f;
                auto thigh=[&](const Pose &pose) {
                    Vec knee=pose.at[Knee+limb];
                    return Capsule{knee,mix(knee,pose.at[Hip+limb],.36f),.119f*scale};
                };
                strike(CapsuleSweep(thigh(before),thigh(after),.018f*scale),-1);
            }
            if(fighter.move!=Push) strike(CapsuleSweep(strikingLeg(fighter,before),strikingLeg(fighter,after)),-1);
            if(fighter.move!=ShortKnee) strike(HullSweep(before,after,Ankle+limb,rig.shoes[limb?1:0]),-1,true);
        }
    }
    return hit;
}
}
