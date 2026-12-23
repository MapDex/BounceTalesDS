#include <nds.h>
#include <filesystem.h>
#include <fat.h>
#include <maxmod9.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const uint16_t PAD_UP = KEY_UP;
static const uint16_t PAD_DOWN = KEY_DOWN;
static const uint16_t PAD_LEFT = KEY_LEFT;
static const uint16_t PAD_RIGHT = KEY_RIGHT;
#undef KC_UP
#undef KC_DOWN
#undef KC_LEFT
#undef KC_RIGHT
#include "game.h"

void platStopMusic();

extern uint32_t gSysTimeMs;

// ---------------------------------------------------------------------------
// Screen setup (dual bitmap 16-bit)
// ---------------------------------------------------------------------------
static int sBgMain = -1;
static int sBgSub = -1;
static uint16_t *sTopFb = nullptr;
static uint16_t *sBottomFb = nullptr;

static void initVideo() {
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG_0x06000000);
    vramSetBankB(VRAM_B_LCD);
    vramSetBankC(VRAM_C_SUB_BG_0x06200000);
    vramSetBankD(VRAM_D_LCD);
    vramSetBankE(VRAM_E_LCD);
    vramSetBankF(VRAM_F_LCD);
    vramSetBankG(VRAM_G_LCD);
    vramSetBankH(VRAM_H_LCD);
    vramSetBankI(VRAM_I_LCD);
    sBgMain = bgInitHidden(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    sBgSub = bgInitHiddenSub(2, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    sTopFb = (uint16_t *)bgGetGfxPtr(sBgMain);
    sBottomFb = (uint16_t *)bgGetGfxPtr(sBgSub);
    // Uniformly scale a 240x360 logical canvas by 16/15 (both axes) to fill 256x384 across
    // both DS screens with no gaps and no aspect distortion. Each screen shows 180 source rows.
    // Source step per destination pixel = 15/16 = 0.9375 (8.8 fixed point: 240).
    bgSet(sBgMain, 0, 240, 240, 8 << 8, 0, 0, 0);
    bgSet(sBgSub, 0, 240, 240, 8 << 8, 0, 0, 0);
    bgUpdate();
    // Fill both screens with opaque black (bit 15 set for 16-bit bitmap BG).
    for (int i = 0; i < 256 * 192; i++) {
        sTopFb[i] = 0x8000;
        sBottomFb[i] = 0x8000;
    }
    bgShow(sBgMain);
    bgShow(sBgSub);
    bgUpdate();
}

void updateDsScreen() {
    // Finish the previous frame's copy, then start copying the frame just rendered (rows 0..179
    // to the top screen and rows 180..359 to the bottom screen) asynchronously while the CPU
    // renders the next frame into the other RAM framebuffer.
    while (dmaBusy(0) || dmaBusy(1)) { }
    const uint16_t *src = gFramebuffer;
    // Flush dirty write-back cache lines so DMA sees the complete rendered frame.
    DC_FlushAll();
    dmaCopyWordsAsynch(0, src, sTopFb, 180 * FB_STRIDE * 2);
    dmaCopyWordsAsynch(1, src + 180 * FB_STRIDE, sBottomFb, 180 * FB_STRIDE * 2);
    gfxSwapFramebuffer();
}

// ---------------------------------------------------------------------------
// Audio streaming via Maxmod (pre-rendered WAV files in NitroFS)
// ---------------------------------------------------------------------------
#define AUDIO_RING_SIZE 16384
#define AUDIO_RING_MASK (AUDIO_RING_SIZE - 1)
static uint8_t sRing[AUDIO_RING_SIZE];
static volatile uint32_t sRingHead = 0, sRingTail = 0;
static FILE *sWavFile = nullptr;
static uint32_t sDataOffset = 0, sDataLen = 0;
static uint32_t sFilePos = 0;
static volatile uint32_t sConsumedBytes = 0;
static bool sLoop = true;
static bool sEofReached = false;
static bool sStreamActive = false;
static bool sAudioReady = false;
static mm_stream sStream;

static int resIdToTrackIndex(int resId) {
    switch (resId) {
        case 28: return 0; // title
        case 29: return 1; // act1
        case 30: return 2; // act2
        case 31: return 3; // act3
        case 32: return 4; // boss
        case 33: return 5; // lose
        case 34: return 6; // win
        case 35: return 7; // bonus
        default: return -1;
    }
}
static const char *sTrackFiles[8] = {
    "title.wav", "act1.wav", "act2.wav", "act3.wav", "boss.wav", "lose.wav", "win.wav", "bonus.wav"
};

static mm_word audioStreamCallback(mm_word length, mm_addr dest, mm_stream_formats format) {
    (void)format;
    uint32_t bytes = (uint32_t)length * 2; // 16-bit mono
    uint8_t *out = (uint8_t *)dest;
    uint32_t avail = sRingHead - sRingTail;
    uint32_t toCopy = bytes < avail ? bytes : avail;
    uint32_t tail = sRingTail;
    uint32_t idx = tail & AUDIO_RING_MASK;
    uint32_t first = AUDIO_RING_SIZE - idx;
    if (first > toCopy) first = toCopy;
    if (first > 0) memcpy(out, sRing + idx, first);
    if (toCopy > first) memcpy(out + first, sRing, toCopy - first);
    if (toCopy < bytes) memset(out + toCopy, 0, bytes - toCopy);
    sRingTail = tail + toCopy;
    sConsumedBytes += toCopy;
    return length;
}

static void audioRingRefill() {
    while (!sEofReached) {
        uint32_t used = sRingHead - sRingTail;
        uint32_t freeBytes = AUDIO_RING_SIZE - used;
        if (freeBytes < 512) break;
        uint32_t chunk = freeBytes;
        if (chunk > 4096) chunk = 4096;
        uint8_t tmp[4096];
        size_t want = chunk;
        if (sFilePos >= sDataLen) {
            if (sLoop) {
                if (!sWavFile) { sEofReached = true; break; }
                fseek(sWavFile, (long)sDataOffset, SEEK_SET);
                sFilePos = 0;
            } else {
                sEofReached = true;
                break;
            }
        }
        if (sFilePos + want > sDataLen) want = sDataLen - sFilePos;
        size_t got = 0;
        if (sWavFile) got = fread(tmp, 1, want, sWavFile);
        // For short reads, pad with silence to avoid stalling
        if (got < want) {
            memset(tmp + got, 0, want - got);
            sFilePos = sDataLen;
        } else {
            sFilePos += (uint32_t)got;
        }
        uint32_t head = sRingHead;
        uint32_t idx = head & AUDIO_RING_MASK;
        uint32_t first = AUDIO_RING_SIZE - idx;
        if (first > want) first = (uint32_t)want;
        memcpy(sRing + idx, tmp, first);
        if (want > first) memcpy(sRing, tmp + first, (uint32_t)want - first);
        sRingHead = head + (uint32_t)want;
    }
}

static bool openWavFile(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t hdr[12];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) {
        fclose(f); return false;
    }
    sDataOffset = 0; sDataLen = 0;
    uint16_t channels = 1, bits = 16;
    uint32_t rate = 11025;
    for (;;) {
        uint8_t ch[8];
        if (fread(ch, 1, 8, f) != 8) break;
        uint32_t sz = (uint32_t)ch[4] | ((uint32_t)ch[5] << 8) | ((uint32_t)ch[6] << 16) | ((uint32_t)ch[7] << 24);
        if (memcmp(ch, "fmt ", 4) == 0) {
            uint8_t fmt[16];
            if (fread(fmt, 1, 16, f) != 16) break;
            channels = (uint16_t)(fmt[2] | (fmt[3] << 8));
            rate = (uint32_t)fmt[4] | ((uint32_t)fmt[5] << 8) | ((uint32_t)fmt[6] << 16) | ((uint32_t)fmt[7] << 24);
            bits = (uint16_t)(fmt[14] | (fmt[15] << 8));
            if (sz > 16) fseek(f, (long)(sz - 16), SEEK_CUR);
        } else if (memcmp(ch, "data", 4) == 0) {
            sDataOffset = (uint32_t)ftell(f);
            sDataLen = sz;
            break;
        } else {
            fseek(f, (long)sz + (long)(sz & 1), SEEK_CUR);
        }
    }
    if (sDataLen == 0) { fclose(f); return false; }
    sWavFile = f;
    (void)channels; (void)bits; (void)rate;
    fseek(f, (long)sDataOffset, SEEK_SET);
    return true;
}

