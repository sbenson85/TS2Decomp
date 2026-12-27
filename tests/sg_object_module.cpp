// Differential tests for nTSSG::cObjectModule (src/sg/cObjectModule.*; lane 261123t). The creator 0x289680 builds the
// module on each side (the original's or ours), then a seeded run of operations goes through the module's own three
// vtables (the primary, the aggregate face at +0x34, the cIObjectModule face at +0x3c): messages of every type
// (DoMessage), objects added and removed, Flush, every slot of both faces, QueryInterface and the counts; the run ends
// with the last Release (either counted face) or the deleting destructor (either flag). Fakes: tests/sg_object_module_fx.h.
// After every operation the module's words (the tables mapped to the image's), its vectors' nodes, its message-id set, the
// dirty byte and the vtordisps are logged; with them the fakes' calls; at the end the deletes, the fakes' and views'
// counts and whether the partition records were freed. Both sides' logs must be the same.
//
// SG_ObjectModule_Slots runs the same operations on our module through the image's tables (written over ours at +0,
// +0x34 and +0x3c) against our own tables, every slot of all three first, and checks that none of our slots is the image's.
//
// Not compared: the tile arguments' fourth word (WorldTile's segments byte and padding): ours writes 0, the original
// leaves what the stack held; neither the world DB's CountObjects / IsInside nor 0x7e3690 reads it for these tiles.
// Narrowings (a demand beyond what the game ensures; docs/subsystems/scenegraph.md, SG-SCENE): the director always makes
// the node AddTSObject asks for (the original uses it unchecked); a floor / water change's data always answers its iid
// (likewise); a node always answers its 0x1d517d52 face (Flush uses it unchecked); the game mode object is present when a
// mode message reads it (unchecked); AddPending is never given null (the original counts it unchecked); an object's name is
// never null (cRZString's constructor reads it).
//
// RVAs verified here: the creator 0x289680, the constructor 0x288ca0, the destructor 0x288ef0, the deleting destructor
// 0x288ff0, QueryInterface 0x289ab0, Release 0x28a0b0, DoMessage 0x289220, Flush 0x289530, AddTSObject 0x289730,
// FlushPending 0x2899a0, RemoveTSObject 0x2899c0, GetModule 0x289210 (tested, no status entry: reached only through
// shared_vf_2891fd, folded with another class's, and a 4-byte body), Register 0x289710, Shutdown 0x28a3e0, Show 0x289a70,
// Hide 0x289650, AddPending 0x289060, RefreshNodes 0x28a280, UpdatePositions 0x28a360, SetNodesParameter 0x2891d0,
// SetNodesEnabled 0x289110, GetNodes 0x289010, RemoveObject 0x28a0d0, Refresh 0x28a610, Notify 0x28a2b0,
// RebuildFromDirector 0x28a1e0, RefreshById 0x28a450, RefreshTileObjects 0x289b30, CollectTileObjectIds 0x289dd0,
// ResetNodes 0x28a420, and ClassId 0x289700 (SG_ObjectModuleClassId).
// The vtordisp thunks (each reached through its table slot, ours against the image's in SG_ObjectModule_Slots): the
// aggregate face's QueryInterface 0x289a99, AddRef 0x289045, Release 0x28a096, AddTSObject 0x289727, FlushPending
// 0x28998a and RemoveTSObject 0x2899b4; cIObjectModule's Register 0x289706, Shutdown 0x28a3cc, Show 0x289a60, Hide
// 0x289639, AddPending 0x289050, RefreshNodes 0x28a26b, UpdatePositions 0x28a349, SetNodesParameter 0x2891ba and
// SetNodesEnabled 0x2890fd (GetNodes' thunk is 0x289010 above).
#include "code_patch.h"
#include "sg_object_module_fx.h"
#include "vtable_faces.h"

#include "sg/cObjectModule.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <set>

#define OM_TABLES(X)                                                                                                    \
    X(OmPrimary, "??_7cObjectModule@nTSSG@@6B@", 0xdb1ed0)                                                              \
    X(OmAggregate, "??_7cObjectModule@nTSSG@@6BcIEdithObjectModuleAggregate@1@@", 0xdb1eec)                             \
    X(OmFace, "??_7cObjectModule@nTSSG@@6BcIObjectModule@1@@", 0xdb1f2c)                                                \
    X(OmVbtable, "??_8cObjectModule@nTSSG@@7B01@@", 0xdb1f54)                                                           \
    X(OmFaceVbtable, "??_8cObjectModule@nTSSG@@7BcIObjectModule@1@@", 0xdb1f60)
