// Differential tests of nTSSG::cTSRenderTargetTextureManager and its `rttManager` cheat (lane 261129g;
// src/sg/cTSRenderTargetTextureManager.h, docs/subsystems/scenegraph/ntssg-render-target-texture-manager.md).
//
//   sg_rtt_manager_life  one manager's life on each side: made by the director's factory 0xcbf380 (the padding after
//       mStarted, which neither side writes, then set alike) or by the constructor 0xcbec40 on a block filled alike;
//       the minimum page size set to 0x200 (the constructor's), 64, 1 or 0; sometimes message ids in its set (nothing
//       in the class adds one). Then random calls through its two vtables: Init / Shutdown (3, 4: the cheat made and
//       registered, unregistered by name, the pages dropped), Allocate (5: sizes 1, the minimum and one either side of
//       it, twice it; formats -2..6 and 100; through CreatePage 0xcbeec0 for every format case, a target that is or is
//       not created, an id of -1, no device texture, device sizes smaller than asked so the region does not fit), Free
//       (6: held regions; pages -1, the count, past it, unused), GetTextureId (7), GetUvRect (8), GetRegionRect (9)
//       (held regions; the same bad pages), QueryInterface through each face (iids 1, the interface, the message
//       target's, others; a null out; a face got released again), DoMessage (+4 slot 3: null, a message with and
//       without the face), AddRef / Release through each face. After each call the object is noted word by word, then
//       each page (its tree's counts, every node, the free list; format, size, uses, texture id). At the end the
//       manager is shut down or its cheat dropped by the registry, then deleted (the last Release, slot 10 with flags 1,
//       or flags 0 and the block freed), then the fakes' counts and the heap.
//
//       The cheat: the registry's add 0xb39640 and remove-by-name 0xb397b0 are stood in on both
//       sides. The add holds the command (slot 1) and exercises it through its vtable: SetContext (3), GetName (5),
//       GetHelp (6, indexes 0-3), Execute (4) with "rttManager -listPages" then "rttManager" (the option bit noted after
//       each); the remove notes the name and releases the held command (slot 2: its deleting destructor 0xcbee50, slot 9,
//       when the count reaches 0).
//
// Narrowings (docs/lane/test.md): the director always answers a render target (neither side checks it; the game's
// always does); Free, GetUvRect and GetRegionRect are given regions handed out and not yet freed (neither side checks
// the region against the tree: any other reads or frees past what the tree defines); the cheat is given only
// commands its parser accepts (a bad option throws, which the harness cannot run).
//
// Stood in on both sides: the director getter 0x1ae18d (noted), the game's operator new / delete / free (to ours, so
// the original's blocks are counted like ours), the RZ allocator (cArguments' buffers), the image's atexit (the option
// parser registers one), the cheat registry (above). Cells: the texture manager cache 0x10f8f94.
#include "prose_help.h"
#include "sgfx.h"
#include "sg/cTSSGSystemHelpers.h"

#include "code_patch.h"
#include "test_helpers.h"

#include "gz/cArguments.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "sg/cTSRenderTargetTextureManager.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <set>
#include <vector>

