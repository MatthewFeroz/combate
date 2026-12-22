#include "Fight.hpp"

namespace fl {
void Fighter::plant(float gap,bool reset,bool holdLead) {
    float scale=stats().height/1.8f;
    int lead=leadSide()/sideStride;
    bool kick=isKick(move);
    float speed=length(velocity);
    float stride=ramp(.1f,1.85f,speed);
    float lane=1-ramp(.84f,1.08f,gap);
    float stepTimeSpan=mix(.145f,.088f,stride);
    Vec across=cross(up,forward);
    Vec desired[2],heading[2];
    float urgency[2]{};
    for(int index:{0,1}) {
        FootPlant &foot=feet[index];
        float hand=index?-1.f:1.f;
        float depth=(index==lead?.239f:-.246f)*(1-.245f*stride);
        desired[index]=pos+(across*(hand*(id?.157f:.141f))+forward*depth)*scale;
        if(index==lead) desired[index]-=across*(.076f*lane);
        static const Basis yawLeadPos=yaw(.095f),yawLeadNeg=yaw(-.095f);
        static const Basis yawRearPos=yaw(.61f),yawRearNeg=yaw(-.61f);
        heading[index]=(index==lead?(hand>0?yawLeadPos:yawLeadNeg):(hand>0?yawRearPos:yawRearNeg))*forward;
        if(reset||(kick&&index!=lead&&stateAge>=start(move)-2&&stateAge<=start(move)+moves[move].active)) {
            foot={};foot.position=desired[index];foot.heading=heading[index];
            continue;
        }
        if(!foot.grounded()) {
            if(move==Idle) {
                Vec predicted=desired[index]+limit(velocity*(foot.duration*(1.46f-foot.phase)),.248f);
                foot.destination+=limit(predicted-foot.destination,stepTime*2.9f*(1-foot.phase));
                foot.endHeading=heading[index];
            }
            float duration=foot.duration;
            if(move==ShortKnee&&index!=lead) {
                float span=length(foot.destination-foot.origin);
                duration=std::max(duration,std::min(.14f,span/4.f));
            }
            foot.phase=std::min(1.f,foot.phase+stepTime/duration);
            float travel=ease(foot.phase);
            foot.position=mix(foot.origin,foot.destination,travel);
            float lift=std::max(0.f,std::sin(pi*foot.phase));
            foot.position.y=foot.rise*(reactionAge<16?lift:sq(lift));
            foot.heading=unit(mix(foot.startHeading,foot.endHeading,travel),heading[index]);
        }
        Vec drift=desired[index]-flat(foot.position);
        urgency[index]=length(drift+velocity*.054f)+.14f*length(foot.heading-heading[index]);
        if(index==lead) urgency[index]+=lane*std::abs(dot(drift,across));
        urgency[index]+=.058f*std::max(0.f,dot(foot.position-pos,velocity));
        urgency[index]+=1.6f*std::max(0.f,length(flat(foot.position)-pos)-.36f*scale);
    }
    if(reset||legCheck>0||!feet[0].grounded()||!feet[1].grounded()) return;
    auto step=[&](int index,Vec destination,float duration) {
        FootPlant &foot=feet[index];
        float span=length(destination-foot.position);
        if(span<.022f&&dot(foot.heading,heading[index])>.985f) return;
        foot.origin=flat(foot.position);foot.destination=flat(destination);
        foot.startHeading=foot.heading;foot.endHeading=heading[index];
        foot.phase=0;foot.duration=duration;
        foot.rise=scale*std::clamp(.022f+span*.135f,.025f,.086f);
    };
    if(move!=Idle && stateAge<start(move)+moves[move].active) {
        float progress=ramp(1,start(move)+1,stateAge);
        Vec shift=forward*(stepDistance*(1-progress))+velocity*.049f;
        int rear=1-lead;
        if(!kick&&length(feet[rear].position-pos-shift)>.484f*scale&&stateAge<start(move)-3) {
            step(rear,desired[rear]+shift*.74f,.089f);
        } else if(stateAge==0&&(stepDistance>.028f||urgency[lead]>.10f)) {
            float duration=kick?(move==Chop?4.f:5.f)/ticksPerSecond:std::clamp((start(move)-2.f)/60,.107f,.165f);
            Vec plant=desired[lead]+shift;
            if(kick) plant-=forward*(.115f*scale);
            step(lead,plant,duration);
        } else if(!kick&&stateAge<start(move)-3&&length(feet[lead].position-desired[lead]-shift)>.21f*scale) {
            step(lead,desired[lead]+shift,.098f);
        }
        return;
    }
    int next=urgency[0]>urgency[1]?0:1;
    if(urgency[next]<(move==Idle?.073f:.049f)) return;
    if(kick||(holdLead&&next==lead)) return;
    step(next,desired[next]+limit(velocity*stepTimeSpan*1.36f,.247f),stepTimeSpan);
}
}
