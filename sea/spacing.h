// Read all positions from the same tick. A fish in a chase can be seen by
// the others, but its route to the food, claw or mouth must remain intact.
static int canYield(int i){
    return !swim[i].panic && !swim[i].alert && i!=hunter.target && i!=crab.target && i!=eating &&
           (foodLeft<=0 || ab(fish[i].x-goal.x)>Q(60) || ab(fish[i].y-goal.y)>Q(44)) &&
           (!active(BIG) || distanceX(fish,fish[i].x,fish[i].y)>25);
}
static void spaceSchools(void){
    int list[N],n=0;
    Pt shift[N]={0};
    int yielding[N]={0};
    for(int i=1;i<N;i++)if(exposed(i) && fish[i].x>=-Q(65) && fish[i].x<=Q(span+65)){
        list[n++]=i;
        // A visitor joining a file or following food gives way too.
        yielding[i]=(inSchool(i) || (openFry(i) && (swim[i].guide || swim[i].meal))) && canYield(i);
    }
    for(int j=0;j<n;j++){
        int i=list[j];
        Fish a=fish[i];
        for(int k=0;k<j;k++){
            int b=list[k];
            if(!yielding[i] && !yielding[b])continue;
            Fish other=fish[b];
            int x=a.x-other.x,y=a.y-other.y;
            int width=Q(halfw[a.kind]+halfw[other.kind]+6);
            int height=Q(halfh[a.kind]+halfh[other.kind]+6)+
                       min(Q(5),10*(ab(a.tilt)+ab(other.tilt)));
            if(ab(x)>width+Q(34) || ab(y)>height+Q(14))continue;
            // Anticipate closing speed. A passing pair needs room above
            // and below. A follower can instead coast behind its neighbour.
            int vx=a.dir*swim[i].dx-other.dir*swim[b].dx;
            int vy=swim[i].dy-swim[b].dy;
            int meet=a.dir!=other.dir;
            int across=ab(x)+cap((x>0?vx:-vx)*(meet?6:3),-Q(32),Q(6));
            int depth=ab(y)+cap((y>0?vy:-vy)*2,-Q(12),Q(5));
            int dx=width-max(0,across),dy=height-max(0,depth);
            if(dx<=0 || dy<=0)continue;
            int share=yielding[i] && yielding[b]?2:1;
            int along=!meet && ab(x)>width/2 && dx*2<dy*3;
            int pushX=0,pushY=0;
            if(along){
                pushX=(x>0?1:-1)*mul(dx,smooth(dy/7))/(3*share);
            }else{
                int side=y? (y>0?1:-1) : (a.pass<other.pass?1:-1);
                if(!yielding[b]){
                    if(other.y<height+Q(12))side=1;
                    if(other.y>Q(170)-height)side=-1;
                }else if(!yielding[i]){
                    if(a.y<height+Q(12))side=-1;
                    if(a.y>Q(170)-height)side=1;
                }
                pushY=side*mul(dy,smooth(dx/9))/(3*share);
            }
            if(yielding[i]){shift[i].x+=pushX;shift[i].y+=pushY;}
            if(yielding[b]){shift[b].x-=pushX;shift[b].y-=pushY;}
        }
    }
    for(int j=0;j<n;j++){
        int i=list[j];
        if(!yielding[i])continue;
        int dance=(int)(256*danceWeight(i));
        int pace=min(swim[i].dx/2,112)+dance;
        // Leave enough headroom to bank during a quick ensemble turn.
        int lift=203+dance*2;
        // Never accelerate a rapid leap just to separate two silhouettes.
        int up=min(lift,max(0,Q(7)+swim[i].dy));
        int down=min(lift,max(0,Q(7)-swim[i].dy));
        fish[i].x+=cap(shift[i].x,-pace,pace);
        fish[i].y=cap(fish[i].y+cap(shift[i].y,-up,down),Q(10),Q(173));
    }
}

// The flock, a dance mark and local avoidance can all ask for motion on
// the same tick. Bound the resulting displacement, not just each request.
static void coastThroughTurns(const Pt before[N]){
    for(int i=SCHOOL;i<EXTRA;i++)if(active(i)){
        Swim *a=swim+i;
        Fish *f=fish+i;
        int dx=f->x-before[i].x,dy=f->y-before[i].y;
        int contact=!canYield(i);
        if(a->age>1 && !contact){
            int steer=playingBallet()?156+(int)(danceWeight(i)*244):338;
            dx=follow(a->glideX,dx,steer);
            dy=follow(a->glideY,dy,steer);
        }
        // Contact can end later in this same tick (capture, food, exit).
        // Keep the speed bound through that handoff, including sharp turns.
        if(a->age>1){
            double speed=hypot(dx,dy);
            if(speed>Q(7)){
                dx=(int)(dx*Q(7)/speed);
                dy=(int)(dy*Q(7)/speed);
            }
            f->x=before[i].x+dx;
            f->y=cap(before[i].y+dy,Q(10),Q(173));
        }
        a->glideX=f->x-before[i].x;
        a->glideY=f->y-before[i].y;
        a->heading=follow(a->heading,f->dir*256,contact?128:72);
    }
}
