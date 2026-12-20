#include "Fight.hpp"
#include <cassert>
#include <cstdlib>
#include <string>
#include <vector>

#ifdef NDEBUG
#error Impact checks require assertions
#endif

using namespace fl;

namespace {
Rig rigs[2];
bool candidate;
int failures, trials;
std::string id;

void check(bool pass,const char *reason) {
    if(pass) return;
    fprintf(stderr,"%s: %s\n",id.c_str(),reason);
    ++failures;
}

bool changed(const Body &a,const Body &b) {
    return a.trauma!=b.trauma || a.fingers[0]!=b.fingers[0] || a.fingers[1]!=b.fingers[1];
}

std::string state(const Fighter &f) {
    const auto &b=f.body;
    char data[512];
    snprintf(data,sizeof data,"lead=%c hp=%.4f bal=%.4f regen=%d guard=%.2f check=%.2f stun=%d speed=%.4f limp=%.4f pain=%.4f adrenaline=%.4f jabPower=%.4f lowPower=%.4f delay=%d/%d",
        f.leadSide()?'R':'L',f.vitality,f.balance,f.regen,f.block,f.legCheck,f.stun,length(f.velocity),f.limp,b.pain,b.adrenaline,
        b.power(Lead,f.leadSide()),b.power(Chop,f.leadSide()),b.delay(Lead,f.leadSide()),b.delay(Chop,f.leadSide()));
    std::string out=data;
    for(int i=0;i<SiteCount;++i) if(b.trauma[i]) out+=" "+std::string(siteNames[i])+"="+std::to_string(b.trauma[i]);
    for(int side:{0,1}) for(int i=0;i<5;++i) if(b.fingers[side][i])
        out+=(side?" Rfinger":" Lfinger")+std::to_string(i)+"="+std::to_string(b.fingers[side][i]);
    return out;
}

struct Tap {int tick; uint16_t keys;};
struct Event {
    Impact hit;
    int tick;
    float drain;
    float balance;
};
using Events=std::vector<Event>;

struct Match {
    int a,d,p;

