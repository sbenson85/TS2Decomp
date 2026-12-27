// The tool that lets the camera drift and jump (src/ts/cTSUserToolCamera.h). Built for size, as the original is.
#include "ts/cTSUserToolCamera.h"

#include "compgeom/Linear3.h"
#include "game/import_slots.h"
#include "gz/LoadUIScript.h"
#include "gz/PixelFormatConverter.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cTSCameraGenericController.h"
#include "ui/cTSCursorDynamicW32.h"
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource
#include "ui/cTSWinSceneGraph.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

constexpr uint32_t kMouseMoved = 3;
constexpr uint32_t kButtonDown = 4;
constexpr uint32_t kButtonUp = 5;
constexpr uint32_t kMouseCancelled = 6;

constexpr uint32_t kArrowCursor = 0x299b1bf4; // the id our cursor has at the cursor manager
constexpr uint32_t kNoCursor = 0;
constexpr int32_t kCursorPriority = 1;

constexpr uint32_t kArrowImage = 0xffff0000;
constexpr uint32_t kArrowImageGroup = 0x499db772;
constexpr uint32_t kLockPixels = 0x8040;

constexpr uint32_t kStartMarkScript = 0xffff8000;
constexpr uint32_t kStartMarkWindow = 0;

constexpr int32_t kClickSlack = 8;      // pixels: closer to where it went down, the mouse has not moved
constexpr float kDriftPerPixel = 0.25f;

cIGZCursorManager *CursorManager(cIGZWinMgr *windows) { return static_cast<cIGZCursorManager *>(windows->GetCursorManager()); }

// What SetDIBits reads: BITMAPINFO of 8 bits per pixel.
struct GreyBitmapInfo {
    uint32_t size;
    int32_t width, height;
    uint16_t planes, bitsPerPixel;
    uint32_t compression, imageSize;
    int32_t pixelsPerMetreX, pixelsPerMetreY;
    uint32_t coloursUsed, coloursImportant;
    struct {
        uint8_t blue, green, red, reserved;
    } colours[256];
};
static_assert(sizeof(GreyBitmapInfo) == 0x428, "BITMAPINFO with 256 colours");

// Stores the rows, the bottom one first, in the bitmap, by way of the screen's device context.
void SetGreyPixels(void *bitmap, const uint8_t *pixels, int32_t side)
{
    using GetDCFn = void *(__stdcall *)(void *window);
    using ReleaseDCFn = int32_t(__stdcall *)(void *window, void *dc);
    using SetDIBitsFn = int32_t(__stdcall *)(void *dc, void *bitmap, uint32_t firstRow, uint32_t rows, const void *pixels,
                                             const GreyBitmapInfo *info, uint32_t usage);
    constexpr uint32_t kColoursAreRgb = 0;

    GreyBitmapInfo info = {};
    info.size = offsetof(GreyBitmapInfo, colours);
    info.width = side;
    info.height = side;
    info.planes = 1;
    info.bitsPerPixel = 8;
    info.imageSize = side * side;
    info.coloursUsed = 256;
    info.coloursImportant = 256;
    for (int32_t grey = 0; grey < 256; ++grey) {
        const auto level = static_cast<uint8_t>(grey);
        info.colours[grey] = {level, level, level, 0};
    }

    if (void *const dc = ImportSlot<GetDCFn, &ts2_rva_d9a518>()(nullptr)) {
        ImportSlot<SetDIBitsFn, &ts2_rva_d9a0a0>()(dc, bitmap, 0, side, pixels, &info, kColoursAreRgb);
        ImportSlot<ReleaseDCFn, &ts2_rva_d9a514>()(nullptr, dc);
    }
}

bool IsPartOfObject(nGZSceneGraph::cICompositionTreeNode *node)
{
    nGZSceneGraph::NodeInterfaceRef found{nullptr};
    found.AssignNearestOfKind(node, nTSSG::cIObject::kIid);
    auto *const object = static_cast<nTSSG::cIObject *>(found.pointer);
    if (object) static_cast<cIEdithObjectAggregate *>(object)->Release();
    return object != nullptr;
}

int32_t ToFixed16(double value) { return static_cast<int32_t>(std::floor(static_cast<float>(value) * 65536.0f + 0.5f)); }

