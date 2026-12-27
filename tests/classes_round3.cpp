// Differential tests for the lane IC members that don't byte-match (src/misc/ClassesRound3.h): the roof extents
// (tRoofObject, the four getters and both vertex counts through them) and the two person record readers (their locals
// start at 0).
#include "difftest.h"
#include "game/game.h"
#include "misc/ClassesRound3.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

float RandomCoordinate(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return static_cast<float>(rng() % 64) * 0.5f;             // on the half-tile grid
    case 1: return -static_cast<float>(rng() % 64) * 0.25f;
    case 2: {                                                           // any bit pattern (NaN, infinities, denormals)
        uint32_t u = rng();
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    default: return static_cast<float>(static_cast<int32_t>(rng() % 20000) - 10000) / 97.0f;
    }
}

void RandomRoof(std::mt19937 &rng, nTSWorld::tRoofObject &roof)
{
    auto *bytes = reinterpret_cast<uint8_t *>(&roof);
    for (size_t i = 0; i < sizeof roof; ++i) bytes[i] = static_cast<uint8_t>(rng());
    roof.mX0 = RandomCoordinate(rng);
    roof.mX1 = rng() % 6 == 0 ? roof.mX0 : RandomCoordinate(rng);
    roof.mY0 = RandomCoordinate(rng);
    roof.mY1 = rng() % 6 == 0 ? roof.mY0 : RandomCoordinate(rng);
    static const int32_t kTypes[] = {1, 0x12, 2, 0, 3, 0x11, 0x13};
    roof.mType = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : kTypes[rng() % 7];
    // Flags: 0, 1 or any other byte (the original tests each against 0).
    uint8_t *flags[] = {&roof.mHasEaves, &roof.mRidgeAlongX, &roof.mNoEavesX, &roof.mNoEavesY};
    for (uint8_t *flag : flags) *flag = rng() % 3 == 0 ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(rng() % 2);
    roof.mEavesX = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
    roof.mEavesY = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
}

} // namespace

// Random roofs (corners in either order, equal corners, any float bit pattern, every roof type the getters test plus
// others, flag bytes 0, 1 and other values): the four getters' results compared bit for bit, and both vertex counts
// (which call the getters). The roof must be unchanged.
DIFF_TEST(RoofObject_Extents, 0x3efff0)
{
    std::mt19937 rng(0x49430001);
    auto maxX = ctx.Original<float(__thiscall *)(const void *)>(0x3efff0);
    auto maxY = ctx.Original<float(__thiscall *)(const void *)>(0x3f0060);
    auto minX = ctx.Original<float(__thiscall *)(const void *)>(0x3f00d0);
    auto minY = ctx.Original<float(__thiscall *)(const void *)>(0x3f0140);
    auto countX = ctx.Original<int32_t(__thiscall *)(const void *)>(0x3f3e00);
    auto countY = ctx.Original<int32_t(__thiscall *)(const void *)>(0x3f3e40);
    for (int i = 0; i < 50000; ++i) {
        nTSWorld::tRoofObject roof[2];
        RandomRoof(rng, roof[0]);
        std::memcpy(static_cast<void *>(&roof[1]), &roof[0], sizeof roof[0]); // padding too
        uint32_t o[6] = {Bits(maxX(&roof[0])), Bits(maxY(&roof[0])), Bits(minX(&roof[0])), Bits(minY(&roof[0])),
                         static_cast<uint32_t>(countX(&roof[0])), static_cast<uint32_t>(countY(&roof[0]))};
        uint32_t u[6] = {Bits(roof[1].GetMaxX()), Bits(roof[1].GetMaxY()), Bits(roof[1].GetMinX()), Bits(roof[1].GetMinY()),
                         static_cast<uint32_t>(roof[1].nTSWorld::tRoofObject::XVertexCount()), static_cast<uint32_t>(roof[1].nTSWorld::tRoofObject::YVertexCount())};
        ctx.cases += 6;
        static const char *const kNames[] = {"GetMaxX 0x3efff0", "GetMaxY 0x3f0060", "GetMinX 0x3f00d0",
                                             "GetMinY 0x3f0140", "XVertexCount 0x3f3e00", "YVertexCount 0x3f3e40"};
        for (int k = 0; k < 6; ++k)
            if (o[k] != u[k])
                ctx.Fail("%s: type 0x%x flags %u %u %u %u: original 0x%08x, ours 0x%08x", kNames[k], roof[0].mType,
                         roof[0].mHasEaves, roof[0].mRidgeAlongX, roof[0].mNoEavesX, roof[0].mNoEavesY, o[k], u[k]);
        if (std::memcmp(&roof[0], &roof[1], sizeof roof[0]) != 0) ctx.Fail("roof changed differently");
    }
}

