#include "Ragdoll.hpp"
#include "Anatomy.hpp"
#include <vector>

namespace fl {
Quat quaternion(Basis basis) {
    auto turn=dualQuaternion({basis,{}});
    return {turn.spin,turn.scalar};
}
Basis matrix(Quat turn) {
    Vec v=turn.v;
    float w=turn.w;
    float x=v.x*2,y=v.y*2,z=v.z*2;
    return {{1-(v.y*y+v.z*z),(0+z*w)+v.x*y,(0-y*w)+v.x*z},
            {(0-z*w)+v.y*x,1-(v.z*z+v.x*x),(0+x*w)+v.y*z},
            {(0+y*w)+v.z*x,(0-x*w)+v.z*y,1-(v.x*x+v.y*y)}};
}
namespace {
using anatomy::degrees;
using anatomy::turnAbout;
constexpr int substeps=8;
constexpr float interval=stepTime/substeps;
constexpr float recovery=.4f,stopRate=2.f,sinkRate=.2f,limitJump=.05f;
constexpr float sleeveStiffness=1800,sleeveDamping=90,sleeveSlack=.04f,sleeveGrip=220;
constexpr int parents[BoneCount]={-1,Root,Waist,Chest,Neck,Chest,Shoulder,Elbow,Root,Hip,Knee,Chest,RShoulder,RElbow,Root,RHip,RKnee};
constexpr float shares[BoneCount]={.1117f,.1633f,.1596f,.0140f,.0554f,.0271f,.0162f,.0061f,.1416f,.0433f,.0137f,.0271f,.0162f,.0061f,.1416f,.0433f,.0137f};
constexpr float strength[Ankle+1]={0,340,300,45,35,70,45,10,300,240,130};
constexpr float tissue[Ankle+1]={0,55,50,9,7,2.5f,1.5f,.6f,16,6,7};
constexpr float clothing[Ankle+1]={.019f,.019f,.019f,.008f,.009f,.018f,.022f,0,.020f,.010f,0};
constexpr float fleshBend=115*degrees,flesh=90,restingElbow=10*degrees;
constexpr float damping[Ankle+1]={0,9,8,1.6f,1.2f,1.6f,.8f,.12f,3.5f,2.2f,.7f};

int kind(int bone) {return bone>=RShoulder?bone-sideStride:bone;}
float handed(int bone) {return bone>=RShoulder?-1.f:1.f;}

struct Shell {Vec from,to;float radius;};
struct Build {
    float mass[BoneCount];
    Vec inertia[BoneCount],center[BoneCount],anchor[BoneCount],seat[BoneCount];
    Basis stand[2],grip[2];
    std::vector<Vec> hull[BoneCount];
    Shell shell[BoneCount];
    float reach[BoneCount]{};
};
Basis limbFrame(Vec along,Vec hinge) {
    Vec y=-unit(along);
    Vec x=unit(hinge-y*dot(hinge,y));
    return {x,y,cross(x,y)};
}
void frames(const Rig &rig,const Build &build,const Pose &pose,Basis (&frame)[BoneCount]) {
    for(int bone:{Root,Waist,Chest,Neck,Head}) frame[bone]=pose.rotation[bone];
    for(int side:{0,sideStride}) {
        Vec thigh=unit(pose.at[Knee+side]-pose.at[Hip+side]),shin=unit(pose.at[Ankle+side]-pose.at[Knee+side]);
        Vec hinge=cross(thigh,shin);
        Vec axis=mix(pose.rotation[Hip+side].x,unit(hinge),ramp(.06f,.25f,length(hinge)));
        frame[Hip+side]=limbFrame(thigh,axis);
        frame[Knee+side]=limbFrame(shin,axis);
        frame[Ankle+side]=pose.rotation[Ankle+side]*build.stand[side?1:0];
        Vec upper=unit(pose.at[Elbow+side]-pose.at[Shoulder+side]),fore=unit(pose.at[Wrist+side]-pose.at[Elbow+side]);
        hinge=cross(fore,upper);
        axis=mix(align(-pose.rotation[Chest].y,upper)*pose.rotation[Chest].x,unit(hinge),ramp(.06f,.25f,length(hinge)));
        frame[Shoulder+side]=limbFrame(upper,axis);
        frame[Elbow+side]=limbFrame(fore,axis);
        frame[Wrist+side]=pose.rotation[Wrist+side]*build.grip[side?1:0];
    }
}
int owner(int bone) {
    if(bone==1||bone==34) return Root;
    if(bone==35||bone==36) return Waist;
    if(bone==37||bone==38||bone==74||bone==112) return Chest;
    if(bone==110||bone==111) return Neck;
    if(bone==113) return Head;
    if(bone==4) return Ankle;
    if(bone==20) return RAnkle;
    if(bone>=5&&bone<=10) return Knee;
    if(bone>=21&&bone<=26) return RKnee;
    if(bone>=11&&bone<=17) return Hip;
    if(bone>=27&&bone<=33) return RHip;
    if(bone>=105&&bone<=109) return Shoulder;
    if(bone>=69&&bone<=73) return RShoulder;
    return -1;
}
Build assemble(const Rig &rig,int id) {
    Build build;
    const auto &bind=rig.bind;
    const auto &rest=rig.skeleton;
    const float kg=athletes[id].kg,scale=athletes[id].height/1.8f;
    for(int side:{0,1}) {
        int offset=side*sideStride;
        build.stand[side]=align(up,bind[Knee+offset]-bind[Ankle+offset]);
        Basis palm=jointFrame(rig.handAxis(offset),rig.palm[side]);
        Vec x=palm.y*(side?1.f:-1.f),y=-palm.x;
        build.grip[side]={x,y,cross(x,y)};
    }
    Pose stance;
    stance.at=bind;
    rotateLimbs(stance,rig);
    Basis frame[BoneCount];
    for(int side:{0,sideStride}) stance.rotation[Wrist+side]=stance.rotation[Ankle+side]=Basis{};
    frames(rig,build,stance,frame);
    Vec pivot[BoneCount];
    for(int bone=0;bone<BoneCount;bone++) pivot[bone]=bind[bone];
    pivot[Waist]=rest[34]*.4f+rest[35]*.4f+rest[36]*.2f;
    pivot[Chest]=rest[112]*.65f+rest[37]*.35f;
    pivot[Head]=rest[111]*.33f+rest[113]*.67f;
    Vec middle[BoneCount];
    middle[Root]=mix((bind[Hip]+bind[RHip])*.5f,pivot[Waist],.45f);
    middle[Waist]=mix(pivot[Waist],pivot[Chest],.5f);
    middle[Chest]=mix(pivot[Chest],pivot[Neck],.45f);
    middle[Neck]=mix(pivot[Neck],pivot[Head],.5f);
    middle[Head]=pivot[Head]+Vec{0,.075f,.016f}*scale;
    auto box=[&](float wide,float tall,float deep) {
        return Vec{sq(tall)+sq(deep),sq(wide)+sq(deep),sq(wide)+sq(tall)}*(sq(scale)/12);
    };
    auto rod=[&](float span,float across,float along) {return Vec{sq(across*span),sq(along*span),sq(across*span)};};
    build.inertia[Root]=box(.33f,.22f,.21f);
    build.inertia[Waist]=box(.31f,.22f,.20f);
    build.inertia[Chest]=box(.36f,.26f,.22f);
    build.inertia[Neck]=box(.12f,.12f,.12f);
    build.inertia[Head]=box(.17f,.24f,.20f);
    for(int side:{0,sideStride}) {
        float upper=rig.span(Shoulder,Elbow),fore=rig.span(Elbow,Wrist),thigh=rig.span(Hip,Knee),shin=rig.span(Knee,Ankle);
        build.inertia[Shoulder+side]=rod(upper,.277f,.158f);
        build.inertia[Elbow+side]=rod(fore,.27f,.13f);
        build.inertia[Wrist+side]=box(.09f,.19f,.06f);
        build.inertia[Hip+side]=rod(thigh,.329f,.149f);
        build.inertia[Knee+side]=rod(shin,.252f,.103f);
        build.inertia[Ankle+side]=box(.10f,.08f,.27f);
    }
    float total=0;
    for(float share:shares) total+=share;
    for(int bone=0;bone<BoneCount;bone++) {
        build.mass[bone]=kg*shares[bone]/total;
        build.inertia[bone]*=build.mass[bone];
        Basis local=frame[bone].inverse();
        auto place=[&](Vec point) {return local*(point-bind[bone]);};
        int type=kind(bone),side=bone-type;
        if(type<=Head) build.center[bone]=place(middle[bone]);
        else {
            float span=type==Wrist||type==Ankle?0:length(bind[bone+1]-bind[bone]);
            float share=type==Shoulder?.577f:type==Elbow?.457f:type==Hip?.410f:.446f;
            build.center[bone]={0,-span*share,0};
            if(type==Wrist) build.center[bone]={0,-.075f*scale,0};
            if(type==Ankle) build.center[bone]=build.stand[side?1:0].inverse()*Vec{0,-.045f,.055f}*scale;
        }
        int parent=parents[bone];
        build.seat[bone]=place(pivot[bone]);
        if(parent>=0) build.anchor[bone]=frame[parent].inverse()*(pivot[bone]-bind[parent]);
    }
    std::vector<Vec> cloud[BoneCount];
    for(const auto &sample:supportSurface(id)) {
        int bone=owner(sample.bones[0]);
        if(bone<0) continue;
        Vec point{sample.position[0]*.0001f,sample.position[1]*.0001f,sample.position[2]*.0001f};
        cloud[bone].push_back(frame[bone].inverse()*(point-bind[bone]));
    }
    auto face=[&](int bone,std::initializer_list<Vec> points) {
        for(Vec point:points) for(float side:{1.f,-1.f}) cloud[bone].push_back(Vec{point.x*side,point.y,point.z}*scale);
    };
    face(Root,{{.10f,.10f,.115f},{.09f,-.03f,.11f}});
    face(Waist,{{.09f,.03f,.165f},{.09f,-.10f,.165f}});
    face(Chest,{{.10f,.08f,.165f},{.09f,-.07f,.175f}});
    for(Vec point:rig.face) cloud[Head].push_back(point);
    for(int side:{0,1}) {
        int offset=side*sideStride;
        for(Vec point:rig.shoes[side]) cloud[Ankle+offset].push_back(build.stand[side].inverse()*point);
        for(Vec point:rig.fists[side]) cloud[Wrist+offset].push_back(build.grip[side].inverse()*point);
        auto tube=[&](int bone,float start,float end,float first,float last) {
            float span=length(bind[bone+1]-bind[bone]);
            for(int part=0;part<10;part++) {
                Vec ring{math::cos(part*pi/5),0,math::sin(part*pi/5)};
                cloud[bone].push_back(ring*first-up*(span*start));
                cloud[bone].push_back(ring*last-up*(span*end));
            }
        };
        tube(Elbow+offset,.02f,.92f,.052f*scale,.040f*scale);
        tube(Knee+offset,.02f,.92f,.066f*scale,.052f*scale);
        tube(Hip+offset,.30f,.98f,.082f*scale,.066f*scale);
    }
    for(int bone=0;bone<BoneCount;bone++) {
        auto &hull=build.hull[bone];
        for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++) for(int z=-1;z<=1;z++) {
            if(!x&&!y&&!z) continue;
            Vec direction=unit(Vec{float(x),float(y),float(z)}),best;
            float farthest=-1e9f;
            for(Vec point:cloud[bone]) if(dot(point,direction)>farthest) {farthest=dot(point,direction);best=point;}
            best=best+direction*(clothing[kind(bone)]*scale)-build.center[bone];
            bool known=false;
            for(Vec point:hull) known|=length2(point-best)<sq(.008f);
            if(known) continue;
            hull.push_back(best);
            build.reach[bone]=std::max(build.reach[bone],length(best));
        }
    }
    auto shell=[&](int bone,Vec from,Vec to,float radius) {
        build.shell[bone]={from*scale-build.center[bone],to*scale-build.center[bone],radius*scale};
    };
    shell(Root,{.05f,.04f,-.03f},{-.05f,.04f,-.03f},.105f);
    shell(Waist,{.05f,-.07f,.04f},{-.05f,-.07f,.04f},.11f);
    shell(Chest,{.07f,.03f,.03f},{-.07f,.03f,.03f},.115f);
    shell(Neck,{0,.02f,0},{0,.07f,0},.05f);
    shell(Head,{0,.06f,.012f},{0,.105f,.012f},.085f);
    for(int side:{0,sideStride}) {
        auto limb=[&](int bone,float from,float to,float radius) {
            float span=length(bind[bone+1]-bind[bone]);
            build.shell[bone]={up*(-span*from)-build.center[bone],up*(-span*to)-build.center[bone],radius*scale};
        };
        limb(Shoulder+side,.15f,1,.046f);
        limb(Elbow+side,0,1,.040f);
        limb(Hip+side,.12f,1,.074f);
        limb(Knee+side,0,1,.052f);
        shell(Wrist+side,{0,-.03f,0},{0,-.10f,0},.036f);
        Basis level=build.stand[side?1:0].inverse();
        shell(Ankle+side,level*Vec{0,-.05f,-.02f},level*Vec{0,-.055f,.13f},.036f);
    }
    return build;
}
const Build &build(const Rig &rig,int id) {
    if(id) {static const Build striker=assemble(rig,1);return striker;}
    static const Build grappler=assemble(rig,0);
    return grappler;
}

Vec rotation(Basis change) {
    Vec skew{change.y.z-change.z.y,change.z.x-change.x.z,change.x.y-change.y.x};
    float sine=.5f*length(skew),cosine=.5f*(change.x.x+change.y.y+change.z.z-1);
    float angle=math::atan2(sine,cosine);
    if(sine>1.e-5f) return skew*(.5f*angle/sine);
    if(cosine>0) return skew*.5f;
    return Vec{pi,0,0};
}
Basis relaxed(int bone) {
    float hand=handed(bone);
    switch(kind(bone)) {
    case Waist: case Chest: return pitch(.06f);
    case Shoulder: return roll(.30f*hand)*pitch(-.15f);
    case Elbow: return pitch(-.45f);
    case Hip: return roll(.16f*hand)*pitch(-.30f)*yaw(.30f*hand);
    case Knee: return pitch(.35f);
    case Ankle: return pitch(.40f);
    default: return {};
    }
}
Basis braced(int bone) {
    float hand=handed(bone);
    switch(kind(bone)) {
    case Waist: case Chest: return pitch(.22f);
    case Neck: case Head: return pitch(.30f);
    case Shoulder: return roll(.80f*hand)*pitch(-.35f);
    case Elbow: return pitch(-.55f);
    case Hip: return roll(.22f*hand)*pitch(-.95f)*yaw(.20f*hand);
    case Knee: return pitch(.95f);
    default: return {};
    }
}
Basis arching(int bone) {
    float hand=handed(bone);
    switch(kind(bone)) {
    case Waist: return pitch(-.20f);
    case Chest: return pitch(-.24f);
    case Neck: case Head: return pitch(-.20f);
    case Shoulder: return roll(.55f*hand)*pitch(.20f);
    case Elbow: return pitch(-.90f);
    case Hip: return roll(.16f*hand)*pitch(-.25f);
    case Knee: return pitch(.70f);
    case Ankle: return pitch(.25f);
    default: return {};
    }
}
Basis curling(int bone,float side) {
    float hand=handed(bone);
    bool struck=hand*side>0;
    switch(kind(bone)) {
    case Waist: return roll(-.12f*side)*pitch(.16f)*yaw(-.12f*side);
    case Chest: return roll(-.12f*side)*pitch(.12f)*yaw(-.14f*side);
    case Neck: case Head: return pitch(.06f)*yaw(.16f*side);
    case Shoulder: return roll((struck?.12f:.05f)*hand)*pitch(struck?-.55f:-.65f)*yaw(-1.7f*hand);
    case Elbow: return pitch(-2.1f);
    case Hip: return roll((struck?.10f:-.25f)*hand)*pitch(struck?-1.15f:-1.05f);
    case Knee: return pitch(struck?1.75f:1.45f);
    case Ankle: return pitch(.25f);
    default: return {};
    }
}
Vec limitArm(Vec along,float hand) {
    for(int pass=0;pass<2;pass++) {
        float back=math::sin(anatomy::armBehindLimit(math::acos(std::clamp(-along.y,-1.f,1.f))));
        if(-along.z>back) {
            Vec rest=unit(Vec{along.x,along.y,0},-up)*std::sqrt(1-sq(back));
            along={rest.x,rest.y,-back};
        }
        float edge=math::sin(anatomy::armAcross);
        if(-along.x*hand>edge) {
            Vec rest=unit(Vec{0,along.y,along.z},-up)*std::sqrt(1-sq(edge));
            along={-hand*edge,rest.y,rest.z};
        }
    }
    return along;
}
Basis hold(int bone,Basis local) {
    float hand=handed(bone);
    int type=kind(bone);
    auto box=[&](float back,float fore,float inside,float outside,float low,float high) {
        Vec axis=local.y;
        float bend=math::atan2(axis.z,axis.y),side=math::asin(std::clamp(axis.x,-1.f,1.f))*hand;
        Vec ahead=align(axis,up)*local.z;
        float twist=math::atan2(ahead.x,ahead.z)*hand;
        float b=std::clamp(bend,-back,fore),s=std::clamp(side,-inside,outside),t=std::clamp(twist,low,high);
        if(b==bend&&s==side&&t==twist) return local;
        return anatomy::trunkFrame(b,s*hand,t*hand);
    };
    switch(type) {
    case Waist: case Chest:
        return box(.5f*anatomy::spineExtension,.5f*anatomy::spineFlexion,.5f*anatomy::spineSide,.5f*anatomy::spineSide,-.5f*anatomy::spineTwist,.5f*anatomy::spineTwist);
    case Neck: case Head:
        return box(.5f*anatomy::neckExtension,.5f*anatomy::neckFlexion,.5f*anatomy::neckSide,.5f*anatomy::neckSide,-.5f*anatomy::neckTwist,.5f*anatomy::neckTwist);
    case Ankle: {
        Basis foot=box(anatomy::ankleDorsiflexion,anatomy::anklePlantarflexion,anatomy::ankleInversion,anatomy::ankleEversion,-anatomy::toeIn,anatomy::toeOut);
        Vec toe=foot*Vec{0,-.4f,1};
        float turn=math::atan2(toe.x,toe.z)*hand,held=std::clamp(turn,-anatomy::toeIn,anatomy::toeOut);
        return held==turn?foot:yaw((held-turn)*hand)*foot;
    }
    case Wrist: {
        Vec fore=local.inverse()*up,ahead=align(local.y,up)*local.z;
        float flexed=math::atan2(-fore.x*hand,fore.y),side=math::asin(std::clamp(fore.z,-1.f,1.f)),twist=math::atan2(ahead.x,ahead.z);
        float f=std::clamp(flexed,-anatomy::wristExtension,anatomy::wristFlexion),s=std::clamp(side,-anatomy::wristSide,anatomy::wristSide);
        float t=std::clamp(twist,-anatomy::forearmTwist,anatomy::forearmTwist);
        if(f==flexed&&s==side&&t==twist) return local;
        Vec held{-math::cos(s)*math::sin(f)*hand,math::cos(s)*math::cos(f),math::sin(s)};
        return yaw(t-twist)*local*align(held,fore);
    }
    case Knee: case Elbow: {
        float bend=math::atan2(local.y.z,local.y.y);
        float full=type==Knee?anatomy::kneeFlexion:-anatomy::elbowFlexion;
        float least=type==Elbow?-restingElbow:0,middle=.5f*(full+least),room=.5f*std::abs(full-least);
        return pitch(middle+std::clamp(std::remainder(bend-middle,2*pi),-room,room));
    }
    case Hip: {
        Vec along=-local.y;
        float raise=math::acos(std::clamp(-along.y,-1.f,1.f)),around=math::atan2(along.x,along.z);
        auto reach=[&](float angle) {return anatomy::hipRaiseLimit(math::cos(angle),math::sin(angle)*hand);};
        float limit=reach(around);
        Vec held=along;
        if(raise>limit) {
            float lift=raise;
            for(int pass=0;pass<3;pass++) {
                float excess=lift-reach(around),width=std::max(.2f,math::sin(lift));
                if(excess<=0) break;
                float slope=(reach(around+.01f)-reach(around-.01f))/(.02f*width);
                float step=excess/(1+sq(slope));
                lift-=step;
                around+=step*slope/width;
            }
            lift=std::min(lift,reach(around));
            held=Vec{math::sin(around),0,math::cos(around)}*math::sin(lift)-up*math::cos(lift);
        }
        Vec level=right-along*along.x;
        if(length(level)<.25f) return raise>limit?align(along,held)*local:local;
        float turn=turnAbout(along,level,local.x),turned=std::clamp(turn,-anatomy::hipInward,anatomy::hipInward);
        if(raise<=limit&&turned==turn) return local;
        level=unit(right-held*held.x);
        Vec x=turnAround(held,turned)*level,y=-held;
        return {x,y,cross(x,y)};
    }
    case Shoulder: {
        Vec along=-local.y,held=limitArm(along,hand);
        Vec ahead=align(local.y,up)*local.z;
        float twist=math::atan2(ahead.x,ahead.z),turn=-twist*hand;
        float turned=along.y>.8f?turn:std::clamp(turn,-anatomy::armOutward,anatomy::armInward);
        if(length2(held-along)<1.e-10f&&turned==turn) return local;
        return align(up,-held)*yaw(-turned*hand);
    }
    default: return local;
    }
}

struct Contact {
    int bone;
    Vec arm;
    float push=0,incoming=0;
};
struct Stop {
    int bone;
    Vec axis;
};
struct Solver {
    Ragdoll &body;
    const Build &model;
    float inverse[BoneCount];
    Vec inertia[BoneCount];
    Basis frame[BoneCount],past[BoneCount];
    RagdollPart before[BoneCount];
    Vec shift[BoneCount],swing[BoneCount];
    std::vector<Contact> contacts;
    std::vector<Stop> stops;

