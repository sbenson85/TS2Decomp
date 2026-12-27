// Differential tests for nTSSG::cImageReadback (lane 261128b, animation recorder R1): src/sg/cImageReadback.h.
//
// RVAs this file verifies: AlignUp16 0x401f00, the constructor 0x401f10 (and BuildYuvTables 0x402a60), the destructor
// 0x401fb0, AddRef 0x4020e0, ConvertYuvToRgb 0x4020f0, Begin 0x402360 (CreateResources 0x402390, SetupMode2 0x402550,
// SetupMode1 0x402680, EnsureVertexDecl 0x402940, SetBaseStates 0x403ea0, ReleaseTargets 0x4040e0), Upsample2xRow
// 0x402bb0, AverageRows 0x402c10, IsMode1 0x402ca0, QueryInterface 0x402cb0, ReadFrame 0x402ce0, ReadYuv 0x403340
// (lane 261128c), Release 0x403e70, ReleaseAll 0x404080 and IsReady 0x404150.
//
// Four tests:
//   ImageReadbackRows: AlignUp16, Upsample2xRow and AverageRows on random rows (every length 0..40, tails of each
//     count % 4, and long rows), the whole output buffer compared (so a write past the row is seen).
//   ImageReadbackTables: the constructor on the same memory on both sides (the luma table holds this-relative
//     addresses), at several addresses and fills; every byte after the vtable word compared.
//   ImageReadbackConvert: ConvertYuvToRgb on one object (the original constructor's tables) with random planes, odd and
//     even sizes, pitches and widths up to 0x1100 (the scratch past 0x1000 bytes takes the aligned-block path); the
//     output buffer compared whole, and the heap balance (difftest::AllocationCounter) zero on both sides.
//   ImageReadbackSequence (the slots test too): each seed runs a sequence of calls on one object (game new; the
//     original constructor and the game's vtable 0xdc21d4, or cImageReadbackAdapters::Construct and our vtable) and
//     records every result, every call on the fakes with its arguments, the vertex and index data written, the output
//     buffer and the object's fields after each call; QueryInterface, AddRef and Release go through each side's
//     vtable, the rest are called at their RVAs (original) or as our members. The last Release is recorded by a
//     shape::DeleteRecorder (the object 0xf8c, the scratch block). ReadYuv runs inside ReadFrame's mode 1 (the scratch's
//     planes) and on its own: planes anywhere with drawn pitches (Y now and then upwards), empty and odd sizes, and the
//     kept size planted at the rectangle's rounded size and one either side (each unsigned check at its boundary); the
//     vertices it writes (all 20), its indices, the pixel constants each pass sets, every call and the planes compared.
//
// The fakes, each after its real producer:
//   - the director (GZCOM 0x1ae18d stood in): GetClassObject (cIGZCOM 3) makes a new counted fake
//     for the vertex array, index array and render target classes;
//   - the arrays (cIDynamicVertexArray: 6 IsCreated, 15 Lock, 16 Unlock (every reserved vertex or index recorded), 20
//     Reserve, 22 GetOffset, 23 Create);
//   - the render target (cILockableRenderTarget: 6 IsCreated, 20/21 GetWidth/GetHeight, 22 GetPixelFormat, 26 Lock, 27
//     Unlock, 29 Create);
//   - the device (GetCurrentDeviceCached 0x18ae40 stood in; cIDeviceDX 16 GetDeviceEnumConst, 20 GetStateConst, 29/30
//     BeginScene/EndScene, 32 DrawIndexedPrimitive, 35 IsDeviceReady, 39 GetBackBuffer), its limits (cIDeviceEnum 21
//     GetLimit) and its state (cIDeviceState 9 Reset, 10 CreateStateBlock, 11 ApplyStateBlock, 12 ApplyStateCommand,
//     13 SetTexture, 14-18 the shaders, declaration, stream and indices, 22 LockPixelFloatConstants (a drawn fill each
//     lock, the 16 words recorded at each draw), 25 SetProjection, 26 SetWorld, 28 Validate);
//   - the managers (stood in at their cached getters 0x18acd0, 0x18dcf0, 0x18dd70, 0x18ddf0): pixel formats 6 GetARGB,
//     vertex formats 3-5 (and the format's 11 GetStreamSize, 15 GetOffsetAny), declarations 3 GetDeclaration, shader
//     programs 3 AssembleProgram (the text compared by length and hash);
//   - the texture (cITextureBase 17/18 GetWidth/GetHeight).
// What every fake answers is drawn from one generator per side, seeded alike, in call order.
//
// Narrowings (each a demand beyond what the original ensures or reaches):
//   - ReadFrame's mode 1 converts scratch bytes ReadYuv never writes (the chroma sample past width / 2 for odd widths,
//     the row past height / 2 for odd heights): heap leftovers in the original, at places that move with the plane's
//     16-aligned start (runs before this fill failed on different seeds each time). The scratch is filled with one
//     drawn byte on both sides before each ReadFrame;
//   - ReadYuv is never given a negative width or height: one that rounds up to 0 passes its checks and copies rows
//     without end (or a negative length), in the original too; ReadFrame never passes one (its sides are at least 1).
//   - the pad byte between each state command's id and size is masked (the original's stack as it was; ours zero);
//   - the length errors of std::vector (a throw) are not run: the harness can't run throws, and no size the game asks
//     for reaches them;
//   - the destructor's leftover words in the freed block are not compared (notes/decisions.md, 2026-11-22).
#include "vt_pairs.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "stack_out.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "rz/StaticGetters.h"
#include "sg/cImageReadback.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using nTSSG::cImageReadback;

namespace nTSSG {
struct cImageReadbackTestAccess {
    static void Convert(cImageReadback *object, uint8_t *dst, int32_t pitch, const uint8_t *y, int32_t yPitch,
                        const uint8_t *cr, int32_t crPitch, const uint8_t *cb, int32_t cbPitch, uint32_t width,
                        uint32_t height)
    {
        object->ConvertYuvToRgb(dst, pitch, y, yPitch, cr, crPitch, cb, cbPitch, width, height);
    }
};
} // namespace nTSSG

namespace {

constexpr uint32_t kGameVTable = 0xdc21d4;
constexpr uint32_t kGameSlots[3] = {0x402cb0, 0x4020e0, 0x403e70};
constexpr uint32_t kSize = cImageReadback::kSize;

std::vector<std::string> *gRecord;
std::mt19937 gDraw; // what the fakes answer

uint32_t Draw(uint32_t n) { return n ? uint32_t(gDraw() % n) : 0; }

void Note(const char *fmt, ...)
{
    char buffer[0x2000]; // room for the longest dump line (a cut line would hide differences)
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    gRecord->emplace_back(buffer);
}

#define FN(f) reinterpret_cast<void *>(&f)

uint32_t Word(const void *object, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(object) + offset, 4);
    return w;
}

uint32_t Hash(const void *data, size_t size, uint32_t hash = 2166136261u)
{
    const auto *const bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *p) { ::operator delete(p); }

