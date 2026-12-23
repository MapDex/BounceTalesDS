#include <nds.h>
#include "gfx.h"
#include "ui_font.h"
#include "title_font.h"
#include "ellipse_table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

uint16_t gFramebufferA[FB_HEIGHT * FB_STRIDE] __attribute__((aligned(32)));
uint16_t gFramebufferB[FB_HEIGHT * FB_STRIDE] __attribute__((aligned(32)));
uint16_t *gFramebuffer = gFramebufferA;
void gfxSwapFramebuffer() {
    gFramebuffer = (gFramebuffer == gFramebufferA) ? gFramebufferB : gFramebufferA;
}
void gfxInvalidateFramebufferCache() {
    DC_InvalidateRange(gFramebuffer, FB_HEIGHT * FB_STRIDE * 2);
}
uint16_t gColorLut[32768];
const Image *gImages = nullptr;
static Image *sImages = nullptr;
static uint8_t *sImageBuffer = nullptr;
static uint32_t sImageCount = 0;

#define FB_ROW(y) (gFramebuffer + (size_t)(y) * FB_STRIDE + FB_XOFF)

static inline uint16_t rgb888to555(int r, int g, int b) {
    return (uint16_t)((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10));
}

static inline uint32_t colorToARGBOpaque(uint32_t c) {
    return 0xFF000000u | (c & 0x00FFFFFFu);
}

static __attribute__((always_inline)) inline void fillSpanCore(uint16_t *dst, int n, uint16_t c) {
    if (n <= 0) return;
    if (((uintptr_t)dst) & 2) {
        *dst++ = c;
        if (--n == 0) return;
    }
    uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
    uint32_t *d32 = (uint32_t *)dst;
    int pairs = n >> 1;
    while (pairs >= 16) {
        d32[0] = c2; d32[1] = c2; d32[2] = c2; d32[3] = c2;
        d32[4] = c2; d32[5] = c2; d32[6] = c2; d32[7] = c2;
        d32[8] = c2; d32[9] = c2; d32[10] = c2; d32[11] = c2;
        d32[12] = c2; d32[13] = c2; d32[14] = c2; d32[15] = c2;
        d32 += 16; pairs -= 16;
    }
    if (pairs & 8) {
        d32[0] = c2; d32[1] = c2; d32[2] = c2; d32[3] = c2;
        d32[4] = c2; d32[5] = c2; d32[6] = c2; d32[7] = c2;
        d32 += 8;
    }
    if (pairs & 4) {
        d32[0] = c2; d32[1] = c2; d32[2] = c2; d32[3] = c2;
        d32 += 4;
    }
    if (pairs & 2) { d32[0] = c2; d32[1] = c2; d32 += 2; }
    if (pairs & 1) *d32++ = c2;
    if (n & 1) ((uint16_t *)d32)[0] = c;
}
static __attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) void fillSpanMain(uint16_t *dst, int n, uint16_t c) {
    fillSpanCore(dst, n, c);
}

static inline void fillSpanARGB(uint32_t *dst, int n, uint32_t c) {
    while (n-- > 0) *dst++ = c;
}

static inline uint16_t blendARGBTo555(uint16_t dstFull, int sr, int sg, int sb, int a) {
    if (a >= 255) return (uint16_t)(sr | (sg << 5) | (sb << 10) | 0x8000);
    if (a <= 0) return dstFull;
    uint16_t d = dstFull & 0x7FFF;
    int dr = d & 31, dg = (d >> 5) & 31, db = (d >> 10) & 31;
    // dst*(256-a) + src*a = dst*256 + (src-dst)*a, so the rounded shift reduces
    // exactly to dst + (((src-dst)*a + 128) >> 8) with only one multiply per channel.
    int r = dr + (((sr - dr) * a + 128) >> 8);
    int g = dg + (((sg - dg) * a + 128) >> 8);
    int b = db + (((sb - db) * a + 128) >> 8);
    return (uint16_t)(r | (g << 5) | (b << 10) | 0x8000);
}

static inline uint16_t blend555InPlace(uint16_t dstFull, int sr, int sg, int sb, int a) {
    return blendARGBTo555(dstFull, sr, sg, sb, a);
}

void gfxInitFramebuffer() {
    for (int i = 0; i < FB_HEIGHT * FB_STRIDE; i++) {
        gFramebufferA[i] = 0x8000;
        gFramebufferB[i] = 0x8000;
    }
    gFramebuffer = gFramebufferA;
}

void gfxInitColorLut() {
    for (int c = 0; c < 32768; c++) {
        int r5 = c & 31, g5 = (c >> 5) & 31, b5 = (c >> 10) & 31;
        int r = (r5 << 3) | (r5 >> 2);
        int g = (g5 << 3) | (g5 >> 2);
        int b = (b5 << 3) | (b5 >> 2);
        int nr = (g + b) >> 1;
        int ng = (b + r) >> 1;
        int nb = (r + g) >> 1;
        gColorLut[c] = rgb888to555(nr, ng, nb);
    }
}

bool gfxLoadImages(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    sImageBuffer = (uint8_t *)malloc((size_t)len);
    if (!sImageBuffer) { fclose(f); return false; }
    if (fread(sImageBuffer, 1, (size_t)len, f) != (size_t)len) {
        fclose(f); free(sImageBuffer); sImageBuffer = nullptr; return false;
    }
    fclose(f);
    uint32_t count = *(const uint32_t *)sImageBuffer;
    if (count > 64) return false;
    sImages = (Image *)calloc(count, sizeof(Image));
    const uint8_t *dataBase = sImageBuffer + 4 + count * 16;
    const uint8_t *p = sImageBuffer + 4;
    for (uint32_t i = 0; i < count; i++) {
        uint16_t w = *(const uint16_t *)(p + 0);
        uint16_t h = *(const uint16_t *)(p + 2);
        uint8_t flags = p[4];
        uint32_t off = *(const uint32_t *)(p + 8);
        uint32_t aoff = *(const uint32_t *)(p + 12);
        p += 16;
        sImages[i].width = w;
        sImages[i].height = h;
        sImages[i].pixels = (const uint16_t *)(dataBase + off);
        sImages[i].alpha = (flags & 1) ? (const uint8_t *)(dataBase + aoff) : nullptr;
        sImages[i].blendRG = nullptr;
        sImages[i].blendB = nullptr;
        sImages[i].opaqueRuns = nullptr;
        sImages[i].opaqueRunOff = nullptr;
        sImages[i].pixelsFlip = nullptr;
        sImages[i].colorMode = 0;
        if (sImages[i].alpha != nullptr && (size_t)w * (size_t)h <= 4096) {
            size_t n = (size_t)w * (size_t)h;
            uint32_t *brg = (uint32_t *)malloc(n * sizeof(uint32_t));
            uint16_t *bb = (uint16_t *)malloc(n * sizeof(uint16_t));
            if (brg && bb) {
                const uint16_t *px = sImages[i].pixels;
                for (size_t k = 0; k < n; k++) {
                    uint16_t c = px[k];
                    uint32_t a = sImages[i].alpha[k];
                    uint32_t r = (c & 31u) * a + 128u;
                    uint32_t g = ((c >> 5) & 31u) * a + 128u;
                    uint32_t b = ((c >> 10) & 31u) * a + 128u;
                    brg[k] = r | (g << 16);
                    bb[k] = (uint16_t)b;
                }
                sImages[i].blendRG = brg;
                sImages[i].blendB = bb;
            } else {
                free(brg); free(bb);
            }
        }
        uint8_t opaque = (sImages[i].alpha == nullptr) ? 1 : 0;
        if (opaque) {
            const uint16_t *px = sImages[i].pixels;
            int n = (int)w * (int)h;
            for (int k = 0; k < n; k++) {
                if (!(px[k] & 0x8000)) { opaque = 0; break; }
            }
        }
        sImages[i].allOpaque = opaque;
        bool hotKeyImage = (i == 27 || i == 28 || i == 29 || i == 30 || i == 32 || i == 33 || i == 40 || i == 42 || i == 45);
        if (hotKeyImage && !opaque && sImages[i].alpha == nullptr && h > 0) {
            const uint16_t *px = sImages[i].pixels;
            uint32_t totalRuns = 0;
            for (int y = 0; y < h; y++) {
                const uint16_t *prow = px + (size_t)y * (size_t)w;
                bool inRun = false;
                for (int x = 0; x < w; x++) {
                    bool op = (prow[x] & 0x8000u) != 0;
                    if (op && !inRun) { inRun = true; totalRuns++; }
                    else if (!op && inRun) inRun = false;
                }
            }
            uint32_t *runOff = (uint32_t *)malloc(((size_t)h + 1) * sizeof(uint32_t));
            uint16_t *runs = totalRuns ? (uint16_t *)malloc((size_t)totalRuns * 2 * sizeof(uint16_t)) : nullptr;
            bool flipImage = (i == 28);
            size_t pixelCount = (size_t)w * (size_t)h;
            uint16_t *flipBuf = nullptr;
            uint16_t *flipStart = nullptr;
            if (flipImage) {
                flipBuf = (uint16_t *)malloc(pixelCount * 2 + 4);
                if (flipBuf) {
                    uintptr_t wantParity = ((uintptr_t)px & 2u) ^ 2u;
                    flipStart = flipBuf;
                    if (((uintptr_t)flipStart & 2u) != wantParity) flipStart++;
                    memcpy(flipStart, px, pixelCount * 2);
                }
            }
            if (runOff && (totalRuns == 0 || runs) && (!flipImage || flipStart)) {
                uint32_t rw = 0;
                for (int y = 0; y < h; y++) {
                    runOff[y] = rw;
                    const uint16_t *prow = px + (size_t)y * (size_t)w;
                    int x = 0;
                    while (x < w) {
                        if (!(prow[x] & 0x8000u)) { x++; continue; }
                        int start = x;
                        while (x < w && (prow[x] & 0x8000u)) x++;
                        if (runs) { runs[rw * 2] = (uint16_t)start; runs[rw * 2 + 1] = (uint16_t)x; }
                        rw++;
                    }
                }
                runOff[h] = rw;
                sImages[i].opaqueRuns = runs;
                sImages[i].opaqueRunOff = runOff;
                sImages[i].pixelsFlip = flipStart;
            } else {
                free(runOff); free(runs); free(flipBuf);
            }
        }
    }
    sImageCount = count;
    gImages = sImages;
    return true;
}

void gfxFreeImages() {
    if (sImages) {
        for (uint32_t i = 0; i < sImageCount; i++) {
            free((void *)sImages[i].blendRG);
            free((void *)sImages[i].blendB);
            free((void *)sImages[i].opaqueRuns);
            free((void *)sImages[i].opaqueRunOff);
            if (sImages[i].pixelsFlip) free((void *)((uintptr_t)sImages[i].pixelsFlip & ~(uintptr_t)3u));
        }
        free(sImages); sImages = nullptr; gImages = nullptr;
    }
    if (sImageBuffer) { free(sImageBuffer); sImageBuffer = nullptr; }
    sImageCount = 0;
}

// ---------------------------------------------------------------------------
// Graphics
// ---------------------------------------------------------------------------

Graphics::Graphics() {
    resetMain();
}

void Graphics::resetMain() {
    offscreen = nullptr;
    devW = SCREEN_W; devH = FB_HEIGHT;
    clipX = 0; clipY = 0; clipW = SCREEN_W; clipH = FB_HEIGHT;
    color = 0xFFFFFFFFu;
    fontId = -3;
    fontScale = 1;
}

void Graphics::resetOffscreen(OffscreenTarget *t) {
    offscreen = t;
    devW = t->width; devH = t->height;
    clipX = 0; clipY = 0; clipW = devW; clipH = devH;
    color = 0xFFFFFFFFu;
    fontId = -3;
    fontScale = 1;
}

void Graphics::setColor(uint32_t argb) { color = argb; }
void Graphics::setColorRGB(int r, int g, int b) { color = 0xFF000000u | ((r & 255) << 16) | ((g & 255) << 8) | (b & 255); }

void Graphics::setClip(int x, int y, int w, int h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > devW) w = devW - x;
    if (y + h > devH) h = devH - y;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    clipX = x; clipY = y; clipW = w; clipH = h;
}

