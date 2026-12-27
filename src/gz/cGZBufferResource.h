#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResource.h"
#include "gz/cIGZBuffer.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSerialRecord;

// cIGZBufferResource (interface id 0x22b9da52): the buffer resource face (+0x1c of cGZBufferResource, vtable 0xe6129c,
// 8 slots). RVAs are 1.18.0.187.
class cIGZBufferResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x22b9da52;

    virtual bool SetBuffer(cIGZBuffer *buffer) = 0;                                                   // slot 3, folded 0x9c3d60
    virtual bool GetBuffer(cIGZBuffer **out) = 0;                                                     // slot 4, 0x9c1f50
    virtual bool QueryBuffer(uint32_t riid, void **out) = 0;                                          // slot 5, folded 0x9c1f70
    virtual bool Read(cIGZPersistDBSerialRecord *record, const cGZColorType *colorType) = 0;          // slot 6, 0x9c3030
    virtual bool Write(cIGZPersistDBSerialRecord *record, uint32_t format) = 0;                       // slot 7, 0x9c3af0
};

// cGZBufferResource: persist resource wrapping a cIGZBuffer (record type 0x62b9da24), 0x24 bytes, /O2.
// Faces in RTTI order: cGZPersistResource at +0 (vtable 0xe61258, 16 slots), cIGZBufferResource at +0x1c (vtable
// 0xe6129c, 8 slots). Constructed inlined in cGZBufferResourceFactory (creates a cGZBuffer via GZCOM); deleting
// destructor 0x9c1df0 releases mBuffer and frees 0x24 bytes.
class cGZBufferResource : public cGZPersistResource, public cIGZBufferResource {
public:
    static constexpr uint32_t kVTable = 0xe61258;
    static constexpr uint32_t kBufferFaceVTable = 0xe6129c;
    static constexpr uint32_t kResourceType = 0x62b9da24;
    static constexpr uint32_t kBufferClsid = 0xc470d325;
    static constexpr uint32_t kWriteFormatCompressed = 2;
    static constexpr uint32_t kWriteFormatBmp = 0x55d4fb53;
    static constexpr uint16_t kBmpMagic = 0x4d42;
    static constexpr uint32_t kBmpFileHeaderSize = 0xe;
    // 14-byte BITMAPFILEHEADER + 40-byte BITMAPINFOHEADER = 54 (0x36) bytes to 24-bit pixel data.
    static constexpr uint32_t kBmpPixelOffset = 0x36;

#pragma pack(push, 1)
    struct BmpFileHeader {
        uint16_t bfType;
        uint32_t bfSize;
        uint16_t bfReserved1;
        uint16_t bfReserved2;
        uint32_t bfOffBits;
    };
#pragma pack(pop)
    static_assert(sizeof(BmpFileHeader) == kBmpFileHeaderSize, "BmpFileHeader size");

    static constexpr uint32_t kMaxPaletteEntries = 256;

    // 40-byte BITMAPINFOHEADER followed by up to 256 BGRA palette entries (matches Win32 BITMAPINFO).
    struct BmpInfoHeader {
        uint32_t biSize;
        int32_t biWidth;
        int32_t biHeight;
        uint16_t biPlanes;
        uint16_t biBitCount;
        uint32_t biCompression;
        uint32_t biSizeImage;
        int32_t biXPelsPerMeter;
        int32_t biYPelsPerMeter;
        uint32_t biClrUsed;
        uint32_t biClrImportant;
    };
    static_assert(sizeof(BmpInfoHeader) == 0x28, "BmpInfoHeader size");

    struct BmpInfoWithPalette {
        BmpInfoHeader header;
        uint32_t palette[kMaxPaletteEntries];
    };
    static_assert(offsetof(BmpInfoWithPalette, palette) == 0x28, "BmpInfoWithPalette palette offset");

    // Header passed to ReadCompressed (0x9c3fa0): 5 dwords matching the compressed stream header.
    struct CompressedHeader {
        uint32_t kind;
        uint32_t dataSize;
        uint32_t width;
        uint32_t height;
        int32_t format;
    };

    static const void *OwnVTable();
    static const void *OwnBufferFaceVTable();

    cGZBufferResource();
    ~cGZBufferResource() override; // slot 12, deleting destructor 0x9c1df0

    // cGZPersistResource (primary face at +0)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9c38b0
    uint32_t AddRef() override { return cGZPersistResource::AddRef(); }
    uint32_t Release() override { return cGZPersistResource::Release(); }

