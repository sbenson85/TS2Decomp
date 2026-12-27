#include "ui/cTSUIThumbnailFactorySimHead.h"

#include "cas/cTSSimOutfitData.h"
#include "game/vtable.h"
#include "gz/GZFill.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySimHeadShadow_vftable=??_7cTSUIThumbnailFactorySimHeadShadow@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySimHeadShadow_factory_vftable=??_7cTSUIThumbnailFactorySimHeadShadow@@6BcITSUIThumbnailFactory@@@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySimHeadShadow_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySimHeadShadow_factory_vftable;

using nTSCASCore::cITSSimOutfitData;

namespace {

constexpr uint32_t kOutfitResourceType = 0xac598eac;
constexpr uint32_t kLockPixels = 0x8040;

// Three box blurs after one another come close to a Gaussian one.
constexpr int kBlurPasses = 3;
constexpr uint32_t kBlurFraction = 32; // the radius, of the picture's width and height
constexpr uint32_t kFullScale = 0x10000;
constexpr uint32_t kFadingScale = 0xf000; // down the columns: each pass makes the shadow a little lighter

cITSPersistSystem *PersistSystem() // 0xb390c0
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

cITSUIThumbnailService *ThumbnailService()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
}

uint32_t AlphaOf(uint32_t pixel) { return pixel >> 24; }
// A window's sum as its mean, rounded.
uint32_t MeanOf(uint32_t sum, uint32_t scale) { return (sum * scale + 0x8000) >> 16; }

// Blurs a picture's alpha and makes its colours black.
class ShadowBlur {
public:
    ShadowBlur(uint32_t width, uint32_t height)
        : mWidth(static_cast<int32_t>(width)), mHeight(static_cast<int32_t>(height)),
          mRadiusX(static_cast<int32_t>(width / kBlurFraction)), mRadiusY(static_cast<int32_t>(height / kBlurFraction)),
          mScaleX(kFullScale / static_cast<uint32_t>(2 * mRadiusX + 3)),
          mScaleY(kFadingScale / static_cast<uint32_t>(2 * mRadiusY + 3)), mRows((height + 1) * width)
    {
    }

    void Pass(cIGZBuffer *picture)
    {
        const uint32_t stride = picture->GetColorSurfaceStride();
        BlurRows(static_cast<const uint8_t *>(picture->GetColorSurfaceBits()), stride);
        BlurDown(static_cast<uint8_t *>(picture->GetColorSurfaceBits()), stride);
    }

private:
    uint32_t *Row(int32_t y) { return mRows.data() + y * mWidth; }
    uint32_t *Columns() { return Row(mHeight); }

    // The mean alpha of the 2 * mRadiusX + 3 pixels around each pixel, into mRows. The first and the last pixel of a row go
    // on past its ends.
    void BlurRows(const uint8_t *bits, uint32_t stride)
    {
        const int32_t reach = mRadiusX + 1;
        for (int32_t y = 0; y < mHeight; ++y, bits += stride) {
            const auto *const pixels = reinterpret_cast<const uint32_t *>(bits);
            uint32_t *const out = Row(y);
            const uint32_t first = AlphaOf(pixels[0]), last = AlphaOf(pixels[mWidth - 1]);
            // The window of the pixel before the first one.
            uint32_t sum = simhead::SumAlpha(pixels + 1, mRadiusX) + first * static_cast<uint32_t>(mRadiusX + 3);
            sum = simhead::BlurRowStart(out, first, pixels + 1 + mRadiusX, reach + 1, sum, mScaleX);
            const int32_t middle = mWidth - 2 * reach - 1;
            sum = simhead::BlurRowMiddle(out + reach + 1, pixels, pixels + 1 + 2 * reach, middle, sum, mScaleX);
            simhead::BlurRowEnd(out + mWidth - reach, pixels + middle, last, reach, sum, mScaleX);
        }
    }

    // The same down the columns of mRows, back into the picture.
    void BlurDown(uint8_t *bits, uint32_t stride)
    {
        uint32_t *const columns = Columns();
        GZFillDwords(columns, 0, static_cast<uint32_t>(mWidth));
        simhead::AddRowTimes(columns, Row(0), mWidth, static_cast<uint32_t>(mRadiusY + 3));
        for (int32_t y = 1; y <= mRadiusY; ++y) simhead::AddRow(columns, Row(y), mWidth);
        const int32_t reach = mRadiusY + 1;
        for (int32_t y = 0; y < mHeight; ++y, bits += stride)
            simhead::BlurColumns(reinterpret_cast<uint32_t *>(bits), columns, Row(std::max(y - reach - 1, 0)),
                                 Row(std::min(y + reach, mHeight - 1)), mWidth, mScaleY);
    }

    int32_t mWidth, mHeight;
    int32_t mRadiusX, mRadiusY;
    uint32_t mScaleX, mScaleY;
    std::vector<uint32_t> mRows; // the picture's rows, then a row for the sums of the columns
};

} // namespace

