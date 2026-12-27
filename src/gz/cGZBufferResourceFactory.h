#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceFactory.h"
#include "gz/cIGZBuffer.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <deque>

class cIGZPersistDBSerialRecord;
class cIGZString;

// cIGZBufferResourceFactory (interface id 0xa2c72982): face at +0x10 of cGZBufferResourceFactory (vtable 0xe61220,
// 13 slots). RVAs are 1.18.0.187.
class cIGZBufferResourceFactory : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xa2c72982;

    virtual bool ReadBufferFromFile(const cIGZString *path, cIGZBuffer **out, uint32_t unused3,
                                    const cGZColorType *colorType, uint32_t unused5) = 0;         // slot 3, 0x9c2100
    virtual bool WriteBufferToFile(const cIGZString *path, cIGZBuffer *buffer) = 0;               // slot 4, 0x9c3960
    virtual bool ReadBufferFromBitmapResource(HMODULE module, uint32_t resourceId,
                                              cIGZBuffer **out) = 0;                              // slot 5, 0x9c2b20
    virtual bool ReadBufferFromModuleBitmapResource(uint32_t resourceId, cIGZBuffer **out,
                                                    uint32_t unused3, const cGZColorType *colorType,
                                                    uint32_t unused5) = 0;                        // slot 6, 0x9c2610
    virtual bool ReadBufferFromRecord(cIGZBuffer **out, cIGZPersistDBSerialRecord *record,
                                      uint32_t unused3) = 0;                                      // slot 7, 0x9c33e0
    virtual bool WriteBufferToRecord(cIGZBuffer *buffer, cIGZPersistDBSerialRecord *record) = 0;  // slot 8, 0x9c3b60
    virtual void SetColorType(const cGZColorType &colorType) = 0;                                 // slot 9, 0x9c3d90
    virtual bool PushWriteFormat(uint32_t format) = 0;                                            // slot 10, 0x9c3820
    virtual bool PopWriteFormat() = 0;                                                            // slot 11, 0x9c3800
    virtual uint32_t GetWriteFormat() = 0;                                                        // slot 12, 0x9c2010
};

// cGZBufferResourceFactory: persist resource factory for cGZBufferResource (record type 0x62b9da24), 0x30 bytes, /O2.
// Faces in RTTI order: cGZPersistResourceFactory at +0 (vtable 0xe611ec, 12 slots), cIGZBufferResourceFactory at +0x10
// (vtable 0xe61220, 13 slots). Constructor 0x9c1c70 sets default colour type {3, 16} and pushes write format 2 onto the
// deque; deleting destructor 0x9c1e40 frees 0x30 bytes.
class cGZBufferResourceFactory : public cGZPersistResourceFactory, public cIGZBufferResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe611ec;
    static constexpr uint32_t kFactoryFaceVTable = 0xe61220;
    static constexpr uint32_t kResourceType = 0x62b9da24;
    static constexpr uint32_t kDefaultWriteFormat = 2;

    static const void *OwnVTable();
    static const void *OwnFactoryFaceVTable();

    cGZBufferResourceFactory();           // 0x9c1c70
    ~cGZBufferResourceFactory() override; // slot 7, deleting destructor 0x9c1e40
    static cGZPersistResourceFactory *__cdecl Create(); // 0x9b3410: a new one, not counted (the COM director's class 0x22b9da43)

    // cGZPersistResourceFactory (primary face at +0)
    bool QueryInterface(uint32_t riid, void **out) override;                              // slot 0, 0x9c3920
    uint32_t AddRef() override { return cGZPersistResourceFactory::AddRef(); }            // slot 1
    uint32_t Release() override { return cGZPersistResourceFactory::Release(); }          // slot 2
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;               // slot 9, 0x9c1e90
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override;  // slot 10, 0x9c3c90
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 11, 0x9c3cf0

    // cIGZBufferResourceFactory (face at +0x10)
    bool ReadBufferFromFile(const cIGZString *path, cIGZBuffer **out, uint32_t unused3,
                            const cGZColorType *colorType, uint32_t unused5) override;    // slot 3, 0x9c2100
    bool WriteBufferToFile(const cIGZString *path, cIGZBuffer *buffer) override;          // slot 4, 0x9c3960
    bool ReadBufferFromBitmapResource(HMODULE module, uint32_t resourceId,
                                      cIGZBuffer **out) override;                         // slot 5, 0x9c2b20
    bool ReadBufferFromModuleBitmapResource(uint32_t resourceId, cIGZBuffer **out,
                                            uint32_t unused3, const cGZColorType *colorType,
                                            uint32_t unused5) override;                   // slot 6, 0x9c2610
    bool ReadBufferFromRecord(cIGZBuffer **out, cIGZPersistDBSerialRecord *record,
                              uint32_t unused3) override;                                 // slot 7, 0x9c33e0
    bool WriteBufferToRecord(cIGZBuffer *buffer, cIGZPersistDBSerialRecord *record) override; // slot 8, 0x9c3b60
    void SetColorType(const cGZColorType &colorType) override;                            // slot 9, 0x9c3d90
    bool PushWriteFormat(uint32_t format) override;                                       // slot 10, 0x9c3820
    bool PopWriteFormat() override;                                                       // slot 11, 0x9c3800
    uint32_t GetWriteFormat() override;                                                   // slot 12, 0x9c2010

    cGZColorType mColorType = {3, 16};        // +0x14
    std::deque<uint32_t> mWriteFormatStack;   // +0x1c (0x14 bytes: proxy, map, mapsize, off, size)
};

