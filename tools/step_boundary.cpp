#include "Fight.hpp"
#include <cassert>

using namespace fl;
static Rig rigs[2];

static void tick(Fight &fight,int slot,int keys,int other=0) {
    fight.tick(slot?other:keys,slot?keys:other);
    for(auto &p:fight.player) assert(length(p.pos)<=ringRadius+.00001f);
}

static void commands() {
    for(int key:{Left,Right,Near,Far}) {
        for(int hold:{1,7,8}) for(int gap:{0,1,11,12}) {
            Footwork f;
            for(int i=0;i<hold;i++) f.read(key,100);
            for(int i=0;i<gap;i++) f.read(0,100);
            bool valid=hold<=7&&gap>=1&&gap<=11;
            for(int i=0;i<14;i++) {
                f.read(key,100);
                assert(f.burst==(valid&&i<10?10-i:0));
            }
        }
        Footwork f;
        for(int i=0;i<4;i++) {
            f.read(key,100);
            assert(f.burst==(i%2?10:0));
            f.read(0,100);
            assert(!f.burst);
        }
    }
    for(int cancel:{int(Guard),int(Duck),int(Jab),Left|Far,int(Right)}) {
        Footwork f;
        for(int keys:{int(Left),0,cancel,0,int(Left)}) f.read(keys,100);
        assert(!f.burst);
    }
    auto soft=stickCommand(.30f,0,0),hard=stickCommand(.80f,0,0);
    assert(!stickCommand(.259f,0,0)&&stickCommand(.26f,0,0));
    assert(!stickCommand(.189f,0,soft)&&stickCommand(.19f,0,soft));
    for(int delay:{0,2,3}) for(float x:{.794f,.796f}) {
        Footwork f;
        f.read(hard,100);
        f.read(0,100);
        for(int i=0;i<delay;i++) f.read(soft,100);
        f.read(stickCommand(x,0,soft),100);
        assert(bool(f.burst)==(delay<3&&x>.795f));
    }
}

static void travel(int slot,bool swap,int key,bool wall,int hold) {
    Fight fight;
    fight.reset(rigs,1.57f,swap);
    auto &p=fight.player[slot];
    if(wall) {
        for(int i=0;i<240;i++) tick(fight,slot,slot?Right:Left);
        assert(length(p.pos)>ringRadius-.01f);
        tick(fight,slot,0);
    }
    Vec start=p.pos;
    bool stopped=wall&&key==(slot?Right:Left);
    for(int i=0;i<14;i++) {
        tick(fight,slot,i==0||(i>=2&&i<2+hold)?key:0);
        if(stopped) assert(!p.footwork.burst&&p.balance==100&&!p.regen);
        else if(i==2) assert(p.footwork.burst==10&&p.balance==96);
        if(i==3&&hold==1&&!wall) assert(!p.footwork.burst&&length(p.velocity)>0);
    }
    printf("rig%d slot%d dir%d wall%d hold%d dx%.1f dz%.1f mm\n",p.id,slot,key,wall,hold,
           (p.pos.x-start.x)*1000,(p.pos.z-start.z)*1000);
}

static void edgeEscape(int slot,bool swap) {
    Fight fight;
    fight.reset(rigs,1.57f,swap);
    auto &p=fight.player[slot];
    int back=slot?Right:Left;
    for(int i=0;i<240;i++) tick(fight,slot,back);
    tick(fight,slot,0);
    p.balance=12;
    p.regen=18;
    for(int key:{back,0,back,0}) tick(fight,slot,key);
    assert(p.balance==12&&p.regen==14&&!p.footwork.window);
    Vec start=p.pos;
    tick(fight,slot,Near);
    tick(fight,slot,0);
    tick(fight,slot,Near);
    assert(p.balance==8&&p.regen==23&&p.footwork.burst==10);
    for(int i=0;i<9;i++) tick(fight,slot,Near);
    assert(length(p.pos-start)>.1f);
}

