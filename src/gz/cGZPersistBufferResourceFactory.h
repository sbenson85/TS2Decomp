#pragma once
#include "gz/cGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZString;
class cIGZUnknown;
namespace ifaces {
class cIGZPersistDBSerialRecord;
} // namespace ifaces

// cGZPersistBufferResourceFactory: the persist factory of image resources (record type 0x856ddbac, cGZPersistBufferResource,
// 0x3c bytes), 0x1c bytes. Base cGZPersistResourceFactory (0x10 bytes, ours), then cIGZPersistBufferResourceFactory
// at +0x10 (iid 0x656ddc26, vtable 0xe604c8) with a default colour type after it. Primary vtable 0xe60494.
// Real polymorphic class: the compiler emits both vtables and the face's adjustor thunks; its RVAs are hooked through
// cGZPersistBufferResourceFactoryAdapters. RVAs 1.18.0.187.
//
// The resource (cGZPersistBufferResource, ours): +0 cGZPersistResource (slot 5 the record type), +0x1c its
// cIGZPersistBufferResource face (slot 3 GetBuffer, AddRef'd), +0x20 its cIGZBuffer, +0x28 / +0x2c the colour type it was
// built with. Built by 0x9b64a0 (this, format, bits) and destroyed by 0x9b6590.
//
// Records: an image record is a Windows BMP or a TGA file (ReadRecord tries the BMP reader 0x9b6930, rewinds, then the TGA
// reader 0x9b77b0). A buffer written by WriteBuffer: uint32 kind (1 raw, 2 compressed), uint32 data size, uint32 width,
// uint32 height, sint32 colour format, then the pixel rows packed (compressed: through 0x9b6670, read back by 0x9b6860).
// ReadBuffer also reads the older kind 0x856ddbac: uint32 width, height, then width * height uint32 pixels set one by one.
class cIGZPersistBufferResourceFactory : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x656ddc26;
    // slot 3, 0x9b6f60 (ret 0x18): a new resource in colour type {1, 0} filled from the BMP file at `path`
    // (0x9b6c30, given a3..a6), then asked for its cIGZBuffer into `out`.
    virtual bool NewBufferFromFile(cIGZString *path, void **out, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) = 0;
    // Slot 4 is the folded stub 0x1474b0 (returns false, ret 8); nothing calls it.
    virtual bool UnidentifiedSlot4(uint32_t, uint32_t) = 0;
    // slot 5, 0x9b7060 (ret 0x18): a 24-bit bitmap resource of the exe (LoadImageA, id = low word of `id`) into a new
    // cGZBuffer of colour type {format, bits}; only bits 16 is supported (each pixel through slot 30).
    virtual bool NewBufferFromBitmap(uint32_t id, cIGZBuffer **out, uint32_t a3, uint32_t format, uint32_t bits, uint32_t a6) = 0;
    // slot 6, 0x9b7280 (ret 0xc): a buffer from `record` (the format above) into a new cGZBuffer.
    virtual bool ReadBuffer(cIGZBuffer **out, ifaces::cIGZPersistDBSerialRecord *record, uint32_t a3) = 0;
    // slot 7, 0x9b7d40 (ret 0xc): `buffer` to `record`, compressed when `compress`.
    virtual bool WriteBuffer(cIGZBuffer *buffer, ifaces::cIGZPersistDBSerialRecord *record, bool compress) = 0;
    // slot 8, 0x9b8120 (ret 8): the colour type slot 9 creates resources in.
    virtual void SetColorType(uint32_t format, uint32_t bits) = 0;
};

