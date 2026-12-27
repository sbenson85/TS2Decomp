// Differential tests of the scene graph's five small shader parts (lane 261226h; src/sg/ShaderControllers.h), in the
// world of tests/sg_shader_attr_fx.h with this file's own script (the shared one calls Init with random pointers). The
// extras:
//   - the context's viewer (+0xc) is null or a fake whose slot 118 answers one of two nodes or null, and the item's node
//     record names one of the two or null;
//   - Init's caps answer a device whose slot 19 is the state fake; the state's slot 29 notes the command, the two flags
//     and answers from a random bit mask;
//   - the item's holder table is 32 lights: slot 42 answers five floats or two bytes, slot 50 fills eight floats; some
//     holders are null (for the radiance part, the one that checks);
//   - the message server's cache (0x10f519c) holds a fake that hands out a message fake or none;
//   - cRZStd's report slot (0x1bfb92) is a stand-in noting line, file, group, level and text.
// Each side's parts come from its own factory and are driven through their own vtables.
//
// Left out, as the original reads outside its data there: Apply of the radiance part for light type 0 (the nibble
// before the first, 0xabecf4), and of the light state part for a null holder (0xabf399 / 0xabf416 read it unchecked;
// the lights the item's key counts all have holders).
//
// RVAs these tests reach (status entries cite them): the factories 0xac3120, 0xac3160, 0xac3180, 0xac3220, 0xac3310;
// the constructors 0xabd750, 0xabd7b0, 0xabd7e0, 0xabd950, 0xabde30; the destructors 0xabe1f0, 0xabe210, 0xabe220,
// 0xabe2b0, 0xabe320 and the deleting ones 0xabe8d0, 0xabe910, 0xabe930, 0xabe990, 0xabea80; Init 0xac3c40, 0xac3d80,
// 0xac45c0; the flags 0xac2af0, 0xac2bb0; Apply 0xabecd0, 0xabf280, 0xabf340, 0xabf690, 0xac15d0; PrepareDevice
// 0xac18a0; the setters 0xac62d0, 0xac6300, 0xac6320; HashParams 0xac3510, 0xac3620, 0x3a5770; EqualParams 0xac5230,
// 0xac54b0, 0x3a5930.
#include "sg_shader_attr_fx.h"

#include "code_patch.h"
#include "fuzz_helpers.h"
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "sg/ShaderControllers.h"
#include "vt_pairs.h"

#include <cstdarg>
#include <string>

// Our five compiler tables, paired with the game's.
extern "C" const uint8_t ts2_cApplyColorScalarRadiance_vftable;
extern "C" const uint8_t ts2_cApplyForceDepthTestFailCondition_vftable;
extern "C" const uint8_t ts2_cApplyNonStandardLightState_vftable;
extern "C" const uint8_t ts2_cApplyStencilStateForOverlappingReflections_vftable;
extern "C" const uint8_t ts2_cShaderControllerNotify_vftable;
#pragma comment(linker, "/alternatename:_ts2_cApplyColorScalarRadiance_vftable=??_7cApplyColorScalarRadiance@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cApplyForceDepthTestFailCondition_vftable=??_7cApplyForceDepthTestFailCondition@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cApplyNonStandardLightState_vftable=??_7cApplyNonStandardLightState@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cApplyStencilStateForOverlappingReflections_vftable=??_7cApplyStencilStateForOverlappingReflections@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cShaderControllerNotify_vftable=??_7cShaderControllerNotify@nGZSceneGraph@@6B@")
namespace {
const vtpair::Entry kControllerPairs[] = {
    {"cApplyColorScalarRadiance", 0xe76f78,
     [] { return static_cast<const void *>(&ts2_cApplyColorScalarRadiance_vftable); }},
    {"cApplyForceDepthTestFailCondition", 0xe76cf8,
     [] { return static_cast<const void *>(&ts2_cApplyForceDepthTestFailCondition_vftable); }},
    {"cApplyNonStandardLightState", 0xe77054,
     [] { return static_cast<const void *>(&ts2_cApplyNonStandardLightState_vftable); }},
    {"cApplyStencilStateForOverlappingReflections", 0xe76dd0,
     [] { return static_cast<const void *>(&ts2_cApplyStencilStateForOverlappingReflections_vftable); }},
    {"cShaderControllerNotify", 0xe77960,
     [] { return static_cast<const void *>(&ts2_cShaderControllerNotify_vftable); }},
};
REGISTER_VT_PAIRS(kControllerPairs);
} // namespace

