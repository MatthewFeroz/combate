#include "CombatDrill.h"
#include "CombatSession.h"
#include "Motion.hpp"
#include "Anatomy.hpp"
#include <cstdio>
#include <cmath>
#include <span>
#include <charconv>
#include "ExchangeFormat.h"

using namespace fl;

namespace {
constexpr const char* results[]={"","miss","hit","block","crush","counter","break","land","ko","grab","pin","release","clash"};
static_assert(std::size(results)==Clash+1);

bool load(const char* path,Rig& rig) {
    FILE* file=std::fopen(path,"rb");
    if(!file) return false;
    bool valid=std::fread(&rig,sizeof rig,1,file)==1&&std::fgetc(file)==EOF;
    std::fclose(file);
    return valid;
}

bool throwTrials(const Rig (&rigs)[2],unsigned seed,int samples) {
    std::puts("seed,slot,attacker,defender,move,catch_tick,break_tick,land_tick,pin_tick,outcome");
    for(int i=0;i<samples;++i) for(int slot:{0,1}) for(int a:{0,1}) for(int b:{0,1}) {
        for(Move move:{Clinch,Sasae}) {
            if(moves[move].grapplerOnly&&a) continue;
            Game cpu;
            cpu.dummy=Spar;
            cpu.seed=seed+i;
            auto& fight=cpu.fight;
            fight.reset(rigs,.80f,slot?std::array{b,a}:std::array{a,b});
            int caught=0,tech=0,landed=0,pin=0;
            const char* outcome="interrupted";
            for(int t=1;t<=140;++t) {
                int actor=t==1?facingKeys(moves[move].keys|moves[move].afterClinch,!slot):0;
                if(move==Clinch&&fight.tie.owner==slot&&fight.tie.move==Clinch&&fight.tie.age==12) actor=a?Low:Cross;
                if(fight.canPin(slot)&&!(fight.player[slot].input&Throw)) actor=Throw;
                if(fight.pin.owner==slot) actor=Guard;
                bool held=fight.tie.owner==slot;
                int response=cpu.opponent(1-slot),serial=fight.serial;
                fight.tick(slot?response:actor,slot?actor:response);
                if(fight.serial!=serial) {
                    const auto& e=fight.last;
                    if(e.result==Broken) {
                        if(held&&(response&Throw)) {tech=t;outcome="cpu-break";}
                        else outcome=held?"lost-support":landed?"pin-escape":"contested";
                        break;
                    }
                    if(e.attacker==slot&&e.result==Miss) {outcome="miss";break;}
                    if(e.attacker==slot&&e.result==Grabbed&&fight.tie.owner==slot) caught=t;
                    if(e.attacker==slot&&e.result==Thrown) {landed=t;outcome="land";}
                    if(e.attacker==slot&&e.result==Pinned) {pin=t;outcome="pin";break;}
                }
                if(!caught&&(fight.player[slot].move==Idle||fight.tie.owner==1-slot)) break;
                if(landed&&fight.player[1-slot].doll.rollTime>=0) break;
            }
            std::printf("%u,%d,%s,%s,%s,%d,%d,%d,%d,%s\n",seed+i,slot+1,athletes[a].name,athletes[b].name,
                        moves[move].name,caught,tech,landed,pin,outcome);
        }
    }
    return !std::ferror(stdout);
}

bool freshJab(const Fight& fight,int index) {
    if(fight.freeze||fight.winner>=0||fight.player[index].move!=Idle||(fight.player[index].input&Jab)) return false;
    Fight copy=fight;
    copy.tick(index?0:Jab,index?Jab:0);
    const Fighter& player=copy.player[index];
    return player.move==Lead&&player.stateAge==1&&player.punches.route==FirstJab;
}

float degrees(Vec a,Vec b) {
    return math::atan2(length(cross(a,b)),dot(a,b))*180/pi;
}

float turn(Basis previous,Basis now) {
    Basis d=previous.inverse()*now;
    Vec skew{d.y.z-d.z.y,d.z.x-d.x.z,d.x.y-d.y.x};
    return math::atan2(length(skew),d.x.x+d.y.y+d.z.z-1)*180/pi;
}

float legGap(const Pose (&shown)[2],int a,int b) {
    const auto &one=shown[0].at,&two=shown[1].at;
    float nearest=length2(one[Knee+a]-two[Knee+b]);
    for(int x:{Hip+a,Knee+a}) for(int y:{Hip+b,Knee+b}) {
        auto [s,t]=closestFractions(one[x],one[x+1],two[y],two[y+1]);
        nearest=std::min(nearest,length2(mix(one[x],one[x+1],s)-mix(two[y],two[y+1],t)));
    }
    return 1000*std::sqrt(nearest);
}

struct LegGaps {
    float rears,opposite,press;
};

float armPress(const Fight &fight,const Pose (&shown)[2]) {
    float deepest=0;
    for(int index:{0,1}) {
        int id=fight.player[index].id,other=fight.player[1-index].id;
        const Pose &pose=shown[index],&facing=shown[1-index];
        auto solids=keyed::fittedTrunk(facing,other);
        for(const auto &part:{keyed::fittedRibs(facing,other),keyed::fittedLegs(facing,other),keyed::fittedArm(facing,other,0),keyed::fittedArm(facing,other,1)})
            solids.insert(solids.end(),part.begin(),part.end());
        for(int hand:{0,1}) for(const auto &limb:keyed::fittedArm(pose,id,hand)) for(const auto &solid:solids)
            deepest=std::max(deepest,1000*length(keyed::apart(limb,solid,up)));
    }
    return deepest;
}

LegGaps legGaps(const Fight &fight,const Pose (&shown)[2]) {
    int a=fight.player[0].leadSide(),b=fight.player[1].leadSide();
    int rearA=sideStride-a,rearB=sideStride-b;
    const Tie &held=fight.follow.owner>=0?fight.follow:fight.tie;
    bool throwing=held.owner>=0&&keyedThrow(held.move)&&(fight.follow.owner>=0||held.age>4);
    float press=throwing?1000*throwOverlap(shown[held.owner],fight.player[held.owner].id,shown[1-held.owner],fight.player[1-held.owner].id):held.owner>=0&&held.move==Sasae&&held.age>4?armPress(fight,shown):0;
    return {legGap(shown,rearA,rearB),std::min(legGap(shown,a,rearB),legGap(shown,rearA,b)),press};
}

float jointsOver(const Fighter &player,const Rig &rig,const Pose &pose) {
    if(!player.doll.active||player.ragdoll.live||player.doll.ground<0||player.vitality<=0) return 0;
    auto angles=anatomy::measure(player,rig,pose);
    float most=0;
    for(int i=0;i<anatomy::AngleCount;i++) most=std::max(most,angles.over(i)/anatomy::degrees);
    return most;
}

float trunkTurn(const Fighter &player,const Pose &pose,const Pose &prior) {
    if(!player.doll.active||player.ragdoll.live||player.doll.ground<0||player.vitality<=0) return 0;
    return std::max(turn(prior.rotation[Root],pose.rotation[Root]),turn(prior.rotation[Chest],pose.rotation[Chest]));
}

using Peaks=std::array<float,20>;
struct PeakJump {
    double tenThousandths;
    int tick,player,field;
    float shoulder,pelvis;
    const char *move,*event;
};

bool sample(const CombatDrill& drill,int id,int slot,int tick,int index,const Fight& before,const Fight& fight,
            const Pose& p,const Pose& q,LegGaps gap,Peaks* peaks=nullptr,PeakJump* jump=nullptr) {
    const Fighter& player=fight.player[index];
    const Rig& rig=fight.rigs[player.id];
    int lead=player.leadSide(),rear=sideStride-lead;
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
    auto upper=p.at[Elbow+rear]-p.at[Shoulder+rear],lower=p.at[Wrist+rear]-p.at[Elbow+rear];
    auto localTurn=[&](int bone) {
        auto local=[&](const Pose &pose,int side) {
            int child=bone+side;
            return pose.rotation[child-1].inverse()*pose.rotation[child];
        };
        return std::max(turn(local(q,lead),local(p,lead)),turn(local(q,rear),local(p,rear)));
    };
    bool rolled=index!=slot&&player.doll.active&&player.doll.rollTime>=0&&before.player[index].doll.rollTime<0;
    Peaks values{travel(Elbow+lead),travel(Wrist+lead),degrees(arm,forearm),travel(Knee+rear),travel(Ankle+rear),
                 travel(Elbow+rear),travel(Wrist+rear),degrees(upper,lower),travel(Knee+lead),travel(Ankle+lead),
                 localTurn(Elbow),localTurn(Wrist),float(rolled?tick:0),localTurn(Knee),localTurn(Ankle),jointsOver(player,rig,p),
                 trunkTurn(player,p,q),gap.press,gap.rears,gap.opposite};
    if(peaks) {
        for(size_t i=0;i<values.size();i++) {
            if(!std::isfinite(values[i])) return false;
            if(i>=values.size()-2) (*peaks)[i]=tick==1?values[i]:std::min((*peaks)[i],values[i]);
            else (*peaks)[i]=std::max((*peaks)[i],values[i]);
        }
        if(jump) for(int field:{0,5,1,6,3,8,4,9}) {
            double units=std::nearbyint(double(values[field])*10000);
            if(units>jump->tenThousandths)
                *jump={units,tick,index+1,field,travel(Shoulder+lead),travel(Root),
                       moves[player.move].name,reported?results[event.result]:""};
        }
        if(reported) std::printf("E\t%d\t%d\t%s\t%s\t%s\t%.4f\t%d\n",tick,index+1,moves[event.move].name,
            results[event.result],event.site==SiteCount?"":siteNames[event.site],event.damage,event.advantage);
        return std::isfinite(player.vitality)&&(!reported||std::isfinite(event.damage));
    }
    std::printf("%s,%d,%d,%d,%d,%d,%d,%u,%s,%s,%d,%d,%d,%d,%d,",drill.name,id+1,slot+1,tick,
        fight.frame,fight.freeze,index+1,unsigned(player.input),moves[player.move].name,boxing[player.punches.route].label,
        player.stateAge,player.stun,player.guardStun,int(freshJab(fight,index)),fight.winner);
    std::printf("%.4f,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%.5f,",player.vitality,player.balance,
        player.body.felt(),player.body.adrenaline,fight.separation(),player.pos.x,player.pos.z,player.velocity.x,player.velocity.z);
    std::printf("%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,",
        travel(Root),travel(Head),travel(Shoulder+lead),values[0],values[1],values[2],
        values[5],values[3],values[4],turn(q.rotation[Ankle+lead],p.rotation[Ankle+lead]),
        int(held),length(flat(ball(p)-ball(q)))*1000,clearance(lead),clearance(rear));
    if(reported) std::printf("%s,%s,%s,%.4f,%.4f,%.5f,%.5f,%.5f",results[event.result],moves[event.move].name,
        event.site==SiteCount?"":siteNames[event.site],event.damage,event.impulse,event.point.x,event.point.y,event.point.z);
    else std::printf(",,,,,,,");
    std::printf(",%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",
        values[6],values[7],values[8],values[9],values[10],values[11],int(values[12]),values[13],values[14],values[15],values[16],values[17],gap.rears,gap.opposite);
    return true;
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
        Pose shown[]={fight.displayPose(0),fight.displayPose(1)};
        auto gap=legGaps(fight,shown);
        for(int index:{slot,1-slot})
            if(!sample(drill,id,slot,tick,index,before,fight,shown[index],before.displayPose(index),gap)) return false;
    }
    return game.panel==Stepping;
}
using Script=std::array<std::array<uint16_t,2>,Exchange::capacity>;

