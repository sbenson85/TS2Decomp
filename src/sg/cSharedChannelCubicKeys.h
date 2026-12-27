#pragma once
#include "sg/cSharedChannel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneDBAnim {

// One key of a cubic key channel: the time, the value and the two tangents.
struct CubicKey {
    float time;
    float value;
    float inTangent;
    float outTangent;
};
using CubicKeyList = std::vector<CubicKey>;

// cISharedChannelCubicKeys (iid 0x7d35d70a): the key channel interface, cISharedChannel's 29 slots (its own copy, not
// the virtual one) and 28 more. `channel` indexes the lists (one per component of the target); no index is checked.
class cISharedChannelCubicKeys : public cISharedChannel {
public:
    virtual void ReserveKeys(uint32_t count, uint32_t channel) = 0;                                     // 29
    virtual void AddKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                        bool replace) = 0;                                                              // 30
    virtual void InsertKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                           bool replace) = 0;                                                           // 31
    virtual void EraseKey(uint32_t index, uint32_t channel) = 0;                                        // 32
    virtual void ClearKeys(uint32_t channel) = 0;                                                       // 33
    virtual void ClearAllKeys() = 0;                                                                    // 34
    virtual void SetKeyTime(float time, uint32_t index, uint32_t channel) = 0;                          // 35
    virtual void SetKeyValue(float value, uint32_t index, uint32_t channel) = 0;                        // 36
    virtual void SetKeyInTangent(float value, uint32_t index, uint32_t channel) = 0;                    // 37
    virtual void SetKeyOutTangent(float value, uint32_t index, uint32_t channel) = 0;                   // 38
    virtual void SetReplacesBase(bool value) = 0;                                                             // 39
    virtual void MarkSteps() = 0;                                                                       // 40
    virtual void Optimize(bool dropFlat, bool resample, cISharedChannelCubicKeys *source) = 0;          // 41
    virtual void ShiftKeyTimes(uint32_t mode) = 0;                                                      // 42
    virtual void FitTangents(uint32_t index, uint32_t channel) = 0;                                     // 43
    virtual int32_t KeyCapacity(uint32_t channel) = 0;                                                  // 44
    virtual float GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent,
                         float *outTangent) = 0;                                                        // 45
    virtual float KeyTime(uint32_t index, uint32_t channel) = 0;                                        // 46
    virtual float KeyValue(uint32_t index, uint32_t channel) = 0;                                       // 47
    virtual float KeyInTangent(uint32_t index, uint32_t channel) = 0;                                   // 48
    virtual float KeyOutTangent(uint32_t index, uint32_t channel) = 0;                                  // 49
    virtual int32_t FindKey(float time, uint32_t start, uint32_t channel) = 0;                          // 50
    virtual bool FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first,
                              int32_t *last) = 0;                                                       // 51
    virtual int32_t KeyCount(uint32_t channel) = 0;                                                     // 52
    virtual uint8_t HasSteps() = 0;                                                                    // 53
    virtual float *EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel, float *v1,
                                 float *v2) = 0;                                                        // 54
    virtual bool Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope) = 0; // 55
    virtual bool Evaluate(float time, int32_t *index, uint32_t channel, float *out) = 0;                // 56
};

// nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117h, row AN-1h; real C++ inheritance since lane 261122l): a shared
// channel holding, for each component of its target, a list of cubic keys. The RTTI's bases: virtual
// cISharedChannelCubicKeys (on a cISharedChannel of its own), then cSharedChannel (on the virtual cISharedChannel).
//
// Layout (0xa8 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe630ec, 4 slots: 0 the deleting destructor, 1 Owner, 2 SetFlag, 3 MergeSteps)
//   +0x04 vbptr (the image's 0xe6325c {-4, 0xa0, 0x98}: word 1 = the cISharedChannel face, word 2 = the keys face)
//   +0x08..+0x83 cSharedChannel's fields      +0x84 the latest key time over all lists
//   +0x88 byte (stream byte 1; slots 27, 39)  +0x89 byte (stream byte 2; slots 40, 53)
//   +0x8c the lists (one heap vector per component; a failed allocation leaves a null entry)
//   +0x98 vtordisp, +0x9c the cISharedChannelCubicKeys face (the image's 0xe63100, 57 slots)
//   +0xa0 vtordisp, +0xa4 the cISharedChannel face (the image's 0xe631e8, 29 slots: thunks to the keys face's bodies)
//
// The image's face bodies take `this` = the keys face's static place (object + 0x9c) behind vtordisp thunks that are
// not ours; the hooks reach our overrides through cSharedChannelCubicKeysAdapters. The bodies call their own slots
// through the vbtable (so a derived class's override would run), as the compiler's virtual calls do here. The slots
// the image routes to cSharedChannel's bodies (`add ecx, -0x14`) are its members here too.
class cSharedChannelCubicKeys : public virtual cISharedChannelCubicKeys, public cSharedChannel {
public:
    static constexpr uint32_t kVTable = 0xe630ec;     // the image's primary vtable
    static constexpr uint32_t kKeysVTable = 0xe63100; // the image's cISharedChannelCubicKeys face, 57 slots
    static constexpr uint32_t kFaceVTable = 0xe631e8; // the image's cISharedChannel face, 29 slots
    static constexpr uint32_t kVbTable = 0xe6325c;
    static constexpr uint32_t kSize = 0xa8;
    static constexpr int32_t kKeysFaceOffset = 0x9c;  // the keys face's static place (the adapters' distance)

