// Real engine ticks and controlled encounters. No wall clock or GUI needed.
#include "Engine.c"
#include <stdio.h>

static void emptyReef(void){
    beginOcean(3182,0);
    setOceanAspect(4);
    for(int i=0;i<N;i++)swim[i].live=0;
    pony.rest=100;
    crab.x=Q(71);
}
// Screen-space checks on two travelling groups. No fish is removed, and
// when a fish is being hunted only the neighbours yield to it.
static void schoolClearance(void){
    emptyReef();
    int i=SCHOOL,j=i+MEMBERS;
    arrive(i,1,184,64,FUSILIER,1,345,0);
    arrive(j,-1,span-1-244,64,FUSILIER,1,345,0);
    swim[i].dx=swim[j].dx=345;
    fish[i].y=fish[j].y=Q(64);
    spaceSchools();
    assert(fish[i].y!=fish[j].y && fish[i].y+fish[j].y==Q(128));
    assert(fish[i].x==Q(184) && fish[j].x==Q(244));
    fish[j].dir=1;fish[j].x=Q(225);fish[i].y=fish[j].y=Q(64);
    spaceSchools();
    assert(fish[i].x<Q(184) && fish[j].x>Q(225));
    hunter.target=i;fish[j].x=fish[i].x;
    Fish before=fish[i];
    spaceSchools();
    assert(before.x==fish[i].x && before.y==fish[i].y && fish[j].y!=fish[i].y);
    swim[j].panic=9;before=fish[j];spaceSchools();
    assert(before.x==fish[j].x && before.y==fish[j].y);
    assert(active(i) && active(j));
}
static void safePlaces(void){
    emptyReef();
    settle(GUARD,SHRIMPGOBY,bay.sand+34,179,1);
    swim[GUARD].alarm=swim[GUARD].hide=0;
    bay.shrimp=256;
    guardBurrow(GUARD);assert(!swim[GUARD].action);
    crab.x=Q(bay.sand-73);
    guardBurrow(GUARD);assert(swim[GUARD].action && visible(GUARD));
    for(int i=0;i<6;i++)guardBurrow(GUARD);
    assert(!bay.shrimp && visible(GUARD));
    for(int i=0;i<32;i++)guardBurrow(GUARD);
    assert(!visible(GUARD));
    settle(REEF,CHROMIS,bay.coral,106,1);
    swim[REEF].alarm=swim[REEF].hide=0;
    arrive(BIG,1,bay.coral-60,97,JACK,2,330,0);
    for(int j=0;j<45;j++)chromis(REEF);
    assert(swim[REEF].hide==256 && !fry(REEF) && !prey(REEF));
    hunter.target=REEF;hunter.id=fish[REEF].pass;hunter.locked=1;
    moveBig();assert(hunter.target<0);
    retire(BIG);
    for(int j=0;j<140;j++)chromis(REEF);
    assert(visible(REEF) && fish[REEF].y<Q(bay.top));
    settle(DART,DARTFISH,bay.hole,140,-1);
    crab.x=Q(bay.hole-20);
    for(int j=0;j<45;j++)guardBurrow(DART);
    assert(!visible(DART) && !prey(DART));
}
static void noFreeLunch(void){
    emptyReef();
    for(int i=BIG;i<=CALF;i++){
        arrive(i,1,150,91,i?YOUNG_WHALE:HUMPBACK,2,270,0);
        assert(feed(0));goal=lip(fish[i]);goal.y-=Q(3);food();
        assert(foodLeft>0 && eating==N);
        foodLeft=0;retire(i);
    }
    arrive(BIG,1,bay.clinic-91,103,GROUPER,0,270,0);
    settle(CLEANER,WRASSE,bay.clinic,103,-1);
    swim[CLEANER].hide=0;
    hunter.station=120;moveBig();
    assert(hunter.cleaning && hunter.target<0);
    arrive(LOW,-1,span-bay.clinic-20,104,FUSILIER,2,286,0);
    moveBig();assert(hunter.cleaning && hunter.target<0);
    retire(CLEANER);moveBig();assert(!hunter.cleaning && !hunter.station);
}
static unsigned observe(unsigned seed,int frames,unsigned *events){
    beginOcean(seed,0);
    setOceanAspect(6);
    unsigned seen=0,hash=12345;
    for(int j=0;j<frames;j++){
        tick();
        assert(!hunter.cleaning || (hunter.target<0 && active(CLEANER) && active(BIG)));
        Sighting list[MAX_SIGHTINGS];
        int count=sightings(list);
        for(int i=0;i<count;i++)assert(list[i].name && list[i].behavior && list[i].count>0 && list[i].guideID>=6 && list[i].guideID<=16);
        for(int i=0;i<N;i++)if(visible(i)){
            Fish p=fish[i];
            seen|=1u<<p.kind;
            hash=scramble(hash+(U)p.x+7u*p.y+11u*p.kind);
        }
        if(hunter.cleaning && ab(lip(fish[CLEANER]).x-lip(fish[BIG]).x)<Q(10))events[0]++;
        if(active(BIG) && hunter.cover && !swim[BIG].dx)events[1]++;
        if(active(BIG) && fish[BIG].kind==JACK && hunter.locked)events[2]++;
        if(active(REEF) && swim[REEF].hide==256)events[3]++;
        if(visible(GUARD) && swim[GUARD].action)events[4]++;
        if(visible(DART) && swim[DART].action)events[5]++;
        if(visible(PAIR) && visible(MATE) && fish[PAIR].tilt>90)events[6]++;
        if(active(SWIFT) && fish[SWIFT].y<0)events[7]++;
        if(pony.sip)events[8]++;
        if(visible(CALF) && visible(BIG) && fish[CALF].y<Q(34))events[9]++;
        if(visible(BIG) && hunter.hit)events[10]++;
    }
    events[11]|=seen;
    return hash;
}
// No gap in the spectrum, even when one half has very few plants.
static void reefCoverage(void){
    const double widths[]={1,1.73,3.09,5.956,10.34,17.8};
    for(int w=0;w<COUNT(widths);w++){
        beginOcean(1018,0);setOceanAspect(widths[w]);
        for(int mode=0;mode<MUSIC_STYLES;mode++){
            for(int channel=0;channel<2;channel++)for(int k=0;k<MUSIC_BANDS;k++){
                MusicFrame f={.energy=.5f};
                f.level[channel][k]=f.peak[channel][k]=1;
                setOceanMusic(NULL,mode,0);
                setOceanMusic(&f,mode,.18);
                double loudest=0;
                assert(tide.count>=5 && tide.count<COUNT(tide.roots));
                for(int j=0;j<tide.count;j++){
                    ReedBand b=tide.roots[j];
                    if(mode==TWIN_TIDES && (b.x*2>=span)!=channel)assert(!b.power);
                    loudest=fmax(loudest,b.power/255.);
                }
                assert(loudest>.32);
                if(mode==KELP_ONLY || mode==TWIN_TIDES)assert(!tide.on && tide.plantsOnly);
            }
        }
    }
    setOceanMusic(NULL,REEF_BEATS,0);
}
// A snare between strong pulses, and occasional missing pulses, should
// neither drag the counter half a beat away nor force a double-speed dance.
static void timing(void){
    const int rates[]={68,75,85,94,105,114,120,128,144,168};
    for(int k=0;k<COUNT(rates);k++)for(int pattern=0;pattern<3;pattern++){
        PulseClock r={0};
        double interval=1500./rates[k],phaseError=0;
        int n=0;
        for(int j=0;j<436;j++){
            double q=j/interval;
            int mainBeat=round(round(q)*interval)==j;
            int offBeat=pattern==1 && round((floor(q)+.5)*interval)==j;
            if(pattern==2 && (int)round(q)%5==2)mainBeat=0;
            MusicFrame f={.energy=.71,.mid=.47,.bass=mainBeat?.88f:.09f,.dynamics=.74,
                          .bassAttack=mainBeat?.8f:0,.hit=mainBeat?.99f:offBeat?.67f:0};
            double was=r.beats;
            trackPulse(&r,&f,.04,mainBeat || offBeat);
            assert(r.beats>=was && r.period>0);
            if(j>119 && mainBeat){phaseError+=fabs(phaseGap(r.beats));n++;}
        }
        assert(fabs(60/r.period-rates[k])<2.6 && n && phaseError/n<.11);
        MusicFrame quiet={0};
        for(int j=0;j<36;j++)trackPulse(&r,&quiet,.04,0);
        assert(!r.count && !r.drive && !r.beats);
    }
}
static void checkDance(void){
    unsigned figures=0;
    int turns=0,claps=0,singing=0,breaks=0;
    for(int k=0;k<CRAB_LOOKS;k++){
        beginOcean(811+k,3);setOceanAspect(5.956);chooseCrab(k);
        MusicFrame f={.energy=.71,.mid=.72,.high=.54,.dynamics=.91};
        for(int j=0;j<1700;j++){
            if(j%12==0){f.beat++;f.hit=.98f;f.bass=.93f;f.bassAttack=.86f;}
            else{f.hit*=.76f;f.bass*=.88f;f.bassAttack=0;}
            if(j%236==37)feed(55);
            if(j%332==44)call_horse();
            setOceanMusic(&f,SEA_BALLET,.04);advanceOcean(1);
            assert(ballet.amount>=0 && ballet.amount<=1);
            figures|=1u<<ballet.figure;
            if(duet.duration && ballet.beat<duet.start+duet.duration){
                singing++;
                assert(duet.from.who!=duet.to.who && duet.to.who<SINGERS);
            }
            claps+=clap()>.7;
            for(int i=SCHOOL;i<EXTRA;i++)if(active(i)){
                if(i==hunter.target || i==crab.target || i==eating || swim[i].panic){
                    assert(!formation(i));breaks++;
                }
                if(visible(i) && fish[i].dir!=pods[(i-SCHOOL)/MEMBERS].dir)turns++;
                assert(fish[i].y>=Q(9) && fish[i].y<=Q(174));
                assert(ab(swim[i].heading)<=256);
                if(swim[i].age>1)
                    assert(hypot(swim[i].glideX,swim[i].glideY)<=Q(7)+1);
            }
        }
        assert((growth()&0xffffff)>3);
        MusicFrame still={0};
        for(int j=0;j<60;j++){setOceanMusic(&still,SEA_BALLET,.04);advanceOcean(1);}
        assert(!playingBallet() && !duet.duration && !ballet.pulse.drive);
        setOceanMusic(NULL,SEA_BALLET,0);
    }
    assert(figures==(1u<<FIGURES)-1 && singing>500 && turns>40 && claps>6 && breaks>10);
}
// Replay identical reef events with and without strong alternating audio.
static unsigned naturalTrace(int style){
    beginOcean(123456,384);setOceanAspect(5.95);
    unsigned trace=0;
    for(int j=0;j<1800;j++){
        if(j%200==151)feed(65);
        if(style>=0){
            MusicFrame f={.energy=.76,.bass=.85,.mid=.5,.high=.7,.hit=j%7==0,.beat=j/7};
            f.level[j%2][j%MUSIC_BANDS]=1;
            setOceanMusic(&f,style,.04);
            assert(!tide.on && !playingBallet());
        }
        advanceOcean(1);
        for(int i=0;i<N;i++)if(active(i)){
            trace=scramble(trace+(U)fish[i].x+7u*fish[i].y+11u*i);
        }
        trace=scramble(trace+(U)crab.x+13u*crab.y+growth());
    }
    return trace;
}
static void kelpChecks(void){
    emptyReef();findRoots();
    arrive(SCHOOL,1,45,112,FUSILIER,1,330,0);
    int y=Q(112),higher=aboveMeadow(SCHOOL,y);
    assert(higher<y && higher>y-Q(27));
    assert(aboveMeadow(SCHOOL,Q(40))==Q(40));
    swim[SCHOOL].panic=10;assert(aboveMeadow(SCHOOL,y)==y);
    swim[SCHOOL].panic=0;foodLeft=30;goal=(Pt){fish[SCHOOL].x,y};assert(aboveMeadow(SCHOOL,y)==y);
    unsigned natural=naturalTrace(-1);
    assert(naturalTrace(KELP_ONLY)==natural && naturalTrace(TWIN_TIDES)==natural);
    assert(!packRange(12,12,100,100) && kelpChecked(0)==kelpDefaults());
    sceneSetKelp(packRange(0,100,100,0));
    assert(!leafColor(0x34ffff) && kelpRise(0)==0 && kelpRise(255)==188);
    assert(kelpResponse(72)==72);
    sceneSetKelp(packRange(10,34,200,180));
    assert(leafColor(0x008000)>0x008000 && kelpResponse(72)>72);
    for(int w=1;w<=18;w++){
        setOceanAspect(w);
        assert(kelpRise(0)==19 && kelpRise(255)==64);
        int n=tide.count;
        assert(n>=5 && (w!=1 || n==5));
        int xs[2048];
        for(int i=0;i<n;i++){
            xs[i]=tide.roots[i].x;
            assert(!i || xs[i]>xs[i-1]);
        }
        MusicFrame f={.energy=.7,.hit=.8};
        setOceanMusic(&f,KELP_ONLY,.04);
        assert(tide.count==n);
        for(int i=0;i<n;i++)assert(xs[i]==tide.roots[i].x);
    }
    sceneSetKelp(kelpDefaults());
    setOceanMusic(NULL,KELP_ONLY,0);
}
// A local alarm takes time to travel. Reversing the slot order cannot
// trigger a chain in one frame. A third hop or a distant school stays calm.
static void escapeChain(int dir){
    emptyReef();
    arrive(BIG,dir,100,78,JACK,2,365,0);
    fish[BIG].y=Q(78);
    int first=SCHOOL+4;
    for(int k=0;k<5;k++){
        int i=first-k;
        arrive(i,-dir,0,70,FUSILIER,2,330,0);
        fish[i].x=lip(fish[BIG]).x+dir*Q(58+64*k);
        fish[i].y=Q(70);swim[i].caution=74;
    }
    hunter=(Hunter){.target=first,.id=fish[first].pass,.locked=4};
    fish[BIG].kind=HUMPBACK;senseDanger();assert(!swim[first].panic);
    fish[BIG].kind=JACK;hunter.station=40;senseDanger();assert(!swim[first].panic);
    hunter.station=0;
    senseDanger();
    assert(swim[first].peel && swim[first].evade<0 && !swim[first-1].escape);
    assert(pursuitCost(first,dir)<pursuitCost(first-1,dir));
    for(int t=1;t<=17;t++){
        for(int k=0;k<5;k++)swim[first-k].age++;
        senseDanger();
        if(t<4)assert(!swim[first-1].escape);
        if(t<8)assert(!swim[first-2].escape);
        assert(!swim[first-3].escape && !swim[first-4].escape);
    }
    assert(swim[first-1].relay==1 && swim[first-2].relay==2);
    retire(first);arrive(first,dir,175,74,FUSILIER,2,371,0);
    assert(!swim[first].escape && !swim[first].rejoin && !swim[first].panic);
}

