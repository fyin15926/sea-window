// One school per monitor. The time and each line of text are waypoints,
// not independent animations. All choreography uses seconds, not frame IDs.
static const double releaseAt=5.65, settleAt=4.35, crossing=3.45;
double shoalStep(double elapsed,double delta,int letter){
    return elapsed+fmin(1./15,fmax(delta,0))*(letter?1.25:1.);
}
double shoalDuration(const ShoalClock *s){
    double seconds=SHOAL_SECONDS;
    for(;s && s->next;s=s->next)seconds+=releaseAt+crossing-settleAt;
    return seconds;
}

// Wide, crowded glyphs need many more fish than thin ones. Keep the stroke
// centroids and sample a coarser grid only if the ink is especially dense.
enum { CAST_LIMIT=540 };
static int readLine(ShoalClock *page,const unsigned char *mask){
    for(int step=0;step<9;step++){
        int w=12+2*step,h=8+step;
        page->count=0;
        for(int y=0;y<LETTER_H;y+=h)for(int x=0;x<LETTER_W;x+=w){
            int mass=0,mx=0,my=0;
            for(int j=0;j<h && y+j<LETTER_H;j++)for(int i=0;i<w && x+i<LETTER_W;i++){
                int ink=mask[(y+j)*LETTER_W+x+i];
                mass+=ink;mx+=ink*i;my+=ink*j;
            }
            if(mass*10<255*w*h*3)continue;
            Fry *f=&page->fish[page->count++];
            f->goal=(Point){x+.1*w+.8*mx/mass-LETTER_W/2,y+.1*h+.8*my/mass-LETTER_H/2};
            f->size=.39*w/12.;
        }
        if(page->count<=CAST_LIMIT)break;
    }
    return page->count;
}

// Split the ranks along each numeral into smaller, staggered pairs. When a
// short word needs fewer swimmers, the others cruise in tapered side groups.
static void fillRanks(ShoalClock *s,int count,unsigned *seed){
    int n=s->count;
    if(s->letter){
        int extra=count-n;
        double edge=0;
        for(int i=0;i<n;i++)edge=fmax(edge,fabs(s->fish[i].goal.x));
        for(int i=0;i<extra;i++){
            Fry *f=&s->fish[n+i];
            int side=i&1?1:-1;
            double k=(i/2+.5)/ceil(extra*.5);
            double spread=sin(k*3.14159);
            double x=edge+45+(451-edge-45)*k;
            double y=52*sin(5*k+s->phase)+side*45+(noise(seed)-.5)*spread*104;
            if(edge>260){
                x=45+k*380;
                y=side*(153+15*sin(6*k)+spread*(noise(seed)-.5)*38);
            }
            f->goal=(Point){side*x,y};
            f->size=.23+.10*noise(seed);
        }
    }else{
        for(int i=n-1;i>=0;i--){
            Fry leader=s->fish[i];
            int first=i*count/n,number=(i+1)*count/n-first;
            for(int j=0;j<number;j++){
                Fry *f=&s->fish[first+j];
                *f=leader;
                int cols=number<=2?number:number<=4?2:3;
                int row=j/cols,rows=(number+cols-1)/cols;
                int width=row==rows-1?number-row*cols:cols;
                f->goal.x+=(j%cols-(width-1)*.5)*29/cols;
                f->goal.y+=(row-(rows-1)*.5)*14/rows+((j%cols)-.5)*.55;
                f->size=leader.size/sqrt(number);
            }
        }
    }
    s->count=count;
}

// A local exchange decreases total squared travel whenever two assigned
// paths cross or a nearer pair can exchange places. Keep identity, colour,
// stroke frequency and phase throughout the entire tour.
static void pairRanks(ShoalClock *a,ShoalClock *b){
    for(int pass=0;pass<12;pass++){
        int changed=0;
        for(int i=1;i<a->count;i++)for(int j=0;j<i;j++){
            Point u=a->fish[i].goal,v=a->fish[j].goal;
            Point x=b->fish[i].goal,y=b->fish[j].goal;
            if((x.x-y.x)*(u.x-v.x)+(x.y-y.y)*(u.y-v.y)>=0)continue;
            Fry swap=b->fish[i];b->fish[i]=b->fish[j];b->fish[j]=swap;
            changed++;
        }
        if(!changed)break;
    }
    for(int i=0;i<a->count;i++){
        Fry *f=&a->fish[i],*g=&b->fish[i];
        g->phase=f->phase;g->tone=f->tone;g->beat=f->beat;
        g->size*=1+.035*sin(f->phase);
    }
}

