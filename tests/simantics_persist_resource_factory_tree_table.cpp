// Differential tests for cTSPersistResourceFactoryTreeTable (src/simantics/cTSPersistResourceFactoryTreeTable.*).
//
// Standalone shape (docs/standalone-shape.md): the original side's factory is built by the original creator 0x4327f0 (game
// vtable) and the code is called at its RVA; ours is built by our Create (the creator hook's entry) and called through its own
// vtable slot. The vtable word is the only word that differs by design. The tables the factory creates are the original
// constructor's on the original side and our class on ours: their two vtable words are compared the same way, every other word
// as is. Fakes: a resource whose QueryInterface hands out a table fake (ReadFrom / WriteTo slots 21 / 22 logged) and a record
// whose key gives the type. A run compares the result, the out-parameter, the created object's words, the frees and the event
// log.
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "simantics/cTSPersistResourceFactoryTreeTable.h"
#include "simantics/cTSTreeTable.h"

#include <windows.h>

#include <cstring>
#include <random>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Factory = cTSPersistResourceFactoryTreeTable;

enum : uint32_t {
    evResQuery = 1, evResRelease, evTableAddRef, evTableRelease, evReadFrom, evWriteTo, evRecKey, evFakeAddRef,
    evCreateByType, evRead,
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
    return side == 0 ? ctx.Original<Factory *(__cdecl *)()>(0x4327f0)() : Factory::Create();
}

const void *OurFactoryVTable()
{
    Factory f;
    const void *vt;
    std::memcpy(&vt, &f, sizeof(vt));
    return vt;
}

// The factory's vtable word as one flag: the game's on the original side, ours on our side (and ours is not the game's).
void PushFactoryVTable(Blob &b, difftest::Context &ctx, int side, const void *object)
{
    uint32_t word;
    std::memcpy(&word, object, sizeof(word));
    const uint32_t game = uint32_t(uintptr_t(ctx.image.At<void>(Factory::kOriginalVTable)));
    const uint32_t ours = uint32_t(uintptr_t(OurFactoryVTable()));
    b.push_back(word == (side == 0 ? game : ours) && ours != game);
}

// The face offset of an interface id the table answers (QueryInterface 0x4339f0).
int TableFace(uint32_t riid)
{
    switch (riid) {
    case 1:
    case cTSTreeTable::kInterfaceId:
    case cTSTreeTable::kSerializableId: return 0;
    case cTSTreeTable::kResourceId: return 4;
    default: return -1;
    }
}

// A created table (out-parameter of the given face) captured, then released through its own slot 2 until it is freed.
void CaptureAndReleaseTable(Blob &b, difftest::Context &ctx, int side, void *out, uint32_t riid)
{
    const int faceOffset = TableFace(riid);
    b.push_back(uint32_t(faceOffset));
    if (faceOffset < 0) return;
    const uint8_t *base = static_cast<uint8_t *>(out) - faceOffset;
    uint32_t words[sizeof(cTSTreeTable) / 4];
    std::memcpy(words, base, sizeof(words));
    const uint32_t games[2] = {cTSTreeTable::kVTable, cTSTreeTable::kResourceVTable};
    const void *const ours[2] = {cTSTreeTable::OwnVTable(), cTSTreeTable::OwnResourceVTable()};
    for (int i = 0; i < 2; ++i) {
        const void *want = side == 0 ? ctx.image.At<void>(games[i]) : ours[i];
        b.push_back(words[i] == uint32_t(uintptr_t(want)));
    }
    b.push_back(words[2]);                           // references
    b.push_back(base[0x0c]);                         // the flag (three padding bytes after it)
    b.insert(b.end(), {words[4], words[5], words[6], words[7]}); // +0x10, no rows
    b.insert(b.end(), {base[0x24], words[13], words[14]}); // the name: empty, its length and capacity
    b.insert(b.end(), words + 16, words + 21);       // key and file
    difftest::FreeRecorder rec;
    uint32_t left = 1;
    for (int i = 0; i < 4 && left; ++i) {
        left = CallSlot<uint32_t>(out, 2);
        b.push_back(left);
    }
    rec.Stop();
    b.push_back(uint32_t(rec.Count()));
}

