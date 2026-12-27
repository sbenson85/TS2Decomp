#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResource.h"
#include "gz/cRZCursor.h"

#include <cstddef>
#include <cstdint>

class cIGZPersistDBSerialRecord;

// cIGZCursorResource (interface id 0x88696706): cursor resource face (+0x1c of cRZCursorResource, vtable 0xe61574,
// 7 slots). RVAs are 1.18.0.187.
class cIGZCursorResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x88696706;

    virtual bool SetCursor(cIGZCursor *cursor) = 0;                                   // slot 3, folded 0x9c3d60
    virtual bool GetCursor(void **out) = 0;                                           // slot 4, 0x9c4ad0
    virtual bool QueryCursor(uint32_t riid, void **out) = 0;                          // slot 5, folded 0x9c1f70
    virtual bool LoadFromSerialRecord(cIGZPersistDBSerialRecord *record) = 0;         // slot 6, 0x9c4af0
};

// cRZCursorResource: persist resource wrapping a cIGZCursor (record type 0x686aa4b0), 0x24 bytes, /O2.
// Faces in RTTI order: cGZPersistResource at +0 (vtable 0xe6153c, 13 slots), cIGZCursorResource at +0x1c (vtable
// 0xe61574, 7 slots). Constructed inlined in cRZCursorResourceFactory (creates a cRZCursor via GZCOM); deleting
// destructor 0x9c49a0 releases mCursor and frees 0x24 bytes.
class cRZCursorResource : public cGZPersistResource, public cIGZCursorResource {
public:
    static constexpr uint32_t kVTable = 0xe6153c;
    static constexpr uint32_t kCursorFaceVTable = 0xe61574;
    static constexpr uint32_t kResourceType = 0x686aa4b0;
    static constexpr uint32_t kCursorClsid = 0x286a98a8;

    static const void *OwnVTable();
    static const void *OwnCursorFaceVTable();

    cRZCursorResource();
    ~cRZCursorResource() override; // slot 12, deleting destructor 0x9c49a0

    // cGZPersistResource (primary face at +0)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9c5060
    uint32_t AddRef() override { return cGZPersistResource::AddRef(); }
    uint32_t Release() override { return cGZPersistResource::Release(); }

    // cIGZCursorResource (face at +0x1c)
    bool SetCursor(cIGZCursor *cursor) override;                                      // slot 3, folded 0x9c3d60
    bool GetCursor(void **out) override;                                              // slot 4, 0x9c4ad0
    bool QueryCursor(uint32_t riid, void **out) override;                             // slot 5, folded 0x9c1f70
    bool LoadFromSerialRecord(cIGZPersistDBSerialRecord *record) override;            // slot 6, 0x9c4af0

    cIGZCursor *mCursor = nullptr; // +0x20
};

static_assert(sizeof(cRZCursorResource) == 0x24, "cRZCursorResource layout");
static_assert(offsetof(cRZCursorResource, mCursor) == 0x20, "cRZCursorResource mCursor offset");

extern "C" const OwnedVTable ts2_cRZCursorResource_vftable;
extern "C" const OwnedVTable ts2_cRZCursorResource_cursor_vftable;
inline const void *cRZCursorResource::OwnVTable() { return &ts2_cRZCursorResource_vftable; }
inline const void *cRZCursorResource::OwnCursorFaceVTable() { return &ts2_cRZCursorResource_cursor_vftable; }

// RVA hook entry points (src/hook/tables/cRZCursorResource.cpp).
struct cRZCursorResourceAdapters {
    using Self = cRZCursorResource;
    using Face = cIGZCursorResource;

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall GetCursor(Face *face, void *, void **out);
    static bool __fastcall LoadFromSerialRecord(Face *face, void *, cIGZPersistDBSerialRecord *record);
};