VTFACES_TABLES(OM_TABLES);

namespace {

using namespace svcfx;
using namespace omfx;
using nTSSG::cObjectModule;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) && at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}
uint32_t VtWord(uint32_t w) { return VTFACES_MAP(OM_TABLES, w, w); }

enum Mode { kOriginal, kOursImageTables, kOurs };

// The module's aggregate face from the creator (the original's, or ours with the image's tables written over ours).
void *MakeModule(Mode mode)
{
    if (mode == kOriginal) return reinterpret_cast<void *(__cdecl *)()>(GameAddress<void>(0x289680))();
    void *const agg = nTSSG::cObjectModuleAdapters::Create();
    if (mode == kOursImageTables) {
        auto *const self = static_cast<uint8_t *>(agg) - cObjectModule::kAggregate;
        *reinterpret_cast<void **>(self) = GameAddress<void>(0xdb1ed0);
        *reinterpret_cast<void **>(self + 0x34) = GameAddress<void>(0xdb1eec);
        *reinterpret_cast<void **>(self + 0x3c) = GameAddress<void>(0xdb1f2c);
    }
    return agg;
}

// A NodeVector's nodes (the original's vector or ours: first, last, end).
void LogNodes(Blob &b, const uint8_t *vec)
{
    const auto first = Word(vec, 0), last = Word(vec, 4), end = Word(vec, 8);
    b.push_back((last - first) / 4);
    b.push_back((end - first) / 4);
    for (uint32_t at = first; at != last; at += 4) b.push_back(Norm(*reinterpret_cast<const uint32_t *>(uintptr_t(at))));
}

void LogObject(Blob &b, const uint8_t *self)
{
    b.push_back(VtWord(Word(self, 0)));
    b.push_back(VtWord(Word(self, 4)));
    b.push_back(VtWord(Word(self, 0x34)));
    b.push_back(VtWord(Word(self, 0x3c)));
    b.push_back(VtWord(Word(self, 0x40)));
    b.push_back(Word(self, 8));
    LogNodes(b, self + 0xc);
    LogNodes(b, self + 0x18);
    const auto &ids = *reinterpret_cast<const std::set<uint32_t> *>(self + 0x24);
    b.push_back(Word(self, 0x28));
    for (uint32_t id : ids) b.push_back(id);
    b.push_back(self[0x2c]);
    b.push_back(Word(self, 0x30));
    b.push_back(Word(self, 0x38));
}

constexpr uint32_t kTypes[] = {cObjectModule::kFloorChangeMessage,  cObjectModule::kLotObjectsMessage,
                               cObjectModule::kResetMessage,        cObjectModule::kFloorChange2Message,
                               cObjectModule::kPauseMessage,        cObjectModule::kModeMessage,
                               cObjectModule::kResumeMessage,       cObjectModule::kRefreshMessage,
                               cObjectModule::kModeDataMessage,     cObjectModule::kWaterChangeMessage};
constexpr unsigned kTypeCount = sizeof kTypes / sizeof kTypes[0];
const char *const kNames[] = {"Chair", "", "AVeryLongObjectNameOverFifteen", "lamp_01"};
constexpr uint32_t kObjectTypes[] = {2, 0x10, 4, 5, 7, 8, 9, 10, 11, 12, 13, 0x12, 0x13, 0, 1, 3, 6, 0x11, 0x77};
constexpr uint32_t kBools[] = {0, 1, 0x100, 0x101};
constexpr uint32_t kIds[] = {1, 2, 3, 0x10001, 0x7fff2};
constexpr uint32_t kIids[] = {0xba477a89, 1, 0xfa5896fa, 0x3a5896f3};

template <size_t N> uint32_t Pick(std::mt19937 &r, const uint32_t (&from)[N]) { return from[r() % N]; }
int32_t Small(std::mt19937 &r) { return int32_t(r() % 70) - 3; }

