#pragma once
#include "Math.hpp"
#include "InputBuffer.hpp"
#include <array>
#include <cstdio>

namespace fl {
constexpr int ticksPerSecond = 60, slices = 4;
constexpr float stepTime = 1.f / (ticksPerSecond*slices), ringRadius = 4.55f;
constexpr float gravity=9.81f;
enum Command : uint16_t {
    Left=1, Right=2, Far=4, Near=8, Guard=16, Duck=32,
    Jab=64, Cross=128, Low=256, Kick=512, Throw=1024
};
constexpr int attacks=Jab|Cross|Low|Kick|Throw;
constexpr bool pivotThrow(Move action) {return action==Turn||action==ShoulderThrow;}
constexpr bool isCross(Move action) {return action==Drive||action==BodyCross;}
constexpr bool leadHand(Move action) {return action==Lead||action==Hook;}
constexpr bool isPunch(Move action) {return leadHand(action)||isCross(action);}
constexpr bool linearKick(Move action) {return action==Push||action==ShortKnee;}
constexpr bool isKick(Move action) {return action==Chop||action==Round||linearKick(action);}
Move readMove(uint16_t press,uint16_t input,bool facesRight);
using Action = MoveDef;
struct MoveTableProxy {
    const MoveDef &operator[](int index) const { return moveDef(Move(index)); }
};
inline constexpr MoveTableProxy moves{};
enum Route { Unlinked, FirstJab, DoubleJab, OneTwo, OneOneTwo, OneTwoOne };
struct PunchStep {
    const char *label;
    Move move;
    int startup,hitstun;
    float force;
    Route jab=Unlinked,cross=Unlinked;
};
constexpr PunchStep boxing[]={
    {"",Idle,0,0,1}, {"1",Lead,9,15,.62f,DoubleJab,OneTwo},
    {"1-1",Lead,8,12,.65f,Unlinked,OneOneTwo}, {"1-2",Drive,10,10,.29f,OneTwoOne},
    {"1-1-2",Drive,11,21,.34f}, {"1-2-1",Lead,8,14,.49f}
};
struct StringInput {
    static constexpr int earliest=4,latest=10;
    Route route=Unlinked,next=Unlinked,finish=Unlinked;
    int contact=-1;
    bool queue(Move request,int age);
    bool ready(int age) const {return next!=Unlinked&&contact>=0&&age-contact>=earliest&&age-contact<=latest;}
};
struct Athlete {
    const char *name;
    float kg, height, speed, lead, toughness;
    int delay;
};
constexpr Athlete athletes[2]={{"Fighter 01",72,1.77f,2.42f,1,.96f,0},{"02",92,1.89f,2.01f,-1,1.08f,2}};
enum Bone {
    Root, Waist, Chest, Neck, Head,
    Shoulder, Elbow, Wrist, Hip, Knee, Ankle,
    RShoulder, RElbow, RWrist, RHip, RKnee, RAnkle, BoneCount
};
constexpr int sideStride=RShoulder-Shoulder;
constexpr int skinCount=115,handSegments=22;
using Joints = std::array<Vec, BoneCount>;
using ContactHull=std::array<Vec,64>;
struct Rig {
    Joints bind;
    Vec eyeLine,palm[2];
    Vec skeleton[skinCount],curl[2][handSegments];
    ContactHull face,fists[2],shoes[2];
    float span(int first,int second) const { return length(bind[first]-bind[second]); }
    Vec handAxis(int side) const { return side?skeleton[52]-skeleton[42]:skeleton[88]-skeleton[78]; }
    float faceScale() const {return eyeLine.y/.09056f;}
    Vec eye(int side) const {return eyeLine+Vec{side?-.033f:.033f,-.0026f,.019f}*faceScale();}
};
static_assert(sizeof(Rig)==499*sizeof(Vec));
struct Pose {
    Joints at;
    std::array<Basis,BoneCount> rotation;
    float expansion=0;
    float grip[2]={.91f,.91f};
    Vec knuckles[2];
    Vec chin() const { return at[Head]+rotation[Head]*Vec{0,.05f,.044f}; }
    Vec fist(int side) const { return at[Wrist+side]+knuckles[side?1:0]; }
};
struct Capsule { Vec from, to; float radius; };
enum Region { Skull, Torso, Base, None };
enum Site {
    Crown, Jaw, Cervical, Ribs, Spine, Pelvis,
    LShoulder, LUpper, LElbow, LForearm, LWrist, LHand, LThigh, LKnee, LShin, LAnkle, LFoot,
    RightShoulder, RightUpper, RightElbow, RightForearm, RightWrist, RightHand, RightThigh, RightKnee, RightShin, RightAnkle, RightFoot,
    LeftEye, RightEye, SiteCount
};
constexpr bool eyeSite(Site site) {return site==LeftEye||site==RightEye;}
constexpr Site sideSite(Site left,int side) { return Site(left+(side?RightShoulder-LShoulder:0)); }
extern const char *const siteNames[SiteCount];
struct Body {
    std::array<float,SiteCount> trauma{};
    float adrenaline=0, pain=0;
    int surge=0;
    Site recent=SiteCount;
    void load(Site site,float amount);
    void stress(float amount);
    void tick();
    float felt() const { return pain*(1-.76f*adrenaline); }
    float peak(Site first,Site last) const;
    float arm(int side) const { return peak(sideSite(LShoulder,side),sideSite(LHand,side)); }
    float leg(int side) const { return peak(sideSite(LThigh,side),sideSite(LFoot,side)); }
    float legs() const { return std::max(leg(0),leg(sideStride)); }
    bool visionLost() const {return trauma[LeftEye]>=100||trauma[RightEye]>=100;}
    bool stopped() const;
    bool can(Move action,int lead) const;
    float power(Move action,int lead) const;
};
enum class Collapse { None, Leg, Fold };
struct Doll {
    Collapse collapse=Collapse::None;
    int weakSide=0;
    Move thrownBy=Idle;
    float landingDamage=0,brace=0;
    Vec center,velocity,heading,aim;
    Vec shoes[2],hands[2],shoeSpeed[2],handSpeed[2];
    unsigned landed=0;
    bool active=false,pinUsed=false;
    float timer=0,ground=-1,angle=0,angularSpeed=0,roll=0;
    float rollTime=-1,rollSign=0;
    Vec escape,braceFacing;
    bool canRoll() const {return active&&ground>=0&&ground<.48f&&rollTime<0;}
    Pose start;
};
enum Phase { Free, Windup, Live, Return, Stunned, Shield, Crouched, Falling, Held, Finished };
enum class FighterState : uint8_t {
    Neutral, Walk, Crouch, Guard,
    DashForward, DashBack, Sidestep,
    Startup, Active, Recovery,
    Blockstun, Hitstun, CounterStagger, GuardCrush,
    Clinch, Throw, Knockdown, Wakeup, Pin, KO
};
const char *fighterStateName(FighterState state);
struct FootPlant {
    Vec position,heading,origin,destination,startHeading,endHeading;
    float phase=1,duration=0,rise=0;
    bool grounded() const {return phase>=1;}
};
struct Stain {
    Vec origin,normal,trail;
    float volume=0;
    int frame=0;
};
struct Bleed {
    float supply=0,bead=0;
    Vec velocity;
};
struct Reaction {
    Vec bend,spin;
    float release=0;
    void advance();
    void apply(Pose &pose) const;
};
struct Fighter {
    Body body;
    StringInput punches;
    Reaction reaction;
    std::array<Stain,12> stains{};
    std::array<Bleed,3> cuts{};
    int id=0;
    Vec pos, velocity, forward=right, aim,contactPoint,contactKnee,contactElbow,shinCarry;
    Basis contactShoe;
    Vec freeClinchElbow,freeClinchWrist;
    FootPlant feet[2];
    float stepDistance=0,moveRange=0,contactAge=-1,reactionAge=100;
    float kneeRelease=0,clinchReach=0,tripTurn=0;
    static constexpr int tripFoldFrames=9;
    int tripFoldTicks=0;
    float tripFoldDepth=0,tripFoldAcross=0;
    float stepPhase=0, walking=0, duck=0, block=0, legCheck=0, vitality=100, balance=100;
    float twist=0, recoil=0, stumble=0, lean=0, movePower=1;
    float breathPhase=0,neckSnap=0,swayBack=0;
    int stateAge=0, stun=0, stunTotal=0, guardStun=0, regen=0, buffer=0;
    Move move=Idle, pending=Idle, interruptedMove=Idle;
    uint16_t input=0,pressed=0;
    InputBuffer inputBuf;
    FighterState state=FighterState::Neutral;
    int fsmAge=0, dashTimer=0, dashDir=0, stepTimer=0, stepDir=0, counterStaggerTimer=0;
    HitReaction lastReaction=HitReaction::None;
    bool connected=false, guarding=false, wasCounter=false,fromClinch=false,shoeObstructed=false,earlyKneePlant=false,recoverPushPivot=false;
    Doll doll;
    Pose pose,interrupted;
    void face(Vec offset,float maxTurn);
    void plant(float gap,bool reset=false,bool holdLead=false);
    void interrupt();
    const Athlete &stats() const { return athletes[id]; }
    bool judoka() const {return id==0;}
    int leadSide() const { return stats().lead>0 ? 0 : sideStride; }
    bool isDashing() const { return dashTimer>0; }
    bool isSidestepping() const { return stepTimer>0; }
    bool isHoming() const {
        if(move==Idle) return false;
        const MoveDef &d=moveDef(move);
        return d.hasFlag(MF_Homing)&&d.trackingWindow.contains(stateAge);
    }
    bool isCrushingHigh() const {
        if(move==Idle) return false;
        const MoveDef &d=moveDef(move);
        return d.hasFlag(MF_HighCrush)&&d.evadeWindow.contains(stateAge);
    }
    bool isCrushingLow() const {
        if(move==Idle) return false;
        const MoveDef &d=moveDef(move);
        return d.hasFlag(MF_LowCrush)&&d.evadeWindow.contains(stateAge);
    }
    bool inCancelWindow() const {
        if(move==Idle||!connected||contactAge<0) return false;
        return moveDef(move).cancelWindow.contains(stateAge-int(contactAge));
    }
    int start(Move action) const {
        const auto &step=boxing[punches.route];
        int base=(punches.route>FirstJab&&step.move==action)?step.startup:moveDef(action).startup;
        return base+stats().delay;
    }
    int duration(Move action) const { return start(action)+moves[action].active+moves[action].recovery; }
    int remaining() const { return move==Idle ? std::max(stun,guardStun) : duration(move)-stateAge; }
    Phase phaseAt(int age) const;
    Phase phase() const { return phaseAt(stateAge); }
    Phase visiblePhase() const { return phaseAt(stateAge-1); }
};
enum Result { Quiet, Miss, Hit, Blocked, Crushed, Counter, Broken, Thrown, Knockout, Grabbed, Pinned, Released };
struct Impact {
    Result result=Quiet;
    Move move=Idle;
    Region region=None;
    int attacker=0, frame=0, advantage=0;
    float damage=0, impulse=0;
    Vec point;
    Site site=SiteCount;
    float fraction=1;
    Route route=Unlinked;
    int stunFrames=0,hits=0,gap=-1;
    float totalDamage=0;
    bool trap=false;
    Vec travel{};
    int strikingPart=-1,guardPart=-1;
    bool shoe=false;
    HitReaction reaction=HitReaction::None;
    bool counterStagger=false;
};
struct Drop {
    Vec position,velocity;
    float radius=0;
    int frame=0;
};
struct Tie {
    static constexpr int escapeFrames=8,holdFrames=21,releaseStun=17,choiceFrames=46;
    Move choice=Idle;
    int owner=-1, age=0;
    Move move=Idle;
    Vec anchor, direction, priorRoot,priorShoes[2],priorWrists[2];
    Vec origin[2],heading[2],soles[2][2],entryVelocity[2];
    int duration() const {return move==Clinch?choiceFrames:move==FootSweep?18:move==ShoulderThrow?51:holdFrames;}
    float motionAge(float time) const {
        if(move==ShoulderThrow) return time*holdFrames/duration();
        if(time<=escapeFrames||move==Clinch||duration()==holdFrames) return time;
        return escapeFrames+(time-escapeFrames)*(holdFrames-escapeFrames)/(duration()-escapeFrames);
    }
};
struct Pin {
    static constexpr int entry=22,loose=54,limit=114,bridgeFrames=18;
    static constexpr float postCost=10;
    int owner=-1,age=0,lane=0,bridgeAge=0,releasing=0;
    bool escaping=false,posted=false;
    float pressure=0,bridge=0;
    Vec origin,destination,heading;
};
struct Fight {
    Fighter player[2];
    std::array<Drop,96> drops{};
    int nextDrop=0;
    bool flowing=false,cosmetic=true;
    uint64_t revision=0;
    void react(const Impact &hit);
    void advanceDrops(const std::array<Pose,2> &before);
    const Rig *rigs=nullptr;
    int frame=0, freeze=0, winner=-1, finishAge=0, serial=0;
    Impact last,trade,lastContact;
    Tie tie;
    int gripAge=0;
    Pin pin;
    bool canPin(int index) const;
    void groundInput();
    void advancePin();
    Pose pinPose(float age) const;
    Pose pinDefense(float age) const;
    Vec axis=right;
    void reset(const Rig *models, float distance=1.57f, bool swapped=false);
    void tick(uint16_t first,uint16_t second);
    void timeout();
    float separation() const { return length(player[0].pos-player[1].pos); }
    Pose animate(int index,float fraction) const;
    void shoulderGrip(const Pose (&previous)[2],float age);
    void turnLift(float age);
    void updateKneeRelease(int index,Vec kneeStart);
    void clearKneeHands(int index,const Pose &previous);
    void guideClinchHand(int index,float age);
    void updateTripTurn(int index);
    void guideTripLeg(int index,float fraction);
    Pose displayPose(int index) const;
    void alignGaze();
    void fall(int index,Vec impulse,Move thrownBy=Idle);
    void solveDoll(int index,Vec opponent,int slice);
    void landHands(int index,const Pose &before);
    void report(Impact impact);
    void checkFinish();
    bool visionStop() const {return winner>=0&&((player[0].body.visionLost()&&player[0].vitality>0)||(player[1].body.visionLost()&&player[1].vitality>0));}
};
std::array<Capsule,10> targets(const Fighter &fighter,const Pose &pose);
Vec tip(const Fighter &fighter,const Pose &pose);
Capsule strikingLeg(const Fighter &fighter,const Pose &pose);
float tipRadius(Move move);
void rotateLimbs(Pose &pose,const Rig &rig);
}
