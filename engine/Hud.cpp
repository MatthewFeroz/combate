#include "Hud.hpp"
#include "Contact.hpp"
#include <cctype>
#include <string>

namespace fl {
namespace {
constexpr Color bone=rgb(0xf3ead6),ash=rgb(0x8f897d),red=rgb(0xe0333a),ink=rgb(0x0a0908),hair=rgb(0xf3ead6,66),quiet=rgb(0xf3ead6,158);
constexpr float reach=474,gap=47,injuryFloor=40;
constexpr const char *dummies[]={"Idle","High guard","Low guard","Crouch","Guard > Jab","Jab loop","Cross loop","Sparring","Playback"};
constexpr const char *phases[]={"Ready","Startup","Active","Recovery","Hit stun","Guard","Crouch","Down","Held","Out"};
constexpr const char *results[]={"","Miss","Contact","Blocked","Guard break","Counter","Escape","Thrown","Stoppage","Grip","Pin","Release","Clash"};
constexpr const char *heights[]={"High","Mid","Low","Grab"};
const char *raw(const std::string &value) {return value.c_str();}
template<class Value> Value raw(const Value &value) {return value;}
template<class... Args> std::string text(const char *format,Args... args) {
    char data[150];std::snprintf(data,sizeof data,format,raw(args)...);return data;
}
std::string caps(std::string_view source) {
    std::string result(source);
    for(char &letter:result) letter=char(std::toupper(static_cast<unsigned char>(letter)));
    return result;
}
std::string siteName(Site site) {
    std::string name=siteNames[site];
    if(name.size()>2&&name[1]==' ') name=(name[0]=='L'?"Left":"Right")+name.substr(1);
    return name;
}
std::string siteLabel(Site site) {return caps(siteName(site));}
Color fade(Color color,float amount) {return opacity(color,(color>>24)/255.f*amount);}
Color injuryColor(float trauma) {return trauma>0?opacity(red,.5f+.5f*sat(trauma/75)):fade(ash,.7f);}
void gradient(Canvas &ui,float top,float height,Color start,Color end) {
    ui.quad({0,top},{ui.width,top},{ui.width,top+height},{0,top+height},start,end);
}
void frame(Canvas &ui,float left,float top,float wide,float high,Color color) {
    ui.rect(left,top,wide,1,color);ui.rect(left,top+high-1,wide,1,color);
    ui.rect(left,top+1,1,high-2,color);ui.rect(left+wide-1,top+1,1,high-2,color);
}
void series(Canvas &ui,float x,float baseline,float size,Color color,const std::vector<std::string> &items,float anchor=0) {
    float tracking=size*.3f,space=size*1.1f,total=0;
    for(auto &item:items) total+=ui.measure(item,size,Normal,tracking)+2*space+2;
    float pen=x-(total-2*space-2)*anchor;
    for(size_t index=0;index<items.size();index++) {
        if(index) {ui.rect(pen+space,baseline-size*.38f,2,2,fade(color,.7f));pen+=2*space+2;}
        ui.label(items[index],pen,baseline,size,color,Normal,0,tracking);
        pen+=ui.measure(items[index],size,Normal,tracking);
    }
}
const char* playerLabel(const Game& game,int slot) {
    if(!game.frontEnd) return slot?"P2":"P1";
    bool alternate=slot&&game.lineup[0]==game.lineup[1];
    if(game.lineup[slot]) return alternate?"IVORY":"BLACK";
    return alternate?"BLUE":"WHITE";
}
const char* kitName(const Game& game,int slot) {
    bool alternate=slot&&game.lineup[0]==game.lineup[1];
    if(game.lineup[slot]) return alternate?"IVORY / TEAL":"BLACK / RED";
    return alternate?"BLUE GI":"WHITE GI";
}
#include "ButtonIcons.inl"
std::string keyLabel(const Game &game,int player,Command action) {return caps(game.button(player,action));}
std::string confirmKey(const Game &game) {return game.padMenus()?caps(game.menuButton(Low)):"ENTER";}
std::string cancelKey(const Game &game) {return game.padMenus()?caps(game.menuButton(Kick)):"ESC";}
void fitted(Canvas &ui,std::string_view words,float x,float baseline,float size,float room,Color color,float anchor,float tracking=0) {
    float wide=ui.measure(words,size,Normal,tracking),scale=std::min(1.f,room/std::max(wide,1.f));
    ui.label(words,x,baseline,size*scale,color,Normal,anchor,tracking*scale);
}
struct Hint {std::string key,word;};
struct Prompt {int player;std::vector<Hint> hints;};
float hintRow(const Game &game,Canvas &ui,float left,float baseline,const Prompt &row,Color tint,bool draw) {
    float pen=left,space=0;
    auto word=[&](const std::string &value,Color color) {
        if(draw) ui.label(value,pen,baseline,11,color,Normal,0,2.6f);
        pen+=ui.measure(value,11,Normal,2.6f);
    };
    if(row.player>=0) {word(playerLabel(game,row.player),fade(tint,.6f));pen+=16;}
    for(const Hint &hint:row.hints) {
        pen+=space;
        if(!hint.key.empty()) {
            float wide=buttonLabel(ui,hint.key,pen,baseline-4.5f,19,tint,draw);
            pen+=wide+(hint.word.empty()?0:9);
        }
        if(!hint.word.empty()) word(hint.word,tint);
        space=hint.word.empty()?6:22;
    }
    return pen-left;
}
void hints(const Game &game,Canvas &ui,float x,float baseline,const Prompt &row,Color tint,float anchor) {
    hintRow(game,ui,x-hintRow(game,ui,0,baseline,row,tint,false)*anchor,baseline,row,tint,true);
}
constexpr Color startup=rgb(0xffb962),active=rgb(0x97df91),recovery=rgb(0x657ab3),clinch=rgb(0xcb9dea),guard=rgb(0x51818b),cover=rgb(0x9bcbd7);
Phase displayPhase(const Fight &fight,int index) {
    if(fight.tie.owner>=0||fight.pin.owner>=0) return Held;
    const Fighter &fighter=fight.player[index];
    const auto &other=fight.player[1-index].doll;
    if(fighter.stun&&(fight.last.result==Broken||(other.active&&other.thrownBy!=Idle))) return Return;
    return fighter.visiblePhase();
}
std::string actionCaption(const Fight &fight,int index) {
    const auto &pin=fight.pin;
    const auto &tie=fight.tie;
    const auto &f=fight.player[index];
    if(pin.owner>=0) {
        bool top=pin.owner==index;
        if(pin.escaping) return text("Pin / %s / %d",fight.last.result==Broken?"Escape":"Release",pin.releasing);
        if(pin.lane) {
            const char *post=pin.postHeld(f)?"Posting":pin.posted||f.balance<Pin::postCost?"No post":"Defend";
            return text("Bridge / %s / %d",top?post:"Escape attempt",pin.bridgeAge);
        }
        const char *upper=pin.age<Pin::entry?"Entry":pin.pressure>.5f?"Pressure":"Top";
        return text("Pin / %s / %d",top?upper:"Bottom",pin.age);
    }
    if(tie.owner>=0) {
        const char *role=tie.owner!=index?"Held":tie.move==Clinch?"Grip":"Attack";
        return text("%s / %s / %d",moves[tie.move].name,role,tie.age);
    }
    auto phase=displayPhase(fight,index);
    const char *name=f.guardStun?"Block stun":phases[phase];
    if(f.move==Idle) return name;
    if(f.connected&&f.contactAge>=0&&(phase==Windup||phase==Live)) {
        name=f.contactAge>=f.stateAge-1?"Deflected":"Follow-through";
        for(const auto *hit:{&fight.lastContact,&fight.trade}) {
            int elapsed=fight.frame-hit->frame;
            if(hit->attacker!=index||hit->move!=f.move||elapsed<1||elapsed>f.stateAge) continue;
            if(hit->result==Hit||hit->result==Blocked||hit->result==Counter||hit->result==Crushed||hit->result==Knockout||hit->result==Clash)
                name=elapsed==1?results[hit->result]:"Follow-through";
        }
    }
    return text("%s / %s / %d",moves[f.move].name,name,f.stateAge);
}
Color tickColor(const Fight &before,const Fight &after,int index) {
    if(before.freeze) return bone;
    const Fighter &prior=before.player[index],&fighter=after.player[index];
    Phase phase=displayPhase(after,index);
    if(phase==Held) return clinch;
    if(prior.stun==1&&!fighter.stun) phase=displayPhase(before,index);
    if(prior.doll.active||fighter.doll.active||phase==Stunned||fighter.vitality<=0) return red;
    if(prior.guardStun||fighter.guardStun) return cover;
    if(prior.move!=Idle&&fighter.move==Idle) return recovery;
    switch(phase) {
        case Windup:return startup;
        case Live:return active;
        case Return:return recovery;
        case Shield:return guard;
        default:return rgb(0x414a50);
    }
}
std::string inputLabel(uint16_t buttons) {
    constexpr const char *names[]={"Left","Right","Far","Near","Guard","Duck","Jab","Cross","Low","Kick","Throw"};
    std::string label;
    for(int bit=0;bit<11;bit++) if(buttons&(1<<bit)) {
        if(!label.empty()) label+=" + ";
        label+=names[bit];
    }
    return label.empty()?"Neutral":label;
}
void frameMeter(Canvas &ui,const Game &game,Hud &hud) {
    float left=ui.width*.5f-596,top=ui.height-174;
    ui.rect(0,top-5,ui.width,66,opacity(ink,.89f));
    ui.rect(0,top-5,ui.width,1,hair);
    ui.label("INPUT   60 TICKS",left,top+11,10.5f,bone,Normal,0,2.2f);
    float legend=left+232;
    auto key=[&](Color color,const char *name) {
        ui.rect(legend,top+2,8,8,color);
        ui.label(name,legend+15,top+11,12,ash);
        legend+=ui.measure(name,12)+36;
    };
    key(startup,"Startup");key(active,"Active");key(recovery,"Recovery");key(guard,"Guard");key(cover,"Block stun");
    key(red,"Stun / down");key(clinch,"Clinch");key(bone,"Hitstop");
    int selected=0;
    for(int age=0;age<60;age++) {
        float pos=left+232+(59-age)*16;
        bool present=age<game.available;
        if(present&&age>0) {
            Widget cell{pos,top+15,16,41,Menu::Previous,age};
            hud.widgets.push_back(cell);
            if(cell.contains(hud.mouse)) selected=age;
        }
        const Fight &after=game.past(present?age:0),&before=game.past(present?age+1:0);
        for(int index:{0,1}) {
            float row=top+19+index*20;
            ui.rect(pos,row,age%10==0?12:14,14,present?tickColor(before,after,index):fade(hair,.6f));
            if(present&&(after.player[index].input&~before.player[index].input&attacks)) {
                ui.rect(pos,row,7,7,ink);
                ui.rect(pos+1,row+1,5,5,bone);
            }
        }
        if(present&&age==selected) ui.rect(pos-1,top+16,age%10==0?14:16,2,bone);
    }
    const Fight &sample=game.past(selected);
    for(int index:{0,1}) {
        float row=top+31+index*20;
        ui.label(playerLabel(game,index),left,row,12,ash,Normal,0,1.5f);
        std::string label=inputLabel(sample.player[index].input);
        ui.label(label,left+32,row,13*std::min(1.f,188/ui.measure(label,13)),bone);
    }
    ui.label(selected?text("-%d ticks     F %05d     Click to rewind",selected,sample.frame):"Click an earlier tick to rewind",left+1192,top+11,12,selected?bone:ash,Normal,1);
}
const char *effect(const Fighter &fighter,Site site) {
    const Body &body=fighter.body;
    if(site==SiteCount) return "";
    bool out=body.injury(site)>=100;
    if(eyeSite(site)) return out?"Vision stoppage":body.injury(site)>32?"Eye closing":"Eye hurt";
    if(out&&body.stopped()) return "Stoppage";
    if(site==Ribs||site==Spine||site==Pelvis) return "Slower stamina recovery";
    if(site<LShoulder) return "Pain reduces power";
    bool right=site>=RightShoulder;
    if(site>=sideSite(LThigh,right)) return out?"Weaker kicks":"Slower steps";
    bool lead=right==(fighter.leadSide()!=0);
    return lead?"Weaker jab and hook":"Weaker cross";
}
float wake(const Game &game) {
    const Fight &fight=game.fight;
    if(game.training()||game.countdown||game.timer<=600||fight.winner>=0||fight.tie.owner>=0||fight.pin.owner>=0) return 1;
    for(const Fighter &fighter:fight.player) if(fighter.doll.active) return 1;
    if(fight.lastContact.result==Quiet) return .6f;
    return 1-.4f*ramp(70,130,fight.frame-fight.lastContact.frame);
}
void vitals(Canvas &ui,const Game &game,const Hud &hud,float level) {
    const Fight &fight=game.fight;
    float center=ui.width*.5f,span=reach-gap;
    for(int index:{0,1}) {
        const Fighter &fighter=fight.player[index];
        const Body &body=fighter.body;
        float way=index?1.f:-1.f,inner=center+way*gap,outer=center+way*reach;
        auto bar=[&](float from,float to,float top,float high,Color color) {
            float first=inner+way*span*from,last=inner+way*span*to;
            ui.rect(std::min(first,last),top,std::abs(last-first),high,color);
        };
        float health=sat(fighter.vitality/maxVitality);
        bar(0,1,38,3,opacity(bone,.26f*level));
        if(fighter.recoverable>0) bar(health,sat(health+fighter.recoverable/maxVitality),38,3,rgb(0x9099a1));
        for(const Impact *hit:{&fight.lastContact,&fight.trade}) {
            int age=fight.frame-hit->frame;
            if(hit->result==Quiet||hit->attacker==index||age<0||age>=54) continue;
            bar(health,std::min(1.f,health+hit->damage/maxVitality*(1-ramp(18,54,age))),38,3,red);
        }
        bar(0,health,38,3,opacity(bone,fighter.recoverable>0?1.f:level));
        if(game.training()) bar(0,1,45,2,opacity(ash,.21f*level));
        bar(0,sat(fighter.balance*.01f),45,game.training()?2:1,opacity(ash,level));
        const char *name=hud.names[fighter.id]?hud.names[fighter.id]:fighter.stats().name;
        ui.label(game.lineup[0]==game.lineup[1]?kitName(game,index):caps(name),outer,64,12.5f,opacity(bone,level),Normal,index?1.f:0.f,4.2f);
        Site site=game.mainInjury(index);
        bool hurt=site!=SiteCount&&(game.training()||body.injury(site)>=injuryFloor);
        if(hurt) ui.label(siteLabel(site),inner,64,12.5f,fade(injuryColor(body.injury(site)),std::max(level,.85f)),Normal,index?0.f:1.f,4.2f);
        if(!game.training()) for(int dot=0;dot<2;dot++) {
            ui.rect(inner+way*(2+7.f*dot)-.75f,23,1.5f,8,dot<game.wins[index]?opacity(bone,level):opacity(bone,.24f*level));
        }
        if(!game.training()) continue;
        bool bot=index&&(game.dummy!=Manual||game.practicing());
        std::string state=actionCaption(fight,index);
        if(fight.pin.owner<0&&fight.tie.owner<0&&fighter.phase()==Free) {
            if(body.surge&&body.pain-body.felt()>.06f) state="Pain dulled";
            else if(bot) state="CPU";
            else if(length2(fighter.pos)>=sq(ringRadius-.01f)) state="Edge  /  Circle or step in";
            else if(onHardwood(fighter.pos)) state="Hardwood  /  2x throw impact";
            else if(game.pad[index]) state="Gamepad";
        }
        ui.label(caps(state),outer,82,10.5f,quiet,Normal,index?1.f:0.f,1.6f);
        std::string note=site!=SiteCount?effect(fighter,site):text("%.0f KG   %.0f CM",fighter.stats().kg,fighter.stats().height*100);
        ui.label(caps(note),inner,82,10.5f,quiet,Normal,index?0.f:1.f,1.6f);
    }
    if(game.training()) ui.label(text("%.2f M",fight.separation()),center,47,16,bone,Light,.5f,1);
    else ui.label(text("%d",(game.timer+59)/60),center,49,25.5f,opacity(bone,level),Light,.5f,1);
}
std::string impactLabel(const Impact &hit) {
    if(hit.landing()&&onHardwood(hit.point)) return text("%.0f DMG   /   HARDWOOD 2X",hit.damage);
    if(hit.region==Base&&hit.damage>0) return text("%.0f DMG   /   %.0f INJURY",hit.damage,hit.localDamage);
    if(hit.region==Base||hit.site==LHand||hit.site==RightHand) return text("%.0f INJURY",hit.localDamage);
    return text("%.0f DMG",hit.damage);
}
void throwMenu(Canvas &ui,float center,float middle,const std::array<std::string,4> &keys,Move picked,bool guessing,bool shut) {
    constexpr Move options[]={BodyDrop,HipThrow,Sasae,ShoulderThrow};
    for(int index=0;index<4;index++) {
        Move move=options[index];
        bool chosen=guessing?picked==(index<2?HipThrow:ShortKnee):picked==move;
        Color tint=chosen?clinch:shut?fade(bone,.55f):bone;
        float x=center+(index%2?26.f:-190.f),y=middle+(index<2?-20.f:18.f);
        float wide=buttonLabel(ui,keys[index],x,y,26,tint,true);
        ui.label(caps(moves[move].name),x+wide+10,y+5,13,tint,Normal,0,2);
    }
}
void readout(Canvas &ui,const Game &game) {
    float center=ui.width*.5f,base=ui.height-(game.practicing()?112:game.training()?72:80);
    const Fight &fight=game.fight;
    const auto &hit=fight.last;
    int down=fight.player[0].doll.canGroundKick()?0:fight.player[1].doll.canGroundKick()?1:-1;
    bool falling=hit.result==Grabbed&&fight.player[1-hit.attacker].doll.active&&fight.player[1-hit.attacker].doll.ground<0;
    bool soloRecording=!game.twoPlayers&&game.recording;
    auto key=[&](int player,Command button){
        return soloRecording&&!game.pad[player]?caps(game.controls.bindings.name(Single,button)):keyLabel(game,player,button);
    };
    auto grab=[&](int player){return key(player,Throw);};
    auto guard=[&](int player){return key(player,Guard);};
    auto steer=[&](int player){return key(player,Far)+" / "+key(player,Near);};
    auto sway=[&](int player){return key(player,Left)+" / "+key(player,Right);};
    std::vector<std::string> head,tail;
    std::vector<Prompt> rows;
    Color accent=bone;
    float clock=-1;
    if(fight.winner>=0) {
        bool stopped=hit.result==Knockout||fight.visionStop();
        head={fight.winner==2?"DRAW":playerLabel(game,fight.winner),fight.visionStop()?"VISION STOPPAGE":"STOPPAGE"};
        if(stopped&&hit.hits>1) tail={caps(boxing[hit.route].label),text("%d HITS",hit.hits),text("%.0f DMG",hit.totalDamage)};
        else if(stopped) tail={caps(moves[hit.move].name),hit.site==SiteCount?"CONTACT":siteLabel(hit.site),impactLabel(hit)};
        rows.push_back({-1,{{"T","RESET"}}});
    } else if(fight.pin.owner>=0) {
        const auto &pin=fight.pin;
        int owner=pin.owner,defender=1-owner;
        if(pin.escaping) head={fight.player[defender].doll.rollTime>=0?"ESCAPED":"RELEASE"};
        else if(pin.lane) {
            std::string lane=key(owner,pin.lane==Far?Far:Near);
            rows.push_back({defender,{{"","BRIDGE"}}});
            if(pin.posted||fight.player[owner].balance<Pin::postCost) rows.push_back({-1,{{"","BREAKING FREE"}}});
            else rows.push_back({owner,{{guard(owner),"+"},{lane,pin.postHeld(fight.player[owner])?"POSTING   KEEP HOLDING":"HOLD TO POST"}}});
            clock=1-float(pin.bridgeAge)/Pin::bridgeFrames;
        } else {
            rows.push_back({owner,{{guard(owner),pin.posted?"POSTED   HOLD PIN":"HOLD TO PIN"},{grab(owner),"RELEASE"}}});
            if(pin.age<Pin::entry) rows.push_back({defender,{{grab(defender),"TAP TO ESCAPE"}}});
            else rows.push_back({defender,{{steer(defender),"+"},{grab(defender),pin.posted?"BRIDGE AGAIN":"BRIDGE"}}});
            int limit=(fight.player[owner].input&Guard)&&fight.player[owner].balance>0?Pin::limit:Pin::loose;
            clock=1-float(pin.age)/limit;
        }
    } else if(fight.tie.owner>=0) {
        int owner=fight.tie.owner,defender=1-owner;
        const auto &tie=fight.tie;
        if(tie.move==Clinch) {
            bool shared=!game.practicing()&&(game.twoPlayers||game.pad[1]),grappler=fight.player[owner].judoka();
            int viewer=shared?owner:soloRecording?1:0;
            bool attacking=viewer==owner,open=tie.age<Tie::breakFrames;
            std::string light=key(owner,Low),jab=key(owner,Jab);
            float middle=ui.height-(game.training()?178.f:184.f);
            gradient(ui,ui.height-300,300,opacity(ink,0),opacity(ink,.88f));
            series(ui,center,middle-62,12.5f,attacking?bone:clinch,{playerLabel(game,owner),attacking&&!shared?"YOU HAVE THE GRIP":"HAS THE GRIP"},.5f);
            const Fighter &self=fight.player[defender];
            Move picked=shared?Idle:attacking?tie.choice:self.buffer?self.pending:Idle;
            if(grappler) throwMenu(ui,center,middle,{key(viewer,Jab),key(viewer,Cross),key(viewer,Low),key(viewer,Kick)},picked,!attacking,!attacking&&open);
            std::vector<Prompt> lines;
            if(attacking&&!grappler) hints(game,ui,center,middle+5,{owner,{{jab,"HOOK"},{light,"KNEE"}}},bone,.5f);
            if(shared||!attacking) {
                if(open) lines.push_back({defender,{{grab(defender),"TAP TO BREAK THE GRIP"}}});
                else if(grappler) lines.push_back({defender,{{"","HOLD A PUNCH TO STOP THE TOP ROW, A KICK TO STOP THE BOTTOM"}}});
                else lines.push_back({defender,{{guard(defender),"STOPS THE KNEE"},{key(defender,Duck),"SLIPS THE HOOK"}}});
            }
            float line=middle+72;
            for(auto &row:lines) {hints(game,ui,center,line,row,bone,.5f);line+=25;}
            float left=open?1-float(tie.age)/Tie::breakFrames:1-float(tie.age-Tie::breakFrames)/(Tie::choiceFrames-Tie::breakFrames);
            ui.rect(center-90,middle-53,180,2,hair);
            ui.rect(center-90*sat(left),middle-54,180*sat(left),3,open?clinch:bone);
            return;
        }
        head={caps(moves[tie.move].name)};
        rows.push_back({defender,{{guard(defender),"HOLD TO BRACE"}}});
        clock=1-float(fight.tie.age)/fight.tie.duration();
    } else if(falling) {
        int defender=1-hit.attacker;
        rows.push_back({defender,{{guard(defender),"BRACE"},{sway(defender)+" TWICE","ROLL ON LANDING"}}});
        clock=fight.player[defender].doll.brace;
    } else if(down>=0) {
        if(hit.hits&&hit.attacker!=down) head={siteLabel(hit.site),impactLabel(hit)};
        else if(fight.player[down].doll.brace>.5f) head={"BRACED"};
        int owner=1-down;
        const auto &fighter=fight.player[down];
        std::string stand=sway(down);
        if(fighter.doll.canRoll()) {
            rows.push_back({down,{{stand,"RISE"},{stand,"TWICE TO ROLL"}}});
            clock=1-fighter.doll.ground/Doll::rollLimit;
        }
        std::string kick=key(owner,Kick);
        const char *kickLabel=fight.canStomp(owner)?"STOMP":"KICK";
        std::string low=key(owner,Low);
        if(fight.canPin(owner)) rows.push_back({owner,{{kick,kickLabel},{low,"LOW KICK"},{grab(owner),"PIN"}}});
        else if(fight.player[owner].move==Idle&&!fight.player[owner].stun&&!fight.player[owner].guardStun)
            rows.push_back({owner,{{kick,kickLabel},{low,"LOW KICK"}}});
        if(!fighter.doll.canRoll()&&!rows.empty()) clock=1-fighter.doll.ground/Doll::rearPlant;
    } else if(isGrab(hit.move)&&hit.result==Miss) {
        if(!game.training()&&game.reaction()>32) return;
        head={caps(moves[hit.move].name),"NO GRIP"};
    } else if(!game.training()) {
        if(game.reaction()>32||!isGrab(hit.move)) return;
        if(hit.result==Broken) {
            int back=1;
            while(back<=game.available&&game.past(back).serial==fight.serial) ++back;
            if(back>game.available||game.past(back).pin.owner>=0) return;
            const auto &tie=game.past(back).tie;
            if(tie.owner<0) head={"GRIPS CLASHED"};
            else if(tie.move==Sasae&&tie.age==Tie::blockFrame) head={"FOOT BLOCK MISSED"};
            else if(tie.move==Clinch&&tie.age>=Tie::choiceFrames) head={"CLINCH EXPIRED"};
            else if(tie.move==Clinch&&tie.age>=Tie::breakFrames) head={playerLabel(game,1-tie.owner),"READ THE THROW"};
            else head={playerLabel(game,1-tie.owner),"BROKE THE GRIP"};
        } else return;
    } else if(game.recording) {
        head={"REC",game.twoPlayers?playerLabel(game,1):"RIVAL WITH SOLO KEYS",text("%03d / 600",game.recorded)};
        rows.push_back({-1,{{"C","STOP AND LOOP"}}});
    } else if(fight.trade.hits>0&&hit.hits>0) {
        head={"TRADE",caps(moves[hit.move].name),caps(moves[fight.trade.move].name)};
        tail={text("%s   %s   %+d F",playerLabel(game,hit.attacker),impactLabel(hit).c_str(),hit.advantage),text("%s   %s   %+d F",playerLabel(game,fight.trade.attacker),impactLabel(fight.trade).c_str(),fight.trade.advantage)};
    } else if(hit.route>FirstJab) {
        head={playerLabel(game,hit.attacker),caps(boxing[hit.route].label),hit.hits>1?text("%d HITS",hit.hits):hit.trap?"FRAME TRAP":caps(results[hit.result])};
        if(hit.result!=Miss) {
            tail={impactLabel(hit)};
            if(hit.hits>1) tail.push_back(text("%.0f COMBO",hit.totalDamage));
            if(hit.stringDamage>hit.totalDamage+.01f) tail.push_back(text("%.0f STRING",hit.stringDamage));
            if(hit.gap>0) tail.push_back(text("%d F WINDOW",hit.gap));
            else if(!hit.hits&&hit.gap==0) tail.push_back("NO GAP");
            tail.push_back(text("%+d F",hit.advantage));
        }
    } else if(hit.result!=Quiet) {
        head={playerLabel(game,hit.attacker),caps(moves[hit.move].name),caps(results[hit.result])};
        tail={hit.site==SiteCount?caps(heights[moves[hit.move].height]):siteLabel(hit.site),impactLabel(hit),text("%+d F",hit.advantage)};
    }
    if(game.training()&&!tail.empty()&&hit.staminaLoss>0&&fight.trade.hits==0)
        tail.push_back(text("-%.0f STAMINA",hit.staminaLoss));
    if(game.practicing()||(!game.twoPlayers&&!game.pad[1])) {
        int inactive=soloRecording?0:1;
        std::erase_if(rows,[&](const Prompt &row){return row.player==inactive;});
        if(rows.empty()&&head.empty()) return;
    }
    if(!game.training()) gradient(ui,ui.height-190,190,opacity(ink,0),opacity(ink,.8f));
    float baseline=base-(!head.empty()&&rows.size()>1?26:0);
    if(!head.empty()) {series(ui,center,baseline,12.5f,accent,head,.5f);baseline+=24;}
    if(!tail.empty()) {series(ui,center,baseline-2,10.5f,quiet,tail,.5f);baseline+=24;}
    for(size_t index=0;index<rows.size();index++,baseline+=27) hints(game,ui,center,baseline,rows[index],index?fade(bone,.62f):bone,.5f);
    if(clock>=0) {
        ui.rect(center-90,baseline-9,180,1,hair);
        ui.rect(center-90*sat(clock),baseline-9.5f,180*sat(clock),2,bone);
    }
}
void verdict(Canvas &ui,const Game &game,Hud &hud) {
    const Fight &fight=game.fight;
    const auto &hit=fight.last;
    bool draw=fight.winner==2,stopped=hit.result==Knockout||fight.visionStop();
    float center=ui.width*.5f,left=center-reach,right=center+reach,rule=ui.height-229;
    float show=ramp(10,34,fight.finishAge);
    ui.rect(0,0,ui.width,ui.height,opacity(ink,(game.complete()?.38f:.22f)*show));
    gradient(ui,ui.height*.32f,ui.height*.68f,opacity(ink,0),opacity(ink,.92f*show));
    auto name=[&](int index){
        const Fighter &fighter=fight.player[index];
        return game.lineup[0]==game.lineup[1]?kitName(game,index):caps(hud.names[fighter.id]?hud.names[fighter.id]:fighter.stats().name);
    };
    float size=game.complete()?62:40;
    ui.label(draw?"DRAW":name(fight.winner),left-size*.04f,rule-24,size,opacity(bone,show),Light,0,size*.09f);
    ui.rect(left,rule,(right-left)*ramp(10,46,fight.finishAge),1,opacity(bone,.9f*show));
    constexpr const char *numbers[]={"ONE","TWO","THREE","FOUR","FIVE"};
    std::vector<std::string> facts={fight.visionStop()?"VISION STOPPAGE":game.timer==0?"TIME EXPIRED":draw?"BOTH DOWN":"STOPPAGE"};
    if(stopped&&hit.move!=Idle) facts.push_back(caps(moves[hit.move].name));
    facts.push_back(game.round<=5?text("ROUND %s",numbers[game.round-1]):text("ROUND %d",game.round));
    facts.push_back(draw?text("%d-%d",game.wins[0],game.wins[1]):text("%d-%d",game.wins[fight.winner],game.wins[1-fight.winner]));
    series(ui,left,rule+29,12.5f,fade(quiet,show),facts);
    if(!draw) {
        int loser=1-fight.winner;
        ui.label(name(loser),right,rule-24,12.5f,fade(quiet,show),Normal,1,4.2f);
        Site site=stopped&&hit.site!=SiteCount?hit.site:game.mainInjury(loser);
        if(site!=SiteCount) ui.label(siteLabel(site),right,rule+29,12.5f,opacity(red,show),Normal,1,4.2f);
    }
    if(game.complete()) {
        if(game.canRetryFinish()) {
            Widget retry{left-8,ui.height-68,242,38,Menu::RetryFinish};
            if(show>0) hud.widgets.push_back(retry);
            hints(game,ui,left,ui.height-44,{-1,{{game.padMenus()?caps(game.menuButton(Jab)):"R","RETRY FINISH"}}},
                  opacity(retry.contains(hud.mouse)?bone:rgb(0xf7bf73),show),0);
        }
        Widget rematch{right-180,ui.height-68,188,38,Menu::Accept};
        if(show>0) hud.widgets.push_back(rematch);
        hints(game,ui,right,ui.height-44,{-1,{{confirmKey(game),"REMATCH"}}},opacity(bone,show),1);
    }
    else ui.label("NEXT ROUND",right,ui.height-44,11,fade(quiet,show),Normal,1,2.6f);
}
void finishPrompt(Canvas& ui,const Game& game) {
    const auto& retry=game.practice;
    constexpr auto gold=rgb(0xf7bf73);
    float center=ui.width*.5f;
    if(game.practiceDone()) {
        gradient(ui,ui.height-235,235,opacity(ink,0),opacity(ink,.98f));
        float row=ui.height-125;
        ui.rect(center-222,row-59,444,137,opacity(ink,.82f));
        const auto& fight=game.fight;
        if(fight.serial==game.past(game.available).serial) ui.label("NO NEW CONTACT",center,row-36,12,quiet,Bold,.5f,2);
        else {
            const auto& last=fight.last;
            if(last.result==Broken) ui.label("GRIP BROKEN",center,row-36,12,bone,Bold,.5f,2);
            else series(ui,center,row-36,11.5f,bone,{last.attacker?"CPU":"YOU",caps(moves[last.move].name),caps(results[last.result])},.5f);
        }
        ui.label("HEALTH LEFT",center-200,row,12,bone,Bold,0,2);
        ui.label("MATCH",center+57,row,12,quiet,Bold,1,2);
        ui.label("RETRY",center+200,row,12,gold,Bold,1,2);
        ui.rect(center-200,row+10,400,1,hair);
        for(int slot:{0,1}) {
            float y=row+36+slot*29;
            ui.label(slot?"CPU":"YOU",center-200,y,14,bone,Normal,0,2);
            ui.label(text("%.1f",retry.originalHealth[slot]),center+57,y,20,quiet,Normal,1);
            ui.label(text("%.1f",game.fight.player[slot].vitality),center+200,y,20,gold,Bold,1);
        }
        return;
    }
    float fraction=retry.ready?float(retry.ready)/ticksPerSecond:float(game.available)/retry.length;
    ui.rect(center-215,102,430,36,opacity(ink,.88f));
    auto cue=retry.ready?text("GET READY    /    YOUR KIT    %s",kitName(game,0)):"RETRY    /    CPU REPEATS ITS INPUTS";
    ui.label(cue,center,125,13,bone,Bold,.5f,1.8f);
    ui.rect(center-215,136,430*fraction,2,gold);
}
void title(Canvas &ui,const Game &game,Hud &hud) {
    bool pad=game.padMenus();
    float center=ui.width*.5f,left=center-reach,top=ui.height*.5f-90;
    ui.rect(0,0,ui.width,ui.height,opacity(ink,.72f));
    gradient(ui,ui.height*.35f,ui.height*.65f,opacity(ink,0),opacity(ink,.94f));
    ui.label("COMBATE",left,top-89,42,bone,Light,0,17);
    ui.rect(left,top-52,2*reach,1,hair);
    for(int slot:{0,1}) {
        float x=left+slot*162;
        Widget item{x,top,162,44,slot?Menu::TwoPlayers:Menu::OnePlayer};
        hud.widgets.push_back(item);
        bool selected=slot==game.twoPlayers;
        if(selected) ui.rect(x,top,162,44,bone);
        else frame(ui,x,top,162,44,item.contains(hud.mouse)?bone:quiet);
        ui.label(slot?"2 PLAYERS":"1 PLAYER",x+81,top+27,13,selected?ink:bone,Normal,.5f,3);
    }
    for(int row:{0,1}) {
        float y=top+111+row*52;
        Widget item{left,y-32,324,48,row?Menu::Training:game.twoPlayers?Menu::Local:Menu::Cpu};
        hud.widgets.push_back(item);
        bool selected=game.menuRow==row;
        if(selected) ui.rect(left,y-7,38,1,bone);
        ui.label(row?"TRAINING":game.twoPlayers?"LOCAL VERSUS":"FIGHT CPU",left+58,y,18,
                 selected||item.contains(hud.mouse)?bone:quiet,Normal,0,5);
    }
    if(game.frontEnd) {
        Widget online{left+336,top,114,44,Menu::Online};
        hud.widgets.push_back(online);
        frame(ui,online.left,top,114,44,online.contains(hud.mouse)?bone:quiet);
        ui.label("ONLINE",online.left+57,top+27,13,bone,Normal,.5f,3);
        Widget saved{center+reach-235,top-118,235,44,Menu::OpenCapture};
        hud.widgets.push_back(saved);
        ui.label("TAB    /    REVIEW CAPTURES",center+reach,top-89,13,saved.contains(hud.mouse)?bone:quiet,Bold,1,2);
        Widget start{left,top+187,324,42,Menu::FirstExchange};
        hud.widgets.push_back(start);
        Color accent=rgb(0xf7bf73);
        bool lit=game.menuRow==2||start.contains(hud.mouse);
        ui.rect(left,top+187,324,42,lit?accent:fade(accent,.12f));
        Color tint=lit?ink:accent;
        frame(ui,left+10,top+197,23,22,tint);
        ui.label("T",left+21.5f,top+213,13,tint,Bold,.5f);
        ui.label("FIRST EXCHANGE",left+58,top+214,15,tint,Bold,0,2.5f);
    }
    float keys=center+8;
    hud.widgets.push_back({keys,top-10,reach-8,230,Menu::Setup});
    auto source=game.holding(0);
    ui.label(game.twoPlayers?"BUTTONS":game.pad[0]&&source?caps(brandNames[int(source->brand)]):"KEYBOARD",keys,top+17,12,quiet,Normal,0,3);
    const char *actions[]={"Move / sidestep","Jab / cross","Low / body kick","Throw","Guard / crouch"};
    for(int row=0;row<5;row++) {
        float y=top+57+row*34;
        ui.rect(keys,y-24,reach-8,1,hair);
        ui.label(actions[row],keys,y,16,quiet);
    }
    for(int slot=0;slot<game.keyboardPlayers();slot++) {
        float x=center+reach-(game.twoPlayers&&!slot?163:0);
        const char *between=game.pad[slot]?" / ":"  /  ";
        auto key=[&](Command button){return game.button(slot,button);};
        ui.label(slot?"P2":"P1",x,top+17,12,bone,Normal,1,3);
        std::string values[]={game.pad[slot]?"@LS / @D-PAD":game.controls.bindings.steps(game.layout(slot)),key(Jab)+between+key(Cross),
            key(Low)+between+key(Kick),key(Throw),key(Guard)+between+key(Duck)};
        for(int row=0;row<5;row++) {
            float y=top+57+row*34;
            if(!game.pad[slot]) {fitted(ui,values[row],x,y,16,150,bone,1,1);continue;}
            auto icons=caps(values[row]);
            buttonLabel(ui,icons,x-buttonLabel(ui,icons,0,0,24,bone,false),y-5.5f,24,bone,true);
        }
    }
    ui.rect(left,top+239,2*reach,1,hair);
    hints(game,ui,left,top+284,{-1,{{pad?"@LEFT / @RIGHT":"A / D","PLAYERS"},{pad?"@UP / @DOWN":"W / S","CHOOSE"},{confirmKey(game),game.frontEnd&&game.menuRow!=2?"FIGHTERS":"START"},
        {pad?caps(game.menuButton(Cross)):"O","ONLINE"},{pad?caps(game.menuButton(Jab)):"C","CONTROLS"}}},quiet,0);
    hud.widgets.push_back({center+reach-160,top+255,160,44,Menu::Controls});
    hints(game,ui,center+reach,top+284,{-1,{{"H","ALL MOVES"}}},bone,1);
    ui.label(caps(hud.version),left,ui.height-28,10.5f,ash,Normal,0,1.6f);
}
void lobby(Canvas &ui,const Game &game,Hud &hud) {
    const auto &view=game.online;
    bool pad=game.padMenus();
    float center=ui.width*.5f,left=center-reach,top=ui.height*.5f-90;
    ui.rect(0,0,ui.width,ui.height,opacity(ink,.86f));
    ui.label("ONLINE",left,top-89,42,bone,Light,0,17);
    ui.rect(left,top-52,2*reach,1,hair);
    if(view.step!=OnlineView::Choosing) {
        bool hosting=view.step==OnlineView::Hosting;
        ui.label(hosting?"WAITING FOR A PLAYER":"CONNECTING",left,top+27,18,bone,Normal,0,5);
        if(hosting) {
            bool coded=view.finding||!view.code.empty();
            ui.label(coded?"GIVE THEM THIS CODE":"GIVE THEM THIS ADDRESS",left,top+92,12,quiet,Normal,0,3);
            ui.label(view.finding?"GETTING A CODE":coded?view.code:view.mine.empty()?"NO NETWORK FOUND":view.mine,left,top+140,40,view.finding?ash:bone,Light,0,coded&&!view.finding?14:4);
            if(!view.code.empty()&&!view.mine.empty()) ui.label("ON THE SAME NETWORK, "+view.mine+" ALSO WORKS",left,top+190,12,quiet,Normal,0,2);
            if(view.rooms&&!coded) ui.label("ROOM CODES ARE NOT WORKING RIGHT NOW",left,top+190,12,quiet,Normal,0,2);
        } else ui.label(view.address,left,top+80,28,quiet,Light,0,3);
        hints(game,ui,left,top+284,{-1,{{cancelKey(game),"CANCEL"}}},quiet,0);
        return;
    }
    std::string rows[3][2]={{"YOUR FIGHTER",view.fighter?"STRIKER":"GRAPPLER"},{"HOST A MATCH",""},
        {"JOIN A MATCH",!view.address.empty()?view.address:view.rooms?"TYPE THE HOST'S CODE":"TYPE THE HOST'S ADDRESS"}};
    constexpr Menu actions[]={Menu::Right,Menu::Host,Menu::Join};
    for(int row=0;row<3;row++) {
        float y=top+27+row*62;
        Widget item{left,y-36,2*reach,56,actions[row]};
        hud.widgets.push_back(item);
        bool lit=view.row==row||item.contains(hud.mouse);
        if(view.row==row) ui.rect(left,y-7,38,1,bone);
        ui.label(rows[row][0],left+58,y,18,lit?bone:quiet,Normal,0,5);
        ui.label(rows[row][1],center+reach,y,18,row==2&&view.address.empty()?ash:lit?bone:quiet,Normal,1,row==2&&!view.address.empty()?1:3);
    }
    if(!view.notice.empty()) ui.label(caps(view.notice),left,top+226,13,red,Normal,0,2);
    ui.rect(left,top+239,2*reach,1,hair);
    hints(game,ui,left,top+284,{-1,{{pad?"@UP / @DOWN":"UP / DOWN","CHOOSE"},{pad?"@LEFT / @RIGHT":"LEFT / RIGHT","FIGHTER"},{confirmKey(game),"SELECT"},{cancelKey(game),"BACK"}}},quiet,0);
}
void onlineStatus(Canvas &ui,const Game &game) {
    const auto &view=game.online;
    float center=ui.width*.5f;
    ui.label(view.waiting?"WAITING FOR THE OTHER PLAYER":text("%d MS",view.ping),center,78,12,view.waiting?bone:quiet,Normal,.5f,2);
    if(game.complete()&&(view.ready||view.rivalReady))
        ui.label(view.ready?"WAITING FOR THEM TO ACCEPT":"THEY WANT A REMATCH",center,ui.height-44,12.5f,bone,Normal,.5f,2);
    if(!view.leaving) return;
    float mid=ui.height*.5f;
    ui.rect(center-230,mid-70,460,132,opacity(ink,.94f));
    ui.label("LEAVE THE MATCH?",center,mid-16,20,bone,Normal,.5f,4);
    hints(game,ui,center,mid+28,{-1,{{confirmKey(game),"LEAVE"},{cancelKey(game),"KEEP FIGHTING"}}},quiet,.5f);
}
void lessonPrompt(Canvas &ui,const Game &game) {
    const auto &fight=game.fight;
    const auto &hit=fight.last;
    bool bodyKick=hit.attacker==0&&hit.move==Round;
    auto key=[&](Command button){return plain(game.button(0,button));};
    std::string kick=key(Kick),grab=key(Throw),jab=key(Jab),low=key(Low);
    std::string step=game.pad[0]?"forward":key(Right),guard=plain(game.button(1,Guard)),rise=plain(game.button(1,Far));
    std::string cue;
    switch(game.lesson) {
        case Lesson::BodyKick:
            cue=bodyKick&&hit.damage>0?text("Kick landed for %.0f damage. Next, try a guard.",hit.damage):
                text("Stand still and tap %s for a body kick.",kick);
            break;
        case Lesson::Guard:
        case Lesson::MovingGuard:
            if(bodyKick&&hit.result==Blocked) cue=text("%s blocked the kick. %.0f damage.",hit.site==SiteCount?"Guard":siteName(hit.site).c_str(),hit.damage);
            else if(game.lesson==Lesson::MovingGuard)
                cue=game.dummy==HighGuard?text("Tap %s. Watch the defender step as the kick comes in.",kick):
                    text("P1 taps %s. P2 holds %s and steps with %s.",kick,guard,rise);
            else cue=game.dummy==HighGuard?text("Tap %s again. Watch the guard absorb the kick.",kick):
                text("P2 holds %s to guard. P1 taps %s to kick.",guard,kick);
            break;
        case Lesson::Range:
            cue=bodyKick&&hit.damage>0?"In range. Next, close the distance and grab.":
                bodyKick&&hit.result==Miss?text("Step in with %s, release it, then tap %s.",step,kick):
                text("Try %s from here. Can you find the edge of your reach?",kick);
            break;
        case Lesson::Sweep:
            if(fight.pin.owner>=0) cue="Follow the pin controls below.";
            else if(fight.canPin(0)) cue=text("Tap %s now to pin.",grab);
            else if(fight.tie.owner==0&&fight.tie.move==Clinch&&!fight.player[0].judoka()) cue=text("You have the grip. Tap %s for a hook or %s for a knee.",jab,low);
            else if(fight.tie.owner==0&&fight.tie.move==Clinch) cue=text("You have the grip. Tap %s for a Sasae.",low);
            else if(fight.player[1].doll.active&&(fight.player[1].doll.rollTime>=0||fight.player[1].doll.ground>=Doll::rollLimit))
                cue="The pin window closed. Retry or continue to free training.";
            else if(fight.player[1].doll.active||fight.tie.owner==0) cue=text("Tap %s when PIN appears.",grab);
            else if(!fight.player[0].judoka()&&hit.attacker==0&&hit.damage>0) cue="Clinch strike landed. Retry or continue to free training.";
            else if(hit.result==Thrown||hit.result==Released||hit.result==Broken) cue="Back on your feet. Retry or continue to free training.";
            else cue=text("Tap %s to take a grip.",grab);
            break;
        case Lesson::Off: return;
    }
    if(fight.winner>=0) cue="Stoppage. Retry or move on.";
    constexpr Color gold=rgb(0xf7bf73);
    float w=ui.measure(cue,15,Normal)+110;
    ui.rect(30,97,w,34,opacity(ink,.87f));
    ui.rect(30,97,3,34,gold);
    ui.label(text("%02d / %02d",int(game.lesson),int(Lesson::Sweep)),47,119,12,gold,Bold,0,1.4f);
    ui.label(cue,121,119,15,bone);
}
void roundCall(Canvas &ui,const Game &game) {
    float center=ui.width*.5f,mid=ui.height*.5f;
    int age=95-game.countdown;
    bool ready=game.countdown<=32;
    float veil=(.88f-.3f*ramp(16,50,age))*ramp(0,14,game.countdown);
    if(veil>0) ui.rect(0,0,ui.width,ui.height,opacity(ink,veil));
    float show=ready?ramp(0,6,32-game.countdown)*ramp(0,8,game.countdown):ramp(0,10,age)*ramp(32,40,game.countdown);
    constexpr const char *numbers[]={"ONE","TWO","THREE","FOUR","FIVE"};
    std::string title=ready?"READY":game.round<=5?text("ROUND %s",numbers[game.round-1]):text("ROUND %d",game.round);
    ui.label(title,center,mid+2,20,opacity(bone,show),Light,.5f,12.4f);
    float wide=ready?200:200*ramp(0,26,age);
    ui.rect(center-wide*.5f,mid+24,wide,1,opacity(bone,.8f*show));
}
static float degreesBetween(Vec first,Vec second) {
    return std::acos(std::clamp(dot(unit(first),unit(second)),-1.f,1.f))*180/pi;
}
static int studyHinge(const Game &game) {
    int lead=game.fight.player[0].leadSide();
    return leadHand(game.study)?Elbow+lead:isCross(game.study)?Elbow+sideStride-lead:Knee+sideStride-lead;
}
static const char *studyPhase(const Game &game) {
    const Fight &fight=game.fight;
    const Fighter &source=fight.player[0],&other=fight.player[1];
    if(fight.freeze) return fight.last.result==Thrown?"RELEASE":fight.last.result==Broken?"ESCAPE":fight.last.result==Blocked?"BLOCK":"IMPACT";
    if(fight.pin.owner>=0) {
        if(fight.pin.escaping) return fight.last.result==Broken?"ESCAPE":"RELEASE";
        if(fight.pin.lane) return "BRIDGE";
        return fight.pin.age<Pin::entry?"PIN ENTRY":"PIN";
    }
    if(fight.tie.move==Clinch) return fight.tie.age<Tie::breakFrames?"GRIP":"CLINCH CHOICE";
    if(fight.tie.owner>=0) return fight.tie.age<6?"GRIP":fight.tie.age<12?"WEIGHT SHIFT":fight.tie.move==FootSweep?"SWEEP":fight.tie.move==Trip?"REAP":"ROTATION";
    if(other.doll.active) {
        float time=other.doll.ground;
        if(time<0) return "FALL";
        if(other.vitality==0) return time<.55f?"LANDING":"AT REST";
        if(other.doll.rollTime>=0&&other.doll.rollTime<.49f) return "ROLL";
        if(other.doll.waiting(other.input)) return "STAY DOWN";
        return time<.27f?"LANDING":time<.73f?"BRACE":time<.97f?"GATHER":"RISE";
    }
    if(!fight.frame) return "READY";
    if(source.stun||source.doll.active) return "INTERRUPTED";
    if(source.move==Idle) return "RESET STANCE";
    bool kick=isKick(game.study);
    float progress=float(source.stateAge)/source.start(game.study);
    if(source.connected||source.visiblePhase()==Return) return kick&&source.stateAge>source.duration(game.study)-11?"REPLANT":"RETRACTION";
    if(isGrab(game.study)) return "ENTRY";
    if(game.study==BodyCross&&progress<.59f) return "LEVEL CHANGE";
    if(progress<.38f) return "LOAD";
    if(game.study==Hook) return "TURN IN";
    if(kick&&progress<.77f) return "CHAMBER";
    return "EXTENSION";
}
static void studyPanel(Canvas &ui,const Game &game) {
    const Fight &fight=game.fight;
    const Fighter &source=fight.player[0],&other=fight.player[1];
    const Joints &joint=source.pose.at;
    bool grab=isGrab(game.study),kick=isKick(game.study);
    float left=45,top=162;
    ui.rect(left-12,top-22,216,276,opacity(ink,.74f));
    ui.label(text("%02d   MOVE STUDY",game.study),left,top,10.5f,ash,Normal,0,2.2f);
    ui.label(caps(moves[game.study].name),left,top+31,18,bone,Light,0,3);
    ui.label(studyPhase(game),left,top+54,10.5f,bone,Normal,0,2.6f);
    float active=source.start(grab?Clinch:game.study);
    bool grapple=grab&&fight.last.result!=Miss;
    Tie lead;lead.move=game.study;
    int hold=grab&&game.study!=Clinch?Tie::breakFrames+1+lead.duration():Tie::choiceFrames;
    float duration=grapple?active+1+hold+Tie::releaseStun:source.duration(game.study);
    float span=186.f/duration;
    ui.rect(left,top+71,186,1,hair);
    ui.rect(left,top+70,span*active,3,ash);
    ui.rect(left+span*active,top+70,span*(grapple?hold+1:moves[grab?Clinch:game.study].active),3,bone);
    ui.rect(left+std::min(duration,float(fight.frame))*span-.5f,top+65,1,13,bone);
    auto stat=[&](int row,const char *label,std::string value){
        ui.label(label,left,top+98+22*row,13,ash);
        ui.label(value,left+186,top+98+22*row,13,bone,Normal,1);
    };
    if(grab) {
        stat(0,"Rival trunk tilt",text("%.0f deg",degreesBetween(other.pose.at[Neck]-other.pose.at[Root],up)));
        int remaining=fight.tie.owner<0?(fight.frame<=active?Tie::breakFrames:0):fight.tie.move==Clinch?std::max(0,Tie::breakFrames-fight.tie.age):0;
        stat(1,"Break window",text("%d F",remaining));
    } else {
        int hinge=studyHinge(game);
        stat(0,kick?"Knee flexion":"Elbow flexion",text("%.0f deg",degreesBetween(joint[hinge]-joint[hinge-1],joint[hinge+1]-joint[hinge])));
        Vec axis=kick?source.pose.rotation[Ankle+source.leadSide()].z:source.pose.rotation[Chest].z;
        Vec base=kick?source.feet[source.leadSide()/sideStride].heading:source.forward;
        stat(1,kick?"Foot pivot":"Torso to facing",text("%.0f deg",degreesBetween(flat(axis),base)));
    }
    stat(2,"Starting gap",text("%.2f m",game.studySpacing));
    if(fight.last.result==Grabbed&&fight.tie.owner<0) {
        const auto &doll=fight.player[1-fight.last.attacker].doll;
        if(doll.active&&doll.ground<0) {
            stat(3,"Airborne since",text("F %02d",fight.frame-int(std::round(doll.timer*ticksPerSecond))+1));
            return;
        }
    }
    const char *event=fight.last.result==Grabbed?(fight.pin.owner>=0?"Pin entry":"Grip"):
        fight.last.result==Pinned?"Pinned":fight.last.result==Released?"Release":
        fight.last.result==Broken?"Escape":fight.last.result==Thrown?"Landing":"Contact";
    stat(3,event,fight.last.result==Quiet||fight.last.result==Miss?"-":text("F %02d",fight.last.frame+1));
}
void guides(Presentation &renderer,const Game &game) {
    Canvas &ui=renderer.ui;
    auto project=[&](Vec point){return renderer.lens.project(point,ui);};
    for(int slot:{0,1}) {
        const auto &fighter=game.displayed().player[slot];
        Pose pose=game.displayed().displayPose(slot);
        const Rig &rig=game.displayed().rigs[fighter.id];
        auto silhouette=[&](const ContactHull &hull,int joint,Color tint) {
            std::array<Point,64> points;
            for(int index=0;index<64;index++) points[index]=project(pose.at[joint]+pose.rotation[joint]*hull[index]);
            std::sort(points.begin(),points.end(),[](Point first,Point second){return first.x==second.x?first.y<second.y:first.x<second.x;});
            auto area=[](Point first,Point next,Point last) {return (next.x-first.x)*(last.y-first.y)-(next.y-first.y)*(last.x-first.x);};
            for(int pass:{0,1}) {
                std::array<Point,64> chain;
                int count=0;
                for(int index=0;index<64;index++) {
                    Point point=points[pass?63-index:index];
                    while(count>1&&area(chain[count-2],chain[count-1],point)<=0) count--;
                    chain[count++]=point;
                }
                for(int index=1;index<count;index++) ui.line(chain[index-1],chain[index],1.6f,tint);
            }
        };
        auto capsule=[&](Vec start,Vec end,float radius,Color color) {
            Point first=project(start),last=project(end);
            float size=std::abs(project(start+renderer.lens.axis*radius).x-first.x);
            ui.line(first,last,size*2,opacity(color,.16f));
            for(Point point:{first,last}) ui.circle(point,size,1.6f,color);
        };
        auto zones=targets(fighter,pose);
        for(int part:{1,2,3,4,5,6,8}) {
            auto &zone=zones[part];
            if(part>5&&!fighter.guarding) continue;
            capsule(zone.from,zone.to,zone.radius,opacity(bone,.7f));
        }
        if(isGrab(game.displayed().player[1-slot].move)||game.displayed().tie.owner==1-slot) {
            auto holds=gripTargets(fighter,pose);
            for(int part:{1,2,3}) capsule(holds[part].from,holds[part].to,holds[part].radius,bone);
        }
        silhouette(rig.face,Head,bone);
        for(int hand:{0,1}) {
            Vec center=pose.at[Head]+pose.rotation[Head]*rig.eye(hand);
            auto offset=[&](float angle) {return project(center+pose.rotation[Head]*Vec{.020f*std::cos(angle),.007f*std::sin(angle),0}*rig.faceScale());};
            for(int part=0;part<16;part++) ui.line(offset(part*pi/8),offset((part+1)*pi/8),1.3f,bone);
            bool striking=isPunch(fighter.move)&&(leadHand(fighter.move)==(hand*sideStride==fighter.leadSide()));
            bool reaching=isGrab(fighter.move)||game.displayed().tie.owner==slot;
            Color tint=reaching?bone:striking?fighter.visiblePhase()==Live?red:bone:fighter.guarding?bone:opacity(bone,.5f);
            auto shape=handShape(rig,pose,hand);
            for(int i=0;i<int(shape.size());i++) {
                const auto &part=shape[i];
                capsule(part.from,part.to,part.radius,reaching&&i%4>=2?opacity(tint,.34f):tint);
            }
        }
        if(isKick(fighter.move)) {
            Capsule leg=strikingLeg(fighter,pose);
            Color tint=fighter.visiblePhase()==Live?red:bone;
            if(fighter.move!=Push) capsule(leg.from,leg.to,leg.radius,tint);
            int rear=sideStride-fighter.leadSide();
            if(fighter.move!=ShortKnee) silhouette(rig.shoes[rear?1:0],Ankle+rear,tint);
        }
    }
    if(game.panel!=Studio&&game.study!=Idle) {
        bool grab=isGrab(game.study);
        const auto &joint=game.displayed().player[grab?1:0].pose.at;
        int hinge=studyHinge(game);
        Point first=project(joint[grab?Root:hinge-1]),middle=project(joint[grab?Waist:hinge]),last=project(joint[grab?Neck:hinge+1]);
        ui.line(first,middle,2,bone);ui.line(middle,last,2,bone);
        for(Point point:{first,middle,last}) ui.circle(point,4,2,bone);
    }
    if(game.displayed().freeze||(game.displayed().last.result==Grabbed&&game.displayed().frame==game.displayed().last.frame+1)) for(const auto *hit:{&game.displayed().last,&game.displayed().trade}) {
        if(hit->result==Quiet) continue;
        Point point=project(hit->point);
        ui.circle(point,8,1.5f,red);ui.circle(point,2,3,bone);
    }
}
#include "StudioHud.inl"
#include "SetupHud.inl"
void manual(Canvas &ui,const Game &game,const Hud &hud) {
    float left=ui.width*.5f-506,top=ui.height*.5f-301;
    ui.label("MOVES",left,top+39,28,bone,Light,0,8);
    ui.label("Quick step    Tap a direction twice after recovery. Hold the second tap to travel farther.",left,top+64,14,ash);
    const auto &keys=game.controls.bindings;
    auto jab=keys.name(game.layout(0),Jab),cross=keys.name(game.layout(0),Cross);
    ui.label(text("Jab, jab, cross       %s   %s   %s",jab,jab,cross),left+506,top+36,16,bone,Normal,.5f);
    ui.label(game.twoPlayers?"2 PLAYERS":"1 PLAYER",left+1012,top+36,10.5f,ash,Normal,1,2.6f);
    const float offsets[]={0,192,306,424,625,722,830,927};
    const char *headers[]={"ACTION",playerLabel(game,0),playerLabel(game,1),"PAD","LEVEL","START","ACTIVE","RECOVERY"};
    for(int column=0;column<8;column++) if(column!=2||game.twoPlayers) ui.label(headers[column],left+offsets[column],top+92,10.5f,ash,Normal,0,2.2f);
    struct Row {const char *name;Command button;const char *prefix;};
    const Row rows[]={
        {"Jab",Jab,""},{"Cross",Cross,""},{"Body cross",Cross,""},{"Lead hook",Jab,"Back + "},{"Low kick",Low,""},{"Body kick",Kick,""},
        {"Push kick",Kick,"Fwd + "},{"Short knee",Low,"Back + "},{"Clinch",Throw,""},{"Move / sidestep",Left,""},{"Guard",Guard,""},{"Crouch",Duck,""}};
    for(int row=0;row<int(std::size(rows));row++) {
        float baseline=top+120+23*row;
        ui.rect(left,baseline-18,row<=ShortKnee?1012:570,1,fade(hair,.6f));
        auto &line=rows[row];
        ui.label(line.name,left,baseline,15,bone);
        auto label=[&](Layout layout) {
            auto held=game.controls.latest();
            bool sony=held&&held->sony();
            return line.button==Left?keys.steps(layout):plain(row==BodyCross-1?keys.name(layout,Duck,sony)+" + "+keys.name(layout,Cross,sony):
                line.prefix+keys.names(layout,line.button,sony));
        };
        fitted(ui,label(FirstPad),left+offsets[3],baseline,15,195,ash,0);
        for(int slot=0;slot<game.keyboardPlayers();slot++) fitted(ui,label(game.layout(slot)),left+offsets[slot+1],baseline,15,108,bone,0);
        if(row>ShortKnee) continue;
        const Action &action=moves[row==ShortKnee?Clinch:Move(row+1)];
        ui.label(heights[action.height],left+offsets[4],baseline,15,ash);
        ui.label(text("%d / %d",action.startup+game.fight.player[0].stats().delay,action.startup+game.fight.player[1].stats().delay),left+offsets[5],baseline,15,bone);
        ui.label(text("%d",action.active),left+offsets[6],baseline,15,bone);
        ui.label(text("%d",action.recovery),left+offsets[7],baseline,15,bone);
    }
    ui.label("Startup left / right. Fwd means toward your rival.",left+625,top+324,14,bone);
    ui.label("In the clinch",left+625,top+350,14,bone);
    ui.label(text("%s   /   Jab body drop, Cross hip throw,",hud.names[0]?hud.names[0]:"Grappler"),left+625,top+370,14,ash);
    ui.label("Low Sasae, Kick Osoto-gari. Or press it with Throw.",left+625,top+388,14,ash);
    ui.label(text("%s   /   Jab hook, Low knee.",hud.names[1]?hud.names[1]:"Striker"),left+625,top+406,14,ash);
    ui.label("Pinned? Hold a sidestep and tap grab to bridge.",left+625,top+424,13,ash);
    ui.rect(left,top+432,1012,1,hair);
    ui.label("TRAINING",left,top+470,10.5f,ash,Normal,0,2.2f);
    ui.label("0   Fight studio     T   Reset     Q   Swap     [  ]   Distance     9   Dummy     C   Record P2",left+134,top+470,15,bone);
    ui.label("E   Volumes     X   Slow     , / .   Back / step     Esc   Resume     7   Study     8   Frame meter",left+134,top+504,15,bone);
    ui.label("CAMERA",left,top+538,10.5f,ash,Normal,0,2.2f);
    ui.label("4   Pair / P1 / P2     Solo arrows   Turn     R   Recenter     - / =   Zoom     5   Clay     6   Stop on impact",left+134,top+538,15,bone);
    ui.label("SYSTEM",left,top+572,10.5f,ash,Normal,0,2.2f);
    ui.label("1 / 2 / 3   Training / Versus / CPU      P   Swap pads      Z   Hide HUD      O   Sound      Esc / Start   Pause",left+134,top+572,15,bone);
    ui.label(text("Pad:  %s   Confirm     %s   Cancel     Select   Reset     Start   Pause         /         H   Return",plain(game.menuButton(Low)),plain(game.menuButton(Kick))),left+506,top+604,13,ash,Normal,.5f);
}
}
Widget Hud::pick(Point point) const {
    for(auto widget:widgets) if(widget.contains(point)) {
        if(widget.action==Menu::Timeline)
            widget.ticksBack=int(std::round((point.x-widget.left)/widget.width*widget.ticksBack));
        return widget;
    }
    return {};
}
void Hud::notification(Presentation& renderer,const Game& game,const char* message,bool review) {
    auto &ui=renderer.ui;
    float width=review?354:std::max(216.f,ui.measure(message,16,Normal)+44.f);
    float left=ui.width-width-24,top=game.panel==Studio?92.f:130.f;
    Widget item{left,top,width,46,Menu::OpenCapture};
    if(review) widgets.insert(widgets.begin(),item);
    ui.rect(left,top,width,46,opacity(ink,.94f));
    ui.rect(left,top,3,46,rgb(0xf7bf73));
    ui.label(message,left+19,top+29,16,bone);
    if(review) ui.label("\\    REVIEW  >",left+width-17,top+28,12,item.contains(mouse)?bone:rgb(0xf7bf73),Bold,1,1.1f);
}
void Hud::layout(Presentation &renderer,const Game &game) {
    Canvas &ui=renderer.ui;
    widgets.clear();
    float center=ui.width*.5f,mid=ui.height*.5f;
    const Fight &fight=game.fight;
    auto button=[&](float left,float baseline,float width,std::string label,Menu action,bool selected=false,Color rest=quiet) {
        Widget item{left,baseline-22,width,32,action};widgets.push_back(item);
        label=caps(label);
        if(size_t space=label.find("   ");space!=std::string::npos) label.erase(space,1);
        ui.label(label,left+width*.5f,baseline,10.5f,selected||item.contains(mouse)?bone:rest,Normal,.5f,1.6f);
        float wide=ui.measure(label,10.5f,Normal,1.6f);
        if(selected) ui.rect(left+(width-wide)*.5f,baseline+7,wide,1,bone);
    };
    if(game.panel==Studio) {studioPanel(renderer,game,*this);return;}
    if(game.panel==Title) {title(ui,game,*this);return;}
    if(game.panel==Lobby) {lobby(ui,game,*this);return;}
    if(game.panel==Setup) {setup(ui,game,*this);return;}
    const char *dummy=game.dummy==Manual&&game.twoPlayers?"2P live":dummies[game.dummy];
    if(game.panel==Select) {
        gradient(ui,0,162,rgb(0x04090b,242),rgb(0x04090b,0));
        ui.label("COMBATE",45,47,15,bone,Bold,0,7);
        button(center-214,47,144,"TRAINING",Menu::Training,game.mode==Lab);
        button(center-70,47,148,"LOCAL VERSUS",Menu::Local,game.mode==Versus);
        button(center+78,47,136,"VS CPU",Menu::Cpu,game.mode==Solo);
        ui.label("FIGHTER SELECT",ui.width-46,47,15,bone,Bold,1,2);
        ui.label("VS",center,mid,64,bone,Bold,.5f);
        float bottom=ui.height-150;
        gradient(ui,bottom-18,38,rgb(0x050b0e,0),rgb(0x050b0e,245));
        ui.rect(0,bottom+20,ui.width,130,rgb(0x050b0e,245));
        for(int slot:{0,1}) {
            const auto& fighter=game.fight.player[slot];
            float x=center+(slot?1:-1)*310;
            Color tint=slot?red:bone;
            Widget chobone{x-165,bottom,330,105,slot?Menu::SecondFighter:Menu::FirstFighter};
            widgets.push_back(chobone);
            ui.label(kitName(game,slot),x,bottom+23,14,tint,Bold,.5f,2);
            ui.label(fighter.id?"STRIKER":"GRAPPLER",x,bottom+65,39,bone,Bold,.5f);
            for(int sign:{-1,1}) {
                float arrow=x+sign*138;
                Color arrowColor=chobone.contains(mouse)?bone:tint;
                for(int dir:{-1,1}) ui.line({arrow,bottom+51},{arrow-sign*9,bottom+51+dir*10},4,arrowColor);
            }
            const auto& stats=fighter.stats();
            ui.label(text("%s    /    %.0f CM    /    %.0f KG",fighter.id?"MMA":"JIU-JITSU",stats.height*100,stats.kg),x,bottom+91,14,ash,Bold,.5f,.6f);
        }
        Widget start{center-109,bottom+23,218,64,Menu::Accept};
        widgets.push_back(start);
        ui.rect(start.left,start.top,start.width,start.height,start.contains(mouse)?bone:red,8);
        ui.label(game.training()?"TRAIN":"FIGHT",center+4,bottom+66,29,rgb(0x091015),Bold,.5f,1);
        ui.rect(0,ui.height-37,ui.width,1,hair);
        bool pad=game.padMenus();
        hints(game,ui,center,ui.height-13,pad?Prompt{-1,{{"@LEFT / @RIGHT","FIGHTER"},{caps(game.menuButton(Throw)),"OTHER FIGHTER"},{"@UP / @DOWN","MODE"},{caps(game.menuButton(Jab)),"CONTROLS"},{confirmKey(game),"START"}}}:
            Prompt{-1,{{"A / D","FIGHTER"},{"LEFT / RIGHT","OPPONENT"},{"UP / DOWN","MODE"},{"C","CONTROLS"},{"ENTER","START"}}},quiet,.5f);
        return;
    }
    if(game.training()&&game.volumes) guides(renderer,game);
    bool over=fight.winner>=0;
    if(!game.hidden||(!game.training()&&over)) {
        float shade=game.training()?112:73;
        gradient(ui,0,shade,opacity(ink,.84f),opacity(ink,game.training()?.7f:.56f));
        gradient(ui,shade,100,opacity(ink,game.training()?.7f:.56f),opacity(ink,0));
        if(game.training()) gradient(ui,ui.height-140,140,opacity(ink,0),opacity(ink,.86f));
        if(game.practicing()) {
            if(!game.practiceDone()) {
                if(!game.practice.ready||fight.tie.owner>=0||fight.pin.owner>=0||fight.player[0].doll.active||fight.player[1].doll.active)
                    readout(ui,game);
                else hints(game,ui,center,ui.height-93,{-1,{{keyLabel(game,0,Guard),"GUARD"},{keyLabel(game,0,Throw),"GRAB"}}},bone,.5f);
            }
            finishPrompt(ui,game);
        } else if(over&&!game.training()) verdict(ui,game,*this);
        else readout(ui,game);
        vitals(ui,game,*this,wake(game));
        float baseline=ui.height-16;
        if(game.practicing()) {
            bool pad=game.pad[0];
            button(center-reach,baseline-6,205,pad?(game.practiceDone()?"X / Square   Retry":"Select   Retry"):"R   Retry",Menu::RetryFinish,false,rgb(0xf7bf73));
            button(center-100,baseline-6,200,pad?"Start   Result":"Esc   Result",Menu::Cancel,false,bone);
            if(!pad||game.practiceDone())
                button(center+reach-205,baseline-6,205,pad?"A / Cross   Rematch":"Enter   Rematch",Menu::Accept,false,bone);
        } else if(game.training()) {
            if(game.frontEnd) {
                button(ui.width-193,108,163,game.trainingTuning==Tuning{}?"0   Fight studio":"0   Studio tuned",Menu::Studio);
                button(ui.width-543,108,196,fight.infiniteHealth?"F6   Infinite HP on":"F6   Infinite HP off",Menu::InfiniteHealth,fight.infiniteHealth);
            }
            if(game.lesson!=Lesson::Off&&game.panel==Play&&!game.view.meter&&!game.slow) {
                lessonPrompt(ui,game);
                button(23,baseline,112,"T   Retry",Menu::Reset);
                if(game.lesson!=Lesson::Sweep) button(135,baseline,168,"1   Free training",Menu::Training);
                bool last=game.lesson==Lesson::Sweep;
                button(ui.width-246,baseline,218,last?"Enter   Free training":"Enter   Next",Menu::Accept,false,rgb(0xf7bf73));
            }
            if(!game.frontEnd) {
            constexpr const char *views[]={"4   Orbit","4   Pair","4   P1","4   P2"};
            float row=112;
            button(32,row,91,views[game.view.focus],Menu::Orbit,game.view.focus!=0);
            button(123,row,84,"5   Clay",Menu::Clay,game.view.clay);
            button(207,row,138,"6   Impact stop",Menu::Catch,game.view.catchHit);
            button(345,row,130,"7   Move study",Menu::Study,game.study!=Idle);
            button(475,row,142,"8   Frame meter",Menu::Meter,game.view.meter);
            button(ui.width-284,row,133,"H   Moves",Menu::Controls);
            button(ui.width-151,row,119,"Esc   Menu",Menu::Pause);
            }
            if(game.view.meter) frameMeter(ui,game,*this);
            if(game.view.focus) ui.label(game.orbitKeys()&&game.frontEnd?
                "ARROWS   ROTATE      - / =   ZOOM      R   RECENTER":"DRAG   ROTATE      RIGHT DRAG   PAN      SCROLL   ZOOM",
                ui.width-40,136,10.5f,bone,Normal,1,1.6f);
            if(game.panel==Stepping||game.slow||game.volumes||game.study!=Idle||game.view.meter) {
                std::vector<std::string> details={text("F %05d",fight.frame),game.panel==Stepping?"ESC  RESUME":game.slow?"0.25X":"LIVE"};
                if(fight.freeze) details.push_back(text("STOP %d",fight.freeze));
                series(ui,center,112,10.5f,bone,details,.5f);
            }
            if(!game.frontEnd||game.study!=Idle||game.panel==Stepping) {
            if(game.study!=Idle) {
                studyPanel(ui,game);
                auto key=[&](Command button){return game.controls.bindings.name(game.layout(0),button);};
                const std::string labels[]={text("%s Jab",key(Jab)),text("%s Cross",key(Cross)),text("%s+%s Body",key(Duck),key(Cross)),
                    text("%s+%s Hook",key(Left),key(Jab)),text("%s Low",key(Low)),text("%s Kick",key(Kick)),text("%s+%s Push",key(Right),key(Kick)),
                    text("%s+%s Knee",key(Left),key(Low)),text("%s Tie",key(Throw)),"Osoto","Sasae","Drop","Hip"};
                constexpr int edge[]={-615,-556,-478,-364,-281,-224,-164,-80,2,54,108,162,216,256};
                constexpr Move actions[]={Lead,Drive,BodyCross,Hook,Chop,Round,Push,ShortKnee,Clinch,ShoulderThrow,Sasae,BodyDrop,HipThrow};
                static_assert(std::size(labels)==std::size(actions)&&std::size(edge)==std::size(actions)+1);
                for(size_t index=0;index<std::size(actions);index++) button(center+edge[index],baseline,edge[index+1]-edge[index],labels[index],studyCommands[actions[index]],game.study==actions[index]);
                button(center+258,baseline,115,text("9   %s",dummy),Menu::Dummy);
                button(33,362,96,"T   Reset",Menu::Reset);
                button(130,362,110,"Q   Swap",Menu::Swap);
                button(33,396,120,"E   Volumes",Menu::Volumes,game.volumes);
                button(153,396,93,"7   Exit",Menu::Study);
            } else {
                button(center-610,baseline,100,"T   Reset",Menu::Reset);
                button(center-510,baseline,110,"Q   Swap",Menu::Swap);
                button(center-400,baseline,170,text("9   %s",dummy),Menu::Dummy);
                button(center-230,baseline,140,"E   Volumes",Menu::Volumes,game.volumes);
                button(center-90,baseline,190,game.recording?"C   End loop":"C   Record rival",Menu::Record,game.recording);
            }
            button(center+(game.study==Idle?100:348),baseline,game.study==Idle?150:96,game.slow?"X   0.25x":"X   Speed",Menu::Slow,game.slow);
            float start=game.study==Idle?250:444;
            button(center+start,baseline,(609-start)*.5f,game.study==Idle?",   Rewind":",   Back",Menu::Previous);
            button(center+(609+start)*.5f,baseline,(609-start)*.5f,game.study==Idle?".   Frame step":".   Step",Menu::Step);
            }
        } else if(!over&&!game.frontEnd) {
            button(ui.width-144,ui.height-28,112,"Esc   Pause",Menu::Pause,false,fade(ash,.62f));
        }
        if(game.muted) ui.label("MUTED",ui.width-40,44,10.5f,ash,Normal,1,2.2f);
    }
    if(game.frontEnd&&!game.hidden&&game.panel==Play&&!game.countdown&&(!game.practicing()||game.available))
        button(ui.width-345,108,150,"Tab   Capture",Menu::Capture,false,quiet);
    if(game.countdown>0) roundCall(ui,game);
    if(game.online.playing()) onlineStatus(ui,game);
    if(game.panel==Play||game.panel==Stepping) return;
    widgets.clear();
    ui.rect(0,0,ui.width,ui.height,opacity(ink,game.panel==Pause?.82f:.95f));
    if(game.panel==Help) manual(ui,game,*this);
    if(game.panel==Pause) {
        float x=center-(game.frontEnd&&game.training()?178.f:0.f);
        ui.label(game.twoPlayers?"PAUSED   /   2 PLAYERS":"PAUSED   /   1 PLAYER",x,mid-227,16,red,Bold,.5f,3);
        constexpr const char *names[]={"Resume","Restart","Controls","Moves","Training","Local versus","Vs CPU","Swap fighters","Main menu","Fighter select"};
        static_assert(std::size(names)==std::size(Game::pauseItems));
        for(int row=0;row<game.pauseCount();row++) {
            float baseline=mid-175+row*40;
            Widget item{x-158,baseline-28,316,40,Game::pauseItems[row]};widgets.push_back(item);
            ui.label(names[row],x,baseline,23,item.contains(mouse)?red:game.menuRow==row?bone:ash,game.menuRow==row?Bold:Normal,.5f);
            if(game.menuRow==row) ui.rect(x-133,baseline-15,6,6,red);
        }
        if(game.frontEnd&&game.training()) {
            ui.rect(center,mid-242,1,427,hair);
            ui.label("TRAINING TOOLS",center+178,mid-227,16,bone,Bold,.5f,2);
            int focus=game.view.focus;
            auto orbit=focus<2?std::string(focus?"4   Pair":"4   Orbit"):text("4   %s",playerLabel(game,focus-2));
            const char* namesTools[]={"0   Fight studio",orbit.c_str(),"5   Clay","6   Impact stop","7   Move study","8   Frame meter",
                dummy,"E   Volumes",game.recording?"C   End loop":"C   Record rival","X   Slow motion",",   Rewind",".   Step",
                fight.infiniteHealth?"F6   Infinite HP on":"F6   Infinite HP off"};
            const bool enabled[]={false,game.view.focus!=0,game.view.clay,game.view.catchHit,game.study!=Idle,game.view.meter,
                game.dummy!=Manual,game.volumes,game.recording,game.slow,false,false,fight.infiniteHealth};
            static_assert(std::size(namesTools)==std::size(Game::trainingItems)&&std::size(enabled)==std::size(namesTools));
            for(int row=0;row<int(std::size(namesTools));row++) {
                float baseline=mid-186+row*33;
                bool focus=game.menuRow==game.pauseCount()+row;
                auto label=row==6?text("9   %s",namesTools[row]):std::string(namesTools[row]);
                button(center+40,baseline,276,label,Game::trainingItems[row],enabled[row]||focus);
                if(focus) ui.rect(center+45,baseline-10,6,6,red);
            }
        }
        if(game.frontEnd) {
            button(center-235,mid+289,230,"Tab   Save exchange",Menu::Capture);
            button(center+5,mid+289,230,"F7   Review captures",Menu::OpenCapture);
        }
        hints(game,ui,center,mid+240,{-1,{{game.padMenus()?"@D-PAD":"ARROWS","SELECT"},{confirmKey(game),"CONFIRM"},{cancelKey(game),"BACK"}}},quiet,.5f);
    } else button(ui.width-134,43,111,"Esc   Close",Menu::Cancel);
}
}
