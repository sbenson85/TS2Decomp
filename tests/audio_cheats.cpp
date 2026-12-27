// The audio director's two cheat commands (src/audio/cTSAudioCheats.h): `aev` (cTSAudioEventCheat) and `eh`
// (cTSAudioEventHandlerCheat).
//
// Method: the original's slot runs on a command with the game's vtable, ours is called through our own vtable. Everything
// the commands call is a recording fake (drawfx): the arguments, the globals, the object table, the selected Sim, the object,
// the event the COM object makes, the message face it answers and the message server. The getters of the sound service and of the
// COM object, and FixedToPosition (0x7dcc00, tests/world_tile_ground.cpp: it needs a world), are stood in for on both sides;
// the listener's and the message server's getters read their cells. The `eh` cheat's message is a real cRZMessage2Standard: the server's fake logs what it holds.
//
// Compared: every call with its arguments (texts, ids, floats bit for bit, person data words) and all references, with the
// counts left at the end.
//
// Narrowing: 0x20fb21 and 0x20fb27 (the descriptions; each only loads its text, before the ret at 0x20fb26 and 0x20fb2c):
// that there is one and that the help is it, not its words; ours are other sentences (DEVIATION(prose)).
#include "code_patch.h"
#include "difftest.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "audio/cTSAudioCheats.h"
#include "audio/cTSAudioEvent.h"
#include "gz/cArguments.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldTileMath.h"

#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

extern "C" const OwnedVTable ts2_cTSAudioEventCheat_vftable;
extern "C" const OwnedVTable ts2_cTSAudioEventHandlerCheat_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSAudioEventCheat_vftable=??_7cTSAudioEventCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSAudioEventHandlerCheat_vftable=??_7cTSAudioEventHandlerCheat@@6B@")

namespace {

using drawfx::Fake;
using drawfx::Note;
using drawfx::Ptr;
using drawfx::Ret;

const vtpair::Entry kVtPairs[] = {
    {"cTSAudioEventCheat", cTSAudioEventCheat::kVTable, []() -> const void * { return &ts2_cTSAudioEventCheat_vftable; }},
    {"cTSAudioEventHandlerCheat", cTSAudioEventHandlerCheat::kVTable,
     []() -> const void * { return &ts2_cTSAudioEventHandlerCheat_vftable; }},
};
REGISTER_VT_PAIRS(kVtPairs);

FAKE_IFACE(kArguments, 8, {4, "Argument", "u"}, {7, "Count", ""});
FAKE_IFACE(kGlobals, 27, {26, "GetObjectTable", ""});
FAKE_IFACE(kObjectTable, 40, {29, "FindObject", "u"}, {39, "GetSelectedPerson", ""});
FAKE_IFACE(kPerson, 11, {8, "GetSimObject", ""}, {10, "GetPersonData", "uu"});
FAKE_IFACE(kObject, 132, {33, "GetFixedPosition", ""}, {36, "GetCategory", ""}, {47, "GetObjectId", ""}, {131, "GetOwnerId", ""});
FAKE_IFACE(kListener, 7, {6, "GetPrimary", "a", Ret::Byte});
FAKE_IFACE(kCom, 4, {3, "GetClassObject", "uua", Ret::Byte});
FAKE_IFACE(kEvent, 22, {5, "SetEventId", "u"}, {12, "SetUint32", "uu"}, {15, "SetSint32", "uu"}, {18, "SetVector3", "uF3"},
           {21, "SetText", "uS"});
FAKE_IFACE(kMessage, 6, {5, "SetType", "u"});
FAKE_IFACE(kServer, 5, {3, "MessageSend", "a", Ret::Byte}, {4, "MessagePost", "ab", Ret::Byte});

constexpr uint32_t kGlobalsCell = 0x10cc288, kListenerCell = 0x10cc644, kServerCell = 0x10f519c;
constexpr uint32_t kPersonIid = 0x5a69d3d5, kMessageIid = 0xa52294b4;

struct World {
    Fake arguments, globals, objects, selected, person, object, listener, com, event, message, server;
    std::string argument[3];
    uint32_t count, personData[0x60];
    int32_t position[3];
    float listenerAt[3];
    bool soundService, makesEvent;
};
World gW;

void *__cdecl StandSoundProbe()
{
    Note("GetCachedSoundProbe", 0u);
    return gW.soundService ? &gW : nullptr;
}
// 0x7dcc00: a place made from the object's, and the level.
float *__cdecl StandFixedToPosition(float *out, const int32_t *fixed, int32_t level)
{
    Note("FixedToPosition", {uint32_t(fixed[0]), uint32_t(fixed[1]), uint32_t(fixed[2]), uint32_t(level)});
    for (unsigned i = 0; i < 3; ++i) out[i] = static_cast<float>(fixed[i]) / 65536.0f;
    return out;
}
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gW.com); }
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
int __cdecl GameAtoi(const char *text) { return std::atoi(text); } // the image's runtime is not initialised here

struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtoi{0x830972u, shape::CodeOf(&GameAtoi)};
    shape::StandIn sound{0x9c5b7e, &GetCachedSoundProbe, &StandSoundProbe};
    shape::StandIn place{0x7dcc00, &worldmath::FixedToPosition, &StandFixedToPosition};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
};

// The world of a seed: what is there, and what each thing answers.
void Build(drawfx::Cells &cells, uint32_t seed)
{
    std::mt19937 rng(seed * 7919 + 5);
    const auto chance = [&](unsigned percent) { return rng() % 100 < percent; };
    gW.soundService = chance(95);
    gW.makesEvent = chance(92);
    static const char *const kIds[] = {"0", "7", "-3", "x", "40000", "2147483647", "", "12abc"};
    gW.argument[0] = "aev";
    gW.argument[1] = chance(20) ? "" : chance(50) ? "phone_ring" : "a name that is longer than fifteen";
    gW.argument[2] = kIds[rng() % 8];
    gW.count = chance(10) ? rng() % 2 : 2 + rng() % 3;

    gW.arguments.Reset<kArguments>(1);
    gW.arguments.Returns(7, gW.count);
    gW.arguments.On(4, [](Fake &, const uint32_t *a) { return a[0] < 3 ? drawfx::P(gW.argument[a[0]].c_str()) : 0u; });
    gW.globals.Reset<kGlobals>(2);
    gW.globals.Returns(26, &gW.objects);
    gW.objects.Reset<kObjectTable>(3);
    gW.objects.Returns(39, chance(80) ? &gW.selected : nullptr);
    gW.objects.Returns(29, chance(80) ? &gW.object : nullptr);
    gW.selected.Reset<kPerson>(4);
    gW.selected.Returns(8, chance(85) ? &gW.object : nullptr);
    gW.person.Reset<kPerson>(5);
    for (uint32_t &word : gW.personData) word = rng();
    gW.person.On(10, [](Fake &, const uint32_t *a) { return a[0] < 0x60 ? gW.personData[a[0]] : 0u; });
    gW.object.Reset<kObject>(6);
    for (int32_t &word : gW.position) word = static_cast<int32_t>(rng() % 0x400000) - 0x1000;
    gW.object.Returns(33, gW.position);
    gW.object.Returns(36, chance(50) ? rng() % 6 : rng()); // a level: the low half, signed
    gW.object.Returns(47, rng());
    gW.object.Returns(131, rng());
    if (chance(60)) gW.object.AddFace(kPersonIid, gW.person);
    gW.listener.Reset<kListener>(7);
    for (float &x : gW.listenerAt) x = static_cast<float>(rng() % 4000) / 16.0f - 40.0f;
    gW.listener.On(6, [](Fake &, const uint32_t *a) {
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gW.listenerAt, sizeof gW.listenerAt);
        return 1u;
    });
    gW.com.Reset<kCom>(8);
    gW.com.On(3, [](Fake &, const uint32_t *a) {
        if (!gW.makesEvent) return 0u;
        ++gW.event.refs;
        GiveOut(a[2], gW.event);
        return 1u;
    });
    gW.event.Reset<kEvent>(9);
    gW.event.AddFace(kMessageIid, gW.message);
    gW.message.Reset<kMessage>(10);
    gW.server.Reset<kServer>(11);
    gW.server.On(3, [](Fake &, const uint32_t *a) {
        auto *const sent = reinterpret_cast<cRZMessage2Standard *>(uintptr_t(a[0]));
        Note("sent", {sent->GetType(), Ptr(sent->GetVoid1()), sent->AddRef()});
        sent->Release();
        return 1u;
    });
    gW.server.Returns(4, rng() % 2);

    cells.Set(kGlobalsCell, chance(95) ? &gW.globals : nullptr);
    cells.Set(kListenerCell, &gW.listener);
    cells.Set(kServerCell, &gW.server);
}

