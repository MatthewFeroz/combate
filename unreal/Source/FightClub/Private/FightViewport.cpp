#include "Ringside.h"
#include "RingsideState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace {
using Menu=fl::Menu;
FRingsideState* FindFight(UWorld* World) {
    auto* Player=World?World->GetFirstPlayerController():nullptr;
    auto* Arena=Player?Cast<ARingsideArena>(Player->GetPawn()):nullptr;
    return Arena?Arena->GetMatch():nullptr;
}

Menu Shortcut(FKey Key,fl::Panel Panel) {
    if(Panel==fl::Title) {
        if(Key==EKeys::Left||Key==EKeys::A) return Menu::OnePlayer;
        if(Key==EKeys::Right||Key==EKeys::D) return Menu::TwoPlayers;
        if(Key==EKeys::W) return Menu::Up;
        if(Key==EKeys::S) return Menu::Down;
    }
    if(Panel==fl::Pause) {
        if(Key==EKeys::Left) return Menu::Left;
        if(Key==EKeys::Right) return Menu::Right;
    }
    if(Panel!=fl::Play&&Panel!=fl::Stepping) {
        if(Key==EKeys::Up) return Menu::Up;
        if(Key==EKeys::Down) return Menu::Down;
    }
    static const TPair<FKey,Menu> Commands[]={
        {EKeys::One,Menu::Training},{EKeys::Two,Menu::Local},{EKeys::Three,Menu::Cpu},
        {EKeys::Four,Menu::Orbit},{EKeys::Five,Menu::Clay},{EKeys::Six,Menu::Catch},
        {EKeys::Seven,Menu::Study},{EKeys::Eight,Menu::Meter},{EKeys::Equals,Menu::ZoomIn},
        {EKeys::Hyphen,Menu::ZoomOut},{EKeys::H,Menu::Controls},{EKeys::Slash,Menu::Controls},
        {EKeys::Escape,Menu::Pause},{EKeys::Enter,Menu::Accept},{EKeys::T,Menu::Reset},
        {EKeys::Q,Menu::Swap},{EKeys::Y,Menu::Dummy},
        {EKeys::C,Menu::Record},{EKeys::X,Menu::Slow},{EKeys::Period,Menu::Step},
        {EKeys::Comma,Menu::Previous},{EKeys::E,Menu::Volumes},{EKeys::P,Menu::PadSide},
        {EKeys::Z,Menu::Hud},{EKeys::O,Menu::Mute},{EKeys::LeftBracket,Menu::Closer},
        {EKeys::RightBracket,Menu::Farther}
    };
    for(auto& Binding:Commands) if(Key==Binding.Key) return Binding.Value;
    return Menu::None;
}
}

bool UFightViewport::InputKey(const FInputKeyEventArgs& Args) {
    auto* State=FindFight(GetWorld());
    if(State&&(Args.Key==EKeys::LeftMouseButton||Args.Key==EKeys::RightMouseButton)) State->Pointer(this);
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
    Dragging=Panning=false;
    for(int Slot=0;Slot<2;++Slot) {
        Keyboard[Slot]=Stick[Slot]=Buttons[Slot]=0;
        Axes[Slot]=FVector2f::ZeroVector;
    }
    Session.sample(0,0);
    Session.clear();
    if(Session.game.panel==fl::Play) Dispatch(Menu::Pause);
}

uint16 FRingsideState::Keys(int32 Slot) const {
    int32 Pad=Slot^int(Session.game.padSwap);
    uint16 Digital=Keyboard[Slot]|Buttons[Pad];
    return Digital|((Digital&fl::directions)?Stick[Pad]&fl::directions:Stick[Pad]);
}

