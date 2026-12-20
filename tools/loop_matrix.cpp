#include "Fight.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>

using namespace fl;
static Rig rigs[2];

static const char *const events[]={"quiet","miss","hit","block","crush","counter","break","throw","ko","grab","pin","release","clash"};
static_assert(std::size(events)==Clash+1);

struct Match {
    int a,b,s;
    Fight start(float gap) const {
        Fight f;
        f.reset(rigs,gap,s?std::array{b,a}:std::array{a,b});
        return f;
    }
    void advance(Fight &f,int keys,int other) const {
        auto x=facingKeys(keys,!s),y=facingKeys(other,s);
        f.tick(s?y:x,s?x:y);
    }
    void sample(const char *name,int cm,Move move,int length,int defense,int press) const {
        Fight f=start(cm/100.f);
        const auto &p=f.player[s],&q=f.player[1-s];
        int event=0,ready=0,guard=0,reply=0;
        float sum=0;
        for(int tick=1;tick<=135;tick++) {
            int first=tick==1?moves[move].keys:tick==10&&length>1?(length==3?Jab:Cross):tick==24&&length==3?Cross:0;
            int second=defense==Jab?(tick==press?Jab:0):tick>=press?defense:0;
            if(!ready&&event&&!f.freeze&&!p.remaining()) ready=tick;
            float prior=q.balance,src=p.balance,hp=q.vitality;
            int id=f.serial;
            advance(f,first,second);
            if(q.guarding&&!guard) guard=tick;
            if(q.move==Lead&&!reply) reply=tick;
            if(f.serial!=id) {
                assert(f.serial==id+1||(f.serial==id+2&&f.trade.result!=Quiet&&f.trade.attacker!=f.last.attacker));
                for(int i=0;i<f.serial-id;i++) {
                    const auto &h=i?f.trade:f.last;
                    if(h.attacker==s) sum+=hp-q.vitality;
                    auto side=h.attacker==s?"A":"B";
                    auto site=h.site==SiteCount?"-":siteNames[h.site];
                    std::printf("%s,%d%d,%d,%d,%d,%d,%d,%d,%s,%s,%s,%s,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%d,%d,%d\n",
                        name,a+1,b+1,s+1,cm,press,tick,f.frame,f.freeze,side,moves[h.move].name,events[h.result],site,h.gap,h.hits,
                        h.damage,sum,h.totalDamage,h.impulse,src,p.balance,prior,q.balance,prior-q.balance,q.vitality,
                        p.remaining(),q.remaining(),q.regen,ready,guard,reply);
                    event=tick;
                    if(h.attacker==s&&h.result==Hit&&defense==0) {
                        assert(std::abs(h.damage-(hp-q.vitality))<.001f);
    #ifdef LOOP_CURRENT
                        assert(std::abs(h.staminaLoss-(prior-q.balance))<.001f);
                        if(h.route!=Unlinked) assert(std::abs(h.stringDamage-sum)<.001f);
    #endif
                    }
                }
            }
            if(!defense&&event&&tick-event==60) {
                std::printf("%s,%d%d,%d,%d,%d,%d,%d,%d,A,%s,+60,-,-1,0,0,%.4f,0,0,%.4f,%.4f,%.4f,%.4f,0,%.4f,%d,%d,%d,%d,%d,%d\n",
                    name,a+1,b+1,s+1,cm,press,tick,f.frame,f.freeze,moves[move].name,sum,src,p.balance,prior,q.balance,q.vitality,
                    p.remaining(),q.remaining(),q.regen,ready,guard,reply);
                break;
            }
            if(defense&&tick>=85) break;
        }
    }
    void protect(const char* name,int cm,int initial,int counter,int holdAt,int jabAt) const {
        Fight f=start(cm/100.f);
        const auto &p=f.player[s],&q=f.player[1-s];
        int ready=0,guard=0,reply=0,t0=0;
        for(int t=1;t<=90;t++) {
            if(t>1&&!ready&&!f.freeze&&!p.remaining()) ready=t;
            int first=t==1?int(Left|Jab):t>=holdAt?Guard:0;
            int second=t==jabAt?Jab:t==1?initial:initial==Guard&&!t0?Guard:0;
            int id=f.serial;
            float pre=p.vitality;
            advance(f,first,second);
            if(!guard&&p.guarding) guard=t;
            if(t>=jabAt&&!reply&&q.move==Lead&&q.stateAge==1) reply=t;
            if(f.serial!=id) {
                auto &h=f.last;
                if(!t0) {
                    t0=t;
                    assert(h.result==counter);
                } else if(h.attacker!=s) {
                    std::printf("%s,%d%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s,%.4f,%.4f\n",
                        name,a+1,b+1,s+1,cm,t0,jabAt,holdAt,reply,ready,guard,t,events[h.result],pre-p.vitality,p.block);
                    return;
                }
            }
        }
        std::printf("%s,%d%d,%d,%d,%d,%d,%d,%d,%d,%d,0,no-follow,0,%.4f\n",name,a+1,b+1,s+1,cm,t0,jabAt,holdAt,reply,ready,guard,p.block);
    }
};

int main(int argc,char** argv) {
    assert(argc==2);
    for(int id:{0,1}) assert(std::ifstream(id?"assets/striker.rig":"assets/grappler.rig",std::ios::binary).read((char*)&rigs[id],sizeof(Rig)));
    std::string group=argv[1];
    if(group=="hook")
        std::puts("case,pair,slot,cm,origin,jab_press,hold_guard,reply_start,ready,guard_live,reply_event,result,loss,cover");
    else std::puts("case,pair,slot,cm,reply_press,tick,frame,freeze,by,move,event,site,gap,hits,damage,sum,combo,impulse,source_before,source_after,target_before,target_after,loss,target_hp,source_busy,target_busy,regen,ready,guard,reply");
    for(int a:{0,1}) for(int b:{0,1}) for(int s:{0,1}) {
        Match m{a,b,s};
        if(group=="boxing") {
            for(int cm:{78,86,90,98,106,114,122,130,138,146,154}) {
                m.sample("cross",cm,Drive,1,0,0);
                m.sample("12",cm,Lead,2,0,0);
                m.sample("112",cm,Lead,3,0,0);
            }
            for(int len:{2,3}) for(int t:{1,10,15,20,24,26,28,30,32,34,36,38,40,42,44,46,48,50}) {
                m.sample(len==2?"12-guard":"112-guard",90,Lead,len,Guard,t);
                m.sample(len==2?"12-reply":"112-reply",90,Lead,len,Jab,t);
            }
            for(int t:{1,5,9,12,15,17,19,21}) {
                m.sample("cross-guard",90,Drive,1,Guard,t);
                m.sample("cross-reply",90,Drive,1,Jab,t);
            }
        } else if(group=="resource") {
            for(int cm:{78,90,100,110,116,120,122,124,126,128,130,132,134,136,138,140,142,144,146,148,150,154,160,180}) {
                for(auto move:{Lead,Drive,BodyCross,Hook,Chop}) m.sample("fresh",cm,move,1,0,0);
                m.sample("check",cm,Chop,1,Guard|Duck,1);
            }
        } else if(group=="hook") {
            for(int jab:{20,22,24,26,28,30,32,34,36,38,40}) for(int hold:{2,36,99}) {
                m.protect("hit",86,0,Hit,hold,jab);
                m.protect("guard",72,Guard,Blocked,hold,jab);
                m.protect("miss",122,0,Miss,hold,jab);
                m.protect("counter",86,Jab,Counter,hold,jab);
            }
        } else return 2;
    }
}
