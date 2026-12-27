#pragma once
#include "sg/cIKTarget.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cIKTargetConstProxy (lane 261118n; real C++ since lane 261215x): cIIKTarget over a loaded animation's
// packed IK target record. RVAs are 1.18.0.187. The records sit in the animation's image block behind their chains'
// records and are built in place (placement new) by their owner (cAnimResourceConst::ReadImage 0xa16630, BuildChains),
// which then sets the members; the constructor stores only the vtable (0xa32dd0). Never destroyed or reference counted.
//
// Layout (0x2b bytes, packed, no virtual bases; the image's vtable 0xe68504, 30 slots): at the members.
//
// Slots whose image bodies are shared with other classes' tables (not hooked): 1-3, 5-13, 15, 19, 25.
namespace nGZSceneDBAnim {

class cAnimResourceConst; // sg/cAnimResourceConst.h

#pragma pack(push, 1)

// A packed record's name: the four bytes of its NameCrc, then a NUL. The name getters answer the address of those bytes
// as a C string (the text itself is not shipped), the CRC getters the dword.
struct IKRecordName {
    uint32_t mCrc;
    char mTerminator;

    const char *Text() const { return reinterpret_cast<const char *>(this); }
};
static_assert(sizeof(IKRecordName) == 5);

class cIKTargetConstProxy : public cIIKTarget {
public:
    static constexpr uint32_t kTypeId = 0xeb2a8e03; // cIKTarget's
    static constexpr uint32_t kVersion = 2;

    // 0xa32dd0: the vtable only; the members are the owner's to set (over the image's bytes).
    cIKTargetConstProxy();

    bool QueryInterface(uint32_t riid, void **ppv) override;                                           // 0, 0xa32e50
    uint32_t AddRef() override;                                                                        // 1 (shared): 1
    uint32_t Release() override;                                                                       // 2 (shared): 1
    void Read(ifaces::cIGZPersistReader *reader) override;                                             // 3 (shared): nothing
    cPersistTypeInfo GetTypeInfo() override;                                                           // 4, 0xa32ed0
    void Write(ifaces::cIGZPersistWriter *writer) override;                                            // 5 (shared): nothing
    void *GetOwnerInfo() override;                                                                     // 6 (shared)
    cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) override;        // 7 (shared): null
    uint32_t SetFlag(uint32_t flag) override;                                                          // 8 (shared): 0
    uint32_t SetName(const char *name) override;                                                       // 9 (shared): 0
    uint32_t SetName3(const char *name) override;                                                      // 10 (shared): 0
    uint32_t SetName4(const char *name) override;                                                      // 11 (shared): 0
    uint32_t SetName5(const char *name) override;                                                      // 12 (shared): 0
    uint32_t SetName6(const char *name) override;                                                      // 13 (shared): 0
    cIGZPersistSerializableReferent *GetOwner() override;                                              // 14, 0xa32e10
    uint32_t GetFlag() override;                                                                       // 15 (shared)
    const char *GetName() override;                                                                    // 16, 0x57ced0
    const char *GetSwappedName() override;                                                             // 17, 0x57ecd0
    const char *GetName3() override;                                                                   // 18, 0xa32ea0
    const char *GetName4() override;                                                                   // 19 (shared)
    const char *GetName5() override;                                                                   // 20, 0xa32ec0
    const char *GetName6() override;                                                                   // 21, 0xa32e00
    uint32_t GetCrc1() override;                                                                       // 22, 0xa32de0
    uint32_t GetCrc2() override;                                                                       // 23, 0xa32e40
    uint32_t GetCrc3() override;                                                                       // 24, 0xa32e90
    uint32_t GetCrc4() override;                                                                       // 25 (shared)
    uint32_t GetCrc5() override;                                                                       // 26, 0xa32eb0
    uint32_t GetCrc6() override;                                                                       // 27, 0xa32df0
    bool Matches(uint32_t crc, uint32_t tag) override;                                                 // 28, 0xa32fb0
    bool Accepts(uint32_t crc) override;                                                               // 29, 0xa33000

    cAnimResourceConst *mOwner; // +0x04
    uint16_t mTargetIndex;      // +0x08: the animation target record that holds the chain
    uint16_t mChainIndex;       // +0x0a: the chain, in that record's
    uint8_t mFlag;              // +0x0c: cIKTarget's dword +0x10
    IKRecordName mName;         // +0x0d
    IKRecordName mSwappedName;  // +0x12
    IKRecordName mName3;        // +0x17
    IKRecordName mName4;        // +0x1c
    IKRecordName mName5;        // +0x21
    IKRecordName mName6;        // +0x26
};
static_assert(offsetof(cIKTargetConstProxy, mOwner) == 4 && offsetof(cIKTargetConstProxy, mTargetIndex) == 8 &&
                  offsetof(cIKTargetConstProxy, mChainIndex) == 0xa && offsetof(cIKTargetConstProxy, mFlag) == 0xc &&
                  offsetof(cIKTargetConstProxy, mName) == 0xd && offsetof(cIKTargetConstProxy, mName3) == 0x17 &&
                  offsetof(cIKTargetConstProxy, mName6) == 0x26 && sizeof(cIKTargetConstProxy) == 0x2b,
              "cIKTargetConstProxy layout");

#pragma pack(pop)

extern "C" const uint8_t AN_cIKTargetConstProxy_Constructor; // 0xa32dd0, the constructor's hook entry

} // namespace nGZSceneDBAnim
