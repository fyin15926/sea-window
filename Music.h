#pragma once
#include <stdint.h>

// The renderer sees only normalized levels, never PCM. Frequencies increase
// logarithmically, left to right. Channel 0 is left, 1 is right.
enum { MUSIC_BANDS=96, MUSIC_PREVIEW_SECONDS=15 };
typedef enum { SEA_BALLET, TWIN_TIDES, SHOAL_LEAD, REEF_BEATS, KELP_ONLY, MUSIC_STYLES } MusicStyle;
typedef struct {
    float level[2][MUSIC_BANDS],peak[2][MUSIC_BANDS];
    float bass,mid,high,hit,energy;
    uint32_t beat;
    // Short-term loudness relative to a slowly fading reference, plus
    // the bass contribution to the latest onset. Neither contains PCM.
    float dynamics,bassAttack;
} MusicFrame;

typedef struct MusicMeter MusicMeter;
MusicMeter *meterCreate(void);
void meterDestroy(MusicMeter *m);
// One real-time producer. Pointers may address interleaved or planar samples.
void meterFeed(MusicMeter *m,const float *l,const float *r,int stride,unsigned frames,unsigned rate);
// One UI consumer, seconds since last frame. Silence and a stopped stream decay.
void meterRead(MusicMeter *m,double dt,MusicFrame *out);
float meterFrequency(int band);
// Explicit, silent visual demonstration. Never runs in live mode.
void meterPreview(double seconds,MusicFrame *out);
