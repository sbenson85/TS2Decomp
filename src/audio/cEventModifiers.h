#pragma once
// The audio event modifiers cTSAudioEventModManager holds (cEMObjectQualityEffect is in a header of its own). Each adds a
// suffix to the sound's name unless noted; without one to add it leaves the event alone and answers false. The base has
// the slots they do not override and what they ask about the event's object.
#include "audio/cEventModifierBase.h"
#include "audio/cTSAudioAmbienceProperties.h" // NameHash
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

TS2_OWNED_STATIC(audioambience::NameHash, 10cc6d8); // "aliases"

// 0x23b5ca (__cdecl): copies a property set keyed by names into one keyed by their CRC32. False for a null set.
__declspec(noinline) bool __cdecl ConvertAliasPropertySet(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted);

// Plays another sound instead: the name is replaced by the one the "aliases" property set gives. Vtables 0xdad6a4,
// +4 0xdad6c4.
class cEMAliasModifier : public cEventModifierBase {
public:
    cEMAliasModifier();                    // 0x23f24f
    ~cEMAliasModifier() noexcept override; // 0x23f3ac; deleting 0x23f494

    bool Init() override;                                              // 0x24027b
    bool Shutdown() override;                                          // 0x241d99
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x240924

    cRZAutoRefCount<cIGZPropertySetUint32> mAliases; // 0x14 the other sound, by music::WordOf the name
};
static_assert(offsetof(cEMAliasModifier, mAliases) == 0x14 && sizeof(cEMAliasModifier) == 0x18);

// What the walking Sim steps on. Vtables 0xdaa514, +4 0xdaa534.
class cEMDestFootstep : public cEventModifierBase {
public:
    cEMDestFootstep(); // 0x225dfa
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x240a03
};

// What the shoes of the walking Sim are of. Vtables 0xdaa4e0, +4 0xdaa500.
class cEMSourceFootstep : public cEventModifierBase {
public:
    cEMSourceFootstep(); // 0x225e57
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x241434
};

// What an object is put on: the surface of the container a Sim reaches into, or the ground. Vtables 0xdaa444, +4 0xdaa464.
class cEMDestSurfaceType : public cEventModifierBase {
public:
    cEMDestSurfaceType(); // 0x225e19
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x240b62
};

// What the object put there is of. Vtables 0xdaa478, +4 0xdaa498.
class cEMSourceSurfaceType : public cEventModifierBase {
public:
    cEMSourceSurfaceType(); // 0x225e76
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x241595
};

// How good the object is ("cheap" and the like, in its sound strings). Vtables 0xdaa4ac, +4 0xdaa4cc.
class cEMObjectQuality : public cEventModifierBase {
public:
    cEMObjectQuality(); // 0x225e38
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x240f27
};

// Thresholds and what stands between them: labels[i] is for values from thresholds[i] up to thresholds[i + 1].
struct SkillLevelRanges {
    __declspec(noinline) bool AcceptsNext(uint32_t threshold) const;         // 0x24068f
    __declspec(noinline) void Add(uint32_t threshold, const char *label);    // 0x23f4f1
    // 0x23f8b3: false outside the ranges, unless `clamp` (then the nearest label), or when the last range is open.
    __declspec(noinline) bool Find(uint32_t value, cRZString *label, bool clamp) const;

    std::vector<uint32_t> mThresholds; // 0x00
    std::vector<cRZString> mLabels;    // 0x0c one less than the thresholds
};
static_assert(sizeof(SkillLevelRanges) == 0x18, "SkillLevelRanges size");

// How good the Sim is at a skill. Vtables 0xdad670, +4 0xdad690.
class cEMSkillLevel : public cEventModifierBase {
public:
    // 0x23f2cf (ret 8): the Person Data word with the level, and the skill's name in the "stringRanges" property set.
    cEMSkillLevel(int32_t personDataIndex, const cRZString &skill);
    ~cEMSkillLevel() noexcept override; // 0x23f40b; deleting 0x23f4d2

    bool Init() override;                                              // 0x2404d7
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x24121f

    SkillLevelRanges mRanges; // 0x14
    int32_t mPersonDataIndex; // 0x2c
    cRZString mSkill;         // 0x30
};
static_assert(offsetof(cEMSkillLevel, mRanges) == 0x14 && offsetof(cEMSkillLevel, mPersonDataIndex) == 0x2c &&
              offsetof(cEMSkillLevel, mSkill) == 0x30 && sizeof(cEMSkillLevel) == 0x50);

// Sounds that are stitched together are started by another event; the name is left alone. Vtables 0xdaa57c, +4 0xdaa59c.
class cEMStitcherModifier : public cEventModifierBase {
public:
    static constexpr uint32_t kStitcherStart = 0x6e88fca4;
    cEMStitcherModifier(); // 0x225e95
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x2418c1
};

// Whose voice it is: the age, the gender and which of the voices for them. Vtables 0xdaa548, +4 0xdaa568.
class cEMVoxModifier : public cEventModifierBase {
public:
    cEMVoxModifier(); // 0x225eb4
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // 0x2418e6
};
