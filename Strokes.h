#pragma once
#include <string.h>

typedef struct { double x,y; } StrokePoint;
typedef struct { int letter; const StrokePoint *points; int count; } Stroke;
static const Stroke strokes[] = {
#include "shapes.inc"
};

typedef struct { double x,y,width; } StrokeStyle;
static inline StrokeStyle strokeStyle(int c,int size){
    const double scales[]={1.10,1.52,2.06,2.78}, widths[]={1.92,2.53,3.22,3.95};
    double ratio=strchr("()",c)?1.32:strchr("<>[]{}",c)?1.18:1.;
    double w=strchr(".:",c)?1.38:strchr("-_~",c)?.87:strchr("oO",c)?.90:c=='@'?.635:strchr("w#",c)?.84:1.;
    return (StrokeStyle){scales[size]*ratio,scales[size],widths[size]*w};
}
