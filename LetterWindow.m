#import "LetterWindow.h"
#import "ShoalClock.h"

@interface LetterWindow ()
@property(nonatomic,strong) NSTask *task;
@property(nonatomic,strong) NSFileHandle *commands;
@property(nonatomic,strong) NSTextField *code,*text,*note,*match;
@property(nonatomic,strong) NSButton *invite,*join,*shareCode,*approve,*stop,*send;
@property(nonatomic) BOOL paired;
@end

@implementation LetterWindow
-(NSTextField *)label:(NSString *)s y:(int)y size:(int)size{
    NSTextField *t=[NSTextField labelWithString:s];
    t.frame=NSMakeRect(24,y,500,size+9);
    t.font=[NSFont systemFontOfSize:size weight:size>=15?NSFontWeightSemibold:NSFontWeightRegular];
    if(size<13)t.textColor=NSColor.secondaryLabelColor;
    [self.window.contentView addSubview:t];return t;
}
-(NSButton *)button:(NSString *)s x:(int)x y:(int)y w:(int)w action:(SEL)a{
    NSButton *b=[NSButton buttonWithTitle:s target:self action:a];
    b.frame=NSMakeRect(x,y,w,32);[self.window.contentView addSubview:b];return b;
}
-(NSTextField *)field:(NSString *)hint y:(int)y w:(int)w{
    NSTextField *t=[NSTextField textFieldWithString:@""];
    t.frame=NSMakeRect(24,y,w,27);t.font=[NSFont systemFontOfSize:15];t.placeholderString=hint;
    t.cell.usesSingleLineMode=YES;[self.window.contentView addSubview:t];return t;
}
-(instancetype)init{
    NSWindow *w=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,548,415)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    if(!(self=[super initWithWindow:w]))return nil;
    w.title=@"海窗 · 鱼群传信";w.releasedWhenClosed=NO;w.delegate=self;[w center];
    [self label:@"和一位朋友配对" y:365 size:19];
    [self label:@"生成配对码私发给朋友，或粘贴朋友给你的码。配对码 10 分钟有效。" y:340 size:13];
    self.code=[self field:@"粘贴对方的配对码" y:299 w:391];
    self.code.font=[NSFont monospacedSystemFontOfSize:14 weight:NSFontWeightMedium];
    self.join=[self button:@"请求配对" x:422 y:296 w:106 action:@selector(joinNow)];
    self.invite=[self button:@"生成配对码" x:18 y:254 w:121 action:@selector(host)];
    self.shareCode=[self button:@"复制" x:139 y:254 w:76 action:@selector(copyCode)];
    self.approve=[self button:@"核对一致，配对" x:286 y:254 w:145 action:@selector(approveNow)];
    self.stop=[self button:@"断开" x:432 y:254 w:96 action:@selector(disconnect)];
    self.match=[self label:@"" y:219 size:16];self.match.textColor=NSColor.systemTealColor;
    self.note=[self label:@"" y:192 size:13];
    NSBox *bar=[NSBox new];bar.boxType=NSBoxSeparator;bar.frame=NSMakeRect(24,180,500,1);[w.contentView addSubview:bar];
    [self label:@"让鱼群捎句话" y:140 size:17];
    self.text=[self field:@"最多 12 个汉字或 24 个英文字符" y:100 w:310];
    [self button:@"本机预览" x:340 y:97 w:101 action:@selector(preview)];
    self.send=[self button:@"发送" x:445 y:97 w:83 action:@selector(sendNow)];
    [self label:@"双方在线时，来信会自动在主屏播放。最小化可继续接收，关闭窗口即断开。" y:61 size:12];
    [self label:@"配对与传信使用 ntfy.sh 中转密文。服务可见 IP、时间和随机频道名。" y:37 size:12];
    [self label:@"只和信任的人分享配对码。文字不会写入海窗存档。" y:15 size:12];
    [self reset:@"尚未联网，可直接在本机预览。"];
    return self;
}
-(void)reset:(NSString *)message{
    self.paired=NO;
    self.approve.enabled=self.send.enabled=self.shareCode.enabled=self.stop.enabled=NO;
    self.invite.enabled=self.join.enabled=self.code.editable=YES;
    self.code.stringValue=@"";self.match.stringValue=@"未配对";self.note.stringValue=message;
}
-(void)disconnect{
    NSTask *task=self.task;
    self.task=nil;
    [self.commands closeFile];self.commands=nil;
    if(task){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,3*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            if(task.running)[task terminate];
        });
    }
    if(self.cancel)self.cancel();
    [self reset:@"已断开，配对码失效。"];
}
-(void)windowWillClose:(NSNotification *)n{[self disconnect];self.text.stringValue=@"";}
-(void)command:(NSString *)line{
    if(!self.task)return;
    NSData *b=[[line stringByAppendingString:@"\n"] dataUsingEncoding:NSUTF8StringEncoding];
    if(![self.commands writeData:b error:nil])[self disconnect];
}
-(void)event:(NSString *)line{
    NSRange sep=[line rangeOfString:@"\t"];if(sep.location==NSNotFound)return;
    NSString *name=[line substringToIndex:sep.location],*value=[line substringFromIndex:sep.location+1];
    if([name isEqual:@"letter"]){
        BOOL ok=self.paired && self.play && self.play(value);
        [self command:ok?@"shown":@"busy"];
        self.note.stringValue=ok?@"正在播放朋友的来信":@"海窗正忙，本次来信未播放";
    }else if([name isEqual:@"code"]){
        self.code.stringValue=value;self.shareCode.enabled=YES;
        self.match.stringValue=@"等待朋友加入";self.note.stringValue=@"点击「复制」，把这个码私发给朋友。";
    }else if([name isEqual:@"verify"]||[name isEqual:@"compare"]){
        self.shareCode.enabled=NO;self.code.stringValue=@"";
        self.approve.enabled=[name isEqual:@"verify"];
        self.match.stringValue=[@"核对数字    " stringByAppendingString:value];
        self.note.stringValue=self.approve.enabled?@"通过其他渠道核对朋友看到的 6 位数字。不同请断开。":@"把这 6 位数字告诉朋友，等对方确认。不同请断开。";
    }else if([name isEqual:@"ready"]){
        self.send.enabled=self.paired=YES;self.approve.enabled=NO;
        self.match.stringValue=@"已配对";self.note.stringValue=value;
    }else if([name isEqual:@"end"]){
        [self disconnect];self.note.stringValue=value;
    }else if([name isEqual:@"status"])self.note.stringValue=value;
}
-(void)start:(NSString *)cmd{
    if(self.task)return;
    NSURL *url=[NSBundle.mainBundle URLForAuxiliaryExecutable:@"SeaLink"];
    if(!url){self.note.stringValue=@"缺少传信组件，请使用完整的海窗应用。";return;}
    NSTask *task=[NSTask new];task.executableURL=url;
    NSPipe *input=[NSPipe pipe],*output=[NSPipe pipe];
    task.standardInput=input;task.standardOutput=output;
    if(![task launchAndReturnError:nil]){self.note.stringValue=@"传信组件未启动";return;}
    self.task=task;self.commands=input.fileHandleForWriting;
    self.stop.enabled=YES;self.invite.enabled=self.join.enabled=self.code.editable=NO;
    self.match.stringValue=@"正在连接";self.note.stringValue=@"";
    NSFileHandle *read=output.fileHandleForReading;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY,0),^{
        FILE *f=fdopen(dup(read.fileDescriptor),"r");
        if(f){
            char line[1024];
            while(fgets(line,sizeof line,f)){
                line[strcspn(line,"\r\n")]=0;
                NSString *s=[NSString stringWithUTF8String:line];
                dispatch_async(dispatch_get_main_queue(),^{if(self.task==task && s)[self event:s];});
            }
            fclose(f);
        }
        dispatch_async(dispatch_get_main_queue(),^{if(self.task==task)[self disconnect];});
    });
    [self command:cmd];
}
-(void)host{self.code.stringValue=@"";[self start:@"new"];}
-(void)joinNow{
    NSString *code=[self.code.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if(code.length>48||!code.length||[code rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound){
        self.note.stringValue=@"请粘贴有效的配对码";return;
    }
    [self start:[@"join\t" stringByAppendingString:code]];
}
-(void)copyCode{
    [NSPasteboard.generalPasteboard clearContents];
    [NSPasteboard.generalPasteboard setString:self.code.stringValue forType:NSPasteboardTypeString];
    self.note.stringValue=@"已复制，请私发给要配对的朋友。";
}
-(void)approveNow{self.approve.enabled=NO;[self command:@"approve"];}
-(NSString *)validated{
    NSString *s=[self.text.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    LetterPages pages;
    unichar text[LETTER_MAX];
    if(s.length<=LETTER_MAX)[s getCharacters:text range:NSMakeRange(0,s.length)];
    if(s.length>LETTER_MAX||!splitLetter(&pages,text,(int)s.length)){
        self.note.stringValue=@"最多 12 个汉字或 24 个英文字符，暂不支持表情。";return nil;
    }
    return s;
}
-(void)preview{
    NSString *s=[self validated];if(!s)return;
    BOOL ok=self.play && self.play(s);
    self.note.stringValue=ok?@"正在本机预览，未发送":@"请先显示并恢复海窗，等待当前动画结束。";
}
-(void)sendNow{
    NSString *s=[self validated];
    if(s && self.paired)[self command:[@"send\t" stringByAppendingString:s]];
}
@end
