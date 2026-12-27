// Differential tests of the animation record dump (src/sg/AnimTrackRecords.cpp, lane 261126ae): SetDumpNames 0x273350,
// DumpNameMatches 0x271ac0 and DumpTrackRecords 0x26fa70.
//
// The world is the image's own globals: the dump names' vector (0x10d8c94), the record pool (0x10cca58) and the ring
// counter (0x10cca40), all saved and restored. The vector's old entries are fakes (0x20 bytes: slot 5 their text, slot 33
// the destructor the original calls) in a block from std::allocator, as the game's vector holds them; the entries the
// call builds are the game's cRZStrings, whose slot 5 (in the image's own cRZString vtable, 0xd9b470) is patched for the
// test to a logging fake that answers the string's text, so the log shows every entry a match reads. Compared: the log,
// the result, the vector afterwards (count, capacity, each entry's text, vtable and reference count), the records (unchanged) and the allocated-minus-freed block count.
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimTrackRecords.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSSG::AnimTrackRecord;
using nTSSG::AnimTrackRecords;

constexpr uint32_t kPoolRecords = 401;
constexpr uint32_t kGameStringVTable = 0xd9b470;

// ---- the call log (a fixed buffer: the fakes must not allocate while the allocation count runs) ----
char gLog[1 << 19];
size_t gLen = 0;
bool gOverflow = false;
void Logf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(gLog + gLen, sizeof(gLog) - gLen, fmt, args);
    va_end(args);
    if (n < 0 || gLen + size_t(n) >= sizeof(gLog)) gOverflow = true;
    else gLen += size_t(n);
}
void ClearLog() { gLen = 0, gLog[0] = 0, gOverflow = false; }

void **GameStringVTable() { return GameAddress<void *>(kGameStringVTable); }

// ---- the old entries: 0x20 bytes, text through slot 5, destroyed through slot 33 ----
struct FakeName {
    void **vt;
    const char *text;
    int32_t index;
    uint8_t pad[0x14];
};
static_assert(sizeof(FakeName) == sizeof(cRZString));
void *gNameVT[40];
const char *__fastcall NameText(FakeName *self, void *)
{
    Logf("name%d ", self->index);
    return self->text;
}
void *__fastcall NameDestroy(FakeName *self, void *, uint32_t flags)
{
    Logf("del%d/%u ", self->index, flags);
    return self;
}

// The game's cRZString slot 5, patched for the test: logs and answers the text.
const char *__fastcall StringText(cRZString *self, void *)
{
    Logf("text[%s] ", self->mString.c_str());
    return self->mString.c_str();
}

// Both tables of the pair (tests/vt_pairs.h): the original's strings reach slot 5 through the game's, ours through ours.
struct StringSlotPatch {
    void **tables[2] = {GameStringVTable(), vtpair::OurTable(kGameStringVTable)};
    void *saved[2];
    StringSlotPatch()
    {
        for (int i = 0; i < 2; ++i) {
            void **slot = tables[i] + 5;
            DWORD old;
            VirtualProtect(slot, 4, PAGE_READWRITE, &old);
            saved[i] = *slot;
            *slot = reinterpret_cast<void *>(&StringText);
        }
    }
    ~StringSlotPatch()
    {
        for (int i = 0; i < 2; ++i) tables[i][5] = saved[i];
    }
};

// ---- the globals ----
uint32_t *DumpVector() { return GameAddress<uint32_t>(AnimTrackRecords::kDumpNames); }
AnimTrackRecord *Pool() { return GameAddress<AnimTrackRecord>(AnimTrackRecords::kRecords); }

struct SavedGlobals {
    std::vector<uint8_t> pool;
    uint32_t vec[3], next;
    SavedGlobals()
    {
        pool.assign(reinterpret_cast<uint8_t *>(Pool()), reinterpret_cast<uint8_t *>(Pool() + kPoolRecords));
        std::memcpy(vec, DumpVector(), sizeof(vec));
        next = *GameAddress<uint32_t>(AnimTrackRecords::kNext);
    }
    ~SavedGlobals()
    {
        std::memcpy(Pool(), pool.data(), pool.size());
        std::memcpy(DumpVector(), vec, sizeof(vec));
        *GameAddress<uint32_t>(AnimTrackRecords::kNext) = next;
    }
};

const std::vector<std::string> kTexts = {"chair", "CHA", "", "lamp", " ", "a_long_object_name_past_the_short_buffer",
                                         "Z", "zz", "air", "\tlamp "};

template <class T> const T &Pick(const std::vector<T> &v, std::mt19937 &rng) { return v[rng() % v.size()]; }

