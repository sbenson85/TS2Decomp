// Differential tests of cTSInventory and cTSInventoryToken (lane 261218f; src/ts/cTSInventory.h, cTSInventoryToken.h).
//
// Every call goes through the object's table, on both sides, so each side runs its own code from the entry: the
// original side's objects come from the image's factories (0x4e9b50 / 0x4eb300) or the image's constructor 0x4e8940
// on a test block, ours from Create / the Construct adapter. Route 1 builds ours with the hooked tables (the game's
// tables with our hook rows in place, tests/hooked_table.h), so the adapters run too and unhooked slots run the image's
// shared bodies on our objects.
//
//   TS_Inventory_Ops     two inventories (A, B), random calls of every slot of either (and of the tokens in them),
//                        the direct helpers (0x4e8510 / 0x4e8650 / 0x4e83c0 / 0x4e9c80, ReserveObjectIds 0x4eabf0),
//                        Read tapes per owner version and Write / Read round trips; the inventories and every live
//                        token dumped after each call; then destroyed by Release, or the deleting destructor (flags 1,
//                        or 0 and the block freed by the test).
//   TS_Inventory_Full    an inventory of 0x7fff tokens: CreateToken and TransferToken refuse, AddToken still adds.
//   TS_InventoryToken_Ops  one or two tokens, random calls of every slot, Read per owner version, Write, CopyFrom,
//                        QueryInterface, and the Release / deleting-destructor lifecycle.
//
// Fakes (tests/ts_services_fixture.h): the COM framework's GetClassObject (slot 3) makes the side's token (the image's
// factory or ours), the app's object-definition table (FindRecord: no definition for guid 0x102) and object table
// (DeleteObjectRecords), the persist system (FindSegment: group 0x11 the target segment, 0x22 the origin, others none;
// CopyRecord failing at a drawn call), the segments (as cTSPersistDBSegment answers them: IsWritable, the typed
// interface's GetKind, TestForRecord from a fixed hash of the key, Open / CreateNewRecord, DeleteRecord,
// GetResourceKeyList filling the drawn keys), a record (its streams by QueryInterface, as cGZDBRecord answers them),
// and the streams (each Set* logged by its width and kept as the tape; each Get* reads the next tape word; GetError a
// drawn word whose low byte alone decides; GetOwner a variant whose AsUint32Ref is the owner version).
//
// Deletes are recorded (shape::DeleteRecorder) around each call: a known object (an inventory or token) logs its
// registry index, any other block (the vectors' buffers) its size.
#include "code_patch.h"
#include "difftest.h"
#include "hooked_table.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cIGZPersistResourceKeyList.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

extern "C" const uint8_t ts2_cTSInventory_vftable;
extern "C" const uint8_t ts2_cTSInventoryToken_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSInventory_vftable=??_7cTSInventory@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSInventoryToken_vftable=??_7cTSInventoryToken@@6B@")

namespace {

using namespace svcfx;

const vtpair::Entry kInventoryPairs[] = {
    {"cTSInventory", 0xdcdb70u, []() -> const void * { return &ts2_cTSInventory_vftable; }},
    {"cTSInventoryToken", 0xdcdc44u, []() -> const void * { return &ts2_cTSInventoryToken_vftable; }},
};
REGISTER_VT_PAIRS(kInventoryPairs);

constexpr uint32_t kInventoryTable = 0xdcdb70, kTokenTable = 0xdcdc44;
enum : unsigned {
    kFwk, kApp, kDefs, kObjects, kDef, kPersist, kSeg, kTyped, kRecord, kOStream, kIStream, kVariant, kFilter, kOrigin,
};
enum : uint32_t { evOp = 0x70, evDelete = 0x71, evCreate = 0x72, evKey = 0x73, evPut = 0x74, evGet = 0x75 };

constexpr uint32_t kCounterType = 0x0f9f0c21; // the id counter's resource type (ReserveObjectIds)
constexpr uint32_t kNoDefGuid = 0x102;        // FindRecord answers null for it
constexpr uint32_t kTypedIid = 0x3b2271bb;    // cITSPersistDBSegment::kIid
constexpr uint32_t kOStreamIid = 0xc51b11cb, kIStreamIid = 0x051b11bd;

// ---- the side ----

int gSide;  // 0 original, 1 ours
int gRoute; // 0 factories, 1 constructor / hooked tables
shape::DeleteRecorder *gDeletes;

hookedtable::HookedTable &InventoryHooked()
{
    static hookedtable::HookedTable t(kInventoryTable, 51);
    return t;
}
hookedtable::HookedTable &TokenHooked()
{
    static hookedtable::HookedTable t(kTokenTable, 31);
    return t;
}

template <class Fn> Fn Image(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }
inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }

// Calls slot `slot` of `obj` (thiscall) with dword arguments.
template <class> using U = uint32_t;
template <class... A> uint32_t Call(const void *obj, unsigned slot, A... a)
{
    void *const *vt = *static_cast<void *const *const *>(obj);
    return reinterpret_cast<uint32_t(__thiscall *)(const void *, U<A>...)>(vt[slot])(obj, uint32_t(a)...);
}
// The same for a void slot: what it leaves in eax is not a result.
template <class... A> uint32_t Void(const void *obj, unsigned slot, A... a)
{
    Call(obj, slot, a...);
    return 0;
}

// ---- known objects: inventories and tokens, by registry index ----

struct Known {
    void *p;
    bool alive, token;
};
constexpr int kMaxKnown = 4096;
Known gKnown[kMaxKnown];
int gKnownCount;

int Register(void *p, bool token)
{
    if (gKnownCount == kMaxKnown) std::abort();
    gKnown[gKnownCount] = {p, true, token};
    return gKnownCount++;
}
int Find(uint32_t p)
{
    for (int i = gKnownCount - 1; i >= 0; --i)
        if (gKnown[i].alive && P(gKnown[i].p) == p) return i;
    return -1;
}
// A pointer's record: 0 null, 0x7e000000 | index a known object, otherwise its normalised word.
uint32_t Id(uint32_t p)
{
    if (!p) return 0;
    const int k = Find(p);
    return k >= 0 ? 0x7e000000u | unsigned(k) : Norm(p);
}

uint32_t W(const void *o, uint32_t off) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(o) + off); }
uint32_t H(const void *o, uint32_t off) { return *reinterpret_cast<const uint16_t *>(static_cast<const uint8_t *>(o) + off); }
uint32_t B8(const void *o, uint32_t off) { return static_cast<const uint8_t *>(o)[off]; }

// Whether the object's table is its class's on this side (route 1: ours is the hooked table).
uint32_t TableOk(const void *obj, uint32_t gameRva, hookedtable::HookedTable &hooked)
{
    const uint32_t word = W(obj, 0);
    if (gSide == 0) return vtpair::IsTableOf(word, vtpair::Side::Original, gameRva);
    if (gRoute == 1) return word == hooked.Word();
    return vtpair::IsTableOf(word, vtpair::Side::Ours, gameRva);
}

// A token from the side's factory (refcount 0), registered and logged.
void *NewToken()
{
    void *token;
    if (gSide == 0) {
        token = Image<void *(__cdecl *)()>(0x4eb300)();
    } else {
        token = cTSInventoryToken::Create();
        if (gRoute == 1) *static_cast<uint32_t *>(token) = TokenHooked().Word();
    }
    Ev(evCreate);
    Ev(uint32_t(Register(token, true)));
    return token;
}

