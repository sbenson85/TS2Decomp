// Differential tests of nTSSG::cUserLight (lane 261125d, scenegraph SG-LIGHT; src/sg/cUserLight.h), after
// tests/sg_projective_texture_light.cpp (lane 261124r), whose fixture it shares (tests/sgfx.h): the game's constructor
// 0x3a42f0 and its class's vtables against ours. The original side builds each light with the game's constructor in a
// block from the game's operator new 0x824632 (its vtables, its bodies); our side builds it as cTSSGSystemShaders'
// NewUserLight does, with our constructor at its C name (the hook target) in a block from our operator new. Both run the
// same operations through every face (the part +0, the node +0x2c, the persist face +0x34, the virtual base +0x64), then
// release the lights through a random face (or delete them through the part's slot 12 or the node face's deleting slot
// 40), and compare the calls on the fakes, the notes, every word of each light but its vtable words, vbptr and referrer
// vector (by content instead) and the padding (+0x2a, +0x51-0x53, +0x59), and the blocks freed.
//
//   SG_UserLight_Slots   random lights and random operations: the two own slots (kind, blend state), the light's slots,
//                        reads and writes, clones (the leaked clone caught at operator new: CloneCatch), and lights
//                        destroyed in place through the part's slot 12 without the delete flag (the blend state's words
//                        after the destructor; the block is not freed, so no other block takes its place).
//
// The fakes are tests/sgfx.h's (extensions, referrers, the reader and the writer); the light calls nothing else.
//
// Covered here (db/status/cUserLight.jsonl): the constructor 0x3a42f0 (hooked); in effect through it and Clone (the game's
// vtables are stored by nothing that runs; the original side reaches each through them): the destructor 0x3a44f0, the
// deleting destructors 0x3a4660 (part 12) and 0x3a453f (node face 40), SetBlendState 0x3a6180, Clone 0x3a5330 and the
// virtual base's class-specific vtordisp thunks 0x3a5a43, 0x3a5ed7, 0x3a5c0c, 0x3a64d1, 0x3a65c6. The level
// cLightT<cILight, 3000> it shares with cProjectiveTextureLight: the constructor 0x3a3f20, the destructor 0x3a4380,
// GetTypeInfo 0x3a64f0, Write 0x3a65e0 and the strengths 0x3a5f40 / 0x3a5f50 (the original side runs the game's under the
// game's constructor here and in sg_projective_texture_light.cpp), the light copy 0x3a57a0 (the clones), and the level's
// own bodies only its own vtables hold, called directly on the original side with the level's vtables in place (AsLevel,
// as sg_nTSSG_lights.cpp does for the 4000 level): the deleting destructor 0x3a4570, its node-face thunk 0x3a452f and the
// virtual base's thunks 0x3a64c6 (GetTypeInfo) and 0x3a65bb (Write).
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "sgfx.h"
#include "ts_services_fixture.h"

#include "sg/cUserLight.h"

#include <bit>
#include <cstring>
#include <initializer_list>
#include <random>

