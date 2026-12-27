#include "Game.hpp"
#include "Motion.hpp"

namespace fl {
void Game::boot(const Rig *models) {
    fight.rigs=models;
    reset(true);
}
void Game::reset(bool all) {
    if(all) { wins[0]=wins[1]=0;round=1;lastRound={}; }
    else round++;
    scored=false; timer=3600;countdown=training()?0:95;
    resets++;
    think=botKeys=cursor=head=available=0;
    breakAt=-1;
    seed=mode==Solo?seed*1664525u+1013904223u:3721*round;
    recording=false;shake=0;cue={};
    panel=underlay=Play;
    float sweat[2]={fight.player[0].sweat,fight.player[1].sweat};
    float gap=study==Idle?spacing:studySpacing;
    if(lesson!=Lesson::Off) gap=lesson==Lesson::Sweep?.80f:lesson==Lesson::Range?1.91f:1.22f;
    bool infinite=training()&&fight.infiniteHealth;
    fight.reset(fight.rigs,training()?gap:1.68f,lineup);
    fight.infiniteHealth=infinite;
    if(!all) for(int index:{0,1}) fight.player[index].sweat=sweat[index];
    if(training()) fight.tuning=trainingTuning;
}
void Game::remember() {
    if(history.empty()) history.reserve(tape.size());
    LabFrame sample{fight,dummy,cursor,recorded,think,botKeys,breakAt,seed,recording};
    if(head==int(history.size())) history.push_back(sample);
    else history[head]=sample;
    head=(head+1)%int(tape.size());
    available=std::min(available+1,int(tape.size()));
}
Exchange Game::exchange() const {
    Exchange take;
    if(panel==Studio) {
        take.inputs=studio.inputs;
        take.recorded=studio.frames();
        take.marker=studio.position;
        take.mode=studio.mode;
        take.round=studio.round;
    } else if(!training()&&lastRound.length()&&(countdown||(!available&&round>1)||fight.finishAge>155)) {
        return lastRound;
    } else if(panel!=Title&&panel!=Select&&panel!=Help&&available) {
        take.mode=int(mode);
        take.round=round;
        take.marker=available;
        take.inputs.reserve(available);
        take.recorded.reserve(available+1);
        for(int i=available;i>0;i--) {
            const auto& row=history[(head+int(tape.size())-i)%int(tape.size())];
            take.inputs.push_back(row.keys);
            take.recorded.push_back(row.fight);
        }
        take.recorded.push_back(fight);
    }
    return take;
}
const Fight &Game::past(int ticksBack) const {
    if(!ticksBack) return fight;
    return history[(head+int(tape.size())-ticksBack)%int(tape.size())].fight;
}
void Game::rewind(int ticksBack) {
    if(ticksBack<=0||ticksBack>available) return;
    head=(head+int(tape.size())-ticksBack)%int(tape.size());
    available-=ticksBack;
    const LabFrame &prior=history[head];
    fight=prior.fight;fight.tuning=trainingTuning;dummy=prior.dummy;cursor=prior.cursor;recorded=prior.recorded;
    think=prior.think;botKeys=prior.botKeys;breakAt=prior.breakAt;seed=prior.seed;recording=prior.recording;
    shake=0;cue={};panel=Stepping;menuRow=0;
}
Site Game::mainInjury(int player) const {
    const Body &body=fight.player[player].body;
    if(body.visionLost()) return body.trauma[LeftEye]>=100?LeftEye:RightEye;
    Site worst=SiteCount;
    float score=0;
    for(int i=0;i<SiteCount;i++) {
        float value=body.injury(Site(i));
        if(value>=100&&i!=Jaw&&i!=Ribs) value+=100;
        if(value>score) {score=value;worst=Site(i);}
    }
    return worst;
}
void Game::seatPads() {
    int pilot=online.playing()?online.seat:0;
    for(int slot:{0,1}) {
        auto seated=controls.seated(slot);
        pad[slot]=onePilot()?slot==pilot&&controls.plugged()&&!controls.typed[0]:
            seated&&!controls.typed[slot]&&(!slot||twoPlayers||seated->used);
    }
}
void Game::bind(int code) {
    auto &edit=controls.edit;
    Layout layout=editing();
    auto result=controls.bindings.assign(layout,edit.action,code);
    edit.listening=result==Assigned::Reserved;
    edit.notice=result==Assigned::Reserved?isPad(layout)?"The stick and D-pad always move. Press another button.":"The menus need that key. Press another one.":
        result==Assigned::Taken?std::string(buttons[code].name)+" already belongs to Player "+(edit.player?"1.":"2."):"";
}
void Game::setup(Menu command,int choice) {
    auto &edit=controls.edit;
    if(panel!=Setup) {
        underlay=panel;panel=Setup;
        edit={};edit.split=twoPlayers;
        return;
    }
    bool leave=command==Menu::Pause||command==Menu::Cancel||command==Menu::Setup;
    if(edit.testing) {edit.testing=!leave;return;}
    if(edit.listening&&command!=Menu::SetupTab&&command!=Menu::SetupRow&&command!=Menu::Bind) {
        edit.listening=!leave;
        edit.notice.clear();
        return;
    }
    edit.listening=false;
    edit.notice.clear();
    int first=isPad(editing())?stepCount:0,count=actionCount-first;
    edit.action=std::max(edit.action,first);
    int sideways=command==Menu::Left?-1:command==Menu::Right?1:0,vertical=command==Menu::Up?-1:command==Menu::Down?1:0;
    if(command==Menu::PadSide) {controls.swapPads();return;}
    if(command==Menu::SetupTab) {
        edit.player=choice;edit.mapping=false;edit.setting=Controls::Device;
        return;
    }
    if(command==Menu::Bind) {
        if(choice<first) return;
        edit.mapping=edit.listening=true;edit.setting=Controls::Mapping;edit.action=choice;
        return;
    }
    if(edit.mapping&&command!=Menu::SetupRow) {
        if(leave||sideways<0) edit.mapping=false;
        else if(vertical) edit.action=first+(edit.action-first+vertical+count)%count;
        else if(command==Menu::Accept) edit.listening=true;
        return;
    }
    if(leave) {panel=underlay;return;}
    if(vertical) do edit.setting=(edit.setting+vertical+Controls::SettingCount)%Controls::SettingCount; while(!offers(edit.setting));
    if(command==Menu::SetupRow) {edit.mapping=false;edit.setting=choice/2;sideways=choice%2?-1:1;}
    else if(command==Menu::Accept) sideways=1;
    if(!sideways) return;
    bool chosen=command==Menu::Accept||command==Menu::SetupRow;
    if(edit.setting==Controls::Device) {
        if(controls.plugged()) controls.choose(edit.player,sideways);
        else edit.notice="No controller found. Plug one in or pair it over Bluetooth.";
    } else if(edit.setting==Controls::Split) edit.split=!edit.split;
    else if(edit.setting==Controls::Mapping) {if(sideways>0) edit.mapping=true;}
    else if(!chosen) return;
    else if(edit.setting==Controls::Restore) {
        controls.bindings.restore(editing());
        edit.notice="Back to the original buttons.";
    } else if(edit.setting==Controls::Test) edit.testing=true;
    else if(edit.setting==Controls::Copy) {
        controls.bindings.tables[SecondPad-edit.player]=controls.bindings.tables[FirstPad+edit.player];
        edit.notice=edit.player?"Player 1 now has the same controller buttons.":"Player 2 now has the same controller buttons.";
    }
}
void Game::command(Menu command,int ticksBack) {
    if(command==Menu::None) return;
    if(panel==Setup||(command==Menu::Setup&&(panel==Title||panel==Select||panel==Pause))) {setup(command,ticksBack);return;}
    if(frontEnd&&panel==Title&&command==Menu::FirstExchange) {
        lesson=Lesson::BodyKick;
        mode=Lab;view={};study=Idle;dummy=Manual;slow=volumes=hidden=false;
        reset(true);return;
    }
    if(lesson!=Lesson::Off) {
        if(command==Menu::Accept&&(panel==Play||panel==Stepping)) {
            if(lesson==Lesson::Sweep) {this->command(Menu::Training);return;}
            lesson=Lesson(int(lesson)+1);
            dummy=guardLesson()&&!twoPlayers&&!pad[1]?HighGuard:Manual;
            reset(true);return;
        }
        if(command==Menu::Title||command==Menu::Roster||command==Menu::Training||
           command==Menu::Local||command==Menu::Cpu||command==Menu::Record||
           command==Menu::Dummy||command==Menu::Closer||command==Menu::Farther||
           command==Menu::Study||(command>=Menu::StudyLead&&command<=Menu::StudyHipThrow)) {
            lesson=Lesson::Off;
            dummy=Manual;
        }
    }
    if(command==Menu::Title||(panel==Lobby&&online.step==OnlineView::Choosing&&(command==Menu::Pause||command==Menu::Cancel))||(panel==Select&&(command==Menu::Pause||command==Menu::Cancel))) {
        fight.infiniteHealth=false;
        mode=Lab;view={};study=Idle;dummy=Manual;slow=volumes=hidden=false;
        reset(true);panel=Title;menuRow=0;
        return;
    }
    if(panel==Lobby) {
        if(online.step!=OnlineView::Choosing) return;
        if(command==Menu::Up||command==Menu::Down) online.row=(online.row+(command==Menu::Up?2:1))%3;
        if(command==Menu::Left||command==Menu::Right||(command==Menu::Accept&&online.row==0)) online.fighter^=1;
        return;
    }
    if(panel==Title&&command==Menu::Online) {
        panel=Lobby;online.step=OnlineView::Choosing;online.notice.clear();
        return;
    }
    if(command==Menu::Roster||(panel==Select&&command!=Menu::Controls)) {
        if(command==Menu::Accept) {
            panel=Play;
            this->command(mode==Solo?Menu::Cpu:mode==Lab?Menu::Training:Menu::Local);
            return;
        }
        if(command==Menu::Up||command==Menu::Down) mode=Mode((mode+(command==Menu::Up?2:1))%3);
        if(command==Menu::Training) mode=Lab;
        if(command==Menu::Local) mode=Versus;
        if(command==Menu::Cpu) mode=Solo;
        if(mode!=Lab) twoPlayers=mode==Versus;
        if(command==Menu::FirstFighter||command==Menu::SecondFighter) lineup[command==Menu::SecondFighter]^=1;
        else if(command!=Menu::Roster) return;
        head=available=0;lastRound={};
        view={};panel=Select;recording=false;study=Idle;countdown=0;hidden=false;
        fight.reset(fight.rigs,2.35f,lineup);
        resets++;
        return;
    }
    if(command==Menu::Mute) {muted=!muted;return;}
    if(command==Menu::Hud) {hidden=!hidden;return;}
    if(command==Menu::PadSide) {controls.swapPads();return;}
    if(command==Menu::Controls) {
        if(panel==Help) panel=underlay;
        else {underlay=panel;panel=Help;}
        return;
    }
    if(panel==Help&&(command==Menu::Pause||command==Menu::Cancel||command==Menu::Accept)) {panel=underlay;return;}
    if(panel==Title) {
        if(command==Menu::OnePlayer||command==Menu::TwoPlayers) twoPlayers=command==Menu::TwoPlayers;
        if(command==Menu::Up||command==Menu::Down) {
            int rows=frontEnd?3:2;
            menuRow=(menuRow+(command==Menu::Up?rows-1:1))%rows;
        }
        if(command==Menu::Accept&&menuRow==2) {this->command(Menu::FirstExchange);return;}
        if(command==Menu::Accept) command=menuRow?Menu::Training:twoPlayers?Menu::Local:Menu::Cpu;
        if(command!=Menu::Training&&command!=Menu::Local&&command!=Menu::Cpu) return;
        if(frontEnd) {
            mode=command==Menu::Training?Lab:command==Menu::Local?Versus:Solo;
            this->command(Menu::Roster);
            return;
        }
    }
    if(command==Menu::Pause||command==Menu::Cancel) {panel=panel==Play?Pause:Play;menuRow=0;return;}
    if(command==Menu::Training||command==Menu::Local||command==Menu::Cpu) {
        mode=command==Menu::Training?Lab:command==Menu::Local?Versus:Solo;
        if(mode!=Lab) twoPlayers=mode==Versus;
        view={};study=Idle;
        dummy=Manual;slow=volumes=false;hidden=false;reset(true);return;
    }
    if(command==Menu::Reset && (training()||complete()||panel==Pause)) {reset(true);return;}
    if(panel==Help) return;
    if(panel==Pause) {
        int base=menuRow<pauseCount()?0:pauseCount();
        int count=base?int(std::size(trainingItems)):pauseCount();
        if(command==Menu::Up) menuRow=base+(menuRow-base+count-1)%count;
        if(command==Menu::Down) menuRow=base+(menuRow-base+1)%count;
        if(frontEnd&&training()&&(command==Menu::Left||command==Menu::Right))
            menuRow=(base?0:pauseCount())+std::min(menuRow-base,pauseCount()-1);
        if(command==Menu::Accept) {this->command(pauseChoice());return;}
    }
    if(command==Menu::Swap&&(training()||panel==Pause||complete())) {std::swap(lineup[0],lineup[1]);reset(true);return;}
    if(command==Menu::Accept && complete()) {reset(true);return;}
    if(!training()) return;
    if(command==Menu::InfiniteHealth) {
        bool paused=panel==Pause;
        fight.infiniteHealth=!fight.infiniteHealth;
        reset(true);
        if(paused) panel=Pause;
        return;
    }
    if(command==Menu::Previous) {rewind(ticksBack);return;}
    if(command==Menu::Meter) view.meter=!view.meter;
    if(command==Menu::Study||(command>=Menu::StudyLead&&command<=Menu::StudyHipThrow)) {
        if(command==Menu::Study) study=study==Idle?Round:Idle;
        else study=Move(int(command)-int(Menu::StudyLead)+1);
        if(retired(study)||(moves[study].grapplerOnly&&lineup[0])) study=Clinch;
        studySpacing=moves[study].spacing;
        if(dummy>Crouch) dummy=Manual;
        reset(true);return;
    }
    if(command==Menu::Orbit) view.center((view.focus+1)%4);
    if(orbitKeys()) {
        if(command==Menu::OrbitLeft||command==Menu::OrbitRight) view.rotate(command==Menu::OrbitLeft?-pi/15:pi/15,0);
        if(command==Menu::TiltUp||command==Menu::TiltDown) view.rotate(0,command==Menu::TiltUp?pi/30:-pi/30);
        if(command==Menu::ResetView) view.center(view.focus);
    }
    if(command==Menu::Clay) view.clay=!view.clay;
    if(command==Menu::Catch) view.catchHit=!view.catchHit;
    if(command==Menu::ZoomIn||command==Menu::ZoomOut) view.zoom(command==Menu::ZoomIn?.12f:-.12f);
    if(command==Menu::Dummy) {
        recording=false;dummy=Dummy((dummy+1)%(study!=Idle?Crouch+1:recorded?Loop+1:Spar+1));cursor=think=botKeys=0;breakAt=-1;
        if(study!=Idle) reset(true);
    }
    if(command==Menu::Volumes) volumes=!volumes;
    if(command==Menu::Slow) slow=!slow;
    if(command==Menu::Closer||command==Menu::Farther) {
        float &distance=study==Idle?spacing:studySpacing;
        distance=std::clamp(distance+(command==Menu::Closer?-.10f:.10f),.62f,3.02f);reset(true);
    }
    if(command==Menu::Record) {
        study=Idle;
        if(recording) {dummy=recorded?Loop:Manual;reset(true);}
        else {reset(true);recorded=0;recording=true;dummy=Manual;}
    }
}
static uint16_t standingInput(const Fight &fight,int slot,uint32_t seed,int choice) {
    const auto &self=fight.player[slot],&other=fight.player[1-slot];
    bool grappler=self.judoka();
    int forward=dot(other.pos-self.pos,fight.axis)>0?Right:Left;
    int back=forward==Right?Left:Right,side=seed&256?Far:Near;
    float gap=fight.separation();
    float retreat=dot(other.velocity,self.forward);
    bool shell=other.block>.65f&&!other.guardStun;
    bool open=other.phase()==Return&&other.remaining()>=self.start(Lead);
    bool expectLow=(fight.last.attacker==1-slot&&fight.last.move==Chop)||self.body.legs()>.3f;
    int action=(seed>>16)%100;
    if(fight.last.attacker==1-slot&&isGrab(fight.last.move)&&fight.last.result==Miss&&
       fight.frame-fight.last.frame<16&&gap<1.19f&&choice<74) return gap<.92f?back|Low:Jab;
    if(fight.last.move==Lead&&fight.last.attacker==1-slot&&gap<1.29f) {
        int since=fight.frame-fight.last.frame;
        if(fight.last.result==Miss&&since<10&&choice<79) return gap<.92f?back|Jab:Jab;
        if(fight.last.result!=Miss&&since<27&&choice<78) return choice<48?side|Duck:back|Guard;
    }
    const auto &last=fight.lastContact;
    bool recovering=last.result==Thrown||((last.result==Broken||last.result==Released)&&self.doll.pinUsed);
    if(recovering&&last.attacker!=slot&&fight.frame-last.frame<2*ticksPerSecond&&gap<1.05f&&choice<66)
        return choice<48?Duck|side:back|Guard;
    if(other.move!=Idle&&other.stateAge>=9&&other.phase()!=Return&&choice<(expectLow&&other.move==Chop?90:73)) {
        Height group=moves[other.move].height;
        if(group==LowLine) return Guard|Duck;
        if((group==Grab||group==High)&&choice<22) return Duck;
        return Guard;
    }
    if(self.balance<24&&choice<74) return gap<1.18f?back|Guard:side;
    if(gap>1.52f) return choice<18?forward|side:forward;
    if(expectLow&&!open&&choice>=85) return Duck|Guard;
    if(other.duck>.5f) {
        if(gap<.84f) return back|Low;
        if(gap>1.19f) return choice<50?forward:Kick;
        return choice<59?Kick:Duck|Cross;
    }
    bool inside=gap<.89f;
    int grapple=grappler?(shell?78:48):(shell?38:12);
    if(inside&&retreat<.45f&&!other.stun&&!other.guardStun&&self.balance>=20&&choice<grapple) return Throw;
    if(open&&gap<(grappler?1.16f:1.25f)&&choice<67)
        return gap<.98f?back|Jab:other.remaining()>self.start(Drive)?Cross:Jab;
    if(inside&&choice>=65) return choice<80?back|Guard:Guard;
    if(!inside&&choice<(grappler?(shell?76:56):(shell?32:15)))
        return forward|(retreat<.25f&&(seed&128)?Guard:0);
    if(choice>=92) return side|Guard;
    if(choice>=83) return Guard;
    if(gap>(grappler?1.19f:1.28f)) {
        if(gap>1.38f&&action<52) return forward;
        if(retreat>.45f||action>=84) return forward|Kick;
        return action%2?Low:Kick;
    }
    if(inside&&action<27) return back|Low;
    if(gap<1.03f&&action<49) return back|Jab;
    if(shell&&action<57) return Low;
    if(action<48) return Jab;
    return action<64?Cross:action<74?Low:Kick;
}
uint16_t Game::opponent(int slot) {
    Fighter &self=fight.player[slot],&other=fight.player[1-slot];
    if(mode==Lab && dummy!=Spar) {
        if(dummy==Loop&&recorded) {
            if(cursor==0) self.input&=~attacks;
            int position=cursor;cursor=(cursor+1)%recorded;return tape[position];
        }
        if(dummy==HighGuard) {
            if(lesson==Lesson::MovingGuard&&other.move==Round&&other.stateAge>=9&&other.stateAge<19) return Guard|Far;
            return Guard;
        }
        if(dummy==LowGuard) return Duck|Guard;
        if(dummy==Crouch) return Duck;
        if(dummy==GuardJab) return self.guardStun==1?Jab:Guard;
        if(dummy==RepeatJab||dummy==RepeatCross) return self.phase()==Free ? (dummy==RepeatJab?Jab:Cross):0;
        return 0;
    }
    if(fight.freeze>0) return botKeys&~attacks;
    if(fight.pin.owner>=0) {
        const auto &pin=fight.pin;
        if(pin.escaping) return botKeys=0;
        if(pin.owner==slot) {
            if(self.balance<12) return botKeys=Throw;
            bool react=pin.bridgeAge>=10&&seed%3!=0;
            return botKeys=Guard|(react?pin.lane:0);
        }
        int first=Pin::entry+14+int(seed%19);
        if(pin.age==first||(pin.posted&&pin.age==first+39))
            return botKeys=Throw|((pin.posted!=bool(seed&256))?Far:Near);
        return botKeys=0;
    }
    if(fight.tie.owner>=0) {
        int age=fight.tie.age;
        if(fight.tie.owner==slot) {
            if(fight.tie.move!=Clinch||age!=12+int(seed%13)) return botKeys=0;
            constexpr int throws[]={Jab,Cross,Low,Kick},strikes[]={Low,Jab};
            return botKeys=self.judoka()?throws[(seed>>8)%4]:strikes[(seed>>8)%2];
        }
        if(breakAt>=0&&fight.frame>=breakAt&&fight.tie.move==Clinch&&age<Tie::breakFrames) {
            breakAt=-1;
            return botKeys=Throw;
        }
        if(age<Tie::escapeFrames) return botKeys=0;
        if(fight.tie.move==Clinch&&other.judoka()&&seed%3==1) {
            constexpr int guesses[]={Jab,Kick};
            return botKeys=guesses[(seed>>10)%2];
        }
        return botKeys=seed%3?Guard:0;
    }
    if(!isGrab(other.move)||self.move!=Idle||self.stun||self.guardStun||self.doll.active) breakAt=-1;
    else if(other.stateAge==4) {
        bool ready=self.balance>=18&&dot(self.forward,unit(other.pos-self.pos))>.65f;
        bool anticipate=(seed>>12)%100<(self.guarding?30u:self.judoka()?26u:20u);
        breakAt=ready&&anticipate?fight.frame+16+int((seed>>19)%8):-1;
    }
    const auto &chain=self.punches;
    if(chain.contact>=0&&self.stateAge-chain.contact==2) {
        seed=seed*1664525u+1013904223u;
        const auto &step=boxing[chain.route];
        if(seed%5==0||other.duck>.5f) return botKeys=0;
        if(step.jab!=Unlinked&&(step.cross==Unlinked||seed&256)) return botKeys=Jab;
        if(step.cross!=Unlinked) return botKeys=Cross;
    }
    int away=dot(other.pos-self.pos,fight.axis)>0?Left:Right;
    if(self.doll.active&&self.doll.riseTap&&self.doll.tapWindow) return botKeys=self.doll.tapWindow==10?0:away;
    if(self.doll.canRoll()&&self.doll.brace>.6f&&self.doll.ground<.08f&&seed%3==0) return botKeys=away;
    if(think>0) {--think;botKeys&=~attacks;return botKeys;}
    seed=seed*1664525u+1013904223u;
    int choice=((seed>>16)^seed)%100;
    think=6+(seed>>8)%6;
    if(self.doll.active&&self.vitality>0) {
        if(self.doll.ground>riseTime-.18f&&fight.separation()<1.04f&&choice<53)
            return botKeys=Duck|Guard;
        if(self.doll.canRoll()&&self.doll.ground>=.13f&&choice<48) return botKeys=away;
        if(self.doll.ground>=.21f&&!self.doll.rising) return botKeys=away;
        return botKeys=Guard;
    }
    if(self.stun||self.guardStun||self.move!=Idle) {
        think=std::min(think,self.remaining());
        return botKeys=self.stun||self.guardStun?Guard:0;
    }
    if(other.doll.active) {
        int forward=dot(other.pos-self.pos,fight.axis)>0?Right:Left;
        float gap=fight.separation();
        if(fight.canPin(slot)&&choice<(self.judoka()?86:37)) return botKeys=Throw;
        if(other.doll.ground<.08f&&self.judoka()) {
            think=2;
            return botKeys=gap>1.03f?forward:Guard;
        }
        if(other.doll.ground>=0&&other.doll.ground<.64f&&gap<1.24f&&choice<88)
            return botKeys=choice%2?Low:Kick;
        if(other.doll.ground>1.22f&&gap<1.1f&&choice<58) return botKeys=Jab;
        return botKeys=gap>1.13f?forward:Guard;
    }
    botKeys=standingInput(fight,slot,seed,choice);
    if(botKeys&attacks) breakAt=-1;
    return botKeys;
}
void Game::tick(uint16_t first,uint16_t second,bool step) {
    if(step && training() && (panel==Play||panel==Pause||panel==Stepping)) {panel=Stepping;menuRow=0;}
    else if(panel!=Play) return;
    if(study!=Idle) {
        const auto& action=moves[study];
        int period=isGrab(study)?192:fight.winner>=0?140:fight.player[0].duration(study)+42;
        if(isGrab(study)&&fight.winner<0&&(fight.player[1].doll.active||fight.pin.owner>=0)) period=fight.frame+1;
        if(!step&&fight.frame>=period) reset(true);
        first=fight.frame==0?action.keys:followUp(first)?first:0;
        if(action.afterClinch&&fight.tie.owner==0&&fight.tie.move==Clinch&&fight.tie.age==0) first=facingKeys(action.afterClinch,dot(fight.player[1].pos-fight.player[0].pos,fight.axis)>0);
    }
    shake*=.75f;
    if(countdown>0) {
        fight.player[0].input=first&attacks;
        fight.player[1].input=mode==Solo?0:second&attacks;
        if(--countdown==0) cue={Bell,.50f,0};
        return;
    }
    if(guardLesson()) dummy=twoPlayers||pad[1]?Manual:HighGuard;
    remember();
    bool restartLoop=training()&&dummy==Loop&&recorded&&cursor==0&&fight.winner<0;
    if(fight.winner<0) {
        if(mode==Solo||(training()&&dummy!=Manual)) second=opponent();
        if(recording&&!twoPlayers) {second|=first;first=0;}
        if(recording && recorded<int(tape.size())) tape[recorded++]=second;
    } else first=second=0;
    auto &keys=history[(head+int(tape.size())-1)%int(tape.size())].keys;
    keys={first,second,restartLoop};
    int serial=fight.serial;
    int before=fight.frame;
    bool landed[2]={fight.player[0].doll.landingImpulse>0,fight.player[1].doll.landingImpulse>0};
    fight.tick(first,second);
    if(recording&&(recorded==int(tape.size())||fight.winner>=0)) {
        recording=false;dummy=Loop;cursor=0;
    }
    if(mode!=Lab&&fight.winner<0&&fight.frame!=before&&--timer<=0) {keys.timeout=true;fight.timeout();}
    for(int index:{0,1}) {
        const Fighter &fighter=fight.player[index];
        float pan=index?.4f:-.4f;
        if(fight.frame!=before && fighter.move!=Idle && fighter.stateAge==fighter.start(fighter.move)-4) cue={Swing,.30f,pan};
        if(!landed[index]&&fighter.doll.landingImpulse>0) {
            float amount=sat(fighter.doll.landingImpulse/450.f);
            cue={Ground,.34f+.61f*amount,pan};
            shake=amount*.78f;
        }
    }
    if(fight.serial!=serial) {
        auto &hit=fight.last;
        float amount=sat(hit.impulse/87.f);
        if(hit.result!=Miss) {
            if(training()&&view.catchHit&&hit.result!=Grabbed) panel=Stepping;
            bool guard=hit.result==Blocked||hit.result==Broken||hit.result==Grabbed||hit.result==Pinned||hit.result==Released||hit.result==Clash;
            bool snap=hit.result==Knockout&&fight.player[1-hit.attacker].body.critical();
            if(!hit.landing()) {
                cue={snap?Fracture:guard?Cover:Strike,.34f+.61f*amount,hit.attacker?-.22f:.22f,
                     strikeRegion(hit),hit.impulse};
                shake=amount*(guard?.23f:.78f);
            }
        }
    }
    if(!training()&&fight.winner>=0) {
        if(!scored) {scored=true;if(fight.winner<2) wins[fight.winner]++;}
        if(fight.finishAge==155) lastRound=exchange();
        if(!complete()&&fight.finishAge>155) reset(false);
    }
}
}
