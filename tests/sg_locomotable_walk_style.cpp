// Differential tests of nTSSG::cLocomotable's walk styles and route points (lane 261127o; src/sg/LocomotableWalkStyle.h),
// the original at its RVA against ours (cLocomotableWalkStyleBodies) directly:
//
//   0x27dc00 ParseWalkStyle (cdecl)        primary 56 0x27ec20 LoadWalkStyles (on the locofx block)
//   0x2875c0 RoutePointAt (cdecl)          0x287520 RoutePointPosition (cdecl)
//
// ParseWalkStyle runs on its own world (wsfx::pw): the scene graph system (slot 26 answering a drawn sequence of counted
// resources, or nothing, with drawn results), three resources (kind and Time drawn, boundary values planted), the loco set
// sink (or null) and a names vector (or null), whose texts are logged afterwards. LoadWalkStyles runs on the locofx world
// (tests/sg_locomotable_follow_fx.h) widened with the slots it calls: the primary's AnimNameParts (25, drawn parts), the
// aggregate's QueryEdithObject (4, a person or nothing, drawn results), the person's data (10, drawn species with garbage
// in the high half), the loco handler's SetLocoSet / PushEntry, and the framework's loco set class (counted sets).
//
// Stood in on both sides: cRZString::Sprintf (0x1ad6f7, formats with vsnprintf and notes the text), cTSString's loader
// (0x1d0df0, notes the key and hands out drawn texts), GZCOM (0x1ae18d), ParseWalkStyle itself in
// the LoadWalkStyles test (0x27dc00, notes its arguments), and for RoutePointPosition PositionToFloats (0x7dcc50),
// WithGroundHeight (0x7dddc0) and SurfaceHeightAt (0x7e4c00), each noting what it was handed (whether its buffer is the
// one the previous stand wrote, or the caller's out) and writing values computed from it. The image's CRT pieces the
// original's string code reaches are pointed at ours: operator new (0x824632), operator delete (shape::DeleteRecorder,
// outside a window: frees) and atof (0x1b0ff4, which reaches strtod's locale state). cRZString's own helpers (Find, Left,
// LowerCase, TrimBoth, the splitter) run on both sides.
//
// Test limits (demands beyond what the game ensures are not made): ParseWalkStyle's suffix is a string (the original
// takes its strlen unchecked; LoadWalkStyles always passes one); the framework's GetClassObject always makes the loco set
// (LoadWalkStyles uses it unchecked); the routes' point lists answer a point for every index (the original reads it
// unchecked). bool arguments and results are compared by their low byte.
//
// ChangeWalkStyle (primary 57 0x288120, lane 261127r; src/sg/LocomotableWalkStyleChange.h) runs on the LoadWalkStyles
// world with the slots it adds: the owner's object info (61, 73), the app cell 0x10cc288 and its definition service (24;
// 14, 18, 19), the definition's group sources (18, 70, each answering slot 11), the stack element's object and guid (20,
// 38), and the loco handler's entry count and RemoveEntryAt (counts drawn round the 2 and 20 bounds, drawn steps). Its
// `short` SimAntics throws are caught on both sides and the code logged. Its limits: the definition and the stack
// element's object are always given (the original uses them unchecked); the framework always makes the loco set; the
// result is compared by its low byte.
#include "sg_locomotable_follow_fx.h"

#include "code_patch.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "sg/LocomotableWalkStyle.h"
#include "sg/LocomotableWalkStyleChange.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

namespace wsfx {

using animfx::NoneSlots;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using locofx::gw;
using B = nTSSG::cLocomotableWalkStyleBodies;

#define WSFX_IFACE(var, name, n, slots)                                                                                 \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// The scene graph system as ParseWalkStyle calls it (cTSSGSystem 0x24a510, slot 26: the name by content, the out
// reference, 0).
WSFX_IFACE(kSystem, "SgSystem", 27, ([] {
               auto r = NoneSlots<27>();
               r[26] = {3, Ret::Int, true, "FindResource", "sF1u"};
               return r;
           }()));
// cIAnimResource (sg/cAnimResourceConst.h): 38 Kind, 44 Time.
WSFX_IFACE(kResource, "cIAnimResource", 45, ([] {
               auto r = NoneSlots<45>();
               r[38] = {0, Ret::Int, true, "Kind", ""};
               r[44] = {0, Ret::Float, true, "Time", ""};
               return r;
           }()));
// cILocoSet (sg/cLocoSet.h): 0 SetWord, 1 Add(cycle, scale).
WSFX_IFACE(kSet, "cILocoSet", 2, ([] {
               auto r = NoneSlots<2>();
               r[0] = {1, Ret::Int, true, "SetWord", "u"};
               r[1] = {2, Ret::Int, true, "Add", "af"};
               return r;
           }()));
// cLocomotable's primary table as LoadWalkStyles calls it: 25 AnimNameParts (three cIGZString outs).
WSFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
               auto r = NoneSlots<70>();
               r[25] = {3, Ret::Int, true, "AnimNameParts", "aaa"};
               return r;
           }()));
