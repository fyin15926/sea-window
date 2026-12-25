#pragma once
#include "ShoalClock.h"
#ifdef __APPLE__
#import <Cocoa/Cocoa.h>
static NSData *letterMask(NSString *text){
    if(!text.length)return nil;
    NSMutableData *data=[NSMutableData dataWithLength:LETTER_W*LETTER_H];
    CGColorSpaceRef space=CGColorSpaceCreateDeviceGray();
    CGContextRef c=CGBitmapContextCreate(data.mutableBytes,LETTER_W,LETTER_H,8,LETTER_W,space,(CGBitmapInfo)kCGImageAlphaNone);
    CGColorSpaceRelease(space);
    if(!c)return nil;
    NSFont *font=[NSFont fontWithName:@"PingFangSC-Medium" size:220]?:[NSFont boldSystemFontOfSize:220];
    NSDictionary *attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:NSColor.whiteColor};
    NSSize size=[text sizeWithAttributes:attrs];
    CGFloat k=MIN(1,MIN((LETTER_W-20)/MAX(1,size.width),(LETTER_H-6)/MAX(1,size.height)));
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:c flipped:NO];
    CGContextTranslateCTM(c,LETTER_W/2,LETTER_H/2);
    CGContextScaleCTM(c,k,k);
    [text drawAtPoint:NSMakePoint(-size.width/2,-size.height/2) withAttributes:attrs];
    [NSGraphicsContext restoreGraphicsState];
    CGContextRelease(c);
    return data;
}
#endif
#ifdef _WIN32
// Use local glyphs at full resolution, then hand the same grayscale mask
// to the shared shoal simulator. The window never displays the text bitmap.
static unsigned char *letterMask(const WCHAR *text){
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc)return NULL;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=LETTER_W,
        .biHeight=-LETTER_H,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    uint32_t *bits=NULL;
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&bits,NULL,0);
    unsigned char *mask=NULL;
    if(bmp && bits){
        HGDIOBJ prev=SelectObject(dc,bmp);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        for(int size=224;size>=72;size-=8){
            HFONT f=CreateFontW(-size,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
               OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei");
            if(!f)break;
            HGDIOBJ old=SelectObject(dc,f);
            SIZE dim;
            if(GetTextExtentPoint32W(dc,text,(int)wcslen(text),&dim) && dim.cx<=LETTER_W-12 && dim.cy<=LETTER_H){
                RECT box={0,0,LETTER_W,LETTER_H};
                memset(bits,0,LETTER_W*LETTER_H*4);
                DrawTextW(dc,text,-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
                GdiFlush();mask=malloc(LETTER_W*LETTER_H);
                if(mask)for(int i=0;i<LETTER_W*LETTER_H;i++)mask[i]=(unsigned char)bits[i];
            }
            SelectObject(dc,old);DeleteObject(f);
            if(mask)break;
        }
        SelectObject(dc,prev);
    }
    if(bmp)DeleteObject(bmp);
    DeleteDC(dc);
    return mask;
}
#endif
