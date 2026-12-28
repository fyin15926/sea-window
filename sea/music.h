// Music changes the existing reef and its shoals, never the set of residents.
// Only the regular physics tick owns the fish, meals and crab state.
#include "../MusicMode.h"
#include <math.h>

typedef struct {int x,rest,power,peak,hold,average;} ReedBand;
typedef struct {double x,y,dx,dy,age,duration; U color;int ch;} Spray;
typedef struct {double x,age,force;} Ripple;
static struct {
    MusicFrame sound;
    MusicStyle style;
    double amount,hitAge,glide,shimmer,fling,flingWait,foam;
    int on,plantsOnly,scan,width,count,beatSide;
    double launch;
    U seed,layout,next,ripple;
    ReedBand roots[2048];
    Ripple waves[5];
    Spray sparks[88];
} tide;
static void garden(void);
static void clearDuet(void);
static double norm(double v){return fmax(0,fmin(1,v));}
static double eddy(void){
    tide.seed+=0x9e3779b9u;
    return (scramble(tide.seed)&0xffffff)/16777216.;
}
static void rippleFrom(double x,double force){
    tide.waves[tide.ripple++%COUNT(tide.waves)]=(Ripple){norm(x/span),0,force};
}
static double passingWave(double x){
    double k=0;
    for(int j=0;j<COUNT(tide.waves);j++){
        Ripple w=tide.waves[j];
        if(w.age>=1.2 || w.force==0)continue;
        double gap=fabs(x-w.x*span)-w.age*(230+.77*span);
        k+=w.force*norm(1-fabs(gap)/(48+.052*span))*norm(1-w.age*.8);
    }
    return norm(k);
}
static void sprayAt(double x,double y,int n,U tint,double speed){
    for(int i=0;i<n;i++){
        double v=eddy(),a=eddy();
        Spray *p=&tide.sparks[tide.next++%COUNT(tide.sparks)];
        *p=(Spray){.x=x,.y=y,.dx=(eddy()-.5)*speed*1.2,.dy=-speed*(.4+v),
                   .duration=.57+eddy()*.81,.color=i%3?tint:ICE,.ch=a<.54?'.':a<.80?'o':a<.94?'+':'*'};
    }
}
void oceanMusicSplash(double x){
    if(!tide.on)return;
    rippleFrom(x,1);
    sprayAt(x,202,13,MINT,120);
}
// Sort real plant roots once per layout. Every frequency belongs to a plant,
// even across the long stretches of open sand in a panoramic window.
static int rootOrder(const void *a,const void *b){
    return ((const ReedBand*)a)->x-((const ReedBand*)b)->x;
}
static int collecting(int x,int rest){
    if(!tide.scan)return 0;
    if(tide.count<COUNT(tide.roots))tide.roots[tide.count++]=(ReedBand){.x=x,.rest=rest};
    return 1;
}
static void findRoots(void){
    tide.width=span;tide.layout=oceanSeed;tide.count=0;
    tide.scan=1;garden();tide.scan=0;
    qsort(tide.roots,tide.count,sizeof(*tide.roots),rootOrder);
}
static int rootIndex(int x){
    int lo=0,hi=tide.count;
    while(lo<hi){
        int j=(lo+hi)/2;
        if(tide.roots[j].x>=x)hi=j;else lo=j+1;
    }
    return lo;
}
static ReedBand reedAt(int x){
    int i=rootIndex(x);
    return i<tide.count && tide.roots[i].x==x?tide.roots[i]:(ReedBand){0};
}
static double spectrum(double u,double radius,int peak){
    int channel=tide.style==TWIN_TIDES?(u<.5?0:1):-1;
    if(channel>=0){u=fabs(u-.5)*2;radius*=2;}
    double mid=norm(u)*(MUSIC_BANDS-1);
    double width=fmax(.56,radius*MUSIC_BANDS);
    int start=max(0,(int)ceil(mid-width-1)),end=min(MUSIC_BANDS-1,(int)floor(mid+width+1));
    double top=0,avg=0,weight=0;
    const float (*bins)[MUSIC_BANDS]=peak?tide.sound.peak:tide.sound.level;
    for(int i=start;i<=end;i++){
        double gain=norm(1+width-fabs(i-mid));
        double l=bins[0][i],r=bins[1][i];
        double v=channel<0?.8*fmax(l,r)+.2*fmin(l,r):bins[channel][i];
        top=fmax(top,v*gain);avg+=gain*v;weight+=gain;
    }
    return norm(.72*top+.28*avg/fmax(1,weight));
}
#include "kelp.h"
static double swimLevel(int x){
    return spectrum((double)x/Q(span),.024,0);
}
#include "ensemble.h"
void setOceanMusic(const MusicFrame *frame,MusicStyle style,double dt){
    int plantsOnly=style==KELP_ONLY || style==TWIN_TIDES;
    if(!frame || (plantsOnly && tide.on) || (!plantsOnly && tide.plantsOnly)){
        memset(&tide,0,sizeof tide);ballet=(Company){0};clearDuet();
        if(!frame)return;
    }
    int onset=frame->beat!=tide.sound.beat && frame->hit>.16f;
    tide.style=style;tide.sound=*frame;
    dt=fmax(0,fmin(dt,.25));
    double volume=norm(frame->energy*2.3);
    tide.amount+=(volume-tide.amount)*(1-exp(-dt*(volume>tide.amount?7:3.7)));
    if(tide.amount<.002)tide.amount=0;
    if(tide.width!=span || tide.layout!=oceanSeed)findRoots();
    tuneKelp(frame,dt);
    // Natural and stereo leave tide.on false. Steering, poses, animal
    // colours and feeding continue through the ordinary simulation.
    tide.plantsOnly=plantsOnly;
    if(plantsOnly){
        tide.glide+=dt*(1+frame->mid*2);
        tide.hitAge=onset?0:tide.hitAge+dt;
        return;
    }
    if(!tide.on){
        tide.on=1;tide.seed=oceanSeed^0x912db772u;tide.hitAge=5;tide.beatSide=1;
    }
    tide.hitAge+=dt;
    conduct(dt,onset);
    if(!playingBallet())clearDuet();
    tide.glide+=dt*(1+frame->mid*2+frame->hit*1.6);
    tide.shimmer+=dt*(3+frame->high*11);
    tide.flingWait-=dt;
    tide.fling=fmax(0,tide.fling-dt*.94);
    for(int j=0;j<COUNT(tide.waves);j++)tide.waves[j].age+=dt;
    for(int j=0;j<COUNT(tide.sparks);j++){
        Spray *p=tide.sparks+j;
        if(p->age>=p->duration)continue;
        p->age+=dt;p->x+=dt*(p->dx+sin(j+6*p->age)*8);p->y+=dt*p->dy;
        p->dx*=exp(-dt*1.8);p->dy*=exp(-dt*.67);
    }
    if(onset){
        tide.hitAge=0;tide.beatSide=-tide.beatSide;
        double origin=(double)crab.x/256;
        if(active(BIG) && visible(BIG) && eddy()<.38)origin=fish[BIG].x/256.;
        if(frame->bass>.47 || frame->hit>.81)rippleFrom(origin,.72);
        // Only a fresh, forceful attack can launch a travelling crest.
        if(tide.flingWait<=0 && frame->hit>.78 && frame->bass>.47){
            tide.fling=1;tide.flingWait=2.5+eddy()*3.9;tide.launch=origin/span;
            rippleFrom(origin,1);
            if(active(BIG) && visible(BIG)){
                Fish big=fish[BIG];
                Pt p=lip(big);
                if(big.kind==HUMPBACK)
                    sprayAt(big.x/256.+25*big.dir,big.y/256.-28,15,POOL,157);
                else sprayAt(p.x/256.,p.y/256.,5,SKY,102);
            }
        }
        if(crab.mode==ROAM && !life.routine){
            int side=tide.beatSide;
            sprayAt(crab.x/256.+side*40,crab.y/256.-27,2+(int)(frame->hit*2),GOLD,82);
        }
    }
    tide.foam+=dt*frame->high*frame->high*fmin(16,span*.012);
    while(tide.foam>=1 && tide.count){
        ReedBand p=tide.roots[(int)(eddy()*tide.count)];
        sprayAt(p.x,163-100*(p.power/255.),1,MINT,66);tide.foam--;
    }
}
// A strong onset travels out through nearby shoals. The front reaches
// neighbouring ranks at different times and gets weaker away from the hit.
static double surgeAt(double x){
 if(tide.fling<=0)return 0;
 double d=fabs(x/span-tide.launch);
 double age=1-tide.fling;
 double p=(age-d*.68)/.32;
 return p>0 && p<1?sin(3.14159265359*p)*(1-.36*d):0;
}
// A school is a moving bank of meters. Keep its original identity, speed,
// route, distance trail and order. When a predator looms, give control back
// to the usual escape steering before the two silhouettes meet.
static double formation(int i){
    if(!tide.on || !inSchool(i) || swim[i].panic || hunter.target==i ||
       crab.target==i || eating==i)return 0;
    double intensity=tide.amount;
    if(active(BIG))intensity*=norm((distanceX(fish,fish[i].x,fish[i].y)-22)/74.);
    if(foodLeft>0)intensity*=norm((ab(fish[i].x-goal.x)/256.-28)/65);
    return intensity;
}
static int rankNumber(int i){
    static const int rank[MEMBERS]={0,1,1,2,2,2,3,3,4,5};
    return rank[(i-SCHOOL)%MEMBERS];
}
static void meterStation(int i,Pt *goalPoint,double align){
    if(align<=0)return;
    School *s=pods+(i-SCHOOL)/MEMBERS;
    int column=rankNumber(i);
    int highest=0;
    for(int j=firstMember((i-SCHOOL)/MEMBERS);j<firstMember((i-SCHOOL)/MEMBERS)+MEMBERS;j++)
        if(active(j) && rankNumber(j)==column && places[j].across<places[i].across)highest++;
    int x=(s->head-Q(column*54))*s->dir+s->origin;
    double v=swimLevel(x);
    int y=s->depth+Q(14+highest*18)-(int)(Q(48)*v);
    if(s->band)y=s->depth+Q(highest*18-29)+(int)(Q(29)*v);
    double jump=surgeAt(x/256.);
    y-=(int)(Q(24)*jump);
    x+=(int)(Q(9)*jump)*s->dir;
    y+=sn((int)fmod(tide.glide*110,1024)-column*68+s->phase)*5;
    int smoothness=(int)(align*255);
    goalPoint->x=lerp(goalPoint->x,x,smoothness);
    goalPoint->y=lerp(goalPoint->y,cap(y,Q(16+highest*18),Q(154)),smoothness);
}
static int clawAccent(int side){
    if(!tide.on || crab.mode!=ROAM || life.routine || crab.scared>40)return 0;
    double hit=tide.sound.hit*(side==tide.beatSide?1:.32);
    double up=sin(fmin(3.14159265,tide.hitAge*17));
    return (int)(Q(18)*hit*(.57+.74*up)+Q(5)*tide.sound.bass+Q(8)*surgeAt(crab.x/256.));
}
