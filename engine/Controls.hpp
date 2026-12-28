#pragma once
#include "Fight.hpp"
#include <algorithm>
#include <bit>
#include <bitset>
#include <sstream>
#include <string>
#include <string_view>

namespace fl {
enum Layout : uint8_t { Single, SharedLeft, SharedRight, FirstPad, SecondPad, LayoutCount };
constexpr const char *layoutIds[]={"solo","left","right","pad1","pad2"};
constexpr const char *actionIds[]={"left","right","far","near","guard","crouch","jab","cross","low","kick","throw"};
constexpr int actionCount=11,stepCount=4;

struct Button {const char *id,*name,*sony=nullptr;};
constexpr Button buttons[]={
    {"",""},
    {"A","A"},{"B","B"},{"C","C"},{"D","D"},{"E","E"},{"F","F"},{"G","G"},{"H","H"},{"I","I"},{"J","J"},{"K","K"},{"L","L"},{"M","M"},
    {"N","N"},{"O","O"},{"P","P"},{"Q","Q"},{"R","R"},{"S","S"},{"T","T"},{"U","U"},{"V","V"},{"W","W"},{"X","X"},{"Y","Y"},{"Z","Z"},
    {"Zero","0"},{"One","1"},{"Two","2"},{"Three","3"},{"Four","4"},{"Five","5"},{"Six","6"},{"Seven","7"},{"Eight","8"},{"Nine","9"},
    {"Left","Left"},{"Right","Right"},{"Up","Up"},{"Down","Down"},{"SpaceBar","Space"},
    {"LeftShift","L Shift"},{"RightShift","R Shift"},{"LeftControl","L Ctrl"},{"RightControl","R Ctrl"},{"LeftAlt","L Alt"},{"RightAlt","R Alt"},
    {"Semicolon",";"},{"Apostrophe","'"},{"Comma",","},{"Period","."},{"Slash","/"},{"LeftBracket","["},{"RightBracket","]"},{"Hyphen","-"},{"Equals","="},
    {"NumPadZero","Num 0"},{"NumPadOne","Num 1"},{"NumPadTwo","Num 2"},{"NumPadThree","Num 3"},{"NumPadFour","Num 4"},
    {"NumPadFive","Num 5"},{"NumPadSix","Num 6"},{"NumPadSeven","Num 7"},{"NumPadEight","Num 8"},{"NumPadNine","Num 9"},
    {"Add","Num +"},{"Subtract","Num -"},{"Multiply","Num *"},{"Divide","Num /"},{"Decimal","Num ."},
    {"Gamepad_DPad_Left","Left"},{"Gamepad_DPad_Right","Right"},{"Gamepad_DPad_Up","Up"},{"Gamepad_DPad_Down","Down"},
    {"Gamepad_FaceButton_Left","X","Square"},{"Gamepad_FaceButton_Top","Y","Triangle"},{"Gamepad_FaceButton_Bottom","A","Cross"},{"Gamepad_FaceButton_Right","B","Circle"},
    {"Gamepad_LeftShoulder","LB","L1"},{"Gamepad_RightShoulder","RB","R1"},{"Gamepad_LeftTrigger","LT","L2"},{"Gamepad_RightTrigger","RT","R2"},
    {"Gamepad_LeftThumbstick","LS","L3"},{"Gamepad_RightThumbstick","RS","R3"}
};
constexpr int buttonCount=int(std::size(buttons));
using HeldKeys=std::bitset<buttonCount>;
constexpr int findButton(std::string_view id) {
    for(int code=1;code<buttonCount;code++) if(id==buttons[code].id) return code;
    return 0;
}
constexpr int firstPadButton=findButton("Gamepad_DPad_Left"),firstPadAction=findButton("Gamepad_FaceButton_Left");
static_assert(firstPadButton&&firstPadAction==firstPadButton+stepCount&&buttonCount<256);
constexpr bool isPad(Layout layout) {return layout>=FirstPad;}
constexpr int actionIndex(Command action) {return std::countr_zero(unsigned(action));}

enum class Assigned { Done, Reserved, Taken };
struct Bindings {
    using Keys=std::array<uint8_t,2>;
    using Table=std::array<Keys,actionCount>;
    std::array<Table,LayoutCount> tables=defaults();

    static constexpr std::array<Table,LayoutCount> defaults() {
        constexpr std::array<const char*,2> ids[LayoutCount][actionCount]={
            {{"A"},{"D"},{"W"},{"S"},{"SpaceBar"},{"LeftShift"},{"U"},{"I"},{"J"},{"K"},{"Y"}},
            {{"A"},{"D"},{"W"},{"S"},{"SpaceBar"},{"LeftShift"},{"F"},{"G"},{"V"},{"B"},{"R"}},
            {{"Left"},{"Right"},{"Up"},{"Down"},{"L"},{"RightShift","Semicolon"},{"J"},{"K"},{"N"},{"M"},{"U"}}
        };
        constexpr std::array<const char*,2> pad[actionCount]={
            {"Gamepad_DPad_Left"},{"Gamepad_DPad_Right"},{"Gamepad_DPad_Up"},{"Gamepad_DPad_Down"},
            {"Gamepad_RightTrigger","Gamepad_RightShoulder"},{"Gamepad_LeftTrigger"},{"Gamepad_FaceButton_Left"},{"Gamepad_FaceButton_Top"},
            {"Gamepad_FaceButton_Bottom"},{"Gamepad_FaceButton_Right"},{"Gamepad_LeftShoulder"}
        };
        std::array<Table,LayoutCount> result{};
        for(int layout=0;layout<LayoutCount;layout++) for(int action=0;action<actionCount;action++) for(int spare:{0,1})
            if(auto id=(isPad(Layout(layout))?pad[action]:ids[layout][action])[spare]) result[layout][action][spare]=uint8_t(findButton(id));
        return result;
    }
    bool operator==(const Bindings&) const=default;

