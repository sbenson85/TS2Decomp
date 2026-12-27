// Fixture of the cChoreoQueue tests (lanes 261124v and 261125c; moved here from tests/anim_choreo_queue.cpp by lane
// 261125f so nTSSG::cCustomChoreoQueue's test, tests/anim_custom_choreo_queue.cpp, runs the same world and operations
// through its own tables): the world, every fake, the queue's making, dump and random operations. The queue class under
// test is gClass (its factory, class id and where its cIExtension sits), set by each test before its sides run.
// Each including test file has its own copy (an unnamed namespace): one test file per queue class.
//
// Fakes (each read from the code that implements or calls it in the image):
//   requests  a cIChoreoRequest face (src/sg/cIChoreoRequest.h; its vtable an embedded fake, vbptr at +4 to a
//             cIGZUnknown fake holding the count), as cChoreoRequest's bodies (src/sg/cChoreoRequest.cpp): Update (2)
//             sets done from the request's script, ShiftTimes (4) moves the start tick, SetNode (5) stores, Cancel (6)
//             sets cancelled, IsCancelled (29), StartTick (35), IsDone (60) answer the state, AttachTransform (51) its
//             transform, AttachNode (52) a node fake or null; SetAttachment / 74 / 90 (21-23) logged.
//   handlers  a cIChoreoHandler face (src/sg/cChoreoHandler.h), as cChoreoHandler's (src/sg/cChoreoHandler.cpp): Update
//             (0; its script adds requests through the queue, as cChoreoHandlerAnim's Update starts queued ones),
//             ShiftTimes (1), SetOwner (2) stores, Handle (9) logged, Kind (15) answers. The cIGZUnknown answers
//             cIChoreoHandlerIK (src/sg/cChoreoHandlerIK.h: its own vtable, ResetUnowned slot 0, a vbptr to the
//             cIGZUnknown and the cIChoreoHandler face) when the handler is an IK one, and cIChoreoHandler itself.
//   clients   a cIChoreoQueueClient face (src/sg/cIChoreoQueue.h): Update (2) and ShiftTimes (3) logged.
//   outlets   a cIChannelUberOutlet face (src/sg/cChannelUberOutlet.h), as cChannelUberOutlet's: GetExtension (0 / 1)
//             its extension (sgfx::MakeExtension, owner a node fake or none), Apply (2), SetTag (3) stores, GetNodeDepth
//             (19), Flag (20, a byte), Binding (22) answer the state.
//   attached  a ChoreoFace (src/sg/cChoreoHandler.h): only counted, through its vbptr's cIGZUnknown.
//   bone data the IK targets' second reference, a cIBoneDataExtension face (src/sg/cBoneDataExtension.h; as the map's
//             node free 0x9d1440 releases it: through its vbptr's cIGZUnknown, before the target node): only counted.
//   manager   a cIAnimManager face (src/sg/cIAnimManager.h), as cAnimManager's: Activate (10) / Deactivate (11) set and
//             clear the list's bit, IndexOfActive (17) answers 0 or -1 from it.
//   morphs    a pool of cIDataListItem fakes (src/sg/cDataListItem.h), handed out by the framework's GetClassObject
//             (cDataListItem's class id), as cDataListItem's bodies: MakeList, SetName, SetFloat32 / GetFloat32 (17),
//             AddItem, GetCount (36), GetItem (29, uncounted), FindByName (32), RemoveAt (34); each item's count and
//             state noted at the end.
//   nodes     sgfx::MakeNode transform nodes: the owner (cITransformNode answered with itself, its tree walk by
//             MakeIterator44 over a drawn list of nodes), the posed nodes (GetTag a drawn tag "t<k>", FindExtension a
//             drawn bone data, the local / world transforms of slots 53 / 54 from a drawn pose, SetTransform / Parts /
//             Translation / Rotation (62-65) stored and noted), root_rot, the request objects. RemoveExtension (23) as
//             cObjectGraphNodeImpl::RemoveExtension (0xa4b0d0): the extension counted up, its owner cleared, down.
//   data lists the posed nodes' "IKTargetMorphBase" / "IKTargetMorphDelta" lists (cIDataListExtension: GetString writes
//             a drawn morph name through the out string's FromChar, GetVector3 and GetQuaternion answer drawn values,
//             the quaternions at the angle's boundaries: w = +-1, 0, just inside +-1, outside [-1, 1]).
//   timer     the manager's timer (slot 14 of the manager) answering a drawn tick (0, 1, -1, 5, INT_MAX).
//   stands    FindNodeByName (0xae7490; root_rot or none, as the world says), ShowPlayingAnimations (0xae2e70),
//             RemoveBillboardTextOutput (0xaf4120), MakeBillboardTextOutput (0xaf3860): their arguments noted;
//             GZCOM (0x1ae18d: the framework fake), NameCrc (0xae6870: "t<k>" to the ids the body
//             tests for, the skeleton 0xe6e97a71, the origin 0x42cd1793, the Euler sets, the turned 0xedb8021a, others),
//             FindDataList (0xaeb5b0: the node's lists of that name after `after`).
//
// Narrowings (stricter than the game, each a demand the game's callers meet): indices are always in range (the At,
// DetachAt, RemoveAt, VectorAt and IKObjectAt bodies have no check); FindHandler's start is in 0..count; out pointers are
// never null (0x9d2d40, 0x9d2e40 and the others write through them unchecked); the owner is always set while the queue
// runs (Update with the billboard on, AddRequest with a skeleton, SetBillboard and RefreshNodes' QueryInterface read it
// unchecked); no handler's Update adds a handler (0x9d2a00 takes the handler list's ends first); PlaceSkeletonAt
// (0x9d56c0) is not called with a skeleton and no manager (it reads the manager's timer unchecked; the game's queues get
// their manager before a skeleton is placed).
#pragma once
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"
#include "sgfx.h"

#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cChoreoHandlerIK.h"
#include "sg/cChoreoQueue.h"
#include "sg/cDataListItem.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoRequest.h"

#include "rz/StaticGetters.h"
#include "sg/cDataListExtension.h"
#include "word_ptr.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
namespace {

using namespace nGZSceneGraph;
using nGZSceneDBAnim::ChoreoFace;
using nGZSceneDBAnim::cChoreoQueue;
using nGZSceneDBAnim::cIAnimManager;
using nGZSceneDBAnim::cIChannelUberOutlet;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoHandlerIK;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cIChoreoQueueClient;
using nGZSceneDBAnim::cIChoreoRequest;
using nGZCompGeom::RigidTransform3;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kObjectTag = 0x7b000000;
using FactoryFn = cIGZUnknown *(__cdecl *)();
using ClassIdFn = uint32_t(__fastcall *)(void *, void *);

// The queue class under test: the image's factory and class id (each `mov eax, id; ret`, called directly by its
// module's registration), ours, and where the cIExtension and the cChoreoQueue part sit in the object.
struct QueueClass {
    uint32_t factory;
    uint32_t classIdBody;
    FactoryFn create;
    ClassIdFn classId;
    int extensionOffset; // the cIExtension's place (the cChoreoQueue part is at +0)
    uint32_t size;
};
const QueueClass kChoreoQueueClass{0x9d3030, 0x9d30b0, &cChoreoQueue::Create,
                                   &nGZSceneDBAnim::cChoreoQueueAdapters::ClassId, 0x144, cChoreoQueue::kSize};
const QueueClass *gClass = &kChoreoQueueClass;

difftest::Context *gCtx;
cIChoreoQueue *gQueue; // the side's queue face, for the handlers' scripts

// ---- a cIGZString as GetDescription uses it (FromChar, slot 4), as tests/sg_anim_manager.cpp ----
inline constexpr Slot kTextSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ui"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {2, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "FromChar", "s"},        {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {3, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {2, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {3, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},                {2, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
};
inline constexpr drawfx::Iface kText{"Text", 17, kTextSlots};
uint32_t TextFromChar(Fake &self, const uint32_t *a)
{
    sgfx::NoteText("from char", reinterpret_cast<const char *>(uintptr_t(a[0])));
    return P(&self);
}

// ---- cIChoreoRequest (64 slots; the ones the queue calls settled) ----
inline constexpr Slot kRequestSlots[] = {
    {1, Ret::Int, false, "Read", ""},          {1, Ret::Int, false, "Write", ""},
    {1, Ret::Int, true, "Update", "u"},        {1, Ret::Int, false, "UpdateEvents", ""},
    {1, Ret::Int, true, "ShiftTimes", "u"},    {1, Ret::Int, true, "SetNode", "a"},
    {0, Ret::Int, true, "Cancel", ""},         {3, Ret::Int, false, "SetState", ""},
    {1, Ret::Int, false, "SetSource", ""},     {1, Ret::Int, false, "SetAnimation", ""},
    {1, Ret::Int, false, "SetStartTick", ""},  {1, Ret::Int, false, "SetProgress", ""},
    {1, Ret::Int, false, "SetProgressEnd", ""}, {1, Ret::Int, false, "SetEndMode", ""},
    {1, Ret::Int, false, "SetWord38", ""},     {1, Ret::Int, false, "SetWeight", ""},
    {1, Ret::Int, false, "SetBlend", ""},      {1, Ret::Int, false, "SetMirrored", ""},
    {1, Ret::Int, false, "SetLoopCount", ""},  {1, Ret::Int, false, "SetRate", ""},
    {1, Ret::Int, false, "SetFloat50", ""},    {2, Ret::Int, true, "SetTransform54", "F7a"},
    {1, Ret::Int, true, "SetTransform74", "F7"}, {1, Ret::Int, true, "SetTransform90", "F7"},
    {1, Ret::Int, false, "SetEventHandler", ""}, {1, Ret::Int, false, "SetFlagBC", ""},
    {1, Ret::Int, false, "SetAnimTime", ""},   {0, Ret::Int, false, "Kind", ""},
    {0, Ret::Int, false, "Node", ""},          {0, Ret::Int, true, "IsCancelled", ""},
    {0, Ret::Int, false, "State", ""},         {0, Ret::Int, false, "StateWasSet", ""},
    {0, Ret::Int, false, "IsRunning", ""},     {0, Ret::Int, false, "Source", ""},
    {0, Ret::Int, true, "Animation", ""},      {0, Ret::Int, true, "StartTick", ""},
    {1, Ret::Int, false, "EndTickEstimate", ""}, {1, Ret::Int, false, "TicksToTime", ""},
    {1, Ret::Int, false, "DurationTicks", ""}, {0, Ret::Int, false, "CurrentTick", ""},
    {0, Ret::Float, false, "Progress", ""},    {0, Ret::Float, false, "ProgressEnd", ""},
    {0, Ret::Int, false, "EndMode", ""},       {0, Ret::Int, false, "Word38", ""},
    {0, Ret::Float, false, "Weight", ""},      {0, Ret::Int, false, "Blend", ""},
    {0, Ret::Int, false, "IsMirrored", ""},        {0, Ret::Int, false, "LoopCount", ""},
    {0, Ret::Int, false, "Repeats", ""},       {0, Ret::Float, false, "Rate", ""},
    {0, Ret::Float, false, "Float50", ""},     {0, Ret::Int, true, "Transform54", ""},
    {0, Ret::Int, true, "Object70", ""},       {0, Ret::Int, false, "Transform74", ""},
    {0, Ret::Int, false, "Transform90", ""},   {0, Ret::Int, false, "EventHandler", ""},
    {0, Ret::Int, false, "HasStarted", ""},    {0, Ret::Int, false, "IsSynced", ""},
    {0, Ret::Int, false, "SyncTick", ""},      {0, Ret::Float, false, "SyncedStartTime", ""},
    {0, Ret::Int, true, "IsDone", ""},         {0, Ret::Int, false, "FlagBC", ""},
    {0, Ret::Float, false, "AnimTime", ""},    {0, Ret::Int, false, "EndTick", ""},
};
inline constexpr drawfx::Iface kRequest{"ChoreoRequest", 64, kRequestSlots, false, drawfx::kTestTable};

