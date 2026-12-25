#pragma once
#include <stdint.h>

// Top-down, premultiplied BGRA pixels for UpdateLayeredWindow.
void renderFrame(uint32_t *pixels,int width,int height,int glass,int through);
enum { PORTRAIT_W=66, PORTRAIT_H=35 };
void renderPortrait(uint32_t *pixels,int look);
void releaseMasks(void);
