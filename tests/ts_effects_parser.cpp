// Differential tests for cTSEffectsParser (lane WU, rendering E12; src/ts/cTSEffectsParser.h, src/hook/tables/cTSEffectsParser.cpp).
//
// The same method as tests/sg_material_parser.cpp. The constructor (0xbcce40) runs cBaseParser's constructor for real on both
// sides and is compared as the parser Form of the whole object plus the members' raw bytes (the containers' head pointers
// blanked, their head nodes compared by their words). The destructors, Reset, Initialise, QueryInterface, the setters, the
// lookup and the apply run on objects built of the same junk and random members on both sides (the containers' layouts are the
// game's; the counted pointers are fakes that log their calls). cBaseParser's own bodies they call are stood in for (the image's
// on the original's side, our member on ours, each logging the cBaseParser `this` as an offset); the registrars Initialise
// calls run for real on both, registering through a logging fake of the face's slots. The faces' thunks are checked like the
// material parser's. Last, a whole parser built by the image and one by our code are initialised through the real cBaseParser
// and compared by their registered commands.
#define NOMINMAX
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "gz_base_parser_form.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "gz/cParserThunks.h"
#include "hook/hooks.h"
#include "ts/cTSEffectsParser.h"
#include "gz_base_parser_bodies.h"

#include <malloc.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace cp = nGZCommandParser;
using cp::cBaseParser;
using cp::cBaseParserAdapters;