// ---- cIChoreoHandler (16) and cIChoreoHandlerIK's own slot ----
inline constexpr Slot kHandlerSlots[] = {
    {1, Ret::Int, true, "Update", "u"},     {1, Ret::Int, true, "ShiftTimes", "u"},
    {1, Ret::Int, true, "SetOwner", "a"},   {1, Ret::Int, false, "FindByOwner", ""},
    {1, Ret::Int, false, "At", ""},         {1, Ret::Int, false, "AtConst", ""},
    {2, Ret::Int, false, "Insert", ""},     {1, Ret::Int, false, "RemoveAt", ""},
    {0, Ret::Int, false, "RemoveAll", ""},  {2, Ret::Int, true, "Handle", "ab"},
    {0, Ret::Int, false, "Owner", ""},      {0, Ret::Int, false, "Tick", ""},
    {3, Ret::Int, false, "FindInterface", ""}, {1, Ret::Int, false, "IndexOf", ""},
    {0, Ret::Int, false, "Count", ""},      {0, Ret::Int, true, "Kind", ""},
};
inline constexpr drawfx::Iface kHandler{"ChoreoHandler", 16, kHandlerSlots, false, drawfx::kTestTable};
inline constexpr Slot kHandlerIKSlots[] = {{0, Ret::Int, true, "ResetUnowned", ""}};
inline constexpr drawfx::Iface kHandlerIK{"ChoreoHandlerIK", 1, kHandlerIKSlots, false, drawfx::kTestTable};

// ---- cIChoreoQueueClient (4) ----
inline constexpr Slot kClientSlots[] = {
    {0, Ret::Int, false, "UnidentifiedClientSlot0", ""}, {0, Ret::Int, false, "UnidentifiedClientSlot1", ""},
    {1, Ret::Int, true, "Update", "u"},      {1, Ret::Int, true, "ShiftTimes", "u"},
};
inline constexpr drawfx::Iface kClient{"ChoreoQueueClient", 4, kClientSlots, false, drawfx::kTestTable};

// ---- cIChannelUberOutlet (30) ----
inline constexpr Slot kOutletSlots[] = {
    {0, Ret::Int, true, "GetExtensionConst", ""}, {0, Ret::Int, true, "GetExtension", ""},
    {1, Ret::Int, true, "Apply", "u"},           {1, Ret::Int, true, "SetTag", "a"},
    {2, Ret::Int, false, "SetNodeDepth", ""},    {1, Ret::Int, false, "SetFlag", ""},
    {1, Ret::Int, false, "SetName", ""},         {1, Ret::Int, false, "SetBinding", ""},
    {1, Ret::Int, false, "EvaluateLayers", ""},  {1, Ret::Int, false, "EvaluateSpecialLayers", ""},
    {1, Ret::Int, false, "GetChannel", ""},      {3, Ret::Int, false, "AddChannel", ""},
    {1, Ret::Int, false, "RemoveChannel", ""},   {2, Ret::Int, false, "AddAdditiveChannel", ""},
    {1, Ret::Int, false, "RemoveAdditiveChannel", ""}, {1, Ret::Int, false, "SetReverseComposition", ""},
    {1, Ret::Int, false, "SetFirstWeights", ""}, {1, Ret::Int, false, "SetSecondWeights", ""},
    {0, Ret::Int, false, "GetTag", ""},          {0, Ret::Int, true, "GetNodeDepth", ""},
    {0, Ret::Int, true, "Flag", ""},             {0, Ret::Int, false, "GetName", ""},
    {0, Ret::Int, true, "Binding", ""},          {1, Ret::Int, false, "FindChannel", ""},
    {0, Ret::Int, false, "ChannelCount", ""},    {1, Ret::Int, false, "FindAdditiveChannel", ""},
    {0, Ret::Int, false, "AdditiveChannelCount", ""}, {0, Ret::Int, false, "ReverseComposition", ""},
    {0, Ret::Float, false, "Weight", ""},        {0, Ret::Int, false, "GetLayerWeights", ""},
};
inline constexpr drawfx::Iface kOutlet{"ChannelUberOutlet", 30, kOutletSlots, false, drawfx::kTestTable};

// ---- cIAnimManager (19), a plain face here (the queue never counts it) ----
inline constexpr Slot kManagerSlots[] = {
    {1, Ret::Int, false, "SetTimer", ""},       {0, Ret::Int, false, "Detach", ""},
    {2, Ret::Int, false, "Update", ""},         {1, Ret::Int, false, "OnTimerWrap", ""},
    {1, Ret::Int, false, "GetQueueConst", ""},  {1, Ret::Int, false, "GetQueue", ""},
    {1, Ret::Int, false, "AddQueue", ""},       {1, Ret::Int, false, "RemoveQueue", ""},
    {2, Ret::Int, false, "GetActiveConst", ""}, {2, Ret::Int, false, "GetActive", ""},
    {2, Ret::Int, true, "Activate", "au"},      {2, Ret::Int, true, "Deactivate", "au"},
    {0, Ret::Int, false, "Flush", ""},          {0, Ret::Int, false, "GetSceneNode", ""},
    {0, Ret::Int, true, "Timer", ""},           {1, Ret::Int, false, "IndexOfQueue", ""},
    {0, Ret::Int, false, "QueueCount", ""},     {2, Ret::Int, true, "IndexOfActive", "au"},
    {1, Ret::Int, false, "ActiveCount", ""},
};
inline constexpr drawfx::Iface kManager{"AnimManager", 19, kManagerSlots, false, drawfx::kTestTable};

// ---- cIDataListItem (37), the morph list and its items ----
inline constexpr Slot kDataListSlots[] = {
    {2, Ret::Int, false, "QueryInterface", ""}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},         {0, Ret::Int, false, "GetName", ""},
    {1, Ret::Int, true, "SetName", "s"},        {0, Ret::Int, false, "GetType", ""},
    {1, Ret::Int, false, "Write", ""},          {1, Ret::Int, false, "Read", ""},
    {1, Ret::Int, false, "WriteStream", ""},    {1, Ret::Int, false, "ReadStream", ""},
    {2, Ret::Int, false, "Describe", ""},       {1, Ret::Int, false, "Parse", ""},
    {1, Ret::Int, false, "SetBool", ""},        {0, Ret::Int, false, "GetBool", ""},
    {1, Ret::Int, false, "SetSint32", ""},      {0, Ret::Int, false, "GetSint32", ""},
    {1, Ret::Int, true, "SetFloat32", "f"},     {0, Ret::Float, true, "GetFloat32", ""},
    {1, Ret::Int, false, "SetVector2", ""},     {1, Ret::Int, false, "GetVector2", ""},
    {1, Ret::Int, false, "SetVector3", ""},     {1, Ret::Int, false, "GetVector3", ""},
    {1, Ret::Int, false, "SetQuaternion", ""},  {1, Ret::Int, false, "GetQuaternion", ""},
    {1, Ret::Int, false, "SetString", ""},      {0, Ret::Int, false, "GetString", ""},
    {2, Ret::Int, false, "SetByteArray", ""},   {1, Ret::Int, false, "GetByteArray", ""},
    {0, Ret::Int, true, "MakeList", ""},        {1, Ret::Int, true, "GetItem", "u"},
    {1, Ret::Int, false, "GetItemAt", ""},      {1, Ret::Int, false, "IndexOf", ""},
    {1, Ret::Int, true, "FindByName", "s"},     {1, Ret::Int, true, "AddItem", "a"},
    {1, Ret::Int, true, "RemoveAt", "u"},       {1, Ret::Int, false, "Remove", ""},
    {0, Ret::Int, true, "GetCount", ""},
};
inline constexpr drawfx::Iface kDataList{"DataListItem", 37, kDataListSlots, false, drawfx::kTestTable};

template <unsigned N> using Slots = std::array<Slot, N>;
template <unsigned N> constexpr Slots<N> Unsettled()
{
    auto r = Slots<N>{};
    for (unsigned i = 0; i < N; ++i) r[i] = {0, Ret::Int, false, "", ""};
    if (N > 2) {
        r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
        r[1] = {0, Ret::Int, true, "AddRef", ""};
        r[2] = {0, Ret::Int, true, "Release", ""};
    }
    return r;
}

// ---- the framework (cIGZCOM: GetClassObject, slot 3, hands out a morph list or item) ----
constexpr Slots<4> FrameworkSlots()
{
    auto r = Unsettled<4>();
    r[3] = {3, Ret::Int, true, "GetClassObject", "uuW0"};
    return r;
}
constexpr auto kFrameworkSlots = FrameworkSlots();
inline constexpr drawfx::Iface kFramework{"COM", 4, kFrameworkSlots.data(), false, drawfx::kTestTable};

// ---- a tree walk's iterator (cISceneNodeIterator, 7) ----
constexpr Slots<7> IterSlots()
{
    auto r = Unsettled<7>();
    r[4] = {1, Ret::Int, true, "IsEqual", "a"};
    r[5] = {0, Ret::Int, true, "Get", ""};
    r[6] = {0, Ret::Int, true, "Next", ""};
    return r;
}
constexpr auto kIterSlots = IterSlots();
inline constexpr drawfx::Iface kIter{"NodeIterator", 7, kIterSlots.data(), false, drawfx::kTestTable};