static void splitAndRejoin(void){
    emptyReef();
    shoal(0,342,-1);
    int i=SCHOOL,j=i+1;
    for(int k=j+1;k<firstMember(1);k++)swim[k].live=0;
    arrive(BIG,1,157,77,JACK,2,430,0);
    fish[BIG].y=Q(77);
    hunter=(Hunter){.target=i,.id=fish[i].pass,.locked=1};
    fish[i].x=fish[j].x=Q(274);
    fish[i].y=Q(65);fish[j].y=Q(89);
    swim[i].caution=swim[j].caution=95;
    senseDanger();
    assert(swim[i].evade==-1 && swim[j].evade==1);
    int maxGap=0,reversed=0,rejoined=0;
    for(int t=0;t<126;t++){
        if(t==16){retire(BIG);hunter=(Hunter){.target=-1};}
        steer(&pods[0]);
        moveSmall(i);moveSmall(j);
        if(t<30)maxGap=max(maxGap,fish[j].y-fish[i].y);
        reversed+=fish[i].dir==1;
        rejoined+=!swim[i].escape && swim[i].rejoin && fish[i].dir==-1;
        assert(swim[i].panic>=0 && swim[j].panic>=0);
    }
    assert(maxGap>Q(54) && reversed && rejoined && !swim[i].rejoin && !swim[j].rejoin);
    assert(ab(fish[i].y-station(&pods[0],i).y)<Q(22));
}

