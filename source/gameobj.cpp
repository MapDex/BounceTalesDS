#include "game.h"
#include "gfx_tables.h"
#include <math.h>
#include <string.h>

// ---------------------------------------------------------------------------
// GameObject
// ---------------------------------------------------------------------------
Matrix GameObject::cameraMatrix;
Matrix GameObject::inverseCameraMatrix;
GameObject *GameObject::cameraTarget = nullptr;
int GameObject::cameraTimer = 0;
int GameObject::cameraBounceFactor = 0;
int GameObject::cameraStabilizeSpeed = 0;
Matrix GameObject::tmpObjMatrix;
Matrix GameObject::screenSpaceMatrix;
Matrix GameObject::rootMatrix;
Matrix GameObject::inverseRootMatrix;
int GameObject::renderObjCount = 0;
GameObject *GameObject::objectsToRender[GameObject::RENDER_POOL_MAX];
GameObject GameObject::dummyParent;
int GameObject::cameraVelocityX = 0, GameObject::cameraVelocityY = 0;
int GameObject::screenAABB[4];
int GameObject::tempBounds[4];

GameObject::GameObject() {
    objectId = 0;
    parentIdx = -1;
    previousIdx = -1;
    bboxMinX = bboxMinY = bboxMaxX = bboxMaxY = 0;
    allBBoxMinX = allBBoxMinY = allBBoxMaxX = allBBoxMaxY = 0;
}

void GameObject::initialize() {
    bboxMinX = 0x7FFFFFFF;
    bboxMinY = 0x7FFFFFFF;
    bboxMaxX = (int)0x80000000;
    bboxMaxY = (int)0x80000000;
}

int GameObject::readData(const uint8_t *bArr, int i) {
    int pos = i;
    parentIdx = readShort(bArr, pos); pos += 2;
    previousIdx = readShort(bArr, pos); pos += 2;
    uint8_t transformFlags = bArr[pos++];
    if ((transformFlags & 7) == 7) {
        localObjectMatrix.m00 = readInt(bArr, pos); pos += 4;
        localObjectMatrix.m01 = readInt(bArr, pos); pos += 4;
        localObjectMatrix.translationX = readInt(bArr, pos); pos += 4;
        localObjectMatrix.m10 = readInt(bArr, pos); pos += 4;
        localObjectMatrix.m11 = readInt(bArr, pos); pos += 4;
        localObjectMatrix.translationY = readInt(bArr, pos); pos += 4;
    } else {
        if ((transformFlags & 1) > 0) {
            localObjectMatrix.translationX = readShort(bArr, pos) << 16; pos += 2;
            localObjectMatrix.translationY = readShort(bArr, pos) << 16; pos += 2;
        }
        if ((transformFlags & 2) > 0) {
            localObjectMatrix.setRotation(readInt(bArr, pos) / 65536.0f);
            pos += 4;
        }
        if ((transformFlags & 4) > 0) {
            localObjectMatrix.setScale(readInt(bArr, pos), readInt(bArr, pos + 4));
            pos += 8;
        }
    }
    flags = readInt(bArr, pos); pos += 4;
    zCoord = (int8_t)((flags & FLAG_Z_COORD_MASK) - 16);
    renderCalcMatrix.setFromMatrix(&localObjectMatrix);
    return pos;
}

int GameObject::decomposeBytesToInts(int *target, int count, int base, const uint8_t *src, int srcPos, int bitsPerInt) {
    int bitBuffer = 0;
    int bufIdx = 0;
    int index = 0;
    int bit = 1 << (bitsPerInt - 1);
    int mask = (1 << bitsPerInt) - 1;
    while (index < count) {
        int oldBitsWithNewByte = bitBuffer | ((int)src[srcPos++] << bufIdx);
        bufIdx += 8;
        bitBuffer = (oldBitsWithNewByte & ((1 << bufIdx) - 1));
        while (bitsPerInt <= bufIdx) {
            int maskedBits = (bitBuffer & mask);
            if ((maskedBits & bit) > 0) maskedBits |= ~mask;
            if (index < count) target[index++] = (maskedBits + base) << 16;
            bufIdx -= bitsPerInt;
            bitBuffer = (int)((uint32_t)bitBuffer >> bitsPerInt);
        }
    }
    return srcPos;
}

int GameObject::decomposeBytesToShorts(short *target, int count, int base, int bitBuffer, const uint8_t *src, int srcPos, int bitsPerShort) {
    (void)bitBuffer;
    bitBuffer = 0;
    int bufIdx = 0;
    int index = 0;
    int bit = 1 << (bitsPerShort - 1);
    int mask = (1 << bitsPerShort) - 1;
    while (index < count) {
        bitBuffer |= (int)src[srcPos++] << bufIdx;
        bufIdx += 8;
        bitBuffer &= (1 << bufIdx) - 1;
        while (bitsPerShort <= bufIdx) {
            int result = (bitBuffer & mask);
            if ((result & bit) > 0) result |= ~mask;
            if (index < count) target[index++] = (short)(result + base);
            bufIdx -= bitsPerShort;
            bitBuffer = (int)((uint32_t)bitBuffer >> bitsPerShort);
        }
    }
    return srcPos;
}

short GameObject::readShort(const uint8_t *bArr, int offset) {
    return (short)((bArr[offset] << 8) | (bArr[offset + 1] & 255));
}

int GameObject::readInt(const uint8_t *bArr, int offset) {
    return (int)(((uint32_t)bArr[offset] << 24) | ((uint32_t)bArr[offset + 1] << 16) |
                 ((uint32_t)bArr[offset + 2] << 8) | (uint32_t)bArr[offset + 3]);
}