// ---- cIDataListExtension (its own slots; slot 0 is SetListName, not QueryInterface: nothing else settled) ----
constexpr Slots<27> MorphListSlots()
{
    auto r = Slots<27>{};
    for (unsigned i = 0; i < 27; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[17] = {2, Ret::Int, true, "GetVector3", "sW0"}; // the base translation's out is not filled by the game
    r[18] = {2, Ret::Int, true, "GetString", "sW0"};
    r[19] = {2, Ret::Int, true, "GetQuaternion", "sF4"};
    return r;
}
constexpr auto kMorphListSlots = MorphListSlots();
inline constexpr drawfx::Iface kMorphList{"DataListExtension", 27, kMorphListSlots.data(), false, drawfx::kTestTable};

// ---- the manager's timer (cIAnimTimer: GetTicks, slot 11) and a request's animation (cISGResource: GetName, 17) ----
constexpr Slots<12> TimerSlots()
{
    auto r = Unsettled<12>();
    r[11] = {0, Ret::Int, true, "GetTicks", ""};
    return r;
}
constexpr auto kTimerSlots = TimerSlots();
inline constexpr drawfx::Iface kTimer{"AnimTimer", 12, kTimerSlots.data(), false, drawfx::kTestTable};
constexpr Slots<18> ResourceSlots()
{
    auto r = Unsettled<18>();
    r[17] = {0, Ret::Int, true, "GetName", ""};
    return r;
}
constexpr auto kResourceSlots = ResourceSlots();
inline constexpr drawfx::Iface kResource{"SGResource", 18, kResourceSlots.data(), false, drawfx::kTestTable};

constexpr unsigned kRequests = 4, kHandlers = 3, kClients = 2, kOutlets = 4, kAttached = 3, kIKNodes = 6, kIKObjects = 3,
                   kPool = 16, kMorphNames = 8, kPosed = 9, kWalk = 8;

// A face on a virtual cIGZUnknown: its own vtable, a vbptr to the counted fake (MSVC's `public virtual cIGZUnknown`).
struct Request {
    sgfx::TagFace face;
    Fake faceFake; // ids 1300+: value[0] done, [1] cancelled, [2] start tick, [3] object (0 none, 1 / 2 objNode),
                   // [4] done after Update, [5] the node SetNode stored, [6] has an animation
    Fake base;     // ids 400+
    float t54[7];
};
// cIChoreoHandlerIK's face: its own vtable, a vbptr whose entries lead to the cIGZUnknown and the cIChoreoHandler face.
struct IKFace {
    void *vt;
    const int32_t *vbptr;
    int32_t vbtable[3];
};
struct Handler {
    sgfx::TagFace face;
    Fake faceFake; // ids 1400+: value[0] owner, [1] kind, [2] requests its Update adds, [3] an IK handler
    Fake base;     // ids 440+
    IKFace ik;
    Fake ikFake;   // ids 1450+
};
struct Client {
    sgfx::TagFace face;
    Fake faceFake; // ids 1500+
    Fake base;     // ids 460+
};
struct Outlet {
    sgfx::TagFace face;
    Fake faceFake; // ids 1600+: value[0] depth, [1] flag, [2] binding, [3] tag
    Fake base;     // ids 470+
    Fake ext;      // ids 480+
};
// An IK target's bone_data extension (cIBoneDataExtension, its cIGZUnknown a virtual base): only counted.
struct BoneData {
    sgfx::TagFace face; // no vtable
    Fake base;          // ids 160+
};
struct Attached {
    sgfx::TagFace face; // no vtable: only counted
    Fake base;          // ids 490+
};

struct World {
    Fake text;   // id 330
    Fake owner;  // id 100: also its cITransformNode
    Fake ownerRef; // id 310
    Fake owner2; // id 101
    Fake owner2Ref; // id 311
    Fake ikNode[kIKNodes]; // ids 130-135 (transform nodes)
    Fake rootRot;          // id 140 (a transform node)
    Fake objNode[2];       // ids 150, 151
    BoneData boneData[kIKObjects]; // ids 160-162
    Fake pool[kPool];      // ids 200-215: the morph lists and items the framework hands out (PoolEntry)
    Fake framework;        // id 170
    Fake iter[3];          // ids 230-232: value[0] the position, value[1] the walked owner
    Fake morphList[kPosed][4]; // ids 240+: a node's deltas (0-2) and base (3); value[0] flags (1 name, 2 translation,
                               // 4 rotation), [1] the morph name's code, [2] the translation draw, [3] the rotation's
    Fake timer;            // id 171
    sgfx::TagFace resource; // a request's animation (cIAnimResource; vbptr to its cISGResource)
    Fake resourceBase;     // id 172
    Fake manager;          // id 180: value[0] / [1] on list 0 / 1
    Fake outletNode;       // id 190
    Fake next[3];          // ids 320-322
    Fake listener[2];      // ids 500, 501
    Request request[kRequests];
    Handler handler[kHandlers];
    Client client[kClients];
    Outlet outlet[kOutlets];
    Attached attached[kAttached];
    sgfx::Manager manager2;
    bool findRoot = true; // FindNodeByName's answer: root_rot or none
    uint32_t seed = 0;
    struct PoolEntry {    // a pool fake's state (free while its count is the base 1000)
        bool isList;
        uint32_t code;    // its name "m<code>" (SetName)
        uint32_t bits;    // SetFloat32's
        uint32_t count;   // a list's items
        uint8_t items[kMorphNames + 1];
    } poolState[kPool];
    struct NodeState {    // the posed nodes: the owners (0, 1), the IK nodes (2-7), root_rot (8)
        int tag;          // GetTag: "t<tag>" (kTagIds), or none (-1)
        int bone;         // FindExtension's bone data (w.boneData), or none (-1)
        unsigned deltas;  // morph delta lists (0-3)
        bool base;        // a morph base list
        float pose[7];    // the local transform (the world one: translation + 1)
    } node[kPosed];
    Fake *walk[kWalk];    // the owner's tree walk after the owner itself
    unsigned walkCount;
    int32_t ticks;        // the timer's
};
World w;

template <class T> T *As(sgfx::TagFace &face) { return reinterpret_cast<T *>(&face); }
cIChoreoRequest *FaceOf(Request &r) { return As<cIChoreoRequest>(r.face); }
cIChoreoHandler *FaceOf(Handler &h) { return As<cIChoreoHandler>(h.face); }
cIChoreoQueueClient *FaceOf(Client &c) { return As<cIChoreoQueueClient>(c.face); }
cIChannelUberOutlet *FaceOf(Outlet &o) { return As<cIChannelUberOutlet>(o.face); }
ChoreoFace *FaceOf(Attached &a) { return As<ChoreoFace>(a.face); }

void Embed(sgfx::TagFace &face, Fake &faceFake, Fake &base, uint32_t tag)
{
    face.vbptr = face.vbtable;
    face.vbtable[0] = -4;
    face.vbtable[1] = int32_t(P(&base) - P(&face.vbptr));
    faceFake.Embed(&face);
    drawfx::AddRange(&face, sizeof(face), 0x7d000000 | (tag << 8));
}

// The plain behaviour type's event registry (0x1485f0), as tests/sg_anim_manager.cpp.
constexpr sgfx::RegistryStatics kExtensionRegistry{0x10c94f4, 0x10c94fc, 0x10c9510, 0x10c9518};
constexpr uint32_t kConnectionChanged = 0x5b51e806;
const uint32_t kEvents[] = {sgfx::kRegistryIds[0], sgfx::kRegistryIds[1], sgfx::kRegistryIds[2], 0x5678};

// The record GetEventAttribute copies for an unknown event (0x106a48c), patterned (as tests/sg_anim_manager.cpp).
struct MissingRecordScope {
    static constexpr uint32_t kAt = 0x106a48c;
    uint32_t saved[6];
    nGZEvent::cEventAttribute savedOurs = nGZEvent::behavior_mt::gMissingRecord;
    MissingRecordScope()
    {
        std::memcpy(saved, GameAddress<void>(kAt), sizeof saved);
        for (uint32_t i = 0; i < 6; ++i) {
            GameAddress<uint32_t>(kAt)[i] = 0x5ec0de00 + i;
            reinterpret_cast<uint32_t *>(&nGZEvent::behavior_mt::gMissingRecord)[i] = 0x5ec0de00 + i;
        }
    }
    ~MissingRecordScope()
    {
        std::memcpy(GameAddress<void>(kAt), saved, sizeof saved);
        nGZEvent::behavior_mt::gMissingRecord = savedOurs;
    }
};

// ---- handlers ----
uint32_t Nothing(Fake &, const uint32_t *) { return 0; } // a slot 0-2 that is not QueryInterface / AddRef / Release

Request &RequestOf(Fake &f) { return w.request[f.id - 1300]; }
uint32_t RequestUpdate(Fake &self, const uint32_t *) { return self.value[0] = self.value[4], 0; }
uint32_t RequestShift(Fake &self, const uint32_t *a) { return self.value[2] += a[0], 0; }
uint32_t RequestSetNode(Fake &self, const uint32_t *a) { return self.value[5] = a[0], 0; }
uint32_t RequestCancel(Fake &self, const uint32_t *) { return self.value[1] = 1, 0; }
uint32_t RequestCancelled(Fake &self, const uint32_t *) { return self.value[1]; }
uint32_t RequestStartTick(Fake &self, const uint32_t *) { return self.value[2]; }
uint32_t RequestDone(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t RequestTransform(Fake &self, const uint32_t *) { return P(RequestOf(self).t54); }
uint32_t RequestObject(Fake &self, const uint32_t *)
{
    return self.value[3] ? P(&w.objNode[self.value[3] - 1]) : 0;
}

// A handler's Update adds the first request not yet in the queue, as many times as its script says.
uint32_t HandlerUpdate(Fake &self, const uint32_t *)
{
    for (; self.value[2]; --self.value[2]) {
        Request *add = nullptr;
        for (Request &r : w.request)
            if (gQueue->IndexOfRequest(FaceOf(r)) == -1) {
                add = &r;
                break;
            }
        if (!add) break;
        gQueue->AddRequest(FaceOf(*add));
    }
    return 0;
}
uint32_t HandlerSetOwner(Fake &self, const uint32_t *a) { return self.value[0] = a[0], 0; }
uint32_t HandlerKind(Fake &self, const uint32_t *) { return self.value[1]; }
// The handler's cIGZUnknown: cIChoreoHandlerIK (an IK handler only) and cIChoreoHandler answered, counted.
uint32_t HandlerQuery(Fake &self, const uint32_t *a)
{
    Handler &h = w.handler[self.id - 440];
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    if (a[0] == cIChoreoHandlerIK::kIid && h.faceFake.value[3]) {
        ++self.refs;
        *out = &h.ik;
        return 1;
    }
    if (a[0] == cIChoreoHandler::kIid) {
        ++self.refs;
        *out = &h.face;
        return 1;
    }
    return 0;
}

uint32_t OutletExtension(Fake &self, const uint32_t *) { return P(&w.outlet[self.id - 1600].ext); }
uint32_t OutletSetTag(Fake &self, const uint32_t *a) { return self.value[3] = a[0], 0; }
template <unsigned Word> uint32_t ValueOf(Fake &self, const uint32_t *) { return self.value[Word]; }

uint32_t ManagerActivate(Fake &self, const uint32_t *a) { return self.value[a[1] & 1] = 1, 0; }
uint32_t ManagerDeactivate(Fake &self, const uint32_t *a) { return self.value[a[1] & 1] = 0, 0; }
uint32_t ManagerIndexOfActive(Fake &self, const uint32_t *a) { return self.value[a[1] & 1] ? 0 : 0xffffffffu; }

constexpr float kFloats[] = {0.0f, 1.0f, -1.0f, 0.5f, 2.0f, -0.25f};
const int32_t kTicks[] = {0, 1, -1, 5, 0x7fffffff};

// ---- the morph list and its items: pool fakes, as cDataListItem's bodies (a list holds a count on each item) ----
World::PoolEntry &EntryOf(Fake &f) { return w.poolState[f.id - 200]; }
unsigned CodeOf(const char *name)
{
    unsigned code = 0;
    return name && std::sscanf(name, "m%u", &code) == 1 ? code : 0xffffffffu;
}
uint32_t ItemSetName(Fake &self, const uint32_t *a)
{
    return EntryOf(self).code = CodeOf(reinterpret_cast<const char *>(uintptr_t(a[0]))), 0;
}
uint32_t ItemSetFloat(Fake &self, const uint32_t *a) { return EntryOf(self).bits = a[0], 0; }
uint32_t ItemGetFloat(Fake &self, const uint32_t *) { return EntryOf(self).bits; }
uint32_t ItemMakeList(Fake &self, const uint32_t *) { return EntryOf(self).isList = true, 0; }
uint32_t ListAdd(Fake &self, const uint32_t *a)
{
    World::PoolEntry &e = EntryOf(self);
    Fake &item = *reinterpret_cast<Fake *>(uintptr_t(a[0]));
    if (e.count == kMorphNames + 1) {
        drawfx::gErrors.emplace_back("morph list full");
        return 0;
    }
    ++item.refs;
    e.items[e.count] = uint8_t(item.id - 200);
    return e.count++;
}
uint32_t ListGetItem(Fake &self, const uint32_t *a)
{
    const World::PoolEntry &e = EntryOf(self);
    return a[0] < e.count ? P(&w.pool[e.items[a[0]]]) : 0;
}
uint32_t ListFind(Fake &self, const uint32_t *a)
{
    const World::PoolEntry &e = EntryOf(self);
    const unsigned code = CodeOf(reinterpret_cast<const char *>(uintptr_t(a[0])));
    for (uint32_t i = 0; i < e.count; ++i)
        if (w.poolState[e.items[i]].code == code) return i;
    return 0xffffffffu;
}
uint32_t ListRemoveAt(Fake &self, const uint32_t *a)
{
    World::PoolEntry &e = EntryOf(self);
    if (a[0] < e.count) {
        --w.pool[e.items[a[0]]].refs;
        for (uint32_t i = a[0]; i + 1 < e.count; ++i) e.items[i] = e.items[i + 1];
        --e.count;
    }
    return 0;
}
uint32_t ListCount(Fake &self, const uint32_t *) { return EntryOf(self).count; }
// Release: the last one frees the list's items.
uint32_t PoolRelease(Fake &self, const uint32_t *)
{
    if (--self.refs == 1000) {
        World::PoolEntry &e = EntryOf(self);
        for (uint32_t i = 0; i < e.count; ++i) --w.pool[e.items[i]].refs;
        e.count = 0;
    }
    return uint32_t(self.refs);
}
// GetClassObject(class, iid, out): a free pool fake, counted, as a new cDataListItem.
uint32_t FrameworkClassObject(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < kPool; ++i)
        if (w.pool[i].refs == 1000) {
            w.poolState[i] = {};
            w.poolState[i].code = 0xffffffffu;
            ++w.pool[i].refs;
            *reinterpret_cast<void **>(uintptr_t(a[2])) = &w.pool[i];
            return 1;
        }
    drawfx::gErrors.emplace_back("morph pool exhausted");
    return 0;
}
void *__cdecl StandFramework() { return &w.framework; }

// ---- the posed nodes ----
// The tags the nodes answer, and the CRC NameCrc gives each: the skeleton, the head transform's, both vector sets and
// the turned target, then two others.
const char *const kTagNames[] = {"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "t10", "t11"};
constexpr uint32_t kTagIds[] = {0xe6e97a71, 0x42cd1793, 0x28f99d36, 0x2c388081, 0x217ba658, 0xe446cac7,
                                0xe087d770, 0xedc4f1a9, 0x1a9f50fd, 0xedb8021a, 1,          2};
constexpr unsigned kTags = 12;
// The ids the lookups and SetIKTargetWord ask: every tag's, one no tag has, and -1.
constexpr int32_t kIKIds[] = {int32_t(kTagIds[0]), int32_t(kTagIds[1]), int32_t(kTagIds[2]), int32_t(kTagIds[3]),
                              int32_t(kTagIds[4]), int32_t(kTagIds[5]), int32_t(kTagIds[6]), int32_t(kTagIds[7]),
                              int32_t(kTagIds[8]), int32_t(kTagIds[9]), 1, 2, 3, -1};
constexpr unsigned kIKIdCount = 14;
uint32_t StandNameCrc(const char *name)
{
    sgfx::NoteText("name crc", name);
    unsigned k = 0;
    return name && std::sscanf(name, "t%u", &k) == 1 && k < kTags ? kTagIds[k] : 0xdead0000u;
}

int PosedIndex(const Fake &f)
{
    if (f.id == 100 || f.id == 101) return int(f.id - 100);
    if (f.id >= 130 && f.id < 130 + kIKNodes) return int(f.id - 128);
    return f.id == 140 ? 8 : -1;
}
World::NodeState &StateOf(Fake &f) { return w.node[PosedIndex(f)]; }
uint32_t NodeTag(Fake &self, const uint32_t *)
{
    const int tag = StateOf(self).tag;
    return tag < 0 ? 0 : P(kTagNames[tag]);
}
uint32_t NodeLocal(Fake &self, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), StateOf(self).pose, 7 * sizeof(float));
    return a[0];
}
uint32_t NodeWorld(Fake &self, const uint32_t *a)
{
    float *const out = reinterpret_cast<float *>(uintptr_t(a[0]));
    std::memcpy(out, StateOf(self).pose, 7 * sizeof(float));
    for (unsigned i = 0; i < 3; ++i) out[i] += 1.0f;
    return a[0];
}
uint32_t NodeSetTransform(Fake &self, const uint32_t *a)
{
    std::memcpy(StateOf(self).pose, reinterpret_cast<const void *>(uintptr_t(a[0])), 7 * sizeof(float));
    return 0;
}
uint32_t NodeSetTranslation(Fake &self, const uint32_t *a)
{
    std::memcpy(StateOf(self).pose, reinterpret_cast<const void *>(uintptr_t(a[0])), 3 * sizeof(float));
    return 0;
}
uint32_t NodeSetRotation(Fake &self, const uint32_t *a)
{
    float *const pose = StateOf(self).pose;
    std::memcpy(pose + 3, reinterpret_cast<const void *>(uintptr_t(a[0])), 4 * sizeof(float));
    // Each rotation written is recorded as it lands: a later op (a redraw, PlaceSkeletonAt) may overwrite the pose
    // before the next dump.
    drawfx::Note("set rotation", {self.id, std::bit_cast<uint32_t>(pose[3]), std::bit_cast<uint32_t>(pose[4]),
                                  std::bit_cast<uint32_t>(pose[5]), std::bit_cast<uint32_t>(pose[6])});
    return 0;
}
uint32_t NodeSetParts(Fake &self, const uint32_t *a)
{
    NodeSetTranslation(self, a);
    return NodeSetRotation(self, a + 1);
}
// FindExtension: the bone data extension when the node has one, otherwise the node's list (sgfx's).
uint32_t NodeFindBone(Fake &self, const uint32_t *a)
{
    const int bone = StateOf(self).bone;
    if (a[0] == cIBoneDataExtension::kIid && bone >= 0 && !a[2]) {
        ++w.boneData[bone].base.refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &w.boneData[bone].face;
        return 1;
    }
    return sgfx::detail::NodeFind(self, a);
}
// MakeIterator44(out, 0, 0): the walk's cursor, begin and end (each counted): the owner, then w.walk.
uint32_t NodeIterate(Fake &self, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < 3; ++i) {
        ++w.iter[i].refs;
        w.iter[i].value[0] = i == 2 ? 1 + w.walkCount : 0;
        w.iter[i].value[1] = P(&self);
        out[i] = P(&w.iter[i]);
    }
    return a[0];
}
uint32_t IterEqual(Fake &self, const uint32_t *a)
{
    return self.value[0] == reinterpret_cast<const Fake *>(uintptr_t(a[0]))->value[0];
}
uint32_t IterGet(Fake &self, const uint32_t *)
{
    const uint32_t at = self.value[0];
    return at == 0 ? self.value[1] : at <= w.walkCount ? P(w.walk[at - 1]) : 0;
}
uint32_t IterNext(Fake &self, const uint32_t *) { return ++self.value[0], 0; }

