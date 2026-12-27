// Differential tests for cTSPersistResourceFactoryNeighborGeneticDataTable
// (src/ts/cTSPersistResourceFactoryNeighborGeneticDataTable.*).
//
// The original side's factory is built by the original creator 0x4f0f90 (game vtable) and the code is called at its RVA; ours
// is built by our Create (the creator hook's entry) and called through its own vtable slot. The vtable words are the only ones
// that differ by design, in the factory and in the tables it creates (the original constructor's on the original side, our
// class on ours). Fakes: a resource that logs QueryInterface and SetKey and hands out a table fake (ReadFromHolder /
// WriteToHolder, slots 19 / 20, logged), and a record with a key whose stream reader reads zeros (an empty table). A run
// compares the result, the out-parameter, the created object's words, the frees and the event log.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "ts_neighbor_genetic_data_table.h"
#include "vt_pairs.h"
#include "ts/cTSPersistResourceFactoryNeighborGeneticDataTable.h"

#include <windows.h>

#include <cstring>
#include <random>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Factory = cTSPersistResourceFactoryNeighborGeneticDataTable;
using Table = cTSNeighborGeneticDataTable;
constexpr uint32_t kSerializableId = 0xe4fda3d4, kContainerId = 0x8db5bf48;

enum : uint32_t {
    evResQuery = 1, evResRelease, evTableAddRef, evTableRelease, evTableRead, evTableWrite, evRecKey, evRecQuery, evStreamRead,
    evStreamRelease, evFakeAddRef, evCreateByType, evResSetKey,
};

Blob gEv;
void Ev(std::initializer_list<uint32_t> words) { gEv.insert(gEv.end(), words); }
std::mt19937 gRng;

void Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s seed %u: differ at word %u (sizes %u/%u): %08x vs %08x", what, seed, unsigned(i), unsigned(a.size()), unsigned(b.size()),
             i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0);
}