namespace {

using namespace nTSSG;
using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

struct At {
    unsigned slot;
    Slot s;
};
// A cIGZUnknown table (slots 0-2 the standard three) with the given slots.
template <size_t N, size_t K> constexpr std::array<Slot, N> Table(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
template <size_t N> constexpr std::array<Slot, N> Table()
{
    const At none[] = {{0, {2, Ret::Int, true, "QueryInterface", "ua"}}};
    return Table<N>(none);
}

// cIGZCOM: 3 GetClassObject.
constexpr At kDirectorAt[] = {{3, {3, Ret::Int, true, "GetClassObject", "uua"}}};
constexpr auto kDirectorSlots = Table<4>(kDirectorAt);
constexpr drawfx::Iface kDirector{"COM", 4, kDirectorSlots.data(), false, drawfx::kTestTable};

// cIRenderTargetTexture: 6 IsCreated, 8 GetDeviceTexture, 9 Create, 11 CreateRelative.
constexpr At kTargetAt[] = {{6, {0, Ret::Int, true, "IsCreated", ""}},
                            {8, {1, Ret::Int, true, "GetDeviceTexture", "u"}},
                            {9, {8, Ret::Int, true, "Create", "uuuuuuF4u"}},
                            {11, {8, Ret::Int, true, "CreateRelative", "ffuuuuF4u"}}};
constexpr auto kTargetSlots = Table<12>(kTargetAt);
constexpr drawfx::Iface kTarget{"RenderTargetTexture", 12, kTargetSlots.data(), false, drawfx::kTestTable};

// nGZGraphic4::cITextureBase: 17 GetWidth, 18 GetHeight.
constexpr At kDeviceAt[] = {{17, {1, Ret::Int, true, "GetWidth", "u"}}, {18, {1, Ret::Int, true, "GetHeight", "u"}}};
constexpr auto kDeviceSlots = Table<19>(kDeviceAt);
constexpr drawfx::Iface kDevice{"TextureBase", 19, kDeviceSlots.data(), false, drawfx::kTestTable};

// cITextureManager: 18 AddRefId, 19 ReleaseId, 20 Add.
constexpr At kTexturesAt[] = {{18, {1, Ret::Int, true, "AddRefId", "u"}},
                              {19, {1, Ret::Int, true, "ReleaseId", "u"}},
                              {20, {3, Ret::Int, true, "Add", "asu"}}};
constexpr auto kTexturesSlots = Table<21>(kTexturesAt);
constexpr drawfx::Iface kTextures{"TextureManager", 21, kTexturesSlots.data(), false, drawfx::kTestTable};

// The cheat's parser (nothing of it is reached by -listPages) and a message (only QueryInterface is reached).
constexpr auto kParserSlots = Table<40>();
constexpr drawfx::Iface kParser{"CheatParser", 40, kParserSlots.data(), false, drawfx::kTestTable};
constexpr auto kUnknownSlots = Table<3>();
constexpr drawfx::Iface kUnknown{"Unknown", 3, kUnknownSlots.data(), false, drawfx::kTestTable};

template <unsigned kSlot, class R, class... Args> R Virtual(void *self, Args... args)
{
    using F = R(__thiscall *)(void *, Args...);
    return (*reinterpret_cast<F *const *>(self))[kSlot](self, args...);
}
uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }

constexpr uint32_t kTexturesCell = 0x10f8f94;
constexpr uint32_t kSize = sizeof(cTSRenderTargetTextureManager);

struct World {
    Fake director, target, device, textures, parser, message, face;
    void *manager; // the side's manager (the cheat's +0xc is compared with it)
    void *cheat;   // the command the registry holds
    uint32_t lcg;
    uint32_t Next()
    {
        lcg = lcg * 1664525u + 1013904223u;
        return lcg >> 8;
    }
} gw;

// The director's GetClassObject: the render target, counted, whatever is asked (both sides use it unchecked).
uint32_t ClassObject(Fake &, const uint32_t *a)
{
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gw.target;
    ++gw.target.refs;
    return 1;
}

// The device texture's size for a target asked to be w x h: mostly as asked; sometimes half one way, or tiny (the
// region asked then does not fit in the new page).
void DeviceSize(int32_t w, int32_t h)
{
    switch (gw.Next() % 7) {
    case 0: w /= 2; break;
    case 1: h /= 2; break;
    case 2: w = h = 8; break;
    default: break;
    }
    gw.device.value[0] = uint32_t(w);
    gw.device.value[1] = uint32_t(h);
}
uint32_t TargetCreate(Fake &self, const uint32_t *a)
{
    self.value[0] = gw.Next() % 6 != 0; // what IsCreated answers
    DeviceSize(int32_t(a[0]), int32_t(a[1]));
    return 0;
}
uint32_t TargetCreateRelative(Fake &self, const uint32_t *)
{
    static const int32_t kDisplays[][2] = {{1024, 768}, {800, 600}, {512, 512}, {300, 200}, {2048, 1536}};
    self.value[0] = gw.Next() % 6 != 0;
    const auto &d = kDisplays[gw.Next() % 5];
    DeviceSize(d[0], d[1]);
    return 0;
}
uint32_t Word0(Fake &self, const uint32_t *) { return self.value[0]; }
uint32_t Word1(Fake &self, const uint32_t *) { return self.value[1]; }
uint32_t DeviceTexture(Fake &, const uint32_t *) { return gw.Next() % 8 == 0 ? 0u : drawfx::P(&gw.device); }
uint32_t TextureAdd(Fake &self, const uint32_t *) { return gw.Next() % 8 == 0 ? 0xffffffffu : 0x100u + ++self.value[0]; }

void *__cdecl StandDirector()
{
    drawfx::Note("director", 0);
    return &gw.director;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }
void *__cdecl TestRzMalloc(uint32_t bytes) { return std::malloc(bytes ? bytes : 1); }
void __cdecl TestRzFree(void *p) { std::free(p); }

uint32_t Word(const void *object, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(object) + offset, 4);
    return w;
}

