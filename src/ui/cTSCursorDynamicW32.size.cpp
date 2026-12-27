// cTSCursorDynamicW32 (src/ui/cTSCursorDynamicW32.h). The game built this code with /O1 (the 0x68* tool objects); so does
// ours.
#include "ui/cTSCursorDynamicW32.h"

#include "game/import_slots.h"
#include "game/vtable.h"

#include <new>

namespace {

// ---- Win32, through the game's import slots ----
struct BitmapInfoHeader { // BITMAPINFOHEADER
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t sizeImage;
    int32_t xPelsPerMeter;
    int32_t yPelsPerMeter;
    uint32_t coloursUsed;
    uint32_t coloursImportant;
};
struct BitmapInfo { // BITMAPINFO with the 256-entry colour table of a palettised bitmap
    BitmapInfoHeader header;
    uint32_t colours[256];
};
struct IconInfo { // ICONINFO
    int32_t isIcon;
    uint32_t hotX;
    uint32_t hotY;
    void *mask;
    void *colour;
};
static_assert(sizeof(BitmapInfoHeader) == 0x28, "BITMAPINFOHEADER");
static_assert(sizeof(IconInfo) == 0x14, "ICONINFO");

using GetDCFn = void *(__stdcall *)(void *);
using ReleaseDCFn = int32_t(__stdcall *)(void *, void *);
using CreateDIBSectionFn = void *(__stdcall *)(void *, const BitmapInfo *, uint32_t, void **, void *, uint32_t);
using CreateCompatibleBitmapFn = void *(__stdcall *)(void *, int32_t, int32_t);
using DeleteObjectFn = int32_t(__stdcall *)(void *);
using CreateIconIndirectFn = void *(__stdcall *)(IconInfo *);
using DestroyCursorFn = int32_t(__stdcall *)(void *);
using SetCursorFn = void *(__stdcall *)(void *);

void *GetScreenDC() { return ImportSlot<GetDCFn, &ts2_rva_d9a518>()(nullptr); }
void ReleaseScreenDC(void *dc) { ImportSlot<ReleaseDCFn, &ts2_rva_d9a514>()(nullptr, dc); }
void *CreateDIBSection(void *dc, const BitmapInfo *info, void **bits)
{
    return ImportSlot<CreateDIBSectionFn, &ts2_rva_d9a09c>()(dc, info, 0, bits, nullptr, 0);
}
void *CreateCompatibleBitmap(void *dc, int32_t width, int32_t height)
{
    return ImportSlot<CreateCompatibleBitmapFn, &ts2_rva_d9a0a4>()(dc, width, height);
}
void DeleteObject(void *handle) { ImportSlot<DeleteObjectFn, &ts2_rva_d9a0a8>()(handle); }
void *CreateIconIndirect(IconInfo *info) { return ImportSlot<CreateIconIndirectFn, &ts2_rva_d9a5a8>()(info); }
void DestroyCursor(void *cursor) { ImportSlot<DestroyCursorFn, &ts2_rva_d9a5ac>()(cursor); }
void SetSystemCursor(void *cursor) { ImportSlot<SetCursorFn, &ts2_rva_d9a5b0>()(cursor); }

constexpr uint32_t kUnknownIid = 1;

} // namespace

// 0x682cd4 (227 bytes): the screen's device context makes the pair of bitmaps (the mask a 1 bit per pixel DIB section,
// black and white in its colour table); with no device context there are none.
cTSCursorDynamicW32::cTSCursorDynamicW32() : mCursor(nullptr), mMask(nullptr), mColor(nullptr), mDirty(false), mBits(nullptr)
{
    void *dc = GetScreenDC();
    if (!dc) return;

    BitmapInfo info = {};
    info.header.size = sizeof(BitmapInfoHeader);
    info.header.width = kBitmapSide;
    info.header.height = kBitmapSide;
    info.header.planes = 1;
    info.header.bitCount = 1;
    info.header.sizeImage = kBitmapSide * kBitmapSide / 8;
    info.header.coloursUsed = 2;
    info.header.coloursImportant = 2;
    info.colours[1] = 0xffffff;
    mMask = CreateDIBSection(dc, &info, &mBits);
    mColor = CreateCompatibleBitmap(dc, kBitmapSide, kBitmapSide);
    ReleaseScreenDC(dc);
}

// 0x682e39 (72 bytes): the bitmaps and the icon are let go; then cRZRefCount's destructor.
cTSCursorDynamicW32::~cTSCursorDynamicW32()
{
    if (mMask) DeleteObject(mMask);
    if (mColor) DeleteObject(mColor);
    if (mCursor) DestroyCursor(mCursor);
}

bool cTSCursorDynamicW32::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kIid) return false;
    *out = static_cast<cIGZCursor *>(this);
    AddRef();
    return true;
}

void cTSCursorDynamicW32::SetCursor(bool set)
{
    if (!set) return;
    if (mDirty && mMask && mColor) {
        if (mCursor) DestroyCursor(mCursor);
        IconInfo info = {};
        info.hotX = kHotSpot;
        info.hotY = kHotSpot;
        info.mask = mMask;
        info.colour = mColor;
        mCursor = CreateIconIndirect(&info);
        mDirty = false;
    }
    if (mCursor) SetSystemCursor(mCursor);
}

void cTSCursorDynamicW32::GetCursorHotSpot(int32_t *x, int32_t *y)
{
    *x = kHotSpot;
    *y = kHotSpot;
}

cTSCursorDynamicW32 *__fastcall cTSCursorDynamicW32Adapters::Construct(void *memory)
{
    return ::new (memory) cTSCursorDynamicW32();
}
