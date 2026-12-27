// Differential tests for the lighting manager's sky-sample and portal-record special members (lane 261126w, scenegraph
// SG-LIGHTMGR; src/sg/cLightingManager.h, src/sg/cLightingManagerBuild.cpp): the sky sample's default constructor
// 0x2cb050 and copy 0x2cae70, and the portal record's copy 0x2cacb0 (the portal light's copy 0x2ca640 inside it). Ours
// are cSkySample's constructor and the compiler's copies (cBuiltRef's and cLerpRef's own copies counting the references),
// run where our std::vectors construct and grow; the game's callers of these (its vector instances) are dead.
//
// The world: the game's operator new 0x824632 and sized delete 0x824624 are patched to ours, and a heap watcher notes
// each side's blocks in allocation order (address and size). References are fakes whose AddRefs (slot 1, the counted
// references' cIGZUnknown AddRef; slot 2, the lerp sets' cRZRefCount AddRef) note the slot and the fake. A copy's
// vectors compare by size, capacity and block (the allocation's number, its offset 0), then element by element.
// Narrowed (an output the original does not determine): the portal record's padding (+0x0a..+0x0b, +0x3d..+0x3f) and its
// portal light's (+0x60 + 0x25..0x27, + 0x6a..0x6b) are not compared. The original copies field by field and leaves
// those bytes as the new record's memory held; our compiler's copy may copy them. Nothing reads them.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"

#include "game/game.h"
#include "sg/cLightingManager.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace lgsm {
namespace {

using nTSSG::cPortalRecord;
using nTSSG::cSkySample;
using Blob = std::vector<uint32_t>;

constexpr uint32_t kZeroVector = 0x10d9424;

// ---- the fakes ----
struct FakeRef {
    void **vt;
    uint32_t id;
};
constexpr unsigned kFakes = 8;
FakeRef gFakes[kFakes];
void *gFakeVt[4];
Blob gEv;

uint32_t __fastcall FakeAddRef1(FakeRef *self, void *) { return gEv.push_back(1), gEv.push_back(self->id), 1; }
uint32_t __fastcall FakeAddRef2(FakeRef *self, void *) { return gEv.push_back(2), gEv.push_back(self->id), 1; }
uint32_t __fastcall FakeOther(FakeRef *self, void *) { return gEv.push_back(9), gEv.push_back(self->id), 1; }

void SetUpFakes()
{
    gFakeVt[0] = reinterpret_cast<void *>(&FakeOther);
    gFakeVt[1] = reinterpret_cast<void *>(&FakeAddRef1);
    gFakeVt[2] = reinterpret_cast<void *>(&FakeAddRef2);
    gFakeVt[3] = reinterpret_cast<void *>(&FakeOther);
    for (unsigned i = 0; i < kFakes; ++i) gFakes[i] = {gFakeVt, 0x100 + i};
}

uint32_t AnyFake(std::mt19937 &gen)
{
    return gen() % 4 == 0 ? 0 : uint32_t(reinterpret_cast<uintptr_t>(&gFakes[gen() % kFakes]));
}

// ---- the heap watch ----
struct Block {
    uintptr_t at;
    size_t bytes;
};
std::vector<Block> gBlocks;
void Allocated(void *p, size_t bytes) { gBlocks.push_back({uintptr_t(p), bytes}); }
void Resized(void *, size_t) { gBlocks.push_back({0, 0}); } // nothing here reallocates: noted as a difference
void Freed(void *) { gBlocks.push_back({1, 0}); }           // nor frees
const difftest::HeapWatcher gWatch{&Allocated, &Resized, &Freed};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Fixture {
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), shape::CodeOf(&GameDelete)};
    Fixture()
    {
        SetUpFakes();
        gEv.reserve(1u << 14), gBlocks.reserve(64);
    }
};

