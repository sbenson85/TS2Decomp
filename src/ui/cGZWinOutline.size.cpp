#include "ui/cGZWinOutline.h"

#include <climits>
#include <cstdint>
#include <new>

#include "gz/cGZDrawContext.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersB.h" // GetCachedServiceObjectB

#pragma comment(linker, "/alternatename:_ts2_cGZWinOutline_face_vftable=??_7cGZWinOutline@@6BcGZWinOutlineFace@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinOutline_vftable=??_7cGZWinOutline@@6BcGZWin@@@")

void cGZWinOutlineFace::SetStyle(uint32_t bits)
{
    static_cast<cGZWinOutline *>(this)->SetOutlineStyle(bits);
}

uint32_t cGZWinOutlineFace::GetStyle()
{
    return static_cast<cGZWinOutline *>(this)->GetOutlineStyle();
}

namespace {

uint32_t PackOpaqueRGB(uint8_t red, uint8_t green, uint8_t blue)
{
    return 0xff000000u | (static_cast<uint32_t>(red) << 16) | (static_cast<uint32_t>(green) << 8) |
           static_cast<uint32_t>(blue);
}

void SelectBevelColors(uint32_t style, uint32_t darkColor, uint32_t lightColor, uint32_t *topLeft,
                       uint32_t *bottomRight)
{
    if ((style & cIGZWinOutline::kStyleSunken) != 0) {
        *topLeft = darkColor;
        *bottomRight = lightColor;
    } else if ((style & cIGZWinOutline::kStyleRaised) != 0) {
        *topLeft = lightColor;
        *bottomRight = darkColor;
    } else {
        *topLeft = darkColor;
        *bottomRight = darkColor;
    }
}

} // namespace

// 0x92f6d9: COM class factory for cIGZWinOutline::kClassID (0x4303e5b6); returns the +4 cGZWin face.
cGZWin *__cdecl cGZWinOutline::Create()
{
    auto *window = new (std::nothrow) cGZWinOutline;
    return window ? static_cast<cGZWin *>(window) : nullptr;
}

// 0x95f372
cGZWinOutline::cGZWinOutline()
    : mOutlineStyle(kStyleFlat),
      mDarkColor(0xff000000u),
      mLightColor(0xffffffffu),
      mNodeCount(0),
      mNodes(nullptr),
      mScanlinesBuilt(false),
      mNodeBounds{0, 0, 0, 0},
      mScanlines()
{
    uint8_t r = 0, g = 0, b = 0;
    static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetColorRGB(kDefaultDarkColorId, &r, &g, &b);
    cGZWinOutline::SetColor(1, r, g, b);

    static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetColorRGB(kDefaultLightColorId, &r, &g, &b);
    cGZWinOutline::SetColor(2, r, g, b);

    static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())->GetColorRGB(kDefaultBackgroundColorId, &r, &g, &b);
    cGZWinOutline::SetColor(0, r, g, b);
}

// 0x95f482 (deleting: +4 slot 170, 0x95f4c3, thunk 0x95f4bb)
cGZWinOutline::~cGZWinOutline() noexcept
{
    delete[] mNodes;
    ClearScanlines();
}

// 0x95fb0b (+4 adjustor thunk 0x95fb2d)
bool cGZWinOutline::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinOutline::kIID) {
        *ppv = static_cast<cIGZWinOutline *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x95fbdf
void cGZWinOutline::SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue)
{
    switch (index) {
    case 0:
        cGZWin::SetBackgroundColor(red, green, blue);
        break;
    case 1:
        mDarkColor = PackOpaqueRGB(red, green, blue);
        break;
    case 2:
        mLightColor = PackOpaqueRGB(red, green, blue);
        break;
    default:
        break;
    }
}

// 0x95f9b6
void cGZWinOutline::GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue)
{
    switch (index) {
    case 0:
        cGZWin::GetBackgroundRGB(red, green, blue);
        break;
    case 1:
        *red = static_cast<uint8_t>((mDarkColor >> 16) & 0xffu);
        *green = static_cast<uint8_t>((mDarkColor >> 8) & 0xffu);
        *blue = static_cast<uint8_t>(mDarkColor & 0xffu);
        break;
    case 2:
        *red = static_cast<uint8_t>((mLightColor >> 16) & 0xffu);
        *green = static_cast<uint8_t>((mLightColor >> 8) & 0xffu);
        *blue = static_cast<uint8_t>(mLightColor & 0xffu);
        break;
    default:
        break;
    }
}

// 0x95fc53
void cGZWinOutline::SetNativeDarkColor(uint32_t native)
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    uint8_t r = 0, g = 0, b = 0;
    gfx->ConvertNativeToRGB(native, &r, &g, &b);
    SetColor(1, r, g, b);
}

