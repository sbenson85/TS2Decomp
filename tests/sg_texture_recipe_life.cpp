// Differential test of cTSTextureRecipeImageData (lane 261129g; src/sg/cTSTextureRecipeImageData.h,
// docs/subsystems/scenegraph/ntssg-render-target-texture-manager.md).
//
//   sg_texture_recipe_life  one recipe's life on each side: made by the director's factory 0xcc42f0 or by the
//       constructor 0xcc3e10 (flag 1) on a block filled alike, then counted once. Then random calls through its four
//       vtables (each side's own: the original's object carries the image's tables, ours ours): SetBase and AddLevel
//       (the recipe face +0x68, slots 4 and 5; the format byte with dirty upper bytes; widths and heights 0, 1, 3, 4, 64,
//       255, 256, -1; level sizes 0, 1, 3, 17, 64), Read (the virtual base +0xdc slot 3: the record, the resource part's
//       record and name, the base level's width, height and format (any word), level counts 0-3, each level's size and
//       bytes), Write (slot 5), GetTypeInfo (slot 4), slot 19 ("6ty"), QueryInterface through the +0, +4 and +0x68 faces
//       (the class id and the face's iid with one either side, cImageData's, cSGResource's, 1, others), AddRef / Release
//       through each face, the cIImageData slots the class replaces (8, 9, 17-21, 25-29, 31, 39) and GetFormat (32,
//       cImageData's), RecipeResource (+0x68 slot 3). After each call the object is noted (its data words, the base
//       level, each level and its bytes). At the end the recipe is deleted (the last Release, the +4 face's slot 12 with
//       flags 1, or flags 0 and the block freed), then the fakes' counts, the pool's and the heap.
//
// Narrowings (docs/lane/test.md): QueryInterface is given a non-null out (the original writes its own two ids' out
// unchecked, so a null out cannot be run on either side); an allocation never fails (the harness cannot make the game's
// operator new fail; the null level pushed then is an ORIGINAL-BUG both sides keep).
//
// Stood in on both sides: the game's operator new / delete / free (to ours, so the original's blocks are counted like
// ours), the RZ allocator, the image's atexit. Cells: the string pool, the framework (the resource manager).
#include "sgfx.h"

#include "code_patch.h"
#include "test_helpers.h"

#include "rz/RZMemory.h"
#include "sg/cTSTextureRecipeImageData.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using drawfx::Fake;

template <unsigned kSlot, class R, class... Args> R Virtual(void *self, Args... args)
{
    using F = R(__thiscall *)(void *, Args...);
    return (*reinterpret_cast<F *const *>(self))[kSlot](self, args...);
}
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

uint32_t Word(const void *object, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(object) + offset, 4);
    return w;
}

using Recipe = cTSTextureRecipeImageData;
constexpr uint32_t kSize = Recipe::kSize;
constexpr uint32_t kObjectTag = 0x7a000000;
constexpr uint32_t kResourceFace = 4, kRecipeFace = 0x68, kBase = 0x6c, kLevels = 0xcc, kVirtualBase = 0xdc;

struct World {
    uint8_t fill;            // the next GetVoid's first byte
    uint8_t data[64];        // AddLevel's source bytes
} gw;

// GetVoid(data, size): pattern bytes from the current fill.
uint32_t ReaderVoid(Fake &, const uint32_t *a)
{
    uint8_t *const data = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    for (uint32_t k = 0; k < a[1]; ++k) data[k] = uint8_t(gw.fill + 13 * k);
    gw.fill = uint8_t(gw.fill + 0x35);
    return 1;
}
// SetVoid(data, size): the bytes noted.
uint32_t WriterVoid(Fake &, const uint32_t *a)
{
    drawfx::Call c;
    c.note = "written bytes";
    const uint8_t *const data = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    for (uint32_t k = 0; k < a[1]; ++k) c.words.push_back(data[k]);
    drawfx::gLog.push_back(std::move(c));
    return 1;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }
