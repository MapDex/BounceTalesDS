#include "game.h"
#include "fastmath.h"
#include <math.h>
#include <string.h>

const int BounceObject::BALL_DIMENS[3] = {20, 20, 20};
int BounceObject::BALL_DIMENS_SCREENSPACE[3] = {14, 14, 14};
const float BounceObject::BASE_GRAVITY_X = 0.0f;
const float BounceObject::BASE_GRAVITY_Y = -400.0f;
const float BounceObject::GRAVITY[3] = {1.0f, 1.4f, 0.5f};
const float BounceObject::FRICTION[3] = {0.6f, 0.3f, 0.6f};
const float BounceObject::RICOCHET_FACTOR[3] = {0.1f, 0.1f, 0.1f};
const float BounceObject::MOVEMENT_ACCELERATION[3] = {500.0f, 350.0f, 312.5f};
const float BounceObject::MAXIMUM_MOVEMENT_SPEED[3] = {280.0f, 350.0f, 150.0f};
const float BounceObject::MIDAIR_MOVEMENT_SUPPRESSION[3] = {1.5f, 2.5f, 1.2f};
const float BounceObject::JUMP_ACCELERATION[3] = {288.0f, 255.0f, 162.5f};
const float BounceObject::MAX_JUMP_SLOPE_INV[3] = {
    (float)cos(0.9599310755729675), (float)cos(0.9599310755729675), (float)cos(0.9599310755729675)
};
const int BounceObject::EYE_ANIMATION_IMAGE_IDS[5] = {458, 460, 454, 452, 456};
const int BounceObject::WOLLY_SEGMENT_COLORS[6] = {0xEDEDED, 0x0064BC, 0xEDEDED, 0xE11900, 0xEDEDED, 0xE8DF05};
const short BounceObject::BUMPY_CRACKS_ROTATION_SPRITES[32] = {
    211, 212, 223, 234, 237, 238, 239, 240, 241, 242, 213,
    214, 215, 216, 217, 218, 219, 220, 221, 222, 224, 225,
    226, 227, 228, 229, 230, 231, 232, 233, 235, 236
};
bool BounceObject::reverseCollision = false;
int BounceObject::collPointX = 0;
int BounceObject::collPointY = 0;
int BounceObject::collisionWeight = 0;

static inline int fp32ToLp32(float v) { return (int)(v * 65536.0f); }

BounceObject::BounceObject(bool isPlayer) {
    objType = TYPEID;
    this->isPlayer = isPlayer;
    idleAnimStartTimer = 0;
    eyeFrame = 101; // will be set by loadLevel (Java leaves field default 0; set 0)
    eyeFrame = 0;
    idleAnimTimer = 0;
    isVisible = true;
    fadeColor = 0;
    enablePhysics = true;
    isGrounded = false;
    airTimeCounter = 0.0f;
    curXVelocity = curYVelocity = curVelocity = 0.0f;
    lastXVelocity = lastYVelocity = 0.0f;
    slopeSinAbs = slopeCosAbs = 0.0f;
    torqueFalloff = 0.5f;
    torqueX = torqueY = 0.0f;
    rotation = 0.0f;
    gravityX = gravityY = pushX = pushY = 0.0f;
    ballForme = 0;
    reqSkipAccelStretch = false;
    collPointCount = 0;
    superBounceParticleTimer = 0;
}

void BounceObject::initialize() {
    bboxMinX = (-BALL_DIMENS[ballForme]) << 16;
    bboxMaxX = BALL_DIMENS[ballForme] << 16;
    bboxMinY = (-BALL_DIMENS[ballForme]) << 16;
    bboxMaxY = BALL_DIMENS[ballForme] << 16;
}

void BounceObject::setPosXY(int posX, int posY) {
    resetPhysics();
    localObjectMatrix.translationX = posX;
    localObjectMatrix.translationY = posY;
    renderCalcMatrix.translationX = posX;
    renderCalcMatrix.translationY = posY;
    reqSkipAccelStretch = true;
    if (isPlayer) {
        lastXVelocity = 0.0f;
        lastYVelocity = 0.0f;
        for (int i = 0; i < 4; i++) {
            reqStretchMagnitudes[i] = 0;
            stretchResults[i] = 0;
            stretchResultsAbs[i] = 0;
            stretchMagnitudes[i] = 0;
        }
    }
    objectMatrixIsDirty = true;
    renderMatrixIsDirty = true;
}

void BounceObject::updateScreenSpaceConstants() {
    for (int i = 0; i < 3; i++) {
        BALL_DIMENS_SCREENSPACE[i] = ((BALL_DIMENS[i] * GameObject::screenSpaceMatrix.m00) >> 16) + 1;
    }
}

void BounceObject::registCollPoint(GeometryObject *geometry, int t, int x, int y, int pushVectorX, int pushVectorY, bool reverse) {
    if (collPointCount < 0 || collPointCount >= MAX_COLLISION_POINTS) return;
    if (t > 0) {
        collPointsX[collPointCount] = renderCalcMatrix.translationX + (int)(((int64_t)x * t) >> 16);
        collPointsY[collPointCount] = renderCalcMatrix.translationY + (int)(((int64_t)y * t) >> 16);
        reverseByCollpoint[collPointCount] = reverse;
        geometry->renderCalcMatrix.mulDirection(pushVectorX, pushVectorY);
        int i6 = Matrix::vectorMulRslX;
        int i7 = Matrix::vectorMulRslY;
        geometry->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
        GameObject::tmpObjMatrix.mulDirection(pushVectorX, pushVectorY);
        int i8 = Matrix::vectorMulRslX;
        int i9 = Matrix::vectorMulRslY;
        collPointsUnnormalizedPushVectorX[collPointCount] = (int)(((int64_t)i6 * (65536 - t) + (int64_t)i8 * t) >> 16);
        collPointsUnnormalizedPushVectorY[collPointCount] = (int)(((int64_t)i7 * (65536 - t) + (int64_t)i9 * t) >> 16);
    } else if (t < 0) {
        return;
    } else {
        geometry->renderCalcMatrix.mulVector(collPointX, collPointY);
        collPointsX[collPointCount] = Matrix::vectorMulRslX;
        collPointsY[collPointCount] = Matrix::vectorMulRslY;
        reverseByCollpoint[collPointCount] = reverse;
        geometry->renderCalcMatrix.mulVector(pushVectorX, pushVectorY);
        collPointsUnnormalizedPushVectorX[collPointCount] = Matrix::vectorMulRslX;
        collPointsUnnormalizedPushVectorY[collPointCount] = Matrix::vectorMulRslY;
    }
    geometry->renderCalcMatrix.mulVector(collPointX, collPointY);
    int i10 = Matrix::vectorMulRslX;
    int i11 = Matrix::vectorMulRslY;
    geometry->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    GameObject::tmpObjMatrix.mulVector(collPointX, collPointY);
    int i12 = (int)((float)GameRuntime::updateDelta * 6553.6f);
    deltaCollPointsX[collPointCount] = (Matrix::vectorMulRslX - i10) + (i12 * 0);
    deltaCollPointsY[collPointCount] = (Matrix::vectorMulRslY - i11) + (i12 * 0);
    collPointCount++;
    if (geometry->event > -1) {
        GameObject *evObj = getObjectRoot()->searchByObjId(geometry->event);
        if (evObj) ((EventObject *)evObj)->changeEventState(EventObject::STATE_ACTIVE);
    }
}

