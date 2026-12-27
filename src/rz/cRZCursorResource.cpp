#include "rz/cRZCursorResource.h"

#include "game/import_slots.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/StaticGetters.h"

#include <windows.h>

#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cRZCursorResource_vftable=??_7cRZCursorResource@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZCursorResource_cursor_vftable=??_7cRZCursorResource@@6BcIGZCursorResource@@@")

namespace {

using Self = cRZCursorResource;
using Face = cIGZCursorResource;
using CreateCursorFn = HCURSOR(WINAPI *)(HINSTANCE, int, int, int, int, const void *, const void *);

constexpr uint32_t kFrameWorkW32Iid = 0x23ea70a1;
constexpr uint32_t kCursorDim = 32;
constexpr uint32_t kCursorMaskBytes = 128;
constexpr uint16_t kCursorTypeIcon = 1;
constexpr uint16_t kCursorTypeCursor = 2;
constexpr uint8_t kMonoColorThreshold = 2;
constexpr int32_t kMonoPaletteBytes = 8;
constexpr uint32_t kCursorColorFormat = 3;
constexpr uint32_t kCursorColorDepth = 16;
constexpr uint8_t kColorKeyMagenta[3] = {0xff, 0x00, 0xff};

uint32_t ByteSwap32(uint32_t v)
{
    return ((v & 0x000000ffu) << 24) | ((v & 0x0000ff00u) << 8) | ((v & 0x00ff0000u) >> 8) | ((v & 0xff000000u) >> 24);
}

// Reads bottom-up 32x32 1bpp XOR and AND planes from an ICO/CUR record and creates a Win32 HCURSOR.
HCURSOR LoadSystemCursor(cIGZPersistDBSerialRecord *record, int32_t hotX, int32_t hotY, uint8_t width, uint8_t height)
{
    record->SeekRelative(kMonoPaletteBytes);
    uint8_t xorMask[kCursorMaskBytes];
    uint8_t andMask[kCursorMaskBytes];
    std::memset(xorMask, 0, sizeof(xorMask));
    std::memset(andMask, 0, sizeof(andMask));

    for (int row = static_cast<int>(kCursorDim) - 1; row >= 0; --row) {
        record->GetFieldUint8Array(&xorMask[row * 4 + 0], 1);
        record->GetFieldUint8Array(&xorMask[row * 4 + 1], 1);
        record->GetFieldUint8Array(&xorMask[row * 4 + 2], 1);
        record->GetFieldUint8Array(&xorMask[row * 4 + 3], 1);
    }
    for (int row = static_cast<int>(kCursorDim) - 1; row >= 0; --row) {
        record->GetFieldUint8Array(&andMask[row * 4 + 0], 1);
        record->GetFieldUint8Array(&andMask[row * 4 + 1], 1);
        record->GetFieldUint8Array(&andMask[row * 4 + 2], 1);
        record->GetFieldUint8Array(&andMask[row * 4 + 3], 1);
    }

    HCURSOR cursorHandle = nullptr;
    void *fwW32Raw = nullptr;
    cIGZFrameWork *const fw = GZCOM()->FrameWork();
    if (fw->QueryInterface(kFrameWorkW32Iid, &fwW32Raw)) {
        auto *const fwW32 = static_cast<cIGZFrameWorkW32 *>(fwW32Raw);
        // ORIGINAL-BUG (0x9c4f3e): if QueryInterface returns true with null out pointer, original jumps
        // to Release() on null; guard both CreateCursor and Release with null check.
        if (fwW32 != nullptr) {
            const auto hInst = static_cast<HINSTANCE>(fwW32->GetWindowsInstance());
            cursorHandle = ImportSlot<CreateCursorFn, &ts2_rva_d9a4c8>()(
                hInst, hotX, hotY, width, height, andMask, xorMask);
            fwW32->Release();
        }
    }
    return cursorHandle;
}

// Decodes a 2-color BGRA palette and bottom-up 32x32 1bpp XOR/AND planes into a 16-bit software cIGZBuffer.
void LoadSoftwareCursor(cIGZPersistDBSerialRecord *record, cIGZBuffer *buffer, uint32_t transparentColor)
{
    uint32_t palette[2] = {};
    for (int i = 0; i < 2; ++i) {
        uint8_t b = 0, g = 0, r = 0, unused = 0;
        record->GetFieldUint8Array(&b, 1);
        record->GetFieldUint8Array(&g, 1);
        record->GetFieldUint8Array(&r, 1);
        record->GetFieldUint8Array(&unused, 1);
        palette[i] = buffer->ConvertRGBValueToNative(r, g, b);
    }

    for (int y = static_cast<int>(kCursorDim) - 1; y >= 0; --y) {
        uint32_t rowBits = 0;
        record->GetFieldUint32Array(&rowBits, 1);
        rowBits = ByteSwap32(rowBits);
        for (int x = static_cast<int>(kCursorDim) - 1; x >= 0; --x) {
            buffer->SetPixel(static_cast<uint32_t>(x), static_cast<uint32_t>(y), palette[rowBits & 1u]);
            rowBits >>= 1;
        }
    }

    for (int y = static_cast<int>(kCursorDim) - 1; y >= 0; --y) {
        uint32_t maskBits = 0;
        record->GetFieldUint32Array(&maskBits, 1);
        maskBits = ByteSwap32(maskBits);
        for (int x = static_cast<int>(kCursorDim) - 1; x >= 0; --x) {
            if ((maskBits & 1u) != 0) {
                buffer->SetPixel(static_cast<uint32_t>(x), static_cast<uint32_t>(y), transparentColor);
            }
            maskBits >>= 1;
        }
    }
}

} // namespace

