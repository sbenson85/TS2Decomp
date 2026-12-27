// Differential tests of the lane IC / IG slots once held by byte match alone (src/misc/ClassesRound3.h,
// src/misc/ClassesRound4.h): QueryInterface, AddRef / Release, Destroy, the font renderer's draw slots, the hit
// semaphore's name, the food judging filter, the path heuristic, the person records' writers and BitMask. The deleting
// destructors and destructors are in tests/deleting_destructors.cpp.
//
// Each case runs the original and ours on blocks of the object's size filled with the same random bytes, the first word
// a probe vtable (tests/slot_probe.h: every slot logs its receiver and arguments and answers from a seeded generator),
// inside a shape::DeleteRecorder window. Compared: the result (the byte for bool slots), the probe calls, the deletes
// and the block's bytes afterwards (the recorder keeps a deleted block readable), with addresses inside the block, the
// out pointer and the test's extra region written as their offsets.
#include "difftest.h"
#include "code_patch.h"
#include "slot_probe.h"

#include "game/game.h"
#include "gz/cGZBufferFontBlit.h"
#include "misc/ClassesRound3.h"
#include "rz/cRZFTPClientLowLevel.h"
#include "rz/cRZHTTPFtpClient.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "misc/ClassesRound4.h"

#include <cmath>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

constexpr uint32_t kBlockWord = 0xb10c0000;  // + offset: an address inside the object
constexpr uint32_t kOutWord = 0x0e7e0000;    // the out pointer's address
constexpr uint32_t kRegionWord = 0xe0e00000; // + offset: an address inside the test's extra region
constexpr uint32_t kOutStart = 0x5a5a5a5a;   // what the out pointer holds before the call

const uint8_t *gRegion = nullptr; // the extra region of the current side (glyphs, a target object)
size_t gRegionSize = 0;

uint32_t Norm(uint32_t w, const uint8_t *block, size_t size, const void *out)
{
    uintptr_t p = w;
    if (p >= uintptr_t(block) && p < uintptr_t(block) + size) return kBlockWord + uint32_t(p - uintptr_t(block));
    if (p == uintptr_t(out)) return kOutWord;
    if (gRegion && p >= uintptr_t(gRegion) && p < uintptr_t(gRegion) + gRegionSize)
        return kRegionWord + uint32_t(p - uintptr_t(gRegion));
    return w;
}

struct Run {
    uint32_t result;
    uint32_t out;
    std::vector<uint32_t> log;
    std::vector<uint32_t> deletes; // (block, size) pairs, normalised
    std::vector<uint8_t> bytes;
    bool operator==(const Run &o) const
    {
        return result == o.result && out == o.out && log == o.log && deletes == o.deletes && bytes == o.bytes;
    }
};

// Set for cCompletionObj's release: the original stores its vtable in the block it then frees, ours does not (nothing
// reads a freed block), so word 0 of a deleted block is left out.
bool gIgnoreDeletedVTable = false;

// One side: a fresh block filled from `seed`, `prepare(block, rng)` (the same draws on both sides), then `call(block,
// &out)` inside the recording window.
template <class Prepare, class Call>
Run RunOne(shape::DeleteRecorder &deletes, size_t size, uint32_t seed, uint32_t mask, Prepare prepare, Call call)
{
    Run r{};
    auto *block = static_cast<uint8_t *>(::operator new(size < 4 ? 4 : size));
    std::mt19937 rng(seed);
    for (size_t k = 0; k < size; ++k) block[k] = uint8_t(rng());
    void *out = reinterpret_cast<void *>(uintptr_t(kOutStart));
    prepare(block, rng);
    probe::Reset(seed);
    deletes.Begin();
    uint32_t result = call(block, &out);
    deletes.End();
    r.result = Norm(result & mask, block, size, &out);
    r.out = Norm(uint32_t(uintptr_t(out)), block, size, &out);
    for (uint32_t w : probe::Log()) r.log.push_back(Norm(w, block, size, &out));
    for (int i = 0; i < deletes.Count(); ++i) {
        r.deletes.push_back(Norm(uint32_t(uintptr_t(deletes.At(i).block)), block, size, &out));
        r.deletes.push_back(deletes.At(i).size);
    }
    r.bytes.assign(block, block + size);
    bool freed = deletes.Deleted(block);
    if (freed && gIgnoreDeletedVTable) std::fill_n(r.bytes.begin(), 4, uint8_t(0));
    deletes.Release();
    if (!freed) ::operator delete(block);
    return r;
}

