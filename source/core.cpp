#include "game.h"
#include "messages.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

// ---------------------------------------------------------------------------
// Arena
// ---------------------------------------------------------------------------
static const size_t ARENA_SIZE = 640 * 1024;
static uint8_t sArena[ARENA_SIZE] __attribute__((aligned(16)));
static size_t sArenaUsed = 0;

void *arenaAlloc(size_t size) {
    size = (size + 15) & ~(size_t)15;
    if (sArenaUsed + size > ARENA_SIZE) {
        // Out of arena memory; clamp to avoid corruption
        return nullptr;
    }
    void *p = sArena + sArenaUsed;
    sArenaUsed += size;
    memset(p, 0, size);
    return p;
}

void arenaReset() {
    // Every level object lives in the arena. Drop static links into arena memory before
    // that memory is reused, otherwise stale links from a previous level (for example the
    // dummy parent's detached-child list) can overwrite live objects in the next level.
    GameObject::dummyParent.parentNode = nullptr;
    GameObject::dummyParent.previousNode = nullptr;
    GameObject::dummyParent.nextNode = nullptr;
    GameObject::dummyParent.firstChildNode = nullptr;
    GameObject::cameraTarget = nullptr;
    EventObject::currentEvents = nullptr;
    EventObject::currentEventCount = 0;
    EventObject::triggerCandidates[0] = nullptr;
    EventObject::triggerCandidates[1] = nullptr;
    sArenaUsed = 0;
}

// ---------------------------------------------------------------------------
// JavaRandom
// ---------------------------------------------------------------------------
JavaRandom::JavaRandom() : seed(0) { setSeed(0); }

void JavaRandom::setSeed(int64_t s) {
    seed = ((uint64_t)s ^ 0x5DEECE66DULL) & ((1ULL << 48) - 1);
}

int JavaRandom::next(int bits) {
    seed = (seed * 0x5DEECE66DULL + 0xBULL) & ((1ULL << 48) - 1);
    return (int)((int64_t)seed >> (48 - bits));
}

int JavaRandom::nextInt() {
    return next(32);
}

JavaRandom gRand;

// ---------------------------------------------------------------------------
// Matrix
// ---------------------------------------------------------------------------
Matrix Matrix::temp;
int Matrix::vectorMulRslX = 0;
int Matrix::vectorMulRslY = 0;

__attribute__((section(".itcm.text.core"), noinline)) void Matrix::multMatrices(Matrix *a, Matrix *b, Matrix *dest) {
    bool aId = (a->m00 == 65536 && a->m01 == 0 && a->m10 == 0 && a->m11 == 65536);
    if (aId) {
        if (b->m00 == 65536 && b->m01 == 0 && b->m10 == 0 && b->m11 == 65536) {
            dest->m00 = 65536; dest->m01 = 0; dest->m10 = 0; dest->m11 = 65536;
            dest->translationX = b->translationX + a->translationX;
            dest->translationY = b->translationY + a->translationY;
            return;
        }
        dest->m00 = b->m00; dest->m01 = b->m01; dest->m10 = b->m10; dest->m11 = b->m11;
        dest->translationX = b->translationX + a->translationX;
        dest->translationY = b->translationY + a->translationY;
        return;
    }
    if (b->m00 == 65536 && b->m01 == 0 && b->m10 == 0 && b->m11 == 65536) {
        dest->m00 = a->m00; dest->m01 = a->m01; dest->m10 = a->m10; dest->m11 = a->m11;
        dest->translationX = (int)(((int64_t)a->m00 * b->translationX + (int64_t)a->m01 * b->translationY) >> 16) + a->translationX;
        dest->translationY = (int)(((int64_t)a->m10 * b->translationX + (int64_t)a->m11 * b->translationY) >> 16) + a->translationY;
        return;
    }
    int _m01 = (int)(((int64_t)a->m00 * b->m01 + (int64_t)a->m01 * b->m11) >> 16);
    int _m10 = (int)(((int64_t)a->m10 * b->m00 + (int64_t)a->m11 * b->m10) >> 16);
    int _m00 = (int)(((int64_t)a->m00 * b->m00 + (int64_t)a->m01 * b->m10) >> 16);
    int _m11 = (int)(((int64_t)a->m10 * b->m01 + (int64_t)a->m11 * b->m11) >> 16);
    int _tx = (int)((((int64_t)a->m00 * b->translationX + (int64_t)a->m01 * b->translationY) >> 16) + (int64_t)a->translationX);
    int _ty = (int)((((int64_t)a->m10 * b->translationX + (int64_t)a->m11 * b->translationY) >> 16) + (int64_t)a->translationY);
    dest->m00 = _m00; dest->m01 = _m01; dest->translationX = _tx;
    dest->m10 = _m10; dest->m11 = _m11; dest->translationY = _ty;
}

void Matrix::setFromMatrix(Matrix *src) {
    m00 = src->m00; m01 = src->m01; translationX = src->translationX;
    m10 = src->m10; m11 = src->m11; translationY = src->translationY;
}

static int32_t sRotCosTab[257];
static int32_t sRotSinTab[257];
static bool sRotTabReady = false;
static void initRotTables() {
    if (sRotTabReady) return;
    sRotTabReady = true;
    for (int i = 0; i <= 256; i++) {
        double a = (double)i * (6.28318530717958647692 / 256.0);
        sRotCosTab[i] = (int32_t)lround(cos(a) * 65536.0);
        sRotSinTab[i] = (int32_t)lround(sin(a) * 65536.0);
    }
}

