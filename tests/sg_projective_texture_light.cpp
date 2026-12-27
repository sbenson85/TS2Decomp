// Differential tests of nTSSG::cProjectiveTextureLight (lane 261124r, scenegraph SG-LIGHT; src/sg/cProjectiveTextureLight.h):
// the game's constructor 0x3a40d0 and its class's vtables against ours. The original side builds each light with the
// game's constructor in a block from the game's operator new 0x824632 (its vtables, its bodies); our side builds it as
// cShadowManager::MakeStaticShadow does, with our constructor at its C name (the hook target) in a block from our operator
// new. Both run the same operations through every face (the part +0, the node +0x2c, the persist face +0x34, the virtual
// base +0xe0), then release the lights through a random face (or delete them through the part's slot 12 or the node face's
// deleting slot 40), and compare the calls on the fakes, the notes, every word of each light but its vtable words, vbptr
// and referrer vector (by content instead) and the padding at +0x2a, and the blocks freed.
//
//   SG_ProjectiveTextureLight_Slots   random lights and random operations: the three own slots (transform, texture,
//                                     render target), the light's slots, reads and writes, clones (the leaked clone
//                                     caught at operator new: CloneCatch).
//   SG_ProjectiveTextureLight_Remaps  the three matrix remaps 0x3acb00, 0x3acbe0, 0x3aca30 on random matrices.
//
// The fakes (each derived from the real object the light calls): the texture manager (cell 0x10f8f94, the one
// cTextureHandle asks: 18 AddRefId and 19 ReleaseId noted), the common system (0xb38f60 stood in for: slot 5
// GetRenderTargetTextureManager) and its render-target texture manager (6 ReleaseTarget noted; 7 GetTextureId an id from
// the keys; 8 GetUvRect corners from a table and a true or false answer, as cShadowManager's targets give).
//
// Covered here (db/status/cProjectiveTextureLight.jsonl): the constructor 0x3a40d0 (hooked); in effect through it and
// Clone (the game's vtables are stored by nothing that runs; the original side reaches each through them): the destructor
// 0x3a4450, the deleting destructors 0x3a4630 (part 12) and 0x3a4537 (node face 40), SetTransform 0x3a6250, SetTexture
// 0x3a6360, SetRenderTarget 0x3a63c0, Clone 0x3a52c0, the remaps 0x3aca30, 0x3acb00, 0x3acbe0 (also
// called directly), and the virtual base's class-specific vtordisp thunks 0x3a5a4e, 0x3a46a6, 0x3a5ee2, 0x3a5c17,
// 0x3a64dc, 0x3a65d1, 0x3a5f93, 0x3a59a9.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "sg/cProjectiveTextureLight.h"
#include "rz/ServiceGetters.h"

#include <array>
#include <bit>
#include <cstring>
#include <initializer_list>
#include <random>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cProjectiveTextureLight;

constexpr uint32_t kNode = 0x2c;  // the node face
constexpr uint32_t kVbptr = 0x1c; // the cSGResource part's vbptr
constexpr uint32_t kLightTag = 0x7d000000;
constexpr unsigned kMax = 8;
constexpr unsigned kSeeds = 64;
constexpr uint32_t kGameNew = 0x824632;
constexpr uint32_t kGameCtor = 0x3a40d0;
constexpr uint32_t kTexturesCell = 0x10f8f94;
constexpr size_t kSize = cProjectiveTextureLight::kSize;
// Left out of the word dump: the vtables and the vbptr (words 0, 7, 11, 13 and the last, the virtual base's), the
// referrer vector (16-18, by content instead), word 10 (+0x28) and word 52 (+0xd0: the two flags, then padding the
// constructor leaves as the block had it): their upper halves are padding, their low halves are noted. The vtordisp word
// (+0xdc) is compared.
constexpr unsigned kFlagsWord = 0xd0 / 4;
constexpr uint64_t kSkip = (1ull << 0) | (1ull << 7) | (1ull << 10) | (1ull << 11) | (1ull << 13) | (1ull << 16) |
                           (1ull << 17) | (1ull << 18) | (1ull << kFlagsWord) | (1ull << (kSize / 4 - 1));

