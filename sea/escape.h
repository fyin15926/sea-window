// A short reaction belongs to this swimmer, not the school. arrive() clears
// it with the rest of Swim, even when the slot gets reused during a chase.
static int openFry(int i){
 return visible(i) && (fish[i].kind==FUSILIER || fish[i].kind==LARGE_FUSILIER);
}

// Crowding and speed are measured at the prey, not from its assigned rank.
static int pursuitCost(int i,int dir){
 Fish f=fish[i];
 int cost=0;
 for(int j=LOW;j<N;j++)if(i!=j && openFry(j)){
    int dx=ab(f.x-fish[j].x)/256,dy=ab(f.y-fish[j].y)/256;
    cost+=cap(83-dx-dy,0,42)/2;
 }
 if(dir==f.dir)cost+=cap((swim[i].dx-400)/16,-12,30);
 return min(68,cost)-(swim[i].meal?21:0);
}

static int freeSide(int i,int depth){
 Fish f=fish[i];
 int y=f.y/256;
 int bias=cap(y-depth,-28,28)*2;
 // Estimate a clear gap one kick ahead. A neighbour on the same side
 // pushes us toward the other flank only if there is room to turn.
 for(int j=LOW;j<N;j++)if(j!=i && openFry(j)){
    int dx=ab(f.x-fish[j].x)/256,dy=(fish[j].y-f.y)/256;
    if(dx<67 && ab(dy)<50)
       bias-=(dy>0?1:dy<0?-1:0)*(67-dx)*(50-ab(dy))/110;
 }
 if(y<35 || depth<43)return 1;
 if(y>146 || depth>139)return -1;
 return bias? (bias>0?1:-1) : (f.pass&1?1:-1);
}

// Sample all reactions before changing velocities. Each neighbour needs
// several ticks to notice a startled fish. Only two local relays are allowed.
static void senseDanger(void){
 if(!active(BIG) || fish[BIG].kind==HUMPBACK || hunter.station || hunter.cleaning ||
    hunter.returning || (hunter.cover && swim[BIG].dx<95))return;
 Fish b=fish[BIG];
 Pt mouth=lip(b);
 int jack=b.kind==JACK;
 int depth=(mouth.y+swim[BIG].dy*5)/256;
 int source[N],count=0;
 for(int i=LOW;i<N;i++)if(openFry(i) && swim[i].escape && swim[i].relay<2){
    int age=swim[i].age-swim[i].onset;
    if(age>=3 && age<=8)source[count++]=i;
 }
 if(!count && hunter.target<0)return;
 for(int i=LOW;i<N;i++)if(openFry(i) && i!=crab.target && i!=eating){
    Swim *a=swim+i;
    if(a->panic || a->rejoin)continue;
    Fish f=fish[i];
    int gap=(f.x-mouth.x)*b.dir/256;
    int offset=ab(f.y/256-depth);
    int headOn=f.dir!=b.dir;
    int target=hunter.target==i;
    // A concealed strike gives almost no warning. A fast, oncoming
    // jack is visible earlier, especially to a wary fish at the edge.
    int range=jack?29+a->caution*2/3+headOn*26:5+a->caution/4;
    if(a->meal)range=range*3/4;
    if(!hunter.locked)range=jack?range/2:0;
    int direct=hunter.target>=0 && gap>=-4 && gap<range &&
               offset<(target?53:32)+a->caution/6;
    int relay=0;
    if(!direct){
       int best=100;
       for(int k=0;k<count;k++){
          int j=source[k];
          int dx=ab(f.x-fish[j].x)/256,dy=ab(f.y-fish[j].y)/256;
          int delay=swim[j].age-swim[j].onset;
          int dist=dx+dy*3/2;
          if(dist>=best || dist>88 || dy>45 || dist>delay*18 ||
             (swim[j].relay && a->caution<32))continue;
          best=dist;relay=1+swim[j].relay;
       }
       if(!relay)continue;
    }
    int side=freeSide(i,depth);
    // A fish facing the mouth can peel back briefly before banking
    // past the flank. Others continue forward at different depths.
    int reverse=inSchool(i) && headOn && gap>25 && offset<32 && !relay &&
                f.x>Q(26) && f.x<Q(span-26);
    a->onset=a->age;
    a->evade=side;
    int radius=halfh[b.kind]+halfh[f.kind]+11+a->caution/6;
    // Limit the displacement of a distant follower. Across a split,
    // stagger the passing depths so ranks stay readable.
    int margin=relay?34-relay*7:radius;
    int flank=b.y+side*Q(radius);
    int step=cap((flank-f.y)*side/256,12,margin);
    a->dodgeY=f.y+side*Q(step);
    a->relay=relay;
    a->peel=reverse?10+a->caution/12:0;
    a->escape=26+a->caution/10-relay*6;
    a->rejoin=48+f.beat%18;
    startle(i,side,a->escape);
 }
}

// Steer with acceleration through the normal swimming integrator. Hold
// the chosen side through the bend, then let the trail catch up gradually.
static void escapeCourse(int i,int *speed,int *y){
 Swim *a=swim+i;
 Fish f=fish[i];
 int age=a->age-a->onset;
 int power=impulse(a->escape,0,12);
 int kick=880+a->caution*4-156*a->relay;
 int course=max(*speed,kick);
 if(age<a->peel)course=-kick;
 else if(a->peel && age<a->peel+7)course=460;
 int edge=a->dodgeY;
 // Leave space for a neighbour overtaking or turning back into the flow.
 // Never push the actual quarry off its path to manufacture a catch.
 if(inSchool(i) && i!=hunter.target){
    int adjust=0;
    for(int j=LOW;j<N;j++)if(j!=i && openFry(j)){
       int dx=ab(f.x-fish[j].x)/256;
       int dy=(f.y-fish[j].y)/256;
       if(dx>=54 || ab(dy)>=23)continue;
       int side=dy? (dy>0?1:-1) : (f.pass<fish[j].pass?1:-1);
       adjust+=side*(54-dx)*(23-ab(dy))/32;
    }
    edge+=Q(cap(adjust,-17,17));
 }
 *y=lerp(*y,edge,power);
 *speed=lerp(*speed,course,power);
 a->escape--;
}
