#include "CombatDrill.h"
#include "CombatSession.h"
#include "Motion.hpp"
#include <cstdio>
#include <span>

using namespace fl;

namespace {
constexpr const char* results[]={"","miss","hit","block","crush","counter","break","land","ko","grab","pin","release"};
static_assert(std::size(results)==Released+1);

bool load(const char* path,Rig& rig) {
    FILE* file=std::fopen(path,"rb");
    if(!file) return false;
    uint32_t counts[2]{};
    bool valid=std::fread(counts,sizeof counts,1,file)==1&&counts[0]&&counts[1]&&counts[1]%3==0&&
        std::fread(&rig,sizeof rig,1,file)==1&&std::fseek(file,0,SEEK_END)==0&&
        std::ftell(file)==long(sizeof counts+sizeof rig)+long(counts[0])*48+long(counts[1])*4;
    std::fclose(file);
    return valid;
}

bool freshJab(const Fight& fight,int index) {
    if(fight.freeze||fight.winner>=0||fight.player[index].move!=Idle||(fight.player[index].input&Jab)) return false;
    Fight copy=fight;
    copy.tick(index?0:Jab,index?Jab:0);
    const Fighter& player=copy.player[index];
    return player.move==Lead&&player.stateAge==1&&player.punches.route==FirstJab;
}

float degrees(Vec a,Vec b) {
    return std::atan2(length(cross(a,b)),dot(a,b))*180/pi;
}

float turn(Basis previous,Basis now) {
    Basis d=previous.inverse()*now;
    Vec skew{d.y.z-d.z.y,d.z.x-d.x.z,d.x.y-d.y.x};
    return std::atan2(length(skew),d.x.x+d.y.y+d.z.z-1)*180/pi;
}

void sample(const CombatDrill& drill,int id,int slot,int tick,int index,const Fight& before,const Fight& fight) {
    const Fighter& player=fight.player[index];
    const Rig& rig=fight.rigs[player.id];
    int lead=player.leadSide(),rear=sideStride-lead;
    Pose p=fight.displayPose(index),q=before.displayPose(index);
    auto travel=[&](int bone) {return length(p.at[bone]-q.at[bone])*1000;};
    auto clearance=[&](int side) {
        return (p.at[Ankle+side].y-soleHeight(p.rotation[Ankle+side],rig,side/sideStride))*1000;
    };
    auto ball=[&](const Pose& pose) {
        int ankle=Ankle+lead;
        Vec offset{0,-rig.bind[ankle].y,.149f*player.stats().height/1.8f};
        return pose.at[ankle]+pose.rotation[ankle]*offset;
    };
    bool held=player.feet[lead/sideStride].grounded()&&before.player[index].feet[lead/sideStride].grounded();
    auto arm=p.at[Elbow+lead]-p.at[Shoulder+lead],forearm=p.at[Wrist+lead]-p.at[Elbow+lead];
    const Impact& event=fight.last.attacker==index?fight.last:fight.trade;
    bool reported=fight.serial!=before.serial&&event.result!=Quiet;
    std::printf("%s,%d,%d,%d,%d,%d,%d,%u,%s,%s,%d,%d,%d,%d,%d,",drill.name,id+1,slot+1,tick,
        fight.frame,fight.freeze,index+1,unsigned(player.input),moves[player.move].name,boxing[player.punches.route].label,
        player.stateAge,player.stun,player.guardStun,int(freshJab(fight,index)),fight.winner);
    std::printf("%.4f,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%.5f,",player.vitality,player.balance,
        player.body.felt(),player.body.adrenaline,fight.separation(),player.pos.x,player.pos.z,player.velocity.x,player.velocity.z);
    std::printf("%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,",
        travel(Root),travel(Head),travel(Shoulder+lead),travel(Elbow+lead),travel(Wrist+lead),degrees(arm,forearm),
        travel(Elbow+rear),travel(Knee+rear),travel(Ankle+rear),turn(q.rotation[Ankle+lead],p.rotation[Ankle+lead]),
        int(held),length(flat(ball(p)-ball(q)))*1000,clearance(lead),clearance(rear));
    if(reported) std::printf("%s,%s,%s,%.4f,%.4f,%.5f,%.5f,%.5f",results[event.result],moves[event.move].name,
        event.site==SiteCount?"":siteNames[event.site],event.damage,event.impulse,event.point.x,event.point.y,event.point.z);
    else std::printf(",,,,,,,");
    std::putchar('\n');
}

bool run(const CombatDrill& drill,int id,int slot,const Rig (&rigs)[2]) {
    CombatSession session;
    session.game.boot(rigs);
    session.rehearse(drill,id,slot);
    const auto& game=session.game;
    if(game.fight.player[slot].id!=id||drill.duration<=0||drill.duration>int(game.tape.size())) return false;
    for(int tick=1;tick<=drill.duration;tick++) {
        if(session.advance(1./ticksPerSecond,0,0)!=1||game.available!=tick) return false;
        const Fight& before=game.past(1);
        const Fight& fight=game.fight;
        if(fight.serial-before.serial>1+(fight.trade.result!=Quiet)) return false;
        for(int index:{slot,1-slot}) sample(drill,id,slot,tick,index,before,fight);
    }
    return game.panel==Stepping;
}
}

int main(int argc,char** argv) {
    if(argc>2||(argc==2&&!findDrill(argv[1]))) {
        std::fprintf(stderr,"Choose a drill or omit the name to run all.\n");
        for(const auto& drill:drills) std::fprintf(stderr,"  %s\n",drill.name);
        for(const auto& drill:movementDrills) std::fprintf(stderr,"  %s\n",drill.name);
        return 1;
    }
    Rig rigs[2];
    if(!load("assets/kai.mesh",rigs[0])||!load("assets/rook.mesh",rigs[1])) {
        std::fprintf(stderr,"Missing or incompatible combat measurements. Run from the project root.\n");
        return 1;
    }
    std::puts("drill,fighter,slot,tick,frame,freeze,player,input,move,route,age,stun,guard_stun,jab_next,winner,"
              "health,stamina,pain,adrenaline,gap_m,x_m,z_m,vx_m_s,vz_m_s,"
              "pelvis_mm,head_mm,shoulder_mm,elbow_mm,wrist_mm,flex_deg,rear_elbow_mm,knee_mm,ankle_mm,"
              "pivot_deg,plant,ball_mm,lead_clearance_mm,rear_clearance_mm,"
              "event,action,site,damage,impulse,contact_x_m,contact_y_m,contact_z_m");
    auto trials=argc==2?std::span(findDrill(argv[1]),1):std::span(drills,std::size(drills));
    for(const auto& drill:trials) {
        for(int id:{0,1}) for(int slot:{0,1}) if(!run(drill,id,slot,rigs)) {
            std::fprintf(stderr,"Incomplete trace in %s for Fighter %d in P%d\n",drill.name,id+1,slot+1);
            return 2;
        }
    }
    return std::fflush(stdout)||std::ferror(stdout)?1:0;
}
