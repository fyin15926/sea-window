// Exercise the production simulation without starting the menu bar app.
#include "Engine.c"
#include <stdio.h>
#ifndef __APPLE__
#include "windows/Raster.h"
#endif

static void quiet(void){
    beginOcean(361,0);
    setOceanAspect(3);
    for(int i=0;i<N;i++)swim[i].live=0;
    pony.rest=100;
    crab.x=crab.home=Q(310);
    crab.dx=0;
}
static void stars(void){
    for(int side=-1;side<=1;side+=2){
        quiet();
        assert(feed(side<0?1:600) && !feed(0));
        assert((goal.x-crab.x)*side>0);
        for(int k=0;k<80;k++){inhabit();food();}
        assert(crab.meals==1 && growth()==1 && crab.mode!=BECKON);
    }
    quiet();
    assert(feed(600));
    inhabit();
    arrive(LOW,1,goal.x/256-15,90,3,1,256,0);
    goal.y=Q(87);
    food();
    assert(crab.mode==ROBBED && eating==LOW && crab.meals==0);
    retire(LOW);
    for(int k=0;k<40;k++){inhabit();food();}
    assert(crab.mode!=ROBBED && growth()==0);
}
static void shell(void){
    quiet();
    crab.x=Q(firstPool()+72);
    idleActivity();
    assert(crab.mode==PROBE && crab.arm==-1);
    for(int i=0;i<TAP;i++)inhabit();
    assert(ab(clawAt(-1).x-Q(firstPool()+17))<Q(1));
    assert(shellOpen(firstPool(),oceanSeed)==256);
    for(int i=0;i<7;i++)inhabit();
    assert(shellOpen(firstPool(),oceanSeed)==0 && crab.dx>0);
    setOceanAspect(1);
    assert(crab.mode!=PROBE && !firstPool());
}
static void instinct(void){
    quiet();
    crab.scoops=3;explore(DIG,1);
    crab.age=9;
    assert(clawAt(1).y>crab.y && clawAt(-1).y<crab.y);
    crab.age+=21;
    assert(clawAt(-1).y>crab.y && clawAt(1).y<crab.y);
    assert(request_ambush() && crab.mode==NAP);
    state(ROAM);crab.clean=1;crab.mealAge=36;
    idleActivity();assert(crab.mode==GROOM);
    arrive(BIG,1,312,120,0,1,300,0);
    inhabit();assert(crab.mode==HIDE);
    for(int k=0;k<52;k++)inhabit();
    assert(crab.duck && crab.mode==HIDE);
    retire(BIG);
    int peeked=0;
    for(int k=0;k<36;k++){inhabit();peeked|=crab.peek!=0;}
    assert(peeked && crab.mode!=HIDE && !crab.duck && growth()==0);
}
static void looksAndEyes(void){
    quiet();
    chooseCrab(-1);assert(crabLook()==RED_CLAW);
    chooseCrab(CRAB_LOOKS);assert(crabLook()==RED_CLAW);
    arrive(LOW,1,264,155,FUSILIER,1,300,0);
    arrive(LOW+1,1,357,154,FUSILIER,2,300,0);
    for(int i=0;i<25;i++)watchReef();
    assert(crab.gaze[0]<0 && crab.gaze[1]>0);
    state(AIM);crab.target=LOW;crab.id=fish[LOW].pass;
    for(int i=0;i<36;i++)watchReef();
    assert(crab.gaze[0]<0 && crab.gaze[1]<0);
    state(NAP);
    for(int i=0;i<10;i++)watchReef();
    assert(!crab.extension[0] && !crab.extension[1]);
    crab.peek=-1;
    for(int i=0;i<10;i++)watchReef();
    assert(crab.extension[0]>190 && !crab.extension[1]);
    state(GROOM);crab.arm=1;crab.age=12;
    for(int i=0;i<10;i++)watchReef();
    assert(crab.extension[0]==256 && crab.extension[1]<60);
    state(HIDE);crab.peek=0;
    for(int i=0;i<10;i++)watchReef();
    assert(!crab.extension[0] && !crab.extension[1]);
    state(ROAM);spring(LOW,-1,1);
    Resident before=crab;
    U rng=stream;
#ifdef __APPLE__
    CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
    CGContextRef c=CGBitmapContextCreate(NULL,220,116,8,880,space,kCGImageAlphaPremultipliedLast);
    assert(c);
#else
    uint32_t pixels[PORTRAIT_W*PORTRAIT_H];
#endif
    for(int k=0;k<CRAB_LOOKS;k++){
        chooseCrab(k);
#ifdef __APPLE__
        drawCrabPortrait(c,CGRectMake(0,0,220,116),(k+1)%CRAB_LOOKS);
#else
        renderPortrait(pixels,(k+1)%CRAB_LOOKS);
#endif
        assert(crabLook()==k && stream==rng && memcmp(&before,&crab,sizeof(crab))==0);
    }
#ifdef __APPLE__
    CGContextRelease(c);CGColorSpaceRelease(space);
#endif
    chooseCrab(RED_CLAW);
}
static void habitats(void){
    for(int k=0;k<CRAB_LOOKS;k++){
        chooseCrab(k);quiet();resetHabits();
        arrive(LOW,1,275,155,FUSILIER,1,300,0);
        assert((getTarget()==LOW)==!!huntsFish());
        assert(!!request_ambush()==!!huntsFish());
        state(ROAM);
        if(!huntsFish())assert(promptHabit());
        if(k==FIDDLER)assert(life.routine==SIGNAL && life.side==1);
        arrive(BIG,1,312,120,GROUPER,1,300,0);
        inhabit();
        assert(!life.routine && crab.mode==HIDE);
        if(burrower())assert(crab.refuge==life.burrow);
        if(k==BOXER)assert(display_mood()==25 && clawAt(1).y<crab.y-Q(10));
        unsigned mask=0;int caught=0,peak=0;
        for(int n=0;n<3;n++){
            beginOcean(32+n,0);setOceanAspect(1+n*2);
            for(int i=0;i<8000;i++){
                tick();
                assert(display_mood()>=0 && display_mood()<=26);
                assert(crab.x>=Q(47) && crab.x<=Q(span-48));
                if(life.routine)mask|=1u<<life.routine;
                if(crab.mode==CARRY)caught++;
                if(!huntsFish())assert(crab.mode!=AIM && crab.mode!=SNAP && crab.mode!=CARRY);
                if(life.routine==PADDLE)peak=max(peak,193-crab.y/256);
                if(life.routine==SIFT)assert(life.side==-1);
            }
            assert(crab.meals>0);
            printf("%d width %d meals %d activities %u carryingTicks %d\n",k,1+n*2,crab.meals,mask,caught);
        }
        unsigned expected[]={1<<LEAF,(1<<SIFT)|(1<<SIGNAL),1<<PADDLE,1<<DASH,1<<SWEEP,1<<CRUSH};
        assert(mask==expected[k]);
        if(k==SWIMMER)assert(peak>=15);
        if(huntsFish())assert(caught);
    }
}
int main(void){
    looksAndEyes();
    habitats();chooseCrab(CLASSIC);stars();shell();instinct();
    int seen[ROBBED+1]={0};
    for(int width=1;width<=6;width++){
        beginOcean(282+width,0);
        setOceanAspect(width);
        for(int i=0;i<9000;i++){
            if(i%391==0)feed(0);
            int old=crab.meals;
            tick();
            assert(crab.meals>=old && crab.meals<=old+1);
            assert(crab.x>=Q(47) && crab.x<=Q(span-48));
            assert(crab.arm==1 || crab.arm==-1);
            assert(display_mood()>=0 && display_mood()<=26);
            seen[crab.mode]++;
        }
    }
    for(int i=0;i<COUNT(seen);i++)assert(seen[i]);
    puts("PASS star catch, theft, oyster, foraging, grooming, predator, resize and 54000 mixed ticks");
}
