#include "Contact.hpp"
#include "Deform.hpp"
#include "JabContact.hpp"
#include "Fitted.hpp"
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

std::array<Capsule,4> gripClothing(const Fighter &fighter,const Pose &pose) {
    auto zones=gripTargets(fighter,pose);
    zones[0].radius+=fighter.judoka()?.039f:.018f;
    zones[1].radius+=.027f;
    for(int arm:{2,3}) zones[arm].radius+=fighter.judoka()?.028f:.006f;
    return zones;
}

GripContact fingerContact(const HandShape &shape,const std::array<Capsule,4> &zones,Vec fallback) {
    GripContact result;
    float first=10.f;
    for(int digit=0;digit<5;digit++) {
        float nearest=10.f;
        for(int segment=0;segment<4;segment++) {
            const Capsule &pad=shape[4*digit+segment];
            for(const auto &zone:zones) {
                auto [s,t]=closestFractions(pad.from,pad.to,zone.from,zone.to);
                Vec point=mix(pad.from,pad.to,s),axis=mix(zone.from,zone.to,t);
                float gap=length(point-axis)-zone.radius-pad.radius;
                if(segment>0) nearest=std::min(nearest,gap);
                if(gap<result.gap) {
                    result.normal=unit(point-axis,fallback);
                    result.point=axis+result.normal*zone.radius;
                    result.gap=gap;
                }
            }
        }
        result.second=std::min(result.second,std::max(first,nearest));
        first=std::min(first,nearest);
        result.digits+=nearest<=.002f;
    }
    return result;
}