namespace {

struct Fake {
    void **vt;
};
template <class F> void *Code(F *f) { return reinterpret_cast<void *>(f); }

void NoteText(uint32_t tag, const std::string &text)
{
    gLog.push_back(tag);
    gLog.push_back(static_cast<uint32_t>(text.size()));
    for (const char c : text) gLog.push_back(static_cast<uint8_t>(c));
    gLog.push_back(0xeeeeeeee);
}

int32_t __cdecl StandReport(cRZStd *self, const char *group, int32_t level, const char *text, ...)
{
    Note({0x77, self->mLine, static_cast<uint32_t>(level), self->mFlags});
    NoteText(0x78, std::string(self->mFile) + "|" + group + "|" + text);
    return 0;
}

void __fastcall Trap(Fake *, void *) { Note({0xdeab}); }

// ---- the viewer and the nodes ----
Fake gNodes[2];
void *gViewerVTable[125];
Fake gViewer{gViewerVTable};
void *gBound;
void *gDrawnNode;
void *__fastcall ViewerGetBound(Fake *, void *)
{
    Note({118});
    return gBound;
}

// ---- Init's caps, the device, the state's validation ----
void *gCapsVTable[24], *gDeviceVTable[40];
Fake gCaps{gCapsVTable}, gDevice{gDeviceVTable};
uint32_t gSupported; // a bit per question, from the lowest
void *__fastcall CapsGetDevice(Fake *, void *)
{
    Note({0x80});
    return &gDevice;
}
void *__fastcall DeviceGetState(Fake *, void *)
{
    Note({0x81});
    return &gState;
}
// A command as StateApplyCommand notes it, without its padding: the states built here start with one byte field (three in
// the stencil operations) and the original writes only those bytes of the word (0xabf2de, 0xabf6e0, 0xabf72a, 0xabf774).
void __fastcall ApplyWithoutPadding(State *self, void *, uint32_t command)
{
    const auto *const p = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(command));
    uint16_t size;
    std::memcpy(&size, p + 6, 2);
    uint32_t words[16] = {};
    std::memcpy(words, p, size < sizeof words ? size : sizeof words);
    switch (p[4]) {
    case 4: case 5: case 0x15: case 0x16: case 0x17: words[2] &= 0xff; break; // cull, fill, depth, stencil, its function
    case 0x18: words[2] &= 0xffffff; break;                                  // the stencil operations
    }
    StateApplyCommand(self, nullptr, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(words)));
}
// True answers have rubbish above al, as the callers test al only.
uint32_t __fastcall StateValidate(State *self, void *, uint32_t command, uint32_t hardware, uint32_t report)
{
    Note({29, hardware & 0xff, report & 0xff});
    ApplyWithoutPadding(self, nullptr, command);
    const bool supported = gSupported & 1;
    gSupported >>= 1;
    return supported ? 0x5501u : 0x5500u;
}

// ---- the lights ----
void *gLightVTable[60];
struct Light {
    void **vt;
    float floats[8];
};
Light gLights[32];
Light *gLightWords[32];
Light **gHolders[32];
bool gHasNullHolder;
void *__fastcall LightFields(Light *self, void *)
{
    Note({42, uint32_t(self - gLights)});
    return self->floats;
}
void __fastcall LightGetParams(Light *self, void *, float *out, const void *item)
{
    Note({50, uint32_t(self - gLights), uint32_t(item == gItem)});
    std::memcpy(out, self->floats, sizeof self->floats);
}