template <class Prepare, class Orig, class Ours>
void Compare(difftest::Context &ctx, const char *name, size_t size, uint32_t seed, uint32_t mask, Prepare prepare,
             Orig orig, Ours ours)
{
    shape::DeleteRecorder deletes;
    Run a = RunOne(deletes, size, seed, mask, prepare, orig);
    Run b = RunOne(deletes, size, seed, mask, prepare, ours);
    ++ctx.cases;
    if (!(a == b))
        ctx.Fail("%s seed 0x%x: result 0x%x/0x%x, out 0x%x/0x%x, %zu/%zu probe words, %zu/%zu delete words, bytes %s",
                 name, seed, a.result, b.result, a.out, b.out, a.log.size(), b.log.size(), a.deletes.size() / 2,
                 b.deletes.size() / 2, a.bytes == b.bytes ? "same" : "differ");
}

void SetWord(uint8_t *block, size_t offset, uint32_t value) { std::memcpy(block + offset, &value, 4); }
void SetVTable(uint8_t *block, const probe::Table &table) { SetWord(block, 0, uint32_t(uintptr_t(&table))); }

// Reference counts around every comparison the Release slots make (signed and unsigned).
uint32_t RefCount(std::mt19937 &rng, int i)
{
    static const uint32_t kCounts[] = {0, 1, 2, 3, 0x7fffffff, 0x80000000, 0x80000001, 0xffffffff};
    return i < 8 ? kCounts[i] : (rng() % 2 ? kCounts[rng() % 8] : rng());
}

// ---- QueryInterface ----

// Ours as a qualified call, so the object's probe vtable serves only the calls the member makes.
template <class T> using QueryFn = bool (*)(T *, uint32_t, void **);
#define QUERY(T) +[](T *self, uint32_t id, void **o) { return self->T::QueryInterface(id, o); }
#define MEMBER(T, name) +[](T *self) { return self->T::name(); }

// The ids the class answers, near misses, the other classes' ids and random ones; `nullOut`: also with a null out
// pointer (the slots that refuse it). The probe's slot 1 (AddRef) logged.
template <class T>
void CheckQuery(difftest::Context &ctx, const char *name, uint32_t rva, QueryFn<T> ours, std::vector<uint32_t> ids,
                bool nullOut)
{
    static probe::Table table;
    table.Set<1, 0>();
    static const uint32_t kOthers[] = {0,          1,          2,          0x1b3637c6, 0xddcf3bd7, 0x6d548978,
                                       0x50edec76, 0x452294aa, 0x7ec0006,  0xc6ae7085, 0xa8bc2a75, 0xffffffff};
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(rva);
    std::mt19937 rng(rva);
    std::vector<uint32_t> list = ids;
    for (uint32_t id : ids) list.insert(list.end(), {id - 1, id + 1, id ^ 0x80000000});
    list.insert(list.end(), std::begin(kOthers), std::end(kOthers));
    for (int i = 0; i < 20; ++i) list.push_back(rng());
    for (uint32_t id : list)
        for (int nul = 0; nul < (nullOut ? 2 : 1); ++nul) {
            auto prepare = [](uint8_t *b, std::mt19937 &) { SetVTable(b, table); };
            Compare(
                ctx, name, sizeof(T), rng(), 0xff, prepare,
                [&](uint8_t *b, void **out) { return orig(b, id, nul ? nullptr : out); },
                [&](uint8_t *b, void **out) -> uint32_t {
                    return ours(reinterpret_cast<T *>(b), id, nul ? nullptr : out);
                });
        }
}

// ---- Release / AddRef ----

// A count at `offset` from RefCount; `table` answers the slots the release calls at the last reference.
template <class T>
void CheckRelease(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t (*ours)(T *), size_t offset,
                  const probe::Table &table)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(rva);
    std::mt19937 rng(rva);
    for (int i = 0; i < 40; ++i) {
        uint32_t count = RefCount(rng, i);
        auto prepare = [&](uint8_t *b, std::mt19937 &) {
            SetVTable(b, table);
            SetWord(b, offset, count);
        };
        Compare(ctx, name, sizeof(T), rng(), 0xffffffff, prepare, [&](uint8_t *b, void **) { return orig(b); },
                [&](uint8_t *b, void **) { return ours(reinterpret_cast<T *>(b)); });
    }
}

