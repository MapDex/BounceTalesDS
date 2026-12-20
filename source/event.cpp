#include "game.h"
#include <string.h>
#include <math.h>

int *EventObject::eventVars = nullptr;
int EventObject::readPtr = 0;
EventObject **EventObject::currentEvents = nullptr;
int EventObject::currentEventCount = 0;
GameObject *EventObject::triggerCandidates[2] = { nullptr, nullptr };

static inline float intBitsToFloat(int32_t i) {
    float f;
    memcpy(&f, &i, sizeof(f));
    return f;
}
static inline int32_t floatToIntBits(float f) {
    int32_t i;
    memcpy(&i, &f, sizeof(i));
    return i;
}

EventObject::EventObject() { objType = TYPEID; }

int EventObject::readData(const uint8_t *b, int dataPos) {
    dataPos = GameObject::readData(b, dataPos);
    bboxMinX = readShort(b, dataPos + 0) << 16;
    bboxMaxY = readShort(b, dataPos + 2) << 16;
    bboxMaxX = readShort(b, dataPos + 4) << 16;
    bboxMinY = readShort(b, dataPos + 6) << 16;
    dataPos += 8;
    eventState = (signed char)b[dataPos++];
    if (eventState == STATE_ACTIVE) currentEvent = 0;
    triggerByLeave = (signed char)b[dataPos++];
    repeatable = (signed char)b[dataPos++];
    triggerObjId = readShort(b, dataPos); dataPos += 2;
    eventCount = (signed char)b[dataPos++];
    int n = eventCount < 0 ? 0 : eventCount;
    events = (uint8_t **)arenaAlloc(sizeof(uint8_t *) * (n > 0 ? n : 1));
    eventLens = (int *)arenaAlloc(sizeof(int) * (n > 0 ? n : 1));
    for (int eventIdx = 0; eventIdx < n; eventIdx++) {
        int evCmdCount = b[dataPos++] & 0xFF;
        uint8_t *cmd = (uint8_t *)arenaAlloc(evCmdCount > 0 ? evCmdCount : 1);
        for (int i = 0; i < evCmdCount; i++) cmd[i] = b[dataPos++];
        events[eventIdx] = cmd;
        eventLens[eventIdx] = evCmdCount;
    }
    flags |= FLAG_NODRAW;
    return dataPos;
}

void EventObject::draw(Graphics *graphics, Matrix *rootMatrix) {
    (void)graphics; (void)rootMatrix;
}

void EventObject::changeEventState(int newState) {
    switch (eventState) {
        case STATE_WAITING:
            if (newState == STATE_ACTIVE) { eventState = STATE_ACTIVE; currentEvent = 0; }
            if (newState == STATE_TERMINATED) { eventState = STATE_TERMINATED; }
            break;
        case STATE_TERMINATED:
            if (newState == STATE_WAITING) { eventState = STATE_WAITING; resetTransformEvents(); }
            break;
        case STATE_ACTIVE:
            if (newState == STATE_TERMINATED || newState == STATE_PAUSED) eventState = (signed char)newState;
            break;
        case STATE_PAUSED:
            if (newState == STATE_ACTIVE) eventState = STATE_ACTIVE;
            break;
        default: break;
    }
}

float EventObject::getFloatEventVar(signed char b) {
    return intBitsToFloat(eventVars[(uint8_t)b]);
}

void EventObject::setFloatEventVar(signed char b, float f) {
    eventVars[(uint8_t)b] = floatToIntBits(f);
}

float EventObject::readFloat(const uint8_t *arr, int offset) {
    uint8_t dataType = arr[offset];
    readPtr = offset + 1;
    switch (dataType) {
        case 1: readPtr++; return getFloatEventVar(arr[offset + 1]);
        case 2: readPtr++; return (float)eventVars[arr[offset + 1]];
        case 16: readPtr += 4; return intBitsToFloat(GameObject::readInt(arr, offset + 1));
        case 32: readPtr += 4; return (float)GameObject::readInt(arr, offset + 1);
        default: return 0.0f;
    }
}

int EventObject::readInteger(const uint8_t *data, int offset) {
    uint8_t size = data[offset];
    readPtr = 4;
    switch (size) {
        case 2: readPtr++; return eventVars[data[offset + 1]];
        case 32: readPtr += 4; return GameObject::readInt(data, offset + 1);
        default: return 0;
    }
}