namespace {

using namespace nGZSceneGraph;
using drawfx::Fake;
using drawfx::P;
using nGZGraphic4::cAlphaBlendState;
using nTSSG::cUserLight;

constexpr uint32_t kNode = 0x2c;  // the node face
constexpr uint32_t kVbptr = 0x1c; // the cSGResource part's vbptr
constexpr uint32_t kLightTag = 0x7e000000;
constexpr unsigned kMax = 8;
constexpr unsigned kSeeds = 64;
constexpr uint32_t kGameNew = 0x824632;
constexpr uint32_t kGameCtor = 0x3a42f0;
constexpr size_t kSize = cUserLight::kSize;
// The level cLightT<cILight, 3000>'s own bodies, held only by its own vtables (stored by its constructor 0x3a3f20 and
// destructor 0x3a4380 while they run): called directly on the original side, against our light's slots.
constexpr uint32_t kLevelDeleting = 0x3a4570, kLevelDeletingThunk = 0x3a452f;   // part 12, node face 40
constexpr uint32_t kLevelTypeInfoThunk = 0x3a64c6, kLevelWriteThunk = 0x3a65bb; // virtual base 4, 5
constexpr uint32_t kLevelVtables[] = {0xdbd89c, 0xdbd8d4, 0xdbd97c, 0xdbd99c}; // part, node, persist, virtual base (0x3a3f20)
// Left out of the word dump: the vtables and the vbptr (words 0, 7, 11, 13 and the last, the virtual base's), the
// referrer vector (16-18, by content instead), word 10 (+0x28), word 20 (+0x50: the blend flag, then padding) and word 22
// (+0x58: the state's id, its header's padding byte +0x59, its size): their padding is masked, the rest noted (a
// narrowing: the original never writes the padding, so a clone's, in a block Clone takes from operator new, is whatever
// the heap left there; compared in full, the original's own clone padding differed run to run, 0x1769.., 0x5151.., 0,
// 0xf3f2.., lane 261125d). The blend
// state's vtable word (21) and the vtordisp word (+0x60) are compared.
constexpr unsigned kFlagWord = 0x50 / 4;
constexpr unsigned kIdWord = 0x58 / 4;
constexpr uint64_t kSkip = (1ull << 0) | (1ull << 7) | (1ull << 10) | (1ull << 11) | (1ull << 13) | (1ull << 16) |
                           (1ull << 17) | (1ull << 18) | (1ull << kFlagWord) | (1ull << kIdWord) |
                           (1ull << (kSize / 4 - 1));

struct World {
    cILight *lights[kMax];
    unsigned count = 0;
    Fake ext[3];      // ids 200-202
    Fake referrer[3]; // ids 600-602
    Fake context;
};
World w;

uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }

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
}

// ---- the lights ----
uint8_t *Object(cILight *n) { return reinterpret_cast<uint8_t *>(n) - kNode; }
cUserLight *Light(cILight *n) { return reinterpret_cast<cUserLight *>(Object(n)); }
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

// The block's words before the constructor: a fill the constructor must overwrite where it writes (the padding it
// leaves is masked in the notes).
void Fill(void *memory, std::mt19937 &rng) { std::memset(memory, int(0x40 + rng() % 0x40), kSize); }

// A new light, held (null when the test holds kMax already).
cILight *Make(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    if (w.count >= kMax) return nullptr;
    void *const memory = original ? ctx.Original<GameNew>(kGameNew)(kSize) : ::operator new(kSize);
    Fill(memory, rng);
    const Ctor ctor = original ? ctx.Original<Ctor>(kGameCtor)
                               : reinterpret_cast<Ctor>(const_cast<uint8_t *>(&cUserLight_Constructor));
    void *const made = ctor(memory, nullptr, 1);
    cILight *const n = reinterpret_cast<cILight *>(static_cast<uint8_t *>(made) + kNode);
    drawfx::Note("made", {uint8_t(made == memory), CountOf(n)});
    // The constructor leaves the count at 0 (the caller's AddRef): held uncounted, then released once.
    Hold(n, false);
    return n;
}

// The blend flag (+0x50's byte) and the state's id and size (+0x58, +0x5a; not +0x59).
void PushMasked(drawfx::Call &c, const uint32_t *words)
{
    c.words.push_back(words[kFlagWord] & 0xff);
    c.words.push_back(words[kIdWord] & 0xffff00ff);
}