// 0x95fa23
uint32_t cGZWinOutline::GetNativeDarkColor()
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    return gfx->ConvertRGBToNative(static_cast<uint8_t>((mDarkColor >> 16) & 0xffu),
                                   static_cast<uint8_t>((mDarkColor >> 8) & 0xffu),
                                   static_cast<uint8_t>(mDarkColor & 0xffu));
}

// 0x95fa59
uint32_t cGZWinOutline::GetNativeLightColor()
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    return gfx->ConvertRGBToNative(static_cast<uint8_t>((mLightColor >> 16) & 0xffu),
                                   static_cast<uint8_t>((mLightColor >> 8) & 0xffu),
                                   static_cast<uint8_t>(mLightColor & 0xffu));
}

// 0x95fca1
void cGZWinOutline::SetNativeLightColor(uint32_t native)
{
    auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
    uint8_t r = 0, g = 0, b = 0;
    gfx->ConvertNativeToRGB(native, &r, &g, &b);
    SetColor(2, r, g, b);
}

// 0x95fcdf
bool cGZWinOutline::SetNodes(uint32_t count, const int32_t *pairs, bool fitToNodes, bool shrink)
{
    delete[] mNodes;
    mNodeCount = static_cast<int32_t>(count);
    mNodes = new cGZPoint[count];
    mOutlineStyle |= kStylePolygon;
    mNodeBounds = {INT_MAX, INT_MAX, INT_MIN, INT_MIN};

    int32_t topIndex = 0;
    for (int32_t i = 0; i < mNodeCount; ++i) {
        const int32_t x = pairs[i * 2];
        const int32_t y = pairs[i * 2 + 1];
        const int32_t bestY = pairs[topIndex * 2 + 1];
        if (y < bestY || (y == bestY && x < pairs[topIndex * 2])) {
            topIndex = i;
        }
        if (x < mNodeBounds.left) mNodeBounds.left = x;
        if (y < mNodeBounds.top) mNodeBounds.top = y;
        if (x > mNodeBounds.right) mNodeBounds.right = x;
        if (y > mNodeBounds.bottom) mNodeBounds.bottom = y;
    }

    // Rotate the vertex ring so the top-most (then left-most) node comes first.
    for (int32_t i = topIndex; i < mNodeCount; ++i) {
        mNodes[i - topIndex] = {pairs[i * 2], pairs[i * 2 + 1]};
    }
    for (int32_t i = 0; i < topIndex; ++i) {
        mNodes[mNodeCount - topIndex + i] = {pairs[i * 2], pairs[i * 2 + 1]};
    }

    if (fitToNodes) {
        FitToNodes(shrink);
    }
    ClearScanlines();
    BuildScanlines();
    SetNeedsRedraw();
    return true;
}

// 0x95fb35
void cGZWinOutline::FitToNodes(bool shrink)
{
    int32_t width = mNodeBounds.right;
    if (!shrink && width < GetWidth()) {
        width = GetWidth();
    }
    if (width < 0) {
        width = 0;
    }

    int32_t height = mNodeBounds.bottom;
    if (!shrink && height < GetHeight()) {
        height = GetHeight();
    }
    if (height < 0) {
        height = 0;
    }

    SetSize(width, height);
}

// 0x6abfc7
void cGZWinOutline::GetNodeBounds(cGZRect *bounds)
{
    *bounds = mNodeBounds;
}

// 0x95fa87
uint32_t cGZWinOutline::GetNodeCount()
{
    return (mOutlineStyle & kStylePolygon) != 0 ? static_cast<uint32_t>(mNodeCount) : 4u;
}

// 0x95fa9b
bool cGZWinOutline::GetNodes(int32_t *pairs)
{
    if ((mOutlineStyle & kStylePolygon) == 0) {
        pairs[0] = mLocalArea[0];
        pairs[1] = mLocalArea[1];
        pairs[2] = mLocalArea[0];
        pairs[3] = mLocalArea[3];
        pairs[4] = mLocalArea[2];
        pairs[5] = mLocalArea[3];
        pairs[6] = mLocalArea[2];
        pairs[7] = mLocalArea[1];
    } else {
        for (int32_t i = 0; i < mNodeCount; ++i) {
            pairs[i * 2] = mNodes[i].x;
            pairs[i * 2 + 1] = mNodes[i].y;
        }
    }
    return true;
}

// 0x95f65d: forwards messages directly to the parent, translating mouse coordinates (types 7..14) to parent space.
bool cGZWinOutline::DoMessage(cGZMessage *message)
{
    if (!mParent) return false;

    auto *winMsg = reinterpret_cast<WindowMessage *>(message);
    if (winMsg->id - 7u < 8u) {
        winMsg->param1 += GetLeft();
        winMsg->param2 += GetTop();
    }
    return mParent->DoMessage(message);
}