void EventObject::write16(uint8_t *bArr, int offset, int value) {
    bArr[offset] = (uint8_t)(value >> 8);
    bArr[offset + 1] = (uint8_t)value;
}

void EventObject::write32(uint8_t *bArr, int offset, int value) {
    bArr[offset] = (uint8_t)((uint32_t)value >> 24);
    bArr[offset + 1] = (uint8_t)(value >> 16);
    bArr[offset + 2] = (uint8_t)(value >> 8);
    bArr[offset + 3] = (uint8_t)value;
}

bool EventObject::executeEvent(uint8_t *evCmd) {
    switch (evCmd[0]) {
        case EV_MESSAGE: {
            int scriptIdx = GameObject::readShort(evCmd, 1);
            int msg = StringManager::scriptMessageToMsgId(scriptIdx);
            if (!BounceGame::wasLevelBeaten(LEVEL_FINAL_RIDE)) BounceGame::pushFieldMessage(msg);
            return true;
        }
        case EV_OBJ_ANIMATE: {
            GameObject *spriteGO = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (spriteGO != nullptr && spriteGO->getObjType() == SpriteObject::TYPEID) {
                SpriteObject *sprite = (SpriteObject *)spriteGO;
                sprite->onPlayerContact();
            }
            return true;
        }
        case EV_EVENT_TERMINATE: {
            int idx = (int8_t)evCmd[1];
            if (idx >= 0 && idx < currentEventCount) currentEvents[idx]->changeEventState(STATE_TERMINATED);
            return true;
        }
        case EV_EVENT_CANCEL: {
            int idx = (int8_t)evCmd[1];
            if (idx >= 0 && idx < currentEventCount) currentEvents[idx]->changeEventState(STATE_WAITING);
            return true;
        }
        case EV_EVENT_START: {
            int idx = (int8_t)evCmd[1];
            if (idx >= 0 && idx < currentEventCount) currentEvents[idx]->changeEventState(STATE_ACTIVE);
            return true;
        }
        case EV_EVENT_PAUSE: {
            int idx = (int8_t)evCmd[1];
            if (idx >= 0 && idx < currentEventCount) currentEvents[idx]->changeEventState(STATE_PAUSED);
            return true;
        }
        case EV_WAIT: {
            short waitTime = GameObject::readShort(evCmd, 3);
            if (waitTime < 0) {
                evCmd[3] = evCmd[1];
                evCmd[4] = evCmd[2];
                return true;
            } else {
                write16(evCmd, 3, waitTime - GameRuntime::updateDelta);
                return false;
            }
        }
        case EV_VAR_SET:
            if (evCmd[1] == 1) setFloatEventVar((signed char)evCmd[2], readFloat(evCmd, 3));
            if (evCmd[1] == 2) eventVars[evCmd[2]] = readInteger(evCmd, 3);
            return true;
        case EV_VAR_ADD:
            if (evCmd[1] == 1) setFloatEventVar((signed char)evCmd[2], getFloatEventVar((signed char)evCmd[2]) + readFloat(evCmd, 3));
            if (evCmd[1] == 2) eventVars[evCmd[2]] += readInteger(evCmd, 3);
            return true;
        case EV_VAR_SUB:
            if (evCmd[1] == 1) setFloatEventVar((signed char)evCmd[2], getFloatEventVar((signed char)evCmd[2]) - readFloat(evCmd, 3));
            if (evCmd[1] == 2) eventVars[evCmd[2]] -= readInteger(evCmd, 3);
            return true;
        case EV_VAR_MUL:
            if (evCmd[1] == 1) setFloatEventVar((signed char)evCmd[2], getFloatEventVar((signed char)evCmd[2]) * readFloat(evCmd, 3));
            if (evCmd[1] == 2) eventVars[evCmd[2]] *= readInteger(evCmd, 3);
            return true;
        case EV_VAR_DIV:
            if (evCmd[1] == 1) setFloatEventVar((signed char)evCmd[2], getFloatEventVar((signed char)evCmd[2]) / readFloat(evCmd, 3));
            if (evCmd[1] == 2) eventVars[evCmd[2]] /= readInteger(evCmd, 3);
            return true;
        case EV_BRANCH_IF_NE:
            if (evCmd[1] == 2) {
                if (eventVars[evCmd[2]] == readInteger(evCmd, 3)) return true;
            } else if (evCmd[1] == 1 && getFloatEventVar((signed char)evCmd[2]) == readFloat(evCmd, 3)) return true;
            currentEvent = (signed char)(evCmd[readPtr] - 2);
            return true;
        case EV_BRANCH_IF_EQ:
            if (evCmd[1] == 2) {
                if (eventVars[evCmd[2]] != readInteger(evCmd, 3)) return true;
            } else if (evCmd[1] == 1 && getFloatEventVar((signed char)evCmd[2]) != readFloat(evCmd, 3)) return true;
            currentEvent = (signed char)(evCmd[readPtr] - 2);
            return true;
        case EV_BRANCH_IF_GEQ:
            if (evCmd[1] == 2) {
                if (eventVars[evCmd[2]] < readInteger(evCmd, 3)) return true;
            } else if (evCmd[1] == 1 && getFloatEventVar((signed char)evCmd[2]) < readFloat(evCmd, 3)) return true;
            currentEvent = (signed char)(evCmd[readPtr] - 2);
            return true;
        case EV_BRANCH_IF_LEQ:
            if (evCmd[1] == 2) {
                if (eventVars[evCmd[2]] > readInteger(evCmd, 3)) return true;
            } else if (evCmd[1] == 1 && getFloatEventVar((signed char)evCmd[2]) > readFloat(evCmd, 3)) return true;
            currentEvent = (signed char)(evCmd[readPtr] - 2);
            return true;
        case EV_OBJ_MOVE: {
            GameObject *moveobj = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (moveobj == nullptr) return true;
            int counter = GameObject::readInt(evCmd, 15);
            int delta = GameRuntime::updateDelta;
            if (delta >= counter) {
                evCmd[15] = evCmd[11]; evCmd[16] = evCmd[12];
                evCmd[17] = evCmd[13]; evCmd[18] = evCmd[14];
                delta = counter;
            }
            moveobj->localObjectMatrix.translationX += GameObject::readInt(evCmd, 3) * delta;
            moveobj->localObjectMatrix.translationY += GameObject::readInt(evCmd, 7) * delta;
            moveobj->setIsDirtyRecursive();
            moveobj->setBBoxIsDirty();
            int newCounter = counter - delta;
            if (newCounter <= 0) return true;
            write32(evCmd, 15, newCounter);
            return false;
        }
        case EV_OBJ_ROTATE: {
            GameObject *rotObj = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (rotObj == nullptr) return true;
            int counter = GameObject::readInt(evCmd, 11);
            int duration = GameObject::readInt(evCmd, 7);
            int delta = GameRuntime::updateDelta;
            if (counter == duration) {
                write32(evCmd, 15, rotObj->localObjectMatrix.m00);
                write32(evCmd, 19, rotObj->localObjectMatrix.m01);
                write32(evCmd, 23, rotObj->localObjectMatrix.m10);
                write32(evCmd, 27, rotObj->localObjectMatrix.m11);
            }
            if (counter - delta <= 0) {
                evCmd[11] = evCmd[7]; evCmd[12] = evCmd[8];
                evCmd[13] = evCmd[9]; evCmd[14] = evCmd[10];
                counter = 0;
            }
            if (duration == 0) return true;
            float rotation = (float)(((int64_t)GameObject::readInt(evCmd, 3) * (int64_t)(duration - counter)) / (int64_t)duration) / 65536.0f;
            Matrix::temp.setRotation(rotation);
            Matrix::temp.translationX = 0;
            Matrix::temp.translationY = 0;
            rotObj->localObjectMatrix.m00 = GameObject::readInt(evCmd, 15);
            rotObj->localObjectMatrix.m01 = GameObject::readInt(evCmd, 19);
            rotObj->localObjectMatrix.m10 = GameObject::readInt(evCmd, 23);
            rotObj->localObjectMatrix.m11 = GameObject::readInt(evCmd, 27);
            rotObj->localObjectMatrix.mul(&Matrix::temp);
            rotObj->setIsDirtyRecursive();
            rotObj->setBBoxIsDirty();
            int newCounter = counter - delta;
            if (newCounter <= 0) return true;
            write32(evCmd, 11, newCounter);
            return false;
        }
        case EV_OBJ_SETPOS: {
            GameObject *destObj = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (destObj != nullptr) {
                short srcObjId = GameObject::readShort(evCmd, 3);
                if (srcObjId < 0) {
                    destObj->localObjectMatrix.translationX = GameObject::readInt(evCmd, 5);
                    destObj->localObjectMatrix.translationY = GameObject::readInt(evCmd, 9);
                } else {
                    GameObject *srcObj = getObjectRoot()->searchByObjId(srcObjId);
                    if (srcObj != nullptr) {
                        srcObj->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                        int srcTxAbs = GameObject::tmpObjMatrix.translationX;
                        int srcTyAbs = GameObject::tmpObjMatrix.translationY;
                        destObj->localObjectMatrix.translationX = 0;
                        destObj->localObjectMatrix.translationY = 0;
                        destObj->objectMatrixIsDirty = true;
                        destObj->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                        GameObject::tmpObjMatrix.invert(&Matrix::temp);
                        Matrix::temp.mulVector(srcTxAbs, srcTyAbs);
                        destObj->localObjectMatrix.translationX = Matrix::vectorMulRslX;
                        destObj->localObjectMatrix.translationY = Matrix::vectorMulRslY;
                    }
                }
                destObj->setIsDirtyRecursive();
                destObj->setBBoxIsDirty();
                destObj->loadObjectMatrixToTarget(&destObj->renderCalcMatrix);
            }
            return true;
        }
        case EV_OBJ_ATTACH: {
            short parentWhoId = GameObject::readShort(evCmd, 1);
            short parentToId = GameObject::readShort(evCmd, 3);
            GameObject *parentWho = GameObject::dummyParent.searchByObjId(parentWhoId);
            if (parentWho != nullptr) {
                GameObject *parentTo = getObjectRoot()->searchByObjId(parentToId);
                if (parentTo != nullptr) {
                    parentWho->setParent(parentTo);
                    parentWho->setBBoxIsDirty();
                }
            }
            return true;
        }
        case EV_OBJ_DETACH: {
            GameObject *parentWho = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (parentWho != nullptr) {
                parentWho->setBBoxIsDirty();
                parentWho->setParent(&GameObject::dummyParent);
            }
            return true;
        }
        case EV_BRANCH:
            currentEvent = (signed char)(evCmd[1] - 2);
            return true;
        case EV_NOP:
            return true;
        case EV_END:
            if (repeatable == 1) eventState = STATE_WAITING;
            else eventState = STATE_TERMINATED;
            return true;
        case EV_WAIT_ACTOR_GONE:
            return !arrayContains(lastActorsInArea, lastAreaActorCount, getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1)));
        case EV_CHECKPOINT:
            BounceGame::checkpointPosX = renderCalcMatrix.translationX;
            BounceGame::checkpointPosY = renderCalcMatrix.translationY;
            return true;
        case EV_PUSH: {
            GameObject *pushTarget = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (pushTarget && pushTarget->objType == BounceObject::TYPEID) {
                BounceObject *bounce = (BounceObject *)pushTarget;
                bounce->pushX += (float)GameObject::readShort(evCmd, 3);
                bounce->pushY += (float)GameObject::readShort(evCmd, 5);
            }
            return true;
        }
        case EV_GRAVITATE: {
            GameObject *gravityTarget = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (gravityTarget && gravityTarget->objType == BounceObject::TYPEID) {
                BounceObject *bounce = (BounceObject *)gravityTarget;
                bounce->gravityX += (float)GameObject::readShort(evCmd, 3);
                bounce->gravityY += (float)GameObject::readShort(evCmd, 5);
            }
            return true;
        }
        case EV_ACCELERATE: {
            GameObject *accelTarget = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (accelTarget && accelTarget->objType == BounceObject::TYPEID) {
                BounceObject *bounce = (BounceObject *)accelTarget;
                bounce->curXVelocity += (float)GameObject::readShort(evCmd, 3);
                bounce->curYVelocity += (float)GameObject::readShort(evCmd, 5);
            }
            return true;
        }
        case EV_OBJ_SET_FLAGS: {
            GameObject *obj = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            if (obj != nullptr) {
                int flagExistMask = GameObject::readInt(evCmd, 3);
                int flagValues = GameObject::readInt(evCmd, 7);
                if ((flagExistMask & 1) != 0) {
                    obj->flags &= ~GameObject::FLAG_Z_COORD_MASK;
                    obj->flags |= flagValues & GameObject::FLAG_Z_COORD_MASK;
                    obj->zCoord = (int8_t)((obj->flags & GameObject::FLAG_Z_COORD_MASK) - 16);
                }
                if ((flagExistMask & GameObject::FLAG_NOCOLLIDE) != 0) {
                    obj->flags &= ~GameObject::FLAG_NOCOLLIDE;
                    obj->flags |= flagValues & GameObject::FLAG_NOCOLLIDE;
                }
                if ((flagExistMask & GameObject::FLAG_NODRAW) != 0) {
                    obj->flags &= ~GameObject::FLAG_NODRAW;
                    obj->flags |= flagValues & GameObject::FLAG_NODRAW;
                    if (obj->getObjType() == SpriteObject::TYPEID) {
                        SpriteObject *sprite = (SpriteObject *)obj;
                        if (sprite->componentCount > 0 && sprite->imageIDs[0] == 358) {
                            sprite->loadObjectMatrixToTarget(&GameObject::tmpObjMatrix);
                            BounceGame::colorMachineDestroyParticle.emitIndependentBursts(
                                24,
                                sprite->bboxMinX + (60 << 16) + GameObject::tmpObjMatrix.translationX,
                                sprite->bboxMinY + (60 << 16) + GameObject::tmpObjMatrix.translationY,
                                (sprite->bboxMaxX - (60 << 16)) + GameObject::tmpObjMatrix.translationX,
                                (sprite->bboxMaxY - (60 << 16)) + GameObject::tmpObjMatrix.translationY,
                                840, 0, 0, 360, 2040, 510);
                        }
                    }
                }
                if ((flagExistMask & 256) > 0) {
                    obj->flags &= ~256;
                    obj->flags |= flagValues & 0x100;
                }
            }
            return true;
        }
        case EV_CAMERA_TARGET:
            GameObject::cameraTarget = getObjectRoot()->searchByObjId(GameObject::readShort(evCmd, 1));
            return true;
        case EV_CAMERA_SETPARAM:
            BounceGame::reqCameraSnap = evCmd[1] == 1;
            GameObject::cameraBounceFactor = GameObject::readShort(evCmd, 2);
            GameObject::cameraStabilizeSpeed = GameObject::readShort(evCmd, 4);
            return true;
        case EV_CAMERA_SETPARAM_DEFAULT:
            BounceGame::reqCameraSnap = false;
            GameObject::cameraBounceFactor = 90;
            GameObject::cameraStabilizeSpeed = 140;
            return true;
        default:
            return true;
    }
}

