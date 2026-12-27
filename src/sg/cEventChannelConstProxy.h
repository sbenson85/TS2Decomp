#pragma once
#include "sg/cEventChannel.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cEventChannelConstProxy (lane 261118l, row AN-3c; real C++ since lane 261215x): cIEventChannel over a
// loaded animation's constant event keys (cEventKeyConst records, 14 bytes each). RVAs are 1.18.0.187. It is a member of
// the animation's image header, built in place (placement new) by its owner (cAnimResourceConst::ReadImage 0xa16630,
// BuildHeaderFields 0xa12640), which then sets the owner; the constructor stores only the vtable (0xa29320). Never
// destroyed or reference counted.
//
// Layout (8 bytes, no virtual bases; the image's vtable 0xe67f50, 24 slots):
//   +0x00 vtable
//   +0x04 the owner (the constant animation resource)
//
// Slots whose image bodies are shared with other classes' tables (not hooked): 1-3, 5, 8-11, 14-17, 23.
namespace nGZSceneDBAnim {

class cAnimResourceConst; // sg/cAnimResourceConst.h

class cEventChannelConstProxy : public cIEventChannel {
public:
    static constexpr uint32_t kTypeId = 0xbb426c5e;
    static constexpr uint32_t kVersion = 1;

    // 0xa29320: the vtable only; the owner is the caller's to set.
    cEventChannelConstProxy();

    bool QueryInterface(uint32_t riid, void **ppv) override;                 // 0, 0xa29810
    uint32_t AddRef() override;                                              // 1 (shared): 1
    uint32_t Release() override;                                             // 2 (shared): 1
    void Read(ifaces::cIGZPersistReader *reader) override;                   // 3 (shared): nothing
    cPersistTypeInfo GetTypeInfo() override;                                 // 4, 0xa29870
    void Write(ifaces::cIGZPersistWriter *writer) override;                  // 5 (shared): nothing
    cIGZUnknown *KeyAt(uint32_t index) override;                             // 6, 0xa29340
    cIGZUnknown *GetAt(uint32_t index) override;                             // 7, 0xa29340
    uint32_t PushBack(cIGZUnknown *key) override;                            // 8 (shared): 0
    void RemoveAt(uint32_t index) override;                                  // 9 (shared): nothing
    void EraseFrom(uint32_t index) override;                                 // 10 (shared): nothing
    void Clear() override;                                                   // 11 (shared): nothing
    int32_t Find(cIGZUnknown *key, uint32_t start) override;                 // 12, 0xa29360
    uint32_t Count() override;                                               // 13, 0xa29800
    cIGZPersistSerializableReferent *AsPersist() override;                   // 14 (shared): null
    cIGZPersistSerializableReferent *AsPersistConst() override;              // 15 (shared): null
    void SetOwner(void *owner) override;                                     // 16 (shared): nothing
    void *GetOwner() override;                                               // 17 (shared)
    uint32_t FirstAfter(float time, uint32_t start) override;                // 18, 0xa29780
    uint32_t FirstAtOrAfter(float time, uint32_t start) override;            // 19, 0xa29700
    int32_t FindValue(uint32_t value, int32_t start, bool reverse) override; // 20, 0xa293b0
    int32_t FindValueText(uint32_t value, const char *key, const char *text, int32_t start,
                          bool reverse) override; // 21, 0xa29440
    int32_t FindValueNumber(uint32_t value, const char *key, int32_t number, int32_t start,
                            bool reverse) override; // 22, 0xa295a0
    virtual void *GetOwnerInfo();                   // 23 (shared)

    cAnimResourceConst *mOwner; // +0x04
};
static_assert(sizeof(cEventChannelConstProxy) == 8 && offsetof(cEventChannelConstProxy, mOwner) == 4,
              "cEventChannelConstProxy layout");

extern "C" const uint8_t AN_cEventChannelConstProxy_Constructor; // 0xa29320, the constructor's hook entry

} // namespace nGZSceneDBAnim
