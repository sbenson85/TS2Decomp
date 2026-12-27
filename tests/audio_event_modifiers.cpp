// Differential tests for the audio event modifiers (src/audio/cEventModifierBase.h, src/audio/cEventModifiers.h,
// src/audio/cEMObjectQualityEffect.h): the base, its eleven classes and the ranges of the skill levels.
//
// Each side's object is built by its own constructor and called through its own vtables, in the scene tests/audio_event_world.h
// draws from the seed; events and property sets are real ones, ours on both sides. Compared: the answers, the objects'
// members, the events, every call that does something, the report lines, the references left on every fake, and the blocks
// left behind.
//
// Covered RVAs: constructors 0x23f359, 0x23f24f, 0x23f285, 0x23f2cf, 0x225dfa, 0x225e19, 0x225e38, 0x225e57, 0x225e76,
// 0x225e95, 0x225eb4; destructors 0x23f437 / 0x225ff1, 0x23f3ac / 0x23f494, 0x23f3f0 / 0x23f4b3, 0x23f40b / 0x23f4d2;
// QueryInterface 0x241d4d (+4 0x226870), Release 0x241d7e (+4 0x226915), DoMessage 0x23f55a, Init 0x240684, 0x24027b, 0x2404d7, 0x240418, Shutdown 0x241dae, 0x241d99;
// ModifyEvent 0x240924, 0x240a03, 0x240b62, 0x240f27, 0x2410fe, 0x24121f, 0x241434, 0x241595, 0x2418c1, 0x2418e6; the
// helpers 0x23b5ca, 0x23f5e3, 0x23f7bc, 0x23f862, 0x23f937, 0x23faa5, 0x23fc51, 0x23fd9c, 0x23fed6, 0x23ff54, 0x23ffd2;
// the ranges 0x24068f, 0x23f4f1, 0x23f8b3.
//
// Narrowings:
// - 0x23f7bc and 0x23fc51 use the world without a check (0x23f7fe, 0x23fcb9 read the vtable of what 0x212e61 gives): a world is there.
// - 0x23ffd2 compares a floor without a name when the empty pattern has one (0x240123 after the test at 0x240085): the pattern
//   table names both, so the scene never has only one.
// - 0x2404d7 asks the "stringRanges" property set without a check (0x24056a): Init of a skill runs with the set there, or
//   with loading it refused.
// - 0x23f8b3 clamps to a label without a check (0x23f8e7, 0x23f917): a threshold alone, which no settings have, is not
//   clamped to, and no skill's text is only one.
// - 0x2410fe asks curves that are empty before Init (0xc0a71c reads their first point): the manager drops a modifier whose
//   Init failed, so the object quality effect is run after an Init that worked.
// - 0x2418e6 asks an object twice whether it is a person and logs a second answer that differs (0x241ccc): an object does not
//   change its answer, so nothing reaches that line and ours has none.
// testselect: src/audio/cTSAudioAmbienceProperties
#include "audio_event_world.h"

#include "audio/cEMObjectQualityEffect.h"
#include "audio/cEventModifiers.h"
#include "free_recorder.h"

#include <iterator>
#include <memory>
#include <new>

