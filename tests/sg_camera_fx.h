#pragma once
// The camera controllers' shared fixture (lane 261123h; src/sg/cTSCameraGenericController.h): a controller built in a
// static buffer by either side's constructor, the world its bodies reach, and a dump of the object both sides compare.
// Every fake stands for a real producer or consumer in the image (named at each):
//   - listeners 500-502: behaviours connected to the controller's events (the camera controller manager connects its
//     viewers this way, 0xb4ab50's callees); kBehavior fakes answering cIAbstractBehaviorType with themselves;
//   - the framework 460 and its event service 461 (g_Framework 0x10c9378, GetSystemService 0x5b1e896f: what
//     GetEventManager 0xb46e10 asks when its cell 0x10fb3b8 is empty) and a real connection manager (sgfx::Manager);
//   - managers 470-471: what SetManager 0xb4da80 is given (the camera controller manager, kUnknown: only counted);
//   - the input device map 480: what RegisterBindings 0xb4d6b0 / 0xb475b0 is given (the controller manager's input map,
//     nGZEvent::cIInputDeviceMap: the base calls only slot 7 MapMotionKey, the Sims 1 override also slot 4 MapButton);
//   - a CopyParams 0xb4d9d0 source: a buffer with a parameter map at +0x9c (a derived controller's, as 0xb4d9d0 reads);
//   - the message walkers 0x1c0458 / 0x1c081e (the message server's register / unregister loops over a key set) stood
//     in on both sides by recorders;
//   - the class registry 0xb49da0 stood in on both sides by a test map (its own test: sg_camera_registry.cpp);
//   - the image's operator new 0x824632 patched to ours (GetEventIds' vector and iterators), the allocator service
//     (svcfx::AllocatorScope: the parameter map's nodes), the missing record 0x107a300 and the initial position
//     0x10fb3d8 planted with patterns (owned statics: the image's cells, one write covers both sides).
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"
#include "ts_services_fixture.h"
#include "vtable_faces.h"

#include "gz/cEventFaces.h"   // the query events' tables (LogQuery)
#include "vt_pairs.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "misc/UtilitiesC.h" // MessageIdSet
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/StringKeyParser.h"
#include "sg/cTSCameraGenericController.h"

#include <array>
#include <bit>
#include <cstring>
#include <new>
#include <random>
#include <set>

// Our compiler's tables for the class, each mapped to the image's of the same face. The two template-instance names
// (MT, ST) are the compiler's for the message target face (+0x70) and the template's own (+0x74). The aliases are
// global to the link: `GenCam` keeps them apart from cActiveAnimCamera's fixture's `Cam*`.
#define CAMFX_TABLES(X)                                                                                                    \
    X(GenCamVt, "??_7cTSCameraGenericController@@6B@", 0xe85bfc)                                                            \
    X(GenCamVtBehavior, "??_7cTSCameraGenericController@@6BcIAbstractBehavior@nGZEvent@@@", 0xe85c0c)                       \
    X(GenCamVtGeneric, "??_7cTSCameraGenericController@@6BcITSCameraGenericController@@@", 0xe85c4c)                        \
    X(GenCamVtMessage,                                                                                                        \
      "??_7cTSCameraGenericController@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                 \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85c9c)                                                                                                            \
    X(GenCamVtTemplate,                                                                                                       \
      "??_7cTSCameraGenericController@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                 \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85cb0)                                                                                                            \
    X(GenCamVbt, "??_8cTSCameraGenericController@@7B@", 0xe85cb4)                                                           \
    X(GenCamVbtGeneric, "??_8cTSCameraGenericController@@7BcITSCameraGenericController@@@", 0xe85cc8)                       \
    X(GenCamVbtTemplate, "??_8cTSCameraGenericController@@7BcGenericControllerV@@@", 0xe85cd0)
VTFACES_TABLES(CAMFX_TABLES);

namespace camfx {

using drawfx::Fake;
using drawfx::P;
using Controller = cTSCameraGenericController;
using ParamMap = Controller::ParamMap;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(CAMFX_TABLES, w, w); }

constexpr uint32_t kObjectTag = 0x7c000000, kDataTag = 0x7b000000, kSourceTag = 0x7a000000;
constexpr uint32_t kConnectionChanged = 0x5b51e806;

// ---- the object ----
alignas(16) inline uint8_t gObj[0x100];
inline uint32_t gData[4]; // the data pointer events carry

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gObj + offset); }
inline void *Face(unsigned offset) { return gObj + offset; }

// The side's constructor, most-derived (flag 1: the virtual bases too).
using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gObj, 0, sizeof gObj);
    const Ctor ctor = original ? ctx.Original<Ctor>(0xb4d290)
                               : reinterpret_cast<Ctor>(const_cast<void *>(CameraGenericControllerConstructor()));
    drawfx::Note("constructed", uint8_t(ctor(gObj, nullptr, 1) == gObj));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(Controller::kTemplateOffset), 0, 1, std::array<uint32_t, 1>{0}.data()); }

inline uint32_t Count() { return Word(0x7c) & 0x7fffffffu; }

// ---- the world ----
inline constexpr drawfx::Slot kFrameworkSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {0, drawfx::Ret::Int, false, "", ""},
    {0, drawfx::Ret::Int, false, "", ""},
    {3, drawfx::Ret::Int, true, "GetSystemService", "uui"},
};
inline constexpr drawfx::Iface kFramework{"cIGZFrameWork", 6, kFrameworkSlots};
inline constexpr drawfx::Slot kServiceSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {0, drawfx::Ret::Int, true, "GetConnectionManager", ""},
};
inline constexpr drawfx::Iface kService{"cIEventSystemService", 4, kServiceSlots};
// RegisterBindings' table: the event system's input device map (nGZEvent::cIInputDeviceMap, src/gz/cInputDeviceMap.h;
// its producer is the event system's input map, its consumer the controllers' RegisterBindings). Slot 4
// MapButton(key, modifiers, button, event, event body: its vtable word logged here, its value by MapButtonEvent);
// slot 7 MapMotionKey(the motion key by value, 5 words; event).
inline constexpr drawfx::Slot kBindingSlots[] = {
    {0, drawfx::Ret::Int, false, "", ""}, {0, drawfx::Ret::Int, false, "", ""}, {0, drawfx::Ret::Int, false, "", ""},
    {0, drawfx::Ret::Int, false, "", ""}, {5, drawfx::Ret::Int, true, "MapButton", "uuuuW1"},
    {0, drawfx::Ret::Int, false, "", ""}, {0, drawfx::Ret::Int, false, "", ""},
    {6, drawfx::Ret::Int, true, "MapMotionKey", "uuuuuu"},
};
inline constexpr drawfx::Iface kBindingTable{"cIInputDeviceMap", 8, kBindingSlots};
// MapButton's event body past its vtable: a cScalarEvent's value (a null event has none, so nothing is read).
inline uint32_t MapButtonEvent(Fake &, const uint32_t *a)
{
    const auto *body = reinterpret_cast<const uint32_t *>(uintptr_t(a[4]));
    if (body && !vtpair::IsTable(body[0], nGZEvent::cNullEvent::kVTable))
        drawfx::Note("event value", body[1]);
    return 0;
}

struct World {
    Fake listeners[3]; // 500-502
    Fake framework;    // 460
    Fake service;      // 461
    Fake managers[2];  // 470-471
    Fake bindings;     // 480
    sgfx::Manager manager;
    nGZEvent::cEventAttributeMap map; // the registry's stand
    uint32_t events[4];
    uint8_t source[0xa4]; // CopyParams' source: a ParamMap at +0x9c
    bool sourceBuilt = false;
    uint32_t keys[6];                // parameter keys (crc32 of kParamNames) and others
};
inline World w;

// Names HasParam / GetParam are asked (the crc32 of the first four are among the keys the source may hold).
inline const char *const kParamNames[] = {"ZoomSpeed", "rotatespeed", "MinPitch", "MAXDIST", "Unknown", ""};

inline ParamMap &SourceParams() { return *reinterpret_cast<ParamMap *>(w.source + Controller::kSourceParamsOffset); }
inline void DropSource()
{
    if (w.sourceBuilt) SourceParams().~ParamMap();
    w.sourceBuilt = false;
}

inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (!self.value[0] || a[0] != 0x5b1e896f) return 0;
    ++w.service.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &w.service;
    return 1;
}
inline uint32_t ListenerEvent(Fake &, const uint32_t *a)
{
    drawfx::Note("heard", {a[0], a[1], drawfx::Norm(a[2]), drawfx::Norm(a[3])});
    return 0;
}
inline nGZEvent::cEventAttributeMap *__cdecl StandRegistry(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(attribute);
    drawfx::Note("registry", {id, words[0], words[2], words[3], words[4], words[5]});
    return &w.map;
}
// The message server's key-set walks (0x1c0458 register, 0x1c081e unregister): the set, the target, the ids.
inline uint32_t __fastcall StandWalk5(void *self, void *, uint32_t arg, void *obj)
{
    drawfx::Note("walk5", {drawfx::Norm(P(self)), drawfx::Norm(arg), drawfx::Norm(P(obj))});
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(self)) drawfx::Note("walk5 id", id);
    return 0;
}
inline void __fastcall StandWalk6(void *self, void *, uint32_t arg, void *obj)
{
    drawfx::Note("walk6", {drawfx::Norm(P(self)), drawfx::Norm(arg), drawfx::Norm(P(obj))});
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(self)) drawfx::Note("walk6 id", id);
}
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }

// For a whole test: the allocator service, the patches and stand-ins, the planted missing record. Build once per test.
struct Scope {
    svcfx::AllocatorScope allocator;
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&GameNew)};
    shape::StandIn walk5{0x1c0458, &MessageIdSet::AddNotifications, &StandWalk5};
    shape::StandIn walk6{0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6};
    shape::StandIn registry{0xb49da0, &cTSCameraGenericControllerBehaviorTraits::RegistryFor, &StandRegistry};
    uint32_t savedMissing[6];
    Scope()
    {
        std::memcpy(savedMissing, GameAddress<void>(0x107a300), sizeof savedMissing);
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(0x107a300)[i] = 0x5ec0de00 + i;
    }
    ~Scope()
    {
        std::memcpy(GameAddress<void>(0x107a300), savedMissing, sizeof savedMissing);
        DropSource();
        w.manager.Drop();
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

inline float Quarter(std::mt19937 &rng) { return float(int(rng() % 17) - 8) * 0.25f; }

// A heading index far outside the list, either sign. The cameras wrap one a list length per turn (SetHeadingIndex
// 0xb4b5b0, Update 0xb4c1b0, the bookmarks' restore), so a whole-range word cost up to 2^31 turns, seconds a call on
// each side; within +-2^16 the wraps are just as many-turned and every compare and sum the same (the sum toward the
// list never overflows), at most 2^16 turns.
inline uint32_t FarIndex(std::mt19937 &rng) { return uint32_t(int32_t(rng() % 0x20001) - 0x10000); }

// Each side's world. The manager cell: mode 0 the manager, mode 1 null and the service answers it.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 31u + 7u);
    drawfx::AddRange(gObj, sizeof gObj, kObjectTag);
    drawfx::AddRange(gData, sizeof gData, kDataTag);
    drawfx::AddRange(w.source, sizeof w.source, kSourceTag);
    for (unsigned i = 0; i < 3; ++i) {
        w.listeners[i].Reset<sgfx::kBehavior>(500 + i);
        w.listeners[i].AddFace(nGZEvent::cIAbstractBehaviorType::kIid, w.listeners[i]);
        w.listeners[i].On(3, &ListenerEvent);
        w.listeners[i].Returns(4, uint32_t(rng() % 3 != 0));
    }
    w.framework.Reset<kFramework>(460);
    w.framework.On(5, &FrameworkGetService);
    w.framework.value[0] = 1;
    w.service.Reset<kService>(461);
    for (unsigned i = 0; i < 2; ++i) w.managers[i].Reset<sgfx::kUnknown>(470 + i);
    w.bindings.Reset<kBindingTable>(480);
    w.bindings.On(4, &MapButtonEvent);
    w.manager.Drop();
    w.manager.Use(cells, cTSCameraGenericControllerBehaviorTraits::kEventManagerCell);
    w.service.Returns(3, static_cast<const void *>(w.manager.manager));
    cells.Set(0x10c9378, &w.framework);
    if (rng() % 2) cells.Set(cTSCameraGenericControllerBehaviorTraits::kEventManagerCell, 0u);
    for (uint32_t &e : w.events) e = rng() % 4 ? camevents::kViewerUpdated.mId + rng() % 2 : kConnectionChanged;
    // The registry: some of the events, a camera event, random ones.
    w.map.clear();
    const unsigned records = rng() % 5;
    for (unsigned k = 0; k < records; ++k) {
        nGZEvent::cEventAttribute a{};
        uint32_t *words = reinterpret_cast<uint32_t *>(&a);
        for (unsigned i = 0; i < 6; ++i) words[i] = rng();
        w.map[k == 0 ? w.events[0] : rng() % 2 ? camevents::kZoomIn.mId : rng()] = a;
    }
    // The initial position (0x10fb3d8): quarter steps.
    for (unsigned i = 0; i < 3; ++i) cells.Set(0x10fb3d8 + 4 * i, std::bit_cast<uint32_t>(Quarter(rng)));
    // The parameter keys and CopyParams' source.
    for (unsigned i = 0; i < 6; ++i)
        w.keys[i] = i < 4 ? StringKeyParser::Crc32(kParamNames[i], 1) : rng() % 2 ? rng() : 0;
    DropSource();
    std::memset(w.source, 0xcd, sizeof w.source);
    new (&SourceParams()) ParamMap();
    w.sourceBuilt = true;
    const unsigned params = rng() % 5;
    for (unsigned k = 0; k < params; ++k) SourceParams()[w.keys[rng() % 6]] = rng();
}

// The object's state (words that are ours map to the image's tables).
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x04u, 0x08u, 0x5cu, 0x64u, 0x68u, 0x70u, 0x74u, 0x78u})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x58), Word(0x60), Word(0x6c), Word(0x7c)});
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text", cap > 15 ? *reinterpret_cast<const char **>(gObj + 0xc) : reinterpret_cast<const char *>(gObj + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    const ParamMap &params = *reinterpret_cast<const ParamMap *>(gObj + 0x48);
    drawfx::Note("params", {uint8_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : params) drawfx::Note("param", {k, v});
    const std::set<uint32_t> &ids = *reinterpret_cast<const std::set<uint32_t> *>(gObj + 0x50);
    drawfx::Note("message ids", {uint8_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : ids) drawfx::Note("message id", id);
}

inline void NoteWorld()
{
    drawfx::Note("refs", {uint32_t(w.service.refs), uint32_t(w.framework.refs), uint32_t(w.listeners[0].refs),
                          uint32_t(w.listeners[1].refs), uint32_t(w.listeners[2].refs), uint32_t(w.managers[0].refs),
                          uint32_t(w.managers[1].refs)});
    drawfx::Note("cell", drawfx::Norm(*GameAddress<uint32_t>(cTSCameraGenericControllerBehaviorTraits::kEventManagerCell)));
}

// A walked and released id range (GetEventIds).
inline void NoteIdRange(nGZEvent::cAttributeIDRange range)
{
    unsigned steps = 0;
    while (steps < 8 && !range.mCurrent->IsEqual(range.mEnd)) {
        drawfx::Note("id", range.mCurrent->Get());
        range.mCurrent->Next();
        ++steps;
    }
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&range));
}

} // namespace camfx

// ==== cTSCameraSmoothSims1Controller (lane 261123q; src/sg/cTSCameraSmoothSims1Controller.h) ====
// The Sims 1 camera built in a static buffer (0x47c bytes) by either side's constructor, over camfx's world (the generic
// controller's bodies it inherits reach the same fakes), plus the fakes its own bodies reach:
//   - the message server 490 at its cell 0x10f5198 (GetMessageServer, src/gz/cGZClipboardManagerClipboard.h): Shutdown
//     0xb4bbe0 calls its RemoveNotification (slot 6) for both messages;
//   - followed objects 510-511: what SetFollowTarget 0xb4b960 is given (the lot's camera code passes a sim or object;
//     kUnknown: only counted); the resolved object 512 planted at +0x1c0 (the producer is Update 0xb4c1b0, which
//     resolves the followed part into a counted object; SetFollowTarget / SetFollowEnabled release it);
//   - held references 513-514 planted at +0x188 / +0x440 (their producers are EnableMessages 0xb4ac70's marker and
//     Init 0xb48cc0's effects manager; the consumer is the destructor's release);
//   - the class registry 0xb49e80 stood in on both sides by a test map (its own test: sg_camera_sims1_registry.cpp);
//   - float lists (cTSCameraFloatVector, the allocator service's) the settings slots copy;
//   - the missing record 0x1079b20 and the zero point 0x10fb378 planted with patterns (owned statics: the image's cells).
// Both sides' objects carry copies of their own tables (InstallTables); a caller's test may replace the behaviour face's
// OnQuery there by a logger (s1fx::LogQuery).
#include "gz/cEventFaces.h"                  // the query events' tables
#include "gz/cGZClipboardManagerClipboard.h" // kMessageServerCell
#include "rz/cRZMessage2Standard.h"          // the message face's messages' table
#include "sg/cTSCameraSmoothSims1Controller.h"

#include <optional>

#define S1CAM_TABLES(X)                                                                                                    \
    X(S1CamVt, "??_7cTSCameraSmoothSims1Controller@@6BcTSCameraGenericController@@@", 0xe859dc)                             \
    X(S1CamVtTarget, "??_7cTSCameraSmoothSims1Controller@@6BcIGZMessageTarget@@@", 0xe85a18)                                \
    X(S1CamVtBehavior, "??_7cTSCameraSmoothSims1Controller@@6BcIAbstractBehavior@nGZEvent@@@", 0xe85a2c)                    \
    X(S1CamVtGeneric, "??_7cTSCameraSmoothSims1Controller@@6BcITSCameraGenericController@@@", 0xe85a6c)                     \
    X(S1CamVtMessage,                                                                                                      \
      "??_7cTSCameraSmoothSims1Controller@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                             \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85abc)                                                                                                            \
    X(S1CamVtTemplate,                                                                                                     \
      "??_7cTSCameraSmoothSims1Controller@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                             \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85ad0)                                                                                                            \
    X(S1CamVtSettings, "??_7cTSCameraSmoothSims1Controller@@6BcITSCameraSmoothSims1Controller@@@", 0xe85ad8)                \
    X(S1CamVbt, "??_8cTSCameraSmoothSims1Controller@@7B@", 0xe85b54)                                                        \
    X(S1CamVbtGeneric, "??_8cTSCameraSmoothSims1Controller@@7BcITSCameraGenericController@@@", 0xe85b6c)                    \
    X(S1CamVbtTemplate, "??_8cTSCameraSmoothSims1Controller@@7BcGenericControllerV@@@", 0xe85b74)                           \
    X(S1CamVbtSettings, "??_8cTSCameraSmoothSims1Controller@@7BcITSCameraSmoothSims1Controller@@@", 0xe85b84)
VTFACES_TABLES(S1CAM_TABLES);

// ==== cTSCameraSmoothSims1Controller's second part (lane 261123u; src/sg/cTSCameraSmoothSims1Motion.cpp) ====
// The fakes the bookmark, saved-state and placing bodies reach, each standing for the image's producer or consumer:
//   - the message server 520 at its cell 0x10f519c (GetCachedMessageServer 0x9c5a89, ours on both sides once the cell is
//     set): CaptureBookmark 0xb4a920 sends its message through slot 3 MessageSend, logged by content (the message's
//     words +4..+0x28, cRZMessage2Standard; word 0 is each side's own table);
//   - the message's block from the game's heap (RZMemory::Malloc, freed by its last Release) on each side;
//   - the output stream 521 (cIGZOStream: what the camera controller manager's save passes to generic slot 10): its
//     setters log the value and answer true; the point's three floats come through the image's 0x1a82a0;
//   - the scene nodes 530-532 (cICompositionTreeNode: what the viewer passes to generic slot 8, a node of the lot's
//     scene): a chain node 530 -> 531 -> 532 by GetParent (slot 34), the chain's length drawn per seed;
//   - GrowByShapeBounds 0xae7d00 (ours: nGZSceneGraph::GrowByShapeBounds) stood in on both sides: logs the box it is
//     given, the flag and the two nodes, and leaves the box empty or writes a drawn one;
//   - a controller that is not a Sims 1 one (540: what the manager passes CopyStateFrom 0xb49360 when it switches from
//     another camera) and the up vector 0x10fb36c (ComputePose 0xb4cec0; the image's XC entry 677 sets it).
#include "ifaces/cIGZOStream.h"
#include "sg/SGUtilities.h"

#include <algorithm>

namespace s1m {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kServer2Cell = 0x10f519c;

inline constexpr Slot kServer2Slots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},  {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},           {1, Ret::Int, true, "MessageSend", "G10"},
    {2, Ret::Int, true, "MessagePost", "G10b"},   {2, Ret::Int, true, "AddNotification", "au"},
    {2, Ret::Int, true, "RemoveNotification", "au"},
};
inline constexpr drawfx::Iface kServer2{"cIGZMessageServer2", 7, kServer2Slots, false, drawfx::kTestTable};

inline constexpr Slot kOStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {1, Ret::Int, true, "SetUint8", "b"},
    {1, Ret::Int, true, "SetSint16", "u"},       {1, Ret::Int, true, "SetUint16", "u"},
    {1, Ret::Int, true, "SetSint32", "u"},       {1, Ret::Int, true, "SetUint32", "u"},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "SetFloat32", "f"},      {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "SetRZCharStr", "s"},    {1, Ret::Int, true, "SetGZStr", "a"},
    {1, Ret::Int, true, "SetGZSerializable", "a"}, {2, Ret::Int, true, "SetVoid", "au"},
    {0, Ret::Int, true, "GetError", ""},
};
inline constexpr drawfx::Iface kOStream{"cIGZOStream", 19, kOStreamSlots, false, drawfx::kTestTable};

// The input stream 523 (cIGZIStream, src/rz/cRZIStream.h: what the camera controller manager's load passes to generic
// slot 11, LoadState 0xb48f30): Skip answers the count; each getter used (GetUint8 5, GetSint32 8, GetUint32 9,
// GetFloat32 12, as cRZIStream reads its buffer) logs where it writes, writes the next word of the test's script (the
// byte getter its low byte; 0 past the script's end, which the test's whole scripts never reach) and answers true. The point's
// three floats come through the image's 0x1a81f0 (three GetFloat32).
inline constexpr Slot kIStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {1, Ret::Int, true, "Skip", "u"},
    {0, Ret::Int, false, "", ""},                {1, Ret::Int, true, "GetUint8", "a"},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "GetSint32", "a"},       {1, Ret::Int, true, "GetUint32", "a"},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "GetFloat32", "a"},
};
inline constexpr drawfx::Iface kIStream{"cIGZIStream", 13, kIStreamSlots, false, drawfx::kTestTable};

template <size_t N> constexpr std::array<Slot, N> NodeTable()
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    t[34] = {0, Ret::Int, true, "GetParent", ""};
    return t;
}
inline constexpr auto kNodeSlots = NodeTable<35>();
inline constexpr drawfx::Iface kNode{"cICompositionTreeNode", 35, kNodeSlots.data(), false, drawfx::kTestTable};

// The viewer node 524 (cITransformNode, src/sg/SGNodeInterfaces.h: what the viewer passes settings slot 28, SetPose
// 0xb4bce0, its camera's transform node): slot 53 GetLocalTransform writes the test's drawn transform through its hidden
// pointer and answers it (as the transform templates' 0xa3b220 copies theirs out); slot 63 SetTransform logs the 7 floats.
constexpr std::array<Slot, 64> ViewerTable()
{
    std::array<Slot, 64> t = NodeTable<64>();
    t[53] = {1, Ret::Int, true, "GetLocalTransform", "a"};
    t[63] = {1, Ret::Int, true, "SetTransform", "F7"};
    return t;
}
inline constexpr auto kViewerSlots = ViewerTable();
inline constexpr drawfx::Iface kViewer{"cITransformNode", 64, kViewerSlots.data(), false, drawfx::kTestTable};

inline constexpr Slot kOtherSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""}};
inline constexpr drawfx::Iface kOther{"cIAbstractBehavior", 3, kOtherSlots, false, drawfx::kTestTable};

// A camera controller that is not a Sims 1 one, as CopyStateFrom 0xb49360 reaches it (the manager passes the camera it
// switches from): a vbptr at +4 whose first virtual base is its behaviour face, the fake 540, whose QueryInterface answers
// false and writes nothing.
struct OtherController {
    uint32_t word0;
    const int32_t *vbptr;
    int32_t vbtable[2];
    Fake behavior; // 540
};

// The common system as Init 0xb48cc0 asks for it (cTSCommonSystem, src/ts/cTSCommonSystem.h, the framework's service
// 0x8af76dc8): slot 4 GetEffectsManager answers its member +0x28 uncounted (the test sets what: Returns(4, ...)).
inline constexpr Slot kCommonSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},     {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},              {0, Ret::Int, true, "GetCameraControllerManager", ""},
    {0, Ret::Int, true, "GetEffectsManager", ""},
};
inline constexpr drawfx::Iface kCommon{"cITSCommonSystem", 5, kCommonSlots, false, drawfx::kTestTable};
constexpr uint32_t kCommonServiceId = 0x8af76dc8;

struct World {
    Fake server;   // 520
    Fake ostream;  // 521
    Fake common;   // 522
    Fake istream;  // 523
    Fake viewer;   // 524
    float local[7]; // what the viewer's GetLocalTransform hands out
    uint32_t input[128]; // the input stream's script, read from inputAt on
    unsigned inputCount, inputAt;
    Fake nodes[3]; // 530-532
    float box[6];  // what the bounds stand-in writes (or nothing: empty)
    bool boxEmpty;
    OtherController other;
};
inline World s1mw;

// The up vector 0x10fb36c ComputePose 0xb4cec0 looks with: the image's XC entry 677 copies (0, 0, 1) there (the harness
// runs no initialiser), so it is set here; sometimes tilted.
constexpr uint32_t kUpCell = 0x10fb36c;

inline void __cdecl StandGrow(float *box, int32_t skipFlag, nGZSceneGraph::cICompositionTreeNode *frame,
                             nGZSceneGraph::cICompositionTreeNode *node)
{
    drawfx::Note("grow", {uint32_t(skipFlag), drawfx::Norm(P(frame)), drawfx::Norm(P(node))});
    for (unsigned i = 0; i < 6; ++i) drawfx::NoteFloat("grow box in", box[i]);
    if (!s1mw.boxEmpty)
        for (unsigned i = 0; i < 6; ++i) box[i] = s1mw.box[i];
}

// The framework's GetSystemService (cGZFramework, as camfx's fake): the common system, counted, for its id (the app
// always has it); other ids as camfx's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (!self.value[0] || a[0] != kCommonServiceId) return camfx::FrameworkGetService(self, a);
    ++s1mw.common.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &s1mw.common;
    return 1;
}

// The input stream's getters: the script's next word written (a byte for GetUint8), true answered.
inline uint32_t NextInput()
{
    return s1mw.inputAt < s1mw.inputCount ? s1mw.input[s1mw.inputAt++] : 0u;
}
inline uint32_t GetByte(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint8_t *>(uintptr_t(a[0])) = uint8_t(NextInput());
    return 1;
}
inline uint32_t GetWord(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = NextInput();
    return 1;
}

// The viewer's GetLocalTransform: the drawn transform written through the hidden pointer, which is answered.
inline uint32_t GetLocal(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), s1mw.local, sizeof s1mw.local);
    return a[0];
}

// For a whole test.
struct Scope {
    shape::StandIn grow{0xae7d00u, &nGZSceneGraph::GrowByShapeBounds, &StandGrow};
};

