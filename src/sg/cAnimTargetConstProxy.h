#pragma once
#include "sg/cIAnimTarget.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cAnimTargetConstProxy (lane 261118m, row AN-3d; real C++ since lane 261210f): cIAnimTarget over a
// loaded animation's constant target record. RVAs are 1.18.0.187. The records sit in the animation's image block and
// are built in place (placement new) by their owner (cAnimResourceConst::ReadImage 0xa16630, BuildTarget 0xa12c20),
// which then sets the members; the constructor stores only the vtable (0xa326e0). Never destroyed or reference counted.
//
// Layout (0x1c bytes, no virtual bases; the image's vtable 0xe68444, 37 slots):
//   +0x00 vtable
//   +0x04 the owner (the constant animation resource)
//   +0x08 kind (u16, 1..6 valid)
//   +0x0a channel count (u16)
//   +0x0c chain count (u8)
//   +0x0d channel stride flag (u8: 0, channel records of 0x3c bytes; else 0x18)
//   +0x0e the name's length (u16; the image's, not read here)
//   +0x10 the channel records (in-place channel proxies, each a cISharedChannel at its start)
//   +0x14 the IK chain records (in-place chain proxies, 0x46 bytes each, each a cIIKChain at its start)
//   +0x18 the name (char *)
//
// Slots whose image bodies are shared with other classes' tables (not hooked): 1-3, 5, 7-11, 18, 19, 26 (shared_vf_a29330),
// 27, 31 (shared_vf_a32a40), 36 (shared_vf_a32a30).
namespace nGZSceneDBAnim {

class cAnimResourceConst; // sg/cAnimResourceConst.h

class cAnimTargetConstProxy : public cIAnimTarget {
public:
    static constexpr uint32_t kTypeId = 0xa9de45bb;
    static constexpr uint32_t kVersion = 3;
    static constexpr uint32_t kChannelRecordSize = 0x3c, kSmallChannelRecordSize = 0x18, kChainRecordSize = 0x46;

    // 0xa326e0: the vtable only; the members are the owner's to set (over the image's bytes).
    cAnimTargetConstProxy();

    bool QueryInterface(uint32_t riid, void **ppv) override;                               // 0, 0xa32a50
    uint32_t AddRef() override;                                                            // 1 (shared): 1
    uint32_t Release() override;                                                           // 2 (shared): 1
    void Read(ifaces::cIGZPersistReader *reader) override;                                 // 3 (shared): nothing
    cPersistTypeInfo GetTypeInfo() override;                                               // 4, 0xa32c80
    void Write(ifaces::cIGZPersistWriter *writer) override;                                // 5 (shared): nothing
    void *GetOwnerInfo() override;                                                         // 6, 0xa32a90
    void SetOwner(cIAnimResource *owner) override;                                         // 7 (shared): nothing
    cIGZString *SetName(const char *name) override;                                        // 8 (shared): null
    void SetKind(uint32_t kind) override;                                                  // 9 (shared): nothing
    void AddChannel(cISharedChannel *channel) override;                                    // 10 (shared): nothing
    void RemoveChannel(uint32_t index) override;                                           // 11 (shared): nothing
    cISharedChannel *ChannelsAt(uint32_t index) override;                                  // 12, 0xa32ab0
    cISharedChannel *ChannelsAtConst(uint32_t index) override;                             // 13, 0xa32ab0
    cISharedChannel *FindChannelByName(const char *name, uint32_t type) override;           // 14, 0xa32c10
    cISharedChannel *FindChannelByNameConst(const char *name, uint32_t type) override;      // 15, 0xa32ba0
    cISharedChannel *FindChannel(uint32_t nameCrc, uint32_t type) override;                 // 16, 0xa32b40
    cISharedChannel *FindChannelConst(uint32_t nameCrc, uint32_t type) override;            // 17, 0xa32ae0
    void AddIKChain(cIIKChain *chain) override;                                            // 18 (shared): nothing
    void RemoveIKChain(uint32_t index) override;                                           // 19 (shared): nothing
    cIIKChain *ChainsAt(uint32_t index) override;                                        // 20, 0xa32750
    cIIKChain *ChainsAtConst(uint32_t index) override;                                   // 21, 0xa32750
    cIIKChain *FindChainByName(const char *name) override;                                 // 22, 0xa32880
    cIIKChain *FindChainByNameConst(const char *name) override;                            // 23, 0xa32820
    cIIKChain *FindChainByNameCrc(uint32_t nameCrc) override;                              // 24, 0xa327c0
    cIIKChain *FindChainByNameCrcConst(uint32_t nameCrc) override;                         // 25, 0xa32760
    cIAnimResource *Owner() override;                                                      // 26 (shared)
    const char *NameText() override;                                                       // 27 (shared)
    uint32_t Kind() override;                                                              // 28, 0xa326f0
    bool IsValidKind() override;                                                           // 29, 0xa32a00
    int32_t ChannelIndex(const cISharedChannel *channel) override;                         // 30, 0xa32930
    uint32_t ChannelsCount() override;                                                      // 31 (shared)
    bool ChannelFreeOfChains(uint32_t index) override;                                     // 32, 0xa32970
    bool ChannelInAnyChain(uint32_t index) override;                                       // 33, 0xa32d60
    bool AnyChainMatches(uint32_t flag) override;                                          // 34, 0xa32700
    int32_t ChainIndex(const cIIKChain *chain) override;                                   // 35, 0xa328e0
    uint32_t ChainsCount() override;                                                        // 36 (shared)

    cAnimResourceConst *mOwner; // +0x04
    uint16_t mKind;             // +0x08
    uint16_t mChannelCount;     // +0x0a
    uint8_t mChainCount;        // +0x0c
    uint8_t mSmallChannels;     // +0x0d
    uint16_t mNameLength;       // +0x0e
    uint8_t *mChannels;         // +0x10
    uint8_t *mChains;           // +0x14
    const char *mName;          // +0x18
};
static_assert(offsetof(cAnimTargetConstProxy, mOwner) == 4 && offsetof(cAnimTargetConstProxy, mKind) == 8 &&
                  offsetof(cAnimTargetConstProxy, mChannelCount) == 0xa &&
                  offsetof(cAnimTargetConstProxy, mChainCount) == 0xc &&
                  offsetof(cAnimTargetConstProxy, mSmallChannels) == 0xd &&
                  offsetof(cAnimTargetConstProxy, mNameLength) == 0xe &&
                  offsetof(cAnimTargetConstProxy, mChannels) == 0x10 && offsetof(cAnimTargetConstProxy, mName) == 0x18 &&
                  sizeof(cAnimTargetConstProxy) == 0x1c,
              "cAnimTargetConstProxy layout");

extern "C" const uint8_t AN_cAnimTargetConstProxy_Constructor; // 0xa326e0, the constructor's hook entry

} // namespace nGZSceneDBAnim
