#pragma once
#include "Math.hpp"
#include <array>
#include <cstdio>

namespace fl {
constexpr int ticksPerSecond = 60, slices = 4;
constexpr float stepTime = 1.f / (ticksPerSecond*slices), ringRadius = 4.55f;
enum Command : uint16_t {
    Left=1, Right=2, Far=4, Near=8, Guard=16, Duck=32,
    Jab=64, Cross=128, Low=256, Kick=512, Throw=1024
};
constexpr int attacks=Jab|Cross|Low|Kick|Throw;
enum Move { Idle, Lead, Drive, BodyCross, Chop, Round, Push, ShortKnee, Trip, Turn, Clinch, MoveCount };
constexpr bool isCross(Move action) {return action==Drive||action==BodyCross;}
constexpr bool isPunch(Move action) {return action==Lead||isCross(action);}
constexpr bool linearKick(Move action) {return action==Push||action==ShortKnee;}
constexpr bool isKick(Move action) {return action==Chop||action==Round||linearKick(action);}
Move readMove(uint16_t press,uint16_t input,bool facesRight);
enum Height { High, Mid, LowLine, Grab };
struct Action {
    const char *name;
    Height height;
    int startup, active, recovery;
    float step, mass, cost;
    int total() const { return startup+active+recovery; }
};
constexpr Action moves[MoveCount] = {
    {"Neutral",High,0,0,0,0,0,0}, {"Jab",High,9,3,12,.115f,.054f,4},
    {"Cross",High,16,4,21,.235f,.128f,12}, {"Body cross",Mid,16,4,21,.204f,.108f,11},
    {"Low kick",LowLine,14,5,20,.10f,.094f,10},
    {"Body kick",Mid,21,5,25,.15f,.14f,15}, {"Push kick",Mid,17,5,21,.195f,.092f,11},
    {"Short knee",Mid,11,4,17,.082f,.115f,9}, {"Inside trip",Grab,11,3,23,.115f,0,10},
    {"Turn throw",Grab,14,3,26,.08f,0,13}, {"Clinch",Grab,10,4,19,.17f,0,7}
};
struct Athlete {
    const char *name;
    float kg, height, speed, lead, toughness;
    int delay;
};
constexpr Athlete athletes[2]={{"01",72,1.77f,2.42f,1,.96f,0},{"02",92,1.89f,2.01f,-1,1.08f,2}};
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
    RightShoulder, RightUpper, RightElbow, RightForearm, RightWrist, RightHand, RightThigh, RightKnee, RightShin, RightAnkle, RightFoot, SiteCount
};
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
    bool stopped() const;
    bool can(Move action,int lead) const;
    float power(Move action,int lead) const;
};
struct Doll {
    Vec center,velocity,heading,aim;
    Vec shoes[2],hands[2],shoeSpeed[2],handSpeed[2];
    unsigned landed=0;
    bool active=false;
    float timer=0,ground=-1,angle=0,angularSpeed=0,roll=0;
    float rollTime=-1,rollSign=0;
    Vec escape;
    bool canRoll() const {return active&&ground>=0&&ground<.48f&&rollTime<0;}
    Pose start;
};
enum Phase { Free, Windup, Live, Return, Stunned, Shield, Crouched, Falling, Held, Finished };
struct FootPlant {
    Vec position,heading,origin,destination,startHeading,endHeading;
    float phase=1,duration=0,rise=0;
    bool grounded() const {return phase>=1;}
};
struct Fighter {
    Body body;
    int id=0;
    Vec pos, velocity, forward=right, aim,contactPoint,contactKnee;
    FootPlant feet[2];
    float stepDistance=0,moveRange=0,contactAge=-1,reactionAge=100;
    float stepPhase=0, walking=0, duck=0, block=0, legCheck=0, vitality=100, balance=100;
    float twist=0, recoil=0, stumble=0, lean=0, movePower=1;
    float breathPhase=0,neckSnap=0,swayBack=0;
    int stateAge=0, stun=0, stunTotal=0, guardStun=0, regen=0, buffer=0;
    Move move=Idle, pending=Idle;
    uint16_t input=0,pressed=0;
    bool connected=false, guarding=false, wasCounter=false,fromClinch=false;
    Doll doll;
    Pose pose,interrupted;
    void face(Vec offset,float maxTurn);
    void plant(float gap,bool reset=false);
    void interrupt();
    const Athlete &stats() const { return athletes[id]; }
    int leadSide() const { return stats().lead>0 ? 0 : sideStride; }
    int start(Move action) const { return moves[action].startup+stats().delay; }
    int duration(Move action) const { return moves[action].total()+stats().delay; }
    int remaining() const { return move==Idle ? std::max(stun,guardStun) : duration(move)-stateAge; }
    Phase phaseAt(int age) const;
    Phase phase() const { return phaseAt(stateAge); }
    Phase visiblePhase() const { return phaseAt(stateAge-1); }
};
enum Result { Quiet, Miss, Hit, Blocked, Crushed, Counter, Broken, Thrown, Knockout, Grabbed, Pinned };
struct Impact {
    Result result=Quiet;
    Move move=Idle;
    Region region=None;
    int attacker=0, frame=0, advantage=0;
    float damage=0, impulse=0;
    Vec point;
    Site site=SiteCount;
    float fraction=1;
};
struct Tie {
    static constexpr int escapeFrames=8,holdFrames=21,releaseStun=17,choiceFrames=46;
    Move choice=Idle;
    int owner=-1, age=0;
    Move move=Idle;
    Vec anchor, direction;
    Vec origin[2],heading[2],soles[2][2];
};
struct Pin {
    static constexpr int entry=22,limit=37;
    int owner=-1,age=0;
    bool escaping=false;
    Vec origin,destination,heading;
};
struct Fight {
    Fighter player[2];
    const Rig *rigs=nullptr;
    int frame=0, freeze=0, winner=-1, finishAge=0, serial=0;
    Impact last,trade;
    Tie tie;
    Pin pin;
    bool canPin(int index) const;
    void groundInput();
    Pose pinPose(float age) const;
    Pose pinDefense(float age) const;
    Vec axis=right;
    void reset(const Rig *models, float distance=1.57f, bool swapped=false);
    void tick(uint16_t first,uint16_t second);
    void timeout();
    float separation() const { return length(player[0].pos-player[1].pos); }
    Pose animate(int index,float fraction) const;
    void alignGaze();
    void fall(int index,Vec impulse);
    void solveDoll(int index,Vec opponent);
    void report(Impact impact);
    void checkFinish();
};
std::array<Capsule,10> targets(const Fighter &fighter,const Pose &pose);
Vec tip(const Fighter &fighter,const Pose &pose);
Capsule strikingLeg(const Fighter &fighter,const Pose &pose);
float tipRadius(Move move);
void rotateLimbs(Pose &pose,const Rig &rig);
}