void FRingsideState::Dispatch(Menu Action,int32 Back) {
    if(Action==Menu::None) return;
    int32 Available=Session.game.available;
    bool Shared=Session.game.twoPlayers;
    Session.command(Action,Back);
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

void FRingsideState::Pointer(UGameViewportClient* Client) {
    FVector2D Mouse,Size;
    if(!Client||!Client->GetMousePosition(Mouse)) return;
    Client->GetViewportSize(Size);
    if(Size.X<=0||Size.Y<=0) return;
    auto Previous=Hud.mouse;
    Hud.mouse={float(Mouse.X/Size.X*Display.ui.width),float(Mouse.Y/Size.Y*Display.ui.height)};
    auto& View=Session.game.view;
    if(!View.focus) return;
    float Delta=(Hud.mouse.y-Previous.y)/Display.ui.height;
    if(Dragging) {
        View.azimuth-=(Hud.mouse.x-Previous.x)/Display.ui.height*4.6f;
        View.elevation=FMath::Clamp(View.elevation+Delta*3.1f,-.82f,1.32f);
    }
    if(Panning) View.offset=FMath::Clamp(View.offset+Delta*View.range*1.5f,-1.3f,.57f);
}

bool FRingsideState::Input(const FInputKeyEventArgs& Args) {
    auto& Game=Session.game;
    bool Down=Args.Event!=IE_Released;
    bool InMenu=Game.panel!=fl::Play&&Game.panel!=fl::Stepping;
    auto Key=Args.Key;
    if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton) {
        bool Left=Key==EKeys::LeftMouseButton;
        auto Item=Hud.pick(Hud.mouse);
        bool Orbit=Game.view.focus&&(!InMenu||Game.panel==fl::Pause)&&Item.action==Menu::None;
        (Left?Dragging:Panning)=Down&&Orbit;
        if(Left&&Down) {
            Dispatch(Item.action,Item.ticksBack);
        }
        return true;
    }
    if(Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown) {
        if(Down&&Game.view.focus) Game.view.zoom(Key==EKeys::MouseScrollUp?.086f:-.086f);
        return true;
    }
    if(Args.Event==IE_Repeat&&Key!=EKeys::Period&&Key!=EKeys::Comma) return false;
    if(!Args.IsGamepad()) {
        static const auto Mapping=fl::keyboardMap(EKeys::Left,EKeys::Right,EKeys::Up,EKeys::Down,
            EKeys::SpaceBar,EKeys::LeftShift,EKeys::RightShift,[](const char *Name){return FKey(FName(ANSI_TO_TCHAR(Name)));});
        if(Key==EKeys::Semicolon) Key=EKeys::RightShift;
        if(Game.panel==fl::Select&&Down) {
            if(Key==EKeys::A||Key==EKeys::D) {Dispatch(Menu::FirstFighter);return true;}
            if(Key==EKeys::Left||Key==EKeys::Right) {Dispatch(Menu::SecondFighter);return true;}
        }
        auto Action=Shortcut(Key,Game.panel);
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
    } else if(Key==EKeys::Gamepad_Special_Right) Action=Menu::Pause;
    else if(Key==EKeys::Gamepad_Special_Left) Action=Menu::Reset;
    else {
        static const FKey Pad[]={EKeys::Gamepad_DPad_Left,EKeys::Gamepad_DPad_Right,EKeys::Gamepad_DPad_Up,EKeys::Gamepad_DPad_Down,
            EKeys::Gamepad_RightShoulder,EKeys::Gamepad_LeftTrigger,EKeys::Gamepad_FaceButton_Left,EKeys::Gamepad_FaceButton_Top,
            EKeys::Gamepad_FaceButton_Bottom,EKeys::Gamepad_FaceButton_Right,EKeys::Gamepad_LeftShoulder};
        if(Key==EKeys::Gamepad_RightTrigger) Key=EKeys::Gamepad_RightShoulder;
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
    } else if((InMenu||Game.complete())&&(Edge&fl::Low)) Action=Menu::Accept;
    else if(InMenu&&(Edge&fl::Kick)) Action=Menu::Cancel;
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
