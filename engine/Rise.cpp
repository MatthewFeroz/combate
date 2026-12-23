#include "Motion.hpp"
#include "Contact.hpp"
#include "Fitted.hpp"
#include "Anatomy.hpp"
#include <vector>

namespace fl {
namespace rising {
using anatomy::degrees;
constexpr float forever=9;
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
    float left=0;
};
struct Hold {
    float from,set,lift,clear;
    Vec at;
    float turn=0;
    float weight(float time) const {return ramp(from,set,time)*(1-ramp(lift,clear,time));}
};
struct Tread {
    float from,set,lift=0,land=0;
    Vec at;
    float turn=0;
};
struct Clip {
    std::vector<Beat> beats;
    Hold palm[2];
    Tread tread[2];
    float sink,round=0,stand,end;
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
constexpr float blade=-24,leadBall=.46f,roundabout=-156;
constexpr Vec rearBall{-.21f,0,-.16f};
Clip standUp(const Stage &stage,Vec from,float turn,const Basis &resting,float bent) {
    auto lain=[&](float x,float y,float z) {return from+heading(90-turn)*x+up*y+heading(-turn)*z;};
    auto over=[&](float left,float x,float y,float z) {return rearBall+heading(left+90+blade)*x+up*y+heading(left+blade)*z;};
    float whole=-turn-blade,side=turn>0?1.f:-1.f,far=ramp(30,120,std::abs(whole));
    auto facing=[&](float left,float bend,float lean) {return stage.upright(whole*left+blade,bend,lean);};
    auto lead=[&](float angle) {return side*angle*far;};
    Arm guard{{.13f,-.24f,.63f},{.8f,-.6f,0}},prop{{.50f,-.70f,-.25f},{.5f,-.3f,-.7f}};
    Clip clip;
    clip.beats={
        {.21f,from,resting,{0,bent,0},{0,20,0},{{18,8,28},{18,8,28}},{{{.40f,-.60f,.25f},{.8f,-.4f,0}},{{.50f,-.60f,.05f},{.8f,-.4f,0}}},whole},
        {.32f,lain(0,0,0),blendBasis(facing(1,-79,-6),resting,.67f),{0,28,0},{0,36,0},{{62,8,96},{60,14,92}},{guard,prop},whole},
        {.485f,lain(0,0,.01f),blendBasis(facing(1,-56,-16),resting,.275f),{0,27,-4},{0,26,0},{{88,8,110},{86,20,124}},{guard,prop},whole},
        {.60f,lain(-.01f,.20f,.03f),facing(1,-36,-24),{lead(4),17,-14},{lead(14),14,6},{{88,8,100},{84,22,132}},{guard,prop},whole},
        {.73f,lain(-.04f,.39f,.08f),facing(.94f,-28,-27),{lead(8),6,-22},{lead(20),8,10},{{88,8,95},{70,18,138}},{guard,prop},whole*.94f},
        {.88f,over(whole*.80f,.15f,.43f,-.01f),facing(.80f,2,-16),{lead(9),12,-12},{lead(24),0,6},{{90,8,90},{78,14,130}},{guard,{{.30f,-.50f,.35f},{.6f,-.7f,-.2f}}},whole*.80f},
        {1.01f,over(whole*.62f,.14f,.51f,-.03f),facing(.62f,21,-5),{lead(9),16,-3},{lead(24),-12,0},{{85,8,90},{80,8,120}},{guard,{{.10f,-.35f,.55f},{.5f,-.8f,-.2f}}},whole*.62f},
        {1.12f,over(whole*.41f,.14f,.60f,0),facing(.41f,26,0),{lead(10),16,0},{lead(20),-16,0},{{70,8,80},{60,8,95}},{guard,{{.05f,-.20f,.55f},{.5f,-.8f,-.2f}}},whole*.41f},
        {1.23f,over(whole*.20f,.17f,.69f,.05f),facing(.20f,21,0),{lead(6),14,0},{lead(12),-14,0},{{50,8,60},{40,8,75}},{{{.05f,.05f,.58f},{.7f,-.8f,0}},{{.05f,0,.50f},{.5f,-.8f,-.2f}}},whole*.20f},
        {1.35f,over(whole*.07f,.20f,.79f,.09f),facing(.07f,15,0),{0,12,0},{0,-12,0},{{38,8,48},{20,8,55}},{{{.05f,.18f,.50f},{.6f,-.8f,0}},{{.05f,.15f,.45f},{.5f,-.8f,-.2f}}},whole*.07f},
        {1.46f,{0,.875f,0},facing(0,11,0),{-8,6,0},{0,-8,0},{{30,8,40},{0,0,40}},{{{.05f,.25f,.45f},{.6f,-.8f,0}},{{.05f,.25f,.45f},{.5f,-.8f,-.2f}}},0}};
    clip.tread[0]={.27f,.50f,.86f,1.26f,lain(.16f,0,leadBall),-turn+6};
    clip.tread[1]={.30f,.54f,.625f,.855f,lain(-.25f,0,.47f),-turn-14};
    clip.sink=1.38f;clip.round=side;
    clip.palm[1]={.36f,.54f,.83f,1.05f,lain(-.43f,0,-.05f),-turn-84};
    clip.palm[0]={forever,forever+1,forever+2,forever+3,{}};
    clip.stand=1.18f;clip.end=1.46f;
    return clip;
}
float wrapped(float angle) {return angle-360*std::round(angle/360);}
Clip backOver(const Stage &stage,Vec from,float turn,float travel,const Basis &resting,float bent) {
    Vec path=Vec{}-from;
    path.y=0;
    float lay=wrapped(travel+180),spin=wrapped(-turn-lay);
    auto along=[&](float share,float y) {return from+path*share+up*y;};
    auto over=[&](float yaw,float bend,float lean) {return stage.upright(yaw,bend,lean);};
    auto beside=[&](float x) {return along(.76f,0)+heading(lay*.9f)*.38f+heading(lay*.9f+90)*x;};
    Arm tucked{{.20f,.02f,.62f},{1,-.25f,0}},ear{{.36f,.42f,.30f},{.8f,-.2f,.5f}},reach{{.22f,.10f,.60f},{.8f,-.5f,0}},guard{{.10f,-.15f,.66f},{.8f,-.6f,0}};
    Clip clip;
    clip.beats={
        {-.14f,from,resting,{0,bent,0},{0,20,0},{{75,8,80},{75,8,80}},{tucked,tucked},lay},
        {0,along(.01f,0),blendBasis(over(lay+spin*.90f,-88,0),resting,.2f),{0,24,0},{0,34,0},{{108,8,108},{108,8,108}},{tucked,tucked},lay},
        {.14f,along(.07f,0),over(lay+spin*.70f,-112,-6),{0,34,0},{0,42,-10},{{116,8,112},{116,10,112}},{tucked,tucked},lay},
        {.28f,along(.24f,0),over(lay+spin*.48f,-151,-24),{0,36,0},{0,44,-26},{{114,8,100},{112,10,100}},{ear,tucked},lay},
        {.41f,along(.48f,0),over(lay*.96f+spin*.25f,-196,-30),{0,34,0},{0,44,-28},{{116,8,95},{112,10,85}},{ear,reach},lay},
        {.54f,along(.74f,.60f),over(lay*.82f+spin*.09f,-240,-20),{0,31,0},{0,32,-16},{{112,8,95},{98,8,60}},{ear,reach},lay*.82f},
        {.66f,along(.94f,.66f),over(lay*.56f,-282,-6),{0,27,0},{0,0,-4},{{112,8,92},{88,6,60}},{ear,reach},lay*.56f},
        {.80f,{-.04f,.67f,-.05f},over(lay*.28f+blade*.5f,-312,0),{0,23,0},{0,-20,0},{{95,8,90},{70,4,75}},{guard,guard},lay*.28f},
        {.95f,{-.02f,.75f,-.03f},over(lay*.08f+blade*.8f,-328,0),{0,18,0},{0,-18,0},{{65,8,70},{45,4,75}},{guard,{{.05f,-.10f,.55f},{.5f,-.8f,-.2f}}},lay*.08f},
        {1.15f,{0,.84f,-.01f},over(blade,-340,0),{0,14,0},{0,-14,0},{{42,8,52},{15,2,55}},{{{.05f,.12f,.52f},{.7f,-.8f,0}},{{.05f,.12f,.48f},{.5f,-.8f,-.2f}}},0},
        {1.46f,{0,.875f,0},over(blade,-349,0),{-8,6,0},{0,-8,0},{{30,8,40},{0,0,40}},{{{.05f,.25f,.45f},{.6f,-.8f,0}},{{.05f,.25f,.45f},{.5f,-.8f,-.2f}}},0}};
    clip.tread[0]={.62f,.78f};
    clip.tread[1]={.42f,.66f};
    clip.sink=1.25f;
    clip.palm[1]={.50f,.63f,.68f,.82f,beside(-.27f),lay*.9f};
    clip.palm[0]={.47f,.60f,.67f,.81f,beside(.27f),lay*.9f};
    clip.stand=1.08f;clip.end=1.46f;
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
        float share=doll.rollTime/exit;
        return mix(-.14f,doll.forwardRoll()?.64f:rearPlant,doll.forwardRoll()?mix(share,sq(share),.10f):share);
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
    const Basis &resting=doll.start.rotation[Root];
    float bent,side,twist;
    anatomy::trunk(resting,doll.start.rotation[Chest],bent,side,twist);
    bent/=anatomy::degrees;
    if(doll.shoulderRoll()) return rising::backOver(stage,from,turn,rising::bearing(doll.aim,doll.escape,stage.lead),resting,bent);
    return rising::standUp(stage,from,turn+(turn<rising::roundabout?360:0),resting,bent);
}
static void planGround(Fighter &fighter) {
    Doll &doll=fighter.doll;
    Vec spine=fighter.pose.at[Neck]-fighter.pose.at[Root];
    doll.heading=length2(flat(spine))>sq(.12f)?-unit(flat(spine)):fighter.forward;
    doll.origin=flat(fighter.pose.at[Root]);
    doll.start=fighter.pose;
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
    Vec shift=Vec{rising::rearBall.x,0,.02f}-rising::heading(turn+90)*rising::rearBall.x-rising::heading(turn)*rising::rearBall.z;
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
    room=low;
    lift(over(-low+.0015f,0,.012f)*(1-home));
    float left=through<float>(beats,time,[](const Beat &beat) {return beat.left;});
    Vec pivot=ballPivot(fighter.id),spots[2],bends[2],balls[2];
    Basis grounds[2];
    float grounded[2],curls[2],lifted[2];
    auto flatten=[&](Basis turn) {return facing(unit(flat(turn.z),stage.forward));};
    for(int limb:{0,1}) {
        int ankle=Ankle+(limb?rear:lead);
        balls[limb]=stage.point(guard.at[ankle]+guard.rotation[ankle]*pivot);
        balls[limb].y=0;
    }
    for(int limb:{0,1}) {
        int side=limb?rear:lead,foot=side/sideStride,hip=Hip+side,ankle=Ankle+side;
        Basis standing=guard.rotation[ankle],flatFoot=flatten(standing);
        const Tread &tread=clip.tread[limb];
        Vec ball=balls[limb];
        float curl=guard.forefoot[foot],planted=ramp(tread.from,tread.set,time);
        float settled=ramp(limb?tread.set:clip.stand,clip.sink,time),peel=limb?1.f*(1-ramp(.95f,1.44f,time)):.35f*(1-settled);
        float ahead=left*clip.round<0?16:48,lag=limb?left*(1-ahead/std::sqrt(sq(left)+sq(ahead))):0;
        Basis turned=yaw(lag*stage.lead*degrees)*blendBasis(flatFoot,standing,settled);
        lifted[limb]=math::sin(pi*planted);
        if(tread.land>0) {
            float stepped=ramp(tread.lift,tread.land,time);
            Vec before=tread.at-balls[1],after=ball-balls[1];
            float reach=length(after-before);
            if(limb) ball=balls[1]+before*(1-stepped)+heading(tread.turn-90)*(.01f*math::sin(pi*stepped));
            else {
                float r0=length(before),r1=length(after),a0=math::atan2(before.x,before.z),sweep=math::atan2(after.x,after.z)-a0;
                sweep-=2*pi*std::round(sweep/(2*pi));
                if(sweep*clip.round<-.6f) sweep+=2*pi*clip.round;
                float radius=mix(r0,r1,stepped)-.16f*ramp(.6f,2.2f,std::abs(sweep))*math::sin(pi*stepped);
                ball=balls[1]+heading((a0+sweep*stepped)/degrees)*radius;
            }
            float final=bearing(stage.forward,flatFoot.z,stage.lead)+lag;
            float sole=mix(tread.turn,final,stepped);
            turned=blendBasis(facing(stage.forward)*yaw(sole*stage.lead*degrees),turned,ramp(.8f,1,stepped));
            peel=limb?peel*ramp(.35f,.95f,stepped):.55f*ramp(tread.lift-.06f,tread.lift+.06f,time)*(1-ramp(.45f,.95f,stepped));
            lifted[limb]+=ramp(.02f,.25f,reach)*(limb?1.f:1.4f)*math::sin(pi*stepped);
        }
        curls[limb]=curl+peel;
        grounds[limb]=turned*pitch(peel);
        Vec at=stage(ball)-grounds[limb]*pivot;
        at.y=soleHeight(grounds[limb],rig,foot,curls[limb])+.045f*scale*lifted[limb];
        spots[limb]=at;
        Vec knees=unit(flat(rotation[Root].z)+flat(rotation[Root].y)*std::max(0.f,-rotation[Root].z.y),stage.forward);
        Vec outward=rotation[Root].x*(side?-1.f:1.f);
        bends[limb]=mix(unit(knees+unit(flat(turned.z))*.6f)+outward*(limb&&tread.land>0?mix(.6f,.22f,ramp(tread.land,tread.land+.3f,time)):doll.rollTime<0?.30f:.22f)+up*(limb?.35f-.5f*ramp(tread.lift-.04f,tread.land,time)*(1-ramp(tread.land,clip.sink,time)):.35f),guard.at[Knee+side]-guard.at[hip],home);
        grounded[limb]=planted;
        float reach=(rig.span(hip,Knee+side)+rig.span(Knee+side,ankle))*.995f;
        Vec offset=joint[hip]-at;
        float most=std::sqrt(std::max(.01f,sq(reach)-length2(flat(offset))));
        lift(std::max(under(offset.y,most,.02f)-offset.y,-std::max(0.f,room))*grounded[limb]*(1-home));
    }
    Basis shoe[2];
    float flex[2];
    auto swing=[](Vec from,Vec to,float share) {return partialRotation(align(from,to),share)*from;};
    for(int limb:{0,1}) {
        int side=limb?rear:lead,foot=side/sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        float upper=rig.span(hip,knee),lower=rig.span(knee,ankle),set=grounded[limb];
        Leg leg=through<Leg>(beats,time,[&](const Beat &beat) {return beat.leg[limb];});
        Vec thigh=rotation[Root]*leg.thigh(side),shin=rotation[Root]*leg.shin(side);
        Vec bent=jointIK(joint[hip],spots[limb],bends[limb],upper,lower);
        thigh=swing(thigh,unit(bent-joint[hip]),set);
        float floor=.082f*scale;
        if(set<1) thigh=overMat(thigh,joint[hip].y,upper,floor,stage.forward);
        joint[knee]=joint[hip]+thigh*upper+flat(doll.deflection[foot])*(.5f*(1-set));
        shin=folded(thigh,swing(shin,unit(spots[limb]-joint[knee]),set),stage.across);
        if(set<1) shin=overMat(shin,joint[knee].y,lower,mix(.075f*scale,std::min(.075f*scale,spots[limb].y),set),stage.forward);
        Basis calf=frameOf(-shin,thigh)*pitch(mix(46.f,mix(28.f,4.f,ramp(.5f,.9f,-shin.y)),ramp(.2f,.7f,std::abs(shin.y)))*degrees);
        rotation[ankle]=partialRotation(grounds[limb]*calf.inverse(),set)*calf;
        pose.forefoot[foot]=curls[limb]*set;
        float skim=.05f*lifted[limb]*(1-set);
        if(set<1) {
            Vec clear=overMat(shin,joint[knee].y,lower,soleHeight(rotation[ankle],rig,foot,pose.forefoot[foot])+skim,stage.forward);
            shin=swing(splayed(thigh,clear),shin,ramp(.5f,1,set));
        }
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
        bend=mix(bend,unit(local({.55f,-.8f,0})),set);
        target.y=std::max(target.y,.045f*scale);
        target=elbowRoom(joint[shoulder],target,upper,fore,rotation[Chest].z);
        target=softenReach(joint[shoulder],target,upper+fore,.012f);
        joint[elbow]=jointIK(joint[shoulder],target,bend,upper,fore);
        joint[elbow]=floorHinge(joint[shoulder],target,joint[elbow],.062f*scale);
        joint[wrist]=target;
        anatomy::humanArm(pose,fighter.pose,rig,side,set,.055f*scale);
        posted[index]=set;
        Vec fingers=yaw(hold.turn*stage.lead*degrees)*stage.forward;
        Basis flatPalm=jointFrame(unit(fingers+up*.05f),-up);
        palms[index]=flatPalm*jointFrame(rig.handAxis(side),rig.palm[index]).inverse();
        pose.grip[index]=mix(mix(.35f,.10f,set),guard.grip[index],home);
        pose.post[index]=set;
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
