#include "ui/cGZWinFlatRect.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinFlatRect_vftable=??_7cGZWinFlatRect@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinFlatRect_cIGZWinFlatRect_vftable=??_7cGZWinFlatRect@@6BcGZWinFlatRectFace@@@")

namespace {

uint32_t PackOpaqueRGB(uint8_t red, uint8_t green, uint8_t blue)
{
    return 0xff000000u | (static_cast<uint32_t>(red) << 16) | (static_cast<uint32_t>(green) << 8) | blue;
}

} // namespace

bool cGZWinFlatRectFace::SetStyle(uint32_t bits)
{
    return static_cast<cGZWinFlatRect *>(this)->SetFlatRectStyle(bits);
}

uint8_t cGZWinFlatRectFace::GetStyle()
{
    return static_cast<cGZWinFlatRect *>(this)->GetFlatRectStyle();
}

// 0x92f793: COM factory for cIGZWinFlatRect::kClassID (0xc2afa76e).
cGZWinFlatRect *__cdecl cGZWinFlatRect::Create()
{
    return new cGZWinFlatRect();
}

// 0x93a3f9
cGZWinFlatRect::cGZWinFlatRect()
    : mFitMode(0), mFlatRectStyle(0), mBorderColors{0, 0, 0, 0}
{
}

// 0x93a436 (deleting: slot 170, 0x93a456)
cGZWinFlatRect::~cGZWinFlatRect() noexcept
{
    cGZWin::Teardown();
}

// 0x93a7f2 (+0xf8 adjustor thunk 0x62a59d)
bool cGZWinFlatRect::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinFlatRect::kIID) {
        *ppv = static_cast<cIGZWinFlatRect *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x93a51c: forwards unhandled messages to the parent, translating mouse coordinates (types 7..14) to parent space.
bool cGZWinFlatRect::DoMessage(cGZMessage *message)
{
    if (cGZWin::DoMessage(message)) return true;
    if (!mParent) return false;

    auto *winMsg = reinterpret_cast<WindowMessage *>(message);
    if (winMsg->id - 7u < 8u) {
        winMsg->param1 += GetLeft();
        winMsg->param2 += GetTop();
    }
    return mParent->DoMessage(message);
}

// 0x93a56e: fills mLocalArea (unless kNoFill) and strokes each enabled border edge.
bool cGZWinFlatRect::Draw()
{
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if ((mFlatRectStyle & kNoFill) == 0) {
        mDrawContext->SetColor(GetBackgroundColor());
        mDrawContext->FillRect(&localRect);
    }

    if ((mFlatRectStyle & static_cast<uint8_t>(~kNoFill)) != 0) {
        const cGZRect rect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        const int32_t right = rect.right - 1;
        const int32_t bottom = rect.bottom - 1;

        if ((mFlatRectStyle & kBorderLeft) != 0) {
            mDrawContext->SetColor(mBorderColors[0]);
            mDrawContext->DrawLine(rect.left, rect.top, rect.left, bottom);
        }
        if ((mFlatRectStyle & kBorderTop) != 0) {
            mDrawContext->SetColor(mBorderColors[1]);
            mDrawContext->DrawLine(rect.left, rect.top, right, rect.top);
        }
        if ((mFlatRectStyle & kBorderRight) != 0) {
            mDrawContext->SetColor(mBorderColors[2]);
            mDrawContext->DrawLine(right, rect.top, right, bottom);
        }
        if ((mFlatRectStyle & kBorderBottom) != 0) {
            mDrawContext->SetColor(mBorderColors[3]);
            mDrawContext->DrawLine(rect.left, bottom, right, bottom);
        }
    }
    return true;
}

// 0x93a8fd
void cGZWinFlatRect::SetNativeBorderColor(uint32_t native)
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
    gfx->ConvertNativeToRGB(native, &red, &green, &blue);
    SetBorderColor(red, green, blue);
}

// 0x93a829
void cGZWinFlatRect::SetBorderColor(uint8_t red, uint8_t green, uint8_t blue)
{
    const uint32_t argb = PackOpaqueRGB(red, green, blue);
    mBorderColors[0] = argb;
    mBorderColors[1] = argb;
    mBorderColors[2] = argb;
    mBorderColors[3] = argb;
}