// Same-thread first-difference report of two records.
bool Differ(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<std::string> &expected,
            const std::vector<std::string> &actual)
{
    const size_t n = expected.size() < actual.size() ? expected.size() : actual.size();
    size_t i = 0;
    while (i < n && expected[i] == actual[i]) ++i;
    if (i == n && expected.size() == actual.size()) return false;
    ctx.Fail("%s seed %u line %u: original '%s' ours '%s' (previous '%s')", what, unsigned(seed), unsigned(i),
             i < expected.size() ? expected[i].c_str() : "<end>", i < actual.size() ? actual[i].c_str() : "<end>",
             i > 0 ? expected[i - 1].c_str() : "");
    return true;
}

// =====================================================================================================================
// ImageReadbackRows: AlignUp16, Upsample2xRow, AverageRows
// =====================================================================================================================

void CompareRows(difftest::Context &ctx, uint32_t seeds)
{
    using Align = uint32_t(__cdecl *)(uint32_t);
    using Upsample = void(__cdecl *)(uint8_t *, const uint8_t *, int32_t);
    using Average = void(__cdecl *)(uint8_t *, const uint8_t *, const uint8_t *, int32_t);
    static uint8_t a[0x2400], b[0x2400], out[2][0x4800];
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        std::mt19937 random(seed);
        // AlignUp16: ordinary addresses, the multiples of 16 and their neighbours, the top of the range.
        for (int i = 0; i < 16; ++i) {
            uint32_t p = random();
            if (i % 4 == 1) p &= ~15u;
            if (i % 4 == 2) p = 0xfffffff0u + (random() % 16);
            if (i % 4 == 3) p = (random() % 64);
            const uint32_t expected = ctx.Original<Align>(0x401f00)(p);
            const uint32_t actual =
                uint32_t(uintptr_t(cImageReadback::AlignUp16(reinterpret_cast<void *>(uintptr_t(p)))));
            if (expected != actual) ctx.Fail("AlignUp16 %08x: original %08x ours %08x", p, expected, actual);
        }
        for (uint8_t &v : a) v = uint8_t(random());
        for (uint8_t &v : b) v = uint8_t(random());
        if (seed % 5 == 0) // the extremes, where a carry between bytes would show
            for (size_t i = 0; i < sizeof(a); ++i) a[i] = (random() & 1) ? 0xff : 0, b[i] = (random() & 1) ? 0xff : 0;
        int32_t count = seed <= 42 ? int32_t(seed) - 2 : int32_t(random() % 0x2000);
        if (seed > 42 && seed % 3 == 0) count = int32_t(random() % 64);
        const uint32_t from = random() % 8, to = random() % 8; // unaligned rows
        const uint8_t fill = uint8_t(random());
        for (int side = 0; side < 2; ++side) {
            std::memset(out[side], fill, sizeof(out[side]));
            if (side == 0) ctx.Original<Upsample>(0x402bb0)(out[side] + to, a + from, count);
            else cImageReadback::Upsample2xRow(out[side] + to, a + from, count);
        }
        if (std::memcmp(out[0], out[1], sizeof(out[0])) != 0) {
            size_t i = 0;
            while (out[0][i] == out[1][i]) ++i;
            ctx.Fail("Upsample2xRow seed %u count %d: byte %u original %02x ours %02x", unsigned(seed), count,
                     unsigned(i), out[0][i], out[1][i]);
        }
        for (int side = 0; side < 2; ++side) {
            std::memset(out[side], fill, sizeof(out[side]));
            if (side == 0) ctx.Original<Average>(0x402c10)(out[side] + to, a + from, b + to, count);
            else cImageReadback::AverageRows(out[side] + to, a + from, b + to, count);
        }
        if (std::memcmp(out[0], out[1], sizeof(out[0])) != 0) {
            size_t i = 0;
            while (out[0][i] == out[1][i]) ++i;
            ctx.Fail("AverageRows seed %u count %d: byte %u original %02x ours %02x", unsigned(seed), count,
                     unsigned(i), out[0][i], out[1][i]);
        }
    }
}

// =====================================================================================================================
// ImageReadbackTables: the constructor
// =====================================================================================================================

alignas(16) uint8_t gObjectMemory[kSize + 64];

void CompareTables(difftest::Context &ctx, uint32_t seeds)
{
    using Ctor = void *(__thiscall *)(void *);
    static uint8_t saved[kSize];
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        std::mt19937 random(seed);
        uint8_t *const memory = gObjectMemory + (random() % 16) * 4;
        const uint8_t fill = uint8_t(random());
        std::memset(memory, fill, kSize);
        void *const original = ctx.Original<Ctor>(0x401f10)(memory);
        std::memcpy(saved, memory, kSize);
        std::memset(memory, fill, kSize);
        void *const ours = nTSSG::cImageReadbackAdapters::Construct(reinterpret_cast<cImageReadback *>(memory), nullptr);
        if (original != memory || ours != memory) ctx.Fail("seed %u: the constructor did not return this", unsigned(seed));
        if (Word(saved, 0) != uint32_t(uintptr_t(ctx.image.At<void>(kGameVTable)))) ctx.Fail("the game's vtable not set");
        if (Word(memory, 0) == Word(saved, 0)) ctx.Fail("our object has the game's vtable");
        for (uint32_t offset = 4; offset < kSize; ++offset)
            if (saved[offset] != memory[offset]) {
                ctx.Fail("seed %u fill %02x: byte +%x original %02x ours %02x (word original %08x ours %08x)",
                         unsigned(seed), fill, offset, saved[offset], memory[offset], Word(saved, offset & ~3u),
                         Word(memory, offset & ~3u));
                break;
            }
        // Release at count 0 (only count 1 destroys): the original and ours on the fresh object, the count compared.
        {
            using Rel = uint32_t(__thiscall *)(void *);
            const uint32_t originalResult = ctx.Original<Rel>(0x403e70)(memory);
            const uint32_t originalCount = Word(memory, 0x4c);
            std::memcpy(memory + 0x4c, saved + 0x4c, 4);
            const uint32_t ourResult = reinterpret_cast<cImageReadback *>(memory)->Release();
            if (originalResult != ourResult || originalCount != Word(memory, 0x4c))
                ctx.Fail("seed %u: Release at count 0: original %08x (count %08x) ours %08x (count %08x)", unsigned(seed),
                         originalResult, originalCount, ourResult, Word(memory, 0x4c));
            std::memcpy(memory + 0x4c, saved + 0x4c, 4);
        }
        // Ours let go (nothing allocated yet: the scratch vector is empty).
        reinterpret_cast<cImageReadback *>(memory)->~cImageReadback();
    }
}

// =====================================================================================================================
// ImageReadbackConvert: ConvertYuvToRgb
// =====================================================================================================================