// ---- the fakes' tables ----
struct SlotAt {
    unsigned index;
    Slot slot;
};
template <size_t N> constexpr std::array<Slot, N> Slots(std::initializer_list<SlotAt> set)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    t[1] = {0, Ret::Int, true, "AddRef", ""};
    t[2] = {0, Ret::Int, true, "Release", ""};
    for (const SlotAt &s : set) t[s.index] = s.slot;
    return t;
}
// nGZSceneGraph::cITextureManager (what cTextureHandle calls): 18 AddRefId, 19 ReleaseId.
constexpr auto kTexturesSlots = Slots<26>({{18, {1, Ret::Int, true, "AddRefId", "u"}}, {19, {1, Ret::Int, true, "ReleaseId", "u"}}});
constexpr drawfx::Iface kTextures{"TextureManager", 26, kTexturesSlots.data(), false, drawfx::kTestTable};
// nTSSG::cITSRenderTargetTextureManager: 6 Free, 7 GetTextureId, 8 GetUvRect.
constexpr auto kTargetsSlots = Slots<9>({{6, {2, Ret::Int, true, "ReleaseTarget", "uu"}},
                                         {7, {2, Ret::Int, true, "GetTextureId", "uu"}},
                                         {8, {4, Ret::Int, true, "GetUvRect", "uuaa"}}});
constexpr drawfx::Iface kTargets{"RenderTargets", 9, kTargetsSlots.data(), false, drawfx::kTestTable};
// cITSCommonSystem: 5 GetRenderTargetTextureManager.
constexpr auto kCommonSlots = Slots<6>({{5, {0, Ret::Int, true, "RenderTargets", ""}}});
constexpr drawfx::Iface kCommon{"CommonSystem", 6, kCommonSlots.data(), false, drawfx::kTestTable};

struct World {
    cILight *lights[kMax];
    unsigned count = 0;
    Fake ext[3];      // ids 200-202
    Fake referrer[3]; // ids 600-602
    Fake context;
};
World w;
Fake textures, targets, common;

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

// 0xb38f60 stood in for: the common system.
void *__cdecl StandCommon() { return &common; }

// The render target's texture: an id from its keys (value[0] the base).
uint32_t TargetTexture(Fake &self, const uint32_t *a) { return self.value[0] + (a[0] & 0xff) * 0x10 + (a[1] & 0xf); }
// Its corners: the next of a table (value[1] the position), and an answer from value[2]'s bits.
uint32_t TargetUvRect(Fake &self, const uint32_t *a)
{
    static const float kRects[][4] = {{0.0f, 0.0f, 1.0f, 1.0f},      {0.25f, 0.5f, 0.75f, 1.0f}, {0.125f, 0.0f, 0.375f, 0.25f},
                                      {0.5f, 0.5f, 0.5f, 0.5f},      {1.0f, 1.0f, 0.0f, 0.0f},  {0.3f, 0.7f, 0.9f, 0.1f},
                                      {-0.5f, 0.2f, 1.5f, 0.6000001f}};
    const unsigned at = self.value[1]++ % 7;
    float *const min = reinterpret_cast<float *>(uintptr_t(a[2]));
    float *const max = reinterpret_cast<float *>(uintptr_t(a[3]));
    min[0] = kRects[at][0];
    min[1] = kRects[at][1];
    max[0] = kRects[at][2];
    max[1] = kRects[at][3];
    return (self.value[2] >> (at & 31)) & 1;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed);
    sgfx::gPool.Reset(cells);
    sgfx::gPool.Handle("alpha");
    sgfx::gPool.Handle("sun_lght");
    sgfx::gReader.Reset();
    sgfx::gWriter.Reset();
    sgfx::gWriter.fake.Returns(23, 0x2300u + seed);
    sgfx::gResources.Reset(cells);
    for (unsigned i = 0; i < 3; ++i) sgfx::MakeExtension(w.ext[i], 200 + i, rng() % 2);
    for (unsigned i = 0; i < 3; ++i) {
        w.referrer[i].Reset<sgfx::kBehavior>(600 + i);
        w.referrer[i].Returns(4, uint32_t(rng() % 2));
    }
    w.count = 0;
    textures.Reset<kTextures>(700);
    cells.Set(kTexturesCell, &textures);
    targets.Reset<kTargets>(701);
    targets.On(7, &TargetTexture);
    targets.On(8, &TargetUvRect);
    targets.value[0] = 0x3000u + (seed << 12);
    targets.value[1] = uint32_t(rng() % 7);
    targets.value[2] = uint32_t(rng());
    common.Reset<kCommon>(702);
    common.Returns(5, &targets);
}

