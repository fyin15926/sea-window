// 海窗 · a tiny theatre of type. All coordinates are Q8 in the prism's view.
// The one drawing primitive below places a single ASCII character.
#include "glyphs.h"
#include "bands.h"
#ifdef HOST
#include <assert.h>
#endif
typedef unsigned int U;
typedef unsigned short P;
typedef struct {int x,y;} Pt;

#define Q(x) ((x)*256)
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static int t;
static P *canvas;
static inline int sn(int a){return wave[a&1023];}
static inline int ab(int a){return a<0?-a:a;}
static inline int min(int a,int b){return a<b?a:b;}
static inline int max(int a,int b){return a>b?a:b;}
static inline int cap(int a,int b,int c){return min(max(a,b),c);}
static inline int mul(int a,int b){return (a*b)>>8;}
static int smooth(int v){v=cap(v,0,256);return (v*v*(768-2*v)+32768)>>16;}
static int lerp(int a,int b,int u){return a+mul(b-a,u);}
static U fade(U c,int light){
 if(light>=256)return c;
 if(light<=0)return 0;
 return ((((c&0xff00ff)*light)>>8)&0xff00ff)|((((c&0xff00)*light)>>8)&0xff00);
}
static U mix(U a,U b,int k){return fade(a,256-k)+fade(b,k);}
static char reflect(char a){
 switch(a){
 case '<':return '>';case '>':return '<';case '(':return ')';case ')':return '(';
 case '[':return ']';case ']':return '[';case '{':return '}';case '}':return '{';
 case '/':return '\\';case '\\':return '/';case 39:return 96;case 96:return 39;
 default:return a;
 }
}
static void type(int x,int y,int ch,int size,U c){
#ifdef HOST
 assert(ch>0 && ch<128 && letter[ch] && (unsigned)size<4);
#endif
 if(!c || x < -Q(15) || x>Q(231) || y< -Q(15) || y>Q(231))return;
 int hx=(x+64)>>7,hy=(y+64)>>7;
 mark(PANEL_X-(hx>>1),PANEL_Y+(hy>>1),(int[]){6,8,11,14}[size]);
 unsigned g=((letter[ch]-1)<<4)+(size<<2)+(hx&1)+2*(hy&1);
 int x0=(hx>>1)-15,y0=(hy>>1)-15;
#ifdef HOST
 assert(begin[g]!=begin[g+1]);
#endif
 U rb=c&0xff00ff,green=c&0xff00;
 for(int j=begin[g];j<begin[g+1];j++){
    unsigned v=bits[j],py=y0+(v>>11),px=x0+((v>>6)&31);
    if(px>=217 || py>=217)continue;
    unsigned a=v&63,rba=rb*a;
    unsigned color=((rba>>13)&0xf800)|((green*a>>10)&0x7e0)|((rba>>8)&31);
    P *at=canvas+(PANEL_Y+py)*240+PANEL_X-px;
    if(*at){
      U prev=__builtin_bswap16(*at);
      if((prev>>11)+((prev>>5)&63)+(prev&31)>(color>>11)+((color>>5)&63)+(color&31))continue;
    }
    *at=__builtin_bswap16((P)color);
 }
}
static void label(int x,int y,int ch,int size,U rgb,int facing){
 type(x,y,facing<0?reflect(ch):ch,size,rgb);
}
enum {PEARL=0xfff6c5,WHITE=0xfffff3,LEMON=0xffe23b,GOLD=0xffbc0d,HONEY=0xff8a00,
 FLAME=0xff5606,SCARLET=0xff2414,ROSE=0xff345b,WINE=0xc82051,
 ICE=0xb9ffff,MINT=0x39ffce,POOL=0x00f4ff,SKY=0x00c6ff,BLUE=0x1680ff,AZURE=0x2753fe,
 LILAC=0x9881ff,PINK=0xff75c6,VIOLET=0xb046ff};
#include "current.h"
#include "../sea/music.h"
#include "seahorse.h"
#include "fish.h"
#include "encounters.h"
#include "resident.h"
#include "coast.h"
#include "ocean.h"
void display(SendRect send_window,int first){flush(send_window,first);}
void render(P *frame,unsigned steps){
 canvas=frame;
 #ifdef HOST
 for(unsigned i=0;i<240*240;i++)frame[i]=0;
#else
 typedef unsigned int __attribute__((may_alias)) Word;
 Word *buf=(Word*)frame;
 for(int i=0;i<28800;i+=16){
   #pragma clang loop unroll(full)
   for(int j=0;j<16;j++)buf[i+j]=0;
 }
#endif
 while(steps--)tick();
 compose();
}
