#include <nds.h>
#include "game.h"
#include "gfx_tables.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

// ---------------------------------------------------------------------------
// Static UI background cache (title / book at rest)
// ---------------------------------------------------------------------------
static uint16_t sUiBgCache[FB_HEIGHT * FB_STRIDE] __attribute__((aligned(32)));
static bool sTitleBgValid = false;
static bool sBookBgValid = false;
static int sBookBgKeyLevel = -1;
static int sBookBgKeyHash = 0;

static void uiCacheCopyFromFramebuffer() {
    DC_FlushAll();
    dmaCopyWords(3, gFramebuffer, sUiBgCache, FB_HEIGHT * FB_STRIDE * 2);
}

static void uiCacheCopyToFramebuffer() {
    dmaCopyWords(3, sUiBgCache, gFramebuffer, FB_HEIGHT * FB_STRIDE * 2);
    // Discard stale cached lines of the destination framebuffer so subsequent CPU alpha
    // blending and drawing read the freshly DMA-copied background from RAM.
    DC_InvalidateRange(gFramebuffer, FB_HEIGHT * FB_STRIDE * 2);
}

static int bookCacheKeyHash() {
    int h = 5381;
    for (int i = 0; i < 60; i++) {
        h = ((h << 5) + h) ^ (int)(unsigned short)BounceGame::levelSaveData[i];
    }
    h = ((h << 5) + h) ^ BounceGame::getTotalEggCount();
    return h;
}

// ---------------------------------------------------------------------------
// BounceGame static data
// ---------------------------------------------------------------------------
short BounceGame::SIN_COS_TABLE[360];
const short BounceGame::LEVEL_RESIDS[16] = {
    39, 40, 41, 42, 51, 43, 44, 45, 46, 52, 47, 48, 49, 50, 53, 54
};
const short BounceGame::LEVEL_NAME_MESSAGE_IDS[15] = {
    MSG_LEVEL_MISTY_MORNING, MSG_LEVEL_UNFRIENDLY_FRIENDS, MSG_LEVEL_SEEKING_ANSWERS,
    MSG_LEVEL_BUMPY_CRACKS, MSG_LEVEL_SECRET_STALKWAY, MSG_LEVEL_INTO_THE_MINES,
    MSG_LEVEL_A_GLOOMY_PATH, MSG_LEVEL_RUMBLING_SOUNDS, MSG_LEVEL_TRAPPED_IN_MACHINE,
    MSG_LEVEL_TUNNEL_OF_TREASURES, MSG_LEVEL_WICKED_CIRCUS, MSG_LEVEL_HUNTING_COLOURS,
    MSG_LEVEL_ALMOST_THERE, MSG_LEVEL_FINAL_RIDE, MSG_LEVEL_FANTASTIC_FAIR
};
const short BounceGame::LEVEL_COVER_ART_IMAGE_IDS[15] = {
    359, 363, 364, 365, 328, 366, 367, 368, 369, 329, 370, 360, 361, 362, 330
};
const short BounceGame::LEVEL_EGG_TROPHY_REQUIREMENTS[45] = {
    30, 29, 26, 30, 28, 26, 30, 25, 21, 30, 25, 20, 30, 30, 30,
    30, 28, 25, 30, 28, 22, 30, 27, 20, 30, 27, 24, 30, 30, 30,
    30, 29, 27, 30, 28, 19, 30, 25, 20, 30, 25, 20, 30, 30, 30
};
const short BounceGame::LEVEL_TIMER_TROPHY_REQUIREMENTS[45] = {
    30, 40, 50, 36, 45, 55, 35, 40, 48, 32, 42, 50, 9999, 9999, 9999,
    34, 45, 60, 75, 85, 95, 42, 46, 55, 45, 55, 65, 9999, 9999, 9999,
    45, 50, 58, 60, 70, 80, 48, 54, 60, 24, 34, 44, 9999, 9999, 9999
};
const float BounceGame::EGG_SCORE_MULTIPLIER_BY_LEVEL[15] = {
    0.937f, 0.969f, 0.659f, 0.937f, 1.412f, 0.969f, 2.121f, 1.298f,
    1.298f, 1.011f, 1.298f, 1.921f, 1.298f, 0.712f, 1.195f
};
const int BounceGame::BONUS_LEVEL_INFO[6] = {
    LEVEL_SECRET_STALKWAY, 60, LEVEL_TUNNEL_OF_TREASURES, 200, LEVEL_FANTASTIC_FAIR, 400
};
const int BounceGame::FORME_UNLOCK_LEVELS[2] = {3, 8};
const short BounceGame::NUMBER_FONT_IMAGE_IDS[10] = {90, 91, 92, 93, 94, 95, 96, 97, 98, 99};
const short BounceGame::ALL_PARALLAX_IMAGE_IDS[14] = {388, 373, 145, 313, 265, 157, 174, 55, 345, 243, 78, 317, 176, 267};
short BounceGame::f307i[1] = {388};
short BounceGame::f311j[1] = {251};
short BounceGame::f314k[1] = {252};
short BounceGame::f318l[1] = {0};
short BounceGame::f322m[1] = {373};
short BounceGame::f325n[1] = {161};
short BounceGame::f328o[2] = {159, 160};
short BounceGame::f331p[1] = {0};
short BounceGame::f334q[1] = {352};
short BounceGame::f337r[1] = {113};
short BounceGame::f340s[1] = {114};
short BounceGame::f343t[1] = {353};
const int BounceGame::WIN_PARTICLE_IMAGE_IDS[4] = {420, 426, 402, 408};
const int BounceGame::SPLASH_PARTICLE_IMAGE_IDS[4] = {526, 516, 531, 521};
const int BounceGame::BUBBLE_PARTICLE_IMAGE_IDS[1] = {536};
const int BounceGame::COLOR_MACHINE_DESTROY_PARTICLE_IMAGE_IDS[3] = {390, 414, 396};
const int BounceGame::SUPER_BOUNCE_PARTICLE_IMAGE_IDS[2] = {420, 426};
const int BounceGame::CANNON_PARTICLE_IMAGE_IDS[2] = {390, 420};
const int BounceGame::EGG_COLLECT_PARTICLE_IMAGE_IDS[2] = {420, 426};
const int BounceGame::ENEMY_DEATH_PARTICLE_IMAGE_IDS[3] = {414, 396, 420};
const int BounceGame::AIR_PARTICLE_IMAGE_IDS[2] = {437, 432};
const short BounceGame::TROPHY_IMAGE_IDS[3] = {314, 315, 389};
const int BounceGame::SPLASH_SCREEN_LAYOUT_RESIDS[1] = {0};
const int BounceGame::SPLASH_SCREEN_DURATIONS[1] = {100};
const int BounceGame::SPLASH_BG_COLORS[1] = {0xFFFFFF};
const int BounceGame::SPLASH_IMAGE_IDS[1] = {1};

void BounceGame::generateSinCosTable() {
    int curve = 0;
    int tangent = 57 * 360;
    for (int angle = 0; angle < 360; angle++) {
        int sinv = curve / 57;
        SIN_COS_TABLE[angle] = (short)sinv;
        tangent -= sinv;
        curve += tangent / 57;
    }
}

