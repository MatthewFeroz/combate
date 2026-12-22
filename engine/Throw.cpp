#include "Motion.hpp"
#include "Anatomy.hpp"
#include "Deform.hpp"
#include <span>

namespace fl::keyed {
struct Key {float time;float value[5];};
struct Hold {float time;char frame;float value[3];};
}
#include "ThrowKeys.inl"

namespace fl {
namespace keyed {
struct Track {
    std::span<const Key> pelvis,turn,chest,head,foot[2],lift[2],air[2],pole[2];
    std::span<const Hold> hand[2];
};
struct Script {
    Track thrower,thrown;
    float start,rush,settle,offset;
    float step[2][2],swing,lift,sleeve;
    bool reap=false;
    float draw[2]={},hook[2]={};
    float film(float age) const {return start+age/ticksPerSecond+rush*(1-sq(1-sat(age/settle)));}
};
const Script bodyDrop={
    {bodyDropThrower_pelvis,bodyDropThrower_turn,bodyDropThrower_chest,bodyDropThrower_head,{bodyDropThrower_footL,bodyDropThrower_footR},{},
     {bodyDropThrower_airL,bodyDropThrower_airR},{bodyDropThrower_poleL,bodyDropThrower_poleR},{bodyDropThrower_handL,bodyDropThrower_handR}},
    {bodyDropThrown_pelvis,bodyDropThrown_turn,bodyDropThrown_chest,bodyDropThrown_head,{bodyDropThrown_footL,bodyDropThrown_footR},
     {bodyDropThrown_liftL,bodyDropThrown_liftR},{bodyDropThrown_airL,bodyDropThrown_airR},{bodyDropThrown_poleL,bodyDropThrown_poleR},{bodyDropThrown_handL,bodyDropThrown_handR}},
    5.62f,.158f,24.f,-.11f,{{5.76f,5.98f},{5.62f,5.77f}},.20f,6.02f,5.93f};
const Script hipThrow={
    {hipThrowThrower_pelvis,hipThrowThrower_turn,hipThrowThrower_chest,hipThrowThrower_head,{hipThrowThrower_footL,hipThrowThrower_footR},{},
     {hipThrowThrower_airL,hipThrowThrower_airR},{hipThrowThrower_poleL,hipThrowThrower_poleR},{hipThrowThrower_handL,hipThrowThrower_handR}},
    {hipThrowThrown_pelvis,hipThrowThrown_turn,hipThrowThrown_chest,hipThrowThrown_head,{hipThrowThrown_footL,hipThrowThrown_footR},
     {hipThrowThrown_liftL,hipThrowThrown_liftR},{hipThrowThrown_airL,hipThrowThrown_airR},{hipThrowThrown_poleL,hipThrowThrown_poleR},{hipThrowThrown_handL,hipThrowThrown_handR}},
    5.96f,.22f,24.f,-.11f,{{6.12f,6.46f},{5.96f,6.20f}},.12f,6.55f,6.36f};
const Script outerReap={
    {outerReapThrower_pelvis,outerReapThrower_turn,outerReapThrower_chest,outerReapThrower_head,{outerReapThrower_footL,outerReapThrower_footR},{{},outerReapThrower_liftR},
     {outerReapThrower_airL,outerReapThrower_airR},{outerReapThrower_poleL,outerReapThrower_poleR},{outerReapThrower_handL,outerReapThrower_handR}},
    {outerReapThrown_pelvis,outerReapThrown_turn,outerReapThrown_chest,outerReapThrown_head,{outerReapThrown_footL,outerReapThrown_footR},
     {outerReapThrown_liftL,outerReapThrown_liftR},{outerReapThrown_airL,outerReapThrown_airR},{outerReapThrown_poleL,outerReapThrown_poleR},{outerReapThrown_handL,outerReapThrown_handR}},
    19.30f,.32f,26.f,0,{{19.30f,19.70f},{20.55f,20.60f}},.22f,20.f,99.f,true,{19.36f,19.72f},{20.16f,20.30f}};
const Script &script(Move move) {return move==HipThrow?hipThrow:move==ShoulderThrow?outerReap:bodyDrop;}

using Sample=std::array<float,5>;
Sample sample(std::span<const Key> keys,float time) {
    Sample out{};
    if(keys.empty()) return out;
    int last=int(keys.size())-1;
    if(time<=keys[0].time||time>=keys[last].time) {
        std::copy_n(keys[time<=keys[0].time?0:last].value,5,out.begin());
        return out;
    }
    int i=0;
    while(keys[i+1].time<time) i++;
    float span=keys[i+1].time-keys[i].time,s=(time-keys[i].time)/span,s2=s*s,s3=s2*s;
    for(int c=0;c<5;c++) {
        auto rate=[&](int j) {return (keys[j+1].value[c]-keys[j].value[c])/(keys[j+1].time-keys[j].time);};
        auto slope=[&](int j) {
            if(j==0||j==last) return 0.f;
            float a=rate(j-1),b=rate(j);
            if(a*b<=0) return 0.f;
            float before=keys[j].time-keys[j-1].time,after=keys[j+1].time-keys[j].time;
            float u=2*after+before,v=after+2*before;
            return (u+v)/(u/a+v/b);
        };
        out[c]=(2*s3-3*s2+1)*keys[i].value[c]+(s3-2*s2+s)*span*slope(i)+(3*s2-2*s3)*keys[i+1].value[c]+(s3-s2)*span*slope(i+1);
    }
    return out;
}
constexpr float degrees=pi/180;
struct Stage {
    Vec origin,along,across;
    Vec operator()(float x,float z) const {return origin+along*x+across*z;}
    Basis heading(float turn) const {
        Vec forward=along*math::cos(turn*degrees)-across*math::sin(turn*degrees);
        return facing(forward);
    }
};
Vec local(Basis frame,const float (&value)[3],float scale) {
    return (frame.y*value[1]+frame.z*value[2]-frame.x*value[0])*scale;
}
Basis tilted(Basis frame,float turn,float bend,float lean) {
    return frame*yaw(turn*degrees)*pitch(bend*degrees)*roll(lean*degrees);
}
Vec sternum(const Pose &pose) {return (pose.at[Shoulder]+pose.at[RShoulder])*.5f;}

Pose trunk(const Track &track,float film,float weight,const Stage &stage,const Fighter &fighter,const Rig &rig,float lean=0) {
    const Pose &start=fighter.interrupted;
    Pose pose=fighter.pose;
    auto hips=sample(track.pelvis,film),turn=sample(track.turn,film),chest=sample(track.chest,film),head=sample(track.head,film);
    turn[2]+=.4f*lean;
    chest[2]+=.6f*lean;
    Basis pelvis=tilted(stage.heading(turn[0]),0,turn[1],turn[2]);
    Basis ribs=tilted(pelvis,chest[0],chest[1],chest[2]);
    Basis skull=tilted(ribs,head[0],head[1],0);
    pose.at[Root]=mix(start.at[Root],stage(hips[0],hips[2])+up*(hips[1]/.94f*(rig.bind[Root].y-.012f)),weight);
    pose.rotation[Root]=blendBasis(start.rotation[Root],pelvis,weight);
    pose.rotation[Waist]=blendBasis(start.rotation[Waist],tilted(pelvis,.5f*chest[0],.5f*chest[1],.5f*chest[2]),weight);
    pose.rotation[Chest]=blendBasis(start.rotation[Chest],ribs,weight);
    pose.rotation[Neck]=blendBasis(start.rotation[Neck],tilted(ribs,.5f*head[0],.5f*head[1],0),weight);
    pose.rotation[Head]=blendBasis(start.rotation[Head],skull,weight);
    seatSpine(rig,pose,{});
    for(int side:{0,sideStride})
        pose.at[Shoulder+side]=shoulderSocket(pose,rig,side,pose.rotation[Chest]*(rig.bind[Shoulder+side]-rig.bind[Chest]));
    for(int side:{0,sideStride})
        pose.at[Hip+side]=pose.at[Root]+pose.rotation[Root]*(rig.bind[Hip+side]-rig.bind[Root]);
    return pose;
}
void legs(Pose &pose,const Script &script,bool thrower,float film,const Stage &stage,const Fighter &fighter,const Rig &rig,const Vec (&soles)[2],Basis (&shoes)[2],const Pose *reaper=nullptr) {
    const Track &track=thrower?script.thrower:script.thrown;
    float scale=fighter.stats().height/1.8f;
    for(int foot:{0,1}) {
        int side=foot*sideStride,hip=Hip+side,knee=Knee+side,ankle=Ankle+side;
        auto step=sample(track.foot[foot],film),air=sample(track.air[foot],film);
        float lifted=track.lift[foot].empty()?0.f:sample(track.lift[foot],film)[0];
        Basis startShoe=fighter.interrupted.rotation[ankle];
        Basis level=facing(unit(flat(startShoe.z),fighter.forward));
        Vec spot=flat(soles[foot]);
        float raise=0;
        if(thrower) {
            float from=script.step[foot][0],to=script.step[foot][1],moved=ramp(from,to,film);
            level=blendBasis(level,stage.heading(step[3]),moved);
            Vec goal=stage(step[0],step[1]);
            if(script.reap&&!foot) {
                float crossed=ramp(from,mix(from,to,.75f),film);
                Vec stride=goal-spot;
                spot+=stage.across*(dot(stride,stage.across)*crossed)+stage.along*(dot(stride,stage.along)*ramp(mix(from,to,.35f),to,film)-script.swing*math::sin(pi*crossed));
            } else spot=mix(spot,goal,moved);
            raise=std::max(step[2],.05f*math::sin(pi*moved));
            if(!script.reap&&!foot) spot-=stage.along*(script.swing*math::sin(pi*moved));
        } else if(script.reap&&foot) {
            float moved=ramp(script.draw[0],script.draw[1],film);
            Vec stride=stage.origin-spot;
            spot+=stride*moved;
            raise=std::min(.05f,.15f*length(stride))*math::sin(pi*moved);
        }
        Basis ground=level;
        if(script.reap&&!thrower&&!foot) level=blendBasis(level,stage.heading(step[3]),sat(step[4]/30));
        Basis shoe=level*pitch(step[4]*degrees);
        Vec pivot=ballPivot(fighter.id);
        Vec planted=spot+flat(ground*pivot-shoe*pivot);
        planted.y=soleHeight(shoe,rig,foot)+raise;
        planted.y=mix(std::max(soles[foot].y,planted.y),planted.y,ramp(script.start,script.start+.10f,film));
        if(script.reap&&!thrower) {
            float reach=(rig.span(hip,knee)+rig.span(knee,ankle))*.995f,drop=pose.at[hip].y-planted.y;
            planted=flat(pose.at[hip])+limit(flat(planted-pose.at[hip]),std::sqrt(std::max(0.f,sq(reach)-sq(drop))))+up*planted.y;
        }
        Vec pole=unit(pose.rotation[Root].z+level.z*1.2f)*(1-lifted)+pose.rotation[Root].z*lifted-pose.rotation[Root].x*(foot?.12f:-.12f);
        if(script.reap) pole=mix(unit(fighter.interrupted.at[knee]-mix(fighter.interrupted.at[hip],fighter.interrupted.at[ankle],.5f),pole),unit(pole),ramp(script.start,script.start+.22f,film));
        Vec floating=pose.at[Root]+local(pose.rotation[Root],{air[0],air[1],air[2]},scale);
        if(reaper&&foot) {
            Vec calf=mix(reaper->at[RKnee],reaper->at[RAnkle],.75f)-stage.along*(.145f*scale);
            floating=mix(calf,floating,ramp(script.hook[0],script.hook[1],film));
        }
        Vec target=mix(planted,floating,lifted);
        target.y=std::max(target.y,soleHeight(shoe,rig,foot));
        if(script.reap) target=pose.at[hip]+limit(target-pose.at[hip],(rig.span(hip,knee)+rig.span(knee,ankle))*.998f);
        pose.at[knee]=jointIK(pose.at[hip],target,pole,rig.span(hip,knee),rig.span(knee,ankle));
        if(reaper&&foot&&lifted>0) for(int pass=0;pass<8;pass++) {
            Vec shin=reaper->at[RKnee],heel=reaper->at[RAnkle];
            auto [s,t]=closestFractions(pose.at[knee],target,shin,heel);
            Vec gap=mix(pose.at[knee],target,s)-mix(shin,heel,t);
            float ahead=dot(gap,stage.along),beside=length2(gap)-sq(ahead);
            float room=std::sqrt(std::max(0.f,sq(.122f*scale)-beside))+ahead;
            room=mix(std::min(std::max(0.f,room)/std::max(s,.5f),.10f),std::max(0.f,.122f*scale-length(gap)),ramp(script.hook[0],script.hook[0]+.06f,film));
            target-=stage.along*room;
            target=pose.at[hip]+limit(target-pose.at[hip],(rig.span(hip,knee)+rig.span(knee,ankle))*.998f);
            pose.at[knee]=jointIK(pose.at[hip],target,pole,rig.span(hip,knee),rig.span(knee,ankle));
        }
        pose.at[ankle]=target;
        Vec shin=unit(pose.at[ankle]-pose.at[knee]);
        Vec toe=unit(pole-shin*dot(pole,shin));
        toe=unit(toe+shin*(thrower?.9f:.55f));
        Vec sole=unit(-shin-toe*dot(-shin,toe));
        shoes[foot]=blendBasis(shoe,Basis{cross(sole,toe),sole,toe},lifted);
        float floor=soleHeight(shoes[foot],rig,foot);
        if(script.reap&&target.y<floor) {
            target.y=floor;
            pose.at[knee]=jointIK(pose.at[hip],target,pole,rig.span(hip,knee),rig.span(knee,ankle));
            pose.at[ankle]=target;
        }
        pose.forefoot[foot]=0;
    }
}
struct Reach {Vec hand,pole;};
Reach reach(const Track &track,int hand,float film,const Pose &self,const Pose &thrower,const Pose &thrown,float scale) {
    auto grip=[&](const Hold &hold) {
        const Pose &body=hold.frame=='U'||hold.frame=='u'?thrown:thrower;
        switch(hold.frame) {
        case 'A': case 'U': return sternum(body)+local(body.rotation[Chest],hold.value,scale);
        case 'a': case 'u': return body.at[Root]+local(body.rotation[Root],hold.value,scale);
        case 'S': {
            Vec sleeve=mix(thrown.at[RElbow],thrown.fist(sideStride),hold.value[0]);
            return sleeve+unit(sternum(thrower)-sleeve)*(.040f*scale+hold.value[1]);
        }
        default: return mix(thrower.at[RElbow],thrower.fist(sideStride),hold.value[0])+unit(sternum(thrown)-thrower.at[RElbow])*(.045f*scale);
        }
    };
    auto keys=track.hand[hand];
    int i=0,last=int(keys.size())-1;
    while(i<last&&keys[i+1].time<=film) i++;
    Vec at=grip(keys[i]);
    if(i<last&&film>keys[0].time) at=mix(at,grip(keys[i+1]),ease((film-keys[i].time)/(keys[i+1].time-keys[i].time)));
    auto pole=sample(track.pole[hand],film);
    return {at,local(self.rotation[Chest],{pole[0],pole[1],pole[2]},1)};
}
Vec arm(Pose &pose,int hand,Reach goal,float weight,const Fighter &fighter,const Rig &rig) {
    int side=hand*sideStride,shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    const Pose &start=fighter.interrupted;
    Basis carry=pose.rotation[Chest]*start.rotation[Chest].inverse();
    Vec from=pose.at[shoulder]+carry*(start.fist(side)-start.at[shoulder]);
    Vec bend=carry*(start.at[elbow]-start.at[shoulder]);
    float upper=rig.span(shoulder,elbow),fore=rig.span(elbow,wrist),palm=length(rig.handAxis(side));
    Vec wanted=mix(from,goal.hand,weight);
    Vec target=elbowRoom(pose.at[shoulder],wanted,upper,fore+palm,pose.rotation[Chest].z);
    pose.at[elbow]=jointIK(pose.at[shoulder],target,mix(unit(bend),unit(goal.pole),weight),upper,fore+palm);
    pose.at[wrist]=mix(pose.at[elbow],target,fore/(fore+palm));
    pose.knuckles[hand]=unit(pose.at[wrist]-pose.at[elbow])*palm;
    pose.grip[hand]=mix(start.grip[hand],1.f,weight);
    return wanted-target;
}
std::array<Capsule,4> trunkSolids(const Pose &pose,float scale) {
    const auto &at=pose.at;
    Vec hips=at[Root]+pose.rotation[Root].y*(.02f*scale),chest=at[Chest]+pose.rotation[Chest].z*(.02f*scale);
    Vec skull=at[Head]+pose.rotation[Head]*Vec{0,.075f,.015f}*scale;
    return {{{hips,at[Waist],.135f*scale},{at[Waist],chest,.13f*scale},{chest,mix(chest,at[Neck],.6f),.14f*scale},{at[Neck],skull,.095f*scale}}};
}
std::array<Capsule,4> legSolids(const Pose &pose,float scale) {
    const auto &at=pose.at;
    return {{{at[Hip],at[Knee],.075f*scale},{at[Knee],at[Ankle],.055f*scale},{at[RHip],at[RKnee],.075f*scale},{at[RKnee],at[RAnkle],.055f*scale}}};
}
Vec apart(const Capsule &mine,const Capsule &other,Vec fallback) {
    auto [s,t]=closestFractions(mine.from,mine.to,other.from,other.to);
    Vec gap=mix(mine.from,mine.to,s)-mix(other.from,other.to,t);
    float depth=mine.radius+other.radius-length(gap);
    return depth>0?unit(gap,fallback)*depth:Vec{};
}
struct Girth {float hip[2],waist[2],chest[2],ribs[3],collar,skull,upper,fore,palm,thigh,shin;};
constexpr Girth girths[]={
    {{.030f,.180f},{.055f,.182f},{.037f,.178f},{.120f,.205f,.100f},.135f,.100f,.088f,.074f,.040f,.122f,.090f},
    {{.005f,.155f},{.060f,.158f},{.040f,.160f},{.105f,.200f,.095f},.135f,.100f,.078f,.054f,.038f,.115f,.066f}};
constexpr float bodyPress=.030f,armPress=.004f,chestLean=26;
using Solids=std::vector<Capsule>;
Solids fittedTrunk(const Pose &pose,int id) {
    const auto &at=pose.at;
    const Girth &g=girths[id];
    Vec hips=at[Root]+pose.rotation[Root].z*g.hip[0],waist=at[Waist]+pose.rotation[Waist].z*g.waist[0];
    Vec chest=at[Chest]+pose.rotation[Chest].z*g.chest[0],collar=at[Chest]+pose.rotation[Chest].y*.11f,wide=pose.rotation[Chest].x*.07f;
    return {{hips,waist,std::min(g.hip[1],g.waist[1])},{waist,chest,std::min(g.waist[1],g.chest[1])},
            {collar-wide,collar+wide,g.collar},{at[Neck],at[Head]+pose.rotation[Head]*Vec{0,.075f,.015f},g.skull},
            {at[Shoulder],at[Shoulder],g.upper},{at[RShoulder],at[RShoulder],g.upper}};
}
Solids fittedLegs(const Pose &pose,int id) {
    const auto &at=pose.at;
    const Girth &g=girths[id];
    return {{at[Hip],at[Knee],g.thigh},{at[RHip],at[RKnee],g.thigh},{at[Knee],at[Ankle],g.shin},{at[RKnee],at[RAnkle],g.shin}};
}
float parting(const Pose &pose,int id,const Pose &other,int otherId,Vec away) {
    auto trunk=fittedTrunk(other,otherId),mine=fittedTrunk(pose,id),legs=fittedLegs(other,otherId),own=fittedLegs(pose,id);
    float shift=0;
    for(int pass=0;pass<14;pass++) {
        float deep=0;
        auto test=[&](Capsule body,float far,const Solids &solids,int count) {
            body.from+=away*shift;
            body.to+=away*(shift*far);
            body.radius-=bodyPress;
            for(int i=0;i<count;i++) deep=std::max(deep,length(apart(body,solids[i],up)));
        };
        for(const auto &body:mine) {test(body,1,trunk,6);test(body,1,legs,2);}
        for(int leg:{0,1}) {test(own[leg],.5f,trunk,3);test(own[leg],.5f,legs,2);}
        if(deep<.0005f) break;
        shift+=deep;
    }
    return std::min(shift,.30f);
}
float clearance(const Pose &pose,const float (&lifted)[2],float scale,const Pose &other,float otherScale,Vec away) {
    auto trunk=trunkSolids(other,otherScale),mine=trunkSolids(pose,scale);
    auto legs=legSolids(other,otherScale),own=legSolids(pose,scale);
    auto deepest=[&](float shift) {
        float depth=0;
        auto test=[&](Capsule body) {
            body.from+=away*shift;body.to+=away*shift;
            for(auto solid:trunk) {solid.radius+=.045f*scale;depth=std::max(depth,length(apart(body,solid,up)));}
            for(const auto &solid:legs) depth=std::max(depth,length(apart(body,solid,up)));
        };
        for(const auto &body:mine) test(body);
        for(int leg:{0,1}) if(lifted[leg]>.05f) {
            Capsule thigh=own[2*leg];
            thigh.radius*=lifted[leg];
            test(thigh);
        }
        return depth;
    };
    float shift=0;
    for(int pass=0;pass<12;pass++) {
        float depth=deepest(shift);
        if(depth<.0005f) break;
        shift+=depth;
    }
    return std::min(shift,.30f);
}
void add(Solids &solids,const Solids &more) {solids.insert(solids.end(),more.begin(),more.end());}
Solids fittedArm(const Pose &pose,int id,int hand) {
    int side=hand*sideStride;
    const auto &at=pose.at;
    const Girth &g=girths[id];
    return {{at[Shoulder+side],at[Elbow+side],g.upper},{at[Elbow+side],at[Wrist+side],g.fore},{at[Wrist+side],pose.fist(side),g.palm}};
}
Solids fittedRibs(const Pose &pose,int id) {
    const auto &at=pose.at;
    const float (&ribs)[3]=girths[id].ribs;
    Solids sides;
    for(float side:{-ribs[0],ribs[0]}) {
        Vec out=pose.rotation[Chest].x*side+pose.rotation[Chest].z*(ribs[1]-ribs[2]);
        sides.push_back({at[Waist]+out,at[Chest]+pose.rotation[Chest].y*.06f+out,ribs[2]});
    }
    return sides;
}
float trunkGap(const Pose &pose,int id,const Pose &other,int otherId,Vec shift) {
    auto mine=fittedTrunk(pose,id),trunk=fittedTrunk(other,otherId);
    add(mine,fittedRibs(pose,id));
    add(trunk,fittedRibs(other,otherId));
    float gap=1;
    for(const auto &one:mine) for(const auto &two:trunk) {
        auto [s,t]=closestFractions(one.from+shift,one.to+shift,two.from,two.to);
        gap=std::min(gap,length(mix(one.from,one.to,s)+shift-mix(two.from,two.to,t))-one.radius-two.radius);
    }
    return gap;
}
void wrap(Pose &pose,int hand,Reach goal,float weight,const Fighter &fighter,const Rig &rig,const Solids &solids,float follow=.65f,float loose=0) {
    int side=hand*sideStride,shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side;
    const Girth &g=girths[fighter.id];
    const Pose &last=fighter.pose;
    Vec carried=pose.rotation[Chest]*(last.rotation[Chest].inverse()*(last.at[elbow]-mix(last.at[shoulder],last.fist(side),.5f)));
    if(!solids.empty()) goal.pole=unit(unit(goal.pole)*(1-follow)+unit(carried,goal.pole)*follow,goal.pole);
    float give=1/std::max(weight,.35f);
    for(int pass=0;;pass++) {
        arm(pose,hand,goal,weight,fighter,rig);
        anatomy::humanArm(pose,fighter.pose,rig,side,0,-1);
        pose.knuckles[hand]=unit(pose.at[wrist]-pose.at[elbow])*length(rig.handAxis(side));
        if(pass==10) break;
        Vec bend,palm;
        auto press=[&](Vec from,Vec to,float radius,auto apply) {
            Capsule part{from,to,radius-armPress-loose};
            for(const auto &solid:solids) {
                Vec push=apart(part,solid,pose.rotation[Chest].z);
                if(length2(push)>0) apply(push,closestFractions(from,to,solid.from,solid.to)[0]);
            }
        };
        auto widen=[](Vec &sum,Vec push) {if(length2(push)>length2(sum)) sum=push;};
        press(mix(pose.at[shoulder],pose.at[elbow],.4f),pose.at[elbow],g.upper,[&](Vec push,float) {widen(bend,push);});
        press(pose.at[elbow],pose.at[wrist],g.fore,[&](Vec push,float along) {widen(bend,push*(1-along));widen(palm,push*along);});
        press(pose.at[wrist],pose.fist(side),g.palm,[&](Vec push,float) {widen(palm,push);});
        if(length2(bend)+length2(palm)<1.e-7f) break;
        goal.hand+=palm*give;
        goal.pole=unit(pose.at[elbow]+bend*1.5f-mix(pose.at[shoulder],goal.hand,.5f),goal.pole);
    }
}
void reapArms(Pose &a,Pose &b,const Script &script,float film,float weight,const Fighter &thrower,const Fighter &thrown,const Rig &own,const Rig &other) {
    float scale=thrower.stats().height/1.8f,size=thrown.stats().height/1.8f;
    const bool falling=thrown.doll.active;
    if(falling) b=thrown.pose;
    Solids front=fittedTrunk(a,thrower.id),back=fittedTrunk(b,thrown.id);
    add(front,fittedLegs(a,thrower.id));
    add(back,fittedLegs(b,thrown.id));
    add(front,fittedRibs(a,thrower.id));
    add(back,fittedRibs(b,thrown.id));
    float parted=ramp(script.hook[0],script.hook[0]+.07f,film);
    if(!falling) for(int hand:{0,1}) wrap(b,hand,reach(script.thrown,hand,film,b,a,b,size),weight,thrown,other,front,.65f*(1-parted),.25f*parted);
    add(back,fittedArm(b,thrown.id,0));
    add(back,fittedArm(b,thrown.id,1));
    wrap(a,1,reach(script.thrower,1,film,a,a,b,size),weight,thrower,own,back,falling?.3f:.65f);
    wrap(a,0,reach(script.thrower,0,film,a,a,b,scale),weight,thrower,own,{});
}
}

Vec sleeveHold(const Fighter &thrower) {
    return keyed::sternum(thrower.pose)+keyed::local(thrower.pose.rotation[Chest],{-.10f,-.20f,.42f},thrower.stats().height/1.8f);
}
bool keyedThrow(Move move) {return move==BodyDrop||move==HipThrow||move==ShoulderThrow;}
float throwOverlap(const Pose &thrower,int throwerId,const Pose &thrown,int thrownId) {
    using namespace keyed;
    const Pose *poses[]={&thrower,&thrown};
    const int ids[]={throwerId,thrownId};
    Solids body[2],arms[2],thighs[2];
    for(int i:{0,1}) {
        body[i]=fittedTrunk(*poses[i],ids[i]);
        thighs[i]=fittedLegs(*poses[i],ids[i]);
        thighs[i].resize(2);
        for(int hand:{0,1}) {
            auto limb=fittedArm(*poses[i],ids[i],hand);
            limb.pop_back();
            add(arms[i],limb);
        }
    }
    float deepest=0;
    auto test=[&](const Solids &ones,const Solids &others) {
        for(const auto &one:ones) for(const auto &two:others) deepest=std::max(deepest,length(apart(one,two,up)));
    };
    test(body[0],body[1]);
    test(thighs[0],thighs[1]);
    for(int i:{0,1}) {
        test(thighs[i],body[1-i]);
        test(arms[i],body[1-i]);
    }
    return deepest;
}
static keyed::Stage throwStage(const Tie &tie,const keyed::Script &script) {
    keyed::Stage stage{flat(tie.anchor)+tie.direction*script.offset,tie.direction,cross(tie.direction,up)};
    if(script.reap) {
        Vec caught=flat(tie.soles[1-tie.owner][1])-stage.origin;
        stage.origin=stage(std::min(dot(caught,stage.along),.30f),dot(caught,stage.across));
    }
    return stage;
}
std::array<Pose,2> throwPose(const Fight &fight,const Tie &tie,float age) {
    using namespace keyed;
    const Script &script=keyed::script(tie.move);
    int first=tie.owner,second=1-tie.owner;
    const Fighter &thrower=fight.player[first],&thrown=fight.player[second];
    const Rig &own=fight.rigs[thrower.id],&other=fight.rigs[thrown.id];
    Stage stage=throwStage(tie,script);
    float film=script.film(age),weight=ramp(0,11,age),hold=ramp(0,8,age);
    float scale=thrower.stats().height/1.8f,size=thrown.stats().height/1.8f;
    Pose a=trunk(script.thrower,film,weight,stage,thrower,own),b=trunk(script.thrown,film,weight,stage,thrown,other);
    Basis shoesA[2],shoesB[2];
    legs(a,script,true,film,stage,thrower,own,tie.soles[first],shoesA);
    Vec shift;
    float lean=0;
    constexpr int around=5;
    for(int i=-around;i<=around;i++) {
        float when=std::max(0.f,age+i*1.2f),scene=script.film(when),settled=ramp(0,11,when);
        Pose near=trunk(script.thrower,scene,settled,stage,thrower,own),far=trunk(script.thrown,scene,settled,stage,thrown,other);
        Basis shoes[2];
        legs(near,script,true,scene,stage,thrower,own,tie.soles[first],shoes);
        float lifted[2]={};
        for(int foot:{0,1}) lifted[foot]=sample(script.thrown.lift[foot],scene)[0];
        legs(far,script,false,scene,stage,thrown,other,tie.soles[second],shoes,script.reap?&near:nullptr);
        float arc=mix(.15f,2.6f,sat((scene-script.lift)/.50f));
        Vec away=unit(stage.along*math::cos(arc)+up*math::sin(arc)-stage.across*(.45f*math::sin(arc)));
        if(script.reap) away=unit(stage.along*.55f+stage.across*.80f+up*.10f);
        float room=script.reap?settled*parting(far,thrown.id,near,thrower.id,away):clearance(far,lifted,size,near,scale,away);
        shift+=away*(room*float(around+1-std::abs(i))/sq(around+1.f));
        if(script.reap) {
            float low=0,high=chestLean,touch=mix(-.012f,.002f,ramp(20.f,20.10f,scene));
            for(int pass=0;pass<7;pass++) {
                float angle=.5f*(low+high);
                Pose leaning=trunk(script.thrown,scene,settled,stage,thrown,other,angle);
                (trunkGap(leaning,thrown.id,near,thrower.id,away*room)>touch?low:high)=angle;
            }
            lean+=low*float(around+1-std::abs(i))/sq(around+1.f)*ramp(script.draw[0],19.64f,scene)*(1-ramp(script.hook[0],script.hook[1],scene));
        }
    }
    if(script.reap) b=trunk(script.thrown,film,weight,stage,thrown,other,lean);
    for(Vec &joint:b.at) joint+=shift;
    legs(b,script,false,film,stage,thrown,other,tie.soles[second],shoesB,script.reap?&a:nullptr);
    if(script.reap) reapArms(a,b,script,film,hold,thrower,thrown,own,other);
    else {
        arm(a,1,reach(script.thrower,1,film,a,a,b,size),hold,thrower,own);
        arm(b,0,reach(script.thrown,0,film,b,a,b,size),hold,thrown,other);
        Reach sleeve=reach(script.thrown,1,film,b,a,b,size);
        arm(b,1,sleeve,hold,thrown,other);
        arm(a,0,reach(script.thrower,0,film,a,a,b,scale),hold,thrower,own);
        Vec fist=a.fist(0);
        sleeve.hand=mix(sleeve.hand,fist+unit(fist-b.at[RShoulder])*(.13f*size),ramp(script.sleeve,script.sleeve+.19f,film));
        float reached=other.span(RShoulder,RElbow)+other.span(RElbow,RWrist)+length(other.handAxis(sideStride));
        sleeve.hand=b.at[RShoulder]+limit(sleeve.hand-b.at[RShoulder],reached*mix(1.f,.965f,ramp(script.sleeve+.19f,script.sleeve+.49f,film)));
        arm(b,1,sleeve,hold,thrown,other);
    }
    std::array<Pose,2> out;
    for(int index:{0,1}) {
        Pose &pose=index==first?a:b;
        const auto &shoes=index==first?shoesA:shoesB;
        rotateLimbs(pose,fight.rigs[fight.player[index].id]);
        for(int foot:{0,1}) pose.rotation[Ankle+foot*sideStride]=shoes[foot];
        out[index]=pose;
    }
    return out;
}
void placeThrow(Fight &fight,float age) {
    const Tie &tie=fight.tie;
    const auto &script=keyed::script(tie.move);
    auto stage=throwStage(tie,script);
    float film=script.film(age),weight=ramp(0,11,age);
    for(int index:{0,1}) {
        const auto &track=index==tie.owner?script.thrower:script.thrown;
        auto hips=keyed::sample(track.pelvis,film);
        fight.player[index].pos=flat(mix(tie.origin[index],stage(hips[0],hips[2]),weight));
    }
    float turn=keyed::sample(script.thrower.turn,film)[0];
    fight.player[tie.owner].forward=unit(flat(blendBasis(facing(tie.heading[tie.owner]),stage.heading(turn),weight).z),tie.direction);
}
}