// ---- the morph data lists (FindDataList's answers) ----
const char *const kMorphNamesText[] = {"m0", "m1", "m2", "m3", "m4", "m5", "m6", "m7", "m8", "m9"};
// Rotations drawn on purpose: unit, its negation (w at -1: no angle), a turn, a half turn (w 0), an unnormalised one
// with w past 1, w just under 1 and just over -1, and w under -1.
constexpr float kQuats[][4] = {{0, 0, 0, 1.0f},     {0, 0, 0, -1.0f},           {0.6f, 0, 0, 0.8f},
                               {0, 0, 1.0f, 0},     {0.1f, 0.2f, 0.3f, 2.0f},   {0, 0, 0.0003f, 0.99999994f},
                               {0, 0, 1.0f, -0.99999994f}, {0.5f, -0.5f, 0.5f, -1.5f}};
constexpr unsigned kQuatDraws = 8;
uint32_t MorphString(Fake &self, const uint32_t *a)
{
    if (!(self.value[0] & 1)) return 0;
    void *const out = reinterpret_cast<void *>(uintptr_t(a[1]));
    using FromCharFn = uint32_t(__thiscall *)(void *, const char *);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(out))[4])(out, kMorphNamesText[self.value[1] % 10]);
    return 1;
}
uint32_t MorphVector(Fake &self, const uint32_t *a)
{
    if (!(self.value[0] & 2)) return 0;
    float *const out = reinterpret_cast<float *>(uintptr_t(a[1]));
    for (unsigned i = 0; i < 3; ++i) out[i] = kFloats[(self.value[2] >> (3 * i)) % 6];
    return 1;
}
uint32_t MorphQuat(Fake &self, const uint32_t *a)
{
    if (!(self.value[0] & 4)) return 0;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), kQuats[self.value[3] % kQuatDraws], 4 * sizeof(float));
    return 1;
}
cIDataListExtension *StandFindDataList(cICompositionTreeNode *node, const char *name, cIDataListExtension *after)
{
    sgfx::NoteText("find data list", name);
    drawfx::Note("find data list in", {drawfx::Norm(P(node)), drawfx::Norm(P(after))});
    Fake *const f = reinterpret_cast<Fake *>(node);
    const int n = PosedIndex(*f);
    if (n < 0) return nullptr;
    const World::NodeState &s = w.node[n];
    Fake *found = nullptr;
    if (_stricmp(name, "IKTargetMorphDelta") == 0) {
        unsigned next = 0;
        if (after) {
            while (next < s.deltas && &w.morphList[n][next] != reinterpret_cast<Fake *>(after)) ++next;
            ++next;
        }
        if (next < s.deltas) found = &w.morphList[n][next];
    } else if (_stricmp(name, "IKTargetMorphBase") == 0 && !after && s.base) {
        found = &w.morphList[n][3];
    }
    return reinterpret_cast<cIDataListExtension *>(found);
}

