#pragma once
#include <stdint.h>
#include <stddef.h>

#define SCREEN_W 240
#define SCREEN_H 320
// Physical framebuffer stride and horizontal offset (centers 240px logical screen in 256px DS screen)
#define FB_STRIDE 256
#define FB_XOFF 8
// Extended canvas height: 360 rows * 16/15 = 384 DS pixels across both screens (uniform scale, no gaps).
#define FB_HEIGHT 360

// MIDP-style anchor constants
enum {
    G_HCENTER = 1,
    G_VCENTER = 2,
    G_LEFT = 4,
    G_RIGHT = 8,
    G_TOP = 16,
    G_BOTTOM = 32,
    G_BASELINE = 64
};

// Sprite transform constants
enum {
    TRANS_NONE = 0,
    TRANS_MIRROR_ROT90 = 1,
    TRANS_MIRROR = 2,
    TRANS_MIRROR_ROT180 = 3,
    TRANS_MIRROR_ROT270 = 4,
    TRANS_ROT90 = 5,
    TRANS_ROT180 = 6,
    TRANS_ROT270 = 7
};

struct Image {
    int width;
    int height;
    const uint16_t *pixels; // bits 0-14: BGR555 (DS format), bit 15: non-transparent
    const uint8_t *alpha;   // optional per-pixel alpha
    const uint32_t *blendRG; // optional precomputed packed R/G alpha-bias per pixel
    const uint16_t *blendB;  // optional precomputed B alpha-bias per pixel
    const uint16_t *opaqueRuns;   // color-key images: packed [start,end) opaque runs per row
    const uint32_t *opaqueRunOff; // color-key images: per-row start index into opaqueRuns
    const uint16_t *pixelsFlip;   // color-key images: copy shifted by one pixel for aligned 4-byte reads
    uint8_t colorMode;      // 0 = normal, 1 = stolen-color transform
    uint8_t allOpaque;      // 1 = no alpha buffer and every pixel has bit 15 set
};

struct OffscreenTarget {
    uint32_t *argb;
    int width;
    int height;
};

class Graphics {
public:
    int clipX, clipY, clipW, clipH;
    uint32_t color;   // 0xAARRGGBB
    int fontId;       // -1 italic, -2 bold, -3 plain
    int fontScale;    // bitmap font output scale (1 = normal)
    OffscreenTarget *offscreen;
    int devW, devH;

    Graphics();
    void resetMain();
    void resetOffscreen(OffscreenTarget *t);

    void setColor(uint32_t argb);
    void setColorRGB(int r, int g, int b);
    int getClipX() const { return clipX; }
    int getClipY() const { return clipY; }
    int getClipWidth() const { return clipW; }
    int getClipHeight() const { return clipH; }
    void setClip(int x, int y, int w, int h);
    void clipRect(int x, int y, int w, int h);

    void fillRect(int x, int y, int w, int h);
    void fillBandCpu(int y, int h);
    void drawRect(int x, int y, int w, int h);
    void drawLine(int x1, int y1, int x2, int y2);
    void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3);
    // Polygon fill with ARGB (alpha blended like Nokia DirectGraphics.fillPolygon)
    void fillPolygonARGB(const int *xs, const int *ys, int n, uint32_t argb);
    void fillArc(int x, int y, int w, int h, int startAngle, int arcAngle);
    void fillEllipseQuadrants(int cx, int cy, int yOff, int wTR, int wTL, int wBL, int wBR,
                              int hTop, int hBot, uint32_t argb);
    void drawRGB(const uint32_t *rgb, int offset, int scanlength, int x, int y, int width, int height, bool processAlpha);
    void getRGBFromOffscreen(uint32_t *dst);
    void drawRegion(const Image *image, int sx, int sy, int sw, int sh, int transform, int x, int y, int anchor);
    void drawRegionScaled(const Image *image, int sx, int sy, int sw, int sh, int x, int y, int dw, int dh);
    void drawImage(const Image *image, int x, int y, int anchor);
    void drawSubstring(const char *str, int offset, int length, int x, int y, int anchor);
    void drawString(const char *str, int x, int y, int anchor);
    void drawTitleString(const char *str, int length, int x, int y, uint32_t color, uint32_t shadowColor);

    void setFont(int id) { fontId = id; }
    void setFontScale(int scale) { fontScale = scale; }
    int getFontScale() const { return fontScale; }
};

// Main logical 240x320 framebuffer, DS RGB555 format with bit15 (opaque) set.
// Stored with 256-pixel stride and 8-pixel X offset so it can be DMA'd to DS screens.
extern uint16_t *gFramebuffer;
extern uint16_t gColorLut[32768]; // RGB555 -> stolen-color RGB555
extern const Image *gImages;      // 46 static images (loaded from images.bin)

void gfxInitFramebuffer();
void gfxSwapFramebuffer();
void gfxInvalidateFramebufferCache();
void gfxInitColorLut();
bool gfxLoadImages(const char *path);
void gfxFreeImages();

// Font helpers
int gfxFontHeight(int fontId);
int gfxTextWidth(int fontId, const char *s, int off, int len);
int gfxTitleFontHeight();
int gfxTitleTextWidth(const char *s, int off, int len);

inline uint16_t rgb555ToDS(uint16_t c) { return c & 0x7FFF; }