// 0x95fbb3
void cGZWinOutline::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
    ClearScanlines();
    BuildScanlines();
}

// 0x95f4e5
void cGZWinOutline::BuildScanlines()
{
    if (mScanlinesBuilt) return;

    const int32_t height = mLocalArea[3] - mLocalArea[1];
    if (height == 0) return;

    mScanlines.resize(static_cast<size_t>(height));
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t i = 0; i < mNodeCount; ++i) {
            const cGZPoint &p0 = mNodes[i];
            const cGZPoint &p1 = (i < mNodeCount - 1) ? mNodes[i + 1] : mNodes[0];

            if (p0.y == y && p1.y == y) {
                const int32_t prevY = (i > 0) ? mNodes[i - 1].y : mNodes[mNodeCount - 1].y;
                const int32_t nextY = mNodes[(i + 2) % mNodeCount].y;
                if ((prevY < y && nextY < y) || (prevY > y && nextY > y)) {
                    const int32_t minX = (p0.x < p1.x) ? p0.x : p1.x;
                    mScanlines[static_cast<size_t>(y)].push_back(minX);
                }
            } else if (p1.y != y) {
                if (p0.y == y) {
                    mScanlines[static_cast<size_t>(y)].push_back(p0.x);
                } else if (!((p0.y < y && p1.y < y) || (p0.y > y && p1.y > y))) {
                    const int32_t x = ((y - p0.y) * (p1.x - p0.x)) / (p1.y - p0.y) + p0.x;
                    mScanlines[static_cast<size_t>(y)].push_back(x);
                }
            }
        }
        mScanlines[static_cast<size_t>(y)].sort();
    }
    mScanlinesBuilt = true;
}

// 0x95f69f
void cGZWinOutline::ClearScanlines()
{
    mScanlines.clear();
    mScanlinesBuilt = false;
}

// 0x95f6b6
bool cGZWinOutline::Draw()
{
    cGZRect rect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (rect.right == rect.left || rect.bottom == rect.top) {
        return true;
    }

    const bool fill = (mOutlineStyle & kStyleFill) != 0;
    if ((mOutlineStyle & kStylePolygon) != 0) {
        if (fill && mNodeCount >= 3 && mScanlinesBuilt) {
            const int32_t height = rect.bottom - rect.top;
            for (int32_t y = 0; y < height; ++y) {
                mDrawContext->SetColor(GetBackgroundColor());
                const auto &xs = mScanlines[static_cast<size_t>(y)];
                for (auto it = xs.begin(); it != xs.end();) {
                    const int32_t x0 = *it++;
                    if (it == xs.end()) break;
                    const int32_t x1 = *it++;
                    if (x0 != x1) {
                        mDrawContext->DrawLine(x0 + rect.left, y + rect.top, x1 + rect.left, y + rect.top);
                    }
                }
            }
        }

        if ((mOutlineStyle & (kStyleFlat | kStyleSunken | kStyleRaised)) != 0) {
            for (int32_t i = 0; i < mNodeCount; ++i) {
                const cGZPoint p0 = mNodes[i];
                const cGZPoint p1 = (i != mNodeCount - 1) ? mNodes[i + 1] : mNodes[0];
                const bool lightSide = (p1.y > p0.y) || (p1.y == p0.y && p1.x < p0.x);

                uint32_t topLeft = 0;
                uint32_t bottomRight = 0;
                SelectBevelColors(mOutlineStyle, mDarkColor, mLightColor, &topLeft, &bottomRight);
                mDrawContext->SetColor(lightSide ? topLeft : bottomRight);
                mDrawContext->DrawLine(p0.x + rect.left, p0.y + rect.top, p1.x + rect.left, p1.y + rect.top);
            }
        }
    } else {
        if (fill) {
            mDrawContext->SetColor(GetBackgroundColor());
            mDrawContext->FillRect(&rect);
        }

        uint32_t topLeft = 0;
        uint32_t bottomRight = 0;
        SelectBevelColors(mOutlineStyle, mDarkColor, mLightColor, &topLeft, &bottomRight);

        rect.right -= 1;
        rect.bottom -= 1;
        mDrawContext->SetColor(topLeft);
        mDrawContext->DrawLine(rect.left, rect.top, rect.right, rect.top);
        mDrawContext->DrawLine(rect.left, rect.top, rect.left, rect.bottom);
        // Skip a redundant SetColor when flat or when dark and light colours match.
        if (bottomRight != topLeft) {
            mDrawContext->SetColor(bottomRight);
        }
        mDrawContext->DrawLine(rect.right, rect.top, rect.right, rect.bottom);
        mDrawContext->DrawLine(rect.left, rect.bottom, rect.right, rect.bottom);
    }

    return true;
}