uint32_t ManagerTimer(Fake &, const uint32_t *) { return P(&w.timer); }
uint32_t TimerTicks(Fake &, const uint32_t *) { return uint32_t(w.ticks); }
uint32_t RequestAnimation(Fake &self, const uint32_t *) { return self.value[6] ? P(&w.resource) : 0; }

// RemoveExtension(extension), as cObjectGraphNodeImpl::RemoveExtension (tests/sg_anim_manager.cpp's).
uint32_t NodeRemoveExtension(Fake &, const uint32_t *a)
{
    void *const ext = reinterpret_cast<void *>(uintptr_t(a[0]));
    void **const vt = *static_cast<void ***>(ext);
    using CountFn = uint32_t(__thiscall *)(void *);
    using SetOwnerFn = void *(__thiscall *)(void *, void *);
    reinterpret_cast<CountFn>(vt[1])(ext);
    reinterpret_cast<SetOwnerFn>(vt[21])(ext, nullptr);
    reinterpret_cast<CountFn>(vt[2])(ext);
    return 0;
}

// ---- the stand-ins ----
cITransformNode *StandFindNodeByName(const char *name, cICompositionTreeNode *node, int32_t skipFlag)
{
    sgfx::NoteText("find node", name);
    drawfx::Note("find node in", {drawfx::Norm(P(node)), uint32_t(skipFlag)});
    return w.findRoot ? reinterpret_cast<cITransformNode *>(&w.rootRot) : nullptr;
}
void StandShowPlaying(cICompositionTreeNode *node, void *display)
{
    sgfx::NoteText("show playing", static_cast<const char *>(display));
    drawfx::Note("show playing on", drawfx::Norm(P(node)));
}
void StandRemoveBillboard(cICompositionTreeNode *node, const char *name)
{
    sgfx::NoteText("remove billboard", name);
    drawfx::Note("remove billboard on", drawfx::Norm(P(node)));
}
void StandMakeBillboard(cICompositionTreeNode *node, const float *translation, const char *name, uint32_t width,
                        uint32_t height, const float *colour, uint32_t fontSize)
{
    sgfx::NoteText("make billboard", name);
    drawfx::Note("make billboard on", {drawfx::Norm(P(node)), width, height, fontSize});
    drawfx::Note("billboard at", {std::bit_cast<uint32_t>(translation[0]), std::bit_cast<uint32_t>(translation[1]),
                                  std::bit_cast<uint32_t>(translation[2])});
    drawfx::Note("billboard colour", {std::bit_cast<uint32_t>(colour[0]), std::bit_cast<uint32_t>(colour[1]),
                                      std::bit_cast<uint32_t>(colour[2]), std::bit_cast<uint32_t>(colour[3])});
}

// ---- the world ----

void SetTransformFloats(float *t, uint32_t draw)
{
    for (unsigned i = 0; i < 3; ++i) t[i] = kFloats[(draw >> (3 * i)) % 6];
    switch ((draw >> 12) % 3) { // unit, a quarter turn about z, an unnormalised one
    case 0: t[3] = t[4] = t[5] = 0.0f, t[6] = 1.0f; break;
    case 1: t[3] = t[4] = 0.0f, t[5] = 0.6f, t[6] = 0.8f; break;
    default: t[3] = 0.5f, t[4] = -0.5f, t[5] = 1.0f, t[6] = 2.0f; break;
    }
}

// A posed node: a transform node with its tag, bone data and transforms from w.node (and its morph lists).
void MakePosed(Fake &node, uint32_t id)
{
    sgfx::MakeNode<sgfx::kTransformNode>(node, id);
    node.AddFace(cITransformNode::kIid, node);
    node.On(24, &NodeFindBone);
    node.On(26, &NodeTag);
    node.On(53, &NodeLocal);
    node.On(54, &NodeWorld);
    node.On(62, &NodeSetParts);
    node.On(63, &NodeSetTransform);
    node.On(64, &NodeSetTranslation);
    node.On(65, &NodeSetRotation);
}

// The posed nodes' tags, bone data, morph lists and transforms, the owner's tree walk, which requests have an
// animation and the timer's ticks.
void DrawNodes(std::mt19937 &rng)
{
    for (unsigned n = 0; n < kPosed; ++n) {
        World::NodeState &s = w.node[n];
        // Tags 0 (the skeleton) and 9 (the turned target) drawn more often, so PlaceSkeletonAt has a skeleton to move.
        s.tag = rng() % 4 == 0 ? -1 : rng() % 3 == 0 ? (rng() % 2 ? 0 : 9) : int(rng() % kTags);
        s.bone = rng() % 3 == 0 ? -1 : int(rng() % kIKObjects);
        s.deltas = rng() % 4;
        s.base = rng() % 3 != 0;
        SetTransformFloats(s.pose, rng());
        for (Fake &list : w.morphList[n]) {
            list.value[0] = rng() % 8;
            list.value[1] = rng() % 10;
            list.value[2] = rng();
            // w at -1 (no angle) drawn more often: it is the guard's edge, reached only with a weight and a base.
            list.value[3] = rng() % 3 == 0 ? 1u : uint32_t(rng() % kQuatDraws);
        }
    }
    w.walkCount = rng() % (kWalk + 1);
    for (unsigned i = 0; i < w.walkCount; ++i) {
        const unsigned k = rng() % 10;
        w.walk[i] = k < 7 ? &w.ikNode[rng() % kIKNodes] : k == 7 ? &w.rootRot : k == 8 ? &w.objNode[0] : &w.owner2;
    }
    for (Request &r : w.request) r.faceFake.value[6] = rng() % 2;
    w.ticks = rng() % 3 ? kTicks[rng() % 5] : int32_t(rng());
}

void MakeOwner(Fake &node, Fake &ref, uint32_t id, uint32_t refId)
{
    MakePosed(node, id);
    node.On(23, &NodeRemoveExtension);
    node.On(44, &NodeIterate);
    ref.Reset<sgfx::kReferent>(refId);
    ref.Returns(6, 0x600u + id + w.seed);
    sgfx::SetWord(node, sgfx::kReferentWord, &ref);
}

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    w.seed = seed;
    w.findRoot = seed % 4 != 0;
    w.text.Reset<kText>(330);
    w.text.On(4, &TextFromChar);
    sgfx::gReader.Reset();
    sgfx::gWriter.Reset();
    MakeOwner(w.owner, w.ownerRef, 100, 310);
    MakeOwner(w.owner2, w.owner2Ref, 101, 311);
    for (unsigned i = 0; i < kIKNodes; ++i) MakePosed(w.ikNode[i], 130 + i);
    MakePosed(w.rootRot, 140);
    for (unsigned i = 0; i < 2; ++i) sgfx::MakeNode(w.objNode[i], 150 + i);
    for (unsigned i = 0; i < kIKObjects; ++i) {
        BoneData &b = w.boneData[i];
        b.base.Reset<sgfx::kUnknown>(160 + i);
        b.face.vt = nullptr;
        b.face.vbptr = b.face.vbtable;
        b.face.vbtable[0] = -4;
        b.face.vbtable[1] = int32_t(P(&b.base) - P(&b.face.vbptr));
        drawfx::AddRange(&b.face, sizeof(b.face), 0x7d000000 | ((1760 + i) << 8));
    }
    for (unsigned i = 0; i < kPool; ++i) {
        Fake &p = w.pool[i];
        p.Reset<kDataList>(200 + i);
        p.On(2, &PoolRelease);
        p.On(4, &ItemSetName);
        p.On(16, &ItemSetFloat);
        p.On(17, &ItemGetFloat);
        p.On(28, &ItemMakeList);
        p.On(29, &ListGetItem);
        p.On(32, &ListFind);
        p.On(33, &ListAdd);
        p.On(34, &ListRemoveAt);
        p.On(36, &ListCount);
        w.poolState[i] = {};
    }
    w.framework.Reset<kFramework>(170);
    w.framework.On(3, &FrameworkClassObject);
    for (unsigned i = 0; i < 3; ++i) {
        w.iter[i].Reset<kIter>(230 + i);
        w.iter[i].On(4, &IterEqual);
        w.iter[i].On(5, &IterGet);
        w.iter[i].On(6, &IterNext);
    }
    for (unsigned n = 0; n < kPosed; ++n)
        for (unsigned k = 0; k < 4; ++k) {
            Fake &l = w.morphList[n][k];
            l.Reset<kMorphList>(240 + 4 * n + k);
            l.On(17, &MorphVector);
            l.On(18, &MorphString);
            l.On(19, &MorphQuat);
        }
    w.timer.Reset<kTimer>(171);
    w.timer.On(11, &TimerTicks);
    w.resourceBase.Reset<kResource>(172);
    w.resourceBase.Returns(17, P("anim"));
    w.resource.vt = nullptr;
    w.resource.vbptr = w.resource.vbtable;
    w.resource.vbtable[0] = -4;
    w.resource.vbtable[1] = int32_t(P(&w.resourceBase) - P(&w.resource.vbptr));
    drawfx::AddRange(&w.resource, sizeof(w.resource), 0x7d000000 | (1720u << 8));
    w.manager.Reset<kManager>(180);
    w.manager.On(14, &ManagerTimer);
    w.manager.On(10, &ManagerActivate);
    w.manager.On(11, &ManagerDeactivate);
    w.manager.On(17, &ManagerIndexOfActive);
    sgfx::MakeNode(w.outletNode, 190);
    w.outletNode.On(23, &NodeRemoveExtension);
    for (unsigned i = 0; i < 3; ++i) sgfx::MakeExtension(w.next[i], 320 + i);
    sgfx::MakeListener(w.listener[0], 500, true);
    sgfx::MakeListener(w.listener[1], 501, seed % 2 != 0);

    for (unsigned i = 0; i < kRequests; ++i) {
        Request &r = w.request[i];
        r.base.Reset<sgfx::kUnknown>(400 + i);
        r.faceFake.Reset<kRequest>(1300 + i);
        Embed(r.face, r.faceFake, r.base, 1300 + i);
        r.faceFake.On(2, &RequestUpdate);
        r.faceFake.On(4, &RequestShift);
        r.faceFake.On(5, &RequestSetNode);
        r.faceFake.On(6, &RequestCancel);
        r.faceFake.On(29, &RequestCancelled);
        r.faceFake.On(34, &RequestAnimation);
        r.faceFake.On(35, &RequestStartTick);
        r.faceFake.On(51, &RequestTransform);
        r.faceFake.On(52, &RequestObject);
        r.faceFake.On(60, &RequestDone);
        r.faceFake.value[2] = (seed + i) % 3;
        r.faceFake.value[3] = (seed + i) % 3;
        r.faceFake.value[4] = (seed + i) % 2;
        SetTransformFloats(r.t54, seed * 7919u + i * 104729u);
    }
    for (unsigned i = 0; i < kHandlers; ++i) {
        Handler &h = w.handler[i];
        h.base.Reset<sgfx::kUnknown>(440 + i);
        h.base.On(0, &HandlerQuery);
        h.faceFake.Reset<kHandler>(1400 + i);
        Embed(h.face, h.faceFake, h.base, 1400 + i);
        h.faceFake.On(0, &HandlerUpdate);
        h.faceFake.On(1, &Nothing);
        h.faceFake.On(2, &HandlerSetOwner);
        h.faceFake.On(15, &HandlerKind);
        h.faceFake.value[1] = (seed + i) % 3;
        h.faceFake.value[3] = i == 0 || (seed + i) % 4 == 0;
        h.ikFake.Reset<kHandlerIK>(1450 + i);
        h.ik.vbptr = h.ik.vbtable;
        h.ik.vbtable[0] = -4;
        h.ik.vbtable[1] = int32_t(P(&h.base) - P(&h.ik.vbptr));
        h.ik.vbtable[2] = int32_t(P(&h.face) - P(&h.ik.vbptr));
        h.ikFake.Embed(&h.ik);
        h.ikFake.On(0, &Nothing);
        drawfx::AddRange(&h.ik, sizeof(h.ik), 0x7d000000 | ((1450 + i) << 8));
    }
    for (unsigned i = 0; i < kClients; ++i) {
        Client &c = w.client[i];
        c.base.Reset<sgfx::kUnknown>(460 + i);
        c.faceFake.Reset<kClient>(1500 + i);
        Embed(c.face, c.faceFake, c.base, 1500 + i);
        c.faceFake.On(2, &Nothing);
    }
    for (unsigned i = 0; i < kOutlets; ++i) {
        Outlet &o = w.outlet[i];
        o.base.Reset<sgfx::kUnknown>(470 + i);
        o.faceFake.Reset<kOutlet>(1600 + i);
        Embed(o.face, o.faceFake, o.base, 1600 + i);
        o.faceFake.On(0, &OutletExtension);
        o.faceFake.On(1, &OutletExtension);
        o.faceFake.On(2, &Nothing);
        o.faceFake.On(3, &OutletSetTag);
        o.faceFake.On(19, &ValueOf<0>);
        o.faceFake.On(20, &ValueOf<1>);
        o.faceFake.On(22, &ValueOf<2>);
        o.faceFake.value[0] = (seed + i) % 3;
        o.faceFake.value[2] = (seed + i) % 4;
        sgfx::MakeExtension(o.ext, 480 + i);
        o.ext.value[sgfx::kExtOwnerWord] = (seed + i) % 2 ? P(&w.outletNode) : 0;
    }
    for (unsigned i = 0; i < kAttached; ++i) {
        Attached &a = w.attached[i];
        a.base.Reset<sgfx::kUnknown>(490 + i);
        a.face.vt = nullptr;
        a.face.vbptr = a.face.vbtable;
        a.face.vbtable[0] = -4;
        a.face.vbtable[1] = int32_t(P(&a.base) - P(&a.face.vbptr));
        drawfx::AddRange(&a.face, sizeof(a.face), 0x7d000000 | ((1700 + i) << 8));
    }
    w.manager2.Drop(); // the other side's
    w.manager2.Use(cells, cExtensionBehaviorTraits::kEventManagerCell);
    std::mt19937 rng(seed);
    DrawNodes(rng);
}