// Each side's fakes (after drawfx::ResetAll): `depth` nodes chained 530 -> 531 -> ... (1-3), the box drawn.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 61u + 5u);
    s1mw.server.Reset<kServer2>(520);
    cells.Set(kServer2Cell, &s1mw.server);
    s1mw.ostream.Reset<kOStream>(521);
    for (unsigned s : {5u, 6u, 7u, 8u, 9u, 12u, 14u, 15u, 16u, 17u}) s1mw.ostream.Returns(s, 1u);
    s1mw.common.Reset<kCommon>(522);
    camfx::w.framework.On(5, &FrameworkGetService);
    s1mw.istream.Reset<kIStream>(523);
    s1mw.istream.Returns(3, 64u);
    s1mw.istream.On(5, &GetByte);
    for (unsigned s : {8u, 9u, 12u}) s1mw.istream.On(s, &GetWord);
    s1mw.viewer.Reset<kViewer>(524);
    s1mw.viewer.On(53, &GetLocal);
    std::fill(std::begin(s1mw.local), std::end(s1mw.local), 0.0f);
    s1mw.inputCount = s1mw.inputAt = 0;
    std::fill(std::begin(s1mw.input), std::end(s1mw.input), 0u);
    const unsigned depth = 1 + rng() % 3;
    for (unsigned i = 0; i < 3; ++i) s1mw.nodes[i].Reset<kNode>(530 + i);
    for (unsigned i = 0; i + 1 < depth; ++i) s1mw.nodes[i].Returns(34, &s1mw.nodes[i + 1]);
    s1mw.boxEmpty = rng() % 4 == 0;
    for (unsigned i = 0; i < 3; ++i) {
        const float a = float(int(rng() % 81) - 40) * 0.25f, b = float(int(rng() % 81) - 40) * 0.25f;
        // mostly ordered corners; sometimes one axis inverted (the "nothing in them" test of each axis)
        const bool invert = rng() % 6 == 0;
        s1mw.box[i] = invert ? (std::max)(a, b) + 1.0f : (std::min)(a, b);
        s1mw.box[3 + i] = invert ? (std::min)(a, b) : (std::max)(a, b);
    }
    OtherController &o = s1mw.other;
    o.word0 = 0;
    o.vbptr = o.vbtable;
    o.vbtable[0] = 0;
    o.vbtable[1] = int32_t(P(&o.behavior) - P(&o.vbptr));
    o.behavior.Reset<kOther>(540);
    const bool tilted = rng() % 5 == 0;
    const float up[3] = {tilted ? camfx::Quarter(rng) * 0.5f : 0.0f, tilted ? camfx::Quarter(rng) * 0.5f : 0.0f, 1.0f};
    for (unsigned i = 0; i < 3; ++i) cells.Set(kUpCell + 4 * i, std::bit_cast<uint32_t>(up[i]));
}

inline uint32_t Node() { return P(&s1mw.nodes[0]); }
inline uint32_t Other() { return P(&s1mw.other); }
inline uint32_t OStream() { return P(&s1mw.ostream); }
inline uint32_t IStream() { return P(&s1mw.istream); }
inline uint32_t Viewer() { return P(&s1mw.viewer); }
inline void Input(uint32_t word) { s1mw.input[s1mw.inputCount++] = word; }

} // namespace s1m

// ---- lane 261124c: CopyParams 0xb4aef0 and EnableMessages 0xb4ac70's world ----
// Every fake stands for what the game hands these bodies:
//   - the settings 550: the property manager's string-keyed set (cGZPropertySetString, src/gz/cGZPropertySet.h), what the
//     framework's GetSystemService(0x0ac1887e, 0x4bb0d269) answers. Its GetPropertyValue 0x1bf69a finds the key and has
//     the caller's any assign itself from the stored value (cGZPropertyTable::EntryValueInto, 0x1bf626's body): the fake
//     notes the key text and the any's type (its slot 4, each side's own any), and writes a present key's value into
//     the any (+4: AnyFloat32's float, AnyBoolean's byte), answering whether it was found. The game always registers
//     the property manager, so the framework always answers it (the bodies use it unchecked);
//   - the parameter block: cTSCameraSims1Params (src/sg/cTSCameraSmoothSims1Controller.h), what the camera controller
//     manager hands generic slot 4 for a Sims 1 camera: lists, values and an ini parameter map (crc32 of the name);
//   - the viewer 551: what the camera controller manager passes EnableMessages as its context (a composition tree node);
//     its slot 31 answers the scene 552 (or null) the centre-of-interest marker is added to (AddChild, slot 45);
//   - the director 553 (GZCOM 0x1ae18d stood in, as tests/sg_utilities_lightbounds.cpp does): its
//     GetClassObject (slot 3) makes shape-reference nodes (markers 560-575: slot 34 GetParent, 94 AddShape) and shapes
//     (580-595: slot 35 BindMaterialToAllSubsets, 41 AddPart), counted; MakeSphereMesh 0xaf05b0 (ours, verified) stood
//     in by a recorder handing out counted meshes 600-615 (or null);
//   - the parent 556: a marker's parent node (RemoveChild, slot 46).
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "rz/StaticGetters.h"   // GZCOM

#include <optional>

namespace s1c {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using Params = cTSCameraSims1Params;

constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr uint32_t kShapeRefClass = 0x65245517, kShapeRefIid = 0xa516cd10;
constexpr uint32_t kShapeClass = 0xfc6eb1f7, kShapeIid = 0x3c6eb1f0;
constexpr unsigned kMade = 16;

constexpr std::array<Slot, 10> SettingsTable()
{
    std::array<Slot, 10> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    t[9] = {2, Ret::Int, true, "GetPropertyValue", "aa"};
    return t;
}
inline constexpr auto kSettingsSlots = SettingsTable();
inline constexpr drawfx::Iface kSettings{"cIGZPropertySetString", 10, kSettingsSlots.data(), false, drawfx::kTestTable};

template <size_t N> constexpr std::array<Slot, N> NodeSlots(std::initializer_list<std::pair<unsigned, Slot>> extra)
{
    std::array<Slot, N> t = s1m::NodeTable<N>();
    for (const auto &[i, s] : extra) t[i] = s;
    return t;
}
inline constexpr auto kViewerSlots = NodeSlots<35>({{31, {0, Ret::Int, true, "GetFromParent31", ""}}});
inline constexpr drawfx::Iface kViewer{"cICompositionTreeNode", 35, kViewerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSceneSlots = NodeSlots<47>({{45, {1, Ret::Int, true, "AddChild", "a"}},
                                                   {46, {1, Ret::Int, true, "RemoveChild", "a"}}});
inline constexpr drawfx::Iface kScene{"cICompositionTreeNode", 47, kSceneSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kMarkerSlots = NodeSlots<95>({{64, {1, Ret::Int, true, "SetTranslation", "F3"}}, // Update 0xb4c1b0
                                                    {94, {1, Ret::Int, true, "AddShape", "a"}}});
inline constexpr drawfx::Iface kMarker{"cIShapeRefNode", 95, kMarkerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kShapeSlots = NodeSlots<42>({{35, {1, Ret::Int, true, "BindMaterialToAllSubsets", "s"}},
                                                   {41, {2, Ret::Int, true, "AddPart", "au"}}});
inline constexpr drawfx::Iface kShape{"cIShape", 42, kShapeSlots.data(), false, drawfx::kTestTable};
// The viewer-ref node 557 settings slot 15, PlaceFromViewer 0xb495b0, is handed (nGZSceneGraph::cIViewerRefNode,
// sg/cIViewerRefNode.h; in the game the scene's viewer, a cViewerRefNode): slot 139 GetEntry answers the test's entry
// (sg/cViewerRefNodeImpl.h: only its field of view +0x3c drawn), slot 140 GetView writes the test's drawn view (a
// position and a rotation quaternion, cRigidTransform) through its first argument and answers it, as
// cViewerRefNodeImpl::GetView (sg/cViewerRefNodeView.cpp) copies the entry's view out.
inline constexpr auto kViewerRefSlots = NodeSlots<141>({{139, {1, Ret::Int, true, "GetEntry", "u"}},
                                                        {140, {2, Ret::Int, true, "GetView", "au"}}});
inline constexpr drawfx::Iface kViewerRef{"cIViewerRefNode", 141, kViewerRefSlots.data(), false, drawfx::kTestTable};
inline constexpr Slot kDirectorSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {3, Ret::Int, true, "GetClassObject", "uua"},
};
inline constexpr drawfx::Iface kDirector{"cIGZCOM", 4, kDirectorSlots, false, drawfx::kTestTable};

// The ini parameters CopyParams asks about (its globals 0x107a298..), and one it does not.
inline const char *const kIniNames[] = {
    "defaultminchange",          "keyboardrotationspeed",         "keyboardrotationlerpsteps",
    "keyboardrotationlerpminchange", "keyboardtranslationspeed",  "keyboardtranslationlerpsteps",
    "keyboardtranslationlerpminchange", "keyboardzoomspeed",      "keyboardzoomlerpsteps",
    "keyboardzoomlerpminchange", "keyboardzoomscale",             "ZoomSpeed"};

struct World {
    Fake settings;  // 550
    Fake viewer;    // 551
    Fake scene;     // 552
    Fake director;  // 553
    Fake parent;    // 556
    Fake viewerRef; // 557
    float view[7];   // the viewer-ref node's view (position, rotation quaternion)
    float entry[16]; // its entry (the field of view +0x3c)
    Fake markers[kMade]; // 560-575
    Fake shapes[kMade];  // 580-595
    Fake meshes[kMade];  // 600-615
    unsigned markersMade, shapesMade, meshesMade;
    bool meshFails[kMade];
    bool deadZonePresent, visualizePresent;
    uint32_t deadZone;  // float bits
    uint8_t visualize;
    std::optional<Params> params;
};
inline World s1cw;

inline void DropParams() { s1cw.params.reset(); }

// The framework's GetSystemService: the settings, counted, for their id; other ids as s1m's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (a[0] != kSettingsId || a[1] != kSettingsIid) return s1m::FrameworkGetService(self, a);
    ++s1cw.settings.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &s1cw.settings;
    return 1;
}

// GetPropertyValue(key, any): the key's text and the any's type noted, a present key's value assigned.
inline uint32_t GetPropertyValue(Fake &, const uint32_t *a)
{
    const auto *const key = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]));
    sgfx::NoteText("settings key", key->c_str());
    auto *const any = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    using TypeFn = uint32_t(__thiscall *)(void *);
    // (an AnyBoolean's value is its byte at +4: the three bytes past it are the caller's stack, never set)
    const uint32_t type = (*reinterpret_cast<TypeFn **>(any))[4](any), raw = *reinterpret_cast<uint32_t *>(any + 4);
    drawfx::Note("any type, value", {type, type == 0xcba908e1u ? raw & 0xffu : raw});
    if (*key == "centerTrackingDeadZoneMagnitude" && s1cw.deadZonePresent) {
        *reinterpret_cast<uint32_t *>(any + 4) = s1cw.deadZone;
        return 1;
    }
    if (*key == "visualizeCOI" && s1cw.visualizePresent) {
        any[4] = s1cw.visualize;
        return 1;
    }
    return 0;
}

// The director's GetClassObject: a counted marker or shape for their class and iid (the last one again past the pool).
inline uint32_t Create(Fake &, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    Fake *made = nullptr;
    if (a[0] == kShapeRefClass && a[1] == kShapeRefIid)
        made = &s1cw.markers[(std::min)(s1cw.markersMade++, kMade - 1)];
    else if (a[0] == kShapeClass && a[1] == kShapeIid)
        made = &s1cw.shapes[(std::min)(s1cw.shapesMade++, kMade - 1)];
    if (!made) return 0;
    ++made->refs;
    *out = made;
    return 1;
}
inline void *StandDirector()
{
    drawfx::Note("director", 0u);
    return &s1cw.director;
}
inline nGZSceneGraph::cIGeometryNode **StandSphere(nGZSceneGraph::cIGeometryNode **out, float radius, uint32_t segments,
                                                   const char *name, bool tangents)
{
    drawfx::Note("sphere", {std::bit_cast<uint32_t>(radius), segments, uint32_t(tangents)});
    sgfx::NoteText("sphere name", name);
    Fake *mesh = nullptr;
    const unsigned k = (std::min)(s1cw.meshesMade++, kMade - 1);
    if (!s1cw.meshFails[k]) mesh = &s1cw.meshes[k], ++mesh->refs;
    *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(mesh);
    return out;
}

// The viewer-ref node's slots 139 / 140: the entry, and the view copied out through the hidden pointer.
inline uint32_t GetViewEntry(Fake &, const uint32_t *) { return P(s1cw.entry); }
inline uint32_t GetView(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), s1cw.view, sizeof s1cw.view);
    return a[0];
}
// The view settings slot 15 finds: a position about the camera's range and a rotation, most a unit quaternion (none, a
// quarter turn about each axis, a tilted look), the rest any quarter steps; the field of view.
inline void DrawView(std::mt19937 &rng)
{
    static constexpr float kTurns[][4] = {{0.0f, 0.0f, 0.0f, 1.0f},
                                          {0.70710677f, 0.0f, 0.0f, 0.70710677f},
                                          {0.0f, 0.70710677f, 0.0f, 0.70710677f},
                                          {0.0f, 0.0f, 0.70710677f, 0.70710677f},
                                          {0.5f, 0.5f, 0.5f, 0.5f},
                                          {-0.27059805f, 0.27059805f, 0.65328148f, 0.65328148f}};
    for (unsigned i = 0; i < 3; ++i) s1cw.view[i] = camfx::Quarter(rng) * 40.0f;
    if (rng() % 3) {
        const float *const turn = kTurns[rng() % std::size(kTurns)];
        for (unsigned i = 0; i < 4; ++i) s1cw.view[3 + i] = turn[i];
    } else {
        for (unsigned i = 0; i < 4; ++i) s1cw.view[3 + i] = camfx::Quarter(rng);
    }
    s1cw.entry[0x3c / 4] = rng() % 4 ? 0.25f + float(rng() % 8) * 0.125f : camfx::Quarter(rng);
}

// For a whole test.
struct Scope {
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    shape::StandIn sphere{0xaf05b0, &nGZSceneGraph::MakeSphereMesh, &StandSphere};
    Scope() = default;
    ~Scope() { DropParams(); }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// A float list of 0..max entries (quarter steps times `scale`).
inline void Fill(cTSCameraFloatVector &v, std::mt19937 &rng, unsigned count, float scale)
{
    for (unsigned k = 0; k < count; ++k) v.push_back(camfx::Quarter(rng) * scale);
}

// An ini value (float bits): steps with fractions, negative, zero, past 32 bits and past 64 bits; small changes.
inline uint32_t IniValue(std::mt19937 &rng, bool steps)
{
    static constexpr float kSteps[] = {2.5f, -1.75f, 7.0f, 0.0f, 3.0e9f, -3.0e9f, 1.0e20f, 0.999f, 12.0f};
    if (steps && rng() % 2) return std::bit_cast<uint32_t>(kSteps[rng() % std::size(kSteps)]);
    return rng() % 8 ? std::bit_cast<uint32_t>(camfx::Quarter(rng) * 0.125f) : rng();
}

// Each side's world (after s1m::Build, which set the framework's service handler: this one chains to it).
inline void Build(uint32_t seed, Fake &held)
{
    std::mt19937 rng(seed * 67u + 13u);
    camfx::w.framework.On(5, &FrameworkGetService);
    s1cw.settings.Reset<kSettings>(550);
    s1cw.settings.On(9, &GetPropertyValue);
    s1cw.deadZonePresent = rng() % 3 != 0;
    s1cw.deadZone = std::bit_cast<uint32_t>(rng() % 2 ? camfx::Quarter(rng) * 10.0f : 30.0f);
    s1cw.visualizePresent = rng() % 4 != 0;
    s1cw.visualize = uint8_t(rng() % 3 ? rng() % 2 : 0x80);
    s1cw.scene.Reset<kScene>(552);
    s1cw.viewer.Reset<kViewer>(551);
    s1cw.viewer.Returns(31, rng() % 4 ? &s1cw.scene : nullptr);
    s1cw.director.Reset<kDirector>(553);
    s1cw.director.On(3, &Create);
    s1cw.parent.Reset<kScene>(556);
    s1cw.viewerRef.Reset<kViewerRef>(557);
    s1cw.viewerRef.On(139, &GetViewEntry);
    s1cw.viewerRef.On(140, &GetView);
    std::memset(s1cw.view, 0, sizeof s1cw.view);
    std::memset(s1cw.entry, 0, sizeof s1cw.entry);
    held.Reset<kMarker>(513);
    held.Returns(34, rng() % 2 ? &s1cw.parent : nullptr);
    s1cw.markersMade = s1cw.shapesMade = s1cw.meshesMade = 0;
    for (unsigned i = 0; i < kMade; ++i) {
        s1cw.markers[i].Reset<kMarker>(560 + i);
        s1cw.markers[i].Returns(34, rng() % 2 ? &s1cw.parent : nullptr);
        s1cw.shapes[i].Reset<kShape>(580 + i);
        s1cw.meshes[i].Reset<sgfx::kUnknown>(600 + i);
        s1cw.meshFails[i] = rng() % 5 == 0;
    }
    // The parameter block (the head is not read: a pattern).
    DropParams();
    Params &p = s1cw.params.emplace();
    std::memset(p.mHead, 0xcd, sizeof p.mHead);
    if (rng() % 3) Fill(p.mZoomLevels, rng, 1 + rng() % 5, 10.0f);
    Fill(p.mZoomLevels2, rng, rng() % 6, 10.0f);
    if (rng() % 2) Fill(p.mZoomCurveA, rng, 1 + rng() % 4, 1.0f);
    Fill(p.mZoomCurveB, rng, rng() % 5, 1.0f);
    // The second pitch list as long as the first: SetZoomPitches 0xb4b810 reads it at the first's indices unchecked
    // (the game's camera ini always gives both lists in pairs: the narrowing the report lists).
    if (rng() % 2) {
        const unsigned n = 1 + rng() % 4;
        Fill(p.mZoomPitchesA, rng, n, 20.0f);
        Fill(p.mZoomPitchesB, rng, n, 20.0f);
    }
    p.mZoomLevel = int32_t(rng() % 9) - 2;
    if (rng() % 2) Fill(p.mHeadings, rng, 1 + rng() % 5, 90.0f);
    p.mHeadingIndex = int32_t(rng() % 15) - 7;
    p.mSmoothing = rng() % 3 ? 0 : int32_t(rng() % 10) - 3;
    p.mMoveSmoothing = rng() % 3 ? 0 : int32_t(rng() % 10) - 3;
    p.mPitchSlope = camfx::Quarter(rng) * 2.0f;
    p.mZoomScale = camfx::Quarter(rng) * 2.0f;
    const unsigned ramp = rng() % 3 ? 4 : rng() % 6;
    for (unsigned k = 0; k < ramp; ++k) p.mZoomRamp.push_back(float(rng() % 8) * 0.125f);
    for (unsigned i = 0; i < std::size(kIniNames); ++i)
        if (rng() % 3) p.mParams[StringKeyParser::Crc32(kIniNames[i], 1)] = IniValue(rng, std::strstr(kIniNames[i], "steps"));
    if (rng() % 3 == 0) p.mParams[rng()] = rng();
}

inline uint32_t Source() { return P(&*s1cw.params); }
inline uint32_t Viewer(std::mt19937 &rng) { return rng() % 3 ? P(&s1cw.viewer) : 0u; }

inline void NoteWorld()
{
    drawfx::Note("s1c refs", {uint32_t(s1cw.settings.refs), uint32_t(s1cw.viewer.refs), uint32_t(s1cw.scene.refs),
                              uint32_t(s1cw.director.refs), uint32_t(s1cw.parent.refs)});
    drawfx::Note("s1c made", {s1cw.markersMade, s1cw.shapesMade, s1cw.meshesMade});
    for (unsigned i = 0; i < kMade; ++i)
        drawfx::Note("s1c made refs", {uint32_t(s1cw.markers[i].refs), uint32_t(s1cw.shapes[i].refs),
                                       uint32_t(s1cw.meshes[i].refs)});
}

} // namespace s1c

namespace s1fx {

using drawfx::Fake;
using drawfx::P;
using S1 = cTSCameraSmoothSims1Controller;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(S1CAM_TABLES, w, camfx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x7d000000, kTablesTag = 0x7e000000, kArgsTag = 0x79000000;

enum FaceIndex : uint8_t { kOwn, kTarget, kBehavior, kGeneric, kMessage, kTemplate, kSettings, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0,
                                          S1::kMessageTargetOffset,
                                          S1::kBehaviorOffset,
                                          S1::kGenericOffset,
                                          S1::kMessage2Offset,
                                          S1::kTemplateOffset,
                                          S1::kSettingsOffset};
constexpr unsigned kFaceSlots[kFaces] = {14, 4, 15, 19, 4, 1, 31};

// ---- the object ----
alignas(16) inline uint8_t gS1[0x480];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gS1 + offset); }
inline void *Face(unsigned face) { return gS1 + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x46c) & 0x7fffffffu; }

// The side's constructor, most-derived (flag 1). The constructor leaves some members as the allocation left them: the
// buffer starts as one pattern on both sides.
inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gS1, 0xa5, sizeof gS1);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0xb45b70)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraSmoothSims1ControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gS1, nullptr, 1) == gS1));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

// ---- the OnQuery logger ----
// The behaviour face's OnQuery (0xb48110) as DoMessage(void *) 0xb46fd0 calls it (the caller's tests' stand-in, with
// InstallTables(true)): the face, the type and word, and the event (a stack object on each side, so its address is only
// the stack marker) noted by its contents: its table, and the value of a scalar event, the two ints of a cVectorEvent,
// the three floats of a cVectorEvent<cVector<3, float>> (table 0xdb5e70). It answers false.
inline uint32_t __fastcall LogQuery(void *self, void *, uint32_t type, uint32_t arg1, uint32_t data)
{
    drawfx::Note("query", {drawfx::Norm(P(self)), type, arg1});
    const auto *const event = reinterpret_cast<const uint32_t *>(uintptr_t(data));
    if (!event) return 0;
    // Our events carry our classes' tables, the original's the game's: the word noted is the game's either way.
    const uint32_t table = vtpair::ToGame(event[0]);
    drawfx::Note("query event", drawfx::Norm(table));
    if (table == P(nGZEvent::ScalarEventVTable())) drawfx::Note("query event value", event[1]);
    if (table == P(GameAddress<void>(nGZEvent::cVectorEvent::kGameVTable)))
        drawfx::Note("query vector event", {event[1], event[2]});
    if (table == P(GameAddress<void>(0xdb5e70))) drawfx::Note("query vector3 event", {event[1], event[2], event[3]});
    return 0;
}

inline void *gTables[kFaces][32];

// Each face's table copied (the word before it too), the faces pointed at the copies. With `logQueries` the behaviour
// face's OnQuery (verified on its own, sg_camera_sims1_on_query) is the logging stand-in above, for the tests of its
// callers whose worlds lack what the events reach (DoMessage(void *) 0xb46fd0 has no manager or viewer).
inline void InstallTables(bool logQueries = false)
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    if (logQueries) gTables[kBehavior][1 + 4] = reinterpret_cast<void *>(&LogQuery);
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the world ----
inline constexpr drawfx::Slot kMessageServerSlots[] = {
    {2, drawfx::Ret::Int, true, "QueryInterface", "ui"},
    {0, drawfx::Ret::Int, true, "AddRef", ""},
    {0, drawfx::Ret::Int, true, "Release", ""},
    {0, drawfx::Ret::Int, false, "", ""},
    {0, drawfx::Ret::Int, false, "", ""},
    {2, drawfx::Ret::Int, true, "AddNotification", "au"}, // Init 0xb48cc0 (lane 261123u)
    {2, drawfx::Ret::Int, true, "RemoveNotification", "au"},
};
inline constexpr drawfx::Iface kMessageServer{"cIGZMessageServer", 7, kMessageServerSlots};

struct World {
    Fake server;    // 490
    Fake follow[2]; // 510-511
    Fake resolved;  // 512
    Fake held[2];   // 513-514
    nGZEvent::cEventAttributeMap map; // the registry's stand
    std::optional<cTSCameraFloatVector> lists[4]; // list 0 descending, list 3 six long, 1-2 any (0-5)
    alignas(16) float args[24];                   // vector / matrix arguments and outputs
    uint32_t message[2];                          // a cGZMessage: its id first
    uint32_t message2[0x2c / 4];                  // a cRZMessage2Standard (the message face's): table, count, id +0xc
    float borrowed[5][16];                        // PlaceFromViewer's lists with their past-end entries (BorrowedLists)
};
inline World s1w;

inline void DropLists()
{
    for (auto &l : s1w.lists) l.reset();
}

inline nGZEvent::cEventAttributeMap *__cdecl StandRegistry(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(attribute);
    drawfx::Note("s1 registry", {id, words[0], words[2], words[3], words[4], words[5]});
    return &s1w.map;
}

inline const nGZEvent::cEventAttribute *const kS1Events[] = {
    &s1camevents::kAxis1, &s1camevents::kStartTransMovement, &s1camevents::kZoomInMax, &s1camevents::kSavePosition,
    &s1camevents::kRestorePositionWithoutInterpolation};

// For a whole test: camfx's scope, the registry's stand-in, the planted missing record.
struct Scope {
    camfx::Scope base;
    s1m::Scope motion; // the second part's stand-ins (lane 261123u)
    s1c::Scope copy;   // CopyParams / EnableMessages' stand-ins (lane 261124c)
    shape::StandIn registry{0xb49e80, &cTSCameraSmoothSims1ControllerRegistry::RegistryFor, &StandRegistry};
    uint32_t savedMissing[6];
    Scope()
    {
        std::memcpy(savedMissing, GameAddress<void>(0x1079b20), sizeof savedMissing);
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(0x1079b20)[i] = 0x5ec0de10 + i;
    }
    ~Scope()
    {
        std::memcpy(GameAddress<void>(0x1079b20), savedMissing, sizeof savedMissing);
        DropLists();
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// Each side's world: camfx's, then the Sims 1 fakes, registry, lists and statics.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    camfx::Build(seed, cells);
    s1m::Build(seed, cells);
    std::mt19937 rng(seed * 53u + 11u);
    drawfx::AddRange(gS1, sizeof gS1, kObjectTag);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    drawfx::AddRange(&s1w.args, sizeof s1w.args + sizeof s1w.message, kArgsTag);
    std::memset(s1w.args, 0, sizeof s1w.args);
    std::memset(s1w.message, 0, sizeof s1w.message);
    std::memset(s1w.borrowed, 0, sizeof s1w.borrowed);
    s1w.server.Reset<kMessageServer>(490);
    s1w.server.Returns(6, 1u);
    cells.Set(kMessageServerCell, &s1w.server);
    for (unsigned i = 0; i < 2; ++i) s1w.follow[i].Reset<sgfx::kUnknown>(510 + i);
    s1w.resolved.Reset<sgfx::kUnknown>(512);
    s1w.held[1].Reset<sgfx::kUnknown>(514);
    s1c::Build(seed, s1w.held[0]); // held[0] (+0x188) is the centre-of-interest marker
    // The registry: Sims 1 events, a camera event, random ones.
    s1w.map.clear();
    const unsigned records = rng() % 6;
    for (unsigned k = 0; k < records; ++k) {
        nGZEvent::cEventAttribute a{};
        uint32_t *words = reinterpret_cast<uint32_t *>(&a);
        for (unsigned i = 0; i < 6; ++i) words[i] = rng();
        s1w.map[rng() % 3 ? kS1Events[rng() % 5]->mId : rng() % 2 ? camevents::kZoomIn.mId : rng()] = a;
    }
    // The zero point 0x10fb378: quarter steps.
    for (unsigned i = 0; i < 3; ++i) cells.Set(0x10fb378 + 4 * i, std::bit_cast<uint32_t>(camfx::Quarter(rng)));
    DropLists();
    for (unsigned i = 0; i < 4; ++i) {
        s1w.lists[i].emplace();
        const unsigned n = i == 3 ? 6 : rng() % 6;
        float v = 40.0f + camfx::Quarter(rng);
        for (unsigned k = 0; k < n; ++k) {
            s1w.lists[i]->push_back(i == 0 ? v : camfx::Quarter(rng) * 10.0f);
            v -= 2.0f + float(rng() % 9);
        }
    }
}

// The pointer argument of a list-taking slot (list 0-3).
inline uint32_t List(unsigned i) { return P(&*s1w.lists[i]); }

// The resolved object and the held references planted (each counted once: the planted reference).
inline void PlantReferences(std::mt19937 &rng)
{
    if (rng() % 4) Word(0x1c0) = P(&s1w.resolved), ++s1w.resolved.refs;
    if (rng() % 2) Word(0x188) = P(&s1w.held[0]), ++s1w.held[0].refs;
    if (rng() % 2) Word(0x440) = P(&s1w.held[1]), ++s1w.held[1].refs;
}

inline void NoteVector(unsigned off)
{
    const auto &v = *reinterpret_cast<const cTSCameraFloatVector *>(gS1 + off);
    drawfx::Note("vector", {off, uint32_t(v.size())});
    for (float f : v) drawfx::NoteFloat("vector float", f);
}

// The object's state (words that are ours map to the image's tables; pointers by owner; heap blocks by content).
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x04u, 0x08u, 0x58u, 0x44cu, 0x454u, 0x458u, 0x460u, 0x464u, 0x468u, 0x474u, 0x478u})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x448), Word(0x450), Word(0x45c), Word(0x470), Word(0x46c)});
    // The generic controller's members (+0x08..0x58).
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gS1 + 0xc) : reinterpret_cast<const char *>(gS1 + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gS1 + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gS1 + 0x50)) drawfx::Note("message id", id);
    // The Sims 1 members (+0x5c..0x448): lists by content, references by owner, the part name, the rest as words.
    static constexpr unsigned kVectors[] = {0x5c, 0x70, 0x7c, 0x88, 0x94, 0xa0, 0x18c, 0x198};
    for (unsigned off : kVectors) NoteVector(off);
    drawfx::Note("references", {drawfx::Norm(Word(0x188)), drawfx::Norm(Word(0x1bc)), drawfx::Norm(Word(0x1c0)),
                                drawfx::Norm(Word(0x440))});
    const uint32_t partCap = Word(0x1d8);
    drawfx::Note("part", {Word(0x1d4), partCap});
    sgfx::NoteText("part text", partCap > 15 ? *reinterpret_cast<const char **>(gS1 + 0x1c4)
                                             : reinterpret_cast<const char *>(gS1 + 0x1c4));
    std::vector<uint32_t> words;
    for (unsigned off = 0x5c; off < 0x448; off += 4) {
        bool skip = off == 0x188 || off == 0x1bc || off == 0x1c0 || off == 0x440 || (off >= 0x1c4 && off < 0x1dc);
        for (unsigned v : kVectors) skip = skip || (off >= v && off < v + 0xc);
        if (skip) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x448) {
            drawfx::Note("words", {off, words.size() > 0 ? words[0] : 0u, words.size() > 1 ? words[1] : 0u,
                                   words.size() > 2 ? words[2] : 0u, words.size() > 3 ? words[3] : 0u,
                                   words.size() > 4 ? words[4] : 0u, words.size() > 5 ? words[5] : 0u,
                                   words.size() > 6 ? words[6] : 0u, words.size() > 7 ? words[7] : 0u});
            words.clear();
        }
    }
}

