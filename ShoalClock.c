#include "ShoalClock.h"
#include "Strokes.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int hourCrossed(HourWatch *watch,time_t now,int reset,int *hour){
    if(reset || now<watch->sampled)watch->pendingUntil=0;
    if(!reset && now==watch->sampled)return 0;
    struct tm *p=localtime(&now);
    if(!p)return 0;
    int64_t key=((int64_t)p->tm_year*366+p->tm_yday)*24+p->tm_hour;
    int fire=!reset && watch->sampled && watch->hour!=key && p->tm_min==0 &&
             p->tm_sec<5 && now>watch->sampled && now-watch->sampled<=5;
    watch->sampled=now;watch->hour=key;
    *hour=p->tm_hour;
    return fire;
}

int clockDue(HourWatch *watch,time_t now,int reset,int enabled,int busy,int *hour){
    int crossed=hourCrossed(watch,now,reset,hour);
    if(!enabled || reset){
        watch->pendingUntil=0;
        return 0;
    }
    if(crossed){
        struct tm *local=localtime(&now);
        if(!local)return 0;
        watch->pendingHour=*hour;
        watch->pendingUntil=now+(60-local->tm_sec);
    }
    if(!watch->pendingUntil)return 0;
    if(now>=watch->pendingUntil){watch->pendingUntil=0;return 0;}
    if(busy)return 0;
    *hour=watch->pendingHour;
    watch->pendingUntil=0;
    return 1;
}

// Rounded centre lines for the readable part of the crossing. One fish takes
// more space along its body than across it. Sample in those units below.
typedef struct { double x,y; } Point;
static const Point paths[][23]={
    {{0,-103},{30,-99},{48,-84},{56,-58},{57,-16},{56,49},{51,78},{33,97},{0,103},{-32,97},{-50,78},{-57,48},{-57,-48},{-51,-78},{-33,-97},{0,-103}},
    {{-48,-65},{-25,-76},{6,-103},{6,102}},
    {{-54,-62},{-46,-83},{-27,-98},{3,-103},{32,-98},{51,-81},{56,-58},{53,-36},{39,-14},{-35,57},{-53,80},{-55,101},{56,101}},
    {{-51,-85},{-23,-101},{13,-102},{40,-94},{53,-77},{54,-48},{46,-26},{25,-9},{-8,-3},{24,1},{47,16},{56,38},{56,65},{44,87},{22,100},{-14,102},{-36,95},{-53,81}},
    {{30,102},{30,-101},{-59,34},{61,34}},
    {{50,-101},{-44,-101},{-50,-8},{-27,-20},{7,-24},{34,-17},{52,2},{57,28},{55,64},{43,86},{22,99},{-13,102},{-38,94},{-55,78}},
    {{42,-95},{15,-103},{-14,-99},{-39,-80},{-54,-46},{-57,4},{-54,55},{-43,82},{-22,99},{8,103},{38,94},{54,72},{57,40},{51,13},{32,-6},{3,-13},{-28,-7},{-54,14}},
    {{-58,-101},{56,-101},{52,-87},{23,-43},{-9,18},{-23,55},{-32,102}},
    {{0,-3},{-35,-13},{-51,-32},{-53,-60},{-44,-87},{-24,-100},{5,-103},{34,-96},{50,-78},{53,-50},{45,-25},{24,-9},{0,-3},{-36,9},{-55,33},{-56,67},{-39,92},{-8,103},{25,100},{51,80},{56,44},{42,15},{0,-3}}
};
static const int lengths[]={16,4,13,18,4,13,18,7,23};
enum { TONES=7, TAILS=3, LIMIT=2880, PODS=4 };
typedef struct { double delay,duration,behind,offset,phase,depth; } Route;
typedef struct {
    Point goal;
    double phase,size,beat,passTime,dodge;
    int tone;
    Route in,out;
} Fry;
typedef struct { int w,h; uint32_t *pixels; } Sprites;
struct ShoalClock {
    int width,height,dir,count,letter;
    ShoalVisit visit;
    double strike,level,intercept;
    double scale,phase;
    ShoalClock *next;
    Fry fish[LIMIT];
    Sprites school,hunter;
};

