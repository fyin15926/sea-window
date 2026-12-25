#pragma once
#include <stdint.h>
#include <time.h>

// Local civil hour, with a short grace period for delayed frames. Reset the
// baseline on launch/resume so crossing several hours asleep never replays one.
typedef struct { time_t sampled; int64_t hour; } HourWatch;
int hourCrossed(HourWatch *watch,time_t now,int reset,int *hour);
enum { SHOAL_SECONDS=10 };
// Species values match the offline guide. Select once per round, not per screen.
enum { CLOCK_JACK=7, CLOCK_FUSILIER=9, CLOCK_CHROMIS=12, CLOCK_FLYING=15 };
typedef struct { unsigned seed; int species,trevally; } ShoalVisit;
ShoalVisit nextVisit(unsigned seed,int lastSpecies);
typedef struct ShoalClock ShoalClock;
// width and height refer to the monitor's physical pixels. Paint only a
// horizontal strip at its centre. Pixels are top-down premultiplied BGRA.
ShoalClock *newShoal(int width,int height,int hour,int minute,ShoalVisit visit);
int shoalHeight(const ShoalClock *s);
void drawShoal(ShoalClock *s,double elapsed,uint32_t *pixels);
void freeShoal(ShoalClock *s);
