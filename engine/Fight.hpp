#pragma once
#include "Math.hpp"
#include "Tuning.hpp"
#include "Ragdoll.hpp"
#include <array>
#include <cstdio>

namespace fl {
constexpr int ticksPerSecond = 60, slices = 4;
constexpr float stepTime = 1.f / (ticksPerSecond*slices), ringRadius = 4.55f, tatamiRadius = 2.85f;
inline bool onHardwood(Vec pos) { return length2(flat(pos)) > sq(tatamiRadius); }
inline float floorHardness(Vec pos) { return ramp(tatamiRadius - .03f, tatamiRadius + .09f, length(flat(pos))); }
constexpr float gravity=9.81f, maxVitality=160.f;
constexpr float injuryScale=100.f/maxVitality;
enum Command : uint16_t {
    Left=1, Right=2, Far=4, Near=8, Guard=16, Duck=32,
    Jab=64, Cross=128, Low=256, Kick=512, Throw=1024
};
constexpr int attacks=Jab|Cross|Low|Kick|Throw;
constexpr int directions=Left|Right|Far|Near;
uint16_t stickCommand(float x,float y,uint16_t previous);
int leaning(uint16_t keys);
int freshLean(uint16_t keys,uint16_t before);
Vec movementInput(uint16_t keys,Vec axis);
struct Footwork {
    static constexpr int longHold=8;
    int direction=0,held=0,window=0,burst=0;
    bool firm=false;
    void read(uint16_t keys,float balance);
    void rejectBurst() {held=longHold; burst=0; firm=false;}
};
enum Move { Idle, Lead, Drive, BodyCross, Hook, Chop, Round, Push, ShortKnee, Trip, Sasae, Clinch, FootSweep, ShoulderThrow, BodyDrop, HipThrow, MoveCount };
enum Height { High, Mid, LowLine, Grab };
enum class MotionPath { Rest, Straight, Cross, Hook, Swing, Thrust, Knee, Hold, Turn };
struct Action {
    Move id;
    const char *name;
    MotionPath path;
    Height height;
    uint16_t keys;
    float spacing;
    int startup, active, recovery;
    float step, mass, cost;
    uint16_t afterClinch=0;
    bool grapplerOnly=false;
    constexpr int total() const { return startup+active+recovery; }
};
constexpr Action moves[] = {
    {Idle,"Neutral",MotionPath::Rest,High,0,1.22f,0,0,0,0,0,0},
    {Lead,"Jab",MotionPath::Straight,High,Jab,1.12f,9,3,12,.115f,.054f,4},
    {Drive,"Cross",MotionPath::Cross,High,Cross,1.22f,16,4,21,.235f,.128f,12},
    {BodyCross,"Body cross",MotionPath::Cross,Mid,Duck|Cross,1.22f,16,4,21,.204f,.108f,11},
    {Hook,"Lead hook",MotionPath::Hook,High,Left|Jab,.86f,12,4,16,0,.080f,8},
    {Chop,"Low kick",MotionPath::Swing,LowLine,Low,1.22f,14,5,20,.10f,.094f,10},
    {Round,"Body kick",MotionPath::Swing,Mid,Kick,1.22f,21,5,25,.15f,.14f,15},
    {Push,"Push kick",MotionPath::Thrust,Mid,Right|Kick,1.32f,17,5,21,.195f,.092f,11},
    {ShortKnee,"Short knee",MotionPath::Knee,Mid,Left|Low,.72f,11,4,17,.082f,.115f,9},
    {Trip,"Inside trip",MotionPath::Hold,Grab,Throw,.72f,0,0,0,0,0,10,Far,true},
    {Sasae,"Sasae",MotionPath::Turn,Grab,Throw,.72f,0,0,0,0,0,13,Left,true},
    {Clinch,"Clinch",MotionPath::Hold,Grab,Throw,.72f,10,4,26,.08f,0,7},
    {FootSweep,"Foot sweep",MotionPath::Hold,Grab,Throw,.72f,0,0,0,0,0,8,Near,true},
    {ShoulderThrow,"Osoto-gari",MotionPath::Turn,Grab,Throw,.72f,0,0,0,0,0,16,Right,true},
    {BodyDrop,"Body drop",MotionPath::Turn,Grab,Throw,.72f,0,0,0,0,0,10,Jab,true},
    {HipThrow,"Hip throw",MotionPath::Turn,Grab,Throw,.72f,0,0,0,0,0,16,Cross,true}
};
constexpr bool retired(Move action) {return action==Trip||action==FootSweep;}
constexpr bool isGrab(Move action) {return moves[action].height==Grab;}
constexpr bool pivotThrow(Move action) {return moves[action].path==MotionPath::Turn;}
constexpr bool isCross(Move action) {return moves[action].path==MotionPath::Cross;}
constexpr bool leadHand(Move action) {return moves[action].path==MotionPath::Straight||moves[action].path==MotionPath::Hook;}
constexpr bool isPunch(Move action) {return leadHand(action)||isCross(action);}
constexpr bool linearKick(Move action) {return moves[action].path==MotionPath::Thrust||moves[action].path==MotionPath::Knee;}
constexpr bool isKick(Move action) {return moves[action].path==MotionPath::Swing||linearKick(action);}
constexpr bool isStrike(Move action) {return moves[action].mass>0;}
constexpr uint16_t facingKeys(uint16_t keys,bool facesRight) {
    int direction=keys&(Left|Right);
    return !facesRight&&(direction==Left||direction==Right)?keys^(Left|Right):keys;
}
constexpr Move readMove(uint16_t press,uint16_t input,bool facesRight) {
    int direction=facingKeys(input,facesRight)&(Left|Right);
    if(direction==(Left|Right)) direction=0;
    for(auto button:{Throw,Cross,Jab,Kick,Low}) if(press&button) {
        Move fallback=Idle;
        for(const auto& move:moves) {
            if(move.afterClinch||!(move.keys&button)) continue;
            int modifier=move.keys&~attacks;
            if(!modifier) fallback=move.id;
            else if(modifier==direction||(modifier==Duck&&(input&Duck))) return move.id;
        }
        return fallback;
    }
    return Idle;
}
constexpr Move throwToward(int lean,bool facesRight) {
    lean=facingKeys(lean,facesRight);
    for(const auto &action:moves) if(!retired(action.id)&&action.afterClinch&&action.afterClinch==lean) return action.id;
    return Idle;
}
static_assert(std::size(moves)==MoveCount&&Tuning::moveCount==MoveCount);
static_assert([] {
    for(int i=1;i<MoveCount;i++) {
        const auto& action=moves[i];
        if(action.id!=i||!action.name[0]||action.spacing<.61f||action.spacing>3.02f) return false;
        if(int(isGrab(action.id))+isPunch(action.id)+isKick(action.id)!=1) return false;
        if((action.mass>0)==isGrab(action.id)||(!action.afterClinch&&action.active<=0)) return false;
        for(bool right:{false,true}) {
            auto keys=facingKeys(action.keys,right);
            if(readMove(keys,keys,right)!=(action.afterClinch?Clinch:action.id)) return false;
        }
    }
    return true;
}(),"Move definitions must have a unique input, valid range, contact type and timing");
constexpr int massScale=10000;
using MoveNumbers=std::array<int,MoveEdit::Count>;
constexpr MoveNumbers shipped(Move action) {
    const auto &base=moves[action];
    return {base.startup,base.active,base.recovery,int(base.mass*massScale+.5f)};
}
constexpr MoveNumbers edited(Move action,const MoveEdit &edit={}) {
    if(!edit.changed()) return shipped(action);
    return {edit.value[MoveEdit::Startup],edit.value[MoveEdit::Active],edit.value[MoveEdit::Recovery],edit.value[MoveEdit::Power]};
}
constexpr int powered(Move action,int step) {
    return (shipped(action)[MoveEdit::Power]*(100+step*MoveEdit::powerStep)+50)/100;
}
constexpr int lowest(Move action,int part) {
    bool kick=moves[action].path==MotionPath::Swing||moves[action].path==MotionPath::Thrust;
    return part==MoveEdit::Startup&&kick?MoveEdit::kickStartup:MoveEdit::ranges[part].floor;
}
constexpr std::array<int,2> editRange(Move action,int part) {
    const auto &range=MoveEdit::ranges[part];
    int now=shipped(action)[part];
    if(part==MoveEdit::Power) return {powered(action,range.low),std::min(powered(action,range.high),range.ceiling)};
    return {now+std::min(0,std::max(range.low,lowest(action,part)-now)),std::max(now,std::min(now+range.high,range.ceiling))};
}
constexpr bool sound(Move action,const MoveNumbers &numbers) {
    for(int part=0;part<MoveEdit::Count;part++) if(numbers[part]<lowest(action,part)||numbers[part]>MoveEdit::ranges[part].ceiling) return false;
    return true;
}
static_assert([] {
    for(const auto &action:moves) if(isStrike(action.id)&&!sound(action.id,shipped(action.id))) return false;
    return true;
}(),"Every strike must stay inside the limits that saved exchanges accept");
constexpr MoveEdit editTo(Move action,const MoveNumbers &wanted) {
    MoveEdit edit;
    if(wanted!=shipped(action)) for(int part=0;part<MoveEdit::Count;part++) edit.value[part]=int16_t(wanted[part]);
    return edit;
}
enum Route { Unlinked, FirstJab, DoubleJab, OneTwo, OneOneTwo, OneTwoOne };
struct PunchStep {
    const char *label;
    Move move;
    int startup,hitstun;
    float force;
    Route jab=Unlinked,cross=Unlinked;
};
constexpr PunchStep boxing[]={
    {"",Idle,0,0,1}, {"1",Lead,moves[Lead].startup,15,.62f,DoubleJab,OneTwo},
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
constexpr Athlete athletes[2]={{"Grappler",72,1.80f,2.42f,1,.96f,0},{"Striker",92,1.89f,2.01f,-1,1.08f,2}};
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
    float fingerLoss[2][5]{};
    float curl(int hand,int digit) const {return grip[hand]*(1-fingerLoss[hand][digit]);}
    float forefoot[2]{},post[2]{};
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
    std::array<float,5> fingers[2]{};
    void loadFinger(int side,int part,float amount);
    float hand(int side) const;
    float injury(Site site) const {return site==LHand||site==RightHand?100*hand(site==RightHand):trauma[site];}
    float adrenaline=0, pain=0;
    int surge=0;
    Site recent=SiteCount;
    void load(Site site,float amount);
    void stress(float amount);
    void tick();
    float felt() const { return pain*(1-.76f*adrenaline); }
    float peak(Site first,Site last) const;
    float arm(int side) const { return std::max(peak(sideSite(LShoulder,side),sideSite(LWrist,side)),.85f*hand(side)); }
    float leg(int side) const { return peak(sideSite(LThigh,side),sideSite(LFoot,side)); }
    float legs() const { return std::max(leg(0),leg(sideStride)); }
    bool visionLost() const {return trauma[LeftEye]>=100||trauma[RightEye]>=100;}
    bool legsFailed() const {return leg(0)>=1 && leg(sideStride)>=1;}
    bool critical() const;
    bool stopped() const {return critical()||visionLost();}
    int delay(Move action,int lead) const;
    float power(Move action,int lead) const;
};
struct Doll {
    Move thrownBy=Idle;
    float landingDamage=0,landingImpulse=0,brace=0,riseFrom=0;
    Vec center,velocity,heading,aim;
    Vec shoes[2],hands[2],shoeSpeed[2],handSpeed[2];
    Vec deflection[2],deflectionSpeed[2];
    unsigned landed=0;
    bool active=false,pinUsed=false;
    float impactAge=-1,pain=0,painSide=1;
    float timer=0,ground=-1,angle=0,angularSpeed=0,roll=0;
    float rollTime=-1,rollSign=0;
    int rollLane=0,rollBuffer=0;
    int riseTap=0,tapWindow=0;
    bool rising=false;
    uint16_t riseBuffer=0;
    bool shoulderRoll() const {return rollTime>=0&&(rollLane==Left||rollLane==Right);}
    bool forwardRoll() const {return rollLane==Right;}
    static constexpr float rollLimit=.48f,rearPlant=.97f,sideDuration=.49f;
    float rollLength() const {return shoulderRoll()?(forwardRoll()?1.17f:1.38f):sideDuration;}
    float slideLength() const {return rollLength()*(shoulderRoll()&&!forwardRoll()?.70f:1.f);}
    bool waiting(uint16_t keys) const {return !rising&&rollTime<0&&ground>=.21f&&ground<.27f;}
    Vec escape,origin;
    bool canRoll() const {return active&&ground>=0&&ground<rollLimit&&rollTime<0;}
    bool canGroundKick() const {return active&&ground>=0&&ground<rearPlant;}
    int recoverySlices() const;
    Pose start;
};
enum Phase { Free, Windup, Live, Return, Stunned, Shield, Crouched, Falling, Held, Finished };
struct FootPlant {
    Vec position,heading,origin,destination,startHeading,endHeading;
    float phase=1,duration=0,rise=0;
    bool walking=false;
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
    Vec pos, velocity, forward=right, aim,contactPoint,contactKnee,contactElbow,shinCarry,jabDeflection,rebound;
    Basis contactShoe;
    Vec freeClinchElbow,freeClinchWrist;
    Vec wristShift[2],elbowShift[2];
    void clearShift() {for(int hand:{0,1}) wristShift[hand]=elbowShift[hand]={};}
    FootPlant feet[2];
    Footwork footwork;
    float limp=0,weightShift=0;
    float stepDistance=0,moveRange=0,contactAge=-1,reactionAge=100,lowAngle=0;
    float kneeRelease=0,clinchReach=0,tripTurn=0;
    static constexpr int tripFoldFrames=9;
    int tripFoldTicks=0;
    float tripFoldDepth=0,tripFoldAcross=0;
    float duck=0, block=0, legCheck=0, vitality=maxVitality, balance=100;
    float recoverable=0,sweat=.2f;
    void takeDamage(float damage,float gray=.30f);
    float twist=0, recoil=0, stumble=0, lean=0, movePower=1;
    float breathPhase=0,neckSnap=0,swayBack=0;
    int enterTurn=0,injuryDelay=0,stateAge=0, stun=0, stunTotal=0, guardStun=0, regen=0, buffer=0;
    Move move=Idle, pending=Idle, interruptedMove=Idle;
    uint16_t input=0,pressed=0;
    bool connected=false, guarding=false, wasCounter=false,fromClinch=false,shoeObstructed=false,earlyKneePlant=false,recoverPushPivot=false;
    bool gripLackedSupport=false;
    Doll doll;
    Ragdoll ragdoll;
    Pose pose,interrupted;
    void face(Vec offset,float maxTurn);
    void plant(float gap,bool reset=false,bool holdLead=false,float turnRate=0,const FootPlant *opposingLead=nullptr);
    void interrupt();
    float jolt() const {
        return ramp(.01f,.08f,recoil+std::abs(neckSnap)+std::abs(twist)+std::abs(lean)+length(reaction.bend));
    }
    float breath() const {
        return (math::sin(breathPhase)+.16f*math::sin(2*breathPhase))*(1+.48f*body.adrenaline);
    }
    float settled() const {return ramp(0,.18f,doll.ground);}
    float landedBreath() const {return breath()*settled();}
    float ribTravel(const Pose &sample) const {
        if(!doll.active||doll.ground<0) return 0;
        float free=vitality<=0?.85f:1-ramp(.29f,.8f,doll.ground);
        float space=.42f+.58f*ramp(-.55f,.7f,sample.rotation[Waist].z.y);
        return .007f*sample.expansion*free*space*settled();
    }
    const Athlete &stats() const { return athletes[id]; }
    bool stomp() const {return move==Round&&lowAngle<0;}
    static constexpr float stompLift=3.5f,stompPlant=6,stompDrive=4,stompReach=1.13f,stompHeight=.45f;
    bool stomping() const {return stomp()&&!connected&&stateAge>=start(Round)-3&&phase()!=Return;}
    bool downKick() const {return (move==Chop||move==Round)&&lowAngle!=0;}
    float groundBias() const {return std::abs(lowAngle);}
    bool trackingBodyKick(const Fighter &other) const {
        return move==Idle&&!doll.active&&other.move==Round&&!other.downKick()&&other.stateAge>=3;
    }
    bool judoka() const {return id==0;}
    int leadSide() const { return stats().lead>0 ? 0 : sideStride; }
    std::array<MoveEdit,MoveCount> edits{};
    int active(Move action) const {return edited(action,edits[action])[MoveEdit::Active];}
    float mass(Move action) const {return stats().kg*(float(edited(action,edits[action])[MoveEdit::Power])/massScale);}
    int start(Move action) const {
        const auto &step=boxing[punches.route];
        bool linked=step.move==action&&punches.route>FirstJab;
        int penalty=action==move?injuryDelay:body.delay(action,leadSide());
        return (linked?step.startup:edited(action,edits[action])[MoveEdit::Startup])+stats().delay+penalty;
    }
    int duration(Move action) const { return start(action)+active(action)+edited(action,edits[action])[MoveEdit::Recovery]; }
    int remaining() const { return move==Idle ? std::max(stun,guardStun) : duration(move)-stateAge; }
    Phase phaseAt(int age) const;
    Phase phase() const { return phaseAt(stateAge); }
    Phase visiblePhase() const { return phaseAt(stateAge-1); }
};
enum Result { Quiet, Miss, Hit, Blocked, Crushed, Counter, Broken, Thrown, Knockout, Grabbed, Pinned, Released, Clash };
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
    bool shoe=false,unsupported=false;
    float localDamage=0,staminaLoss=0,stringDamage=0;
    bool landing() const {return result==Thrown||(result==Knockout&&isGrab(move));}
    float yawResponse(Vec pivot,const Athlete &body) const {
        float moment=cross(point-pivot,travel*impulse).y;
        float inertia=body.kg*.55f*sq(.096f*body.height);
        float response=(result==Blocked?.46f:1.f)*5.f/ticksPerSecond;
        return std::clamp(response*moment/inertia,-.67f,.67f);
    }
};
struct Drop {
    Vec position,velocity;
    float radius=0;
    int frame=0;
};
struct Tie {
    static constexpr int escapeFrames=8,breakFrames=18,settleFrames=26,holdFrames=21,releaseStun=17,choiceFrames=46,followFrames=19;
    static constexpr int blockFrame=17, sasaeFrames=30;
    static constexpr float gripRange=.80f,settled=.76f,lunge=.17f,chase=.30f;
    Move choice=Idle;
    int owner=-1, age=0;
    Move move=Idle;
    Vec anchor, direction, priorRoot;
    Vec origin[2],heading[2],soles[2][2],entryVelocity[2];
    int gripFrames() const {
        if(move==Clinch) return std::min(age,escapeFrames);
        if(move==Trip) return std::clamp(age*2-escapeFrames,0,escapeFrames);
        return 0;
    }
    int finish() const {return move==ShoulderThrow?28:move==BodyDrop?followFrames-10:followFrames;}
    int duration() const {return move==Clinch?choiceFrames:move==FootSweep?18:move==ShoulderThrow?40:move==Sasae?sasaeFrames:move==BodyDrop?53:move==HipThrow?60:holdFrames;}
    float motionAge(float time) const {
        if(time<=escapeFrames||move==Clinch||move==Sasae||move==ShoulderThrow||move==BodyDrop||move==HipThrow||duration()==holdFrames) return time;
        return escapeFrames+(time-escapeFrames)*(holdFrames-escapeFrames)/(duration()-escapeFrames);
    }
};
struct Pin {
    static constexpr int entry=22,loose=54,limit=114,bridgeFrames=24;
    static constexpr float postCost=10;
    int owner=-1,age=0,lane=0,bridgeAge=0,releasing=0;
    bool escaping=false,posted=false;
    bool postHeld(const Fighter &top) const {
        return lane&&!posted&&age>=entry&&top.balance>=postCost&&(top.input&Guard)&&(top.input&(Near|Far))==lane;
    }
    float pressure=0,bridge=0;
    Vec origin,destination,heading;
};
struct Fight {
    Tuning tuning;
    Fighter player[2];
    std::array<Drop,96> drops{};
    std::array<Drop,48> spray{};
    int nextDrop=0,nextSpray=0;
    bool flowing=false,infiniteHealth=false;
    void react(const Impact &hit);
    void advanceDrops(const std::array<Pose,2> &before);
    const Rig *rigs=nullptr;
    int frame=0, freeze=0, winner=-1, finishAge=0, serial=0;
    Impact last,trade,lastContact;
    const Impact* received(int index) const {
        if(lastContact.stunFrames>0&&lastContact.attacker!=index) return &lastContact;
        if(trade.stunFrames>0&&trade.attacker!=index) return &trade;
        return nullptr;
    }
    Tie tie;
    Tie follow;
    int gripAge=0;
    Pin pin;
    float ribTravel(int index,const Pose &pose) const {
        const auto &fighter=player[index];
        if(pin.owner!=index) return fighter.ribTravel(pose);
        return .003f*(pose.expansion-fighter.interrupted.expansion)*ramp(0,Pin::entry,pin.age);
    }
    bool canPin(int index) const;
    bool canStomp(int index) const;
    void groundInput();
    void advancePin();
    Pose pinPose(float age) const;
    Pose pinDefense(float age) const;
    Vec axis=right;
    void reset(const Rig *models, float distance=1.57f, bool swapped=false);
    void reset(const Rig *models,float distance,std::array<int,2> lineup);
    void tune(const Tuning &settings) {
        bool striking=player[0].move!=Idle||player[1].move!=Idle;
        tuning.value=settings.value;
        if(striking&&tuning.edits!=settings.edits) return;
        tuning.edits=settings.edits;
        for(auto &fighter:player) fighter.edits=settings.edits;
    }
    void tick(uint16_t first,uint16_t second);
    void timeout();
    float separation() const { return length(player[0].pos-player[1].pos); }
    Pose animate(int index,float fraction,float priorCover=1) const;
    void holdArms(int index,const Pose &prior,const Pose &opponent);
    bool plum() const;
    bool plumStrike(int index) const;
    float plumBow(int index,float fraction) const;
    void plumArms(int index,const Pose &prior,float age);
    void fitGrip(int index,const Pose &prior,float time);
    void updateKneeRelease(int index,Vec kneeStart);
    void clearKneeHands(int index,const Pose &previous);
    void guideClinchHand(int index,float age);
    void updateTripTurn(int index);
    void propStep(float age);
    void sasaeGrip(const Pose (&previous)[2],float age);
    void guideTripLeg(int index,float fraction);
    Pose displayPose(int index) const;
    void alignGaze();
    void fall(int index,Vec impulse,Move thrownBy=Idle);
    void solveDoll(int index,Vec opponent,int slice);
    void goLimp(int index);
    void fallBody(int index,int slice);
    void regainControl(int index);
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
void joltBody(Fighter &fighter,const Impact &impact);
}
