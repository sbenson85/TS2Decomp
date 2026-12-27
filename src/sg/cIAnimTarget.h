#pragma once
#include "sg/SGNodeInterfaces.h" // cIGZPersistSerializableReferent

#include <cstdint>

// nGZSceneDBAnim::cIAnimTarget (iid 0xa9de45ae; the image's own table 0xe65ba0, 37 slots): one animation target, a
// named, kinded set of animation channels and IK chains. cAnimTarget (src/sg/cAnimTarget.h) implements it over its own
// vectors; cAnimTargetConstProxy (src/sg/cAnimTargetConstProxy.h) over a loaded animation's constant record, where the
// setters do nothing. Slots 3-6 are the persist referent's; slot 6 asks the owner. RVAs are 1.18.0.187.
//
// The interface has const / non-const twins (12/13, 14/15, 16/17, 20/21, 22/23, 24/25) whose bodies differ only in
// which twin they fetch an item through; MSVC lays overloads out of order, so each twin has its own name.
namespace nGZSceneDBAnim {

class cIAnimResource; // sg/cAnimResourceConst.h
class cISharedChannel; // sg/cSharedChannel.h
class cIIKChain;      // sg/cIKChain.h

class cIAnimTarget : public cIGZPersistSerializableReferent {
public:
    static constexpr uint32_t kIid = 0xa9de45ae;

    virtual void SetOwner(cIAnimResource *owner) = 0;                                    // 7
    virtual cIGZString *SetName(const char *name) = 0;                                    // 8: the name, assigned
    virtual void SetKind(uint32_t kind) = 0;                                             // 9
    virtual void AddChannel(cISharedChannel *channel) = 0;                               // 10: counted; told its target
    virtual void RemoveChannel(uint32_t index) = 0;                                      // 11
    virtual cISharedChannel *ChannelsAt(uint32_t index) = 0;                             // 12 (unchecked)
    virtual cISharedChannel *ChannelsAtConst(uint32_t index) = 0;                        // 13
    virtual cISharedChannel *FindChannelByName(const char *name, uint32_t type) = 0;      // 14
    virtual cISharedChannel *FindChannelByNameConst(const char *name, uint32_t type) = 0; // 15
    virtual cISharedChannel *FindChannel(uint32_t nameCrc, uint32_t type) = 0;            // 16
    virtual cISharedChannel *FindChannelConst(uint32_t nameCrc, uint32_t type) = 0;       // 17
    virtual void AddIKChain(cIIKChain *chain) = 0;                                       // 18: counted; told its target
    virtual void RemoveIKChain(uint32_t index) = 0;                                      // 19
    virtual cIIKChain *ChainsAt(uint32_t index) = 0;                                   // 20 (unchecked)
    virtual cIIKChain *ChainsAtConst(uint32_t index) = 0;                              // 21
    virtual cIIKChain *FindChainByName(const char *name) = 0;                            // 22
    virtual cIIKChain *FindChainByNameConst(const char *name) = 0;                       // 23
    virtual cIIKChain *FindChainByNameCrc(uint32_t nameCrc) = 0;                         // 24
    virtual cIIKChain *FindChainByNameCrcConst(uint32_t nameCrc) = 0;                    // 25
    virtual cIAnimResource *Owner() = 0;                                                 // 26
    virtual const char *NameText() = 0;                                                  // 27
    virtual uint32_t Kind() = 0;                                                         // 28
    virtual bool IsValidKind() = 0;                                                      // 29: 1..6
    virtual int32_t ChannelIndex(const cISharedChannel *channel) = 0;                    // 30: -1 when absent
    virtual uint32_t ChannelsCount() = 0;                                                 // 31
    virtual bool ChannelFreeOfChains(uint32_t index) = 0;                                // 32
    virtual bool ChannelInAnyChain(uint32_t index) = 0;                                  // 33
    virtual bool AnyChainMatches(uint32_t flag) = 0;                                     // 34
    virtual int32_t ChainIndex(const cIIKChain *chain) = 0;                              // 35: -1 when absent
    virtual uint32_t ChainsCount() = 0;                                                   // 36
};

} // namespace nGZSceneDBAnim
