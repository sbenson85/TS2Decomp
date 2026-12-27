#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBSerialRecord.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>

// cGZDBRecordBitmapRes: read-only serial record backed by a Win32 RT_BITMAP resource with a synthesised 14-byte
// BITMAPFILEHEADER prepended (0x50 bytes, /O2). Constructed on the stack inside cGZBufferResourceFactory's bitmap
// resource readers (0x9c2b20, 0x9c2610). RVAs are 1.18.0.187.
//
// Faces in RTTI order (inherited from cGZPersistDBSerialRecord):
//   +0     cIGZPersistDBSerialRecord  0xe612c0 (65 slots)
//   +4     cGZPersistDBRecord         0xe613c8 (21 slots)
//   +0x20  cRZOStream                 0xe61420 (24 slots)
//   +0x30  cRZIStream                 0xe61484 (24 slots)
class cGZDBRecordBitmapRes : public cGZPersistDBSerialRecord {
public:
    static constexpr uint32_t kVTable = 0xe612c0;
    static constexpr uint32_t kRecordVTable = 0xe613c8;
    static constexpr uint32_t kOStreamVTable = 0xe61420;
    static constexpr uint32_t kIStreamVTable = 0xe61484;

    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    cGZDBRecordBitmapRes();
    ~cGZDBRecordBitmapRes() noexcept(false) override; // 0x9c1d60; deleting destructor 0x9c1e70 (frees 0x50)

    bool GetFieldVoid(void *dst, uint32_t size) override;                // slot 27, 0x9c1f90
    bool SetFieldVoid(const void *, uint32_t) override { return false; } // slot 51, folded 0x1474b0
    uint32_t GetSize() override;                                         // slot 52, 0x9c1fe0
    bool SetSize(uint32_t) override { return false; }                    // slot 53, folded 0x18a7a0
    // ORIGINAL-BUG (0xe612c0 slot 54 -> 0x145520): returns mSize (+0x48) rather than mPosition (+0x4c).
    uint32_t GetPosition() override { return mSize; }                    // slot 54, folded 0x145520
    virtual bool OpenBitmapResource(HMODULE module, uint32_t resourceId); // slot 62, 0x9c2040
    virtual bool GetDataSize(uint32_t *out);                             // slot 63, 0x9c1ff0
    virtual bool AdvancePosition(int32_t offset);                        // slot 64, 0x9c3db0

    uint8_t *mData = nullptr; // +0x44
    uint32_t mSize = 0;       // +0x48
    uint32_t mPosition = 0;   // +0x4c
};

static_assert(sizeof(cGZDBRecordBitmapRes) == 0x50, "cGZDBRecordBitmapRes layout");
static_assert(offsetof(cGZDBRecordBitmapRes, mData) == 0x44, "cGZDBRecordBitmapRes mData offset");
static_assert(offsetof(cGZDBRecordBitmapRes, mSize) == 0x48, "cGZDBRecordBitmapRes mSize offset");
static_assert(offsetof(cGZDBRecordBitmapRes, mPosition) == 0x4c, "cGZDBRecordBitmapRes mPosition offset");

extern "C" const OwnedVTable ts2_cGZDBRecordBitmapRes_vftable;
extern "C" const OwnedVTable ts2_cGZDBRecordBitmapRes_record_vftable;
extern "C" const OwnedVTable ts2_cGZDBRecordBitmapRes_ostream_vftable;
extern "C" const OwnedVTable ts2_cGZDBRecordBitmapRes_istream_vftable;
inline const void *cGZDBRecordBitmapRes::OwnVTable() { return &ts2_cGZDBRecordBitmapRes_vftable; }
inline const void *cGZDBRecordBitmapRes::OwnRecordVTable() { return &ts2_cGZDBRecordBitmapRes_record_vftable; }
inline const void *cGZDBRecordBitmapRes::OwnOStreamVTable() { return &ts2_cGZDBRecordBitmapRes_ostream_vftable; }
inline const void *cGZDBRecordBitmapRes::OwnIStreamVTable() { return &ts2_cGZDBRecordBitmapRes_istream_vftable; }

// RVA hook entry points (src/hook/tables/cGZBufferResource.cpp).
struct cGZDBRecordBitmapResAdapters {
    using Self = cGZDBRecordBitmapRes;

    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall GetFieldVoid(Self *self, void *, void *dst, uint32_t size);
    static uint32_t __fastcall GetSize(Self *self, void *);
    static bool __fastcall OpenBitmapResource(Self *self, void *, HMODULE module, uint32_t resourceId);
    static bool __fastcall GetDataSize(Self *self, void *, uint32_t *out);
    static bool __fastcall AdvancePosition(Self *self, void *, int32_t offset);
};
