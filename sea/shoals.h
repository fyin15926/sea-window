// Keep travelling schools near the surface. Each rank follows the
// original trail, with two depths for schools passing one another.
static int surfaceLane(int band){return band?78:50;}
static int surfaceCourse(int band,int previous,int first){
 int center=surfaceLane(band);
 if(first)return center+pick(17)-8;
 return center+(previous<center?1:-1)*(3+pick(6));
}
// Each school leaves a short trail measured by distance travelled, not time.
// Ranks sample different parts of it so a bend travels from nose to tail.
enum { TRACK=512, REACTION=14 };
typedef struct {
 int dir,head,origin,depth,vertical,course,change,speed,cruise,dwell,age,wait;
 int phase,bank,band,shade;
 Kick kick;
 int boost[REACTION];
 int trail[TRACK];
} School;
static School pods[GROUPS];
typedef struct {int behind,across,jitter;} Place;
static Place places[N];
static int inSchool(int i){return i>=SCHOOL && i<EXTRA;}
static int schoolCount(void){return min(GROUPS,1+(span-100)/650);}
static int population(void){return min(SWIFT,EXTRA+(span-217)/350);}
static int firstMember(int g){return SCHOOL+g*MEMBERS;}
static int occupied(int g){
 int i=firstMember(g);
 if(crab.mode==CARRY && crab.held>=i && crab.held<i+MEMBERS)return 1;
 for(int j=i;j<i+MEMBERS;j++)if(active(j))return 1;
 return 0;
}
static int traceAt(const School *s,int d){
 int j=d>>8;
 return lerp(s->trail[j&(TRACK-1)],s->trail[(j+1)&(TRACK-1)],d&255);
}
// Lateral spread breathes independently of the distance between ranks.
// The offsets describe the envelope of the school, never fixed positions.
static int reaction(int i){return cap((places[i].behind+12)/25,0,REACTION-1);}
static Pt station(const School *s,int i){
 Place m=places[i];
 int wave=s->phase+s->age*4-m.behind;
 int lag=m.behind*(256+(s->speed-355)/8)+sn(wave)*m.behind/14+sn(m.jitter+s->age*5)*3;
 // Subtract the burst distance not yet travelled by this rank. This
 // keeps delayed followers on the same bend without a snap at recovery.
 for(int j=0;j<reaction(i);j++)lag+=s->boost[j];
 int x=s->head-lag;
 int y=traceAt(s,x)+m.across*(256+sn(wave+237)/6-(s->speed-355)/4)+sn(m.jitter+s->age*6)*3;
 return (Pt){x*s->dir+s->origin,y};
}
static void steer(School *s){
 if(--s->change<=0){
    s->course=Q(surfaceCourse(s->band,s->depth/256,0));
    s->change=86+pick(114);
 }
 if(--s->dwell<=0){
    s->cruise=267+pick(174);
    s->dwell=43+pick(101);
 }
 s->speed=follow(s->speed,s->cruise,3);
 // A leader may react early to an approaching predator. The pulse is
 // separate from cruising speed, which controls the width of the school.
 int xNow=s->head*s->dir+s->origin;
 int ahead=active(BIG)?(fish[BIG].x-xNow)*s->dir/256:0;
 int threatened=active(BIG) && fish[BIG].kind==JACK && !hunter.station && ahead>94 && ahead<190 && ab(fish[BIG].y-s->depth)<Q(60);
 int elapsed=s->age-s->kick.start;
 if((!s->kick.power && elapsed>=0) ||
    (s->kick.power && elapsed>s->kick.hold+76 && (threatened || elapsed>s->kick.hold+205 || !pick(101)))){
    s->kick=(Kick){s->age,10+pick(11),threatened?700:395+pick(246)};
 }
 for(int k=REACTION-1;k>0;k--)s->boost[k]=s->boost[k-1];
 s->boost[0]=thrust(s->kick,s->age);
 int old=s->head;
 s->head+=s->speed+s->boost[0];
 int desired=cap((s->course-s->depth)/53,-136,136);
 s->vertical=follow(s->vertical,desired,4);
 s->depth+=s->vertical;
 int y=s->depth+sn(s->age*5+s->phase)*7;
 for(int x=(old>>8)+1;x<=(s->head>>8);x++)s->trail[x&(TRACK-1)]=y;
 s->trail[((s->head>>8)+1)&(TRACK-1)]=y+s->vertical;
 s->age++;
}
static void shoal(int g,int center,int dir){
 // Rounded schools, tapering ribbons and loose fans. A little individual
 // variation breaks symmetry; offset ranges leave a full glyph between fish.
 static const int shapes[][MEMBERS][2]={
   {{0,0},{53,-13},{61,15},{104,-25},{113,2},{120,28},{161,-13},{174,15},{222,0},{277,7}},
   {{0,0},{52,9},{70,-16},{112,18},{128,-7},{168,13},{187,-14},{226,5},{282,-3},{337,-8}},
   {{0,0},{53,-14},{63,13},{108,-22},{120,8},{145,31},{167,-17},{181,9},{228,-6},{285,-8}}
 };
 int style=pick(COUNT(shapes)),mirror=signPick();
 int n=span<345?4+pick(2):span<580?5+pick(3):7+pick(4);
 int tint=pick(5);
 for(int k=0;k<5;k++){
   int used=0;
   for(int j=0;j<GROUPS;j++)if(j!=g && pods[j].dir && pods[j].shade==tint)used++;
   if(!used)break;
   tint=(tint+1)%5;
 }
 School *s=pods+g;
 int level=surfaceCourse(g&1,0,1);
 int head=center<0?(dir>0?-40:span+40):center+dir*(shapes[style][n-1][0]/2);
 *s=(School){.dir=dir,.head=Q(head)*dir,.depth=Q(level),.speed=338,.cruise=338,
             .phase=pick(1024),.band=g&1,.shade=tint,.wait=29+pick(87)};
 s->kick.start=30+pick(94);
 int paletteID=(int[]){2,3,5,6,1}[tint];
 // Give a school already in view a curved wake on the very first frame.
 for(int j=-2;j<TRACK-2;j++)
    s->trail[((s->head>>8)-j)&(TRACK-1)]=s->depth+sn(s->phase-j*3)*9;
 s->depth+=sn(s->phase)*8;
 for(int k=0;k<n;k++){
    int i=firstMember(g)+k;
    arrive(i,dir,0,level,k?FUSILIER:LARGE_FUSILIER,paletteID,s->speed,0);
    places[i]=(Place){shapes[style][k][0]+pick(5)-2,mirror*(shapes[style][k][1]+pick(5)-2),pick(1024)};
    Pt p=station(s,i);
    fish[i].x=p.x;fish[i].y=cap(p.y,Q(13),Q(166));
    swim[i].vx=swim[i].dx=s->speed;
    fish[i].beat=(s->phase-places[i].behind*3+pick(110))&1023;
 }
}
static void openShoals(void){
 for(int j=0;j<GROUPS;j++)pods[j]=(School){0};
 for(int i=SCHOOL;i<EXTRA;i++)swim[i]=(Swim){0};
 int n=schoolCount(),d=signPick();
 for(int g=0;g<n;g++){
    if(g && pick(3)==0)d=-d;
    int center=(span*(2*g+1))/(2*n);
    if(n==1 && span>=500)center-=d*(span/7);
    shoal(g,center,d);
 }
}
static void schoolTick(void){
 for(int g=0;g<GROUPS;g++){
    School *s=pods+g;
    if(s->dir && occupied(g)){steer(s);continue;}
    s->dir=0;
    if(g>=schoolCount() || --s->wait>0)continue;
    int dir=signPick();
    for(int k=0;k<2;k++,dir=-dir){
       int free=1;
       for(int i=SCHOOL;i<EXTRA;i++)if(active(i)){
          int front=(dir>0?fish[i].x:Q(span)-fish[i].x);
          if(front<Q(fish[i].dir==dir?230:125)){free=0;break;}
       }
       if(free){shoal(g,-1,dir);break;}
    }
    if(!s->dir)s->wait=18+pick(25);
 }
 // Resolve crossings in advance. Whole groups pass at different depths.
 for(int g=0;g<GROUPS;g++)if(pods[g].dir){
    School *s=pods+g;
    int crossing=0;
    int x=s->dir*(s->head-Q(110))+s->origin;
    for(int j=0;j<GROUPS;j++)if(j!=g && pods[j].dir && pods[j].band!=s->band){
       int other=pods[j].dir*(pods[j].head-Q(110))+pods[j].origin;
       crossing=max(crossing,256-impulse(ab(x-other)/256,260,450));
    }
    s->bank=follow(s->bank,crossing,5);
 }
}
static void visitor(int i,int opening){
 int dir=signPick();
 arrive(i,dir,-38,129+pick(36),FUSILIER+pick(2),2,213+pick(130),6+pick(9));
 if(opening){
    int count=population()-EXTRA;
    fish[i].x=Q((i-EXTRA+1)*span/(count+1)+pick(55)-27);
 }
}
