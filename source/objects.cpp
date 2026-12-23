#include "game.h"
#include "gfx_tables.h"
#include "fastmath.h"
#include <math.h>
#include <string.h>

// ---------------------------------------------------------------------------
// SpriteObject
// ---------------------------------------------------------------------------
SpriteObject::SpriteObject() { objType = TYPEID; }

int SpriteObject::readData(const uint8_t *bArr, int pos) {
    pos = GameObject::readData(bArr, pos);
    int count = bArr[pos++] & 255;
    componentCount = count;
    xCoords = (short *)arenaAlloc(sizeof(short) * count);
    yCoords = (short *)arenaAlloc(sizeof(short) * count);
    imageIDs = (short *)arenaAlloc(sizeof(short) * count);
    actionImageIDs = (short *)arenaAlloc(sizeof(short) * count);
    if (count > 0) {
        int bitSize = bArr[pos++] & 255;
        short baseX = readShort(bArr, pos); pos += 2;
        short baseY = readShort(bArr, pos); pos += 2;
        if (bitSize > 0) {
            pos = decomposeBytesToShorts(xCoords, count, baseX, 1, bArr, pos, bitSize);
            pos = decomposeBytesToShorts(yCoords, count, baseY, 1, bArr, pos, bitSize);
        } else {
            for (int i = 0; i < count; i++) { xCoords[i] = baseX; yCoords[i] = baseY; }
        }
        pos = decomposeBytesToShorts(imageIDs, count, 0, 1, bArr, pos, 16);
        for (int i = 0; i < count; i++) actionImageIDs[i] = -1;
    }
    return pos;
}

void SpriteObject::initialize() {
    GameObject::initialize();
    for (int i = 0; i < componentCount; i++) {
        int width = (GameRuntime::getImageMapParam(imageIDs[i], 0) << 16) / GameObject::screenSpaceMatrix.m00;
        int height = (GameRuntime::getImageMapParam(imageIDs[i], 1) << 16) / GameObject::screenSpaceMatrix.m00;
        int a3 = (GameRuntime::getImageMapParam(imageIDs[i], 2) << 16) / GameObject::screenSpaceMatrix.m00;
        int a4 = (GameRuntime::getImageMapParam(imageIDs[i], 3) << 16) / GameObject::screenSpaceMatrix.m00;
        int x = xCoords[i] - a3;
        int endX = width + x;
        int y = yCoords[i] - (height - a4);
        int endY = height + y;
        if (x < bboxMinX) bboxMinX = x;
        if (endX > bboxMaxX) bboxMaxX = endX;
        if (y < bboxMinY) bboxMinY = y;
        if (endY > bboxMaxY) bboxMaxY = endY;
    }
    bboxMinX <<= 16; bboxMaxX <<= 16;
    bboxMinY <<= 16; bboxMaxY <<= 16;
}

int SpriteObject::getAnmMsPerFrame(int i) {
    switch (i) {
        case 474: case 480: case 485: return 150;
        default: return 0;
    }
}

__attribute__((section(".itcm.text.objects"), noinline)) void SpriteObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    GameObject::draw(graphics, rootMatrix);
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
    for (int componentIdx = 0; componentIdx < componentCount; componentIdx++) {
        Matrix::temp.mulVector(xCoords[componentIdx] << 16, yCoords[componentIdx] << 16);
        int xpos = Matrix::vectorMulRslX >> 16;
        int ypos = Matrix::vectorMulRslY >> 16;
        int anmImageId = actionImageIDs[componentIdx];
        if (anmImageId > -1 && anmImageId != 474 && anmImageId != 480 && anmImageId != 485) {
            // Defensive fallback: only the three known animation ids are valid in the
            // original data. Avoid the invalid-id path entirely instead of dividing by a
            // zero frame duration (which made the compiler emit an undefined-instruction trap).
            GameRuntime::drawImageRes(xpos, ypos, imageIDs[componentIdx]);
            continue;
        }
        if (anmImageId > -1) {
            int anmProgress = imageIDs[componentIdx];
            int normalAnmTime = anmProgress != 9999 ? anmProgress : BounceGame::levelTimer;
            int anmTime, fadeColor;
            if (anmProgress > 0 || actionImageIDs[componentIdx] != 474) {
                anmTime = normalAnmTime;
                fadeColor = 0;
            } else {
                anmTime = 1;
                fadeColor = (((abs(anmProgress) * 255) / 1500) & 0xFF) << 24;
            }
            int xposAnim = Matrix::vectorMulRslX >> 16;
            int yposAnim = Matrix::vectorMulRslY >> 16;
            Graphics *orgGraphics = GameRuntime::getGraphicsObj();
            int actYPos;
            if (fadeColor != 0) {
                BounceGame::spriteOffscreenGraphics->resetOffscreen(&BounceGame::spriteFBTarget);
                BounceGame::spriteOffscreenGraphics->setColor(0x0000FF);
                BounceGame::spriteOffscreenGraphics->fillRect(0, 0, BounceGame::spriteFBTarget.width, BounceGame::spriteFBTarget.height);
                GameRuntime::setGraphics(BounceGame::spriteOffscreenGraphics);
                actYPos = BounceGame::spriteFBTarget.height;
                xpos = BounceGame::spriteFBTarget.width >> 1;
            } else {
                actYPos = ypos;
            }
            int anmFrameCount = GameRuntime::getImageAnimationFrameCount(actionImageIDs[componentIdx]);
            int anmFrame;
            if (anmProgress != 9999) {
                int anmLength;
                switch (actionImageIDs[componentIdx]) {
                    case 474: anmLength = 750; break;
                    case 480: case 485: anmLength = 9999; break;
                    default: anmLength = 0; break;
                }
                anmFrame = ((anmLength - anmTime) / getAnmMsPerFrame(actionImageIDs[componentIdx])) % anmFrameCount;
            } else {
                anmFrame = (anmTime / getAnmMsPerFrame(actionImageIDs[componentIdx])) % anmFrameCount;
            }
            if (anmFrame > anmFrameCount - 1) anmFrame = anmFrameCount - 1;
            if (anmFrame < 0) anmFrame = 0;
            GameRuntime::drawAnimatedImageRes(xpos, actYPos, actionImageIDs[componentIdx], anmFrame);
            if (fadeColor != 0) {
                GameRuntime::setGraphics(orgGraphics);
                BounceGame::spriteOffscreenGraphics->getRGBFromOffscreen(BounceGame::spriteFBRGB);
                int total = BounceGame::spriteFBTarget.width * BounceGame::spriteFBTarget.height;
                for (int rgbIdx = 0; rgbIdx < total; rgbIdx++) {
                    if (BounceGame::spriteFBRGB[rgbIdx] == 0xFF0000FF) BounceGame::spriteFBRGB[rgbIdx] = 0;
                    else BounceGame::spriteFBRGB[rgbIdx] -= (uint32_t)fadeColor;
                }
                GameRuntime::getGraphicsObj()->drawRGB(BounceGame::spriteFBRGB, 0, BounceGame::spriteFBTarget.width,
                    xposAnim - (BounceGame::spriteFBTarget.width >> 1),
                    yposAnim - BounceGame::spriteFBTarget.height,
                    BounceGame::spriteFBTarget.width, BounceGame::spriteFBTarget.height, true);
            }
        } else {
            GameRuntime::drawImageRes(xpos, ypos, imageIDs[componentIdx]);
        }
    }
    debugDraw(graphics, 0, rootMatrix);
}

