#pragma once
#include "sg/cIAnimRequest.h"

#include <cstddef>
#include <cstdint>

// nTSSG::cAnimEventCB (class id 0x6c9eaf29, iid 0x6c9eaf21, vtable 0xdb3edc, 0x10 bytes; lane 261215t): animation event
// callback carried by cAnimRequest. Holds an object id (+4) and flags (+8); when fired with flag bit 0 set, looks up
// the object in TSGlobals()->GetObjectTable() and marks its placement dirty (cTSObject::MarkPlacementDirty, slot 221).
//
// Plain single inheritance from cIAnimEventCB -> cIGZUnknown (no virtual bases). Folded cross-family bodies (AddRef
// 0x15e520, Release 0x1f5100, SetEventId 0x2b7070, SetFlags 0x14a260) are overridden natively and never hooked.
namespace nTSSG {

class cAnimEventCB : public cIAnimEventCB {
public:
    static constexpr uint32_t kVTable = 0xdb3edc;
    static constexpr uint32_t kSize = 0x10;

    cAnimEventCB();                     // 0x2b6ef0
    virtual ~cAnimEventCB();            // slot 8: deleting destructor 0x2b6f20, destructor body 0x2b6f10
    cAnimEventCB(const cAnimEventCB &) = delete;
    cAnimEventCB &operator=(const cAnimEventCB &) = delete;

    // 0x2b6f40 (COM factory): allocates and constructs a cAnimEventCB.
    static cAnimEventCB *__cdecl Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0x2b7000
    uint32_t AddRef() override;                             // slot 1 (0x15e520, shared)
    uint32_t Release() override;                            // slot 2 (0x1f5100, shared)

    // cIAnimEventCB
    void SetEventId(int16_t id) override;                   // slot 3 (0x2b7070, shared)
    void SetFlags(uint32_t flags) override;                 // slot 4 (0x14a260, shared)
    bool Fire() override;                                   // slot 5, 0x2b6fc0
    bool Write(ifaces::cIGZOStream *stream) override;       // slot 6, 0x2b7030
    bool Read(ifaces::cIGZIStream *stream) override;        // slot 7, 0x2b6f70

    int16_t mObjectId = 0;   // +0x04
    uint32_t mFlags = 0;     // +0x08
    uint32_t mRefCount = 0;  // +0x0c
};

static_assert(sizeof(cAnimEventCB) == cAnimEventCB::kSize && offsetof(cAnimEventCB, mObjectId) == 0x04 &&
                  offsetof(cAnimEventCB, mFlags) == 0x08 && offsetof(cAnimEventCB, mRefCount) == 0x0c,
              "cAnimEventCB layout");

struct cAnimEventCBAdapters {
    static cAnimEventCB *__fastcall DeletingDestructor(cAnimEventCB *self, void *, uint32_t flags); // 0x2b6f20
    static bool __fastcall QueryInterface(cAnimEventCB *self, void *, uint32_t iid, void **out);    // 0x2b7000
    static bool __fastcall Fire(cAnimEventCB *self, void *);                                        // 0x2b6fc0
    static bool __fastcall Write(cAnimEventCB *self, void *, ifaces::cIGZOStream *stream);          // 0x2b7030
    static bool __fastcall Read(cAnimEventCB *self, void *, ifaces::cIGZIStream *stream);           // 0x2b6f70
};

extern "C" const uint8_t AN_cAnimEventCB_Constructor; // 0x2b6ef0

} // namespace nTSSG
