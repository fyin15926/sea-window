#pragma once
#include <stdint.h>
enum { KELP_MIN=10, KELP_GAIN_MAX=300, LIGHT_MAX=200, LOW_DEFAULT=0, HIGH_DEFAULT=34, GAIN_DEFAULT=53 };
static inline int rangeValid(int lo,int hi,int g,int light){
    return lo>=0 && lo<hi && hi<=100 && g>=KELP_MIN && g<=KELP_GAIN_MAX && light>=0 && light<=LIGHT_MAX;
}
static inline uint32_t packRange(int lo,int hi,int g,int light){
    if(!rangeValid(lo,hi,g,light))return 0;
    return (uint32_t)lo|((uint32_t)hi<<7)|((uint32_t)g<<14)|((uint32_t)light<<23);
}
static inline int lowOf(uint32_t v){return v&127;}
static inline int highOf(uint32_t v){return (v>>7)&127;}
static inline int gainOf(uint32_t v){return (v>>14)&511;}
static inline int lightOf(uint32_t v){return v>>23;}
static inline uint32_t kelpDefaults(void){return packRange(LOW_DEFAULT,HIGH_DEFAULT,GAIN_DEFAULT,100);}
static inline uint32_t kelpChecked(uint32_t v){
    return rangeValid(lowOf(v),highOf(v),gainOf(v),lightOf(v))?v:kelpDefaults();
}
static inline int fieldValue(uint32_t v,int i){
    return i==0?lowOf(v):i==1?highOf(v):i==2?gainOf(v):lightOf(v);
}
static inline int fieldMin(int i){return i==1?1:i==2?KELP_MIN:0;}
static inline int fieldMax(int i){return i==0?99:i==1?100:i==2?KELP_GAIN_MAX:LIGHT_MAX;}
static inline uint32_t kelpEdit(uint32_t v,int row,int value){
    if(row<0 || row>3)return v;
    int a[]={lowOf(v),highOf(v),gainOf(v),lightOf(v)};
    a[row]=value<fieldMin(row)?fieldMin(row):value>fieldMax(row)?fieldMax(row):value;
    if(a[0]>=a[1]){
        if(row==0)a[0]=a[1]-1;
        else a[1]=a[0]+1;
    }
    return packRange(a[0],a[1],a[2],a[3]);
}
void sceneSetKelp(uint32_t settings);
