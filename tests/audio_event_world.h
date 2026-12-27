#pragma once
// The world the sound events and their modifiers are tested in (tests/audio_event_modifiers.cpp, audio_event_handler.cpp,
// audio_event_mod_manager.cpp): the framework and its services, the property sets, the TS globals, an object that may be a
// person with what it runs, wears and stands on. Every answer is a value of the Scene drawn from the seed, never of the
// order of the calls: the original asks some getters twice (a person's TreeSim, a frame's owner) and some in another order
// than ours, and asking changes nothing. So only calls that do something are logged (as text, both sides' compared), and
// every reference a fake hands out is counted.
//
// Answers narrower than a register come with other bits above them, as the game's do.
#include "audio_music_fixture.h"
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "audio/cEventModifierBase.h"
#include "audio/cTSAudioAmbienceProperties.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioEventHandler.h"
#include "audio/cTSAudioEventModManager.h"
#include "audio/cEventModifiers.h"
#include "audio/cTSAudioSoundEvents.h"
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "ts/cTSPerson.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>

namespace eventworld {

using svcfx::P;

// ---- the log ----

inline std::string gLog;
inline void Say(const char *format, ...)
{
    char text[600];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    difftest::NotCounted bookkeeping;
    gLog += text;
    gLog += '\n';
}
inline std::string Vector(const float *v)
{
    char text[40];
    std::snprintf(text, sizeof text, "%08x %08x %08x", musicfx::Bits(v[0]), musicfx::Bits(v[1]), musicfx::Bits(v[2]));
    return text;
}

// The report line: cRZStd's slot 2.
inline void __cdecl LogReport(cRZStd *self, const char *channel, uint32_t level, const char *format, ...)
{
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    const char *const file = self->mFile;
    Say("report %s:%u %s %u [%s]", file, self->mLine, channel, level, text);
}

// ---- the fakes ----

constexpr unsigned kSlots = 128;
struct Fake {
    void *const *vt;
    const int32_t *baseTable; // where a virtual base is: the word after this one
    void *const *unknownVt;   // the virtual base of the models: a cIGZUnknown
    int32_t refs;             // the references handed out and not given back
    const char *name;
    uint32_t number;
    void *table[kSlots];
};
inline Fake *FromUnknown(void *base) { return reinterpret_cast<Fake *>(static_cast<uint8_t *>(base) - offsetof(Fake, unknownVt)); }

template <unsigned Slot> uint32_t __fastcall Unasked(Fake *self, void *)
{
    std::fprintf(stderr, "%s: slot %u was not expected to be called\n", self->name, Slot);
    std::fflush(stderr);
    std::abort();
}
template <size_t... S> void FillUnasked(void **table, std::index_sequence<S...>)
{
    ((table[S] = reinterpret_cast<void *>(&Unasked<unsigned(S)>)), ...);
}

enum Id : unsigned {
    kFramework, kResources, kPersist, kResource, kMessageServer, kSoundSystem, kSoundLibrary, kSoundManager, kEsper,
    kSceneSystem, kGlobals, kSimulator, kObjects, kDefinitions, kCatalog, kPaint,
    kObject, kSim, kContainer, kHandled, kOtherObject, // the objects
    kObjectInfo, kSimInfo, kContainerInfo, kHandledInfo, kOtherInfo, // their selectors, in the same order
    kObjectSounds, kSimSounds, kContainerSounds, kHandledSounds, kOtherSounds, // the behaviours of those
    kPerson, kTreeSim, kStack, kFrame, kRunning, kTree, kNode,
    kWorld, kTerrain, kOutside, kModel, kRootNode, kPersonModel, kOutfit, kSkinA, kSkinB, kMessage,
    kFakes,
};
inline Fake gFakes[kFakes];
inline Fake &F(unsigned id) { return gFakes[id]; }
constexpr unsigned kObjectCount = 5;

template <class Signature> struct SlotFunction;
template <class R, class... A> struct SlotFunction<R(A...)> {
    using Type = R(__fastcall *)(Fake *, void *, A...);
};
// `fn` answers `slot` of the fake.
template <class Signature> void On(unsigned id, unsigned slot, typename SlotFunction<Signature>::Type fn)
{
    F(id).table[slot] = reinterpret_cast<void *>(fn);
}

inline uint32_t __fastcall AddRef(Fake *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall Release(Fake *self, void *) { return uint32_t(--self->refs); }
inline uint32_t __fastcall AddRefBase(void *base, void *) { return uint32_t(++FromUnknown(base)->refs); }
inline uint32_t __fastcall ReleaseBase(void *base, void *) { return uint32_t(--FromUnknown(base)->refs); }

inline bool HandOut(void **out, unsigned id) { return ++F(id).refs, *out = &F(id), true; }

// An answer in al or ax, with other bits above.
inline uint32_t Bool(bool value) { return fuzz::DirtyBool(value, 0x5c); }
inline uint32_t Half(uint32_t value) { return 0xa5c30000u | (value & 0xffff); }

// ---- the scene ----

struct Scene {
    // The event's object and what it is.
    bool objectFound, isPerson;
    int32_t category;
    int32_t place[2]; // 16.16
    const char *objectName;
    // The sound strings of the objects, by the string's entry (1 and up).
    std::string strings[kObjectCount][4];
    bool recordFound[kObjectCount]; // the definition table has the object's selector
    bool hasDefinitions;
    // The person.
    int16_t personData[0x100];
    uint32_t targetGuid, targetContainerGuid; // what it runs its interaction on
    uint16_t targetId, targetContainerId, otherId;
    bool ownVoice, hasContainer, containerHasInfo, otherFound, handledFound;
    // What it runs.
    bool hasFrame, hasRunning, hasTree, hasNode;
    uint16_t opcode;
    uint32_t runningOwnerGuid;
    // What it wears.
    bool hasPersonModel, hasOutfit, hasBottom, hasBody;
    bool skinFound[2];
    uint32_t shoes[2];
    // What it stands on.
    bool hasWorld, snowed, claimed, hasRootNode, hasCatalog, hasPaint;
    const char *claimedSurface, *floorName, *emptyName, *paintSuffix, *layerName, *baseName;
    unsigned layers;
    float translation[3];
    int32_t level;
    // The services.
    bool hasEsper, hasResources, hasSoundSystem, hasSoundLibrary, hasSceneSystem, cheats;
    int32_t gameSpeed;
    float lotTunable;
    bool noObjectTable; // only where the code asks
};
inline Scene gScene;

constexpr uint32_t kGuid = 0x00a10000; // the object's number is added
constexpr uint32_t kSoundsGroup = 0x7f00a000;
constexpr uint32_t kObjectId = 0x1234, kHandledId = 0x31, kOtherId = 0x32;
constexpr uint32_t kReach = 0x74;

inline Scene DrawScene(std::mt19937 &rng)
{
    static const char *const kSurfaces[] = {"wood", "", "marble_and_other_long_names", "tile"};
    static const char *const kSuffixes[] = {"sand", nullptr, "dirt", "a paint suffix of some length"};
    const auto chance = [&](unsigned oneIn) { return rng() % oneIn != 0; }; // mostly true
    const auto pick = [&](const auto &list) { return list[rng() % std::size(list)]; };
    Scene s{};
    s.objectFound = chance(12);
    s.isPerson = chance(4);
    s.category = int32_t(rng() % 4);
    s.place[0] = int32_t(rng() % 0x400000), s.place[1] = int32_t(rng() % 0x400000);
    s.objectName = "Chair - Dining";
    for (auto &object : s.strings)
        for (std::string &text : object) text = pick(kSurfaces);
    for (bool &found : s.recordFound) found = chance(6);
    s.hasDefinitions = chance(10);

    for (int16_t &word : s.personData) word = int16_t(rng());
    static const int16_t kAges[] = {0, 1, 2, 3, 14, 15, 16, 18, 19, 27, 50, 51, 80, -1};
    s.personData[cTSPersonITS::kPersonAge] = pick(kAges);
    static const int16_t kSpecies[] = {0, 0, 0, 0, 0, 1, 2, 3, 4, -1};
    s.personData[cTSPersonITS::kPersonSpecies] = pick(kSpecies);
    static const int16_t kGenders[] = {0, 1, 0, 1, 2};
    s.personData[cTSPersonITS::kPersonGender] = pick(kGenders);
    s.personData[cTSPersonITS::kPersonYoungAdult] = rng() % 4 ? 0 : int16_t(1 + rng() % 3);
    s.personData[0x44] = int16_t(rng() % 5 ? rng() & 0xfffe : rng() | 1); // the ghost bit
    s.personData[0x58] = int16_t(rng() % 4 ? rng() % 4 : rng());
    s.personData[8] = int16_t(rng() % 12); // the outfit
    for (unsigned skill = 9; skill <= 0x12; ++skill) s.personData[skill] = int16_t(rng() % 7 ? rng() % 1200 : rng());
    const auto guidOf = [&](unsigned object) { return rng() % 3 ? kGuid + object : 0; };
    s.targetGuid = guidOf(kHandled - kObject), s.targetContainerGuid = guidOf(kContainer - kObject);
    static const uint16_t kTargets[] = {0, 0xffff, kHandledId, kHandledId, kHandledId};
    s.targetId = pick(kTargets), s.targetContainerId = pick(kTargets);
    s.otherId = rng() % 3 ? kOtherId : 0;
    s.ownVoice = rng() % 2, s.hasContainer = chance(3), s.containerHasInfo = chance(8);
    s.otherFound = chance(3), s.handledFound = chance(6);
    s.hasFrame = chance(12), s.hasRunning = chance(12), s.hasTree = chance(12), s.hasNode = chance(12);
    s.opcode = uint16_t(rng() % 3 ? kReach : rng() % 2 ? 0x75 : 0x73);
    s.runningOwnerGuid = guidOf(kHandled - kObject);

    s.hasPersonModel = chance(12), s.hasOutfit = chance(12), s.hasBottom = rng() % 2, s.hasBody = chance(6);
    s.skinFound[0] = chance(4), s.skinFound[1] = chance(4);
    static const uint32_t kShoes[] = {0, 1, 2, 3, 5, 0x77};
    s.shoes[0] = pick(kShoes), s.shoes[1] = pick(kShoes);

    s.hasWorld = chance(20), s.snowed = !chance(6), s.claimed = !chance(4), s.hasRootNode = rng() % 2;
    s.hasCatalog = chance(10), s.hasPaint = chance(10);
    static const char *const kFloors[] = {"floor_blue", "road_01", "ROAD_big", "blank", "Blank", "road", nullptr};
    s.floorName = pick(kFloors);
    static const char *const kEmpty[] = {"blank", "road_01", nullptr};
    s.emptyName = pick(kEmpty);
    // 0x240123 compares a null floor name when the empty pattern has one (ORIGINAL-BUG in the source): both are named.
    if (!s.floorName) s.emptyName = nullptr;
    s.claimedSurface = pick(kSurfaces), s.paintSuffix = pick(kSuffixes);
    s.layerName = "terrain-grass", s.baseName = "terrain-desert";
    s.layers = rng() % 3;
    for (float &f : s.translation) f = float(rng() % 6400) / 100.0f;
    s.level = int32_t(rng() % 4);

    s.hasEsper = rng() % 2, s.hasResources = chance(10), s.hasSoundSystem = chance(8), s.hasSoundLibrary = chance(8);
    s.hasSceneSystem = chance(4), s.cheats = rng() % 2;
    s.gameSpeed = int32_t(rng() % 5);
    s.lotTunable = float(rng() % 4000) / 128.0f - 5.0f;
    return s;
}

// ---- the property sets ----

// A property set that is a resource too, as those that are loaded.
class ResourceSet : public cGZPropertySetString {
public:
    ResourceSet() { AddRef(); }
    bool QueryInterface(uint32_t riid, void **out) override
    {
        constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
        if (riid != kPersistResourceIid) return cGZPropertySetString::QueryInterface(riid, out);
        return isResource && HandOut(out, kResource);
    }
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        if (saysReads) Say("reads %s", key->c_str());
        return cGZPropertySetString::GetPropertyValue(key, out);
    }
    void Set(const char *name, const gz::AnyString &value)
    {
        const GZServiceString key(name);
        SetProperty(&key, const_cast<gz::AnyString *>(&value));
    }
    void Set(const char *name, const char *text) { Set(name, gz::AnyString(text)); }
    void Set(const char *name, float value)
    {
        const GZServiceString key(name);
        gz::AnyFloat32 number(value);
        SetProperty(&key, &number);
    }
    bool isResource = true, saysReads = false;
};

// What the resource manager and the persist system answer for a property set by its name; none for a name not here.
struct LoadAnswer {
    bool loaded;
    ResourceSet *set; // null: loaded, but nothing given out
};
inline std::map<std::string, LoadAnswer> gSets;

inline uint32_t LoadSet(const char *how, const uint32_t *key, uint32_t iid, void **out, uint32_t flagA, uint32_t flagB)
{
    Say("%s %08x %08x %08x %08x iid %08x %u %u", how, key[0], key[1], key[2], key[3], iid, flagA & 0xff, flagB & 0xff);
    for (const auto &[name, answer] : gSets) {
        const audioambience::NameHash hash = audioambience::HashName(cRZString(name.c_str()));
        if (key[2] != hash.instance || key[3] != hash.resource) continue;
        if (answer.loaded && answer.set) answer.set->AddRef(), *out = static_cast<cIGZPropertySetString *>(answer.set);
        return Bool(answer.loaded);
    }
    return Bool(false);
}

// The hashes the game makes of the names at start-up.
inline void SetNames(svcfx::Globals &globals)
{
    static const struct {
        uint32_t cell;
        const char *name;
    } kNames[] = {{0x10cc6e0, "shoetypes"},     {0x10cc6e8, "stringRanges"},      {0x10cc6d8, "aliases"},         {0x10cc570, "events"},
                  {0x10cc470, "stopallsounds"}, {0x10cc478, "startmusicdipping"}, {0x10cc480, "stopmusicdipping"}};
    for (const auto &[cell, name] : kNames) {
        const audioambience::NameHash hash = audioambience::HashName(cRZString(name));
        globals.SetWord(cell, hash.instance);
        globals.SetWord(cell + 4, hash.resource);
    }
}

inline std::string DumpSet(cIGZPropertySetUint32 *set)
{
    if (!set) return "none";
    std::string text = "{" + std::to_string((set->AddRef(), set->Release())) + ":";
    uint32_t key = 0;
    void *value = nullptr;
    for (bool found = set->GetFirst(&key, &value); found; found = set->GetNext(&key, &value)) {
        char number[16];
        std::snprintf(number, sizeof number, " %x=", key);
        text += number;
        text += static_cast<gz::AnyString *>(value)->mString->ToChar();
    }
    return text + "}";
}

// ---- the event ----

inline std::string DumpEvent(cITSAudioEvent *event)
{
    char word[32];
    std::snprintf(word, sizeof word, "event %08x", event->GetEventId());
    std::string text = word;
    uint32_t key = 0;
    void *value = nullptr;
    for (bool found = event->GetFirst(&key, &value); found; found = event->GetNext(&key, &value)) {
        std::snprintf(word, sizeof word, " %08x=", key);
        text += word;
        cRZString string;
        float vector[3];
        if (event->GetText(key, &string)) text += "'" + std::string(string.ToChar()) + "'";
        else if (event->GetVector3(key, vector)) text += Vector(vector);
        else std::snprintf(word, sizeof word, "%08x", event->GetUint32(key)), text += word;
    }
    std::snprintf(word, sizeof word, " type %08x", event->AsMessage()->GetType());
    return text + word;
}

// ---- what the fakes answer ----

// The object under test: a face of it that is handed out is logged by where in the object it is.
inline const void *gSubject;
inline uint32_t FaceOffset(const void *face) { return P(face) - P(gSubject); }

inline void AnswerServices()
{
    On<uint32_t(uint32_t, uint32_t, void **)>(kFramework, 5, [](Fake *, void *, uint32_t service, uint32_t iid, void **out) {
        static const struct {
            uint32_t service, iid;
            Id id;
            bool Scene::*present; // null: always there
        } kServices[] = {
            {0x056b906e, 0x656b8efc, kResources, &Scene::hasResources},
            {0x056b906e, 0x9af5e924, kPersist, nullptr},
            {cGZMessageServer2::kServiceId, cIGZMessageServer2::kIid, kMessageServer, nullptr},
            {0x23cecba0, cIGZSndSys::kIid, kSoundSystem, &Scene::hasSoundSystem},
            {cGZSndMgr::kServiceId, cIGZSndMgr::kIid, kSoundLibrary, &Scene::hasSoundLibrary},
            {0x8d127822, 0x6d1922a7, kEsper, &Scene::hasEsper},
            {0x9a353ce8, 0xfa353cdb, kSceneSystem, &Scene::hasSceneSystem},
        };
        for (const auto &s : kServices)
            if (s.service == service && s.iid == iid) return Bool((!s.present || gScene.*s.present) && HandOut(out, s.id));
        Say("service %08x %08x: none", service, iid);
        return Bool(false);
    });

    // The resource manager, the persist system, the resource behind a property set.
    On<uint32_t(const uint32_t *, uint32_t, void **, uint32_t, uint32_t)>(
        kResources, 3, [](Fake *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t a, uint32_t b) {
            return LoadSet("load", key, iid, out, a, b);
        });
    On<uint32_t(const uint32_t *)>(kResources, 10, [](Fake *, void *, const uint32_t *key) {
        Say("forget %08x %08x %08x %08x", key[0], key[1], key[2], key[3]);
        return Bool(true);
    });
    On<uint32_t(const uint32_t *, uint32_t, void **, uint32_t, uint32_t)>(
        kPersist, 5, [](Fake *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t a, uint32_t b) {
            constexpr uint32_t kSkinIid = 0xebcf3e20;
            if (iid != kSkinIid) return LoadSet("persist load", key, iid, out, a, b);
            Say("skin %u %u %u", key[2], a & 0xff, b & 0xff);
            const uint32_t skin = key[2] - 1;
            return Bool(gScene.skinFound[skin] && HandOut(out, kSkinA + skin));
        });
    On<uint32_t *(uint32_t *)>(kResource, 3, [](Fake *, void *, uint32_t *key) {
        for (uint32_t i = 0; i < 4; ++i) key[i] = 0x1000 + i;
        return key;
    });

    // The message server, the sound system, the Esper statistics.
    On<uint32_t(void *, uint32_t)>(kMessageServer, 5, [](Fake *, void *, void *target, uint32_t id) {
        Say("notify +%x of %08x", FaceOffset(target), id);
        return Bool(true);
    });
    On<uint32_t(void *, uint32_t)>(kMessageServer, 6, [](Fake *, void *, void *target, uint32_t id) {
        Say("no longer notify +%x of %08x", FaceOffset(target), id);
        return Bool(true);
    });
    On<uint32_t(void *)>(kSoundSystem, 15, [](Fake *, void *, void *handler) {
        // The two flags of the handler, which its Init sets afterwards.
        const auto *const flags = static_cast<const uint8_t *>(gSubject) + offsetof(cTSAudioEventHandler, mNormalSpeed);
        Say("add handler +%x, flags %u %u", FaceOffset(handler), flags[0], flags[1]);
        return Bool(true);
    });
    On<uint32_t(void *)>(kSoundSystem, 16, [](Fake *, void *, void *handler) {
        Say("remove handler +%x", FaceOffset(handler));
        return Bool(true);
    });
    On<void(const cIGZString *)>(kEsper, 23, [](Fake *, void *, const cIGZString *text) { Say("esper [%s]", text->ToChar()); });

    // When the last reference to a sound service goes.
    for (const unsigned id : {kSoundSystem, kSoundLibrary})
        On<uint32_t()>(id, 2, [](Fake *self, void *) {
            if (self->refs == 1) Say("%s let go", self->name);
            return uint32_t(--self->refs);
        });

    // The simulator, the scene system.
    On<int32_t()>(kSimulator, 21, [](Fake *, void *) { return gScene.gameSpeed; });
    On<float(int32_t)>(kSceneSystem, 73, [](Fake *, void *, int32_t which) {
        Say("lot tunable %d", which);
        return gScene.lotTunable;
    });
}

inline void AnswerSoundManager()
{
    On<void(cITSAudioEvent *)>(kSoundManager, 17, [](Fake *, void *, cITSAudioEvent *event) { Say("post %s", DumpEvent(event).c_str()); });
    On<void(uint32_t, uint32_t, uint32_t)>(kSoundManager, 20, [](Fake *, void *, uint32_t category, uint32_t volume, uint32_t time) {
        Say("volume %u %08x %08x", category, volume, time);
    });
    On<void(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
        kSoundManager, 25, [](Fake *, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t flag) {
            Say("start %08x %08x %08x %08x %u %u", a, b, c, d, e, flag & 0xff);
        });
    On<void(uint32_t, uint32_t)>(kSoundManager, 27, [](Fake *, void *, uint32_t instance, uint32_t flag) {
        Say("stop %08x %u", instance, flag & 0xff);
    });
    On<void(uint32_t, uint32_t)>(kSoundManager, 31, [](Fake *, void *, uint32_t flag, uint32_t a) { Say("stop all %u %08x", flag & 0xff, a); });
    On<void(uint32_t, const float *)>(kSoundManager, 34, [](Fake *, void *, uint32_t instance, const float *position) {
        Say("place %08x %s", instance, Vector(position).c_str());
    });
    On<void(uint32_t, uint32_t, uint32_t, uint32_t)>(
        kSoundManager, 42, [](Fake *, void *, uint32_t instance, uint32_t key, uint32_t value, uint32_t flag) {
            Say("property %08x %08x %08x %u", instance, key, value, flag & 0xff);
        });
    On<void(uint32_t, uint32_t, uint32_t)>(kSoundManager, 50, [](Fake *, void *, uint32_t instance, uint32_t a, uint32_t b) {
        Say("request 50 %08x %08x %08x", instance, a, b);
    });
    On<void(uint32_t, uint32_t, cIGZAny *)>(kSoundManager, 54, [](Fake *, void *, uint32_t a, uint32_t key, cIGZAny *value) {
        Say("request 54 %08x %08x type %08x %08x", a, key, value->GetType(), static_cast<gz::AnyUint32 *>(value)->mValue);
    });
    On<void(const cIGZString *, uint32_t, uint32_t)>(kSoundManager, 59, [](Fake *, void *, const cIGZString *name, uint32_t a, uint32_t b) {
        Say("cheat line [%s] %08x %08x", name->ToChar(), a, b);
    });
}

inline void AnswerObjects()
{
    On<Fake *()>(kGlobals, 3, [](Fake *, void *) { return &F(kSimulator); });
    On<Fake *()>(kGlobals, 16, [](Fake *, void *) { return gScene.hasCatalog ? &F(kCatalog) : nullptr; });
    On<Fake *()>(kGlobals, 24, [](Fake *, void *) { return gScene.hasDefinitions ? &F(kDefinitions) : nullptr; });
    On<Fake *()>(kGlobals, 26, [](Fake *, void *) { return gScene.noObjectTable ? nullptr : &F(kObjects); });
    On<uint32_t()>(kGlobals, 31, [](Fake *, void *) { return Bool(gScene.cheats); });
    On<Fake *(uint32_t)>(kObjects, 29, [](Fake *, void *, uint32_t id) -> Fake * {
        if (id == kObjectId && gScene.objectFound) return &F(kObject);
        if (id == kHandledId && gScene.handledFound) return &F(kHandled);
        if (id == kOtherId && gScene.otherFound) return &F(kOtherObject);
        return nullptr;
    });
    On<Fake *(uint32_t)>(kDefinitions, 14, [](Fake *, void *, uint32_t guid) -> Fake * {
        const uint32_t number = guid - kGuid;
        if (number >= kObjectCount) Say("no record for %08x", guid);
        return number < kObjectCount && gScene.recordFound[number] ? &F(kObjectInfo + number) : nullptr;
    });

    for (unsigned id = kObject; id < kObject + kObjectCount; ++id) {
        On<uint32_t(uint32_t, void **)>(id, 0, [](Fake *self, void *, uint32_t iid, void **out) {
            if (iid != 0x5a69d3d5 || self != &F(kObject)) Say("%s asked for %08x", self->name, iid);
            return Bool(gScene.isPerson && HandOut(out, kPerson));
        });
        On<uint32_t(uint32_t, uint32_t, void **)>(id, 9, [](Fake *self, void *, uint32_t model, uint32_t iid, void **out) {
            Say("%s component %08x %08x", self->name, model, iid);
            return Bool(gScene.hasPersonModel && HandOut(out, kPersonModel));
        });
        On<uint32_t(uint32_t, uint32_t, void **)>(id, 12, [](Fake *self, void *, uint32_t model, uint32_t iid, void **out) {
            Say("%s model %08x %08x", self->name, model, iid);
            return Bool(HandOut(out, kModel));
        });
        On<const int32_t *()>(id, 33, [](Fake *self, void *) -> const int32_t * {
            static int32_t place[kObjectCount][2];
            int32_t *const at = place[self->number];
            at[0] = gScene.place[0] + int32_t(self->number << 16), at[1] = gScene.place[1];
            return at;
        });
        On<uint32_t()>(id, 36, [](Fake *, void *) { return Half(uint32_t(gScene.category)); });
        On<Fake *()>(id, 61, [](Fake *self, void *) {
            const bool without = self == &F(kContainer) && !gScene.containerHasInfo;
            return without ? nullptr : &F(kObjectInfo + self->number);
        });
        On<Fake *()>(id, 71, [](Fake *self, void *) {
            if (self != &F(kSim)) Say("%s's linked object", self->name);
            return gScene.hasContainer ? &F(kContainer) : nullptr;
        });
        On<const char *()>(id, 92, [](Fake *self, void *) { return self == &F(kObject) ? gScene.objectName : self->name; });
    }
    for (unsigned id = kObjectInfo; id < kObjectInfo + kObjectCount; ++id) {
        On<const char *()>(id, 8, [](Fake *self, void *) { return self->name; });
        On<Fake *()>(id, 18, [](Fake *self, void *) { return &F(kObjectSounds + self->number); });
        On<uint32_t()>(id, 28, [](Fake *self, void *) { return kGuid + self->number; });
    }
    for (unsigned id = kObjectSounds; id < kObjectSounds + kObjectCount; ++id)
        On<uint32_t()>(id, 11, [](Fake *self, void *) { return kSoundsGroup + self->number; });
}

inline const cGZPersistResourceKey kPartKeys[] = {{0, 0, 1, 0}, {0, 0, 2, 0}};
inline nTSCASCore::ResourceKeyVector *gParts[2]; // the bottom's, the body's: made in the World's scope

inline void AnswerPerson()
{
    On<Fake *()>(kPerson, 8, [](Fake *, void *) { return &F(kSim); });
    On<Fake *()>(kPerson, 9, [](Fake *, void *) { return &F(kTreeSim); });
    On<uint32_t(uint32_t, uint32_t)>(kPerson, 10, [](Fake *, void *, uint32_t field, uint32_t flag) {
        if (field >= std::size(gScene.personData) || flag != 1) Say("person data %x %x", field, flag);
        return Half(uint16_t(gScene.personData[field % std::size(gScene.personData)]));
    });
    On<uint32_t()>(kPerson, 53, [](Fake *, void *) { return Bool(gScene.ownVoice); });
    On<uint32_t()>(kPerson, 114, [](Fake *, void *) { return gScene.targetGuid; });
    On<uint32_t()>(kPerson, 115, [](Fake *, void *) { return gScene.targetContainerGuid; });
    On<uint32_t()>(kPerson, 116, [](Fake *, void *) { return Half(gScene.targetId); });
    On<uint32_t()>(kPerson, 117, [](Fake *, void *) { return Half(gScene.targetContainerId); });
    On<uint32_t()>(kPerson, 118, [](Fake *, void *) { return Half(gScene.otherId); });

    On<Fake *()>(kTreeSim, 4, [](Fake *, void *) { return &F(kStack); });
    On<int32_t()>(kStack, 10, [](Fake *, void *) { return 3; });
    On<Fake *(int32_t)>(kStack, 9, [](Fake *, void *, int32_t index) {
        if (index != 2) Say("stack frame %d", index);
        return gScene.hasFrame ? &F(kFrame) : nullptr;
    });
    On<int32_t()>(kFrame, 9, [](Fake *, void *) { return 0x1f05; });
    On<int32_t()>(kFrame, 14, [](Fake *, void *) { return 7; });
    On<Fake *()>(kFrame, 20, [](Fake *, void *) { return gScene.hasRunning ? &F(kRunning) : nullptr; });
    On<Fake *(uint32_t)>(kRunning, 23, [](Fake *, void *, uint32_t tree) {
        if ((tree & 0xffff) != 0x1f05) Say("tree %x", tree);
        return gScene.hasTree ? &F(kTree) : nullptr;
    });
    On<uint32_t()>(kRunning, 38, [](Fake *, void *) { return gScene.runningOwnerGuid; });
    On<Fake *(uint32_t)>(kTree, 22, [](Fake *, void *, uint32_t node) {
        if (node != 7) Say("node %u", node);
        return gScene.hasNode ? &F(kNode) : nullptr;
    });
    On<uint32_t()>(kNode, 3, [](Fake *, void *) { return Half(gScene.opcode); });

    On<Fake *()>(kPersonModel, 16, [](Fake *, void *) { return gScene.hasOutfit ? &F(kOutfit) : nullptr; });
    On<nTSCASCore::ResourceKeyVector *(uint32_t, uint32_t)>(kOutfit, 42, [](Fake *, void *, uint32_t parts, uint32_t category) -> nTSCASCore::ResourceKeyVector * {
        Say("parts %x of %x", parts, category);
        if (parts == 0x10 && gScene.hasBottom) return gParts[0];
        return parts == 8 && gScene.hasBody ? gParts[1] : nullptr;
    });
    for (unsigned id : {kSkinA, kSkinB}) On<uint32_t()>(id, 8, [](Fake *self, void *) { return gScene.shoes[self - &F(kSkinA)]; });
}

inline void AnswerWorld()
{
    using nTSWorld::TerrainList;
    On<Fake *()>(kWorld, 35, [](Fake *, void *) { return &F(kTerrain); });
    On<const char **(const char **)>(kWorld, 40, [](Fake *, void *, const char **name) { return *name = gScene.emptyName, name; });
    On<const char **(const char **, const nTSWorld::WorldTile *)>(
        kWorld, 43, [](Fake *, void *, const char **name, const nTSWorld::WorldTile *tile) {
            const auto *const at = reinterpret_cast<const int32_t *>(tile);
            Say("floor at %d %d %d %d", at[0], at[1], at[2], int8_t(at[3]));
            return *name = gScene.floorName, name;
        });
    On<Fake *()>(kWorld, 100, [](Fake *, void *) { return &F(kOutside); });
    On<uint32_t(const float *)>(kOutside, 13, [](Fake *, void *, const float *place) {
        Say("snow at %s", Vector(place).c_str());
        return Bool(gScene.snowed);
    });
    On<void(uint32_t, cIGZString *)>(kTerrain, 19, [](Fake *, void *, uint32_t layer, cIGZString *name) {
        Say("layer %u", layer & 0xff);
        name->FromChar(gScene.layerName);
    });
    On<void(const int32_t *, TerrainList<uint8_t> *)>(kTerrain, 33, [](Fake *, void *, const int32_t *tile, TerrainList<uint8_t> *layers) {
        Say("layers at %d %d", tile[0], tile[1]);
        for (unsigned i = 0; i < gScene.layers; ++i) layers->push_back(uint8_t(0x90 + i));
    });
    On<void(cIGZString *)>(kTerrain, 40, [](Fake *, void *, cIGZString *name) { name->FromChar(gScene.baseName); });
    On<Fake *(const char *)>(kCatalog, 50, [](Fake *, void *, const char *name) {
        Say("paint [%s]", name);
        return gScene.hasPaint ? &F(kPaint) : nullptr;
    });
    On<const char *()>(kPaint, 5, [](Fake *, void *) { return gScene.paintSuffix; });
    for (unsigned id : {kModel, kRootNode})
        On<float *(float *)>(id, 54, [](Fake *self, void *, float *transform) {
            for (unsigned i = 0; i < 7; ++i) transform[i] = i < 3 ? gScene.translation[i] : 0.0f;
            if (self == &F(kModel)) transform[0] += 1.0f;
            return transform;
        });
}

inline void BuildFakes()
{
    static const char *const kNames[] = {
        "framework", "resources", "persist", "resource", "message server", "sound system", "sound library", "sound manager", "esper",
        "scene system", "globals", "simulator", "objects", "definitions", "catalog", "paint",
        "object", "sim", "container", "handled object", "other object",
        "object info", "sim info", "container info", "handled info", "other info",
        "object sounds", "sim sounds", "container sounds", "handled sounds", "other sounds",
        "person", "tree sim", "stack", "frame", "running", "tree", "node",
        "world", "terrain", "outside", "model", "root node", "person model", "outfit", "skin a", "skin b", "message",
    };
    static_assert(std::size(kNames) == kFakes);
    static const int32_t kBaseTable[] = {0, 4};
    static void *const kUnknownVT[] = {nullptr, reinterpret_cast<void *>(&AddRefBase), reinterpret_cast<void *>(&ReleaseBase)};
    for (unsigned id = 0; id < kFakes; ++id) {
        Fake &fake = F(id);
        fake.vt = fake.table;
        fake.baseTable = kBaseTable;
        fake.unknownVt = kUnknownVT;
        fake.refs = 0;
        fake.name = kNames[id];
        fake.number = id >= kObject && id < kPerson ? (id - kObject) % kObjectCount : 0;
        FillUnasked(fake.table, std::make_index_sequence<kSlots>());
        fake.table[1] = reinterpret_cast<void *>(&AddRef);
        fake.table[2] = reinterpret_cast<void *>(&Release);
    }
    AnswerServices();
    AnswerSoundManager();
    AnswerObjects();
    AnswerPerson();
    AnswerWorld();
}

// ---- what is stood in for: functions with tests of their own ----

inline bool __cdecl StandTileClaimsObject(const float *point, SString *surface)
{
    Say("tile claims object at %s", Vector(point).c_str());
    if (gScene.claimed) reinterpret_cast<cRZString *>(surface)->mString = gScene.claimedSurface;
    return gScene.claimed;
}
inline nTSWorld::WorldPoint *__cdecl StandLevelOfGround(nTSWorld::WorldPoint *out, const float *in)
{
    *out = {in[0], in[1], gScene.level};
    return out;
}
inline void *__cdecl StandFindNode(const char *name, void *node, int32_t skipFlag)
{
    Say("node %s of the model %u, not %d", name, node == &F(kModel), skipFlag);
    return gScene.hasRootNode ? &F(kRootNode) : nullptr;
}
inline cTSString *__fastcall StandString(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                         uint32_t type)
{
    table &= 0xffff, entry &= 0xffff;
    Say("string %x %u of %08x %u %08x", table, entry, group, flags & 0xff, type);
    self->ConstructEmpty();
    self->mString.FromChar(gScene.strings[group - kSoundsGroup][entry % 4].c_str());
    return self;
}

// The cells and the code the world stands in for, for a test's length.
struct World {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    musicfx::GameHeap heap;
    musicfx::VtablePatch report{cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogReport)};
    vtpair::MirrorSlots ourReport{cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2}};
    shape::StandIn claims{0x7e5170, &worldheights::TileClaimsObject, &StandTileClaimsObject};
    shape::StandIn level{0x7ddd90, &worldheights::WithLevelOfGround, &StandLevelOfGround};
    shape::StandIn node{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNode};
    shape::StandIn string{0x1d0df0,
                          static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                          &StandString};
    nTSCASCore::ResourceKeyVector bottom{kPartKeys, kPartKeys + 1}, body{kPartKeys, kPartKeys + 2};

    World()
    {
        for (uint32_t cell : {0x10c9378u, 0x10f5194u, 0x10cc458u, 0x10cc45cu, 0x10cc648u, svcfx::kAppCell, svcfx::kPersistCell,
                              cTSAudioEvent::kPool, cTSAudioEvent::kPool + 4, cTSAudioEvent::kPool + 8, cTSAudioEvent::kPoolLock})
            globals.SetWord(cell, 0);
        SetNames(globals);
        gParts[0] = &bottom, gParts[1] = &body;
    }

    // A side starts: the fakes as new, the caches empty.
    void Start(const Scene &scene)
    {
        gScene = scene;
        gLog.clear();
        BuildFakes();
        musicfx::BuildPool();
        for (auto &[name, answer] : gSets)
            if (answer.set) answer.set->mRefCount = 1;
        *GameAddress<void *>(0x10c9378) = &F(kFramework);
        *GameAddress<void *>(0x10cc458) = nullptr;
        *GameAddress<void *>(0x10cc45c) = scene.hasWorld ? &F(kWorld) : nullptr;
        *GameAddress<void *>(0x10cc648) = &F(kSoundManager);
        *GameAddress<void *>(svcfx::kAppCell) = &F(kGlobals);
        *GameAddress<void *>(svcfx::kPersistCell) = nullptr;
    }
    // A side ends: the references that were not given back.
    static void End()
    {
        for (const Fake &fake : gFakes)
            if (fake.refs) Say("%s: %d references", fake.name, fake.refs);
        for (const auto &[name, answer] : gSets)
            if (answer.set && answer.set->mRefCount != 1) Say("set %s: %u references", name.c_str(), answer.set->mRefCount);
    }
};

