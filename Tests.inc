#import <ImageIO/ImageIO.h>
#include <assert.h>
#undef assert
#define assert(test) do{if(!(test)){fprintf(stderr,"FAIL line %d %s\n",__LINE__,#test);exit(1);}}while(0)
static NSBitmapImageRep *raster(NSView *v,int w){
    NSBitmapImageRep *im=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:w pixelsHigh:round(w*NSHeight(v.bounds)/NSWidth(v.bounds)) bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    NSGraphicsContext *gc=[NSGraphicsContext graphicsContextWithBitmapImageRep:im];
    [NSGraphicsContext saveGraphicsState];NSGraphicsContext.currentContext=gc;
    CGFloat z=w/NSWidth(v.bounds);
    CGContextScaleCTM(gc.CGContext,z,z);
    [v drawRect:v.bounds];[NSGraphicsContext restoreGraphicsState];
    return im;
}
static unsigned countPixels(NSBitmapImageRep *im){
    unsigned lit=0;
    for(int y=0;y<im.pixelsHigh;y++){
        unsigned char* p=im.bitmapData+im.bytesPerRow*y;
        for(int x=0;x<im.pixelsWide;x++,p+=4)if(p[0]+p[1]+p[2]>24)lit++;
    }
    return lit;
}
static NSEvent *mouse(NSWindow *panel,NSEventType t,NSPoint pt){
    return [NSEvent mouseEventWithType:t location:pt modifierFlags:0 timestamp:CACurrentMediaTime() windowNumber:panel.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
}
static void drag(OceanApp *app,NSPoint pt,NSPoint to){
    [app.scene mouseDown:mouse(app.panel,NSEventTypeLeftMouseDown,pt)];
    [app.scene mouseDragged:mouse(app.panel,NSEventTypeLeftMouseDragged,to)];
    [app.scene mouseUp:mouse(app.panel,NSEventTypeLeftMouseUp,pt)];
}
static void seekClock(OceanApp *app,double seconds){
    ClockView *view=(ClockView*)app.clockPanel.contentView;
    view.elapsed=seconds;
    [app clockFrame:nil];
}
int main(void){@autoreleasepool{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    OceanApp *app=[OceanApp new];
    NSString *suite=[@"local.prism.qa." stringByAppendingString:NSUUID.UUID.UUIDString];
    app.prefs=[[NSUserDefaults alloc] initWithSuiteName:suite];
    if(@available(macOS 14.2,*)){
        assert([app offerMusicOnLaunch:@[@"SeaWindow"]]);
        for(NSString *arg in @[@"--clock",@"--clock-chase",@"--music",@"--music-preview",@"--guide",@"--kelp-controls"])
            assert((![app offerMusicOnLaunch:@[@"SeaWindow",arg]]));
    }
    NSScreen *primary=NSScreen.mainScreen;
    NSRect a=primary.visibleFrame;
    NSRect old=NSMakeRect(NSMaxX(a)-200,NSMinY(a)+20,180,180);
    [app.prefs setObject:NSStringFromRect(old) forKey:@"placement"];
    [app setUp:12345];
    assert(![app offerMusicOnLaunch:@[@"SeaWindow"]]);
    assert(app.hourly && musicMode()==MUSIC_OFF);
    app.welcome=[app newWelcome];
    NSButton *later=nil,*live=nil,*preview=nil;
    for(NSView *view in app.welcome.contentView.subviews)if([view isKindOfClass:NSButton.class]){
        NSButton *button=(NSButton*)view;
        if(button.action==@selector(previewClock:))preview=button;
        if(button.action==@selector(welcomeMusic:)){
            if(button.tag==1)live=button;
            else later=button;
        }
    }
    assert(later && live && preview && live.target==app);
    [app welcomeMusic:later];
    assert(!app.welcome && app.hourly && musicMode()==MUSIC_OFF);
    puts("PASS first launch invitation, opt-out, no duplicate on restart or CLI, hourly on");
    assert(NSWidth(app.panel.frame)==540 && NSHeight(app.panel.frame)==180);
    assert(NSMaxX(app.panel.frame)==NSMaxX(old));
    NSMenu *ratio=[[app controls] itemWithTitle:@"横向视野"].submenu;
    assert([ratio itemWithTag:3].state==NSControlStateValueOn);
    [app widen:[ratio itemWithTag:1]];
    [app resize:[[[app controls] itemWithTitle:@"浮窗高度"].submenu itemWithTag:240]];
    assert(growth()==ORIGINAL_GROWTH);
    assert(!app.panel.canBecomeKeyWindow && app.panel.level==NSFloatingWindowLevel);
    assert(app.panel.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces);
    assert(NSWidth(app.panel.frame)==240 && !app.clear && !app.through);
    NSRect prev=app.panel.frame;
    drag(app,NSMakePoint(102,102),NSMakePoint(32,202));
    assert(NSMinX(app.panel.frame)==NSMinX(prev)-70 && NSMinY(app.panel.frame)==NSMinY(prev)+100);
    drag(app,NSMakePoint(233,7),NSMakePoint(283,-43));
    assert(NSWidth(app.panel.frame)==290);
    NSMenu *m=[app controls];
    // Exercise the wall clock without changing the system date or waiting an hour.
    struct tm midnight={.tm_year=126,.tm_mon=1,.tm_mday=6,.tm_isdst=-1};
    time_t top=mktime(&midnight);
    HourWatch w={0};int hour=-1;
    assert(!hourCrossed(&w,top-1,1,&hour) && hour==23);
    assert(hourCrossed(&w,top,0,&hour) && hour==0);
    assert(!hourCrossed(&w,top,0,&hour) && !hourCrossed(&w,top+1,0,&hour));
    assert(!hourCrossed(&w,top+3600,0,&hour)); // slept
    assert(!hourCrossed(&w,top+7200,1,&hour)); // resumed at the hour
    assert(!hourCrossed(&w,top+10799,0,&hour));
    assert(hourCrossed(&w,top+10801,0,&hour) && hour==3);
    NSMenu *chime=[m itemWithTitle:@"鱼群报时"].submenu;
    assert(chime.numberOfItems==3 && [chime itemAtIndex:0].state==NSControlStateValueOn);
    assert([chime itemWithTitle:@"自定义提醒…"].action==@selector(editReminder:));
    assert([[app clockReminder] isEqual:@"休息一下"]);
    assert([normalizeReminder(@"   ") isEqual:@"休息一下"] && !normalizeReminder(@"🚲"));
    assert([normalizeReminder(@"  喝点水  ") isEqual:@"喝点水"]);
    assert(!normalizeReminder(@"这个提醒已经超过了十二个汉字"));
    app.reminderField=[NSTextField new];app.reminderField.stringValue=@"喝点水";
    NSButton *save=[NSButton new];[app saveReminder:save];
    assert([[app.prefs stringForKey:@"clockReminder"] isEqual:@"喝点水"]);
    app.reminderField.stringValue=@"🐟";[app saveReminder:save];
    assert([[app clockReminder] isEqual:@"喝点水"]);
    [app resetReminder:nil];[app saveReminder:save];
    assert([[app clockReminder] isEqual:@"休息一下"]);
    assert([m itemWithTitle:@"鱼群传信…"].action==@selector(openLetters:));
    assert(![app playLetter:@"隐藏"]);
    [app show];
    assert([app playLetter:@"生日快乐"]);
    assert(app.activeText && !app.clockPanel.canBecomeKeyWindow && app.clockPanel.ignoresMouseEvents);
    assert(NSEqualRects(app.clockPanel.screen.frame,NSScreen.screens.firstObject.frame));
    assert(![app playLetter:@"正在播放"]);
    seekClock(app,5);
    assert(countPixels(raster(app.clockPanel.contentView,1140))>5000);
    seekClock(app,SHOAL_SECONDS);
    assert(!app.activeText && !app.clockPanel);
    assert([app playLetter:@"今天一起去看海吗"]);
    seekClock(app,SHOAL_SECONDS);
    assert([app.activeText isEqual:letterMask(@"去看海吗")]);
    [app endClock];
    assert(![app playLetter:@"一二三四五六七八九十甲乙丙"]);
    assert([app playLetter:@"HI!"]);
    [app sleep:nil];assert(!app.activeText && !app.clockPanel);
    [app.panel orderOut:nil];[app wake:nil];
    puts("PASS letter mask, busy, primary only, no activation, sleep cleanup");
    NSRect oldBox=app.panel.frame;
    uint32_t oldGrowth=growth();
    // Exercise a real text responder offscreen. Keep a partially composed
    // word through both screen transitions without sending global keystrokes.
    NSWindow *editor=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,400,60)
        styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    NSTextView *text=[[NSTextView alloc] initWithFrame:editor.contentView.bounds];
    editor.contentView=text;
    assert([editor makeFirstResponder:text]);
    [text insertText:@"海" replacementRange:NSMakeRange(NSNotFound,0)];
    [text setMarkedText:@"ch" selectedRange:NSMakeRange(2,0) replacementRange:NSMakeRange(NSNotFound,0)];
    assert(text.hasMarkedText && editor.firstResponder==text);
    NSWindow *originalKey=NSApp.keyWindow;
    // Exercise real menu targets and drawing, without requesting audio access.
    assert(musicMode()==MUSIC_OFF && [m itemWithTitle:@"音乐模式"].action==@selector(toggleMusic:));
    NSMenu *fx=[m itemWithTitle:@"音乐效果"].submenu;
    assert([fx itemWithTag:SEA_BALLET].tag==SEA_BALLET);
    assert([[fx itemWithTag:SEA_BALLET].title hasPrefix:@"海底音乐剧"]);
    assert([fx itemAtIndex:0].tag==KELP_ONLY && musicStyle()==KELP_ONLY);
    assert([m itemWithTitle:@"海草电平…"].action==@selector(showKelp:));
    [app makeKelpPanel];
    for(int i=0;i<4;i++){
        NSSlider *slider=app.kelpSliders[i];
        slider.intValue=12+i*10;[app editKelp:slider];
        assert(fieldValue(app.kelp,i)==12+i*10 && [app.prefs integerForKey:@"kelpRange"]==app.kelp);
    }
    app.kelpSliders[0].intValue=95;[app editKelp:app.kelpSliders[0]];
    assert(lowOf(app.kelp)==21 && highOf(app.kelp)==22);
    NSButton *reset=[NSButton new];reset.tag=-1;[app editKelp:reset];
    assert(app.kelp==kelpDefaults());
    [fx performActionForItemAtIndex:[fx indexOfItemWithTitle:@"无声试跳 15 秒"]];
    assert(musicMode()==MUSIC_DEMO && !app.panel.canBecomeKeyWindow);
    NSMenu *dancing=[app controls];
    assert([dancing itemWithTitle:@"投喂一颗星"].action==@selector(give:));
    assert([dancing itemWithTitle:@"唤海马"].action==@selector(summon:));
    assert([dancing itemWithTitle:@"此刻的海窗"].submenu.numberOfItems>0);
    NSMutableSet *musicImages=[NSMutableSet set];
    for(int k=0;k<MUSIC_STYLES;k++){
        [fx performActionForItemAtIndex:[fx indexOfItemWithTag:k]];
        assert((int)musicStyle()==k && [app.prefs integerForKey:@"musicStyle"]==k);
        for(int step=0;step<8;step++){musicTick(.04);advanceOcean(1);}
        NSBitmapImageRep *frame=raster(app.scene,480);
        assert(countPixels(frame)>1400);
        [musicImages addObject:[NSData dataWithBytes:frame.bitmapData length:frame.bytesPerRow*frame.pixelsHigh]];
        assert(text.hasMarkedText && editor.firstResponder==text && NSApp.keyWindow==originalKey);
    }
    assert(musicImages.count==MUSIC_STYLES);
    drag(app,NSMakePoint(83,100),NSMakePoint(83,100));
    assert(!feed(0)); // Clicked in music mode, a real star is falling.
    [app frame:nil];
    [app pause:nil];assert(musicStatus()==MUSIC_PAUSED && !app.timer);
    [app pause:nil];assert(musicStatus()==MUSIC_DEMONSTRATING);
    [app toggle:nil];assert(musicStatus()==MUSIC_PAUSED);
    [app toggle:nil];assert(musicStatus()==MUSIC_DEMONSTRATING);
    [app sleep:nil];assert(musicStatus()==MUSIC_PAUSED);
    [app wake:nil];assert(musicStatus()==MUSIC_DEMONSTRATING);
    musicTick(16);
    assert(growth()==oldGrowth && musicMode()==MUSIC_OFF && NSEqualRects(app.panel.frame,oldBox));
    assert(text.hasMarkedText && editor.firstResponder==text && NSApp.keyWindow==originalKey);
    [app.panel orderOut:nil];[app schedule];
    puts("PASS music menu, live aquarium, real feeding, silent preview, style selection, input focus, pause, hide and sleep");
    [app checkClock:top-1 reset:YES];
    [app checkClock:top reset:NO];
    NSMutableSet<NSValue*> *seen=[NSMutableSet set];
    ShoalVisit chosen=app.visit;
    assert(chosen.species==[app.prefs integerForKey:@"lastShoal"]);
    assert(!chosen.trevally || chosen.species==CLOCK_FUSILIER);
    NSMenu *reported=[[app controls] itemWithTitle:@"鱼群报时"].submenu;
    assert([reported itemWithTag:chosen.species].action==@selector(fieldGuide:));
    if(chosen.trevally)assert([reported itemWithTag:CLOCK_JACK].action==@selector(fieldGuide:));
    NSTimer *roundTimer=app.clockTimer;
    for(NSScreen *display in NSScreen.screens){
        NSValue *frame=[NSValue valueWithRect:display.frame];
        if([seen containsObject:frame])continue;
        [seen addObject:frame];
        assert(app.clockPanel && app.clockPanel.ignoresMouseEvents && !app.clockPanel.canBecomeKeyWindow);
        assert(!app.clockPanel.canBecomeMainWindow && !app.clockPanel.keyWindow);
        assert(app.clockPanel.becomesKeyOnlyIfNeeded && (app.clockPanel.styleMask & NSWindowStyleMaskNonactivatingPanel));
        assert(!app.clockPanel.contentView.acceptsFirstResponder && !app.clockPanel.contentView.needsPanelToBecomeKey);
        assert(NSApp.keyWindow==originalKey && editor.firstResponder==text && text.hasMarkedText);
        [text setMarkedText:@"chuang" selectedRange:NSMakeRange(6,0) replacementRange:text.markedRange];
        assert([text.string isEqualToString:@"海chuang"]);
        assert(app.clockTimer==roundTimer && app.clockHour==0 && app.clockMinute==0);
        assert(fabs(NSMidY(app.clockPanel.frame)-NSMidY(display.frame))<1);
        assert(fabs(NSMidX(app.clockPanel.frame)-NSMidX(display.frame))<1);
        assert(fabs(NSWidth(app.clockPanel.frame)-NSWidth(display.frame))<1);
        assert(app.visit.seed==chosen.seed && app.visit.species==chosen.species && app.visit.trevally==chosen.trevally);
        assert(!app.activeText && app.reminderMasks.count==1);
        NSPanel *previous=app.clockPanel;
        seekClock(app,4);
        assert(countPixels(raster(app.clockPanel.contentView,1140))>5000);
        ClockView *clock=(ClockView*)previous.contentView;
        app.clockLastTick-=1;
        [app clockFrame:nil];
        assert(clock.elapsed<4.2);
        assert(clock.duration>13 && clock.duration<16);
        for(int tick=0;tick<=10;tick++){
            seekClock(app,(5.5+tick*.4));
            assert(app.clockPanel==previous && previous.contentView==clock && !app.activeText);
            assert(countPixels(raster(clock,1140))>3500);
        }
        assert(app.clockPanel && app.clockDisplay==display && app.clockTimer==roundTimer);
        assert([app.reminderMasks[0] isEqual:letterMask(@"休息一下")]);
        assert(app.clockPanel.ignoresMouseEvents && !app.clockPanel.canBecomeKeyWindow);
        assert(fabs(NSMidX(app.clockPanel.frame)-NSMidX(display.frame))<1);
        assert(NSApp.keyWindow==originalKey && editor.firstResponder==text && text.hasMarkedText);
        assert(![app playLetter:@"不能插播"]);
        seekClock(app,10);
        assert(countPixels(raster(app.clockPanel.contentView,1140))>5000);
        seekClock(app,clock.duration);
        assert(!previous.visible);
        assert(NSApp.keyWindow==originalKey && editor.firstResponder==text && text.hasMarkedText);
    }
    assert(!app.clockPanel && !app.clockTimer && !app.clockScreens && !roundTimer.valid);
    [text insertText:@"窗" replacementRange:text.markedRange];
    assert(!text.hasMarkedText && [text.string isEqualToString:@"海窗"]);
    puts("PASS text responder, IME marked range and commit through clock handoffs");
    printf("PASS primary first, %lu screens once each, same time, no overlap\n",(unsigned long)seen.count);
    [app checkClock:top+1 reset:NO];assert(!app.clockPanel);
    [chime performActionForItemAtIndex:0];
    assert(!app.hourly && ![app.prefs boolForKey:@"hourlyShoal"]);
    [app checkClock:top-1 reset:YES];[app checkClock:top reset:NO];assert(!app.clockPanel);
    [chime performActionForItemAtIndex:1];assert(app.clockPanel && !app.hourly);
    assert(NSEqualRects(app.clockPanel.screen.frame,NSScreen.screens.firstObject.frame));
    assert(app.visit.species!=chosen.species);
    [app sleep:nil];
    assert(!app.clockPanel && !app.clockTimer && !app.clockScreens);
    [app wake:nil];assert(!app.clockPanel);
    [chime performActionForItemAtIndex:0];
    assert(app.hourly && NSEqualRects(app.panel.frame,oldBox) && growth()==oldGrowth);
    [app show];
    NSInteger beforeChase=[app.prefs integerForKey:@"lastShoal"];
    NSNotification *request=[NSNotification notificationWithName:ChaseRequest object:nil];
    [app receivePreview:request];
    NSPanel *chase=app.clockPanel;
    assert(chase && app.visit.trevally && !chase.keyWindow && NSApp.keyWindow==originalKey);
    [app receivePreview:request];
    assert(chase==app.clockPanel && beforeChase==[app.prefs integerForKey:@"lastShoal"]);
    [app endClock];
    [app.prefs setObject:@"站起来喝杯水吧" forKey:@"clockReminder"];
    [app playPreview:NO];
    assert(app.reminderMasks.count==2);
    [app.prefs setObject:@"喝水" forKey:@"clockReminder"];
    ClockView *sequence=(ClockView*)app.clockPanel.contentView;
    assert(sequence.duration>18 && sequence.duration<21);
    for(NSUInteger page=1;page<=2;page++){
        seekClock(app,5*(page+1));
        assert(sequence==app.clockPanel.contentView && app.clockDisplay==NSScreen.screens.firstObject);
        assert(countPixels(raster(sequence,1140))>3500);
    }
    [app toggleClock:nil];assert(!app.clockPanel && !app.reminderMasks);
    [app toggleClock:nil];[app playPreview:NO];
    assert(app.reminderMasks.count==1 && [app.reminderMasks[0] isEqual:letterMask(@"喝水")]);
    [app endClock];
    puts("PASS time then reminder on each screen, default/custom/invalid/long, snapshot and cancellation");
    [app.panel orderOut:nil];[app schedule];
    assert(NSApp.keyWindow==originalKey && editor.firstResponder==text);
    [app show];
    [app checkClock:top-1 reset:YES];
    assert([app playLetter:@"收到"]);
    NSPanel *letter=app.clockPanel;
    [app checkClock:top reset:NO];
    assert(app.clockPanel==letter && app.activeText);
    [app endClock];[app checkClock:top+12 reset:NO];
    assert(app.clockPanel && !app.activeText && app.clockHour==0 && app.clockMinute==0);
    [app endClock];[app checkClock:top+12 reset:NO];assert(!app.clockPanel);
    for(int h=1;h<=24;h++){
        time_t at=top+3600*h;
        assert(!clockDue(&w,at-1,1,1,0,&hour));
        assert(clockDue(&w,at,0,1,0,&hour) && hour==h%24);
        assert(!clockDue(&w,at,0,1,0,&hour));
    }
    assert(!clockDue(&w,top-1,1,1,0,&hour));
    assert(!clockDue(&w,top,0,1,1,&hour));
    assert(!clockDue(&w,top+60,0,1,0,&hour));
    assert(!clockDue(&w,top-1,1,1,0,&hour));
    assert(!clockDue(&w,top,0,1,1,&hour));
    assert(!clockDue(&w,top+2,1,1,0,&hour));
    assert(!clockDue(&w,top+3,0,1,0,&hour));
    [app.panel orderOut:nil];[app schedule];
    puts("PASS 24 hour boundaries, single deferred chime after letter, expiry and wake cancellation");
    puts("PASS hourly fish clock, midnight, wake, preview, transparent input, placement and cleanup");
    assert([m itemWithTitle:@"此刻的海窗"].submenu.numberOfItems>0);
    assert(crabLook()==RED_CLAW);
    NSMenu *styles=[m itemWithTitle:@"螃蟹品种"].submenu;
    assert(styles && styles.numberOfItems==CRAB_LOOKS+1);
    [app pause:nil];
    NSMutableSet *previews=[NSMutableSet set];
    NSMutableSet *renders=[NSMutableSet set];
    uint32_t saved=growth();
    for(int i=0;i<CRAB_LOOKS;i++){
        NSMenuItem *choice=[styles itemWithTag:i];
        assert(choice.target==app && choice.action==@selector(changeCrab:) && choice.image);
        [previews addObject:choice.image.TIFFRepresentation];
        [styles performActionForItemAtIndex:[styles indexOfItem:choice]];
        assert(crabLook()==i && app.paused && growth()==saved);
        assert([[[[app controls] itemWithTitle:@"螃蟹品种"] submenu] itemWithTag:i].state==NSControlStateValueOn);
        NSBitmapImageRep *frame=raster(app.scene,480);
        [renders addObject:[NSData dataWithBytes:frame.bitmapData length:frame.bytesPerRow*frame.pixelsHigh]];
    }
    assert(previews.count==CRAB_LOOKS && renders.count==CRAB_LOOKS);
    [app changeCrab:[styles itemWithTag:RED_CLAW]];
    [app pause:nil];
    assert([m itemWithTitle:@"漂来一片落叶"].action==@selector(nap:));
    assert([m itemWithTitle:@"生物对照图鉴"].action==@selector(fieldGuide:));
    assert([m itemWithTitle:@"唤海马"].action==@selector(summon:));
    [app resize:[[m itemWithTitle:@"浮窗高度"].submenu itemWithTag:240]];
    assert(NSWidth(app.panel.frame)==240);
    [app pin:nil];assert(app.panel.level==NSNormalWindowLevel);[app pin:nil];
    [app pass:nil];assert(app.panel.ignoresMouseEvents);[app pass:nil];assert(!app.panel.ignoresMouseEvents);
    [app pause:nil];assert(app.paused && !app.timer);[app pause:nil];
    [app glass:nil];
    NSBitmapImageRep* glass=raster(app.scene,480);
    assert([glass colorAtX:200 y:10].alphaComponent<.2);
    assert(countPixels(glass)>4000);
    [app glass:nil];
    NSBitmapImageRep* im=raster(app.scene,480);
    assert([im colorAtX:200 y:10].alphaComponent>.99);
    assert([im colorAtX:0 y:0].alphaComponent<.02);
    [app pause:nil];
    NSRect original=app.panel.frame;
    drag(app,NSMakePoint(4,62),NSMakePoint(-116,62));
    assert(NSWidth(app.panel.frame)==360 && NSHeight(app.panel.frame)==240);
    assert(NSMaxX(app.panel.frame)==NSMaxX(original));
    CGFloat left=NSMinX(app.panel.frame);
    drag(app,NSMakePoint(357,75),NSMakePoint(399,75));
    assert(NSWidth(app.panel.frame)==402 && NSMinX(app.panel.frame)==left);
    assert(NSHeight(app.panel.frame)==240 && app.paused);
    drag(app,NSMakePoint(397,75),NSMakePoint(4,75));
    assert(NSWidth(app.panel.frame)==240);
    [app widen:[ratio itemWithTag:0]];
    assert(NSWidth(app.panel.frame)==NSWidth(a)-8 && NSHeight(app.panel.frame)==240);
    NSBitmapImageRep *full=raster(app.scene,(int)NSWidth(app.scene.bounds));
    assert(full.pixelsHigh==240);
    [[full representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"build/wide.png" atomically:YES];
    if(NSScreen.screens.count==2){
        [app nextDisplay:nil];
        assert(app.panel.screen!=primary && NSWidth(app.panel.frame)==NSWidth(app.panel.screen.visibleFrame)-8);
        [app nextDisplay:nil];
        assert(app.panel.screen==primary && NSWidth(app.panel.frame)==NSWidth(a)-8);
    }
    [app widen:[ratio itemWithTag:3]];
    drag(app,NSMakePoint(711,9),NSMakePoint(651,29));
    assert(NSWidth(app.panel.frame)==660 && NSHeight(app.panel.frame)==220);
    [app resize:[[m itemWithTitle:@"浮窗高度"].submenu itemWithTag:240]];
    assert(NSWidth(app.panel.frame)==720 && NSHeight(app.panel.frame)==240);
    [app pause:nil];assert(!app.paused);
    beginOcean(12345,ORIGINAL_GROWTH);setOceanAspect(3);advanceOcean(35);
    im=raster(app.scene,720);
    assert(im.pixelsHigh==240);
    for(int i=0;i<3;i++){
        int lit=0;
        for(int y=0;y<180;y++)for(int x=240*i;x<240*(i+1);x++){
            unsigned char *p=im.bitmapData+y*im.bytesPerRow+x*4;
            lit+=p[0]+p[1]+p[2]>130;
        }
        assert(lit>120);
    }
    [[im representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"build/view.png" atomically:YES];
    // Render a long strip like the installed desktop. Check both backgrounds
    // and restore the panel size before testing the saved window placement.
    NSRect before=app.scene.frame;
    [app.scene setFrameSize:NSMakeSize(1072,180)];
    beginOcean(12345,ORIGINAL_GROWTH);setOceanAspect(1072./180);advanceOcean(35);
    [app glass:nil];
    NSBitmapImageRep *transparent=raster(app.scene,1072);
    assert([transparent colorAtX:1 y:1].alphaComponent<.2);
    [[transparent representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"build/glass.png" atomically:YES];
    [app glass:nil];
    NSURL *url=[NSURL fileURLWithPath:@"build/桌面海窗.gif"];
    int n=206;
    CGImageDestinationRef dst=CGImageDestinationCreateWithURL((__bridge CFURLRef)url,CFSTR("com.compuserve.gif"),n,NULL);
    NSDictionary *config=@{(__bridge NSString*)kCGImagePropertyGIFDictionary:@{(__bridge NSString*)kCGImagePropertyGIFLoopCount:@0}};
    CGImageDestinationSetProperties(dst,(__bridge CFDictionaryRef)config);
    NSDictionary *options=@{(__bridge NSString*)kCGImagePropertyGIFDictionary:@{(__bridge NSString*)kCGImagePropertyGIFDelayTime:@.04}};
    for(int j=0;j<n;++j)@autoreleasepool{
        NSBitmapImageRep *frame=raster(app.scene,1072);
        assert(countPixels(frame)>1500);
        CGImageDestinationAddImage(dst,frame.CGImage,(__bridge CFDictionaryRef)options);
        advanceOcean(1);
    }
    assert(CGImageDestinationFinalize(dst));CFRelease(dst);
    [app.scene setFrame:before];
    beginOcean(361,ORIGINAL_GROWTH);chooseCrab(CLASSIC);assert(request_ambush());advanceOcean(6);
    assert(display_mood()==1);assert(call_horse());
    assert(feed(0));assert(!feed(0));
    for(int i=0;i<9000;i++) advanceOcean(1);
    for(int i=0;i<300;i++){
        setOceanAspect(1+(i*13%37)*.5);
        advanceOcean(62);
        if(i%4==0)feed(0);
    }
    [app saveCrab];assert([app.prefs integerForKey:@"growth"]==growth());
    assert((growth()&0xffffff)>(ORIGINAL_GROWTH&0xffffff));
    [app changeCrab:[styles itemWithTag:BOXER]];
    chooseCrab(RED_CLAW);
    OceanApp *again=[OceanApp new];again.prefs=app.prefs;[again setUp:57625];
    assert(crabLook()==BOXER);
    assert((growth()&0xffffff)>(ORIGINAL_GROWTH&0xffffff) && NSEqualRects(app.panel.frame,again.panel.frame));
    fprintf(stdout,"PASS drag, resize, menu, overlay levels, hit testing, transparent and black backgrounds, %d animated frames, growth %u -> %u, restart %s\n",n,ORIGINAL_GROWTH&0xffffff,growth()&0xffffff,NSStringFromRect(again.panel.frame).UTF8String);
    [again widen:[ratio itemWithTag:1]];
    OceanApp *square=[OceanApp new];square.prefs=app.prefs;[square setUp:99];
    assert(NSWidth(square.panel.frame)==NSHeight(square.panel.frame));
    [app.prefs removePersistentDomainForName:suite];
    return 0;
}}