Self::cRZCursorResource()
{
    void *created = nullptr;
    GZCOM()->GetClassObject(kCursorClsid, cIGZCursor::kIid, &created);
    mCursor = static_cast<cIGZCursor *>(created);
}

Self::~cRZCursorResource()
{
    if (mCursor != nullptr) mCursor->Release();
    mCursor = nullptr;
}

bool Self::QueryInterface(uint32_t riid, void **out)
{
    if (mCursor != nullptr && mCursor->QueryInterface(riid, out)) return true;
    if (riid != cIGZCursorResource::kIid) return cGZPersistResource::QueryInterface(riid, out);
    if (out == nullptr) return false;
    *out = static_cast<cIGZCursorResource *>(this);
    AddRef();
    return true;
}

bool Self::SetCursor(cIGZCursor *cursor)
{
    if (cursor != nullptr) cursor->AddRef();
    if (mCursor != nullptr) mCursor->Release();
    mCursor = cursor;
    return true;
}

bool Self::GetCursor(void **out)
{
    if (mCursor == nullptr) return false;
    return mCursor->QueryInterface(cIGZCursor::kIid, out);
}

bool Self::QueryCursor(uint32_t riid, void **out)
{
    if (mCursor == nullptr) return false;
    return mCursor->QueryInterface(riid, out);
}

// Parses a Win32 ICO/CUR record:
//   ICONDIR (6 bytes):       uint16 reserved (0), uint16 type (1=ICO, 2=CUR), uint16 count (>= 1)
//   ICONDIRENTRY (first):    uint8 width, uint8 height, uint8 colorCount, uint8 reserved,
//                            [uint16 hotX, uint16 hotY if type == CUR], uint32 bytesInRes, uint32 imageOffset
//   Image at imageOffset:    BITMAPINFOHEADER (skipped via bytesInRes - (w*h)/4 - 8), 8-byte BGRA palette,
//                            32x32 1bpp bottom-up XOR mask (128 bytes), 32x32 1bpp bottom-up AND mask (128 bytes).
bool Self::LoadFromSerialRecord(cIGZPersistDBSerialRecord *record)
{
    cIGZBuffer *buffer = mCursor->GetCursorBuffer();
    const bool useSystem = mCursor->UsesSystemCursor();
    if (!useSystem) {
        GetGraphicSystem()->CreateBuffer(&buffer);
    }

    uint16_t reserved = 0;
    uint16_t type = 0;
    uint16_t count = 0;
    record->GetFieldUint16Array(&reserved, 1);
    record->GetFieldUint16Array(&type, 1);
    record->GetFieldUint16Array(&count, 1);

    if (reserved == 0 && (type == kCursorTypeCursor || type == kCursorTypeIcon) && count >= 1) {
        uint8_t width = 0;
        uint8_t height = 0;
        uint8_t colorCount = 0;
        record->GetFieldUint8Array(&width, 1);
        record->GetFieldUint8Array(&height, 1);
        record->GetFieldUint8Array(&colorCount, 1);
        record->SeekRelative(1);

        uint16_t hotXRaw = 0;
        uint16_t hotYRaw = 0;
        if (type == kCursorTypeCursor) {
            record->GetFieldUint16Array(&hotXRaw, 1);
            record->GetFieldUint16Array(&hotYRaw, 1);
        }
        const int32_t hotX = (hotXRaw <= width) ? static_cast<int32_t>(hotXRaw) : 0;
        const int32_t hotY = (hotYRaw <= height) ? static_cast<int32_t>(hotYRaw) : 0;

        uint32_t bytesInRes = 0;
        uint32_t imageOffset = 0;
        record->GetFieldUint32Array(&bytesInRes, 1);
        const int32_t bitmapHeaderSkip = static_cast<int32_t>(
            bytesInRes - ((static_cast<uint32_t>(width) * static_cast<uint32_t>(height)) >> 2) -
            static_cast<uint32_t>(kMonoPaletteBytes));
        record->GetFieldUint32Array(&imageOffset, 1);
        record->SeekAbsolute(imageOffset);

        uint32_t transparentColor = 0;
        if (!useSystem) {
            // ORIGINAL-BUG (0x9c4d19): original dereferences `buffer` without checking whether CreateBuffer succeeded.
            if (buffer == nullptr) {
                mCursor->SetCursorBuffer(nullptr);
                return false;
            }
            buffer->Init(width, height, kCursorColorFormat, kCursorColorDepth);
            transparentColor =
                buffer->ConvertRGBValueToNative(kColorKeyMagenta[0], kColorKeyMagenta[1], kColorKeyMagenta[2]);
            buffer->SetTransparency(transparentColor);
        }

        if (colorCount <= kMonoColorThreshold && width == kCursorDim && height == kCursorDim) {
            record->SeekRelative(bitmapHeaderSkip);

            if (useSystem) {
                HCURSOR const cursorHandle = LoadSystemCursor(record, hotX, hotY, width, height);
                mCursor->SetCursorHandle(cursorHandle);
                return cursorHandle != nullptr;
            }

            LoadSoftwareCursor(record, buffer, transparentColor);
        }
    }

    mCursor->SetCursorBuffer(buffer);
    return buffer != nullptr;
}

// ---- RVA hook adapters ----

using Adapters = cRZCursorResourceAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::GetCursor(Face *face, void *, void **out)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::GetCursor(out);
}

bool __fastcall Adapters::LoadFromSerialRecord(Face *face, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return static_cast<Self &>(*face).Self::LoadFromSerialRecord(record);
}