static double unit(double v){return fmax(0,fmin(v,1));}
static double noise(unsigned *seed){
    *seed=*seed*1664525u+1013904223u;
    return (*seed>>8)/16777216.;
}
ShoalVisit nextVisit(unsigned seed,int lastSpecies){
    const int kinds[]={CLOCK_FUSILIER,CLOCK_CHROMIS,CLOCK_FLYING};
    int choices[3],n=0;
    for(int i=0;i<3;i++)if(kinds[i]!=lastSpecies)choices[n++]=kinds[i];
    // Mix timer-derived seeds before drawing. A lone hunter is only eligible
    // with the midwater school, so it never appears in consecutive rounds.
    noise(&seed);
    int kind=choices[(int)(noise(&seed)*n)];
    int hunter=kind==CLOCK_FUSILIER && noise(&seed)<.55;
    return (ShoalVisit){seed,kind,hunter};
}
static uint32_t over(uint32_t dst,uint32_t src){
    unsigned a=255-(src>>24);
    if(!a)return src;
    uint32_t result=src;
    for(int i=0;i<32;i+=8)result+=((((dst>>i)&255)*a+127)/255)<<i;
    return result;
}
static uint32_t ink(uint32_t dst,unsigned rgb,double coverage){
    unsigned a=(unsigned)(255*unit(coverage)+.5);
    if(!a)return dst;
    uint32_t src=a<<24;
    for(int i=0;i<24;i+=8)src+=((((rgb>>i)&255)*a+127)/255)<<i;
    return over(dst,src);
}

// The same glyph vocabulary as sea/fish.h. Extra strokes describe fins,
// the long lower tail lobe of the flyingfish, and the trevally's silver flank.
typedef struct { int ch; double x,y,w,h; int part; } Mark;
enum { BODY, TAIL, EYE, FIN };
static const Mark fusilier[]={
    {'>',-9.6,0,1,1,TAIL},{'<',-3.2,0,1,1,BODY},{'o',3,0,1,1,EYE},{'>',9.6,0,1,1,BODY}
};
static const Mark chromis[]={
    {'>',-8,0,.86,.91,TAIL},{'<',-2.6,0,.94,1,BODY},{'o',3,0,.93,1,EYE},{'>',8.6,0,.85,.9,BODY},
    {'^',-1,-4.9,.78,.5,FIN},{'v',-1,4.9,.78,.5,FIN}
};
static const Mark flying[]={
    {'>',-11.8,0,.72,.75,TAIL},{'<',-7,0,.73,.7,BODY},{'=',-1.6,0,.89,.8,BODY},
    {'o',4.5,0,.85,.82,EYE},{'>',10.2,0,.98,.78,BODY},{'/',-12.7,3.4,.64,.72,TAIL},
    {'~',-4.4,-3.8,1.30,.72,FIN}
};
static const Mark jack[]={
    {'>',-43,0,2.7,2.7,TAIL},{'<',-29,0,2.1,2.15,TAIL},{'[',-15,0,1.8,2.1,BODY},
    {'=',-3,0,1.9,2,BODY},{']',9,0,1.8,2.1,BODY},{'o',23,0,2.15,2.15,EYE},
    {'>',37,0,2.35,2.5,BODY},{'^',-3,-14,1.6,1.55,FIN},{'v',-3,14,1.6,1.45,FIN},
    {'~',-17,-12,1.42,1.1,FIN},{'~',-17,12,1.42,1.1,FIN},
    {92,-50,-10,1.5,1.6,TAIL},{'/',-50,10,1.5,1.6,TAIL}
};

static unsigned pigment(int kind,int tone,int part){
    static const unsigned body[][5]={
        {0x9beaff,0x7adfff,0x64caff,0x69aaff,0xe9ffff},
        {0x72ffab,0x4affce,0x26ebd8,0x4ddaea,0xdbfff1},
        {0xcaefff,0x88ccff,0x80bfff,0x819fff,0xf2ffff}
    };
    if(part==EYE)return 0xfff9dc;
    if(kind==CLOCK_JACK)return part==BODY?0xb9eeff:part==TAIL?0x218fff:0x2480ff;
    if(tone>=5)return part==TAIL?0xff9841:tone==5?0xffd95d:0xfff3ad;
    if(kind==CLOCK_FUSILIER && part==TAIL)return 0xffcb26;
    if(kind==CLOCK_CHROMIS && part!=BODY)return part==TAIL?0x12b9b7:0x44ffaf;
    if(kind==CLOCK_FLYING && part!=BODY)return part==TAIL?0x3892ff:0x66edff;
    return body[kind==CLOCK_FUSILIER?0:kind==CLOCK_CHROMIS?1:2][tone];
}