void CompareConvert(difftest::Context &ctx, uint32_t seeds)
{
    using Convert = void(__thiscall *)(void *, uint8_t *, int32_t, const uint8_t *, int32_t, const uint8_t *, int32_t,
                                       const uint8_t *, int32_t, uint32_t, uint32_t);
    using Ctor = void *(__thiscall *)(void *);
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    static std::vector<uint8_t> y, cr, cb, out[2];
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        std::mt19937 random(seed);
        uint8_t *const memory = gObjectMemory + (random() % 16) * 4;
        std::memset(memory, 0xcd, kSize);
        void *const object = ctx.Original<Ctor>(0x401f10)(memory);
        uint32_t width, height;
        const uint32_t kind = random() % 8;
        if (kind == 0) width = 0x1000 + random() % 0x100, height = 1 + random() % 4; // the large scratch
        else if (kind == 1) width = 1 + random() % 4, height = 1 + random() % 6;
        else width = 1 + random() % 96, height = 1 + random() % 48;
        const uint32_t chromaWidth = (width + 1) & ~1u;
        const int32_t pitch = int32_t(width * 3 + random() % 9);
        const int32_t yPitch = int32_t(width + random() % 9);
        const int32_t cPitch = int32_t(chromaWidth / 2 + random() % 5);
        const uint32_t chromaRows = (height + 1) / 2 + 1;
        y.assign(size_t(yPitch) * height + 16, 0);
        cr.assign(size_t(cPitch) * chromaRows + 16, 0);
        cb.assign(size_t(cPitch) * chromaRows + 16, 0);
        const bool extremes = random() % 4 == 0; // the ends of the tables (the clamps) and the green carry
        for (auto *plane : {&y, &cr, &cb})
            for (uint8_t &v : *plane) v = extremes ? uint8_t((random() & 1) ? 0xff - random() % 16 : random() % 16) : uint8_t(random());
        const uint8_t fill = uint8_t(random());
        int64_t blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            out[side].assign(size_t(pitch) * height + 64, fill);
            difftest::AllocationCounter heap;
            if (side == 0)
                ctx.Original<Convert>(0x4020f0)(object, out[side].data(), pitch, y.data(), yPitch, cr.data(), cPitch,
                                                cb.data(), cPitch, width, height);
            else
                nTSSG::cImageReadbackTestAccess::Convert(static_cast<cImageReadback *>(object), out[side].data(), pitch,
                                                          y.data(), yPitch, cr.data(), cPitch, cb.data(), cPitch,
                                                          width, height);
            heap.Stop();
            blocks[side] = int64_t(heap.Blocks());
        }
        if (blocks[0] != 0 || blocks[1] != 0)
            ctx.Fail("seed %u: blocks left original %lld ours %lld", unsigned(seed), (long long)blocks[0],
                     (long long)blocks[1]);
        if (out[0] != out[1]) {
            size_t i = 0;
            while (out[0][i] == out[1][i]) ++i;
            ctx.Fail("seed %u %ux%u pitch %d: byte %u (row %u) original %02x ours %02x", unsigned(seed), width, height,
                     pitch, unsigned(i), unsigned(i / size_t(pitch)), out[0][i], out[1][i]);
        }
    }
}

// =====================================================================================================================
// ImageReadbackSequence
// =====================================================================================================================

// A counted, named fake; `created` answers IsCreated, `value` is a kind's own number (a format's stride, an array's
// reserved stride), `count` an array's reserved count.
struct Fake {
    void *const *vtable;
    char name[12];
    int refs;
    uint32_t created;
    uint32_t value;
    uint32_t count;
};

void *gArrayVT[24], *gTargetVT[30], *gResourceVT[8], *gFormatVT[16], *gDeviceVT[40], *gEnumVT[22], *gStateVT[29],
    *gDirectorVT[4], *gFormatsVT[6], *gDeclsVT[4], *gShadersVT[4], *gPixelVT[7], *gTextureVT[19], *gPlainVT[4];

constexpr int kPool = 96;
Fake gPool[kPool];
int gPoolUsed;
Fake gDevice, gEnum, gState, gDirector, gFormats, gDecls, gShaders, gPixels, gPixelFormat, gTexture, gBackBuffer;
void *gObject; // the object under test

void SetName(Fake *fake, void *const *vtable, const char *format, int index = 0)
{
    fake->vtable = vtable;
    std::snprintf(fake->name, sizeof(fake->name), format, index);
    fake->refs = 0;
    fake->created = 0;
    fake->value = 0;
    fake->count = 0;
}

Fake *NewFake(void *const *vtable, const char *prefix)
{
    if (gPoolUsed >= kPool) {
        Note("pool exhausted");
        gPoolUsed = 0;
    }
    Fake *const fake = &gPool[gPoolUsed];
    char format[16];
    std::snprintf(format, sizeof(format), "%s%%d", prefix);
    SetName(fake, vtable, format, gPoolUsed++);
    return fake;
}

std::string Name(const void *p)
{
    if (!p) return "null";
    if (p == gObject) return "self";
    for (int i = 0; i < gPoolUsed; ++i)
        if (p == &gPool[i]) return gPool[i].name;
    for (const Fake *f : {&gDevice, &gEnum, &gState, &gDirector, &gFormats, &gDecls, &gShaders, &gPixels, &gPixelFormat,
                          &gTexture, &gBackBuffer})
        if (p == f) return f->name;
    if (gObject) {
        const auto at = uintptr_t(p), base = uintptr_t(gObject);
        if (at >= base && at < base + kSize) {
            char line[24];
            std::snprintf(line, sizeof(line), "self+%x", unsigned(at - base));
            return line;
        }
    }
    return "other";
}
std::string NameWord(uint32_t w)
{
    const std::string name = Name(reinterpret_cast<const void *>(uintptr_t(w)));
    if (name != "other" && w) return name;
    char line[12];
    std::snprintf(line, sizeof(line), "%08x", w);
    return line;
}
const char *N(const void *p)
{
    static std::string ring[8];
    static int next;
    std::string &s = ring[next++ % 8];
    s = Name(p);
    return s.c_str();
}

void __fastcall FakeTrap(Fake *self, void *) { Note("%s: an unexpected slot", self ? self->name : "?"); }
uint32_t __fastcall FakeAddRef(Fake *self, void *)
{
    Note("%s.AddRef -> %d", self->name, self->refs + 1);
    return uint32_t(++self->refs);
}
uint32_t __fastcall FakeRelease(Fake *self, void *)
{
    Note("%s.Release -> %d", self->name, self->refs - 1);
    return uint32_t(--self->refs);
}
bool __fastcall FakeIsCreated(Fake *self, void *)
{
    Note("%s.IsCreated -> %u", self->name, self->created);
    return self->created != 0;
}

// The director: a new fake of the class asked for.
uint32_t __fastcall FakeGetClassObject(Fake *, void *, uint32_t classId, uint32_t iid, void **out)
{
    Fake *made;
    if (classId == 0xbbfffce5) made = NewFake(gArrayVT, "va");
    else if (classId == 0x9c043807) made = NewFake(gArrayVT, "ia");
    else if (classId == 0x4dee64d7) made = NewFake(gTargetVT, "rt");
    else made = NewFake(gPlainVT, "obj");
    made->created = Draw(4) == 0;
    made->refs = 1;
    Note("director.GetClassObject %08x %08x out %s -> %s created %u", classId, iid, N(*out), made->name, made->created);
    *out = made;
    return 1;
}
void *StandDirector() { return &gDirector; }

