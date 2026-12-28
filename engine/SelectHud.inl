void selectScreen(Canvas &ui,const Game &game,Hud &hud) {
    constexpr Color night=rgb(0x0b0d12),glass=rgb(0x0b0d12,214),edge=rgb(0x4a4f5c);
    constexpr float panelWide=350,tile=124,tileGap=14;
    bool padInput=game.padMenus();
    float center=ui.width*.5f,left=center-595,right=center+595,low=ui.height;
    gradient(ui,0,170,opacity(night,.94f),opacity(night,0));
    gradient(ui,low-400,215,opacity(night,0),opacity(night,.97f));
    ui.rect(0,low-185,ui.width,185,opacity(night,.97f));
    ui.label("Fighter Select",left,38,25,bone,Bold);
    ui.label("COMBATE",right,37,19,bone,Light,1,9);
    float bar=52;
    ui.rect(0,bar,ui.width,42,glass);
    ui.rect(0,bar,ui.width,1,hair);ui.rect(0,bar+41,ui.width,1,hair);
    std::string back=padInput?"@UP":"Q",next=padInput?"@DOWN":"E";
    buttonLabel(ui,back,left,bar+21,26,bone,true);
    buttonLabel(ui,next,right-buttonLabel(ui,next,0,0,26,bone,false),bar+21,26,bone,true);
    constexpr const char *modes[]={"Training","Local Versus","Vs CPU"};
    constexpr Menu picks[]={Menu::Training,Menu::Local,Menu::Cpu};
    constexpr Mode kinds[]={Lab,Versus,Solo};
    for(int index=0;index<3;index++) {
        Widget tab{center-330+index*220,bar,220,42,picks[index]};
        hud.widgets.push_back(tab);
        bool open=game.mode==kinds[index];
        if(open) {
            ui.quad({tab.left,bar+1},{tab.left+220,bar+1},{tab.left+220,bar+41},{tab.left,bar+41},opacity(red,.12f),opacity(red,.55f));
            ui.rect(tab.left+22,bar+39,176,3,red);
        }
        ui.label(modes[index],tab.left+110,bar+28,20,open||tab.contains(hud.mouse)?bone:quiet,Bold,.5f);
    }
    auto tag=[&](int slot,float x,float y,float high,bool fromRight) {
        const char *word=!slot?"P1":game.mode==Solo?"CPU":game.mode==Lab?"DUMMY":"P2";
        float size=high*.66f,wide=ui.measure(word,size,Bold)+high*.7f,begin=fromRight?x-wide:x;
        ui.rect(begin,y,wide,high,slot?red:bone);
        ui.label(word,begin+wide*.5f,y+high*.5f+size*.36f,size,slot?bone:ink,Bold,.5f);
        return wide;
    };
    for(int slot:{0,1}) {
        const auto &stats=game.fight.player[slot].stats();
        int id=game.lineup[slot];
        float x=slot?right-panelWide:left,top=low-252;
        auto across=[&](float offset){return slot?x+panelWide-offset:x+offset;};
        float anchor=slot?1.f:0.f;
        Widget panel{x,top,panelWide,166,slot?Menu::SecondFighter:Menu::FirstFighter};
        hud.widgets.push_back(panel);
        bool hover=panel.contains(hud.mouse);
        float wide=tag(slot,across(0),top,27,slot);
        ui.label(kitName(game,slot),across(wide+13),top+20,17,bone,Bold,anchor,.8f);
        if(!slot||game.mode==Versus) {
            const Pad *held=game.pad[slot]?game.holding(slot):nullptr;
            ui.label(held?brandNames[int(held->brand)]:"Keyboard",across(panelWide),top+20,16,quiet,Bold,1-anchor);
        }
        ui.label(id?"STRIKER":"GRAPPLER",across(-2),top+84,62,bone,Bold,anchor);
        for(int side:{-1,1}) {
            float arrow=across(panelWide-13)+side*13,middle=top+63;
            Color tint=hover?bone:slot?red:quiet;
            softLine(ui,{arrow-side*4,middle-10},{arrow+side*5,middle},3.4f,tint);
            softLine(ui,{arrow+side*5,middle},{arrow-side*4,middle+10},3.4f,tint);
        }
        ui.rect(x,top+100,panelWide,1,hair);
        ui.label(id?"Mixed martial arts":"Jiu-jitsu",across(0),top+127,18,bone,Bold,anchor);
        ui.label(text("%.0f cm    %.0f kg",stats.height*100,stats.kg),across(0),top+153,18,bone,Bold,anchor);
        struct Trait {const char *name;float level;} traits[]={{"Speed",(stats.speed-1.4f)/1.2f},{"Toughness",(stats.toughness-.8f)/.36f}};
        for(int row:{0,1}) {
            float y=top+127+row*26,meter=x+(slot?0.f:panelWide-172),gauge=78;
            ui.label(traits[row].name,meter+84,y,16,quiet,Bold,1);
            ui.rect(meter+94,y-10,gauge,8,rgb(0x2a2e38));
            ui.rect(meter+94,y-10,gauge*sat(traits[row].level),8,bone);
        }
    }
    float roster=center-tile-tileGap*.5f,shelf=low-284;
    for(int id:{0,1}) {
        Widget cell{roster+id*(tile+tileGap),shelf,tile,tile,Menu::FirstFighter};
        bool first=game.lineup[0]==id,second=game.lineup[1]==id;
        if(!first) hud.widgets.push_back(cell);
        ui.rect(cell.left-1,shelf-1,tile+2,tile+2,edge);
        ui.picture(cell.left,shelf,tile,tile,{id*.5f,0},{id*.5f+.5f,1});
        gradientBox(ui,cell.left,shelf+tile-44,tile,44,opacity(night,0),opacity(night,.92f));
        ui.label(id?"Striker":"Grappler",cell.left+tile*.5f,shelf+tile-10,17,bone,Bold,.5f);
        if(!first&&cell.contains(hud.mouse)) outline(ui,cell.left,shelf,tile,tile,2,quiet);
        float inset=first?0.f:5.f;
        if(first) outline(ui,cell.left-5,shelf-5,tile+10,tile+10,4,bone);
        if(second) outline(ui,cell.left-inset,shelf-inset,tile+2*inset,tile+2*inset,4,red);
        if(first) tag(0,cell.left-5,shelf-17,24,false);
        if(second) tag(1,cell.left+tile+5,shelf-17,24,true);
    }
    Widget start{center-139,low-138,278,52,Menu::Accept};
    hud.widgets.push_back(start);
    ui.rect(start.left,start.top,start.width,start.height,bone);
    ui.rect(start.left,start.top,6,start.height,red);
    if(start.contains(hud.mouse)) outline(ui,start.left-3,start.top-3,start.width+6,start.height+6,2,bone);
    ui.label(game.training()?"TRAIN":"FIGHT",center+3,start.top+37,31,ink,Bold,.5f,1);
    ui.rect(0,low-62,ui.width,1,hair);
    struct Legend {std::string key;const char *word;};
    std::vector<Legend> legend=padInput?std::vector<Legend>{{"@LEFT / @RIGHT","Fighter"},{caps(game.menuButton(Throw)),"Other fighter"},{"@UP / @DOWN","Mode"},{caps(game.menuButton(Jab)),"Controls"},{cancelKey(game),"Back"},{confirmKey(game),"Start"}}:
        std::vector<Legend>{{"A / D","Fighter"},{"LEFT / RIGHT",game.mode==Versus?"Player 2":"Opponent"},{"Q / E","Mode"},{"C","Controls"},{cancelKey(game),"Back"},{confirmKey(game),"Start"}};
    auto row=[&](float x,bool draw) {
        for(auto &item:legend) {
            x+=buttonLabel(ui,item.key,x,low-31,24,bone,draw)+9;
            if(draw) ui.label(item.word,x,low-25,17,bone,Bold);
            x+=ui.measure(item.word,17,Bold)+28;
        }
        return x-28;
    };
    row(center-row(0,false)*.5f,true);
}