namespace {

// New memory is filled with a pattern, so that words nobody writes are the same on both sides.
void *__cdecl GameNew(size_t n)
{
    void *p = ::operator new(n);
    std::memset(p, 0xa5, n);
    return p;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

void Junk(std::mt19937 &g, void *p, size_t n)
{
    auto *b = static_cast<uint8_t *>(p);
    for (size_t i = 0; i < n; ++i) b[i] = static_cast<uint8_t>(g());
}

struct Log : std::string { // never shrinks or regrows between runs: the sides' heap traffic must not depend on earlier logs
    Log() { reserve(1 << 22); }
};
Log gLog;
const uint8_t *gObj = nullptr; // the object of the side running: `this` pointers are logged as offsets in it
uint32_t gBaseResult = 0;

std::string Offset(const void *p) { return Hex(P(p) - P(gObj)); }

// ---- fake counted objects: slot 1 adds, slot 2 releases, slot 3 applies a value, slot 4 lets go (logged by id) -----------------

struct FakeObj {
    void **vt;
    uint32_t id;
};
uint32_t __fastcall ObjAddRef(void *self, void *)
{
    gLog += "addref " + Hex(static_cast<FakeObj *>(self)->id) + "\n";
    return 1;
}
uint32_t __fastcall ObjRelease(void *self, void *)
{
    gLog += "release " + Hex(static_cast<FakeObj *>(self)->id) + "\n";
    return 0;
}
void __fastcall ObjApply(void *self, void *, void *value)
{
    gLog += "apply " + Hex(static_cast<FakeObj *>(self)->id) + " " + Hex(P(value)) + "\n";
}
void __fastcall ObjLetGo(void *self, void *, uint32_t flag)
{
    gLog += "letgo " + Hex(static_cast<FakeObj *>(self)->id) + " " + Hex(flag) + "\n";
}
void *gObjVt[5] = {nullptr, reinterpret_cast<void *>(&ObjAddRef), reinterpret_cast<void *>(&ObjRelease), reinterpret_cast<void *>(&ObjApply),
                   reinterpret_cast<void *>(&ObjLetGo)};
std::deque<FakeObj> gPool;

struct Pop {
    uint32_t next = 0;
    void *Fake()
    {
        gPool.push_back({gObjVt, ++next});
        return &gPool.back();
    }
    void *MaybeFake(std::mt19937 &g) { return g() % 3 == 0 ? nullptr : Fake(); }
};

// Our table's slot for the image's table `table` (its vt_pairs pair).
const void *OurSlot(uint32_t table, size_t slot) { return vtpair::OurTable(table)[slot]; }

// The code a thunk reaches: its `sub ecx, [ecx-4]` and `sub/add ecx, imm` skipped and its `jmp rel32`s followed.
const uint8_t *Follow(const void *code)
{
    const auto *c = static_cast<const uint8_t *>(code);
    for (int step = 0; step < 8; ++step) {
        if (c[0] == 0x2b && c[1] == 0x49 && c[2] == 0xfc) c += 3;
        else if (c[0] == 0x81 && (c[1] == 0xe9 || c[1] == 0xc1)) c += 6;
        else if (c[0] == 0x83 && (c[1] == 0xe9 || c[1] == 0xc1)) c += 3;
        else if (c[0] == 0xe9) {
            int32_t rel;
            std::memcpy(&rel, c + 1, 4);
            c += 5 + rel;
        } else break;
    }
    return c;
}

// The counted members hold the fakes as raw words (an assignment through the CountedRef would add a reference).
template <class Ref> void *&Raw(Ref &r)
{
    static_assert(sizeof(r) == sizeof(void *));
    void *const at = &r;
    return *static_cast<void **>(at);
}
template <class Ref> void *Raw(const Ref &r)
{
    static_assert(sizeof(r) == sizeof(void *));
    const void *const at = &r;
    return *static_cast<void *const *>(at);
}

std::string FakeText(const void *p)
{
    if (!p) return "null";
    return "obj" + Hex(static_cast<const FakeObj *>(p)->id);
}

// ---- an object for the body tests --------------------------------------------------------------------------------------------
// kSize + 0x80 bytes of junk with what the bodies read: the vbtable (+8, the game's), the vtordisps zero, the faces' vtables
// (the cIBaseParser and cIGZUnknown ones copies of the game's with some slots replaced), and random members.

struct FaceVTable {
    void *slots[51];
    explicit FaceVTable(difftest::Context &ctx) { std::memcpy(slots, ctx.image.At(cTSEffectsParser::kParserVTable), sizeof(slots)); }
};
struct UnknownVTable {
    void *slots[3];
    explicit UnknownVTable(difftest::Context &ctx) { std::memcpy(slots, ctx.image.At(cTSEffectsParser::kUnknownVTable), sizeof(slots)); }
};

void FillText(std::string &s, std::mt19937 &g)
{
    static const size_t kLens[] = {0, 3, 15, 16, 33, 100};
    const size_t len = kLens[g() % 6];
    const size_t cap = g() % 5 == 0 ? 5000 : len;
    s.assign(cap, static_cast<char>('a' + g() % 26));
    s.resize(len);
    for (size_t i = 0; i < len; ++i) s[i] = static_cast<char>('a' + g() % 26);
}

size_t Count(std::mt19937 &g, size_t limit) { return g() % (limit + 1); }

template <class T, class Make> void FillVec(std::vector<T> &v, std::mt19937 &g, Make make)
{
    const size_t n = Count(g, 4);
    const size_t cap = g() % 6 == 0 ? 0x400 : n + g() % 3;
    if (cap) {
        v.assign(cap, make());
        v.resize(n);
        for (T &e : v) e = make();
    }
}

// The effects of the list at +0x288 as its three words: the fakes are held raw, and the capacity past them is marked.
struct RawRefs {
    void **mFirst, **mLast, **mEnd;
};
template <class V> RawRefs &RefsOf(V &v)
{
    static_assert(sizeof(V) == sizeof(RawRefs));
    return reinterpret_cast<RawRefs &>(v);
}
template <class V> const RawRefs &RefsOf(const V &v) { return RefsOf(const_cast<V &>(v)); }

void FillRefs(RawRefs &r, std::mt19937 &g, Pop &pop)
{
    const size_t n = Count(g, 3);
    const size_t cap = g() % 6 == 0 ? 0x400 : n + g() % 3;
    r.mFirst = r.mLast = r.mEnd = nullptr;
    if (!cap) return;
    void **mem = std::allocator<void *>().allocate(cap);
    for (size_t i = 0; i < cap; ++i) mem[i] = reinterpret_cast<void *>(0xdead0000u + i);
    for (size_t i = 0; i < n; ++i) mem[i] = pop.Fake();
    r.mFirst = mem;
    r.mLast = mem + n;
    r.mEnd = mem + cap;
}

// The keys the lookup is asked for (lower-cased "name:number").
const char *const kKeys[] = {"fire:1", "fire:2", "water:0", "a:5", "zeta:-1", ":0"};

void FillMembers(cTSEffectsParser *o, std::mt19937 &g, Pop &pop)
{
    Raw(o->mManager) = pop.MaybeFake(g);
    Raw(o->mDescriptions) = pop.MaybeFake(g);
    Raw(o->mResourceManager) = pop.MaybeFake(g);
    Raw(o->mOpenResource) = pop.MaybeFake(g);
    Raw(o->mTargetSegment) = pop.MaybeFake(g);
    Junk(g, &o->mResourceKey, sizeof(o->mResourceKey));
    o->mTrackLocations = static_cast<uint8_t>(g());
    std::map<std::string, uint32_t> *maps[] = {&o->mTextureIds, &o->mModelIds, &o->mSoundIds, &o->mBrushIds};
    for (auto *m : maps) {
        ::new (m) std::map<std::string, uint32_t>();
        for (size_t i = Count(g, 4); i > 0; --i) {
            std::string key;
            FillText(key, g);
            m->emplace(key, g());
        }
    }
    o->mEffectName.Construct();
    FillText(o->mEffectName.mString, g);
    ::new (&o->mEffect) EffectEntry();
    o->mEffect.mFlags = g();
    o->mEffect.mVariant = static_cast<uint16_t>(g());
    Junk(g, o->mEffect.mParams, sizeof(o->mEffect.mParams));
    FillVec(o->mEffect.mComponents, g, [&] {
        EffectComponent r;
        FillText(r.mName, g);
        Junk(g, reinterpret_cast<uint8_t *>(&r) + sizeof(std::string), sizeof(r) - sizeof(std::string));
        return r;
    });
    o->mEffectLocation.Construct();
    FillText(o->mEffectLocation.mString, g);
    Junk(g, o->mUnidentified25c, sizeof(o->mUnidentified25c));
    o->mEffectGroup = g();
    o->mSelectGroup = g();
    o->mSelectCount = g();
    o->mSelectStart = g();
    o->mChainFollowers = static_cast<uint8_t>(g());
    o->mAttachEvents = static_cast<uint8_t>(g());
    o->mGameTime = static_cast<uint8_t>(g());
    o->mRealTime = static_cast<uint8_t>(g());
    ::new (&o->mRemaps) std::map<std::string, EffectRemap>();
    for (size_t i = Count(g, 4); i > 0; --i) {
        std::string name;
        EffectRemap remap{static_cast<int32_t>(g()), {}, g() % 2 != 0};
        FillText(name, g);
        FillText(remap.mNewName, g);
        o->mRemaps.emplace(name, remap);
    }
    ::new (&o->mLocations) std::map<std::string, std::string>();
    for (size_t i = Count(g, 5); i > 0; --i) {
        std::string value;
        FillText(value, g);
        o->mLocations.emplace(kKeys[g() % 6], value);
    }
    FillRefs(RefsOf(o->mTestEffects), g, pop);
    ::new (&o->mTestEffectStarts) std::vector<uint32_t>();
    const size_t refs = o->mTestEffects.size();
    const size_t cap = g() % 6 == 0 ? 0x400 : refs + g() % 3;
    if (cap) {
        o->mTestEffectStarts.assign(cap, 0);
        o->mTestEffectStarts.resize(refs + g() % 2);
        for (uint32_t &v : o->mTestEffectStarts) v = g();
    }
}

cTSEffectsParser *NewObject(std::mt19937 &g, const FaceVTable *face, const UnknownVTable *unknown, Pop &pop)
{
    auto *o = static_cast<cTSEffectsParser *>(::operator new(cTSEffectsParser::kSize + 0x80));
    Junk(g, o, cTSEffectsParser::kSize + 0x80);
    // The words the compiler places: the vbtables, the vtordisps (zero) and the faces' vtables.
    auto word = [&](size_t off) -> const void *& { return *reinterpret_cast<const void **>(reinterpret_cast<uint8_t *>(o) + off); };
    word(8) = GameAddress<void>(cTSEffectsParser::kVbTable);
    word(0x2a0) = word(0x2a8) = word(0x2b4) = nullptr;
    word(0x2a4) = unknown ? static_cast<const void *>(unknown->slots) : GameAddress<void>(cTSEffectsParser::kUnknownVTable);
    word(0x2ac) = face ? static_cast<const void *>(face->slots) : GameAddress<void>(cTSEffectsParser::kParserVTable);
    word(0x2b8) = GameAddress<void>(cTSEffectsParser::kEffectsVTable);
    word(0x2b0) = GameAddress<void>(cTSEffectsParser::kFace2VbTable);
    word(0x2bc) = GameAddress<void>(cTSEffectsParser::kEffectsFaceVbTable);
    FillMembers(o, g, pop);
    return o;
}

void DestroyMembers(cTSEffectsParser *o)
{
    std::destroy_at(&o->mTestEffectStarts);
    const RawRefs &refs = RefsOf(o->mTestEffects);
    if (refs.mFirst) std::allocator<void *>().deallocate(refs.mFirst, static_cast<size_t>(refs.mEnd - refs.mFirst));
    std::destroy_at(&o->mLocations);
    std::destroy_at(&o->mRemaps);
    o->mEffectLocation.Destruct();
    std::destroy_at(&o->mEffect);
    o->mEffectName.Destruct();
    std::destroy_at(&o->mBrushIds);
    std::destroy_at(&o->mSoundIds);
    std::destroy_at(&o->mModelIds);
    std::destroy_at(&o->mTextureIds);
}

void FreeObject(cTSEffectsParser *o)
{
    DestroyMembers(o);
    ::operator delete(o);
}

// Two objects made from the same junk and members (one generator state each).
struct Pair {
    cTSEffectsParser *o[2];
    Pair(uint32_t seed, const FaceVTable *face = nullptr, const UnknownVTable *unknown = nullptr)
    {
        for (int side = 0; side < 2; ++side) {
            std::mt19937 g(seed);
            Pop pop;
            o[side] = NewObject(g, face, unknown, pop);
        }
    }
    ~Pair()
    {
        FreeObject(o[0]);
        FreeObject(o[1]);
    }
};

// ---- what an object holds, as text -----------------------------------------------------------------------------------------

template <class V> void DescribeVec(std::string &s, const V &v)
{
    s += " vec " + std::to_string(v.size()) + "/" + std::to_string(v.capacity()) + ":";
    if (v.capacity()) {
        const auto *b = reinterpret_cast<const uint8_t *>(v.data());
        for (size_t i = 0; i < v.capacity() * sizeof(typename V::value_type); ++i) s += " " + Hex(b[i]);
    }
}

void DescribeText(std::string &s, const std::string &t)
{
    s += " text " + std::to_string(t.size()) + "/" + std::to_string(t.capacity()) + ":";
    for (size_t i = 0; i <= t.size(); ++i) s += " " + Hex(static_cast<uint8_t>(t.data()[i]));
}

// A tree container's head node: its words as "self" or "node", the flag word; then each node's colour/nil bytes and contents.
template <class M> void DescribeHead(std::string &s, const M &m)
{
    const uint8_t *head = *reinterpret_cast<const uint8_t *const *>(&m);
    s += " head";
    for (int w = 0; w < 3; ++w) {
        const uint32_t word = *reinterpret_cast<const uint32_t *>(head + 4 * w);
        s += word == P(head) ? " self" : " node";
    }
    s += " " + Hex(head[0xc]) + "/" + Hex(head[0xd]) + " size " + std::to_string(m.size());
}

void DescribeMapU32(std::string &s, const std::map<std::string, uint32_t> &m)
{
    DescribeHead(s, m);
    for (const auto &kv : m) {
        const uint8_t *node = reinterpret_cast<const uint8_t *>(&kv) - 0x10;
        s += " [" + Hex(node[0xc]) + "/" + Hex(node[0xd]);
        DescribeText(s, kv.first);
        s += " " + Hex(kv.second) + "]";
    }
}

std::string Describe(const cTSEffectsParser *o)
{
    std::vector<uint8_t> raw(reinterpret_cast<const uint8_t *>(o), reinterpret_cast<const uint8_t *>(o) + cTSEffectsParser::kSize);
    auto blank = [&](size_t off, size_t n) { std::memset(raw.data() + off, 0, n); };
    blank(0x1ac, 20);   // the five counted pointers (described below)
    blank(0x1d4, 4);
    blank(0x1dc, 4);
    blank(0x1e4, 4);
    blank(0x1ec, 4);
    blank(0x1f8, 24);   // the strings
    blank(0x230, 12);
    blank(0x240, 24);
    blank(0x278, 4);
    blank(0x280, 4);
    blank(0x288, 12);
    blank(0x294, 12);
    std::string s;
    for (uint8_t b : raw) s += Hex(b) + " ";
    s += "\nobjects " + FakeText(Raw(o->mManager)) + " " + FakeText(Raw(o->mDescriptions)) + " " + FakeText(Raw(o->mResourceManager)) + " " +
         FakeText(Raw(o->mOpenResource)) + " " + FakeText(Raw(o->mTargetSegment));
    s += "\nmaps";
    DescribeMapU32(s, o->mTextureIds);
    DescribeMapU32(s, o->mModelIds);
    DescribeMapU32(s, o->mSoundIds);
    DescribeMapU32(s, o->mBrushIds);
    s += "\ntexts";
    DescribeText(s, o->mEffectName.mString);
    DescribeText(s, o->mEffectLocation.mString);
    s += "\nrecords";
    s += " vec " + std::to_string(o->mEffect.mComponents.size()) + "/" + std::to_string(o->mEffect.mComponents.capacity()) + ":";
    for (const EffectComponent &r : o->mEffect.mComponents) {
        DescribeText(s, r.mName);
        const uint8_t *raw = reinterpret_cast<const uint8_t *>(&r);
        for (size_t i = sizeof(std::string); i < sizeof(r); ++i) s += " " + Hex(i == 0x21 || i == 0x5a || i == 0x5b ? 0 : raw[i]); // a copy leaves these padding bytes unwritten
        s += ";";
    }
    s += "\nset";
    DescribeHead(s, o->mRemaps);
    for (const auto &remap : o->mRemaps) {
        const uint8_t *node = reinterpret_cast<const uint8_t *>(&remap) - 0x10;
        s += " [" + Hex(node[0xc]) + "/" + Hex(node[0xd]);
        DescribeText(s, remap.first);
        DescribeText(s, remap.second.mNewName);
        s += " " + Hex(static_cast<uint32_t>(remap.second.mPriority)) + " " + Hex(remap.second.mUsed);
        s += "]";
    }
    s += "\nmap280";
    DescribeHead(s, o->mLocations);
    for (const auto &kv : o->mLocations) {
        const uint8_t *node = reinterpret_cast<const uint8_t *>(&kv) - 0x10;
        s += " [" + Hex(node[0xc]) + "/" + Hex(node[0xd]);
        DescribeText(s, kv.first);
        DescribeText(s, kv.second);
        s += "]";
    }
    const RawRefs &refs = RefsOf(o->mTestEffects);
    s += "\nrefs " + std::to_string(refs.mLast - refs.mFirst) + "/" + std::to_string(refs.mEnd - refs.mFirst) + ":";
    for (void **p = refs.mFirst; p < refs.mEnd; ++p) s += " " + ((P(*p) >> 16) == 0xdead ? Hex(P(*p)) : FakeText(*p));
    s += "\nvalues";
    DescribeVec(s, o->mTestEffectStarts);
    return s;
}

// ---- stand-ins for the cBaseParser calls -------------------------------------------------------------------------------------
// Both sides' bodies take the face cBaseParser has (+0x1b0 / +0x1b8 of its part), as virtuals its virtual bases introduce do;
// so one stand-in serves both.

const cTSEffectsParser *AsObject(const cBaseParser *p) { return reinterpret_cast<const cTSEffectsParser *>(p); }

bool __fastcall FaceBaseInitialise(void *face, void *, uint32_t caseSensitive)
{
    const cBaseParser *p = cBaseParser::FromParserFace(face);
    gLog += "base Initialise this " + Offset(p) + " case " + Hex(caseSensitive & 0xff) + "\n" + Describe(AsObject(p)) + "\n";
    return (gBaseResult & 1) != 0;
}
void __fastcall FaceBaseReset(void *face, void *)
{
    const cBaseParser *p = cBaseParser::FromParserFace(face);
    gLog += "base Reset this " + Offset(p) + "\n" + Describe(AsObject(p)) + "\n";
}
bool __fastcall FaceBaseQueryInterface(void *face, void *, uint32_t iid, void **out)
{
    const cBaseParser *p = cBaseParser::FromUnknownFace(face);
    gLog += "base QueryInterface this " + Offset(p) + " iid " + Hex(iid) + " out " + (out ? "set" : "null") + "\n";
    return (gBaseResult & 1) != 0;
}
// The destructor's base call (0xafe1b0) takes the part itself on both sides.
void __fastcall BaseDestruct(cBaseParser *self, void *)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(self);
    // Ours are named by the image's table they stand for (the original's object holds the image's, ours holds our tables).
    auto vt = [&](size_t off) { return Hex(vtpair::ToGame(w[off / 4])); };
    gLog += "base Destruct this " + Offset(self) + " vtables " + vt(0) + " " + vt(0x2a4) + " " + vt(0x2ac) + " " + vt(0x2b8) + " vtordisps " +
            Hex(w[0x2a0 / 4]) + " " + Hex(w[0x2a8 / 4]) + " " + Hex(w[0x2b4 / 4]) + "\n";
}

// Face slot 2 (SetVersionRange) and 4 (RegisterCommand): logged; the objects freed.
void __fastcall FakeSetVersionRange(void *face, void *, int32_t low, int32_t high)
{
    gLog += "range on " + Offset(face) + " " + std::to_string(low) + " " + std::to_string(high) + "\n";
}
bool InImage(uint32_t p) { return p - P(GameAddress<void>(0)) < 0x1800000u; }
void __fastcall FakeRegisterCommand(void *face, void *, void *command)
{
    gLog += "command on " + Offset(face);
    if (command) {
        const uint32_t *w = static_cast<const uint32_t *>(command);
        const size_t size = _msize(command);
        // The camera, water and screen blocks are ours on our side: their table by the image's, their name a literal of ours.
        const uint32_t vtable = vtpair::ToGame(w[0]);
        gLog += " vtable " + Hex(vtable - P(GameAddress<void>(0))) + " parser " + Hex(w[1]) + " count " + Hex(w[2]) + " block " + std::to_string(size);
        if (size == 0x28) {
            const std::string *name = reinterpret_cast<const std::string *>(static_cast<const char *>(command) + 0x10);
            gLog += " name " + *name;
        }
        if (size >= 0x40) {
            gLog += " value " + Hex(w[3]);
            const std::string name = size >= 0x48 ? reinterpret_cast<const char *>(static_cast<uintptr_t>(w[0x11])) : "";
            gLog += " name " + name;
            // Only the resource block clears the word at +0x48 (the other 0x4c-byte block leaves the memory's own bytes).
            if (name == "resource")
                gLog += " w48 " + Hex(w[0x12]);
            static_cast<cp::cBlockCommandBase *>(command)->Destruct();
        }
        ::operator delete(command);
    } else {
        gLog += " null";
    }
    gLog += "\n";
}

std::string FreedSizes(const difftest::FreeRecorder &frees)
{
    size_t sizes[512];
    const size_t n = frees.SortedSizes(sizes, 512);
    std::string s = "frees " + std::to_string(frees.Count()) + (frees.Overflowed() ? " overflow" : "") + ":";
    for (size_t i = 0; i < n; ++i) s += " " + std::to_string(sizes[i]);
    return s;
}

// The first line where two multi-line texts differ, and the text up to there (the head of each side's line).
std::string Diff(const std::string &a, const std::string &b)
{
    size_t i = 0, line = 0, start = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) {
        if (a[i] == '\n') { ++line; start = i + 1; }
        ++i;
    }
    auto lineAt = [&](const std::string &t) {
        size_t e = t.find('\n', start);
        std::string l = t.substr(start, e == std::string::npos ? std::string::npos : e - start);
        return l.size() > 400 ? l.substr(0, 400) + "..." : l;
    };
    size_t col = i - start;
    auto cut = [&](std::string l) { return col > 60 ? "..." + l.substr(std::min(col - 60, l.size())) : l; };
    return "line " + std::to_string(line) + " col " + std::to_string(col) + "\n  A: " + cut(lineAt(a)) + "\n  B: " + cut(lineAt(b));
}

