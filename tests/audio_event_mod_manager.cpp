// Differential tests for cTSAudioEventModManager (src/audio/cTSAudioEventModManager.h).
//
// Each side's manager is built by its own factory (or constructor) and driven through its own vtables by the same steps, in
// the world of tests/audio_event_world.h: Init (its own modifiers made for real, their property sets loaded or not), the
// modifiers taken out and others put in, sound events sent as messages, Shutdown, the references given back. The events
// and the property sets are real ones, ours on both sides. Compared: the answers, the modifiers held, the event map, the
// events posted, every call that does something, the report lines, the references left, the blocks left behind.
//
// Covered RVAs: the factory 0x226057, the constructor 0x225ed3, the destructor 0x225f6d / 0x226010, QueryInterface 0x226878
// (+4 0x2268cb), Release 0x22691d (+4 0x226938), Init 0x22608f, Shutdown 0x226940, AddModifier 0x2268d3, RemoveModifier 0x226974, DoMessage 0x22602f,
// ModifyAndPost 0x226efa, LoadEventMap 0x2270a4, ReadEventMap 0x2270d3, RemoveModifiers 0x2272e3, ParseEventModifier 0x2269ac.
//
// Narrowings:
// - 0x226efa and 0x2268d3 index the modifiers without looking at how many there are (0x227021, 0x2268e9: only Init makes
//   the 0x20 places): modifiers are added and events sent between an Init that found the sound system and the Shutdown.
// - 0x22608f a second time without a Shutdown writes zeros over the modifiers it held (the call at 0x2260d9) and loses them; ours lets
//   them go (DEVIATION(leak-fix) in the source). The audio's start asks once: Init follows the making or a Shutdown.
// - 0x2270d3 uses the property set it was given without a check (0x22718e), and its values as strings (0x227236): the
//   "events" set is there when loading it worked, and has only strings.
// testselect: src/audio/cTSAudioAmbienceProperties
#include "audio_event_world.h"

#include "audio/cEMObjectQualityEffect.h"
#include "audio/cTSAudioEventModManager.h"
#include "free_recorder.h"

#include <iterator>
#include <memory>