bool readScript(CombatDrill& drill,Script& keys,bool piped) {
    FILE* file=piped?stdin:std::fopen("scenario.txt","r");
    if(!file) return false;
    bool ok=std::fscanf(file,"%f %d",&drill.gap,&drill.duration)==2&&drill.gap>=.61f&&drill.gap<=3.02f&&
        drill.duration>=1&&drill.duration<=Exchange::capacity;
    for(int tick=0;ok&&tick<drill.duration;tick++) for(auto& mask:keys[tick]) {
        unsigned word=0;
        ok=ok&&std::fscanf(file,"%u",&word)==1&&word<2048;
        mask=uint16_t(word);
    }
    if(!piped) std::fclose(file);
    return ok;
}

void header() {
    std::puts("drill,fighter,slot,tick,frame,freeze,player,input,move,route,age,stun,guard_stun,jab_next,winner,"
              "health,stamina,pain,adrenaline,gap_m,x_m,z_m,vx_m_s,vz_m_s,"
              "pelvis_mm,head_mm,shoulder_mm,elbow_mm,wrist_mm,flex_deg,rear_elbow_mm,knee_mm,ankle_mm,"
              "pivot_deg,plant,ball_mm,lead_clearance_mm,rear_clearance_mm,"
              "event,action,site,damage,impulse,contact_x_m,contact_y_m,contact_z_m,rear_wrist_mm,rear_flex_deg,lead_knee_mm,lead_ankle_mm,"
              "elbow_turn_deg,wrist_turn_deg,defender_roll_tick,knee_turn_deg,ankle_turn_deg,recovery_over_deg,trunk_turn_deg,throw_press_mm,rear_leg_gap_mm,rear_to_lead_mm");
}

