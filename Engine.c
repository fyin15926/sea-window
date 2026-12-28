#include "Engine.h"
#include <string.h>
#include <assert.h>
#include <stdlib.h>

#ifdef __APPLE__
#include "Strokes.h"
// Keep the creator credit in both Mac slices without drawing it on the water.
__attribute__((used, section("__TEXT,__credits")))
static const char seaWindowCredit[] = "海窗 · 作者 奇思麦";

static CGMutablePathRef pen[128];
static CGPathRef strokePaths[128][4];
static void addStroke(int c,const StrokePoint *p,int len){
    if(!pen[c])pen[c]=CGPathCreateMutable();
    CGPathMoveToPoint(pen[c],NULL,p[0].x,p[0].y);
    if(len==1)CGPathAddLineToPoint(pen[c],NULL,p[0].x+.0001,p[0].y);
    for(int i=1;i<len;++i)CGPathAddLineToPoint(pen[c],NULL,p[i].x,p[i].y);
}
static void prepare(void){
    if(strokePaths['o'][0])return;
    for(size_t i=0;i<sizeof(strokes)/sizeof(*strokes);i++)
        addStroke(strokes[i].letter,strokes[i].points,strokes[i].count);
    for(int c=1;c<128;c++)if(pen[c]){
        for(int i=0;i<4;i++){
            StrokeStyle style=strokeStyle(c,i);
            CGAffineTransform scale=CGAffineTransformMakeScale(style.x,style.y);
            CGPathRef center=CGPathCreateCopyByTransformingPath(pen[c],&scale);
            strokePaths[c][i]=CGPathCreateCopyByStrokingPath(center,NULL,style.width,kCGLineCapRound,kCGLineJoinRound,2);
            CGPathRelease(center);
        }
        CGPathRelease(pen[c]);pen[c]=NULL;
    }
}
void drawLetter(CGContextRef ctx,int c,int size,CGFloat x,CGFloat y,CGFloat zoom,uint32_t rgb){
    if(!strokePaths[c][size])prepare();
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,x,y);
    if(zoom!=1)CGContextScaleCTM(ctx,zoom,zoom);
    CGContextSetRGBFillColor(ctx,((rgb>>16)&255)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,1);
    CGContextAddPath(ctx,strokePaths[c][size]);
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);
}
static void macGlyph(void *ctx,double x,double y,int c,int size,uint32_t color){
    drawLetter(ctx,c,size,x,y,1,color);
}
// Shear the vertical bar glyph to connect a mobile eye to its socket.
static void macStalk(void *ctx,double x,double y,double tipX,double tipY,uint32_t color){
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,(x+tipX)/2,(y+tipY)/2);
    CGContextConcatCTM(ctx,CGAffineTransformMake(1,0,(x-tipX)/11.856,(y-tipY)/11.856,0,0));
    drawLetter(ctx,'|',1,0,0,1,color);
    CGContextRestoreGState(ctx);
}
// AtlasArt renders individual specimens outside the full-frame entry point.
static const OceanPainter mac={macGlyph,macStalk};
static const OceanPainter *painter=&mac;
#else
static const OceanPainter *painter;
#endif
static void *world;
static void glyph(double x,double y,int c,int size,unsigned color){
    painter->glyph(world,x+.5,y+.5,c,size,color);
}
static void stalkGlyph(double x,double y,double tipX,double tipY,unsigned color){
    painter->stalk(world,x+.5,y+.5,tipX+.5,tipY+.5,color);
}
static int span=217;
#include "simulation.inc"