void SpriteObject::updatePhysics() {
    GameObject::updatePhysics();
    for (int i = 0; i < componentCount; i++) {
        if (actionImageIDs[i] > -1) {
            if (imageIDs[i] != 9999) imageIDs[i] -= GameRuntime::updateDelta;
            if (imageIDs[i] > 0) {
            } else if (actionImageIDs[i] != 474) {
                despawn();
                return;
            } else if (imageIDs[i] < -1500) {
                despawn();
                return;
            }
        }
    }
}

void SpriteObject::onPlayerContact() {
    for (int componentIdx = 0; componentIdx < componentCount; componentIdx++) {
        short anmImage = -1;
        short anmLength = 0;
        switch (imageIDs[componentIdx]) {
            case 118: anmImage = 485; anmLength = 9999; break;
            case 334: anmImage = 474; anmLength = 750; break;
            case 342: anmImage = 480; anmLength = 9999; break;
            default: break;
        }
        if (anmImage > -1) {
            actionImageIDs[componentIdx] = anmImage;
            imageIDs[componentIdx] = anmLength;
        }
    }
}

// ---------------------------------------------------------------------------
// TrampolineObject
// ---------------------------------------------------------------------------
TrampolineObject::TrampolineObject() { objType = TYPEID; }

int TrampolineObject::readData(const uint8_t *bArr, int dataPos) {
    dataPos = GameObject::readData(bArr, dataPos);
    imageId = readShort(bArr, dataPos); dataPos += 2;
    basePush = (signed char)bArr[dataPos++];
    progress = 0; period = 0; animFrame = 0;
    int levelType = BounceGame::getLevelType(BounceGame::currentLevel);
    if (levelType == 0) imageId = 497;
    else if (levelType == 1) imageId = 509;
    else if (levelType == 2) imageId = 490;
    return dataPos;
}

void TrampolineObject::initialize() {
    bboxMinX = -(70 << 16);
    bboxMaxX = 70 << 16;
    bboxMinY = 0;
    bboxMaxY = 95 << 16;
}

void TrampolineObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
    GameRuntime::drawAnimatedImageRes(Matrix::temp.translationX >> 16, Matrix::temp.translationY >> 16, imageId, animFrame);
    debugDraw(graphics, 0xFF00FF, rootMatrix);
}

void TrampolineObject::setJumper(BounceObject *j) {
    if (jumper != j) releaseJumper();
    jumper = j;
    jumper->enablePhysics = false;
    jumper->curXVelocity = 0.0f;
    jumper->curYVelocity = 0.0f;
}

void TrampolineObject::releaseJumper() {
    if (jumper != nullptr) {
        jumper->enablePhysics = true;
        jumper->torqueX = 0.0f;
        jumper->torqueY = 0.0f;
        jumper->reqSkipAccelStretch = true;
        if (jumper == BounceGame::bounceObj) {
            EventObject::eventVars[1] = BounceGame::CONTROLLER_NORMAL;
        }
    }
}

void TrampolineObject::onPlayerContact() {
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    int param = (short)GameRuntime::getCompoundSpriteParamEx(
        GameRuntime::getImageIdAfterAnimation(imageId, animFrame), 0);
    int offset = ((param << 16) / GameObject::screenSpaceMatrix.m00) << 16;
    jumper->localObjectMatrix.translationY = GameObject::tmpObjMatrix.translationY - offset;
    if (jumper == BounceGame::bounceObj) {
        EventObject::eventVars[1] = BounceGame::CONTROLLER_FROZEN;
    }
}

