// Differential tests of cTSCameraControllerManager (lane 261125e; src/sg/cTSCameraControllerManager.h), the camera
// controller manager, against the image: the factory 0xcc3040 makes the object on each side (the original's or ours),
// then a seeded run of operations goes through the object's own vtable (the image's on the original side, ours on ours):
// Init / Shutdown, the configuration loaded and re-run, controllers added, removed and switched, frames, input, the
// clear colour, the state saved and loaded, the parameters, the getters, the behaviour's events (the canvas focus, the
// active camera's ViewerUpdated repeated to the manager's own listeners, the connection event), QueryInterface and the
// counts, the event ids and attributes, Connect / Disconnect; the run ends with the last Release or the deleting
// destructor (slot 41, either flag). After every operation the object's words are noted; the fakes log every call.
// RVAs verified here: Create 0xcc3040, the constructor 0xcc2710, the destructors 0xcc27f0 / 0xcc2930, QueryInterface
// 0xcc3510, Release 0xcc3680, OnEvent 0xcc30f0, Init 0xcc3250, Shutdown 0xcc3c70, LoadConfig 0xcc3940, ActivateNext
// 0xcc3990, ActivatePrevious 0xcc39c0, ActivateController 0xcc3b50, SetActive 0xcc39f0, BindCurrent 0xcc2e20,
// AddController 0xcc2950, RemoveController 0xcc36a0, SetViewer 0xcc3c10, Update 0xcc3da0, Hold 0xcc3d90, Unhold
// 0xcc37f0, TranslateInput 0xcc2eb0, SetClearColor 0xcc3b80, SaveState 0xcc3800, LoadState 0xcc33e0,
// SetControllerParam 0xcc29f0, FindController 0xcc31f0, GetController 0xcc2df0, GetActiveController 0xcc2e80, IsHeld
// 0xcc33d0, the vector's growth 0xcc24d0, GetEventIds 0xcc2a00 (slot 13, and its hooked adapter); the event registry 0xcc3550 by tests/sg_event_registries.cpp.
//
// Fakes (derived from the real classes the manager makes and holds): the COM director (GZCOM
// 0x1ae18d stood in) hands out the camera parser state (cITSCameraParserState, sg/cITSCameraParserState.h; its
// ApplyDefinitions adds the test's drawn controllers through the manager's AddController, as the real one adds the
// controllers the file defined), the base parser (an object whose cIGZUnknown is its first virtual base, as
// nGZCommandParser's parsers are), the file parser (gz/cFileParser.h; IsDirty drawn) and the input device map
// (gz/cInputDeviceMap.h; Translate drawn); the framework (0x10c9378, or none) answers the view service whose canvas
// events the manager connects to; the controllers are objects with the generic controller's face at +0 and their
// behaviour as their first virtual base (a vbptr at +4), as cTSCameraGenericController's are; the viewer answers
// GetClearInfo with all seven words drawn (as the viewer's 0xa65550 copies its record out whole).
//
// Narrowings (each beyond what the game ensures or reaches; the game makes one manager, Inits it, loads the camera
// configuration, sets the scene's viewer and then runs it):
//   - Init always gets the three classes from the director, and BindCurrent its input device map (the original uses all
//     four unchecked: ORIGINAL-BUG in src);
//   - LoadConfig only after Init (it uses the file parser and the parser state unchecked);
//   - SetActive only with an index in [-2, count - 1] (BindCurrent and Update index the list unchecked);
//   - RemoveController only with a valid index, and never one below the active index while the active one is the last
//     (that leaves the active index past the list's end, read unchecked later); no AddController(null) (told its manager
//     unchecked);
//   - SetClearColor only with a viewer set (used unchecked);
//   - QueryInterface's out is never null for the manager's own iid (written unchecked in the original).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "gz/cGZEventReflector.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cTSCameraControllerManager.h"
#include "ts/TSBehaviorCopies.h"

#include <array>
#include <climits>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using M = cTSCameraControllerManager;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

