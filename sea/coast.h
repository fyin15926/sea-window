#include "crab_looks.h"
// All scenery is drawn behind the residents. Fade locally so food, fins and
// claws stay readable, including when the crab crosses a dense patch.
static void reef(int x,int y,int ch,int size,U color){
 if(tide.scan || x<-Q(9)||x>Q(span+9))return;
 int dist=max(ab(x-crab.x)/256-36, (crab.y-y)/256-(lookID==CLASSIC?19:30));
 int light=28+mul(228,smooth(dist*14));
 if(crab.mode==SNAP || crab.mode==CARRY)
    light=min(light,32+mul(224,smooth((max(ab(x-crab.tip.x),ab(y-crab.tip.y))/256-10)*19)));
 light=mul(light,horseShade(x,y));
 light=mul(light,visibility(N,x,y,size?7:5));

 if(light>12)type(x,y,ch,size,fade(color,light));
}
#include "kelp_draw.h"
static void bed(int x,int fromBottom,int ch,int size,U color){
 reef(Q(x),Q(216-fromBottom),ch,size,color);
}
// Same ordering as the five tall specimens in the field guide.
enum {TIDE, LIME, DEEP, FERN, LAGOON};
// Original blades grow from their fixed roots. A new glyph enters at the
// bottom of the moving tip. The seahorse keeps its exact Y attachment.
static void stalk(int base,int n,int phase,int lean,int variety){
 int rest=15*(n-1);
 if(collecting(base,rest))return;
 double amount=0,wave=0,extension=0,sway=0,reply=0,glow=0;
 int natural=n;
 int blend=kelpMix();
 if(blend){
    ReedBand band=reedAt(base);
    int knot=(base==23 && pony.dir>0) || (base==span-22 && pony.dir<0);
    if(knot && !pony.rest)blend=mul(blend,256-smooth(pony.anchor*2));
    double mixIn=blend/256.;
    wave=tide.on?passingWave(base)*mixIn:0;
    amount=mixIn*band.power/255.;
    glow=mixIn*band.peak/255.;
    if(playingBallet()){
       sway=coastSway(base)*mixIn;
       reply=singAt(base)*mixIn;
    }
    int height=singingHeight(rest,band.power);
    extension=mixIn*(height-rest)/15.;
    n=max(2,n+(int)round(extension));
 }

 static const U tones[][2]={
   {0x006c69,0x34ffb1},{0x006d69,0xc4ff53},{0x062b57,0x009fae},
   {0x005355,0x50ed86},{0x144386,0x30eae5}
 };
 for(int j=0;j<n;j++){
    Pt pt=weedPoint(base,j,phase,lean);
    if(blend){
       double a=(double)j/(n-1);
       // Keep the first stem fixed and interpolate height between characters.
       double rise=fmax(9.,15*(natural-1+extension));
       pt.y-=(int)(Q(1)*a*(rise-15*(n-1)));
       // A bend travels up the blade. Use relative height so a new
       // segment never jumps ahead of the travelling wave.
       double curl=sin(tide.glide*2.4+phase*.006-a*1.65)*6+wave*7*tide.beatSide;
       double bend=norm((j-4.)/6)*amount;
       pt.x=(int)(pt.x+bend*(Q(base)-pt.x)*.62+Q(1)*curl*a*(amount*.74+glow*.26));
       pt.x=cap(pt.x,Q(4),Q(span-5));
    }
    if(sway || reply){
       double u=(double)j/(n-1);
       double arc=sway*(.6*u+.4*u*u);
       double tilt=base<31?.58:base>span-31?.42:1;
       double back=norm((n-2.)/6)*tilt;
       pt.x+=Q(1)*(arc*19*back+reply*4*u*twoStep(ballet.beat-.28*u));
       pt.x=cap(pt.x,Q(4),Q(span-5));
       pt.y+=Q(1)*u*arc*arc*5;
    }
    int tip=j==n-1,side=(j&1)?1:-1;
    int ch=tip?'u':side>0?'(':')';
    if(variety==LAGOON)ch=j%2?'o':'O';
    if(variety==DEEP)ch=tip?'u':j%3?'S':'|';
    if(variety==LIME)ch=tip?39:'|';
    U color=mix(tones[variety][0],tones[variety][1],256*(j+1)/n);
    if(amount>0 || wave>0 || glow>0){
       double a=(j+1.)/n;
       // A flash races from root to tip on a kick, then the tip holds its peak.
       double ring=norm(1-fabs(tide.hitAge*3.8-a)*3.6)*tide.sound.hit;
       color=mix(color,tones[variety][1],(int)(117*amount+69*wave));
       color=mix(color,variety==LIME||variety==FERN?LEMON:ICE,
                 (int)(150*norm(wave*.73+ring+amount*(tip?.82:.13))));
       if(tip)color=mix(color,variety==LIME?LEMON:ICE,(int)(glow*88));
    }
    if(tip && reply>.21)color=mix(color,PEARL,(int)(108*norm(reply)));
    if(variety==FERN){
       ch=tip?'Y':'|';
       if(!tip && j)for(int d=-1;d<=1;d+=2)
          blade(pt.x+d*Q(6),pt.y-Q(3),d>0?'/':92,0,color);
    }
    if(variety==LAGOON && j%3==1)
       blade(pt.x+side*Q(9),pt.y-Q(6),'o',0,color);
    if(variety==TIDE && tip)ch='Y'; // The seahorse wraps around the paired blades.
    blade(pt.x,pt.y,ch,1,color);
 }
}
// Loose angular fragments form ledges, with bright top edges and blue shade.
static void stone(int x,int s){
 int h=6+s*5;
 U waterline=s?0x5599b1:0x3a8fb0;
 bed(x-h,4,'/',s,0x27759c);bed(x+h,4,92,s,0x27528f);
 bed(x,h,'_',s,waterline);
 if(s)bed(x,3,'~',0,0x264c7b);
}
static void gravel(int x,int width,U seed){
 for(int i=0,u=0;u<width;i++){
    U r=scramble(seed+i*97);
    bed(x+u,2+r%6,".,o.'~"[(r>>4)%6],0,(U[]){0x196279,0x304d8a,0x16768b,0x448890}[(r>>10)&3]);
    u+=7+(r>>12)%13;
 }
}
static void shoot(int x,int h,int phase,int hue){
 int rest=8+h;
 if(collecting(x,rest))return;
 int blend=kelpMix();
 ReedBand band=reedAt(x);
 double level=blend/256.*band.power/255.;
 if(blend){
    // Paired shoots keep their fork and stay low beside the stones.
    double lift=blend/256.*(singingHeight(rest,band.power)-rest);
    int count=max(0,(int)round(lift/12));
    for(int j=0;j<count;j++){
       double f=(double)(j+1)/(count+1);
       int cx=Q(x)+(int)(Q(4)*f*sin(tide.glide*2+f*3+phase));
       int cy=Q(207)-(int)(Q(1)*f*lift);
       U v=mix(hue?0x00b7a4:0x41be75,hue?0x53ffdd:0xc1ee63,(int)(f*226));
       blade(cx,cy,j%2?'(':')',0,v);
    }
    h=max(1,h+(int)round(lift));
 }
 int drift=sn((t&1023)*6+phase);
 U a=hue?0x00b7a4:0x41be75,b=hue?0x36fada:0xc1ee63;
 if(level>0)b=mix(b,ICE,(int)(level*122));
 for(int d=-1;d<=1;d+=2){
    blade(Q(x+5*d)+drift,Q(210),d>0?'/':92,0,a);
    blade(Q(x+8*d)+drift*2,Q(203-h), '0',0,b);
 }
 if(h>1)blade(Q(x)+drift*2,Q(196)-Q(max(0,h-2)),'o',0,b);
}
// Coral arms split into uneven forks with tiny luminous polyps.
static void coral(int x,int height,int mirror,int violet,int phase){
 if(tide.scan)return;
 double volume=tide.on?spectrum((double)x/span,.025,0):0;
 double accent=tide.on?passingWave(x):0;
 int extra=(int)round((violet?3:4)*volume);
 height+=extra;
 U foot=violet?0x602ab1:0x9a284e,mid=violet?0xbe64ff:0xff5364;
 U top=violet?0xff96ee:0xffab72;
 if(volume>0 || accent>0){
    mid=mix(mid,top,(int)(111*accent));
    top=mix(top,PEARL,(int)(138*volume));
    foot=mix(foot,mid,(int)(72*volume));
 }
 for(int j=0;j<height;j++){
    int base=6+j*12;
    if(!violet){
       for(int d=-1;d<=1;d+=2){
          int last=height-(d==mirror?1:2);
          if(j<last)bed(x+d*14,base,j==last-1?'^':j?'|':d>0?'/':92,1,mix(mid,top,min(j*48,246)));
       }
       bed(x,base,j==height-1?'^':'|',1,mix(foot,mid,(j+1)*256/height));
       continue;
    }
    bed(x,base,j==height-1?'Y':j%2?'(':')',1,mix(foot,mid,(j+1)*256/height));
    if(j<1 || j==height-1)continue;
    int d=(j%2?1:-1)*mirror;
    bed(x+d*8,base+3,d>0?'/':92,0,mid);
    bed(x+d*15,base+11,'Y',1,mix(mid,top,150));
    if(j==1 && height>3){
       bed(x+d*24,base+15,d>0?'/':92,0,mid);
       bed(x+d*30,base+24,'Y',0,top);
    }
 }
 for(int d=-1;d<=1;d+=2){
    int glint=185+sn((t&1023)*9+phase+339*d)/4;
    bed(x+d*5,height*12+4,'o',0,fade(top,glint));
 }
}
static void starfish(int x,int phase){
 if(tide.on && !tide.scan){
    double ring=passingWave(x);
    for(int j=-1;j<=1;j++){
       int lift=(int)(31*ring);
       if(lift>0)bed(x+j*(8+lift/3),24+lift-j*j*7,j==0?'*':'+',0,fade(LEMON,(int)(ring*251)));
    }
 }
 U gold=mix(0xff723a,0xffcb46,128+sn((t&1023)*4+phase)/3);
 bed(x,11,'*',1,0xffb238);
 bed(x,19,'^',1,gold);
 bed(x-10,13,'<',0,gold);bed(x+10,13,'>',0,gold);
 bed(x-6,5,'v',0,0xff763a);bed(x+6,5,'v',0,0xff763a);
 bed(x,11,'.',0,0xffef94);
}
// The two valves move together. A large visitor or a passing crab makes
// the shell close, then uncover its pearl as the water settles.
static void shellChoir(int x,int lift,int open);
static void oyster(int x,U seed){
 if(tide.scan)return;
 int u=(t%761+seed%761)%761;
 int open=shellOpen(x,seed);
 int lift=Q(14)*open/256;
 if(playingBallet() && open>80 && !(crab.mode==PROBE && crab.shell==x)){
    double voice=singAt(x);
    lift+=open*(13*voice-4*ballet.amount);
 }
 U rim=0xff99c9,shade=0xde5a9c;
 if(tide.on && open>84){
    double k=spectrum((double)x/span,.025,0)*open/256.;
    rim=mix(rim,PEARL,(int)(k*178));shade=mix(shade,rim,(int)(k*133));
    for(int j=0;j<6;j++){
       double alpha=norm(k*6-j);
       if(alpha<=0)break;
       int wobble=(int)(sin(j*1.5+tide.glide*3+x)*Q(4));
       reef(Q(x)+wobble,Q(157-13*j),j%3==0?'o':j%3==1?'.':'+',j%3==0,
            fade(j%2?PINK:ICE,(int)(216*alpha)));
    }
 }
 bed(x,5,'_',1,shade);
 for(int d=-1;d<=1;d+=2){
    bed(x+d*12,8,d<0?92:'/',1,shade);
    bed(x+d*5,8,d<0?92:'/',0,0xff8da9);
    reef(Q(x+d*16),Q(200)-lift,d<0?'(' : ')',0,rim);
    reef(Q(x+d*8),Q(199)-lift,d<0?92:'/',0,0xff649a);
    reef(Q(x+d*10),Q(192)-lift,'^',0,rim);
 }
 reef(Q(x),Q(198)-lift,'|',0,0xff817e);
 reef(Q(x),Q(190)-lift,'^',1,0xffc9bf);
 if(open>84){
    int y=Q(202)-lift/3;
    int singing=playingBallet() && singAt(x)>.56;
    reef(Q(x),y,'O',singing?2:1,fade(singing?PEARL:0xfff3df,open));
    if(open>215 && u>360 && u<388)reef(Q(x+6),y-Q(6),'+',0,0xfaffff);
 }
 if(playingBallet())shellChoir(x,lift,open);
 if(open>230 && u>258 && u<350){
    int a=u-258;
    reef(Q(x)+sn(a*22)*4,Q(171)-a*184,a>46?'o':'.',0,fade(0x77eaff,pulse(a,0,8,60,92)));
 }
}
// Mix open valleys and high canopies. Positions depend only on the seed
// and distance along the coast, never on the simulation's random stream.
static void garden(void){
 int phase=oceanSeed&1023;
 // These two blade tips are the exact anchors used by the seahorse.
 stalk(6,4,65,125,DEEP);stalk(23,6,0,-80,TIDE);
 stalk(42,3,90,72,LIME);
 stalk(span-22,6,570,-202,TIDE);stalk(span-7,4,520,-13,LAGOON);
 if(span>=365){
    stalk(58,7,112,290,FERN);stalk(79,4,151,367,LAGOON);
    shoot(99,1,phase,0);oyster(firstPool(),oceanSeed);
    stalk(span-44,8,530,-250,DEEP);stalk(span-62,4,468,-370,LIME);
    stone(span-86,1);shoot(span-103,1,phase,1);
 }
 if(span<365){
    stone(span-49,1);coral(bay.coral,4,-1,0,phase);
    if(firstPool())oyster(firstPool(),oceanSeed);
    else starfish(67,phase);
    return;
 }
 int x=161;
 for(int i=0;x<span-137;i++){
    Patch patch=patchAt(x,i);
    U r=patch.seed;
    int k=patch.kind,dir=(r&1)?1:-1,p=(r>>9)&1023;
    int left=span-116-x;
    if(k<0){
       if(left>37)shoot(x+9,2,p,0);
       else gravel(x,16,r);
       break;
    }
    if(k==0){
       stone(x-2,0);coral(x+24,4+(r%2),1,0,p);
       if(left>84){shoot(x+67,2,p,1);gravel(x+78,23,r);}
    }else if(k==1 || k==5){
       int count=patch.count;
       for(int j=0;j<count;j++){
          int index=dir>0?j:count-1-j;
          int h=(int[]){2,4,8,6,5,3,4,2,2}[index];
          int kind=(int[]){LIME,DEEP,FERN,TIDE,LAGOON,DEEP,LIME,TIDE,DEEP}[index];
          if(k==5){h=(int[]){2,3,6,4,2}[index];kind=(int[]){TIDE,LIME,LAGOON,TIDE,DEEP}[index];}
          stalk(x+j*18,h,p+j*33,(j-3)*88,kind);
       }
       x+=count*18;
       if(left>count*18+61){
          stone(x+4,1);
          if(k==5 || (i>1 && dir<0)){
             shoot(x+33,1,p,0);
             if(left>count*18+112)gravel(x+59,45,r);
          }else{
             stone(x+28,0);starfish(x+49,p);
             if(left>count*18+128)gravel(x+71,46,r);
          }
       }
       if(patch.shell)oyster(patch.shell,r);
    }else if(k==2){
       shoot(x,1,p,0);oyster(patch.shell,r);
       if(left>97){stone(x+66,1);stalk(x+88,3,p,182,TIDE);}
    }else if(k==3){
       gravel(x-36,31,r);shoot(x+4,2,p,1);
       if(left>80){
          stalk(x+25,3,p,-101,LAGOON);stalk(x+45,5,p+55,-256,LIME);
          stalk(x+61,2,p+128,87,TIDE);
       }
    }else if(k==4){
       stone(x,1);coral(x+36,5,-1,1,p);
       if(left>94)coral(x+73,3,1,0,p+133);
       if(left>126)gravel(x+96,28,r);
    }else{
       starfish(x,p);gravel(x+20,46,r);
       if(left>85)shoot(x+77,2,p,0);
    }
    x=patch.next;
 }
}
static void pearl(Pt p,int u){
 if(u<0 || u>=84)return;
 int first=u<=29;
 int x=p.x+lerp(first?0:Q(36),first?Q(36):-Q(36),first?impulse(u,0,29):impulse(u,29,65));
 int arc=first?sn(512*u/29)*17:sn(512*min(36,u-29)/36)*25;
 int y=p.y-Q(33)-arc+Q(15)*(14-min(14,u))/14;
 if(u<65){
   type(x,y,u<14?'o':'O',u<7?0:1,u<14?SKY:POOL);
   if(u>14)type(x-Q(2),y-Q(2),'.',0,ICE);
 }else{
   int dt=u-65;
   for(int i=0;i<6;i++)type(x+sn(i*171)*(7+dt),y+sn(i*171+256)*(7+dt)-dt*122,
                             i&1?'.':'+',0,fade(i%2?MINT:SKY,255-dt*14));
 }
}
static void snackFish(void){
 Fish f=crab.prize;int u=crab.age;
 int tuck=impulse(u,12,32);
 int x=lerp(crab.tip.x,crab.x,tuck);
 int y=lerp(crab.tip.y-Q(8),crab.y+Q(6),tuck);
 for(int j=0;j<4;j++){
   int dx=(2*j-3)*(Q(5)-tuck*3);
   int k=256-impulse(u,23+j,29+j);
   U tint=palette[f.palette][j==2?4:j?2:1];
   if(j==0)tint=f.kind==DARTFISH?ROSE:f.kind==CHROMIS?SKY:GOLD;
   label(x+dx*f.dir,y+sn(u*65+j*125)*2,"><o>"[j],0,fade(tint,k),f.dir);
 }
}
static void heart(int x,int y,int age){
 int a=cap(min(age*51,(26-age)*28),0,256);
 y-=age*220;x+=sn(age*28)*2;
 type(x-Q(6),y,'<',1,fade(ROSE,a));type(x+Q(6),y,'3',1,fade(PINK,a));
}
// Sand falls back in small arcs from the side that actually scooped it.
static void spray(void){
 for(int i=0;i<crab.scoops;i++){
    int u=crab.age-i*21-10;
    if(u<0 || u>18)continue;
    int side=diggingSide(i);
    for(int j=0;j<6;j++){
       int age=u-j%3;
       if(age<0)continue;
       int x=crab.x+side*(Q(36)+age*(210+37*j));
       int y=Q(201)-age*(985-87*j)+age*age*56;
       if(y<Q(215))type(x,y,j%3?',':'.',0,fade(j&1?GOLD:PEARL,224-age*10));
    }
 }
}
static void drawCrab(void){
 int x=crab.x,y=crab.y,scared=crab.scared,joy=crab.joy,age=crab.age,stage=sizeBonus();
 int asleep=crab.mode==NAP;
 int blink=crab.blink<4 || scared>190;
 if(crab.mode==DIG)spray();
 if(asleep){
    for(int j=0;j<2;j++){
       int u=(age+19*j)%39;
       int xx=x-Q(8)+sn(11*u)*12-crab.peek*Q(10);
       type(xx,y-Q(lookID==CLASSIC?18:28)-u*189,j?'Z':'z',j,fade(j?SKY:ICE,pulse(u,0,6,30,39)));
    }
 }
 for(int s=-1;s<=1;s+=2){
   Pt end=clawAt(s),base=shoulder(s);
   if(playingBallet())conductClaw(s,&end);
   else{
      int beatLift=clawAccent(s);
      end.y-=beatLift;end.x+=s*beatLift/6;
   }
   int action=crab.arm==s && (crab.mode==SNAP || crab.mode==CARRY || crab.mode==MISSED);
   if(lookID!=CLASSIC){
      drawCrabSide(s,end);
      continue;
   }
   int pieces=1+max(ab(base.x-end.x),ab(base.y-end.y))/Q(16);
   for(int j=1;j<=pieces;j++){
      int u=j*256/(pieces+1);
      int xx=lerp(base.x,end.x,u)+s*sn(u*2)*3,yy=lerp(base.y,end.y,u);
      type(xx,yy,s<0?92:'/',0,j==1?HONEY:FLAME);
   }
   int shut=action && (crab.mode==CARRY || (crab.mode==MISSED && age<6));
   int wash=crab.mode==GROOM && washTime(s)>=6 && washTime(s)<25;
   int dig=crab.mode==DIG && scoopTime(s)>=8 && scoopTime(s)<16;
   int tap=crab.mode==PROBE && s==crab.arm && age>=10 && age<=TAP+4;
   shut|=wash || dig || tap || (crab.mode==BECKON && foodLeft<=0 && s==crab.arm);
   int small=asleep || scared>94 || wash || dig || tap || (crab.mode==CARRY && age>19);
   type(end.x,end.y,shut?'v':'V',small?1:2,action?GOLD:stage>=2?HONEY:0xff4535);
   if(stage>0 && !scared && !action && !shut)type(end.x+s*Q(6),end.y-Q(9),'.',0,LEMON);
   type(x+s*Q(16+stage),y,s<0?'(':')',2,stage==3?GOLD:FLAME);
   if(crabKick(s)>.62)blink=0;
   int eye=crabDancing()>.55 && bowArc(ballet.beat)>.67?'^':blink?'-':joy?'^':'o';
   if(asleep)eye=crab.peek==s?'o':'-';
   int lift=0;
   if(wash)eye='-';
   if(crab.mode==PROBE && recoil()>50)eye='O';
   if(crab.mode==HIDE && crab.peek==s){eye='o';lift=Q(5);}
   if(crab.mode==BECKON && foodLeft>0)lift=Q(2);
   if(crab.mode==ROBBED && age<12)eye='O';
   type(x+s*Q(7)+crab.eyes,y-Q(6)+scared*2-lift,eye,1,PEARL);
   for(int j=0;j<2;j++){
     int step=sn(crab.stride+j*512+s*163)*min(3,ab(crab.dx)/86);
     int foot=x+s*Q(13+11*j)+step,fy=y+Q(12)+step/2-crab.duck*5;
     stepFeet(s,j,&foot,&fy);
     type(foot,fy,s<0?'/':92,0,j?FLAME:HONEY);
   }
 }
 int open=(crab.mode==PROBE && recoil()>40) || (crab.mode==ROBBED && age<15) ||
          (crab.mode==BECKON && foodLeft<=0) || (asleep && sn((t&1023)*18)>130) || crab.mode==SNAP || (crab.mode==CARRY&&age>18) || (crab.mode==PLAY&&age<11);
 if(crabDancing()>.36 && (bowArc(ballet.beat+.05)>.48 || voiceOf(SINGER_CRAB)>.4))open=1;
 if(clap()>.83){
    type(x,y-Q(59),'*',1,LEMON);
    for(int s=-1;s<=1;s+=2)type(x+s*Q(14),y-Q(56),s<0?92:'/',0,PEARL);
 }
 if(lookID!=CLASSIC)drawCrabMouth(open);
 else type(x,y+Q(6),open?'o':scared>180?'-':'w',1,open?LEMON:0xff815a);
 if(crab.mode==PLAY)pearl((Pt){x,y},age);
 if(crab.mode==CARRY)snackFish();
 if(crab.surprise && crab.mode!=HIDE && crab.surprise>4)
    type(x-crab.arm*Q(18),y-Q(lookID==CLASSIC?22:36)-(20-crab.surprise)*145,'!',1,fade(LEMON,(crab.surprise-4)*23));
 if(crab.mode==PROBE && age>=TAP && age<TAP+17)
    type(x-crab.arm*Q(14),y-Q(lookID==CLASSIC?27:38)-(age-TAP)*116,'!',1,fade(LEMON,pulse(age-TAP,0,3,10,17)));
 if(crab.mode==ROBBED)type(x,y-Q(lookID==CLASSIC?25:37)-age*93,'?',1,fade(ROSE,pulse(age,0,4,22,34)));
 if(crab.mode==MISSED)type(x,y-Q(23)-age*135,'?',1,fade(GOLD,pulse(age,0,4,15,23)));
 if(crab.mode==HIDE && age<17)type(x,y-Q(33)-age*122,'!',1,fade(ROSE,pulse(age,0,4,10,17)));
 if(joy)heart(x,y-Q(lookID==CLASSIC?22:36),26-joy);
}
static void reactions(void){
 for(int i=LOW;i<N;i++)if(visible(i) && swim[i].alert && (hunter.target==i || crab.target==i)){
    type(fish[i].x,fish[i].y-Q(16),'!',1,fade(LEMON,min(256,swim[i].alert*61)));
 }
 if(active(0) && hunter.miss){
    Fish a=fish[0];
    type(a.x+a.dir*Q(39),a.y-Q(30)+sn(hunter.miss*19)*2,'?',2,fade(LEMON,pulse(hunter.miss,0,6,18,24)));
 }
}
// The antenna touches the watchman's tail. The shrimp ducks first.
static void burrows(void){
 if(active(DART))stone(bay.hole,0);
 if(!active(GUARD))return;
 int x=Q(bay.sand),u=bay.shrimp;
 stone(bay.sand,1);
 if(u<8)return;
 int py=Q(204)-u*9,dx=sn((t&1023)*19)*3;
 reef(x-Q(9)+dx,py,')',0,fade(ROSE,u));
 reef(x+dx,py,'o',0,fade(PEARL,u));
 reef(x+Q(9)+dx,py+sn((t&1023)*36)*2,'>',0,fade(HONEY,u));
 reef(x+Q(8),py-Q(8),'/',0,fade(PINK,u));
 reef(x+Q(16),py-Q(12),'~',0,fade(ROSE,u));
 if(dx>0)reef(x+Q(17)+dx,py+Q(9),',',0,fade(GOLD,u));
}
