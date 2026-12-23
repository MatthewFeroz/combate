#include "Fight.hpp"

namespace fl {
static constexpr int stickShift=11,diagonals=5;
uint16_t stickCommand(float x,float y,uint16_t previous) {
    float radius=std::sqrt(x*x+y*y);
    if(radius<(previous?.19f:.26f)) return 0;
    int keys=0;
    if(std::abs(x)>.22f*radius) keys|=x<0?Left:Right;
    if(std::abs(y)>.22f*radius) keys|=y<0?Near:Far;
    float angle=math::atan2(std::abs(y),std::abs(x));
    int sector=std::clamp(int(std::round(angle*12/pi)),1,diagonals);
    int effort=std::clamp(int(std::round((radius-.18f)*6/.82f)),1,6);
    return uint16_t(keys|(((effort-1)*diagonals+sector)<<stickShift));
}
int leaning(uint16_t keys) {
    int lean=keys&directions,code=keys>>stickShift;
    if(code&&(lean&(Left|Right))&&(lean&(Far|Near))) lean&=(code-1)%diagonals<3?Left|Right:Far|Near;
    return lean&(lean-1)?0:lean;
}
int freshLean(uint16_t keys,uint16_t before) {
    if(keys>>stickShift) return leaning(keys)==leaning(before)?0:leaning(keys);
    return leaning(keys&~before);
}
static float stickPressure(uint16_t keys) {
    int code=keys>>stickShift;
    return code?float(1+(code-1)/diagonals)/6:1.f;
}
Vec movementInput(uint16_t keys,Vec axis) {
    float x=float(bool(keys&Right))-float(bool(keys&Left));
    float y=float(bool(keys&Near))-float(bool(keys&Far));
    int code=keys>>stickShift;
    if(code&&x&&y) {
        float angle=(1+(code-1)%diagonals)*pi/12;
        x*=math::cos(angle);
        y*=math::sin(angle);
    }
    return limit(axis*x+cross(axis,up)*y,1)*stickPressure(keys);
}
void Footwork::read(uint16_t keys,float balance) {
    int next=keys&directions;
    const bool single=next&&!(next&(next-1));
    if((keys&(attacks|Duck|Guard))||(next&&!single)) {
        *this={};
        return;
    }
    if(!next) {
        if(held) window=firm&&held<longHold&&!burst?11:0;
        else if(window>0) --window;
        held=burst=0;
        return;
    }
    if(next!=direction) {
        *this={};
        direction=next;
    }
    const bool firmNow=stickPressure(keys)>=.8f;
    firm=(held&&firm)||firmNow;
    held=std::min(held+1,longHold);
    if(burst) --burst;
    if(window&&held<=3&&firmNow&&balance>=12) burst=10;
    if(held>=3||burst) window=0;
}

void Fighter::plant(float gap,bool reset,bool holdLead,float turnRate,const FootPlant *opposingLead) {
    float scale=stats().height/1.8f;
    int lead=leadSide()/sideStride;
    bool kick=isKick(move);
    bool pivot=isGrab(move)&&stateAge<enterTurn;
    float speed=length(velocity);
    float stride=ramp(.25f,1.65f,speed);
    float lane=1-ramp(.84f,1.08f,gap);
    float stepTimeSpan=mix(.142f,.122f,ramp(.40f,1.65f,speed))-.015f*ramp(1.65f,2.55f,speed);
    stepTimeSpan-=.024f*ramp(1.f,2.5f,std::abs(turnRate));
    if(footwork.burst) stepTimeSpan=std::min(stepTimeSpan,.098f);
    auto impairment=[&](int side) {
        float knee=body.injury(sideSite(LKnee,side))*.01f;
        return ramp(.16f,.90f,std::max(knee,.73f*body.leg(side)));
    };
    float asymmetry=impairment(0)-impairment(sideStride);
    float target=reset||doll.active?0.f:asymmetry;
    limp+=std::clamp(target-limp,-stepTime*5.f,stepTime*5.f);
    float shift=0;
    for(int i:{0,1}) {
        const auto &foot=feet[i];
        if(foot.walking&&!foot.grounded()) {
            float transfer=ramp(.015f,.10f,length(foot.destination-foot.origin));
            shift=(i?-1.f:1.f)*transfer*math::sin(pi*foot.phase)*std::abs(limp);
        }
    }
    weightShift+=(shift-weightShift)*(stepTime*15.f);
    auto swingTime=[&](int foot) {
        float injury=foot?-limp:limp;
        return stepTimeSpan+.123f*std::max(0.f,injury)+.011f*std::min(0.f,injury);
    };
    Vec across=cross(up,forward);
    Vec desired[2],heading[2];
    float urgency[2]{};
    bool braking=!(input&directions);
    auto landing=[&](int index,float remaining) {
        Vec anchor=flat(feet[1-index].position);
        float look=remaining+.48f*swingTime(1-index);
        if(braking) look=std::min(look,speed/32.f);
        float turn=std::clamp(turnRate*look,-.55f,.55f);
        Vec facingNext=yaw(turn)*forward,side=cross(up,facingNext)*stats().lead;
        Vec center=pos+yaw(turn*.5f)*velocity*look;
        float sign=index==lead?1.f:-1.f;
        Vec separation=(center+yaw(turn)*(desired[index]-pos)-anchor)*sign;
        if(index==lead&&opposingLead) {
            Vec offset=separation+anchor-flat(opposingLead->position)+(heading[index]-opposingLead->heading)*.11f;
            Vec lateral=cross(up,facingNext);
            float conflict=.18f+dot(offset,lateral);
            float weight=1-ramp(.14f,.32f,std::abs(dot(offset,facingNext)));
            separation-=lateral*(std::clamp(conflict,0.f,.09f)*weight);
        }
        float depth=std::clamp(dot(separation,facingNext),scale*.294f,scale*.719f);
        float width=std::clamp(dot(separation,side),scale*.196f,scale*.52f);
        Vec span=facingNext*depth+side*width;
        Vec outside=across*stats().lead;
        span+=outside*std::max(0.f,.171f*scale-dot(span,outside));
        return anchor+limit(span,.76f*scale)*sign;
    };
    for(int index:{0,1}) {
        FootPlant &foot=feet[index];
        float hand=index?-1.f:1.f;
        float depth=(id?.218f:.253f)*(index==lead?1.f:-1.f)*(1-.085f*stride);
        float width=(id?.171f:.148f)-(index==lead?.032f*lane:0.f);
        float split=index==lead&&opposingLead?1-ramp(.87f,1.04f,gap):0;
        if(split>0) {
            float oldWidth=width;
            width=mix(width,id?.26f:.06f,split);
            if(gap>.76f) {
                float ahead=gap/scale-depth;
                float arc=ahead-std::sqrt(std::max(.05f,sq(ahead)+sq(oldWidth)-sq(width)));
                depth+=arc*ramp(.76f,.90f,gap);
            }
        }
        desired[index]=pos+(across*(hand*width)+forward*depth)*scale;
        heading[index]=yaw(hand*(index==lead?mix(.06f,id?.26f:-.18f,split):id?.49f:.76f))*forward;
        if(reset||(kick&&index!=lead&&stateAge>=start(move)-2&&stateAge<=start(move)+moves[move].active)) {
            foot={};foot.position=desired[index];foot.heading=heading[index];
            continue;
        }
        if(!foot.grounded()) {
            float traveled=foot.walking?ramp(.065f,.935f,foot.phase):ease(foot.phase);
            if(stomp()&&stateAge==0&&index==lead&&traveled<.9f) {
                foot.destination=flat(desired[lead]+forward*(stepDistance-.115f*scale)+velocity*.049f);
                foot.origin=flat(foot.position-foot.destination*traveled)*(1/(1-traveled));
                foot.duration=stompPlant/(ticksPerSecond*(1-foot.phase));
            }
            if(move==Idle||pivot) {
                float remaining=foot.duration*(1-foot.phase);
                Vec predicted=landing(index,remaining);
                predicted=foot.origin+limit(predicted-foot.origin,std::min(.44f*scale,foot.duration*3.25f));
                float steer=1-ramp(.28f,.74f,foot.phase);
                if(dot(predicted-foot.origin,foot.destination-foot.origin)<0) steer*=.35f;
                foot.destination+=limit(predicted-foot.destination,stepTime*2.2f*steer);
                Vec turn=yaw(turnRate*(remaining+.45f*stepTimeSpan))*heading[index];
                foot.endHeading=unit(foot.endHeading+limit(turn-foot.endHeading,stepTime*6.f*steer));
            }
            float duration=foot.duration;
            if(move==ShortKnee&&index!=lead) {
                float span=length(foot.destination-foot.origin);
                duration=std::max(duration,std::min(.14f,span/4.f));
            }
            foot.phase=std::min(1.f,foot.phase+stepTime/duration);
            float travel=foot.walking?ramp(.065f,.935f,foot.phase):ease(foot.phase);
            foot.position=mix(foot.origin,foot.destination,travel);
            float lift=std::max(0.f,math::sin(pi*foot.phase));
            foot.position.y=foot.rise*(foot.walking?lift*(.76f+.24f*lift):reactionAge<16?lift:sq(lift));
            foot.heading=unit(mix(foot.startHeading,foot.endHeading,travel),heading[index]);
        }
        Vec drift=desired[index]-flat(foot.position);
        urgency[index]=length(drift+velocity*.054f)+.14f*length(foot.heading-heading[index]);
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
        foot.walking=move==Idle||pivot;
        foot.rise=scale*(foot.walking?std::clamp(.014f+span*.073f,.018f,.048f):std::clamp(.022f+span*.135f,.025f,.086f));
        if(foot.walking) foot.rise*=1-.49f*std::max(0.f,index?-limp:limp);
    };
    if(move!=Idle&&!pivot&&stateAge<start(move)+moves[move].active) {
        float progress=ramp(1,start(move)+1,stateAge);
        Vec shift=forward*(stepDistance*(1-progress))+velocity*.049f;
        int rear=1-lead;
        if(fromClinch&&move==ShortKnee&&stateAge==0) {
            Vec base=feet[lead].position;
            Vec outside=across*stats().lead;
            float lane=std::clamp(dot(base-pos,outside),.13f*scale,(opposingLead?.28f:.18f)*scale);
            Vec anchor=pos+outside*lane-forward*(.055f*scale);
            step(lead,base+limit(anchor-base,.268f*scale),3.75f/ticksPerSecond);
            return;
        }
        if(isGrab(move)&&stateAge>=std::max(1,enterTurn)&&gap<.88f) {
            float support=length(flat(feet[lead].position-pos-forward*gap));
            float remaining=(start(move)+1.f-stateAge)/ticksPerSecond;
            if(support>.64f*scale&&remaining>.073f) {
                float duration=std::min(.11f,remaining);
                Vec plant=desired[lead]+shift;
                step(lead,feet[lead].position+limit(plant-feet[lead].position,duration*3.8f),duration);
                return;
            }
        }
        if(stomp()) {
            Vec plant=desired[lead]+shift-forward*(.115f*scale);
            if(stateAge<=3&&length(plant-feet[lead].position)>.06f) step(lead,plant,(stompPlant-stateAge)/ticksPerSecond);
            return;
        }
        if(!kick&&length(feet[rear].position-pos-shift)>.484f*scale&&stateAge<start(move)-3) {
            step(rear,desired[rear]+shift*.74f,.089f);
        } else if(stateAge==enterTurn&&(stepDistance>.028f||urgency[lead]>.10f)) {
            float duration=std::clamp((start(move)-2.f)/60,.107f,.165f);
            if(kick) duration=(move==Chop?4.f:5.f)/ticksPerSecond;
            if(isGrab(move)&&enterTurn>0) duration=.128f;
            Vec plant=desired[lead]+shift;
            if(kick) plant-=forward*(.115f*scale);
            step(lead,plant,duration);
        } else if(!kick&&stateAge<start(move)-3&&length(feet[lead].position-desired[lead]-shift)>.21f*scale) {
            step(lead,desired[lead]+shift,.098f);
        }
        return;
    }
    int next=urgency[0]>urgency[1]?0:1;
    if(kick) return;
    if(move!=Idle&&!pivot) {
        if(urgency[next]>.049f) step(next,desired[next]+limit(velocity*stepTimeSpan*1.36f,.247f),stepTimeSpan);
        return;
    }
    float drift=std::max(urgency[0],urgency[1]);
    bool turning=std::abs(turnRate)>1.35f;
    if(drift<.073f&&(speed<.42f||braking)&&!turning) return;
    if(drift>.12f||turning) {
        for(int i:{0,1}) {
            Vec correction=landing(i,swingTime(i))-feet[i].position;
            urgency[i]=length(correction)+.14f*length(feet[i].heading-heading[i]);
        }
        next=urgency[0]>urgency[1]?0:1;
    } else if(speed>.18f&&!braking&&std::abs(urgency[0]-urgency[1])<.068f) {
        Vec direction=forward+across*(stats().lead*.8f);
        next=dot(velocity,direction)>=0?lead:1-lead;
    }
    if(std::abs(limp)>.35f&&!braking&&!turning&&speed>.17f) {
        int hurt=limp>0?0:1;
        Vec catchUp=landing(hurt,swingTime(hurt))-feet[hurt].position;
        if(dot(catchUp,unit(velocity))>.11f&&urgency[1-hurt]<.16f) next=hurt;
    }
    if(holdLead&&next==lead) return;
    if(drift<.085f&&!braking) stepTimeSpan=std::min(stepTimeSpan,.118f+.029f*std::abs(limp));
    float duration=swingTime(next);
    Vec destination=landing(next,duration);
    Vec origin=feet[next].position;
    step(next,origin+limit(destination-origin,std::min(.46f*scale,duration*3.45f)),duration);
}
}
