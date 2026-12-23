#pragma once

// All times use monotonic milliseconds. Animation and travel stop when hidden,
// but focus sessions and temporary powers expire on the real clock.
using Time = unsigned long long;
enum class Pose { Run, Idle, Charge, Pushup, Holding, Firing };
// The clip order matches art/model/export.py. Phase is normalized per clip.
enum Clip { Run, Sprint, Brace, Burst, Release, Stretch, Pushup,
            Look, Salute, Box, Meditate, Gather, Fire, Recover, ClipCount };
struct Frame {
    Clip clip;
    float phase, yaw;
    int form;
    Time clock;
    float flash;
    int shake;
};

enum class Gesture { None, Tap, Cancel, Blast };

struct Runner {
    static constexpr Time TapMs=350, HoldMs=3000, FireMs=1780, RecoveryMs=850;
    bool holding=false, firing=false, idleEnabled=true;
    Time pressed=0, fired=0, idleStart=0;
    Clip idleClip=Stretch;
    unsigned seed=1, remaining=0;
    float gaze=.5f;
    unsigned randomValue(){
        seed=seed*1664525u+1013904223u;
        return seed>>8;
    }
    void startIdle(Clip clip){
        pushEnd=0;
        messageEnd=0;
        gaze=.5f;
        idleClip=clip;
        idleStart=active;
        idleEnd=active+(clip==Look?2300:clip==Box?3270:clip==Meditate?4100:1600);
        nextIdle=idleEnd+14000+randomValue()%12001;
        if(quotes){
            messageEnd=active+2200;
            quote=(quote+1)%4;
        }
    }
    // Shuffle a set of four so all four play before the cycle starts again.
    void randomIdle(){
        constexpr Clip choices[]={Look,Box,Meditate,Stretch};
        if(!remaining)remaining=15;
        unsigned pick=randomValue()%4;
        while(!(remaining&(1u<<pick)) || (remaining==15 && choices[pick]==idleClip))
            pick=(pick+1)%4;
        remaining&=~(1u<<pick);
        startIdle(choices[pick]);
    }
    bool press(Time now){
        if(holding || firing)return false;
        pressed=now;
        holding=true;
        return true;
    }
    Gesture release(Time now){
        if(!holding)return Gesture::None;
        holding=false;
        Time age=now-pressed;
        if(age<TapMs){
            energize(now);
            return Gesture::Tap;
        }
        if(age<HoldMs)return Gesture::Cancel;
        fired=now;
        firing=true;
        pushEnd=idleEnd=messageEnd=0;
        nextIdle=active+19000;
        return Gesture::Blast;
    }
    void cancelGesture(){holding=firing=false;}

    Time powerEnd=0, chargeStart=0, focusEnd=0, active=0, pushEnd=0;
    Time nextIdle=9000, idleEnd=0, nextBreak=2700000, messageEnd=0;
    int level=0, quote=0;
    double phase=0;
    bool quotes=false, reminders=false;

    int power(Time now) const {
        return now<powerEnd ? level : now<focusEnd ? 1 : 0;
    }
    void energize(Time now) {
        cancelGesture();
        level=power(now)%3+1;
        chargeStart=now;
        powerEnd=now+6000;
        pushEnd=idleEnd=0;
        messageEnd=quotes?active+2100:0;
        quote=(quote+1)%4;
    }
    void focus(Time now) {
        if(now<focusEnd) {
            focusEnd=0;
        } else {
            energize(now);
            level=1;
            focusEnd=now+25*60000;
        }
        powerEnd=0;
    }
    void workout() {
        cancelGesture();
        pushEnd=active+8000;
        nextBreak=active+2700000;
        messageEnd=pushEnd;
        idleEnd=0;
    }
    Pose pose(Time now) const {
        if(holding)return Pose::Holding;
        if(firing)return Pose::Firing;
        if(active<pushEnd) return Pose::Pushup;
        if(active<idleEnd) return Pose::Idle;
        if(power(now) && now-chargeStart<1150) return Pose::Charge;
        return Pose::Run;
    }
    double tick(Time now, Time elapsed) {
        if(firing && now-fired>=FireMs+RecoveryMs)firing=false;
        if(holding || firing)return 0;
        active+=elapsed;
        if(reminders && active>=nextBreak && !power(now)) workout();
        if(idleEnabled && active>=nextIdle && !power(now) && active>=pushEnd)randomIdle();
        if(pose(now)!=Pose::Run) return 0;
        double cycles=double(elapsed)/(power(now)?389:557);
        phase+=cycles;
        phase-=int(phase);
        return cycles*114; // DIP per stride at default size
    }
    Frame frame(Time now) const {
        int mode=power(now);
        switch(pose(now)){
            case Pose::Holding:{
                Time age=now-pressed;
                float u=age>=HoldMs?1.f:float(age)/HoldMs;
                return {Gather,u,.16f+.75f*(1-u)*(1-u),0,now,0,0};
            }
            case Pose::Firing:{
                Time age=now-fired;
                if(age>=FireMs){
                    float u=float(age-FireMs)/RecoveryMs;
                    return {Recover,u,1.09f-.54f*u,0,now,0,0};
                }
                float u=float(age)/FireMs;
                float turn=age<240?float(age)/240:1.f;
                return {Fire,u,.16f+.93f*turn,0,now,0,0};
            }
            case Pose::Pushup:
                return {Pushup, float((8000-(pushEnd-active))%1000)/1000, 1.37f,0,active,0,0};
            case Pose::Idle:{
                Time elapsed=active-idleStart;
                float u=float(elapsed)/float(idleEnd-idleStart);
                if(idleClip==Look){
                    if(elapsed<850)return {Look,gaze,0,0,active,0,0};
                    return {Salute,float(elapsed-850)/1450,.075f,0,active,0,0};
                }
                float yaw=idleClip==Box?1.1f:idleClip==Meditate?.24f-.45f*u:.27f;
                return {idleClip,u,yaw,0,active,0,0};
            }
            case Pose::Charge: {
                Time age=now-chargeStart;
                if(age<350){
                    float u=float(age)/350;
                    return {Brace,u,1.03f*(1-u)*(1-u),0,active,0,age/45%2?1:-1};
                }
                if(age<900){
                    float u=float(age-350)/550;
                    return {Burst,u,.1f*u,mode,active,u<.45f?1-u/.45f:0,age<570?(age/40%2?2:-2):0};
                }
                float u=float(age-900)/250;
                return {Release,u,.1f+.93f*u*u,mode,active,0,0};
            }
            default:
                return {mode?Sprint:Run,float(phase),1.03f,mode,active,0,0};
        }
    }
};

struct Travel {
    int screen=0, direction=1;
    double center=0;
    void move(double distance, int width, int margin, int count) {
        if(distance==0)return;
        if(width<=2*margin) {center=width/2;return;}
        center+=direction*distance;
        if(center>=width-margin && direction>0) {
            if(screen+1<count) {++screen;center=margin;}
            else {direction=-1;center=width-margin;}
        } else if(center<=margin && direction<0) {
            if(screen>0) {--screen;center=-1;} // enter at next work area's right edge
            else {direction=1;center=margin;}
        }
    }
};