// ---- the lights ----
uint8_t *Object(cILight *n) { return reinterpret_cast<uint8_t *>(n) - kNode; }
cProjectiveTextureLight *Light(cILight *n) { return reinterpret_cast<cProjectiveTextureLight *>(Object(n)); }
cIGZPersistResource *PartFace(cILight *n) { return reinterpret_cast<cIGZPersistResource *>(Object(n)); }
cIGZPersistSerializableReferent *PersistFace(cILight *n) { return n->GetReferent(); }
uint32_t CountOf(cILight *n) { return reinterpret_cast<const uint32_t *>(n)[1]; }

// A held light (counted by the test); false (the light released) when the test holds kMax already.
bool Hold(cILight *n, bool counted)
{
    if (w.count >= kMax) {
        if (counted) n->Release();
        return false;
    }
    drawfx::AddRange(Object(n), kSize, kLightTag | (w.count << 8));
    if (!counted) n->AddRef();
    w.lights[w.count++] = n;
    return true;
}

using GameNew = void *(__cdecl *)(size_t);
// The constructor: thiscall (`this` in ecx, edx unused), the most-derived flag last, the object returned.
using Ctor = void *(__fastcall *)(void *, void *, int flag);

// A new light, held (null when the test holds kMax already).
cILight *Make(difftest::Context &ctx, bool original)
{
    if (w.count >= kMax) return nullptr;
    void *const memory = original ? ctx.Original<GameNew>(kGameNew)(kSize) : ::operator new(kSize);
    const Ctor ctor = original ? ctx.Original<Ctor>(kGameCtor)
                               : reinterpret_cast<Ctor>(const_cast<uint8_t *>(&cProjectiveTextureLight_Constructor));
    void *const made = ctor(memory, nullptr, 1);
    cILight *const n = reinterpret_cast<cILight *>(static_cast<uint8_t *>(made) + kNode);
    drawfx::Note("made", {uint8_t(made == memory), CountOf(n)});
    // The constructor leaves the count at 0 (the caller's AddRef): held uncounted, then released once.
    Hold(n, false);
    return n;
}

// A light's words (the skipped ones left out), the part's flags, its vbtable's entries, its referrers.
void NoteObject(const char *label, unsigned index, const uint8_t *object)
{
    const uint32_t *words = reinterpret_cast<const uint32_t *>(object);
    // The words in rows of eight (a row per note, so a difference shows where it is).
    for (unsigned row = 0; row < kSize / 4; row += 8) {
        drawfx::Call r;
        r.note = label;
        r.words.push_back(index);
        r.words.push_back(row);
        for (unsigned k = row; k < row + 8 && k < kSize / 4; ++k)
            if (!(kSkip >> k & 1)) r.words.push_back(drawfx::Norm(words[k]));
        drawfx::gLog.push_back(std::move(r));
    }
    drawfx::Call c;
    c.note = label;
    c.words.push_back(index);
    c.words.push_back(words[10] & 0xffff);
    c.words.push_back(words[kFlagsWord] & 0xffff);
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(object + kVbptr);
    c.words.push_back(uint32_t(vbtable[0]));
    c.words.push_back(uint32_t(vbtable[1]));
    const auto *first = reinterpret_cast<Fake *const *>(uintptr_t(words[16]));
    const auto *last = reinterpret_cast<Fake *const *>(uintptr_t(words[17]));
    const auto *end = reinterpret_cast<Fake *const *>(uintptr_t(words[18]));
    c.words.push_back(first != nullptr);
    c.words.push_back(uint32_t(last - first));
    c.words.push_back(uint32_t(end - first));
    for (auto *p = first; p && p != last; ++p) c.words.push_back((*p)->id);
    drawfx::gLog.push_back(std::move(c));
}

void NoteLights(const char *label)
{
    for (unsigned i = 0; i < w.count; ++i) NoteObject(label, i, Object(w.lights[i]));
}

// The Clone hands nothing out (the clone leaks): to compare what it built, operator new (the image's 0x824632 and ours)
// is stood in for during the call, and the first block of the light's size it hands out is the clone. The blocks come
// from malloc and are never freed (the clone leaks in the game too).
struct CloneCatch {
    static inline void *block = nullptr;
    static void *__cdecl New(size_t n)
    {
        void *const p = std::malloc(n ? n : 1);
        if (!p) std::abort();
        if (!block && n == kSize) block = p;
        return p;
    }
    shape::CodePatch image, ours;
    CloneCatch()
        : image(kGameNew, reinterpret_cast<const void *>(&New)),
          ours(reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)), reinterpret_cast<const void *>(&New))
    {
        block = nullptr;
    }
};

