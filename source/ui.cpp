#include "game.h"
#include <string.h>
#include <stdlib.h>

// ---------------------------------------------------------------------------
// TextLabel
// ---------------------------------------------------------------------------
TextLabel::TextLabel(const std::string& text, int maxWidth, int fontId, int flags, int iconImageId) {
    this->flags = flags;
    this->rawText = text;
    this->fontId = fontId;
    switch (this->flags & 3) {
        case 0: shadowType = 1; break;
        case 1: shadowType = 2; break;
        case 2: shadowType = 3; break;
        default: break;
    }
    if (iconImageId >= 0) {
        this->iconImageId = iconImageId;
        this->iconWidth = GameRuntime::getImageMapParam(iconImageId, 0) + f0a;
        this->iconHeight = GameRuntime::getImageMapParam(iconImageId, 1);
    } else {
        this->iconImageId = -1;
        this->iconWidth = 0;
        this->iconHeight = 0;
    }
    centeredLines = maxWidth > iconWidth && (this->flags & 128) != 0 && (this->flags & 48) != 32;
    bool dynamicWidth = (this->flags & 256) != 0;
    this->rawText = text;
    prep = GameRuntime::prepareStringLines(this->rawText, maxWidth, this->fontId, centeredLines, iconWidth, iconHeight, dynamicWidth);
    parseDrawParams(prep);
}

void TextLabel::parseDrawParams(const PreparedLines& p) {
    lineCount = p.lineCount;
    f10h = p.indentedLines;
    f11i = p.maxContent;
    textBlockWidth = p.blockWidth;
    textBlockHeight = p.blockHeight;
}

void TextLabel::draw(int startX, int startY, int textColor, int shadowColor) {
    GameRuntime::setTextStyle(fontId, shadowType);
    GameRuntime::setTextColor(0, textColor);
    GameRuntime::setTextColor(1, shadowColor);
    int iconXOffset, iconAnchor;
    if ((flags & 48) == 32) {
        iconXOffset = textBlockWidth / 2;
        iconAnchor = G_HCENTER | G_TOP;
    } else {
        int i12 = (flags & 12) == 8 ? (textBlockWidth - f11i) / 2 : 0;
        if ((flags & 48) == 0) {
            iconAnchor = G_TOP | G_LEFT;
            iconXOffset = i12;
        } else {
            iconXOffset = textBlockWidth - i12;
            iconAnchor = G_TOP | G_RIGHT;
        }
    }
    bool z = (flags & 48) == 0;
    int i13 = 0, i14 = 0, i7 = 0, i8 = 0;
    switch (flags & 12) {
        case 0:
            i14 = 20; i13 = 20;
            if (!z) { i7 = 0; i8 = 0; }
            else { i7 = 0; i8 = iconWidth; }
            break;
        case 4: {
            i14 = 24; i13 = 24;
            int i15 = textBlockWidth;
            if (!z) { i7 = i15; i8 = textBlockWidth - iconWidth; }
            else { i7 = i15; i8 = textBlockWidth; }
            break;
        }
        case 8: {
            i14 = 17;
            int i16 = textBlockWidth / 2;
            if (!z) {
                i13 = 24; i7 = i16;
                i8 = (textBlockWidth - ((textBlockWidth - f11i) / 2)) - iconWidth;
            } else {
                i13 = 20; i7 = i16;
                i8 = ((textBlockWidth - f11i) / 2) + iconWidth;
            }
            break;
        }
        default: i7 = 0; i8 = 0; break;
    }
    if (iconImageId >= 0) {
        GameRuntime::drawImageResAnchored(startX + iconXOffset, startY, iconImageId, iconAnchor);
    }
    if (!centeredLines) startY += iconHeight;
    int yoffs = 0;
    for (int lineIndex = 0; lineIndex < lineCount; lineIndex++) {
        if (lineIndex < (int)prep.lines.size()) {
            const std::string& line = prep.lines[lineIndex];
            if (lineIndex < f10h) {
                GameRuntime::drawText(line.c_str(), (int)line.size(), startX + i8, startY + yoffs, i13);
            } else {
                GameRuntime::drawText(line.c_str(), (int)line.size(), startX + i7, startY + yoffs, i14);
            }
            yoffs += GameRuntime::getFontHeight(fontId);
        }
    }
}

// ---------------------------------------------------------------------------
// UIElement
// ---------------------------------------------------------------------------
UIElement::UIElement() {}

UIElement::UIElement(const std::string& str, int iconImageId, UILayout *parentUI, int action) {
    this->parentUI = parentUI;
    this->action = action;
    memset(attributes, 0, sizeof(attributes));
    setText(str, iconImageId);
}

UIElement::~UIElement() {
    if (label) delete label;
}

int UIElement::getAttribute(int aid) {
    return (UILayout::attributeExists(aid, attributes) || parentUI == nullptr)
        ? UILayout::readAttribute(aid, attributes, 1)
        : UILayout::readAttribute(aid, parentUI->elemDefaultAttributes, 1);
}