// The zero vector the default constructor and the records read, planted per case and put back after.
struct PlantedZero {
    float saved[3];
    PlantedZero() { std::memcpy(saved, GameAddress<float>(kZeroVector), sizeof(saved)); }
    ~PlantedZero() { std::memcpy(GameAddress<float>(kZeroVector), saved, sizeof(saved)); }
    void Plant(std::mt19937 &gen)
    {
        float *z = GameAddress<float>(kZeroVector);
        for (int i = 0; i < 3; ++i) z[i] = gen() % 4 == 0 ? 0.0f : float(int32_t(gen() % 2001) - 1000) / 8.0f;
    }
};

uint32_t Word(const uint8_t *at, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, at + offset, 4);
    return w;
}

// A portal record's bytes, its padding left out, its references by fake id.
bool IsRecordPadding(uint32_t b)
{
    return b == 0x0a || b == 0x0b || (b >= 0x3d && b <= 0x3f) || (b >= 0x85 && b <= 0x87) || b == 0xca || b == 0xcb;
}
uint32_t FakeId(uint32_t v)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (v == uint32_t(reinterpret_cast<uintptr_t>(&gFakes[i]))) return 0x100 + i;
    return v;
}
void DumpRecord(Blob &out, const uint8_t *r)
{
    out.push_back(FakeId(Word(r, 0))), out.push_back(FakeId(Word(r, 4)));
    for (uint32_t b = 8; b < sizeof(cPortalRecord); ++b)
        if (!IsRecordPadding(b)) out.push_back(r[b]);
}

// A vector at `at` (begin, end, capacity end): its size and capacity in bytes and its block's number (0xffff: none or not a
// block start), then each element by `dump`.
template <class Dump> void DumpVector(Blob &out, const uint8_t *at, uint32_t element, Dump &&dump)
{
    const uint32_t begin = Word(at, 0), end = Word(at, 4), cap = Word(at, 8);
    out.push_back(end - begin), out.push_back(cap - begin);
    uint32_t block = begin ? 0xffff : 0xfffe;
    for (uint32_t k = 0; k < gBlocks.size(); ++k)
        if (gBlocks[k].at == begin) block = k;
    out.push_back(block);
    if (!begin || end < begin || (end - begin) % element != 0 || end - begin > 0x10000) return;
    for (uint32_t p = begin; p != end; p += element) dump(reinterpret_cast<const uint8_t *>(uintptr_t(p)));
}

void FreeBlocks(const std::vector<Block> &blocks)
{
    for (const Block &b : blocks)
        if (b.bytes) ::operator delete(reinterpret_cast<void *>(b.at));
}

} // namespace

// Verifies 0x2cb050 (thiscall, returns this): the six vectors the game's zero vector (planted per case), the weights,
// the counts, the vectors and the lerp references zero. Junk in the storage first; all 0x8c bytes compared.
DIFF_TEST(SG_LightingSkySampleDefault, 0x2cb050)
{
    const auto construct = ctx.Original<void *(__thiscall *)(void *)>(0x2cb050);
    PlantedZero zero;
    std::mt19937 gen(0x2cb050);
    alignas(8) uint8_t theirs[sizeof(cSkySample)], ours[sizeof(cSkySample)];
    for (unsigned c = 0; c < 400; ++c) {
        zero.Plant(gen);
        for (uint32_t i = 0; i < sizeof(theirs); ++i) theirs[i] = ours[i] = uint8_t(gen());
        void *const returned = construct(theirs);
        new (ours) cSkySample(); // never destroyed: nothing it holds needs it
        ++ctx.cases;
        if (returned != theirs || std::memcmp(theirs, ours, sizeof(theirs)) != 0) {
            uint32_t at = 0;
            while (at < sizeof(theirs) && theirs[at] == ours[at]) ++at;
            return ctx.Fail("case %u: returned %s, first difference at byte 0x%x", c, returned == theirs ? "this" : "other",
                            at);
        }
    }
}