void NoteFakes()
{
    for (const Fake &e : w.ext) drawfx::Note("extension", {e.id, uint32_t(e.refs), drawfx::Norm(e.value[0]), drawfx::Norm(e.value[1])});
    for (const Fake &r : w.referrer) drawfx::Note("referrer", {r.id, uint32_t(r.refs)});
    drawfx::Note("fakes", {uint32_t(textures.refs), uint32_t(targets.refs), uint32_t(common.refs)});
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// Lets go of the test's references, each through a random face, or (the last reference) deletes the light through the
// part's deleting destructor (slot 12) or the node face's (40); notes the sizes of the blocks freed and what the lights
// held.
void ReleaseAll(std::mt19937 &rng)
{
    unsigned via[kMax];
    bool last[kMax];
    for (unsigned i = 0; i < w.count; ++i) {
        via[i] = rng() % 7;
        last[i] = PartFace(w.lights[i])->GetRefCount() == 1;
        drawfx::Note("release", {i, via[i], uint8_t(last[i])});
    }
    difftest::FreeRecorder freed;
    for (unsigned i = 0; i < w.count; ++i) {
        cILight *n = w.lights[i];
        if (last[i] && via[i] == 5)
            RawSlot<12, void *>(Object(n), 1u);
        else if (last[i] && via[i] == 6)
            RawSlot<40, void *>(n, 1u);
        else if (via[i] % 4 == 1)
            PersistFace(n)->Release();
        else if (via[i] % 4 == 2)
            PartFace(n)->Release();
        else if (via[i] % 4 == 3)
            n->GetResource()->Release();
        else
            n->Release();
    }
    w.count = 0;
    freed.Stop();
    size_t sizes[64];
    const size_t n = freed.SortedSizes(sizes, 64);
    drawfx::Call c;
    c.note = "freed";
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    NoteFakes();
}

void NoteFloats(const char *label, const float *f, unsigned n)
{
    drawfx::Call c;
    c.note = label;
    for (unsigned i = 0; i < n; ++i) c.words.push_back(Bits(f[i]));
    drawfx::gLog.push_back(std::move(c));
}
void NoteFloats(const char *label, std::initializer_list<float> f) { NoteFloats(label, f.begin(), unsigned(f.size())); }

// A random 4x4 matrix: small fractions, whole numbers, signs, the odd large value, and the shadow camera's shapes.
void RandomMatrix(float *m, std::mt19937 &rng)
{
    static const float kValues[] = {0.0f, 1.0f, -1.0f, 0.5f, -0.25f, 2.0f, 0.1f, 1.0f / 3.0f, -7.75f, 1e-7f, 1000.5f, -0.0f};
    if (rng() % 4 == 0) { // an orthographic projection with a random scale and offset
        static const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        std::memcpy(m, kIdentity, sizeof kIdentity);
        m[0] = kValues[rng() % 12];
        m[5] = kValues[rng() % 12];
        m[3] = kValues[rng() % 12];
        m[7] = kValues[rng() % 12];
        return;
    }
    for (unsigned i = 0; i < 16; ++i)
        m[i] = rng() % 3 ? kValues[rng() % 12] : float(int32_t(rng() % 20001) - 10000) / 37.0f;
}

// A random render-target key pair: the shadow manager's (small, non-negative) and the odd other.
void RandomKey(int32_t *key, std::mt19937 &rng)
{
    static const int32_t kKeys[] = {0, 1, 2, 7, -1, 0x7fffffff, 3};
    key[0] = kKeys[rng() % 7];
    key[1] = kKeys[rng() % 7];
}

// A clone of `n` (mode, iid; a context the light does not ask): it answers nothing (ORIGINAL-BUG in
// cProjectiveTextureLight.cpp: the clone leaks).
void CloneOf(cILight *n, std::mt19937 &rng)
{
    const uint32_t iids[] = {cILight::kIid, sgfx::kIidGraph, cIReferentNode::kIid, 0x12345678};
    const uint32_t mode = rng() % 3, iid = iids[rng() % 4];
    sgfx::MakeCloneContext(w.context, nullptr);
    void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
    cINodeCloneContext *const context = rng() % 2 ? reinterpret_cast<cINodeCloneContext *>(&w.context) : nullptr;
    void *leaked = nullptr;
    {
        CloneCatch caught;
        n->Clone(mode, iid, &out, context);
        leaked = CloneCatch::block;
    }
    drawfx::Note("leaked clone", uint8_t(leaked != nullptr));
    if (leaked) NoteObject("leaked clone", 0, static_cast<const uint8_t *>(leaked));
    drawfx::Note("clone", {mode, iid, uint8_t(out != reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e)))});
}

