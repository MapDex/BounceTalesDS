#include "game.h"
#include "gfx_tables.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Platform callbacks (implemented in main.cpp / audio.cpp)
extern void platPlayMusic(int resId, int loopCount);
extern void platStopMusic();
void updateDsScreen();

uint32_t gSysTimeMs = 0;

// ---------------------------------------------------------------------------
// Static definitions GameRuntime
// ---------------------------------------------------------------------------
bool GameRuntime::gameThreadStarted = false;
bool GameRuntime::reqSystemGamePause = false;
bool GameRuntime::gameIsLoading = false;
bool GameRuntime::reqClose = false;
int GameRuntime::maxUpdateDelta = 500;
int GameRuntime::updatesPerDraw = 1;
int GameRuntime::updateDelta = 0;
int GameRuntime::frameDeltaMs = 0;
static uint32_t sLogicAccThirdMs = 0;
static uint32_t sLogicPhase = 0;
uint32_t GameRuntime::currentTimeMs = 0;
uint32_t GameRuntime::lastUpdateTimestamp = 0;
int GameRuntime::currentWidth = 240;
int GameRuntime::currentHeight = FB_HEIGHT;
Graphics *GameRuntime::mGraphics = nullptr;
Graphics *GameRuntime::lastGraphics = nullptr;
int GameRuntime::paintMode = 0;
int GameRuntime::textShadowType = 0;
int GameRuntime::currentFont = -1;
int GameRuntime::nextDrawTransform = -1;
int GameRuntime::textColors[2] = {0, 0};
bool GameRuntime::isGamePaintEnabled = true;
std::string GameRuntime::reqSoftkeyTexts[3];
bool GameRuntime::reqSoftkeyHasText[3] = {false, false, false};
std::string GameRuntime::softkeyTexts[3];
bool GameRuntime::softkeyHasText[3] = {false, false, false};
int GameRuntime::softkeyUITypes[3] = {0, 0, 0};
bool GameRuntime::isResourceLoaded[64];
bool GameRuntime::resourceQueued[64];
uint8_t *GameRuntime::loadedResourceData[64];
int GameRuntime::resLoadQueue[40];
int GameRuntime::resLoadQueueSize = 0;
int GameRuntime::resUnloadQueue[40];
int GameRuntime::resUnloadQueueSize = 0;
int GameRuntime::sceneLoaderQueue[40];
int GameRuntime::sceneLoadQueueSize = 0;
int GameRuntime::residentResMap[2][8] = {
    {28, 29, 30, 31, 32, 33, 34, 35},
    {7, 0, 0, 0, 0, 0, 0, 0}
};
int GameRuntime::residentResMapCount[2] = {8, 1};
bool GameRuntime::hasResidentMap = true;
uint8_t *GameRuntime::imageMaps2Data = nullptr;
int GameRuntime::keyQueue[20];
int GameRuntime::keyQueueSize = 0;
int GameRuntime::buttonsDown = 0;
int GameRuntime::buttonsHit = 0;
int GameRuntime::buttonsHeld = 0;
int GameRuntime::controlMode = 1;
bool GameRuntime::disableHID = false;
int GameRuntime::systemEventQueue[20];
int GameRuntime::systemEventQueueSize = 0;
int GameRuntime::musicEnabled = 1;
int GameRuntime::musicIdCurrent = -1;
int GameRuntime::musicIdQueuedAfterSysUnpause = -1;
int GameRuntime::musicMasterVolume = 60;
BounceGame *GameRuntime::mBounceGame = nullptr;
bool GameRuntime::midletIsPaused = false;
bool GameRuntime::gameStartedAt = false;

// Raw data loaded from NitroFS
static uint8_t sLayouts[3 * 86];
static uint8_t *sLevels[16] = {};
static int sLevelLens[16] = {};
static uint32_t sLevelOffsets[16] = {};
static uint8_t *sLevelPool = nullptr;

static Graphics sMainGraphics;
static Image *sImageResources[46] = {};
static bool sImagesBound = false;

static bool readFileAll(const char *path, uint8_t **outData, int *outLen) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)len);
    if (!buf) { fclose(f); return false; }
    if (fread(buf, 1, (size_t)len, f) != (size_t)len) { fclose(f); free(buf); return false; }
    fclose(f);
    *outData = buf;
    *outLen = (int)len;
    return true;
}

const uint8_t *getRawLayoutData(int index, int *outLen) {
    if (index < 0 || index >= 3) { if (outLen) *outLen = 0; return nullptr; }
    if (outLen) *outLen = 86;
    return sLayouts + index * 86;
}

const uint8_t *getRawLevelData(int index, int *outLen) {
    if (index < 0 || index >= 16) { if (outLen) *outLen = 0; return nullptr; }
    if (outLen) *outLen = sLevelLens[index];
    return sLevels[index];
}