    Solver(Ragdoll &source,const Build &shape):body(source),model(shape) {
        for(int bone=0;bone<BoneCount;bone++) {
            inverse[bone]=1/model.mass[bone];
            Vec i=model.inertia[bone];
            inertia[bone]={1/i.x,1/i.y,1/i.z};
            frame[bone]=matrix(body.part[bone].turn);
        }
    }
    Vec resist(int bone,Vec torque) const {
        Vec local=frame[bone].inverse()*torque,i=inertia[bone];
        return frame[bone]*Vec{local.x*i.x,local.y*i.y,local.z*i.z};
    }
    float yield(int bone,Vec arm,Vec normal) const {
        Vec lever=cross(arm,normal);
        return inverse[bone]+dot(lever,resist(bone,lever));
    }
    void slide(int bone,Vec offset) {
        shift[bone]+=offset;
        body.part[bone].at=before[bone].at+shift[bone];
    }
    void turn(int bone,Vec angle) {
        auto &part=body.part[bone];
        swing[bone]+=angle;
        Quat change=Quat{angle*.5f,0}*part.turn;
        part.turn.v+=change.v;part.turn.w+=change.w;
        float size=1/std::sqrt(length2(part.turn.v)+sq(part.turn.w));
        part.turn.v*=size;part.turn.w*=size;
        frame[bone]=matrix(part.turn);
    }
    void move(int bone,Vec arm,Vec impulse) {
        slide(bone,impulse*inverse[bone]);
        turn(bone,resist(bone,cross(arm,impulse)));
    }
    void kick(int bone,Vec arm,Vec impulse) {
        body.part[bone].speed+=impulse*inverse[bone];
        body.part[bone].spin+=resist(bone,cross(arm,impulse));
    }
    Vec velocity(int bone,Vec arm) const {return body.part[bone].speed+cross(body.part[bone].spin,arm);}
    Vec anchor(int bone) const {
        int parent=parents[bone];
        Vec local=kind(bone)==Shoulder?body.socket[bone==RShoulder]:model.anchor[bone];
        return frame[parent]*(local-model.center[parent]);
    }
    void attach(int bone) {
        int parent=parents[bone];
        Vec a=anchor(bone),b=frame[bone]*(model.seat[bone]-model.center[bone]);
        Vec gap=body.part[parent].at+a-body.part[bone].at-b;
        float size=length(gap);
        if(size<1.e-7f) return;
        Vec normal=gap/size;
        Vec impulse=normal*(size/(yield(parent,a,normal)+yield(bone,b,normal)));
        move(parent,a,-impulse);
        move(bone,b,impulse);
    }
    void rotate(int bone,Vec angle,float compliance) {
        int parent=parents[bone];
        float size=length(angle);
        if(size<1.e-6f) return;
        Vec axis=angle/size;
        float weight=dot(axis,resist(parent,axis))+dot(axis,resist(bone,axis));
        Vec impulse=axis*(size/(weight+compliance));
        turn(parent,-resist(parent,impulse));
        turn(bone,resist(bone,impulse));
    }
    Vec toward(int bone,Basis goal) const {return rotation(frame[parents[bone]]*goal*frame[bone].inverse());}
    void limit(int bone,bool record) {
        int type=kind(bone),parent=parents[bone];
        Basis local=frame[parent].inverse()*frame[bone];
        if(type==Knee||type==Elbow) {
            rotate(bone,toward(bone,pitch(math::atan2(local.y.z,local.y.y))),0);
            local=frame[parent].inverse()*frame[bone];
        }
        Basis held=hold(bone,local);
        if(held==local) return;
        Vec angle=toward(bone,held);
        float size=length(angle);
        if(size<1.e-5f) return;
        Vec axis=angle/size;
        if(record) stops.push_back({bone,axis});
        float &slack=body.slack[bone];
        if(size-slack>limitJump) slack=size;
        rotate(bone,axis*std::max(0.f,size-slack),0);
    }
    void floor(RagdollLandings &landed,float friction,bool first) {
        for(int bone=0;bone<BoneCount;bone++) {
            auto &part=body.part[bone];
            if(part.at.y>model.reach[bone]) continue;
            for(Vec point:model.hull[bone]) {
                Vec arm=frame[bone]*point;
                float depth=-body.sink-part.at.y-arm.y;
                if(depth<=0) continue;
                Vec prior=before[bone].at+past[bone]*point;
                float push=depth/yield(bone,arm,up);
                move(bone,arm,up*push);
                Contact *contact=nullptr;
                if(!first) for(auto &known:contacts) if(known.bone==bone&&length2(known.arm-point)<1.e-10f) contact=&known;
                if(!contact) {
                    float incoming=(prior.y-part.at.y-arm.y)/interval;
                    contacts.push_back({bone,point,0,incoming});
                    contact=&contacts.back();
                    landed[bone]=std::max(landed[bone],incoming);
                }
                contact->push+=push;
                arm=frame[bone]*point;
                Vec slide=flat(part.at+arm-prior);
                float size=length(slide);
                if(size<1.e-8f) continue;
                Vec normal=slide/size;
                float grip=size/yield(bone,arm,normal);
                if(grip<friction*contact->push) move(bone,arm,-normal*grip);
            }
        }
    }
    void touch(int bone,Vec from,Vec to,float radius,int partner) {
        const Shell &mine=model.shell[bone];
        auto &part=body.part[bone];
        Vec middle=part.at+frame[bone]*((mine.from+mine.to)*.5f);
        if(length2(middle-(from+to)*.5f)>sq(.5f*(length(mine.to-mine.from)+length(to-from))+mine.radius+radius+.001f)) return;
        Vec a=part.at+frame[bone]*mine.from,b=part.at+frame[bone]*mine.to;
        auto [s,t]=closestFractions(a,b,from,to);
        Vec point=mix(a,b,s),against=mix(from,to,t),delta=point-against;
        float space=mine.radius+radius,distance=length(delta);
        if(distance>=space||distance<1.e-5f) return;
        Vec normal=delta/distance,arm=point-part.at;
        Vec other=partner>=0?against-body.part[partner].at:Vec{};
        auto earlier=[&](int part,Vec lever) {return before[part].at+past[part]*(frame[part].inverse()*lever);};
        Vec gap=earlier(bone,arm)-(partner>=0?earlier(partner,other):against);
        float entered=std::max(0.f,space-dot(gap,normal)-recovery*interval);
        float depth=space-distance-entered;
        if(depth<=0) return;
        float weight=yield(bone,arm,normal)+(partner>=0?yield(partner,other,normal):0);
        Vec impulse=normal*(depth/weight);
        move(bone,arm,impulse);
        if(partner>=0) move(partner,other,-impulse);
    }
    void collide(const std::vector<Shell> &standing) {
        auto pair=[&](int first,int second) {
            const Shell &shell=model.shell[second];
            touch(first,body.part[second].at+frame[second]*shell.from,body.part[second].at+frame[second]*shell.to,shell.radius,second);
        };
        pair(Hip,RHip);pair(Hip,RKnee);pair(RHip,Knee);pair(Knee,RKnee);pair(Ankle,RKnee);pair(RAnkle,Knee);pair(Ankle,RAnkle);
        for(int side:{0,sideStride}) {
            for(int trunk:{Root,Waist,Chest}) {
                pair(Elbow+side,trunk);pair(Wrist+side,trunk);
                if(trunk!=Chest) pair(Shoulder+side,trunk);
            }
            for(int leg:{0,sideStride}) {pair(Wrist+side,Ankle+leg);pair(Elbow+side,Hip+leg);pair(Wrist+side,Hip+leg);pair(Knee+leg,Shoulder+side);}
            pair(Wrist+side,Head);pair(Elbow+side,Head);
        }
        pair(Elbow,RElbow);pair(Wrist,RElbow);pair(RWrist,Elbow);
        for(const auto &shell:standing) for(int bone=0;bone<BoneCount;bone++) {
            Vec center=body.part[bone].at,middle=(shell.from+shell.to)*.5f;
            float range=.5f*length(shell.to-shell.from)+shell.radius+model.reach[bone]+.05f;
            if(length2(center-middle)<sq(range)) touch(bone,shell.from,shell.to,shell.radius,-1);
        }
    }
    void step(const RagdollForces &forces,const Basis (&rest)[BoneCount],const std::vector<Shell> &standing,RagdollLandings &landed) {
        contacts.clear();stops.clear();
        if(forces.sleeve) {
            Vec cuff=body.part[RWrist].at-frame[RWrist]*model.center[RWrist],arm=cuff-body.part[RElbow].at;
            Vec reach=*forces.sleeve-cuff;
            Vec line=unit(reach);
            float pull=sleeveStiffness*std::max(0.f,length(reach)-sleeveSlack)-sleeveDamping*dot(velocity(RElbow,arm),line);
            kick(RElbow,arm,line*(std::clamp(pull,0.f,sleeveGrip)*ramp(0,sleeveSlack,length(reach)-sleeveSlack)*interval));
        }
        for(float &slack:body.slack) slack=std::max(0.f,slack-stopRate*interval);
        body.sink=std::max(0.f,body.sink-sinkRate*interval);
        for(int bone=0;bone<BoneCount;bone++) {
            auto &part=body.part[bone];
            before[bone]=part;
            past[bone]=frame[bone];
            shift[bone]=swing[bone]={};
            part.speed.y-=gravity*interval;
            Vec local=frame[bone].inverse()*part.spin,i=model.inertia[bone];
            Vec moment{local.x*i.x,local.y*i.y,local.z*i.z};
            part.spin-=resist(bone,frame[bone]*cross(local,moment))*interval;
            slide(bone,part.speed*interval);
            turn(bone,part.spin*interval);
        }
        auto guarded=[&](int bone) {return forces.neckHeld&&(kind(bone)==Neck||kind(bone)==Head)?4.f:1.f;};
        if(forces.tone>.001f) for(int bone=1;bone<BoneCount;bone++) {
            float stiffness=strength[kind(bone)]*guarded(bone)*forces.tone*model.mass[Root]/8.f;
            rotate(bone,toward(bone,rest[bone]),1/(stiffness*sq(interval)));
        }
        for(int bone=1;bone<BoneCount;bone++)
            rotate(bone,toward(bone,relaxed(bone)),1/(tissue[kind(bone)]*(model.mass[Root]/8.f)*sq(interval)));
        for(int bone:{Knee,RKnee}) {
            Basis local=frame[parents[bone]].inverse()*frame[bone];
            float bend=math::atan2(local.y.z,local.y.y);
            if(bend>fleshBend) rotate(bone,toward(bone,pitch(fleshBend)),1/(flesh*(model.mass[Root]/8.f)*sq(interval)));
        }
        for(int pass=0;pass<2;pass++) {
            for(int bone=1;bone<BoneCount;bone++) {
                attach(bone);
                limit(bone,true);
            }
            collide(standing);
            floor(landed,forces.friction,pass==0);
        }
        for(int bone=1;bone<BoneCount;bone++) limit(bone,true);
        for(int bone=1;bone<BoneCount;bone++) attach(bone);
        for(int bone=0;bone<BoneCount;bone++) {
            auto &part=body.part[bone];
            part.speed=shift[bone]/interval;
            part.spin=swing[bone]/interval;
        }
        for(const auto &contact:contacts) {
            Vec arm=frame[contact.bone]*contact.arm;
            Vec motion=velocity(contact.bone,arm),slide=flat(motion);
            float speed=length(slide);
            if(speed>1.e-6f) {
                Vec normal=slide/speed;
                float weight=yield(contact.bone,arm,normal);
                kick(contact.bone,arm,-normal*std::min(speed/weight,forces.friction*contact.push/interval));
            }
            motion=velocity(contact.bone,arm);
            float bounce=contact.incoming>.6f?.08f*contact.incoming:0.f;
            if(motion.y>bounce) kick(contact.bone,arm,up*((bounce-motion.y)/yield(contact.bone,arm,up)));
        }
        for(const auto &stop:stops) {
            int parent=parents[stop.bone];
            float speed=dot(body.part[stop.bone].spin-body.part[parent].spin,stop.axis);
            if(speed<=0) continue;
            Vec impulse=stop.axis*(speed/(dot(stop.axis,resist(parent,stop.axis))+dot(stop.axis,resist(stop.bone,stop.axis))));
            body.part[parent].spin+=resist(parent,impulse);
            body.part[stop.bone].spin-=resist(stop.bone,impulse);
        }
        for(int bone=1;bone<BoneCount;bone++) {
            int parent=parents[bone];
            Vec speed=body.part[bone].spin-body.part[parent].spin;
            float size=length(speed);
            if(size<1.e-6f) continue;
            Vec axis=speed/size;
            float load=damping[kind(bone)]*guarded(bone)*(model.mass[Root]/8.f)*(1+2.5f*forces.tone+forces.slack)*interval;
            float weight=dot(axis,resist(parent,axis))+dot(axis,resist(bone,axis));
            Vec impulse=axis*(size*load/(1+load*weight));
            body.part[parent].spin+=resist(parent,impulse);
            body.part[bone].spin-=resist(bone,impulse);
        }
    }
};
std::vector<Shell> standingShells(const Pose &pose,int id,bool gripping,bool clothed) {
    float scale=athletes[id].height/1.8f;
    std::vector<Shell> shells;
    auto add=[&](Vec from,Vec to,float radius) {shells.push_back({from,to,radius*scale});};
    const auto &at=pose.at;
    add(at[Root],at[Chest]+pose.rotation[Chest].z*.03f,.12f);
    add(at[Head]+pose.rotation[Head].y*.06f,at[Head]+pose.rotation[Head].y*.11f,.085f);
    for(int side:{0,sideStride}) {
        add(at[Hip+side],at[Knee+side],clothed?.130f:.074f);
        add(at[Knee+side],at[Ankle+side],clothed?.100f:.054f);
        add(at[Ankle+side]-up*.03f,at[Ankle+side]+pose.rotation[Ankle+side]*Vec{0,-.05f,.13f},.04f);
        if(gripping||clothed) continue;
        add(at[Shoulder+side],at[Elbow+side],.046f);
        add(at[Elbow+side],at[Wrist+side],.040f);
        add(at[Wrist+side],pose.fist(side),.040f);
    }
    return shells;
}
void seat(Ragdoll &body,const Rig &rig,int id,const Pose &pose) {
    const Build &model=build(rig,id);
    Basis frame[BoneCount];
    frames(rig,model,pose,frame);
    for(int bone=0;bone<BoneCount;bone++) {
        auto &part=body.part[bone];
        part.turn=quaternion(frame[bone]);
        part.at=pose.at[bone]+frame[bone]*model.center[bone];
    }
}
}