// An inventory (refcount 0) by the route: the factory, or the constructor on a test block.
void *NewInventory()
{
    void *inv;
    if (gRoute == 0) {
        inv = gSide == 0 ? Image<void *(__cdecl *)()>(0x4e9b50)() : static_cast<void *>(cTSInventory::Create());
    } else {
        inv = ::operator new(0x30);
        if (gSide == 0) {
            Image<void *(__thiscall *)(void *)>(0x4e8940)(inv);
        } else {
            cTSInventoryAdapters::Construct(static_cast<cTSInventory *>(inv), nullptr);
            *static_cast<uint32_t *>(inv) = InventoryHooked().Word();
        }
    }
    Register(inv, false);
    return inv;
}

// ---- fake state ----

uint32_t gAcceptGuid;   // the filter accepts tokens of this guid
uint32_t gWritable = 1; // segment IsWritable
uint32_t gTypedOk = 1;  // the segment answers the typed interface
uint32_t gKind = 1;     // its GetKind
uint32_t gCounterExists; // TestForRecord of the id counter
uint32_t gOpenOk = 1, gCreateOk = 1, gStreamOk = 1;
uint32_t gNext;         // the counter record's next id
int gCopyCalls, gCopyFailAt = -1;
uint32_t gError;        // the streams' GetError
uint32_t gVersion;      // the owner version (the variant's AsUint32Ref)
std::vector<uint32_t> gTape, gWritten;
std::vector<uint32_t> gInventoryWrite; // the last inventory Write's words (the id counter's record writes go to gWritten too)
size_t gPos;
std::vector<cGZPersistResourceKey> gKeys;

void LogKey(const void *key)
{
    const auto *w = static_cast<const uint32_t *>(key);
    Ev(evKey);
    for (int i = 0; i < 4; ++i) Ev(w[i]);
}

// The framework's GetClassObject(clsid, iid, out): the token class alone (as the COM director registers it).
// Stores an object pointer through a call's out-parameter address.
void SetOut(uint32_t address, void *value) { std::memcpy(reinterpret_cast<void *>(address), &value, sizeof value); }
uint32_t GetClassObject(Obj *, uint32_t *a)
{
    if (a[0] != cTSInventoryToken::kClassId) return 0;
    void *token = NewToken();
    return Call(token, 0, a[1], a[2]) & 0xff; // its QueryInterface, as the director does
}
uint32_t FindRecord(Obj *, uint32_t *a) { return a[0] == kNoDefGuid ? 0 : P(&F(kDef)); }
// FindSegment(key, iid, out): cTSPersistSystem answers the segment AddRef'd.
uint32_t FindSegment(Obj *, uint32_t *a)
{
    LogKey(reinterpret_cast<const void *>(a[0]));
    const uint32_t group = reinterpret_cast<const uint32_t *>(a[0])[1];
    Obj *seg = group == 0x11 ? &F(kSeg) : group == 0x22 ? &F(kOrigin) : nullptr;
    SetOut(a[2], seg);
    if (seg) ++seg->refs;
    return seg != nullptr;
}
uint32_t CopyRecord(Obj *, uint32_t *a)
{
    LogKey(reinterpret_cast<const void *>(a[0]));
    LogKey(reinterpret_cast<const void *>(a[2]));
    return gCopyCalls++ == gCopyFailAt ? 0 : 1;
}
uint32_t SegmentQI(Obj *, uint32_t *a)
{
    if (a[0] == kTypedIid && gTypedOk) {
        SetOut(a[1], &F(kTyped));
        ++F(kTyped).refs;
        return 1;
    }
    SetOut(a[1], nullptr);
    return 0;
}
// TestForRecord(key): the counter by gCounterExists, other keys by a fixed hash (most exist).
uint32_t TestForRecord(Obj *, uint32_t *a)
{
    const auto *k = reinterpret_cast<const cGZPersistResourceKey *>(a[0]);
    LogKey(k);
    if (k->type == kCounterType) return gCounterExists;
    return ((k->type ^ k->instance * 7 ^ k->resource * 13 ^ k->group) % 5) != 0;
}
uint32_t OpenRecord(Obj *, uint32_t *a)
{
    LogKey(reinterpret_cast<const void *>(a[0]));
    SetOut(a[1], gOpenOk ? &F(kRecord) : nullptr);
    if (gOpenOk) ++F(kRecord).refs;
    {
        difftest::NotCounted bookkeeping;
        gTape = {4, gNext};
    }
    gPos = 0;
    return gOpenOk;
}
uint32_t CreateRecord(Obj *, uint32_t *a)
{
    LogKey(reinterpret_cast<const void *>(a[0]));
    SetOut(a[1], gCreateOk ? &F(kRecord) : nullptr);
    if (gCreateOk) ++F(kRecord).refs;
    return gCreateOk;
}
uint32_t DeleteRecord(Obj *, uint32_t *a)
{
    LogKey(reinterpret_cast<const void *>(a[0]));
    return 1;
}
uint32_t GetKeys(Obj *, uint32_t *a)
{
    auto *list = reinterpret_cast<cIGZPersistResourceKeyList *>(a[0]);
    for (const cGZPersistResourceKey &k : gKeys) list->push_back(k);
    return 1;
}
uint32_t RecordQI(Obj *, uint32_t *a)
{
    Obj *stream = !gStreamOk ? nullptr : a[0] == kOStreamIid ? &F(kOStream) : a[0] == kIStreamIid ? &F(kIStream) : nullptr;
    SetOut(a[1], stream);
    if (stream) ++stream->refs;
    return stream != nullptr;
}
constexpr uint32_t Width(unsigned slot) { return slot <= 5 ? 1 : slot <= 7 ? 2 : 4; }
constexpr uint32_t Mask(unsigned slot) { return Width(slot) == 4 ? ~0u : (1u << (8 * Width(slot))) - 1; }
template <unsigned Slot> uint32_t Put(Obj *, uint32_t *a)
{
    const uint32_t v = a[0] & Mask(Slot);
    Ev(evPut);
    Ev(v);
    difftest::NotCounted bookkeeping;
    gWritten.push_back(v);
    return 1;
}
template <unsigned Slot> uint32_t Get(Obj *, uint32_t *a)
{
    const uint32_t v = gPos < gTape.size() ? gTape[gPos] : 0;
    ++gPos;
    std::memcpy(reinterpret_cast<void *>(a[0]), &v, Width(Slot));
    Ev(evGet);
    Ev(v & Mask(Slot));
    return 1;
}
uint32_t Accept(Obj *, uint32_t *a)
{
    Ev(Id(a[0]));
    return W(reinterpret_cast<const void *>(a[0]), 8) == gAcceptGuid;
}