// The command's own words: the parser (+4), its count (+8), its manager (+0xc, the side's manager or not) and the
// option bits (+0x80). The parser's other bytes are heap pointers of the game's parser; +0x9c is never written.
// The bits word is left as the allocation had it by the spec's constructor on both sides (an output the original does
// not determine), so only -listPages' bit is noted, and only once a command has been parsed.
void NoteCheat(const char *label, void *cheat, bool parsed)
{
    difftest::NotCounted bookkeeping;
    drawfx::Note(label, {drawfx::Ptr(Word(cheat, 4)), Word(cheat, 8), Word(cheat, 0xc) == drawfx::P(gw.manager) ? 1u : 0u,
                         parsed ? Word(cheat, 0x80) & 1u : 0u});
}

void ExecuteCheat(void *cheat, const char *command)
{
    alignas(8) uint8_t memory[sizeof(nGZCommandParser::cArguments)];
    auto *const args = new (memory) nGZCommandParser::cArguments();
    args->Parse(command, 1, 0);
    Virtual<4, void>(cheat, static_cast<void *>(args)); // receiver: the command (cICommand, slot 4 Execute)
    args->~cArguments();
    NoteCheat("executed", cheat, true);
}

// The registry's add (0xb39640, cdecl): the command held and exercised.
void __cdecl FakeRegister(void *cheat)
{
    drawfx::Note("register", cheat ? 1u : 0u);
    if (!cheat) return;
    gw.cheat = cheat;
    drawfx::Note("cheat addref", Virtual<1, uint32_t>(cheat));
    Virtual<3, void>(cheat, static_cast<void *>(&gw.parser), static_cast<void *>(nullptr)); // SetContext
    NoteCheat("cheat", cheat, false);
    sgfx::NoteText("cheat name", Virtual<5, const char *>(cheat));
    for (uint32_t i = 0; i < 4; ++i) {
        const char *const help = Virtual<6, const char *>(cheat, i);
        drawfx::Note("cheat help", {i, help ? 1u : 0u});
        if (help) sgfx::NoteText("help", prose::Skeleton(help).c_str()); // the sentences are ours (DEVIATION(prose))
    }
    ExecuteCheat(cheat, "rttManager -listPages");
    ExecuteCheat(cheat, "rttManager");
}
// The registry drops the command it holds.
void DropCheat()
{
    if (!gw.cheat) return;
    void *const cheat = gw.cheat;
    gw.cheat = nullptr;
    drawfx::Note("cheat released", Virtual<2, uint32_t>(cheat));
}
// The registry's remove-by-name (0xb397b0, cdecl).
void __cdecl FakeUnregister(const char *name)
{
    sgfx::NoteText("unregister", name);
    DropCheat();
}

struct Stands {
    testhelp::AtexitRedirect atexit;
    shape::StandIn director{0x1ae18du, &GZCOM, &StandDirector};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
    shape::StandIn rzMalloc{0x1be3b0u, &RZMemory::Malloc, &TestRzMalloc};
    shape::StandIn rzFree{0x1be3a1u, &RZMemory::Free, &TestRzFree};
    shape::StandIn registry{0xb39640u, &nTSSG::RegisterCheatIfTestingEnabled, &FakeRegister};
    shape::StandIn unregister{0xb397b0u, &nTSSG::UnregisterCheatIfTestingEnabled, &FakeUnregister};
    explicit Stands(difftest::Context &ctx) : atexit(ctx) {}
};

void Build(uint32_t seed, drawfx::Cells &cells)
{
    gw.director.Reset<kDirector>(700);
    gw.director.On(3, &ClassObject);
    gw.target.Reset<kTarget>(701);
    gw.target.On(6, &Word0);
    gw.target.On(8, &DeviceTexture);
    gw.target.On(9, &TargetCreate);
    gw.target.On(11, &TargetCreateRelative);
    gw.device.Reset<kDevice>(702);
    gw.device.On(17, &Word0);
    gw.device.On(18, &Word1);
    gw.textures.Reset<kTextures>(703);
    gw.textures.On(20, &TextureAdd);
    gw.parser.Reset<kParser>(704);
    gw.message.Reset<kUnknown>(705);
    gw.face.Reset<kUnknown>(706);
    if (seed % 3 != 0) gw.message.AddFace(cTSRenderTargetTextureManager::kIidMessage, gw.face);
    gw.manager = nullptr;
    gw.cheat = nullptr;
    gw.lcg = seed * 2654435761u + 7u;
    cells.Set(kTexturesCell, &gw.textures);
}

