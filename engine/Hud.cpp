#include "Hud.hpp"
#include <string>

namespace fl {
namespace {
constexpr Color white=rgb(0xf2f1e9),muted=rgb(0xb8c0c4),
    orange=rgb(0xff824c),ice=rgb(0x9bcbd7),red=rgb(0xff604e),line=rgb(0xe8eff3,50);
constexpr const char *dummies[]={"2P live","High guard","Low guard","Crouch","Jab loop","Cross loop","Sparring","Playback"};
constexpr const char *phases[]={"Ready","Startup","Active","Recovery","Hit stun","Guard","Crouch","Down","Held","Out"};
constexpr const char *results[]={"","Miss","Contact","Blocked","Guard break","Counter","Escape","Thrown","Stoppage","Grip","Pin"};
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
    if(fighter.stun&&(fight.last.result==Broken||(fight.last.result==Thrown&&fight.last.attacker==index))) return Return;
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
        ui.label(index?"P2":"P1",left,row,14,index?orange:ice,Bold);
        std::string label=inputLabel(sample.player[index].input);
        ui.label(label,left+32,row,13*std::min(1.f,188/ui.measure(label,13)),white);
    }
    ui.label(selected?text("-%d ticks    /    F %05d    /    Click to rewind",selected,sample.frame):"Click an earlier tick to rewind",left+1192,top+11,12,selected?white:muted,Normal,1);
}
void telemetry(Canvas &ui,const Game &game,int index) {
    const auto &fighter=game.fight.player[index];
    const auto &stats=fighter.stats();
    const auto &body=fighter.body;
    float width=std::min(375.f,ui.width*.282f),left=index?ui.width-44-width:44,top=ui.height-104;
    Color tint=index?orange:ice;
    ui.rect(left,top,3,16,tint);
    ui.label(text("P%d",index+1),left+10,top+14,17,tint,Bold);
    ui.label(text("%.0f KG   /   %.0f CM",stats.kg,stats.height*100),left+50,top+14,14,white);
    bool bot=index&&(game.mode==Solo||(game.training()&&game.dummy!=Manual));
    std::string state=game.fight.tie.owner>=0?"Clinch":fighter.guardStun?"Block stun":phases[displayPhase(game.fight,index)];
    if(fighter.move!=Idle && game.training()) state=text("%s   %s  %02d",moves[fighter.move].name,state.c_str(),fighter.stateAge);
    else if(body.recent!=SiteCount&&fighter.phase()==Free) state=text("%s broken",siteNames[body.recent]);
    else if(bot&&fighter.phase()==Free) state="CPU";
    else if(game.pad[index]&&fighter.phase()==Free) state="Gamepad";
    ui.label(state,left+width,top+14,14,body.recent!=SiteCount?red:muted,Normal,1);
    ui.rect(left,top+24,width,4,rgb(0xffffff,45));
    ui.rect(left,top+24,width*fighter.vitality*.01f,4,fighter.vitality<=30?red:white);
    float values[]={fighter.balance,body.adrenaline*100,body.felt()*100};
    const char *labels[]={"BALANCE","ADRENALINE","PAIN"};
    for(int stat=0;stat<3;stat++) {
        float pos=left+stat*width/3;
        ui.label(labels[stat],pos,top+48,11.5f,muted,Normal,0,.35f);
        ui.label(text("%.0f",values[stat]),pos+width/3-13,top+48,13,stat==1&&values[stat]>1?orange:white,Bold,1);
    }
}
void contact(Canvas &ui,const Game &game) {
    float center=ui.width*.5f,base=ui.height-86;
    const Fight &fight=game.fight;
    const auto &hit=fight.last;
    bool disabled=(game.dummy==RepeatJab||game.dummy==RepeatCross)&&!fight.player[1].body.can(game.dummy==RepeatJab?Lead:Drive,fight.player[1].leadSide());
    int down=fight.player[0].doll.canRoll()?0:fight.player[1].doll.canRoll()?1:-1;
    auto grab=[&](int player){return game.pad[player]?"LB / L1":player?"U":"R";};
    auto clock=[&](float fraction){
        ui.rect(center-134,base+34,268,2,line);
        ui.rect(center-134,base+34,268*sat(fraction),2,orange);
    };
    if(fight.winner>=0) {
        std::string winner=fight.winner==2?"DRAW":text("P%d  /  %s",fight.winner+1,hit.result==Pinned?"PIN":game.complete()?"MATCH WON":game.timer==0?"TIME":"STOPPAGE");
        ui.label(winner,center,base,23,white,Bold,.5f);
        if(game.training()&&hit.result==Knockout) {
            ui.label(text("%s   /   %s   /   %.0f DMG     T   Reset",moves[hit.move].name,hit.site==SiteCount?"Contact":siteNames[hit.site],hit.damage),center,base+27,14,orange,Normal,.5f);
        } else ui.label(game.training()?"T   Reset position":game.complete()?"ENTER   Rematch":"Next round",center,base+27,15,orange,Normal,.5f);
    } else if(fight.pin.owner>=0) {
        int defender=1-fight.pin.owner;
        ui.label(fight.pin.escaping?"ESCAPED":text("P%d   /   PIN",fight.pin.owner+1),center,base,19,white,Bold,.5f);
        if(!fight.pin.escaping) {
            ui.label(text("P%d    Tap %s to escape",defender+1,grab(defender)),center,base+23,15,orange,Bold,.5f);
            clock(1-float(fight.pin.age)/Pin::limit);
        }
    } else if(fight.tie.owner>=0) {
        int owner=fight.tie.owner,defender=1-owner;
        bool choosing=fight.tie.move==Clinch;
        const char *light=game.pad[owner]?"A / Cross":owner?"N":"V";
        ui.label(choosing?text("P%d    %s  Knee     %s  Trip",owner+1,light,grab(owner)):moves[fight.tie.move].name,center,base,17,white,Bold,.5f);
        if(fight.tie.age<Tie::escapeFrames) ui.label(text("P%d    Tap %s to break",defender+1,grab(defender)),center,base+23,15,orange,Bold,.5f);
        else if(choosing) ui.label(text("P%d    Guard knee   /   %s breaks trip",defender+1,grab(defender)),center,base+23,14,muted,Normal,.5f);
        clock(1-float(fight.tie.age)/(choosing?Tie::choiceFrames:Tie::holdFrames));
    } else if(down>=0) {
        ui.label(text("P%d    Tap %s to roll",down+1,game.pad[down]?"up / down":down?"Up / Down":"W / S"),center,base,17,white,Bold,.5f);
        if(fight.canPin(1-down)) ui.label(text("P%d    %s  Pin",2-down,grab(1-down)),center,base+23,15,orange,Bold,.5f);
        clock(1-fight.player[down].doll.ground/.48f);
    } else if(game.training()&&disabled) {
        ui.label("Dummy arm injured",center,base,18,red,Bold,.5f);
        ui.label("T   Restore     /     Y   Change action",center,base+26,14,muted,Normal,.5f);
    } else if(game.training()) {
        if(game.recording) ui.label(text("REC   P2      %03d / 600",game.recorded),center,base,20,red,Bold,.5f);
        else if(fight.trade.result!=Quiet) {
            ui.label(text("TRADE   /   %s + %s",moves[hit.move].name,moves[fight.trade.move].name),center,base,18,white,Bold,.5f);
        } else if(hit.result!=Quiet) {
            ui.label(text("P%d    %s    /    %s",hit.attacker+1,moves[hit.move].name,results[hit.result]),center,base,18,white,Bold,.5f);
        } else ui.label(text("%.2f m",fight.separation()),center,base,23,white,Bold,.5f);
        if(fight.trade.result!=Quiet) {
            ui.label(text("P%d   %.0f DMG   %+d F     /     P%d   %.0f DMG   %+d F",hit.attacker+1,hit.damage,hit.advantage,fight.trade.attacker+1,fight.trade.damage,fight.trade.advantage),center,base+26,14,muted,Normal,.5f);
        } else if(hit.result!=Quiet) {
            std::string info=hit.site==SiteCount?heights[moves[hit.move].height]:siteNames[hit.site];
            ui.label(text("%s    /    %.0f DMG    /    %+d F    /    %.2f m",info.c_str(),hit.damage,hit.advantage,fight.separation()),center,base+26,14,muted,Normal,.5f);
        } else ui.label(game.recording?"C    Stop and loop":"DISTANCE",center,base+25,12,muted,Normal,.5f,1.8f);
    } else {
        ui.label(text("%02d",(game.timer+59)/60),center,base+7,34,white,Bold,.5f);
        ui.label(text("ROUND  %02d",game.round),center,base+29,13,muted,Normal,.5f,1);
    }
    if(!game.training()&&fight.tie.owner<0&&fight.pin.owner<0&&down<0&&fight.winner<0) for(int index:{0,1}) for(int dot=0;dot<2;dot++) {
        ui.circle({center+(index?1:-1)*(62.f+17*dot),base-4},4,dot<game.wins[index]?7:1.5f,dot<game.wins[index]?orange:muted);
    }
}
static float degreesBetween(Vec first,Vec second) {
    return std::acos(std::clamp(dot(unit(first),unit(second)),-1.f,1.f))*180/pi;
}
static int studyHinge(const Game &game) {
    int lead=game.fight.player[0].leadSide();
    return game.study==Lead?Elbow+lead:isCross(game.study)?Elbow+sideStride-lead:Knee+sideStride-lead;
}
static const char *studyPhase(const Game &game) {
    const Fight &fight=game.fight;
    const Fighter &source=fight.player[0],&other=fight.player[1];
    if(fight.freeze) return fight.last.result==Thrown?"RELEASE":fight.last.result==Broken?"ESCAPE":fight.last.result==Blocked?"BLOCK":"IMPACT";
    if(fight.pin.owner>=0) return fight.pin.escaping?"ESCAPE":"PIN";
    if(fight.tie.move==Clinch) return fight.tie.age<8?"GRIP":"CLINCH CHOICE";
    if(fight.tie.owner>=0) return fight.tie.age<6?"GRIP":fight.tie.age<12?"WEIGHT SHIFT":fight.tie.move==Trip?"REAP":"ROTATION";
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
        stat(0,"P2 trunk tilt",text("%.0f deg",degreesBetween(other.pose.at[Neck]-other.pose.at[Root],up)));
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
    const char *event=fight.last.result==Grabbed?"Grip":fight.last.result==Broken?"Escape":fight.last.result==Thrown?"Release":"Contact";
    stat(3,event,fight.last.result==Quiet||fight.last.result==Miss?"-":text("F %02d",fight.last.frame+1));
}
void guides(Renderer &renderer,const Game &game) {
    Canvas &ui=renderer.ui;
    auto project=[&](Vec point){return renderer.lens.project(point,ui);};
    for(const auto &fighter:game.fight.player) {
        const Rig &rig=renderer.rigs[fighter.id];
        auto silhouette=[&](const ContactHull &hull,int joint,Color tint) {
            std::array<Point,64> points;
            for(int index=0;index<64;index++) points[index]=project(fighter.pose.at[joint]+fighter.pose.rotation[joint]*hull[index]);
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
        auto zones=targets(fighter,fighter.pose);
        for(int part:{1,2,3,4,5,6,8}) {
            auto &zone=zones[part];
            if(part>5&&!fighter.guarding) continue;
            capsule(zone.from,zone.to,zone.radius,opacity(ice,.81f));
        }
        silhouette(rig.face,Head,ice);
        for(int hand:{0,1}) {
            bool striking=isPunch(fighter.move)&&((fighter.move==Lead)==(hand*sideStride==fighter.leadSide()));
            Color tint=striking?fighter.visiblePhase()==Live?red:white:fighter.guarding?ice:opacity(ice,.5f);
            silhouette(rig.fists[hand],Wrist+hand*sideStride,tint);
        }
        if(isKick(fighter.move)) {
            Capsule leg=strikingLeg(fighter,fighter.pose);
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
    if(game.fight.freeze) for(const auto *hit:{&game.fight.last,&game.fight.trade}) {
        if(hit->result==Quiet) continue;
        Point point=project(hit->point);
        ui.circle(point,8,2,orange);ui.circle(point,2,3,white);
    }
}
void manual(Canvas &ui,const Game &game) {
    float left=ui.width*.5f-506,top=ui.height*.5f-301;
    ui.label("Controls",left,top+39,36,white,Bold);
    ui.label("60 HZ    /    LOCAL PLAY",left+1012,top+36,14,ice,Normal,1,1);
    const float offsets[]={0,192,306,424,625,722,830,927};
    const char *headers[]={"ACTION","P1","P2","PAD","LEVEL","START","ACTIVE","RECOVERY"};
    for(int column=0;column<8;column++) ui.label(headers[column],left+offsets[column],top+92,13,orange,Bold,0,.5f);
    const char *rows[][4]={
        {"Jab","F","J","X  /  Square"},{"Cross","G","K","Y  /  Triangle"},{"Body cross","L Shift + G","; + K","LT + Y  /  L2 + Triangle"},
        {"Low kick","V","N","A  /  Cross"},{"Body kick","B","M","B  /  Circle"},
        {"Push kick","Fwd + B","Fwd + M","Fwd + B / Circle"},{"Short knee","Back + V","Back + N","Back + A / Cross"},
        {"Inside trip","R","U","LB  /  L1"},{"Turn throw","Back + R","Back + U","Back + LB / L1"},{"Clinch","Fwd + R","Fwd + U","Fwd + LB / L1"},
        {"Move / sidestep","WASD","Arrows","Stick / D-pad"},{"Guard","Space","L","RT / RB"},{"Crouch","L Shift",";","LT  /  L2"}};
    for(int row=0;row<int(std::size(rows));row++) {
        float baseline=top+120+25*row;
        ui.rect(left,baseline-18,row<MoveCount-1?1012:570,1,line);
        for(int column=0;column<4;column++) ui.label(rows[row][column],left+offsets[column],baseline,16,column?muted:white);
        if(row>=MoveCount-1) continue;
        const Action &action=moves[row+1];
        ui.label(heights[action.height],left+offsets[4],baseline,16,muted);
        ui.label(text("%d / %d",action.startup+game.fight.player[0].stats().delay,action.startup+game.fight.player[1].stats().delay),left+offsets[5],baseline,16,white);
        ui.label(text("%d",action.active),left+offsets[6],baseline,16,white);
        ui.label(text("%d",action.recovery),left+offsets[7],baseline,16,white);
    }
    ui.label("Startup: P1 / P2.    Fwd: toward opponent.",left+625,top+370,15,ice);
    ui.label("Clinch: light kick for knee, throw for trip.",left+625,top+395,15,muted);
    ui.label("Down: tap sidestep to roll. Throw: pin or escape.",left+625,top+420,15,muted);
    ui.rect(left,top+432,1012,1,line);
    ui.label("TRAINING",left,top+470,13,orange,Bold,0,1);
    ui.label("T   Reset      Q   Swap builds      [  ]   Distance      Y   Dummy      C   Record / loop P2",left+134,top+470,16,white);
    ui.label("I   Injuries     E   Volumes     X   Slow     , / .   Back / step     Esc   Resume     7   Study     8   Frame meter",left+134,top+504,16,white);
    ui.label("CAMERA",left,top+538,13,orange,Bold,0,1);
    ui.label("4   Orbit: pair / P1 / P2      Drag   Rotate      Wheel   Zoom      5   Clay      6   Stop on impact",left+134,top+538,16,white);
    ui.label("SYSTEM",left,top+572,13,orange,Bold,0,1);
    ui.label("1 / 2 / 3   Mode      P   Swap pads      Z   Hide HUD      O   Sound      Esc / Start   Pause",left+134,top+572,16,white);
    ui.label("Pad:  A   Confirm     B   Cancel     Select   Reset     Start   Pause         /         H   Return",left+506,top+604,14,orange,Normal,.5f);
}
void inspector(Canvas &ui,const Game &game,std::vector<Widget> &widgets) {
    auto &body=game.fight.player[game.inspectPlayer].body;
    float left=ui.width*.5f-465,top=ui.height*.5f-306;
    ui.label(text("P%d   /   Body",game.inspectPlayer+1),left,top+42,34,white,Bold);
    ui.label(text("Adrenaline  %.0f     /     Pain  %.0f     /     Felt  %.0f",body.adrenaline*100,body.pain*100,body.felt()*100),left+930,top+37,17,ice,Normal,1);
    ui.label("TRAUMA BY REGION",left,top+86,13,muted,Bold,0,1);
    ui.label("100  /  STRUCTURAL FAILURE",left+930,top+86,13,orange,Normal,1,.8f);
    for(int site=0;site<SiteCount;site++) {
        float pos=left+(site/14)*490,baseline=top+119+(site%14)*28;
        bool active=game.inspectSite==site;
        float damage=body.trauma[site];
        Color color=damage>=100?red:damage>=50?orange:ice;
        widgets.push_back({pos-6,baseline-20,448,27,Menu::None,site});
        if(active) ui.rect(pos-6,baseline-20,448,27,rgb(0xffffff,27));
        ui.label(siteNames[site],pos+7,baseline,15,active?white:muted,active?Bold:Normal);
        ui.rect(pos+160,baseline-9,180,4,line);
        ui.rect(pos+160,baseline-9,1.8f*damage,4,color);
        ui.label(damage>=100?"Broken":text("%.0f",damage),pos+431,baseline,15,damage?color:muted,Normal,1);
    }
    ui.rect(left,top+510,930,1,line);
    ui.label("Arrows   Select       Tab   Player       F   +25       G   Break       R   Adrenaline       T   Reset       I   Resume",left,top+549,16,white);
    ui.label(game.fight.winner>=0?"Round over. Reset to edit injuries.":"Adrenaline masks pain. It cannot restore a broken limb.",left,top+590,16,orange);
}
}
Widget Hud::pick(Point point) const {
    for(auto &widget:widgets) if(widget.contains(point)) return widget;
    return {};
}
void Hud::layout(Renderer &renderer,const Game &game) {
    Canvas &ui=renderer.ui;
    widgets.clear();
    float center=ui.width*.5f,mid=ui.height*.5f;
    auto button=[&](float left,float baseline,float width,std::string label,Menu action,bool selected=false) {
        Widget item{left,baseline-25,width,36,action};widgets.push_back(item);
        ui.label(label,left+width*.5f,baseline,14,selected?white:item.contains(mouse)?orange:muted,selected?Bold:Normal,.5f,.4f);
        if(selected) ui.rect(left+width*.19f,baseline+10,width*.62f,2,orange);
    };
    if(game.training()&&game.volumes) guides(renderer,game);
    if(!game.hidden||(!game.training()&&game.fight.winner>=0)) {
        gradient(ui,0,109,rgb(0x04090b,230),rgb(0x04090b,0));
        gradient(ui,ui.height-156,124,rgb(0x06090b,0),rgb(0x06090b,241));
        ui.rect(0,ui.height-37,ui.width,37,rgb(0x06090b,244));
        emblem(ui,45,29);
        button(center-196,47,140,"TRAINING",Menu::Training,game.mode==Lab);
        button(center-56,47,116,"VERSUS",Menu::Local,game.mode==Versus);
        button(center+60,47,126,"VS CPU",Menu::Cpu,game.mode==Solo);
        button(ui.width-284,47,144,"H   Controls",Menu::Controls);
        button(ui.width-151,47,130,"Esc   Pause",Menu::Pause);
        for(int index:{0,1}) telemetry(ui,game,index);
        contact(ui,game);
        ui.rect(0,ui.height-37,ui.width,1,line);
        float baseline=ui.height-13;
        if(game.training()) {
            constexpr const char *views[]={"4   Orbit","4   Pair","4   P1","4   P2"};
            button(32,86,91,views[game.view.focus],Menu::Orbit,game.view.focus!=0);
            button(122,86,77,"5   Clay",Menu::Clay,game.view.clay);
            button(200,86,143,"6   Impact stop",Menu::Catch,game.view.catchHit);
            button(346,86,126,"7   Move study",Menu::Study,game.study!=Idle);
            button(ui.width-182,86,151,"8   Frame meter",Menu::Meter,game.view.meter);
            if(game.view.meter) frameMeter(ui,game,*this);
            if(game.view.focus) ui.label("Drag   Rotate      Right drag   Pan      Scroll   Zoom",ui.width-197,86,12,muted,Normal,1);
            if(game.study!=Idle) {
                studyPanel(ui,game);
                constexpr const char *labels[]={"F  Jab","G  Cross","Shift+G  Body","V  Low","B  Kick","D+B  Push","A+V  Knee","R  Trip","A+R  Turn","D+R  Tie"};
                constexpr int edge[]={-615,-559,-482,-368,-306,-243,-152,-61,1,88,172};
                static_assert(std::size(labels)==MoveCount-1&&std::size(edge)==MoveCount);
                for(int index=0;index<MoveCount-1;index++) button(center+edge[index],baseline,edge[index+1]-edge[index],labels[index],studyCommands[index+1],game.study==index+1);
                button(center+174,baseline,144,text("Y   %s",dummies[game.dummy]),Menu::Dummy);
                button(33,335,96,"T   Reset",Menu::Reset);
                button(130,335,110,"Q   Swap",Menu::Swap);
                button(33,372,120,"E   Volumes",Menu::Volumes,game.volumes);
                button(153,372,93,"7   Exit",Menu::Study);
            } else {
                button(center-610,baseline,99,"T   Reset",Menu::Reset);
                button(center-508,baseline,107,"Q   Swap",Menu::Swap);
                button(center-398,baseline,150,text("Y   %s",dummies[game.dummy]),Menu::Dummy);
                button(center-245,baseline,130,"I   Injuries",Menu::Body);
                button(center-112,baseline,126,"E   Volumes",Menu::Volumes,game.volumes);
                button(center+17,baseline,175,game.recording?"C   End loop":"C   Record P2",Menu::Record,game.recording);
            }
            button(center+(game.study==Idle?195:319),baseline,120,game.slow?"X   0.25x":"X   Speed",Menu::Slow,game.slow);
            float start=game.study==Idle?318:440;
            button(center+start,baseline,(609-start)*.5f,game.study==Idle?",   Rewind":",   Back",Menu::Previous);
            button(center+(609+start)*.5f,baseline,(609-start)*.5f,game.study==Idle?".   Frame step":".   Step",Menu::Step);
        } else ui.label(game.mode==Versus?"LOCAL VERSUS     /     FIRST TO TWO":"VS CPU     /     FIRST TO TWO",center,baseline,13,muted,Normal,.5f,1.1f);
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
    if(game.panel==Help) manual(ui,game);
    if(game.panel==Inspect) inspector(ui,game,widgets);
    if(game.panel==Pause) {
        ui.label("PAUSED",center,mid-164,15,orange,Bold,.5f,3);
        constexpr const char *names[]={"Resume","Restart","Controls","Training","Local versus","Vs CPU","Swap builds"};
        constexpr Menu actions[]={Menu::Pause,Menu::Reset,Menu::Controls,Menu::Training,Menu::Local,Menu::Cpu,Menu::Swap};
        for(int row=0;row<7;row++) {
            float baseline=mid-99+row*41;
            Widget item{center-167,baseline-28,334,40,actions[row]};widgets.push_back(item);
            ui.label(names[row],center,baseline,24,item.contains(mouse)?orange:game.menuRow==row?white:muted,game.menuRow==row?Bold:Normal,.5f);
            if(game.menuRow==row) ui.rect(center-128,baseline-15,6,6,orange);
        }
        ui.label("Arrows   /   Enter",center,mid+215,15,muted,Normal,.5f);
    } else button(ui.width-134,43,111,"Esc   Close",Menu::Cancel);
}
}