void EventObject::updateEvents(EventObject **events, int count) {
    currentEvents = events;
    currentEventCount = count;
    for (int eventIdx = 0; eventIdx < count; eventIdx++) {
        EventObject *event = events[eventIdx];
        if (event->triggerByLeave == 0) {
            for (int i = 0; i < event->queuedAreaActorCount; i++) {
                GameObject *queueActor = event->actorsInAreaQueue[i];
                if (!arrayContains(event->lastActorsInArea, event->lastAreaActorCount, queueActor)) {
                    triggerCandidates[i] = queueActor;
                }
            }
        } else {
            for (int i = 0; i < event->lastAreaActorCount; i++) {
                GameObject *curActor = event->lastActorsInArea[i];
                if (!arrayContains(event->actorsInAreaQueue, event->queuedAreaActorCount, curActor)) {
                    triggerCandidates[i] = curActor;
                }
            }
        }
        for (int i = 0; i < 2; i++) {
            if (triggerCandidates[i] != nullptr && (event->triggerObjId <= -1 || triggerCandidates[i]->getObjectId() == event->triggerObjId)) {
                event->changeEventState(STATE_ACTIVE);
                break;
            }
        }
        for (int i = 0; i < 2; i++) {
            event->lastActorsInArea[i] = event->actorsInAreaQueue[i];
            event->actorsInAreaQueue[i] = nullptr;
            triggerCandidates[i] = nullptr;
        }
        event->lastAreaActorCount = event->queuedAreaActorCount;
        event->queuedAreaActorCount = 0;
    }
    for (int i = 0; i < count; i++) {
        EventObject *event = events[i];
        while (event->isChildOf(BounceGame::rootLevelObj) && event->eventState == STATE_ACTIVE &&
               event->currentEvent >= 0 && event->currentEvent < event->eventCount &&
               event->executeEvent(event->events[event->currentEvent])) {
            if (event->currentEvent < -1) event->currentEvent = -1;
            event->currentEvent++;
            if (event->currentEvent >= event->eventCount) {
                if (event->repeatable == 1) {
                    event->eventState = STATE_WAITING;
                    event->resetTransformEvents();
                } else {
                    event->eventState = STATE_TERMINATED;
                }
            }
        }
    }
}

