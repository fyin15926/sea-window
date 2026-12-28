// Q8 coordinates in the prism. Fish swim through an open window.
// Slots are reused only after a fish exits or has been eaten. pass is its identity.
enum Species { GROUPER, JACK, WRASSE, FUSILIER, LARGE_FUSILIER, BUTTERFLY,
               HUMPBACK, YOUNG_WHALE, CHROMIS, DARTFISH, SHRIMPGOBY, FLYING };
typedef struct { int x,y,dir,tilt,beat,kind,palette,pass; } Fish;
// Distances use Q8 pixels. Kicks ease into a longer coast at 25 ticks/s.
typedef struct { int start,hold,power; } Kick;
typedef struct {
 Kick kick;
 // For reef fish, anchor is a home in world space and vx is signed.
 int anchor,vx,hide,alarm,rest,action,interest,partner,visit,turn;
 int heading,glideX,glideY;
 int meal,full,guide,together,apart;
 int escape,onset,evade,dodgeY,relay,peel,rejoin;
 int live,wait,home,speed,dx,dy,phase,amp,panic,side,caution,age,alert;
} Swim;
enum { BIG=0, CALF=1, CLEANER=2, PAIR=3, LOW=4, DART=6, MATE=7, GUARD=8, REEF=9, SCHOOL=14, MEMBERS=10, GROUPS=14, EXTRA=SCHOOL+GROUPS*MEMBERS, N=175, SWIFT=N-1 };
static Fish fish[N];
static Swim swim[N];
static const int halfw[]={75,65,32,22,25,41,100,56,20,28,28,33};
static const int halfh[]={29,22,11,7,8,24,43,24,12,17,10,13};
static const int nose[]={59,51,25,15,18,35,83,46,14,22,22,25};
static Pt lip(Fish f){int n=nose[f.kind];return (Pt){f.x+Q(n)*f.dir,f.y+n*f.tilt};}
static U scramble(U n){
 n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
static U stream,oceanSeed;
static int pick(int n){stream+=0x9e3779b9u;return (int)(scramble(stream)%(U)n);}
static int signPick(void){return pick(2)?1:-1;}
static int impulse(int u,int a,int b){return smooth((u-a)*256/(b-a));}
static int pulse(int u,int a,int b,int c,int d){return impulse(u,a,b)-impulse(u,c,d);}
static int thrust(Kick k,int age){
 int u=age-k.start;
 if(u<=0 || u>=k.hold+16)return 0;
 return mul(k.power,pulse(u,0,6,k.hold,k.hold+16));
}
static int follow(int at,int goal,int step){return at+cap(goal-at,-step,step);}
static int active(int i){return i>=0 && i<N && swim[i].live;}
static int sameFish(int i,int id){return active(i) && fish[i].pass==id;}
static int exposed(int i){return active(i) && swim[i].hide<104;}
static int fry(int i){
 if(!exposed(i))return 0;
 int k=fish[i].kind;
 return k==FUSILIER || k==LARGE_FUSILIER || k==CHROMIS || k==DARTFISH;
}
static int visible(int i){return exposed(i) && fish[i].y>=0 && fish[i].x>Q(8) && fish[i].x<Q(span-9);}
static int distanceX(const Fish *f,int x,int y){
 int dx=(x-f->x)>>8,dy=(y-f->y-f->dir*dx*f->tilt)>>8;
 int w=halfw[f->kind],h=halfh[f->kind];
 return max(ab(dx)-w,ab(dy)-(ab(dx)>w*2/3?h*2/3:h));
}
static int visibility(int depth,int x,int y,int radius){
 int l=256;
 for(int i=0;i<depth;i++)if(exposed(i)){
   int d=distanceX(fish+i,x,y)-radius;
   if(d<6)l=min(l,smooth((d+3)*28));
 }
 return l;
}
static int eating,foodLeft;
static Pt goal;
typedef struct {int target,id,age,delay,locked,rest,hit,miss,ambush,cover,ledge,returning,station,cleaning,served;} Hunter;
static Hunter hunter;
enum { ROAM, AIM, SNAP, CARRY, MISSED, HIDE, PLAY, NAP, WAVE, DIG, GROOM, PROBE, BECKON, ROBBED };
typedef struct {
 int x,y,dx,home,eyes,rest,think,scared,refuge,look;
 int mode,age,arm,reach,target,id,held,mealAge,meals,skill,joy,blink;
 int napWait,patience,peek,surprise,waveWait;
 int idleWait,lastIdle,clean,scoops,shell,shellWait,duck,watch,thief,thiefID;
 int stride;
 int extension[2],gaze[2];
 Pt tip,origin;
 Fish prize;
} Resident;
static Resident crab;
enum Routine { FREE, LEAF, SIFT, SIGNAL, PADDLE, DASH, SWEEP, CRUSH };
typedef struct {
 int routine,age,duration,wait,burrow,destination,period,side;
 int handled,scrap;
 Pt morsel;
} Habits;
static Habits life;
static int lookID=RED_CLAW;
static int huntsFish(void){return lookID==SWIMMER || lookID==CLASSIC;}
static int burrower(void){return lookID==FIDDLER || lookID==GHOST;}
static void resetHabits(void){
 life=(Habits){.burrow=crab.x,.wait=22+(int)(oceanSeed%32)};
}
int crabLook(void){return lookID;}
void chooseCrab(int look){
 int k=look>=0 && look<CRAB_LOOKS?look:RED_CLAW;
 if(k==lookID)return;
 lookID=k;
 resetHabits();
 if(burrower()){crab.home=crab.x;crab.think=0;}
 if(crab.mode==HIDE && burrower())crab.refuge=crab.x;
 // Finish a committed strike or meal, but never acquire another target
 // after switching to a specialist that doesn't chase fish.
 if(!huntsFish() && (crab.mode==AIM || crab.mode==NAP)){
    crab.target=-1;crab.peek=0;crab.mode=ROAM;crab.age=0;
 }
}
static int serialID;
static void arrive(int i,int dir,int offset,int y,int kind,int color,int speed,int amp){
 int phase=pick(1024);
 swim[i]=(Swim){.live=1,.heading=dir*256,.home=Q(y),.speed=speed,.phase=phase,.amp=amp,.caution=pick(100)};
 swim[i].kick.start=30+(phase%109);
 int startY=cap(Q(y)+sn(phase)*amp,Q(13),Q(166));
 fish[i]=(Fish){dir>0?Q(offset):Q(span-1-offset),startY,dir,0,phase,kind,color,++serialID};
}
static void retire(int i){
#ifdef HOST
 assert(active(i));
#endif
 swim[i].live=0;
 if(i==SWIFT){swim[i].wait=125+pick(303);return;}
 if(i==CLEANER || i==DART || (i>=GUARD && i<SCHOOL)){
    swim[i].wait=100+pick(216);return;
 }
 swim[i].wait=i==BIG?21+pick(124):i>=LOW?40+pick(146):20+pick(134);
}
#include "shoals.h"
#include "shore.h"
#include "habitat.h"
static void visitors(void){
 if(!active(SWIFT) && --swim[SWIFT].wait<=0){
    int dir=signPick();
    int y=22+pick(22);
    arrive(SWIFT,dir,-42,y,FLYING,2,650+pick(211),5);
    swim[SWIFT].kick=(Kick){0,13+pick(15),900+pick(380)};
    swim[SWIFT].rest=6+pick(31);
 }
 for(int i=EXTRA;i<population();i++){
    if(active(i) || (crab.mode==CARRY && crab.held==i))continue;
    if(--swim[i].wait<=0)visitor(i,0);
 }
 schoolTick();
 reefResidents();
 if(!active(BIG) && !active(CALF) && --swim[BIG].wait<=0){
    int dir=signPick();
    int kind=pick(100)<20?HUMPBACK:pick(2);
    int y=kind==GROUPER?90+pick(32):kind==JACK?46+pick(53):81+pick(20);
    int speed=kind==GROUPER?229+pick(90):kind==JACK?351+pick(137):243+pick(71);
    arrive(BIG,dir,-112,y,kind,kind==GROUPER?0:2,speed,7+pick(6));
    hunter=(Hunter){.target=-1};
    if(kind==HUMPBACK && pick(5)){
       arrive(CALF,dir,-191,148,YOUNG_WHALE,2,speed,4);
       swim[CALF].partner=fish[BIG].pass;
       swim[CALF].rest=62+pick(140);
       swim[CALF].interest=55+pick(64);
    }
    if(kind==GROUPER && pick(5))hunter.ambush=45+pick(88);
 }
 for(int i=LOW;i<DART;i++){
    if(active(i) || (crab.mode==CARRY && crab.held==i))continue;
    if(--swim[i].wait<=0)
       arrive(i,signPick(),-37,133+pick(33),FUSILIER+pick(2),2,201+pick(177),6+pick(13));
 }
}
static void openWater(U seed){
 stream=oceanSeed=seed;serialID=0;
 for(int i=0;i<N;i++){swim[i]=(Swim){0};fish[i]=(Fish){0};}
 hunter=(Hunter){.target=-1};
 crab=(Resident){.x=Q(92+pick(35)),.y=Q(193),.home=Q(108),.target=-1,.arm=1,.extension={256,256},.blink=56+pick(140),.mealAge=160,.idleWait=35+pick(30)};
 swim[SWIFT].wait=34+(seed%49);
 swim[BIG].wait=50+pick(146);
 swim[PAIR].wait=30+pick(125);
 swim[DART].wait=35+pick(80);
 swim[GUARD].wait=30+pick(90);
 arrive(LOW,signPick(),17+pick(39),146+pick(18),FUSILIER,2,200+pick(106),7);
 swim[LOW+1].wait=33+pick(95);
 resetHabits();
 mapHabitat();
 openShoals();
}