void NoteFakes()
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = "fake refs";
    for (Fake *f : {&gw.director, &gw.target, &gw.device, &gw.textures, &gw.parser, &gw.message, &gw.face})
        c.words.push_back(uint32_t(f->refs));
    drawfx::gLog.push_back(std::move(c));
}

// The object word by word (the vtables left out; the set's head and the vector by their counts), then each page.
void NoteObject(void *o)
{
    difftest::NotCounted bookkeeping;
    auto *const m = static_cast<cTSRenderTargetTextureManager *>(o);
    drawfx::Call c;
    c.note = "object";
    drawfx::Words(c.words, o, 7, "--uuauu");
    c.words.push_back(uint32_t(m->mPages.size()));
    c.words.push_back(uint32_t(m->mPages.capacity()));
    drawfx::gLog.push_back(std::move(c));
    for (const RttPage &p : m->mPages) {
        drawfx::Call e;
        e.note = "page";
        e.words.push_back(uint32_t(p.atlas.mRegions));
        e.words.push_back(uint32_t(p.atlas.mFreeArea));
        e.words.push_back(uint32_t(p.atlas.mNodes.size()));
        e.words.push_back(uint32_t(p.atlas.mFreeNodes.size()));
        drawfx::Words(e.words, &p.format, 5, "u");
        // Each node's words, its used flag without the padding (the original leaves the allocation's bytes there).
        for (const auto &n : p.atlas.mNodes) {
            drawfx::Words(e.words, &n, 7, "u");
            e.words.push_back(n.used ? 1u : 0u);
        }
        for (const uint32_t f : p.atlas.mFreeNodes) e.words.push_back(f);
        drawfx::gLog.push_back(std::move(e));
    }
}

struct Run {
    void *o;
    std::vector<RttRegion> held; // regions handed out and not yet freed

    cTSRenderTargetTextureManager *M() const { return static_cast<cTSRenderTargetTextureManager *>(o); }

    // A page index: a held region's, or -1, the count, past it, or (when there is one) a page with no uses.
    int32_t PickPage(std::mt19937 &rng, size_t *heldAt)
    {
        const int32_t count = int32_t(M()->mPages.size());
        *heldAt = SIZE_MAX;
        const unsigned kind = rng() % 8;
        if (kind < 4 && !held.empty()) {
            *heldAt = rng() % held.size();
            return held[*heldAt].page;
        }
        switch (kind) {
        case 4: return -1;
        case 5: return count;
        case 6: return count + 1 + int32_t(rng() % 3);
        default:
            for (int32_t i = 0; i < count; ++i)
                if (M()->mPages[uint32_t(i)].uses == 0) return i;
            return int32_t(0x80000000u);
        }
    }

    void Allocate(std::mt19937 &rng)
    {
        const int32_t minimum = M()->mMinPageSize;
        auto size = [&]() -> int32_t {
            switch (rng() % 7) {
            case 0: return 1;
            case 1: return minimum;
            case 2: return minimum - 1 > 0 ? minimum - 1 : 1;
            case 3: return minimum + 1;
            case 4: return minimum * 2 + 1;
            default: return 1 + int32_t(rng() % 300);
            }
        };
        const int32_t w = size(), h = size();
        static const int32_t kFormats[] = {-1, 0, 1, 2, 3, 4, 5, 6, 100, -2, 0, 1, 2};
        const int32_t format = kFormats[rng() % 13];
        RttRegion r{0x5a5a5a5a, 0x5a5a5a5a};
        RttRegion *const got = Virtual<5, RttRegion *>(o, &r, w, h, format); // the hidden return pointer first
        drawfx::Note("allocate", {uint32_t(w), uint32_t(h), uint32_t(format), uint32_t(r.page), uint32_t(r.region),
                                  got == &r ? 1u : 0u});
        if (r.page >= 0 && r.region >= 0) held.push_back(r);
    }

