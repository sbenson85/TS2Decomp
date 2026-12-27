#pragma once
#include "sg/AnimKeyImage.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy4 (lane 261116l; real C++ inheritance since lane 261123a): the
// key-channel element of v6 and v7 ANIM images, the only versions that ship (0x18 bytes of image memory,
// image::ElementV6; ReadImage constructs it in place with PlaceVTable, 0xa2db10). Vtable 0xe68324, 58 slots. Each
// component's keys are packed by the 5-bit type in its descriptor (bits 16-20; image::KeyBytesV6). This file holds the
// small slots and accessors; the key decoders and evaluators (slots 45-51, 54, 56) are AN-1d..AN-1f in
// docs/subsystems/animation.md.
//
// The RTTI: single inheritance, every base at +0 (cISharedChannelCubicKeys, cISharedChannel,
// cIGZPersistSerializableReferent, cIGZPersistSerializable2, cIGZUnknown). Slots 0, 17 and 55 are the proxy family's
// bodies (cSharedChannelCubicKeysProxyFamily.h); the rest not listed with an RVA are bodies folded with unrelated
// classes, written here as what they do.
namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneDBAnim {

class cAnimResourceConst;

class cSharedChannelCubicKeysConstProxy4 : public cISharedChannelCubicKeys {
public:
    static constexpr uint32_t kVTable = 0xe68324; // the image's, 58 slots
    static constexpr uint32_t kTypeId = 0x5d35d713;

    // Only the vtable pointer: every field is image data ReadImage has read and fixed up already.
    cSharedChannelCubicKeysConstProxy4();                                               // 0xa2db10
    cSharedChannelCubicKeysConstProxy4 *PlaceVTable();                                  // ReadImage's call

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override;                           // 0: family 0xa2a080
    uint32_t AddRef() override;                                                        // 1: 1 (not counted)
    uint32_t Release() override;                                                       // 2: 1
    // cIGZPersistSerializableReferent
    void Read(ifaces::cIGZPersistReader *reader) override;                             // 3: nothing
    // 4, 0xa32600 (AN-1f, lane 261117a): a new cRZString with the class name, AddRef'd, the type id and the count 2.
    cPersistTypeInfo GetTypeInfo() override;
    void Write(ifaces::cIGZPersistWriter *writer) override;                            // 5: nothing
    void *GetOwnerInfo() override;                                                  // 6: shared_vf_a29850
    // cISharedChannel
    uint32_t SetTarget(void *target, uint32_t word) override;                          // 7: nothing
    void SetOwner(void *owner) override;                                               // 8: nothing
    uint32_t SetName(const char *name) override;                                       // 9: nothing
    std::string *SetText(const char *text) override;                                   // 10: nothing
    void Unidentified11(uint32_t value) override;                                              // 11: nothing
    bool IsConstant() override;                                                        // 12: false
    void Collapse() override;                                                          // 13: nothing
    uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) override; // 14: nothing
    ifaces::cIChannelType *GetTarget() override;                                                        // 15: 0xa2db60, flags 22-24
    uint32_t ChannelTypeId() override;                                                 // 16: 0xa2db20, flags 17-21
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override;          // 17: family 0xa299c0
    uint32_t Apply(float time, int32_t *ids, void *other) override;                   // 18: shared_vf_a29980
    const char *GetName() override;                                                    // 19: +0xc
    uint32_t CopySwappedNameTo(void *string) override;                                 // 20: 0xa32520
    uint32_t GetNameCrc() override;                                                    // 21: +8
    // 22, 0xa32460: NameCrc of the side-swapped name (built by this element's slot 20 into a local string).
    uint32_t GetSwappedNameCrc() override;
    // 23, 0xa313d0: FindTextItem()'s name (the item's slot 26), or null when there is no such item.
    const char *GetText() override;
    int32_t FindTextIndex() override;                                                  // 24, 0xa313b0: flags 25-28, 0xf reads as -1
    // 25, 0xa31300: item number FindTextIndex() of the owner's targets (every item of every group of the owner's
    // cIAnimResourceConst face, numbered from 0), or null when the index is 0xf or past the last item.
    cIIKChain *FindTextItem() override;
    float Duration() override;                                                         // 26, 0xa2dbd0: flags 0-14
    uint32_t ReplacesBase() override;                                                        // 27: flags bit 15; see cISharedChannel
    bool GetFlag() override;                                                           // 28: flags bit 16
    // cISharedChannelCubicKeys
    void ReserveKeys(uint32_t count, uint32_t channel) override;                       // 29: nothing
    void AddKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                bool replace) override;                                                // 30: nothing
    void InsertKey(float time, float value, float inTangent, float outTangent, uint32_t channel,
                   bool replace) override;                                             // 31: nothing
    void EraseKey(uint32_t index, uint32_t channel) override;                          // 32: nothing
    void ClearKeys(uint32_t channel) override;                                         // 33: nothing
    void ClearAllKeys() override;                                                      // 34: nothing
    void SetKeyTime(float time, uint32_t index, uint32_t channel) override;            // 35: nothing
    void SetKeyValue(float value, uint32_t index, uint32_t channel) override;          // 36: nothing
    void SetKeyInTangent(float value, uint32_t index, uint32_t channel) override;      // 37: nothing
    void SetKeyOutTangent(float value, uint32_t index, uint32_t channel) override;     // 38: nothing
    void SetReplacesBase(bool value) override;                                               // 39: nothing
    void MarkSteps() override;                                                         // 40: nothing
    void Optimize(bool dropFlat, bool resample, cISharedChannelCubicKeys *source) override; // 41: nothing
    void ShiftKeyTimes(uint32_t mode) override;                                        // 42: nothing
    void FitTangents(uint32_t index, uint32_t channel) override;                       // 43: nothing
    int32_t KeyCapacity(uint32_t channel) override;                                    // 44: 0
    // AN-1d (lane 261116n). 45, 0xa32420: key `index` of `channel` through Proxy4DecodeKey (value and both tangents
    // stored, the key's time returned).
    float GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent, float *outTangent) override;
    float KeyTime(uint32_t index, uint32_t channel) override;                          // 46, 0xa32280: 0.0 for types without keys
    float KeyValue(uint32_t index, uint32_t channel) override;                         // 47, 0xa31cd0
    float KeyInTangent(uint32_t index, uint32_t channel) override;                     // 48, 0xa31ed0 (with 0xa2dd20)
    float KeyOutTangent(uint32_t index, uint32_t channel) override;                    // 49, 0xa31f00: key index+1 minus key index
    // 50, 0xa31480: the last key at or before `time`, searching from `start` (clamped to the last key); -1 when there
    // is none or no keys.
    int32_t FindKey(float time, uint32_t start, uint32_t channel) override;
    // 51, 0xa31800: FindKey for `t1` into *first, then from there the last key at or before `t2` into *last. False
    // (both -1) when the component has no keys.
    bool FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first, int32_t *last) override;
    int32_t KeyCount(uint32_t channel) override;                                       // 52, 0xa32540: 0 with no slot 15 object
    uint8_t HasSteps() override;                                                      // 53, 0xa31cc0: descriptor bit 21 of component 0
    // AN-1e (lane 261116q). 54, 0xa2f3a0 (in cSharedChannelCubicKeysConstProxy4.eval.cpp): the curve of `channel` at
    // `t1` into *v1 and at `t2` into *v2 (cubic Hermite between a key and the next). The keys are found as FindKeyRange
    // does from *start, and *start gets the first one (at least 0). A run of keys with the same time is a step: a time
    // inside the run at or below `hold` evaluates past it, one above `hold` holds before it. Returns v2 (left in eax by
    // the original's single exit, which stores through it last).
    float *EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel, float *v1,
                         float *v2) override;
    bool Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope) override; // 55: family 0xa29a30
    // AN-1f. 56, 0xa2e060 (in cSharedChannelCubicKeysConstProxy4.sample.cpp): the curve of `channel` at `time` into
    // *out, the key search starting from *index. Before the first key or with no keys: the first key's value (for the
    // types without keys, the bits of the clamped start index with the type as the low byte), *index = 0, false. At or
    // past the last key: its value, *index = the last key, false. Otherwise the cubic to the next key, *index = the key
    // found, true.
    bool Evaluate(float time, int32_t *index, uint32_t channel, float *out) override;
    // The class's own
    // UNKNOWN: slot 57 of vtable 0xe68324 is the folded empty body 0x1b9a50 (the v3-v5 classes' slot 58); no caller of
    // this slot known (its xrefs are shared with many classes, and tools/callers.py cannot see virtual calls).
    virtual void UnidentifiedSlot57(uint32_t a, uint32_t b);                                       // 57: nothing

    // image::ElementV6 from +4 (the names are the element's; the static_asserts below tie them to it).
    cAnimResourceConst *owner;          // +4: slot 6's owner, slots 23-25's target list
    uint32_t nameCrc;                   // +8: slot 21
    const char *name;                   // +0xc: slot 19
    // +0x10: bits 0-14 duration (26), 15 slot 27, 16 slot 28, 17-21 slot 16's index, 22-24 slot 15's index, 25-28
    // slot 24, 29-31 the component count
    uint32_t flags;
    image::Component *components;       // +0x14
};