// Runs `run(ours, rng)` on both sides of the same scene and compares the logs.
template <class Run> bool Compare(difftest::Context &ctx, World &world, const char *what, uint32_t seed, const Scene &scene, Run &&run)
{
    std::string logs[2];
    for (const bool ours : {false, true}) {
        ctx.Mark((std::string(what) + " seed " + std::to_string(seed) + (ours ? ": ours" : ": the original")).c_str());
        world.Start(scene);
        std::mt19937 rng(seed ^ 0x5eed);
        run(ours, rng);
        World::End();
        logs[ours] = gLog;
    }
    ++ctx.cases;
    if (logs[0] == logs[1]) return true;
    size_t at = 0;
    while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
    at = at ? logs[0].rfind('\n', at - 1) + 1 : 0;
    const auto line = [&](const std::string &log) { return at < log.size() ? log.substr(at, log.find('\n', at) - at) : std::string("(end)"); };
    ctx.Fail("%s seed %u: original [%.300s] | ours [%.300s]", what, seed, line(logs[0]).c_str(), line(logs[1]).c_str());
    return false;
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, a...);
}
// A slot that answers in al.
template <class... A> bool Ask(void *face, unsigned slot, A... a) { return uint8_t(Slot<uint32_t>(face, slot, a...)) != 0; }

inline void *At(void *object, uint32_t offset) { return static_cast<uint8_t *>(object) + offset; }

// The object's table at `offset` is the class's.
inline void SayTable(const char *name, const void *object, uint32_t offset, bool ours, uint32_t gameTable)
{
    const bool right = vtpair::IsTableOf(shape::Word(object, offset), ours ? vtpair::Side::Ours : vtpair::Side::Original, gameTable);
    Say("%s +%x: %s", name, offset, right ? "its table" : "ANOTHER TABLE");
}

} // namespace eventworld