void *__cdecl TestRzMalloc(uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __cdecl TestRzFree(void *p) { std::free(p); }

struct Stands {
    testhelp::AtexitRedirect atexit;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};
    explicit Stands(difftest::Context &ctx) : atexit(ctx) {}
};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    sgfx::gPool.Reset(cells);
    sgfx::gPool.Handle("lamp");
    sgfx::gReader.Reset();
    sgfx::gReader.fake.On(15, &ReaderVoid);
    sgfx::gWriter.Reset();
    sgfx::gWriter.fake.On(15, &WriterVoid);
    sgfx::gResources.Reset(cells);
    gw.fill = uint8_t(seed * 29u + 3u);
    for (uint32_t i = 0; i < sizeof(gw.data); ++i) gw.data[i] = uint8_t(seed * 7u + i * 11u);
}

// A cLevelInfo's data words (its cSGResource part and size words; the vtables, the vbptr and the padding left out),
// then its pixel block's size.
void NoteLevelInfo(std::vector<uint32_t> &words, const uint8_t *level)
{
    drawfx::Words(words, level + 4, 1, "u");          // the count
    drawfx::Words(words, level + 0xc, 4, "u");        // the key
    words.push_back(Word(level, 0x20));               // the name handle
    words.push_back(drawfx::Ptr(Word(level, 0x24)));  // the segment
    words.push_back(level[0x28]);
    words.push_back(level[0x29]);
    drawfx::Words(words, level + 0x2c, 4, "u");       // width, height, pitch, byte count
    words.push_back(level[0x3c]);
    words.push_back(Word(level, 0x44));               // the pixels' size
}

void NoteRecipeLevel(std::vector<uint32_t> &words, const RecipeLevel *level)
{
    NoteLevelInfo(words, reinterpret_cast<const uint8_t *>(level));
    words.push_back(uint32_t(level->bytes.size()));
    for (const uint8_t b : level->bytes) words.push_back(b);
}

// The object's data (the vtables and the vbptr left out): the cSGResource part, the cImageData words, the base level,
// then each level.
void NoteObject(void *o)
{
    difftest::NotCounted bookkeeping;
    const uint8_t *const b = Bytes(o);
    drawfx::Call c;
    c.note = "object";
    drawfx::Words(c.words, b + 8, 1, "u");          // the count
    drawfx::Words(c.words, b + 0x10, 4, "u");       // the key
    c.words.push_back(Word(b, 0x24));               // the name handle
    c.words.push_back(drawfx::Ptr(Word(b, 0x28)));  // the segment
    c.words.push_back(b[0x2c]);
    c.words.push_back(b[0x2d]);
    drawfx::Words(c.words, b + 0x30, 2, "u");       // mFormat, mScale
    drawfx::Words(c.words, b + 0x38, 3, "a");       // the entries (none)
    drawfx::Words(c.words, b + 0x44, 1, "u");       // mCurrent
    const auto *const r = static_cast<const Recipe *>(o);
    NoteRecipeLevel(c.words, &r->mBase);
    c.words.push_back(uint32_t(r->mLevels.size()));
    drawfx::gLog.push_back(std::move(c));
    for (const RecipeLevel *level : r->mLevels) {
        drawfx::Call e;
        e.note = "level";
        e.words.push_back(level ? 1u : 0u);
        if (level) NoteRecipeLevel(e.words, level);
        drawfx::gLog.push_back(std::move(e));
    }
}

void NoteEnd()
{
    difftest::NotCounted bookkeeping;
    sgfx::gResources.NoteRefs();
    sgfx::gPool.NoteCounts();
    sgfx::gReader.NoteNames();
}

int32_t Size(std::mt19937 &rng)
{
    static const int32_t kSizes[] = {0, 1, 3, 4, 64, 255, 256, -1};
    return kSizes[rng() % 8];
}
uint32_t Format(std::mt19937 &rng)
{
    static const uint32_t kFormats[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0x2a, 0xff};
    return kFormats[rng() % 15];
}
uint32_t LevelBytes(std::mt19937 &rng)
{
    static const uint32_t kBytes[] = {0, 1, 3, 17, 64};
    return kBytes[rng() % 5];
}

