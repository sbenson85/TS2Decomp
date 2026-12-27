#include <new>
#include "rz/ServiceGetters.h"
#include <string>

#include "ui/cGZWinBtn.h"

#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "ui/GZWinHelpers.h"

// cGZWinBtn (src/ui/cGZWinBtn.h). A body that calls another slot on its own object calls it virtually, as the
// original does, so a subclass's override (cTSWinBtn, cTSWinTextLabel) runs; a call to cGZWin's own body is qualified.

#pragma comment(linker, "/alternatename:_ts2_cGZWinBtn_vftable=??_7cGZWinBtn@@6BcIGZWinBtn@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinBtn_cGZWin_vftable=??_7cGZWinBtn@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_cGZWinBtn_Constructor=??0cGZWinBtn@@QAE@XZ")

namespace {

// Commands posted to the focus fallback window (WindowMessage::kCommand, the button's id, the new value).
constexpr uint32_t kNotifyToggled = 0x287259f6;
constexpr uint32_t kNotifyClicked = 0x287259f0;
constexpr uint32_t kNotifyOn = 0x287259f7;
constexpr uint32_t kNotifyPressed = 0x287259f8;
constexpr uint32_t kNotifyMouseOver = 0x287259f9;

constexpr uint32_t kDefaultFont = 0x68963c4c;
constexpr uint32_t kFallbackFont = 0x68963c54;
constexpr uint32_t kDefaultCheckImage = 0xe8963ef1;
constexpr uint32_t kShowTooltipMessage = 0x22c010d0; // to the message server; the request's address in mData1
constexpr uint32_t kHideTooltipMessage = 0x22c010d8; // the tooltip's id in mData1
constexpr uint32_t kSoundEventType = 1;
constexpr uint32_t kSoundEventIid = 0x5b523ba4;      // cIGZSndEventStd
constexpr uint32_t kKeyReturn = 0x0d;                // key codes (Win32 virtual keys)
constexpr uint32_t kKeySpace = 0x20;
constexpr uint32_t kWhite = 0xffffffff;              // the mouse-over frame
constexpr int32_t kNoLimit = 0x7fffffff;

// The control manager service (GetCachedServiceObjectB queries it): the UI's fonts, images and sound aliases.
cIGZWinCtrlMgr *ControlManager() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }

// The manager's tables hold their objects as cIGZUnknown.
cIGZFont *FindFont(cIGZWinCtrlMgr *manager, uint32_t id) { return static_cast<cIGZFont *>(manager->GetFont(id)); }
cIGZLegacyImage *FindImage(cIGZWinCtrlMgr *manager, uint32_t id)
{
    return static_cast<cIGZLegacyImage *>(manager->GetImage(id));
}

const cGZRect *AsRect(const int32_t *rect) { return reinterpret_cast<const cGZRect *>(rect); }

// The sound system (the sound probe's object).
cIGZSndSys *SoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

cGZWinBtn::cGZWinBtn()
{
    mButtonStyle |= kStyleSizeToFit | kStyleShiftPressed | kStyleTooltipFlag1 | kStyleTooltipFlag2; // 0x6a0
    cGZWinBtn::SetFlag(0x800, 0);
    cGZWin::SetBackgroundColorValue(0xffc0c0c0);
    for (int32_t &color : mColor) color = kUnsetColor;
    for (uint32_t &sound : mSound) sound = 0;
    mTooltipColor[0] = 0;
    mTooltipColor[2] = 0;
    mTooltipColor[1] = 0xffffe0;
}