// The arrays.
alignas(16) uint8_t gVertexBytes[0x800], gIndexBytes[0x80];
bool __fastcall FakeArrayCreate(Fake *self, void *, void *device, uint32_t size, uint32_t kind)
{
    const bool ok = Draw(6) != 0;
    if (ok) self->created = 1;
    Note("%s.Create %s %x %u -> %d", self->name, N(device), size, kind, int(ok));
    return ok;
}
void __fastcall FakeArrayReserve(Fake *self, void *, uint32_t stride, uint32_t count)
{
    Note("%s.Reserve %u %u", self->name, stride, count);
    self->value = stride;
    self->count = count;
}
void *__fastcall FakeArrayLock(Fake *self, void *, uint32_t write, uint32_t offset, uint32_t size)
{
    Note("%s.Lock %u %u %u", self->name, write & 0xff, offset, size);
    return self->name[0] == 'v' ? static_cast<void *>(gVertexBytes) : static_cast<void *>(gIndexBytes);
}
void __fastcall FakeArrayUnlock(Fake *self, void *)
{
    std::string line = std::string(self->name) + ".Unlock:";
    char word[12];
    // Every vertex (index) the last Reserve asked room for: the stride times the count (ReadFrame 4 vertices and 6
    // indices, ReadYuv 20 and 12), at least four vertices and 0x20 index bytes, plus four vertices past the room (so
    // a write past it is seen), bounded by the buffers.
    uint32_t reserved = self->value * self->count;
    const uint32_t least = self->name[0] == 'v' ? (self->value < 0x40 ? self->value : 0x40) * 4 : 0x20;
    if (reserved < least) reserved = least;
    if (self->name[0] == 'v') reserved += (self->value < 0x40 ? self->value : 0x40) * 4;
    const uint32_t bytes = self->name[0] == 'v' ? (reserved < sizeof(gVertexBytes) ? reserved : sizeof(gVertexBytes))
                                                : (reserved < sizeof(gIndexBytes) ? reserved : sizeof(gIndexBytes));
    const uint8_t *const data = self->name[0] == 'v' ? gVertexBytes : gIndexBytes;
    for (uint32_t off = 0; off < bytes; off += 4) std::snprintf(word, sizeof(word), " %08x", Word(data, off)), line += word;
    Note("%s", line.c_str());
}
uint32_t __fastcall FakeArrayOffset(Fake *self, void *)
{
    const uint32_t offset = self->name[0] == 'v' ? Draw(4) * 0x60 + Draw(3) * 4 : Draw(64) * 2;
    Note("%s.GetOffset -> %u", self->name, offset);
    return offset;
}

// The render target.
alignas(16) uint8_t gPixelBits[0x8000];
bool __fastcall FakeTargetCreate(Fake *self, void *, void *device, uint32_t width, uint32_t height, void *format)
{
    const bool ok = Draw(6) != 0;
    if (ok) self->created = 1;
    Note("%s.Create %s %u %u %s -> %d", self->name, N(device), width, height, N(format), int(ok));
    return ok;
}
uint32_t __fastcall FakeTargetWidth(Fake *self, void *)
{
    const uint32_t v = 1 + Draw(64);
    Note("%s.GetWidth -> %u", self->name, v);
    return v;
}
uint32_t __fastcall FakeTargetHeight(Fake *self, void *)
{
    const uint32_t v = 1 + Draw(64);
    Note("%s.GetHeight -> %u", self->name, v);
    return v;
}
bool __fastcall FakeTargetLock(Fake *self, void *, nGZGraphic4::cSurfaceLock *lock, uint32_t readOnly)
{
    Note("%s.Lock %s %u", self->name, Name(lock) == "other" ? "lock" : N(lock), readOnly & 0xff);
    ++self->refs;
    lock->surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(self); // the fake stands in for the surface
    lock->rect = RECT{0, 0, 64, 64};
    lock->bits = gPixelBits;
    lock->pitch = int32_t(0x100 + Draw(8) * 4);
    lock->rowBytes = 0x100;
    lock->rows = 64;
    difftest::FillOut(lock, sizeof(*lock));
    return true;
}
// cISurface 22 GetPixelFormat (ReadYuv asks and drops the answer).
void *__fastcall FakeTargetPixelFormat(Fake *self, void *)
{
    Note("%s.GetPixelFormat", self->name);
    return &gPixelFormat;
}
void __fastcall FakeTargetUnlock(Fake *self, void *, nGZGraphic4::cSurfaceLock *lock)
{
    Note("%s.Unlock surface %s bits %s pitch %d", self->name, N(lock->surface), lock->bits == gPixelBits ? "pixels" : "other",
         lock->pitch);
}

// The vertex format.
uint32_t __fastcall FakeStreamSize(Fake *self, void *, uint32_t stream)
{
    self->value = 20 + Draw(6) * 4;
    Note("%s.GetStreamSize %u -> %u", self->name, stream, self->value);
    return self->value;
}
uint32_t __fastcall FakeOffsetAny(Fake *self, void *, uint32_t usage, uint32_t index)
{
    const uint32_t room = self->value >= 12 ? self->value - (usage == 0x5b830781 ? 12 : 8) : 0;
    const uint32_t offset = Draw(room / 4 + 1) * 4;
    Note("%s.GetOffsetAny %08x %u -> %u", self->name, usage, index & 0xff, offset);
    return offset;
}

// The managers.
void __fastcall FakeBeginFormat(Fake *, void *) { Note("formats.BeginFormat"); }
void __fastcall FakeAddElement(Fake *, void *, uint32_t stream, uint32_t type, uint32_t usage, uint32_t index)
{
    Note("formats.AddElement %u %u %08x %u", stream, type, usage, index & 0xff);
}
uint32_t __fastcall FakeEndFormat(Fake *, void *, void **out)
{
    Fake *const format = NewFake(gFormatVT, "fmt");
    format->refs = 1;
    Note("formats.EndFormat out %s -> %s", N(*out), format->name);
    *out = format;
    return 1;
}
bool __fastcall FakeGetDeclaration(Fake *, void *, void *device, void *format, void **out)
{
    const bool ok = Draw(6) != 0;
    Note("decls.GetDeclaration %s %s out %s -> %d", N(device), N(format), N(*out), int(ok));
    if (ok) {
        Fake *const declaration = NewFake(gResourceVT, "decl");
        declaration->refs = 1;
        declaration->created = Draw(8) != 0;
        Note("  made %s created %u", declaration->name, declaration->created);
        *out = declaration;
    }
    return ok;
}
int32_t __fastcall FakeAssemble(Fake *, void *, void *device, const char *text, uint32_t size, void **out, void *errors,
                                uint32_t flags)
{
    const int32_t result = Draw(6) == 0 ? 1 : 0;
    Note("shaders.AssembleProgram %s size %u hash %08x out %s errors %s flags %u -> %d", N(device), size,
         Hash(text, size), N(*out), errors ? "set" : "null", flags, result);
    if (result == 0 && Draw(8) != 0) {
        Fake *const shader = NewFake(gResourceVT, "sh");
        shader->refs = 1;
        shader->created = Draw(8) != 0;
        Note("  made %s created %u", shader->name, shader->created);
        *out = shader;
    }
    return result;
}
void *__fastcall FakeGetARGB(Fake *, void *, uint32_t bits, uint32_t a, uint32_t r, uint32_t g, uint32_t b)
{
    void *const format = Draw(8) == 0 ? nullptr : &gPixelFormat;
    Note("pixels.GetARGB %u %u %u %u %u -> %s", bits, a, r, g, b, N(format));
    return format;
}
void *StandPixels() { return &gPixels; }
void *StandFormats() { return &gFormats; }
void *StandDecls() { return &gDecls; }
void *StandShaders() { return &gShaders; }