// Slot `slot` of the vtable at `face` (the object's own), called with `this` = face. Byte returns are compared raw (al).
template <class R, class... A> R CallSlot(const void *face, int slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

// ---- the factory, the side's way ----
Factory *MakeSide(difftest::Context &ctx, int side)
{
    return side == 0 ? ctx.Original<Factory *(__cdecl *)()>(0x4f0f90)() : Factory::Create();
}

// Whether the word at `offset` of the object is the side's own table (the game's, or ours and not the game's).
void PushVTable(Blob &b, int side, const void *object, uint32_t offset, uint32_t gameRva)
{
    b.push_back(vtpair::IsTableOf(vtpair::WordAt(object, offset), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, gameRva));
}
void PushFactoryVTable(Blob &b, int side, const void *object) { PushVTable(b, side, object, 0, Factory::kVTable); }

// The face offset of an interface id the table answers (QueryInterface 0x4f10c0).
int TableFace(uint32_t riid)
{
    switch (riid) {
    case 1:
    case kSerializableId:
    case Table::kIid: return 0;
    case kContainerId: return 4;
    case Factory::kResourceId: return 8;
    default: return -1;
    }
}

// A created table (out-parameter of the given face) captured, then released through its own slot 2 until it is freed.
void CaptureAndReleaseTable(Blob &b, int side, void *out, uint32_t riid)
{
    const int faceOffset = TableFace(riid);
    b.push_back(uint32_t(faceOffset));
    if (faceOffset < 0) return;
    const uint8_t *base = static_cast<uint8_t *>(out) - faceOffset;
    PushVTable(b, side, base, 0, Table::kVTable);
    PushVTable(b, side, base, 4, Table::kContainerVTable);
    PushVTable(b, side, base, 8, Table::kPersistVTable);
    for (uint32_t at = 0xc; at < 0x20; at += 4) b.push_back(vtpair::WordAt(base, at)); // count, key
    b.push_back(base[0x20]);                                                           // modified
    b.push_back(vtpair::WordAt(base, 0x28));                                           // map size
    difftest::FreeRecorder rec;
    uint32_t left = 1;
    for (int i = 0; i < 4 && left; ++i) {
        left = CallSlot<uint32_t>(out, 2);
        b.push_back(left);
    }
    rec.Stop();
    b.push_back(uint32_t(rec.Count()));
}

// ---- the resource, the table fake it answers with, the record and its stream ----
struct Obj {
    void **vt;
};
void *gResVT[5], *gTableVT[22], *gRecVT[8], *gStreamVT[24];
Obj gRes{gResVT}, gTable{gTableVT}, gRec{gRecVT}, gStream{gStreamVT};
struct Config {
    uint32_t resAnswer = 1;     // the resource's QueryInterface byte (upper bits noise)
    bool resSetsOut = true;     // whether it writes the out-parameter
    uint32_t rwAnswer = 1;      // ReadFromHolder / WriteToHolder
    uint32_t recordType = Table::kClassId;
    uint32_t streamAnswer = 1;  // the record's QueryInterface for the stream reader
} gCfg;
uint32_t gRecordKey[4];

uint32_t __fastcall ResQuery(Obj *, void *, uint32_t id, void **out)
{
    Ev({evResQuery, id});
    if (gCfg.resSetsOut) *out = &gTable;
    return (0x4400u * (gRng() % 3)) | gCfg.resAnswer;
}
uint32_t __fastcall ResRelease(Obj *, void *)
{
    Ev({evResRelease});
    return 0;
}
uint32_t __fastcall ResSetKey(Obj *, void *, const uint32_t *key)
{
    Ev({evResSetKey, key[0], key[1], key[2], key[3]});
    return gRng() % 2; // not looked at
}
uint32_t __fastcall TableAddRef(Obj *, void *)
{
    Ev({evTableAddRef});
    return 2;
}
uint32_t __fastcall TableRelease(Obj *, void *)
{
    Ev({evTableRelease});
    return 1;
}
uint32_t __fastcall TableRead(Obj *, void *, void *record)
{
    Ev({evTableRead, record == &gRec});
    return (0x1100u * (gRng() % 3)) | gCfg.rwAnswer;
}
uint32_t __fastcall TableWrite(Obj *, void *, void *record)
{
    Ev({evTableWrite, record == &gRec});
    return (0x2200u * (gRng() % 3)) | gCfg.rwAnswer;
}
void *__fastcall RecKey(Obj *, void *)
{
    Ev({evRecKey});
    gRecordKey[0] = gCfg.recordType;
    gRecordKey[1] = 0x1234;
    gRecordKey[2] = 0x5678;
    gRecordKey[3] = 0x9abc;
    return gRecordKey;
}
uint32_t __fastcall RecQuery(Obj *, void *, uint32_t id, void **out)
{
    Ev({evRecQuery, id});
    if (!gCfg.streamAnswer) return 0;
    *out = &gStream;
    return 1;
}
uint8_t __fastcall StreamRead32(Obj *, void *, uint32_t *out)
{
    Ev({evStreamRead});
    *out = 0; // version 0, then count 0: an empty table
    return 1;
}
uint32_t __fastcall StreamRelease(Obj *, void *)
{
    Ev({evStreamRelease});
    return 0;
}

void SetFakes()
{
    gResVT[0] = reinterpret_cast<void *>(&ResQuery);
    gResVT[4] = reinterpret_cast<void *>(&ResSetKey);
    gResVT[2] = reinterpret_cast<void *>(&ResRelease);
    gTableVT[1] = reinterpret_cast<void *>(&TableAddRef);
    gTableVT[2] = reinterpret_cast<void *>(&TableRelease);
    gTableVT[19] = reinterpret_cast<void *>(&TableRead);
    gTableVT[20] = reinterpret_cast<void *>(&TableWrite);
    gRecVT[0] = reinterpret_cast<void *>(&RecQuery);
    gRecVT[3] = reinterpret_cast<void *>(&RecKey);
    gStreamVT[2] = reinterpret_cast<void *>(&StreamRelease);
    gStreamVT[9] = reinterpret_cast<void *>(&StreamRead32);
}

// A copy of the factory's own vtable with a recording AddRef (QueryInterface calls slot 1 through the vtable).
uint32_t __fastcall FakeAddRef(Factory *self, void *)
{
    Ev({evFakeAddRef});
    return ++self->mRefCount;
}

// Slot 4 recorded on its way through a copy of the factory's own vtable (slot 3 calls it through the vtable), then forwarded to
// the side's own slot 4.
void **gOwnFactoryVT;
uint32_t __fastcall RecordingCreateByType(Factory *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4, uint32_t a5)
{
    Ev({evCreateByType, type, riid, a4, a5});
    using Fn = uint32_t(__thiscall *)(Factory *, uint32_t, uint32_t, void **, uint32_t, uint32_t);
    return reinterpret_cast<Fn>(gOwnFactoryVT[4])(self, type, riid, out, a4, a5);
}

constexpr uint32_t kRiids[] = {Table::kIid, 1, Factory::kResourceId, kContainerId, kSerializableId, 0, Table::kClassId, Factory::kFactoryId};
constexpr uint32_t kTypes[] = {Table::kClassId, 0x2c310f47, 0x2c310f56, 0};

} // namespace