__attribute__((section(".itcm.text.core"), noinline)) void Matrix::setRotation(float f) {
    // Fast fixed-point sine/cosine lookup with linear interpolation (libm double sin/cos
    // is extremely expensive on the ARM9, and Bounce calls this many times per frame).
    initRotTables();
    float ft = f * (256.0f / 6.28318530717958647692f);
    int i0 = (int)ft;
    float fr = ft - (float)i0;
    i0 &= 255;
    int i1 = (i0 + 1) & 255;
    int c = sRotCosTab[i0] + (int)((float)(sRotCosTab[i1] - sRotCosTab[i0]) * fr);
    int s = sRotSinTab[i0] + (int)((float)(sRotSinTab[i1] - sRotSinTab[i0]) * fr);
    m00 = c; m01 = -s; m10 = s; m11 = c;
}

void Matrix::setScale(int sx, int sy) { m00 = sx; m11 = sy; }
float Matrix::getScaleX() { return m00 / 65536.0f; }
float Matrix::getScaleY() { return m11 / 65536.0f; }

__attribute__((section(".itcm.text.core"), noinline)) void Matrix::mulVector(int x, int y) {
    if (m00 == 65536 && m01 == 0 && m10 == 0 && m11 == 65536) {
        vectorMulRslX = x + translationX;
        vectorMulRslY = y + translationY;
        return;
    }
    vectorMulRslX = (int)(((int64_t)m00 * x + (int64_t)m01 * y) >> 16) + translationX;
    vectorMulRslY = (int)(((int64_t)m10 * x + (int64_t)m11 * y) >> 16) + translationY;
}

__attribute__((section(".itcm.text.core"), noinline)) void Matrix::mulDirection(int x, int y) {
    vectorMulRslX = (int)(((int64_t)m00 * x + (int64_t)m01 * y) >> 16);
    vectorMulRslY = (int)(((int64_t)m10 * x + (int64_t)m11 * y) >> 16);
}

__attribute__((noinline)) void Matrix::mul(Matrix *other) {
    int _m01 = (int)(((int64_t)m00 * other->m01 + (int64_t)m01 * other->m11) >> 16);
    int _m10 = (int)(((int64_t)m10 * other->m00 + (int64_t)m11 * other->m10) >> 16);
    int _m00 = (int)(((int64_t)m00 * other->m00 + (int64_t)m01 * other->m10) >> 16);
    int _m11 = (int)(((int64_t)m10 * other->m01 + (int64_t)m11 * other->m11) >> 16);
    int _tx = (int)((((int64_t)m00 * other->translationX + (int64_t)m01 * other->translationY) >> 16) + (int64_t)translationX);
    int _ty = (int)((((int64_t)m10 * other->translationX + (int64_t)m11 * other->translationY) >> 16) + (int64_t)translationY);
    m01 = _m01; m10 = _m10; m00 = _m00; m11 = _m11;
    translationX = _tx; translationY = _ty;
}

__attribute__((section(".itcm.text.core"), noinline)) void Matrix::invert(Matrix *dest) {
    if (m00 == 65536 && m01 == 0 && m10 == 0 && m11 == 65536) {
        dest->m00 = 65536; dest->m01 = 0; dest->m10 = 0; dest->m11 = 65536;
        dest->translationX = -translationX;
        dest->translationY = -translationY;
        return;
    }
    int64_t j = (((int64_t)m00 * m11) - ((int64_t)m01 * m10)) >> 16;
    if (j != 0) {
        dest->m00 = (int)((((int64_t)m11) << 16) / j);
        dest->m01 = (int)((((int64_t)m10) << 16) / j);
        dest->m10 = (int)((((int64_t)m01) << 16) / j);
        dest->m11 = (int)((((int64_t)m00) << 16) / j);
        dest->translationX = -((int)((((int64_t)translationX) * dest->m00 + ((int64_t)translationY) * dest->m01) >> 16));
        dest->translationY = -((int)((((int64_t)translationX) * dest->m10 + ((int64_t)translationY) * dest->m11) >> 16));
    } else {
        // Non-invertible: identity fallback (original throws)
        dest->m00 = 65536; dest->m01 = 0; dest->translationX = 0;
        dest->m10 = 0; dest->m11 = 65536; dest->translationY = 0;
    }
}

// ---------------------------------------------------------------------------
// StringManager
// ---------------------------------------------------------------------------
static std::string replaceAll(std::string s, const std::string& find, const std::string& repl) {
    size_t pos = s.find(find);
    while (pos != std::string::npos) {
        s.replace(pos, find.size(), repl);
        pos = s.find(find, pos + repl.size());
    }
    return s;
}

std::string StringManager::getMessage(int msgId) {
    if (msgId < 0 || msgId >= 91) return "";
    return MESSAGES[msgId] ? MESSAGES[msgId] : "";
}

std::string StringManager::getMessage(int msgId, int iparam) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d", iparam);
    return getMessage(msgId, std::string(buf));
}

std::string StringManager::getMessage(int msgId, const std::string& var) {
    std::string msg = getMessage(msgId);
    return replaceAll(msg, "%U", var);
}

std::string StringManager::getMessage(int msgId, const std::vector<std::string>& vars) {
    std::string msg = getMessage(msgId);
    if (vars.size() == 1) {
        msg = replaceAll(msg, "%U", vars[0]);
    } else {
        for (size_t i = 0; i < vars.size(); i++) {
            msg = replaceAll(msg, "%" + std::to_string(i) + "U", vars[i]);
        }
    }
    return msg;
}

int StringManager::scriptMessageToMsgId(int scriptIdx) {
    if (scriptIdx < 0 || scriptIdx >= 92) return -1;
    int raw = SCRIPT_MSG_RAW[scriptIdx];
    if (raw < 0 || raw >= 92) return -1;
    int id = RAW_MSG_TO_ID[raw];
    if (id < 0) id = 12; // UI_MORE_GAMES maps to EMPTY in our table
    return id;
}