    // 0x9e2fa0 (ret 4): cSharedChannel's constructor, then time 0, the first flag byte 1 and the second 0, no lists.
    cSharedChannelCubicKeys();
    // 0x9e3050: every list emptied (slot 34's body, called directly), each list freed (a null entry skipped), the list
    // of lists freed, then cSharedChannel's destructor.
    ~cSharedChannelCubicKeys() override;               // primary slot 0: the deleting destructor 0x9e31a0
    cSharedChannelCubicKeys(const cSharedChannelCubicKeys &) = delete;
    cSharedChannelCubicKeys &operator=(const cSharedChannelCubicKeys &) = delete;

    // 0x9e3da0 (cdecl, EH): a new object; returns its keys face, or null when the allocation fails.
    static cISharedChannelCubicKeys *Create();

    // ---- the primary vtable ----
    // 3, 0x9e4710 (cSharedChannelCubicKeys.copy.cpp): `source`'s component 0 keys (its slots 52 and 45) merged into
    // `component`'s list as steps: keys at or after each source key's in-tangent time erased, the neighbours'
    // tangents set, three keys inserted (slots 31, 32, 37, 38, 40, 46, 47, 50, 52).
    virtual void MergeSteps(cISharedChannelCubicKeys *source, uint32_t component);

    // ---- cISharedChannel (both copies; this = the keys face) ----
    // 0, 0x9e4ee0: false with no ppv; iid 0x7d35d70a gives the keys face, AddRef'd by cSharedChannel's AddRef
    // called directly; any other iid goes to cSharedChannel's.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;                                   // 1: cSharedChannel's
    uint32_t Release() override;                                  // 2: cSharedChannel's
    void Read(ifaces::cIGZPersistReader *reader) override;        // 3, 0x9e4f60: ReadKeys's work
    cPersistTypeInfo GetTypeInfo() override;                      // 4, 0x9e54d0: "cSharedChannelCubicKeys", count 3
    void Write(ifaces::cIGZPersistWriter *writer) override;       // 5, 0x9e56f0: WriteKeys's work
    void *GetOwnerInfo() override;                             // 6: cSharedChannel's
    // 7, 0x9e46a0: cSharedChannel's SetTarget, then one new empty list appended per target component (the target's
    // slot 3; the existing lists are kept). Returns the word.
    uint32_t SetTarget(void *target, uint32_t word) override;
    void SetOwner(void *owner) override;                          // 8: cSharedChannel's
    uint32_t SetName(const char *name) override;                  // 9: cSharedChannel's
    std::string *SetText(const char *text) override;              // 10: cSharedChannel's
    void Unidentified11(uint32_t value) override;                         // 11: cSharedChannel's (empty)
    // 12, 0x9e3600 (cSharedChannelCubicKeys.copy.cpp): every component (the target's slot 3) constant
    // (IsComponentConstant)? Primary slot 2 is told the answer (0 at the first that is not, else 1).
    bool IsConstant() override;
    // 13, 0x9e4e20: slot 12 first (its answer unused); then each constant component's keys after the first erased
    // (slot 32, from the last down).
    void Collapse() override;
    // 14, 0x9e3470: 0 without a target or a handler (the target's slot 4); else the handler's slot 7 with the keys face.
    uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) override;
    ifaces::cIChannelType *GetTarget() override;                                   // 15: cSharedChannel's
    uint32_t ChannelTypeId() override;                            // 16: cSharedChannel's
    // 17, 0x9e33d0: the handler's slot 5 with the arguments and the keys face.
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override;
    // 18, 0x9e3370: the handler's slot 6 with the arguments and the keys face.
    uint32_t Apply(float time, int32_t *ids, void *out) override;
    const char *GetName() override;                               // 19: cSharedChannel's
    uint32_t CopySwappedNameTo(void *string) override;            // 20: cSharedChannel's
    uint32_t GetNameCrc() override;                               // 21: cSharedChannel's
    uint32_t GetSwappedNameCrc() override;                        // 22: cSharedChannel's
    const char *GetText() override;                               // 23: cSharedChannel's
    int32_t FindTextIndex() override;                             // 24: cSharedChannel's
    cIIKChain *FindTextItem() override;                                // 25: cSharedChannel's
    float Duration() override;                                    // 26: the latest key time
    uint32_t ReplacesBase() override;                                   // 27: the first flag byte; see cISharedChannel
    bool GetFlag() override;                                      // 28: cSharedChannel's

    // ---- cISharedChannelCubicKeys ----
    void ReserveKeys(uint32_t count, uint32_t channel) override;  // 29, 0x9e5210 (std::vector::reserve)
    // 30, 0x9e31d0: the key appended; with `replace`, when the list has two keys or more (slot 52) and the one before
    // the last (slot 46) has this time, the last is erased first. The latest time follows.
    void AddKey(float time, float value, float inTangent, float outTangent, uint32_t channel, bool replace) override;
    // 31, 0x9e49b0 (.copy.cpp): the key inserted in time order (after keys of the same time); with `replace`, when the
    // key two before the place has this time, the one between is erased first.
    void InsertKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                   bool replace) override;
    // 32, 0x9e51b0: key `index` erased; the latest time recomputed when its time was the latest.
    void EraseKey(uint32_t index, uint32_t channel) override;
    void ClearKeys(uint32_t channel) override;                    // 33, 0x9e3530: emptied, the latest time recomputed
    void ClearAllKeys() override;                                 // 34, 0x9e3560: every list emptied (no null check)
    // 35-38, 0x9e5370 / 0x9e52e0 / 0x9e5310 / 0x9e5340: one field of key `index`.
    void SetKeyTime(float time, uint32_t index, uint32_t channel) override;
    void SetKeyValue(float value, uint32_t index, uint32_t channel) override;
    void SetKeyInTangent(float value, uint32_t index, uint32_t channel) override;
    void SetKeyOutTangent(float value, uint32_t index, uint32_t channel) override;
    void SetReplacesBase(bool value) override;                          // 39
    void MarkSteps() override;                                    // 40, 0x9e53c0: the second flag byte set
    // 41, 0x9e3690 (.resample.cpp): for each component, `source`'s keys re-evaluated here and merged (slot 56, primary
    // slot 3), the keys resampled at 30 per 1000 time units and refitted (slot 43), and keys that change nothing
    // dropped.
    void Optimize(bool dropFlat, bool resample, cISharedChannelCubicKeys *source) override;
    // 42, 0x9e53d0 (.eval.cpp): key times whose integer part ends in 67 (and in 34 unless `mode` is 33) moved back 1,
    // unless the key before is exactly 1 earlier.
    void ShiftKeyTimes(uint32_t mode) override;
    // 43, 0x9e55c0 (.eval.cpp): the outer tangents of keys index..index+3 refitted to the curve through their values.
    void FitTangents(uint32_t index, uint32_t channel) override;
    int32_t KeyCapacity(uint32_t channel) override;               // 44, 0x9e3310: 0 with no target (slot 15)
    // 45, 0x9e4d30: the value and tangents stored through the pointers (in that order); returns the time.
    float GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent, float *outTangent) override;
    // 46-49, 0x9e4d10 / 0x9e4c80 / 0x9e4cb0 / 0x9e4ce0: one field of key `index`.
    float KeyTime(uint32_t index, uint32_t channel) override;
    float KeyValue(uint32_t index, uint32_t channel) override;
    float KeyInTangent(uint32_t index, uint32_t channel) override;
    float KeyOutTangent(uint32_t index, uint32_t channel) override;
    // 50, 0x9e4520 (.eval.cpp): the last key at or before `time` searched from key `start` (clamped); -1 when none or
    // the list is empty.
    int32_t FindKey(float time, uint32_t start, uint32_t channel) override;
    // 51, 0x9e45b0: FindKey for `t1` into *first, then the last key at or before `t2` from there into *last; false
    // (both -1) for an empty list.
    bool FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first, int32_t *last) override;
    int32_t KeyCount(uint32_t channel) override;                  // 52, 0x9e4dd0: 0 with no target (slot 15)
    uint8_t HasSteps() override;                                 // 53
    // 54, 0x9e4200: the curve at `t1` and `t2` (slot 51 from *start, which is updated), holding over keys of equal
    // time; returns `v2`.
    float *EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel, float *v1,
                         float *v2) override;
    // 55, 0x9e3e50: the cubic Hermite value and slope at `time` through slots 45-52.
    bool Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope) override;
    // 56, 0x9e40d0: the cubic Hermite value at `time`, read from the list directly.
    bool Evaluate(float time, int32_t *index, uint32_t channel, float *out) override;

    // Read's and Write's bodies with the image's eax (the slots return nothing; the hooks' adapters pass it on).
    uint32_t ReadKeys(ifaces::cIGZPersistReader *reader);
    uint32_t WriteKeys(ifaces::cIGZPersistWriter *writer);

    // 0x9e3590: the latest key time again: 0, then each non-empty list's last key time when it is greater.
    void RecomputeMaxTime();
    // 0x9e4b00 (.copy.cpp): whether `component` is constant: no keys, or every key with the first key's value and both
    // tangents 0 (slots 52 and 47-49; a NaN is never equal).
    bool IsComponentConstant(uint32_t component);

    CubicKeyList &Keys(uint32_t channel) { return *mLists.data()[channel]; }

    float mMaxTime;                       // +0x84
    uint8_t mReplacesBase;                // +0x88 the channel replaces the ones below it (else it adds to them);
                                          // constructed 1, streamed, slot 27 answers it, slot 39 sets it
    uint8_t mHasSteps;                    // +0x89 two keys at one time may be a step (streamed from version 3):
                                          // ZeroKeyRange marks it, resampling clears it and MergeSteps marks it again
    std::vector<CubicKeyList *> mLists;   // +0x8c {first, last, end}
};
static_assert(sizeof(CubicKey) == 16);
static_assert(sizeof(std::vector<CubicKeyList *>) == 12, "the Release build's vector has no proxy");
static_assert(sizeof(CubicKeyList) == 12, "the Release build's vector has no proxy");
static_assert(sizeof(cSharedChannelCubicKeys) == cSharedChannelCubicKeys::kSize &&
                  offsetof(cSharedChannelCubicKeys, mMaxTime) == 0x84 &&
                  offsetof(cSharedChannelCubicKeys, mReplacesBase) == 0x88 &&
                  offsetof(cSharedChannelCubicKeys, mHasSteps) == 0x89 && offsetof(cSharedChannelCubicKeys, mLists) == 0x8c,
              "cSharedChannelCubicKeys layout");