namespace {
struct Call { // a virtual call: slot, receiver, argument
    int slot;
    const void *self;
    uint32_t arg;
    bool operator==(const Call &o) const { return slot == o.slot && self == o.self && arg == o.arg; }
};
std::vector<Call> gCalls;

uint32_t gInnerAnswer = 0;
uint32_t __fastcall InnerAccept(const void *self, void *, uint32_t file)
{
    gCalls.push_back({10, self, file});
    return gInnerAnswer;
}
} // namespace

// The image-file filter (both anonymous copies share 0x6f877e): null and non-null inner filters, the inner filter's
// slot 10 answering 0, 1, other low bytes, and garbage above al. The result byte, the calls made and the filter.
DIFF_TEST(ImgFileFilter_Accept, 0x6f877e)
{
    std::mt19937 rng(0x49430005);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x6f877e);
    void *innerVTable[16] = {};
    innerVTable[10] = reinterpret_cast<void *>(&InnerAccept);
    const void *inner[2] = {innerVTable, nullptr};
    for (int i = 0; i < 20000; ++i) {
        uint32_t answer = (rng() & 0xffffff00u) | (rng() % 3 == 0 ? rng() & 0xff : rng() % 2);
        uint32_t file = rng();
        cTSImgFileFilter filter[2];
        filter[0].mInner = rng() % 5 == 0 ? nullptr : reinterpret_cast<ifaces::cTSImgFileFilterInner *>(inner);
        filter[1] = filter[0];
        uint32_t results[2];
        std::vector<Call> calls[2];
        for (int side = 0; side < 2; ++side) {
            gInnerAnswer = answer;
            gCalls.clear();
            void *f = reinterpret_cast<void *>(static_cast<uintptr_t>(file));
            results[side] = side == 0 ? orig(&filter[0], f) & 0xff : static_cast<uint32_t>(filter[1].Accept(f));
            calls[side] = gCalls;
        }
        ++ctx.cases;
        if (results[0] != results[1] || calls[0] != calls[1] || std::memcmp(&filter[0], &filter[1], sizeof filter[0]) != 0)
            ctx.Fail("inner %p answer 0x%x: original %u (%zu calls), ours %u (%zu calls)", filter[0].mInner, answer,
                     results[0], calls[0].size(), results[1], calls[1].size());
    }
}