enum class TrialMode {Scan,Record,Verify};
bool trial(const Rig (&rigs)[2],const char* name,int id,int slot,int rival,unsigned seed,TrialMode mode,const char* output,bool piped=false,
           const Tuning& tuning={},PeakJump* jump=nullptr) {
    CombatSession session;
    auto& game=session.game;
    std::copy_n(rigs,2,session.rigs);
    game.boot(session.rigs);
    game.trainingTuning=tuning;
    CombatDrill generated{name,1.68f,Exchange::capacity,{},{}};
    bool bots=std::string_view(name)=="bots",scripted=std::string_view(name).starts_with("pack-");
    Script keys{};
    if(scripted&&!readScript(generated,keys,piped)) return false;
    auto* drill=bots||scripted?&generated:findDrill(name);
    if(!drill||(drill->grapplerOnly&&id!=0)||unsigned(id)>1||unsigned(slot)>1||unsigned(rival)>1) return false;
    Game partner;
    game.lineup[slot]=id;
    game.lineup[1-slot]=rival;
    if(scripted) {
        game.spacing=drill->gap;
        game.reset(true);
    } else if(bots) {
        game.spacing=drill->gap;
        game.reset(true);
        game.dummy=partner.dummy=Spar;
        game.seed=seed^(slot?0:0x9e3779b9U);
        partner.seed=seed^(slot?0x9e3779b9U:0);
    } else {
        session.rehearse(*drill,id,slot);
        game.lineup[1-slot]=rival;
        game.reset(true);
    }
    int marker=0;
    float largest=0;
    Peaks peaks{};
    for(int tick=1;tick<=drill->duration;tick++) {
        if(scripted) game.tick(keys[tick-1][0],keys[tick-1][1]);
        else if(bots) {
            partner.fight=game.fight;
            game.tick(partner.opponent(0),0);
        } else if(session.advance(1./ticksPerSecond,0,0)!=1) return false;
        if(game.available!=tick) return false;
        auto& previous=game.past(1);
        auto& now=game.fight;
        if(now.serial-previous.serial>1+(now.trade.result!=Quiet)) return false;
        Pose shown[]={now.displayPose(0),now.displayPose(1)};
        auto gap=mode==TrialMode::Record?LegGaps{}:legGaps(now,shown);
        for(int player:{slot,1-slot}) {
            const Pose &p=shown[player];
            auto q=previous.displayPose(player);
            if(mode!=TrialMode::Record&&!sample(*drill,id,slot,tick,player,previous,now,p,q,gap,
                                              mode==TrialMode::Scan?&peaks:nullptr,jump)) return false;
            for(int limb:{0,sideStride}) {
                float travel=std::max(length(p.at[Knee+limb]-q.at[Knee+limb]),length(p.at[Elbow+limb]-q.at[Elbow+limb]));
                if(travel>largest) {largest=travel;marker=tick;}
            }
        }
    }
    if(mode==TrialMode::Scan) {
        std::printf("S\t%s\t%d\t%d\t%.4f\t%.4f",name,drill->duration,marker,game.fight.player[0].vitality,game.fight.player[1].vitality);
        for(float peak:peaks) std::printf("\t%.4f",peak);
        std::putchar('\n');
        return true;
    }
    auto take=game.exchange();
    take.marker=marker;
    std::vector<uint32_t> raw,replayed;
    if(!ExchangeFormat::write(take,raw)) return false;
    if(mode==TrialMode::Record) {
        FILE* stream=std::fopen(output,"wb");
        if(!stream) return false;
        bool complete=std::fwrite(raw.data(),sizeof(uint32_t),raw.size(),stream)==raw.size();
        return !std::fclose(stream)&&complete;
    }
    FILE* stream=std::fopen(output,"rb");
    if(!stream) return false;
    std::vector<uint32_t> stored(raw.size());
    bool complete=std::fread(stored.data(),sizeof(uint32_t),raw.size(),stream)==raw.size()&&std::fgetc(stream)==EOF;
    std::fclose(stream);
    Exchange loaded;
    if(!complete||stored!=raw||!ExchangeFormat::read(loaded,stored,session.rigs)) {
        std::fprintf(stderr,"Saved exchange differs from the requested trial\n");
        return false;
    }
    session.review(std::move(loaded),"Lab",0,1);
    session.command(Menu::Compare);
    auto preview=game.exchange();
    if(!ExchangeFormat::write(preview,replayed)||replayed!=raw) {
        std::fprintf(stderr,"Replay differs from recorded simulation\n");
        return false;
    }
    return true;
}

}