// The device and its limits.
void *__fastcall FakeGetEnum(Fake *, void *)
{
    Note("device.GetDeviceEnumConst");
    return &gEnum;
}
void *__fastcall FakeGetState(Fake *, void *)
{
    Note("device.GetStateConst");
    return &gState;
}
uint32_t __fastcall FakeBeginScene(Fake *, void *)
{
    Note("device.BeginScene");
    return 1;
}
uint32_t __fastcall FakeEndScene(Fake *, void *)
{
    Note("device.EndScene");
    return 1;
}
// The pixel shader constants (cIDeviceState 22 LockPixelFloatConstants, the device's own buffer in the game): a fill at
// each lock, the eight words recorded at the next draw.
uint32_t gConstants[16];
void *__fastcall FakeLockConstants(Fake *, void *, uint32_t start, uint32_t count)
{
    Note("state.LockPixelFloatConstants %u %u", start, count);
    for (uint32_t &w : gConstants) w = 0xcdcd0000u + uint32_t(Draw(0x10000));
    return gConstants;
}
void __fastcall FakeDraw(Fake *, void *, uint32_t type, uint32_t count, int32_t base, uint32_t minIndex, uint32_t vertices,
                         uint32_t start)
{
    Note("device.DrawIndexedPrimitive %u %u %d %u %u %u", type, count, base, minIndex, vertices, start);
    std::string line = "  constants";
    char word[12];
    for (uint32_t w : gConstants) std::snprintf(word, sizeof(word), " %08x", w), line += word;
    Note("%s", line.c_str());
}
bool __fastcall FakeIsReady(Fake *, void *)
{
    const bool ready = Draw(8) != 0;
    Note("device.IsDeviceReady -> %d", int(ready));
    return ready;
}
void *__fastcall FakeBackBuffer(Fake *, void *, uint32_t index)
{
    Note("device.GetBackBuffer %u", index);
    return &gBackBuffer;
}
nGZGraphic4::cIDeviceDX *__cdecl StandDevice()
{
    Note("GetCurrentDeviceCached");
    return reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&gDevice);
}
uint32_t __fastcall FakeGetLimit(Fake *, void *, uint32_t index)
{
    uint32_t v = Draw(3);
    if (index == 3) v = 2 + Draw(4); // stages: 2..5 (the boundary 4)
    Note("enum.GetLimit %u -> %u", index, v);
    return v;
}

// The device state.
void __fastcall FakeReset(Fake *, void *, uint32_t groups) { Note("state.Reset %x", groups); }
void __fastcall FakeCreateBlock(Fake *, void *, uint32_t groups, uint32_t outWord)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(outWord));
    Note("state.CreateStateBlock %x %s holding %s", groups, N(out), N(*out));
    if (Draw(8) == 0) return;
    Fake *const block = NewFake(gResourceVT, "blk");
    block->refs = 1;
    block->created = Draw(8) != 0;
    Note("  made %s created %u", block->name, block->created);
    *out = block;
}
void __fastcall FakeApplyBlock(Fake *, void *, uint32_t word)
{
    Note("state.ApplyStateBlock %s", NameWord(word).c_str());
}
void __fastcall FakeApplyCommand(Fake *, void *, uint32_t word)
{
    const auto *const words = reinterpret_cast<const uint32_t *>(uintptr_t(word));
    const uint32_t size = words[1] >> 16, id = words[1] & 0xff;
    std::string line;
    char head[96];
    std::snprintf(head, sizeof(head), "state.ApplyStateCommand vtable %08x id %u size %u:",
                  vtpair::ToGame(words[0]) - uint32_t(uintptr_t(GameAddress<void>(0))), id, size);
    line = head;
    for (uint32_t off = 8; off < size && off < 0x80; off += 4) {
        uint32_t w = words[off / 4];
        // A one-byte command (cCullModeState, id 4): the device reads byte 8 only; the three bytes after it are padding
        // (the original's are the lighting command's leftovers in the same stack slot).
        // The same for every command with byte fields before its end (gz/RenderStates.h): the padding after them masked.
        const uint32_t vtable = vtpair::ToGame(words[0]) - uint32_t(uintptr_t(GameAddress<void>(0)));
        if (vtable == 0xd9c5c4 || vtable == 0xd9c5e8) w &= 0xff;             // cull mode, clipping: +8
        if (vtable == 0xd9c5b8) w &= 0xffff;                                 // depth test: +8, +9
        if (vtable == 0xda0224) w &= 0xffffff;                               // fixed-function lighting: +8..0xa
        if (vtable == 0xd9c618 && off == 0x14) w &= 0xff;                    // texture blend: result argument +0x14
        if (vtable == 0xd9c63c && off == 0xc) w &= 0xffff;                   // texture filter: +0xc, +0xd
        if (vtable == 0xd9c630 && off == 0xc) w &= 0xffffff;                 // texture addressing: +0xc..0xe
        line += " " + NameWord(w);
    }
    Note("%s", line.c_str());
}
void __fastcall FakeSetTexture(Fake *, void *, uint32_t index, void *texture)
{
    Note("state.SetTexture %u %s", index, N(texture));
}
void __fastcall FakeSetVS(Fake *, void *, void *p) { Note("state.SetVertexShader %s", N(p)); }
void __fastcall FakeSetPS(Fake *, void *, void *p) { Note("state.SetPixelShader %s", N(p)); }
void __fastcall FakeSetDecl(Fake *, void *, void *p) { Note("state.SetVertexDeclaration %s", N(p)); }
void __fastcall FakeSetStream(Fake *, void *, uint32_t stream, void *vb, uint32_t stride, uint32_t offset)
{
    Note("state.SetStreamSource %u %s %u %u", stream, N(vb), stride, offset);
}
void __fastcall FakeSetIndices(Fake *, void *, void *p) { Note("state.SetIndices %s", N(p)); }
void __fastcall FakeSetProjection(Fake *, void *, const uint32_t *m)
{
    std::string line = "state.SetProjection";
    char w[12];
    for (int i = 0; i < 16; ++i) std::snprintf(w, sizeof(w), " %08x", m[i]), line += w;
    Note("%s", line.c_str());
}
void __fastcall FakeSetWorld(Fake *, void *, const uint32_t *m)
{
    std::string line = "state.SetWorld";
    char w[12];
    for (int i = 0; i < 13; ++i) std::snprintf(w, sizeof(w), " %08x", m[i]), line += w;
    Note("%s", line.c_str());
}
bool __fastcall FakeValidate(Fake *, void *, uint32_t flag)
{
    const bool ok = Draw(6) != 0;
    Note("state.Validate %u -> %d", flag & 0xff, int(ok));
    return ok;
}

