#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <new>
#include "gfx.h"

// ---------------------------------------------------------------------------
// Arena allocator (level lifetime)
// ---------------------------------------------------------------------------
void *arenaAlloc(size_t size);
void arenaReset();
template <typename T, typename... Args>
T *arenaNew(Args... args) {
    void *p = arenaAlloc(sizeof(T));
    return new (p) T(args...);
}

// ---------------------------------------------------------------------------
// Java-compatible RNG
// ---------------------------------------------------------------------------
class JavaRandom {
public:
    uint64_t seed;
    JavaRandom();
    void setSeed(int64_t s);
    int next(int bits);
    int nextInt();
};

// ---------------------------------------------------------------------------
// Game runtime constants / message IDs
// ---------------------------------------------------------------------------
extern JavaRandom gRand;

// Message IDs (same numeric order as named decompilation, mapped to 2.0.25 strings)
enum MsgID {
    MSG_UI_SELECT = 0, MSG_UI_LEAVE = 1, MSG_UI_BACK = 2, MSG_UI_OK = 3,
    MSG_UI_YES = 4, MSG_UI_NO = 5, MSG_UI_QUIT = 6, MSG_UI_NEW_GAME = 7,
    MSG_DIALOG_NEW_GAME = 8, MSG_UI_HIGH_SCORES = 9, MSG_UI_GUIDE = 10,
    MSG_UI_CONTINUE = 11, MSG_EMPTY = 12, MSG_GUIDE_TEXT_1 = 13,
    MSG_GUIDE_TEXT_2 = 14, MSG_GUIDE_TEXT_3 = 15, MSG_GUIDE_TEXT_4 = 16,
    MSG_GUIDE_TEXT_5 = 17, MSG_DIALOG_PAUSE_MENU = 18, MSG_DIALOG_QUIT_GAME = 19,
    MSG_UI_RESTART_LEVEL = 20, MSG_DIALOG_RESTART_LEVEL = 21,
    MSG_UI_CONTINUE_LEVEL = 22, MSG_UI_RETURN_LEVEL_SELECT = 23,
    MSG_DIALOG_RETURN_LEVEL_SELECT = 24, MSG_GAME_PROGRESS_WILL_BE_LOST = 25,
    MSG_LEVEL_PROGRESS_WILL_BE_LOST = 26, MSG_UI_CHAPTERNO_STD = 27,
    MSG_UI_CHAPTERNO_BONUS = 28, MSG_NEED_COLLECT_COUNT = 29,
    MSG_BONUS_CHAPTER_UNLOCKED = 30, MSG_LEVEL_MISTY_MORNING = 31,
    MSG_LEVEL_UNFRIENDLY_FRIENDS = 32, MSG_LEVEL_SEEKING_ANSWERS = 33,
    MSG_LEVEL_SECRET_STALKWAY = 34, MSG_LEVEL_BUMPY_CRACKS = 35,
    MSG_LEVEL_INTO_THE_MINES = 36, MSG_LEVEL_A_GLOOMY_PATH = 37,
    MSG_LEVEL_RUMBLING_SOUNDS = 38, MSG_LEVEL_TUNNEL_OF_TREASURES = 39,
    MSG_LEVEL_TRAPPED_IN_MACHINE = 40, MSG_LEVEL_WICKED_CIRCUS = 41,
    MSG_LEVEL_HUNTING_COLOURS = 42, MSG_LEVEL_ALMOST_THERE = 43,
    MSG_LEVEL_FANTASTIC_FAIR = 44, MSG_LEVEL_FINAL_RIDE = 45,
    MSG_CHAPTER_COMPLETE = 46, MSG_DIALOG_GAME_BEATEN = 47,
    MSG_DIALOG_GAME_COMPLETED = 48, MSG_ALL_LEVELS_BEATEN = 49,
    MSG_ALL_LEVELS_COMPLETED = 50, MSG_TIMER_CHALLENGE = 51,
    MSG_COLLECTION_CHALLENGE = 52, MSG_NO_MEDALS_WON = 53,
    MSG_BONUS_CHAPTER_UNLOCKED_DESC = 54, MSG_NEW_FORME_UNLOCKED = 55,
    MSG_NEW_HIGH_SCORE = 56, MSG_SCORE = 57,
    MSG_SCENARIO_L01E01M01 = 58, MSG_SCENARIO_L01E01M02 = 59,
    MSG_SCENARIO_L01E01M03 = 60, MSG_SCENARIO_L01E02M01 = 61,
    MSG_SCENARIO_L01E03M01 = 62, MSG_SCENARIO_L01E03M02 = 63,
    MSG_SCENARIO_L01E03M03 = 64, MSG_SCENARIO_L01E04M01 = 65,
    MSG_SCENARIO_L01E04M02 = 66, MSG_SCENARIO_L01E04M03 = 67,
    MSG_SCENARIO_L02E01M01 = 68, MSG_SCENARIO_L02E01M02 = 69,
    MSG_SCENARIO_L04E01M01 = 70, MSG_SCENARIO_L04E01M02 = 71,
    MSG_SCENARIO_L04E02M01 = 72, MSG_SCENARIO_L04E03M01 = 73,
    MSG_SCENARIO_L04E03M02 = 74, MSG_SCENARIO_L04E03M03 = 75,
    MSG_SCENARIO_L04E03M04 = 76, MSG_SCENARIO_L05_UNUSED = 77,
    MSG_SCENARIO_L08E01M01 = 78, MSG_SCENARIO_L08E01M02 = 79,
    MSG_SCENARIO_L08E01M03 = 80, MSG_SCENARIO_L08E02M01 = 81,
    MSG_SCENARIO_L11_UNUSED = 82, MSG_SCENARIO_L12E01M01 = 83,
    MSG_SCENARIO_L12E01M02 = 84, MSG_SCENARIO_L12E02M01 = 85,
    MSG_SCENARIO_L12E02M02 = 86, MSG_SCENARIO_L12E02M03 = 87,
    MSG_MM_SS = 88, MSG_GAME_TITLE = 89, MSG_IS_RTL_RESERVED = 90
};

// Key codes
enum KeyCode {
    KC_UP = 1, KC_DOWN = 2, KC_LEFT = 3, KC_RIGHT = 4,
    KEY_SOFTKEY_RIGHT = 5, KEY_SOFTKEY_LEFT = 6, KEY_SOFTKEY_MIDDLE = 7,
    KEY_NUM0 = 10, KEY_NUM1 = 11, KEY_NUM2 = 12, KEY_NUM3 = 13, KEY_NUM4 = 14,
    KEY_NUM5 = 15, KEY_NUM6 = 16, KEY_NUM7 = 17, KEY_NUM8 = 18, KEY_NUM9 = 19,
    KEY_STAR = 20, KEY_POUND = 21
};

