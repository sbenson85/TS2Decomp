#pragma once
#include "sg/AnimKeyImage.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelCubicKeys.h"
#include "sg/cSharedChannelCubicKeysConstProxy2.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy3 (lane 261117c, row AN-1c of docs/subsystems/animation.md; real C++
// inheritance since lane 261122r): the key-channel element of v5 ANIM images (0x3c bytes of image memory,
// image::ElementV3, as v4's Proxy2; ReadImage constructs it in place with PlaceVTable, 0xa2b910). Vtable 0xe68200, 59
// slots.
//
// The descriptor and the keys' first dword are v4's (cSharedChannelCubicKeysConstProxy2.h, whose static helpers decode
// them). The words after it differ: 6- and 8-byte keys carry tangent SCALE words (6-byte: one at +4, used both ways;
// 8-byte: in at +4, out at +6), each 2^(bits 10-14) * 2^-21 * (bits 0-9) * 2^-10, negative with bit 15
// (proxy4math::TangentScale). A tangent is that scale times the span of the key times (in: t(i) - t(i-1); out:
// t(i+1) - t(i)), multiplied on the x87 (fmul, then a float store): one rounding of the exact product by the x87
// rounding control. 4-byte keys' tangents are the plain value differences to the neighbouring keys. Every tangent is 0
// at the edge (in: the first key; out: the last; both: a single key).
//
// The RTTI: single inheritance, every base at +0, as Proxy2 (no common class between them: each derives from
// cISharedChannelCubicKeys on its own). Slots 18, 46, 47, 50 and 52 are single bodies shared with Proxy2
// (cSharedChannelCubicKeysProxyShared.cpp): our overrides call Proxy2's hooked entries for them. Slots 0, 17, 20, 24-27,
// 55 and 57 are the proxy family's bodies; the rest are bodies folded with unrelated classes, written here as what they
// do.
//
// v5 images do not ship with the game (AnimKeyImage.h), so none of these ran in our in-game runs.
namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneDBAnim {

class cSharedChannelCubicKeysConstProxy3 : public cISharedChannelCubicKeys {
public:
    static constexpr uint32_t kVTable = 0xe68200; // the image's, 59 slots
    static constexpr uint32_t kTypeId = 0x5d35d713;

    // Only the vtable pointer: every field is image data ReadImage has read and fixed up already.
    cSharedChannelCubicKeysConstProxy3();                                               // 0xa2b910
    cSharedChannelCubicKeysConstProxy3 *PlaceVTable();                                  // ReadImage's call

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override;                           // 0: family 0xa2a080
    uint32_t AddRef() override;                                                        // 1: 1 (not counted)
    uint32_t Release() override;                                                       // 2: 1
    // cIGZPersistSerializableReferent
    void Read(ifaces::cIGZPersistReader *reader) override;                             // 3: nothing
    cPersistTypeInfo GetTypeInfo() override;                                           // 4: 0xa2da30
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
    ifaces::cIChannelType *GetTarget() override;                                                        // 15: +0x24
    uint32_t ChannelTypeId() override;                                                 // 16: +0x20
    uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) override;          // 17: family 0xa299c0
    uint32_t Apply(float time, int32_t *ids, void *other) override;                   // 18: 0xa2a1b0 (with Proxy2)
    const char *GetName() override;                                                    // 19: +0x28
    uint32_t CopySwappedNameTo(void *string) override;                                 // 20: family 0xa2a040
    uint32_t GetNameCrc() override;                                                    // 21: +0x14
    uint32_t GetSwappedNameCrc() override;                                             // 22: +0x18
    const char *GetText() override;                                                    // 23: +0x30
    int32_t FindTextIndex() override;                                                  // 24: family 0xa29e30
    cIIKChain *FindTextItem() override;                                                 // 25: family 0xa29d80
    float Duration() override;                                                         // 26: family 0xa29a00
    uint32_t ReplacesBase() override;                                                        // 27: family 0xa29f70; see cISharedChannel
    bool GetFlag() override;                                                           // 28: +0x12 bit 0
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
    float GetKey(uint32_t index, uint32_t channel, float *value, float *inTangent,
                 float *outTangent) override;                                          // 45: 0xa2caf0
    float KeyTime(uint32_t index, uint32_t channel) override;                          // 46: 0xa2b410 (with Proxy2)
    float KeyValue(uint32_t index, uint32_t channel) override;                         // 47: 0xa2acc0 (with Proxy2)
    float KeyInTangent(uint32_t index, uint32_t channel) override;                     // 48: 0xa2c450
    float KeyOutTangent(uint32_t index, uint32_t channel) override;                    // 49: 0xa2c790
    int32_t FindKey(float time, uint32_t hint, uint32_t channel) override;             // 50: 0xa2aae0 (with Proxy2)
    bool FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first,
                      int32_t *last) override;                                         // 51: false
    int32_t KeyCount(uint32_t channel) override;                                       // 52: 0xa2b810 (with Proxy2)
    uint8_t HasSteps() override;                                                      // 53: false
    float *EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel, float *v1,
                         float *v2) override;                                          // 54: nothing
    bool Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope) override; // 55: family
    bool Evaluate(float time, int32_t *index, uint32_t channel, float *out) override;  // 56: 0xa2b920
    // The class's own
    virtual void *Record();                                                            // 57: family 0xa29960
    virtual void Unidentified58(uint32_t a, uint32_t b);                                       // 58: nothing (the folded empty body; no caller found)


    // A 6- or 8-byte key in place (`this` is the key's first byte): its tangent scale words.
    struct Key {
        float ScaleIn() const;                                                         // 0xa2c3e0: the word at +4
        float ScaleOut() const;                                                        // 0xa2d9c0: the word at +6
    };

    // image::ElementV3 from +4 (the names are the element's; the static_asserts below tie them to it).
    nGZSceneGraph::cSGResource *mOwner; // +4: the cAnimResourceConst
    // UNKNOWN: +8, +0x13 and +0x1c: image bytes (v3-v5 only, which the game's packages do not contain) that no slot of
    // this class and no other checked code reads.
    uint16_t mUnidentified8;                 // +8
    uint16_t mRecordIndex;              // +0xa
    uint16_t mNameLength;               // +0xc
    uint16_t mName2Length;              // +0xe
    uint16_t mName3Length;              // +0x10
    uint8_t mConstantBits;                    // +0x12: bit 0 = slot 28 (GetFlag: IsConstant)
    uint8_t mUnidentified13;                 // +0x13
    uint32_t mNameCrc;                  // +0x14: slot 21
    uint32_t mSwappedNameCrc;           // +0x18: slot 22
    uint32_t mUnidentified1C;                // +0x1c
    uint32_t mTargetWord;               // +0x20: slot 16
    void *mTarget;                      // +0x24: the class object ReadImage looked up (slot 15)
    const char *mName;                  // +0x28: slot 19
    const char *mName2;                 // +0x2c
    const char *mName3;                 // +0x30: slot 23
    uint16_t mDuration;                 // +0x34
    uint8_t mFlags;                     // +0x36
    uint8_t mComponentCount;            // +0x37
    image::Component *mComponents;      // +0x38
};

