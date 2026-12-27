constexpr Color punchTint=rgb(0x5cc8e0),kickTint=rgb(0xf0c94a),coverTint=rgb(0x86d38b),grabTint=rgb(0xef6a5e),stepTint=rgb(0xc9c4d8);
constexpr const char *actionNames[]={"Move left","Move right","Move away","Move near","Guard","Crouch","Jab","Cross","Low kick","Body kick","Grab"};
constexpr Color actionTints[]={stepTint,stepTint,stepTint,stepTint,coverTint,coverTint,punchTint,punchTint,kickTint,kickTint,grabTint};
struct PadShape {
    std::vector<Point> upper,lower;
    Point stick,cross,face,other;
    float view,guide;
};
const PadShape &padShape(bool sony) {
    static const PadShape shapes[]={
        {{{-1,.98f},{-.965f,.72f},{-.9f,.44f},{-.8f,.2f},{-.68f,.07f},{-.5f,.03f},{-.3f,.05f},{-.14f,.075f},{0,.08f}},
         {{-1,.98f},{-.975f,1.13f},{-.9f,1.23f},{-.79f,1.22f},{-.68f,1.1f},{-.57f,.95f},{-.44f,.885f},{-.25f,.87f},{0,.87f}},
         {-.57f,.36f},{-.29f,.65f},{.57f,.36f},{.29f,.65f},.13f,.21f},
        {{{-1,.98f},{-.965f,.7f},{-.905f,.42f},{-.82f,.17f},{-.75f,.075f},{-.6f,.05f},{-.42f,.05f},{-.2f,.035f},{0,.03f}},
         {{-1,.98f},{-.985f,1.14f},{-.94f,1.27f},{-.85f,1.32f},{-.73f,1.31f},{-.65f,1.2f},{-.56f,1.03f},{-.47f,.89f},{-.36f,.85f},{0,.845f}},
         {-.315f,.645f},{-.61f,.38f},{.61f,.38f},{.315f,.645f},.45f,.72f}};
    return shapes[sony];
}
float along(const std::vector<Point> &path,float x) {
    x=-std::abs(x);
    for(size_t index=0;index+1<path.size();index++) if(x<=path[index+1].x) {
        const Point &from=path[index],&to=path[index+1];
        auto slope=[&](size_t at) {
            size_t low=at?at-1:0,high=std::min(at+1,path.size()-1);
            return at+1==path.size()?0.f:(path[high].y-path[low].y)/(path[high].x-path[low].x);
        };
        float span=to.x-from.x,t=(x-from.x)/span,s=1-t;
        return from.y*(1+2*t)*s*s+to.y*t*t*(3-2*t)+span*t*s*(slope(index)*s-slope(index+1)*t);
    }
    return path.back().y;
}
void drawPad(Canvas &ui,const PadShape &shape,bool sony,Point origin,float size,const Pad *live) {
    constexpr Color shell=rgb(0x1d2129),deep=rgb(0x14171d),edge=rgb(0xb9b6ae),faint=rgb(0xb9b6ae,120);
    auto at=[&](float x,float y){return Point{origin.x+x*size,origin.y+y*size};};
    auto lit=[&](const char *id){return live&&live->held[findButton(id)];};
    for(int side:{-1,1}) {
        bool trigger=lit(side<0?"Gamepad_LeftTrigger":"Gamepad_RightTrigger"),bumper=lit(side<0?"Gamepad_LeftShoulder":"Gamepad_RightShoulder");
        Point top=at(side*.6f,-.15f),low=at(side*.6f,-.02f);
        softBox(ui,top.x-.13f*size,top.y,.26f*size,.2f*size,.09f*size,trigger?bone:deep,edge);
        softBox(ui,low.x-.2f*size,low.y,.4f*size,.16f*size,.06f*size,bumper?bone:shell,edge);
    }
    constexpr int strips=96;
    Point rim[2]={at(-1,along(shape.upper,-1)),at(-1,along(shape.lower,-1))};
    for(int strip=1;strip<=strips;strip++) {
        float x=-std::cos(pi*strip/strips);
        Point next[2]={at(x,along(shape.upper,x)),at(x,along(shape.lower,x))};
        ui.quad(rim[0],next[0],next[1],rim[1],shell,deep);
        for(int half:{0,1}) {softLine(ui,rim[half],next[half],1.6f,edge);rim[half]=next[half];}
    }
    if(sony) {
        const Point pad[]={at(-.39f,.075f),at(.39f,.075f),at(.35f,.46f),at(-.35f,.46f)};
        ui.quad(pad[0],pad[1],pad[2],pad[3],deep,deep);
        for(int index=0;index<4;index++) softLine(ui,pad[index],pad[(index+1)%4],1.2f,faint);
    } else softDisc(ui,at(0,shape.guide),.085f*size,deep,faint);
    for(int side:{-1,1}) softBox(ui,at(side*shape.view,0).x-.022f*size,at(0,sony?.12f:.33f).y,.044f*size,.09f*size,.022f*size,deep,faint,1);
    std::string ways;
    for(auto way:{"Left","Right","Up","Down"}) if(lit((std::string("Gamepad_DPad_")+way).c_str())) ways+=caps(way);
    crossPad(ui,at(shape.cross.x,shape.cross.y),.155f*size,deep,edge,ways,bone);
    const Point sticks[]={shape.stick,shape.other};
    for(int side:{0,1}) {
        Point center=at(sticks[side].x,sticks[side].y);
        bool press=lit(side?"Gamepad_RightThumbstick":"Gamepad_LeftThumbstick");
        softDisc(ui,center,.155f*size,deep,edge);
        if(live&&!side) center={center.x+live->x*.05f*size,center.y-live->y*.05f*size};
        softDisc(ui,center,.105f*size,press||(live&&!side&&live->stick)?bone:shell,edge,1.2f);
    }
    struct Spot {const char *id,*name,*sony;float x,y;};
    constexpr Spot spots[]={{"Gamepad_FaceButton_Top","Y","TRIANGLE",0,-.15f},{"Gamepad_FaceButton_Right","B","CIRCLE",.15f,0},
        {"Gamepad_FaceButton_Bottom","A","CROSS",0,.15f},{"Gamepad_FaceButton_Left","X","SQUARE",-.15f,0}};
    for(auto &spot:spots) {
        Point center=at(shape.face.x+spot.x,shape.face.y+spot.y);
        if(lit(spot.id)) softDisc(ui,center,.095f*size,opacity(bone,.95f),bone);
        padIcon(ui,sony?spot.sony:spot.name,center,.155f*size);
    }
}
void controllerPanel(Canvas &ui,const Game &game,float left,float top,float wide) {
    const auto &c=game.controls;
    const auto &edit=c.edit;
    const Pad &pad=*c.seated(edit.player);
    Layout layout=game.editing();
    bool sony=pad.sony();
    const PadShape &shape=padShape(sony);
    float size=142,cx=left+wide*.5f-10,cy=top+128;
    auto live=[&](int code){return edit.testing&&pad.held[code];};
    auto callout=[&](const char *id,Point icon,Point bend,Point spot,bool textLeft) {
        int code=findButton(id),action=c.bindings.owner(layout,code);
        const Button &button=buttons[code];
        auto name=caps(sony&&button.sony?button.sony:button.name);
        bool picked=edit.mapping&&action==edit.action,lit=live(code);
        Color wire=picked||lit?bone:rgb(0xb9b6ae,150);
        softLine(ui,icon,bend,picked?2:1.2f,wire);
        softLine(ui,bend,spot,picked?2:1.2f,wire);
        ui.rect(spot.x-2.5f,spot.y-2.5f,5,5,wire);
        float half=iconWidth(name,25)*.5f+9;
        const char *word=action<0?"Not used":actionNames[action];
        float room=ui.measure(word,16,Bold)+half+20;
        if(picked||lit) ui.rect(textLeft?icon.x-room:icon.x,icon.y-15,room,30,action<0?fade(bone,.2f):fade(actionTints[action],.32f));
        padIcon(ui,name,icon,25);
        ui.label(word,icon.x+(textLeft?-half:half),icon.y+5.6f,16,action<0?ash:bone,Bold,textLeft?1.f:0.f);
    };
    auto at=[&](float x,float y){return Point{cx+x*size,cy+y*size};};
    auto shoulder=[&](const char *id,float x,float rise,float touch,bool leftSide) {
        Point spot=at(x,touch),icon={spot.x,top+rise};
        callout(id,icon,icon,spot,leftSide);
    };
    drawPad(ui,shape,sony,{cx,cy},size,edit.testing?&pad:nullptr);
    shoulder("Gamepad_LeftTrigger",-.54f,14,-.1f,true);
    shoulder("Gamepad_LeftShoulder",-.74f,54,.03f,true);
    shoulder("Gamepad_RightTrigger",.54f,14,-.1f,false);
    shoulder("Gamepad_RightShoulder",.74f,54,.03f,false);
    float column=cx+size*1.2f;
    auto face=[&](const char *id,float x,float y,float row,float turn) {
        Point spot=at(shape.face.x+x,shape.face.y+y),icon={column,top+row};
        callout(id,icon,{cx+turn*size,icon.y},spot,false);
    };
    face("Gamepad_FaceButton_Top",.07f,-.17f,122,.86f);
    face("Gamepad_FaceButton_Right",.23f,.02f,162,.95f);
    face("Gamepad_FaceButton_Bottom",.06f,.22f,300,shape.face.x+.06f);
    face("Gamepad_FaceButton_Left",-.09f,.09f,340,shape.face.x-.09f);
    Point stick=at(shape.stick.x,shape.stick.y+.12f),steps={stick.x,top+372};
    softLine(ui,stick,steps,1.2f,rgb(0xb9b6ae,150));
    ui.rect(stick.x-2.5f,stick.y-2.5f,5,5,rgb(0xb9b6ae));
    padIcon(ui,"LS",steps,25);
    ui.label("Move",steps.x-22,steps.y+5.6f,16,bone,Bold,1);
    Point cross=sony?at(shape.cross.x-.16f,shape.cross.y):at(shape.cross.x,shape.cross.y+.16f);
    Point mark=sony?Point{cx-size*1.2f,cross.y}:Point{cross.x,steps.y};
    softLine(ui,mark,cross,1.2f,rgb(0xb9b6ae,150));
    padIcon(ui,"D-PAD",mark,25);
    ui.label("Move",mark.x+(sony?-22:22),mark.y+5.6f,16,bone,Bold,sony?1.f:0.f);
    float press=0;
    for(auto id:{"Gamepad_LeftThumbstick","Gamepad_RightThumbstick"}) if(int action=c.bindings.owner(layout,findButton(id));action>=0) {
        const Button &button=buttons[findButton(id)];
        ui.label(text("Press %s   %s",sony?button.sony:button.name,actionNames[action]),cx,top+408+press,16,bone,Bold,.5f);
        press+=22;
    }
}
void keyboardPanel(Canvas &ui,const Game &game,float left,float top,float wide) {
    const auto &c=game.controls;
    const auto &edit=c.edit;
    Layout layout=game.editing();
    const float unit=wide/13.4f;
    struct Key {const char *id;float x,y,wide;};
    static const std::vector<Key> keys=[]{
        std::vector<Key> all;
        const std::vector<const char*> rows[]={{"One","Two","Three","Four","Five","Six","Seven","Eight","Nine","Zero","Hyphen","Equals"},
            {"Q","W","E","R","T","Y","U","I","O","P","LeftBracket","RightBracket"},{"A","S","D","F","G","H","J","K","L","Semicolon","Apostrophe"},
            {"Z","X","C","V","B","N","M","Comma","Period","Slash"}};
        const float starts[]={.4f,.9f,1.2f,1.7f};
        for(int row=0;row<4;row++) for(size_t index=0;index<rows[row].size();index++) all.push_back({rows[row][index],starts[row]+index,float(row),1});
        all.insert(all.end(),{{"LeftShift",0,3,1.7f},{"RightShift",11.7f,3,1.7f},{"LeftControl",0,4,1.5f},{"LeftAlt",1.5f,4,1.5f},{"SpaceBar",3,4,6},
            {"RightAlt",9,4,1.5f},{"RightControl",10.5f,4,1.6f},{"Up",2,6,1},{"Left",1,7,1},{"Down",2,7,1},{"Right",3,7,1}});
        const std::vector<const char*> pad[]={{"NumPadSeven","NumPadEight","NumPadNine","Divide"},{"NumPadFour","NumPadFive","NumPadSix","Multiply"},
            {"NumPadOne","NumPadTwo","NumPadThree","Subtract"},{"NumPadZero","Decimal","Add"}};
        for(int row=0;row<4;row++) for(size_t index=0;index<pad[row].size();index++) all.push_back({pad[row][index],8+index*1.3f,5.6f+row,1.3f});
        return all;
    }();
    Layout rival=layout==SharedLeft?SharedRight:layout==SharedRight?SharedLeft:LayoutCount;
    for(const Key &key:keys) {
        int code=findButton(key.id),action=c.bindings.owner(layout,code);
        bool theirs=rival!=LayoutCount&&c.bindings.owner(rival,code)>=0;
        bool lit=edit.testing&&c.keyboard[code],picked=edit.mapping&&action>=0&&action==edit.action;
        float x=left+key.x*unit,y=top+key.y*unit,span=key.wide*unit-4,high=unit-4;
        Color fill=lit?bone:action>=0?actionTints[action]:rgb(0x1d2129),word=lit||action>=0?ink:theirs?rgb(0x5f6169):rgb(0xb9b6ae);
        softBox(ui,x,y,span,high,5,theirs?rgb(0x101216):fill,picked?bone:theirs?rgb(0x3a3d45):rgb(0x5b5f69),picked?3:1.1f);
        std::string name=buttons[code].name;
        if(name.starts_with("Num ")) name=name.substr(4);
        if(name.starts_with("L ")||name.starts_with("R ")) name=name.substr(2);
        bool arrow=code>=findButton("Left")&&code<=findButton("Down");
        if(arrow) {
            Point center={x+span*.5f,y+high*.5f};
            float turn=name=="Up"?0:name=="Right"?pi*.5f:name=="Down"?pi:-pi*.5f;
            auto spin=[&](float a,float b){return Point{center.x+a*std::cos(turn)-b*std::sin(turn),center.y+a*std::sin(turn)+b*std::cos(turn)};};
            Point tip=spin(0,-7);
            ui.quad(tip,spin(6,4),spin(-6,4),spin(-6,4),word,word);
        } else {
            float size=name.size()>2?13:17;
            ui.label(name,x+span*.5f,y+high*.5f+size*.36f,size,word,Bold,.5f);
        }
    }
    ui.label("Arrow keys",left+unit*2.5f,top+unit*8+22,14,quiet,Normal,.5f);
    ui.label("Number pad",left+unit*10.55f,top+unit*9.6f+20,14,quiet,Normal,.5f);
}
void setup(Canvas &ui,const Game &game,Hud &hud) {
    constexpr float leftWide=316,middleWide=312,gapWide=26;
    const auto &c=game.controls;
    const auto &edit=c.edit;
    Layout layout=game.editing();
    bool pad=isPad(layout),padInput=game.padMenus();
    const Pad *seat=c.seated(edit.player);
    float left=ui.width*.5f-592,right=left+1184,top=ui.height*.5f-360;
    ui.rect(0,0,ui.width,ui.height,rgb(0x0b0d12));
    gradient(ui,0,ui.height,rgb(0x1b2130,210),rgb(0x0b0d12,0));
    ui.label("Controls",left,top+50,32,bone,Bold);
    float bar=top+68;
    ui.rect(0,bar,ui.width,42,rgb(0x07080b,220));
    ui.rect(0,bar,ui.width,1,hair);ui.rect(0,bar+41,ui.width,1,hair);
    auto held=c.latest();
    bool sony=held&&held->sony();
    buttonLabel(ui,padInput?sony?"@L1":"@LB":"Q",left,bar+21,26,bone,true);
    float last=buttonLabel(ui,padInput?sony?"@R1":"@RB":"E",0,0,26,bone,false);
    buttonLabel(ui,padInput?sony?"@R1":"@RB":"E",right-last,bar+21,26,bone,true);
    for(int player:{0,1}) {
        Widget tab{ui.width*.5f-260+player*260,bar,260,42,Menu::SetupTab,player};
        hud.widgets.push_back(tab);
        bool open=edit.player==player;
        float x=tab.left+130;
        if(open) {
            ui.quad({tab.left,bar+1},{tab.left+260,bar+1},{tab.left+260,bar+41},{tab.left,bar+41},opacity(red,.1f),opacity(red,.5f));
            ui.rect(tab.left+30,bar+39,200,3,red);
        }
        ui.label(player?"Player 2":"Player 1",x,bar+28,20,open?bone:tab.contains(hud.mouse)?bone:quiet,Bold,.5f);
    }
    float body=top+172;
    ui.label(text("P%d Control Settings",edit.player+1),left,body-20,22,bone,Bold);
    auto source=[&](int player){return c.seated(player)?std::string(brandNames[int(c.seated(player)->brand)]):std::string("Keyboard");};
    std::string device=source(edit.player);
    if(seat) {
        int same=0,number=0;
        for(auto &other:c.pads) if(other.device>=0&&other.brand==seat->brand) {same++;if(&other==seat) number=same;}
        if(same>1) device+=text(" %d",number);
    }
    const std::string names[]={"Device","Keyboard Layout","Edit Control Mapping","Restore Default Mapping","Test Settings",edit.player?"Copy to Player 1":"Copy to Player 2"};
    float y=body;
    for(int setting=0;setting<Controls::SettingCount;setting++) {
        if(!game.offers(setting)) continue;
        Widget item{left,y,leftWide,44,Menu::SetupRow,setting*2};
        bool valued=setting<Controls::Mapping,picked=edit.setting==setting,bright=picked&&!edit.mapping,hover=item.contains(hud.mouse);
        if(valued) hud.widgets.push_back({left+130,y,50,44,Menu::SetupRow,setting*2+1});
        hud.widgets.push_back(item);
        ui.rect(left,y,leftWide,44,bright?bone:picked||hover?rgb(0x343a48):rgb(0x171a21));
        frame(ui,left,y,leftWide,44,bright?bone:rgb(0x4a4f5c));
        if(picked) ui.rect(left,y,5,44,red);
        Color word=bright?ink:bone;
        if(!valued) ui.label(names[setting],left+18,y+28.5f,19,word,Bold);
        else {
            ui.label(names[setting],left+18,y+28,setting?14.5f:19,word,Bold);
            float middle=left+224;
            auto value=setting==Controls::Device?device:std::string(edit.split?"2 Players":"1 Player");
            fitted(ui,value,middle,y+28.5f,19,118,word,.5f);
            for(int side:{-1,1}) {
                float x=middle+side*74;
                softLine(ui,{x,y+16},{x+side*6,y+22},2,word);softLine(ui,{x+side*6,y+22},{x,y+28},2,word);
            }
        }
        y+=52;
    }
    y+=14;
    if(c.plugged()) for(int index=0;index<Controls::padCount;index++) {
        const Pad &found=c.pads[index];
        if(found.device<0) continue;
        softDisc(ui,{left+8,y+5},4,rgb(0x7fd06b),0);
        ui.label(text("%s connected, %s",brandNames[int(found.brand)],found.player<0?"not in use":found.player?"Player 2":"Player 1"),left+20,y+10,15,quiet);
        y+=24;
    } else {
        ui.label("No controller connected.",left,y+10,15,quiet);
        ui.label("Plug one in and it shows up here.",left,y+32,15,quiet);
    }
    float list=left+leftWide+gapWide;
    ui.rect(list-gapWide*.5f,body-8,1,464,hair);
    int first=pad?stepCount-1:0;
    float step=pad?48:41.2f,high=step-6;
    for(int action=first;action<actionCount;action++) {
        float row=body+(action-first)*step;
        bool steps=pad&&action<stepCount;
        Widget item{list,row,middleWide,high,Menu::Bind,action};
        if(!steps) hud.widgets.push_back(item);
        bool picked=edit.mapping&&edit.action==action&&!steps,waiting=picked&&edit.listening;
        uint16_t down=edit.testing?pad&&seat?uint16_t(c.bindings.read(layout,seat->held)|seat->stick):c.bindings.read(layout,c.keyboard):0;
        bool lit=steps?down&directions:down>>action&1;
        ui.rect(list,row,middleWide,high,waiting?rgb(0xf7bf73):picked||lit?bone:!steps&&item.contains(hud.mouse)?rgb(0x343a48):rgb(0x171a21));
        frame(ui,list,row,middleWide,high,picked||lit?bone:rgb(0x3b3f4a));
        Color word=picked||lit?ink:bone;
        softDisc(ui,{list+20,row+high*.5f},7,actionTints[action],picked||lit?ink:0,1.2f);
        ui.label(steps?"Move":actionNames[action],list+40,row+high*.5f+6.6f,19,word,Bold);
        if(waiting) {
            ui.label(pad?"Press a button":"Press a key",list+middleWide-14,row+high*.5f+6,17,ink,Bold,1);
            continue;
        }
        auto keys=steps?std::string("@LS / @D-PAD"):caps(c.bindings.names(layout,Command(1<<action),seat&&seat->sony()));
        if(!pad) if(size_t cut=keys.find(" / ");cut!=keys.npos) {
            auto spare=keys.substr(cut+3);
            float room=buttonLabel(ui,spare,0,0,25,bone,false);
            buttonLabel(ui,spare,list+middleWide-14-room,row+high*.5f,25,bone,true);
            keys=keys.substr(0,cut);
            float next=buttonLabel(ui,keys,0,0,25,bone,false);
            buttonLabel(ui,keys,list+middleWide-20-room-next,row+high*.5f,25,bone,true);
            continue;
        }
        float room=buttonLabel(ui,keys,0,0,pad?28:25,bone,false);
        buttonLabel(ui,keys,list+middleWide-14-room,row+high*.5f,pad?28:25,bone,true);
    }
    float view=list+middleWide+gapWide+6;
    if(pad) controllerPanel(ui,game,view,body,right-view);
    else keyboardPanel(ui,game,view,body+6,right-view);
    float foot=top+644;
    ui.rect(0,foot-10,ui.width,1,hair);
    constexpr const char *help[]={"Choose what this player uses. Controllers are found on their own.","1 Player uses the whole keyboard, online too. 2 Players splits it between two people.",
        "Pick an action, then press the button you want.","Put this player's buttons back to how they started.","Press anything to see what it does.","Give the other player the same controller buttons."};
    const char *stop=!padInput?"Esc":sony?"Options":"Menu";
    std::string line=!edit.notice.empty()?edit.notice:edit.testing?text("Press anything to see what it does. %s ends the test.",stop):
        edit.listening?text("Press the new %s for %s. %s cancels.",pad?"button":"key",actionNames[edit.action],stop):
        edit.mapping?"If the button is already used, the two actions swap.":help[edit.setting];
    ui.label(line,left,foot+16,18,edit.notice.empty()&&!edit.listening&&!edit.testing?bone:rgb(0xf7bf73),Bold);
    if(edit.testing||edit.listening) return;
    auto legend=[&](float x,const std::string &key,const char *word) {
        x+=buttonLabel(ui,key,x,foot+44,24,bone,true)+9;
        ui.label(word,x,foot+50,17,bone,Bold);
        return x+ui.measure(word,17,Bold)+28;
    };
    float x=legend(left,padInput?"@D-PAD":"ARROWS","Move");
    x=legend(x,confirmKey(game),edit.mapping?"Change":"Select");
    legend(x,cancelKey(game),edit.mapping?"Settings":"Back");
}
