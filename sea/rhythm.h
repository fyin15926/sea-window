// Beat time is continuous. Onsets supply the phase, a short window of
// inter-onset intervals supplies tempo. A sustained sound alone can't keep
// the dancers jumping. Only a live pulse or the explicit demo can do that.
enum { PULSE_HISTORY=18 };
typedef struct {
    double time,beats,period,correction,last,rest,trust,drive,power,average,contrast,accent;
    double times[PULSE_HISTORY],weights[PULSE_HISTORY];
    int count;
} PulseClock;

static double unitRamp(double v){
    v=norm(v);
    return v*v*(3-2*v);
}
static double cycle(double v){return v-floor(v);}
static double phaseGap(double beats){return beats-round(beats);}
static double followTime(double v,double target,double dt,double speed){
    return v+(target-v)*(1-exp(-speed*dt));
}
// Prefer whole intervals. A missed kick and a hi-hat halfway between
// two kicks both reinforce the beat already being tracked.
static double tempoVote(const PulseClock *r,double seconds){
    double score=0;
    for(int i=0;i<r->count;i++){
        for(int j=i+1;j<r->count;j++){
            double gap=r->times[i]-r->times[j];
            if(gap>3.25)break;
            double units=gap/seconds;
            int nearest=(int)round(units);
            double distance=fabs(gap-nearest*seconds);
            double vote=nearest==1?1:nearest==2?.70:nearest<=4?.47:.25;
            if(nearest<1 || distance>.13){
                double half=fabs(units-.5)*seconds;
                if(half>.070)continue;
                distance=half;vote=.32;
            }
            double scale=.079+.004*nearest;
            double recency=1./(1+.27*i+.07*i*i);
            score+=r->weights[i]*r->weights[j]*recency*vote*norm(1-distance*distance/(scale*scale));
        }
    }
    double drift=log(seconds/r->period);
    return score*(1+r->trust*.21*exp(-drift*drift*54));
}
static void tapTempo(PulseClock *r,double strength){
    // Keep the off-beat cymbal in the animation without treating it as a
    // second kick. Let the reference drop as soon as the drummer drops out.
    if(r->count && strength<.68*r->accent)return;
    r->accent=fmax(strength,r->accent);
    double gap=r->count?r->time-r->times[0]:0;
    if(r->count && gap<.155)return;
    if(r->trust>.53 && fabs(gap/r->period-.5)<.14 && strength<.85*r->weights[0])return;
    int count=min(PULSE_HISTORY,r->count+1);
    for(int i=count-1;i>0;i--){
        r->times[i]=r->times[i-1];
        r->weights[i]=r->weights[i-1];
    }
    r->times[0]=r->time;r->weights[0]=.32+.68*strength;
    while(count>1 && r->time-r->times[count-1]>5.6)count--;
    r->count=count;
    if(count==1){
        r->beats=0;r->last=r->time;r->correction=0;
        return;
    }
    double best=0,estimate=r->period;
    for(int j=0;j<=116;j++){
        double period=.32+.005*j;
        double vote=tempoVote(r,period);
        if(vote>best){best=vote;estimate=period;}
    }
    if(best<.10)return;
    // Changing octave requires stronger evidence than a tempo correction.
    // Otherwise two weak subdivisions can undo a long, steady slow groove.
    if(r->trust>.62 && fabs(2*estimate/r->period-1)<.105 &&
       best<1.48*tempoVote(r,r->period))estimate=r->period;
    double diff=fabs(estimate-r->period);
    double adapt=count<=2?.91:diff<.065?.43:best>1.4?.58:.24;
    r->period+=(estimate-r->period)*adapt;
    double err=-phaseGap(r->beats);
    if(count==2 && gap>.31 && gap<.91)err=1-r->beats;
    // A backbeat tucked between the bass hits should not turn the
    // entire school around or drag the next downbeat out of place.
    if(fabs(err)<.23 || count<=2 || r->trust<.25){
        r->correction=err*(count<=2?1:.69);
        r->trust=norm(r->trust+.24*strength+.08);
        r->last=r->time;
    }else r->trust*=.94;
}
static void trackPulse(PulseClock *r,const MusicFrame *f,double dt,int onset){
    if(!r->period)r->period=.5;
    r->time+=dt;r->accent*=exp(-.44*dt);
    double change=r->correction*(1-exp(-dt*12));
    double step=dt/r->period;
    change=fmin(step*.65,fmax(-step*.75,change));
    if(r->count)r->beats+=step+change;
    r->correction-=change;
    double activity=norm((f->energy-.016)*2.15);
    r->rest=activity>.015?0:r->rest+dt;
    double v=.21*f->energy+.24*f->bass+.12*f->mid+.08*f->high+.35*f->dynamics;
    r->power=followTime(r->power,v,dt,v>r->power?12:5);
    r->average=followTime(r->average,v,dt,.67);
    r->contrast=followTime(r->contrast,norm((r->power-r->average)*3),dt,6);
    if(onset && activity>.04)tapTempo(r,norm(.48*f->hit+.30*f->bass+.12*f->mid+.30*f->bassAttack));
    if(!r->count && f->energy>.10 && r->time>.12)tapTempo(r,.35);
    double elapsed=r->time-r->last;
    if(elapsed>r->period*1.6)r->trust*=exp(-dt*1.5);
    double pulse=1-unitRamp((elapsed/r->period-1.1)/2.2);
    double level=.48+.46*f->dynamics+.18*r->contrast;
    double force=activity*norm((.32+.64*r->trust+.26*f->hit)*pulse+.13*activity)*norm(level);
    r->drive=followTime(r->drive,force,dt,force>r->drive?10:5);
    if(r->rest>.75 || (r->count && r->time-r->times[0]>4.4)){
        r->trust=r->correction=0;
        if(r->rest>.75){r->count=0;r->beats=r->drive=0;r->period=.5;}
    }
}