// The shutdown member a Destroy slot calls first (the image's at its RVA, which ours calls through OriginalFunction).
void __fastcall Shutdown(void *self, void *) { probe::Log().insert(probe::Log().end(), {0x5d0, probe::Word(self)}); }

template <class T, class OurClass>
void CheckDestroy(difftest::Context &ctx, const char *name, uint32_t rva, uint32_t shutdownRva, bool(__fastcall *ourShutdown)(OurClass *, void *),
                                           void (*ours)(T *))
{
    static probe::Table table;
    table.Set<3, 1>();
    table.Set<4, 1>();
    shape::StandIn shutdown(shutdownRva, ourShutdown, &Shutdown);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(rva);
    std::mt19937 rng(rva);
    for (int i = 0; i < 8; ++i) {
        auto prepare = [](uint8_t *b, std::mt19937 &) { SetVTable(b, table); };
        Compare(ctx, name, sizeof(T), rng(), 0, prepare, [&](uint8_t *b, void **) { return orig(b); },
                [&](uint8_t *b, void **) {
                    ours(reinterpret_cast<T *>(b));
                    return 0u;
                });
    }
}

} // namespace

// The QueryInterface slots: the class's ids (1 and its own, in either order) hand out this and AddRef it.
DIFF_TEST(ClassesSlots_QueryInterface, 0xb2523a)
{
    CheckQuery<cCompletionObj>(ctx, "cCompletionObj", 0xb2523a, QUERY(cCompletionObj), {1, 0x1b3637c6}, false);
    CheckQuery<cHitSem>(ctx, "cHitSem", 0xb2e266, QUERY(cHitSem), {1, 0xddcf3bd7}, false);
    using State = nTSSG::cDisplayListDynamicRenderStrategyState;
    CheckQuery<State>(ctx, "cDisplayListDynamicRenderStrategyState", 0x373d20, QUERY(State), {1, 0x6d548978},
                      true);
    CheckQuery<cTSImgFileFilter>(ctx, "cTSImgFileFilter", 0x6f8f52, QUERY(cTSImgFileFilter), {0x50edec76},
                                 true);
    CheckQuery<cRZFTPClient>(ctx, "cRZFTPClient", 0x997c9e, QUERY(cRZFTPClient), {1, 0x452294aa}, false);
    CheckQuery<cGZClipboardManagerClipboardData>(ctx, "cGZClipboardManagerClipboardData", 0xc6dd75,
                                                 QUERY(cGZClipboardManagerClipboardData), {1, 0x7ec0006},
                                                 false);
    CheckQuery<cTSWinDragAndDropMessageFilter>(ctx, "cTSWinDragAndDropMessageFilter", 0x7453bb,
                                               QUERY(cTSWinDragAndDropMessageFilter), {0xc6ae7085}, false);
}

// The Release slots at counts 0, 1, 2, around the sign bit and random: the count left, the result, the slot called at
// the last reference (with its argument) or the delete of the block (cCompletionObj: its vtable stored first).
DIFF_TEST(ClassesSlots_Release, 0xb25272)
{
    static probe::Table byArg;  // the deleting destructors called with 1
    static probe::Table noArgs; // the Destroy slots
    byArg.Set<3, 1>();
    byArg.Set<4, 1>();
    byArg.Set<7, 1>();
    noArgs.Set<4, 0>();
    noArgs.Set<5, 0>();
    gIgnoreDeletedVTable = true;
    CheckRelease(ctx, "cCompletionObj", 0xb25272, MEMBER(cCompletionObj, Release), 4, byArg);
    gIgnoreDeletedVTable = false;
    CheckRelease(ctx, "cHitSem", 0xb2e3d0, MEMBER(cHitSem, Release), 4, byArg);
    CheckRelease(ctx, "cRZFTPClientLowLevel", 0x997ea6, MEMBER(cRZFTPClientLowLevel, Release), 4, noArgs);
    CheckRelease(ctx, "cRZFTPClient", 0x997e91, MEMBER(cRZFTPClient, Release), 4, noArgs);
    using State = nTSSG::cDisplayListDynamicRenderStrategyState;
    CheckRelease(ctx, "cDisplayListDynamicRenderStrategyState", 0x373d50, MEMBER(State, Release), 0x60, byArg);
    CheckRelease(ctx, "cDisplayListDynamicRenderStrategyState::AddRef", 0x370cc0, MEMBER(State, AddRef), 0x60, byArg);
    CheckRelease(ctx, "cGZBufferFontRenderer", 0x90e41f, MEMBER(cGZBufferFontRenderer, Release), 4, byArg);
    CheckRelease(ctx, "cTSWinDragAndDropMessageFilter", 0x745404, MEMBER(cTSWinDragAndDropMessageFilter, Release), 4, byArg);
}