// The old vector: none (zeroed), an empty block, or up to `cap` fake entries in a block from std::allocator.
struct OldVector {
    FakeName *block = nullptr;
    uint32_t cap = 0;
};
OldVector SetUpOldVector(std::mt19937 &rng)
{
    OldVector old;
    uint32_t *v = DumpVector();
    const unsigned shape = rng() % 5;
    if (shape == 0) {
        v[0] = v[1] = v[2] = 0;
        return old;
    }
    old.cap = 1 + rng() % 6;
    const uint32_t count = shape == 1 ? 0 : 1 + rng() % old.cap;
    old.block = std::allocator<FakeName>().allocate(old.cap);
    for (uint32_t i = 0; i < old.cap; ++i) {
        old.block[i].vt = gNameVT;
        old.block[i].index = int32_t(i);
        old.block[i].text = Pick(kTexts, rng).c_str();
    }
    v[0] = uint32_t(reinterpret_cast<uintptr_t>(old.block));
    v[1] = uint32_t(reinterpret_cast<uintptr_t>(old.block + count));
    v[2] = uint32_t(reinterpret_cast<uintptr_t>(old.block + old.cap));
    return old;
}

// The vector afterwards, then its strings destroyed and its block freed (the old block too when the call kept it).
void DumpAndFreeVector(std::string &out, const OldVector &old)
{
    uint32_t *v = DumpVector();
    auto *first = reinterpret_cast<cRZString *>(uintptr_t(v[0]));
    auto *last = reinterpret_cast<cRZString *>(uintptr_t(v[1]));
    auto *end = reinterpret_cast<cRZString *>(uintptr_t(v[2]));
    // Not compared: whether the block is still the old one (after two growths the heap can hand the old block's address
    // back, on one side and not the other). The block count (allocated minus freed) shows a replaced block left unfreed.
    (void)old;
    char head[64];
    std::snprintf(head, sizeof(head), "n%d cap%d|", int(last - first), int(end - first));
    out += head;
    for (cRZString *s = first; s != last; ++s) {
        out += s->mString;
        char tail[32];
        const bool isString = vtpair::IsTable(s->mVTable, kGameStringVTable);
        std::snprintf(tail, sizeof(tail), "|vt%d rc%u|", int(isString), s->mRefCount);
        out += tail;
        if (isString) s->mString.~basic_string();
    }
    if (first) std::allocator<cRZString>().deallocate(first, size_t(end - first));
    v[0] = v[1] = v[2] = 0;
}

std::string RandomList(std::mt19937 &rng)
{
    static const std::vector<std::string> kPieces = {"chair", " lamp", "\tCHA\t", "", " ", "zz ", "a b",
                                                     "a_long_object_name_past_the_short_buffer", "x"};
    static const std::vector<std::string> kWhole = {"", ",", ",,", "chair", " chair ", "chair,", ",chair",
                                                    "chair, lamp", "a,b,c,d,e,f,g,h,i", "\t,\t"};
    if (rng() % 3 == 0) return Pick(kWhole, rng);
    std::string s;
    const unsigned n = rng() % 9;
    for (unsigned i = 0; i < n; ++i) {
        if (i) s += ',';
        s += Pick(kPieces, rng);
    }
    return s;
}

void SetUpRecords(std::mt19937 &rng)
{
    static const std::vector<std::string> kObjectNames = {"", "chair", "big_CHAIR_x", "lamp", "zebra", "the air",
                                                          "a_long_object_name_past_the_short_buffer_x", "q"};
    for (uint32_t i = 0; i < kPoolRecords; ++i) {
        AnimTrackRecord &r = Pool()[i];
        r.objectName.mVTable = GameStringVTable();
        ::new (&r.objectName.mString) std::string(Pick(kObjectNames, rng));
        r.objectName.mRefCount = rng() % 3;
        r.animName.mVTable = GameStringVTable();
        ::new (&r.animName.mString) std::string("anim");
        r.animName.mRefCount = 0;
        auto *rest = reinterpret_cast<uint8_t *>(&r) + 0x40;
        for (unsigned k = 0; k < 0x3c; ++k) rest[k] = uint8_t(rng());
        if (rng() % 2) r.priority = 0;
    }
}

void DumpAndFreeRecords(std::string &out)
{
    for (uint32_t i = 0; i < kPoolRecords; ++i) {
        AnimTrackRecord &r = Pool()[i];
        out += r.objectName.mString;
        out += '|';
        out.append(reinterpret_cast<const char *>(&r) + 0x40, 0x3c);
        r.objectName.mString.~basic_string();
        r.animName.mString.~basic_string();
    }
}

struct Outcome {
    std::string log, vec, records;
    long long blocks = 0;
    bool overflow = false;
    bool operator==(const Outcome &o) const
    {
        return log == o.log && vec == o.vec && records == o.records && blocks == o.blocks && overflow == o.overflow;
    }
};

