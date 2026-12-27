#pragma once
// cTSWantInstance: one active or remembered want/fear for a Sim (interface cITSWantInstance, iid 0xcd806eca;
// cIGZSerializable at +4, iid 0xe4fda3d4; class id 0x0d806ec7). 0x3c bytes, pooled in cRZFastAllocator<cTSWantInstance>
// (0x1015d58); game vtables 0xdd405c (+0, 42 slots) and 0xdd4108 (+4, 6 slots).
//
// Standalone shape (docs/standalone-shape.md): real 2-face MI class with compiler-emitted vtables. All three
// constructors (0x54e2b0, 0x54e3c0, 0x54e490) and operator new (0x54e570) are hooked, so every live instance carries
// our vtables and all non-folded slots are in effect through callers (trapped at their original RVAs).
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFastFixedAllocators.h"
#include "ts/cTSWantSimulator.h" // WantInstanceParam

#include <cstddef>
#include <cstdint>

class cITSWantDefinition;
class cITSWantNode;
class cRZString;
class cTSWantInstance;

namespace ifaces {
class cITSObjectSelector;
} // namespace ifaces

// cTSWantInstance's pool (operator new 0x54e570 / operator delete 0x54e5a0 / deleting dtor 0x54e6a0);
// built in game by XC static initialiser slot 285 (app/StaticInitAllocators.cpp).
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSWantInstance>, 1015d58);

// cITSWantInstance (iid 0xcd806eca): 42 slots (vtable 0xdd405c).
class cITSWantInstance : public cIGZUnknown {
public:
    virtual bool Equals(cITSWantInstance *other) = 0;                                                         // slot 3
    virtual bool MatchesEvent(const cTSWantInstance *event) = 0;                                              // slot 4
    virtual bool IsMoreGeneralThan(cITSWantInstance *other) = 0;                                              // slot 5
    virtual void FormatDescription(cIGZString *out, bool includeScore, char scoreSep, char influenceSep) = 0; // slot 6
    virtual void GetTooltipString(cIGZString *out) = 0;                                                       // slot 7
    virtual cGZPersistResourceKey GetPrimaryIcon() = 0;                                                       // slot 8
    virtual cGZPersistResourceKey GetSecondaryIcon() = 0;                                                     // slot 9
    virtual int32_t GetLevel() = 0;                                                                           // slot 10
    virtual int16_t GetSimId() = 0;                                                                           // slot 11
    virtual cITSWantDefinition *GetDefinition() = 0;                                                          // slot 12
    virtual uint32_t GetGuid() = 0;                                                                           // slot 13
    virtual WantInstanceParam *GetParam() = 0;                                                                // slot 14
    virtual int16_t GetParamSimId() = 0;                                                                      // slot 15
    virtual uint32_t GetParamGuid() = 0;                                                                      // slot 16
    virtual ifaces::cITSObjectSelector *GetTargetSelector() = 0;                                              // slot 17
    virtual int32_t GetScore() = 0;                                                                           // slot 18
    virtual int32_t GetInfluence() = 0;                                                                       // slot 19
    virtual cITSWantNode *GetWantNode() = 0;                                                                  // slot 20
    virtual cITSWantInstance *GetParentInstance() = 0;                                                        // slot 21
    virtual bool IsLocked() = 0;                                                                              // slot 22
    virtual bool HasId() = 0;                                                                                 // slot 23
    virtual uint32_t GetId() = 0;                                                                             // slot 24
    virtual float GetWeight() = 0;                                                                            // slot 25
    virtual int32_t GetCheckState() = 0;                                                                      // slot 26
    virtual bool IsFulfilled() = 0;                                                                           // slot 27
    virtual bool IsTransient() = 0;                                                                           // slot 28
    virtual void SetLocked(bool locked) = 0;                                                                  // slot 29
    virtual void SetParamSimId(int16_t simId) = 0;                                                            // slot 30
    virtual void SetSimId(int16_t simId) = 0;                                                                 // slot 31
    virtual void SetId(uint32_t id) = 0;                                                                      // slot 32
    virtual void SetWeight(float weight) = 0;                                                                 // slot 33
    virtual void SetScore(int32_t score) = 0;                                                                 // slot 34
    virtual void SetInfluence(int32_t influence) = 0;                                                         // slot 35
    virtual void SetWantNode(cITSWantNode *node) = 0;                                                         // slot 36
    virtual void ClearParentInstance() = 0;                                                                   // slot 37
    virtual void SetCheckState(int32_t state) = 0;                                                            // slot 38
    virtual void SetFulfilled(bool fulfilled) = 0;                                                            // slot 39
    virtual void SetTransient(bool transient) = 0;                                                            // slot 40
    virtual ~cITSWantInstance() = default;                                                                    // slot 41
};