void NoteFake(const Fake &f) { drawfx::Note("fake", {f.id, uint32_t(f.refs)}); }

void NoteWorld()
{
    for (const Fake &e : w.next) NoteFake(e);
    for (const Fake &l : w.listener) NoteFake(l);
    NoteFake(w.owner), NoteFake(w.owner2), NoteFake(w.rootRot), NoteFake(w.outletNode);
    for (const Fake &n : w.ikNode) NoteFake(n);
    for (const Fake &n : w.objNode) NoteFake(n);
    for (const BoneData &b : w.boneData) NoteFake(b.base);
    for (unsigned i = 0; i < kPool; ++i) {
        const World::PoolEntry &e = w.poolState[i];
        drawfx::Note("pool", {w.pool[i].id, uint32_t(w.pool[i].refs), uint32_t(e.isList), e.code, e.bits, e.count});
        uint32_t items[kMorphNames + 1] = {};
        for (unsigned k = 0; k < e.count; ++k) items[k] = e.items[k];
        drawfx::Note("pool items", {items[0], items[1], items[2], items[3], items[4], items[5], items[6], items[7], items[8]});
    }
    for (const Fake &i : w.iter) drawfx::Note("iter", {i.id, uint32_t(i.refs), i.value[0], drawfx::Norm(i.value[1])});
    NoteFake(w.framework), NoteFake(w.timer), NoteFake(w.resourceBase);
    for (const World::NodeState &s : w.node) {
        uint32_t c[7];
        std::memcpy(c, s.pose, sizeof c);
        drawfx::Note("pose", {c[0], c[1], c[2], c[3], c[4], c[5], c[6]});
    }
    drawfx::Note("manager lists", {w.manager.value[0], w.manager.value[1]});
    for (const Request &r : w.request)
        drawfx::Note("request", {r.base.id, uint32_t(r.base.refs), r.faceFake.value[0], r.faceFake.value[1],
                                 r.faceFake.value[2], drawfx::Norm(r.faceFake.value[5])});
    for (const Handler &h : w.handler)
        drawfx::Note("handler", {h.base.id, uint32_t(h.base.refs), drawfx::Norm(h.faceFake.value[0]), h.faceFake.value[2]});
    for (const Client &c : w.client) NoteFake(c.base);
    for (const Outlet &o : w.outlet)
        drawfx::Note("outlet", {o.base.id, uint32_t(o.base.refs), drawfx::Norm(o.faceFake.value[3]), uint32_t(o.ext.refs),
                                drawfx::Norm(o.ext.value[sgfx::kExtOwnerWord])});
    for (const Attached &a : w.attached) NoteFake(a.base);
    sgfx::gReader.NoteNames();
}

// ---- the queue ----
struct Queue {
    cIExtension *base = nullptr;
    cIChoreoQueue *q = nullptr;
    cIGZPersistSerializableReferent *referent = nullptr;
    cChoreoQueue *object = nullptr; // the side's object, through our layout (the seeding only)
    bool original = false;
};

// The hook bodies, called the way the image's vtordisp thunks call them (this = the face at its place in a complete
// cChoreoQueue): the image's body on the original side, our adapter on ours. Only for the plain queue: a derived
// class's thunk adjusts this first, which a direct call would skip.
template <class Fn> Fn HookBody(const Queue &e, uint32_t rva, Fn ours)
{
    return e.original ? gCtx->Original<Fn>(rva) : ours;
}
bool ThroughHookBody(std::mt19937 &rng) { return gClass == &kChoreoQueueClass && rng() % 3 == 0; }
using HookQueryFn = bool(__fastcall *)(void *, void *, uint32_t, void **);
using HookKindOfFn = bool(__fastcall *)(void *, void *, uint32_t);
using HookSetScaleFn = void(__fastcall *)(void *, void *, float);

Queue Make(bool original)
{
    Queue m;
    m.original = original;
    cIGZUnknown *const made = original ? gCtx->Original<FactoryFn>(gClass->factory)() : gClass->create();
    m.base = static_cast<cIExtension *>(made);
    drawfx::Note("class id", original ? gCtx->Original<ClassIdFn>(gClass->classIdBody)(nullptr, nullptr)
                                      : gClass->classId(nullptr, nullptr));
    m.object = reinterpret_cast<cChoreoQueue *>(reinterpret_cast<uint8_t *>(m.base) - gClass->extensionOffset);
    drawfx::AddRange(m.object, gClass->size, kObjectTag);
    drawfx::Note("first count", m.base->AddRef());
    void *face = nullptr;
    drawfx::Note("query queue face", {uint8_t(m.base->QueryInterface(cIChoreoQueue::kIid, &face)), drawfx::Norm(P(face))});
    m.q = static_cast<cIChoreoQueue *>(face);
    m.referent = m.base->GetPersistReferent();
    drawfx::Note("referent", drawfx::Norm(P(m.referent)));
    drawfx::Note("query null out", {uint8_t(m.base->QueryInterface(cIChoreoQueue::kIid, nullptr)),
                                    uint8_t(m.q->QueryInterface(cIChoreoQueue::kIid, nullptr)),
                                    uint8_t(m.referent->QueryInterface(cIChoreoQueue::kIid, nullptr))});
    gQueue = m.q;
    return m;
}

// The owner and next cleared, then every reference the test holds dropped (the last destroys the queue: Stop(true)).
void Drop(const Queue &m)
{
    if (m.base->GetNext()) m.base->SetNext(nullptr);
    drawfx::Note("face release", m.q->Release());
    drawfx::Note("last release", m.base->Release());
    gQueue = nullptr;
}

// ---- the dump ----
void NoteWords(const char *label, const void *p, unsigned n)
{
    const uint32_t *const words = static_cast<const uint32_t *>(p);
    uint32_t c[8] = {};
    for (unsigned i = 0; i < n && i < 8; ++i) c[i] = words[i];
    drawfx::Note(label, {c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7]});
}

