#include "Game.hpp"
#include "Motion.hpp"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace fl;

namespace {
using Keys=uint16_t;

Rig rigs[2];
int problems=0;
bool clipInputs=false;

std::string text(const char *format,...) {
    char data[320];
    va_list arguments;
    va_start(arguments,format);
    std::vsnprintf(data,sizeof data,format,arguments);
    va_end(arguments);
    return data;
}
void problem(const std::string &message) {
    static std::mutex guard;
    std::lock_guard lock(guard);
    std::fprintf(stderr,"frame_data: %s\n",message.c_str());
    problems++;
}
bool loadRig(const char *path,Rig &rig) {
    std::FILE *file=std::fopen(path,"rb");
    if(!file) return false;
    bool complete=std::fread(&rig,sizeof rig,1,file)==1&&std::fgetc(file)==EOF;
    std::fclose(file);
    return complete;
}

struct Row {std::string label,value,tone,sub;};
struct Card {
    std::string slug,name,context;
    std::vector<Keys> input;
    std::vector<Row> timings={},details={};
    std::vector<std::string> notes={};
};
struct Group {
    std::string id,title;
    std::vector<Card> cards={};
};

constexpr const char *fighterNames[]={"Grappler","Striker"};
constexpr const char *levels[]={"High","Mid","Low","Grab"};
constexpr const char *tokens[]={"Back","Forward","Far","Near","Guard","Crouch","Jab","Cross","Low","Kick","Throw"};
constexpr const char *gamepad[]={"Left","Right","Up","Down","RB or RT","LT","X","Y","A","B","LB"};
constexpr Keys buttons[]={Low,Throw,Jab,Cross,Kick};
constexpr Keys finishes[]={Right,Left,Low,Jab};
static_assert(std::size(fighterNames)==std::size(athletes));
static_assert(std::size(tokens)==std::size(keyboardNames[Single])&&std::size(tokens)==std::size(gamepad));
static_assert([] {
    int mask=0;
    for(Keys key:buttons) mask|=key;
    return mask==attacks;
}(),"Add the new attack input to the frame guide");

std::string slugOf(std::string name) {
    for(char &letter:name) letter=letter==' '?'-':char(std::tolower(static_cast<unsigned char>(letter)));
    return name;
}
std::string lower(std::string name) {
    for(char &letter:name) letter=char(std::tolower(static_cast<unsigned char>(letter)));
    return name;
}
std::string signedFrames(int value) {return value?text("%+d",value):"0";}
const char *tone(int advantage) {return advantage>0?"plus":advantage<0?"minus":"even";}
std::string span(int low,int high) {return low==high?"":text("%s to %s",signedFrames(low).c_str(),signedFrames(high).c_str());}
int centimeters(float meters) {return int(std::lround(meters*100));}

Keys command(Move move) {
    return Keys(moves[move].keys|moves[move].afterClinch);
}
bool punches(Route goal,Route from,std::vector<Keys> &sequence) {
    if(size_t(from)>=std::size(boxing)||sequence.size()>std::size(boxing)) return false;
    if(from==goal) return true;
    const PunchStep &step=boxing[from];
    for(auto [next,key]:{std::pair{step.jab,Keys(Jab)},std::pair{step.cross,Keys(Cross)}}) {
        if(next==Unlinked) continue;
        sequence.push_back(key);
        if(punches(goal,next,sequence)) return true;
        sequence.pop_back();
    }
    return false;
}
struct Timing {int startup,active,recovery,total;};
Timing timing(int id,Move move,Route route) {
    Fighter fighter;
    fighter.id=id;
    fighter.punches.route=route;
    return {fighter.start(move),moves[move].active,moves[move].recovery,fighter.duration(move)};
}

struct Report {int tick;Impact impact;};
struct Film {
    std::string name;
    int id=0;
    float gap=0;
    std::vector<Keys> keys={};
    std::vector<Report> reports={};
};
thread_local std::vector<Film> reel;
thread_local Film *filming=nullptr;
void shoot(int owner,const std::string &slug) {
    reel.push_back({text("%d-%s",owner+1,slug.c_str())});
    filming=&reel.back();
}
template<class Run> auto film(int owner,const std::string &slug,Run run) {
    shoot(owner,slug);
    auto result=run();
    filming=nullptr;
    return result;
}
struct Bout {
    Fight fight;
    int tick=0;
    std::vector<Report> reports;
    Bout(int id,float gap) {
        fight.reset(rigs,gap,id==1);
        if(filming) {filming->id=id;filming->gap=gap;filming->keys.clear();}
    }
    size_t step(Keys first,Keys second) {
        size_t seen=reports.size();
        int serial=fight.serial;
        if(filming) filming->keys.insert(filming->keys.end(),{first,second});
        fight.tick(first,second);
        tick++;
        if(fight.serial!=serial) reports.push_back({tick,fight.last});
        return seen;
    }
};
bool ready(const Fighter &fighter) {
    return fighter.move==Idle&&!fighter.stun&&!fighter.guardStun&&
        (!fighter.doll.active||(fighter.vitality>0&&fighter.doll.ground>=riseTime));
}
bool landed(Result result) {return result==Hit||result==Counter||result==Knockout;}
bool guarded(Result result) {return result==Blocked||result==Crushed;}

using Script=std::function<Keys(const Bout &)>;
Script taps(std::vector<Keys> sequence) {
    return [sequence](const Bout &bout) {
        return Keys(bout.tick%2==0&&bout.tick/2<int(sequence.size())?sequence[bout.tick/2]:0);
    };
}
Script clinchChoice(Keys choice) {
    return [choice,chosen=false](const Bout &bout) mutable {
        if(bout.tick==0) return command(Clinch);
        if(chosen||bout.fight.tie.owner!=0||bout.fight.tie.move!=Clinch) return Keys(0);
        chosen=true;
        return choice;
    };
}

struct Outcome {
    Result result=Quiet;
    Impact impact;
    int frame=0,hitstop=0,measured=0,landedPunches=0,moveStart=0;
    float stringDamage=0;
    bool settled=false,released=false;
};
Outcome exchange(int id,float gap,Script attack,Keys defend,Move move,Route route,int patience,bool settle) {
    Bout bout(id,gap);
    Outcome outcome;
    int acts[2]={0,0};
    const Fighter &source=bout.fight.player[0],&target=bout.fight.player[1];
    while(bout.tick<700) {
        size_t seen=bout.step(attack(bout),defend);
        if(!outcome.moveStart&&source.move==move&&source.punches.route==route) {
            outcome.moveStart=bout.tick-source.stateAge+1;
            outcome.released=bout.fight.tie.owner<0;
        }
        for(size_t index=seen;index<bout.reports.size();index++) {
            const Impact &impact=bout.reports[index].impact;
            if(impact.attacker!=0||(!landed(impact.result)&&!guarded(impact.result))) continue;
            if(impact.damage>0) {outcome.stringDamage+=impact.damage;outcome.landedPunches++;}
            if(outcome.result!=Quiet||impact.move!=move||impact.route!=route) continue;
            outcome.result=impact.result;
            outcome.impact=impact;
            outcome.frame=int(source.contactAge)+1;
            outcome.hitstop=bout.fight.freeze;
            if(source.start(move)!=timing(id,move,route).startup)
                problem(text("%s startup differs in play for %s",moves[move].name,fighterNames[id]));
        }
        if(bout.fight.winner>=0) return outcome;
        if(outcome.result!=Quiet) {
            if(!settle) return outcome;
            for(int index:{0,1}) if(!acts[index]&&!bout.fight.freeze&&ready(bout.fight.player[index])) acts[index]=bout.tick+1;
            if(acts[0]&&acts[1]) {
                outcome.measured=acts[1]-acts[0];
                outcome.settled=true;
                return outcome;
            }
        } else if(bout.tick>=patience&&bout.fight.tie.owner<0&&ready(source)&&ready(target)) return outcome;
    }
    return outcome;
}

struct Range {
    int count=0,first=0,last=0,low=0,high=0;
    float least=0,most=0;
    void add(int gap,int advantage,float damage) {
        if(!count) {first=gap;low=high=advantage;least=most=damage;}
        last=gap;
        low=std::min(low,advantage);high=std::max(high,advantage);
        least=std::min(least,damage);most=std::max(most,damage);
        count++;
    }
    int holes() const {return count?last-first+1-count:0;}
};
struct Lab {
    Game game;
    int nearest=0,farthest=0;
    float gaps[MoveCount]={};
    void measure() {
        game.boot(rigs);
        for(Menu direction:{Menu::Closer,Menu::Farther}) {
            int previous=-1;
            for(int presses=0;presses<400&&centimeters(game.spacing)!=previous;presses++) {
                previous=centimeters(game.spacing);
                game.command(direction);
            }
            (direction==Menu::Closer?nearest:farthest)=centimeters(game.spacing);
        }
        for(size_t move=Idle+1;move<std::size(studyCommands);move++) {
            game.command(studyCommands[move]);
            gaps[move]=game.studySpacing;
        }
    }
    float studyGap(Move move) const {return gaps[move];}
} lab;

struct StrikePlan {
    int id;
    Move move;
    Route route;
    std::vector<Keys> sequence;
    float gap;
};
struct Sweep {
    Range hit,nonlethal,block,crouch;
};
Keys properGuard(const StrikePlan &plan,const Script &attack,int patience) {
    for(Keys guard:{Keys(Guard),Keys(Duck|Guard)})
        if(guarded(exchange(plan.id,plan.gap,attack,guard,plan.move,plan.route,patience,false).result)) return guard;
    return 0;
}
std::atomic<int> idle=std::max(1,int(std::thread::hardware_concurrency()/2))-1;
template<class Make> auto parallel(int count,const Make &make) {
    std::vector<decltype(make(0))> results(count);
    std::vector<std::thread> helpers;
    std::atomic<int> next=0;
    auto claim=[&](const auto &before) {
        for(int index;(index=next++)<count;) {
            before();
            results[index]=make(index);
        }
    };
    claim([&] {
        while(next<count) {
            if(idle--<=0) {idle++;return;}
            helpers.emplace_back([&] {claim([] {});idle++;});
        }
    });
    idle++;
    for(std::thread &helper:helpers) helper.join();
    idle--;
    return results;
}
Sweep sweep(const StrikePlan &plan,Keys guard) {
    Sweep result;
    if(clipInputs) return result;
    Script attack=taps(plan.sequence);
    int patience=2*int(plan.sequence.size());
    auto against=[&](Keys defend,int first,int last) {
        return parallel(last-first+1,[&](int step) {
            return exchange(plan.id,(first+step)*.01f,attack,defend,plan.move,plan.route,patience,false);
        });
    };
    int gap=lab.nearest;
    for(const Outcome &clean:against(0,lab.nearest,lab.farthest)) {
        if(landed(clean.result)) {
            result.hit.add(gap,clean.impact.advantage,clean.impact.damage);
            if(clean.result!=Knockout) result.nonlethal.add(gap,clean.impact.advantage,clean.impact.damage);
        }
        gap++;
    }
    gap=lab.nearest;
    if(guard) for(const Outcome &covered:against(guard,lab.nearest,lab.farthest)) {
        if(guarded(covered.result)) result.block.add(gap,covered.impact.advantage,0);
        gap++;
    }
    gap=result.hit.first;
    if(result.hit.count) for(const Outcome &low:against(Duck,result.hit.first,result.hit.last)) {
        if(landed(low.result)) result.crouch.add(gap,low.impact.advantage,low.impact.damage);
        gap++;
    }
    return result;
}
void timingRows(Card &card,Timing frames) {
    card.timings.push_back({"Startup",text("%d",frames.startup),"startup",""});
    card.timings.push_back({"Active",text("%d-%d",frames.startup+1,frames.startup+frames.active),"active",text("%d F",frames.active)});
    card.timings.push_back({"Recovery",text("%d",frames.recovery),"recovery",""});
    card.timings.push_back({"Total",text("%d",frames.total),"",""});
}
int advantage(const Outcome &outcome,const char *label,const Card &card,int id) {
    if(outcome.settled&&outcome.measured!=outcome.impact.advantage)
        problem(text("%s %s for %s: engine %+d, played out %+d",card.name.c_str(),label,fighterNames[id],outcome.impact.advantage,outcome.measured));
    return outcome.settled?outcome.measured:outcome.impact.advantage;
}
void strikeRows(Card &card,const StrikePlan &plan,const Script &attack,int patience,const Sweep *ranges,const char *sampleNote) {
    const Action &action=moves[plan.move];
    Outcome hit=film(plan.id,card.slug,[&] {return exchange(plan.id,plan.gap,attack,0,plan.move,plan.route,patience,true);});
    Keys guard=properGuard(plan,attack,patience);
    Outcome block=guard?exchange(plan.id,plan.gap,attack,guard,plan.move,plan.route,patience,true):Outcome{};
    Sweep measured=ranges?*ranges:Sweep{};
    timingRows(card,timing(plan.id,plan.move,plan.route));
    bool knockout=hit.result==Knockout;
    if(knockout) {
        card.timings.push_back({"On hit","KO","ko",""});
    } else if(landed(hit.result)) {
        int frames=advantage(hit,"on hit",card,plan.id);
        card.timings.push_back({"On hit",signedFrames(frames),tone(frames),span(measured.nonlethal.low,measured.nonlethal.high)});
    } else {
        problem(text("%s does not land for %s at %.2f m",card.name.c_str(),fighterNames[plan.id],plan.gap));
        card.timings.push_back({"On hit","-","","no contact at the sample gap"});
    }
    if(guarded(block.result)) {
        int frames=advantage(block,"on block",card,plan.id);
        std::string note=span(measured.block.low,measured.block.high);
        if(block.result==Crushed) note="guard break";
        card.timings.push_back({"On block",signedFrames(frames),tone(frames),note});
    } else card.timings.push_back({"On block","-","","no guard stops it at the sample gap"});
    if(landed(hit.result)) {
        std::string range=measured.hit.count&&measured.hit.least!=measured.hit.most?text("%.1f to %.1f",measured.hit.least,measured.hit.most):"";
        card.details.push_back({"Damage",text(knockout?"%.1f KO":"%.1f",hit.impact.damage),knockout?"ko":"",range});
        if(hit.impact.region==Base)
            card.details.push_back({"Leg injury",text("%.1f",hit.impact.localDamage),"",""});
        if(plan.sequence.size()>1) {
            card.details.push_back({"String damage",text("%.1f",hit.stringDamage),"",text("%d punches landed",hit.landedPunches)});
            std::string opening=text("%d",std::max(0,hit.impact.gap));
            if(guarded(block.result)) opening+=text(" / %d",std::max(0,block.impact.gap));
            card.details.push_back({guarded(block.result)?"Opening hit / block":"Opening",opening+" F","",
                hit.impact.hits>1?text("%d-hit combo on hit",hit.impact.hits):""});
        }
        std::string stun=knockout?"KO":text("%d",hit.impact.stunFrames);
        std::string stop=text("%d",hit.hitstop);
        if(guarded(block.result)) {
            stun+=text(" / %d",block.impact.stunFrames);
            stop+=text(" / %d",block.hitstop);
        }
        card.details.push_back({guarded(block.result)?"Stun hit / block":"Stun",stun,"",""});
        card.details.push_back({guarded(block.result)?"Hitstop hit / block":"Hitstop",stop,"",""});
    }
    card.details.push_back({"Level",levels[action.height],"",""});
    card.details.push_back({"Guard",guard==Guard?"Standing":guard?"Crouching":"None","",""});
    if(ranges&&measured.hit.count) {
        int reach=measured.hit.last-measured.hit.first+1;
        card.details.push_back({"Crouch",measured.crouch.count?"Gets hit":"Avoids","",
            measured.crouch.count&&measured.crouch.count<reach?text("at %d of %d gaps",measured.crouch.count,reach):""});
    }
    card.details.push_back({"Stamina",text("%.0f",action.cost),"",""});
    if(ranges&&measured.hit.count) {
        card.details.push_back({"Reach",text("%.2f to %.2f m",measured.hit.first*.01f,measured.hit.last*.01f),"",
            measured.hit.holes()?text("%d gaps miss",measured.hit.holes()):""});
    }
    card.details.push_back({"Sample",sampleNote?sampleNote:text("%.2f m",plan.gap),"",landed(hit.result)?text("contact F%d",hit.frame):""});
}
Card strikeCard(int id,Move move) {
    StrikePlan plan{id,move,move==Lead?FirstJab:Unlinked,{command(move)},lab.studyGap(move)};
    Card card{slugOf(moves[move].name),moves[move].name,"",plan.sequence};
    Sweep ranges=sweep(plan,properGuard(plan,taps(plan.sequence),2));
    strikeRows(card,plan,taps(plan.sequence),2,&ranges,nullptr);
    return card;
}
Card stringCard(int id,Route route) {
    const PunchStep &step=boxing[route];
    StrikePlan plan{id,step.move,route,{Jab},lab.studyGap(Lead)};
    if(!punches(route,FirstJab,plan.sequence)) problem(text("no input reaches %s",step.label));
    Card card{"",step.label,text("%s finish",moves[step.move].name),plan.sequence};
    for(Keys key:plan.sequence) card.slug+=text("%s%s",card.slug.empty()?"":"-",key==Jab?"jab":"cross");
    int patience=2*int(plan.sequence.size());
    Sweep ranges=sweep(plan,properGuard(plan,taps(plan.sequence),patience));
    strikeRows(card,plan,taps(plan.sequence),patience,&ranges,nullptr);
    card.details.insert(card.details.end()-1,Row{"Link",text("%d to %d F",StringInput::earliest,StringInput::latest),"","after the previous punch connects"});
    return card;
}

struct Grapple {
    int grip=0,start=0,release=0,landing=0,broken=0,acts[2]={0,0},engine=0;
    float damage=0;
    Move finish=Idle;
    bool strike=false;
};
struct Hold {
    Keys entry=0,choice=0,defend=0;
    int wait=0,tap=0,limit=700;
};
Grapple grapple(int id,float gap,Hold hold) {
    Bout bout(id,gap);
    Grapple result;
    bool chosen=false;
    const Fighter &source=bout.fight.player[0],&target=bout.fight.player[1];
    while(bout.tick<hold.limit) {
        Keys first=bout.tick==0?hold.entry:0;
        if(hold.choice&&result.grip&&!chosen&&bout.tick>=result.grip+hold.wait) {first=hold.choice;chosen=true;}
        size_t seen=bout.step(first,Keys(hold.defend|(bout.tick+1==hold.tap?Throw:0)));
        for(size_t index=seen;index<bout.reports.size();index++) {
            const Impact &impact=bout.reports[index].impact;
            if(impact.result==Broken&&!result.broken) result.broken=bout.tick;
            if(impact.attacker!=0) continue;
            if(impact.result==Grabbed&&!result.grip) result.grip=bout.tick;
            if((impact.result==Thrown||impact.result==Knockout)&&isGrab(impact.move)&&!result.landing) {
                result.landing=bout.tick;
                result.damage=impact.damage;
                result.engine=impact.advantage;
            }
        }
        if(chosen&&!result.start) {
            if(bout.fight.tie.owner==0&&bout.fight.tie.move!=Clinch) {result.start=bout.tick;result.finish=bout.fight.tie.move;}
            else if(bout.fight.tie.owner<0&&(source.move==ShortKnee||source.move==Hook)) {result.start=bout.tick;result.finish=source.move;result.strike=true;}
        }
        if(!result.release&&target.doll.active) result.release=bout.tick;
        if(bout.fight.winner>=0||result.strike) return result;
        if(result.landing||result.broken) {
            for(int index:{0,1}) if(!result.acts[index]&&!bout.fight.freeze&&ready(bout.fight.player[index])) result.acts[index]=bout.tick+1;
            if(result.acts[0]&&result.acts[1]) return result;
        } else if(!result.grip&&bout.tick>1&&ready(source)&&ready(target)) return result;
    }
    return result;
}
struct Window {int before=0,after=0;};
Window breakWindow(int id,float gap,Hold hold,int anchor) {
    constexpr int most=40;
    auto breaks=[&](int offset) {
        Hold tapped=hold;
        tapped.tap=anchor+offset;
        tapped.limit=std::max(anchor,anchor+offset)+2;
        return int(grapple(id,gap,tapped).broken>0);
    };
    auto leading=[](const std::vector<int> &broken) {return int(std::find(broken.begin(),broken.end(),0)-broken.begin());};
    Window window;
    window.after=leading(parallel(most,[&](int step) {return breaks(step+1);}));
    window.before=leading(parallel(std::clamp(anchor-1,0,most),[&](int step) {return breaks(-step);}));
    return window;
}
Range grabReach(int id,Keys entry) {
    Range reach;
    if(clipInputs) return reach;
    int gap=lab.nearest;
    for(const Grapple &held:parallel(lab.farthest-gap+1,[&](int step) {
        return grapple(id,(lab.nearest+step)*.01f,{.entry=entry,.limit=80});
    })) {
        if(held.grip) reach.add(gap,0,0);
        gap++;
    }
    return reach;
}
void throwRows(Card &card,const Grapple &thrown,int origin) {
    if(thrown.release) card.timings.push_back({"Release",text("F%d",thrown.release-origin),"grab",""});
    if(!thrown.landing) return;
    card.timings.push_back({"Landing",text("F%d",thrown.landing-origin),"grab",""});
    if(thrown.acts[0]&&thrown.acts[1]) {
        int frames=thrown.acts[1]-thrown.acts[0];
        if(frames!=thrown.engine) problem(text("%s landing: engine %+d, played out %+d",card.name.c_str(),thrown.engine,frames));
        card.timings.push_back({"Advantage",signedFrames(frames),tone(frames),
            text("you act F%d, opponent F%d",thrown.acts[0]-origin,thrown.acts[1]-origin)});
    }
    card.details.push_back({"Damage",text("%.1f",thrown.damage),"","Landing cannot KO"});
}
std::string early(Window window) {
    return window.before>1?text(" or up to %d F early",window.before-1):"";
}
Card grabCard(int id,Move move) {
    Keys entry=command(move);
    float gap=lab.studyGap(move);
    Card card{slugOf(moves[move].name),moves[move].name,"",{entry}};
    timingRows(card,timing(id,move,Unlinked));
    card.timings[2].sub=card.timings[3].sub="on a miss";
    Grapple held=film(id,card.slug,[&] {return grapple(id,gap,{.entry=entry});});
    if(!held.grip) {
        problem(text("%s does not grip for %s at %.2f m",moves[move].name,fighterNames[id],gap));
        return card;
    }
    card.timings.push_back({"Grip",text("F%d",held.grip),"grab",""});
    Window window=breakWindow(id,gap,{.entry=entry},held.grip);
    card.timings.push_back({"Break",text("%d F",window.after),"grab","Tap Throw after grip"+early(window)});
    if(move==Clinch) {
        for(Keys button:finishes) {
            Grapple chosen=grapple(id,gap,{.entry=entry,.choice=button,.limit=held.grip+60});
            if(!chosen.start) continue;
            card.timings.push_back({"Finish",text("%d F",chosen.start-held.grip),"grab","Earliest choice after grip"});
            break;
        }
        if(held.broken) card.timings.push_back({"Timeout",text("%d F",held.broken-held.grip),"grab",
            held.acts[0]==held.acts[1]?"Even after automatic release":"Automatic release"});
    } else throwRows(card,held,0);
    card.details.push_back({"Level",levels[moves[move].height],"",""});
    card.details.push_back({"Guard",grapple(id,gap,{.entry=entry,.defend=Guard,.limit=80}).grip?"Does not stop it":"Stops it","",""});
    card.details.push_back({"Crouch",grapple(id,gap,{.entry=entry,.defend=Duck,.limit=80}).grip?"Gets grabbed":"Avoids","",""});
    card.details.push_back({"Stamina",text("%.0f",moves[move].cost),"",""});
    Range reach=grabReach(id,entry);
    if(reach.count) card.details.push_back({"Reach",text("%.2f to %.2f m",reach.first*.01f,reach.last*.01f),"",
        reach.holes()?text("%d gaps miss",reach.holes()):""});
    card.details.push_back({"Sample",text("%.2f m",gap),"",""});
    return card;
}
using Covered=std::array<std::atomic<bool>,MoveCount>;
void finishCards(int id,Group &group,Covered &covered) {
    constexpr int settled=20;
    Keys entry=command(Clinch);
    float gap=lab.studyGap(Clinch);
    Game study;
    study.fight.player[0].id=id;
    study.fight.tie.owner=0;
    study.fight.tie.move=Clinch;
    for(Keys button:finishes) {
        Grapple chosen=grapple(id,gap,{.entry=entry,.choice=button});
        if(study.followUp(button)!=bool(chosen.start))
            problem(text("%s clinch input %u differs between Move Study and play",fighterNames[id],unsigned(button)));
        if(!chosen.start) continue;
        covered[chosen.finish]=true;
        std::string name=chosen.strike?text("Clinch %s",lower(moves[chosen.finish].name).c_str()):moves[chosen.finish].name;
        Card card{slugOf(name),name,"In the clinch",{button}};
        std::string sample=text("%.2f m",gap);
        if(chosen.strike) {
            StrikePlan plan{id,chosen.finish,Unlinked,{},gap};
            strikeRows(card,plan,clinchChoice(button),chosen.start,nullptr,sample.c_str());
            if(exchange(id,gap,clinchChoice(button),0,chosen.finish,Unlinked,chosen.start,false).released)
                card.notes.push_back("The opponent can guard once the strike starts.");
        } else {
            Hold late{.entry=entry,.choice=button,.wait=settled};
            Grapple delayed=grapple(id,gap,late);
            Window window=breakWindow(id,gap,late,delayed.start);
            card.timings.push_back({"Break",text("%d F",window.before+window.after),"grab","Tap Throw from F1"});
            film(id,card.slug,[&] {return grapple(id,gap,{.entry=entry,.choice=button});});
            throwRows(card,chosen,chosen.start-1);
            card.details.push_back({"Level",levels[moves[chosen.finish].height],"",""});
            card.details.push_back({"Stamina",text("%.0f",moves[chosen.finish].cost),"",""});
            card.details.push_back({"Sample",sample,"","F1 is the frame the finish starts"});
        }
        group.cards.push_back(card);
    }
}
void groundCards(int id,Group &group) {
    int rival=0;
    Keys entry=command(Sasae);
    float gap=lab.studyGap(Sasae);
    std::string setup=lower(moves[Sasae].name);
    std::string taken=text("after the opponent's %s lands",setup.c_str()),given=text("after your %s lands",setup.c_str());

    Grapple suffered=grapple(rival,gap,{.entry=entry});
    if(suffered.grip) {
        Window window=breakWindow(rival,gap,{.entry=entry},suffered.grip);
        Card card{"grab-break","Grab break","Opponent grabs you",{Throw}};
        card.timings.push_back({"Window",text("%d F",window.after),"grab","After grip"+early(window)});
        Grapple escaped=film(id,"grab-break",[&] {return grapple(rival,gap,{.entry=entry,.tap=suffered.grip+1});});
        if(escaped.broken&&escaped.acts[0]&&escaped.acts[1]) {
            int frames=escaped.acts[0]-escaped.acts[1];
            card.timings.push_back({"Recovery",text("%d F",escaped.acts[1]-escaped.broken),"recovery","hitstop included"});
            card.timings.push_back({"Advantage",signedFrames(frames),tone(frames),""});
        }
        card.details.push_back({"Sample",text("%.2f m",gap),"",text("against the opponent's %s",setup.c_str())});
        group.cards.push_back(card);
    } else problem(text("no grab break setup for %s",fighterNames[id]));
    if(suffered.landing&&suffered.acts[1]) {
        shoot(id,"breakfall");
        Bout braced(rival,gap);
        int full=0;
        while(braced.tick<suffered.landing) {
            const Doll &fall=braced.fight.player[1].doll;
            braced.step(braced.tick==0?entry:0,fall.active&&fall.ground<0?Guard:0);
            if(!full&&fall.brace>=.9999f) full=braced.tick-suffered.release;
        }
        filming=nullptr;
        const Impact &impact=braced.fight.last;
        if(!full||impact.result!=Thrown||impact.damage>=suffered.damage) {
            problem(text("no successful breakfall for %s",fighterNames[id]));
        } else {
            Card card{"breakfall","Breakfall","Hold in the air",{Guard}};
            card.timings.push_back({"Full brace",text("%d F",full),"grab","before landing"});
            card.timings.push_back({"Damage saved",text("%.0f%%",100*(1-impact.damage/suffered.damage)),"plus",""});
            card.details.push_back({"Damage",text("%.1f",impact.damage),"",text("%.1f without guard",suffered.damage)});
            card.details.push_back({"Sample",text("%.2f m",gap),"",taken});
            group.cards.push_back(card);
        }
        int landing=suffered.landing,window=0,guardUp=0,stands=0;
        float cost=0,travel=0;
        shoot(id,"stand-up");
        Bout plain(rival,gap);
        while(plain.tick<suffered.acts[1]) {
            plain.step(plain.tick==0?entry:0,plain.tick>=landing?Guard:0);
            if(plain.tick<landing) continue;
            if(plain.fight.player[1].doll.canRoll()) window++;
            if(!guardUp&&plain.fight.player[1].guarding) guardUp=plain.tick;
        }
        shoot(id,"ground-roll");
        Bout rolled(rival,gap);
        Vec origin;
        while(rolled.tick<700&&!stands) {
            bool first=rolled.tick==landing,second=rolled.tick==landing+2;
            const Fighter &down=rolled.fight.player[1];
            float balance=down.balance;
            if(first) origin=down.pos;
            rolled.step(rolled.tick==0?entry:0,first||second?Right:0);
            if(second) cost=balance-down.balance;
            if(rolled.tick>landing&&ready(down)) {
                stands=rolled.tick+1;
                travel=std::abs(dot(down.pos-origin,rolled.fight.axis));
            }
        }
        filming=nullptr;
        if(window&&stands) {
            Card card{"ground-roll","Roll","You are on the ground",{Keys(Left),Keys(Left)}};
            card.timings.push_back({"Window",text("%d F",window),"grab",text("from landing, %.2f s",float(window)/ticksPerSecond)});
            card.timings.push_back({"Stand up",text("%d F",stands-landing),"recovery","after landing, rolling at once"});
            card.details.push_back({"Stamina",text("%.0f",cost),"",""});
            card.details.push_back({"Travel",text("%.2f m",travel),"","backwards"});
            card.details.push_back({"Sample",text("%.2f m",gap),"",taken});
            group.cards.push_back(card);
        } else problem(text("no ground roll for %s",fighterNames[id]));
        Card card{"stand-up","Stand up","You are on the ground",{}};
        card.timings.push_back({"Stand up",text("%d F",suffered.acts[1]-landing),"recovery","after landing, no roll"});
        if(guardUp) card.timings.push_back({"Guard",text("%d F",guardUp-landing),"active","after landing, holding Guard"});
        card.details.push_back({"Sample",text("%.2f m",gap),"",taken});
        group.cards.push_back(card);
    } else problem(text("%s does not land on %s, ground rows skipped",moves[Sasae].name,fighterNames[id]));

    for(int side:{0,1}) {
        if(!side&&id) continue;
        int owner=0;
        Grapple thrown=grapple(owner,gap,{.entry=entry});
        if(!thrown.landing||!thrown.acts[1]) {
            problem(text("no pin setup after %s's sweep",fighterNames[owner]));
            continue;
        }
        int opens=0,window=0,pinned=0,escaped=0;
        float cost[2]={0,0};
        Bout watch(owner,gap);
        while(watch.tick<thrown.acts[1]) {
            watch.step(watch.tick==0?entry:0,0);
            if(watch.tick<thrown.landing||!watch.fight.canPin(0)) continue;
            if(!opens) opens=watch.tick+1;
            window++;
        }
        if(!opens) {
            problem(text("no pin window after %s's sweep",fighterNames[owner]));
            continue;
        }
        if(!side) {
            shoot(id,"pin");
            Bout held(owner,gap);
            while(held.tick<opens) held.step(held.tick==0?entry:held.tick+1==opens?Throw:0,0);
            filming=nullptr;
        } else shoot(id,"pin-escape");
        Bout bout(owner,gap);
        while(bout.tick<opens+1) {
            bool pin=bout.tick+1==opens,escape=bout.tick==opens;
            float balance[2]={bout.fight.player[0].balance,bout.fight.player[1].balance};
            size_t seen=bout.step(bout.tick==0?entry:pin?Throw:0,escape?Throw:0);
            if(pin&&bout.fight.pin.owner==0) {pinned=bout.tick;cost[0]=balance[0]-bout.fight.player[0].balance;}
            if(escape&&pinned) for(size_t index=seen;index<bout.reports.size();index++) if(bout.reports[index].impact.result==Broken) {
                escaped=bout.tick;
                cost[1]=balance[1]-bout.fight.player[1].balance;
            }
        }
        filming=nullptr;
        if(!pinned||(side&&!escaped)) problem(text("cannot measure %s for %s",side?"pin escape":"pin",fighterNames[id]));
        if(!side&&pinned) {
            Card card{"pin","Pin","Opponent is on the ground",{Throw}};
            card.timings.push_back({"Opens",text("%d F",opens-thrown.landing),"grab",given});
            card.timings.push_back({"Window",text("%d F",window),"grab",""});
            card.details.push_back({"Stamina",text("%.0f",cost[0]),"",""});
            card.details.push_back({"Sample",text("%.2f m",gap),"",given});
            card.timings.push_back({"Entry",text("%d F",Pin::entry),"startup",""});
            card.timings.push_back({"Release",text("+%d / +%d F",Pin::loose,Pin::limit),"recovery","loose / holding Guard"});
            card.details.push_back({"Stop a bridge",text("%.0f",Pin::postCost),"","stamina"});
            card.notes.push_back("Face them up close. One pin per fall. A roll beats a pin. Pins cannot win.");
            card.notes.push_back("Hold Guard to apply pressure. Match the bridge direction once or tap Throw to release.");
            group.cards.push_back(card);
        }
        if(side&&escaped) {
            Card card{"pin-escape","Pin escape","You are pinned",{Throw}};
            card.timings.push_back({"Quick escape",text("+%d to +%d F",escaped-pinned,Pin::entry-1),"grab","after pin starts"});
            card.timings.push_back({"Bridge",text("%d F",Pin::bridgeFrames),"active",text("from +%d F",Pin::entry)});
            card.notes.push_back("Tap Throw early. Once pinned, add a sidestep to choose a side. If blocked, tap again.");
            card.details.push_back({"Stamina",text("%.0f",cost[1]),"",""});
            card.details.push_back({"Sample",text("%.2f m",gap),"",taken});
            group.cards.push_back(card);
        }
    }
}

void extend(Film &take) {
    constexpr int rest=24,fall=100,patience=500;
    Bout bout(take.id,take.gap);
    for(size_t index=0;index<take.keys.size();index+=2) bout.step(take.keys[index],take.keys[index+1]);
    int calm=0,last=bout.tick;
    while(calm<rest&&bout.tick<last+(bout.fight.winner>=0?fall:patience)) {
        bout.step(0,0);
        take.keys.insert(take.keys.end(),{0,0});
        const Fight &fight=bout.fight;
        bool settled=fight.winner<0&&!fight.freeze&&fight.tie.owner<0&&fight.pin.owner<0&&ready(fight.player[0])&&ready(fight.player[1]);
        calm=settled?calm+1:0;
    }
    take.reports=bout.reports;
}
int clips() {
    std::string out;
    parallel(int(reel.size()),[&takes=reel](int index) {extend(takes[index]);return 0;});
    for(Film &take:reel) {
        out+=text("%s %d %.9g ",take.name.c_str(),take.id,take.gap);
        for(Keys keys:take.keys) out+=text("%04x",keys);
        out+=' ';
        for(const Report &report:take.reports) out+=text("%d:%d:%.1f,",report.tick,int(report.impact.result),report.impact.damage);
        out+="\n";
    }
    if(std::fwrite(out.data(),1,out.size(),stdout)!=out.size()||std::fflush(stdout)) problem("cannot write clip inputs");
    return problems?2:0;
}

struct Writer;
namespace exchanges { void write(Writer &,const Card &,int,const std::string &); }

struct Writer {
    std::string out;
    void string(const std::string &value) {
        out+='"';
        for(char letter:value) {
            if(letter=='"'||letter=='\\') out+='\\';
            out+=letter;
        }
        out+='"';
    }
    void field(const char *key,const std::string &value,bool last=false) {
        string(key);out+=':';string(value);
        if(!last) out+=',';
    }
    void row(const Row &row,bool last) {
        out+="          {";
        field("label",row.label);
        field("value",row.value);
        field("tone",row.tone);
        field("sub",row.sub,true);
        out+=last?"}\n":"},\n";
    }
    void rows(const char *key,const std::vector<Row> &list) {
        out+=text("         \"%s\":[\n",key);
        for(size_t index=0;index<list.size();index++) row(list[index],index+1==list.size());
        out+="         ],\n";
    }
    void chord(Keys keys) {
        out+='[';
        bool first=true;
        if((keys&(Far|Near))==(Far|Near)) {string("Sidestep");first=false;keys&=~(Far|Near);}
        for(size_t bit=0;bit<std::size(tokens);bit++) if(keys&(1<<bit)) {
            if(!first) out+=',';
            string(tokens[bit]);
            first=false;
        }
        out+=']';
    }
    void card(const Card &card,int id,const std::string &group,bool last) {
        out+="        {";
        field("slug",card.slug);
        field("name",card.name);
        field("image",text("moves/%d-%s.webp",id+1,card.slug.c_str()));
        field("clip",text("moves/%d-%s.mp4",id+1,card.slug.c_str()));
        field("context",card.context);
        out+="\"input\":[";
        for(size_t index=0;index<card.input.size();index++) {
            if(index) out+=',';
            chord(card.input[index]);
        }
        out+="],\n";
        rows("timings",card.timings);
        rows("details",card.details);
        exchanges::write(*this,card,id,group);
        out+="         \"notes\":[";
        for(size_t index=0;index<card.notes.size();index++) {
            if(index) out+=',';
            string(card.notes[index]);
        }
        out+=last?"]}\n":"]},\n";
    }
};

#include "frame_exchanges.inl"
}

