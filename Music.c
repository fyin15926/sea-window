#include "Music.h"
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum { FFT=4096, HALF=FFT/2, BLOCK=512, QUEUE=64 };
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Audio producer needs lock-free indices");
typedef struct { float l,r; } Pair;
typedef struct { unsigned rate,n; Pair samples[BLOCK]; } Packet;
typedef struct {
    unsigned oldest,newest;
    float center,width,weight;
} Range;
typedef struct {
    unsigned rate,decimate,count,cursor;
    Pair pending,history[FFT];
    Range bands[MUSIC_BANDS];
    float top,previous[MUSIC_BANDS],floor,delay,quiet,reference;
    float hold[2][MUSIC_BANDS];
    MusicFrame frame;
} MeterState;
struct MusicMeter {
    atomic_uint head,tail;
    Packet fifo[QUEUE];
    float hann[FFT],cosine[HALF],sine[HALF];
    int reverse[FFT];
    Pair spectrum[FFT];
    MeterState state;
};
static float limit(float x){return fminf(1,fmaxf(0,x));}
static float sample(float x){return isfinite(x)?fminf(2,fmaxf(-2,x)):0;}
float meterFrequency(int i){return 38*powf(16000.f/38,i/(MUSIC_BANDS-1.f));}

MusicMeter *meterCreate(void){
    MusicMeter *m=calloc(1,sizeof(*m));
    if(!m)return NULL;
    atomic_init(&m->head,0);atomic_init(&m->tail,0);
    for(int i=0;i<FFT;i++){
        double a=6.283185307179586*i/FFT;
        m->hann[i]=.5-.5*cos(a);
        if(i<HALF){m->cosine[i]=cos(a);m->sine[i]=-sin(a);}
        m->reverse[i]=(m->reverse[i/2]>>1)|((i&1)*HALF);
    }
    return m;
}
void meterDestroy(MusicMeter *m){
    if(!m)return;
    // Only after the input has detached. Leave no audio in the freed buffers.
    volatile unsigned char *p=(volatile unsigned char *)m;
    for(size_t i=0;i<sizeof(*m);++i)p[i]=0;
    free(m);
}
void meterFeed(MusicMeter *m,const float *l,const float *r,int stride,unsigned frames,unsigned rate){
    if(!m||!l||stride<1||rate<8000||rate>768000)return;
    if(!r)r=l;
    unsigned head=atomic_load_explicit(&m->head,memory_order_relaxed);
    for(unsigned offset=0;offset<frames;){
        if(head-atomic_load_explicit(&m->tail,memory_order_acquire)>=QUEUE)return;
        Packet *p=&m->fifo[head%QUEUE];
        unsigned n=frames-offset;
        if(n>BLOCK)n=BLOCK;
        p->n=n;p->rate=rate;
        for(unsigned i=0;i<n;++i){
            size_t k=(size_t)(offset+i)*stride;
            p->samples[i]=(Pair){sample(l[k]),sample(r[k])};
        }
        atomic_store_explicit(&m->head,++head,memory_order_release);
        offset+=n;
    }
}
static void configure(MeterState *s,unsigned rate){
    unsigned beats=s->frame.beat;
    memset(s,0,sizeof(*s));
    s->rate=rate;s->frame.beat=beats;s->top=-42;s->reference=-54;
    s->decimate=(rate+24000)/48000;
    if(!s->decimate)s->decimate=1;
    float bin=(float)rate/(s->decimate*FFT);
    for(int i=0;i<MUSIC_BANDS;i++){
        float hz=meterFrequency(i),c=hz/bin;
        // Broad, overlapping skirts bridge sparse bins at the low end.
        float w=fmaxf(1.65f,c*.080f);
        float gain=powf(hz/220.f,.22f)/powf(fmaxf(w,1.65f),.10f);
        s->bands[i]=(Range){(unsigned)fmaxf(1,ceilf(c-w)),(unsigned)fminf(HALF-1,floorf(c+w)),
                            c,w,gain*gain};
    }
}
static void ingest(MeterState *s,const Packet *p){
    if(s->rate!=p->rate)configure(s,p->rate);
    for(unsigned i=0;i<p->n;i++){
        s->pending.l+=p->samples[i].l;s->pending.r+=p->samples[i].r;
        if(++s->count==s->decimate){
            s->history[s->cursor++]=(Pair){s->pending.l/s->count,s->pending.r/s->count};
            s->cursor%=FFT;s->count=0;s->pending=(Pair){0};
        }
    }
}
// Pack left and right in the real/imaginary components of one FFT. Recover
// each power spectrum before mixing so opposite phases never cancel out.
static void analyze(MusicMeter *m,float db[2][MUSIC_BANDS]){
    MeterState *s=&m->state;
    Pair *a=m->spectrum;
    for(int i=0;i<FFT;i++){
        Pair v=s->history[(s->cursor+i)%FFT];
        a[m->reverse[i]]=(Pair){v.l*m->hann[i],v.r*m->hann[i]};
    }
    for(int size=2;size<=FFT;size*=2){
        for(int j=0;j<size/2;j++){
            int ix=j*(FFT/size);
            float c=m->cosine[ix],b=m->sine[ix];
            for(int i=j;i<FFT;i+=size){
                Pair u=a[i],v=a[i+size/2];
                float x=c*v.l-b*v.r,y=b*v.l+c*v.r;
                a[i]=(Pair){u.l+x,u.r+y};a[i+size/2]=(Pair){u.l-x,u.r-y};
            }
        }
    }
    for(int k=1;k<HALF;k++){
        Pair u=a[k],v=a[FFT-k];
        float lr=u.l+v.l,li=u.r-v.r,rr=u.r+v.r,ri=v.l-u.l;
        a[k]=(Pair){lr*lr+li*li,rr*rr+ri*ri};
    }
    for(int i=0;i<MUSIC_BANDS;i++){
        Range b=s->bands[i];
        float l=0,r=0;
        for(unsigned k=b.oldest;k<=b.newest;k++){
            float w=1-fabsf(k-b.center)/b.width;
            l+=a[k].l*w;r+=a[k].r*w;
        }
        float scale=b.weight*(4.f/(FFT*FFT));
        db[0][i]=10*log10f(fmaxf(1e-14f,l*scale));
        db[1][i]=10*log10f(fmaxf(1e-14f,r*scale));
    }
}
static float followLevel(float from,float to,float up,float down){
    float v=from+(to-from)*(to>from?up:down);
    return v>.001f?v:0;
}
void meterRead(MusicMeter *m,double seconds,MusicFrame *out){
    float dt=fminf(.25f,fmaxf(.001f,(float)seconds));
    MeterState *s=&m->state;
    MusicFrame *f=&s->frame;
    unsigned tail=atomic_load_explicit(&m->tail,memory_order_relaxed);
    unsigned head=atomic_load_explicit(&m->head,memory_order_acquire);
    int fresh=tail!=head;
    // A blocked UI must not replay a backlog of old beats.
    if(head-tail==QUEUE){
        tail=head;fresh=0;
        memset(s->history,0,sizeof(s->history));s->count=0;s->pending=(Pair){0};
    }
    while(tail!=head)ingest(s,&m->fifo[tail++%QUEUE]);
    atomic_store_explicit(&m->tail,tail,memory_order_release);
    float db[2][MUSIC_BANDS],top=-140;
    if(fresh){
        analyze(m,db);
        for(int i=0;i<MUSIC_BANDS;i++)top=fmaxf(top,fmaxf(db[0][i],db[1][i]));
    }
    if(top < -79){
        s->quiet+=dt;
        if(!fresh && s->quiet>.10f && s->rate){
            memset(s->history,0,sizeof(s->history));s->pending=(Pair){0};s->count=0;
        }
    }else s->quiet=0;
    // A shared, slowly falling reference preserves stereo balance and the
    // difference between a quiet passage and a drop. Limit gain on hiss.
    if(s->quiet>.85f)s->top=-42;
    s->top=fmaxf(-42,fmaxf(top,s->top-6*dt));
    float up=1-expf(-dt/.024f),down=1-expf(-dt/.132f);
    float flux=0,bassRise=0,groups[3]={0},sum=0,strongest=0;
    for(int i=0;i<MUSIC_BANDS;i++){
        float raw=0,visible=0;
        for(int c=0;c<2;c++){
            float target=0;
            if(top>=-79){
                float h=limit(1+(db[c][i]-s->top)/41.f);
                target=h*(.53f+.47f*h)*limit((db[c][i]+83.f)/15.f);
            }
            raw=fmaxf(raw,target);
            float v=f->level[c][i]=followLevel(f->level[c][i],target,up,down);
            visible=fmaxf(visible,v);
            if(v>=f->peak[c][i]){
                f->peak[c][i]=v;s->hold[c][i]=.092f;
            }else if((s->hold[c][i]-=dt)<=0)
                f->peak[c][i]=fmaxf(v,f->peak[c][i]-1.05f*dt);
        }
        float rise=fmaxf(0,raw-s->previous[i]);
        s->previous[i]=raw;
        if(i<24)bassRise+=rise;
        flux+=rise;
        int group=i<24?0:i<65?1:2;
        groups[group]=fmaxf(groups[group],visible);
        sum+=visible;strongest=fmaxf(strongest,visible);
    }
    f->bass=groups[0];f->mid=groups[1];f->high=groups[2];
    f->energy=.58f*strongest+.42f*(sum/MUSIC_BANDS);
    // The display normalizes each passage for readable bars. Preserve
    // slower changes in level so a quiet verse can still have small steps.
    if(s->quiet>1.8f)s->reference=-54;
    s->reference=fmaxf(-54,fmaxf(top,s->reference-1.8f*dt));
    float dynamics=limit(1+(top-s->reference)/26.f);
    f->dynamics=followLevel(f->dynamics,dynamics,1-expf(-dt*10),1-expf(-dt*3.9f));
    f->bassAttack=0;
    float onset=flux/MUSIC_BANDS+.78f*bassRise/24;
    s->delay-=dt;
    f->hit*=expf(-dt/.165f);
    if(f->hit<.002f)f->hit=0;
    if(s->delay<=0 && onset>.023f+1.7f*s->floor && strongest>.18f){
        f->bassAttack=limit(bassRise/fmaxf(.04f,flux)*1.28f);
        ++f->beat;f->hit=.58f+.42f*limit(onset*6);s->delay=.18f;
    }
    s->floor+=(onset-s->floor)*(1-expf(-dt/.54f));
    *out=*f;
}
// A 15-second visual test pattern, independent of the audio input and FFT.
void meterPreview(double seconds,MusicFrame *f){
    float t=(float)fmax(0,seconds),p=t*2.15f,phase=p-floorf(p);
    float on=limit(t*3)*limit((MUSIC_PREVIEW_SECONDS-t)*1.75f);
    float hit=expf(-phase*3);
    *f=(MusicFrame){.beat=(unsigned)p+1,.hit=on*hit,.energy=.72f*on};
    for(int c=0;c<2;c++)for(int i=0;i<MUSIC_BANDS;i++){
        float u=i/(MUSIC_BANDS-1.f);
        float pulse=.14f+.12f*sinf(28*u-3*t+c*.8f)+.06f*sinf(52*u+5*t);
        for(int k=0;k<5;k++){
            float d=(u-(.08f+k*.205f+.076f*sinf(2*t+k*3+c*.65f)))*17;
            pulse+=expf(-d*d)*(.4f+.25f*cosf(k*2+4*t+c));
        }
        float sweep=(u-.5f-.43f*sinf(t*2+c*.14f))*9;
        float v=on*limit(pulse+.32f*hit*(1-u*.77f)+.29f*expf(-sweep*sweep));
        f->level[c][i]=v;
        f->peak[c][i]=limit(v+on*(.07f+.05f*sinf(24*u+t)));
    }
    f->dynamics=on*(.68f+.26f*cosf(t*1.1f)+.06f*hit);f->bassAttack=.79f*hit;
    f->bass=on*(.34f+.62f*hit);f->mid=on*(.54f+.31f*sinf(t*3));f->high=on*(.5f+.35f*cosf(t*5));
}