// Destroy: the shutdown member (stood in for, logged), then the deleting destructor slot with 1.
DIFF_TEST(ClassesSlots_Destroy, 0x99766b)
{
    CheckDestroy<cRZFTPClientLowLevel>(ctx, "cRZFTPClientLowLevel", 0x99766b, 0x998514,
                 &cRZFTPClientLowLevelAdapters::Shutdown, +[](cRZFTPClientLowLevel *s) { s->cRZFTPClientLowLevel::Destroy(); });
    CheckDestroy<cRZFTPClient>(ctx, "cRZFTPClient", 0x997654, 0x9984f3, &cRZFTPClientAdapters::Shutdown,
                 +[](cRZFTPClient *s) { s->cRZFTPClient::Destroy(); });
}

// cHitSem::GetName: the string's slot 17 (Copy) with the name's address (+8); true.
DIFF_TEST(HitSem_GetName, 0xb2d992)
{
    static probe::Table table;
    table.Set<17, 1>();
    static probe::Object target = {&table, {}};
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0xb2d992);
    std::mt19937 rng(0xb2d992);
    for (int i = 0; i < 16; ++i)
        Compare(
            ctx, "GetName", sizeof(cHitSem), rng(), 0xff, [](uint8_t *, std::mt19937 &) {},
            [&](uint8_t *b, void **) { return orig(b, &target); },
            [&](uint8_t *b, void **) -> uint32_t { return reinterpret_cast<cHitSem *>(b)->cHitSem::GetName(reinterpret_cast<cIGZString &>(target)); });
}

namespace {
// The output stream of the record writers: the setters (slots 5, 8, 12) log their value (SetUint8 its byte: the bits
// above it are the caller's register), GetError (slot 18) answers from the probe.
uint32_t __fastcall SetUint8Byte(void *self, void *, uint32_t value)
{
    probe::Log().insert(probe::Log().end(), {5, probe::Word(self), value & 0xff});
    return probe::Answer();
}
probe::Table gStreamTable;
probe::Object gStreamObject = {&gStreamTable, {}};
probe::Table gServiceTable; // the object table: slot 62 writes an object reference
probe::Object gService = {&gServiceTable, {}};
void *__fastcall GlobalsObjectTable(void *, void *) { return &gService; }
probe::Table gGlobalsTable; // TSGlobals: slot 26 is the object table
probe::Object gGlobals = {&gGlobalsTable, {}};

void SetUpStream()
{
    gStreamTable.Set<8, 1>();
    gStreamTable.Set<12, 1>();
    gStreamTable.Set<18, 0>();
    gStreamTable.slots[5] = reinterpret_cast<void *>(&SetUint8Byte);
    gServiceTable.Set<62, 2>();
    gGlobalsTable.slots[26] = reinterpret_cast<void *>(&GlobalsObjectTable);
}

// Points the TS globals cell (0x10cc288) at gGlobals while the test runs.
struct GlobalsCell {
    static constexpr uint32_t kRva = 0x10cc288;
    uint32_t saved = *GameAddress<uint32_t>(kRva);
    GlobalsCell() { *GameAddress<uint32_t>(kRva) = probe::Word(&gGlobals); }
    ~GlobalsCell() { *GameAddress<uint32_t>(kRva) = saved; }
};
} // namespace

