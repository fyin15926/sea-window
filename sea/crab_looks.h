// Species share a resident identity and contact geometry.
// Animation is driven by the same stimuli as the hunt, without rolling the
// simulation's random stream during a draw or opening a menu.
typedef struct {
 U shell,leg,claw,tip,eye;
 int width,socket,height;
} Shell;
static const Shell looks[CLASSIC]={
 [RED_CLAW]={0xff6044,HONEY,0xff382d,GOLD,PEARL,16,8,13},
 [FIDDLER]={0xc484ff,0x846cff,0xff9134,LEMON,ICE,14,7,16},
 [SWIMMER]={POOL,0x388bff,0x41b9ff,ICE,MINT,18,12,10},
 [GHOST]={0xffdc91,0xfca556,PEARL,LEMON,WHITE,15,9,20},
 [BOXER]={0xff7da6,0xff9d80,0xff447f,0xff9ded,PEARL,14,8,12}
};
static void watchReef(void){
 for(int j=0;j<2;j++){
    int s=2*j-1;
    int aim=crab.eyes,reach=256;
    int peek=crab.peek==s;
    if(crab.mode==NAP || crab.mode==HIDE){
       reach=peek?224:0;
       aim=peek?s*Q(3):0;
    }else if(crab.mode==GROOM && washTime(s)>=0){
       reach-=mul(220,pulse(washTime(s),0,7,22,30));
       aim=s*Q(2);
    }else if((crab.mode==AIM || crab.mode==SNAP) && sameFish(crab.target,crab.id)){
       aim=cap((fish[crab.target].x-crab.x-s*Q(9))/8,-Q(5),Q(5));
       reach=298;
    }else if(crab.mode==BECKON && foodLeft>0){
       aim=cap((goal.x-crab.x-s*Q(8))/7,-Q(5),Q(5));reach=300;
    }else if(crab.mode==ROAM){
       // Watch each flank separately. Only a nearby passing fish draws an eye.
       int near=100;
       aim+=sn((t&1023)*(j?4:5)+s*227)*2;
       for(int i=LOW;i<N;i++)if(visible(i)){
          int dx=s*(fish[i].x-crab.x)/256,dy=(crab.y-fish[i].y)/256;
          if(dx<0 || dy<0 || dx+dy>=near)continue;
          near=dx+dy;aim=s*cap(Q(dx-8)/8,-Q(1),Q(5));reach=281;
       }
    }else if(crab.mode==PROBE && recoil()>50)reach=310;
    crab.extension[j]=follow(crab.extension[j],reach,reach<crab.extension[j]?53:33);
    crab.gaze[j]=follow(crab.gaze[j],aim,j?87:76);
 }
}
static void drawStalk(int s,Shell c){
 int j=s>0,h=crab.extension[j],x=crab.x+Q(c.socket)*s,y=crab.y-Q(5);
 int tilt=crab.gaze[j]+s*Q(lookID==GHOST?1:2);
 int tx=x+mul(tilt,h),ty=y-h*c.height;
 if(h>88){
    int join=lookID==GHOST?5:3;
    stalkGlyph(x/256.,y/256.,tx/256.,min(y-Q(2),ty+Q(join))/256.,c.leg);
 }
 if(h<83){type(x,y,'-',0,c.eye);return;}
 int surprised=(crab.mode==PROBE && recoil()>50) || (crab.mode==ROBBED && crab.age<12);
 int smile=crabDancing()>.52 && bowArc(ballet.beat-.02)>.65;
 int eye=smile?'^':surprised?'O':crab.joy?'^':lookID==GHOST?'0':'o';
 type(tx,ty,eye,h<148?0:1,c.eye);
}
static void claws(int s,Pt end,Shell c,int shut,int small){
 int x=end.x,y=end.y;
 int moving=crab.mode==ROAM||crab.mode==WAVE||crab.mode==AIM;
 if(lookID==FIDDLER && s>0 && !small && !shut){
    // One oversized, curved claw. Keep the opening on the capture point.
    type(x-Q(1),y+Q(3),'u',2,FLAME);
    type(x+Q(4),y-Q(5),')',2,GOLD);
    type(x-Q(5),y-Q(12),'-',1,LEMON);
    type(x-Q(7),y-Q(2),'>',1,HONEY);
 }else if(lookID==BOXER && !small && !shut){
    int sway=sn((t&1023)*18+s*103)*2;
    type(x,y+Q(3),'v',1,c.claw);
    type(x-Q(6),y-Q(3)+sway,'*',0,c.tip);
    type(x+Q(6),y-Q(3)-sway,'*',0,c.tip);
    type(x+sway,y-Q(9),'*',0,ICE);
 }else{
    int size=small || lookID==FIDDLER || lookID==BOXER?1:2;
    int ch=shut?'v':lookID==SWIMMER?'Y':'V';
    type(x,y,ch,size,shut?c.tip:c.claw);
    if(lookID==BOXER && crab.mode!=GROOM && !shut)type(x,y-Q(6),'*',0,c.tip);
    if(!small && !shut && moving && sizeBonus())
       type(x+s*Q(6),y-Q(9),'.',0,c.tip);
 }
}
static void drawCrabSide(int s,Pt end){
 Shell c=looks[lookID];
 int x=crab.x,y=crab.y,age=crab.age;
 int action=crab.arm==s && (crab.mode==SNAP||crab.mode==CARRY||crab.mode==MISSED);
 int wash=crab.mode==GROOM && washTime(s)>=6 && washTime(s)<25;
 int shut=(action && (crab.mode==CARRY || (crab.mode==MISSED && age<6))) ||
    wash || (crab.mode==DIG && scoopTime(s)>=8 && scoopTime(s)<16) ||
    (crab.mode==PROBE && s==crab.arm && age>=10 && age<=TAP+4) ||
    (crab.mode==BECKON && foodLeft<=0 && s==crab.arm);
 int small=crab.mode==NAP || crab.scared>94 || shut || (crab.mode==CARRY && age>19);
 int width=c.width+sizeBonus();
 if(!life.routine && !action && !small && (crab.mode==ROAM || crab.mode==WAVE || crab.mode==AIM)){
    if(lookID==FIDDLER)end.y-=s>0?Q(8)+sn((t&1023)*11)*3:-Q(6);
    if(lookID==BOXER)end.y+=sn((t&1023)*17+s*205)*4;
    if(lookID==GHOST)end.y+=Q(4);
 }
 if(crab.mode==HIDE && lookID!=BOXER){
    // Keep the tucked claws in front of the shell, away from the eye sockets.
    end.x=x+s*max(ab(end.x-x),Q(width+9));
    end.y-=crab.duck*6;
 }
 if(wash){
    end.x=x+s*(Q(c.socket+5)+sn(age*97)*2);
    end.y=y-Q(11)+sn(age*117)*2;
 }
 if(lookID==BOXER && crab.mode==HIDE)small=0;
 if(lookID==FIDDLER && s>0 && life.routine==SIGNAL)small=0;
 int u=x+s*Q(width);
 int pieces=1+max(ab(u-end.x),ab(y-end.y))/Q(17);
 for(int j=1;j<=pieces;j++){
    int k=j*256/(pieces+1);
    type(lerp(u,end.x,k),lerp(y,end.y,k),s<0?92:'/',0,j==1?c.leg:c.shell);
 }
 claws(s,end,c,shut,small);
 int shape=lookID==SWIMMER?'<':lookID==GHOST?'[':lookID==BOXER?'{':'(';
 label(u,y,shape,2,c.shell,-s);
 for(int j=0;j<2;j++){
    int step=sn(crab.stride+j*512+s*163)*min(3,ab(crab.dx)/86);
    int foot=x+s*Q(width-5+10*j)+step,fy=y+Q(12)+step/2-crab.duck*5;
    stepFeet(s,j,&foot,&fy);
    if(lookID==SWIMMER && j){
       int stroke=life.routine==PADDLE || crab.mode==HIDE || crab.mode==AIM;
       int phase=(t&1023)*63+s*155;
       type(foot+s*Q(2)+(stroke?sn(phase)*6:0),fy-Q(1)+(stroke?sn(phase+256)*4:0),'0',stroke,SKY);
    }
    else type(foot,fy,s<0?'/':92,lookID==GHOST && j?1:0,j?c.leg:c.shell);
 }
 if(lookID==BOXER)type(x+s*Q(9),y+Q(1),'.',0,ICE);
 if(lookID==SWIMMER)type(x+s*Q(11),y+Q(7),'-',0,SKY);
 drawStalk(s,c);
}
static void drawCrabMouth(int open){
 Shell c=looks[lookID];
 type(crab.x,crab.y+Q(2),open?'o':crab.scared>180?'-':crab.joy?'u':'w',1,open?LEMON:c.tip);
}