// The texture.
uint32_t __fastcall FakeTextureWidth(Fake *, void *, uint32_t level)
{
    const uint32_t v = 1 + Draw(256);
    Note("texture.GetWidth %u -> %u", level, v);
    return v;
}
uint32_t __fastcall FakeTextureHeight(Fake *, void *, uint32_t level)
{
    const uint32_t v = 1 + Draw(256);
    Note("texture.GetHeight %u -> %u", level, v);
    return v;
}

void InitWorld()
{
    for (auto &table : {std::make_pair(gArrayVT, 24), std::make_pair(gTargetVT, 30), std::make_pair(gResourceVT, 8),
                        std::make_pair(gFormatVT, 16), std::make_pair(gDeviceVT, 40), std::make_pair(gEnumVT, 22),
                        std::make_pair(gStateVT, 29), std::make_pair(gDirectorVT, 4), std::make_pair(gFormatsVT, 6),
                        std::make_pair(gDeclsVT, 4), std::make_pair(gShadersVT, 4), std::make_pair(gPixelVT, 7),
                        std::make_pair(gTextureVT, 19), std::make_pair(gPlainVT, 4)})
        for (int i = 0; i < table.second; ++i) table.first[i] = FN(FakeTrap);
    for (void **table : {gArrayVT, gTargetVT, gResourceVT, gFormatVT, gDeviceVT, gPlainVT}) {
        table[1] = FN(FakeAddRef);
        table[2] = FN(FakeRelease);
    }
    for (void **table : {gArrayVT, gTargetVT, gResourceVT}) table[6] = FN(FakeIsCreated);
    gArrayVT[15] = FN(FakeArrayLock);
    gArrayVT[16] = FN(FakeArrayUnlock);
    gArrayVT[20] = FN(FakeArrayReserve);
    gArrayVT[22] = FN(FakeArrayOffset);
    gArrayVT[23] = FN(FakeArrayCreate);
    gTargetVT[20] = FN(FakeTargetWidth);
    gTargetVT[21] = FN(FakeTargetHeight);
    gTargetVT[22] = FN(FakeTargetPixelFormat);
    gTargetVT[26] = FN(FakeTargetLock);
    gTargetVT[27] = FN(FakeTargetUnlock);
    gTargetVT[29] = FN(FakeTargetCreate);
    gFormatVT[11] = FN(FakeStreamSize);
    gFormatVT[15] = FN(FakeOffsetAny);
    gDeviceVT[16] = FN(FakeGetEnum);
    gDeviceVT[20] = FN(FakeGetState);
    gDeviceVT[29] = FN(FakeBeginScene);
    gDeviceVT[30] = FN(FakeEndScene);
    gDeviceVT[32] = FN(FakeDraw);
    gDeviceVT[35] = FN(FakeIsReady);
    gDeviceVT[39] = FN(FakeBackBuffer);
    gEnumVT[21] = FN(FakeGetLimit);
    gStateVT[9] = FN(FakeReset);
    gStateVT[10] = FN(FakeCreateBlock);
    gStateVT[11] = FN(FakeApplyBlock);
    gStateVT[12] = FN(FakeApplyCommand);
    gStateVT[13] = FN(FakeSetTexture);
    gStateVT[14] = FN(FakeSetVS);
    gStateVT[15] = FN(FakeSetPS);
    gStateVT[16] = FN(FakeSetDecl);
    gStateVT[17] = FN(FakeSetStream);
    gStateVT[18] = FN(FakeSetIndices);
    gStateVT[22] = FN(FakeLockConstants);
    gStateVT[25] = FN(FakeSetProjection);
    gStateVT[26] = FN(FakeSetWorld);
    gStateVT[28] = FN(FakeValidate);
    gDirectorVT[3] = FN(FakeGetClassObject);
    gFormatsVT[3] = FN(FakeBeginFormat);
    gFormatsVT[4] = FN(FakeAddElement);
    gFormatsVT[5] = FN(FakeEndFormat);
    gDeclsVT[3] = FN(FakeGetDeclaration);
    gShadersVT[3] = FN(FakeAssemble);
    gPixelVT[6] = FN(FakeGetARGB);
    gTextureVT[17] = FN(FakeTextureWidth);
    gTextureVT[18] = FN(FakeTextureHeight);
    gPoolUsed = 0;
    std::memset(gPool, 0, sizeof(gPool));
    std::memset(gConstants, 0, sizeof(gConstants));
    SetName(&gDevice, gDeviceVT, "device");
    SetName(&gEnum, gEnumVT, "enum");
    SetName(&gState, gStateVT, "state");
    SetName(&gDirector, gDirectorVT, "director");
    SetName(&gFormats, gFormatsVT, "formats");
    SetName(&gDecls, gDeclsVT, "decls");
    SetName(&gShaders, gShadersVT, "shaders");
    SetName(&gPixels, gPixelVT, "pixelfmts");
    SetName(&gPixelFormat, gPlainVT, "argb");
    SetName(&gTexture, gTextureVT, "texture");
    SetName(&gBackBuffer, gPlainVT, "backbuffer");
}

enum Route { kOriginal, kOurs };

uint8_t gDst[0x8000];

struct Sequence {
    Route route;
    std::mt19937 random;
    difftest::Context *ctx;
    void *object = nullptr;

    uint32_t Next(uint32_t n) { return static_cast<uint32_t>(random() % n); }
    cImageReadback *Ours() const { return static_cast<cImageReadback *>(object); }

    void Dump()
    {
        const uint32_t first = Word(object, 0x50), last = Word(object, 0x54), end = Word(object, 0x58);
        Note("fields pos %u tex %u %u %u %u stride %u size %u %u mode %08x count %u scratch %u/%u", Word(object, 4),
             Word(object, 8), Word(object, 0xc), Word(object, 0x10), Word(object, 0x14), Word(object, 0x18),
             Word(object, 0x40), Word(object, 0x44), Word(object, 0x48), Word(object, 0x4c), last - first, end - first);
        std::string line = "objects";
        for (uint32_t off = 0x1c; off <= 0x3c; off += 4) line += " " + NameWord(Word(object, off));
        Note("%s", line.c_str());
    }

    void Tables()
    {
        // The luma table less this object's address (the rest compared as is); the tables test compares every byte.
        uint32_t hash = 2166136261u;
        for (uint32_t i = 0; i < 256; ++i) {
            const uint32_t w = Word(object, 0x5c + i * 4) - uint32_t(uintptr_t(object));
            hash = Hash(&w, 4, hash);
        }
        hash = Hash(static_cast<uint8_t *>(object) + 0x45c, kSize - 0x45c, hash);
        Note("tables %08x", hash);
    }