// cIEdithObjectAggregate (sg/cObject.h): 4 QueryEdithObject(iid, out).
WSFX_IFACE(kAggregate, "cIEdithObjectAggregate", 16, ([] {
               auto r = NoneSlots<16>();
               r[4] = {2, Ret::Int, true, "QueryEdithObject", "uF1"};
               return r;
           }()));
// cIChoreoHandlerLoco (sg/cChoreoHandlerLoco.h): 0 SetLocoSet, 1 PushEntry, 4 EntryAt, 7 EntryCount.
WSFX_IFACE(kHandler, "cIChoreoHandlerLoco", 8, ([] {
               auto r = NoneSlots<8>();
               r[0] = {1, Ret::Int, true, "SetLocoSet", "a"};
               r[1] = {1, Ret::Int, true, "PushEntry", "a"};
               r[4] = {1, Ret::Int, true, "EntryAt", "u"};
               r[7] = {0, Ret::Int, true, "EntryCount", ""};
               return r;
           }()));
// The person (QueryEdithObject 0x5a69d3d5's answer; the class is not established): 2 Release, 10 the person data
// (index, flag).
WSFX_IFACE(kPerson, "cITSPerson", 11, ([] {
               auto r = NoneSlots<11>();
               r[1] = {0, Ret::Int, true, "AddRef", ""};
               r[2] = {0, Ret::Int, true, "Release", ""};
               r[10] = {2, Ret::Int, true, "GetPersonData", "uu"};
               return r;
           }()));
// The route point lists (slots 3 count, 4 point at; the class is not established).
WSFX_IFACE(kRoute, "RoutePoints", 5, ([] {
               auto r = NoneSlots<5>();
               r[3] = {0, Ret::Int, true, "Count", ""};
               r[4] = {1, Ret::Int, true, "PointAt", "u"};
               return r;
           }()));
#undef WSFX_IFACE

template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 0xffffff01};
constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

// ---- the image's CRT pieces ----
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
double __cdecl Atof(const char *s) { return std::atof(s); }

cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    sgfx::NoteText("sprintf", text);
    self->mString = text;
    return self;
}