int main(int argc,char** argv) {
    if(argc==2&&std::string_view(argv[1])=="--catalog") {
        std::printf("%u %d\n",ExchangeFormat::version,Exchange::capacity);
        auto show=[](const CombatDrill& d,const char* family,const char* type="drill") {
            std::printf("%s %d %s %s %.9g",d.name,d.duration,family,type,d.gap);
            for(int slot:{0,1}) {
                std::array<uint16_t,2> preceding{};
                for(int tick=1;tick<=d.duration;++tick) {
                    auto pair=d.input(tick,slot);
                    if(pair!=preceding) std::printf(",%d:%d:%d:%d",slot,tick,pair[0],pair[1]);
                    preceding=pair;
                }
            }
            std::putchar('\n');
        };
        for(const auto& d:drills) show(d,d.grapplerOnly?"combat-grappler":"combat");
        for(const auto& d:movementDrills) show(d,d.grapplerOnly?"movement-grappler":"movement");
        const CombatDrill *next=exercises.data();
        for(const auto& move:moves) if(practiced(move.id)) for(int test=0;test<exerciseCount;test++,next++)
            show(*next,next->grapplerOnly?"move-grappler":"move",!isGrab(move.id)?"strike":
                 move.id==Clinch?"clinch":move.afterClinch?"follow":"throw");
        return 0;
    }
    bool verify=argc==8&&std::string_view(argv[1])=="--verify";
    bool single=verify||(argc==8&&std::string_view(argv[1])=="--trial");
    bool jumps=argc==2&&std::string_view(argv[1])=="--scan-jumps";
    bool scan=jumps||(argc==2&&std::string_view(argv[1])=="--scan");
    bool recordSet=argc==2&&std::string_view(argv[1])=="--record-set";
    bool verifySet=argc==2&&std::string_view(argv[1])=="--verify-set";
    bool throws=argc==4&&std::string_view(argv[1])=="--throws";
    if(!throws&&!scan&&!recordSet&&!verifySet&&!single&&(argc>2||(argc==2&&!findDrill(argv[1])))) {
        std::fprintf(stderr,"Choose a drill or omit the name to run all.\n");
        for(const auto& drill:drills) std::fprintf(stderr,"  %s\n",drill.name);
        for(const auto& drill:movementDrills) std::fprintf(stderr,"  %s\n",drill.name);
        return 1;
    }
    Rig rigs[2];
    if(!load("assets/grappler.rig",rigs[0])||!load("assets/striker.rig",rigs[1])) {
        std::fprintf(stderr,"Missing or incompatible combat measurements. Run from the project root.\n");
        return 1;
    }
    if(throws) {
        unsigned options[2]{};
        for(int i=0;i<2;i++) {
            std::string_view value=argv[i+2];
            auto last=value.data()+value.size();
            auto [end,error]=std::from_chars(value.data(),last,options[i]);
            if(end!=last||error!=std::errc{}) return 1;
        }
        if(!options[1]||options[1]>1024||options[0]>UINT32_MAX-(options[1]-1)) return 1;
        return throwTrials(rigs,options[0],int(options[1]))?0:2;
    }
    if(scan||recordSet||verifySet) {
        auto mode=scan?TrialMode::Scan:recordSet?TrialMode::Record:TrialMode::Verify;
        char name[64]{};
        int id,slot,rival;
        unsigned seed;
        for(int index=0;;++index) {
            Tuning tuning;
            int count=std::scanf("%63s",name);
            if(count==1&&std::string_view(name)=="edit") {
                int move=0;
                MoveNumbers parts{};
                if(std::scanf("%d %d %d %d %d",&move,&parts[0],&parts[1],&parts[2],&parts[3])!=5||move<=Idle||move>=MoveCount||!isStrike(Move(move))) return 1;
                if(!sound(Move(move),parts)) return 1;
                tuning.edits[move]=editTo(Move(move),parts);
                if(std::scanf("%63s",name)!=1) return 1;
            }
            if(count==EOF) break;
            count+=std::scanf("%d %d %d %u",&id,&slot,&rival,&seed);
            char file[48];
            std::snprintf(file,sizeof(file),"take-%d.bin",index);
            if(verifySet) header();
            PeakJump jump{};
            if(count!=5||!trial(rigs,name,id,slot,rival,seed,mode,file,true,tuning,jumps?&jump:nullptr)) {
                std::fprintf(stderr,"Trial failed for %s at index %d\n",name,index);
                return 2;
            }
            if(jumps) {
                if(jump.tick) std::printf("J\t%d\t%d\t%d\t%.4f\t%.4f\t%.4f\t%s\t%s\n",
                    jump.tick,jump.player,jump.field,jump.tenThousandths/10000,jump.shoulder,jump.pelvis,jump.move,jump.event);
                else std::puts("J");
            }
            if(verifySet) std::putchar(0);
        }
        return std::ferror(stdin)||std::fflush(stdout)||std::ferror(stdout)?1:0;
    }
    header();
    if(single) {
        unsigned options[4]{};
        for(int i=0;i<4;i++) {
            std::string_view arg=argv[3+i];
            auto end=arg.data()+arg.size();
            auto [ptr,error]=std::from_chars(arg.data(),end,options[i]);
            if(ptr!=end||error!=std::errc{}||(i<3&&options[i]>1)) return 1;
        }
        TrialMode mode=verify?TrialMode::Verify:TrialMode::Record;
        return trial(rigs,argv[2],options[0],options[1],options[2],options[3],mode,argv[7])&&!std::fflush(stdout)&&!std::ferror(stdout)?0:2;
    }
    auto trials=argc==2?std::span(findDrill(argv[1]),1):std::span(drills,std::size(drills));
    for(const auto& drill:trials) {
        for(int id:{0,1}) for(int slot:{0,1}) if(!run(drill,id,slot,rigs)) {
            std::fprintf(stderr,"Incomplete trace in %s for Fighter %d in P%d\n",drill.name,id+1,slot+1);
            return 2;
        }
    }
    return std::fflush(stdout)||std::ferror(stdout)?1:0;
}