int32_t Vtordisp(std::mt19937 &g, int round) { return round % 4 == 3 ? 0x20 + 4 * static_cast<int32_t>(g() % 8) : 0; }

} // namespace

// 0xbcce40 (__thiscall, ret 4): the whole parser (flag 1, and flags with other bits) and the parser as a base (flag 0, the
// virtual bases' words then left as the caller had them). Compared: the result and the parser Form of the whole object with the
// containers' head pointers blanked and their head nodes compared by their words.
DIFF_TEST(EffectsParser_Construct, 0xbcce40)
{
    Allocators allocators;
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xbcce40);
    std::mt19937 g(0xbcce40);
    const size_t kHeads[] = {0x1d4, 0x1dc, 0x1e4, 0x1ec, 0x278, 0x280};
    for (int round = 0; round < 40; ++round) {
        const uint32_t flag = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() | 1u);
        alignas(16) uint8_t a[cTSEffectsParser::kSize], b[cTSEffectsParser::kSize];
        Junk(g, a, sizeof(a));
        if (!flag) {
            const uint32_t vb = P(GameAddress<void>(cTSEffectsParser::kVbTable));
            const uint32_t face2 = P(GameAddress<void>(cTSEffectsParser::kFace2VbTable));
            const uint32_t faceE = P(GameAddress<void>(cTSEffectsParser::kEffectsFaceVbTable));
            std::memcpy(a + 8, &vb, 4);
            std::memcpy(a + 0x2b0, &face2, 4);
            std::memcpy(a + 0x2bc, &faceE, 4);
        }
        std::memcpy(b, a, sizeof(a));
        void *ra = orig(a, flag);
        // Ours: the compiler's constructor (the hidden most-derived flag its argument, as the original's).
        void *rb = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(const_cast<uint8_t *>(&AN_cTSEffectsParser_Constructor))(b, flag);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("round %d: returned %p / %p, expected this", round, ra, rb);
        std::string heads[2];
        std::vector<uint8_t> forms[2];
        uint8_t *objects[2] = {a, b};
        for (int side = 0; side < 2; ++side) {
            std::vector<uint8_t> copy(objects[side], objects[side] + cTSEffectsParser::kSize);
            for (size_t off : kHeads) {
                const uint32_t head = parserform::Word(copy.data(), off);
                const uint8_t *h = parserform::Ptr(head);
                heads[side] += " head" + Hex(static_cast<uint32_t>(off)) + ":";
                for (int w = 0; w < 4; ++w) {
                    const uint32_t word = parserform::Word(h, 4 * w);
                    heads[side] += " " + (word == head ? std::string("self") : Hex(w == 3 ? (word & 0xffff) : word));
                }
                heads[side] += " msize " + std::to_string(_msize(const_cast<uint8_t *>(h)));
                std::memset(copy.data() + off, 0, 4);
            }
            // The vtable and virtual base table words differ by design (the original's in the image, ours in our tables):
            // each side's checked against its own, then blanked.
            struct Word { size_t off; uint32_t table; };
            const Word words[] = {
                {0x000, cTSEffectsParser::kVTable},       {0x2a4, cTSEffectsParser::kUnknownVTable},
                {0x2ac, cTSEffectsParser::kParserVTable}, {0x2b8, cTSEffectsParser::kEffectsVTable},
                {0x008, cTSEffectsParser::kVbTable},      {0x2b0, cTSEffectsParser::kFace2VbTable},
                {0x2bc, cTSEffectsParser::kEffectsFaceVbTable},
            };
            for (const Word &w : words) {
                // Flag 0 leaves the virtual base table words as the caller had them (the image's on both sides).
                const bool vbWord = w.off == 0x008 || w.off == 0x2b0 || w.off == 0x2bc;
                const uint32_t word = parserform::Word(copy.data(), w.off);
                const bool imageWord = side == 0 || (!flag && vbWord);
                const bool ok = imageWord ? word == P(GameAddress<void>(w.table)) : vtpair::IsTableOf(word, vtpair::Side::Ours, w.table);
                if (!ok)
                    ctx.Fail("round %d (flag %08x): side %d word %03zx is %08x, not %s table for %x", round, flag, side, w.off, word,
                             imageWord ? "the image's" : "our", w.table);
                std::memset(copy.data() + w.off, 0, 4);
            }
            forms[side] = parserform::ParserForm(copy.data(), copy.size(), true);
        }
        if (forms[0] != forms[1]) ctx.Fail("round %d (flag %08x): the objects differ from byte %ld", round, flag, parserform::FirstDiff(forms[0], forms[1]));
        if (heads[0] != heads[1]) ctx.Fail("round %d (flag %08x): the heads differ:\n%s\n%s", round, flag, heads[0].c_str(), heads[1].c_str());
        const auto *oa = reinterpret_cast<const cTSEffectsParser *>(a);
        if (heads[0].find("self self") == std::string::npos || oa->mEffect.mVariant != 1 || oa->mEffect.mFlags != 0 || Raw(oa->mManager) != nullptr)
            ctx.Fail("round %d: the original's object does not have the layout's fields (%s)", round, heads[0].c_str());
        for (uint8_t *object : objects) {
            for (size_t off : kHeads) ::operator delete(const_cast<uint8_t *>(parserform::Ptr(parserform::Word(object, off))));
            parserform::TearDownParser(*reinterpret_cast<cBaseParser *>(object));
        }
    }
}