// ---- the message server and its message ----
constexpr uint32_t kMessageServerCache = 0x10f519c;
void *gServerVTable[16], *gMessageVTable[40];
Fake gServer{gServerVTable}, gMessage{gMessageVTable};
uint32_t __fastcall ServerAddRef(Fake *, void *)
{
    Note({0xa1});
    return 5;
}
uint32_t __fastcall ServerRelease(Fake *, void *)
{
    Note({0xa2});
    return 5;
}
bool __fastcall ServerPost(Fake *, void *, void *message, uint32_t urgent)
{
    Note({0xa4, uint32_t(message == &gMessage), urgent & 0xff});
    return true;
}
bool __fastcall ServerCreate(Fake *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Note({0xad, clsid, iid, uint32_t(*out == nullptr)});
    *out = &gMessage;
    return true;
}
uint32_t __fastcall MessageRelease(Fake *, void *)
{
    Note({0xb2});
    return 0;
}
void __fastcall MessageSetType(Fake *, void *, uint32_t type) { Note({0xb5, type}); }
void __fastcall MessageSetString(Fake *, void *, cIGZString *text)
{
    NoteText(0xbe, text ? text->ToChar() : "<null>");
}

template <size_t N> void Fill(void *(&table)[N])
{
    for (void *&slot : table) slot = Code(&Trap);
}

void ControllersWorld(std::mt19937 &rng)
{
    gStateVTable[12] = Code(&ApplyWithoutPadding);
    gStateVTable[29] = Code(&StateValidate);
    gSupported = rng() % 2 ? 0xffffffffu : rng();
    Fill(gViewerVTable);
    gViewerVTable[118] = Code(&ViewerGetBound);
    Fake *const nodes[] = {&gNodes[0], &gNodes[1], nullptr};
    gBound = nodes[rng() % 3];
    gDrawnNode = rng() % 6 ? nodes[rng() % 2] : nullptr;
    void **const record = &gDrawnNode;
    std::memcpy(gItem + 0x2c, &record, 4);
    Fake *const viewer = rng() % 6 ? &gViewer : nullptr;
    std::memcpy(gContext + 0xc, &viewer, 4);
    Fill(gCapsVTable);
    gCapsVTable[3] = Code(&CapsGetDevice);
    Fill(gDeviceVTable);
    gDeviceVTable[19] = Code(&DeviceGetState);
    Fill(gLightVTable);
    gLightVTable[42] = Code(&LightFields);
    gLightVTable[50] = Code(&LightGetParams);
    gHasNullHolder = rng() % 2 != 0;
    for (int i = 0; i < 32; ++i) {
        gLights[i].vt = gLightVTable;
        for (float &f : gLights[i].floats) f = rng() % 3 ? static_cast<float>(rng() % 4096) / 16.0f : PickFloat(rng);
        gLightWords[i] = &gLights[i];
        gHolders[i] = gHasNullHolder && rng() % 3 == 0 ? nullptr : &gLightWords[i];
    }
    Light ***const holders = gHolders;
    std::memcpy(gItem + 0x3c, &holders, 4);
    Fill(gServerVTable);
    gServerVTable[1] = Code(&ServerAddRef);
    gServerVTable[2] = Code(&ServerRelease);
    gServerVTable[4] = Code(&ServerPost);
    gServerVTable[13] = Code(&ServerCreate);
    Fill(gMessageVTable);
    gMessageVTable[2] = Code(&MessageRelease);
    gMessageVTable[5] = Code(&MessageSetType);
    gMessageVTable[30] = Code(&MessageSetString);
}

// The world for a test: the extras, the managers in their caches, the report stand-in on both sides' tables.
struct World {
    void **materials, **messages;
    void *savedMaterials, *savedMessages;
    shape::CodePatch report;
    vtpair::MirrorSlots ourReport;
    explicit World(difftest::Context &ctx)
        : materials(ctx.image.At<void *>(0x10f8fcc)), messages(ctx.image.At<void *>(kMessageServerCache)),
          savedMaterials(*materials), savedMessages(*messages),
          report(0x1bfb92, reinterpret_cast<const void *>(&StandReport)),
          ourReport(cRZStd::kVTable, ctx.image.At<void *>(cRZStd::kVTable), {2})
    {
        gImageBase = ctx.image.Base();
        gWorldExtra = &ControllersWorld;
        *materials = &gManager;
        *messages = &gServer;
    }
    ~World()
    {
        *materials = savedMaterials;
        *messages = savedMessages;
        gWorldExtra = nullptr;
    }
};