bool secureGrip(const Fight &fight,int index,Vec &point,bool &unsupported) {
    const auto &fighter=fight.player[index],&other=fight.player[1-index];
    const auto &rig=fight.rigs[fighter.id];
    Pose pose=fight.displayPose(index);
    Vec base=other.pos+other.velocity*(4.f/ticksPerSecond);
    float leg=rig.span(Hip,Knee)+rig.span(Knee,Ankle);
    bool supported=false;
    for(int foot:{0,1}) {
        Vec reach=flat(base-pose.at[Ankle+foot*sideStride]);
        if(fighter.feet[foot].grounded()&&length2(reach)<=sq(leg*.78f)) supported=true;
    }
    unsupported=false;
    auto zones=gripClothing(other,fight.displayPose(1-index));
    Vec contactSum{};
    int samples=0;
    for(int side:{fighter.leadSide(),sideStride-fighter.leadSide()}) {
        Vec shoulder=pose.at[Shoulder+side],wrist=pose.at[Wrist+side];
        float span=rig.span(Shoulder+side,Elbow+side)+rig.span(Elbow+side,Wrist+side);
        float reach=length(wrist-shoulder)/span;
        if(reach>.992f) return false;
        auto hand=handShape(rig,pose,side!=0);
        auto contact=fingerContact(hand,zones,-fighter.forward);
        if(contact.gap>length(rig.handAxis(side))*.5f) return false;
        if(contact.digits>=2&&reach<.975f) {
            contactSum+=contact.point;
            samples++;
        }
    }
    if(!samples) return false;
    if(!supported) {
        unsupported=true;
        return false;
    }
    point=contactSum/float(samples);
    return true;
}
namespace {

struct LegProfile {
    Vec heel[24],arch[24],toes[24],ankle[24],shin[24],calf[24],knee[24];
};
struct KneeProfile {Vec lower[48],upper[48],joint[48],thigh[48];};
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
struct KneeSurface {
    Vec joint;
    Basis thigh,calf;
    float sign;
    KneeSurface(const FittedLeg &leg,const Rig &rig,const Pose &pose,int side):joint(leg.knee),sign(leg.sign) {
        auto fit=[&](int bone,Vec along) {
            Basis turn=pose.rotation[bone+side];
            return align(turn*(rig.bind[bone+side+1]-rig.bind[bone+side]),along)*turn;
        };
        thigh=fit(Hip,leg.knee-leg.hip);
        calf=fit(Knee,leg.ankle-leg.knee);
    }
    Vec point(Vec mm) const {
        mm.x*=sign;
        Vec p=mm*.001f;
        return joint+mix(calf*p,thigh*p,ramp(-.068f,.074f,p.y));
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
    template<int N>
    SurfaceSweep(const KneeSurface &from,const KneeSurface &to,const Vec (&samples)[N],float padding=.001f)
        :count(N),radius(padding) {
        static_assert(N<=std::tuple_size_v<ContactHull>);
        for(int i=0;i<N;i++) {
            origin[i]=from.point(samples[i]);
            travel[i]=to.point(samples[i])-origin[i];
        }
    }
    template<int N,int M>
    SurfaceSweep(const FittedLeg &from,const FittedLeg &to,const Vec (&lower)[N],const Vec (&upper)[M])
        :SurfaceSweep(from,to,lower,false) {
        static_assert(N+M<=std::tuple_size_v<ContactHull>);
        for(int i=0;i<M;i++) {
            origin[count]=from.point(upper[i],false);
            travel[count]=to.point(upper[i],false)-origin[count];
            count++;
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

float sasaeGap(const Fight &fight) {
    const Tie &tie=fight.tie;
    const auto &owner=fight.player[tie.owner],&other=fight.player[1-tie.owner];
    FittedLeg foot(fight.rigs[owner.id],owner.pose,owner.id,sideStride-owner.leadSide());
    FittedLeg leg(fight.rigs[other.id],other.pose,other.id,owner.leadSide());
    const auto &profile=profiles[other.id];
    SurfaceSweep shin(leg,leg,profile.ankle,profile.shin);
    shin.radius=other.judoka()?.042f:.004f;
    constexpr float span=.10f;
    FittedLeg from=foot,to=foot;
    from.ankle-=tie.direction*span;
    to.ankle+=tie.direction*span;
    float fraction=2;
    const auto &sole=profiles[owner.id];
    for(auto &part:{&sole.heel,&sole.arch,&sole.toes}) {
        SurfaceSweep sweep(from,to,*part,true);
        fraction=std::min(fraction,earliest(sweep,shin,tie.direction).fraction);
    }
    return (2*fraction-1)*span;
}

Contact sweepClash(const Fight &fight,const Pose (&prior)[2]) {
    const auto &left=fight.player[0],&rightSide=fight.player[1];
    auto trailing=[](const Fighter &f){return f.connected||f.phase()==Return;};
    if(trailing(left)||trailing(rightSide)) {
        const Fighter &stopped=trailing(left)?left:rightSide;
        const Fighter &swing=trailing(left)?rightSide:left;
        if(trailing(swing)||stopped.move!=Push||(swing.move!=Round&&swing.move!=Chop)) return {};
        if(stopped.pose.at[Ankle+sideStride-stopped.leadSide()].y<.21f) return {};
    }
    bool arms=isPunch(left.move)&&isPunch(rightSide.move);
    auto swinging=[](Move m){return m==Chop||m==Round||m==Push;};
    if(!arms&&!(swinging(left.move)&&swinging(rightSide.move))) return {};
    bool straight=left.move==Push||rightSide.move==Push;
    for(auto &who:fight.player) if(who.stateAge<who.start(who.move)*(arms?.21f:straight?.20f:.38f)) return {};
    const Rig &a=fight.rigs[left.id],&b=fight.rigs[rightSide.id];
    auto limb=[&](const Fighter &f){return leadHand(f.move)?f.leadSide():sideStride-f.leadSide();};
    int s=limb(left),t=limb(rightSide);
    constexpr float thighSpan=.62f;
    Vec axis=unit(rightSide.pos-left.pos);
    Contact first;
    auto test=[&](const SurfaceSweep &one,const SurfaceSweep &two) {
        Contact hit=earliest(one,two,axis);
        if(hit.fraction<first.fraction) {
            first=hit;
            first.point=nearestSurface(one,two,hit.fraction,axis);
            if(!arms&&one.count==2&&two.count==2) {
                first.thighWeight=1;
                auto share=[&](const SurfaceSweep &leg) {
                    Vec knee=leg.origin[0]+leg.travel[0]*hit.fraction;
                    Vec shaft=leg.origin[1]+leg.travel[1]*hit.fraction-knee;
                    float along=sat(dot(first.point-knee,shaft)/length2(shaft));
                    first.thighWeight=std::min(first.thighWeight,ramp(0,leg.radius,along*length(shaft)));
                    return thighSpan*along;
                };
                first.thighShare={share(one),share(two)};
            }
        }
    };
    if(arms) {
        if(length2(left.pose.at[Wrist+s]-rightSide.pose.at[Wrist+t])>sq(.75f)) return {};
        auto hand=[&](const Rig &rig,const Pose &pose,int side) {
            auto fingers=handShape(rig,pose,side!=0);
            std::array<Capsule,21> result;
            std::copy(fingers.begin(),fingers.end(),result.begin());
            for(auto &c:result) c.radius+=.004f;
            result.back()={pose.at[Elbow+side],pose.at[Wrist+side],.049f};
            return result;
        };
        auto a0=hand(a,prior[0],s),a1=hand(a,left.pose,s),b0=hand(b,prior[1],t),b1=hand(b,rightSide.pose,t);
        for(size_t i=0;i<a0.size();i++) for(size_t j=0;j<b0.size();j++) test({a0[i],a1[i]},{b0[j],b1[j]});
    } else {
        if(!straight&&(left.pose.at[Ankle+s].y<.15f||rightSide.pose.at[Ankle+t].y<.15f)) return {};
        auto leg=[&](int index,const Rig &rig,int side) {
            const auto &who=fight.player[index];
            const auto &profile=profiles[who.id];
            FittedLeg from(rig,prior[index],who.id,side),to(rig,who.pose,who.id,side);
            bool mixed=straight&&left.move!=rightSide.move;
            auto thigh=[&](const FittedLeg &l) {
                float radius=l.id?.079f:.101f;
                return Capsule{l.knee,mix(l.knee,l.hip,thighSpan),radius+(mixed?.009f:0.f)};
            };
            return std::array<SurfaceSweep,8>{{
                {from,to,profile.knee,false},
                mixed?SurfaceSweep(from,to,profile.calf,profile.knee):SurfaceSweep(from,to,profile.calf,false),
                mixed?SurfaceSweep(from,to,profile.shin,profile.calf):SurfaceSweep(from,to,profile.shin,false),
                {from,to,profile.ankle,false},{from,to,profile.heel,true},{from,to,profile.arch,true},
                {from,to,profile.toes,true},{thigh(from),thigh(to),.021f}}};
        };
        auto one=leg(0,a,s),two=leg(1,b,t);
        for(auto &x:one) for(auto &y:two) test(x,y);
    }
    return first;
}

Capsule lowerTorso(const Pose &pose,int id,Vec hip) {
    Vec base=mix(hip,pose.at[Root],.56f)+pose.rotation[Root].z*.036f;
    Vec top=pose.at[Waist]+pose.rotation[Waist].z*.053f;
    return {base,top,id?.150f:.167f};
}
Contact checkPush(const Fight &fight,const Pose (&prior)[2],int index) {
    const auto &source=fight.player[index],&target=fight.player[1-index];
    if(source.move!=Push||source.connected||source.phase()==Return||target.doll.active||
       source.stateAge<source.start(Push)*.20f) return {};
    const Rig &rig=fight.rigs[source.id],&opponent=fight.rigs[target.id];
    int rear=sideStride-source.leadSide();
    FittedLeg a(rig,prior[index],source.id,rear),b(rig,source.pose,source.id,rear);
    const auto &out=profiles[source.id],&in=profiles[target.id];
    auto thigh=[](const FittedLeg &leg) {
        return Capsule{leg.knee,mix(leg.knee,leg.hip,.62f),leg.id?.079f:.101f};
    };
    SurfaceSweep knee(a,b,out.knee,false),shin(a,b,out.shin,false),upper(thigh(a),thigh(b),.021f);
    SurfaceSweep foot(prior[index],source.pose,Ankle+rear,&rig.shoes[rear?1:0]);
    Contact first;
    for(int side:{0,sideStride}) {
        bool moving=side!=target.leadSide()&&isKick(target.move)&&!target.connected;
        if(moving&&target.move!=Round&&target.move!=Chop) continue;
        Vec pivot=target.pose.at[Knee+side];
        if(length2(pivot-b.knee)>sq(.81f)&&length2(pivot-b.ankle)>sq(.68f)) continue;
        FittedLeg c(opponent,prior[1-index],target.id,side),d(opponent,target.pose,target.id,side);
        auto test=[&](const SurfaceSweep &leg) {
            for(auto *part:{&knee,&shin,&upper,&foot}) {
                Vec direction=unit(leg.origin[0]-part->origin[0],source.forward);
                Contact hit=earliest(*part,leg,direction);
                if(hit.fraction>=first.fraction) continue;
                first=hit;
                first.point=nearestSurface(*part,leg,hit.fraction,direction);
                first.shoe=part==&foot;
                first.guardPart=side;
            }
        };
        if(!moving) {
            test({c,d,in.knee,false});
            test({c,d,in.shin,false});
            test({thigh(c),thigh(d),.021f});
        }
        auto socket=[](const FittedLeg &leg) {
            return Capsule{mix(leg.hip,leg.knee,.44f),leg.hip,leg.id?.110f:.127f};
        };
        SurfaceSweep socketArea(socket(c),socket(d),.016f);
        test(socketArea);
        SurfaceSweep calf(a,b,out.calf,false);
        auto obstruct=[&](const SurfaceSweep &part,const SurfaceSweep &body) {
            Vec direction=unit(body.origin[0]-part.origin[0],source.forward);
            Contact hit=earliest(part,body,direction);
            if(hit.fraction>=first.fraction) return;
            first=hit;
            first.point=nearestSurface(part,body,hit.fraction,direction);
            first.guardPart=side;
        };
        obstruct(calf,socketArea);
        bool sweeping=target.move==Round||target.move==Chop;
        SurfaceSweep trunk(lowerTorso(prior[1-index],c.id,c.hip),lowerTorso(target.pose,d.id,d.hip));
        if(sweeping) trunk.radius+=.007f;
        for(auto *limb:{&knee,&calf,&upper}) obstruct(*limb,trunk);
        if(sweeping) {
            trunk.radius-=.017f;
            SurfaceSweep distal(a,b,out.ankle,out.shin);
            for(auto *part:{&foot,&distal}) {
                Vec direction=unit(trunk.origin[0]-part->origin[0],source.forward);
                Contact hit=earliest(*part,trunk,direction);
                if(hit.fraction>=first.fraction) continue;
                first=hit;
                float t=hit.fraction;
                first.point=nearestSurface(*part,trunk,t,direction);
                first.shoe=part==&foot;
                first.guardPart=side;
                Vec top=trunk.origin[0]+trunk.travel[0]*t;
                Vec bottom=trunk.origin[1]+trunk.travel[1]*t;
                float u=sat(dot(first.point-top,bottom-top)/std::max(.0001f,length2(bottom-top)));
                first.normal=unit(first.point-mix(top,bottom,u),-source.forward);
                float best=1.f;
                for(int j=0;j<part->count;j++) {
                    float gap=length2(part->origin[j]+part->travel[j]*t-first.point);
                    if(gap>=best) continue;
                    best=gap;
                    first.relativeStep=part->travel[j]-mix(trunk.travel[0],trunk.travel[1],u);
                }
            }
        }
    }
    return first;
}

Contact sweepLow(const Fighter &source,const Rig &rig,const Pose &before,
    const Fighter &target,const Rig &opponent,const Pose &from,int zone) {
    int rear=sideStride-source.leadSide(),side=zone>=4?sideStride:0;
    FittedLeg a(rig,before,source.id,rear),b(rig,source.pose,source.id,rear);
    const auto &out=profiles[source.id],&in=profiles[target.id];
    const auto &attack=fittedKnees[source.id],&defend=fittedKnees[target.id];
    KneeSurface start(a,rig,before,rear),end(b,rig,source.pose,rear);
    SurfaceSweep ankle(a,b,out.ankle,false),shin(start,end,attack.lower);
    SurfaceSweep calf(start,end,attack.upper,.004f),knee(start,end,attack.joint,.006f);
    SurfaceSweep heel(a,b,out.heel,true),arch(a,b,out.arch,true),toes(a,b,out.toes,true);
    heel.radius=arch.radius=toes.radius=.003f;
    Contact hit;
    auto sweep=[&](const SurfaceSweep &receiver) {
        for(auto *striker:{&ankle,&shin,&calf,&knee,&heel,&arch,&toes}) {
            Vec axis=unit(receiver.origin[0]-striker->origin[0],source.forward);
            Contact next=earliest(*striker,receiver,axis);
            if(next.fraction>=hit.fraction) continue;
            hit=next;
            hit.shoe=striker==&heel||striker==&arch||striker==&toes;
            hit.point=nearestSurface(*striker,receiver,hit.fraction,axis);
        }
    };
    if(zone>=6) {
        int arm=zone>=8?sideStride:0;
        if(zone%2) {
            auto p=handShape(opponent,from,arm!=0),q=handShape(opponent,target.pose,arm!=0);
            for(int i=0;i<int(p.size());i++) sweep({p[i],q[i]});
        } else {
            float radius=target.id?.052f:.055f;
            auto forearm=[&](const Pose &pose) {
                int s=Shoulder+arm,e=Elbow+arm,w=Wrist+arm;
                Vec pivot=fittedShoulder(target,opponent,pose,arm,pose.at[s]);
                Vec pole=align(pose.at[w]-pose.at[s],pose.at[w]-pivot)*(pose.at[e]-pose.at[s]);
                Vec wrist=pose.at[w];
                Vec elbow=jointIK(pivot,wrist,pole,opponent.span(s,e),opponent.span(e,w));
                return Capsule{wrist,mix(elbow,wrist,.066f),radius};
            };
            sweep({forearm(from),forearm(target.pose),.009f});
        }
        return hit;
    }
    FittedLeg c(opponent,from,target.id,side),d(opponent,target.pose,target.id,side);
    KneeSurface u(c,opponent,from,side),v(d,opponent,target.pose,side);
    if(zone%2) {
        sweep({c,d,in.ankle,false});
        sweep({u,v,defend.lower});
        sweep({u,v,defend.upper});
        sweep({c,d,in.heel,true});
        sweep({c,d,in.arch,true});
        sweep({c,d,in.toes,true});
    } else {
        sweep({u,v,defend.joint,.008f});
        sweep({u,v,defend.thigh,target.doll.active?.001f:.009f});
        float radius=target.id?.098f:.108f;
        auto upper=[&](const FittedLeg &leg) {return Capsule{mix(leg.knee,leg.hip,.54f),leg.hip,radius};};
        sweep({upper(c),upper(d),.012f});
    }
    return hit;
}

Contact sweepStrike(const Fighter &fighter,const Rig &rig,const Pose &before,
    int targetId,const Rig &opponent,const Pose &from,const Pose &to,int zone,Capsule initial,Capsule final,bool covered,bool fittedShin) {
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
            if((fittedShin&&!shoe)||(shoe&&covered&&(fighter.move==Chop||zone>=6)))
                next.point=nearestSurface(source,receiver,next.fraction,axis);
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
        if(fighter.move==Push||fittedShin) {
            FittedLeg fromLeg(rig,before,fighter.id,limb),toLeg(rig,after,fighter.id,limb);
            const auto& parts=profiles[fighter.id];
            if(fittedShin) {
                if(zone>=6) target.radius=targetId?.052f:.069f;
                strike({fromLeg,toLeg,parts.calf,parts.knee},-1);
                strike({fromLeg,toLeg,parts.shin,parts.calf},-1);
                strike({fromLeg,toLeg,parts.ankle,parts.shin},-1);
            } else {
                strike({fromLeg,toLeg,parts.knee,false},-1);
                strike({fromLeg,toLeg,parts.shin,false},-1);
            }
        } else strike({strikingLeg(fighter,before),strikingLeg(fighter,after)},-1);
        if(fighter.move!=ShortKnee) strike({before,after,Ankle+limb,&rig.shoes[limb?1:0]},-1,true);
        if(fighter.move==Push&&zone==1&&fighter.stateAge>=fighter.start(Push)*.75f) {
            auto belt=[&](const Pose &pose,int side) {
                Capsule core=lowerTorso(pose,targetId,pose.at[Hip+side]);
                core.from=mix(core.from,core.to,.02f);
                core.radius-=.008f;
                return core;
            };
            for(int side:{0,sideStride}) {
                target=SurfaceSweep(belt(from,side),belt(to,side));
                strike({before,after,Ankle+limb,&rig.shoes[limb?1:0]},-1,true);
            }
        }
    }
    return hit;
}
}