// Every answer of the fakes for the next operation (`type`: the message's, for the mode object's presence).
void DrawAnswers(std::mt19937 &r, uint32_t type)
{
    Draw &d = gDraw;
    for (unsigned &k : d.nodePick) k = r() % kNodes;
    d.nodeAt = 0;
    d.rebuild = r() % 4 != 0;
    d.enableBits = r() & 15;
    d.enableRet = Pick(r, kBools);
    for (int32_t &c : d.counts) c = r() % 5 ? int32_t(r() % 4) : 0;
    d.countAt = 0;
    for (uint32_t &v : d.inside) v = Pick(r, kBools);
    d.insideAt = 0;
    d.records = r() % 4;
    for (auto &t : d.tiles) t[0] = Small(r), t[1] = Small(r), t[2] = int32_t(r() % 4);
    for (int &k : d.tileObject) k = r() % 4 ? int(r() % kObjects) : -1;
    d.tileObjectAt = 0;
    d.objectAt = r() % 3 ? int(r() % kObjects) : -1;
    for (uint32_t &v : d.placed) v = Pick(r, kBools);
    d.placedAt = 0;
    for (float &f : d.position) f = float(int32_t(r() % 2000) - 1000) / 8.0f;
    for (int32_t &w : d.data) w = r() % 8 ? Small(r) : int32_t(r());
    std::memcpy(gData.w, d.data, sizeof d.data);
    d.messageQi = r() % 8 != 0;

    const bool modeMessage = type == cObjectModule::kModeMessage || type == cObjectModule::kModeDataMessage;
    F(fApp).ret[33] = modeMessage || r() % 4 ? P(&F(fMode)) : 0;
    F(fApp).ret[24] = r() % 3 ? P(&F(fLots)) : 0;
    F(fApp).ret[26] = r() % 4 ? P(&F(fHandler)) : 0;
    F(fMode).ret[17] = r() % 3 ? 3 : Pick(r, kIds);
    F(fMode).ret[31] = r() % 2 ? 1 : Pick(r, kIds);
    F(fLots).ret[43] = Pick(r, kBools);
    F(fInfo).ret[8] = P(kNames[r() % 4]);
    F(fInfo).ret[14] = r() % 5;
    F(fOwner).ret[43] = r() % 5;
    F(fMessage).ret[4] = type;
    F(fMessage).ret[9] = r();
    F(fMessage).ret[14] = r() % 3 ? 1 : r();
    for (View &v : gNodes) {
        v.ret[99] = Pick(r, kBools);
        v.ret[120] = r() % 3 ? P(&F(fOwner)) : 0;
    }
    for (View &v : gObjects) {
        v.answer[0] = r() % 4 ? r() % kNodes : ~0u;
        v.answer[1] = Pick(r, kBools);
        v.ret[7] = r() % 16;
        v.ret[13] = r();
        v.ret[47] = Pick(r, kIds);
        v.ret[98] = Pick(r, kObjectTypes);
    }
}

enum Op : unsigned {
    kDoMessage, kFlush, kQuery, kCounts,
    kAgg3, kAddObject, kFlushPending, kAgg6, kRemoveObject, kAgg8, kAgg9, kAgg10, kAgg11, kAgg12, kAgg13, kAgg14,
    kRegister, kShutdown, kShow, kHide, kAddPending, kRefreshNodes, kUpdatePositions, kSetParameter, kSetEnabled,
    kGetNodes, kOpCount
};

struct Faces {
    uint8_t *self, *agg, *face;
};