// ---- the resource, the table fake it answers with and the record ----
struct Obj {
    void **vt;
};
void *gResVT[4], *gTableVT[27], *gRecVT[8];
Obj gRes{gResVT}, gTable{gTableVT}, gRec{gRecVT};
struct Config {
    uint32_t resAnswer = 1;     // the resource's QueryInterface byte (upper bits noise)
    bool resSetsOut = true;     // whether it writes the out-parameter
    uint32_t rwAnswer = 1;      // ReadFrom / WriteTo
    uint32_t recordType = cTSTreeTable::kClassId;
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
uint32_t __fastcall TableReadFrom(Obj *, void *, void *record)
{
    Ev({evReadFrom, record == &gRec});
    return (0x1100u * (gRng() % 3)) | gCfg.rwAnswer;
}
uint32_t __fastcall TableWriteTo(Obj *, void *, void *record)
{
    Ev({evWriteTo, record == &gRec});
    return (0x2200u * (gRng() % 3)) | gCfg.rwAnswer;
}
void *__fastcall RecKey(Obj *, void *)
{
    Ev({evRecKey});
    gRecordKey[0] = gCfg.recordType;
    gRecordKey[1] = 0x1234;
    gRecordKey[2] = 0x5678;
    gRecordKey[3] = 0;
    return gRecordKey;
}
void SetFakes()
{
    gResVT[0] = reinterpret_cast<void *>(&ResQuery);
    gResVT[2] = reinterpret_cast<void *>(&ResRelease);
    gTableVT[1] = reinterpret_cast<void *>(&TableAddRef);
    gTableVT[2] = reinterpret_cast<void *>(&TableRelease);
    gTableVT[21] = reinterpret_cast<void *>(&TableReadFrom);
    gTableVT[22] = reinterpret_cast<void *>(&TableWriteTo);
    gRecVT[3] = reinterpret_cast<void *>(&RecKey);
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

// Slot 5 recorded: the new resource (the table's +4 face) and the record.
void *gReadResource;
uint32_t __fastcall RecordingRead(Factory *, void *, void *resource, void *record)
{
    Ev({evRead, record == &gRec});
    gReadResource = resource;
    return gCfg.rwAnswer;
}

constexpr uint32_t kRiids[] = {cTSTreeTable::kInterfaceId, 1, cTSTreeTable::kResourceId, cTSTreeTable::kSerializableId, 0,
                               0xbb5a2040, Factory::kFactoryId};
constexpr uint32_t kTypes[] = {cTSTreeTable::kClassId, 0x54544143, cTSTreeTable::kNamesType, 0};

} // namespace

// The creator, then the side's own Release (slot 2) at reference counts 0..3: at 1 or below it frees the factory through
// slot 7.
DIFF_TEST(PersistResourceFactoryTreeTable_Create, 0x4327f0)
{
    for (uint32_t seed = 0; seed < 4; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Factory *f = MakeSide(ctx, side);
            Blob &b = blobs[side];
            b.push_back(f ? 1u : 0u);
            if (!f) continue;
            b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, f) >= sizeof(Factory)));
            PushFactoryVTable(b, ctx, side, f);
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

// Slot 7: the original's 0x4311f0 on the original's factory, the compiler's scalar deleting destructor on ours.
DIFF_TEST(PersistResourceFactoryTreeTable_DeletingDestructor, 0x4311f0)
{
    for (uint32_t flags = 0; flags < 4; ++flags) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            Factory *f = MakeSide(ctx, side);
            f->mRefCount = 7 + flags;
            difftest::FreeRecorder rec;
            void *r = side == 0 ? ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4311f0)(f, flags) : CallSlot<void *>(f, 7, flags);
            rec.Stop();
            const bool freed = rec.Freed(f);
            Blob &b = blobs[side];
            b.insert(b.end(), {uint32_t(r == f), uint32_t(freed), uint32_t(rec.Count())});
            if (!freed) {
                PushFactoryVTable(b, ctx, side, f);
                b.push_back(f->mRefCount);
                ::operator delete(f, sizeof(Factory));
            }
        }
        Same(ctx, blobs[0], blobs[1], "DeletingDestructor", flags);
    }
}