void NoteRefs()
{
    for (Fake *f : drawfx::gFakes) drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

// ==== ParseWalkStyle ====
constexpr uint32_t kParseTag = 0x7e300000;
constexpr unsigned kFinds = 64;

struct ParseWorld {
    VbObj res[3];
    Fake system, resource[3], resourceBase[3], sink;
    uint32_t find[kFinds];
    unsigned at;
    cRZStringVector names;
};
inline ParseWorld pw;

// FindResource(name, out, 0): the next drawn answer: a resource (counted) or nothing, and a drawn result.
uint32_t FindResource(Fake &, const uint32_t *a)
{
    const uint32_t pick = pw.find[pw.at++ % kFinds];
    if (const unsigned which = pick % 4) {
        ++pw.resourceBase[which - 1].refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &pw.res[which - 1];
    }
    return kBools[(pick / 4) % 6];
}
uint32_t Quiet(Fake &, const uint32_t *) { return 0; }

void BuildParse(uint32_t, drawfx::Cells &)
{
    pw.system.Reset<kSystem>(600);
    pw.sink.Reset<kSet>(601);
    pw.sink.On(0, &Quiet);
    pw.sink.On(1, &Quiet);
    std::memset(pw.res, 0, sizeof pw.res);
    for (unsigned i = 0; i < 3; ++i) {
        pw.resource[i].Reset<kResource>(602 + i);
        pw.resourceBase[i].Reset<animfx::kUnknown>(605 + i);
        animfx::InitVb(pw.res[i], &pw.resource[i], &pw.resourceBase[i], nullptr);
    }
    drawfx::AddRange(pw.res, sizeof pw.res, kParseTag);
    pw.system.On(26, &FindResource);
    pw.at = 0;
    std::memset(&pw.names, 0, sizeof pw.names);
}

// Item names: case, the markers, scales (with a 'p' prefix not read), ")" inside, empty and blank, long names.
const char *const kNames[] = {"walk", "Walk", "turn", "step", "StepInPlace", "pose", "stand", " run ", "", "a@0.5",
                              "b@2", "walk@x", "stepturn@1.5)", "c)", "@3", "idle-pose", "x@-1e3", "  ",
                              "walkwalkwalkwalkwalk-long", "sneak-run@0.75 ", "turnaround-left-right", "walk)@2",
                              "stepinplace-turn", "POSE@4", "run"};

std::string DrawSpec(std::mt19937 &rng)
{
    std::string spec;
    const unsigned items = rng() % 5;
    if (rng() % 8 == 0) spec += ",";
    for (unsigned i = 0; i < items; ++i) {
        if (i) spec += ",";
        spec += Pick(rng, kNames);
        switch (rng() % 5) {
        case 0: spec += std::string("(") + Pick(rng, kNames); break;
        case 1: spec += std::string("(") + Pick(rng, kNames) + ")"; break;
        default: break;
        }
    }
    if (rng() % 6 == 0) spec += ",";
    return spec;
}

DIFF_TEST(SG_LocomotableWalkStyle_ParseWalkStyle, 0x27dc00)
{
    using Fn = void(__cdecl *)(void *, void *, const char *, const char *, const char *, const char *, const char *,
                               void *);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::CodePatch atofPatch{0x1b0ff4u, reinterpret_cast<const void *>(&Atof)};
    shape::CodePatch gameNew{0x824632u, reinterpret_cast<const void *>(&GameNew)};
    shape::DeleteRecorder deletes; // no window: the image's deletes free as ours do
    static const char *const kPrefixes[] = {"", "a-", "p-", "e-", "pa", nullptr, "c-walk"};
    static const char *const kGenders[] = {nullptr, "", "female-"};
    static const char *const kAges[] = {nullptr, "", "a-"};
    static const char *const kSuffixes[] = {"", "walk", "run"};
    static const uint32_t kKinds[] = {0, 100, 1, 0x100, 0x10064, 100, 7};
    static const float kTimes[] = {0.0f, -0.0f, 1e-30f, kNaN, -1.0f, 1.0f, 2.5f};
    sgfx::CheckSides(ctx, "ParseWalkStyle", 400, &BuildParse, [&](bool original, std::mt19937 &rng) {
        for (uint32_t &f : pw.find) f = rng() % 5 == 0 ? 0 : rng();
        for (Fake &r : pw.resource) {
            r.Returns(38, rng() % 3 ? Pick(rng, kKinds) : rng());
            r.ReturnsFloat(44, Pick(rng, kTimes));
        }
        const std::string spec = DrawSpec(rng);
        const char *const prefix = Pick(rng, kPrefixes), *const gender = Pick(rng, kGenders),
                          *const age = Pick(rng, kAges), *const suffix = Pick(rng, kSuffixes);
        void *const sink = rng() % 4 ? &pw.sink : nullptr;
        cRZStringVector *const names = rng() % 3 ? &pw.names : nullptr;
        if (original)
            ctx.Original<Fn>(0x27dc00)(&pw.system, sink, spec.c_str(), prefix, gender, age, suffix, names);
        else
            B::ParseWalkStyle(&pw.system, static_cast<nGZSceneDBAnim::cILocoSet *>(sink), spec.c_str(), prefix, gender,
                              age, suffix, names);
        drawfx::Note("names", {uint32_t(pw.names.Count())});
        for (cRZString *s = pw.names.mFirst; s != pw.names.mLast; ++s) sgfx::NoteText("name", s->mString.c_str());
        pw.names.Tidy();
        NoteRefs();
    });
}

// ==== LoadWalkStyles ====
constexpr uint32_t kSetsTag = 0x7e400000;
constexpr unsigned kSets = 4, kTexts = 8;
constexpr uint32_t kLocoSetClass = 0xcb05b68b, kSimObjectIid = 0x5a69d3d5;

struct LoadWorld {
    VbObj sets[kSets];
    Fake person, set[kSets], setBase[kSets];
    unsigned setsMade;
    unsigned personMode; // QueryEdithObject: 0 written, true; 1 nothing, false; 2-4 written, results 0, 0x100, 0xffffff01
    uint32_t species;    // GetPersonData's answer
    const char *parts[3];
    const char *texts[kTexts];
    unsigned loads;
};
inline LoadWorld gl;

uint32_t AnimNameParts(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < 3; ++i) reinterpret_cast<cRZString *>(uintptr_t(a[i]))->mString.assign(gl.parts[i]);
    return 0;
}
uint32_t QueryEdithObject(Fake &, const uint32_t *a)
{
    static const uint32_t kResults[] = {1, 0, 0, 0x100, 0xffffff01};
    if (a[0] != kSimObjectIid || gl.personMode == 1) return 0;
    ++gl.person.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gl.person;
    return kResults[gl.personMode % 5];
}
uint32_t PersonData(Fake &, const uint32_t *) { return gl.species; }
// GetClassObject(class, iid, out): a new loco set (counted) for its class; nothing else is asked for.
uint32_t MakeSet(Fake &, const uint32_t *a)
{
    if (a[0] != kLocoSetClass) return 0;
    const unsigned i = gl.setsMade++ % kSets;
    ++gl.setBase[i].refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gl.sets[i];
    return 1;
}

