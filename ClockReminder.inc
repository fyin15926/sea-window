// Only explicit edits open an input window. Automatic playback is nonactivating.
static NSString *normalizeReminder(NSString *text){
    LetterPages pages;
    unichar input[128],out[LETTER_MAX+1];
    if(text.length>128)return nil;
    [text getCharacters:input range:NSMakeRange(0,text.length)];
    if(!clockMessage(&pages,out,input,(int)text.length))return nil;
    NSUInteger n=0;while(out[n])n++;
    return [NSString stringWithCharacters:out length:n];
}
-(NSString*)clockReminder{
    return normalizeReminder([self.prefs stringForKey:@"clockReminder"]?:@"")?:normalizeReminder(@"");
}
-(void)resetReminder:(id)sender{
    self.reminderField.stringValue=normalizeReminder(@"");
    self.reminderNote.textColor=NSColor.secondaryLabelColor;
    self.reminderNote.stringValue=@"点击保存，恢复默认提醒。";
}
-(void)saveReminder:(NSControl*)button{
    NSString *text=normalizeReminder(self.reminderField.stringValue);
    if(!text){
        self.reminderNote.stringValue=@"最多 12 个汉字或 24 个英文字符，暂不支持表情。";
        self.reminderNote.textColor=NSColor.systemRedColor;
        return;
    }
    [self.prefs setObject:text forKey:@"clockReminder"];
    [self.reminderWindow close];
    if(button.tag==1)[self playPreview:NO];
}
-(void)editReminder:(id)sender{
    if(!self.reminderWindow){
        NSWindow *w=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,434,174)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        self.reminderWindow=w;w.title=@"海窗 · 整点提醒";w.releasedWhenClosed=NO;
        w.restorable=NO;w.level=NSFloatingWindowLevel;
        NSTextField *heading=[NSTextField labelWithString:@"鱼群拼出时间后，再拼这句话"];
        heading.font=[NSFont boldSystemFontOfSize:14];heading.frame=NSMakeRect(18,132,395,23);
        [w.contentView addSubview:heading];
        self.reminderField=[[NSTextField alloc] initWithFrame:NSMakeRect(20,93,394,28)];
        [self.reminderField setAccessibilityLabel:@"提醒文字"];
        self.reminderField.font=[NSFont systemFontOfSize:16];
        self.reminderField.usesSingleLineMode=YES;
        self.reminderField.target=self;self.reminderField.action=@selector(saveReminder:);
        self.reminderField.placeholderString=normalizeReminder(@"");
        [w.contentView addSubview:self.reminderField];
        self.reminderNote=[NSTextField labelWithString:@""];
        self.reminderNote.frame=NSMakeRect(18,61,404,22);
        [w.contentView addSubview:self.reminderNote];
        NSButton *reset=[NSButton buttonWithTitle:@"恢复默认" target:self action:@selector(resetReminder:)];
        NSButton *cancel=[NSButton buttonWithTitle:@"取消" target:w action:@selector(performClose:)];
        NSButton *preview=[NSButton buttonWithTitle:@"保存并预览" target:self action:@selector(saveReminder:)];
        NSButton *save=[NSButton buttonWithTitle:@"保存" target:self action:@selector(saveReminder:)];
        reset.frame=NSMakeRect(13,15,99,32);cancel.frame=NSMakeRect(162,15,70,32);
        preview.frame=NSMakeRect(232,15,111,32);save.frame=NSMakeRect(343,15,77,32);
        preview.tag=1;save.keyEquivalent=@"\r";cancel.keyEquivalent=@"\033";
        for(NSButton *b in @[reset,cancel,preview,save])[w.contentView addSubview:b];
        [w center];
    }
    if(!self.reminderWindow.visible){
        self.reminderField.stringValue=[self clockReminder];
        self.reminderNote.textColor=NSColor.secondaryLabelColor;
        self.reminderNote.stringValue=@"最多 12 个汉字或 24 个英文字符。长句分段显示，仅保存在本机。";
    }
    [NSApp activateIgnoringOtherApps:YES];
    [self.reminderWindow makeKeyAndOrderFront:nil];
    [self.reminderWindow makeFirstResponder:self.reminderField];
}