namespace {

// The members for the destructor tests: both sides' objects destroyed by the side's destructor (the base destructor, 0xafe1b0,
// stood in for on both), compared by the log (releases, the base call), the sizes of the blocks freed and whether the object
// itself was freed.
template <class Run> void RunDestroy(difftest::Context &ctx, uint32_t seed, Run run)
{
    Allocators allocators;
    shape::StandIn base(0xafe1b0u, &nGZCommandParser::AN_cBaseParser_Destructor, &BaseDestruct);
    std::mt19937 g(seed);
    for (int round = 0; round < 80; ++round) {
        const uint32_t flags = round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : g();
        const uint32_t objectSeed = g();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 og(objectSeed);
            Pop pop;
            cTSEffectsParser *o = NewObject(og, nullptr, nullptr, pop);
            gObj = reinterpret_cast<const uint8_t *>(o);
            gLog.clear();
            bool freed;
            std::string sizes;
            void *r;
            {
                difftest::FreeRecorder frees;
                r = run(side, o, flags);
                frees.Stop();
                freed = frees.Freed(o);
                sizes = FreedSizes(frees);
            }
            got[side] = gLog + "-> " + Offset(r) + " object freed " + std::to_string(freed) + " " + sizes;
            if (!freed) ::operator delete(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (flags %08x): %s", round, flags, Diff(got[0], got[1]).c_str());
    }
}

} // namespace

// 0xbcd2e0 (__thiscall, plain ret): the members destroyed in the original's order. The object is not freed.
DIFF_TEST(EffectsParser_Destruct, 0xbcd2e0)
{
    using Fn = void(__thiscall *)(void *);
    auto orig = ctx.Original<Fn>(0xbcd2e0);
    RunDestroy(ctx, 0xbcd2e0, [&](int side, cTSEffectsParser *o, uint32_t) -> void * {
        if (side == 0) orig(o);
        else reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cTSEffectsParser_Destructor))(o);
        return o;
    });
}

// Primary slot 0 (0xbcd7e0, ret 4): flags 0, 1 and others; the memory freed when bit 0 is set.
DIFF_TEST(EffectsParser_DeletingDestructor, 0xbcd7e0)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0xbcd7e0);
    RunDestroy(ctx, 0xbcd7e0, [&](int side, cTSEffectsParser *o, uint32_t flags) -> void * {
        if (side == 0) return orig(o, flags);
        return reinterpret_cast<Fn>(const_cast<void *>(OurSlot(cTSEffectsParser::kVTable, 0)))(o, flags);
    });
}

namespace {

// Runs a slot through the image's thunk (the original's) or our table's slot `ours`, on the face moved by a vtordisp (the
// thunk takes it off).
template <class R, class... A>
std::string RunFace(int side, uint32_t thunk, const void *ours, difftest::Context &ctx, cTSEffectsParser *o, uint32_t faceOffset, int32_t vtordisp,
                    A... args)
{
    using Sig = R(__fastcall *)(void *, void *, A...);
    uint8_t *faceAt = reinterpret_cast<uint8_t *>(o) + faceOffset + vtordisp;
    struct Restore { // also when a throw escapes the body
        uint8_t *at;
        alignas(4) uint8_t saved[8];
        ~Restore() { std::memcpy(at, saved, 8); }
    } restore{faceAt - 4, {}};
    std::memcpy(restore.saved, faceAt - 4, 8);
    std::memcpy(faceAt - 4, &vtordisp, 4);
    gLog.clear();
    std::string result;
    if constexpr (std::is_void_v<R>) {
        (side == 0 ? ctx.Original<Sig>(thunk) : reinterpret_cast<Sig>(const_cast<void *>(ours)))(faceAt, nullptr, args...);
        result = "-> void";
    } else {
        const R r = (side == 0 ? ctx.Original<Sig>(thunk) : reinterpret_cast<Sig>(const_cast<void *>(ours)))(faceAt, nullptr, args...);
        if constexpr (std::is_pointer_v<R>)
            result = "-> " + Hex(P(r));
        else
            result = "-> " + Hex(static_cast<uint32_t>(r) & (std::is_same_v<R, bool> ? 0xffu : 0xffffffffu));
    }
    return result;
}

} // namespace

// Slot 0 of the cIBaseParser face (thunk 0xbcf816 -> 0xbcf820, ret 4): the case flag (with junk in the argument's upper bytes),
// the base's result 0 or 1, vtordisps 0 and others. Logged: the base call (its `this`, flag, the object then), the version
// range, and the fourteen commands registered through the face (their words, names and blocks' sizes), then the registrars'
// blocks (each side's own, for real).
DIFF_TEST(EffectsParser_Initialise, 0xbcf820)
{
    Allocators allocators;
    FaceVTable face(ctx);
    face.slots[2] = reinterpret_cast<void *>(&FakeSetVersionRange);
    face.slots[4] = reinterpret_cast<void *>(&FakeRegisterCommand);
    shape::StandIn base(0xb02880u, parserbodies::Initialise(), &FaceBaseInitialise);
    shape::CodePatch ourBase(parserbodies::Initialise(), shape::CodeOf(&FaceBaseInitialise));
    std::mt19937 g(0xbcf820);
    for (int round = 0; round < 24; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const uint32_t arg = (g() & 0xffffff00u) | (round % 3 == 0 ? 0u : round % 3 == 1 ? 1u : (g() & 0xff));
        gBaseResult = round % 5 == 4 ? 0 : 1;
        Pair pair(g(), &face);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            const std::string r = RunFace<bool>(side, 0xbcf816, OurSlot(cTSEffectsParser::kParserVTable, 0), ctx, o, 0x2ac, vtordisp, arg);
            got[side] = gLog + r + "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d arg %08x base %u): %s", round, vtordisp, arg, gBaseResult, Diff(got[0], got[1]).c_str());
        if (round == 0 && got[0].find("command on") == std::string::npos) ctx.Fail("the original registered no command:\n%s", got[0].c_str());
    }
}

// Slot 9 of the cIBaseParser face (thunk 0xbcdafa -> 0xbcdb10): the base's Reset (0xaff120, stood in for), the set emptied, the
// counted list told to let go (slot 4, 1), released (slot 2) and emptied, the pointer vector and the string emptied, the counted
// pointer at +0x1b8 nulled then released, the word at +0x276 zeroed and the map cleared.
DIFF_TEST(EffectsParser_Reset, 0xbcdb10)
{
    Allocators allocators;
    shape::StandIn base(0xaff120u, parserbodies::Reset(), &FaceBaseReset);
    shape::CodePatch ourBase(parserbodies::Reset(), shape::CodeOf(&FaceBaseReset));
    std::mt19937 g(0xbcdb10);
    for (int round = 0; round < 120; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            difftest::FreeRecorder frees;
            const void *storage[3] = {o->mTestEffectStarts.data(), o->mEffectName.mString.data(), RefsOf(o->mTestEffects).mFirst};
            const std::string r = RunFace<void>(side, 0xbcdafa, OurSlot(cTSEffectsParser::kParserVTable, 9), ctx, o, 0x2ac, vtordisp);
            frees.Stop();
            const void *after[3] = {o->mTestEffectStarts.data(), o->mEffectName.mString.data(), RefsOf(o->mTestEffects).mFirst};
            got[side] = gLog + r + "\n" + FreedSizes(frees) + "\n" + Describe(o);
            for (int i = 0; i < 3; ++i) got[side] += storage[i] == after[i] ? " same" : " moved";
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d): %s", round, vtordisp, Diff(got[0], got[1]).c_str());
    }
}

