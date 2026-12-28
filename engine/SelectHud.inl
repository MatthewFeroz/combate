void selectScreen(Canvas &ui,const Game &game,Hud &hud) {
    constexpr Color night=rgb(0x0b0d12);
    float center=ui.width*.5f,low=ui.height;
    bool pad=game.padMenus(),pair=game.twoPlayers;
    gradient(ui,low-290,190,opacity(night,0),opacity(night,.94f));
    ui.rect(0,low-100,ui.width,100,opacity(night,.94f));
    const Pad *held=game.controls.latest();
    const int mine=pad&&!pair&&!game.onePilot()&&held&&held->player==1;
    const char *rival=game.mode==Solo?"CPU":"Dummy";
    const char *roles[]={pair?"Player 1":mine?rival:"You",pair?"Player 2":mine?"You":rival};
    for(int slot:{0,1}) {
        float x=center+(slot?1:-1)*330;
        Widget name{x-165,low-154,330,90,slot?Menu::SecondFighter:Menu::FirstFighter};
        hud.widgets.push_back(name);
        ui.label(roles[slot],x,low-68,18,slot?red:quiet,Bold,.5f);
        ui.label(game.lineup[slot]?"STRIKER":"GRAPPLER",x,low-90,44,name.contains(hud.mouse)?rgb(0xffffff):bone,Bold,.5f);
    }
    Widget start{center-110,low-140,220,54,Menu::Accept};
    hud.widgets.push_back(start);
    ui.rect(start.left,start.top,start.width,start.height,start.contains(hud.mouse)?rgb(0xffffff):bone);
    ui.label(game.training()?"TRAIN":"FIGHT",center,start.top+38,31,ink,Bold,.5f,1);
    std::vector<Hint> legend=pair?std::vector<Hint>{{pad?"@LEFT / @RIGHT":"A / D",pad?"Your fighter":"Player 1"},{pad?"":"LEFT / RIGHT",pad?"":"Player 2"}}:
        std::vector<Hint>{{pad?"@LEFT / @RIGHT":"LEFT / RIGHT","You"},{pad?"@UP / @DOWN":"UP / DOWN",rival}};
    legend.push_back({cancelKey(game),"Back"});
    std::erase_if(legend,[](const Hint &item){return item.key.empty();});
    auto row=[&](float x,bool draw) {
        for(auto &item:legend) {
            x+=buttonLabel(ui,item.key,x,low-34,24,quiet,draw)+9;
            if(draw) ui.label(item.word,x,low-28,17,quiet,Bold);
            x+=ui.measure(item.word,17,Bold)+30;
        }
        return x-30;
    };
    row(center-row(0,false)*.5f,true);
}
