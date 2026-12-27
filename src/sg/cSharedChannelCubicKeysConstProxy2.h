#pragma once
#include "sg/AnimKeyImage.h"
#include "sg/cSharedChannel.h"
#include "sg/cSharedChannelCubicKeys.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneGraph {
class cSGResource;
}

// nGZSceneDBAnim::cSharedChannelCubicKeysConstProxy2 (lane 261116r, row AN-1b of docs/subsystems/animation.md; real C++
// inheritance since lane 261122r): the key-channel element of v4 ANIM images (0x3c bytes of image memory, image::ElementV3; ReadImage constructs it in place
// with PlaceVTable, 0xa2a1a0). Vtable 0xe680e4, 59 slots.
//
// Each component's keys are packed 32-bit words, read through the component descriptor:
//   bits 0-15  the key count;
//   bits 16-17 the size index: 4, 6 or 8 bytes a key (3: no stride, every key is the first);
//   bits 18-20 the scale index: 2^-7, 2^-11, 2^-8, 2^-13, 2^-4 (5-7: no scale; the slots then return stray bits).
// The key type the slots switch on is scale << 2 | size (0..0x12 are decoded). A key's first dword holds the time in
// bits 0-14 and the value, signed, in bits 15-31 (times the scale). 6-byte keys carry one tangent (a signed short at +4,
// times 2^-5) used both ways; 8-byte keys carry the tangent in at +4 and out at +6. 4-byte keys have no tangents: slots
// 48, 49 and 56 derive them as the value difference to the neighbouring key times 0.03.
//
// The RTTI: single inheritance, every base at +0, as cSharedChannelCubicKeysConstProxy (the interface's 57 slots and the
// class's own 57 and 58; no destructor slot). Slots 18, 46, 47, 50 and 52 are folded with
// cSharedChannelCubicKeysConstProxy3 (vtable 0xe68200): written in cSharedChannelCubicKeysProxyShared.cpp, hooked
// (docs/verification.md row 29) and tested through both classes' tables. Slots 0, 17, 20, 24-27, 55 and 57 are the proxy
// family's bodies (cSharedChannelCubicKeysProxyFamily, hooked at their RVAs); our overrides call them on this element.
// The rest are bodies folded with unrelated classes (shared_vf_*, the nop bodies), written here as what they do.
//
// v4 images do not ship with the game (AnimKeyImage.h), so none of these ran in our in-game runs.
namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneDBAnim {

class cSharedChannelCubicKeysConstProxy2 : public cISharedChannelCubicKeys {
public:
    static constexpr uint32_t kVTable = 0xe680e4; // the image's, 59 slots
    static constexpr uint32_t kTypeId = 0x5d35d712;

    // Only the vtable pointer: every field is image data ReadImage has read and fixed up already.
    cSharedChannelCubicKeysConstProxy2();                                               // 0xa2a1a0
    cSharedChannelCubicKeysConstProxy2 *PlaceVTable();                                  // ReadImage's call

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override;                           // 0: family 0xa2a080
    uint32_t AddRef() override;                                                        // 1: 1 (not counted)
    uint32_t Release() override;                                                       // 2: 1
    // cIGZPersistSerializableReferent
    void Read(ifaces::cIGZPersistReader *reader) override;                             // 3: nothing
    cPersistTypeInfo GetTypeInfo() override;                                           // 4: 0xa2b830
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
    uint32_t Apply(float time, int32_t *ids, void *other) override;                   // 18: 0xa2a1b0 (with Proxy3)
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
                 float *outTangent) override;                                          // 45: 0xa2b4e0
    float KeyTime(uint32_t index, uint32_t channel) override;                          // 46: 0xa2b410 (with Proxy3)
    float KeyValue(uint32_t index, uint32_t channel) override;                         // 47: 0xa2acc0 (with Proxy3)
    float KeyInTangent(uint32_t index, uint32_t channel) override;                     // 48: 0xa2aec0
    float KeyOutTangent(uint32_t index, uint32_t channel) override;                    // 49: 0xa2b160
    int32_t FindKey(float time, uint32_t hint, uint32_t channel) override;             // 50: 0xa2aae0 (with Proxy3)
    bool FindKeyRange(float t1, float t2, uint32_t start, uint32_t channel, int32_t *first,
                      int32_t *last) override;                                         // 51: false
    int32_t KeyCount(uint32_t channel) override;                                       // 52: 0xa2b810 (with Proxy3)
    uint8_t HasSteps() override;                                                      // 53: false
    float *EvaluateRange(float t1, float t2, float hold, uint32_t *start, uint32_t channel, float *v1,
                         float *v2) override;                                          // 54: nothing
    bool Hermite(float time, int32_t *index, uint32_t channel, float *value, float *slope) override; // 55: family
    bool Evaluate(float time, int32_t *index, uint32_t channel, float *out) override;  // 56: 0xa2a260
    // The class's own
    virtual void *Record();                                                            // 57: family 0xa29960
    virtual void Unidentified58(uint32_t a, uint32_t b);                                       // 58: nothing (the folded empty body; no caller found)

    // The descriptor fields and key decoding the slots share.
    static uint32_t SizeIndex(uint32_t desc) { return (desc >> 16) & 3; }
    static uint32_t ScaleIndex(uint32_t desc) { return (desc >> 18) & 7; }
    static uint32_t KeyType(uint32_t desc) { return ScaleIndex(desc) << 2 | SizeIndex(desc); }
    static uint32_t Stride(uint32_t sizeIndex) { return sizeIndex == 0 ? 4 : sizeIndex == 1 ? 6 : sizeIndex == 2 ? 8 : 0; }
    // The scale of a scale index; false for 5-7.
    static bool Scale(uint32_t scaleIndex, float &scale)
    {
        switch (scaleIndex) {
        case 0: scale = 0.0078125f; return true;        // 0xe2e994, 2^-7
        case 1: scale = 0.00048828125f; return true;    // 0xe667b4, 2^-11
        case 2: scale = 0.00390625f; return true;       // 0xdc81e0, 2^-8
        case 3: scale = 0.0001220703125f; return true;  // 0xe667b0, 2^-13
        case 4: scale = 0.0625f; return true;           // 0xda7698, 2^-4
        default: return false;
        }
    }
    static uint32_t ReadU32(const uint8_t *keys, uint32_t offset)
    {
        uint32_t v;
        std::memcpy(&v, keys + offset, sizeof(v));
        return v;
    }
    static int16_t ReadS16(const uint8_t *keys, uint32_t offset)
    {
        int16_t v;
        std::memcpy(&v, keys + offset, sizeof(v));
        return v;
    }
    static float Time(uint32_t word) { return static_cast<float>(static_cast<int32_t>(word & 0x7fff)); }
    static float Value(uint32_t word, float scale) { return static_cast<float>(static_cast<int32_t>(word) >> 15) * scale; }
    static float Tangent(int16_t word) { return static_cast<float>(word) * 0.03125f; } // 0xdb13d4, 2^-5
    static float Bits(uint32_t bits)
    {
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        return f;
    }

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

private:
    const uint8_t *Keys(uint32_t component) const { return static_cast<const uint8_t *>(mComponents[component].keys); }
};