// ---- the classes ----
constexpr uint32_t kNoLight = 13;

float NextScale(std::mt19937 &rng)
{
    // Neighbours around the 32 steps EqualParams allows, now and then across zero.
    static const uint32_t bases[] = {0x3f800000, 0, 0x80000000, 0xbf000000, 0x40400000};
    if (rng() % 3 == 0) return PickFloat(rng);
    const uint32_t bits = bases[rng() % 5] + rng() % 3 * 31 + rng() % 3;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
void SetRadiance(void *p, std::mt19937 &rng)
{
    const float scale[3] = {NextScale(rng), NextScale(rng), NextScale(rng)};
    static const uint32_t types[] = {1, 2, 3, 3, 0, kNoLight};
    Slot<void>(p, 14, types[rng() % 6], static_cast<uint32_t>(rng() % 4), scale);
}
void SetFailCondition(void *p, std::mt19937 &rng)
{
    static const int32_t elses[] = {-1, 0, 1, 3, 7, 0x103, -2};
    if (rng() % 2)
        Slot<void>(p, 14, static_cast<uint32_t>(rng() % 5 ? 1 : rng() % 3));
    else
        Slot<void>(p, 15, elses[rng() % 7]);
}
void SetLight(void *p, std::mt19937 &rng)
{
    static const uint32_t types[] = {4, 5, 5, 5, 6, 6, 6, 7, 1, kNoLight, 0};
    Slot<void>(p, 14, types[rng() % 11], static_cast<uint32_t>(rng() % 5));
}
void SetNothing(void *, std::mt19937 &) {}
void SetText(void *p, std::mt19937 &rng)
{
    static const char *const texts[] = {"", "tv", "TV", "tv2", "a channel with a name longer than fifteen characters"};
    Slot<void>(p, 14, texts[rng() % 5]);
}

template <class T> Leaf MakeLeaf(const char *name, uint32_t vtable, uint32_t factory, uint32_t ctor, uint32_t dtor,
                                 std::vector<std::pair<unsigned, uint32_t>> bodies, void (*set)(void *, std::mt19937 &))
{
    return {name, vtable, factory, ctor, dtor, bodies.back().first - 2, std::move(bodies),
            reinterpret_cast<Factory>(&T::Create), sizeof(T), set, 0xffffffffu, [](void *p) { new (p) T; },
            [](void *p) { static_cast<T *>(p)->T::~T(); }};
}
// Each class's own and folded bodies, from the destructor's slot d to EqualParams at d + 2.
const std::vector<Leaf> &Leaves()
{
    static const std::vector<Leaf> leaves = {
        MakeLeaf<cApplyColorScalarRadiance>("cApplyColorScalarRadiance", 0xe76f78, 0xac3120, 0xabd750, 0xabe1f0,
                                            {{10, 0xac2af0}, {11, 0xabecd0}, {14, 0xac62d0}, {15, 0xabe8d0},
                                             {16, 0xac3510}, {17, 0xac5230}}, &SetRadiance),
        MakeLeaf<cApplyForceDepthTestFailCondition>("cApplyForceDepthTestFailCondition", 0xe76cf8, 0xac3160, 0xabd7b0,
                                                    0xabe210, {{8, 0xac3c40}, {11, 0xabf280}, {16, 0xabe910},
                                                    {17, 0x3a5770}, {18, 0x3a5930}}, &SetFailCondition),
        MakeLeaf<cApplyNonStandardLightState>("cApplyNonStandardLightState", 0xe77054, 0xac3180, 0xabd7e0, 0xabe220,
                                              {{8, 0xac3d80}, {11, 0xabf340}, {12, 0xac18a0}, {14, 0xac6300},
                                               {15, 0xabe930}, {16, 0x3a5770}, {17, 0x3a5930}}, &SetLight),
        MakeLeaf<cApplyStencilStateForOverlappingReflections>("cApplyStencilStateForOverlappingReflections", 0xe76dd0,
                                                              0xac3220, 0xabd950, 0xabe2b0, {{8, 0xac45c0},
                                                              {11, 0xabf690}, {14, 0xabe990}, {15, 0x6c6b0},
                                                              {16, 0x148260}}, &SetNothing),
        MakeLeaf<cShaderControllerNotify>("cShaderControllerNotify", 0xe77960, 0xac3310, 0xabde30, 0xabe320,
                                          {{10, 0xac2bb0}, {11, 0xac15d0}, {14, 0xac6320}, {15, 0xabea80},
                                           {16, 0xac3620}, {17, 0xac54b0}}, &SetText),
    };
    return leaves;
}
enum { kRadiance, kFailCondition, kLightState, kStencil, kNotify };

uint32_t Word(const void *p, size_t at)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + at, 4);
    return w;
}