cTSString *__fastcall StandLoad(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags,
                                uint32_t type)
{
    drawfx::Note("load", {table & 0xffff, entry & 0xffff, group, flags & 0xff, type});
    self->ConstructEmpty();
    self->mString.mString.assign(gl.texts[gl.loads++ % kTexts]);
    return self;
}
void __cdecl StandParse(void *system, nGZSceneDBAnim::cILocoSet *sink, const char *spec, const char *prefix,
                        const char *gender, const char *age, const char *suffix, cRZStringVector *names)
{
    drawfx::Note("parse", {drawfx::Ptr(system), drawfx::Ptr(sink), uint32_t(names != nullptr)});
    sgfx::NoteText("spec", spec);
    sgfx::NoteText("prefix", prefix);
    sgfx::NoteText("gender", gender);
    sgfx::NoteText("age", age);
    sgfx::NoteText("suffix", suffix);
}

void BuildLoad(uint32_t seed, drawfx::Cells &cells)
{
    locofx::Build(seed, cells);
    gw.primary.Reset<kPrimary>(400);
    gw.primary.Embed(gw.block);
    gw.primary.On(25, &AnimNameParts);
    gw.aggregate.Reset<kAggregate>(401);
    gw.aggregate.Embed(gw.block + locofx::kFaces[0]);
    gw.aggregate.On(4, &QueryEdithObject);
    gw.handler.Reset<kHandler>(454);
    gw.handler.Embed(&gw.objs.handler);
    gw.handler.On(0, &Quiet);
    gw.handler.On(1, &Quiet);
    gw.com.On(3, &MakeSet);
    gl.person.Reset<kPerson>(610);
    gl.person.On(10, &PersonData);
    std::memset(gl.sets, 0, sizeof gl.sets);
    for (unsigned i = 0; i < kSets; ++i) {
        gl.set[i].Reset<kSet>(620 + i);
        gl.set[i].On(0, &Quiet);
        gl.set[i].On(1, &Quiet);
        gl.setBase[i].Reset<animfx::kUnknown>(624 + i);
        animfx::InitVb(gl.sets[i], &gl.set[i], &gl.setBase[i], nullptr);
    }
    drawfx::AddRange(gl.sets, sizeof gl.sets, kSetsTag);
    gl.setsMade = gl.loads = 0;
}

