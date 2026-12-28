// Exercise the continuous timeline without relying on native fonts or a GUI.
#include "ShoalClock.c"
#include <assert.h>
#include <stdio.h>

static unsigned char masks[3][LETTER_H*LETTER_W];
static void sequence(int kind,int hour){
    const unsigned char *pages[]={masks[0],masks[1],masks[2]};
    ShoalVisit visit={783u+hour,kind,kind==CLOCK_FUSILIER};
    ShoalClock *s=newClockSequence(1140,820,hour,0,visit,pages,3);
    assert(s && shoalDuration(s)>23 && shoalDuration(s)<25);
    double start=releaseAt;
    int pagesSeen=0;
    for(ShoalClock *p=s;p->next;p=p->next){
        assert(p->count==p->next->count);
        for(int i=0;i<s->count;i++){
            assert(p->fish[i].phase==p->next->fish[i].phase);
            assert(p->fish[i].tone==p->next->fish[i].tone);
            for(int j=0;j<=1;j++){
                double t=start+j*crossing;
                CrossingPose a=travel(s,i,t-.000001),b=travel(s,i,t+.000001);
                assert(hypot(b.p.x-a.p.x,b.p.y-a.p.y)<.001);
                assert(fabs(a.size-b.size)<.0001);
            }
            CrossingPose a=travel(s,i,start);
            for(int j=1;j<=105;j++){
                CrossingPose b=travel(s,i,start+j/30.);
                assert(b.size>0 && fabs(b.p.x)<550 && fabs(b.p.y)<205);
                assert(hypot(b.p.x-a.p.x,b.p.y-a.p.y)<24);
                a=b;
            }
        }
        start+=releaseAt+crossing-settleAt;
        pagesSeen++;
    }
    assert(pagesSeen==3);
    freeShoal(s);
}

int main(void){
    assert(shoalStep(5,2,0)<5.07 && shoalStep(5,-1,0)==5);
    for(int y=45;y<245;y++)for(int x=64;x<896;x++){
        int i=y*LETTER_W+x;
        if(x%200<24 || y%80<18)masks[0][i]=255;
        if(x>470 && x<488)masks[1][i]=255;
        if((x+y)%90<26)masks[2][i]=255;
    }
    sequence(CLOCK_FUSILIER,18);
    sequence(CLOCK_CHROMIS,11);
    sequence(CLOCK_FLYING,0);
    puts("PASS continuous fish identities, sparse and dense lines, turns and delayed frames");
}