// Restrict each stroke to its own neighbourhood, including both outlines.
static int bakeFish(Sprites *art,int kind,double scale,const Mark *marks,int count){
    int big=kind==CLOCK_JACK;
    int w=art->w=(int)ceil((big?128:40)*scale)+6;
    int h=art->h=(int)ceil((big?56:23)*scale)+6;
    int tones=big?1:TONES,n=w*h;
    // A narrow blue keyline separates the luminous strokes on light desktops.
    // Feather the outside so neighbouring fish keep their own silhouettes.
    double stroke=fmax(1.74,1.26*scale),rim=fmax(1.0,.76*scale);
    unsigned blue=kind==CLOCK_CHROMIS?0x09506a:kind==CLOCK_FLYING?0x213e7e:0x103e6b;
    double margin=(stroke+rim+1)/scale+.14;
    art->pixels=calloc((size_t)n*tones*TAILS,4);
    double *distance=malloc(n*sizeof(*distance));
    unsigned char *part=malloc(n);
    if(!art->pixels || !distance || !part){free(distance);free(part);return 0;}
    for(int tail=0;tail<TAILS;tail++){
        for(int i=0;i<n;i++)distance[i]=margin;
        for(int k=0;k<count;k++){
            Mark m=marks[k];
            if(m.part==TAIL){
                if(big)m.y+=(tail-1)*(m.x < -40?3:1);
                else {m.x+=(tail-1)*.65;m.h*=.84+.13*tail;}
            }
            StrokeStyle style=strokeStyle(m.ch,0);
            double radius=style.width*.53*sqrt(m.w*m.h);
            for(size_t j=0;j<sizeof(strokes)/sizeof(*strokes);j++){
                if(strokes[j].letter!=m.ch)continue;
                const StrokePoint *p=strokes[j].points;
                for(int i=1;i<strokes[j].count;i++){
                    double ax=m.x+p[i-1].x*style.x*m.w,ay=m.y+p[i-1].y*style.y*m.h;
                    double vx=m.x+p[i].x*style.x*m.w-ax,vy=m.y+p[i].y*style.y*m.h-ay;
                    double pad=margin+radius;
                    int left=(int)fmax(0,w*.5+(ax+fmin(vx,0)-pad)*scale);
                    int right=(int)fmin(w,w*.5+(ax+fmax(vx,0)+pad)*scale+1);
                    int top=(int)fmax(0,h*.5+(ay+fmin(vy,0)-pad)*scale);
                    int bottom=(int)fmin(h,h*.5+(ay+fmax(vy,0)+pad)*scale+1);
                    for(int y=top;y<bottom;y++)for(int x=left;x<right;x++){
                        double u=(x+.5-w*.5)/scale-ax,v=(y+.5-h*.5)/scale-ay;
                        double t=unit((u*vx+v*vy)/(vx*vx+vy*vy));
                        double d=hypot(u-t*vx,v-t*vy)-radius;
                        int index=y*w+x;
                        if(d<distance[index]){distance[index]=d;part[index]=m.part;}
                    }
                }
            }
        }
        for(int i=0;i<n;i++)if(distance[i]<margin){
            double edge=(distance[i]-.14)*scale;
            double border=unit(.5+(stroke-edge)/(rim+.6));
            double light=unit(.5+(stroke+rim-edge)/(rim+1));
            uint32_t outline=ink(0,0x99edff,.45*light*(1-border));
            outline=ink(outline,blue,.91*border);
            for(int tone=0;tone<tones;tone++)
                art->pixels[(tone*TAILS+tail)*n+i]=ink(outline,pigment(kind,tone,part[i]),.5-edge);
        }
    }
    free(distance);free(part);return 1;
}

static double smooth(double u){u=unit(u);return u*u*(3-2*u);}
static double gap(Point a,Point b){return hypot((a.x-b.x)/30.,(a.y-b.y)/14.2);}

static void recruit(ShoalClock *s,Point p,int group,unsigned *seed){
    if(s->count>=LIMIT)return;
    for(int i=0;i<s->count;i++)if(gap(p,s->fish[i].goal)<.74)return;
    Fry *f=&s->fish[s->count++];
    f->phase=noise(seed)*6.283;
    f->beat=9+noise(seed)*5;
    f->size=.82+.21*noise(seed);
    f->tone=group==4?5:(int)((p.y+108)/125+noise(seed)*1.21)+(group>=2);
    f->goal=p;
}
static void numeral(ShoalClock *s,int digit,int group,unsigned *seed){
    double cx=((double[]){-278,-103,103,278})[group];
    double sign=digit==9?-1:1;
    if(digit==9)digit=6;
    const Point *path=paths[digit];
    int n=lengths[digit];
    double length=0;
    for(int i=1;i<n;i++)length+=gap(path[i-1],path[i]);
    int intervals=(int)round(length);
    double walked=0;
    for(int i=1,k=0;i<n;i++){
        Point a=path[i-1],b=path[i];
        double d=gap(a,b);
        for(;k<=intervals && length*k/intervals<=walked+d+.0001;k++){
            double u=(length*k/intervals-walked)/d;
            Point p={cx+sign*(a.x+u*(b.x-a.x)),sign*(a.y+u*(b.y-a.y))};
            recruit(s,p,group,seed);
        }
        walked+=d;
    }
    if(digit==1)for(int j=-2;j<=2;j++)recruit(s,(Point){cx+6+27*j,102},group,seed);
}