const char *Name(std::mt19937 &rng)
{
    static const char *const kNames[] = {"lamp", "##0x1c050000!floor_txmt", "", "beta_cres", "##0x00000001!0x12345678"};
    return kNames[rng() % 5];
}

struct Run {
    void *o;
    void *Face(uint32_t at) const { return Bytes(o) + at; }

    void Read(std::mt19937 &rng)
    {
        sgfx::Reader &r = sgfx::gReader;
        // The queues reused for each read (their counters back to the start; the type names handed out again).
        r.versionCount = r.versionAt = r.wordCount = r.wordAt = r.textCount = r.textAt = 0;
        r.Version(rng() % 3);
        r.Version(rng() % 4);
        r.Text(Name(rng));
        const uint32_t format = rng() % 3 == 0 ? (rng() & 0xffffff00u) | Format(rng) : Format(rng);
        r.Word(uint32_t(Size(rng))).Word(uint32_t(Size(rng))).Word(format);
        const uint32_t count = rng() % 4;
        r.Word(count);
        for (uint32_t i = 0; i < count; ++i) r.Word(uint32_t(Size(rng))).Word(uint32_t(Size(rng))).Word(LevelBytes(rng));
        drawfx::Note("read", {format, count});
        Virtual<3, void>(Face(kVirtualBase), static_cast<void *>(&r.fake)); // receiver: the virtual base, Read
    }

    void Query(std::mt19937 &rng, uint32_t face)
    {
        static const uint32_t kIids[] = {Recipe::kClassId,
                                         cITSTextureRecipeImageData::kIid,
                                         Recipe::kClassId + 1,
                                         Recipe::kClassId - 1,
                                         cITSTextureRecipeImageData::kIid + 1,
                                         cITSTextureRecipeImageData::kIid - 1,
                                         nGZSceneGraph::cImageData::kClassId,
                                         0xfc49f6eeu, // cIImageData
                                         0x9b4bbca3u, // cISGResource
                                         0x5b0aaa74u, // the referent
                                         1u,
                                         0u,
                                         0xed0e458bu};
        const uint32_t iid = kIids[rng() % 13];
        void *out = reinterpret_cast<void *>(uintptr_t(0x13579bdf));
        const uint32_t r = Virtual<0, uint32_t>(Face(face), iid, &out) & 0xff;
        const bool untouched = out == reinterpret_cast<void *>(uintptr_t(0x13579bdf));
        drawfx::Note("query", {face, iid, r, untouched ? 1u : out ? uint32_t(Bytes(out) - Bytes(o)) + 2u : 0u});
        if (r && !untouched && out) drawfx::Note("query release", Virtual<2, uint32_t>(out));
    }

