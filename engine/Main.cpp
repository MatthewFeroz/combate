#include "Render.hpp"
#include "Hud.hpp"
#include "Platform.hpp"
#include "sokol_app.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include <chrono>

namespace {
using namespace fl;
using Clock=std::chrono::steady_clock;
Game game;
Renderer renderer;
Hud hud;
Clock::time_point previous;
double accumulator=0;
float elapsed=0;
uint16_t keyboard[2]{},pressed[2]{},controllers[2]{};
int previousPad[2]{},consumed[2]{};
bool active=true,rearm=false;
bool dragging=false,panning=false;
bool touchMode=false,pausedDrawn=false;

void init() {
    platformInit();
    renderer.setup(sglue_environment());
    game.boot(renderer.rigs);
#ifdef __EMSCRIPTEN__
    touchMode=initTouch();
    if(touchMode) game.command(Menu::Pause);
#endif
    audioStart();
    previous=Clock::now();
}
void tick(bool step=false) {
    uint32_t resets=game.resets;
#ifdef __EMSCRIPTEN__
    if(touchMode) pressed[0]|=touchInput();
#endif
    game.tick(keyboard[0]|pressed[0]|controllers[0],keyboard[1]|pressed[1]|controllers[1],step);
    if(resets!=game.resets) renderer.distance=0;
    if(!game.muted) audioPlay(game.cue);
    game.cue={};
    pressed[0]=pressed[1]=0;
}
void dispatch(Menu command,int ticksBack=1) {
    if(command==Menu::None) return;
    pausedDrawn=false;
    if(command==Menu::Step) {
        if(game.training()) tick(true);
        return;
    }
    Panel prior=game.panel;
    uint32_t resets=game.resets;
    int available=game.available;
    game.command(command,ticksBack);
    bool rewound=command==Menu::Previous&&game.available<available;
    if(game.panel!=prior||game.resets!=resets||command==Menu::PadSide||rewound) {
        pressed[0]=pressed[1]=0;accumulator=0;
        for(int index:{0,1}) {
            keyboard[index]&=~attacks;
            consumed[index]|=previousPad[index]&attacks;
            controllers[index]=0;
        }
    }
    if(game.resets!=resets||rewound) renderer.distance=0;
}
void pollPads() {
    int pads[2]{};
    readPads(pads);
    Menu navigation=Menu::None;
    bool menu=game.panel==Pause||game.panel==Help||game.panel==Inspect;
    for(int index:{0,1}) {
        int player=index^int(game.padSwap),keys=pads[index];
        if(rearm) {previousPad[index]=keys;consumed[index]=keys&attacks;}
        int edge=keys&~previousPad[index];
        bool human=game.mode==Versus||(game.mode==Solo&&player==0);
        bool lost=!keys&&previousPad[index]&&human&&game.panel==Play&&game.fight.winner<0;
        previousPad[index]=keys;
        game.pad[player]=keys&PadPresent;
        consumed[index]&=keys;
        if(menu||game.complete()) consumed[index]|=keys&attacks;
        controllers[player]=keys&~consumed[index]&(PadStart-1);
        if(!menu&&!game.complete()) {
            pressed[player]|=edge&(PadStart-1);
            if(edge&attacks) pressed[player]|=controllers[player];
        }
        if(lost||edge&PadStart) navigation=Menu::Pause;
        else if(navigation==Menu::None) {
            if(edge&PadSelect) navigation=Menu::Reset;
            else if(!menu&&player==0&&game.study!=Idle&&(edge&attacks)&&!game.followUp(edge)) navigation=studyCommands[readMove(edge,keys,true)];
            else if((menu||game.complete())&&(edge&Low)) navigation=Menu::Accept;
            else if(menu&&edge&Kick) navigation=Menu::Cancel;
            else if(menu&&edge&Far) navigation=Menu::Up;
            else if(menu&&edge&Near) navigation=Menu::Down;
        }
    }
    rearm=false;
    dispatch(navigation);
}
void frame() {
    auto now=Clock::now();
    double dt=std::clamp(std::chrono::duration<double>(now-previous).count(),0.,.15);
    previous=now;
#ifdef __EMSCRIPTEN__
    if(touchMode&&touchPortrait()) {
        pausedDrawn=false;
        if(game.panel==Play) dispatch(Menu::Pause);
        for(int index:{0,1}) keyboard[index]=controllers[index]=pressed[index]=0;
        rearm=true;
        return;
    }
#endif
    if(active) pollPads();
#ifdef __EMSCRIPTEN__
    if(active&&touchMode) dispatch(touchMenu(game));
#endif
    if(active&&game.panel==Play) {
        accumulator+=dt*ticksPerSecond*(game.slow?.25:1.);
        while(accumulator>=1.&&game.panel==Play) {accumulator-=1.;tick();}
        if(game.panel!=Play) accumulator=0;
        elapsed+=float(dt);
    }
    int width=sapp_width(),height=sapp_height();
    if(width<=0||height<=0) return;
    bool frozen=touchMode&&(game.panel!=Play||!active);
    if(frozen&&pausedDrawn) return;
    renderer.prepare(game.fight,elapsed,float(dt),game.panel==Play?game.shake:0,width/float(height),game.view);
    if(touchMode) {
        float zoom=1+.68f*(1-ramp(1.f,1.78f,width/float(height)))*(1-ramp(1.7f,3.6f,game.fight.separation()));
        renderer.lens.zoomX*=zoom;
        renderer.lens.zoomY*=zoom;
    } else hud.layout(renderer,game);
    sg_pass display{};display.swapchain=sglue_swapchain();
    renderer.draw(game.fight,elapsed,display,width,height);
    pausedDrawn=frozen;
#ifdef __EMSCRIPTEN__
    if(touchMode&&!frozen) touchPresented();
#endif
}
Menu shortcut(sapp_keycode key) {
    if(game.panel==Inspect) {
        switch(key) {
            case SAPP_KEYCODE_TAB: return Menu::Player;
            case SAPP_KEYCODE_F: return Menu::Add;
            case SAPP_KEYCODE_G: return Menu::Break;
            case SAPP_KEYCODE_R: return Menu::Surge;
            case SAPP_KEYCODE_LEFT:return Menu::Left;
            case SAPP_KEYCODE_RIGHT:return Menu::Right;
            default:break;
        }
    }
    switch(key) {
        case SAPP_KEYCODE_1:return Menu::Training;
        case SAPP_KEYCODE_2:return Menu::Local;
        case SAPP_KEYCODE_3:return Menu::Cpu;
        case SAPP_KEYCODE_4:return Menu::Orbit;
        case SAPP_KEYCODE_5:return Menu::Clay;
        case SAPP_KEYCODE_6:return Menu::Catch;
        case SAPP_KEYCODE_7:return Menu::Study;
        case SAPP_KEYCODE_8:return Menu::Meter;
        case SAPP_KEYCODE_EQUAL:return Menu::ZoomIn;
        case SAPP_KEYCODE_MINUS:return Menu::ZoomOut;
        case SAPP_KEYCODE_H:case SAPP_KEYCODE_SLASH:return Menu::Controls;
        case SAPP_KEYCODE_ESCAPE:return Menu::Pause;
        case SAPP_KEYCODE_ENTER:return Menu::Accept;
        case SAPP_KEYCODE_UP:return Menu::Up;
        case SAPP_KEYCODE_DOWN:return Menu::Down;
        case SAPP_KEYCODE_T:return Menu::Reset;
        case SAPP_KEYCODE_Q:return Menu::Swap;
        case SAPP_KEYCODE_Y:return Menu::Dummy;
        case SAPP_KEYCODE_I:return Menu::Body;
        case SAPP_KEYCODE_C:return Menu::Record;
        case SAPP_KEYCODE_X:return Menu::Slow;
        case SAPP_KEYCODE_PERIOD:return Menu::Step;
        case SAPP_KEYCODE_COMMA:return Menu::Previous;
        case SAPP_KEYCODE_E:return Menu::Volumes;
        case SAPP_KEYCODE_P:return Menu::PadSide;
        case SAPP_KEYCODE_Z:return Menu::Hud;
        case SAPP_KEYCODE_O:return Menu::Mute;
        case SAPP_KEYCODE_LEFT_BRACKET:return Menu::Closer;
        case SAPP_KEYCODE_RIGHT_BRACKET:return Menu::Farther;
        default:return Menu::None;
    }
}
void keyEvent(sapp_keycode key,bool down) {
#ifdef __EMSCRIPTEN__
    if(touchMode&&touchPortrait()) return;
#endif
    if(key==SAPP_KEYCODE_SEMICOLON) key=SAPP_KEYCODE_RIGHT_SHIFT;
    constexpr sapp_keycode bindings[2][11]={
        {SAPP_KEYCODE_A,SAPP_KEYCODE_D,SAPP_KEYCODE_W,SAPP_KEYCODE_S,SAPP_KEYCODE_SPACE,SAPP_KEYCODE_LEFT_SHIFT,SAPP_KEYCODE_F,SAPP_KEYCODE_G,SAPP_KEYCODE_V,SAPP_KEYCODE_B,SAPP_KEYCODE_R},
        {SAPP_KEYCODE_LEFT,SAPP_KEYCODE_RIGHT,SAPP_KEYCODE_UP,SAPP_KEYCODE_DOWN,SAPP_KEYCODE_L,SAPP_KEYCODE_RIGHT_SHIFT,SAPP_KEYCODE_J,SAPP_KEYCODE_K,SAPP_KEYCODE_N,SAPP_KEYCODE_M,SAPP_KEYCODE_U}
    };
    bool playing=game.panel==Play||game.panel==Stepping;
    for(int player:{0,1}) for(int bit=0;bit<11;bit++) if(key==bindings[player][bit]) {
        uint16_t value=1<<bit;
        if(!down) keyboard[player]&=~value;
        else if(playing&&player==0&&game.study!=Idle&&(value&attacks)&&!game.followUp(value)) {
            dispatch(studyCommands[readMove(value,keyboard[0],true)]);
            return;
        } else if(playing) {
            keyboard[player]|=value;
            pressed[player]|=value&attacks?keyboard[player]:value;
        } else if(game.panel==Pause&&!(value&attacks)) keyboard[player]|=value;
    }
    if(down) {
        Menu command=shortcut(key);
        if(playing&&(command==Menu::Up||command==Menu::Down)) return;
        dispatch(command);
    }
}
void event(const sapp_event *input) {
    if(input->type==SAPP_EVENTTYPE_RESIZED||input->type==SAPP_EVENTTYPE_FOCUSED||input->type==SAPP_EVENTTYPE_RESUMED||input->type==SAPP_EVENTTYPE_RESTORED) pausedDrawn=false;
    switch(input->type) {
        case SAPP_EVENTTYPE_KEY_DOWN:
        case SAPP_EVENTTYPE_KEY_UP:
            if((!input->key_repeat||input->key_code==SAPP_KEYCODE_COMMA||input->key_code==SAPP_KEYCODE_PERIOD) && (input->type==SAPP_EVENTTYPE_KEY_UP || !(input->modifiers&(SAPP_MODIFIER_CTRL|SAPP_MODIFIER_SUPER))))
                keyEvent(input->key_code,input->type==SAPP_EVENTTYPE_KEY_DOWN);
            break;
        case SAPP_EVENTTYPE_MOUSE_SCROLL:
            if(game.training()&&game.view.focus) game.view.zoom(input->scroll_y*.086f);
            break;
        case SAPP_EVENTTYPE_MOUSE_UP:
        case SAPP_EVENTTYPE_MOUSE_LEAVE:
            dragging=panning=false;break;
        case SAPP_EVENTTYPE_MOUSE_MOVE:
        case SAPP_EVENTTYPE_MOUSE_DOWN:
        case SAPP_EVENTTYPE_TOUCHES_BEGAN: {
            bool touch=input->type==SAPP_EVENTTYPE_TOUCHES_BEGAN;
            hud.mouse={(touch?input->touches[0].pos_x:input->mouse_x)*renderer.ui.width/sapp_width(),(touch?input->touches[0].pos_y:input->mouse_y)*renderer.ui.height/sapp_height()};
            Widget item=hud.pick(hud.mouse);
            bool orbit=game.view.focus&&(game.panel==Play||game.panel==Stepping||game.panel==Pause);
            if(orbit&&input->type==SAPP_EVENTTYPE_MOUSE_DOWN&&item.action==Menu::None) {
                dragging=input->mouse_button==SAPP_MOUSEBUTTON_LEFT;
                panning=input->mouse_button==SAPP_MOUSEBUTTON_RIGHT;
            }
            if(orbit&&input->type==SAPP_EVENTTYPE_MOUSE_MOVE) {
                float dx=input->mouse_dx/sapp_height(),dy=input->mouse_dy/sapp_height();
                if(dragging) {
                    game.view.azimuth-=dx*4.6f;
                    game.view.elevation=std::clamp(game.view.elevation+dy*3.1f,-.82f,1.32f);
                }
                if(panning) game.view.offset=std::clamp(game.view.offset+dy*game.view.range*1.5f,-1.3f,.57f);
            }
            if(!touch) sapp_set_mouse_cursor(item.width>0?SAPP_MOUSECURSOR_POINTING_HAND:SAPP_MOUSECURSOR_DEFAULT);
            if(touch||(input->type==SAPP_EVENTTYPE_MOUSE_DOWN&&input->mouse_button==SAPP_MOUSEBUTTON_LEFT)) {
                if(item.site>=0) game.inspectSite=item.site;
                dispatch(item.action,item.ticksBack);
            }
            break;
        }
        case SAPP_EVENTTYPE_UNFOCUSED: case SAPP_EVENTTYPE_SUSPENDED: case SAPP_EVENTTYPE_ICONIFIED:
            active=dragging=panning=false;
            for(int index:{0,1}) keyboard[index]=controllers[index]=pressed[index]=0;
            if(game.panel==Play && (!game.training()||game.recording||game.dummy!=Manual||game.fight.serial)) dispatch(Menu::Pause);
            break;
        case SAPP_EVENTTYPE_FOCUSED: case SAPP_EVENTTYPE_RESUMED: case SAPP_EVENTTYPE_RESTORED:
            active=true;rearm=true;previous=Clock::now();break;
        default:break;
    }
}
void cleanup() {audioEnd();sg_shutdown();}
}
sapp_desc sokol_main(int,char**) {
    sapp_desc options{};
    options.window_title="Fight Club";options.width=1440;options.height=810;
    options.init_cb=init;options.frame_cb=frame;options.event_cb=event;options.cleanup_cb=cleanup;
    options.logger.func=slog_func;
#ifdef __EMSCRIPTEN__
    options.sample_count=1;
#else
    options.high_dpi=true;options.sample_count=4;
#endif
    return options;
}