class cTSWantInstance : public cITSWantInstance, public cIGZSerializable {
public:
    static constexpr uint32_t kClassId = 0x0d806ec7;
    static constexpr uint32_t kIid = 0xcd806eca;
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;
    static constexpr uint32_t kSize = 0x3c;

    static void *operator new(size_t size);   // 0x54e570: block from the 0x3c fixed pool
    static void operator delete(void *block); // 0x54e5a0: block returned to the 0x3c fixed pool

    cTSWantInstance(); // 0x54e490
    cTSWantInstance(int16_t simId, uint32_t guid, const WantInstanceParam *param, cITSWantNode *wantNode,
                    cITSWantInstance *parentInstance);                                               // 0x54e2b0
    cTSWantInstance(cITSWantInstance *other, cITSWantNode *wantNode, cITSWantInstance *parentInstance); // 0x54e3c0
    cTSWantInstance(const cTSWantInstance &) = delete;
    cTSWantInstance &operator=(const cTSWantInstance &) = delete;
    ~cTSWantInstance() override; // 0x54e6a0 (slot 41)

    // cIGZUnknown (both faces; +4 adjustor thunks 0x550409, 0x1448e9, 0x5506aa)
    bool QueryInterface(uint32_t iid, void **out) override; // 0x5503c0
    uint32_t AddRef() override;                             // folded 0x145260
    uint32_t Release() override;                            // 0x550690

    // cITSWantInstance (+0)
    bool Equals(cITSWantInstance *other) override;                                                         // 0x54fe40
    bool MatchesEvent(const cTSWantInstance *event) override;                                              // 0x54ff90
    bool IsMoreGeneralThan(cITSWantInstance *other) override;                                              // 0x54fee0
    void FormatDescription(cIGZString *out, bool includeScore, char scoreSep, char influenceSep) override; // 0x54e790
    void GetTooltipString(cIGZString *out) override;                                                       // 0x54fab0
    cGZPersistResourceKey GetPrimaryIcon() override;                                                       // 0x54fb90
    cGZPersistResourceKey GetSecondaryIcon() override;                                                     // 0x54fc30
    int32_t GetLevel() override;                                                                           // 0x54fdf0
    int16_t GetSimId() override;                                                                           // folded 0x433660
    cITSWantDefinition *GetDefinition() override;                                                          // 0x54fe00
    uint32_t GetGuid() override;                                                                           // folded 0x149cf0
    WantInstanceParam *GetParam() override;                                                                // folded 0x23e5c0
    int16_t GetParamSimId() override;                                                                      // 0x54fad0
    uint32_t GetParamGuid() override;                                                                      // 0x54fae0
    ifaces::cITSObjectSelector *GetTargetSelector() override;                                              // 0x54fb00
    int32_t GetScore() override;                                                                           // folded 0x147770
    int32_t GetInfluence() override;                                                                       // folded 0x1457d0
    cITSWantNode *GetWantNode() override;                                                                  // folded 0x15e550
    cITSWantInstance *GetParentInstance() override;                                                        // folded 0x15e970
    bool IsLocked() override;                                                                              // 0x54fed0
    bool HasId() override;                                                                                 // folded 0x54fe30
    uint32_t GetId() override;                                                                             // folded 0x15f390
    float GetWeight() override;                                                                            // folded 0x54fc20
    int32_t GetCheckState() override;                                                                      // 0x5503a0
    bool IsFulfilled() override;                                                                           // 0x54ff80
    bool IsTransient() override;                                                                           // 0x550820
    void SetLocked(bool locked) override;                                                                  // 0x5506f0
    void SetParamSimId(int16_t simId) override;                                                            // 0x550710
    void SetSimId(int16_t simId) override;                                                                 // folded 0x435620
    void SetId(uint32_t id) override;                                                                      // folded 0x1f9ac0
    void SetWeight(float weight) override;                                                                 // folded 0x550760
    void SetScore(int32_t score) override;                                                                 // folded 0x2108e0
    void SetInfluence(int32_t influence) override;                                                         // folded 0x5506e0
    void SetWantNode(cITSWantNode *node) override;                                                         // folded 0x1f0ea0
    void ClearParentInstance() override;                                                                   // 0x5506c0
    void SetCheckState(int32_t state) override;                                                            // 0x550730
    void SetFulfilled(bool fulfilled) override;                                                            // 0x550770
    void SetTransient(bool transient) override;                                                            // 0x550790

