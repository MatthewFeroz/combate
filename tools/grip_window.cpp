#include "Body.cpp"
#include "Contact.cpp"
#include "Deform.cpp"
#include "Fall.cpp"
#include "Hud.hpp"
#include <fstream>
#include <string>

namespace fl {
static std::string labels;
void Canvas::label(std::string_view word,float,float,float,Color,Font,float,float) {
    if(!labels.empty()) labels+=' ';
    labels+=word;
}
void Canvas::quad(Point,Point,Point,Point,Color,Color,Point,Point) {}
void Canvas::rect(float,float,float,float,Color,float) {}
void Canvas::line(Point,Point,float,Color) {}
void Canvas::circle(Point,float,float,Color,int) {}
float Canvas::measure(std::string_view,float,Font,float) const {return 0;}
Point Camera::project(Vec,const Canvas &) const {return {};}

static std::string trial;
static int tick,attempts[2];
static bool unsupportedSeen[2];
static bool observeGrip(const Fight &fight,int index,Vec &point,bool &unsupported) {
    bool caught=secureGrip(fight,index,point,unsupported);
    unsupportedSeen[index]|=unsupported;
    const auto &a=fight.player[index],&b=fight.player[1-index];
    const auto &rig=fight.rigs[a.id];
    auto pose=fight.displayPose(index);
    auto zones=gripClothing(b,fight.displayPose(1-index));
    float support=-10;
    for(int foot:{0,1}) if(a.feet[foot].grounded()) {
        Vec delta=b.pos+b.velocity*(4.f/ticksPerSecond)-pose.at[Ankle+foot*sideStride];
        support=std::max(support,.78f*(rig.span(Hip,Knee)+rig.span(Knee,Ankle))-length(flat(delta)));
    }
    std::fprintf(stderr,"%s,%d,%d,%d,%s,%d,%.3f,%.4f,%.4f,%.2f",trial.c_str(),tick,index+1,
        ++attempts[index],moves[a.move].name,a.stateAge,fight.separation(),a.forward.z,dot(a.forward,unit(b.pos-a.pos)),support*1000);
    for(int side:{a.leadSide(),sideStride-a.leadSide()}) {
        auto contact=fingerContact(handShape(rig,pose,side!=0),zones,-a.forward);
        float span=rig.span(Shoulder+side,Elbow+side)+rig.span(Elbow+side,Wrist+side);
        std::fprintf(stderr,",%d,%.2f,%.2f,%.4f",contact.digits,1000*contact.gap,
            500*length(rig.handAxis(side)),length(pose.at[Wrist+side]-pose.at[Shoulder+side])/span);
    }
    std::fprintf(stderr,",%d\n",caught);
    return caught;
}
}

#define secureGrip observeGrip
#include "Fight.cpp"
#undef secureGrip
#include "Footwork.cpp"
#include "Game.cpp"
#include "Impact.cpp"
#include "Motion.cpp"
#include "Pose.cpp"
#include "SupportMesh.cpp"
#include "Hud.cpp"