// The person record writers: random records, the stream's GetError answering 0, 1, garbage above al and random; the
// result byte, the writes in order (the object reference through TSGlobals' object table) and the record compared.
DIFF_TEST(PersonRecords_Write, 0x5243a0)
{
    SetUpStream();
    GlobalsCell cell;
    std::mt19937 rng(0x5243a0);
    auto motive = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x5243a0);
    auto object = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x5243f0);
    for (int i = 0; i < 400; ++i) {
        auto none = [](uint8_t *, std::mt19937 &) {};
        Compare(
            ctx, "cTSPersonMotiveInc::Write", sizeof(cTSPersonMotiveInc), rng(), 0xff, none,
            [&](uint8_t *b, void **) { return motive(b, &gStreamObject); },
            [&](uint8_t *b, void **) -> uint32_t {
                return reinterpret_cast<cTSPersonMotiveInc *>(b)->cTSPersonMotiveInc::Write(
                    reinterpret_cast<ifaces::cIGZOStream *>(&gStreamObject));
            });
        Compare(
            ctx, "cTSPersonObjectRecord::Write", sizeof(cTSPersonObjectRecord), rng(), 0xff, none,
            [&](uint8_t *b, void **) { return object(b, &gStreamObject); },
            [&](uint8_t *b, void **) -> uint32_t {
                return reinterpret_cast<cTSPersonObjectRecord *>(b)->cTSPersonObjectRecord::Write(
                    reinterpret_cast<ifaces::cIGZOStream *>(&gStreamObject));
            });
    }
}

// cGZClipboardManagerClipboardData::QueryData: no data (false), or the data object's QueryInterface (slot 0) with the
// id and the out pointer, its answer returned.
DIFF_TEST(ClipboardData_QueryData, 0xc6daf4)
{
    static probe::Table table;
    table.Set<0, 2>();
    static probe::Object data = {&table, {}};
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(0xc6daf4);
    std::mt19937 rng(0xc6daf4);
    for (int i = 0; i < 200; ++i) {
        const uint32_t id = rng() % 3 ? rng() % 4 : rng();
        const bool withData = i % 3 != 0;
        auto prepare = [&](uint8_t *b, std::mt19937 &) {
            reinterpret_cast<cGZClipboardManagerClipboardData *>(b)->mObject =
                withData ? reinterpret_cast<cIGZUnknown *>(&data) : nullptr;
        };
        Compare(
            ctx, "QueryData", sizeof(cGZClipboardManagerClipboardData), rng(), 0xff, prepare,
            [&](uint8_t *b, void **out) { return orig(b, id, out); },
            [&](uint8_t *b, void **out) -> uint32_t {
                auto *self = reinterpret_cast<cGZClipboardManagerClipboardData *>(b);
                return self->cGZClipboardManagerClipboardData::QueryData(id, out);
            });
    }
}

// BitMask (cdecl): every bit position its callers use (0..31).
DIFF_TEST(BitMask, 0xb39370)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb39370);
    for (uint32_t bit = 0; bit < 32; ++bit) {
        ++ctx.cases;
        if (orig(bit) != BitMask(bit)) ctx.Fail("bit %u: original 0x%x, ours 0x%x", bit, orig(bit), BitMask(bit));
    }
}

namespace {
// The glyph blitter 0x90bbba (ours, hooked; called by DrawGlyphs as a thiscall with ten words): logs the renderer, the
// words, the destination as its offset in the glyph array and the source rectangle's four values; answers the probe.
uint32_t __fastcall BlitStand(void *self, void *, uint32_t a, uint32_t buffer, const int32_t *dest, uint32_t code,
                              uint32_t pixels, const int32_t *rect, uint32_t pitch, uint32_t mode, uint32_t colours,
                              uint32_t clip)
{
    probe::Log().insert(probe::Log().end(), {0xb17, probe::Word(self), a, buffer, probe::Word(dest), code, pixels,
                                             uint32_t(rect[0]), uint32_t(rect[1]), uint32_t(rect[2]),
                                             uint32_t(rect[3]), pitch, mode, colours, clip});
    return probe::Answer();
}
} // namespace