// Game scenes
enum GameScene {
    SCENE_ENTRYPOINT = 0, SCENE_LOAD_SAVE_DATA = 1, SCENE_INIT = 2,
    SCENE_EXIT_LEVEL = 5, SCENE_LOAD_LEVEL = 6, SCENE_ENTER_LEVEL = 7,
    SCENE_UNPAUSE_LEVEL = 8, SCENE_QUIT_GAME = 9, SCENE_MENU_HIGH_SCORES = 10,
    SCENE_START_NEW_GAME = 11, SCENE_MENU_TITLE = 17, SCENE_MENU_LEVEL_SELECT = 18,
    SCENE_MENU_SOFTLOCK = 19, SCENE_MENU_NEW_GAME = 20, SCENE_MENU_GUIDE = 22,
    SCENE_CONFIRM_QUIT_GAME = 24, SCENE_MENU_PAUSE = 25,
    SCENE_CONFIRM_RESTART_LEVEL = 28, SCENE_CONFIRM_RETURN_LEVEL_SELECT = 29,
    SCENE_CONFIRM_EXIT_LEVEL = 30, SCENE_INFO_CHAPTER_COMPLETE = 31,
    SCENE_INFO_GAME_BEATEN = 32, SCENE_INFO_GAME_COMPLETED = 33,
    SCENE_INFO_FIELD_MESSAGE = 34, SCENE_CLOSE_FIELD_MESSAGE = 35,
    SCENE_CALL_TITLE_MENU = 36, SCENE_RESTART_LEVEL = 37, SCENE_OPEN_MORE_GAMES_URL = 38
};

// Resource IDs
enum ResID {
    RES_GFX_OBJFRIEND = 0, RES_GFX_BALLPARTS = 1, RES_GFX_BALLHIGHLIGHT = 2,
    RES_GFX_OBJSTONEWALL = 3, RES_GFX_OBJCANNON = 4, RES_GFX_OBJLEVER = 5,
    RES_GFX_OBJDOOR = 6, RES_GFX_SPLASHLOGO = 7, RES_GFX_LEVELACT03 = 8,
    RES_GFX_UIARROWS = 9, RES_GFX_UIMAINMENU = 10, RES_GFX_LEVELACT02 = 11,
    RES_GFX_LEVELACT01 = 12, RES_GFX_UILEVELSELECT = 13, RES_GFX_UILEVELSTATS = 14,
    RES_GFX_UINUMBERFONT = 15, RES_GFX_OBJHYPNOTOID = 16, RES_GFX_OBJCOLORMACHINE = 17,
    RES_GFX_OBJCOLORMACHINEBROKEN = 18, RES_GFX_ENEMY02MOLE = 19,
    RES_GFX_ENEMY00CANDLE = 20, RES_GFX_PARTICLECOMMON = 21, RES_GFX_OBJEGG = 22,
    RES_GFX_BALLBUMPYCRACKS = 23, RES_GFX_OBJSIGNBOARD = 24, RES_GFX_OBJSPIKE = 25,
    RES_GFX_UIPAUSEMENU = 26, RES_GFX_PARTICLESPLASH = 27,
    RES_AUDIO_BGM_TITLE = 28, RES_AUDIO_BGM_LEVEL_ACT01 = 29,
    RES_AUDIO_BGM_LEVEL_ACT02 = 30, RES_AUDIO_BGM_LEVEL_ACT03 = 31,
    RES_AUDIO_BGM_LEVEL_BOSS = 32, RES_AUDIO_ME_LOSE = 33, RES_AUDIO_ME_WIN = 34,
    RES_AUDIO_BGM_LEVEL_BONUS = 35,
    RES_LAYOUT_INFOLAYOUT = 36, RES_LAYOUT_MENULAYOUTA = 37, RES_LAYOUT_MENULAYOUTB = 38,
    RES_LEVEL_CAMPAIGN01 = 39, RES_LEVEL_CAMPAIGN02 = 40, RES_LEVEL_CAMPAIGN03 = 41,
    RES_LEVEL_CAMPAIGN04 = 42, RES_LEVEL_CAMPAIGN05 = 43, RES_LEVEL_CAMPAIGN06 = 44,
    RES_LEVEL_CAMPAIGN07 = 45, RES_LEVEL_CAMPAIGN08 = 46, RES_LEVEL_CAMPAIGN09 = 47,
    RES_LEVEL_CAMPAIGN10 = 48, RES_LEVEL_CAMPAIGN11 = 49, RES_LEVEL_CAMPAIGN12 = 50,
    RES_LEVEL_EXTRA01 = 51, RES_LEVEL_EXTRA02 = 52, RES_LEVEL_EXTRA03 = 53,
    RES_LEVEL_OBJ01_CANNON = 54
};

enum LevelID {
    LEVEL_MISTY_MORNING = 0, LEVEL_UNFRIENDLY_FRIENDS = 1, LEVEL_SEEKING_ANSWERS = 2,
    LEVEL_BUMPY_CRACKS = 3, LEVEL_SECRET_STALKWAY = 4, LEVEL_INTO_THE_MINES = 5,
    LEVEL_A_GLOOMY_PATH = 6, LEVEL_RUMBLING_SOUNDS = 7, LEVEL_TRAPPED_IN_MACHINE = 8,
    LEVEL_TUNNEL_OF_TREASURES = 9, LEVEL_WICKED_CIRCUS = 10, LEVEL_HUNTING_COLOURS = 11,
    LEVEL_ALMOST_THERE = 12, LEVEL_FINAL_RIDE = 13, LEVEL_FANTASTIC_FAIR = 14,
    LEVEL_IDX_MAX = 15, GAME_CLEAR_LEVEL = 13
};

// ---------------------------------------------------------------------------
// Matrix / LP32
// ---------------------------------------------------------------------------
class Matrix {
public:
    static Matrix temp;
    static int vectorMulRslX, vectorMulRslY;
    int m00 = 65536, m01 = 0, translationX = 0;
    int m10 = 0, m11 = 65536, translationY = 0;

    static void multMatrices(Matrix *a, Matrix *b, Matrix *dest);
    void setFromMatrix(Matrix *src);
    void setRotation(float f);
    void setScale(int sx, int sy);
    float getScaleX();
    float getScaleY();
    void mulVector(int x, int y);
    void mulDirection(int x, int y);
    void mul(Matrix *other);
    void invert(Matrix *dest);
};

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------
class GameObject;
class Graphics;
class UILayout;
class BounceGame;
class GameRuntime;

// ---------------------------------------------------------------------------
// StringManager
// ---------------------------------------------------------------------------
class StringManager {
public:
    static std::string getMessage(int msgId);
    static std::string getMessage(int msgId, int iparam);
    static std::string getMessage(int msgId, const std::vector<std::string>& vars);
    static std::string getMessage(int msgId, const std::string& var);
    static int scriptMessageToMsgId(int scriptIdx);
};

// ---------------------------------------------------------------------------
// TextLabel
// ---------------------------------------------------------------------------
struct PreparedLines {
    int lineCount = 0;
    int indentedLines = 0; // f10h equivalent
    int maxContent = 0;
    int blockWidth = 0;
    int blockHeight = 0;
    std::vector<std::string> lines;
};

class TextLabel {
public:
    static const int f0a = SCREEN_W >> 5; // 7
    std::string rawText;
    bool centeredLines = false; // f2a
    PreparedLines prep;
    int textBlockWidth = 0;
    int textBlockHeight = 0;
    int iconImageId = -1;
    int flags = 0;
    int fontId = -2;
    int shadowType = 1;
    int f10h = 0;
    int f11i = 0;
    int lineCount = 0;
    int iconHeight = 0;
    int iconWidth = 0;