DIFF_TEST(SG_LocomotableWalkStyle_LoadWalkStyles, 0x27ec20)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    shape::StandIn parse{0x27dc00, &B::ParseWalkStyle, &StandParse};
    shape::StandIn load{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                            &cTSString::Construct),
                        &StandLoad};
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    shape::CodePatch gameNew{0x824632u, reinterpret_cast<const void *>(&GameNew)};
    shape::DeleteRecorder deletes; // no window: the image's deletes free as ours do
    static const uint32_t kFlags[] = {0, 0, 0, 1, 7, 11, 12, 13, 0xff, 0x100, 0x101, 0xab0c};
    static const uint32_t kSpecies[] = {0, 1, 2, 3, 4, 5, 0x10001, 0xffff0002, 0xffff, 0x8003, 0x10004, 6};
    static const char *const kPrefixes[] = {"", "a-", "p-", "pa-", "c-", "P-"};
    static const char *const kGenders[] = {"", "female-", "male-"};
    static const char *const kAges[] = {"", "a-"};
    static const char *const kSpecs[] = {"", "walk", "run(x)", "a,b", "x", ""};
    static const unsigned kModes[] = {0, 0, 1, 2};
    sgfx::CheckSides(ctx, "LoadWalkStyles", 200, &BuildLoad, [&](bool original, std::mt19937 &rng) {
        gw.findMode = Pick(rng, kModes);
        gw.handlerMode = Pick(rng, kModes);
        gl.personMode = rng() % 5;
        gl.species = Pick(rng, kSpecies);
        gl.parts[0] = Pick(rng, kPrefixes);
        gl.parts[1] = Pick(rng, kGenders);
        gl.parts[2] = Pick(rng, kAges);
        for (const char *&t : gl.texts) t = Pick(rng, kSpecs);
        const uint32_t flag = Pick(rng, kFlags) | (rng() % 2 ? rng() & 0xffffff00u : 0);
        const uint32_t r = original ? ctx.Original<Fn>(0x27ec20)(gw.block, flag)
                                    : B::LoadWalkStyles(reinterpret_cast<nTSSG::cLocomotableMembers *>(gw.block),
                                                        nullptr, uint8_t(flag));
        drawfx::Note("result", {r & 0xff});
        NoteRefs();
    });
}

// ==== ChangeWalkStyle (primary 57, lane 261127r) ====
// The LoadWalkStyles world plus what the primitive reaches: the owner's object info (61, then its 73), the app singleton
// (cell 0x10cc288) whose slot 24 is the definition service (14 the definition for a guid, 18, 19 the catalogue), the
// definition's group sources (18 and 70, each answering a group with 11), the stack element's object (20) and its guid
// (38), and the loco handler with RemoveEntryAt (2: the count drops by a drawn step), LocoSet (3: a set or nothing) and
// EntryCount (7: the count).
#define WSFX_IFACE(var, name, n, slots)                                                                                 \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}
WSFX_IFACE(kChangeOwner, "cTSObject", 62, ([] {
               auto r = NoneSlots<62>();
               r[61] = {0, Ret::Int, true, "GetObjectInfo", ""};
               return r;
           }()));
WSFX_IFACE(kObjectInfo, "TokenObjectInfo", 74, ([] {
               auto r = NoneSlots<74>();
               r[73] = {0, Ret::Int, true, "Slot73", ""};
               return r;
           }()));
WSFX_IFACE(kApp, "AppSingleton", 25, ([] {
               auto r = NoneSlots<25>();
               r[24] = {0, Ret::Int, true, "Definitions", ""};
               return r;
           }()));
WSFX_IFACE(kDefinitions, "Definitions", 20, ([] {
               auto r = NoneSlots<20>();
               r[14] = {1, Ret::Int, true, "DefinitionFor", "u"};
               r[18] = {0, Ret::Int, true, "Slot18", ""};
               r[19] = {1, Ret::Int, true, "Catalogue", "u"};
               return r;
           }()));
WSFX_IFACE(kDefinition, "Definition", 71, ([] {
               auto r = NoneSlots<71>();
               r[18] = {0, Ret::Int, true, "GroupSource", ""};
               r[70] = {0, Ret::Int, true, "SecondGroupSource", ""};
               return r;
           }()));
WSFX_IFACE(kGroupSource, "GroupSource", 12, ([] {
               auto r = NoneSlots<12>();
               r[11] = {0, Ret::Int, true, "Group", ""};
               return r;
           }()));
WSFX_IFACE(kStackElem, "cTSTreeStackElem", 21, ([] {
               auto r = NoneSlots<21>();
               r[20] = {0, Ret::Int, true, "StackObject", ""};
               return r;
           }()));
WSFX_IFACE(kStackObject, "StackObject", 39, ([] {
               auto r = NoneSlots<39>();
               r[38] = {0, Ret::Int, true, "Guid", ""};
               return r;
           }()));
WSFX_IFACE(kChangeHandler, "cIChoreoHandlerLoco", 8, ([] {
               auto r = NoneSlots<8>();
               r[0] = {1, Ret::Int, true, "SetLocoSet", "a"};
               r[1] = {1, Ret::Int, true, "PushEntry", "a"};
               r[2] = {1, Ret::Int, true, "RemoveEntryAt", "u"};
               r[3] = {0, Ret::Int, true, "LocoSet", ""};
               r[7] = {0, Ret::Int, true, "EntryCount", ""};
               return r;
           }()));
#undef WSFX_IFACE

constexpr uint32_t kAppCell = 0x10cc288;

