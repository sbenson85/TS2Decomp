#include "ui/cTSUIScriptDelayedBufferLoader.h"

#include "gz/cGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZDrawContextEngine.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIScriptServiceRefs.h"

namespace {
// The lock Realize takes on the image while its pixels are lent to the transient buffer (0x40, as in Realize 0x724d73).
constexpr uint32_t kLendLock = 0x40;
constexpr uint32_t kImageResourceIid = 0x06f1568e; // the persist manager's image resource (slot 3 gives the image)
constexpr uint32_t kFormat8888 = 9;                // the only format the buffers lend out: others are converted to it
constexpr uint32_t kFormatDisplay = 1;             // "the display's": the placeholder's
constexpr uint32_t kConvertLock = 0x8010;          // the converted copy is written
constexpr uint32_t kPlaceholderLock = 0x8040;      // the placeholder is drawn on
constexpr uint32_t kFullIntensity = 0xff;        // a colour channel at full strength

// A new buffer of the stock class, written to *out (null when the registry has none).
void MakeBuffer(cIGZBuffer **out) { GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, out); }

// The image, as a buffer (the resource's image is one: the class is the legacy image's whole body).
cIGZBuffer *AsBuffer(cIGZLegacyImage *image) { return reinterpret_cast<cIGZBuffer *>(image); }
} // namespace

cTSUIScriptDelayedBufferLoader::cTSUIScriptDelayedBufferLoader(const cGZPersistResourceKey &key)
    : mImageKey(key), mImage(nullptr), mWidth(0), mHeight(0), mShutDown(false)
{
}

cTSUIScriptDelayedBufferLoader::~cTSUIScriptDelayedBufferLoader()
{
    if (mImage) mImage->Release();
}

// ORIGINAL-BUG: any other id is counted and answered true too, though nothing is written to *out.
bool cTSUIScriptDelayedBufferLoader::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kTargetIid) *out = static_cast<cIGZTransientBufferTarget *>(this);
    AddRef();
    return true;
}

void cTSUIScriptDelayedBufferLoader::Attach(cIGZTransientBuffer *buffer)
{
    ScopedRef ref;
    AcquireDrawSystem(&ref);
    if (auto *const drawSystem = static_cast<cIGZDrawSystem *>(ref.mObject)) drawSystem->AddTransientBuffer(buffer);
    ref.ReleaseObject();
}

void cTSUIScriptDelayedBufferLoader::Detach(cIGZTransientBuffer *buffer)
{
    ScopedRef ref;
    AcquireDrawSystem(&ref);
    if (auto *const drawSystem = static_cast<cIGZDrawSystem *>(ref.mObject)) drawSystem->RemoveTransientBuffer(buffer);
    ref.ReleaseObject();
}

bool cTSUIScriptDelayedBufferLoader::Realize(cIGZTransientBuffer *buffer)
{
    auto *const manager = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());

    // The image from the resource manager: held at last by this loader alone.
    if (cIGZBuffer *const old = mImage) {
        mImage = nullptr;
        old->Release();
    }
    void *object = nullptr;
    if (manager->GetResource(mImageKey, kImageResourceIid, &object, 0, 0))
        mImage = AsBuffer(static_cast<cIGZLegacyImageResource *>(object)->GetImage());
    cIGZLegacyImageResource *const resource = static_cast<cIGZLegacyImageResource *>(object);

    // Only 8888 is lent out: another format is copied into a buffer of that one.
    if (mImage && mImage->GetNativeColorType().format != kFormat8888) {
        cIGZBuffer *const source = mImage;
        mImage = nullptr;
        cIGZBuffer *copy = nullptr;
        MakeBuffer(&copy);
        const uint32_t bits = cGZColorType(kFormat8888).bits;
        const uint32_t height = source->GetHeight();
        const uint32_t width = source->GetWidth();
        if (copy && copy->Init(width, height, kFormat8888, bits) && copy->Lock(kConvertLock)) {
            const cGZRect *const toRect = copy->GetBoundsPtr();
            const cGZRect *const fromRect = source->GetBoundsPtr();
            copy->Blt(source, fromRect, toRect, nullptr);
            copy->Unlock(kConvertLock);
            mImage = copy;
            copy = nullptr;
        }
        if (copy) copy->Release();
        source->Release();
    }

    if (mImage) {
        const cGZRect *const bounds = mImage->GetBoundsPtr();
        mWidth = bounds->right - bounds->left;
        mHeight = bounds->bottom - bounds->top;
    } else {
        // Nothing loaded: a white placeholder of the remembered size, crossed out in red.
        MakeBuffer(&mImage);
        if (mImage) {
            const uint32_t bits = cGZColorType(kFormatDisplay).bits;
            if (mImage->Init(mWidth, mHeight, kFormatDisplay, bits) && mImage->Lock(kPlaceholderLock)) {
                const uint32_t red = mImage->ConvertRGBValueToNative(kFullIntensity, 0, 0);
                const uint32_t white = mImage->ConvertRGBValueToNative(kFullIntensity, kFullIntensity, kFullIntensity);
                mImage->Fill(white, nullptr);
                // ORIGINAL-BUG: the second diagonal's start is (0, width) and its end (height, 0): it is the mirror of
                // the first only in a square image.
                mImage->DrawLine(0, 0, mWidth, mHeight, red, 1);
                mImage->DrawLine(0, mWidth, mHeight, 0, red, 1);
                mImage->Unlock(kPlaceholderLock);
            }
        }
    }

    // Lend the pixels (locked for reading until Commit unlocks them).
    if (mImage) {
        mImage->Lock(kLendLock);
        const uint32_t format = mImage->GetNativeColorType().format;
        const uint32_t height = mImage->GetHeight();
        const uint32_t width = mImage->GetWidth();
        const uint32_t stride = mImage->GetColorSurfaceStride();
        void *const pixels = mImage->GetColorSurfaceBits();
        buffer->SetMemory(pixels, stride, width, height, format, nullptr);
    }
    const bool lent = mImage != nullptr;
    if (resource) resource->Release();
    return lent;
}

void cTSUIScriptDelayedBufferLoader::Commit(cIGZTransientBuffer *buffer)
{
    cIGZBuffer *const view = buffer->GetBuffer();
    mImage->Unlock(kLendLock); // the buffer commits only memory Realize lent it, so there is an image
    const cGZColorType format = view->GetNativeColorType();
    const uint32_t height = view->GetHeight();
    const uint32_t width = view->GetWidth();
    buffer->SetMemory(nullptr, 0, width, height, format.format, nullptr);

    // The unlock above is unchecked; this release checks for null, as RZUnknownSlot::Assign(nullptr) does.
    cIGZBuffer *const image = mImage;
    mImage = nullptr;
    if (image) image->Release();
}