// The part's fields; cShaderControllerNotify's as which server and which text.
void NoteState(const void *p, const Leaf &l, uint32_t tag)
{
    if (&l != &Leaves()[kNotify]) return NoteFields(p, l, tag);
    Note({tag, Word(p, 4), Word(p, 8) & 0xff, Word(p, 0xc), uint32_t(Word(p, 0x10) == uint32_t(uintptr_t(&gServer)))});
    auto *const text = reinterpret_cast<cIGZString *>(uintptr_t(Word(p, 0x14)));
    NoteText(tag, text ? text->ToChar() : "<null>");
}

bool ApplySafe(const void *p, const Leaf &l)
{
    if (&l == &Leaves()[kRadiance]) return Word(p, 0x10) != 0;
    if (&l == &Leaves()[kLightState]) return Word(p, 0x10) != 0 && !gHasNullHolder;
    return true;
}

unsigned gInits[2], gApplies; // Init refused / accepted and Apply calls, both sides

// Init with the caps fake and a random key: the light table's runs (nibbles, not always rising) and the other words.
void NoteInit(void *p, std::mt19937 &rng)
{
    uint32_t key[8];
    for (uint32_t &w : key) w = rng();
    const uint32_t hardware = rng(), report = (rng() & 0xffffff00u) | (rng() % 3 ? 1u + rng() % 255 : 0u);
    const bool r = Slot<bool>(p, 8, static_cast<void *>(&gCaps), static_cast<void *>(key), hardware, report);
    ++gInits[r];
    Note({0x66, uint32_t(r), Slot<uint32_t>(p, 6)});
}

uint32_t PartOf(const void *p, void *const (&parts)[2]) { return p == parts[0] ? 1 : p == parts[1] ? 2 : p ? 3 : 0; }

void Step(void *const (&parts)[2], const Leaf &l, std::mt19937 &rng)
{
    void *const a = parts[0], *const b = parts[rng() % 2];
    switch (rng() % 14) {
    case 0: l.set(a, rng); break;
    case 1: l.set(parts[1], rng); break;
    case 2:
    case 3:
    case 4:
        if (!ApplySafe(a, l)) break;
        Slot<void>(a, 11, static_cast<void *>(gContext), static_cast<void *>(gItem));
        ++gApplies;
        Note({0x61});
        break;
    case 5:
    case 6: NoteInit(a, rng); break;
    case 7: Note({0x60, Slot<uint32_t>(a, 10)}); break;
    case 8:
        Slot<void>(a, 12, static_cast<void *>(&gState), static_cast<void *>(gItem));
        Note({0x62});
        break;
    case 9:
        Slot<void>(a, 9, static_cast<void *>(&gState), static_cast<void *>(gItem));
        Slot<void>(a, 13, static_cast<void *>(gContext));
        Slot<void>(a, 3);
        Note({0x63});
        break;
    case 10:
        Note({0x67, uint32_t(Slot<bool>(a, 7, b)), Slot<uint32_t>(a, l.d + 1), uint32_t(Slot<bool>(a, l.d + 2, b))});
        break;
    case 11: {
        static const uint32_t iids[] = {1, 0x9c544810, 0x2d2df503, 0x0ba655de, 0x4d0817c1, 0x4c168bfe, 0x6df17b79, 0x2c4cc946,
                                        0x0ba655df, 0x4d0817c2, 0x4c168bff, 0x6df17b7a, 0x2c4cc947, 0x12345678};
        for (const uint32_t iid : iids) {
            void *out = nullptr;
            const bool r = Slot<bool>(b, 0, iid, &out);
            Note({0x68, iid, uint32_t(r), PartOf(out, parts), Word(b, 4)});
        }
        break;
    }
    case 12:
        Slot<void>(b, 4, static_cast<uint32_t>(rng() % 3 ? 0 : 1));
        Note({0x69, uint32_t(Slot<bool>(b, 5))});
        break;
    default:
        Note({0x6a, Slot<uint32_t>(b, 1)});
        Note({0x6b, Slot<uint32_t>(b, 2)});
        break;
    }
}

} // namespace