inline void NoteWorld()
{
    drawfx::Note("s1 refs", {uint32_t(s1w.server.refs), uint32_t(s1w.follow[0].refs), uint32_t(s1w.follow[1].refs),
                             uint32_t(s1w.resolved.refs), uint32_t(s1w.held[0].refs), uint32_t(s1w.held[1].refs)});
    drawfx::Note("s1m refs",
                 {uint32_t(s1m::s1mw.server.refs), uint32_t(s1m::s1mw.ostream.refs), uint32_t(s1m::s1mw.common.refs)});
    s1c::NoteWorld();
    camfx::NoteWorld();
}

// ---- lane 261124f: the per-frame world (Update 0xb4c1b0; the input handler OnQuery 0xb48110) ----
// Every fake stands for what the game hands these bodies:
//   - the manager 516: the camera controller manager (cTSCameraControllerManager, sg/cITSCameraControllerManager.h; it
//     hands itself to generic slot 2 SetManager, counted at +0x28): slot 39 IsHeld answers the drawn hold (0xcc33d0: the
//     hold count above zero), slot 33 GetViewer the viewer 517 (the manager's scene viewer, uncounted as the game's
//     accessor hands it out). The game always sets a manager before the first frame (Update reads it unchecked);
//   - the viewer 517: the scene's viewer-ref node (nGZSceneGraph::cIViewerRefNode, sg/cIViewerRefNode.h; the manager's
//     frame passes it as Update's second word): GetParent 34 answers the chain's first node (or null), GetEntryCount 138
//     the drawn count (0, 1, 2 or past int's range), WorldToScreen 142 writes a fixed linear projection of the point
//     (x/2 + z/4, y/2 - z/8, z; cViewerRefNodeImpl maps through the entry's matrices, any linear map shows the order of
//     the two projections and their use) and answers it; ScreenToWorld 144 writes another fixed linear map with cross
//     terms (2x + y/4, 2y - x/2, 3x/4 + y + z; the game's unprojects through the inverse matrices) and answers it;
//     GetEntry 139 and GetView 140 as s1c's viewer-ref node (the entry's field of view, the drawn view copied out);
//     GetLocalTransform 53 as s1m's viewer (SetPose 0xb4bce0 reads it), SetTransform 63, SetPerspective 132, SetNearFar
//     134 and SetOrtho 136 log their arguments;
//   - the chain 625-627: the viewer's ancestors (transform nodes as s1m's viewer: GetParent 34, SetTransform 63), up to
//     three, the last one's parent null (the root, which Update leaves alone);
//   - the follow targets 510-511 and the resolved node 512: scene nodes (cITransformNode, sg/SGNodeInterfaces.h; the
//     manager hands settings slot 2 an object's root node, FindNodeByName 0xae7490 one of its parts): GetParentConst 33
//     answers the drawn parent (resolved under target 1 or 0, target 1 under target 0, or none), GetWorldTransform 54
//     writes the node's drawn transform (value[0..6]) through its hidden pointer and answers it (as cTransformNode's
//     0xa3b2d0 copies its world transform out);
//   - FindNodeByName 0xae7490 (ours, verified) stood in: the name text, the node and the skip flag noted; it answers the
//     drawn node uncounted (null, the resolved node or either target), as the walk hands out what it finds;
//   - the effects manager 514 (held[1], +0x440; cTSEffectsManager, ts/cTSEffectsManager.h): SetDetail 17 logs the float;
//   - the marker (held[0], +0x188; s1c's): SetTranslation 64 logs the point.
// A cIGZUnknown-derived table of N slots with `extra` settled.
template <size_t N>
constexpr std::array<drawfx::Slot, N> UnknownSlots(std::initializer_list<std::pair<unsigned, drawfx::Slot>> extra)
{
    std::array<drawfx::Slot, N> t{};
    for (drawfx::Slot &s : t) s = {0, drawfx::Ret::Int, false, "", ""};
    t[0] = {2, drawfx::Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, drawfx::Ret::Int, true, "AddRef", ""};
    t[2] = {0, drawfx::Ret::Int, true, "Release", ""};
    for (const auto &[i, s] : extra) t[i] = s;
    return t;
}
inline constexpr auto kManagerSlots = UnknownSlots<40>({{33, {0, drawfx::Ret::Int, true, "GetViewer", ""}},
                                                       {39, {0, drawfx::Ret::Int, true, "IsHeld", ""}}});
inline constexpr drawfx::Iface kManager{"cITSCameraControllerManager", 40, kManagerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFrameViewerSlots = s1c::NodeSlots<145>({{53, {1, drawfx::Ret::Int, true, "GetLocalTransform", "a"}},
                                                              {63, {1, drawfx::Ret::Int, true, "SetTransform", "F7"}},
                                                              {132, {2, drawfx::Ret::Int, true, "SetPerspective", "uf"}},
                                                              {134, {3, drawfx::Ret::Int, true, "SetNearFar", "uff"}},
                                                              {136, {7, drawfx::Ret::Int, true, "SetOrtho", "uffffff"}},
                                                              {138, {0, drawfx::Ret::Int, true, "GetEntryCount", ""}},
                                                              {139, {1, drawfx::Ret::Int, true, "GetEntry", "u"}},
                                                              {140, {2, drawfx::Ret::Int, true, "GetView", "au"}},
                                                              {142, {3, drawfx::Ret::Int, true, "WorldToScreen", "aF3u"}},
                                                              {144, {3, drawfx::Ret::Int, true, "ScreenToWorld", "aF3u"}}});
inline constexpr drawfx::Iface kFrameViewer{"cIViewerRefNode", 145, kFrameViewerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kFollowSlots = s1c::NodeSlots<55>({{33, {0, drawfx::Ret::Int, true, "GetParentConst", ""}},
                                                        {54, {1, drawfx::Ret::Int, true, "GetWorldTransform", "a"}}});
inline constexpr drawfx::Iface kFollow{"cITransformNode", 55, kFollowSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kEffectsSlots = UnknownSlots<18>({{17, {1, drawfx::Ret::Int, true, "SetDetail", "f"}}});
inline constexpr drawfx::Iface kEffects{"cITSEffectsManager", 18, kEffectsSlots.data(), false, drawfx::kTestTable};

struct FrameWorld {
    Fake manager;  // 516
    Fake viewer;   // 517
    Fake chain[3]; // 625-627
    Fake *found;   // what the FindNodeByName stand-in answers
};
inline FrameWorld s1fw;

inline uint32_t WorldToScreen(Fake &, const uint32_t *a)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(a[0]));
    const float *const p = reinterpret_cast<const float *>(uintptr_t(a[1]));
    out[0] = p[0] * 0.5f + p[2] * 0.25f;
    out[1] = p[1] * 0.5f - p[2] * 0.125f;
    out[2] = p[2];
    return a[0];
}
inline uint32_t ScreenToWorld(Fake &, const uint32_t *a)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(a[0]));
    const float *const p = reinterpret_cast<const float *>(uintptr_t(a[1]));
    const float x = p[0], y = p[1], z = p[2];
    out[0] = x * 2.0f + y * 0.25f;
    out[1] = y * 2.0f - x * 0.5f;
    out[2] = x * 0.75f + y + z;
    return a[0];
}
inline uint32_t WorldTransform(Fake &self, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), self.value, 7 * sizeof(uint32_t));
    return a[0];
}
inline nGZSceneGraph::cITransformNode *__cdecl StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node,
                                                            int32_t skipFlag)
{
    sgfx::NoteText("find node name", name);
    drawfx::Note("find node", {drawfx::Norm(P(node)), uint32_t(skipFlag)});
    return reinterpret_cast<nGZSceneGraph::cITransformNode *>(s1fw.found);
}

// For a test of the per-frame bodies (with s1fx::Scope).
struct FrameScope {
    shape::StandIn find{0xae7490u, &nGZSceneGraph::FindNodeByName, &StandFindNode};
};

// A node's world transform: a point (or `around` moved by quarter steps) and a rotation.
inline void PlantWorld(Fake &node, std::mt19937 &rng, const float *around)
{
    for (unsigned i = 0; i < 3; ++i)
        node.value[i] = std::bit_cast<uint32_t>(around ? around[i] + camfx::Quarter(rng) * 0.5f : camfx::Quarter(rng) * 6.0f);
    for (unsigned i = 3; i < 7; ++i) node.value[i] = std::bit_cast<uint32_t>(camfx::Quarter(rng) * 0.5f);
}

// Each side's world: s1fx's, then the per-frame fakes.
inline void BuildFrame(uint32_t seed, drawfx::Cells &cells)
{
    Build(seed, cells);
    std::mt19937 rng(seed * 67u + 13u);
    s1fw.manager.Reset<kManager>(516);
    s1fw.manager.Returns(39, uint32_t(rng() % 4 == 0));
    s1fw.manager.Returns(33, &s1fw.viewer);
    s1fw.viewer.Reset<kFrameViewer>(517);
    s1fw.viewer.On(53, &s1m::GetLocal);
    s1fw.viewer.On(142, &WorldToScreen);
    s1fw.viewer.On(144, &ScreenToWorld);
    s1fw.viewer.On(139, &s1c::GetViewEntry);
    s1fw.viewer.On(140, &s1c::GetView);
    s1c::DrawView(rng);
    static constexpr uint32_t kEntries[] = {1, 1, 1, 2, 0, 0xffffffffu};
    s1fw.viewer.Returns(138, kEntries[rng() % std::size(kEntries)]);
    const unsigned depth = rng() % 4;
    for (unsigned i = 0; i < 3; ++i) s1fw.chain[i].Reset<s1m::kViewer>(625 + i);
    if (depth) s1fw.viewer.Returns(34, &s1fw.chain[0]);
    for (unsigned i = 0; i + 1 < depth; ++i) s1fw.chain[i].Returns(34, &s1fw.chain[i + 1]);
    for (unsigned i = 0; i < 7; ++i) s1m::s1mw.local[i] = camfx::Quarter(rng) * 4.0f;
    Fake *const nodes[3] = {&s1w.follow[0], &s1w.follow[1], &s1w.resolved};
    for (unsigned i = 0; i < 3; ++i) {
        nodes[i]->Reset<kFollow>(510 + i);
        nodes[i]->On(54, &WorldTransform);
        PlantWorld(*nodes[i], rng, nullptr);
    }
    if (rng() % 2) s1w.follow[1].Returns(33, &s1w.follow[0]);
    if (const unsigned r = rng() % 3) s1w.resolved.Returns(33, nodes[r - 1]);
    s1fw.found = rng() % 4 ? nodes[rng() % 3] : nullptr;
    s1w.held[1].Reset<kEffects>(514);
}

// The object's manager (generic slot 2, counted) set to the manager fake.
inline void SetFrameManager()
{
    const uint32_t manager = P(&s1fw.manager);
    vtfaces::CallSlot(Face(kGeneric), 2, 1, &manager);
}

inline void NoteFrameWorld()
{
    drawfx::Note("frame refs", {uint32_t(s1fw.manager.refs), uint32_t(s1fw.viewer.refs), uint32_t(s1fw.chain[0].refs),
                                uint32_t(s1fw.chain[1].refs), uint32_t(s1fw.chain[2].refs)});
    NoteWorld();
}

} // namespace s1fx

// ==== cTSCameraSmoothFirstPersonController (lane 261124i; src/sg/cTSCameraSmoothFirstPersonController.h) ====
// The first-person camera built in a static buffer (0x2f0 bytes) by either side's constructor 0xb4df80, over s1fx's world
// (camfx's listeners, managers and framework; s1m's streams and nodes; s1c's director; the message server 490), plus the
// fakes its own bodies reach, each standing for the game's producer or consumer:
//   - the window manager 700 at GetCachedServiceObjectD's cell 0x10f51ac (cIGZWinMgr; the game sets it at startup, and
//     UpdateMouseCapture 0xb50880 reads it unchecked): GetMainWindow 3 answers the main window 702, GetCursorManager 33
//     the cursor manager 701, SetCursorPos 36 logs the point;
//   - the cursor manager 701 (cRZCursorManager): ShowCursor 14 / HideCursor 15 logged;
//   - the main window 702 (cIGZWin): GetChildWindowFromIDRecursive 39 answers the view window 703 or none (per seed);
//     the view window's SetFlag 83 logs the flag and the byte;
//   - the canvas 704 (the canvas service 0xfb6372ee the framework's GetSystemService hands out, counted; present per
//     seed): slots 8 / 9 (connect / disconnect an event to a behaviour) log their words, slot 29 writes the drawn client
//     rectangle;
//   - the viewer 705 (cIViewerRefNode: what the manager's frame passes Update): SetTranslation 64 / SetRotation 65 log
//     the floats, SetPerspective 132 / SetNearFar 134 their arguments;
//   - the class registry 0xb4f2a0 stood in on both sides by a test map (its own test: sg_camera_first_person_registry);
//   - the parameter block (cTSCameraFirstPersonParams: the camera ini's lists and values) CopyParams copies;
//   - the events the canvas sends (a cMouseEvent, a cCanvasEvent) and the query events (a point or a quaternion past
//     the event body's table word).
#include "gz/cCanvasEvents.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "ts/TSBehaviorCopies.h"

#define FPCAM_TABLES(X)                                                                                                    \
    X(FpCamVt,                                                                                                             \
      "??_7cTSCameraSmoothFirstPersonController@@6B?$cAbstractBehaviorTypeST@VcITSCameraSmoothFirstPersonController@@U?$"  \
      "CopyTraits@$1?ts2_rva_10fb424@@3PAVcIConnectionManager@nGZEvent@@A$MP6APAV?$map@IUcEventAttribute@nGZEvent@@U?$"    \
      "less@I@std@@V?$allocator@U?$pair@$$CBIUcEventAttribute@nGZEvent@@@std@@@4@@std@@IPBUcEventAttribute@3@@Z1?"          \
      "SmoothFirstPersonRegistryFor@behavior_copies@nTS@@YAPAV45@I0@Z@behavior_copies@nTS@@@nGZEvent@@@",                  \
      0xe85e54)                                                                                                            \
    X(FpCamVtGenericBase, "??_7cTSCameraSmoothFirstPersonController@@6BcTSCameraGenericController@@@", 0xe85ee0)            \
    X(FpCamVtTarget, "??_7cTSCameraSmoothFirstPersonController@@6BcIGZMessageTarget@@@", 0xe85ef0)                          \
    X(FpCamVtBehavior, "??_7cTSCameraSmoothFirstPersonController@@6BcIAbstractBehavior@nGZEvent@@@", 0xe85f04)              \
    X(FpCamVtGeneric, "??_7cTSCameraSmoothFirstPersonController@@6BcITSCameraGenericController@@@", 0xe85f44)               \
    X(FpCamVtMessage,                                                                                                      \
      "??_7cTSCameraSmoothFirstPersonController@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                       \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85f94)                                                                                                            \
    X(FpCamVtTemplate,                                                                                                     \
      "??_7cTSCameraSmoothFirstPersonController@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                       \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xe85fa8)                                                                                                            \
    X(FpCamVbt, "??_8cTSCameraSmoothFirstPersonController@@7B@", 0xe85fac)                                                  \
    X(FpCamVbtGeneric, "??_8cTSCameraSmoothFirstPersonController@@7BcITSCameraGenericController@@@", 0xe85fc0)              \
    X(FpCamVbtTemplate, "??_8cTSCameraSmoothFirstPersonController@@7BcGenericControllerV@@@", 0xe85fc8)
VTFACES_TABLES(FPCAM_TABLES);

namespace fpfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using FP = cTSCameraSmoothFirstPersonController;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(FPCAM_TABLES, w, camfx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x76000000, kTablesTag = 0x77000000, kArgsTag = 0x78000000;

enum FaceIndex : uint8_t { kOwn, kTarget, kBehavior, kGeneric, kMessage, kTemplate, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0,
                                          FP::kMessageTargetOffset,
                                          FP::kBehaviorOffset,
                                          FP::kGenericOffset,
                                          FP::kMessage2Offset,
                                          FP::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {34, 4, 15, 19, 4, 1};

// ---- the object ----
alignas(16) inline uint8_t gFp[0x3a0]; // (cCameraCameraManController's 0x35c and cCameraCreateASimController's 0x394 too)

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gFp + offset); }
inline float &FloatAt(unsigned offset) { return *reinterpret_cast<float *>(gFp + offset); }
inline void *Face(unsigned face) { return gFp + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x2ec) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gFp, 0xa5, sizeof gFp);
    const camfx::Ctor ctor =
        original ? ctx.Original<camfx::Ctor>(0xb4df80)
                 : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraSmoothFirstPersonControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gFp, nullptr, 1) == gFp));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

inline void *gTables[kFaces][40];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// The field-of-view list (+0x26c) and its index (+0x278): the bodies that aim the field of view read the list there
// unchecked (the game's index always inside it: the narrowing the report lists).
inline uint32_t FovCount() { return (Word(0x270) - Word(0x26c)) / 4; }
inline bool FovIndexInList() { return Word(0x278) < FovCount(); }
// RestoreBookmark 0xb4f630 of `index`: nothing happens, or the bookmark's field-of-view index is inside the list.
inline bool Restorable(uint32_t index)
{
    if (index > 6 || !gFp[0x64 + 0x2c * index]) return true;
    const float f = FloatAt(0x64 + 0x2c * index + 0x20);
    // (-1, 0) truncates to index 0, which still needs a list entry.
    return FovCount() && f > -1.0f && f < float(FovCount());
}

// ---- the world ----
inline constexpr auto kWinMgrSlots = s1fx::UnknownSlots<40>({{3, {0, Ret::Int, true, "GetMainWindow", ""}},
                                                            {33, {0, Ret::Int, true, "GetCursorManager", ""}},
                                                            {36, {2, Ret::Int, true, "SetCursorPos", "uu"}}});
inline constexpr drawfx::Iface kWinMgr{"cIGZWinMgr", 40, kWinMgrSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kCursorSlots = s1fx::UnknownSlots<16>({{14, {0, Ret::Int, true, "ShowCursor", ""}},
                                                            {15, {0, Ret::Int, true, "HideCursor", ""}}});
inline constexpr drawfx::Iface kCursors{"cRZCursorManager", 16, kCursorSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kWinSlots = s1fx::UnknownSlots<84>({{39, {1, Ret::Int, true, "GetChildWindowFromIDRecursive", "u"}},
                                                         {83, {2, Ret::Int, true, "SetFlag", "ub"}}});
inline constexpr drawfx::Iface kWin{"cIGZWin", 84, kWinSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kCanvasSlots = s1fx::UnknownSlots<30>({{8, {3, Ret::Int, true, "Connect", "uau"}},
                                                            {9, {3, Ret::Int, true, "Disconnect", "uau"}},
                                                            {29, {1, Ret::Int, true, "GetClientRect", "a"}}});
inline constexpr drawfx::Iface kCanvas{"cIGZCanvas", 30, kCanvasSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kViewerSlots = s1c::NodeSlots<135>({{64, {1, Ret::Int, true, "SetTranslation", "F3"}},
                                                         {65, {1, Ret::Int, true, "SetRotation", "F4"}},
                                                         {132, {2, Ret::Int, true, "SetPerspective", "uf"}},
                                                         {134, {3, Ret::Int, true, "SetNearFar", "uff"}}});
inline constexpr drawfx::Iface kViewer{"cIViewerRefNode", 135, kViewerSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake winmgr;  // 700
    Fake cursors; // 701
    Fake main;    // 702
    Fake view;    // 703
    Fake canvas;  // 704
    Fake viewer;  // 705
    bool canvasPresent;
    int32_t rect[4];
    nGZEvent::cEventAttributeMap map; // the registry's stand
    std::optional<cTSCameraFirstPersonParams> params;
    std::optional<nGZGraphic4::cMouseEvent> mouse;
    std::optional<nGZGraphic4::cCanvasEvent> canvasEvent;
    alignas(16) float args[24];
    uint32_t message[4];             // a cGZMessage: its id first, the word +0xc
    uint32_t message2[0x2c / 4];     // a cRZMessage2Standard: table, count, id +0xc, data1 +0x10
    uint32_t query[6];               // a query event: a table word, then a point or a quaternion
};
inline World fpw;

inline nGZEvent::cEventAttributeMap *__cdecl StandRegistry(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(attribute);
    if (words) drawfx::Note("fp registry", {id, words[0], words[2], words[3], words[4], words[5]});
    else drawfx::Note("fp registry", id);
    return &fpw.map;
}

inline const nGZEvent::cEventAttribute *const kFpEvents[] = {&fpcamevents::kMouseEvent, &fpcamevents::kKeyEvent,
                                                             &fpcamevents::kCanvasEvent};

// The ini parameters CopyParams 0xb4fb60 asks about, and one it does not.
inline const char *const kIniNames[] = {
    "defaultminchange",     "mouseheadingsensitivity", "mousepitchsensitivity", "maxvelocity",
    "orientationminchange", "orientationsteps",        "translationminchange",  "translationsteps",
    "velocityminchange",    "velocitysteps",           "fovminchange",          "fovsteps",
    "upperpitchlimit",      "lowerpitchlimit",         "headinglimit",          "velocitysensitivitymin",
    "ZoomSpeed"};

// For a whole test: s1fx's scope and the registry's stand-in.
struct Scope {
    s1fx::Scope base;
    shape::StandIn registry{0xb4f2a0, &cTSCameraSmoothFirstPersonControllerRegistry::RegistryFor, &StandRegistry};
    uint32_t savedMissing[6];
    // GetEventAttribute 0xb4e6c0's record for an unknown event, planted with a pattern of its own.
    Scope()
    {
        std::memcpy(savedMissing, GameAddress<void>(0x107a778), sizeof savedMissing);
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(0x107a778)[i] = 0x5ec0de20 + i;
    }
    ~Scope()
    {
        std::memcpy(GameAddress<void>(0x107a778), savedMissing, sizeof savedMissing);
        fpw.params.reset();
        fpw.mouse.reset();
        fpw.canvasEvent.reset();
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// The framework's GetSystemService: the canvas, counted, for its id when present; other ids as s1c's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (a[0] != 0xfb6372eeu || a[1] != 0x5b637209u) return s1c::FrameworkGetService(self, a);
    drawfx::Note("canvas asked", uint32_t(fpw.canvasPresent));
    if (!fpw.canvasPresent) return 0;
    ++fpw.canvas.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &fpw.canvas;
    return 1;
}
inline uint32_t GetClientRect(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), fpw.rect, sizeof fpw.rect);
    return 0;
}

// Each side's world: s1fx's, then the first-person fakes, registry and parameter block.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    s1fx::Build(seed, cells);
    std::mt19937 rng(seed * 71u + 17u);
    camfx::w.framework.On(5, &FrameworkGetService);
    drawfx::AddRange(gFp, sizeof gFp, kObjectTag);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    drawfx::AddRange(&fpw.args, sizeof fpw.args + sizeof fpw.message + sizeof fpw.message2 + sizeof fpw.query, kArgsTag);
    std::memset(fpw.args, 0, sizeof fpw.args);
    std::memset(fpw.message, 0, sizeof fpw.message);
    std::memset(fpw.message2, 0, sizeof fpw.message2);
    std::memset(fpw.query, 0, sizeof fpw.query);
    fpw.winmgr.Reset<kWinMgr>(700);
    fpw.cursors.Reset<kCursors>(701);
    fpw.main.Reset<kWin>(702);
    fpw.view.Reset<kWin>(703);
    fpw.canvas.Reset<kCanvas>(704);
    fpw.viewer.Reset<kViewer>(705);
    fpw.winmgr.Returns(3, &fpw.main);
    fpw.winmgr.Returns(33, &fpw.cursors);
    if (rng() % 3) fpw.main.Returns(39, &fpw.view);
    cells.Set(0x10f51ac, &fpw.winmgr);
    // The first-person copy's event-manager cell: camfx's connection manager, or empty (its GetEventManager then asks
    // the framework's service, which answers the same manager).
    cells.Set(0x10fb424, rng() % 2 ? P(camfx::w.manager.manager) : 0u);
    fpw.canvas.On(29, &GetClientRect);
    fpw.canvasPresent = rng() % 4 != 0;
    for (int32_t &r : fpw.rect) r = int32_t(rng() % 1200) - 100;
    // The registry: the canvas events, a camera event, random ones.
    fpw.map.clear();
    const unsigned records = rng() % 6;
    for (unsigned k = 0; k < records; ++k) {
        nGZEvent::cEventAttribute a{};
        uint32_t *words = reinterpret_cast<uint32_t *>(&a);
        for (unsigned i = 0; i < 6; ++i) words[i] = rng();
        fpw.map[rng() % 3 ? kFpEvents[rng() % 3]->mId : rng() % 2 ? camevents::kZoomIn.mId : rng()] = a;
    }
    // The parameter block (the head and gap not read: patterns). The far list as long as the near list (CopyParams
    // reads its front whenever the near list has one: the game's camera ini gives them in pairs; a narrowing).
    fpw.params.reset();
    cTSCameraFirstPersonParams &p = fpw.params.emplace();
    std::memset(p.mHead, 0xcd, sizeof p.mHead);
    std::memset(p.mGap, 0xce, sizeof p.mGap);
    if (rng() % 2) {
        const unsigned n = 1 + rng() % 3;
        s1c::Fill(p.mNearClips, rng, n, 1.0f);
        s1c::Fill(p.mFarClips, rng, n, 1000.0f);
    }
    if (rng() % 3) s1c::Fill(p.mFovs, rng, 1 + rng() % 4, 1.0f);
    for (unsigned i = 0; i < std::size(kIniNames); ++i)
        if (rng() % 3) p.mParams[StringKeyParser::Crc32(kIniNames[i], 1)] = s1c::IniValue(rng, std::strstr(kIniNames[i], "steps"));
    if (rng() % 3 == 0) p.mParams[rng()] = rng();
}

inline uint32_t Source() { return P(&*fpw.params); }

inline void NoteVector(unsigned off)
{
    const auto &v = *reinterpret_cast<const cTSCameraFloatVector *>(gFp + off);
    drawfx::Note("vector", {off, uint32_t(v.size())});
    for (float f : v) drawfx::NoteFloat("vector float", f);
}

// The object's state (words that are ours map to the image's tables; pointers by owner; the list by content).
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x08u, 0x0cu, 0x60u, 0x2ccu, 0x2d4u, 0x2d8u, 0x2e0u, 0x2e4u, 0x2e8u})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, counts", {Word(0x2c8), Word(0x2d0), Word(0x2dc), Word(0x2ec), Word(0x04)});
    // The generic controller's members (the controller at +0x08: its members +0x10..0x60, s1fx's offsets plus 8).
    drawfx::Note("generic word", Word(0x10));
    const uint32_t cap = Word(0x28);
    drawfx::Note("name", {Word(0x24), cap, Word(0x2c)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gFp + 0x14) : reinterpret_cast<const char *>(gFp + 0x14));
    drawfx::Note("manager", drawfx::Norm(Word(0x30)));
    drawfx::Note("pose", {Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44), Word(0x48), Word(0x4c)});
    drawfx::Note("params", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gFp + 0x50)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x58) != 0), Word(0x5c)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gFp + 0x58)) drawfx::Note("message id", id);
    // The first-person members (+0x64..0x2c8): the field-of-view list by content, the rest as words.
    NoteVector(0x26c);
    std::vector<uint32_t> words;
    for (unsigned off = 0x64; off < 0x2c8; off += 4) {
        if (off >= 0x26c && off < 0x278) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x2c8) {
            words.resize(8);
            drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
            words.clear();
        }
    }
}

