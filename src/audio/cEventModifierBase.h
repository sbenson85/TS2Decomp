#pragma once
// The audio event modifiers: each changes a sound event (audio/cTSAudioSoundEvents.h) before it is played, most by adding
// a suffix to the sound's name ("foot_walk" becomes "foot_walk_grass"). cTSAudioEventModManager owns one of each and runs
// those the event map names for the sound. The derived classes are in audio/cEventModifiers.h and
// audio/cEMObjectQualityEffect.h. docs/subsystems/audio.md, "Sound events and their modifiers". RVAs are 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): the vtables (0xdad608, +4 0xdad628) are stored by the constructors and
// destructors only, and only the manager's Init makes modifiers, so everything here is ours in effect through it.
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

class cITSAudioEvent;
class cITSObject;
class cITSObjectSelector;
class cITSPerson;
class cRZString;

// The names of the property sets, hashed (audioambience::NameHash's two words, by name at start-up).
TS2_OWNED_STATIC(uint32_t, 10cc6e0); // "shoetypes"
TS2_OWNED_STATIC(uint32_t, 10cc6e4);
TS2_OWNED_STATIC(uint32_t, 10cc6e8); // "stringRanges"
TS2_OWNED_STATIC(uint32_t, 10cc6ec);

// The modifiers the manager holds; a sound's flags have the bit 1 << id of each that is to run.
enum EventModifierId : uint32_t {
    kUnknownModifier = 0, // what the event map's unknown words stand for: nothing runs for it
    kDestSurfaceType = 1,
    kSourceSurfaceType = 2,
    kCleaningSkill = 3,
    kCookingSkill = 4,
    kSocialSkill = 5,
    kRepairSkill = 6,
    kGardeningSkill = 7,
    kMusicSkill = 8,
    kCreativeSkill = 9,
    kLiteracySkill = 0xa,
    kPhysicalSkill = 0xb,
    kLogicSkill = 0xc,
    kObjectQuality = 0xe,
    kObjectQualityEffect = 0xf,
    kDestFootstep = 0x10,
    kSourceFootstep = 0x11,
    kVox = 0x12,
    kStitcher = 0x13,
    kAlias = 0x14,
    kEventModifierCount = 0x20,
};
constexpr uint32_t ModifierBit(EventModifierId id) { return 1u << id; }

class cITSAudioEventModifier : public cIGZUnknown {
public:
    virtual bool Init() = 0;                                              // 3
    virtual bool Shutdown() = 0;                                          // 4
    // `flags`: the bits of the modifiers that are to run on this event; a modifier may change them.
    virtual bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) = 0; // 5: false when the event was left alone
    virtual ~cITSAudioEventModifier() noexcept = default;                 // 6
};

// 0x23b510 (__cdecl): copies a property set keyed by numbers in text into one keyed by the numbers. False for a null set.
__declspec(noinline) bool __cdecl ConvertShoeTypePropertySet(cIGZPropertySetString *source, cIGZPropertySetUint32 *converted);

class cEventModifierBase : public cITSAudioEventModifier, public cIGZMessageTarget2 {
public:
    cEventModifierBase();                    // 0x23f359
    ~cEventModifierBase() noexcept override; // 0x23f437; deleting 0x225ff1
    cEventModifierBase(const cEventModifierBase &) = delete;
    cEventModifierBase &operator=(const cEventModifierBase &) = delete;

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x241d4d
    uint32_t AddRef() override;                              // folded 0x145260
    uint32_t Release() override;                             // 0x241d7e

    // ---- cITSAudioEventModifier ----
    bool Init() override;                                              // 0x240684
    bool Shutdown() override;                                          // 0x241dae
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override; // folded 0x1477b0: true

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // folded 0x148260: true

    bool LoadProperties(); // 0x2406bc

    // ---- what the modifiers ask about the event's object ----

    // 0x23f7bc: what the object stands on: "snow", a floor's sound suffix, or the ground's. False for a null object.
    bool GetGroundSurface(cITSObject *object, cRZString *surface);
    // 0x23ffd2: "cment" on a road, else the sound suffix of the terrain paint under the object. False when it has none.
    bool GetTerrainSurface(cITSObject *object, cRZString *surface);
    // 0x23fc51: the sound suffix of the person's shoes. False in snow, and for shoes the shoe types do not list.
    bool GetShoeSuffix(cITSPerson *person, cRZString *suffix);
    // 0x23f937: the shoe type of what the person wears, the bottom before the body; 0 for none.
    uint32_t FindShoe(cITSPerson *person);

    // 0x23fd9c: entry `index` of the object's sound strings. With `tryTargets`, for a person without one, that of the
    // object it uses or the container of that object.
    bool GetSoundInfo(cITSObject *object, uint16_t index, cRZString *text, bool tryTargets);
    bool GetSelectorSoundInfo(cITSObjectSelector *selector, uint16_t index, cRZString *text); // 0x23fed6

    // The GUIDs of the objects a person's running tree node handles; 0 for none.
    uint32_t GetTargetGUID(cITSPerson *person, uint16_t objectId);   // 0x23faa5
    uint32_t GetContainerSelectorGUID(cITSPerson *person);           // 0x23f5e3: the object the person is linked to
    uint32_t GetUnidentified5B6SelectorGUID(cITSPerson *person);     // 0x23f862: cITSPerson slot 118's object

    // 0x23ff54: n pet, b baby, p toddler, c child, t teen or young adult, a adult, e elder; NUL for no person.
    char GetAgeLetter(cITSPerson *person);

    // +0x00 cITSAudioEventModifier, +0x04 cIGZMessageTarget2
    uint32_t mRefs = 0;                                        // 0x08
    cRZAutoRefCount<cIGZPropertySetUint32> mShoeTypes;         // 0x0c the sound suffix of each shoe type
    cRZAutoRefCount<cIGZPropertySetString> mSkillLevelRanges;  // 0x10 "level,suffix,level,..." by skill name
};
static_assert(offsetof(cEventModifierBase, mRefs) == 0x08);
static_assert(offsetof(cEventModifierBase, mShoeTypes) == 0x0c);
static_assert(offsetof(cEventModifierBase, mSkillLevelRanges) == 0x10);
static_assert(sizeof(cEventModifierBase) == 0x14, "cEventModifierBase size");