void BounceGame::initStatics() {
    generateSinCosTable();
    enableCheats = false;
    moreGamesStatus = true;
    moreGamesURL = "";
    cheatComboIndex = 0;
    reqQuit = false;
    reqPlayTitleMusic = false;
    isTextRightToLeft = (StringManager::getMessage(MSG_IS_RTL_RESERVED) == "1");
    selectedLevelId = 0;
    lastSelectedLevelId = 0;
    lastMenuOption = 0;
    exitLevelReturnScene = SCENE_MENU_TITLE;
    bookAnimationTime = 0;
    targetBookAnimationTime = 0;
    hasLoadingProgressBar = false;
    isSuperBounceUnlocked = false;
    levelPaused = false;
    reqReloadFieldMsg = false;
    isBlockingEvent = false;
    isFieldMessageShowing = false;
    fieldMessagePointer = 0;
    hasFieldMessageParam = false;
    for (int i = 0; i < 5; i++) fieldMessageQueue[i] = -1;
    memset(levelSaveData, 0, sizeof(levelSaveData));
    reqCameraSnap = false;
    totalGameTime = 0;
    f240F = 0;
    stolenColorsAnimationCountdown = 0;
    stolenColorsFlashCountdown = 0;
    isFlashToOtherColorMode = false;
    isColorsAreStolen = false;
    renderClipWidth = SCREEN_W;
    renderClipHeight = SCREEN_H;
    mRNG.setSeed((int64_t)GameRuntime::nowMs());
    winParticle.init(20, 0, 0, 0, 0, 35, 4, WIN_PARTICLE_IMAGE_IDS, 4, 1840, -4);
    waterSplashParticle.init(20, 0, -200, 0, 0, 0, 0, SPLASH_PARTICLE_IMAGE_IDS, 4, 800, 7);
    bubbleParticle.init(150, 0, 80, 0, 0, 0, 1, BUBBLE_PARTICLE_IMAGE_IDS, 1, 4000, 7);
    superBounceParticle.init(10, 0, 0, 0, 0, 0, 6, SUPER_BOUNCE_PARTICLE_IMAGE_IDS, 2, 1000, -5);
    cannonParticle.init(10, 0, 0, 0, 0, 30, 2, CANNON_PARTICLE_IMAGE_IDS, 2, 800, -1);
    eggCollectParticle.init(50, 0, 0, 0, 0, 85, 3, EGG_COLLECT_PARTICLE_IMAGE_IDS, 2, 540, -2);
    enemyDeathParticle.init(50, 0, 0, 0, 0, 35, 4, ENEMY_DEATH_PARTICLE_IMAGE_IDS, 3, 1840, -3);
    colorMachineDestroyParticle.init(24, 0, 0, 0, 0, 35, 4, COLOR_MACHINE_DESTROY_PARTICLE_IMAGE_IDS, 3, 2040, -6);
    airTunnelParticle.init(150, 0, 0, 0, 0, 0, 7, AIR_PARTICLE_IMAGE_IDS, 2, 2000, 15);
}

void BounceGame::setBGColor(int rgb, Graphics *graphics) {
    if ((isColorsAreStolen && !isFlashToOtherColorMode) || (!isColorsAreStolen && isFlashToOtherColorMode)) {
        int red = (rgb >> 16) & 255;
        int green = (rgb >> 8) & 255;
        int blue = rgb & 255;
        rgb = (((green + blue) >> 1) << 16) + (((blue + red) >> 1) << 8) + ((red + green) >> 1);
    }
    graphics->setColor((uint32_t)rgb);
}

int BounceGame::drawStylizedNumber(int x, int y, int value, int anchor, bool allowSingleDigit) {
    bool isSingleDigit = value < 10 && allowSingleDigit;
    int drawnWidth = 0;
    int digitIndex = anchor == G_LEFT ? 0 : 1;
    int remainder = value;
    int xOffset = x;
    int newDrawnWidth;
    while (digitIndex < 2) {
        if (remainder == 0) {
            if (digitIndex == 1) {
                GameRuntime::drawImageResAnchored(xOffset, y, NUMBER_FONT_IMAGE_IDS[0], G_TOP | G_RIGHT);
            }
            newDrawnWidth = drawnWidth + GameRuntime::getImageMapParam(NUMBER_FONT_IMAGE_IDS[0], 0);
        } else {
            newDrawnWidth = drawnWidth;
            while (remainder != 0) {
                short imageId = NUMBER_FONT_IMAGE_IDS[remainder % 10];
                if (digitIndex == 1) {
                    GameRuntime::drawImageResAnchored(xOffset - newDrawnWidth, y, imageId, G_TOP | G_RIGHT);
                }
                remainder /= 10;
                newDrawnWidth += GameRuntime::getImageMapParam(imageId, 0);
            }
        }
        if (digitIndex == 0) {
            xOffset += newDrawnWidth;
            newDrawnWidth = 0;
            remainder = value;
        }
        digitIndex++;
        drawnWidth = newDrawnWidth;
    }
    if (!isSingleDigit) return drawnWidth;
    GameRuntime::drawImageResAnchored(xOffset - drawnWidth, y, NUMBER_FONT_IMAGE_IDS[0], G_TOP | G_RIGHT);
    return GameRuntime::getImageMapParam(NUMBER_FONT_IMAGE_IDS[0], 0) + drawnWidth;
}

void BounceGame::drawLevelSelectUI(int x, int y, int levelId, int bottomY, int i5) {
    (void)x; (void)y; (void)bottomY; (void)i5;
    Graphics *grp = GameRuntime::getGraphicsObj();
    int screenCX = GameRuntime::currentWidth >> 1;
    int type = getLevelType(levelId);
    int coverId = LEVEL_COVER_ART_IMAGE_IDS[levelId];
    int coverW = GameRuntime::getImageMapParam(coverId, 0);
    int coverH = GameRuntime::getImageMapParam(coverId, 1);
    int coverOX = GameRuntime::getImageMapParam(coverId, 2);
    int coverOY = GameRuntime::getImageMapParam(coverId, 3);
    if (coverW <= 0) coverW = 126;
    if (coverH <= 0) coverH = 78;
    const int artMaxW = 212, artMaxH = 114;
    int pctW = (artMaxW * 100) / coverW;
    int pctH = (artMaxH * 100) / coverH;
    int pct = pctW < pctH ? pctW : pctH;
    if (pct < 1) pct = 1;
    auto sc = [pct](int v) -> int {
        long long p = (long long)v * pct;
        return (int)((p >= 0 ? (p + 50) : (p - 50)) / 100);
    };
    int scaledW = sc(coverW);
    int scaledH = sc(coverH);
    int leftOff = sc(-coverOX);
    int topOff = sc(-coverOY);
    int artCenterX = screenCX;
    int artCenterY = 258;
    int anchorX = artCenterX - (leftOff + scaledW / 2);
    int anchorY = artCenterY - (topOff + scaledH / 2);

    if (type == 0) GameRuntime::drawImageResScaled(anchorX, anchorY, 8, pct, 100);
    else if (type == 2) GameRuntime::drawImageResScaled(anchorX, anchorY, 380, pct, 100);
    GameRuntime::drawImageResScaled(anchorX, anchorY, coverId, pct, 100);

    // Big chapter title centered in the top screen.
    int titleLineH = gfxTitleFontHeight();
    int titleY1 = 63;
    int titleY2 = titleY1 + titleLineH + 6;
    std::string chapterStr;
    if (isBonusLevel(levelId)) {
        chapterStr = StringManager::getMessage(MSG_UI_CHAPTERNO_BONUS, getLevelChapterNumber(levelId));
    } else {
        chapterStr = StringManager::getMessage(MSG_UI_CHAPTERNO_STD, getLevelChapterNumber(levelId));
    }
    std::string nameStr = StringManager::getMessage(LEVEL_NAME_MESSAGE_IDS[levelId]);
    int tw1 = gfxTitleTextWidth(chapterStr.c_str(), 0, (int)chapterStr.size());
    int tw2 = gfxTitleTextWidth(nameStr.c_str(), 0, (int)nameStr.size());
    grp->drawTitleString(chapterStr.c_str(), (int)chapterStr.size(), screenCX - tw1 / 2, titleY1, 0xFF7800, 0x000000);
    grp->drawTitleString(nameStr.c_str(), (int)nameStr.size(), screenCX - tw2 / 2, titleY2, 0xFF7800, 0x000000);

    const int statsY = 124;
    GameRuntime::setTextStyle(-3, 1);
    GameRuntime::setTextColor(0, 0);
    if (!isLevelUnlocked(levelId)) {
        GameRuntime::drawImageResScaled(anchorX, anchorY, 149, pct, 100);
        if (isBonusLevel(levelId)) {
            int req = 0;
            for (int i = 0; i < 6; i += 2) if (levelId == BONUS_LEVEL_INFO[i]) req = BONUS_LEVEL_INFO[i + 1];
            std::string unlockMsg = StringManager::getMessage(MSG_NEED_COLLECT_COUNT, req);
            int a2 = GameRuntime::getStrRenderWidth(-3, unlockMsg, 0, (int)unlockMsg.size()) + 23 + 5;
            int i8 = screenCX - (a2 >> 1);
            GameRuntime::drawImageResAnchored(i8, statsY, 102, 20);
            GameRuntime::drawText(unlockMsg.c_str(), (int)unlockMsg.size(), i8 + 23 + 5, statsY, 20);
        }
    } else {
        int a3 = GameRuntime::getFontHeight(-3) + 1;
        int a4 = GameRuntime::getFontHeight(-3) + 23 + 3;
        std::string a5 = StringManager::getMessage(MSG_SCORE, std::string("9999"));
        int a6 = GameRuntime::getStrRenderWidth(-3, a5, 0, (int)a5.size());
        int myScore = getLevelLocalHighScore(levelId);
        if (!(myScore > 0)) myScore = 0;
        int i11 = ((screenCX) - (a6 >> 1)) - 6;
        std::string dbl = "00/00";
        int a7 = GameRuntime::getStrRenderWidth(-3, dbl, 0, (int)dbl.size()) + 23 + 11;
        (void)a7;
        std::string a8 = StringManager::getMessage(MSG_SCORE, myScore);
        GameRuntime::drawText(a8.c_str(), (int)a8.size(), i11, statsY, 20);
        if (!isBonusLevel(levelId)) {
            std::string eggStr = std::to_string(getLevelEggCount(levelId)) + "/30";
            GameRuntime::drawImageResAnchored(i11, statsY + a3, 102, 20);
            GameRuntime::drawText(eggStr.c_str(), (int)eggStr.size(), i11 + 23 + 11, statsY + a3 + 11, 6);
        }
        if (wasLevelBeaten(GAME_CLEAR_LEVEL) && !isBonusLevel(levelId)) {
            int d = getCollectionChallengeRank(levelId);
            int i12 = d > -1 ? TROPHY_IMAGE_IDS[d] : d;
            int e = getTimerChallengeRank(levelId);
            int i13 = e > -1 ? TROPHY_IMAGE_IDS[e] : e;
            std::string timer = formatGameTimer(getLevelClearTime(levelId));
            GameRuntime::drawImageResAnchored(i11, statsY + a4, 103, 20);
            GameRuntime::drawText(timer.c_str(), (int)timer.size(), i11 + 23 + 11, statsY + a4 + 11, 6);
            std::string tstr = "00:00";
            int a9 = GameRuntime::getStrRenderWidth(-3, tstr, 0, (int)tstr.size()) + 23 + 11;
            if (i12 > -1) GameRuntime::drawImageResAnchored(i11 + a9 + 11, statsY + a3, i12, 20);
            if (i13 > -1) GameRuntime::drawImageResAnchored(a9 + i11 + 11, statsY + a4, i13, 20);
        }
    }
}