void UIElement::setAttribute(int aid, int value) {
    UILayout::writeAttribute(aid, value, attributes, 1);
}

int UIElement::getColor(bool selected) {
    return getAttribute(isEnabled ? (selected ? FONT_TEXT_COLOR_SELECTED : FONT_TEXT_COLOR)
                                  : (selected ? FONT_TEXT_COLOR_SELECTED_DISABLED : FONT_TEXT_COLOR_DISABLED));
}

void UIElement::setText(const std::string& str, int iconImageId) {
    TextLabel *lastLabel = label;
    label = nullptr;
    label = lastLabel;
    int availWidth = getWidth() - (getAttribute(MARGIN_LEFT) + getAttribute(MARGIN_RIGHT));
    int flags = 0;
    for (int flagIdx = 0; flagIdx <= INHERIT_WIDTH; flagIdx++) flags |= getAttribute(flagIdx);
    if (label) delete label;
    label = new TextLabel(str, availWidth, getAttribute(FONT), flags, iconImageId);
}

bool UIElement::hasAction() { return action != -1; }

int UIElement::getWidth() {
    if (getAttribute(AUTO_WIDTH) == 256) {
        if (label != nullptr) {
            return ((label->rawText.size() < 1) ? (label->textBlockWidth - TextLabel::f0a) : label->textBlockWidth)
                + getAttribute(MARGIN_LEFT) + getAttribute(MARGIN_RIGHT);
        }
        if (parentUI != nullptr) return parentUI->getFocusWidth();
    } else if (getAttribute(INHERIT_WIDTH) != 4096) {
        return getAttribute(FIXED_WIDTH);
    } else {
        if (parentUI != nullptr) return parentUI->getFocusWidth();
    }
    return 0;
}

int UIElement::getHeight() {
    return (label != nullptr ? label->textBlockHeight : 0) + getAttribute(MARGIN_TOP) + getAttribute(MARGIN_BOTTOM);
}

// ---------------------------------------------------------------------------
// UILayout
// ---------------------------------------------------------------------------
static const int ELEMENT_FLAG_MASKS[9] = {3, 12, 48, 64, 128, 256, 1536, 2048, 4096};
static const int DEFAULT_ELEMENT_ATTRIBUTES[16] = {-1, 7304, -1, -1, 1, 1, 1, 1, 0xFFFFFF, 0, 0, 0x666666, 0, 0, 0x666666, 0xAA7700};
static const int LAYOUT_FLAG_MASKS[6] = {3, 12, 16, 32, 64, 128};
static const int DEFAULT_LAYOUT_ATTRIBUTES[23] = {-1, 8, 2, 2, 2, 0, 0, -1, -1, -1, 20, 12, 12, 2, 6, 1, 0x440000, 0x5E2601, 68, 0xA0A0A0, 0, 0x990000, 0};

UILayout::UILayout() {
    memset(elemDefaultAttributes, 0, sizeof(elemDefaultAttributes));
    memset(layoutAttributes, 0, sizeof(layoutAttributes));
}

UILayout::~UILayout() {
    clear();
    if (titleLabel) delete titleLabel;
}

bool UILayout::attributeExists(int aid, const int *arr) {
    return arr != nullptr && (arr[0] & (1 << aid)) != 0;
}

int UILayout::readAttribute(int aid, const int *arr, int type) {
    const int *srcArr;
    const int *flagAttrMasks;
    if (type == 1) {
        srcArr = DEFAULT_ELEMENT_ATTRIBUTES;
        flagAttrMasks = ELEMENT_FLAG_MASKS;
    } else {
        srcArr = DEFAULT_LAYOUT_ATTRIBUTES;
        flagAttrMasks = LAYOUT_FLAG_MASKS;
    }
    int flagCount = (type == 1) ? 9 : 6;
    if (attributeExists(aid, arr)) srcArr = arr;
    if (aid >= flagCount) return srcArr[(aid + 2) - flagCount];
    return flagAttrMasks[aid] & srcArr[1];
}

void UILayout::writeAttribute(int aid, int value, int *arr, int type) {
    int flagCount = (type == 1) ? 9 : 6;
    const int *flagAttrMasks = (type == 1) ? ELEMENT_FLAG_MASKS : LAYOUT_FLAG_MASKS;
    arr[0] = arr[0] | (1 << aid);
    if (aid < flagCount) {
        arr[1] = arr[1] & (~flagAttrMasks[aid]);
        arr[1] = arr[1] | (flagAttrMasks[aid] & value);
    } else {
        arr[(aid + 2) - flagCount] = value;
    }
}

int UILayout::getAttribute(int aid) {
    return readAttribute(aid, layoutAttributes, 2);
}

void UILayout::setElemDefaultAttribute(int aid, int value) {
    writeAttribute(aid, value, elemDefaultAttributes, 1);
}

void UILayout::setAttribute(int aid, int value) {
    writeAttribute(aid, value, layoutAttributes, 2);
}