void GameObject::updatePhysics() {
    if (renderMatrixIsDirty) {
        if (parentNode != nullptr) {
            Matrix::multMatrices(&parentNode->renderCalcMatrix, &localObjectMatrix, &renderCalcMatrix);
        } else {
            renderCalcMatrix.setFromMatrix(&localObjectMatrix);
        }
        renderCalcMatrix.invert(&inverseRenderCalcMatrix);
        renderMatrixIsDirty = false;
    }
}

void GameObject::checkCollisions(GameObject *jVar) { (void)jVar; }
void GameObject::onPlayerContact() {}
void GameObject::draw(Graphics *graphics, Matrix *rootMatrix) { (void)graphics; (void)rootMatrix; }

void GameObject::allocateRenderPool(int levelObjCount) {
    (void)levelObjCount;
    renderObjCount = 0;
}

void GameObject::setScreenSpaceMatrixByWindow(int winW, int winH) {
    screenSpaceMatrix.m00 = 43266;
    screenSpaceMatrix.m11 = -43266;
    if (winW < 200) {
        screenSpaceMatrix.m00 = 22306;
        screenSpaceMatrix.m11 = -22306;
    }
    screenSpaceMatrix.translationX = (winW << 16) >> 1;
    screenSpaceMatrix.translationY = (winH << 16) >> 1;
}

void GameObject::depthSort(GameObject **objects, int start, int end) {
    while (start < end) {
        GameObject *endObj = objects[end];
        int swapIdx = start - 1;
        for (int searchIdx = start; searchIdx < end; searchIdx++) {
            if (endObj->zCoord < objects[searchIdx]->zCoord) {
                swapIdx++;
                GameObject *swapTemp = objects[swapIdx];
                objects[swapIdx] = objects[searchIdx];
                objects[searchIdx] = swapTemp;
            }
        }
        objects[end] = objects[swapIdx + 1];
        objects[swapIdx + 1] = endObj;
        int mid = swapIdx + 1;
        depthSort(objects, start, mid - 1);
        start = mid + 1;
    }
}

__attribute__((section(".itcm.text.gameobj"), noinline)) void GameObject::drawSceneTree(GameObject *root, Graphics *g) {
    getWorldMatrix(&rootMatrix);
    rootMatrix.invert(&inverseRootMatrix);
    getScreenWorldAABB(&inverseRootMatrix, screenAABB);
    renderObjCount = 0;
    GameObject *currentObj = root;
    while (currentObj != nullptr) {
        if (currentObj->objType != ParticleObject::TYPEID && !currentObj->isInAABB(screenAABB)) {
            currentObj = currentObj->getNextNode(root);
        } else if ((currentObj->flags & FLAG_NODRAW) != 0) {
            currentObj = currentObj->getNextNodeDescendToChildren(root);
        } else if (renderObjCount < RENDER_POOL_MAX) {
            objectsToRender[renderObjCount++] = currentObj;
            currentObj = currentObj->getNextNodeDescendToChildren(root);
        } else {
            break;
        }
    }
    if (renderObjCount > 1) {
        if (renderObjCount != 2) {
            depthSort(objectsToRender, 0, renderObjCount - 1);
        } else if (objectsToRender[0]->zCoord < objectsToRender[1]->zCoord) {
            GameObject *swapTemp = objectsToRender[0];
            objectsToRender[0] = objectsToRender[1];
            objectsToRender[1] = swapTemp;
        }
    }
    for (int i = 0; i < renderObjCount; i++) {
        objectsToRender[i]->draw(g, &rootMatrix);
    }
    renderObjCount = 0;
    for (int i = 0; i < RENDER_POOL_MAX; i++) objectsToRender[i] = nullptr;
}

void GameObject::updateCamera(bool instant) {
    int delta = GameRuntime::updateDelta;
    cameraTarget->loadObjectMatrixToTarget(&tmpObjMatrix);
    int i, i2;
    if (delta != 0) {
        i2 = (tmpObjMatrix.translationX - cameraTarget->renderCalcMatrix.translationX) / delta;
        i = (tmpObjMatrix.translationY - cameraTarget->renderCalcMatrix.translationY) / delta;
    } else {
        i = 0; i2 = 0;
    }
    int i5 = i2 << 7;
    int i6 = (-i) << 7;
    int i7 = tmpObjMatrix.translationX;
    int i8 = tmpObjMatrix.translationY;
    screenSpaceMatrix.invert(&Matrix::temp);
    Matrix::temp.mulDirection(0, ((-GameRuntime::currentHeight) / 5) << 16);
    int i9 = Matrix::vectorMulRslX;
    int i10 = Matrix::vectorMulRslY;
    Matrix::temp.mulDirection(i5, i6);
    int cameraTx = Matrix::vectorMulRslX + i5 + i7 + i9;
    int cameraTy = Matrix::vectorMulRslY + i6 + i8 + i10;
    if (instant) {
        cameraMatrix.translationX = cameraTx;
        cameraMatrix.translationY = cameraTy;
    } else {
        int i13 = cameraTx - cameraMatrix.translationX;
        int i14 = cameraTy - cameraMatrix.translationY;
        if (abs(i13) < 327680) i13 = 0;
        int i3 = 0;
        if (abs(i14) >= 327680) i3 = i14;
        cameraTimer += delta;
        while (cameraTimer >= 15) {
            cameraMatrix.translationX += cameraVelocityX * 15;
            cameraMatrix.translationY += cameraVelocityY * 15;
            cameraVelocityX += ((cameraBounceFactor * 15) * (i13 >> 6)) >> 14;
            cameraVelocityY += ((cameraBounceFactor * 15) * (i3 >> 6)) >> 14;
            cameraVelocityX -= ((cameraStabilizeSpeed * 15) * cameraVelocityX) >> 14;
            cameraVelocityY -= ((cameraStabilizeSpeed * 15) * cameraVelocityY) >> 14;
            cameraTimer -= 15;
        }
    }
}

void GameObject::snapCameraToTarget() {
    cameraVelocityX = 0;
    cameraVelocityY = 0;
    updateCamera(true);
}

