#include "Ringside.h"
#include "HAL/PlatformApplicationMisc.h"
#include "RingsideState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "InputKeyEventArgs.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if PLATFORM_MAC && !WITH_EDITOR
#include "GenericPlatform/GenericWindow.h"
#include "Mac/CocoaThread.h"
#include "Misc/ScopeLock.h"
#include "Widgets/SWindow.h"
#import <AppKit/NSEvent.h>
#import <AppKit/NSWindow.h>

struct FMatchPointer {
    struct FPoint {
        FVector2D Unit;
        double Time;
        bool Left,Down;
    };
    FCriticalSection Lock;
    TArray<FPoint,TInlineAllocator<8>> Edges;
    TOptional<FVector2D> Held;
    id Monitor=nil;

    explicit FMatchPointer(void* Handle) {
        MainThreadCall(^{
            const auto Mask=NSEventMaskLeftMouseDown|NSEventMaskLeftMouseUp|NSEventMaskLeftMouseDragged|
                NSEventMaskRightMouseDown|NSEventMaskRightMouseUp|NSEventMaskRightMouseDragged;
            Monitor=[NSEvent addLocalMonitorForEventsMatchingMask:Mask handler:^NSEvent*(NSEvent* Event) {
                if(Event.window!=Handle||!Event.window.keyWindow) return Event;
                NSView* View=Event.window.contentView;
                const auto Bounds=View.bounds;
                if(NSIsEmptyRect(Bounds)) return Event;
                const auto P=[View convertPoint:Event.locationInWindow fromView:nil];
                const double Y=(P.y-NSMinY(Bounds))/NSHeight(Bounds);
                const FVector2D Unit((P.x-NSMinX(Bounds))/NSWidth(Bounds),View.flipped?Y:1.-Y);
                const bool Down=Event.type==NSEventTypeLeftMouseDown||Event.type==NSEventTypeRightMouseDown;
                const bool Up=Event.type==NSEventTypeLeftMouseUp||Event.type==NSEventTypeRightMouseUp;
                Record(Unit,Event.buttonNumber==0,Down,Up);
                return Event;
            }];
        });
    }

    ~FMatchPointer() {
        MainThreadCall(^{ if(Monitor) [NSEvent removeMonitor:Monitor]; });
    }

    void Record(FVector2D Unit,bool Left,bool Down,bool Up) {
        FScopeLock Guard(&Lock);
        if(Down||Up) {
            if(Edges.Num()>=32) Edges.Reset();
            Edges.Add(FPoint{Unit,FPlatformTime::Seconds(),Left,Down});
        }
        Held=Unit;
    }

    void Clear() {
        FScopeLock Guard(&Lock);
        Edges.Reset();
        Held.Reset();
    }

    bool Position(const FInputKeyEventArgs* Button,bool Drag,FVector2D& Unit) {
        FScopeLock Guard(&Lock);
        if(!Button) {
            if(!Drag||!Held.IsSet()) return false;
            Unit=Edges.IsEmpty()?Held.GetValue():Edges[0].Unit;
            return true;
        }
        const bool Left=Button->Key==EKeys::LeftMouseButton;
        const bool Down=Button->Event!=IE_Released;
        const double Now=FPlatformTime::Seconds();
        for(int32 I=0;I<Edges.Num();++I) {
            const FPoint& Edge=Edges[I];
            if(Edge.Left!=Left||Edge.Down!=Down||Now-Edge.Time>.5) continue;
            Unit=Edge.Unit;
            Edges.RemoveAt(0,I+1,EAllowShrinking::No);
            if(!Down&&Edges.IsEmpty()) Held.Reset();
            return true;
        }
        return false;
    }
};
#endif