const uint8_t *getRawGfxData(int *outLen) { if (outLen) *outLen = 0; return nullptr; }

static void bindImages() {
    if (sImagesBound) return;
    for (int i = 0; i < 46; i++) sImageResources[i] = const_cast<Image *>(&gImages[i]);
    sImagesBound = true;
}

void GameRuntime::setupResources() {
    // Load layouts
    uint8_t *tmp = nullptr; int len = 0;
    if (readFileAll("nitro:/layouts.bin", &tmp, &len)) {
        memcpy(sLayouts, tmp, len < (int)sizeof(sLayouts) ? len : (int)sizeof(sLayouts));
        free(tmp);
    }
    // Load all levels into one contiguous pool
    int total = 0;
    int lens[16] = {};
    for (int i = 0; i < 16; i++) {
        char path[64];
        snprintf(path, sizeof(path), "nitro:/levels/level_%02d.rlef", i);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long l = ftell(f);
        fseek(f, 0, SEEK_SET);
        lens[i] = (int)l;
        total += (int)l;
        fclose(f);
    }
    sLevelPool = (uint8_t *)malloc((size_t)total);
    int off = 0;
    for (int i = 0; i < 16; i++) {
        char path[64];
        snprintf(path, sizeof(path), "nitro:/levels/level_%02d.rlef", i);
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        size_t got = fread(sLevelPool + off, 1, (size_t)lens[i], f);
        fclose(f);
        sLevelOffsets[i] = (uint32_t)off;
        sLevels[i] = sLevelPool + off;
        sLevelLens[i] = lens[i];
        off += lens[i];
        (void)got;
    }
    bindImages();
    memset(isResourceLoaded, 0, sizeof(isResourceLoaded));
    memset(resourceQueued, 0, sizeof(resourceQueued));
    resLoadQueueSize = resUnloadQueueSize = sceneLoadQueueSize = 0;
}

void GameRuntime::init() {
    resetGlobalState();
    bindImages();
    currentWidth = SCREEN_W;
    currentHeight = FB_HEIGHT;
    maxUpdateDelta = 500;
    updatesPerDraw = 1;
    updateDelta = 0;
    frameDeltaMs = 0;
    sLogicAccThirdMs = 0;
    sLogicPhase = 0;
    lastUpdateTimestamp = 0;
    currentTimeMs = 0;
    paintMode = 0;
    isGamePaintEnabled = true;
    musicEnabled = 1;
    musicIdCurrent = -1;
    musicIdQueuedAfterSysUnpause = -1;
    sMainGraphics.resetMain();
    mGraphics = &sMainGraphics;
    lastGraphics = &sMainGraphics;
    resetSoftkeys();
    resetHID();
    systemEventQueueSize = 0;
    sceneLoadQueueSize = 0;
    resLoadQueueSize = 0;
    resUnloadQueueSize = 0;
    memset(isResourceLoaded, 0, sizeof(isResourceLoaded));
    mBounceGame = new BounceGame();
    mBounceGame->onSystemEvent(SYSTEM_EVENT_START);
    processResourceLoad();
    // process initial scene queue (ENTRYPOINT -> INIT -> LOAD_SAVE_DATA ...)
    updateGameLoad();
}

void GameRuntime::resetGlobalState() {
    textShadowType = 0;
    currentFont = -1;
    nextDrawTransform = -1;
    resetHID();
    gameThreadStarted = false;
    reqClose = false;
}

bool GameRuntime::getAppFlag(const char *name) {
    (void)name;
    return false;
}

void GameRuntime::quit() { reqClose = true; }

void GameRuntime::setGraphics(Graphics *g) {
    if (g == nullptr) g = lastGraphics;
    mGraphics = g;
}

bool GameRuntime::setChildClip(int x, int y, int width, int height, int *oldClipDest) {
    int clipX = mGraphics->getClipX();
    int clipY = mGraphics->getClipY();
    int clipW = mGraphics->getClipWidth();
    int clipH = mGraphics->getClipHeight();
    oldClipDest[0] = clipX; oldClipDest[1] = clipY; oldClipDest[2] = clipW; oldClipDest[3] = clipH;
    int newWidth, newHeight;
    if (x < clipX) { newWidth = width - (clipX - x); x = clipX; } else newWidth = width;
    if (y < clipY) { newHeight = height - (clipY - y); y = clipY; } else newHeight = height;
    if (x + newWidth > clipX + clipW) newWidth = (clipX + clipW) - x;
    if (y + newHeight > clipY + clipH) newHeight = (clipY + clipH) - y;
    if (newWidth <= 0 || newHeight <= 0) return false;
    mGraphics->setClip(x, y, newWidth, newHeight);
    return true;
}

int GameRuntime::getFontHeight(int fontId) {
    return gfxFontHeight(fontId);
}