cGZWinBtn::~cGZWinBtn() noexcept
{
    cGZWinBtn::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinBtn slots

bool cGZWinBtn::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinBtn::kIID) {
        *ppv = static_cast<cIGZWinBtn *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

bool cGZWinBtn::SetStyle(uint32_t mask, uint32_t on) { return SetStyleBits(mask, on); }
bool cGZWinBtn::SetOn() { return SetStyleBits(kStyleOn, 1); }
bool cGZWinBtn::SetOff() { return SetStyleBits(kStyleOn, 0); }
bool cGZWinBtn::IsOn() { return Style(kStyleOn); }
bool cGZWinBtn::SetOnState(uint32_t on) { return SetStyleBits(kStyleOn, on); }

bool cGZWinBtn::SetImage(uint32_t type, cIGZLegacyImage *image, const int32_t *rect)
{
    if (type == 0) return false;
    mType = type;
    int32_t states;
    switch (type) {
    case 1:
        mImageMode = 0;
        return true;
    case 2:
    case 3:
        mImageMode = 1;
        states = 4;
        break;
    case 4:
        mImageMode = 2;
        SetStyle(kStyleShiftPressed, 0);
        states = 8;
        break;
    default:
        return false;
    }
    if (image != mImage.Get()) mImage.Assign(image);
    if (rect) {
        mImageRect[0] = rect[0];
        mImageRect[1] = rect[1];
        mImageRect[2] = (rect[2] - rect[0]) / states + rect[0];
        mImageRect[3] = rect[3];
    } else {
        if (!image) {
            mImageMode = 0;
            return false;
        }
        mImageRect[0] = 0;
        mImageRect[1] = 0;
        mImageRect[2] = static_cast<int32_t>(static_cast<uint32_t>(image->GetWidth()) / static_cast<uint32_t>(states));
        mImageRect[3] = image->GetHeight();
    }
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    return Layout(width, height);
}

bool cGZWinBtn::SetType(uint32_t type)
{
    int32_t rect[4] = {mImageRect[0], mImageRect[1], mImageRect[2], mImageRect[3]};
    int32_t states = 1;
    if (mType == 2 || mType == 3) states = 4;
    else if (mType == 4) states = 8;
    rect[2] = (rect[2] - rect[0]) * states + rect[0];
    SetImage(type, mImage.Get(), rect);
    Invalidate();
    return true;
}

int32_t cGZWinBtn::GetImageWidth() { return mImageRect[2] - mImageRect[0]; }
int32_t cGZWinBtn::GetImageHeight() { return mImageRect[3] - mImageRect[1]; }

bool cGZWinBtn::GetImageRect(int32_t *rect)
{
    rect[0] = mImageRect[0];
    rect[1] = mImageRect[1];
    rect[2] = mImageRect[2];
    rect[3] = mImageRect[3];
    return true;
}

bool cGZWinBtn::SetImageResource(cIGZLegacyImage *image)
{
    SetImage(mType, image, nullptr);
    Invalidate();
    return true;
}

bool cGZWinBtn::GetImage(cIGZLegacyImage **image)
{
    *image = mImage.Get();
    return true;
}

bool cGZWinBtn::SetFont(cIGZFont *font)
{
    if (mFont.Get() != font) {
        mFont.Assign(font);
        if (mFont) {
            const int32_t first = static_cast<int32_t>(mFont->GetColour());
            const int32_t second = static_cast<int32_t>(mFont->GetShadowColour());
            for (int i = 0; i < 6; i += 2) {
                if (mColor[i] == kUnsetColor) mColor[i] = first;
                if (mColor[i + 1] == kUnsetColor) mColor[i + 1] = second;
            }
        }
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        Layout(width, height);
    }
    return true;
}

bool cGZWinBtn::SetFontID(uint32_t id)
{
    mFontID = id;
    if (IsActivated() || mFont) {
        const uint32_t wanted = mFontID ? mFontID : kDefaultFont;
        SetFont(FindFont(ControlManager(), wanted));
    }
    return true;
}

bool cGZWinBtn::GetFontID(uint32_t *id)
{
    const uint32_t current = mFontID;
    if (current) *id = current;
    return current != 0;
}

bool cGZWinBtn::SetColorRGB(uint32_t index, uint32_t rgb)
{
    const int32_t color = static_cast<int32_t>(ColorFromRGB(rgb));
    if (mColor[index] != color) {
        mColor[index] = color;
        Invalidate();
    }
    return true;
}

bool cGZWinBtn::SetColor(uint32_t index, int32_t color)
{
    if (mColor[index] != color) {
        mColor[index] = color;
        Invalidate();
    }
    return true;
}

bool cGZWinBtn::GetColorRGB(uint32_t index, uint32_t *rgb)
{
    const int32_t color = mColor[index];
    if (color != kUnsetColor) *rgb = ColorToRGB(static_cast<uint32_t>(color));
    return color != kUnsetColor;
}

bool cGZWinBtn::GetColor(uint32_t index, int32_t *color)
{
    const int32_t current = mColor[index];
    if (current != kUnsetColor) *color = current;
    return current != kUnsetColor;
}

bool cGZWinBtn::ResetColor(uint32_t index)
{
    SetColor(index, kUnsetColor);
    return true;
}

bool cGZWinBtn::SetAlignment(uint32_t alignment)
{
    mAlignment = alignment;
    if (alignment == 0) mTextFormat = 1;
    else if (alignment == 1) mTextFormat = 0;
    else if (alignment == 2) mTextFormat = 2;
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    Layout(width, height);
    return true;
}

bool cGZWinBtn::GetAlignment(uint32_t *alignment)
{
    *alignment = mAlignment;
    return true;
}

bool cGZWinBtn::SetMargins(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom)
{
    mMargin[0] = left;
    mMargin[1] = top;
    mMargin[2] = right;
    mMargin[3] = bottom;
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    Layout(width, height);
    return true;
}

bool cGZWinBtn::SetMargins2(uint32_t horizontal, uint32_t vertical)
{
    return SetMargins(static_cast<uint8_t>(horizontal), static_cast<uint8_t>(vertical), static_cast<uint8_t>(horizontal),
                      static_cast<uint8_t>(vertical));
}

bool cGZWinBtn::GetMargins(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom)
{
    *left = mMargin[0];
    *top = mMargin[1];
    *bottom = mMargin[3];
    *right = mMargin[2];
    return true;
}

bool cGZWinBtn::GetMargins2(uint32_t *left, uint32_t *top)
{
    *left = mMargin[0];
    *top = mMargin[1];
    return true;
}

bool cGZWinBtn::SizeToFit()
{
    int32_t limits[4];
    if (!GetSizeLimits(limits)) return false;
    if (limits[0] != 0 || limits[1] != 0) SetSize(limits[0], limits[1]);
    return true;
}

bool cGZWinBtn::GetSizeLimits(int32_t *limits)
{
    const int32_t imageWidth = mImageRect[2] - mImageRect[0];
    const int32_t imageHeight = mImageRect[3] - mImageRect[1];
    const int32_t textWidth = mTextWidth;
    const int32_t captionWidth = textWidth + mMargin[2] + mMargin[0];
    const int32_t captionHeight = mMargin[3] + mMargin[1] + mTextHeight;
    const int32_t *area = mLocalArea;
    int32_t width = imageWidth;
    int32_t height = imageHeight;
    switch (mType) {
    case 1:
        limits[0] = captionWidth;
        limits[1] = captionHeight;
        limits[2] = kNoLimit;
        limits[3] = kNoLimit;
        return true;
    case 2:
    case 3:
        if (Style(kStyleCaption)) {
            if (Style(kStyleWrap)) {
                limits[0] = area[2] - area[0];
            } else {
                limits[0] = captionWidth;
                if (captionWidth < imageWidth) limits[0] = imageWidth;
            }
            limits[1] = captionHeight;
            if (captionHeight < imageHeight) limits[1] = imageHeight;
        } else {
            limits[0] = imageWidth;
            limits[1] = imageHeight;
        }
        limits[2] = kNoLimit;
        limits[3] = kNoLimit;
        return true;
    case 4:
        if (Style(kStyleCaption)) {
            limits[2] = kNoLimit;
            if (height < captionHeight) height = captionHeight;
            limits[0] = captionWidth - mImageRect[0] + mImageRect[2];
            limits[1] = height;
        } else {
            limits[0] = width;
            height = mImageRect[3] - mImageRect[1];
            limits[1] = height;
            limits[2] = width > 0 ? width : kNoLimit;
        }
        limits[3] = height > 0 ? height : kNoLimit;
        return true;
    default:
        if (mImage) {
            limits[0] = width;
            height = mImageRect[3] - mImageRect[1];
            limits[1] = height;
            if (Style(kStyleCaption)) {
                if (width < textWidth) {
                    limits[0] = textWidth;
                    width = textWidth;
                }
                if (height < mTextHeight) {
                    limits[1] = mTextHeight;
                    height = mTextHeight;
                }
            }
        } else {
            if (Style(kStyleCaption)) {
                width = textWidth;
                limits[0] = width;
                height = mTextHeight;
            } else {
                width = area[2] - area[0];
                limits[0] = width;
                height = area[3] - area[1];
            }
            limits[1] = height;
        }
        limits[2] = width > 0 ? width : kNoLimit;
        limits[3] = height > 0 ? height : kNoLimit;
        return true;
    }
}

bool cGZWinBtn::SetTooltip(const cIGZString *text)
{
    if (text->Strlen() == 0) {
        SetStyle(kStyleTooltip, 0);
        ClearTooltip();
    } else {
        mTooltip.Copy(*text);
        SetStyle(kStyleTooltip, 1);
    }
    return true;
}

bool cGZWinBtn::GetTooltip(cIGZString *text)
{
    text->Copy(mTooltip);
    return true;
}

bool cGZWinBtn::ClearTooltip()
{
    HideTooltip();
    mTooltip.mString.erase(0);
    return true;
}

bool cGZWinBtn::SetTooltipFlags(uint32_t flags)
{
    mTooltipFlags = flags;
    return true;
}

bool cGZWinBtn::GetTooltipFlags(uint32_t *flags)
{
    *flags = mTooltipFlags;
    return true;
}

bool cGZWinBtn::SetTooltipOffset(int16_t x, int16_t y)
{
    mTooltipX = x;
    mTooltipY = y;
    return true;
}

bool cGZWinBtn::GetTooltipOffset(int32_t *x, int32_t *y)
{
    *x = mTooltipX;
    *y = mTooltipY;
    return true;
}

bool cGZWinBtn::SetTooltipColor(uint32_t index, uint8_t r, uint8_t g, uint8_t b)
{
    mTooltipColor[index] = static_cast<uint32_t>(r) << 16 | static_cast<uint32_t>(g) << 8 | b;
    return true;
}

bool cGZWinBtn::GetTooltipColor(uint32_t index, uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = static_cast<uint8_t>(mTooltipColor[index] >> 16);
    *g = static_cast<uint8_t>(mTooltipColor[index] >> 8);
    *b = static_cast<uint8_t>(mTooltipColor[index]);
    return true;
}

bool cGZWinBtn::Flash(int32_t count, uint32_t interval)
{
    if (mTimer.IsActive()) mTimer.Stop();
    mFlashCount = count;
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    Layout(width, height);
    mTimer.SetCallback(&FlashTick, this);
    return mTimer.StartRepeating(interval, nullptr);
}

bool cGZWinBtn::SetSound(uint32_t index, uint32_t sound)
{
    mSound[index] = sound;
    return true;
}

uint32_t cGZWinBtn::GetSound(uint32_t index) { return mSound[index]; }
uint32_t cGZWinBtn::SetButtonID(uint32_t id) { return mID = id; }
uint32_t cGZWinBtn::GetButtonID() { return mID; }

bool cGZWinBtn::SetCaption(const cIGZString *caption)
{
    cGZWin::SetCaption(caption);
    if (caption->Strlen() != 0) {
        SetStyle(kStyleCaption, 1);
        UpdateTextExtent();
    } else {
        SetStyle(kStyleCaption, 0);
    }
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    return Layout(width, height);
}

cIGZString *cGZWinBtn::GetButtonCaption() { return &mCaption; }

bool cGZWinBtn::NotifyToggled()
{
    const uint32_t on = Style(kStyleOn);
    const uint32_t id = GetButtonID();
    PostWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyToggled, id, on);
    return true;
}