// Every slot of each class on two parts of the side's factory, then pairs of fresh parts one setter call apart
// (EqualParams, HashParams), then the last references.
DIFF_TEST(ShaderControllers_Behaviour, 0xac3120)
{
    World world(ctx);
    const uint32_t offset = fuzz::SeedOffset() * 7919u;
    for (const Leaf &l : Leaves()) {
        gInits[0] = gInits[1] = gApplies = 0;
        CheckSides(ctx, l.name, fuzz::SeedCount(600), [&](bool original, std::mt19937 &rng) {
            rng.discard(offset % 65537);
            BuildWorld(rng);
            const Factory make = original ? ctx.Original<Factory>(l.factory) : l.ours;
            void *const parts[2] = {make(), make()};
            gParts[0] = parts[0], gParts[1] = parts[1], gParts[2] = nullptr;
            if (original && !CheckVTable(ctx, l, parts[0])) return;
            Note({0x40, Slot<uint32_t>(parts[0], 1), Slot<uint32_t>(parts[1], 1)});
            NoteState(parts[0], l, 0x41);
            Note({0x60, Slot<uint32_t>(parts[0], 10), Slot<uint32_t>(parts[0], l.d + 1)});
            for (int k = 0; k < 24; ++k) Step(parts, l, rng);
            NoteState(parts[0], l, 0x42);
            NoteState(parts[1], l, 0x42);
            for (int t = 0; t < 4; ++t) {
                void *const x = make(), *const y = make();
                Slot<uint32_t>(x, 1);
                Slot<uint32_t>(y, 1);
                const unsigned calls = rng() % 3;
                std::mt19937 rx = rng;
                for (unsigned n = 0; n < calls; ++n) l.set(x, rx);
                for (unsigned n = 0; n < calls; ++n) l.set(y, rng);
                if (t % 3) l.set(y, rng);
                Note({0x44, uint32_t(Slot<bool>(x, l.d + 2, y)), uint32_t(Slot<bool>(y, l.d + 2, x)),
                      Slot<uint32_t>(x, l.d + 1), Slot<uint32_t>(y, l.d + 1)});
                for (void *const p : {x, y}) Slot<uint32_t>(p, 2);
            }
            for (void *const p : parts) {
                difftest::FreeRecorder freed;
                uint32_t r = 1;
                for (int n = 0; n < 40 && r != 0; ++n) r = Slot<uint32_t>(p, 2);
                freed.Stop();
                Note({0x43, r, uint32_t(freed.Count()), uint32_t(freed.Freed(p))});
            }
        });
        // The radiance and notify parts have no Init of their own: theirs only accepts.
        const bool checks = l.name != Leaves()[kRadiance].name && l.name != Leaves()[kNotify].name;
        if (checks) fuzz::RequireOccurred(ctx, "Init refused", gInits[0], 100);
        fuzz::RequireOccurred(ctx, "Init accepted", gInits[1], 100);
        fuzz::RequireOccurred(ctx, "Apply ran", gApplies, 100);
    }
}