bool GameObject::isInAABB(const int *aabb) {
    if (objectMatrixIsDirty) recalcAbsObjectMatrix();
    const Matrix &m = absoluteObjectMatrix;
    int64_t cx = ((int64_t)allBBoxMinX + allBBoxMaxX) >> 1;
    int64_t cy = ((int64_t)allBBoxMinY + allBBoxMaxY) >> 1;
    int64_t hx = ((int64_t)allBBoxMaxX - allBBoxMinX) >> 1;
    int64_t hy = ((int64_t)allBBoxMaxY - allBBoxMinY) >> 1;
    int64_t ncx, ncy, ex, ey;
    if (m.m00 == 65536 && m.m01 == 0 && m.m10 == 0 && m.m11 == 65536) {
        ncx = cx + m.translationX;
        ncy = cy + m.translationY;
        ex = hx;
        ey = hy;
    } else {
        ncx = (((int64_t)m.m00 * cx + (int64_t)m.m01 * cy) >> 16) + m.translationX;
        ncy = (((int64_t)m.m10 * cx + (int64_t)m.m11 * cy) >> 16) + m.translationY;
        int64_t am00 = m.m00 < 0 ? -(int64_t)m.m00 : (int64_t)m.m00;
        int64_t am01 = m.m01 < 0 ? -(int64_t)m.m01 : (int64_t)m.m01;
        int64_t am10 = m.m10 < 0 ? -(int64_t)m.m10 : (int64_t)m.m10;
        int64_t am11 = m.m11 < 0 ? -(int64_t)m.m11 : (int64_t)m.m11;
        ex = (am00 * hx + am01 * hy) >> 16;
        ey = (am10 * hx + am11 * hy) >> 16;
    }
    return aabbIntersects((int)(ncx - ex), (int)(ncy - ey), (int)(ncx + ex), (int)(ncy + ey),
                          aabb[0], aabb[1], aabb[2], aabb[3]);
}

void GameObject::getWorldMatrix(Matrix *dest) {
    cameraMatrix.invert(&inverseCameraMatrix);
    Matrix::multMatrices(&screenSpaceMatrix, &inverseCameraMatrix, dest);
    dest->translationX >>= 16; dest->translationX <<= 16;
    dest->translationY >>= 16; dest->translationY <<= 16;
}

void GameObject::getScreenWorldAABB(Matrix *invWorldMatrix, int *dest) {
    invWorldMatrix->mulVector(0, 0);
    int screenBoundXMin = Matrix::vectorMulRslX;
    int screenBoundYMin = Matrix::vectorMulRslY;
    invWorldMatrix->mulVector(GameRuntime::currentWidth << 16, FB_HEIGHT << 16);
    int screenMaxX = Matrix::vectorMulRslX;
    int screenMaxY = Matrix::vectorMulRslY;
    int screenMinX, screenMinY;
    if (screenBoundXMin > screenMaxX) { screenMinX = screenMaxX; screenMaxX = screenBoundXMin; }
    else screenMinX = screenBoundXMin;
    if (screenBoundYMin > screenMaxY) { screenMinY = screenMaxY; screenMaxY = screenBoundYMin; }
    else screenMinY = screenBoundYMin;
    dest[0] = screenMinX; dest[1] = screenMinY; dest[2] = screenMaxX; dest[3] = screenMaxY;
}

int *GameObject::makeBoundsAbsolute(int *dest, Matrix *matrix) {
    tmpObjMatrix.setFromMatrix(matrix);
    tmpObjMatrix.mulVector(dest[0], dest[1]);
    int objMinX = Matrix::vectorMulRslX, objMinY = Matrix::vectorMulRslY;
    int objMaxX = Matrix::vectorMulRslX, objMaxY = Matrix::vectorMulRslY;
    const int corners[4][2] = {{dest[0], dest[3]}, {dest[2], dest[3]}, {dest[2], dest[1]}, {dest[0], dest[1]}};
    for (int i = 0; i < 4; i++) {
        tmpObjMatrix.mulVector(corners[i][0], corners[i][1]);
        if (Matrix::vectorMulRslX < objMinX) objMinX = Matrix::vectorMulRslX;
        if (Matrix::vectorMulRslY < objMinY) objMinY = Matrix::vectorMulRslY;
        if (Matrix::vectorMulRslX > objMaxX) objMaxX = Matrix::vectorMulRslX;
        if (Matrix::vectorMulRslY > objMaxY) objMaxY = Matrix::vectorMulRslY;
    }
    dest[0] = objMinX; dest[1] = objMinY; dest[2] = objMaxX; dest[3] = objMaxY;
    return dest;
}

int *GameObject::getLocalBoundsAbs(int *dest, Matrix *matrix) {
    dest[0] = bboxMinX; dest[1] = bboxMinY; dest[2] = bboxMaxX; dest[3] = bboxMaxY;
    return makeBoundsAbsolute(dest, matrix);
}

int *GameObject::getBoundsAbs(int *dest) {
    dest[0] = allBBoxMinX; dest[1] = allBBoxMinY; dest[2] = allBBoxMaxX; dest[3] = allBBoxMaxY;
    loadObjectMatrixToTarget(&tmpObjMatrix);
    return makeBoundsAbsolute(dest, &tmpObjMatrix);
}

int *GameObject::get2DBoundsAbs(Matrix *rootMatrix, int *outWH) {
    loadObjectMatrixToTarget(&tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &tmpObjMatrix, &Matrix::temp);
    int tb[4];
    getLocalBoundsAbs(tb, &Matrix::temp);
    for (int i = 0; i < 4; i++) tb[i] >>= 16;
    outWH[0] = tb[0]; outWH[1] = tb[1]; outWH[2] = tb[2] - tb[0]; outWH[3] = tb[3] - tb[1];
    return outWH;
}