void UILayout::addElement(UIElement *option) {
    int size = (int)elements.size();
    elements.push_back(option);
    option->parentUI = this;
    if (selectedElemIdx == -1 && isElemInFocus(size)) setSelectedOption(size);
}

void UILayout::clear() {
    for (UIElement *e : elements) delete e;
    elements.clear();
    focusStartY = 0;
    selectedElemIdx = -1;
}

UIElement *UILayout::getSelectedElement() {
    UIElement *elem = selectedElemIdx != -1 && selectedElemIdx < (int)elements.size() ? elements[selectedElemIdx] : nullptr;
    if (elem == nullptr || !elem->isEnabled) return nullptr;
    return elem;
}

int UILayout::getSelectedOption() { return selectedElemIdx; }

void UILayout::setSelectedOption(int elemIdx) {
    if (elemIdx >= (int)elements.size()) elemIdx = (int)elements.size() - 1;
    if (elemIdx < -1) elemIdx = -1;
    if (elemIdx != selectedElemIdx) {
        if (elemIdx == -1 || elements[elemIdx]->hasAction()) {
            selectedElemIdx = elemIdx;
            if (selectedElemIdx != -1) {
                int startY = getElemStartY(selectedElemIdx);
                int endY = elements[selectedElemIdx]->getHeight() + startY;
                int focusHeight = getFocusHeight();
                if (startY < focusStartY) focusStartY = startY;
                else if (endY > focusStartY + focusHeight) focusStartY = endY - focusHeight;
            }
        }
    }
}

bool UILayout::isElemInFocus(int elemIdx) {
    if (elemIdx < 0 || elemIdx >= (int)elements.size()) return false;
    UIElement *elem = elements[elemIdx];
    int startY = getElemStartY(elemIdx);
    return startY >= focusStartY && elem->getHeight() + startY <= focusStartY + getFocusHeight();
}

int UILayout::getElemStartY(int elemIdx) {
    int totalHeight = 0;
    for (int i = 0; i < elemIdx; i++) {
        totalHeight += elements[i]->getHeight() + getAttribute(VERTICAL_SPACING);
    }
    return totalHeight;
}

int UILayout::getElemXAnchor(UIElement *elem, int parentWidth) {
    int anchor = elem->getAttribute(UIElement::ANCHOR_H);
    if (anchor == 512) return parentWidth - elem->getWidth();
    if (anchor == 1024) return (parentWidth - elem->getWidth()) >> 1;
    return 0;
}

int UILayout::getLayoutVDim(int i) {
    switch (i) {
        case 1: {
            int layoutYMax = GameRuntime::currentHeight;
            if (GameRuntime::isScreenPortrait()) layoutYMax -= GameRuntime::getSoftkeyBarHeight();
            if (getAttribute(PACKED_HEIGHT) == PACKED_HEIGHT_BIT) {
                int v = getLayoutVDim(2) + getTotalHeight() + getAttribute(MARGIN_TOP) + getAttribute(MARGIN_BOTTOM);
                return v < layoutYMax ? v : layoutYMax;
            } else {
                int c = getAttribute(FIXED_HEIGHT);
                return c <= 0 ? layoutYMax : c;
            }
        }
        case 2: {
            int titleYEnd = titleLabel != nullptr ? titleLabel->textBlockHeight : 0;
            int imgHeight = 0;
            if (titleImageId != -1) imgHeight = GameRuntime::getImageMapParam(titleImageId, 1);
            return (titleYEnd > imgHeight ? titleYEnd : imgHeight) + getAttribute(TITLE_PADDING_TOP) + getAttribute(TITLE_PADDING_BOTTOM);
        }
        case 4:
            return getLayoutVDim(1) - getLayoutVDim(2);
        case 5:
            return (getLayoutVDim(4) - getAttribute(MARGIN_TOP)) - getAttribute(MARGIN_BOTTOM);
        case 6:
            return GameRuntime::getImageMapParam(151, 1) + 1;
        case 7:
            return GameRuntime::getImageMapParam(150, 1) + 1;
        default:
            return 0;
    }
}

int UILayout::getLayoutHDim() {
    int c = getAttribute(FIXED_WIDTH);
    if (c > 0) return c;
    return GameRuntime::getCurrentWidth() - (GameRuntime::isScreenLandscape() ? GameRuntime::getSoftkeyBarWidth() : 0);
}

int UILayout::getTotalHeight() {
    if (elements.empty()) return 0;
    return elements.back()->getHeight() + getElemStartY((int)elements.size() - 1);
}

int UILayout::getFocusWidth() {
    return (getLayoutHDim() - getAttribute(MARGIN_LEFT)) - getAttribute(MARGIN_RIGHT);
}

int UILayout::getFocusHeight() {
    int b = getLayoutVDim(5);
    return getTotalHeight() > b ? (b - getLayoutVDim(TITLE_PADDING_TOP)) - getLayoutVDim(7) : b;
}

