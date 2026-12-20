#include "Fight.hpp"
#include <fstream>
#include <vector>

using namespace fl;
static_assert(ticksPerSecond==60);

struct Drill {
    const char* name;
    float gap;
    Result result;
};

static void step(Fight& fight,int slot,int keys,int reply) {
    fight.tick(slot?reply:keys,slot?keys:reply);
}

static bool probe(const Rig* rigs,int actor,int other,int slot,Drill drill,bool back) {
    const int away=facingKeys(Left,!slot), forward=facingKeys(Right,!slot);
    auto reply=[&](int t) {return drill.result==Blocked?int(Guard):drill.result==Counter&&t==1?int(Jab):0;};
    Fight base;
    base.reset(rigs,drill.gap,slot?std::array{other,actor}:std::array{actor,other});
    std::vector<Fight> before;
    before.reserve(80);
    int event=0,stop=0,ready=0;
    for(int t=1;t<80;++t) {
        const auto& f=base.player[slot];
        before.push_back(base);
        if(t>1&&!base.freeze&&f.move==Idle&&!f.stun&&!f.guardStun) {
            ready=t;
            break;
        }
        int serial=base.serial;
        step(base,slot,t==1?away|Jab:back?away:0,reply(t));
        if(t==1&&f.move!=Hook) return false;
        if(base.serial!=serial) {
            const auto& e=base.last;
            if(e.result!=drill.result||e.attacker!=(drill.result==Counter?1-slot:slot)||
               e.move!=(drill.result==Counter?Lead:Hook)) {
                std::fprintf(stderr,"%s %d vs %d P%d tick %d unexpected result %d move %d\n",
                             drill.name,actor,other,slot+1,t,e.result,e.move);
                return false;
            }
            event=t;
            stop=base.freeze;
        }
    }
    if(!event||ready<10) return false;
    Fight control=base;
    step(control,slot,0,reply(ready));
    bool ok=true;
    for(int key:{int(Jab),int(Cross),int(Guard),forward,away}) {
        if(back&&(key==forward||key==away)) continue;
        bool attack=key&attacks;
        const char* button=key==Jab?"jab":key==Cross?"cross":key==Guard?"guard":key==forward?"forward":"back";
        for(int press:{event,event+1,ready-6,ready-5,ready-1,ready,attack?3:2}) {
            bool hold=press<=3;
            Fight trial=before.at(press-1);
            auto& f=trial.player[slot];
            int age=f.stateAge,stun=f.stun,frozen=trial.freeze,remaining=f.remaining();
            int first=0,buffer=0,expired=0,active=0,ageAtStart=-1,prep=0;
            const char* actual=nullptr;
            const char* pending="none";
            for(int t=press;t<=ready+1;++t) {
                int keys=(back?away:0)|((hold||t==press)?key:0);
                int prior=f.buffer;
                bool live=!trial.freeze;
                step(trial,slot,keys,reply(t));
                if(t==press) {
                    buffer=f.buffer;
                    if(buffer) pending=moves[f.pending].name;
                }
                if(key==Guard&&f.block>0&&!prep) prep=t;
                if(attack&&f.move!=Idle&&f.stateAge==1&&live) actual=moves[f.move].name;
                if(key==Guard&&f.guarding) actual="guard";
                if((key&directions)&&f.footwork.held&&f.footwork.direction==key) actual=button;
                if(actual) {
                    first=t;
                    ageAtStart=active;
                    break;
                }
                if(prior&&!f.buffer) expired=t;
                active+=live;
            }
            Move expected=key==Cross?Drive:back?Hook:Lead;
            bool accepted=(hold&&!attack)||press>=ready-(attack?5:0);
            bool badBuffer=attack&&!accepted&&(
                buffer!=(frozen?6:5)||expired!=press+frozen+5+(press==event?stop:0));
            float travel=0;
            if(first&&(key&directions))
                travel=1000*dot(f.pos-control.player[slot].pos,movementInput(key,base.axis));
            if(first!=(accepted?ready:0)||(first&&attack&&f.move!=expected)||badBuffer||(first&&(key&directions)&&travel<=0)) {
                std::fprintf(stderr,"%s %d vs %d P%d back=%d %s press %d start %d buffer %d expired %d\n",
                    drill.name,actor,other,slot+1,back,button,press,first,buffer,expired);
                ok=false;
            }
            std::printf("%s,%s,%d,%s,%.2f,%d,%d,%d,%s,%s,%s,%d,%d,%d,%d,%d,%s,%d,%d,%d,%s,%d,%d,%.4f\n",
                athletes[actor].name,athletes[other].name,slot+1,drill.name,drill.gap,event,stop,ready,
                back?"held_back":"neutral",button,hold?"hold":"tap",press,age,stun,remaining,frozen,
                pending,buffer,expired,prep,actual?actual:"none",first,ageAtStart,travel);
        }
    }
    return ok;
}

int main() {
    Rig rigs[2];
    for(int i:{0,1}) {
        std::ifstream file(i?"assets/striker.rig":"assets/grappler.rig",std::ios::binary);
        if(!file.read(reinterpret_cast<char*>(&rigs[i]),sizeof(Rig))||file.peek()!=EOF) return 2;
    }
    constexpr Drill drills[]={{"hit",.86f,Hit},{"block",.72f,Blocked},{"miss",1.22f,Miss},{"interrupt",.86f,Counter}};
    std::puts("actor,opponent,slot,case,gap_m,event,hitstop,ready,direction,button,mode,press,move_age,stun,remaining,freeze_before,pending,buffer_after,expired,guard_prep,actual,start,active_age_at_start,walk_delta_mm");
    int failures=0;
    for(int a:{0,1}) for(int b:{0,1}) for(int slot:{0,1}) for(auto drill:drills) for(bool back:{false,true})
        if(!probe(rigs,a,b,slot,drill,back)) ++failures;
    std::fprintf(stderr,"%d failed setups out of 64\n",failures);
    return failures||std::ferror(stdout);
}