inline void NoteWorld()
{
    drawfx::Note("fp refs", {uint32_t(fpw.winmgr.refs), uint32_t(fpw.cursors.refs), uint32_t(fpw.main.refs),
                             uint32_t(fpw.view.refs), uint32_t(fpw.canvas.refs), uint32_t(fpw.viewer.refs)});
    s1fx::NoteWorld();
}

} // namespace fpfx

// ==== nTSSG::cCameraLive (lane 261124o; src/sg/cCameraLive.h) ====
// The live-mode camera built in a static buffer (0x4d0 bytes) by either side's constructor 0x3582a0, over s1fx's world
// (the Sims 1 controller's bodies it inherits reach the same fakes), plus the fakes its own bodies reach, each standing
// for the game's producer or consumer:
//   - the lot view 800 at GetCachedSingletonB's cell 0x10cc28c (the build-mode level view, cTSLotViewController's
//     interface; set at lot load; null per seed: the cell empty, the getter's acquire finds nothing in this framework):
//     26 the level (0-3), 27 / 29 setters logged, 28 the view, 35 the level-view flag, 43 the lot id, 44 logged;
//   - the game 801 at TSGlobals's cell 0x10cc288 (cTSGlobals / the game's top object): 26 the lots manager 802
//     (or none), 3 the object 803 (or none), whose slot 15 answers the drawn word for 0x2d;
//   - the lots 802: 39 the active lot 804 (or none), 43 the lot by id (logged; 804 or none);
//   - the lot 804 (counted: Update AddRefs and Releases it): 8 its data 805;
//   - the lot data 805: 36 the level count (int16), 33 the lot's fixed-point cell (a pair the test owns), 188 the drawn
//     flag, 42 logged (its scratch pointer and two zeros) answering a word;
//   - the mode object 806 at GetGameStateController's cell 0x10cc2a8: 5 the game's mode (neighbourhood, lot or another);
//   - the world DB 807 at CachedWorldDB's cell 0x10cc45c (nTSWorld::cIWorldDB, world/cWorldDB.h): the bounds 75-78 per
//     seed, 39 the partitions 808 (80 logged, a drawn word), 88 the lowest level, and per tile (x, y, level by a hash
//     with the seed) 73 IsInterior, 51 HasAnyFloor, 62 GetElevation (level * 3 plus quarter steps; a NaN on one tile in
//     16, beyond what the world gives, to pin the order of the maxima that take it);
//   - the scene graph system 809 at CachedServiceGetter's cell 0x10cc458: 46 the object 810, its 12 the visitor 811
//     (only passed on); the scene holder 812 at cell 0x10cc460 (the system's slot 33): 17 the scene 813 or none; the
//     scene's 92 SceneRayCast logs the ray and writes t from a fixed sequence (hit about three times in four; a NaN t
//     one time in 16, as for the elevations);
//   - the camera controller manager 814 (sg/cITSCameraControllerManager.h; what the manager passes generic slot 2):
//     20 ActivateController logs the name, 33 the viewer (none), 39 IsHeld, 40 the active controller (Active below or
//     none);
//   - the active controller (a test object with the generic interface's layout: its slot 12 GetName answers a drawn
//     name, its virtual base 815's QueryInterface gives s1m's other controller for the Sims 1 iid, as a Sims 1 camera's);
//   - the EnableMessages context 816 (the viewer-ref node the manager passes): 31 the scene (s1c's) or none, 139 / 140
//     s1c's entry and view;
//   - the settings' liveCameraConstraints (s1c's settings 550, its slot 9 chained), present per seed;
//   - the live parameters in s1c's parameter block;
//   - stood in on both sides (verified on their own): the Sims 1 controller's OnQuery 0xb48110 and Update 0xb4c1b0 (they
//     log their words and answer false), FixedToPosition 0x7dcc00 (logs the cell and level, writes cell / 65536 and
//     level * 3).
#include "sg/cCameraLive.h"
#include "world/WorldTileMath.h"

#define LIVECAM_TABLES(X)                                                                                                  \
    X(LiveCamVt, "??_7cCameraLive@nTSSG@@6BcTSCameraGenericController@@@", 0xdba6fc)                                        \
    X(LiveCamVtTarget, "??_7cCameraLive@nTSSG@@6BcIGZMessageTarget@@@", 0xdba738)                                           \
    X(LiveCamVtBehavior, "??_7cCameraLive@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdba74c)                               \
    X(LiveCamVtGeneric, "??_7cCameraLive@nTSSG@@6BcITSCameraGenericController@@@", 0xdba78c)                                \
    X(LiveCamVtMessage,                                                                                                    \
      "??_7cCameraLive@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                          \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdba7dc)                                                                                                            \
    X(LiveCamVtTemplate,                                                                                                   \
      "??_7cCameraLive@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                          \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdba7f0)                                                                                                            \
    X(LiveCamVtSettings, "??_7cCameraLive@nTSSG@@6BcITSCameraSmoothSims1Controller@@@", 0xdba7f8)                           \
    X(LiveCamVbt, "??_8cCameraLive@nTSSG@@7B@", 0xdba874)                                                                   \
    X(LiveCamVbtGeneric, "??_8cCameraLive@nTSSG@@7BcITSCameraGenericController@@@", 0xdba88c)                               \
    X(LiveCamVbtTemplate, "??_8cCameraLive@nTSSG@@7BcGenericControllerV@@@", 0xdba894)                                      \
    X(LiveCamVbtSettings, "??_8cCameraLive@nTSSG@@7BcITSCameraSmoothSims1Controller@@@", 0xdba8a4)
VTFACES_TABLES(LIVECAM_TABLES);

// Our Sims 1 OnQuery and Update (virtual members) by their code, for the stand-ins.
#pragma comment(linker, "/alternatename:_L261124o_S1OnQuery=?OnQuery@cTSCameraSmoothSims1Controller@@UAE_NIIPAX@Z")
#pragma comment(linker,                                                                                                    \
                "/alternatename:_L261124o_S1Update=?Update@cTSCameraSmoothSims1Controller@@UAEXIPAVcIViewerRefNode@nGZSceneGraph@@@Z")
extern "C" const uint8_t L261124o_S1OnQuery, L261124o_S1Update;

namespace livefx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Live = nTSSG::cCameraLive;
using s1fx::FaceIndex;
using s1fx::kOwn, s1fx::kTarget, s1fx::kBehavior, s1fx::kGeneric, s1fx::kMessage, s1fx::kTemplate, s1fx::kSettings,
    s1fx::kFaces, s1fx::kFaceSlots;
using s1fx::UnknownSlots;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(LIVECAM_TABLES, w, s1fx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x72000000, kTablesTag = 0x71000000;
constexpr uint32_t kModeNeighborhood = 0xabea28c7, kModeLot = 0x0bea28c2;

constexpr unsigned kFaceOffset[kFaces] = {0,
                                          Live::kMessageTargetOffset,
                                          Live::kBehaviorOffset,
                                          Live::kGenericOffset,
                                          Live::kMessage2Offset,
                                          Live::kTemplateOffset,
                                          Live::kSettingsOffset};

// ---- the object ----
alignas(16) inline uint8_t gLive[0x4d0];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gLive + offset); }
inline void *Face(unsigned face) { return gLive + kFaceOffset[face]; }
// (s1fx's faces by enum: ADL would find s1fx::Face too, this exact match picks ours)
inline void *Face(FaceIndex face) { return gLive + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x4c0) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gLive, 0xa5, sizeof gLive);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0x3582a0)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraLiveConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gLive, nullptr, 1) == gLive));
}
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

inline void *gTables[kFaces][32];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the world ----
inline constexpr auto kLotViewSlots = UnknownSlots<45>({{26, {0, Ret::Int, true, "GetLevel", ""}},
                                                       {27, {1, Ret::Int, true, "SetLevel", "u"}},
                                                       {28, {0, Ret::Int, true, "GetView", ""}},
                                                       {29, {1, Ret::Int, true, "SetView", "u"}},
                                                       {35, {0, Ret::Int, true, "IsLevelView", ""}},
                                                       {43, {0, Ret::Int, true, "GetLotId", ""}},
                                                       {44, {1, Ret::Int, true, "Slot44", "u"}}});
inline constexpr drawfx::Iface kLotView{"cITSLotViewController", 45, kLotViewSlots.data(), false, drawfx::kTestTable};
// (6 and 11: the neighbourhood camera's, hoodfx below)
inline constexpr auto kGameSlots = UnknownSlots<27>({{3, {0, Ret::Int, true, "Slot3", ""}},
                                                    {6, {0, Ret::Int, true, "GetNeighborhood", ""}},
                                                    {11, {0, Ret::Int, true, "GetNeighborhoodTerrain", ""}},
                                                    {26, {0, Ret::Int, true, "GetLots", ""}}});
inline constexpr drawfx::Iface kGame{"cTSGlobals", 27, kGameSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kObj3Slots = UnknownSlots<16>({{15, {1, Ret::Int, true, "Slot15", "u"}}});
inline constexpr drawfx::Iface kObj3{"cTSGlobalsSlot3", 16, kObj3Slots.data(), false, drawfx::kTestTable};
inline constexpr auto kLotsSlots = UnknownSlots<44>({{39, {0, Ret::Int, true, "GetActiveLot", ""}},
                                                    {43, {1, Ret::Int, true, "GetLot", "u"}}});
inline constexpr drawfx::Iface kLots{"cITSLotManager", 44, kLotsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kLotSlots = UnknownSlots<9>({{8, {0, Ret::Int, true, "GetData", ""}}});
inline constexpr drawfx::Iface kLot{"cITSLot", 9, kLotSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kLotDataSlots = UnknownSlots<189>({{33, {0, Ret::Int, true, "GetCell", ""}},
                                                        {36, {0, Ret::Int, true, "GetLevelCount", ""}},
                                                        {42, {1, Ret::Int, true, "GetPosition", "a"}},
                                                        {188, {0, Ret::Int, true, "Slot188", ""}}});
inline constexpr drawfx::Iface kLotData{"cITSLotData", 189, kLotDataSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kModeSlots = UnknownSlots<6>({{5, {0, Ret::Int, true, "GetMode", ""}}});
inline constexpr drawfx::Iface kMode{"cTSMode", 6, kModeSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kWorldSlots = UnknownSlots<89>({{39, {0, Ret::Int, true, "GetPartitions", ""}},
                                                     {51, {3, Ret::Int, true, "HasAnyFloor", "W3bb"}},
                                                     {62, {1, Ret::Float, true, "GetElevation", "W3"}},
                                                     {73, {1, Ret::Int, true, "IsInterior", "W3"}},
                                                     {75, {0, Ret::Float, true, "GetMinXF", ""}},
                                                     {76, {0, Ret::Float, true, "GetMinYF", ""}},
                                                     {77, {0, Ret::Float, true, "GetMaxXF", ""}},
                                                     {78, {0, Ret::Float, true, "GetMaxYF", ""}},
                                                     {88, {0, Ret::Int, true, "GetMinLevel", ""}}});
inline constexpr drawfx::Iface kWorld{"cIWorldDB", 89, kWorldSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kPartitionsSlots = UnknownSlots<81>({{80, {3, Ret::Int, true, "GetRoomAtPosition", "uuu"}}});
inline constexpr drawfx::Iface kPartitions{"cIWorldPartitions", 81, kPartitionsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSceneSystemSlots = UnknownSlots<47>({{46, {0, Ret::Int, true, "Slot46", ""}}});
inline constexpr drawfx::Iface kSceneSystem{"cISGSystem", 47, kSceneSystemSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSceneObjectSlots = UnknownSlots<13>({{12, {0, Ret::Int, true, "GetVisitor", ""}}});
inline constexpr drawfx::Iface kSceneObject{"cISGSystemObject", 13, kSceneObjectSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kHolderSlots = UnknownSlots<18>({{17, {0, Ret::Int, true, "GetScene", ""}}});
inline constexpr drawfx::Iface kHolder{"cISceneHolder", 18, kHolderSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSceneSlots = s1c::NodeSlots<93>({{92, {3, Ret::Int, true, "SceneRayCast", "aaG6"}}});
inline constexpr drawfx::Iface kScene{"cISceneNode", 93, kSceneSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kManagerSlots = UnknownSlots<41>({{20, {1, Ret::Int, true, "ActivateController", "s"}},
                                                       {33, {0, Ret::Int, true, "GetViewer", ""}},
                                                       {39, {0, Ret::Int, true, "IsHeld", ""}},
                                                       {40, {0, Ret::Int, true, "GetPreviousController", ""}}});
inline constexpr drawfx::Iface kManager{"cITSCameraControllerManager", 41, kManagerSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kContextSlots = s1c::NodeSlots<141>({{31, {0, Ret::Int, true, "GetFromParent31", ""}},
                                                          {139, {1, Ret::Int, true, "GetEntry", "u"}},
                                                          {140, {2, Ret::Int, true, "GetView", "au"}}});
inline constexpr drawfx::Iface kContext{"cIViewerRefNode", 141, kContextSlots.data(), false, drawfx::kTestTable};

// The active controller: a generic interface's table word (slot 12 GetName), its vbptr and the virtual base.
struct Active {
    void **vt;
    const int32_t *vbptr;
    int32_t vbtable[2];
    Fake unk; // 815
};

struct World {
    Fake lotView, game, obj3, lots, lot, lotData, mode, world, partitions; // 800-808
    Fake system, object, visitor, holder, scene;                          // 809-813
    Fake manager;                                                          // 814
    Fake context;                                                          // 816
    Active active;
    void *activeVt[13];
    const char *name;
    int32_t cell[2];
    uint32_t seed;
    // A second stream for draws added to the program after its sequence was settled (the message flags byte, the
    // planted bookmark words), so that the main sequence, and the states it reaches, stay as they were.
    std::mt19937 extra;
    uint32_t rays;
    bool hasActive, constraintsPresent;
    uint8_t constraints;
};
inline World lw;

inline const char *__fastcall ActiveName(void *, void *) { return lw.name; }

inline uint32_t ActiveQuery(Fake &, const uint32_t *a)
{
    drawfx::Note("active query", a[0]);
    if (a[0] != cITSCameraSmoothSims1Controller::kIid) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = s1m::Other();
    ++s1m::s1mw.other.behavior.refs;
    return 1;
}

inline uint32_t TileHash(const uint32_t *a, uint32_t salt)
{
    const auto *const t = reinterpret_cast<const int32_t *>(uintptr_t(a[0]));
    uint32_t h = uint32_t(t[0]) * 73856093u ^ uint32_t(t[1]) * 19349663u ^ uint32_t(t[2]) * 83492791u ^ lw.seed * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    return (h ^ (h >> 15)) * salt;
}
inline uint32_t IsInterior(Fake &, const uint32_t *a) { return uint32_t(TileHash(a, 3) % 3 != 0); }
inline uint32_t HasAnyFloor(Fake &, const uint32_t *a) { return uint32_t(TileHash(a, 5) % 2); }
inline uint32_t Elevation(Fake &, const uint32_t *a)
{
    const auto *const t = reinterpret_cast<const int32_t *>(uintptr_t(a[0]));
    if (TileHash(a, 11) % 16 == 0) return 0x7fc00000u; // a NaN now and then: pins the order of the maxima taking it
    return std::bit_cast<uint32_t>(float(t[2]) * 3.0f + float(TileHash(a, 7) % 8) * 0.25f);
}
inline uint32_t RayCast(Fake &, const uint32_t *a)
{
    static constexpr float kT[] = {0.25f, 0.5f, 0.75f, 1.0f, 50.0f, 150.0f, 210.0f};
    const uint32_t k = lw.rays++;
    *reinterpret_cast<float *>(uintptr_t(a[0])) = kT[(k * 5u + lw.seed) % 7];
    if (((k * 7u + lw.seed) * 2246822519u >> 27) % 16 == 0) // a NaN t now and then (as for the elevations)
        *reinterpret_cast<float *>(uintptr_t(a[0])) = std::bit_cast<float>(0x7fc00000u);
    return uint32_t(((k + lw.seed) * 2654435761u >> 28) % 4 != 0);
}

// The settings' liveCameraConstraints (the key's text and the any's type noted), else s1c's keys.
inline uint32_t GetProperty(Fake &self, const uint32_t *a)
{
    const auto *const key = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]));
    if (!(*key == "liveCameraConstraints")) return s1c::GetPropertyValue(self, a);
    sgfx::NoteText("settings key", key->c_str());
    auto *const any = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    using TypeFn = uint32_t(__thiscall *)(void *);
    drawfx::Note("any type", (*reinterpret_cast<TypeFn **>(any))[4](any));
    if (!lw.constraintsPresent) return 0;
    any[4] = lw.constraints;
    return 1;
}

// ---- the stand-ins ----
inline uint32_t __fastcall StandQuery(void *self, void *, uint32_t type, uint32_t arg1, uint32_t data)
{
    drawfx::Note("s1 query", {drawfx::Norm(P(self)), type, arg1, uint32_t(data != 0)});
    return 0;
}
inline void __fastcall StandUpdate(void *self, void *, uint32_t ms, void *viewer)
{
    drawfx::Note("s1 update", {drawfx::Norm(P(self)), ms, drawfx::Norm(P(viewer))});
}
inline float *__cdecl StandFixed(float *out, const int32_t *fixed, int32_t level)
{
    drawfx::Note("fixed to position", {uint32_t(fixed[0]), uint32_t(fixed[1]), uint32_t(level)});
    out[0] = float(fixed[0]) / 65536.0f;
    out[1] = float(fixed[1]) / 65536.0f;
    out[2] = float(level) * 3.0f;
    return out;
}

// For a whole test: s1fx's scope, the three stand-ins, the cells.
struct Scope {
    s1fx::Scope base;
    shape::StandIn query{0xb48110, const_cast<uint8_t *>(&L261124o_S1OnQuery), &StandQuery};
    shape::StandIn update{0xb4c1b0, const_cast<uint8_t *>(&L261124o_S1Update), &StandUpdate};
    shape::StandIn fixed{0x7dcc00, &worldmath::FixedToPosition, &StandFixed};
};

inline float LiveParam(std::mt19937 &rng) { return 0.5f + float(rng() % 11) * 0.25f; }

// Each side's world: s1fx's, then the live fakes, cells and parameters.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    s1fx::Build(seed, cells);
    std::mt19937 rng(seed * 71u + 17u);
    drawfx::AddRange(gLive, sizeof gLive, kObjectTag);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    lw.seed = seed;
    lw.extra.seed(seed * 2654435761u + 5u);
    lw.rays = 0;
    lw.lotView.Reset<kLotView>(800);
    lw.lotView.Returns(26, rng() % 4);
    lw.lotView.Returns(28, rng() % 3 ? rng() % 4 : rng());
    lw.lotView.Returns(35, rng() % 2);
    lw.lotView.Returns(43, 0x100 + rng() % 4);
    cells.Set(0x10cc28c, rng() % 5 ? &lw.lotView : nullptr);
    lw.game.Reset<kGame>(801);
    lw.obj3.Reset<kObj3>(803);
    lw.obj3.Returns(15, rng() % 3 ? rng() % 2 : 0x10000u);
    lw.game.Returns(3, rng() % 4 ? &lw.obj3 : nullptr);
    lw.lots.Reset<kLots>(802);
    lw.game.Returns(26, rng() % 5 ? &lw.lots : nullptr);
    cells.Set(0x10cc288, &lw.game);
    lw.lot.Reset<kLot>(804);
    lw.lots.Returns(39, rng() % 4 ? &lw.lot : nullptr);
    lw.lots.Returns(43, rng() % 4 ? &lw.lot : nullptr);
    lw.lotData.Reset<kLotData>(805);
    lw.lot.Returns(8, &lw.lotData);
    lw.lotData.Returns(36, rng() % 4 ? 1 + rng() % 4 : 0xffff0002u);
    lw.cell[0] = int32_t(rng() % 64) << 16 | int32_t(rng() % 4) << 14;
    lw.cell[1] = int32_t(rng() % 64) << 16;
    lw.lotData.Returns(33, lw.cell);
    lw.lotData.Returns(188, rng() % 4 ? 1u : 0u);
    lw.lotData.Returns(42, rng());
    lw.mode.Reset<kMode>(806);
    static constexpr uint32_t kModes[] = {kModeNeighborhood, kModeLot, kModeLot, 0x12345678};
    lw.mode.Returns(5, kModes[rng() % 4]);
    cells.Set(0x10cc2a8, &lw.mode);
    lw.world.Reset<kWorld>(807);
    lw.partitions.Reset<kPartitions>(808);
    lw.partitions.Returns(80, rng() % 2 ? 0u : rng() % 2 ? 1u : 0x10000u);
    lw.world.Returns(39, &lw.partitions);
    const float minX = float(rng() % 3) * 0.5f, minY = float(rng() % 3) * 0.5f;
    lw.world.ReturnsFloat(75, minX);
    lw.world.ReturnsFloat(76, minY);
    lw.world.ReturnsFloat(77, minX + float(rng() % 8) * 4.0f + 2.0f);
    lw.world.ReturnsFloat(78, minY + float(rng() % 8) * 4.0f + 2.0f);
    lw.world.Returns(88, uint32_t(int32_t(rng() % 3) - 1));
    lw.world.On(73, &IsInterior);
    lw.world.On(51, &HasAnyFloor);
    lw.world.On(62, &Elevation);
    cells.Set(0x10cc45c, &lw.world);
    lw.system.Reset<kSceneSystem>(809);
    lw.object.Reset<kSceneObject>(810);
    lw.visitor.Reset<sgfx::kUnknown>(811);
    lw.system.Returns(46, &lw.object);
    lw.object.Returns(12, &lw.visitor);
    cells.Set(0x10cc458, &lw.system);
    lw.holder.Reset<kHolder>(812);
    lw.scene.Reset<kScene>(813);
    lw.scene.On(92, &RayCast);
    lw.holder.Returns(17, rng() % 6 ? &lw.scene : nullptr);
    cells.Set(0x10cc460, &lw.holder);
    lw.manager.Reset<kManager>(814);
    lw.manager.Returns(39, uint32_t(rng() % 4 == 0));
    lw.active.unk.Reset<sgfx::kUnknown>(815);
    lw.active.unk.On(0, &ActiveQuery);
    lw.active.vbtable[0] = -4;
    lw.active.vbtable[1] = int32_t(P(&lw.active.unk) - P(&lw.active.vbptr));
    lw.active.vbptr = lw.active.vbtable;
    std::fill(std::begin(lw.activeVt), std::end(lw.activeVt), nullptr);
    lw.activeVt[12] = reinterpret_cast<void *>(&ActiveName);
    lw.active.vt = lw.activeVt;
    static const char *const kNames[] = {"Build", "Live", "CameraMan", "live", "CameraManNH", nullptr};
    lw.name = kNames[rng() % 6];
    lw.hasActive = rng() % 5 != 0;
    lw.manager.Returns(40, lw.hasActive ? static_cast<const void *>(&lw.active) : nullptr);
    lw.context.Reset<kContext>(816);
    lw.context.Returns(31, rng() % 4 ? &s1c::s1cw.scene : nullptr);
    lw.context.On(139, &s1c::GetViewEntry);
    lw.context.On(140, &s1c::GetView);
    s1c::DrawView(rng);
    lw.constraintsPresent = rng() % 4 != 0;
    lw.constraints = uint8_t(rng() % 3 ? 1 : 0);
    s1c::s1cw.settings.On(9, &GetProperty);
    static const char *const kLiveParams[] = {"pivotheightabovefloor", "constraintwidth",       "defaultcamerapitch",
                                              "cornersampleoffset",    "cornersampleratio",     "floorheightsamplerange",
                                              "floorheightsampleinnerrange"};
    for (const char *name : kLiveParams)
        if (rng() % 3) s1c::s1cw.params->mParams[StringKeyParser::Crc32(name, 1)] = std::bit_cast<uint32_t>(LiveParam(rng));
}

inline void NoteVector(unsigned off)
{
    const auto &v = *reinterpret_cast<const cTSCameraFloatVector *>(gLive + off);
    drawfx::Note("vector", {off, uint32_t(v.size())});
    for (float f : v) drawfx::NoteFloat("vector float", f);
}

// The object's state, as s1fx::NoteObject (the Sims 1 part at the same offsets), then the live members.
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x04u, 0x08u, 0x58u, 0x4a0u, 0x4a8u, 0x4acu, 0x4b4u, 0x4b8u, 0x4bcu, 0x4c8u, 0x4ccu})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x49c), Word(0x4a4), Word(0x4b0), Word(0x4c4), Word(0x4c0)});
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gLive + 0xc) : reinterpret_cast<const char *>(gLive + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gLive + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gLive + 0x50)) drawfx::Note("message id", id);
    static constexpr unsigned kVectors[] = {0x5c, 0x70, 0x7c, 0x88, 0x94, 0xa0, 0x18c, 0x198};
    for (unsigned off : kVectors) NoteVector(off);
    drawfx::Note("references", {drawfx::Norm(Word(0x188)), drawfx::Norm(Word(0x1bc)), drawfx::Norm(Word(0x1c0)),
                                drawfx::Norm(Word(0x440))});
    const uint32_t partCap = Word(0x1d8);
    drawfx::Note("part", {Word(0x1d4), partCap});
    sgfx::NoteText("part text", partCap > 15 ? *reinterpret_cast<const char **>(gLive + 0x1c4)
                                             : reinterpret_cast<const char *>(gLive + 0x1c4));
    std::vector<uint32_t> words;
    auto flush = [&](unsigned off) {
        while (words.size() < 8) words.push_back(0);
        drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
        words.clear();
    };
    for (unsigned off = 0x5c; off < 0x480; off += 4) {
        bool skip = off == 0x188 || off == 0x1bc || off == 0x1c0 || off == 0x440 || (off >= 0x1c4 && off < 0x1dc);
        for (unsigned v : kVectors) skip = skip || (off >= v && off < v + 0xc);
        if (skip) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x480) flush(off);
    }
    // The live members past the set: the two flags (bytes), the three floats, the zoom-on-entry flag.
    drawfx::Note("live", {uint32_t(gLive[0x488]), uint32_t(gLive[0x489]), Word(0x48c), Word(0x490), Word(0x494),
                          uint32_t(gLive[0x498])});
    drawfx::Note("live ids", {uint32_t(Word(0x480) != 0), Word(0x484)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gLive + 0x480)) drawfx::Note("live id", id);
}