    int owner(Layout layout,int code) const {
        for(int action=0;action<actionCount;action++) for(int key:tables[layout][action]) if(code&&key==code) return action;
        return -1;
    }
    uint16_t read(Layout layout,const HeldKeys &held) const {
        uint16_t keys=0;
        for(int action=0;action<actionCount;action++) for(int code:tables[layout][action]) if(code&&held[code]) keys|=1<<action;
        return keys;
    }
    std::string name(Layout layout,Command action,bool sony=false,int spare=0) const {
        const Button &button=buttons[tables[layout][actionIndex(action)][spare]];
        return isPad(layout)?std::string("@")+(sony&&button.sony?button.sony:button.name):button.name;
    }
    std::string names(Layout layout,Command action,bool sony=false) const {
        auto label=name(layout,action,sony);
        return tables[layout][actionIndex(action)][1]?label+" / "+name(layout,action,sony,1):label;
    }
    std::string steps(Layout layout) const {
        if(isPad(layout)) return "Stick / D-pad";
        std::string keys;
        for(Command way:{Far,Left,Near,Right}) keys+=(keys.empty()?"":" ")+name(layout,way);
        return keys=="W A S D"?"WASD":keys=="Up Left Down Right"?"Arrows":keys;
    }
    Assigned assign(Layout layout,int action,int code) {
        if(!code||isPad(layout)!=(code>=firstPadButton)||(isPad(layout)&&(action<stepCount||code<firstPadAction))) return Assigned::Reserved;
        if(!isPad(layout)&&layout!=Single&&owner(layout==SharedLeft?SharedRight:SharedLeft,code)>=0) return Assigned::Taken;
        Table &table=tables[layout];
        int prior=owner(layout,code);
        if(prior>=0&&prior!=action) {
            Keys &other=table[prior];
            if(other[1]) other={uint8_t(other[0]==code?other[1]:other[0]),0};
            else other=table[action];
        }
        table[action]={uint8_t(code),0};
        return Assigned::Done;
    }
    void restore(Layout layout) {
        auto original=defaults();
        tables[layout]=original[layout];
        if(layout!=SharedLeft&&layout!=SharedRight) return;
        Layout other=layout==SharedLeft?SharedRight:SharedLeft;
        for(auto &keys:tables[layout]) for(int code:keys) if(owner(other,code)>=0) {tables[other]=original[other];return;}
    }
    std::string save() const {
        std::string text;
        for(int layout=0;layout<LayoutCount;layout++) for(int action=0;action<actionCount;action++) {
            text+=std::string(layoutIds[layout])+' '+actionIds[action];
            for(int code:tables[layout][action]) if(code) text+=std::string(" ")+buttons[code].id;
            text+='\n';
        }
        return text;
    }
    bool load(const std::string &text) {
        Bindings next;
        for(auto &table:next.tables) table={};
        std::istringstream lines(text);
        for(std::string line;std::getline(lines,line);) {
            std::istringstream words(line);
            std::string layout,action,id;
            if(!(words>>layout>>action)) continue;
            auto table=std::find(std::begin(layoutIds),std::end(layoutIds),layout);
            auto row=std::find(std::begin(actionIds),std::end(actionIds),action);
            if(table==std::end(layoutIds)||row==std::end(actionIds)) return false;
            Keys &keys=next.tables[table-layoutIds][row-actionIds];
            for(int spare=0;words>>id;spare++) {
                int code=findButton(id);
                if(spare>1||!code) return false;
                keys[spare]=uint8_t(code);
            }
        }
        if(!next.valid()) return false;
        *this=next;
        return true;
    }
    bool valid() const {
        auto original=defaults();
        for(int layout=0;layout<LayoutCount;layout++) {
            HeldKeys used;
            for(int action=0;action<actionCount;action++) {
                const Keys &keys=tables[layout][action];
                if(!keys[0]||(isPad(Layout(layout))&&action<stepCount&&keys!=original[layout][action])) return false;
                for(int code:keys) if(code) {
                    bool misplaced=isPad(Layout(layout))?action>=stepCount&&code<firstPadAction:code>=firstPadButton;
                    if(misplaced||used[code]||(layout==SharedRight&&owner(SharedLeft,code)>=0)) return false;
                    used.set(code);
                }
            }
        }
        return true;
    }
};

enum class Brand : uint8_t { Plain, Xbox, DualShock, DualSense };
constexpr const char *brandNames[]={"Controller","Xbox","DualShock 4","DualSense"};
struct Pad {
    int device=-1,player=-1;
    Brand brand=Brand::Plain;
    bool used=false,pushed=false;
    HeldKeys held;
    uint16_t stick=0;
    float x=0,y=0;
    bool sony() const {return brand>=Brand::DualShock;}
    void let() {held.reset();stick=0;x=y=0;}
    uint16_t push() {
        const bool before=pushed;
        pushed=stickCommand(x,y,pushed);
        return before||!pushed?0:std::abs(x)>std::abs(y)?(x<0?Left:Right):(y<0?Near:Far);
    }
};
struct Controls {
    static constexpr int padCount=4;
    enum Setting { Device, Split, Mapping, Restore, Test, Copy, SettingCount };
    Bindings bindings;
    HeldKeys keyboard;
    std::array<Pad,padCount> pads{};
    bool keysOnly[2]{},typed[2]{true,true},typing=true;
    int recent=-1;
    struct Editor {
        int player=0,setting=Device,action=actionIndex(Jab);
        bool split=false,mapping=false,listening=false,testing=false;
        std::string notice;
    } edit;