void SetupFakes()
{
    F(kFwk).Set(3, "ddx", 0, &GetClassObject); // out: the token, logged by its creation
    F(kApp).Set(24, "", &F(kDefs));
    F(kApp).Set(26, "", &F(kObjects));
    F(kDefs).Set(14, "d", 0, &FindRecord);
    F(kObjects).Set(90, "ddp");
    F(kPersist).Set(34, "xdx", 0, &FindSegment); // key logged, out written
    F(kPersist).Set(37, "xpxp", 0, &CopyRecord); // keys logged
    for (unsigned seg : {kSeg, kOrigin}) {
        F(seg).Set(0, "dx", 0, &SegmentQI); // out written
        F(seg).Set(8, "", 0, [](Obj *, uint32_t *) { return gWritable; });
        F(seg).Set(10, "", 1);
        F(seg).Set(19, "xp", 0, &GetKeys); // the list: filled
        F(seg).Set(20, "x", 0, &TestForRecord); // key logged
        F(seg).Set(22, "xxd", 0, &OpenRecord);  // key logged, out written
        F(seg).Set(23, "xx", 0, &CreateRecord); // key logged, out written
        F(seg).Set(24, "p", 1);
        F(seg).Set(26, "x", 0, &DeleteRecord); // key logged
    }
    F(kTyped).Set(6, "", 0, [](Obj *, uint32_t *) { return gKind; });
    F(kRecord).Set(0, "dx", 0, &RecordQI); // out written
    F(kRecord).Set(13, "d", 1);
    F(kOStream).Set(3, "", 1);
    F(kOStream).Set(4, "x", 0, &Put<4>); // the value: logged by its width
    F(kOStream).Set(5, "x", 0, &Put<5>);
    F(kOStream).Set(6, "x", 0, &Put<6>);
    F(kOStream).Set(7, "x", 0, &Put<7>);
    F(kOStream).Set(8, "x", 0, &Put<8>);
    F(kOStream).Set(9, "x", 0, &Put<9>);
    F(kIStream).Set(4, "x", 0, &Get<4>); // the out: written, its value logged
    F(kIStream).Set(5, "x", 0, &Get<5>);
    F(kIStream).Set(6, "x", 0, &Get<6>);
    F(kIStream).Set(7, "x", 0, &Get<7>);
    F(kIStream).Set(8, "x", 0, &Get<8>);
    F(kIStream).Set(9, "x", 0, &Get<9>);
    for (unsigned s : {kOStream, kIStream}) F(s).Set(18, "", 0, [](Obj *, uint32_t *) { return gError; });
    F(kIStream).Set(20, "", &F(kVariant));
    F(kVariant).Set(78, "", 0, [](Obj *, uint32_t *) { return P(&gVersion); });
    F(kFilter).Set(0, "x", 0, &Accept); // the token: logged by its registry index
}

// ---- dumps ----

void DumpToken(Blob &b, const void *t)
{
    b.push_back(TableOk(t, kTokenTable, TokenHooked()));
    b.push_back(W(t, 4));
    b.push_back(W(t, 8));
    b.push_back(H(t, 0xc));
    b.push_back(H(t, 0xe));
    const auto *first = reinterpret_cast<const uint16_t *>(W(t, 0x10));
    const auto *last = reinterpret_cast<const uint16_t *>(W(t, 0x14));
    b.push_back(uint32_t(last - first));
    for (const uint16_t *p = first; p != last; ++p) b.push_back(*p);
    b.push_back(H(t, 0x1c));
    b.push_back(W(t, 0x20));
}
void DumpList(Blob &b, const void *inv, uint32_t off)
{
    const auto *first = reinterpret_cast<const uint32_t *>(W(inv, off));
    const auto *last = reinterpret_cast<const uint32_t *>(W(inv, off + 4));
    const size_t n = size_t(last - first);
    b.push_back(uint32_t(n));
    for (size_t i = 0; i < n; ++i)
        if (i < 24 || i + 2 >= n) b.push_back(Id(first[i]));
}
void DumpInventory(Blob &b, const void *inv)
{
    b.push_back(TableOk(inv, kInventoryTable, InventoryHooked()));
    b.push_back(W(inv, 4));
    b.push_back(B8(inv, 8));
    b.push_back(B8(inv, 9));
    b.push_back(H(inv, 0xa));
    b.push_back(H(inv, 0xc));
    b.push_back(Id(W(inv, 0x10)));
    DumpList(b, inv, 0x14);
    DumpList(b, inv, 0x20);
    b.push_back(W(inv, 0x2c));
}
void DumpKnown(Blob &b)
{
    for (int i = 0; i < gKnownCount; ++i) {
        if (!gKnown[i].alive) continue;
        b.push_back(uint32_t(i));
        if (gKnown[i].token) DumpToken(b, gKnown[i].p);
        else DumpInventory(b, gKnown[i].p);
    }
}
// The deletes of the last call: known objects by index (and dead from here), other blocks by size.
void LogDeletes(Blob &b)
{
    shape::DeleteRecorder &d = *gDeletes;
    if (d.Overflowed()) b.push_back(0xdead0f10);
    for (int i = 0; i < d.Count(); ++i) {
        b.push_back(evDelete);
        const int k = Find(P(d.At(i).block));
        if (k >= 0) {
            b.push_back(1);
            b.push_back(uint32_t(k));
            gKnown[k].alive = false;
        } else {
            b.push_back(0);
            b.push_back(d.At(i).size);
        }
    }
    d.Release();
}

// Runs one call in the delete window and logs its id, result, events and deletes, then every live object.
template <class Fn> void Op(Blob &b, uint32_t id, Fn &&fn)
{
    gDeletes->Begin();
    const uint32_t r = fn();
    gDeletes->End();
    b.push_back(evOp);
    b.push_back(id);
    b.push_back(r);
    b.insert(b.end(), gEv.begin(), gEv.end());
    gEv.clear();
    LogDeletes(b);
    DumpKnown(b);
    CaptureFakes(b);
}

void StartSide(int side, int route)
{
    gSide = side;
    gRoute = route;
    ResetAll();
    // The test's own vectors grow inside a call's delete window, so each side starts them afresh at the same capacity:
    // a growth is then logged on both sides alike.
    Blob().swap(gEv);
    gEv.reserve(1 << 16);
    SetupFakes();
    gKnownCount = 0;
    gAcceptGuid = 0x100;
    gWritable = gTypedOk = gKind = 1;
    gCounterExists = 0;
    gOpenOk = gCreateOk = gStreamOk = 1;
    gNext = 1000;
    gCopyCalls = 0;
    gCopyFailAt = -1;
    gError = 0;
    gVersion = 0xcb;
    gTape.clear();
    std::vector<uint32_t>().swap(gWritten);
    gInventoryWrite.clear();
    gWritten.reserve(1 << 14);
    gTape.reserve(1 << 14);
    gPos = 0;
    gKeys.clear();
}

// ---- draws ----

struct Draw {
    std::mt19937 rng;
    explicit Draw(uint32_t seed) : rng(seed) {}
    uint32_t R(uint32_t n) { return rng() % n; }
    template <class T, size_t N> T Pick(const T (&a)[N]) { return a[R(N)]; }
    bool Coin() { return R(2) != 0; }
};

const uint32_t kGuids[] = {0x100, 0x101, kNoDefGuid, 0xef5079e1};
const uint32_t kFlags[] = {0, 1, 4, 5, 0x8001};
const uint32_t kValues[] = {0, 1, 4, 5, 0xffff, 0x8001};
const uint32_t kCategories[] = {0, 1, 0xffff};
const uint32_t kKeys[] = {0, 1, 0x8001};
const uint32_t kCounts[] = {0xffffffff, 0, 1, 3, 0x7ffe, 0x7fff};
const uint32_t kGroups[] = {0, 0x11, 0x22, 0x33};
const uint32_t kIds[] = {0, 5, 1000, 1001, 2000};
const uint32_t kNexts[] = {0, 999, 1000, 1500, 2500};
const uint32_t kVersions[] = {0xb0, 0xb4, 0xbd, 0xbe, 0xc2, 0xcb};
const uint32_t kErrors[] = {0, 0, 0, 1, 0x100};
const uint32_t kObjectTypes[] = {0xaf74f8cd, 0xaf74f8e0, 0x4f6fd33d, 0x12345678};