namespace {
using Menu=fl::Menu;
FRingsideState* FindFight(UWorld* World) {
    auto* Player=World?World->GetFirstPlayerController():nullptr;
    auto* Arena=Player?Cast<ARingsideArena>(Player->GetPawn()):nullptr;
    return Arena?Arena->GetMatch():nullptr;
}

FString SettingsPath(const TCHAR* Name) {
    if(FParse::Param(FCommandLine::Get(),TEXT("IsolatedCaptures"))) return FPaths::ProjectSavedDir()/Name;
    return FPaths::Combine(FPlatformProcess::UserSettingsDir(),TEXT("Combate"),Name);
}

void StudioPreset(fl::StudioReplay& Studio,bool Save) {
    FString Text;
    if(Save) {
        for(int Value:Studio.draft.value) Text+=FString::FromInt(Value)+TEXT(" ");
        bool Written=FFileHelper::SaveStringToFile(Text,*SettingsPath(TEXT("Studio-v1.txt")));
        Studio.notice=Written?"Preset saved on this device":"Could not save preset";
        return;
    }
    Studio.hasPreset=false;
    if(!FFileHelper::LoadFileToString(Text,*SettingsPath(TEXT("Studio-v1.txt")))) return;
    TArray<FString> Values;
    if(Text.ParseIntoArrayWS(Values)!=fl::Tuning::Count) return;
    for(int Index=0;Index<fl::Tuning::Count;Index++) {
        int Value=FCString::Atoi(*Values[Index]);
        const auto& Range=fl::Tuning::ranges[Index];
        if(FString::FromInt(Value)!=Values[Index]||Value<Range.low||Value>Range.high||(Value-Range.low)%Range.step) return;
        Studio.preset.value[Index]=Value;
    }
    Studio.hasPreset=true;
}

TOptional<fl::Brand> ConnectedPad(FInputDeviceId Device) {
    const auto Known=FInputDeviceRegistry::FindDescriptor(Device);
    if(!Known) return {};
    const FString Name=Known->InputDeviceName.ToString()+TEXT(" ")+Known->HardwareDeviceIdentifier.ToString();
    auto Has=[&](std::initializer_list<const TCHAR*> Words) {
        for(const TCHAR* Word:Words) if(Name.Contains(Word)) return true;
        return false;
    };
    if(Has({TEXT("KBM"),TEXT("Keyboard"),TEXT("Mouse"),TEXT("SiriRemote")})) return {};
    return Has({TEXT("PS5"),TEXT("DualSense")})?fl::Brand::DualSense:Has({TEXT("PS4"),TEXT("DualShock"),TEXT("Sony")})?fl::Brand::DualShock:
        Has({TEXT("Xbox"),TEXT("XInput"),TEXT("XBone")})?fl::Brand::Xbox:fl::Brand::Plain;
}

Menu Shortcut(FKey Key,fl::Panel Panel) {
    if(Panel!=fl::Setup&&(Key==EKeys::Tab||Key==EKeys::F8)) return (Panel==fl::Title||Panel==fl::Select)?Menu::OpenCapture:Menu::Capture;
    if(Panel!=fl::Setup&&(Key==EKeys::Backslash||Key==EKeys::F7)) return Menu::OpenCapture;
    if(Panel==fl::Title) {
        if(Key==EKeys::T) return Menu::FirstExchange;
        if(Key==EKeys::O) return Menu::Online;
        if(Key==EKeys::Left||Key==EKeys::A) return Menu::OnePlayer;
        if(Key==EKeys::Right||Key==EKeys::D) return Menu::TwoPlayers;
        if(Key==EKeys::W) return Menu::Up;
        if(Key==EKeys::S) return Menu::Down;
    }
    if(Panel==fl::Setup) {
        if(Key==EKeys::Left||Key==EKeys::A) return Menu::Left;
        if(Key==EKeys::Right||Key==EKeys::D) return Menu::Right;
        if(Key==EKeys::Up||Key==EKeys::W) return Menu::Up;
        if(Key==EKeys::Down||Key==EKeys::S) return Menu::Down;
        return Key==EKeys::Enter?Menu::Accept:Key==EKeys::Escape?Menu::Cancel:Menu::None;
    }
    if(Panel==fl::Title&&Key==EKeys::C) return Menu::Setup;
    if(Panel==fl::Studio) {
        if(Key==EKeys::A) return Menu::OrbitLeft;
        if(Key==EKeys::D) return Menu::OrbitRight;
        if(Key==EKeys::W) return Menu::TiltUp;
        if(Key==EKeys::S) return Menu::TiltDown;
        if(Key==EKeys::Q) return Menu::RaiseView;
        if(Key==EKeys::Z) return Menu::LowerView;
        if(Key==EKeys::G) return Menu::RevealCapture;
        if(Key==EKeys::SpaceBar) return Menu::Accept;
        if(Key==EKeys::I) return Menu::Inspect;
        if(Key==EKeys::C) return Menu::Fabric;
        if(Key==EKeys::V) return Menu::Markers;
        if(Key==EKeys::F) return Menu::NextIssue;
        if(Key==EKeys::Home||Key==EKeys::M) return Menu::Bookmark;
        if(Key==EKeys::R) return Menu::ResetView;
        if(Key==EKeys::B) return Menu::Compare;
        if(Key==EKeys::N) return Menu::NextEvent;
        if(Key==EKeys::Enter) return Menu::Apply;
    }
    if(Panel==fl::Pause||Panel==fl::Studio||Panel==fl::Lobby) {
        if(Key==EKeys::Left) return Menu::Left;
        if(Key==EKeys::Right) return Menu::Right;
    }
    if(Panel!=fl::Play&&Panel!=fl::Stepping) {
        if(Key==EKeys::Up) return Menu::Up;
        if(Key==EKeys::Down) return Menu::Down;
    }
    static const TPair<FKey,Menu> Commands[]={
        {EKeys::Zero,Menu::Studio},{EKeys::One,Menu::Training},{EKeys::Two,Menu::Local},{EKeys::Three,Menu::Cpu},
        {EKeys::Four,Menu::Orbit},{EKeys::Five,Menu::Clay},{EKeys::Six,Menu::Catch},
        {EKeys::Seven,Menu::Study},{EKeys::Eight,Menu::Meter},{EKeys::Equals,Menu::ZoomIn},
        {EKeys::Hyphen,Menu::ZoomOut},{EKeys::H,Menu::Controls},{EKeys::Slash,Menu::Controls},
        {EKeys::Escape,Menu::Pause},{EKeys::Enter,Menu::Accept},{EKeys::T,Menu::Reset},
        {EKeys::Q,Menu::Swap},{EKeys::Nine,Menu::Dummy},
        {EKeys::C,Menu::Record},{EKeys::X,Menu::Slow},{EKeys::Period,Menu::Step},
        {EKeys::Comma,Menu::Previous},{EKeys::E,Menu::Volumes},{EKeys::P,Menu::PadSide},
        {EKeys::Z,Menu::Hud},{EKeys::O,Menu::Mute},{EKeys::LeftBracket,Menu::Closer},
        {EKeys::RightBracket,Menu::Farther},{EKeys::F6,Menu::InfiniteHealth}
    };
    for(auto& Binding:Commands) if(Key==Binding.Key) return Binding.Value;
    return Menu::None;
}
}