// Slot 0 of the cIGZUnknown face (thunk 0xbd199c, body 0xbd19b0 inside it, ret 8): the interface id of the effects face (the face
// handed out and added through the unknown face's slot 1), others (cBaseParser's QueryInterface, stood in for, called with the
// argument), and a null out pointer.
DIFF_TEST(EffectsParser_QueryInterface, 0xbd199c)
{
    Allocators allocators;
    UnknownVTable unknown(ctx);
    struct Hooks {
        static uint32_t __fastcall AddRef(void *face, void *)
        {
            gLog += "addref on " + Offset(face) + "\n";
            return 1;
        }
    };
    unknown.slots[1] = reinterpret_cast<void *>(&Hooks::AddRef);
    shape::StandIn base(0xb05940u, parserbodies::QueryInterface(), &FaceBaseQueryInterface);
    shape::CodePatch ourBase(parserbodies::QueryInterface(), shape::CodeOf(&FaceBaseQueryInterface));
    std::mt19937 g(0xbd199c);
    static const uint32_t kIds[] = {cTSEffectsParser::kEffectsIID, cTSEffectsParser::kEffectsIID, 1u, 0x95035f4u, 0u, 0x6956babdu, 0x6956babbu};
    for (int round = 0; round < 100; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        const uint32_t iid = round < 14 ? kIds[round % 7] : round % 2 ? cTSEffectsParser::kEffectsIID : g();
        const bool nullOut = round % 5 == 4;
        gBaseResult = g() & 1;
        Pair pair(g(), nullptr, &unknown);
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            void *out = reinterpret_cast<void *>(0x12345678);
            const std::string r = RunFace<bool>(side, 0xbd199c, OurSlot(cTSEffectsParser::kUnknownVTable, 0), ctx, o, 0x2a4, vtordisp, iid,
                                          nullOut ? nullptr : &out);
            got[side] = gLog + r + " out " + (nullOut ? std::string("-") : out == reinterpret_cast<void *>(0x12345678) ? "untouched" : Offset(out)) + "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1])
            ctx.Fail("round %d (vtordisp %d iid %x null %d base %u): %s", round, vtordisp, iid, nullOut, gBaseResult, Diff(got[0], got[1]).c_str());
    }
}

namespace {

// The setter tests: the argument none, the pointer already held, or a new fake.
void RunSetter(difftest::Context &ctx, uint32_t thunk, uint32_t seed, int which)
{
    Allocators allocators;
    std::mt19937 g(seed);
    for (int round = 0; round < 120; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        const int pick = round % 3;
        gPool.push_back({gObjVt, 0x100u + static_cast<uint32_t>(round)});
        void *fresh = &gPool.back();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            void *held[] = {Raw(o->mManager), Raw(o->mDescriptions), Raw(o->mResourceManager), Raw(o->mTargetSegment)};
            void *arg = pick == 0 ? nullptr : pick == 1 ? held[which] : fresh;
            const std::string r = RunFace<void>(side, thunk, OurSlot(cTSEffectsParser::kEffectsVTable, which), ctx, o, 0x2b8, vtordisp, arg);
            got[side] = gLog + r + "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d pick %d): %s", round, vtordisp, pick, Diff(got[0], got[1]).c_str());
    }
}

} // namespace

// Slots 0..3 of the cITSEffectsParser face (thunks 0xbd1d9d, 0xbd1d3c, 0xbd1dfa, 0xbd1e45 -> 0xbd1db0, 0xbd1d50, 0xbd1e10, 0xbd1e50):
// the counted pointer replaced (the new one counted when different and not null, the old released); slot 0 also clears the byte at
// +0x1d0.
DIFF_TEST(EffectsParser_SetPointer1ac, 0xbd1db0) { RunSetter(ctx, 0xbd1d9d, 0xbd1db0, 0); }
DIFF_TEST(EffectsParser_SetPointer1b0, 0xbd1d50) { RunSetter(ctx, 0xbd1d3c, 0xbd1d50, 1); }
DIFF_TEST(EffectsParser_SetPointer1b4, 0xbd1e10) { RunSetter(ctx, 0xbd1dfa, 0xbd1e10, 2); }
DIFF_TEST(EffectsParser_SetPointer1bc, 0xbd1e50) { RunSetter(ctx, 0xbd1e45, 0xbd1e50, 3); }

// Slot 4 (0xbd1d85, ret 4: thunk and body in one): the byte at +0x1d0 stored.
DIFF_TEST(EffectsParser_SetFlag1d0, 0xbd1d85)
{
    Allocators allocators;
    std::mt19937 g(0xbd1d85);
    for (int round = 0; round < 60; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        const uint32_t arg = (g() & 0xffffff00u) | (round % 4 == 0 ? 0u : round % 4 == 1 ? 1u : (g() & 0xff));
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            const std::string r = RunFace<void>(side, 0xbd1d85, OurSlot(cTSEffectsParser::kEffectsVTable, 4), ctx, o, 0x2b8, vtordisp, static_cast<uint8_t>(arg));
            got[side] = gLog + r + "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d arg %02x): %s", round, vtordisp, arg & 0xff, Diff(got[0], got[1]).c_str());
    }
}

// Slot 5 (thunk 0xbcdc67 -> 0xbcdc70, ret 8): the text registered for the lower-cased "name:number" key. Names in mixed case,
// numbers negative, zero and positive; keys present and not. Compared: the result as the text (the pointer is a member's), the
// blocks freed and the object.
DIFF_TEST(EffectsParser_Lookup, 0xbcdc70)
{
    Allocators allocators;
    std::mt19937 g(0xbcdc70);
    static const char *const kNames[] = {"Fire", "FIRE", "water", "zeta", "A", "", "fire", "a", "ThisNameIsLongerThanSixteenCharacters"};
    static const int32_t kNumbers[] = {0, 1, 2, 5, -1, 100, INT32_MIN};
    for (int round = 0; round < 200; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        const char *name = kNames[g() % 9];
        const int32_t number = kNumbers[g() % 7];
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            difftest::FreeRecorder frees;
            const char *text = nullptr;
            {
                // The result pointer is read through the same call; shown as the text it points at.
                using Sig = const char *(__fastcall *)(void *, void *, const char *, int32_t);
                uint8_t *faceAt = reinterpret_cast<uint8_t *>(o) + 0x2b8 + vtordisp;
                alignas(4) uint8_t saved[8];
                std::memcpy(saved, faceAt - 4, 8);
                std::memcpy(faceAt - 4, &vtordisp, 4);
                const Sig fn = side == 0 ? ctx.Original<Sig>(0xbcdc67) : reinterpret_cast<Sig>(const_cast<void *>(OurSlot(cTSEffectsParser::kEffectsVTable, 5)));
                text = fn(faceAt, nullptr, name, number);
                std::memcpy(faceAt - 4, saved, 8);
            }
            frees.Stop();
            std::string shown = text ? "text:" + std::string(text) : "null";
            bool member = false;
            for (const auto &kv : o->mLocations) member |= kv.second.c_str() == text;
            got[side] = shown + (member ? " (a member)" : " (not a member)") + "\n" + FreedSizes(frees) + "\n" + Describe(o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d, \"%s\":%d): %s", round, vtordisp, name, number, Diff(got[0], got[1]).c_str());
        if (round == 0) {
            // The keys exist in the maps often enough for the lookups to find something in the first rounds.
        }
    }
}

// Slot 6 (thunk 0xbd1f03 -> 0xbd1f10): each counted object's slot 3 called with the value at the same index.
DIFF_TEST(EffectsParser_Apply, 0xbd1f10)
{
    Allocators allocators;
    std::mt19937 g(0xbd1f10);
    bool sawCall = false;
    for (int round = 0; round < 120; ++round) {
        const int32_t vtordisp = Vtordisp(g, round);
        Pair pair(g());
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            cTSEffectsParser *o = pair.o[side];
            gObj = reinterpret_cast<const uint8_t *>(o);
            const std::string r = RunFace<void>(side, 0xbd1f03, OurSlot(cTSEffectsParser::kEffectsVTable, 6), ctx, o, 0x2b8, vtordisp);
            got[side] = gLog + r + "\n" + Describe(o);
        }
        ++ctx.cases;
        sawCall |= got[0].find("apply ") != std::string::npos;
        if (got[0] != got[1]) ctx.Fail("round %d (vtordisp %d): %s", round, vtordisp, Diff(got[0], got[1]).c_str());
    }
    if (!sawCall) ctx.Fail("no round applied anything");
}