static_assert(sizeof(std::deque<uint32_t>) == 0x14, "std::deque<uint32_t> layout");
static_assert(sizeof(cGZBufferResourceFactory) == 0x30, "cGZBufferResourceFactory layout");
static_assert(offsetof(cGZBufferResourceFactory, mColorType) == 0x14, "cGZBufferResourceFactory mColorType offset");
static_assert(offsetof(cGZBufferResourceFactory, mWriteFormatStack) == 0x1c,
              "cGZBufferResourceFactory mWriteFormatStack offset");

extern "C" const OwnedVTable ts2_cGZBufferResourceFactory_vftable;
extern "C" const OwnedVTable ts2_cGZBufferResourceFactory_factory_vftable;
inline const void *cGZBufferResourceFactory::OwnVTable() { return &ts2_cGZBufferResourceFactory_vftable; }
inline const void *cGZBufferResourceFactory::OwnFactoryFaceVTable() { return &ts2_cGZBufferResourceFactory_factory_vftable; }

// RVA hook entry points (src/hook/tables/cGZBufferResource.cpp).
struct cGZBufferResourceFactoryAdapters {
    using Self = cGZBufferResourceFactory;
    using Face = cIGZBufferResourceFactory;

    static Self *__fastcall Construct(void *memory, void *);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall CreateResource(Self *self, void *, uint32_t type, uint32_t riid, void **out);
    static bool __fastcall ReadRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall WriteRecord(Self *self, void *, cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);
    static bool __fastcall ReadBufferFromFile(Face *face, void *, const cIGZString *path, cIGZBuffer **out, uint32_t unused3,
                                              const cGZColorType *colorType, uint32_t unused5);
    static bool __fastcall WriteBufferToFile(Face *face, void *, const cIGZString *path, cIGZBuffer *buffer);
    static bool __fastcall ReadBufferFromBitmapResource(Face *face, void *, HMODULE module, uint32_t resourceId,
                                                        cIGZBuffer **out);
    static bool __fastcall ReadBufferFromModuleBitmapResource(Face *face, void *, uint32_t resourceId, cIGZBuffer **out,
                                                              uint32_t unused3, const cGZColorType *colorType,
                                                              uint32_t unused5);
    static bool __fastcall ReadBufferFromRecord(Face *face, void *, cIGZBuffer **out, cIGZPersistDBSerialRecord *record,
                                                uint32_t unused3);
    static bool __fastcall WriteBufferToRecord(Face *face, void *, cIGZBuffer *buffer, cIGZPersistDBSerialRecord *record);
    static void __fastcall SetColorType(Face *face, void *, const cGZColorType &colorType);
    static bool __fastcall PushWriteFormat(Face *face, void *, uint32_t format);
    static bool __fastcall PopWriteFormat(Face *face, void *);
    static uint32_t __fastcall GetWriteFormat(Face *face, void *);
};
