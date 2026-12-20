#include "ReadExchange.h"
#include <algorithm>
#include <cctype>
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
        {"kick",Round},{"round",Round},{"push",Push},{"knee",ShortKnee},{"trip",Trip},
        {"turn",Sasae},{"sweep",FootSweep},{"shoulder",ShoulderThrow}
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