static_assert(sizeof(cSharedChannelCubicKeysConstProxy4) == sizeof(image::ElementV6));
#define CUBIC_KEYS_V6_AT(field)                                                                                        \
    static_assert(offsetof(cSharedChannelCubicKeysConstProxy4, field) == offsetof(image::ElementV6, field))
CUBIC_KEYS_V6_AT(owner);
static_assert(offsetof(cSharedChannelCubicKeysConstProxy4, nameCrc) == offsetof(image::ElementV6, unknown8));
CUBIC_KEYS_V6_AT(name);
CUBIC_KEYS_V6_AT(flags);
CUBIC_KEYS_V6_AT(components);
#undef CUBIC_KEYS_V6_AT

// The hooked bodies' entries (the image's vtable calls them with `this` = the element): our overrides, called
// non-virtually.
struct cSharedChannelCubicKeysConstProxy4Adapters {
    using Object = cSharedChannelCubicKeysConstProxy4;
    static SharedChannelTypeName *__fastcall GetTypeName(Object *self, void *, SharedChannelTypeName *out); // 0xa32600
    static uint32_t __fastcall GetSwappedNameCrc(Object *self, void *);                               // 0xa32460
    static const char *__fastcall GetText(Object *self, void *);                                      // 0xa313d0
    static int32_t __fastcall FindTextIndex(Object *self, void *);                                    // 0xa313b0
    static void *__fastcall FindTextItem(Object *self, void *);                                       // 0xa31300
    static float __fastcall Duration(Object *self, void *);                                           // 0xa2dbd0
    static float __fastcall GetKey(Object *self, void *, uint32_t index, uint32_t channel, float *value,
                                   float *inTangent, float *outTangent);                              // 0xa32420
    static float __fastcall KeyTime(Object *self, void *, uint32_t index, uint32_t channel);         // 0xa32280
    static float __fastcall KeyValue(Object *self, void *, uint32_t index, uint32_t channel);        // 0xa31cd0
    static float __fastcall KeyInTangent(Object *self, void *, uint32_t index, uint32_t channel);    // 0xa31ed0
    static float __fastcall KeyOutTangent(Object *self, void *, uint32_t index, uint32_t channel);   // 0xa31f00
    static int32_t __fastcall FindKey(Object *self, void *, float time, uint32_t start, uint32_t channel); // 0xa31480
    static bool __fastcall FindKeyRange(Object *self, void *, float t1, float t2, uint32_t start, uint32_t channel,
                                        int32_t *first, int32_t *last);                               // 0xa31800
    static int32_t __fastcall KeyCount(Object *self, void *, uint32_t channel);                      // 0xa32540
    static uint8_t __fastcall HasSteps(Object *self, void *);                                        // 0xa31cc0
    static float *__fastcall EvaluateRange(Object *self, void *, float t1, float t2, float hold, uint32_t *start,
                                           uint32_t channel, float *v1, float *v2);                   // 0xa2f3a0
    static bool __fastcall Evaluate(Object *self, void *, float time, int32_t *index, uint32_t channel,
                                    float *out);                                                      // 0xa2e060
};