namespace {
using namespace fl;
Rig models[2];
Game game;
Canvas canvas{};
struct Input {int from,to,keys;};
using Script=std::initializer_list<Input>;
int keysAt(Script script,int t) {
    int mask=0;
    for(auto input:script) if(t>=input.from&&t<=input.to) mask|=input.keys;
    return mask;
}
struct Times {int grip=0,claim=0,post=0,escape=0,first=0,last=0;bool feedback=true;};
Times run(std::string name,float distance,int end,Script top,Script bottom={},int slot=0,int id=0,bool cpu=false,bool mirror=false,Mode mode=Versus) {
    trial=name;
    game.mode=mode;
    game.twoPlayers=slot==1;
    game.lineup[slot]=id;
    game.lineup[1-slot]=mirror?id:1-id;
    game.head=game.available=0;
    game.seed=266;
    auto &f=game.fight;
    f.reset(models,distance,game.lineup);
    unsupportedSeen[0]=unsupportedSeen[1]=false;
    Times times;
    for(tick=1;tick<=end;tick++) {
        int a=facingKeys(keysAt(top,tick),slot==0),b=facingKeys(keysAt(bottom,tick),slot==1);
        if(cpu&&f.pin.owner>=0) b=game.opponent();
        int serial=f.serial;
        attempts[0]=attempts[1]=0;
        game.remember();
        f.tick(slot?b:a,slot?a:b);
        const auto &p=f.pin;
        const auto &owner=f.player[slot],&down=f.player[1-slot];
        auto event=serial==f.serial?Quiet:f.last.result;
        labels.clear();
        readout(canvas,game);
        if(event==Miss&&isGrab(f.last.move)&&f.last.attacker==slot) {
            bool unsupported=unsupportedSeen[slot];
            times.feedback&=unsupported==f.last.unsupported&&labels.find(unsupported?"NO STABLE FOOTING":"NO GRIP")!=std::string::npos;
            unsupportedSeen[slot]=false;
        }
        if(f.canPin(slot)) {
            if(!times.first) times.first=tick+1;
            times.last=tick+1;
        }
        if(f.tie.owner==slot&&!times.grip) times.grip=tick;
        if(p.owner==slot&&!times.claim) times.claim=tick;
        if(p.posted&&!times.post) times.post=tick;
        if(event==Broken&&down.doll.rollTime>=0) times.escape=tick;
        std::printf("%s,%d,%.2f,%d,%d,%d,%d,%s,%d,%d,%d,%s,%s,%d,%d,%.3f,%.2f,%.2f,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.3f,%s\n",
            name.c_str(),tick,distance,slot+1,id,a,b,moves[owner.move].name,owner.stateAge,owner.buffer,
            f.freeze,results[event],moves[f.tie.move].name,f.tie.age,down.doll.active,down.doll.ground,
            down.doll.brace,down.vitality,f.canPin(slot),p.age,p.lane,p.bridgeAge,p.posted,p.escaping,
            p.pressure,owner.balance,down.balance,down.doll.rollTime,labels.c_str());
    }
    return times;
}
}
static int groundChecks() {
    game.mode=Lab;
    game.twoPlayers=true;
    int errors=0;
    std::puts("pair,slot,move,brace,mode,land,first_k,last_k,first_cue,last_cue,last_roll_cue,last_pin_cue,cue_errors,start,hit,site,damage,shown_adv,actual_adv,free_a,free_b,roll,attacks,repeat_hp");
    for(int id:{0,1}) for(int rid:{0,1}) for(int slot:{0,1}) for(auto move:{FootSweep,Trip,Sasae}) for(int braced:{0,1}) {
        game.lineup[slot]=id;
        game.lineup[1-slot]=rid;
        auto advance=[&](Fight &f,int a,int b){
            int p=facingKeys(a,!slot),q=facingKeys(b,slot);
            f.tick(slot?q:p,slot?p:q);
        };
        Fight start;
        start.reset(models,.72f,game.lineup);
        int land=0;
        for(int i=1;i<=125;i++) {
            int a=i==1?(move==Trip?Throw:moves[move].keys):i==23&&move==Trip?Throw:0;
            advance(start,a,braced&&start.player[1-slot].doll.active?Guard:0);
            if(start.last.result==Thrown){land=i;break;}
        }
        if(!land){std::fprintf(stderr,"no landing %d%d P%d %s\n",id+1,rid+1,slot+1,moves[move].name);errors++;continue;}
        for(std::string mode:{"neutral","early-roll","quick-rise","delay","chase","chase-j","roll-vs-k","late-k","out","spam-j","spam-k","roll-after"}) {
            auto &f=game.fight;
            f=start;
            auto &p=f.player[slot],&q=f.player[1-slot];
            int first=0,last=0,cue=0,end=0,roll=0,pin=0,bad=0,activation=0,hit=0,adv=0,freeA=0,freeB=0,escaped=0,hits=0;
            Site site=SiteCount;
            float damage=0,total=0;
            bool spam=mode=="spam-j"||mode=="spam-k"||mode=="roll-after";
            bool clock=mode=="neutral"||mode=="early-roll"||mode=="quick-rise"||mode=="delay";
            for(tick=1;tick<=192;tick++) {
                if(clock&&tick<=105&&q.doll.active) {
                    labels.clear();
                    readout(canvas,game);
                    bool visible=labels.find(" KICK")!=std::string::npos;
                    bool visibleRoll=labels.find(" ROLL")!=std::string::npos;
                    if(visibleRoll) roll=tick;
                    if(labels.find(" PIN")!=std::string::npos) pin=tick;
                    if(visible){if(!cue) cue=tick;end=tick;}
                    Fight branch=f;
                    advance(branch,Kick,0);
                    bool legal=branch.player[slot].downKick();
                    if(legal){if(!first) first=tick;last=tick;}
                    if(visible!=legal||visibleRoll!=q.doll.canRoll()) bad++;
                }
                int a=0,b=0;
                if(mode=="early-roll"&&(tick==1||tick==3)) b=Left;
                if(mode=="quick-rise") b=Left;
                if(mode=="delay"&&tick<=30) b=Duck;
                if(mode=="roll-vs-k"&&(tick==15||tick==17)) b=Left;
                if(mode=="roll-after"&&hits&&!escaped&&tick%2) b=Left;
                if(!clock&&!spam) {
                    int at=mode=="late-k"?49:mode=="out"?55:24;
                    a=tick<at?(mode=="out"?Left:mode=="late-k"?0:Right):tick==at?(mode=="chase-j"?Low:Kick):0;
                }
                if(spam&&tick%2&&!freeB) a=mode=="spam-k"?Kick:Low;
                if(!f.freeze&&!p.remaining()&&(!hit?clock:true)&&!freeA) freeA=tick;
                int serial=f.serial;
                float hp=q.vitality;
                bool could=!f.freeze&&!q.remaining()&&(!q.doll.active||q.doll.ground>=riseTime);
                advance(f,a,b);
                if(!activation&&p.downKick()) activation=tick;
                if(q.doll.rollTime>=0&&!escaped) escaped=tick;
                if(could&&!freeB) freeB=tick;
                if(f.serial!=serial&&f.last.attacker==slot&&f.last.result==Hit) {
                    if(!hit) {hit=tick;adv=f.last.advantage;site=f.last.site;damage=hp-q.vitality;freeA=0;}
                    total+=hp-q.vitality;
                    hits++;
                }
                if(freeB&&(freeA||spam)) break;
                if(f.winner>=0) break;
            }
            int shown=clock?start.last.advantage:adv;
            int actual=freeA&&freeB?freeB-freeA:0;
            std::printf("%d%d,%d,%s,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%.4f,%d,%d,%d,%d,%d,%d,%.4f\n",
                id+1,rid+1,slot+1,moves[move].name,braced,mode.c_str(),land,first,last,cue,end,roll,pin,bad,activation,hit,
                site==SiteCount?"-":siteNames[site],damage,shown,actual,freeA,freeB,escaped,hits,total);
            if(bad||!freeB||(mode=="neutral"&&actual!=shown)||((mode=="chase"||mode=="chase-j"||mode=="late-k")&&hit&&actual!=shown)) errors++;
        }
    }
    std::fprintf(stderr,"%d ground failures\n",errors);
    return errors?5:0;
}
int main(int argc,char **argv) {
    for(int id:{0,1}) {
        std::ifstream file(id?"assets/striker.rig":"assets/grappler.rig",std::ios::binary);
        if(!file.read(reinterpret_cast<char*>(&models[id]),sizeof(Rig))||file.peek()!=EOF) return 2;
    }
    if(argc==2&&std::string(argv[1])=="--ground") return groundChecks();
    std::puts("case,tick,start_m,top_slot,top_id,top_keys,bottom_keys,move,age,buffer,freeze,event,tie,tie_age,fall,ground,brace,hp,can_pin_next,pin_age,lane,bridge_age,posted,escaping,pressure,top_balance,bottom_balance,roll_time,hud");
    std::fprintf(stderr,"case,tick,slot,attempt,move,age,distance_m,forward_z,cos_heading,support_margin_mm,lead_digits,lead_gap_mm,lead_limit_mm,lead_reach,rear_digits,rear_gap_mm,rear_limit_mm,rear_reach,secure\n");
    for(auto move:{Clinch,FootSweep,Sasae}) {
        std::string prefix=std::string(moves[move].name)+"-";
        int keys=moves[move].keys;
        for(int slot:{0,1}) for(int id:{0,1})
            run(prefix+std::to_string(slot+1)+std::to_string(id),.72f,78,{{1,1,keys}},{},slot,id);
        if(move!=Sasae) run(prefix+"90cm",.90f,26,{{1,1,keys}});
        int edge=move==Clinch?97:move==FootSweep?96:91;
        for(int cm:{edge-1,edge,edge+1}) run(prefix+std::to_string(cm)+"cm",cm*.01f,23,{{1,1,keys}});
        run(prefix+"100cm",1.f,26,{{1,1,keys}});
        run(prefix+"far",1.22f,25,{{1,1,keys}});
        run(prefix+"guard",.80f,78,{{1,1,keys}},{{1,78,Guard}});
        run(prefix+"retreat",.80f,32,{{1,1,keys}},{{1,32,Left}});
        run(prefix+"lateral",.80f,32,{{1,1,keys}},{{1,32,Far}});
        run(prefix+"held",.80f,90,{{1,1,keys},{1,90,Throw}});
    }
    constexpr int sweep=Right|Throw;
    run("simultaneous",.72f,30,{{1,1,sweep}},{{1,1,sweep}});
    run("same-rig-tie",.72f,30,{{1,1,Throw}},{{1,1,Throw}},0,0,false,true);
    run("late-reach",.72f,30,{{1,1,sweep}},{{10,10,Throw}});
    run("practice",.80f,50,{{1,1,sweep}},{},0,0,false,false,Lab);
    run("practice-far",1.22f,25,{{1,1,sweep}},{},0,0,false,false,Lab);
    run("close-no-brace",.80f,80,{{1,1,sweep}});
    auto turn=run("turn-brace",.80f,100,{{1,1,Left|Throw}},{{47,100,Guard}});
    if(!turn.first) return 3;
    int turnBridge=turn.first+Pin::entry+14;
    run("turn-post",.80f,125,{{1,1,Left|Throw},{turn.first,turn.first,Throw},{turn.first,125,Guard},{turnBridge+15,125,Far}},
        {{47,turn.first-1,Guard},{turnBridge,turnBridge,Throw|Far}});
    run("buffer",.72f,70,{{1,1,Throw},{8,8,sweep}});
    run("repress",.72f,70,{{1,1,Throw},{23,23,Throw}});
    run("held-direction",.72f,62,{{1,62,Throw},{23,62,Right}});
    auto baseline=run("open",.80f,100,{{1,1,sweep}},{{32,100,Guard}});
    if(!baseline.first||!baseline.grip) return 3;
    for(int delay:{8,9}) run("break-"+std::to_string(delay),.80f,60,{{1,1,sweep}},
        {{baseline.grip+delay,baseline.grip+delay,Throw}});
    int claim=baseline.first,settled=claim+Pin::entry,bridgeTick=settled+14;
    int deadline=bridgeTick+Pin::bridgeFrames-1,end=claim+Pin::limit+1;
    int failures=0;
    auto check=[&](bool ok){
        if(!ok) {
            std::fprintf(stderr,"Check failed in %s\n",trial.c_str());
            failures++;
        }
    };
    for(int t:{claim-10,claim-9,claim,baseline.last,baseline.last+1}) {
        auto result=run("claim-"+std::to_string(t),.80f,std::max(t,claim)+4,{{1,1,sweep},{t,t,Throw}},{{32,100,Guard}});
        check(result.claim==(t<claim-9||t>baseline.last?0:std::max(t,claim)));
    }
    run("roll-priority",.80f,claim+3,{{1,1,sweep},{claim,claim,Throw}},{{32,claim-1,Guard},{claim,claim,Far}});
    run("held-claim",.80f,settled+4,{{1,1,sweep},{claim,settled+4,Throw}},{{32,claim-1,Guard}});
    auto pin=[&](const char *name,int from,int to,int keys,int lane=Far,int bridge=0,int release=0,bool cpu=false) {
        if(!bridge) bridge=bridgeTick;
        return run(name,.80f,end,{{1,1,sweep},{claim,claim,Throw},{claim,end,Guard},{from,to,keys},{release,release,Throw}},
            {{32,claim-1,Guard},{bridge,bridge,Throw|lane}},0,0,cpu);
    };
    run("loose",.80f,end,{{1,1,sweep},{claim,claim,Throw}},{{32,claim-1,Guard}});
    pin("pressure",0,0,0,Far,end+1);
    pin("release",0,0,0,Far,end+1,settled+3);
    pin("quick",claim,end,Far,Far,settled-1);
    pin("first-settled",settled,end,Far,Far,settled);
    check(pin("space",0,0,0).escape==deadline);
    check(pin("wrong",claim,end,Near).escape==deadline);
    check(pin("early",claim,end,Far).post==deadline);
    pin("250ms",bridgeTick+15,end,Far);
    run("late-guard",.80f,deadline+2,{{1,1,sweep},{claim,claim,Throw},{deadline,deadline,Guard|Far}},{{32,claim-1,Guard},{bridgeTick,bridgeTick,Throw|Far}});
    check(pin("lift",bridgeTick,deadline-1,Far).escape==deadline);
    check(pin("near",bridgeTick+12,end,Near,Near).post==deadline);
    pin("both",bridgeTick,end,Far|Near);
    auto repeat=run("repeat",.80f,end,{{1,1,sweep},{claim,claim,Throw},{claim,end,Guard},{bridgeTick,deadline,Far},{deadline+2,end,Near}},
        {{32,claim-1,Guard},{bridgeTick,bridgeTick,Throw|Far},{deadline+2,deadline+2,Throw|Near}});
    check(repeat.post==deadline&&repeat.escape==deadline+1+Pin::bridgeFrames);
    run("cpu-repeat",.80f,end,{{1,1,sweep},{claim,claim,Throw},{claim,end,Guard},{bridgeTick,deadline,Far},{deadline+1,end,Near}},
        {{32,claim-1,Guard}},0,0,true);
    pin("cpu",0,0,0,Far,0,0,true);
    run("direction-only",.80f,deadline+2,{{1,1,sweep},{claim,claim,Throw},{bridgeTick,end,Far}},{{32,claim-1,Guard},{bridgeTick,bridgeTick,Throw|Far}});
    auto last=pin("deadline",deadline,deadline,Far);
    check(last.post==deadline);
    auto late=pin("late",deadline+1,end,Far);
    check(late.escape==deadline);
    for(int id:{0,1}) for(int rival:{0,1}) for(int slot:{0,1}) {
        bool same=id==rival;
        std::string pair=std::to_string(id+1)+std::to_string(rival+1)+"-p"+std::to_string(slot+1);
        for(auto move:{Clinch,FootSweep,Sasae}) {
            int keys=moves[move].keys;
            std::string name="edge-"+pair+"-"+moves[move].name+"-";
            for(int cm=85;cm<=108;cm++) check(run(name+std::to_string(cm),cm/100.f,25,{{1,1,keys}},{},slot,id,false,same,Lab).feedback);
            auto far=run(name+"far",1.4f,25,{{1,1,keys}},{},slot,id,false,same,Lab);
            check(far.feedback&&!far.grip);
            auto guard=run(name+"guard",.80f,25,{{1,1,keys}},{{1,25,Guard}},slot,id,false,same,Lab);
            check(guard.feedback&&guard.grip);
            check(run(name+"duck",.80f,25,{{1,1,keys}},{{1,25,Duck}},slot,id,false,same,Lab).feedback);
            auto retreat=run(name+"retreat",.80f,25,{{1,1,keys}},{{1,25,Left}},slot,id,false,same,Lab);
            check(retreat.feedback&&!retreat.grip);
            check(run("retry-"+name,.80f,91,{{1,1,keys},{61,61,keys}},{{1,91,Left}},slot,id,false,same,Lab).feedback);
        }
        auto open=run("pin-open-"+pair,.72f,110,{{1,1,sweep}},{},slot,id,false,same);
        check(open.first&&open.grip);
        if(!open.first) continue;
        int pinAt=open.first,bridge=pinAt+Pin::entry+10,resolve=bridge+Pin::bridgeFrames-1;
        for(int lane:{Near,Far}) {
            std::string name="post-"+pair+"-"+(lane==Near?"near-":"far-");
            for(int delay:{-1,0,15,17,18,20,22,23,24}) {
                auto x=run(name+std::to_string(delay),.72f,resolve+3,
                    {{1,1,sweep},{pinAt,pinAt,Throw},{pinAt,resolve+3,Guard},{bridge+delay,resolve+3,lane}},
                    {{bridge,bridge,Throw|lane}},slot,id,false,same);
                if(delay<Pin::bridgeFrames) check(x.post==resolve&&!x.escape);
                else check(x.escape==resolve&&!x.post);
            }
            int other=lane==Far?Near:Far;
            auto again=run(name+"again",.72f,resolve+Pin::bridgeFrames+4,
                {{1,1,sweep},{pinAt,pinAt,Throw},{pinAt,resolve+Pin::bridgeFrames+4,Guard},
                 {bridge,resolve,lane},{resolve+1,resolve+Pin::bridgeFrames+4,other}},
                {{bridge,bridge,Throw|lane},{resolve+2,resolve+2,Throw|other}},slot,id,false,same);
            check(again.post==resolve&&again.escape==resolve+1+Pin::bridgeFrames);
            auto wrong=run(name+"wrong",.72f,resolve+1,
                {{1,1,sweep},{pinAt,pinAt,Throw},{pinAt,resolve+1,Guard|other}},{{bridge,bridge,Throw|lane}},slot,id,false,same);
            check(wrong.escape==resolve&&!wrong.post);
        }
    }
    return failures?4:0;
}