size_t ListSize(const void *inv, uint32_t off) { return (W(inv, off + 4) - W(inv, off)) / 4; }
uint32_t Index(Draw &d, size_t n)
{
    const uint32_t picks[] = {0xffffffff, 0, 1, uint32_t(n) - 1, uint32_t(n), uint32_t(n) + 1, 0x7fff, uint32_t(d.R(8))};
    return d.Pick(picks);
}
// An index into the list (an existing element), or -1 when it is empty.
int Existing(Draw &d, const void *inv, uint32_t off)
{
    const size_t n = ListSize(inv, off);
    return n ? int(d.R(uint32_t(n))) : -1;
}
void *ElementAt(const void *inv, uint32_t off, int i) { return reinterpret_cast<void *>(reinterpret_cast<uint32_t *>(W(inv, off))[i]); }

// A token from the factory with drawn fields, held by the test (refcount 1).
void *MakeToken(Draw &d, bool entry)
{
    void *t = NewToken();
    Call(t, 1);
    Call(t, 7, d.Pick(kGuids));
    Call(t, 9, d.Pick(kFlags));
    Call(t, 14, d.Pick(kValues));
    Call(t, 16, d.Pick(kCategories));
    Call(t, 28, d.Pick(kIds));
    const uint32_t props = entry ? (d.R(5) ? 2 : d.R(4)) : d.R(4);
    for (uint32_t i = 0; i < props; ++i) Call(t, 20, i == 1 && entry ? d.Pick(kKeys) : d.Pick(kCounts));
    return t;
}

// A token's stream words, in the order its Read takes them at owner version `version`.
void PushToken(Draw &d, std::vector<uint32_t> &t, uint32_t version, bool entry)
{
    t.push_back(d.Pick(kGuids));
    t.push_back(d.Pick(kFlags));
    if (version >= 0xc2) {
        t.push_back(d.Pick(kValues));
        t.push_back(d.Pick(kIds));
        if (version >= 0xcb) t.push_back(d.Pick(kCategories));
    } else if (version >= 0xb4) {
        t.push_back(d.Pick(kIds));
    }
    const uint32_t n = entry ? d.R(4) : d.R(3);
    t.push_back(n);
    for (uint32_t i = 0; i < n; ++i) t.push_back(i == 1 ? d.Pick(kKeys) : d.Pick(kCounts));
}
void InventoryTape(Draw &d, uint32_t version)
{
    std::vector<uint32_t> &t = gTape;
    t.clear();
    if (version >= 0xbe) {
        const uint32_t stream[] = {0xb0, 0xbd, 0xbe, 0xcb};
        t.push_back(d.Pick(stream));
    }
    const uint32_t entries = d.R(4);
    t.push_back(entries);
    for (uint32_t i = 0; i < entries; ++i) PushToken(d, t, version, true);
    const uint32_t tokens = d.R(5);
    t.push_back(tokens);
    for (uint32_t i = 0; i < tokens; ++i) PushToken(d, t, version, false);
    if (d.R(8) == 0) t.resize(d.R(uint32_t(t.size()) + 1)); // cut short: the rest reads 0
    gPos = 0;
}

void DrawSegments(Draw &d)
{
    gWritable = d.R(6) != 0;
    gTypedOk = d.R(4) != 0;
    gKind = d.R(6) ? 1 : d.R(3);
    gCounterExists = d.Coin();
    gOpenOk = d.R(8) != 0;
    gCreateOk = d.R(8) != 0;
    gStreamOk = d.R(10) != 0;
    gNext = d.Pick(kNexts);
    gCopyCalls = 0;
    gCopyFailAt = d.R(3) ? -1 : int(d.R(3));
}

// The source token's resource keys for TransferToken: the object's own (by type and instance), and others.
void DrawKeys(Draw &d, uint32_t objectId)
{
    gKeys.clear();
    const uint32_t n = d.R(5);
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t ids[] = {objectId, objectId, objectId + 1, 5};
        gKeys.push_back({d.Pick(kObjectTypes), d.Pick(kGroups), d.Pick(ids), d.R(3)});
    }
}

// An iterator slot: the out pointer passed first; logs whether it was returned and the element's index.
uint32_t Iter(Blob &, const void *obj, unsigned slot, uint32_t listOff, uint32_t elem, uint32_t a0 = 0, uint32_t a1 = 0,
              uint32_t a2 = 0, uint32_t a3 = 0, uint32_t a4 = 0, uint32_t a5 = 0, int args = 0)
{
    uint32_t out = 0x5e5e5e5e;
    uint32_t r;
    switch (args) {
    case 0: r = Call(obj, slot, P(&out)); break;
    case 1: r = Call(obj, slot, P(&out), a0); break;
    case 2: r = Call(obj, slot, P(&out), a0, a1); break;
    case 5: r = Call(obj, slot, P(&out), a0, a1, a2, a3, a4); break;
    default: r = Call(obj, slot, P(&out), a0, a1, a2, a3, a4, a5); break;
    }
    Ev(r == P(&out));
    return (out - W(obj, listOff)) / elem;
}

// ---- the inventory ops ----