bool cGZWinBtn::NotifyClicked()
{
    const uint32_t id = GetButtonID();
    PostWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyClicked, id, 0);
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Non-virtual members

bool cGZWinBtn::SetStyleBits(uint32_t mask, uint32_t on)
{
    const uint8_t set = static_cast<uint8_t>(on);
    const uint32_t old = mButtonStyle;
    const uint32_t now = set ? old | mask : old & ~mask;
    if (now == old) return true;
    mButtonStyle = now;
    uint32_t message;
    switch (mask) {
    case kStyleOn: message = kNotifyOn; break;
    case kStylePressed: message = kNotifyPressed; break;
    case kStyleMouseOver: message = kNotifyMouseOver; break;
    case kStyleCaption:
    case kStyleSizeToFit:
    case kStyleWrap: message = 0; break;
    case kStyleRedraw:
        Invalidate();
        return true;
    default: return true;
    }
    if (message) PostWindowMessage(FocusFallback(), WindowMessage::kCommand, message, GetButtonID(), set);
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    Layout(width, height);
    return true;
}

bool cGZWinBtn::HideTooltip()
{
    if (cIGZMessageServer *server = GetMessageServer()) {
        cGZMessage message{kHideTooltipMessage, mTooltipID, nullptr, 0};
        server->MessageSend(&message);
    }
    return true;
}