// Verifies 0x2cacb0 (thiscall, ret 4: the portal record's copy, returns this) on junk records whose two references are
// fakes or null: the AddRefs (slot 1, mObject then mOther), the returned pointer and the copy's bytes (padding left out,
// see above), the source unchanged.
DIFF_TEST(SG_LightingPortalRecordCopy, 0x2cacb0)
{
    const auto copy = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x2cacb0);
    Fixture fixture;
    std::mt19937 gen(0x2cacb0);
    alignas(8) uint8_t source[sizeof(cPortalRecord)], before[sizeof(cPortalRecord)];
    alignas(8) uint8_t dst[2][sizeof(cPortalRecord)];
    for (unsigned c = 0; c < 2000; ++c) {
        for (uint8_t &b : source) b = uint8_t(gen());
        const uint32_t object = AnyFake(gen), other = AnyFake(gen);
        std::memcpy(source, &object, 4), std::memcpy(source + 4, &other, 4);
        std::memcpy(before, source, sizeof(source));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear();
            std::memset(dst[side], 0xcd, sizeof(dst[side]));
            void *returned;
            if (side == 0) returned = copy(dst[side], source);
            else returned = new (dst[side]) cPortalRecord(*reinterpret_cast<const cPortalRecord *>(source));
            Blob &o = outcome[side];
            o.push_back(returned == dst[side]);
            o.insert(o.end(), gEv.begin(), gEv.end());
            o.push_back(0xeeee);
            DumpRecord(o, dst[side]);
            o.push_back(std::memcmp(source, before, sizeof(source)) == 0);
        }
        ++ctx.cases;
        if (outcome[0] != outcome[1]) {
            size_t at = 0;
            while (at < outcome[0].size() && at < outcome[1].size() && outcome[0][at] == outcome[1][at]) ++at;
            return ctx.Fail("case %u: outcomes differ at word %u (%zu / %zu words)", c, unsigned(at), outcome[0].size(),
                            outcome[1].size());
        }
    }
}

