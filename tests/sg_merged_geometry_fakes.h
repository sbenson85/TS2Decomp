#pragma once
// The world of the nTSSG::cMergedGeometryNode tests (lane 261113d; tests/sg_merged_geometry_node.cpp): the node's
// services (the graphic system and its device, the settings, the COM director with the two static vertex arrays), the
// vertex format fakes, the sources, the stand-ins for cBaseGeometryNode's slots 52-54 and the format maker 0x3bba30
// (both sides), and the allocation recorder that notes the node's vtable words by role at each allocation.
//
// Ids: graphics 600, device 601, settings 602, director 603, listeners 500 / 501, formats 700-702, the vertex array 710,
// the index array 711, objects 720-723 (held references Rebuild drops). Ranges: the node kNodeTag, sources 0x7e000000 |
// i << 8, the vertex lock 0x7b000000, the index lock 0x7a000000, the stand box 0x79000000.
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"
#include "misc/SmallVirtuals.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "gz/cIGZPropertySet.h"
#include "gz/cVertexFormat.h"
#include "sg/cGeometryNode.h"
#include "sg/cMergedGeometryNode.h"
#include "sg_geometry_words.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace mgfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryNodeBehaviorTraits;
using nTSSG::cMergedGeometryGroup;
using nTSSG::cMergedGeometryNode;
using nTSSG::cMergedGeometryPiece;
using A = nTSSG::cMergedGeometryNodeAdapters;

constexpr uint32_t kFactory = 0x34fc20;
constexpr uint32_t kSize = cMergedGeometryNode::kSize;
constexpr uint32_t kFaceOffset = 0x148; // the cIMergedGeometryNode face the factory answers
constexpr uint32_t kGraphicsService = 0x85522803, kGraphicsIid = 0xa55227bb;
constexpr uint32_t kSettingsService = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr uint32_t kComponentClass = 0x3bffec52, kComponentIid = 0xfbffec42;
constexpr uint32_t kIndexClass = 0x9bfff0ea, kIndexIid = 0xdbfff0de;
constexpr sgfx::RegistryStatics kRegistry{0x10f6074, 0x10f607c, 0x10f6084, 0x10f608c};
constexpr uint32_t kSourceTag = 0x7e000000, kVertexLockTag = 0x7b000000, kIndexLockTag = 0x7a000000, kBoxTag = 0x79000000;