void GameRuntime::setTextStyle(int font, int shadowType) {
    currentFont = font;
    textShadowType = shadowType;
    textColors[0] = 0;
}

void GameRuntime::setTextColor(int colorType, int colorValue) {
    if (colorType >= 0 && colorType < 2) textColors[colorType] = colorValue;
}

int GameRuntime::getStrRenderWidth(int fontId, const char *str, int off, int len) {
    return gfxTextWidth(fontId, str, off, len);
}

int GameRuntime::getStrRenderWidth(int fontId, const std::string& str, int off, int len) {
    return gfxTextWidth(fontId, str.c_str(), off, len);
}

PreparedLines GameRuntime::prepareStringLines(const std::string& str, int maxWidth, int fontId, bool b, int n3, int n4, bool dynamicWidth) {
    static const char splittable[3] = { '\n', ' ', '-' };
    PreparedLines out;
    std::vector<std::string>& lines = out.lines;
    int lineCount = 0, n6 = 0, max = n3, n7 = 0;
    const int length = (int)str.size();
    int strPos = 0;
    const int fh = getFontHeight(fontId);
    while (strPos < length) {
        bool b3 = b && fh * lineCount < n4;
        int n8;
        if (b3) { n8 = maxWidth - n3; ++n6; } else n8 = maxWidth;
        if (n8 < 1) n8 = 1;
        int n9 = 0;
        int n10 = strPos;
        int n11 = length;
        while (strPos < length) {
            int n12 = length;
            int j = strPos;
            while (j < length) {
                int n13;
                for (n13 = 0; n13 < 3 && str[j] != splittable[n13]; ++n13) {}
                if (n13 < 3) {
                    n12 = j;
                    if (str[n12] == '-') ++n12;
                    break;
                } else {
                    ++j;
                }
            }
            if (getStrRenderWidth(fontId, str, n10, n12 - n10) < n8) {
                n11 = n12;
                strPos = n12;
                ++n9;
                if (n11 < length && str[n11] == '\n') break;
                while (strPos < length) {
                    int n14;
                    for (n14 = 0; n14 < 3 && str[strPos] != splittable[n14]; ++n14) {}
                    if (n14 >= 3 || str[strPos] == '-' || str[strPos] == '\n') break;
                    ++strPos;
                }
            } else {
                if (n9 == 0) {
                    int n15;
                    for (n15 = n10; n15 < length && getStrRenderWidth(fontId, str, n10, n15 - n10 + 1) < n8; ++n15) {}
                    if (n15 == n10) n15 = n10 + 1;
                    n11 = n15;
                    strPos = n15;
                    break;
                }
                break;
            }
        }
        if (n11 < n10) n11 = n10;
        int a = getStrRenderWidth(fontId, str, n10, n11 - n10);
        if (b3) { max = (a + n3 > max) ? a + n3 : max; n7 = (a + n3 > n7) ? a + n3 : n7; }
        else { n7 = (a > n7) ? a : n7; }
        lines.push_back(str.substr(n10, n11 - n10));
        ++lineCount;
        if (strPos < length && str[strPos] == '\n') ++strPos;
        if (strPos == n10) { // safety against pathological input
            ++strPos;
        }
    }
    out.lineCount = lineCount;
    out.indentedLines = n6;
    out.maxContent = max;
    out.blockWidth = dynamicWidth ? n7 : maxWidth;
    out.blockHeight = b ? ((lineCount * fh > n4) ? lineCount * fh : n4) : (lineCount * fh + n4);
    return out;
}

void GameRuntime::drawText(const char *str, int length, int xpos, int ypos, int flags) {
    drawTextScaled(str, length, xpos, ypos, flags, 1);
}

void GameRuntime::drawTextScaled(const char *str, int length, int xpos, int ypos, int flags, int scale) {
    if (!str) return;
    if (scale < 1) scale = 1;
    int fontIndex;
    switch (currentFont) {
        case -1: fontIndex = 0; break;
        case -2: fontIndex = 1; break;
        case -3: fontIndex = 2; break;
        default: return;
    }
    (void)fontIndex;
    int anchor;
    if ((flags & 2) == 2) {
        anchor = (flags & ~2) | 16;
        ypos -= (getFontHeight(currentFont) * scale) / 2;
    } else {
        anchor = flags;
    }
    mGraphics->setFont(currentFont);
    mGraphics->setFontScale(scale);
    if (textShadowType != 1) {
        mGraphics->setColor((uint32_t)textColors[1]);
        switch (textShadowType) {
            case 2:
                mGraphics->drawSubstring(str, 0, length, xpos + scale, ypos + scale, anchor);
                break;
            case 3:
                for (int oy = -1; oy <= 1; oy++) {
                    for (int ox = -1; ox <= 1; ox++) {
                        if (ox == 0 && oy == 0) continue;
                        mGraphics->drawSubstring(str, 0, length,
                            xpos + ox * scale, ypos + oy * scale, anchor);
                    }
                }
                break;
        }
    }
    mGraphics->setColor((uint32_t)textColors[0]);
    mGraphics->drawSubstring(str, 0, length, xpos, ypos, anchor);
    mGraphics->setFontScale(1);
}