static_assert(sizeof(cSharedChannelCubicKeysConstProxy2) == sizeof(image::ElementV3));
#define CUBIC_KEYS_V4_AT(ours, image_field)                                                                            \
    static_assert(offsetof(cSharedChannelCubicKeysConstProxy2, ours) == offsetof(image::ElementV3, image_field))
CUBIC_KEYS_V4_AT(mOwner, owner);
CUBIC_KEYS_V4_AT(mUnidentified8, unknown8);
CUBIC_KEYS_V4_AT(mRecordIndex, recordIndex);
CUBIC_KEYS_V4_AT(mNameLength, nameLength);
CUBIC_KEYS_V4_AT(mName2Length, name2Length);
CUBIC_KEYS_V4_AT(mName3Length, name3Length);
CUBIC_KEYS_V4_AT(mConstantBits, proxyState);
CUBIC_KEYS_V4_AT(mTarget, id);
CUBIC_KEYS_V4_AT(mName, name);
CUBIC_KEYS_V4_AT(mName2, name2);
CUBIC_KEYS_V4_AT(mName3, name3);
CUBIC_KEYS_V4_AT(mDuration, duration);
CUBIC_KEYS_V4_AT(mFlags, flags);
CUBIC_KEYS_V4_AT(mComponentCount, componentCount);
CUBIC_KEYS_V4_AT(mComponents, components);
#undef CUBIC_KEYS_V4_AT
static_assert(offsetof(cSharedChannelCubicKeysConstProxy2, mNameCrc) == 0x14 &&
              offsetof(cSharedChannelCubicKeysConstProxy2, mSwappedNameCrc) == 0x18 &&
              offsetof(cSharedChannelCubicKeysConstProxy2, mTargetWord) == 0x20);

// The hooked bodies' entries (the image's vtables call them with `this` = the element): our overrides, called
// non-virtually. KeyTime, KeyValue, FindKey, KeyCount and Apply are also the entries of Proxy3's slots 46, 47, 50, 52 and
// 18 (one body each in the image), so they take any element of the two classes.
struct cSharedChannelCubicKeysConstProxy2Adapters {
    using Object = cSharedChannelCubicKeysConstProxy2;
    static SharedChannelTypeName *__fastcall GetTypeName(Object *self, void *, SharedChannelTypeName *out); // 0xa2b830
    static float __fastcall GetKey(Object *self, void *, uint32_t index, uint32_t channel, float *value,
                                   float *inTangent, float *outTangent);                              // 0xa2b4e0
    static float __fastcall KeyInTangent(Object *self, void *, uint32_t index, uint32_t channel);    // 0xa2aec0
    static float __fastcall KeyOutTangent(Object *self, void *, uint32_t index, uint32_t channel);   // 0xa2b160
    static bool __fastcall Evaluate(Object *self, void *, float time, int32_t *index, uint32_t channel,
                                    float *out);                                                     // 0xa2a260
    // Folded with Proxy3.
    static float __fastcall KeyTime(Object *self, void *, uint32_t index, uint32_t channel);         // 0xa2b410
    static float __fastcall KeyValue(Object *self, void *, uint32_t index, uint32_t channel);        // 0xa2acc0
    static int32_t __fastcall FindKey(Object *self, void *, float time, uint32_t hint, uint32_t channel); // 0xa2aae0
    static int32_t __fastcall KeyCount(Object *self, void *, uint32_t channel);                      // 0xa2b810
    static bool __fastcall Apply(Object *self, void *, float time, int32_t *ids, void *other);      // 0xa2a1b0
};

// The constructor's hook: our compiler's constructor (thiscall, no arguments, returns this, as 0xa2a1a0), by a C name
// the linker resolves (/alternatename in cSharedChannelCubicKeysConstProxy2.cpp). A code address.
extern "C" const uint8_t AN_cSharedChannelCubicKeysConstProxy2_Constructor;

} // namespace nGZSceneDBAnim