static void audioInit() {
    mm_ds_system sys;
    sys.mod_count = 0;
    sys.samp_count = 0;
    sys.mem_bank = 0;
    sys.fifo_channel = FIFO_MAXMOD;
    if (!mmInit(&sys)) { sAudioReady = false; return; }
    sAudioReady = true;
}

void platPlayMusic(int resId, int loopCount) {
    if (!sAudioReady) return;
    int idx = resIdToTrackIndex(resId);
    if (idx < 0) return;
    platStopMusic();
    char path[64];
    snprintf(path, sizeof(path), "nitro:/audio/%s", sTrackFiles[idx]);
    if (!openWavFile(path)) {
        sAudioReady = false; // avoid repeated fopen failures
        return;
    }
    sLoop = (loopCount == -1);
    sRingTail = 0;
    sRingHead = 0;
    sFilePos = 0;
    sConsumedBytes = 0;
    sEofReached = false;
    audioRingRefill();
    memset(&sStream, 0, sizeof(sStream));
    sStream.sampling_rate = 11025;
    sStream.buffer_length = 2048;
    sStream.callback = audioStreamCallback;
    sStream.format = MM_STREAM_16BIT_MONO;
    sStream.timer = MM_TIMER0;
    sStream.manual = false;
    mmStreamOpen(&sStream);
    sStreamActive = true;
}

