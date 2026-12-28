// One plant per contiguous slice of the logarithmic spectrum. Group by
// frequency, not by the position or the number of shells in this layout.
// Settings are independent of tide, which resets on silence or disconnect.
static int lowerPct=LOW_DEFAULT,upperPct=HIGH_DEFAULT,gainPct=GAIN_DEFAULT,lightPct=100;
static uint8_t leafLight[256];
void sceneSetKelp(uint32_t settings){
    int lo=lowOf(settings),hi=highOf(settings),g=gainOf(settings),light=lightOf(settings);
    if(!rangeValid(lo,hi,g,light))return;
    lowerPct=lo;upperPct=hi;gainPct=g;
    if(lightPct==light)return;
    lightPct=light;
    // Attenuate linearly. Above neutral, lift midtones without clipping
    // the bright tips or turning deep green stems into white strokes.
    for(int x=0;x<256;x++){
        int divisor=25500+(light-100)*x;
        leafLight[x]=light<=100?(x*light+50)/100:(255*light*x+divisor/2)/divisor;
    }
}
static U leafColor(U c){
    if(lightPct==100)return c;
    return (leafLight[(c>>16)&255]<<16)|(leafLight[(c>>8)&255]<<8)|leafLight[c&255];
}
// Change the response to quiet sounds without flattening loud passages.
// This curve fixes both endpoints and is the identity at 100%.
static int kelpResponse(int x){
    int weighted=gainPct*x;
    int divisor=weighted+(255-x)*100;
    return (255*weighted+divisor/2)/divisor;
}
// Percent of usable root-to-tip distance. Keep the tallest tips clear of the surface.
static int kelpRise(int level){
    int bottom=((217-29)*lowerPct+50)/100,top=((217-29)*upperPct+50)/100;
    return bottom+((top-bottom)*level+127)/255;
}
// Each species keeps its proportions. The tallest fronds reach the
// selected ceiling, while young shoots only use part of that interval.
static int singingHeight(int rest,int power){
    int lo=kelpRise(0),hi=kelpRise(255);
    int reach=cap(70+rest*186/105,0,256);
    int resting=cap(rest*87/105,0,87);
    int opening=resting+(255-resting)*power/255;
    return lo+((hi-lo)*reach*opening+32640)/(256*255);
}
static void tuneKelp(const MusicFrame *frame,double dt){
    int n=tide.count,stereo=tide.style==TWIN_TIDES;
    int split=stereo?rootIndex((span+1)/2):0;
    int ms=cap((int)(dt*1000+.5),0,250);
    for(int i=0;i<n;i++){
        int side=stereo?(i<split?0:1):2;
        int rank=stereo?(i<split?split-1-i:i-split):i;
        int bands=stereo?(i<split?split:n-split):n;
        int first=rank*MUSIC_BANDS/bands,end=(rank+1)*MUSIC_BANDS/bands;
        // Very wide windows may have more roots than frequency bins.
        end=max(end,first+1);
        int hi=0,sum=0;
        for(int b=first;b<end;b++){
            double l=frame->level[0][b],r=frame->level[1][b];
            double sample=side==2?.8*fmax(l,r)+.2*fmin(l,r):frame->level[side][b];
            int v=(int)(norm(sample)*255+.5);
            sum+=v;hi=max(hi,v);
        }
        // Preserve a narrow drum or flute attack without letting a single
        // loud bin turn a whole column solid. The meter already smooths PCM.
        int value=(3*hi+sum/(end-first)+2)/4;
        ReedBand *k=&tide.roots[i];
        // Accentuate changes within this band, especially in a shallow bed.
        // A sustained note settles at its own level. No synthetic beat.
        int diff=value-((k->average+128)>>8);
        k->average+=(value*256-k->average)*ms/(320+ms);
        int contrast=cap(112-(upperPct-lowerPct),18,96);
        int accent=cap(diff*contrast/100,-70,70);
        int delta=kelpResponse(cap(value+accent,0,255))-k->power;
        int response=delta>0?min(256,ms*6):min(256,ms*4);
        k->power+=(delta*response+(delta<0?-255:255))/256;
        if(k->power>=k->peak){k->peak=k->power;k->hold=125;}
        else if(k->hold>0)k->hold-=ms;
        else k->peak=max(k->power,k->peak-ms*3/8);
    }
}