bool UFightViewport::InputKey(const FInputKeyEventArgs& Args) {
    auto* State=FindFight(GetWorld());
    if(State&&(Args.Key==EKeys::LeftMouseButton||Args.Key==EKeys::RightMouseButton)) State->Pointer(this,&Args);
    return (State&&State->Input(Args))||Super::InputKey(Args);
}

bool UFightViewport::InputAxis(const FInputKeyEventArgs& Args) {
    auto* State=Args.IsGamepad()?FindFight(GetWorld()):nullptr;
    return (State&&State->Input(Args))||Super::InputAxis(Args);
}

void UFightViewport::LostFocus(FViewport* InViewport) {
    if(auto* State=FindFight(GetWorld())) State->Blur();
    Super::LostFocus(InViewport);
}

void ARingsideArena::ConnectionChanged(EInputDeviceConnectionState State,FPlatformUserId User,FInputDeviceId Device) {
    if(!Match) return;
    if(State==EInputDeviceConnectionState::Connected) Match->PlugIn(Device);
    else if(State==EInputDeviceConnectionState::Disconnected) Match->Unplug(Device);
}

void FRingsideState::PlugIn(FInputDeviceId Device) {
    const auto Brand=ConnectedPad(Device);
    auto& Controls=Session.game.controls;
    if(!Brand) return;
    const bool Known=Controls.find(Device.GetId())!=nullptr;
    if(auto* Pad=Controls.claim(Device.GetId(),*Brand);Pad&&!Known) Announce(Pad->player,*Brand,"connected");
}

