#include "game.h"
#include "gfx_tables.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>



JavaRandom BounceGame::mRNG;
short BounceGame::levelSaveData[60];
bool BounceGame::isSuperBounceUnlocked = false;
int BounceGame::totalGameTime = 0;
bool BounceGame::reqQuit = false;
bool BounceGame::reqPlayTitleMusic = false;
bool BounceGame::moreGamesStatus = false;
const char *BounceGame::moreGamesURL = "";
bool BounceGame::enableCheats = false;
signed char BounceGame::cheatComboIndex = 0;
int BounceGame::renderClipWidth = 240;
int BounceGame::renderClipHeight = FB_HEIGHT;
bool BounceGame::isTextRightToLeft = false;
bool BounceGame::hasLoadingProgressBar = false;
int BounceGame::exitLevelReturnScene = 17;
int BounceGame::lastMenuOption = 0;
int BounceGame::selectedLevelId = 0;
int BounceGame::lastSelectedLevelId = 0;
int BounceGame::bookAnimationTime = 0;
int BounceGame::targetBookAnimationTime = 0;
int BounceGame::xluSoftkeyBarXs[4];
int BounceGame::xluSoftkeyBarYs[4];
Graphics *BounceGame::ballGraphics = nullptr;
OffscreenTarget BounceGame::ballFramebufferTarget = { nullptr, 0, 0 };
uint32_t *BounceGame::ballFramebufferRGB = nullptr;
Graphics *BounceGame::spriteOffscreenGraphics = nullptr;
OffscreenTarget BounceGame::spriteFBTarget = { nullptr, 0, 0 };
uint32_t *BounceGame::spriteFBRGB = nullptr;
bool BounceGame::isBlockingEvent = false;
bool BounceGame::reqCameraSnap = false;
bool BounceGame::levelPaused = false;
int BounceGame::currentLevel = 0;
int BounceGame::objectCount = 0;
int BounceGame::eventCount = 0;
EventObject **BounceGame::events = nullptr;
GameObject **BounceGame::levelObjects = nullptr;
GameObject **BounceGame::cannonModels = nullptr;
int BounceGame::cannonModelCount = 0;
GameObject *BounceGame::rootLevelObj = nullptr;
BounceObject *BounceGame::bounceObj = nullptr;
CannonObject *BounceGame::currentCannon = nullptr;
int BounceGame::bonusLevelEggLimit = 0;
int BounceGame::levelTimer = 0;
int BounceGame::eggCount = 0;
int BounceGame::checkpointPosX = 0, BounceGame::checkpointPosY = 0;
bool BounceGame::waterSingletonFlag = false;
bool BounceGame::isFlashToOtherColorMode = false;
bool BounceGame::isColorsAreStolen = false;
int BounceGame::stolenColorsAnimationCountdown = 0;
int BounceGame::stolenColorsFlashCountdown = 0;
ParticleObject BounceGame::winParticle;
ParticleObject BounceGame::waterSplashParticle;
ParticleObject BounceGame::bubbleParticle;
ParticleObject BounceGame::superBounceParticle;
ParticleObject BounceGame::cannonParticle;
ParticleObject BounceGame::eggCollectParticle;
ParticleObject BounceGame::enemyDeathParticle;
ParticleObject BounceGame::colorMachineDestroyParticle;
ParticleObject BounceGame::airTunnelParticle;
EggObject *BounceGame::enemyDeadEgg = nullptr;
int BounceGame::exitWaitTimer = 0;
int BounceGame::deathBaseY = 0;
bool BounceGame::isFieldMessageShowing = false;
std::string BounceGame::lastFieldMsg;
int BounceGame::fieldMessageQueue[5] = {-1,-1,-1,-1,-1};
int BounceGame::fieldMessagePointer = 0;
std::vector<std::string> BounceGame::fieldMessageParam;
bool BounceGame::hasFieldMessageParam = false;
bool BounceGame::reqReloadFieldMsg = false;
Image *BounceGame::parallaxImagesRegColors[14] = {};
Image *BounceGame::parallaxImagesStolenColors[14] = {};
Image BounceGame::stolenParallaxImageDescs[14];
int BounceGame::f240F = 0;
int BounceGame::parallaxXOffsets[16];
int BounceGame::parallaxYOffsets[16];
int BounceGame::parallaxImageIndices[16];
int BounceGame::calcScore = 0;

void BounceGame::updateEvents() {
    if (isBlockingEvent) {
        EventObject::updateEvents(events, eventCount);
        isBlockingEvent = false;
    } else {
        rootLevelObj->updateBBox();
        for (GameObject *obj = rootLevelObj; obj != nullptr; obj = obj->getNextNodeDescendToChildren(rootLevelObj)) {
            obj->updatePhysics();
        }
        EventObject::checkBounceEventTrigger(events, eventCount, bounceObj);
        int stolenBefore = EventObject::eventVars[7];
        EventObject::updateEvents(events, eventCount);
        if (EventObject::eventVars[7] != stolenBefore) {
            isFlashToOtherColorMode = false;
            stolenColorsAnimationCountdown = 2000;
            stolenColorsFlashCountdown = 0;
        }
        for (GameObject *collider = rootLevelObj; collider != nullptr; collider = collider->getNextNodeDescendToChildren(rootLevelObj)) {
            if (collider->getObjType() == BounceObject::TYPEID) collider->checkCollisions(rootLevelObj);
        }
        if (reqCameraSnap) {
            GameObject::cameraVelocityX = 0;
            GameObject::cameraVelocityY = 0;
            GameObject::updateCamera(true);
            reqCameraSnap = false;
        } else {
            GameObject::updateCamera(false);
        }
    }
}

