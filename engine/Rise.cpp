#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"
#include "Anatomy.hpp"
#include <vector>

namespace fl {
namespace rising {
using anatomy::degrees;
constexpr float forever=9,kneelTurn=75,turnLimit=48;
struct Leg {
    float raise,out,bend,inward=0;
    Vec thigh(int side) const {
        return {(side?-1.f:1.f)*math::sin(out*degrees),-math::cos(out*degrees)*math::cos(raise*degrees),math::cos(out*degrees)*math::sin(raise*degrees)};
    }
    Vec shin(int side) const {
        float fold=(raise-bend)*degrees;
        return unit({(side?-1.f:1.f)*math::sin((out*.4f-inward)*degrees),-math::cos(fold),math::sin(fold)});
    }
    Leg operator+(Leg v) const {return {raise+v.raise,out+v.out,bend+v.bend,inward+v.inward};}
    Leg operator-(Leg v) const {return {raise-v.raise,out-v.out,bend-v.bend,inward-v.inward};}
    Leg operator*(float s) const {return {raise*s,out*s,bend*s,inward*s};}
};
struct Arm {Vec at,pole;};
struct Beat {
    float time;
    Vec hips;
    Basis pelvis;
    Vec chest,head;
    Leg leg[2];
    Arm arm[2];
};
struct Hold {
    float from,set,lift,clear;
    Vec at;
    float turn=0;
    float weight(float time) const {return ramp(from,set,time)*(1-ramp(lift,clear,time));}
};
struct Clip {
    std::vector<Beat> beats;
    Hold launch[2]{{forever,forever+1,forever+2,forever+3,{}},{forever,forever+1,forever+2,forever+3,{}}};
    Hold foot,toes,palm[2],thigh,carry{forever,forever+1,forever+2,forever+3,{}};
    float kneel[4],step[2],stand,end,tuck=1.08f;
};
struct Stage {
    Vec origin,forward,across;
    float lead,scale;
    Vec operator()(Vec point) const {return origin+(across*point.x+up*point.y+forward*point.z)*scale;}
    Vec point(Vec world) const {
        Vec offset=(world-origin)/scale;
        return {dot(offset,across),world.y/scale,dot(offset,forward)};
    }
    Basis upright(float turn,float bend,float lean) const {
        return facing(forward)*yaw(turn*lead*degrees)*pitch(bend*degrees)*roll(-lean*lead*degrees);
    }
    Basis lying(float toward,float spin) const {
        return facing(forward)*yaw(toward*lead*degrees)*pitch(-90*degrees)*yaw(spin*lead*degrees);
    }
};
Vec heading(float turn) {return {math::sin(turn*degrees),0,math::cos(turn*degrees)};}

float bearing(Vec from,Vec to,float lead) {
    return math::atan2(dot(to,cross(up,from)),dot(to,from))*lead/degrees;
}
template<class Value,class Read> Value through(const std::vector<Beat> &beats,float time,Read read) {
    int last=int(beats.size())-1;
    if(time<=beats[0].time) return read(beats[0]);
    if(time>=beats[last].time) return read(beats[last]);
    int i=0;
    while(beats[i+1].time<time) i++;
    auto rate=[&](int j) {return (read(beats[j+1])-read(beats[j]))*(1/(beats[j+1].time-beats[j].time));};
    auto slope=[&](int j) {
        if(j==0||j==last) return read(beats[j])*0.f;
        float before=beats[j].time-beats[j-1].time,after=beats[j+1].time-beats[j].time;
        return (rate(j-1)*after+rate(j)*before)*(1/(before+after));
    };
    float span=beats[i+1].time-beats[i].time,s=(time-beats[i].time)/span,s2=s*s,s3=s2*s;
    return read(beats[i])*(2*s3-3*s2+1)+slope(i)*(span*(s3-2*s2+s))+read(beats[i+1])*(3*s2-2*s3)+slope(i+1)*(span*(s3-s2));
}
Basis turned(const std::vector<Beat> &beats,float time) {
    std::vector<Beat> signs;
    Vec prior;
    float scalar=1;
    std::vector<Quat> turns;
    for(const auto &beat:beats) {
        Quat turn=quaternion(beat.pelvis);
        if(!turns.empty()&&dot(turn.v,prior)+turn.w*scalar<0) turn={-turn.v,-turn.w};
        prior=turn.v;scalar=turn.w;
        turns.push_back(turn);
    }
    auto index=[&](const Beat &beat) {return size_t(&beat-beats.data());};
    Vec v=through<Vec>(beats,time,[&](const Beat &beat) {return turns[index(beat)].v;});
    float w=through<float>(beats,time,[&](const Beat &beat) {return turns[index(beat)].w;});
    float size=std::sqrt(length2(v)+sq(w));
    return matrix({v/size,w/size});
}
Basis frameOf(Vec axis,Vec ahead) {
    Vec y=unit(axis),z=unit(ahead-y*dot(ahead,y),cross(y,right));
    return {cross(y,z),y,z};
}
float over(float a,float b,float blend) {return .5f*(a+b+std::sqrt(sq(a-b)+sq(blend)));}
float under(float a,float b,float blend) {return .5f*(a+b-std::sqrt(sq(a-b)+sq(blend)));}

Vec overMat(Vec limb,float root,float span,float floor,Vec ahead) {
    float least=std::clamp((floor-root)/span,-1.2f,.98f);
    if(limb.y>least+.15f) return limb;
    float height=std::clamp(over(limb.y,least,.03f),-1.f,.98f);
    return unit(flat(limb)+ahead*(.6f*std::max(0.f,height-limb.y)),ahead)*std::sqrt(1-sq(height))+up*height;
}
Vec folded(Vec thigh,Vec shin,Vec outward) {
    constexpr float open=28*degrees;
    if(dot(shin,-thigh)<math::cos(open)) return shin;
    Vec aside=shin-thigh*dot(shin,thigh)+outward*.12f;
    return unit(unit(aside-thigh*dot(aside,thigh),up)*math::sin(open)-thigh*math::cos(open));
}
Vec splayed(Vec thigh,Vec shin) {
    constexpr float open=28*degrees;
    Vec back=-flat(thigh),level=flat(shin);
    float far=length(back),wide=length(level);
    if(far<.2f||wide<.2f||dot(level,back)<=0) return shin;
    back=back/far;
    float share=under((math::cos(open)+shin.y*thigh.y)/(wide*far),1,.02f);
    if(share>=dot(level,back)/wide) return shin;
    Vec aside=cross(up,back);
    float drift=dot(aside,level)/wide;
    float spread=std::sqrt(1-sq(std::max(share,.3f)))*drift/std::sqrt(sq(drift)+sq(.06f));
    spread=std::copysign(std::max(std::abs(spread),std::abs(drift)),drift);
    return (back*std::sqrt(1-sq(spread))+aside*spread)*wide+up*shin.y;
}
void rest(Clip &clip,const Stage &stage,bool feet=false) {
    auto &beats=clip.beats;
    if(!feet) beats.push_back({.91f,{-.03f,.525f,-.14f},stage.upright(-8,22,0),{0,16,0},{0,-22,0},{{100,8,95},{0,0,90}},{{{.32f,-.15f,.75f},{1,-.4f,0}},{{.05f,-.45f,.55f},{.5f,-.8f,-.2f}}}});
    beats.push_back({1.05f,{0,feet?.63f:.58f,-.07f},stage.upright(-10,33,0),{0,16,0},{0,-28,0},{{95,8,95},{0,0,90}},{{{.05f,-.35f,.65f},{.6f,-.8f,0}},{{.05f,-.45f,.55f},{.5f,-.8f,-.2f}}}});
    beats.push_back({1.22f,{0,.73f,-.04f},stage.upright(-18,24,0),{-4,12,0},{0,-18,0},{{60,8,70},{0,0,60}},{{{.05f,-.05f,.65f},{.6f,-.8f,0}},{{.05f,.05f,.45f},{.5f,-.8f,-.2f}}}});
    beats.push_back({1.46f,{0,.875f,-.028f},stage.upright(-28,6,0),{-8,4,0},{0,-8,0},{{30,8,40},{0,0,40}},{{{.05f,.25f,.45f},{.6f,-.8f,0}},{{.05f,.25f,.45f},{.5f,-.8f,-.2f}}}});
    clip.thigh={.82f,.94f,1.06f,1.20f,{}};
    clip.step[0]=1.12f;clip.step[1]=1.36f;
    clip.stand=1.0f;clip.end=1.46f;
}
Clip turnOver(const Stage &stage,Vec from,float turn,float side) {
    Vec rolled=heading(side*90-turn);
    int low=side>0?0:1;
    Clip clip;
    Beat lying{.21f,from,stage.lying(-turn,20*side),{0,16,0},{0,30,0},{{70,8,80},{70,8,80}},{{{.15f,-.35f,.70f},{.8f,-.5f,0}},{{.15f,-.35f,.70f},{.8f,-.5f,0}}}};
    Beat aside{.41f,from+rolled*.05f+up*.19f,stage.lying(-turn,84*side),{0,34,0},{0,16,0},{{104,4,108},{104,4,108}},{{{.05f,-.30f,.72f},{.7f,-.6f,0}},{{.05f,-.30f,.72f},{.7f,-.6f,0}}}};
    aside.arm[low]={{.22f,.18f,.80f},{1,.1f,.2f}};
    Beat drawn=lying;
    drawn.time=.28f;
    drawn.pelvis=stage.lying(-turn,34*side);
    drawn.leg[0]=drawn.leg[1]={92,6,104};
    clip.beats={lying,drawn,aside,
        {.60f,{0,.40f,-.28f},stage.upright(0,54,6*side),{0,30,0},{0,-22,0},{{96,10,128},{92,2,128}},{{{.05f,-.30f,.72f},{.7f,-.6f,0}},{{.05f,-.30f,.72f},{.7f,-.6f,0}}}},
        {.77f,{-.05f,.48f,-.25f},stage.upright(-10,46,-8),{0,24,0},{0,-28,0},{{120,14,112},{0,0,110}},{{{.32f,-.20f,.75f},{1,-.4f,0}},{{.05f,-.45f,.60f},{.7f,-.6f,0}}}}};
    clip.foot={.70f,.90f,forever,forever+1,{}};
    clip.toes={.50f,.66f,forever,forever+1,{-.12f,0,-.51f}};
    clip.palm[1]={.46f,.62f,.76f,.90f,{-.25f,0,.20f},15};
    clip.palm[0]={.46f,.62f,.66f,.78f,{.20f,0,.22f},-10};
    float kneel[]={.54f,.76f,.97f,1.07f};
    std::copy_n(kneel,4,clip.kneel);
    rest(clip,stage);
    return clip;
}
Clip postUp(const Stage &stage,Vec from,float turn) {
    Clip clip;
    Arm guard{{.10f,.05f,.62f},{.7f,-.7f,0}};
    clip.beats={
        {.21f,from,stage.lying(-turn,-12),{0,20,0},{0,32,0},{{75,8,95},{60,10,70}},{guard,{{.5f,-.5f,.1f},{.5f,-.3f,-.5f}}}},
        {.38f,from,stage.upright(-turn*.6f-12,-58,-16),{0,40,-6},{8,14,0},{{85,8,100},{62,22,76}},{guard,{{.5f,-.6f,-.1f},{.4f,-.3f,-.7f}}}},
        {.54f,{-.08f,.23f,-.38f},stage.upright(-turn*.3f-18,-26,-22),{0,26,-8},{12,4,0},{{85,8,100},{58,14,106}},{guard,{{.5f,-.7f,-.2f},{.4f,-.3f,-.7f}}}},
        {.70f,{-.11f,.37f,-.42f},stage.upright(-16,6,-26),{0,20,-6},{10,-8,0},{{95,8,100},{48,6,116}},{guard,{{.5f,-.8f,0},{.4f,-.3f,-.7f}}}}};
    clip.foot={.24f,.38f,forever,forever+1,{}};
    clip.toes={.68f,.88f,forever,forever+1,{-.12f,0,-.51f}};
    clip.palm[1]={.24f,.40f,.80f,.95f,{-.46f,0,-.40f},-115};
    clip.palm[0]={forever,forever+1,forever+2,forever+3,{}};
    float kneel[]={.64f,.84f,.97f,1.07f};
    std::copy_n(kneel,4,clip.kneel);
    rest(clip,stage);
    return clip;
}
float wrapped(float angle) {return angle-360*std::round(angle/360);}
Clip backOver(const Stage &stage,Vec from,float turn,float travel) {
    Vec path=Vec{}-from;
    path.y=0;
    float lay=wrapped(travel+180),first=lay+wrapped(-turn-lay);
    auto along=[&](float share) {return from+path*share;};
    Arm tucked{{.20f,.02f,.62f},{1,-.25f,0}},open{{.50f,-.10f,.55f},{.8f,-.5f,.2f}};
    Clip clip;
    clip.beats={
        {-.05f,from,stage.upright(first,-90,0),{0,14,0},{0,28,0},{{70,8,80},{70,8,80}},{tucked,tucked}},
        {.10f,along(.02f),stage.upright(mix(lay,first,.62f),-92,0),{0,32,0},{0,42,0},{{112,10,128},{112,10,128}},{tucked,tucked}},
        {.26f,along(.10f),stage.upright(mix(lay,first,.10f),-122,-20),{0,40,0},{0,42,-14},{{116,8,120},{112,10,118}},{tucked,open}},
        {.39f,along(.36f),stage.upright(lay,-176,-54),{0,38,0},{0,44,-32},{{116,8,84},{112,10,72}},{tucked,open}},
        {.51f,along(.74f),stage.upright(lay*.86f,-236,-40),{0,38,0},{0,40,-26},{{118,8,96},{118,8,82}},{{{.15f,-.35f,.70f},{.8f,-.5f,0}},open}},
        {.63f,along(.86f)+Vec{0,0,-.05f},stage.upright(lay*.5f,-290,-8),{0,30,0},{0,-10,-4},{{112,10,125},{92,4,122}},{{{.05f,-.35f,.70f},{.7f,-.6f,0}},{{.05f,-.45f,.65f},{.7f,-.6f,0}}}},
        {.75f,{-.04f,0,-.26f},stage.upright(lay*.15f-8,-318,-4),{0,24,0},{0,-28,0},{{116,14,110},{0,0,105}},{{{.32f,-.20f,.75f},{1,-.4f,0}},{{.05f,-.45f,.60f},{.7f,-.6f,0}}}}};
    clip.foot={.62f,.80f,forever,forever+1,{}};
    clip.toes={.52f,.66f,forever,forever+1,{-.12f,0,-.51f}};
    clip.palm[1]={.50f,.62f,.72f,.84f,{-.24f,0,.12f},25+lay*.4f};
    clip.palm[0]={.50f,.62f,.66f,.76f,{.14f,0,.16f},-10+lay*.4f};
    clip.carry={.44f,.54f,.66f,.76f,{}};
    float kneel[]={.56f,.68f,.97f,1.07f};
    std::copy_n(kneel,4,clip.kneel);
    rest(clip,stage);
    return clip;
}
Clip frontOver(const Stage &stage,Vec from,float turn) {
    Vec path=Vec{-.05f,0,-.48f}-from;
    path.y=0;
    float lay=math::atan2(path.x,path.z)/degrees,first=lay+wrapped(-turn-lay);
    auto along=[&](float share) {return from+path*share;};
    Arm reach{{.05f,.05f,.80f},{.7f,-.6f,0}},tucked{{.10f,-.20f,.62f},{.8f,-.5f,0}},outside{{.32f,-.18f,.75f},{1,-.4f,0}};
    Clip clip;
    clip.beats={
        {-.53f,from,stage.upright(first,-90,0),{0,14,0},{0,28,0},{{70,8,80},{70,8,80}},{tucked,tucked}},
        {-.34f,along(.02f),stage.upright(mix(lay,first,.55f),-42,0),{0,42,0},{0,20,0},{{96,8,118},{96,10,122}},{reach,reach}},
        {-.17f,along(.14f)+up*.38f,stage.upright(mix(lay,first,.12f),22,4),{0,50,0},{0,16,0},{{112,8,128},{108,8,128}},{reach,reach}},
        {-.03f,along(.34f)+up*.58f,stage.upright(lay,84,20),{0,42,0},{0,42,20},{{96,8,104},{88,8,100}},{reach,reach}},
        {.11f,along(.46f),stage.upright(lay,142,60),{0,42,0},{0,44,34},{{92,8,92},{78,8,84}},{tucked,tucked}},
        {.26f,along(.72f),stage.upright(lay*.95f,204,44),{0,40,0},{0,44,28},{{98,8,96},{92,8,104}},{tucked,tucked}},
        {.41f,along(.93f),stage.upright(lay*.75f,262,4),{0,40,0},{0,42,-6},{{104,8,108},{92,24,122,10}},{tucked,tucked}},
        {.54f,along(1.f),stage.upright(lay*.36f-4,318,-4),{0,40,0},{0,12,0},{{98,8,106},{100,10,112}},{outside,reach}},
        {.68f,{-.05f,.33f,-.27f},stage.upright(lay*.06f-8,380,-4),{0,40,0},{0,-6,0},{{116,12,116},{116,12,120}},{outside,reach}},
        {.86f,{-.04f,.47f,-.12f},stage.upright(-10,390,-2),{0,28,0},{0,-22,0},{{106,10,110},{100,8,112}},{outside,{{.05f,-.35f,.65f},{.7f,-.6f,0}}}}};
    clip.foot={.44f,.62f,forever,forever+1,{}};
    clip.toes={.47f,.62f,forever,forever+1,{-.15f,0,-.11f}};
    clip.tuck=.5f;
    Vec ahead=along(.66f),side=heading(lay+90)*.19f;
    clip.palm[0]={-.16f,-.05f,-.05f,.05f,ahead+side,lay-20};
    clip.palm[1]={-.16f,-.05f,-.05f,.05f,ahead-side,lay+20};
    for(int limb:{0,1}) {
        Vec step=along(.31f-.07f*limb)+heading(lay+90)*(limb?-.13f:.13f);
        clip.launch[limb]={-.42f+.03f*limb,-.28f+.03f*limb,-.07f+.04f*limb,.05f+.04f*limb,step,lay};
    }
    float kneel[]={forever,forever+1,forever+2,forever+3};
    std::copy_n(kneel,4,clip.kneel);
    rest(clip,stage,true);
    return clip;
}
}

static float bodyLow(const Rig &rig,const Fighter &fighter,const Pose &pose) {
    float low=supportHeight(rig,fighter,pose,true),scale=fighter.stats().height/1.8f;
    for(int side:{0,sideStride}) low=std::min({low,pose.at[Hip+side].y-.095f*scale,pose.at[Shoulder+side].y-.074f*scale});
    return low;
}
static float riseClock(const Doll &doll) {
    if(doll.shoulderRoll()) {
        float length=doll.rollLength(),exit=doll.forwardRoll()?length:length*.74f;
        if(doll.rollTime>=exit) return doll.ground;
        if(doll.forwardRoll()&&dot(doll.escape,doll.heading)<0) {
            float share=doll.rollTime/exit;
            return -.05f+.69f*mix(share,sq(share),.695f);
        }
        return (doll.forwardRoll()?.64f:rearPlant)-exit+doll.rollTime;
    }
    constexpr float open=.21f,joined=.80f;
    float ground=doll.ground;
    return ground<joined?open+(ground-doll.riseFrom)*(joined-open)/(joined-doll.riseFrom):ground;
}
static rising::Stage riseStage(const Fighter &fighter) {
    const Doll &doll=fighter.doll;
    float lead=fighter.stats().lead;
    return {doll.origin+doll.escape,doll.aim,cross(up,doll.aim)*lead,lead,fighter.stats().height/1.8f};
}
static rising::Clip riseClip(const Fighter &fighter,const rising::Stage &stage) {
    const Doll &doll=fighter.doll;
    Vec from=stage.point(doll.origin);
    from.y=0;
    float turn=rising::bearing(doll.heading,doll.aim,stage.lead);
    if(doll.shoulderRoll()) {
        float travel=rising::bearing(doll.aim,doll.escape,stage.lead);
        bool back=dot(doll.escape,doll.heading)<0||!doll.forwardRoll();
        return back?rising::backOver(stage,from,turn,travel):rising::frontOver(stage,from,turn);
    }
    return std::abs(turn)>rising::kneelTurn-1?rising::turnOver(stage,from,turn,rising::bearing(doll.heading,doll.escape,stage.lead)>0?1.f:-1.f):rising::postUp(stage,from,turn);
}
static void planGround(Fighter &fighter) {
    Doll &doll=fighter.doll;
    Vec spine=fighter.pose.at[Neck]-fighter.pose.at[Root];
    doll.heading=length2(flat(spine))>sq(.12f)?-unit(flat(spine)):fighter.forward;
    doll.origin=flat(fighter.pose.at[Root]);
    doll.riseFrom=std::min(doll.ground,.60f);
}
void planRoll(Fighter &fighter,Vec opponent) {
    Doll &doll=fighter.doll;
    planGround(fighter);
    doll.riseFrom=std::max(doll.riseFrom,.01f);
    doll.aim=unit(flat(opponent-doll.escape),fighter.forward);
}
void planRise(Fighter &fighter,Vec opponent) {
    Doll &doll=fighter.doll;
    float lead=fighter.stats().lead,scale=fighter.stats().height/1.8f;
    planGround(fighter);
    float turn=rising::bearing(doll.heading,opponent,lead);
    Vec shift;
    if(std::abs(turn)>rising::turnLimit) {
        Basis pelvis=fighter.pose.rotation[Root];
        float resting=-math::atan2(pelvis.x.y*lead,pelvis.z.y)/anatomy::degrees;
        float side=std::abs(turn)>115&&std::abs(resting)>25?std::copysign(1.f,resting):std::copysign(1.f,turn);
        turn=std::copysign(std::clamp(std::abs(turn),rising::kneelTurn,172.f),turn);
        shift=rising::heading(side*90)*.16f+rising::heading(turn)*.10f;
    } else shift=rising::heading(turn)*.36f+rising::heading(turn+90)*.05f;
    Basis lying=facing(doll.heading);
    doll.aim=lying*rising::heading(turn*lead);
    shift.x*=lead;
    doll.escape=limit(doll.origin+lying*shift*scale,ringRadius)-doll.origin;
}
Pose risePose(const Fighter &fighter,const Rig &rig,const Pose &guard) {
    using namespace rising;
    const Doll &doll=fighter.doll;
    Stage stage=riseStage(fighter);
    Clip clip=riseClip(fighter,stage);
    const auto &beats=clip.beats;
    float time=riseClock(doll),scale=stage.scale;
    float home=ramp(clip.stand,clip.end,time);
    int lead=fighter.leadSide();
    Pose pose=guard;
    auto &joint=pose.at;
    auto &rotation=pose.rotation;
    Vec hips=through<Vec>(beats,time,[](const Beat &beat) {return beat.hips;});
    Vec chest=through<Vec>(beats,time,[](const Beat &beat) {return beat.chest;});
    Vec head=through<Vec>(beats,time,[](const Beat &beat) {return beat.head;});
    auto bent=[&](Basis frame,Vec angles,float share) {
        return frame*yaw(share*angles.x*stage.lead*degrees)*pitch(share*angles.y*degrees)*roll(-share*angles.z*stage.lead*degrees);
    };
    Basis pelvis=turned(beats,time);
    Basis trunk[]={pelvis,bent(pelvis,chest,.5f),bent(pelvis,chest,1),{},{}};
    trunk[Neck]=bent(trunk[Chest],head,.5f);
    trunk[Head]=bent(trunk[Chest],head,1);
    for(int bone:{Root,Waist,Chest,Neck,Head}) rotation[bone]=blendBasis(trunk[bone],guard.rotation[bone],home);
    joint[Root]=mix(stage(hips),guard.at[Root],home);
    seatSpine(rig,pose,{});
    for(int bone:{Waist,Chest,Neck,Head}) joint[bone]=mix(joint[bone],joint[Root]+guard.at[bone]-guard.at[Root],home);
    for(int side:{0,sideStride}) {
        joint[Hip+side]=joint[Root]+rotation[Root]*(rig.bind[Hip+side]-rig.bind[Root]);
        Vec socket=shoulderSocket(pose,rig,side,rotation[Chest]*(rig.bind[Shoulder+side]-rig.bind[Chest]));
        joint[Shoulder+side]=mix(socket,joint[Root]+guard.at[Shoulder+side]-guard.at[Root],home);
    }
    float room=0;
    auto lift=[&](float rise) {
        room+=rise;
        for(int bone:{Root,Waist,Chest,Neck,Head,Shoulder,RShoulder,Hip,RHip}) joint[bone].y+=rise;
    };
    int rear=sideStride-lead;
    Vec kneel=stage({-.115f,.088f,-.11f});
    kneel.y=.088f*scale;
    Pose body=pose;
    for(int side:{0,sideStride}) for(int root:{Shoulder+side,Hip+side}) for(int bone:{root,root+1,root+2}) {
        int trunk=root==Shoulder+side?Chest:Root;
        body.rotation[bone]=rotation[trunk];
        body.at[bone]=joint[root]+rotation[trunk]*(rig.bind[bone]-rig.bind[root]);
    }
    for(int limb:{0,1}) {
        int side=limb?rear:lead,hip=Hip+side;
        Vec thigh=rotation[Root]*through<Leg>(beats,time,[&](const Beat &beat) {return beat.leg[limb];}).thigh(side);
        body.rotation[hip]=align(rotation[Root]*(rig.bind[hip+1]-rig.bind[hip]),thigh)*rotation[Root];
        body.at[hip+1]=joint[hip]+thigh*rig.span(hip,hip+1);
    }
    float low=bodyLow(rig,fighter,body);
    float carried=clip.carry.weight(time);
    if(carried>0) for(int limb:{0,1}) {
        int side=limb?rear:lead;
        Leg leg=through<Leg>(beats,time,[&](const Beat &beat) {return beat.leg[limb];});
        Vec bend=joint[Hip+side]+rotation[Root]*(leg.thigh(side)*rig.span(Hip+side,Knee+side));
        Vec end=bend+rotation[Root]*(leg.shin(side)*rig.span(Knee+side,Ankle+side));
        low=std::min(low,mix(low,std::min(bend.y-.080f*scale,end.y-.070f*scale),carried));
    }
    room=low;
    lift(over(-low+.0015f,0,.012f)*(1-home));
    float knelt=ramp(clip.kneel[0],clip.kneel[1],time)*(1-ramp(clip.kneel[2],clip.kneel[3],time));
    if(knelt>0) {
        float thigh=rig.span(Hip+rear,Knee+rear),away=length(flat(joint[Hip+rear]-kneel));
        float height=kneel.y+std::sqrt(std::max(.0004f,sq(thigh)-sq(away)));
        lift((height-joint[Hip+rear].y)*knelt);
    }
    Basis shoe[2];
    float flex[2],grounded[2],curls[2];
    Vec spots[2],bends[2];
    Basis grounds[2];
    for(int limb:{0,1}) {
        int side=limb?rear:lead,foot=side/sideStride,hip=Hip+side,ankle=Ankle+side;
        const Hold &hold=limb?clip.toes:clip.foot;
        Vec &at=spots[limb],&bend=bends[limb];
        at=guard.at[ankle];
        bend=guard.at[Knee+side]-guard.at[hip];
        grounds[limb]=guard.rotation[ankle];
        curls[limb]=guard.forefoot[foot];
        float swing=math::sin(pi*ramp(hold.from,hold.set,time));
        if(limb) {
            float stepped=ramp(clip.step[0],clip.step[1],time);
            const float tuck=clip.tuck;
            Basis toes=facing(stage.forward)*yaw(-8*stage.lead*degrees)*pitch(tuck);
            at=mix(stage(hold.at),at,stepped);
            curls[limb]=mix(tuck,curls[limb],stepped);
            grounds[limb]=blendBasis(toes,grounds[limb],stepped);
            at.y=soleHeight(grounds[limb],rig,foot,curls[limb])+.045f*math::sin(pi*stepped)+.02f*swing;
            Vec down=clip.kneel[0]<forever?up*-.5f:up*.35f;
            bend=mix(stage.forward*.9f+down-stage.across*.1f,bend,ramp(clip.stand,clip.end,time));
        } else {
            float height=at.y;
            at=mix(stage({.15f,0,.25f}),at,ramp(.72f,.86f,time));
            at.y=height+.06f*swing;
            bend=mix(stage.forward+up*.35f+stage.across*mix(.18f,.35f,math::sin(pi*ramp(hold.from,hold.set+.12f,time))),bend,home);
        }
        grounded[limb]=hold.weight(time);
        const Hold &launch=clip.launch[limb];
        if(float pressed=launch.weight(time);pressed>0) {
            float heel=.45f+.45f*ramp(launch.lift-.14f,launch.clear,time);
            grounds[limb]=facing(stage.forward)*yaw(launch.turn*stage.lead*degrees)*pitch(heel);
            at=stage(launch.at);
            at.y=soleHeight(grounds[limb],rig,foot,heel);
            bend=heading(launch.turn);
            bend=stage.across*bend.x+stage.forward*bend.z+up*.35f;
            curls[limb]=heel;
            grounded[limb]=pressed;
        }
        float reach=(rig.span(hip,Knee+side)+rig.span(Knee+side,ankle))*.995f;
        Vec offset=joint[hip]-at;
        grounded[limb]*=mix(1-ramp(.90f,1,length(flat(offset))/reach),1.f,home);
        float most=std::sqrt(std::max(.01f,sq(reach)-length2(flat(offset))));
        lift(std::max(under(offset.y,most,.02f)-offset.y,-std::max(0.f,room))*grounded[limb]*(1-home));
    }
    auto swing=[](Vec from,Vec to,float share) {return partialRotation(align(from,to),share)*from;};
    for(int limb:{0,1}) {
        int side=limb?rear:lead,foot=side/sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        float upper=rig.span(hip,knee),lower=rig.span(knee,ankle),set=grounded[limb];
        Leg leg=through<Leg>(beats,time,[&](const Beat &beat) {return beat.leg[limb];});
        Vec thigh=rotation[Root]*leg.thigh(side),shin=rotation[Root]*leg.shin(side);
        Vec bent=jointIK(joint[hip],spots[limb],bends[limb],upper,lower);
        if(limb&&time>clip.toes.from&&clip.kneel[0]<forever) {
            Vec resting=joint[hip]+unit(kneel-joint[hip],-up)*upper;
            bent=mix(resting,bent,ramp(clip.kneel[2],clip.kneel[3],time));
        }
        thigh=swing(thigh,unit(bent-joint[hip]),set);
        float floor=mix(.082f,.03f,limb?knelt:0.f)*scale;
        if(set<1||time<std::min(clip.kneel[2],clip.stand)) thigh=overMat(thigh,joint[hip].y,upper,floor,stage.forward);
        joint[knee]=joint[hip]+thigh*upper+flat(doll.deflection[foot])*(.5f*(1-set));
        shin=folded(thigh,swing(shin,unit(spots[limb]-joint[knee]),set),stage.across);
        if(set<1) shin=overMat(shin,joint[knee].y,lower,mix(.075f*scale,std::min(.075f*scale,spots[limb].y),set),stage.forward);
        Basis calf=frameOf(-shin,thigh)*pitch(mix(46.f,mix(28.f,4.f,ramp(.5f,.9f,-shin.y)),ramp(.2f,.7f,std::abs(shin.y)))*degrees);
        rotation[ankle]=partialRotation(grounds[limb]*calf.inverse(),set)*calf;
        pose.forefoot[foot]=curls[limb]*set;
        const Hold &hold=limb?clip.toes:clip.foot;
        float skim=.05f*math::sin(pi*ramp(hold.from,hold.set,time))*(1-set);
        if(set<1) shin=overMat(shin,joint[knee].y,lower,soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot])+skim,stage.forward);
        if(set<1) shin=splayed(thigh,shin);
        joint[ankle]=joint[knee]+shin*lower;
        shoe[foot]=rotation[ankle];
        flex[foot]=pose.forefoot[foot];
    }
    float posted[2];
    Basis palms[2];
    for(int limb:{0,1}) {
        int side=limb?rear:lead,index=side/sideStride,shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
        float hand=side?-1.f:1.f,upper=rig.span(shoulder,elbow),fore=rig.span(elbow,wrist);
        auto local=[&](Vec v) {return rotation[Chest]*Vec{v.x*hand,v.y,v.z};};
        Vec at=through<Vec>(beats,time,[&](const Beat &beat) {return beat.arm[limb].at;});
        Vec pole=through<Vec>(beats,time,[&](const Beat &beat) {return beat.arm[limb].pole;});
        Vec target=mix(joint[shoulder]+local(at)*(upper+fore),joint[shoulder]+guard.at[wrist]-guard.at[shoulder],home);
        Vec bend=mix(unit(local(pole)),unit(guard.at[elbow]-guard.at[shoulder]),home);
        const Hold &hold=clip.palm[limb];
        float set=hold.weight(time);
        Vec spot=stage(hold.at);
        spot.y=(fighter.id?.0462f:.040f)+.0005f;
        target=mix(target,spot,set)+up*(.05f*math::sin(pi*ramp(hold.lift,hold.clear,time))+.05f*math::sin(pi*ramp(hold.from,hold.set,time)));
        Vec outward=stage.across*(limb?-1.f:1.f);
        bend=mix(bend,unit(local({.55f,-.8f,0})),set);
        float push=limb?0.f:clip.thigh.weight(time);
        if(push>0) {
            Vec top=mix(joint[Hip+side],joint[Knee+side],.86f)+up*(.095f*scale);
            target=mix(target,top,push);
            bend=mix(bend,unit(outward*.9f+up*.2f-stage.forward*.2f),push);
        }
        target.y=std::max(target.y,.045f*scale);
        target=elbowRoom(joint[shoulder],target,upper,fore,rotation[Chest].z);
        target=softenReach(joint[shoulder],target,upper+fore,.012f);
        joint[elbow]=jointIK(joint[shoulder],target,bend,upper,fore);
        joint[elbow]=floorHinge(joint[shoulder],target,joint[elbow],.062f*scale);
        joint[wrist]=target;
        anatomy::humanArm(pose,fighter.pose,rig,side,clip.kneel[0]<forever?set:0.f,.055f*scale);
        posted[index]=set;
        Vec fingers=yaw(hold.turn*stage.lead*degrees)*stage.forward;
        Basis flatPalm=jointFrame(unit(fingers+up*.05f),-up);
        if(push>0) flatPalm=jointFrame(unit(joint[Knee+side]-joint[Hip+side]-outward*.15f),unit(joint[Hip+side]-joint[Knee+side])*.2f-up);
        palms[index]=flatPalm*jointFrame(rig.handAxis(side),rig.palm[index]).inverse();
        pose.grip[index]=mix(mix(.35f,.10f,std::max(set,push)),guard.grip[index],home);
        pose.post[index]=set;
        if(push>posted[index]) posted[index]=push;
    }
    rotateLimbs(pose,rig);
    for(int index:{0,1}) {
        int side=index*sideStride,wrist=Wrist+side;
        rotation[Ankle+side]=shoe[index];
        pose.forefoot[index]=flex[index];
        Basis open=blendBasis(rotation[wrist],guard.rotation[wrist],home);
        rotation[wrist]=partialRotation(palms[index]*open.inverse(),posted[index])*open;
        pose.knuckles[index]=rotation[wrist]*rig.handAxis(side);
        anatomy::humanWrist(pose,rig,side,posted[index]);
    }
    supportHands(pose,rig);
    pose.expansion=mix(fighter.landedBreath(),guard.expansion,home);
    return pose;
}
void clearMat(Pose &pose,const Rig &rig,const Fighter &fighter) {
    auto &joint=pose.at;
    float scale=fighter.stats().height/1.8f;
    float low=bodyLow(rig,fighter,pose);
    float rise=rising::over(.0015f-low,0,.004f);
    for(Vec &point:joint) point.y+=rise;
    Basis wrists[]={pose.rotation[Wrist],pose.rotation[RWrist]};
    for(int side:{0,sideStride}) for(int root:{Shoulder+side,Hip+side}) {
        bool leg=root==Hip+side;
        float end=leg?soleHeight(pose.rotation[Ankle+side],rig,side/sideStride,pose.forefoot[side/sideStride]):.045f*scale;
        for(int bone:{root,root+1}) {
            float span=rig.span(bone,bone+1),floor=bone==root?(leg?.080f:.060f)*scale:end;
            Vec limb=rising::overMat((joint[bone+1]-joint[bone])/span,joint[bone].y,span,floor,fighter.forward);
            Vec shift=joint[bone]+limb*span-joint[bone+1];
            joint[bone+1]+=shift;
            if(bone==root) joint[bone+2]+=shift;
        }
    }
    rotateLimbs(pose,rig);
    for(int side:{0,1}) {
        pose.rotation[Wrist+side*sideStride]=wrists[side];
        pose.knuckles[side]=wrists[side]*rig.handAxis(side*sideStride);
    }
}
}
