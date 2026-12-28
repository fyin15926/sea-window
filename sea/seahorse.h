// A single upright swimmer. Coordinates are in the front view of the prism.
// The crown follows the head. The dorsal fin beats independently. When
// tethered, the tail follows the same swaying Y as the kelp renderer.
typedef struct {
 int x,y,dir,vx,vy,age,rest,stay,anchor,hold,beat,nod,blink,puff,retreat,preyX,preyY,sip;
 U rng;
} Horse;
static Horse pony;
static int seaRoll(int bound){
 pony.rng+=0x9e3779b9u;
 return (int)(scramble(pony.rng)%(U)bound);
}
static void riseHorse(int first){
 int d=crab.x>Q(span/2)?1:-1;
 if(active(BIG))d=fish[BIG].x>Q(span/2)?1:-1;
 pony=(Horse){.rng=pony.rng,.dir=d,.x=(d>0?Q(first?45:-48):Q(span-1-(first?45:-48))),.y=Q(83)};
 pony.stay=164+seaRoll(151);
 pony.blink=50+seaRoll(80);pony.puff=21+seaRoll(58);
 pony.beat=seaRoll(1024);
}
static void beginHorse(U seed){
 pony.rng=seed^0xd33e8c2bu;riseHorse(1);
}
int call_horse(void){
 if(pony.rest){riseHorse(0);return 1;}
 if(pony.retreat)return 0;
 pony.nod=33;pony.puff=8;pony.stay=max(pony.stay,pony.age+90);
 return 1;
}
static int horseVisible(void){return !pony.rest && pony.x>Q(9) && pony.x<Q(span-10);}
static int horseShade(int x,int y){
 if(pony.rest)return 256;
 int dx=((x-pony.x)*pony.dir)>>8,dy=(y-pony.y)>>8;
 int d=max(ab(dx+2)-23,ab(dy)-54);
 d=min(d,max(ab(dx-21)-21,ab(dy+25)-14));
 return smooth((d+4)*19);
}
static Pt weedPoint(int base,int j,int phase,int lean){
 int a=(t&1023)*5-j*48+phase;
 return (Pt){Q(base)+j*lean+sn(a)*(j+1)+sn(8*(t&1023)-j*73)*j/2,Q(211-j*15)+sn(a+256)};
}
static Pt mooring(void){return pony.dir>0?weedPoint(23,5,0,-80):weedPoint(span-22,5,570,-202);}
static void horseTick(void){
 if(pony.rest){if(!--pony.rest)riseHorse(0);return;}
 if(pony.nod)pony.nod--;
 if(pony.sip)pony.sip--;
 if(pony.preyX){
    // A drifting speck has to reach the tip of the snout before suction.
    pony.preyX-=pony.dir*198;pony.preyY-=22;
    int range=(pony.preyX-pony.x)*pony.dir;
    if(range<Q(47) && range>Q(35) && ab(pony.preyY-pony.y+Q(21))<Q(8) && !pony.retreat)
       pony.sip=10;
    if(range<Q(28) || pony.sip || pony.retreat)pony.preyX=0;
 }else if(pony.anchor>180 && !pony.sip && !pony.retreat && !seaRoll(50)){
    pony.preyX=pony.x+pony.dir*Q(66+seaRoll(24));
    pony.preyY=pony.y-Q(20)+Q(seaRoll(7));
 }
 if(--pony.blink<0)pony.blink=78+seaRoll(138);
 pony.age++;pony.beat=(pony.beat+9)&1023;
 int d=pony.dir,phase=pony.beat;
 int danger=active(BIG) && distanceX(&fish[0],pony.x,pony.y)<46;
 if(pony.age>pony.stay || (danger && pony.age>40))pony.retreat=1;
 if(danger && pony.retreat)pony.hold=0;
 Pt knot=mooring();
 int x=knot.x+d*Q(16),y=knot.y-Q(46);
 // First hover just offshore, then grasp the weed tip until the current
 // or a large swimmer makes this side unattractive.
 if(pony.retreat){
    x=d>0?-Q(59):Q(span+58);y=Q(69)+sn(phase)*6;
 }else if(pony.age<74){
    x=(d>0?Q(49):Q(span-50))+sn(phase)*5;y=Q(79)+sn(phase+256)*7;
 }else{
    x+=sn(phase)*4;
    y+=sn(phase+50)*3;
    pony.hold=ab(x-pony.x)<Q(10) && ab(y-pony.y)<Q(8);
 }
 pony.anchor=follow(pony.anchor,pony.hold&&!pony.retreat?256:0,16);
 int speed=pony.retreat?(danger?668:372):pony.age<74?482:184;
 pony.vx=follow(pony.vx,cap((x-pony.x)/10,-speed,speed),46);
 pony.vy=follow(pony.vy,cap((y-pony.y)/9,-284,284),29);
 pony.x+=pony.vx;pony.y+=pony.vy;
 if(pony.retreat && (pony.x<-Q(51)||pony.x>Q(span+50))){
    pony.rest=154+seaRoll(223);pony.anchor=0;
 }
}
static void horseGlyph(int x,int y,int ch,int size,U c){
 int bend=sn(pony.beat+120)*3;
 int end=impulse(y,19,46);
 int tuck=pulse(pony.nod,0,12,20,34);
 int bow=impulse(-y,8,35);
 int px=pony.x+pony.dir*(Q(x)+mul(bend,bow));
 int py=pony.y+Q(y)+mul(tuck*(4+max(0,x)/6),bow);
 int lunge=pulse(pony.sip,0,6,7,11);
 px+=pony.dir*mul(lunge*9,bow);
 py-=mul(lunge*2,bow);
 if(playingBallet() && !pony.retreat && !pony.sip){
    // Rotate the head about the neck, keep the curled tail tied to the Y.
    double q=ballet.beat-.22*pony.dir;
    double up=bowArc(q),bend=twoStep(q*.5);
    double gain=ballet.amount*(1-mul(end,pony.anchor)/256.)*(.6+.4*ballet.solo);
    double nod=.19*(up-.48)*gain;
    px+=(int)(256*gain*(11*bend-5*(1-up)))+(int)(256*nod*(y+12))*pony.dir;
    py+=(int)(256*gain*(7-17*up))-(int)(256*nod*x);
    if(y<-19 && up>.55)c=mix(c,PEARL,(int)(gain*up*87));
 }
 int tail=mul(end,pony.anchor);
 if(end){
   Pt knot=mooring();
   px+=mul(end,sn(pony.beat-190)*4);
   px=lerp(px,knot.x+Q(x-2)*pony.dir,tail);
   py=lerp(py,knot.y+Q(y-45),tail);
 }
 // Large visitors pass in the foreground as the seahorse retreats.
 if(active(BIG)){
   int gap=distanceX(fish,px,py);
   c=fade(c,smooth((gap+1)*21));
 }
 label(px,py,ch,size,c,pony.dir);
}
static void drawHorse(void){
 if(pony.rest)return;
 if(pony.preyX)type(pony.preyX,pony.preyY,'+',0,ICE);
 // A coronet, inclined tubular muzzle and a high arc behind the eye.
 horseGlyph(-7,-49,'w',1,ROSE);
 horseGlyph(-16,-39,'/',1,HONEY);
 horseGlyph(4,-42,'_',1,GOLD);
 horseGlyph(15,-35,92,0,LEMON);
 horseGlyph(-20,-27,'(',1,FLAME);
 horseGlyph(-9,-30,'.',1,HONEY);
 int singing=playingBallet() && !pony.retreat && !pony.sip && singAt(pony.x/256.)>.66;
 horseGlyph(3,-31,pony.blink<4?'-':pony.nod>18 || singing?'^':'O',1,PEARL);
 horseGlyph(16,-25,'=',1,GOLD);
 horseGlyph(27,-23,'=',1,LEMON);
 horseGlyph(37,-21,pony.sip>4 || singing?'O':'o',singing, singing?PEARL:HONEY);
 horseGlyph(4,-19,'_',1,LEMON);
 horseGlyph(-14,-15,92,1,HONEY);
 horseGlyph(-3,-10,'(',1,GOLD);
 // Flickering dorsal fin, coral spines and luminous belly rings.
 int fin=sn((t&1023)*94)/89;
 horseGlyph(-20,-11,'.',0,PINK);
 horseGlyph(-14,0,'(',1,FLAME);
 horseGlyph(-26+fin,2,'~',1,PINK);
 horseGlyph(-24+fin,10,'~',0,ROSE);
 horseGlyph(-15,14,'(',1,HONEY);
 horseGlyph(6,-4,92,1,LEMON);
 horseGlyph(13,9,')',2,LEMON);
 horseGlyph(-1,3,'=',1,GOLD);
 horseGlyph(-1,14,'=',1,GOLD);
 horseGlyph(6,21,'/',1,GOLD);
 horseGlyph(-11,26,92,1,FLAME);
 horseGlyph(-16,24,'.',0,PINK);
 horseGlyph(-14,37,'(',1,HONEY);
 horseGlyph(-10,48,92,0,GOLD);
 horseGlyph(-4,52,'-',0,GOLD);
 horseGlyph(3,43,'@',2,LEMON);
}