template <class R, class... A> R Call(void *object, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    return reinterpret_cast<Fn>((*static_cast<void *const *const *>(object))[slot])(object, args...);
}
uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) &&
           at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}

// A table of N slots, `extra` settled (the rest unsettled: a call fails the test).
template <size_t N> constexpr std::array<Slot, N> Table(std::initializer_list<std::pair<unsigned, Slot>> extra, bool unknown)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    if (unknown) {
        t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
        t[1] = {0, Ret::Int, true, "AddRef", ""};
        t[2] = {0, Ret::Int, true, "Release", ""};
    }
    for (const auto &[i, s] : extra) t[i] = s;
    return t;
}

// The generic controller's own face (cITSCameraGenericController, sg/cTSCameraGenericController.h): the slots the
// manager calls.
inline constexpr auto kGenericSlots = Table<19>({{2, {1, Ret::Int, true, "SetManager", "a"}},
                                                 {5, {2, Ret::Int, true, "EnableMessages", "ba"}},
                                                 {6, {1, Ret::Int, true, "Slot6", "u"}},
                                                 {8, {1, Ret::Int, true, "PlaceOnScene", "a"}},
                                                 {9, {2, Ret::Int, true, "Update", "ua"}},
                                                 {10, {1, Ret::Int, true, "SaveState", "a"}},
                                                 {11, {1, Ret::Int, true, "LoadState", "a"}},
                                                 {12, {0, Ret::Int, true, "GetName", ""}},
                                                 {13, {1, Ret::Int, true, "RegisterBindings", "a"}}},
                                                false);
inline constexpr drawfx::Iface kGeneric{"cITSCameraGenericController", 19, kGenericSlots.data(), false, drawfx::kTestTable};
// A behaviour (cIAbstractBehavior): the controllers' virtual base, the view service, the manager's listener.
inline constexpr auto kBehaviorSlots = Table<15>({{3, {4, Ret::Int, true, "OnEvent", "uuaa"}},
                                                  {4, {3, Ret::Int, true, "OnQuery", "uuu"}},
                                                  {8, {3, Ret::Int, true, "Connect", "uau"}},
                                                  {9, {3, Ret::Int, true, "Disconnect", "uau"}}},
                                                 true);