    // cIGZSerializable (+4)
    bool Write(ifaces::cIGZOStream *stream) override; // 0x550830
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x550420
    uint32_t GetGZCLSID() override;                   // 0x54faa0

    // +0x00 cITSWantInstance vtable, +0x04 cIGZSerializable vtable
    int32_t mRefCount;                // +0x08
    int16_t mSimId;                   // +0x0c
    uint32_t mGuid;                   // +0x10
    WantInstanceParam mParam;         // +0x14 (kind, value, extra)
    cITSWantNode *mWantNode;          // +0x20 counted
    cITSWantInstance *mParentInstance; // +0x24 counted
    uint32_t mId;                     // +0x28
    int32_t mScore;                   // +0x2c
    int32_t mInfluence;               // +0x30
    float mWeight;                    // +0x34 (not initialised by constructors)
    uint8_t mFlags;                   // +0x38 (bit 0 locked, bits 1-2 check state, bit 3 fulfilled, bit 4 transient)
};

static_assert(sizeof(cTSWantInstance) == cTSWantInstance::kSize, "cTSWantInstance size");
static_assert(offsetof(cTSWantInstance, mRefCount) == 0x08, "mRefCount");
static_assert(offsetof(cTSWantInstance, mSimId) == 0x0c, "mSimId");
static_assert(offsetof(cTSWantInstance, mGuid) == 0x10, "mGuid");
static_assert(offsetof(cTSWantInstance, mParam) == 0x14, "mParam");
static_assert(offsetof(cTSWantInstance, mWantNode) == 0x20, "mWantNode");
static_assert(offsetof(cTSWantInstance, mParentInstance) == 0x24, "mParentInstance");
static_assert(offsetof(cTSWantInstance, mId) == 0x28, "mId");
static_assert(offsetof(cTSWantInstance, mScore) == 0x2c, "mScore");
static_assert(offsetof(cTSWantInstance, mInfluence) == 0x30, "mInfluence");
static_assert(offsetof(cTSWantInstance, mWeight) == 0x34, "mWeight");
static_assert(offsetof(cTSWantInstance, mFlags) == 0x38, "mFlags");

// Internal formatting / lookup helpers used by FormatDescription (0x54e790) and cTSWantSimulator.
cRZString *__cdecl WantFormatCurrency(int32_t value);                 // 0x550150
cRZString *__cdecl WantFormatInteger(int32_t value);                  // 0x5502e0
bool __cdecl WantReplaceAll(cRZString *target, const cRZString *needle, const cRZString *replacement); // 0x5508f0
cRZString *__cdecl WantGetSkillDisplayName(cRZString *out, int16_t skillId); // 0x496af0

struct cTSWantInstanceAdapters {
    static cTSWantInstance *__fastcall ConstructDefault(void *memory, void *); // 0x54e490
    static cTSWantInstance *__fastcall ConstructParams(void *memory, void *, int16_t simId, uint32_t guid,
                                                       const WantInstanceParam *param, cITSWantNode *wantNode,
                                                       cITSWantInstance *parentInstance); // 0x54e2b0
    static cTSWantInstance *__fastcall ConstructClone(void *memory, void *, cITSWantInstance *other,
                                                      cITSWantNode *wantNode,
                                                      cITSWantInstance *parentInstance); // 0x54e3c0
    static void *__cdecl Allocate(size_t size);                                          // 0x54e570
};