void Report(difftest::Context &ctx, const char *what, uint32_t seed, const Outcome &a, const Outcome &b)
{
    auto at = [](const std::string &x, const std::string &y) {
        size_t i = 0;
        while (i < x.size() && i < y.size() && x[i] == y[i]) ++i;
        return i;
    };
    if (a.log != b.log) {
        const size_t i = at(a.log, b.log);
        ctx.Fail("%s seed %u log differs at %u: orig '%.60s' ours '%.60s'", what, seed, unsigned(i), a.log.c_str() + i,
                 b.log.c_str() + i);
    }
    if (a.vec != b.vec) {
        const size_t i = at(a.vec, b.vec);
        ctx.Fail("%s seed %u vector differs at %u: orig '%.60s' ours '%.60s'", what, seed, unsigned(i),
                 a.vec.c_str() + i, b.vec.c_str() + i);
    }
    if (a.records != b.records) ctx.Fail("%s seed %u records differ at %u", what, seed, unsigned(at(a.records, b.records)));
    if (a.blocks != b.blocks) ctx.Fail("%s seed %u blocks: orig %lld ours %lld", what, seed, a.blocks, b.blocks);
    if (a.overflow || b.overflow) ctx.Fail("%s seed %u: log overflow", what, seed);
}

struct World {
    SavedGlobals saved;
    StringSlotPatch patch;
    World()
    {
        for (void *&slot : gNameVT) slot = nullptr;
        gNameVT[5] = reinterpret_cast<void *>(&NameText);
        gNameVT[33] = reinterpret_cast<void *>(&NameDestroy);
    }
};

} // namespace

DIFF_TEST(SG_AnimDump_NameMatches, 0x271ac0)
{
    World world;
    auto orig = ctx.Original<bool(__cdecl *)(const char *)>(0x271ac0);
    std::vector<std::string> names = {"", "chair", "big_CHAIR_x", "the air", "lam", "LAMP", "zebra", " x", "\t",
                                      "a_long_object_name_past_the_short_buffer_x"};
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            const OldVector old = SetUpOldVector(rng);
            const std::string &name = Pick(names, rng);
            ClearLog();
            const bool r = side == 0 ? orig(name.c_str()) : nTSSG::DumpNameMatches(name.c_str());
            Logf("= %d", int(r));
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
            if (old.block) std::allocator<FakeName>().deallocate(old.block, old.cap);
            uint32_t *v = DumpVector();
            v[0] = v[1] = v[2] = 0;
        }
        if (!(out[0] == out[1])) Report(ctx, "match", seed, out[0], out[1]);
        ++ctx.cases;
    }
}

DIFF_TEST(SG_AnimDump_SetNames, 0x273350)
{
    World world;
    auto orig = ctx.Original<void(__cdecl *)(const char *)>(0x273350);
    for (uint32_t seed = 1; seed <= 3000; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            const OldVector old = SetUpOldVector(rng);
            const std::string list = RandomList(rng);
            const bool null = rng() % 8 == 0;
            ClearLog();
            {
                difftest::AllocationCounter count;
                if (side == 0) orig(null ? nullptr : list.c_str());
                else nTSSG::SetDumpNames(null ? nullptr : list.c_str());
                count.Stop();
                out[side].blocks = count.Blocks();
            }
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
            DumpAndFreeVector(out[side].vec, old);
            // A block the call kept was freed with the vector; one it replaced was freed by the call.
        }
        if (!(out[0] == out[1])) Report(ctx, "set", seed, out[0], out[1]);
        ++ctx.cases;
    }
}

DIFF_TEST(SG_AnimDump_TrackRecords, 0x26fa70)
{
    World world;
    auto orig = ctx.Original<void(__cdecl *)(const char *, uint32_t)>(0x26fa70);
    for (uint32_t seed = 1; seed <= 600; ++seed) {
        Outcome out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed);
            SetUpRecords(rng);
            static constexpr int32_t kNexts[] = {0, 1, 199, 398, 399, 400};
            *GameAddress<int32_t>(AnimTrackRecords::kNext) = rng() % 2 ? kNexts[rng() % 6] : int32_t(rng() % 400);
            const OldVector old = SetUpOldVector(rng);
            const std::string list = RandomList(rng);
            const bool null = rng() % 6 == 0;
            // The flag is a byte: garbage above it.
            static constexpr uint8_t kBytes[] = {0, 1, 0x80};
            const uint32_t flag = (rng() & 0xffffff00u) | kBytes[rng() % 3];
            ClearLog();
            {
                difftest::AllocationCounter count;
                if (side == 0) orig(null ? nullptr : list.c_str(), flag);
                else reinterpret_cast<void(__cdecl *)(const char *, uint32_t)>(&nTSSG::DumpTrackRecords)(
                         null ? nullptr : list.c_str(), flag);
                count.Stop();
                out[side].blocks = count.Blocks();
            }
            out[side].log.assign(gLog, gLen);
            out[side].overflow = gOverflow;
            DumpAndFreeVector(out[side].vec, old);
            DumpAndFreeRecords(out[side].records);
        }
        if (!(out[0] == out[1])) Report(ctx, "dump", seed, out[0], out[1]);
        ++ctx.cases;
    }
}