// ---- interface tables ----
constexpr Slot kUnsettled{0, Ret::Int, false, "", ""};
template <unsigned N> constexpr std::array<Slot, N> FaceSlots()
{
    std::array<Slot, N> s{};
    for (Slot &x : s) x = kUnsettled;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    return s;
}
constexpr auto kObjectSlots = FaceSlots<3>();
constexpr drawfx::Iface kObject{"Object", 3, kObjectSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 25> MakeGraphicsSlots()
{
    auto s = FaceSlots<25>();
    s[8] = {3, Ret::Int, true, "Connect", "uW0u"};
    s[9] = {3, Ret::Int, true, "Disconnect", "uW0u"};
    s[21] = {0, Ret::Int, true, "GetCurrentDevice", ""};
    s[24] = {1, Ret::Int, true, "GetDevice", "u"};
    return s;
}
constexpr auto kGraphicsSlots = MakeGraphicsSlots();
constexpr drawfx::Iface kGraphics{"GraphicSystem", 25, kGraphicsSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 36> MakeDeviceSlots()
{
    auto s = FaceSlots<36>();
    s[35] = {0, Ret::Int, true, "IsDeviceReady", ""};
    return s;
}
constexpr auto kDeviceSlots = MakeDeviceSlots();
constexpr drawfx::Iface kDevice{"Device", 36, kDeviceSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 10> MakeSettingsSlots()
{
    auto s = FaceSlots<10>();
    s[9] = {2, Ret::Int, true, "GetPropertyValue", "W0W0"};
    return s;
}
constexpr auto kSettingsSlots = MakeSettingsSlots();
constexpr drawfx::Iface kSettings{"Settings", 10, kSettingsSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 4> MakeDirectorSlots()
{
    auto s = FaceSlots<4>();
    s[3] = {3, Ret::Int, true, "GetClassObject", "uua"};
    return s;
}
constexpr auto kDirectorSlots = MakeDirectorSlots();
constexpr drawfx::Iface kDirector{"COMDirector", 4, kDirectorSlots.data(), false, drawfx::kTestTable};

// cIVertexFormat (gz/cVertexFormat.h): what the node asks.
constexpr std::array<Slot, 18> MakeFormatSlots()
{
    auto s = FaceSlots<18>();
    s[4] = {0, Ret::Int, true, "GetStreamCount", ""};
    s[6] = {0, Ret::Int, true, "GetTotalElementCount", ""};
    s[7] = {3, Ret::Int, true, "GetElement", "auu"};
    s[11] = {1, Ret::Int, true, "GetStreamSize", "u"};
    s[15] = {2, Ret::Int, true, "GetOffsetAny", "ub"};
    return s;
}
constexpr auto kFormatSlots = MakeFormatSlots();
constexpr drawfx::Iface kFormat{"VertexFormat", 18, kFormatSlots.data(), false, drawfx::kTestTable};

// cIStaticVertexArray (gz/cVertexArrayDX.h).
constexpr std::array<Slot, 22> MakeArraySlots()
{
    auto s = FaceSlots<22>();
    s[15] = {3, Ret::Int, true, "Lock", "uuu"};
    s[16] = {0, Ret::Int, true, "Unlock", ""};
    s[20] = {3, Ret::Int, true, "Create", "auu"};
    return s;
}
constexpr auto kArraySlots = MakeArraySlots();
constexpr drawfx::Iface kArray{"StaticVertexArray", 22, kArraySlots.data(), false, drawfx::kTestTable};

// The geometry data container cGeometryNode::Write writes (GetResource), and its resource (CopyKeyTo, SetFlag).
constexpr std::array<Slot, 56> MakeContainerSlots()
{
    auto s = FaceSlots<56>();
    s[7] = {0, Ret::Int, true, "GetResourceConst", ""};
    s[8] = {0, Ret::Int, true, "GetResource", ""};
    return s;
}
constexpr auto kContainerSlots = MakeContainerSlots();
constexpr drawfx::Iface kContainer{"GeometryDataContainer", 56, kContainerSlots.data(), false, drawfx::kTestTable};
constexpr std::array<Slot, 25> MakeResourceSlots()
{
    auto s = FaceSlots<25>();
    s[16] = {1, Ret::Int, true, "SetFlag", "b"};
    s[22] = {1, Ret::Int, true, "CopyKeyTo", "a"};
    return s;
}
constexpr auto kResourceSlots = MakeResourceSlots();
constexpr drawfx::Iface kResource{"SGResource", 25, kResourceSlots.data(), false, drawfx::kTestTable};

// ---- the world ----
constexpr unsigned kSources = 9, kFormats = 3, kObjects = 4;
constexpr unsigned kVertexLockBytes = 0x2000, kIndexLockEntries = 0x400;

struct TestSource : cMergedGeometryPiece {
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
};

struct World {
    Fake graphics, device, settings, director;
    Fake container, resource; // 604, 605
    Fake listeners[2];
    Fake formats[kFormats];   // value[0] stream count, [1] element count, [2] stream size, [3] pad bytes' seed
    Fake arrays[2];           // vertex, index: value[0] Create's answer
    Fake objects[kObjects];   // the held references Rebuild drops
    sgfx::Manager manager;
    TestSource sources[kSources];
    float positions[64 * 3] = {};
    alignas(16) uint8_t vertexLock[kVertexLockBytes];
    uint16_t indexLock[kIndexLockEntries];
    nGZCompGeom::BoundBox standBox{};  // what ComputeBounds answers instead of its out, some seeds
    uint32_t boundsFloats[6] = {};     // ComputeBounds' answer (raw bits)
    bool boundsElsewhere = false;
    uint32_t addGroupAnswer = 0, copyAnswer = 0;
    uint32_t resetAnswer = 1;          // ResetDeviceState's
    uint8_t *node = nullptr;           // the node under test (the holder fakes log its members)
};
inline World w;
inline void *gDirectorTable[16] = {};
inline void *__fastcall DirectorCom(void *, void *) { return &w.director; }

inline cGeometryNode *NodeOf(void *base) { return static_cast<cGeometryNode *>(base); }
inline cMergedGeometryNode *MergedOf(void *base)
{
    return static_cast<cMergedGeometryNode *>(static_cast<nTSSG::cBaseGeometryNode *>(NodeOf(base)));
}

// ---- vtable words by role ----
// A vtable word as its class (the complete-object locator's type name, without the struct / class letter) and the
// offset the locator gives: both sides' classes have the same names, so the stage of a constructor or destructor shows
// as the same role on both. 0 for an unset word.
inline uint32_t Role(uint32_t word)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    static const char *const kNames[] = {"cMergedGeometryNode@nTSSG@@", "cBaseGeometryNode@nTSSG@@",
                                         "cGeometryNode@nGZSceneGraph@@", "cIMergedGeometryNode@nTSSG@@",
                                         "cISGResource@nGZSceneGraph@@"};
    for (uint32_t i = 0; i < 5; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, kNames[i]) == 0) return ((i + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}
constexpr uint32_t kVtableWords[] = {0x00, 0x08, 0x14, 0x40, 0x148, 0x150};
inline void RolesOf(const uint8_t *node, uint32_t *out)
{
    for (unsigned k = 0; k < 6; ++k) out[k] = Role(*reinterpret_cast<const uint32_t *>(node + kVtableWords[k]));
}
// The vtable words by role, as a note (reserved first: the Disconnect handler runs inside a delete window).
inline void NoteRoles(const char *label, const uint8_t *node)
{
    drawfx::Call c;
    c.note = label;
    c.words.reserve(8);
    uint32_t roles[6];
    RolesOf(node, roles);
    c.words.assign(roles, roles + 6);
    drawfx::gLog.push_back(std::move(c));
}

// The allocations from the factory on (both sides' operator new): each block's size and the node's vtable words by role
// at that moment (the first 0x154 block is the node: zeroed and watched from then on; a raw-buffer test sets sNode).
struct RoleRecorder {
    static constexpr int kMax = 24;
    struct Block {
        uint32_t size;
        uint32_t roles[6];
    };
    static inline Block sBlocks[kMax];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static inline uint8_t *sNode = nullptr;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() != sThread) return block;
        if (!sNode && size == kSize) {
            std::memset(block, 0, size);
            sNode = static_cast<uint8_t *>(block);
        }
        if (sCount < kMax) {
            sBlocks[sCount].size = uint32_t(size);
            if (sNode) RolesOf(sNode, sBlocks[sCount].roles);
            else std::memset(sBlocks[sCount].roles, 0, sizeof sBlocks[sCount].roles);
        }
        ++sCount;
        return block;
    }
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&Take)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&Take)};
    explicit RoleRecorder(uint8_t *node = nullptr)
    {
        // The fixture's own buffers grown first, outside the window: a fake's logging inside it (the guess log's first
        // reserve, 0x8000 entries, which an earlier test may have left at none) would count as the code's allocation.
        {
            difftest::NotCounted bookkeeping;
            if (!drawfx::gLog.guesses.capacity()) drawfx::gLog.guesses.reserve(drawfx::kGuessReserve);
            drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        }
        sCount = 0;
        sNode = node;
        sThread = GetCurrentThreadId();
    }
    ~RoleRecorder() { sThread = 0; }
    void Stop() { sThread = 0; }
    static void Note(const char *label)
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(sCount));
        for (int i = 0; i < sCount && i < kMax; ++i) {
            c.words.push_back(sBlocks[i].size);
            c.words.insert(c.words.end(), sBlocks[i].roles, sBlocks[i].roles + 6);
        }
        drawfx::gLog.push_back(std::move(c));
    }
};