struct ChangeWorld {
    Fake info, app, definitions, definition, group[2], stack, stackObject;
    uint32_t count, step; // the handler's entry count, and how far RemoveEntryAt drops it
    unsigned locoSetMode; // LocoSet: 0 a set, 1 nothing, 2 a set after the first call
    unsigned locoSetCalls;
    uint8_t ops[8];
};
inline ChangeWorld gc;

uint32_t EntryCount(Fake &, const uint32_t *) { return gc.count; }
uint32_t RemoveEntry(Fake &, const uint32_t *)
{
    gc.count = gc.count >= gc.step ? gc.count - gc.step : 0;
    return 0;
}
uint32_t LocoSet(Fake &, const uint32_t *)
{
    const unsigned call = gc.locoSetCalls++;
    if (gc.locoSetMode == 1 || (gc.locoSetMode == 2 && call == 0)) return 0;
    return P(&gl.sets[call % kSets]);
}

void BuildChange(uint32_t seed, drawfx::Cells &cells)
{
    BuildLoad(seed, cells);
    gw.handler.Reset<kChangeHandler>(454);
    gw.handler.Embed(&gw.objs.handler);
    gw.handler.On(2, &RemoveEntry);
    gw.handler.On(3, &LocoSet);
    gw.handler.On(7, &EntryCount);
    gw.owner.Reset<kChangeOwner>(404);
    gw.owner.Returns(61, &gc.info);
    gc.info.Reset<kObjectInfo>(640);
    gc.app.Reset<kApp>(641);
    gc.app.Returns(24, &gc.definitions);
    gc.definitions.Reset<kDefinitions>(642);
    gc.definitions.Returns(14, &gc.definition);
    gc.definition.Reset<kDefinition>(643);
    gc.definition.Returns(18, &gc.group[0]);
    for (unsigned i = 0; i < 2; ++i) gc.group[i].Reset<kGroupSource>(644 + i);
    gc.stack.Reset<kStackElem>(646);
    gc.stack.Returns(20, &gc.stackObject);
    gc.stackObject.Reset<kStackObject>(647);
    cells.Set(kAppCell, &gc.app);
    gc.locoSetCalls = 0;
}

DIFF_TEST(SG_LocomotableWalkStyle_ChangeWalkStyle, 0x288120)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    using C = nTSSG::cLocomotableWalkStyleChangeBodies;
    shape::StandIn parse{0x27dc00, &B::ParseWalkStyle, &StandParse};
    shape::StandIn load{0x1d0df0,
                        static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                            &cTSString::Construct),
                        &StandLoad};
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    shape::CodePatch gameNew{0x824632u, reinterpret_cast<const void *>(&GameNew)};
    shape::DeleteRecorder deletes; // no window: the image's deletes free as ours do
    // Modes: 0 (back to two), 1 (pop), pushes; the 16-bit mode's high values; the bytes beside it are garbage.
    static const uint32_t kModes[] = {0, 0, 1, 1, 2, 2, 3, 4, 7, 0x100, 0x101, 0x8001, 0x8002, 0xffff};
    // Counts by the comparisons each path makes: n > 2 (pop), n + 2 > 20 unsigned (push).
    static const uint32_t kPopCounts[] = {0, 1, 2, 3, 4, 5, 6, 7, 10, 12, 0x80000002u};
    static const uint32_t kPushCounts[] = {0, 1, 2, 3, 17, 18, 19, 20, 0xfffffffdu, 0xfffffffeu, 0xffffffffu, 0x80000000u};
    static const uint32_t kSteps[] = {1, 1, 1, 2, 3};
    static const char *const kPrefixes[] = {"", "a-", "p-", "pa-", "c-", "P-", "q"};
    static const char *const kGenders[] = {"", "female-", "male-"};
    static const char *const kAges[] = {"", "a-"};
    static const char *const kSpecs[] = {"", "walk", "run(x)", "a,b", "x", ""};
    static const unsigned kFindModes[] = {0, 0, 0, 1, 2};
    static const uint32_t kGroups[] = {0, 1, 0x7fd46cd0, 0xffffffff, 0x1234};
    sgfx::CheckSides(ctx, "ChangeWalkStyle", 1500, &BuildChange, [&](bool original, std::mt19937 &rng) {
        gw.object.Returns(120, rng() % 12 ? static_cast<const void *>(&gw.owner) : nullptr);
        gw.findMode = Pick(rng, kFindModes);
        gw.handlerMode = Pick(rng, kFindModes);
        const uint32_t mode = Pick(rng, kModes);
        // Mode 0 pops until the count is 2: the pop counts keep it short (0x80000002 only for mode 1).
        gc.count = mode == 0   ? Pick(rng, kPopCounts) & 0xff
                   : mode == 1 ? Pick(rng, kPopCounts)
                               : Pick(rng, kPushCounts);
        gc.step = Pick(rng, kSteps);
        gc.locoSetMode = rng() % 3;
        for (uint8_t &b : gc.ops) b = uint8_t(rng());
        gc.ops[4] = uint8_t(mode);
        gc.ops[5] = uint8_t(mode >> 8);
        // The flags byte: each of bits 0-2 drawn, the high bits garbage.
        gc.ops[6] = uint8_t((rng() & 0xf8) | (rng() % 8));
        gc.info.Returns(73, rng());
        gc.stackObject.Returns(38, rng());
        gc.definitions.Returns(19, rng() % 2 ? static_cast<const void *>(&gc.group[1]) : nullptr);
        gc.definition.Returns(70, rng() % 3 ? static_cast<const void *>(&gc.group[1]) : nullptr);
        for (Fake &g : gc.group) g.Returns(11, Pick(rng, kGroups));
        gl.parts[0] = Pick(rng, kPrefixes);
        gl.parts[1] = Pick(rng, kGenders);
        gl.parts[2] = Pick(rng, kAges);
        for (const char *&t : gl.texts) t = Pick(rng, kSpecs);
        uint32_t r = 0xdead, code = 0;
        try {
            r = original ? ctx.Original<Fn>(0x288120)(gw.block, &gc.stack, gc.ops)
                         : C::ChangeWalkStyle(reinterpret_cast<nTSSG::cLocomotableMembers *>(gw.block), nullptr,
                                              &gc.stack, gc.ops);
        } catch (short thrown) { // the SimAntics error code (ThrowInfo 0xf52a40); any other type fails the run
            code = uint16_t(thrown);
        }
        drawfx::Note("result", {r & 0xff, code, gc.count});
        NoteRefs();
    });
}