inline void NoteWorld()
{
    drawfx::Note("live refs", {uint32_t(lw.lotView.refs), uint32_t(lw.game.refs), uint32_t(lw.lots.refs),
                               uint32_t(lw.lot.refs), uint32_t(lw.lotData.refs), uint32_t(lw.world.refs),
                               uint32_t(lw.system.refs), uint32_t(lw.object.refs), uint32_t(lw.holder.refs),
                               uint32_t(lw.scene.refs), uint32_t(lw.manager.refs), uint32_t(lw.active.unk.refs),
                               uint32_t(lw.context.refs), uint32_t(s1m::s1mw.other.behavior.refs)});
    s1fx::NoteWorld();
}

// The object's manager (generic slot 2, counted) set to the manager fake, or none.
inline void SetManager(bool none)
{
    const uint32_t manager = none ? 0u : P(&lw.manager);
    vtfaces::CallSlot(Face(kGeneric), 2, 1, &manager);
}

} // namespace livefx

// ==== nTSSG::cCameraNeighborhood (lane 261124o; src/sg/cCameraNeighborhood.h) ====
// The neighbourhood camera built in a static buffer (0x498 bytes) by either side's constructor 0x35ab10, over livefx's
// world (the Sims 1 controller's bodies it inherits reach the same fakes; the lot view, the game, the mode object and the
// manager are livefx's), plus the fakes its own bodies reach, each standing for the game's producer or consumer:
//   - the game 801's slot 6 GetNeighborhood: the neighbourhood 817 (cTSNeighborhood, cITSNeighborhood; always there
//     once the neighbourhood view runs: the camera reads it unchecked): 50 GetTerrainCellSize, 52 / 53 the terrain's
//     vertex counts (128 in the shipped hoods; small here so the point crosses cells, and now and then one past
//     0x7fffffff to pin the signed and unsigned conversions);
//   - the game's slot 11 GetNeighborhoodTerrain: the terrain 818 (cTSNHoodTerrain, cITSNHoodTerrain; set at
//     neighbourhood load; none on one seed in five): 10 GetHeightAt(x, y), a hash of the cell and the seed (mostly
//     [-250, 0) in quarter steps, a NaN on one cell in 16 and a height past 10000 on one in 16, both beyond what the
//     terrain gives, to pin the clamps' and the maximum's order), 16 GetWaterLevel the drawn level.
// The object's five zoom lists (levels, curves A / B, pitches A / B) are moved after construction into test-owned
// buffers of 64 floats with one float in front (FrontedLists): the bodies read the levels at index -1 (ClampToZoomRange,
// when no level clears) and the lists past their ends (ComputePose, IsBelowClearance's curve, PlaceFromViewer), which
// the original leaves to whatever the heap holds there; the test draws those floats. The lists only grow by copy-assign
// (SetZoomLevels, SetZoomCurves) and push_back after clear (SetZoomPitches), up to six entries here: inside the buffers'
// capacity, so they never reallocate. The object's own vector words are put back before it is destroyed.
#include "sg/cCameraNeighborhood.h"

#define HOODCAM_TABLES(X)                                                                                                  \
    X(HoodCamVt, "??_7cCameraNeighborhood@nTSSG@@6BcTSCameraGenericController@@@", 0xdbaabc)                               \
    X(HoodCamVtTarget, "??_7cCameraNeighborhood@nTSSG@@6BcIGZMessageTarget@@@", 0xdbaafc)                                  \
    X(HoodCamVtBehavior, "??_7cCameraNeighborhood@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdbab10)                      \
    X(HoodCamVtGeneric, "??_7cCameraNeighborhood@nTSSG@@6BcITSCameraGenericController@@@", 0xdbab50)                       \
    X(HoodCamVtMessage,                                                                                                    \
      "??_7cCameraNeighborhood@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                  \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbaba0)                                                                                                            \
    X(HoodCamVtTemplate,                                                                                                   \
      "??_7cCameraNeighborhood@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                  \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbabb4)                                                                                                            \
    X(HoodCamVtSettings, "??_7cCameraNeighborhood@nTSSG@@6BcITSCameraSmoothSims1Controller@@@", 0xdbabbc)                  \
    X(HoodCamVbt, "??_8cCameraNeighborhood@nTSSG@@7B@", 0xdbac38)                                                          \
    X(HoodCamVbtGeneric, "??_8cCameraNeighborhood@nTSSG@@7BcITSCameraGenericController@@@", 0xdbac50)                      \
    X(HoodCamVbtTemplate, "??_8cCameraNeighborhood@nTSSG@@7BcGenericControllerV@@@", 0xdbac58)                             \
    X(HoodCamVbtSettings, "??_8cCameraNeighborhood@nTSSG@@7BcITSCameraSmoothSims1Controller@@@", 0xdbac68)
VTFACES_TABLES(HOODCAM_TABLES);

namespace hoodfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Hood = nTSSG::cCameraNeighborhood;
using s1fx::FaceIndex;
using s1fx::kOwn, s1fx::kTarget, s1fx::kBehavior, s1fx::kGeneric, s1fx::kMessage, s1fx::kTemplate, s1fx::kSettings,
    s1fx::kFaces;
using s1fx::UnknownSlots;
using livefx::lw;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(HOODCAM_TABLES, w, s1fx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x73000000, kTablesTag = 0x74000000, kListsTag = 0x75000000;

constexpr unsigned kFaceOffset[kFaces] = {0,
                                          Hood::kMessageTargetOffset,
                                          Hood::kBehaviorOffset,
                                          Hood::kGenericOffset,
                                          Hood::kMessage2Offset,
                                          Hood::kTemplateOffset,
                                          Hood::kSettingsOffset};
// The own face's 15 slots (the Sims 1 controller's 14, then IsBelowClearance); the others as s1fx's.
constexpr unsigned kFaceSlots[kFaces] = {15, 4, 15, 19, 4, 1, 31};
constexpr unsigned kTableOffsets[] = {0x00, 0x04, 0x08, 0x58, 0x468, 0x470, 0x474, 0x47c, 0x480, 0x484, 0x490, 0x494};

// ---- the object ----
alignas(16) inline uint8_t gHood[0x498];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gHood + offset); }
inline void *Face(unsigned face) { return gHood + kFaceOffset[face]; }
inline void *Face(FaceIndex face) { return gHood + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x488) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gHood, 0xa5, sizeof gHood);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0x35ab10)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraNeighborhoodConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gHood, nullptr, 1) == gHood));
}

inline void *gTables[kFaces][32];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the fronted lists ----
constexpr unsigned kListOffsets[5] = {0x70, 0x7c, 0x88, 0x94, 0xa0};
constexpr unsigned kListRoom = 64;
alignas(16) inline float gLists[5][1 + kListRoom]; // [0]: the float before the list; then the list and past it
inline float gListFill[5][1 + kListRoom];           // the drawn floats (Build), laid by Front
inline uint32_t gSavedLists[5][3];
inline bool gFronted = false;

// The object's lists moved into the buffers: their entries copied over the drawn floats.
inline void Front()
{
    for (unsigned k = 0; k < 5; ++k) {
        const unsigned off = kListOffsets[k];
        for (unsigned j = 0; j < 3; ++j) gSavedLists[k][j] = Word(off + 4 * j);
        const uint32_t size = (gSavedLists[k][1] - gSavedLists[k][0]) / 4;
        float *const buf = gLists[k];
        std::copy(std::begin(gListFill[k]), std::end(gListFill[k]), buf);
        for (uint32_t i = 0; i < size && i < kListRoom; ++i)
            buf[1 + i] = reinterpret_cast<const float *>(uintptr_t(gSavedLists[k][0]))[i];
        Word(off) = P(buf + 1), Word(off + 4) = P(buf + 1 + size), Word(off + 8) = P(buf + 1 + kListRoom);
    }
    gFronted = true;
}
// The object's own vector words back (before it is destroyed).
inline void Unfront()
{
    if (!gFronted) return;
    for (unsigned k = 0; k < 5; ++k)
        for (unsigned j = 0; j < 3; ++j) Word(kListOffsets[k] + 4 * j) = gSavedLists[k][j];
    gFronted = false;
}

inline void Destroy()
{
    Unfront();
    vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data());
}

// ---- the world ----
inline constexpr auto kHoodSlots = UnknownSlots<54>({{50, {0, Ret::Float, true, "GetTerrainCellSize", ""}},
                                                    {52, {0, Ret::Int, true, "GetTerrainWidth", ""}},
                                                    {53, {0, Ret::Int, true, "GetTerrainHeight", ""}}});
inline constexpr drawfx::Iface kHoodIface{"cITSNeighborhood", 54, kHoodSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kTerrainSlots = UnknownSlots<17>({{10, {2, Ret::Float, true, "GetHeightAt", "uu"}},
                                                       {16, {0, Ret::Float, true, "GetWaterLevel", ""}}});
inline constexpr drawfx::Iface kTerrain{"cITSNHoodTerrain", 17, kTerrainSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake hood, terrain; // 817, 818
    uint32_t seed;
    bool terrainPresent;
    // A flat terrain (the test's clamp probe): every height `flatHeight`, as GetHeightAt answers on level ground.
    bool flat;
    float flatHeight;
};
inline World hw;

inline uint32_t HeightAt(Fake &, const uint32_t *a)
{
    if (hw.flat) return std::bit_cast<uint32_t>(hw.flatHeight);
    uint32_t h = a[0] * 73856093u ^ a[1] * 19349663u ^ hw.seed * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    if (h % 16 == 0) return 0x7fc00000u;                                  // a NaN now and then
    if (h % 16 == 1) return std::bit_cast<uint32_t>(20000.0f + float(h >> 24)); // past the upper clamp
    return std::bit_cast<uint32_t>(-250.0f + float((h >> 8) % 1000) * 0.25f);
}

// A terrain vertex count: mostly small, now and then 128 (the shipped hoods'), none or one past 0x7fffffff.
inline uint32_t VertexCount(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return 128;
    case 1: return rng() % 4 ? 0u : 0x80000000u + rng() % 16;
    default: return 2 + rng() % 15;
    }
}

// Each side's world: livefx's (s1fx's under it), then the neighbourhood and its terrain, and the lists' drawn floats.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    livefx::Build(seed, cells);
    std::mt19937 rng(seed * 89u + 23u);
    drawfx::AddRange(gHood, sizeof gHood, kObjectTag);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    drawfx::AddRange(gLists, sizeof gLists, kListsTag);
    gFronted = false;
    hw.seed = seed;
    hw.flat = false;
    hw.hood.Reset<kHoodIface>(817);
    static constexpr float kCellSizes[] = {1.0f, 2.0f, 0.5f, 10.0f, 4.0f};
    hw.hood.ReturnsFloat(50, rng() % 8 ? kCellSizes[rng() % 5] : 0.0f);
    hw.hood.Returns(52, VertexCount(rng));
    hw.hood.Returns(53, VertexCount(rng));
    lw.game.Returns(6, &hw.hood);
    hw.terrain.Reset<kTerrain>(818);
    hw.terrain.On(10, &HeightAt);
    hw.terrain.ReturnsFloat(16, float(int(rng() % 81) - 40) * 0.5f);
    hw.terrainPresent = rng() % 5 != 0;
    lw.game.Returns(11, hw.terrainPresent ? static_cast<const void *>(&hw.terrain) : nullptr);
    for (unsigned k = 0; k < 5; ++k)
        for (float &f : gListFill[k])
            f = k == 0   ? 40.0f + camfx::Quarter(rng) * 10.0f // the levels: zooms
                : k < 3  ? camfx::Quarter(rng) * 4.0f            // the curves: distances
                         : camfx::Quarter(rng) * 0.5f;           // the pitches: radians
}

inline void NoteVector(unsigned off)
{
    const auto &v = *reinterpret_cast<const cTSCameraFloatVector *>(gHood + off);
    drawfx::Note("vector", {off, uint32_t(v.size())});
    for (float f : v) drawfx::NoteFloat("vector float", f);
}

// The object's state, as livefx::NoteObject (the Sims 1 part at the same offsets), then the neighbourhood members.
inline void NoteObject()
{
    for (unsigned off : kTableOffsets) drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x464), Word(0x46c), Word(0x478), Word(0x48c), Word(0x488)});
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gHood + 0xc) : reinterpret_cast<const char *>(gHood + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gHood + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gHood + 0x50)) drawfx::Note("message id", id);
    static constexpr unsigned kVectors[] = {0x5c, 0x70, 0x7c, 0x88, 0x94, 0xa0, 0x18c, 0x198};
    for (unsigned off : kVectors) NoteVector(off);
    drawfx::Note("references", {drawfx::Norm(Word(0x188)), drawfx::Norm(Word(0x1bc)), drawfx::Norm(Word(0x1c0)),
                                drawfx::Norm(Word(0x440))});
    const uint32_t partCap = Word(0x1d8);
    drawfx::Note("part", {Word(0x1d4), partCap});
    sgfx::NoteText("part text", partCap > 15 ? *reinterpret_cast<const char **>(gHood + 0x1c4)
                                             : reinterpret_cast<const char *>(gHood + 0x1c4));
    std::vector<uint32_t> words;
    auto flush = [&](unsigned off) {
        while (words.size() < 8) words.push_back(0);
        drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
        words.clear();
    };
    for (unsigned off = 0x5c; off < 0x448; off += 4) {
        bool skip = off == 0x188 || off == 0x1bc || off == 0x1c0 || off == 0x440 || (off >= 0x1c4 && off < 0x1dc);
        for (unsigned v : kVectors) skip = skip || (off >= v && off < v + 0xc);
        if (skip) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x448) flush(off);
    }
    // The neighbourhood members: the width, depth, water level and clearance, the restore flag (a byte), the set.
    drawfx::Note("hood", {Word(0x448), Word(0x44c), Word(0x450), Word(0x454), uint32_t(gHood[0x458])});
    drawfx::Note("hood ids", {uint32_t(Word(0x45c) != 0), Word(0x460)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gHood + 0x45c)) drawfx::Note("hood id", id);
}

inline void NoteWorld()
{
    drawfx::Note("hood refs", {uint32_t(hw.hood.refs), uint32_t(hw.terrain.refs)});
    livefx::NoteWorld();
}

// The object's manager (generic slot 2, counted) set to livefx's manager fake.
inline void SetManager()
{
    const uint32_t manager = P(&lw.manager);
    vtfaces::CallSlot(Face(kGeneric), 2, 1, &manager);
}

} // namespace hoodfx

// ==== nTSSG::cCameraBuild (lane 261124o; src/sg/cCameraBuild.h) ====
// The build and buy modes' camera built in a static buffer (0x47c bytes, the Sims 1 controller's layout) by either side's
// constructor 0x35a1b0, over livefx's world (the lot view, the world database's bounds and the manager are livefx's),
// plus what its own bodies reach beyond it, each standing for the game's producer or consumer:
//   - the world database's bounds (livefx's 75-78): on one seed in eight one bound a NaN, and on one in eight the high
//     X or Y bound below the low one, beyond what the world gives, to pin the order of SetTargetPoint's clamps;
//   - the manager's active controller (livefx's Active): its QueryInterface for the Sims 1 iid answers, on most calls,
//     the other camera below, counted (as a live or build camera answers its Sims 1 face), else false writing nothing;
//   - that other camera (a Sims 1 controller's face as EnableMessages 0x35a6f0 reaches it: a vbptr at +4 whose first
//     virtual base is its behaviour face, the fake 819, whose QueryInterface answers false (so CopyStateFrom 0xb49360
//     copies nothing, as with s1m's other controller), and whose second is its generic face, slot 12 GetName answering a
//     drawn name ("Live" in some case or another, the build camera's, the camera man's, none).
// The five zoom lists are moved into test-owned buffers with drawn floats in front and past their ends, as hoodfx's
// (the Sims 1 bodies the camera inherits read past the lists' ends).
#include "sg/cCameraBuild.h"

#define BUILDCAM_TABLES(X)                                                                                                 \
    X(BuildCamVt, "??_7cCameraBuild@nTSSG@@6BcTSCameraGenericController@@@", 0xdba8f4)                                     \
    X(BuildCamVtTarget, "??_7cCameraBuild@nTSSG@@6BcIGZMessageTarget@@@", 0xdba930)                                        \
    X(BuildCamVtBehavior, "??_7cCameraBuild@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdba944)                            \
    X(BuildCamVtGeneric, "??_7cCameraBuild@nTSSG@@6BcITSCameraGenericController@@@", 0xdba984)                             \
    X(BuildCamVtMessage,                                                                                                   \
      "??_7cCameraBuild@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                         \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdba9d4)                                                                                                            \
    X(BuildCamVtTemplate,                                                                                                  \
      "??_7cCameraBuild@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                         \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdba9e8)                                                                                                            \
    X(BuildCamVtSettings, "??_7cCameraBuild@nTSSG@@6BcITSCameraSmoothSims1Controller@@@", 0xdba9f0)                        \
    X(BuildCamVbt, "??_8cCameraBuild@nTSSG@@7B@", 0xdbaa6c)                                                                \
    X(BuildCamVbtGeneric, "??_8cCameraBuild@nTSSG@@7BcITSCameraGenericController@@@", 0xdbaa84)                            \
    X(BuildCamVbtTemplate, "??_8cCameraBuild@nTSSG@@7BcGenericControllerV@@@", 0xdbaa8c)                                   \
    X(BuildCamVbtSettings, "??_8cCameraBuild@nTSSG@@7BcITSCameraSmoothSims1Controller@@@", 0xdbaa9c)
VTFACES_TABLES(BUILDCAM_TABLES);

namespace buildfx {

using drawfx::Fake;
using drawfx::P;
using Cam = nTSSG::cCameraBuild;
using s1fx::FaceIndex;
using s1fx::kOwn, s1fx::kTarget, s1fx::kBehavior, s1fx::kGeneric, s1fx::kMessage, s1fx::kTemplate, s1fx::kSettings,
    s1fx::kFaces, s1fx::kFaceOffset, s1fx::kFaceSlots;
using livefx::lw;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(BUILDCAM_TABLES, w, s1fx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x6e000000, kTablesTag = 0x6f000000, kListsTag = 0x70000000;

constexpr unsigned kTableOffsets[] = {0x00, 0x04, 0x08, 0x58, 0x44c, 0x454, 0x458, 0x460, 0x464, 0x468, 0x474, 0x478};

// ---- the object ----
alignas(16) inline uint8_t gBuild[0x47c];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gBuild + offset); }
inline void *Face(unsigned face) { return gBuild + kFaceOffset[face]; }
inline void *Face(FaceIndex face) { return gBuild + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x46c) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gBuild, 0xa5, sizeof gBuild);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0x35a1b0)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraBuildConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gBuild, nullptr, 1) == gBuild));
}

inline void *gTables[kFaces][32];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the fronted lists (as hoodfx's) ----
constexpr unsigned kListOffsets[5] = {0x70, 0x7c, 0x88, 0x94, 0xa0};
constexpr unsigned kListRoom = 64;
alignas(16) inline float gLists[5][1 + kListRoom];
inline float gListFill[5][1 + kListRoom];
inline uint32_t gSavedLists[5][3];
inline bool gFronted = false;

inline void Front()
{
    for (unsigned k = 0; k < 5; ++k) {
        const unsigned off = kListOffsets[k];
        for (unsigned j = 0; j < 3; ++j) gSavedLists[k][j] = Word(off + 4 * j);
        const uint32_t size = (gSavedLists[k][1] - gSavedLists[k][0]) / 4;
        float *const buf = gLists[k];
        std::copy(std::begin(gListFill[k]), std::end(gListFill[k]), buf);
        for (uint32_t i = 0; i < size && i < kListRoom; ++i)
            buf[1 + i] = reinterpret_cast<const float *>(uintptr_t(gSavedLists[k][0]))[i];
        Word(off) = P(buf + 1), Word(off + 4) = P(buf + 1 + size), Word(off + 8) = P(buf + 1 + kListRoom);
    }
    gFronted = true;
}
inline void Unfront()
{
    if (!gFronted) return;
    for (unsigned k = 0; k < 5; ++k)
        for (unsigned j = 0; j < 3; ++j) Word(kListOffsets[k] + 4 * j) = gSavedLists[k][j];
    gFronted = false;
}

inline void Destroy()
{
    Unfront();
    vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data());
}

// ---- the world ----
// The other camera: a Sims 1 controller's face (+0 a word, +4 the vbptr), its behaviour face (819) and its generic
// face (a table word: slot 12 GetName).
struct OtherCamera {
    uint32_t word0;
    const int32_t *vbptr;
    int32_t vbtable[3];
    Fake behavior; // 819
    void **genericVt;
};

struct World {
    OtherCamera other;
    void *otherVt[13];
    const char *name;
    std::mt19937 rng; // the active controller's answers
    unsigned answerOneIn;
};
inline World bw;

inline const char *__fastcall OtherName(void *, void *) { return bw.name; }

// The active controller's QueryInterface (livefx's Active, its virtual base 815): the other camera, counted, for the
// Sims 1 iid (on most calls), else false writing nothing.
inline uint32_t ActiveQuery(Fake &, const uint32_t *a)
{
    drawfx::Note("active query", a[0]);
    if (a[0] != cITSCameraSmoothSims1Controller::kIid || bw.rng() % bw.answerOneIn == 0) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&bw.other);
    ++bw.other.behavior.refs;
    return 1;
}

// Each side's world: livefx's (s1fx's under it), the bounds' odd cases, the active controller's answer, the other camera,
// the lists' drawn floats.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    livefx::Build(seed, cells);
    std::mt19937 rng(seed * 97u + 29u);
    drawfx::AddRange(gBuild, sizeof gBuild, kObjectTag);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    drawfx::AddRange(gLists, sizeof gLists, kListsTag);
    gFronted = false;
    switch (rng() % 8) {
    case 0: lw.world.ReturnsFloat(75 + rng() % 4, std::numeric_limits<float>::quiet_NaN()); break;
    case 1: {
        const unsigned axis = rng() % 2; // the high bound a unit or more below the low one
        lw.world.ReturnsFloat(77 + axis, float(rng() % 3) * 0.5f - 1.0f - float(rng() % 4));
        break;
    }
    default: break;
    }
    bw.rng.seed(seed * 2246822519u + 3u);
    bw.answerOneIn = 2 + rng() % 6;
    lw.active.unk.On(0, &ActiveQuery);
    OtherCamera &o = bw.other;
    o.word0 = 0;
    o.vbptr = o.vbtable;
    o.vbtable[0] = -4;
    o.vbtable[1] = int32_t(P(&o.behavior) - P(&o.vbptr));
    o.vbtable[2] = int32_t(P(&o.genericVt) - P(&o.vbptr));
    o.behavior.Reset<s1m::kOther>(819);
    std::fill(std::begin(bw.otherVt), std::end(bw.otherVt), nullptr);
    bw.otherVt[12] = reinterpret_cast<void *>(&OtherName);
    o.genericVt = bw.otherVt;
    static const char *const kNames[] = {"Live", "live", "LIVE", "Build", "CameraMan", "Lives", nullptr};
    bw.name = kNames[rng() % 7];
    for (unsigned k = 0; k < 5; ++k)
        for (float &f : gListFill[k])
            f = k == 0   ? 40.0f + camfx::Quarter(rng) * 10.0f // the levels: zooms
                : k < 3  ? camfx::Quarter(rng) * 4.0f            // the curves: distances
                         : camfx::Quarter(rng) * 0.5f;           // the pitches: radians
}

inline void NoteVector(unsigned off)
{
    const auto &v = *reinterpret_cast<const cTSCameraFloatVector *>(gBuild + off);
    drawfx::Note("vector", {off, uint32_t(v.size())});
    for (float f : v) drawfx::NoteFloat("vector float", f);
}

// The object's state, as s1fx::NoteObject (the class has no members of its own).
inline void NoteObject()
{
    for (unsigned off : kTableOffsets) drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x448), Word(0x450), Word(0x45c), Word(0x470), Word(0x46c)});
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gBuild + 0xc) : reinterpret_cast<const char *>(gBuild + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gBuild + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gBuild + 0x50)) drawfx::Note("message id", id);
    static constexpr unsigned kVectors[] = {0x5c, 0x70, 0x7c, 0x88, 0x94, 0xa0, 0x18c, 0x198};
    for (unsigned off : kVectors) NoteVector(off);
    drawfx::Note("references", {drawfx::Norm(Word(0x188)), drawfx::Norm(Word(0x1bc)), drawfx::Norm(Word(0x1c0)),
                                drawfx::Norm(Word(0x440))});
    const uint32_t partCap = Word(0x1d8);
    drawfx::Note("part", {Word(0x1d4), partCap});
    sgfx::NoteText("part text", partCap > 15 ? *reinterpret_cast<const char **>(gBuild + 0x1c4)
                                             : reinterpret_cast<const char *>(gBuild + 0x1c4));
    std::vector<uint32_t> words;
    auto flush = [&](unsigned off) {
        while (words.size() < 8) words.push_back(0);
        drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
        words.clear();
    };
    for (unsigned off = 0x5c; off < 0x448; off += 4) {
        bool skip = off == 0x188 || off == 0x1bc || off == 0x1c0 || off == 0x440 || (off >= 0x1c4 && off < 0x1dc);
        for (unsigned v : kVectors) skip = skip || (off >= v && off < v + 0xc);
        if (skip) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x448) flush(off);
    }
}

inline void NoteWorld()
{
    drawfx::Note("build refs", uint32_t(bw.other.behavior.refs));
    livefx::NoteWorld();
}

// The object's manager (generic slot 2, counted) set to livefx's manager fake, or none.
inline void SetManager(bool none)
{
    const uint32_t manager = none ? 0u : P(&lw.manager);
    vtfaces::CallSlot(Face(kGeneric), 2, 1, &manager);
}

} // namespace buildfx

// ==== nTSSG::cCameraFirstPersonController (lane 261125b; src/sg/cCameraFirstPersonController.h) ====
// The game's first-person camera built in fpfx's static buffer (0x2f8 of its 0x300 bytes) by either side's constructor
// 0x35bdd0, over fpfx's world (the first-person controller's bodies it inherits reach the same fakes), plus the fakes its
// own bodies reach, each standing for the game's producer or consumer:
//   - the game 900 at TSGlobals's cell 0x10cc288 (cTSGlobals): GetObjectTable 26 answers the object table 901
//     or none (FindHead checks it);
//   - the object table 901 (cITSObjectTable): slot 39 answers the active object (the selected sim; uncounted, FindHead
//     counts it), one of two (902, 903) or none, redrawn between calls (the player selecting another sim);
//   - the active objects 902-903 (cTSObject's face): slot 8 answers the holder 904 (unchecked: the game's objects always
//     have one);
//   - the holder 904 (the object's scene holder): slot 9 (kind 0xfa1c39f7, the composition node's iid, out) writes the
//     node 905 counted and answers true, or answers false writing nothing (as the game's object with no model yet);
//     never true without a node (FindHead then iterates it unchecked: a narrowing the game's holder ensures);
//   - the node 905 (cICompositionTreeNode, sg/SGNodeInterfaces.h): MakeIterator44 44 writes three counted iterators
//     906-908 (cursor, begin, end; as cCompositionTreeNode's 0xa37a40 hands out its children's walk) and answers the out;
//   - the iterators 906-908 (cICompositionTreeNodeIterator, sg/cCompositionTreeIterators.h): IsEqual 4 compares the
//     positions, Get 5 answers the child at the position (null at the end), Next 6 steps;
//   - the children: the joints 909-912 (cITransformNode, answered by QueryInterface on most; GetTag 26 the drawn tag
//     ("head", "Head", "neck", "", none); GetWorldTransform 54 writes the drawn transform (value[0..6]) through its hidden
//     pointer, as cTransformNode's 0xa3b2d0) and sometimes the node itself (the walk starts at it);
//   - the mode object 913 at GetGameStateController's cell 0x10cc2a8 (livefx::kMode): GetMode 5 the lot, the neighbourhood or
//     another mode;
//   - camfx's managers 470-471 (what generic slot 2 is given) as livefx::kManager: ActivateController 20 logs the name;
//   - the rotation from the head's axes to the camera's at 0x10d9bbc (built at startup by 0x1395b0): a drawn unit
//     quaternion planted per seed (the harness runs no static initialisers), restored after the test.
#include "sg/cCameraFirstPersonController.h"