static void leafGlyph(int x,int y){
 type(x-Q(5),y,'<',0,HONEY);type(x,y,'-',0,LEMON);type(x+Q(6),y,'>',0,GOLD);
 type(x+Q(10),y+Q(2),39,0,0xa5b041);
}
static void fieldMarks(void){
 if(burrower()){
    int x=life.burrow;
    type(x-Q(12),Q(210),'/',0,HONEY);type(x+Q(12),Q(210),92,0,HONEY);
    type(x,Q(205),'_',1,0xc18b67);
 }
 if(life.routine==LEAF || life.routine==SWEEP){
    Pt p=life.handled?clawAt(life.side):life.morsel;
    if(life.routine==LEAF)leafGlyph(p.x,p.y);
    else type(p.x,p.y-Q(4),'+',1,ICE);
 }
 if(lookID==GHOST && life.scrap && (life.routine==DASH || crab.mode==DIG)){
    Pt p=life.scrap==2?clawAt(crab.arm):life.morsel;
    type(p.x,p.y,',',1,PEARL);type(p.x-Q(5),p.y-Q(2),'.',0,HONEY);
 }
 if(life.routine==SIFT){
    int beat=life.age%life.period;
    if(beat>life.period/4){
       Pt p=clawAt(-1);
       type(p.x+Q(4),p.y-Q(4),'.',1,PEARL);
    }
    for(int i=0;i<life.age/life.period;i++)type(crab.x-Q(30+5*i),Q(211-i%2*4),'o',0,0xcd9159);
 }
}