// The level's record for the reader (as sg_nTSSG_lights.cpp's shade lights'): the level's version, the resource's, the
// name, the node's.
void FeedRecord(std::mt19937 &rng)
{
    sgfx::Reader &r = sgfx::gReader;
    r.versionCount = r.versionAt = r.wordCount = r.wordAt = r.refCount = r.refAt = r.textCount = r.textAt = 0;
    r.Version(rng() % 4 ? 1 : 2);
    r.Version(rng() % 3);
    r.Text(rng() % 2 ? "sun_lght" : "beta");
    r.Version(1);
    r.Version(4);
    const uint32_t extensions = rng() % 2;
    r.Word(extensions);
    if (extensions) r.Ref(&w.ext[1]);
    r.Text(rng() % 2 ? "alpha" : "");
}

cIGZUnknown *Segment(std::mt19937 &rng)
{
    const unsigned k = rng() % 4;
    return k < 3 ? reinterpret_cast<cIGZUnknown *>(&sgfx::gResources.segments[k]) : nullptr;
}

cIGZUnknown *AnyFace(cILight *n, unsigned via)
{
    return via == 0   ? static_cast<cIGZUnknown *>(n)
           : via == 1 ? static_cast<cIGZUnknown *>(PersistFace(n))
           : via == 2 ? static_cast<cIGZUnknown *>(PartFace(n))
                      : static_cast<cIGZUnknown *>(n->GetResource());
}

