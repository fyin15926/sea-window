#pragma once
#include "Music.h"
#include "KelpSettings.h"
static const MusicStyle styleOrder[MUSIC_STYLES]={KELP_ONLY,SEA_BALLET,TWIN_TIDES,SHOAL_LEAD,REEF_BEATS};

// Main-thread control shared by the two menu implementations. The style can
// be remembered. Enabling capture is always a fresh decision for this launch.
typedef enum { MUSIC_OFF, MUSIC_LIVE, MUSIC_DEMO } MusicMode;
typedef enum {
    INPUT_STARTING, INPUT_READY, INPUT_UNAVAILABLE, INPUT_UNSUPPORTED,
    MUSIC_PLAYING, MUSIC_WAITING, MUSIC_DEMONSTRATING, MUSIC_PAUSED
} MusicStatus;
MusicMode musicMode(void);
MusicStatus musicStatus(void);
int musicRetrySeconds(void);
MusicStyle musicStyle(void);
void musicSelectStyle(int style);
void musicSwitch(MusicMode mode);
void musicSuspend(int suspended);
void musicTick(double seconds);
void musicClick(double x);

// Exactly one consumer of a platform playback stream. Closing detaches the
// producer and disposes of the meter. No input stream is opened for previews.
typedef struct MusicInput MusicInput;
MusicInput *playbackOpen(void);
MusicStatus playbackRead(MusicInput *input,double seconds,MusicFrame *out);
void playbackClose(MusicInput *input);

// Main-thread bridge to the regular glyph painter.
void setOceanMusic(const MusicFrame *frame,MusicStyle style,double dt);
void oceanMusicSplash(double x);