namespace {

using namespace eventworld;

// ---- the classes ----

constexpr int32_t kSkillIndex = 0x0a;
const char *const kSkillName = "Cooking";

template <class T> void *MakeOurs(void *block) { return ::new (block) T; }
void *MakeSkill(void *block) { return ::new (block) cEMSkillLevel(kSkillIndex, cRZString(kSkillName)); }

struct Class {
    const char *name;
    uint32_t constructor, table, targetTable;
    size_t size;
    void *(*make)(void *);
};
enum ClassId : unsigned {
    kBase, kAliasClass, kQualityEffectClass, kSkillClass, kDestFootstepClass, kDestSurfaceClass, kQualityClass,
    kSourceFootstepClass, kSourceSurfaceClass, kStitcherClass, kVoxClass, kClasses,
};
const Class kClassOf[kClasses] = {
    {"cEventModifierBase", 0x23f359, 0xdad608, 0xdad628, sizeof(cEventModifierBase), &MakeOurs<cEventModifierBase>},
    {"cEMAliasModifier", 0x23f24f, 0xdad6a4, 0xdad6c4, sizeof(cEMAliasModifier), &MakeOurs<cEMAliasModifier>},
    {"cEMObjectQualityEffect", 0x23f285, 0xdad63c, 0xdad65c, sizeof(cEMObjectQualityEffect), &MakeOurs<cEMObjectQualityEffect>},
    {"cEMSkillLevel", 0x23f2cf, 0xdad670, 0xdad690, sizeof(cEMSkillLevel), &MakeSkill},
    {"cEMDestFootstep", 0x225dfa, 0xdaa514, 0xdaa534, sizeof(cEMDestFootstep), &MakeOurs<cEMDestFootstep>},
    {"cEMDestSurfaceType", 0x225e19, 0xdaa444, 0xdaa464, sizeof(cEMDestSurfaceType), &MakeOurs<cEMDestSurfaceType>},
    {"cEMObjectQuality", 0x225e38, 0xdaa4ac, 0xdaa4cc, sizeof(cEMObjectQuality), &MakeOurs<cEMObjectQuality>},
    {"cEMSourceFootstep", 0x225e57, 0xdaa4e0, 0xdaa500, sizeof(cEMSourceFootstep), &MakeOurs<cEMSourceFootstep>},
    {"cEMSourceSurfaceType", 0x225e76, 0xdaa478, 0xdaa498, sizeof(cEMSourceSurfaceType), &MakeOurs<cEMSourceSurfaceType>},
    {"cEMStitcherModifier", 0x225e95, 0xdaa57c, 0xdaa59c, sizeof(cEMStitcherModifier), &MakeOurs<cEMStitcherModifier>},
    {"cEMVoxModifier", 0x225eb4, 0xdaa548, 0xdaa568, sizeof(cEMVoxModifier), &MakeOurs<cEMVoxModifier>},
};

// Our table of a class at `Offset`.
template <class T, uint32_t Offset> const void *OurTable()
{
    static const void *const table = [] {
        const T object;
        return static_cast<const void *>(shape::VTableAt(const_cast<T *>(&object), Offset));
    }();
    return table;
}
template <uint32_t Offset> const void *OurSkillTable()
{
    static const void *const table = [] {
        cEMSkillLevel object(0, cRZString(""));
        return static_cast<const void *>(shape::VTableAt(&object, Offset));
    }();
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cEventModifierBase", 0xdad608, &OurTable<cEventModifierBase, 0>},
    {"cEventModifierBase+4", 0xdad628, &OurTable<cEventModifierBase, 4>},
    {"cEMAliasModifier", 0xdad6a4, &OurTable<cEMAliasModifier, 0>},
    {"cEMAliasModifier+4", 0xdad6c4, &OurTable<cEMAliasModifier, 4>},
    {"cEMObjectQualityEffect", 0xdad63c, &OurTable<cEMObjectQualityEffect, 0>},
    {"cEMObjectQualityEffect+4", 0xdad65c, &OurTable<cEMObjectQualityEffect, 4>},
    {"cEMSkillLevel", 0xdad670, &OurSkillTable<0>},
    {"cEMSkillLevel+4", 0xdad690, &OurSkillTable<4>},
    {"cEMDestFootstep", 0xdaa514, &OurTable<cEMDestFootstep, 0>},
    {"cEMDestFootstep+4", 0xdaa534, &OurTable<cEMDestFootstep, 4>},
    {"cEMDestSurfaceType", 0xdaa444, &OurTable<cEMDestSurfaceType, 0>},
    {"cEMDestSurfaceType+4", 0xdaa464, &OurTable<cEMDestSurfaceType, 4>},
    {"cEMObjectQuality", 0xdaa4ac, &OurTable<cEMObjectQuality, 0>},
    {"cEMObjectQuality+4", 0xdaa4cc, &OurTable<cEMObjectQuality, 4>},
    {"cEMSourceFootstep", 0xdaa4e0, &OurTable<cEMSourceFootstep, 0>},
    {"cEMSourceFootstep+4", 0xdaa500, &OurTable<cEMSourceFootstep, 4>},
    {"cEMSourceSurfaceType", 0xdaa478, &OurTable<cEMSourceSurfaceType, 0>},
    {"cEMSourceSurfaceType+4", 0xdaa498, &OurTable<cEMSourceSurfaceType, 4>},
    {"cEMStitcherModifier", 0xdaa57c, &OurTable<cEMStitcherModifier, 0>},
    {"cEMStitcherModifier+4", 0xdaa59c, &OurTable<cEMStitcherModifier, 4>},
    {"cEMVoxModifier", 0xdaa548, &OurTable<cEMVoxModifier, 0>},
    {"cEMVoxModifier+4", 0xdaa568, &OurTable<cEMVoxModifier, 4>},
};
REGISTER_VT_PAIRS(kPairs);

enum ModifierSlot : unsigned { kInit = 3, kShutdown = 4, kModifyEvent = 5, kDestroy = 6 };

cEventModifierBase *Make(difftest::Context &ctx, const Class &made, bool ours)
{
    void *const block = ::operator new(made.size);
    std::memset(block, 0xcd, made.size);
    if (ours) return static_cast<cEventModifierBase *>(made.make(block));
    if (made.constructor == 0x23f2cf) {
        const cRZString skill(kSkillName);
        ctx.Original<void *(__thiscall *)(void *, int32_t, const cRZString *)>(made.constructor)(block, kSkillIndex, &skill);
    } else {
        ctx.Original<void *(__thiscall *)(void *)>(made.constructor)(block);
    }
    return static_cast<cEventModifierBase *>(block);
}

const char *NameOf(const void *set)
{
    for (const auto &[name, answer] : gSets)
        if (set && set == answer.set) return name.c_str();
    return set ? "ANOTHER" : "none";
}

void SayModifier(const cEventModifierBase *modifier, unsigned id)
{
    Say("refs %u shoes %s ranges %s", modifier->mRefs, DumpSet(modifier->mShoeTypes.Get()).c_str(),
        NameOf(modifier->mSkillLevelRanges.Get()));
    if (id == kAliasClass) Say("aliases %s", DumpSet(static_cast<const cEMAliasModifier *>(modifier)->mAliases.Get()).c_str());
    if (id != kSkillClass) return;
    const auto *const skill = static_cast<const cEMSkillLevel *>(modifier);
    Say("skill %x '%s'", skill->mPersonDataIndex, skill->mSkill.mString.c_str());
    for (uint32_t threshold : skill->mRanges.mThresholds) Say(" from %u", threshold);
    for (const cRZString &label : skill->mRanges.mLabels) Say(" label '%s'", label.mString.c_str());
}

// ---- the property sets ----

struct Sets {
    Sets() = default;
    Sets(const Sets &) = delete;
    Sets &operator=(const Sets &) = delete;
    std::unique_ptr<ResourceSet> shoes, ranges, aliases;
    ~Sets() { gSets.clear(); }
};

const char *const kSounds[] = {"foot_walk", "Door_Open", "vox_hello", "", "a sound with quite a long name"};

void DrawSets(Sets &sets, std::mt19937 &rng, bool failures)
{
    static const char *const kRanges[] = {
        "0,low,300,mid,700,high,1000", "0,novice,1000", "100,a,50,b,200,c,900", "0,low,300,mid", "", "0x10,a label of some length,900,b,1100",
        "300,x,300,y,400", "0,low,300,mid,300", "10,a,20,b,5",
    };
    gSets.clear();
    const auto add = [&](const char *name, std::unique_ptr<ResourceSet> &set) {
        set = std::make_unique<ResourceSet>();
        set->isResource = rng() % 4 != 0;
        gSets[name] = {!failures || rng() % 8 != 0, set.get()};
    };
    add("shoetypes", sets.shoes);
    for (const char *shoe : {"1", "2", "0x3", "9"})
        if (rng() % 6) sets.shoes->Set(shoe, (std::string("shoe") + shoe).c_str());
    if (failures && rng() % 8 == 0) gSets["shoetypes"].set = nullptr;
    add("stringRanges", sets.ranges);
    if (rng() % 12) sets.ranges->Set(kSkillName, kRanges[rng() % std::size(kRanges)]);
    if (rng() % 12 == 0) sets.ranges->Set(kSkillName, 3.0f); // no string: there, but not given out as one
    add("aliases", sets.aliases);
    for (const char *sound : {"foot_walk", "DOOR_OPEN", "vox_hello"})
        if (rng() % 3) sets.aliases->Set(sound, (std::string("other_") + sound).c_str());
    if (failures && rng() % 6 == 0) gSets["aliases"].set = nullptr;
}

cTSAudioEvent *DrawEvent(std::mt19937 &rng)
{
    static const uint32_t kEventIds[] = {soundevent::kStart, soundevent::kStart, soundevent::kStop, 0x1234};
    auto *const event = new cTSAudioEvent(kEventIds[rng() % std::size(kEventIds)]);
    event->AddRef();
    if (rng() % 16) event->SetUint32(soundevent::kObjectId, kObjectId);
    const cRZString name(kSounds[rng() % std::size(kSounds)]);
    if (rng() % 10) event->SetText(soundevent::kName, &name);
    return event;
}

uint32_t gModified[kClasses]; // events ours changed

} // namespace