// ---- the services ----
inline uint32_t Service(Fake &self, const uint32_t *a)
{
    Fake *f = a[0] == kGraphicsService && a[1] == kGraphicsIid   ? &w.graphics
              : a[0] == kSettingsService && a[1] == kSettingsIid ? &w.settings
                                                                 : nullptr;
    if (!f) return sgfx::detail::GetSystemService(self, a);
    ++f->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = f;
    return 1;
}
// Connect / Disconnect: the target noted by its offset from the node (the test's, else the one being allocated or
// constructed), and the node's vtable words by role then.
inline uint32_t GraphicsConnect(Fake &self, const uint32_t *a)
{
    self.value[0] = a[1];
    const uint8_t *const node = w.node ? w.node : RoleRecorder::sNode;
    if (node) {
        drawfx::Note("connection at", a[1] - P(node));
        NoteRoles("roles at connection", node);
    }
    return 0;
}
inline uint32_t GraphicsDevice(Fake &self, const uint32_t *) { return self.value[1]; }
inline uint32_t GraphicsGetDevice(Fake &, const uint32_t *) { return P(&w.device); }
inline uint32_t DeviceReady(Fake &self, const uint32_t *) { return self.value[0]; }
inline uint32_t SettingsGet(Fake &self, const uint32_t *a)
{
    sgfx::NoteText("setting", reinterpret_cast<const GZServiceString *>(uintptr_t(a[0]))->c_str());
    *reinterpret_cast<uint8_t *>(uintptr_t(a[1]) + 4) = uint8_t(self.value[0]);
    return 1;
}
inline uint32_t DirectorGetClassObject(Fake &, const uint32_t *a)
{
    Fake *f = a[0] == kComponentClass && a[1] == kComponentIid ? &w.arrays[0]
              : a[0] == kIndexClass && a[1] == kIndexIid       ? &w.arrays[1]
                                                               : nullptr;
    if (f) ++f->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = f;
    return f != nullptr;
}