// Check contact and interruption independently from a particular random sea.
static void feedingAndCompany(void){
    emptyReef();
    arrive(LOW,1,110,96,FUSILIER,1,365,0);
    arrive(LOW+1,1,112,96,FUSILIER,1,305,0);
    swim[LOW].caution=swim[LOW+1].caution=45;
    motes[0]=(Mote){.x=Q(191),.y=Q(96),.age=8,.life=70};
    motes[1]=(Mote){.x=Q(194),.y=Q(94),.age=7,.life=63};
    findMeals();
    assert(swim[LOW+1].meal==1 && !swim[LOW].meal);
    takeBites();assert(motes[0].life && !swim[LOW+1].full);
    int cost=pursuitCost(LOW+1,1);
    swim[LOW+1].panic=12;findMeals();
    assert(!swim[LOW+1].meal && pursuitCost(LOW+1,1)>cost);
    assert(swim[LOW].meal);
    motes[0].x=lip(fish[LOW]).x;
    takeBites();assert(!motes[0].life && swim[LOW].full && !swim[LOW+1].full);
    int fed=swim[LOW].full;takeBites();findMeals();
    assert(swim[LOW].full==fed-1 && !swim[LOW].meal && !growth());
    beginOcean(53,0);
    assert(!motes[0].life && !motes[1].life && !swim[LOW].full);
    emptyReef();
    arrive(SCHOOL,1,211,67,FUSILIER,1,365,0);
    arrive(LOW,1,142,133,FUSILIER,1,300,0);
    int speed=300,y=Q(130);
    joinWake(LOW,&speed,&y);
    assert(swim[LOW].guide==SCHOOL && y<Q(130));
    retire(SCHOOL);arrive(SCHOOL,1,211,67,FUSILIER,1,365,0);
    joinWake(LOW,&speed,&y);assert(!swim[LOW].guide && swim[LOW].apart);
    swim[LOW].apart=0;joinWake(LOW,&speed,&y);assert(swim[LOW].guide);
    swim[LOW].panic=7;joinWake(LOW,&speed,&y);assert(!swim[LOW].guide);
    arrive(BIG,1,482,80,JACK,2,350,2);
    swim[LOW].escape=7;swim[LOW].age=5;
    assert(nearbyFlight(Q(141),Q(153)) && !nearbyFlight(Q(460),Q(153)));
    swim[LOW].relay=1;assert(!nearbyFlight(Q(141),Q(153)));
    emptyReef();
    crab.mode=DIG;crab.scoops=2;crab.age=12;crab.arm=1;
    driftTick();assert(motes[0].life && motes[0].source==SEDIMENT && motes[0].vy<0);
    int before=motes[0].x;setOceanAspect(6);
    assert(motes[0].x==before+Q(217));
    emptyReef();
    assert(feed(0));foodLeft=1;goal=(Pt){Q(120),Q(157)};food();
    assert(motes[0].life && motes[0].source==CRUMB && !growth());
}

