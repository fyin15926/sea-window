#pragma once
#include <stdint.h>
void beginOcean(uint32_t seed,uint32_t progress);
void setOceanAspect(double ratio);
void advanceOcean(int frames);
typedef struct {
    void (*glyph)(void *context,double x,double y,int letter,int size,uint32_t rgb);
    void (*stalk)(void *context,double x,double y,double tipX,double tipY,uint32_t rgb);
} OceanPainter;
void paintOcean(const OceanPainter *paint,void *context);
void paintCrabPortrait(const OceanPainter *paint,void *context,int look);
#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
void drawOcean(CGContextRef context, CGRect rect);
void drawLetter(CGContextRef ctx,int letter,int size,CGFloat x,CGFloat y,CGFloat zoom,uint32_t rgb);
void drawCrabPortrait(CGContextRef ctx,CGRect rect,int look);
#endif
// Persist these IDs separately from the resident's growth. Append new looks.
enum CrabLook { RED_CLAW, FIDDLER, SWIMMER, GHOST, BOXER, CLASSIC, CRAB_LOOKS };
int crabLook(void);
void chooseCrab(int look);
unsigned growth(void);
int call_horse(void);
int request_ambush(void);
int promptHabit(void);
int display_mood(void);
unsigned feed(unsigned);

// One entry per species in the current view. Strings are immutable UTF-8.
typedef struct {const char *name,*behavior;int count,guideID;} Sighting;
enum { MAX_SIGHTINGS=11 };
int sightings(Sighting out[MAX_SIGHTINGS]);