namespace {

// ---- the faces' shifted thunks ----------------------------------------------------------------------------------------------

alignas(16) uint8_t gBuffer[0x400];
std::string gSeen;
uint32_t gResult = 0;

template <class T> uint32_t WordOf(T v)
{
    if constexpr (std::is_pointer_v<T>) return P(v);
    else return static_cast<uint32_t>(v);
}

template <class T> T Make(std::mt19937 &g)
{
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(static_cast<uintptr_t>(g()));
    else if constexpr (std::is_same_v<T, bool>) return (g() & 1) != 0;
    else return static_cast<T>(g());
}

template <class R> R Result()
{
    if constexpr (std::is_void_v<R>) return;
    else if constexpr (std::is_pointer_v<R>) return reinterpret_cast<R>(static_cast<uintptr_t>(gResult));
    else if constexpr (std::is_same_v<R, bool>) return (gResult & 1) != 0;
    else return static_cast<R>(gResult);
}

template <auto Adapter> struct Recorder;
template <class R, class... Args, R(__fastcall *Adapter)(void *, void *, Args...)> struct Recorder<Adapter> {
    static R __fastcall Call(void *self, void *, Args... args)
    {
        gSeen = "this " + Hex(P(self) - P(gBuffer));
        ((gSeen += " " + Hex(WordOf(args))), ...);
        return Result<R>();
    }
};

const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

template <class R> std::string ResultText(R r)
{
    if constexpr (std::is_same_v<R, float>) {
        uint32_t bits;
        std::memcpy(&bits, &r, 4);
        return "f" + Hex(bits);
    } else return Hex(WordOf(r));
}

const int32_t kFixedVtordisps[] = {0, 4, 8, 0x10, -8, -0x14, 0x1b8, -0x100};
int32_t ThunkVtordisp(std::mt19937 &g, int i) { return i < 8 ? kFixedVtordisps[i] : static_cast<int32_t>(g() % 129) * 4 - 0x100; }

uint32_t ImageBase() { return P(GameAddress<void>(0)); }

// The image's face table (cIGZUnknown or cIBaseParser) and slot holding the image's thunk `thunk`.
bool SlotOf(uint32_t thunk, uint32_t &table, size_t &slot)
{
    const struct {
        uint32_t rva;
        size_t count;
    } faces[] = {{cTSEffectsParser::kUnknownVTable, 3}, {cTSEffectsParser::kParserVTable, 51}};
    for (const auto &f : faces)
        for (size_t i = 0; i < f.count; ++i)
            if (GameAddress<uint32_t>(f.rva)[i] - ImageBase() == thunk) {
                table = f.rva;
                slot = i;
                return true;
            }
    return false;
}

// cBaseParser's table whose slot holds the body that a shifted thunk of the face table `table` reaches.
uint32_t BodyTable(uint32_t table)
{
    return table == cTSEffectsParser::kUnknownVTable ? cp::cBaseParser::kUnknownVTable : cp::cBaseParser::kParserVTable;
}

// A thunk of the image `sub ecx, [ecx-4]; sub ecx, 0xf4; jmp body` whose body is one of cBaseParser's (hooked to its adapter
// `Sig`), against our table's slot (the compiler's thunk, reaching our cBaseParser body: the one BodyTable's slot reaches), both
// called on a face with a vtordisp, the body stood in for on both sides. The image's thunk is no hook point (every live parser
// has our tables).
template <auto Sig> struct Check;
template <class R, class... Args, R(__fastcall *Sig)(void *, void *, Args...)> struct Check<Sig> {
    static void Run(difftest::Context &ctx, uint32_t thunk, const char *name, std::mt19937 &g)
    {
        using Fn = R(__fastcall *)(void *, void *, Args...);
        const uint8_t *code = ctx.image.At<uint8_t>(thunk);
        static const uint8_t kPrefix[] = {0x2b, 0x49, 0xfc, 0x81, 0xe9, 0xf4, 0x00, 0x00, 0x00, 0xe9};
        if (std::memcmp(code, kPrefix, sizeof(kPrefix)) != 0) {
            ctx.Fail("%s %x: not a shifted vtordisp thunk", name, thunk);
            return;
        }
        int32_t rel;
        std::memcpy(&rel, code + 10, 4);
        const uint32_t body = thunk + 14 + rel;
        uint32_t table = 0;
        size_t slot = 0;
        if (!SlotOf(thunk, table, slot)) {
            ctx.Fail("%s %x: in no face table", name, thunk);
            return;
        }
        const HookSpec *bodyHook = HookAt(body);
        if (!bodyHook || bodyHook->replacement != reinterpret_cast<void *>(Sig)) {
            ctx.Fail("%s %x: the body %x is not hooked to this adapter", name, thunk, body);
            return;
        }
        ++ctx.cases;
        if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
        const void *ours = OurSlot(table, slot);
        const uint8_t *ourBody = Follow(OurSlot(BodyTable(table), slot));
        if (Follow(ours) != ourBody || InImage(P(ourBody))) {
            ctx.Fail("%s slot %zu: our thunk reaches %p, not our body %p", name, slot, static_cast<const void *>(Follow(ours)),
                     static_cast<const void *>(ourBody));
            return;
        }
        shape::StandIn stand(body, const_cast<uint8_t *>(ourBody), &Recorder<Sig>::Call);
        for (int i = 0; i < 24; ++i) {
            const int32_t d = ThunkVtordisp(g, i);
            uint8_t *face = gBuffer + 0x200;
            std::memcpy(face - 4, &d, 4);
            const std::tuple<Args...> args{Make<Args>(g)...};
            gResult = g();
            std::string got[2];
            for (int side = 0; side < 2; ++side) {
                gSeen = "not reached";
                const Fn fn = side == 0 ? ctx.Original<Fn>(thunk) : reinterpret_cast<Fn>(const_cast<void *>(ours));
                if constexpr (std::is_void_v<R>) {
                    std::apply([&](Args... a) { fn(face, nullptr, a...); }, args);
                    got[side] = gSeen;
                } else {
                    const R r = std::apply([&](Args... a) { return fn(face, nullptr, a...); }, args);
                    got[side] = gSeen + " -> " + ResultText(r);
                }
            }
            ++ctx.cases;
            if (got[0] != got[1]) ctx.Fail("%s %x vtordisp %d: %s", name, thunk, d, Diff(got[0], got[1]).c_str());
        }
    }
};

// Our table's slot is the compiler's vtordisp thunk (`sub ecx, [ecx-4]; jmp`) into our code.
bool OurVtordispThunk(const void *slot)
{
    const auto *c = static_cast<const uint8_t *>(slot);
    return c[0] == 0x2b && c[1] == 0x49 && c[2] == 0xfc && c[3] == 0xe9 && !InImage(P(Follow(c)));
}

// A `sub ecx, [ecx-4]; jmp body` thunk of the image at `table`'s `slot`: neither it nor its body hooked (only the image's tables
// reach them: both trapped), and our table's slot the compiler's thunk of the same form into our code (the body tests run it).
void CheckOwnThunk(difftest::Context &ctx, uint32_t thunk, uint32_t body, uint32_t table, size_t slot, const char *name)
{
    const uint8_t *code = ctx.image.At<uint8_t>(thunk);
    ++ctx.cases;
    if (!(code[0] == 0x2b && code[1] == 0x49 && code[2] == 0xfc && code[3] == 0xe9)) {
        ctx.Fail("%s %x: not a vtordisp thunk", name, thunk);
        return;
    }
    int32_t rel;
    std::memcpy(&rel, code + 4, 4);
    if (thunk + 8 + rel != body) ctx.Fail("%s %x: the body is %x, not %x", name, thunk, thunk + 8 + rel, body);
    if (GameAddress<uint32_t>(table)[slot] - ImageBase() != thunk) ctx.Fail("%s: the image's slot %zu is not %x", name, slot, thunk);
    if (HookAt(thunk)) ctx.Fail("%s %x: the thunk is hooked (thunks are not hook points)", name, thunk);
    if (HookAt(body)) ctx.Fail("%s %x: the body %x is hooked (only the image's tables reach it: trapped)", name, thunk, body);
    if (!OurVtordispThunk(OurSlot(table, slot))) ctx.Fail("%s: our slot %zu is not a vtordisp thunk into our code", name, slot);
}

} // namespace

