#include "MusicMode.h"
#include <math.h>
#include <stddef.h>

static MusicInput *input;
static MusicMode mode;
static MusicStyle style=KELP_ONLY;
static MusicStatus status;
static MusicFrame frame;
static double previewTime;
static int resting;

MusicMode musicMode(void){return mode;}
MusicStatus musicStatus(void){return resting?MUSIC_PAUSED:status;}
MusicStyle musicStyle(void){return style;}
void musicSelectStyle(int selected){
    if(selected<0||selected>=MUSIC_STYLES)return;
    style=(MusicStyle)selected;
    if(mode!=MUSIC_OFF)setOceanMusic(&frame,style,0);
}
static void closePlayback(void){
    if(input){playbackClose(input);input=NULL;}
}
static void openPlayback(void){
    input=playbackOpen();status=input?INPUT_STARTING:INPUT_UNAVAILABLE;
}
void musicSwitch(MusicMode next){
    closePlayback();
    mode=next;previewTime=0;frame=(MusicFrame){0};
    setOceanMusic(NULL,style,0);
    if(mode==MUSIC_OFF)return;
    if(mode==MUSIC_DEMO){
        meterPreview(0,&frame);status=MUSIC_DEMONSTRATING;
    }else if(!resting)openPlayback();
    setOceanMusic(&frame,style,0);
}
void musicSuspend(int suspended){
    if(resting==!!suspended)return;
    resting=!!suspended;
    if(resting)closePlayback();
    else if(mode==MUSIC_LIVE)openPlayback();
}
void musicTick(double seconds){
    if(mode==MUSIC_OFF||resting)return;
    double dt=fmin(.25,fmax(.001,seconds));
    if(mode==MUSIC_DEMO){
        previewTime+=seconds;
        if(previewTime>=MUSIC_PREVIEW_SECONDS){musicSwitch(MUSIC_OFF);return;}
        meterPreview(previewTime,&frame);
    }else{
        frame=(MusicFrame){0};
        if(input)status=playbackRead(input,dt,&frame);
        if(status==INPUT_READY)status=frame.energy>.008f?MUSIC_PLAYING:MUSIC_WAITING;
    }
    setOceanMusic(&frame,style,dt);
}
void musicClick(double x){if(mode!=MUSIC_OFF)oceanMusicSplash(x);}
