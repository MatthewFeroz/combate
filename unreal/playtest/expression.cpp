#include "FighterExpression.h"
#include "ReadExchange.h"
#include <cassert>
#include <filesystem>

#ifdef NDEBUG
#error Playtest checks require assertions
#endif

using namespace fl;
using Sample=std::array<float,3>;

static Sample sample(const Fight& fight,int slot) {
    const Fighter& p=fight.player[slot];
    Sample result{blinkAt(fight.frame,p.id,slot),grappleEffort(fight,slot),landingFlinch(fight,slot)};
    for(float x:result) assert(x>=0&&x<=1);
    if(p.vitality<=0) assert(!result[1]&&!result[2]);
    if(fight.pin.owner>=0&&fight.pin.age>=Pin::entry) assert(!result[2]);
    return result;
}

static void controls(const Rig (&rigs)[2]) {
    for(int fighter:{0,1}) {
        int count[2]{};
        for(int t=1;t<=60*ticksPerSecond;t++) {
            for(int i:{0,1}) count[i]+=blinkAt(t,fighter,i)==1&&blinkAt(t-1,fighter,i)<1;
            assert(!blinkAt(t,fighter,0)||!blinkAt(t,fighter,1));
        }
        assert(count[0]&&count[1]);
        std::printf("Mirror %d, 60 s, %d and %d spontaneous blinks, no overlap.\n",fighter,count[0],count[1]);
    }
    for(int top:{0,1}) {
        Fight f;
        f.rigs=rigs;
        auto response=[&](int slot) {
            return expression(f,slot,0,[&](int)->const Fight& {return f;});
        };
        assert(!sample(f,top)[1]&&!sample(f,top)[2]);
        auto& p=f.player[1-top];
        auto neutral=response(1-top);
        assert(neutral.press==0&&neutral.brow==.18f&&neutral.eye[0].shut==0&&neutral.eye[1].shut==0);
        p.doll.active=true;
        p.doll.thrownBy=FootSweep;
        p.doll.landingImpulse=300;
        assert(!sample(f,1-top)[2]);
        p.doll.ground=.05f;
        float impact=sample(f,1-top)[2];
        auto landed=response(1-top);
        assert(landed.eye[0].shut>neutral.eye[0].shut&&landed.eye[1].shut>neutral.eye[1].shut&&landed.jaw>neutral.jaw);
        p.doll.brace=1;
        assert(impact>sample(f,1-top)[2]&&sample(f,1-top)[2]>0);
        p.doll.ground=.09f;
        p.doll.pinUsed=true;
        f.pin.owner=top;
        f.pin.age=Pin::entry;
        float loose=sample(f,top)[1];
        f.pin.pressure=1;
        assert(sample(f,top)[1]>loose&&sample(f,top)[1]>sample(f,1-top)[1]);
        auto loaded=response(top);
        assert(loaded.brow>neutral.brow&&loaded.press>neutral.press&&loaded.jaw<neutral.jaw);
        for(int lane:{1,-1}) {
            f.pin.bridge=lane;
            assert(sample(f,1-top)[1]>sample(f,top)[1]);
        }
        f.pin={};
        assert(!sample(f,1-top)[1]&&!sample(f,1-top)[2]);
        p.vitality=0;
        p.doll.pinUsed=false;
        sample(f,1-top);
        f.finishAge=15;
        auto stopped=response(1-top);
        assert(stopped.relax==1&&stopped.eye[0].shut==1&&stopped.eye[1].shut==1&&std::abs(stopped.jaw-.24f)<.0001f);
    }
}