inline constexpr drawfx::Iface kBehavior{"cIAbstractBehavior", 15, kBehaviorSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kUnknownSlots = Table<3>({}, true);
inline constexpr drawfx::Iface kUnknown{"cIGZUnknown", 3, kUnknownSlots.data(), false, drawfx::kTestTable};
// The base parser's own face: slot 2 the accepted versions (the manager's only call on it).
inline constexpr auto kBaseParserSlots = Table<3>({{2, {2, Ret::Int, true, "SetVersions", "uu"}}}, false);
inline constexpr drawfx::Iface kBaseParser{"cIBaseParser", 3, kBaseParserSlots.data(), false, drawfx::kTestTable};
// The out-parameter is logged by what it holds on entry (one word, null), not by where it is: ours hands a local
// void * where the original passes the member's own slot, and only the pointer written back matters.
inline constexpr auto kDirectorSlots = Table<4>({{3, {3, Ret::Int, true, "GetClassObject", "uuW1"}}}, true);
inline constexpr drawfx::Iface kDirector{"cIGZCOM", 4, kDirectorSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFrameworkSlots = Table<6>({{5, {3, Ret::Int, true, "GetSystemService", "uuW1"}}}, true);
inline constexpr drawfx::Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kParserStateSlots = Table<9>({{3, {0, Ret::Int, true, "Init", ""}},
                                                    {4, {0, Ret::Int, true, "Shutdown", ""}},
                                                    {5, {0, Ret::Int, true, "ClearDefinitions", ""}},
                                                    {6, {1, Ret::Int, true, "ApplyDefinitions", "a"}},
                                                    {7, {2, Ret::Int, true, "SetControllerParam", "su"}},
                                                    {8, {1, Ret::Int, true, "RegisterCommands", "a"}}},
                                                   true);
inline constexpr drawfx::Iface kParserState{"cITSCameraParserState", 9, kParserStateSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFileParserSlots = Table<11>({{3, {0, Ret::Int, true, "Init", ""}},
                                                    {4, {0, Ret::Int, true, "Shutdown", ""}},
                                                    {5, {2, Ret::Int, true, "SetParser", "au"}},
                                                    {6, {2, Ret::Int, true, "AddFile", "su"}},
                                                    {7, {0, Ret::Int, true, "RunFiles", ""}},
                                                    {10, {0, Ret::Int, true, "IsDirty", ""}}},
                                                   true);
inline constexpr drawfx::Iface kFileParser{"cIFileParser", 11, kFileParserSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kBindingsSlots = Table<4>({{3, {2, Ret::Int, true, "Translate", "aa"}}}, true);
inline constexpr drawfx::Iface kBindings{"cIInputDeviceMap", 4, kBindingsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kViewerSlots = Table<105>({{91, {1, Ret::Int, true, "SetClearInfo", "W7"}},
                                                 {104, {1, Ret::Int, true, "GetClearInfo", "a"}}},
                                                true);
inline constexpr drawfx::Iface kViewer{"cIViewerRefNode", 105, kViewerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kOStreamSlots = Table<15>({{5, {1, Ret::Int, true, "SetUint8", "b"}},
                                                 {14, {1, Ret::Int, true, "SetRZCharStr", "s"}}},
                                                true);
inline constexpr drawfx::Iface kOStream{"cIGZOStream", 15, kOStreamSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kIStreamSlots = Table<16>({{5, {1, Ret::Int, true, "GetUint8", "a"}},
                                                 {15, {1, Ret::Int, true, "GetGZStr", "a"}}},
                                                true);
inline constexpr drawfx::Iface kIStream{"cIGZIStream", 16, kIStreamSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kPathSlots = Table<6>({{5, {0, Ret::Int, true, "ToChar", ""}}}, true);
inline constexpr drawfx::Iface kPath{"cIGZString", 6, kPathSlots.data(), false, drawfx::kTestTable};

// An object with a face at +0 and a vbptr at +4 whose first virtual base is `base` (a camera controller: its generic
// face and its behaviour; the base parser: its own face and its cIGZUnknown).
struct Object {
    uint32_t word0;
    const int32_t *vbptr;
    int32_t vbtable[2];
    Fake face;
    Fake base;
    template <const drawfx::Iface &Face, const drawfx::Iface &Base> void Make(uint32_t id, uint32_t tag)
    {
        face.Reset<Face>(id);
        base.Reset<Base>(id + 1);
        face.Embed(&word0);
        vbptr = vbtable;
        vbtable[0] = -4;
        vbtable[1] = int32_t(P(&base) - P(&vbptr));
        drawfx::AddRange(this, 16, tag);
    }
};

constexpr unsigned kPool = 8;
const char *const kNames[] = {"Live", "live", "Build", "CameraMan", "CameraManNH", "FirstPerson", "Neighborhood", "LIVE ", ""};
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

struct World {
    Fake framework, view, director, parserState, fileParser, bindings, viewer, ostream, istream, path, listener;
    Object controllers[kPool];
    Object baseParser;
    sgfx::Manager connections;
    void *self = nullptr;
    // Each operation's draws, read by the handlers.
    unsigned applyCount = 0;
    unsigned apply[4] = {};
    uint32_t clear[7] = {};
    uint8_t version = 1;
    const char *loadName = "";
    uint32_t canvas[2] = {};
    uint32_t data[4] = {};
    uint32_t record[6] = {};
};
World w;

uint32_t Answer(Fake &held, void *out)
{
    ++held.refs;
    *static_cast<void **>(out) = &held;
    return 1;
}
uint32_t DirectorGetClass(Fake &, const uint32_t *a)
{
    switch (a[0]) {
    case cITSCameraParserState::kClassId: return Answer(w.parserState, reinterpret_cast<void *>(uintptr_t(a[2])));
    case 0x5cf9459a: return Answer(w.fileParser, reinterpret_cast<void *>(uintptr_t(a[2])));
    case 0xbc168268: return Answer(w.bindings, reinterpret_cast<void *>(uintptr_t(a[2])));
    case 0xeaaad987:
        ++w.baseParser.base.refs;
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &w.baseParser.word0;
        return 1;
    }
    return 0;
}
void *StandDirector() { return &w.director; }
uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (!self.value[0] || a[0] != 0xfb6372ee) return 0;
    return Answer(w.view, reinterpret_cast<void *>(uintptr_t(a[2])));
}
// The parser state's ApplyDefinitions: the drawn controllers added, as the real one adds what the file defined.
uint32_t ApplyDefinitions(Fake &, const uint32_t *a)
{
    void *const manager = reinterpret_cast<void *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < w.applyCount; ++i) Call<void>(manager, 22, static_cast<void *>(&w.controllers[w.apply[i]].word0));
    return 0;
}
uint32_t SetVersions(Fake &, const uint32_t *) { return 0; }
uint32_t GetClearInfo(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), w.clear, sizeof w.clear);
    return 0;
}
uint32_t GetUint8(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint8_t *>(uintptr_t(a[0])) = w.version;
    return 1;
}
uint32_t GetGZStr(Fake &, const uint32_t *a)
{
    Call<void>(reinterpret_cast<void *>(uintptr_t(a[0])), 4, w.loadName);
    return 1;
}

void Build(uint32_t, drawfx::Cells &cells)
{
    w.framework.Reset<kFramework>(700);
    w.framework.On(5, &FrameworkGetService);
    w.view.Reset<kBehavior>(701);
    w.director.Reset<kDirector>(702);
    w.director.On(3, &DirectorGetClass);
    w.parserState.Reset<kParserState>(703);
    w.parserState.On(6, &ApplyDefinitions);
    w.fileParser.Reset<kFileParser>(704);
    w.bindings.Reset<kBindings>(705);
    w.viewer.Reset<kViewer>(706);
    w.viewer.On(104, &GetClearInfo);
    w.ostream.Reset<kOStream>(707);
    w.istream.Reset<kIStream>(708);
    w.istream.On(5, &GetUint8);
    w.istream.On(15, &GetGZStr);
    w.path.Reset<kPath>(709);
    w.path.Returns(5, "Config\\Cameras.txt");
    w.listener.Reset<kBehavior>(710);
    w.baseParser.Make<kBaseParser, kUnknown>(720, 0x7d000000);
    w.baseParser.face.On(2, &SetVersions);
    for (unsigned i = 0; i < kPool; ++i) w.controllers[i].Make<kGeneric, kBehavior>(600 + 2 * i, 0x7c000000 + i * 0x100);
    drawfx::AddRange(w.canvas, sizeof w.canvas, 0x7b000000);
    drawfx::AddRange(w.data, sizeof w.data, 0x7b100000);
    drawfx::AddRange(w.record, sizeof w.record, 0x7b200000);
    w.connections.Drop();
    w.connections.Use(cells, 0x1107858);
}

int32_t Index(uint32_t off) { return int32_t(Word(w.self, off)); }
uint32_t Count() { return (Word(w.self, 0x14) - Word(w.self, 0x10)) / 4; }

void NoteObject()
{
    void *const self = w.self;
    drawfx::Note("words", {Word(self, 4), Word(self, 8), Word(self, 0xc), Word(self, 0x1c)});
    const uint32_t first = Word(self, 0x10);
    const uint32_t size = Count(), capacity = (Word(self, 0x18) - first) / 4;
    drawfx::Note("controllers", {size, capacity});
    for (uint32_t i = 0; i < size; ++i)
        drawfx::Note("controller at", drawfx::Ptr(*reinterpret_cast<const uint32_t *>(uintptr_t(first) + 4 * i)));
    drawfx::Note("held", {drawfx::Ptr(Word(self, 0x20)), drawfx::Ptr(Word(self, 0x24)), drawfx::Ptr(Word(self, 0x28)),
                          drawfx::Ptr(Word(self, 0x2c)), drawfx::Ptr(Word(self, 0x30))});
}

void NoteRefs()
{
    for (Fake *f : {&w.framework, &w.view, &w.director, &w.parserState, &w.fileParser, &w.bindings, &w.viewer, &w.ostream,
                    &w.istream, &w.path, &w.listener, &w.baseParser.base})
        drawfx::Note("refs", {f->id, uint32_t(f->refs)});
    for (Object &c : w.controllers) drawfx::Note("controller refs", {c.base.id, uint32_t(c.base.refs)});
}

bool gOriginal = false;

// Slot 13; on our side half the time the hooked body's adapter (0xcc2a00) instead of our table's slot.
void LogIdRange(void *self, bool adapter)
{
    nGZEvent::cAttributeIDRange range{};
    if (adapter && !gOriginal) cTSCameraControllerManagerAdapters::GetEventIds(self, nullptr, &range);
    else Call<void *>(self, 13, &range);
    unsigned steps = 0;
    while (steps < 12 && !range.mCurrent->IsEqual(range.mEnd)) {
        drawfx::Note("event id", range.mCurrent->Get());
        range.mCurrent->Next();
        ++steps;
    }
    drawfx::Note("event ids", steps);
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&range));
}

const char *Name(std::mt19937 &rng) { return rng() % 8 ? kNames[rng() % kNameCount] : "Nope"; }

enum Op : unsigned {
    kInit, kShutdown, kLoadConfig, kNext, kPrevious, kActivateByName, kSetActive, kAdd, kRemove, kSetViewer, kUpdate,
    kHold, kUnhold, kTranslate, kClearColor, kSave, kLoad, kParam, kGetters, kCanvas, kViewerUpdated, kOtherEvent,
    kQuery, kCounts, kConnect, kBehaviorOps, kEventIds, kEventAttribute, kOpCount
};

void RunOp(std::mt19937 &rng, unsigned op, bool &inited)
{
    void *const self = w.self;
    const uint32_t count = Count();
    const int32_t active = Index(0x1c);
    // The draws the handlers read.
    w.applyCount = rng() % 4;
    for (unsigned &a : w.apply) a = rng() % kPool;
    for (uint32_t &c : w.clear) c = rng() % 3 ? rng() : rng() % 4;
    w.version = uint8_t(rng() % 3 ? 1 : rng() % 4);
    w.loadName = Name(rng);
    w.fileParser.Returns(10, rng() % 3 == 0);
    w.bindings.Returns(3, rng() % 2);
    for (Object &c : w.controllers) {
        c.face.Returns(10, rng() % 2);
        c.face.Returns(11, rng() % 2);
    }
    switch (op) {
    case kInit:
        drawfx::Note("init", uint32_t(Call<bool>(self, 15)));
        inited = true;
        break;
    case kShutdown:
        drawfx::Note("shutdown", uint32_t(Call<bool>(self, 16)));
        inited = false;
        break;
    case kLoadConfig:
        if (inited) Call<void>(self, 17, static_cast<void *>(&w.path));
        break;
    case kNext: Call<void>(self, 18); break;
    case kPrevious: Call<void>(self, 19); break;
    case kActivateByName: drawfx::Note("activate", uint32_t(Call<bool>(self, 20, Name(rng)))); break;
    case kSetActive: Call<void>(self, 21, int32_t(rng() % (count + 2)) - 2); break;
    case kAdd: Call<void>(self, 22, static_cast<void *>(&w.controllers[rng() % kPool].word0)); break;
    case kRemove: {
        if (!count) break;
        int32_t index = int32_t(rng() % count);
        if (active == int32_t(count) - 1 && index < active) index = active; // narrowing (the header)
        Call<void>(self, 23, index);
        break;
    }
    case kSetViewer: Call<void>(self, 24, rng() % 4 ? static_cast<void *>(&w.viewer) : nullptr); break;
    case kUpdate: {
        static constexpr uint32_t kMs[] = {0, 33, 99, 100, 101, 5000};
        Call<void>(self, 25, rng() % 6 ? kMs[rng() % 6] : rng());
        break;
    }
    case kHold: Call<void>(self, 26); break;
    case kUnhold: Call<void>(self, 27); break;
    case kTranslate:
        for (uint32_t &r : w.record) r = rng();
        drawfx::Note("translate", uint32_t(uint8_t(Call<bool>(self, 28, static_cast<void *>(w.record)))));
        break;
    case kClearColor: {
        if (!Word(self, 0x24)) break; // narrowing (the header)
        static constexpr uint8_t kLevels[] = {0, 1, 127, 128, 254, 255};
        const uint8_t r = kLevels[rng() % 6], g = uint8_t(rng()), b = kLevels[rng() % 6];
        Call<void>(self, 29, r, g, b);
        break;
    }
    case kSave: drawfx::Note("save", uint32_t(uint8_t(Call<bool>(self, 30, static_cast<void *>(&w.ostream))))); break;
    case kLoad: drawfx::Note("load", uint32_t(uint8_t(Call<bool>(self, 31, static_cast<void *>(&w.istream))))); break;
    case kParam: Call<void>(self, 32, Name(rng), uint32_t(rng())); break;
    case kGetters: {
        drawfx::Note("viewer", drawfx::Ptr(Call<uint32_t>(self, 33)));
        drawfx::Note("count", Call<uint32_t>(self, 34));
        drawfx::Note("find", uint32_t(Call<int32_t>(self, 35, Name(rng))));
        const uint32_t index = rng() % 4 ? rng() % (count + 2) : uint32_t(-1 - int32_t(rng() % 3));
        drawfx::Note("controller", {index, drawfx::Ptr(Call<uint32_t>(self, 36, index))});
        drawfx::Note("active", drawfx::Ptr(Call<uint32_t>(self, 37)));
        drawfx::Note("index", Call<uint32_t>(self, 38));
        drawfx::Note("held", uint32_t(uint8_t(Call<bool>(self, 39))));
        drawfx::Note("previous", drawfx::Ptr(Call<uint32_t>(self, 40)));
        break;
    }
    case kCanvas: {
        static constexpr uint32_t kCodes[] = {1, 2, 0, 3};
        w.canvas[0] = rng();
        w.canvas[1] = rng() % 5 ? kCodes[rng() % 4] : rng();
        Call<void>(self, 3, M::kCanvasEvent, uint32_t(rng()), static_cast<void *>(w.canvas), uint32_t(rng()));
        break;
    }
    case kViewerUpdated:
        for (uint32_t &d : w.data) d = rng();
        Call<void>(self, 3, M::kViewerUpdated, uint32_t(rng()), static_cast<void *>(w.data), uint32_t(rng()));
        break;
    case kOtherEvent:
        Call<void>(self, 3, rng() % 2 ? 0x5b51e806u : uint32_t(rng()), uint32_t(rng()), static_cast<void *>(nullptr),
                   uint32_t(rng()));
        break;
    case kQuery: {
        static constexpr uint32_t kIids[] = {cITSCameraControllerManager::kIid, 1, M::kIidBehavior2, M::kIidBehaviorType,
                                             0x12345678};
        const uint32_t iid = rng() % 6 ? kIids[rng() % 5] : uint32_t(rng());
        if (iid != cITSCameraControllerManager::kIid && rng() % 4 == 0) {
            drawfx::Note("query null", {iid, uint32_t(uint8_t(Call<bool>(self, 0, iid, static_cast<void **>(nullptr))))});
            break;
        }
        void *out = nullptr;
        const bool got = Call<bool>(self, 0, iid, &out);
        drawfx::Note("query", {iid, uint32_t(got), drawfx::Ptr(out)});
        if (got && iid != M::kIidBehaviorType) drawfx::Note("query release", Call<uint32_t>(self, 2));
        break;
    }
    case kCounts:
        drawfx::Note("addref", Call<uint32_t>(self, 1));
        if (Word(self, 8) > 1) drawfx::Note("release", Call<uint32_t>(self, 2));
        break;
    case kConnect: {
        const uint32_t events[] = {M::kViewerUpdated, M::kCanvasEvent, uint32_t(rng())};
        const uint32_t event = events[rng() % 3];
        Call<void>(self, rng() % 3 ? 8 : 9, event, static_cast<void *>(&w.listener), rng() % 4 ? event : uint32_t(rng()));
        break;
    }
    case kBehaviorOps:
        w.listener.Returns(4, rng() % 2);
        drawfx::Note("on query", uint32_t(uint8_t(Call<bool>(self, 4, M::kViewerUpdated, uint32_t(rng()), static_cast<void *>(w.data)))));
        drawfx::Note("ask", uint32_t(uint8_t(Call<bool>(self, 6, rng() % 2 ? M::kViewerUpdated : uint32_t(rng()), uint32_t(rng()),
                                                        static_cast<void *>(w.data)))));
        Call<void>(self, 7, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()));
        Call<void>(self, 10, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()));
        drawfx::Note("active bit", Call<uint32_t>(self, 11));
        drawfx::Note("event count", Call<uint32_t>(self, 12));
        break;
    case kEventIds: LogIdRange(self, rng() % 2); break;
    case kEventAttribute: {
        const uint32_t ids[] = {M::kViewerUpdated, M::kCanvasEvent, 0, uint32_t(rng())};
        nGZEvent::cEventAttribute a{};
        Call<void *>(self, 14, &a, ids[rng() % 4]);
        drawfx::Note("attribute", {a.mId, a.mName ? uint32_t(std::strlen(a.mName)) : 0xffffffffu, a.mCount, a.mTypeId,
                                   a.mKind, a.mDataSize});
        if (a.mName) drawfx::Note("attribute name", {uint32_t(uint8_t(a.mName[0])), uint32_t(std::strlen(a.mName))});
        break;
    }
    }
}