    TextLabel(const std::string& text, int maxWidth, int fontId, int flags, int iconImageId);
    void parseDrawParams(const PreparedLines& p);
    void draw(int startX, int startY, int textColor, int shadowColor);
};

// ---------------------------------------------------------------------------
// UIElement
// ---------------------------------------------------------------------------
class UIElement {
public:
    enum {
        FONT_SHADOW_TYPE = 0, TEXT_ALIGNMENT = 1, ICON_ALIGNMENT = 2, FLAG_3 = 3,
        FLAG_4 = 4, AUTO_WIDTH = 5, ANCHOR_H = 6, SELECTION_ARROWS = 7,
        INHERIT_WIDTH = 8, FONT = 9, FIXED_WIDTH = 10, MARGIN_TOP = 11,
        MARGIN_BOTTOM = 12, MARGIN_LEFT = 13, MARGIN_RIGHT = 14,
        FONT_TEXT_COLOR = 15, FONT_SHADOW_COLOR = 16, COLOR_17 = 17,
        FONT_TEXT_COLOR_SELECTED = 18, FONT_TEXT_COLOR_DISABLED = 19,
        FONT_TEXT_COLOR_SELECTED_DISABLED = 20, SELECTION_BACKGROUND_COLOR = 21,
        SELECTION_BORDER_COLOR = 22,
        AUTO_WIDTH_BIT = 256, ANCHOR_H_BIT = 512, SELECTION_ARROWS_BIT = 1024,
        INHERIT_WIDTH_BIT = 2048
    };
    UILayout *parentUI = nullptr;
    bool isEnabled = true;
    TextLabel *label = nullptr;
    int action = -1;
    int attributes[16] = {};

    UIElement();
    UIElement(const std::string& str, int iconImageId, UILayout *parentUI, int action);
    ~UIElement();
    int getAttribute(int aid);
    void setAttribute(int aid, int value);
    int getColor(bool selected);
    void setText(const std::string& str, int iconImageId);
    bool hasAction();
    int getWidth();
    int getHeight();
};

// ---------------------------------------------------------------------------
// UILayout
// ---------------------------------------------------------------------------
class UILayout {
public:
    enum {
        ELEMENT_ALIGNMENT = 0, TITLE_ALIGNMENT = 1, SOFTKEY_BAR = 2, PACKED_HEIGHT = 3,
        ANCHOR_CENTER = 4, SCROLL_WRAPAROUND = 5, TITLE_PADDING_TOP = 6,
        TITLE_PADDING_BOTTOM = 7, TITLE_PADDING_SIDE = 8, OFFSET_LEFT = 9,
        OFFSET_TOP = 10, FIXED_WIDTH = 11, FIXED_HEIGHT = 12, FONT = 13,
        BLOCK_INCREMENT = 14, MARGIN_LEFT = 15, MARGIN_RIGHT = 16, MARGIN_TOP = 17,
        MARGIN_BOTTOM = 18, VERTICAL_SPACING = 19, CONTENT_PANE_COLOR = 20,
        SOFTKEY_BAR_COLOR = 21, BACKGROUND_COLOR = 22, BORDER_COLOR = 23,
        FONT_TEXT_COLOR = 24, FONT_SHADOW_COLOR = 25,
        SOFTKEY_BAR_BIT = 16, PACKED_HEIGHT_BIT = 32, ANCHOR_CENTER_BIT = 64,
        SCROLL_WRAPAROUND_BIT = 128
    };
    int uiID = 0;
    int elemDefaultAttributes[16] = {};
    int layoutAttributes[23] = {};
    std::vector<UIElement *> elements;
    int selectedElemIdx = -1;
    int focusStartY = 0;
    TextLabel *titleLabel = nullptr;
    int titleImageId = -1;
    int titleAnimTimer = 0;
    int titleXScroll = 0;
    int titleScrollDirection = 1;
    std::string softkeyTexts[3];
    bool softkeyTextSet[3] = { false, false, false };
    int softkeyActions[3] = { 0, 0, 0 };
    int softkeyTypes[3] = { 0, 0, 0 };

    UILayout();
    ~UILayout();

    static bool attributeExists(int aid, const int *arr);
    static int readAttribute(int aid, const int *arr, int type);
    static void writeAttribute(int aid, int value, int *arr, int type);

    int getAttribute(int aid);
    void setElemDefaultAttribute(int aid, int value);
    void setAttribute(int aid, int value);
    void addElement(UIElement *option);
    void clear();
    UIElement *getSelectedElement();
    int getSelectedOption();
    void setSelectedOption(int elemIdx);
    bool isElemInFocus(int elemIdx);
    int getElemStartY(int elemIdx);
    static int getElemXAnchor(UIElement *elem, int parentWidth);
    int getLayoutVDim(int i);
    int getLayoutHDim();
    int getTotalHeight();
    int getFocusWidth();
    int getFocusHeight();
    void changeSoftkey(int softkey, const std::string& text, int type);
    void setSoftkey(int softkey, const std::string& buttonText, int type, int action, bool z);
    void disableSoftkey(int buttonIdx);
    void setupSoftkeys();
    void setTitle(const std::string& str, int bgImage, int i2);
    void updateTitleScroll();
    void handleKeyCode(int keyCode);
    void draw();
    void loadFromResource(int resId);
private:
    static bool readAttributesFromStream(const uint8_t *data, int &pos, int dataLen, int *outArr, int arrSize, const int *flagMasks, int flagCount, int regularAttrEnd, int colorAttrEnd);
};

// ---------------------------------------------------------------------------
// GameObject and subclasses
// ---------------------------------------------------------------------------
class GameObject {
public:
    static const int8_t TYPEID_DUMMY = 1;
    enum { FLAG_Z_COORD_MASK = 0x1F, FLAG_NOCOLLIDE = 0x20, FLAG_NODRAW = 0x80 };
    static Matrix cameraMatrix;
    static Matrix inverseCameraMatrix;
    static GameObject *cameraTarget;
    static int cameraTimer;
    static int cameraBounceFactor;
    static int cameraStabilizeSpeed;
    static Matrix tmpObjMatrix;
    static Matrix screenSpaceMatrix;
    static Matrix rootMatrix;
    static Matrix inverseRootMatrix;
    static int renderObjCount;
    static const int RENDER_POOL_MAX = 512;
    static GameObject *objectsToRender[RENDER_POOL_MAX];
    static GameObject dummyParent;
    static int cameraVelocityX, cameraVelocityY;
    static int screenAABB[4];
    static int tempBounds[4];

    int8_t objType = TYPEID_DUMMY;
    int flags = 0;
    int8_t zCoord = 0;
    short objectId = 0;
    short parentIdx = -1;
    short previousIdx = -1;
    GameObject *parentNode = nullptr;
    GameObject *previousNode = nullptr;
    GameObject *nextNode = nullptr;
    GameObject *firstChildNode = nullptr;
    Matrix localObjectMatrix;
    bool objectMatrixIsDirty = true;
    Matrix absoluteObjectMatrix;
    Matrix invAbsoluteObjectMatrix;
    bool renderMatrixIsDirty = true;
    Matrix renderCalcMatrix;
    Matrix inverseRenderCalcMatrix;
    bool geometryTransformIsDirty = true;
    bool bboxIsDirty = true;
    int bboxMinX, bboxMinY, bboxMaxX, bboxMaxY;
    int allBBoxMinX, allBBoxMinY, allBBoxMaxX, allBBoxMaxY;