// ---- the person record readers (cMotiveInc 0x51e8e0, cObjectRecord 0x51e930) ----
// A scripted stream: reads at or past gReadFailAt fail and set the error. A failed read into the record under test
// leaves it alone; one into a local writes 0 for the original (its locals are uninitialised, so a read that writes
// nothing has no defined result there) and nothing for ours, which runs on a poisoned stack: ours must start its locals
// at 0. Calls are logged (slot, value delivered or ~0 on failure).
namespace {
struct ReadCall {
    int slot;
    uint32_t value;
    bool operator==(const ReadCall &o) const { return slot == o.slot && value == o.value; }
};
std::vector<ReadCall> gReads;
std::vector<uint32_t> gWords;
size_t gReadCursor = 0, gReadFailAt = 0;
bool gStreamError = false, gWriteOnFail = false;
const void *gRecordLo = nullptr, *gRecordHi = nullptr;

template <class T> bool Deliver(int slot, T *out)
{
    const size_t index = gReadCursor++;
    if (index >= gReadFailAt || index >= gWords.size()) {
        gStreamError = true;
        gReads.push_back({slot, ~0u});
        const bool inRecord = out >= gRecordLo && out < gRecordHi;
        if (gWriteOnFail && !inRecord) std::memset(out, 0, sizeof(T));
        return false;
    }
    uint32_t word = gWords[index];
    gReads.push_back({slot, word});
    std::memcpy(out, &word, sizeof(T));
    return true;
}
bool __fastcall StreamGetUint8(void *, void *, uint8_t *out) { return Deliver(5, out); }
bool __fastcall StreamGetSint32(void *, void *, int32_t *out) { return Deliver(8, out); }
bool __fastcall StreamGetFloat32(void *, void *, float *out) { return Deliver(12, out); }
uint32_t __fastcall StreamGetError(void *, void *)
{
    gReads.push_back({18, gStreamError});
    return gStreamError ? 0x4c : 0; // any non-zero error
}

// The object reference service (TSGlobals slot 26) and the counted objects it hands out.
uint32_t __fastcall RefAddRef(void *self, void *)
{
    gReads.push_back({101, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self))});
    return 2;
}
uint32_t __fastcall RefRelease(void *self, void *)
{
    gReads.push_back({102, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self))});
    return 1;
}
void *gRefVTable[4] = {nullptr, reinterpret_cast<void *>(&RefAddRef), reinterpret_cast<void *>(&RefRelease), nullptr};
const void *gRefObjects[3] = {gRefVTable, gRefVTable, gRefVTable};
// 0: leave the out alone, 1: null, 2..4: one of the objects.
int gRefAnswer = 0;
void __fastcall ServiceReadRef(void *, void *, void *stream, void **out)
{
    gReads.push_back({61, static_cast<uint32_t>(gRefAnswer)});
    (void)stream;
    if (gRefAnswer == 1) *out = nullptr;
    else if (gRefAnswer >= 2) *out = const_cast<const void **>(&gRefObjects[gRefAnswer - 2]);
}
void *gServiceVTable[64] = {};
const void *gService = gServiceVTable;
void *__fastcall GlobalsObjectTable(void *, void *) { return const_cast<const void **>(&gService); }
void *gGlobalsVTable[34] = {};
const void *gGlobals = gGlobalsVTable;

void *gStreamVTable[20] = {};
const void *gStream = gStreamVTable;

void SetUpFakes()
{
    gStreamVTable[5] = reinterpret_cast<void *>(&StreamGetUint8);
    gStreamVTable[8] = reinterpret_cast<void *>(&StreamGetSint32);
    gStreamVTable[12] = reinterpret_cast<void *>(&StreamGetFloat32);
    gStreamVTable[18] = reinterpret_cast<void *>(&StreamGetError);
    gServiceVTable[61] = reinterpret_cast<void *>(&ServiceReadRef);
    gGlobalsVTable[26] = reinterpret_cast<void *>(&GlobalsObjectTable);
}

// Fills the stack ours will use with `word`, so a local it forgets to start reads as garbage.
__declspec(noinline) void PoisonStack(uint32_t word)
{
    volatile uint32_t pad[512];
    for (size_t i = 0; i < 512; ++i) pad[i] = word;
}

uint32_t RandomWord(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return rng() % 3;
    case 1: return 0xffffff00u | (rng() & 0xff);
    default: return rng();
    }
}

void PrepareStream(const std::vector<uint32_t> &words, size_t failAt, bool writeOnFail, const void *record, size_t size)
{
    gWords = words;
    gReadCursor = 0;
    gReadFailAt = failAt;
    gStreamError = false;
    gWriteOnFail = writeOnFail;
    gReads.clear();
    gRecordLo = record;
    gRecordHi = static_cast<const uint8_t *>(record) + size;
}

// Restores the TS globals cell when the test ends.
struct GlobalsCell {
    static constexpr uint32_t kRva = 0x10cc288;
    uint32_t saved = *GameAddress<uint32_t>(kRva);
    GlobalsCell() { *GameAddress<uint32_t>(kRva) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&gGlobals)); }
    ~GlobalsCell() { *GameAddress<uint32_t>(kRva) = saved; }
};
} // namespace