bool cGZWinBtn::Layout(int32_t width, int32_t height)
{
    Invalidate();
    UpdateTextExtent();
    const int32_t imageWidth = mImageRect[2] - mImageRect[0];
    const int32_t imageHeight = mImageRect[3] - mImageRect[1];
    const bool lit = (mFlashCount & 1) != 0;
    int32_t text[4];
    switch (mImageMode) {
    case 0:
        if (!Style(kStyleCaption)) return true;
        text[3] = GetHeight() - mMargin[3];
        text[2] = GetWidth() - mMargin[2];
        text[0] = mMargin[0];
        text[1] = mMargin[1];
        PlaceText(text);
        return true;
    case 1:
        // Four states side by side: normal, disabled... (the frame by the state).
        mImageX = mImageRect[0];
        if (mType == 2) {
            if (IsFlagSet(kFlagEnabled)) {
                if (lit) mImageX += imageWidth * 3;
                else if (Style(kStylePressed)) mImageX += imageWidth * 2;
                else if (Style(kStyleMouseOver)) mImageX += imageWidth * 3;
                else mImageX += imageWidth;
            }
        } else if (IsFlagSet(kFlagEnabled)) {
            if (lit) mImageX += imageWidth * 3;
            else if (Style(kStylePressed) || Style(kStyleOn)) mImageX += imageWidth * 2;
            else if (Style(kStyleMouseOver)) mImageX += imageWidth * 3;
            else mImageX += imageWidth;
        }
        mImageOffsetX = 0;
        mImageOffsetY = 0;
        if (!Style(kStyleCaption)) return true;
        text[0] = mMargin[0];
        text[1] = mMargin[1];
        text[2] = width - mMargin[2];
        text[3] = height - mMargin[3];
        PlaceText(text);
        return true;
    case 2: {
        // Eight states: off and on for each of normal, lit / mouse over, pressed and disabled.
        mImageX = mImageRect[0];
        int32_t frame;
        if (!IsFlagSet(kFlagEnabled)) frame = Style(kStyleOn) ? 6 : 7;
        else if (lit) frame = Style(kStyleOn) ? 2 : 3;
        else if (Style(kStylePressed)) frame = Style(kStyleOn) ? 4 : 5;
        else if (Style(kStyleMouseOver)) frame = Style(kStyleOn) ? 2 : 3;
        else frame = Style(kStyleOn) ? 0 : 1;
        mImageX += imageWidth * frame;
        break;
    }
    case 3:
        mImageX = mImageRect[0];
        if (IsFlagSet(kFlagEnabled)) {
            if (lit) mImageX += imageWidth;
            else if (Style(kStylePressed)) mImageX += imageWidth * 2;
            else mImageX += imageWidth;
        }
        mImageOffsetX = 0;
        mImageOffsetY = (height - imageHeight) / 2;
        if (!Style(kStyleCaption)) return true;
        text[3] = GetHeight() - mMargin[3];
        text[2] = GetWidth() - mMargin[2];
        text[0] = mMargin[0];
        text[1] = mMargin[1];
        PlaceText(text);
        return true;
    case 4:
        mImageX = mImageRect[0];
        if (IsFlagSet(kFlagEnabled)) {
            if (Style(kStylePressed)) mImageX += imageWidth * 2;
            else if (Style(kStyleOn)) mImageX += imageWidth * 3;
            else mImageX += imageWidth;
        }
        break;
    default:
        return false;
    }
    // Modes 2 and 4: the image beside the caption, by the alignment.
    switch (mAlignment) {
    case 0:
    case 2:
        mImageOffsetX = 0;
        mImageOffsetY = (height - imageHeight) / 2;
        if (!Style(kStyleCaption)) return true;
        text[0] = mMargin[0] + imageWidth;
        break;
    case 1:
        mImageOffsetX = width - imageWidth;
        mImageOffsetY = (height - imageHeight) / 2;
        if (!Style(kStyleCaption)) return true;
        text[0] = mMargin[0];
        break;
    default:
        return false;
    }
    text[1] = mMargin[1];
    text[2] = mTextWidth + text[0];
    text[3] = mTextHeight + text[1];
    PlaceText(text);
    return true;
}

void cGZWinBtn::PlayEffect(uint32_t index)
{
    if (mSound[index] == 0) return;
    cIGZSndSys *sounds = SoundSystem();
    if (!sounds) return;
    cIGZUnknown *event = nullptr;
    if (sounds->CreateEvent(kSoundEventType, kSoundEventIid, reinterpret_cast<void **>(&event), mSound[index], 0, 0, 0))
        sounds->QueueEvent(event);
    if (event) event->Release();
}

void cGZWinBtn::ToggleOnClick()
{
    PlayEffect(2);
    SetStyleBits(kStyleOn, !Style(kStyleOn));
    NotifyToggled();
}

bool cGZWinBtn::ShowTooltip()
{
    if (!Style(kStyleTooltip) || mTooltip.mString.size() == 0) return false;
    GZWinTooltipRequest request;
    request.text = &mTooltip;
    uint32_t flags = request.flags;
    if (Style(kStyleTooltipFlag1)) flags |= kTooltipFlag1;
    if (Style(kStyleTooltipFlag2)) flags |= kTooltipFlag2;
    flags |= mTooltipFlags;
    request.flags = flags;
    if (flags & kTooltipAtOffset) {
        // At the offset in the window, not over its area.
        int32_t x = mTooltipX;
        int32_t y = mTooltipY;
        AddOffset(&x, &y);
        request.area[0] = x;
        request.area[1] = y;
        request.area[2] = x;
        request.area[3] = y;
    } else {
        request.area[0] = mScreenArea[0];
        request.area[1] = mScreenArea[1];
        request.area[2] = mScreenArea[2];
        request.area[3] = mScreenArea[3];
    }
    request.color[0] = mTooltipColor[0];
    request.color[1] = mTooltipColor[1];
    request.color[2] = mTooltipColor[2];
    if (cIGZMessageServer *server = GetMessageServer()) {
        cGZMessage message{};
        message.mId = kShowTooltipMessage;
        message.mData1Ptr = &request;
        server->MessageSend(&message);
    }
    mTooltipID = request.id;
    return true;
}