// ---------------------------------------------------------------------------
// Image resources
// ---------------------------------------------------------------------------
int GameRuntime::getImgResIdx(int imgMapIdx) {
    if (imgMapIdx == -1 || imgMapIdx < -1) return -1;
    if (imgMapIdx < 326) {
        int img = IMG_MAPS[imgMapIdx].img;
        if (img < 0 || img >= 46) return -1;
        return img;
    }
    int idx = imgMapIdx - 326;
    if (idx >= 214) return -1;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type != 0) return -1;
    int img = e.params[6];
    if (img < 0 || img >= 46) return -1;
    return img;
}

Image *GameRuntime::getImageResource(int i) {
    int d = getImgResIdx(i);
    return d >= 0 ? sImageResources[d] : nullptr;
}

int GameRuntime::getImageMapParam(int mapId, int paramId) {
    if (paramId < 0 || paramId > 6) return 0;
    if (mapId < 0) return -1;
    if (mapId < 326) {
        const ImgMapDef &m = IMG_MAPS[mapId];
        switch (paramId) {
            case 0: return m.w;
            case 1: return m.h;
            case 2: return m.ox;
            case 3: return m.oy;
            case 4: return m.ax;
            case 5: return m.ay;
            case 6: return m.img;
        }
    }
    int idx = mapId - 326;
    if (idx >= 214) return 0;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type == 0) return e.params[paramId];
    if (paramId < 5) return e.params[paramId];
    return 0;
}

short GameRuntime::getShortFromByteArray(const uint8_t *arr, int offset) {
    return (short)((arr[offset] << 8) | (arr[offset + 1] & 255));
}

int GameRuntime::getIntFromByteArray(const uint8_t *arr, int offset) {
    return (int)(((uint32_t)arr[offset] << 24) | ((uint32_t)arr[offset + 1] << 16) |
                 ((uint32_t)arr[offset + 2] << 8) | (uint32_t)arr[offset + 3]);
}

__attribute__((section(".itcm.text.runtime"), noinline)) void GameRuntime::drawAnimatedImageRes(int xpos, int ypos, int imageId, int anmFrame) {
    drawImageRes(xpos, ypos, getImageIdAfterAnimation(imageId, anmFrame));
}

int GameRuntime::getImageIdAfterAnimation(int imageId, int frame) {
    int idx = imageId - 326;
    if (idx < 0 || idx >= 214) return imageId;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type != 2 || e.count == 0) return imageId;
    if (frame < 0) frame = 0;
    if (frame >= e.count) frame = frame % e.count;
    return EXT_FRAMES[e.frameOff + frame];
}

int GameRuntime::getCompoundSpriteParamEx(int imgMapId, int paramIndex) {
    int idx = imgMapId - 326;
    if (idx < 0 || idx >= 214) return 0;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type != 1 || paramIndex < 0 || paramIndex >= e.extraCount) return 0;
    return (int)EXT_EXTRAS[e.extraOff + paramIndex];
}

int GameRuntime::getImageAnimationFrameCount(int imageId) {
    int idx = imageId - 326;
    if (idx < 0 || idx >= 214) return 1;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type != 2 || e.count == 0) return 1;
    return e.count;
}

int gNegLog[8];
unsigned int gNegRet[8];
int gNegCount = 0;

