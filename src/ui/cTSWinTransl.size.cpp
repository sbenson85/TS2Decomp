// The windows of src/ui/cTSWinTransl.h. Built for size, as the original is.
#include "ui/cTSWinTransl.h"

#include "game/vtable.h" // As
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"

namespace {

constexpr uint32_t kReadPixels = 0x8040; // Lock's flags

// cGZColorType's formats.
enum ColorFormat : uint32_t {
    k1555NoAlpha = 4,
    k565 = 5,
    k1555 = 6,
    k4444 = 7,
    k888 = 8,
    k8888 = 9,
};

// Where a pixel keeps its alpha.
struct AlphaLayout {
    int32_t bytesPerPixel;
    int32_t offset; // of the byte
    uint8_t mask;   // in the byte
};

} // namespace

// 0x742f8d
ui_image::Coverage __cdecl ui_image::CoverageOf(cIGZBuffer *image)
{
    AlphaLayout alpha{};
    switch (image->GetNativeColorType().format) {
    case k1555NoAlpha:
    case k565:
    case k888: return Coverage::kOpaque;
    case k1555: alpha = {2, 1, 0x80}; break;
    case k4444: alpha = {2, 1, 0xf0}; break;
    case k8888: alpha = {4, 3, 0xff}; break;
    // DEVIATION(ub-fix): for the formats a buffer never has, 0x742fde goes on with what was on the stack.
    default: return Coverage::kTranslucent;
    }

    if (!image->Lock(kReadPixels)) return Coverage::kTranslucent;
    const uint32_t stride = image->GetColorSurfaceStride();
    const uint8_t *row = static_cast<const uint8_t *>(image->GetColorSurfaceBits()) + alpha.offset;
    const cGZRect area = *image->GetBoundsPtr();
    const int32_t width = area.right - area.left;
    const int32_t height = area.bottom - area.top;
    int32_t transparent = 0;
    int32_t opaque = 0;
    for (int32_t y = 0; y < height; ++y, row += stride) {
        const uint8_t *value = row;
        for (int32_t x = 0; x < width; ++x, value += alpha.bytesPerPixel) {
            // ORIGINAL-BUG: `!*value & mask`, not `!(*value & mask)`: in the 16-bit formats no pixel is found transparent.
            if (!*value & alpha.mask) ++transparent;
            if (static_cast<uint8_t>(*value | ~alpha.mask) == 0xff) ++opaque;
        }
    }
    image->Unlock(kReadPixels);

    const int32_t pixels = width * height;
    if (opaque == pixels) return Coverage::kOpaque;
    return transparent + opaque == pixels ? Coverage::kCutOut : Coverage::kTranslucent;
}

// ---- cTSWinGenTransl ----

// 0x62a276
cTSWinGenTransl::cTSWinGenTransl() = default;

// 0x62a2ba
cTSWinGenTransl::~cTSWinGenTransl() noexcept = default;

// 0x62a328
cIGZUnknown *__cdecl cTSWinGenTransl::Create() { return static_cast<cIGZWinGen *>(new cTSWinGenTransl); }

// 0x62a405
uint32_t cTSWinGenTransl::SetFlag(uint32_t mask, uint32_t value)
{
    const bool on = static_cast<uint8_t>(value) != 0;
    return cGZWinGen::SetFlag(mask, mask != kFlagOwnBuffer && on);
}

// 0x62a3c5
bool cTSWinGenTransl::SetBackImage(int32_t type, cIGZLegacyImage *image)
{
    if (image) {
        auto *const buffer = As<cIGZBuffer>(image); // cIGZLegacyImage names only the buffer's first slots
        if (ui_image::CoverageOf(buffer) == ui_image::Coverage::kOpaque) {
            buffer->SetTransparency(~buffer->ConvertRGBValueToNative(0, 0xff, 0));
        }
    }
    return cGZWinGen::SetBackImage(type, image);
}

// ---- cTSWinFlatRectTransp ----

// 0x62a4e5
cTSWinFlatRectTransp::cTSWinFlatRectTransp() = default;

// 0x62a507
cTSWinFlatRectTransp::~cTSWinFlatRectTransp() noexcept = default;

// 0x62a53e
cIGZUnknown *__cdecl cTSWinFlatRectTransp::Create()
{
    return static_cast<cIGZWinFlatRect *>(new cTSWinFlatRectTransp);
}

// 0x62a5be
bool cTSWinFlatRectTransp::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    ChildList *const children = LockChildren();
    bool isCovered = false;
    if (!children->windows.empty()) {
        AddOffset(&x, &y);
        for (ifaces::cIGZWin *const child : children->windows) {
            if (!child->IsFlagSet(kFlagVisible)) continue;
            isCovered = child->FindVisibleWindowAt(x, y) != nullptr;
            if (isCovered) break;
        }
    }
    UnlockChildren(children);
    return !isCovered;
}