// The constructor's hook: our compiler's constructor (thiscall, no arguments, returns this, as 0xa2db10), by a C name
// the linker resolves (/alternatename in cSharedChannelCubicKeysConstProxy4.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelCubicKeysConstProxy4_Constructor;

// 0xa2dd20, slot 48's helper (type in cl, the component in edx, the index on the stack): the difference between the
// decoded key `index` and key `index - 1` of a component of the given key type. Ours is called only by our slot 48.
float Proxy4KeyDelta(uint32_t type, const image::Component &component, uint32_t index);

// 0xa11620, slot 45's decoder (type in cl, the component in edx, the rest on the stack, callee-popped): for the key
// types with keys, stores the decoded value, tangent in and tangent out (in that order) and returns the key's time.
// Other types store nothing and return the bits of `index`. Called by slot 45 and by the never-run 0xa178a0, so hooked.
float __fastcall Proxy4DecodeKey(uint8_t type, const image::Component *component, uint32_t index, float *value,
                                 float *tangentIn, float *tangentOut);

// 0xa2dc00 (lane 261116q; type in cl with anything in the rest of ecx, the key in edx, no stack arguments): the value of
// one key of the given type, returned through st0 (so a signalling NaN comes back quiet). Types without keys return
// the bits of the whole `typeWord`. Called by slots 54 and 56.
float __fastcall Proxy4DecodeValue(uint32_t typeWord, const uint8_t *key);

// Shared with the evaluators (cSharedChannelCubicKeysConstProxy4.cpp): key `index`'s time (0 for the types without
// keys) and, for the types with keys only, its value as float bits (float keys copied unchanged).
float Proxy4KeyTime(uint32_t type, const uint8_t *keys, uint32_t index);
uint32_t Proxy4KeyValueBits(uint32_t type, const uint8_t *keys, uint32_t index);

} // namespace nGZSceneDBAnim
