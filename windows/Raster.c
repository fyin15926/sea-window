#include "Raster.h"
#include "../Engine.h"
#include "../Strokes.h"
#include <math.h>
#include <stdlib.h>

// Cache four half-pixel alignments of each glyph. Only the height affects
// glyph scale, so changing the field of view never rebuilds the masks.
typedef struct { int radius; unsigned char *alpha; } Mask;
static Mask masks[128][4][4];
static int cachedHeight;

void releaseMasks(void){
    for(int c=0;c<128;c++)for(int s=0;s<4;s++)for(int k=0;k<4;k++)
        free(masks[c][s][k].alpha);
    memset(masks,0,sizeof(masks));
    cachedHeight=0;
}

// Union of round-ended segments; keep the maximum coverage at joins.
static void segment(Mask *m,double ax,double ay,double bx,double by,double radius){
    double dx=bx-ax,dy=by-ay,length2=dx*dx+dy*dy;
    int side=2*m->radius;
    int left=(int)fmax(0,floor(fmin(ax,bx)-radius-1));
    int top=(int)fmax(0,floor(fmin(ay,by)-radius-1));
    int right=(int)fmin(side,ceil(fmax(ax,bx)+radius+1));
    int bottom=(int)fmin(side,ceil(fmax(ay,by)+radius+1));
    for(int y=top;y<bottom;y++)for(int x=left;x<right;x++){
        double u=x+.5-ax,v=y+.5-ay;
        double k=length2?fmin(1,fmax(0,(u*dx+v*dy)/length2)):0;
        u-=k*dx; v-=k*dy;
        double coverage=radius+.5-sqrt(u*u+v*v);
        int a=(int)(255*fmin(coverage,1)+.5);
        if(a>m->alpha[y*side+x])m->alpha[y*side+x]=(unsigned char)a;
    }
}

static void bakeMask(Mask *m,int c,int size,int phase,double scale){
    StrokeStyle style=strokeStyle(c,size);
    double sx=style.x*scale,sy=style.y*scale,r=style.width*scale*.5;
    double extent=0;
    for(size_t i=0;i<sizeof(strokes)/sizeof(*strokes);i++){
        Stroke line=strokes[i];
        if(line.letter!=c)continue;
        for(int j=0;j<line.count;j++){
            StrokePoint p=line.points[j];
            extent=fmax(extent,fmax(fabs(p.x*sx),fabs(p.y*sy)));
        }
    }
    m->radius=(int)ceil(extent+r+1);
    m->alpha=calloc(4u*m->radius*m->radius,1);
    if(!m->alpha)return;
    double x=m->radius+(phase&1)*.5,y=m->radius+(phase>>1)*.5;
    for(size_t i=0;i<sizeof(strokes)/sizeof(*strokes);i++){
        Stroke line=strokes[i];
        if(line.letter!=c)continue;
        // A one-point stroke is a round dot.
        for(int j=line.count==1?0:1;j<line.count;j++){
            StrokePoint a=line.points[j?j-1:0],b=line.points[j];
            segment(m,x+a.x*sx,y+a.y*sy,x+b.x*sx,y+b.y*sy,r);
        }
    }
}

typedef struct { uint32_t *pixels; int w,h; double scale; } Frame;

static uint32_t blend(uint32_t dst,uint32_t rgb,unsigned alpha){
    if(alpha==255)return 0xff000000u|rgb;
    unsigned inv=255-alpha;
    unsigned a=alpha+((dst>>24)*inv+127)/255;
    unsigned r=(((rgb>>16)&255)*alpha+((dst>>16)&255)*inv+127)/255;
    unsigned g=(((rgb>>8)&255)*alpha+((dst>>8)&255)*inv+127)/255;
    unsigned b=((rgb&255)*alpha+(dst&255)*inv+127)/255;
    return (a<<24)|(r<<16)|(g<<8)|b;
}

static void blit(Frame *frame,Mask *m,int left,int top,uint32_t rgb){
    int side=m->radius*2;
    for(int j=top<0?-top:0;j<side && top+j<frame->h;j++){
        uint32_t *row=frame->pixels+(size_t)(top+j)*frame->w;
        const unsigned char *a=m->alpha+j*side;
        for(int i=left<0?-left:0;i<side && left+i<frame->w;i++)
            if(a[i])row[left+i]=blend(row[left+i],rgb,a[i]);
    }
}

static void stamp(void *context,double x,double y,int c,int size,uint32_t rgb){
    Frame *frame=context;
    int hx=(int)floor(x*frame->scale*2+.5),hy=(int)floor(y*frame->scale*2+.5);
    int phase=(hx&1)+2*(hy&1);
    Mask *m=&masks[c][size][phase];
    if(!m->alpha)bakeMask(m,c,size,phase,frame->scale);
    if(m->alpha)blit(frame,m,(hx-(hx&1))/2-m->radius,(hy-(hy&1))/2-m->radius,rgb);
}

// Eye stalks continuously change angle and length; draw them uncached.
static void eyeStalk(void *context,double x,double y,double tx,double ty,uint32_t rgb){
    Frame *f=context;
    double ax=x*f->scale,ay=y*f->scale,bx=tx*f->scale,by=ty*f->scale;
    double r=strokeStyle('|',1).width*f->scale*.5;
    int radius=(int)ceil(fmax(fabs(ax-bx),fabs(ay-by))*.5+r+1);
    int left=(int)floor((ax+bx)*.5)-radius,top=(int)floor((ay+by)*.5)-radius;
    Mask m={radius,calloc(4u*radius*radius,1)};
    if(!m.alpha)return;
    segment(&m,ax-left,ay-top,bx-left,by-top,r);
    blit(f,&m,left,top,rgb);
    free(m.alpha);
}
static const OceanPainter raster={stamp,eyeStalk};

void renderPortrait(uint32_t *pixels,int look){
    releaseMasks();
    Frame frame={pixels,PORTRAIT_W,PORTRAIT_H,PORTRAIT_W/110.};
    for(int i=0;i<PORTRAIT_W*PORTRAIT_H;i++)pixels[i]=0xff060c17;
    paintCrabPortrait(&raster,&frame,look);
}

static void roundCorners(Frame f){
    double radius=f.h*.085;
    for(int y=0;y<radius;y++)for(int x=0;x<radius;x++){
        double dx=radius-x-.5,dy=radius-y-.5;
        double a=radius+.5-sqrt(dx*dx+dy*dy);
        if(a>=1)continue;
        for(int i=0;i<4;i++){
            int col=(i&1)?f.w-1-x:x,row=(i&2)?f.h-1-y:y;
            uint32_t *v=f.pixels+row*f.w+col;
            *v=a<=0?0:blend(0,*v&0xffffff,(unsigned)(255*a+.5));
        }
    }
}

void renderFrame(uint32_t *pixels,int width,int height,int glass,int through){
    if(height!=cachedHeight){releaseMasks();cachedHeight=height;}
    // Tiny nonzero alpha keeps clear water draggable without click-through.
    uint32_t background=glass?(through?0:0x03000000u):0xff000000u;
    for(size_t i=0;i<(size_t)width*height;i++)pixels[i]=background;
    Frame frame={pixels,width,height,height/217.};
    paintOcean(&raster,&frame);
    if(!glass)roundCorners(frame);
}
