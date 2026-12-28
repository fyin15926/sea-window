// Edible flecks travel in world space, independently of the decorative
// plankton. Each speck can be swallowed once, and only at a real mouth.
enum { PLANKTON, SEDIMENT, CRUMB, FLECKS=24 };
typedef struct {int x,y,vx,vy,life,age,source;} Mote;
static Mote motes[FLECKS];
static int nextBloom;
static U foodStream;
static int driftRoll(int n){
 foodStream+=0x9e3779b9u;
 return (int)(scramble(foodStream)%(U)n);
}
static void resetDrift(U seed){
 foodStream=seed^0x6fde421bu;
 nextBloom=23+driftRoll(68);
 for(int j=0;j<FLECKS;j++)motes[j]=(Mote){0};
}
static void spill(Pt at,int source,int count){
 for(int j=0;j<FLECKS && count;j++)if(!motes[j].life){
    int dx=driftRoll(33)-16;
    int scale=source==PLANKTON?2:1;
    motes[j]=(Mote){.x=at.x+Q(dx*scale),.y=min(Q(199),at.y+Q(driftRoll(15)-7)),
       .vx=dx*11,.vy=source==PLANKTON?driftRoll(105)-52:-250-driftRoll(152),
       .life=80+driftRoll(55),.source=source};
    count--;
 }
}
static Pt clawAt(int side);
static int diggingSide(int scoop);
static void driftTick(void){
 if(--nextBloom<=0){
    // Small eddies anywhere along the pane, not tied to fish positions.
    spill((Pt){Q(36+driftRoll(span-72)),Q(37+driftRoll(89))},PLANKTON,3+driftRoll(3));
    nextBloom=47+driftRoll(58)+driftRoll(140)/schoolCount();
 }
 if(crab.mode==DIG && crab.age/21<crab.scoops && crab.age%21==12)
    spill(clawAt(diggingSide(crab.age/21)),SEDIMENT,2);
 if(life.routine==SIFT && life.period && life.age%life.period==life.period/2)
    spill((Pt){crab.x+life.side*Q(32),Q(185)},SEDIMENT,2);
 if(active(GUARD) && !swim[GUARD].alarm && bay.shrimp==256 && !driftRoll(156))
    spill((Pt){Q(bay.sand),Q(190)},SEDIMENT,3);
 for(int j=0;j<FLECKS;j++){
    Mote *m=motes+j;
    if(!m->life)continue;
    m->age++;m->life--;
    m->vx=follow(m->vx,bay.heading*(58+j%5*23),4);
    if(m->source!=PLANKTON)m->vy=follow(m->vy,46,5);
    m->x+=m->vx+sn(m->age*13+j*371)/6;
    m->y+=m->vy+sn(m->age*17+j*128)/7;
    if(m->x<0 || m->x>Q(span) || m->y<Q(9) || m->y>Q(205))m->life=0;
 }
}

// A swift retreat past a lookout can clear an adjacent refuge before
// the predator gets there. Only first-hand escapes relay across species.
static int nearbyFlight(int x,int y){
 if(!active(BIG) || fish[BIG].kind==HUMPBACK || hunter.station)return 0;
 for(int j=LOW;j<N;j++)if(swim[j].escape && !swim[j].relay && visible(j)){
    int dx=ab(fish[j].x-x)/256,dy=ab(fish[j].y-y)/256;
    if(dx+dy<101 && dy<69 && swim[j].age-swim[j].onset>=3)return 1;
 }
 return 0;
}
static int mayGraze(int i){
 Swim *a=swim+i;
 return fry(i) && visible(i) && !a->hide && !a->alarm && !a->panic && !a->alert &&
        !a->rejoin && !a->full && i!=hunter.target && i!=crab.target && i!=eating &&
        (!active(BIG) || distanceX(fish,fish[i].x,fish[i].y)>38);
}
static int grazingCost(int i,Mote m){
 Fish f=fish[i];
 Pt p=lip(f);
 int dx=(m.x-p.x)*f.dir/256,dy=ab(m.y-p.y)/256;
 if(f.kind==CHROMIS || f.kind==DARTFISH){
    if(dx< -9 || dx>50 || dy>39 || m.y>Q(158))return 1000;
    if(f.kind==DARTFISH && ab(m.x-Q(bay.hole))>Q(61))return 1000;
    if(f.kind==CHROMIS && ab(m.x-Q(bay.coral))>Q(87))return 1000;
 }else{
    if(dx< -3 || dx>116 || dy>min(61,20+dx*2/3))return 1000;
    if(inSchool(i) && m.y>Q(125))return 1000;
    if(m.y>Q(143) && swim[i].caution>63 && huntsFish() && ab(m.x-crab.x)<Q(88))return 1000;
 }
 return ab(dx)+dy*2+swim[i].caution/4;
}
// Keep a line on a chosen fleck. At most two fish leave each travelling
// school. The closest hungry swimmer gets first choice, with no global cue.
static void findMeals(void){
 int claimed[FLECKS]={0},away[GROUPS]={0},hungry[N],count=0;
 for(int i=LOW;i<N;i++)if(active(i)){
    Swim *a=swim+i;
    if(a->full)a->full--;
    if(!mayGraze(i) || (foodLeft>0 && ab(goal.x-fish[i].x)<Q(110)) ||
       (tide.on && inSchool(i))){a->meal=0;continue;}
    int j=a->meal-1;
    if(j>=0 && !claimed[j] && motes[j].life && motes[j].age>1 && grazingCost(i,motes[j])<1000){
       claimed[j]=i;
       if(inSchool(i))away[(i-SCHOOL)/MEMBERS]++;
    }else{a->meal=0;hungry[count++]=i;}
 }
 for(int j=0;j<FLECKS;j++)if(!claimed[j] && motes[j].life>8 && motes[j].age>4){
    int best=186,who=-1;
    for(int k=0;k<count;k++){
       int i=hungry[k];
       if(swim[i].meal || (inSchool(i) && away[(i-SCHOOL)/MEMBERS]>=2))continue;
       int cost=grazingCost(i,motes[j]);
       if(cost>=best)continue;
       // Two fish approaching adjacent flecks from the same side would
       // aim for the same point. Leave the next morsel for a later pass.
       for(int other=0;other<FLECKS;other++)if(claimed[other] &&
          fish[claimed[other]].dir==fish[i].dir &&
          ab(motes[j].x-motes[other].x)<Q(40) &&
          ab(motes[j].y-motes[other].y)<Q(16)){cost=1000;break;}
       if(cost<best){best=cost;who=i;}
    }
    if(who>=0){
       claimed[j]=who;swim[who].meal=j+1;
       if(inSchool(who))away[(who-SCHOOL)/MEMBERS]++;
    }
 }
}
static void takeBites(void){
 for(int j=0;j<FLECKS;j++)if(motes[j].life && motes[j].age>4){
    Mote m=motes[j];int best=Q(10),who=-1;
    for(int i=LOW;i<N;i++)if(swim[i].meal && mayGraze(i)){
       Pt mouth=lip(fish[i]);
       int range=ab(mouth.x-m.x)+ab(mouth.y-m.y);
       if(range<best){best=range;who=i;}
    }
    if(who<0)continue;
    motes[j].life=0;
    swim[who].full=108+driftRoll(43);
    swim[who].meal=0;
    for(int i=LOW;i<N;i++)if(swim[i].meal==j+1)swim[i].meal=0;
 }
}