__attribute__((section(".itcm.text.bgame"), noinline)) int BounceGame::update(int lastUpdateRes) {
    (void)lastUpdateRes;
    if (reqQuit) GameRuntime::quit();
    if (reqPlayTitleMusic) {
        GameRuntime::playMusic(RES_AUDIO_BGM_TITLE, -1);
        reqPlayTitleMusic = false;
    }
    if (drawUI != nullptr) {
        drawUI->setupSoftkeys();
        drawUI->updateTitleScroll();
    } else if (gameMainState == 4) {
        if (levelPaused) {
            setUI(SCENE_MENU_PAUSE);
            GameRuntime::stopMusic();
        } else if (reqReloadFieldMsg) {
            setUI(SCENE_INFO_FIELD_MESSAGE);
            isBlockingEvent = true;
            isFieldMessageShowing = true;
        } else {
            totalGameTime += GameRuntime::updateDelta;
            waterSingletonFlag = false;
            switch (getPlayerState()) {
                case PLAYER_STATE_PLAY: {
                    bounceObj->zCoord = 0;
                    if (EventObject::eventVars[1] != CONTROLLER_FROZEN) levelTimer += GameRuntime::updateDelta;
                    if (EventObject::eventVars[1] == CONTROLLER_NORMAL) {
                        bool bounceMoving = false;
                        if (GameRuntime::checkButton(KC_LEFT)) { bounceObj->moveLeft(); bounceMoving = true; }
                        if (GameRuntime::checkButton(KC_RIGHT)) { bounceObj->moveRight(); bounceMoving = true; }
                        if (GameRuntime::checkButton(KEY_NUM5) || GameRuntime::checkButton(KEY_NUM2) ||
                            GameRuntime::checkButton(KC_UP) || GameRuntime::checkButton(KEY_SOFTKEY_MIDDLE)) {
                            bounceObj->jump(false);
                            bounceMoving = true;
                        }
                        if (bounceMoving) {
                            if (bounceObj->eyeFrame != 1) bounceObj->eyeFrame = 0;
                            bounceObj->idleAnimStartTimer = 3000;
                        }
                    } else if (EventObject::eventVars[1] == CONTROLLER_CANNON) {
                        if (GameRuntime::checkButton(KC_UP)) currentCannon->rotateUp();
                        if (GameRuntime::checkButton(KC_DOWN)) currentCannon->rotateDown();
                        if (GameRuntime::checkButton(KEY_NUM5) || GameRuntime::checkButton(KEY_SOFTKEY_MIDDLE)) currentCannon->fire();
                    }
                    int i2 = EventObject::eventVars[4];
                    updateEvents();
                    if (EventObject::eventVars[4] == 0 && i2 != 0) bounceObj->resetPhysics();
                    if (bounceObj->localObjectMatrix.translationY < rootLevelObj->allBBoxMinY && getPlayerState() == PLAYER_STATE_WIN) {
                        setPlayerState(PLAYER_STATE_LOSE);
                    }
                    if (eggCount == bonusLevelEggLimit && isBonusLevel(currentLevel)) setPlayerState(PLAYER_STATE_WIN);
                    EventObject::eventVars[3] = bounceObj->ballForme;
                    EventObject::eventVars[4] = (int)bounceObj->curVelocity;
                    EventObject::eventVars[5] = (int)bounceObj->curXVelocity;
                    EventObject::eventVars[6] = (int)bounceObj->curYVelocity;
                    if (stolenColorsAnimationCountdown > 0) {
                        stolenColorsAnimationCountdown -= GameRuntime::updateDelta;
                        stolenColorsFlashCountdown -= GameRuntime::updateDelta;
                        if (stolenColorsFlashCountdown <= 0) {
                            stolenColorsFlashCountdown = abs((mRNG.nextInt() % 200) + 300);
                            isFlashToOtherColorMode = true;
                        }
                        if (stolenColorsAnimationCountdown <= 0) {
                            stolenColorsAnimationCountdown = 0;
                            stolenColorsFlashCountdown = 0;
                            isFlashToOtherColorMode = false;
                            isColorsAreStolen = !isColorsAreStolen;
                        }
                        for (int i = 0; i < 14; i++) {
                            if (GameRuntime::getImageResource(ALL_PARALLAX_IMAGE_IDS[i]) != nullptr) {
                                if ((!isColorsAreStolen || isFlashToOtherColorMode) && (isColorsAreStolen || !isFlashToOtherColorMode)) {
                                    if (parallaxImagesRegColors[i] != nullptr) GameRuntime::replaceImageResource(ALL_PARALLAX_IMAGE_IDS[i], parallaxImagesRegColors[i]);
                                } else if (parallaxImagesStolenColors[i] != nullptr) {
                                    GameRuntime::replaceImageResource(ALL_PARALLAX_IMAGE_IDS[i], parallaxImagesStolenColors[i]);
                                }
                            }
                        }
                    }
                    break;
                }
                case PLAYER_STATE_LOSE:
                    GameRuntime::playMusic(RES_AUDIO_ME_LOSE, 1);
                    setPlayerState(PLAYER_STATE_LOSE_UPDATE);
                    exitWaitTimer = 3000;
                    deathBaseY = bounceObj->localObjectMatrix.translationY;
                    break;
                case PLAYER_STATE_WIN:
                    GameRuntime::playMusic(RES_AUDIO_ME_WIN, 1);
                    setPlayerState(PLAYER_STATE_WIN_UPDATE);
                    exitWaitTimer = 3000;
                    bounceObj->resetPhysics();
                    if (isBonusLevel(currentLevel)) bounceObj->enablePhysics = false;
                    winParticle.emitCircle(20, bounceObj->localObjectMatrix.translationX, bounceObj->localObjectMatrix.translationY, 740, 0, 1840, 230);
                    break;
                case PLAYER_STATE_LOSE_UPDATE:
                    exitWaitTimer -= GameRuntime::updateDelta;
                    bounceObj->updateDeathAnimation();
                    if (exitWaitTimer <= 0) {
                        bounceObj->setPosXY(checkpointPosX, checkpointPosY);
                        reqCameraSnap = true;
                        setPlayerState(PLAYER_STATE_PLAY);
                        bounceObj->fadeColor = (int)0xFF000000;
                        GameRuntime::playMusic(getLevelMusicID(), -1);
                    }
                    break;
                case PLAYER_STATE_WIN_UPDATE:
                    exitWaitTimer -= GameRuntime::updateDelta;
                    bounceObj->jump(true);
                    updateEvents();
                    if (exitWaitTimer <= 0) {
                        int e = getTimerChallengeRank(currentLevel);
                        int d = getCollectionChallengeRank(currentLevel);
                        short highScoreBefore = getLevelGlobalHighScore(currentLevel);
                        bool finalRideBeatenBefore = wasLevelBeaten(13);
                        bool superBounceUnlockedBefore = checkSuperBounceUnlocked();
                        short clearTimeSeconds = (short)(levelTimer / 1000);
                        if (clearTimeSeconds < 1) clearTimeSeconds = 1;
                        int finalScore = (int)((((float)(eggCount * 10000)) * EGG_SCORE_MULTIPLIER_BY_LEVEL[currentLevel]) / ((float)clearTimeSeconds));
                        if (finalScore > 32767) finalScore = 32767;
                        calcScore = (short)finalScore;
                        updateLevelStats(currentLevel, (short)eggCount, clearTimeSeconds, (short)calcScore);
                        if (!isBonusLevel(currentLevel)) {
                            int nextLevel = currentLevel + 1;
                            if (isBonusLevel(nextLevel)) nextLevel++;
                            if (nextLevel <= LEVEL_FANTASTIC_FAIR && !isLevelUnlocked(nextLevel)) unlockLevel(nextLevel);
                        }
                        int bonusChapterNo = 0;
                        for (int bonusLevelIdx = 0; bonusLevelIdx < 6; bonusLevelIdx += 2) {
                            if (getTotalEggCount() >= BONUS_LEVEL_INFO[bonusLevelIdx + 1]) {
                                int bonusId = BONUS_LEVEL_INFO[bonusLevelIdx];
                                if (!isLevelUnlocked(bonusId)) {
                                    unlockLevel(bonusId);
                                    bonusChapterNo = (bonusLevelIdx >> 1) + 1;
                                }
                            }
                        }
                        if (!finalRideBeatenBefore && wasLevelBeaten(GAME_CLEAR_LEVEL)) wasFinalLevelJustBeaten = true;
                        if (!superBounceUnlockedBefore && checkSuperBounceUnlocked()) wasSuperBounceJustUnlocked = true;
                        int e2 = getTimerChallengeRank(currentLevel);
                        if (e2 > e) timerChallengeTrophy = e2;
                        int d2 = getCollectionChallengeRank(currentLevel);
                        if (d2 > d) collectionChallengeTrophy = d2;
                        if (getLevelGlobalHighScore(currentLevel) > highScoreBefore) highScoreBeaten = true;
                        serializeSaveData();
                        if (bonusChapterNo > 0) {
                            reqQuitLevelAfterFieldMessage = true;
                            fieldMessageParam.clear();
                            fieldMessageParam.push_back(std::to_string(bonusChapterNo));
                            hasFieldMessageParam = true;
                            pushFieldMessage(MSG_BONUS_CHAPTER_UNLOCKED);
                        } else {
                            levelEnded();
                        }
                    }
                    break;
                default: break;
            }
            popFieldMessage();
        }
    }
    return 0;
}

