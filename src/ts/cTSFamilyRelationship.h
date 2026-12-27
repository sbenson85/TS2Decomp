#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// cTSFamilyRelationship: one sim's family ties (the per-sim record of the FAMT resource that
// cTSFamilyRelationshipArray, class id 0x8c870743, keeps per sim id). A multimap from tie type to the other sim's id.
// RTTI bases: cITSFamilyRelationship (+0), cIGZPersistResource (+4), cIGZSerializable (+8), each a cIGZUnknown.
// 0x28 bytes; constructor 0x4f1fd0, factory 0x4f2680 (registered by the cTSSimCOMDirector constructor), no separate
// destructor: Release (slot 2) has it inlined. Vtables 0xdce04c (+0, 15 slots), 0xdce08c (+4, 12 slots,
// all folded/thunks), 0xdce0c0 (+8, 6 slots). All functions are /O2 ("speed": any .cpp but *.size.cpp).
// Layout and signatures are recorded in the shared Ghidra program (lane CB): structs cTSFamilyRelationship,
// cTSFamilyRelationshipSerialFace, FamilyTieMap, FamilyTieNode, FamilyTie, SimIdVector, cGZPersistResourceKey.
// RVAs are 1.18.0.187.

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// Tie types (the multimap's key; compared as signed int). 0/1 and 2 hold one sim each, 3 and 4 a list.
// cTSFamilyRelationshipArray vf9 (0x4f2280) shows the roles: a child gets its parent as 0, or 1 when 0 is taken;
// the parent gets the child as 4; 2 is mutual and exclusive; 3 is mutual. Mother/father: SimPE's FAMT names (tentative).
enum FamilyTieType : int32_t {
    kFamilyTieMother = 0,
    kFamilyTieFather = 1,
    kFamilyTieSpouse = 2,
    kFamilyTieSibling = 3,
    kFamilyTieChild = 4,
};

// MSVC 14.40 std::multimap, as in the game: node 0x18 bytes (left/parent/right, colour +0xc, nil +0xd, type +0x10,
// sim id +0x14). Sibling and child ties repeat their key; new nodes go after equal keys (upper-bound insert).
using FamilyTieMap = std::multimap<int32_t, uint16_t>;
static_assert(sizeof(FamilyTieMap) == 8);

// What GetChildren / GetSiblings append to: a vector in the allocator service's memory (its push_back reallocation is
// 0x256300, shared with cTSFamilyManager::GetFamilyIds' vector of the same type).
using SimIdVector = std::vector<uint16_t, GZServiceAllocator<uint16_t>>;
static_assert(sizeof(SimIdVector) == 12);

// cITSFamilyRelationship (interface id 0x6c870723).
class cITSFamilyRelationship : public cIGZUnknown {
public:
    virtual bool GetTie(int32_t type, uint16_t *outSim) = 0;     // slot 3
    virtual bool GetTieType(uint16_t sim, int32_t *outType) = 0; // slot 4
    virtual bool GetChildren(SimIdVector *out) = 0;              // slot 5
    virtual bool GetSiblings(SimIdVector *out) = 0;              // slot 6
    virtual bool SetTie(int32_t type, uint16_t sim) = 0;         // slot 7
    virtual bool RemoveSim(uint16_t sim) = 0;                    // slot 8
    virtual bool RemoveTie(int32_t type) = 0;                    // slot 9
    virtual uint32_t GetRefCount() = 0;                          // slot 10
    virtual bool ReadFrom(cIGZUnknown *source) = 0;              // slot 11
    virtual bool WriteTo(cIGZUnknown *target) = 0;               // slot 12
    virtual cIGZPersistResource *GetPersistResource() = 0;       // slot 13
    virtual cIGZSerializable *GetSerializable() = 0;             // slot 14
};

class cTSFamilyRelationship : public cITSFamilyRelationship, public cIGZPersistResource, public cIGZSerializable {
public:
    // The game's vtables (the tests relate ours to them).
    static constexpr uint32_t kOriginalVTable = 0xdce04c;
    static constexpr uint32_t kOriginalPersistVTable = 0xdce08c;
    static constexpr uint32_t kOriginalSerialVTable = 0xdce0c0;
    static constexpr uint32_t kClassId = 0x8c870733;          // GetGZCLSID and the key's type
    static constexpr uint32_t kInterfaceId = 0x6c870723;      // cITSFamilyRelationship
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d;
    static constexpr uint32_t kSerializableId = 0xe4fda3d4;
    static constexpr uint32_t kStreamReaderId = 0x051b11bd;   // ReadFrom asks its source for this
    static constexpr uint32_t kStreamWriterId = 0xc51b11cb;   // WriteTo
    static constexpr uint32_t kWriteVersion = 1;

