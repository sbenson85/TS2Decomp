#pragma once
// cTSObjectGroup (lane 261218za): reference-counted group of Sim object IDs (int16_t).
// Standalone shape (docs/standalone-shape.md): real C++ inheritance from cITSObjectGroup : cIGZUnknown,
// compiler-emitted vtable (paired with 0xdd3e88), /O2.
//
// Creation sites: cEdithObjectModule::vf84 (0x4266a0) and vf115 (0x42a770) call constructor 0x5499b0;
// hooking 0x5499b0 ensures every live instance carries our compiler vtable. All other slots are vtable-only
// and trapped in src/hook/trap_table.cpp.
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObjectGroup : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xec0da1c2;

    virtual bool Save(cIGZOStream *stream) = 0;         // slot 3 (0x549b80)
    virtual bool Load(cIGZIStream *stream) = 0;         // slot 4 (0x549ad0)
    virtual void AddMember(int16_t objectId) = 0;       // slot 5 (0x549a50)
    virtual void RemoveMember(int16_t objectId) = 0;    // slot 6 (0x549b40)
    virtual int16_t GetMemberId(uint32_t index) = 0;    // slot 7 (0x549a90)
    virtual int32_t GetMemberCount() = 0;               // slot 8 (0x549a80)
    virtual ~cITSObjectGroup() = default;               // slot 9 (0x5499e0)
};

class cTSObjectGroup : public cITSObjectGroup {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kVTable = 0xdd3e88;

    cTSObjectGroup();               // 0x5499b0
    ~cTSObjectGroup() override;     // 0x5499e0 (deleting dtor, slot 9)

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (0x549aa0)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0)
    uint32_t Release() override;                             // slot 2 (folded 0x153f50)

    // ---- cITSObjectGroup ----
    bool Save(cIGZOStream *stream) override;                 // slot 3 (0x549b80)
    bool Load(cIGZIStream *stream) override;                 // slot 4 (0x549ad0)
    void AddMember(int16_t objectId) override;               // slot 5 (0x549a50)
    void RemoveMember(int16_t objectId) override;            // slot 6 (0x549b40)
    int16_t GetMemberId(uint32_t index) override;            // slot 7 (0x549a90)
    int32_t GetMemberCount() override;                       // slot 8 (0x549a80)

    uint32_t mRefCount = 0;          // +0x04
    std::vector<int16_t> mMembers;   // +0x08 (12 bytes)
};

static_assert(sizeof(cTSObjectGroup) == cTSObjectGroup::kSize, "cTSObjectGroup size");
static_assert(offsetof(cTSObjectGroup, mRefCount) == 0x04, "cTSObjectGroup::mRefCount");
static_assert(offsetof(cTSObjectGroup, mMembers) == 0x08, "cTSObjectGroup::mMembers");

struct cTSObjectGroupAdapters {
    static cTSObjectGroup *__fastcall Construct(void *memory, void *edx); // 0x5499b0
};