// A pixel of an 8-bit image between its four neighbours; the position has 8 bits of fraction.
uint8_t SampleBetween(const uint8_t *image, int32_t width, int32_t x, int32_t y)
{
    const uint8_t *const upper = image + (y >> 8) * width + (x >> 8);
    const uint8_t *const lower = upper + width;
    const int32_t fractionX = x & 0xff;
    const int32_t fractionY = y & 0xff;
    const int32_t upperMix = (upper[0] << 8) + (upper[1] - upper[0]) * fractionX;
    const int32_t lowerMix = (lower[0] << 8) + (lower[1] - lower[0]) * fractionX;
    return static_cast<uint8_t>((((upperMix + 0x80) << 8) + (lowerMix - upperMix) * fractionY) >> 16);
}

} // namespace

// 0x682e06
cTSUserToolCameraRightClick::cTSUserToolCameraRightClick() : mCursor(nullptr) {}

// 0x682ed3
cTSUserToolCameraRightClick::~cTSUserToolCameraRightClick() noexcept = default;

// 0x683689
cIGZUnknown *__cdecl cTSUserToolCameraRightClick::Create() { return new cTSUserToolCameraRightClick; }

// 0x6836ca
uint32_t cTSUserToolCameraRightClick::UnidentifiedSlot15() { return kClassId; }

// 0x683730
bool cTSUserToolCameraRightClick::Init(uint32_t)
{
    if (!mSceneGraphWin) return false;
    mCursor = new cTSCursorDynamicW32;
    CursorManager(WindowManager())->AddCursor(mCursor, kArrowCursor);

    cRZAutoRefCount<cIGZBuffer> image;
    if (ui_image::LoadUIImageResource(kArrowImage, cIGZBuffer::kIid, image.AsPPVoid(), kArrowImageGroup) &&
        image->Lock(kLockPixels)) {
        const cGZColorType imageColours = image->GetNativeColorType();
        gzpixel::PixelFormatDesc from;
        from.Assign(&imageColours);
        const gzpixel::PixelFormatDesc to{32, {0, 0xff0000, 0xff00, 0xff}};
        gzpixel::PixelFormatConverter converter;
        converter.Build(&to, &from);

        uint32_t pixels[kArrowSide * kArrowSide];
        converter.Convert(reinterpret_cast<uint8_t *>(pixels), kArrowSide * sizeof(uint32_t),
                          static_cast<const uint8_t *>(image->GetColorSurfaceBits()), image->GetColorSurfaceStride(),
                          kArrowSide, kArrowSide);
        image->Unlock(kLockPixels);
        for (size_t i = 0; i < std::size(pixels); ++i) mArrow[i] = static_cast<uint8_t>(pixels[i] >> 8); // its green
    }
    return true;
}

// 0x6845af
bool cTSUserToolCameraRightClick::Shutdown()
{
    if (mCursor) {
        CursorManager(WindowManager())->RemoveCursor(kArrowCursor);
        mCursor = nullptr;
    }
    return cTSUserToolCameraBase::Shutdown();
}

// 0x6830b8
bool cTSUserToolCameraRightClick::SetActive(uint32_t active)
{
    if (!static_cast<uint8_t>(active)) {
        MoveCameraBy(0.0f, 0.0f);
        HideStartMark();
        mSceneGraphWin->SetCursorAtPriority(kNoCursor, kCursorPriority);
        mDragging = false;
    }
    return true;
}

// 0x683cb7
uint32_t cTSUserToolCameraRightClick::OnMouseEvent(uint32_t, uint32_t eventType, const int32_t *pos, uint32_t modifiers)
{
    switch (eventType) {
    case kButtonDown: {
        if (static_cast<uint8_t>(modifiers)) return false;
        mStartX = pos[0];
        mStartY = pos[1];
        mMoved = false;
        mDragging = true;
        int32_t x = pos[0];
        int32_t y = pos[1];
        static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->ScaleDown(&x, &y);
        ShowStartMark(x, y);
        CaptureInput();
        return true;
    }
    case kButtonUp:
    case kMouseCancelled:
        ReleaseInput();
        HideStartMark();
        if (mMoved) {
            MoveCameraBy(0.0f, 0.0f);
            mSceneGraphWin->SetCursorAtPriority(kNoCursor, kCursorPriority);
        } else if (mDragging) {
            CentreOn(pos[0], pos[1]);
        }
        mDragging = false;
        mMoved = false;
        return true;

    case kMouseMoved:
        if (mDragging) {
            const int32_t dx = pos[0] - mStartX;
            const int32_t dy = pos[1] - mStartY;
            if (std::max(std::abs(dx), std::abs(dy)) > kClickSlack) {
                mMoved = true;
                Drift(pos[0], pos[1]);
                DrawTurned(mCursor, mArrow, kArrowSide, kArrowSide,
                           static_cast<float>(-std::atan2(static_cast<double>(dy), static_cast<double>(dx))));
                mSceneGraphWin->SetCursorAtPriority(kArrowCursor, kCursorPriority);
            } else {
                Drift(mStartX, mStartY);
                mSceneGraphWin->SetCursorAtPriority(kNoCursor, kCursorPriority);
            }
        }
        return true;
    }
    return false;
}