#define FPCCAM_TABLES(X)                                                                                                   \
    X(FpcCamVt,                                                                                                            \
      "??_7cCameraFirstPersonController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcITSCameraSmoothFirstPersonController@@U?$"   \
      "CopyTraits@$1?ts2_rva_10fb424@@3PAVcIConnectionManager@nGZEvent@@A$MP6APAV?$map@IUcEventAttribute@nGZEvent@@U?$"    \
      "less@I@std@@V?$allocator@U?$pair@$$CBIUcEventAttribute@nGZEvent@@@std@@@4@@std@@IPBUcEventAttribute@3@@Z1?"          \
      "SmoothFirstPersonRegistryFor@behavior_copies@nTS@@YAPAV45@I0@Z@behavior_copies@nTS@@@nGZEvent@@@",                  \
      0xdbac8c)                                                                                                            \
    X(FpcCamVtGenericBase, "??_7cCameraFirstPersonController@nTSSG@@6BcTSCameraGenericController@@@", 0xdbad18)            \
    X(FpcCamVtTarget, "??_7cCameraFirstPersonController@nTSSG@@6BcIGZMessageTarget@@@", 0xdbad28)                          \
    X(FpcCamVtBehavior, "??_7cCameraFirstPersonController@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdbad3c)              \
    X(FpcCamVtGeneric, "??_7cCameraFirstPersonController@nTSSG@@6BcITSCameraGenericController@@@", 0xdbad7c)               \
    X(FpcCamVtMessage,                                                                                                     \
      "??_7cCameraFirstPersonController@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                         \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbadcc)                                                                                                            \
    X(FpcCamVtTemplate,                                                                                                    \
      "??_7cCameraFirstPersonController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                         \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbade0)                                                                                                            \
    X(FpcCamVbt, "??_8cCameraFirstPersonController@nTSSG@@7B@", 0xdbade4)                                                  \
    X(FpcCamVbtGeneric, "??_8cCameraFirstPersonController@nTSSG@@7BcITSCameraGenericController@@@", 0xdbadf8)              \
    X(FpcCamVbtTemplate, "??_8cCameraFirstPersonController@nTSSG@@7BcGenericControllerV@@@", 0xdbae00)
VTFACES_TABLES(FPCCAM_TABLES);

namespace fpcfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Cam = nTSSG::cCameraFirstPersonController;
using fpfx::FloatAt;
using fpfx::gFp;
using fpfx::Word;
using s1fx::UnknownSlots;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(FPCCAM_TABLES, w, fpfx::VtWord(w)); }

constexpr uint32_t kTablesTag = 0x6c000000;

enum FaceIndex : uint8_t { kOwn, kTarget, kBehavior, kGeneric, kMessage, kTemplate, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0,
                                          cTSCameraSmoothFirstPersonController::kMessageTargetOffset,
                                          Cam::kBehaviorOffset,
                                          Cam::kGenericOffset,
                                          Cam::kMessage2Offset,
                                          Cam::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {34, 4, 15, 19, 4, 1};
// The table words: the first-person controller's, the last six moved past the two members.
constexpr unsigned kTableOffsets[] = {0x00, 0x08, 0x0c, 0x60, 0x2d4, 0x2dc, 0x2e0, 0x2e8, 0x2ec, 0x2f0};

// ---- the object ----
inline void *Face(unsigned face) { return gFp + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x2f4) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gFp, 0xa5, sizeof gFp);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0x35bdd0)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraFirstPersonControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gFp, nullptr, 1) == gFp));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

inline void *gTables[kFaces][40];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the world ----
inline constexpr auto kGlobalsSlots = UnknownSlots<27>({{26, {0, Ret::Int, true, "GetObjectTable", ""}}});
inline constexpr drawfx::Iface kGlobals{"cITSGlobals", 27, kGlobalsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kObjectsSlots = UnknownSlots<40>({{39, {0, Ret::Int, true, "GetActiveObject", ""}}});
inline constexpr drawfx::Iface kObjects{"cITSObjectTable", 40, kObjectsSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kObjectSlots = UnknownSlots<9>({{8, {0, Ret::Int, true, "GetHolder", ""}}});
inline constexpr drawfx::Iface kObject{"cTSObject", 9, kObjectSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kHolderSlots = UnknownSlots<10>({{9, {3, Ret::Int, true, "GetNode", "uua"}}});
inline constexpr drawfx::Iface kHolder{"cISceneHolder", 10, kHolderSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kNodeSlots = s1c::NodeSlots<45>({{44, {3, Ret::Int, true, "MakeIterator44", "auu"}}});
inline constexpr drawfx::Iface kNode{"cICompositionTreeNode", 45, kNodeSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kIterSlots = UnknownSlots<7>({{4, {1, Ret::Int, true, "IsEqual", "a"}},
                                                   {5, {0, Ret::Int, true, "Get", ""}},
                                                   {6, {0, Ret::Int, true, "Next", ""}}});
inline constexpr drawfx::Iface kIter{"cICompositionTreeNodeIterator", 7, kIterSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kJointSlots = s1c::NodeSlots<55>({{26, {0, Ret::Int, true, "GetTag", ""}},
                                                       {54, {1, Ret::Int, true, "GetWorldTransform", "a"}}});
inline constexpr drawfx::Iface kJoint{"cITransformNode", 55, kJointSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake game;       // 900
    Fake objects;    // 901
    Fake active[2];  // 902-903
    Fake holder;     // 904
    Fake node;       // 905
    Fake iters[3];   // 906-908 (cursor, begin, end)
    Fake joints[4];  // 909-912
    Fake mode;       // 913
    Fake *children[6];
    unsigned childCount;
    bool holderAnswers;
    float rotation[4]; // planted at 0x10d9bbc
};
inline World fcw;

inline uint32_t HolderNode(Fake &, const uint32_t *a)
{
    if (!fcw.holderAnswers) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&fcw.node);
    ++fcw.node.refs;
    return 1;
}
inline uint32_t MakeIterators(Fake &, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < 3; ++i) {
        fcw.iters[i].value[0] = i == 2 ? fcw.childCount : 0;
        ++fcw.iters[i].refs;
        out[i] = P(&fcw.iters[i]);
    }
    return a[0];
}
inline uint32_t IterIsEqual(Fake &self, const uint32_t *a)
{
    const Fake *const other = reinterpret_cast<const Fake *>(uintptr_t(a[0]));
    return other && self.value[0] == other->value[0];
}
inline uint32_t IterGet(Fake &self, const uint32_t *)
{
    return self.value[0] < fcw.childCount ? P(fcw.children[self.value[0]]) : 0u;
}
inline uint32_t IterNext(Fake &self, const uint32_t *) { return ++self.value[0], 0; }

// For a whole test: fpfx's scope and the planted rotation's save.
struct Scope {
    fpfx::Scope base;
    uint8_t savedRotation[16];
    Scope() { std::memcpy(savedRotation, GameAddress<void>(Cam::kHeadToCameraRotation), sizeof savedRotation); }
    ~Scope() { std::memcpy(GameAddress<void>(Cam::kHeadToCameraRotation), savedRotation, sizeof savedRotation); }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

inline constexpr float kUnitQuaternions[][4] = {{0.0f, 0.0f, 0.0f, 1.0f},
                                                {0.0f, 0.0f, 0.6f, 0.8f},
                                                {0.5f, 0.5f, 0.5f, 0.5f},
                                                {0.0f, -0.6f, 0.0f, 0.8f},
                                                {0.6f, 0.0f, 0.0f, -0.8f},
                                                {-0.5f, 0.5f, -0.5f, 0.5f}};
inline constexpr const char *kTags[] = {"head", "Head", "neck", "", nullptr, "head2"};

// The player's moves between calls: another active object (or none), the object table gone, the holder's answer.
inline void Shuffle(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: fcw.objects.Returns(39, &fcw.active[rng() % 2]); break;
    case 1: fcw.objects.Returns(39, rng() % 2 ? &fcw.active[0] : nullptr); break;
    case 2: fcw.game.Returns(26, rng() % 4 ? &fcw.objects : nullptr); break;
    case 3: fcw.holderAnswers = rng() % 3 != 0; break;
    default: break;
    }
}

// Each side's world: fpfx's (s1fx's under it), then the fakes above.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    fpfx::Build(seed, cells);
    std::mt19937 rng(seed * 101u + 7u);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    for (unsigned i = 0; i < 2; ++i) camfx::w.managers[i].Reset<livefx::kManager>(470 + i);
    fcw.game.Reset<kGlobals>(900);
    fcw.objects.Reset<kObjects>(901);
    fcw.game.Returns(26, rng() % 6 ? &fcw.objects : nullptr);
    cells.Set(0x10cc288, &fcw.game);
    for (unsigned i = 0; i < 2; ++i) {
        fcw.active[i].Reset<kObject>(902 + i);
        fcw.active[i].Returns(8, &fcw.holder);
    }
    fcw.objects.Returns(39, rng() % 5 ? &fcw.active[rng() % 2] : nullptr);
    fcw.holder.Reset<kHolder>(904);
    fcw.holder.On(9, &HolderNode);
    fcw.holderAnswers = rng() % 5 != 0;
    fcw.node.Reset<kNode>(905);
    fcw.node.On(44, &MakeIterators);
    for (unsigned i = 0; i < 3; ++i) {
        fcw.iters[i].Reset<kIter>(906 + i);
        fcw.iters[i].On(4, &IterIsEqual);
        fcw.iters[i].On(5, &IterGet);
        fcw.iters[i].On(6, &IterNext);
    }
    for (unsigned i = 0; i < 4; ++i) {
        Fake &j = fcw.joints[i];
        j.Reset<kJoint>(909 + i);
        if (rng() % 5) j.AddFace(nGZSceneGraph::cITransformNode::kIid, j);
        j.Returns(26, static_cast<const void *>(kTags[rng() % 3 ? rng() % 2 : rng() % std::size(kTags)]));
        j.On(54, &s1fx::WorldTransform);
        s1fx::PlantWorld(j, rng, nullptr);
        if (rng() % 3) // most heads a unit rotation; the rest PlantWorld's
            for (unsigned k = 0; k < 4; ++k)
                j.value[3 + k] = std::bit_cast<uint32_t>(kUnitQuaternions[rng() % std::size(kUnitQuaternions)][k]);
    }
    // the children: 0-6 of the joints and the node itself, in a drawn order
    fcw.childCount = rng() % 7;
    for (unsigned i = 0; i < fcw.childCount; ++i)
        fcw.children[i] = rng() % 5 ? &fcw.joints[rng() % 4] : &fcw.node;
    fcw.mode.Reset<livefx::kMode>(913);
    static constexpr uint32_t kModes[] = {Cam::kModeLot, Cam::kModeNeighborhood, Cam::kModeLot, 0x12345678};
    fcw.mode.Returns(5, kModes[rng() % 4]);
    cells.Set(0x10cc2a8, &fcw.mode);
    std::memcpy(fcw.rotation, kUnitQuaternions[rng() % std::size(kUnitQuaternions)], sizeof fcw.rotation);
    std::memcpy(GameAddress<void>(Cam::kHeadToCameraRotation), fcw.rotation, sizeof fcw.rotation);
}

// The object's state (words that are ours map to the image's tables; pointers by owner), then the first-person
// controller's members as fpfx::NoteObject notes them (at the same offsets).
inline void NoteObject()
{
    for (unsigned off : kTableOffsets) drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, counts", {Word(0x2d0), Word(0x2d8), Word(0x2e4), Word(0x2f4), Word(0x04)});
    drawfx::Note("members", {drawfx::Norm(Word(0x2c8)), drawfx::Norm(Word(0x2cc))});
    drawfx::Note("generic word", Word(0x10));
    const uint32_t cap = Word(0x28);
    drawfx::Note("name", {Word(0x24), cap, Word(0x2c)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gFp + 0x14) : reinterpret_cast<const char *>(gFp + 0x14));
    drawfx::Note("manager", drawfx::Norm(Word(0x30)));
    drawfx::Note("pose", {Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44), Word(0x48), Word(0x4c)});
    drawfx::Note("params", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gFp + 0x50)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x58) != 0), Word(0x5c)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gFp + 0x58)) drawfx::Note("message id", id);
    fpfx::NoteVector(0x26c);
    std::vector<uint32_t> words;
    for (unsigned off = 0x64; off < 0x2c8; off += 4) {
        if (off >= 0x26c && off < 0x278) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x2c8) {
            words.resize(8);
            drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
            words.clear();
        }
    }
}

inline void NoteWorld()
{
    drawfx::Note("fpc refs", {uint32_t(fcw.game.refs), uint32_t(fcw.objects.refs), uint32_t(fcw.active[0].refs),
                              uint32_t(fcw.active[1].refs), uint32_t(fcw.holder.refs), uint32_t(fcw.node.refs),
                              uint32_t(fcw.iters[0].refs), uint32_t(fcw.iters[1].refs), uint32_t(fcw.iters[2].refs)});
    drawfx::Note("fpc joint refs", {uint32_t(fcw.joints[0].refs), uint32_t(fcw.joints[1].refs),
                                    uint32_t(fcw.joints[2].refs), uint32_t(fcw.joints[3].refs)});
    fpfx::NoteWorld();
}

} // namespace fpcfx

// ==== nTSSG::cCameraCameraManController (lane 261125b; src/sg/cCameraCameraManController.h) ====
// The camera man (a cheat's camera) built in fpfx's static buffer (0x35c of its 0x360 bytes) by either side's
// constructor 0x35c7e0, over fpfx's world (the first-person controller's bodies it inherits reach the same fakes), plus
// the fakes its own bodies reach, each standing for the game's producer or consumer:
//   - the lot view 920 at GetCachedSingletonB's cell 0x10cc28c (cTSLotViewController; set at lot load, empty per seed,
//     the getter's acquire then finding nothing): GetLevel 26 a level 0-3 or a negative, GetView 28 a view or a negative
//     (the bookmarks keep both), SetLevel 27 / SetView 29 logged;
//   - the game 921 at TSGlobals's cell 0x10cc288 (cTSGlobals): GetNeighborhood 6 the hood 922,
//     GetNeighborhoodTerrain 11 the terrain 923 (both always there in the neighbourhood view the bodies check);
//   - the hood 922 (cITSNeighborhood): the cell size 50 and the vertex counts 52 / 53 drawn as hoodfx draws them;
//   - the terrain 923 (cITSNHoodTerrain): GetInterpolatedHeight 11 a hash of (x, y) with the seed (now and then NaN or
//     past the ceiling), GetWaterLevel 16 drawn;
//   - the mode object 924 at GetGameStateController's cell 0x10cc2a8: GetMode 5 the lot, the neighbourhood or another mode;
//   - the world DB 925 at CachedWorldDB's cell 0x10cc45c (nTSWorld::cIWorldDB; always set while a lot is loaded, which
//     AdjustPoint uses unchecked): the bounds 75-78 drawn, GetMinLevel 88, and per tile livefx's IsInterior 73,
//     HasAnyFloor 51, GetElevation 62;
//   - the scene graph system 926 at CachedServiceGetter's cell 0x10cc458 (also what the framework answers for its
//     service 0x9a353ce8, counted): 33 the scene holder 929, 46 the system object 927;
//   - the system object 927: slot 3 the visitor 928 (PickUnderEye's), slot 11 the visitor 935 (the ground's); only
//     passed on to the ray casts;
//   - the scene holder 929 at cell 0x10cc460 (or the cell empty: SceneHolder asks the framework and fills it): GetScene
//     17 the scene 930 or none;
//   - the scene 930 (cISceneNode): SceneRayCast 92 as livefx's (the ray logged, t from a fixed sequence);
//   - the UI service manager 931 (cTSUIServiceManager, the framework's service 0x0bd09b0b, counted; absent per seed):
//     GetService6 8 the accelerator service 932 or none;
//   - the accelerator service 932: Find 3 (the table id, the out) writes the table 933 counted and answers true, or
//     answers false; Push 4 and Remove 5 logged;
//   - camfx's managers 470-471 (what generic slot 2 is given) as livefx::kManager: ActivateController 20 logs the name,
//     GetPreviousController 40 answers the active controller (below) or none;
//   - the active controller (a test object with the generic interface's layout, the camera the camera man takes over
//     from): GetName 12 a drawn name, GetPosition 14 / GetOrientation 15 drawn (each call logged), Slot18 18 its field of
//     view (one of the list's, between them, or NaN); its virtual base 934's QueryInterface gives s1m's other controller
//     for the Sims 1 iid (as a Sims 1 camera), or nothing (another kind) per seed;
//   - Reset's default centre at 0x10d9c00 (a static Vec3, zero in the game): planted per seed so the copy shows.
#include "sg/cCameraCameraManController.h"

#define CAMMAN_TABLES(X)                                                                                                   \
    X(CamManVt,                                                                                                            \
      "??_7cCameraCameraManController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcITSCameraSmoothFirstPersonController@@U?$"    \
      "CopyTraits@$1?ts2_rva_10fb424@@3PAVcIConnectionManager@nGZEvent@@A$MP6APAV?$map@IUcEventAttribute@nGZEvent@@U?$"    \
      "less@I@std@@V?$allocator@U?$pair@$$CBIUcEventAttribute@nGZEvent@@@std@@@4@@std@@IPBUcEventAttribute@3@@Z1?"          \
      "SmoothFirstPersonRegistryFor@behavior_copies@nTS@@YAPAV45@I0@Z@behavior_copies@nTS@@@nGZEvent@@@",                  \
      0xdbae58)                                                                                                            \
    X(CamManVtGenericBase, "??_7cCameraCameraManController@nTSSG@@6BcTSCameraGenericController@@@", 0xdbaee4)               \
    X(CamManVtTarget, "??_7cCameraCameraManController@nTSSG@@6BcIGZMessageTarget@@@", 0xdbaef4)                             \
    X(CamManVtBehavior, "??_7cCameraCameraManController@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdbaf08)                 \
    X(CamManVtGeneric, "??_7cCameraCameraManController@nTSSG@@6BcITSCameraGenericController@@@", 0xdbaf48)                  \
    X(CamManVtMessage,                                                                                                     \
      "??_7cCameraCameraManController@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                           \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbaf98)                                                                                                            \
    X(CamManVtTemplate,                                                                                                    \
      "??_7cCameraCameraManController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                           \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbafac)                                                                                                            \
    X(CamManVbt, "??_8cCameraCameraManController@nTSSG@@7B@", 0xdbafb0)                                                     \
    X(CamManVbtGeneric, "??_8cCameraCameraManController@nTSSG@@7BcITSCameraGenericController@@@", 0xdbafc4)                 \
    X(CamManVbtTemplate, "??_8cCameraCameraManController@nTSSG@@7BcGenericControllerV@@@", 0xdbafcc)
VTFACES_TABLES(CAMMAN_TABLES);

namespace cmfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Cam = nTSSG::cCameraCameraManController;
using fpfx::FloatAt;
using fpfx::gFp;
using fpfx::Word;
using s1fx::UnknownSlots;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(CAMMAN_TABLES, w, fpfx::VtWord(w)); }

constexpr uint32_t kTablesTag = 0x6d000000;
constexpr uint32_t kUiServiceId = 0x0bd09b0b, kUiIid = 0xebd09b07; // cTSUIServiceManager's
constexpr uint32_t kSceneServiceId = 0x9a353ce8, kSceneIid = 0xfa353cdb;

enum FaceIndex : uint8_t { kOwn, kTarget, kBehavior, kGeneric, kMessage, kTemplate, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0,
                                          cTSCameraSmoothFirstPersonController::kMessageTargetOffset,
                                          Cam::kBehaviorOffset,
                                          Cam::kGenericOffset,
                                          Cam::kMessage2Offset,
                                          Cam::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {34, 4, 15, 19, 4, 1};
// The table words: the first-person controller's, the last six moved past the members.
constexpr unsigned kTableOffsets[] = {0x00, 0x08, 0x0c, 0x60, 0x338, 0x340, 0x344, 0x34c, 0x350, 0x354};

// ---- the object ----
inline void *Face(unsigned face) { return gFp + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x358) & 0x7fffffffu; }

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gFp, 0xa5, sizeof gFp);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0x35c7e0)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraCameraManControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gFp, nullptr, 1) == gFp));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

inline void *gTables[kFaces][40];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the world ----
inline constexpr auto kTerrainSlots = UnknownSlots<17>({{11, {2, Ret::Float, true, "GetInterpolatedHeight", "ff"}},
                                                       {16, {0, Ret::Float, true, "GetWaterLevel", ""}}});
inline constexpr drawfx::Iface kTerrain{"cITSNHoodTerrain", 17, kTerrainSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kSystemSlots = UnknownSlots<47>({{33, {0, Ret::Int, true, "GetSceneHolder", ""}},
                                                      {46, {0, Ret::Int, true, "Slot46", ""}}});
inline constexpr drawfx::Iface kSystem{"cISGSystem", 47, kSystemSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kObjectSlots = UnknownSlots<13>({{3, {0, Ret::Int, true, "GetPickVisitor", ""}},
                                                      {11, {0, Ret::Int, true, "GetGroundVisitor", ""}}});
inline constexpr drawfx::Iface kObject{"cISGSystemObject", 13, kObjectSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kUiSlots = UnknownSlots<9>({{8, {0, Ret::Int, true, "GetService6", ""}}});
inline constexpr drawfx::Iface kUi{"cITSUIServiceManager", 9, kUiSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kAccelSlots = UnknownSlots<6>({{3, {2, Ret::Int, true, "Find", "ua"}},
                                                     {4, {2, Ret::Int, true, "Push", "au"}},
                                                     {5, {1, Ret::Int, true, "Remove", "a"}}});
inline constexpr drawfx::Iface kAccel{"cIGZAcceleratorService", 6, kAccelSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake lotView, game, hood, terrain, mode, world; // 920-925
    Fake system, object, visitor, holder, scene;    // 926-930 (visitor 928)
    Fake ui, accel, table;                          // 931-933
    Fake visitor2;                                  // 935
    livefx::Active active;                          // its virtual base 934
    void *activeVt[19];
    const char *name;
    float position[3], orientation[4];
    unsigned fovKind;
    float minX, minY, maxX, maxY; // the world's bounds
    float cellSize;               // the hood's terrain
    uint32_t countX, countY;
    float water;                  // the terrain's water level
    float centre[3];              // planted at 0x10d9c00
    uint32_t seed;
    bool hasActive, sims1, uiPresent, tableFound;
};
inline World cw;

inline const char *__fastcall ActiveName(void *, void *) { return cw.name; }
inline nGZCompGeom::Vec3 *__fastcall ActivePosition(void *, void *, nGZCompGeom::Vec3 *out)
{
    drawfx::Note("active position", 1);
    *out = nGZCompGeom::Vec3{cw.position[0], cw.position[1], cw.position[2]};
    return out;
}
inline float *__fastcall ActiveOrientation(void *, void *, float *out)
{
    drawfx::Note("active orientation", 1);
    std::memcpy(out, cw.orientation, sizeof cw.orientation);
    return out;
}
// The active camera's field of view: one of the list's, between two, past them, 0.5, or NaN.
inline float __fastcall ActiveFov(void *, void *)
{
    drawfx::Note("active fov", cw.fovKind);
    const uint32_t n = fpfx::FovCount();
    const float *const list = reinterpret_cast<const float *>(uintptr_t(Word(0x26c)));
    switch (cw.fovKind) {
    case 0: return n ? list[cw.seed % n] : 0.75f;
    case 1: return n ? list[cw.seed % n] + 0.125f : 1.0f;
    case 2: return n ? list[n - 1] + 1.0f : 0.5f;
    case 3: return n ? list[0] - 0.25f : 100.0f;
    case 4: return 0.5f;
    default: return std::bit_cast<float>(0x7fc00000u);
    }
}

// The Sims 1 interface for a Sims 1 camera (s1m's other controller, counted), nothing for another kind.
inline uint32_t ActiveQuery(Fake &, const uint32_t *a)
{
    drawfx::Note("active query", {a[0], uint32_t(cw.sims1)});
    if (a[0] != cITSCameraSmoothSims1Controller::kIid || !cw.sims1) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = s1m::Other();
    ++s1m::s1mw.other.behavior.refs;
    return 1;
}

// The terrain's height at (x, y): a hash of the floats' bits with the seed.
inline uint32_t TerrainHeight(Fake &, const uint32_t *a)
{
    uint32_t h = a[0] * 73856093u ^ a[1] * 19349663u ^ cw.seed * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    if (h % 16 == 0) return 0x7fc00000u;                                         // a NaN now and then
    if (h % 16 == 1) return std::bit_cast<uint32_t>(20000.0f + float(h >> 24)); // past the ceiling
    // A zero of the other sign than a zero water level (which of the two the original keeps), now and then.
    if (h % 16 < 6 && cw.water == 0.0f) return std::bit_cast<uint32_t>(cw.water) ^ 0x80000000u;
    return std::bit_cast<uint32_t>(-250.0f + float((h >> 8) % 1000) * 0.25f);
}

inline uint32_t AccelFind(Fake &, const uint32_t *a)
{
    if (!cw.tableFound) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&cw.table);
    ++cw.table.refs;
    return 1;
}

// The framework's GetSystemService: the UI service manager and the scene graph system, counted; other ids as fpfx's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] == kUiServiceId && a[1] == kUiIid) {
        drawfx::Note("ui asked", uint32_t(cw.uiPresent));
        if (!cw.uiPresent) return 0;
        ++cw.ui.refs;
        *out = &cw.ui;
        return 1;
    }
    if (a[0] == kSceneServiceId && a[1] == kSceneIid) {
        drawfx::Note("scene system asked", 1);
        ++cw.system.refs;
        *out = &cw.system;
        return 1;
    }
    return fpfx::FrameworkGetService(self, a);
}

// For a whole test: fpfx's scope and the planted default centre's save.
struct Scope {
    fpfx::Scope base;
    uint8_t savedCentre[12];
    Scope() { std::memcpy(savedCentre, GameAddress<void>(Cam::kDefaultCentre), sizeof savedCentre); }
    ~Scope() { std::memcpy(GameAddress<void>(Cam::kDefaultCentre), savedCentre, sizeof savedCentre); }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

inline constexpr uint32_t kModes[] = {Cam::kModeLot, Cam::kModeNeighborhood, Cam::kModeLot, Cam::kModeNeighborhood,
                                      0x12345678};

inline void DrawLotView(std::mt19937 &rng)
{
    cw.lotView.Returns(26, rng() % 4 ? rng() % 4 : uint32_t(-1 - int32_t(rng() % 2)));
    cw.lotView.Returns(28, rng() % 4 ? rng() % 4 : rng() % 2 ? 0xffffffffu : 0x80000000u);
}

// The player's moves between calls: the mode, the lot view's level and view, the scene, the active camera and its
// kind, the UI and its accelerator table.
inline void Shuffle(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: cw.mode.Returns(5, kModes[rng() % 5]); break;
    case 1: DrawLotView(rng); break;
    case 2: cw.holder.Returns(17, rng() % 5 ? &cw.scene : nullptr); break;
    case 3:
        cw.hasActive = rng() % 4 != 0;
        for (Fake &m : camfx::w.managers) m.Returns(40, cw.hasActive ? static_cast<const void *>(&cw.active) : nullptr);
        break;
    case 4: cw.sims1 = rng() % 4 != 0; break;
    case 5: cw.tableFound = rng() % 3 != 0; break;
    case 6: cw.uiPresent = rng() % 4 != 0; break;
    case 7: cw.ui.Returns(8, rng() % 5 ? &cw.accel : nullptr); break;
    default: break;
    }
}

// Each side's world: fpfx's (s1fx's under it), then the fakes above and the camera man's parameters.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    fpfx::Build(seed, cells);
    std::mt19937 rng(seed * 113u + 29u);
    camfx::w.framework.On(5, &FrameworkGetService);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    cw.seed = seed;
    livefx::lw.seed = seed; // (livefx's tile and ray handlers)
    livefx::lw.rays = 0;
    cw.lotView.Reset<livefx::kLotView>(920);
    DrawLotView(rng);
    cells.Set(0x10cc28c, rng() % 5 ? &cw.lotView : nullptr);
    cw.game.Reset<livefx::kGame>(921);
    cw.hood.Reset<hoodfx::kHoodIface>(922);
    cw.terrain.Reset<kTerrain>(923);
    cw.game.Returns(6, &cw.hood);
    cw.game.Returns(11, &cw.terrain);
    cells.Set(0x10cc288, &cw.game);
    static constexpr float kCellSizes[] = {1.0f, 2.0f, 0.5f, 10.0f, 4.0f};
    cw.cellSize = rng() % 8 ? kCellSizes[rng() % 5] : 0.0f;
    cw.hood.ReturnsFloat(50, cw.cellSize);
    cw.countX = hoodfx::VertexCount(rng);
    cw.countY = hoodfx::VertexCount(rng);
    cw.hood.Returns(52, cw.countX);
    cw.hood.Returns(53, cw.countY);
    cw.terrain.On(11, &TerrainHeight);
    static constexpr float kWater[] = {-1000.0f, 0.0f, 5.0f, -250.0f, -0.0f};
    cw.water = rng() % 16 ? kWater[rng() % 5] : std::bit_cast<float>(0x7fc00000u);
    cw.terrain.ReturnsFloat(16, cw.water);
    cw.mode.Reset<livefx::kMode>(924);
    cw.mode.Returns(5, kModes[rng() % 5]);
    cells.Set(0x10cc2a8, &cw.mode);
    cw.world.Reset<livefx::kWorld>(925);
    cw.minX = float(rng() % 3) * 0.5f;
    cw.minY = float(rng() % 3) * 0.5f;
    cw.maxX = cw.minX + float(rng() % 8) * 4.0f + 2.0f;
    cw.maxY = cw.minY + float(rng() % 8) * 4.0f + 2.0f;
    cw.world.ReturnsFloat(75, cw.minX);
    cw.world.ReturnsFloat(76, cw.minY);
    cw.world.ReturnsFloat(77, cw.maxX);
    cw.world.ReturnsFloat(78, cw.maxY);
    cw.world.Returns(88, uint32_t(int32_t(rng() % 3) - 1));
    cw.world.On(73, &livefx::IsInterior);
    cw.world.On(51, &livefx::HasAnyFloor);
    cw.world.On(62, &livefx::Elevation);
    cells.Set(0x10cc45c, &cw.world);
    cw.system.Reset<kSystem>(926);
    cw.object.Reset<kObject>(927);
    cw.visitor.Reset<sgfx::kUnknown>(928);
    cw.visitor2.Reset<sgfx::kUnknown>(935);
    cw.holder.Reset<livefx::kHolder>(929);
    cw.scene.Reset<livefx::kScene>(930);
    cw.system.Returns(33, &cw.holder);
    cw.system.Returns(46, &cw.object);
    cw.object.Returns(3, &cw.visitor);
    cw.object.Returns(11, &cw.visitor2);
    cells.Set(0x10cc458, &cw.system);
    cw.holder.Returns(17, rng() % 6 ? &cw.scene : nullptr);
    cells.Set(0x10cc460, rng() % 3 ? &cw.holder : nullptr);
    cw.scene.On(92, &livefx::RayCast);
    cw.ui.Reset<kUi>(931);
    cw.accel.Reset<kAccel>(932);
    cw.table.Reset<sgfx::kUnknown>(933);
    cw.ui.Returns(8, rng() % 5 ? &cw.accel : nullptr);
    cw.accel.On(3, &AccelFind);
    cw.uiPresent = rng() % 5 != 0;
    cw.tableFound = rng() % 4 != 0;
    // the active controller
    livefx::Active &a = cw.active;
    a.unk.Reset<sgfx::kUnknown>(934);
    a.unk.On(0, &ActiveQuery);
    a.vbtable[0] = -4;
    a.vbtable[1] = int32_t(P(&a.unk) - P(&a.vbptr));
    a.vbptr = a.vbtable;
    std::fill(std::begin(cw.activeVt), std::end(cw.activeVt), nullptr);
    cw.activeVt[12] = reinterpret_cast<void *>(&ActiveName);
    cw.activeVt[14] = reinterpret_cast<void *>(&ActivePosition);
    cw.activeVt[15] = reinterpret_cast<void *>(&ActiveOrientation);
    cw.activeVt[18] = reinterpret_cast<void *>(&ActiveFov);
    a.vt = cw.activeVt;
    static const char *const kNames[] = {"Build", "Live", "CameraMan", "",
                                         "a controller name longer than the inline buffer holds"};
    cw.name = kNames[rng() % 5];
    for (float &f : cw.position) f = camfx::Quarter(rng) * 8.0f;
    std::memcpy(cw.orientation, fpcfx::kUnitQuaternions[rng() % std::size(fpcfx::kUnitQuaternions)],
                sizeof cw.orientation);
    cw.fovKind = rng() % 16 ? rng() % 5 : 5;
    cw.sims1 = rng() % 5 != 0;
    cw.hasActive = rng() % 5 != 0;
    for (unsigned i = 0; i < 2; ++i) {
        camfx::w.managers[i].Reset<livefx::kManager>(470 + i);
        camfx::w.managers[i].Returns(40, cw.hasActive ? static_cast<const void *>(&cw.active) : nullptr);
    }
    // Reset's default centre
    for (float &f : cw.centre) f = rng() % 3 ? camfx::Quarter(rng) * 4.0f : 0.0f;
    std::memcpy(GameAddress<void>(Cam::kDefaultCentre), cw.centre, sizeof cw.centre);
    // The camera man's parameters (CopyParams'), in the first-person block's map.
    cTSCameraFirstPersonParams &p = *fpfx::fpw.params;
    static constexpr float kMin[] = {0.0f, 1.0f, 2.5f, -1.0f, 100.0f};
    static constexpr float kMax[] = {100.0f, 1.0f, 0.5f, 300.0f};
    static const float kTick[] = {0.0f, 1.0f, 16.9f, 50.0f, 4e9f, -1.5f, 1e20f, std::bit_cast<float>(0x7fc00000u)};
    static constexpr float kWidth[] = {0.0f, 0.5f, 1.5f, 20.0f};
    if (rng() % 3) p.mParams[StringKeyParser::Crc32("mincameraheight", 1)] = std::bit_cast<uint32_t>(kMin[rng() % 5]);
    if (rng() % 3) p.mParams[StringKeyParser::Crc32("maxcameraheight", 1)] = std::bit_cast<uint32_t>(kMax[rng() % 4]);
    if (rng() % 3) p.mParams[StringKeyParser::Crc32("ticklimit", 1)] = std::bit_cast<uint32_t>(kTick[rng() % 8]);
    if (rng() % 3) p.mParams[StringKeyParser::Crc32("constraintwidth", 1)] = std::bit_cast<uint32_t>(kWidth[rng() % 4]);
}