    cTSFamilyRelationship() = default;       // 0x4f1fd0 (no EH frame)
    static cTSFamilyRelationship *Create(); // 0x4f2680 (cdecl): the class factory

    // cITSFamilyRelationship (vtable 0xdce04c)
    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0x4f2e90 (ret 8)
    uint32_t AddRef() override;                                   // slot 1, folded 0x15e520
    uint32_t Release() override;                                  // slot 2, 0x4f3720 (ret 0)
    bool GetTie(int32_t type, uint16_t *outSim) override;         // slot 3, 0x4f2d50 (ret 8): first tie of the type
    bool GetTieType(uint16_t sim, int32_t *outType) override;     // slot 4, 0x4f2d00 (ret 8): type of the first tie to sim
    bool GetChildren(SimIdVector *out) override;                  // slot 5, 0x4f2c90 (ret 4)
    bool GetSiblings(SimIdVector *out) override;                  // slot 6, 0x4f2e10 (ret 4)
    bool SetTie(int32_t type, uint16_t sim) override;             // slot 7, 0x4f3cd0 (ret 8)
    bool RemoveSim(uint16_t sim) override;                        // slot 8, 0x4f37e0 (ret 4): first tie to sim
    bool RemoveTie(int32_t type) override;                        // slot 9, 0x4f3840 (ret 4): first tie of the type
    uint32_t GetRefCount() override { return mRefCount; }         // slot 10, folded 0x145770 (also the persist face's 11)
    bool ReadFrom(cIGZUnknown *source) override;                  // slot 11, 0x4f3a90 (ret 4, EH frame)
    bool WriteTo(cIGZUnknown *target) override;                   // slot 12, 0x4f3b90 (ret 4, EH frame)
    cIGZPersistResource *GetPersistResource() override { return this; } // slot 13, folded 0x1c04e0
    cIGZSerializable *GetSerializable() override { return this; }       // slot 14, folded 0x3a4f40

    // cIGZPersistResource (vtable 0xdce08c; every slot folded with other classes)
    cGZPersistResourceKey GetKey() override { return mKey; }
    bool SetKey(const cGZPersistResourceKey &key) override;
    uint32_t GetType() override { return mKey.type; }
    uint32_t GetGroup() override { return mKey.group; }
    uint32_t GetInstance() override { return mKey.instance; }
    bool SetType(uint32_t type) override;
    bool SetGroup(uint32_t group) override;
    bool SetInstance(uint32_t instance) override;

    // cIGZSerializable (vtable 0xdce0c0)
    bool Write(ifaces::cIGZOStream *stream) override;             // slot 3, 0x4f3dc0 (ret 4, EH frame)
    bool Read(ifaces::cIGZIStream *stream) override;              // slot 4, 0x4f2f80 (ret 4, EH frame)
    uint32_t GetGZCLSID() override { return kClassId; }           // slot 5, 0x4f2780

private:
    friend struct cTSFamilyRelationshipLayout;

    uint32_t mRefCount = 0;                        // +0x0c
    cGZPersistResourceKey mKey{kClassId, 0, 0, 0}; // +0x10
    FamilyTieMap mTies;                            // +0x20 head, +0x24 size
};

struct cTSFamilyRelationshipLayout {
    static_assert(sizeof(cTSFamilyRelationship) == 0x28);
    static_assert(offsetof(cTSFamilyRelationship, mRefCount) == 0xc);
    static_assert(offsetof(cTSFamilyRelationship, mKey) == 0x10);
    static_assert(offsetof(cTSFamilyRelationship, mTies) == 0x20);
    static constexpr size_t kTies = offsetof(cTSFamilyRelationship, mTies); // for the tests
};

// The functions the game's addresses are redirected to (the RVA hooks).
struct cTSFamilyRelationshipAdapters {
    using Self = cTSFamilyRelationship;
    static Self *__fastcall Construct(void *memory, void *);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall GetTie(Self *self, void *, int32_t type, uint16_t *outSim);
    static bool __fastcall GetTieType(Self *self, void *, uint16_t sim, int32_t *outType);
    static bool __fastcall GetChildren(Self *self, void *, SimIdVector *out);
    static bool __fastcall GetSiblings(Self *self, void *, SimIdVector *out);
    static bool __fastcall SetTie(Self *self, void *, int32_t type, uint16_t sim);
    static bool __fastcall RemoveSim(Self *self, void *, uint16_t sim);
    static bool __fastcall RemoveTie(Self *self, void *, int32_t type);
    static bool __fastcall ReadFrom(Self *self, void *, cIGZUnknown *source);
    static bool __fastcall WriteTo(Self *self, void *, cIGZUnknown *target);
    static bool __fastcall Write(cIGZSerializable *face, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(cIGZSerializable *face, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(cIGZSerializable *face, void *);
};