shape::DeleteRecorder *gDeletes = nullptr;

void Run(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    gOriginal = original;
    for (Object &c : w.controllers) c.face.Returns(12, kNames[rng() % kNameCount]);
    w.framework.value[0] = rng() % 5 != 0;
    *GameAddress<void *>(0x10c9378) = rng() % 6 ? &w.framework : nullptr;

    using Create = void *(__cdecl *)();
    void *const self = original ? reinterpret_cast<Create>(GameAddress<void>(0xcc3040))()
                                : static_cast<void *>(cTSCameraControllerManagerAdapters::Create());
    w.self = self;
    drawfx::AddRange(self, M::kSize, 0x7a000000);
    drawfx::Note("table is the side's", uint32_t(original ? Word(self, 0) == P(GameAddress<void>(0xeb88a0))
                                                           : !InImage(reinterpret_cast<void *>(uintptr_t(Word(self, 0))))));
    NoteObject();
    drawfx::Note("addref", Call<uint32_t>(self, 1));
    if (rng() % 3) w.connections.Listen(self, M::kViewerUpdated, w.listener, M::kViewerUpdated);

    bool inited = false;
    const unsigned ops = 6 + rng() % 40;
    for (unsigned i = 0; i < ops; ++i) {
        unsigned op = i == 0 && rng() % 4 ? unsigned(kInit) : rng() % (kOpCount + 8);
        if (op >= kOpCount) op = op % 4 == 0 ? kAdd : op % 4 == 1 ? kSetActive : op % 4 == 2 ? kLoadConfig : kUpdate;
        char step[48];
        std::snprintf(step, sizeof step, "op %u (%u)", i, op);
        sgfx::MarkStep(ctx, step);
        drawfx::Note("op", op);
        RunOp(rng, op, inited);
        NoteObject();
    }

    // The end: the last Release, or the deleting destructor (slot 41) with either flag.
    const unsigned end = rng() % 4;
    shape::DeleteRecorder &deletes = *gDeletes;
    deletes.Release();
    deletes.Begin();
    if (end < 2) {
        for (uint32_t left = Word(self, 8); left > 1; --left) Call<uint32_t>(self, 2);
        drawfx::Note("last release", Call<uint32_t>(self, 2));
    } else {
        Call<void *>(self, 41, uint32_t(end == 3));
    }
    deletes.End();
    drawfx::Note("end", {end, uint32_t(deletes.Count()), uint32_t(deletes.Deleted(self)),
                         uint32_t(deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, self, M::kSize))});
    if (end == 2) ::operator delete(self); // destroyed, not freed
    deletes.Release();
    NoteRefs();
    w.self = nullptr;
}

