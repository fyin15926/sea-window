// No audio devices are opened and no sounds are played by this suite.
#include "MusicMode.h"
#include "Engine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct MusicInput { MusicMeter *meter; };
static int opens,closes,failOpen;
static MusicStatus device=INPUT_READY;
static MusicInput endpoint;
MusicInput *playbackOpen(void){
    assert(!endpoint.meter);
    ++opens;
    if(failOpen)return NULL;
    endpoint.meter=meterCreate();
    assert(endpoint.meter);
    return &endpoint;
}
void playbackClose(MusicInput *input){
    assert(input==&endpoint && input->meter);
    ++closes;meterDestroy(input->meter);input->meter=NULL;
}
MusicStatus playbackRead(MusicInput *input,double dt,MusicFrame *out){
    assert(input==&endpoint && input->meter);
    meterRead(input->meter,dt,out);
    return device;
}
static float peak(const float *values,int *index){
    int k=0;
    for(int i=0;i<MUSIC_BANDS;i++){
        assert(isfinite(values[i])&&values[i]>=0&&values[i]<=1);
        if(values[i]>values[k])k=i;
    }
    if(index)*index=k;
    return values[k];
}
static void tone(MusicMeter *meter,int rate,int block,int channel,float hz,float amplitude){
    float samples[2*8192];
    int n=rate/25;
    assert(n<=8192);
    for(int i=0;i<n;i++){
        float v=amplitude*sinf(6.283185307f*hz*((block*n+i)/(float)rate));
        samples[2*i]=channel==1?0:v;
        samples[2*i+1]=channel==0?0:channel==2?-v:v;
    }
    meterFeed(meter,samples,samples+1,2,n,rate);
}
static void checkTone(int rate,int channel,float hz,float amp){
    MusicMeter *m=meterCreate();assert(m);
    MusicFrame f={0};
    for(int i=0;i<24;i++){tone(m,rate,i,channel,hz,amp);meterRead(m,.04,&f);}
    for(int c=0;c<2;c++){
        int idx=0;
        float v=peak(f.level[c],&idx);
        if(c==channel||channel==2){
            assert(v>.35f && fabsf(meterFrequency(idx)/hz-1)<.07);
            if(hz<140)assert(f.bass>.35f&&f.mid<.08f&&f.high<.08f);
            if(hz>3500)assert(f.high>.35f&&f.mid<.08f&&f.bass<.08f);
        }else assert(v<.001f);
    }
    assert(f.beat<=1 && f.dynamics>.35f && f.dynamics<=1);
    meterRead(m,.04,&f);
    int c=channel==1?1:0;
    assert(peak(f.peak[c],NULL)>peak(f.level[c],NULL));
    for(int i=0;i<37;i++)meterRead(m,.04,&f);
    assert(!f.energy&&!f.hit&&!peak(f.peak[c],NULL));
    meterDestroy(m);
}
static void checkPulse(void){
    MusicMeter *m=meterCreate();assert(m);
    MusicFrame f={0};
    unsigned last=0;
    for(int i=0;i<150;i++){
        int pos=i%12;
        tone(m,48000,i,2,81,pos<3?.35f:0);
        meterRead(m,.04,&f);
        if(last!=f.beat){
            assert(pos<=2 && f.hit>.5f);last=f.beat;
        }
    }
    assert(f.beat==13);
    float bad[1024]={NAN,INFINITY,-INFINITY};
    for(int k=0;k<8;k++)meterFeed(m,bad,NULL,1,1024,44100);
    meterRead(m,.04,&f);
    assert(isfinite(f.energy) && f.energy<.01);
    // Fill a stalled consumer's queue: the whole stale backlog is discarded.
    for(int i=0;i<100;i++)tone(m,48000,i,2,64,.4f);
    meterRead(m,.04,&f);
    assert(!f.energy);
    for(int i=0;i<8;i++){
        tone(m,44100,i,0,1100,.001f);
        meterRead(m,.04,&f);
    }
    assert(f.mid>.2 && !peak(f.level[1],NULL));
    meterDestroy(m);
}
typedef struct {unsigned hash,letters,fins,stems;} Check;
static void letter(void *data,double x,double y,int ch,int size,uint32_t color){
    Check *c=data;
    assert(isfinite(x)&&isfinite(y)&&ch>0&&ch<128&&size>=0&&size<4);
    assert(color<=0xffffff);
    c->hash=c->hash*33u+ch+size*128u+color+(unsigned)(int)(x+y);
    ++c->letters;
    if(ch=='<'||ch=='>')++c->fins;
    if(ch=='('||ch==')'||ch=='|'||ch=='S')++c->stems;
}
static void stem(void *data,double x,double y,double tx,double ty,uint32_t color){
    letter(data,x+tx,y+ty,'|',1,color);
}
static Check render(void){
    Check c={0};
    const OceanPainter target={letter,stem};
    paintOcean(&target,&c);
    return c;
}
// Painting a brighter shoal must not spawn prey or replace the aquarium.
static int residents(void){
    Sighting list[MAX_SIGHTINGS];
    int n=sightings(list),total=0;
    for(int j=0;j<n;j++)total+=list[j].count;
    return total;
}
static void checkLivingReef(void){
    beginOcean(33,0);setOceanAspect(1072./180);advanceOcean(265);
    int visible=residents();
    sceneSetKelp(packRange(0,100,100,100));
    Check rest=render();
    MusicFrame silence={0},loud={.energy=.72f,.mid=.7f,.bass=.8f,.high=.5f};
    for(int j=0;j<2;j++)for(int k=0;k<MUSIC_BANDS;k++)
        loud.level[j][k]=loud.peak[j][k]=.94f;
    setOceanMusic(&silence,REEF_BEATS,.04);
    assert(rest.hash==render().hash);
    for(int j=0;j<20;j++)setOceanMusic(&loud,REEF_BEATS,.04);
    Check high=render();
    assert(high.fins==rest.fins && high.stems>rest.stems);
    assert(residents()==visible && high.hash==render().hash);
    for(int j=0;j<60;j++)setOceanMusic(&silence,REEF_BEATS,.04);
    assert(rest.hash==render().hash);
    sceneSetKelp(kelpDefaults());
    int drops=0;
    for(int i=0;i<2400;i++){
        MusicFrame f;
        meterPreview((i%375)*.04,&f);
        setOceanMusic(&f,(i/300)%MUSIC_STYLES,.04);
        if(i%183==0)drops+=!!feed(71);
        if(i%431==0)call_horse();
        advanceOcean(1);
        if(i%37==0){
            unsigned meals=growth();
            assert(render().letters>35 && growth()==meals);
        }
    }
    unsigned saved=growth();
    assert(drops>3 && (saved&0xffffff)>0);
    setOceanMusic(NULL,REEF_BEATS,0);assert(growth()==saved);
}
static void checkModes(void){
    beginOcean(909,134);setOceanAspect(6);advanceOcean(25);
    Check original=render();
    unsigned save=growth();
    for(int i=0;i<MUSIC_STYLES;i++){
        musicSelectStyle(i);
        musicSwitch(MUSIC_DEMO);
        assert(musicStatus()==MUSIC_DEMONSTRATING);
        unsigned last=0;
        for(int j=0;j<300;j++){
            musicTick(.04);
            Check c=render();assert(c.letters>42 && c.hash!=last);last=c.hash;
        }
        musicClick(31);
        musicTick(.06);
        assert(growth()==save && render().hash!=last);
        musicSuspend(1);last=render().hash;musicTick(4);
        assert(musicStatus()==MUSIC_PAUSED && render().hash==last);
        musicSuspend(0);musicTick(4);
        assert(musicMode()==MUSIC_OFF && render().hash==original.hash);
    }
    assert(opens==0&&closes==0);
    musicSwitch(MUSIC_LIVE);musicTick(.04);
    assert(musicStatus()==MUSIC_WAITING && opens==1);
    for(int j=0;j<6;j++){
        tone(endpoint.meter,48000,j,2,66,.5f);musicTick(.04);
    }
    assert(musicStatus()==MUSIC_PLAYING);
    musicSuspend(1);musicSuspend(1);assert(closes==1 && !endpoint.meter);
    musicSuspend(0);musicSuspend(0);assert(opens==2 && endpoint.meter);
    musicSwitch(MUSIC_OFF);
    assert(closes==2 && !endpoint.meter && render().hash==original.hash);
    for(int i=0;i<CRAB_LOOKS;i++){
        chooseCrab(i);musicSwitch(MUSIC_DEMO);
        for(int j=0;j<50;j++){
            setOceanAspect(j%3==0?1:j%3==1?5.96:17.4);
            musicSelectStyle(j%MUSIC_STYLES);musicTick(.04);assert(render().letters>15);
        }
        musicSwitch(MUSIC_OFF);assert(growth()==save);
    }
}
static void checkReconnect(void){
    unsigned saved=growth();
    musicSelectStyle(SEA_BALLET);
    int before=opens;
    failOpen=1;
    musicSwitch(MUSIC_LIVE);
    int gaps[]={1,2,4,8,16,30,30};
    for(int k=0;k<7;k++){
        assert(musicStatus()==INPUT_UNAVAILABLE && musicRetrySeconds()==gaps[k]);
        musicTick(gaps[k]-.04);
        assert(opens==before+k+1 && musicRetrySeconds()==1);
        if(k==6)failOpen=0;
        musicTick(.04);
        assert(opens==before+k+2);
    }
    // A pending permission prompt must not create a second audio input.
    device=INPUT_STARTING;
    before=opens;
    for(int i=0;i<80;i++)musicTick(.5);
    assert(opens==before && !musicRetrySeconds() && endpoint.meter);
    device=INPUT_READY;
    for(int i=0;i<160;i++)musicTick(.25);
    assert(musicStatus()==MUSIC_WAITING && opens==before);
    device=INPUT_UNAVAILABLE;musicTick(.04);
    assert(musicRetrySeconds()==1 && !endpoint.meter);
    musicTick(1);
    device=INPUT_READY;
    for(int j=0;j<6;j++){
        tone(endpoint.meter,48000,j,2,66,.5f);musicTick(.04);
    }
    assert(opens==before+1 && musicStatus()==MUSIC_PLAYING && musicStyle()==SEA_BALLET);
    // Briefly available devices do not reset the failure budget.
    device=INPUT_UNAVAILABLE;musicTick(.04);
    assert(musicRetrySeconds()==2);
    before=opens;
    musicSuspend(1);musicTick(120);
    assert(!musicRetrySeconds() && opens==before);
    musicSuspend(0);musicTick(.04);
    assert(opens==before+1 && musicRetrySeconds()==1);
    musicSwitch(MUSIC_OFF);musicTick(120);
    assert(!musicRetrySeconds() && opens==before+1 && !endpoint.meter);
    musicSwitch(MUSIC_LIVE);musicTick(.04);
    musicSwitch(MUSIC_DEMO);musicTick(3);
    assert(opens==before+2 && !musicRetrySeconds() && !endpoint.meter);
    device=INPUT_UNSUPPORTED;
    musicSwitch(MUSIC_LIVE);musicTick(.04);musicTick(120);
    assert(opens==before+3 && !endpoint.meter && !musicRetrySeconds());
    musicSwitch(MUSIC_OFF);device=INPUT_READY;
    assert(growth()==saved);
}
int main(void){
    checkTone(44100,2,63,.15);checkTone(48000,0,1000,.27);
    checkTone(48000,1,8120,.37);checkTone(96000,2,7200,.27);
    checkTone(192000,2,420,.002);
    checkPulse();
    puts("PASS music FFT bands, PCM rate changes, stereo separation, phase, quiet input, onsets, silence and backlog");
    assert(musicStyle()==KELP_ONLY);
    checkLivingReef();
    puts("PASS original plants, single fish silhouettes, silence, sightings, feeding and growth during music");
    checkModes();
    checkReconnect();
    puts("PASS automatic reconnect, cap, stable reset, silence, recovery, pending permission and cancellation");
    puts("PASS music modes, no device access during preview, auto-return, resize, 6 crabs, suspension, unchanged state on redraw");
    return 0;
}