void FRingsideState::Unplug(FInputDeviceId Device) {
    auto& Controls=Session.game.controls;
    const auto* Pad=Controls.find(Device.GetId());
    if(!Pad) return;
    Announce(Pad->player,Pad->brand,"disconnected");
    Controls.unplug(Device.GetId());
    Blur();
}

void FRingsideState::Announce(int32 Player,fl::Brand Brand,const char* Change) {
    PadNotice=std::string(fl::brandNames[int(Brand)])+" "+Change+(Player<0?"":Player?"  /  Player 2":"  /  Player 1");
    PadNoticeUntil=FPlatformTime::Seconds()+3;
    Session.game.controls.edit.listening=false;
    Dirty=true;
}

void FRingsideState::Blur() {
#if PLATFORM_MAC && !WITH_EDITOR
    if(WindowPointer) WindowPointer->Clear();
#endif
    Dragging=Panning=Seeking=false;
    Hud.mouse={-1,-1};
    Session.game.controls.let();
    Session.sample(0,0);
    Session.clear();
    if(Session.game.panel==fl::Play&&!Link.Active()) Dispatch(Menu::Pause);
}

void FRingsideState::KeepControls() {
    const auto& Bindings=Session.game.controls.bindings;
    if(Bindings==Kept) return;
    Kept=Bindings;
    if(!FFileHelper::SaveStringToFile(FString(Bindings.save().c_str()),*SettingsPath(TEXT("Controls-v1.txt"))))
        Session.game.controls.edit.notice="Could not save these buttons";
}

void FRingsideState::LoadControls() {
    TArray<FInputDeviceId> Devices;
    IPlatformInputDeviceMapper::Get().GetAllConnectedInputDevices(Devices);
    for(auto Device:Devices) PlugIn(Device);
    PadNoticeUntil=0;
    FString Text;
    if(FFileHelper::LoadFileToString(Text,*SettingsPath(TEXT("Controls-v1.txt")))) Session.game.controls.bindings.load(TCHAR_TO_UTF8(*Text));
    Kept=Session.game.controls.bindings;
}

void FRingsideState::Dispatch(Menu Action,int32 Back) {
    if(Action==Menu::None) return;
    if(Action==Menu::Capture) {Captures.Save(Session.game);return;}
    if(Link.Active()) {
        Link.Command(Session,Action);
        Dirty=true;
        return;
    }
    if(Session.game.panel==fl::Lobby) {
        auto& View=Session.game.online;
        const bool Confirm=Action==Menu::Accept&&View.row>0;
        if(Action==Menu::Host||(Confirm&&View.row==1)) {View.row=1;Link.Host(Session);Dirty=true;return;}
        if(Action==Menu::Join||(Confirm&&View.row==2)) {View.row=2;Link.Join(Session);Dirty=true;return;}
    }
    if(Action==Menu::RevealCapture) {
        if(Session.game.panel==fl::Studio&&Session.game.studio.localFile) Captures.Reveal();
        return;
    }
    int32 Available=Session.game.available;
    bool Shared=Session.game.twoPlayers;
    bool InStudio=Session.game.panel==fl::Studio;
    if(InStudio&&(Action==Menu::SavePreset||Action==Menu::LoadPreset))
        StudioPreset(Session.game.studio,Action==Menu::SavePreset);
    if(InStudio&&!Session.game.studio.saved.empty()&&(Action==Menu::Closer||Action==Menu::Farther)) {
        Back=Action==Menu::Closer?1:-1;
        Action=Menu::BrowseCapture;
    }
    if(Action==Menu::OpenCapture||Action==Menu::BrowseCapture) {
        if(!Captures.Open(Session,Action==Menu::OpenCapture?0:Back)) return;
        Floor.Frame=-1;
        Display.distance=0;
        Dragging=Panning=Seeking=false;
    } else Session.command(Action,Back);
    if(InStudio!=(Session.game.panel==fl::Studio)) {
        Display.distance=0;
        Floor.Frame=-1;
        Dragging=Panning=Seeking=false;
    }
    if(Shared!=Session.game.twoPlayers||Session.game.panel==fl::Title) {
        Session.game.controls.keyboard.reset();
        Session.sample(Session.game.input(0),Session.game.input(1));
        Session.clear();
    }
    KeepControls();
    if(Action==Menu::PadSide) {
        Session.sample(Session.game.input(0),Session.game.input(1));
        Session.clear();
    }
    if(Action==Menu::Previous&&Session.game.available<Available) Display.distance=0;
    Dirty=true;
}