static void butterflyPair(void){
    emptyReef();
    arrive(PAIR,1,353,86,BUTTERFLY,3,292,0);
    arrive(MATE,1,166,125,BUTTERFLY,3,292,0);
    swim[MATE].interest=100;swim[MATE].partner=fish[PAIR].pass;
    swim[PAIR].dx=292;swim[PAIR].rest=swim[MATE].rest=150;
    assert(waitsForMate()==256);
    moveButterfly(PAIR);assert(swim[PAIR].dx<292);
    arrive(BIG,1,325,84,JACK,2,443,4);
    assert(!waitsForMate());
    retire(BIG);
    for(int j=0;j<100;j++){moveButterfly(PAIR);moveButterfly(MATE);}
    assert(!waitsForMate() && fish[PAIR].x>fish[MATE].x+Q(80));
    fish[PAIR].x=fish[MATE].x+Q(179);
    assert(waitsForMate());swim[MATE].partner++;
    assert(!waitsForMate());
}
int main(void){
    butterflyPair();
    puts("PASS butterflyfish wait, release at danger, catch up and partner identity");
    feedingAndCompany();
    puts("PASS drifting food, single bite, satiety, threat priority, local warning, temporary companions and resize");
    escapeChain(1);escapeChain(-1);splitAndRejoin();
    puts("PASS two local alarm relays, both directions, split, turn, rejoin, quiet whale and cleaning");
    kelpChecks();
    puts("PASS natural and stereo trajectories match quiet water for 1800 ticks, ranges, gain, brightness and resize");
    timing();checkDance();
    puts("PASS tempo, offbeats, five figures, handoffs, crab, escapes, feeding and quiet");
    reefCoverage();
    puts("PASS reef response, 96 bands, independent stereo, 5 styles and 6 aspect ratios");
    schoolClearance();safePlaces();noFreeLunch();
    puts("PASS passing, overtaking, pursuit and escape spacing");
    unsigned events[12]={0};
    unsigned trace=observe(1103,3500,events);
    assert(trace==observe(1103,3500,events));
    assert(trace!=observe(1104,3500,events));
    for(int k=0;k<4;k++)observe(800+k,19500,events);
    for(int i=0;i<12;i++){printf(" %u",events[i]);assert(events[i]);}
    assert(events[11]==(1u<<(FLYING+1))-1);
    for(int j=0;j<11000;j++){
        if(j%23==0)setOceanAspect(1+(j*13%39)*.5);
        if(j%162==0)feed(0);
        if(j%317==0)request_ambush();
        tick();
        assert(crab.x>=Q(47) && crab.x<=Q(span-48));
        assert(!hunter.cleaning || active(BIG));
    }
    puts("\nPASS species, independent encounters, hidden prey, food, seed reproducibility, resize");
}