void BounceGame::drawBookFrame(int xpos, int ypos, Graphics *graphics) {
    GameRuntime::drawImageRes(xpos, ypos, 331);
    int param = GameRuntime::getCompoundSpriteParamEx(331, 0);
    int xEnd = param >> 16;
    short yEnd = (short)(param & 0xFFFF);
    int xparam = GameRuntime::getCompoundSpriteParamEx(331, 1);
    int xStart = xparam >> 16;
    short yStart = (short)(xparam & 0xFFFF);
    graphics->setColor(0xFBF7E3);
    graphics->fillRect(xpos + xStart, ypos + yStart, xEnd - xStart, yEnd - yStart);
    graphics->setColor(0);
    graphics->fillRect((xpos + xStart) - 2, ypos + yStart, 4, yEnd - yStart);
}

std::string BounceGame::getLevelChapterNumber(int levelId) {
    int countBefore = 0, idx = 0;
    while (idx < 6 && levelId >= BONUS_LEVEL_INFO[idx]) { countBefore++; idx += 2; }
    return std::to_string(isBonusLevel(levelId) ? countBefore : ((levelId + 1) - countBefore));
}

bool BounceGame::isBonusLevel(int i) {
    for (int k = 0; k < 6; k += 2) if (i == BONUS_LEVEL_INFO[k]) return true;
    return false;
}

int BounceGame::getLevelMusicID() {
    switch (currentLevel) {
        case LEVEL_SECRET_STALKWAY: case LEVEL_TUNNEL_OF_TREASURES: case LEVEL_FANTASTIC_FAIR:
            return RES_AUDIO_BGM_LEVEL_BONUS;
        case LEVEL_BUMPY_CRACKS: case LEVEL_TRAPPED_IN_MACHINE: case LEVEL_FINAL_RIDE:
            return RES_AUDIO_BGM_LEVEL_BOSS;
        default: break;
    }
    switch (getLevelType(currentLevel)) {
        case 0: return RES_AUDIO_BGM_LEVEL_ACT01;
        case 1: return RES_AUDIO_BGM_LEVEL_ACT02;
        default: return RES_AUDIO_BGM_LEVEL_ACT03;
    }
}

void BounceGame::pushFieldMessage(int msgId) {
    if (fieldMessagePointer < 5) {
        fieldMessageQueue[fieldMessagePointer++] = msgId;
    }
}

void BounceGame::popFieldMessage() {
    if (!isFieldMessageShowing && fieldMessagePointer > 0) {
        setUI(SCENE_INFO_FIELD_MESSAGE);
        isBlockingEvent = true;
        isFieldMessageShowing = true;
        for (int i = 0; i < 4; i++) fieldMessageQueue[i] = fieldMessageQueue[i + 1];
        fieldMessagePointer--;
    }
}

void BounceGame::setPlayerState(int state) { EventObject::eventVars[0] = state; }
int BounceGame::getPlayerState() { return EventObject::eventVars[0]; }

void BounceGame::updateLevelStats(int levelId, short eggs, short clearTime, short score) {
    int off = levelId << 2;
    if (eggs > levelSaveData[off]) levelSaveData[off] = eggs;
    if (clearTime < levelSaveData[off + 1]) levelSaveData[off + 1] = clearTime;
    if (score > levelSaveData[off + 2]) levelSaveData[off + 2] = score;
    if (score > levelSaveData[off + 3]) levelSaveData[off + 3] = score;
}

void BounceGame::drawTranslucentSoftkeyBar(Graphics *g) {
    int skbHeight = GameRuntime::getSoftkeyBarHeight();
    int width = GameRuntime::currentWidth;
    int height = GameRuntime::currentHeight - skbHeight;
    xluSoftkeyBarXs[0] = 0; xluSoftkeyBarYs[0] = height;
    xluSoftkeyBarXs[1] = width; xluSoftkeyBarYs[1] = height;
    xluSoftkeyBarXs[2] = width; xluSoftkeyBarYs[2] = height + skbHeight;
    xluSoftkeyBarXs[3] = 0; xluSoftkeyBarYs[3] = height + skbHeight;
    g->fillPolygonARGB(xluSoftkeyBarXs, xluSoftkeyBarYs, 4, 0x55000000);
}

void BounceGame::drawSoftkeyUI(const std::string& str, int type, int xpos, int ypos, int flags) {
    if (type == 1) {
        GameRuntime::drawImageResAnchored(xpos, ypos, (flags | G_TOP) == G_TOP ? 151 : 150, flags);
    } else {
        GameRuntime::setTextStyle(-3, 3);
        GameRuntime::setTextColor(0, 0xFF7800);
        GameRuntime::setTextColor(1, 0);
        GameRuntime::drawText(str.c_str(), (int)str.size(), xpos, ypos, flags);
    }
}

void BounceGame::updateLevelStartSoftkeyByUnlock(UILayout *ui) {
    if (isLevelUnlocked(selectedLevelId)) {
        ui->changeSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_SELECT), 0);
    } else {
        ui->changeSoftkey(GameRuntime::SOFTKEY_CENTER, "", 0);
    }
}

void BounceGame::cycleLevelSelectLeft(UILayout *layout, bool updateSoftkeys) {
    if (selectedLevelId != 0) {
        bool fast = lastSelectedLevelId > selectedLevelId;
        lastSelectedLevelId = selectedLevelId;
        selectedLevelId--;
        if (bookAnimationTime == 650 || fast) bookAnimationTime = 0;
        targetBookAnimationTime = 650;
        if (updateSoftkeys) updateLevelStartSoftkeyByUnlock(layout);
    }
}

void BounceGame::cycleLevelSelectRight(UILayout *layout, bool updateSoftkeys) {
    if (selectedLevelId != 14) {
        bool fast = lastSelectedLevelId < selectedLevelId;
        lastSelectedLevelId = selectedLevelId;
        selectedLevelId++;
        if (bookAnimationTime == 0 || fast) bookAnimationTime = 650;
        targetBookAnimationTime = 0;
        if (updateSoftkeys) updateLevelStartSoftkeyByUnlock(layout);
    }
}

void BounceGame::clearUIBackground(Graphics *graphics) {
    graphics->setColor(0x3F1A01);
    graphics->fillRect(0, 0, GameRuntime::currentWidth >> 1, GameRuntime::currentHeight);
    graphics->setColor(0x5E2601);
    graphics->fillRect(GameRuntime::currentWidth >> 1, 0, GameRuntime::currentWidth >> 1, GameRuntime::currentHeight);
    GameRuntime::drawImageRes(0, 0, 4);
    GameRuntime::drawImageRes(0, 0, 74);
    GameRuntime::drawImageRes(0, 0, 75);
    GameRuntime::drawImageRes(0, GameRuntime::currentHeight, 3);
}