void Graphics::clipRect(int x, int y, int w, int h) {
    int x2 = x + w, y2 = y + h;
    if (x < clipX) x = clipX;
    if (y < clipY) y = clipY;
    if (x2 > clipX + clipW) x2 = clipX + clipW;
    if (y2 > clipY + clipH) y2 = clipY + clipH;
    clipX = x; clipY = y;
    clipW = (x2 > x) ? (x2 - x) : 0;
    clipH = (y2 > y) ? (y2 - y) : 0;
}

__attribute__((section(".itcm.text.gfx"), noinline)) void Graphics::fillRect(int x, int y, int w, int h) {
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (x0 < clipX) x0 = clipX;
    if (y0 < clipY) y0 = clipY;
    if (x1 > clipX + clipW) x1 = clipX + clipW;
    if (y1 > clipY + clipH) y1 = clipY + clipH;
    if (x0 >= x1 || y0 >= y1) return;
    if (offscreen) {
        uint32_t c = colorToARGBOpaque(color);
        for (int yy = y0; yy < y1; yy++) {
            fillSpanARGB(offscreen->argb + yy * devW + x0, x1 - x0, c);
        }
    } else {
        // Use fixed-point channel extraction to avoid 3-to-8 bit expansion; matches original.
        uint16_t c = (uint16_t)(rgb888to555((color >> 16) & 255, (color >> 8) & 255, color & 255) | 0x8000);
        if (x0 == 0 && x1 == SCREEN_W && clipX == 0 && clipW == SCREEN_W) {
            // Full logical width: fill physical rows including side borders with CPU stores
            // (keeps the write-back data cache coherent for later alpha blending and DMA).
            uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
            for (int yy = y0; yy < y1; yy++) {
                uint32_t *dst = (uint32_t *)(gFramebuffer + (size_t)yy * FB_STRIDE);
                int words = FB_STRIDE / 2;
                while (words >= 8) {
                    dst[0] = c2; dst[1] = c2; dst[2] = c2; dst[3] = c2;
                    dst[4] = c2; dst[5] = c2; dst[6] = c2; dst[7] = c2;
                    dst += 8; words -= 8;
                }
                while (words-- > 0) *dst++ = c2;
            }
            return;
        }
        for (int yy = y0; yy < y1; yy++) {
            fillSpanMain(FB_ROW(yy) + x0, x1 - x0, c);
        }
    }
}

// Cached CPU fill of a full-width band (used for the static sky gradient). Writes
// go through the normal data cache, so subsequent CPU reads are immediately
// coherent and the next frame-present flush handles write-back.
__attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) void Graphics::fillBandCpu(int y, int h) {
    int y0 = y, y1 = y + h;
    if (y0 < clipY) y0 = clipY;
    if (y1 > clipY + clipH) y1 = clipY + clipH;
    if (y0 < 0) y0 = 0;
    if (y1 > FB_HEIGHT) y1 = FB_HEIGHT;
    if (y0 >= y1) return;
    uint16_t c = (uint16_t)(rgb888to555((color >> 16) & 255, (color >> 8) & 255, color & 255) | 0x8000);
    uint32_t c2 = (uint32_t)c | ((uint32_t)c << 16);
    uint64_t c4 = (uint64_t)c2 | ((uint64_t)c2 << 32);
    uint64_t *d = (uint64_t *)(gFramebuffer + (size_t)y0 * FB_STRIDE);
    int qwords = (y1 - y0) * (FB_STRIDE / 4);
    while (qwords >= 16) {
        d[0] = c4; d[1] = c4; d[2] = c4; d[3] = c4;
        d[4] = c4; d[5] = c4; d[6] = c4; d[7] = c4;
        d[8] = c4; d[9] = c4; d[10] = c4; d[11] = c4;
        d[12] = c4; d[13] = c4; d[14] = c4; d[15] = c4;
        d += 16; qwords -= 16;
    }
    while (qwords-- > 0) *d++ = c4;
}

void Graphics::drawRect(int x, int y, int w, int h) {
    if (w < 0 || h < 0) return;
    fillRect(x, y, w + 1, 1);
    fillRect(x, y + h, w + 1, 1);
    fillRect(x, y, 1, h + 1);
    fillRect(x + w, y, 1, h + 1);
}

void Graphics::drawLine(int x1, int y1, int x2, int y2) {
    int dx = abs(x2 - x1), sx = x1 < x2 ? 1 : -1;
    int dy = -abs(y2 - y1), sy = y1 < y2 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fillRect(x1, y1, 1, 1);
        if (x1 == x2 && y1 == y2) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x1 += sx; }
        if (e2 <= dx) { err += dx; y1 += sy; }
    }
}

// ---------------------------------------------------------------------------
// Polygon fill (fixed-point scanline, matches reference rasterization closely)
// ---------------------------------------------------------------------------
// Polygon edges use 12.12 fixed point (1/4096 px precision, range +/-524288 px).
struct PolyEdge { int y0, y1; int32_t baseX, slope, curX; };
static PolyEdge sPolyEdgesFallback[1024];
static int sPolyActiveFallback[1024];
static int32_t sPolyXFallback[1024];

// Cached full 15-bit lookup table for straight-alpha polygon blending. Two
// 5-bit pixels are resolved per 32-bit word, with up to 8 lookups in flight.
static uint16_t sAlphaPolyLut[32768] __attribute__((aligned(32)));
static uint32_t sAlphaPolyLutKey = 0;

static __attribute__((section(".itcm.text.gfx"), naked, noinline, target("arm")))
void fillAlphaSpanLut(uint16_t *dst, int pixels, const uint16_t *lut) {
    asm volatile(
        "push {r4-r11, lr}\n\t"
        "ldr r4, =0xFFFE\n\t"
        "tst r0, #2\n\t"
        "beq .Lfl_aligned\n\t"
        "ldrh r3, [r0]\n\t"
        "and r3, r4, r3, lsl #1\n\t"
        "ldrh r3, [r2, r3]\n\t"
        "strh r3, [r0], #2\n\t"
        "sub r1, r1, #1\n\t"
        "beq .Lfl_done\n\t"
        ".Lfl_aligned:\n\t"
        "and lr, r1, #1\n\t"
        "movs r1, r1, lsr #1\n\t"
        "beq .Lfl_tailhalf\n\t"
        "mov r10, #0\n\t"
        "mov r11, #0\n\t"
        "cmp r1, #4\n\t"
        "blt .Lfl_tail_words\n\t"
        ".Lfl_loop4:\n\t"
        "ldr r3, [r0]\n\t"
        "ldr r5, [r0, #4]\n\t"
        "ldr r6, [r0, #8]\n\t"
        "ldr r7, [r0, #12]\n\t"
        "cmp r3, r10\n\t"
        "beq .Lfl_hit0\n\t"
        "and r8, r4, r3, lsl #1\n\t"
        "and r9, r4, r3, lsr #15\n\t"
        "ldrh r8, [r2, r8]\n\t"
        "ldrh r9, [r2, r9]\n\t"
        "orr r11, r8, r9, lsl #16\n\t"
        "mov r10, r3\n\t"
        ".Lfl_hit0:\n\t"
        "str r11, [r0]\n\t"
        "cmp r5, r10\n\t"
        "beq .Lfl_hit1\n\t"
        "and r8, r4, r5, lsl #1\n\t"
        "and r9, r4, r5, lsr #15\n\t"
        "ldrh r8, [r2, r8]\n\t"
        "ldrh r9, [r2, r9]\n\t"
        "orr r11, r8, r9, lsl #16\n\t"
        "mov r10, r5\n\t"
        ".Lfl_hit1:\n\t"
        "str r11, [r0, #4]\n\t"
        "cmp r6, r10\n\t"
        "beq .Lfl_hit2\n\t"
        "and r8, r4, r6, lsl #1\n\t"
        "and r9, r4, r6, lsr #15\n\t"
        "ldrh r8, [r2, r8]\n\t"
        "ldrh r9, [r2, r9]\n\t"
        "orr r11, r8, r9, lsl #16\n\t"
        "mov r10, r6\n\t"
        ".Lfl_hit2:\n\t"
        "str r11, [r0, #8]\n\t"
        "cmp r7, r10\n\t"
        "beq .Lfl_hit3\n\t"
        "and r8, r4, r7, lsl #1\n\t"
        "and r9, r4, r7, lsr #15\n\t"
        "ldrh r8, [r2, r8]\n\t"
        "ldrh r9, [r2, r9]\n\t"
        "orr r11, r8, r9, lsl #16\n\t"
        "mov r10, r7\n\t"
        ".Lfl_hit3:\n\t"
        "str r11, [r0, #12]\n\t"
        "add r0, r0, #16\n\t"
        "sub r1, r1, #4\n\t"
        "cmp r1, #4\n\t"
        "bge .Lfl_loop4\n\t"
        ".Lfl_tail_words:\n\t"
        "cmp r1, #0\n\t"
        "beq .Lfl_tailhalf\n\t"
        ".Lfl_tail_word_loop:\n\t"
        "ldr r3, [r0]\n\t"
        "cmp r3, r10\n\t"
        "beq .Lfl_tail_hit\n\t"
        "and r8, r4, r3, lsl #1\n\t"
        "and r9, r4, r3, lsr #15\n\t"
        "ldrh r8, [r2, r8]\n\t"
        "ldrh r9, [r2, r9]\n\t"
        "orr r11, r8, r9, lsl #16\n\t"
        "mov r10, r3\n\t"
        ".Lfl_tail_hit:\n\t"
        "str r11, [r0], #4\n\t"
        "subs r1, r1, #1\n\t"
        "bne .Lfl_tail_word_loop\n\t"
        ".Lfl_tailhalf:\n\t"
        "cmp lr, #0\n\t"
        "beq .Lfl_done\n\t"
        "ldrh r3, [r0]\n\t"
        "and r3, r4, r3, lsl #1\n\t"
        "ldrh r3, [r2, r3]\n\t"
        "strh r3, [r0]\n\t"
        ".Lfl_done:\n\t"
        "pop {r4-r11, pc}\n\t"
        ".ltorg\n\t"
    );
}