    GameObject();
    virtual ~GameObject() {}
    virtual void initialize();
    virtual int readData(const uint8_t *data, int pos);
    static int decomposeBytesToInts(int *target, int count, int base, const uint8_t *src, int srcPos, int bitsPerInt);
    static int decomposeBytesToShorts(short *target, int count, int base, int bitBuffer, const uint8_t *src, int srcPos, int bitsPerShort);
    static short readShort(const uint8_t *data, int offset);
    static int readInt(const uint8_t *data, int offset);
    virtual void updatePhysics();
    virtual void checkCollisions(GameObject *startNode);
    virtual void onPlayerContact();
    virtual void draw(Graphics *graphics, Matrix *rootMatrix);
    short getObjectId() const { return objectId; }
    void setObjectId(short id) { objectId = id; }
    int8_t getObjType() const { return objType; }
    static void allocateRenderPool(int levelObjCount);
    static void setScreenSpaceMatrixByWindow(int winW, int winH);
    static void depthSort(GameObject **objects, int start, int end);
    static void drawSceneTree(GameObject *root, Graphics *g);
    static void updateCamera(bool instant);
    static void snapCameraToTarget();
    bool isInAABB(const int *aabb);
    static void getWorldMatrix(Matrix *dest);
    static void getScreenWorldAABB(Matrix *invWorldMatrix, int *dest);
    int *makeBoundsAbsolute(int *dest, Matrix *matrix);
    int *getLocalBoundsAbs(int *dest, Matrix *matrix);
    int *getBoundsAbs(int *dest);
    int *get2DBoundsAbs(Matrix *rootMatrix, int *outWH);
    static bool aabbContainsPoint(int x, int y, int minX, int minY, int maxX, int maxY) {
        return x >= minX && x <= maxX && y >= minY && y <= maxY;
    }
    static bool aabbCheckBoundCross(int x1, int y1, int x2, int y2, int minX, int minY, int maxX, int maxY);
    static bool aabbIntersects(int minX, int minY, int maxX, int maxY, int checkMinX, int checkMinY, int checkMaxX, int checkMaxY) {
        return maxX >= checkMinX && minX <= checkMaxX && maxY >= checkMinY && minY <= checkMaxY;
    }
    void setIsDirtyRecursive();
    void recalcAbsObjectMatrix();
    void loadObjectMatrixToTarget(Matrix *dest);
    static void makeObjectLinks(GameObject **objects, int count);
    GameObject *getObjectRoot() {
        GameObject *rsl = this;
        while (rsl->parentNode != nullptr) rsl = rsl->parentNode;
        return rsl;
    }
    GameObject *getNextNodeDescendToChildren(GameObject *root) {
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
    GameObject *searchByObjId(short searchId);
    bool isChildOf(GameObject *other) {
        for (GameObject *parent = parentNode; parent != nullptr; parent = parent->parentNode) {
            if (other == parent) return true;
        }
        return false;
    }
    GameObject *getNextNode(GameObject *root) {
        if (root == nullptr || this == root) return nullptr;
        if (nextNode != nullptr) return nextNode;
        GameObject *parent = parentNode;
        while (parent != nullptr && parent != root) {
            if (parent->nextNode != nullptr) return parent->nextNode;
            parent = parent->parentNode;
        }
        return nullptr;
    }
    void makeIndependent();
    void setParent(GameObject *parent);
    void despawn();
    void setBBoxIsDirty();
    void updateBBox();
    void drawBBox(Graphics *graphics, Matrix *rootMatrix);
    void debugDraw(Graphics *graphics, int color, Matrix *rootMatrix);
};

class GeometryObject : public GameObject {
public:
    static const int8_t TYPEID = 2;
    static int *TEMP_QUAD_XS;
    static int *TEMP_QUAD_YS;
    static int tempQuadCapacity;
    short event = -1;
    int rgbColor = 0;
    short *indexBuffer = nullptr;
    int indexCount = 0;
    int *xCoordBuffer = nullptr;
    int *yCoordBuffer = nullptr;
    int vertexCount = 0;
    int *xbuf_transformed = nullptr;
    int *ybuf_transformed = nullptr;
    int *edgeData = nullptr; // per-edge [normX,normY]
    int *edgeBBox = nullptr; // per-edge [minX,minY,maxX,maxY]

    GeometryObject();
    void initialize() override;
    int readData(const uint8_t *src, int dataPos) override;
    int getVertexCount() const { return vertexCount; }
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
};

class EggObject : public GameObject {
public:
    static const int8_t TYPEID = 9;
    EggObject();
    void initialize() override;
    int readData(const uint8_t *data, int pos) override { return GameObject::readData(data, pos); }
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
};

class ParticleObject : public GameObject {
public:
    enum {
        TYPE_SPRITE_4DIR = 0, TYPE_BUBBLES = 1, TYPE_SPRITE_RANDOM = 2,
        TYPE_SPRITE_BY_PARTICLE_NO = 3, TYPE_SHOWER = 4, TYPE_COLLAPSE = 5,
        TYPE_TRAIL = 6, TYPE_SPRITE_2DIR = 7
    };
    static const int8_t TYPEID = 11;
    static bool existAnyParticle;
    static int pointRotationResult[2];

    const int *imageIDs = nullptr;
    int imageCount = 0;
    int type = 0;
    int accelX = 0, accelY = 0, ambientVelocityX = 0, ambientVelocityY = 0;
    int falloff = 0, animationLifespan = 0, maxParticleCount = 0;
    int particleCount = 0;
    int *particleLifespans = nullptr;
    int *particlePositionsX = nullptr;
    int *particlePositionsY = nullptr;
    int *velocityX = nullptr;
    int *velocityY = nullptr;
    int8_t *particleImageIndices = nullptr;
    int8_t *showerDir = nullptr;
    short *showerTimer = nullptr;
    int bubblePopY = 0;
    int maxVelocityY = 0;

    ParticleObject();
    void init(int maxParticles, int accelX, int accelY, int ambientVelocityX, int ambientVelocityY,
              int falloff, int type, const int *spriteIDs, int spriteCount, int animationLifespan, int zCoord);
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    static void rotatePoint(int angleDeg, int x, int y);
    void attachToObject(GameObject *obj);
    void emitCircle(int count, int posX, int posY, int dirScaleX, int dirScaleY, int lifespanBase, int lifespanRange);
    void emitBlast(int count, int posX, int posY, int directionScaleBase, int directionScaleRange,
                   int directionX, int directionY, int directionBias, int lifespanBase, int lifespanRange);
    void emitBurst(int count, int posX, int posY, int dispBase, int dispRange, int dirAngleBase,
                   int dirAngleRange, int lifespanBase, int lifespanRange);
    void emitIndependentBursts(int count, int posXMin, int posYMin, int posXMax, int posYMax,
                               int dispBase, int dispRange, int dirAngleBase, int dirAngleRange,
                               int lifespanBase, int lifespanRange);
    void emitTrail(int count, int posX, int posY, int dim, int dispBase, int dispRange,
                   int dirAngleBase, int dirAngleRange, int lifespanBase, int lifespanRange);
};

class SpriteObject : public GameObject {
public:
    static const int8_t TYPEID = 5;
    short *imageIDs = nullptr;
    short *xCoords = nullptr;
    short *yCoords = nullptr;
    short *actionImageIDs = nullptr;
    int componentCount = 0;