namespace {

using namespace eventworld;
using Manager = cTSAudioEventModManager;

constexpr uint32_t kTable = 0xdaa5b0, kTargetTable = 0xdaa5d4;
constexpr uint32_t kSoundEventMessage = 0xcc1533b9;

template <uint32_t Offset> const void *OurTable() { return musicfx::OurTable<Manager, Offset>(); }
const vtpair::Entry kPairs[] = {
    {"cTSAudioEventModManager", kTable, &OurTable<0>},
    {"cTSAudioEventModManager+4", kTargetTable, &OurTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

enum ManagerSlot : unsigned { kInit = 3, kShutdown = 4, kAddModifier = 5, kRemoveModifier = 6, kDestroy = 7 };

// ---- a modifier of the test's ----

class FakeModifier final : public cITSAudioEventModifier {
public:
    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    bool Init() override { return Say("%u: init", number), initialises; }
    bool Shutdown() override { return Say("%u: shut down", number), true; }
    bool ModifyEvent(cITSAudioEvent *event, uint32_t *flags) override
    {
        Say("%u: modify with %08x: %s", number, *flags, DumpEvent(event).c_str());
        *flags ^= changedFlags;
        event->SetUint32(0x1000 + number, number);
        ++modified;
        return number % 2;
    }
    uint32_t number = 0, refs = 0, changedFlags = 0;
    bool initialises = true;
    static inline uint32_t modified = 0;
};
FakeModifier gModifiers[6];

// ---- the property sets ----

const char *const kSounds[] = {"foot_walk", "Door_Open", "vox_hello", "VOX_2", "", "stereo_on", "a sound with quite a long name"};
const char *const kNames[] = {
    "destsurfacetype", "sourcesurfacetype", "cleaningskill", "cookingskill", "socialskill", "repairskill", "gardeningskill",
    "musicskill", "creativeskill", "literacyskill", "physicalskill", "logicskill", "objectquality", "objectqualityeffect",
    "destfootstep", "sourcefootstep", "vox", "stitcher", "alias",
    // no modifiers
    "footstep", "", "object quality", "voxx", " vox",
};

std::string DrawNames(std::mt19937 &rng)
{
    std::string names;
    for (uint32_t count = rng() % 5; count > 0; --count) {
        std::string name = kNames[rng() % std::size(kNames)];
        if (rng() % 3 == 0)
            for (char &c : name) c = char(std::toupper(uint8_t(c)));
        names += name;
        if (count > 1 || rng() % 5 == 0) names += ',';
    }
    return names;
}

struct Sets {
    ResourceSet shoes, ranges, aliases, events;
    Sets(std::mt19937 &rng, uint32_t failure)
    {
        shoes.Set("1", "barefoot");
        shoes.Set("2", "sneaker");
        for (const char *skill : {"Cleaning", "Cooking", "Social", "Repair", "Gardening", "Music", "Creative", "Literacy", "Physical", "Logic"})
            if (rng() % 4) ranges.Set(skill, (std::string("0,") + skill + ",500,good,1000").c_str());
        aliases.Set("foot_walk", "other_walk");
        for (const char *sound : kSounds)
            if (rng() % 3) events.Set(sound, DrawNames(rng).c_str());
        events.isResource = rng() % 4 != 0;
        gSets["shoetypes"] = {failure != 1, &shoes};
        gSets["stringRanges"] = {true, &ranges};
        gSets["aliases"] = {failure != 2, &aliases};
        gSets["events"] = {failure != 3, &events};
    }
    ~Sets() { gSets.clear(); }
    Sets(const Sets &) = delete;
    Sets &operator=(const Sets &) = delete;
};

// ---- the manager ----

void SayManager(const Manager *manager, bool ours)
{
    static const struct {
        uint32_t table;
        const char *name;
    } kClasses[] = {
        {0xdad6a4, "alias"}, {0xdad63c, "quality effect"}, {0xdad670, "skill"}, {0xdaa514, "dest footstep"}, {0xdaa444, "dest surface"},
        {0xdaa4ac, "quality"}, {0xdaa4e0, "source footstep"}, {0xdaa478, "source surface"}, {0xdaa57c, "stitcher"}, {0xdaa548, "vox"},
    };
    Say("refs %u sound system %u places %u", manager->mRefs, manager->mSoundSystem.Get() == static_cast<void *>(&F(kSoundSystem)),
        unsigned(manager->mModifiers.size()));
    for (size_t i = 0; i < manager->mModifiers.size(); ++i) {
        const cITSAudioEventModifier *const modifier = manager->mModifiers[i].Get();
        if (!modifier) continue;
        if (modifier >= gModifiers && modifier < std::end(gModifiers)) {
            Say(" %u: the test's %u", unsigned(i), static_cast<const FakeModifier *>(modifier)->number);
            continue;
        }
        const char *name = "ANOTHER CLASS";
        for (const auto &known : kClasses)
            if (vtpair::IsTableOf(shape::Word(modifier, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, known.table)) name = known.name;
        const auto *const base = static_cast<const cEventModifierBase *>(modifier);
        Say(" %u: %s, refs %u, shoes %s", unsigned(i), name, base->mRefs, DumpSet(base->mShoeTypes.Get()).c_str());
        if (std::strcmp(name, "skill") != 0) continue;
        const auto *const skill = static_cast<const cEMSkillLevel *>(base);
        Say("  data %x '%s' %u", skill->mPersonDataIndex, skill->mSkill.mString.c_str(), unsigned(skill->mRanges.mLabels.size()));
    }
    for (const auto &[sound, modifiers] : manager->mEventMap) Say(" %016llx: %08x", sound, modifiers);
    for (const uint32_t id : manager->mMessageIds) Say(" listens to %08x", id);
}

cTSAudioEvent *DrawEvent(std::mt19937 &rng)
{
    static const uint32_t kEventIds[] = {soundevent::kStart, soundevent::kStart, soundevent::kStop, 0x8dcc55e7};
    auto *const event = new cTSAudioEvent(kEventIds[rng() % std::size(kEventIds)]);
    event->AddRef();
    if (rng() % 8) event->SetUint32(soundevent::kObjectId, kObjectId);
    const cRZString name(kSounds[rng() % std::size(kSounds)]);
    if (rng() % 10) event->SetText(soundevent::kName, &name);
    event->AsMessage()->SetType(rng() % 6 ? kSoundEventMessage : 0x99);
    return event;
}

uint32_t gPosted;

void SendEvent(Manager *manager, std::mt19937 &rng)
{
    if (rng() % 10 == 0) { // a message that is no sound event
        On<uint32_t(uint32_t, void **)>(kMessage, 0, [](Fake *, void *, uint32_t iid, void **) {
            Say("the message asked for %08x", iid);
            return Bool(false);
        });
        On<uint32_t()>(kMessage, 4, [](Fake *, void *) { return kSoundEventMessage; });
        Say("other message %u", Ask(At(manager, 4), 3, static_cast<void *>(&F(kMessage))));
        return;
    }
    cTSAudioEvent *const event = DrawEvent(rng);
    const bool handled = Ask(At(manager, 4), 3, static_cast<void *>(event->AsMessage()));
    Say("message %u: %s", handled, DumpEvent(event).c_str());
    gPosted += handled;
    Say("event kept %u", event->Release());
}

} // namespace

DIFF_TEST(AudioEventModManager_Run, 0x226057)
{
    World world;
    uint32_t initialised = 0, removed = 0;
    gPosted = 0;
    FakeModifier::modified = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        std::mt19937 draw(seed);
        Scene scene = DrawScene(draw);
        scene.hasWorld = true;
        const Sets sets(draw, draw() % 24);
        const bool same = Compare(ctx, world, "manager", seed, scene, [&](bool ours, std::mt19937 &rng) {
            *GameAddress<uint32_t>(cEMObjectQualityEffect::kQualityToggle) = 0;
            for (FakeModifier &fake : gModifiers) {
                fake.number = uint32_t(&fake - gModifiers);
                fake.refs = 0;
                fake.initialises = rng() % 5 != 0;
                fake.changedFlags = rng() % 3 ? 0 : rng();
            }
            difftest::AllocationCounter blocks;
            Manager *manager;
            if (rng() % 2) {
                manager = ours ? Manager::Create() : ctx.Original<Manager *(__cdecl *)()>(0x226057)();
            } else {
                void *const block = ::operator new(sizeof(Manager));
                std::memset(block, 0xcd, sizeof(Manager));
                manager = ours ? cTSAudioEventModManagerAdapters::Construct(block, nullptr)
                               : ctx.Original<Manager *(__thiscall *)(void *)>(0x225ed3)(block);
                Say("in place %u", manager == block);
            }
            gSubject = manager;
            SayTable("manager", manager, 0, ours, kTable);
            SayTable("manager", manager, 4, ours, kTargetTable);
            SayManager(manager, ours);
            Slot<uint32_t>(manager, 1);
            if (rng() % 8 == 0) SendEvent(manager, rng); // the event map is still empty: posted as it is

            bool ready = false;
            for (uint32_t step = 0, steps = 2 + rng() % 10; step < steps; ++step) {
                void *const face = At(manager, rng() % 2 * 4);
                switch (ready ? 1 + rng() % 8 : 0) {
                case 0: {
                    ready = Ask(manager, kInit);
                    Say("init %u", ready);
                    initialised += ready;
                    SayManager(manager, ours);
                    if (!ready) step = steps;
                    break;
                }
                case 1: {
                    static const uint32_t kIids[] = {1, 0xec0d3755, 0x452294aa, 0, 0x0c0d3773};
                    const uint32_t iid = kIids[rng() % std::size(kIids)];
                    void *out = nullptr;
                    Say("query %08x: %u", iid, Ask(face, 0, iid, &out));
                    if (out) Say(" at +%x, release %u", FaceOffset(out), Slot<uint32_t>(face, 2));
                    break;
                }
                case 2: Say("remove %u", Ask(manager, kRemoveModifier, rng() % 0x22)); break;
                case 3:
                case 4: {
                    const uint32_t id = rng() % 3 ? rng() % 0x24 : rng() % 2 ? kAlias : kVox; // the last two run most often
                    FakeModifier &fake = gModifiers[rng() % std::size(gModifiers)];
                    if (rng() % 2) {
                        const bool gone = Ask(manager, kRemoveModifier, id);
                        Say("remove %x: %u", id, gone);
                        removed += gone;
                    }
                    Say("add %x: %u", id, Ask(manager, kAddModifier, id, static_cast<cITSAudioEventModifier *>(&fake)));
                    break;
                }
                case 5:
                    Say("shut down %u", Ask(manager, kShutdown));
                    ready = false;
                    SayManager(manager, ours);
                    break;
                default: SendEvent(manager, rng);
                }
            }
            SayManager(manager, ours);
            if (rng() % 4 == 0) {
                Slot<void *>(manager, kDestroy, 0u);
                ::operator delete(manager);
            } else {
                Say("add %u", Slot<uint32_t>(At(manager, 4), 1));
                for (uint32_t left = 1; left;) Say("release %u", left = Slot<uint32_t>(At(manager, rng() % 2 * 4), 2));
            }
            for (const FakeModifier &fake : gModifiers)
                if (fake.refs) Say("modifier %u: %u references", fake.number, fake.refs);
            blocks.Stop();
            Say("%lld blocks left", blocks.Blocks());
        });
        if (!same) break;
    }
    fuzz::RequireOccurred(ctx, "a manager initialised", initialised, 1000);
    fuzz::RequireOccurred(ctx, "a modifier removed", removed, 200);
    fuzz::RequireOccurred(ctx, "an event modified by the test's modifier", FakeModifier::modified, 100);
    fuzz::RequireOccurred(ctx, "an event posted", gPosted, 1000);
}

DIFF_TEST(AudioEventModManager_ParseEventModifier, 0x2269ac)
{
    World world;
    const Scene scene{};
    const cRZAutoRefCount<Manager> manager(Manager::Create());
    uint32_t seen = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        Compare(ctx, world, "names", seed, scene, [&](bool ours, std::mt19937 &rng) {
            // Each name alone first, then lists.
            cRZString names(seed % 3000 < std::size(kNames) ? kNames[seed % 3000] : DrawNames(rng).c_str());
            Say("[%s]", names.ToChar());
            const uint32_t modifiers = ours ? manager->ParseEventModifier(&names)
                                            : ctx.Original<uint32_t(__thiscall *)(void *, cRZString *)>(0x2269ac)(nullptr, &names);
            Say("%08x, left [%s]", modifiers, names.ToChar());
            if (ours) seen |= modifiers;
        });
    }
    // Every bit an event map can name.
    if (seen != 0x001fdfff) ctx.Fail("vacuous: only the modifiers %08x were named", seen);
}

// The workers by themselves: loading a map over a map, removing what is there.
DIFF_TEST(AudioEventModManager_Workers, 0x2270d3)
{
    World world;
    uint32_t loaded = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 draw(seed);
        Scene scene = DrawScene(draw);
        const Sets sets(draw, draw() % 8);
        Compare(ctx, world, "workers", seed, scene, [&](bool ours, std::mt19937 &rng) {
            alignas(Manager) uint8_t block[sizeof(Manager)];
            std::memset(block, 0xcd, sizeof block);
            Manager *const manager = ours ? cTSAudioEventModManagerAdapters::Construct(block, nullptr)
                                          : ctx.Original<Manager *(__thiscall *)(void *)>(0x225ed3)(block);
            gSubject = manager;
            manager->mEventMap[5] = 6;
            const auto call = [&](uint32_t rva) { return ctx.Original<uint32_t(__thiscall *)(void *)>(rva)(manager); };
            const audioambience::NameHash name = audioambience::HashName(cRZString(rng() % 4 ? "events" : "no such set"));
            const cGZPersistResourceKey key = audioambience::PropertySetKey(name);
            const bool viaName = rng() % 2;
            const bool ok = viaName ? (ours ? manager->LoadEventMap() : uint8_t(call(0x2270a4)) != 0)
                            : ours  ? manager->ReadEventMap(key)
                                    : uint8_t(ctx.Original<uint32_t(__thiscall *)(void *, const void *)>(0x2270d3)(manager, &key)) != 0;
            Say("load %u", ok);
            loaded += ok;
            manager->mModifiers.resize(kEventModifierCount);
            for (unsigned i : {1u, 3u, 4u})
                if (rng() % 2) manager->mModifiers[i].Assign(&(gModifiers[i] = FakeModifier{}, gModifiers[i].number = i, gModifiers[i]));
            if (ours) manager->RemoveModifiers();
            else call(0x2272e3);
            SayManager(manager, ours);
            Slot<void *>(manager, kDestroy, 0u);
        });
    }
    fuzz::RequireOccurred(ctx, "a map loaded", loaded, 100);
}