// Keep the middle of the scene in view and maintain local distances during
// a resize. The horse remains attached to its frond on the outer edge.
void setOceanAspect(double ratio){
    int next=cap((int)(217*ratio+.5),217,32768);
    if(next==span)return;
    int before=population(),delta=Q(next-span),shift=delta/2;
    Habitat previous=bay;
    span=next;
    mapHabitat();
    if(hunter.station)leaveClinic();
    hunter.cover=hunter.ledge=hunter.returning=0;
    swim[CLEANER].anchor=Q(bay.clinic);
    int limit=population();
    // Keep trail samples in each school's local coordinates.
    for(int g=0;g<GROUPS;g++)if(pods[g].dir)pods[g].origin+=shift;
    if(pony.dir<0){pony.x+=delta;if(pony.preyX)pony.preyX+=delta;}
    int dx=cap(crab.x+shift,Q(47),Q(span-48))-crab.x;
    crab.x+=dx;crab.tip.x+=dx;crab.origin.x+=dx;crab.prize.x+=dx;
    life.burrow=cap(life.burrow+dx,Q(47),Q(span-48));
    life.destination=cap(life.destination+dx,Q(47),Q(span-48));
    life.morsel.x+=dx;
    if(life.routine==DASH && life.scrap)life.morsel.x=life.destination+life.side*Q(33);
    crab.home=cap(crab.home+dx,Q(47),Q(span-48));
    crab.refuge=cap(crab.refuge+dx,Q(48),Q(span-49));
    for(int j=0;j<FLECKS;j++)if(motes[j].life){
        motes[j].x+=shift;
        if(motes[j].x<0 || motes[j].x>Q(span))motes[j].life=0;
    }
    goal.x=cap(goal.x+dx,Q(9),Q(span-10));
    // An oyster belongs to the coastline, which can change on resize.
    if(crab.mode==PROBE || life.routine==CRUSH)state(ROAM);
    for(int i=0;i<COUNT(air);i++)if(air[i].life>=0)air[i].x+=shift;
    for(int i=0;i<N;i++){
        if(active(i)){
            int offset=i==crab.target?dx:shift;
            // Move a resident with its refuge, even if the channel is widened
            // by a full display. An animal being chased keeps its trajectory.
            if(i!=crab.target && i!=hunter.target){
                if(i>=REEF && i<SCHOOL)offset=Q(bay.coral-previous.coral);
                if(i==CLEANER)offset=Q(bay.clinic-previous.clinic);
                if(i==DART)offset=Q(bay.hole-previous.hole);
                if(i==GUARD)offset=Q(bay.sand-previous.sand);
            }
            fish[i].x+=offset;
            if(fish[i].kind==BUTTERFLY)swim[i].action=0;
            int margin=halfw[fish[i].kind]+22;
            if(delta<0 && (fish[i].x < -Q(margin) || fish[i].x>Q(span+margin))){
                retire(i);
                if(i==BIG)hunter=(Hunter){.target=-1};
            }
        }else if(i>=before && i<limit && !(crab.mode==CARRY && crab.held==i)){
            visitor(i,1);
        }
    }
    findRoots();
    if(tide.on || tide.plantsOnly)tuneKelp(&tide.sound,.04);
    if(t==0){
        openShoals();
    }
}
void beginOcean(uint32_t seed,uint32_t progress){
#ifdef __APPLE__
    prepare();
#endif
    setOceanMusic(NULL,REEF_BEATS,0);
    span=217;
    start_seeded(seed);restore_growth(progress);
}
void advanceOcean(int frames){while(frames-->0)tick();}
void paintOcean(const OceanPainter *paint,void *context){
    const OceanPainter *previous=painter;
    void *saved=world;
    painter=paint;world=context;
    compose();
    painter=previous;world=saved;
}
#ifdef __APPLE__
void drawOcean(CGContextRef ctx,CGRect rect){
    CGContextSaveGState(ctx);
    CGContextClipToRect(ctx,rect);
    CGContextTranslateCTM(ctx,rect.origin.x,CGRectGetMaxY(rect));
    CGContextScaleCTM(ctx,rect.size.height/217.,-rect.size.height/217.);
    CGContextSetShouldAntialias(ctx,true);
    paintOcean(&mac,ctx);
    CGContextRestoreGState(ctx);
}
#endif