static __attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) void fillPolyMain(const int *xs, const int *ys, int n, uint32_t argb, Graphics *g) {
    if (n < 3) return;
    int minY = ys[0], maxY = ys[0];
    for (int i = 1; i < n; i++) {
        if (ys[i] < minY) minY = ys[i];
        if (ys[i] > maxY) maxY = ys[i];
    }
    int y0 = minY < g->clipY ? g->clipY : minY;
    int y1 = maxY >= g->clipY + g->clipH ? g->clipY + g->clipH - 1 : maxY;
    if (y0 > y1) return;
    int a = (argb >> 24) & 255;
    if (a == 0) return;
    int cr = (argb >> 16) & 255, cg = (argb >> 8) & 255, cb = argb & 255;
    int sr = cr >> 3, sg = cg >> 3, sb = cb >> 3;
    uint16_t c555 = (uint16_t)(sr | (sg << 5) | (sb << 10) | 0x8000);
    int clipL = g->clipX, clipR = g->clipX + g->clipW;
    const uint16_t *alphaLut = nullptr;
    if (a < 255) {
        uint32_t key = argb | 1u;
        if (sAlphaPolyLutKey == key) {
            alphaLut = sAlphaPolyLut;
        } else {
            sAlphaPolyLutKey = key;
            alphaLut = sAlphaPolyLut;
            int ia = 256 - a;
            uint8_t lutR[32], lutG[32], lutB[32];
            for (int v = 0; v < 32; v++) {
                lutR[v] = (uint8_t)((v * ia + sr * a + 128) >> 8);
                lutG[v] = (uint8_t)((v * ia + sg * a + 128) >> 8);
                lutB[v] = (uint8_t)((v * ia + sb * a + 128) >> 8);
            }
            uint16_t rgLow[1024];
            for (int rg = 0; rg < 1024; rg++) {
                rgLow[rg] = (uint16_t)(lutR[rg & 31] | (lutG[(rg >> 5) & 31] << 5));
            }
            uint16_t *dstLut = sAlphaPolyLut;
            for (int b = 0; b < 32; b++) {
                uint16_t bv = (uint16_t)((lutB[b] << 10) | 0x8000);
                for (int rg = 0; rg < 1024; rg++) dstLut[rg] = (uint16_t)(rgLow[rg] | bv);
                dstLut += 1024;
            }
        }
    }

    // Keep edge working data in DTCM (stack) for small polygons; this is far faster
    // than repeatedly missing the tiny 4 KB data cache in main RAM.
    PolyEdge edgesLocal[160];
    int activeLocal[160];
    int32_t xLocal[160];
    int cap = 160;
    PolyEdge *edges;
    int *active;
    int32_t *xvals;
    if (n <= 160) {
        edges = edgesLocal; active = activeLocal; xvals = xLocal;
    } else {
        cap = 1024;
        edges = sPolyEdgesFallback; active = sPolyActiveFallback; xvals = sPolyXFallback;
    }

    int edgeCount = 0;
    for (int i = 0; i < n && edgeCount < cap; i++) {
        int j = (i + 1 == n) ? 0 : i + 1;
        int ey0 = ys[i], ey1 = ys[j];
        if (ey0 == ey1) continue;
        int ex0 = xs[i], ex1 = xs[j];
        if (ey0 > ey1) {
            int t = ey0; ey0 = ey1; ey1 = t;
            t = ex0; ex0 = ex1; ex1 = t;
        }
        if (ey1 <= y0 || ey0 > y1) continue;
        int32_t dy = ey1 - ey0;
        int32_t dx = ex1 - ex0;
        // Clamp extreme offscreen coordinates so 12.12 fixed point stays in range.
        if (ex0 > 400000) ex0 = 400000; else if (ex0 < -400000) ex0 = -400000;
        if (ex1 > 400000) ex1 = 400000; else if (ex1 < -400000) ex1 = -400000;
        dx = ex1 - ex0;
        PolyEdge &e = edges[edgeCount++];
        e.y0 = ey0; e.y1 = ey1;
        int32_t slope;
        if (dx >= -400000 && dx <= 400000) {
            slope = (dx * 4096) / dy; // 32-bit divide
        } else {
            slope = (int32_t)(((int64_t)dx << 12) / dy);
        }
        e.slope = slope;
        e.baseX = ex0 * 4096 + (slope >> 1);
        e.curX = e.baseX;
    }
    if (edgeCount == 0) return;

    // Sort edges by starting scanline.
    for (int i = 1; i < edgeCount; i++) {
        PolyEdge e = edges[i];
        int j = i - 1;
        while (j >= 0 && edges[j].y0 > e.y0) { edges[j + 1] = edges[j]; j--; }
        edges[j + 1] = e;
    }

    int nextEdge = 0, activeCount = 0;
    for (int y = y0; y <= y1; y++) {
        while (nextEdge < edgeCount && edges[nextEdge].y0 <= y) {
            int ni = nextEdge++;
            PolyEdge &ne = edges[ni];
            if (ne.y1 <= y) continue;
            if (y > ne.y0) ne.curX += ne.slope * (y - ne.y0);
            if (activeCount < cap) active[activeCount++] = ni;
        }
        int cnt = 0;
        int writeActive = 0;
        for (int k = 0; k < activeCount; k++) {
            int idx = active[k];
            PolyEdge &pe = edges[idx];
            if (pe.y1 <= y) continue;
            active[writeActive++] = idx;
            if (cnt < cap) xvals[cnt++] = pe.curX;
        }
        activeCount = writeActive;
        if (cnt >= 2) {
            for (int i = 1; i < cnt; i++) {
                int32_t v = xvals[i];
                int j = i - 1;
                while (j >= 0 && xvals[j] > v) { xvals[j + 1] = xvals[j]; j--; }
                xvals[j + 1] = v;
            }
            uint16_t *dstRow = FB_ROW(y);
            if (a >= 255) {
                for (int i = 0; i + 1 < cnt; i += 2) {
                    int xl = (xvals[i] + 0xFFF) >> 12;
                    int xr = (xvals[i + 1] + 0xFFF) >> 12;
                    if (xl < clipL) xl = clipL;
                    if (xr > clipR) xr = clipR;
                    if (xl >= xr) continue;
                    fillSpanMain(dstRow + xl, xr - xl, c555);
                }
            } else {
                for (int i = 0; i + 1 < cnt; i += 2) {
                    int xl = (xvals[i] + 0xFFF) >> 12;
                    int xr = (xvals[i + 1] + 0xFFF) >> 12;
                    if (xl < clipL) xl = clipL;
                    if (xr > clipR) xr = clipR;
                    if (xl >= xr) continue;
                    fillAlphaSpanLut(dstRow + xl, xr - xl, alphaLut);
                }
            }
        }
        for (int k = 0; k < activeCount; k++) {
            PolyEdge &pe = edges[active[k]];
            pe.curX += pe.slope;
        }
    }
}

void Graphics::fillPolygonARGB(const int *xs, const int *ys, int n, uint32_t argb) {
    if (offscreen) return;
    fillPolyMain(xs, ys, n, argb, this);
}

// Out-of-line fallback for extreme-coordinate triangles. The common screen-space
// case is handled by a compact all-int32 rasterizer so the hot loop has no 64-bit
// temporaries or spills.
static __attribute__((noinline)) void fillTriangleSlow(Graphics *g, int x1, int y1, int x2, int y2, int x3, int y3) {
    if (g->offscreen) return;
    int clipL = g->clipX, clipR = g->clipX + g->clipW;
    int clipT = g->clipY, clipB = g->clipY + g->clipH;
    if (clipL >= clipR || clipT >= clipB) return;
    int minY = y1 < y2 ? y1 : y2; if (y3 < minY) minY = y3;
    int maxY = y1 > y2 ? y1 : y2; if (y3 > maxY) maxY = y3;
    int yStart = minY < clipT ? clipT : minY;
    int yEnd = maxY >= clipB ? clipB - 1 : maxY;
    if (yStart > yEnd) return;
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y2 > y3) { int t = y2; y2 = y3; y3 = t; t = x2; x2 = x3; x3 = t; }
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y1 == y3) return;
    uint32_t col = g->color;
    uint16_t c555 = (uint16_t)((((col >> 19) & 31) | (((col >> 11) & 31) << 5) | (((col >> 3) & 31) << 10)) | 0x8000);
    int64_t slopeLong = ((int64_t)(x3 - x1) << 12) / (y3 - y1);
    if (y2 > y1) {
        int64_t slopeShort = ((int64_t)(x2 - x1) << 12) / (y2 - y1);
        int segStart = yStart < y1 ? y1 : yStart;
        int segEnd = yEnd < y2 ? yEnd : y2 - 1;
        if (segStart <= segEnd) {
            int64_t xS = ((int64_t)x1 << 12) + slopeShort * (segStart - y1) + (slopeShort >> 1);
            int64_t xLg = ((int64_t)x1 << 12) + slopeLong * (segStart - y1) + (slopeLong >> 1);
            for (int y = segStart; y <= segEnd; y++, xS += slopeShort, xLg += slopeLong) {
                int64_t xL = xS < xLg ? xS : xLg;
                int64_t xR = xS < xLg ? xLg : xS;
                int64_t xl64 = (xL + 4095) >> 12;
                int64_t xr64 = (xR + 4095) >> 12;
                int xl = xl64 < clipL ? clipL : (xl64 > clipR ? clipR : (int)xl64);
                int xr = xr64 < clipL ? clipL : (xr64 > clipR ? clipR : (int)xr64);
                if (xl < xr) fillSpanMain(FB_ROW(y) + xl, xr - xl, c555);
            }
        }
    }
    if (y3 > y2) {
        int64_t slopeShort = ((int64_t)(x3 - x2) << 12) / (y3 - y2);
        int segStart = yStart > y2 ? yStart : y2;
        int segEnd = yEnd < y3 ? yEnd : y3 - 1;
        if (segStart <= segEnd) {
            int64_t xS = ((int64_t)x2 << 12) + slopeShort * (segStart - y2) + (slopeShort >> 1);
            int64_t xLg = ((int64_t)x1 << 12) + slopeLong * (segStart - y1) + (slopeLong >> 1);
            for (int y = segStart; y <= segEnd; y++, xS += slopeShort, xLg += slopeLong) {
                int64_t xL = xS < xLg ? xS : xLg;
                int64_t xR = xS < xLg ? xLg : xS;
                int64_t xl64 = (xL + 4095) >> 12;
                int64_t xr64 = (xR + 4095) >> 12;
                int xl = xl64 < clipL ? clipL : (xl64 > clipR ? clipR : (int)xl64);
                int xr = xr64 < clipL ? clipL : (xr64 > clipR ? clipR : (int)xr64);
                if (xl < xr) fillSpanMain(FB_ROW(y) + xl, xr - xl, c555);
            }
        }
    }
}

static __attribute__((section(".itcm.text.gfx"), naked, noinline, target("arm")))
void fillTriSegment(int32_t xS, int32_t xLg, int32_t sS, int32_t sL,
                    int yStart, int yEnd, int clipL, int clipR, uint16_t c555) {
    asm(
        "push {r4-r11, lr}\n\t"
        "mov r4, r0\n\t"
        "mov r5, r1\n\t"
        "mov r6, r2\n\t"
        "mov r7, r3\n\t"
        "ldr r2, [sp, #52]\n\t"
        "lsl r2, r2, #16\n\t"
        "orr r2, r2, r2, lsr #16\n\t"
        "mov r3, r2\n\t"
        "mov r12, r2\n\t"
        "mov lr, r2\n\t"
        "ldr r8, [sp, #44]\n\t"
        "ldr r9, [sp, #48]\n\t"
        "ldr r0, [sp, #36]\n\t"
        "ldr r11, [sp, #40]\n\t"
        "sub r11, r11, r0\n\t"
        "add r11, r11, #1\n\t"
        "ldr r10, =gFramebuffer\n\t"
        "ldr r10, [r10]\n\t"
        "add r10, r10, r0, lsl #9\n\t"
        "add r10, r10, #16\n\t"
        "add r4, r4, #0xFF0\n\t"
        "add r4, r4, #0xF\n\t"
        "add r5, r5, #0xFF0\n\t"
        "add r5, r5, #0xF\n\t"
        "cmp r11, #0\n\t"
        "ble .Lts_done\n\t"
        ".Lts_row_loop:\n\t"
        "cmp r4, r5\n\t"
        "movlt r0, r4\n\t"
        "movge r0, r5\n\t"
        "movlt r1, r5\n\t"
        "movge r1, r4\n\t"
        "asr r0, r0, #12\n\t"
        "asr r1, r1, #12\n\t"
        "cmp r0, r8\n\t"
        "movlt r0, r8\n\t"
        "cmp r1, r9\n\t"
        "movgt r1, r9\n\t"
        "cmp r0, r1\n\t"
        "bge .Lts_row_next\n\t"
        "sub r1, r1, r0\n\t"
        "add r0, r10, r0, lsl #1\n\t"
        "tst r0, #2\n\t"
        "beq .Lts_dst_aligned\n\t"
        "strh r2, [r0], #2\n\t"
        "sub r1, r1, #1\n\t"
        "beq .Lts_row_next\n\t"
        ".Lts_dst_aligned:\n\t"
        "tst r1, #1\n\t"
        "beq .Lts_even\n\t"
        "sub r1, r1, #1\n\t"
        "add r0, r0, r1, lsl #1\n\t"
        "strh r2, [r0]\n\t"
        "sub r0, r0, r1, lsl #1\n\t"
        ".Lts_even:\n\t"
        "movs r1, r1, lsr #1\n\t"
        "beq .Lts_row_next\n\t"
        "cmp r1, #8\n\t"
        "blt .Lts_tail4\n\t"
        ".Lts_fill8:\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #8\n\t"
        "cmp r1, #8\n\t"
        "bge .Lts_fill8\n\t"
        ".Lts_tail4:\n\t"
        "cmp r1, #4\n\t"
        "blt .Lts_tail2\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #4\n\t"
        ".Lts_tail2:\n\t"
        "cmp r1, #2\n\t"
        "blt .Lts_tail1\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #2\n\t"
        ".Lts_tail1:\n\t"
        "cmp r1, #1\n\t"
        "bne .Lts_row_next\n\t"
        "str r2, [r0]\n\t"
        ".Lts_row_next:\n\t"
        "add r4, r4, r6\n\t"
        "add r5, r5, r7\n\t"
        "add r10, r10, #512\n\t"
        "subs r11, r11, #1\n\t"
        "bne .Lts_row_loop\n\t"
        ".Lts_done:\n\t"
        "pop {r4-r11, pc}\n\t"
        ".ltorg\n\t"
    );
}