// The creator, then the side's own Release (slot 2) at reference counts 0..3: at 1 or below it frees the factory through
// slot 7.
DIFF_TEST(PersistResourceFactoryNeighborGenetic_Create, 0x4f0f90)
{
    for (uint32_t seed = 0; seed < 4; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Factory *f = MakeSide(ctx, side);
            Blob &b = blobs[side];
            b.push_back(f ? 1u : 0u);
            if (!f) continue;
            b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, f) >= sizeof(Factory)));
            PushFactoryVTable(b, side, f);
            b.push_back(f->mRefCount);
            f->mRefCount = seed;
            difftest::FreeRecorder rec;
            const uint32_t r = CallSlot<uint32_t>(f, 2);
            rec.Stop();
            const bool freed = rec.Freed(f);
            b.insert(b.end(), {r, uint32_t(freed), uint32_t(rec.Count())});
            if (!freed) {
                b.push_back(f->mRefCount);
                ::operator delete(f, sizeof(Factory));
            }
        }
        Same(ctx, blobs[0], blobs[1], "Create", seed);
    }
}

// Slot 7: the original's 0x4f0b50 on the original's factory, the compiler's scalar deleting destructor on ours.
DIFF_TEST(PersistResourceFactoryNeighborGenetic_DeletingDestructor, 0x4f0b50)
{
    for (uint32_t flags = 0; flags < 4; ++flags) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Factory *f = MakeSide(ctx, side);
            f->mRefCount = 7 + flags;
            difftest::FreeRecorder rec;
            void *r = side == 0 ? ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4f0b50)(f, flags) : CallSlot<void *>(f, 7, flags);
            rec.Stop();
            const bool freed = rec.Freed(f);
            Blob &b = blobs[side];
            b.insert(b.end(), {uint32_t(r == f), uint32_t(freed), uint32_t(rec.Count())});
            if (!freed) {
                PushFactoryVTable(b, side, f);
                b.push_back(f->mRefCount);
                ::operator delete(f, sizeof(Factory));
            }
        }
        Same(ctx, blobs[0], blobs[1], "DeletingDestructor", flags);
    }
}

// Slot 4: a new table for its type (the original constructor's on the original side, our class on ours), asked for riid.
DIFF_TEST(PersistResourceFactoryNeighborGenetic_CreateInstanceByType, 0x4f0c50)
{
    uint32_t n = 0;
    for (uint32_t type : kTypes) {
        for (uint32_t riid : kRiids) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                Factory *f = MakeSide(ctx, side);
                f->mRefCount = 3;
                void *out = reinterpret_cast<void *>(0x5678);
                difftest::FreeRecorder rec;
                const uint8_t r = side == 0
                                      ? ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, void **, uint32_t, uint32_t)>(0x4f0c50)(
                                            f, type, riid, &out, n, ~n)
                                      : CallSlot<uint8_t>(f, 4, type, riid, &out, n, ~n);
                rec.Stop();
                Blob &b = blobs[side];
                b.insert(b.end(), {r, uint32_t(out == reinterpret_cast<void *>(0x5678)), uint32_t(rec.Count()), f->mRefCount});
                PushFactoryVTable(b, side, f);
                if (r) CaptureAndReleaseTable(b, side, out, riid);
                ::operator delete(f, sizeof(Factory));
            }
            Same(ctx, blobs[0], blobs[1], "CreateInstanceByType", n++);
        }
    }
}

namespace {
void RunReadWrite(difftest::Context &ctx, uint32_t rva, int slot, const char *what)
{
    SetFakes();
    for (uint32_t seed = 0; seed < 24; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Factory *f = MakeSide(ctx, side);
            f->mRefCount = 2;
            gCfg = Config{};
            gCfg.resAnswer = seed % 3 == 0 ? 0 : seed % 3 == 1 ? 1 : 0x81;
            // A failed query may or may not write the out-parameter; a successful one always does (the original dereferences it).
            gCfg.resSetsOut = gCfg.resAnswer == 0 ? (seed / 3) % 2 != 0 : true;
            // ReadFromHolder / WriteToHolder answer 0 or 1 in al (noise above it). The table's own
            // slots return bools, so no other byte reaches the factory.
            gCfg.rwAnswer = (seed / 4) % 2;
            gRng.seed(seed);
            gEv.clear();
            const uint8_t r = side == 0 ? ctx.Original<uint8_t(__thiscall *)(void *, void *, void *)>(rva)(f, &gRes, &gRec)
                                        : CallSlot<uint8_t>(f, slot, static_cast<void *>(&gRes), static_cast<void *>(&gRec));
            Blob &b = blobs[side];
            b.push_back(r);
            b.insert(b.end(), gEv.begin(), gEv.end());
            b.push_back(f->mRefCount);
            PushFactoryVTable(b, side, f);
            ::operator delete(f, sizeof(Factory));
        }
        Same(ctx, blobs[0], blobs[1], what, seed);
    }
}
} // namespace