__attribute__((section(".itcm.text.runtime"), noinline)) void GameRuntime::drawImageRes(int xpos, int ypos, int mapId) {
    if (mapId < 0) {
        if (gNegCount < 8) {
            gNegLog[gNegCount] = mapId;
            gNegRet[gNegCount] = (unsigned int)__builtin_return_address(0);
            gNegCount++;
        }
        ypos -= 20;
        mGraphics->setColor(0xFFFFFF);
        mGraphics->fillRect(xpos, ypos, 20, 20);
        mGraphics->setColor(0xFF00FF);
        mGraphics->fillRect(xpos, ypos, 10, 10);
        mGraphics->fillRect(xpos + 10, ypos + 10, 10, 10);
        nextDrawTransform = -1;
        return;
    }
    if (mapId < 326) {
        const ImgMapDef &m = IMG_MAPS[mapId];
        int imgId = m.img;
        if (imgId < 0 || imgId >= 46 || !sImageResources[imgId]) { nextDrawTransform = -1; return; }
        int drawX = xpos - m.ox;
        int drawY = ypos - m.oy;
        if (m.w > 0 && m.h > 0) {
            int transform = (nextDrawTransform != -1) ? nextDrawTransform : TRANS_NONE;
            nextDrawTransform = -1;
            mGraphics->drawRegion(sImageResources[imgId], m.ax, m.ay, m.w, m.h, transform, drawX, drawY, G_TOP | G_LEFT);
        }
        return;
    }
    int idx = mapId - 326;
    if (idx < 0 || idx >= 214) return;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type == 0) {
        int w = e.params[0], h = e.params[1], ox = e.params[2], oy = e.params[3];
        int ax = e.params[4], ay = e.params[5], imgId = e.params[6];
        if (imgId < 0 || imgId >= 46 || !sImageResources[imgId]) { nextDrawTransform = -1; return; }
        int drawX = xpos - ox;
        int drawY = ypos - oy;
        if (w > 0 && h > 0) {
            int transform = (nextDrawTransform != -1) ? nextDrawTransform : TRANS_NONE;
            nextDrawTransform = -1;
            mGraphics->drawRegion(sImageResources[imgId], ax, ay, w, h, transform, drawX, drawY, G_TOP | G_LEFT);
        }
    } else if (e.type == 1) {
        int count = e.count;
        const int16_t *subs = EXT_SUBS + (int)e.subOff * 3;
        for (int i = 0; i < count; i++) {
            drawImageRes(xpos + subs[i * 3 + 0], ypos + subs[i * 3 + 1], subs[i * 3 + 2]);
        }
    }
}

static inline int scaleFixed(int v, int num, int den) {
    long long p = (long long)v * num;
    return (int)((p >= 0 ? (p + (den >> 1)) : (p - (den >> 1))) / den);
}

static void drawImageResScaledRec(int xpos, int ypos, int mapId, int num, int den) {
    if (mapId < 0) return;
    if (mapId < 326) {
        const ImgMapDef &m = IMG_MAPS[mapId];
        int imgId = m.img;
        if (imgId < 0 || imgId >= 46 || !sImageResources[imgId]) return;
        if (m.w <= 0 || m.h <= 0) return;
        int dw = scaleFixed(m.w, num, den);
        int dh = scaleFixed(m.h, num, den);
        if (dw <= 0 || dh <= 0) return;
        int drawX = xpos - scaleFixed(m.ox, num, den);
        int drawY = ypos - scaleFixed(m.oy, num, den);
        GameRuntime::getGraphicsObj()->drawRegionScaled(sImageResources[imgId], m.ax, m.ay, m.w, m.h, drawX, drawY, dw, dh);
        return;
    }
    int idx = mapId - 326;
    if (idx < 0 || idx >= 214) return;
    const ExtSpriteDef &e = EXT_SPRITES[idx];
    if (e.type == 0) {
        int w = e.params[0], h = e.params[1], ox = e.params[2], oy = e.params[3];
        int imgId = e.params[6];
        if (imgId < 0 || imgId >= 46 || !sImageResources[imgId]) return;
        if (w <= 0 || h <= 0) return;
        int dw = scaleFixed(w, num, den);
        int dh = scaleFixed(h, num, den);
        if (dw <= 0 || dh <= 0) return;
        int drawX = xpos - scaleFixed(ox, num, den);
        int drawY = ypos - scaleFixed(oy, num, den);
        GameRuntime::getGraphicsObj()->drawRegionScaled(sImageResources[imgId], e.params[4], e.params[5], w, h,
                                    drawX, drawY, dw, dh);
    } else if (e.type == 1) {
        const int16_t *subs = EXT_SUBS + (int)e.subOff * 3;
        for (int i = 0; i < e.count; i++) {
            int dx = scaleFixed(subs[i * 3], num, den);
            int dy = scaleFixed(subs[i * 3 + 1], num, den);
            drawImageResScaledRec(xpos + dx, ypos + dy, subs[i * 3 + 2], num, den);
        }
    }
}

void GameRuntime::drawImageResScaled(int xpos, int ypos, int mapId, int num, int den) {
    if (num <= 0 || den <= 0) return;
    drawImageResScaledRec(xpos, ypos, mapId, num, den);
}

void GameRuntime::drawImageResAnchored(int x, int y, int mapId, int anchor) {
    int adjustX = x + getImageMapParam(mapId, 2);
    int adjustY = getImageMapParam(mapId, 3) + y;
    if ((anchor & G_HCENTER) != 0) adjustX -= getImageMapParam(mapId, 0) / 2;
    if ((anchor & G_RIGHT) != 0) adjustX -= getImageMapParam(mapId, 0);
    if ((anchor & G_VCENTER) != 0) adjustY -= getImageMapParam(mapId, 1) / 2;
    if ((anchor & G_BOTTOM) != 0) adjustY -= getImageMapParam(mapId, 1);
    drawImageRes(adjustX, adjustY, mapId);
}