// One random operation on a random light through one of its faces, its results noted.
void Operate(difftest::Context &ctx, bool original, int k, std::mt19937 &rng)
{
    const unsigned index = rng() % w.count;
    cILight *n = w.lights[index];
    cProjectiveTextureLight *light = Light(n);
    cISGResource *face = n->GetResource();
    const unsigned op = rng() % 22;
    drawfx::Note("op", {op, index});
    char step[32];
    std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
    sgfx::MarkStep(ctx, step);
    switch (op) {
    case 0: { // QueryInterface through any face
        const uint32_t iids[] = {cILight::kIid, cIReferentNode::kIid, sgfx::kIidGraph, 0x5b0aaa74, 0xbb11a53e, 1,
                                 0x3b253dc7, 0xfb859324, cISGResource::kIid, 0x9b11bf70, cGZPersistResource::kIid,
                                 0x12345678, sgfx::kIidTree, cIStandardLight::kIid};
        const uint32_t iid = iids[rng() % 14];
        const unsigned via = rng() % 4;
        cIGZUnknown *on = AnyFace(n, via);
        void *out = nullptr;
        const uint32_t before = CountOf(n);
        const bool r = rng() % 8 ? on->QueryInterface(iid, &out) : on->QueryInterface(iid, nullptr);
        drawfx::Note("query", {via, iid, uint8_t(r), drawfx::Norm(P(out)), CountOf(n) - before});
        if (out && CountOf(n) != before) static_cast<cIGZUnknown *>(out)->Release();
        break;
    }
    case 1: { // AddRef / Release through any face, the count through the part's
        const unsigned via = rng() % 4;
        cIGZUnknown *on = AnyFace(n, via);
        const uint32_t a = on->AddRef();
        const uint32_t c = PartFace(n)->GetRefCount();
        const uint32_t r = on->Release();
        drawfx::Note("counts", {via, a, c, r, face->GetPersistResource()->GetRefCount()});
        break;
    }
    case 2:
    case 3:
    case 19: { // the transform (slot 13), the light's words after
        float m[16];
        RandomMatrix(m, rng);
        light->SetTransform(m, rng() % 2 != 0);
        NoteObject("transformed", index, Object(n));
        break;
    }
    case 4: { // the texture (slot 14)
        const uint32_t ids[] = {0x10, 0x11, 0xffffffffu, 0, 0x10};
        light->SetTexture(ids[rng() % 5]);
        drawfx::Note("texture", reinterpret_cast<const uint32_t *>(Object(n))[0x4c / 4]);
        break;
    }
    case 5:
    case 20: { // the render target (slot 15), then a transform onto it
        int32_t key[2];
        RandomKey(key, rng);
        light->SetRenderTarget(key);
        NoteObject("targeted", index, Object(n));
        if (rng() % 2) {
            float m[16];
            RandomMatrix(m, rng);
            light->SetTransform(m, rng() % 2 != 0);
            NoteObject("transformed", index, Object(n));
        }
        break;
    }
    case 6: { // the strengths, the light's kind
        const float box[6] = {-1.0f, 0.5f, 0.0f, 2.0f, 3.0f, 1.0f};
        const float point[3] = {0.5f, -2.0f, 7.0f};
        NoteFloats("strength", {n->StrengthOverBox(box, nullptr), n->StrengthAt(point)});
        drawfx::Note("light", {n->GetLightType(), drawfx::Norm(P(n->GetBoundShape())), drawfx::Norm(P(n->GetStandardLight())),
                               drawfx::Norm(P(n->GetStandardLightConst()))});
        break;
    }
    case 7: { // referrers: added, removed (only one in the list), counted
        Fake &r = w.referrer[rng() % 3];
        auto *b = reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&r);
        bool listed = false;
        const uint32_t *words = reinterpret_cast<const uint32_t *>(Object(n));
        for (auto *p = reinterpret_cast<Fake *const *>(uintptr_t(words[16]));
             p && p != reinterpret_cast<Fake *const *>(uintptr_t(words[17])); ++p)
            listed |= *p == &r;
        if (listed && rng() % 2)
            n->RemoveReferrer(b);
        else
            n->AddReferrer(b);
        drawfx::Note("referrers", n->GetReferrerCount());
        break;
    }
    case 8: { // extensions and the tag
        Fake &e = w.ext[rng() % 3];
        auto *ext = reinterpret_cast<cIExtension *>(&e);
        if (n->HasExtension(ext))
            n->RemoveExtension(ext);
        else if (!e.value[sgfx::kExtOwnerWord])
            n->AddExtension(ext);
        const char *texts[] = {"alpha", "sun_lght", "", nullptr};
        n->SetTag(texts[rng() % 4]);
        sgfx::NoteText("tag", n->GetTag());
        drawfx::Note("extensions", {drawfx::Norm(P(n->GetFirstExtension())), uint8_t(n->HasExtension(ext)), n->GetTagHandle()});
        break;
    }
    case 9: { // kinds
        const uint32_t iids[] = {cIStandardLight::kIid, cILight::kIid, cIReferentNode::kIid, sgfx::kIidGraph,
                                 cISGResource::kIid, 0x3b253dc7, 0x5b0aaa74, 1, 0, sgfx::kIidTree, 0xc9c81b9b};
        for (uint32_t iid : iids) drawfx::Note("kind", {iid, uint8_t(n->IsKindOf(iid))});
        break;
    }
    case 10: { // the virtual base: segment, flag, the three assignments, name, key
        switch (rng() % 5) {
        case 0: drawfx::Note("set segment", uint8_t(face->SetSegment(Segment(rng)))); break;
        case 1: face->SetFlag(uint8_t(rng())); break;
        case 2: drawfx::Note("assign", face->AssignAndSubmit(rng() % 2 ? "sun_lght" : "beta", Segment(rng))); break;
        case 3: drawfx::Note("open assign", face->OpenAssignAndSubmit("sun_lght", rng(), Segment(rng))); break;
        default: drawfx::Note("reset", face->ResetAndSubmit(rng(), rng())); break;
        }
        sgfx::NoteText("resource name", face->GetName());
        cGZPersistResourceKey key{};
        face->CopyKeyTo(&key);
        drawfx::Note("resource", {face->GetFlag(), face->HasKey(), drawfx::Norm(P(face->GetSegment())), face->ForwardKey(),
                                  key.type, key.group, key.instance, key.resource});
        break;
    }
    case 11: { // the virtual base's other slots, the resource getters
        sgfx::NoteText("record 18", static_cast<const char *>(face->GetRecord18()));
        sgfx::NoteText("record 19", static_cast<const char *>(face->GetRecord19()));
        cISGResource *other = w.lights[rng() % w.count]->GetResource();
        drawfx::Note("misc", {drawfx::Norm(P(face->GetSubResource(rng() % 2))), drawfx::Norm(P(face->GetPersistResourceConst())),
                              uint32_t(face->CompareIdentity(other)), face->SubmitKeyToService(),
                              drawfx::Norm(P(n->GetResourceConst())), drawfx::Norm(P(n->GetReferentConst()))});
        break;
    }
    case 12: { // the part's key slots
        cIGZPersistResource *part = PartFace(n);
        part->SetGroup(rng());
        part->SetInstance(rng() % 2 ? rng() : 0);
        const cGZPersistResourceKey key = part->GetKey();
        drawfx::Note("key", {key.type, key.group, key.instance, key.resource});
        break;
    }
    case 13: // the owner, through both persist faces
        drawfx::Note("owner info", {drawfx::Norm(PersistFace(n)->GetOwnerInfo()), drawfx::Norm(face->GetOwnerInfo())});
        break;
    case 14: { // a type-info record, through either persist face
        cPersistTypeInfo info = rng() % 2 ? PersistFace(n)->GetTypeInfo() : face->GetTypeInfo();
        sgfx::NoteTypeInfo("type", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 15: { // written, through either persist face
        auto *writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
        if (rng() % 2)
            PersistFace(n)->Write(writer);
        else
            face->Write(writer);
        break;
    }
    case 16: CloneOf(n, rng); break;
    case 17: Make(ctx, original); break;
    default: { // read into a new light (as the game reads: into a fresh object), through either face
        cILight *fresh = Make(ctx, original);
        if (!fresh) break;
        FeedRecord(rng);
        sgfx::Reader &r = sgfx::gReader;
        if (rng() % 2)
            PersistFace(fresh)->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake));
        else
            fresh->GetResource()->Read(reinterpret_cast<ifaces::cIGZPersistReader *>(&r.fake));
        drawfx::Note("read", {r.wordAt, r.refAt, r.textAt, r.versionAt});
        break;
    }
    }
}