void FRingsideState::Pointer(UGameViewportClient* Client,const FInputKeyEventArgs* Button) {
    FVector2D Mouse,Size(0,0);
    if(Client) Client->GetViewportSize(Size);
    bool Valid=Client&&Client->GetMousePosition(Mouse);
#if PLATFORM_MAC && !WITH_EDITOR
    if(Client&&!WindowPointer&&!FApp::IsUnattended()&&!FParse::Param(FCommandLine::Get(),TEXT("ViewportPointer"))) {
        if(auto Window=Client->GetWindow()) if(auto Native=Window->GetNativeWindow())
            if(void* Handle=Native->GetOSWindowHandle()) WindowPointer=MakeShared<FMatchPointer>(Handle);
    }
    FVector2D Unit;
    if(WindowPointer&&WindowPointer->Position(Button,Dragging||Panning||Seeking,Unit)) {
        Mouse=Unit*Size;
        Valid=true;
    }
#endif
    if(!Valid||Size.X<=0||Size.Y<=0||Mouse.X<0||Mouse.Y<0||Mouse.X>=Size.X||Mouse.Y>=Size.Y) {
        Hud.mouse={-1,-1};
        Dragging=Panning=Seeking=false;
        return;
    }
    auto Previous=Hud.mouse;
    Hud.mouse={float(Mouse.X/Size.X*Display.ui.width),float(Mouse.Y/Size.Y*Display.ui.height)};
    if(Session.game.panel==fl::Studio) {
        auto& Studio=Session.game.studio;
        if(Seeking) {
            float X=(Hud.mouse.x-fl::StudioReplay::sidebar-24)/(Display.ui.width-fl::StudioReplay::sidebar-48);
            int Tick=FMath::RoundToInt(FMath::Clamp(X,0.f,1.f)*Studio.length());
            if(Tick!=Studio.position) Dispatch(Menu::Timeline,Tick);
        }
        float Delta=(Hud.mouse.y-Previous.y)/Display.ui.height;
        if(Dragging) Studio.orbit(-(Hud.mouse.x-Previous.x)/Display.ui.height*4.6f,Delta*3.f);
        if(Panning) Studio.pan(Delta*2.f);
        return;
    }
    auto& View=Session.game.view;
    if(!View.focus) return;
    float Delta=(Hud.mouse.y-Previous.y)/Display.ui.height;
    if(Dragging) View.rotate(-(Hud.mouse.x-Previous.x)/Display.ui.height*4.6f,Delta*3.1f);
    if(Panning) View.offset=FMath::Clamp(View.offset+Delta*View.range*1.5f,-1.3f,.57f);
}