// 0x93a857
void cGZWinFlatRect::SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue)
{
    if (index < 4) mBorderColors[index] = PackOpaqueRGB(red, green, blue);
}

// 0x93a6d2
void cGZWinFlatRect::GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue)
{
    if (index >= 4) return;
    const uint32_t color = mBorderColors[index];
    *red = static_cast<uint8_t>(color >> 16);
    *green = static_cast<uint8_t>(color >> 8);
    *blue = static_cast<uint8_t>(color);
}

// 0x93aa2d
bool cGZWinFlatRect::SetFlatRectStyle(uint32_t bits)
{
    mFlatRectStyle = static_cast<uint8_t>(bits);
    if ((mFlatRectStyle & (kRaised | kSunken)) != 0) {
        uint8_t darkR = 0;
        uint8_t darkG = 0;
        uint8_t darkB = 0;
        uint8_t lightR = 0xff;
        uint8_t lightG = 0xff;
        uint8_t lightB = 0xff;
        if (auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
            ctrlMgr->GetColorRGB(kBevelDarkColorId, &darkR, &darkG, &darkB);
            ctrlMgr->GetColorRGB(kBevelLightColorId, &lightR, &lightG, &lightB);
        }
        if ((mFlatRectStyle & kRaised) != 0) {
            SetColor(0, lightR, lightG, lightB);
            SetColor(1, lightR, lightG, lightB);
            SetColor(2, darkR, darkG, darkB);
            SetColor(3, darkR, darkG, darkB);
        } else if ((mFlatRectStyle & kSunken) != 0) {
            SetColor(0, darkR, darkG, darkB);
            SetColor(1, darkR, darkG, darkB);
            SetColor(2, lightR, lightG, lightB);
            SetColor(3, lightR, lightG, lightB);
        }
        mFlatRectStyle |= kBorderLeft | kBorderTop | kBorderRight | kBorderBottom;
    }
    return true;
}

// 0x93a7db
bool cGZWinFlatRect::IsStyleSet(uint32_t mask)
{
    return (mFlatRectStyle & static_cast<uint8_t>(mask)) != 0;
}

// 0x93a939
void cGZWinFlatRect::SetNativeBorderColors(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    if (!gfx) return;

    const uint32_t natives[4] = {left, top, right, bottom};
    for (uint32_t i = 0; i < 4; ++i) {
        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        gfx->ConvertNativeToRGB(natives[i], &red, &green, &blue);
        mBorderColors[i] = PackOpaqueRGB(red, green, blue);
    }
}

// 0x93a749
void cGZWinFlatRect::GetNativeBorderColors(uint32_t *left, uint32_t *top, uint32_t *right, uint32_t *bottom)
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    if (!gfx) return;

    uint32_t *const outs[4] = {left, top, right, bottom};
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t color = mBorderColors[i];
        *outs[i] = gfx->ConvertRGBToNative(static_cast<uint8_t>(color >> 16), static_cast<uint8_t>(color >> 8),
                                           static_cast<uint8_t>(color));
    }
}

// 0x93a478: adjusts edges named by mFitMode to match `area`, clamping right >= left and bottom >= top.
bool cGZWinFlatRect::FitToArea(const cGZRect *area)
{
    if (mFitMode == kFitNone) return true;

    int32_t rect[4];
    GetArea(rect);
    switch (mFitMode) {
    case 1:
    case 2:
    case 6:
        break;
    case kFitRight:
        rect[2] = area->right;
        break;
    case kFitBottom:
        rect[3] = area->bottom;
        break;
    case kFitLeftRight:
        rect[0] = area->left;
        rect[2] = area->right;
        break;
    default:
        return false;
    }

    if (rect[3] < rect[1]) rect[3] = rect[1];
    if (rect[2] < rect[0]) rect[2] = rect[0];
    SetArea(rect[0], rect[1], rect[2], rect[3]);
    return true;
}

// 0x93ab40
bool cGZWinFlatRect::SetFitMode(uint8_t mode)
{
    mFitMode = mode;
    return true;
}