    Events run(const char *name,float gap,std::vector<Tap> taps,int guard=0,int start=1,Tap reply={0,0}) const {
        ++trials;
        id=std::string(name)+"-"+std::to_string(a+1)+std::to_string(d+1)+"-p"+std::to_string(p+1);
        Fight fight;
        std::array<int,2> lineup;
        lineup[p]=a;
        lineup[1-p]=d;
        fight.reset(rigs,gap,lineup);
        for(auto &f:fight.player) assert(f.vitality==maxVitality && f.balance==100 && !changed(f.body,Body{}));
        Events events;
        float sum=0;
        int end=std::max(taps.back().tick,reply.tick)+95;
        for(int t=1;t<=end;++t) {
            uint16_t keys[2]={};
            for(auto tap:taps) if(t==tap.tick) keys[p]=facingKeys(tap.keys,p==0);
            keys[1-p]=t==reply.tick?facingKeys(reply.keys,p!=0):t>=start?guard:0;
            int serial=fight.serial;
            auto prior=fight.lastContact;
            Fighter before[]={fight.player[0],fight.player[1]};
            fight.tick(keys[0],keys[1]);
            if(fight.serial==serial) {
                for(int i:{0,1}) check(!changed(before[i].body,fight.player[i].body),"trauma outside contact");
            } else {
                assert(fight.serial==serial+1);
                auto h=fight.last;
                int s=h.attacker,r=1-s;
                auto &source=fight.player[s],&target=fight.player[r];
                float loss=before[r].vitality-target.vitality;
                float drain=before[r].balance-target.balance;
                events.push_back({h,t,drain,target.balance});
                check(source.vitality==before[s].vitality,"source lost HP");
                if(taps.size()==1&&!reply.tick) {
                    check(before[r].balance==100,"recipient already spent balance");
                    check(100-before[s].balance==moves[h.move].cost,"unexpected move cost");
                }
                const char *results[]={"quiet","miss","hit","block","crush","counter"};
                assert(h.result>=Miss && h.result<=Counter);
                bool recoil=changed(before[s].body,source.body);
                if(h.result==Miss) {
                    check(!recoil&&!changed(before[r].body,target.body)&&loss==0,"miss caused damage");
                } else {
                    bool defended=h.result==Blocked||h.result==Crushed;
                    if(defended) {
                        int side=leadHand(h.move)?source.leadSide():sideStride-source.leadSide();
                        auto strain=[&](const Body &b) {return isPunch(h.move)?b.arm(side):b.leg(side);};
                        check(strain(source.body)>strain(before[s].body),"missing striking limb recoil");
                    }
                    else check(candidate?!recoil:recoil,candidate?"clean source trauma":"baseline recoil absent");
                    check(changed(before[r].body,target.body),"missing recipient injury");
                    check(std::abs(loss-h.damage)<.001f,"HP loss disagrees with damage");
                    if(h.result==Blocked) check(loss==0,"block lost HP");
                    else {
                        bool linked=prior.attacker==s&&prior.hits&&before[r].stun;
                        check(h.hits==(linked?prior.hits+1:1),"hit count");
                        check(std::abs(h.totalDamage-loss-(linked?prior.totalDamage:0))<.001f,"TOTAL");
                    }
                    if(h.route>FirstJab) check(h.gap==std::max(0,h.frame-prior.frame-prior.stunFrames),"gap");
                }
                if(s==p) sum+=loss;
                printf("%s\t%.2f\t%d\t%d\tP%d\t%s\t%s\t%s\t%s\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%s\t%s\t%s\t%s\n",
                    id.c_str(),gap,t,h.frame,s+1,moves[h.move].name,results[h.result],h.site==SiteCount?"-":siteNames[h.site],
                    boxing[h.route].label,h.gap,h.hits,h.damage,h.totalDamage,sum,h.localDamage,h.impulse,drain,
                    state(before[s]).c_str(),state(source).c_str(),state(before[r]).c_str(),state(target).c_str());
            }
            if(!events.empty()&&t==events.back().tick+60) {
                const auto &e=events.back();
                int s=e.hit.attacker;
                const auto &target=fight.player[1-s];
                if(taps.size()==1&&!reply.tick&&e.hit.result==Hit)
                    check(target.balance>e.balance,"no recipient recovery after 60 ticks");
                printf("%s\t%.2f\t%d\t%d\tP%d\t%s\t+60\t\t\t\t\t\t\t\t\t\t\t\t%s\t\t%s\n",
                    id.c_str(),gap,t,fight.frame,s+1,moves[e.hit.move].name,state(fight.player[s]).c_str(),state(target).c_str());
            }
        }
        return events;
    }

    void expect(const Events &events,std::initializer_list<Result> results) const {
        if(events.size()!=results.size()) {
            fprintf(stderr,"%s: expected %zu reports, got %zu\n",id.c_str(),results.size(),events.size());
            std::exit(1);
        }
        int i=0;
        for(Result result:results) check(events[i++].hit.result==result,"unexpected outcome");
    }