void platStopMusic() {
    if (!sAudioReady) return;
    if (sStreamActive) {
        mmStreamClose();
        sStreamActive = false;
    }
    if (sWavFile) {
        fclose(sWavFile);
        sWavFile = nullptr;
    }
    sRingTail = 0;
    sRingHead = 0;
    sEofReached = true;
}

static void audioUpdate() {
    if (!sStreamActive) return;
    audioRingRefill();
    if (!sLoop && sConsumedBytes >= sDataLen + 4096) {
        platStopMusic();
    }
}

// ---------------------------------------------------------------------------
// Save data
// ---------------------------------------------------------------------------
static char sSavePath[256] = "fat:/bouncetales.sav";
static bool sSavePathValid = false;
static uint8_t sRamSave[256];
static int sRamSaveLen = 0;

bool platLoadSave(uint8_t *out, int maxLen, int *outLen) {
    if (sSavePathValid) {
        FILE *f = fopen(sSavePath, "rb");
        if (f) {
            int n = (int)fread(out, 1, (size_t)maxLen, f);
            fclose(f);
            if (n > 0) { *outLen = n; return true; }
        }
    }
    if (sRamSaveLen > 0 && sRamSaveLen <= maxLen) {
        memcpy(out, sRamSave, sRamSaveLen);
        *outLen = sRamSaveLen;
        return true;
    }
    return false;
}