DIFF_TEST(EventModifiers_Lifetime, 0x23f359)
{
    World world;
    std::mt19937 draw(1);
    Sets sets;
    DrawSets(sets, draw, false);
    uint32_t destroyed = 0;
    for (const uint32_t seed : fuzz::Seeds(110)) {
        const unsigned id = seed % kClasses;
        const Class &made = kClassOf[id];
        Scene scene{};
        Compare(ctx, world, made.name, seed, scene, [&](bool ours, std::mt19937 &rng) {
            difftest::AllocationCounter blocks;
            cEventModifierBase *const modifier = Make(ctx, made, ours);
            gSubject = modifier;
            SayTable(made.name, modifier, 0, ours, made.table);
            SayTable(made.name, modifier, 4, ours, made.targetTable);
            SayModifier(modifier, id);
            if (id == kAliasClass && rng() % 2)
                static_cast<cEMAliasModifier *>(modifier)->mAliases.Assign(new cGZPropertySetUint32);
            if (rng() % 2) modifier->mShoeTypes.Assign(new cGZPropertySetUint32);
            if (rng() % 2) modifier->mSkillLevelRanges.Assign(sets.ranges.get());
            for (uint32_t step = 0, steps = rng() % 12; step < steps; ++step) {
                void *const face = At(modifier, rng() % 2 * 4);
                static const uint32_t kIids[] = {1, 0x452294aa, 0, 2, 0xec0d3755};
                const uint32_t iid = kIids[rng() % std::size(kIids)];
                void *out = nullptr;
                switch (rng() % 5) {
                case 0:
                case 1:
                    Say("query %08x: %u", iid, Ask(face, 0, iid, &out));
                    if (out) Say(" at +%x", FaceOffset(out));
                    break;
                case 2: Say("add %u", Slot<uint32_t>(face, 1)); break;
                case 3: Say("message %u", Ask(At(modifier, 4), 3, nullptr)); break;
                default:
                    if (id == kBase) Say("modify %u", Ask(modifier, kModifyEvent, nullptr, nullptr));
                }
            }
            if (rng() % 4 == 0) {
                Say("shut down %u", Ask(modifier, kShutdown));
                SayModifier(modifier, id);
            }
            if (rng() % 4 == 0) {
                Slot<void *>(modifier, kDestroy, 0u);
                ::operator delete(modifier);
            } else {
                Slot<uint32_t>(modifier, 1);
                for (uint32_t left = 1; left;) Say("release %u", left = Slot<uint32_t>(At(modifier, rng() % 2 * 4), 2));
            }
            destroyed += ours;
            blocks.Stop();
            Say("%lld blocks left", blocks.Blocks());
        });
    }
    fuzz::RequireOccurred(ctx, "a modifier destroyed", destroyed, 100);
}