// The object's state (words that are ours map to the image's tables; pointers by owner), then the first-person
// controller's members as fpfx::NoteObject notes them (at the same offsets).
inline void NoteObject()
{
    for (unsigned off : kTableOffsets) drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, counts", {Word(0x334), Word(0x33c), Word(0x348), Word(0x358), Word(0x04)});
    drawfx::Note("accelerator", drawfx::Norm(Word(0x2c8)));
    drawfx::Note("heights, centre", {Word(0x2cc), Word(0x2d0), Word(0x2d4), Word(0x2d8), Word(0x2dc)});
    drawfx::Note("tracking", uint32_t(gFp[0x2e0]));
    drawfx::Note("speed, limits", {Word(0x2e4), Word(0x2e8), Word(0x2ec), Word(0x2f0)});
    drawfx::Note("corners", {Word(0x2f4), Word(0x2f8), Word(0x2fc), Word(0x300), Word(0x304), Word(0x308), Word(0x30c),
                             Word(0x310)});
    const uint32_t ncap = Word(0x32c);
    drawfx::Note("cm name", {Word(0x314), Word(0x328), ncap, Word(0x330)});
    sgfx::NoteText("cm name text", ncap > 15 ? *reinterpret_cast<const char **>(gFp + 0x318)
                                             : reinterpret_cast<const char *>(gFp + 0x318));
    drawfx::Note("generic word", Word(0x10));
    const uint32_t cap = Word(0x28);
    drawfx::Note("name", {Word(0x24), cap, Word(0x2c)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gFp + 0x14) : reinterpret_cast<const char *>(gFp + 0x14));
    drawfx::Note("manager", drawfx::Norm(Word(0x30)));
    drawfx::Note("pose", {Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44), Word(0x48), Word(0x4c)});
    drawfx::Note("params", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gFp + 0x50)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x58) != 0), Word(0x5c)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gFp + 0x58)) drawfx::Note("message id", id);
    fpfx::NoteVector(0x26c);
    std::vector<uint32_t> words;
    for (unsigned off = 0x64; off < 0x2c8; off += 4) {
        if (off >= 0x26c && off < 0x278) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x2c8) {
            words.resize(8);
            drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
            words.clear();
        }
    }
}

inline void NoteWorld()
{
    drawfx::Note("cm refs", {uint32_t(cw.lotView.refs), uint32_t(cw.game.refs), uint32_t(cw.hood.refs),
                             uint32_t(cw.terrain.refs), uint32_t(cw.mode.refs), uint32_t(cw.world.refs),
                             uint32_t(cw.system.refs), uint32_t(cw.object.refs), uint32_t(cw.holder.refs),
                             uint32_t(cw.scene.refs)});
    drawfx::Note("cm refs 2", {uint32_t(cw.ui.refs), uint32_t(cw.accel.refs), uint32_t(cw.table.refs),
                               uint32_t(cw.active.unk.refs), uint32_t(cw.visitor.refs), uint32_t(cw.visitor2.refs),
                               uint32_t(s1m::s1mw.other.behavior.refs)});
    fpfx::NoteWorld();
}

} // namespace cmfx

// ==== nTSSG::cCameraCreateASimController (lane 261125b; src/sg/cCameraCreateASimController.h) ====
// Create-a-Sim's camera built in fpfx's static buffer (0x394 of its 0x3a0 bytes) by either side's constructor 0x35e670,
// over cmfx's world (its managers and active controller; fpfx's and s1fx's under it), plus the fakes its own bodies
// reach, each standing for the game's producer or consumer:
//   - the window service 940 (the framework's service 0xa417445e, iid 0x5a4, counted; absent per seed; what OnQuery's
//     position query asks for the window's shape): slot 3 the main window 941 or none;
//   - the main window 941 (the game's cIGZWin): slots 49 / 50 its width and height (exactly 16:9, wider, narrower, a
//     zero height, none, a negative width);
//   - camfx's managers 470-471 (what generic slot 2 is given; the game's camera manager): GetPreviousController 40 answers
//     the camera active before this one (EnableMessages' "from" camera): none, cmfx's active controller (another kind:
//     its virtual base's QueryInterface answers nothing for this class's iid), this object itself, or a second
//     Create-a-Sim camera;
//   - the second Create-a-Sim camera gOther (built by the same side's constructor, given a reference of the test's so
//     the releases never free it, its blend state planted): the camera the game's camera manager switches away from
//     when Create-a-Sim changes camera;
//   - the query events OnQuery reads (fpw.query: a word, then the Sim's position or orientation; the wheel's position at
//     +8), as Create-a-Sim's UI sends them;
//   - the camera ini's Create-a-Sim parameters in fpfx's parameter block (CopyParams').
#include "sg/cCameraCreateASimController.h"

#define CREATEASIM_TABLES(X)                                                                                               \
    X(CasVt,                                                                                                               \
      "??_7cCameraCreateASimController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcITSCameraSmoothFirstPersonController@@U?$"   \
      "CopyTraits@$1?ts2_rva_10fb424@@3PAVcIConnectionManager@nGZEvent@@A$MP6APAV?$map@IUcEventAttribute@nGZEvent@@U?$"    \
      "less@I@std@@V?$allocator@U?$pair@$$CBIUcEventAttribute@nGZEvent@@@std@@@4@@std@@IPBUcEventAttribute@3@@Z1?"          \
      "SmoothFirstPersonRegistryFor@behavior_copies@nTS@@YAPAV45@I0@Z@behavior_copies@nTS@@@nGZEvent@@@",                  \
      0xdbaff4)                                                                                                            \
    X(CasVtGenericBase, "??_7cCameraCreateASimController@nTSSG@@6BcTSCameraGenericController@@@", 0xdbb080)                \
    X(CasVtTarget, "??_7cCameraCreateASimController@nTSSG@@6BcIGZMessageTarget@@@", 0xdbb090)                              \
    X(CasVtBehavior, "??_7cCameraCreateASimController@nTSSG@@6BcIAbstractBehavior@nGZEvent@@@", 0xdbb0a4)                  \
    X(CasVtGeneric, "??_7cCameraCreateASimController@nTSSG@@6BcITSCameraGenericController@@@", 0xdbb0e4)                   \
    X(CasVtMessage,                                                                                                        \
      "??_7cCameraCreateASimController@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                          \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbb134)                                                                                                            \
    X(CasVtTemplate,                                                                                                       \
      "??_7cCameraCreateASimController@nTSSG@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                          \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xdbb148)                                                                                                            \
    X(CasVbt, "??_8cCameraCreateASimController@nTSSG@@7B@", 0xdbb14c)                                                      \
    X(CasVbtGeneric, "??_8cCameraCreateASimController@nTSSG@@7BcITSCameraGenericController@@@", 0xdbb160)                  \
    X(CasVbtTemplate, "??_8cCameraCreateASimController@nTSSG@@7BcGenericControllerV@@@", 0xdbb168)
VTFACES_TABLES(CREATEASIM_TABLES);

namespace casfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Cas = nTSSG::cCameraCreateASimController;
using fpfx::FloatAt;
using fpfx::gFp;
using fpfx::Word;
using s1fx::UnknownSlots;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(CREATEASIM_TABLES, w, fpfx::VtWord(w)); }

constexpr uint32_t kTablesTag = 0x6b000000, kOtherTag = 0x6a000000;

enum FaceIndex : uint8_t { kOwn, kTarget, kBehavior, kGeneric, kMessage, kTemplate, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0,
                                          cTSCameraSmoothFirstPersonController::kMessageTargetOffset,
                                          Cas::kBehaviorOffset,
                                          Cas::kGenericOffset,
                                          Cas::kMessage2Offset,
                                          Cas::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {34, 4, 15, 19, 4, 1};
// The table words: the first-person controller's, the last six moved past the members.
constexpr unsigned kTableOffsets[] = {0x00, 0x08, 0x0c, 0x60, 0x370, 0x378, 0x37c, 0x384, 0x388, 0x38c};

// ---- the objects ----
alignas(16) inline uint8_t gOther[0x3a0]; // the second Create-a-Sim camera
inline bool gOtherBuilt;

inline void *Face(unsigned face) { return gFp + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x390) & 0x7fffffffu; }

inline camfx::Ctor Constructor(difftest::Context &ctx, bool original)
{
    return original ? ctx.Original<camfx::Ctor>(0x35e670)
                    : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraCreateASimControllerConstructor()));
}

inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gFp, 0xa5, sizeof gFp);
    drawfx::Note("constructed", uint32_t(Constructor(ctx, original)(gFp, nullptr, 1) == gFp));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

// The second camera, by the given constructor, held by a reference of the test's (the behaviour face's AddRef).
inline void ConstructOther(difftest::Context &ctx, bool original)
{
    std::memset(gOther, 0xa5, sizeof gOther);
    Constructor(ctx, original)(gOther, nullptr, 1);
    vtfaces::CallSlot(gOther + Cas::kBehaviorOffset, 1, 0, nullptr);
    gOtherBuilt = true;
}
inline void DestroyOther()
{
    if (!gOtherBuilt) return;
    vtfaces::CallSlot(gOther + Cas::kTemplateOffset, 0, 1, std::array<uint32_t, 1>{0}.data());
    gOtherBuilt = false;
}

inline void *gTables[kFaces][40];

// Each face's table copied (the word before it too), the faces pointed at the copies.
inline void InstallTables()
{
    for (unsigned f = 0; f < kFaces; ++f) {
        void **const vt = *reinterpret_cast<void ***>(Face(f));
        gTables[f][0] = vt[-1];
        for (unsigned s = 0; s < kFaceSlots[f]; ++s) gTables[f][1 + s] = vt[s];
    }
    for (unsigned f = 0; f < kFaces; ++f) *reinterpret_cast<void ***>(Face(f)) = &gTables[f][1];
}

// ---- the world ----
inline constexpr auto kServiceSlots = UnknownSlots<4>({{3, {0, Ret::Int, true, "GetMainWindow", ""}}});
inline constexpr drawfx::Iface kService{"cIGZWinService", 4, kServiceSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kWindowSlots =
    UnknownSlots<51>({{49, {0, Ret::Int, true, "GetWidth", ""}}, {50, {0, Ret::Int, true, "GetHeight", ""}}});
inline constexpr drawfx::Iface kWindow{"cIGZWin", 51, kWindowSlots.data(), false, drawfx::kTestTable};

enum ActiveKind : uint8_t { kNoActive, kForeign, kSelf, kSecond };

struct World {
    Fake service, window; // 940-941
    bool servicePresent;
    ActiveKind active;
};
inline World aw;

// The framework's GetSystemService: the window service, counted; other ids as cmfx's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (a[0] != Cas::kWindowServiceId || a[1] != Cas::kWindowServiceIid) return cmfx::FrameworkGetService(self, a);
    drawfx::Note("window service asked", uint32_t(aw.servicePresent));
    if (!aw.servicePresent) return 0;
    ++aw.service.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &aw.service;
    return 1;
}

// The window's shape: exactly 16:9 (not wider) at two sizes, wider by one pixel and by much, narrower, a zero height (an
// infinite ratio), nothing (NaN), a negative width.
inline void DrawWindow(std::mt19937 &rng)
{
    static constexpr int32_t kShapes[][2] = {{1920, 1080}, {1280, 720}, {1921, 1080}, {2560, 1080}, {3440, 1440},
                                             {800, 600},   {1024, 0},   {0, 0},       {-1920, 1080}};
    const auto &s = kShapes[rng() % std::size(kShapes)];
    aw.window.Returns(49, uint32_t(s[0]));
    aw.window.Returns(50, uint32_t(s[1]));
}

// The camera active before this one, as the managers answer it.
inline void SetActive(ActiveKind kind)
{
    aw.active = kind == kSecond && !gOtherBuilt ? kNoActive : kind;
    const void *const active = aw.active == kForeign  ? static_cast<const void *>(&cmfx::cw.active)
                               : aw.active == kSelf   ? static_cast<const void *>(Face(kGeneric))
                               : aw.active == kSecond ? static_cast<const void *>(gOther + Cas::kGenericOffset)
                                                      : nullptr;
    for (Fake &m : camfx::w.managers) m.Returns(40, active);
}

// A blend state planted in a Create-a-Sim camera: the blend's progress (done, nearly, at its start, between, past its
// end, NaN), its distance (unmeasured, zero, under and at the floor, a negative zero), the speeds (0 among them), the
// poses, the arrival flags, the zoom's rate, limits (equal, inverted) and smoothed values.
inline void PlantBlend(uint8_t *object, std::mt19937 &rng)
{
    const auto f = [object](unsigned off) -> float & { return *reinterpret_cast<float *>(object + off); };
    static constexpr float kBlends[] = {1.0f, 0.99f, 0.0f, 0.5f, 0.999f, 1.5f};
    static constexpr float kDistances[] = {-1.0f, 0.0f, 0.0005f, 0.001f, 5.0f, -0.0f};
    static constexpr float kSpeeds[] = {0.0f, 0.1f, 0.05f, 1.0f, -0.1f};
    const float nan = std::bit_cast<float>(0x7fc00000u);
    if (rng() % 2) f(0x2ec) = rng() % 12 ? kBlends[rng() % 6] : nan;
    if (rng() % 2) f(0x2f0) = kDistances[rng() % 6];
    if (rng() % 3 == 0) f(0x2f4) = kSpeeds[rng() % 5];
    if (rng() % 3 == 0) f(0x2e4) = kSpeeds[rng() % 5];
    if (rng() % 3 == 0) f(0x2e8) = kSpeeds[rng() % 5];
    if (rng() % 3 == 0) object[0x2c8] = uint8_t(rng() % 2), object[0x2c9] = uint8_t(rng() % 2);
    if (rng() % 2)
        for (unsigned off = 0x2f8; off < 0x310; off += 4) f(off) = camfx::Quarter(rng) * 6.0f;
    if (rng() % 2)
        for (unsigned end : {0x310u, 0x320u}) {
            const float *q = fpcfx::kUnitQuaternions[rng() % std::size(fpcfx::kUnitQuaternions)];
            const bool zero = rng() % 16 == 0;
            for (unsigned i = 0; i < 4; ++i) f(end + 4 * i) = zero ? 0.0f : q[i];
        }
    if (rng() % 2)
        for (unsigned off = 0x330; off < 0x350; off += 4) f(off) = camfx::Quarter(rng) * 2.0f;
    if (rng() % 3 == 0) {
        static constexpr float kRates[] = {0.0f, 0.05f, -0.05f, 1.0f};
        f(0x2d4) = rng() % 10 ? kRates[rng() % 4] : nan;
    }
    if (rng() % 3 == 0) {
        // (-0: ZoomTo's maxss keeps a +0 value against a -0 minimum, the boundary its operand order decides; with it a
        // +0 zoom target and a keyboard speed of 0, so each keyboard step asks for exactly +0)
        static constexpr float kLimits[][2] = {{0.0f, 0.0f}, {1.0f, 10.0f}, {10.0f, 1.0f}, {2.5f, 2.5f}, {-0.0f, 10.0f}};
        const unsigned pick = rng() % 5;
        f(0x2cc) = kLimits[pick][0], f(0x2d0) = kLimits[pick][1];
        if (pick == 4) f(0x364) = 0.0f, f(0x2d8) = 0.0f;
    }
    if (rng() % 3 == 0) f(0x360) = camfx::Quarter(rng) * 8.0f;
    if (rng() % 3 == 0) f(0x364) = camfx::Quarter(rng) * 8.0f;
}

// The player's moves between calls: the camera active before this one, the window service and its window's shape.
inline void Shuffle(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: SetActive(ActiveKind(rng() % 4)); break;
    case 1: aw.servicePresent = rng() % 4 != 0; break;
    case 2: aw.service.Returns(3, rng() % 5 ? &aw.window : nullptr); break;
    case 3: DrawWindow(rng); break;
    default: break;
    }
}

// The viewer's SetTranslation (705, slot 64; its caller the first-person Update, with the point Create-a-Sim's
// GetPosition 0x35fd10 gives): a NaN coordinate is logged as one NaN, whatever its sign and payload. Narrowing (decision
// 2026-11-21, docs/lane/test/floats.md): which of two NaNs survives is not required where no caller can tell, and the
// viewer only stores the point. Only the pick among NaNs is folded: NaN or not, and every other value, still compare.
// (Ours scales the forward axis as inverse * forward where the original has forward * inverse: MSVC commutes it.)
inline uint32_t FoldTranslationNaNs(Fake &, const uint32_t *)
{
    for (uint32_t &w : drawfx::gLog.back().words)
        if ((w & 0x7f800000u) == 0x7f800000u && (w & 0x007fffffu) != 0) w = 0x7fc00000u;
    return 0;
}

// Each side's world: cmfx's (fpfx's and s1fx's under it), then the fakes above and Create-a-Sim's parameters. The
// second camera is built by the test (it needs the side's constructor); until then the active kinds leave it out.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    cmfx::Build(seed, cells);
    fpfx::fpw.viewer.On(64, &FoldTranslationNaNs);
    std::mt19937 rng(seed * 131u + 37u);
    camfx::w.framework.On(5, &FrameworkGetService);
    drawfx::AddRange(gTables, sizeof gTables, kTablesTag);
    drawfx::AddRange(gOther, sizeof gOther, kOtherTag);
    gOtherBuilt = false;
    aw.service.Reset<kService>(940);
    aw.window.Reset<kWindow>(941);
    aw.service.Returns(3, rng() % 6 ? &aw.window : nullptr);
    aw.servicePresent = rng() % 5 != 0;
    DrawWindow(rng);
    SetActive(ActiveKind(rng() % 3)); // (not the second camera: not built yet)
    // Create-a-Sim's parameters (CopyParams'), in the first-person block's map.
    cTSCameraFirstPersonParams &p = *fpfx::fpw.params;
    static constexpr float kSpeeds[] = {0.0f, 0.1f, 0.05f, 1.0f, -0.1f};
    static constexpr float kZooms[] = {0.0f, 1.0f, 5.0f, 20.0f, -1.0f};
    static constexpr float kKeys[] = {0.05f, 0.0f, 1.0f, -0.5f};
    static constexpr float kDegrees[] = {0.0f, 30.0f, -45.0f, 90.0f, 360.0f, -0.0f};
    static constexpr float kSensitivity[] = {1.0f, 0.0f, 0.5f, -2.0f};
    const auto put = [&](const char *name, float value) {
        if (rng() % 3) p.mParams[StringKeyParser::Crc32(name, 1)] = std::bit_cast<uint32_t>(value);
    };
    put("interpolatespeedto", kSpeeds[rng() % 5]);
    put("interpolatespeedfrom", kSpeeds[rng() % 5]);
    put("minzoom", kZooms[rng() % 5]);
    put("maxzoom", rng() % 12 ? kZooms[rng() % 5] : std::bit_cast<float>(0x7fc00000u));
    put("keyboardzoomspeed", kKeys[rng() % 4]);
    put("zoomheading", kDegrees[rng() % 6]);
    put("zoomelevation", kDegrees[rng() % 6]);
    put("mousewheelsensitivity", kSensitivity[rng() % 4]);
}

// A Create-a-Sim camera's own members (+0x2c8..0x36c) as words, eight a note.
inline void NoteMembers(const uint8_t *object, const char *what)
{
    uint32_t w[8];
    for (unsigned off = 0x2c8; off < 0x36c; off += 32) {
        for (unsigned i = 0; i < 8; ++i)
            w[i] = off + 4 * i < 0x36c ? *reinterpret_cast<const uint32_t *>(object + off + 4 * i) : 0u;
        drawfx::Note(what, {off, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]});
    }
}

// The object's state (words that are ours map to the image's tables; pointers by owner), then the first-person
// controller's members as fpfx::NoteObject notes them (at the same offsets).
inline void NoteObject()
{
    for (unsigned off : kTableOffsets) drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, counts", {Word(0x36c), Word(0x374), Word(0x380), Word(0x390), Word(0x04)});
    NoteMembers(gFp, "cas words");
    drawfx::Note("generic word", Word(0x10));
    const uint32_t cap = Word(0x28);
    drawfx::Note("name", {Word(0x24), cap, Word(0x2c)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gFp + 0x14) : reinterpret_cast<const char *>(gFp + 0x14));
    drawfx::Note("manager", drawfx::Norm(Word(0x30)));
    drawfx::Note("pose", {Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44), Word(0x48), Word(0x4c)});
    drawfx::Note("params", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gFp + 0x50)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x58) != 0), Word(0x5c)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gFp + 0x58)) drawfx::Note("message id", id);
    fpfx::NoteVector(0x26c);
    std::vector<uint32_t> words;
    for (unsigned off = 0x64; off < 0x2c8; off += 4) {
        if (off >= 0x26c && off < 0x278) continue;
        words.push_back(Word(off));
        if (words.size() == 8 || off + 4 >= 0x2c8) {
            words.resize(8);
            drawfx::Note("words", {off, words[0], words[1], words[2], words[3], words[4], words[5], words[6], words[7]});
            words.clear();
        }
    }
}

// The second camera's state (what EnableMessages sets in it, the pose its steps put it on, its counts).
inline void NoteOther()
{
    if (!gOtherBuilt) return;
    const auto word = [](unsigned off) { return *reinterpret_cast<const uint32_t *>(gOther + off); };
    NoteMembers(gOther, "other words");
    drawfx::Note("other pose", {word(0x34), word(0x38), word(0x3c), word(0x40), word(0x44), word(0x48), word(0x4c)});
    drawfx::Note("other counts", {word(0x390), word(0x04)});
}

inline void NoteWorld()
{
    drawfx::Note("cas refs", {uint32_t(aw.service.refs), uint32_t(aw.window.refs), uint32_t(aw.active)});
    NoteOther();
    cmfx::NoteWorld();
}

} // namespace casfx