    SpriteObject();
    void initialize() override;
    int readData(const uint8_t *bArr, int pos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void updatePhysics() override;
    void onPlayerContact() override;
    static int getAnmMsPerFrame(int i);
};

class TrampolineObject : public GameObject {
public:
    static const int8_t TYPEID = 8;
    short imageId = 0;
    signed char basePush = 0;
    bool isJumpFinished = false;
    float calcPush = 0.0f;
    int period = 0;
    int progress = 0;
    int animFrame = 0;
    class BounceObject *jumper = nullptr;

    TrampolineObject();
    void initialize() override;
    int readData(const uint8_t *bArr, int dataPos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void setJumper(class BounceObject *j);
    void releaseJumper();
    void onPlayerContact() override;
    void updatePhysics() override;
};

class BounceObject : public GameObject {
public:
    static const int8_t TYPEID = 4;
    enum { FORME_BOUNCE = 0, FORME_BUMPY_CRACKS = 1, FORME_WOLLY = 2 };
    static const int MAX_COLLISION_POINTS = 16;
    static constexpr float LP32_TO_FP32_MULTIPLIER = 1.5258789E-5f;
    static const int BALL_DIMENS[3];
    static int BALL_DIMENS_SCREENSPACE[3];
    static const float BASE_GRAVITY_X;
    static const float BASE_GRAVITY_Y;
    static const float GRAVITY[3];
    static const float FRICTION[3];
    static const float RICOCHET_FACTOR[3];
    static const float MOVEMENT_ACCELERATION[3];
    static const float MAXIMUM_MOVEMENT_SPEED[3];
    static const float MIDAIR_MOVEMENT_SUPPRESSION[3];
    static const float JUMP_ACCELERATION[3];
    static const float MAX_JUMP_SLOPE_INV[3];
    static bool reverseCollision;
    static int collPointX, collPointY, collisionWeight;
    static const int EYE_ANIMATION_IMAGE_IDS[5];
    static const int WOLLY_SEGMENT_COLORS[6];
    static const short BUMPY_CRACKS_ROTATION_SPRITES[32];

    bool isPlayer = false;
    int idleAnimStartTimer = 0;
    int eyeFrame = 0;
    int idleAnimTimer = 0;
    bool isVisible = true;
    int fadeColor = 0;
    bool enablePhysics = true;
    bool isGrounded = false;
    float airTimeCounter = 0.0f;
    float curXVelocity = 0.0f, curYVelocity = 0.0f, curVelocity = 0.0f;
    float lastXVelocity = 0.0f, lastYVelocity = 0.0f;
    float slopeSinAbs = 0.0f, slopeCosAbs = 0.0f;
    float torqueFalloff = 0.5f;
    float torqueX = 0.0f, torqueY = 0.0f;
    float rotation = 0.0f;
    float gravityX = 0.0f, gravityY = 0.0f;
    float pushX = 0.0f, pushY = 0.0f;
    int ballForme = 0;
    bool reqSkipAccelStretch = false;
    int reqStretchMagnitudes[4] = {0,0,0,0};
    int stretchMagnitudes[4] = {0,0,0,0};
    int stretchResults[4] = {0,0,0,0};
    int stretchResultsAbs[4] = {0,0,0,0};
    int stretchDirBalance[4] = {0,0,0,0};
    int stretchBuffer[4] = {0,0,0,0};
    int collPointCount = 0;
    bool reverseByCollpoint[MAX_COLLISION_POINTS] = {};
    int collPointsX[MAX_COLLISION_POINTS] = {};
    int collPointsY[MAX_COLLISION_POINTS] = {};
    int collPointsUnnormalizedPushVectorX[MAX_COLLISION_POINTS] = {};
    int collPointsUnnormalizedPushVectorY[MAX_COLLISION_POINTS] = {};
    int deltaCollPointsX[MAX_COLLISION_POINTS] = {};
    int deltaCollPointsY[MAX_COLLISION_POINTS] = {};
    int superBounceParticleTimer = 0;

    BounceObject(bool isPlayer);
    void initialize() override;
    void setPosXY(int posX, int posY);
    static void updateScreenSpaceConstants();
    void checkCollisions(GameObject *startNode) override;
    void registCollPoint(GeometryObject *geometry, int t, int x, int y, int pushVectorX, int pushVectorY, bool reverse);
    static bool vectorIntersectLine(int originX, int originY, int vectorX, int vectorY, int lineX1, int lineY1, int lineX2, int lineY2, int leewaySquared);
    static bool finiteRayIntersectsCircle(int rayOriginX, int rayOriginY, int rayCos, int raySin, int rayLength, int circleCenterX, int circleCenterY, int circleRadius);
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void stretchInDirection(int dir, int magnitude);
    void resetStretch();
    void fillStretchedCircle(int cx, int cy, int radius, int stretchRadius, int color, Graphics *graphics, bool writeStretchBuffer, bool z2);
    void resetPhysics();
    void updatePhysics() override;
    void updateDeathAnimation();
    void jump(bool small);
    void moveLeft();
    void moveRight();
    void cycleForme();
};

class CannonObject : public GameObject {
public:
    static const int8_t TYPEID = 7;
    static const int CANNON_FRAME_LENGTHS[3];
    static const int CANNON_TOTAL_FRAMES;
    static const int FIRING_FRAME_LENGTH;
    signed char power = 0;
    bool isFacingRight = false;
    int loadAABBMinX = 0, loadAABBMinY = 0, loadAABBMaxX = 0, loadAABBMaxY = 0;
    int animCountdown = 0;
    short bounceObjId = 0;
    int reloadCooldown = 0;

    CannonObject();
    void initialize() override;
    int readData(const uint8_t *data, int dataPos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void onPlayerContact() override;
    void rotateUp();
    void updatePhysics() override;
    void rotateDown();
    void fire();
};

class WaterObject : public GameObject {
public:
    static const int8_t TYPEID = 6;
    static const int COLOR_WATER = 0x441111EE;
    static const int COLOR_AIR_TUNNEL = 0x44000000;
    enum { REGION_SURFACE = 0, REGION_DEPTHS = 1 };
    int color = 0;
    short areaMinX = 0, areaMaxX = 0, areaMinY = 0;
    short areaMaxY = 0;
    signed char gravityXLeft = 0, gravityXRight = 0, gravityYTop = 0, gravityYBottom = 0;
    signed char region = 0;
    int vertexCount = 0;
    int maxSplashX = 0;
    int surfaceY = 0;
    short areaWidth = 0;
    int splashTimer = 0;
    int8_t *splashYOffsets = nullptr;
    int splashLimit = 0;
    int *splashIntensity = nullptr;
    int *splashSpread = nullptr;
    int8_t *splashDirections = nullptr;
    int8_t *splashPermanence = nullptr;
    int *splashSpeeds = nullptr;
    int *splashXPos = nullptr;
    int bounceBubbleTimer = 0;
    int ambientParticleTimer = 0;