bool FRingsideState::TypeAddress(const FInputKeyEventArgs& Args) {
    auto& View=Session.game.online;
    if(Session.game.panel!=fl::Lobby||View.step!=fl::OnlineView::Choosing||Args.IsGamepad()||Args.Event==IE_Released) return false;
    static const FKey Numbers[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    static const FKey Pad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
    const FString Name=Args.Key.ToString();
    FString Text;
    if(Args.Key==EKeys::BackSpace) {
        if(!View.address.empty()) View.address.pop_back();
        View.row=2;
        return true;
    }
    const bool Shortcut=Args.Viewport&&(Args.Viewport->KeyState(EKeys::LeftCommand)||Args.Viewport->KeyState(EKeys::RightCommand)||
        Args.Viewport->KeyState(EKeys::LeftControl)||Args.Viewport->KeyState(EKeys::RightControl));
    if(Shortcut) {
        if(Args.Key!=EKeys::V) return false;
        FPlatformApplicationMisc::ClipboardPaste(Text);
        View.address.clear();
    } else if(Args.Key==EKeys::Period||Args.Key==EKeys::Decimal) Text=TEXT(".");
    else if(Args.Key==EKeys::Hyphen) Text=TEXT("-");
    else if(Args.Key==EKeys::Semicolon) Text=TEXT(":");
    else if(Name.Len()==1&&FChar::IsAlpha(Name[0])) Text=Name.ToLower();
    else for(int32 Digit=0;Digit<10;++Digit) if(Args.Key==Numbers[Digit]||Args.Key==Pad[Digit]) Text=FString::FromInt(Digit);
    if(Text.IsEmpty()) return false;
    for(TCHAR Letter:Text) if((FChar::IsAlnum(Letter)&&Letter<128)||Letter=='.'||Letter=='-'||Letter==':')
        if(View.address.size()<64) View.address+=char(Letter);
    View.row=2;
    View.notice.clear();
    return true;
}

Menu FRingsideState::Selection(const fl::Pad& Pad,uint16 Push) const {
    const auto& Game=Session.game;
    const bool Sideways=Push&(fl::Left|fl::Right);
    if(!Push||(!Sideways&&Game.twoPlayers)) return Menu::None;
    return (Pad.player==1&&!Game.onePilot())==Sideways?Menu::SecondFighter:Menu::FirstFighter;
}

void FRingsideState::Sticks() {
    auto& Controls=Session.game.controls;
    for(auto& Pad:Controls.pads) {
        const uint16 Push=Pad.push();
        if(!Push||Session.game.panel!=fl::Select) continue;
        Controls.touch(Pad);
        Dispatch(Selection(Pad,Push));
    }
}

bool FRingsideState::Input(const FInputKeyEventArgs& Args) {
    if(TypeAddress(Args)) {Dirty=true;return true;}
    auto& Game=Session.game;
    bool Down=Args.Event!=IE_Released;
    bool InMenu=Game.panel!=fl::Play&&Game.panel!=fl::Stepping;
    auto Key=Args.Key;
    if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton) {
        if(Hud.mouse.x<0) return true;
        bool Left=Key==EKeys::LeftMouseButton;
        auto Item=Hud.pick(Hud.mouse);
        if(Game.panel==fl::Studio&&!Left) {
            Panning=Down&&Item.action==Menu::None&&Hud.mouse.x>fl::StudioReplay::sidebar;
            return true;
        }
        if(Game.panel==fl::Studio&&Left) {
            Seeking=Down&&Item.action==Menu::Timeline;
            Dragging=Down&&Item.action==Menu::None&&Hud.mouse.x>fl::StudioReplay::sidebar;
            if(Down) Dispatch(Item.action,Item.ticksBack);
            return true;
        }
        bool Orbit=Game.view.focus&&(!InMenu||Game.panel==fl::Pause)&&Item.action==Menu::None;
        (Left?Dragging:Panning)=Down&&Orbit;
        if(Left&&Down) {
            Dispatch(Item.action,Item.ticksBack);
        }
        return true;
    }
    if(Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown) {
        if(Game.panel==fl::Studio) {
            if(Down) Game.studio.magnify(Key==EKeys::MouseScrollUp?1.08f:1/1.08f);
            return true;
        }
        if(Down&&Game.view.focus) Game.view.zoom(Key==EKeys::MouseScrollUp?.086f:-.086f);
        return true;
    }
    const int Code=fl::findButton(TCHAR_TO_ANSI(*Key.ToString()));
    auto Bound=[&](int Button) {
        for(int Slot=0;Slot<Game.keyboardPlayers();++Slot) if(Game.controls.bindings.owner(Game.layout(Slot),Button)>=0) return true;
        return false;
    };
    const bool Fighting=!InMenu&&Code&&Code<fl::firstPadButton&&Bound(Code);
    if(Game.orbitKeys()&&Down&&!Fighting) {
        if(Key==EKeys::Left||Key==EKeys::Right) {Dispatch(Key==EKeys::Left?Menu::OrbitLeft:Menu::OrbitRight);return true;}
        if(Key==EKeys::Up||Key==EKeys::Down) {Dispatch(Key==EKeys::Up?Menu::TiltUp:Menu::TiltDown);return true;}
        if(Key==EKeys::R) {Dispatch(Menu::ResetView);return true;}
    }
    bool Adjusting=Game.panel==fl::Studio&&(Key==EKeys::Left||Key==EKeys::Right||Key==EKeys::W||Key==EKeys::A||
        Key==EKeys::S||Key==EKeys::D||Key==EKeys::Q||Key==EKeys::Z||Key==EKeys::Equals||Key==EKeys::Hyphen);
    if(Args.Event==IE_Repeat&&(Key==EKeys::Tab||Key==EKeys::F8||Key==EKeys::F7||Key==EKeys::Backslash||
       Key==EKeys::Gamepad_LeftThumbstick||Key==EKeys::Gamepad_RightThumbstick)) return true;
    if(Args.Event==IE_Repeat&&!Adjusting&&Key!=EKeys::Period&&Key!=EKeys::Comma) return false;
    auto& Controls=Game.controls;
    const bool Editing=Game.panel==fl::Setup;
    Dirty|=Editing;
    if(!Args.IsGamepad()) {
        if(Down) Controls.type(!InMenu&&Game.keyboardPlayers()>1&&Controls.bindings.owner(fl::SharedRight,Code)>=0);
        if(Editing&&Down) {
            if(Controls.edit.testing&&Key!=EKeys::Escape) {
                if(Code) Controls.keyboard.set(Code);
                return true;
            }
            if(Controls.edit.listening) {
                if(Key==EKeys::Escape) Dispatch(Menu::Cancel);
                else if(!fl::isPad(Game.editing())) {
                    Game.bind(Code);
                    KeepControls();
                }
                return true;
            }
            if(!Controls.edit.mapping&&(Key==EKeys::Q||Key==EKeys::E)) {Dispatch(Menu::SetupTab,Key==EKeys::E);return true;}
        }
        if(Game.panel==fl::Select&&Down) {
            const bool Letters=Key==EKeys::A||Key==EKeys::D;
            if(Letters||Key==EKeys::Left||Key==EKeys::Right) {Dispatch(Letters||!Game.twoPlayers?Menu::FirstFighter:Menu::SecondFighter);return true;}
            if(!Game.twoPlayers&&(Key==EKeys::W||Key==EKeys::S||Key==EKeys::Up||Key==EKeys::Down)) {Dispatch(Menu::SecondFighter);return true;}
        }
        auto Action=Key==EKeys::R&&(Game.canRetryFinish()||Game.practiceDone()||(Game.panel==fl::Play&&Game.practicing()&&!Fighting))?
            Menu::RetryFinish:Shortcut(Key,Game.panel);
        if(Down&&Action!=Menu::None&&(!Fighting||Action==Menu::RetryFinish)) {
            Dispatch(Action);
            return true;
        }
        if(!Code||(!Bound(Code)&&!Controls.keyboard[Code])) return false;
        Controls.keyboard.set(Code,Down&&!InMenu);
        Session.sample(Game.input(0),Game.input(1));
        return true;
    }
    int32 Device=Args.InputDevice.GetId();
    if(Device<0) return false;
    auto* Pad=Controls.find(Device);
    if(!Pad) {
        if(!Down||(Args.Event==IE_Axis&&FMath::Abs(Args.AmountDepressed)<.24f)) return false;
        const fl::Brand Brand=ConnectedPad(Args.InputDevice).Get(fl::Brand::Plain);
        Pad=Controls.claim(Device,Brand);
        if(!Pad) return false;
        Announce(Pad->player,Brand,"connected");
    }
    if(Down&&(Args.Event!=IE_Axis||FMath::Abs(Args.AmountDepressed)>.24f)) Controls.touch(*Pad);
    const uint16 Before=Controls.menu(*Pad);
    Menu Action=Menu::None;
    if(Key==EKeys::Gamepad_LeftX||Key==EKeys::Gamepad_LeftY) {
        (Key==EKeys::Gamepad_LeftX?Pad->x:Pad->y)=Down?Args.AmountDepressed:0.f;
        Pad->stick=fl::stickCommand(Pad->x,Pad->y,Pad->stick);
    } else if(Key==EKeys::Gamepad_Special_Right) Action=Menu::Pause;
    else if(Key==EKeys::Gamepad_Special_Left) Action=Menu::Reset;
    else if(Code>=fl::firstPadButton) Pad->held.set(Code,Down);
    else return false;
    if(Editing&&(Controls.edit.testing||Controls.edit.listening)) {
        if(!Down) return true;
        if(Action==Menu::Pause) Dispatch(Menu::Cancel);
        else if(Controls.edit.listening&&Code&&fl::isPad(Game.editing())) {
            if(Pad->player==Controls.edit.player) Game.bind(Code);
            else Controls.edit.notice=Controls.edit.player?"That is not Player 2's controller.":"That is not Player 1's controller.";
            KeepControls();
        }
        return true;
    }
    const auto& Table=Controls.bindings;
    const fl::Layout Layout=!Game.onePilot()&&Pad->player==1?fl::SecondPad:fl::FirstPad;
    if(Code&&(InMenu||Table.owner(Layout,Code)<0)) {
        if(Key==EKeys::Gamepad_LeftThumbstick) Action=(Game.panel==fl::Title||Game.panel==fl::Select)?Menu::OpenCapture:Menu::Capture;
        if(Key==EKeys::Gamepad_RightThumbstick) Action=Menu::OpenCapture;
    }
    const uint16 Edge=Controls.menu(*Pad)&~Before;
    if(Editing&&(Edge&(fl::Guard|fl::Throw))) {
        Dispatch(Menu::SetupTab,bool(Edge&fl::Guard));
        Action=Menu::None;
    } else if(Game.panel==fl::Select&&(Edge&fl::directions)) {
        if(Code>=fl::firstPadButton) Action=Selection(*Pad,Edge);
    } else if((Game.canRetryFinish()||(!InMenu&&Game.practiceDone()))&&(Edge&fl::Jab)) Action=Menu::RetryFinish;
    else if((InMenu||Game.complete()||Game.practiceDone()||Game.online.leaving)&&(Edge&fl::Low)) Action=Menu::Accept;
    else if((InMenu||Game.online.leaving)&&(Edge&fl::Kick)) Action=Menu::Cancel;
    else if(Game.panel==fl::Title&&(Edge&fl::Cross)) Action=Menu::Online;
    else if(Game.panel==fl::Title&&(Edge&fl::Jab)) Action=Menu::Setup;
    else if(Game.panel==fl::Title&&(Edge&fl::Left)) Action=Menu::OnePlayer;
    else if(Game.panel==fl::Title&&(Edge&fl::Right)) Action=Menu::TwoPlayers;
    else if(InMenu&&(Edge&fl::Left)) Action=Menu::Left;
    else if(InMenu&&(Edge&fl::Right)) Action=Menu::Right;
    else if(InMenu&&(Edge&fl::Far)) Action=Menu::Up;
    else if(InMenu&&(Edge&fl::Near)) Action=Menu::Down;
    Session.sample(Session.game.input(0),Session.game.input(1));
    if(Down) Dispatch(Action);
    return true;
}