void cGZWinBtn::UpdateTextExtent()
{
    if (!mFont) {
        if (cIGZWinCtrlMgr *manager = ControlManager()) {
            if (mFontID) mFont.Assign(FindFont(manager, mFontID));
            if (!mFont) {
                mFont.Assign(FindFont(manager, kFallbackFont));
                if (!mFont) mFont.Assign(FindFont(manager, kDefaultFont));
            }
        }
    }
    cIGZFont *font = mFont.Get();
    if (!font || !Style(kStyleCaption)) {
        mTextWidth = 0;
        mTextHeight = 0;
        return;
    }
    const cIGZString *caption = &mCaption;
    if (Style(kStyleWrap)) {
        int32_t available = GetWidth() - mMargin[2] - mMargin[0];
        if (mType == 4) available -= mImageRect[2] - mImageRect[0];
        uint8_t truncated;
        uint32_t length = caption->Strlen();
        const char *data = caption->Data();
        const int32_t lines = static_cast<int32_t>(
            font->WrapLines(data, length, static_cast<uint32_t>(available), 0, &truncated));
        const uint32_t lineHeight = static_cast<uint32_t>(font->GetLineSpacing());
        const uint16_t height = static_cast<uint16_t>(lineHeight * static_cast<uint32_t>(lines));
        mTextHeight = static_cast<int16_t>(height);
        uint16_t width;
        length = caption->Strlen();
        data = caption->Data();
        if (lines == 1) {
            cGZRect extent;
            font->GetExtent(data, length, &extent);
            width = static_cast<uint16_t>(extent.right - extent.left);
        } else {
            width = static_cast<uint16_t>(
                font->WidthForLines(data, length, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(height)))));
        }
        mTextWidth = static_cast<int16_t>(width);
    } else {
        cGZRect extent;
        const uint32_t length = caption->Strlen();
        const char *data = caption->Data();
        font->GetExtent(data, length, &extent);
        mTextHeight = static_cast<int16_t>(extent.bottom - extent.top);
        mTextWidth = static_cast<int16_t>(extent.right - extent.left);
    }
}

void cGZWinBtn::PlaceText(const int32_t *rect)
{
    switch (mAlignment) {
    case 0:
        mTextX = static_cast<int16_t>((rect[2] - mTextWidth - rect[0]) / 2 + rect[0]);
        break;
    case 1:
        mTextX = static_cast<int16_t>(rect[0]);
        break;
    case 2:
        mTextX = static_cast<int16_t>(rect[2] - mTextWidth);
        break;
    default:
        mTextX = 0;
        mTextY = 0;
        return;
    }
    mTextY = static_cast<int16_t>((rect[3] - mTextHeight - rect[1]) / 2 + rect[1]);
}

bool cGZWinBtn::DrawImage()
{
    const int32_t imageWidth = mImageRect[2] - mImageRect[0];
    const int32_t imageHeight = mImageRect[3] - mImageRect[1];
    const int32_t source[4] = {mImageX, mImageRect[1], mImageX + imageWidth, mImageRect[3]};
    const int32_t *area = mLocalArea;
    cIGZDrawContext *context = mDrawContext;
    const bool stretch = !Style(kStyleSizeToFit) || Style(kStyleCaption);
    if (stretch && area[2] - area[0] != imageWidth && mType != 4) {
        // Nine-slice: the corner cell is a third of the state's image.
        int32_t corner[4];
        corner[0] = mImageX;
        corner[2] = imageWidth / 3 + mImageX;
        corner[1] = mImageRect[1];
        corner[3] = imageHeight / 3 + mImageRect[1];
        GZWinDraw9SliceImage(context, mImage.Get(), AsRect(corner), AsRect(area), true);
        return true;
    }
    int32_t target[4];
    target[0] = mImageOffsetX + area[0];
    target[1] = mImageOffsetY + area[1];
    target[2] = target[0] + imageWidth;
    target[3] = target[1] + imageHeight;
    context->DrawTextureStretched(mImage.Get(), AsRect(source), AsRect(target));
    return true;
}

bool cGZWinBtn::DrawBevel()
{
    if (Style(kStyleNoBevel)) return false;
    uint8_t raised = 1;
    switch (mType) {
    case 2: raised = !Style(kStylePressed); break;
    case 3:
    case 4: raised = !(Style(kStylePressed) || Style(kStyleOn)); break;
    default: break;
    }
    // The original pushes two arguments (raised, 1) to slot 141, which takes none.
    const uint32_t color = GetBackgroundColorRaw();
    GZWinDrawBevel(mDrawContext, mLocalArea, color, raised);
    if (Style(kStyleMouseOver)) {
        const int32_t inner[4] = {mLocalArea[0] + 1, mLocalArea[1] + 1, mLocalArea[2] - 1, mLocalArea[3] - 1};
        GZWinDrawFrame(mDrawContext, inner, kWhite, 1);
    }
    return true;
}

void cGZWinBtn::DrawCaption()
{
    if (!Style(kStyleCaption) || !mFont) return;
    uint32_t first;
    uint32_t second;
    if (IsFlagSet(kFlagEnabled)) {
        const int32_t pair = Style(kStyleMouseOver) ? 2 : 0;
        first = static_cast<uint32_t>(mColor[pair]);
        second = static_cast<uint32_t>(mColor[pair + 1]);
    } else {
        first = static_cast<uint32_t>(mColor[4]);
        second = static_cast<uint32_t>(mColor[5]);
    }
    const int32_t shift = Style(kStyleShiftPressed) && Style(kStylePressed) ? 1 : 0;
    const std::string &caption = mCaption.mString;
    const char *text = caption.data();
    const uint32_t length = static_cast<uint32_t>(caption.size());
    cIGZBuffer *buffer = mTargetBuffer;
    const int32_t *area = mLocalArea;
    if (Style(kStyleWrap)) {
        int32_t box[4];
        const int32_t width = GetWidth();
        box[0] = mMargin[0] + shift;
        box[2] = width - mMargin[2] + shift;
        int32_t top = mTextY + shift;
        box[3] = mTextY + (mTextHeight + shift);
        if (top < area[1]) top = area[1];
        box[1] = top;
        mFont->DrawBox(buffer, AsRect(box), text, length, mTextFormat, first, second, AsRect(area), nullptr);
    } else {
        const int32_t x = mTextX + shift + area[0];
        const int32_t y = mTextY + area[1] + shift;
        mFont->DrawText(buffer, x, y, text, length, first, second, AsRect(area), nullptr);
    }
}

void __cdecl cGZWinBtn::FlashTick(void *data)
{
    cIGZWinMgr *manager = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    cIGZWin *window = static_cast<cGZWinBtn *>(data)->GetWindow();
    manager->PostWinMessage(window, kTimerMessage, 0, 0, 0);
}

// ---------------------------------------------------------------------------------------------------------
// cGZWin slots

