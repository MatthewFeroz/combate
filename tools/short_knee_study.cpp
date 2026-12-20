#include "Motion.hpp"
#include <cassert>
#include <fstream>
#include <string>

using namespace fl;

enum Scenario { Standing, Cover, Crouch, Interrupt, ClinchFinish, Regrab, LowKick, StepIn, StepOut };
constexpr const char *names[]={"standing","guard","duck","interrupt","clinch","regrab","low","step-in","step-out"};
Rig rigs[2];

void trial(int id,int rival,int slot,int cm,Scenario scenario) {
    Fight fight;
    fight.reset(rigs,cm/100.f,{slot?rival:id,slot?id:rival});
    auto &a=fight.player[slot], &b=fight.player[1-slot];
    const auto &rig=rigs[id];
    int lead=a.leadSide(),rear=sideStride-lead;
    bool tie=scenario==ClinchFinish||scenario==Regrab;
    Move expected=scenario==LowKick?Chop:ShortKnee;
    int request=scenario==Interrupt?8:scenario==StepIn||scenario==StepOut?9:1;
    int begin=0,first=0,last=0,end=0,peakTick=0,plant=0,contact=0;
    float ownWrist=10,otherWrist=10;
    float distance=0,gap=10,reach=0,jump=0,bend=0,error=0,drift=0,floor=0,recoil=0;
    Vec anchor{},point{};
    std::string events;
    for(int tick=1;tick<=80;tick++) {
        int attack=tie?(tick==1?Throw:tick==23?Low:0):tick==request?moves[expected].keys:0;
        if(tick<request&&(scenario==StepIn||scenario==StepOut)) attack=scenario==StepIn?Right:Left;
        int defense=scenario==Cover?Guard:scenario==Crouch?Duck:scenario==Interrupt&&tick==1?Jab:scenario==Regrab&&tick==25?Throw:0;
        int serial=fight.serial;
        Vec prior=a.pose.at[Knee+rear];
        attack=facingKeys(attack,!slot);
        fight.tick(slot?defense:attack,slot?attack:defense);
        if(serial!=fight.serial) {
            const auto &h=fight.last;
            events+=std::to_string(tick)+" "+moves[h.move].name+" "+std::to_string(h.result)+" "+
                (h.site<SiteCount?siteNames[h.site]:"-")+" "+std::to_string(h.damage)+" | ";
            if(h.attacker==slot&&h.move==expected&&h.result!=Miss) {
                contact=tick;
                point=a.pose.at[Knee+rear];
                if(expected==ShortKnee) assert(!h.shoe);
            }
        }
        if(a.move!=expected) {
            if(begin) {end=tick;break;}
            continue;
        }
        if(!begin) {begin=tick;distance=a.moveRange;}
        const auto &p=a.pose;
        Vec hip=p.at[Hip+rear],k=p.at[Knee+rear],ankle=p.at[Ankle+rear];
        if(contact&&a.stateAge<=a.start(expected)+moves[expected].active+4)
            recoil=std::max(recoil,dot(point-k,a.forward));
        if(length(k-prior)>jump) {jump=length(k-prior);peakTick=tick;}
        bend=std::max(bend,std::atan2(length(cross(k-hip,ankle-k)),dot(k-hip,ankle-k))*180.f/pi);
        for(int bone:{Hip+rear,Knee+rear,Hip+lead,Knee+lead})
            error=std::max(error,std::abs(length(p.at[bone+1]-p.at[bone])-rig.span(bone,bone+1)));
        if(a.stateAge<=a.start(expected)+moves[expected].active&&a.feet[lead/sideStride].grounded()) {
            Vec ball=p.at[Ankle+lead]+p.rotation[Ankle+lead]*ballPivot(id);
            if(!plant) {plant=tick;anchor=ball;}
            drift=std::max(drift,length(flat(ball-anchor)));
            floor=std::max(floor,std::abs(p.at[Ankle+lead].y-soleHeight(p.rotation[Ankle+lead],rig,lead!=0,p.forefoot[lead!=0])));
        }
        if(expected==ShortKnee) for(int side:{0,sideStride}) {
            ownWrist=std::min(ownWrist,length(k-p.at[Wrist+side]));
            otherWrist=std::min(otherWrist,length(k-b.pose.at[Wrist+side]));
        }
        if(a.visiblePhase()!=Live) continue;
        if(!first) first=a.stateAge;
        last=a.stateAge;
        if(expected==ShortKnee) {
            Capsule leg=strikingLeg(a,p),body=targets(b,b.pose)[1];
            auto [u,v]=closestFractions(leg.from,leg.to,body.from,body.to);
            gap=std::min(gap,length(mix(leg.from,leg.to,u)-mix(body.from,body.to,v))-leg.radius-body.radius);
            reach=std::max(reach,dot(k-a.pos,a.forward)+leg.radius);
        }
    }
    assert(begin);
    if(scenario==Standing||scenario==LowKick) {
        assert(begin==1&&first==a.start(expected)+1);
        assert(last==first+moves[expected].active-1&&end);
    }
    if(scenario==Standing&&rival!=id) assert(bool(contact)==(cm<=(id?100:88)));
    if(scenario==Cover) assert(contact&&fight.last.result==Blocked);
    if(scenario==Interrupt) assert(!first&&!contact);
    if(scenario==ClinchFinish) assert(contact&&first&&last-first==3);
    if(scenario==StepIn) assert(contact);
    if(scenario==StepOut) assert(!contact);
    std::printf("%d%d,%d,%s,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%d,%.2f,%.2f,%.3f,%.2f,%d,%.2f,%.2f,%.3f,%.2f,%.2f,%s\n",
        id+1,rival+1,slot+1,names[scenario],cm,begin,first,last,end,contact,gap==10?NAN:gap*1000,reach*1000,
        plant,drift*1000,floor*1000,error*1000,jump*1000,peakTick,bend,recoil*1000,distance,
        ownWrist==10?NAN:ownWrist*1000,otherWrist==10?NAN:otherWrist*1000,events.c_str());
}

int main() {
    for(int id:{0,1}) {
        std::ifstream file(id?"assets/striker.rig":"assets/grappler.rig",std::ios::binary);
        file.read(reinterpret_cast<char*>(&rigs[id]),sizeof(Rig));
        if(!file) return 2;
    }
    std::puts("pair,slot,case,cm,start,first,last,exit,contact,torso_mm,reach_mm,plant,drift_mm,sole_mm,length_error_mm,jump_mm,tick,bend_deg,recoil_mm,move_m,own_wrist_mm,other_wrist_mm,events");
    for(int id:{0,1}) for(int rival:{0,1}) for(int slot:{0,1}) {
        for(int cm:{62,72,82,88,89,90,91,92,93,94,95,96,97,98,99,100,101,110,122,265}) trial(id,rival,slot,cm,Standing);
        for(auto test:{StepIn,StepOut}) trial(id,rival,slot,id?100:88,test);
        for(auto test:{Cover,Crouch,Interrupt,ClinchFinish,Regrab,LowKick}) trial(id,rival,slot,72,test);
    }
}