static __attribute__((section(".itcm.text.gfx"), naked, noinline, target("arm")))
void fillTriSegmentNoClip(int32_t xS, int32_t xLg, int32_t sS, int32_t sL,
                          int yStart, int yEnd, uint16_t c555) {
    asm(
        "push {r4-r11, lr}\n\t"
        "mov r4, r0\n\t"
        "mov r5, r1\n\t"
        "mov r6, r2\n\t"
        "mov r7, r3\n\t"
        "ldr r2, [sp, #44]\n\t"
        "lsl r2, r2, #16\n\t"
        "orr r2, r2, r2, lsr #16\n\t"
        "mov r3, r2\n\t"
        "mov r12, r2\n\t"
        "mov lr, r2\n\t"
        "ldr r0, [sp, #36]\n\t"
        "ldr r11, [sp, #40]\n\t"
        "sub r11, r11, r0\n\t"
        "add r11, r11, #1\n\t"
        "ldr r10, =gFramebuffer\n\t"
        "ldr r10, [r10]\n\t"
        "add r10, r10, r0, lsl #9\n\t"
        "add r10, r10, #16\n\t"
        "add r4, r4, #0xFF0\n\t"
        "add r4, r4, #0xF\n\t"
        "add r5, r5, #0xFF0\n\t"
        "add r5, r5, #0xF\n\t"
        "cmp r11, #0\n\t"
        "ble .Ltsn_done\n\t"
        ".Ltsn_row_loop:\n\t"
        "cmp r4, r5\n\t"
        "movlt r0, r4\n\t"
        "movge r0, r5\n\t"
        "movlt r1, r5\n\t"
        "movge r1, r4\n\t"
        "asr r0, r0, #12\n\t"
        "asr r1, r1, #12\n\t"
        "cmp r0, r1\n\t"
        "bge .Ltsn_row_next\n\t"
        "sub r1, r1, r0\n\t"
        "add r0, r10, r0, lsl #1\n\t"
        "tst r0, #2\n\t"
        "beq .Ltsn_dst_aligned\n\t"
        "strh r2, [r0], #2\n\t"
        "sub r1, r1, #1\n\t"
        "beq .Ltsn_row_next\n\t"
        ".Ltsn_dst_aligned:\n\t"
        "tst r1, #1\n\t"
        "beq .Ltsn_even\n\t"
        "sub r1, r1, #1\n\t"
        "add r0, r0, r1, lsl #1\n\t"
        "strh r2, [r0]\n\t"
        "sub r0, r0, r1, lsl #1\n\t"
        ".Ltsn_even:\n\t"
        "movs r1, r1, lsr #1\n\t"
        "beq .Ltsn_row_next\n\t"
        "cmp r1, #8\n\t"
        "blt .Ltsn_tail4\n\t"
        ".Ltsn_fill8:\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #8\n\t"
        "cmp r1, #8\n\t"
        "bge .Ltsn_fill8\n\t"
        ".Ltsn_tail4:\n\t"
        "cmp r1, #4\n\t"
        "blt .Ltsn_tail2\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #4\n\t"
        ".Ltsn_tail2:\n\t"
        "cmp r1, #2\n\t"
        "blt .Ltsn_tail1\n\t"
        "str r2, [r0], #4\n\t"
        "str r2, [r0], #4\n\t"
        "sub r1, r1, #2\n\t"
        ".Ltsn_tail1:\n\t"
        "cmp r1, #1\n\t"
        "bne .Ltsn_row_next\n\t"
        "str r2, [r0]\n\t"
        ".Ltsn_row_next:\n\t"
        "add r4, r4, r6\n\t"
        "add r5, r5, r7\n\t"
        "add r10, r10, #512\n\t"
        "subs r11, r11, #1\n\t"
        "bne .Ltsn_row_loop\n\t"
        ".Ltsn_done:\n\t"
        "pop {r4-r11, pc}\n\t"
        ".ltorg\n\t"
    );
}

static __attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) bool fillTriangleFast(Graphics *g, int x1, int y1, int x2, int y2, int x3, int y3) {
    if (g->offscreen) return true;
    int clipL = g->clipX, clipR = g->clipX + g->clipW;
    int clipT = g->clipY, clipB = g->clipY + g->clipH;
    if (clipL >= clipR || clipT >= clipB) return true;
    int minX = x1 < x2 ? x1 : x2; if (x3 < minX) minX = x3;
    int maxX = x1 > x2 ? x1 : x2; if (x3 > maxX) maxX = x3;
    if (maxX < clipL || minX >= clipR) return true;
    int minY = y1 < y2 ? y1 : y2; if (y3 < minY) minY = y3;
    int maxY = y1 > y2 ? y1 : y2; if (y3 > maxY) maxY = y3;
    int yStart = minY < clipT ? clipT : minY;
    int yEnd = maxY >= clipB ? clipB - 1 : maxY;
    if (yStart > yEnd) return true;
    // Sort vertices by Y.
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y2 > y3) { int t = y2; y2 = y3; y3 = t; t = x2; x2 = x3; x3 = t; }
    if (y1 > y2) { int t = y1; y1 = y2; y2 = t; t = x1; x1 = x2; x2 = t; }
    if (y1 == y3) return true;
    // The bottom vertex row is never rasterized.
    if (yEnd >= y3) yEnd = y3 - 1;
    if (yStart > yEnd) return true;

    const int64_t LIM = 0x3FFFFFFFLL;
    int dxLong = x3 - x1;
    if (dxLong < -524287 || dxLong > 524287) return false;
    int32_t sL = (int32_t)((dxLong << 12) / (y3 - y1));
    if (sL < -LIM || sL > LIM) return false;
    int64_t xL0 = ((int64_t)x1 << 12) + (int64_t)sL * (yStart - y1) + (sL >> 1);
    int64_t xL1 = xL0 + (int64_t)sL * (yEnd - yStart);
    if (xL0 < -LIM || xL0 > LIM || xL1 < -LIM || xL1 > LIM) return false;

    bool hasA = (yStart < y2);
    bool hasB = (yEnd >= y2);
    int32_t sSA = 0, sSB = 0;
    int32_t aStartX = 0, bStartX = 0;
    int aEndY = 0, bStartY = 0;
    if (hasA) {
        int dxA = x2 - x1;
        if (dxA < -524287 || dxA > 524287) return false;
        sSA = (int32_t)((dxA << 12) / (y2 - y1));
        if (sSA < -LIM || sSA > LIM) return false;
        aEndY = yEnd < y2 ? yEnd : y2 - 1;
        int64_t aStart = ((int64_t)x1 << 12) + (int64_t)sSA * (yStart - y1) + (sSA >> 1);
        int64_t aEnd = aStart + (int64_t)sSA * (aEndY - yStart);
        if (aStart < -LIM || aStart > LIM || aEnd < -LIM || aEnd > LIM) return false;
        aStartX = (int32_t)aStart;
    }
    if (hasB) {
        int dxB = x3 - x2;
        if (dxB < -524287 || dxB > 524287) return false;
        sSB = (int32_t)((dxB << 12) / (y3 - y2));
        if (sSB < -LIM || sSB > LIM) return false;
        bStartY = yStart > y2 ? yStart : y2;
        int64_t bStart = ((int64_t)x2 << 12) + (int64_t)sSB * (bStartY - y2) + (sSB >> 1);
        int64_t bEnd = bStart + (int64_t)sSB * (yEnd - bStartY);
        if (bStart < -LIM || bStart > LIM || bEnd < -LIM || bEnd > LIM) return false;
        bStartX = (int32_t)bStart;
    }
    uint32_t col = g->color;
    uint16_t c555 = (uint16_t)((((col >> 19) & 31) | (((col >> 11) & 31) << 5) | (((col >> 3) & 31) << 10)) | 0x8000);
    bool noClipX = (minX >= clipL && maxX < clipR);
    if (hasA) {
        if (noClipX) fillTriSegmentNoClip(aStartX, (int32_t)xL0, sSA, sL, yStart, aEndY, c555);
        else fillTriSegment(aStartX, (int32_t)xL0, sSA, sL, yStart, aEndY, clipL, clipR, c555);
    }
    if (hasB) {
        int64_t bXLg64 = xL0 + (int64_t)sL * (bStartY - yStart);
        if (noClipX) fillTriSegmentNoClip(bStartX, (int32_t)bXLg64, sSB, sL, bStartY, yEnd, c555);
        else fillTriSegment(bStartX, (int32_t)bXLg64, sSB, sL, bStartY, yEnd, clipL, clipR, c555);
    }
    return true;
}

__attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) void Graphics::fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3) {
    if (!fillTriangleFast(this, x1, y1, x2, y2, x3, y3)) {
        fillTriangleSlow(this, x1, y1, x2, y2, x3, y3);
    }
}