    // Slots 13-15 of the primary vtable (0xe61258) all point to shared_vf_18a7a0 (returns false, ret 4), and nothing
    // calls them.
    virtual bool UnidentifiedSlot13(uint32_t) { return false; }
    virtual bool UnidentifiedSlot14(uint32_t) { return false; }
    virtual bool UnidentifiedSlot15(uint32_t) { return false; }

    // cIGZBufferResource (face at +0x1c)
    bool SetBuffer(cIGZBuffer *buffer) override;                                                   // slot 3, folded 0x9c3d60
    bool GetBuffer(cIGZBuffer **out) override;                                                     // slot 4, 0x9c1f50
    bool QueryBuffer(uint32_t riid, void **out) override;                                          // slot 5, folded 0x9c1f70
    bool Read(cIGZPersistDBSerialRecord *record, const cGZColorType *colorType) override;          // slot 6, 0x9c3030
    bool Write(cIGZPersistDBSerialRecord *record, uint32_t format) override;                       // slot 7, 0x9c3af0

    // Internal codec helpers (non-virtual __thiscall members on cGZBufferResource).
    bool ReadBmp(cIGZPersistDBSerialRecord *record, const cGZColorType *colorType);                // 0x9c3dd0
    bool ReadCompressed(cIGZPersistDBSerialRecord *record, const CompressedHeader *header,
                        const cGZColorType *colorType);                                            // 0x9c3fa0
    bool WriteBmp(cIGZPersistDBSerialRecord *record);                                              // 0x9c4140
    bool WriteCompressed(cIGZPersistDBSerialRecord *record);                                       // 0x9c4310
    bool DecodeBmpPixels(const BmpInfoWithPalette *bitmapInfo, const uint8_t *pixels);             // 0x9c44d0

    cIGZBuffer *mBuffer = nullptr; // +0x20
};

static_assert(sizeof(cGZBufferResource) == 0x24, "cGZBufferResource layout");
static_assert(offsetof(cGZBufferResource, mBuffer) == 0x20, "cGZBufferResource mBuffer offset");

extern "C" const OwnedVTable ts2_cGZBufferResource_vftable;
extern "C" const OwnedVTable ts2_cGZBufferResource_buffer_vftable;
inline const void *cGZBufferResource::OwnVTable() { return &ts2_cGZBufferResource_vftable; }
inline const void *cGZBufferResource::OwnBufferFaceVTable() { return &ts2_cGZBufferResource_buffer_vftable; }

// 0x9cdec0 (__cdecl): converts `buffer` in place to `format` through a temporary GZCOM cGZBuffer when its native
// colour format differs, preserving any transparent colour key.
bool __cdecl ConvertBufferColorFormat(cIGZBuffer *buffer, uint32_t format);

// 0x9b6670 (__stdcall): compresses `srcSize` bytes into `dst` (4-byte total size prefix + RefPack quick stream).
bool __stdcall CompressBuffer(const void *src, uint32_t srcSize, void *dst, uint32_t *outSize);

// 0x9b6860 (__stdcall): decompresses a `CompressBuffer` stream (skips 4-byte size prefix, decodes RefPack into `dst`).
bool __stdcall DecompressBuffer(const void *src, uint32_t srcSize, void *dst, uint32_t dstSize, uint32_t *outSize);

// RVA hook entry points (src/hook/tables/cGZBufferResource.cpp).
struct cGZBufferResourceAdapters {
    using Self = cGZBufferResource;
    using Face = cIGZBufferResource;

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall GetBuffer(Face *face, void *, cIGZBuffer **out);
    static bool __fastcall Read(Face *face, void *, cIGZPersistDBSerialRecord *record, const cGZColorType *colorType);
    static bool __fastcall Write(Face *face, void *, cIGZPersistDBSerialRecord *record, uint32_t format);
    static bool __fastcall ReadBmp(Self *self, void *, cIGZPersistDBSerialRecord *record, const cGZColorType *colorType);
    static bool __fastcall ReadCompressed(Self *self, void *, cIGZPersistDBSerialRecord *record,
                                          const Self::CompressedHeader *header, const cGZColorType *colorType);
    static bool __fastcall WriteBmp(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static bool __fastcall WriteCompressed(Self *self, void *, cIGZPersistDBSerialRecord *record);
    static bool __fastcall DecodeBmpPixels(Self *self, void *, const Self::BmpInfoWithPalette *bitmapInfo,
                                           const uint8_t *pixels);
};