// Distribute destinations between schools, then match the loose ranks to
// destinations front-to-back. Repartition for departure so the schools split
// and rejoin other neighbours rather than rewinding their entrance.
static void arrange(ShoalClock *s,int leaving,unsigned *seed){
    int order[LIMIT];
    double depth[LIMIT],along[LIMIT];
    int dir=leaving?-s->dir:s->dir;
    double bend=noise(seed)*6.28;
    for(int i=0;i<s->count;i++){
        Point p=s->fish[i].goal;
        depth[i]=p.y+18*sin(p.x*.01+bend)+12*(noise(seed)-.5);
        along[i]=dir*p.x+16*(noise(seed)-.5);
        int j=i;
        while(j && depth[order[j-1]]>depth[i]){order[j]=order[j-1];j--;}
        order[j]=i;
    }
    int start=0,pods=s->count>260?7:PODS;
    for(int g=0;g<pods;g++){
        int end=(g==pods-1)?s->count:(int)(s->count*(g+1+.3*(noise(seed)-.5))/pods);
        for(int i=start+1;i<end;i++){
            int id=order[i],j=i;
            while(j>start && along[order[j-1]]<along[id]){order[j]=order[j-1];j--;}
            order[j]=id;
        }
        double phase=noise(seed)*6.28;
        double wait=.08+.65*noise(seed);
        double period=2.54+.32*noise(seed);
        double center=(g-(pods-1)*.5)*195/(pods-1)+12*(noise(seed)-.5);
        double stride=11+2*noise(seed);
        for(int i=start;i<end;i++){
            int k=i-start;
            double fraction=end-start>1?(double)k/(end-start-1):0;
            Fry *f=&s->fish[order[i]];
            // Narrow nose, a thick middle, and a few stragglers.
            double width=pow(sin(3.14159*fraction),.56);
            double behind=k*stride*(fmin(1,45./(end-start)))+43*fraction*fraction*fraction+6*noise(seed);
            double cross=sin(k*2.4+phase)*width*(20+6*noise(seed));
            Route *r=leaving?&f->out:&f->in;
            *r=(Route){wait,period+.47*fraction+.06*noise(seed),behind,cross,phase,center};
        }
        start=end;
    }
}

static void planHunt(ShoalClock *s);
static ShoalClock *create(int width,int height,int hour,int minute,ShoalVisit visit,const unsigned char *mask,int deferRoutes){
    if(width<1 || height<1 || hour<0 || hour>=24 || minute<0 || minute>=60)return NULL;
    ShoalClock *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
    s->scale=fmin(6,fmin(width/1140.,height/820.));
    s->width=width;s->height=(int)ceil(414*s->scale);
    unsigned seed=visit.seed;
    s->visit=visit;
    s->visit.trevally=visit.species==CLOCK_FUSILIER && visit.trevally;
    s->strike=2.05+.33*noise(&seed);
    s->level=-36+92*noise(&seed);
    s->dir=(seed&1)?1:-1;
    s->phase=noise(&seed)*6.28;
    if(mask){
        // One small fish per occupied cell. Use the ink centroid so thin
        // diagonals survive and neighbouring strokes remain separated.
        s->letter=1;
        for(int y=0;y<LETTER_H;y+=8)for(int x=0;x<LETTER_W;x+=12){
            int mass=0,mx=0,my=0;
            for(int j=0;j<8;j++)for(int i=0;i<12;i++){
                int v=mask[(y+j)*LETTER_W+x+i];
                mass+=v;mx+=v*i;my+=v*j;
            }
            if(mass<255*28)continue;
            Fry *f=&s->fish[s->count++];
            f->goal=(Point){x+1.6+.8*mx/mass-LETTER_W/2,y+1.2+.8*my/mass-LETTER_H/2};
            f->phase=noise(&seed)*6.283;f->beat=9+noise(&seed)*4;
            f->size=.369+.032*noise(&seed);
            f->tone=(int)(y*3./LETTER_H+noise(&seed));
        }
        if(!s->count){free(s);return NULL;}
    }else{
        int number[]={hour/10,hour%10,minute/10,minute%10};
        for(int j=0;j<4;j++)numeral(s,number[j],j,&seed);
        for(int j=-1;j<=1;j+=2)for(int r=-1;r<=1;r++)
            recruit(s,(Point){0,j*45+r*13.8},4,&seed);
        // Keep junctions connected. Add individual spacing only after matching
        // all strokes, so a drifting neighbour cannot erase part of a numeral.
        for(int i=0;i<s->count;i++){
            Point *p=&s->fish[i].goal;
            p->x+=4.1*sin(p->y*.089+s->phase+p->x*.011)+(noise(&seed)-.5)*5.6;
            p->y+=(noise(&seed)-.5)*2.8;
        }
    }
    if(!deferRoutes){
        arrange(s,0,&seed);
        arrange(s,1,&seed);
        if(s->visit.trevally)planHunt(s);
    }
    const Mark *art=visit.species==CLOCK_FUSILIER?fusilier:visit.species==CLOCK_CHROMIS?chromis:flying;
    int count=visit.species==CLOCK_FUSILIER?sizeof(fusilier)/sizeof(*art):
              visit.species==CLOCK_CHROMIS?sizeof(chromis)/sizeof(*art):sizeof(flying)/sizeof(*art);
    if(!bakeFish(&s->school,visit.species,s->scale,art,count) ||
       (s->visit.trevally && !bakeFish(&s->hunter,CLOCK_JACK,s->scale,jack,sizeof(jack)/sizeof(*jack)))){
        freeShoal(s);return NULL;
    }
    return s;
}
ShoalClock *newShoal(int width,int height,int hour,int minute,ShoalVisit visit){
    return create(width,height,hour,minute,visit,NULL,0);
}
ShoalClock *newLetterShoal(int width,int height,const unsigned char *mask,ShoalVisit visit){
    visit.trevally=0;
    return mask?create(width,height,0,0,visit,mask,0):NULL;
}
int shoalHeight(const ShoalClock *s){return s?s->height:0;}
void freeShoal(ShoalClock *s){if(s){freeShoal(s->next);free(s->school.pixels);free(s->hunter.pixels);free(s);}}