// Every shifted thunk of the faces (+0x2a4: slots 1, 2; +0x2ac: all but 0, 9, 10 and the folded 11, 45; 33 shares 32's), each
// with its cBaseParser body's adapter, against our tables' slots; the own thunks (the cIGZUnknown face's slot 0, the cIBaseParser
// face's 0 and 9, the cITSEffectsParser face's 0..6: neither thunk nor body hooked, ours the compiler's); the cIBaseParser face's
// slot 10 (thunk 0xbd054b -> 0xbd0560, `add ecx, -0xf4; jmp 0xb03e50`); slots 11 (0xbcdc33, a no-op) and 45 (a shifted thunk
// into a folded body), called on random buffers.
DIFF_TEST(EffectsParser_FaceThunks, 0xbcdaec)
{
    std::mt19937 g(0xbcdaec);
#define X(rva, adapter) Check<&cBaseParserAdapters::adapter>::Run(ctx, rva, #adapter, g);
    X(0xbcdaec, AddRef)
    X(0xbcdc17, CommandAt)
    X(0xbcdc25, HasCommand)
    X(0xbcdc4b, GetNamespacePath)
    X(0xbcdc59, HasDefinition)
    X(0xbcddaf, PopMetaBlock)
    X(0xbcf792, GetFunctions)
    X(0xbd0048, IsCaseSensitive)
    X(0xbd0056, IsInitialised)
    X(0xbd0064, GetText)
    X(0xbd0072, CommandCount)
    X(0xbd07f9, EvalBool)
    X(0xbd0807, RunLine)
    X(0xbd1691, RunFile)
    X(0xbd169f, GetLine)
    X(0xbd16ad, GetFileName)
    X(0xbd16bb, RunText)
    X(0xbd16c9, RunFiles)
    X(0xbd16d7, EvalFloat)
    X(0xbd16e5, EvalInt)
    X(0xbd16f3, EvalColorRGBA)
    X(0xbd1701, EvalColorARGB)
    X(0xbd170f, EvalColorRGB)
    X(0xbd171d, EvalVector2)
    X(0xbd172b, EvalVector3)
    X(0xbd1739, EvalVector4)
    X(0xbd1747, PopNamespace)
    X(0xbd1980, PurgeNamespace)
    X(0xbd198e, PushNamespace)
    X(0xbd1a10, RegisterCommand)
    X(0xbd1a1e, RegisterMetaCommand)
    X(0xbd1a2c, Release)
    X(0xbd1a3a, RestartViaReset)
    X(0xbd1dec, SetVersionRange)
    X(0xbd1e85, SetSource)
    X(0xbd1e93, SetContextState)
    X(0xbd1ea1, SetOutput)
    X(0xbd1eaf, SetHandler)
    X(0xbd1ebd, RunExpandedText)
    X(0xbd1ecb, Shutdown)
    X(0xbd1ed9, GetSource)
    X(0xbd1ee7, PushOpenBlock)
    X(0xbd1ef5, PushMetaBlock)
    X(0xbd1f46, ExpandVariables)
    X(0xbd1f54, UnregisterCommandObject)
    X(0xbd1f62, UnregisterCommand)
    X(0xbd1f70, FindVariable)
#undef X
    CheckOwnThunk(ctx, 0xbd199c, 0xbd19b0, cTSEffectsParser::kUnknownVTable, 0, "QueryInterface");
    CheckOwnThunk(ctx, 0xbcf816, 0xbcf820, cTSEffectsParser::kParserVTable, 0, "Initialise");
    CheckOwnThunk(ctx, 0xbcdafa, 0xbcdb10, cTSEffectsParser::kParserVTable, 9, "Reset");
    CheckOwnThunk(ctx, 0xbd1d9d, 0xbd1db0, cTSEffectsParser::kEffectsVTable, 0, "SetManager");
    CheckOwnThunk(ctx, 0xbd1d3c, 0xbd1d50, cTSEffectsParser::kEffectsVTable, 1, "SetDescriptions");
    CheckOwnThunk(ctx, 0xbd1dfa, 0xbd1e10, cTSEffectsParser::kEffectsVTable, 2, "SetResourceManager");
    CheckOwnThunk(ctx, 0xbd1e45, 0xbd1e50, cTSEffectsParser::kEffectsVTable, 3, "SetTargetSegment");
    CheckOwnThunk(ctx, 0xbcdc67, 0xbcdc70, cTSEffectsParser::kEffectsVTable, 5, "FindLocation");
    CheckOwnThunk(ctx, 0xbd1f03, 0xbd1f10, cTSEffectsParser::kEffectsVTable, 6, "Apply");
    // Slot 4 (SetFlag1d0): the image's thunk and body in one (0xbd1d85), unhooked; ours the compiler's thunk.
    {
        ++ctx.cases;
        if (GameAddress<uint32_t>(cTSEffectsParser::kEffectsVTable)[4] - ImageBase() != 0xbd1d85)
            ctx.Fail("SetFlag1d0: the image's slot 4 is not 0xbd1d85");
        if (HookAt(0xbd1d85)) ctx.Fail("SetFlag1d0 0xbd1d85: hooked (only the image's tables reach it: trapped)");
        if (!OurVtordispThunk(OurSlot(cTSEffectsParser::kEffectsVTable, 4)))
            ctx.Fail("SetFlag1d0: our slot 4 is not a vtordisp thunk into our code");
    }

    // Slot 10: the image's thunk (`sub ecx, [ecx-4]; jmp 0xbd0560`) reaches cBaseParser's ResetBlocks (0xb03e50) with the face
    // less 0xf4; our slot reaches our cBaseParser's ResetBlocks. Both called with the body stood in for.
    {
        const uint8_t *code = ctx.image.At<uint8_t>(0xbd054b);
        static const uint8_t kThunk[] = {0x2b, 0x49, 0xfc, 0xe9};
        static const uint8_t kShift[] = {0x81, 0xc1, 0x0c, 0xff, 0xff, 0xff, 0xe9};
        int32_t rel;
        std::memcpy(&rel, code + 4, 4);
        const uint32_t middle = 0xbd054b + 8 + rel;
        const uint8_t *tail = ctx.image.At<uint8_t>(middle);
        int32_t rel2;
        std::memcpy(&rel2, tail + 7, 4);
        const void *ours = OurSlot(cTSEffectsParser::kParserVTable, 10);
        const uint8_t *ourBody = Follow(OurSlot(cp::cBaseParser::kParserVTable, 10));
        ++ctx.cases;
        if (std::memcmp(code, kThunk, 4) != 0 || std::memcmp(tail, kShift, 7) != 0 || middle + 11 + rel2 != 0xb03e50u ||
            GameAddress<uint32_t>(cTSEffectsParser::kParserVTable)[10] - ImageBase() != 0xbd054b) {
            ctx.Fail("slot 10: the thunk 0xbd054b does not have the expected shape");
        } else if (HookAt(0xbd054b)) {
            ctx.Fail("slot 10: the thunk 0xbd054b is hooked (thunks are not hook points)");
        } else if (Follow(ours) != ourBody || InImage(P(ourBody))) {
            ctx.Fail("slot 10: our thunk reaches %p, not our cBaseParser ResetBlocks %p", static_cast<const void *>(Follow(ours)),
                     static_cast<const void *>(ourBody));
        } else {
            using Fn = void(__fastcall *)(void *, void *);
            shape::StandIn stand(0xb03e50u, const_cast<uint8_t *>(ourBody), &Recorder<&cBaseParserAdapters::ResetBlocks>::Call);
            for (int i = 0; i < 24; ++i) {
                const int32_t d = ThunkVtordisp(g, i);
                uint8_t *face = gBuffer + 0x200;
                std::memcpy(face - 4, &d, 4);
                std::string got[2];
                for (int side = 0; side < 2; ++side) {
                    gSeen = "not reached";
                    (side == 0 ? ctx.Original<Fn>(0xbd054b) : reinterpret_cast<Fn>(const_cast<void *>(ours)))(face, nullptr);
                    got[side] = gSeen;
                }
                ++ctx.cases;
                if (got[0] != got[1]) ctx.Fail("slot 10 vtordisp %d: %s", d, Diff(got[0], got[1]).c_str());
            }
        }
    }

    // Slots 11 and 45: the image's thunks into folded bodies (not hookable) against our table's slots: no stand-in (the folded
    // bodies are run), the buffer's words random.
    const uint32_t *image = GameAddress<uint32_t>(cTSEffectsParser::kParserVTable);
    ++ctx.cases;
    if (HookAt(0xbcdc33) || HookAt(0xbd1f7e) || image[11] - ImageBase() != 0xbcdc33 || image[45] - ImageBase() != 0xbd1f7e) {
        ctx.Fail("slots 11 / 45: hooked, or not the image's thunks");
        return;
    }
    const void *noOp = OurSlot(cTSEffectsParser::kParserVTable, 11), *version = OurSlot(cTSEffectsParser::kParserVTable, 45);
    for (int i = 0; i < 64; ++i) {
        Junk(g, gBuffer, sizeof(gBuffer));
        const int32_t d = ThunkVtordisp(g, i % 24);
        uint8_t *face = gBuffer + 0x200;
        std::memcpy(face - 4, &d, 4);
        using VersionFn = int32_t(__fastcall *)(void *, void *);
        const int32_t a = ctx.Original<VersionFn>(0xbd1f7e)(face, nullptr);
        const int32_t b = reinterpret_cast<VersionFn>(const_cast<void *>(version))(face, nullptr);
        using NoOpFn = void(__fastcall *)(void *, void *);
        std::vector<uint8_t> before(gBuffer, gBuffer + sizeof(gBuffer));
        ctx.Original<NoOpFn>(0xbcdc33)(face, nullptr);
        reinterpret_cast<NoOpFn>(const_cast<void *>(noOp))(face, nullptr);
        ++ctx.cases;
        if (a != b) ctx.Fail("slot 45 vtordisp %d: %d / %d", d, a, b);
        if (std::memcmp(before.data(), gBuffer, sizeof(gBuffer)) != 0) ctx.Fail("slot 11 wrote to the buffer");
    }
}