void RunOp(Blob &b, std::mt19937 &r, const Faces &f, unsigned op, cObjectModule::NodeVector &mine)
{
    uint32_t a[4] = {r(), r(), r(), r()};
    switch (op) {
    case kDoMessage: {
        a[0] = r() % 16 ? P(&F(fMessage)) : 0;
        Ev(vtfaces::CallSlot(f.self, 3, 1, a) & 0xff);
        break;
    }
    case kFlush: vtfaces::CallSlot(f.self, 5, 0, a); break;
    case kQuery: {
        uint8_t *const on = r() % 2 ? f.self : f.agg;
        void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
        a[0] = r() % 6 ? Pick(r, kIids) : r();
        a[1] = r() % 8 ? P(&out) : 0;
        Ev(vtfaces::CallSlot(on, 0, 2, a) & 0xff);
        Ev(NormOut(P(out)));
        // The reference QueryInterface added goes back through the primary face: the cIObjectModule face it may hand out
        // has no IUnknown slots of its own (its slot 2 is Show).
        if (a[1] && P(out) != 0x5e5e5e5e && out) Ev(vtfaces::CallSlot(f.self, 2, 0, a));
        break;
    }
    case kCounts: {
        uint8_t *const on = r() % 2 ? f.self : f.agg;
        Ev(vtfaces::CallSlot(on, 1, 0, a));
        Ev(vtfaces::CallSlot(r() % 2 ? f.self : f.agg, 2, 0, a));
        break;
    }
    case kAgg3: Ev(vtfaces::CallSlot(f.agg, 3, 4, a) & 0xff); break;
    case kAddObject:
        a[0] = P(&gObjects[r() % kObjects]);
        vtfaces::CallSlot(f.agg, 4, 1, a);
        break;
    case kFlushPending: vtfaces::CallSlot(f.agg, 5, 1, a); break;
    case kAgg6: vtfaces::CallSlot(f.agg, 6, 1, a); break;
    case kRemoveObject:
        a[0] = P(&gObjects[r() % kObjects]);
        vtfaces::CallSlot(f.agg, 7, 1, a);
        break;
    case kAgg8: Ev(vtfaces::CallSlot(f.agg, 8, 0, a) & 0xff); break;
    case kAgg9:
    case kAgg10:
    case kAgg11:
    case kAgg12: Ev(vtfaces::CallSlot(f.agg, op - kAgg9 + 9, 1, a) & 0xff); break;
    case kAgg13:
    case kAgg14: Ev(vtfaces::CallSlot(f.agg, op - kAgg13 + 13, 0, a) == P(f.self)); break;
    case kRegister: vtfaces::CallSlot(f.face, 0, 0, a); break;
    case kShutdown: vtfaces::CallSlot(f.face, 1, 0, a); break;
    case kShow: vtfaces::CallSlot(f.face, 2, 0, a); break;
    case kHide: vtfaces::CallSlot(f.face, 3, 0, a); break;
    case kAddPending:
        a[0] = P(&gNodes[r() % kNodes]); // never null (narrowing: see the header)
        vtfaces::CallSlot(f.face, 4, 1, a);
        break;
    case kRefreshNodes: vtfaces::CallSlot(f.face, 5, 0, a); break;
    case kUpdatePositions: vtfaces::CallSlot(f.face, 6, 0, a); break;
    case kSetParameter: vtfaces::CallSlot(f.face, 7, 1, a); break;
    case kSetEnabled:
        a[0] = r() % 3 ? (r() & ~0xffu) | (r() % 2) : r(); // random upper bytes: only the low byte is read
        vtfaces::CallSlot(f.face, 8, 1, a);
        break;
    case kGetNodes: {
        const unsigned target = r() % 4;
        if (target == 0 && r() % 2) {
            mine.clear();
            for (unsigned i = r() % 3; i; --i) mine.push_back(cObjectModule::NodeRef(
                                                   reinterpret_cast<nTSSG::cIPortalNode *>(&gNodes[r() % kNodes])));
        }
        a[0] = target <= 1 ? P(&mine) : target == 2 ? 0 : P(f.self + 0xc);
        vtfaces::CallSlot(f.face, 9, 1, a);
        LogNodes(b, reinterpret_cast<const uint8_t *>(&mine));
        break;
    }
    }
}