int main(int argc,char** argv) {
    Rig rigs[2]{};
    assert(std::ifstream("assets/grappler.rig",std::ios::binary).read((char*)&rigs[0],sizeof(Rig)));
    assert(std::ifstream("assets/striker.rig",std::ios::binary).read((char*)&rigs[1],sizeof(Rig)));
    controls(rigs);
    int ticks=0,ties=0,pins=0,bridges=0,impacts=0;
    float jump=0,oldJump=0;
    std::string peak,oldPeak;
    for(int n=1;n<argc;n++) {
        Exchange take;
        std::vector<uint32_t> raw,after;
        if(!readExchange(argv[n],rigs,take,raw)) return 1;
        auto name=std::filesystem::path(argv[n]).filename().string();
        std::vector<std::array<Sample,2>> results;
        std::vector<std::array<float,2>> transitions;
        std::vector<std::array<FaceResponse,2>> curves;
        ticks+=take.length();
        for(int t=0;t<=take.length();t++) {
            auto& fight=take.recorded[t];
            auto& out=results.emplace_back();
            auto& value=transitions.emplace_back();
            auto& face=curves.emplace_back();
            ties+=fight.tie.owner>=0;
            pins+=fight.pin.owner>=0;
            bridges+=std::abs(fight.pin.bridge)>.9f;
            for(int i:{0,1}) {
                out[i]=sample(fight,i);
                value[i]=recordedTension(take.recorded,t,i);
                assert(value[i]>=0&&value[i]<=1);
                const auto& e=face[i]=recordedExpression(take.recorded,t,i);
                assert(e.tension==value[i]);
                for(const auto& eye:e.eye) for(float weight:{eye.shut,eye.wide,eye.tight,eye.cheek})
                    assert(weight>=0&&weight<=1);
                for(float weight:{e.relax,e.flinch,e.brow,e.nostrils,e.corner,e.press,e.jaw,e.lift,e.grit,e.snarl,e.stretch})
                    assert(weight>=0&&weight<=1);
                assert(std::isfinite(e.side));
                impacts+=out[i][2]>0;
                if(!t) continue;
                auto& prior=take.recorded[t-1];
                if(fight.frame==prior.frame) assert(out[i]==results[t-1][i]&&value[i]==transitions[t-1][i]);
                if(fight.tie.owner<0&&prior.tie.owner<0&&fight.pin.owner<0&&prior.pin.owner<0) continue;
                auto previous=[&](int tick) {
                    auto& p=take.recorded[tick].player[i];
                    return p.move==Idle?0:ramp(0,p.start(p.move),p.stateAge)*ramp(0,10,p.remaining());
                };
                float priorDelta=std::abs(previous(t)-previous(t-1));
                if(priorDelta>oldJump) {
                    oldJump=priorDelta;
                    oldPeak=name+" tick "+std::to_string(t)+" P"+std::to_string(i+1);
                }
                float delta=std::abs(value[i]-transitions[t-1][i]);
                if(delta>jump) {
                    jump=delta;
                    peak=name+" tick "+std::to_string(t)+" P"+std::to_string(i+1);
                }
            }
            if(name=="bots-3723-12-p2.cmb"&&(t==87||t==90||t==114||t==137||t==150||t==156||t==178||t==195||t==218))
                std::printf("%s tick %3d   pressure %.2f bridge %+.2f   P1/P2 tension %.3f %.3f   lip press %.3f %.3f   P1 landing %.3f jaw %.3f\n",
                            name.c_str(),t,fight.pin.pressure,fight.pin.bridge,value[0],value[1],face[0].press,face[1].press,out[0][2],face[0].jaw);
        }
        for(int t=take.length();t>=0;t--) for(int i:{1,0}) {
            assert(results[t][i]==sample(take.recorded[t],i));
            float tension=recordedTension(take.recorded,t,i);
            assert(transitions[t][i]==tension&&curves[t][i]==recordedExpression(take.recorded,t,i));
        }
        assert(ExchangeFormat::write(take,after)&&raw==after);
    }
    std::printf("%d captures, %d ticks, %d grip poses, %d pin poses, %d full bridge poses, %d impact responses.\n",
                argc-1,ticks,ties,pins,bridges,impacts);
    std::printf("Max change in grip or pin tension before %.4f at %s, after %.4f at %s.\n",oldJump,oldPeak.c_str(),jump,peak.c_str());
}