    bool plugged(int player) const {return seated(player)!=nullptr;}
    int plugged() const {
        return int(std::count_if(pads.begin(),pads.end(),[](const Pad &pad){return pad.device>=0;}));
    }
    const Pad *seated(int player) const {
        for(auto &pad:pads) if(pad.device>=0&&pad.player==player) return &pad;
        return nullptr;
    }
    const Pad *latest() const {
        for(auto &pad:pads) if(pad.device>=0&&pad.device==recent) return &pad;
        for(int player:{0,1,-1}) if(auto pad=seated(player)) return pad;
        return nullptr;
    }
    Pad *find(int device) {
        for(auto &pad:pads) if(device>=0&&pad.device==device) return &pad;
        return nullptr;
    }
    int vacancy() const {
        for(int player:{0,1}) if(!plugged(player)&&!keysOnly[player]) return player;
        return -1;
    }
    Pad *claim(int device,Brand brand=Brand::Plain) {
        if(Pad *known=find(device)) {known->brand=brand;return known;}
        for(auto &pad:pads) if(pad.device<0) {
            int player=vacancy();
            pad={};pad.device=device;pad.player=player;pad.brand=brand;
            if(player>=0) typed[player]=typing=false;
            return &pad;
        }
        return nullptr;
    }
    void touch(Pad &pad) {
        if(!pad.used) for(int player:{0,1}) {
            if(pad.player==player) break;
            auto holder=seated(player);
            if(holder?holder->used:keysOnly[player]) continue;
            seat(pad,player);break;
        }
        pad.used=true;
        recent=pad.device;
        typing=false;
        if(pad.player>=0) typed[pad.player]=false;
    }
    void type(int player) {typing=typed[player]=true;}
    bool unplug(int device) {
        Pad *gone=find(device);
        if(!gone) return false;
        if(gone->player>=0) typed[gone->player]=true;
        *gone={};
        for(auto &pad:pads) if(pad.player<0) pad.used=false;
        typing=!plugged();
        return true;
    }
    void seat(Pad &mover,int player) {
        for(auto &pad:pads) if(&pad!=&mover&&pad.device>=0&&pad.player==player) pad.player=mover.player;
        mover.player=player;
    }
    void choose(int player,int step) {
        int current=-1;
        for(int index=0;index<padCount;index++) if(pads[index].device>=0&&pads[index].player==player) current=index;
        do current=(current+1+step+padCount+1)%(padCount+1)-1; while(current>=0&&pads[current].device<0);
        if(current<0) {for(auto &pad:pads) if(pad.player==player) pad.player=-1;}
        else seat(pads[current],player);
        for(auto &pad:pads) if(pad.device>=0) pad.used=true;
        keysOnly[player]=current<0;
        keysOnly[0]|=player&&!plugged(0);
        for(int slot:{0,1}) typed[slot]=!plugged(slot);
    }
    void swapPads() {
        for(auto &pad:pads) if(pad.player>=0) pad.player^=1;
        std::swap(keysOnly[0],keysOnly[1]);
        std::swap(typed[0],typed[1]);
    }
    void let() {
        keyboard.reset();
        for(auto &pad:pads) pad.let();
    }
    uint16_t menu(const Pad &pad) const {
        static const Bindings fixed;
        return uint16_t(fixed.read(FirstPad,pad.held)|pad.stick);
    }
    uint16_t read(int player,Layout keys,bool anyPad) const {
        uint16_t digital=keys<LayoutCount?bindings.read(keys,keyboard):0,sticks=0;
        for(auto &pad:pads) if(pad.device>=0&&(anyPad||pad.player==player)) {
            digital|=bindings.read(anyPad||!player?FirstPad:SecondPad,pad.held);
            sticks|=pad.stick;
        }
        return uint16_t(digital|((digital&directions)?sticks&directions:sticks));
    }
};
}
