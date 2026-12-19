constexpr Color inspectCoral=rgb(0xff655c),inspectGold=rgb(0xffbd55),inspectBlue=rgb(0x5ce2e8);
Color inspectTint(const FindingMark& mark) {
    return mark.joint()?inspectGold:mark.type==Finding::Floor?inspectBlue:inspectCoral;
}
std::string issueName(const FindingMark& mark) {
    if(mark.joint()) return text("P%d  %s %s",1+mark.first/2,mark.first%2?"Right":"Left",hingeNames[mark.second]);
    auto part=[](int id){return text("P%d %s",1+id/ZoneCount,zoneNames[id%ZoneCount]);};
    if(mark.type==Finding::Floor) return part(mark.first)+"  /  mat";
    return part(mark.first)+"  /  "+(mark.first/ZoneCount==mark.second/ZoneCount?std::string(zoneNames[mark.second%ZoneCount]):part(mark.second));
}
std::string issueDetail(const FindingMark& mark) {
    if(mark.type==Finding::Bend) return text("%.1f deg   /   %d deg guide",mark.measure,hingeLimit[mark.second]);
    if(mark.type==Finding::Snap) return text("%.1f deg local turn in 1 tick",mark.measure);
    if(mark.type==Finding::Floor) return text("%.1f mm below floor plane",mark.measure);
    auto material=mark.skin?(mark.gear?"Skin + kit":"Skin"):"Kit";
    return mark.regions==1?text("%s   /   %.0f mm span",material,mark.measure):
        text("%s   /   %.0f mm max of %d",material,mark.measure,mark.regions);
}
void highlight(Presentation& renderer,const StudioReplay& s,Hud& hud) {
    const auto* report=s.audit.at(s.position);
    if(!report||!report->finished) return;
    auto& ui=renderer.ui;
    auto project=[&](Vec v){return renderer.lens.project(v,ui);};
    auto inside=[&](Point p){return p.x>StudioReplay::sidebar+8&&p.x<ui.width-8&&p.y>93&&p.y<ui.height-150;};
    int page=s.audit.selected/4*4;
    int end=std::min(report->count(s.fabric),page+4);
    int index=s.audit.selected;
    for(int i=page;i<end;i++) if(hud.mouse.x>=16&&hud.mouse.x<=316&&hud.mouse.y>=205+48*(i-page)&&hud.mouse.y<251+48*(i-page)) index=i;
    if(index>=end||index<0) return;
    auto& m=report->marks[index];
    Color tint=inspectTint(m);
    for(int pass:{0,1}) for(auto& segment:m.traces) {
        Point a=project(segment.a),b=project(segment.b);
        if(!inside(a)&&!inside(b)) continue;
        ui.line(a,b,(m.joint()?3.f:2.2f)+(pass?0:2.f),pass?tint:opacity(ink,.65f));
    }
    Point center=project(m.point);
    if(!inside(center)) return;
    auto ring=[&](Point axis,float r0,float r1,Color color) {
        auto point=[&](float r,int i){return Point{axis.x+r*std::cos(i*pi/18),axis.y+r*std::sin(i*pi/18)};};
        for(int i=0;i<36;i++) ui.quad(point(r0,i),point(r1,i),point(r1,i+1),point(r0,i+1),color,color);
    };
    float radius=s.closeUp?24.f:18.f;
    Point tag{center.x+60,center.y-48};
    if(tag.x>ui.width-24) tag.x=center.x-60;
    if(tag.y<110) tag.y=center.y+48;
    ui.line(center,tag,2,ink);
    ring(center,radius-2,radius+2,opacity(ink,.82f));
    ring(center,radius-1,radius+1,tint);
    ring(tag,0,14,ink);
    ring(tag,12.5f,14,tint);
    ui.label(text("%d",index+1),tag.x,tag.y+5,14,tint,Bold,.5f);
    hud.widgets.push_back({tag.x-16,tag.y-16,32,32,Menu::FocusIssue,index});

}