// Verifies 0x2cae70 (thiscall, ret 4: the sky sample's copy, returns this) on junk samples: 0-40 light references
// (fakes or null) in a vector with spare capacity or none, two lerp references (fakes or null), 0-12 portal records
// (junk, references fakes or null; one record in 4 a copy of the one before). Compared: the returned pointer, the
// AddRefs in order (the lights' slot 1, mLightLerp's slot 2, each record's two slot 1, mPortalLerp's slot 2), the blocks
// allocated (sizes in order), the copy's words to +0x68, its vectors (size, capacity, block, elements; records as
// above) and lerp words; the source unchanged.
DIFF_TEST(SG_LightingSkySampleCopy, 0x2cae70)
{
    const auto copy = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x2cae70);
    Fixture fixture;
    std::mt19937 gen(0x2cae70);
    alignas(8) uint8_t source[sizeof(cSkySample)], before[sizeof(cSkySample)];
    alignas(8) uint8_t dst[2][sizeof(cSkySample)];
    static uint32_t lights[48];
    alignas(8) static uint8_t records[16 * sizeof(cPortalRecord)];
    static uint8_t lightsBefore[sizeof(lights)], recordsBefore[sizeof(records)];
    static const uint32_t kLightCounts[] = {0, 1, 2, 3, 7, 40};
    static const uint32_t kRecordCounts[] = {0, 1, 2, 3, 5, 12};
    for (unsigned c = 0; c < 1500; ++c) {
        for (uint8_t &b : source) b = uint8_t(gen());
        const uint32_t nLights = gen() % 2 ? kLightCounts[gen() % 6] : gen() % 41;
        const uint32_t nRecords = gen() % 2 ? kRecordCounts[gen() % 6] : gen() % 13;
        for (uint32_t &l : lights) l = AnyFake(gen);
        for (uint8_t &b : records) b = uint8_t(gen());
        for (uint32_t r = 0; r < 16; ++r) {
            uint8_t *rec = records + r * sizeof(cPortalRecord);
            if (r > 0 && gen() % 4 == 0) std::memcpy(rec, rec - sizeof(cPortalRecord), sizeof(cPortalRecord));
            const uint32_t object = AnyFake(gen), other = AnyFake(gen);
            std::memcpy(rec, &object, 4), std::memcpy(rec + 4, &other, 4);
        }
        auto put = [&](uint32_t offset, uint32_t v) { std::memcpy(source + offset, &v, 4); };
        const uint32_t lightsAt = uint32_t(reinterpret_cast<uintptr_t>(lights)) + 4 * (gen() % 4);
        const uint32_t recordsAt = uint32_t(reinterpret_cast<uintptr_t>(records));
        const bool noLights = nLights == 0 && gen() % 2, noRecords = nRecords == 0 && gen() % 2;
        put(0x6c, noLights ? 0 : lightsAt), put(0x70, noLights ? 0 : lightsAt + 4 * nLights);
        put(0x74, noLights ? 0 : lightsAt + 4 * (nLights + gen() % 3));
        put(0x78, AnyFake(gen));
        const uint32_t recordBytes = nRecords * uint32_t(sizeof(cPortalRecord));
        put(0x7c, noRecords ? 0 : recordsAt), put(0x80, noRecords ? 0 : recordsAt + recordBytes);
        put(0x84, noRecords ? 0 : recordsAt + recordBytes + uint32_t(sizeof(cPortalRecord)) * (gen() % 2));
        put(0x88, AnyFake(gen));
        std::memcpy(before, source, sizeof(source));
        std::memcpy(lightsBefore, lights, sizeof(lights)), std::memcpy(recordsBefore, records, sizeof(records));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            gEv.clear(), gBlocks.clear();
            std::memset(dst[side], 0xcd, sizeof(dst[side]));
            void *returned;
            difftest::WatchHeap(&gWatch);
            if (side == 0) returned = copy(dst[side], source);
            else returned = new (dst[side]) cSkySample(*reinterpret_cast<const cSkySample *>(source));
            difftest::WatchHeap(nullptr);
            Blob &o = outcome[side];
            const uint8_t *d = dst[side];
            o.push_back(returned == d);
            o.insert(o.end(), gEv.begin(), gEv.end());
            o.push_back(0xeeee);
            for (const Block &b : gBlocks) o.push_back(uint32_t(b.bytes)), o.push_back(b.at > 1);
            o.push_back(0xeeee);
            for (uint32_t w = 0; w < 0x6c; w += 4) o.push_back(Word(d, w));
            DumpVector(o, d + 0x6c, 4, [&](const uint8_t *e) { o.push_back(FakeId(Word(e, 0))); });
            o.push_back(FakeId(Word(d, 0x78)));
            DumpVector(o, d + 0x7c, sizeof(cPortalRecord), [&](const uint8_t *e) { DumpRecord(o, e); });
            o.push_back(FakeId(Word(d, 0x88)));
            o.push_back(std::memcmp(source, before, sizeof(source)) == 0 &&
                        std::memcmp(lights, lightsBefore, sizeof(lights)) == 0 &&
                        std::memcmp(records, recordsBefore, sizeof(records)) == 0);
            FreeBlocks(gBlocks); // the copy is dropped without its destructor: its references were fakes' counts only
        }
        ++ctx.cases;
        if (outcome[0] != outcome[1]) {
            size_t at = 0;
            while (at < outcome[0].size() && at < outcome[1].size() && outcome[0][at] == outcome[1][at]) ++at;
            return ctx.Fail("case %u (%u lights, %u records): outcomes differ at word %u (%zu / %zu words)", c, nLights,
                            nRecords, unsigned(at), outcome[0].size(), outcome[1].size());
        }
    }
}

} // namespace lgsm