// Sample a cached character fish in its own local axes. Bilinear filtering
// preserves the small strokes when a fish banks or glides by a subpixel.
static uint32_t mixPixel(uint32_t a,uint32_t b,unsigned t){
    const unsigned m=0x00ff00ffu;
    unsigned rb=(((a&m)*(256-t)+(b&m)*t)>>8)&m;
    unsigned ga=(((a>>8)&m)*(256-t)+((b>>8)&m)*t)&(m<<8);
    return rb|ga;
}
static uint32_t sampleFish(const uint32_t *src,int w,int h,double u,double v){
    if(u<0 || u>=w-1 || v<0 || v>=h-1)return 0;
    int x=(int)u,y=(int)v;
    const uint32_t *q=src+y*w+x;
    unsigned f=(unsigned)((u-x)*256);
    return mixPixel(mixPixel(q[0],q[1],f),mixPixel(q[w],q[w+1],f),(unsigned)((v-y)*256));
}
static void putFish(ShoalClock *s,const Sprites *art,uint32_t *pixels,Point p,double angle,double yaw,double size,int tone,int tail,unsigned glint){
    double cx=s->width*.5+p.x*s->scale,cy=s->height*.5+p.y*s->scale;
    double a=cos(angle),b=sin(angle);
    int w=art->w,h=art->h;
    double hw=(w*fabs(a*yaw)+h*fabs(b))*size*.5,hh=(h*fabs(a)+w*fabs(b*yaw))*size*.5;
    int x0=(int)fmax(0,cx-hw),x1=(int)fmin(s->width,cx+hw+1);
    int y0=(int)fmax(0,cy-hh),y1=(int)fmin(s->height,cy+hh+1);
    if(x1<=x0)return;
    const uint32_t *src=art->pixels+(tone*TAILS+tail)*w*h;
    const uint32_t *bright=glint?art->pixels+((tone==5?6:4)*TAILS+tail)*w*h:NULL;
    // Integrate over the footprint of a pixel for distant fish. The subpixel
    // samples converge as the fish approaches, keeping thin strokes steady.
    double radius=fmax(0,.34*(1/size-1.22));
    a/=size;b/=size;
    for(int j=y0;j<y1;j++){
        uint32_t *dst=pixels+(size_t)j*s->width;
        double u=(w-1)*.5+((x0+.5-cx)*a*s->dir+(j+.5-cy)*b)/yaw;
        double v=(h-1)*.5-(x0+.5-cx)*b*s->dir+(j+.5-cy)*a;
        for(int i=x0;i<x1;i++,u+=a*s->dir/yaw,v-=b*s->dir){
            uint32_t color;
            if(radius>0){
                uint32_t top=mixPixel(sampleFish(src,w,h,u-radius,v-radius),
                                      sampleFish(src,w,h,u+radius,v-radius),128);
                uint32_t bottom=mixPixel(sampleFish(src,w,h,u-radius,v+radius),
                                         sampleFish(src,w,h,u+radius,v+radius),128);
                color=mixPixel(top,bottom,128);
            }else color=sampleFish(src,w,h,u,v);
            if(!color)continue;
            if(glint)color=mixPixel(color,sampleFish(bright,w,h,u,v),glint);
            dst[i]=over(dst[i],color);
        }
    }
}

