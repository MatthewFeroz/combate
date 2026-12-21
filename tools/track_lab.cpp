#include "CombatSession.h"
#include "ExchangeFormat.h"
#include "Anatomy.hpp"
#include "Track.hpp"
#include <cstdlib>

using namespace fl;

namespace {
constexpr float contact=.006f;

float worst(const anatomy::Angles &angles,int &which) {
    float most=0;
    for(int angle=0;angle<anatomy::AngleCount;angle++) if(angles.over(angle)>most) {
        most=angles.over(angle);
        which=angle;
    }
    return most/anatomy::degrees;
}
void name(int angle) {
    if(angle<0) return;
    bool sided=angle>=anatomy::Shrug,far=angle>=anatomy::Shrug+anatomy::SideAngles;
    std::printf("%s%s",sided?far?"r_":"l_":"",anatomy::names[far?angle-anatomy::SideAngles:angle]);
}
}

int main(int argc,char **argv) {
    if(argc!=7) {
        std::fprintf(stderr,"Expected track, fighter, slot, rival, gap in metres and output\n");
        return 1;
    }
    int id=std::atoi(argv[2]),slot=std::atoi(argv[3]),rival=std::atoi(argv[4]);
    float gap=float(std::atof(argv[5]));
    Rig rigs[2];
    for(int model:{0,1}) {
        FILE *file=std::fopen(model?"assets/striker.rig":"assets/grappler.rig","rb");
        bool valid=file&&std::fread(&rigs[model],sizeof(Rig),1,file)==1&&std::fgetc(file)==EOF;
        if(file) std::fclose(file);
        if(!valid) {
            std::fprintf(stderr,"Missing or incompatible combat measurements. Run from the project root.\n");
            return 1;
        }
    }
    Track track;
    if(id<0||id>1||slot<0||slot>1||rival<0||rival>1||gap<1||gap>8||!track.load(argv[1])) {
        std::fprintf(stderr,"Unreadable track or selection\n");
        return 1;
    }
    const Rig &rig=rigs[id];
    Fight fight;
    std::array<int,2> lineup{};
    lineup[slot]=id;
    lineup[1-slot]=rival;
    fight.reset(rigs,gap,lineup);
    Vec origin=fight.player[slot].pos,forward=fight.player[slot].forward;
    Exchange take;
    Pose prior;
    std::puts("tick,limits_mm,raw_over_deg,raw_over,over_deg,over,step_mm,bone_mm,l_clear_mm,r_clear_mm,l_slide_mm,r_slide_mm,root_x_m,root_y_m,root_z_m");
    for(int tick=0;tick<=track.ticks();tick++) {
        if(tick) {
            fight.tick(0,0);
            take.inputs.push_back({});
        }
        Fighter &fighter=fight.player[slot];
        Pose raw=track.pose(tick,id,rig,origin,forward);
        if(!tick) prior=raw;
        Vec before=fighter.pos;
        fighter.pos=flat(raw.at[Root]);
        fighter.forward=unit(flat(raw.rotation[Root].z),forward);
        fighter.velocity=tick?(fighter.pos-before)*float(ticksPerSecond):Vec{};
        Pose next=raw;
        jointLimits(fighter,rig,next,prior,prior);
        float moved=0,step=0,bone=0,clear[2],slide[2]{};
        for(int joint=0;joint<BoneCount;joint++) {
            moved=std::max(moved,length(next.at[joint]-raw.at[joint]));
            step=std::max(step,length(next.at[joint]-prior.at[joint]));
        }
        for(int side:{0,sideStride}) {
            for(int joint:{Shoulder,Elbow,Hip,Knee})
                bone=std::max(bone,std::abs(length(next.at[joint+side+1]-next.at[joint+side])-rig.span(joint+side,joint+side+1)));
            int foot=side?1:0,ankle=Ankle+side;
            clear[foot]=next.at[ankle].y-soleHeight(next.rotation[ankle],rig,foot);
            float earlier=prior.at[ankle].y-soleHeight(prior.rotation[ankle],rig,foot);
            Vec ball=next.at[ankle]+next.rotation[ankle]*ballPivot(id),was=prior.at[ankle]+prior.rotation[ankle]*ballPivot(id);
            float rest=rig.bind[ankle].y+ballPivot(id).y+contact;
            bool heel=clear[foot]<contact&&earlier<contact&&ball.y>rest&&was.y>rest;
            if(ball.y<rest&&was.y<rest) slide[foot]=length(flat(ball-was));
            else if(heel) slide[foot]=length(flat(next.at[ankle]-prior.at[ankle]));
            fighter.feet[foot].position=flat(next.at[ankle]);
            fighter.feet[foot].heading=unit(flat(next.rotation[ankle].z),fighter.forward);
        }
        int rawAngle=-1,angle=-1;
        float rawOver=worst(anatomy::measure(fighter,rig,raw),rawAngle),over=worst(anatomy::measure(fighter,rig,next),angle);
        std::printf("%d,%.2f,%.2f,",tick,moved*1000,rawOver);
        name(rawAngle);
        std::printf(",%.2f,",over);
        name(angle);
        std::printf(",%.2f,%.3f,%.2f,%.2f,%.2f,%.2f,%.4f,%.4f,%.4f\n",step*1000,bone*1000,clear[0]*1000,clear[1]*1000,
                    slide[0]*1000,slide[1]*1000,next.at[Root].x,next.at[Root].y,next.at[Root].z);
        fighter.pose=prior=next;
        take.recorded.push_back(fight);
    }
    std::vector<uint32_t> data;
    FILE *output=std::fopen(argv[6],"wb");
    bool written=output&&ExchangeFormat::write(take,data)&&std::fwrite(data.data(),sizeof(uint32_t),data.size(),output)==data.size();
    if(output) written&=!std::fclose(output);
    if(!written) std::fprintf(stderr,"Cannot write the capture\n");
    return written?0:2;
}