void GameRuntime::drawImageResTransformed(int x, int y, int mapId, int anchor, int transform) {
    nextDrawTransform = transform;
    drawImageResAnchored(x, y, mapId, anchor);
}

void GameRuntime::replaceImageResource(int imageId, Image *image) {
    int d = getImgResIdx(imageId);
    if (d >= 0 && d < 46) sImageResources[d] = image;
}

// ---------------------------------------------------------------------------
// Save data (platform callbacks in main.cpp)
// ---------------------------------------------------------------------------
extern bool platLoadSave(uint8_t *out, int maxLen, int *outLen);
extern bool platStoreSave(const uint8_t *data, int len);

uint8_t *GameRuntime::loadFromRecordStore(const char *tag, int *outLen) {
    (void)tag;
    static uint8_t saveBuf[256];
    int len = 0;
    if (!platLoadSave(saveBuf, sizeof(saveBuf), &len) || len < 2) return nullptr;
    if (saveBuf[0] != 1 || saveBuf[1] != 14) return nullptr;
    static uint8_t result[256];
    int n = len - 2;
    memcpy(result, saveBuf + 2, n);
    if (outLen) *outLen = n;
    return result;
}

void GameRuntime::saveToRecordStore(const char *tag, const uint8_t *rawData, int len) {
    (void)tag;
    uint8_t buf[260];
    buf[0] = 1;
    buf[1] = 14;
    if (len > 256) len = 256;
    memcpy(buf + 2, rawData, len);
    platStoreSave(buf, len + 2);
}

// ---------------------------------------------------------------------------
// Softkeys / screen orientation
// ---------------------------------------------------------------------------
void GameRuntime::startLoadScene(int sceneId) {
    if (sceneLoadQueueSize < 40) {
        sceneLoaderQueue[sceneLoadQueueSize++] = sceneId;
    }
}

bool GameRuntime::isScreenLandscape() {
    int o = getScreenOrientationFromSoftkeys();
    return o == SCREEN_ORIENTATION_RLANDSCAPE || o == SCREEN_ORIENTATION_LANDSCAPE;
}

void GameRuntime::setSoftkey(int softkey, const char *text, int type) {
    if (softkey < 0 || softkey > 2) return;
    if (text) {
        reqSoftkeyTexts[softkey] = text;
        reqSoftkeyHasText[softkey] = true;
    } else {
        reqSoftkeyTexts[softkey].clear();
        reqSoftkeyHasText[softkey] = false;
    }
    softkeyUITypes[softkey] = type;
}

void GameRuntime::resetSoftkeys() {
    for (int i = 0; i < 3; i++) setSoftkey(i, nullptr, -1);
}

void GameRuntime::setBacklight(bool isOn) { (void)isOn; }

bool GameRuntime::isScreenPortrait() {
    int o = getScreenOrientationFromSoftkeys();
    return o == SCREEN_ORIENTATION_RPORTRAIT || o == SCREEN_ORIENTATION_PORTRAIT;
}

int GameRuntime::getSoftkeyBarWidth() {
    return getScreenOrientationFromSoftkeys() != SCREEN_ORIENTATION_UNKNOWN ? -1 : 0;
}

int GameRuntime::getSoftkeyBarHeight() {
    if (getScreenOrientationFromSoftkeys() != SCREEN_ORIENTATION_UNKNOWN) {
        return BounceGame::getSoftkeyBarSize();
    }
    return 0;
}

int GameRuntime::getSoftkeyScreenAnchor(int softkey) {
    switch (softkey) {
        case SOFTKEY_CENTER: return G_BOTTOM | G_HCENTER;
        case SOFTKEY_RIGHT: return G_BOTTOM | G_RIGHT;
        case SOFTKEY_LEFT: return G_BOTTOM | G_LEFT;
        default: return -1;
    }
}