int sightings(Sighting out[MAX_SIGHTINGS]){
    static const char *names[]={
        "东星斑","蓝鳍鲹","清洁鱼","黄尾乌尾鮗",NULL,"人字蝶鱼",
        "座头鲸",NULL,"蓝绿雀鲷","雷达鱼","虾虎鱼","飞鱼"
    };
    static const int guideIDs[]={6,7,8,9,9,10,11,11,12,13,14,15};
    Sighting list[COUNT(names)]={0};
    int fleeing=0,regrouping=0,schoolingNow=0,joining=0,grazing=0,sheltering=0;
    for(int i=0;i<N;i++)if(visible(i)){
        int kind=fish[i].kind;
        int key=kind==YOUNG_WHALE?HUMPBACK:kind==LARGE_FUSILIER?FUSILIER:kind;
        Sighting *item=list+key;
        item->name=names[key];item->guideID=guideIDs[key];
        item->count++;
        Swim a=swim[i];
        switch(key){
        case GROUPER: case JACK:
            item->behavior=hunter.cleaning?"张嘴接受清洁":hunter.station?"接近清洁站":
                hunter.returning?"退回礁旁":hunter.locked?(key==JACK?"追击猎物":"突袭"):hunter.target>=0?"盯住猎物":
                hunter.cover && a.dx<95?"礁旁伏击":"巡游";break;
        case WRASSE:item->behavior=hunter.cleaning?"清理嘴边和鳃盖":"清洁站附近";break;
        case FUSILIER:
            fleeing+=a.escape>0;regrouping+=a.rejoin>0 && inSchool(i);
            schoolingNow+=inSchool(i);joining+=!!a.guide;grazing+=!!a.meal;
            item->behavior=fleeing>1?"分散避险":fleeing?"急转闪避":
                regrouping?"重新聚群":grazing>1?"分头抢食":grazing?"追逐浮食":joining?"散鱼跟队":schoolingNow?"结群穿行":"游弋";
            break;
        case BUTTERFLY:
            if(waitsForMate())item->behavior="等候同伴";
            else if(a.action && fish[i].tilt>90)item->behavior="低头啄食";
            else if(!item->behavior)item->behavior="沿礁觅食";
            break;
        case HUMPBACK:
            item->behavior=visible(CALF) && visible(BIG)?"母幼同行":
                kind==YOUNG_WHALE?"幼鲸":"过境";break;
        case CHROMIS:
            sheltering+=!!a.alarm;
            if(sheltering)item->behavior="钻入珊瑚";
            else if(!item->behavior || a.meal)item->behavior=a.meal?"追逐浮食":"珊瑚上方悬游";
            break;
        case DARTFISH:item->behavior=a.alarm?"回洞避险":a.meal?"追逐浮食":a.action?"啄食":"迎流悬停";break;
        case SHRIMPGOBY:item->behavior=a.action?"甩尾报警":a.alarm?"缩回沙洞":"为枪虾放哨";break;
        case FLYING:item->behavior=a.action?"跃出水面":"近表层疾游";break;
        }
    }
    int n=0;
    for(int k=0;k<COUNT(list);k++)if(list[k].count)out[n++]=list[k];
    if(horseVisible())out[n++]=(Sighting){"库达海马",pony.sip?"吸食浮游生物":pony.anchor?"卷尾攀附":"缓游",1,16};
    assert(n<=MAX_SIGHTINGS);
    return n;
}

// Render the same glyphs into a menu thumbnail synchronously on the main
// thread. The temporary neutral pose never ticks the simulation.
void paintCrabPortrait(const OceanPainter *paint,void *context,int look){
    if(look<0 || look>=CRAB_LOOKS)return;
    Habits habits=life;life=(Habits){0};
    Resident saved=crab;
    int previous=lookID,clock=t;
    const OceanPainter *savedPainter=painter;
    void *savedWorld=world;
    crab=(Resident){.x=Q(55),.y=Q(37),.extension={256,256},.blink=40,.meals=9,.arm=1};
    lookID=look;painter=paint;world=context;t=0;
    int on=tide.on;tide.on=0;
    drawCrab();
    tide.on=on;
    painter=savedPainter;world=savedWorld;t=clock;lookID=previous;crab=saved;life=habits;
}
#ifdef __APPLE__
void drawCrabPortrait(CGContextRef ctx,CGRect rect,int look){
    if(!ctx || look<0 || look>=CRAB_LOOKS)return;
    prepare();
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,rect.origin.x,CGRectGetMaxY(rect));
    CGContextScaleCTM(ctx,rect.size.width/110.,-rect.size.height/58.);
    paintCrabPortrait(&mac,ctx,look);
    CGContextRestoreGState(ctx);
}
#endif