// ---- the blur's steps ----

uint32_t __cdecl simhead::SumAlpha(const uint32_t *pixels, int32_t count)
{
    uint32_t sum = 0;
    for (int32_t i = 0; i < count; ++i) sum += AlphaOf(pixels[i]);
    return sum;
}

uint32_t __cdecl simhead::BlurRowStart(uint32_t *out, uint32_t edgeAlpha, const uint32_t *leading, int32_t count,
                                       uint32_t sum, uint32_t scale)
{
    for (int32_t i = 0; i < count; ++i) {
        sum += AlphaOf(leading[i]) - edgeAlpha;
        out[i] = MeanOf(sum, scale);
    }
    return sum;
}

uint32_t __cdecl simhead::BlurRowMiddle(uint32_t *out, const uint32_t *trailing, const uint32_t *leading, int32_t count,
                                        uint32_t sum, uint32_t scale)
{
    for (int32_t i = 0; i < count; ++i) {
        sum += AlphaOf(leading[i]) - AlphaOf(trailing[i]);
        out[i] = MeanOf(sum, scale);
    }
    return sum;
}

uint32_t __cdecl simhead::BlurRowEnd(uint32_t *out, const uint32_t *trailing, uint32_t edgeAlpha, int32_t count,
                                     uint32_t sum, uint32_t scale)
{
    for (int32_t i = 0; i < count; ++i) {
        sum += edgeAlpha - AlphaOf(trailing[i]);
        out[i] = MeanOf(sum, scale);
    }
    return sum;
}

void __cdecl simhead::AddRow(uint32_t *columns, const uint32_t *row, int32_t count)
{
    for (int32_t i = 0; i < count; ++i) columns[i] += row[i];
}

void __cdecl simhead::AddRowTimes(uint32_t *columns, const uint32_t *row, int32_t count, uint32_t times)
{
    for (int32_t i = 0; i < count; ++i) columns[i] += row[i] * times;
}

void __cdecl simhead::BlurColumns(uint32_t *pixels, uint32_t *columns, const uint32_t *trailing, const uint32_t *leading,
                                  int32_t count, uint32_t scale)
{
    for (int32_t i = 0; i < count; ++i) {
        columns[i] += leading[i] - trailing[i];
        pixels[i] = MeanOf(columns[i], scale) << 24;
    }
}

// ---- cTSUIThumbnailFactorySimHeadShadow ----

const void *cTSUIThumbnailFactorySimHeadShadow::OwnVTable() { return &ts2_cTSUIThumbnailFactorySimHeadShadow_vftable; }
const void *cTSUIThumbnailFactorySimHeadShadow::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactorySimHeadShadow_factory_vftable;
}

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactorySimHeadShadow::Create()
{
    return new cTSUIThumbnailFactorySimHeadShadow;
}

cTSUIThumbnailFactorySimHeadShadow::cTSUIThumbnailFactorySimHeadShadow() {}

cTSUIThumbnailFactorySimHeadShadow::~cTSUIThumbnailFactorySimHeadShadow() noexcept {}

void cTSUIThumbnailFactorySimHeadShadow::ResolveKey(cGZPersistResourceKey *key)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    if (neighbors == nullptr) return;
    auto *const neighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(key->instance));
    if (neighbor == nullptr) return;
    auto *const personData = static_cast<cITSObjectSelector *>(neighbor->GetPersonData());
    if (personData == nullptr) return;
    cITSObjectFileRef *const file = personData->GetSourceFileRef();
    if (file == nullptr) return;
    const uint32_t group = file->GetGroup();
    cITSPersistSystem *const persist = PersistSystem();
    if (persist == nullptr) return;

    const cGZPersistResourceKey outfitKey{kOutfitResourceType, group, 1, 0};
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    const bool found = static_cast<uint8_t>(persist->GetResource(&outfitKey.type, cITSSimOutfitData::kInterfaceId,
                                                                 outfit.AsPPVoid(), 0, 0)) != 0;
    const uint32_t ages = found ? outfit->GetAges() : simhead::AgeOf(neighbor);
    *key = {simhead::kKeyType, group, ages << 8, 0};
}

bool cTSUIThumbnailFactorySimHeadShadow::Render(uint32_t instance, uint32_t, uint32_t iid, void **out)
{
    cITSUIThumbnailService *const thumbnails = ThumbnailService();
    if (thumbnails == nullptr) return false;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!thumbnails->GetSimThumbnail(instance, cIGZBuffer::kIid, picture.AsPPVoid())) return false;
    if (picture->Lock(kLockPixels)) {
        ShadowBlur blur(picture->GetWidth(), picture->GetHeight());
        for (int pass = 0; pass < kBlurPasses; ++pass) blur.Pass(picture.Get());
        picture->Unlock(kLockPixels);
    }
    return picture->QueryInterface(iid, out);
}