// Each rank closes the distance in the last part of its own journey.
// Interpolate depth, then project by 1/z. Stay at z=1 while telling time.
static double projection(const Fry *f,double t){
    const Route *r=t>SHOAL_SECONDS*.5?&f->out:&f->in;
    double remaining=r->delay+r->duration-fmin(t,SHOAL_SECONDS-t);
    double farDepth=2.14+.25*sin(r->phase)+.10*cos(f->phase);
    return 1/(1+(farDepth-1)*smooth((remaining+.06)/1.46));
}

static Point hover(const ShoalClock *s,const Fry *f,double t){
    double drift=t-SHOAL_SECONDS*.5;
    double ripple=f->goal.x*.013*s->dir+f->goal.y*.009-t*2.45+s->phase;
    double aim=f->goal.y+4*sin(ripple)+f->size*1.1*sin(f->phase+t*2.8);
    double glide=17*drift+f->size*1.6*sin(t*3+f->phase)+4*sin(ripple*.8);
    return (Point){f->goal.x+s->dir*glide,aim};
}

// The passing schools follow bends in space. A pulse of speed travels down
// each school, then the leading ranks fan out and slow into the numerals.
static Point course(const ShoalClock *s,const Fry *f,double t){
    int leaving=t>SHOAL_SECONDS*.5;
    const Route *r=leaving?&f->out:&f->in;
    int dir=leaving?-s->dir:s->dir;
    double time=leaving?SHOAL_SECONDS-t:t;
    double u=unit((time-r->delay)/r->duration);
    double half=s->width/(2*s->scale);
    double wake=time*4.1-r->behind*.012+r->phase;
    double begin=-half-51-r->behind;
    double run=(half+305)*r->duration/2.85;
    double x=begin+(dir*f->goal.x-begin)*smooth(u)+run*u*(1-u)*(1-u);
    double passing=1-smooth((u-.28)/.68);
    double path=x*.010+r->phase;
    x+=passing*(12*sin(wake)+4*sin(f->phase+time*4.5));
    double lens=projection(f,t);
    double y=r->depth*(.66+.34*lens)+36*sin(path)+14*sin(x*.004+s->phase)
             +lens*(r->offset*(.88+.16*cos(wake))+3*sin(time*3+f->phase));
    // Reef chromis rise from tight groups, make short feeding darts,
    // then drop back towards cover. Flyingfish travel in the upper band.
    if(s->visit.species==CLOCK_CHROMIS){
        double dart=smooth((sin(t*5.1+f->phase)-.46)/.54);
        y=84+.40*r->depth+14*sin(path)+r->offset*.69-16*dart;
        x+=passing*(9*dart+7*sin(wake));
    }else if(s->visit.species==CLOCK_FLYING){
        double runUp=smooth((u-.16)/.23);
        double arc=unit((u-.39)/.42);
        y=-82+.39*r->depth+.56*r->offset+7*sin(path);
        // A few fish in the front ranks speed up, glide, then re-enter.
        if(r->behind<112 && r->depth<0){
            y-=44*4*arc*(1-arc);
            x+=passing*(runUp*63-25);
        }
    }
    Point hold=hover(s,f,t);
    return (Point){x*dir+(hold.x-f->goal.x)*(1-passing),y*passing+hold.y*(1-passing)};
}