// A whole parser: the original's built (0xbcce40) and initialised (thunk 0xbcf816) by the image, ours by our constructor and
// Initialise, both on the real cBaseParser (the real face vtable, the commands registered for real). Compared: the command count
// (face slot 40) and HasCommand (slot 49) for the names the class registers and one it does not; each destroyed by its own
// side's deleting destructor (the original's 0xbcd7e0, ours `delete`).
DIFF_TEST(EffectsParser_Whole, 0xbcf820)
{
    Allocators allocators;
    using CountFn = uint32_t(__thiscall *)(void *);
    using HasFn = uint32_t(__thiscall *)(void *, const char *);
    std::vector<std::string> names;
    for (int i = 0; i < 14; ++i) names.push_back(*GameAddress<const char *const>(0x107d618 + 4 * i)); // the game's name table
    names.push_back("NoSuchCommand");
    for (int round = 0; round < 6; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *o = static_cast<cTSEffectsParser *>(::operator new(cTSEffectsParser::kSize));
            void *face = reinterpret_cast<uint8_t *>(o) + 0x2ac;
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xbcce40)(o, 1);
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0xbcf816)(face, round & 1);
            } else {
                ::new (o) cTSEffectsParser();
                o->Initialise(static_cast<uint8_t>(round & 1));
            }
            auto **vtable = *reinterpret_cast<void ***>(face);
            got[side] = "commands " + std::to_string(reinterpret_cast<CountFn>(vtable[40])(face));
            for (const std::string &name : names) got[side] += " " + name + "=" + std::to_string(reinterpret_cast<HasFn>(vtable[49])(face, name.c_str()) & 0xff);
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xbcd7e0)(o, 1);
            else delete o;
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s", round, Diff(got[0], got[1]).c_str());
        if (round == 0 && got[0].find("commands 0") == 0) ctx.Fail("the original's parser took no commands: %s", got[0].c_str());
    }
}

// Our tables against the image's: the virtual base tables' words are the image's; the primary table's slots 1..4 are
// cBaseParser's own on both sides (the image's its image entries, ours our cBaseParser's); the faces' slots are checked by
// EffectsParser_FaceThunks and the body tests (the slot counts by vt_pairs); and each side's whole object (the original's built
// by the image's constructor, ours by ours) dispatches through its own side's tables alike.
DIFF_TEST(EffectsParser_VTables, 0xe8db8c)
{
    struct Vb {
        const char *name;
        uint32_t image;
        size_t count;
    };
    for (const Vb &t : {Vb{"cBaseParser part's vbtable", cTSEffectsParser::kVbTable, 4},
                        Vb{"cIBaseParser face's vbtable", cTSEffectsParser::kFace2VbTable, 2},
                        Vb{"cITSEffectsParser face's vbtable", cTSEffectsParser::kEffectsFaceVbTable, 3}}) {
        ++ctx.cases;
        const void *ours = vtpair::OurTable(t.image);
        if (!ours) ctx.Fail("%s: no pair registered", t.name);
        else if (std::memcmp(GameAddress<int32_t>(t.image), ours, 4 * t.count) != 0) ctx.Fail("the %s differs from the image's", t.name);
    }
    {
        const uint32_t *image = GameAddress<uint32_t>(cTSEffectsParser::kVTable);
        const uint32_t *imageBase = GameAddress<uint32_t>(cp::cBaseParser::kVTable);
        void **ours = vtpair::OurTable(cTSEffectsParser::kVTable), **oursBase = vtpair::OurTable(cp::cBaseParser::kVTable);
        for (size_t i = 1; i <= 4; ++i) {
            ++ctx.cases;
            if (image[i] != imageBase[i]) ctx.Fail("primary slot %zu: the image's is not cBaseParser's", i);
            if (ours[i] != oursBase[i]) ctx.Fail("primary slot %zu: ours is not our cBaseParser's", i);
        }
    }

    // Dispatch on whole objects (the original's built by the image, ours by our constructor), both initialised.
    Allocators allocators;
    using Fn0 = uint32_t(__thiscall *)(void *);
    using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
    using Fn2 = uint32_t(__thiscall *)(void *, const char *, int32_t);
    for (int round = 0; round < 4; ++round) {
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *o = static_cast<cTSEffectsParser *>(::operator new(cTSEffectsParser::kSize));
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xbcce40)(o, 1);
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0xbcf816)(reinterpret_cast<uint8_t *>(o) + 0x2ac, round & 1);
            } else {
                ::new (o) cTSEffectsParser();
                o->Initialise(static_cast<uint8_t>(round & 1));
            }
            uint8_t *unknown = reinterpret_cast<uint8_t *>(o) + 0x2a4, *parser = reinterpret_cast<uint8_t *>(o) + 0x2ac;
            uint8_t *effects = reinterpret_cast<uint8_t *>(o) + 0x2b8;
            auto **uv = *reinterpret_cast<void ***>(unknown);
            auto **pv = *reinterpret_cast<void ***>(parser);
            auto **ev = *reinterpret_cast<void ***>(effects);
            std::string &s = got[side];
            auto word = [&](uint32_t v) { s += " " + Hex(v); };
            word(reinterpret_cast<Fn0>(pv[40])(parser));            // CommandCount
            word(reinterpret_cast<Fn0>(pv[42])(parser) & 0xff);     // IsInitialised
            word(reinterpret_cast<Fn0>(pv[43])(parser) & 0xff);     // IsCaseSensitive
            word(reinterpret_cast<Fn0>(pv[45])(parser));            // GetVersion
            word(reinterpret_cast<Fn1>(pv[49])(parser, P("effect")) & 0xff); // HasCommand
            word(reinterpret_cast<Fn0>(uv[1])(unknown));            // AddRef
            word(reinterpret_cast<Fn0>(uv[1])(unknown));
            word(reinterpret_cast<Fn0>(uv[2])(unknown));            // Release
            word(reinterpret_cast<Fn2>(ev[5])(effects, "x", 1));    // FindLocation on an empty parser: null
            reinterpret_cast<Fn1>(ev[4])(effects, 7);                // SetFlag1d0
            word(o->mTrackLocations);
            reinterpret_cast<Fn1>(ev[0])(effects, 0);                // SetManager(null): clears the flag byte
            word(o->mTrackLocations);
            reinterpret_cast<Fn0>(ev[6])(effects);                   // Apply on an empty list
            // The primary vtable's folded setter and getter (slots 2, 3).
            auto **vt = *reinterpret_cast<void ***>(o);
            for (uint32_t value : {0x1234u + round, 0u, 0xffffffffu}) {
                reinterpret_cast<Fn1>(vt[2])(o, value);
                word(reinterpret_cast<Fn0>(vt[3])(o));
                word(o->mDefinitionLevel);
            }
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xbcd7e0)(o, 1);
            else reinterpret_cast<Fn1>(vt[0])(o, 1);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s / %s", round, got[0].c_str(), got[1].c_str());
    }
}

DIFF_TEST(EffectsParser_Create, 0xbcf7a0)
{
    Allocators allocators;
    auto orig = ctx.Original<cIGZUnknown *(__cdecl *)()>(0xbcf7a0);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    for (int round = 0; round < 4; ++round) {
        cIGZUnknown *faces[2] = {orig(), cTSEffectsParser::Create()};
        ++ctx.cases;
        if (!faces[0] || !faces[1]) {
            ctx.Fail("round %d: Create returned null (%p / %p)", round, faces[0], faces[1]);
            break;
        }
        uint8_t *raw[2] = {reinterpret_cast<uint8_t *>(faces[0]) - 0x2a4, reinterpret_cast<uint8_t *>(faces[1]) - 0x2a4};
        if (_msize(raw[0]) != cTSEffectsParser::kSize || _msize(raw[1]) != cTSEffectsParser::kSize)
            ctx.Fail("round %d: block size %zu / %zu", round, _msize(raw[0]), _msize(raw[1]));
        const void *vt0 = nullptr, *vt1 = nullptr;
        std::memcpy(&vt0, faces[0], sizeof(vt0));
        std::memcpy(&vt1, faces[1], sizeof(vt1));
        if (vt0 != GameAddress<void>(cTSEffectsParser::kUnknownVTable) ||
            vt1 != vtpair::OurTable(cTSEffectsParser::kUnknownVTable))
            ctx.Fail("round %d: cIGZUnknown vtable mismatch (%p / %p)", round, vt0, vt1);
        void *eff0 = nullptr, *eff1 = nullptr;
        faces[0]->AddRef();
        faces[1]->AddRef();
        const bool q0 = faces[0]->QueryInterface(cITSEffectsParser::kIID, &eff0);
        const bool q1 = faces[1]->QueryInterface(cITSEffectsParser::kIID, &eff1);
        if (q0 != q1 || (reinterpret_cast<uint8_t *>(eff0) - raw[0]) != (reinterpret_cast<uint8_t *>(eff1) - raw[1]))
            ctx.Fail("round %d: QueryInterface mismatch (%d / %d)", round, q0, q1);
        if (eff0) faces[0]->Release();
        if (eff1) faces[1]->Release();
        ctx.Original<DeleteFn>(0xbcd7e0)(raw[0], 1);
        void **vt = nullptr;
        std::memcpy(&vt, raw[1], sizeof(vt));
        reinterpret_cast<DeleteFn>(vt[0])(raw[1], 1);
    }
}