// 0x6834a5
void cTSUserToolCameraRightClick::ShowStartMark(int32_t x, int32_t y)
{
    if (!LoadUIScript(kStartMarkScript, As<cIGZUnknown>(SceneWindow()), nullptr, mStartMark.AsOut(), true)) return;
    CentreWindowAt(As<cIGZWin>(mStartMark->FindWindowById(kStartMarkWindow)), x, y);
}

// 0x6845e9
void cTSUserToolCameraRightClick::HideStartMark() { mStartMark = nullptr; }

// 0x68351d
bool cTSUserToolCameraRightClick::Drift(int32_t x, int32_t y)
{
    MoveCameraBy(static_cast<float>(x - mStartX) * kDriftPerPixel, static_cast<float>(y - mStartY) * kDriftPerPixel);
    return true;
}

// 0x6832df
bool cTSUserToolCameraRightClick::CentreOn(int32_t x, int32_t y)
{
    nGZCompGeom::Ray3 throughPixel;
    nGZCompGeom::cRay3 ray(*mSceneGraphWin->ScreenToWorldRay(&throughPixel, x, y));

    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    auto *const strategies = static_cast<nTSSG::cIQueryStrategyManager *>(system->GetQueryStrategyManager());
    float distance = FLT_MAX;
    auto *const scene = static_cast<nGZSceneGraph::cISceneNode *>(mSceneGraphWin->GetRootSceneNode());
    auto *const hit = reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(
        scene->SceneRayCast(&distance, strategies->GetNearer400(), &ray));
    if (!hit) return true;

    nGZCompGeom::Vec3 place;
    if (IsPartOfObject(hit)) {
        const float *const position = hit->GetWorldTransform().Translation();
        place = {position[0], position[1], position[2]};
    } else {
        place = ray.PointAt(distance);
    }
    nGZEvent::cVector3fEvent target(place.x, place.y, place.z);
    SendToCamera(camevents::kMoveTo, &target);
    return true;
}

// 0x684020: from the bottom row up, as the bitmaps are stored.
void cTSUserToolCameraRightClick::DrawTurned(cTSCursorDynamicW32 *cursor, const uint8_t *image, int32_t width,
                                             int32_t height, float angle)
{
    constexpr int32_t kSide = cTSCursorDynamicW32::kBitmapSide;
    constexpr int32_t kMaskStride = kSide / 8;
    constexpr uint8_t kDarkest = 0x20; // darker pixels let what is behind the cursor through

    const int32_t cosine = ToFixed16(std::cos(static_cast<double>(angle)));
    const int32_t sine = ToFixed16(std::sin(static_cast<double>(angle)));
    // Where the first pixel lies in the image, so that the middles of the two fall together (16 bits of fraction).
    int32_t rowX = width * 0x8000 - ((cosine - sine) * (kSide - 1) >> 1) - 0x8000;
    int32_t rowY = height * 0x8000 - ((cosine + sine) * (kSide - 1) >> 1) - 0x8000;
    const int32_t lastX = width * 0x100 - 0x101;
    const int32_t lastY = height * 0x100 - 0x101;

    auto *const mask = static_cast<uint8_t *>(cursor->mBits);
    std::memset(mask, 0xff, kSide * kMaskStride);
    uint8_t pixels[kSide * kSide];
    for (int32_t row = kSide - 1; row >= 0; --row) {
        int32_t x = rowX;
        int32_t y = rowY;
        for (int32_t column = 0; column < kSide; ++column) {
            uint8_t level = SampleBetween(image, width, std::clamp(x >> 8, 0, lastX), std::clamp(y >> 8, 0, lastY));
            if (level > kDarkest)
                mask[row * kMaskStride + column / 8] &= ~(0x80 >> (column % 8));
            else
                level = 0;
            pixels[row * kSide + column] = level;
            x += cosine;
            y += sine;
        }
        rowX -= sine;
        rowY += cosine;
    }
    SetGreyPixels(cursor->mColor, pixels, kSide);
    cursor->mDirty = true;
}
