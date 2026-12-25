#include "ReadExchange.h"
#include <algorithm>
#include <cctype>
#include <future>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace fl;

namespace {
std::string slugOf(std::string name) {
    for(char& c:name) c=c==' '||c=='_'?'-':char(std::tolower(static_cast<unsigned char>(c)));
    return name;
}

Move findMoveByName(std::string query) {
    query=slugOf(query);
    for(const auto& m:moves)
        if(query==slugOf(m.name)||query==std::to_string(m.id)) return m.id;
    constexpr std::pair<const char*, Move> aliases[]={
        {"lead",Lead},{"drive",Drive},{"body",BodyCross},{"hook",Hook},{"low",Chop},{"chop",Chop},
        {"kick",Round},{"round",Round},{"push",Push},{"knee",ShortKnee},
        {"turn",Sasae},{"shoulder",ShoulderThrow}
    };
    for(auto [name,id]:aliases) if(query==name) return id;
    return MoveCount;
}

void writeMove(std::ostream& out,const Action& m) {
    constexpr const char* heights[]={"High","Mid","LowLine","Grab"};
    out<<R"({"id":)"<<m.id<<R"(,"slug":)"<<std::quoted(slugOf(m.name))<<R"(,"name":)"<<std::quoted(m.name)
       <<R"(,"height":)"<<std::quoted(heights[m.height])<<R"(,"startup":)"<<m.startup<<R"(,"active":)"<<m.active
       <<R"(,"recovery":)"<<m.recovery<<R"(,"total":)"<<m.total()<<R"(,"step":)"<<m.step<<R"(,"mass":)"<<m.mass
       <<R"(,"cost":)"<<m.cost<<R"(,"spacing":)"<<m.spacing<<R"(,"keys":)"<<m.keys
       <<R"(,"afterClinch":)"<<m.afterClinch<<R"(,"grapplerOnly":)"<<(m.grapplerOnly?"true":"false")<<"}";
}

std::string catalogue() {
    std::ostringstream out;
    out<<"{\n  \"schemaVersion\": 2,\n  \"moves\": [\n";
    for(int i=1;i<MoveCount;i++) {
        if(retired(Move(i))) continue;
        out<<"    ";
        writeMove(out,moves[i]);
        out<<(i+1<MoveCount?",\n":"\n");
    }
    out<<"  ]\n}\n";
    return out.str();
}

bool history(const char* path,const Rig (&rigs)[2]) {
    Exchange take;
    std::vector<uint32_t> raw;
    if(!readExchange(path,rigs,take,raw)) return false;
    constexpr const char* phases[]={"free","startup","active","recovery","stun","guard","duck","ground","held","finished"};
    static_assert(std::size(phases)==Finished+1);
    std::puts("tick,frame,slot,fighter,raw,pressed,released,phase,move,age,buffer,burst,hp,stamina,serial");
    for(int t=1;t<=take.length();t++) for(int i:{0,1}) {
        auto& keys=take.inputs[t-1];
        auto& fight=take.recorded[t];
        auto& p=fight.player[i];
        auto prior=take.recorded[t-1].player[i].input;
        if(i&&keys.restartLoop) prior&=~attacks;
        unsigned mask=i?keys.second:keys.first;
        constexpr unsigned buttons=directions|attacks|Guard|Duck;
        auto phase=fight.pin.owner>=0||fight.tie.owner>=0?Held:p.visiblePhase();
        std::printf("%d,%d,%d,%d,%u,%u,%u,%s,%s,%d,%d,%d,%.4f,%.4f,%d\n",
            t,fight.frame,i+1,p.id+1,mask,mask&~prior&buttons,prior&~mask&buttons,phases[phase],
            moves[p.move].name,p.stateAge,p.buffer,p.footwork.burst,p.vitality,p.balance,fight.serial);
    }
    return true;
}

float maxLimbErrorMm(const Fighter &f, const Rig &rig) {
    static constexpr int pairs[][2] = {
        {Shoulder, Elbow}, {Elbow, Wrist}, {RShoulder, RElbow}, {RElbow, RWrist},
        {Hip, Knee}, {Knee, Ankle}, {RHip, RKnee}, {RKnee, RAnkle}
    };
    float worst = 0.f;
    for (auto &pair : pairs) {
        float actual = length(f.pose.at[pair[1]] - f.pose.at[pair[0]]);
        float expected = rig.span(pair[0], pair[1]);
        worst = std::max(worst, std::abs(actual - expected) * 1000.f);
    }
    return worst;
}

bool test(const Rig (&rigs)[2]) {
    bool passed=true;
    auto check=[&](const char* name,bool ok) {
        std::printf("%s  %s\n",ok?"PASS":"FAIL",name);
        passed&=ok;
    };
    float maxError=0;
    for(bool swapped:{false,true}) {
        Fight jab,guard,duck;
        jab.reset(rigs,1.12f,swapped);
        guard.reset(rigs,1.22f,swapped);
        duck.reset(rigs,1.12f,swapped);
        for(int t=0;t<6;t++) duck.tick(0,Duck);
        for(int t=0;t<32;t++) {
            jab.tick(t?0:Jab,0);
            guard.tick(t?0:Cross,Guard);
            duck.tick(t?0:Jab,Duck);
            maxError=std::max(maxError,maxLimbErrorMm(jab.player[0],rigs[jab.player[0].id]));
        }
        check("clean jab",jab.last.result==Hit&&jab.player[1].vitality<maxVitality);
        check("standing guard",guard.last.result==Blocked&&guard.player[1].vitality==maxVitality);
        check("duck under jab",duck.player[1].vitality==maxVitality);
    }
    check("limb lengths within 0.05 mm",maxError<=.05f);
    for(int slot:{0,1}) {
        for(int start:{1,22,23,24,25}) {
            Fight fight;
            fight.reset(rigs,1.22f,std::array{1,1});
            float peak=0;
            for(int tick=1;tick<=30;tick++) {
                int kick=tick==1?Kick:0,guard=tick>=start?Guard:0;
                auto &defender=fight.player[1-slot];
                Vec previous=defender.pose.at[RElbow];
                fight.tick(slot?guard:kick,slot?kick:guard);
                peak=std::max(peak,length(defender.pose.at[RElbow]-previous));
            }
            const auto &hit=fight.last;
            bool caught=hit.result==Blocked&&hit.damage==0&&(start!=22||hit.frame==23);
            bool late=hit.result==Hit&&hit.site==Ribs&&hit.damage>0;
            check("body kick needs time to brace",hit.move==Round&&hit.attacker==slot&&(start<=23?caught:late));
            check("body kick guard follows the arm",peak<.105f);
        }
        for(int id:{0,1}) for(int mm:{690,700,710}) {
            Fight fight;
            fight.reset(rigs,mm/1000.f,std::array{id,id});
            int clash=0;
            for(int tick=1;tick<=30;tick++) {
                int push=tick==9?facingKeys(Right|Kick,!slot):0;
                int round=tick==1?Kick:0;
                auto serial=fight.serial;
                fight.tick(slot?round:push,slot?push:round);
                if(fight.serial!=serial&&fight.last.result==Clash&&fight.last.move==Push) clash=tick;
            }
            const auto &hit=fight.last;
            bool counter=hit.result==Counter&&hit.move==Round&&hit.attacker==1-slot;
            bool body=(hit.site==Pelvis||hit.site==Ribs)&&hit.damage>0&&fight.player[slot].vitality<maxVitality;
            bool arm=hit.site==(id?RightElbow:LElbow)&&hit.localDamage>0&&fight.player[slot].vitality==maxVitality;
            check("body kick reaches torso or exposed elbow first",counter&&clash>0&&(arm||(!id&&body)));
        }
        auto crossAt=[&](int attacker,int target,int mm,bool retreat=false) {
            Fight fight;
            fight.reset(rigs,mm/1000.f,slot?std::array{target,attacker}:std::array{attacker,target});
            for(int tick=1;tick<=26&&!fight.serial;tick++) {
                uint16_t punch=tick==1?Cross:0,defense=retreat&&tick>=11?facingKeys(Left,slot!=0):0;
                fight.tick(slot?defense:punch,slot?punch:defense);
            }
            return fight.last;
        };
        auto jawHit=[&](const Impact& hit) {
            return hit.attacker==slot&&hit.move==Drive&&hit.result==Hit&&hit.site==Jaw&&hit.damage>0;
        };
        struct Range {int attacker,target,first,last;};
        for(auto [a,d,first,last]:{Range{0,0,1214,1215},Range{0,1,826,827},Range{0,1,1254,1255},
                                   Range{1,0,1347,1348},Range{1,1,1374,1375},Range{1,1,1429,1434}}) {
            auto prior=crossAt(a,d,first);
            for(int mm=first+1;mm<=last;mm++) {
                auto hit=crossAt(a,d,mm);
                bool smooth=jawHit(prior)&&jawHit(hit)&&std::abs(hit.damage-prior.damage)<=6.4f;
                if(mm==1430) smooth&=prior.frame==19&&hit.frame==19&&prior.stunFrames==hit.stunFrames;
                if(!smooth) std::printf("P%d cross %d to %d mm: %.3f to %.3f HP\n",slot+1,mm-1,mm,prior.damage,hit.damage);
                check("cross damage across 1 mm",smooth);
                prior=hit;
            }
        }
        check("cross at full reach",jawHit(crossAt(0,0,1221))&&crossAt(0,0,1222).result==Miss);
        auto retreat=crossAt(0,1,890,true);
        check("cross against retreat",retreat.result==Hit&&(retreat.site==Jaw||retreat.site==Crown)&&retreat.damage>55&&
              retreat.stunFrames==24&&crossAt(0,1,920,true).result==Miss);
    }
    Fight miss,high,low,raised;
    miss.reset(rigs,2.50f,false);
    high.reset(rigs,1.22f,false);
    low.reset(rigs,1.22f,false);
    raised.reset(rigs,1.22f,false);
    for(int t=0;t<8;t++) {
        high.tick(0,Guard);
        low.tick(0,Guard|Duck);
    }
    bool contact=false;
    for(int t=0;t<45;t++) {
        miss.tick(t?0:Right|Kick,0);
        high.tick(t?0:Low,Guard);
        low.tick(t?0:Low,Guard|Duck);
        raised.tick(t?0:Low,t==4?Left|Kick:0);
        auto& h=raised.last;
        contact|=h.move==Chop&&(h.result==Hit||h.result==Counter||h.result==Clash);
    }
    check("unreachable push kick",miss.player[1].vitality==maxVitality&&miss.last.result==Miss);
    check("low kick against high and low guard",high.last.result==Hit&&low.last.result==Blocked);
    check("low kick against raised leg",contact);
    Fight sweep;
    sweep.reset(rigs,.72f,false);
    bool grabbed=false,landed=false;
    float height=10;
    for(int t=0;t<160;t++) {
        sweep.tick(t?0:Left|Throw,0);
        grabbed|=sweep.tie.owner==0&&sweep.tie.move==Sasae;
        const Fighter& down=sweep.player[1];
        landed|=down.doll.active&&down.doll.ground>=0;
        height=std::min(height,down.pose.at[Root].y);
    }
    check("sasae catch, landing and root height",grabbed&&landed&&height>=.05f);
    {
        auto runThrow=[&](float shiftX) {
            Fight f;
            f.reset(rigs,.72f,false);
            if(shiftX!=0.f) {
                for(auto& p:f.player) {
                    p.pos.x+=shiftX;
                    for(auto& pt:p.pose.at) pt.x+=shiftX;
                    for(auto& foot:p.feet) foot.position.x+=shiftX;
                }
            }
            float dmg=0,imp=0;
            for(int t=0;t<160;t++) {
                f.tick(t?0:Left|Throw,0);
                if(f.last.result==Thrown&&f.last.damage>0) {
                    dmg=f.last.damage;
                    imp=f.last.impulse;
                    break;
                }
            }
            return std::pair<float,float>{dmg,imp};
        };
        auto [tatamiDmg,tatamiImp]=runThrow(0.f);
        auto [woodDmg,woodImp]=runThrow(3.45f);
        std::printf("  throw surface check: tatami=%.2f dmg (imp %.1f) vs hardwood=%.2f dmg (imp %.1f, %.2fx)\n",
                    tatamiDmg,tatamiImp,woodDmg,woodImp,tatamiDmg>0?woodDmg/tatamiDmg:0.f);
        check("hardwood throw deals 2x tatami landing damage",
              tatamiDmg>0&&woodDmg>tatamiDmg*1.95f&&woodDmg<tatamiDmg*2.05f&&woodImp>tatamiImp*1.40f);
    }
    for(float health:{20.f,maxVitality}) {
        Fight fight;
        fight.reset(rigs,.72f,false);
        fight.player[1].vitality=health;
        for(int tick=0;tick<240&&!fight.last.landing();tick++) fight.tick(tick?0:Left|Throw,0);
        bool finished=health<maxVitality;
        Result result=fight.last.result;
        for(int tick=0;tick<240;tick++) fight.tick(0,0);
        check(finished?"throw on the mat knocks out a hurt fighter":"throw on the mat leaves a fresh fighter in the fight",
              result==(finished?Knockout:Thrown)&&fight.winner==(finished?0:-1)&&(fight.player[1].vitality<=0)==finished);
    }
    {
        auto getUp=[&rigs](int id,int slot,uint16_t key) {
            bool facing=true;
            auto stand=[&](int land,int press) {
                Fight fight;
                fight.reset(rigs,.72f,slot?std::array{id,0}:std::array{0,id});
                for(int tick=1;tick<400;tick++) {
                    uint16_t keys[2]{};
                    keys[slot]=tick==1?Throw:tick==23?key:0;
                    if(land&&tick==land+press) keys[1-slot]=Right;
                    fight.tick(keys[0],keys[1]);
                    const Fighter &down=fight.player[1-slot];
                    if(!land&&down.doll.active&&down.doll.ground>=0) return tick;
                    if(land&&tick>land&&!down.doll.active) {
                        facing&=dot(down.forward,unit(flat(fight.player[slot].pos-down.pos)))>.99f;
                        return tick-land;
                    }
                }
                return -1;
            };
            int land=stand(0,0);
            bool even=stand(land,80)==140&&stand(land,20)==80;
            bool remembered=stand(land,-10)==73&&stand(land,0)==73&&stand(land,-11)==-1;
            return std::array{even,remembered,facing};
        };
        std::vector<std::future<std::array<bool,3>>> runs;
        for(int id:{0,1}) for(int slot:{0,1}) for(uint16_t key:{uint16_t(Jab),uint16_t(Cross),uint16_t(Low),uint16_t(Kick)})
            runs.push_back(std::async(std::launch::async,getUp,id,slot,key));
        bool even=true,remembered=true,facing=true;
        for(auto& run:runs) {
            auto result=run.get();
            even&=result[0];
            remembered&=result[1];
            facing&=result[2];
        }
        check("every throw takes the same time to get up from",even);
        check("a press up to ten ticks before landing starts the get-up",remembered);
        check("every get-up ends facing the opponent",facing);
    }
    auto sequence=[&]() {
        Fight fight;
        fight.reset(rigs,1.05f,false);
        Exchange exchange;
        exchange.recorded.push_back(fight);
        int hits=0;
        for(int t=0;t<90;t++) {
            uint16_t keys=t==0?Jab:t==13?Cross:t==28?Jab:0;
            auto serial=fight.serial;
            fight.tick(keys,0);
            if(fight.serial!=serial&&fight.last.attacker==0&&fight.last.damage>0) ++hits;
            exchange.inputs.push_back({keys,0});
            exchange.recorded.push_back(fight);
        }
        check("three distinct jab-cross-jab hits",hits==3);
        std::vector<uint32_t> data;
        if(!ExchangeFormat::write(exchange,data)) data.clear();
        return data;
    };
    auto first=sequence();
    check("repeatable exchange",!first.empty()&&first==sequence());
    return passed;
}
}

