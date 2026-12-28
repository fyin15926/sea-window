#pragma once
#include <stdint.h>
#include <time.h>

// Local civil hour, with a short grace period for delayed frames. Reset the
// baseline on launch/resume so crossing several hours asleep never replays one.
typedef struct { time_t sampled,pendingUntil; int64_t hour; int pendingHour; } HourWatch;
int hourCrossed(HourWatch *watch,time_t now,int reset,int *hour);
// If a letter or preview owns the overlay, wait only within the same minute.
int clockDue(HourWatch *watch,time_t now,int reset,int enabled,int busy,int *hour);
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

// Text masks are local, top-down grayscale. Only the text travels over the wire.
enum { LETTER_W=960, LETTER_H=288 };
ShoalClock *newLetterShoal(int width,int height,const unsigned char *mask,ShoalVisit visit);

// Masks are sampled at creation. Each screen has a single timeline and
// one population, even if the reminder contains multiple lines.
ShoalClock *newClockSequence(int width,int height,int hour,int minute,ShoalVisit visit,
                             const unsigned char *const masks[],int count);
double shoalDuration(const ShoalClock *s);
// Preserve intermediate poses after a stalled timer or a slow compositor.
double shoalStep(double elapsed,double delta,int letter);

// UTF-16 BMP only. Up to 24 columns, displayed in chunks of eight.
enum { LETTER_PAGES=4, LETTER_COLUMNS=8, LETTER_MAX=24 };
typedef struct {
    uint16_t lines[LETTER_PAGES][LETTER_COLUMNS+1];
    int count, next;
} LetterPages;
int splitLetter(LetterPages *pages,const uint16_t *text,int length);

// Local hourly reminder. The input and normalized output are UTF-16.
// A blank edit selects the built-in phrase. Invalid edits never overwrite it.
int clockMessage(LetterPages *pages,uint16_t out[LETTER_MAX+1],const uint16_t *text,int length);
