#include "Render.hpp"
#include "Hud.hpp"
#include "Debug.hpp"
#include "Rcon.hpp"
#include "PngWrite.hpp"
#include "Platform.hpp"
#include "sokol_app.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#if defined(SOKOL_GLCORE)
#include <GL/gl.h>
#elif defined(SOKOL_GLES3) && !defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
#endif
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace fl;
using Clock=std::chrono::steady_clock;

struct LaunchConfig {
    int width=1440,height=810,msaa=0;
    bool fast=false,f3=false,hitboxes=false,grid=false,clay=false;
    bool noReflections=false,noShadows=false,noPrivacy=false;
    bool swap=false,guard=false,stop=false,quitAfterCapture=false;
    bool startTraining=false,startVersus=false,startCpu=false;
    int study=0,rconPort=0,captureTicks=-1;
    float gap=0,orbit=0;
    bool hasOrbit=false;
    std::string socketPath,capturePath;
    std::vector<std::string> execCmds;
};

LaunchConfig cfg;
Game game;
Renderer renderer;
Hud hud;
DebugState dbg;
RconServer rcon;
Clock::time_point previous;
double accumulator=0;
float elapsed=0;
uint16_t keyboard[2]{},pressed[2]{},controllers[2]{};
int previousPad[2]{},consumed[2]{};
bool active=true,rearm=false;
bool dragging=false,panning=false;
bool touchMode=false,pausedDrawn=false;
bool f3Held=false,f3ChordUsed=false;
std::string pendingScreenshot;
bool pendingQuitAfterScreenshot=false;

const char *backendLabel() {
    switch(sg_query_backend()) {
        case SG_BACKEND_GLCORE: return "GLCore";
        case SG_BACKEND_GLES3: return "GLES3";
        case SG_BACKEND_METAL_MACOS: return "Metal";
        case SG_BACKEND_METAL_IOS: return "Metal-iOS";
        case SG_BACKEND_D3D11: return "D3D11";
        case SG_BACKEND_WGPU: return "WebGPU";
        case SG_BACKEND_VULKAN: return "Vulkan";
        case SG_BACKEND_DUMMY: return "Dummy";
        default: return "Unknown";
    }
}

bool isSoftwareGl() {
#if defined(SOKOL_GLCORE) || (defined(SOKOL_GLES3) && !defined(__EMSCRIPTEN__))
    const char *r = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    if (r) {
        if (std::strstr(r, "llvmpipe") || std::strstr(r, "softpipe") || std::strstr(r, "swrast") || std::strstr(r, "SwiftShader"))
            return true;
    }
#endif
    return false;
}

