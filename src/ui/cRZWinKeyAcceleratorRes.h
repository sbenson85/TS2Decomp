#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResource.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

class cIGZPersistDBSerialRecord;
class cIGZString;
class cIGZWinKeyAccelerator;

// cIGZWinKeyAcceleratorRes (IID 0x42e3ea4b): persistable key-accelerator table resource.
// Slot order matches cRZWinKeyAcceleratorRes's primary vtable 0xe60cc0 (9 slots, no virtual destructor on this face;
// the deleting destructor lives at slot 12 of the cGZPersistResource face at +4).
class cIGZWinKeyAcceleratorRes : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x42e3ea4b;

    virtual bool RegisterResources(cIGZWinKeyAccelerator *accelerator) = 0; // slot 3, 0x9bd670
    virtual bool Read(cIGZPersistDBSerialRecord *record) = 0;               // slot 4, 0x9bd720
    virtual bool Write(cIGZPersistDBSerialRecord *record) = 0;              // slot 5, folded 0x18a7a0
    // Slot 6 does nothing and returns false (0x9bd4b0 -> shared_vf_18a7a0, ret 4).
    virtual bool UnidentifiedSlot6(uint32_t) = 0;                           // slot 6
    virtual bool GetClassName(cIGZString *out) = 0;                         // slot 7, 0x9bd490
    // Slot 8 does nothing and returns false, likewise.
    virtual bool UnidentifiedSlot8(uint32_t) = 0;                           // slot 8
};

// cRZWinKeyAcceleratorRes (standalone shape, 0x28 bytes, /O2):
// Faces in RTTI order: cIGZWinKeyAcceleratorRes at +0 (game vtable 0xe60cc0, 9 slots),
// cGZPersistResource at +4 (game vtable 0xe60ce8, 13 slots, slot 12 deleting destructor 0x9bd36f -> 0x9bd380).
//
// Creation: cGZWinKeyAcceleratorResFactory::CreateResource (0x9bd3c0) alone; while its class factory 0x9b3190 is hooked
// every instance is ours. The slot bodies and the +4 face's adjustor thunks stay hooked at their RVAs through
// cRZWinKeyAcceleratorResAdapters (qualified calls, never virtual dispatch).
class cRZWinKeyAcceleratorRes : public cIGZWinKeyAcceleratorRes, public cGZPersistResource {
public:
    static constexpr uint32_t kOriginalVTable = 0xe60cc0;         // +0 face
    static constexpr uint32_t kOriginalResourceVTable = 0xe60ce8; // +4 face
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kResourceOffset = 0x04;

    static const void *OwnVTable();
    static const void *OwnResourceVTable();

    cRZWinKeyAcceleratorRes();
    ~cRZWinKeyAcceleratorRes() override; // +4 slot 12 deleting destructor 0x9bd36f -> 0x9bd380

    cRZWinKeyAcceleratorRes(const cRZWinKeyAcceleratorRes &) = delete;
    cRZWinKeyAcceleratorRes &operator=(const cRZWinKeyAcceleratorRes &) = delete;

    // cIGZUnknown (both faces; +4 face via compiler adjustor thunks)
    bool QueryInterface(uint32_t riid, void **out) override; // +0 slot 0 0x9bd640, +4 thunk 0x9bd667
    uint32_t AddRef() override;                              // +0 slot 1 folded 0x9a7d10, +4 thunk 0x9a7d18
    uint32_t Release() override;                             // +0 slot 2 0x9bd6e0 -> 0x9b6260, +4 thunk 0x9bd6e8

    // cIGZWinKeyAcceleratorRes
    bool RegisterResources(cIGZWinKeyAccelerator *accelerator) override; // slot 3, 0x9bd670
    bool Read(cIGZPersistDBSerialRecord *record) override;               // slot 4, 0x9bd720
    bool Write(cIGZPersistDBSerialRecord *record) override;              // slot 5, folded 0x18a7a0
    bool UnidentifiedSlot6(uint32_t) override;                           // slot 6, 0x9bd4b0 -> 0x18a7a0
    bool GetClassName(cIGZString *out) override;                         // slot 7, 0x9bd490
    bool UnidentifiedSlot8(uint32_t) override;                           // slot 8, 0x9bd4b0 -> 0x18a7a0

    // 0x9bd4c0 (__stdcall, ret 8): reads the next non-empty line (delimited by '\r' or '\n') from record into out.
    static bool __stdcall ReadLine(cIGZPersistDBSerialRecord *record, std::string *out);

    cGZPersistResource *ResourceFace() { return this; }
    static cRZWinKeyAcceleratorRes *FromResource(cGZPersistResource *face)
    {
        return static_cast<cRZWinKeyAcceleratorRes *>(face);
    }

    std::map<uint32_t, cGZMessage> mAccelerators; // +0x20
};

static_assert(sizeof(cRZWinKeyAcceleratorRes) == cRZWinKeyAcceleratorRes::kSize, "cRZWinKeyAcceleratorRes size");
static_assert(offsetof(cRZWinKeyAcceleratorRes, mAccelerators) == 0x20,
              "cRZWinKeyAcceleratorRes::mAccelerators offset");

struct cRZWinKeyAcceleratorResAdapters {
    using Self = cRZWinKeyAcceleratorRes;

    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);              // 0x9bd640
    static bool __fastcall FaceQueryInterface(cGZPersistResource *face, void *, uint32_t riid,
                                              void **out);                                             // 0x9bd667
    static bool __fastcall RegisterResources(Self *self, void *, cIGZWinKeyAccelerator *accelerator);  // 0x9bd670
    static bool __fastcall Read(Self *self, void *, cIGZPersistDBSerialRecord *record);                // 0x9bd720
    static bool __fastcall GetClassName(Self *self, void *, cIGZString *out);                          // 0x9bd490
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x9bd380
    static Self *__fastcall FaceDeletingDestructor(cGZPersistResource *face, void *, uint32_t flags);  // 0x9bd36f
};

extern "C" const OwnedVTable ts2_cRZWinKeyAcceleratorRes_vftable;
extern "C" const OwnedVTable ts2_cRZWinKeyAcceleratorRes_resource_vftable;
inline const void *cRZWinKeyAcceleratorRes::OwnVTable() { return &ts2_cRZWinKeyAcceleratorRes_vftable; }
inline const void *cRZWinKeyAcceleratorRes::OwnResourceVTable() { return &ts2_cRZWinKeyAcceleratorRes_resource_vftable; }