bool GameObject::aabbContainsPoint(int x, int y, int minX, int minY, int maxX, int maxY) {
    return x >= minX && x <= maxX && y >= minY && y <= maxY;
}

bool GameObject::aabbCheckBoundCross(int x1, int y1, int x2, int y2, int minX, int minY, int maxX, int maxY) {
    int64_t dimX = (int64_t)(maxX - minX);
    int64_t dimY = (int64_t)(maxY - minY);
    int64_t dimX2 = (int64_t)(x2 - x1);
    int64_t dimY2 = (int64_t)(y2 - y1);
    int64_t j5 = (int64_t)(((x1 + x2) - minX) - maxX);
    int64_t j6 = (int64_t)(((y1 + y2) - minY) - maxY);
    int64_t dimX2Abs = dimX2 > 0 ? dimX2 : -dimX2;
    if ((j5 > 0 ? j5 : -j5) > dimX + dimX2Abs) return false;
    int64_t dimY2Abs = dimY2 > 0 ? dimY2 : -dimY2;
    if ((j6 > 0 ? j6 : -j6) > dimY + dimY2Abs) return false;
    int64_t j9 = (j5 * dimY2) - (j6 * dimX2);
    if (j9 <= 0) j9 = -j9;
    return j9 <= (dimX * dimY2Abs) + (dimY * dimX2Abs);
}

bool GameObject::aabbIntersects(int minX, int minY, int maxX, int maxY, int checkMinX, int checkMinY, int checkMaxX, int checkMaxY) {
    return maxX >= checkMinX && minX <= checkMaxX && maxY >= checkMinY && minY <= checkMaxY;
}

void GameObject::setIsDirtyRecursive() {
    GameObject *obj = this;
    while (obj != nullptr) {
        obj->renderMatrixIsDirty = true;
        obj->objectMatrixIsDirty = true;
        obj->geometryTransformIsDirty = true;
        obj = obj->getNextNodeDescendToChildren(this);
    }
}

void GameObject::recalcAbsObjectMatrix() {
    absoluteObjectMatrix.setFromMatrix(&localObjectMatrix);
    for (GameObject *parent = parentNode; parent != nullptr; parent = parent->parentNode) {
        Matrix::multMatrices(&parent->localObjectMatrix, &absoluteObjectMatrix, &absoluteObjectMatrix);
    }
    absoluteObjectMatrix.invert(&invAbsoluteObjectMatrix);
    objectMatrixIsDirty = false;
}

void GameObject::loadObjectMatrixToTarget(Matrix *dest) {
    if (objectMatrixIsDirty) recalcAbsObjectMatrix();
    dest->setFromMatrix(&absoluteObjectMatrix);
}

void GameObject::makeObjectLinks(GameObject **objects, int count) {
    for (int i = 0; i < count; i++) {
        GameObject *obj = objects[i];
        if (obj == nullptr) continue;
        if (obj->parentIdx > -1 && obj->parentIdx < count) {
            GameObject *jVar2 = objects[obj->parentIdx];
            obj->parentNode = jVar2;
            if (jVar2 && jVar2->firstChildNode == nullptr) jVar2->firstChildNode = obj;
        }
        if (obj->previousIdx > -1 && obj->previousIdx < count) {
            GameObject *prevObj = objects[obj->previousIdx];
            obj->previousNode = prevObj;
            if (prevObj) prevObj->nextNode = obj;
        }
    }
    for (int i = 0; i < count; i++) {
        if (!objects[i]) continue;
        objects[i]->renderMatrixIsDirty = true;
        objects[i]->bboxIsDirty = true;
        objects[i]->objectMatrixIsDirty = true;
        objects[i]->recalcAbsObjectMatrix();
        objects[i]->loadObjectMatrixToTarget(&tmpObjMatrix);
        objects[i]->renderCalcMatrix.setFromMatrix(&tmpObjMatrix);
        objects[i]->renderCalcMatrix.invert(&objects[i]->inverseRenderCalcMatrix);
    }
}

GameObject *GameObject::getObjectRoot() {
    GameObject *rsl = this;
    while (rsl->parentNode != nullptr) rsl = rsl->parentNode;
    return rsl;
}

GameObject *GameObject::getNextNodeDescendToChildren(GameObject *root) {
    if (root == nullptr) return nullptr;
    if (firstChildNode != nullptr) return firstChildNode;
    if (this == root) return nullptr;
    if (nextNode != nullptr) return nextNode;
    GameObject *parent = parentNode;
    while (parent != nullptr && parent != root) {
        if (parent->nextNode != nullptr) return parent->nextNode;
        parent = parent->parentNode;
    }
    return nullptr;
}

GameObject *GameObject::searchByObjId(short searchId) {
    GameObject *result = this;
    while (result != nullptr && result->objectId != searchId) {
        result = result->getNextNodeDescendToChildren(this);
    }
    return result;
}

bool GameObject::isChildOf(GameObject *other) {
    for (GameObject *parent = parentNode; parent != nullptr; parent = parent->parentNode) {
        if (other == parent) return true;
    }
    return false;
}

GameObject *GameObject::getNextNode(GameObject *root) {
    if (root == nullptr || this == root) return nullptr;
    if (nextNode != nullptr) return nextNode;
    GameObject *parent = parentNode;
    while (parent != nullptr && parent != root) {
        if (parent->nextNode != nullptr) return parent->nextNode;
        parent = parent->parentNode;
    }
    return nullptr;
}

void GameObject::makeIndependent() {
    GameObject *objRoot = getObjectRoot();
    if (parentNode != nullptr && parentNode != objRoot) {
        loadObjectMatrixToTarget(&tmpObjMatrix);
        localObjectMatrix.setFromMatrix(&tmpObjMatrix);
        setParent(objRoot);
    }
}

