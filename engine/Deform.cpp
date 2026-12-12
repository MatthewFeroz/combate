#include "Deform.hpp"

namespace fl {
static float axialAngle(Basis from,Basis to,Vec axis) {
    Vec reference=unit(cross(axis,std::abs(axis.y)<.8f?up:front));
    Vec turned=to*(from.inverse()*reference);
    return std::atan2(dot(axis,cross(reference,turned)),dot(reference,turned));
}

Palette deform(const Rig &rig,const Pose &pose) {
    Palette palette{};
    const auto &rest=rig.skeleton;
    auto place=[&](int index,Vec pivot,Basis rotation) {
        palette[index]={rotation,pivot-rotation*rest[index]};
    };
    auto copy=[&](int index,int landmark) { place(index,pose.at[landmark],pose.rotation[landmark]); };
    auto between=[&](int index,int first,int second,float fraction) {
        Basis axes=blendBasis(palette[first].rotation,palette[second].rotation,fraction);
        place(index,mix(palette[first].place(rest[index]),palette[second].place(rest[index]),fraction),axes);
    };
    copy(1,Root);copy(36,Waist);copy(37,Chest);
    between(34,1,36,.19f);between(35,1,36,.56f);
    copy(110,Neck);copy(113,Head);
    between(111,110,113,.53f);between(112,37,110,.88f);
    palette[114]=palette[113];
    auto twists=[&](int first,int count,int start,int end,Basis from,Basis to,float begin,float step) {
        Vec axis=unit(palette[end].place(rest[end])-palette[start].place(rest[start]));
        Vec local=rest[end]-rest[start];
        from=align(from*local,axis)*from;
        to=align(to*local,axis)*to;
        float angle=axialAngle(from,to,axis);
        for(int part=0;part<count;part++) {
            int index=first+part;
            Basis rotation=turnAround(axis,angle*(begin+part*step))*from;
            place(index,palette[start].place(rest[index]),rotation);
        }
    };
    for(int side:{0,1}) {
        int offset=side*sideStride,arm=74-36*side,leg=2+16*side;
        copy(leg,Hip+offset);copy(leg+1,Knee+offset);copy(leg+2,Ankle+offset);
        for(int part=3;part<=6;part++) palette[leg+part]=palette[leg+2];
        twists(leg+7,4,leg+1,leg+2,palette[leg+1].rotation,palette[leg+2].rotation,.15f,.19f);
        twists(leg+11,5,leg,leg+1,palette[1].rotation,palette[leg].rotation,.19f,.2025f);
        copy(arm+1,Shoulder+offset);copy(arm+2,Elbow+offset);copy(arm+4,Wrist+offset);
        Vec base=palette[37].place(rest[arm]);
        Vec shoulder=pose.at[Shoulder+offset];
        Basis clavicle=align(palette[37].rotation*(rest[arm+1]-rest[arm]),shoulder-base)*palette[37].rotation;
        place(arm,base,clavicle);
        twists(arm+31,5,arm+1,arm+2,clavicle,palette[arm+1].rotation,.10f,.225f);
        twists(arm+27,4,arm+2,arm+4,palette[arm+2].rotation,palette[arm+4].rotation,.15f,.215f);
        palette[arm+3]=palette[arm+4];
        for(int part=0;part<handSegments;part++) {
            int index=arm+5+part;
            int parent=part==0||part==5||part==9||part==13||part==17?arm+4:index-1;
            Vec bend=rig.curl[side][part];
            float magnitude=length(bend);
            Basis local=magnitude>.0001f ? turnAround(bend/magnitude,magnitude*pose.grip[side]):Basis{};
            place(index,palette[parent].place(rest[index]),palette[parent].rotation*local);
        }
    }
    return palette;
}
}