// One seed on one side. `sweep`: every operation once, in order, before the drawn ones.
void RunSide(Blob &b, Mode mode, uint32_t seed, shape::DeleteRecorder &deletes, bool sweep)
{
    ResetAll();
    std::mt19937 r(seed * 2654435761u + 29);
    Globals g;
    gFrameworkIndex = 0;
    BuildFakes();
    PlugCells(g);
    g.SetWord(0x10faf94, r() % 3 ? 0x81 : 0x1);

    auto *const agg = static_cast<uint8_t *>(MakeModule(mode));
    const Faces f{agg - cObjectModule::kAggregate, agg, agg - cObjectModule::kAggregate + cObjectModule::kFace};
    auto mine = std::make_unique<cObjectModule::NodeVector>(); // (heap blocks log by allocation order)
    uint32_t none[4] = {};
    Ev(vtfaces::CallSlot(agg, 1, 0, none)); // the creator leaves the count at 0
    LogObject(b, f.self);

    const unsigned ops = sweep ? kOpCount + r() % 24 : 4 + r() % 36;
    for (unsigned i = 0; i < ops; ++i) {
        unsigned op = sweep && i < kOpCount ? i : r() % (kOpCount + 12);
        if (op >= kOpCount) op = op % 3 == 0 ? kDoMessage : op % 3 == 1 ? kAddObject : kRemoveObject; // weighted
        const uint32_t type = r() % 8 ? kTypes[r() % kTypeCount] : r() % 4 ? r() : 0x8b + r() % 3;
        DrawAnswers(r, op == kDoMessage ? type : 0);
        Ev(0xc0de0000 | op);
        RunOp(b, r, f, op, *mine);
        LogObject(b, f.self);
    }

    // The end: the last Release (either counted face), or the deleting destructor (primary slot 4) with either flag.
    DrawAnswers(r, 0);
    const unsigned end = r() % 4;
    {
        difftest::NotCounted bookkeeping;
        gEv.reserve(gEv.size() + 0x4000); // the fakes' log does not grow (delete its buffer) inside the window
    }
    deletes.Release();
    deletes.Begin();
    uint32_t last = 0;
    if (end < 2) {
        for (uint32_t left = Word(f.self, 8); left > 1; --left) vtfaces::CallSlot(f.self, 2, 0, none);
        last = vtfaces::CallSlot(end ? f.agg : f.self, 2, 0, none);
    } else {
        none[0] = end == 3;
        vtfaces::CallSlot(f.self, 4, 1, none);
    }
    deletes.End();
    Ev(last);
    b.push_back(end);
    b.push_back(uint32_t(deletes.Count()));
    b.push_back(deletes.Deleted(f.self));
    b.push_back(deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, f.self, cObjectModule::kSize));
    if (end == 2) ::operator delete(f.self); // destroyed, not freed
    deletes.Release();

    mine.reset();
    b.insert(b.end(), gEv.begin(), gEv.end());
    CaptureFakes(b);
    CaptureViews(b);
    CaptureAllocated(b);
    gEv.clear();
}

} // namespace

DIFF_TEST(SG_ObjectModule, 0x289680)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    AllocatorScope allocator;
    Stands stands;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 600; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunSide(sides[0], kOriginal, seed, deletes, seed % 8 == 0);
        RunSide(sides[1], kOurs, seed, deletes, seed % 8 == 0);
        if (!Same(ctx, sides[0], sides[1], "ObjectModule", seed)) return;
    }
}

// Every slot of ours (6 primary, 15 aggregate, 10 cIObjectModule) is our own code, and each one (every slot first, then
// drawn operations) does on our module through our tables what the image's slot does through the image's tables.
DIFF_TEST(SG_ObjectModule_Slots, 0x288ff0)
{
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    {
        auto *const agg = static_cast<uint8_t *>(MakeModule(kOurs));
        uint8_t *const self = agg - cObjectModule::kAggregate;
        const unsigned counts[3] = {6, 15, 10};
        const uint32_t at[3] = {0, 0x34, 0x3c};
        for (unsigned t = 0; t < 3; ++t) {
            const auto *const table = *reinterpret_cast<void *const *const *>(self + at[t]);
            for (unsigned i = 0; i < counts[t]; ++i, ++ctx.cases)
                if (InImage(table[i])) ctx.Fail("table +%#x slot %u is the image's", at[t], i);
        }
        uint32_t flag[1] = {1};
        vtfaces::CallSlot(self, 4, 1, flag);
    }
    AllocatorScope allocator;
    Stands stands;
    shape::DeleteRecorder deletes;
    for (uint32_t seed = 1; seed <= 200; ++seed, ++ctx.cases) {
        Blob sides[2];
        RunSide(sides[0], kOursImageTables, seed, deletes, true);
        RunSide(sides[1], kOurs, seed, deletes, true);
        if (!Same(ctx, sides[0], sides[1], "ObjectModuleSlots", seed)) return;
    }
}

// The class id the nTSSG COM director registers (0x289700).
DIFF_TEST(SG_ObjectModuleClassId, 0x289700)
{
    const uint32_t theirs = ctx.Original<uint32_t(__cdecl *)()>(0x289700)(), ours = cObjectModule::ClassId();
    ++ctx.cases;
    if (theirs != ours) ctx.Fail("class id %#x, ours %#x", theirs, ours);
}