void GameObject::setParent(GameObject *parent) {
    if (parent == nullptr || parent == this || parent->isChildOf(this)) return;
    despawn();
    nextNode = parent->firstChildNode;
    if (nextNode != nullptr) nextNode->previousNode = this;
    parentNode = parent;
    parentNode->firstChildNode = this;
}

void GameObject::despawn() {
    if (parentNode != nullptr) {
        if (parentNode->firstChildNode == this) {
            parentNode->firstChildNode = nextNode;
            if (nextNode != nullptr) nextNode->previousNode = nullptr;
        } else {
            if (previousNode != nullptr) previousNode->nextNode = nextNode;
            if (nextNode != nullptr) nextNode->previousNode = previousNode;
        }
        parentNode = nullptr;
        nextNode = nullptr;
        previousNode = nullptr;
    }
}

void GameObject::setBBoxIsDirty() {
    GameObject *obj = this;
    while (obj != nullptr) { obj->bboxIsDirty = true; obj = obj->parentNode; }
}

void GameObject::updateBBox() {
    if (bboxIsDirty) {
        allBBoxMinX = bboxMinX; allBBoxMinY = bboxMinY;
        allBBoxMaxX = bboxMaxX; allBBoxMaxY = bboxMaxY;
        for (GameObject *obj = firstChildNode; obj != nullptr; obj = obj->nextNode) {
            obj->updateBBox();
            // Transform the child's local-space rectangle with its matrix and merge the
            // resulting axis-aligned bounds (center/extents form, no 4-corner loop).
            int64_t cx = ((int64_t)obj->allBBoxMinX + obj->allBBoxMaxX) >> 1;
            int64_t cy = ((int64_t)obj->allBBoxMinY + obj->allBBoxMaxY) >> 1;
            int64_t hx = ((int64_t)obj->allBBoxMaxX - obj->allBBoxMinX) >> 1;
            int64_t hy = ((int64_t)obj->allBBoxMaxY - obj->allBBoxMinY) >> 1;
            const Matrix &m = obj->localObjectMatrix;
            int64_t ncx, ncy, ex, ey;
            if (m.m00 == 65536 && m.m01 == 0 && m.m10 == 0 && m.m11 == 65536) {
                ncx = cx + m.translationX;
                ncy = cy + m.translationY;
                ex = hx;
                ey = hy;
            } else {
                ncx = (((int64_t)m.m00 * cx + (int64_t)m.m01 * cy) >> 16) + m.translationX;
                ncy = (((int64_t)m.m10 * cx + (int64_t)m.m11 * cy) >> 16) + m.translationY;
                int64_t am00 = m.m00 < 0 ? -(int64_t)m.m00 : (int64_t)m.m00;
                int64_t am01 = m.m01 < 0 ? -(int64_t)m.m01 : (int64_t)m.m01;
                int64_t am10 = m.m10 < 0 ? -(int64_t)m.m10 : (int64_t)m.m10;
                int64_t am11 = m.m11 < 0 ? -(int64_t)m.m11 : (int64_t)m.m11;
                ex = (am00 * hx + am01 * hy) >> 16;
                ey = (am10 * hx + am11 * hy) >> 16;
            }
            int wMinX = (int)(ncx - ex); int wMaxX = (int)(ncx + ex);
            int wMinY = (int)(ncy - ey); int wMaxY = (int)(ncy + ey);
            if (wMinX < allBBoxMinX) allBBoxMinX = wMinX;
            if (wMinY < allBBoxMinY) allBBoxMinY = wMinY;
            if (wMaxX > allBBoxMaxX) allBBoxMaxX = wMaxX;
            if (wMaxY > allBBoxMaxY) allBBoxMaxY = wMaxY;
        }
        bboxIsDirty = false;
    }
}

void GameObject::drawBBox(Graphics *graphics, Matrix *rootMatrix) {
    int bounds[4];
    get2DBoundsAbs(rootMatrix, bounds);
    graphics->drawRect(bounds[0], bounds[1], bounds[2], bounds[3]);
}

void GameObject::debugDraw(Graphics *graphics, int color, Matrix *rootMatrix) {
    (void)graphics; (void)color; (void)rootMatrix;
}

// ---------------------------------------------------------------------------
// GeometryObject
// ---------------------------------------------------------------------------
int *GeometryObject::TEMP_QUAD_XS = nullptr;
int *GeometryObject::TEMP_QUAD_YS = nullptr;
int GeometryObject::tempQuadCapacity = 0;

GeometryObject::GeometryObject() { objType = TYPEID; }

int GeometryObject::readData(const uint8_t *src, int dataPos) {
    dataPos = GameObject::readData(src, dataPos);
    vertexCount = readShort(src, dataPos) + 1;
    int facepointCount = readShort(src, dataPos + 2);
    rgbColor = readInt(src, dataPos + 4);
    xCoordBuffer = (int *)arenaAlloc(sizeof(int) * vertexCount);
    yCoordBuffer = (int *)arenaAlloc(sizeof(int) * vertexCount);
    xbuf_transformed = (int *)arenaAlloc(sizeof(int) * vertexCount);
    ybuf_transformed = (int *)arenaAlloc(sizeof(int) * vertexCount);
    indexBuffer = (short *)arenaAlloc(sizeof(short) * facepointCount);
    indexCount = facepointCount;
    uint8_t dataBitSize = src[dataPos + 8];
    short vertexXBase = readShort(src, dataPos + 9);
    dataPos = decomposeBytesToInts(xCoordBuffer, vertexCount - 1, vertexXBase, src, dataPos + 11, dataBitSize);
    short vertexYBase = readShort(src, dataPos);
    dataPos = decomposeBytesToInts(yCoordBuffer, vertexCount - 1, vertexYBase, src, dataPos + 2, dataBitSize);
    dataPos = decomposeBytesToShorts(indexBuffer, facepointCount, 0, 1, src, dataPos + 1, src[dataPos]);
    xCoordBuffer[vertexCount - 1] = xCoordBuffer[0];
    yCoordBuffer[vertexCount - 1] = yCoordBuffer[0];
    event = readShort(src, dataPos);
    dataPos += 2;
    initialize();
    return dataPos;
}