static void push(int slot,bool swap,Result expected) {
    Fight fight;
    fight.reset(rigs,expected==Miss?2.f:1.05f,swap);
    int back=slot?Right:Left;
    int guard=expected==Blocked?Guard:0;
    tick(fight,slot,(slot?Left:Right)|Kick,guard);
    int stop=0;
    if(expected==Hit) {
        Fight evade=fight;
        for(int i=1;i<15;i++) tick(evade,slot,0);
        tick(evade,slot,0,Near);
        tick(evade,slot,0);
        tick(evade,slot,0,Near);
        assert(evade.player[1-slot].footwork.burst==10);
        tick(evade,slot,0,Near);
        assert(evade.last.result==Hit&&evade.last.frame==17);
        printf("lateral burst hit frame%d damage%.2f\n",evade.last.frame,evade.last.damage);
    }
    for(int i=1;i<90;i++) {
        if(fight.freeze) {
            if(!stop) {
                Fight frozen=fight;
                int frame=frozen.frame;
                for(int k:{back,0,back}) tick(frozen,slot,k);
                assert(frozen.frame==frame&&!frozen.player[slot].footwork.held);
            }
            ++stop;
        } else if(fight.player[slot].remaining()==6||fight.player[slot].remaining()==5) {
            Fight buffer=fight;
            int remaining=fight.player[slot].remaining();
            tick(buffer,slot,Jab);
            for(int j=0;j<remaining;j++) tick(buffer,slot,0);
            assert(buffer.player[slot].move==(remaining==5?Lead:Idle));
        }
        auto &defender=fight.player[1-slot];
        if(!fight.freeze&&defender.remaining()==1) {
            Fight reply=fight;
            tick(reply,slot,0,0);
            assert(!reply.player[1-slot].remaining());
            for(int k:{int(Near),0,int(Near)}) tick(reply,slot,0,k);
            assert(reply.player[1-slot].footwork.burst==10);
            printf("defender free%d burst%d\n",fight.frame+1,reply.frame-1);
        }
        if(!fight.freeze&&fight.player[slot].remaining()==1) break;
        tick(fight,slot,0,guard);
    }
    printf("push rig%d slot%d expected%d result%d frame%d freeze%d recovery%d\n",
           fight.player[slot].id,slot,expected,fight.last.result,fight.last.frame,stop,fight.frame+1);
    assert(fight.last.result==expected&&fight.last.move==Push);
    for(int key:{back,int(Near),int(Far)}) for(int early:{0,1}) {
        Fight sample=fight;
        tick(sample,slot,early?key:0);
        assert(sample.player[slot].move==Idle);
        if(!early) tick(sample,slot,key);
        tick(sample,slot,0);
        tick(sample,slot,key);
        assert(sample.player[slot].footwork.burst==(early?0:10));
    }
}

int main() {
    for(int i:{0,1}) {
        auto file=fopen(i?"assets/striker.rig":"assets/grappler.rig","rb");
        if(!file||fread(&rigs[i],sizeof(Rig),1,file)!=1) return 1;
        fclose(file);
    }
    commands();
    for(int slot:{0,1}) for(bool swap:{false,true}) {
        edgeEscape(slot,swap);
        for(int key:{slot?int(Right):int(Left),int(Near),int(Far)}) {
            for(int hold:{1,10}) travel(slot,swap,key,false,hold);
            for(int hold:{1,10}) travel(slot,swap,key,true,hold);
        }
        for(auto outcome:{Hit,Blocked,Miss}) push(slot,swap,outcome);
    }
    Fight fight;
    fight.reset(rigs);
    auto &p=fight.player[0];
    p.balance=10.8f;
    for(float x:{.9f,0.f,.9f}) {
        tick(fight,0,stickCommand(x,0,p.input));
        printf("stick %.2f balance %.2f burst %d\n",x,p.balance,p.footwork.burst);
    }
    Fight firm=fight;
    tick(firm,0,stickCommand(.9f,0,p.input));
    assert(firm.player[0].footwork.burst==10);
    tick(fight,0,stickCommand(.30f,0,p.input));
    printf("stick 0.30 balance %.2f burst %d\n",p.balance,p.footwork.burst);
    assert(!p.footwork.burst&&p.balance>12);
    tick(fight,0,stickCommand(.9f,0,p.input));
    assert(p.footwork.burst==10);
}