bool BounceObject::vectorIntersectLine(int originX, int originY, int vectorX, int vectorY, int lineX1, int lineY1, int lineX2, int lineY2, int leewaySquared) {
    int64_t l2 = ((int64_t)lineX1 * vectorY) >> 16;
    int64_t l3 = ((int64_t)lineY1 * vectorX) >> 16;
    int64_t l4 = ((int64_t)lineX2 * vectorY) >> 16;
    int64_t l5 = ((int64_t)lineY2 * vectorX) >> 16;
    int64_t crossProductVectorLine = l2 - l3 - l4 + l5;
    if (crossProductVectorLine == 0) return false;
    int64_t whereVectorIntersectsLine = ((l2 - l3 + (((int64_t)vectorX * originY) >> 16) - (((int64_t)vectorY * originX) >> 16)) << 16) / crossProductVectorLine;
    if (whereVectorIntersectsLine < 0 || whereVectorIntersectsLine > 65536) return false;
    int64_t whereLineIntersectsVector = ((int64_t)lineX1 * (lineY2 - originY) + (int64_t)lineY1 * (originX - lineX2) +
                                         (int64_t)lineX2 * originY - (int64_t)lineY2 * originX) / crossProductVectorLine;
    if (whereLineIntersectsVector >= 0 && whereLineIntersectsVector <= 65536) {
        collisionWeight = (int)whereLineIntersectsVector;
        collPointX = (int)((int64_t)originX + ((whereLineIntersectsVector * vectorX) >> 16));
        collPointY = (int)((int64_t)originY + ((whereLineIntersectsVector * vectorY) >> 16));
        reverseCollision = false;
        return true;
    }
    if (whereLineIntersectsVector < 0) {
        int64_t dxFirstpointOrigin = originX - lineX1;
        int64_t lineX = lineX2 - lineX1;
        int64_t dyFirstpointOrigin = originY - lineY1;
        int64_t lineY = lineY2 - lineY1;
        int64_t firstpointOriginDotLine = (dxFirstpointOrigin * lineX + dyFirstpointOrigin * lineY) >> 16;
        if (firstpointOriginDotLine <= 0) return false;
        int64_t lineLengthSquared = (lineX * lineX + lineY * lineY) >> 16;
        if (firstpointOriginDotLine >= lineLengthSquared) return false;
        firstpointOriginDotLine = (firstpointOriginDotLine << 16) / lineLengthSquared;
        int64_t projectedX = (int64_t)lineX1 + ((firstpointOriginDotLine * lineX) >> 16);
        int64_t deltaProjectedX = projectedX - originX;
        int64_t projectedY = (int64_t)lineY1 + ((firstpointOriginDotLine * lineY) >> 16);
        int64_t deltaProjectedY = projectedY - originY;
        int64_t distanceFromProjected = (deltaProjectedX * deltaProjectedX + deltaProjectedY * deltaProjectedY) >> 16;
        if (distanceFromProjected > (int64_t)leewaySquared) return false;
        collisionWeight = 0;
        collPointX = (int)projectedX;
        collPointY = (int)projectedY;
        reverseCollision = true;
        return true;
    }
    return false;
}

bool BounceObject::finiteRayIntersectsCircle(int rayOriginX, int rayOriginY, int rayCos, int raySin, int rayLength, int circleCenterX, int circleCenterY, int circleRadius) {
    int64_t dxCircleOrigin = (int64_t)(rayOriginX - circleCenterX);
    int64_t dyCircleOrigin = (int64_t)(rayOriginY - circleCenterY);
    int64_t dotProduct = (((int64_t)rayCos * dxCircleOrigin) + ((int64_t)raySin * dyCircleOrigin)) >> 16;
    if (dotProduct >= 0) return false;
    int64_t distanceOriginTangentSquared = (((dxCircleOrigin * dxCircleOrigin) + (dyCircleOrigin * dyCircleOrigin)) >> 16) -
                                           ((int64_t)((circleRadius * circleRadius) << 16));
    if (distanceOriginTangentSquared <= 0) {
        collisionWeight = 0;
        int distanceRayCircle = (int)fastIsqrt64((uint64_t)((dxCircleOrigin * dxCircleOrigin) + (dyCircleOrigin * dyCircleOrigin)));
        int deltaProjectedX = 0, deltaProjectedY = 0;
        if (distanceRayCircle != 0) {
            deltaProjectedX = (int)((((int64_t)circleRadius * dxCircleOrigin) << 16) / distanceRayCircle);
            deltaProjectedY = (int)((((int64_t)circleRadius * dyCircleOrigin) << 16) / distanceRayCircle);
        }
        collPointX = deltaProjectedX + circleCenterX;
        collPointY = deltaProjectedY + circleCenterY;
        reverseCollision = true;
        return true;
    }
    int64_t radiusSquaredMinusDistanceRayFromCenterSquared = ((dotProduct * dotProduct) >> 16) - distanceOriginTangentSquared;
    if (radiusSquaredMinusDistanceRayFromCenterSquared < 0) return false;
    int64_t distanceOriginToCircle = (-dotProduct) - ((int64_t)((int)fastIsqrt64((uint64_t)(radiusSquaredMinusDistanceRayFromCenterSquared << 16))));
    if (distanceOriginToCircle > (int64_t)rayLength) return false;
    if (rayLength == 0) return false;
    collisionWeight = (int)((distanceOriginToCircle << 16) / (int64_t)rayLength);
    collPointX = (int)((int64_t)rayOriginX + (((int64_t)rayCos * distanceOriginToCircle) >> 16));
    collPointY = (int)(((distanceOriginToCircle * (int64_t)raySin) >> 16) + (int64_t)rayOriginY);
    reverseCollision = false;
    return true;
}