    WaterObject();
    void initialize() override;
    int readData(const uint8_t *data, int dataPos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    bool isWater() const { return color != COLOR_AIR_TUNNEL; }
    void insertSplash(int intensity, int spread, int direction, int speed, int xPos, int permanence);
    void onBounceSurfaceContact(int xposWeight, float splashIntensity, int radius, BounceObject *bounce);
    void updateBounceSwim(int x, int y, BounceObject *bounce);
};

class EnemyObject : public GameObject {
public:
    static const int8_t TYPEID = 10;
    enum { TYPE_CANDLE = 0, TYPE_BUMPER_UNUSED = 1, TYPE_MOLE = 2, TYPE_STALKER_UNUSED = 3 };
    static const int ENEMY_MOTION_SPEEDS[4];
    static const int ENEMY_WIDTHS[4];
    static const int ENEMY_HEIGHTS[4];
    static const int STALKER_RECHARGE_TIME = 2000;
    signed char enemyType = 0;
    int movePoint1X = 0, movePoint1Y = 0, movePoint2X = 0, movePoint2Y = 0;
    signed char state = 0;
    signed char propelType = 0;
    signed char curMovePoint = 0;
    bool facingLeft = false;
    int rechargeTimer = 0;
    int moleWaitTimer = 0;
    int molePeekPeriod = 0;
    int molePeekTimer = 0;
    bool moleIsVulnerable = false;
    int stalkerInitX = 0, stalkerInitY = 0;

    EnemyObject();
    void killAndDropEgg();
    static void bounceAwayPlayerOnStomp();
    void initialize() override;
    int readData(const uint8_t *data, int dataPos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void onPlayerContact() override;
    void onPlayerHit();
    void updatePhysics() override;
    void stomp();
};

class EventObject : public GameObject {
public:
    static const int8_t TYPEID = 3;
    enum { STATE_WAITING = 0, STATE_TERMINATED = 1, STATE_ACTIVE = 2, STATE_PAUSED = 3 };
    enum EventCmd {
        EV_MESSAGE = 0, EV_OBJ_ANIMATE = 1, EV_EVENT_TERMINATE = 2, EV_EVENT_CANCEL = 3,
        EV_EVENT_START = 4, EV_EVENT_PAUSE = 5, EV_WAIT = 6, EV_VAR_SET = 7, EV_VAR_ADD = 8,
        EV_VAR_SUB = 9, EV_VAR_MUL = 10, EV_VAR_DIV = 11, EV_BRANCH_IF_NE = 12,
        EV_BRANCH_IF_EQ = 13, EV_BRANCH_IF_GEQ = 14, EV_BRANCH_IF_LEQ = 15,
        EV_OBJ_MOVE = 16, EV_OBJ_ROTATE = 17, EV_OBJ_SETPOS = 18, EV_OBJ_ATTACH = 19,
        EV_OBJ_DETACH = 20, EV_BRANCH = 21, EV_NOP = 22, EV_END = 23, EV_WAIT_ACTOR_GONE = 24,
        EV_CHECKPOINT = 25, EV_PUSH = 26, EV_GRAVITATE = 27, EV_ACCELERATE = 28,
        EV_OBJ_SET_FLAGS = 29, EV_CAMERA_TARGET = 30, EV_CAMERA_SETPARAM = 31,
        EV_CAMERA_SETPARAM_DEFAULT = 32
    };
    static int *eventVars;
    static int readPtr;
    static EventObject **currentEvents;
    static int currentEventCount;
    static GameObject *triggerCandidates[2];

    uint8_t **events = nullptr;
    int *eventLens = nullptr;
    signed char eventCount = 0;
    signed char triggerByLeave = 0;
    short triggerObjId = 0;
    signed char repeatable = 0;
    GameObject *actorsInAreaQueue[2] = { nullptr, nullptr };
    int queuedAreaActorCount = 0;
    GameObject *lastActorsInArea[2] = { nullptr, nullptr };
    int lastAreaActorCount = 0;
    signed char eventState = 0;
    signed char currentEvent = -1;

    EventObject();
    int readData(const uint8_t *b, int dataPos) override;
    void draw(Graphics *graphics, Matrix *rootMatrix) override;
    void changeEventState(int newState);
    static float getFloatEventVar(signed char b);
    static void setFloatEventVar(signed char b, float f);
    static float readFloat(const uint8_t *arr, int offset);
    static int readInteger(const uint8_t *data, int offset);
    static void write16(uint8_t *bArr, int offset, int value);
    static void write32(uint8_t *bArr, int offset, int value);
    bool executeEvent(uint8_t *evCmd);
    static void updateEvents(EventObject **events, int count);
    void resetTransformEvents();
    static void checkBounceEventTrigger(EventObject **events, int count, BounceObject *bounce);
    static bool arrayContains(GameObject **array, int count, GameObject *obj);
};

// ---------------------------------------------------------------------------
// BounceGame
// ---------------------------------------------------------------------------
class BounceGame {
public:
    enum {
        CONTROLLER_NORMAL = 0, CONTROLLER_CANNON = 1, CONTROLLER_DISABLED = 2,
        CONTROLLER_FROZEN = 3
    };
    enum {
        PLAYER_STATE_PLAY = 0, PLAYER_STATE_LOSE = 1, PLAYER_STATE_WIN = 2,
        PLAYER_STATE_LOSE_UPDATE = 3, PLAYER_STATE_WIN_UPDATE = 4
    };
    static short SIN_COS_TABLE[360];
    static const int CANNON_LEVEL_INDEX = 15;
    static const short LEVEL_RESIDS[16];
    static const short LEVEL_NAME_MESSAGE_IDS[15];
    static const short LEVEL_COVER_ART_IMAGE_IDS[15];
    static const short LEVEL_EGG_TROPHY_REQUIREMENTS[45];
    static const short LEVEL_TIMER_TROPHY_REQUIREMENTS[45];
    static const float EGG_SCORE_MULTIPLIER_BY_LEVEL[15];
    static const int BONUS_LEVEL_INFO[6];
    static const int FORME_UNLOCK_LEVELS[2];
    static const short NUMBER_FONT_IMAGE_IDS[10];
    static const int PARALLAX_MAX_COUNT = 5;
    static const short ALL_PARALLAX_IMAGE_IDS[14];
    static short f307i[1], f311j[1], f314k[1], f318l[1];
    static short f322m[1], f325n[1], f328o[2], f331p[1];
    static short f334q[1], f337r[1], f340s[1], f343t[1];
    static const int WIN_PARTICLE_IMAGE_IDS[4];
    static const int SPLASH_PARTICLE_IMAGE_IDS[4];
    static const int BUBBLE_PARTICLE_IMAGE_IDS[1];
    static const int COLOR_MACHINE_DESTROY_PARTICLE_IMAGE_IDS[3];
    static const int SUPER_BOUNCE_PARTICLE_IMAGE_IDS[2];
    static const int CANNON_PARTICLE_IMAGE_IDS[2];
    static const int EGG_COLLECT_PARTICLE_IMAGE_IDS[2];
    static const int ENEMY_DEATH_PARTICLE_IMAGE_IDS[3];
    static const int AIR_PARTICLE_IMAGE_IDS[2];
    static const short TROPHY_IMAGE_IDS[3];
    static const int SPLASH_SCREEN_LAYOUT_RESIDS[1];
    static const int SPLASH_SCREEN_DURATIONS[1];
    static const int SPLASH_BG_COLORS[1];
    static const int SPLASH_IMAGE_IDS[1];
    enum {
        LAYOUT_MAIN_MENU_TITLE_PADDING = 129, LAYOUT_DEFAULT_TITLE_PADDING_TOP = 40,
        LAYOUT_DEFAULT_TITLE_PADDING_BOTTOM = 5, LAYOUT_DEFAULT_VERTICAL_MARGIN = 56,
        LAYOUT_DEFAULT_HORIZONTAL_MARGIN = 20, LAYOUT_DEFAULT_HORIZONTAL_MARGIN_INGAME = 40
    };