// The jack pursues one fish from below, then continues past the school.
// Plan the encounter from the actual paths. Sample in animation time so a
// slow frame or a second display does not change the course of the chase.
static Point jackAt(const ShoalClock *s,double t){
    double v=(t-s->strike)/1.27;
    double reach=s->width/(2*s->scale)+100;
    double x=reach*(v+.09*sin(v*3.14159265))+s->intercept*(1-v*v);
    double y=s->level+(142-s->level)*smooth(-v)+48*smooth(v)+7*sin(v*5+s->phase)*v;
    return (Point){s->dir*x,y};
}
static void planHunt(ShoalClock *s){
    double best=1e9,level=s->level;
    for(int i=0;i<s->count;i++){
        Point p=course(s,&s->fish[i],s->strike);
        double score=fabs(p.x)*.45+fabs(p.y-level);
        if(score<best){
            best=score;s->level=p.y;
            s->intercept=p.x*s->dir-25;
        }
    }
    for(int i=0;i<s->count;i++){
        Fry *f=&s->fish[i];
        double low=s->strike-1.27,high=s->strike+1.27;
        for(int j=0;j<12;j++){
            double t=(low+high)*.5;
            if((course(s,f,t).x-jackAt(s,t).x)*s->dir>14)low=t;
            else high=t;
        }
        double dy=course(s,f,high).y-jackAt(s,high).y;
        double alert=1-smooth(fabs(dy)/83);
        f->passTime=high;
        f->dodge=(dy<0?-1:1)*alert*(32+7*cos(f->phase));
    }
}
static Point swimTo(const ShoalClock *s,const Fry *f,double t){
    Point p=course(s,f,t);
    if(!f->dodge || t>3.88)return p;
    double dt=t-f->passTime;
    double flinch=smooth((dt+.32)/.29)*(1-smooth((dt-.06)/.37))*(1-smooth((t-3.5)/.38));
    p.y+=f->dodge*flinch;
    p.x+=s->dir*fabs(f->dodge)*.45*flinch;
    return p;
}

// Soft separation in body-length units. Keep both fish involved in a close
// pass, allowing each to give way a little instead of clipping through.
static void giveWay(Point *p,const ShoalClock *s,const double *sizes){
    for(int step=0;step<(s->count>200?1:3);step++)for(int i=1;i<s->count;i++){
        for(int j=0;j<i;j++){
            double dx=p[i].x-p[j].x,dy=p[i].y-p[j].y;
            if(fabs(dx)>33 || fabs(dy)>16)continue;
            double d2=dx*dx/(31*31)+dy*dy/(15*15);
            double space=(sizes[i]+sizes[j])*.5;
            if(d2>=space*space)continue;
            double adjust=.40*(space/sqrt(d2+.022*space*space)-1);
            p[i].x+=dx*adjust;p[i].y+=dy*adjust;
            p[j].x-=dx*adjust;p[j].y-=dy*adjust;
        }
    }
}

// Fade a feathered shadow in under the assembled digits. Composite the
// shadows first, so one fish never dims its neighbour or its bright rim.
static void shade(const ShoalClock *s,uint32_t *pixels,Point p,double strength,double radius){
    double cx=s->width*.5+p.x*s->scale,cy=s->height*.5+p.y*s->scale;
    double rx=radius*s->scale,ry=rx*.71;
    int left=(int)fmax(0,cx-rx),right=(int)fmin(s->width,cx+rx+1);
    int top=(int)fmax(0,cy-ry),bottom=(int)fmin(s->height,cy+ry+1);
    for(int y=top;y<bottom;y++){
        double dy=(y+.5-cy)/ry;
        uint32_t *row=pixels+(size_t)y*s->width;
        for(int x=left;x<right;x++){
            double dx=(x+.5-cx)/rx;
            double fade=1-dx*dx-dy*dy;
            if(fade<=0)continue;
            row[x]=ink(row[x],0x164978,strength*fade*fade);
        }
    }
}
#include "ShoalFlow.inc"

