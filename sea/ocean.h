typedef struct {int x,y,life,size,drift;} Bubble;
static Bubble air[96];
static int airIndex;

static void release(Pt pt,int size,int d){
 air[airIndex]=(Bubble){pt.x,pt.y,0,size,d};
 airIndex=(airIndex+1)%COUNT(air);
}

static void fleck(int x,int y,int ch,U color,int brightness){
 int k=mul(cap(brightness,0,256),visibility(N,x,y,4));
 if(k>13)type(x,y,ch,0,fade(color,k));
}
#include "chorus.h"
static void water(void){
 // Suspended plankton and air pass straight through the viewing area.
 // Use fixed cells to keep existing specks in place while revealing new water.
 int cells=(span+216)/434;
 for(int cell=-cells;cell<=cells;cell++)for(int i=0;i<27;i++){
    U r=scramble(oceanSeed+671u+i*11u+cell*3917u);
    int n=(int)(r&1023);
    int h=Q(230)-(int)((t*(U)(33+(n%67))+r)%Q(240));
    int x=(int)((t*(U)(6+n%19)+(r>>5))%Q(238))-Q(10)+sn(4*(t&1023)+n)*4;
    x+=Q(span-217)/2+cell*Q(217);
    if(x < -Q(6) || x>Q(span+6))continue;
    fleck(x,h,i%8?'.':'+',i%3?0x22bfff:MINT,77+sn((t&1023)*7+i*13)/5);
 }
 for(int i=0;i<COUNT(air);i++){
    Bubble a=air[i];
    if(a.life<0||a.life>240)continue;
    int dt=a.life,y=a.y-(223+29*a.size)*dt-(dt*dt)/4;
    int x=a.x+min(18,dt)*a.drift*105+sn(dt*15+i*75)*3-sn(i*75)*3;
    fleck(x,y,a.size?'o':'.',a.size?SKY:ICE,210-dt/2);
 }
}
static void mouthContact(void){
 int i=hunter.target;
 if(!active(BIG)||!hunter.locked||!sameFish(i,hunter.id))return;
 Pt p=lip(fish[0]);Fish f=fish[i];
 if(ab(f.x-p.x)>Q(8) || ab(f.y-p.y)>Q(12))return;
 if(i==crab.target || !visible(i) || !fry(i))return;
#ifdef HOST
 assert(fry(i) && f.pass==hunter.id && i!=crab.target);
#endif
 retire(i);scatter(f.x,f.y,i);
 hunter.target=-1;hunter.locked=0;hunter.hit=20;hunter.rest=60+pick(40);
 release(p,1,f.dir);release(p,0,-f.dir);
}
static void food(void){
 if(eating<0)return;
 if(--foodLeft>0){
   goal.y+=Q(3);
   // A passing fish can intercept the star with its mouth.
   for(int i=LOW;i<N;i++)if(fry(i) && visible(i) && i!=crab.target && i!=hunter.target && visibility(i,fish[i].x,fish[i].y,5)>96){
      Pt m=lip(fish[i]);
      if(ab(m.x-goal.x)<Q(10) && ab(m.y-goal.y)<Q(9) && !swim[i].panic){
         goal=m;eating=i;foodLeft=0;
         if(crab.mode==BECKON){
            crab.thief=i;crab.thiefID=fish[i].pass;
            state(ROBBED);
         }
         break;
      }
   }
   if(foodLeft>0 && crab.mode==BECKON){
      Pt hand=clawAt(crab.arm);
      if(ab(hand.x-goal.x)<Q(8) && ab(hand.y-goal.y)<Q(8)){
         foodLeft=0;supper();
      }
   }
 }
 if(!foodLeft){
    spill(goal,CRUMB,4);
    if(eating>=LOW && eating<N)swim[eating].full=122;
    release(goal,1,1);release(goal,0,-1);
    if(crab.mode==BECKON && goal.y>=Q(206))state(ROAM);
 }
 if(foodLeft<-27)eating=-1;
}
#include "spacing.h"
static void tick(void){
 if(tide.width!=span || tide.layout!=oceanSeed)findRoots();
 t++;
 for(int i=0;i<COUNT(air);i++)if(air[i].life>=0 && ++air[i].life>240)air[i].life=-1;
 visitors();
 inviteSchool();
 if(active(BIG))moveBig();
 senseDanger();
 driftTick();findMeals();
 rehearse();
 Pt before[N];
 for(int i=1;i<N;i++)if(active(i)){
    before[i]=(Pt){fish[i].x,fish[i].y};
    moveVisitor(i);
 }
 spaceSchools();
 coastThroughTurns(before);
 for(int i=0;i<N;i++)if(active(i)){
    Fish f=fish[i];
    // A fish may face the audience or its own wake mid-turn. Retire it
    // only when it has actually passed the exit of its school.
    int route=inSchool(i)?pods[(i-SCHOOL)/MEMBERS].dir:f.dir;
    if((route>0?f.x-Q(span-1):-f.x)>Q(18+halfw[f.kind])){
       retire(i);
       if(!i)hunter=(Hunter){.target=-1};
       continue;
    }
    if(visible(i) && fish[i].kind!=HUMPBACK && fish[i].kind!=YOUNG_WHALE && pick(365)==0)release(lip(f),pick(2),f.dir);
 }
 mouthContact();inhabit();food();takeBites();horseTick();watchReef();passNote();
 if(horseVisible() && --pony.puff<=0){
    Pt p={pony.x+pony.dir*Q(41),pony.y-Q(24)};
    release(p,1,pony.dir);pony.puff=53+seaRoll(121);
 }
 if(hunter.hit==15 || hunter.hit==9)release(lip(fish[0]),1,fish[0].dir);
 if(crab.mode==PROBE && crab.age==TAP+3){
    Pt hinge={Q(crab.shell),Q(186)};
    release(hinge,1,crab.arm);release(hinge,0,-crab.arm);
 }
 if(crab.mode==CARRY && crab.age==2)release(crab.tip,1,crab.arm);
 if(crab.joy==24 || crab.joy==17)release((Pt){crab.x,crab.y-Q(13)},crab.joy==17,-crab.arm);
}
void start_seeded(U seed){
 t=airIndex=foodLeft=0;eating=-1;
 for(int j=0;j<COUNT(air);j++)air[j].life=-1;
 openWater(seed);beginHorse(seed);resetDrift(seed);
}
void start_engine(void){start_seeded(12345u);}
void restore_growth(U value){
 crab.meals=(int)(value&0xffffff);crab.skill=min(10,value>>24);
}
U growth(void){return ((U)crab.skill<<24)|(crab.meals&0xffffffu);}
unsigned feed(unsigned n){
 if(foodLeft>0 || crab.mode==BECKON)return 0;
 // Drop on the chosen side, within a short sidestep of the crab.
 int side=n?((int)n<crab.x/256?-1:1):signPick();
 int reach=min(65,side<0?crab.x/256-10:span-11-crab.x/256);
 eating=N;goal=(Pt){crab.x+Q(min(reach,42+pick(24)))*side,-Q(7)};foodLeft=72;
 return 1;
}
static void reward(void){
 if(eating<0)return;
 if(foodLeft>0){
    type(goal.x,goal.y,'*',1,LEMON);
    type(goal.x-Q(3),goal.y-Q(9),'.',0,HONEY);
    type(goal.x+Q(2),goal.y-Q(15),'.',0,PEARL);
 }else if(crab.mode==BECKON && eating==N && foodLeft>=-11){
    Pt hand=clawAt(crab.arm);
    int k=impulse(-foodLeft,1,12);
    type(lerp(hand.x,crab.x,k),lerp(hand.y-Q(6),crab.y+Q(6),k),'*',k>128?0:1,LEMON);
 }else if(eating!=N)heart(goal.x,goal.y-Q(15),-foodLeft);
}
static void musicBubbles(void){
 if(!tide.on)return;
 for(int i=0;i<COUNT(tide.sparks);i++){
    Spray p=tide.sparks[i];
    if(p.age>=p.duration || p.y<2 || p.x<0 || p.x>span)continue;
    int brightness=(int)(244*norm((1-p.age/p.duration)*1.7));
    fleck((int)(p.x*256),(int)(p.y*256),p.ch,p.color,brightness);
 }
}
static void crestFoam(void){
 if(tide.fling<=0)return;
 for(int side=-1;side<=1;side+=2)for(int j=0;j<8;j++){
    double age=1-tide.fling-j*.018;
    if(age<=0 || age>=.72)continue;
    double x=(tide.launch+side*age/.68)*span;
    if(x<4 || x>span-4)continue;
    int a=(int)(233*norm((.72-age)*4)*norm(age*12)*(1-j/10.));
    double arc=sin(age*4.36);
    double y=179-arc*(96+10*sin(j*1.34))-5*j;
    if(ab((int)x-crab.x/256)<53 && y>crab.y/256-41)continue;
    fleck((int)(256*x),(int)(256*y),j==0?'*':j%3==0?'o':'.',j%2?MINT:ICE,a);
 }
}
static void compose(void){
 Resident resting=crab;
 if(playingBallet())crabPose();
 water();garden();burrows();musicBubbles();crestFoam();
 for(int j=0;j<FLECKS;j++)if(motes[j].life){
    Mote m=motes[j];
    int light=min(227,min(m.age*24,m.life*14));
    fleck(m.x,m.y,j%3==0?'+':'.',m.source==PLANKTON?MINT:m.source==CRUMB?LEMON:GOLD,light);
 }
 for(int i=N-1;i>=0;i--)if(active(i) && !(i==CLEANER && hunter.cleaning))drawFish(i);
 if(hunter.cleaning && active(CLEANER))drawFish(CLEANER);
 drawHorse();fieldMarks();bigSolo();answer();
 // Keep all six original bodies and claws. A free crab hops on accents.
 // Contact positions for a catch, feeding, hiding or grooming stay exact.
 int hop=0;
 if(tide.on && tide.style!=SEA_BALLET && crab.mode==ROAM && !life.routine && crab.scared<=40){
    double bounce=sin(fmin(3.14159265,tide.hitAge*11.5));
    hop=(int)(Q(13)*tide.sound.hit*bounce+Q(3)*tide.sound.bass);
    crab.y-=hop;
 }
 drawCrab();
 crab=resting;
 reactions();reward();
}