void InventoryOp(Blob &b, Draw &d, void *inv, void *other, int opIndex)
{
    const uint32_t op = d.R(56);
    const size_t nt = ListSize(inv, 0x14), ne = ListSize(inv, 0x20);
    b.push_back(uint32_t(opIndex));
    if (d.R(10) == 0) gError = d.Pick(kErrors);
    else gError = 0;
    // half the calls start clean, so a call that marks the inventory dirty shows it
    if (d.Coin()) {
        Void(inv, 11, 0u);
        Void(inv, 12, 0u);
    }
    switch (op) {
    case 0: {
        const uint32_t kinds[] = {0, 1, 2, 0xffff};
        const uint32_t kind = d.Pick(kinds), id = d.Pick(kinds);
        return Op(b, op, [&] { return Void(inv, 6, kind, id); });
    }
    case 1: return Op(b, op, [&] { return Call(inv, 7) & 0xffff; });
    case 2: return Op(b, op, [&] { return Call(inv, 8) & 0xffff; });
    case 3: {
        const uint32_t del = d.Coin();
        return Op(b, op, [&] { return Void(inv, 9, del); });
    }
    case 4: return Op(b, op, [&] { return Void(inv, 10); });
    case 5: {
        const uint32_t v = d.R(3);
        return Op(b, op, [&] { return Void(inv, 11, v); });
    }
    case 6: {
        const uint32_t v = d.R(3);
        return Op(b, op, [&] { return Void(inv, 12, v); });
    }
    case 7: return Op(b, op, [&] { return Call(inv, 13) & 0xff; });
    case 8: return Op(b, op, [&] { return Call(inv, 14) & 0xff; });
    case 9:
    case 10: { // AddToken: a new token, or one already in either inventory
        const int e = d.Coin() ? Existing(d, other, 0x14) : -1;
        return Op(b, op, [&] {
            void *t = e >= 0 ? ElementAt(other, 0x14, e) : MakeToken(d, false);
            if (e >= 0) Call(t, 1);
            const uint32_t r = Call(inv, 15, P(t)) & 0xffff;
            Call(t, 2);
            return r;
        });
    }
    case 11: {
        const uint32_t g = d.Pick(kGuids), f = d.Pick(kFlags), c = d.Pick(kCategories);
        return Op(b, op, [&] { return Call(inv, 16, g, f, c); });
    }
    case 12: {
        const uint32_t g = d.Pick(kGuids);
        return Op(b, op, [&] { return Call(inv, 17, g) & 0xff; });
    }
    case 13: {
        const uint32_t g = d.Pick(kGuids), v = d.Pick(kValues), m = d.Pick(kValues), c = d.Pick(kCategories);
        return Op(b, op, [&] { return Call(inv, 18, g, v, m, c) & 0xff; });
    }
    case 14: return Op(b, op, [&] { return Call(inv, 19) & 0xff; });
    case 15: {
        const uint32_t i = Index(d, nt);
        return Op(b, op, [&] { return Call(inv, 20, i) & 0xff; });
    }
    case 16: {
        const uint32_t i = Index(d, nt);
        return Op(b, op, [&] { return Iter(b, inv, 21, 0x14, 4, i, 0, 0, 0, 0, 0, 1); });
    }
    case 17: { // MoveTokenUp: an index out of range reads the list's end in both versions (undefined), so 0 or one in it
        const uint32_t i = nt ? d.R(uint32_t(nt)) : 0;
        return Op(b, op, [&] { return Call(inv, 22, i) & 0xff; });
    }
    case 18: { // MoveTokenDown: on an empty list the original crashes for any index but -1 (ours refuses), so -1 there
        const uint32_t i = nt ? Index(d, nt) : 0xffffffff;
        return Op(b, op, [&] { return Call(inv, 23, i) & 0xff; });
    }
    case 19: {
        const uint32_t s = Index(d, nt), v = d.Pick(kValues), m = d.Pick(kValues), bk = d.Coin(), c = d.Pick(kCategories);
        return Op(b, op, [&] { return Iter(b, inv, 24, 0x14, 4, s, v, m, bk, c, 0, 5); });
    }
    case 20: {
        const uint32_t g = d.Pick(kGuids), s = Index(d, nt), v = d.Pick(kValues), m = d.Pick(kValues), bk = d.Coin(),
                       c = d.Pick(kCategories);
        return Op(b, op, [&] {
            uint32_t out = 0x5e5e5e5e;
            const uint32_t r = Call(inv, 25, P(&out), g, s, v, m, bk, c);
            Ev(r == P(&out));
            return (out - W(inv, 0x14)) / 4;
        });
    }
    case 21: {
        gAcceptGuid = d.Pick(kGuids);
        return Op(b, op, [&] { return Id(Call(inv, 26, P(&F(kFilter)))); });
    }
    case 22: {
        const uint32_t i = Index(d, nt);
        return Op(b, op, [&] { return Id(Call(inv, 27, i)); });
    }
    case 23: return Op(b, op, [&] { return Iter(b, inv, 28, 0x14, 4); });
    case 24: return Op(b, op, [&] { return Iter(b, inv, 29, 0x14, 4); });
    case 25: {
        const uint32_t v = d.Pick(kValues), m = d.Pick(kValues), c = d.Pick(kCategories);
        return Op(b, op, [&] { return Call(inv, 30, v, m, c); });
    }
    case 26: return Op(b, op, [&] { return Call(inv, 31); });
    case 27:
    case 28: // AddEntry: a new entry
        return Op(b, op, [&] {
            void *t = MakeToken(d, true);
            const uint32_t r = Call(inv, 32, P(t)) & 0xff;
            Call(t, 2);
            return r;
        });
    case 29: {
        const uint32_t g = d.Pick(kGuids), k = d.Pick(kKeys), f = d.Pick(kFlags), c = d.Pick(kCounts);
        return Op(b, op, [&] { return Call(inv, 33, g, k, f, c) & 0xff; });
    }
    case 30: {
        const uint32_t g = d.Pick(kGuids), k = d.Pick(kKeys), c = d.Pick(kCounts);
        return Op(b, op, [&] { return Call(inv, 34, g, k, c) & 0xff; });
    }
    case 31: {
        const uint32_t g = d.Pick(kGuids), k = d.Pick(kKeys);
        return Op(b, op, [&] { return Call(inv, 35, g, k) & 0xff; });
    }
    case 32: {
        const uint32_t i = Index(d, ne);
        return Op(b, op, [&] { return Call(inv, 36, i) & 0xff; });
    }
    case 33: {
        const uint32_t g = d.Pick(kGuids), k = d.Pick(kKeys);
        return Op(b, op, [&] { return Iter(b, inv, 37, 0x20, 4, g, k, 0, 0, 0, 0, 2); });
    }
    case 34: {
        const uint32_t keys[] = {0, 1, 0x8001, 0xffff8001, 0x10001};
        // FindEntryByKey: the original starts its walk at after + 1 unchecked, so an `after` past the last entry walks off
        // the list's end (undefined); a negative one or an existing entry's index (the last: nothing after it).
        const uint32_t negatives[] = {0xffffffff, 0xffff8000, 0xfffffffe};
        const uint32_t k = d.Pick(keys), a = ne && d.Coin() ? d.R(uint32_t(ne)) : d.Pick(negatives);
        return Op(b, op, [&] { return Iter(b, inv, 38, 0x20, 4, k, a, 0, 0, 0, 0, 2); });
    }
    case 35: {
        const uint32_t i = Index(d, ne);
        return Op(b, op, [&] { return Iter(b, inv, 39, 0x20, 4, i, 0, 0, 0, 0, 0, 1); });
    }
    case 36: { // MoveEntryUp: as MoveTokenUp
        const uint32_t i = ne ? d.R(uint32_t(ne)) : 0;
        return Op(b, op, [&] { return Call(inv, 40, i) & 0xff; });
    }
    case 37: { // MoveEntryDown: -1 alone on an empty list, as for MoveTokenDown
        const uint32_t i = ne ? Index(d, ne) : 0xffffffff;
        return Op(b, op, [&] { return Call(inv, 41, i) & 0xff; });
    }
    case 38: return Op(b, op, [&] { return Iter(b, inv, 42, 0x20, 4); });
    case 39: return Op(b, op, [&] { return Iter(b, inv, 43, 0x20, 4); });
    case 40: return Op(b, op, [&] { return Call(inv, 44); });
    case 41: {
        const uint32_t g = d.Pick(kGroups);
        return Op(b, op, [&] { return Void(inv, 45, g); });
    }
    case 42: return Op(b, op, [&] { return Call(inv, 46); });
    case 43: { // ValidateTokens: a drawn set of known ids, each out null or set
        DrawSegments(d);
        const uint32_t preset[] = {5, 1000, 1001};
        const uint32_t known = d.R(8);
        const uint32_t outs = d.R(8);
        return Op(b, op, [&] {
            KnownResourceIds ids;
            for (int i = 0; i < 3; ++i)
                if (known >> i & 1) ids.insert(int32_t(preset[i]));
            int32_t dup = 0x5e5e, miss = 0x5e5e, res = 0x5e5e;
            Call(inv, 47, P(&ids), outs & 1 ? P(&dup) : 0, outs & 2 ? P(&miss) : 0, outs & 4 ? P(&res) : 0);
            Ev(uint32_t(dup));
            Ev(uint32_t(miss));
            Ev(uint32_t(res));
            Ev(uint32_t(ids.size()));
            for (int32_t id : ids) Ev(uint32_t(id));
            return 0u;
        });
    }
    case 44:
    case 45: { // TransferToken from the other inventory (or itself)
        DrawSegments(d);
        void *from = d.R(5) ? other : inv;
        const size_t n = ListSize(from, 0x14);
        const int e = Existing(d, from, 0x14);
        const uint32_t i = d.R(4) && e >= 0 ? uint32_t(e) : Index(d, n);
        DrawKeys(d, e >= 0 && i == uint32_t(e) ? W(ElementAt(from, 0x14, e), 0x20) : 5);
        const uint32_t copy = d.Coin(), move = d.R(4) != 0;
        return Op(b, op, [&] { return Call(inv, 48, P(from), i, copy, move) & 0xff; });
    }
    case 46: {
        void *from = d.R(5) ? other : inv;
        const size_t n = ListSize(from, 0x20);
        const int e = Existing(d, from, 0x20);
        const uint32_t i = d.R(4) && e >= 0 ? uint32_t(e) : Index(d, n);
        return Op(b, op, [&] { return Call(inv, 49, P(from), i) & 0xff; });
    }
    case 47:
        if (d.R(3) == 0) gError = d.Pick(kErrors); // the error's low byte alone decides
        Op(b, op, [&] {
            gWritten.clear();
            return Call(inv, 3, P(&F(kOStream))) & 0xff;
        });
        gInventoryWrite = gWritten;
        return;
    case 48: { // Read: a drawn tape, or the last Write's
        gVersion = d.Pick(kVersions);
        if (!gInventoryWrite.empty() && d.Coin()) {
            gVersion = 0xcb;
            gTape = gInventoryWrite;
            gPos = 0;
        } else {
            InventoryTape(d, gVersion);
        }
        return Op(b, op, [&] { return Call(inv, 4, P(&F(kIStream))) & 0xff; });
    }
    case 49: return Op(b, op, [&] { return Call(inv, 5); });
    case 50: { // QueryInterface
        const uint32_t iids[] = {1, cITSInventory::kInterfaceId, 0xe4fda3d4, 0x12345, 0};
        const uint32_t iid = d.Pick(iids);
        return Op(b, op, [&] {
            uint32_t out = 0x5e5e5e5e;
            const uint32_t r = Call(inv, 0, iid, P(&out)) & 0xff;
            Ev(out == 0x5e5e5e5e ? 0x5e5e5e5e : Id(out));
            if (r) Call(inv, 2);
            return r;
        });
    }
    case 51: { // ReserveObjectIds 0x4eabf0, with or without the segment
        DrawSegments(d);
        const uint32_t counts[] = {0, 1, 5, 0xffffffff};
        const uint32_t c = d.Pick(counts), g = d.Pick(kGroups), seg = d.R(3) ? 0 : P(&F(kSeg));
        return Op(b, op, [&] {
            if (gSide == 0) return uint32_t(Image<int32_t(__cdecl *)(int32_t, uint32_t, void *)>(0x4eabf0)(int32_t(c), g, reinterpret_cast<void *>(seg)));
            return uint32_t(cTSInventory::ReserveObjectIds(int32_t(c), g, reinterpret_cast<cIGZPersistDBSegment *>(seg)));
        });
    }
    case 52: { // the removal helpers, called directly
        const uint32_t which = d.R(3);
        const uint32_t g = d.Pick(kGuids), v = d.Pick(kValues), m = d.Pick(kValues), c = d.Pick(kCategories);
        auto *self = static_cast<cTSInventory *>(inv);
        return Op(b, op, [&]() -> uint32_t {
            using A = cTSInventoryAdapters;
            if (which == 0) {
                const cTSInventory::HasGuid t{g};
                if (gSide == 0) return Image<bool(__fastcall *)(void *, void *, cTSInventory::HasGuid)>(0x4e8510)(inv, nullptr, t);
                return A::RemoveTokensWithGuidIf(self, nullptr, t);
            }
            if (which == 1) {
                const cTSInventory::MatchesGuidAndFlags t{g, int16_t(v), int16_t(m), int16_t(c)};
                if (gSide == 0)
                    return Image<bool(__fastcall *)(void *, void *, cTSInventory::MatchesGuidAndFlags)>(0x4e8650)(inv, nullptr, t);
                return A::RemoveMatchingTokensIf(self, nullptr, t);
            }
            const cTSInventory::IsMarked t{};
            if (gSide == 0) return Image<bool(__fastcall *)(void *, void *, cTSInventory::IsMarked)>(0x4e83c0)(inv, nullptr, t);
            return A::RemoveMarkedTokensIf(self, nullptr, t);
        });
    }
    case 53: { // DeleteObjectRecords 0x4e9c80 on a token of the list
        const int e = Existing(d, inv, 0x14);
        if (e < 0) return;
        void *t = ElementAt(inv, 0x14, e);
        return Op(b, op, [&] {
            if (gSide == 0) Image<void(__fastcall *)(void *, void *, void *)>(0x4e9c80)(inv, nullptr, t);
            else cTSInventoryAdapters::DeleteObjectRecords(static_cast<cTSInventory *>(inv), nullptr, static_cast<cITSInventoryToken *>(t));
            return 0u;
        });
    }
    default: { // change a token or entry of either list in place
        const uint32_t off = d.Coin() ? 0x14 : 0x20;
        const int e = Existing(d, inv, off);
        if (e < 0) return;
        void *t = ElementAt(inv, off, e);
        const uint32_t slot[] = {7, 9, 11, 12, 14, 16, 28, 22};
        const uint32_t s = d.Pick(slot);
        const uint32_t v = s == 7 ? d.Pick(kGuids) : s == 28 ? d.Pick(kIds) : s == 16 ? d.Pick(kCategories) : d.Pick(kValues);
        const uint32_t i = d.R(3);
        return Op(b, op, [&] { return s == 22 ? Call(t, s, i, v) & 0xff : Void(t, s, v); });
    }
    }
}

