// Choreography is measured in heard beats. The aquarium keeps ownership of
// every dancer. No extra fish, timeline, audio output or second drawing scene.
#include "rhythm.h"
enum DanceFigure { REPLY, RIBBON, FAN, ROUND, LEAP, FIGURES };
typedef struct {
    double x,y,weight;
    int pass;
} DanceMark;
typedef struct {
    PulseClock pulse;
    double start,length,amount,beat,now,build,solo,chorus,landing,invited;
    int side,figure,previous,group,accent,lastStep;
    DanceMark marks[N];

} Company;
static Company ballet;
static const double turnAngle=6.283185307179586;
static int playingBallet(void){
    return tide.on && tide.style==SEA_BALLET && ballet.amount>.001;
}
static double bowArc(double beat){
    // Push off just before the beat, hang and then come down onto the feet.
    double u=cycle(beat+.095);
    return unitRamp(u/.27)*(1-unitRamp((u-.31)/.44));
}
static double beatFlash(double beat){
    return unitRamp(1-fabs(phaseGap(beat))/.29);
}
static double twoStep(double beat){
    return sin((beat+.24)*3.141592653589793);
}
static double singAt(double x){
    if(!playingBallet())return 0;
    double side=(x/span-.5)*ballet.side;
    double call=unitRamp(.54+twoStep(.5*ballet.beat-.20)*side*4);
    double voice=bowArc(ballet.beat-.31*side);
    return ballet.amount*voice*(.38+.62*call+.28*ballet.chorus);
}
// The nearest eligible troupe carries the turn. A school in a chase or
// slipping out of view can hand the next phrase to a different one.
static int chooseTroupe(void){
    double best=0;
    int selected=-1;
    for(int g=0;g<GROUPS;g++)if(pods[g].dir){
        int count=0;
        double center=0;
        for(int j=firstMember(g);j<firstMember(g)+MEMBERS;j++){
            if(!visible(j) || swim[j].panic || j==hunter.target || j==crab.target)continue;
            center+=fish[j].x/256.;count++;
        }
        if(count<3)continue;
        center=center/count+38*pods[g].dir;
        double room=norm(fmin(center,span-center)/145);
        double score=count*(.3+.7*room)*(.83+.34*eddy());
        if(g==ballet.group)score*=.77;
        if(score>best){best=score;selected=g;}
    }
    return selected;
}
static void phrase(int step){
    Company *b=&ballet;
    const MusicFrame *f=&tide.sound;
    const PulseClock *r=&b->pulse;
    int first=!b->length;
    int group=chooseTroupe();
    double bold=norm(r->drive*.43+r->power*.43+.64*r->contrast);
    // Each entrance has musical and spatial conditions, with a little
    // latitude for improvisation. No two adjacent phrases use the same step.
    double scores[FIGURES]={
        .38+.55*f->mid+.60*(1-bold),
        .78+.52*f->high,
        .42+.64*f->mid+.19*f->bass,
        group>=0 && span>383?.14+bold*1.18:0,
        .18+bold*(.48+f->bass*.49)+1.3*r->contrast
    };
    double best=0;
    int figure=REPLY;
    for(int k=0;k<FIGURES;k++){
        if(!first && k==b->figure)continue;
        double score=scores[k]*(.52+eddy()*.88);
        if(!first && k==b->previous)score*=.63;
        if(score>best){best=score;figure=k;}
    }
    if(first)figure=f->mid>f->bass?REPLY:RIBBON;
    b->previous=first?-1:b->figure;
    b->figure=figure;b->group=group;b->start=step;
    b->length=figure==ROUND?8:figure==REPLY || first || eddy()<.74?4:8;
    b->side=eddy()<.5?-1:1;
}
static void conduct(double dt,int onset){
    Company *b=&ballet;
    if(!tide.on || tide.style!=SEA_BALLET){
        if(b->pulse.period)*b=(Company){0};
        return;
    }
    PulseClock *r=&b->pulse;
    trackPulse(r,&tide.sound,dt,onset);
    if(!r->count){
        if(b->length)*b=(Company){0};
        return;
    }
    if(r->beats<b->beat){
        // First attack after a sustained, pulse-free interlude.
        b->length=0;b->invited=0;clearDuet();
    }
    b->beat=r->beats;
    int step=(int)floor(b->beat);
    int next=!b->length || step!=b->lastStep;
    if(!b->length || step>=b->start+b->length)phrase(step);
    b->lastStep=step;
    b->now=b->beat-b->start;
    b->amount=norm(r->drive*1.15)*tide.amount;
    b->build=unitRamp(b->now/.9)*unitRamp((b->length-b->now)/.92);
    double swell=unitRamp((r->power-.28)*2.5);
    double chorus=b->figure==LEAP?1:b->figure==FAN?.68:b->figure==ROUND?.32:.13;
    b->chorus=followTime(b->chorus,chorus*(.48+.52*swell),dt,8);
    b->solo=followTime(b->solo,b->figure==REPLY?1:.13,dt,7);
    b->landing=fmax(0,b->landing-dt*3.6);
    if(next && playingBallet()){
        int accent=step%4==0 || (b->figure==LEAP && !(step&1));
        b->accent=accent;
        if(accent && b->amount>.56){
            b->landing=1;
            rippleFrom(crab.x/256.,.57+.36*b->chorus);
        }
    }
}
static double coastSway(double x){
    double delay=(x/span-.5)*ballet.side;
    return ballet.amount*(sin((ballet.beat-delay*1.2)*3.141592653589793)*.68+
                          .32*twoStep(ballet.beat-3*delay));
}
static double countIn(int g){
    double q=ballet.beat;
    return ballet.figure==REPLY?q-(g%2)*.48:q-(g%2)*.14;
}
// Give the original swimmers destinations, not replacement pictures.
// The two arms of a fan have similar distances to travel on entry to a
// round. Using an alternating order also keeps the leading fish in front.
static void castSchool(int g,double influence){
    School *s=pods+g;
    int list[MEMBERS],n=0,first=firstMember(g);
    for(int j=first;j<first+MEMBERS;j++)if(active(j))list[n++]=j;
    if(n<2)return;
    double roll=countIn(g),bank=s->bank/256.;
    double cx=(s->head/256.-(n-1)*14)*s->dir+s->origin/256.;
    double room=unitRamp(fmin(cx,span-cx)/134.);
    double center=(s->depth/256.*.33+85*.67)*(1-bank)+(s->band?125:49)*bank;
    double height=1-.56*bank;
    double strength=influence*ballet.build;
    int lead=g==ballet.group;
    int figure=ballet.figure;
    if(figure==ROUND && (!lead || room<.04 || n<4))figure=RIBBON;
    double q=ballet.now;
    for(int j=0;j<n;j++){
        int i=list[j],arm=j%2?1:-1;
        double rank=(j+1)/2;
        double along=j/(n-1.);
        double head=cx+(n-1)*14*s->dir;
        double x=head-rank*54*s->dir;
        double arc=sin(along*turnAngle*.5);
        double y=center+arm*(j?13:0);
        double edge=arm*(j?1:0);
        double phase=roll-.085*rank;
        double lift=bowArc(phase);
        if(figure==ROUND){
            double u=unitRamp((q-.58)/(ballet.length-1.35));
            double a=turnAngle*(arm*rank/n+ballet.side*u);
            double radius=fmin(113,span*.245)*(1+.054*twoStep(roll));
            x=cx+cos(a)*radius*s->dir;
            y=center+sin(a)*height*(52+7*tide.sound.mid)-5*lift;
        }else if(figure==FAN){
            double spread=unitRamp(.5-.5*cos(turnAngle*q/4));
            double gap=14+spread*(10+38*along);
            x+=s->dir*(18*along*spread+7*lift);
            y=center+edge*(14+height*(gap-14))-11*lift;
        }else if(figure==RIBBON){
            // A two-beat S bend passes down the file. The second school
            // travels through the trough while the first crosses the crest.
            double delay=rank*.31;
            double swing=sin((roll-delay)*turnAngle*.5)*(s->band?-1:1);
            y+=height*(swing*38-9*bowArc(roll-delay)+edge*3);
            x+=s->dir*11*cos((roll-delay)*turnAngle*.5);
        }else if(figure==REPLY){
            int answering=(g+(int)floor(ballet.beat*.5))&1;
            double call=bowArc(roll-rank*.15);
            y+=height*((answering?11:21)-(answering?27:53)*call+8*edge*arc);
            x+=s->dir*(answering?4:14)*call;
        }else{
            // A shared preparation, jump, hang and soft landing.
            double jump=bowArc(phase+arm*.035);
            y+=height*(25-(37+31*arc)*jump+12*edge*jump);
            x+=s->dir*(14+edge*7)*jump;
        }
        // Keep the geometry stable through the quiet gap between kicks.
        double border=fmin(fish[i].x/256.,span-fish[i].x/256.);
        double w=unitRamp(strength*1.40)*(figure==ROUND?room:1.)*unitRamp((border+5)/37);
        double tail=bowArc(phase)*influence;
        // Even on a transition there is a short coordinated upbeat.
        y+=height*(5-10*tail);
        ballet.marks[i]=(DanceMark){x,fmin(155,fmax(17,y)),w,fish[i].pass};
    }
}
// Let the next school swim in through a clear edge as the last few
// singers leave a narrow window. A resident, carried fish or school
// in flight is never recycled. The ordinary arrival rules resume at rest.
static void inviteSchool(void){
    if(!playingBallet() || ballet.amount<.36 || ballet.beat<ballet.invited)return;
    int present=0,incoming=0,slot=-1;
    int target=span<390?3:span<850?5:7;
    int left=span,right=span;
    for(int g=0;g<GROUPS;g++){
        if(!occupied(g)){
            if(slot<0)slot=g;
            continue;
        }
        for(int i=firstMember(g);i<firstMember(g)+MEMBERS;i++)if(active(i)){
            int x=fish[i].x/256;
            if(visible(i)){
                left=min(left,x);right=min(right,span-1-x);
                present++;
            }else if(pods[g].dir>0?x<8:x>=span-9)incoming++;
        }
    }
    if(slot<0 || present>=target || incoming>=2)return;
    int clearance=min(152,span/3);
    if(max(left,right)<clearance)return;
    int direction=left==right?(eddy()<.5?-1:1):left>right?1:-1;
    shoal(slot,-1,direction);
    ballet.invited=ballet.beat+3+eddy()*2;
}
static void rehearse(void){
    if(!playingBallet())return;
    memset(ballet.marks,0,sizeof(ballet.marks));
    for(int g=0;g<GROUPS;g++)if(pods[g].dir)castSchool(g,ballet.amount);
}
static double danceWeight(int i){
    if(!playingBallet() || !inSchool(i))return 0;
    const DanceMark *p=&ballet.marks[i];
    if(p->pass!=fish[i].pass)return 0;
    return p->weight;
}
static int freeDancer(int i){
    return visible(i) && !swim[i].panic && i!=hunter.target && i!=crab.target && i!=eating &&
           (foodLeft<=0 || ab(fish[i].x-goal.x)>Q(60)) &&
           (!active(BIG) || distanceX(fish,fish[i].x,fish[i].y)>36);
}
static void spaceDancers(void){
    if(!playingBallet())return;
    int list[GROUPS*MEMBERS],n=0;
    for(int i=SCHOOL;i<EXTRA;i++)if(freeDancer(i))list[n++]=i;
    for(int j=0;j<n;j++){
        Fish *p=fish+list[j];
        for(int k=0;k<j;k++){
            Fish *a=fish+list[k];
            int dx=ab(a->x-p->x),dy=ab(a->y-p->y);
            if(dx>=Q(43) || dy>=Q(21))continue;
            int damp=(int)(ballet.amount*smooth((Q(43)-dx)/15));
            int shove=mul(min(Q(21)-dy,Q(7)),damp)/4;
            int d=a->y>p->y?1:-1;
            p->y=cap(p->y-d*shove,Q(11),Q(171));
            a->y=cap(a->y+d*shove,Q(11),Q(171));
        }
    }
}
// Choreograph each joint. Eyes, feet and hands trail the weight shift by
// different amounts. Feeding, hiding, grooming and hunting retain contact.
static double crabDancing(void){
    if(!playingBallet() || (crab.mode!=ROAM && crab.mode!=WAVE) || crab.scared>40 ||
       life.routine || foodLeft>0)return 0;
    return ballet.amount*unitRamp((40-crab.scared)/32.);
}
static double clap(void){
    if(!crabDancing() || lookID==FIDDLER)return 0;
    double period=ballet.figure==REPLY?2:4;
    double u=fabs(phaseGap((ballet.beat+.02)/period))*period;
    return unitRamp((.46-u)/.36)*unitRamp(ballet.amount*1.6);
}
static double crabKick(int s){
    double step=twoStep(ballet.beat-.02);
    return crabDancing()*unitRamp(s*step)*bowArc(ballet.beat-.02);
}
static void crabPose(void){
    double part=crabDancing();
    if(part<=0)return;
    double q=ballet.beat;
    double step=twoStep(q);
    double high=ballet.solo*6+ballet.chorus*10;
    double up=bowArc(q)*(10+high+4*tide.sound.bass);
    double prep=beatFlash(q+.18)*4;
    double side=lookID==GHOST?17:lookID==BOXER?9:12;
    crab.x=cap(crab.x+(int)(256*side*part*step),Q(47),Q(span-48));
    crab.y-=(int)(256*part*(up-prep));
    crab.eyes+=(int)(part*Q(3)*step);
    for(int j=0;j<2;j++){
        int s=2*j-1;
        crab.extension[j]+=(int)(part*(42*bowArc(q-.06)+s*step*18-40*prep/4));
        crab.gaze[j]+=(int)(Q(3)*part*twoStep(q+.08));
    }
}
static void stepFeet(int s,int outer,int *x,int *y){
    double lift=crabKick(s);
    *x+=s*(int)(Q(1)*lift*(outer?10:6));
    *y-=(int)(Q(1)*lift*(outer?8:5));
}
static void conductClaw(int s,Pt *p){
    double part=crabDancing();
    if(part<=0){
        if(playingBallet() && crab.mode==ROAM && life.routine==LEAF && s!=life.side && !life.handled)
            p->y-=(int)(Q(17)*ballet.amount*bowArc(ballet.beat));
        return;
    }
    double q=ballet.beat-.052*s;
    double lead=unitRamp(.5+.60*s*twoStep(q+.105));
    double lift=bowArc(q)*(.32+.68*lead);
    double raise=lookID==FIDDLER?(s>0?31:12):lookID==BOXER?30:24;
    double spread=lookID==SWIMMER?10:6;
    p->x+=s*(int)(256*part*(spread-10*lift+5*cos(q*turnAngle)));
    p->y-=(int)(256*part*(raise*lift+lead*6));
    // Meet over the head on an accented beat, then throw the arms open.
    double press=clap();
    if(press>0){
        int target=lookID==BOXER?12:8;
        double arc=sin(press*3.141592653589793);
        p->x+=(int)(press*(crab.x+s*Q(target)-p->x));
        p->y+=(int)(press*(crab.y-Q(48)-p->y)-Q(13)*arc);
    }
}