// ==== cTSCameraMouseController (lane 261127d; src/sg/cTSCameraMouseController.h) ====
// The mouse orbit camera built in a static buffer (0x104 bytes) by either side's constructor 0xcbf920, over camfx's world
// (the generic controller's listeners, managers, framework and bindings) and s1m's nodes and bounds stand-in (FrameNode
// 0xcc0770 walks a node's parents and grows a box through 0xae7d00), plus the fakes its own bodies reach, each standing for
// the game's producer or consumer:
//   - the viewer 710 (cIViewerRefNode: what the controller manager's frame hands Update 0xcc0ce0, the scene's viewer):
//     GetEntryCount 138 answers the drawn count (0, 1, 2 or all ones: the body's signed `>= 1`), SetTranslation 64 /
//     SetRotation 65 log the floats, SetPerspective 132 / SetNearFar 134 their arguments;
//   - the class registry 0xcc0660, stood in on both sides by a test map (its own test: sg_camera_mouse_registry);
//   - the parameter block CopyParams 0xcc09e0 reads (a cTSCameraFirstPersonParams, the camera ini's lists: its near and far
//     lists of independent lengths, empty too; its parameters for the generic CopyParams);
//   - the pointer event the drags carry (a cVectorEvent: its table word, then the pointer's x and y).
#include "gz/cInputDeviceMap.h" // cVectorEvent
#include "sg/cTSCameraMouseController.h"

#include <climits>

#define MOUSECAM_TABLES(X)                                                                                                 \
    X(MouseCamVt, "??_7cTSCameraMouseController@@6B@", 0xeb8414)                                                            \
    X(MouseCamVtBehavior, "??_7cTSCameraMouseController@@6BcIAbstractBehavior@nGZEvent@@@", 0xeb8440)                       \
    X(MouseCamVtGeneric, "??_7cTSCameraMouseController@@6BcITSCameraGenericController@@@", 0xeb8480)                        \
    X(MouseCamVtMessage,                                                                                                   \
      "??_7cTSCameraMouseController@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                   \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb84d0)                                                                                                            \
    X(MouseCamVtTemplate,                                                                                                  \
      "??_7cTSCameraMouseController@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                   \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb84e4)                                                                                                            \
    X(MouseCamVbt, "??_8cTSCameraMouseController@@7B@", 0xeb84e8)                                                           \
    X(MouseCamVbtGeneric, "??_8cTSCameraMouseController@@7BcITSCameraGenericController@@@", 0xeb84fc)                       \
    X(MouseCamVbtTemplate, "??_8cTSCameraMouseController@@7BcGenericControllerV@@@", 0xeb8504)
VTFACES_TABLES(MOUSECAM_TABLES);

namespace mousefx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using Mouse = cTSCameraMouseController;

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(MOUSECAM_TABLES, w, camfx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x76000000, kArgsTag = 0x77000000; // (camfx's are 0x7a-0x7c; fpfx's are not built here)

enum FaceIndex : uint8_t { kOwn, kBehavior, kGeneric, kMessage, kTemplate, kFaces };
constexpr unsigned kFaceOffset[kFaces] = {0, Mouse::kBehaviorOffset, Mouse::kGenericOffset, Mouse::kMessage2Offset,
                                          Mouse::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {10, 15, 19, 4, 1};

// ---- the object ----
alignas(16) inline uint8_t gMouse[0x104];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gMouse + offset); }
inline float &FloatAt(unsigned offset) { return *reinterpret_cast<float *>(gMouse + offset); }
inline void *Face(unsigned face) { return gMouse + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x100) & 0x7fffffffu; }

// The side's constructor, most-derived, over a patterned buffer (what the constructor leaves as the allocation had it
// is compared as the pattern).
inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gMouse, 0xa5, sizeof gMouse);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0xcbf920)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraMouseControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gMouse, nullptr, 1) == gMouse));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

// ---- the world ----
inline constexpr auto kViewerSlots = s1c::NodeSlots<139>({{64, {1, Ret::Int, true, "SetTranslation", "F3"}},
                                                         {65, {1, Ret::Int, true, "SetRotation", "F4"}},
                                                         {132, {2, Ret::Int, true, "SetPerspective", "uf"}},
                                                         {134, {3, Ret::Int, true, "SetNearFar", "uff"}},
                                                         {138, {0, Ret::Int, true, "GetEntryCount", ""}}});
inline constexpr drawfx::Iface kViewer{"cIViewerRefNode", 139, kViewerSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake viewer; // 710
    nGZEvent::cEventAttributeMap map; // the registry's stand
    std::optional<cTSCameraFirstPersonParams> params;
    // What the program hands the bodies (registered: addresses into it are logged by offset).
    struct Args {
        alignas(16) float vec[4][4];
        nGZEvent::cVectorEvent pointer{0, 0}; // a real event: its table is ours here, the game's in the original's frames
        uint32_t data[4];
    } args;
};
inline World mousew;

inline nGZEvent::cEventAttributeMap *__cdecl StandRegistry(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(attribute);
    if (words) drawfx::Note("mouse registry", {id, words[0], words[2], words[3], words[4], words[5]});
    else drawfx::Note("mouse registry", id);
    return &mousew.map;
}

// The drag events OnQuery answers.
inline constexpr uint32_t kDragEvents[] = {Mouse::kStartRotMovement,   Mouse::kContinueRotMovement,
                                           Mouse::kStartTransMovement, Mouse::kContinueTransMovement,
                                           Mouse::kStartZoomMovement,  Mouse::kContinueZoomMovement};

// For a whole test: camfx's and s1m's scopes, the registry's stand-in and the class's missing record (planted with a
// pattern of its own).
struct Scope {
    camfx::Scope base;
    s1m::Scope nodes;
    shape::StandIn registry{0xcc0660, &cTSCameraMouseControllerRegistry::RegistryFor, &StandRegistry};
    uint32_t savedMissing[6];
    Scope()
    {
        std::memcpy(savedMissing, GameAddress<void>(0x1087bc0), sizeof savedMissing);
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(0x1087bc0)[i] = 0x5ec0de30 + i;
    }
    ~Scope()
    {
        std::memcpy(GameAddress<void>(0x1087bc0), savedMissing, sizeof savedMissing);
        mousew.params.reset();
        mousew.map.clear();
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// Each side's world: camfx's and s1m's, then the viewer, the registry, the parameter block and the bounds' edge cases.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    camfx::Build(seed, cells);
    s1m::Build(seed, cells);
    std::mt19937 rng(seed * 73u + 19u);
    drawfx::AddRange(gMouse, sizeof gMouse, kObjectTag);
    drawfx::AddRange(&mousew.args, sizeof mousew.args, kArgsTag);
    std::memset(mousew.args.vec, 0, sizeof mousew.args.vec);
    std::memset(mousew.args.data, 0, sizeof mousew.args.data);
    mousew.args.pointer.mX = mousew.args.pointer.mY = 0;
    mousew.viewer.Reset<kViewer>(710);
    static constexpr uint32_t kEntryCounts[] = {0u, 1u, 2u, 0xffffffffu};
    mousew.viewer.Returns(138, kEntryCounts[rng() % 4]);
    // The bounds: s1m's draw, then per axis sometimes flat (min == max: the body's `>` boundary) or a NaN bound.
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned k = rng() % 8;
        if (k == 0) s1m::s1mw.box[3 + i] = s1m::s1mw.box[i];
        else if (k == 1) s1m::s1mw.box[(rng() % 2) * 3 + i] = std::numeric_limits<float>::quiet_NaN();
    }
    // The registry: the drag events, a camera event, random ones.
    mousew.map.clear();
    const unsigned records = rng() % 6;
    for (unsigned k = 0; k < records; ++k) {
        nGZEvent::cEventAttribute a{};
        uint32_t *words = reinterpret_cast<uint32_t *>(&a);
        for (unsigned i = 0; i < 6; ++i) words[i] = rng();
        mousew.map[rng() % 3 ? kDragEvents[rng() % 6] : rng() % 2 ? camevents::kZoomIn.mId : rng()] = a;
    }
    // The parameter block (the head and gap not read: patterns): near and far lists of independent lengths.
    mousew.params.reset();
    cTSCameraFirstPersonParams &p = mousew.params.emplace();
    std::memset(p.mHead, 0xcd, sizeof p.mHead);
    std::memset(p.mGap, 0xce, sizeof p.mGap);
    s1c::Fill(p.mNearClips, rng, rng() % 3, 1.0f);
    s1c::Fill(p.mFarClips, rng, rng() % 3, 1000.0f);
    s1c::Fill(p.mFovs, rng, rng() % 2, 1.0f);
    const unsigned params = rng() % 5;
    for (unsigned k = 0; k < params; ++k) p.mParams[camfx::w.keys[rng() % 6]] = rng();
}

inline uint32_t Source() { return P(&*mousew.params); }
inline uint32_t Viewer(std::mt19937 &rng) { return rng() % 4 ? P(&mousew.viewer) : 0u; }
// A node of s1m's chain (the walk to the root from either of the first two), or none.
inline uint32_t Node(std::mt19937 &rng) { return rng() % 5 ? P(&s1m::s1mw.nodes[rng() % 2]) : 0u; }

// The object's state (words that are ours map to the image's tables).
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x04u, 0xe0u, 0xe8u, 0xecu, 0xf4u, 0xf8u, 0xfcu})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0xdc), Word(0xe4), Word(0xf0), Word(0x100)});
    // The generic controller's members (+0x08..0x58: camfx's offsets).
    drawfx::Note("generic word", Word(0x08));
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gMouse + 0xc) : reinterpret_cast<const char *>(gMouse + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gMouse + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gMouse + 0x50)) drawfx::Note("message id", id);
    // The mouse members (+0x58..0xdc), as words, eight a line.
    for (unsigned off = 0x58; off < 0xdc; off += 0x20) {
        uint32_t row[9] = {off};
        for (unsigned i = 0; i < 8; ++i) row[1 + i] = off + 4 * i < 0xdc ? Word(off + 4 * i) : 0u;
        drawfx::Note("words", {row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7], row[8]});
    }
}

inline void NoteWorld()
{
    drawfx::Note("mouse refs", {uint32_t(mousew.viewer.refs), uint32_t(s1m::s1mw.nodes[0].refs),
                                uint32_t(s1m::s1mw.nodes[1].refs), uint32_t(s1m::s1mw.nodes[2].refs)});
    camfx::NoteWorld();
}

// A drag's pointer coordinate: around the start the object holds, by 0, 199, 200 or 201 pixels either way (200 is the
// pitch limit's exact reach from a level start), a random one, or the int32 extremes (the movement's wrapping
// subtraction).
inline int32_t DragCoordinate(std::mt19937 &rng, int32_t start)
{
    static constexpr int32_t kSteps[] = {0, 199, 200, 201, -199, -200, -201};
    switch (rng() % 6) {
    case 0: return INT_MIN + int32_t(rng() % 2);
    case 1: return INT_MAX - int32_t(rng() % 2);
    case 2: return int32_t(rng() % 2001) - 1000;
    default: return int32_t(uint32_t(start) + uint32_t(kSteps[rng() % 7]));
    }
}
inline void DrawPointer(std::mt19937 &rng)
{
    mousew.args.pointer.mX = DragCoordinate(rng, int32_t(Word(0x70)));
    mousew.args.pointer.mY = DragCoordinate(rng, int32_t(Word(0x74)));
}

// AimFromDirection's direction: about zero on both sides of the body's `> 1e-8` (zero, 1e-8, just under and over, a
// diagonal of length 1e-8), straight down -y (the level start the pitch boundary needs), or quarter steps.
inline void DrawDirection(std::mt19937 &rng, float *v)
{
    static constexpr float kSmall[][3] = {{0.0f, 0.0f, 0.0f},    {1e-8f, 0.0f, 0.0f},   {0.0f, 9.9e-9f, 0.0f},
                                          {0.0f, 0.0f, 1.01e-8f}, {7.0710678e-9f, 7.0710678e-9f, 0.0f},
                                          {0.0f, -1.0f, 0.0f},    {-1e-8f, 0.0f, 0.0f}};
    if (rng() % 2) {
        std::memcpy(v, kSmall[rng() % 7], 3 * sizeof(float));
        return;
    }
    for (unsigned i = 0; i < 3; ++i) v[i] = camfx::Quarter(rng);
}

} // namespace mousefx

// ==== cTSCameraMayaController (lane 261127g; src/sg/cTSCameraMayaController.h) ====
// The Maya-style camera built in its own static buffer (0x118 bytes) by either side's constructor 0xcc12b0, over mousefx's
// world (camfx's, s1m's, the viewer and the parameter block), plus what its own bodies reach, each standing for the game's
// producer or consumer:
//   - camfx's managers 470-471 (what generic slot 2 is given: the game's cTSCameraControllerManager) as s1fx::kManager:
//     GetViewer 33 answers the drawn node (one of s1m's chain, which FrameNode walks) or null, as Reset 0xcc1bf0 asks;
//   - the class registry 0xcc1e00, stood in on both sides by a test map (its own test: sg_camera_maya_registry), and the
//     missing record 0x10881a0 planted with a pattern of its own;
//   - the pointer event the zoom drag carries (mousefx's cVectorEvent), drawn around the zoom start this class holds.
#include "sg/cTSCameraMayaController.h"

#define MAYACAM_TABLES(X)                                                                                                  \
    X(MayaCamVt, "??_7cTSCameraMayaController@@6B@", 0xeb8544)                                                             \
    X(MayaCamVtBehavior, "??_7cTSCameraMayaController@@6BcIAbstractBehavior@nGZEvent@@@", 0xeb8570)                        \
    X(MayaCamVtGeneric, "??_7cTSCameraMayaController@@6BcITSCameraGenericController@@@", 0xeb85b0)                         \
    X(MayaCamVtMessage,                                                                                                    \
      "??_7cTSCameraMayaController@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                    \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb8600)                                                                                                            \
    X(MayaCamVtTemplate,                                                                                                   \
      "??_7cTSCameraMayaController@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                    \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb8614)                                                                                                            \
    X(MayaCamVbt, "??_8cTSCameraMayaController@@7B@", 0xeb8618)                                                            \
    X(MayaCamVbtGeneric, "??_8cTSCameraMayaController@@7BcITSCameraGenericController@@@", 0xeb862c)                        \
    X(MayaCamVbtTemplate, "??_8cTSCameraMayaController@@7BcGenericControllerV@@@", 0xeb8634)
VTFACES_TABLES(MAYACAM_TABLES);

namespace mayafx {

using drawfx::Fake;
using drawfx::P;
using Maya = cTSCameraMayaController;
// (Its own enum, as Mouse's faces: mousefx's would bring mousefx::Face in by argument-dependent lookup.)
enum FaceIndex : uint8_t { kOwn, kBehavior, kGeneric, kMessage, kTemplate, kFaces };

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(MAYACAM_TABLES, w, mousefx::VtWord(w)); }

constexpr uint32_t kObjectTag = 0x69000000; // (mousefx's buffer keeps its own: both are registered)

constexpr unsigned kFaceOffset[kFaces] = {0, Maya::kBehaviorOffset, Maya::kGenericOffset, Maya::kMessage2Offset,
                                          Maya::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {10, 15, 19, 4, 1};

// ---- the object ----
alignas(16) inline uint8_t gMaya[0x118];

inline uint32_t &Word(unsigned offset) { return *reinterpret_cast<uint32_t *>(gMaya + offset); }
inline float &FloatAt(unsigned offset) { return *reinterpret_cast<float *>(gMaya + offset); }
inline void *Face(unsigned face) { return gMaya + kFaceOffset[face]; }
inline uint32_t Count() { return Word(0x114) & 0x7fffffffu; }

// The side's constructor, most-derived, over a patterned buffer (cleared at each side's start).
inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(gMaya, 0xa5, sizeof gMaya);
    const camfx::Ctor ctor = original ? ctx.Original<camfx::Ctor>(0xcc12b0)
                                      : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraMayaControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(gMaya, nullptr, 1) == gMaya));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

// ---- the world ----
struct World {
    nGZEvent::cEventAttributeMap map; // the registry's stand
};
inline World mayaw;

inline nGZEvent::cEventAttributeMap *__cdecl StandRegistry(uint32_t id, const nGZEvent::cEventAttribute *attribute)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(attribute);
    if (words) drawfx::Note("maya registry", {id, words[0], words[2], words[3], words[4], words[5]});
    else drawfx::Note("maya registry", id);
    return &mayaw.map;
}

// The events Maya's OnQuery answers itself.
inline constexpr uint32_t kOwnEvents[] = {Maya::kReset, Maya::kStartZoomMovement, Maya::kContinueZoomMovement};

// For a whole test: mousefx's scope (camfx's, s1m's, Mouse's registry stand-in and missing record), this class's registry
// stand-in and its missing record (planted with a pattern of its own).
struct Scope {
    mousefx::Scope mouse;
    shape::StandIn registry{0xcc1e00, &cTSCameraMayaControllerRegistry::RegistryFor, &StandRegistry};
    uint32_t savedMissing[6];
    Scope()
    {
        std::memcpy(savedMissing, GameAddress<void>(0x10881a0), sizeof savedMissing);
        for (uint32_t i = 0; i < 6; ++i) GameAddress<uint32_t>(0x10881a0)[i] = 0x5ec0de40 + i;
    }
    ~Scope()
    {
        std::memcpy(GameAddress<void>(0x10881a0), savedMissing, sizeof savedMissing);
        mayaw.map.clear();
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};

// Each side's world: mousefx's, then the managers' viewer and the registry.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    mousefx::Build(seed, cells);
    std::mt19937 rng(seed * 131u + 7u);
    drawfx::AddRange(gMaya, sizeof gMaya, kObjectTag);
    for (unsigned i = 0; i < 2; ++i) {
        camfx::w.managers[i].Reset<s1fx::kManager>(470 + i);
        const unsigned k = rng() % 4;
        camfx::w.managers[i].Returns(33, k < 3 ? static_cast<const void *>(&s1m::s1mw.nodes[k % 2]) : nullptr);
    }
    // The registry: Reset, the drag events, a camera event, random ones.
    mayaw.map.clear();
    const unsigned records = rng() % 7;
    for (unsigned k = 0; k < records; ++k) {
        nGZEvent::cEventAttribute a{};
        uint32_t *words = reinterpret_cast<uint32_t *>(&a);
        for (unsigned i = 0; i < 6; ++i) words[i] = rng();
        const uint32_t id = rng() % 4 == 0 ? Maya::kReset
                            : rng() % 3   ? mousefx::kDragEvents[rng() % 6]
                            : rng() % 2   ? camevents::kZoomIn.mId
                                          : uint32_t(rng());
        mayaw.map[id] = a;
    }
}

// The object's state (words that are ours map to the image's tables).
inline void NoteObject()
{
    for (unsigned off : {0x00u, 0x04u, 0xf4u, 0xfcu, 0x100u, 0x108u, 0x10cu, 0x110u})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0xf0), Word(0xf8), Word(0x104), Word(0x114)});
    // The generic controller's members (+0x08..0x58: camfx's offsets).
    drawfx::Note("generic word", Word(0x08));
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text",
                   cap > 15 ? *reinterpret_cast<const char **>(gMaya + 0xc) : reinterpret_cast<const char *>(gMaya + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(gMaya + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(gMaya + 0x50)) drawfx::Note("message id", id);
    // The mouse members (+0x58..0xdc) and Maya's (+0xdc..0xf0), as words, eight a line.
    for (unsigned off = 0x58; off < 0xf0; off += 0x20) {
        uint32_t row[9] = {off};
        for (unsigned i = 0; i < 8; ++i) row[1 + i] = off + 4 * i < 0xf0 ? Word(off + 4 * i) : 0u;
        drawfx::Note("words", {row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7], row[8]});
    }
}

inline void NoteWorld() { mousefx::NoteWorld(); }

// A drag's pointer: around the start the event's drag holds (the zoom's this class's own, +0xdc; the others Mouse's,
// +0x70), by mousefx's steps.
inline void DrawPointer(std::mt19937 &rng, uint32_t event)
{
    const bool zoom = event == Maya::kStartZoomMovement || event == Maya::kContinueZoomMovement;
    const unsigned at = zoom ? 0xdc : 0x70;
    mousefx::mousew.args.pointer.mX = mousefx::DragCoordinate(rng, int32_t(Word(at)));
    mousefx::mousew.args.pointer.mY = mousefx::DragCoordinate(rng, int32_t(Word(at + 4)));
}

} // namespace mayafx

// ==== cTSCameraAnimatedController (lane 261127g; src/sg/cTSCameraAnimatedController.h) ====
// The animated camera built in camfx's buffer (its 0x84 bytes lie inside gObj's 0x100; the generic controller's members
// at camfx's offsets) by either side's constructor 0xcc1fa0, over camfx's world, plus what its own bodies reach, each
// standing for the game's producer or consumer:
//   - the settings 620: the property manager's string-keyed set (cGZPropertySetString, src/gz/cGZPropertySet.h), what
//     the framework's GetSystemService(0x0ac1887e, 0x4bb0d269) answers (counted). Its consumer here is EnableMessages
//     0xcc2280, which calls SetProperty (slot 3) unchecked: the fake notes the key's text and the any's type (its slot 4,
//     each side's own any) and value (an AnyBoolean's byte at +4, the low byte only). The game always registers the
//     property manager, so the framework always answers it (a written narrowing: the null call is not exercised).
#include "sg/cTSCameraAnimatedController.h"

#define ANIMCAM_TABLES(X)                                                                                                  \
    X(AnimCamVt, "??_7cTSCameraAnimatedController@@6B@", 0xeb86ec)                                                         \
    X(AnimCamVtBehavior, "??_7cTSCameraAnimatedController@@6BcIAbstractBehavior@nGZEvent@@@", 0xeb86fc)                    \
    X(AnimCamVtGeneric, "??_7cTSCameraAnimatedController@@6BcITSCameraGenericController@@@", 0xeb873c)                     \
    X(AnimCamVtMessage,                                                                                                    \
      "??_7cTSCameraAnimatedController@@6B?$cAbstractBehaviorTypeMT@VcGenericControllerV@@"                                \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb878c)                                                                                                            \
    X(AnimCamVtTemplate,                                                                                                   \
      "??_7cTSCameraAnimatedController@@6B?$cAbstractBehaviorTypeST@VcGenericControllerV@@"                                \
      "UcTSCameraGenericControllerBehaviorTraits@@@nGZEvent@@@",                                                           \
      0xeb87a0)                                                                                                            \
    X(AnimCamVbt, "??_8cTSCameraAnimatedController@@7B@", 0xeb87a4)                                                        \
    X(AnimCamVbtGeneric, "??_8cTSCameraAnimatedController@@7BcITSCameraGenericController@@@", 0xeb87bc)                    \
    X(AnimCamVbtTemplate, "??_8cTSCameraAnimatedController@@7BcGenericControllerV@@@", 0xeb87c4)                           \
    X(AnimCamVbtAnimated, "??_8cTSCameraAnimatedController@@7BcITSCameraAnimatedController@@@", 0xeb87d4)
VTFACES_TABLES(ANIMCAM_TABLES);

namespace animfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using Animated = cTSCameraAnimatedController;
// (Its own enum, as Mouse's and Maya's faces.)
enum FaceIndex : uint8_t { kOwn, kBehavior, kGeneric, kMessage, kTemplate, kFaces };

inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(ANIMCAM_TABLES, w, camfx::VtWord(w)); }

constexpr unsigned kFaceOffset[kFaces] = {0, Animated::kBehaviorOffset, Animated::kGenericOffset,
                                          cTSCameraGenericController::kMessageOffset, Animated::kTemplateOffset};
constexpr unsigned kFaceSlots[kFaces] = {3, 15, 19, 4, 1};
constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr uint32_t kAnyBooleanType = 0xcba908e1;

// ---- the object (camfx's buffer) ----
inline void *Face(unsigned face) { return camfx::gObj + kFaceOffset[face]; }

// The side's constructor, most-derived, over a patterned buffer (cleared at each side's start).
inline void Construct(difftest::Context &ctx, bool original)
{
    std::memset(camfx::gObj, 0xa5, sizeof camfx::gObj);
    const camfx::Ctor ctor = original
                                 ? ctx.Original<camfx::Ctor>(0xcc1fa0)
                                 : reinterpret_cast<camfx::Ctor>(const_cast<void *>(CameraAnimatedControllerConstructor()));
    drawfx::Note("constructed", uint32_t(ctor(camfx::gObj, nullptr, 1) == camfx::gObj));
}
// The deleting destructor (the template face's slot 0), flag 0: destroyed in place.
inline void Destroy() { vtfaces::CallSlot(Face(kTemplate), 0, 1, std::array<uint32_t, 1>{0}.data()); }

// ---- the world ----
constexpr std::array<Slot, 10> SettingsTable()
{
    std::array<Slot, 10> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    t[3] = {2, Ret::Int, true, "SetProperty", "aa"};
    return t;
}
inline constexpr auto kSettingsSlots = SettingsTable();
inline constexpr drawfx::Iface kSettings{"cIGZPropertySetString", 10, kSettingsSlots.data(), false, drawfx::kTestTable};

struct World {
    Fake settings; // 620
};
inline World animw;

// The framework's GetSystemService: the settings, counted, for their ids; other ids as camfx's.
inline uint32_t FrameworkGetService(Fake &self, const uint32_t *a)
{
    if (a[0] != kSettingsId || a[1] != kSettingsIid) return camfx::FrameworkGetService(self, a);
    ++animw.settings.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &animw.settings;
    return 1;
}

// SetProperty(key, any): the key's text, the any's type and value (an AnyBoolean's byte; the three bytes past it are
// the caller's stack, never set).
inline uint32_t SetProperty(Fake &, const uint32_t *a)
{
    const auto *const key = reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]));
    sgfx::NoteText("settings key", key->c_str());
    auto *const any = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    using TypeFn = uint32_t(__thiscall *)(void *);
    const uint32_t type = (*reinterpret_cast<TypeFn **>(any))[4](any), raw = *reinterpret_cast<uint32_t *>(any + 4);
    drawfx::Note("any type, value", {type, type == kAnyBooleanType ? raw & 0xffu : raw});
    return 1;
}

// Each side's world: camfx's, then the settings behind the framework's service call.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    camfx::Build(seed, cells);
    camfx::w.framework.On(5, &FrameworkGetService);
    animw.settings.Reset<kSettings>(620);
    animw.settings.On(3, &SetProperty);
}

// The object's state (words that are ours map to the image's tables): the tables and vbptrs, the interface's at +0x80
// included, then the generic controller's members at camfx's offsets.
inline void NoteObject()
{
    using camfx::Word;
    for (unsigned off : {0x00u, 0x04u, 0x5cu, 0x64u, 0x68u, 0x70u, 0x74u, 0x78u, 0x80u})
        drawfx::Note("table", {off, drawfx::Norm(VtWord(Word(off)))});
    drawfx::Note("vtordisps, count", {Word(0x58), Word(0x60), Word(0x6c), Word(0x7c)});
    drawfx::Note("generic word", Word(0x08));
    const uint32_t cap = Word(0x20);
    drawfx::Note("name", {Word(0x1c), cap, Word(0x24)});
    sgfx::NoteText("name text", cap > 15 ? *reinterpret_cast<const char **>(camfx::gObj + 0xc)
                                         : reinterpret_cast<const char *>(camfx::gObj + 0xc));
    drawfx::Note("manager", drawfx::Norm(Word(0x28)));
    drawfx::Note("pose", {Word(0x2c), Word(0x30), Word(0x34), Word(0x38), Word(0x3c), Word(0x40), Word(0x44)});
    drawfx::Note("params", {uint32_t(Word(0x48) != 0), Word(0x4c)});
    for (const auto &[k, v] : *reinterpret_cast<const camfx::ParamMap *>(camfx::gObj + 0x48)) drawfx::Note("param", {k, v});
    drawfx::Note("message ids", {uint32_t(Word(0x50) != 0), Word(0x54)});
    for (uint32_t id : *reinterpret_cast<const std::set<uint32_t> *>(camfx::gObj + 0x50)) drawfx::Note("message id", id);
    drawfx::Note("past the object", Word(0x84)); // the 0xa5 pattern: nothing written past 0x84
}

inline void NoteWorld()
{
    camfx::NoteWorld();
    drawfx::Note("settings refs", uint32_t(animw.settings.refs));
}

} // namespace animfx
