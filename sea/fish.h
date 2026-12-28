// Keep the large display type legible. Apparent distance changes by
// varying letter count, weight and brightness as well as travel speed.
static const U palette[][5]={
 {ROSE,FLAME,HONEY,LEMON,PEARL},
 {AZURE,SKY,POOL,MINT,LEMON},
 {BLUE,SKY,POOL,ICE,WHITE},
 {FLAME,GOLD,LEMON,PEARL,WHITE},
 {VIOLET,PINK,ROSE,PEARL,ICE},
 {0x008bb7,0x22efd4,0x62ff99,0xeaff84,PEARL},
 {0x6659ff,0xbb62ff,0xff83ed,PINK,ICE}
};
#include "softhues.h"
#include "refrain.h"
// The fish's own punctuation lights from tail to nose. Its eyes, silhouette,
// palette and direction remain those of the resident, including during a chase.
static double flank,fin,song,twist,rejoice;
static void soundOnFish(Fish f,int dx,int *dy,U *c){
 double along=norm(.5+.5*dx/Q(halfw[f.kind]));
 double lit=norm((flank-along+.13)*5.5);
 double moving=norm(1-fabs(tide.hitAge*3.9-along)*3.4)*tide.sound.hit;
 if(f.kind==GROUPER || f.kind==JACK || f.kind==HUMPBACK || f.kind==YOUNG_WHALE){
    int rim=ab(*dy)>Q(8);
    if(rim)*dy+=(int)(*dy*flank*.16);
    if(along<.19)*dy+=(int)(Q(4)*sin(tide.shimmer*2)*fin);
 }
 *c=fade(*c,256-(int)(46*tide.amount*(1-lit)));
 if(lit>0 || moving>0)*c=mix(*c,along<.36?LEMON:ICE,(int)(54*lit+106*moving));
}
static void ink(int i,int dx,int dy,int ch,int size,U c){
 Fish f=fish[i];
 if(tide.on && tide.amount>0)soundOnFish(f,dx,&dy,&c);
 if(playingBallet() && (song>0 || twist>0 || rejoice>0)){
    double along=dx/(double)Q(halfw[f.kind]);
    double opening=song*unitRamp((along-.15)*1.6);
    if(ch=='>' && opening>.31 && (f.kind==JACK || f.kind==GROUPER)){
       ch='o';c=PEARL;
    }else if((ch=='o' || ch=='@' || ch=='O') && song>.77 && along>.09){
       ch='^';c=PEARL;
    }
    // Compress on the turn, stretch on the kick. The characters remain
    // readable even at the instant a school reverses its facing.
    if(f.kind==FUSILIER || f.kind==LARGE_FUSILIER){
        dx=(int)(dx*(1-.36*twist+.10*rejoice));
        if(along<-.5)dy-=(int)(Q(4)*rejoice);
        // Extend the stroke continuously instead of switching glyph sizes.
        dx+=(int)(dx*.05*rejoice);
    }
    if(f.kind==BUTTERFLY || f.kind==FLYING)
       dy+=(int)(dy*(.34*rejoice-.13*song));
    c=mix(c,along<-.48?LEMON:PEARL,(int)(96*rejoice));
 }
 int facing=f.dir;
 if(inSchool(i) && swim[i].heading!=256*f.dir){
    // Show the narrowing flank, then the far side. The tail trails the
    // nose through the bend instead of mirroring the entire fish at once.
    int heading=swim[i].heading;
    facing=heading<0?-1:1;
    int bend=256-ab(heading);
    dy+=mul(bend,dx<0?Q(4):-Q(2));
    dx=mul(dx,256-mul(142,bend));
 }
 int x=f.x+dx*facing,y=f.y+mul(dx,f.tilt)+dy;
 int light=visibility(i,x,y,4+size*2);
 if(i==CLEANER && hunter.cleaning)light=256;
 if(i==BIG && hunter.cleaning && active(CLEANER))
    light=min(light,50+mul(206,smooth((distanceX(fish+CLEANER,x,y)+3)*23)));
 if(i!=BIG && i!=crab.target && i!=hunter.target)light=mul(light,horseShade(x,y));
 if(i==hunter.target && ab(y-lip(fish[0]).y)<Q(22)){
   int gap=(x-lip(fish[0]).x)*fish[0].dir;
   light=cap((gap+Q(6))/6,0,256);
 }
 if(i==crab.target && (crab.mode==AIM || crab.mode==SNAP))light=max(light,245);
 if(f.kind==FUSILIER)light=mul(light,inSchool(i)?250:220);
 if(f.kind==SHRIMPGOBY || f.kind==DARTFISH || f.kind==CHROMIS){
    int dist=max(ab(x-crab.x)/256-31,(crab.y-y)/256-10);
    if(i!=crab.target)light=mul(light,34+mul(222,smooth(dist*17)));
 }
 light=mul(light,256-swim[i].hide);
 label(x,y,ch,size,fade(c,light),facing);
}
// A broad, smiling whale made of brackets, tildes and punctuation.
static void whale(int i,int beat){
 int kick=sn(beat)*11;
 for(int s=-1;s<=1;s+=2){
   ink(i,-Q(90),kick+s*Q(21),s<0?92:'/',2,AZURE);
   ink(i,-Q(76),kick+s*Q(15),'~',1,SKY);

   ink(i,-Q(43),kick/4+s*Q(13),s<0?'/':92,2,SKY);
   ink(i,-Q(30),kick/6+s*Q(23),s<0?'/':92,1,POOL);
 }
 ink(i,-Q(79),kick,'>',2,SKY);
 ink(i,-Q(61),kick/2,'<',2,ICE);
 for(int j=0;j<5;j++){
   ink(i,Q(-14+18*j),-Q(30)+Q((j-2)*(j-2)),j==0?'~':'_',2,j%2?POOL:SKY);
   ink(i,Q(-13+18*j), Q(29)-Q((j-2)*(j-2)),j==0?'~':'=',1,j%2?ICE:MINT);
 }
 for(int j=0;j<3;j++)ink(i,Q(-25+17*j),-Q(7)+sn(beat+j*70)*2,'~',1,j==1?SKY:BLUE);
 ink(i,-Q(4),Q(10)+sn(beat+330)*3,'v',2,POOL);
 ink(i,Q(15),Q(12)+sn(beat+250)*3,'/',1,SKY);
 ink(i,Q(71),-Q(20),92,1,SKY);
 ink(i,Q(57),-Q(4),t%103<5?'^':'O',2,PEARL);
 ink(i,Q(65),Q(11),song>.42?'O':'u',song>.42?2:1,PINK);
 ink(i,Q(83),Q(1),')',3,POOL);
 ink(i,Q(72),Q(21),'/',1,POOL);
 // A long trailing pectoral fin and a ridge just behind the head.
 ink(i,-Q(14),-Q(35),'^',1,AZURE);
 for(int j=0;j<3;j++)ink(i,Q(5-j*10),Q(21+j*9)+sn(beat+180)*3,'/',1,j?ICE:WHITE);
}
static void calf(int i,int beat){
 int kick=sn(beat)*7;
 ink(i,-Q(44),kick,'>',1,SKY);
 ink(i,-Q(31),kick/3,'<',1,ICE);
 for(int s=-1;s<=1;s+=2){
    ink(i,-Q(51),kick+s*Q(10),'~',0,AZURE);
    ink(i,-Q(20),s*Q(9),s>0?92:'/',1,SKY);
    for(int j=0;j<4;j++)ink(i,Q(-10+14*j),s*Q(16-(j==3?2:0)),s>0?'=':'_',1,s>0?ICE:POOL);
 }
 ink(i,Q(46),0,')',2,POOL);ink(i,Q(30),-Q(3),'o',1,WHITE);
 ink(i,Q(35),Q(7),'u',0,PINK);ink(i,-Q(6),-Q(19),'^',0,SKY);
 ink(i,-Q(6),-Q(4),'~',1,BLUE);
 ink(i,Q(6),Q(8),'/',1,ICE);ink(i,-Q(4),Q(19)+kick/3,'/',1,WHITE);
}
static void row(int i,const char *s,int pitch,int size,const U *tones){
 int n=(int)strlen(s),beat=fish[i].beat;
 for(int j=0;j<n;j++){
    int kick=sn(beat)*(j==0?3:j==1?1:0);
    if(i==GUARD && swim[i].action && !j)kick=sn(swim[i].action*188)*9;
    ink(i,Q((2*j-n+1)*pitch)/2,kick,s[j],size,tones[j]);
 }
}
static void drawFish(int i){
 const Fish p=fish[i];int k=p.kind,beat=p.beat;
 if(p.x < -Q(3+halfw[k]) || p.x>Q(span+2+halfw[k]) || ab(p.y-Q(108))>Q(117+halfh[k]))return;
 const U *c=palette[p.palette];
 if(tide.on && tide.amount>0){
    double local=swimLevel(p.x);
    double voice=k==GROUPER||k==JACK||k==HUMPBACK?tide.sound.bass:
                 k==FLYING||k==CHROMIS?tide.sound.high:tide.sound.mid;
    flank=norm(.67*local+.33*voice+.22*passingWave(p.x/256.)+.12*tide.sound.hit);
    fin=norm(flank*.42+tide.sound.hit*.8);
    beat+=(int)(sn((t&1023)*38+p.pass)*fin*.54);
 }
 song=twist=rejoice=0;
 if(playingBallet() && !swim[i].panic && !swim[i].alarm && i!=eating &&
    i!=crab.target && i!=hunter.target && !((i==CLEANER || i==BIG) && hunter.cleaning) &&
    (i!=BIG || (hunter.target<0 && !hunter.hit && !hunter.cover))){
    double q=ballet.beat;
    double response=0;
    if(inSchool(i)){
       int g=(i-SCHOOL)/MEMBERS;
       q=countIn(g)-.082*rankNumber(i);
       response=ballet.amount*bowArc(q);
       twist=danceWeight(i)*norm(1-swim[i].dx/525.)*norm(ab(swim[i].dy)/490.);
       if(ballet.figure==ROUND && g==ballet.group)response*=.68;
    }else if(k!=SHRIMPGOBY && k!=DARTFISH){
       response=singAt(p.x/256.);
    }
    double solo=voiceOf(i);
    song=norm(response*(.42+.48*ballet.solo+.21*ballet.chorus)+solo);
    response=norm(response+.75*solo);
    rejoice=norm(response*(.67+.35*ballet.chorus)+ballet.landing*.24);
 }
 int hungry=eating==i && foodLeft>=-2 && foodLeft<=6;
 if(k==HUMPBACK){whale(i,beat);return;}
 if(k==YOUNG_WHALE){calf(i,beat);return;}
 if(k<=1){
   int wide=i==BIG && (hunter.cleaning || (hunter.target>=0 && hunter.locked));
   int bite=i==BIG && hunter.hit>6;
   static const int mid[2][7]={{-56,-35,-18,-3,12,34,59},{-51,-33,-16,0,16,33,51}};
   const char *line=k?"><[=]o>":"><(((@>";
   static const int col[2][7]={{1,1,2,3,1,4,2},{0,1,2,3,2,4,2}};
   int tail=sn(beat)*4;
   for(int j=0;j<7;j++){
      int wobble=!j?tail:j==1?tail/3:j<5?sn(beat+j*73)/2:0;
      U tint=k==JACK?(U[]){BLUE,SKY,POOL,ICE,SKY,WHITE,ICE}[j]:c[col[k][j]];
      if(j>=2&&j<5)tint=mix(tint,c[4],max(0,sn((t&1023)*8-j*96)-182)*2);
      if(wide && j==6){
         int gap=hunter.cleaning?Q(15):Q(7)+impulse(hunter.locked,0,6)*6;
         ink(i,Q(nose[k]),-gap,47,2,LEMON);
         ink(i,Q(nose[k]), gap,92,2,HONEY);
         continue;
      }
      if(bite && j==5){ink(i,Q(34),0,'^',2,PEARL);continue;}
      if(bite && j==6){ink(i,Q(nose[k]),0,'=',2,LEMON);continue;}
      int open=hungry&&j==6;
      ink(i,Q(mid[k][j]),wobble,open?'o':line[j],3-k-open,tint);
   }
   for(int s=-1;s<=1;s+=2){
      int fy=Q(k?18:24)+sn(beat+133*s)/2;
      if(k==GROUPER)for(int j=-2;j<=2;j++)
         ink(i,Q(3+j*17),s*Q(13)+sn(beat+j*90),'.',1,POOL);
      ink(i,-Q(4),s*fy,s<0?'^':'v',k?1:2,k?BLUE:c[s<0?3:2]);
      for(int j=-1;j<=1;j+=2){
         int dx=Q(-4+j*(k?21:23));
         ink(i,dx,s*(fy-Q(2))+sn(beat+j*192)/2,'~',k?0:1,c[1]);
      }
      ink(i,Q(k?-59:-68)+sn(beat+256),s*Q(k?14:17)+tail,s<0?92:'/',1,k?AZURE:c[0]);
   }
 }else if(k==BUTTERFLY){
   row(i,"><>>o>",14,1,(U[]){GOLD,LEMON,ICE,WHITE,PEARL,LEMON});
   for(int s=-1;s<=1;s+=2){
      ink(i,-Q(4),s*Q(14),s<0?'/':92,1,PEARL);
      ink(i,Q(10),s*Q(14),s<0?92:'/',1,ICE);
      ink(i,Q(21),s*Q(10),'|',0,SKY);
   }
   ink(i,-Q(19),-Q(14),'O',1,GOLD);
   ink(i,-Q(30),-Q(22)+sn(beat)*2,'~',1,LEMON);
   ink(i,-Q(18),Q(14),'v',1,GOLD);
 }else if(k==WRASSE){
   row(i,"><==o>",10,0,(U[]){BLUE,POOL,SKY,SKY,WHITE,ICE});
   for(int j=-1;j<=1;j++){
      ink(i,Q(j*11),-Q(8)+sn(beat-j*89),'_',0,POOL);
      ink(i,Q(j*11), Q(6)+sn(beat-j*89),'-',0,ICE);
   }
 }else if(k==DARTFISH){
   row(i,")((o>",11,0,(U[]){ROSE,FLAME,PEARL,WHITE,LEMON});
   ink(i,-Q(11),Q(8),'~',0,ROSE);
   ink(i,Q(3),-Q(9),'|',0,PEARL);
   ink(i,Q(1)+sn(beat)*2,-Q(17),'/',0,LEMON);
   if(swim[i].action)ink(i,swim[i].interest+(Q(bay.hole)-p.x)*p.dir,sn(beat)*2,'+',0,ICE);
 }else if(k==SHRIMPGOBY){
   row(i,"><||o>",9,0,(U[]){FLAME,PEARL,HONEY,ICE,PEARL,GOLD});
   ink(i,-Q(3),-Q(8),'~',1,0xff6954);
   ink(i,Q(9),Q(7),'v',0,GOLD);
 }else if(k==FLYING){
   row(i,"><==o>",10,0,(U[]){AZURE,SKY,ICE,POOL,WHITE,ICE});
   ink(i,-Q(29),Q(8)+sn(beat)*2,'/',0,SKY);
   ink(i,-Q(4),Q(7),'~',0,BLUE);
   ink(i,-Q(12),-Q(7),'~',0,POOL);
 }else if(k==CHROMIS){
   row(i,hungry?"><oo":"><o>",9,0,(U[]){SKY,MINT,WHITE,POOL});
   ink(i,-Q(3),-Q(8),'^',0,0x49ffac);
   ink(i,-Q(3),Q(8),'v',0,0x13cfcd);
 }else{
   int pitch=k==FUSILIER?10:12;
   for(int j=0;j<4;j++){
     int x=(j*2-3)*pitch/2;
     int flick=j==0?sn(beat)*2:j==1?sn(beat)/2:0;
     if(!j && tide.on && tide.amount>0)flick+=(int)(sn(beat)*fin*3);
     int tone=j==2?4:j==0?1:2;
     U tint=inSchool(i)?schoolTone(i,tone):c[tone];
     if(j==0)tint=GOLD;
     if(j==1)tint=mix(tint,ICE,83);
     ink(i,Q(x),flick,hungry&&j==3?'o':"><o>"[j],k==FUSILIER?0:1,tint);
   }
 }
}