    void Step(std::mt19937 &rng)
    {
        const unsigned what = rng() % 26;
        if (what < 3) {
            const int32_t w = Size(rng), h = Size(rng);
            const uint32_t format = (rng() & 0xffffff00u) | Format(rng); // a byte argument, the upper bytes dirty
            drawfx::Note("set base", {uint32_t(w), uint32_t(h), format});
            Virtual<4, void>(Face(kRecipeFace), w, h, format); // receiver: the recipe face, SetBase
        } else if (what < 7) {
            const int32_t w = Size(rng), h = Size(rng);
            const uint32_t format = (rng() & 0xffffff00u) | Format(rng);
            const uint32_t size = LevelBytes(rng);
            const void *const data = size == 0 && rng() % 2 ? nullptr : static_cast<const void *>(gw.data);
            drawfx::Note("add level", {uint32_t(w), uint32_t(h), format, size, data ? 1u : 0u});
            Virtual<5, void>(Face(kRecipeFace), w, h, format, data, size); // receiver: the recipe face, AddLevel
        } else if (what < 9) {
            Read(rng);
        } else if (what < 11) {
            Virtual<5, void>(Face(kVirtualBase), static_cast<void *>(&sgfx::gWriter.fake)); // receiver: Write
        } else if (what < 12) {
            cPersistTypeInfo info = {};
            cPersistTypeInfo *const got = Virtual<4, cPersistTypeInfo *>(Face(kVirtualBase), &info); // GetTypeInfo
            sgfx::NoteTypeInfo("type info", &info);
            drawfx::Note("type info out", got == &info ? 1u : 0u);
            if (info.mName) info.mName->Release();
        } else if (what < 13) {
            sgfx::NoteText("record 19", static_cast<const char *>(Virtual<19, const void *>(Face(kVirtualBase))));
        } else if (what < 16) {
            // The virtual base's QueryInterface is its thunk 0xcc4409.
            static const uint32_t kFaces[] = {0, kResourceFace, kRecipeFace, kVirtualBase};
            Query(rng, kFaces[rng() % 4]);
        } else if (what < 17) {
            const uint32_t level = rng() % 3;
            const uint8_t *const a = Virtual<8, const uint8_t *>(o, level);
            const uint8_t *const b = Virtual<9, const uint8_t *>(o, level);
            drawfx::Note("level data", {level, drawfx::Ptr(a), drawfx::Ptr(b)});
        } else if (what < 18) {
            const float colour[4] = {0.25f, 0.5f, 0.75f, 1.0f};
            const int32_t x = int32_t(rng() % 4), y = int32_t(rng() % 4), level = int32_t(rng() % 2);
            Virtual<17, void>(o, colour, level);
            Virtual<18, void>(o, colour, level);
            Virtual<19, void>(o, x, y, colour, level);
            Virtual<20, void>(o, x, y, colour, level);
            Virtual<21, void>(o, x, y, 0.5f, level);
            drawfx::Note("fills", 0);
        } else if (what < 20) {
            const uint32_t level = rng() % 3;
            drawfx::Note("counts", {Virtual<25, uint32_t>(o), Virtual<26, uint32_t>(o, level),
                                    Virtual<27, uint32_t>(o, level), Virtual<28, uint32_t>(o, level),
                                    Virtual<29, uint32_t>(o), Virtual<31, uint32_t>(o), Virtual<32, uint32_t>(o)});
        } else if (what < 21) {
            float out[4] = {-7.0f, -7.0f, -7.0f, -7.0f};
            float *const got = Virtual<39, float *>(o, &out[0], int32_t(rng() % 4), int32_t(rng() % 4), 0);
            drawfx::Call c;
            c.note = "pixel";
            c.words.push_back(got == &out[0] ? 1u : 0u);
            drawfx::Words(c.words, out, 4, "u");
            drawfx::gLog.push_back(std::move(c));
        } else if (what < 22) {
            void *const resource = Virtual<3, void *>(Face(kRecipeFace)); // receiver: the recipe face, RecipeResource
            drawfx::Note("recipe resource", resource ? uint32_t(Bytes(resource) - Bytes(o)) + 1u : 0u);
        } else {
            static const uint32_t kFaces[] = {0, kResourceFace, kRecipeFace, kVirtualBase};
            const uint32_t face = kFaces[rng() % 4];
            // receiver: the face's slots 1 AddRef and 2 Release (its adjustor thunks off +0; the virtual base's are
            // 0xcc42a2 and 0xcc46de)
            const uint32_t added = Virtual<1, uint32_t>(Face(face));
            const uint32_t released = Virtual<2, uint32_t>(Face(face));
            drawfx::Note("addref, release", {face, added, released});
        }
    }
};

