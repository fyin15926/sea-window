#include "MusicMode.h"
#include <math.h>
#include <stddef.h>

static MusicInput *input;
static MusicMode mode;
static MusicStyle style=KELP_ONLY;
static MusicStatus status;
static MusicFrame frame;
static double previewTime;
// Owned by the UI thread. A tick can start at most one attempt. There is
// no delayed callback left to restart capture after the user switches it off.
static double retryIn,readyFor;
static int retryDelay=1;
static int resting;

MusicMode musicMode(void){return mode;}
MusicStatus musicStatus(void){return resting?MUSIC_PAUSED:status;}
int musicRetrySeconds(void){
    return mode==MUSIC_LIVE && !resting?(int)ceil(retryIn):0;
}
MusicStyle musicStyle(void){return style;}
void musicSelectStyle(int selected){
    if(selected<0||selected>=MUSIC_STYLES)return;
    style=(MusicStyle)selected;
    if(mode!=MUSIC_OFF)setOceanMusic(&frame,style,0);
}
static void closePlayback(void){
    if(input){playbackClose(input);input=NULL;}
}
static void cancelRetry(void){
    retryIn=readyFor=0;retryDelay=1;
}
static void failedPlayback(void){
    closePlayback();
    status=INPUT_UNAVAILABLE;
    retryIn=retryDelay;
    retryDelay=retryDelay<16?retryDelay*2:30;
    readyFor=0;
}
static void openPlayback(void){
    retryIn=readyFor=0;
    input=playbackOpen();
    if(input)status=INPUT_STARTING;
    else failedPlayback();
}
static void updatePlayback(double elapsed,double dt){
    if(!input){
        if(retryIn>0){
            retryIn=fmax(0,retryIn-elapsed);
            if(retryIn<1e-6)openPlayback();
        }
        return;
    }
    status=playbackRead(input,dt,&frame);
    if(status==INPUT_READY){
        // Silence is a valid stream. A flapping device must stay available
        // for a moment before it earns the shortest retry interval again.
        readyFor+=dt;
        if(readyFor>=2)retryDelay=1;
        status=frame.energy>.008f?MUSIC_PLAYING:MUSIC_WAITING;
        return;
    }
    frame=(MusicFrame){0};
    readyFor=0;
    if(status==INPUT_UNAVAILABLE)failedPlayback();
    else if(status==INPUT_UNSUPPORTED)closePlayback();
    // INPUT_STARTING may still be waiting for system consent. Never stack
    // new attempts behind a pending OS dialog.
}
void musicSwitch(MusicMode next){
    closePlayback();cancelRetry();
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
    resting=!!suspended;cancelRetry();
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
        updatePlayback(fmax(0,seconds),dt);
    }
    setOceanMusic(&frame,style,dt);
}
void musicClick(double x){if(mode!=MUSIC_OFF)oceanMusicSplash(x);}