// Slot 4: a new table for the TTAB type (the original constructor's on the original side, our class on ours), asked for riid.
DIFF_TEST(PersistResourceFactoryTreeTable_CreateInstanceByType, 0x431f10)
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
                                      ? ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, void **, uint32_t, uint32_t)>(0x431f10)(
                                            f, type, riid, &out, n, ~n)
                                      : CallSlot<uint8_t>(f, 4, type, riid, &out, n, ~n);
                rec.Stop();
                Blob &b = blobs[side];
                b.insert(b.end(), {r, uint32_t(out == reinterpret_cast<void *>(0x5678)), uint32_t(rec.Count()), f->mRefCount});
                PushFactoryVTable(b, ctx, side, f);
                if (r) CaptureAndReleaseTable(b, ctx, side, out, riid);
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
            gCfg.resAnswer = seed % 3 != 0;
            // A failed query may or may not write the out-parameter; a successful one always does (the original dereferences it).
            gCfg.resSetsOut = gCfg.resAnswer == 0 ? (seed / 3) % 2 != 0 : true;
            // ReadFrom / WriteTo answer 0 or 1 in al (noise above it): both are C++ bools in the game's only table.
            gCfg.rwAnswer = (seed / 4) % 2;
            gRng.seed(seed);
            gEv.clear();
            const uint8_t r = side == 0 ? ctx.Original<uint8_t(__thiscall *)(void *, void *, void *)>(rva)(f, &gRes, &gRec)
                                        : CallSlot<uint8_t>(f, slot, static_cast<void *>(&gRes), static_cast<void *>(&gRec));
            Blob &b = blobs[side];
            b.push_back(r);
            b.insert(b.end(), gEv.begin(), gEv.end());
            b.push_back(f->mRefCount);
            PushFactoryVTable(b, ctx, side, f);
            ::operator delete(f, sizeof(Factory));
        }
        Same(ctx, blobs[0], blobs[1], what, seed);
    }
}
} // namespace

DIFF_TEST(PersistResourceFactoryTreeTable_Read, 0x433a90)
{
    RunReadWrite(ctx, 0x433a90, 5, "Read");
}

DIFF_TEST(PersistResourceFactoryTreeTable_Write, 0x435650)
{
    RunReadWrite(ctx, 0x435650, 6, "Write");
}

// The folded slots through the factory's own vtable: QueryInterface 0x1ee250, AddRef 0x148fb0, Release 0x1ee310 (counting
// down) and CreateInstance 0x431e60 (slot 4 recorded and passed on, slot 5 recorded: a table is asked for as a resource, then
// for the caller's interface, then read).
DIFF_TEST(PersistResourceFactoryTreeTable_Slots, 0x431e60)
{
    SetFakes();
    const uint32_t queryIds[] = {1, Factory::kFactoryId, 0, Factory::kResourceId, 0xa56b8f16};
    void *const unset = reinterpret_cast<void *>(0x5678);
    for (uint32_t seed = 0; seed < 56; ++seed) {
        for (int slot = 0; slot < 4; ++slot) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                Factory *f = MakeSide(ctx, side);
                f->mRefCount = 2 + seed % 4;
                gCfg = Config{};
                gEv.clear();
                Blob &b = blobs[side];
                void ***const table = static_cast<void ***>(static_cast<void *>(f));
                gOwnFactoryVT = *table;
                void *vt[8];
                std::memcpy(vt, gOwnFactoryVT, sizeof(vt));
                void *out = unset;
                if (slot == 0) {
                    vt[1] = reinterpret_cast<void *>(&FakeAddRef);
                    *table = vt;
                    const uint8_t r = CallSlot<uint8_t>(f, 0, queryIds[seed % 5], &out);
                    b.insert(b.end(), {r, out == f ? 0u : out == unset ? 1u : 2u});
                } else if (slot < 3) {
                    b.push_back(CallSlot<uint32_t>(f, slot));
                } else {
                    const uint32_t riid = kRiids[seed % 7];
                    gCfg.recordType = seed < 14 ? uint32_t(cTSTreeTable::kClassId) : kTypes[seed / 7 % 4];
                    gCfg.rwAnswer = seed / 7 % 2;
                    gReadResource = nullptr;
                    vt[4] = reinterpret_cast<void *>(&RecordingCreateByType);
                    vt[5] = reinterpret_cast<void *>(&RecordingRead);
                    *table = vt;
                    const uint8_t r = CallSlot<uint8_t>(f, 3, static_cast<void *>(&gRec), riid, &out, seed, ~seed);
                    b.insert(b.end(), {r, uint32_t(out == unset)});
                    if (out != unset) {
                        b.push_back(uint32_t(static_cast<uint8_t *>(gReadResource) - static_cast<uint8_t *>(out)));
                        CaptureAndReleaseTable(b, ctx, side, out, riid);
                    }
                }
                *table = gOwnFactoryVT;
                b.insert(b.end(), gEv.begin(), gEv.end());
                b.push_back(f->mRefCount);
                PushFactoryVTable(b, ctx, side, f);
                ::operator delete(f, sizeof(Factory));
            }
            Same(ctx, blobs[0], blobs[1], "Slots", seed << 8 | uint32_t(slot));
        }
    }
}