// ==== RoutePointAt, RoutePointPosition ====
constexpr uint32_t kPointsTag = 0x7e500000, kOutsTag = 0x7e600000;
constexpr unsigned kPoints = 4;

struct Point {
    float x, y;
    int32_t level;
    uint8_t rest[0x34];
    uint32_t word40;
    int16_t short44;
    uint16_t pad46;
};
static_assert(sizeof(Point) == 0x48, "a route point");
struct Outs {
    float out[3];
    int32_t level;
    uint32_t word40;
    int32_t short44;
};
struct RouteWorld {
    Point pts[2][kPoints];
    Outs outs;
    Fake route[2];
    const float *lastPosition; // the buffer PositionToFloats last wrote
};
inline RouteWorld gr;

uint32_t PointAt(Fake &self, const uint32_t *a) { return P(&gr.pts[self.value[0]][a[0] % kPoints]); }

void BuildRoute(uint32_t, drawfx::Cells &)
{
    for (unsigned r = 0; r < 2; ++r) {
        gr.route[r].Reset<kRoute>(640 + r);
        gr.route[r].value[0] = r;
        gr.route[r].On(4, &PointAt);
    }
    drawfx::AddRange(gr.pts, sizeof gr.pts, kPointsTag);
    drawfx::AddRange(&gr.outs, sizeof gr.outs, kOutsTag);
    gr.lastPosition = nullptr;
}

const uint32_t kCounts[] = {0, 1, 2, 3, 0x7fffffff, 0x80000000u, 0xffffffffu};
const int32_t kBases[] = {0, 1, -1, 5, 0x7fffffff};
const float kCoords[] = {0.0f, -0.0f, 40000.0f, -40000.0f, kNaN, 1.5f, -2.25f, 0.00001f, -0.99999f, 32767.99f};
const int32_t kLevels[] = {0, 1, -1, 0x7fffffff, 5, int32_t(0x80000000u)};
const uint16_t kShorts[] = {0, 1, 0x7fff, 0x8000, 0xffff, 0x8001};

