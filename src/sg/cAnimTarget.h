#pragma once
#include "rz/cRZString.h"
#include "sg/cIAnimTarget.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cAnimTarget (lane 261118m, row AN-3d; real C++ since lane 261210f): one animation target (a named
// behaviour target of an animation resource): its counted animation channels and its counted IK chains, each in a
// std::vector of counted pointers (the vector members' game instances are library code: _Tidy 0x14c060,
// _Emplace_reallocate 0x18c0c0; ours are our STL's). RVAs are 1.18.0.187. Objects come from Create (operator new,
// 0x54 bytes).
//
// Layout (0x54 bytes; cIAnimTarget a virtual base):
//   +0x00 primary vtable (the image's 0xe65c38: 0 the deleting destructor 0xa0dd40)
//   +0x04 vbptr (the image's 0xe65cd4: word 1 = 0x4c, the face)
//   +0x08 reference count
//   +0x0c owner (an animation resource)
//   +0x10 name (0x20 bytes)
//   +0x30 kind (1..6 valid)
//   +0x34 the channels, +0x40 the IK chains
//   +0x4c vtordisp of the face
//   +0x50 the face (cIAnimTarget), the image's vtable 0xe65c40 (37 slots; the interface's own 0xe65ba0)
//
// The image's face slots are vtordisp thunks in front of the bodies. Bodies the image shares with other classes'
// tables: 7 SetOwner 0xa0e780, 9 SetKind 0xa018b0, 12/13 ChannelsAt 0x2b7780, 20/21 ChainsAt 0x9e1b80, 26 Owner
// 0x2b7350, 28 Kind 0x9d6290, 31 ChannelsCount 0x2b7550, 36 ChainsCount 0x9e1c90.
namespace nGZSceneDBAnim {

class cAnimTarget : public virtual cIAnimTarget {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kTypeId = 0xa9de45ba;
    static constexpr uint32_t kVersion = 3;

    // 0xa0dc00 (ret 4, the most-derived flag): no name, kind 0, no owner, no channels or chains, reference count 0.
    cAnimTarget();
    // 0xa0dcb0: the chains, the channels (each released) and the name destroyed. Primary slot 0 is the deleting
    // destructor 0xa0dd40 (sized delete; the flag 4 is not read).
    virtual ~cAnimTarget();
    cAnimTarget(const cAnimTarget &) = delete;
    cAnimTarget &operator=(const cAnimTarget &) = delete;

    // 0xa0df40 (__cdecl; registered with the COM director as class 0xa9de45ba): a new target's face.
    static cIAnimTarget *Create();

    // ---- the virtual base cIAnimTarget (this = object + 0x50) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;                               // 0, 0xa0e2e0
    uint32_t AddRef() override;                                                            // 1, 0xa0de20
    uint32_t Release() override;                                                           // 2, 0xa0e580
    void Read(ifaces::cIGZPersistReader *reader) override;                                 // 3, 0xa0e340
    cPersistTypeInfo GetTypeInfo() override;                                               // 4, 0xa0e9f0
    void Write(ifaces::cIGZPersistWriter *writer) override;                                // 5, 0xa0eb50
    void *GetOwnerInfo() override;                                                         // 6, 0xa0e750
    void SetOwner(cIAnimResource *owner) override;                                         // 7 (shared)
    cIGZString *SetName(const char *name) override;                                        // 8, 0xa0e7a0
    void SetKind(uint32_t kind) override;                                                  // 9 (shared)
    void AddChannel(cISharedChannel *channel) override;                                    // 10, 0xa0de30
    void RemoveChannel(uint32_t index) override;                                           // 11, 0xa0e680
    cISharedChannel *ChannelsAt(uint32_t index) override;                                  // 12 (shared)
    cISharedChannel *ChannelsAtConst(uint32_t index) override;                             // 13 (shared)
    cISharedChannel *FindChannelByName(const char *name, uint32_t type) override;           // 14, 0xa0e930
    cISharedChannel *FindChannelByNameConst(const char *name, uint32_t type) override;      // 15, 0xa0e8c0
    cISharedChannel *FindChannel(uint32_t nameCrc, uint32_t type) override;                 // 16, 0xa0e830
    cISharedChannel *FindChannelConst(uint32_t nameCrc, uint32_t type) override;            // 17, 0xa0e7c0
    void AddIKChain(cIIKChain *chain) override;                                            // 18, 0xa0dd70
    void RemoveIKChain(uint32_t index) override;                                           // 19, 0xa0e5b0
    cIIKChain *ChainsAt(uint32_t index) override;                                        // 20 (shared)
    cIIKChain *ChainsAtConst(uint32_t index) override;                                   // 21 (shared)
    cIIKChain *FindChainByName(const char *name) override;                                 // 22, 0xa0e0f0
    cIIKChain *FindChainByNameConst(const char *name) override;                            // 23, 0xa0e080
    cIIKChain *FindChainByNameCrc(uint32_t nameCrc) override;                              // 24, 0xa0e000
    cIIKChain *FindChainByNameCrcConst(uint32_t nameCrc) override;                         // 25, 0xa0df90
    cIAnimResource *Owner() override;                                                      // 26 (shared)
    const char *NameText() override;                                                       // 27, 0xa0e9d0
    uint32_t Kind() override;                                                              // 28 (shared)
    bool IsValidKind() override;                                                           // 29, 0xa0e2b0
    int32_t ChannelIndex(const cISharedChannel *channel) override;                         // 30, 0xa0e1b0
    uint32_t ChannelsCount() override;                                                      // 31 (shared)
    bool ChannelFreeOfChains(uint32_t index) override;                                     // 32, 0xa0e1f0
    bool ChannelInAnyChain(uint32_t index) override;                                       // 33, 0xa0eab0
    bool AnyChainMatches(uint32_t flag) override;                                          // 34, 0xa0dee0
    int32_t ChainIndex(const cIIKChain *chain) override;                                   // 35, 0xa0e170
    uint32_t ChainsCount() override;                                                        // 36 (shared)

    uint32_t mRefCount = 0;                                    // +0x08
    cIAnimResource *mOwner = nullptr;                          // +0x0c
    cRZString mName;                                           // +0x10
    uint32_t mKind = 0;                                        // +0x30
    std::vector<fx::CountedRef<cISharedChannel>> mChannels;    // +0x34
    std::vector<fx::CountedRef<cIIKChain>> mChains;            // +0x40
};
static_assert(sizeof(cAnimTarget) == cAnimTarget::kSize && offsetof(cAnimTarget, mRefCount) == 0x08 &&
                  offsetof(cAnimTarget, mOwner) == 0x0c && offsetof(cAnimTarget, mName) == 0x10 &&
                  offsetof(cAnimTarget, mKind) == 0x30 && offsetof(cAnimTarget, mChannels) == 0x34 &&
                  offsetof(cAnimTarget, mChains) == 0x40,
              "cAnimTarget layout");

extern "C" const uint8_t AN_cAnimTarget_Constructor; // 0xa0dc00, the constructor's hook entry
extern "C" const uint8_t AN_cAnimTarget_Destructor;  // 0xa0dcb0

} // namespace nGZSceneDBAnim