bool captureFramebufferPng(const std::string &path) {
#if defined(SOKOL_GLCORE) || (defined(SOKOL_GLES3) && !defined(__EMSCRIPTEN__))
    int w = sapp_width(), h = sapp_height();
    if (w <= 0 || h <= 0) return false;
    std::vector<uint8_t> pixels(size_t(w) * size_t(h) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return writePngRgba(path.c_str(), w, h, pixels.data(), true);
#else
    (void)path;
    return false;
#endif
}

void tick(bool step=false) {
    uint32_t resets=game.resets;
#ifdef __EMSCRIPTEN__
    if(touchMode) pressed[0]|=touchInput();
#endif
    uint16_t in[2]={
        uint16_t(keyboard[0]|pressed[0]|controllers[0]),
        uint16_t(keyboard[1]|pressed[1]|controllers[1])
    };
    for(int s:{0,1}) {
        if(dbg.overrideTicks[s]>0) {
            in[s]|=dbg.overrideInput[s];
            if(--dbg.overrideTicks[s]==0) dbg.overrideInput[s]=0;
        }
    }
    game.tick(in[0],in[1],step);
    if(resets!=game.resets) renderer.distance=0;
    if(!game.muted) audioPlay(game.cue);
    game.cue={};
    pressed[0]=pressed[1]=0;
}

DebugHooks makeDebugHooks() {
    DebugHooks hooks;
    hooks.onResetCamera=[](){ renderer.distance=0; pausedDrawn=false; };
    hooks.onScreenshot=[](const std::string &path) {
        pendingScreenshot=path;
        pausedDrawn=false;
        return true;
    };
    hooks.onRenderOption=[](const std::string &key,bool value) {
        if(key=="reflections") renderer.reflections=value;
        else if(key=="shadows") { renderer.shadows=value; renderer.shadowReady=false; }
        else if(key=="privacy") renderer.privacyBlur=value;
        pausedDrawn=false;
    };
    hooks.onQuit=[](){ sapp_request_quit(); };
    hooks.onStepTicks=[](int n) {
        for(int i=0;i<n;++i) tick(false);
        pausedDrawn=false;
    };
    return hooks;
}

void dispatch(Menu command,int ticksBack=1) {
    if(command==Menu::None) return;
    pausedDrawn=false;
    if(command==Menu::Step) {
        if(game.training()) tick(true);
        return;
    }
    Panel prior=game.panel;
    bool shared=game.twoPlayers;
    uint32_t resets=game.resets;
    int available=game.available;
    game.command(command,ticksBack);
    bool rewound=command==Menu::Previous&&game.available<available;
    if(game.panel!=prior||game.resets!=resets||command==Menu::PadSide||rewound) {
        pressed[0]=pressed[1]=0;accumulator=0;
        for(int index:{0,1}) {
            if(shared!=game.twoPlayers||game.panel==Title) keyboard[index]=0;
            else keyboard[index]&=~attacks;
            consumed[index]|=previousPad[index]&attacks;
            controllers[index]=0;
        }
    }
    if(game.resets!=resets||rewound) renderer.distance=0;
}

void init() {
    platformInit();
    renderer.setup(sglue_environment());
    bool sw = isSoftwareGl();
    if(cfg.fast || sw) {
        renderer.reflections=false;
        if(cfg.fast) renderer.privacyBlur=false;
    }
    if(cfg.noReflections) renderer.reflections=false;
    if(cfg.noShadows) renderer.shadows=false;
    if(cfg.noPrivacy) renderer.privacyBlur=false;

    dbg.f3=cfg.f3;
    dbg.hitboxes=cfg.hitboxes;
    dbg.grid=cfg.grid;
    dbg.stats.backend=std::string(backendLabel()) + (sw ? " (sw)" : "");
    dbg.stats.samples=renderer.samples;

    game.boot(renderer.rigs);
#ifdef __EMSCRIPTEN__
    touchMode=initTouch();
#endif
    if(cfg.study>0&&cfg.study<=Clinch) {
        if(cfg.swap) game.command(Menu::Swap);
        if(cfg.guard) game.command(Menu::Dummy);
        game.command(studyCommands[cfg.study]);
        if(cfg.hasOrbit) {
            game.command(Menu::Orbit);
            game.view.azimuth=cfg.orbit*pi/180.f;
        }
        if(cfg.gap>=.55f&&cfg.gap<=3.f) {
            game.studySpacing=cfg.gap;
            game.command(Menu::Reset);
        }
        if(cfg.stop) game.command(Menu::Catch);
    } else if(cfg.startTraining) {
        game.command(Menu::Training);
        if(cfg.swap) game.command(Menu::Swap);
        if(cfg.guard) game.command(Menu::Dummy);
        if(cfg.gap>=.55f&&cfg.gap<=3.f) {
            game.spacing=cfg.gap;
            game.command(Menu::Reset);
        }
    } else if(cfg.startVersus) {
        game.command(Menu::Local);
    } else if(cfg.startCpu) {
        game.command(Menu::Cpu);
    } else {
        game.command(touchMode?Menu::Pause:Menu::Title);
    }
    if(cfg.clay) game.view.clay=true;
    if(cfg.rconPort>0) rcon.startTcp(cfg.rconPort);
    if(!cfg.socketPath.empty()) rcon.startUnix(cfg.socketPath);

    auto hooks=makeDebugHooks();
    for(const auto &cmd:cfg.execCmds) {
        std::string resp=executeDebugCommand(cmd,game,dbg,hooks);
        if(!resp.empty()) std::fprintf(stderr,"[combate] %s -> %s\n",cmd.c_str(),resp.c_str());
    }
    audioStart();
    previous=Clock::now();
}

void pollPads() {
    int pads[2]{};
    readPads(pads);
    Menu navigation=Menu::None;
    bool menu=game.panel==Pause||game.panel==Help||game.panel==Title;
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
            else if(game.panel==Title&&edge&Left) navigation=Menu::OnePlayer;
            else if(game.panel==Title&&edge&Right) navigation=Menu::TwoPlayers;
            else if(menu&&edge&(Far|Left)) navigation=Menu::Up;
            else if(menu&&edge&(Near|Right)) navigation=Menu::Down;
        }
    }
    rearm=false;
    dispatch(navigation);
}