void Dump(const Queue &m)
{
    cIChoreoQueue *const q = m.q;
    const int32_t attached = q->AttachedCount();
    drawfx::Note("attached", uint32_t(attached));
    for (int32_t i = 0; i < attached; ++i)
        drawfx::Note("attached at", {drawfx::Norm(P(q->AttachedAt(i))), drawfx::Norm(P(q->AttachedAtConst(i)))});
    const int32_t requests = q->RequestCount();
    drawfx::Note("requests", uint32_t(requests));
    for (int32_t i = 0; i < requests; ++i)
        drawfx::Note("request at", {drawfx::Norm(P(q->RequestAt(i))), drawfx::Norm(P(q->RequestAtConst(i)))});
    const int32_t handlers = q->HandlerCount();
    drawfx::Note("handlers", uint32_t(handlers));
    for (int32_t i = 0; i < handlers; ++i)
        drawfx::Note("handler at", {drawfx::Norm(P(q->HandlerAt(i))), drawfx::Norm(P(q->HandlerAtConst(i)))});
    const int32_t clients = q->ClientCount();
    drawfx::Note("clients", uint32_t(clients));
    for (int32_t i = 0; i < clients; ++i)
        drawfx::Note("client at", {drawfx::Norm(P(q->ClientAt(i))), drawfx::Norm(P(q->ClientAtConst(i)))});
    const int32_t queued = q->QueuedCount();
    drawfx::Note("queued", uint32_t(queued));
    for (int32_t i = 0; i < queued; ++i)
        drawfx::Note("queued at", {drawfx::Norm(P(q->QueuedAt(i))), drawfx::Norm(P(q->QueuedAtConst(i)))});
    drawfx::Note("raw", uint32_t(m.object->mRaw.size()));
    for (cIChannelUberOutlet *o : m.object->mRaw) drawfx::Note("raw at", drawfx::Norm(P(o)));
    const int32_t objects = q->IKObjectCount();
    drawfx::Note("ik objects", uint32_t(objects));
    for (int32_t i = 0; i < objects; ++i) drawfx::Note("ik object at", drawfx::Norm(P(q->IKObjectAt(i))));
    drawfx::Note("ik targets", {q->IKTargetCount(), uint8_t(q->HasNoIKTargets())});
    drawfx::Note("morphs", q->MorphCount());
    drawfx::Note("settings", {uint32_t(q->SkipFlag()), std::bit_cast<uint32_t>(q->Scale()), q->OutletMask(),
                              q->Billboard(), q->Enabled(), uint32_t(q->Tick()), q->LookAtClassId(), q->IKVectorCount()});
    drawfx::Note("manager", drawfx::Norm(P(q->GetManager())));
    drawfx::Note("skeleton", {uint8_t(q->HasSkeleton()), drawfx::Norm(P(q->Skeleton())), drawfx::Norm(P(q->RootRot()))});
    drawfx::Note("transforms at", {drawfx::Norm(P(q->LocalTransform())), drawfx::Norm(P(q->WorldTransform())),
                                   drawfx::Norm(P(q->HeadLocalTransform()))});
    NoteWords("local", q->LocalTransform(), 7);
    NoteWords("world", q->WorldTransform(), 7);
    NoteWords("head", q->HeadLocalTransform(), 7);
    for (int32_t i = 0; i < 4; ++i) {
        drawfx::Note("vector at", drawfx::Norm(P(q->VectorAt(i))));
        NoteWords("vector", q->VectorAt(i), 3);
    }
    NoteWorld();
}

// ---- the operations ----
const uint32_t kIids[] = {cIChoreoQueue::kIid, cIExtension::kIid, 0x5b0aaa74, 0xbb11a53e, 0x3b253dc7, 0xfb859324, 1,
                          cIAnimManager::kIid};

uint32_t Index(std::mt19937 &rng, int32_t count) { return rng() % uint32_t(count); }
int32_t AnyTick(std::mt19937 &rng) { return rng() % 3 ? kTicks[rng() % 5] : int32_t(rng() % 1000); }

void NoteIdRange(nGZEvent::cAttributeIDRange ids)
{
    unsigned steps = 0;
    while (steps < 20 && !ids.mCurrent->IsEqual(ids.mEnd)) {
        drawfx::Note("event id", ids.mCurrent->Get());
        ids.mCurrent->Next();
        ++steps;
    }
    drawfx::Note("event ids", steps);
    nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&ids));
}

// The IK lookups, outs pre-filled (a miss leaves the word, nulls the object).
void LookUp(cIChoreoQueue *q, unsigned which, int32_t id)
{
    auto *object = reinterpret_cast<nGZSceneGraph::cIBoneDataExtension *>(uintptr_t(0x5e5e0001));
    uint32_t word = 0x5e5e0002;
    cICompositionTreeNode *node = nullptr;
    switch (which) {
    case 0: node = q->IKTargetFull(id, &object, &word); break;
    case 1: node = q->IKTargetFullConst(id, &object, &word); break;
    case 2: node = q->IKTargetPair(id, &object); break;
    case 3: node = q->IKTargetPairConst(id, &object); break;
    case 4: node = q->IKTargetNode(id); break;
    default: node = q->IKTargetNodeConst(id); break;
    }
    drawfx::Note("look up", {which, uint32_t(id), drawfx::Norm(P(node)), drawfx::Norm(P(object)), word});
}

void Generic(const Queue &e, unsigned op, std::mt19937 &rng)
{
    switch (op) {
    case 0: { // QueryInterface through either face
        const uint32_t iid = kIids[rng() % 8];
        void *out = nullptr;
        const bool r = rng() % 2 ? e.base->QueryInterface(iid, rng() % 8 ? &out : nullptr)
                       : ThroughHookBody(rng)
                           ? HookBody<HookQueryFn>(e, 0x9d40a0, &nGZSceneDBAnim::cChoreoQueueAdapters::QueryInterface)(
                                 e.referent, nullptr, iid, rng() % 8 ? &out : nullptr)
                           : e.referent->QueryInterface(iid, rng() % 8 ? &out : nullptr);
        drawfx::Note("query", {iid, uint8_t(r), drawfx::Norm(P(out))});
        if (out && iid == cIChoreoQueue::kIid) // its own slots 0-2 are not IUnknown's: released through its virtual base
            static_cast<cIChoreoQueue *>(out)->Release();
        else if (out && iid != 0xfb859324)
            static_cast<cIGZUnknown *>(out)->Release();
        break;
    }
    case 1: {
        const uint32_t iid = rng() % 9 ? kIids[rng() % 8] : 0x12345678;
        const bool r = ThroughHookBody(rng)
                           ? HookBody<HookKindOfFn>(e, 0x9d54f0, &nGZSceneDBAnim::cChoreoQueueAdapters::IsKindOf)(
                                 e.base, nullptr, iid)
                           : e.base->IsKindOf(iid);
        drawfx::Note("kind of", {iid, uint8_t(r)});
        break;
    }
    case 2:
        sgfx::NoteText("type name", e.base->GetTypeName());
        drawfx::Note("persistent", uint8_t(e.base->IsPersistent()));
        break;
    case 3: e.base->GetDescription(reinterpret_cast<cIGZString *>(&w.text)); break;
    case 4: drawfx::Note("clone", drawfx::Norm(P(e.base->Clone()))); break;
    case 5: {
        cPersistTypeInfo info = e.referent->GetTypeInfo();
        sgfx::NoteTypeInfo("type info", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 6: e.referent->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake)); break;
    case 7: { // Read: nothing is read (the reader's queue left as it is)
        sgfx::gReader.versionCount = sgfx::gReader.versionAt = 0;
        sgfx::gReader.Version(rng() % 4).Version(3);
        e.referent->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake));
        drawfx::Note("read to", sgfx::gReader.versionAt);
        break;
    }
    case 8: { // the owner moved between the two nodes (never cleared: a narrowing, above)
        cIObjectGraphNode *owner = reinterpret_cast<cIObjectGraphNode *>(rng() % 3 ? &w.owner : &w.owner2);
        drawfx::Note("set owner", drawfx::Norm(P(e.base->SetOwner(owner))));
        drawfx::Note("owner", {drawfx::Norm(P(e.base->GetOwner())), drawfx::Norm(P(e.base->GetOwnerConst())),
                               drawfx::Norm(e.referent->GetOwnerInfo())});
        break;
    }
    case 9: {
        const unsigned k = rng() % 4;
        cIExtension *const next = k < 3 ? reinterpret_cast<cIExtension *>(&w.next[k]) : nullptr;
        const bool changes = next != e.base->GetNext();
        const uint32_t r = e.base->SetNext(next);
        drawfx::Note("set next", {uint32_t(changes), changes ? r : 0});
        drawfx::Note("next", {drawfx::Norm(P(e.base->GetNext())), drawfx::Norm(P(e.base->GetNextConst()))});
        break;
    }
    case 10: {
        cIGZUnknown *const listener = reinterpret_cast<cIGZUnknown *>(&w.listener[rng() % 2]);
        if (rng() % 2)
            e.base->Connect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        else
            e.base->Disconnect(kEvents[rng() % 4], listener, 0x500 + rng() % 2);
        break;
    }
    case 11:
        if (rng() % 2)
            e.base->NotifyListeners(kEvents[rng() % 4], rng(), nullptr);
        else
            drawfx::Note("asked", uint8_t(e.base->AskListeners(kEvents[rng() % 4], rng(), nullptr)));
        break;
    case 12:
        e.base->OnEvent(rng() % 2 ? kConnectionChanged : 0x1234, rng(), nullptr, AsPtr(rng()));
        drawfx::Note("active", {e.base->IsActive(), e.base->GetEventCount()});
        break;
    case 13: {
        const nGZEvent::cEventAttribute a = e.base->GetEventAttribute(kEvents[rng() % 4]);
        drawfx::Note("event attribute", {a.mId, drawfx::Norm(P(a.mName)), a.mCount, a.mTypeId, a.mKind, a.mDataSize});
        break;
    }
    case 14: NoteIdRange(e.base->GetEventIds()); break;
    case 15: drawfx::Note("on query", uint8_t(e.base->OnQuery(kEvents[rng() % 4], rng(), nullptr))); break;
    case 16:
        e.base->SetAttribute(rng(), rng(), AsPtr(rng()));
        e.base->GetAttribute(AsPtr(rng()), rng(), rng());
        break;
    case 17: {
        const uint32_t up = e.base->AddRef();
        drawfx::Note("counts", {up, e.base->Release()});
        break;
    }
    case 18: drawfx::Note("referent", drawfx::Norm(P(e.base->GetPersistReferent()))); break;
    default: {
        const uint32_t up = e.referent->AddRef();
        drawfx::Note("referent counts", {up, e.referent->Release()});
        break;
    }
    }
}

