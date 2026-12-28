// Fish follow the current until something nearby changes their course.
// Neighbours detect a failed snatch or a sudden escape, even in another shoal.
static void startle(int i,int side,int duration){
 if(!fry(i))return;
 if(swim[i].panic<duration){swim[i].panic=duration;swim[i].side=side;}
}
#include "escape.h"
#include "forage.h"
static void scatter(int x,int y,int except){
 for(int i=LOW;i<N;i++)if(fry(i) && i!=except){
    int dx=ab(fish[i].x-x)>>8,dy=ab(fish[i].y-y)>>8;
    if(dx<69 && dy<42)startle(i,y>Q(120)||fish[i].y<y?-1:1,13+pick(15));
 }
}
// Each fish follows the local flow and matches the velocity of nearby
// schoolmates. A frightened fish can leave its station and catch up later.
static void schooling(int i,int *speed,int *y){
 Swim *a=swim+i;
 Fish *p=fish+i;
 int g=(i-SCHOOL)/MEMBERS;
 School *s=pods+g;
 Pt aim=station(s,i);
 double align=formation(i);
 // Let the dancers return to their own travelling order between phrases.
 // The vertical meter ranks would exchange places twice at every turn.
 if(tide.style!=SEA_BALLET)meterStation(i,&aim,align);
 double balletWeight=danceWeight(i)*align;
 if(balletWeight>0){
    DanceMark slot=ballet.marks[i];
    // Match the school head's velocity. A small anticipation offset keeps
    // a leap on the beat while an ordinary stroke carries the fish forward.
    aim.x+=(int)((slot.x*256-aim.x)*balletWeight);
    aim.y+=(int)((slot.y*256-aim.y)*balletWeight);
 }
 int along=(aim.x-p->x)*s->dir;
 int vx=s->speed+cap(along/(30-(int)(align*21)),-146,162);
 int dy=0,dx=0,weight=0,space=0;
 for(int j=firstMember(g);j<firstMember(g)+MEMBERS;j++)if(i!=j && active(j) && !swim[j].panic){
    int x=ab(p->x-fish[j].x)/256,yGap=ab(p->y-fish[j].y)/256;
    if(x<94 && yGap<55){
       dx+=swim[j].dx-s->speed-s->boost[reaction(j)];dy+=swim[j].dy;weight++;
       // Let the tail fall back a little when a bend crowds the file.
       int sep=(p->x-fish[j].x)*p->dir;
       if(yGap<20 && x<55 && ab(places[i].behind-places[j].behind)>24){
          int push=mul((55-x)*6,smooth((20-yGap)*19));
          space+=sep>0?push:-push;
       }
    }
 }
 if(weight)vx+=dx/(5*weight);
 vx+=cap(space,-108,108);
 int target=aim.y;
 if(s->bank){
    // The two groups gently flatten and pass at staggered depths.
    int channel=Q(s->band?96:40)+Q(places[i].across)*7/10+(aim.y-s->depth-Q(places[i].across))/5;
    target=lerp(target,channel,(int)(s->bank*(1-balletWeight)));
 }
 if(weight)target+=(int)((1-balletWeight)*dy*3/weight);
 // Split around the broad silhouette well before reaching its flanks.
 if(active(BIG) && i!=hunter.target && !a->escape){
    Fish b=fish[BIG];
    int d=ab(b.x-p->x)/256-halfw[b.kind];
    int gap=halfh[b.kind]+halfh[p->kind]+17;
    // A motionless grouper is harder for the school to spot.
    int notice=hunter.cover && swim[BIG].dx<95?42:185;
    if(d<notice && ab(target-b.y)<Q(gap+44)){
       int side=b.y<Q(52)?1:b.y>Q(125)?-1:(target<b.y?-1:1);
       if(!a->side)a->side=side;
       if(!a->panic)side=a->side;
       // Fan along each flank instead of queuing on the same tangent.
       int arc=gap+cap(6+side*places[i].across/2,0,18);
       int edge=side>0?max(target,b.y+Q(arc)):min(target,b.y-Q(arc));
       target=lerp(target,edge,256-impulse(d,9,notice));
       vx+=cap(104-d,0,100);
    }else if(!a->panic)a->side=0;
 }else if(!a->panic)a->side=0;
 // Catch a nearby schoolmate's wake rather than cutting across
 // the whole group at full speed on the way back to our rank.
 if(a->rejoin && !a->panic && !a->alert){
    int best=146,base=target;
    for(int j=firstMember(g);j<firstMember(g)+MEMBERS;j++){
       if(i==j || !visible(j) || swim[j].panic)continue;
       int delta=(fish[j].x-p->x)*s->dir/256;
       int range=ab(delta)+ab(fish[j].y-p->y)/256;
       if(range>=best || delta<32)continue;
       best=range;
       int wake=fish[j].y+Q(cap(places[i].across-places[j].across,-24,24));
       target=lerp(base,wake,impulse(a->rejoin,0,52)*2/3);
    }
    vx+=cap(along/36,-88,148);
 }
 *speed=cap(vx,155,a->rejoin?748:600);
 if(balletWeight>0){
    // Signed speed lets the outside swimmers circle back on themselves.
    // Restore the normal current at the edge of the turning area or as
    // the fish breaks away to escape. Keep the original school direction.
    int circling=ballet.figure==ROUND && ballet.group==g;
    int turnRate=cap(s->speed+along/3,circling?-1980:46,circling?2112:1550);
    *speed+=(int)((turnRate-*speed)*balletWeight);
 }
 *y=target;
}
// A dab of speed, then a glide. A fast visitor can cover several body
// lengths on one kick. Bottom feeders pause between much shorter sprints.
static int soloKick(int i){
 Swim *a=swim+i;
 int fast=i==SWIFT;
 int elapsed=a->age-a->kick.start;
 if(elapsed>a->kick.hold+16 && a->kick.power){
    a->kick=(Kick){.start=a->age+(fast?8+pick(18):92+pick(178))};
 }
 if(!fast && !a->kick.power && foodLeft>0 && !a->panic){
    int ahead=(goal.x-fish[i].x)*fish[i].dir;
    if(ahead>Q(30) && ahead<Q(104) && ab(goal.y-fish[i].y)<Q(41)
       && crab.target!=i && a->caution<62)
       a->kick=(Kick){a->age,8,515};
 }
 if(!a->kick.power && a->age>=a->kick.start){
    if(fast)a->kick=(Kick){a->age,14+pick(21),800+pick(605)};
    else if(crab.target==i || a->panic || !visible(i))a->kick.start+=16;
    else a->kick=(Kick){a->age,7+pick(9),353+pick(570)};
 }
 return thrust(a->kick,a->age);
}
// Look ahead before overtaking. Ease off if the gap is too narrow.
static void passAhead(int i,int *speed,int *y){
 Fish f=fish[i];
 int best=160,side=0,edge=0;
 for(int j=0;j<i;j++)if(exposed(j)){
    Fish b=fish[j];
    int distance=(b.x-f.x)*f.dir/256-halfw[b.kind]-halfw[f.kind];
    if(distance<0 || distance>=best)continue;
    int gap=halfh[b.kind]+halfh[f.kind]+10;
    if(ab(b.y-f.y)>Q(gap+4))continue;
    best=distance;
    side=f.y<b.y?-1:1;
    if(b.y<Q(16+gap))side=1;
    if(b.y>Q(160-gap))side=-1;
    edge=b.y+Q(gap)*side;
 }
 if(!side)return;
 int aim=side<0?min(*y,edge):max(*y,edge);
 *y=lerp(*y,aim,256-impulse(best,35,160));
 if(best<67 && ab(f.y-edge)>Q(15))*speed=min(*speed,790+best*15);
}
// Look ahead over the patch, not at the current beat. An arc is shared
// by nearby ranks but sampled at each swimmer's own position and pace.
// A long blade is a preference, never a wall blocking food or an escape.
static int aboveMeadow(int i,int y){
 Fish p=fish[i];
 Swim a=swim[i];
 if(!lightPct || !fry(i) || a.panic || a.alert || eating==i ||
    hunter.target==i || crab.target==i ||
    (foodLeft>0 && ab(goal.x-p.x)<Q(96) && ab(goal.y-p.y)<Q(72)) ||
    (active(BIG) && distanceX(fish,p.x,p.y)<88))return y;
 int x=p.x/256,look=68+cap(a.dx/10,12,68);
 int margin=halfh[p.kind]+15;
 int lift=0;
 for(int j=rootIndex(x-look);j<tide.count && tide.roots[j].x<=x+look;j++){
    ReedBand plant=tide.roots[j];
    int ahead=(plant.x-x)*p.dir;
    if(ahead < -52)continue;
    // Plan from mature height; a drum hit never shoves a fish aside.
    int height=plant.rest;
    if((tide.on || tide.plantsOnly) && plant.rest>15)height=max(height,singingHeight(plant.rest,211));
    int need=y-Q(211-height-margin);
    if(need<=0)continue;
    int arc=pulse(ahead,-52,-11,29,look);
    int strength=cap(159+(a.caution/3),150,212);
    int climb=mul(min(Q(32),need),strength);
    lift=max(lift,mul(arc,climb));
 }
 return y-min(lift,max(0,y-Q(22)));
}
static void moveSmall(int i){
 Swim *a=swim+i;Fish *p=fish+i;
 int phase=a->phase+a->age*(i>=SCHOOL?7:5);
 int y=a->home+sn(phase)*a->amp+sn(a->age*13+a->phase*2)*3;
 int speed=a->speed+sn(phase*2)/9;
 int selected=hunter.target==i || (crab.target==i && crab.mode==SNAP);
 int panic=a->panic;
 int grouped=inSchool(i);
 int route=grouped?pods[(i-SCHOOL)/MEMBERS].dir:p->dir;
 double part=grouped?danceWeight(i)*formation(i):0;

 if(grouped)schooling(i,&speed,&y);
 if(!grouped && !selected && active(BIG) && !a->escape){
   Fish b=fish[BIG];
   int d=ab(b.x-p->x)/256-halfw[b.kind];
   int gap=halfh[b.kind]+halfh[p->kind]+14;
    int notice=hunter.cover && swim[BIG].dx<95?28:72;
    if(d<notice && ab(y-b.y)<Q(gap)){
      int side=a->side;
      if(!side)side=a->side=(p->y<b.y?-1:1);
      y=lerp(y,b.y+side*Q(gap),256-impulse(d,0,notice));
      if(b.dir==p->dir)speed+=70;
   }else if(d>=notice && !panic)a->side=0;
 }
 if(!selected && !panic && part<.55){
    int higher=aboveMeadow(i,y);
    y+=(int)((higher-y)*(1-part/.55));
 }
 // Keep individual letters readable when paths cross.
 if(!selected)for(int j=1;j<i;j++)if(exposed(j)){
    Fish b=fish[j];int gap=halfh[p->kind]+halfh[b.kind]+6;
    int sep=ab(p->x-b.x)/256;
    int d=sep-halfw[p->kind]-halfw[b.kind];
    int mate=grouped && inSchool(j) && (i-SCHOOL)/MEMBERS==(j-SCHOOL)/MEMBERS;
    // In a round the neighbours themselves trace two different paths.
    // A little depth separation preserves a clear face at the turn.
    if(mate && part>.72 && danceWeight(j)>.72 && !swim[j].panic &&
       sep>24 && (ballet.figure==ROUND || b.dir==p->dir))continue;
    int buffer=mate?16:grouped?48:32;
    if(d>buffer || ab(y-b.y)>Q(gap))continue;
    int side=p->y<b.y?-1:1;
    if(mate && ab(places[i].behind-places[j].behind)<32)
       side=places[i].across<places[j].across?-1:1;
    if(grouped && active(BIG) && ab(p->x-fish[BIG].x)<Q(halfw[fish[BIG].kind]+60)){
       int edge=fish[BIG].y;
       if(ab(b.y-edge)<Q(halfh[fish[BIG].kind]+gap+11))side=b.y<edge?-1:1;
    }
    if(b.y>Q(166-gap))side=-1;
    if(b.y<Q(13+gap))side=1;
    int clearance=b.y+side*Q(gap);
    if(grouped && part<.35 && d<16 && b.dir==p->dir && sep>20 && ab(y-b.y)<Q(gap-3)){
       int urgency=cap((16-d)*5,0,110);
       speed=cap(speed+((p->x-b.x)*p->dir>0?urgency:-urgency),155,610);
    }
    y=lerp(y,clearance,256-impulse(d,mate?-4:10,buffer));
 }
 // A still crab is less alarming. Curious fry dip closer, while
 // timid ones and fleeing schoolmates stay on their existing course.
 if(crab.mode==NAP && !panic && !selected && fry(i) && a->caution<80 && p->y>Q(116)){
    int approach=(crab.x-p->x)*p->dir/256;
    if(approach>8 && approach<112){
       int curiosity=pulse(approach,8,27,68,112);
       y=lerp(y,Q(157)+sn(phase)*4,curiosity*7/8);
       speed-=curiosity/4;
    }
 }
 // Disturbed sand draws a few bold bottom feeders. Leave schools together.
 if(crab.mode==DIG && !grouped && !panic && !selected && fry(i) &&
    a->caution<52 && p->y>Q(118) && crab.age>10){
    int approach=(crab.x-p->x)*p->dir/256;
    int interest=pulse(approach,4,26,66,124);
    y=lerp(y,Q(160)+sn(phase)*3,interest*3/4);
    speed-=interest/5;
 }
 if(!panic && foodLeft>0 && !selected && fry(i)){
    int d=(goal.x-p->x)*p->dir;
    if(d>0 && d<Q(68) && ab(goal.y-p->y)<Q(45))y=lerp(y,goal.y,135);
 }
 int burst=grouped?pods[(i-SCHOOL)/MEMBERS].boost[reaction(i)]:fry(i)?soloKick(i):0;
 if(!panic)speed+=burst;
 if(part>0 && (ballet.figure!=ROUND || ballet.group!=(i-SCHOOL)/MEMBERS))speed=max(46,speed);
 if(!grouped && !panic && !selected && playingBallet() && foodLeft<=0 && (!active(BIG) || distanceX(fish,p->x,p->y)>55)){
    double song=singAt(p->x/256.);
    y+=(int)(Q(1)*(8*ballet.amount-31*song));
    speed+=(int)(143*song);
 }
 if(!grouped)joinWake(i,&speed,&y);
 if(!panic && !selected && part<.15)seekFood(i,&speed,&y);
 if(a->escape){
    escapeCourse(i,&speed,&y);
    a->panic--;
 }else if(panic){
    speed+=max(burst,min(panic,17)*39);
    y+=a->side*min(panic,16)*Q(3);
    a->panic--;
 }
 if(a->rejoin && !panic)a->rejoin--;
 if(a->alert)a->alert--;
 int want=cap(y,Q(13),Q(166))-p->y;
 double dance=formation(i);
 int limit=panic?668:a->meal?522:grouped && burst?405:320;
 if(dance>0)limit+=(int)(dance*576);
 int vy=cap(want/(panic?4:8-(int)(dance*4)),-limit,limit);
 if(part>0){
    int faster=cap(want/2,-1670,1670);
    vy+=(int)((faster-vy)*part);
 }
 a->dy=follow(a->dy,vy,panic?123:39+(int)(dance*90+part*310));
 // A startled fish can still have escape velocity after panic ends.
 // Brake near the upper and lower limits rather than overshooting them.
 a->dy=cap(a->dy,-max(0,(p->y-Q(10))/3),max(0,(Q(173)-p->y)/3));
 int accel=panic?161:burst?129:49;
 if(grouped){
    // Carry the signed velocity out of a circle, even when a musical
    // phrase ends or the current suddenly falls silent.
    int signedSpeed=follow(a->vx,speed,accel+(int)(part*225));
    a->vx=signedSpeed;
    if(ab(signedSpeed)>55)p->dir=signedSpeed<0?-route:route;
    a->dx=ab(signedSpeed);
    p->x+=signedSpeed*route;
 }else{
    a->dx=follow(a->dx,speed,speed>a->dx?accel:max(65,accel*2/3));
    p->x+=a->dx*p->dir;
 }
 p->y+=a->dy;
 int pitch=cap(fry(i)?(a->dy*206/max(a->dx,264)):a->dy/4,-105,105);
 if(part>0)pitch=cap(a->dy*175/max(a->dx,500),-148,148);
 p->tilt=follow(p->tilt,pitch,panic?24:8+(int)(part*31));
 p->beat=(p->beat+19+min(75,a->dx/21)+(panic?22:0))&1023;
 a->age++;
}
#include "neighbors.h"
// A missed short strike can end with the grouper finning back into
// shelter, still facing the prey. A longer pursuit takes it past the reef.
static void breakOff(int rest){
 if(hunter.ledge && hunter.locked && pick(4)){
    int distance=(fish[BIG].x-hunter.ledge)*fish[BIG].dir;
    if(distance>Q(6) && distance<Q(79))hunter.returning=1;
 }
 hunter.target=-1;hunter.locked=0;hunter.rest=rest;
}
static void moveBig(void){
 Fish *p=fish;Swim *a=swim;
 Pt mouth=lip(*p);
 if(hunter.hit)hunter.hit--;
 if(hunter.miss)hunter.miss--;
 if(hunter.rest)hunter.rest--;
 int aim=a->home+sn(a->phase+a->age*5)*a->amp;
 int speed=a->speed;
 int whale=p->kind==HUMPBACK,stalker=p->kind==GROUPER;
 if(whale){
    if(!a->action && !a->visit && visible(BIG) && !pick(322))a->action=92;
    if(a->action){
       aim=Q(30);
       if(p->y<=Q(34))a->visit=1;
       a->action--;
    }
 }
 if(hunter.target>=0 && (!sameFish(hunter.target,hunter.id) || !fry(hunter.target))){
    breakOff(24);
 }
 int visiting=!hunter.returning && !whale && (hunter.station || !hunter.cover || a->dx>=95) && clinicVisit(&aim,&speed);
 int waiting=0;
 if(hunter.returning){
    int gap=(hunter.ledge-p->x)*p->dir;
    waiting=1;
    speed=cap(gap/7,-368,0);
    aim=a->anchor;
    if(gap>=-Q(2) && ab(a->dx)<96){
       hunter.returning=0;hunter.rest=10+pick(28);
    }
 }
 if(stalker && !waiting && hunter.ambush && !visiting && hunter.target<0 && !hunter.rest){
    // Select an actual ledge in front. Lie just behind its lip so that
    // there is still room for a strike on the visible side of the reef.
    int best=span+200;hunter.cover=0;
    for(int j=0;j<bay.count;j++){
       int cover=cap(bay.ledge[j]-p->dir*31,55,span-56);
       int gap=(Q(cover)-p->x)*p->dir/256;
       if(gap>=-4 && gap<best){best=gap;hunter.cover=j+1;}
    }
    if(!hunter.cover)hunter.ambush=0;
    else{
       if(best<96){
          aim=Q(bay.height[hunter.cover-1]-41);
          speed=cap(best*26,0,speed);
       }
       if(best<5 && a->dx<95){
          hunter.ambush--;
          if(!hunter.ambush)hunter.cover=0;
       }else waiting=1;
    }
 }
 if(!whale && !visiting && !waiting && !hunter.rest && hunter.target<0 && mouth.x>0 && mouth.x<Q(span-1)){
   int best=145,who=-1;
   int shoalRange=328;
   for(int i=LOW;i<N;i++)if(fry(i)&&visible(i)&&i!=crab.target&&!swim[i].panic){
      int ahead=(fish[i].x-mouth.x)*p->dir/256;
      int dy=ab(fish[i].y-mouth.y)/256;
      // Approach from the flank before committing to a single target.
      if(!stalker && ahead>170 && ahead<shoalRange && inSchool(i) && dy<98){
         shoalRange=ahead;
         int flank=fish[i].y+Q(p->y<fish[i].y?-27:27);
         aim=lerp(a->home,flank,impulse(328-ahead,0,145));
         speed=max(speed,550);
      }
      if(ahead<15 || ahead>(stalker?69:192) || dy>(stalker?36:74) || fish[i].y>Q(158))continue;
      int cost=ab(ahead-(stalker?37:75))+dy*2;
      if(!stalker && openFry(i)){
         cost=(ahead+dy*2)/3+pursuitCost(i,p->dir);
         if(fish[i].dir==p->dir)cost-=19;
         if(inSchool(i))cost-=12;
      }
      cost+=pick(16);
      if(cost<best){who=i;best=cost;}
   }
   if(who>=0){
     hunter.ledge=hunter.cover?p->x:0;
     a->anchor=aim;
     hunter.target=who;hunter.id=fish[who].pass;hunter.age=0;
     hunter.delay=stalker?2+pick(7):6+pick(11);hunter.locked=0;hunter.ambush=0;hunter.cover=0;
     swim[who].alert=hunter.delay+9;
   }
 }
 if(hunter.target>=0){
    int i=hunter.target;
    Fish f=fish[i];hunter.age++;
    int gap=(f.x-mouth.x)*p->dir;
    int burst=hunter.age>hunter.delay || gap<Q(31);
    if(burst)hunter.locked++;
    if(!hunter.locked){
       aim=f.y;speed=stalker?0:min(speed,298);
       if(!stalker && inSchool(i)){
          int flank=places[i].across;
          aim+=Q(flank==0?(p->y<f.y?-17:17):cap(flank,-23,23));
       }
    }else{
       // Intercept a moving target. A sharp bank costs speed, and an
       // extended chase loses thrust, so a late turn can save a fish.
       int closing=a->dx-(f.dir*p->dir)*swim[i].dx;
       int lead=cap(gap/max(420,closing),2,11);
       aim=f.y+swim[i].dy*(stalker?2:lead);
       int fatigue=max(0,hunter.locked-28)*13;
       speed=stalker?1240:cap(1220-fatigue-ab(aim-p->y)/46,690,1220);
       if(!openFry(i) && gap<Q(34) && !swim[i].panic && pick(100)<(swim[i].caution+12)/11){
          startle(i,f.y>Q(99)?-1:1,29+pick(17));
          scatter(f.x,f.y,i);
       }
    }
    if(!visible(i) || gap<-Q(13) || hunter.locked>(stalker?23:66) || hunter.age>80){
       breakOff(52+pick(41));hunter.miss=23;
    }
 }
 // The bass part belongs to a cruising adult. A bite, a cleaning
 // appointment, a dive or an ambush takes precedence over it.
 double bassPart=0;
 if(playingBallet() && !waiting && !visiting && hunter.target<0 &&
    !hunter.hit && !hunter.miss && !hunter.cover && !(whale && a->action)){
    bassPart=ballet.amount*(.48+.52*tide.sound.bass);
    double dip=cos(turnAngle*(ballet.beat*.25-.19));
    aim-=(int)(Q(1)*bassPart*(dip*25+bowArc(ballet.beat)*(whale?8:13)));
    speed+=(int)(100*bassPart*twoStep(ballet.beat));
 }
 int desired=cap(aim,Q(whale?30:36),Q(134));
 int reach=hunter.locked && !stalker?438:314;
 int vertical=cap((desired-p->y)/9,-reach,reach);
 if(bassPart>0)vertical+=(int)((cap((desired-p->y)/4,-738,738)-vertical)*bassPart);
 a->dy=follow(a->dy,vertical,35+(int)(bassPart*108));
 a->dx=follow(a->dx,speed,stalker && (hunter.target>=0 || hunter.returning)?171:81);
 p->x+=p->dir*a->dx;p->y+=a->dy;
 p->tilt=cap(a->dy/5,-50,50);p->beat=(p->beat+(whale?11:ab(a->dx)<85?5:19)+ab(a->dx)/40)&1023;
 a->age++;
}