static_assert(sizeof(cSharedChannelCubicKeysConstProxy3) == sizeof(image::ElementV3));
#define CUBIC_KEYS_V5_AT(ours, image_field)                                                                            \
    static_assert(offsetof(cSharedChannelCubicKeysConstProxy3, ours) == offsetof(image::ElementV3, image_field))
CUBIC_KEYS_V5_AT(mOwner, owner);
CUBIC_KEYS_V5_AT(mUnidentified8, unknown8);
CUBIC_KEYS_V5_AT(mRecordIndex, recordIndex);
CUBIC_KEYS_V5_AT(mNameLength, nameLength);
CUBIC_KEYS_V5_AT(mName2Length, name2Length);
CUBIC_KEYS_V5_AT(mName3Length, name3Length);
CUBIC_KEYS_V5_AT(mConstantBits, proxyState);
CUBIC_KEYS_V5_AT(mTarget, id);
CUBIC_KEYS_V5_AT(mName, name);
CUBIC_KEYS_V5_AT(mName2, name2);
CUBIC_KEYS_V5_AT(mName3, name3);
CUBIC_KEYS_V5_AT(mDuration, duration);
CUBIC_KEYS_V5_AT(mFlags, flags);
CUBIC_KEYS_V5_AT(mComponentCount, componentCount);
CUBIC_KEYS_V5_AT(mComponents, components);
#undef CUBIC_KEYS_V5_AT
static_assert(offsetof(cSharedChannelCubicKeysConstProxy3, mNameCrc) == 0x14 &&
              offsetof(cSharedChannelCubicKeysConstProxy3, mSwappedNameCrc) == 0x18 &&
              offsetof(cSharedChannelCubicKeysConstProxy3, mTargetWord) == 0x20);

// The hooked bodies' entries (the image's vtable calls them with `this` = the element): our overrides, called
// non-virtually. Slots 18, 46, 47, 50 and 52 are hooked through Proxy2's entries (one body each in the image).
struct cSharedChannelCubicKeysConstProxy3Adapters {
    using Object = cSharedChannelCubicKeysConstProxy3;
    static SharedChannelTypeName *__fastcall GetTypeName(Object *self, void *, SharedChannelTypeName *out); // 0xa2da30
    static float __fastcall GetKey(Object *self, void *, uint32_t index, uint32_t channel, float *value,
                                   float *inTangent, float *outTangent);                              // 0xa2caf0
    static float __fastcall KeyInTangent(Object *self, void *, uint32_t index, uint32_t channel);    // 0xa2c450
    static float __fastcall KeyOutTangent(Object *self, void *, uint32_t index, uint32_t channel);   // 0xa2c790
    static bool __fastcall Evaluate(Object *self, void *, float time, int32_t *index, uint32_t channel,
                                    float *out);                                                     // 0xa2b920
};

// The constructor's hook: our compiler's constructor (thiscall, no arguments, returns this, as 0xa2b910), by a C name
// the linker resolves (/alternatename in cSharedChannelCubicKeysConstProxy3.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelCubicKeysConstProxy3_Constructor;

} // namespace nGZSceneDBAnim
