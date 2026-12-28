// Reef dwellers steer toward a real place, with bounded acceleration. The
// unsigned forward speed remains available to the crab's interception logic.
static void swimTo(int i,int x,int y,int speed,int accel,int face){
 Fish *f=fish+i;Swim *a=swim+i;
 int dx=x-f->x,dy=y-f->y;
 int ease=speed>640?4:8;
 a->vx=follow(a->vx,cap(dx/ease,-speed,speed),accel);
 a->dy=follow(a->dy,cap(dy/ease,-speed,speed),accel);
 f->x+=a->vx;f->y+=a->dy;
 if(face)f->dir=face;
 else if(ab(a->vx)>96)f->dir=a->vx>0?1:-1;
 a->dx=ab(a->vx);
 f->tilt=follow(f->tilt,cap(a->dy/5,-86,86),14);
 f->beat=(f->beat+16+(ab(a->dy)+a->dx)/22)&1023;
 a->age++;
 if(a->alert)a->alert--;
 if(a->panic)a->panic--;
 if(a->rest)a->rest--;
}
static int bigNear(int x,int y,int r){
 return active(BIG) && distanceX(fish,x,y)<r;
}
static void chromis(int i){
 int n=i-REEF;
 Swim *a=swim+i;Fish *p=fish+i;
 int x=Q(bay.coral),y=Q(bay.top),phase=(t&1023)*6;
 int rush=bigNear(p->x,p->y,55+a->caution/2) || bigNear(x,y-Q(47),69);
 if(rush || nearbyFlight(p->x,p->y) || a->panic || (crab.mode==SNAP && ab(crab.x-p->x)<Q(76))){
    if(!a->alarm)a->alarm=19+pick(56);
    else a->alarm=max(13,a->alarm);
 }else if(a->alarm){
    a->alarm--;
    // An exposed neighbour gives the shy ones the confidence to emerge.
    if(a->alarm && i>REEF && visible(i-1) && !pick(3))a->alarm--;
 }
 int hide=a->alarm || n>=greenCount();
 int d=bay.heading;
 if(a->turn){d=p->dir;a->turn--;}
 if(hide){
    int tx=x+Q((n%3-1)*10),ty=y+Q(12+n*3);
    swimTo(i,tx,ty,1120,193,0);
    a->hide=follow(a->hide,p->y>y-Q(12)?256:0,32);
    if(n>=greenCount() && a->hide==256)retire(i);
 }else{
    int row=n/3,drift=sn(phase-n*57)*13;
    int tx=x+Q((n%3-1)*44+row*20)+drift+sn(phase+a->phase)*6;
    int ty=y-Q(46+row*32)+sn(phase+100*n)*10+sn(a->phase+phase*2)*4;
    if(foodLeft>0 && ab(goal.x-tx)<Q(30) && ab(goal.y-ty)<Q(24)){
       tx=lerp(tx,goal.x-d*Q(14),148);ty=goal.y;
    }
    if(a->meal && !a->alarm){
       Mote m=motes[a->meal-1];
       tx=lerp(tx,m.x-d*Q(14),211);ty=m.y;
    }
    double part=0;
    if(!a->meal && playingBallet() && foodLeft<=0 && hunter.target!=i && crab.target!=i){
       // The coral group answers in order, like a little second choir.
       double q=ballet.beat-.135*(n%3)-.36*row;
       part=ballet.amount*(.63+.37*ballet.solo);
       tx+=(int)(Q(13)*twoStep(q)*part);
       ty+=(int)(Q(1)*(9-39*bowArc(q))*part);
    }
    swimTo(i,tx,ty,330+a->caution+(int)(part*866),43+(int)(part*227),d);
    a->hide=follow(a->hide,0,19);
 }
}
static void guardBurrow(int i){
 Swim *a=swim+i;Fish *p=fish+i;
 int guard=i==GUARD,home=Q(guard?bay.sand:bay.hole);
 int distance=ab(crab.x-home)/256;
 int danger=bigNear(home,Q(156),guard?67:47) || nearbyFlight(home,Q(147)) || a->panic ||
     distance<(guard?91:crab.mode==NAP?23:crab.mode==DIG?44:58);
 if(guard && span<430)danger=1;
 if(danger){
    if(!a->alarm){
       a->alarm=32+pick(50);
       if(guard && a->hide<40)a->action=8+pick(4);
    }else a->alarm=max(a->alarm,16);
 }else if(a->alarm)a->alarm--;
 if(guard){
    if(a->action)a->action--;
    bay.shrimp=follow(bay.shrimp,a->alarm?0:256,a->alarm?41:9);
    int hide=a->alarm && !a->action;
    int tx=home+Q(hide?1:34)+sn((t&1023)*9)*2;
    swimTo(i,tx,Q(hide?201:179)+sn(a->phase+(a->age&1023)*10)*2,hide?912:231,132,1);
    a->hide=follow(a->hide,hide && p->y>Q(188)?256:0,36);
    if(span<430 && a->hide==256)retire(i);
    return;
 }
 if(a->alarm){
    a->action=0;
    swimTo(i,home,Q(199),1270,210,0);
    a->hide=follow(a->hide,p->y>Q(175)?256:0,42);
    return;
 }
 a->hide=follow(a->hide,0,25);
 int d=bay.heading,phase=(a->age&1023)*7+a->phase;
 int tx=home+sn(phase)*9,ty=Q(136)+sn(phase+227)*7;
 // A speck of plankton, an offered star or a disturbance in the sand.
 if(!a->meal && !a->rest && !a->action && !pick(52)){
    a->action=19+pick(17);a->interest=Q(40+pick(14));a->visit=d;
 }
 if(a->action){
    d=a->visit;a->action--;
    a->interest-=165;
    int morsel=home+d*a->interest;
    if(a->interest<Q(41))tx=morsel-d*Q(22);
    if(ab(lip(*p).x-morsel)<Q(4))a->action=0;
    if(!a->action)a->rest=35+pick(66);
 }
 if(foodLeft>0 && ab(home-goal.x)<Q(56) && ab(goal.y-ty)<Q(42)){
    d=goal.x>home?1:-1;tx=goal.x-d*Q(22);ty=min(Q(154),goal.y);
 }else if(a->meal){
    Mote m=motes[a->meal-1];d=p->dir;tx=m.x-d*Q(22);ty=m.y;
 }else if((crab.mode==DIG || crab.mode==NAP) && distance<93 && a->caution<69){
    d=crab.x>home?1:-1;tx=home+d*Q(19);ty=Q(155);
 }
 swimTo(i,tx,ty,a->action || a->meal?611:318,72,d);
}
// Leave the feeding spot free for the other butterflyfish. The lead
// swimmer only slows while the pair can still see one another.
static int waitsForMate(void){
 if(!visible(PAIR) || !visible(MATE) || !sameFish(PAIR,swim[MATE].partner) ||
    swim[PAIR].action || bigNear(fish[PAIR].x,fish[PAIR].y,49))return 0;
 int gap=(fish[PAIR].x-fish[MATE].x)*fish[PAIR].dir/256-swim[MATE].interest;
 return mul(impulse(gap,12,67),256-impulse(gap,128,199));
}
static void moveButterfly(int i){
 Swim *a=swim+i;Fish *f=fish+i;
 int dir=f->dir,phase=a->phase+5*a->age,vy=a->home+sn(phase)*8;
 int speed=a->speed,close=bigNear(f->x,f->y,49);
 int together=i==MATE && sameFish(PAIR,a->partner);
 int waiting=i==PAIR?waitsForMate():0;
 if(waiting){
    speed=lerp(speed,67,waiting);
    vy=lerp(vy,cap(fish[MATE].y-Q(28),Q(49),Q(119)),waiting/2);
 }
 if(together){
    int gap=(fish[PAIR].x-f->x)*dir/256;
    speed=cap(speed+(gap-a->interest)*5,28,530);
    vy=cap(fish[PAIR].y-Q(28)+sn(phase)*7,Q(41),Q(128));
 }
 if(a->rest)a->rest--;
 if(close){
    a->action=0;a->rest=52;speed=501;
    vy=fish[BIG].y>f->y?Q(31):Q(144);
 }else if(!a->action && !a->rest && !waiting && visible(i)){
    for(int j=0;j<bay.count;j++){
       int gap=(Q(bay.ledge[j])-f->x)*dir/256;
       if(gap<39 || gap>99)continue;
       if(together && swim[PAIR].action && swim[PAIR].anchor==Q(bay.ledge[j]))continue;
       if(pick(100)<72){
          a->action=48+pick(54);a->anchor=Q(bay.ledge[j]);
          a->visit=Q(bay.height[j]-18);
       }else a->rest=87;
       break;
    }
 }
 int pitch=0;
 if(a->action){
    int gap=(a->anchor-f->x)*dir-Q(35);
    speed=cap(gap/9,0,365);
    vy=a->visit;
    if(gap<Q(8) && ab(vy-f->y)<Q(9)){
       pitch=104+sn(phase*8)/6;
       vy+=sn(phase*8)*3;
    }
    if(!--a->action)a->rest=66+pick(68);
 }
 double part=playingBallet() && !close && !a->action?ballet.amount:0;
 if(part>0){
    double dance=twoStep(ballet.beat-.14*(i==MATE));
    vy+=(int)(Q(1)*dance*(together?-28:19)*part);
    speed+=(int)(126*part*twoStep(ballet.beat+.5*(i==MATE)));
 }
 int vmax=370+(int)(part*640);
 a->dx=follow(a->dx,speed,37);a->dy=follow(a->dy,cap((vy-f->y)/(8-(int)(5*part)),-vmax,vmax),48+(int)(part*109));
 f->x+=dir*a->dx;f->y+=a->dy;f->tilt=follow(f->tilt,pitch?pitch:a->dy/4,12);
 f->beat=(f->beat+18+a->dx/22)&1023;a->age++;
}
static void followMother(void){
 Swim *a=swim+CALF;Fish *p=fish+CALF;
 if(sameFish(BIG,a->partner) && fish[BIG].kind==HUMPBACK){
    Fish m=fish[BIG];
    if(a->rest)a->rest--;
    if(!a->rest && !a->action && visible(CALF) && !pick(29))a->action=55+pick(60);
    int behind=a->interest+sn(a->phase+a->age*3)/14;
    int tx=m.x-m.dir*(Q(behind)-swim[BIG].dx*8);
    int ty=min(Q(178),m.y+Q(59))+sn(a->phase+a->age*7)*5;
    if(a->action){
       ty=Q(16);
       if(p->y<Q(24) || !--a->action){a->rest=122+pick(230);a->action=0;}
    }
    if(playingBallet() && !a->action)
       ty-=(int)(Q(18)*bowArc(ballet.beat-.33)*ballet.amount);
    swimTo(CALF,tx,ty,596,38,m.dir);
 }else{
    // The mother has left the field of view. Continue in the same direction.
    swimTo(CALF,p->x+p->dir*Q(52),Q(97),430,41,p->dir);
 }
}
static void flyPast(void){
 Fish *f=fish+SWIFT;Swim *a=swim+SWIFT;
 int burst=soloKick(SWIFT);
 int fast=a->speed+burst;
 int danger=bigNear(f->x,f->y,87);
 if(a->rest)a->rest--;
 if(!a->action && !a->rest && visible(SWIFT) && (danger || (burst>620 && !pick(42)))){
    a->action=1;a->dy=-880-pick(164);
 }
 int y=a->home+sn(a->phase+a->age*7)*6;
 if(a->action){
    // Water ends at the top of the window. Fold fins below it, coast
    // ballistically out of sight, then let water drag absorb the return.
    a->dy+=30;
    fast=max(1350,fast);
    if(f->y>=a->home && a->dy>0){a->action=0;a->rest=93+pick(160);a->dy/=3;}
 }else{
    passAhead(SWIFT,&fast,&y);
    a->dy=follow(a->dy,cap((cap(y,Q(15),Q(49))-f->y)/6,-490,490),75);
 }
 a->dx=follow(a->dx,fast,179);f->x+=a->dx*f->dir;f->y+=a->dy;
 f->tilt=follow(f->tilt,cap(a->dy/6,-124,124),25);
 f->beat=(f->beat+(f->y<0?5:45+a->dx/23))&1023;a->age++;
}
// A visit requires an available cleaner and a slowing, uncommitted client.
// Either can end the interaction. No animal is moved to a preset mark.
static void leaveClinic(void){
 hunter.cleaning=0;hunter.station=0;
 hunter.rest=max(hunter.rest,40);
 swim[CLEANER].rest=68+pick(100);
}
static int clinicVisit(int *aim,int *speed){
 Fish f=fish[BIG];
 int dist=(Q(bay.clinic)-lip(f).x)*f.dir/256;
 if(!hunter.station){
    if(hunter.served || !visible(CLEANER) || swim[CLEANER].rest ||
       dist>157 || dist<36 || hunter.target>=0 || hunter.hit || hunter.miss)return 0;
    hunter.served=1;
    int chance=f.kind==GROUPER?70:45;
    if(span>800)chance+=14;
    if(pick(100)>=chance)return 0;
    hunter.station=120+pick(77);hunter.cover=0;
 }
 if(!active(CLEANER) || dist<7 || dist>174 || !--hunter.station){
    leaveClinic();return 0;
 }
 *speed=cap((dist-32)*19,0,swim[BIG].speed);
 *aim=Q(103);
 if(!hunter.cleaning && ab(dist-32)<8 && ab(f.y-*aim)<Q(10) && swim[BIG].dx<85){
    hunter.cleaning=43+pick(57);
    hunter.station=hunter.cleaning+4;
 }
 if(hunter.cleaning){
    *speed=0;
    // A client that starts to move or loses its partner ends the visit.
    if(!visible(CLEANER) || swim[BIG].dx>190 || !--hunter.cleaning){
       leaveClinic();return 0;
    }
 }
 return 1;
}
static void cleanerTick(void){
 Swim *a=swim+CLEANER;
 int phase=a->phase+(a->age&2047)*12;
 int d=bay.heading,tx=Q(bay.clinic)+sn(phase/2)*19,ty=Q(108)+sn(phase)*14;
 int tending=hunter.cleaning && active(BIG);
 if(tending){
    Fish f=fish[BIG];Pt m=lip(f);
    d=-f.dir;
    // Nose reaches the client's lips. Brief forays along the gill cover.
    int near=ab(fish[CLEANER].x-m.x)<Q(34);
    if(!a->action && near && !pick(16))a->action=17+pick(17);
    int gill=pulse(a->action,0,6,12,24);
    tx=m.x+f.dir*(Q(24)-gill*34);
    ty=m.y+sn(phase*3)*4+gill*14;
    if(a->action)a->action--;
 }else{
    a->action=0;
    if(hunter.station && active(BIG))d=-fish[BIG].dir;
    else if(bigNear(tx,ty,43)){ty=Q(157);tx+=Q(16)*d;}
    else{
       if(!a->rest && !pick(77)){
          a->anchor=Q(bay.clinic+pick(59)-29);
          a->home=Q(89+pick(40));a->rest=60+pick(94);
       }
       tx=cap(a->anchor+sn(phase/2)*16,Q(33),Q(span-34));
       ty=(a->home==Q(155)?Q(110):a->home)+sn(phase)*13;
    }
 }
 swimTo(CLEANER,tx,ty,tending?636:343,76,d);
 a->hide=follow(a->hide,0,16);
}
static void moveVisitor(int i){
 switch(fish[i].kind){
 case WRASSE: cleanerTick();break;
 case CHROMIS: chromis(i);break;
 case DARTFISH: case SHRIMPGOBY: guardBurrow(i);break;
 case BUTTERFLY: moveButterfly(i);break;
 case FLYING: flyPast();break;
 case YOUNG_WHALE: followMother();break;
 default: moveSmall(i);break;
 }
}