ShoalClock *newClockSequence(int width,int height,int hour,int minute,ShoalVisit visit,
                             const unsigned char *const masks[],int count){
    if(!masks || count<1 || count>LETTER_PAGES)return newShoal(width,height,hour,minute,visit);
    ShoalClock *s=create(width,height,hour,minute,visit,NULL,1);
    if(!s)return NULL;
    int population=s->count;
    ShoalClock *last=s;
    for(int i=0;i<count;i++){
        if(!masks[i])continue;
        ShoalClock *page=calloc(1,sizeof(*page));
        if(!page)break;
        page->letter=1;page->dir=s->dir;page->phase=s->phase;
        page->width=s->width;page->scale=s->scale;page->visit=s->visit;
        page->visit.trevally=0;
        if(!readLine(page,masks[i])){free(page);continue;}
        if(page->count>population)population=page->count;
        last->next=page;last=page;
    }
    if(last==s){
        freeShoal(s);
        return newShoal(width,height,hour,minute,visit);
    }
    unsigned seed=visit.seed;
    for(ShoalClock *p=s;p;p=p->next)fillRanks(p,population,&seed);
    for(int i=0;i<population;i++){
        Fry *f=&s->fish[i];
        f->beat=9+5*noise(&seed);f->phase=6.283*noise(&seed);
        f->passTime=f->dodge=0;
    }
    for(ShoalClock *p=s;p->next;p=p->next)pairRanks(p,p->next);
    arrange(s,0,&seed);arrange(last,1,&seed);
    if(s->visit.trevally)planHunt(s);
    return s;
}

typedef struct {Point p;double size,light;} CrossingPose;
static CrossingPose travel(const ShoalClock *s,int i,double t){
    int arrived=0;
    while(s->next && t>=releaseAt+crossing){
        arrived=1;
        s=s->next;t-=releaseAt+crossing-settleAt;
    }
    const Fry *f=&s->fish[i];
    if(!s->next || t<=releaseAt){
        if((s->next && t>=5) || (arrived && t<=5))
            return (CrossingPose){hover(s,f,t),f->size,1};
        double lens=projection(f,t);
        return (CrossingPose){swimTo(s,f,t),f->size*lens,lens};
    }
    const Fry *g=&s->next->fish[i];
    // A signal runs from the leading edge down each ribbon. Adjacent
    // swimmers bank together, with slightly different kick and glide times.
    double side=f->goal.x*s->dir;
    double lane=f->goal.y*.026+side*.006+s->phase;
    double delay=fmin(.85,fmax(0,.42-.00067*side+.085*sin(lane)+.045*cos(f->phase)));
    double age=t-releaseAt;
    double u=unit((age-delay)/(crossing-.96+.09*cos(lane)));
    double k=smooth(u);
    Point a=hover(s,f,t),b=hover(s->next,g,t-crossing-releaseAt+settleAt);
    double arc=sin(3.14159265*u);
    arc*=arc;
    double distance=hypot(g->goal.x-f->goal.x,g->goal.y-f->goal.y);
    double sweep=sin(lane+.26*sin(f->phase));
    double kick=sin(6.2831853*u);
    double bend=s->visit.species==CLOCK_FLYING?-23:s->visit.species==CLOCK_CHROMIS?14:0;
    double bank=(bend+44*sweep+18*kick)*arc;
    double room=1-unit((fabs(a.y+(b.y-a.y)*k)-104)/91);
    double run=(30+12*cos(lane)+.045*distance)*kick+13*sin(lane+u*4);
    Point p={a.x+(b.x-a.x)*k+s->dir*arc*run,a.y+(b.y-a.y)*k+room*bank};
    double lens=1-arc*(.14+.085*cos(lane));
    return (CrossingPose){p,(f->size+(g->size-f->size)*k)*lens,lens};
}