    void Query(std::mt19937 &rng, unsigned face)
    {
        static const uint32_t kIids[] = {1u, cTSRenderTargetTextureManager::kIid,
                                         cTSRenderTargetTextureManager::kIidMessageTarget, 0u, 0xed0e458bu,
                                         cTSRenderTargetTextureManager::kIidMessage};
        const uint32_t iid = kIids[rng() % 6];
        void *out = reinterpret_cast<void *>(uintptr_t(0x13579bdf));
        const bool nullOut = rng() % 6 == 0;
        const uint32_t r = Virtual<0, uint32_t>(Bytes(o) + face, iid, nullOut ? nullptr : &out) & 0xff;
        const bool untouched = out == reinterpret_cast<void *>(uintptr_t(0x13579bdf));
        drawfx::Note("query", {face, iid, r, nullOut ? 0u : untouched ? 1u : uint32_t(Bytes(out) - Bytes(o)) + 2u});
        if (r && !nullOut && !untouched) drawfx::Note("query release", Virtual<2, uint32_t>(out));
    }

    void Step(std::mt19937 &rng)
    {
        const unsigned what = rng() % 32;
        if (what < 2) {
            drawfx::Note("init", Virtual<3, uint32_t>(o) & 0xff);
        } else if (what < 3) {
            const uint32_t r = Virtual<4, uint32_t>(o) & 0xff;
            if (r) held.clear();
            drawfx::Note("shutdown", r);
        } else if (what < 12) {
            Allocate(rng);
        } else if (what < 15) {
            size_t at;
            const int32_t page = PickPage(rng, &at);
            const int32_t region = at != SIZE_MAX ? held[at].region : int32_t(rng() % 4);
            // Only held regions are freed (narrowing: the tree is not checked).
            const bool freed = at != SIZE_MAX || M()->UsedPage(page) == nullptr;
            if (!freed) return;
            const uint32_t r = Virtual<6, uint32_t>(o, page, region) & 0xff;
            drawfx::Note("free", {uint32_t(page), uint32_t(region), r});
            if (at != SIZE_MAX) held.erase(held.begin() + ptrdiff_t(at));
        } else if (what < 17) {
            size_t at;
            const int32_t page = PickPage(rng, &at);
            drawfx::Note("texture id", {uint32_t(page), Virtual<7, uint32_t>(o, page, int32_t(rng() % 9) - 1)});
        } else if (what < 20) {
            size_t at;
            const int32_t page = PickPage(rng, &at);
            const int32_t region = at != SIZE_MAX ? held[at].region : 0;
            if (at == SIZE_MAX && M()->UsedPage(page)) return; // held regions only (the tree is not checked)
            float uv[4] = {-7.0f, -7.0f, -7.0f, -7.0f};
            const uint32_t r = Virtual<8, uint32_t>(o, page, region, &uv[0], &uv[2]) & 0xff;
            drawfx::Call c;
            c.note = "uv rect";
            c.words = {uint32_t(page), uint32_t(region), r};
            drawfx::Words(c.words, uv, 4, "u");
            drawfx::gLog.push_back(std::move(c));
        } else if (what < 23) {
            size_t at;
            const int32_t page = PickPage(rng, &at);
            const int32_t region = at != SIZE_MAX ? held[at].region : 0;
            if (at == SIZE_MAX && M()->UsedPage(page)) return;
            uint32_t rect[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
            const uint32_t r = Virtual<9, uint32_t>(o, page, region, static_cast<void *>(rect)) & 0xff;
            drawfx::Note("region rect", {uint32_t(page), uint32_t(region), r, rect[0], rect[1], rect[2], rect[3]});
        } else if (what < 26) {
            Query(rng, rng() % 2 ? 4 : 0); // the +4 face's QueryInterface is its thunk 0xcbf46d
        } else if (what < 28) {
            void *const message = rng() % 5 == 0 ? nullptr : &gw.message;
            drawfx::Note("message", Virtual<3, uint32_t>(Bytes(o) + 4, message) & 0xff);
        } else if (rng() % 2) {
            const uint32_t added = Virtual<1, uint32_t>(o);
            const uint32_t released = Virtual<2, uint32_t>(o);
            drawfx::Note("addref, release", {added, released});
        } else {
            // receiver: our cIGZMessageTarget2 face (+4), slots 1 AddRef and 2 Release (the adjustor thunks)
            const uint32_t added = Virtual<1, uint32_t>(Bytes(o) + 4);
            const uint32_t released = Virtual<2, uint32_t>(Bytes(o) + 4);
            drawfx::Note("face addref, release", {added, released});
        }
    }
};

void RunLife(difftest::Context &ctx, uint32_t seed, bool original, std::mt19937 &rng)
{
    difftest::AllocationCounter counter;
    void *o;
    const bool viaFactory = seed % 4 == 0;
    if (viaFactory) {
        o = original ? ctx.Original<void *(__cdecl *)()>(0xcbf380)()
                     : static_cast<void *>(static_cast<cITSRenderTargetTextureManager *>(
                           cTSRenderTargetTextureManager::Create()));
        // The bytes neither constructor writes (the padding after mStarted), set alike.
        for (uint32_t at : {9u, 0xau, 0xbu}) Bytes(o)[at] = uint8_t(rng());
    } else {
        o = ::operator new(kSize);
        for (uint32_t i = 0; i < kSize; ++i) Bytes(o)[i] = uint8_t(rng());
        void *const r = original ? ctx.Original<void *(__thiscall *)(void *)>(0xcbec40)(o)
                                 : static_cast<void *>(cTSRenderTargetTextureManager::Construct(o, nullptr));
        drawfx::Note("constructed", uint32_t(Bytes(r) - Bytes(o)));
    }
    drawfx::Note("made", drawfx::Ptr(o));
    gw.manager = o;
    auto *const m = static_cast<cTSRenderTargetTextureManager *>(o);
    static const int32_t kMinimums[] = {0x200, 64, 1, 0, 0x200, 100};
    const int32_t minimum = kMinimums[seed % 6];
    m->mMinPageSize = minimum;
    if (seed % 5 == 1) {
        const unsigned n = 1 + rng() % 3;
        for (unsigned i = 0; i < n; ++i) m->mMessageIds.insert(0x1000u + rng() % 8);
    }
    Run run{o, {}};
    NoteObject(o);
    Virtual<1, uint32_t>(o);
    const unsigned steps = 4 + rng() % 30;
    for (unsigned i = 0; i < steps; ++i) {
        sgfx::MarkStep(ctx, "step");
        run.Step(rng);
        NoteObject(o);
    }
    sgfx::MarkStep(ctx, "delete");
    // A started manager is shut down, or the registry drops its cheat (the cheat holds a reference to it).
    if (m->mStarted) {
        if (rng() % 2) {
            drawfx::Note("final shutdown", Virtual<4, uint32_t>(o) & 0xff);
        } else {
            DropCheat();
        }
        NoteObject(o);
    }
    const unsigned end = rng() % 3;
    if (end == 0 && m->mRefCount == 1) {
        drawfx::Note("released", Virtual<2, uint32_t>(o));
    } else if (end == 1 || viaFactory) {
        void *const result = Virtual<10, void *>(o, 1u); // receiver: the deleting destructor
        drawfx::Note("deleted", uint32_t(Bytes(result) - Bytes(o)));
    } else {
        void *const result = Virtual<10, void *>(o, 0u); // the destructor alone
        drawfx::Note("destroyed", uint32_t(Bytes(result) - Bytes(o)));
        ::operator delete(o);
    }
    gw.manager = nullptr;
    NoteFakes();
    counter.Stop();
    drawfx::Note("heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

} // namespace

// Verifies: the factory 0xcbf380, the constructor 0xcbec40, the destructor 0xcbee00 with the deleting destructor
// 0xcbee30, QueryInterface 0xcbf420, AddRef 0x15e520 and Release shared_vf_23d140 (through both tables), DoMessage
// 0xcbf300, Init 0xcbf3f0, Shutdown 0xcbf6d0, Allocate 0xcbf150 (with CreatePage 0xcbeec0), Free 0xcbf670,
// GetTextureId 0xcbf5c0, GetUvRect 0xcbf4e0, GetRegionRect 0xcbf480; the cheat's register 0xcbf610 and unregister
// 0xcbf720, its constructor 0xcbec90, deleting destructor 0xcbee50, Execute 0xcbf360, GetName 0xcbf410 and GetHelp
// shared_vf_bc6650.
DIFF_TEST(sg_rtt_manager_life, 0xcbf150)
{
    Stands stands(ctx);
    uint32_t current = 0;
    sgfx::CheckSides(
        ctx, "rtt manager", 800,
        [&](uint32_t seed, drawfx::Cells &cells) {
            current = seed;
            Build(seed, cells);
        },
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, current, original, rng);
            ++ctx.cases;
        });
}