void drawShoal(ShoalClock *s,double t,uint32_t *pixels){
    memset(pixels,0,(size_t)s->width*s->height*4);
    double duration=shoalDuration(s);
    if(t<0 || t>=duration)return;
    Point path[3][LIMIT];
    double sizes[LIMIT],lens[LIMIT],body[LIMIT];
    for(int j=0;j<3;j++){
        double instant=t+(j-1)*.058;
        for(int i=0;i<s->count;i++){
            CrossingPose pose=travel(s,i,instant);
            path[j][i]=pose.p;
            sizes[i]=pose.size;
            if(j==1){lens[i]=pose.light;body[i]=pose.size;}
        }
        if(!s->letter)giveWay(path[j],s,sizes);
    }
    double shadow=.18*smooth((fmin(t,duration-t)-2.35)/1.24);
    for(int i=0;i<s->count;i++){
        Point left=path[0][i],mid=path[1][i],right=path[2][i];
        path[1][i]=(Point){(left.x+2*mid.x+right.x)/4,(left.y+2*mid.y+right.y)/4};
        if(shadow>0)shade(s,pixels,path[1][i],shadow*smooth((lens[i]-.60)/.40),5+24*body[i]);
    }
    for(int i=0;i<s->count;i++){
        const Fry *f=&s->fish[i];
        Point pose=path[1][i];
        Point a=travel(s,i,t-.085).p,b=travel(s,i,t+.085).p;
        double vx=(b.x-a.x)*s->dir,vy=b.y-a.y;
        double tilt=.64*tanh(vy/(.64*(9+fabs(vx))));
        double yaw=1;
        if(s->next && t>releaseAt && t<duration-releaseAt){
            // Project the flank as a fish turns towards the viewer. Reverse
            // the nose at the narrowest point, never spin the belly upwards.
            double bank=smooth((t-releaseAt)/.32)*smooth((duration-releaseAt-t)/.32);
            double turn=bank*smooth((1-vx)/7);
            double pitch=.96*tanh(vy/(.96*(3+fabs(vx))));
            tilt+=(pitch-tilt)*bank;
            yaw=(turn<.5?1:-1)*(.34+.66*fabs(1-2*turn));
        }
        double glint=cos(t*2.4-pose.x*.008*s->dir+s->phase+.22*cos(f->phase));
        double shine=f->tone==5?.5+.5*sin(t*6.283):.82*smooth((glint-.8)*5);
        double beat=f->phase+f->beat*t+1.5*sin(t*2.4+f->phase);
        if(s->visit.species==CLOCK_CHROMIS)beat+=1.1*sin(t*5.1+f->phase);
        if(f->dodge)beat+=4*smooth((t-f->passTime+.33)/.34);
        int tail=(int)round(1+sin(beat));
        if(s->visit.species==CLOCK_FLYING && (t<4 || t>duration-4)){
            const ShoalClock *p=s;
            if(t>4)while(p->next)p=p->next;
            const Route *r=t>4?&p->fish[i].out:&f->in;
            double u=(fmin(t,duration-t)-r->delay)/r->duration;
            if(r->behind<112 && r->depth<0 && u>.39 && u<.81)tail=1;
        }
        shine*=smooth((lens[i]-.78)/.22);
        putFish(s,&s->school,pixels,pose,tilt+.047*cos(beat),yaw,body[i],f->tone,tail,(unsigned)(256*shine));
    }
    if(s->visit.trevally && fabs(t-s->strike)<1.27){
        Point a=jackAt(s,t-.03),b=jackAt(s,t+.03);
        double tilt=atan2(b.y-a.y,fabs(b.x-a.x));
        double kick=sin(t*16+s->phase+3*smooth((t-s->strike+.4)/.42));
        double size=.65+.26*(1-smooth(fabs(t-s->strike)/1.27));
        putFish(s,&s->hunter,pixels,jackAt(s,t),tilt,1,size,0,(int)round(1+kick),0);
    }
}

int splitLetter(LetterPages *pages,const uint16_t *text,int length){
    *pages=(LetterPages){0};
    if(!text || length<=0 || length>LETTER_MAX)return 0;
    int total=0;
    for(int i=0;i<length;i++){
        uint16_t c=text[i];
        if(c>=32&&c<=126)total++;
        else if(c>=0x4e00&&c<=0x9fff)total+=2;
        else{
            static const uint16_t allowed[]={0xff0c,0x3002,0xff01,0xff1f,0x3001,0xff1a,0xff1b,
                                            0x2014,0x2026,0x300a,0x300b,0xff08,0xff09};
            size_t n=0;while(n<sizeof(allowed)/sizeof(*allowed)&&allowed[n]!=c)n++;
            if(n==sizeof(allowed)/sizeof(*allowed))return 0;
            total+=2;
        }
    }
    if(total>LETTER_MAX)return 0;
    // Balance the pages so a five-character greeting ends with two
    // characters. Never split a wide glyph at the edge of the mask.
    int i=0;
    while(i<length){
        while(i<length && text[i]==' '){i++;total--;}
        if(i==length)break;
        if(pages->count>=LETTER_PAGES)return 0;
        int parts=(total+LETTER_COLUMNS-1)/LETTER_COLUMNS;
        int target=(total+parts-1)/parts;
        int width=0,n=0;
        uint16_t *line=pages->lines[pages->count++];
        while(i<length && width<target){
            int cost=text[i]>126?2:1;
            if(width+cost>LETTER_COLUMNS)break;
            line[n++]=text[i++];width+=cost;
        }
        total-=width;
        while(n&&line[n-1]==' ')line[--n]=0;
    }
    return pages->count;
}

int clockMessage(LetterPages *pages,uint16_t out[LETTER_MAX+1],const uint16_t *text,int length){
    static const uint16_t rest[]={0x4f11,0x606f,0x4e00,0x4e0b}; // 休息一下
    if(length<0 || (!text && length))return 0;
    while(length && (*text==' ' || *text==0x3000)){text++;length--;}
    while(length && (text[length-1]==' ' || text[length-1]==0x3000))length--;
    if(!length){text=rest;length=4;}
    if(!splitLetter(pages,text,length))return 0;
    for(int i=0;i<length;i++)out[i]=text[i];
    out[length]=0;
    return 1;
}
