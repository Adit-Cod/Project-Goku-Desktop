#include "../src/runner.h"
#include <cassert>
#include <cstdio>

int main(){
    Runner r;
    assert(r.power(0)==0 && r.pose(0)==Pose::Run);
    double regular=r.tick(30,30);
    r.energize(100);
    assert(r.frame(200).clip==Brace && r.frame(200).form==0);
    assert(r.tick(450,30)==0 && r.frame(450).clip==Burst && r.frame(450).form==1);
    assert(r.frame(1000).clip==Release);
    assert(r.tick(1250,30)>regular && r.frame(1250).clip==Sprint);
    assert(r.power(6099)==1 && !r.power(6100));
    for(int i=0;i<4;++i){
        r.energize(7000+50*i);
        assert(r.power(7000+50*i)==i%3+1);
    }
    r.focus(15000);
    assert(r.focusEnd==1515000);
    r.energize(16000);
    assert(r.power(16000)==2 && r.power(22000)==1);
    assert(!r.power(1515000));
    r.focus(1600000); r.focus(1601000);
    assert(!r.power(1601000));
    Runner breaks;
    breaks.reminders=true;
    breaks.tick(2699999,2699999);
    assert(breaks.pose(2699999)==Pose::Idle);
    breaks.tick(2700000,1);
    assert(breaks.frame(2700000).clip==Pushup);
    breaks.tick(2708000,8000);
    assert(breaks.pose(2708000)==Pose::Run);
    breaks.quotes=true;
    breaks.workout();
    breaks.energize(2708010);
    assert(breaks.pose(2708010)==Pose::Charge && breaks.messageEnd>breaks.active);
    Runner idle;
    for(int cycle=0;cycle<10;cycle++){
        unsigned seen=0;
        for(int i=0;i<4;i++){
            auto previous=idle.idleClip;
            idle.tick(idle.nextIdle,idle.nextIdle-idle.active);
            assert(idle.pose(idle.active)==Pose::Idle && idle.idleClip!=previous);
            seen|=1u<<idle.idleClip;
            if(idle.idleClip==Look){
                assert(idle.frame(idle.active).clip==Look);
                idle.tick(idle.active+850,850);
                assert(idle.frame(idle.active).clip==Salute);
            }
            idle.tick(idle.idleEnd,idle.idleEnd-idle.active);
            assert(idle.pose(idle.active)==Pose::Run);
        }
        assert(seen==((1u<<Look)|(1u<<Box)|(1u<<Meditate)|(1u<<Stretch)));
    }
    idle.idleEnabled=false;
    idle.tick(idle.nextIdle,30000);
    assert(idle.pose(idle.active)==Pose::Run);
    idle.startIdle(Meditate);
    assert(idle.frame(idle.active).clip==Meditate);

    Runner hold;
    assert(hold.press(0) && !hold.press(20));
    assert(hold.release(349)==Gesture::Tap && hold.power(350)==1);
    assert(hold.press(7000) && hold.release(7350)==Gesture::Cancel);
    assert(hold.press(7400) && hold.release(10399)==Gesture::Cancel);
    hold.focus(10400);
    assert(hold.press(12000));
    assert(hold.tick(14999,2999)==0 && hold.active==0);
    assert(hold.frame(14999).clip==Gather && hold.frame(14999).phase<1);
    assert(hold.frame(15000).phase==1 && hold.release(15000)==Gesture::Blast);
    assert(!hold.press(15001) && hold.frame(15001).clip==Fire);
    assert(hold.tick(16780,1780)==0 && hold.frame(16780).clip==Recover);
    assert(hold.tick(17630,850)>0 && hold.frame(17630).clip==Sprint);
    assert(hold.press(19000) && hold.frame(30000).phase==1);
    hold.cancelGesture();
    assert(hold.release(30001)==Gesture::None && !hold.firing);
    Travel t;
    t.move(1200,1000,50,2);
    assert(t.screen==1 && t.center==50 && t.direction==1);
    t.move(1400,1300,50,2);
    assert(t.screen==1 && t.center==1250 && t.direction==-1);
    t.move(1400,1300,50,2);
    assert(t.screen==0 && t.center==-1);
    t.center=950;
    t.move(940,1000,50,2);
    assert(t.screen==0 && t.center==50 && t.direction==1);
    puts("PASS: animation, boost expiry, escalation, focus, breaks, idles, hold, blast, recovery and travel");
}