// A solitary fusilier can tuck behind a passing school. It tracks one
// actual neighbour by identity. Predators, food and a widening gap split it off.
static void joinWake(int i,int *speed,int *y){
 Swim *a=swim+i;
 Fish f=fish[i];
 if(a->apart)a->apart--;
 int j=a->guide;
 if(a->panic || a->meal || i==hunter.target || i==crab.target ||
    a->alert || playingBallet() || (foodLeft>0 && ab(f.x-goal.x)<Q(96)) ||
    (active(BIG) && distanceX(fish,f.x,f.y)<92)){
    a->guide=0;a->apart=26;return;
 }
 if(j && (!sameFish(j,a->partner) || !visible(j) || fish[j].dir!=f.dir ||
          swim[j].panic || (fish[j].x-f.x)*f.dir>Q(166) ||
          (fish[j].x-f.x)*f.dir<Q(12) || !a->together)){
    a->guide=0;a->apart=72+a->caution;return;
 }
 if(!j && !a->apart && visible(i)){
    int best=172;
    for(int k=SCHOOL;k<EXTRA;k++)if(visible(k) && fish[k].dir==f.dir && !swim[k].panic){
       int x=(fish[k].x-f.x)*f.dir/256,dy=ab(fish[k].y-f.y)/256;
       if(x<37 || x>123 || dy>79 || x+dy>=best)continue;
       int taken=0;
       int tx=fish[k].x-f.dir*Q(63),ty=fish[k].y+Q(28+a->caution/5);
       for(int l=LOW;l<N;l++)if(l!=i && active(l)){
          if(swim[l].guide==k || (visible(l) && ab(fish[l].x-tx)<Q(48) &&
             ab(fish[l].y-ty)<Q(21))){taken=1;break;}
       }
       if(!taken){j=k;best=x+dy;}
    }
    if(j){a->guide=j;a->partner=fish[j].pass;a->together=64+driftRoll(104);}
 }
 if(!j)return;
 a->together--;
 int gap=(fish[j].x-f.x)*f.dir/256;
 int pace=cap(swim[j].dx+(gap-63)*7,186,861);
 int below=fish[j].y+Q(28+a->caution/5);
 int weight=impulse(a->together,0,22);
 *speed=lerp(*speed,pace,weight);
 *y=lerp(*y,min(Q(149),below),weight);
}
static void seekFood(int i,int *speed,int *y){
 Swim *a=swim+i;
 if(!a->meal){
    if(a->full>96 && !tide.on && !a->panic && !a->alert && i!=hunter.target && i!=crab.target)
       *speed+=mul(135,impulse(a->full,96,114));
    return;
 }
 Mote m=motes[a->meal-1];
 Fish f=fish[i];Pt mouth=lip(f);
 int ahead=(m.x-mouth.x)*f.dir;
 int dy=ab(m.y-mouth.y);
 int lead=cap(ahead/max(a->dx,375),0,14);
 int target=m.y+lead*m.vy-f.tilt*nose[f.kind]/2;
 *y=lerp(*y,target,226);
 int pace=cap(ahead*330/max(dy,Q(12)),164,777);
 *speed=cap(pace+m.vx*f.dir,145,854);
}