void pollRcon() {
    if(!rcon.active()) return;
    std::vector<RconServer::Request> reqs;
    rcon.pollRequests(reqs);
    if(reqs.empty()) return;
    auto hooks=makeDebugHooks();
    for(const auto &req:reqs) {
        std::string resp=executeDebugCommand(req.line,game,dbg,hooks);
        rcon.sendResponse(req.clientFd,resp);
        if(!resp.empty()&&resp.size()<180) dbg.setToast(resp,2.5f);
        pausedDrawn=false;
    }
}

void frame() {
    auto frameStart=Clock::now();
    double dt=std::clamp(std::chrono::duration<double>(frameStart-previous).count(),0.,.15);
    previous=frameStart;
    if(dbg.toastTimer>0.f) dbg.toastTimer=std::max(0.f,dbg.toastTimer-float(dt));
    pollRcon();
#ifdef __EMSCRIPTEN__
    if(touchMode&&touchPortrait()) {
        pausedDrawn=false;
        if(game.panel==Play) dispatch(Menu::Pause);
        for(int index:{0,1}) keyboard[index]=controllers[index]=pressed[index]=0;
        rearm=true;
        return;
    }
#endif
    if(active&&!dbg.consoleOpen) pollPads();
#ifdef __EMSCRIPTEN__
    if(active&&touchMode) dispatch(touchMenu(game));
#endif
    auto simStart=Clock::now();
    int ticked=0;
    if(active&&game.panel==Play&&!dbg.tickFrozen) {
        double effectiveRate=game.slow?dbg.tickRate*.25:dbg.tickRate;
        accumulator+=dt*effectiveRate;
        int cap=effectiveRate>120.0?16:8;
        while(accumulator>=1.&&game.panel==Play&&ticked<cap) {accumulator-=1.;tick();ticked++;}
        if(game.panel!=Play) accumulator=0;
        elapsed+=float(dt);
    }
    double simMs=std::chrono::duration<double,std::milli>(Clock::now()-simStart).count();
    double mspt=ticked>0?simMs/ticked:0.0;

    if(!cfg.capturePath.empty()) {
        bool trigger=(cfg.stop&&game.panel==Stepping)||(cfg.captureTicks>=0&&game.fight.frame>=cfg.captureTicks);
        if(trigger) {
            pendingScreenshot=cfg.capturePath;
            pendingQuitAfterScreenshot=cfg.quitAfterCapture;
            cfg.capturePath.clear();
            pausedDrawn=false;
        }
    }

    int width=sapp_width(),height=sapp_height();
    if(width<=0||height<=0) return;
    bool frozen=touchMode&&(game.panel!=Play||!active);
    if(frozen&&pausedDrawn&&pendingScreenshot.empty()) return;

    auto hudStart=Clock::now();
    renderer.prepare(game.fight,elapsed,float(dt),game.panel==Play?game.shake:0,width/float(height),game.view);
    if(touchMode) {
        float zoom=1+.68f*(1-ramp(1.f,1.78f,width/float(height)))*(1-ramp(1.7f,3.6f,game.fight.separation()));
        renderer.lens.zoomX*=zoom;
        renderer.lens.zoomY*=zoom;
    } else hud.layout(renderer,game);
    if(dbg.f3||dbg.hitboxes||dbg.grid||dbg.consoleOpen||dbg.toastTimer>0.f) {
        drawDebugOverlay(renderer,game,dbg);
    }
    double hudMs=std::chrono::duration<double,std::milli>(Clock::now()-hudStart).count();

    sg_pass display{};display.swapchain=sglue_swapchain();
    renderer.draw(game.fight,elapsed,display,width,height);

    if(!pendingScreenshot.empty()) {
        std::string target=pendingScreenshot;
        pendingScreenshot.clear();
        bool ok=captureFramebufferPng(target);
        dbg.setToast(ok?("Saved "+target):("Capture failed: "+target),3.f);
        std::fprintf(stderr,"[combate] screenshot %s: %s\n",target.c_str(),ok?"ok":"failed");
        if(pendingQuitAfterScreenshot) sapp_request_quit();
    }

    sg_stats st=sg_query_stats();
    dbg.stats.gpuPasses=int(st.prev_frame.num_passes);
    dbg.stats.gpuDraws=int(st.prev_frame.num_draw);
    dbg.stats.gpuUniformBytes=int(st.prev_frame.size_apply_uniforms);
    dbg.stats.uiVerts=int(renderer.ui.vertices.size());
    dbg.stats.width=width;
    dbg.stats.height=height;
    dbg.stats.samples=renderer.samples;
    double totalFrameMs=std::chrono::duration<double,std::milli>(Clock::now()-frameStart).count();
    dbg.stats.record(totalFrameMs,mspt,renderer.lastDeformMs,hudMs,renderer.lastDrawMs);

    pausedDrawn=frozen;
#ifdef __EMSCRIPTEN__
    if(touchMode&&!frozen) touchPresented();
#endif
}