// The event registry (0xcc3550, a function-local static on each side), built before the sides run so its blocks are in
// neither side's heap: ours for real; the original's static planted with a copy of ours, its guards marked done (its
// first-use build cannot run in the harness; tests/sg_event_registries.cpp checks the two builds agree). Restored at the
// end.
class PlantedRegistry {
public:
    PlantedRegistry()
    {
        std::memcpy(saved_, GameAddress<void>(kMap), sizeof saved_);
        guards_[0] = *GameAddress<int32_t>(kMapGuard), guards_[1] = *GameAddress<int32_t>(kHolderGuard);
        once_ = *GameAddress<uint8_t>(kOnce);
        const nGZEvent::cEventAttributeMap *ours = nTS::behavior_copies::CameraControllerManagerRegistryFor(0, nullptr);
        placed_ = ::new (GameAddress<void>(kMap)) nGZEvent::cEventAttributeMap(*ours);
        *GameAddress<int32_t>(kMapGuard) = INT_MIN;
        *GameAddress<int32_t>(kHolderGuard) = INT_MIN;
        *GameAddress<uint8_t>(kOnce) = 1;
    }
    ~PlantedRegistry()
    {
        std::destroy_at(placed_);
        std::memcpy(GameAddress<void>(kMap), saved_, sizeof saved_);
        *GameAddress<int32_t>(kMapGuard) = guards_[0], *GameAddress<int32_t>(kHolderGuard) = guards_[1];
        *GameAddress<uint8_t>(kOnce) = once_;
    }
    PlantedRegistry(const PlantedRegistry &) = delete;
    PlantedRegistry &operator=(const PlantedRegistry &) = delete;

private:
    static constexpr uint32_t kMap = 0x110784c, kMapGuard = 0x1107854, kOnce = 0x110785c, kHolderGuard = 0x1107864;
    uint8_t saved_[sizeof(nGZEvent::cEventAttributeMap)];
    int32_t guards_[2];
    uint8_t once_;
    nGZEvent::cEventAttributeMap *placed_;
};

struct Scope {
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    svcfx::AllocatorScope allocator;
    PlantedRegistry registry;
    shape::DeleteRecorder deletes;
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    void *const framework = *GameAddress<void *>(0x10c9378);
    Scope() { gDeletes = &deletes; }
    ~Scope()
    {
        *GameAddress<void *>(0x10c9378) = framework;
        w.connections.Drop();
        gDeletes = nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

} // namespace

DIFF_TEST(TS_CameraControllerManager, 0xcc3040)
{
    Scope scope;
    sgfx::CheckSides(ctx, "camera controller manager", 600, &Build,
                     [&](bool original, std::mt19937 &rng) { Run(ctx, original, rng); });
}

// Every slot of ours (the 42 of the table) is our own code.
DIFF_TEST(TS_CameraControllerManager_Slots, 0xcc2930)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    void *const self = cTSCameraControllerManagerAdapters::Create();
    const auto *const table = *static_cast<void *const *const *>(self);
    for (unsigned i = 0; i < 42; ++i, ++ctx.cases)
        if (InImage(table[i])) ctx.Fail("slot %u is the image's", i);
    Call<void *>(self, 41, 1u);
}