void EventObject::resetTransformEvents() {
    currentEvent = -1;
    for (int i = 0; i < eventCount; i++) {
        uint8_t *evt = events[i];
        switch (evt[0]) {
            case 6:
                evt[3] = evt[1]; evt[4] = evt[2]; break;
            case 16:
                evt[15] = evt[11]; evt[16] = evt[12]; evt[17] = evt[13]; evt[18] = evt[14]; break;
            case 17:
                evt[11] = evt[7]; evt[12] = evt[8]; evt[13] = evt[9]; evt[14] = evt[10]; break;
        }
    }
}

void EventObject::checkBounceEventTrigger(EventObject **events, int count, BounceObject *bounce) {
    int bboxW = bounce->bboxMaxX - bounce->bboxMinX;
    int bboxH = bounce->bboxMaxY - bounce->bboxMinY;
    int maxBBoxDimHalf = bboxW < bboxH ? bboxH >> 1 : bboxW >> 1;
    for (int eventIdx = 0; eventIdx < count; eventIdx++) {
        EventObject *event = events[eventIdx];
        if (event->eventState != STATE_TERMINATED) {
            // updateEvents() has already refreshed every object's render matrix; use the cached inverse.
            Matrix &evInv = event->inverseRenderCalcMatrix;
            int bounceOldX, bounceOldY, bounceX, bounceY;
            if (evInv.m00 == 65536 && evInv.m01 == 0 && evInv.m10 == 0 && evInv.m11 == 65536) {
                bounceOldX = bounce->renderCalcMatrix.translationX + evInv.translationX;
                bounceOldY = bounce->renderCalcMatrix.translationY + evInv.translationY;
                bounceX = bounce->localObjectMatrix.translationX + evInv.translationX;
                bounceY = bounce->localObjectMatrix.translationY + evInv.translationY;
            } else {
                evInv.mulVector(bounce->renderCalcMatrix.translationX, bounce->renderCalcMatrix.translationY);
                bounceOldX = Matrix::vectorMulRslX;
                bounceOldY = Matrix::vectorMulRslY;
                evInv.mulVector(bounce->localObjectMatrix.translationX, bounce->localObjectMatrix.translationY);
                bounceX = Matrix::vectorMulRslX;
                bounceY = Matrix::vectorMulRslY;
            }
            int aabbMinX = event->bboxMinX - maxBBoxDimHalf;
            int aabbMinY = event->bboxMinY - maxBBoxDimHalf;
            int aabbMaxX = event->bboxMaxX + maxBBoxDimHalf;
            int aabbMaxY = event->bboxMaxY + maxBBoxDimHalf;
            if ((GameObject::aabbCheckBoundCross(bounceOldX, bounceOldY, bounceX, bounceY, aabbMinX, aabbMinY, aabbMaxX, aabbMaxY) ||
                 GameObject::aabbContainsPoint(bounceX, bounceY, aabbMinX, aabbMinY, aabbMaxX, aabbMaxY)) &&
                event->queuedAreaActorCount < 2) {
                event->actorsInAreaQueue[event->queuedAreaActorCount] = bounce;
                event->queuedAreaActorCount++;
            }
        }
    }
}

bool EventObject::arrayContains(GameObject **array, int count, GameObject *obj) {
    for (int i = 0; i < count; i++) {
        if (array[i] == obj) return true;
    }
    return false;
}