bool cGZWinBtn::DoMessage(cGZMessage *message)
{
    if (message->mId != kTimerMessage) return cGZWin::DoMessage(message);
    // The original takes the height from slot 50 of the button face's table, called on the window face: on that face's
    // table, slot 50 is GetHeight.
    const int32_t height = GetHeight();
    const int32_t width = GetWidth();
    Layout(width, height);
    int32_t count = mFlashCount;
    if (count != 0) {
        int32_t next = -1;
        if (count == -1) count = -2;
        if (count != -2) next = count - 1;
        mFlashCount = next;
    } else if (mTimer.IsActive()) {
        mTimer.Stop();
    }
    return true;
}

bool cGZWinBtn::Activate()
{
    if (IsActivated()) return true;
    cGZWin::Activate();
    cIGZWinCtrlMgr *manager = ControlManager();
    if (Style(kStyleCaption) && !mFont && manager) SetFont(FindFont(manager, mFontID ? mFontID : kDefaultFont));
    if (mType == 0) {
        cIGZLegacyImage *image = manager ? FindImage(manager, kDefaultCheckImage) : nullptr;
        if (image) SetImage(2, image, image->GetRect());
        else SetImage(2, nullptr, nullptr);
    }
    if (Style(kStyleSizeToFit)) SizeToFit();
    if (manager) {
        for (uint32_t i = 0; i < 3; ++i) {
            if (mSound[i] == 0) SetSound(i, manager->GetSoundAlias(i));
        }
    }
    return true;
}

bool cGZWinBtn::Teardown()
{
    if (!IsActivated()) return true;
    if (mTimer.IsActive()) mTimer.Stop();
    HideTooltip();
    Hide();
    mImage.Assign(nullptr);
    mFont.Assign(nullptr);
    cGZWin::Teardown();
    return true;
}

void cGZWinBtn::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const int32_t dx = static_cast<int32_t>(static_cast<uint32_t>(right) - static_cast<uint32_t>(left));
    const int32_t dy = static_cast<int32_t>(static_cast<uint32_t>(bottom) - static_cast<uint32_t>(top));
    const int32_t width = dx >= 0 ? dx : 0;
    const int32_t height = dy >= 0 ? dy : 0;
    cGZWin::SetArea(left, top, width + left, height + top);
    Layout(width, height);
}

uint32_t cGZWinBtn::SetFlag(uint32_t mask, uint32_t value)
{
    const uint32_t before = mFlags;
    const uint32_t result = cGZWin::SetFlag(mask, value);
    if (before != mFlags && mask == kFlagEnabled) {
        // As DoMessage: the original's "slot 50 of the button face" on the window face is GetHeight.
        const int32_t height = GetHeight();
        const int32_t width = GetWidth();
        Layout(width, height);
        Invalidate();
    }
    return result;
}

void cGZWinBtn::SetKey(uint32_t key)
{
    mKey = key;
    SetCaption(GetButtonCaption());
}

bool cGZWinBtn::Draw()
{
    if (mImage) DrawImage();
    else DrawBevel();
    if (Style(kStyleCaption)) DrawCaption();
    return true;
}

bool cGZWinBtn::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    if (key == kKeyReturn) {
        NotifyToggled();
        return true;
    }
    if (key != kKeySpace) return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
    // Space presses the button as the left mouse button does.
    if (!Style(kStyleKeyHeld)) {
        SetStyleBits(kStyleKeyHeld, 1);
        SendWindowMessage(Self(), WindowMessage::kMouseDown, 1, 1, modifiers);
    }
    return true;
}

bool cGZWinBtn::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    if (key != kKeySpace) return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
    SetStyleBits(kStyleKeyHeld, 0);
    return SendWindowMessage(Self(), WindowMessage::kMouseUp, 1, 1, modifiers);
}

bool cGZWinBtn::OnMouseDown(int32_t, int32_t, uint32_t)
{
    if (Style(kStylePressed)) return true;
    PlayEffect(0);
    cGZWin::SetCapture();
    HideTooltip();
    SetStyleBits(kStylePressed, 1);
    if (Style(kStyleToggleOnPress) && !Style(kStyleToggles)) ToggleOnClick();
    Invalidate();
    return true;
}

bool cGZWinBtn::OnMouseDownR(int32_t, int32_t, uint32_t)
{
    if (Style(kStylePressed)) return true;
    PlayEffect(0);
    cGZWin::SetCapture();
    HideTooltip();
    SetStyleBits(kStylePressed, 1);
    if (Style(kStyleToggleOnPress)) {
        if (Style(kStyleToggles)) ToggleOnClick();
        else NotifyClicked();
    }
    Invalidate();
    return true;
}

bool cGZWinBtn::OnMouseUp(int32_t x, int32_t y, uint32_t)
{
    const bool pressed = Style(kStylePressed);
    if (pressed) {
        PlayEffect(1);
        SetStyleBits(kStylePressed, 0);
    }
    if (HasCapture()) {
        if (!Style(kStyleToggleOnPress) && ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) && pressed)
            ToggleOnClick();
        ReleaseCapture();
    }
    if (pressed) Invalidate();
    return true;
}

bool cGZWinBtn::OnMouseUpR(int32_t x, int32_t y, uint32_t)
{
    const bool pressed = Style(kStylePressed);
    if (pressed) {
        PlayEffect(1);
        SetStyleBits(kStylePressed, 0);
    }
    if (HasCapture()) {
        if (!Style(kStyleToggleOnPress) && ContainsPoint(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) &&
            pressed) {
            if (Style(kStyleToggles)) ToggleOnClick();
            else NotifyClicked();
        }
        ReleaseCapture();
    }
    if (pressed) Invalidate();
    return true;
}

bool cGZWinBtn::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    if (!Style(kStyleTracking) || !HasCapture()) return true;
    const uint32_t px = static_cast<uint32_t>(x);
    const uint32_t py = static_cast<uint32_t>(y);
    if (Style(kStylePressed)) {
        if (!ContainsPoint(px, py)) SetStyleBits(kStylePressed, 0);
    } else if (ContainsPoint(px, py)) {
        SetStyleBits(kStylePressed, 1);
    }
    return true;
}

bool cGZWinBtn::OnCaptureChanged(ifaces::cIGZWin *, ifaces::cIGZWin *newCapture)
{
    if (newCapture != Self()) {
        SetStyleBits(kStyleMouseOver, 0);
        SetStyleBits(kStylePressed, 0);
        HideTooltip();
    }
    return true;
}