// The command's slot 4 on the original's side and on ours, from the seed's world.
template <class Cheat> void Execute(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t cases, uint32_t posts)
{
    const Stands stands;
    uint32_t posted = 0, sent = 0;
    const auto side = [&](uint32_t seed, bool ours) {
        drawfx::Cells cells;
        Cheat cheat;
        return drawfx::Side([&] { Build(cells, seed); },
                            [&] {
                                auto *const arguments = reinterpret_cast<nGZCommandParser::cIArguments *>(&gW.arguments);
                                nGZCommandParser::cICommand *const command = &cheat;
                                if (ours) {
                                    command->Execute(arguments);
                                } else {
                                    const uint32_t table = drawfx::P(GameAddress<void>(Cheat::kVTable));
                                    std::memcpy(static_cast<void *>(&cheat), &table, sizeof table);
                                    ctx.Original<void(__thiscall *)(void *, void *)>(rva)(&cheat, arguments);
                                }
                                for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
                            });
    };
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        const auto original = side(seed, false);
        const auto replaced = side(seed, true);
        ++ctx.cases;
        for (const drawfx::Call &call : original.first) {
            if (call.object != gW.server.id || call.iface != &kServer) continue;
            posted += call.slot == 4;
            sent += call.slot == 3;
        }
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        if (!drawfx::Same(ctx, original.first, replaced.first, name, seed, replaced.second)) return;
    }
    fuzz::RequireOccurred(ctx, posts ? "a message posted" : "a message sent", posts ? posted : sent);
}

} // namespace

DIFF_TEST(AudioCheats_EventExecute, 0x20fb2d) { Execute<cTSAudioEventCheat>(ctx, "aev", 0x20fb2d, 2000, 1); }

DIFF_TEST(AudioCheats_EventHandlerExecute, 0x20fe27) { Execute<cTSAudioEventHandlerCheat>(ctx, "eh", 0x20fe27, 20, 0); }

// The names, and the descriptions with the help that gives them.
template <class Cheat> void Texts(difftest::Context &ctx, uint32_t nameRva, uint32_t descriptionRva)
{
    using Text = const char *(__thiscall *)(void *);
    Cheat *const cheat = new Cheat;
    cheat->AddRef();
    nGZCommandParser::cICommand *const command = cheat;
    ++ctx.cases;
    const char *const name = ctx.Original<Text>(nameRva)(cheat);
    if (std::strcmp(name, command->GetName()) != 0) ctx.Fail("name: original %s, ours %s", name, command->GetName());
    const char *const original = ctx.Original<Text>(descriptionRva)(cheat);
    const char *const ours = cheat->GetDescription();
    if (!original || !original[0] || !ours || !ours[0]) ctx.Fail("%s: a side has no description", name);
    else if (command->GetHelp(0) != ours) ctx.Fail("%s: the help is not the description", name);
    if (command->Release() != 0) ctx.Fail("%s: the last reference did not delete the command", name);
}

DIFF_TEST(AudioCheats_EventTexts, 0x20fead)
{
    Texts<cTSAudioEventCheat>(ctx, 0x20fead, 0x20fb21);
    Texts<cTSAudioEventHandlerCheat>(ctx, 0x20feb3, 0x20fb27);
}