void Operate(const Queue &e, unsigned op, std::mt19937 &rng)
{
    cIChoreoQueue *const q = e.q;
    switch (op) {
    case 0:
        if (rng() % 3 == 0) q->Stop(rng() % 2 != 0);
        break;
    case 1:
    case 2:
    case 3: {
        for (Handler &h : w.handler) h.faceFake.value[2] = rng() % 4 ? 0 : 1 + rng() % 2;
        // Mostly C++ bools (every caller passes a bool); a quarter of the calls pass whole words instead, below.
        const int32_t ticks = AnyTick(rng);
        const int32_t list = rng() % 3 ? 0 : 1;
        if (rng() % 4 == 0) {
            // Through the table (slot 1) with whole argument words: both sides read only the low bytes, so 0x100 and
            // 0x201 are false and true however the higher bytes are set.
            // Four fixed words: false, true, false, true by the low byte. apply takes any of them; cancel mostly takes
            // kWords[(rng() % 2) * 2], 0 or 0x100 (both false), and a third of the time any word, so cancel is true
            // about 1 in 6 calls, as with the bools below.
            static const uint32_t kWords[] = {0, 1, 0x100, 0x201};
            using RawUpdate = void(__thiscall *)(cIChoreoQueue *, int32_t, int32_t, uint32_t, uint32_t, uint32_t);
            const RawUpdate update = (*reinterpret_cast<RawUpdate *const *>(q))[1];
            const uint32_t apply = kWords[rng() % 4], cancel = rng() % 3 ? kWords[rng() % 2 * 2] : kWords[rng() % 4];
            update(q, ticks, list, apply, cancel, rng());
            break;
        }
        const bool apply = rng() % 2 != 0, cancel = rng() % 3 ? false : rng() % 2 != 0;
        q->Update(ticks, list, apply, cancel, rng());
        break;
    }
    case 4: q->OnTimerWrap(rng() % 2 ? kTicks[rng() % 3] : int32_t(rng() % 201) - 100); break;
    case 5: q->SetManager(rng() % 4 ? reinterpret_cast<cIAnimManager *>(&w.manager) : nullptr); break;
    case 6: q->Attach(FaceOf(w.attached[rng() % kAttached])); break;
    case 7:
        if (const int32_t n = q->AttachedCount()) q->DetachAt(int32_t(Index(rng, n)));
        break;
    case 8: {
        ChoreoFace *const f = FaceOf(w.attached[rng() % kAttached]);
        drawfx::Note("index of attached", uint32_t(q->IndexOfAttached(f)));
        break;
    }
    case 9:
    case 10: {
        Request &r = w.request[rng() % kRequests];
        r.faceFake.value[3] = rng() % 3;
        q->AddRequest(FaceOf(r));
        break;
    }
    case 11:
        if (rng() % 3 == 0) q->DeactivateAll();
        break;
    case 12: q->RemoveCancelled(); break;
    case 13: q->CancelDone(); break;
    case 14: q->CancelAllButLatestDone(); break;
    case 15: { // a request's state: done, cancelled, its start tick (equal ticks often), done after Update
        Request &r = w.request[rng() % kRequests];
        r.faceFake.value[0] = rng() % 2;
        r.faceFake.value[1] = rng() % 4 == 0;
        r.faceFake.value[2] = uint32_t(rng() % 2 ? int32_t(rng() % 3) : kTicks[rng() % 5]);
        r.faceFake.value[4] = rng() % 2;
        break;
    }
    case 16: {
        Handler &h = w.handler[rng() % kHandlers];
        const uint32_t kinds[] = {0, 1, 1, 2, 0x80000000u};
        h.faceFake.value[1] = kinds[rng() % 5];
        q->AddHandler(FaceOf(h));
        break;
    }
    case 17:
        if (const int32_t n = q->HandlerCount()) q->RemoveHandlerAt(int32_t(Index(rng, n)));
        break;
    case 18: {
        Handler &h = w.handler[rng() % kHandlers];
        h.faceFake.value[3] = rng() % 2;
        drawfx::Note("index of handler", uint32_t(q->IndexOfHandler(FaceOf(h))));
        break;
    }
    case 19: q->AddClient(FaceOf(w.client[rng() % kClients])); break;
    case 20:
        if (const int32_t n = q->ClientCount()) q->RemoveClientAt(int32_t(Index(rng, n)));
        break;
    case 21: drawfx::Note("index of client", uint32_t(q->IndexOfClient(FaceOf(w.client[rng() % kClients])))); break;
    case 22: q->AddQueued(FaceOf(w.outlet[rng() % kOutlets])); break;
    case 23:
        if (const int32_t n = q->QueuedCount()) q->RemoveQueuedAt(int32_t(Index(rng, n)));
        break;
    case 24:
        if (rng() % 3 == 0) q->ClearQueued(rng() % 2 != 0);
        break;
    case 25: q->InsertRaw(FaceOf(w.outlet[rng() % kOutlets])); break;
    case 26: q->EraseRaw(FaceOf(w.outlet[rng() % kOutlets])); break;
    case 27: { // an outlet's state
        Outlet &o = w.outlet[rng() % kOutlets];
        const uint32_t flags[] = {0, 1, 0x100}, bindings[] = {0, 1, 2, 3, 7};
        o.faceFake.value[0] = rng() % 3;
        o.faceFake.value[1] = flags[rng() % 3];
        o.faceFake.value[2] = bindings[rng() % 5];
        if (rng() % 4 == 0) o.ext.value[sgfx::kExtOwnerWord] = rng() % 2 ? P(&w.outletNode) : 0;
        drawfx::Note("index of queued", uint32_t(q->IndexOfQueued(FaceOf(o))));
        break;
    }
    case 28: {
        const int32_t flags[] = {-1, 0, 1, 7};
        q->SetSkipFlag(flags[rng() % 4]);
        break;
    }
    case 29: {
        const float scale = kFloats[rng() % 6];
        if (ThroughHookBody(rng))
            HookBody<HookSetScaleFn>(e, 0x9d5350, &nGZSceneDBAnim::cChoreoQueueAdapters::SetScale)(q, nullptr, scale);
        else
            q->SetScale(scale);
        break;
    }
    case 30: {
        char name[8];
        std::snprintf(name, sizeof name, "m%u", unsigned(rng() % 9));
        q->RemoveMorph(name);
        break;
    }
    case 31:
        if (rng() % 3 == 0) q->ClearMorphs();
        break;
    case 32: q->RefreshNodes(); break;
    case 33: {
        float local[7], world[7];
        SetTransformFloats(local, rng());
        SetTransformFloats(world, rng());
        q->SetTransforms(reinterpret_cast<const RigidTransform3 *>(local), reinterpret_cast<const RigidTransform3 *>(world));
        break;
    }
    case 34: q->SetBillboard(uint8_t(rng() % 3)); break;
    case 35: q->SetEnabled(uint8_t(rng() % 4 ? 1 : rng() % 3)); break;
    case 36:
        if (rng() % 2)
            q->ClearIKTargets();
        else
            q->CollectIKTargets(rng() % 2 != 0);
        break;
    case 37: q->SetIKTargetWord(kIKIds[rng() % kIKIdCount], rng() % 2 ? 0 : rng()); break;
    case 38: {
        const uint32_t masks[] = {0, 1, 3, 0xffffffffu};
        q->SetOutletMask(masks[rng() % 4]);
        drawfx::Note("mask", q->OutletMask());
        break;
    }
    case 39: { // the walk, from the start or from where the cursor is
        auto *object = reinterpret_cast<nGZSceneGraph::cIBoneDataExtension *>(uintptr_t(0x5e5e0003));
        cICompositionTreeNode *node = rng() % 3 ? q->FirstIKTarget(&object) : q->NextIKTarget(&object);
        drawfx::Note("walk", {drawfx::Norm(P(node)), drawfx::Norm(P(object))});
        for (unsigned k = rng() % 8; k; --k) {
            object = reinterpret_cast<nGZSceneGraph::cIBoneDataExtension *>(uintptr_t(0x5e5e0004));
            node = q->NextIKTarget(&object);
            drawfx::Note("walk", {drawfx::Norm(P(node)), drawfx::Norm(P(object))});
        }
        break;
    }
    case 40:
    case 41:
    case 42: LookUp(q, rng() % 6, rng() % 5 ? kIKIds[rng() % kIKIdCount] : int32_t(rng())); break;
    case 43:
        if (const int32_t n = q->IKObjectCount()) drawfx::Note("ik object", drawfx::Norm(P(q->IKObjectAt(int32_t(Index(rng, n))))));
        break;
    case 44:
        drawfx::Note("index of request", uint32_t(q->IndexOfRequest(FaceOf(w.request[rng() % kRequests]))));
        drawfx::Note("manager", drawfx::Norm(P(q->GetManager())));
        break;
    case 45: { // FindHandler: the IK interface, the handler's own, or neither
        const uint32_t iids[] = {cIChoreoHandlerIK::kIid, cIChoreoHandler::kIid, 0x1234};
        const unsigned k = rng() % 3;
        const int32_t start = int32_t(rng() % uint32_t(q->HandlerCount() + 1));
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e0005));
        const bool found = q->FindHandler(iids[k], &out, start);
        drawfx::Note("find handler", {k, uint32_t(start), uint8_t(found), drawfx::Norm(P(out))});
        if (found && k == 0) static_cast<cIGZUnknown *>(static_cast<cIChoreoHandlerIK *>(out))->Release();
        if (found && k == 1) static_cast<cIGZUnknown *>(static_cast<cIChoreoHandler *>(out))->Release();
        break;
    }
    case 46: {
        char name[8];
        std::snprintf(name, sizeof name, "m%u", unsigned(rng() % 9));
        float out = -7.5f;
        const bool found = q->MorphWeight(name, &out);
        drawfx::Note("morph weight", {uint8_t(found), std::bit_cast<uint32_t>(out)});
        break;
    }
    case 47: // the world: FindNodeByName's answer, or the nodes, the walk, the animations and the ticks redrawn
        if (rng() % 3 == 0)
            w.findRoot = !w.findRoot;
        else
            DrawNodes(rng);
        break;
    case 48:
    case 49:
    case 50: { // a weight: one of the names, a boundary weight, the IK objects posed or not
        char name[8];
        std::snprintf(name, sizeof name, "m%u", unsigned(rng() % kMorphNames));
        q->SetMorphWeight(name, kFloats[rng() % 6], rng() % 3 != 0);
        break;
    }
    case 51:
    case 52: q->CollectIKTargets(rng() % 2 != 0); break;
    case 53:
    case 54: {
        if (rng() % 2) q->RefreshNodes(); // the skeleton read again from the IK targets
        // NARROWED: with a skeleton and no manager the original reads the manager's timer through a null pointer
        // (mManager unchecked); the game sets the manager before a skeleton is placed, so that call is not made.
        if (!q->GetManager() && q->HasSkeleton()) break;
        float world[7];
        SetTransformFloats(world, rng());
        q->PlaceSkeletonAt(reinterpret_cast<const RigidTransform3 *>(world));
        break;
    }
    case 55: {
        const int32_t index = int32_t(rng() % 5);
        if (index < 4) NoteWords("vector", q->VectorAt(index), 3);
        NoteWords("head", q->HeadLocalTransform(), 7);
        drawfx::Note("words", {q->LookAtClassId(), q->IKVectorCount(), uint32_t(q->Tick()), q->MorphCount(), uint32_t(q->IKObjectCount())});
        break;
    }
    default: Generic(e, op - 56, rng); break;
    }
}

// ---- lane 261125i: the animation event handlers' request (tests/anim_event_handlers.cpp) ----
// cIChoreoRequest with the slots the event handlers call settled: Node (28, the queue the request runs on, as
// cChoreoRequest's stores it from SetNode), Progress (40, ST0) and LoopCount (47), which cEventHandlerCinematics'
// HandleEvents asks for and drops.
constexpr Slots<64> EventRequestSlots()
{
    Slots<64> r{};
    for (unsigned i = 0; i < 64; ++i) r[i] = kRequestSlots[i];
    r[28] = {0, Ret::Int, true, "Node", ""};
    r[40] = {0, Ret::Float, true, "Progress", ""};
    r[47] = {0, Ret::Int, true, "LoopCount", ""};
    // The reach handler's (0x2ba2a0) further reads.
    r[31] = {0, Ret::Int, true, "StateWasSet", ""};
    r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
    r[46] = {0, Ret::Int, true, "IsMirrored", ""};
    r[48] = {0, Ret::Int, true, "Repeats", ""};
    r[49] = {0, Ret::Float, true, "Rate", ""};
    r[61] = {0, Ret::Int, true, "FlagBC", ""};
    return r;
}
constexpr auto kEventRequestSlots = EventRequestSlots();
inline constexpr drawfx::Iface kEventRequest{"ChoreoRequest", 64, kEventRequestSlots.data(), false, drawfx::kTestTable};

} // namespace