class cGZPersistBufferResourceFactory : public cGZPersistResourceFactory, public cIGZPersistBufferResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe60494;
    static constexpr uint32_t kFaceVTable = 0xe604c8;
    static constexpr uint32_t kIid = cIGZPersistBufferResourceFactory::kIid; // cIGZPersistBufferResourceFactory
    static constexpr uint32_t kResourceType = 0x856ddbac; // image records
    static constexpr size_t kResourceSize = 0x3c;         // cGZPersistBufferResource
    static constexpr uint32_t kBufferIid = 0x20732180;    // cIGZBuffer
    static constexpr uint32_t kBufferClsid = 0xc470d325;  // the GZCOM class of a plain cGZBuffer

    cGZPersistBufferResourceFactory() = default;           // 0x9b6560: colour type {1, 0}
    ~cGZPersistBufferResourceFactory() override = default; // slot 7 the deleting destructor 0x9b6650
    // 0x9b3430: a new one, not counted; its buffer factory face (the COM director's class 0x656ddc30).
    static cIGZPersistBufferResourceFactory *__cdecl Create();

    // cGZPersistResourceFactory (primary vtable)
    bool QueryInterface(uint32_t riid, void **out) override;                              // slot 0, 0x9b7d00
    uint32_t AddRef() override { return cGZPersistResourceFactory::AddRef(); }            // slot 1
    uint32_t Release() override { return cGZPersistResourceFactory::Release(); }          // slot 2
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t format,
                              uint32_t a5) override;                                       // slot 4, 0x9b6740
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;                // slot 9, 0x9b6710
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 10, 0x9b7fa0

    // cIGZPersistBufferResourceFactory (face at +0x10)
    bool NewBufferFromFile(cIGZString *path, void **out, uint32_t a3, uint32_t a4, uint32_t a5,
                           uint32_t a6) override;                                          // slot 3, 0x9b6f60
    bool UnidentifiedSlot4(uint32_t, uint32_t) override { return false; }                 // slot 4, folded 0x1474b0
    bool NewBufferFromBitmap(uint32_t id, cIGZBuffer **out, uint32_t a3, uint32_t format, uint32_t bits,
                             uint32_t a6) override;                                        // slot 5, 0x9b7060
    bool ReadBuffer(cIGZBuffer **out, ifaces::cIGZPersistDBSerialRecord *record,
                    uint32_t a3) override;                                                 // slot 6, 0x9b7280
    bool WriteBuffer(cIGZBuffer *buffer, ifaces::cIGZPersistDBSerialRecord *record,
                     bool compress) override;                                              // slot 7, 0x9b7d40
    void SetColorType(uint32_t format, uint32_t bits) override;                            // slot 8, 0x9b8120

    uint32_t mFormat = 1; // +0x14 (CreateBuffer's format for slot 9)
    uint32_t mBits = 0;   // +0x18 (stored, never read in the class)
};

static_assert(sizeof(cGZPersistBufferResourceFactory) == 0x1c, "cGZPersistBufferResourceFactory layout");
static_assert(offsetof(cGZPersistBufferResourceFactory, mFormat) == 0x14, "cGZPersistBufferResourceFactory layout");
static_assert(offsetof(cGZPersistBufferResourceFactory, mBits) == 0x18, "cGZPersistBufferResourceFactory layout");

// The RVA hooks' entry points for the primary and face vtable slots (slot 7 is the deleting destructor, 0x9b6650).
struct cGZPersistBufferResourceFactoryAdapters {
    using Self = cGZPersistBufferResourceFactory;
    using Face = cIGZPersistBufferResourceFactory;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static bool __fastcall CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t format,
                                                uint32_t a5);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out);
    static bool __fastcall ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall NewBufferFromFile(Face *face, void *, cIGZString *path, void **out, uint32_t a3, uint32_t a4,
                                             uint32_t a5, uint32_t a6);
    static bool __fastcall NewBufferFromBitmap(Face *face, void *, uint32_t id, cIGZBuffer **out, uint32_t a3, uint32_t format,
                                               uint32_t bits, uint32_t a6);
    static bool __fastcall ReadBuffer(Face *face, void *, cIGZBuffer **out, ifaces::cIGZPersistDBSerialRecord *record,
                                      uint32_t a3);
    static bool __fastcall WriteBuffer(Face *face, void *, cIGZBuffer *buffer, ifaces::cIGZPersistDBSerialRecord *record,
                                       bool compress);
    static void __fastcall SetColorType(Face *face, void *, uint32_t format, uint32_t bits);
};