// ---- the holder fakes: a release notes the node's members that hold references at that moment ----
inline void NoteHolder()
{
    if (!w.node) return;
    const cGeometryNode *g = NodeOf(w.node);
    drawfx::Note("holder", {Ptr(g->mIndexArray.mPtr), Ptr(g->mVertexArray.mPtr), Ptr(g->mSecondStreamArray.mPtr), Ptr(g->mDeviceSecondStreamArray.mPtr)});
}
inline uint32_t HeldRelease(Fake &self, const uint32_t *)
{
    NoteHolder();
    return uint32_t(--self.refs);
}

// ---- the sources: counted (the groups hold them), their vtable TestSource's ----
inline uint32_t SourceIndex(const cMergedGeometryPiece *s)
{
    return uint32_t(static_cast<const TestSource *>(s) - w.sources);
}
inline bool TestSource::QueryInterface(uint32_t iid, void **)
{
    drawfx::Note("source qi", {SourceIndex(this), iid});
    return false;
}
inline uint32_t TestSource::AddRef()
{
    drawfx::Note("source addref", SourceIndex(this));
    return ++mRefCount;
}
inline uint32_t TestSource::Release()
{
    NoteHolder();
    drawfx::Note("source release", {SourceIndex(this), mRefCount - 1});
    return --mRefCount;
}