// The font renderer's draw slots. BeginDraw / EndDraw: the surface's slot 6 / 7 with the colour key, its answer
// returned. DrawGlyphs: 0 to 5 glyphs, codes around 0x20 and random, each drawn glyph's blit (stood in for) with its
// rectangle; true.
DIFF_TEST(BufferFontRenderer_Draw, 0x90c0af)
{
    static probe::Table surfaceTable;
    surfaceTable.Set<6, 1>();
    surfaceTable.Set<7, 1>();
    static probe::Object surface = {&surfaceTable, {}};
    auto begin = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void *, uint32_t)>(0x90bba9);
    auto end = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void *, uint32_t)>(0x90c118);
    auto draw = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, void *, uint32_t, uint32_t, uint32_t,
                                                    uint32_t)>(0x90c0af);
    using Glyph = cGZBufferFontRenderer::Glyph;
    shape::StandIn blit(0x90bbba, &cGZBufferFontRendererCode::Blit, &BlitStand);
    std::mt19937 rng(0x90c0af);
    auto none = [](uint8_t *, std::mt19937 &) {};
    for (int i = 0; i < 300; ++i) {
        uint32_t w[6] = {rng(), rng(), rng(), rng(), rng(), rng()};
        // Narrowing (docs/verification.md): BeginDraw and EndDraw return bool on cIGZFontRenderer, so compare the low
        // byte (0xff) rather than stale upper eax bytes left by Lock/Unlock; callers only test al.
        Compare(
            ctx, "BeginDraw", sizeof(cGZBufferFontRenderer), rng(), 0xff, none,
            [&](uint8_t *b, void **) { return begin(b, w[0], &surface, w[1]); },
            [&](uint8_t *b, void **) -> uint32_t {
                return reinterpret_cast<cGZBufferFontRenderer *>(b)->cGZBufferFontRenderer::BeginDraw(
                    reinterpret_cast<cIGZFont *>(uintptr_t(w[0])), reinterpret_cast<cIGZBuffer *>(&surface), w[1]);
            });
        Compare(
            ctx, "EndDraw", sizeof(cGZBufferFontRenderer), rng(), 0xff, none,
            [&](uint8_t *b, void **) { return end(b, w[0], &surface, w[1]); },
            [&](uint8_t *b, void **) -> uint32_t {
                return reinterpret_cast<cGZBufferFontRenderer *>(b)->cGZBufferFontRenderer::EndDraw(
                    reinterpret_cast<cIGZFont *>(uintptr_t(w[0])), reinterpret_cast<cIGZBuffer *>(&surface), w[1]);
            });
        Glyph glyphs[2][5];
        const uint32_t count = i % 6;
        for (uint32_t k = 0; k < 5; ++k) {
            auto *words = reinterpret_cast<uint32_t *>(&glyphs[0][k]);
            for (size_t n = 0; n < sizeof(Glyph) / 4; ++n) words[n] = rng();
            static const uint32_t kCodes[] = {0, 0x1f, 0x20, 0x21, 0x41, 0x80000000};
            glyphs[0][k].code = rng() % 4 ? kCodes[rng() % 6] : rng();
        }
        std::memcpy(glyphs[1], glyphs[0], sizeof glyphs[0]);
        int side = 0;
        auto glyphsFor = [&](int s) {
            gRegion = reinterpret_cast<const uint8_t *>(glyphs[s]);
            gRegionSize = sizeof glyphs[s];
            return glyphs[s];
        };
        Compare(
            ctx, "DrawGlyphs", sizeof(cGZBufferFontRenderer), rng(), 0xff, none,
            [&](uint8_t *b, void **) { return draw(b, w[0], w[1], glyphsFor(side++), count, w[2], w[3], w[4]); },
            [&](uint8_t *b, void **) -> uint32_t {
                return reinterpret_cast<cGZBufferFontRenderer *>(b)->cGZBufferFontRenderer::DrawGlyphs(
                    reinterpret_cast<cIGZFont *>(uintptr_t(w[0])), reinterpret_cast<cIGZBuffer *>(uintptr_t(w[1])),
                    glyphsFor(side++), count, w[2], reinterpret_cast<const uint32_t *>(uintptr_t(w[3])),
                    reinterpret_cast<const cGZRect *>(uintptr_t(w[4])));
            });
        gRegion = nullptr;
        ++ctx.cases;
        if (std::memcmp(glyphs[0], glyphs[1], sizeof glyphs[0]) != 0) ctx.Fail("DrawGlyphs changed the glyphs");
    }
}