    bool Begin()
    {
        const uint32_t width = 1 + Next(48), height = 1 + Next(48);
        bool result;
        if (route == kOriginal) result = ctx->Original<bool(__thiscall *)(void *, uint32_t, uint32_t)>(0x402360)(object, width, height);
        else result = Ours()->Begin(width, height);
        Note("Begin %u %u -> %d", width, height, int(result));
        return result;
    }

    int32_t Side(uint32_t limit, bool allowZero)
    {
        switch (Next(5)) {
        case 0: return int32_t(limit);
        case 1: return int32_t(limit + 1);
        case 2: return int32_t(limit > 1 ? limit - 1 : limit);
        case 3: return allowZero ? 0 : 1;
        default: return int32_t(1 + Next(60));
        }
    }

    void ReadFrame()
    {
        const uint32_t mode = Word(object, 0x48);
        const bool zeroOk = mode == 2; // mode 1 with an empty rectangle overruns the scratch (as the original)
        const uint32_t limitW = Word(object, 0x40) <= 63 ? Word(object, 0x40) : 1;
        const uint32_t limitH = Word(object, 0x44) <= 63 ? Word(object, 0x44) : 1;
        int32_t rect[4];
        rect[0] = int32_t(Next(20)) - 4;
        rect[1] = int32_t(Next(20)) - 4;
        rect[2] = rect[0] + Side(limitW, zeroOk);
        rect[3] = rect[1] + Side(limitH, zeroOk);
        const int32_t width = rect[2] - rect[0];
        const int32_t pitch = Next(6) == 0 ? -int32_t(width * 3 + Next(9)) : int32_t(width * 3 + Next(9));
        uint8_t *const dst = pitch < 0 ? gDst + sizeof(gDst) - 0x400 : gDst;
        const uint8_t fill = uint8_t(Next(256));
        std::memset(gDst, fill, sizeof(gDst));
        // Mode 1 converts bytes of the scratch ReadYuv does not write (the chroma sample past width / 2 for odd widths,
        // the row past height / 2 for odd heights): the heap's leftovers, at places that move with the 16-aligned start.
        // The whole scratch (to its capacity) one drawn byte on both sides, so the output is determined (a narrowing).
        const uint32_t scratch = Word(object, 0x50), capacity = Word(object, 0x58) - scratch;
        if (scratch && capacity < 0x100000)
            std::memset(reinterpret_cast<void *>(uintptr_t(scratch)), int(Next(256)), capacity);
        for (uint8_t &p : gPixelBits) p = uint8_t(random());
        std::memset(gVertexBytes, 0xc5, sizeof(gVertexBytes));
        std::memset(gIndexBytes, 0xc6, sizeof(gIndexBytes));
        Note("ReadFrame rect %d %d %d %d pitch %d", rect[0], rect[1], rect[2], rect[3], pitch);
        bool result;
        using Fn = bool(__thiscall *)(void *, uint8_t *, int32_t, void *, const int32_t *);
        if (route == kOriginal) result = ctx->Original<Fn>(0x402ce0)(object, dst, pitch, &gTexture, rect);
        else result = Ours()->ReadFrame(dst, pitch, reinterpret_cast<nGZGraphic4::cITextureBase *>(&gTexture), rect);
        Note("  -> %d output %08x", int(result), Hash(gDst, sizeof(gDst)));
    }

    // ReadYuv on its own (ReadFrame's mode 1 reaches it with the scratch's planes only): planes anywhere in gDst with
    // drawn pitches (Y now and then upwards), and the size Begin kept planted for the call around the rectangle's
    // rounded size (equal, one either side: each unsigned >= of the checks), then put back.
    void ReadYuv()
    {
        const int32_t width = Next(8) == 0 ? 0 : int32_t(1 + Next(60));
        const int32_t height = Next(8) == 0 ? 0 : int32_t(1 + Next(60));
        const uint32_t width8 = uint32_t(width + 7) & ~7u, height4 = uint32_t(height + 3) & ~3u;
        const uint32_t keptW = Word(object, 0x40), keptH = Word(object, 0x44);
        auto plant = [this](uint32_t need, uint32_t kept) {
            switch (Next(5)) {
            case 0:
            case 1: return need;
            case 2: return need - 1;
            case 3: return need + 1;
            default: return kept;
            }
        };
        const uint32_t sizeW = plant(width8, keptW), sizeH = plant(height4, keptH);
        std::memcpy(static_cast<uint8_t *>(object) + 0x40, &sizeW, 4);
        std::memcpy(static_cast<uint8_t *>(object) + 0x44, &sizeH, 4);
        int32_t rect[4];
        rect[0] = int32_t(Next(20)) - 4;
        rect[1] = int32_t(Next(20)) - 4;
        rect[2] = rect[0] + width;
        rect[3] = rect[1] + height;
        const bool upwards = Next(6) == 0;
        const int32_t yPitch = upwards ? -int32_t(uint32_t(width) + Next(9)) : int32_t(uint32_t(width) + Next(9));
        const int32_t crPitch = int32_t(uint32_t(width / 2) + Next(5)), cbPitch = int32_t(uint32_t(width / 2) + Next(5));
        uint8_t *const y = upwards ? gDst + 0x1800 : gDst + Next(16);
        uint8_t *const cr = gDst + 0x2000 + Next(16);
        uint8_t *const cb = gDst + 0x3000 + Next(16);
        std::memset(gDst, int(Next(256)), sizeof(gDst));
        for (uint8_t &p : gPixelBits) p = uint8_t(random());
        std::memset(gVertexBytes, 0xc5, sizeof(gVertexBytes));
        std::memset(gIndexBytes, 0xc6, sizeof(gIndexBytes));
        Note("ReadYuv rect %d %d %d %d size %u %u y %d %d cr %d %d cb %d %d", rect[0], rect[1], rect[2], rect[3], sizeW,
             sizeH, int(y - gDst), yPitch, int(cr - gDst), crPitch, int(cb - gDst), cbPitch);
        bool result;
        using Fn = bool(__thiscall *)(void *, uint8_t *, int32_t, uint8_t *, int32_t, uint8_t *, int32_t, void *,
                                      const int32_t *);
        if (route == kOriginal) result = ctx->Original<Fn>(0x403340)(object, y, yPitch, cr, crPitch, cb, cbPitch, &gTexture, rect);
        else
            result = Ours()->ReadYuv(y, yPitch, cr, crPitch, cb, cbPitch,
                                     reinterpret_cast<nGZGraphic4::cITextureBase *>(&gTexture), rect);
        Note("  -> %d output %08x", int(result), Hash(gDst, sizeof(gDst)));
        std::memcpy(static_cast<uint8_t *>(object) + 0x40, &keptW, 4);
        std::memcpy(static_cast<uint8_t *>(object) + 0x44, &keptH, 4);
    }

