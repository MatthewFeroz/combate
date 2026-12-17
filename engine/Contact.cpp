#include "Contact.hpp"
#include "Deform.hpp"
#include "JabContact.hpp"
#include "Motion.hpp"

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

struct LegProfile {
    Vec heel[24],arch[24],toes[24],ankle[24],shin[24],calf[24],knee[24];
};
#include "LegProfiles.inl"

struct FittedLeg {
    Vec hip,knee,ankle;
    Basis foot,shin,bend;
    int id;
    float sign;
    Vec point(Vec mm,bool lower) const {
        mm.x*=sign;
        Vec p=mm*.001f;
        return ankle+(lower?foot*bendToes(p,ballPivot(id),bend):shin*p);
    }
    FittedLeg(const Rig &rig,const Pose &pose,int build,int side):id(build),sign(side?-1.f:1.f) {
        int joint=Ankle+side;
        float flex=pose.forefoot[side/sideStride];
        foot=pose.rotation[joint];
        bend=pitch(-flex);
        hip=(pose.at[Hip]+pose.at[RHip])*.5f+pose.rotation[Root].x*((id?.1023f:.0906f)*sign);
        ankle=pose.at[joint];
        float gap=std::max(0.f,ankle.y-soleHeight(foot,rig,side!=0,flex));
        if(gap<.08f) {
            float bottom=0;
            auto support=[&](const auto &section) {
                for(Vec sample:section) bottom=std::max(bottom,ankle.y-point(sample,true).y);
            };
            support(profiles[id].heel);
            support(profiles[id].arch);
            support(profiles[id].toes);
            ankle.y=mix(bottom+forefootCompression(id,flex)+.0003f+gap,ankle.y,ramp(0,.08f,gap));
        }
        knee=jointIK(hip,ankle,pose.at[Knee+side]-hip,id?.477972f:.440665f,id?.436270f:.413160f);
        Vec vertical=unit(knee-ankle),forward=unit(cross(pose.rotation[Knee+side].x,vertical));
        shin={cross(vertical,forward),vertical,forward};
    }
};
struct SurfaceSweep {
    ContactHull origin,travel;
    int count=64;
    float radius=0,flare=0;
    SurfaceSweep(Capsule start,Capsule end,float widening=0):count(2),radius(start.radius),flare(widening) {
        origin[0]=start.from;origin[1]=start.to;
        travel[0]=end.from-start.from;travel[1]=end.to-start.to;
    }
    template<int N>
    SurfaceSweep(const FittedLeg &from,const FittedLeg &to,const Vec (&points)[N],bool foot):count(N) {
        for(int i=0;i<count;i++) {
            origin[i]=from.point(points[i],foot);
            travel[i]=to.point(points[i],foot)-origin[i];
        }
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
        if(count==2) {
            Vec first=origin[0]+travel[0]*time,second=origin[1]+travel[1]*time+axis*flare;
            return (dot(second,axis)>dot(first,axis)?second:first)+axis*radius;
        }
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
        axis=simplex.insert(support,opposing);
    }
    return false;
}
Vec nearestSurface(const SurfaceSweep &source,const SurfaceSweep &target,float time,Vec axis) {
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
Contact earliest(const SurfaceSweep &source,const SurfaceSweep &target,Vec axis) {
    if(source.count==2&&target.count==2) {
        Vec gap=source.origin[0]-target.origin[0];
        float bound=source.radius+source.flare+target.radius+target.flare+.0015f+length(source.origin[1]-source.origin[0])+length(target.origin[1]-target.origin[0]);
        bound+=std::max(length(source.travel[0]),length(source.travel[1]))+std::max(length(target.travel[0]),length(target.travel[1]));
        if(length2(gap)>sq(bound)) return {};
    }
    Vec contact=target.support(-axis,0);
    if(!overlaps(source,target,1,axis,contact)) return {};
    float low=0,high=1;
    for(int pass=0;pass<7;pass++) {
        float middle=(low+high)*.5f;
        if(overlaps(source,target,middle,axis,contact)) high=middle;
        else low=middle;
    }
    if(source.count==2) contact=nearestSurface(source,target,high,axis);
    return {contact,high};
}
}