// The routes, their points and the index drawn; returns {index, routeA, baseB}.
struct RouteCall {
    uint32_t index;
    void *routeA;
    int32_t baseB;
};
RouteCall DrawRoute(std::mt19937 &rng)
{
    for (auto &list : gr.pts)
        for (Point &p : list) {
            std::memset(&p, 0, sizeof p);
            p.x = rng() % 3 ? float(int(rng() % 20001) - 10000) / 64.0f : Pick(rng, kCoords);
            p.y = rng() % 3 ? float(int(rng() % 20001) - 10000) / 64.0f : Pick(rng, kCoords);
            p.level = Pick(rng, kLevels);
            p.word40 = rng();
            p.short44 = int16_t(Pick(rng, kShorts));
            p.pad46 = uint16_t(rng());
        }
    const uint32_t count = Pick(rng, kCounts);
    gr.route[0].Returns(3, count);
    gr.route[1].Returns(3, Pick(rng, kCounts));
    const uint32_t offsets[] = {count - 1, count, count + 1, 0, 0xffffffffu, 0x80000000u};
    RouteCall c;
    c.index = Pick(rng, offsets);
    c.routeA = rng() % 4 ? &gr.route[0] : nullptr;
    c.baseB = Pick(rng, kBases);
    return c;
}

DIFF_TEST(SG_LocomotableWalkStyle_RoutePointAt, 0x2875c0)
{
    using Fn = uint8_t *(__cdecl *)(uint32_t, void *, void *, int32_t);
    sgfx::CheckSides(ctx, "RoutePointAt", 300, &BuildRoute, [&](bool original, std::mt19937 &rng) {
        const RouteCall c = DrawRoute(rng);
        uint8_t *const r = original ? ctx.Original<Fn>(0x2875c0)(c.index, c.routeA, &gr.route[1], c.baseB)
                                    : B::RoutePointAt(c.index, static_cast<nPathPlanner::cIPath *>(c.routeA),
                                                      reinterpret_cast<nPathPlanner::cIPath *>(&gr.route[1]), c.baseB);
        drawfx::Note("point", {drawfx::Ptr(r)});
    });
}

float *__cdecl StandPositionToFloats(float *out, const int32_t *in, int32_t level)
{
    drawfx::Note("position to floats", {uint32_t(in[0]), uint32_t(in[1]), uint32_t(level)});
    out[0] = float(in[0]) / 65536.0f + 0.25f;
    out[1] = float(in[1]) / 65536.0f - 0.5f;
    out[2] = float(level) * 3.0f;
    gr.lastPosition = out;
    return out;
}
float *__cdecl StandGround(float *out, const float *in)
{
    drawfx::Note("ground", {uint32_t(in == gr.lastPosition), uint32_t(out == gr.outs.out), std::bit_cast<uint32_t>(in[0]),
                            std::bit_cast<uint32_t>(in[1]), std::bit_cast<uint32_t>(in[2])});
    const float v[3] = {in[0] + 1.0f, in[1] * 2.0f, in[2] - 7.0f};
    std::memcpy(out, v, sizeof v);
    return out;
}
float __cdecl StandHeight(const float *point)
{
    drawfx::Note("height", {uint32_t(point == gr.lastPosition), uint32_t(point == gr.outs.out),
                            std::bit_cast<uint32_t>(point[0]), std::bit_cast<uint32_t>(point[1]),
                            std::bit_cast<uint32_t>(point[2])});
    return point[0] * 0.5f + point[1] - point[2];
}

DIFF_TEST(SG_LocomotableWalkStyle_RoutePointPosition, 0x287520)
{
    using Fn = float *(__cdecl *)(float *, uint32_t, void *, void *, int32_t, int32_t *, uint32_t *, int32_t *);
    shape::StandIn toFloats{0x7dcc50, &simgeom::PositionToFloats, &StandPositionToFloats};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn height{0x7e4c00, &worldheights::SurfaceHeightAt, &StandHeight};
    sgfx::CheckSides(ctx, "RoutePointPosition", 300, &BuildRoute, [&](bool original, std::mt19937 &rng) {
        const RouteCall c = DrawRoute(rng);
        Outs &o = gr.outs;
        std::memset(&o, 0xa5, sizeof o);
        float *const r = original ? ctx.Original<Fn>(0x287520)(o.out, c.index, c.routeA, &gr.route[1], c.baseB, &o.level,
                                                              &o.word40, &o.short44)
                                  : B::RoutePointPosition(o.out, c.index, c.routeA, &gr.route[1], c.baseB, &o.level,
                                                          &o.word40, &o.short44);
        drawfx::Note("returned", {drawfx::Ptr(r)});
        uint32_t words[sizeof(Outs) / 4];
        std::memcpy(words, &o, sizeof words);
        for (uint32_t w : words) drawfx::Note("out", w);
    });
}

} // namespace wsfx