void GeometryObject::initialize() {
    GameObject::initialize();
    for (int i = 0; i < vertexCount; i++) {
        if (xCoordBuffer[i] < bboxMinX) bboxMinX = xCoordBuffer[i];
        if (xCoordBuffer[i] > bboxMaxX) bboxMaxX = xCoordBuffer[i];
        if (yCoordBuffer[i] < bboxMinY) bboxMinY = yCoordBuffer[i];
        if (yCoordBuffer[i] > bboxMaxY) bboxMaxY = yCoordBuffer[i];
    }
}

__attribute__((section(".itcm.text.gameobj2"), noinline)) void GeometryObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    if (geometryTransformIsDirty) {
        loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
        int tx = rootMatrix->translationX;
        int ty = rootMatrix->translationY;
        rootMatrix->translationX = 0;
        rootMatrix->translationY = 0;
        Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
        rootMatrix->translationX = tx;
        rootMatrix->translationY = ty;
        for (int i = 0; i < vertexCount; i++) {
            Matrix::temp.mulVector(xCoordBuffer[i], yCoordBuffer[i]);
            xbuf_transformed[i] = Matrix::vectorMulRslX >> 16;
            ybuf_transformed[i] = Matrix::vectorMulRslY >> 16;
        }
        geometryTransformIsDirty = false;
    }
    int maxX = GameRuntime::currentWidth - 1;
    int maxY = FB_HEIGHT - 1;
    int tx = rootMatrix->translationX >> 16;
    int ty = rootMatrix->translationY >> 16;
    graphics->setColor((uint32_t)BounceGame::getStolenColorIfApplicable(rgbColor));
    for (int faceIdx = 0; faceIdx < indexCount; faceIdx += 3) {
        short v1 = indexBuffer[faceIdx];
        short v2 = indexBuffer[faceIdx + 1];
        short v3 = indexBuffer[faceIdx + 2];
        int x1 = xbuf_transformed[v1] + tx;
        int x2 = xbuf_transformed[v2] + tx;
        int x3 = xbuf_transformed[v3] + tx;
        int y1 = ybuf_transformed[v1] + ty;
        int y2 = ybuf_transformed[v2] + ty;
        int y3 = ybuf_transformed[v3] + ty;
        if ((x1 >= 0 || x2 >= 0 || x3 >= 0) && (y1 >= 0 || y2 >= 0 || y3 >= 0) &&
            (x1 <= maxX || x2 <= maxX || x3 <= maxX) && (y1 <= maxY || y2 <= maxY || y3 <= maxY)) {
            graphics->fillTriangle(x1, y1, x2, y2, x3, y3);
        }
    }
    debugDraw(graphics, 0xFF0000, rootMatrix);
}

// ---------------------------------------------------------------------------
// EggObject
// ---------------------------------------------------------------------------
EggObject::EggObject() { objType = TYPEID; }

void EggObject::initialize() {
    bboxMinX = -45 << 16;
    bboxMaxX = 45 << 16;
    bboxMinY = -45 << 16;
    bboxMaxY = 45 << 16;
}

void EggObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    (void)graphics;
    loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
    Matrix::multMatrices(rootMatrix, &GameObject::tmpObjMatrix, &Matrix::temp);
    GameRuntime::drawImageRes(Matrix::temp.translationX >> 16, Matrix::temp.translationY >> 16, 208);
    debugDraw(graphics, 0xFFBF00, rootMatrix);
}

// ---------------------------------------------------------------------------
// ParticleObject
// ---------------------------------------------------------------------------
bool ParticleObject::existAnyParticle = false;
int ParticleObject::pointRotationResult[2];

ParticleObject::ParticleObject() { objType = TYPEID; particleCount = -1; }

void ParticleObject::init(int maxParticles, int accelX, int accelY, int ambientVelocityX, int ambientVelocityY,
                          int falloff, int type, const int *spriteIDs, int spriteCount, int animationLifespan, int zCoord) {
    if (!existAnyParticle) existAnyParticle = true;
    particleLifespans = new int[maxParticles]();
    particlePositionsX = new int[maxParticles]();
    particlePositionsY = new int[maxParticles]();
    velocityX = new int[maxParticles]();
    velocityY = new int[maxParticles]();
    particleImageIndices = new int8_t[maxParticles]();
    if (type == TYPE_SHOWER) {
        showerTimer = new short[maxParticles]();
        showerDir = new int8_t[maxParticles]();
    }
    maxParticleCount = maxParticles;
    this->accelX = accelX;
    this->accelY = accelY;
    this->ambientVelocityX = ambientVelocityX;
    this->ambientVelocityY = ambientVelocityY;
    this->falloff = falloff;
    particleCount = -1;
    this->type = type;
    objType = TYPEID;
    imageIDs = spriteIDs;
    imageCount = spriteCount;
    this->animationLifespan = animationLifespan;
    this->zCoord = (int8_t)zCoord;
}

void ParticleObject::rotatePoint(int angleDeg, int x, int y) {
    short sinv = BounceGame::SIN_COS_TABLE[angleDeg % 360];
    short cosv = BounceGame::SIN_COS_TABLE[(angleDeg + 90) % 360];
    pointRotationResult[0] = ((x * cosv) - (y * sinv)) / 360;
    pointRotationResult[1] = ((sinv * x) + (cosv * y)) / 360;
}

void ParticleObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    (void)graphics;
    int delta = GameRuntime::getFrameDeltaMs();
    const int rm00 = rootMatrix->m00, rm01 = rootMatrix->m01;
    const int rm10 = rootMatrix->m10, rm11 = rootMatrix->m11;
    const int rtx = rootMatrix->translationX, rty = rootMatrix->translationY;
    const bool simpleTransform = (rm00 == 65536 && rm01 == 0 && rm10 == 0 && rm11 == 65536);
    int singleFrameCount = -1;
    if (imageCount == 1) singleFrameCount = GameRuntime::getImageAnimationFrameCount(imageIDs[0]);
    int particleIndex = 0;
    while (particleIndex < particleCount + 1) {
        particleLifespans[particleIndex] -= delta;
        bool lifespanEnd;
        if (particleLifespans[particleIndex] > 0) {
            if (falloff != 0) {
                velocityX[particleIndex] -= ((velocityX[particleIndex] * falloff) * delta) >> 14;
                velocityY[particleIndex] -= ((velocityY[particleIndex] * falloff) * delta) >> 14;
            }
            velocityX[particleIndex] += (accelX * delta);
            velocityY[particleIndex] += (accelY * delta);
            if (type == TYPE_BUBBLES && velocityY[particleIndex] > maxVelocityY) {
                velocityY[particleIndex] = maxVelocityY;
            } else if (type == TYPE_SHOWER) {
                showerTimer[particleIndex] -= delta;
                if (showerTimer[particleIndex] <= 0) {
                    showerTimer[particleIndex] = (short)(abs(BounceGame::mRNG.nextInt() % 200) + 300);
                    showerDir[particleIndex] = (int8_t)(abs(BounceGame::mRNG.nextInt()) & 3);
                }
                int angle = delta / 2;
                if (showerDir[particleIndex] == 1) {
                    rotatePoint(angle, velocityX[particleIndex], velocityY[particleIndex]);
                    velocityX[particleIndex] = pointRotationResult[0];
                    velocityY[particleIndex] = pointRotationResult[1];
                } else if (showerDir[particleIndex] == 2) {
                    rotatePoint(359 - angle, velocityX[particleIndex], velocityY[particleIndex]);
                    velocityX[particleIndex] = pointRotationResult[0];
                    velocityY[particleIndex] = pointRotationResult[1];
                }
            } else if (type == TYPE_COLLAPSE) {
                rotatePoint(delta / 5, velocityX[particleIndex], velocityY[particleIndex]);
                velocityX[particleIndex] = pointRotationResult[0];
                velocityY[particleIndex] = pointRotationResult[1];
            }
            particlePositionsX[particleIndex] += (((velocityX[particleIndex] + ambientVelocityX) * delta) >> 4);
            particlePositionsY[particleIndex] += (((velocityY[particleIndex] + ambientVelocityY) * delta) >> 4);
            lifespanEnd = false;
        } else {
            lifespanEnd = true;
        }
        if (type == TYPE_BUBBLES && particlePositionsY[particleIndex] >= bubblePopY) lifespanEnd = true;
        int i;
        if (!lifespanEnd) {
            int imgId;
            int frameCount;
            if (imageCount == 1) {
                imgId = imageIDs[0];
                frameCount = singleFrameCount;
            } else {
                imgId = imageIDs[particleImageIndices[particleIndex]];
                frameCount = GameRuntime::getImageAnimationFrameCount(imgId);
            }
            int frame;
            if (frameCount <= 8) {
                int n = particleLifespans[particleIndex] * frameCount;
                frame = 0;
                while (n >= animationLifespan) { n -= animationLifespan; frame++; }
            } else {
                frame = (particleLifespans[particleIndex] * frameCount) / animationLifespan;
            }
            if (frame > frameCount - 1) frame = frameCount - 1;
            int outX, outY;
            if (simpleTransform) {
                outX = particlePositionsX[particleIndex] + rtx;
                outY = particlePositionsY[particleIndex] + rty;
            } else {
                int px = particlePositionsX[particleIndex];
                int py = particlePositionsY[particleIndex];
                outX = (int)(((int64_t)rm00 * px + (int64_t)rm01 * py) >> 16) + rtx;
                outY = (int)(((int64_t)rm10 * px + (int64_t)rm11 * py) >> 16) + rty;
            }
            int frameMap = GameRuntime::getImageIdAfterAnimation(imgId, (frameCount - 1) - frame);
            GameRuntime::drawImageRes(outX, outY, frameMap);
            i = particleIndex;
        } else if (particleIndex == particleCount) {
            particleCount--;
            i = particleIndex;
        } else {
            particleLifespans[particleIndex] = particleLifespans[particleCount];
            particlePositionsX[particleIndex] = particlePositionsX[particleCount];
            particlePositionsY[particleIndex] = particlePositionsY[particleCount];
            velocityX[particleIndex] = velocityX[particleCount];
            velocityY[particleIndex] = velocityY[particleCount];
            particleCount--;
            i = particleIndex - 1;
        }
        particleIndex = i + 1;
    }
}

void ParticleObject::attachToObject(GameObject *obj) {
    setParent(obj);
    localObjectMatrix.m00 = 65536; localObjectMatrix.m01 = 0; localObjectMatrix.translationX = 0;
    localObjectMatrix.m10 = 0; localObjectMatrix.m11 = 65536; localObjectMatrix.translationY = 0;
    renderCalcMatrix.setFromMatrix(&localObjectMatrix);
    initialize();
}