void TrampolineObject::updatePhysics() {
    GameObject::updatePhysics();
    if (progress < period) {
        progress += GameRuntime::updateDelta;
        int frameCount = GameRuntime::getImageAnimationFrameCount(imageId);
        if (frameCount < 1) frameCount = 1;
        if (progress >= period - (period / frameCount)) {
            if (!isJumpFinished) {
                isJumpFinished = true;
                jumper->curYVelocity = calcPush;
                releaseJumper();
            }
            animFrame = (frameCount * progress) / period;
        } else {
            animFrame = (frameCount * progress) / period;
            onPlayerContact();
        }
        if (progress >= period) {
            progress = 0; period = 0; animFrame = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// CannonObject
// ---------------------------------------------------------------------------
const int CannonObject::CANNON_FRAME_LENGTHS[3] = {500, 100, 300};
const int CannonObject::CANNON_TOTAL_FRAMES = 900;
const int CannonObject::FIRING_FRAME_LENGTH = 300;

CannonObject::CannonObject() { objType = TYPEID; }

int CannonObject::readData(const uint8_t *data, int dataPos) {
    dataPos = GameObject::readData(data, dataPos);
    bounceObjId = readShort(data, dataPos); dataPos += 2;
    power = (signed char)data[dataPos++];
    reloadCooldown = 0;
    isFacingRight = false;
    animCountdown = 0;
    if (localObjectMatrix.m00 >= 0) isFacingRight = true;
    return dataPos;
}

void CannonObject::initialize() {
    bboxMinX = -(120 << 16); bboxMaxX = 120 << 16;
    bboxMinY = -(120 << 16); bboxMaxY = 120 << 16;
    loadAABBMinX = -(40 << 16); loadAABBMaxX = 40 << 16;
    loadAABBMinY = -(40 << 16); loadAABBMaxY = 40 << 16;
}

void CannonObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    GameObject::draw(graphics, rootMatrix);
    if (animCountdown > 0) {
        int currentCannonFrame = CANNON_TOTAL_FRAMES - animCountdown;
        int frameStartFrames = 0;
        int cannonModelFrame = 0;
        for (int idx = 0; idx < 3 && currentCannonFrame >= CANNON_FRAME_LENGTHS[idx] + frameStartFrames; idx++) {
            frameStartFrames += CANNON_FRAME_LENGTHS[idx];
            cannonModelFrame++;
        }
        if (cannonModelFrame > 2) cannonModelFrame = 2;
        float weight = ((float)(currentCannonFrame - frameStartFrames)) / ((float)CANNON_FRAME_LENGTHS[cannonModelFrame]);
        float weightInv = 1.0f - weight;
        for (int i = 0; i < 3; i++) {
            GeometryObject *lerpL = (GeometryObject *)BounceGame::cannonModels[(cannonModelFrame * 3) + i];
            GeometryObject *morph = (GeometryObject *)BounceGame::cannonModels[i + 9];
            GeometryObject *lerpR = cannonModelFrame == 2 ? (GeometryObject *)BounceGame::cannonModels[i]
                                                          : (GeometryObject *)BounceGame::cannonModels[((cannonModelFrame + 1) * 3) + i];
            for (int vertIdx = 0; vertIdx < morph->vertexCount; vertIdx++) {
                morph->xCoordBuffer[vertIdx] = (int)(((float)lerpL->xCoordBuffer[vertIdx]) * weightInv +
                                                     ((float)lerpR->xCoordBuffer[vertIdx]) * weight);
                morph->yCoordBuffer[vertIdx] = (int)(((float)lerpL->yCoordBuffer[vertIdx]) * weightInv +
                                                     ((float)lerpR->yCoordBuffer[vertIdx]) * weight);
                (void)vertIdx;
            }
            morph->geometryTransformIsDirty = true;
        }
    }
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
    int imageX = Matrix::temp.translationX >> 16;
    int imageY = Matrix::temp.translationY >> 16;
    for (int i = 0; i < 3; i++) {
        GameObject *model = BounceGame::cannonModels[i + 9];
        model->localObjectMatrix.translationX = localObjectMatrix.translationX;
        model->localObjectMatrix.translationY = localObjectMatrix.translationY;
        model->localObjectMatrix.m00 = localObjectMatrix.m00;
        model->localObjectMatrix.m10 = localObjectMatrix.m10;
        model->localObjectMatrix.m01 = localObjectMatrix.m01;
        model->localObjectMatrix.m11 = localObjectMatrix.m11;
        model->setIsDirtyRecursive();
        model->draw(graphics, rootMatrix);
    }
    GameRuntime::drawImageRes(imageX, imageY, 48);
}

void CannonObject::onPlayerContact() {
    if (reloadCooldown == 0 && EventObject::eventVars[1] == BounceGame::CONTROLLER_NORMAL) {
        EventObject::eventVars[1] = BounceGame::CONTROLLER_CANNON;
        BounceGame::currentCannon = this;
        BounceObject *bounce = (BounceObject *)getObjectRoot()->searchByObjId(bounceObjId);
        loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
        if (bounce) {
            bounce->setPosXY(GameObject::tmpObjMatrix.translationX, GameObject::tmpObjMatrix.translationY + 2293760);
            bounce->enablePhysics = false;
            bounce->isVisible = false;
        }
    }
}

void CannonObject::rotateUp() {
    if (animCountdown == 0) {
        Matrix::temp.setRotation(GameRuntime::updateDelta * 0.001f * 3.0f);
        Matrix::temp.translationX = 0;
        Matrix::temp.translationY = 0;
        localObjectMatrix.mul(&Matrix::temp);
        if (isFacingRight && localObjectMatrix.m00 < 0) {
            localObjectMatrix.m00 = 0; localObjectMatrix.m10 = 65536;
            localObjectMatrix.m01 = -65536; localObjectMatrix.m11 = 0;
        }
        if (!isFacingRight && localObjectMatrix.m00 > 0) {
            localObjectMatrix.m00 = 0; localObjectMatrix.m10 = 65536;
            localObjectMatrix.m01 = 65536; localObjectMatrix.m11 = 0;
        }
        setIsDirtyRecursive();
    }
}

void CannonObject::updatePhysics() {
    GameObject::updatePhysics();
    reloadCooldown -= GameRuntime::updateDelta;
    if (reloadCooldown < 0) reloadCooldown = 0;
    if (animCountdown > 0) {
        animCountdown -= GameRuntime::updateDelta;
        if (animCountdown <= FIRING_FRAME_LENGTH && EventObject::eventVars[1] == BounceGame::CONTROLLER_CANNON) {
            BounceObject *bounce = (BounceObject *)getObjectRoot()->searchByObjId(bounceObjId);
            if (bounce) {
                bounce->lastXVelocity = 0.0f;
                bounce->lastYVelocity = 0.0f;
                bounce->curXVelocity = (float)((power * localObjectMatrix.m00) >> 12);
                bounce->curYVelocity = (float)((power * localObjectMatrix.m10) >> 12);
                bounce->isGrounded = false;
                bounce->reqSkipAccelStretch = true;
                bounce->enablePhysics = true;
                bounce->isVisible = true;
                bounce->torqueX = 0.0f;
                bounce->torqueY = 0.0f;
                EventObject::eventVars[1] = BounceGame::CONTROLLER_NORMAL;
                reloadCooldown = 500;
                loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                GameObject::tmpObjMatrix.mulVector(120 << 16, 0);
                int headX = Matrix::vectorMulRslX;
                int headY = Matrix::vectorMulRslY;
                bounce->localObjectMatrix.translationX = headX;
                bounce->localObjectMatrix.translationY = headY;
                bounce->objectMatrixIsDirty = true;
                BounceGame::cannonParticle.emitBlast(10, headX, headY, 800, 200, localObjectMatrix.m00, localObjectMatrix.m10, 30, 800, 200);
            }
        }
        if (animCountdown <= 0) {
            animCountdown = 0;
            for (int meshIdx = 0; meshIdx < 3; meshIdx++) {
                GeometryObject *morph = (GeometryObject *)BounceGame::cannonModels[meshIdx + 9];
                GeometryObject *baseVerts = (GeometryObject *)BounceGame::cannonModels[meshIdx];
                for (int vertIdx = 0; vertIdx < morph->vertexCount; vertIdx++) {
                    morph->xCoordBuffer[vertIdx] = baseVerts->xCoordBuffer[vertIdx];
                    morph->yCoordBuffer[vertIdx] = baseVerts->yCoordBuffer[vertIdx];
                }
                morph->geometryTransformIsDirty = true;
            }
        }
    }
}

void CannonObject::rotateDown() {
    if (animCountdown == 0) {
        Matrix::temp.setRotation(((float)GameRuntime::updateDelta) * 0.001f * -3.0f);
        Matrix::temp.translationX = 0;
        Matrix::temp.translationY = 0;
        localObjectMatrix.mul(&Matrix::temp);
        if (isFacingRight && localObjectMatrix.m01 > 0) {
            localObjectMatrix.m00 = 65536; localObjectMatrix.m10 = 0;
            localObjectMatrix.m01 = 0; localObjectMatrix.m11 = 65536;
        }
        if (!isFacingRight && localObjectMatrix.m01 < 0) {
            localObjectMatrix.m00 = -65536; localObjectMatrix.m10 = 0;
            localObjectMatrix.m01 = 0; localObjectMatrix.m11 = 65536;
        }
        setIsDirtyRecursive();
    }
}

void CannonObject::fire() {
    if (animCountdown == 0) animCountdown = CANNON_TOTAL_FRAMES;
}

// ---------------------------------------------------------------------------
// WaterObject
// ---------------------------------------------------------------------------
WaterObject::WaterObject() { objType = TYPEID; }

int WaterObject::readData(const uint8_t *data, int dataPos) {
    dataPos = GameObject::readData(data, dataPos);
    areaMinX = readShort(data, dataPos);
    areaMaxY = readShort(data, dataPos + 2);
    areaMaxX = readShort(data, dataPos + 4);
    areaMinY = readShort(data, dataPos + 6);
    dataPos += 8;
    gravityYTop = (signed char)data[dataPos++];
    gravityXRight = (signed char)data[dataPos++];
    gravityYBottom = (signed char)data[dataPos++];
    gravityXLeft = (signed char)data[dataPos++];
    dataPos++;
    int cHi = data[dataPos++] & 255;
    int cMid = data[dataPos++] & 255;
    int colorAGB = 0x44000000 | (cHi << 16) | (cMid << 8);
    int red = data[dataPos++] & 255;
    color = colorAGB | red;
    if (red == 16) region = REGION_DEPTHS; else region = REGION_SURFACE;
    if (color != COLOR_AIR_TUNNEL) color = COLOR_WATER;
    areaWidth = (short)(areaMaxX - areaMinX);
    if (isWater() && region == REGION_SURFACE) {
        int maxSplashVerts = (areaWidth * 50) / 100;
        if (maxSplashVerts < 2) maxSplashVerts = 2;
        splashYOffsets = (int8_t *)arenaAlloc(maxSplashVerts);
        maxSplashX = maxSplashVerts << 12;
        ambientParticleTimer = 0;
        vertexCount = maxSplashVerts + 2;
        int maxSplashXCount = maxSplashVerts / 20;
        splashLimit = (maxSplashXCount << 1) + 2;
        splashIntensity = (int *)arenaAlloc(sizeof(int) * splashLimit);
        splashSpread = (int *)arenaAlloc(sizeof(int) * splashLimit);
        splashDirections = (int8_t *)arenaAlloc(splashLimit);
        splashPermanence = (int8_t *)arenaAlloc(splashLimit);
        splashSpeeds = (int *)arenaAlloc(sizeof(int) * splashLimit);
        splashXPos = (int *)arenaAlloc(sizeof(int) * splashLimit);
        for (int i = 2; i <= maxSplashXCount - 2; i++) {
            int length = (((maxSplashVerts - 1) << 12) * i) / maxSplashXCount;
            int inten1 = (((abs(BounceGame::mRNG.nextInt() % 2) + 24) << 12) << 1) / 9;
            insertSplash(inten1, inten1 * 3, -1, ((abs(BounceGame::mRNG.nextInt() % 2) + 10) << 12) / 3, length, 1);
            int inten2 = (((abs(BounceGame::mRNG.nextInt() % 2) + 24) << 12) << 1) / 9;
            insertSplash(inten2, inten2 * 3, 1, ((abs(BounceGame::mRNG.nextInt() % 2) + 10) << 12) / 3, length, 1);
        }
    }
    return dataPos;
}

void WaterObject::initialize() {
    bboxMinX = areaMinX << 16;
    bboxMaxX = areaMaxX << 16;
    bboxMinY = (areaMaxY << 16) - (30 << 16);
    bboxMaxY = (areaMinY << 16) + (30 << 16);
    surfaceY = areaMinY << 16;
}

void WaterObject::insertSplash(int intensity, int spread, int direction, int speed, int xPos, int permanence) {
    for (int newIdx = 0; newIdx < splashLimit; newIdx++) {
        if (splashIntensity[newIdx] == 0) {
            splashIntensity[newIdx] = (intensity * 50) / 100;
            splashSpread[newIdx] = (spread * 50) / 100;
            splashDirections[newIdx] = (int8_t)direction;
            splashPermanence[newIdx] = (int8_t)permanence;
            splashSpeeds[newIdx] = (speed * 50) / 100;
            splashXPos[newIdx] = xPos;
            return;
        }
    }
}

void WaterObject::onBounceSurfaceContact(int xposWeight, float splashIntensityIn, int radius, BounceObject *bounce) {
    if (isWater()) {
        bounceBubbleTimer = 0;
        float splashIntensity = splashIntensityIn;
        if (splashIntensity > 230.0f) splashIntensity = 230.0f;
        else if (splashIntensity < -230.0f) splashIntensity = -230.0f;
        int intensityAbs = (int)fabs((double)splashIntensity);
        if (region == 0) {
            int length = (int)(((int64_t)((vertexCount - 2 - 1) << 12) * (int64_t)xposWeight) >> 16);
            // Original uses splashYOffsets.length - 1 == maxSplashVerts - 1 == vertexCount - 3
            length = (int)(((int64_t)((int)(vertexCount - 3) << 12) * (int64_t)xposWeight) >> 16);
            int i3 = (intensityAbs * 100 << 12) / 1500;
            int i4 = i3 << 1;
            insertSplash(i3, i4, -1, 20480, length - (radius << 2), 0);
            insertSplash(i3, i4, 1, 20480, length + (radius << 2), 0);
        }
        bounce->torqueX /= 3.0f;
        bounce->torqueY /= 3.0f;
        if (region == REGION_SURFACE) {
            loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
            int splashY = GameObject::tmpObjMatrix.translationY + (areaMinY << 16);
            int splashRange = (intensityAbs * 500) / 230;
            int splashParticleCount = (intensityAbs * 6) / 230;
            int splashLifespan = (intensityAbs * 800) / 230;
            BounceGame::waterSplashParticle.emitBurst(splashParticleCount, bounce->localObjectMatrix.translationX, splashY,
                splashRange, splashRange >> 2, 325, 30, splashLifespan, splashLifespan / 6);
            BounceGame::waterSplashParticle.emitBurst(splashParticleCount, bounce->localObjectMatrix.translationX, splashY,
                splashRange, splashRange >> 2, 35, 30, splashLifespan, splashLifespan / 6);
        }
    }
}

void WaterObject::updateBounceSwim(int x, int y, BounceObject *bounce) {
    bounceBubbleTimer += GameRuntime::updateDelta;
    if (!BounceGame::waterSingletonFlag) {
        float xWeight = ((float)(x - bboxMinX)) / ((float)(bboxMaxX - bboxMinX));
        float yWeight = ((float)(y - bboxMinY)) / ((float)(bboxMaxY - bboxMinY));
        int antiGravityX, antiGravityY;
        if (gravityXLeft < gravityXRight) antiGravityX = ((int)(xWeight * (gravityXRight - gravityXLeft))) + gravityXLeft;
        else antiGravityX = ((int)((1.0f - xWeight) * (gravityXLeft - gravityXRight))) + gravityXRight;
        if (gravityYBottom < gravityYTop) antiGravityY = ((int)(yWeight * (gravityYTop - gravityYBottom))) + gravityYBottom;
        else antiGravityY = ((int)((1.0f - yWeight) * (gravityYBottom - gravityYTop))) + gravityYTop;
        bounce->gravityX += (float)(antiGravityX << 5);
        bounce->gravityY += (float)(antiGravityY << 5);
        if (bounce->torqueX > 0.0f) {
            bounce->torqueX -= (GameRuntime::updateDelta * bounce->torqueX) / 400.0f;
            if (bounce->torqueX < 0.0f) bounce->torqueX = 0.0f;
        } else if (bounce->torqueX < 0.0f) {
            bounce->torqueX -= (GameRuntime::updateDelta * bounce->torqueX) / 400.0f;
            if (bounce->torqueX > 0.0f) bounce->torqueX = 0.0f;
        }
        if (bounce->torqueY > 0.0f) {
            bounce->torqueY -= (GameRuntime::updateDelta * bounce->torqueY) / 400.0f;
            if (bounce->torqueY < 0.0f) bounce->torqueY = 0.0f;
        } else if (bounce->torqueY < 0.0f) {
            bounce->torqueY -= (GameRuntime::updateDelta * bounce->torqueY) / 400.0f;
            if (bounce->torqueY > 0.0f) bounce->torqueY = 0.0f;
        }
        if (isWater()) {
            float invGravity = 1.0f / BounceObject::GRAVITY[bounce->ballForme];
            float slowdown = GameRuntime::updateDelta * 0.0014f;
            if (bounce->curXVelocity > 0.0f) {
                bounce->curXVelocity -= (bounce->curXVelocity * invGravity) * slowdown;
                if (bounce->curXVelocity < 0.0f) bounce->curXVelocity = 0.0f;
            } else {
                bounce->curXVelocity -= (bounce->curXVelocity * invGravity) * slowdown;
                if (bounce->curXVelocity > 0.0f) bounce->curXVelocity = 0.0f;
            }
            if (bounce->curYVelocity > 0.0f) {
                bounce->curYVelocity -= (invGravity * bounce->curYVelocity) * slowdown;
                if (bounce->curYVelocity < 0.0f) bounce->curYVelocity = 0.0f;
            } else {
                bounce->curYVelocity -= (invGravity * bounce->curYVelocity) * slowdown;
                if (bounce->curYVelocity > 0.0f) bounce->curYVelocity = 0.0f;
            }
            if (bounceBubbleTimer > 150) {
                loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                BounceGame::bubbleParticle.bubblePopY = GameObject::tmpObjMatrix.translationY + (areaMinY << 16);
                BounceGame::bubbleParticle.maxVelocityY = 60000;
                BounceGame::bubbleParticle.emitTrail(EventObject::eventVars[4] / 60,
                    bounce->localObjectMatrix.translationX, bounce->localObjectMatrix.translationY,
                    BounceObject::BALL_DIMENS[0] << 15, 0, 0, 0, 0, 4000, 666);
                bounceBubbleTimer = 0;
            }
            bounce->zCoord = 8;
        }
        BounceGame::waterSingletonFlag = true;
    }
}

__attribute__((section(".itcm.text.objects"), noinline)) void WaterObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    int delta = GameRuntime::getFrameDeltaMs();
    if (isWater()) {
        if (!BounceGame::levelPaused) {
            ambientParticleTimer += delta;
            if (ambientParticleTimer > 150) {
                loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                int swimPosXMin = GameObject::tmpObjMatrix.translationX + (areaMinX << 16);
                int swimPosXMax = GameObject::tmpObjMatrix.translationX + (areaMaxX << 16);
                int swimPosYMin = GameObject::tmpObjMatrix.translationY + (areaMaxY << 16);
                BounceGame::bubbleParticle.bubblePopY = GameObject::tmpObjMatrix.translationY + (areaMinY << 16);
                BounceGame::bubbleParticle.maxVelocityY = 60000;
                BounceGame::bubbleParticle.emitIndependentBursts(1, swimPosXMin, swimPosYMin, swimPosXMax, swimPosYMin, 0, 0, 0, 0, 4000, 666);
                ambientParticleTimer = 0;
            }
        }
        if (!BounceGame::levelPaused && region == REGION_SURFACE) {
            splashTimer += delta;
            int offCount = vertexCount - 2;
            int8_t *offsets = splashYOffsets;
            memset(offsets, 0, (size_t)offCount);
            const int maxSplashCols = maxSplashX >> 12;
            for (int splashIdx = 0; splashIdx < splashLimit; splashIdx++) {
                int intensity = splashIntensity[splashIdx];
                if (intensity == 0) continue;
                int spread = splashSpread[splashIdx];
                int speed = splashSpeeds[splashIdx];
                int dir = splashDirections[splashIdx];
                int perm = splashPermanence[splashIdx];
                int xpos = splashXPos[splashIdx];
                if (perm != 1) {
                    intensity -= ((delta * 28) >> 3);
                    spread -= ((delta * 12) >> 3);
                    speed -= ((delta * 4) >> 3);
                }
                xpos += ((dir * speed) * delta) >> 6;
                if (spread <= 0 || speed <= 0) intensity = 0;
                if (intensity <= 0) {
                    intensity = 0;
                } else if (xpos < 0 || (xpos >> 12) >= maxSplashCols) {
                    dir = -dir;
                    if (xpos < 0) xpos = 0;
                    else xpos = (maxSplashCols - 1) << 12;
                    if (perm != 1) {
                        intensity -= (((delta << 1) * 28) >> 3);
                        spread -= (((delta << 1) * 12) >> 3);
                        speed -= (((delta << 1) * 4) >> 3);
                    }
                }
                splashIntensity[splashIdx] = intensity;
                splashSpread[splashIdx] = spread;
                splashSpeeds[splashIdx] = speed;
                splashDirections[splashIdx] = (int8_t)dir;
                splashXPos[splashIdx] = xpos;
                int baseSplash;
                if (intensity > 0 && (baseSplash = xpos >> 12) >= 0 && baseSplash < offCount) {
                    offsets[baseSplash] = (int8_t)(offsets[baseSplash] + (intensity >> 12));
                    int maxSpread = spread >> 12;
                    if (maxSpread == 0) maxSpread = 1;
                    int i14 = 180 / maxSpread;
                    const short *sinTab = BounceGame::SIN_COS_TABLE;
                    int peak = baseSplash;
                    int left = baseSplash - 1;
                    int right = baseSplash + 1;
                    for (int sIdx = 1; sIdx < maxSpread; sIdx++) {
                        int increment = ((intensity * ((sinTab[(i14 * sIdx) + 90] + 360) >> 1)) / 360) >> 12;
                        if (left >= 0) offsets[left] = (int8_t)(offsets[left] + increment);
                        if (right < offCount) offsets[right] = (int8_t)(offsets[right] + increment);
                        left--; right++;
                    }
                    (void)peak;
                }
            }
            for (int i = 1; i < offCount - 1; i++) {
                int8_t mid = offsets[i];
                if (offsets[i - 1] < mid && offsets[i + 1] < mid) offsets[i] = (int8_t)(mid - 1);
            }
        }
        loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
        Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
        Matrix::temp.mulVector(areaMinX << 16, areaMinY << 16);
        int minx = Matrix::vectorMulRslX >> 16;
        int miny = Matrix::vectorMulRslY >> 16;
        Matrix::temp.mulVector(areaMaxX << 16, areaMaxY << 16);
        int maxx = Matrix::vectorMulRslX >> 16;
        int maxy = Matrix::vectorMulRslY >> 16;
        int width = maxx - minx;
        int offCount = vertexCount - 2;
        if (region == REGION_SURFACE) {
            int length = (((width << 8) << 10) / offCount) >> 8;
            int *xPoints = GeometryObject::TEMP_QUAD_XS;
            int *yPoints = GeometryObject::TEMP_QUAD_YS;
            xPoints[0] = maxx; yPoints[0] = maxy;
            xPoints[1] = minx; yPoints[1] = maxy;
            int nPoints = 2;
            int vertIdx = 2;
            const int totalVerts = offCount + 2;
            const int8_t *offPtr = splashYOffsets;
            while (vertIdx < totalVerts) {
                if (vertIdx > 2) {
                    int8_t lastSplashY = offPtr[vertIdx - 2];
                    int scan = vertIdx + 1;
                    while (scan < totalVerts && offPtr[scan - 2] == lastSplashY) { ++scan; ++vertIdx; }
                }
                if (vertIdx == offCount + 1) {
                    xPoints[nPoints] = maxx; yPoints[nPoints] = miny;
                } else {
                    xPoints[nPoints] = minx + (((vertIdx - 2) * length) >> 10);
                    yPoints[nPoints] = miny - ((offPtr[vertIdx - 2] * length) >> 10);
                }
                nPoints++;
                vertIdx++;
            }
            graphics->fillPolygonARGB(xPoints, yPoints, nPoints, (uint32_t)BounceGame::getStolenColorIfApplicable(color));
        } else {
            int *polyX = GeometryObject::TEMP_QUAD_XS;
            int *polyY = GeometryObject::TEMP_QUAD_YS;
            polyX[0] = minx; polyY[0] = miny;
            polyX[1] = maxx; polyY[1] = miny;
            polyX[2] = maxx; polyY[2] = maxy;
            polyX[3] = minx; polyY[3] = maxy;
            graphics->fillPolygonARGB(polyX, polyY, 4, (uint32_t)BounceGame::getStolenColorIfApplicable(color));
        }
    } else if (!BounceGame::levelPaused) {
        ambientParticleTimer += delta;
        if (ambientParticleTimer > 150) {
            loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
            int leftX = GameObject::tmpObjMatrix.translationX + (areaMinX << 16);
            int rightX = GameObject::tmpObjMatrix.translationX + (areaMaxX << 16);
            int topY = GameObject::tmpObjMatrix.translationY + (areaMaxY << 16);
            int bottomY = GameObject::tmpObjMatrix.translationY + (areaMinY << 16);
            int horizontalGravity = abs(gravityXLeft);
            if (abs(gravityXRight) > horizontalGravity) horizontalGravity = abs(gravityXRight);
            int verticalGravity = abs(gravityYTop);
            if (abs(gravityYBottom) > verticalGravity) verticalGravity = abs(gravityYBottom);
            int dispBase, airEmitDir, airYMax, airXMin, airYMin, airXMax;
            if (gravityXLeft + gravityXRight > 0) {
                dispBase = horizontalGravity << 7; airEmitDir = 90;
                airYMax = bottomY; airXMin = leftX; airYMin = topY; airXMax = leftX;
            } else if (gravityXLeft + gravityXRight < 0) {
                dispBase = horizontalGravity << 7; airEmitDir = 270;
                airYMax = bottomY; airXMin = rightX; airYMin = topY; airXMax = rightX;
            } else if (gravityYTop + gravityYBottom > 0) {
                dispBase = verticalGravity << 7; airEmitDir = 0;
                airYMax = topY; airXMin = leftX; airYMin = topY; airXMax = rightX;
            } else {
                dispBase = verticalGravity << 7; airEmitDir = 180;
                airYMax = bottomY; airXMin = leftX; airYMin = bottomY; airXMax = rightX;
            }
            (void)airYMax;
            BounceGame::airTunnelParticle.emitIndependentBursts(1, airXMin, airYMin, airXMax, airYMax, dispBase, dispBase / 8, airEmitDir, 0, 2000, 333);
            ambientParticleTimer = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// EnemyObject
// ---------------------------------------------------------------------------
const int EnemyObject::ENEMY_MOTION_SPEEDS[4] = {6000, 4000, 4000, 10000};
const int EnemyObject::ENEMY_WIDTHS[4] = {50, 100, 100, 150};
const int EnemyObject::ENEMY_HEIGHTS[4] = {100, 50, 80, 150};

EnemyObject::EnemyObject() { objType = TYPEID; }

static int fp64ToLp32(double d) { return (int)(d * 65536.0); }

void EnemyObject::killAndDropEgg() {
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    int posX = GameObject::tmpObjMatrix.translationX;
    int posY = GameObject::tmpObjMatrix.translationY;
    BounceGame::enemyDeathParticle.emitCircle(10, posX, ((ENEMY_HEIGHTS[enemyType] << 16) >> 1) + posY, 370, 0, 920, 230);
    despawn();
    BounceGame::enemyDeadEgg->localObjectMatrix.translationX = posX;
    BounceGame::enemyDeadEgg->localObjectMatrix.translationY = posY + (30 << 16);
    BounceGame::enemyDeadEgg->renderCalcMatrix.setFromMatrix(&localObjectMatrix);
    BounceGame::enemyDeadEgg->objectMatrixIsDirty = true;
    BounceGame::enemyDeadEgg->recalcAbsObjectMatrix();
    BounceGame::enemyDeadEgg->renderCalcMatrix.invert(&BounceGame::enemyDeadEgg->inverseRenderCalcMatrix);
}

void EnemyObject::bounceAwayPlayerOnStomp() {
    if (BounceGame::bounceObj->curYVelocity < 0.0f) {
        BounceGame::bounceObj->curYVelocity = -BounceGame::bounceObj->curYVelocity * 0.5f;
        BounceGame::bounceObj->curXVelocity *= 0.7f;
    } else {
        BounceGame::bounceObj->curXVelocity = -BounceGame::bounceObj->curXVelocity * 0.5f;
        BounceGame::bounceObj->curYVelocity *= 0.7f;
    }
}

int EnemyObject::readData(const uint8_t *data, int dataPos) {
    int a = GameObject::readData(data, dataPos);
    movePoint1X = (readShort(data, a) << 16) + localObjectMatrix.translationX;
    movePoint1Y = (readShort(data, a + 2) << 16) + localObjectMatrix.translationY;
    movePoint2X = (readShort(data, a + 4) << 16) + localObjectMatrix.translationX;
    movePoint2Y = (readShort(data, a + 6) << 16) + localObjectMatrix.translationY;
    a += 8;
    enemyType = (signed char)data[a++];
    curMovePoint = 0;
    rechargeTimer = 0;
    molePeekTimer = 0;
    facingLeft = false;
    if (movePoint1X < movePoint2X) facingLeft = true;
    propelType = 1;
    moleWaitTimer = 2000;
    state = 1;
    molePeekPeriod = 800;
    moleIsVulnerable = false;
    if (enemyType == TYPE_STALKER_UNUSED) {
        rechargeTimer = STALKER_RECHARGE_TIME;
        stalkerInitX = localObjectMatrix.translationX;
        stalkerInitY = localObjectMatrix.translationY;
        movePoint1X = stalkerInitX; movePoint1Y = stalkerInitY;
        movePoint2X = stalkerInitX; movePoint2Y = stalkerInitY;
    }
    return a;
}

void EnemyObject::initialize() {
    bboxMinX = (-ENEMY_WIDTHS[enemyType]) << 15;
    bboxMaxX = ENEMY_WIDTHS[enemyType] << 15;
    bboxMinY = 0;
    bboxMaxY = ENEMY_HEIGHTS[enemyType] << 16;
}

void EnemyObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
    int posX = Matrix::temp.translationX >> 16;
    int posY = Matrix::temp.translationY >> 16;
    switch (enemyType) {
        case TYPE_CANDLE:
            GameRuntime::drawAnimatedImageRes(posX, posY, 467, (BounceGame::levelTimer / 50) % 6);
            break;
        case TYPE_BUMPER_UNUSED:
            if (facingLeft) GameRuntime::drawImageRes(posX, posY, -41);
            else GameRuntime::drawImageRes(posX, posY, -42);
            break;
        case TYPE_MOLE:
            if (state != 0) {
                int clipX = graphics->getClipX();
                int clipY = graphics->getClipY();
                int clipW = graphics->getClipWidth();
                int clipH = graphics->getClipHeight();
                int i3 = posY - clipY;
                if (i3 > clipH) i3 = clipH;
                graphics->setClip(clipX, clipY, clipW, i3);
                int molePeekY = (molePeekTimer * 61) / molePeekPeriod;
                if (facingLeft) GameRuntime::drawImageRes(posX, (posY + 61) - molePeekY, 189);
                else GameRuntime::drawImageRes(posX, (posY + 61) - molePeekY, 194);
                graphics->setClip(clipX, clipY, clipW, clipH);
            }
            GameRuntime::drawAnimatedImageRes(posX, posY, 504, state == 0 ? (BounceGame::levelTimer / 150) % 4 : 0);
            break;
        case TYPE_STALKER_UNUSED:
            GameRuntime::drawImageRes(posX, posY, -28);
            break;
        default: break;
    }
    debugDraw(graphics, 0xFF0000, rootMatrix);
}

void EnemyObject::onPlayerContact() {
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    int myX = GameObject::tmpObjMatrix.translationX;
    int bounceX = BounceGame::bounceObj->localObjectMatrix.translationX;
    if (rechargeTimer <= 0 && propelType == 0 && state == 1) {
        rechargeTimer = 500;
        if (myX < bounceX) {
            BounceGame::bounceObj->pushX += 200.0f;
            BounceGame::bounceObj->pushY += 400.0f;
        } else {
            BounceGame::bounceObj->pushX -= 200.0f;
            BounceGame::bounceObj->pushY += 400.0f;
        }
        BounceGame::bounceObj->curXVelocity = 0.0f;
        BounceGame::bounceObj->curYVelocity = 0.0f;
    } else if (propelType == 1) {
        if (myX < bounceX) BounceGame::bounceObj->pushX += 100.0f;
        else BounceGame::bounceObj->pushX -= 100.0f;
        BounceGame::bounceObj->curXVelocity = 0.0f;
        BounceGame::bounceObj->curYVelocity = 0.0f;
    }
}

void EnemyObject::onPlayerHit() {
    switch (enemyType) {
        case TYPE_CANDLE:
            if (rechargeTimer <= 0) {
                loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                if (GameObject::tmpObjMatrix.translationX < BounceGame::bounceObj->localObjectMatrix.translationX)
                    BounceGame::bounceObj->pushX += 500.0f;
                else BounceGame::bounceObj->pushX -= 500.0f;
                BounceGame::bounceObj->curXVelocity = 0.0f;
                BounceGame::bounceObj->curYVelocity = 0.0f;
                rechargeTimer = 500;
            }
            break;
        case TYPE_BUMPER_UNUSED:
            if (BounceGame::bounceObj->ballForme == BounceObject::FORME_BUMPY_CRACKS) killAndDropEgg();
            else BounceGame::setPlayerState(1);
            break;
        case TYPE_MOLE:
            if (rechargeTimer <= 0 && propelType == 0 && state == 0) {
                molePeekTimer = 0; state = 1; molePeekPeriod = 200;
            }
            break;
        case TYPE_STALKER_UNUSED:
            BounceGame::setPlayerState(1);
            localObjectMatrix.translationX = stalkerInitX;
            localObjectMatrix.translationY = stalkerInitY;
            movePoint1X = stalkerInitX; movePoint1Y = stalkerInitY;
            movePoint2X = stalkerInitX; movePoint2Y = stalkerInitY;
            break;
        default: break;
    }
}

__attribute__((section(".itcm.text.objects"), noinline)) void EnemyObject::updatePhysics() {
    setIsDirtyRecursive();
    GameObject::updatePhysics();
    if (BounceGame::currentLevel != LEVEL_FINAL_RIDE || EventObject::eventVars[8] != 5) {
        int tx = localObjectMatrix.translationX;
        int ty = localObjectMatrix.translationY;
        if (rechargeTimer > 0) {
            rechargeTimer -= GameRuntime::updateDelta;
            if (rechargeTimer <= 0) {
                rechargeTimer = 0;
                if (enemyType == TYPE_STALKER_UNUSED) {
                    rechargeTimer = STALKER_RECHARGE_TIME;
                    movePoint2X = movePoint1X; movePoint2Y = movePoint1Y;
                    int i7 = movePoint2X - tx;
                    int i8 = movePoint2Y - ty;
                    float f = (float)(i7 >> 16);
                    float f2 = (float)(i8 >> 16);
                    int sqrtv = fp64ToLp32((double)fastSqrtF(f * f + f2 * f2));
                    int i9 = (STALKER_RECHARGE_TIME << 1) * ENEMY_MOTION_SPEEDS[enemyType];
                    if (i9 > sqrtv) {
                        double d = (double)i9 / (double)sqrtv;
                        movePoint2X = ((int)(((double)i7) * (d - 1.0))) + movePoint2X;
                        movePoint2Y += (int)((d - 1.0) * ((double)i8));
                    }
                    movePoint1X = BounceGame::bounceObj->localObjectMatrix.translationX;
                    movePoint1Y = BounceGame::bounceObj->localObjectMatrix.translationY;
                }
            }
        }
        if (enemyType == TYPE_STALKER_UNUSED) {
            int i10 = movePoint2X - tx;
            int i11 = movePoint2Y - ty;
            float f3 = (float)(i10 >> 16);
            float f4 = (float)(i11 >> 16);
            int sqrt2 = fp64ToLp32((double)fastSqrtF(f3 * f3 + f4 * f4));
            if (sqrt2 != 0) {
                double d2 = ((double)(ENEMY_MOTION_SPEEDS[enemyType] * GameRuntime::updateDelta)) / ((double)sqrt2);
                tx += (int)(((double)i10) * d2);
                ty += (int)(((double)i11) * d2);
            }
        } else {
            if (enemyType == TYPE_MOLE) {
                if (moleWaitTimer > 0) {
                    moleWaitTimer -= GameRuntime::updateDelta;
                    if (moleWaitTimer <= 0) {
                        if (propelType == 0) {
                            propelType = 1; moleWaitTimer = 2000; state = 1; molePeekPeriod = 800;
                        } else {
                            propelType = 0; moleWaitTimer = 5000; state = 2; molePeekPeriod = 800; moleIsVulnerable = true;
                        }
                    }
                }
                if (state == 1) {
                    molePeekTimer += GameRuntime::updateDelta;
                    if (molePeekTimer >= molePeekPeriod) {
                        if (propelType == 0) { state = 2; molePeekPeriod = 200; }
                        molePeekTimer = molePeekPeriod;
                    }
                } else if (state == 2) {
                    molePeekTimer -= GameRuntime::updateDelta;
                    if (molePeekTimer <= 0) { state = 0; molePeekTimer = 0; moleIsVulnerable = false; }
                }
            }
            int targetTX, targetTY, otherMovePointX;
            if (curMovePoint == 0) {
                targetTX = movePoint1X; targetTY = movePoint1Y; otherMovePointX = movePoint2X;
            } else {
                targetTX = movePoint2X; targetTY = movePoint2Y; otherMovePointX = movePoint1X;
            }
            if (enemyType == TYPE_CANDLE && abs(tx - targetTX) > (70 << 16) && abs(tx - otherMovePointX) > (70 << 16)) {
                loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                int myAbsX = GameObject::tmpObjMatrix.translationX;
                int bounceX = BounceGame::bounceObj->localObjectMatrix.translationX;
                if (abs(bounceX - myAbsX) < (120 << 16) && ((myAbsX < bounceX && targetTX < tx) || (myAbsX > bounceX && targetTX > tx))) {
                    if (curMovePoint == 0) {
                        targetTX = movePoint2X; targetTY = movePoint2Y; curMovePoint = 1;
                    } else {
                        targetTX = movePoint1X; targetTY = movePoint1Y; curMovePoint = 0;
                    }
                }
            }
            int xdiff = targetTX - tx;
            int ydiff = targetTY - ty;
            float f5 = (float)(xdiff >> 16);
            float f6 = (float)(ydiff >> 16);
            int distToTarget = fp64ToLp32((double)fastSqrtF(f5 * f5 + f6 * f6));
            bool xDone = false, yDone = false;
            if (distToTarget != 0) {
                double d3 = ((double)(GameRuntime::updateDelta * ENEMY_MOTION_SPEEDS[enemyType])) / ((double)distToTarget);
                int i16 = (int)(xdiff * d3);
                int i17 = (int)(ydiff * d3);
                tx += i16; ty += i17;
                if ((i16 >= 0 && tx >= targetTX) || (i16 <= 0 && tx <= targetTX)) { xDone = true; tx = targetTX; }
                if ((i17 >= 0 && ty >= targetTY) || (i17 <= 0 && ty <= targetTY)) { yDone = true; ty = targetTY; }
            }
            if ((xDone && yDone) || distToTarget == 0) {
                tx = targetTX; ty = targetTY;
                curMovePoint = (curMovePoint == 0) ? 1 : 0;
            }
        }
        if (enemyType != TYPE_MOLE || (enemyType == TYPE_MOLE && propelType == 0 && state == 0)) {
            facingLeft = localObjectMatrix.translationX < tx;
            localObjectMatrix.translationX = tx;
            localObjectMatrix.translationY = ty;
            renderMatrixIsDirty = true;
            objectMatrixIsDirty = true;
        }
    }
}

void EnemyObject::stomp() {
    switch (enemyType) {
        case TYPE_CANDLE:
            bounceAwayPlayerOnStomp();
            killAndDropEgg();
            break;
        case TYPE_MOLE:
            bounceAwayPlayerOnStomp();
            killAndDropEgg();
            break;
        default: break;
    }
}
