namespace exchanges {
struct Segment {
    int end;
    std::string state,action;
    Keys input;
};

struct Trace {
    std::vector<Segment> lanes[2];
    std::vector<Report> events;
    int tick=0;

    void step(Fight &fight,Keys first,Keys second) {
        ++tick;
        int serial=fight.serial;
        bool frozen=fight.freeze>0;
        struct Previous {
            Move move;
            Phase phase;
            int stun,block;
            explicit Previous(const Fighter &p):move(p.move),phase(p.phase()),stun(p.stun),block(p.guardStun) {}
        };
        Previous prior[]={Previous(fight.player[0]),Previous(fight.player[1])};
        fight.tick(first,second);
        if(fight.serial!=serial) {
            if(fight.trade.result!=Quiet) events.push_back({tick,fight.trade});
            events.push_back({tick,fight.last});
        }
        for(int i:{0,1}) {
            const Fighter &p=fight.player[i];
            const auto &old=prior[i];
            std::string state,action;
            Keys input=i?second:first;
            if(frozen) state="Hitstop";
            else if(fight.winner>=0) state="Finished";
            else if(fight.pin.owner>=0) state=i==fight.pin.owner?"Pinning":"Pinned";
            else if(fight.tie.owner>=0) {
                state=i==fight.tie.owner?"Holding":"Held";
                action=moves[fight.tie.move].name;
            } else if(p.doll.active) {
                state=p.doll.ground<0?"Falling":p.doll.rollTime>=0?"Rolling":"Grounded";
            } else if(old.block) state="Blockstun";
            else if(old.stun) state=fight.last.result==Broken||fight.player[1-i].doll.active?"Recovery":"Stun";
            else if(p.move!=Idle||old.move!=Idle) {
                Move move=p.move==Idle?old.move:p.move;
                action=moves[move].name;
                Phase phase=p.move==Idle?old.phase:p.visiblePhase();
                state=phase==Windup?"Startup":phase==Live?"Active":"Recovery";
            } else if(p.stun&&fight.serial!=serial&&fight.last.result==Broken) state="Break";
            else if(p.stun&&fight.serial==serial) state="Recovery";
            else if(p.guarding) state=(input&Duck)?"Low guard":(input&(Far|Near))?"Guard + step":"Guard";
            else if(input&Duck) state="Crouch";
            else if(input&(Far|Near)) state="Sidestep";
            else state="Ready";
            auto &lane=lanes[i];
            if(lane.empty()||lane.back().state!=state||lane.back().action!=action||lane.back().input!=input)
                lane.push_back({tick,state,action,input});
            else lane.back().end=tick;
        }
    }
};

struct Response {
    const char *name;
    Keys hold=0;
    enum Choice { None, Interrupt, Break, Brace, Roll, Pin, Escape, Bridge } choice=None;
};

bool available(const Fight &fight,int i) {
    return fight.winner<0&&!fight.freeze&&fight.tie.owner<0&&fight.pin.owner<0&&ready(fight.player[i]);
}

struct Run {
    Trace trace;
    int acts[2]={};
    int replyAt=0;
    Fight reply;
};

Run simulate(const Card &card,const std::string &group,int first,float gap,Response defense) {
    bool ground=group=="ground",clinch=group=="clinch";
    bool choiceSent=false,pinned=false,escaped=false;
    int rolled=-1;
    Fight fight;
    fight.reset(rigs,gap,first==1);
    Run run;
    auto &t=run.trace;
    while(t.tick<500) {
        Keys a=0,b=defense.hold;
        if(ground||clinch) {
            if(!t.tick) a=command(ground?Sasae:Clinch);
            if(clinch&&fight.tie.move==Clinch&&!choiceSent) {
                a=card.input.front();
                choiceSent=true;
            }
        } else if(t.tick%2==0&&t.tick/2<int(card.input.size())) a=card.input[t.tick/2];

        const Doll &down=fight.player[1].doll;
        if(defense.choice==Response::Interrupt&&!t.tick) b=Jab;
        if(defense.choice==Response::Break&&fight.tie.owner==0&&fight.tie.age==0) b=Throw;
        if(defense.choice==Response::Brace&&down.active&&down.ground<0) b=Guard;
        if(defense.choice==Response::Roll&&down.canRoll()&&rolled<0) rolled=t.tick;
        if(rolled>=0&&(t.tick==rolled||t.tick==rolled+2)) b=Right;
        if(defense.choice>=Response::Pin&&!pinned&&fight.canPin(0)) {a=Throw;pinned=true;}
        if(fight.pin.owner==0&&!escaped&&
           (defense.choice==Response::Escape||(defense.choice==Response::Bridge&&fight.pin.age>=Pin::entry))) {
            b=defense.choice==Response::Escape?Throw:Keys(Throw|Near);
            escaped=true;
        }
        const auto seen=t.events.size();
        t.step(fight,a,b);
        if(fight.winner>=0) {
            run.acts[0]=run.acts[1]=run.replyAt=0;
            break;
        }
        if(t.events.size()!=seen) run.acts[0]=run.acts[1]=run.replyAt=0;
        if(t.events.empty()) continue;
        for(int i:{0,1}) {
            if(!available(fight,i)) {
                run.acts[i]=0;
                if(i) run.replyAt=0;
            } else if(!run.acts[i]) {
                run.acts[i]=t.tick+1;
                if(i&&!ground&&!clinch&&group!="grabs") {
                    run.replyAt=t.tick+1;
                    run.reply=fight;
                }
            }
        }
        if(run.acts[0]&&run.acts[1]&&t.tick>=std::max(run.acts[0],run.acts[1])+3) break;
    }
    if(t.events.empty()||t.tick==500) problem("Incomplete exchange for "+card.slug+" / "+defense.name);
    return run;
}

void writeTrace(Writer &w,const Trace &trace) {
    w.out+="\"lanes\":[";
    for(int i:{0,1}) {
        w.out+=i?",[":"[";
        for(const Segment &s:trace.lanes[i]) {
            if(&s!=&trace.lanes[i].front()) w.out+=',';
            w.out+=text("[%d,",s.end);
            w.string(s.state);w.out+=',';w.string(s.action);w.out+=',';
            w.chord(s.input);
            w.out+=']';
        }
        w.out+=']';
    }
    w.out+="],\"events\":[";
    constexpr const char *results[]={"Quiet","Miss","Hit","Block","Guard break","Counter","Break","Throw","KO","Grab","Pin","Release","Clash"};
    for(const Report &event:trace.events) {
        if(&event!=&trace.events.front()) w.out+=',';
        const Impact &hit=event.impact;
        w.out+=text("{\"at\":%d,\"by\":%d,",event.tick,hit.attacker);
        w.field("move",moves[hit.move].name);
        w.field("result",results[hit.result]);
        w.field("site",hit.site==SiteCount?"":siteNames[hit.site]);
        w.out+=text("\"damage\":%.1f}",hit.damage);
    }
    w.out+="]";
}

void writeRun(Writer &w,const Run &run,Response defense) {
    w.out+="{";
    w.field("response",defense.name);
    w.out+=text("\"ready\":[%d,%d],",run.acts[0],run.acts[1]);
    writeTrace(w,run.trace);
    w.out+=",\"replies\":[";
    bool comma=false;
    if(run.replyAt) for(Keys key:{Keys(Jab),Keys(Cross)}) {
        Fight fight=run.reply;
        Trace branch;
        branch.tick=run.replyAt-1;
        branch.step(fight,Guard,key);
        if(fight.player[1].move!=readMove(key,key,false)) continue;
        while(branch.tick<run.replyAt+150&&fight.winner<0&&
              !(available(fight,0)&&available(fight,1))) branch.step(fight,Guard,0);
        if(branch.events.empty()||branch.tick>=run.replyAt+150) problem("Incomplete reply");
        if(comma) w.out+=',';
        comma=true;
        w.out+="{";
        w.field("name",moves[readMove(key,key,false)].name);
        writeTrace(w,branch);
        w.out+='}';
    }
    w.out+="]}";
}

void write(Writer &w,const Card &card,int id,const std::string &group) {
    bool ground=group=="ground",clinch=group=="clinch",grab=group=="grabs";
    int first=ground&&card.slug!="pin"?1-id:id;
    Move entry=ground?Sasae:clinch?Clinch:readMove(card.input.front(),card.input.front(),true);
    float study=lab.studyGap(entry);
    int sample=centimeters(study);
    std::vector<int> gaps{sample};
    std::vector<Response> branches;
    if(ground) {
        if(card.slug=="grab-break") branches={{"Break grip",0,Response::Break},{"No break"}};
        else if(card.slug=="pin"||card.slug=="pin-escape")
            branches={{"No escape",0,Response::Pin},{"Quick escape",0,Response::Escape},{"Bridge",0,Response::Bridge}};
        else branches={{"Stand up"},{"Brace",0,Response::Brace},{"Roll",0,Response::Roll}};
    } else if(clinch||grab) {
        branches={{"Stand still"},{"Guard",Guard},{"Break grip",0,Response::Break}};
        if(grab) branches.push_back({"Crouch",Duck});
    } else {
        branches={{"Stand still"},{"Guard",Guard},{"Low guard",Guard|Duck},{"Crouch",Duck},
                  {"Step far",Far},{"Step near",Near},{"Guard + far",Guard|Far},{"Jab",0,Response::Interrupt}};
        for(int cm:{85,110,140,170}) if(cm!=sample) gaps.push_back(cm);
    }
    int count=int(branches.size());
    auto runs=parallel(int(gaps.size())*count,[&](int index) {
        int cm=gaps[index/count];
        const Response &defense=branches[index%count];
        Writer part;
        writeRun(part,simulate(card,group,first,cm==sample?study:cm*.01f,defense),defense);
        return part.out;
    });
    auto run=runs.begin();
    w.out+=text("         \"p1\":%d,\"exchanges\":[",first+1);
    for(int cm:gaps) {
        if(cm!=sample) w.out+=',';
        w.out+=text("{\"cm\":%d,\"runs\":[\n",cm);
        for(auto &defense:branches) {
            if(&defense!=&branches.front()) w.out+=",\n";
            w.out+=*run++;
        }
        w.out+="]}";
    }
    w.out+="],\n";
}
}
