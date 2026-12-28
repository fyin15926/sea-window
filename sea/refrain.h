// A little call and response. Store the identity of the singer, not just
// its slot. A new occupant must never inherit the departing fish's cue.
enum { SINGER_CRAB=N, SINGER_HORSE, SINGERS };
typedef struct {int who,pass;double x,y;U color;} Singer;
typedef struct {
    Singer from,to;
    double start,duration,height;
    int paired;
} Refrain;
static Refrain duet;
static void clearDuet(void){duet=(Refrain){0};}
static int singerAt(int id,Singer *p){
    *p=(Singer){.who=id};
    if(id==SINGER_CRAB){
        if(crabDancing()<.19)return 0;
        p->x=crab.x/256.;p->y=crab.y/256.-35;
        p->color=GOLD;
    }else if(id==SINGER_HORSE){
        if(!horseVisible() || pony.retreat || pony.sip)return 0;
        p->x=pony.x/256.+pony.dir*51;p->y=pony.y/256.-22;
        p->color=HONEY;
    }else{
        if(!visible(id) || swim[id].panic || swim[id].alarm ||
           id==eating || id==hunter.target || id==crab.target)return 0;
        if((id==CLEANER || id==BIG) && hunter.cleaning)return 0;
        if(id==BIG && (hunter.target>=0 || hunter.cover || hunter.hit))return 0;
        if((id==PAIR || id==MATE || id==DART) && swim[id].action)return 0;
        Fish a=fish[id];Pt mouth=lip(a);
        p->pass=a.pass;
        p->x=mouth.x/256.+14*a.dir;p->y=mouth.y/256.-4;
        p->color=id==BIG?MINT:inSchool(id)?schoolTone(id,2):palette[a.palette][2];
    }
    return p->x>14 && p->x<span-15 && p->y>17 && p->y<185;
}
static int sameSinger(Singer old,Singer *now){
    return singerAt(old.who,now) && old.pass==now->pass;
}
static void passNote(void){
    if(!playingBallet() || ballet.amount<.06){
        duet=(Refrain){0};return;
    }
    double q=ballet.beat;
    if(duet.duration){
        Singer recipient;
        if(sameSinger(duet.to,&recipient)){
            duet.to.x+=.42*(recipient.x-duet.to.x);
            duet.to.y+=.42*(recipient.y-duet.to.y);
        }else if(q<duet.start+duet.duration){
            // Let the old note float away if a singer has dodged a predator.
            duet.to.y=fmax(23,duet.to.y-1.6);
        }
        if(q<duet.start+duet.duration)return;
    }
    if(ballet.amount<.40 || cycle(q)>.18)return;
    // Leave space to watch the dive between lines of the chorus.
    if(ballet.figure==ROUND && ballet.now>1 && ballet.now<5)return;
    if(ballet.figure==LEAP && ((int)q&1))return;
    Singer from={0},to={0};
    int returning=duet.duration && sameSinger(duet.to,&from);
    if(!returning && !singerAt(SINGER_CRAB,&from) && !singerAt(SINGER_HORSE,&from)){
        int j;
        for(j=0;j<N;j++)if(singerAt(j,&from))break;
        if(j==N)return;
    }
    double best=0;
    for(int i=0;i<SINGERS;i++){
        Singer c;
        if(i==from.who || !singerAt(i,&c))continue;
        double distance=hypot(from.x-c.x,from.y-c.y);
        if(distance<68 || distance>435)continue;
        double score=1-fabs(196-distance)/406;
        if(i==SINGER_CRAB || i==BIG || i==SINGER_HORSE)score*=1.23;
        if(inSchool(i) && (i-SCHOOL)%MEMBERS==0)score*=1.23;
        if(from.who==SINGER_CRAB && inSchool(i))score*=1.28;
        if(duet.duration && i==duet.from.who)score*=.54;
        if(i<N && visibility(N,Q(c.x),Q(c.y),2)<90)score*=.58;
        score*=.59+eddy()*.54;
        if(score>best){best=score;to=c;}
    }
    if(!best){duet=(Refrain){0};return;}
    double duration=fabs(from.x-to.x)>240 || ballet.pulse.period<.42?2:1;
    if(ballet.figure==ROUND || ballet.amount<.55)duration=2;
    double height=fmin(66,(from.y+to.y)*.46-14);
    duet=(Refrain){from,to,floor(q),duration,height,ballet.accent && span>360};
}
static double voiceOf(int i){
    if(!duet.duration || !playingBallet())return 0;
    double age=ballet.beat-duet.start;
    Singer s=i==duet.from.who?duet.from:duet.to;
    if(s.who!=i || (i<N && !sameFish(i,s.pass)))return 0;
    double distance=i==duet.from.who?age:duet.duration-age;
    return ballet.amount*unitRamp(1-fabs(distance)/.51);
}