void studioPanel(Presentation &renderer,const Game &game,Hud &hud) {
    auto &ui=renderer.ui;
    const auto &s=game.studio;
    const Fight &fight=s.shown();
    const float w=ui.width,h=ui.height,x=StudioReplay::sidebar,bar=h-142;
    constexpr Color panel=rgb(0x121617),subtle=rgb(0xa7aeaa),gold=rgb(0xf7bf73),track=rgb(0x343b3c);
    if(s.guides) guides(renderer,game);
    if(s.inspecting&&s.markers) highlight(renderer,s,hud);
    auto label=[&](std::string name,float left,float baseline,Color color,float anchor=0.f) {
        ui.label(name,left,baseline,11,color,Bold,anchor,1.5f);
    };
    auto control=[&](float left,float top,float width,float height,std::string name,Menu cmd,int arg=1,bool lit=false) {
        Widget box{left,top,width,height,cmd,arg};
        hud.widgets.push_back(box);
        bool hover=box.contains(hud.mouse);
        ui.rect(left,top,width,height,lit?gold:hover?rgb(0x404849):rgb(0x252b2c));
        ui.label(name,left+width*.5f,top+height*.5f+4.5f,13,lit?ink:bone,Bold,.5f,.45f);
    };
    ui.rect(0,0,x,h,panel);
    ui.rect(x,0,w-x,85,panel);
    ui.rect(x,bar,w-x,h-bar,panel);
    ui.rect(x-1,0,1,h,track);
    ui.rect(24,20,4,12,gold);
    label("COMBATE   /   FIGHT STUDIO",39,31,gold);
    ui.label(s.inspecting?"Anatomy inspector":"Fighter tuning",23,73,29,bone,Normal);
    control(24,91,135,32,"Tuning",s.inspecting?Menu::Inspect:Menu::None,1,!s.inspecting);
    control(165,91,143,32,"I   Inspector",s.inspecting?Menu::None:Menu::Inspect,1,s.inspecting);
    if(s.inspecting) {
        auto& scan=s.audit;
        auto* report=scan.at(s.position);
        int checked=scan.complete,total=s.length()+1,marked=0;
        bool ready=report&&report->finished;
        int count=ready?report->count(s.fabric):0;
        for(auto& tick:scan.frames) if(tick.finished&&tick.level(s.fabric)) marked++;
        label(checked==total?"SCAN COMPLETE":text("SCANNING    %d%%",100*checked/total),24,151,checked==total?inspectBlue:subtle);
        ui.label(text("%d flagged ticks",marked),308,152,14,bone,Normal,1);
        ui.rect(24,163,284,2,track);
        ui.rect(24,163,284.f*checked/total,2,inspectBlue);
        label(!ready?"CHECKING FRAME":count?text("%d FINDING%s",count,count==1?"":"S"):"NO FLAGS HERE",24,193,bone);
        if(count>4) {
            control(217,174,25,25,"<",Menu::PageIssue,-1);
            ui.label(text("%d/%d",scan.selected/4+1,(count+3)/4),262,192,12,subtle,Normal,.5f);
            control(282,174,26,25,">",Menu::PageIssue,1);
        }
        int page=scan.selected/4*4;
        if(!count) {
            ui.label(scan.unavailable?"Surface data unavailable":ready?"No flags with current filters":"Fitting skin and clothing",24,230,16,bone);
            ui.label(scan.unavailable?"Showing fitted joints only":ready?"Use F to jump to the next flag.":"You can keep scrubbing.",24,254,14,subtle);
        }
        for(int i=page;i<std::min(page+4,count);i++) {
            auto& mark=report->marks[i];
            float top=205+48*(i-page);
            Widget row{16,top,300,46,Menu::FocusIssue,i};
            hud.widgets.push_back(row);
            bool on=scan.selected==i;
            Color shade=inspectTint(mark);
            ui.rect(16,top,300,46,on?rgb(0x333b3c):row.contains(hud.mouse)?rgb(0x282f30):rgb(0x1c2122));
            ui.rect(16,top,2,46,shade);
            ui.label(text("%02d",i+1),28,top+19,13,shade,Bold);
            ui.label(issueName(mark),57,top+19,15,bone,Bold);
            ui.label(issueDetail(mark),57,top+37,13,subtle);
            ui.label(on&&s.closeUp?"-":"+",301,top+27,15,shade,Bold,.5f);
        }
        if(count<4) {
            if(count) ui.label("Select a finding to zoom in.",24,223+48*count,14,subtle);
            int folded=ready?int(report->marks.size())-report->count(false):0;
            if(!s.fabric&&folded) ui.label(text("%d local fold%s hidden",folded,folded==1?"":"s"),24,385,14,subtle);
        }
        control(24,408,38,30,"<",Menu::NextIssue,-1);
        control(68,408,130,30,"F   Next flag",Menu::NextIssue);
        control(204,408,104,30,"C   Folds",Menu::Fabric,1,s.fabric);
        label("FITTED  /  DEG",24,465,subtle);
        for(int slot:{0,1}) {
            float cx=171+slot*96;
            label(text("P%d   L / R",slot+1),cx,465,slot?rgb(0xf58378):bone,.5f);
            for(int k=0;k<HingeCount;k++) {
                float base=485+16*k;
                if(!slot) ui.label(caps(hingeNames[k]),24,base,11.f,subtle,Bold,0,.55f);
                for(int side:{0,1}) {
                    float deg=report&&report->sampled?report->joints[slot][side][k].angle:0;
                    ui.label(report&&report->sampled?text("%.0f",deg):"-",cx+(side?20:-20),base,15,
                        deg>hingeLimit[k]?inspectGold:bone,Normal,.5f);
                }
            }
        }
        ui.rect(24,574,284,1,track);
        if(!s.saved.empty()) {
            ui.label(s.saved,24,601,14,subtle);
            control(203,583,105,26,text("M   Mark %d",s.marker),Menu::Bookmark);
        } else ui.label("Red   Surface      Gold   Joint      Blue   Floor",24,601,13,subtle);
    } else {
        for(int i=0;i<Tuning::Count;i++) {
            float top=144+44*i;
            auto range=Tuning::ranges[i];
            int value=s.draft.value[i];
            bool selected=i==s.row;
            if(selected) {
                ui.rect(0,top-3,x-1,44,rgb(0x1d2324));
                ui.rect(0,top-3,3,44,gold);
            }
            ui.label(range.name,24,top+19,16,bone,Normal);
            ui.label(text(i==Tuning::Healing?"%d HP":"%d%%",value),x-67,top+19,15,
                     value==range.base?bone:gold,Bold,.5f);
            control(x-123,top,28,27,"-",Menu::Tune,-1-i);
            control(x-39,top,28,27,"+",Menu::Tune,i+1);
            float line=x-54,scale=line/(range.high-range.low);
            ui.rect(24,top+33,line,2,track);
            ui.rect(24,top+33,scale*(value-range.low),2,selected?gold:subtle);
            ui.rect(24+scale*(range.base-range.low),top+31,1,6,bone);
        }
        control(24,508,86,31,"Defaults",Menu::Defaults);
        control(116,508,92,31,"Save",Menu::SavePreset);
        control(214,508,94,31,"Load",Menu::LoadPreset);
        ui.label(s.notice?s.notice:"Arrow keys select and adjust",24,565,14,s.notice?gold:subtle);
        if(s.canApply) control(24,580,284,35,"Apply to Training",Menu::Apply,1,true);
        else ui.label("Preview only outside Training",24,600,15,gold);
    }
    control(24,h-89,135,35,"Tab   Capture",Menu::Capture);
    if(s.localFile) control(165,h-89,143,35,"G   Show file",Menu::RevealCapture);
    else control(165,h-89,143,35,"F7   Latest save",Menu::OpenCapture);
    control(24,h-46,284,33,"Esc    Return",Menu::Cancel);
    for(int i:{0,1}) {
        auto &f=fight.player[i];
        float left=x+24+i*(w-x-348);
        auto tint=i?rgb(0xf58378):bone;
        label(text("P%d    %s",i+1,caps(hud.names[f.id]).c_str()),left,26,tint);
        ui.label(text("%.1f HP",f.vitality),left+300,27,17,bone,Bold,1);
        ui.rect(left,38,300,4,track);
        ui.rect(left,38,(f.vitality+f.recoverable)*300/maxVitality,4,ash);
        ui.rect(left,38,f.vitality*300/maxVitality,4,tint);
        if(s.inspecting) {
            uint16_t keys=s.position?(i?s.inputs[s.position-1].second:s.inputs[s.position-1].first):f.input;
            std::string input;
            constexpr const char* commands[]={"Left","Right","Far","Near","Guard","Duck","Jab","Cross","Low","Kick","Throw"};
            for(int bit=10;bit>=0;bit--) if(keys&(1<<bit)) {
                if(!input.empty()) input+=" + ";
                input+=commands[bit];
                if(input.size()>13) break;
            }
            ui.label(text("%s   /   %s   /   %d",moves[f.move].name,phases[f.visiblePhase()],f.stateAge),left,66,14,subtle);
            ui.label(input,left+300,66,ui.measure(input,13,Bold)>142?10:13,gold,Bold,1);
        } else ui.label(text("Stamina %.0f     Gray %.1f     Leg %.0f%%",f.balance,f.recoverable,100*f.body.legs()),left,66,14,subtle);
    }
    float mid=(w+x)*.5f;
    label(s.original?"A   ORIGINAL":"B   PREVIEW",mid,30,s.original?bone:gold,.5f);
    ui.label(text("%.2f m",fight.separation()),mid,61,19,bone,Normal,.5f);
    float left=x+24,right=w-24;
    bool saved=!s.saved.empty();
    control(left,bar+12,32,29,"<",saved?Menu::BrowseCapture:Menu::Scene,saved?1:-1);
    ui.label(saved?text("Capture  %d / %d",s.clips-s.clip,s.clips):s.scenes[s.scene].title,left+138,bar+33,17,bone,Bold,.5f);
    control(left+244,bar+12,32,29,">",saved?Menu::BrowseCapture:Menu::Scene,saved?-1:1);
    const auto &hit=fight.last;
    if(hit.result!=Quiet)
        ui.label(text("%s   /   %s   /   %.1f dmg",moves[hit.move].name,results[hit.result],hit.damage),left+303,bar+32,15,gold);
    else ui.label("Waiting for contact",left+303,bar+32,15,subtle);
    ui.label(text("%03d / %03d     %.2f s",s.position,s.length(),s.position/60.),right,bar+32,15,bone,Normal,1);
    float step=(right-left)/std::max(1,s.length());
    const auto &frames=s.frames();
    for(int i=1;i<=s.length();i++) {
        float pos=left+step*(i-1);
        for(int slot:{0,1}) ui.rect(pos,bar+55+slot*10,step+.1f,8,tickColor(frames[i-1],frames[i],slot));
        if(frames[i].serial!=frames[i-1].serial) ui.rect(pos,bar+51,2,26,gold);
    }
    if(s.inspecting) for(int i=0;i<=s.length();i++) {
        auto* info=s.audit.at(i);
        Color color=track;
        if(info&&info->finished) color=info->count(s.fabric)?inspectTint(info->marks[0]):rgb(0x4c6664);
        ui.rect(left+step*(i-.5f*(i>0)),bar+79,i==0||i==s.length()?step*.5f+.1f:step+.1f,5,color);
    }
    if(saved) {
        ui.rect(left+step*s.marker-2,bar+48,4,38,inspectBlue);
        ui.rect(left+step*s.marker-5,bar+46,10,4,inspectBlue);
    }
    ui.rect(left+step*s.position-1,bar+49,2,37,bone);
    hud.widgets.push_back({left,bar+45,right-left,43,Menu::Timeline,s.length()});
    float at=left;
    auto tool=[&](float width,std::string name,Menu cmd,bool lit=false) {
        control(at,bar+94,width,33,name,cmd,1,lit);at+=width+6;
    };
    tool(91,s.running?"Pause":"Play loop",Menu::Accept,s.running);
    tool(52,",   -1",Menu::Previous);
    tool(52,".   +1",Menu::Step);
    tool(94,"Next event",Menu::NextEvent);
    tool(69,"X   1/4",Menu::Slow,s.slow);
    tool(128,s.original?"B   Preview":"B   Original",Menu::Compare);
    tool(98,"E   Volumes",Menu::Volumes,s.guides);
    tool(87,"R   Recenter",Menu::ResetView);
    if(s.inspecting) {
        tool(94,s.markers?"V   Hide":"V   Marks",Menu::Markers);
        ui.label("Drag / zoom",right,bar+115,12,subtle,Normal,1);
    } else ui.label("Drag orbit / scroll zoom",right,bar+115,13,subtle,Normal,1);
}