Contact sweepLow(const Fighter &source,const Rig &rig,const Pose &before,
    const Fighter &target,const Rig &opponent,const Pose &from,int zone) {
    int rear=sideStride-source.leadSide(),side=zone>=4?sideStride:0;
    FittedLeg a(rig,before,source.id,rear),b(rig,source.pose,source.id,rear);
    FittedLeg c(opponent,from,target.id,side),d(opponent,target.pose,target.id,side);
    const auto &out=profiles[source.id],&in=profiles[target.id];
    SurfaceSweep ankle(a,b,out.ankle,false),shin(a,b,out.shin,false);
    SurfaceSweep heel(a,b,out.heel,true),arch(a,b,out.arch,true),toes(a,b,out.toes,true);
    Contact hit;
    auto sweep=[&](const SurfaceSweep &receiver) {
        for(auto *striker:{&ankle,&shin,&heel,&arch,&toes}) {
            Vec axis=unit(receiver.origin[0]-striker->origin[0],source.forward);
            Contact next=earliest(*striker,receiver,axis);
            if(next.fraction>=hit.fraction) continue;
            hit=next;
            hit.shoe=striker!=&ankle&&striker!=&shin;
            hit.point=nearestSurface(*striker,receiver,hit.fraction,axis);
        }
    };
    if(zone%2) {
        sweep({c,d,in.ankle,false});
        sweep({c,d,in.shin,false});
        sweep({c,d,in.calf,false});
        sweep({c,d,in.heel,true});
        sweep({c,d,in.arch,true});
        sweep({c,d,in.toes,true});
    } else {
        sweep({c,d,in.knee,false});
        sweep({{c.knee,c.hip,.057f},{d.knee,d.hip,.057f},.047f});
    }
    return hit;
}

Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    int targetId,const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final,bool covered) {
    if(fighter.move==Lead&&zone==0) return jab::sweep(fighter,before,targetId,from,to);
    const Pose &after=fighter.pose;
    int limb=leadHand(fighter.move)?fighter.leadSide():sideStride-fighter.leadSide();
    Vec axis=unit((final.from+final.to)*.5f-tip(fighter,after),fighter.forward);
    bool guardHand=zone==7||zone==9;
    HandShape start,end;
    if(guardHand) {
        start=handShape(opponent,from,zone==9);
        end=handShape(opponent,to,zone==9);
    }
    SurfaceSweep target=zone==0?SurfaceSweep(from,to,Head,&opponent.face):SurfaceSweep(initial,final);
    Contact hit;
    auto strike=[&](const SurfaceSweep &source,int part,bool shoe=false) {
        auto test=[&](const SurfaceSweep &receiver,int guard) {
            Contact next=earliest(source,receiver,axis);
            if(next.fraction>=hit.fraction) return;
            if(shoe&&fighter.move==Chop&&covered) next.point=nearestSurface(source,receiver,next.fraction,axis);
            hit={next.point,next.fraction,shoe,part,guard};
        };
        if(guardHand) {
            for(int finger=0;finger<int(start.size());finger++) test({start[finger],end[finger]},finger);
        } else test(target,-1);
    };
    if(isPunch(fighter.move)) {
        auto first=handShape(rig,before,limb!=0),last=handShape(rig,after,limb!=0);
        for(int part=0;part<int(first.size());part++) strike({first[part],last[part]},part);
    } else {
        if(fighter.move==ShortKnee&&zone>=6) {
            float scale=fighter.stats().height/1.8f;
            auto thigh=[&](const Pose &pose) {
                Vec knee=pose.at[Knee+limb];
                return Capsule{knee,mix(knee,pose.at[Hip+limb],.36f),.119f*scale};
            };
            strike({thigh(before),thigh(after),.018f*scale},-1);
        }
        if(fighter.move!=Push) strike({strikingLeg(fighter,before),strikingLeg(fighter,after)},-1);
        if(fighter.move!=ShortKnee) strike({before,after,Ankle+limb,&rig.shoes[limb?1:0]},-1,true);
    }
    return hit;
}
}