void BounceGame::checkReallocParallax(int maxAllocSize) { (void)maxAllocSize; }

void BounceGame::drawBGParallax(const short *imageIDs, int imageCount, int moveSpeedNum, int moveSpeedDenom,
                                int x, int xRange, int y, int yRange, int count, int stripeFillColor, Graphics *graphics) {
    parallaxXOffsets[0] = 0;
    int firstYOffset = 0;
    if (yRange != 0) firstYOffset = mRNG.nextInt() % yRange;
    parallaxYOffsets[0] = firstYOffset + y;
    if (count > 10) count = 10;
    for (int i = 1; i < count + 1; i++) {
        int stepFromLast = 0;
        if (xRange != 0) stepFromLast = abs(mRNG.nextInt() % xRange);
        parallaxXOffsets[i] = stepFromLast + parallaxXOffsets[i - 1] + x;
        int yOffset = 0;
        if (yRange != 0) yOffset = mRNG.nextInt() % yRange;
        parallaxYOffsets[i] = yOffset + y;
        parallaxImageIndices[i] = abs(mRNG.nextInt() % imageCount);
    }
    int parallaxGroupWidth = parallaxXOffsets[count];
    if (parallaxGroupWidth == 0) parallaxGroupWidth = 1;
    int baseX = parallaxGroupWidth - ((((((GameObject::cameraMatrix.translationX >> 16) + 33000) * GameObject::screenSpaceMatrix.m00) >> 16) * moveSpeedNum) / moveSpeedDenom) % parallaxGroupWidth;
    int baseY = FB_HEIGHT + ((((((GameObject::cameraMatrix.translationY - f240F) >> 16) * GameObject::screenSpaceMatrix.m00) >> 16) * moveSpeedNum) / moveSpeedDenom);
    for (int i = 0; i < count; i++) {
        if (i < 2) GameRuntime::drawImageRes(parallaxXOffsets[i] + baseX, parallaxYOffsets[i] + baseY, imageIDs[parallaxImageIndices[i]]);
        if (i > 2) GameRuntime::drawImageRes((parallaxXOffsets[i] + baseX) - (parallaxGroupWidth << 1), parallaxYOffsets[i] + baseY, imageIDs[parallaxImageIndices[i]]);
        GameRuntime::drawImageRes((parallaxXOffsets[i] + baseX) - parallaxGroupWidth, parallaxYOffsets[i] + baseY, imageIDs[parallaxImageIndices[i]]);
    }
    if (stripeFillColor != -1) {
        int stripeY = parallaxYOffsets[0] + baseY;
        if (stripeY < 0) stripeY = 0;
        if (stripeY < FB_HEIGHT) {
            setBGColor(stripeFillColor, graphics);
            graphics->fillRect(0, stripeY, GameRuntime::currentWidth, FB_HEIGHT - stripeY);
        }
    }
}