DIFF_TEST(EventModifiers_ModifyEvent, 0x240a03)
{
    World world;
    uint32_t initialised = 0;
    std::fill(std::begin(gModified), std::end(gModified), 0);
    for (const uint32_t seed : fuzz::Seeds(12000)) {
        const unsigned id = seed % kClasses;
        const Class &made = kClassOf[id];
        std::mt19937 draw(seed);
        Scene scene = DrawScene(draw);
        scene.hasWorld = true;
        Sets sets;
        DrawSets(sets, draw, true);
        const bool same = Compare(ctx, world, made.name, seed, scene, [&](bool ours, std::mt19937 &rng) {
            *GameAddress<uint32_t>(cEMObjectQualityEffect::kQualityToggle) = seed / kClasses % 3;
            cEventModifierBase *const modifier = Make(ctx, made, ours);
            gSubject = modifier;
            bool ready = id != kQualityEffectClass;
            if (rng() % 8) {
                const bool ok = Ask(modifier, kInit);
                ready |= ok;
                Say("init %u", ok);
                initialised += ok;
                if (rng() % 16 == 0) Say("again %u", Ask(modifier, kInit));
                SayModifier(modifier, id);
            }
            for (int i = 0; i < 2 && ready; ++i) {
                cTSAudioEvent *const event = DrawEvent(rng);
                const std::string before = DumpEvent(event);
                uint32_t flags = rng();
                const uint32_t given = flags;
                Say("modify %u", Ask(modifier, kModifyEvent, static_cast<cITSAudioEvent *>(event), &flags));
                Say("flags %08x of %08x", flags, given);
                const std::string after = DumpEvent(event);
                Say("%s", after.c_str());
                gModified[id] += ours && after != before;
                event->Release();
            }
            Say("release %u", (Slot<uint32_t>(modifier, 1), Slot<uint32_t>(modifier, 2)));
        });
        if (!same) break;
    }
    fuzz::RequireOccurred(ctx, "a modifier initialised", initialised, 1000);
    for (unsigned id = kAliasClass; id < kClasses; ++id) fuzz::RequireOccurred(ctx, kClassOf[id].name, gModified[id], 20);
}