int main(int argc,char** argv) {
    std::string cmd=argc>1?argv[1]:"test";
    if(cmd=="move"&&argc==3) {
        Move move=findMoveByName(argv[2]);
        if(move==MoveCount) {std::cerr<<"Unknown move: "<<argv[2]<<"\n";return 1;}
        writeMove(std::cout,moves[move]);
        std::cout<<'\n';
        return 0;
    }
    if(cmd=="save-moves"&&argc<=3) {
        const char* path=argc==3?argv[2]:"assets/moves.json";
        std::ofstream out(path);
        out<<catalogue();
        out.close();
        if(!out) {std::cerr<<"Cannot write "<<path<<"\n";return 1;}
        return 0;
    }
    Rig rigs[2]{};
    if(!std::ifstream("assets/grappler.rig",std::ios::binary).read((char*)&rigs[0],sizeof(Rig))||
       !std::ifstream("assets/striker.rig",std::ios::binary).read((char*)&rigs[1],sizeof(Rig))) {
        std::cerr<<"Run from the checkout with both rigs present.\n";
        return 1;
    }
    if(cmd=="test"&&argc<=2) {
        std::ifstream file("assets/moves.json");
        std::ostringstream json;
        json<<file.rdbuf();
        if(json.str()!=catalogue()) {
            std::cerr<<"Move data is out of date. Run make move-data.\n";
            return 1;
        }
        return test(rigs)?0:1;
    }
    if(cmd=="history"&&argc==3) {
        if(history(argv[2],rigs)) return 0;
        std::cerr<<"Invalid or incompatible capture.\n";
        return 1;
    }
    std::cerr<<"Usage: combate-debug [test | save-moves [path] | move NAME | history FILE.cmb]\n";
    return 1;
}