// 0xac5230 on radiance parts that differ in one component by 0 to 70 float steps (32 are allowed), and in type or index.
DIFF_TEST(ShaderControllers_RadianceEqual, 0xac5230)
{
    World world(ctx);
    const Leaf &l = Leaves()[kRadiance];
    const uint32_t offset = fuzz::SeedOffset() * 7919u;
    CheckSides(ctx, "radiance equal", fuzz::SeedCount(1500), [&](bool original, std::mt19937 &rng) {
        rng.discard(offset % 65537);
        const Factory make = original ? ctx.Original<Factory>(l.factory) : l.ours;
        void *const x = make(), *const y = make();
        Slot<uint32_t>(x, 1);
        Slot<uint32_t>(y, 1);
        uint32_t type = 1 + rng() % 3, index = rng() % 4;
        uint32_t scale[3];
        for (uint32_t &w : scale) w = rng() % 4 ? Bits(PickFloat(rng)) : rng() % 40;
        Slot<void>(x, 14, type, index, scale);
        if (rng() % 6 == 0) ++type;
        if (rng() % 6 == 0) ++index;
        scale[rng() % 3] += rng() % 3 ? rng() % 71 : 0u - rng() % 71;
        Slot<void>(y, 14, type, index, scale);
        Note({0x44, uint32_t(Slot<bool>(x, 17, y)), uint32_t(Slot<bool>(y, 17, x))});
        for (void *const p : {x, y}) Slot<uint32_t>(p, 2);
    });
}

// 0xabecd0 with colours around each clamp and rounding edge, scale 1.
DIFF_TEST(ShaderControllers_RadianceColour, 0xabecd0)
{
    World world(ctx);
    const Leaf &l = Leaves()[kRadiance];
    const uint32_t offset = fuzz::SeedOffset() * 7919u;
    CheckSides(ctx, "radiance colour", fuzz::SeedCount(1500), [&](bool original, std::mt19937 &rng) {
        rng.discard(offset % 65537);
        static const float edges[] = {-0.5f, 0.0f, 0.49f, 0.5f, 0.51f, 1.0f, 1.5f, 2.5f, 127.5f, 254.5f, 255.0f, 255.5f, 256.0f,
                                      -1.0f, -40000.0f, 40000.0f, 70000.0f, -60000.0f, 1.0e9f, -1.0e9f};
        for (Light &light : gLights)
            for (float &f : light.floats) f = rng() % 4 ? edges[rng() % 20] : static_cast<float>(rng() % 5200) / 20.0f;
        for (int i = 0; i < 32; ++i) gHolders[i] = &gLightWords[i];
        void *const p = (original ? ctx.Original<Factory>(l.factory) : l.ours)();
        Slot<uint32_t>(p, 1);
        const float scale[3] = {1.0f, 1.0f, rng() % 2 ? 1.0f : -0.5f};
        Slot<void>(p, 14, static_cast<uint32_t>(1 + rng() % 3), static_cast<uint32_t>(rng() % 8), scale);
        Slot<void>(p, 11, static_cast<void *>(gContext), static_cast<void *>(gItem));
        Slot<uint32_t>(p, 2);
    });
}

// Each constructor and destructor alone on a block of pattern words; the vtable word is each side's own table.
DIFF_TEST(ShaderControllers_ConstructDestruct, 0xabd750)
{
    World world(ctx);
    using Ctor = void *(__thiscall *)(void *);
    using Dtor = void(__thiscall *)(void *);
    for (const Leaf &l : Leaves()) {
        CheckSides(ctx, l.name, 32, [&](bool original, std::mt19937 &rng) {
            alignas(8) uint32_t block[12];
            for (uint32_t &w : block) w = rng();
            const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;
            const void *made = block;
            if (original)
                made = ctx.Original<Ctor>(l.ctor)(block);
            else
                l.placement(block);
            Note({0x50, uint32_t(made == block), uint32_t(vtpair::IsTableOf(block[0], side, l.vtable))});
            gLog.insert(gLog.end(), block + 1, block + 12);
            if (original)
                ctx.Original<Dtor>(l.dtor)(block);
            else
                l.destroy(block);
            gLog.insert(gLog.end(), block + 1, block + 12);
        });
    }
}