void RunLife(difftest::Context &ctx, uint32_t seed, bool original, std::mt19937 &rng)
{
    difftest::AllocationCounter counter;
    void *o;
    const bool viaFactory = seed % 3 == 0;
    if (viaFactory) {
        o = original ? ctx.Original<void *(__cdecl *)()>(0xcc42f0)() : static_cast<void *>(Recipe::Create());
    } else {
        o = ::operator new(kSize);
        for (uint32_t i = 0; i < kSize; ++i) Bytes(o)[i] = uint8_t(rng());
        void *const r = original ? ctx.Original<void *(__thiscall *)(void *, int)>(0xcc3e10)(o, 1)
                                 : static_cast<void *>(Recipe::Construct(o, nullptr));
        drawfx::Note("constructed", uint32_t(Bytes(r) - Bytes(o)));
    }
    drawfx::Note("made", drawfx::Ptr(o));
    // Pointers into the object (cSGResource's Read hands the resource manager its segment word's address) log as tag |
    // offset on the legacy, undeclared argument kinds too.
    drawfx::AddRange(o, kSize, kObjectTag);
    {
        // The layout: the faces and members at the original's offsets.
        difftest::NotCounted bookkeeping;
        auto *const r = static_cast<Recipe *>(o);
        const auto at = [&](const void *p) { return uint32_t(static_cast<const uint8_t *>(p) - Bytes(o)); };
        if (original) {
            drawfx::Note("layout", {kResourceFace, kRecipeFace, kBase, kLevels, kVirtualBase});
        } else {
            drawfx::Note("layout", {at(static_cast<nGZSceneGraph::cSGResource *>(r)) + 0u,
                                    at(static_cast<cITSTextureRecipeImageData *>(r)), at(&r->mBase), at(&r->mLevels),
                                    at(static_cast<nGZSceneGraph::cISGResource *>(r))});
        }
    }
    NoteObject(o);
    drawfx::Note("addref", Virtual<1, uint32_t>(o));
    Run run{o};
    const unsigned steps = 4 + rng() % 30;
    for (unsigned i = 0; i < steps; ++i) {
        sgfx::MarkStep(ctx, "step");
        run.Step(rng);
        NoteObject(o);
    }
    sgfx::MarkStep(ctx, "delete");
    const unsigned end = rng() % 3;
    if (end == 0 && Word(o, 8) == 1) {
        drawfx::Note("released", Virtual<2, uint32_t>(o));
    } else if (end == 1 || viaFactory) {
        void *const result = Virtual<12, void *>(Bytes(o) + kResourceFace, 1u); // receiver: the deleting destructor
        drawfx::Note("deleted", uint32_t(Bytes(result) - Bytes(o)));
    } else {
        void *const result = Virtual<12, void *>(Bytes(o) + kResourceFace, 0u); // the destructor alone
        drawfx::Note("destroyed", uint32_t(Bytes(result) - Bytes(o)));
        ::operator delete(o);
    }
    NoteEnd();
    counter.Stop();
    drawfx::Note("heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

} // namespace

// Verifies: the factory 0xcc42f0, the constructor 0xcc3e10, the destructor 0xcc4020 with the deleting destructor 0xcc4120
// (through the +4 thunk 0xcc4115), the level destructor 0xcc3ef0; QueryInterface 0xcc4420, AddRef 0xcc42b0, Release
// 0xcc46f0 and their adjustor thunks (0xcc446e, 0xcc42b5, 0xcc46f5, 0xcc4476, 0xcc42bd, 0xcc46fd, 0xcc447e's base);
// LevelData 0xcc4400, the no-ops 0x1b9a50 and 0x16a930, shared_vf_15e510, LevelWidth 0xcc4930, LevelHeight 0xcc4370,
// LevelPitch 0xcc43c0, TotalBytes 0xcc42e0, GetPixel 0xcc43d0; RecipeResource 0xcc42d3, SetBase 0xcc47a0, AddLevel
// 0xcc4150; Read 0xcc4490, GetTypeInfo 0xcc4850, Write 0xcc4950 (through 0xcc447e, 0xcc4843, 0xcc4939), slot 19
// 0xcc43b0 (through 0xcc43a3).
DIFF_TEST(sg_texture_recipe_life, 0xcc4150)
{
    Stands stands(ctx);
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "texture recipe", 600,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
}

DIFF_TEST(cTSTextureRecipeImageData_GetClassId, 0xcc4350)
{
    const uint32_t orig = ctx.Original<uint32_t(__cdecl *)()>(0xcc4350)();
    const uint32_t ours = cTSTextureRecipeImageData::GetClassId();
    ++ctx.cases;
    if (orig != ours) ctx.Fail("GetClassId mismatch: original 0x%x, ours 0x%x", orig, ours);
}
