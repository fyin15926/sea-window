// Drive the existing blades in place. Quiet passages restore the same
// silhouette, with no second layer of plants and no separate peak marks.
static int kelpMix(void){
    return (tide.on || tide.plantsOnly) && !tide.scan?smooth((int)(tide.amount*345)):0;
}
static void blade(int x,int y,int ch,int size,U color){
    if(lightPct)reef(x,y,ch,size,leafColor(color));
}
