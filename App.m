#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <WebKit/WebKit.h>
#import "Engine.h"
#import "ShoalClock.h"
#import "MusicMode.h"
#import "growth.h"
#import "LetterWindow.h"
#import "LetterMask.h"

// A command-line preview must never start a second AppKit event loop while
// the aquarium is running. Only the clock previews accept interprocess requests, no payload.
static NSString *const ClockRequest=@"local.prism.SeaWindow.preview";
static NSString *const ChaseRequest=@"local.prism.SeaWindow.chase";
static NSString *previewRequest(void){
    NSArray *args=NSProcessInfo.processInfo.arguments;
    if([args containsObject:@"--clock-chase"])return ChaseRequest;
    return [args containsObject:@"--clock"]?ClockRequest:nil;
}

static CGFloat clamp(CGFloat v, CGFloat a, CGFloat b){return MAX(a,MIN(v,b));}
static NSScreen *nearestScreen(NSPoint pt){
    CGFloat best=CGFLOAT_MAX;
    NSScreen *result=NSScreen.mainScreen;
    for(NSScreen *s in NSScreen.screens){
        NSRect f=s.frame;
        CGFloat dist=hypot(pt.x-clamp(pt.x,NSMinX(f),NSMaxX(f)),pt.y-clamp(pt.y,NSMinY(f),NSMaxY(f)));
        if(dist<best){best=dist; result=s;}
    }
    return result;
}
static NSRect fit(NSRect f, NSScreen *screen){
    NSRect usable=NSInsetRect(screen.visibleFrame,4,4);
    CGFloat h=round(clamp(NSHeight(f),128,MIN(780,MIN(NSWidth(usable),NSHeight(usable)))));
    CGFloat w=round(clamp(NSWidth(f),h,NSWidth(usable)));
    return NSMakeRect(round(clamp(f.origin.x,NSMinX(usable),NSMaxX(usable)-w)),
                      round(clamp(f.origin.y,NSMinY(usable),NSMaxY(usable)-h)),w,h);
}
static NSRect reframe(NSRect f, NSScreen *screen, CGFloat w, CGFloat h){
    NSRect usable=NSInsetRect(screen.visibleFrame,4,4);
    CGFloat x=NSMidX(f)-w/2, y=NSMidY(f)-h/2;
    if(NSMaxX(usable)-NSMaxX(f)<24)x=NSMaxX(f)-w;
    else if(NSMinX(f)-NSMinX(usable)<24)x=NSMinX(f);
    if(NSMinY(f)-NSMinY(usable)<24)y=NSMinY(f);
    return fit(NSMakeRect(x,y,w,h),screen);
}
static NSImage *barMark(void){
    NSImage *im=[NSImage imageWithSize:NSMakeSize(24,18) flipped:NO drawingHandler:^BOOL(NSRect r){
        [NSColor.blackColor set];
        NSBezierPath *p=NSBezierPath.bezierPath;
        p.lineWidth=1.55; p.lineCapStyle=NSLineCapStyleRound; p.lineJoinStyle=NSLineJoinStyleRound;
        for(int d=-1;d<=1;d+=2){
            [p moveToPoint:NSMakePoint(12+d*10.75,14)];
            [p lineToPoint:NSMakePoint(12+d*9,10)];
            [p lineToPoint:NSMakePoint(12+d*7.4,14.4)];
            [p moveToPoint:NSMakePoint(12+d*9,10)];
            [p lineToPoint:NSMakePoint(12+d*5.6,7)];
            [p moveToPoint:NSMakePoint(12+d*4,5.6)];
            [p lineToPoint:NSMakePoint(12+d*7.3,3.2)];
            [p moveToPoint:NSMakePoint(12+d*2.1,5.4)];
            [p lineToPoint:NSMakePoint(12+d*3.2,2.4)];
            [NSBezierPath fillRect:NSMakeRect(11.25+d*2.5,9,1.5,4)];
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(10.4+d*2.5,11.6,3.2,3.2)] fill];
        }
        [p stroke]; [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(6,4.3,12,6.2)] fill];
        return YES;
    }];
    im.template=YES;
    return im;
}
// Draw previews once, on the main thread. No animation timer or second ocean.
static NSImage *crabThumbnail(int look){
    static NSImage *portraits[CRAB_LOOKS];
    if(!portraits[look]){
        NSBitmapImageRep *rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
            pixelsWide:120 pixelsHigh:64 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        NSGraphicsContext *context=[NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
        CGContextRef c=context.CGContext;
        CGRect box=CGRectMake(0,0,120,64);
        CGPathRef edge=CGPathCreateWithRoundedRect(box,12,12,NULL);
        CGContextAddPath(c,edge);CGPathRelease(edge);
        CGContextSetRGBFillColor(c,.024,.046,.09,1);CGContextFillPath(c);
        drawCrabPortrait(c,CGRectInset(box,2,2),look);
        portraits[look]=[[NSImage alloc] initWithCGImage:rep.CGImage size:NSMakeSize(60,32)];
    }
    return portraits[look];
}
// Independent, short-lived transparent strip. It never changes the aquarium's
// frame, simulation, placement or input settings.
@interface ClockView : NSView {
    ShoalClock *shoal;
    CGContextRef buffer;
}
@property(nonatomic) double elapsed;
@property(nonatomic,readonly) double duration;
-(instancetype)initOn:(NSScreen*)screen hour:(int)hour minute:(int)minute visit:(ShoalVisit)visit mask:(NSData*)mask reminders:(NSArray<NSData*>*)pages;
@end
@implementation ClockView
-(BOOL)acceptsFirstResponder{return NO;}
-(BOOL)needsPanelToBecomeKey{return NO;}
-(instancetype)initOn:(NSScreen*)screen hour:(int)hour minute:(int)minute visit:(ShoalVisit)visit mask:(NSData*)mask reminders:(NSArray<NSData*>*)pages{
    if(!(self=[super initWithFrame:NSZeroRect]))return nil;
    CGFloat scale=screen.backingScaleFactor;
    int w=(int)round(NSWidth(screen.frame)*scale);
    int height=(int)round(NSHeight(screen.frame)*scale);
    const unsigned char *masks[LETTER_PAGES]={0};
    int count=(int)MIN(LETTER_PAGES,pages.count);
    for(int i=0;i<count;i++)masks[i]=pages[i].bytes;
    shoal=mask?newLetterShoal(w,height,mask.bytes,visit):newClockSequence(w,height,hour,minute,visit,masks,count);
    if(!shoal)return nil;
    int h=shoalHeight(shoal);
    CGColorSpaceRef rgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    buffer=CGBitmapContextCreate(NULL,w,h,8,w*4,rgb,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
    CGColorSpaceRelease(rgb);
    if(!buffer)return nil;
    self.frame=NSMakeRect(0,0,NSWidth(screen.frame),h/scale);
    return self;
}
-(void)drawRect:(NSRect)rect{
    drawShoal(shoal,self.elapsed,CGBitmapContextGetData(buffer));
    CGImageRef frame=CGBitmapContextCreateImage(buffer);
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    CGContextSetBlendMode(c,kCGBlendModeCopy);
    CGContextDrawImage(c,self.bounds,frame);
    CGImageRelease(frame);
}
-(double)duration{return shoalDuration(shoal);}
-(void)dealloc{if(buffer)CGContextRelease(buffer);freeShoal(shoal);}
@end

@class WindowView;
@interface OceanApp : NSObject <NSApplicationDelegate,NSMenuDelegate,WKNavigationDelegate>
@property(nonatomic,strong) NSPanel *panel,*kelpPanel,*welcome;
@property(nonatomic,strong) NSArray<NSSlider *> *kelpSliders;
@property(nonatomic,strong) NSArray<NSTextField *> *kelpLabels;
@property(nonatomic,strong) NSTextField *kelpStatus;
@property(nonatomic,strong) NSButton *kelpLive,*kelpDemo;
@property(nonatomic,strong) NSPopUpButton *kelpStyles;
@property(nonatomic) uint32_t kelp;
@property(nonatomic,strong) NSWindow *guideWindow;
@property(nonatomic,strong) WKWebView *atlas;
@property(nonatomic,strong) WindowView *scene;
@property(nonatomic,strong) NSStatusItem *item;
@property(nonatomic,strong) NSUserDefaults *prefs;
@property(nonatomic,strong) NSTimer *timer;
@property(nonatomic,strong) LetterWindow *letters;
@property(nonatomic,strong) NSData *activeText;
@property(nonatomic,strong) NSEnumerator<NSData*> *remainingText;
@property(nonatomic,strong) NSPanel *clockPanel;
@property(nonatomic,strong) NSWindow *reminderWindow;
@property(nonatomic,strong) NSTextField *reminderField,*reminderNote;
@property(nonatomic,strong) NSArray<NSData*> *reminderMasks;
@property(nonatomic,strong) NSScreen *clockDisplay;
@property(nonatomic,strong) NSTimer *clockTimer;
@property(nonatomic) CFTimeInterval clockLastTick;
@property(nonatomic,strong) NSEnumerator<NSScreen*> *clockScreens;
@property(nonatomic) int clockHour,clockMinute;
@property(nonatomic) ShoalVisit visit;
@property(nonatomic) HourWatch watch;
@property(nonatomic) BOOL hourly;
@property(nonatomic) BOOL paused,clear,through,pinned,asleep;
@property(nonatomic) uint32_t lastProgress;
@property(nonatomic) CFTimeInterval lastTime;
-(void)resume;
-(void)give:(id)sender;
-(void)rememberFrame;
-(NSMenu*)controls;
@end
@interface OceanPanel : NSPanel
@end
@implementation OceanPanel
-(BOOL)canBecomeKeyWindow{return NO;}
-(BOOL)canBecomeMainWindow{return NO;}
@end
@interface WindowView : NSView
@property(nonatomic,weak) OceanApp *owner;
@property(nonatomic) NSPoint down;
@property(nonatomic) NSRect original;
@property(nonatomic) NSInteger edge;
@property(nonatomic) BOOL moving,scaling,tracking;
@end
@implementation WindowView
-(BOOL)acceptsFirstMouse:(NSEvent*)event{return YES;}
-(BOOL)mouseDownCanMoveWindow{return NO;}
-(void)setFrameSize:(NSSize)size{
    [super setFrameSize:size];
    if(self.owner && size.height>0)setOceanAspect(size.width/size.height);
    self.needsDisplay=YES;
}
-(void)drawRect:(NSRect)rect{
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    CGContextClearRect(c,self.bounds);
    CGFloat radius=NSHeight(self.bounds)*.085;
    if(!self.owner.clear){
        NSBezierPath *edge=[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:radius yRadius:radius];
        [edge addClip];
        [NSColor.blackColor setFill];NSRectFill(self.bounds);
    }else if(!self.owner.through){
        // Keep the resize and drag areas clickable between transparent glyphs.
        [[NSColor colorWithWhite:0 alpha:.012] setFill];NSRectFill(self.bounds);
    }
    drawOcean(c,self.bounds);
}
-(void)resetCursorRects{
    CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    [self addCursorRect:NSMakeRect(12,23,w-24,h-23) cursor:NSCursor.openHandCursor];
    [self addCursorRect:NSMakeRect(12,0,w-35,23) cursor:NSCursor.openHandCursor];
    [self addCursorRect:NSMakeRect(0,0,12,h) cursor:NSCursor.resizeLeftRightCursor];
    [self addCursorRect:NSMakeRect(w-12,23,12,h-23) cursor:NSCursor.resizeLeftRightCursor];
    [self addCursorRect:NSMakeRect(NSWidth(self.bounds)-23,0,23,23) cursor:NSCursor.crosshairCursor];
}
-(void)rightMouseDown:(NSEvent*)event{
    [NSMenu popUpContextMenu:[self.owner controls] withEvent:event forView:self];
}
-(void)mouseDown:(NSEvent*)event{
    if(event.modifierFlags & NSEventModifierFlagControl){[self rightMouseDown:event];return;}
    self.tracking=YES;self.moving=NO;
    self.original=self.window.frame;
    self.down=[self.window convertPointToScreen:event.locationInWindow];
    CGFloat x=event.locationInWindow.x;
    self.edge=x<12?-1:x>=NSWidth(self.bounds)-12?1:0;
    self.scaling=event.locationInWindow.x>=NSWidth(self.bounds)-23 && event.locationInWindow.y<23;
}
-(void)mouseDragged:(NSEvent*)event{
    if(!self.tracking)return;
    NSPoint pt=[self.window convertPointToScreen:event.locationInWindow];
    CGFloat dx=pt.x-self.down.x,dy=pt.y-self.down.y;
    if(!self.moving && hypot(dx,dy)<3)return;
    self.moving=YES;
    NSRect f=self.original;
    if(self.scaling || self.edge){
        NSScreen *screen=nearestScreen(NSMakePoint(NSMidX(f),NSMidY(f)));
        NSRect area=NSInsetRect(screen.visibleFrame,4,4);
        if(self.scaling){
            CGFloat ratio=NSWidth(f)/NSHeight(f);
            CGFloat limit=MIN(780,MIN(NSMaxY(f)-NSMinY(area),(NSMaxX(area)-NSMinX(f))/ratio));
            CGFloat h=clamp(NSHeight(f)+(fabs(dx/ratio)>fabs(dy)?dx/ratio:-dy),128,limit);
            f.origin.y=NSMaxY(f)-h; f.size=NSMakeSize(h*ratio,h);
        }else{
            CGFloat fixed=self.edge<0?NSMaxX(f):NSMinX(f);
            CGFloat limit=self.edge<0?fixed-NSMinX(area):NSMaxX(area)-fixed;
            f.size.width=clamp(NSWidth(f)+self.edge*dx,NSHeight(f),limit);
            if(self.edge<0)f.origin.x=fixed-NSWidth(f);
        }
        [self.window setFrame:fit(f,screen) display:YES];
        [self.window invalidateCursorRectsForView:self];
    }else{
        [NSCursor.closedHandCursor set];
        f=NSOffsetRect(f,dx,dy);
        [self.window setFrameOrigin:f.origin];
    }
}
-(void)mouseUp:(NSEvent*)event{
    if(!self.tracking)return;
    self.tracking=NO;
    if(!self.moving){
        if(!self.edge && !self.scaling){
            [self.owner resume];
            double pos=MAX(1,event.locationInWindow.x*217/NSHeight(self.bounds));
            if(musicMode()!=MUSIC_OFF)musicClick(pos);
            feed((unsigned)pos);
        }
        return;
    }
    NSRect f=self.window.frame;
    [self.window setFrame:fit(f,nearestScreen(NSMakePoint(NSMidX(f),NSMidY(f)))) display:YES];
    [self.window invalidateCursorRectsForView:self];
    [self.owner rememberFrame];
}
@end

static NSString *styleName(int i){
    return @[@"海底音乐剧 · 全员起舞",@"双声潮汐 · 左右海草",@"鱼群领舞 · 鱼列起伏",
             @"海窗合奏 · 海草和鱼群",@"自然巡游 · 仅海草跟歌"][i];
}
@implementation OceanApp
#include "KelpPanel.inc"
#include "ClockReminder.inc"
-(void)saveCrab{
    uint32_t now=growth();
    if(now!=self.lastProgress){
        [self.prefs setInteger:now forKey:@"growth"];
        self.lastProgress=now;
    }
}
-(void)rememberFrame{
    [self.prefs setObject:NSStringFromRect(self.panel.frame) forKey:@"placement"];
}
-(void)correctFrame{
    NSRect f=self.panel.frame;
    [self.panel setFrame:fit(f,nearestScreen(NSMakePoint(NSMidX(f),NSMidY(f)))) display:YES];
    [self.panel invalidateCursorRectsForView:self.scene];
}
-(void)corner:(id)sender{
    NSScreen *s=NSScreen.mainScreen?:NSScreen.screens.firstObject;
    NSRect bounds=s.visibleFrame;
    [self.panel setFrame:fit(NSMakeRect(NSMaxX(bounds)-740,NSMinY(bounds)+20,720,240),s) display:YES];
    self.through=NO; [self applyOptions];[self show];[self rememberFrame];
}
-(void)place:(NSRect)f{
    [self.panel setFrame:f display:YES];
    [self.panel invalidateCursorRectsForView:self.scene];[self rememberFrame];
}
-(void)resize:(NSMenuItem*)sender{
    NSRect f=self.panel.frame;
    CGFloat height=sender.tag;
    [self place:reframe(f,self.panel.screen?:NSScreen.mainScreen,height*NSWidth(f)/NSHeight(f),height)];
}
-(void)widen:(NSMenuItem*)sender{
    NSScreen *s=self.panel.screen?:NSScreen.mainScreen;
    NSRect f=self.panel.frame;
    CGFloat w=sender.tag?sender.tag*NSHeight(f):NSWidth(s.visibleFrame)-8;
    [self place:reframe(f,s,w,NSHeight(f))];
}
-(void)nextDisplay:(id)sender{
    NSArray *screens=NSScreen.screens;
    if(screens.count<2)return;
    NSScreen *current=self.panel.screen?:NSScreen.mainScreen;
    NSScreen *other=screens[([screens indexOfObject:current]+1)%screens.count];
    NSRect area=other.visibleFrame,f=self.panel.frame;
    if(NSWidth(f)>=NSWidth(current.visibleFrame)-8)f.size.width=NSWidth(area)-8;
    f.origin=NSMakePoint(NSMaxX(area)-NSWidth(f)-20,NSMinY(area)+20);
    [self place:fit(f,other)];
}
-(void)applyOptions{
    self.panel.ignoresMouseEvents=self.through;
    self.panel.level=self.pinned?NSFloatingWindowLevel:NSNormalWindowLevel;
    self.panel.hasShadow=!self.clear;
    [self.panel invalidateShadow];
    self.scene.needsDisplay=YES;
    [self.prefs setBool:self.through forKey:@"pass"];
    [self.prefs setBool:self.clear forKey:@"clear"];
    [self.prefs setBool:self.pinned forKey:@"top"];
}
-(void)setUp:(uint32_t)seed{
    [self.prefs registerDefaults:@{@"top":@YES,@"hourlyShoal":@YES,@"growth":@(ORIGINAL_GROWTH)}];
    [self.prefs registerDefaults:@{@"musicStyle":@(KELP_ONLY)}];
    musicSelectStyle((int)[self.prefs integerForKey:@"musicStyle"]);
    self.kelp=kelpChecked((uint32_t)[self.prefs integerForKey:@"kelpRange"]);
    sceneSetKelp(self.kelp);
    self.hourly=[self.prefs boolForKey:@"hourlyShoal"];
    self.pinned=[self.prefs boolForKey:@"top"];
    self.through=[self.prefs boolForKey:@"pass"];
    self.clear=[self.prefs boolForKey:@"clear"];
    uint32_t g=(uint32_t)[self.prefs integerForKey:@"growth"];
    if((g>>24)>10)g=ORIGINAL_GROWTH;
    beginOcean(seed,g);[self saveCrab];
    chooseCrab((int)[self.prefs integerForKey:@"crabLook"]);
    NSRect area=NSScreen.mainScreen.visibleFrame;
    NSRect f=NSMakeRect(NSMaxX(area)-740,NSMinY(area)+20,720,240);
    NSString *placement=[self.prefs stringForKey:@"placement"];
    if(placement.length){
        NSRect saved=NSRectFromString(placement);
        if(!NSIsEmptyRect(saved))f=saved;
    }
    NSScreen *destination=nearestScreen(NSMakePoint(NSMidX(f),NSMidY(f)));
    if(![self.prefs boolForKey:@"wideV2"] && NSWidth(f)==NSHeight(f))
        f=reframe(f,destination,NSHeight(f)*3,NSHeight(f));
    NSWindowStyleMask style=NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel;
    self.panel=[[OceanPanel alloc] initWithContentRect:fit(f,destination) styleMask:style backing:NSBackingStoreBuffered defer:NO];
    self.panel.releasedWhenClosed=NO;
    self.panel.title=@"海窗";
    self.panel.opaque=NO;self.panel.backgroundColor=NSColor.clearColor;
    self.panel.hidesOnDeactivate=NO; self.panel.becomesKeyOnlyIfNeeded=YES;
    self.panel.restorable=NO;
    self.panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
    self.scene=[[WindowView alloc] initWithFrame: NSMakeRect(0,0,NSWidth(self.panel.frame),NSHeight(self.panel.frame))];
    self.scene.owner=self;
    self.scene.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    self.panel.contentView=self.scene;
    self.scene.wantsLayer=YES;
    self.scene.layerContentsRedrawPolicy=NSViewLayerContentsRedrawDuringViewResize;
    setOceanAspect(NSWidth(self.scene.bounds)/NSHeight(self.scene.bounds));
    [self rememberFrame];
    [self.prefs setBool:YES forKey:@"wideV2"];
    [self applyOptions];
    advanceOcean(1);
}
// A fresh profile gets a nonmodal invitation. The clock and the aquarium
// keep running even if the user leaves this window open.
-(BOOL)offerMusicOnLaunch:(NSArray<NSString*>*)arguments{
    if(@available(macOS 14.2,*)){
        if([self.prefs boolForKey:@"wideV2"])return NO;
        for(NSString *flag in @[@"--clock",@"--clock-chase",@"--music",@"--music-preview",@"--guide",@"--kelp-controls"])
            if([arguments containsObject:flag])return NO;
        return YES;
    }
    return NO;
}
-(void)welcomeMusic:(NSButton*)sender{
    [self.welcome close];self.welcome=nil;
    if(sender.tag==1){
        [self setMusic:MUSIC_LIVE];
        [self showKelp:nil];
    }
}
-(NSPanel*)newWelcome{
    NSPanel *p=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,432,260)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    p.title=@"欢迎来到海窗";p.releasedWhenClosed=NO;p.restorable=NO;
    p.hidesOnDeactivate=NO;p.floatingPanel=YES;p.level=NSFloatingWindowLevel;
    NSView *view=p.contentView;
    void (^section)(CGFloat,NSString*,NSString*,NSString*)=^(CGFloat y,NSString *symbol,NSString *title,NSString *note){
        NSImageView *icon=[NSImageView imageViewWithImage:[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil]];
        icon.frame=NSMakeRect(20,y-4,28,28);icon.contentTintColor=NSColor.systemTealColor;
        [view addSubview:icon];
        NSTextField *head=[NSTextField labelWithString:title];
        head.font=[NSFont boldSystemFontOfSize:15];head.frame=NSMakeRect(58,y,354,22);
        [view addSubview:head];
        NSTextField *detail=[NSTextField wrappingLabelWithString:note];
        detail.textColor=NSColor.secondaryLabelColor;detail.font=[NSFont systemFontOfSize:13];
        detail.frame=NSMakeRect(58,y-61,350,57);[view addSubview:detail];
    };
    section(218,@"clock",self.hourly?@"整点报时已开启":@"整点报时已关闭",
            @"鱼群会先拼出时间，再拼出「休息一下」。右键海窗，打开「鱼群报时」即可修改提醒。");
    section(127,@"waveform",@"要让海草跟着音乐起舞吗？",
            @"开启后，请允许海窗录制系统音频。海窗只在本机分析播放的声音，不用麦克风，也不保存或上传声音。跳过不影响报时。");
    NSButton *preview=[NSButton buttonWithTitle:@"预览报时" target:self action:@selector(previewClock:)];
    NSButton *later=[NSButton buttonWithTitle:@"暂不开启" target:self action:@selector(welcomeMusic:)];
    NSButton *live=[NSButton buttonWithTitle:@"开启音乐模式…" target:self action:@selector(welcomeMusic:)];
    live.tag=1;later.keyEquivalent=@"\033";
    preview.frame=NSMakeRect(14,16,104,34);
    later.frame=NSMakeRect(174,16,104,34);live.frame=NSMakeRect(276,16,142,34);
    for(NSButton *b in @[preview,later,live])[view addSubview:b];
    [p center];return p;
}
-(void)applicationDidFinishLaunching:(NSNotification*)note{
    self.prefs=NSUserDefaults.standardUserDefaults;
    BOOL invite=[self offerMusicOnLaunch:NSProcessInfo.processInfo.arguments];
    [self setUp:arc4random()];
    self.item=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    self.item.button.image=barMark();
    self.item.button.toolTip=@"海窗 · 点击管理桌面鱼缸";
    self.item.menu=[[NSMenu alloc] initWithTitle:@"海窗"];
    self.item.menu.delegate=self;
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(sleep:) name:NSWorkspaceScreensDidSleepNotification object:nil];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(wake:) name:NSWorkspaceScreensDidWakeNotification object:nil];
    [self show];
    NSDistributedNotificationCenter *center=NSDistributedNotificationCenter.defaultCenter;
    NSString *address=@(NSProcessInfo.processInfo.processIdentifier).stringValue;
    for(NSString *name in @[ClockRequest,ChaseRequest])
        [center addObserver:self selector:@selector(receivePreview:) name:name object:address
              suspensionBehavior:NSNotificationSuspensionBehaviorDrop];
    NSString *request=previewRequest();
    if(invite){
        self.welcome=[self newWelcome];
        [self.welcome orderFrontRegardless];
    }
    if(request)[self playPreview:[request isEqualToString:ChaseRequest]];
    if([NSProcessInfo.processInfo.arguments containsObject:@"--natural"]){
        musicSelectStyle(KELP_ONLY);[self.prefs setInteger:KELP_ONLY forKey:@"musicStyle"];
    }
    if([NSProcessInfo.processInfo.arguments containsObject:@"--music-preview"])musicSwitch(MUSIC_DEMO);
    if([NSProcessInfo.processInfo.arguments containsObject:@"--music"])musicSwitch(MUSIC_LIVE);
    if([NSProcessInfo.processInfo.arguments containsObject:@"--kelp-controls"])[self showKelp:nil];
    if([NSProcessInfo.processInfo.arguments containsObject:@"--guide"])[self fieldGuide:nil];
}
-(void)applicationDidChangeScreenParameters:(NSNotification*)note{_watch.pendingUntil=0;[self endClock];if(self.panel)[self correctFrame];}
-(BOOL)applicationShouldHandleReopen:(NSApplication*)app hasVisibleWindows:(BOOL)visible{
    if(self.panel){
        self.through=NO;[self applyOptions];[self correctFrame];[self show];
    }
    return YES;
}
-(void)applicationWillTerminate:(NSNotification*)note{
    musicSwitch(MUSIC_OFF);
    [self.letters disconnect];
    [NSDistributedNotificationCenter.defaultCenter removeObserver:self];
    [self endClock];[self saveCrab];[self rememberFrame];[self.timer invalidate];
}
-(void)sleep:(NSNotification*)note{self.asleep=YES;[self saveCrab];[self schedule];}
-(void)wake:(NSNotification*)note{self.asleep=NO;[self schedule];}
-(void)endClock{
    [self.clockTimer invalidate];self.clockTimer=nil;
    [self.clockPanel orderOut:nil];self.clockPanel=nil;
    self.clockScreens=nil;self.activeText=nil;self.remainingText=nil;
    self.clockDisplay=nil;self.reminderMasks=nil;
}
-(void)nextClockScreen{
    [self.clockPanel orderOut:nil];self.clockPanel=nil;
    NSScreen *screen=nil;
    ClockView *v=nil;
    if(self.remainingText){
        // Peer messages stay on the primary display, separate from the clock.
        self.activeText=self.remainingText.nextObject;
        screen=NSScreen.screens.firstObject;
        if(self.activeText && screen)
            v=[[ClockView alloc] initOn:screen hour:0 minute:0
                 visit:(ShoalVisit){arc4random(),CLOCK_FUSILIER,0} mask:self.activeText reminders:nil];
    }else{
        while(!v && (screen=self.clockScreens.nextObject)){
            self.clockDisplay=screen;
            v=[[ClockView alloc] initOn:screen hour:self.clockHour minute:self.clockMinute
                visit:self.visit mask:nil reminders:self.reminderMasks];
        }
    }
    if(!v){[self endClock];return;}
    NSRect strip=NSOffsetRect(v.frame,NSMinX(screen.frame),NSMidY(screen.frame)-NSHeight(v.frame)/2);
    OceanPanel *p=[[OceanPanel alloc] initWithContentRect:strip
        styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    p.title=self.activeText?@"海窗 · 鱼群传信":@"海窗 · 鱼群报时";p.releasedWhenClosed=NO;p.restorable=NO;
    p.opaque=NO;p.backgroundColor=NSColor.clearColor;p.hasShadow=NO;
    p.ignoresMouseEvents=YES;p.hidesOnDeactivate=NO;p.animationBehavior=NSWindowAnimationBehaviorNone;
    // Never activate the app or restore a previous window. The user may
    // change editors (or still have marked IME text) during a screen handoff.
    p.becomesKeyOnlyIfNeeded=YES;p.excludedFromWindowsMenu=YES;
    p.collectionBehavior=self.panel.collectionBehavior|NSWindowCollectionBehaviorTransient;
    p.level=NSFloatingWindowLevel+1;
    p.contentView=v;self.clockPanel=p;
    self.clockLastTick=CACurrentMediaTime();
    [p orderFrontRegardless];
}
-(void)clockFrame:(NSTimer*)timer{
    ClockView *v=(ClockView*)self.clockPanel.contentView;
    double now=CACurrentMediaTime();
    double elapsed=shoalStep(v.elapsed,now-self.clockLastTick,self.activeText!=nil);
    self.clockLastTick=now;
    if(elapsed>=v.duration){[self nextClockScreen];return;}
    v.elapsed=elapsed;v.needsDisplay=YES;
}
-(void)openLetters:(id)sender{
    if(!self.letters){
        self.letters=[LetterWindow new];
        __weak OceanApp *owner=self;
        self.letters.play=^BOOL(NSString *s){return [owner playLetter:s];};
        self.letters.cancel=^{if(owner.activeText)[owner endClock];};
    }
    [NSApp activateIgnoringOtherApps:YES];
    [self.letters showWindow:nil];
}
static NSArray<NSData*> *textMasks(NSString *text){
    if(text.length>LETTER_MAX)return nil;
    unichar chars[LETTER_MAX];LetterPages pages;
    [text getCharacters:chars range:NSMakeRange(0,text.length)];
    if(!splitLetter(&pages,chars,(int)text.length))return nil;
    NSMutableArray *masks=[NSMutableArray array];
    for(int i=0;i<pages.count;i++){
        NSUInteger n=0;while(pages.lines[i][n])n++;
        NSData *mask=letterMask([NSString stringWithCharacters:pages.lines[i] length:n]);
        if(!mask)return nil;
        [masks addObject:mask];
    }
    return masks;
}
-(BOOL)playLetter:(NSString*)text{
    if(self.clockPanel || !self.panel.visible || self.paused || self.asleep || !NSScreen.screens.count)return NO;
    NSArray *masks=textMasks(text);
    if(!masks.count)return NO;
    self.remainingText=masks.objectEnumerator;
    [self beginPlayback];
    return self.clockPanel!=nil;
}
-(void)startClock:(int)hour minute:(int)minute chase:(BOOL)chase{
    [self endClock];
    if(self.asleep)return;
    // The first screen owns the primary menu bar. mainScreen instead
    // follows the key window. Take one snapshot for the whole round.
    NSMutableArray<NSScreen*> *screens=[NSMutableArray array];
    NSMutableSet<NSValue*> *frames=[NSMutableSet set];
    for(NSScreen *screen in NSScreen.screens){
        NSValue *frame=[NSValue valueWithRect:screen.frame];
        if([frames containsObject:frame])continue;
        [frames addObject:frame];
        [screens addObject:screen];
    }
    if(!screens.count)return;
    self.visit=chase?(ShoalVisit){arc4random(),CLOCK_FUSILIER,1}:
        nextVisit(arc4random(),(int)[self.prefs integerForKey:@"lastShoal"]);
    self.reminderMasks=textMasks([self clockReminder]);
    self.clockScreens=screens.objectEnumerator;
    self.clockHour=hour;self.clockMinute=minute;
    [self beginPlayback];
    if(self.clockPanel && !chase)[self.prefs setInteger:self.visit.species forKey:@"lastShoal"];
}
-(void)beginPlayback{
    [self nextClockScreen];
    if(!self.clockPanel)return;
    self.clockTimer=[NSTimer timerWithTimeInterval:1./30 target:self selector:@selector(clockFrame:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:self.clockTimer forMode:NSRunLoopCommonModes];
}
-(void)receivePreview:(NSNotification*)note{
    if(self.clockPanel || !self.panel.visible || self.paused || self.asleep)return;
    [self playPreview:[note.name isEqualToString:ChaseRequest]];
}
-(void)previewClock:(id)sender{[self playPreview:NO];}
-(void)playPreview:(BOOL)chase{
    if(self.remainingText)return;
    time_t now=time(NULL);
    struct tm *local=localtime(&now);
    if(local)[self startClock:local->tm_hour minute:local->tm_min chase:chase];
}
-(void)toggleClock:(id)sender{
    self.hourly=!self.hourly;_watch.pendingUntil=0;
    [self.prefs setBool:self.hourly forKey:@"hourlyShoal"];
    if(!self.hourly && !self.activeText)[self endClock];
}
-(void)checkClock:(time_t)now reset:(BOOL)reset{
    int hour;
    if(clockDue(&_watch,now,reset,self.hourly,self.clockPanel!=nil,&hour))
        [self startClock:hour minute:0 chase:NO];
}
-(void)schedule{
    [self.timer invalidate]; self.timer=nil;
    BOOL inactive=!self.panel.visible || self.paused || self.asleep;
    musicSuspend(inactive);[self refreshKelp];
    if(inactive){[self endClock];return;}
    [self checkClock:time(NULL) reset:YES];
    self.lastTime=CACurrentMediaTime();
    self.timer=[NSTimer timerWithTimeInterval:0.04 target:self selector:@selector(frame:) userInfo:nil repeats:YES];
    self.timer.tolerance=0.003;
    [NSRunLoop.mainRunLoop addTimer:self.timer forMode:NSRunLoopCommonModes];
}
-(void)frame:(NSTimer*)timer{
    [self checkClock:time(NULL) reset:NO];
    double now=CACurrentMediaTime();
    // A delayed tick should never skip whole swimming poses.
    double seconds=now-self.lastTime;
    self.lastTime=now;
    MusicStatus before=musicStatus();
    int retry=musicRetrySeconds();
    MusicMode previous=musicMode();
    if(musicMode()!=MUSIC_OFF)musicTick(seconds);
    if(before!=musicStatus() || previous!=musicMode())[self refreshKelp];
    else if(retry!=musicRetrySeconds())self.kelpStatus.stringValue=[self musicTitle];
    advanceOcean(1);[self saveCrab];
    self.scene.needsDisplay=YES;
}
-(void)show{
    [self.panel orderFrontRegardless];[self schedule];self.scene.needsDisplay=YES;
}
-(void)resume{
    if(self.paused){self.paused=NO;[self schedule];}
    if(!self.panel.visible)[self show];
}
-(void)give:(id)sender{[self resume];feed(0);}
-(void)setMusic:(MusicMode)next{
    if(next==MUSIC_LIVE){[self.welcome close];self.welcome=nil;}
    if(next!=MUSIC_OFF)[self resume];
    musicSwitch(next);[self refreshKelp];
    self.lastTime=CACurrentMediaTime();
    self.scene.needsDisplay=YES;
}
-(void)toggleMusic:(id)sender{[self setMusic:musicMode()==MUSIC_LIVE?MUSIC_OFF:MUSIC_LIVE];}
-(void)demoMusic:(id)sender{[self setMusic:musicMode()==MUSIC_DEMO?MUSIC_OFF:MUSIC_DEMO];}
-(void)retryMusic:(id)sender{[self setMusic:MUSIC_LIVE];}
-(void)styleMusic:(NSMenuItem*)item{
    musicSelectStyle((int)item.tag);
    [self.prefs setInteger:musicStyle() forKey:@"musicStyle"];
    if(musicMode()==MUSIC_OFF)[self setMusic:MUSIC_DEMO];
    [self refreshKelp];
    self.scene.needsDisplay=YES;
}
-(void)audioPrivacy:(id)sender{
    NSURL *url=[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"];
    [NSWorkspace.sharedWorkspace openURL:url];
}
-(NSString*)musicTitle{
    switch(musicStatus()){
        case INPUT_UNSUPPORTED:return @"实时模式需要 macOS 14.2 或更高版本";
        case INPUT_UNAVAILABLE:return [NSString stringWithFormat:@"系统声音未接通 · %d 秒后自动重连",musicRetrySeconds()];
        case INPUT_STARTING:return @"正在连接系统声音…";
        case MUSIC_DEMONSTRATING:return @"无声试跳 · 15 秒后回到鱼缸";
        case MUSIC_PAUSED:return @"音乐模式已暂停";
        case MUSIC_PLAYING:return @"正在跟随系统声音";
        default:return @"等待播放 · 无反应时请检查音频权限";
    }
}
-(NSMenu*)musicMenu{
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"音乐效果"];
    menu.autoenablesItems=NO;
    for(int j=0;j<MUSIC_STYLES;j++){
        int i=styleOrder[j];
        NSMenuItem *v=[menu addItemWithTitle:styleName(i) action:@selector(styleMusic:) keyEquivalent:@""];
        v.tag=i;v.target=self;v.state=(int)musicStyle()==i;
    }
    [menu addItem:NSMenuItem.separatorItem];
    if(musicMode()!=MUSIC_LIVE){
        NSMenuItem *test=[menu addItemWithTitle:musicMode()==MUSIC_DEMO?@"结束试跳":@"无声试跳 15 秒"
                                          action:@selector(demoMusic:) keyEquivalent:@""];
        test.target=self;
        if(musicMode()==MUSIC_OFF)
            [menu addItemWithTitle:@"选择效果也能试跳，不读取声音" action:NULL keyEquivalent:@""].enabled=NO;
    }else{
        [menu addItemWithTitle:@"重新连接系统声音" action:@selector(retryMusic:) keyEquivalent:@""].target=self;
    }
    if(@available(macOS 14.2,*)){
        [menu addItemWithTitle:@"系统音频权限…" action:@selector(audioPrivacy:) keyEquivalent:@""].target=self;
    }else [menu addItemWithTitle:@"实时模式需要 macOS 14.2+" action:NULL keyEquivalent:@""].enabled=NO;
    return menu;
}
-(void)fieldGuide:(NSMenuItem*)sender{
    NSURL *file=[NSBundle.mainBundle URLForResource:@"index" withExtension:@"html" subdirectory:@"guide"];
#ifdef TESTING
    if(!file)file=[NSURL fileURLWithPath:[NSFileManager.defaultManager.currentDirectoryPath stringByAppendingPathComponent:@"guide/index.html"]];
#endif
    if(!file){NSBeep();return;}
    if(!self.guideWindow){
        NSRect area=NSScreen.mainScreen.visibleFrame;
        NSRect box=NSMakeRect(0,0,MIN(1000,area.size.width-60),MIN(710,area.size.height-70));
        NSWindowStyleMask flags=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable;
        NSWindow *panel=[[NSWindow alloc] initWithContentRect:box styleMask:flags backing:NSBackingStoreBuffered defer:NO];
        panel.title=@"海窗 · 生物对照图鉴";
        panel.releasedWhenClosed=NO;
        panel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        panel.contentMinSize=NSMakeSize(620,450);
        [panel center];[panel setFrameAutosaveName:@"SeaWindowGuide"];
        WKWebViewConfiguration *config=[WKWebViewConfiguration new];
        config.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
        self.atlas=[[WKWebView alloc] initWithFrame:box configuration:config];
        self.atlas.navigationDelegate=self;
        panel.contentView=self.atlas;
        self.guideWindow=panel;
    }
    NSInteger key=sender.tag>=6?sender.tag:crabLook();
    NSURLComponents *parts=[NSURLComponents componentsWithURL:file resolvingAgainstBaseURL:NO];
    parts.fragment=@(key).stringValue;
    [self.atlas loadFileURL:parts.URL allowingReadAccessToURL:file.URLByDeletingLastPathComponent];
    [NSApp activateIgnoringOtherApps:YES];
    [self.guideWindow makeKeyAndOrderFront:nil];
}
-(void)webView:(WKWebView*)view decidePolicyForNavigationAction:(WKNavigationAction*)action decisionHandler:(void (^)(WKNavigationActionPolicy))decision{
    NSURL *url=action.request.URL;
    if(url.isFileURL){decision(WKNavigationActionPolicyAllow);return;}
    if(action.navigationType==WKNavigationTypeLinkActivated && [url.scheme isEqualToString:@"https"])
        [NSWorkspace.sharedWorkspace openURL:url];
    decision(WKNavigationActionPolicyCancel);
}
-(void)nap:(id)sender{[self resume];promptHabit();}
-(void)changeCrab:(NSMenuItem*)sender{
    if(sender.tag<0 || sender.tag>=CRAB_LOOKS)return;
    chooseCrab((int)sender.tag);
    [self.prefs setInteger:crabLook() forKey:@"crabLook"];
    self.scene.needsDisplay=YES;
}
-(void)summon:(id)sender{[self resume];call_horse();}
-(void)pause:(id)sender{self.paused=!self.paused;[self schedule];}
-(void)pin:(id)sender{self.pinned=!self.pinned;[self applyOptions];}
-(void)glass:(id)sender{self.clear=!self.clear;[self applyOptions];}
-(void)pass:(id)sender{self.through=!self.through;[self applyOptions];}
-(void)toggle:(id)sender{
    if(self.panel.visible){[self.panel orderOut:nil];[self schedule];}
    else [self show];
}
-(void)quit:(id)sender{[NSApp terminate:nil];}
-(void)menuNeedsUpdate:(NSMenu*)menu{[self populate:menu];}
-(NSMenu*)controls{
    NSMenu *m=[[NSMenu alloc] initWithTitle:@"海窗"];
    [self populate:m];return m;
}
-(void)populate:(NSMenu*)m{
    [m removeAllItems];m.autoenablesItems=NO;
    NSMenuItem *(^add)(NSString *,SEL,NSString *)=^NSMenuItem*(NSString *title,SEL action,NSString *symbol){
        NSMenuItem *entry=[m addItemWithTitle:title action:action keyEquivalent:@""];
        entry.target=self; entry.enabled=(action!=NULL);
        if(symbol)entry.image=[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil];
        return entry;
    };
    uint32_t g=growth();
    NSArray *moods=@[@"漫步中",@"装睡中",@"偷看小鱼",@"出钳了",@"抓到了",@"扑空了",@"躲避中",@"挥钳中",@"海马点头",
                       @"翻沙觅食",@"清理眼柄",@"试探珍珠贝",@"被贝壳吓了一跳",@"伸钳接星星",@"谁抢了我的星星",@"盯着猎物",@"玩泡泡",@"探头张望",
                       @"拾取红树落叶",@"小螯筛沙",@"挥动大螯",@"划水侧游",@"疾跑与停望",@"摆动海葵觅食",@"循迹找贝",@"举起海葵防御",@"退回沙洞"];
    NSString *state=self.paused||!self.panel.visible?@"休息中":moods[display_mood()];
    BOOL dancing=musicMode()!=MUSIC_OFF;
    add([NSString stringWithFormat:@"海窗  ·  %@",dancing?[self musicTitle]:state],NULL,nil);
    add([NSString stringWithFormat:@"小螃蟹吃了 %u 顿   ·   捕猎经验 %u/10",g&0xffffff,g>>24],NULL,nil);
    [m addItem:NSMenuItem.separatorItem];
    NSMenuItem *live=add(@"音乐模式",@selector(toggleMusic:),@"waveform");
    live.state=musicMode()==MUSIC_LIVE;
    live.toolTip=@"跟随电脑播放的所有声音。在本机分析，不使用麦克风，不保存音频。";
    if(@available(macOS 14.2,*)){}else live.enabled=NO;
    NSMenuItem *fx=add(@"音乐效果",NULL,@"slider.horizontal.3");
    fx.submenu=[self musicMenu];fx.enabled=YES;
    add(@"海草电平…",@selector(showKelp:),@"slider.vertical.3");
    if(musicMode()==MUSIC_DEMO)add(@"结束试跳",@selector(demoMusic:),@"stop");
    [m addItem:NSMenuItem.separatorItem];
    add(@"生物对照图鉴",@selector(fieldGuide:),@"book");
    NSMenuItem *guide=add(@"此刻的海窗",NULL,@"fish");
    NSMenu *visitors=[[NSMenu alloc] initWithTitle:guide.title];
    Sighting species[MAX_SIGHTINGS];
    int count=sightings(species);
    for(int i=0;i<count;i++){
        Sighting s=species[i];
        NSString *suffix=s.count>1?[NSString stringWithFormat:@" × %d",s.count]:@"";
        NSString *line=[NSString stringWithFormat:@"%@%@   ·   %@",[NSString stringWithUTF8String:s.name],suffix,[NSString stringWithUTF8String:s.behavior]];
        NSMenuItem *entry=[visitors addItemWithTitle:line action:@selector(fieldGuide:) keyEquivalent:@""];
        entry.target=self;entry.tag=s.guideID;
    }
    if(!count)[visitors addItemWithTitle:@"等待下一位访客" action:NULL keyEquivalent:@""];
    guide.submenu=visitors;guide.enabled=YES;
    NSMenuItem *crabs=add(@"螃蟹品种",NULL,@"pawprint");
    NSMenu *looks=[[NSMenu alloc] initWithTitle:crabs.title];
    crabs.enabled=YES;crabs.submenu=looks;
    NSString *const crabNames[CRAB_LOOKS]={
        [RED_CLAW]=@"红螯蟹",[FIDDLER]=@"招潮蟹",[SWIMMER]=@"蓝泳蟹",
        [GHOST]=@"幽灵蟹",[BOXER]=@"拳击蟹",[CLASSIC]=@"经典小螃蟹"
    };
    for(int k=0;k<CRAB_LOOKS;k++){
        if(k==CLASSIC)[looks addItem:NSMenuItem.separatorItem];
        NSArray *traits=@[@"拾落叶",@"小螯筛沙",@"划水追猎",@"沙滩疾跑",@"海葵防御",@"欧洲绿蟹 · 探贝"];
        NSString *label=[NSString stringWithFormat:@"%@   ·   %@",crabNames[k],traits[k]];
        NSMenuItem *choice=[looks addItemWithTitle:label action:@selector(changeCrab:) keyEquivalent:@""];
        choice.target=self;choice.tag=k;choice.image=crabThumbnail(k);
        choice.state=crabLook()==k?NSControlStateValueOn:NSControlStateValueOff;
    }
    add(@"投喂一颗星",@selector(give:),@"star");
    NSArray *actions=@[@"漂来一片落叶",@"挥动大螯",@"装睡伏击",@"沙地疾跑",@"摆动海葵",@"装睡伏击"];
    add(actions[crabLook()],@selector(nap:),@"sparkles");
    add(@"唤海马",@selector(summon:),@"water.waves");
    [m addItem:NSMenuItem.separatorItem];
    NSMenuItem *chime=add(@"鱼群报时",NULL,@"clock");
    NSMenu *clockMenu=[[NSMenu alloc] initWithTitle:chime.title];
    chime.enabled=YES;chime.submenu=clockMenu;
    NSMenuItem *autoClock=[clockMenu addItemWithTitle:@"整点自动报时" action:@selector(toggleClock:) keyEquivalent:@""];
    autoClock.target=self;autoClock.state=self.hourly;
    [clockMenu addItemWithTitle:@"立即预览" action:@selector(previewClock:) keyEquivalent:@""].target=self;
    [clockMenu addItemWithTitle:@"自定义提醒…" action:@selector(editReminder:) keyEquivalent:@""].target=self;
    if(self.visit.species){
        [clockMenu addItem:NSMenuItem.separatorItem];
        NSString *kind=self.visit.species==CLOCK_FUSILIER?@"黄尾乌尾鮗":
                       self.visit.species==CLOCK_CHROMIS?@"蓝绿雀鲷":@"飞鱼";
        NSMenuItem *fish=[clockMenu addItemWithTitle:[@"最近报时 · " stringByAppendingString:kind]
                                      action:@selector(fieldGuide:) keyEquivalent:@""];
        fish.target=self;fish.tag=self.visit.species;
        if(self.visit.trevally){
            NSMenuItem *guest=[clockMenu addItemWithTitle:@"过客 · 蓝鳍鲹" action:@selector(fieldGuide:) keyEquivalent:@""];
            guest.target=self;guest.tag=CLOCK_JACK;
        }
    }
    add(@"鱼群传信…",@selector(openLetters:),@"envelope");
    NSMenuItem *width=add(@"横向视野",NULL,@"arrow.left.and.right");
    NSMenu *ratios=[[NSMenu alloc] initWithTitle:@"横向视野"];
    width.enabled=YES;width.submenu=ratios;
    NSScreen *screen=self.panel.screen?:NSScreen.mainScreen;
    CGFloat available=NSWidth(screen.visibleFrame)-8,h=NSHeight(self.panel.frame);
    NSArray *names=@[@"正方形  1∶1",@"宽屏  2∶1",@"全景  3∶1",@"超宽  5∶1",@"铺满屏宽"];
    for(NSNumber *n in @[@1,@2,@3,@5,@0]){
        NSMenuItem *v=[ratios addItemWithTitle:names[ratios.numberOfItems] action:@selector(widen:) keyEquivalent:@""];
        v.tag=n.integerValue;v.target=self;
        v.state=NSWidth(self.panel.frame)==(v.tag?h*v.tag:available);
    }
    NSMenuItem *dimensions=add(@"浮窗高度",NULL,@"arrow.up.and.down");
    NSMenu *sizes=[[NSMenu alloc] initWithTitle:@"浮窗高度"];
    dimensions.enabled=YES;dimensions.submenu=sizes;
    for(NSNumber *n in @[@144,@180,@240,@320,@434,@560]){
        NSString *size=[NSString stringWithFormat:@"%@ 点%@",n,n.intValue==240?@"   默认":@""];
        NSMenuItem *v=[sizes addItemWithTitle:size action:@selector(resize:) keyEquivalent:@""];
        v.tag=n.integerValue;v.target=self;v.state=(v.tag==h);
    }
    if(NSScreen.screens.count>1)add(@"移到另一块屏幕",@selector(nextDisplay:),@"display.2");
    add(@"保持置顶",@selector(pin:),nil).state=self.pinned;
    add(@"透明背景",@selector(glass:),nil).state=self.clear;
    add(@"鼠标穿透",@selector(pass:),nil).state=self.through;
    add(@"移回右下角",@selector(corner:),@"arrow.down.right.square");
    [m addItem:NSMenuItem.separatorItem];
    if(self.panel.visible)add(dancing?(self.paused?@"继续律动":@"暂停律动"):(self.paused?@"继续游动":@"暂停游动"),@selector(pause:),self.paused?@"play":@"pause");
    add(self.panel.visible?@"隐藏海窗":@"显示海窗",@selector(toggle:),self.panel.visible?@"eye.slash":@"eye");
    [m addItem:NSMenuItem.separatorItem];
    add(@"退出海窗",@selector(quit:),@"power");
}
@end

#ifdef TESTING
#include "Tests.inc"
#else
int main(void){@autoreleasepool{
    NSString *request=previewRequest();
    if(request && NSBundle.mainBundle.bundleIdentifier.length){
        NSBundle *bundle=NSBundle.mainBundle;
        for(NSRunningApplication *other in [NSRunningApplication runningApplicationsWithBundleIdentifier:bundle.bundleIdentifier]){
            if(other.processIdentifier==NSProcessInfo.processInfo.processIdentifier ||
               ![other.bundleURL.path isEqualToString:bundle.bundlePath] || other.terminated)continue;
            [NSDistributedNotificationCenter.defaultCenter postNotificationName:request
                object:@(other.processIdentifier).stringValue userInfo:nil deliverImmediately:YES];
            return 0;
        }
    }
    NSApplication *app=NSApplication.sharedApplication;
    __attribute__((objc_precise_lifetime)) OceanApp *controller=[OceanApp new];
    app.delegate=controller;
    [app run];
    return 0;
}}
#endif
