#include "Hud.hpp"
#include "Contact.hpp"
#include <string>

namespace fl {
namespace {
constexpr Color white=rgb(0xf2f1e9),muted=rgb(0xb8c0c4),
    orange=rgb(0xff824c),ice=rgb(0x9bcbd7),red=rgb(0xff604e),line=rgb(0xe8eff3,50);
constexpr const char *dummies[]={"Manual","High guard","Low guard","Crouch","Guard > Jab","Jab loop","Cross loop","Sparring","Playback"};
constexpr const char *phases[]={"Ready","Startup","Active","Recovery","Hit stun","Guard","Crouch","Down","Held","Out"};
constexpr const char *results[]={"","Miss","Contact","Blocked","Guard break","Counter","Escape","Thrown","Stoppage","Grip","Pin","Release"};
constexpr const char *heights[]={"High","Mid","Low","Grab"};
template<class... Args> std::string text(const char *format,Args... args) {
    char data[150];std::snprintf(data,sizeof data,format,args...);return data;
}
void gradient(Canvas &ui,float top,float height,Color start,Color end) {
    ui.quad({0,top},{ui.width,top},{ui.width,top+height},{0,top+height},start,end);
}
void emblem(Canvas &ui,float left,float top) {
    ui.quad({left+9,top},{left+29,top},{left+25,top+6},{left+6,top+6},orange,orange);
    ui.quad({left+5,top+9},{left+24,top+9},{left+19,top+15},{left+2,top+15},orange,orange);
    ui.quad({left+1,top+18},{left+10,top+18},{left-4,top+29},{left-4,top+29},orange,orange);
    ui.label("FIGHT CLUB",left+39,top+24,26,white,Slant,0,.4f);
}
constexpr Color startup=rgb(0xffb962),active=rgb(0x97df91),recovery=rgb(0x657ab3),clinch=rgb(0xcb9dea),guard=rgb(0x51818b);
Phase displayPhase(const Fight &fight,int index) {
    if(fight.tie.owner>=0||fight.pin.owner>=0) return Held;
    const Fighter &fighter=fight.player[index];
    const auto &other=fight.player[1-index].doll;
    if(fighter.stun&&(fight.last.result==Broken||(other.active&&other.thrownBy!=Idle))) return Return;
    return fighter.visiblePhase();
}
Color tickColor(const Fight &before,const Fight &after,int index) {
    if(before.freeze) return white;
    const Fighter &prior=before.player[index],&fighter=after.player[index];
    Phase phase=displayPhase(after,index);
    if(phase==Held) return clinch;
    if(prior.stun==1&&!fighter.stun) phase=displayPhase(before,index);
    if(prior.doll.active||fighter.doll.active||phase==Stunned||fighter.vitality<=0) return red;
    if(prior.guardStun||fighter.guardStun) return ice;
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
const char* playerLabel(const Game& game,int slot) {
    if(!game.frontEnd) return slot?"P2":"P1";
    bool alternate=slot&&game.lineup[0]==game.lineup[1];
    if(game.lineup[slot]) return alternate?"IVORY":"BLACK";
    return alternate?"BLUE":"WHITE";
}
void frameMeter(Canvas &ui,const Game &game,Hud &hud) {
    float left=ui.width*.5f-596,top=ui.height-174;
    ui.rect(0,top-5,ui.width,66,rgb(0x070d11,227));
    ui.rect(0,top-5,ui.width,1,line);
    ui.label("INPUT    /    60 TICKS",left,top+11,12,white,Bold,0,1);
    float legend=left+232;
    auto key=[&](Color color,const char *name) {
        ui.rect(legend,top+2,8,8,color);
        ui.label(name,legend+15,top+11,12,muted);
        legend+=ui.measure(name,12)+36;
    };
    key(startup,"Startup");key(active,"Active");key(recovery,"Recovery");key(guard,"Guard");key(ice,"Block stun");
    key(red,"Stun / down");key(clinch,"Clinch");key(white,"Hitstop");
    int selected=0;
    for(int age=0;age<60;age++) {
        float pos=left+232+(59-age)*16;
        bool present=age<game.available;
        if(present&&age>0) {
            Widget cell{pos,top+15,16,41,Menu::Previous,-1,age};
            hud.widgets.push_back(cell);
            if(cell.contains(hud.mouse)) selected=age;
        }
        const Fight &after=game.past(present?age:0),&before=game.past(present?age+1:0);
        for(int index:{0,1}) {
            float row=top+19+index*20;
            ui.rect(pos,row,age%10==0?12:14,14,present?tickColor(before,after,index):line);
            if(present&&(after.player[index].input&~before.player[index].input&attacks)) {
                ui.rect(pos,row,7,7,rgb(0x11191f));
                ui.rect(pos+1,row+1,5,5,white);
            }
        }
        if(present&&age==selected) ui.rect(pos-1,top+16,age%10==0?14:16,2,age?white:orange);
    }
    const Fight &sample=game.past(selected);
    for(int index:{0,1}) {
        float row=top+31+index*20;
        ui.label(playerLabel(game,index),left,row,14,index?orange:ice,Bold);
        std::string label=inputLabel(sample.player[index].input);
        ui.label(label,left+62,row,13*std::min(1.f,160/ui.measure(label,13)),white);
    }
    ui.label(selected?text("-%d ticks    /    F %05d    /    Click to rewind",selected,sample.frame):"Click an earlier tick to rewind",left+1192,top+11,12,selected?white:muted,Normal,1);
}
constexpr Color amber=rgb(0xffc66c),healthy=rgb(0x94a4ac);
Color injuryColor(float trauma) {
    return trauma>=75?red:trauma>=40?orange:trauma>0?amber:healthy;
}
const char *effect(const Fighter &fighter,Site site) {
    const Body &body=fighter.body;
    if(site==SiteCount) return "";
    bool out=body.trauma[site]>=100;
    if(eyeSite(site)) return out?"Vision stoppage":body.trauma[site]>32?"Eye closing":"Eye hurt";
    if(out&&body.stopped()) return "Stoppage";
    if(site==Ribs||site==Spine||site==Pelvis) return "Slower stamina recovery";
    if(site<LShoulder) return "Pain reduces power";
    bool right=site>=RightShoulder;
    if(site>=sideSite(LThigh,right)) return out?"No kicks or grabs":"Slower steps";
    bool lead=right==(fighter.leadSide()!=0);
    if(out) return lead?"No jab, hook or grabs":"No cross or grabs";
    return lead?"Weaker jab and hook":"Weaker cross";
}
void bodyMap(Canvas &ui,const Body &body,float x,float y) {
    auto color=[&](Site a,Site b){return injuryColor(body.peak(a,b)*100);};
    auto segment=[&](float x1,float x2,float h,float a,float b,float k,Color tint) {
        ui.quad({x+x1,y+h},{x+x2,y+h},{x+b,y+k},{x+a,y+k},tint,tint);
    };
    Color head=injuryColor(100*std::max(body.peak(Crown,Jaw),body.peak(LeftEye,RightEye)));
    segment(-3,3,0,-4.6f,4.6f,3,head);
    segment(-4.6f,4.6f,3,-3.6f,3.6f,8,head);
    segment(-3.6f,3.6f,8,-1.9f,1.9f,10,head);
    ui.rect(x-2.4f,y+10.8f,4.8f,2.3f,injuryColor(body.trauma[Cervical]));
    segment(-8,8,14,-6,6,24,color(Ribs,Spine));
    segment(-6,6,25,-5.5f,5.5f,30,color(Ribs,Spine));
    segment(-6,6,31,-7,7,36,injuryColor(body.trauma[Pelvis]));
    for(int side:{0,1}) {
        float s=side?-1.f:1.f;
        auto part=[&](float x1,float y1,float x2,float y2,float width,Site from,Site to) {
            ui.line({x+s*x1,y+y1},{x+s*x2,y+y2},width,color(sideSite(from,side),sideSite(to,side)));
        };
        part(10.3f,14.6f,12,24,4.8f,LShoulder,LUpper);
        part(12,25.3f,14.4f,33,4,LElbow,LForearm);
        part(14.5f,34,15,38.5f,3.5f,LWrist,LHand);
        part(3.7f,37.3f,5,47,6,LThigh,LThigh);
        part(5,48,5,51,4.5f,LKnee,LKnee);
        part(5,52,6,60,4.3f,LShin,LShin);
        part(4.3f,62,10,62,3,LAnkle,LFoot);
    }
}
Vec injuryPosition(const Pose &pose,const Rig &rig,Site site) {
    const auto &joint=pose.at;
    if(eyeSite(site)) return joint[Head]+pose.rotation[Head]*rig.eye(site==RightEye);
    if(site==Crown) return joint[Head]+pose.rotation[Head].y*.13f;
    if(site==Jaw) return pose.chin();
    if(site==Cervical) return joint[Neck];
    if(site==Pelvis) return joint[Root];
    if(site==Ribs||site==Spine) return mix(joint[Waist],joint[Chest],.65f);
    int side=site>=RightShoulder?sideStride:0;
    int offset=site-sideSite(LShoulder,side);
    constexpr int first[]={Shoulder,Shoulder,Elbow,Elbow,Wrist,Wrist,Hip,Knee,Knee,Ankle,Ankle};
    constexpr int last[]={Shoulder,Elbow,Elbow,Wrist,Wrist,Wrist,Knee,Knee,Ankle,Ankle,Ankle};
    if(offset==LHand-LShoulder) return pose.fist(side);
    return mix(joint[first[offset]+side],joint[last[offset]+side],.5f);
}
void injuryMarker(Presentation &renderer,const Game &game,const Impact &hit) {
    const Fight &fight=game.fight;
    int age=fight.frame-hit.frame;
    if(hit.site==SiteCount||age<0||age>43||game.volumes||game.view.focus||fight.freeze) return;
    int index=1-hit.attacker;
    const Fighter &fighter=fight.player[index];
    float load=fighter.body.trauma[hit.site];
    if(load<=0) return;
    Canvas &ui=renderer.ui;
    Vec target=injuryPosition(fight.displayPose(index),fight.rigs[fighter.id],hit.site);
    Point p=renderer.lens.project(target,ui);
    if(p.y<102||p.y>ui.height-(game.view.meter?175:108)) return;
    float alpha=ramp(0,4,age)*(1-ramp(26,43,age));
    float direction=index?1.f:-1.f;
    float w=ui.measure(siteNames[hit.site],14,Bold)+19;
    float y=std::max(113.f,p.y-32);
    float edge=p.x+direction*64;
    if(edge<w+14||edge>ui.width-w-14) return;
    float left=edge-(index?0:w);
    Color key=opacity(injuryColor(load),alpha),ink=opacity(rgb(0x050b0f),.86f*alpha);
    ui.line(p,{edge,y},3,ink);
    ui.line(p,{edge,y},1.3f,key);
    ui.circle(p,4,8,ink,16);
    ui.circle(p,4,2,key,16);
    ui.rect(left,y-12,w,24,ink);
    ui.rect(edge-(index?0:2),y-12,2,24,key);
    ui.label(siteNames[hit.site],left+.5f*w,y+5,14,opacity(white,alpha),Bold,.5f);
}
const char* kitName(const Game& game,int slot) {
    bool alternate=slot&&game.lineup[0]==game.lineup[1];
    if(game.lineup[slot]) return alternate?"IVORY / TEAL":"BLACK / RED";
    return alternate?"BLUE GI":"WHITE GI";
}
void telemetry(Canvas &ui,const Game &game,int index,const Hud &hud) {
    const auto &fighter=game.fight.player[index];
    const auto &body=fighter.body;
    const char *name=hud.names[fighter.id]?hud.names[fighter.id]:fighter.stats().name;
    float panel=std::min(386.f,ui.width*.292f),width=panel-48;
    float left=index?ui.width-40-panel:88,top=ui.height-107;
    Color tint=index?orange:ice;
    bodyMap(ui,body,index?left+width+29:left-29,top);
    bool mirror=game.lineup[0]==game.lineup[1];
    if(game.frontEnd) ui.label(mirror?kitName(game,index):name,left,top+14,17,white,Bold);
    else {
        ui.label(text("P%d",index+1),left,top+14,15,tint,Bold);
        ui.label(name,left+33,top+14,17,white,Bold);
    }
    bool bot=index&&(game.mode==Solo||(game.training()&&game.dummy!=Manual));
    std::string state=game.fight.tie.owner>=0?"Clinch":fighter.guardStun?"Block stun":phases[displayPhase(game.fight,index)];
    const auto &pin=game.fight.pin;
    if(pin.owner>=0) {
        if(pin.escaping) state=game.fight.last.result==Broken?"Escape":"Release";
        else if(pin.owner==index) state=pin.age<Pin::entry?"Pin entry":pin.pressure>.5f?"Pressure":"Top";
        else state=pin.lane?"Bridge":pin.age<Pin::entry?"Down":"Pinned";
    } else if(fighter.move!=Idle&&game.training()) state=text("%s   %s  %02d",moves[fighter.move].name,state.c_str(),fighter.stateAge);
    else if(fighter.phase()==Free&&body.surge&&body.pain-body.felt()>.06f) state="Pain dulled";
    else if(bot&&fighter.phase()==Free) state="CPU";
    else if(game.pad[index]&&fighter.phase()==Free) state="Gamepad";
    float space=width-48-ui.measure(name,17,Bold);
    ui.label(state,left+width,top+14,14*std::min(1.f,space/std::max(1.f,ui.measure(state,14))),muted,Normal,1);
    ui.label("HEALTH",left,top+29,11,muted,Bold,0,.55f);
    ui.rect(left+66,top+22,width-66,5,rgb(0xffffff,54));
    ui.rect(left+66,top+22,(width-66)*fighter.vitality*.01f,5,fighter.vitality<=30?red:white);
    ui.label("STAMINA",left,top+43,11,muted,Bold,0,.55f);
    ui.rect(left+66,top+36,width-66,4,line);
    ui.rect(left+66,top+36,(width-66)*fighter.balance*.01f,4,fighter.balance<35?amber:tint);
    Site site=game.mainInjury(index);
    if(site!=SiteCount) {
        ui.label(siteNames[site],left,top+62,14,injuryColor(body.trauma[site]),Bold);
        ui.label(effect(fighter,site),left+width,top+62,14,white,Normal,1);
    } else if(game.training()) {
        ui.label(text("%.0f KG   /   %.0f CM",fighter.stats().kg,fighter.stats().height*100),left,top+62,12,muted);
    }
}
void contact(Canvas &ui,const Game &game) {
    float center=ui.width*.5f,base=ui.height-86;
    const Fight &fight=game.fight;
    auto label=[&](int slot){return playerLabel(game,slot);};
    const auto &hit=fight.last;
    bool disabled=(game.dummy==GuardJab||game.dummy==RepeatJab||game.dummy==RepeatCross)&&!fight.player[1].body.can(game.dummy==RepeatCross?Drive:Lead,fight.player[1].leadSide());
    int down=fight.player[0].doll.canRoll()?0:fight.player[1].doll.canRoll()?1:-1;
    bool falling=hit.result==Grabbed&&fight.player[1-hit.attacker].doll.active&&fight.player[1-hit.attacker].doll.ground<0;
    bool grappling=fight.tie.owner>=0||fight.pin.owner>=0||falling||down>=0;
    auto grab=[&](int player){return game.pad[player]?"LB / L1":player?"U":"R";};
    auto guard=[&](int player){return game.pad[player]?"RT / R2":player?"L":"Space";};
    auto clock=[&](float fraction){
        ui.rect(center-134,base+34,268,2,line);
        ui.rect(center-134,base+34,268*sat(fraction),2,orange);
    };
    if(fight.winner>=0) {
        std::string winner=fight.winner==2?"DRAW":text("%s  /  %s",label(fight.winner),fight.visionStop()?"VISION STOPPAGE":game.complete()?"MATCH WON":game.timer==0?"ROUND WON":"STOPPAGE");
        ui.label(winner,center,base,23,white,Bold,.5f);
        if(!game.training()&&game.timer==0) {
            ui.label(game.complete()?"Time expired    /    ENTER   Rematch":"Time expired    /    Next round",center,base+27,14,orange,Normal,.5f);
        } else if(!game.training()&&hit.site!=SiteCount&&(hit.result==Knockout||fight.visionStop())) {
            ui.label(text("%s   /   %s      %s",moves[hit.move].name,siteNames[hit.site],game.complete()?"ENTER   Rematch":"Next round"),
                     center,base+27,14,orange,Normal,.5f);
        } else if((hit.result==Knockout||fight.visionStop())&&hit.hits>1) {
            ui.label(text("%s    /    %d HITS    /    %.0f DMG%s",boxing[hit.route].label,hit.hits,hit.totalDamage,game.training()?"      T   Reset":game.complete()?"      ENTER   Rematch":""),center,base+27,14,orange,Bold,.5f);
        } else if(game.training()&&hit.result==Knockout) {
            ui.label(text("%s   /   %s   /   %.0f DMG     T   Reset",moves[hit.move].name,hit.site==SiteCount?"Contact":siteNames[hit.site],hit.damage),center,base+27,14,orange,Normal,.5f);
        } else ui.label(game.training()?"T   Reset position":game.complete()?"ENTER   Rematch":"Next round",center,base+27,15,orange,Normal,.5f);
    } else if(fight.pin.owner>=0) {
        const auto &pin=fight.pin;
        int owner=pin.owner,defender=1-owner;
        if(pin.escaping) {
            ui.label(fight.player[defender].doll.rollTime>=0?"ESCAPED":"RELEASE",center,base,18,white,Bold,.5f);
        } else if(pin.lane) {
            const char *lane=pin.lane==Far?(game.pad[owner]||owner?"Up":"W"):(game.pad[owner]||owner?"Down":"S");
            ui.label(text("%s   /   BRIDGE",label(defender)),center,base,18,white,Bold,.5f);
            ui.label(pin.posted||fight.player[owner].balance<Pin::postCost?"Breaking free":text("%s   %s + %s to hold",label(owner),guard(owner),lane),center,base+23,15,orange,Bold,.5f);
            clock(1-float(pin.bridgeAge)/Pin::bridgeFrames);
        } else {
            const char *direction=game.pad[defender]||defender?"Up / Down":"W / S";
            ui.label(text("%s   Hold %s to pin    %s to release",label(owner),guard(owner),grab(owner)),center,base,15,white,Bold,.5f);
            ui.label(pin.age<Pin::entry?text("%s    Tap %s to escape",label(defender),grab(defender)):
                     text("%s   %s + %s to turn out",label(defender),direction,grab(defender)),center,base+23,15,orange,Bold,.5f);
            int limit=(fight.player[owner].input&Guard)&&fight.player[owner].balance>0?Pin::limit:Pin::loose;
            clock(1-float(pin.age)/limit);
        }
    } else if(fight.tie.owner>=0) {
        int owner=fight.tie.owner,defender=1-owner;
        bool choosing=fight.tie.move==Clinch;
        const char *light=game.pad[owner]?"A / Cross":owner?"N":"V";
        bool judo=choosing&&fight.player[owner].judoka();
        if(judo) {
            const char *jab=game.pad[owner]?"X":owner?"J":"F",*cross=game.pad[owner]?"Y":owner?"K":"G";
            ui.label(text("%s  Sweep    %s  Shoulder    %s  Knee    %s  Trip",jab,cross,light,grab(owner)),center,base,15,white,Bold,.5f);
        } else ui.label(choosing?text("%s    %s  Knee     %s  Trip",label(owner),light,grab(owner)):moves[fight.tie.move].name,center,base,17,white,Bold,.5f);
        if(fight.tie.age<Tie::escapeFrames) ui.label(text("%s    Tap %s to break",label(defender),grab(defender)),center,base+23,15,orange,Bold,.5f);
        else if(choosing) ui.label(text("%s    Guard knee   /   %s breaks throws",label(defender),grab(defender)),center,base+23,14,muted,Normal,.5f);
        else ui.label(text("%s    Hold %s to brace",label(defender),guard(defender)),center,base+23,15,orange,Bold,.5f);
        clock(1-float(fight.tie.age)/fight.tie.duration());
    } else if(falling) {
        int defender=1-hit.attacker;
        ui.label(text("%s    Hold %s to brace",label(defender),guard(defender)),center,base,17,white,Bold,.5f);
        clock(fight.player[defender].doll.brace);
    } else if(down>=0) {
        const char *brace=fight.player[down].doll.brace>.5f?"Braced   /   ":"";
        ui.label(text("%s%s    %s to roll",brace,label(down),game.pad[down]?"Up / Down":down?"Up / Down":"W / S"),center,base,16,white,Bold,.5f);
        if(fight.canPin(1-down)) ui.label(text("%s    %s  Pin",label(1-down),grab(1-down)),center,base+23,15,orange,Bold,.5f);
        clock(1-fight.player[down].doll.ground/.48f);
    } else if(game.training()&&disabled) {
        ui.label("Dummy arm injured",center,base,18,red,Bold,.5f);
        ui.label("T   Restore     /     Y   Change action",center,base+26,14,muted,Normal,.5f);
    } else if(game.training()) {
        if(game.recording) ui.label(text("REC   %s      %03d / 600",label(1),game.recorded),center,base,20,red,Bold,.5f);
        else if(fight.trade.result!=Quiet) {
            ui.label(text("TRADE   /   %s + %s",moves[hit.move].name,moves[fight.trade.move].name),center,base,18,white,Bold,.5f);
        } else if(hit.route>FirstJab) {
            std::string status=hit.hits>1?text("%d HITS",hit.hits):hit.trap?"FRAME TRAP":results[hit.result];
            ui.label(text("%s    %s    /    %s",label(hit.attacker),boxing[hit.route].label,status.c_str()),center,base,18,hit.trap?orange:white,Bold,.5f);
        } else if(hit.result!=Quiet) {
            ui.label(text("%s    %s    /    %s",label(hit.attacker),moves[hit.move].name,results[hit.result]),center,base,18,white,Bold,.5f);
        } else ui.label(text("%.2f m",fight.separation()),center,base,23,white,Bold,.5f);
        if(fight.trade.result!=Quiet) {
            ui.label(text("%s   %.0f DMG   %+d F     /     %s   %.0f DMG   %+d F",label(hit.attacker),hit.damage,hit.advantage,label(fight.trade.attacker),fight.trade.damage,fight.trade.advantage),center,base+26,14,muted,Normal,.5f);
        } else if(hit.route>FirstJab&&hit.result!=Miss) {
            std::string link=hit.hits>1?text("%.0f TOTAL",hit.totalDamage):hit.gap<0?"CONTACT":hit.gap==0?"NO GAP":text("%d F WINDOW",hit.gap);
            ui.label(text("%.0f DMG    /    %s    /    %+d F    /    %.2f m",hit.damage,link.c_str(),hit.advantage,fight.separation()),center,base+26,14,muted,Normal,.5f);
        } else if(hit.result!=Quiet) {
            std::string info=hit.site==SiteCount?heights[moves[hit.move].height]:siteNames[hit.site];
            ui.label(text("%s    /    %.0f DMG    /    %+d F    /    %.2f m",info.c_str(),hit.damage,hit.advantage,fight.separation()),center,base+26,14,muted,Normal,.5f);
        } else ui.label(game.recording?"C    Stop and loop":"DISTANCE",center,base+25,12,muted,Normal,.5f,1.8f);
    } else {
        ui.label(text("%02d",(game.timer+59)/60),center,base+7,34,white,Bold,.5f);
        ui.label(text("ROUND  %02d",game.round),center,base+29,13,muted,Normal,.5f,1);
        if(game.reaction()<37&&(hit.hits>1||hit.trap)) {
            std::string status=hit.trap?"FRAME TRAP":text("%d HITS",hit.hits);
            ui.label(status,center+(hit.attacker?1:-1)*151,base+2,16,hit.attacker?orange:ice,Bold,.5f);
        }
    }
    if(!game.training()&&fight.winner<0) {
        float y=grappling?base-38:base-4;
        if(grappling) {
            ui.rect(center-99,y-17,198,34,rgb(0x06090b,210));
            ui.label(text("R%d    /    %02d s",game.round,(game.timer+59)/60),center,y+6,17,game.timer<=600?orange:white,Bold,.5f);
        }
        for(int index:{0,1}) for(int dot=0;dot<2;dot++)
            ui.circle({center+(index?1:-1)*(62.f+17*dot),y},4,dot<game.wins[index]?7:1.5f,dot<game.wins[index]?orange:muted);
    }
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
    if(fight.tie.move==Clinch) return fight.tie.age<8?"GRIP":"CLINCH CHOICE";
    if(fight.tie.owner>=0) return fight.tie.age<6?"GRIP":fight.tie.age<12?"WEIGHT SHIFT":fight.tie.move==FootSweep?"SWEEP":fight.tie.move==Trip?"REAP":"ROTATION";
    if(other.doll.active) {
        float time=other.doll.ground;
        if(time<0) return "FALL";
        if(other.vitality==0) return time<.55f?"LANDING":"AT REST";
        if(other.doll.rollTime>=0&&other.doll.rollTime<.49f) return "ROLL";
        return time<.27f?"LANDING":time<.73f?"BRACE":time<.97f?"GATHER":"RISE";
    }
    if(!fight.frame) return "READY";
    if(source.stun||source.doll.active) return "INTERRUPTED";
    if(source.move==Idle) return "RESET STANCE";
    bool kick=isKick(game.study);
    float progress=float(source.stateAge)/source.start(game.study);
    if(source.connected||source.visiblePhase()==Return) return kick&&source.stateAge>source.duration(game.study)-11?"REPLANT":"RETRACTION";
    if(game.study>=Trip) return "ENTRY";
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
    bool grab=game.study>=Trip,kick=isKick(game.study);
    float left=45,top=133;
    ui.rect(left-12,top-20,216,196,rgb(0x090f14,185));
    ui.rect(left-12,top-20,3,32,orange);
    ui.label(text("%02d    /    MOVE STUDY",game.study),left,top,12,ice,Bold,0,1);
    ui.label(moves[game.study].name,left,top+33,23,white,Bold);
    ui.label(studyPhase(game),left,top+56,13,orange,Bold,0,1);
    float active=source.start(game.study);
    bool grapple=grab&&fight.last.result!=Miss;
    int hold=game.study==Clinch?Tie::choiceFrames:Tie::holdFrames;
    float duration=grapple?active+1+hold+Tie::releaseStun:source.duration(game.study);
    float span=186.f/duration;
    ui.rect(left,top+70,186,3,line);
    ui.rect(left,top+70,span*active,3,ice);
    ui.rect(left+span*active,top+70,span*(grapple?hold+1:moves[game.study].active),3,orange);
    ui.rect(left+std::min(duration,float(fight.frame))*span-1,top+66,2,11,white);
    auto stat=[&](int row,const char *label,std::string value){
        ui.label(label,left,top+98+22*row,13,muted);
        ui.label(value,left+186,top+98+22*row,13,white,Bold,1);
    };
    if(grab) {
        stat(0,"Rival trunk tilt",text("%.0f deg",degreesBetween(other.pose.at[Neck]-other.pose.at[Root],up)));
        int remaining=fight.tie.owner<0?(fight.frame<=active?Tie::escapeFrames:0):std::max(0,Tie::escapeFrames-fight.tie.age);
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
        const auto &fighter=game.fight.player[slot];
        Pose pose=game.fight.displayPose(slot);
        const Rig &rig=game.fight.rigs[fighter.id];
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
            capsule(zone.from,zone.to,zone.radius,opacity(ice,.81f));
        }
        if(game.fight.player[1-slot].move>=Trip||game.fight.tie.owner==1-slot) {
            auto holds=gripTargets(fighter,pose);
            for(int part:{1,2,3}) capsule(holds[part].from,holds[part].to,holds[part].radius,ice);
        }
        silhouette(rig.face,Head,ice);
        for(int hand:{0,1}) {
            Vec center=pose.at[Head]+pose.rotation[Head]*rig.eye(hand);
            auto offset=[&](float angle) {return project(center+pose.rotation[Head]*Vec{.020f*std::cos(angle),.007f*std::sin(angle),0}*rig.faceScale());};
            for(int part=0;part<16;part++) ui.line(offset(part*pi/8),offset((part+1)*pi/8),1.3f,orange);
            bool striking=isPunch(fighter.move)&&(leadHand(fighter.move)==(hand*sideStride==fighter.leadSide()));
            bool reaching=fighter.move>=Trip||game.fight.tie.owner==slot;
            Color tint=reaching?orange:striking?fighter.visiblePhase()==Live?red:white:fighter.guarding?ice:opacity(ice,.5f);
            auto shape=handShape(rig,pose,hand);
            for(int i=0;i<int(shape.size());i++) {
                const auto &part=shape[i];
                capsule(part.from,part.to,part.radius,reaching&&i%4>=2?opacity(tint,.34f):tint);
            }
        }
        if(isKick(fighter.move)) {
            Capsule leg=strikingLeg(fighter,pose);
            Color tint=fighter.visiblePhase()==Live?red:white;
            if(fighter.move!=Push) capsule(leg.from,leg.to,leg.radius,tint);
            int rear=sideStride-fighter.leadSide();
            if(fighter.move!=ShortKnee) silhouette(rig.shoes[rear?1:0],Ankle+rear,tint);
        }
    }
    if(game.study!=Idle) {
        bool grab=game.study>=Trip;
        const auto &joint=game.fight.player[grab?1:0].pose.at;
        int hinge=studyHinge(game);
        Point first=project(joint[grab?Root:hinge-1]),middle=project(joint[grab?Waist:hinge]),last=project(joint[grab?Neck:hinge+1]);
        ui.line(first,middle,2,orange);ui.line(middle,last,2,orange);
        for(Point point:{first,middle,last}) ui.circle(point,4,2,white);
    }
    if(game.fight.freeze||(game.fight.last.result==Grabbed&&game.fight.frame==game.fight.last.frame+1)) for(const auto *hit:{&game.fight.last,&game.fight.trade}) {
        if(hit->result==Quiet) continue;
        Point point=project(hit->point);
        ui.circle(point,8,2,orange);ui.circle(point,2,3,white);
    }
}
void manual(Canvas &ui,const Game &game,const Hud &hud) {
    float left=ui.width*.5f-506,top=ui.height*.5f-301;
    ui.label("Controls",left,top+39,36,white,Bold);
    ui.label("1  Jab       2  Cross           1-1-2   /   1-2-1",left+506,top+36,17,white,Bold,.5f);
    ui.label("60 HZ    /    LOCAL PLAY",left+1012,top+36,14,ice,Normal,1,1);
    const float offsets[]={0,192,306,424,625,722,830,927};
    const char *headers[]={"ACTION",playerLabel(game,0),playerLabel(game,1),"PAD","LEVEL","START","ACTIVE","RECOVERY"};
    for(int column=0;column<8;column++) ui.label(headers[column],left+offsets[column],top+92,13,orange,Bold,0,.5f);
    const char *rows[][4]={
        {"Jab","F","J","X  /  Square"},{"Cross","G","K","Y  /  Triangle"},{"Body cross","L Shift + G","; + K","LT + Y  /  L2 + Triangle"},
        {"Lead hook","Back + F","Back + J","Back + X / Square"},{"Low kick","V","N","A  /  Cross"},{"Body kick","B","M","B  /  Circle"},
        {"Push kick","Fwd + B","Fwd + M","Fwd + B / Circle"},{"Short knee","Back + V","Back + N","Back + A / Cross"},
        {"Inside trip","R","U","LB  /  L1"},{"Turn throw","Back + R","Back + U","Back + LB / L1"},{"Clinch","Fwd + R","Fwd + U","Fwd + LB / L1"},
        {"Move / sidestep","WASD","Arrows","Stick / D-pad"},{"Guard","Space","L","RT / RB"},{"Crouch","L Shift",";","LT  /  L2"}};
    for(int row=0;row<int(std::size(rows));row++) {
        float baseline=top+120+23*row;
        ui.rect(left,baseline-18,row<Clinch?1012:570,1,line);
        for(int column=0;column<4;column++) ui.label(rows[row][column],left+offsets[column],baseline,16,column?muted:white);
        if(row>=Clinch) continue;
        const Action &action=moves[row+1];
        ui.label(heights[action.height],left+offsets[4],baseline,16,muted);
        ui.label(text("%d / %d",action.startup+game.fight.player[0].stats().delay,action.startup+game.fight.player[1].stats().delay),left+offsets[5],baseline,16,white);
        ui.label(text("%d",action.active),left+offsets[6],baseline,16,white);
        ui.label(text("%d",action.recovery),left+offsets[7],baseline,16,white);
    }
    ui.label(text("Startup %s / %s. Fwd means toward your rival.",playerLabel(game,0),playerLabel(game,1)),left+625,top+365,14,ice);
    ui.label("Clinch   /   Low for knee, throw for trip.",left+625,top+385,14,muted);
    ui.label(text("%s   /   Jab sweeps, cross throws.",hud.names[0]?hud.names[0]:"Lex"),left+625,top+405,14,muted);
    ui.label("Guard to brace. Sidestep to roll. Grab to pin or escape.",left+625,top+425,13,muted);
    ui.rect(left,top+432,1012,1,line);
    ui.label("TRAINING",left,top+470,13,orange,Bold,0,1);
    ui.label("T   Reset      Q   Swap fighters      [  ]   Distance      Y   Dummy      C   Record / loop rival",left+134,top+470,16,white);
    ui.label("I   Injuries     E   Volumes     X   Slow     , / .   Back / step     Esc   Resume     7   Study     8   Frame meter",left+134,top+504,16,white);
    ui.label("CAMERA",left,top+538,13,orange,Bold,0,1);
    ui.label("4   Orbit fighters      Drag   Rotate      Wheel   Zoom      5   Clay      6   Stop on impact",left+134,top+538,16,white);
    ui.label("SYSTEM",left,top+572,13,orange,Bold,0,1);
    ui.label("1 / 2 / 3   Mode      P   Swap pads      Z   Hide HUD      O   Sound      Esc / Start   Pause",left+134,top+572,16,white);
    ui.label("Pad:  A   Confirm     B   Cancel     Select   Reset     Start   Pause         /         H   Return",left+506,top+604,14,orange,Normal,.5f);
}
const char *detail(const Fighter &fighter,Site site) {
    if(eyeSite(site)) return "The eye starts closing above 32. At 100 the fight stops.";
    if(site==Jaw) return "Pain reduces power and speed. A jaw injury alone cannot stop the fight.";
    if(site==Ribs) return "Rib damage weakens strikes and slows stamina recovery.";
    if(site==Spine||site==Pelvis) return "Damage slows stamina recovery. At 100 the fight stops.";
    if(site<LShoulder) return "Pain reduces power and speed. At 100 the fight stops.";
    bool right=site>=RightShoulder;
    if(site>=sideSite(LThigh,right)) return "Damage slows your steps. At 100 you lose kicks, knees and grabs.";
    return right==(fighter.leadSide()!=0)?"Damage weakens the lead arm. At 100 you lose the jab, hook and grabs.":
                                            "Damage weakens the rear arm. At 100 you lose both crosses and grabs.";
}
void inspector(Canvas &ui,const Game &game,std::vector<Widget> &widgets) {
    const auto &fighter=game.fight.player[game.inspectPlayer];
    const Body &body=fighter.body;
    float left=ui.width*.5f-465,top=ui.height*.5f-317;
    ui.label(text("%s   /   Injuries",playerLabel(game,game.inspectPlayer)),left,top+39,32,white,Bold);
    ui.label(text("Pain  %.0f      Adrenaline  %.0f      Pain felt  %.0f",100*body.pain,100*body.adrenaline,100*body.felt()),
             left+930,top+24,17,ice,Normal,1);
    ui.label("Adrenaline temporarily dulls pain. Injuries remain.",left+930,top+48,14,muted,Normal,1);
    ui.label("DAMAGE BY REGION",left,top+85,13,muted,Bold,0,1);
    auto power=[&](Move move) {
        int lead=fighter.leadSide();
        return body.can(move,lead)?text("%.0f%%",100*body.power(move,lead)):std::string("OFF");
    };
    ui.label(text("Power at full stamina      Jab  %s      Cross  %s      Kick  %s",power(Lead).c_str(),power(Drive).c_str(),power(Round).c_str()),
             left+930,top+85,15,white,Normal,1);
    for(int site=0;site<SiteCount;site++) {
        float pos=left+(site/(SiteCount/2))*490,baseline=top+116+(site%(SiteCount/2))*26;
        bool active=game.inspectSite==site;
        float damage=body.trauma[site];
        Color color=injuryColor(damage);
        widgets.push_back({pos-6,baseline-20,448,25,Menu::None,site});
        if(active) {
            ui.rect(pos-6,baseline-20,448,25,rgb(0xffffff,27));
            ui.rect(pos-6,baseline-20,3,25,orange);
        }
        ui.label(siteNames[site],pos+7,baseline,15,active?white:muted,active?Bold:Normal);
        ui.rect(pos+160,baseline-9,205,4,line);
        ui.rect(pos+160,baseline-9,2.05f*damage,4,color);
        ui.label(text("%d",damage>=100?100:std::min(99,int(damage+.5f))),pos+431,baseline,15,color,Normal,1);
    }
    ui.rect(left,top+506,930,1,line);
    Site selected=Site(game.inspectSite);
    ui.label(siteNames[selected],left,top+542,18,injuryColor(body.trauma[selected]),Bold);
    ui.label(detail(fighter,selected),left+160,top+542,16,white);
    ui.label("Low stamina weakens attacks and guard. Take a break from attacking to recover. Guarding slows recovery.",left,top+573,15,muted);
    bool edit=game.training()&&game.fight.winner<0;
    ui.label(edit?"Arrows   Select      Tab   Player      F   +25      G   Max      R   Adrenaline      T   Reset      I   Close":
                  game.training()?"Round over       Arrows   Select       Tab   Player       T   Reset       I   Close":
                                  "Match paused       Arrows   Select       Tab   Player       I   Close       Edit injuries in Training",
             left,top+618,16,orange);
}
}
Widget Hud::pick(Point point) const {
    for(auto &widget:widgets) if(widget.contains(point)) return widget;
    return {};
}
void Hud::layout(Presentation &renderer,const Game &game) {
    Canvas &ui=renderer.ui;
    widgets.clear();
    float center=ui.width*.5f,mid=ui.height*.5f;
    auto button=[&](float left,float baseline,float width,std::string label,Menu action,bool selected=false) {
        Widget item{left,baseline-25,width,36,action};widgets.push_back(item);
        ui.label(label,left+width*.5f,baseline,14,selected?white:item.contains(mouse)?orange:muted,selected?Bold:Normal,.5f,.4f);
        if(selected) ui.rect(left+width*.19f,baseline+10,width*.62f,2,orange);
    };
    if(game.panel==Select) {
        gradient(ui,0,162,rgb(0x04090b,242),rgb(0x04090b,0));
        emblem(ui,45,29);
        button(center-214,47,144,"TRAINING",Menu::Training,game.mode==Lab);
        button(center-70,47,148,"LOCAL VERSUS",Menu::Local,game.mode==Versus);
        button(center+78,47,136,"VS CPU",Menu::Cpu,game.mode==Solo);
        ui.label("FIGHTER SELECT",ui.width-46,47,15,white,Bold,1,2);
        ui.label("VS",center,mid,64,white,Slant,.5f);
        float bottom=ui.height-150;
        gradient(ui,bottom-18,38,rgb(0x050b0e,0),rgb(0x050b0e,245));
        ui.rect(0,bottom+20,ui.width,130,rgb(0x050b0e,245));
        for(int slot:{0,1}) {
            const auto& fighter=game.fight.player[slot];
            float x=center+(slot?1:-1)*310;
            Color tint=slot?orange:ice;
            Widget choice{x-165,bottom,330,105,slot?Menu::SecondFighter:Menu::FirstFighter};
            widgets.push_back(choice);
            ui.label(kitName(game,slot),x,bottom+23,14,tint,Bold,.5f,2);
            ui.label(fighter.id?"STRIKER":"GRAPPLER",x,bottom+65,39,white,Slant,.5f);
            for(int sign:{-1,1}) {
                float arrow=x+sign*138;
                Color ink=choice.contains(mouse)?white:tint;
                for(int dir:{-1,1}) ui.line({arrow,bottom+51},{arrow-sign*9,bottom+51+dir*10},4,ink);
            }
            const auto& stats=fighter.stats();
            ui.label(text("%s    /    %.0f CM    /    %.0f KG",fighter.id?"MMA":"JIU-JITSU",stats.height*100,stats.kg),x,bottom+91,14,muted,Bold,.5f,.6f);
        }
        Widget start{center-109,bottom+23,218,64,Menu::Accept};
        widgets.push_back(start);
        ui.rect(start.left,start.top,start.width,start.height,start.contains(mouse)?white:orange,8);
        ui.label(game.training()?"TRAIN":"FIGHT",center+4,bottom+66,29,rgb(0x091015),Slant,.5f,1);
        ui.rect(0,ui.height-37,ui.width,1,line);
        ui.label(game.pad[0]||game.pad[1]?"Left / right   Fighter       LB / L1   Other fighter       Up / down   Mode       A / X   Start":
            "A / D   Fighter       Left / right   Opponent       Up / down   Mode       Enter   Start",center,ui.height-13,14,muted,Normal,.5f);
        return;
    }
    if(game.training()&&game.volumes) guides(renderer,game);
    if(!game.hidden||(!game.training()&&game.fight.winner>=0)) {
        bool toolbar=!game.frontEnd||game.study!=Idle||game.panel==Stepping;
        gradient(ui,ui.height-156,toolbar?124:156,rgb(0x06090b,0),rgb(0x06090b,241));
        if(toolbar) ui.rect(0,ui.height-37,ui.width,37,rgb(0x06090b,244));
        if(!game.frontEnd) {
            gradient(ui,0,109,rgb(0x04090b,230),rgb(0x04090b,0));
            emblem(ui,45,29);
            button(center-196,47,140,"TRAINING",Menu::Training,game.mode==Lab);
            button(center-56,47,116,"VERSUS",Menu::Local,game.mode==Versus);
            button(center+60,47,126,"VS CPU",Menu::Cpu,game.mode==Solo);
            button(ui.width-284,47,144,"H   Controls",Menu::Controls);
            button(ui.width-151,47,130,"Esc   Pause",Menu::Pause);
        }
        injuryMarker(renderer,game,game.fight.lastContact);
        injuryMarker(renderer,game,game.fight.trade);
        for(int index:{0,1}) telemetry(ui,game,index,*this);
        contact(ui,game);
        if(toolbar) ui.rect(0,ui.height-37,ui.width,1,line);
        float baseline=ui.height-13;
        if(game.training()) {
            if(!game.frontEnd) {
                constexpr const char *views[]={"4   Orbit","4   Pair","4   P1","4   P2"};
                button(32,86,91,views[game.view.focus],Menu::Orbit,game.view.focus!=0);
                button(122,86,77,"5   Clay",Menu::Clay,game.view.clay);
                button(200,86,143,"6   Impact stop",Menu::Catch,game.view.catchHit);
                button(346,86,126,"7   Move study",Menu::Study,game.study!=Idle);
                button(ui.width-182,86,151,"8   Frame meter",Menu::Meter,game.view.meter);
            }
            if(game.view.meter) frameMeter(ui,game,*this);
            if(game.view.focus) ui.label("Drag   Rotate      Right drag   Pan      Scroll   Zoom",ui.width-197,86,12,muted,Normal,1);
            if(game.study!=Idle) {
                studyPanel(ui,game);
                constexpr const char *labels[]={"F Jab","G Cross","Shift+G Body","A+F Hook","V Low","B Kick","D+B Push","A+V Knee","R Trip","A+R Turn","D+R Tie"};
                constexpr int edge[]={-615,-562,-494,-391,-307,-252,-195,-112,-30,23,102,172};
                static_assert(std::size(labels)==Clinch&&std::size(edge)==std::size(studyCommands));
                for(int index=0;index<Clinch;index++) button(center+edge[index],baseline,edge[index+1]-edge[index],labels[index],studyCommands[index+1],game.study==index+1);
                button(center+174,baseline,144,text("Y   %s",dummies[game.dummy]),Menu::Dummy);
                button(33,335,96,"T   Reset",Menu::Reset);
                button(130,335,110,"Q   Swap",Menu::Swap);
                button(33,372,120,"E   Volumes",Menu::Volumes,game.volumes);
                button(153,372,93,"7   Exit",Menu::Study);
            } else if(toolbar) {
                button(center-610,baseline,99,"T   Reset",Menu::Reset);
                button(center-508,baseline,107,"Q   Swap",Menu::Swap);
                button(center-398,baseline,150,text("Y   %s",dummies[game.dummy]),Menu::Dummy);
                button(center-245,baseline,130,"I   Injuries",Menu::Body);
                button(center-112,baseline,126,"E   Volumes",Menu::Volumes,game.volumes);
                button(center+17,baseline,175,game.recording?"C   End loop":"C   Record rival",Menu::Record,game.recording);
            }
            if(toolbar) {
                button(center+(game.study==Idle?195:319),baseline,120,game.slow?"X   0.25x":"X   Speed",Menu::Slow,game.slow);
                float start=game.study==Idle?318:440;
                button(center+start,baseline,(609-start)*.5f,game.study==Idle?",   Rewind":",   Back",Menu::Previous);
                button(center+(609+start)*.5f,baseline,(609-start)*.5f,game.study==Idle?".   Frame step":".   Step",Menu::Step);
            }
        } else if(toolbar) {
            button(ui.width-189,baseline,155,"I   Injuries",Menu::Body);
            ui.label(game.mode==Versus?"LOCAL VERSUS     /     FIRST TO TWO":"VS CPU     /     FIRST TO TWO",center,baseline,13,muted,Normal,.5f,1.1f);
        }
        if(game.training() && (game.panel==Stepping||game.slow||game.volumes||game.study!=Idle||game.view.meter)) {
            std::string details=text("F %05d    /    %s",game.fight.frame,game.panel==Stepping?"ESC  RESUME":game.slow?"0.25x":"LIVE");
            if(game.fight.freeze) details+=text("    /    STOP %d",game.fight.freeze);
            ui.label(details,center,87,14,orange,Bold,.5f);
        }
        if(game.muted) ui.label("MUTED",ui.width-44,game.training()?111:84,12,orange,Normal,1,1);
    }
    if(game.countdown>0) {
        std::string title=game.countdown>32?text("ROUND  %02d",game.round):"READY";
        ui.label(title,center,mid+12,40,white,Bold,.5f,2);
    }
    if(game.panel==Play||game.panel==Stepping) return;
    widgets.clear();
    ui.rect(0,0,ui.width,ui.height,rgb(0x060b0e,game.panel==Pause?191:241));
    if(game.panel==Help) manual(ui,game,*this);
    if(game.panel==Inspect) inspector(ui,game,widgets);
    if(game.panel==Pause) {
        float x=center-(game.frontEnd&&game.training()?178.f:0.f);
        ui.label("PAUSED",x,mid-227,16,orange,Bold,.5f,3);
        constexpr const char *names[]={"Resume","Restart","Controls","Training","Local versus","Vs CPU","Swap fighters","Injuries","Fighter select"};
        static_assert(std::size(names)==std::size(Game::pauseItems));
        for(int row=0;row<game.pauseCount();row++) {
            float baseline=mid-171+row*42;
            Widget item{x-158,baseline-28,316,40,Game::pauseItems[row]};widgets.push_back(item);
            ui.label(names[row],x,baseline,23,item.contains(mouse)?orange:game.menuRow==row?white:muted,game.menuRow==row?Bold:Normal,.5f);
            if(game.menuRow==row) ui.rect(x-133,baseline-15,6,6,orange);
        }
        if(game.frontEnd&&game.training()) {
            ui.rect(center,mid-242,1,427,line);
            ui.label("TRAINING TOOLS",center+178,mid-227,16,ice,Bold,.5f,2);
            int focus=game.view.focus;
            auto orbit=focus<2?std::string(focus?"4   Pair":"4   Orbit"):text("4   %s",playerLabel(game,focus-2));
            const char* namesTools[]={orbit.c_str(),"5   Clay","6   Impact stop","7   Move study","8   Frame meter",
                dummies[game.dummy],"E   Volumes",game.recording?"C   End loop":"C   Record rival","X   Slow motion",",   Rewind",".   Step"};
            const bool enabled[]={game.view.focus!=0,game.view.clay,game.view.catchHit,game.study!=Idle,game.view.meter,
                game.dummy!=Manual,game.volumes,game.recording,game.slow,false,false};
            static_assert(std::size(namesTools)==std::size(Game::trainingItems)&&std::size(enabled)==std::size(namesTools));
            for(int row=0;row<int(std::size(namesTools));row++) {
                float baseline=mid-176+row*36;
                bool focus=game.menuRow==game.pauseCount()+row;
                auto label=row==5?text("Y   %s",namesTools[row]):std::string(namesTools[row]);
                button(center+40,baseline,276,label,Game::trainingItems[row],enabled[row]||focus);
                if(focus) ui.rect(center+45,baseline-10,6,6,orange);
            }
        }
        ui.label(game.pad[0]||game.pad[1]?"D-pad   Select      A / X   Confirm      B / Circle   Back":"Arrows   Select      Enter   Confirm      Esc   Back",center,mid+240,15,muted,Normal,.5f);
    } else button(ui.width-134,43,111,"Esc   Close",Menu::Cancel);
}
}