// The type id 0x5d35d710 (0x9e3e10, cdecl, no arguments).
uint32_t CubicKeysTypeId();

// The RVA hooks' entry points (src/hook/tables/AnimKeys.cpp): each the class's member, called qualified, `this` from
// the keys face's static place (object + 0x9c), as the image's bodies take it; the object-level ones take the object.
struct cSharedChannelCubicKeysAdapters {
    using Object = cSharedChannelCubicKeys;
    static void __fastcall Destruct(Object *self, void *);                                             // 0x9e3050
    static Object *__fastcall DeletingDestructor(Object *self, void *, uint32_t flags);                // 0x9e31a0
    static void __fastcall RecomputeMaxTime(Object *self, void *);                                      // 0x9e3590
    static bool __fastcall IsComponentConstant(Object *self, void *, uint32_t component);              // 0x9e4b00
    static void __fastcall MergeSteps(Object *self, void *, cISharedChannelCubicKeys *source, uint32_t component); // 0x9e4710
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);             // 0x9e4ee0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x9e4f60
    static SharedChannelTypeName *__fastcall GetTypeName(void *face, void *, SharedChannelTypeName *out); // 0x9e54d0
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x9e56f0
    static uint32_t __fastcall SetTarget(void *face, void *, void *target, uint32_t word);              // 0x9e46a0
    static bool __fastcall AllComponentsConstant(void *face, void *);                                   // 0x9e3600
    static void __fastcall TrimConstantComponents(void *face, void *);                                  // 0x9e4e20
    static uint32_t __fastcall ForEachBetween(void *face, void *, float a, float b, float c, uint32_t word); // 0x9e3470
    // face 2 slot 17: the channel type's handler's slot 5 (cIChannelStrategy::ApplyKeysCached) over these keys
    static uint32_t __fastcall ApplyCached(void *face, void *, float time, uint32_t a, uint32_t b, uint32_t c); // 0x9e33d0
    static uint32_t __fastcall Apply(void *face, void *, float time, int32_t *ids, void *out);    // 0x9e3370
    static void __fastcall ReserveKeys(void *face, void *, uint32_t count, uint32_t channel);           // 0x9e5210
    static void __fastcall AddKey(void *face, void *, float time, float value, float inTangent, float outTangent,
                                  uint32_t channel, bool replace);                                      // 0x9e31d0
    static void __fastcall InsertKey(void *face, void *, float time, float value, float inTangent, float outTangent,
                                     uint32_t channel, bool replace);                                   // 0x9e49b0
    static void __fastcall EraseKey(void *face, void *, uint32_t index, uint32_t channel);              // 0x9e51b0
    static void __fastcall ClearKeys(void *face, void *, uint32_t channel);                             // 0x9e3530
    static void __fastcall ClearAllKeys(void *face, void *);                                            // 0x9e3560
    static void __fastcall SetKeyTime(void *face, void *, float time, uint32_t index, uint32_t channel); // 0x9e5370
    static void __fastcall SetKeyValue(void *face, void *, float value, uint32_t index, uint32_t channel); // 0x9e52e0
    static void __fastcall SetKeyInTangent(void *face, void *, float value, uint32_t index, uint32_t channel); // 0x9e5310
    static void __fastcall SetKeyOutTangent(void *face, void *, float value, uint32_t index, uint32_t channel); // 0x9e5340
    static void __fastcall MarkSteps(void *face, void *);                                               // 0x9e53c0
    static void __fastcall Optimize(void *face, void *, bool dropFlat, bool resample,
                                    cISharedChannelCubicKeys *source);                                  // 0x9e3690
    static void __fastcall ShiftKeyTimes(void *face, void *, uint32_t mode);                            // 0x9e53d0
    static void __fastcall FitTangents(void *face, void *, uint32_t index, uint32_t channel);           // 0x9e55c0
    static int32_t __fastcall KeyCapacity(void *face, void *, uint32_t channel);                        // 0x9e3310
    static float __fastcall GetKey(void *face, void *, uint32_t index, uint32_t channel, float *value,
                                   float *inTangent, float *outTangent);                                // 0x9e4d30
    static float __fastcall KeyTime(void *face, void *, uint32_t index, uint32_t channel);              // 0x9e4d10
    static float __fastcall KeyValue(void *face, void *, uint32_t index, uint32_t channel);             // 0x9e4c80
    static float __fastcall KeyInTangent(void *face, void *, uint32_t index, uint32_t channel);         // 0x9e4cb0
    static float __fastcall KeyOutTangent(void *face, void *, uint32_t index, uint32_t channel);        // 0x9e4ce0
    static int32_t __fastcall FindKey(void *face, void *, float time, uint32_t start, uint32_t channel); // 0x9e4520
    static bool __fastcall FindKeyRange(void *face, void *, float t1, float t2, uint32_t start, uint32_t channel,
                                        int32_t *first, int32_t *last);                                 // 0x9e45b0
    static int32_t __fastcall KeyCount(void *face, void *, uint32_t channel);                           // 0x9e4dd0
    static float *__fastcall EvaluateRange(void *face, void *, float t1, float t2, float hold, uint32_t *start,
                                           uint32_t channel, float *v1, float *v2);                     // 0x9e4200
    static bool __fastcall Hermite(void *face, void *, float time, int32_t *index, uint32_t channel, float *value,
                                   float *slope);                                                       // 0x9e3e50
    static bool __fastcall Evaluate(void *face, void *, float time, int32_t *index, uint32_t channel,
                                    float *out);                                                        // 0x9e40d0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), by a C
// name the linker resolves (/alternatename in cSharedChannelCubicKeys.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelCubicKeys_Constructor;

} // namespace nGZSceneDBAnim