    static JavaRandom mRNG;
    static short levelSaveData[60];
    static bool isSuperBounceUnlocked;
    static int totalGameTime;
    int gameMainState = 1;
    static bool reqQuit;
    static bool reqPlayTitleMusic;
    static bool moreGamesStatus;
    static const char *moreGamesURL;
    static bool enableCheats;
    static signed char cheatComboIndex;
    static int renderClipWidth;
    static int renderClipHeight;
    static bool isTextRightToLeft;
    UILayout ui;
    UILayout *drawUI = nullptr;
    int curSplashId = 0;
    uint32_t splashScreenStartTime = 0;
    static bool hasLoadingProgressBar;
    int loadingProgressBar = 0;
    static int exitLevelReturnScene;
    static int lastMenuOption;
    static int selectedLevelId;
    static int lastSelectedLevelId;
    static int bookAnimationTime;
    static int targetBookAnimationTime;
    static int xluSoftkeyBarXs[4];
    static int xluSoftkeyBarYs[4];
    static Graphics *ballGraphics;
    static OffscreenTarget ballFramebufferTarget;
    static uint32_t *ballFramebufferRGB;
    static Graphics *spriteOffscreenGraphics;
    static OffscreenTarget spriteFBTarget;
    static uint32_t *spriteFBRGB;
    bool isLevelActive = false;
    static bool isBlockingEvent;
    static bool reqCameraSnap;
    static bool levelPaused;
    static int currentLevel;
    static int objectCount;
    static int eventCount;
    static EventObject **events;
    static GameObject **levelObjects;
    static GameObject **cannonModels;
    static int cannonModelCount;
    static GameObject *rootLevelObj;
    static BounceObject *bounceObj;
    static CannonObject *currentCannon;
    static int bonusLevelEggLimit;
    static int levelTimer;
    static int eggCount;
    static int checkpointPosX, checkpointPosY;
    static bool waterSingletonFlag;
    static bool isFlashToOtherColorMode;
    static bool isColorsAreStolen;
    static int stolenColorsAnimationCountdown;
    static int stolenColorsFlashCountdown;
    static ParticleObject winParticle;
    static ParticleObject waterSplashParticle;
    static ParticleObject bubbleParticle;
    static ParticleObject superBounceParticle;
    static ParticleObject cannonParticle;
    static ParticleObject eggCollectParticle;
    static ParticleObject enemyDeathParticle;
    static ParticleObject colorMachineDestroyParticle;
    static ParticleObject airTunnelParticle;
    static EggObject *enemyDeadEgg;
    static int exitWaitTimer;
    static int deathBaseY;
    static bool isFieldMessageShowing;
    static std::string lastFieldMsg;
    static int fieldMessageQueue[5];
    static int fieldMessagePointer;
    static std::vector<std::string> fieldMessageParam;
    static bool hasFieldMessageParam;
    bool reqQuitLevelAfterFieldMessage = false;
    static bool reqReloadFieldMsg;
    static Image *parallaxImagesRegColors[14];
    static Image *parallaxImagesStolenColors[14];
    static Image stolenParallaxImageDescs[14];
    static int f240F;
    static int parallaxXOffsets[16];
    static int parallaxYOffsets[16];
    static int parallaxImageIndices[16];
    static int calcScore;
    int timerChallengeTrophy = -1;
    int collectionChallengeTrophy = -1;
    bool wasFinalLevelJustBeaten = false;
    bool wasSuperBounceJustUnlocked = false;
    bool highScoreBeaten = false;
    int debugSceneCallIdx = -1;
    int debugSceneCallBuffer = 0;

    static void initStatics();
    static void generateSinCosTable();
    static void setBGColor(int rgb, Graphics *graphics);
    static int drawStylizedNumber(int x, int y, int value, int anchor, bool allowSingleDigit);
    static void drawLevelSelectUI(int x, int y, int levelId, int bottomY, int i5);
    static void drawBookFrame(int xpos, int ypos, Graphics *graphics);
    static std::string getLevelChapterNumber(int levelId);
    static bool isBonusLevel(int i);
    static int getLevelMusicID();
    static void pushFieldMessage(int msgId);
    void popFieldMessage();
    static void setPlayerState(int state);
    static int getPlayerState();
    static void updateLevelStats(int levelId, short eggCount, short clearTime, short score);
    static void drawTranslucentSoftkeyBar(Graphics *g);
    static void drawSoftkeyUI(const std::string& str, int type, int xpos, int ypos, int flags);
    static void updateLevelStartSoftkeyByUnlock(UILayout *ui);
    static void cycleLevelSelectLeft(UILayout *layout, bool updateSoftkeys);
    static void cycleLevelSelectRight(UILayout *layout, bool updateSoftkeys);
    static void clearUIBackground(Graphics *graphics);
    static void checkReallocParallax(int maxAllocSize);
    static void drawBGParallax(const short *imageIDs, int imageCount, int moveSpeedNum, int moveSpeedDenom,
                               int x, int xRange, int y, int yRange, int count, int stripeFillColor, Graphics *graphics);
    static bool drawUIGraphics(UILayout *ui, int type, int xpos, int ypos, int width, int height);
    static int getSoftkeyBarSize();
    static int getLevelType(int levelId);
    static std::string formatGameTimer(int seconds);
    void setIngameHID();
    void drawLoadingBar(Graphics *graphics);
    static bool checkSuperBounceUnlocked();
    static bool wasLevelBeaten(int levelId);
    static bool isLevelUnlocked(int levelId);
    static void unlockLevel(int levelId);
    static void debugLevelUnlock(int levelId);
    static int getTotalEggCount();
    static void setLevelEggCount(int levelId, int eggCount);
    static void setLevelClearTime(int levelId, int clearTime);
    static int getLevelEggCount(int levelId);
    static int getLevelClearTime(int levelId);
    static short getLevelLocalHighScore(int levelId);
    static short getLevelGlobalHighScore(int levelId);
    static int getCollectionChallengeRank(int levelId);
    static int getTimerChallengeRank(int levelId);
    static int getUnlockedFormeCount();
    static void deserializeSaveData(const uint8_t *save);
    static void clearSaveData();
    static void serializeSaveData();
    static void initStolenColorData();
    static void resetParallaxStolenColors();
    static int getStolenColorIfApplicable(int argb);
    void updateLoadingScreen();
    void levelEnded();
    static void unloadLevel();
    void setUI(int uiID);
    static void updateEvents();
    int update(int lastUpdateRes);
    int paint(int lastPaintResult, int paintMode);
    int loadScene(int sceneId, int sceneResult);
    static void loadLevel();
    void handleKeyPress(int keyCode);
    void onSystemEvent(int eventId);
    void changeScene(int sceneId);
};

// ---------------------------------------------------------------------------
// GameRuntime
// ---------------------------------------------------------------------------
class GameRuntime {
public:
    enum {
        SCREEN_ORIENTATION_UNKNOWN = 0, SCREEN_ORIENTATION_RPORTRAIT = 1,
        SCREEN_ORIENTATION_PORTRAIT = 2, SCREEN_ORIENTATION_RLANDSCAPE = 3,
        SCREEN_ORIENTATION_LANDSCAPE = 4
    };
    enum { SOFTKEY_CENTER = 0, SOFTKEY_RIGHT = 1, SOFTKEY_LEFT = 2 };
    enum { CONTROL_MODE_RAW = 1, CONTROL_MODE_GAME = 2, CONTROL_MODE_STRINPUT = 3 };
    enum { SYSTEM_EVENT_START = 1, SYSTEM_EVENT_RESIZE = 2, SYSTEM_EVENT_PAUSE = 3 };
    enum { KEYEVENT_FLAG_JMEKEYCODE = 8, KEYEVENT_FLAG_PRESS = 1, KEYEVENT_FLAG_RELEASE = 2 };
    static const int LOADING_WAIT_TIMEOUT = 500;
    enum { MAX_UPDATE_DELTA_DEFAULT = 500 };