int BounceGame::paint(int lastPaintResult, int paintMode) {
    (void)lastPaintResult;
    Graphics *grp = GameRuntime::getGraphicsObj();
    if (gameMainState == 2) {
        if (curSplashId < 0) {
            drawLoadingBar(grp);
            updateLoadingScreen();
        } else {
            grp->setColor((uint32_t)SPLASH_BG_COLORS[curSplashId]);
            grp->fillRect(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
            int splashImageId = SPLASH_IMAGE_IDS[curSplashId];
            GameRuntime::drawImageRes(
                ((GameRuntime::currentWidth - GameRuntime::getImageMapParam(splashImageId, 0)) / 2) + GameRuntime::getImageMapParam(splashImageId, 2),
                ((GameRuntime::currentHeight - GameRuntime::getImageMapParam(splashImageId, 1)) / 2) + GameRuntime::getImageMapParam(splashImageId, 3),
                splashImageId);
            if (GameRuntime::nowMs() - splashScreenStartTime > (uint32_t)SPLASH_SCREEN_DURATIONS[curSplashId]) {
                updateLoadingScreen();
            }
        }
        return 0;
    }
    if (paintMode == 1) {
        if (gameMainState == 4) {
            GameRuntime::setBacklight(true);
            Graphics *graphics = GameRuntime::getGraphicsObj();
            graphics->setClip(0, 0, renderClipWidth, FB_HEIGHT);
            int levelType = getLevelType(currentLevel);
            const short *sArr = f314k, *sArr2 = f311j, *sArr3 = f307i;
            int sCount = 1;
            const short *fixedPosParallaxes = f318l;
            int fixedCount = 0;
            int i4 = 5413606, i5 = 7460351;
            if (levelType == 1) {
                fixedPosParallaxes = f331p; fixedCount = 0;
                i4 = 7263689; i5 = 10485759;
                sArr = f328o; sArr2 = f325n; sArr3 = f322m;
            } else if (levelType == 2) {
                fixedPosParallaxes = f343t; fixedCount = 1;
                i4 = 7737588; i5 = 131610;
                sArr = f340s; sArr2 = f337r; sArr3 = f334q;
            } else {
                sArr = f314k; sArr2 = f311j; sArr3 = f307i;
            }
            if (isBonusLevel(currentLevel)) { i4 = 0xB400BD; i5 = 0xFD8C13; }
            int bgStripeW = GameRuntime::currentWidth;
            int bgHeight = GameRuntime::currentHeight;
            int bgStripeH = GameRuntime::currentHeight / 40;
            int i9 = (i4 >> 16) & 255, i10 = (i4 >> 8) & 255, i11 = i4 & 255;
            int i12 = 65536 / bgHeight;
            int i13 = (((i5 >> 16) & 255) - i9) * i12 * bgStripeH;
            int i14 = (((i5 >> 8) & 255) - i10) * i12 * bgStripeH;
            int i15 = ((i5 & 255) - i11) * i12 * bgStripeH;
            int i16 = i9 << 16, i17 = i10 << 16, i18 = i11 << 16;
            int lastBgColor = ((i9 << 16) | (i10 << 8) | i11);
            for (int bgY = 0; bgY < bgHeight; bgY += bgStripeH) {
                lastBgColor = ((i16 >> 16) << 16) + ((i17 >> 16) << 8) + (i18 >> 16);
                setBGColor(lastBgColor, graphics);
                graphics->fillBandCpu(bgY, bgStripeH);
                i16 += i13; i17 += i14; i18 += i15;
            }
            if (bgHeight < FB_HEIGHT) {
                setBGColor(lastBgColor, graphics);
                graphics->fillBandCpu(bgHeight, FB_HEIGHT - bgHeight);
            }
            int pscale = 1;
            checkReallocParallax((pscale * PARALLAX_MAX_COUNT) + 1);
            mRNG.setSeed(currentLevel + 1);
            if (levelType == 2) {
                drawBGParallax(fixedPosParallaxes, fixedCount, 5, 100, 600, 100, -80, 50, 2 * pscale, -1, graphics);
                drawBGParallax(sArr, 1, 20, 100, GameRuntime::getImageMapParam(sArr[0], 0), 0, -50, 0, 3 * pscale, 0x15113C, graphics);
                drawBGParallax(sArr2, 1, 50, 100, GameRuntime::getImageMapParam(sArr2[0], 0), 0, -30, 0, 3 * pscale, 0x02021A, graphics);
            } else {
                int sArrCount = (levelType == 1) ? 2 : 1;
                drawBGParallax(sArr, sArrCount, 20, 100, 200, 140, -200, 200, PARALLAX_MAX_COUNT * pscale, -1, graphics);
                drawBGParallax(sArr2, 1, 50, 100, 100, 70, -70, 300, PARALLAX_MAX_COUNT * pscale, -1, graphics);
                drawBGParallax(sArr3, 1, 80, 100, 150, 100, -70, 300, PARALLAX_MAX_COUNT * pscale, -1, graphics);
            }
            (void)sCount;

            mRNG.setSeed((int64_t)GameRuntime::nowMs());
            GameObject::drawSceneTree(rootLevelObj, graphics);

            graphics->setClip(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
            GameRuntime::setTextStyle(-3, 1);
            GameRuntime::setTextColor(0, 0);
            GameRuntime::drawImageRes(0, 0, 102);
            int eggLimitX = drawStylizedNumber(32, 7, eggCount, G_LEFT, false) + 32;
            GameRuntime::drawImageRes(eggLimitX, 7, 101);
            drawStylizedNumber(eggLimitX + 9, 7, bonusLevelEggLimit, G_LEFT, false);
            GameRuntime::drawImageRes(GameRuntime::currentWidth, 0, 103);
            int levelSecondTimer = levelTimer / 1000;
            int levelTimeMinutes = levelSecondTimer / 60;
            int levelTimeSeconds = levelSecondTimer % 60;
            int timerSecondsX = ((GameRuntime::currentWidth - 25) - 6) - 1;
            int timerMinutesX = timerSecondsX - drawStylizedNumber(timerSecondsX, 7, levelTimeSeconds, G_RIGHT, true);
            GameRuntime::drawImageResAnchored(timerMinutesX, 7, 100, G_TOP | G_RIGHT);
            drawStylizedNumber(timerMinutesX - 5, 7, levelTimeMinutes, G_RIGHT, false);
            isFlashToOtherColorMode = false;

        }
        if (drawUI != nullptr) drawUI->draw();
    } else if (paintMode == 2) {
        drawLoadingBar(grp);
    }
    return 0;
}

int BounceGame::loadScene(int sceneId, int sceneResult) {
    if (!(sceneId == SCENE_MENU_TITLE || sceneId == SCENE_MENU_PAUSE)) lastMenuOption = 0;
    switch (sceneId) {
        case SCENE_ENTRYPOINT:
            GameRuntime::startLoadScene(SCENE_INIT);
            return 0;
        case SCENE_LOAD_SAVE_DATA:
            if (sceneResult >= 0 && sceneResult < 1) {
                if (sceneResult == 0) {
                    curSplashId = -1;
                    gameMainState = 2;
                    drawUI = nullptr;
                    GameRuntime::resetSoftkeys();
                }
                GameRuntime::loadResource(SPLASH_SCREEN_LAYOUT_RESIDS[sceneResult]);
                return sceneResult + 1;
            } else if (sceneResult != 1) {
                return 0;
            } else {
                unloadLevel();
                if (GameRuntime::isMusicEnabled()) GameRuntime::loadResidentResSet(0);
                int len = 0;
                uint8_t *savedData = GameRuntime::loadFromRecordStore("game", &len);
                if (savedData != nullptr) {
                    deserializeSaveData(savedData);
                    if (!wasLevelBeaten(GAME_CLEAR_LEVEL)) {
                        for (int levelId = LEVEL_IDX_MAX - 1; levelId >= 0; levelId--) {
                            if (!isBonusLevel(levelId) && isLevelUnlocked(levelId)) {
                                selectedLevelId = levelId;
                                break;
                            }
                        }
                    }
                } else {
                    clearSaveData();
                    unlockLevel(0);
                }
                return 0;
            }
        case SCENE_INIT:
            if (sceneResult == 0) return 1;
            if (sceneResult == 1) return 2;
            if (sceneResult != 2) return 0;
            if (drawUI == nullptr || drawUI->uiID == 14) {
                GameRuntime::setMusicEnabled(true);
                GameRuntime::startLoadScene(SCENE_LOAD_SAVE_DATA);
            } else {
                setUI(SCENE_MENU_SOFTLOCK);
            }
            return 0;
        case SCENE_EXIT_LEVEL:
            if (sceneResult == 0) {
                GameRuntime::stopMusic();
                unloadLevel();
                return 1;
            } else if (sceneResult != 1) {
                return 0;
            } else {
                gameMainState = 3;
                setUI(exitLevelReturnScene);
                GameRuntime::playMusic(RES_AUDIO_BGM_TITLE, -1);
                return 0;
            }
        case SCENE_LOAD_LEVEL:
        case 15: {
            if (sceneResult == 0) {
                // Release any previous level state (including restarts) before allocating the new level.
                unloadLevel();
                GameRuntime::stopMusic();
                GameRuntime::unloadResource(RES_GFX_UIMAINMENU);
                GameRuntime::unloadResource(RES_GFX_UILEVELSELECT);
                GameRuntime::loadResource(LEVEL_RESIDS[currentLevel]);
                GameRuntime::loadResource(LEVEL_RESIDS[CANNON_LEVEL_INDEX]);
                GameRuntime::loadResource(RES_GFX_BALLHIGHLIGHT);
                GameRuntime::loadResource(RES_GFX_BALLPARTS);
                GameRuntime::loadResource(RES_GFX_OBJDOOR);
                GameRuntime::loadResource(RES_GFX_OBJLEVER);
                GameRuntime::loadResource(RES_GFX_OBJSIGNBOARD);
                GameRuntime::loadResource(RES_GFX_OBJFRIEND);
                GameRuntime::loadResource(RES_GFX_OBJSTONEWALL);
                GameRuntime::loadResource(RES_GFX_UIPAUSEMENU);
                GameRuntime::loadResource(RES_GFX_ENEMY00CANDLE);
                GameRuntime::loadResource(RES_GFX_ENEMY02MOLE);
                GameRuntime::loadResource(RES_GFX_OBJHYPNOTOID);
                GameRuntime::loadResource(RES_GFX_OBJSPIKE);
                GameRuntime::loadResource(RES_GFX_PARTICLESPLASH);
                GameRuntime::loadResource(RES_GFX_PARTICLECOMMON);
                GameRuntime::loadResource(RES_GFX_BALLBUMPYCRACKS);
                GameRuntime::loadResource(RES_GFX_OBJEGG);
                switch (getLevelType(currentLevel)) {
                    case 0:
                        GameRuntime::loadResource(RES_GFX_LEVELACT01);
                        GameRuntime::loadResource(RES_GFX_OBJCOLORMACHINE);
                        GameRuntime::loadResource(RES_GFX_OBJCOLORMACHINEBROKEN);
                        break;
                    case 1:
                        GameRuntime::loadResource(RES_GFX_LEVELACT02);
                        GameRuntime::loadResource(RES_GFX_OBJCOLORMACHINE);
                        GameRuntime::loadResource(RES_GFX_OBJCOLORMACHINEBROKEN);
                        break;
                    case 2:
                        GameRuntime::loadResource(RES_GFX_LEVELACT03);
                        GameRuntime::loadResource(RES_GFX_OBJCANNON);
                        GameRuntime::loadResource(RES_GFX_OBJCOLORMACHINE);
                        break;
                    default: break;
                }
                int fbSize = BounceObject::BALL_DIMENS_SCREENSPACE[0] * 3;
                ballFramebufferTarget.width = fbSize;
                ballFramebufferTarget.height = fbSize;
                ballFramebufferTarget.argb = (uint32_t *)calloc((size_t)fbSize * fbSize, sizeof(uint32_t));
                ballFramebufferRGB = (uint32_t *)calloc((size_t)fbSize * fbSize, sizeof(uint32_t));
                ballGraphics = new Graphics();
                ballGraphics->resetOffscreen(&ballFramebufferTarget);
                spriteFBTarget.width = 112;
                spriteFBTarget.height = 26;
                spriteFBTarget.argb = (uint32_t *)calloc(112 * 26, sizeof(uint32_t));
                spriteFBRGB = (uint32_t *)calloc(112 * 26, sizeof(uint32_t));
                spriteOffscreenGraphics = new Graphics();
                spriteOffscreenGraphics->resetOffscreen(&spriteFBTarget);
                return 1;
            } else if (sceneResult != 1) {
                return 0;
            } else {
                if (!isLevelActive) {
                    isLevelActive = true;
                    levelPaused = false;
                    loadLevel();
                }
                gameMainState = 4;
                setIngameHID();
                if (!levelPaused) GameRuntime::playMusic(getLevelMusicID(), -1);
                return 0;
            }
        }
        case SCENE_START_NEW_GAME:
            for (int saveIndex = 0; saveIndex < 60; saveIndex++) {
                if ((saveIndex + 1) % 4 != 0) levelSaveData[saveIndex] = 0;
            }
            unlockLevel(0);
            selectedLevelId = 0;
            serializeSaveData();
            isLevelActive = false;
            setUI(SCENE_MENU_LEVEL_SELECT);
            return 0;
        case 21:
        case 22:
            lastMenuOption = ui.getSelectedOption();
            setUI(sceneId);
            return 0;
        case 27:
            return 0;
        case SCENE_CALL_TITLE_MENU:
            if (sceneResult == 0) {
                GameRuntime::unloadResource(SPLASH_SCREEN_LAYOUT_RESIDS[0]);
                return 1;
            } else if (sceneResult != 1) {
                return 0;
            } else {
                gameMainState = 3;
                GameRuntime::playMusic(RES_AUDIO_BGM_TITLE, -1);
                setUI(SCENE_MENU_TITLE);
                return 0;
            }
        default:
            return 0;
    }
}

void BounceGame::loadLevel() {
    // Logic timing is driven by GameRuntime::gameUpdate() at a fixed 60 Hz cadence.
    for (int i = 0; i < 5; i++) fieldMessageQueue[i] = -1;
    fieldMessagePointer = 0;
    isFieldMessageShowing = false;
    reqReloadFieldMsg = false;
    isSuperBounceUnlocked = checkSuperBounceUnlocked();
    GameObject::cameraBounceFactor = 90;
    GameObject::cameraStabilizeSpeed = 140;
    levelTimer = 0;
    totalGameTime = 0;
    eggCount = 0;
    calcScore = 0;
    waterSingletonFlag = false;
    isBlockingEvent = false;
    GameObject::setScreenSpaceMatrixByWindow(GameRuntime::currentWidth, GameRuntime::currentHeight);
    BounceObject::updateScreenSpaceConstants();

    int cannonLevelLen = 0;
    const uint8_t *cannonLevelRaw = getRawLevelData(LEVEL_RESIDS[CANNON_LEVEL_INDEX] - 39, &cannonLevelLen);
    uint8_t *cannonLevel = const_cast<uint8_t *>(cannonLevelRaw);
    int cannonModelMax = GameObject::readShort(cannonLevel, 8);
    cannonModels = (GameObject **)arenaAlloc(sizeof(GameObject *) * cannonModelMax);
    cannonModelCount = cannonModelMax;
    int cmnObjectId = 0;
    int maxVerticesPerObj = 16;
    int pos = 14;
    int cmnKey;
    while ((cmnKey = cannonLevel[pos++]) != 127) {
        int dataSize = GameObject::readShort(cannonLevel, pos);
        pos += 2;
        if (cmnKey == 4) {
            GeometryObject *geometry = new (arenaAlloc(sizeof(GeometryObject))) GeometryObject();
            geometry->setObjectId((short)cmnObjectId);
            geometry->readData(cannonLevel, pos);
            if (geometry->getVertexCount() > maxVerticesPerObj) maxVerticesPerObj = geometry->getVertexCount();
            if (cmnObjectId < cannonModelMax) cannonModels[cmnObjectId] = geometry;
            cmnObjectId++;
        }
        pos += dataSize;
    }

    int levelLen = 0;
    const uint8_t *levelData = getRawLevelData(LEVEL_RESIDS[currentLevel] - 39, &levelLen);
    if (levelData == nullptr) return;
    objectCount = GameObject::readShort(levelData, 8);
    levelObjects = (GameObject **)arenaAlloc(sizeof(GameObject *) * (objectCount > 0 ? objectCount : 1));
    eventCount = GameObject::readShort(levelData, 12);
    events = (EventObject **)arenaAlloc(sizeof(EventObject *) * (eventCount > 0 ? eventCount : 1));
    int currentBytePos = 15;
    int key = levelData[14];
    short objID = 0;
    int eventId = 0;
    bonusLevelEggLimit = 0;
    while (key != 127) {
        int dataLength = GameObject::readShort(levelData, currentBytePos);
        int afterHeaderPos = currentBytePos + 2;
        switch (key) {
            case 4: {
                GeometryObject *geometry = new (arenaAlloc(sizeof(GeometryObject))) GeometryObject();
                geometry->setObjectId(objID);
                geometry->readData(levelData, afterHeaderPos);
                if (geometry->getVertexCount() > maxVerticesPerObj) maxVerticesPerObj = geometry->getVertexCount();
                levelObjects[objID] = geometry;
                break;
            }
            case 6: {
                EventObject *objEv = new (arenaAlloc(sizeof(EventObject))) EventObject();
                objEv->setObjectId(objID);
                objEv->readData(levelData, afterHeaderPos);
                levelObjects[objID] = objEv;
                if (eventId < eventCount) events[eventId++] = objEv;
                break;
            }
            case 8: {
                BounceObject *player = new (arenaAlloc(sizeof(BounceObject))) BounceObject(true);
                bounceObj = player;
                player->setObjectId(objID);
                player->readData(levelData, afterHeaderPos);
                player->initialize();
                levelObjects[objID] = player;
                checkpointPosX = player->localObjectMatrix.translationX;
                checkpointPosY = player->localObjectMatrix.translationY;
                break;
            }
            case 9: {
                SpriteObject *sprite = new (arenaAlloc(sizeof(SpriteObject))) SpriteObject();
                levelObjects[objID] = sprite;
                sprite->setObjectId(objID);
                sprite->readData(levelData, afterHeaderPos);
                sprite->initialize();
                break;
            }
            case 10: {
                WaterObject *water = new (arenaAlloc(sizeof(WaterObject))) WaterObject();
                water->setObjectId(objID);
                water->readData(levelData, afterHeaderPos);
                water->initialize();
                if (water->vertexCount > maxVerticesPerObj) maxVerticesPerObj = water->vertexCount;
                levelObjects[objID] = water;
                break;
            }
            case 11: {
                CannonObject *cannon = new (arenaAlloc(sizeof(CannonObject))) CannonObject();
                cannon->setObjectId(objID);
                cannon->readData(levelData, afterHeaderPos);
                cannon->initialize();
                levelObjects[objID] = cannon;
                break;
            }
            case 12: {
                TrampolineObject *jumpPad = new (arenaAlloc(sizeof(TrampolineObject))) TrampolineObject();
                jumpPad->setObjectId(objID);
                jumpPad->readData(levelData, afterHeaderPos);
                jumpPad->initialize();
                levelObjects[objID] = jumpPad;
                break;
            }
            case 13: {
                EggObject *egg = new (arenaAlloc(sizeof(EggObject))) EggObject();
                egg->setObjectId(objID);
                egg->readData(levelData, afterHeaderPos);
                egg->initialize();
                levelObjects[objID] = egg;
                bonusLevelEggLimit++;
                break;
            }
            case 14: {
                BounceObject *friendObj = new (arenaAlloc(sizeof(BounceObject))) BounceObject(false);
                friendObj->setObjectId(objID);
                friendObj->readData(levelData, afterHeaderPos);
                friendObj->initialize();
                levelObjects[objID] = friendObj;
                break;
            }
            case 15: {
                EnemyObject *enemy = new (arenaAlloc(sizeof(EnemyObject))) EnemyObject();
                enemy->setObjectId(objID);
                enemy->readData(levelData, afterHeaderPos);
                enemy->initialize();
                levelObjects[objID] = enemy;
                bonusLevelEggLimit++;
                break;
            }
            default: {
                GameObject *dummy = new (arenaAlloc(sizeof(GameObject))) GameObject();
                dummy->setObjectId(objID);
                dummy->readData(levelData, afterHeaderPos);
                levelObjects[objID] = dummy;
                break;
            }
        }
        objID++;
        int nextKeyIndex = afterHeaderPos + dataLength;
        currentBytePos = nextKeyIndex + 1;
        key = levelData[nextKeyIndex];
    }
    GameObject::makeObjectLinks(levelObjects, objectCount);
    for (int i = 0; i < objectCount; i++) {
        if (levelObjects[i] && levelObjects[i]->getObjType() == BounceObject::TYPEID) levelObjects[i]->makeIndependent();
    }
    rootLevelObj = levelObjects[0];
    levelObjects = nullptr;
    EggObject *deadEgg = new (arenaAlloc(sizeof(EggObject))) EggObject();
    enemyDeadEgg = deadEgg;
    deadEgg->setObjectId(objID++);
    deadEgg->setParent(rootLevelObj);
    deadEgg->localObjectMatrix.m00 = 65536;
    deadEgg->localObjectMatrix.m01 = 0;
    deadEgg->localObjectMatrix.translationX = 0x7FFFFFFF;
    deadEgg->localObjectMatrix.m10 = 0;
    deadEgg->localObjectMatrix.m11 = 65536;
    deadEgg->localObjectMatrix.translationY = 0x7FFFFFFF;
    deadEgg->renderCalcMatrix.setFromMatrix(&deadEgg->localObjectMatrix);
    deadEgg->initialize();
    winParticle.setObjectId(objID++); winParticle.attachToObject(rootLevelObj);
    waterSplashParticle.setObjectId(objID++); waterSplashParticle.attachToObject(rootLevelObj);
    bubbleParticle.setObjectId(objID++); bubbleParticle.attachToObject(rootLevelObj);
    superBounceParticle.setObjectId(objID++); superBounceParticle.attachToObject(rootLevelObj);
    cannonParticle.setObjectId(objID++); cannonParticle.attachToObject(rootLevelObj);
    eggCollectParticle.setObjectId(objID++); eggCollectParticle.attachToObject(rootLevelObj);
    enemyDeathParticle.setObjectId(objID++); enemyDeathParticle.attachToObject(rootLevelObj);
    colorMachineDestroyParticle.setObjectId(objID++); colorMachineDestroyParticle.attachToObject(rootLevelObj);
    airTunnelParticle.setObjectId(objID++); airTunnelParticle.attachToObject(rootLevelObj);
    GameObject::allocateRenderPool(objID);
    GeometryObject::TEMP_QUAD_XS = (int *)arenaAlloc(sizeof(int) * maxVerticesPerObj);
    GeometryObject::TEMP_QUAD_YS = (int *)arenaAlloc(sizeof(int) * maxVerticesPerObj);
    GeometryObject::tempQuadCapacity = maxVerticesPerObj;
    EventObject::eventVars = (int *)arenaAlloc(sizeof(int) * 72);
    setPlayerState(PLAYER_STATE_PLAY);
    EventObject::eventVars[1] = 0;
    EventObject::eventVars[2] = 0;
    EventObject::eventVars[7] = 0;
    GameObject::cameraTarget = bounceObj;
    GameObject::snapCameraToTarget();
    f240F = GameObject::cameraMatrix.translationY;
    initStolenColorData();
    waterSplashParticle.particleCount = -1;
    bubbleParticle.particleCount = -1;
    cannonParticle.particleCount = -1;
    eggCollectParticle.particleCount = -1;
    enemyDeathParticle.particleCount = -1;
    winParticle.particleCount = -1;
    superBounceParticle.particleCount = -1;
    colorMachineDestroyParticle.particleCount = -1;
    airTunnelParticle.particleCount = -1;
    bounceObj->fadeColor = (int)0xFF000000;
    bool noBonusBeaten = true;
    for (int idx = 0; idx < 6; idx += 2) if (wasLevelBeaten(BONUS_LEVEL_INFO[idx])) noBonusBeaten = false;
    if (noBonusBeaten && isBonusLevel(currentLevel)) pushFieldMessage(MSG_GUIDE_TEXT_3);
    bounceObj->eyeFrame = 0;
    bounceObj->idleAnimStartTimer = 3000;
}

void BounceGame::handleKeyPress(int keyCode) {
    if (drawUI != nullptr) {
        UILayout *uiPtr = drawUI;
        if (uiPtr->uiID == SCENE_MENU_LEVEL_SELECT) {
            switch (keyCode) {
                case KC_LEFT: cycleLevelSelectLeft(uiPtr, true); break;
                case KC_RIGHT: cycleLevelSelectRight(uiPtr, true); break;
                default: break;
            }
        }
        uiPtr->handleKeyCode(keyCode);
    } else if (gameMainState == 2) {
        updateLoadingScreen();
    } else if (gameMainState == 4) {
        switch (keyCode) {
            case KEY_SOFTKEY_RIGHT: levelPaused = true; break;
            case KEY_STAR:
                if (EventObject::eventVars[1] == CONTROLLER_NORMAL && getPlayerState() != PLAYER_STATE_LOSE_UPDATE) {
                    bounceObj->cycleForme();
                }
                break;
            default: break;
        }
    }
}

void BounceGame::onSystemEvent(int eventId) {
    if (eventId == GameRuntime::SYSTEM_EVENT_START) {
        GameRuntime::loadResource(RES_GFX_UIARROWS);
        GameRuntime::loadResource(RES_GFX_UILEVELSTATS);
        GameRuntime::loadResource(RES_GFX_UINUMBERFONT);
        GameRuntime::loadResource(RES_LAYOUT_MENULAYOUTA);
        GameRuntime::loadResource(RES_LAYOUT_INFOLAYOUT);
        GameRuntime::loadResource(-1);
        GameRuntime::loadResource(-2);
        GameRuntime::loadResource(-3);
        GameRuntime::startLoadScene(SCENE_ENTRYPOINT);
    } else if (eventId == GameRuntime::SYSTEM_EVENT_PAUSE && gameMainState == 4) {
        levelPaused = true;
        if (isFieldMessageShowing) {
            reqReloadFieldMsg = true;
            isFieldMessageShowing = false;
            setIngameHID();
        } else if (!reqReloadFieldMsg) {
            lastFieldMsg.clear();
        }
    } else if (eventId == GameRuntime::SYSTEM_EVENT_RESIZE) {
        if (GameRuntime::currentWidth > 0 && GameRuntime::currentHeight > 0) {
            renderClipWidth = GameRuntime::currentWidth;
            renderClipHeight = GameRuntime::currentHeight;
            GameObject::setScreenSpaceMatrixByWindow(GameRuntime::currentWidth, GameRuntime::currentHeight);
            BounceObject::updateScreenSpaceConstants();
        }
    }
}

void BounceGame::changeScene(int sceneId) {
    if (sceneId != SCENE_MENU_TITLE && sceneId != SCENE_MENU_PAUSE) lastMenuOption = 0;
    switch (sceneId) {
        case SCENE_ENTRYPOINT:
        case SCENE_INIT:
        case SCENE_EXIT_LEVEL:
        case SCENE_LOAD_LEVEL:
        case SCENE_START_NEW_GAME:
        case 15:
        case 21:
        case SCENE_MENU_GUIDE:
        case 27:
            GameRuntime::startLoadScene(sceneId);
            break;
        case SCENE_MENU_HIGH_SCORES:
        case SCENE_MENU_NEW_GAME:
        case SCENE_CONFIRM_RESTART_LEVEL:
        case SCENE_CONFIRM_RETURN_LEVEL_SELECT:
        case SCENE_CONFIRM_EXIT_LEVEL:
            lastMenuOption = ui.getSelectedOption();
            // fallthrough
        case SCENE_MENU_TITLE:
        case SCENE_MENU_LEVEL_SELECT:
        case 19:
        case 23:
        case 24:
        case SCENE_MENU_PAUSE:
        case 26:
        case SCENE_INFO_CHAPTER_COMPLETE:
        case SCENE_INFO_GAME_BEATEN:
        case SCENE_INFO_GAME_COMPLETED:
            setUI(sceneId);
            break;
        case SCENE_QUIT_GAME:
            GameRuntime::quit();
            break;
        case SCENE_CLOSE_FIELD_MESSAGE:
            isFieldMessageShowing = false;
            setIngameHID();
            if (reqQuitLevelAfterFieldMessage) {
                reqQuitLevelAfterFieldMessage = false;
                levelEnded();
            }
            break;
        case 13:
            break;
        case SCENE_RESTART_LEVEL:
            resetParallaxStolenColors();
            // fallthrough
        case SCENE_ENTER_LEVEL:
            if (isLevelUnlocked(selectedLevelId)) {
                bookAnimationTime = targetBookAnimationTime;
                isLevelActive = false;
                currentLevel = selectedLevelId;
                GameRuntime::startLoadScene(SCENE_LOAD_LEVEL);
            }
            break;
        case SCENE_UNPAUSE_LEVEL:
            levelPaused = false;
            setIngameHID();
            if (!levelPaused) GameRuntime::playMusic(getLevelMusicID(), -1);
            break;
        case SCENE_OPEN_MORE_GAMES_URL:
            reqPlayTitleMusic = true;
            GameRuntime::stopMusic();
            break;
        default:
            break;
    }
}