bool cGZWinBtn::OnMouseEnter(uint32_t)
{
    if (!Style(kStylePressed)) {
        SetStyleBits(kStyleMouseOver, 1);
        ShowTooltip();
    }
    return true;
}

bool cGZWinBtn::OnMouseExit(uint32_t)
{
    SetStyleBits(kStyleMouseOver, 0);
    HideTooltip();
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Hook entry points

cGZWinBtn *__fastcall cGZWinBtnAdapters::Construct(void *memory, void *) { return ::new (memory) cGZWinBtn; }

void __fastcall cGZWinBtnAdapters::Destruct(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinBtn::~cGZWinBtn();
}

cGZWinBtn *__fastcall cGZWinBtnAdapters::DeletingDestructor(cGZWinBtn *self, void *, uint32_t flags)
{
    self->cGZWinBtn::~cGZWinBtn();
    if (flags & 1u) ::operator delete(self, sizeof(cGZWinBtn));
    return self;
}

namespace {
cGZWinBtn *Btn(cGZWin *face) { return static_cast<cGZWinBtn *>(face); }
} // namespace

bool __fastcall cGZWinBtnAdapters::QueryInterface(cGZWinBtn *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::QueryInterface(riid, ppv);
}

bool __fastcall cGZWinBtnAdapters::IsStyleSet(cGZWinBtn *self, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::IsStyleSet(mask);
}

bool __fastcall cGZWinBtnAdapters::SetStyle(cGZWinBtn *self, void *, uint32_t mask, uint32_t on)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetStyle(mask, on);
}

bool __fastcall cGZWinBtnAdapters::SetOn(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetOn();
}

bool __fastcall cGZWinBtnAdapters::SetOff(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetOff();
}

bool __fastcall cGZWinBtnAdapters::IsOn(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::IsOn();
}

bool __fastcall cGZWinBtnAdapters::SetOnState(cGZWinBtn *self, void *, uint32_t on)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetOnState(on);
}

bool __fastcall cGZWinBtnAdapters::SetImage(cGZWinBtn *self, void *, uint32_t type, cIGZLegacyImage *image, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetImage(type, image, rect);
}

bool __fastcall cGZWinBtnAdapters::SetType(cGZWinBtn *self, void *, uint32_t type)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetType(type);
}

int32_t __fastcall cGZWinBtnAdapters::GetImageWidth(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetImageWidth();
}

int32_t __fastcall cGZWinBtnAdapters::GetImageHeight(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetImageHeight();
}

bool __fastcall cGZWinBtnAdapters::GetImageRect(cGZWinBtn *self, void *, int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetImageRect(rect);
}

bool __fastcall cGZWinBtnAdapters::SetImageResource(cGZWinBtn *self, void *, cIGZLegacyImage *image)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetImageResource(image);
}

bool __fastcall cGZWinBtnAdapters::GetImage(cGZWinBtn *self, void *, cIGZLegacyImage **image)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetImage(image);
}

bool __fastcall cGZWinBtnAdapters::SetFont(cGZWinBtn *self, void *, cIGZFont *font)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetFont(font);
}

bool __fastcall cGZWinBtnAdapters::SetFontID(cGZWinBtn *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetFontID(id);
}

bool __fastcall cGZWinBtnAdapters::GetFontID(cGZWinBtn *self, void *, uint32_t *id)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetFontID(id);
}

bool __fastcall cGZWinBtnAdapters::SetColorRGB(cGZWinBtn *self, void *, uint32_t index, uint32_t rgb)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetColorRGB(index, rgb);
}

bool __fastcall cGZWinBtnAdapters::SetColor(cGZWinBtn *self, void *, uint32_t index, int32_t color)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetColor(index, color);
}

bool __fastcall cGZWinBtnAdapters::GetColorRGB(cGZWinBtn *self, void *, uint32_t index, uint32_t *rgb)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetColorRGB(index, rgb);
}

bool __fastcall cGZWinBtnAdapters::GetColor(cGZWinBtn *self, void *, uint32_t index, int32_t *color)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetColor(index, color);
}

bool __fastcall cGZWinBtnAdapters::ResetColor(cGZWinBtn *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::ResetColor(index);
}

bool __fastcall cGZWinBtnAdapters::SetAlignment(cGZWinBtn *self, void *, uint32_t alignment)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetAlignment(alignment);
}

bool __fastcall cGZWinBtnAdapters::GetAlignment(cGZWinBtn *self, void *, uint32_t *alignment)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetAlignment(alignment);
}

bool __fastcall cGZWinBtnAdapters::SetMargins(cGZWinBtn *self, void *, uint8_t left, uint8_t top, uint8_t right, uint8_t bottom)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetMargins(left, top, right, bottom);
}

bool __fastcall cGZWinBtnAdapters::SetMargins2(cGZWinBtn *self, void *, uint32_t horizontal, uint32_t vertical)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetMargins2(horizontal, vertical);
}

bool __fastcall cGZWinBtnAdapters::GetMargins(cGZWinBtn *self, void *, uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetMargins(left, top, right, bottom);
}

bool __fastcall cGZWinBtnAdapters::GetMargins2(cGZWinBtn *self, void *, uint32_t *left, uint32_t *top)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetMargins2(left, top);
}

bool __fastcall cGZWinBtnAdapters::SizeToFit(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SizeToFit();
}

bool __fastcall cGZWinBtnAdapters::GetSizeLimits(cGZWinBtn *self, void *, int32_t *limits)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetSizeLimits(limits);
}

bool __fastcall cGZWinBtnAdapters::SetTooltip(cGZWinBtn *self, void *, const cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetTooltip(text);
}

bool __fastcall cGZWinBtnAdapters::GetTooltip(cGZWinBtn *self, void *, cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetTooltip(text);
}

bool __fastcall cGZWinBtnAdapters::ClearTooltip(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::ClearTooltip();
}

bool __fastcall cGZWinBtnAdapters::SetTooltipFlags(cGZWinBtn *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetTooltipFlags(flags);
}

bool __fastcall cGZWinBtnAdapters::GetTooltipFlags(cGZWinBtn *self, void *, uint32_t *flags)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetTooltipFlags(flags);
}