bool platStoreSave(const uint8_t *data, int len) {
    if (len > (int)sizeof(sRamSave)) len = sizeof(sRamSave);
    memcpy(sRamSave, data, len);
    sRamSaveLen = len;
    if (sSavePathValid) {
        FILE *f = fopen(sSavePath, "wb");
        if (f) {
            fwrite(data, 1, (size_t)len, f);
            fclose(f);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static uint32_t sPrevKeyMask = 0;
static uint32_t readMappedKeyMask() {
    scanKeys();
    uint16_t held = keysHeld();
    uint32_t mask = 0;
    if (held & PAD_LEFT) mask |= 1u << KC_LEFT;
    if (held & PAD_RIGHT) mask |= 1u << KC_RIGHT;
    if (held & PAD_UP) mask |= 1u << KC_UP;
    if (held & PAD_DOWN) mask |= 1u << KC_DOWN;
    if (held & KEY_A) mask |= 1u << KEY_SOFTKEY_MIDDLE;
    if (held & KEY_Y) mask |= 1u << KEY_NUM5;
    if (held & KEY_B) mask |= 1u << KEY_SOFTKEY_RIGHT;
    if (held & KEY_START) mask |= 1u << KEY_SOFTKEY_RIGHT;
    if (held & KEY_X) mask |= 1u << KEY_STAR;
    if (held & KEY_L) mask |= 1u << KEY_SOFTKEY_LEFT;
    if (held & KEY_SELECT) mask |= 1u << KEY_SOFTKEY_LEFT;
    static bool sPrevTouchDown = false;
    static uint32_t sLastTouchReleaseMs = 0;
    bool touchDown = (held & KEY_TOUCH) != 0;
    if (touchDown) {
        touchPosition tp;
        touchRead(&tp);
        // Transparent touch zones: entire bottom screen split into left/right halves.
        if (tp.px < 128) mask |= 1u << KC_LEFT;
        else mask |= 1u << KC_RIGHT;
        if (!sPrevTouchDown && sLastTouchReleaseMs != 0 &&
            (uint32_t)(gSysTimeMs - sLastTouchReleaseMs) <= 300u) {
            // Double tap on the touchscreen: trigger a jump (softkey middle / A).
            mask |= 1u << KEY_SOFTKEY_MIDDLE;
        }
    } else if (sPrevTouchDown) {
        sLastTouchReleaseMs = gSysTimeMs;
    }
    sPrevTouchDown = touchDown;
    return mask;
}

static void processInputEvents() {
    uint32_t cur = readMappedKeyMask();
    uint32_t pressed = cur & ~sPrevKeyMask;
    uint32_t released = sPrevKeyMask & ~cur;
    while (released) {
        int code = __builtin_ctz(released);
        released &= released - 1;
        GameRuntime::onKeyEvent(code, GameRuntime::KEYEVENT_FLAG_RELEASE);
    }
    while (pressed) {
        int code = __builtin_ctz(pressed);
        pressed &= pressed - 1;
        GameRuntime::onKeyEvent(code, GameRuntime::KEYEVENT_FLAG_PRESS);
    }
    sPrevKeyMask = cur;
}

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
int main(int argc, char *argv[]) {
    defaultExceptionHandler();
    initVideo();
    if (argc > 0 && argv[0] != nullptr && strlen(argv[0]) > 4) {
        strncpy(sSavePath, argv[0], sizeof(sSavePath) - 1);
        sSavePath[sizeof(sSavePath) - 1] = 0;
        size_t l = strlen(sSavePath);
        if (l > 4) {
            sSavePath[l - 3] = 's';
            sSavePath[l - 2] = 'a';
            sSavePath[l - 1] = 'v';
        }
    }
    bool fsOk = nitroFSInit(NULL);
    if (!fsOk) {
        // Still try FAT fallback and run with embedded-like data if possible
        if (!fatInitDefault()) { }
    } else {
        sSavePathValid = true;
    }
    if (!gfxLoadImages("nitro:/images.bin")) {
        // Halt with a visual error if assets are missing
        for (int i = 896; i < 596; i++) {}
        while (1) swiWaitForVBlank();
    }
    gfxInitFramebuffer();
    gfxInitColorLut();
    GameRuntime::setupResources();
    audioInit();
    BounceGame::initStatics();
    GameRuntime::init();

    // Free-running ARM9 timer 1 (33.513982 MHz / 1024 = ~32728.5 ticks/s) for the
    // real-time clock. The game clock is no longer tied to rendered frames.
    TIMER1_DATA = 0;
    TIMER1_CR = TIMER_ENABLE | ClockDivider_1024;
    uint16_t prevRealTick = (uint16_t)TIMER1_DATA;
    uint64_t realTicksTotal = 0;
    uint32_t lastPaintMs = 0;

    while (!GameRuntime::reqClose) {
        swiWaitForVBlank();
        updateDsScreen();
        uint16_t nowTick = (uint16_t)TIMER1_DATA;

        // Advance the real-time clock from elapsed hardware timer ticks.
        uint32_t dtTicks = (uint16_t)(nowTick - prevRealTick);
        prevRealTick = nowTick;
        realTicksTotal += dtTicks;
        gSysTimeMs = (uint32_t)((realTicksTotal * 1000ULL) / 32728ULL);
        int paintDelta = (int)(gSysTimeMs - lastPaintMs);
        if (paintDelta < 1) paintDelta = 1;
        if (paintDelta > 100) paintDelta = 100;
        lastPaintMs = gSysTimeMs;
        GameRuntime::frameDeltaMs = paintDelta;

        processInputEvents();
        audioUpdate();

        if (GameRuntime::isGameLoading()) {
            GameRuntime::updateGameLoad();
        }
        GameRuntime::callGamePaint(1);
        GameRuntime::gameUpdate();
    }
    platStopMusic();
    gfxFreeImages();
    return 0;
}