// The helpers by themselves, with the arguments their callers do not all give.
DIFF_TEST(EventModifiers_Helpers, 0x23ffd2)
{
    enum Helper : unsigned {
        kGround, kTerrainSurface, kShoeSuffix, kSound, kSelectorSound, kTargetGuid, kContainerGuid, kOtherGuid, kAge, kHelpers,
    };
    uint32_t found[kHelpers] = {};
    static const char *const kNames[kHelpers] = {"ground", "terrain", "shoe", "sound", "selector sound", "target GUID",
                                                 "container GUID", "other GUID", "age"};
    World world;
    for (const uint32_t seed : fuzz::Seeds(9000)) {
        const unsigned helper = seed % kHelpers;
        std::mt19937 draw(seed);
        Scene scene = DrawScene(draw);
        if (helper != kTerrainSurface) scene.hasWorld = true;
        scene.noObjectTable = helper == kTargetGuid && draw() % 8 == 0;
        Sets sets;
        DrawSets(sets, draw, false);
        const bool same = Compare(ctx, world, kNames[helper], seed, scene, [&](bool ours, std::mt19937 &rng) {
            cEventModifierBase *const modifier = Make(ctx, kClassOf[kBase], ours);
            Ask(modifier, kInit);
            auto *const object = rng() % 16 ? static_cast<cITSObject *>(static_cast<void *>(&F(kObject))) : nullptr;
            auto *const person = rng() % 16 ? static_cast<cITSPerson *>(static_cast<void *>(&F(kPerson))) : nullptr;
            auto *const selector = rng() % 16 ? static_cast<cITSObjectSelector *>(static_cast<void *>(&F(kObjectInfo))) : nullptr;
            cRZString text("before");
            const auto original = [&]<class R, class... A>(uint32_t rva, R (*)(A...), std::type_identity_t<A>... a) {
                return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(modifier, a...);
            };
            using Text = uint32_t(void *, cRZString *);
            using Guid = uint32_t(void *);
            const uint16_t index = uint16_t(rng() % 3);
            const uint32_t handled = rng() % 5 ? kHandledId : rng() % 2 ? 0 : 0x99;
            const bool targets = rng() % 2;
            uint32_t answer = 0;
            bool isText = true;
            switch (helper) {
            case kGround:
                answer = ours ? modifier->GetGroundSurface(object, &text)
                              : original(0x23f7bc, static_cast<Text *>(nullptr), object, &text) & 0xff;
                break;
            case kTerrainSurface:
                answer = ours ? modifier->GetTerrainSurface(object, &text)
                              : original(0x23ffd2, static_cast<Text *>(nullptr), object, &text) & 0xff;
                break;
            case kShoeSuffix:
                answer = ours ? modifier->GetShoeSuffix(person, &text)
                              : original(0x23fc51, static_cast<Text *>(nullptr), person, &text) & 0xff;
                break;
            case kSound:
                answer = ours ? modifier->GetSoundInfo(object, index, &text, targets)
                              : original(0x23fd9c, static_cast<uint32_t (*)(void *, uint32_t, cRZString *, uint32_t)>(nullptr), object,
                                         0xbad0000u | index, &text, Bool(targets)) & 0xff;
                break;
            case kSelectorSound:
                answer = ours ? modifier->GetSelectorSoundInfo(selector, index, &text)
                              : original(0x23fed6, static_cast<uint32_t (*)(void *, uint32_t, cRZString *)>(nullptr), selector,
                                         0xbad0000u | index, &text) & 0xff;
                break;
            case kTargetGuid:
                isText = false;
                answer = ours ? modifier->GetTargetGUID(person, uint16_t(handled))
                              : original(0x23faa5, static_cast<uint32_t (*)(void *, uint32_t)>(nullptr), person, 0xbad0000u | handled);
                break;
            case kContainerGuid:
                isText = false;
                answer = ours ? modifier->GetContainerSelectorGUID(person) : original(0x23f5e3, static_cast<Guid *>(nullptr), person);
                break;
            case kOtherGuid:
                isText = false;
                answer = ours ? modifier->GetUnidentified5B6SelectorGUID(person) : original(0x23f862, static_cast<Guid *>(nullptr), person);
                break;
            default:
                isText = false;
                answer = ours ? uint8_t(modifier->GetAgeLetter(person)) : original(0x23ff54, static_cast<Guid *>(nullptr), person) & 0xff;
            }
            Say("%s %x '%s'", kNames[helper], answer, text.ToChar());
            found[helper] += ours && answer && (!isText || !text.IsEqual("before", false));
            Slot<uint32_t>(modifier, 1);
            Slot<uint32_t>(modifier, 2);
        });
        if (!same) break;
    }
    for (unsigned helper = 0; helper < kHelpers; ++helper) fuzz::RequireOccurred(ctx, kNames[helper], found[helper], 50);
}