int main(int count,char **arguments) {
    clipInputs=count>1&&std::string(arguments[1])=="--clips";
    if(!loadRig("assets/grappler.rig",rigs[0])||!loadRig("assets/striker.rig",rigs[1])) {
        std::fprintf(stderr,"frame_data: run from the project root; assets/grappler.rig and assets/striker.rig must match fl::Rig\n");
        return 1;
    }
    lab.measure();
    std::vector<Group> roster[2];
    Covered covered{};
    for(const Action &move:moves) if(!move.name||!*move.name) {
        problem("every Move needs a named action in moves[]");
        return 2;
    }
    struct Section {std::vector<Group> groups;std::vector<Film> films;};
    auto filmed=[](const auto &make) {
        reel.clear();
        Section section{make(),{}};
        section.films=std::move(reel);
        reel.clear();
        return section;
    };
    auto join=[](Section &whole,std::vector<Section> parts) {
        for(Section &part:parts) {
            whole.groups.resize(std::max(whole.groups.size(),part.groups.size()));
            for(size_t index=0;index<part.groups.size();index++) {
                Group &into=whole.groups[index],&from=part.groups[index];
                into.id=from.id;
                into.title=from.title;
                std::move(from.cards.begin(),from.cards.end(),std::back_inserter(into.cards));
            }
            std::move(part.films.begin(),part.films.end(),std::back_inserter(whole.films));
        }
    };
    auto moveCards=[&](int id) {
        Section whole;
        join(whole,parallel(int(std::size(studyCommands))-Idle-1,[&](int step) {
            return filmed([&] {
                Move move=Move(Idle+1+step);
                std::vector<Group> groups={{"strikes","Strikes"},{"grabs","Grabs"}};
                if(moves[move].afterClinch) return groups;
                bool grab=moves[move].height==Grab;
                groups[grab].cards.push_back(grab?grabCard(id,move):strikeCard(id,move));
                covered[move]=true;
                return groups;
            });
        }));
        return whole;
    };
    auto sections=parallel(8,[&](int index) {
        int id=index/4;
        if(index%4==0) return moveCards(id);
        return filmed([&] {
            Group strings{"strings","Linked punches"},clinch{"clinch","Clinch finishes"},ground{"ground","Breaks and ground"};
            Group &group=index%4==1?strings:index%4==2?clinch:ground;
            if(index%4==1) for(size_t route=FirstJab+1;route<std::size(boxing);route++) strings.cards.push_back(stringCard(id,Route(route)));
            else if(index%4==2) finishCards(id,clinch,covered);
            else groundCards(id,ground);
            return std::vector<Group>{group};
        });
    });
    for(int id:{0,1}) {
        Section *part=&sections[id*4];
        roster[id]={part[0].groups[0],part[1].groups[0],part[0].groups[1],part[2].groups[0],part[3].groups[0]};
        for(int index=0;index<4;index++) std::move(part[index].films.begin(),part[index].films.end(),std::back_inserter(reel));
    }
    for(int move=Idle+1;move<MoveCount;move++) if(!covered[move]&&!retired(Move(move)))
        problem(text("no measured frame card for %s",moves[move].name));
    for(int id:{0,1}) for(Group &group:roster[id]) for(Card &card:group.cards) {
        bool shared=false;
        for(const Group &other:roster[1-id]) for(const Card &match:other.cards) shared|=match.slug==card.slug;
        if(!shared) card.notes.insert(card.notes.begin(),text("%s only.",fighterNames[id]));
    }
    if(clipInputs) return clips();
    Fighter fresh;
    Writer writer;
    writer.out+="window.FRAME_DATA={\n";
    writer.out+=text(" \"ticksPerSecond\":%d,\n \"health\":%.0f,\n \"stamina\":%.0f,\n",ticksPerSecond,fresh.vitality,fresh.balance);
    writer.out+=text(" \"sweep\":{\"from\":%.2f,\"to\":%.2f,\"step\":0.01},\n",lab.nearest*.01f,lab.farthest*.01f);
    writer.out+=" \"controls\":[\n";
    for(int bit=0;bit<2;bit++) {
        writer.out+="  {";
        writer.field("token",bit?"Right":"Left");
        writer.field("solo",keyboardNames[Single][bit]);
        writer.field("p1",keyboardNames[SharedLeft][bit]);
        writer.field("p2",keyboardNames[SharedRight][bit]);
        writer.field("pad",gamepad[bit],true);
        writer.out+="},\n";
    }
    for(size_t bit=0;bit<std::size(tokens);bit++) {
        writer.out+="  {";
        writer.field("token",tokens[bit]);
        writer.field("solo",bit<2?tokens[bit]:keyboardNames[Single][bit]);
        writer.field("p1",bit<2?tokens[bit]:keyboardNames[SharedLeft][bit]);
        writer.field("p2",bit<2?tokens[bit]:bit==5?"R Shift or ;":keyboardNames[SharedRight][bit]);
        writer.field("pad",bit<2?tokens[bit]:gamepad[bit],true);
        writer.out+="},\n";
    }
    writer.out+="  {";
    writer.field("token","Sidestep");
    writer.field("solo",text("%s or %s",keyboardNames[Single][2],keyboardNames[Single][3]));
    writer.field("p1",text("%s or %s",keyboardNames[SharedLeft][2],keyboardNames[SharedLeft][3]));
    writer.field("p2",text("%s or %s",keyboardNames[SharedRight][2],keyboardNames[SharedRight][3]));
    writer.field("pad",text("%s or %s",gamepad[2],gamepad[3]),true);
    writer.out+="}\n ],\n \"fighters\":[\n";
    for(int id:{0,1}) {
        const Athlete &athlete=athletes[id];
        writer.out+="  {";
        writer.out+=text("\"id\":%d,",id+1);
        writer.field("slug",slugOf(fighterNames[id]));
        writer.field("name",fighterNames[id]);
        writer.out+=text("\"kg\":%.0f,\"height\":%.2f,\"lead\":\"%s\",\"delay\":%d,\n",athlete.kg,athlete.height,athlete.lead>0?"left":"right",athlete.delay);
        writer.out+="   \"groups\":[\n";
        for(size_t index=0;index<roster[id].size();index++) {
            const Group &group=roster[id][index];
            writer.out+="    {";
            writer.field("id",group.id);
            writer.field("title",group.title);
            writer.out+="\"moves\":[\n";
            for(size_t item=0;item<group.cards.size();item++) writer.card(group.cards[item],id,group.id,item+1==group.cards.size());
            writer.out+=index+1==roster[id].size()?"    ]}\n":"    ]},\n";
        }
        writer.out+=id?"   ]}\n":"   ]},\n";
    }
    writer.out+=" ]\n};\n";
    if(std::fwrite(writer.out.data(),1,writer.out.size(),stdout)!=writer.out.size()||std::fflush(stdout))
        problem("cannot write move data");
    return problems?2:0;
}