// ---------------------------------------------------------------------------
// Arc / ellipse fill
// ---------------------------------------------------------------------------
static uint32_t isqrt64(uint64_t x) {
    uint64_t res = 0, bit = 1ULL << 62;
    while (bit > x) bit >>= 2;
    while (bit != 0) {
        if (x >= res + bit) { x -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return (uint32_t)res;
}
static inline uint32_t isqrt32(uint32_t x) {
    uint32_t res = 0, bit = 1u << 30;
    while (bit > x) bit >>= 2;
    while (bit != 0) {
        if (x >= res + bit) { x -= res + bit; res = (res >> 1) + bit; }
        else res >>= 1;
        bit >>= 2;
    }
    return res;
}
static inline uint32_t fastIsqrt(uint64_t val) {
    return (val <= 0xFFFFFFFFull) ? isqrt32((uint32_t)val) : isqrt64(val);
}

static int32_t sCosTab[360];
static int32_t sSinTab[360];
static bool sTrigInit = false;
static void initTrigTables() {
    if (sTrigInit) return;
    sTrigInit = true;
    for (int i = 0; i < 360; i++) {
        double a = (double)i * (M_PI / 180.0);
        sCosTab[i] = (int32_t)lround(cos(a) * 65536.0);
        sSinTab[i] = (int32_t)lround(sin(a) * 65536.0);
    }
}

__attribute__((noinline, target("arm"))) void Graphics::fillArc(int x, int y, int w, int h, int startAngle, int arcAngle) {
    if (w <= 0 || h <= 0) return;
    if (arcAngle == 0) return;
    bool full = (arcAngle >= 360 || arcAngle <= -360);
    int sweep = arcAngle;
    int startDeg;
    if (!full) {
        if (sweep < 0) { startDeg = startAngle + arcAngle; sweep = -arcAngle; }
        else startDeg = startAngle;
        if (sweep >= 360) full = true;
    } else {
        startDeg = 0;
    }
    startDeg %= 360;
    if (startDeg < 0) startDeg += 360;

    int clipL = clipX, clipR = clipX + clipW;
    int clipT = clipY, clipB = clipY + clipH;
    if (clipL >= clipR || clipT >= clipB) return;

    int CX2 = 2 * x + w;
    int CY2 = 2 * y + h;
    int64_t w2 = (int64_t)w * w;
    int64_t h2 = (int64_t)h * h;
    bool isOff = (offscreen != nullptr);
    uint16_t c555 = (uint16_t)(rgb888to555((color >> 16) & 255, (color >> 8) & 255, color & 255) | 0x8000);
    uint32_t cARGB = colorToARGBOpaque(color);

    int pyMin = y, pyMax = y + h - 1;
    if (pyMin < clipT) pyMin = clipT;
    if (pyMax >= clipB) pyMax = clipB - 1;

    if (full) {
        for (int py = pyMin; py <= pyMax; py++) {
            int dy2 = CY2 - (2 * py + 1);
            int64_t rem = h2 - (int64_t)dy2 * dy2;
            if (rem < 0) continue;
            uint64_t val = (uint64_t)w2 * (uint64_t)rem;
            int S = (int)fastIsqrt(val);
            int d = S / h;
            int xl = (CX2 - d) >> 1;
            int xr = (CX2 + d - 1) >> 1;
            if (xl < clipL) xl = clipL;
            if (xr >= clipR) xr = clipR - 1;
            if (xl > xr) continue;
            if (isOff) fillSpanARGB(offscreen->argb + py * devW + xl, xr - xl + 1, cARGB);
            else fillSpanMain(FB_ROW(py) + xl, xr - xl + 1, c555);
        }
        return;
    }

    if (sweep > 180) {
        // Generic sector path (>180 degrees); rarely used, keep reference behavior.
        double cx = x + w * 0.5, cy = y + h * 0.5;
        double rx = w * 0.5, ry = h * 0.5;
        double a0 = startDeg * (M_PI / 180.0);
        double a1 = (startDeg + sweep) * (M_PI / 180.0);
        double s = fmod(a0, 2.0 * M_PI); if (s < 0) s += 2.0 * M_PI;
        double e = fmod(a1, 2.0 * M_PI); if (e < 0) e += 2.0 * M_PI;
        int x0 = x, x1 = x + w;
        int xl0 = x0 < clipL ? clipL : x0;
        int xr0 = x1 > clipR ? clipR : x1;
        for (int py = pyMin; py <= pyMax; py++) {
            double dy = cy - (py + 0.5);
            for (int px = xl0; px < xr0; px++) {
                double dx = (px + 0.5) - cx;
                double nx = dx / rx, ny = dy / ry;
                if (nx * nx + ny * ny > 1.0) continue;
                double ang = atan2(ny, nx);
                if (ang < 0) ang += 2.0 * M_PI;
                bool in = (s <= e) ? (ang >= s && ang <= e) : (ang >= s || ang <= e);
                if (!in) continue;
                if (isOff) offscreen->argb[py * devW + px] = cARGB;
                else FB_ROW(py)[px] = c555;
            }
        }
        return;
    }

    // Cone arc (sweep <= 180). Special fast path for exact quadrant arcs.
    if (sweep == 90 && (startDeg % 90) == 0) {
        int q = startDeg / 90;
        bool rightHalf = (q == 0 || q == 3);
        bool topHalf = (q == 0 || q == 1);
        int qStart = pyMin, qEnd = pyMax;
        if (topHalf) {
            int lim = (CY2 - 1) >> 1;
            if (qEnd > lim) qEnd = lim;
        } else {
            int lim = CY2 >> 1;
            if (qStart < lim) qStart = lim;
        }
        for (int py = qStart; py <= qEnd; py++) {
            int dy2 = CY2 - (2 * py + 1);
            int64_t rem = h2 - (int64_t)dy2 * dy2;
            if (rem < 0) continue;
            int S = (int)fastIsqrt((uint64_t)w2 * (uint64_t)rem);
            int d = S / h;
            int xl = (CX2 - d) >> 1;
            int xr = (CX2 + d - 1) >> 1;
            if (rightHalf) {
                int cxMin = CX2 >> 1;
                if (xl < cxMin) xl = cxMin;
            } else {
                int cxMax = (CX2 - 1) >> 1;
                if (xr > cxMax) xr = cxMax;
            }
            if (xl < clipL) xl = clipL;
            if (xr >= clipR) xr = clipR - 1;
            if (xl > xr) continue;
            if (isOff) fillSpanARGB(offscreen->argb + py * devW + xl, xr - xl + 1, cARGB);
            else fillSpanMain(FB_ROW(py) + xl, xr - xl + 1, c555);
        }
        return;
    }

    initTrigTables();
    int s0 = startDeg % 360;
    int s1 = (startDeg + sweep) % 360;
    int64_t A1 = (int64_t)sCosTab[s0] * w;
    int64_t B1 = (int64_t)sSinTab[s0] * h;
    int64_t A2 = (int64_t)sSinTab[s1] * h;
    int64_t B2 = (int64_t)sCosTab[s1] * w;
    // c1 = A1*dy2 - B1*dx2 >= 0 ; c2 = A2*dx2 - B2*dy2 >= 0
    int64_t stepC1 = -(B1 << 1); // per +1 x (dx2 increases by 2)
    int64_t stepC2 = (A2 << 1);
    for (int py = pyMin; py <= pyMax; py++) {
        int dy2 = CY2 - (2 * py + 1);
        int64_t rem = h2 - (int64_t)dy2 * dy2;
        if (rem < 0) continue;
        int S = (int)fastIsqrt((uint64_t)w2 * (uint64_t)rem);
        int d = S / h;
        int xl = (CX2 - d) >> 1;
        int xr = (CX2 + d - 1) >> 1;
        if (xl < clipL) xl = clipL;
        if (xr >= clipR) xr = clipR - 1;
        if (xl > xr) continue;
        int64_t base1 = A1 * dy2, base2 = -B2 * dy2;
        int64_t dx2 = 2 * xl + 1 - CX2;
        int64_t c1 = base1 - B1 * dx2;
        int64_t c2 = base2 + A2 * dx2;
        uint16_t *dstRow = isOff ? nullptr : FB_ROW(py);
        for (int px = xl; px <= xr; px++) {
            if (c1 >= 0 && c2 >= 0) {
                if (isOff) offscreen->argb[py * devW + px] = cARGB;
                else dstRow[px] = c555;
            }
            c1 += stepC1;
            c2 += stepC2;
        }
    }
}

void Graphics::drawRGB(const uint32_t *rgb, int offset, int scanlength, int x, int y, int width, int height, bool processAlpha) {
    if (offscreen) return;
    int cX0 = clipX, cY0 = clipY, cX1 = clipX + clipW, cY1 = clipY + clipH;
    for (int row = 0; row < height; row++) {
        int dy = y + row;
        if (dy < cY0 || dy >= cY1) continue;
        const uint32_t *src = rgb + offset + row * scanlength;
        int dx0 = x;
        if (dx0 < cX0) dx0 = cX0;
        int dx1 = x + width;
        if (dx1 > cX1) dx1 = cX1;
        if (dx0 >= dx1) continue;
        const uint32_t *s = src + (dx0 - x);
        uint16_t *dstRow = FB_ROW(dy);
        if (!processAlpha) {
            for (int dx = dx0; dx < dx1; dx++, s++) {
                uint32_t p = *s;
                dstRow[dx] = (uint16_t)(((p >> 19) & 31) | (((p >> 11) & 31) << 5) | (((p >> 3) & 31) << 10) | 0x8000);
            }
        } else {
            for (int dx = dx0; dx < dx1; dx++, s++) {
                uint32_t p = *s;
                int a = (int)(p >> 24);
                if (a == 0) continue;
                int sr = (p >> 19) & 31, sg = (p >> 11) & 31, sb = (p >> 3) & 31;
                if (a >= 255) dstRow[dx] = (uint16_t)(sr | (sg << 5) | (sb << 10) | 0x8000);
                else dstRow[dx] = blendARGBTo555(dstRow[dx], sr, sg, sb, a);
            }
        }
    }
}

void Graphics::getRGBFromOffscreen(uint32_t *dst) {
    if (!offscreen) return;
    memcpy(dst, offscreen->argb, (size_t)offscreen->width * offscreen->height * sizeof(uint32_t));
}

void Graphics::drawImage(const Image *image, int x, int y, int anchor) {
    if (!image) return;
    int w = image->width, h = image->height;
    if (anchor & G_HCENTER) x -= w / 2;
    if (anchor & G_RIGHT) x -= w;
    if (anchor & G_VCENTER) y -= h / 2;
    if (anchor & G_BOTTOM) y -= h;
    drawRegion(image, 0, 0, w, h, TRANS_NONE, x, y, G_TOP | G_LEFT);
}

// map source (u,v) to transformed dest coords, with region dims sw,sh
static inline void transformCoord(int transform, int u, int v, int sw, int sh, int *dx, int *dy) {
    switch (transform) {
        case TRANS_NONE: *dx = u; *dy = v; break;
        case TRANS_MIRROR: *dx = sw - 1 - u; *dy = v; break;
        case TRANS_ROT90: *dx = sh - 1 - v; *dy = u; break;
        case TRANS_ROT180: *dx = sw - 1 - u; *dy = sh - 1 - v; break;
        case TRANS_ROT270: *dx = v; *dy = sw - 1 - u; break;
        case TRANS_MIRROR_ROT90: *dx = v; *dy = u; break;
        case TRANS_MIRROR_ROT180: *dx = u; *dy = sh - 1 - v; break;
        case TRANS_MIRROR_ROT270: *dx = sh - 1 - v; *dy = sw - 1 - u; break;
        default: *dx = u; *dy = v; break;
    }
}

static inline uint16_t imageColor(const Image *img, uint16_t p) {
    uint16_t c = p & 0x7FFF;
    if (img->colorMode) c = (uint16_t)(gColorLut[c] & 0x7FFF);
    return c;
}

static inline uint32_t color555ToARGB(uint16_t c) {
    int r5 = c & 31, g5 = (c >> 5) & 31, b5 = (c >> 10) & 31;
    int r = (r5 << 3) | (r5 >> 2), g = (g5 << 3) | (g5 >> 2), b = (b5 << 3) | (b5 >> 2);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static inline uint32_t blendARGB32(uint32_t dc, uint32_t sc, int a) {
    int ia = 256 - a;
    int dr = (dc >> 16) & 255, dg = (dc >> 8) & 255, db = dc & 255;
    int sr = (sc >> 16) & 255, sg = (sc >> 8) & 255, sb = sc & 255;
    int rr = (dr * ia + sr * a + 128) >> 8;
    int gg = (dg * ia + sg * a + 128) >> 8;
    int bb = (db * ia + sb * a + 128) >> 8;
    return 0xFF000000u | ((uint32_t)rr << 16) | ((uint32_t)gg << 8) | (uint32_t)bb;
}

static inline void copyOpaqueRun(uint16_t *dst, const uint16_t *src, int len) {
    if (len <= 0) return;
    if (((uintptr_t)dst) & 2) {
        *dst++ = *src++;
        if (--len == 0) return;
    }
    if ((((uintptr_t)src ^ (uintptr_t)dst) & 2) == 0) {
        int words = len >> 1;
        const uint32_t *s32 = (const uint32_t *)src;
        uint32_t *d32 = (uint32_t *)dst;
        while (words >= 4) {
            d32[0] = s32[0]; d32[1] = s32[1]; d32[2] = s32[2]; d32[3] = s32[3];
            s32 += 4; d32 += 4; words -= 4;
        }
        while (words-- > 0) *d32++ = *s32++;
        if (len & 1) *((uint16_t *)d32) = *((const uint16_t *)s32);
    } else {
        // Destination is 4-byte aligned, source is 2 mod 4. Read aligned source
        // words and shift the halves into aligned destination words. Leave the
        // final <=3 pixels to scalar copies so no read crosses past the run.
        int words = len >> 1;
        int safe = words - 1;
        if (safe > 0) {
            const uint32_t *s32 = (const uint32_t *)((const uint8_t *)src - 2);
            uint32_t *d32 = (uint32_t *)dst;
            uint32_t prev = s32[0];
            for (int i = 0; i < safe; i++) {
                uint32_t cur = s32[i + 1];
                d32[i] = (prev >> 16) | (cur << 16);
                prev = cur;
            }
            dst += safe * 2;
            src += safe * 2;
            len -= safe * 2;
        }
        while (len-- > 0) *dst++ = *src++;
    }
}

static __attribute__((section(".itcm.text.gfx"), naked, noinline, target("arm")))
void drawColorKeyRuns(const Image *image, int sy, int srcX, int visCount, int baseDy, int dstX, int v0, int v1) {
    asm(
        "push {r4-r11, lr}\n\t"
        "sub sp, sp, #32\n\t"
        "mov r9, r2\n\t"
        "add r10, r2, r3\n\t"
        "mov r2, r1\n\t"
        "ldr r3, [r0, #8]\n\t"
        "mov r1, #0\n\t"
        "ldr lr, [r0, #32]\n\t"
        "cmp lr, #0\n\t"
        "subne lr, lr, r3\n\t"
        "movne r1, lr\n\t"
        "str r1, [sp, #24]\n\t"
        "ldr r5, [r0, #24]\n\t"
        "ldr r6, [r0, #28]\n\t"
        "ldr r8, [r0, #0]\n\t"
        "ldr r12, [sp, #76]\n\t"
        "add r12, r12, r2\n\t"
        "add r6, r6, r12, lsl #2\n\t"
        "str r6, [sp, #20]\n\t"
        "ldr r7, [sp, #80]\n\t"
        "ldr r2, [sp, #76]\n\t"
        "sub r7, r7, r2\n\t"
        "add r7, r6, r7, lsl #2\n\t"
        "str r7, [sp, #12]\n\t"
        "mov r0, r12\n\t"
        "mul r1, r8, r0\n\t"
        "add r3, r3, r1, lsl #1\n\t"
        "str r3, [sp, #8]\n\t"
        "lsl r1, r8, #1\n\t"
        "str r1, [sp, #4]\n\t"
        "str r5, [sp, #16]\n\t"
        "ldr r11, =gFramebuffer\n\t"
        "ldr r11, [r11]\n\t"
        "ldr r12, [sp, #68]\n\t"
        "ldr r2, [sp, #76]\n\t"
        "add r12, r12, r2\n\t"
        "add r11, r11, r12, lsl #9\n\t"
        "ldr r12, [sp, #72]\n\t"
        "add r11, r11, r12, lsl #1\n\t"
        "add r11, r11, #16\n\t"
        ".Lck_row_loop:\n\t"
        "ldr r6, [sp, #20]\n\t"
        "ldr lr, [sp, #12]\n\t"
        "cmp r6, lr\n\t"
        "bge .Lck_done\n\t"
        "ldr r0, [r6], #4\n\t"
        "ldr r1, [r6]\n\t"
        "str r6, [sp, #20]\n\t"
        "cmp r0, r1\n\t"
        "bge .Lck_row_next\n\t"
        "ldr r4, [sp, #8]\n\t"
        "mov r7, r4\n\t"
        "eor lr, r4, r11\n\t"
        "tst r9, #1\n\t"
        "eorne lr, lr, #2\n\t"
        "tst lr, #2\n\t"
        "ldrne lr, [sp, #24]\n\t"
        "addne r7, r4, lr\n\t"
        "str r7, [sp, #28]\n\t"
        "ldr r5, [sp, #16]\n\t"
        "add r8, r5, r0, lsl #2\n\t"
        "add lr, r5, r1, lsl #2\n\t"
        "str lr, [sp, #0]\n\t"
        ".Lck_run_loop:\n\t"
        "ldrh r0, [r8], #2\n\t"
        "ldrh r12, [r8], #2\n\t"
        "cmp r12, r9\n\t"
        "ble .Lck_run_next\n\t"
        "cmp r0, r10\n\t"
        "bge .Lck_row_next\n\t"
        "cmp r0, r9\n\t"
        "movlt r0, r9\n\t"
        "cmp r12, r10\n\t"
        "movgt r12, r10\n\t"
        "sub r12, r12, r0\n\t"
        "ldr r3, [sp, #28]\n\t"
        "add r3, r3, r0, lsl #1\n\t"
        "sub r0, r0, r9\n\t"
        "add r2, r11, r0, lsl #1\n\t"
        "tst r2, #2\n\t"
        "beq .Lck_dst_aligned\n\t"
        "ldrh r1, [r3], #2\n\t"
        "strh r1, [r2], #2\n\t"
        "subs r12, r12, #1\n\t"
        "beq .Lck_run_next\n\t"
        ".Lck_dst_aligned:\n\t"
        "tst r12, #1\n\t"
        "beq .Lck_even\n\t"
        "sub r0, r12, #1\n\t"
        "add r1, r3, r0, lsl #1\n\t"
        "ldrh lr, [r1]\n\t"
        "add r1, r2, r0, lsl #1\n\t"
        "strh lr, [r1]\n\t"
        "sub r12, r12, #1\n\t"
        ".Lck_even:\n\t"
        "movs r12, r12, lsr #1\n\t"
        "beq .Lck_run_next\n\t"
        "tst r3, #2\n\t"
        "bne .Lck_shift_src\n\t"
        "cmp r12, #4\n\t"
        "blt .Lck_word_tail2\n\t"
        ".Lck_word_loop4:\n\t"
        "ldmia r3!, {r0, r1, r4, r5}\n\t"
        "stmia r2!, {r0, r1, r4, r5}\n\t"
        "sub r12, r12, #4\n\t"
        "cmp r12, #4\n\t"
        "bge .Lck_word_loop4\n\t"
        ".Lck_word_tail2:\n\t"
        "cmp r12, #2\n\t"
        "blt .Lck_word_tail\n\t"
        "ldmia r3!, {r0, r1}\n\t"
        "stmia r2!, {r0, r1}\n\t"
        "sub r12, r12, #2\n\t"
        ".Lck_word_tail:\n\t"
        "cmp r12, #1\n\t"
        "bne .Lck_run_next\n\t"
        "ldr r0, [r3]\n\t"
        "str r0, [r2]\n\t"
        "b .Lck_run_next\n\t"
        ".Lck_shift_src:\n\t"
        "sub r0, r3, #2\n\t"
        "ldr r4, [r0], #4\n\t"
        "sub r12, r12, #1\n\t"
        "cmp r12, #0\n\t"
        "ble .Lck_shift_last\n\t"
        "cmp r12, #4\n\t"
        "blt .Lck_shift_tail1\n\t"
        ".Lck_shift_loop4:\n\t"
        "ldmia r0!, {r1, r5, r6, r7}\n\t"
        "mov lr, r4, lsr #16\n\t"
        "orr lr, lr, r1, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        "mov lr, r1, lsr #16\n\t"
        "orr lr, lr, r5, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        "mov lr, r5, lsr #16\n\t"
        "orr lr, lr, r6, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        "mov lr, r6, lsr #16\n\t"
        "orr lr, lr, r7, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        "mov r4, r7\n\t"
        "sub r12, r12, #4\n\t"
        "cmp r12, #4\n\t"
        "bge .Lck_shift_loop4\n\t"
        ".Lck_shift_tail1:\n\t"
        "cmp r12, #0\n\t"
        "ble .Lck_shift_last\n\t"
        ".Lck_shift_loop1:\n\t"
        "ldr r1, [r0], #4\n\t"
        "mov lr, r4, lsr #16\n\t"
        "orr lr, lr, r1, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        "mov r4, r1\n\t"
        "subs r12, r12, #1\n\t"
        "bne .Lck_shift_loop1\n\t"
        ".Lck_shift_last:\n\t"
        "ldrh lr, [r0, #-2]\n\t"
        "ldrh r1, [r0]\n\t"
        "orr lr, lr, r1, lsl #16\n\t"
        "str lr, [r2], #4\n\t"
        ".Lck_run_next:\n\t"
        "ldr lr, [sp, #0]\n\t"
        "cmp r8, lr\n\t"
        "blt .Lck_run_loop\n\t"
        ".Lck_row_next:\n\t"
        "ldr lr, [sp, #4]\n\t"
        "ldr r3, [sp, #8]\n\t"
        "add r3, r3, lr\n\t"
        "str r3, [sp, #8]\n\t"
        "add r11, r11, #512\n\t"
        "b .Lck_row_loop\n\t"
        ".Lck_done:\n\t"
        "add sp, sp, #32\n\t"
        "pop {r4-r11, pc}\n\t"
        ".ltorg\n\t"
    );
}

__attribute__((section(".itcm.text.gfx"), noinline, target("arm"))) void Graphics::drawRegion(const Image *image, int sx, int sy, int sw, int sh, int transform, int x, int y, int anchor) {
    if (!image || sw <= 0 || sh <= 0) return;
    bool swap = (transform == TRANS_ROT90 || transform == TRANS_ROT270 ||
                 transform == TRANS_MIRROR_ROT90 || transform == TRANS_MIRROR_ROT270);
    int dw = swap ? sh : sw;
    int dh = swap ? sw : sh;
    if (anchor & G_HCENTER) x -= dw / 2;
    if (anchor & G_RIGHT) x -= dw;
    if (anchor & G_VCENTER) y -= dh / 2;
    if (anchor & G_BOTTOM) y -= dh;

    // clip source bounds to image
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > image->width) sw = image->width - sx;
    if (sy + sh > image->height) sh = image->height - sy;
    if (sw <= 0 || sh <= 0) return;

    int cX0 = clipX, cY0 = clipY, cX1 = clipX + clipW, cY1 = clipY + clipH;
    bool hasAlphaBuf = (image->alpha != nullptr);
    int imgW = image->width;

    if (transform == TRANS_NONE && !swap) {
        int baseDx = x, baseDy = y;
        int v0 = 0, v1 = sh;
        if (baseDy + v0 < cY0) v0 = cY0 - baseDy;
        if (baseDy + v1 > cY1) v1 = cY1 - baseDy;
        if (v0 < 0) v0 = 0;
        if (v1 > sh) v1 = sh;
        if (v0 >= v1) return;
        int u0 = 0, u1 = sw;
        if (baseDx + u0 < cX0) u0 = cX0 - baseDx;
        if (baseDx + u1 > cX1) u1 = cX1 - baseDx;
        if (u0 < 0) u0 = 0;
        if (u1 > sw) u1 = sw;
        if (u0 >= u1) return;
        int count = u1 - u0;
        int srcX = sx + u0;
        int dstX = baseDx + u0;

        if (!offscreen && !hasAlphaBuf && !image->colorMode && !image->allOpaque && count <= 32) {
            for (int v = v0; v < v1; v++) {
                const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                for (int u = 0; u < count; u++) {
                    uint16_t p = srcRow[u];
                    if (p & 0x8000) dstRow[u] = p;
                }
            }
            return;
        }

        if (offscreen) {
            for (int v = v0; v < v1; v++) {
                const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                uint32_t *dstRow = offscreen->argb + (baseDy + v) * devW + dstX;
                if (!hasAlphaBuf) {
                    for (int u = 0; u < count; u++, srcRow++, dstRow++) {
                        uint16_t p = *srcRow;
                        if (!(p & 0x8000)) continue;
                        *dstRow = color555ToARGB(imageColor(image, p));
                    }
                } else {
                    const uint8_t *aRow = image->alpha + (sy + v) * imgW + srcX;
                    for (int u = 0; u < count; u++, srcRow++, aRow++, dstRow++) {
                        int a = *aRow;
                        if (a == 0) continue;
                        uint32_t sc = color555ToARGB(imageColor(image, *srcRow));
                        if (a >= 255) *dstRow = sc;
                        else *dstRow = blendARGB32(*dstRow, sc, a);
                    }
                }
            }
            return;
        }

        if (hasAlphaBuf) {
            if (!image->colorMode && image->blendRG != nullptr) {
                for (int v = v0; v < v1; v++) {
                    const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                    const uint32_t *biasRGRow = image->blendRG + (sy + v) * imgW + srcX;
                    const uint16_t *biasBRow = image->blendB + (sy + v) * imgW + srcX;
                    const uint8_t *aRow = image->alpha + (sy + v) * imgW + srcX;
                    uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                    for (int u = 0; u < count; u++, srcRow++, aRow++, biasRGRow++, biasBRow++, dstRow++) {
                        uint32_t a = *aRow;
                        if (a == 0) continue;
                        if (a >= 255) { *dstRow = (uint16_t)(*srcRow | 0x8000); continue; }
                        uint32_t dv = *dstRow;
                        uint32_t ia = 256u - a;
                        uint32_t dstRG = (dv & 0x1Fu) | ((dv << 11) & 0x001F0000u);
                        uint32_t rg = dstRG * ia + *biasRGRow;
                        uint32_t bsum = ((dv >> 10) & 0x1Fu) * ia + *biasBRow;
                        *dstRow = (uint16_t)(((rg >> 8) & 0x1Fu) | ((rg >> 19) & 0x03E0u) |
                                             ((bsum << 2) & 0x7C00u) | 0x8000u);
                    }
                }
            } else if (!image->colorMode) {
                for (int v = v0; v < v1; v++) {
                    const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                    const uint8_t *aRow = image->alpha + (sy + v) * imgW + srcX;
                    uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                    for (int u = 0; u < count; u++, srcRow++, aRow++, dstRow++) {
                        int a = *aRow;
                        if (a == 0) continue;
                        uint16_t c = *srcRow;
                        if (a >= 255) { *dstRow = (uint16_t)(c | 0x8000); continue; }
                        int sr = c & 31, sg = (c >> 5) & 31, sb = (c >> 10) & 31;
                        uint16_t dv = *dstRow;
                        int dr = dv & 31, dg = (dv >> 5) & 31, db = (dv >> 10) & 31;
                        int r = dr + (((sr - dr) * a + 128) >> 8);
                        int g = dg + (((sg - dg) * a + 128) >> 8);
                        int b = db + (((sb - db) * a + 128) >> 8);
                        *dstRow = (uint16_t)(r | (g << 5) | (b << 10) | 0x8000);
                    }
                }
            } else {
                for (int v = v0; v < v1; v++) {
                    const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                    const uint8_t *aRow = image->alpha + (sy + v) * imgW + srcX;
                    uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                    for (int u = 0; u < count; u++, srcRow++, aRow++, dstRow++) {
                        int a = *aRow;
                        if (a == 0) continue;
                        uint16_t c = imageColor(image, *srcRow);
                        if (a >= 255) *dstRow = (uint16_t)(c | 0x8000);
                        else *dstRow = blend555InPlace(*dstRow, c & 31, (c >> 5) & 31, (c >> 10) & 31, a);
                    }
                }
            }
        } else if (image->colorMode) {
            for (int v = v0; v < v1; v++) {
                const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                for (int u = 0; u < count; u++, srcRow++, dstRow++) {
                    uint16_t p = *srcRow;
                    if (p & 0x8000) *dstRow = (uint16_t)(gColorLut[p & 0x7FFF] | 0x8000);
                }
            }
        } else if (image->allOpaque) {
            // Fast opaque copy: unrolled 32-bit stores; direct 32-bit loads/stores when
            // source and destination have matching alignment.
            for (int v = v0; v < v1; v++) {
                const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                int n = count;
                if ((((uintptr_t)srcRow ^ (uintptr_t)dstRow) & 2) == 0) {
                    if (((uintptr_t)dstRow) & 2) {
                        *dstRow++ = (uint16_t)(*srcRow++ | 0x8000);
                        n--;
                    }
                    int words = n >> 1;
                    const uint32_t *s32 = (const uint32_t *)srcRow;
                    uint32_t *d32 = (uint32_t *)dstRow;
                    while (words >= 4) {
                        uint32_t a0 = s32[0] | 0x80008000u;
                        uint32_t a1 = s32[1] | 0x80008000u;
                        uint32_t a2 = s32[2] | 0x80008000u;
                        uint32_t a3 = s32[3] | 0x80008000u;
                        d32[0] = a0; d32[1] = a1; d32[2] = a2; d32[3] = a3;
                        s32 += 4; d32 += 4; words -= 4;
                    }
                    while (words-- > 0) *d32++ = (*s32++) | 0x80008000u;
                    if (n & 1) {
                        const uint16_t *tail = (const uint16_t *)s32;
                        ((uint16_t *)d32)[0] = (uint16_t)(*tail | 0x8000);
                    }
                } else {
                    if (((uintptr_t)dstRow) & 2) {
                        *dstRow++ = (uint16_t)(*srcRow++ | 0x8000);
                        n--;
                    }
                    while (n >= 4) {
                        uint32_t v0 = (uint32_t)srcRow[0] | ((uint32_t)srcRow[1] << 16);
                        uint32_t v1 = (uint32_t)srcRow[2] | ((uint32_t)srcRow[3] << 16);
                        *(uint32_t *)dstRow = v0 | 0x80008000u;
                        *(uint32_t *)(dstRow + 2) = v1 | 0x80008000u;
                        srcRow += 4; dstRow += 4; n -= 4;
                    }
                    while (n >= 2) {
                        uint32_t v32 = (uint32_t)srcRow[0] | ((uint32_t)srcRow[1] << 16);
                        *(uint32_t *)dstRow = v32 | 0x80008000u;
                        srcRow += 2; dstRow += 2; n -= 2;
                    }
                    if (n) *dstRow = (uint16_t)(*srcRow | 0x8000);
                }
            }
        } else {
            // Color-keyed (bit 15) transparency: process 32-bit pixel pairs when possible.
            if (image->opaqueRuns != nullptr) {
                drawColorKeyRuns(image, sy, srcX, count, baseDy, dstX, v0, v1);
            } else {
                for (int v = v0; v < v1; v++) {
                    const uint16_t *srcRow = image->pixels + (sy + v) * imgW + srcX;
                    uint16_t *dstRow = FB_ROW(baseDy + v) + dstX;
                    int n = count;
                    if (((uintptr_t)dstRow) & 2) {
                        uint16_t p = *srcRow;
                        if (p & 0x8000) *dstRow = (uint16_t)(p | 0x8000);
                        srcRow++; dstRow++; n--;
                    }
                    if (n <= 0) continue;
                    if ((((uintptr_t)srcRow ^ (uintptr_t)dstRow) & 2) == 0) {
                        int pairs = n >> 1;
                        while (pairs >= 2) {
                            uint32_t s0 = ((const uint32_t *)srcRow)[0];
                            uint32_t s1 = ((const uint32_t *)srcRow)[1];
                            if ((s0 & 0x80008000u) == 0x80008000u) {
                                *(uint32_t *)dstRow = s0 | 0x80008000u;
                            } else {
                                if (s0 & 0x8000u) dstRow[0] = (uint16_t)(s0 | 0x8000u);
                                if (s0 & 0x80000000u) dstRow[1] = (uint16_t)((s0 >> 16) | 0x8000u);
                            }
                            if ((s1 & 0x80008000u) == 0x80008000u) {
                                *(uint32_t *)(dstRow + 2) = s1 | 0x80008000u;
                            } else {
                                if (s1 & 0x8000u) dstRow[2] = (uint16_t)(s1 | 0x8000u);
                                if (s1 & 0x80000000u) dstRow[3] = (uint16_t)((s1 >> 16) | 0x8000u);
                            }
                            srcRow += 4; dstRow += 4; pairs -= 2;
                        }
                        while (pairs-- > 0) {
                            uint32_t s0 = *(const uint32_t *)srcRow;
                            if ((s0 & 0x80008000u) == 0x80008000u) {
                                *(uint32_t *)dstRow = s0 | 0x80008000u;
                            } else {
                                if (s0 & 0x8000u) dstRow[0] = (uint16_t)(s0 | 0x8000u);
                                if (s0 & 0x80000000u) dstRow[1] = (uint16_t)((s0 >> 16) | 0x8000u);
                            }
                            srcRow += 2; dstRow += 2;
                        }
                    } else {
                        int pairs = n >> 1;
                        while (pairs-- > 0) {
                            uint32_t s0 = (uint32_t)srcRow[0] | ((uint32_t)srcRow[1] << 16);
                            if ((s0 & 0x80008000u) == 0x80008000u) {
                                *(uint32_t *)dstRow = s0 | 0x80008000u;
                            } else {
                                if (s0 & 0x8000u) dstRow[0] = (uint16_t)(s0 | 0x8000u);
                                if (s0 & 0x80000000u) dstRow[1] = (uint16_t)((s0 >> 16) | 0x8000u);
                            }
                            srcRow += 2; dstRow += 2;
                        }
                    }
                    if (n & 1) {
                        uint16_t p = *srcRow;
                        if (p & 0x8000) *dstRow = (uint16_t)(p | 0x8000);
                    }
                }
            }
        }
        return;
    }

    // Generic transform path
    for (int v = 0; v < sh; v++) {
        for (int u = 0; u < sw; u++) {
            int dx, dy;
            transformCoord(transform, u, v, sw, sh, &dx, &dy);
            int px = x + dx, py = y + dy;
            if (px < cX0 || px >= cX1 || py < cY0 || py >= cY1) continue;
            int si = (sy + v) * imgW + (sx + u);
            uint16_t p = image->pixels[si];
            int a;
            if (hasAlphaBuf) a = image->alpha[si];
            else a = (p & 0x8000) ? 255 : 0;
            if (a == 0) continue;
            uint16_t c = imageColor(image, p);
            if (offscreen) {
                uint32_t sc = color555ToARGB(c);
                if (a >= 255) offscreen->argb[py * devW + px] = sc;
                else offscreen->argb[py * devW + px] = blendARGB32(offscreen->argb[py * devW + px], sc, a);
            } else {
                uint16_t *dst = FB_ROW(py) + px;
                if (a >= 255) *dst = (uint16_t)(c | 0x8000);
                else *dst = blend555InPlace(*dst, c & 31, (c >> 5) & 31, (c >> 10) & 31, a);
            }
        }
    }
}

// Fast filled sphere layer for the player ball: four independent elliptical quadrants
// sharing a center, rasterized with a precomputed fixed-point span ratio table.
__attribute__((section(".itcm.text.gfx"), noinline)) void Graphics::fillEllipseQuadrants(
    int cx, int cy, int yOff, int wTR, int wTL, int wBL, int wBR,
    int hTop, int hBot, uint32_t argb) {
    if (offscreen) return;
    int clipL = clipX, clipR = clipX + clipW;
    int clipT = clipY, clipB = clipY + clipH;
    if (clipL >= clipR || clipT >= clipB) return;
    uint16_t c555 = (uint16_t)(rgb888to555((argb >> 16) & 255, (argb >> 8) & 255, argb & 255) | 0x8000);
    int centerX = cx;
    int centerY = cy + yOff;
    int cx2 = 2 * centerX;
    bool sameTop = (wTR == wTL);
    bool sameBot = (wBR == wBL);
    if (hTop > 0 && hTop < 32 && (wTR > 0 || wTL > 0)) {
        const uint16_t *ratioRow = ELLIPSE_RATIO[hTop];
        int ys = centerY - hTop; if (ys < clipT) ys = clipT;
        int ye = centerY - 1; if (ye >= clipB) ye = clipB - 1;
        uint16_t *row = FB_ROW(ys);
        for (int y = ys; y <= ye; y++, row += FB_STRIDE) {
            int t = centerY - y;
            int ratio = ratioRow[t - 1];
            if (sameTop) {
                int d = (wTR * ratio) >> 12;
                if (d > 0) {
                    int xl = (cx2 - d) >> 1;
                    int xr = (cx2 + d - 1) >> 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
            } else {
                if (wTR > 0) {
                    int d = (wTR * ratio) >> 12;
                    int xl = (cx2 - d) >> 1; if (xl < centerX) xl = centerX;
                    int xr = (cx2 + d - 1) >> 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
                if (wTL > 0) {
                    int d = (wTL * ratio) >> 12;
                    int xl = (cx2 - d) >> 1;
                    int xr = (cx2 + d - 1) >> 1; if (xr > centerX - 1) xr = centerX - 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
            }
        }
    }
    if (hBot > 0 && hBot < 32 && (wBL > 0 || wBR > 0)) {
        const uint16_t *ratioRow = ELLIPSE_RATIO[hBot];
        int ys = centerY; if (ys < clipT) ys = clipT;
        int ye = centerY + hBot - 1; if (ye >= clipB) ye = clipB - 1;
        uint16_t *row = FB_ROW(ys);
        for (int y = ys; y <= ye; y++, row += FB_STRIDE) {
            int t = y - centerY + 1;
            int ratio = ratioRow[t - 1];
            if (sameBot) {
                int d = (wBR * ratio) >> 12;
                if (d > 0) {
                    int xl = (cx2 - d) >> 1;
                    int xr = (cx2 + d - 1) >> 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
            } else {
                if (wBR > 0) {
                    int d = (wBR * ratio) >> 12;
                    int xl = (cx2 - d) >> 1; if (xl < centerX) xl = centerX;
                    int xr = (cx2 + d - 1) >> 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
                if (wBL > 0) {
                    int d = (wBL * ratio) >> 12;
                    int xl = (cx2 - d) >> 1;
                    int xr = (cx2 + d - 1) >> 1; if (xr > centerX - 1) xr = centerX - 1;
                    if (xl < clipL) xl = clipL;
                    if (xr >= clipR) xr = clipR - 1;
                    if (xl <= xr) fillSpanMain(row + xl, xr - xl + 1, c555);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

static inline int fontIndex(int fontId) {
    if (fontId == -1) return 0;
    if (fontId == -2) return 1;
    return 2;
}

int gfxFontHeight(int fontId) {
    if (fontId != -1 && fontId != -2 && fontId != -3) return -1;
    return UI_FONT_HEIGHTS[fontIndex(fontId)];
}

int gfxTextWidth(int fontId, const char *s, int off, int len) {
    if (fontId != -1 && fontId != -2 && fontId != -3) return -1;
    const UiGlyph *glyphs = UI_FONT_GLYPHS[fontIndex(fontId)];
    int w = 0;
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[off + i];
        if (c < 32 || c > 126) c = '?';
        w += glyphs[c - 32].advance;
    }
    return w;
}

int gfxTitleFontHeight() { return TITLE_FONT_HEIGHT; }

int gfxTitleTextWidth(const char *s, int off, int len) {
    int w = 0;
    for (int i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[off + i];
        if (c < 32 || c > 126) c = '?';
        w += TITLE_FONT_GLYPHS[c - 32].advance;
    }
    return w;
}

__attribute__((noinline)) void Graphics::drawRegionScaled(const Image *image, int sx, int sy, int sw, int sh, int x, int y, int dw, int dh) {
    if (!image || sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;
    if (offscreen) return;
    int cX0 = clipX, cY0 = clipY, cX1 = clipX + clipW, cY1 = clipY + clipH;
    int imgW = image->width, imgH = image->height;
    int xstep = (sw << 8) / dw;
    int ystep = (sh << 8) / dh;
    int ypos = (sy << 8) - 128 + (ystep >> 1);
    for (int dy = 0; dy < dh; dy++, ypos += ystep) {
        int ty = y + dy;
        if (ty < cY0 || ty >= cY1) continue;
        int y0 = ypos >> 8;
        int fy = ypos & 255;
        if (y0 < 0) { y0 = 0; fy = 0; }
        if (y0 >= imgH - 1) { y0 = imgH - 1; fy = 0; }
        int y1 = y0 + 1;
        if (y1 >= imgH) y1 = imgH - 1;
        int xpos = (sx << 8) - 128 + (xstep >> 1);
        uint16_t *dstRow = FB_ROW(ty);
        for (int dx = 0; dx < dw; dx++, xpos += xstep) {
            int tx = x + dx;
            if (tx < cX0 || tx >= cX1) continue;
            int x0 = xpos >> 8;
            int fx = xpos & 255;
            if (x0 < 0) { x0 = 0; fx = 0; }
            if (x0 >= imgW - 1) { x0 = imgW - 1; fx = 0; }
            int x1 = x0 + 1;
            if (x1 >= imgW) x1 = imgW - 1;
            int w00 = (256 - fx) * (256 - fy);
            int w10 = fx * (256 - fy);
            int w01 = (256 - fx) * fy;
            int w11 = fx * fy;
            int xs[2] = { x0, x1 };
            int ys[2] = { y0, y1 };
            int ws[4] = { w00, w10, w01, w11 };
            int64_t rSum = 0, gSum = 0, bSum = 0, aSum = 0;
            for (int i = 0; i < 4; i++) {
                int a = ws[i];
                if (a == 0) continue;
                int idx = ys[i >> 1] * imgW + xs[i & 1];
                uint16_t p = image->pixels[idx];
                int alpha = image->alpha ? image->alpha[idx] : ((p & 0x8000) ? 255 : 0);
                if (alpha == 0) continue;
                uint16_t c = imageColor(image, p) & 0x7FFF;
                int aw = alpha * a;
                rSum += (int64_t)(c & 31) * aw;
                gSum += (int64_t)((c >> 5) & 31) * aw;
                bSum += (int64_t)((c >> 10) & 31) * aw;
                aSum += aw;
            }
            if (aSum == 0) continue;
            int avgA = (int)(aSum >> 16);
            if (avgA <= 0) continue;
            int cr = (int)((rSum + (aSum >> 1)) / aSum);
            int cg = (int)((gSum + (aSum >> 1)) / aSum);
            int cb = (int)((bSum + (aSum >> 1)) / aSum);
            dstRow[tx] = blendARGBTo555(dstRow[tx], cr, cg, cb, avgA);
        }
    }
}

static inline void titleBlendPx(uint16_t *dst, int sr, int sg, int sb, int a);

void Graphics::drawSubstring(const char *str, int offset, int length, int x, int y, int anchor) {
    if (!str || length <= 0) return;
    int scale = fontScale < 1 ? 1 : fontScale;
    int baseW = gfxTextWidth(fontId, str, offset, length);
    if (baseW < 0) return;
    int w = baseW * scale;
    int fi = fontIndex(fontId);
    const UiGlyph *glyphs = UI_FONT_GLYPHS[fi];
    int h = UI_FONT_HEIGHTS[fi];
    int px = x, py = y;
    if (anchor & G_HCENTER) px -= w / 2;
    else if (anchor & G_RIGHT) px -= w;
    if (anchor & G_VCENTER) py -= (h * scale) / 2;
    else if (anchor & G_BOTTOM) py -= h * scale;
    int sr = (color >> 19) & 31, sg = (color >> 11) & 31, sb = (color >> 3) & 31;
    int cX0 = clipX, cY0 = clipY, cX1 = clipX + clipW, cY1 = clipY + clipH;
    if (offscreen) {
        int cr = (color >> 16) & 255, cg = (color >> 8) & 255, cb = color & 255;
        uint32_t argb = 0xFF000000u | (cr << 16) | (cg << 8) | cb;
        for (int i = 0; i < length; i++) {
            unsigned char ch = (unsigned char)str[offset + i];
            if (ch < 32 || ch > 126) ch = '?';
            const UiGlyph &gl = glyphs[ch - 32];
            int stride = (gl.w + 1) >> 1;
            for (int row = 0; row < gl.h; row++) {
                int yy = py + (gl.yoff + row) * scale;
                if (yy + scale <= cY0 || yy >= cY1) continue;
                const uint8_t *rowBits = UI_FONT_DATA + gl.offset + row * stride;
                for (int bx = 0; bx < stride; bx++) {
                    uint8_t b = rowBits[bx];
                    if (!b) continue;
                    int n0 = b & 15;
                    if (n0 == 0) { /* skip */ } else {
                        int a = (n0 == 15 ? 255 : n0 * 17);
                        int xx = px + (gl.xoff + bx * 2) * scale;
                        for (int dy = 0; dy < scale; dy++) {
                            int y2 = yy + dy;
                            if (y2 < cY0 || y2 >= cY1) continue;
                            uint32_t *dr = offscreen->argb + y2 * devW;
                            for (int dx = 0; dx < scale; dx++) {
                                int x2 = xx + dx;
                                if (x2 < cX0 || x2 >= cX1) continue;
                                if (a >= 255) dr[x2] = argb;
                                else dr[x2] = blendARGB32(dr[x2], argb, a);
                            }
                        }
                    }
                    int n1 = b >> 4;
                    if (n1) {
                        int a = (n1 == 15 ? 255 : n1 * 17);
                        int xx = px + (gl.xoff + bx * 2 + 1) * scale;
                        for (int dy = 0; dy < scale; dy++) {
                            int y2 = yy + dy;
                            if (y2 < cY0 || y2 >= cY1) continue;
                            uint32_t *dr = offscreen->argb + y2 * devW;
                            for (int dx = 0; dx < scale; dx++) {
                                int x2 = xx + dx;
                                if (x2 < cX0 || x2 >= cX1) continue;
                                if (a >= 255) dr[x2] = argb;
                                else dr[x2] = blendARGB32(dr[x2], argb, a);
                            }
                        }
                    }
                }
            }
            px += gl.advance * scale;
        }
        return;
    }
    for (int i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)str[offset + i];
        if (ch < 32 || ch > 126) ch = '?';
        const UiGlyph &gl = glyphs[ch - 32];
        int stride = (gl.w + 1) >> 1;
        for (int row = 0; row < gl.h; row++) {
            int yy = py + (gl.yoff + row) * scale;
            if (yy + scale <= cY0 || yy >= cY1) continue;
            const uint8_t *rowBits = UI_FONT_DATA + gl.offset + row * stride;
            for (int bx = 0; bx < stride; bx++) {
                uint8_t b = rowBits[bx];
                if (!b) continue;
                int baseX = px + (gl.xoff + bx * 2) * scale;
                int n0 = b & 15;
                if (n0) {
                    int a = (n0 == 15 ? 255 : n0 * 17);
                    if (scale == 1) {
                        if (baseX >= cX0 && baseX < cX1) titleBlendPx(FB_ROW(yy) + baseX, sr, sg, sb, a);
                    } else {
                        for (int dy = 0; dy < scale; dy++) {
                            int y2 = yy + dy;
                            if (y2 < cY0 || y2 >= cY1) continue;
                            for (int dx = 0; dx < scale; dx++) {
                                int x2 = baseX + dx;
                                if (x2 < cX0 || x2 >= cX1) continue;
                                titleBlendPx(FB_ROW(y2) + x2, sr, sg, sb, a);
                            }
                        }
                    }
                }
                int n1 = b >> 4;
                if (n1) {
                    int a = (n1 == 15 ? 255 : n1 * 17);
                    int x1 = baseX + scale;
                    if (scale == 1) {
                        if (x1 >= cX0 && x1 < cX1) titleBlendPx(FB_ROW(yy) + x1, sr, sg, sb, a);
                    } else {
                        for (int dy = 0; dy < scale; dy++) {
                            int y2 = yy + dy;
                            if (y2 < cY0 || y2 >= cY1) continue;
                            for (int dx = 0; dx < scale; dx++) {
                                int x2 = x1 + dx;
                                if (x2 < cX0 || x2 >= cX1) continue;
                                titleBlendPx(FB_ROW(y2) + x2, sr, sg, sb, a);
                            }
                        }
                    }
                }
            }
        }
        px += gl.advance * scale;
    }
}

void Graphics::drawString(const char *str, int x, int y, int anchor) {
    if (!str) return;
    int len = (int)strlen(str);
    drawSubstring(str, 0, len, x, y, anchor);
}

static inline void titleBlendPx(uint16_t *dst, int sr, int sg, int sb, int a) {
    if (a <= 0) return;
    if (a >= 255) { *dst = (uint16_t)(sr | (sg << 5) | (sb << 10) | 0x8000); return; }
    uint16_t d = *dst;
    int ia = 256 - a;
    int r = ((d & 31) * ia + sr * a + 128) >> 8;
    int g = (((d >> 5) & 31) * ia + sg * a + 128) >> 8;
    int b = (((d >> 10) & 31) * ia + sb * a + 128) >> 8;
    *dst = (uint16_t)(r | (g << 5) | (b << 10) | 0x8000);
}

static void titleDrawGlyphs(const char *str, int length, int px, int py,
                            int sr, int sg, int sb,
                            int cX0, int cY0, int cX1, int cY1) {
    for (int i = 0; i < length; i++) {
        unsigned char ch = (unsigned char)str[i];
        if (ch < 32 || ch > 126) ch = '?';
        const TitleGlyph &gl = TITLE_FONT_GLYPHS[ch - 32];
        int stride = (gl.w + 1) >> 1;
        for (int row = 0; row < gl.h; row++) {
            int yy = py + gl.yoff + row;
            if (yy < cY0 || yy >= cY1) continue;
            const uint8_t *rowBits = TITLE_FONT_DATA + gl.offset + row * stride;
            for (int bx = 0; bx < stride; bx++) {
                uint8_t b = rowBits[bx];
                if (!b) continue;
                int xx = px + gl.xoff + bx * 2;
                int n0 = b & 15;
                if (n0) {
                    int x0 = xx;
                    if (x0 >= cX0 && x0 < cX1) {
                        int a = (n0 == 15 ? 255 : n0 * 17);
                        titleBlendPx(FB_ROW(yy) + x0, sr, sg, sb, a);
                    }
                }
                int n1 = b >> 4;
                if (n1) {
                    int x1 = xx + 1;
                    if (x1 >= cX0 && x1 < cX1) {
                        int a = (n1 == 15 ? 255 : n1 * 17);
                        titleBlendPx(FB_ROW(yy) + x1, sr, sg, sb, a);
                    }
                }
            }
        }
        px += gl.advance;
    }
}

void Graphics::drawTitleString(const char *str, int length, int x, int y, uint32_t color, uint32_t shadowColor) {
    if (!str || length <= 0 || offscreen) return;
    int cX0 = clipX, cY0 = clipY, cX1 = clipX + clipW, cY1 = clipY + clipH;
    int hr = (shadowColor >> 19) & 31, hg = (shadowColor >> 11) & 31, hb = (shadowColor >> 3) & 31;
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            if (ox == 0 && oy == 0) continue;
            titleDrawGlyphs(str, length, x + ox, y + oy, hr, hg, hb, cX0, cY0, cX1, cY1);
        }
    }
    int sr = (color >> 19) & 31, sg = (color >> 11) & 31, sb = (color >> 3) & 31;
    titleDrawGlyphs(str, length, x, y, sr, sg, sb, cX0, cY0, cX1, cY1);
}
