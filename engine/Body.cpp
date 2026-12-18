#include "Fight.hpp"

namespace fl {
const char *const siteNames[SiteCount]={
    "Skull", "Jaw", "Neck", "Ribs", "Spine", "Pelvis",
    "L shoulder", "L upper arm", "L elbow", "L forearm", "L wrist", "L hand",
    "L thigh", "L knee", "L shin", "L ankle", "L foot",
    "R shoulder", "R upper arm", "R elbow", "R forearm", "R wrist", "R hand",
    "R thigh", "R knee", "R shin", "R ankle", "R foot", "L eye", "R eye"
};
void Body::load(Site site,float amount) {
    float added=std::clamp(amount,0.f,100.f-trauma[site]);
    if (added<=0) return;
    trauma[site]+=added;
    pain=sat(pain+added*.0046f);
    if (trauma[site]>=100) recent=site;
}
void Body::loadFinger(int side,int part,float amount) {
    if(part<0||part>=20) return;
    float &digit=fingers[side!=0][part/4];
    digit=std::min(100.f,digit+amount*(part%4==0?.45f:1.f));
}
float Body::hand(int side) const {
    const auto &digits=fingers[side!=0];
    return .01f*std::max(trauma[sideSite(LHand,side)],*std::max_element(digits.begin(),digits.end()));
}
void Body::stress(float amount) {
    adrenaline=sat(adrenaline+amount);
    surge=84;
}
void Body::tick() {
    if (surge>0) surge--;
    else adrenaline=std::max(0.f,adrenaline-.0026f);
}
float Body::peak(Site first,Site last) const {
    return *std::max_element(trauma.begin()+first,trauma.begin()+last+1)*.01f;
}
bool Body::critical() const {
    return trauma[Crown]>=100 || trauma[Cervical]>=100 || trauma[Spine]>=100 || trauma[Pelvis]>=100;
}
bool Body::can(Move action,int lead) const {
    if (isPunch(action)) return arm(leadHand(action)?lead:sideStride-lead)<1;
    if (isKick(action)) return !legsFailed();
    return arm(0)<1 && arm(sideStride)<1 && hand(0)<1 && hand(sideStride)<1 && legs()<1;
}
int Body::delay(Move action,int lead) const {
    if(isKick(action)) {
        float support=ramp(.22f,1.f,leg(lead));
        float swing=ramp(.22f,1.f,leg(sideStride-lead));
        return int(std::round(7*support+5*swing));
    }
    if(isPunch(action)) return int(std::round(4*ramp(.4f,1.f,hand(leadHand(action)?lead:sideStride-lead))));
    return 0;
}
float Body::power(Move action,int lead) const {
    float strain=isPunch(action) ? arm(leadHand(action)?lead:sideStride-lead) : legs();
    if (isKick(action)) strain=leg(lead)*1.23f+leg(sideStride-lead);
    if (action>=Trip) strain=std::max({strain,arm(0),arm(sideStride)});
    return (1-.42f*strain)*(1-.36f*felt())*(1-.22f*peak(Ribs,Pelvis));
}
}