DIFF_TEST(PersistResourceFactoryNeighborGenetic_Read, 0x4f1320)
{
    RunReadWrite(ctx, 0x4f1320, 5, "Read");
}

DIFF_TEST(PersistResourceFactoryNeighborGenetic_Write, 0x4f1ae0)
{
    RunReadWrite(ctx, 0x4f1ae0, 6, "Write");
}

// Gives a factory a copy of its own vtable with one slot replaced, for as long as the object lives.
class ReplacedSlot {
public:
    ReplacedSlot(Factory *factory, int slot, void *replacement) : mFactory(factory)
    {
        std::memcpy(&mOwn, static_cast<void *>(mFactory), sizeof mOwn);
        std::memcpy(mTable, mOwn, sizeof mTable);
        mTable[slot] = replacement;
        Use(mTable);
    }
    ~ReplacedSlot() { Use(mOwn); }
    ReplacedSlot(const ReplacedSlot &) = delete;
    ReplacedSlot &operator=(const ReplacedSlot &) = delete;
    void **Own() const { return mOwn; }

private:
    void Use(void **table) { std::memcpy(static_cast<void *>(mFactory), &table, sizeof table); }
    Factory *mFactory;
    void **mOwn;
    void *mTable[9];
};

// ===== The folded slots through the factory's own vtable =====
// QueryInterface 0x1ee250, AddRef 0x148fb0, Release 0x1ee310 (counting down), CreateInstance 0x431e60 (a real table created
// through slot 4 and read through slot 5 from a record whose stream holds an empty table) and GetRefCount 0x147a30.
DIFF_TEST(PersistResourceFactoryNeighborGenetic_Slots, 0x431e60)
{
    SetFakes();
    ngdt::Globals globals(ctx); // the table's Read fetches the persist system, also for no entries
    const uint32_t queryIds[] = {1, 0xa56b8f17, 0, 0x456b8f1d, 0xa56b8f16, 0x2c310f46};
    for (uint32_t seed = 0; seed < 64; ++seed) {
        for (int slot : {0, 1, 2, 3, 8}) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                Factory *f = MakeSide(ctx, side);
                std::mt19937 rng(seed);
                f->mRefCount = 2 + rng() % 4;
                gCfg = Config{};
                Blob &b = blobs[side];
                gEv.clear();
                if (slot == 0) {
                    ReplacedSlot addRef(f, 1, reinterpret_cast<void *>(&FakeAddRef));
                    void *out = reinterpret_cast<void *>(0x5678);
                    const uint8_t r = CallSlot<uint8_t>(f, 0, queryIds[seed % 6], &out);
                    b.insert(b.end(), {r, out == f ? 0u : out == reinterpret_cast<void *>(0x5678) ? 1u : 2u});
                } else if (slot == 1 || slot == 2 || slot == 8) {
                    b.push_back(CallSlot<uint32_t>(f, slot));
                } else {
                    gCfg.recordType = kTypes[seed % 4];
                    gCfg.streamAnswer = (seed / 4) % 2;
                    const uint32_t riid = kRiids[(seed / 8) % 8];
                    void *out = reinterpret_cast<void *>(0x5678);
                    ReplacedSlot createByType(f, 4, reinterpret_cast<void *>(&RecordingCreateByType));
                    gOwnFactoryVT = createByType.Own();
                    const uint8_t r = CallSlot<uint8_t>(f, 3, static_cast<void *>(&gRec), riid, &out, seed, ~seed);
                    b.insert(b.end(), {r, uint32_t(out == reinterpret_cast<void *>(0x5678))});
                    if (out != reinterpret_cast<void *>(0x5678)) CaptureAndReleaseTable(b, side, out, riid);
                }
                b.insert(b.end(), gEv.begin(), gEv.end());
                b.push_back(f->mRefCount);
                PushFactoryVTable(b, side, f);
                ::operator delete(f, sizeof(Factory));
            }
            Same(ctx, blobs[0], blobs[1], "Slots", seed << 8 | uint32_t(slot));
        }
    }
}