Blob RunInventory(uint32_t seed, int side)
{
    Draw d(seed);
    StartSide(side, int(seed & 1));
    Blob b;
    void *a = nullptr, *other = nullptr;
    Op(b, 0x100, [&] {
        a = NewInventory();
        other = NewInventory();
        Call(a, 1);
        Call(other, 1);
        return 0u;
    });
    const int ops = 20 + int(d.R(40));
    for (int i = 0; i < ops; ++i) {
        if (d.R(4) == 0) InventoryOp(b, d, other, a, i);
        else InventoryOp(b, d, a, other, i);
    }
    // The end: the last Release, or the deleting destructor (flags 1; or 0, the block then freed by the test).
    for (void *inv : {a, other}) {
        const uint32_t how = d.R(3);
        Op(b, 0x200 + how, [&] {
            if (how == 0) return Call(inv, 2);
            const int k = Find(P(inv));
            const uint32_t r = Call(inv, 50, how == 1 ? 1u : 0u) == P(inv);
            if (how == 2) gKnown[k].alive = false; // destroyed in place: its words now are the compiler's, not the class's
            return r;
        });
        if (how == 2) ::operator delete(inv);
    }
    return b;
}

void Setup(Globals &g)
{
    gFrameworkIndex = kFwk;
    g.Set(kAppCell, &F(kApp));
    g.Set(kPersistCell, &F(kPersist));
}

} // namespace

// Covers 0x4e9b50 0x4e8940 0x4e8a50 0x4e9cd0 0x4eae90 0x4e9d00 0x4e9bb0 0x4ea480 0x4e8f50 0x4e8f30 0x4e8e90 0x4e8d80
// 0x4ea040 0x4ea020 0x4ea130 0x4e9b10 0x4ea950 0x4ea6f0 0x4e9830 0x4e9960 0x4e9ad0 0x4e9bc0 0x4ea510 0x4ea4b0 0x4e8c40
// 0x4e8af0 0x4ea520 0x4ea090 0x4ea0e0 0x4e9730 0x4e97d0 0x4e9790 0x4ea820 0x4ea5c0 0x4e9700 0x4e9720 0x4ea1a0 0x4e91f0
// 0x4e8fe0 0x4e83c0 0x4e8510 0x4e8650 0x4e9c80 0x4eabf0 (and through the table 0x46dba0 0x4ea030 0x4ea4a0 0x4e9710
// 0x4ea470 0x2108e0 0x1489f0 0x4328e0 0x3a5a20 0x1480a0 0x147770 0x4e9cc0)
DIFF_TEST(TS_Inventory_Ops, 0x4e8940)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const Blob orig = RunInventory(seed, 0);
        const Blob ours = RunInventory(seed, 1);
        if (!Same(ctx, orig, ours, "TS_Inventory_Ops", seed)) break;
    }
    gDeletes = nullptr;
}