// ---- the formats and arrays ----
inline uint32_t FormatStreamCount(Fake &self, const uint32_t *) { return self.value[0]; }
inline uint32_t FormatElementCount(Fake &self, const uint32_t *) { return self.value[1]; }
inline uint32_t FormatStreamSize(Fake &self, const uint32_t *) { return self.value[2]; }
// GetElement(out, stream, i): all 16 bytes written (the padding too: the node pushes the index byte's word).
inline uint32_t FormatElement(Fake &self, const uint32_t *a)
{
    auto *e = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    const uint32_t i = a[2];
    const uint32_t usage = 0x5b830000u + self.id * 0x10 + i;
    std::memcpy(e, &usage, 4);
    for (unsigned k = 0; k < 4; ++k) e[4 + k] = uint8_t(self.value[3] * 31 + i * 7 + k * 0x55);
    const uint32_t type = i % 6;
    std::memcpy(e + 8, &type, 4);
    e[12] = uint8_t(a[1]);
    e[13] = uint8_t(i);
    e[14] = 0xa5;
    e[15] = uint8_t(self.id);
    return a[0];
}
// The delete window around a Write (set by the test): the base's writer calls note how many deletes came before them, so
// the type name's release shows before or after cGeometryNode::Write.
inline const shape::DeleteRecorder *gWriteDeletes = nullptr;
inline uint32_t ContainerResource(Fake &, const uint32_t *)
{
    if (gWriteDeletes) drawfx::Note("deletes before the container", uint32_t(gWriteDeletes->Count()));
    return P(&w.resource);
}
inline uint32_t ResourceKey(Fake &, const uint32_t *a)
{
    auto *key = reinterpret_cast<cGZPersistResourceKey *>(uintptr_t(a[0]));
    key->type = 0xac4f8687;
    key->group = 0x105;
    key->instance = 0x205;
    key->resource = 0x305;
    return a[0];
}
// value[1] nonzero: Create throws an int (another type than the char * MakeDeviceBuffers catches: it goes on up).
inline uint32_t ArrayCreate(Fake &self, const uint32_t *)
{
    if (self.value[1]) throw int(self.value[1]);
    return self.value[0];
}
inline uint32_t ArrayLock(Fake &self, const uint32_t *)
{
    return &self == &w.arrays[0] ? P(w.vertexLock) : P(w.indexLock);
}

// ---- the stand-ins (both sides) ----
// 0x3bba30 (cdecl; the format for a flag bitset into *out when null): format flags % 3, counted.
inline void __cdecl StandMakeFormat(const uint32_t *flags, nGZGraphic4::cIVertexFormat **out)
{
    drawfx::Note("make format", {*flags, Ptr(*out)});
    Fake &f = w.formats[*flags % kFormats];
    ++f.refs;
    *out = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f);
}
// The group's index in the node's map (its address is a heap node's).
// A node that is no cMergedGeometryNode names its groups itself.
inline uint32_t (*gGroupIndex)(const void *group) = nullptr;
// Set by a test whose node reads its named subsets back (as the real AddGroup files them): called with the group's name
// and its element's index once the stand has added the element.
inline void (*gGroupNamed)(nTSSG::cBaseGeometryNode *self, const char *name, uint32_t element) = nullptr;
inline uint32_t GroupIndex(const cMergedGeometryGroup *group)
{
    if (gGroupIndex) return gGroupIndex(group);
    if (!w.node) return 0xeeee;
    uint32_t i = 0;
    for (const auto &entry : MergedOf(w.node)->mGroups) {
        if (&entry.second == group) return i;
        ++i;
    }
    return 0xdddd;
}
// Slot 52 (0x3f4550): the seed's box into out; some seeds answer the test's own box instead.
inline nGZCompGeom::BoundBox *__fastcall StandBounds(nTSSG::cBaseGeometryNode *self, void *, nGZCompGeom::BoundBox *out)
{
    drawfx::Note("compute bounds", {Ptr(self), out != nullptr});
    nGZCompGeom::BoundBox *const to = w.boundsElsewhere ? &w.standBox : out;
    std::memcpy(to, w.boundsFloats, sizeof w.boundsFloats);
    return to;
}
// Slot 53 (0x3f4620): an element for the group (its first index and vertex from the running totals), the totals moved.
// The bounds handed are the group's box (its +0), so the group's index shows which.
inline uint32_t __fastcall StandAddGroup(nTSSG::cBaseGeometryNode *self, void *, const char *name, uint32_t *count,
                                         uint32_t *vertexTotal, uint32_t *indexTotal, uint32_t vertexCount,
                                         uint32_t indexCount, nGZGraphic4::cIVertexFormat *format,
                                         const nGZCompGeom::BoundBox *bounds)
{
    sgfx::NoteText("add group", name);
    drawfx::Note("add group", {Ptr(self), *count, *vertexTotal, *indexTotal, vertexCount, indexCount, Ptr(format),
                               GroupIndex(reinterpret_cast<const cMergedGeometryGroup *>(bounds))});
    nGZSceneGraph::cGeometryNodeElement &e = NodeOf(self)->mElements.emplace_back();
    e.mFirstIndex = *indexTotal;
    e.mBaseVertex = *vertexTotal;
    if (gGroupNamed) gGroupNamed(self, name, *count);
    ++*count;
    *vertexTotal += vertexCount;
    *indexTotal += indexCount;
    return w.addGroupAnswer;
}
// Slot 54 (0x3f47d0): the element's copy noted (where, which element, which source's buffers). CopyElement reads only
// the low byte of `index` (the original FillVertices pushes the 3 padding bytes of cVertexElement alongside e.index,
// whereas ours passes e.index cleanly).
inline uint32_t __fastcall StandCopyElement(nTSSG::cBaseGeometryNode *self, void *, uint8_t *dest,
                                            nGZGraphic4::cIVertexFormat *format, uint32_t usage, uint32_t index,
                                            nTSSG::LotGeometryBuffers *buffers)
{
    drawfx::Note("copy element", {Ptr(self), Ptr(dest), Ptr(format), usage, index & 0xff, Ptr(buffers)});
    return w.copyAnswer;
}
// 0xa419e0 (ResetDeviceState, verified): the flags noted, the seed's answer.
inline uint32_t __fastcall StandDeviceReset(cGeometryNode *self, void *, uint32_t a, uint32_t b)
{
    drawfx::Note("device reset", {Ptr(self), a & 0xff, b & 0xff});
    return w.resetAnswer;
}