void UILayout::changeSoftkey(int softkey, const std::string& text, int type) {
    if (softkey < 0 || softkey > 2) return;
    if ((softkeyActions[softkey] & 0xFFFF) == 0xFFFF) {
        softkeyTexts[softkey] = text;
        softkeyTypes[softkey] = type;
    }
}

void UILayout::setSoftkey(int softkey, const std::string& buttonText, int type, int action, bool z) {
    (void)z;
    if (softkey < 0 || softkey > 2) return;
    softkeyActions[softkey] = 0x110000 | (action & 0xFFFF);
    softkeyTexts[softkey] = buttonText;
    softkeyTypes[softkey] = type;
}

void UILayout::disableSoftkey(int buttonIdx) {
    if (buttonIdx < 0 || buttonIdx > 2) return;
    softkeyActions[buttonIdx] = 0;
    softkeyTexts[buttonIdx].clear();
    softkeyTypes[buttonIdx] = 0;
}

void UILayout::setupSoftkeys() {
    for (int softkeyIdx = 0; softkeyIdx < 3; softkeyIdx++) {
        bool z = ((short)softkeyActions[softkeyIdx]) == -2;
        UIElement *selElem = getSelectedElement();
        if ((softkeyActions[softkeyIdx] & 0xFFFF) == 0 || (softkeyActions[softkeyIdx] & 0x100000) == 0 || (z && selElem == nullptr)) {
            GameRuntime::setSoftkey(softkeyIdx, nullptr, 0);
        } else {
            GameRuntime::setSoftkey(softkeyIdx, softkeyTexts[softkeyIdx].c_str(), softkeyTypes[softkeyIdx]);
        }
    }
}

void UILayout::setTitle(const std::string& str, int bgImage, int i2) {
    (void)i2;
    if (titleLabel) { delete titleLabel; titleLabel = nullptr; }
    if (!str.empty()) {
        titleLabel = new TextLabel(str, 0x7FFFFFFF, getAttribute(FONT), getAttribute(ELEMENT_ALIGNMENT) | 256, -1);
    }
    titleImageId = bgImage;
    titleXScroll = 0;
}

void UILayout::updateTitleScroll() {
    if (titleLabel != nullptr) {
        int titleImageWidth = titleImageId != -1 ? GameRuntime::getImageMapParam(titleImageId, 0) : 0;
        int c = getLayoutHDim() - (getAttribute(TITLE_PADDING_SIDE) << 1);
        int i = getAttribute(TITLE_ALIGNMENT) != 8 ? c - titleImageWidth : c;
        if (i < titleLabel->textBlockWidth) {
            if (titleAnimTimer >= 3000) {
                if (titleScrollDirection > 0) {
                    titleXScroll = ((titleAnimTimer - 3000) * 20) / 1000;
                    if (titleXScroll > titleLabel->textBlockWidth - i) {
                        titleXScroll = titleLabel->textBlockWidth - i;
                        titleAnimTimer = 0;
                        titleScrollDirection = -1;
                    }
                } else {
                    titleXScroll = (titleLabel->textBlockWidth - i) - (((titleAnimTimer - 3000) * 20) / 1000);
                    if (titleXScroll <= 0) {
                        titleXScroll = 0;
                        titleAnimTimer = 0;
                        titleScrollDirection = 1;
                    }
                }
            }
            titleAnimTimer += GameRuntime::updateDelta;
        }
    }
}