using RemapFn = void(__cdecl *)(float *);
using RectFn = void(__cdecl *)(float *, float, float, float, float);

} // namespace

DIFF_TEST(SG_ProjectiveTextureLight_Slots, 0x3a40d0)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn commonSystem{0xb38f60u, &GetCachedCommonSystem, &StandCommon}; // ours since lane 261126e: both sides
    sgfx::CheckSides(ctx, "projective light", kSeeds, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned count = 1 + rng() % 4;
        for (unsigned i = 0; i < count; ++i) Make(ctx, original);
        NoteLights("built");
        for (int k = 0; k < 28; ++k) Operate(ctx, original, k, rng);
        NoteLights("after");
        sgfx::gReader.NoteNames();
        ReleaseAll(rng);
    });
}

DIFF_TEST(SG_ProjectiveTextureLight_Remaps, 0x3acbe0)
{
    sgfx::CheckSides(ctx, "projective remaps", kSeeds, [](uint32_t, drawfx::Cells &) {}, [&](bool original, std::mt19937 &rng) {
        const RemapFn whole = original ? ctx.Original<RemapFn>(0x3acb00) : &nTSSG::ClipToTexture;
        const RemapFn middle = original ? ctx.Original<RemapFn>(0x3aca30) : &nTSSG::ClipToTextureMiddle;
        const RectFn rect = original ? ctx.Original<RectFn>(0x3acbe0) : &nTSSG::ClipToTextureRect;
        static const float kCorners[] = {0.0f, 1.0f, 0.25f, 0.5f, 0.75f, 0.3f, 0.7f, -0.5f, 1.5f, 0.1f, 1e-6f};
        alignas(16) static float m[16];
        drawfx::AddRange(m, sizeof m, 0x7b060000);
        for (int k = 0; k < 32; ++k) {
            RandomMatrix(m, rng);
            switch (rng() % 3) {
            case 0: whole(m); break;
            case 1: middle(m); break;
            default:
                rect(m, kCorners[rng() % 11], kCorners[rng() % 11], kCorners[rng() % 11], kCorners[rng() % 11]);
                break;
            }
            NoteFloats("remapped", m, 16);
        }
    });
}