// cBaseGeometryNode's slots 52-54 stood in on both sides: the image's bodies at once, ours (their code read from our
// node's vtable, so known only once our factory has made one) when Make hands out our first node.
struct Stands;
inline Stands *gStands = nullptr;
struct Stands {
    shape::StandIn format{0x3bba30u, &nTSSG::LotGeometryVertexFormat, &StandMakeFormat};
    shape::CodePatch bounds{0x3f4550u, reinterpret_cast<const void *>(&StandBounds)};
    shape::CodePatch addGroup{0x3f4620u, reinterpret_cast<const void *>(&StandAddGroup)};
    shape::CodePatch copyElement{0x3f47d0u, reinterpret_cast<const void *>(&StandCopyElement)};
    shape::StandIn reset{0xa419e0, &cGeometryNode::ResetDeviceState, &StandDeviceReset};
    shape::StandIn registry{0xa42f30, &cGeometryNodeBehaviorTraits::RegistryFor, &pdfx::StandRegistry<kRegistry.map>};
    std::optional<shape::CodePatch> ours[3]; // in place: made inside the allocation recorder's window

    Stands() { gStands = this; }
    ~Stands() { gStands = nullptr; }
    Stands(const Stands &) = delete;
    Stands &operator=(const Stands &) = delete;
    // Our slots' bodies stood in, from our node at `base` (its +0 the node vtable).
    void Ours(const uint8_t *base)
    {
        if (ours[0]) return;
        void *const *vt = *reinterpret_cast<void *const *const *>(base);
        using B = nTSSG::cBaseGeometryNode;
        ours[0].emplace(shape::VirtualMemberCode(&B::ComputeBounds, vt),
                                                     reinterpret_cast<const void *>(&StandBounds));
        ours[1].emplace(shape::VirtualMemberCode(&B::AddGroup, vt),
                                                     reinterpret_cast<const void *>(&StandAddGroup));
        ours[2].emplace(shape::VirtualMemberCode(&B::CopyElement, vt),
                                                     reinterpret_cast<const void *>(&StandCopyElement));
    }
};

struct MissingRecordScope {
    static constexpr uint32_t kAt = 0x106a4e0;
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

struct Scope {
    svcfx::AllocatorScope allocator;
    sgfx::RegistryScope registry{kRegistry};
    MissingRecordScope missing;
    Stands stands;
};

// ---- the per-seed build ----
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    sgfx::gPool.Reset(cells);
    sgfx::gReader.Reset();
    sgfx::gWriter.Reset();
    sgfx::gResources.Reset(cells);
    sgfx::gResources.framework.On(5, &Service);