namespace {

Blob RunFull(int side, int route)
{
    StartSide(side, route);
    Blob b;
    void *inv = nullptr, *other = nullptr, *t = nullptr;
    Op(b, 1, [&] {
        inv = NewInventory();
        other = NewInventory();
        Call(inv, 1);
        Call(other, 1);
        t = NewToken();
        Call(t, 1);
        Call(t, 7, 0x100u);
        Call(other, 15, P(t));
        return 0u;
    });
    Op(b, 2, [&] {
        uint32_t last = 0;
        for (int i = 0; i < 0x7fff - 1; ++i) last = Call(inv, 15, P(t));
        return last & 0xffff;
    });
    Op(b, 3, [&] { return Call(inv, 16, 0x101u, 0u, 0u); }); // one short of full: added
    Op(b, 4, [&] { return Call(inv, 16, 0x101u, 0u, 0u); }); // full: -1
    Op(b, 5, [&] { return Call(inv, 48, P(other), 0u, 1u, 0u) & 0xff; });
    Op(b, 6, [&] { return Call(inv, 15, P(t)) & 0xffff; });
    Op(b, 7, [&] { return Call(inv, 31); });
    Op(b, 8, [&] { return Call(inv, 2); });
    Op(b, 9, [&] {
        Call(t, 2);
        return Call(other, 2);
    });
    return b;
}

// The record paths the drawn ops reach only now and then: ValidateTokens with missing ids (1001 and 2000 test absent
// in group 0x11), a known one (1000) and an id past the counter (reserved), then TransferToken copying the object's
// records from group 0x22, and again with the second copy failing (the first copy deleted again).
Blob RunRecords(int side, int route)
{
    StartSide(side, route);
    Blob b;
    void *inv = nullptr, *other = nullptr;
    const auto addToken = [](void *to, uint32_t id) {
        void *t = NewToken();
        Call(t, 1);
        Call(t, 28, id);
        Call(to, 15, P(t));
        Call(t, 2);
    };
    Op(b, 1, [&] {
        inv = NewInventory();
        other = NewInventory();
        Call(inv, 1);
        Call(other, 1);
        Void(inv, 45, 0x11u);
        Void(other, 45, 0x22u);
        // 2001, 5 and 1800 have records (the fake's hash), 1000 is known: the largest id kept is not the last
        for (uint32_t id : {2001u, 5u, 1000u, 0u, 1800u}) addToken(inv, id);
        addToken(other, 5);
        return 0u;
    });
    // A forward flag search from -1 starts at the first token (every token here matches: category 0, mask 0).
    Op(b, 30, [&] { return Iter(b, inv, 24, 0x14, 4, 0xffffffffu, 0u, 0u, 0u, 0u, 0, 5); });
    gCounterExists = 1;
    gNext = 0;
    const auto validate = [&](uint32_t opId, bool known1000) {
        Op(b, opId, [&] {
            KnownResourceIds ids;
            if (known1000) ids.insert(1000);
            int32_t dup = 0x5e5e, miss = 0x5e5e, res = 0x5e5e;
            Call(inv, 47, P(&ids), P(&dup), P(&miss), P(&res));
            Ev(uint32_t(dup));
            Ev(uint32_t(miss));
            Ev(uint32_t(res));
            Ev(uint32_t(ids.size()));
            for (int32_t id : ids) Ev(uint32_t(id));
            return 0u;
        });
    };
    validate(2, true);
    gNext = 2001; // the counter already at the largest id: nothing to reserve
    validate(6, false);
    gNext = 2000; // one short of it
    validate(7, false);
    gKeys = {{0x4f6fd33d, 0x22, 5, 0}, {0x12345678, 0x22, 5, 0}, {0xaf74f8cd, 0x22, 5, 1}, {0x4f6fd33d, 0x22, 6, 0}};
    Op(b, 3, [&] { return Call(inv, 48, P(other), 0u, 1u, 1u) & 0xff; });
    gCopyCalls = 0;
    gCopyFailAt = 1;
    Op(b, 4, [&] { return Call(inv, 48, P(other), 0u, 0u, 1u) & 0xff; });
    // A stack's count at its boundaries: none taken, some, all of it, more than it holds; each call from clean.
    const uint32_t g = 0x1234, k = 7;
    const uint32_t steps[][2] = {{33, 3}, {34, 0}, {34, 1}, {34, 2}, {33, 3}, {34, 5}, {33, 2}, {35, 0}, {35, 0}};
    uint32_t id = 10;
    for (const auto &s : steps) {
        Void(inv, 12, 0u);
        Op(b, id++, [&] {
            if (s[0] == 33) return Call(inv, 33, g, k, 0u, s[1]) & 0xff;
            if (s[0] == 34) return Call(inv, 34, g, k, s[1]) & 0xff;
            return Call(inv, 35, g, k) & 0xff;
        });
    }
    Op(b, 5, [&] {
        Call(inv, 2);
        return Call(other, 2);
    });
    return b;
}

} // namespace

// Covers 0x4ea1a0 0x4e91f0 0x4eabf0 (their record paths)
DIFF_TEST(TS_Inventory_Records, 0x4ea1a0)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    for (int route = 0; route < 2; ++route) {
        const Blob orig = RunRecords(0, route);
        const Blob ours = RunRecords(1, route);
        Same(ctx, orig, ours, "TS_Inventory_Records", uint32_t(route));
    }
    gDeletes = nullptr;
}

// Covers 0x4e8d80 0x4e91f0 0x4e8e90 (full inventories)
DIFF_TEST(TS_Inventory_Full, 0x4e8d80)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    for (int route = 0; route < 2; ++route) {
        const Blob orig = RunFull(0, route);
        const Blob ours = RunFull(1, route);
        Same(ctx, orig, ours, "TS_Inventory_Full", uint32_t(route));
    }
    gDeletes = nullptr;
}

