// OceanApp owns this inspector. Sliders and the ocean both run on the main thread.
-(void)refreshKelp{
    if(!self.kelpPanel)return;
    for(int i=0;i<4;i++){
        int v=fieldValue(self.kelp,i);
        self.kelpSliders[i].integerValue=v;
        self.kelpLabels[i].stringValue=[NSString stringWithFormat:@"%d%%",v];
    }
    [self.kelpStyles selectItemWithTag:musicStyle()];
    self.kelpLive.title=musicMode()==MUSIC_LIVE?@"停止跟歌":@"开始跟歌";
    self.kelpDemo.title=musicMode()==MUSIC_DEMO?@"结束试跳":@"无声试跳";
    self.kelpDemo.enabled=musicMode()!=MUSIC_LIVE;
    self.kelpStatus.stringValue=musicMode()==MUSIC_OFF?@"无声试跳 15 秒，或开始跟随电脑播放的声音。":[self musicTitle];
}
-(void)editKelp:(NSControl*)sender{
    NSInteger tag=sender.tag;
    if(tag<0)self.kelp=kelpDefaults();
    else{
        int row=tag%4;
        int value=tag<4?sender.intValue:fieldValue(self.kelp,row)+(tag<8?-1:1);
        self.kelp=kelpEdit(self.kelp,row,value);
    }
    sceneSetKelp(self.kelp);
    [self.prefs setInteger:self.kelp forKey:@"kelpRange"];
    [self refreshKelp];
    self.scene.needsDisplay=YES;
}
-(void)pickKelpStyle:(NSPopUpButton*)button{[self styleMusic:button.selectedItem];}
-(void)makeKelpPanel{
    NSPanel *p=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,420,316)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    self.kelpPanel=p;
    p.title=@"海窗 · 海草电平";p.releasedWhenClosed=NO;p.hidesOnDeactivate=NO;
    p.floatingPanel=YES;p.level=NSFloatingWindowLevel;p.restorable=NO;
    NSView *view=p.contentView;
    NSTextField *(^label)(NSString*,CGFloat,CGFloat,CGFloat)=^NSTextField*(NSString *s,CGFloat x,CGFloat y,CGFloat w){
        NSTextField *v=[NSTextField labelWithString:s];v.frame=NSMakeRect(x,y,w,21);
        [view addSubview:v];return v;
    };
    NSButton *(^button)(NSString*,SEL,CGFloat,CGFloat,CGFloat)=^NSButton*(NSString *s,SEL action,CGFloat x,CGFloat y,CGFloat w){
        NSButton *v=[NSButton buttonWithTitle:s target:self action:action];
        v.frame=NSMakeRect(x,y,w,30);[view addSubview:v];return v;
    };
    label(@"音乐效果",20,270,75).font=[NSFont boldSystemFontOfSize:13];
    self.kelpStyles=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(98,268,305,28) pullsDown:NO];
    for(int i=0;i<MUSIC_STYLES;i++){
        int style=styleOrder[i];
        [self.kelpStyles addItemWithTitle:styleName(style)];self.kelpStyles.lastItem.tag=style;
    }
    self.kelpStyles.target=self;self.kelpStyles.action=@selector(pickKelpStyle:);
    [view addSubview:self.kelpStyles];
    NSArray *names=@[@"最低高度",@"最高高度",@"灵敏度",@"亮度"];
    NSMutableArray *sliders=[NSMutableArray array],*values=[NSMutableArray array];
    for(int i=0;i<4;i++){
        CGFloat y=226-i*40;
        label(names[i],20,y,72);
        NSSlider *s=[NSSlider sliderWithValue:fieldValue(self.kelp,i) minValue:fieldMin(i)
            maxValue:fieldMax(i) target:self action:@selector(editKelp:)];
        s.frame=NSMakeRect(122,y,182,22);s.continuous=YES;s.tag=i;
        [s setAccessibilityLabel:names[i]];
        [view addSubview:s];[sliders addObject:s];
        NSTextField *v=label(@"",346,y,52);v.alignment=NSTextAlignmentRight;
        v.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];[values addObject:v];
        for(int j=0;j<2;j++){
            NSButton *b=button(j?@"+":@"−",@selector(editKelp:),88+j*220,y-4,32);
            b.tag=4+i+j*4;[b setAccessibilityLabel:[names[i] stringByAppendingString:j?@"增加 1%":@"减少 1%"]];
        }
    }
    self.kelpSliders=sliders;self.kelpLabels=values;
    self.kelpStatus=label(@"",20,64,386);self.kelpStatus.textColor=NSColor.secondaryLabelColor;
    button(@"恢复默认",@selector(editKelp:),14,18,96).tag=-1;
    if(@available(macOS 14.2,*))
        button(@"音频权限…",@selector(audioPrivacy:),108,18,91);
    self.kelpDemo=button(@"无声试跳",@selector(demoMusic:),197,18,104);
    self.kelpLive=button(@"开始跟歌",@selector(toggleMusic:),302,18,104);
    [self refreshKelp];
}
-(void)showKelp:(id)sender{
    if(!self.kelpPanel)[self makeKelpPanel];
    [self refreshKelp];
    if(!self.kelpPanel.visible){
        NSRect a=self.panel.frame,f=self.kelpPanel.frame;
        NSRect area=(self.panel.screen?:NSScreen.mainScreen).visibleFrame;
        f.origin.x=MAX(NSMinX(area),MIN(NSMaxX(area)-NSWidth(f),NSMidX(a)-NSWidth(f)/2));
        CGFloat y=NSMaxY(a)+12;
        if(y+NSHeight(f)>NSMaxY(area))y=NSMinY(a)-NSHeight(f)-12;
        f.origin.y=MAX(NSMinY(area),MIN(NSMaxY(area)-NSHeight(f),y));
        [self.kelpPanel setFrameOrigin:f.origin];
    }
    [self.kelpPanel orderFrontRegardless];
}