    void Run(uint32_t seed)
    {
        InitWorld();
        void *const memory = GameNew(kSize);
        const uint8_t fill = uint8_t(Next(256));
        std::memset(memory, fill, kSize);
        gObject = memory;
        if (route == kOriginal) {
            object = ctx->Original<void *(__thiscall *)(void *)>(0x401f10)(memory);
            void *const *const vt = *static_cast<void *const *const *>(object);
            if (vt != ctx->image.At<void *>(kGameVTable)) Note("game vtable wrong");
            for (int i = 0; i < 3; ++i)
                if (vt[i] != ctx->image.At<void>(kGameSlots[i])) Note("game slot %d wrong", i);
        } else {
            object = nTSSG::cImageReadbackAdapters::Construct(static_cast<cImageReadback *>(memory), nullptr);
            if (*static_cast<void *const *>(object) == ctx->image.At<void *>(kGameVTable)) Note("our object has the game's vtable");
        }
        Note("constructed %s", object == memory ? "in place" : "elsewhere");
        Dump();
        Tables();
        // The mode the constructor leaves unset: the fill, or one the test plants (each branch of CreateResources).
        const uint32_t planted = Next(6);
        if (planted < 4) std::memcpy(static_cast<uint8_t *>(object) + 0x48, &planted, 4);
        uint32_t held = 1;
        Note("AddRef -> %u", RawSlot<1>(object));
        const int ops = 8 + int(seed % 40);
        for (int op = 0; op < ops; ++op) {
            const uint32_t what = Next(22);
            if (what == 0) {
                const uint32_t ids[] = {1, 0, 2, 0x7a4ea000, 0xffffffff};
                const uint32_t id = ids[Next(5)];
                void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
                const bool answer = RawSlot<0, bool>(object, id, &out);
                Note("QueryInterface %08x -> %d out=%s", id, int(answer),
                     out == object ? "self" : (out == reinterpret_cast<void *>(uintptr_t(0x1234)) ? "untouched" : "other"));
                if (answer) ++held;
            } else if (what == 1) {
                Note("AddRef -> %u", RawSlot<1>(object));
                ++held;
            } else if (what == 2) {
                if (held > 1) {
                    Note("Release -> %u", RawSlot<2>(object));
                    --held;
                }
            } else if (what < 7) {
                Begin();
            } else if (what < 12) {
                ReadFrame();
            } else if (what == 12) {
                bool ready;
                if (route == kOriginal) ready = ctx->Original<bool(__thiscall *)(void *)>(0x404150)(object);
                else ready = Ours()->IsReady();
                Note("IsReady -> %d", int(ready));
            } else if (what == 13) {
                bool one;
                if (route == kOriginal) one = ctx->Original<bool(__thiscall *)(void *)>(0x402ca0)(object);
                else one = Ours()->IsMode1();
                Note("IsMode1 -> %d", int(one));
            } else if (what == 14) {
                Note("ReleaseAll");
                if (route == kOriginal) ctx->Original<void(__thiscall *)(void *)>(0x404080)(object);
                else Ours()->ReleaseAll();
            } else if (what == 15) {
                // An object lost (a device reset): its IsCreated answers false from now on.
                if (gPoolUsed) {
                    Fake &f = gPool[Next(uint32_t(gPoolUsed))];
                    f.created = 0;
                    Note("lost %s", f.name);
                }
            } else if (what >= 20) {
                // Everything created first now and then (so the draw runs), then ReadYuv itself.
                if (Next(3)) {
                    for (int i = 0; i < gPoolUsed; ++i) gPool[i].created = 1;
                    Note("all created");
                }
                ReadYuv();
            } else {
                // Everything created (so the ready paths run).
                for (int i = 0; i < gPoolUsed; ++i) gPool[i].created = 1;
                Note("all created");
                if (Next(2)) ReadFrame();
            }
            Dump();
        }
        while (held > 1) {
            Note("Release -> %u", RawSlot<2>(object));
            --held;
        }
        const uint32_t first = Word(object, 0x50), capacity = Word(object, 0x58) - first;
        gRecord->reserve(gRecord->size() + 256);
        shape::DeleteRecorder deletes;
        deletes.Begin();
        const uint32_t count = RawSlot<2>(object);
        deletes.End();
        Note("final Release -> %u", count);
        for (int i = 0; i < deletes.Count(); ++i) {
            const shape::DeleteRecorder::Call &call = deletes.At(i);
            const uint32_t block = uint32_t(uintptr_t(call.block));
            const bool scratch = first && (block == first || (capacity > 0xfff && block == Word(reinterpret_cast<void *>(uintptr_t(first)), uint32_t(-4))));
            Note("delete %d %s size %u", i, call.block == object ? "object" : (scratch ? "scratch" : "other"), call.size);
        }
        Note("deletes %d overflow %d", deletes.Count(), int(deletes.Overflowed()));
        deletes.Release();
        gObject = nullptr;
        std::string line = "left";
        char item[32];
        for (int i = 0; i < gPoolUsed; ++i)
            if (gPool[i].refs) std::snprintf(item, sizeof(item), " %s=%d", gPool[i].name, gPool[i].refs), line += item;
        std::snprintf(item, sizeof(item), " device=%d", gDevice.refs), line += item;
        Note("%s", line.c_str());
    }
};

std::vector<std::string> RunRoute(difftest::Context &ctx, Route route, uint32_t seed)
{
    std::vector<std::string> record;
    record.reserve(8192);
    gRecord = &record;
    gDraw.seed(seed * 7919u + 1);
    Sequence sequence;
    sequence.route = route;
    sequence.ctx = &ctx;
    sequence.random.seed(seed);
    sequence.Run(seed);
    gRecord = nullptr;
    return record;
}

void CompareSequence(difftest::Context &ctx, uint32_t seeds)
{
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::StandIn device{0x18ae40, &nGZGraphic4::GetCurrentDeviceCached, &StandDevice};
    shape::StandIn director{0x1ae18d, &GZCOM, &StandDirector};
    shape::StandIn pixels{0x18acd0, &nGZGraphic4::GetPixelFormatsManagerCached, &StandPixels};
    shape::StandIn formats{0x18dcf0, &nGZGraphic4::GetVertexFormatsManagerCached, &StandFormats};
    shape::StandIn decls{0x18dd70, &nGZGraphic4::GetVertexDeclarationsManagerCached, &StandDecls};
    shape::StandIn shaders{0x18ddf0, &nGZGraphic4::GetShaderProgramsManagerCached, &StandShaders};
    for (uint32_t seed = 1; seed <= seeds; ++seed) {
        ++ctx.cases;
        char mark[64];
        std::snprintf(mark, sizeof(mark), "seed %u original", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> expected = RunRoute(ctx, kOriginal, seed);
        std::snprintf(mark, sizeof(mark), "seed %u ours", unsigned(seed));
        ctx.Mark(mark);
        const std::vector<std::string> actual = RunRoute(ctx, kOurs, seed);
        Differ(ctx, "sequence", seed, expected, actual);
    }
}

} // namespace

DIFF_TEST(ImageReadbackRows, 0x402bb0) { CompareRows(ctx, 600); }
DIFF_TEST(ImageReadbackTables, 0x401f10) { CompareTables(ctx, 24); }
DIFF_TEST(ImageReadbackConvert, 0x4020f0) { CompareConvert(ctx, 300); }
DIFF_TEST(ImageReadbackSequence, 0x402360) { CompareSequence(ctx, 1500); }
