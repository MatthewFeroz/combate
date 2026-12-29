#include "CombatSession.h"
#include "CombatDrill.h"


namespace fl {
static_assert(validDrills(drills));
static_assert(validDrills(movementDrills));
static_assert(validDrills(exercises));
void CombatSession::rehearse(const CombatDrill& sequence,int fighter,int slot,bool loop,bool mirror) {
    game.spacing=sequence.gap;
    game.lineup[slot]=fighter;
    game.lineup[1-slot]=mirror?fighter:1-fighter;
    game.twoPlayers=true;
    command(Menu::Training);
    drill=&sequence;
    repeat=loop;
    attacker=slot;
}

void CombatSession::clear() {
    ticks=0;
    for(int slot:{0,1}) {
        latch[slot]={};
        consumed[slot]=held[slot]&attacks;
    }
}

void CombatSession::retryFinish() {
    if(!finish) {
        if(!game.canRetryFinish()) return;
        auto take=game.exchange();
        int end=take.length();
        while(end>0&&take.recorded[end-1].winner>=0) --end;
        if(!end) return;
        int anchor=end;
        if(take.inputs[end-1].timeout) {
            for(int i=end;i>0;i--) {
                if(take.recorded[i].serial==take.recorded[i-1].serial) continue;
                anchor=i;
                end=std::min(end,i+ticksPerSecond);
                break;
            }
        }
        int start=std::max(0,anchor-3*ticksPerSecond/2);
        for(int i=start;i>=std::max(0,start-ticksPerSecond);--i) {
            auto& f=take.recorded[i];
            auto& p=f.player[0];
            if(!f.freeze&&!p.stun&&!p.guardStun&&p.move==Idle&&(!p.doll.active||p.doll.canRoll()||f.pin.owner>=0)) {
                start=i;
                break;
            }
        }
        finish=std::make_unique<Finish>();
        finish->start=take.recorded[start];
        finish->inputs.assign(take.inputs.begin()+start,take.inputs.begin()+end);
        std::swap(finish->result,game);
        auto& result=finish->result;
        game.resets=result.resets;
        game.lineup=result.lineup;
        game.frontEnd=true;
        game.muted=result.muted;
        game.controls=result.controls;
        game.pad[0]=result.pad[0];
        game.trainingTuning=finish->start.tuning;
        game.practice.length=end-start;
        for(int i:{0,1}) game.practice.originalHealth[i]=take.recorded[end].player[i].vitality;
    }
    game.fight=finish->start;
    game.practice.ready=ticksPerSecond;
    game.head=game.available=0;
    game.shake=0;
    game.cue={};
    ++game.resets;
    clear();
}

void CombatSession::leavePractice(bool rematch) {
    auto next=game.resets+1;
    auto controls=game.controls;
    game=std::move(finish->result);
    game.controls=controls;
    finish.reset();
    game.resets=next;
    if(rematch) game.command(Menu::Accept);
    clear();
}

void CombatSession::practiceTick(uint16_t first) {
    if(game.practiceDone()) {
        game.shake=game.shake>.001f?game.shake*.75f:0;
        return;
    }
    const auto& keys=finish->inputs[game.available];
    game.tick(first,keys.second);
    auto& recorded=game.history[game.available-1].keys;
    if(keys.timeout&&game.fight.winner<0) {
        game.fight.timeout();
        recorded.timeout=true;
    }
    if(keys.clearFootwork) {
        for(auto& f:game.fight.player) f.footwork={};
        recorded.clearFootwork=true;
    }
}

static void simulateTake(std::vector<Fight>& out,const Fight& initial,const StudioReplay& studio,const Tuning& tuning,bool asRecorded=false) {
    out.resize(studio.inputs.size()+1);
    out.front()=initial;
    auto settings=[&](int tick) -> const Tuning& {return asRecorded?studio.recorded[tick].tuning:tuning;};
    out.front().tune(settings(0));
    for(int i=0;i<studio.length();i++) {
        const auto &keys=studio.inputs[i];
        auto &next=out[i+1];
        next=out[i];
        if(keys.restartLoop) next.player[1].input&=~attacks;
        next.tick(keys.first,keys.second);
        if(keys.timeout&&next.winner<0) next.timeout();
        if(keys.clearFootwork) for(auto &f:next.player) f.footwork={};
        next.tune(settings(i+1));
    }
}

static void resimulate(StudioReplay& studio) {
    simulateTake(studio.preview,studio.recorded.front(),studio,studio.draft,studio.draft==studio.recorded[studio.marker].tuning);
}

static void loadDrill(Game& game,const CombatDrill& sequence,const Tuning& tuning,std::array<int,2> lineup) {
    auto& studio=game.studio;
    Fight initial;
    initial.reset(game.fight.rigs,sequence.gap,lineup);
    for(int t=1;t<=sequence.duration;t++) {
        auto pair=sequence.input(t,0);
        studio.inputs.push_back({pair[0],pair[1]});
    }
    simulateTake(studio.recorded,initial,studio,tuning);
}

static const CombatDrill& trialOf(Move move,int trial) {
    return exercises[(move-1)*exerciseCount+trial];
}

static std::array<int,2> matchup(const StudioReplay& studio) {
    const auto& fighters=studio.recorded.front().player;
    return {fighters[0].id,fighters[1].id};
}

static StudioReplay::Reading measure(const Game& game,const Tuning& tuning) {
    StudioReplay::Reading result;
    for(int guarded:{0,1}) {
        const auto& sequence=trialOf(game.studio.move,guarded);
        Fight fight;
        fight.reset(game.fight.rigs,sequence.gap,matchup(game.studio));
        fight.tune(tuning);
        for(int t=1;t<=sequence.duration&&!fight.serial;t++) {
            auto prior=fight.player[0].pose;
            auto keys=sequence.input(t,0);
            fight.tick(keys[0],keys[1]);
            const auto& fighter=fight.player[0];
            if(!guarded) result.speed=std::max(result.speed,length(tip(fighter,fighter.pose)-tip(fighter,prior))*ticksPerSecond);
            if(!fight.serial||fight.last.result==Miss) continue;
            if(guarded) {
                result.guarded=t;
                result.beaten=fight.last.result!=Blocked&&fight.last.result!=Crushed;
                result.block=fight.last.advantage;
                result.blockedOut=fight.winner>=0;
            } else {
                result.contact=t;
                result.hit=fight.last.advantage;
                result.damage=fight.last.damage;
                result.knockout=fight.winner>=0;
            }
        }
    }
    return result;
}

static void loadTrial(Game& game) {
    auto& studio=game.studio;
    studio.refresh();
    studio.saved.clear();
    studio.localFile=false;
    studio.mode=game.mode;
    studio.round=game.round;
    studio.inputs.clear();
    auto shipped=studio.draft;
    shipped.edits[studio.move]={};
    loadDrill(game,trialOf(studio.move,studio.trial),shipped,matchup(studio));
    simulateTake(studio.preview,studio.recorded.front(),studio,studio.draft);
    studio.before=measure(game,shipped);
    studio.after=measure(game,studio.draft);
    studio.position=studio.marker=0;
    studio.running=true;
    studio.original=false;
}

static void loadScene(Game& game,int scene) {
    auto &studio=game.studio;
    studio.refresh();
    studio.saved.clear();
    studio.localFile=false;
    studio.mode=game.mode;
    studio.round=game.round;
    studio.scene=scene;
    studio.inputs.clear();
    if(!scene) {
        studio.recorded.resize(game.available+1);
        for(int i=0;i<game.available;i++) {
            int index=(game.head+int(game.tape.size())-game.available+i)%int(game.tape.size());
            studio.inputs.push_back(game.history[index].keys);
            studio.recorded[i]=game.history[index].fight;
        }
        studio.recorded.back()=game.fight;
    } else loadDrill(game,*findDrill(studio.scenes[scene].drill),game.trainingTuning,game.lineup);
    studio.position=scene?0:studio.length();
    studio.marker=studio.position;
    resimulate(studio);
    studio.running=scene!=0;
    studio.original=!scene;
}

void CombatSession::review(Exchange take,std::string name,int index,int total) {
    if(!take.length()||take.length()>Exchange::capacity||int(take.recorded.size())!=take.length()+1) return;
    clear();
    if(game.panel!=Studio) priorPanel=game.panel;
    auto &s=game.studio;
    static_cast<Exchange&>(s)=std::move(take);
    s.refresh();
    s.saved=std::move(name);
    s.localFile=false;
    s.clip=index;
    s.clips=total;
    s.scene=0;
    s.position=std::clamp(s.marker,0,s.length());
    s.draft=s.recorded[s.position].tuning;
    for(const auto& strike:moves) if(s.draft.edits[strike.id].changed()) {s.move=strike.id;break;}
    s.original=s.inspecting=s.markers=true;
    s.editing=false;
    s.running=s.slow=s.guides=false;
    s.canApply=game.training()&&!finish&&(priorPanel==Play||priorPanel==Pause||priorPanel==Stepping);
    s.notice=nullptr;
    s.recenter();
    resimulate(s);
    game.panel=Studio;
    studioTicks=0;
}

void CombatSession::studioCommand(Menu action,int arg) {
    auto &s=game.studio;
    if(game.panel!=Studio) {
        if(!game.training()||!game.frontEnd||(game.panel!=Play&&game.panel!=Pause&&game.panel!=Stepping)) return;
        priorPanel=game.panel;
        clear();
        game.panel=Studio;
        s.draft=game.trainingTuning;
        s.canApply=true;
        s.inspecting=s.editing=s.original=s.slow=s.guides=false;
        s.row=0;
        s.notice=nullptr;
        loadScene(game,game.available?0:1);
        studioTicks=0;
        return;
    }
    if(action==Menu::Apply||action==Menu::Pause||action==Menu::Cancel||action==Menu::Studio) {
        if(action==Menu::Apply&&!s.canApply) {s.notice="Apply is available in Training";return;}
        if(action==Menu::Apply) game.fight.tune(game.trainingTuning=s.draft);
        game.panel=action==Menu::Apply?Play:priorPanel;
        clear();
        s.running=false;
        s.refresh();
        studioTicks=0;
        return;
    }
    if(action==Menu::Scene||action==Menu::Closer||action==Menu::Farther) {
        int count=int(std::size(s.scenes));
        int direction=action==Menu::Closer?-1:action==Menu::Farther?1:arg;
        if(s.editing) {
            s.trial=(s.trial+exerciseCount+direction)%exerciseCount;
            loadTrial(game);
            studioTicks=0;
            return;
        }
        int scene=(s.scene+count+direction)%count;
        if(!game.available&&!scene) scene=direction<0?count-1:1;
        loadScene(game,scene);
        studioTicks=0;
        return;
    }
    if(action==Menu::MovePage) {
        bool open=arg&&(!s.editing||s.inspecting);
        s.inspecting=s.closeUp=false;
        s.notice=nullptr;
        s.row=0;
        if(open==s.editing) return;
        s.editing=open;
        if(open) loadTrial(game);
        else loadScene(game,s.scene||game.available?s.scene:1);
        studioTicks=0;
        return;
    }
    if(action==Menu::Inspect) {
        s.inspecting=!s.inspecting;
        s.closeUp=false;
        if(s.inspecting) s.running=false;
    }
    if(action==Menu::Markers) s.markers=!s.markers;
    if(action==Menu::Fabric) {s.fabric=!s.fabric;s.closeUp=false;s.audit.selected=0;}
    if(action==Menu::PageIssue) {
        auto f=s.audit.at(s.position);
        int count=f?f->count(s.fabric):0;
        if(count>0) {
            int pages=(count+3)/4;
            s.audit.selected=4*((s.audit.selected/4+arg+pages)%pages);
            s.closeUp=false;
        }
    }
    if(action==Menu::FocusIssue) {
        if(s.audit.selected==arg&&s.closeUp) s.closeUp=false;
        else {
            s.audit.selected=arg;
            s.closeUp=true;
            s.running=false;
        }
    }
    if(action==Menu::ResetView) s.recenter();
    if(action==Menu::OrbitLeft||action==Menu::OrbitRight) s.orbit((action==Menu::OrbitLeft?-1:1)*pi/15,0);
    if(action==Menu::TiltUp||action==Menu::TiltDown) s.orbit(0,(action==Menu::TiltUp?1:-1)*pi/30);
    if(action==Menu::RaiseView||action==Menu::LowerView) s.pan(action==Menu::RaiseView?.12f:-.12f);
    if(action==Menu::ZoomIn||action==Menu::ZoomOut) s.magnify(action==Menu::ZoomIn?1.12f:1/1.12f);
    if(action==Menu::Bookmark) {action=Menu::Timeline;arg=s.marker;}
    if(s.inspecting&&(action==Menu::Up||action==Menu::Down)) {
        arg=action==Menu::Up?-1:1;
        action=Menu::NextIssue;
    }
    if(action==Menu::NextIssue) {
        int dir=arg<0?-1:1,count=s.length()+1;
        for(int i=1;i<=count;i++) {
            int next=(s.position+i*dir+count)%count;
            auto now=s.audit.at(next),prior=s.audit.at(next-1);
            if(!now||!now->finished||!now->level(s.fabric)) continue;
            bool fresh=false;
            for(auto &m:now->marks) {
                if(!s.fabric&&m.clothFold()) continue;
                if(!prior||!prior->finished||std::none_of(prior->marks.begin(),prior->marks.end(),[&](auto &last){
                    return m.type==last.type&&m.first==last.first&&m.second==last.second&&
                        (s.fabric||!last.clothFold())&&(!m.severe()||last.severe());
                })) {fresh=true;break;}
            }
            if(fresh) {action=Menu::Timeline;arg=next;break;}
        }
        s.running=false;
    }
    if(action==Menu::Compare) {s.original=!s.original;s.refresh();}
    if(s.inspecting&&(action==Menu::Left||action==Menu::Right)) action=action==Menu::Left?Menu::Previous:Menu::Step;
    if(action==Menu::Slow) s.slow=!s.slow;
    if(action==Menu::Volumes) s.guides=!s.guides;
    if(action==Menu::Accept) {
        s.audit.selected=0;
        if(!s.running&&s.position==s.length()) s.position=0;
        s.running=!s.running;
        if(s.running) s.closeUp=false;
    }
    if(action==Menu::NextEvent||action==Menu::Timeline||action==Menu::Previous||action==Menu::Step) {
        s.audit.selected=0;
        s.closeUp=false;
        studioTicks=0;
    }
    if(action==Menu::NextEvent) {
        auto &frames=s.frames();
        for(int i=0;i<s.length();i++) {
            int next=(s.position+i)%s.length()+1;
            if(frames[next].serial!=frames[next-1].serial) {s.position=next;break;}
        }
        s.running=false;
    }
    if(action==Menu::Timeline||action==Menu::Previous||action==Menu::Step) {
        s.position=std::clamp(action==Menu::Timeline?arg:s.position+(action==Menu::Step?1:-1),0,s.length());
        s.running=false;
    }
    const int rows=s.editing?MoveEdit::Count+1:Tuning::Count;
    if(action==Menu::Up||action==Menu::Down)
        s.row=(s.row+rows+(action==Menu::Up?-1:1))%rows;
    Tuning prior=s.draft;
    if(action==Menu::Defaults) {
        if(s.editing) s.edit()={};
        else {
            s.draft=Tuning{};
            s.draft.edits=prior.edits;
        }
    }
    if(action==Menu::LoadPreset) {
        if(!s.hasPreset) {s.notice="Save a preset first";return;}
        s.draft=s.preset;
    }
    if(action==Menu::Tune||action==Menu::Left||action==Menu::Right) {
        if(action==Menu::Tune) s.row=std::clamp(std::abs(arg)-1,0,rows-1);
        int direction=action==Menu::Left||(action==Menu::Tune&&arg<0)?-1:1;
        if(!s.editing) {
            const auto &r=Tuning::ranges[s.row];
            int &value=s.draft.value[s.row];
            value=std::clamp(value+direction*r.step,r.low,r.high);
        } else if(!s.row) {
            s.move=Move((s.move-1+direction+ShortKnee)%ShortKnee+1);
            loadTrial(game);
            studioTicks=0;
            return;
        } else s.nudge(s.row-1,direction);
    }
    if(action==Menu::Shape) {
        int part=std::clamp(arg/1000,0,2),end=arg%1000;
        auto now=s.phases(s.edit());
        for(int earlier=0;earlier<part;earlier++) end-=now[earlier];
        s.row=part+1;
        s.reshape(part,end-s.phases({})[part]+shipped(s.move)[part]);
    }
    if(prior!=s.draft||action==Menu::Defaults||action==Menu::LoadPreset) {
        s.original=false;
        s.refresh();
        s.notice=action==Menu::LoadPreset?"Preset loaded":nullptr;
        if(s.editing&&action==Menu::LoadPreset) loadTrial(game);
        else resimulate(s);
        if(s.editing) s.after=measure(game,s.draft);
    }
}

void CombatSession::command(Menu action,int ticksBack) {
    if(action==Menu::None) return;
    if(game.panel!=Studio) {
        if(action==Menu::RetryFinish) {retryFinish();return;}
        if(finish) {
            if(action==Menu::Reset) retryFinish();
            if(action==Menu::Pause||action==Menu::Cancel||action==Menu::Accept) leavePractice(action==Menu::Accept);
            return;
        }
    }
    if(game.panel==Pause&&action==Menu::Accept) action=game.choice();
    if(game.panel==Studio||action==Menu::Studio) {studioCommand(action,ticksBack);return;}
    if(action==Menu::Step) {
        if(game.training()) tick(true);
        return;
    }
    auto panel=game.panel;
    auto resets=game.resets;
    int history=game.available;
    game.command(action,ticksBack);
    if(game.panel==Pause) {
        for(auto& fighter:game.fight.player) fighter.footwork={};
        if(game.available) game.history[(game.head+Exchange::capacity-1)%Exchange::capacity].keys.clearFootwork=true;
    }
    if(game.resets!=resets&&action!=Menu::Reset&&!(repeat&&action==Menu::Swap)) drill=nullptr;
    if(game.dummy!=Manual||game.recording) drill=nullptr;
    if(game.panel!=panel||game.resets!=resets||
       (action==Menu::Previous&&game.available<history)) clear();
}

void CombatSession::InputLatch::sample(uint16_t keys,uint16_t prior,uint16_t edge) {
    uint16_t dir=keys&directions;
    bool start=dir&&!(prior&directions);
    bool chord=keys&(Guard|Duck|attacks)||bool(dir&(dir-1));
    if(chord||(dir&&dir!=direction)) {
        if(!(repeatKeys&attacks)) repeatKeys=0;
        direction=0;
    }
    if(edge) {
        uint16_t repeated=edge&(sent|pending);
        if(repeated) {
            release=prior&~attacks;
            repeatKeys=(keys&~attacks)|repeated;
        }
        if(edge&~repeated) pending=(keys&~attacks)|(edge&~repeated)|(pending&attacks);
    } else if(dir) {
        if(!chord) {
            if(start&&dir==direction&&!repeatKeys) repeatKeys=keys;
            direction=dir;
        }
        if(!repeatKeys&&(start||tap)) tap=keys&~(Guard|Duck|attacks);
    }
}

uint16_t CombatSession::InputLatch::take(uint16_t live) {
    uint16_t out=live;
    if(pending) out=pending|(live&attacks);
    else if(!(live&(directions|attacks))) out|=tap;
    if(repeatKeys) {
        uint16_t button=repeatKeys&attacks;
        if(button) {
            if(sent&button) {
                out&=~button;
                if(!pending&&(out&~attacks)==(repeatKeys&~attacks)) out=(out&attacks)|release;
            } else if(!(pending&button)) {
                out=repeatKeys|(out&attacks);
                repeatKeys=0;
            }
        } else if(sent&directions) out=0;
        else if(tap) out=tap;
        else {
            out=live&directions?live:repeatKeys;
            repeatKeys=0;
        }
    }
    sent=out;
    pending=tap=0;
    if(!repeatKeys) direction=out&(attacks|Duck|Guard)?0:out&directions;
    return out;
}

void CombatSession::sample(uint16_t first,uint16_t second) {
    if(first||second) drill=nullptr;
    uint16_t inputs[]={first,second};
    for(int slot:{0,1}) {
        uint16_t keys=inputs[slot],prior=held[slot],edge=keys&~prior&attacks;
        held[slot]=keys;
        consumed[slot]&=keys;
        if((game.panel!=Play&&game.panel!=Stepping)||game.complete()||game.practiceDone()) consumed[slot]|=keys&attacks;
        else if(game.practice.ready) {
            if(edge) latch[slot].pending=(keys&~attacks)|edge;
        } else if(edge&&!slot&&game.study!=Idle&&!game.followUp(edge)) {
            command(studyCommand(edge,keys));
            consumed[slot]|=edge;
        } else latch[slot].sample(keys,prior,edge);
    }
}

void CombatSession::tick(bool step) {
    if(game.practice.ready) {
        --game.practice.ready;
        return;
    }
    if(drill&&repeat&&game.available==drill->duration) game.reset(true);
    if(drill&&game.available<drill->duration) {
        const auto keys=drill->input(game.available+1,attacker);
        game.tick(keys[0],keys[1],step);
        if(game.available==drill->duration&&!repeat) game.panel=Stepping;
    } else if(finish) practiceTick(take(0));
    else game.tick(take(0),take(1),step);
    if(!game.muted&&game.cue.effect!=Silence) sounds.push_back(game.cue);
    game.cue={};
    if(game.panel!=Play) ticks=0;
}

int CombatSession::advance(double seconds,uint16_t first,uint16_t second) {
    sample(first,second);
    if(game.panel==Studio) {
        auto &s=game.studio;
        if(!s.running) return 0;
        studioTicks+=std::clamp(seconds,0.,.1)*ticksPerSecond*(s.slow?.25:1.);
        int count=int(studioTicks);
        studioTicks-=count;
        s.position=(s.position+count)%(s.length()+1);
        return count;
    }
    if(game.panel==Select||game.panel==Title) {
        ticks+=std::clamp(seconds,0.,.1)*ticksPerSecond;
        int count=int(ticks);
        ticks-=count;
        for(int i=0;i<count;i++) game.fight.tick(0,0);
        return count;
    }
    if(game.panel!=Play) return 0;
    if(seconds>.25) {
        command(Menu::Cancel);
        return 0;
    }
    ticks+=std::max(seconds,0.)*ticksPerSecond*(game.slow?.25:1.);
    int count=0;
    while(ticks+1e-8>=1.&&game.panel==Play) {
        ticks-=1.;
        tick(false);
        count++;
    }
    return count;
}
}
