#include "Ringside.h"
#include "HAL/PlatformApplicationMisc.h"
#include "RingsideState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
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

FString StudioPresetPath() {
    if(FParse::Param(FCommandLine::Get(),TEXT("IsolatedCaptures"))) return FPaths::ProjectSavedDir()/TEXT("Studio-v1.txt");
    return FPaths::Combine(FPlatformProcess::UserSettingsDir(),TEXT("Combate/Studio-v1.txt"));
}

void StudioPreset(fl::StudioReplay& Studio,bool Save) {
    FString Text;
    if(Save) {
        for(int Value:Studio.draft.value) Text+=FString::FromInt(Value)+TEXT(" ");
        bool Written=FFileHelper::SaveStringToFile(Text,*StudioPresetPath());
        Studio.notice=Written?"Preset saved on this device":"Could not save preset";
        return;
    }
    Studio.hasPreset=false;
    if(!FFileHelper::LoadFileToString(Text,*StudioPresetPath())) return;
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

Menu Shortcut(FKey Key,fl::Panel Panel) {
    if(Key==EKeys::Tab||Key==EKeys::F8) return (Panel==fl::Title||Panel==fl::Select)?Menu::OpenCapture:Menu::Capture;
    if(Key==EKeys::Backslash||Key==EKeys::F7) return Menu::OpenCapture;
    if(Panel==fl::Title) {
        if(Key==EKeys::T) return Menu::FirstExchange;
        if(Key==EKeys::O) return Menu::Online;
        if(Key==EKeys::Left||Key==EKeys::A) return Menu::OnePlayer;
        if(Key==EKeys::Right||Key==EKeys::D) return Menu::TwoPlayers;
        if(Key==EKeys::W) return Menu::Up;
        if(Key==EKeys::S) return Menu::Down;
    }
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
    if(!Match||State!=EInputDeviceConnectionState::Disconnected) return;
    for(int32 Slot=0;Slot<2;++Slot) if(Match->Devices[Slot]==Device.GetId()) {
        Match->Devices[Slot]=-1;
        Match->Blur();
    }
}

void FRingsideState::Blur() {
#if PLATFORM_MAC && !WITH_EDITOR
    if(WindowPointer) WindowPointer->Clear();
#endif
    Dragging=Panning=Seeking=false;
    Hud.mouse={-1,-1};
    for(int Slot=0;Slot<2;++Slot) {
        Keyboard[Slot]=Stick[Slot]=Buttons[Slot]=0;
        TriggerGuard[Slot]=false;
        Axes[Slot]=FVector2f::ZeroVector;
    }
    Session.sample(0,0);
    Session.clear();
    if(Session.game.panel==fl::Play&&!Link.Active()) Dispatch(Menu::Pause);
}

uint16 FRingsideState::Keys(int32 Slot) const {
    int32 Pad=Slot^int(Session.game.padSwap);
    uint16 Digital=Keyboard[Slot]|Buttons[Pad];
    if(TriggerGuard[Pad]) Digital|=fl::Guard;
    return Digital|((Digital&fl::directions)?Stick[Pad]&fl::directions:Stick[Pad]);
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
        Keyboard[0]=Keyboard[1]=0;
        Session.sample(Keys(0),Keys(1));
        Session.clear();
    }
    if(Action==Menu::PadSide) {
        Buttons[0]&=~fl::attacks;
        Buttons[1]&=~fl::attacks;
        Session.sample(Keys(0),Keys(1));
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
    if(Game.orbitKeys()&&Down) {
        if(Key==EKeys::Left||Key==EKeys::Right) {Dispatch(Key==EKeys::Left?Menu::OrbitLeft:Menu::OrbitRight);return true;}
        if(Key==EKeys::Up||Key==EKeys::Down) {Dispatch(Key==EKeys::Up?Menu::TiltUp:Menu::TiltDown);return true;}
        if(Key==EKeys::R) {Dispatch(Menu::ResetView);return true;}
    }
    bool Adjusting=Game.panel==fl::Studio&&(Key==EKeys::Left||Key==EKeys::Right||Key==EKeys::W||Key==EKeys::A||
        Key==EKeys::S||Key==EKeys::D||Key==EKeys::Q||Key==EKeys::Z||Key==EKeys::Equals||Key==EKeys::Hyphen);
    if(Args.Event==IE_Repeat&&(Key==EKeys::Tab||Key==EKeys::F8||Key==EKeys::F7||Key==EKeys::Backslash||
       Key==EKeys::Gamepad_LeftThumbstick||Key==EKeys::Gamepad_RightThumbstick)) return true;
    if(Args.Event==IE_Repeat&&!Adjusting&&Key!=EKeys::Period&&Key!=EKeys::Comma) return false;
    if(!Args.IsGamepad()) {
        static const auto Mapping=fl::keyboardMap(EKeys::Left,EKeys::Right,EKeys::Up,EKeys::Down,
            EKeys::SpaceBar,EKeys::LeftShift,EKeys::RightShift,[](const char *Name){return FKey(FName(ANSI_TO_TCHAR(Name)));});
        if(Key==EKeys::Semicolon) Key=EKeys::RightShift;
        if(Game.panel==fl::Select&&Down) {
            if(Key==EKeys::A||Key==EKeys::D) {Dispatch(Menu::FirstFighter);return true;}
            if(Key==EKeys::Left||Key==EKeys::Right) {Dispatch(Menu::SecondFighter);return true;}
        }
        auto Action=Key==EKeys::R&&(Game.canRetryFinish()||(Game.panel==fl::Play&&Game.practicing()))?
            Menu::RetryFinish:Shortcut(Key,Game.panel);
        if(Down&&Action!=Menu::None) {
            Dispatch(Action);
            return true;
        }
        for(int Slot=0;Slot<Game.keyboardPlayers();++Slot) for(int Bit=0;Bit<11;++Bit) if(Key==Mapping[Game.layout(Slot)][Bit]) {
            if(Down&&InMenu) return true;
            if(Down) Keyboard[Slot]|=1<<Bit;
            else Keyboard[Slot]&=~(1<<Bit);
            Session.sample(Keys(0),Keys(1));
            return true;
        }
        return false;
    }
    int32 Device=Args.InputDevice.GetId();
    if(Device<0) return false;
    int Slot=Devices[0]==Device?0:Devices[1]==Device?1:-1;
    if(Slot<0) {
        if(!Down||(Args.Event==IE_Axis&&FMath::Abs(Args.AmountDepressed)<.24f)) return false;
        Slot=Devices[0]<0?0:Devices[1]<0?1:-1;
        if(Slot<0) return false;
        Devices[Slot]=Device;
    }
    uint16 Before=Stick[Slot]|Buttons[Slot];
    Menu Action=Menu::None;
    if(Key==EKeys::Gamepad_LeftX||Key==EKeys::Gamepad_LeftY) {
        auto& Axis=Axes[Slot];
        (Key==EKeys::Gamepad_LeftX?Axis.X:Axis.Y)=Down?Args.AmountDepressed:0.f;
        Stick[Slot]=fl::stickCommand(Axis.X,Axis.Y,Stick[Slot]);
    } else if(Key==EKeys::Gamepad_LeftThumbstick) Action=(Game.panel==fl::Title||Game.panel==fl::Select)?Menu::OpenCapture:Menu::Capture;
    else if(Key==EKeys::Gamepad_RightThumbstick) Action=Menu::OpenCapture;
    else if(Key==EKeys::Gamepad_Special_Right) Action=Menu::Pause;
    else if(Key==EKeys::Gamepad_Special_Left) Action=Menu::Reset;
    else if(Key==EKeys::Gamepad_RightTrigger) TriggerGuard[Slot]=Down;
    else {
        static const FKey Pad[]={EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
            EKeys::Gamepad_RightShoulder,EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,
            EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_LeftShoulder};
        int Bit=0;
        while(Bit<11&&Pad[Bit]!=Key) ++Bit;
        if(Bit==11) return false;
        if(Down) Buttons[Slot]|=1<<Bit;
        else Buttons[Slot]&=~(1<<Bit);
    }
    uint16 Edge=(Buttons[Slot]|Stick[Slot])&~Before;
    if(Game.panel==fl::Select&&(Edge&(fl::Left|fl::Right|fl::Throw))) {
        bool Second=(Slot!=int(Game.padSwap))!=bool(Edge&fl::Throw);
        Action=Second?Menu::SecondFighter:Menu::FirstFighter;
    } else if((Game.canRetryFinish()||(!InMenu&&Game.practiceDone()))&&(Edge&fl::Jab)) Action=Menu::RetryFinish;
    else if((InMenu||Game.complete()||Game.practiceDone()||Game.online.leaving)&&(Edge&fl::Low)) Action=Menu::Accept;
    else if((InMenu||Game.online.leaving)&&(Edge&fl::Kick)) Action=Menu::Cancel;
    else if(Game.panel==fl::Title&&(Edge&fl::Cross)) Action=Menu::Online;
    else if(Game.panel==fl::Title&&(Edge&fl::Left)) Action=Menu::OnePlayer;
    else if(Game.panel==fl::Title&&(Edge&fl::Right)) Action=Menu::TwoPlayers;
    else if(InMenu&&(Edge&fl::Left)) Action=Menu::Left;
    else if(InMenu&&(Edge&fl::Right)) Action=Menu::Right;
    else if(InMenu&&(Edge&fl::Far)) Action=Menu::Up;
    else if(InMenu&&(Edge&fl::Near)) Action=Menu::Down;
    Session.sample(Keys(0),Keys(1));
    if(Down) Dispatch(Action);
    return true;
}