Menu shortcut(sapp_keycode key) {
    if(game.panel==Title) {
        if(key==SAPP_KEYCODE_LEFT||key==SAPP_KEYCODE_A) return Menu::OnePlayer;
        if(key==SAPP_KEYCODE_RIGHT||key==SAPP_KEYCODE_D) return Menu::TwoPlayers;
        if(key==SAPP_KEYCODE_W) return Menu::Up;
        if(key==SAPP_KEYCODE_S) return Menu::Down;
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
        case SAPP_KEYCODE_H:return Menu::Controls;
        case SAPP_KEYCODE_ESCAPE:return Menu::Pause;
        case SAPP_KEYCODE_ENTER:return Menu::Accept;
        case SAPP_KEYCODE_UP:case SAPP_KEYCODE_LEFT:return Menu::Up;
        case SAPP_KEYCODE_DOWN:case SAPP_KEYCODE_RIGHT:return Menu::Down;
        case SAPP_KEYCODE_T:return Menu::Reset;
        case SAPP_KEYCODE_Q:return Menu::Swap;
        case SAPP_KEYCODE_Y:return Menu::Dummy;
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
    // Minecraft-style F3 + chord keys (F3+B hitboxes, F3+G grid, F3+P graph, F3+C state dump)
    if(key==SAPP_KEYCODE_F3) {
        if(down) { f3Held=true; f3ChordUsed=false; }
        else {
            if(f3Held&&!f3ChordUsed) { dbg.f3=!dbg.f3; pausedDrawn=false; }
            f3Held=false;
        }
        return;
    }
    if(f3Held&&down) {
        if(key==SAPP_KEYCODE_B) { dbg.hitboxes=!dbg.hitboxes; f3ChordUsed=true; dbg.setToast(dbg.hitboxes?"Hitboxes & Vectors: ON":"Hitboxes & Vectors: OFF",2.f); return; }
        if(key==SAPP_KEYCODE_G) { dbg.grid=!dbg.grid; f3ChordUsed=true; dbg.setToast(dbg.grid?"Arena Grid & Bounds: ON":"Arena Grid & Bounds: OFF",2.f); return; }
        if(key==SAPP_KEYCODE_P) { dbg.graph=!dbg.graph; f3ChordUsed=true; dbg.setToast(dbg.graph?"Profiler Graph: ON":"Profiler Graph: OFF",2.f); return; }
        if(key==SAPP_KEYCODE_C) {
            f3ChordUsed=true;
            std::string snap=stateJson(game,dbg);
            std::fprintf(stderr,"[combate] F3+C snapshot: %s\n",snap.c_str());
            dbg.setToast("Dumped state JSON to stderr",2.5f);
            return;
        }
    }
    // Convenience standalone debug keys (F4 = Hitboxes, F5 = Grid, ` or / = Console)
    if(down&&!dbg.consoleOpen) {
        if(key==SAPP_KEYCODE_F4) { dbg.hitboxes=!dbg.hitboxes; dbg.setToast(dbg.hitboxes?"Hitboxes & Vectors: ON":"Hitboxes & Vectors: OFF",2.f); return; }
        if(key==SAPP_KEYCODE_F5) { dbg.grid=!dbg.grid; dbg.setToast(dbg.grid?"Arena Grid & Bounds: ON":"Arena Grid & Bounds: OFF",2.f); return; }
        if(key==SAPP_KEYCODE_GRAVE_ACCENT||key==SAPP_KEYCODE_SLASH) {
            dbg.consoleOpen=true;
            dbg.inputLine=(key==SAPP_KEYCODE_SLASH)?"/":"";
            dbg.historyIndex=int(dbg.history.size());
            keyboard[0]=keyboard[1]=0;
            pausedDrawn=false;
            return;
        }
    }
    if(dbg.consoleOpen) {
        if(!down) return;
        if(key==SAPP_KEYCODE_ESCAPE||key==SAPP_KEYCODE_GRAVE_ACCENT) {
            dbg.consoleOpen=false;
            dbg.inputLine.clear();
            pausedDrawn=false;
            return;
        }
        if(key==SAPP_KEYCODE_BACKSPACE) {
            if(!dbg.inputLine.empty()) dbg.inputLine.pop_back();
            return;
        }
        if(key==SAPP_KEYCODE_UP&&!dbg.history.empty()) {
            dbg.historyIndex=std::max(0,dbg.historyIndex-1);
            dbg.inputLine=dbg.history[dbg.historyIndex];
            return;
        }
        if(key==SAPP_KEYCODE_DOWN&&!dbg.history.empty()) {
            dbg.historyIndex=std::min(int(dbg.history.size()),dbg.historyIndex+1);
            dbg.inputLine=dbg.historyIndex<int(dbg.history.size())?dbg.history[dbg.historyIndex]:"";
            return;
        }
        if(key==SAPP_KEYCODE_ENTER) {
            std::string line=dbg.inputLine;
            dbg.consoleOpen=false;
            dbg.inputLine.clear();
            if(!line.empty()) {
                dbg.history.push_back(line);
                auto hooks=makeDebugHooks();
                std::string resp=executeDebugCommand(line,game,dbg,hooks);
                if(!resp.empty()) {
                    std::fprintf(stderr,"[combate] %s -> %s\n",line.c_str(),resp.c_str());
                    dbg.setToast(resp,4.f);
                }
            }
            pausedDrawn=false;
            return;
        }
        return;
    }

    if(key==SAPP_KEYCODE_SEMICOLON) key=SAPP_KEYCODE_RIGHT_SHIFT;
    static const auto bindings=keyboardMap(SAPP_KEYCODE_LEFT,SAPP_KEYCODE_RIGHT,SAPP_KEYCODE_UP,SAPP_KEYCODE_DOWN,
        SAPP_KEYCODE_SPACE,SAPP_KEYCODE_LEFT_SHIFT,SAPP_KEYCODE_RIGHT_SHIFT,[](const char *name){return sapp_keycode(*name);});
    bool playing=game.panel==Play||game.panel==Stepping;
    for(int player=0;player<game.keyboardPlayers();player++) for(int bit=0;bit<11;bit++) if(key==bindings[game.layout(player)][bit]) {
        uint16_t value=1<<bit;
        if(!down) keyboard[player]&=~value;
        else if(playing&&player==0&&game.study!=Idle&&(value&attacks)&&!game.followUp(value)) {
            dispatch(studyCommands[readMove(value,keyboard[0],true)]);
            return;
        } else if(playing) {
            keyboard[player]|=value;
            pressed[player]|=value&attacks?keyboard[player]:value;
        }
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
        case SAPP_EVENTTYPE_CHAR:
            if(dbg.consoleOpen&&input->char_code>=32&&input->char_code<127) {
                char c=char(input->char_code);
                if(c=='`') break;
                if(c=='/'&&dbg.inputLine=="/") break; // avoid double slash on open
                if(dbg.inputLine.size()<160) dbg.inputLine.push_back(c);
            }
            break;
        case SAPP_EVENTTYPE_KEY_DOWN:
        case SAPP_EVENTTYPE_KEY_UP:
            if((!input->key_repeat||dbg.consoleOpen||input->key_code==SAPP_KEYCODE_COMMA||input->key_code==SAPP_KEYCODE_PERIOD) && (input->type==SAPP_EVENTTYPE_KEY_UP || !(input->modifiers&(SAPP_MODIFIER_CTRL|SAPP_MODIFIER_SUPER))))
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

void cleanup() { rcon.stop(); audioEnd(); sg_shutdown(); }

void parseArgs(int argc, char **argv) {
    auto nextVal = [&](int &i) -> const char * { return (i + 1 < argc) ? argv[++i] : ""; };
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--f3") cfg.f3 = true;
        else if (a == "--hitboxes") cfg.hitboxes = true;
        else if (a == "--grid") cfg.grid = true;
        else if (a == "--clay") cfg.clay = true;
        else if (a == "--fast") cfg.fast = true;
        else if (a == "--no-reflections") cfg.noReflections = true;
        else if (a == "--no-shadows") cfg.noShadows = true;
        else if (a == "--no-privacy") cfg.noPrivacy = true;
        else if (a == "--training") cfg.startTraining = true;
        else if (a == "--versus") cfg.startVersus = true;
        else if (a == "--cpu") cfg.startCpu = true;
        else if (a == "--swap") cfg.swap = true;
        else if (a == "--guard") cfg.guard = true;
        else if (a == "--stop") cfg.stop = true;
        else if (a == "--quit-after-capture") cfg.quitAfterCapture = true;
        else if (a == "--width") cfg.width = std::clamp(std::atoi(nextVal(i)), 320, 3840);
        else if (a == "--height") cfg.height = std::clamp(std::atoi(nextVal(i)), 240, 2160);
        else if (a == "--msaa") cfg.msaa = std::clamp(std::atoi(nextVal(i)), 1, 4);
        else if (a == "--study") cfg.study = std::atoi(nextVal(i));
        else if (a == "--gap") cfg.gap = float(std::atof(nextVal(i)));
        else if (a == "--orbit") { cfg.orbit = float(std::atof(nextVal(i))); cfg.hasOrbit = true; }
        else if (a == "--rcon") cfg.rconPort = std::atoi(nextVal(i));
        else if (a == "--socket") cfg.socketPath = nextVal(i);
        else if (a == "--capture") cfg.capturePath = nextVal(i);
        else if (a == "--capture-ticks") cfg.captureTicks = std::atoi(nextVal(i));
        else if (a == "--exec") cfg.execCmds.push_back(nextVal(i));
    }
}
}

sapp_desc sokol_main(int argc,char **argv) {
    parseArgs(argc,argv);
    sapp_desc options{};
    options.window_title="Combate";
    options.width=cfg.width;
    options.height=cfg.height;
    options.init_cb=init;options.frame_cb=frame;options.event_cb=event;options.cleanup_cb=cleanup;
    options.logger.func=slog_func;
#if defined(__EMSCRIPTEN__)
    options.sample_count=1;
#elif defined(__linux__)
    options.high_dpi=false;
    options.sample_count=cfg.msaa>0?cfg.msaa:1;
#else
    options.high_dpi=true;
    options.sample_count=cfg.msaa>0?cfg.msaa:(cfg.fast?1:4);
#endif
    return options;
}
