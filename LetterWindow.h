#import <Cocoa/Cocoa.h>
@interface LetterWindow : NSWindowController <NSWindowDelegate>
@property(nonatomic,copy) BOOL (^play)(NSString *);
@property(nonatomic,copy) void (^cancel)(void);
-(void)disconnect;
@end