void UILayout::handleKeyCode(int keyCode) {
    UIElement *selElem = getSelectedElement();
    int resultSoftkey = -1;
    switch (keyCode) {
        case KC_UP: {
            if (!elements.empty()) {
                int i3 = -1;
                if (selectedElemIdx != -1) {
                    int i5 = selectedElemIdx - 1;
                    while (true) {
                        if (i5 < 0) { i5 = -1; break; }
                        else if (!elements[i5]->hasAction()) i5--;
                        else break;
                    }
                    if (i5 != -1) {
                        if (elements[i5]->getHeight() + getElemStartY(i5) < focusStartY - getAttribute(BLOCK_INCREMENT)) i3 = -1;
                        else i3 = i5;
                    } else i3 = i5;
                } else {
                    i3 = -1;
                    for (int j = 0; j < (int)elements.size(); ++j) {
                        UIElement *f = elements[j];
                        int a2 = getElemStartY(j);
                        int n4 = a2 + f->getHeight();
                        if (a2 >= focusStartY) break;
                        if (f->hasAction() && n4 > focusStartY - getAttribute(BLOCK_INCREMENT)) i3 = j;
                    }
                }
                if (i3 != -1) {
                    setSelectedOption(i3);
                    return;
                } else if (getAttribute(SCROLL_WRAPAROUND) == 0 || focusStartY > 0) {
                    focusStartY -= getAttribute(BLOCK_INCREMENT);
                    if (focusStartY < 0) focusStartY = 0;
                    if (!(selectedElemIdx == -1 || isElemInFocus(selectedElemIdx))) setSelectedOption(-1);
                } else {
                    int d = getTotalHeight();
                    focusStartY = d - getFocusHeight();
                    if (d < getLayoutVDim(5)) focusStartY = 0;
                    for (int size = (int)elements.size() - 1; size > 0; size--) {
                        if (!isElemInFocus(size)) { setSelectedOption(-1); break; }
                        else if (elements[size]->hasAction()) { setSelectedOption(size); break; }
                    }
                }
            }
            return;
        }
        case KC_DOWN: {
            if (!elements.empty()) {
                int d2 = getTotalHeight();
                int e = getFocusHeight();
                int i2 = -1;
                if (selectedElemIdx != -1) {
                    int i8 = selectedElemIdx + 1;
                    while (true) {
                        if (i8 >= (int)elements.size()) { i2 = -1; break; }
                        else if (elements[i8]->hasAction()) { i2 = i8; break; }
                        else i8++;
                    }
                    if (i2 != -1 && getElemStartY(i2) > focusStartY + e + getAttribute(BLOCK_INCREMENT)) i2 = -1;
                } else {
                    i2 = -1;
                    for (int n8 = (int)elements.size() - 1; n8 >= 0; --n8) {
                        UIElement *f2 = elements[n8];
                        int n9 = getElemStartY(n8) + f2->getHeight();
                        if (n9 < focusStartY + e) break;
                        if (f2->hasAction() && n9 <= focusStartY + e + getAttribute(BLOCK_INCREMENT)) i2 = n8;
                    }
                }
                if (i2 != -1) {
                    setSelectedOption(i2);
                } else if (getAttribute(SCROLL_WRAPAROUND) == 0 || focusStartY < d2 - e) {
                    focusStartY += getAttribute(BLOCK_INCREMENT);
                    if (d2 <= e) focusStartY = 0;
                    else if (focusStartY > d2 - e) focusStartY = d2 - e;
                    if (!(selectedElemIdx == -1 || isElemInFocus(selectedElemIdx))) setSelectedOption(-1);
                } else {
                    focusStartY = 0;
                    for (int j = 0; j < (int)elements.size() - 1; j++) {
                        UIElement *fVar3 = elements[j];
                        if (!isElemInFocus(j)) { setSelectedOption(-1); break; }
                        else if (fVar3->hasAction()) { setSelectedOption(j); break; }
                    }
                }
            }
            return;
        }
        case KEY_SOFTKEY_RIGHT: resultSoftkey = 1; break;
        case KEY_SOFTKEY_LEFT:
        case 24: resultSoftkey = 2; break;
        case KEY_SOFTKEY_MIDDLE: resultSoftkey = 0; break;
        default: return;
    }
    if (resultSoftkey >= 0 && (softkeyActions[resultSoftkey] & 0x10000) != 0) {
        short s = (short)softkeyActions[resultSoftkey];
        if (s != -2) {
            GameRuntime::mBounceGame->changeScene(s);
        } else if (selElem != nullptr) {
            GameRuntime::mBounceGame->changeScene(selElem->action);
        }
    }
}

bool UILayout::readAttributesFromStream(const uint8_t *data, int &pos, int dataLen, int *outArr, int arrSize,
                                        const int *flagMasks, int flagCount, int regularAttrEnd, int colorAttrEnd) {
    auto readInt = [&](int &p) -> int {
        if (p + 4 > dataLen) return 0;
        int v = (int)(((uint32_t)data[p] << 24) | ((uint32_t)data[p+1] << 16) | ((uint32_t)data[p+2] << 8) | data[p+3]);
        p += 4; return v;
    };
    auto readShort = [&](int &p) -> int {
        if (p + 2 > dataLen) return 0;
        int v = (short)((data[p] << 8) | data[p+1]);
        p += 2; return v;
    };
    (void)flagMasks;
    int mask = readInt(pos);
    if (mask == 0) return false;
    int clzIndex = flagCount;
    int paramCount = 0;
    while (clzIndex < 32 && (((uint32_t)mask) >> (clzIndex - 1)) != 0) {
        paramCount = clzIndex - flagCount;
        clzIndex++;
    }
    int total = paramCount + 2;
    if (total > arrSize) total = arrSize;
    memset(outArr, 0, sizeof(int) * arrSize);
    outArr[0] = mask;
    outArr[1] = 0;
    if ((mask & (int)(0xFFFFFFFFu >> (32 - flagCount))) != 0) {
        outArr[1] = readInt(pos);
    }
    for (int paramIdx = 0; paramIdx < paramCount; paramIdx++) {
        if ((mask & (1 << (paramIdx + flagCount))) != 0) {
            int v = readShort(pos);
            if (paramIdx + 2 < arrSize) outArr[paramIdx + 2] = v;
        }
    }
    for (int colorIdx = (regularAttrEnd + 2) - flagCount;
         colorIdx <= (colorAttrEnd + 2) - flagCount && colorIdx < total && colorIdx < arrSize; colorIdx++) {
        int colorRgb555 = outArr[colorIdx];
        outArr[colorIdx] = ((colorRgb555 & 0x7C00) << 9) | 0 | ((colorRgb555 & 0x3E0) << 6) | ((colorRgb555 & 31) << 3);
    }
    return true;
}