void ParticleObject::emitCircle(int count, int posX, int posY, int dirScaleX, int dirScaleY, int lifespanBase, int lifespanRange) {
    (void)dirScaleY;
    if (count + 1 + particleCount > maxParticleCount) count = (maxParticleCount - particleCount) - 1;
    for (int i = 0; i < count; i++) {
        int sinIdx = (i * 360) / count;
        int cosIdx = sinIdx + 90 >= 360 ? (sinIdx + 90) - 360 : sinIdx + 90;
        particleCount++;
        particleLifespans[particleCount] = lifespanRange != 0 ? (BounceGame::mRNG.nextInt() % lifespanRange) + lifespanBase : lifespanBase;
        particlePositionsX[particleCount] = posX;
        particlePositionsY[particleCount] = posY;
        velocityX[particleCount] = BounceGame::SIN_COS_TABLE[sinIdx] * dirScaleX;
        velocityY[particleCount] = BounceGame::SIN_COS_TABLE[cosIdx] * dirScaleX;
        if (type == TYPE_SPRITE_BY_PARTICLE_NO) {
            particleImageIndices[particleCount] = (int8_t)(i % imageCount);
        } else if (type == TYPE_SHOWER) {
            int8_t av = (int8_t)abs(BounceGame::mRNG.nextInt() % imageCount);
            if (av > 1) av = (int8_t)abs(BounceGame::mRNG.nextInt() % imageCount);
            particleImageIndices[particleCount] = av;
        } else {
            particleImageIndices[particleCount] = (int8_t)abs(BounceGame::mRNG.nextInt() % imageCount);
        }
    }
}

void ParticleObject::emitBlast(int count, int posX, int posY, int directionScaleBase, int directionScaleRange,
                               int directionX, int directionY, int directionBias, int lifespanBase, int lifespanRange) {
    if (particleCount + count + 1 > maxParticleCount) count = (maxParticleCount - particleCount) - 1;
    for (int i = 0; i < count; i++) {
        int velocityScale = directionScaleRange != 0 ? (BounceGame::mRNG.nextInt() % directionScaleRange) + directionScaleBase : directionScaleBase;
        particleCount++;
        particleLifespans[particleCount] = lifespanRange != 0 ? (BounceGame::mRNG.nextInt() % lifespanRange) + lifespanBase : lifespanBase;
        particlePositionsX[particleCount] = posX;
        particlePositionsY[particleCount] = posY;
        int bias = directionBias != 0 ? directionBias : 1;
        velocityX[particleCount] = ((((BounceGame::mRNG.nextInt() % bias) << 10) + directionX) * velocityScale) >> 8;
        velocityY[particleCount] = ((((BounceGame::mRNG.nextInt() % bias) << 10) + directionY) * velocityScale) >> 8;
        particleImageIndices[particleCount] = (int8_t)abs(BounceGame::mRNG.nextInt() % imageCount);
    }
}

void ParticleObject::emitBurst(int count, int posX, int posY, int dispBase, int dispRange, int dirAngleBase,
                               int dirAngleRange, int lifespanBase, int lifespanRange) {
    if (count + 1 + particleCount > maxParticleCount) count = (maxParticleCount - particleCount) - 1;
    for (int i = 0; i < count; i++) {
        int dirAngleRng = dirAngleBase + (BounceGame::mRNG.nextInt() % ((dirAngleRange / 2) + 1));
        int dirAngleNormTemp = dirAngleRng - (dirAngleRng >= 360 ? 360 : 0);
        int dirAngle = dirAngleNormTemp + (dirAngleNormTemp < 0 ? 360 : 0);
        int dirAngleCosIdx = dirAngle + 90 >= 360 ? dirAngle - 270 : dirAngle + 90;
        int rndDirScale = dispRange != 0 ? (BounceGame::mRNG.nextInt() % dispRange) + dispBase : dispBase;
        particleCount++;
        particleLifespans[particleCount] = lifespanRange != 0 ? (BounceGame::mRNG.nextInt() % lifespanRange) + lifespanBase : lifespanBase;
        particlePositionsX[particleCount] = posX;
        particlePositionsY[particleCount] = posY;
        velocityX[particleCount] = BounceGame::SIN_COS_TABLE[dirAngle] * rndDirScale;
        velocityY[particleCount] = BounceGame::SIN_COS_TABLE[dirAngleCosIdx] * rndDirScale;
        if (type == TYPE_SPRITE_4DIR) {
            if (dirAngle >= 35 && dirAngle <= 90) particleImageIndices[particleCount] = 2;
            else if (dirAngle < 35) particleImageIndices[particleCount] = 3;
            else if (dirAngle > 325) particleImageIndices[particleCount] = 1;
            else particleImageIndices[particleCount] = 0;
        } else if (type == TYPE_SPRITE_2DIR) {
            if (dirAngleBase == 0 || dirAngleBase == 180) particleImageIndices[particleCount] = 0;
            else particleImageIndices[particleCount] = 1;
        } else {
            particleImageIndices[particleCount] = (int8_t)abs(BounceGame::mRNG.nextInt() % imageCount);
        }
    }
}

void ParticleObject::emitIndependentBursts(int count, int posXMin, int posYMin, int posXMax, int posYMax,
                                           int dispBase, int dispRange, int dirAngleBase, int dirAngleRange,
                                           int lifespanBase, int lifespanRange) {
    for (int i = 0; i < count; i++) {
        int rx = abs(BounceGame::mRNG.nextInt() % ((posXMax - posXMin) + 1));
        int ry = abs(BounceGame::mRNG.nextInt() % ((posYMax - posYMin) + 1));
        emitBurst(1, posXMin + rx, posYMin + ry, dispBase, dispRange, dirAngleBase, dirAngleRange, lifespanBase, lifespanRange);
    }
}

void ParticleObject::emitTrail(int count, int posX, int posY, int dim, int dispBase, int dispRange,
                               int dirAngleBase, int dirAngleRange, int lifespanBase, int lifespanRange) {
    for (int i = 0; i < count; i++) {
        int dispX, dispY;
        int guard = 0;
        do {
            dispX = BounceGame::mRNG.nextInt() % ((dim * 2) + 1);
            dispY = BounceGame::mRNG.nextInt() % ((dim * 2) + 1);
        } while ((dispX * dispX + dispY * dispY > dim * dim) && ++guard < 100);
        emitBurst(1, posX + dispX, posY + dispY, dispBase, dispRange, dirAngleBase, dirAngleRange, lifespanBase, lifespanRange);
    }
}