DIFF_TEST(EventModifiers_ConvertAliases, 0x23b5ca)
{
    World world;
    const Scene scene{};
    uint32_t converted = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::mt19937 draw(seed);
        Sets sets;
        DrawSets(sets, draw, false);
        Compare(ctx, world, "aliases", seed, scene, [&](bool ours, std::mt19937 &rng) {
            cIGZPropertySetString *const source = rng() % 5 ? sets.aliases.get() : nullptr;
            cGZPropertySetUint32 numbers;
            numbers.AddRef();
            cIGZPropertySetUint32 *const target = rng() % 5 ? &numbers : nullptr;
            const bool ok = ours ? ConvertAliasPropertySet(source, target)
                                 : uint8_t(ctx.Original<uint32_t(__cdecl *)(void *, void *)>(0x23b5ca)(source, target)) != 0;
            Say("%u %s", ok, DumpSet(&numbers).c_str());
            converted += ours && ok && numbers.GetCount();
        });
    }
    fuzz::RequireOccurred(ctx, "aliases converted", converted, 5);
}

DIFF_TEST(EventModifiers_SkillLevelRanges, 0x23f8b3)
{
    World world;
    const Scene scene{};
    uint32_t inside = 0, clamped = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        Compare(ctx, world, "ranges", seed, scene, [&](bool ours, std::mt19937 &rng) {
            SkillLevelRanges ranges;
            for (uint32_t steps = rng() % 6; steps > 0; --steps) {
                const uint32_t threshold = rng() % 8 ? rng() % 10 : 0xfffffff0u + rng() % 16;
                const std::string label = "label " + std::to_string(rng() % 10);
                const bool accepted = ours ? ranges.AcceptsNext(threshold)
                                           : uint8_t(ctx.Original<uint32_t(__thiscall *)(void *, const uint32_t *)>(0x24068f)(&ranges, &threshold)) != 0;
                Say("accepts %u: %u", threshold, accepted);
                refused += ours && !accepted;
                if (rng() % 3 == 0) ranges.mThresholds.push_back(threshold); // the last one, or a wrong one
                else if (ours) ranges.Add(threshold, label.c_str());
                else ctx.Original<void(__thiscall *)(void *, const uint32_t *, const char *)>(0x23f4f1)(&ranges, &threshold, label.c_str());
            }
            for (uint32_t threshold : ranges.mThresholds) Say(" from %u", threshold);
            for (const cRZString &label : ranges.mLabels) Say(" label '%s'", label.mString.c_str());
            for (int i = 0; i < 6; ++i) {
                const uint32_t value = rng() % 8 ? rng() % 12 : 0xfffffff0u + rng() % 16;
                const bool clamp = rng() % 2 && !ranges.mLabels.empty();
                cRZString label("before");
                const bool found = ours ? ranges.Find(value, &label, clamp)
                                        : uint8_t(ctx.Original<uint32_t(__thiscall *)(void *, const uint32_t *, cRZString *, uint32_t)>(
                                              0x23f8b3)(&ranges, &value, &label, Bool(clamp))) != 0;
                Say("%u in %u: %u '%s'", value, clamp, found, label.ToChar());
                inside += ours && found && !clamp;
                clamped += ours && found && clamp;
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a value inside the ranges", inside, 50);
    fuzz::RequireOccurred(ctx, "a value clamped", clamped, 50);
    fuzz::RequireOccurred(ctx, "a threshold refused", refused, 20);
}

// 0x24027b when the conversion refuses, which it does only without sets: it is stood in for.
DIFF_TEST(EventModifiers_AliasConversionRefused, 0x24027b)
{
    World world;
    bool(__cdecl *const refuse)(void *, void *) = [](void *, void *) { return Say("convert"), false; };
    shape::StandIn convert{0x23b5ca, &ConvertAliasPropertySet, refuse};
    Scene scene{};
    scene.hasResources = true;
    for (const uint32_t seed : fuzz::Seeds(4)) {
        std::mt19937 draw(seed);
        Sets sets;
        DrawSets(sets, draw, false);
        Compare(ctx, world, "aliases refused", seed, scene, [&](bool ours, std::mt19937 &) {
            cEventModifierBase *const modifier = Make(ctx, kClassOf[kAliasClass], ours);
            Say("init %u", Ask(modifier, kInit));
            if (gLog.find("convert") == std::string::npos) ctx.Fail("vacuous: nothing was converted");
            Slot<uint32_t>(modifier, 1);
            Slot<uint32_t>(modifier, 2);
        });
    }
}