void trackBody(Ragdoll &body,const Rig &rig,int id,const Pose &pose,const Pose &before,float time) {
    Ragdoll prior;
    seat(prior,rig,id,before);
    seat(body,rig,id,pose);
    for(int bone=0;bone<BoneCount;bone++) {
        auto &part=body.part[bone];
        const auto &last=prior.part[bone];
        part.speed=limit((part.at-last.at)/time,12.f);
        Quat change=part.turn*Quat{-last.turn.v,last.turn.w};
        part.spin=limit(change.v*((change.w<0?-2.f:2.f)/time),22.f);
    }
}
void releaseBody(Ragdoll &body,const Rig &rig,int id,const Pose &pose) {
    seat(body,rig,id,pose);
    Basis chest=pose.rotation[Chest].inverse();
    for(int side:{0,1}) body.socket[side]=chest*(pose.at[Shoulder+side*sideStride]-pose.at[Chest]);
    const Build &model=build(rig,id);
    Basis frame[BoneCount];
    for(int bone=0;bone<BoneCount;bone++) frame[bone]=matrix(body.part[bone].turn);
    body.slack.fill(0);
    body.sink=0;
    for(int bone=0;bone<BoneCount;bone++) {
        if(bone>0) {
            Basis local=frame[parents[bone]].inverse()*frame[bone];
            body.slack[bone]=length(rotation(hold(bone,local)*local.inverse()));
        }
        for(Vec point:model.hull[bone]) body.sink=std::max(body.sink,-body.part[bone].at.y-(frame[bone]*point).y);
    }
    body.age=body.quiet=0;
    body.live=true;
}
void strikeBody(Ragdoll &body,int id,int bone,Vec point,Vec impulse) {
    auto &part=body.part[bone];
    float mass=athletes[id].kg*shares[bone];
    part.speed+=limit(impulse/mass,6.f);
    body.quiet=0;
    part.spin+=limit(cross(limit(point-part.at,.12f),impulse)/(mass*sq(.10f)),14.f);
}
void shiftBody(Ragdoll &body,Vec offset) {
    for(auto &part:body.part) part.at+=offset;
}
void stepBody(Ragdoll &body,const Rig &rig,int id,const RagdollForces &forces,RagdollLandings &landed) {
    landed.fill(0);
    if(!body.live||body.quiet>.3f) return;
    const Build &model=build(rig,id);
    Solver solver(body,model);
    Basis rest[BoneCount];
    if(forces.target) {
        Basis world[BoneCount];
        frames(rig,model,*forces.target,world);
        for(int bone=1;bone<BoneCount;bone++) {
            Basis held=hold(bone,world[parents[bone]].inverse()*world[bone]);
            auto toward=[&](Basis goal,float amount) {rest[bone]=partialRotation(goal*rest[bone].inverse(),amount)*rest[bone];};
            rest[bone]=held;
            toward(braced(bone),forces.tuck);
            toward(relaxed(bone),forces.slack);
            toward(arching(bone),forces.arch);
            toward(curling(bone,forces.side),forces.curl);
        }
    }
    std::vector<Shell> standing;
    if(forces.other) standing=standingShells(*forces.other,forces.otherId,forces.sleeve,forces.clothed);
    for(int step=0;step<substeps;step++) {
        for(int side:{0,1}) body.socket[side]=mix(body.socket[side],model.anchor[Shoulder+side*sideStride],interval/.12f);
        solver.step(forces,rest,standing,landed);
    }
    body.age+=stepTime;
    float fastest=0;
    for(const auto &part:body.part) fastest=std::max({fastest,length(part.speed),.15f*length(part.spin)});
    body.quiet=fastest<.035f?body.quiet+stepTime:0;
}
Pose bodyPose(const Ragdoll &body,const Rig &rig,int id,const Pose &previous) {
    const Build &model=build(rig,id);
    Pose pose=previous;
    Basis frame[BoneCount];
    for(int bone=0;bone<BoneCount;bone++) {
        frame[bone]=matrix(body.part[bone].turn);
        pose.at[bone]=body.part[bone].at-frame[bone]*model.center[bone];
    }
    for(int bone:{Root,Waist,Chest,Neck,Head}) pose.rotation[bone]=frame[bone];
    for(int side:{0,sideStride}) for(int root:{Shoulder+side,Hip+side}) for(int bone:{root+1,root+2})
        pose.at[bone]=pose.at[bone-1]-frame[bone-1].y*rig.span(bone-1,bone);
    rotateLimbs(pose,rig);
    for(int side:{0,1}) {
        int offset=side*sideStride;
        pose.rotation[Ankle+offset]=frame[Ankle+offset]*model.stand[side].inverse();
        pose.rotation[Wrist+offset]=frame[Wrist+offset]*model.grip[side].inverse();
        pose.knuckles[side]=pose.rotation[Wrist+offset]*rig.handAxis(offset);
        pose.forefoot[side]*=.94f;
        pose.post[side]=0;
        pose.grip[side]+=(.28f-pose.grip[side])*.03f;
    }
    return pose;
}
Pose leaveBody(const Ragdoll &body,const Rig &rig,int id,const Pose &pose) {
    constexpr float fade=.08f;
    Ragdoll moving=body;
    float drift=fade*(1-math::exp(-body.age/fade));
    for(auto &part:moving.part) {
        part.at+=part.speed*drift;
        part.turn=quaternion(turnAround(unit(part.spin),length(part.spin)*drift)*matrix(part.turn));
    }
    Pose lying=bodyPose(moving,rig,id,pose),out=pose;
    float held=1-ramp(0,leaveTime,body.age);
    auto lean=[&](Vec from,Vec to) {return partialRotation(align(from,to),held)*from;};
    out.at[Root]=mix(pose.at[Root],lying.at[Root],held);
    for(int bone:{Root,Waist,Chest,Neck,Head}) out.rotation[bone]=blendBasis(pose.rotation[bone],lying.rotation[bone],held);
    for(int bone:{Waist,Chest,Neck,Head}) out.at[bone]=out.at[bone-1]+lean(pose.at[bone]-pose.at[bone-1],lying.at[bone]-lying.at[bone-1]);
    for(int side:{0,sideStride}) for(int root:{Shoulder+side,Hip+side}) {
        int trunk=root==Shoulder+side?Chest:Root;
        Basis now=pose.rotation[trunk].inverse(),then=lying.rotation[trunk].inverse();
        out.at[root]=out.at[trunk]+out.rotation[trunk]*mix(now*(pose.at[root]-pose.at[trunk]),then*(lying.at[root]-lying.at[trunk]),held);
        for(int bone:{root+1,root+2}) out.at[bone]=out.at[bone-1]+out.rotation[trunk]*lean(now*(pose.at[bone]-pose.at[bone-1]),then*(lying.at[bone]-lying.at[bone-1]));
    }
    rotateLimbs(out,rig);
    for(int side:{0,1}) {
        int ankle=Ankle+side*sideStride,wrist=Wrist+side*sideStride;
        auto carried=[&](const Pose &from) {
            return align(from.at[ankle]-from.at[ankle-1],out.at[ankle]-out.at[ankle-1])*from.rotation[ankle];
        };
        out.rotation[ankle]=blendBasis(carried(pose),carried(lying),1-ramp(0,leaveTime*.6f,body.age));
        out.rotation[wrist]=blendBasis(pose.rotation[wrist],lying.rotation[wrist],held);
        out.knuckles[side]=out.rotation[wrist]*rig.handAxis(side*sideStride);
        out.forefoot[side]=mix(pose.forefoot[side],lying.forefoot[side],held);
        out.grip[side]=mix(pose.grip[side],lying.grip[side],held);
    }
    return out;
}
Momentum bodyMomentum(const Ragdoll &body,const Rig &rig,int id) {
    const Build &model=build(rig,id);
    Momentum out;
    float total=0;
    for(int bone=0;bone<BoneCount;bone++) {
        out.center+=body.part[bone].at*model.mass[bone];
        out.velocity+=body.part[bone].speed*model.mass[bone];
        total+=model.mass[bone];
    }
    out.center*=1/total;out.velocity*=1/total;
    for(int bone=0;bone<BoneCount;bone++) {
        const auto &part=body.part[bone];
        Basis frame=matrix(part.turn);
        Vec local=frame.inverse()*part.spin,i=model.inertia[bone];
        Vec moment{local.x*i.x,local.y*i.y,local.z*i.z};
        out.angular+=frame*moment+cross(part.at-out.center,part.speed-out.velocity)*model.mass[bone];
        out.energy+=.5f*(model.mass[bone]*length2(part.speed)+dot(local,moment))+model.mass[bone]*gravity*part.at.y;
    }
    return out;
}
}