int GameRuntime::getScreenOrientationFromSoftkeys() {
    const int VERT = G_BASELINE | G_TOP | G_BOTTOM | G_VCENTER;
    const int HORIZ = G_LEFT | G_RIGHT | G_HCENTER;
    int c = getSoftkeyScreenAnchor(SOFTKEY_CENTER);
    int r = getSoftkeyScreenAnchor(SOFTKEY_RIGHT);
    if ((c & VERT) == (r & VERT)) {
        return (c & G_BOTTOM) != 0 ? SCREEN_ORIENTATION_PORTRAIT : SCREEN_ORIENTATION_RPORTRAIT;
    }
    if ((c & HORIZ) == (r & HORIZ)) {
        return (c & G_LEFT) != 0 ? SCREEN_ORIENTATION_RLANDSCAPE : SCREEN_ORIENTATION_LANDSCAPE;
    }
    return SCREEN_ORIENTATION_UNKNOWN;
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------
void GameRuntime::playMusic(int id, int loopCount) {
    if (reqSystemGamePause) {
        if (loopCount == -1) musicIdQueuedAfterSysUnpause = id;
        else musicIdQueuedAfterSysUnpause = -1;
        return;
    }
    musicIdQueuedAfterSysUnpause = -1;
    if (id >= 0) {
        stopMusic();
        if (musicEnabled) {
            if (loopCount == -1) musicIdCurrent = id;
            platPlayMusic(id, loopCount);
        }
    }
}

void GameRuntime::stopMusic() {
    musicIdQueuedAfterSysUnpause = -1;
    if (musicEnabled) {
        platStopMusic();
        musicIdCurrent = -1;
    }
}

bool GameRuntime::isMusicEnabled() { return musicEnabled; }
void GameRuntime::setMusicEnabled(bool enabled) { musicEnabled = enabled ? 1 : 0; }

// ---------------------------------------------------------------------------
// HID input
// ---------------------------------------------------------------------------
void GameRuntime::initHID(int mode) {
    buttonsDown = 0;
    controlMode = mode;
}

void GameRuntime::resetHID() {
    buttonsDown = 0;
    buttonsHeld = 0;
    buttonsHit = 0;
    keyQueueSize = 0;
    disableHID = true;
}

void GameRuntime::onKeyEvent(int keyId, int flags) {
    if (disableHID || !isGamePaintEnabled) return;
    if (controlMode == CONTROL_MODE_GAME) {
        switch (keyId) {
            case KEY_NUM5: keyId = KEY_SOFTKEY_MIDDLE; break;
            case KEY_NUM2: keyId = KC_UP; break;
            case KEY_NUM8: keyId = KC_DOWN; break;
            case KEY_NUM4: keyId = KC_LEFT; break;
            case KEY_NUM6: keyId = KC_RIGHT; break;
            default: break;
        }
    }
    if (controlMode != CONTROL_MODE_STRINPUT) {
        if ((flags & KEYEVENT_FLAG_PRESS) == KEYEVENT_FLAG_PRESS) {
            if (keyQueueSize < 20) keyQueue[keyQueueSize++] = keyId;
            if (keyId != -1) {
                buttonsDown |= 1 << keyId;
                buttonsHit |= 1 << keyId;
            }
        } else if ((flags & KEYEVENT_FLAG_RELEASE) == KEYEVENT_FLAG_RELEASE && keyId != -1) {
            buttonsDown = (~(1 << keyId)) & buttonsDown;
        }
    }
}

bool GameRuntime::checkButton(int buttonBit) {
    return (buttonsHeld & (1 << buttonBit)) != 0;
}

// ---------------------------------------------------------------------------
// Resource loading
// ---------------------------------------------------------------------------
bool GameRuntime::isGameLoading() {
    return resLoadQueueSize > 0 || resUnloadQueueSize > 0 || sceneLoadQueueSize > 0;
}

uint8_t *GameRuntime::getLoadedResData(int i) {
    if (i >= 36 && i <= 38) return sLayouts + (i - 36) * 86;
    if (i >= 39 && i <= 54) return sLevels[i - 39];
    return nullptr;
}

void GameRuntime::loadResource(int resId) {
    if (resId < 0) return;
    if (!resourceQueued[resId] && resLoadQueueSize < 40) {
        resLoadQueue[resLoadQueueSize++] = resId;
        resourceQueued[resId] = true;
    }
    for (int i = 0; i < resUnloadQueueSize; i++) {
        if (resUnloadQueue[i] == resId) {
            for (int j = i; j + 1 < resUnloadQueueSize; j++) resUnloadQueue[j] = resUnloadQueue[j + 1];
            resUnloadQueueSize--;
            break;
        }
    }
}

void GameRuntime::unloadResource(int resId) {
    if (resId < 0) return;
    bool found = false;
    for (int i = 0; i < resUnloadQueueSize; i++) if (resUnloadQueue[i] == resId) found = true;
    if (!found && resUnloadQueueSize < 40) resUnloadQueue[resUnloadQueueSize++] = resId;
    for (int i = 0; i < resLoadQueueSize; i++) {
        if (resLoadQueue[i] == resId) {
            for (int j = i; j + 1 < resLoadQueueSize; j++) resLoadQueue[j] = resLoadQueue[j + 1];
            resLoadQueueSize--;
            resourceQueued[resId] = false;
            break;
        }
    }
}

void GameRuntime::processResourceLoad() {
    for (int i = 0; i < resLoadQueueSize; i++) {
        int id = resLoadQueue[i];
        if (id >= 0 && id < 64) {
            isResourceLoaded[id] = true;
            resourceQueued[id] = false;
        }
    }
    resLoadQueueSize = 0;
}

void GameRuntime::processResourceUnload() {
    for (int i = 0; i < resUnloadQueueSize; i++) {
        int id = resUnloadQueue[i];
        if (id >= 0 && id < 64) isResourceLoaded[id] = false;
    }
    resUnloadQueueSize = 0;
}

void GameRuntime::loadResidentResSet(int setId) {
    if (setId < 0 || setId >= 2) return;
    for (int i = 0; i < residentResMapCount[setId]; i++) loadResource(residentResMap[setId][i]);
}

bool GameRuntime::isResourceLoadDone(int resId) {
    return resId >= 0 && resId < 64 && isResourceLoaded[resId];
}

void GameRuntime::updateGameLoad() {
    gameIsLoading = true;
    int sceneLoadIdx = 0;
    int eventResult = 0;
    int guard = 0;
    while (sceneLoadIdx < sceneLoadQueueSize || resLoadQueueSize > 0 || resUnloadQueueSize > 0) {
        if (resUnloadQueueSize > 0) processResourceUnload();
        if (resLoadQueueSize > 0) processResourceLoad();
        if (sceneLoadIdx < sceneLoadQueueSize) {
            eventResult = mBounceGame->loadScene(sceneLoaderQueue[sceneLoadIdx], eventResult);
            if (eventResult == 0) sceneLoadIdx++;
        }
        if (++guard > 10000) break;
    }
    gameIsLoading = false;
    sceneLoadQueueSize = 0;
}

// ---------------------------------------------------------------------------
// Paint / update loop
// ---------------------------------------------------------------------------
uint32_t GameRuntime::nowMs() { return gSysTimeMs; }

void GameRuntime::gamePaint() {
    if (paintMode != 0 && mGraphics != nullptr) {
        Graphics *graphics = mGraphics;
        lastGraphics = graphics;
        mGraphics = graphics;
        graphics->setClip(0, 0, currentWidth, currentHeight);
        if (mBounceGame == nullptr) {
            graphics->setColor(0);
            graphics->fillRect(0, 0, currentWidth, currentHeight);
        } else if (isGamePaintEnabled) {
            int paintResult = mBounceGame->paint(0, paintMode);
            while (paintResult != 0) {
                paintResult = mBounceGame->paint(paintResult, paintMode);
            }
        } else {
            return;
        }
        graphics->setClip(0, 0, currentWidth, currentHeight);
        for (int i = 0; i < 3; i++) {
            if (softkeyHasText[i]) {
                int anchor = getSoftkeyScreenAnchor(i);
                int xpos, ypos;
                if ((anchor & G_HCENTER) != 0) xpos = currentWidth >> 1;
                else if ((anchor & G_RIGHT) != 0) xpos = currentWidth - 2;
                else xpos = 2;
                if ((anchor & G_VCENTER) != 0) ypos = currentHeight >> 1;
                else if ((anchor & G_BOTTOM) != 0) ypos = currentHeight - 2;
                else ypos = 2;
                BounceGame::drawSoftkeyUI(softkeyTexts[i], softkeyUITypes[i], xpos, ypos, anchor);
            }
        }
    }
}

void GameRuntime::callGamePaint(int mode) {
    paintMode = mode;
    gamePaint();
    paintMode = 0;
}

void GameRuntime::gameUpdate() {
    // Fixed 60 Hz logic ticks driven by real elapsed time. Rendering may run at a lower
    // frame rate, so run as many fixed ticks as needed to keep the simulation real-time.
    uint32_t now = nowMs();
    int elapsedMs = 0;
    if (lastUpdateTimestamp != 0) {
        int delta = (int)(now - lastUpdateTimestamp);
        if (delta < 0) delta = 0;
        if (delta > 100) delta = 100; // catch-up cap (~6 ticks)
        elapsedMs = delta;
    }
    lastUpdateTimestamp = now;
    disableHID = false;
    const uint32_t TICK_UNITS = 50; // 1000/60 ms represented in 1/3-ms units
    sLogicAccThirdMs += (uint32_t)elapsedMs * 3u;
    if (sLogicAccThirdMs > TICK_UNITS * 6u) sLogicAccThirdMs = TICK_UNITS * 6u;
    while (sLogicAccThirdMs >= TICK_UNITS) {
        sLogicAccThirdMs -= TICK_UNITS;
        // 60 Hz split as 16/17/17 ms (average 16.667 ms) with integer updateDelta.
        updateDelta = ((sLogicPhase % 3u) == 0u) ? 16 : 17;
        sLogicPhase++;
        for (int keyComboIndex = 0; keyComboIndex < keyQueueSize; keyComboIndex++) {
            mBounceGame->handleKeyPress(keyQueue[keyComboIndex]);
            keyQueue[keyComboIndex] = -1;
        }
        keyQueueSize = 0;
        buttonsHeld = buttonsDown | buttonsHit;
        buttonsHit = 0;
        int updateRes = mBounceGame->update(0);
        while (updateRes != 0) updateRes = mBounceGame->update(updateRes);
        if (isGameLoading()) return;
    }
}