bool __fastcall cGZWinBtnAdapters::SetTooltipOffset(cGZWinBtn *self, void *, int16_t x, int16_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetTooltipOffset(x, y);
}

bool __fastcall cGZWinBtnAdapters::GetTooltipOffset(cGZWinBtn *self, void *, int32_t *x, int32_t *y)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetTooltipOffset(x, y);
}

bool __fastcall cGZWinBtnAdapters::SetTooltipColor(cGZWinBtn *self, void *, uint32_t index, uint8_t r, uint8_t g, uint8_t b)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetTooltipColor(index, r, g, b);
}

bool __fastcall cGZWinBtnAdapters::GetTooltipColor(cGZWinBtn *self, void *, uint32_t index, uint8_t *r, uint8_t *g, uint8_t *b)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetTooltipColor(index, r, g, b);
}

bool __fastcall cGZWinBtnAdapters::Flash(cGZWinBtn *self, void *, int32_t count, uint32_t interval)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::Flash(count, interval);
}

bool __fastcall cGZWinBtnAdapters::SetSound(cGZWinBtn *self, void *, uint32_t index, uint32_t sound)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetSound(index, sound);
}

uint32_t __fastcall cGZWinBtnAdapters::GetSound(cGZWinBtn *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetSound(index);
}

uint32_t __fastcall cGZWinBtnAdapters::SetButtonID(cGZWinBtn *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetButtonID(id);
}

uint32_t __fastcall cGZWinBtnAdapters::GetButtonID(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetButtonID();
}

bool __fastcall cGZWinBtnAdapters::SetCaption(cGZWinBtn *self, void *, const cIGZString *caption)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetCaption(caption);
}

cIGZString *__fastcall cGZWinBtnAdapters::GetButtonCaption(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::GetButtonCaption();
}

bool __fastcall cGZWinBtnAdapters::NotifyToggled(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::NotifyToggled();
}

bool __fastcall cGZWinBtnAdapters::NotifyClicked(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::NotifyClicked();
}

bool __fastcall cGZWinBtnAdapters::SetStyleBits(cGZWinBtn *self, void *, uint32_t mask, uint32_t on)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::SetStyleBits(mask, on);
}

bool __fastcall cGZWinBtnAdapters::HideTooltip(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::HideTooltip();
}

bool __fastcall cGZWinBtnAdapters::Layout(cGZWinBtn *self, void *, int32_t width, int32_t height)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::Layout(width, height);
}

void __fastcall cGZWinBtnAdapters::PlayEffect(cGZWinBtn *self, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] self->cGZWinBtn::PlayEffect(index);
}

bool __fastcall cGZWinBtnAdapters::ShowTooltip(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::ShowTooltip();
}

void __fastcall cGZWinBtnAdapters::UpdateTextExtent(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinBtn::UpdateTextExtent();
}

void __fastcall cGZWinBtnAdapters::PlaceText(cGZWinBtn *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] self->cGZWinBtn::PlaceText(rect);
}

bool __fastcall cGZWinBtnAdapters::DrawImage(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::DrawImage();
}

bool __fastcall cGZWinBtnAdapters::DrawBevel(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinBtn::DrawBevel();
}

void __fastcall cGZWinBtnAdapters::DrawCaption(cGZWinBtn *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinBtn::DrawCaption();
}

bool __fastcall cGZWinBtnAdapters::DoMessage(cGZWin *face, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::DoMessage(message);
}

bool __fastcall cGZWinBtnAdapters::Activate(cGZWin *face, void *)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::Activate();
}

bool __fastcall cGZWinBtnAdapters::Teardown(cGZWin *face, void *)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::Teardown();
}

void __fastcall cGZWinBtnAdapters::SetArea(cGZWin *face, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    [[msvc::forceinline_calls]] Btn(face)->cGZWinBtn::SetArea(left, top, right, bottom);
}

uint32_t __fastcall cGZWinBtnAdapters::SetFlag(cGZWin *face, void *, uint32_t mask, uint32_t value)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::SetFlag(mask, value);
}

void __fastcall cGZWinBtnAdapters::SetKey(cGZWin *face, void *, uint32_t key)
{
    [[msvc::forceinline_calls]] Btn(face)->cGZWinBtn::SetKey(key);
}

bool __fastcall cGZWinBtnAdapters::Draw(cGZWin *face, void *)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::Draw();
}

bool __fastcall cGZWinBtnAdapters::OnKeyDown(cGZWin *face, void *, uint32_t key, uint32_t modifiers)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnKeyDown(key, modifiers);
}

bool __fastcall cGZWinBtnAdapters::OnKeyUp(cGZWin *face, void *, uint32_t key, uint32_t modifiers)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnKeyUp(key, modifiers);
}

bool __fastcall cGZWinBtnAdapters::OnMouseDown(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseDown(x, y, keys);
}

bool __fastcall cGZWinBtnAdapters::OnMouseDownR(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseDownR(x, y, keys);
}

bool __fastcall cGZWinBtnAdapters::OnMouseUp(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseUp(x, y, keys);
}

bool __fastcall cGZWinBtnAdapters::OnMouseUpR(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseUpR(x, y, keys);
}

bool __fastcall cGZWinBtnAdapters::OnMouseMove(cGZWin *face, void *, int32_t x, int32_t y, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseMove(x, y, keys);
}

bool __fastcall cGZWinBtnAdapters::OnCaptureChanged(cGZWin *face, void *, ifaces::cIGZWin *oldCapture,
                                                    ifaces::cIGZWin *newCapture)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnCaptureChanged(oldCapture, newCapture);
}

bool __fastcall cGZWinBtnAdapters::OnMouseEnter(cGZWin *face, void *, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseEnter(keys);
}

bool __fastcall cGZWinBtnAdapters::OnMouseExit(cGZWin *face, void *, uint32_t keys)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::OnMouseExit(keys);
}

uint32_t __fastcall cGZWinBtnAdapters::GetButtonIDFromWin(cGZWin *face, void *)
{
    [[msvc::forceinline_calls]] return Btn(face)->cGZWinBtn::GetButtonID();
}