__attribute__((section(".itcm.text.bounce"), noinline)) void BounceObject::checkCollisions(GameObject *startNode) {
    int higherX, lowerX, higherY, lowerY, xmax, xmin, ymax, ymin, cosMove;
    const int ballRadius = BALL_DIMENS[ballForme] << 16;
    const int ballRadiusSquared = (BALL_DIMENS[ballForme] * BALL_DIMENS[ballForme]) << 16;
    for (int iter = 2; iter < 10; iter++) {
        collPointCount = 0;
        int xChange = localObjectMatrix.translationX - renderCalcMatrix.translationX;
        int yChange = localObjectMatrix.translationY - renderCalcMatrix.translationY;
        int playerRenderX = renderCalcMatrix.translationX;
        int playerRenderY = renderCalcMatrix.translationY;
        int playerLocalX = localObjectMatrix.translationX;
        int playerLocalY = localObjectMatrix.translationY;
        GameObject *other = startNode;
        while (other != nullptr) {
            int8_t otherType = other->getObjType();
            if (otherType != GeometryObject::TYPEID && (otherType < WaterObject::TYPEID || otherType > EnemyObject::TYPEID)) {
                other = other->getNextNodeDescendToChildren(startNode);
                continue;
            }
            const Matrix &invRender = other->inverseRenderCalcMatrix;
            int xRelToOther, yRelToOther;
            if (invRender.m00 == 65536 && invRender.m01 == 0 && invRender.m10 == 0 && invRender.m11 == 65536) {
                xRelToOther = playerRenderX + invRender.translationX;
                yRelToOther = playerRenderY + invRender.translationY;
            } else {
                xRelToOther = (int)(((int64_t)invRender.m00 * playerRenderX + (int64_t)invRender.m01 * playerRenderY) >> 16) + invRender.translationX;
                yRelToOther = (int)(((int64_t)invRender.m10 * playerRenderX + (int64_t)invRender.m11 * playerRenderY) >> 16) + invRender.translationY;
            }
            if (other->objectMatrixIsDirty) other->recalcAbsObjectMatrix();
            const Matrix &invAbs = other->invAbsoluteObjectMatrix;
            int newXRelToOther, newYRelToOther;
            if (invAbs.m00 == 65536 && invAbs.m01 == 0 && invAbs.m10 == 0 && invAbs.m11 == 65536) {
                newXRelToOther = playerLocalX + invAbs.translationX;
                newYRelToOther = playerLocalY + invAbs.translationY;
            } else {
                newXRelToOther = (int)(((int64_t)invAbs.m00 * playerLocalX + (int64_t)invAbs.m01 * playerLocalY) >> 16) + invAbs.translationX;
                newYRelToOther = (int)(((int64_t)invAbs.m10 * playerLocalX + (int64_t)invAbs.m11 * playerLocalY) >> 16) + invAbs.translationY;
            }
            if (xRelToOther > newXRelToOther) { higherX = xRelToOther; lowerX = newXRelToOther; }
            else { higherX = newXRelToOther; lowerX = xRelToOther; }
            if (yRelToOther > newYRelToOther) { higherY = yRelToOther; lowerY = newYRelToOther; }
            else { higherY = newYRelToOther; lowerY = yRelToOther; }
            int collAABBMinX = lowerX - ballRadius;
            int collAABBMinY = lowerY - ballRadius;
            int collAABBMaxX = higherX + ballRadius;
            int collAABBMaxY = higherY + ballRadius;
            if (!aabbIntersects(other->allBBoxMinX, other->allBBoxMinY, other->allBBoxMaxX, other->allBBoxMaxY,
                                collAABBMinX, collAABBMinY, collAABBMaxX, collAABBMaxY)) {
                other = other->getNextNode(startNode);
            } else if ((other->flags & FLAG_NOCOLLIDE) == 0) {
                switch (otherType) {
                    case GeometryObject::TYPEID: {
                        GeometryObject *geom = (GeometryObject *)other;
                        bool z2 = false;
                        int moveX = 0, moveY = 0, moveLength = 0, i27 = 0, sinMove = 0;
                        int vertCount = geom->getVertexCount() - 1;
                        const int *edgeData = geom->edgeData;
                        const int *edgeBBox = geom->edgeBBox;
                        for (int vertIdx = 0; vertIdx < vertCount; vertIdx++) {
                            int eMinX, eMinY, eMaxX, eMaxY;
                            if (edgeBBox) {
                                const int *b = edgeBBox + vertIdx * 4;
                                eMinX = b[0]; eMinY = b[1]; eMaxX = b[2]; eMaxY = b[3];
                            } else {
                                int x1 = geom->xCoordBuffer[vertIdx];
                                int y1 = geom->yCoordBuffer[vertIdx];
                                int x2 = geom->xCoordBuffer[vertIdx + 1];
                                int y2 = geom->yCoordBuffer[vertIdx + 1];
                                if (x1 > x2) { xmax = x1; xmin = x2; } else { xmax = x2; xmin = x1; }
                                if (y1 > y2) { ymax = y1; ymin = y2; } else { ymax = y2; ymin = y1; }
                                eMinX = xmin; eMinY = ymin; eMaxX = xmax; eMaxY = ymax;
                            }
                            bool z = z2;
                            cosMove = i27;
                            if (aabbIntersects(eMinX, eMinY, eMaxX, eMaxY, collAABBMinX, collAABBMinY, collAABBMaxX, collAABBMaxY)) {
                                int x1 = geom->xCoordBuffer[vertIdx];
                                int y1 = geom->yCoordBuffer[vertIdx];
                                int x2 = geom->xCoordBuffer[vertIdx + 1];
                                int y2 = geom->yCoordBuffer[vertIdx + 1];
                                int lineYDim = y1 - y2;
                                int lineXDimNeg = x2 - x1;
                                if (!z2) {
                                    z = true;
                                    moveX = newXRelToOther - xRelToOther;
                                    moveY = newYRelToOther - yRelToOther;
                                    moveLength = (int)fastIsqrt64((uint64_t)((int64_t)moveX * moveX + (int64_t)moveY * moveY));
                                    if (moveLength != 0) {
                                        cosMove = (int)(((int64_t)moveX << 16) / moveLength);
                                        sinMove = (int)(((int64_t)moveY << 16) / moveLength);
                                    } else {
                                        cosMove = i27;
                                    }
                                } else {
                                    cosMove = i27;
                                    z = z2;
                                }
                                if (((int64_t)moveX * lineYDim) + ((int64_t)moveY * lineXDimNeg) < 0) {
                                    int normX = 0, normY = 0;
                                    bool hasNormals = false;
                                    if (edgeData) {
                                        const int *e = edgeData + vertIdx * 2;
                                        normX = e[0]; normY = e[1];
                                        hasNormals = (normX != 0 || normY != 0);
                                    } else {
                                        int polygonLineLength = (int)fastIsqrt64((uint64_t)((int64_t)lineYDim * lineYDim + (int64_t)lineXDimNeg * lineXDimNeg));
                                        if (polygonLineLength != 0) {
                                            normX = (int)((((int64_t)lineYDim * BALL_DIMENS[ballForme]) << 16) / polygonLineLength);
                                            normY = (int)((((int64_t)lineXDimNeg * BALL_DIMENS[ballForme]) << 16) / polygonLineLength);
                                            hasNormals = true;
                                        }
                                    }
                                    if (hasNormals) {
                                        int radiusFromX1 = x1 + normX;
                                        int radiusFromY1 = y1 + normY;
                                        int radiusFromX2 = x2 + normX;
                                        int radiusFromY2 = y2 + normY;
                                        if (vectorIntersectLine(xRelToOther, yRelToOther, moveX, moveY,
                                                                radiusFromX1, radiusFromY1, radiusFromX2, radiusFromY2, ballRadiusSquared)) {
                                            registCollPoint(geom, collisionWeight, xChange, yChange, lineYDim, lineXDimNeg, reverseCollision);
                                        }
                                        if (finiteRayIntersectsCircle(xRelToOther, yRelToOther, cosMove, sinMove, moveLength,
                                                                      x1, y1, BALL_DIMENS[ballForme])) {
                                            registCollPoint(geom, collisionWeight, xChange, yChange, collPointX - x1, collPointY - y1, reverseCollision);
                                        }
                                        if (finiteRayIntersectsCircle(xRelToOther, yRelToOther, cosMove, sinMove, moveLength,
                                                                      x2, y2, BALL_DIMENS[ballForme])) {
                                            registCollPoint(geom, collisionWeight, xChange, yChange, collPointX - x2, collPointY - y2, reverseCollision);
                                        }
                                    }
                                }
                            } else {
                                cosMove = i27;
                                z = z2;
                            }
                            i27 = cosMove;
                            z2 = z;
                        }
                        other = other->getNextNodeDescendToChildren(startNode);
                        break;
                    }
                    case WaterObject::TYPEID: {
                        WaterObject *water = (WaterObject *)other;
                        int waterMinX = water->areaMinX << 16;
                        if (vectorIntersectLine(waterMinX, water->areaMinY << 16,
                                                (water->areaMaxX << 16) - waterMinX, 0,
                                                xRelToOther, yRelToOther, newXRelToOther, newYRelToOther, 0)) {
                            water->onBounceSurfaceContact(collisionWeight, curYVelocity, BALL_DIMENS[ballForme], this);
                        }
                        if (newYRelToOther - ballRadius < water->surfaceY) {
                            water->updateBounceSwim(newXRelToOther, newYRelToOther - ballRadius, this);
                        }
                        other = other->getNextNodeDescendToChildren(startNode);
                        break;
                    }
                    case CannonObject::TYPEID: {
                        CannonObject *cannon = (CannonObject *)other;
                        if (aabbCheckBoundCross(xRelToOther, yRelToOther, newXRelToOther, newYRelToOther,
                                                cannon->loadAABBMinX, cannon->loadAABBMinY, cannon->loadAABBMaxX, cannon->loadAABBMaxY)) {
                            cannon->onPlayerContact();
                        }
                        other = other->getNextNodeDescendToChildren(startNode);
                        break;
                    }
                    case TrampolineObject::TYPEID: {
                        TrampolineObject *jumpPad = (TrampolineObject *)other;
                        if (vectorIntersectLine(-70 << 16, 95 << 16, 140 << 16, 0,
                                                xRelToOther, yRelToOther, newXRelToOther, newYRelToOther, 0)) {
                            float yvel = curYVelocity;
                            if (yvel < 0.0f) {
                                int yvelLim = -((int)yvel);
                                if (yvelLim < 100) yvelLim = 100;
                                if (yvelLim > 1000) yvelLim = 1000;
                                jumpPad->period = ((1100 - yvelLim) >> 1) + 20;
                                int frames = GameRuntime::getImageAnimationFrameCount(jumpPad->imageId);
                                if (frames < 1) frames = 1;
                                jumpPad->progress = jumpPad->period / frames;
                                float basePush = ((float)jumpPad->basePush * 2.0f) / 100.0f;
                                float maxPush = 400.0f * basePush;
                                jumpPad->calcPush = -yvel * basePush;
                                if (jumpPad->calcPush > maxPush) jumpPad->calcPush = maxPush;
                                jumpPad->setJumper(this);
                                jumpPad->isJumpFinished = false;
                                jumpPad->onPlayerContact();
                            }
                        }
                        other = other->getNextNodeDescendToChildren(startNode);
                        break;
                    }
                    case EggObject::TYPEID: {
                        EggObject *collectEgg = (EggObject *)other;
                        other = other->getNextNodeDescendToChildren(startNode);
                        int i45 = newXRelToOther >> 16;
                        int i46 = newYRelToOther >> 16;
                        if ((i45 * i45) + (i46 * i46) < 2025) {
                            collectEgg->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                            BounceGame::eggCollectParticle.emitCircle(8, GameObject::tmpObjMatrix.translationX,
                                                                      GameObject::tmpObjMatrix.translationY, 540, 0, 540, 0);
                            if (collectEgg == BounceGame::enemyDeadEgg) {
                                BounceGame::eggCount++;
                                collectEgg->localObjectMatrix.translationX = 0x7FFFFFFF;
                                collectEgg->localObjectMatrix.translationY = 0x7FFFFFFF;
                                collectEgg->renderCalcMatrix.setFromMatrix(&collectEgg->localObjectMatrix);
                                collectEgg->renderCalcMatrix.invert(&collectEgg->inverseRenderCalcMatrix);
                                collectEgg->objectMatrixIsDirty = true;
                            } else {
                                collectEgg->despawn();
                                BounceGame::eggCount++;
                            }
                        }
                        break;
                    }
                    case EnemyObject::TYPEID: {
                        EnemyObject *enemy = (EnemyObject *)other;
                        other = other->getNextNodeDescendToChildren(startNode);
                        bool isStomp = false;
                        if (enemy->enemyType == EnemyObject::TYPE_CANDLE ||
                            (enemy->enemyType == EnemyObject::TYPE_MOLE && (enemy->propelType == 1 || enemy->moleIsVulnerable))) {
                            isStomp = aabbCheckBoundCross(xRelToOther, yRelToOther, newXRelToOther, newYRelToOther,
                                enemy->bboxMinX, enemy->bboxMinY + (((enemy->bboxMaxY - enemy->bboxMinY) << 1) / 3),
                                enemy->bboxMaxX, enemy->bboxMaxY);
                        }
                        if (isStomp) {
                            enemy->stomp();
                        } else {
                            if (aabbCheckBoundCross(xRelToOther, yRelToOther, newXRelToOther, newYRelToOther,
                                                    enemy->bboxMinX, enemy->bboxMinY, enemy->bboxMaxX, enemy->bboxMaxY)) {
                                enemy->onPlayerHit();
                            }
                            if (enemy->enemyType == EnemyObject::TYPE_MOLE) {
                                if (aabbCheckBoundCross(xRelToOther, yRelToOther, newXRelToOther, newYRelToOther,
                                    enemy->bboxMinX, enemy->bboxMinY, enemy->bboxMaxX,
                                    enemy->bboxMinY + ((((enemy->molePeekTimer * 100) / enemy->molePeekPeriod) * (enemy->bboxMaxY - enemy->bboxMinY)) / 100))) {
                                    enemy->onPlayerContact();
                                }
                            }
                        }
                        break;
                    }
                    case BounceObject::TYPEID:
                    default:
                        other = other->getNextNodeDescendToChildren(startNode);
                        break;
                }
            } else {
                other = other->getNextNodeDescendToChildren(startNode);
            }
        }
        if (collPointCount != 0) {
            int64_t nearestDistance = 0x7FFFFFFFFFFFFFFFLL;
            int nearestCollIdx = -1;
            for (int collIndex = 0; collIndex < collPointCount; collIndex++) {
                int64_t distX = (int64_t)(collPointsX[collIndex] - renderCalcMatrix.translationX);
                int64_t distY = (int64_t)(collPointsY[collIndex] - renderCalcMatrix.translationY);
                int64_t distance = (distX * distX) + (distY * distY);
                if (reverseByCollpoint[collIndex]) distance = -distance;
                if (distance > 0x271000000000LL) {
                    // sanity check in original just logs
                } else if (distance < nearestDistance) {
                    nearestCollIdx = collIndex;
                    nearestDistance = distance;
                }
            }
            if (nearestCollIdx != -1) {
                float collisionChecksPerSecond = 1000.0f / ((float)GameRuntime::updateDelta);
                float previousCollPointX = ((float)collPointsX[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float previousCollPointY = ((float)collPointsY[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float unnormalizedPushVectorX = ((float)collPointsUnnormalizedPushVectorX[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float unnormalizedPushVectorY = ((float)collPointsUnnormalizedPushVectorY[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float sqrt2 = 1.0f / fastSqrtF((unnormalizedPushVectorX * unnormalizedPushVectorX) + (unnormalizedPushVectorY * unnormalizedPushVectorY));
                float CosPushVector = sqrt2 * unnormalizedPushVectorX;
                float SinPushVector = sqrt2 * unnormalizedPushVectorY;
                float collPointDX = ((float)deltaCollPointsX[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float collPointDY = ((float)deltaCollPointsY[nearestCollIdx]) * LP32_TO_FP32_MULTIPLIER;
                float projectedDeltaLength = (collPointDX * CosPushVector) + (collPointDY * SinPushVector);
                float projectedCollPointDeltaX = projectedDeltaLength * CosPushVector;
                float projectedCollPointDeltaY = projectedDeltaLength * SinPushVector;
                if ((CosPushVector * collPointDX) + (SinPushVector * collPointDY) < 0.0f) {
                    projectedCollPointDeltaX = -projectedCollPointDeltaX;
                    projectedCollPointDeltaY = -projectedCollPointDeltaY;
                }
                float collPointDeltaXForOneSecond = collPointDX * collisionChecksPerSecond;
                float collPointDeltaYForOneSecond = collPointDY * collisionChecksPerSecond;
                float movePastPreviousCollPointX = ((float)(localObjectMatrix.translationX - collPointsX[nearestCollIdx])) * LP32_TO_FP32_MULTIPLIER;
                float movePastPreviousCollPointY = ((float)(localObjectMatrix.translationY - collPointsY[nearestCollIdx])) * LP32_TO_FP32_MULTIPLIER;
                float nextCollPointX = collPointDX + previousCollPointX;
                float nextCollPointY = collPointDY + previousCollPointY;
                float projectedMovePastLength = (movePastPreviousCollPointX * CosPushVector) + (movePastPreviousCollPointY * SinPushVector);
                float projectedMovePastX = projectedMovePastLength * CosPushVector;
                float projectedMovePastY = projectedMovePastLength * SinPushVector;
                float newBouncePosForNextCheckX = projectedCollPointDeltaX + previousCollPointX + ((movePastPreviousCollPointX - projectedMovePastX) - (projectedMovePastX * RICOCHET_FACTOR[ballForme])) + (0.01f * CosPushVector);
                float newBouncePosForNextCheckY = projectedCollPointDeltaY + ((movePastPreviousCollPointY - projectedMovePastY) - (projectedMovePastY * RICOCHET_FACTOR[ballForme])) + previousCollPointY + (0.01f * SinPushVector);
                float projectedVelocity = (curXVelocity * CosPushVector) + (curYVelocity * SinPushVector);
                float projectedVelocityX = projectedVelocity * CosPushVector;
                float projectedVelocityY = projectedVelocity * SinPushVector;
                float ricochetVelocityX = (curXVelocity - projectedVelocityX) - (projectedVelocityX * RICOCHET_FACTOR[ballForme]);
                float ricochetVelocityY = (curYVelocity - projectedVelocityY) - (projectedVelocityY * RICOCHET_FACTOR[ballForme]);
                float projectedDeltaForOneSecondLength = (collPointDeltaXForOneSecond * CosPushVector) + (collPointDeltaYForOneSecond * SinPushVector);
                curXVelocity = ricochetVelocityX + (projectedDeltaForOneSecondLength * CosPushVector);
                curYVelocity = ricochetVelocityY + (projectedDeltaForOneSecondLength * SinPushVector);
                float dragX = curXVelocity - collPointDeltaXForOneSecond;
                float dragY = curYVelocity - collPointDeltaYForOneSecond;
                float dragLength = fastSqrtF((dragX * dragX) + (dragY * dragY));
                float dragCos = dragLength != 0.0f ? dragX / dragLength : 0.0f;
                float dragSin = dragLength != 0.0f ? dragY / dragLength : 0.0f;
                float projectedGravity = (-((0.0f * CosPushVector) + (BASE_GRAVITY_Y * SinPushVector))) * FRICTION[ballForme] * GRAVITY[ballForme];
                float gravityOnDragX = dragCos * projectedGravity;
                float gravityOnDragY = dragSin * projectedGravity;
                float dragFactor = collisionChecksPerSecond * GRAVITY[ballForme];
                float dragXOverOneSecond = dragX * dragFactor;
                float dragYOverOneSecond = dragY * dragFactor;
                if ((dragXOverOneSecond * dragXOverOneSecond) + (dragYOverOneSecond * dragYOverOneSecond) <
                    (gravityOnDragX * gravityOnDragX) + (gravityOnDragY * gravityOnDragY)) {
                    gravityX -= dragXOverOneSecond;
                    gravityY -= dragYOverOneSecond;
                } else {
                    gravityX -= gravityOnDragX;
                    gravityY -= gravityOnDragY;
                }
                torqueX = (torqueX * (1.0f - torqueFalloff)) + (torqueFalloff * dragX);
                torqueY = (torqueY * (1.0f - torqueFalloff)) + (torqueFalloff * dragY);
                airTimeCounter = 0.0f;
                isGrounded = true;
                slopeSinAbs = CosPushVector;
                slopeCosAbs = SinPushVector;
                renderCalcMatrix.translationX = fp32ToLp32(nextCollPointX);
                renderCalcMatrix.translationY = fp32ToLp32(nextCollPointY);
                localObjectMatrix.translationX = fp32ToLp32(newBouncePosForNextCheckX);
                localObjectMatrix.translationY = fp32ToLp32(newBouncePosForNextCheckY);
                recalcAbsObjectMatrix();
                renderCalcMatrix.invert(&inverseRenderCalcMatrix);
                collPointCount = 0;
            }
        } else {
            break;
        }
    }
    airTimeCounter += GameRuntime::updateDelta * 0.001f;
    if (airTimeCounter > 0.25f) isGrounded = false;
}

__attribute__((section(".itcm.text.bounce"), noinline)) void BounceObject::fillStretchedCircle(int cx, int cy, int radius, int stretchRadius, int color, Graphics *graphics, bool writeStretchBuffer, bool z2) {
    graphics->setColor((uint32_t)color);
    int wQ[4], hQ[4];
    int i6 = 2;
    int axis = 0;
    while (axis < 4) {
        int width = radius - (((stretchResultsAbs[i6] + stretchDirBalance[i6]) >> 10) * radius / stretchRadius);
        int height = radius - (((stretchResultsAbs[axis >> 1] + stretchDirBalance[axis >> 1]) >> 10) * radius / stretchRadius);
        if (z2) width++;
        if (writeStretchBuffer) {
            stretchBuffer[axis] = width;
            if (height < width) stretchBuffer[axis] = height;
        }
        wQ[axis] = width;
        hQ[axis] = height;
        int i10 = axis == 0 ? i6 + 1 : i6;
        if (axis == 2) i10--;
        axis++;
        i6 = i10;
    }
    int yOff = (stretchResultsAbs[1] + stretchDirBalance[1]) >> 10;
    if (!graphics->offscreen && hQ[0] >= 0 && hQ[0] < 32 && hQ[2] >= 0 && hQ[2] < 32) {
        graphics->fillEllipseQuadrants(cx, cy, yOff, wQ[0], wQ[1], wQ[2], wQ[3], hQ[0], hQ[2], (uint32_t)color);
        return;
    }
    for (int a = 0; a < 4; a++) {
        graphics->fillArc(cx - wQ[a], (cy - hQ[a]) + yOff, wQ[a] << 1, hQ[a] << 1, a * 90, 90);
    }
}

void BounceObject::stretchInDirection(int dir, int magnitude) {
    if (magnitude > 0) { if (magnitude > 70) magnitude = 70; }
    else if (magnitude < 0 && magnitude < -70) magnitude = -70;
    reqStretchMagnitudes[dir] += magnitude;
}

void BounceObject::resetStretch() {
    for (int i = 0; i < 4; i++) {
        reqStretchMagnitudes[i] = 0;
        stretchResults[i] = 0;
        stretchResultsAbs[i] = 0;
        stretchMagnitudes[i] = 0;
    }
}

__attribute__((section(".itcm.text.bounce"), noinline)) void BounceObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    GameObject::draw(graphics, rootMatrix);
    if (isVisible) {
        loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
        Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
        Matrix::temp.mulVector(localObjectMatrix.translationX, localObjectMatrix.translationY);
        int ballX = Matrix::temp.translationX >> 16;
        int ballY = Matrix::temp.translationY >> 16;
        Matrix::temp.mulVector(-(BALL_DIMENS[ballForme] << 16), BALL_DIMENS[ballForme] << 16);
        int ballTLX = Matrix::vectorMulRslX >> 16;
        int ballTLY = Matrix::vectorMulRslY >> 16;
        int ballHalfWidthX = ballX - ballTLX;
        int ballHalfWidthY = ballY - ballTLY;
        const int BOUNCE_PRIMARY_COLOR = 0xED1C24;
        const int BOUNCE_SECONDARY_COLOR = 0xAF1100;
        const int BOUNCE_HIGHLIGHT_COLOR = 0xFFFFFF;
        if (isPlayer) {
            switch (ballForme) {
                case FORME_BOUNCE: {
                    Graphics *orgGraphics = GameRuntime::getGraphicsObj();
                    Graphics *graphics2;
                    int fbBallCX, fbBallCY;
                    if (fadeColor != 0) {
                        BounceGame::ballGraphics->resetOffscreen(&BounceGame::ballFramebufferTarget);
                        BounceGame::ballGraphics->setColor(0x0000FF);
                        BounceGame::ballGraphics->fillRect(0, 0, BounceGame::ballFramebufferTarget.width, BounceGame::ballFramebufferTarget.height);
                        fbBallCX = BounceGame::ballFramebufferTarget.width >> 1;
                        fbBallCY = BounceGame::ballFramebufferTarget.height >> 1;
                        graphics2 = BounceGame::ballGraphics;
                        GameRuntime::setGraphics(BounceGame::ballGraphics);
                    } else {
                        fbBallCX = ballX;
                        fbBallCY = ballY;
                        graphics2 = graphics;
                    }
                    for (int axisA = 0; axisA < 4; axisA++) {
                        stretchDirBalance[axisA] = 0;
                        for (int axisB = 0; axisB < 4; axisB++) {
                            if (axisA != axisB) stretchDirBalance[axisA] -= stretchResultsAbs[axisB] >> 1;
                        }
                    }
                    for (int axis = 0; axis < 4; axis++) stretchBuffer[axis] = 999;
                    fillStretchedCircle(fbBallCX, fbBallCY, BALL_DIMENS_SCREENSPACE[ballForme] + 2, BALL_DIMENS_SCREENSPACE[ballForme] + 2, 0xFF000000, graphics2, false, false);
                    fillStretchedCircle(fbBallCX, fbBallCY, BALL_DIMENS_SCREENSPACE[ballForme], BALL_DIMENS_SCREENSPACE[ballForme], BOUNCE_PRIMARY_COLOR, graphics2, true, false);
                    int innerRadius = (BALL_DIMENS_SCREENSPACE[ballForme] * 90) / 100;
                    fillStretchedCircle(fbBallCX, fbBallCY + 2, innerRadius, BALL_DIMENS_SCREENSPACE[ballForme], BOUNCE_SECONDARY_COLOR, graphics2, false, false);
                    fillStretchedCircle(fbBallCX + 1, fbBallCY - 1, innerRadius, BALL_DIMENS_SCREENSPACE[ballForme], BOUNCE_PRIMARY_COLOR, graphics2, false, true);
                    Matrix::temp.setRotation(5.3f);
                    int i16 = stretchBuffer[1] >> 1;
                    int i17 = (stretchBuffer[1] - i16) + 1;
                    int highlightX = fbBallCX + ((Matrix::temp.m00 * i17) >> 16);
                    int highlightY = fbBallCY + ((i17 * Matrix::temp.m10) >> 16);
                    for (int i20 = 0; i20 < 12; i20++) {
                        int absv = abs(i20 & 1) + 31;
                        int i21 = 100 - (i20 << 2);
                        Matrix::temp.setRotation(rotation + (((float)i20) * 0.8f));
                        int posBase = ((stretchResultsAbs[1] + stretchDirBalance[1]) >> 10);
                        for (int i22 = 0; i22 < 4; i22++) {
                            int i23 = ((stretchBuffer[i22] - ((stretchBuffer[i22] >> 1) >> 1)) * i21) / 100;
                            int i24 = ((Matrix::temp.m00 * i23) >> 16) + fbBallCX;
                            int i25 = ((i23 * Matrix::temp.m10) >> 16) + fbBallCY;
                            if (i22 == 0) {
                                if (i24 >= fbBallCX && i25 <= fbBallCY) {
                                    GameRuntime::drawImageRes(i24, +i25, absv);
                                    break;
                                }
                            } else if (i22 == 1) {
                                if (i24 <= fbBallCX && i25 <= fbBallCY) {
                                    GameRuntime::drawImageRes(i24, posBase + i25, absv);
                                    break;
                                }
                            } else if (i22 == 2) {
                                if (i24 <= fbBallCX && i25 >= fbBallCY) {
                                    GameRuntime::drawImageRes(i24, posBase + i25, absv);
                                    break;
                                }
                            } else if (i24 >= fbBallCX && i25 >= fbBallCY) {
                                GameRuntime::drawImageRes(i24, posBase + i25, absv);
                                break;
                            }
                            i22++;
                        }
                    }
                    GameRuntime::drawImageRes(fbBallCX, fbBallCY, 17);
                    fillStretchedCircle(highlightX, highlightY, i16 >> 1, BALL_DIMENS_SCREENSPACE[ballForme], BOUNCE_HIGHLIGHT_COLOR, graphics2, false, false);
                    GameRuntime::drawImageRes(fbBallCX, fbBallCY, 28);
                    if (fadeColor != 0) {
                        GameRuntime::setGraphics(orgGraphics);
                        BounceGame::ballGraphics->getRGBFromOffscreen(BounceGame::ballFramebufferRGB);
                        int total = BounceGame::ballFramebufferTarget.width * BounceGame::ballFramebufferTarget.height;
                        for (int rgbIdx = 0; rgbIdx < total; rgbIdx++) {
                            if (BounceGame::ballFramebufferRGB[rgbIdx] == 0xFF0000FF) BounceGame::ballFramebufferRGB[rgbIdx] = 0;
                            else BounceGame::ballFramebufferRGB[rgbIdx] -= (uint32_t)fadeColor;
                        }
                        GameRuntime::getGraphicsObj()->drawRGB(BounceGame::ballFramebufferRGB, 0, BounceGame::ballFramebufferTarget.width,
                            ballX - (BounceGame::ballFramebufferTarget.width >> 1),
                            ballY - (BounceGame::ballFramebufferTarget.height >> 1),
                            BounceGame::ballFramebufferTarget.width, BounceGame::ballFramebufferTarget.height, true);
                    }
                    if (BounceGame::isSuperBounceUnlocked && !BounceGame::levelPaused) {
                        superBounceParticleTimer += GameRuntime::getFrameDeltaMs();
                        if (superBounceParticleTimer > 150) {
                            BounceGame::superBounceParticle.emitTrail(EventObject::eventVars[4] / 120,
                                BounceGame::bounceObj->localObjectMatrix.translationX, BounceGame::bounceObj->localObjectMatrix.translationY,
                                BALL_DIMENS[0] << 15, 0, 0, 0, 0, 1000, 166);
                            superBounceParticleTimer = 0;
                        }
                    }
                    ballY = fbBallCY;
                    ballX = fbBallCX;
                    break;
                }
                case FORME_BUMPY_CRACKS: {
                    int degrees = ((int)(rotation * 180.0 / M_PI)) % 360;
                    if (degrees < 0) degrees += 360;
                    int idx = 31 - (int)((float)degrees / 11.25f);
                    if (idx < 0) idx = 0;
                    if (idx > 31) idx = 31;
                    GameRuntime::drawImageRes(ballX, ballY, BUMPY_CRACKS_ROTATION_SPRITES[idx]);
                    break;
                }
                case FORME_WOLLY: {
                    int wollyCenterWidth = ballHalfWidthX >> 2;
                    int centerCircleX = ballX - wollyCenterWidth;
                    int centerCircleY = ballY - wollyCenterWidth;
                    int ballWidth = BALL_DIMENS_SCREENSPACE[ballForme] << 1;
                    graphics->setColor(0x000000);
                    graphics->fillArc(ballTLX - 2, ballTLY - 2, ballWidth + 4, ballWidth + 4, 0, 360);
                    int rotDeg = (int)(rotation * 180.0 / M_PI);
                    for (int wollySegment = 0; wollySegment < 6; wollySegment++) {
                        graphics->setColor((uint32_t)WOLLY_SEGMENT_COLORS[wollySegment]);
                        graphics->fillArc(ballTLX, ballTLY, ballWidth, ballWidth, (wollySegment * 60) - rotDeg, 60);
                    }
                    graphics->setColor((uint32_t)WOLLY_SEGMENT_COLORS[0]);
                    graphics->fillArc(centerCircleX, centerCircleY, wollyCenterWidth << 1, wollyCenterWidth << 1, 0, 360);
                    GameRuntime::drawImageRes(ballX, ballY, 5);
                    break;
                }
                default: break;
            }
            if (eyeFrame == 1 || BounceGame::getPlayerState() == BounceGame::PLAYER_STATE_LOSE_UPDATE) {
                GameRuntime::drawImageRes(ballX, ballY, 20);
            } else if (eyeFrame == 2 || eyeFrame == 3) {
                int eyeImageId = 462;
                int frameCount = 2;
                if (eyeFrame == 3) { eyeImageId = 447; frameCount = 4; }
                int frameInvIndex = (idleAnimTimer * frameCount) / 600;
                if (frameInvIndex > frameCount - 1) frameInvIndex = frameCount - 1;
                GameRuntime::drawAnimatedImageRes(ballX, ballY, eyeImageId, (frameCount - 1) - frameInvIndex);
            } else if (eyeFrame >= 4 && eyeFrame <= 8) {
                GameRuntime::drawAnimatedImageRes(ballX, ballY, EYE_ANIMATION_IMAGE_IDS[eyeFrame - 4], 0);
            } else if (BounceGame::getPlayerState() == BounceGame::PLAYER_STATE_WIN_UPDATE) {
                GameRuntime::drawAnimatedImageRes(ballX, ballY, 465, 0);
            }
        } else {
            graphics->setColor((uint32_t)BOUNCE_PRIMARY_COLOR);
            graphics->fillArc(ballTLX, ballTLY, ballHalfWidthX << 1, ballHalfWidthY << 1, 0, 360);
        }
    }
    debugDraw(graphics, 0xFFCC00, rootMatrix);
}

void BounceObject::resetPhysics() {
    curXVelocity = 0.0f; curYVelocity = 0.0f;
    pushX = 0.0f; pushY = 0.0f;
    gravityX = 0.0f; gravityY = 0.0f;
    torqueX = 0.0f; torqueY = 0.0f;
}

__attribute__((section(".itcm.text.bounce"), noinline)) void BounceObject::updatePhysics() {
    setIsDirtyRecursive();
    GameObject::updatePhysics();
    objectMatrixIsDirty = true;
    if (!enablePhysics) return;
    gravityX += BASE_GRAVITY_X * GRAVITY[ballForme];
    gravityY += BASE_GRAVITY_Y * GRAVITY[ballForme];
    if (isPlayer) {
        if (!reqSkipAccelStretch) {
            float xaccel = curXVelocity - lastXVelocity;
            float yaccel = curYVelocity - lastYVelocity;
            if (xaccel > 0.0f) stretchInDirection(3, ((((int)xaccel) >> 2) << 1) / 3);
            else stretchInDirection(2, (((-((int)xaccel)) >> 2) << 1) / 3);
            if (yaccel > 0.0f) stretchInDirection(1, ((((int)yaccel) >> 2) << 1) / 3);
            else stretchInDirection(0, (((-((int)yaccel)) >> 2) << 1) / 3);
        }
        reqSkipAccelStretch = false;
    }
    float motionDelta = ((float)GameRuntime::updateDelta) * 0.001f;
    if (isPlayer) {
        lastXVelocity = curXVelocity;
        lastYVelocity = curYVelocity;
    }
    float invGravity = 1.0f / GRAVITY[ballForme];
    curXVelocity += gravityX * invGravity * motionDelta;
    curYVelocity += gravityY * invGravity * motionDelta;
    curXVelocity += pushX * invGravity;
    curYVelocity += pushY * invGravity;
    localObjectMatrix.translationX += fp32ToLp32(curXVelocity * motionDelta);
    localObjectMatrix.translationY += fp32ToLp32(curYVelocity * motionDelta);
    gravityX = 0.0f; gravityY = 0.0f;
    pushX = 0.0f; pushY = 0.0f;
    float f7 = (torqueX * slopeSinAbs) + (torqueY * slopeCosAbs);
    float f8 = slopeSinAbs * f7;
    float f9 = slopeCosAbs * f7;
    float f, f2;
    if ((slopeSinAbs * torqueX) + (slopeCosAbs * torqueY) >= 0.0f) { f = torqueX - f8; f2 = torqueY - f9; }
    else { f = torqueX + f8; f2 = torqueY + f9; }
    float sqrtv = motionDelta * (fastSqrtF((f * f) + (f2 * f2)) / ((float)BALL_DIMENS[ballForme]));
    rotation += ((f2 * slopeSinAbs) - (f * slopeCosAbs) > 0.0f ? -sqrtv : sqrtv);
    airTimeCounter += GameRuntime::updateDelta * 0.001f;
    if (airTimeCounter > 0.25f) isGrounded = false;
    curVelocity = fastSqrtF((curXVelocity * curXVelocity) + (curYVelocity * curYVelocity));
    if (curVelocity > 999.0f) {
        float invVelocity = 999.0f / curVelocity;
        curXVelocity *= invVelocity;
        curYVelocity *= invVelocity;
        curVelocity = 999.0f;
    }
    if (isPlayer) {
        for (int axis = 0; axis < 4; axis++) {
            stretchMagnitudes[axis] += reqStretchMagnitudes[axis] << 16;
            reqStretchMagnitudes[axis] = 0;
            if (stretchMagnitudes[axis] > (70 << 16)) stretchMagnitudes[axis] = 70 << 16;
            else if (stretchMagnitudes[axis] < (-70 << 16)) stretchMagnitudes[axis] = -70 << 16;
            stretchResults[axis] += stretchMagnitudes[axis] * GameRuntime::updateDelta;
            stretchResultsAbs[axis] = ((stretchResults[axis] >> 16) * GameObject::screenSpaceMatrix.m00) >> 16;
            stretchMagnitudes[axis] += (int)((((int64_t)(GameRuntime::updateDelta * 7L) * (int64_t)(-stretchResults[axis])) >> 16));
            stretchMagnitudes[axis] -= (int)((((int64_t)(GameRuntime::updateDelta * 120L) * (int64_t)stretchMagnitudes[axis]) >> 16));
        }
    }
    if (isPlayer) {
        if (idleAnimTimer > 0) {
            idleAnimTimer -= GameRuntime::updateDelta;
            idleAnimStartTimer = 3000;
            if (idleAnimTimer <= 0) {
                if (eyeFrame < 2 || eyeFrame > 8) {
                    idleAnimTimer = 0; eyeFrame = 0;
                } else {
                    int av = abs(BounceGame::mRNG.nextInt() % 3) == 0 ? 3 : abs(BounceGame::mRNG.nextInt() % 6) + 3;
                    idleAnimTimer = 1500;
                    eyeFrame = av;
                    if (av == 3) idleAnimTimer = 600;
                }
            }
        } else if (BounceGame::getPlayerState() == BounceGame::PLAYER_STATE_PLAY &&
                   EventObject::eventVars[1] == BounceGame::CONTROLLER_NORMAL &&
                   fabs((double)curXVelocity) < 40.0f && fabs((double)curYVelocity) < 40.0f) {
            idleAnimStartTimer -= GameRuntime::updateDelta;
            if (idleAnimStartTimer <= 0) {
                idleAnimTimer = 600; eyeFrame = 2; idleAnimStartTimer = 3000;
            }
        }
        if (fabs((double)curXVelocity) >= 40.0f || fabs((double)curYVelocity) >= 40.0f) {
            if (eyeFrame != 1) eyeFrame = 0;
            idleAnimStartTimer = 3000;
        }
    }
    if (fadeColor != 0) {
        int fadeAlpha = ((uint32_t)fadeColor) >> 24;
        int alphaDecrement = GameRuntime::updateDelta / 2;
        if (alphaDecrement < 1) alphaDecrement = 1;
        int newFadeAlpha = fadeAlpha - alphaDecrement;
        if (newFadeAlpha < 0) newFadeAlpha = 0;
        fadeColor = newFadeAlpha << 24;
    }
}

void BounceObject::updateDeathAnimation() {
    setIsDirtyRecursive();
    GameObject::updatePhysics();
    resetStretch();
    int i = 3000 - BounceGame::exitWaitTimer;
    if (i <= 1000) {
        localObjectMatrix.translationY = (BounceGame::SIN_COS_TABLE[(i / 5) % 360] << 14) + BounceGame::deathBaseY;
    } else {
        localObjectMatrix.translationY = (BounceGame::deathBaseY + (BounceGame::SIN_COS_TABLE[200] << 14)) - ((i - 1000) * 22500);
    }
}

void BounceObject::jump(bool small) {
    if (slopeCosAbs > MAX_JUMP_SLOPE_INV[ballForme] && isGrounded) {
        if (small) pushY += JUMP_ACCELERATION[ballForme] / 2.0f;
        else pushY += JUMP_ACCELERATION[ballForme];
        isGrounded = false;
        if (isPlayer) {
            if (small) { stretchInDirection(0, -27); stretchInDirection(1, -27); }
            else { stretchInDirection(0, -53); stretchInDirection(1, -53); }
        }
    }
}

void BounceObject::moveLeft() {
    float speedBoost = 0.0f;
    if (BounceGame::isSuperBounceUnlocked && ballForme == FORME_BOUNCE) speedBoost = 50.0f;
    if (isGrounded) {
        if (curXVelocity > (-MAXIMUM_MOVEMENT_SPEED[ballForme]) - speedBoost)
            gravityX -= speedBoost + MOVEMENT_ACCELERATION[ballForme];
    } else if (curXVelocity > (-MAXIMUM_MOVEMENT_SPEED[ballForme]) - speedBoost) {
        gravityX -= (speedBoost + MOVEMENT_ACCELERATION[ballForme]) / MIDAIR_MOVEMENT_SUPPRESSION[ballForme];
    }
}

void BounceObject::moveRight() {
    float speedBoost = 0.0f;
    if (BounceGame::isSuperBounceUnlocked && ballForme == FORME_BOUNCE) speedBoost = 50.0f;
    if (isGrounded) {
        if (curXVelocity < MAXIMUM_MOVEMENT_SPEED[ballForme] + speedBoost)
            gravityX += speedBoost + MOVEMENT_ACCELERATION[ballForme];
    } else if (curXVelocity < MAXIMUM_MOVEMENT_SPEED[ballForme] + speedBoost) {
        gravityX += (speedBoost + MOVEMENT_ACCELERATION[ballForme]) / MIDAIR_MOVEMENT_SUPPRESSION[ballForme];
    }
}

void BounceObject::cycleForme() {
    ballForme++;
    if (ballForme > 2) ballForme = 0;
    if (ballForme > BounceGame::getUnlockedFormeCount()) ballForme = 0;
    initialize();
}