    w.graphics.Reset<kGraphics>(600);
    w.graphics.On(8, &GraphicsConnect);
    w.graphics.On(9, &GraphicsConnect);
    w.graphics.On(21, &GraphicsDevice);
    w.graphics.On(24, &GraphicsGetDevice);
    w.graphics.value[1] = 0;
    w.device.Reset<kDevice>(601);
    w.device.On(35, &DeviceReady);
    w.device.value[0] = 1;
    w.settings.Reset<kSettings>(602);
    w.settings.On(9, &SettingsGet);
    w.settings.value[0] = seed % 4 == 1;
    w.director.Reset<kDirector>(603);
    w.director.On(3, &DirectorGetClassObject);
    w.container.Reset<kContainer>(604);
    w.container.On(7, &ContainerResource);
    w.container.On(8, &ContainerResource);
    w.resource.Reset<kResource>(605);
    w.resource.On(22, &ResourceKey);
    for (unsigned i = 0; i < kFormats; ++i) {
        Fake &f = w.formats[i];
        f.Reset<kFormat>(700 + i);
        f.On(2, &HeldRelease);
        f.On(4, &FormatStreamCount);
        f.On(6, &FormatElementCount);
        f.On(7, &FormatElement);
        f.On(11, &FormatStreamSize);
    }
    for (unsigned i = 0; i < 2; ++i) {
        Fake &f = w.arrays[i];
        f.Reset<kArray>(710 + i);
        f.On(2, &HeldRelease);
        f.On(15, &ArrayLock);
        f.On(20, &ArrayCreate);
        f.value[0] = 1;
    }
    for (unsigned i = 0; i < kObjects; ++i) {
        w.objects[i].Reset<kObject>(720 + i);
        w.objects[i].On(2, &HeldRelease);
    }
    sgfx::MakeListener(w.listeners[0], 500, true);
    sgfx::MakeListener(w.listeners[1], 501, seed % 2 != 0);
    w.manager.Drop();
    w.manager.Use(cells, cGeometryNodeBehaviorTraits::kEventManagerCell);
    gDirectorTable[12] = reinterpret_cast<void *>(&DirectorCom);
    cells.Set(0x10c9390, P(gDirectorTable));
    cells.Set(0x10c93f4, 0x80000000u);
    cells.Set(0x10ca87c, &w.graphics);

    for (unsigned i = 0; i < kSources; ++i) drawfx::AddRange(&w.sources[i], sizeof(cMergedGeometryPiece), kSourceTag | (i << 8));
    std::memset(w.vertexLock, 0xcd, sizeof w.vertexLock);
    std::memset(w.indexLock, 0xcd, sizeof w.indexLock);
    drawfx::AddRange(w.vertexLock, sizeof w.vertexLock, kVertexLockTag);
    drawfx::AddRange(w.indexLock, sizeof w.indexLock, kIndexLockTag);
    drawfx::AddRange(&w.standBox, sizeof w.standBox, kBoxTag);
    w.node = nullptr;
    RoleRecorder::sNode = nullptr;
    w.resetAnswer = 1;
    w.boundsElsewhere = false;
}

// ---- nodes ----
using Factory = nTSSG::cIMergedGeometryNode *(__cdecl *)();
inline uint8_t *BaseOf(nTSSG::cIMergedGeometryNode *face);
inline nTSSG::cIMergedGeometryNode *__cdecl MakeOurs()
{
    nTSSG::cIMergedGeometryNode *const face = cMergedGeometryNode::Create();
    if (gStands) gStands->Ours(BaseOf(face));
    return face;
}
inline Factory Maker(difftest::Context &ctx, bool original)
{
    return original ? ctx.Original<Factory>(kFactory) : &MakeOurs;
}
inline uint8_t *BaseOf(nTSSG::cIMergedGeometryNode *face) { return reinterpret_cast<uint8_t *>(face) - kFaceOffset; }