// A light's words (the skipped ones left out), the masked words, its vbtable's entries, its referrers.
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
    PushMasked(c, words);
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
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// Lets go of the test's references, each through a random face, or (the last reference) deletes the light through the
// part's deleting destructor (slot 12) or the node face's (40); notes the sizes of the blocks freed and what the lights
// held.
void ReleaseAll(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    unsigned via[kMax];
    bool last[kMax];
    for (unsigned i = 0; i < w.count; ++i) {
        via[i] = rng() % 9;
        last[i] = PartFace(w.lights[i])->GetRefCount() == 1;
        drawfx::Note("release", {i, via[i], uint8_t(last[i])});
    }
    difftest::FreeRecorder freed;
    for (unsigned i = 0; i < w.count; ++i) {
        cILight *n = w.lights[i];
        using Deleting = void *(__thiscall *)(void *, unsigned);
        if (last[i] && via[i] >= 7 && original) // the level's own deleting bodies, against our light's slots
            ctx.Original<Deleting>(via[i] == 7 ? kLevelDeleting : kLevelDeletingThunk)(via[i] == 7 ? Object(n) : static_cast<void *>(n), 1u);
        else if (last[i] && (via[i] == 5 || via[i] == 7))
            RawSlot<12, void *>(Object(n), 1u);
        else if (last[i] && (via[i] == 6 || via[i] == 8))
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

void NoteFloats(const char *label, std::initializer_list<float> f)
{
    drawfx::Call c;
    c.note = label;
    for (float v : f) c.words.push_back(Bits(v));
    drawfx::gLog.push_back(std::move(c));
}

// A kind: the three cTSSGSystemShaders makes (9 Additive, 7 ShapeColor, 0xc WeatherLight), the other light types, the
// ends of the range.
uint32_t RandomKind(std::mt19937 &rng)
{
    static const uint32_t kKinds[] = {9, 7, 0xc, 0, 1, 0xa, 8, 0xd, 0xffffffffu, 0x80000000u};
    return kKinds[rng() % 10];
}

// A blend state to copy from: cTSSGSystemShaders' one/one additive blend, or random bytes; its vtable word and its
// padding byte random too (the light copies neither).
void RandomBlend(cAlphaBlendState &state, std::mt19937 &rng)
{
    std::memset(&state, int(rng()), sizeof state);
    reinterpret_cast<uint8_t *>(&state)[5] = uint8_t(rng());
    const void *const vtable = rng() % 2 ? GameAddress<void>(cAlphaBlendState::kVTable) : reinterpret_cast<const void *>(uintptr_t(rng() | 1));
    std::memcpy(&state, &vtable, sizeof vtable);
    if (rng() % 3 == 0) {
        state.mId = 0x11;
        state.mSize = 0xc;
        state.mEnabled = 1;
        state.mSource = 4;
        state.mDest = 1;
        state.mOperation = 0;
        return;
    }
    state.mId = uint8_t(rng());
    state.mSize = uint16_t(rng());
    state.mEnabled = uint8_t(rng() % 3 ? rng() % 2 : rng());
    state.mSource = uint8_t(rng());
    state.mDest = uint8_t(rng());
    state.mOperation = uint8_t(rng());
}

// A clone of `n` (mode, iid; a context the light does not ask): it answers nothing (ORIGINAL-BUG in cUserLight.cpp: the
// clone leaks).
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

// Runs `call` (on the original side) with the game-built light `n` as it is while its level's constructor or destructor
// runs: the level's four vtables in place, and the vtordisp word before the virtual base holding the base's displacement
// from where the level puts it (+0x50: 0x3a3f20 stores the vbtable's offset less 0x34), which the level's thunks
// subtract. Restored afterwards.
template <class Call> void AsLevel(cILight *n, Call &&call)
{
    uint8_t *const object = Object(n);
    uint8_t *const base = reinterpret_cast<uint8_t *>(n->GetResource());
    uint32_t *const words[] = {reinterpret_cast<uint32_t *>(object), reinterpret_cast<uint32_t *>(object + 0x2c),
                               reinterpret_cast<uint32_t *>(object + 0x34), reinterpret_cast<uint32_t *>(base),
                               reinterpret_cast<uint32_t *>(base - 4)};
    const uint32_t level[] = {P(GameAddress<const void>(kLevelVtables[0])), P(GameAddress<const void>(kLevelVtables[1])),
                              P(GameAddress<const void>(kLevelVtables[2])), P(GameAddress<const void>(kLevelVtables[3])),
                              uint32_t(int32_t(base - object) - 0x50)};
    uint32_t saved[5];
    for (unsigned i = 0; i < 5; ++i) {
        saved[i] = *words[i];
        *words[i] = level[i];
    }
    call();
    for (unsigned i = 0; i < 5; ++i) *words[i] = saved[i];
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

// Destroys a light the test alone holds in place, through the part's slot 12 without the delete flag (the destructor
// and the level's, as a delete runs them), and notes what the destructor left in the blend state: its vtable word (the
// cStateHeader's) and its fields. The block stays allocated (a leak of the test's), so no later block takes its address.
void DestroyInPlace(unsigned index)
{
    cILight *const n = w.lights[index];
    if (PartFace(n)->GetRefCount() != 1) {
        drawfx::Note("not destroyed", index);
        return;
    }
    const uint8_t *const object = Object(n);
    void *const result = RawSlot<12, void *>(Object(n), 0u);
    const uint32_t *words = reinterpret_cast<const uint32_t *>(object);
    drawfx::Call c;
    c.note = "destroyed";
    c.words.push_back(index);
    c.words.push_back(uint8_t(result == object));
    c.words.push_back(drawfx::Norm(words[0x54 / 4]));
    PushMasked(c, words);
    c.words.push_back(words[0x5c / 4]);
    c.words.push_back(words[0x4c / 4]);
    drawfx::gLog.push_back(std::move(c));
    for (unsigned i = index; i + 1 < w.count; ++i) w.lights[i] = w.lights[i + 1];
    --w.count;
    NoteFakes();
}

// One random operation on a random light through one of its faces, its results noted.
void Operate(difftest::Context &ctx, bool original, int k, std::mt19937 &rng)
{
    if (!w.count) {
        Make(ctx, original, rng);
        return;
    }
    const unsigned index = rng() % w.count;
    cILight *n = w.lights[index];
    cUserLight *light = Light(n);
    cISGResource *face = n->GetResource();
    const unsigned op = rng() % 23;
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
    case 3: { // the kind (slot 13), the light's type after
        light->SetKind(RandomKind(rng));
        drawfx::Note("kind", {reinterpret_cast<const uint32_t *>(Object(n))[0x4c / 4], n->GetLightType()});
        break;
    }
    case 4:
    case 19: { // the blend state (slot 14), the light's words after
        cAlphaBlendState state;
        RandomBlend(state, rng);
        light->SetBlendState(&state);
        NoteObject("blended", index, Object(n));
        break;
    }
    case 5:
    case 20: { // as cTSSGSystemShaders' NewUserLight: the kind, then (or not) a blend state
        light->SetKind(RandomKind(rng));
        if (rng() % 2) {
            cAlphaBlendState state;
            RandomBlend(state, rng);
            light->SetBlendState(&state);
        }
        NoteObject("set up", index, Object(n));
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
        for (uint32_t iid : iids) drawfx::Note("kind of", {iid, uint8_t(n->IsKindOf(iid))});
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
    case 14: { // a type-info record, through either persist face (or, on the original side, the level's thunk)
        const unsigned via = rng() % 3;
        cPersistTypeInfo info{};
        if (via == 2 && original)
            AsLevel(n, [&] { ctx.Original<cPersistTypeInfo *(__thiscall *)(void *, cPersistTypeInfo *)>(kLevelTypeInfoThunk)(face, &info); });
        else
            info = via == 0 ? PersistFace(n)->GetTypeInfo() : face->GetTypeInfo();
        sgfx::NoteTypeInfo("type", &info);
        if (info.mName) info.mName->Release();
        break;
    }
    case 15: { // written, through either persist face (or, on the original side, the level's thunk)
        auto *writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);
        const unsigned via = rng() % 3;
        if (via == 2 && original)
            AsLevel(n, [&] { ctx.Original<void(__thiscall *)(void *, ifaces::cIGZPersistWriter *)>(kLevelWriteThunk)(face, writer); });
        else if (via == 0)
            PersistFace(n)->Write(writer);
        else
            face->Write(writer);
        break;
    }
    case 16: CloneOf(n, rng); break;
    case 17: Make(ctx, original, rng); break;
    case 21: DestroyInPlace(index); break;
    default: { // read into a new light (as the game reads: into a fresh object), through either face
        cILight *fresh = Make(ctx, original, rng);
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

} // namespace

DIFF_TEST(SG_UserLight_Slots, 0x3a42f0)
{
    svcfx::AllocatorScope allocator;
    sgfx::CheckSides(ctx, "user light", kSeeds, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned count = 1 + rng() % 4;
        for (unsigned i = 0; i < count; ++i) Make(ctx, original, rng);
        NoteLights("built");
        for (int k = 0; k < 28; ++k) Operate(ctx, original, k, rng);
        NoteLights("after");
        sgfx::gReader.NoteNames();
        ReleaseAll(ctx, original, rng);
    });
}