    static bool gameThreadStarted;
    static bool reqSystemGamePause;
    static bool gameIsLoading;
    static bool reqClose;
    static int maxUpdateDelta;
    static int updatesPerDraw;
    static int updateDelta;
    static int frameDeltaMs;
    static uint32_t currentTimeMs;
    static uint32_t lastUpdateTimestamp;
    static int currentWidth;
    static int currentHeight;
    static Graphics *mGraphics;
    static Graphics *lastGraphics;
    static int paintMode;
    static int textShadowType;
    static int currentFont;
    static int nextDrawTransform;
    static int textColors[2];
    static bool isGamePaintEnabled;
    static std::string reqSoftkeyTexts[3];
    static bool reqSoftkeyHasText[3];
    static std::string softkeyTexts[3];
    static bool softkeyHasText[3];
    static int softkeyUITypes[3];
    static bool isResourceLoaded[64];
    static bool resourceQueued[64];
    static uint8_t *loadedResourceData[64];
    static int resLoadQueue[40], resLoadQueueSize;
    static int resUnloadQueue[40], resUnloadQueueSize;
    static int sceneLoaderQueue[40];
    static int sceneLoadQueueSize;
    static int residentResMap[2][8];
    static int residentResMapCount[2];
    static bool hasResidentMap;
    static uint8_t *imageMaps2Data; // raw gfx master in RAM
    static int keyQueue[20];
    static int keyQueueSize;
    static int buttonsDown;
    static int buttonsHit;
    static int buttonsHeld;
    static int controlMode;
    static bool disableHID;
    static int systemEventQueue[20];
    static int systemEventQueueSize;
    static int musicEnabled;
    static int musicIdCurrent;
    static int musicIdQueuedAfterSysUnpause;
    static int musicMasterVolume;
    static BounceGame *mBounceGame;
    static bool midletIsPaused;
    static bool gameStartedAt;

    static void init();
    static void resetGlobalState();
    static bool getAppFlag(const char *name);
    static void quit();
    static int getCurrentWidth() { return currentWidth; }
    static int getUpdatesPerDraw() { return updatesPerDraw; }
    static int getFrameDeltaMs() { return frameDeltaMs; }
    static void setUpdatesPerDraw(int n) { updatesPerDraw = n; }
    static void setMaxUpdateDelta(int n) { maxUpdateDelta = n; }
    static Graphics *getGraphicsObj() { return mGraphics; }
    static void setGraphics(Graphics *g);
    static bool setChildClip(int x, int y, int width, int height, int *oldClipDest);
    static int getCurrentFont() { return currentFont; }
    static int getFontHeight(int fontId);
    static void setTextStyle(int font, int shadowType);
    static void setTextColor(int colorType, int colorValue);
    static int getStrRenderWidth(int fontId, const char *str, int off, int len);
    static int getStrRenderWidth(int fontId, const std::string& str, int off, int len);
    static PreparedLines prepareStringLines(const std::string& str, int maxWidth, int fontId, bool b, int n3, int n4, bool dynamicWidth);
    static void drawText(const char *str, int length, int xpos, int ypos, int flags);
    static void drawTextScaled(const char *str, int length, int xpos, int ypos, int flags, int scale);
    static int getImgResIdx(int imgMapIdx);
    static Image *getImageResource(int i);
    static int getImageMapParam(int mapId, int paramId);
    static short getShortFromByteArray(const uint8_t *arr, int offset);
    static int getIntFromByteArray(const uint8_t *arr, int offset);
    static void drawAnimatedImageRes(int xpos, int ypos, int imageId, int anmFrame);
    static int getImageIdAfterAnimation(int imageId, int frame);
    static int getCompoundSpriteParamEx(int imgMapId, int paramIndex);
    static int getImageAnimationFrameCount(int imageId);
    static void drawImageRes(int xpos, int ypos, int mapId);
    static void drawImageResAnchored(int x, int y, int mapId, int anchor);
    static void drawImageResTransformed(int x, int y, int mapId, int anchor, int transform);
    static void replaceImageResource(int imageId, Image *image);
    static uint8_t *loadFromRecordStore(const char *tag, int *outLen);
    static void saveToRecordStore(const char *tag, const uint8_t *rawData, int len);
    static void startLoadScene(int sceneId);
    static bool isScreenLandscape();
    static void setSoftkey(int softkey, const char *text, int type);
    static void resetSoftkeys();
    static void setBacklight(bool isOn);
    static bool isScreenPortrait();
    static int getSoftkeyBarWidth();
    static int getSoftkeyBarHeight();
    static int getSoftkeyScreenAnchor(int softkey);
    static int getScreenOrientationFromSoftkeys();
    static void playMusic(int id, int loopCount);
    static void stopMusic();
    static bool isMusicEnabled();
    static void setMusicEnabled(bool enabled);
    static void initHID(int mode);
    static void resetHID();
    static void onKeyEvent(int keyCode, int flags);
    static bool checkButton(int buttonBit);
    static bool isGameLoading();
    static uint8_t *getLoadedResData(int i);
    static void loadResource(int resId);
    static void unloadResource(int resId);
    static void processResourceLoad();
    static void processResourceUnload();
    static void loadResidentResSet(int setId);
    static void updateGameLoad();
    static bool isResourceLoadDone(int resId);
    static void gamePaint();
    static void callGamePaint(int mode);
    static uint32_t nowMs();
    static void gameUpdate();
    static void setupResources();
};

// UI drawing / render helpers implemented in runtime.cpp
void updateDsScreen();

// Level data lookup
const uint8_t *getRawLevelData(int index, int *outLen);
const uint8_t *getRawLayoutData(int index, int *outLen);
const uint8_t *getRawGfxData(int *outLen);
