#include "Game.hpp"

namespace fl {
void Game::boot(const Rig *models) {
    fight.rigs=models;
    reset(true);
}
void Game::reset(bool all) {
    if(all) { wins[0]=wins[1]=0;round=1; }
    else round++;
    scored=false; timer=3600;countdown=training()?0:95;
    resets++;
    think=botKeys=cursor=head=available=0;
    seed=mode==Solo?seed*1664525u+1013904223u:3721*round;
    recording=false;shake=0;cue={};
    panel=underlay=Play;
    fight.reset(fight.rigs,training()?(study==Idle?spacing:studySpacing):1.68f,lineup);
}
void Game::remember() {
    if(history.empty()) history.reserve(tape.size());
    LabFrame sample{fight,dummy,cursor,recorded,think,botKeys,seed,recording};
    if(head==int(history.size())) history.push_back(sample);
    else history[head]=sample;
    head=(head+1)%int(tape.size());
    available=std::min(available+1,int(tape.size()));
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
    fight=prior.fight;dummy=prior.dummy;cursor=prior.cursor;recorded=prior.recorded;
    think=prior.think;botKeys=prior.botKeys;seed=prior.seed;recording=prior.recording;
    shake=0;cue={};panel=Stepping;menuRow=0;
}
Site Game::mainInjury(int player) const {
    const Body &body=fight.player[player].body;
    if(body.visionLost()) return body.trauma[LeftEye]>=100?LeftEye:RightEye;
    Site worst=SiteCount;
    float score=0;
    for(int i=0;i<SiteCount;i++) {
        float value=body.trauma[i];
        if(value>=100&&i!=Jaw&&i!=Ribs) value+=100;
        if(value>score) {score=value;worst=Site(i);}
    }
    return worst;
}
void Game::command(Menu command,int ticksBack) {
    auto focusInjury=[&] {
        if(training()) return;
        Site site=mainInjury(inspectPlayer);
        inspectSite=site==SiteCount?Crown:site;
    };
    if(command==Menu::None) return;
    if(command==Menu::Roster||panel==Select) {
        if(command==Menu::Accept) {
            panel=Play;
            this->command(mode==Solo?Menu::Cpu:mode==Lab?Menu::Training:Menu::Local);
            return;
        }
        if(command==Menu::Up||command==Menu::Down) mode=Mode((mode+(command==Menu::Up?2:1))%3);
        if(command==Menu::Training) mode=Lab;
        if(command==Menu::Local) mode=Versus;
        if(command==Menu::Cpu) mode=Solo;
        if(command==Menu::FirstFighter||command==Menu::SecondFighter) lineup[command==Menu::SecondFighter]^=1;
        else if(command!=Menu::Roster) return;
        view={};panel=Select;recording=false;study=Idle;countdown=0;hidden=false;
        fight.reset(fight.rigs,2.35f,lineup);
        resets++;
        return;
    }
    if(command==Menu::Mute) {muted=!muted;return;}
    if(command==Menu::Hud) {hidden=!hidden;return;}
    if(command==Menu::PadSide) {padSwap=!padSwap;return;}
    if(command==Menu::Controls||command==Menu::Body) {
        Panel overlay=command==Menu::Controls?Help:Inspect;
        if(panel==overlay) panel=underlay;
        else {
            if(panel!=Help&&panel!=Inspect) underlay=panel;
            if(overlay==Inspect) focusInjury();
            panel=overlay;
        }
        return;
    }
    if((panel==Help||panel==Inspect)&&(command==Menu::Pause||command==Menu::Cancel||command==Menu::Accept)) {panel=underlay;return;}
    if(command==Menu::Pause||command==Menu::Cancel) {panel=panel==Play?Pause:Play;menuRow=0;return;}
    if(command==Menu::Training||command==Menu::Local||command==Menu::Cpu) {
        mode=command==Menu::Training?Lab:command==Menu::Local?Versus:Solo;
        view={};study=Idle;
        dummy=Manual;slow=volumes=false;hidden=false;reset(true);return;
    }
    if(command==Menu::Reset && (training()||complete()||panel==Pause)) {reset(true);return;}
    if(panel==Help) return;
    if(panel==Inspect) {
        if(command==Menu::Up) inspectSite=(inspectSite+SiteCount-1)%SiteCount;
        if(command==Menu::Down) inspectSite=(inspectSite+1)%SiteCount;
        if(command==Menu::Left||command==Menu::Right) inspectSite=(inspectSite+SiteCount/2)%SiteCount;
        if(command==Menu::Player) {
            inspectPlayer=1-inspectPlayer;
            focusInjury();
        }
        if(!training()||fight.winner>=0) return;
        Fighter &fighter=fight.player[inspectPlayer];
        if(command==Menu::Surge) {
            if(fighter.body.adrenaline>.99f) {fighter.body.adrenaline=0;fighter.body.surge=0;}
            else fighter.body.stress(1);
        }
        if(command==Menu::Add||command==Menu::Break) {
            fighter.body.load(Site(inspectSite),command==Menu::Break?100:25);
            if(fighter.move!=Idle && !fighter.body.can(fighter.move,fighter.leadSide())) {
                fighter.interrupt();
            }
            if(fight.tie.owner==inspectPlayer&&!fighter.body.can(fight.tie.move,fighter.leadSide())) {
                for(auto &participant:fight.player) participant.interrupt();
                fight.tie={};
            }
            if(fight.pin.owner==inspectPlayer&&!fighter.body.can(Clinch,fighter.leadSide())) {
                fight.pin.escaping=true;
                fight.pin.age=std::min(fight.pin.age,Pin::entry);
            }
            fight.checkFinish();
        }
        return;
    }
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
    if(command==Menu::Previous) {rewind(ticksBack);return;}
    if(command==Menu::Meter) view.meter=!view.meter;
    if(command==Menu::Study||(command>=Menu::StudyLead&&command<=Menu::StudyClinch)) {
        if(command==Menu::Study) study=study==Idle?Round:Idle;
        else study=Move(int(command)-int(Menu::StudyLead)+1);
        studySpacing=study>=Trip||study==ShortKnee?.72f:study==Hook?.86f:study==Lead?1.12f:study==Push?1.32f:1.22f;
        if(dummy>Crouch) dummy=Manual;
        reset(true);return;
    }
    if(command==Menu::Orbit) {
        view.focus=(view.focus+1)%4;
        view.azimuth=view.focus==2?.51f:view.focus==3?-.51f:0.f;
        view.elevation=.09f;view.range=1;view.offset=0;
    }
    if(command==Menu::Clay) view.clay=!view.clay;
    if(command==Menu::Catch) view.catchHit=!view.catchHit;
    if(command==Menu::ZoomIn||command==Menu::ZoomOut) view.zoom(command==Menu::ZoomIn?.12f:-.12f);
    if(command==Menu::Dummy) {
        recording=false;dummy=Dummy((dummy+1)%(study!=Idle?Crouch+1:recorded?Loop+1:Spar+1));cursor=think=0;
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
uint16_t Game::opponent() {
    Fighter &self=fight.player[1],&other=fight.player[0];
    if(mode==Lab && dummy!=Spar) {
        if(dummy==Loop&&recorded) {
            if(cursor==0) self.input&=~attacks;
            int position=cursor;cursor=(cursor+1)%recorded;return tape[position];
        }
        if(dummy==HighGuard) return Guard;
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
        if(pin.owner==1) {
            if(self.balance<12) return botKeys=Throw;
            bool react=pin.bridgeAge>=10&&seed%3!=0;
            return botKeys=Guard|(react?pin.lane:0);
        }
        int first=15+int(seed%24);
        if(pin.age==first||pin.age==first+32)
            return botKeys=Throw|((pin.posted!=bool(seed&256))?Far:Near);
        return botKeys=0;
    }
    if(fight.tie.owner>=0) {
        int age=fight.tie.age;
        if(fight.tie.owner==1) {
            if(fight.tie.move!=Clinch||age!=12+int(seed%13)) return botKeys=0;
            constexpr int choices[]={Throw,Low,Jab,Cross};
            return botKeys=choices[(seed>>8)%(self.judoka()?4:2)];
        }
        if(age==5&&seed%4==0) return botKeys=Throw;
        return botKeys=fight.tie.move==Clinch&&age>=8&&seed%3?Guard:0;
    }
    const auto &chain=self.punches;
    if(chain.contact>=0&&self.stateAge-chain.contact==2) {
        seed=seed*1664525u+1013904223u;
        const auto &step=boxing[chain.route];
        if(seed%5==0||other.duck>.5f) return botKeys=0;
        if(step.jab!=Unlinked&&(step.cross==Unlinked||seed&256)) return botKeys=Jab;
        if(step.cross!=Unlinked) return botKeys=Cross;
    }
    if(think-->0) {botKeys&=~attacks;return botKeys;}
    seed=seed*1664525u+1013904223u;
    int choice=(seed>>16)%100;
    think=5+choice%7;
    if(self.doll.active&&self.vitality>0) return botKeys=self.doll.canRoll()&&choice<48?(choice%2?Far:Near):Guard;
    if(self.stun||self.move!=Idle) return botKeys=0;
    int forward=dot(self.forward,fight.axis)>0?Right:Left;
    int back=forward==Right?Left:Right;
    float gap=fight.separation();
    if(other.doll.active) {
        if(fight.canPin(1)&&choice<65) return botKeys=Throw;
        if(other.doll.ground>1.22f&&gap<1.1f&&choice<58) return botKeys=Jab;
        return botKeys=gap>1.13f?forward:Guard;
    }
    bool expectLow=(fight.last.attacker==0&&fight.last.move==Chop)||self.body.legs()>.3f;
    if(other.move!=Idle&&other.stateAge>=6&&other.phase()!=Return&&choice<(expectLow&&other.move==Chop?90:73)) {
        Height group=moves[other.move].height;
        return botKeys=group==LowLine?Guard|Duck:group==Grab||(group==High&&choice<22)?Duck:Guard;
    }
    float retreat=std::max(0.f,dot(other.velocity,self.forward));
    if(fight.last.move==Lead&&fight.last.attacker==0&&reaction()<36&&gap<1.34f&&other.move!=Idle&&choice<89)
        return botKeys=choice<62?Guard:Duck;
    if(retreat>.45f&&gap<1.46f&&choice<55&&self.body.can(Push,self.leadSide())) return botKeys=forward|Kick;
    if(gap>1.49f-.18f*retreat) return botKeys=forward;
    bool missed=fight.last.attacker==1&&fight.last.result==Miss;
    if(missed&&gap>.8f&&other.duck>.5f) return botKeys=forward;
    if(expectLow&&other.phase()==Return&&other.remaining()>=self.start(Lead)&&gap<1.19f&&self.body.can(Lead,self.leadSide())&&choice<66) return botKeys=Jab;
    if(expectLow&&other.phase()!=Return&&choice>=73) return botKeys=Duck|Guard;
    if(other.duck>.5f) {
        bool kick=self.body.can(Round,self.leadSide());
        if(kick&&gap<.76f) return botKeys=back|Low;
        if(gap>(kick?1.35f:1.1f)-.21f*retreat) return botKeys=forward;
        if(choice<12) return botKeys=Guard|Duck;
        if(kick&&choice<59) return botKeys=Kick;
        if(self.body.can(BodyCross,self.leadSide())) return botKeys=Duck|Cross;
        return botKeys=kick?Kick:gap<1.f?back:choice%2?Far:Near;
    }
    if(choice<15) return botKeys=Guard;
    if(choice<23) return botKeys=gap<1.32f?back:forward;
    if(choice<33) return botKeys=choice%2?Far:Near;
    if(gap<.76f&&choice<47&&self.body.can(ShortKnee,self.leadSide())) return botKeys=back|Low;
    if(gap<.77f&&retreat<.48f&&choice<75&&self.body.can(Trip,self.leadSide())) {
        if(self.judoka()&&choice<66) return botKeys=Throw|forward;
        return botKeys=Throw|(choice%3==0?back:choice%3==1?forward:0);
    }
    if(gap>1.12f&&choice>=82&&self.body.can(Push,self.leadSide())) return botKeys=forward|Kick;
    if(retreat>.48f&&gap<1.13f&&self.body.can(Drive,self.leadSide())) return botKeys=Cross;
    if(gap>1.32f&&choice<74) return botKeys=forward;
    constexpr Move options[]={Lead,Drive,Chop,Round};
    constexpr int buttons[]={Jab,Cross,Low,Kick};
    for(int offset=0;offset<4;offset++) {
        int index=(choice+offset)%4;
        if(self.body.can(options[index],self.leadSide())) return botKeys=buttons[index];
    }
    return botKeys=Guard;
}
void Game::tick(uint16_t first,uint16_t second,bool step) {
    if(step && training() && (panel==Play||panel==Pause||panel==Stepping)) {panel=Stepping;menuRow=0;}
    else if(panel!=Play) return;
    if(study!=Idle) {
        constexpr uint16_t inputs[]={0,Jab,Cross,Duck|Cross,Left|Jab,Low,Kick,Right|Kick,Left|Low,Throw,Throw|Left,Right|Throw};
        static_assert(std::size(inputs)==std::size(studyCommands));
        int period=study>=Trip?192:fight.winner>=0?140:fight.player[0].duration(study)+42;
        if(study>=Trip&&fight.winner<0&&(fight.player[1].doll.active||fight.pin.owner>=0)) period=fight.frame+1;
        if(!step&&fight.frame>=period) reset(true);
        first=fight.frame==0?inputs[study]:followUp(first)?first:0;
    }
    if(training()) remember();
    shake*=.75f;
    if(countdown>0) {
        fight.player[0].input=first&attacks;
        fight.player[1].input=mode==Solo?0:second&attacks;
        if(--countdown==0) cue={Bell,.50f,0};
        return;
    }
    if(fight.winner<0) {
        if(mode==Solo||(training()&&dummy!=Manual)) second=opponent();
        if(recording && recorded<int(tape.size())) tape[recorded++]=second;
    } else first=second=0;
    int serial=fight.serial;
    int before=fight.frame;
    bool landed[2]={bool(fight.player[0].doll.landed),bool(fight.player[1].doll.landed)};
    Site previous[2]={fight.player[0].body.recent,fight.player[1].body.recent};
    fight.tick(first,second);
    if(recording&&(recorded==int(tape.size())||fight.winner>=0)) {
        recording=false;dummy=Loop;cursor=0;
    }
    if(mode!=Lab&&fight.winner<0&&fight.frame!=before&&--timer<=0) fight.timeout();
    for(int index:{0,1}) {
        const Fighter &fighter=fight.player[index];
        float pan=index?.4f:-.4f;
        if(fight.frame!=before && fighter.move!=Idle && fighter.stateAge==fighter.start(fighter.move)-4) cue={Swing,.30f,pan};
        if(!landed[index]&&fighter.doll.landed) cue={Ground,.57f,pan};
    }
    if(fight.serial!=serial) {
        auto &hit=fight.last;
        float amount=sat(hit.impulse/87.f);
        if(hit.result!=Miss) {
            if(training()&&view.catchHit&&hit.result!=Grabbed) panel=Stepping;
            bool guard=hit.result==Blocked||hit.result==Broken||hit.result==Grabbed||hit.result==Pinned||hit.result==Released;
            bool snap=previous[0]!=fight.player[0].body.recent||previous[1]!=fight.player[1].body.recent;
            bool landing=hit.move>=Trip&&(hit.result==Thrown||hit.result==Knockout);
            cue={snap?Fracture:landing?Ground:guard?Cover:Strike,.34f+.61f*amount,hit.attacker?-.22f:.22f};
            shake=amount*(guard?.23f:.78f);
        }
    }
    if(!training()&&fight.winner>=0) {
        if(!scored) {scored=true;if(fight.winner<2) wins[fight.winner]++;}
        if(!complete()&&fight.finishAge>155) reset(false);
    }
}
}