    void test() const {
        constexpr int jabTick[]={11,10,12,12}, lowTick[]={16,15,17,18};
        constexpr Site lowSite[]={LThigh,LKnee,RightThigh,RightThigh};
        int pair=2*a+d;
        float punchDrain=0;
        auto fresh=[&](Move move,float gap,const char *name=nullptr) {
            auto events=run(name?name:moves[move].name,gap,{{1,moves[move].keys}});
            expect(events,{Hit});
            auto e=events.front();
            check(e.hit.move==move&&e.hit.attacker==p&&e.hit.damage>0,"wrong clean strike");
            if(move==Lead) check(e.tick==jabTick[pair],"jab timing");
            if(move==Drive) check(e.hit.route==Unlinked,"standalone cross route");
            if(move==Chop) check(e.hit.region==Base&&e.hit.impulse>0,"low missed leg");
            if(isPunch(move)) punchDrain=std::max(punchDrain,e.drain);
            if(e.hit.site==LKnee||e.hit.site==RightKnee) {
                check(e.drain>punchDrain,"knee drain did not exceed strongest punch");
                check(e.drain+.001f>=.89f*e.hit.impulse,"knee drain below original base rate");
            }
            return e;
        };
        for(auto move:{Lead,Hook,Drive,BodyCross}) fresh(move,move==Hook?.78f:.90f);
        auto low=fresh(Chop,1.22f);
        check(low.tick==lowTick[pair]&&low.hit.site==lowSite[pair],"low timing or site");
        fresh(Round,1.22f);
        fresh(Push,1.32f);
        auto close=fresh(Chop,.91f,"low-close");
        check(close.hit.site==LThigh||close.hit.site==RightThigh,"missing thigh control");
        auto far=fresh(Chop,1.42f,"low-far");
        constexpr Site farSite[]={LKnee,RightKnee,LThigh,RightKnee};
        check(far.hit.site==farSite[pair],"far low site");

        expect(run("miss-jab-low",1.30f,{{1,Jab},{109,Low}}),{a?Hit:Miss,Hit});
        auto wide=run("wide-jab-low",1.42f,{{1,Jab},{109,Low}});
        expect(wide,{Miss,Hit});
        check(wide[0].hit.move==Lead&&wide[1].hit.move==Chop&&wide[1].hit.site==(pair?RightThigh:LThigh),"miss then thigh");
        auto miss=run("whiff",2.f,{{1,Low}});
        expect(miss,{Miss});
        check(miss.front().drain==0,"whiff drained recipient");
        expect(run("guard-jab",.90f,{{1,Jab}},Guard),{Blocked});
        expect(run("guard-repeat",1.22f,{{1,Kick},{67,Kick},{133,Kick}},Guard),{Blocked,Blocked,Crushed});
        expect(run("check-repeat",1.22f,{{9,Low},{75,Low},{141,Low}},Guard|Duck),{Blocked,Blocked,Crushed});
        auto counter=run("counter-jab",.89f,{{1,Jab}},0,1,{1,Kick});
        if(pair) {
            expect(counter,{Counter});
            check(counter[0].hit.attacker==p&&counter[0].hit.move==Lead,"missing jab counter");
        } else {
            expect(counter,{Miss,Hit});
            check(counter[1].hit.attacker!=p&&counter[1].hit.move==Round,"missing kick response");
        }
        auto reply=run("return",.90f,{{1,Jab}},0,1,{40,Cross});
        expect(reply,{Hit,Hit});
        check(reply[1].hit.attacker!=p&&reply[1].hit.move==Drive,"missing return cross");

        auto two=run("jab-cross",.90f,{{1,Jab},{10,Cross}});
        expect(two,{Hit,Hit});
        check(two[0].hit.route==FirstJab&&two[1].hit.route==OneTwo,"1-2 route");
        std::vector<Tap> triple={{1,Jab},{10,Jab},{24,Cross}};
        auto three=run("jab-jab-cross",.90f,triple);
        expect(three,{Hit,Hit,Hit});
        check(three[0].hit.route==FirstJab&&three[1].hit.route==DoubleJab&&three[2].hit.route==OneOneTwo,"1-1-2 route");
        check(three[1].hit.hits==2&&three[1].hit.gap==0,"double jab gap");
        expect(run("string-break",.90f,triple,Guard,26),{Hit,Hit,Blocked});
        expect(run("string-guard",.90f,triple,Guard),{Blocked,Blocked,Blocked});
        expect(run("string-miss",2.f,triple),{Miss,Miss});
    }
};
}

int main(int argc,char **argv) {
    if(argc!=2||(std::string(argv[1])!="--baseline"&&std::string(argv[1])!="--candidate")) {
        fprintf(stderr,"usage: impact_checks --baseline|--candidate\n");
        return 2;
    }
    candidate=std::string(argv[1])=="--candidate";
    for(int i:{0,1}) {
        auto file=fopen(i?"assets/striker.rig":"assets/grappler.rig","rb");
        assert(file&&fread(&rigs[i],sizeof(Rig),1,file)==1&&fgetc(file)==EOF);
        fclose(file);
    }
    puts("case\tgap_m\ttick\tframe\tsource\tmove\tresult\tsite\troute\tgap\thits\tdamage\tTOTAL\tattack_sum\tlocal\timpulse\tdrain\tsource_before\tsource_after\ttarget_before\ttarget_after");
    for(int p:{0,1}) for(int a:{0,1}) for(int d:{0,1}) Match{a,d,p}.test();
    fprintf(stderr,"%d trials, %d failures\n",trials,failures);
    return failures?1:0;
}
