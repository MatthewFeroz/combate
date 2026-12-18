#include "CombatDrill.h"
#include "CombatSession.h"
#include "MovementSample.h"
#include <cstdlib>
#include <cstdio>

using namespace fl;

int main(int argc,char** argv) {
    if(argc<9) return 1;
    int first=std::atoi(argv[2]),last=std::atoi(argv[3]);
    int fighter=std::atoi(argv[4]),side=std::atoi(argv[5]),role=std::atoi(argv[6]),probe=std::atoi(argv[7]);
    Rig rigs[2];
    for(int id:{0,1}) {
        auto* file=std::fopen(id?"assets/rook.mesh":"assets/kai.mesh","rb");
        if(!file||std::fseek(file,8,SEEK_SET)||std::fread(&rigs[id],sizeof(Rig),1,file)!=1) return 1;
        std::fclose(file);
    }
    auto* poses=std::fopen(argv[1],"wb");
    if(!poses) return 1;
    std::puts("drill,series,attacker,tick,frame,freeze,player,fighter,input,move,stun,guard,down,ground_s,roll_s,"
              "health,stamina,lead_plant,rear_plant,forward_x,forward_z,depth_mm,width_mm,event,damage,impulse,impact_x_mm,impact_y_mm,impact_z_mm,advantage,site,hold,pinned,burst,base_x_mm,base_z_mm,velocity_x,velocity_z,local_damage,startup,move_power,lead_leg,rear_leg,lead_hand_injury,rear_hand_injury,recoverable");
    int series=0;
    for(int n=8;n<argc;n++) {
        auto* drill=findDrill(argv[n]);
        if(!drill||first>drill->duration) {
            std::fprintf(stderr,"Unknown drill or start tick outside %s\n",argv[n]);
            return 1;
        }
        for(int id:{0,1}) for(int slot:{0,1}) {
            if((fighter&&id+1!=fighter)||(side&&slot+1!=side)) continue;
            CombatSession session;
            session.game.boot(rigs);
            session.rehearse(*drill,id,slot);
            const Fight& fight=session.game.fight;
            series++;
            for(int t=0;t<=std::min(last,drill->duration);t++) {
                int serial=fight.serial;
                if(t&&session.advance(1./ticksPerSecond,0,0)!=1) return 1;
                if(t<first-1) continue;
                for(int index:{slot,1-slot}) {
                    if(role&&role!=(index==slot?1:2)) continue;
                    const Fighter& p=fight.player[index];
                    MovementSample row{sizeof(MovementSample),p.id,index,t,fight.frame,series,index==slot?probe:-probe,p.pos,fight.serial!=serial?fight.last.point:Vec{},fight.displayPose(index)};
                    if(std::fwrite(&row,sizeof(row),1,poses)!=1) return 1;
                    int lead=p.leadSide(),rear=sideStride-lead;
                    Vec span=row.pose.at[Ankle+lead]-row.pose.at[Ankle+rear];
                    bool event=fight.serial!=serial;
                    std::printf("%s,%d,%d,%d,%d,%d,%d,%d,%u,%s,%d,%d,%d,%.6f,%.6f,%.4f,%.4f,%d,%d,%.7f,%.7f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%s,%d,%d,%d,%.4f,%.4f,%.6f,%.6f,%.4f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",
                        drill->name,series,slot+1,t,fight.frame,fight.freeze,index+1,p.id+1,unsigned(p.input),moves[p.move].name,
                        p.stun,p.guarding,p.doll.active,p.doll.ground,p.doll.rollTime,p.vitality,p.balance,
                        p.feet[lead/sideStride].grounded(),p.feet[rear/sideStride].grounded(),p.forward.x,p.forward.z,
                        dot(span,p.forward)*1000,dot(span,cross(up,p.forward))*p.stats().lead*1000,
                        event?int(fight.last.result):0,event?fight.last.damage:0.f,event?fight.last.impulse:0.f,
                        fight.last.point.x*1000,fight.last.point.y*1000,fight.last.point.z*1000,fight.last.advantage,
                        fight.last.site<SiteCount?siteNames[fight.last.site]:"",fight.tie.owner+1,fight.pin.owner+1,
                        p.footwork.burst,p.pos.x*1000,p.pos.z*1000,p.velocity.x,p.velocity.z,
                        event?fight.last.localDamage:0.f,p.move==Idle?0:p.start(p.move),p.move==Idle?0.f:p.movePower,
                        100*p.body.leg(lead),100*p.body.leg(rear),100*p.body.hand(lead),100*p.body.hand(rear),p.recoverable);
                }
            }
        }
    }
    return std::fclose(poses)||std::fflush(stdout)||std::ferror(stdout)?1:0;
}