bool BounceGame::drawUIGraphics(UILayout *ui, int type, int xpos, int ypos, int width, int height) {
    GameRuntime::setBacklight(true);
    Graphics *grp = GameRuntime::getGraphicsObj();
    int delta = GameRuntime::getFrameDeltaMs();
    if ((ui->uiID == SCENE_INFO_FIELD_MESSAGE || ui->uiID == SCENE_MENU_PAUSE ||
         ui->uiID == SCENE_CONFIRM_RESTART_LEVEL || ui->uiID == SCENE_CONFIRM_RETURN_LEVEL_SELECT ||
         ui->uiID == SCENE_CONFIRM_EXIT_LEVEL) && type == 1) {
        int *xpoints = GeometryObject::TEMP_QUAD_XS;
        int *ypoints = GeometryObject::TEMP_QUAD_YS;
        xpoints[0] = xpos; ypoints[0] = ypos;
        xpoints[1] = xpos + width; ypoints[1] = ypos;
        xpoints[2] = xpos + width; ypoints[2] = ypos + height;
        xpoints[3] = xpos; ypoints[3] = ypos + height;
        grp->fillPolygonARGB(xpoints, ypoints, 4, 0x55000000);
        GameRuntime::drawImageRes(xpos, ypos, 311);
        GameRuntime::drawImageRes(xpos + width, ypos, 312);
        GameRuntime::drawImageRes(xpos, ypos + height, 309);
        GameRuntime::drawImageRes(xpos + width, ypos + height, 310);
        drawTranslucentSoftkeyBar(grp);
        return false;
    } else if (ui->uiID == SCENE_MENU_LEVEL_SELECT) {
        if (type == 1) {
            bool atRest = (bookAnimationTime == targetBookAnimationTime);
            int keyHash = atRest ? bookCacheKeyHash() : 0;
            if (atRest && sBookBgValid && sBookBgKeyLevel == selectedLevelId && sBookBgKeyHash == keyHash) {
                uiCacheCopyToFramebuffer();
                return false;
            }
            if (!atRest) sBookBgValid = false;
            clearUIBackground(grp);
            int screenCX = GameRuntime::currentWidth >> 1;
            int screenCY = GameRuntime::currentHeight >> 1;
            int b = ((short)GameRuntime::getCompoundSpriteParamEx(331, 2)) + screenCY;
            int b2 = ((short)GameRuntime::getCompoundSpriteParamEx(331, 3)) + screenCY;
            GameRuntime::setTextStyle(-3, 3);
            int sanityHeight = 10 + (GameRuntime::getFontHeight(GameRuntime::getCurrentFont()) * 3);
            if (sanityHeight > b) b = sanityHeight + 2;
            drawBookFrame(screenCX, screenCY, grp);
            if (selectedLevelId != 0) GameRuntime::drawImageResAnchored(3, screenCY, 326, 6);
            if (selectedLevelId != LEVEL_IDX_MAX - 1) GameRuntime::drawImageResAnchored(GameRuntime::currentWidth - 3, screenCY, 2, 10);
            int topPageLevel = 0, bottomPageLevel = 0;
            if (bookAnimationTime < targetBookAnimationTime) {
                bookAnimationTime += delta;
                if (bookAnimationTime > targetBookAnimationTime) bookAnimationTime = targetBookAnimationTime;
                topPageLevel = selectedLevelId; bottomPageLevel = lastSelectedLevelId;
            } else if (bookAnimationTime > targetBookAnimationTime) {
                bookAnimationTime -= delta;
                if (bookAnimationTime < targetBookAnimationTime) bookAnimationTime = targetBookAnimationTime;
                topPageLevel = lastSelectedLevelId; bottomPageLevel = selectedLevelId;
            }
            if (bookAnimationTime > 400 && bookAnimationTime < 650) {
                drawLevelSelectUI(screenCX, screenCY, topPageLevel, b, b2);
                GameRuntime::drawAnimatedImageRes(screenCX, screenCY, 442, ((bookAnimationTime - 400) << 1) / 250);
            } else if (bookAnimationTime > 400 || bookAnimationTime <= 0) {
                drawLevelSelectUI(screenCX, screenCY, selectedLevelId, b, b2);
            } else {
                int i12 = ((screenCX - 119) - 239) + 22;
                int i13 = (screenCX + 120) - 30;
                int i14 = (screenCX - 119) + 22;
                int pageSplitXStart = i12 + ((((i13 - 25) - i12) * bookAnimationTime) / 400);
                int pageSplitXEnd = (((i13 - i14) * bookAnimationTime) / 400) + i14;
                int i17 = (screenCY - 158) - 3;
                grp->setClip(0, 0, pageSplitXStart + 3, GameRuntime::currentHeight);
                drawLevelSelectUI(screenCX, screenCY, topPageLevel, b, b2);
                grp->setClip(pageSplitXEnd - 2, 0, (GameRuntime::currentWidth - pageSplitXEnd) + 2, GameRuntime::currentHeight);
                drawLevelSelectUI(screenCX, screenCY, bottomPageLevel, b, b2);
                grp->setClip(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
                GameRuntime::drawImageRes(pageSplitXStart, i17, 377);
                grp->setColor(0xEAE6CC);
                int i18 = ((pageSplitXEnd - pageSplitXStart) - 12) - 13;
                grp->fillRect(pageSplitXStart + 12, i17, i18, 295);
                grp->setColor(0);
                grp->fillRect(pageSplitXStart + 12, i17, i18, 1);
                grp->fillRect(pageSplitXStart + 12, ((i17 + 307) - 1) - 12, i18, 1);
                GameRuntime::drawImageRes(i18 + pageSplitXStart + 12, i17, 378);
                GameRuntime::drawImageRes(screenCX, screenCY, 376);
            }
            GameRuntime::setTextStyle(-3, 3);
            GameRuntime::setTextColor(0, 0xFF7800);
            GameRuntime::setTextColor(1, 0);
            GameRuntime::drawImageRes(9, 9, 102);
            std::string eggTotal = std::to_string(getTotalEggCount()) + "/450";
            GameRuntime::drawText(eggTotal.c_str(), (int)eggTotal.size(), 41, 10, 20);
            drawTranslucentSoftkeyBar(grp);
            if (atRest) {
                uiCacheCopyFromFramebuffer();
                sBookBgValid = true;
                sBookBgKeyLevel = selectedLevelId;
                sBookBgKeyHash = keyHash;
            }
        }
        return false;
    } else if (ui->uiID == SCENE_MENU_PAUSE || ui->uiID == SCENE_CONFIRM_RESTART_LEVEL ||
               ui->uiID == SCENE_CONFIRM_RETURN_LEVEL_SELECT || ui->uiID == SCENE_CONFIRM_EXIT_LEVEL ||
               ui->uiID == 15 || ui->uiID == SCENE_INFO_FIELD_MESSAGE || type != 1) {
        if (type == 1) drawTranslucentSoftkeyBar(grp);
        if (type == 4 || type == 2 || type == 9) return false;
        if (ui->uiID == SCENE_MENU_PAUSE || ui->uiID == SCENE_CONFIRM_RESTART_LEVEL ||
            ui->uiID == SCENE_CONFIRM_RETURN_LEVEL_SELECT || ui->uiID == SCENE_CONFIRM_EXIT_LEVEL ||
            ui->uiID == SCENE_INFO_FIELD_MESSAGE || type != 10) return true;
        grp->setClip(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
        int selArrowDisp = (SIN_COS_TABLE[(int)((GameRuntime::nowMs() >> 1) % 360)] * 5) / 360;
        GameRuntime::drawImageResAnchored(((xpos - 5) - 4) + selArrowDisp, (height >> 1) + ypos, 2, G_RIGHT | G_VCENTER);
        GameRuntime::drawImageResAnchored((((xpos + width) + 5) + 4) - selArrowDisp, (height >> 1) + ypos, 326, G_LEFT | G_VCENTER);
        return false;
    } else {
        bool isTitleBg = (ui->uiID == SCENE_MENU_TITLE && type == 1);
        if (isTitleBg && sTitleBgValid) {
            uiCacheCopyToFramebuffer();
            return false;
        }
        clearUIBackground(grp);
        int i20 = GameRuntime::currentWidth >> 1;
        int i21 = GameRuntime::currentHeight >> 1;
        if (ui->uiID == SCENE_MENU_TITLE) {
            int b3 = GameRuntime::getCompoundSpriteParamEx(332, 0);
            int i22 = b3 >> 16;
            short s = (short)b3;
            int b4 = GameRuntime::getCompoundSpriteParamEx(332, 1);
            int i23 = b4 >> 16;
            int i24 = i20 - 117;
            int i25 = i21 - 157;
            int i26 = (i20 + i23) - i24;
            grp->setColor(0x644330);
            grp->fillRect(i20 + i22, i21 + s, i23 - i22, ((short)b4) - s);
            {
                const ExtSpriteDef &e332 = EXT_SPRITES[332 - 326];
                const int16_t *subs332 = EXT_SUBS + (int)e332.subOff * 3;
                for (int subIdx = 0; subIdx < e332.count; subIdx++) {
                    int subMap = subs332[subIdx * 3 + 2];
                    if (subMap == 11) continue; // logo is drawn separately at the new size/position
                    GameRuntime::drawImageRes(i20 + subs332[subIdx * 3], i21 + subs332[subIdx * 3 + 1], subMap);
                }
            }
            grp->setColor(0x55270F);
            grp->drawRect(i24 + 2, i25 + 2, i26 - 4, 296);
            grp->drawRect(i24 + 3, i25 + 3, i26 - 6, 294);
            grp->setColor(0x371909);
            grp->drawRect(i24, i25, i26, 300);
            grp->drawRect(i24 + 1, i25 + 1, i26 - 2, 298);
            GameRuntime::drawImageResTransformed(((i20 + i26) - 117) + 2, (i21 - 157) - 2, 12, G_TOP | G_RIGHT, TRANS_ROT270);
            GameRuntime::drawImageResAnchored(((i20 + i26) - 117) + 2, ((i21 + 300) - 157) + 2, 12, G_BOTTOM | G_RIGHT);
            GameRuntime::drawImageResAnchored(i24 - 5, i21 - 75, 15, G_LEFT | G_VCENTER);
            GameRuntime::drawImageResAnchored(i24 - 5, i21 + 75, 15, G_LEFT | G_VCENTER);
            Image *logoImage = GameRuntime::getImageResource(11);
            if (logoImage != nullptr) {
                const int logoW = 72, logoH = 55;
                int logoX = (GameRuntime::currentWidth - logoW) >> 1;
                int logoY = 8;
                grp->drawRegionScaled(logoImage,
                    GameRuntime::getImageMapParam(11, 4), GameRuntime::getImageMapParam(11, 5),
                    GameRuntime::getImageMapParam(11, 0), GameRuntime::getImageMapParam(11, 1),
                    logoX, logoY, logoW, logoH);
            }
        } else {
            drawBookFrame(i20, i21, grp);
        }
        drawTranslucentSoftkeyBar(grp);
        if (isTitleBg) {
            uiCacheCopyFromFramebuffer();
            sTitleBgValid = true;
        }
        return false;
    }
}

int BounceGame::getSoftkeyBarSize() { return GameRuntime::getFontHeight(-3) + 4; }

int BounceGame::getLevelType(int levelId) {
    int result = 2;
    if (levelId <= LEVEL_TUNNEL_OF_TREASURES) result = 1;
    if (levelId <= LEVEL_SECRET_STALKWAY) return 0;
    return result;
}

std::string BounceGame::formatGameTimer(int seconds) {
    int mm = seconds / 60;
    int ss = seconds % 60;
    if (ss < 10) return std::to_string(mm) + ":0" + std::to_string(ss);
    return std::to_string(mm) + ":" + std::to_string(ss);
}

void BounceGame::setIngameHID() {
    this->drawUI = nullptr;
    GameRuntime::resetSoftkeys();
    GameRuntime::setSoftkey(GameRuntime::SOFTKEY_RIGHT, "", 1);
    GameRuntime::initHID(GameRuntime::CONTROL_MODE_GAME);
    GameRuntime::resetHID();
}

void BounceGame::drawLoadingBar(Graphics *graphics) {
    if (hasLoadingProgressBar) {
        graphics->setColor(0x703005);
        graphics->fillRect(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
        graphics->setColor(0);
        graphics->fillRect((GameRuntime::currentWidth - 60) / 2, (GameRuntime::currentHeight - 10) / 2, 60, 10);
        graphics->setColor(0x471D00);
        graphics->fillRect(((GameRuntime::currentWidth - 60) / 2) + 1, ((GameRuntime::currentHeight - 10) / 2) + 1, 58, 8);
        graphics->setColor(0xAEE13C);
        int barW = ((loadingProgressBar * 60) / 20) - 2;
        if (barW > 0) graphics->fillRect(((GameRuntime::currentWidth - 60) / 2) + 1, ((GameRuntime::currentHeight - 10) / 2) + 1, barW, 8);
        loadingProgressBar++;
        if (loadingProgressBar > 20) { loadingProgressBar = 0; return; }
        return;
    }
    graphics->setColor(0xFFFFFF);
    graphics->fillRect(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
}

bool BounceGame::checkSuperBounceUnlocked() {
    for (int i = 0; i < 15; i++) {
        if (getLevelEggCount(i) < LEVEL_EGG_TROPHY_REQUIREMENTS[i * 3] ||
            getLevelClearTime(i) > LEVEL_TIMER_TROPHY_REQUIREMENTS[i * 3]) return false;
    }
    return true;
}

bool BounceGame::wasLevelBeaten(int levelId) {
    int clearTime = getLevelClearTime(levelId);
    return clearTime > 0 && clearTime < 9999;
}

bool BounceGame::isLevelUnlocked(int levelId) { return getLevelClearTime(levelId) > 0; }

void BounceGame::unlockLevel(int levelId) {
    if (getLevelClearTime(levelId) == 0) setLevelClearTime(levelId, 9999);
}

void BounceGame::debugLevelUnlock(int levelId) {
    int status = getLevelClearTime(levelId);
    if (status == 0 || status == 9999) setLevelClearTime(levelId, 300);
}

int BounceGame::getTotalEggCount() {
    int total = 0;
    for (int i = 0; i < LEVEL_IDX_MAX; i++) total += getLevelEggCount(i);
    return total;
}

void BounceGame::setLevelEggCount(int levelId, int eggs) { levelSaveData[levelId << 2] = (short)eggs; }
void BounceGame::setLevelClearTime(int levelId, int clearTime) { levelSaveData[(levelId << 2) + 1] = (short)clearTime; }
int BounceGame::getLevelEggCount(int levelId) { return levelSaveData[levelId << 2]; }
int BounceGame::getLevelClearTime(int levelId) { return levelSaveData[(levelId << 2) + 1]; }
short BounceGame::getLevelLocalHighScore(int levelId) { return levelSaveData[(levelId << 2) + 2]; }
short BounceGame::getLevelGlobalHighScore(int levelId) { return levelSaveData[(levelId << 2) + 3]; }

int BounceGame::getCollectionChallengeRank(int levelId) {
    int collected = getLevelEggCount(levelId);
    if (collected >= LEVEL_EGG_TROPHY_REQUIREMENTS[levelId * 3]) return 2;
    if (collected >= LEVEL_EGG_TROPHY_REQUIREMENTS[(levelId * 3) + 1]) return 1;
    if (collected >= LEVEL_EGG_TROPHY_REQUIREMENTS[(levelId * 3) + 2]) return 0;
    return -1;
}

int BounceGame::getTimerChallengeRank(int levelId) {
    int clearTime = getLevelClearTime(levelId);
    if (clearTime <= LEVEL_TIMER_TROPHY_REQUIREMENTS[levelId * 3]) return 2;
    if (clearTime <= LEVEL_TIMER_TROPHY_REQUIREMENTS[(levelId * 3) + 1]) return 1;
    if (clearTime <= LEVEL_TIMER_TROPHY_REQUIREMENTS[(levelId * 3) + 2]) return 0;
    return -1;
}

int BounceGame::getUnlockedFormeCount() {
    int i = 0;
    if (wasLevelBeaten(FORME_UNLOCK_LEVELS[0]) || (currentLevel == FORME_UNLOCK_LEVELS[0] && EventObject::eventVars[2] > 0)) i = 1;
    if (wasLevelBeaten(FORME_UNLOCK_LEVELS[1]) || (currentLevel == FORME_UNLOCK_LEVELS[1] && EventObject::eventVars[2] > 0)) return 2;
    return i;
}

void BounceGame::deserializeSaveData(const uint8_t *save) {
    for (int out = 0, in = 0; out < 60; out++, in += 2) {
        levelSaveData[out] = (short)((save[in] << 8) | save[in + 1]);
    }
}

void BounceGame::clearSaveData() {
    for (int i = 0; i < 60; i++) levelSaveData[i] = 0;
}

void BounceGame::serializeSaveData() {
    uint8_t savedata[120];
    for (int i = 0; i < 60; i++) {
        savedata[i << 1] = (uint8_t)(levelSaveData[i] >> 8);
        savedata[(i << 1) + 1] = (uint8_t)levelSaveData[i];
    }
    GameRuntime::saveToRecordStore("game", savedata, 120);
}

void BounceGame::resetParallaxStolenColors() {
    for (int i = 0; i < 14; i++) {
        if (GameRuntime::getImageResource(ALL_PARALLAX_IMAGE_IDS[i]) != nullptr && parallaxImagesRegColors[i] != nullptr) {
            GameRuntime::replaceImageResource(ALL_PARALLAX_IMAGE_IDS[i], parallaxImagesRegColors[i]);
        }
    }
}

void BounceGame::initStolenColorData() {
    resetParallaxStolenColors();
    stolenColorsAnimationCountdown = 0;
    stolenColorsFlashCountdown = 0;
    isFlashToOtherColorMode = false;
    isColorsAreStolen = false;
    for (int i = 0; i < 14; i++) {
        Image *reg = GameRuntime::getImageResource(ALL_PARALLAX_IMAGE_IDS[i]);
        if (reg != nullptr) {
            parallaxImagesRegColors[i] = reg;
            stolenParallaxImageDescs[i] = *reg;
            stolenParallaxImageDescs[i].colorMode = 1;
            parallaxImagesStolenColors[i] = &stolenParallaxImageDescs[i];
        } else {
            parallaxImagesRegColors[i] = nullptr;
            parallaxImagesStolenColors[i] = nullptr;
        }
    }
}

int BounceGame::getStolenColorIfApplicable(int argb) {
    if ((isColorsAreStolen && isFlashToOtherColorMode) || (!isColorsAreStolen && !isFlashToOtherColorMode)) return argb;
    int i2 = (argb >> 16) & 255;
    int i3 = (argb >> 8) & 255;
    int i4 = argb & 255;
    return (((uint32_t)argb >> 24) << 24) + (((i3 + i4) >> 1) << 16) + (((i4 + i2) >> 1) << 8) + ((i2 + i3) >> 1);
}

void BounceGame::updateLoadingScreen() {
    if (curSplashId + 1 >= 1) {
        GameRuntime::startLoadScene(SCENE_CALL_TITLE_MENU);
    } else if (GameRuntime::isResourceLoadDone(SPLASH_SCREEN_LAYOUT_RESIDS[curSplashId + 1])) {
        hasLoadingProgressBar = true;
        curSplashId++;
        splashScreenStartTime = GameRuntime::nowMs();
        if (curSplashId - 1 > -1) GameRuntime::unloadResource(SPLASH_SCREEN_LAYOUT_RESIDS[curSplashId - 1]);
    }
}

void BounceGame::levelEnded() {
    resetParallaxStolenColors();
    isLevelActive = false;
    GameRuntime::startLoadScene(SCENE_EXIT_LEVEL);
    exitLevelReturnScene = SCENE_INFO_CHAPTER_COMPLETE;
    setPlayerState(PLAYER_STATE_PLAY);
}

void BounceGame::unloadLevel() {
    if (ballFramebufferRGB) { free(ballFramebufferRGB); ballFramebufferRGB = nullptr; }
    if (spriteFBRGB) { free(spriteFBRGB); spriteFBRGB = nullptr; }
    if (ballGraphics) { delete ballGraphics; ballGraphics = nullptr; }
    if (spriteOffscreenGraphics) { delete spriteOffscreenGraphics; spriteOffscreenGraphics = nullptr; }
    ballFramebufferTarget.argb = nullptr;
    spriteFBTarget.argb = nullptr;
    resetParallaxStolenColors();
    rootLevelObj = nullptr;
    GameObject::cameraTarget = nullptr;
    bounceObj = nullptr;
    events = nullptr;
    currentCannon = nullptr;
    levelObjects = nullptr;
    cannonModels = nullptr;
    enemyDeadEgg = nullptr;
    GeometryObject::TEMP_QUAD_XS = nullptr;
    GeometryObject::TEMP_QUAD_YS = nullptr;
    EventObject::eventVars = nullptr;
    winParticle.parentNode = winParticle.previousNode = winParticle.nextNode = winParticle.firstChildNode = nullptr;
    waterSplashParticle.parentNode = waterSplashParticle.previousNode = waterSplashParticle.nextNode = waterSplashParticle.firstChildNode = nullptr;
    bubbleParticle.parentNode = bubbleParticle.previousNode = bubbleParticle.nextNode = bubbleParticle.firstChildNode = nullptr;
    superBounceParticle.parentNode = superBounceParticle.previousNode = superBounceParticle.nextNode = superBounceParticle.firstChildNode = nullptr;
    cannonParticle.parentNode = cannonParticle.previousNode = cannonParticle.nextNode = cannonParticle.firstChildNode = nullptr;
    eggCollectParticle.parentNode = eggCollectParticle.previousNode = eggCollectParticle.nextNode = eggCollectParticle.firstChildNode = nullptr;
    enemyDeathParticle.parentNode = enemyDeathParticle.previousNode = enemyDeathParticle.nextNode = enemyDeathParticle.firstChildNode = nullptr;
    colorMachineDestroyParticle.parentNode = colorMachineDestroyParticle.previousNode = colorMachineDestroyParticle.nextNode = colorMachineDestroyParticle.firstChildNode = nullptr;
    airTunnelParticle.parentNode = airTunnelParticle.previousNode = airTunnelParticle.nextNode = airTunnelParticle.firstChildNode = nullptr;
    arenaReset();
}

// ---------------------------------------------------------------------------
// setUI
// ---------------------------------------------------------------------------
void BounceGame::setUI(int uiID) {
    this->ui.clear();
    this->ui.disableSoftkey(0);
    this->ui.disableSoftkey(1);
    memset(this->ui.elemDefaultAttributes, 0, sizeof(this->ui.elemDefaultAttributes));
    memset(this->ui.layoutAttributes, 0, sizeof(this->ui.layoutAttributes));
    this->ui.uiID = uiID;
    this->ui.setElemDefaultAttribute(UIElement::FONT, -2);
    this->ui.setAttribute(UILayout::FONT, -2);
    switch (uiID) {
        case SCENE_MENU_HIGH_SCORES: {
            this->ui.loadFromResource(36);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 4);
            this->ui.setAttribute(UILayout::TITLE_PADDING_BOTTOM, LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (240 - (LAYOUT_DEFAULT_HORIZONTAL_MARGIN << 1)) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_VERTICAL_MARGIN - 36);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setElemDefaultAttribute(3, 0);
            this->ui.setElemDefaultAttribute(2, 32);
            this->ui.setAttribute(UILayout::BLOCK_INCREMENT, GameRuntime::getFontHeight(-3) << 1);
            this->ui.setTitle(StringManager::getMessage(MSG_UI_HIGH_SCORES), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_BACK), 0, SCENE_MENU_TITLE, true);
            bool hasAny = false;
            for (int levelIdx = 0; levelIdx < LEVEL_IDX_MAX; levelIdx++) if (getLevelGlobalHighScore(levelIdx) > 0) hasAny = true;
            if (hasAny) {
                for (int levelIdx = 0; levelIdx < LEVEL_IDX_MAX; levelIdx++) {
                    int highScore = getLevelGlobalHighScore(levelIdx);
                    if (highScore < 0) highScore = 0;
                    std::string chapterNoStr;
                    if (isBonusLevel(levelIdx)) chapterNoStr = StringManager::getMessage(MSG_UI_CHAPTERNO_BONUS, getLevelChapterNumber(levelIdx));
                    else chapterNoStr = StringManager::getMessage(MSG_UI_CHAPTERNO_STD, getLevelChapterNumber(levelIdx));
                    int separatorImageId = (levelIdx == 0) ? -1 : 89;
                    this->ui.addElement(new UIElement(chapterNoStr + "\n" + std::to_string(highScore), separatorImageId, &this->ui, -1));
                }
            } else {
                this->ui.addElement(new UIElement(StringManager::getMessage(MSG_EMPTY), -1, &this->ui, -1));
            }
            break;
        }
        case SCENE_MENU_TITLE: {
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -2);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setElemDefaultAttribute(UIElement::AUTO_WIDTH, UIElement::AUTO_WIDTH_BIT);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, LAYOUT_MAIN_MENU_TITLE_PADDING);
            this->ui.setAttribute(UILayout::SCROLL_WRAPAROUND, UILayout::SCROLL_WRAPAROUND_BIT);
            this->ui.setAttribute(UILayout::MARGIN_TOP, 14);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight);
            this->ui.setElemDefaultAttribute(UIElement::FONT_TEXT_COLOR_SELECTED, 0xFF7800);
            this->ui.setTitle("", -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_SELECT), 0, -2, true);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_LEAVE), 0, SCENE_QUIT_GAME, false);
            if (isLevelUnlocked(1)) {
                this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_CONTINUE), -1, &this->ui, SCENE_MENU_LEVEL_SELECT));
                this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_NEW_GAME), -1, &this->ui, SCENE_MENU_NEW_GAME));
            } else {
                this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_NEW_GAME), -1, &this->ui, SCENE_MENU_LEVEL_SELECT));
                selectedLevelId = 0;
            }
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_HIGH_SCORES), -1, &this->ui, SCENE_MENU_HIGH_SCORES));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_GUIDE), -1, &this->ui, SCENE_MENU_GUIDE));
            this->ui.setSelectedOption(lastMenuOption);
            break;
        }
        case SCENE_MENU_LEVEL_SELECT:
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_SELECT), 0, SCENE_ENTER_LEVEL, true);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_BACK), 0, SCENE_MENU_TITLE, true);
            updateLevelStartSoftkeyByUnlock(&this->ui);
            break;
        case SCENE_MENU_NEW_GAME:
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 0);
            this->ui.setAttribute(UILayout::MARGIN_BOTTOM, 180);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_NEW_GAME), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_YES), 0, SCENE_START_NEW_GAME, false);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_NO), 0, SCENE_MENU_TITLE, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GAME_PROGRESS_WILL_BE_LOST), -1, &this->ui, -1));
            break;
        case SCENE_MENU_GUIDE:
            this->ui.loadFromResource(36);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 4);
            this->ui.setAttribute(UILayout::TITLE_PADDING_BOTTOM, LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (240 - (LAYOUT_DEFAULT_HORIZONTAL_MARGIN << 1)) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_VERTICAL_MARGIN - 36);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::OFFSET_LEFT, LAYOUT_DEFAULT_HORIZONTAL_MARGIN - 2);
            this->ui.setElemDefaultAttribute(3, 0);
            this->ui.setElemDefaultAttribute(2, 32);
            this->ui.setAttribute(UILayout::BLOCK_INCREMENT, GameRuntime::getFontHeight(-3) << 1);
            this->ui.setTitle(StringManager::getMessage(MSG_UI_GUIDE), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_BACK), 0, SCENE_MENU_TITLE, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GUIDE_TEXT_1), -1, &this->ui, -1));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GUIDE_TEXT_2), 102, &this->ui, -1));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GUIDE_TEXT_3), -1, &this->ui, -1));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GUIDE_TEXT_4), 371, &this->ui, -1));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_GUIDE_TEXT_5), 372, &this->ui, -1));
            break;
        case SCENE_CONFIRM_QUIT_GAME:
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_QUIT_GAME), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_YES), 0, SCENE_QUIT_GAME, false);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_NO), 0, SCENE_MENU_TITLE, true);
            break;
        case SCENE_MENU_PAUSE:
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setElemDefaultAttribute(UIElement::AUTO_WIDTH, 256);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setAttribute(UILayout::SCROLL_WRAPAROUND, UILayout::SCROLL_WRAPAROUND_BIT);
            this->ui.setElemDefaultAttribute(UIElement::FONT_TEXT_COLOR_SELECTED, 0xFF7800);
            this->ui.setAttribute(UILayout::SOFTKEY_BAR, 0);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_PAUSE_MENU), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_SELECT), 0, -2, true);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_QUIT), 0, SCENE_CONFIRM_EXIT_LEVEL, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_CONTINUE_LEVEL), -1, &this->ui, SCENE_UNPAUSE_LEVEL));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_RESTART_LEVEL), -1, &this->ui, SCENE_CONFIRM_RESTART_LEVEL));
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_UI_RETURN_LEVEL_SELECT), -1, &this->ui, SCENE_CONFIRM_RETURN_LEVEL_SELECT));
            this->ui.setSelectedOption(lastMenuOption);
            break;
        case SCENE_CONFIRM_RESTART_LEVEL:
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setElemDefaultAttribute(UIElement::AUTO_WIDTH, 256);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setAttribute(UILayout::SOFTKEY_BAR, 0);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_RESTART_LEVEL), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_YES), 0, SCENE_RESTART_LEVEL, false);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_NO), 0, SCENE_MENU_PAUSE, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_LEVEL_PROGRESS_WILL_BE_LOST), -1, &this->ui, -1));
            break;
        case SCENE_CONFIRM_RETURN_LEVEL_SELECT:
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            exitLevelReturnScene = SCENE_MENU_LEVEL_SELECT;
            this->ui.setElemDefaultAttribute(UIElement::AUTO_WIDTH, UIElement::AUTO_WIDTH_BIT);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setAttribute(UILayout::SOFTKEY_BAR, 0);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_RETURN_LEVEL_SELECT), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_YES), 0, SCENE_EXIT_LEVEL, false);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_NO), 0, SCENE_MENU_PAUSE, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_LEVEL_PROGRESS_WILL_BE_LOST), -1, &this->ui, -1));
            break;
        case SCENE_CONFIRM_EXIT_LEVEL:
            this->ui.loadFromResource(37);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            exitLevelReturnScene = SCENE_MENU_TITLE;
            this->ui.setElemDefaultAttribute(UIElement::AUTO_WIDTH, UIElement::AUTO_WIDTH_BIT);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setAttribute(UILayout::SOFTKEY_BAR, 0);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_QUIT_GAME), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_YES), 0, SCENE_EXIT_LEVEL, false);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_RIGHT, StringManager::getMessage(MSG_UI_NO), 0, SCENE_MENU_PAUSE, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_LEVEL_PROGRESS_WILL_BE_LOST), -1, &this->ui, -1));
            break;
        case SCENE_INFO_CHAPTER_COMPLETE: {
            this->ui.loadFromResource(36);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 4);
            this->ui.setAttribute(UILayout::TITLE_PADDING_BOTTOM, LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (240 - (LAYOUT_DEFAULT_HORIZONTAL_MARGIN << 1)) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_VERTICAL_MARGIN - 36);
            this->ui.setAttribute(UILayout::OFFSET_LEFT, LAYOUT_DEFAULT_HORIZONTAL_MARGIN - 2);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setTitle(StringManager::getMessage(MSG_CHAPTER_COMPLETE), -1, 1);
            if (wasSuperBounceJustUnlocked) {
                this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_INFO_GAME_COMPLETED, true);
            } else if (wasFinalLevelJustBeaten) {
                this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_INFO_GAME_BEATEN, true);
            } else {
                this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_MENU_LEVEL_SELECT, true);
            }
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_SCORE, calcScore), -1, &this->ui, -1));
            std::string eggsStr = std::to_string(eggCount) + "/" + std::to_string(bonusLevelEggLimit);
            this->ui.addElement(new UIElement(eggsStr, 102, &this->ui, -1));
            std::string timerStr = formatGameTimer(levelTimer / 1000);
            this->ui.addElement(new UIElement(timerStr, 103, &this->ui, -1));
            if (highScoreBeaten) {
                UIElement *newHigh = new UIElement(StringManager::getMessage(MSG_NEW_HIGH_SCORE), -1, &this->ui, -1);
                newHigh->setAttribute(UIElement::TEXT_ALIGNMENT, 8);
                newHigh->setText(StringManager::getMessage(MSG_NEW_HIGH_SCORE), -1);
                this->ui.addElement(newHigh);
            }
            if (wasLevelBeaten(GAME_CLEAR_LEVEL) && !wasFinalLevelJustBeaten && !isBonusLevel(currentLevel)) {
                bool anyMedals = false;
                if (timerChallengeTrophy >= 0) {
                    short img = TROPHY_IMAGE_IDS[timerChallengeTrophy];
                    anyMedals = true;
                    UIElement *el = new UIElement(StringManager::getMessage(MSG_TIMER_CHALLENGE), img, &this->ui, -1);
                    el->setAttribute(UIElement::ICON_ALIGNMENT, 16);
                    el->setAttribute(UIElement::FLAG_3, 64);
                    el->setAttribute(UIElement::TEXT_ALIGNMENT, 8);
                    el->setText(StringManager::getMessage(MSG_TIMER_CHALLENGE), img);
                    this->ui.addElement(el);
                }
                if (collectionChallengeTrophy >= 0) {
                    short img = TROPHY_IMAGE_IDS[collectionChallengeTrophy];
                    anyMedals = true;
                    UIElement *el = new UIElement(StringManager::getMessage(MSG_COLLECTION_CHALLENGE), img, &this->ui, -1);
                    el->setAttribute(UIElement::ICON_ALIGNMENT, 16);
                    el->setAttribute(UIElement::FLAG_3, 64);
                    el->setAttribute(UIElement::TEXT_ALIGNMENT, 8);
                    el->setText(StringManager::getMessage(MSG_COLLECTION_CHALLENGE), img);
                    this->ui.addElement(el);
                }
                if (!anyMedals) {
                    UIElement *el = new UIElement(StringManager::getMessage(MSG_NO_MEDALS_WON), -1, &this->ui, -1);
                    el->setAttribute(UIElement::TEXT_ALIGNMENT, 8);
                    el->setText(StringManager::getMessage(MSG_NO_MEDALS_WON), -1);
                    this->ui.addElement(el);
                }
            }
            wasFinalLevelJustBeaten = false;
            wasSuperBounceJustUnlocked = false;
            timerChallengeTrophy = -1;
            collectionChallengeTrophy = -1;
            highScoreBeaten = false;
            cycleLevelSelectRight(&this->ui, false);
            break;
        }
        case SCENE_INFO_GAME_BEATEN:
            this->ui.loadFromResource(36);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 4);
            this->ui.setAttribute(UILayout::TITLE_PADDING_BOTTOM, LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_VERTICAL_MARGIN - 36);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (240 - (LAYOUT_DEFAULT_HORIZONTAL_MARGIN << 1)) + 4);
            this->ui.setAttribute(UILayout::OFFSET_LEFT, LAYOUT_DEFAULT_HORIZONTAL_MARGIN - 2);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_GAME_BEATEN), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_MENU_LEVEL_SELECT, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_ALL_LEVELS_BEATEN), -1, &this->ui, -1));
            break;
        case SCENE_INFO_GAME_COMPLETED:
            this->ui.loadFromResource(36);
            this->ui.setElemDefaultAttribute(UIElement::FONT, -3);
            this->ui.setAttribute(UILayout::FONT, -2);
            this->ui.setAttribute(UILayout::TITLE_PADDING_TOP, 4);
            this->ui.setAttribute(UILayout::TITLE_PADDING_BOTTOM, LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_VERTICAL_MARGIN - 36);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (240 - (LAYOUT_DEFAULT_HORIZONTAL_MARGIN << 1)) + 4);
            this->ui.setAttribute(UILayout::OFFSET_LEFT, LAYOUT_DEFAULT_HORIZONTAL_MARGIN - 2);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setTitle(StringManager::getMessage(MSG_DIALOG_GAME_COMPLETED), -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_MENU_LEVEL_SELECT, true);
            this->ui.addElement(new UIElement(StringManager::getMessage(MSG_ALL_LEVELS_COMPLETED), -1, &this->ui, -1));
            break;
        case SCENE_INFO_FIELD_MESSAGE:
            this->ui.setElemDefaultAttribute(UIElement::FONT, -1);
            this->ui.setAttribute(UILayout::FONT, -1);
            this->ui.setAttribute(UILayout::MARGIN_LEFT, 2);
            this->ui.setAttribute(UILayout::MARGIN_RIGHT, 2);
            this->ui.setAttribute(UILayout::FIXED_WIDTH, (GameRuntime::currentWidth - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME) + 4);
            this->ui.setAttribute(UILayout::FIXED_HEIGHT, GameRuntime::currentHeight - LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME);
            this->ui.setAttribute(UILayout::ANCHOR_CENTER, UILayout::ANCHOR_CENTER_BIT);
            this->ui.setAttribute(UILayout::PACKED_HEIGHT, UILayout::PACKED_HEIGHT_BIT);
            this->ui.setAttribute(UILayout::SOFTKEY_BAR, 0);
            this->ui.setTitle("", -1, 1);
            this->ui.setSoftkey(GameRuntime::SOFTKEY_CENTER, StringManager::getMessage(MSG_UI_OK), 0, SCENE_CLOSE_FIELD_MESSAGE, true);
            if (reqReloadFieldMsg) {
                this->ui.addElement(new UIElement(lastFieldMsg, -1, &this->ui, -1));
                reqReloadFieldMsg = false;
            } else {
                std::string fieldMsg;
                if (hasFieldMessageParam) {
                    fieldMsg = StringManager::getMessage(fieldMessageQueue[0], fieldMessageParam);
                    hasFieldMessageParam = false;
                    fieldMessageParam.clear();
                } else {
                    fieldMsg = StringManager::getMessage(fieldMessageQueue[0]);
                }
                if (fieldMsg.size() >= 2 && fieldMsg.compare(fieldMsg.size() - 2, 2, "\n\n") == 0)
                    fieldMsg = fieldMsg.substr(0, fieldMsg.size() - 2);
                else if (fieldMsg.size() >= 2 && fieldMsg.compare(0, 2, "\n\n") == 0)
                    fieldMsg = fieldMsg.substr(2);
                lastFieldMsg = fieldMsg;
                this->ui.addElement(new UIElement(fieldMsg, -1, &this->ui, -1));
            }
            break;
        default:
            break;
    }
    this->drawUI = &this->ui;
    this->ui.setupSoftkeys();
    GameRuntime::initHID(2);
    GameRuntime::resetHID();
}
