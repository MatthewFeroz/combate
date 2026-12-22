#pragma once
#include "Fight.hpp"
#include <vector>

namespace fl {
enum class Finding { Bend, Snap, Crossing, Floor };
enum Zone {
    Trunk,Face,LeftArm,LeftForearmZone,LeftPalm,LeftThighZone,LeftCalf,LeftSole,
    RightArm,RightForearmZone,RightPalm,RightThighZone,RightCalf,RightSole,ZoneCount
};
constexpr int zoneStride=RightArm-LeftArm;
constexpr const char *zoneNames[]={"torso","head","L arm","L forearm","L hand","L thigh","L shin","L foot",
                                   "R arm","R forearm","R hand","R thigh","R shin","R foot"};
constexpr int zone(int slot,int part) { return slot*ZoneCount+part; }
enum Hinge { ArmBend, LegBend, HandBend, FootBend, ArmTwist, ForearmTwist, HingeCount };
constexpr const char *hingeNames[]={"elbow","knee","wrist","ankle","arm twist","forearm twist"};
constexpr int hingeLimit[]={150,155,85,65,115,110};
struct Trace {
    Vec a,b;
};
struct FindingMark {
    Finding type=Finding::Crossing;
    int first=0,second=0,lines=0,regions=1;
    float measure=0;
    Vec point{};
    bool skin=false,gear=false,localFold=false;
    std::vector<Trace> traces;
    bool clothFold() const {return localFold;}
    bool joint() const {return type==Finding::Bend||type==Finding::Snap;}
    bool severe() const {
        if(type==Finding::Bend) return measure>=hingeLimit[second]+6;
        if(type==Finding::Snap) return measure>=60;
        return type==Finding::Floor?measure>=12:measure>=50;
    }
};
struct JointCheck {
    Vec origin,pivot,end;
    float angle=0;
    std::array<float,4> orientation{};
    float upperLength=0,lowerLength=0;
    float change(const JointCheck& previous) const {
        float cosine=0;
        for(int i=0;i<4;i++) cosine+=orientation[i]*previous.orientation[i];
        return (360/pi)*math::acos(std::min(1.f,std::abs(cosine)));
    }
};
struct PatchVertex {int index; Vec position;};
struct FootCheck {
    std::vector<PatchVertex> patch;
    float height=10000,travel=0;
    int shared=0;
    void compare(const FootCheck& before) {
        auto prior=before.patch.begin();
        for(auto& v:patch) {
            while(prior!=before.patch.end()&&prior->index<v.index) ++prior;
            if(prior==before.patch.end()) break;
            if(prior->index!=v.index) continue;
            travel=std::max(travel,1000*length(flat(v.position-prior->position)));
            shared++;
        }
    }
};
struct FabricCheck {
    int region=0,triangles=0;
    double area=0,extended=0,compressed=0,extension=0,contraction=0;
    float peak=0;
    Vec point{};
};
struct TorsoCheck {
    Vec front,back;
    int frontCount=0,backCount=0;
};
struct PinGap {
    int samples=0,overlaps=0;
    float minimum=0,median=0;
    int frameHand=-1,frameZone=-1;
    float frameGap=-1;
    bool frameKit=false;
};
struct SurfaceCheck {
    std::vector<FindingMark> marks;
    std::vector<FabricCheck> fabric;
    FootCheck feet[2][2];
    TorsoCheck torso[2][2];
    PinGap pinGap;
};
struct FrameCheck : SurfaceCheck {
    JointCheck joints[2][2][HingeCount]{};
    Vec head[2],pelvis[2];
    float soleLoad[2][2][2]{};
    bool sampled=false,solved=false,finished=false;
    int count(bool fabric) const {
        if(fabric) return int(marks.size());
        return int(std::count_if(marks.begin(),marks.end(),[](const auto& m){return !m.clothFold();}));
    }
    int level(bool fabric=false) const {
        int result=0;
        for(auto& mark:marks) if(fabric||!mark.clothFold()) result=std::max(result,mark.severe()?3:mark.joint()?2:1);
        return result;
    }
};
struct Inspection {
    std::vector<FrameCheck> frames;
    int complete=0,selected=0;
    bool unavailable=false;
    const FrameCheck* at(int tick) const {return tick>=0&&tick<int(frames.size())?&frames[tick]:nullptr;}
    const FindingMark* focus(int tick) const {
        auto *frame=at(tick);
        return frame&&selected>=0&&selected<int(frame->marks.size())?&frame->marks[selected]:nullptr;
    }
};
}