void UILayout::loadFromResource(int resId) {
    int len = 0;
    const uint8_t *layoutData = nullptr;
    if (resId >= 36 && resId <= 38) layoutData = getRawLayoutData(resId - 36, &len);
    if (layoutData != nullptr) {
        int pos = 0;
        readAttributesFromStream(layoutData, pos, len, elemDefaultAttributes, 16, ELEMENT_FLAG_MASKS, 9, 15, 22);
        readAttributesFromStream(layoutData, pos, len, layoutAttributes, 23, LAYOUT_FLAG_MASKS, 6, 20, 26);
    }
}

static int titleMenuElementY(int index, int count) {
    int topCount = count > 2 ? count - 2 : 0;
    if (index < topCount) {
        if (topCount == 2) return 132 + index * 25;
        return 140;
    }
    return 236 + (index - topCount) * 30;
}

void UILayout::draw() {
    Graphics *grp = GameRuntime::getGraphicsObj();
    if (uiID == SCENE_MENU_TITLE) {
        int width = GameRuntime::currentWidth;
        int height = GameRuntime::currentHeight;
        grp->setClip(0, 0, width, height);
        BounceGame::drawUIGraphics(this, 1, 0, 0, width, height);
        grp->setClip(0, 0, width, height);
        const int scale = 2;
        const int centerX = width >> 1;
        int count = (int)elements.size();
        for (int i = 0; i < count; i++) {
            UIElement *elem = elements[i];
            if (elem == nullptr || elem->label == nullptr || !elem->hasAction()) continue;
            const std::string &text = elem->label->rawText;
            int len = (int)text.size();
            int y = titleMenuElementY(i, count);
            GameRuntime::setTextStyle(elem->label->fontId, elem->label->shadowType);
            GameRuntime::setTextColor(0, elem->getColor(i == selectedElemIdx));
            GameRuntime::setTextColor(1, elem->getAttribute(UIElement::FONT_SHADOW_COLOR));
            GameRuntime::drawTextScaled(text.c_str(), len, centerX, y, G_HCENTER | G_TOP, scale);
        }
        if (selectedElemIdx >= 0 && selectedElemIdx < count) {
            UIElement *elem = elements[selectedElemIdx];
            if (elem != nullptr && elem->label != nullptr) {
                int len = (int)elem->label->rawText.size();
                int textW = GameRuntime::getStrRenderWidth(elem->label->fontId, elem->label->rawText, 0, len);
                int labelW = textW * scale;
                int labelH = GameRuntime::getFontHeight(elem->label->fontId) * scale;
                int labelX = centerX - labelW / 2;
                int labelY = titleMenuElementY(selectedElemIdx, count);
                grp->setClip(labelX, labelY, labelW, labelH);
                BounceGame::drawUIGraphics(this, 10, labelX, labelY, labelW, labelH);
                grp->setClip(0, 0, width, height);
            }
        }
        return;
    }
    int contentH = getLayoutVDim(2);
    int lytX, lytY;
    if (getAttribute(ANCHOR_CENTER) == 64) {
        lytX = ((GameRuntime::currentWidth - getLayoutHDim()) >> 1) +
               (GameRuntime::getScreenOrientationFromSoftkeys() == GameRuntime::SCREEN_ORIENTATION_RLANDSCAPE ? GameRuntime::getSoftkeyBarWidth() : 0);
    } else {
        lytX = getAttribute(OFFSET_LEFT) +
               (GameRuntime::getScreenOrientationFromSoftkeys() == GameRuntime::SCREEN_ORIENTATION_RLANDSCAPE ? GameRuntime::getSoftkeyBarWidth() : 0);
    }
    if (getAttribute(ANCHOR_CENTER) == 64) {
        bool isTopDialog = (uiID == SCENE_INFO_FIELD_MESSAGE || uiID == SCENE_MENU_PAUSE ||
                            uiID == SCENE_CONFIRM_RESTART_LEVEL || uiID == SCENE_CONFIRM_RETURN_LEVEL_SELECT ||
                            uiID == SCENE_CONFIRM_EXIT_LEVEL);
        if (isTopDialog) {
            // Center popup/dialog windows in the upper logical screen area (top DS screen).
            int topScreenLogicalHeight = FB_HEIGHT / 2;
            lytY = (topScreenLogicalHeight - getLayoutVDim(1)) >> 1;
            if (lytY < 8) lytY = 8;
        } else {
            lytY = ((GameRuntime::currentHeight - (GameRuntime::isScreenPortrait() ? GameRuntime::getSoftkeyBarHeight() : 0)) - getLayoutVDim(1)) >> 1;
        }
    } else {
        lytY = getAttribute(OFFSET_TOP) +
               (GameRuntime::getScreenOrientationFromSoftkeys() == GameRuntime::SCREEN_ORIENTATION_RPORTRAIT ? GameRuntime::getSoftkeyBarHeight() : 0);
    }
    int lytW = getLayoutHDim();
    int lytH = getLayoutVDim(1);

    if (BounceGame::drawUIGraphics(this, 1, lytX, lytY, lytW, lytH)) {
        grp->setColor((uint32_t)getAttribute(BACKGROUND_COLOR));
        grp->fillRect(lytX, lytY, lytW, lytH);
        grp->setColor((uint32_t)getAttribute(BORDER_COLOR));
        grp->drawRect(lytX, lytY, lytW - 1, lytH - 1);
    }
    if (contentH > 0) {
        grp->setClip(lytX, lytY, lytW, contentH);
        if (BounceGame::drawUIGraphics(this, 2, lytX, lytY, lytW, contentH)) {
            grp->setColor((uint32_t)getAttribute(20));
            grp->fillRect(lytX, lytY, lytW, contentH);
        }
        grp->setClip(lytX, lytY, lytW, contentH);
        if (BounceGame::drawUIGraphics(this, 3, lytX, lytY, lytW, contentH)) {
            grp->setClip(lytX, lytY, lytW, contentH);
            int sidePadding = getAttribute(TITLE_PADDING_SIDE);
            int titleImageWidth = titleImageId != -1 ? GameRuntime::getImageMapParam(titleImageId, 0) : 0;
            int titleTextWidth = titleLabel != nullptr ? titleLabel->textBlockWidth : 0;
            int titleMaxWidth = lytW - (sidePadding << 1);
            int i4 = getAttribute(TITLE_ALIGNMENT) != 8 ? titleMaxWidth - titleImageWidth : titleMaxWidth;
            if (titleImageId != -1) {
                int titleImageX;
                switch (getAttribute(TITLE_ALIGNMENT)) {
                    case 4: titleImageX = (titleMaxWidth - titleImageWidth) + sidePadding; break;
                    case 8: titleImageX = ((titleMaxWidth - titleImageWidth) >> 1) + sidePadding; break;
                    default: titleImageX = sidePadding; break;
                }
                GameRuntime::drawImageResAnchored(titleImageX + lytX, getAttribute(TITLE_PADDING_TOP) + lytY,
                                                  titleImageId, G_TOP | G_LEFT);
            }
            if (titleLabel != nullptr) {
                switch (getAttribute(TITLE_ALIGNMENT)) {
                    case 0: sidePadding += titleImageWidth; break;
                    case 4: sidePadding += (i4 - titleTextWidth > 0 ? i4 - titleTextWidth : 0); break;
                    case 8: {
                        int v = titleMaxWidth - titleTextWidth;
                        sidePadding += (v > 0 ? v : 0) >> 1;
                        break;
                    }
                    default: break;
                }
                int i5 = 0;
                if (lytW < GameRuntime::currentWidth) {
                    i5 = ((GameRuntime::currentWidth - lytW) -
                          (GameRuntime::isScreenLandscape() ? GameRuntime::getSoftkeyBarWidth() : 0)) >> 1;
                }
                grp->setClip(i5 + (sidePadding - 1), lytY - 1, i4 + 2, contentH + 2);
                titleLabel->draw((lytX + sidePadding) - titleXScroll,
                                 getAttribute(TITLE_PADDING_TOP) + lytY,
                                 getAttribute(FONT_TEXT_COLOR),
                                 getAttribute(FONT_SHADOW_COLOR));
            }
        }
    }
    if (getAttribute(SOFTKEY_BAR) == 16) {
        int softkeyBarHeight = GameRuntime::getSoftkeyBarHeight();
        int softkeyBarWidth = GameRuntime::getSoftkeyBarWidth();
        grp->setClip(0, 0, GameRuntime::currentWidth, GameRuntime::currentHeight);
        grp->setColor((uint32_t)getAttribute(SOFTKEY_BAR_COLOR));
        switch (GameRuntime::getScreenOrientationFromSoftkeys()) {
            case GameRuntime::SCREEN_ORIENTATION_RPORTRAIT:
                grp->fillRect(0, 0, GameRuntime::currentWidth, softkeyBarHeight); break;
            case GameRuntime::SCREEN_ORIENTATION_PORTRAIT:
                grp->fillRect(0, GameRuntime::currentHeight - softkeyBarHeight, GameRuntime::currentWidth, softkeyBarHeight); break;
            case GameRuntime::SCREEN_ORIENTATION_RLANDSCAPE:
                grp->fillRect(0, 0, softkeyBarWidth, GameRuntime::currentHeight); break;
            case GameRuntime::SCREEN_ORIENTATION_LANDSCAPE:
                grp->fillRect(GameRuntime::currentWidth - softkeyBarWidth, 0, GameRuntime::currentWidth, GameRuntime::currentHeight); break;
            default: break;
        }
    }
    grp->setClip(lytX, lytY + contentH, lytW, lytH - contentH);
    BounceGame::drawUIGraphics(this, 4, lytX, lytY + contentH, lytW, lytH - contentH);
    int contentX = lytX + getAttribute(MARGIN_LEFT);
    int contentY = lytY + contentH + getAttribute(MARGIN_TOP);
    int focusWidth = getFocusWidth();
    int focusHeight = getFocusHeight();
    int d2 = getTotalHeight();
    int b4 = getLayoutVDim(5);
    grp->setClip(contentX, contentY, focusWidth, b4);
    BounceGame::drawUIGraphics(this, 5, contentX, contentY, focusWidth, b4);
    grp->setClip(contentX, contentY, focusWidth, b4);
    if (focusStartY > 0) {
        grp->setClip(contentX, contentY, focusWidth, getLayoutVDim(6));
        if (BounceGame::drawUIGraphics(this, 6, contentX, contentY, focusWidth, getLayoutVDim(6))) {
            GameRuntime::drawImageRes(GameRuntime::getImageMapParam(151, 2) + contentX +
                                      ((focusWidth - GameRuntime::getImageMapParam(151, 0)) >> 1),
                                      GameRuntime::getImageMapParam(151, 3) + contentY, 151);
        }
    }
    int b5 = focusHeight < d2 ? contentY + getLayoutVDim(6) : contentY;
    if (focusStartY < d2 - focusHeight) {
        grp->setClip(contentX, b5 + focusHeight, focusWidth, getLayoutVDim(7));
        if (BounceGame::drawUIGraphics(this, 7, contentX, b5 + focusHeight, focusWidth, getLayoutVDim(7))) {
            GameRuntime::drawImageRes(GameRuntime::getImageMapParam(150, 2) + contentX +
                                      ((focusWidth - GameRuntime::getImageMapParam(150, 0)) >> 1),
                                      b5 + focusHeight + 1 + GameRuntime::getImageMapParam(150, 3), 150);
        }
    }
    int selectedIdx = selectedElemIdx;
    if (selectedIdx != -1 && selectedIdx < (int)elements.size() &&
        elements[selectedIdx]->getAttribute(UIElement::SELECTION_ARROWS) == 2048) {
        UIElement *selectedElem = elements[selectedIdx];
        int labelX = contentX + getElemXAnchor(selectedElem, focusWidth);
        int labelY = (getElemStartY(selectedIdx) + b5) - focusStartY;
        int labelW = selectedElem->getWidth();
        int labelH = selectedElem->getHeight();
        grp->setClip(labelX, labelY, labelW, labelH);
        if (BounceGame::drawUIGraphics(this, 9, labelX, labelY, labelW, labelH)) {
            grp->setColor((uint32_t)selectedElem->getAttribute(UIElement::SELECTION_BACKGROUND_COLOR));
            grp->fillRect(labelX, labelY, labelW, labelH);
            grp->setColor((uint32_t)selectedElem->getAttribute(UIElement::SELECTION_BORDER_COLOR));
            grp->drawRect(labelX, labelY, labelW - 1, labelH - 1);
        }
    }
    for (int titleImageX = 0; titleImageX < (int)elements.size(); ++titleImageX) {
        UIElement *elem = elements[titleImageX];
        int startY = getElemStartY(titleImageX);
        if (startY > focusStartY + focusHeight) break;
        int elemHeight = elem->getHeight();
        if (startY + elemHeight >= focusStartY) {
            int elemX = contentX + getElemXAnchor(elem, focusWidth);
            int elemY = b5 + startY - focusStartY;
            int elemWidth = elem->getWidth();
            grp->setClip(contentX, b5, focusWidth, focusHeight);
            int childClipTemp[4];
            if (GameRuntime::setChildClip(elemX, elemY, elemWidth, elemHeight, childClipTemp)) {
                if (BounceGame::drawUIGraphics(this, 8, elemX, elemY, elemWidth, elemHeight)) {
                    if (elem->label != nullptr) {
                        elem->label->draw(elemX + elem->getAttribute(UIElement::MARGIN_LEFT),
                                          elemY + elem->getAttribute(UIElement::MARGIN_TOP),
                                          elem->getColor(titleImageX == selectedElemIdx),
                                          elem->getAttribute(UIElement::FONT_SHADOW_COLOR));
                    }
                }
            }
        }
    }
    if (selectedIdx != -1 && selectedIdx < (int)elements.size() &&
        elements[selectedIdx]->getAttribute(UIElement::SELECTION_ARROWS) == 2048) {
        UIElement *elem = elements[selectedIdx];
        int x = contentX + getElemXAnchor(elem, focusWidth);
        int y = b5 + getElemStartY(selectedIdx) - focusStartY;
        grp->setClip(x, y, elem->getWidth(), elem->getHeight());
        BounceGame::drawUIGraphics(this, 10, x, y, elem->getWidth(), elem->getHeight());
    }
}