// Each word's kind: 'x' left out (vtables, the vbptr: the vbtable is noted), 'u' the raw word, 'a' a pointer, 'h' the
// low half, 'v' set or not (a heap pointer). The cGeometryNode part's as tests/sg_geometry_node.cpp's, then the maps.
constexpr char kWordKinds[] = "xuxauxuu"      // +0x00 .. +0x1c
                              "uuuu"          // +0x20 the part's key
                              "xuah"          // +0x30 vbptr, name, segment, flags
                              "xau"           // +0x40 render face, subsets head, size
                              "uuuvvuuuuuu"   // +0x4c render info
                              "vvvvvv"        // +0x78 elements, +0x84 records
                              "uvua"          // +0x90 .. +0x9c
                              "vvvvvv"        // +0xa0 records24, +0xac bounds
                              "aaaa"          // +0xb8 .. +0xc4
                              "vvvvvv"        // +0xc8 listeners, +0xd4 parts
                              "a"             // +0xe0 container
                              "uuuu"          // +0xe4 key
                              "vvvvvvvvvvvv"  // +0xf4 .. +0x118 vectors
                              "uh"            // +0x124 flags, ready bytes
                              "vuvuvu"        // +0x12c strings, +0x134 groups, +0x13c names
                              "uxux";         // +0x144 vtordisp, face, vtordisp, face
static_assert(sizeof(kWordKinds) - 1 == kSize / 4, "a kind per word");

inline void EmitChunks(const char *label, const std::vector<uint32_t> &words)
{
    for (size_t at = 0; at < words.size() || at == 0; at += 8) {
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(at));
        for (size_t i = at; i < words.size() && i < at + 8; ++i) c.words.push_back(words[i]);
        drawfx::gLog.push_back(std::move(c));
    }
}

inline void NoteWords(const char *label, const uint8_t *node)
{
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kSize / 4; ++k) {
        switch (kWordKinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x30);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    uint32_t roles[6];
    RolesOf(node, roles);
    words.insert(words.end(), roles, roles + 6);
    EmitChunks(label, words);
}

inline void Bits(std::vector<uint32_t> &to, const void *from, size_t bytes)
{
    const size_t at = to.size();
    to.resize(at + bytes / 4);
    std::memcpy(to.data() + at, from, bytes);
}

// The node's members through the layout: groups (names, counts, box bits, format, sources), elements, records24.
inline void NoteContents(const char *label, const uint8_t *node)
{
    const cMergedGeometryNode *m = MergedOf(const_cast<uint8_t *>(node));
    std::vector<uint32_t> words;
    for (const auto &entry : m->mGroups) {
        sgfx::NoteText("group", entry.first.c_str());
        const cMergedGeometryGroup &g = entry.second;
        Bits(words, &g.mBox, sizeof g.mBox);
        words.insert(words.end(), {g.mVertexCount, g.mIndexCount, Ptr(g.mFormat.mPtr), uint32_t(g.mSources.size())});
        for (const auto &s : g.mSources)
            words.insert(words.end(), {uint32_t(reinterpret_cast<uintptr_t>(s.first)), Ptr(s.second.mPtr)});
    }
    words.push_back(0xeeee);
    for (const auto &e : m->mElements) {
        words.insert(words.end(), {ElementWords(e)[0], e.mFirstIndex, e.mPrepared});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
    }
    words.push_back(0xeeee);
    for (const auto &r : m->mBoundingBoxes) Bits(words, &r, sizeof r);
    words.insert(words.end(), {uint32_t(m->mSubsets.size()), uint32_t(m->mRecords.size()), uint32_t(m->mNames.size()),
                               uint32_t(m->mBoundsByName.size())});
    EmitChunks(label, words);
}

inline void NoteRefs(const char *label)
{
    drawfx::Call r;
    r.note = label;
    for (const Fake *f : {&w.graphics, &w.device, &w.settings, &w.director, &w.container, &w.resource})
        r.words.push_back(uint32_t(f->refs));
    for (const Fake &f : w.formats) r.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.arrays) r.words.push_back(uint32_t(f.refs));
    for (const Fake &f : w.objects) r.words.push_back(uint32_t(f.refs));
    for (const TestSource &s : w.sources) r.words.push_back(s.mRefCount);
    drawfx::gLog.push_back(std::move(r));
}

} // namespace mgfx
