// Music signs are composed of familiar aquarium letters. A single 'o'
// becomes a quaver by adding a bar and a tilde. Two share a beam.
static void quaver(double x,double y,int pair,U head,U stem,int light){
    int cx=(int)(x*256),cy=(int)(y*256);
    if(light<28 || x<7 || x>span-14 || y<15 || y>206)return;
    head=fade(head,light);stem=fade(stem,light);
    type(cx,cy,'o',1,head);
    type(cx+Q(4),cy-Q(8),'|',1,stem);
    if(pair){
        type(cx+Q(12),cy-Q(2),'o',1,head);
        type(cx+Q(16),cy-Q(10),'|',1,stem);
        type(cx+Q(10),cy-Q(15),'-',2,stem);
    }else type(cx+Q(9),cy-Q(12),'~',0,stem);
}
static void answer(void){
    if(!duet.duration || !playingBallet())return;
    if(ballet.beat-duet.start>=duet.duration)return;
    double u=norm((ballet.beat-duet.start)/duet.duration);
    double gain=norm(ballet.amount*1.38);
    int shine=(int)(255*gain);
    for(int j=8;j>=0;j--){
        double v=u-.024*j;
        if(v<0)continue;
        double h=sin(v*3.141592653589793);
        double bx=duet.from.x+(duet.to.x-duet.from.x)*v;
        double y=duet.from.y+(duet.to.y-duet.from.y)*v-duet.height*h;
        double x=bx+sin(v*turnAngle)*fmin(18,fabs(duet.to.x-duet.from.x)*.074);
        y=fmax(18,y);
        U color=mix(duet.from.color,duet.to.color,(int)(256*v));
        if(j){
            int k=(int)(shine*norm(1-j*.108)*norm((1-u)*4));
            fleck((int)(x*256),(int)(y*256),j==3?'+':'.',color,k);
        }else{
            double flash=beatFlash(ballet.beat);
            U glow=mix(color,PEARL,119);
            int safe=visibility(N,(int)(x*256),(int)(y*256),6);
            int opacity=mul(shine,88+168*safe/256);
            quaver(x-4,y,duet.paired,glow,mix(LEMON,PEARL,(int)(104*flash)),opacity);
            if(flash>.46)type((int)(x*256)-Q(11),(int)(y*256)-Q(10),'*',0,fade(ICE,(int)(shine*flash)));
        }
    }
}
// The held note at a peak becomes a spray from actual open shells and
// fish. These little fountains leave the main water column free.
static void shellChoir(int x,int lift,int open){
    if(!playingBallet() || open<175 || ballet.amount<.34 || span<350)return;
    double side=x<span/2?0:1;
    double delay=side*.5+.05;
    double period=ballet.chorus>.48?2:4;
    double u=cycle((ballet.beat-delay)/period)*period;
    if(u>1.44)return;
    double tick=norm(u/1.44);
    int light=(int)(250*ballet.amount*unitRamp(tick*6)*unitRamp((1-tick)*4));
    double cx=x+13*sin(tick*5)*(side?1:-1);
    double cy=170-lift/256.-tick*77;
    light=mul(light,visibility(N,(int)Q(cx),(int)Q(cy),10));
    quaver(cx,cy,0,PINK,PEARL,light);
}
static void bigSolo(void){
    if(!playingBallet() || !visible(BIG) || hunter.target>=0 || hunter.cover ||
       hunter.hit || hunter.cleaning || ballet.amount<.34)return;
    Fish b=fish[BIG];
    if(b.kind==HUMPBACK && b.y>Q(57)){
        double q=cycle((ballet.beat+.14)/4)*4;
        if(q>1.85)return;
        for(int j=0;j<7;j++){
            double a=(q-.083*j)/1.28;
            if(a<0 || a>1)continue;
            int intensity=(int)(245*ballet.amount*unitRamp((1-a)*3.6));
            double top=fmin(62,b.y/256.-39);
            for(int side=-1;side<=1;side+=2){
               double x=b.x/256.+24*b.dir+side*(3+41*a*a);
               double y=b.y/256.-30-top*(3.67*a-3.32*a*a);
               fleck((int)Q(x),(int)Q(y),j==0?'*':j%3==0?'o':'.',
                     j%2?MINT:ICE,intensity);
            }
        }
    }else if(b.kind!=HUMPBACK && b.y>Q(45)){
        double q=cycle((ballet.beat-.19)/2)*2;
        if(q>1.18)return;
        Pt mouth=lip(b);
        double x=mouth.x/256.+b.dir*(21+19*q);
        double y=mouth.y/256.-q*49;
        int light=(int)(250*ballet.amount*unitRamp(q*6)*unitRamp((1.18-q)*3));
        quaver(x,y,b.kind==GROUPER,b.kind==JACK?MINT:LEMON,ICE,light);
    }
}
