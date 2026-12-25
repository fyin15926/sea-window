#include "../Engine.h"
#include "Raster.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void checkFrame(int w,int h,int glass,int through,const char *output){
    size_t n=(size_t)w*h;
    uint32_t *a=malloc(n*4),*b=malloc(n*4);
    assert(a && b);
    setOceanAspect((double)w/h);
    renderFrame(a,w,h,glass,through);
    size_t water=0,color=0;
    for(size_t i=0;i<n;i++){
        unsigned alpha=a[i]>>24;
        for(int shift=0;shift<24;shift+=8)assert(((a[i]>>shift)&255)<=alpha);
        if(a[i]==(glass?(through?0u:0x03000000u):0xff000000u))water++;
        if(a[i]&0xffffff)color++;
    }
    assert(color>n/250 && water>n/2);
    if(!glass)assert(a[0]==0 && (a[n/2+w/2]>>24)==255);
    if(output){
        FILE *f=fopen(output,"wb");
        assert(f);
        size_t written=fwrite(a,4,n,f);
        assert(written==n);
        fclose(f);
    }
    renderFrame(b,w,h,glass,through);
    assert(!memcmp(a,b,n*4));
    advanceOcean(12);
    renderFrame(b,w,h,glass,through);
    assert(memcmp(a,b,n*4));
    free(b);
    free(a);
}

int main(int argc,char **argv){
    beginOcean(12345,0x03000004u);
    assert(growth()==0x03000004u);
    setOceanAspect(3);
    advanceOcean(1);
    checkFrame(720,240,0,0,argc>1?argv[1]:NULL);
    assert(feed(0)==1 && feed(0)==0);
    promptHabit();
    call_horse();
    checkFrame(128,128,1,0,NULL);
    checkFrame(2560,144,1,1,NULL);
    checkFrame(1024,341,0,0,NULL);
    uint32_t portraits[CRAB_LOOKS][PORTRAIT_W*PORTRAIT_H];
    for(int k=0;k<CRAB_LOOKS;k++){
        unsigned before=growth();
        chooseCrab(k);
        renderPortrait(portraits[k],k);
        assert(growth()==before && crabLook()==k);
        int colored=0;
        for(int j=0;j<PORTRAIT_W*PORTRAIT_H;j++)
            if(portraits[k][j]!=0xff060c17)colored++;
        assert(colored>50);
        for(int j=0;j<k;j++)assert(memcmp(portraits[k],portraits[j],sizeof(portraits[k])));
        promptHabit();
        checkFrame(432,144,1,1,NULL);
    }
    for(int i=0;i<200;i++){
        advanceOcean(1);
        assert(display_mood()>=0 && display_mood()<27);
        Sighting list[MAX_SIGHTINGS];
        int count=sightings(list);
        assert(count>=0 && count<=MAX_SIGHTINGS);
        for(int s=0;s<count;s++)
            assert(list[s].name && list[s].behavior && list[s].count>0 &&
                   list[s].guideID>=6 && list[s].guideID<=16);
    }
    unsigned g=growth();
    beginOcean(9876,g);
    assert(growth()==g);
    releaseMasks();
    puts("PASS: pixels, six distinct portraits, alpha, motion, resize, guide IDs, interaction, growth");
    return 0;
}