// Three random words (garbage above the read width), the stream failing from each read on (0 = silent, 3 = none),
// any starting record: the result byte, the record and the reads made. The original's failed reads into its locals
// write 0; ours write nothing on a stack poisoned with 2 and with 0xa5a5a5a5.
DIFF_TEST(PersonMotiveInc_Read, 0x51e8e0)
{
    SetUpFakes();
    std::mt19937 rng(0x49430006);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const void *)>(0x51e8e0);
    for (int i = 0; i < 4000; ++i) {
        std::vector<uint32_t> words = {RandomWord(rng), RandomWord(rng), RandomWord(rng)};
        const size_t failAt = i % 4;
        cTSPersonMotiveInc start;
        uint32_t raw[4] = {rng(), rng(), rng(), rng()};
        std::memcpy(&start, raw, sizeof start);
        cTSPersonMotiveInc o;
        std::memcpy(&o, &start, sizeof o); // padding too: the whole object is compared
        PrepareStream(words, failAt, true, &o, sizeof o);
        const uint32_t ro = orig(&o, &gStream) & 0xff;
        const std::vector<ReadCall> readsO = gReads;
        for (uint32_t poison : {2u, 0xa5a5a5a5u}) {
            cTSPersonMotiveInc u;
            std::memcpy(&u, &start, sizeof u); // padding too: the whole object is compared
            PrepareStream(words, failAt, false, &u, sizeof u);
            PoisonStack(poison);
            const uint32_t ru = u.Read(reinterpret_cast<ifaces::cIGZIStream *>(&gStream));
            ++ctx.cases;
            if (ro != ru || readsO != gReads || std::memcmp(&o, &u, sizeof o) != 0)
                ctx.Fail("fail at %zu, poison 0x%x: original %u motive %d, ours %u motive %d", failAt, poison, ro,
                         o.mMotive, ru, u.mMotive);
        }
    }
}

// As above, plus the reference service answering nothing, null, the record's own object or another; the record's
// object null or set. Also the AddRef / Release calls on the objects, in order.
DIFF_TEST(PersonObjectRecord_Read, 0x51e930)
{
    SetUpFakes();
    GlobalsCell cell;
    std::mt19937 rng(0x49430007);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const void *)>(0x51e930);
    for (int i = 0; i < 6000; ++i) {
        std::vector<uint32_t> words = {RandomWord(rng), RandomWord(rng)};
        const size_t failAt = i % 3;
        const int answer = static_cast<int>(rng() % 5);
        cTSPersonObjectRecord start;
        uint32_t raw[3] = {rng(), 0, rng()};
        std::memcpy(&start, raw, sizeof start);
        const uint32_t pick = rng() % 3;
        start.mObject =
            pick == 0 ? nullptr : reinterpret_cast<cIGZUnknown *>(const_cast<const void **>(&gRefObjects[pick == 1 ? 0 : 1]));
        cTSPersonObjectRecord o;
        std::memcpy(&o, &start, sizeof o); // padding too: the whole object is compared
        gRefAnswer = answer;
        PrepareStream(words, failAt, true, &o, sizeof o);
        const uint32_t ro = orig(&o, &gStream) & 0xff;
        const std::vector<ReadCall> readsO = gReads;
        for (uint32_t poison : {2u, 0xa5a5a5a5u}) {
            cTSPersonObjectRecord u;
            std::memcpy(&u, &start, sizeof u); // padding too: the whole object is compared
            gRefAnswer = answer;
            PrepareStream(words, failAt, false, &u, sizeof u);
            PoisonStack(poison);
            const uint32_t ru = u.Read(reinterpret_cast<ifaces::cIGZIStream *>(&gStream));
            ++ctx.cases;
            if (ro != ru || readsO != gReads || std::memcmp(&o, &u, sizeof o) != 0)
                ctx.Fail("fail at %zu, answer %d, poison 0x%x: original %u value %d flag %u, ours %u value %d flag %u",
                         failAt, answer, poison, ro, o.mFrame, o.mSetsGroupObject, ru, u.mFrame, u.mSetsGroupObject);
        }
    }
}