namespace {

void TokenOp(Blob &b, Draw &d, void *t, void *u, int opIndex)
{
    const uint32_t op = d.R(34);
    const size_t np = (W(t, 0x14) - W(t, 0x10)) / 2;
    const uint32_t picks[] = {0xffffffff, 0, 1, uint32_t(np) - 1, uint32_t(np), uint32_t(np) + 1, 0x7fff, 0xffff8000, d.R(6)};
    const uint32_t i = d.Pick(picks);
    // SetProperty below -1 resizes the list to nearly 4 GB entries and throws in both versions: -1 is the negative it takes.
    const uint32_t setAt = int16_t(i) < -1 ? 0xffffffff : i;
    b.push_back(uint32_t(opIndex));
    gError = d.R(10) ? 0 : d.Pick(kErrors);
    switch (op) {
    case 0: {
        const uint32_t iids[] = {1, cITSInventoryToken::kInterfaceId, 0xe4fda3d4, 0x12345, 0};
        const uint32_t iid = d.Pick(iids);
        return Op(b, op, [&] {
            uint32_t out = 0x5e5e5e5e;
            const uint32_t r = Call(t, 0, iid, P(&out)) & 0xff;
            Ev(out == 0x5e5e5e5e ? 0x5e5e5e5e : Id(out));
            if (r) Call(t, 2);
            return r;
        });
    }
    case 1: return Op(b, op, [&] { return Call(t, 1); });
    case 2: return Op(b, op, [&] { return W(t, 4) > 1 ? Call(t, 2) : 0x5e; }); // keeps the token alive
    case 3: {
        gWritten.clear();
        if (d.R(3) == 0) gError = d.Pick(kErrors); // the error's low byte alone decides
        return Op(b, op, [&] { return Call(t, 3, P(&F(kOStream))) & 0xff; });
    }
    case 4: {
        gVersion = d.Pick(kVersions);
        if (!gWritten.empty() && d.Coin()) {
            gVersion = 0xcb;
            gTape = gWritten;
        } else {
            gTape.clear();
            PushToken(d, gTape, gVersion, false);
            if (d.R(6) == 0) gTape.resize(d.R(uint32_t(gTape.size()) + 1));
        }
        gPos = 0;
        return Op(b, op, [&] { return Call(t, 4, P(&F(kIStream))) & 0xff; });
    }
    case 5: return Op(b, op, [&] { return Call(t, 5); });
    case 6: return Op(b, op, [&] { return Call(t, 6); });
    case 7: {
        const uint32_t v = d.Pick(kGuids);
        return Op(b, op, [&] { return Void(t, 7, v); });
    }
    case 8: return Op(b, op, [&] { return Call(t, 8) & 0xffff; });
    case 9:
    case 10:
    case 11:
    case 12: {
        const uint32_t v = d.Pick(kValues);
        return Op(b, op, [&] { return op == 10 ? Call(t, op, v) & 0xff : Void(t, op, v); });
    }
    case 13: return Op(b, op, [&] { return Call(t, 13); });
    case 14: {
        const uint32_t v = d.Pick(kValues);
        return Op(b, op, [&] { return Void(t, 14, v); });
    }
    case 15: return Op(b, op, [&] { return Call(t, 15) & 0xffff; });
    case 16: {
        const uint32_t v = d.Pick(kCategories);
        return Op(b, op, [&] { return Void(t, 16, v); });
    }
    case 17: return Op(b, op, [&] { return Void(t, 17); });
    case 18: return Op(b, op, [&] { return Call(t, 18); });
    case 19:
        return Op(b, op, [&] {
            uint32_t out = 0x5e5e5e5e;
            const uint32_t r = Call(t, 19, P(&out)) & 0xff;
            Ev(out);
            return r;
        });
    case 20:
    case 21: {
        const uint32_t v = d.Pick(kCounts);
        return Op(b, op, [&] { return Void(t, 20, v); });
    }
    case 22: return Op(b, op, [&] { return Call(t, 21, i) & 0xffff; });
    case 23: {
        const uint32_t v = d.Pick(kCounts);
        const uint32_t at = d.R(8) ? setAt : 0x40; // a long way past the end: the list grows to reach it
        return Op(b, op, [&] { return Call(t, 22, at, v) & 0xff; });
    }
    case 24: return Op(b, op, [&] { return Call(t, 23, i) & 0xff; });
    case 25: return Op(b, op, [&] { return Iter(b, t, 24, 0x10, 2, i, 0, 0, 0, 0, 0, 1); });
    case 26: return Op(b, op, [&] { return Iter(b, t, 25, 0x10, 2); });
    case 27: return Op(b, op, [&] { return Iter(b, t, 26, 0x10, 2); });
    case 28: return Op(b, op, [&] { return Call(t, 27); });
    case 29: {
        const uint32_t v = d.Pick(kIds);
        return Op(b, op, [&] { return Void(t, 28, v); });
    }
    case 30:
    case 31: {
        void *from = d.R(4) ? u : t;
        return Op(b, op, [&] { return Id(Call(t, 29, P(from))); });
    }
    default: { // change the other token, the CopyFrom source
        const uint32_t v = d.Pick(kCounts);
        return Op(b, op, [&] {
            Call(u, 20, v);
            Call(u, 7, v ^ 0x100);
            return Void(u, 9, v);
        });
    }
    }
}

Blob RunToken(uint32_t seed, int side)
{
    Draw d(seed);
    StartSide(side, int(seed & 1));
    Blob b;
    void *t = nullptr, *u = nullptr;
    Op(b, 0x100, [&] {
        t = NewToken();
        u = NewToken();
        Call(t, 1);
        Call(u, 1);
        return 0u;
    });
    const int ops = 10 + int(d.R(40));
    for (int i = 0; i < ops; ++i)
        if (d.R(6) == 0) TokenOp(b, d, u, t, i);
        else TokenOp(b, d, t, u, i);
    for (void *obj : {t, u}) {
        const uint32_t how = d.R(3);
        Op(b, 0x200 + how, [&] {
            if (how == 0) {
                uint32_t r = 0;
                while (Find(P(obj)) >= 0 && W(obj, 4) > 1) r += Call(obj, 2);
                return r + Call(obj, 2); // the last Release (at refcount 1) deletes it
            }
            const int k = Find(P(obj));
            const uint32_t r = Call(obj, 30, how == 1 ? 1u : 0u) == P(obj);
            if (how == 2) gKnown[k].alive = false; // destroyed in place: its words now are the compiler's, not the class's
            return r;
        });
        if (how == 2) ::operator delete(obj);
    }
    return b;
}

} // namespace

// Covers 0x4eb300 0x4eb220 0x4eb460 0x4eb570 0x4eb6f0 0x4eb490 0x4eb350 0x4eb6e0 0x4eb590 0x4eb2a0 0x4eb3f0 0x4eb6d0
// 0x4eb2b0 0x4eb400 0x4eb430 0x4eb3a0 0x4eb5a0 0x4eb2c0 0x4eb360 0x4eb3e0 0x4eb180 (and through the table 0x148fb0
// 0x46390 0x14a260 0x433660 0x435620 0x46bf40 0x46e2f0 0x1f5280 0x15e550 0x458280 0x4ea4a0)
DIFF_TEST(TS_InventoryToken_Ops, 0x4eb300)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        const Blob orig = RunToken(seed, 0);
        const Blob ours = RunToken(seed, 1);
        if (!Same(ctx, orig, ours, "TS_InventoryToken_Ops", seed)) break;
    }
    gDeletes = nullptr;
}

// Both factories' objects carry their class's table on each side.
DIFF_TEST(TS_Inventory_Tables, 0x4e9b50)
{
    AllocatorScope allocator;
    Globals g;
    Setup(g);
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    for (int side = 0; side < 2; ++side) {
        StartSide(side, 0);
        void *inv = NewInventory();
        void *t = NewToken();
        const auto s = side ? vtpair::Side::Ours : vtpair::Side::Original;
        ++ctx.cases;
        if (!vtpair::IsTableOf(W(inv, 0), s, kInventoryTable)) ctx.Fail("side %d: inventory table", side);
        if (!vtpair::IsTableOf(W(t, 0), s, kTokenTable)) ctx.Fail("side %d: token table", side);
        if (W(inv, 4) != 0 || W(t, 4) != 0) ctx.Fail("side %d: factories leave refcount 0", side);
        Call(inv, 1);
        Call(inv, 2);
        Call(t, 1);
        Call(t, 2);
    }
}
