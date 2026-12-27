#pragma once
#include "sg/cIKChain.h"
#include "sg/cIKTargetConstProxy.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cIKChainConstProxy (real C++ since lane 261215x): cIIKChain over a loaded animation's packed IK chain
// record. RVAs are 1.18.0.187. The records sit in the animation's image block and are built in place (placement new) by
// their owner (cAnimResourceConst::ReadImage 0xa16630, BuildChains), which then sets the members; the constructor stores
// only the vtable (0xa33020). Never destroyed or reference counted.
//
// Layout (0x46 bytes, packed, no virtual bases; the image's vtable 0xe685a4, 51 slots): at the members.
//
// Slots whose image bodies are shared with other classes' tables (not hooked): 1-3, 5-22, 24 (slot 23's), 26, 30, 35,
// 38, 43, 47.
namespace nGZSceneDBAnim {

#pragma pack(push, 1)

class cIKChainConstProxy : public cIIKChain {
public:
    static constexpr uint32_t kTypeId = 0x7d55b13e;
    static constexpr uint32_t kVersion = 8;

    // 0xa33020: the vtable only; the members are the owner's to set (over the image's bytes).
    cIKChainConstProxy();

    bool QueryInterface(uint32_t riid, void **ppv) override;                                    // 0, 0xa331a0
    uint32_t AddRef() override;                                                                 // 1 (shared): 1
    uint32_t Release() override;                                                                // 2 (shared): 1
    void Read(ifaces::cIGZPersistReader *reader) override;                                      // 3 (shared): nothing
    cPersistTypeInfo GetTypeInfo() override;                                                    // 4, 0xa33210
    void Write(ifaces::cIGZPersistWriter *writer) override;                                     // 5 (shared): nothing
    void *GetOwnerInfo() override;                                                              // 6 (shared)
    cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) override; // 7 (shared): null
    uint32_t SetName(const char *name) override;                                                // 8 (shared): 0
    uint32_t SetName3(const char *name) override;                                               // 9 (shared): 0
    uint32_t SetName5(const char *name) override;                                               // 10 (shared): 0
    uint32_t SetName7(const char *name) override;                                               // 11 (shared): 0
    uint32_t SetName8(const char *name) override;                                               // 12 (shared): 0
    uint32_t SetName9(const char *name) override;                                               // 13 (shared): 0
    uint32_t SetNameCrc(uint32_t crc) override;                                                 // 14 (shared): 0
    uint32_t SetSwappedNameCrc(uint32_t crc) override;                                          // 15 (shared): 0
    uint32_t SetName3Crc(uint32_t crc) override;                                                // 16 (shared): 0
    uint32_t SetName5Crc(uint32_t crc) override;                                                // 17 (shared): 0
    uint32_t SetSwappedName3Crc(uint32_t crc) override;                                         // 18 (shared): 0
    uint32_t SetSwappedName5Crc(uint32_t crc) override;                                         // 19 (shared): 0
    void SetRef(void *ref) override;                                                            // 20 (shared): nothing
    cIGZPersistSerializableReferent *AddTarget(cIIKTarget *target) override;                    // 21 (shared): null
    uint32_t RemoveTargetAt(uint32_t index) override;                                           // 22 (shared): 0
    cIIKTarget *GetTargetAt(uint32_t index) override;                                           // 23, 0xa33110
    cIIKTarget *GetTargetAtConst(uint32_t index) override;                                      // 24, 0xa33110
    cIGZPersistSerializableReferent *GetOwner() override;                                       // 25, 0xa33030
    const char *GetName() override;                                                             // 26 (shared)
    const char *GetSwappedName() override;                                                      // 27, 0x57ece0
    const char *GetName3() override;                                                            // 28, 0xa33070
    const char *GetSwappedName3() override;                                                     // 29, 0xa33080
    const char *GetName5() override;                                                            // 30 (shared)
    const char *GetSwappedName5() override;                                                     // 31, 0xa330f0
    const char *GetName7() override;                                                            // 32, 0xa33200
    const char *GetName8() override;                                                            // 33, 0xa331e0
    const char *GetName9() override;                                                            // 34, 0xa33130
    uint32_t GetNameCrc() override;                                                             // 35 (shared)
    uint32_t GetSwappedNameCrc() override;                                                      // 36, 0xa33190
    uint32_t GetName3Crc() override;                                                            // 37, 0xa33050
    uint32_t GetName5Crc() override;                                                            // 38 (shared)
    uint32_t GetSwappedName3Crc() override;                                                     // 39, 0xa33060
    uint32_t GetSwappedName5Crc() override;                                                     // 40, 0xa330e0
    uint32_t GetName7Crc() override;                                                            // 41, 0xa331f0
    uint32_t GetName8Crc() override;                                                            // 42, 0xa331d0
    uint32_t GetSwappedName8Crc() override;                                                     // 43 (shared)
    uint32_t GetName9Crc() override;                                                            // 44, 0xa33120
    void *GetRef() override;                                                                    // 45, 0xa33100
    int32_t IndexOfTarget(cIIKTarget *target) override;                                         // 46, 0xa33140
    uint32_t GetTargetCount() override;                                                         // 47 (shared)
    bool FindTagged(uint32_t crc, uint32_t tag) override;                                       // 48, 0xa332e0
    bool AnyTargetAccepts(uint32_t crc) override;                                               // 49, 0xa33350
    bool HasFlag(uint32_t flag) override;                                                       // 50, 0xa33090

    cAnimResourceConst *mOwner;    // +0x04
    uint16_t mTargetIndex;         // +0x08: the animation target record that holds this chain
    uint16_t mTargetCount;         // +0x0a: the IK targets' count
    IKRecordName mName;            // +0x0c
    IKRecordName mSwappedName;     // +0x11
    union {                        // +0x16: the solver: its class id in the file, the object once loaded
        uint32_t mRefClassId;
        void *mRef;
    };
    IKRecordName mName3;           // +0x1a
    IKRecordName mSwappedName3;    // +0x1f
    IKRecordName mName5;           // +0x24
    IKRecordName mSwappedName5;    // +0x29
    IKRecordName mName7;           // +0x2e
    IKRecordName mName8;           // +0x33
    IKRecordName mSwappedName8;    // +0x38
    IKRecordName mName9;           // +0x3d
    cIKTargetConstProxy *mTargets; // +0x42
};
static_assert(offsetof(cIKChainConstProxy, mOwner) == 4 && offsetof(cIKChainConstProxy, mTargetIndex) == 8 &&
                  offsetof(cIKChainConstProxy, mTargetCount) == 0xa && offsetof(cIKChainConstProxy, mName) == 0xc &&
                  offsetof(cIKChainConstProxy, mRef) == 0x16 && offsetof(cIKChainConstProxy, mName3) == 0x1a &&
                  offsetof(cIKChainConstProxy, mName7) == 0x2e && offsetof(cIKChainConstProxy, mName9) == 0x3d &&
                  offsetof(cIKChainConstProxy, mTargets) == 0x42 && sizeof(cIKChainConstProxy) == 0x46,
              "cIKChainConstProxy layout");

#pragma pack(pop)

extern "C" const uint8_t AN_cIKChainConstProxy_Constructor; // 0xa33020, the constructor's hook entry

} // namespace nGZSceneDBAnim
