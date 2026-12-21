#pragma once
#include "Deform.hpp"
#include "Motion.hpp"
#include <cstdio>
#include <vector>

namespace fl {
struct Track {
    static constexpr uint32_t magic=0x54424D43,version=2;
    enum Turn {Pelvis,Lumbar,Thorax,Cervical,Skull,Foot,RFoot,TurnCount};
    struct Frame {
        Joints at;
        Basis turn[TurnCount];
        Vec ball[2];
        float lift[2];
    };
    float ankle[2]{};
    Vec girdle[2];
    std::vector<Frame> frames;
    int ticks() const {return int(frames.size())-1;}

    bool load(const char *path) {
        FILE *file=std::fopen(path,"rb");
        if(!file) return false;
        uint32_t header[4]{};
        bool valid=std::fread(header,sizeof header,1,file)==1&&header[0]==magic&&header[1]==version&&
            header[2]>=2&&header[2]<=600&&header[3]==ticksPerSecond&&
            std::fread(ankle,sizeof ankle,1,file)==1&&std::fread(girdle,sizeof girdle,1,file)==1;
        if(valid) {
            frames.resize(header[2]+1);
            valid=std::fread(frames.data(),sizeof(Frame),frames.size(),file)==frames.size()&&std::fgetc(file)==EOF;
        }
        std::fclose(file);
        return valid;
    }

    Pose pose(int tick,int id,const Rig &rig,Vec origin,Vec forward) const {
        const Frame &frame=frames[tick],&first=frames.front();
        const auto &bind=rig.bind;
        float source=0,fitted=0;
        for(int side:{0,sideStride}) {
            source+=length(first.at[Knee+side]-first.at[Hip+side])+length(first.at[Ankle+side]-first.at[Knee+side]);
            fitted+=rig.span(Hip+side,Knee+side)+rig.span(Knee+side,Ankle+side);
        }
        float scale=fitted/source;
        Pose pose;
        auto &turn=pose.rotation;
        turn[Root]=frame.turn[Pelvis];
        turn[Waist]=frame.turn[Lumbar];
        turn[Chest]=frame.turn[Thorax];
        turn[Neck]=frame.turn[Cervical];
        turn[Head]=frame.turn[Skull];
        Vec sockets=(bind[Hip]+bind[RHip])*.5f;
        Vec middle=flat(frame.at[Root])*scale+up*((bind[Ankle].y+bind[RAnkle].y)*.5f+(frame.at[Root].y-(ankle[0]+ankle[1])*.5f)*scale);
        pose.at[Root]=middle+turn[Root]*(bind[Root]-sockets);
        seatSpine(rig,pose,{});
        for(int side:{0,sideStride}) {
            int hand=side?1:0,shoulder=Shoulder+side,elbow=Elbow+side,wrist=Wrist+side,hip=Hip+side,knee=Knee+side,foot=Ankle+side;
            Vec rest=bind[shoulder]-bind[Chest];
            Vec carried=turn[Chest].inverse()*(frame.at[shoulder]-frame.at[Chest])-girdle[hand];
            pose.at[shoulder]=pose.at[Chest]+turn[Chest]*(rest+carried*(length(rest)/length(girdle[hand])));
            pose.at[elbow]=pose.at[shoulder]+unit(frame.at[elbow]-frame.at[shoulder])*rig.span(shoulder,elbow);
            pose.at[wrist]=pose.at[elbow]+unit(frame.at[wrist]-frame.at[elbow])*rig.span(elbow,wrist);
            pose.at[hip]=middle+turn[Root]*(bind[hip]-sockets);
            turn[foot]=frame.turn[Foot+hand];
            Vec target=flat(frame.ball[hand])*scale-flat(turn[foot]*ballPivot(id));
            target.y=soleHeight(turn[foot],rig,hand)+frame.lift[hand]*scale;
            pose.at[knee]=jointIK(pose.at[hip],target,frame.at[knee]-frame.at[hip],rig.span(hip,knee),rig.span(knee,foot));
            pose.at[foot]=target;
        }
        Basis heading=facing(forward);
        for(Vec &point:pose.at) point=origin+heading*point;
        for(int bone:{Root,Waist,Chest,Neck,Head,Ankle,RAnkle}) turn[bone]=heading*turn[bone];
        rotateLimbs(pose,rig);
        return pose;
    }
};
}
