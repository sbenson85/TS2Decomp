// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117h, row AN-1h), part 1: the lifetime (the
// constructor, destructor, deleting destructor, factory and type id) and the cSharedChannel face slots it overrides
// (QueryInterface, Read, GetTypeName, Write, SetTarget). src/sg/cSharedChannelCubicKeys.cpp; the fixture is
// tests/cubic_keys_fixture.h (each face slot runs through the side's own copy of face 2's vtable, the image's thunk on A,
// ours on B). Read and Write throw from each of their own stream calls in turn; Write, GetTypeName and SetTarget fail
// each of their allocations in turn; Read runs in all eight x87 modes (it rounds the stream's doubles to float).
#include "anim_keys_cubic_keys_tables.h"
#include "vt_pairs.h"
#include "cubic_keys_fixture.h"

#include <windows.h>

using namespace ckfx;

namespace {

// ---- the lifetime tests' own records ----
constexpr uint32_t kStringOffsets[3] = {0x0c, 0x2c, 0x60};
std::string *StringOf(uint8_t *rz) { return reinterpret_cast<std::string *>(rz + 4); }

shape::DeleteRecorder *gDel = nullptr;
// The target's Release (through its virtual base): logged with how many frees had happened by then.
uint32_t ReleaseLogged(Obj *self, uint32_t *)
{
    Ev(0x7e1e), Ev(self->id), Ev(uint32_t(gDel ? gDel->Count() : 0));
    return uint32_t(--self->refs);
}

std::string RandomText(std::mt19937 &rng, char c)
{
    switch (rng() % 4) {
    case 0: return "";
    case 1: return std::string(1 + rng() % 14, c);
    case 2: return std::string(16 + rng() % 40, c);
    default: return std::string(0x1000 + rng() % 40, c); // the string's own big-block allocation
    }
}

// What each block freed was: 1..3 the strings' buffers, 4 the list of lists, 5 the object, 0x10 + i list i's vector,
// 0x20 + i its key block (the big-block allocation's raw block), 9 anything else.
struct Labels {
    void *strings[3] = {};
    void *outer = nullptr, *object = nullptr;
    std::vector<void *> lists, keys;
};
Labels LabelsOf(Side &sd, void *object)
{
    Labels l;
    for (int k = 0; k < 3; ++k) l.strings[k] = *reinterpret_cast<void **>(sd.obj + kStringOffsets[k] + 4 + 0);
    l.outer = sd.outer;
    l.object = object;
    for (size_t i = 0; i < sd.lists.size(); ++i) {
        l.lists.push_back(sd.lists[i]);
        const void *data = sd.keyData[i];
        const size_t bytes = sd.lists[i]->capacity() * sizeof(CubicKey);
        l.keys.push_back(data && bytes >= 0x1000 ? reinterpret_cast<void *const *>(data)[-1] : const_cast<void *>(data));
    }
    return l;
}
// Builds a side for the destructors: the fixture's object and lists, long strings, a target (or none) whose Release is
// logged, then junk where the destructor must put its own vtables and vtordisps back.
void BuildForDestruct(Side &sd, const Shape &sh, const std::string (&texts)[3], uint8_t *at)
{
    Fakes();
    F(kOldUnknown).Set(2, "", 0u, &ReleaseLogged);
    F(kTargetUnknown).Set(2, "", 0u, &ReleaseLogged);
    Build(sd, sh);
    for (int k = 0; k < 3; ++k) StringOf(sd.obj + kStringOffsets[k])->assign(texts[k]);
    for (uint32_t off : {0x00u, 0x98u, 0x9cu, 0xa0u, 0xa4u}) *reinterpret_cast<uint32_t *>(sd.obj + off) = 0x11111111u * (off / 4 % 15 + 1);
    if (at) std::memcpy(at, sd.obj, sizeof(sd.obj));
}
template <class Call> Blob RunDestruct(Side &sd, const Labels &l, Call &&call)
{
    gEv.clear();
    gDel->Begin();
    call();
    gDel->End();
    Blob b = gEv;
    b.push_back(0xe0e0e0e0);
    for (int i = 0; i < gDel->Count(); ++i) {
        const void *p = gDel->At(i).block;
        uint32_t label = 9;
        for (int k = 0; k < 3; ++k)
            if (p && p == l.strings[k]) label = 1 + k;
        if (p && p == l.outer) label = 4;
        if (p && p == l.object) label = 5;
        for (size_t j = 0; j < l.lists.size(); ++j) {
            if (p == l.lists[j]) label = 0x10 + uint32_t(j);
            if (p && p == l.keys[j]) label = 0x20 + uint32_t(j);
        }
        b.push_back(label);
        b.push_back(gDel->At(i).size);
    }
    b.push_back(gDel->Overflowed());
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    gDel->Release();
    (void)sd;
    return b;
}
// The object after a destructor: every word but the strings (their buffers are freed) and the list of lists, whose words
// are logged as null, the block built (with the offset) or other.
void AfterDestruct(const uint8_t *obj, const Side &sd, Blob &b)
{
    const auto *w = reinterpret_cast<const uint32_t *>(obj);
    for (uint32_t off = 0; off < 0xa8; off += 4) {
        bool skip = false;
        for (uint32_t s : kStringOffsets) skip |= off >= s && off < s + 0x20;
        if (skip) continue;
        if (off >= 0x8c && off < 0x98) {
            const uint32_t v = w[off / 4];
            const uint32_t o = P(sd.outer);
            b.push_back(v == 0 ? 0 : sd.outer && v >= o && v <= o + 0x1000 ? 0x1000 + (v - o) : 0xbad);
            continue;
        }
        b.push_back(w[off / 4]);
    }
}

Shape DestructShape(std::mt19937 &rng)
{
    Shape sh = RandomShape(rng, 6, 5, 6);
    const uint32_t r = rng() % 3;
    sh.target = r == 0 ? 0 : P(&F(r == 1 ? kOldTarget : kTarget));
    return sh;
}

} // namespace

DIFF_TEST(AnimKeys_CubicKeys_Construct, 0x9e2fa0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e2fa0);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e2fa0);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&nGZSceneDBAnim::AN_cSharedChannelCubicKeys_Constructor));
    constexpr uint32_t kBuf = 0x100, kAt = 0x20;
    unsigned hits[3] = {};
    for (int t = 0; t < 600; ++t) {
        alignas(16) uint8_t a[kBuf], b[kBuf];
        const uint32_t seed = rng();
        std::mt19937 fa(seed), fb(seed);
        for (uint8_t &x : a) x = uint8_t(fa());
        for (uint8_t &x : b) x = uint8_t(fb());
        const uint32_t flag = t % 3 == 0 ? 0 : t % 3 == 1 ? 1 : (rng() % 2 ? rng() | 1 : (rng() | 2) & ~1u);
        // flag 0: the virtual-base pointer is the most-derived constructor's (a copy of the table at another address,
        // so a constructor that stores the image's table, or reads the image's words, shows)
        static const int32_t kTableCopy[3] = {-4, 0xa0, 0x98};
        static const int32_t kOtherTable[3] = {-4, 0x9c, 0x94}; // faces placed elsewhere
        // (kOtherTable: the faces 4 bytes lower; the canaries around the object show any stray write)
        const void *vb = flag ? ctx.image.At(Object::kVbTable) : t % 6 == 0 ? kTableCopy : kOtherTable;
        *reinterpret_cast<const void **>(a + kAt + 4) = vb;
        *reinterpret_cast<const void **>(b + kAt + 4) = vb;
        void *ra = orig(a + kAt, flag);
        void *rb = ours(b + kAt, flag);
        cubic_keys_tables::MapTables(b + kAt); // our compiler's tables (and vbtable, with flag 1), as the image's
        ++ctx.cases;
        ++hits[flag == 0 ? 0 : flag & 1 ? 1 : 2];
        if (ra != a + kAt || rb != b + kAt) ctx.Fail("Construct: return value");
        if (const size_t first = vtpair::FirstDiffBytes(a, b, kBuf); first != kBuf) {
            ctx.Fail("Construct: flag %#x: buffers differ first at object +0x%x", flag, int(first) - int(kAt));
        }
    }
    static const char *const kNames[] = {"flag 0", "odd flag", "even flag"};
    CheckPaths(ctx, "Construct", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_Destruct, 0x9e3050)
{
    Init(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc0e3050);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x9e3050);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(Addr(&Face::Destruct));
    static const char *const kNames[] = {"no lists", "lists", "a big key block", "target", "no target", "long string"};
    unsigned hits[6] = {};
    for (int t = 0; t < 500; ++t) {
        const Shape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('a' + k));
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            Side &sd = gSides[s];
            BuildForDestruct(sd, sh, texts, nullptr);
            const Labels l = LabelsOf(sd, nullptr);
            r[s] = RunDestruct(sd, l, [&] { (s ? ours : orig)(sd.obj); });
            if (s) cubic_keys_tables::MapTables(sd.obj); // our base destructor's tables, as the image's
            AfterDestruct(sd.obj, sd, r[s]);
            r[s].push_back(*reinterpret_cast<void *const *>(sd.obj) == ctx.image.At(0xe623e4));
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Destruct", uint32_t(t));
        ++hits[sh.lists.empty() ? 0 : 1];
        for (const ListShape &ls : sh.lists)
            if (ls.cap * 16 >= 0x1000) {
                ++hits[2];
                break;
            }
        ++hits[sh.target ? 3 : 4];
        if (texts[0].size() > 15 || texts[1].size() > 15 || texts[2].size() > 15) ++hits[5];
    }
    gDel = nullptr;
    CheckPaths(ctx, "Destruct", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_DeletingDestructor, 0x9e31a0)
{
    Init(ctx);
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0xc0e31a0);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e31a0);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&Face::DeletingDestructor));
    static const char *const kNames[] = {"kept", "freed"};
    unsigned hits[2] = {};
    for (int t = 0; t < 400; ++t) {
        const Shape sh = DestructShape(rng);
        std::string texts[3];
        for (int k = 0; k < 3; ++k) texts[k] = RandomText(rng, char('k' + k));
        const uint32_t flags = t % 4 == 0 ? 0 : t % 4 == 1 ? 1 : rng() % 2 ? rng() | 1 : rng() & ~1u;
        Blob r[2];
        for (int s = 0; s < 2; ++s) {
            Side &sd = gSides[s];
            auto *block = static_cast<uint8_t *>(::operator new(sizeof(sd.obj)));
            BuildForDestruct(sd, sh, texts, block);
            const Labels l = LabelsOf(sd, block);
            void *ret = nullptr;
            Blob after;
            r[s] = RunDestruct(sd, l, [&] {
                ret = (s ? ours : orig)(block, flags);
                if (s && !(flags & 1)) cubic_keys_tables::MapTables(block); // our base destructor's tables
                if (!(flags & 1)) AfterDestruct(block, sd, after); // (a freed block is still readable: the recorder defers it)
            });
            r[s].insert(r[s].end(), after.begin(), after.end());
            r[s].push_back(ret == block);
            if (!(flags & 1)) ::operator delete(block);
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "DeletingDestructor", uint32_t(t));
        ++hits[flags & 1];
    }
    gDel = nullptr;
    CheckPaths(ctx, "DeletingDestructor", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_Create, 0x9e3da0)
{
    Init(ctx);
    NewPatch patch;
    auto orig = ctx.Original<void *(__cdecl *)()>(0x9e3da0);
    auto ours = reinterpret_cast<void *(__cdecl *)()>(&Object::Create);
    auto del = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e31a0);
    static const char *const kNames[] = {"made", "the allocation fails"};
    unsigned hits[2] = {};
    for (int t = 0; t < 120; ++t) {
        gFailAt = t % 3 == 0 ? 1 : 0;
        Blob r[2];
        uint8_t *objs[2] = {};
        for (int s = 0; s < 2; ++s) {
            ResetAll();
            Rewind();
            void *face = nullptr;
            uint32_t thrown = 0;
            long long blocks = 0;
            {
                difftest::AllocationCounter count;
                gArmed = true;
                try {
                    face = (s ? ours : orig)();
                } catch (const std::bad_alloc &) {
                    thrown = 1;
                }
                gArmed = false;
                count.Stop();
                blocks = count.Blocks();
            }
            r[s] = gEv;
            r[s].push_back(thrown);
            r[s].push_back(uint32_t(blocks));
            if (face) {
                uint8_t *o = static_cast<uint8_t *>(face) - 0x9c;
                objs[s] = o;
                if (s) cubic_keys_tables::MapTables(o); // our compiler's tables, as the image's
                r[s].push_back(*reinterpret_cast<const void *const *>(o) == ctx.image.At(Object::kVTable));
                r[s].push_back(*reinterpret_cast<const void *const *>(o + 4) == ctx.image.At(Object::kVbTable));
                r[s].push_back(*reinterpret_cast<const void *const *>(o + 0x9c) == ctx.image.At(Object::kKeysVTable));
                r[s].push_back(*reinterpret_cast<const void *const *>(o + 0xa4) == ctx.image.At(Object::kFaceVTable));
                for (uint32_t off = 0x4c; off < 0x60; off += 4) r[s].push_back(*reinterpret_cast<uint32_t *>(o + off));
                // the time, the flag bytes (the two after them are the heap's), the empty list of lists, the vtordisps
                r[s].push_back(*reinterpret_cast<uint32_t *>(o + 0x84));
                r[s].push_back(*reinterpret_cast<uint32_t *>(o + 0x88) & 0xffff);
                for (uint32_t off : {0x8cu, 0x90u, 0x94u, 0x98u, 0xa0u}) r[s].push_back(*reinterpret_cast<uint32_t *>(o + off));
            } else {
                r[s].push_back(0xface0000);
            }
        }
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Create", uint32_t(t));
        for (uint8_t *o : objs)
            if (o) del(o, 1);
        ++hits[gFailAt == 1];
    }
    gFailAt = 0;
    CheckPaths(ctx, "Create", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_TypeId, 0x9e3e10)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)()>(0x9e3e10);
    for (int t = 0; t < 4; ++t) {
        ++ctx.cases;
        const uint32_t a = orig(), b = nGZSceneDBAnim::CubicKeysTypeId();
        if (a != b) ctx.Fail("TypeId: %#x, ours %#x", a, b);
    }
}

DIFF_TEST(AnimKeys_CubicKeys_QueryInterface, 0x9e4ee0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4ee0);
    static const uint32_t kIids[] = {0x7d35d70a, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x7d35d70b, 0, 0x5d35d710};
    static const char *const kNames[] = {"no ppv", "its own iid", "cSharedChannel's iids", "unknown iid"};
    unsigned hits[4] = {};
    for (int t = 0; t < 800; ++t) {
        Shape sh = RandomShape(rng, 2, 2);
        const uint32_t iid = rng() % 4 == 0 ? rng() : kIids[rng() % 8];
        const bool none = rng() % 6 == 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[0] = side ? Addr(&Face::QueryInterface) : gImgKeys[0]; },
                           [&](Side &sd, Blob &out) {
                               uint32_t word = 0x5e5e5e5e;
                               gWatch = none ? nullptr : &word;
                               const uint32_t ret = Slot<uint32_t(__thiscall *)(void *, uint32_t, void *)>(sd.Face2(), 0)(
                                   sd.Face2(), iid, none ? nullptr : &word);
                               gWatch = nullptr;
                               out.push_back(ret & 0xff);
                               out.push_back(NormOut(word));
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "QueryInterface", uint32_t(t));
        if (none) ++hits[0];
        else if (iid == 0x7d35d70a) ++hits[1];
        else if (iid == 1 || iid == 0x5b0aaa74 || iid == 0xbb11a53e || iid == 0xfb01a840) ++hits[2];
        else ++hits[3];
    }
    CheckPaths(ctx, "QueryInterface", kNames, hits);
}

namespace {
// A double the stream hands back for a key field: exact floats, doubles between floats (the store rounds them), values
// past the float range, tiny ones, NaNs, infinities.
double RandomStreamDouble(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return std::numeric_limits<double>::quiet_NaN();
    case 1: return rng() % 2 ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
    case 2: return (rng() % 2 ? 1 : -1) * 3.5e38 * (1.0 + double(rng() % 100) / 50.0);
    case 3: return (rng() % 2 ? 1 : -1) * 1.0e-42 * double(1 + rng() % 1000);
    case 4: return -0.0;
    case 5:
    case 6: return double(int(rng() % 4001) - 2000) / 16.0;
    default: return (double(int(rng())) / 3.0) / double(1 + rng() % 1000);
    }
}
} // namespace

DIFF_TEST(AnimKeys_CubicKeys_Read, 0x9e4f60)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4f60);
    static const char *const kNames[] = {"no target", "target, no keys", "keys", "short record (no second flag)",
                                         "record count 3 or more", "a name", "no name", "held", "throws in ours",
                                         "throws in a key", "throws at the base's held read"};
    unsigned hits[11] = {};
    for (int t = 0; t < 2000; ++t) {
        Shape sh = RandomShape(rng, 3, 3);
        gK.name = rng() % 4 == 0 ? 0 : P(&F(kName));
        gK.typeId = rng() % 2 ? 0x5d35d710 : rng();
        const uint32_t rc = rng() % 6;
        gK.count = rc < 2 ? rc + 1 : rc == 2 ? 3 : rc == 3 ? 2 : rc == 4 ? 4 + rng() % 4 : rng() | 0x80000000;
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gK.target = rng() % 4 == 0 ? 0 : P(&F(kTarget));
        gK.components = int32_t(rng() % 5);
        gS10.Clear(), gS4.Clear(), gS11.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng()); // cSharedChannel's words
        uint32_t calls = 9 + 1 + (gK.count >= 3);
        uint32_t keys = 0;
        if (gK.target)
            for (int32_t c = 0; c < gK.components; ++c) {
                const uint32_t n = rng() % 5 == 0 ? 0 : 1 + rng() % 4;
                gS10.Add(n);
                for (uint32_t k = 0; k < 4 * n; ++k) gS11.Add(RandomStreamDouble(rng));
                calls += 1 + 4 * n;
                keys += n;
            }
        gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2);
        gS4.Add(rng() % 3 == 0 ? rng() : rng() % 2);
        // the stream call that throws: 1 (ours's record), 10 on (the flags, the counts, the floats); cSharedChannel's
        // (3..9) are left out (its held object has no unwind in our base); 2, its held read, throws before either
        // base holds anything: only ours's record name is unwound there.
        gThrowAt = 0;
        if (rng() % 3 == 0) {
            const uint32_t pick = rng() % (calls - 8);
            gThrowAt = pick == 0 ? 1 : int(9 + pick);
        } else if (rng() % 10 == 0) {
            gThrowAt = 2;
        }
        const int mode = int(t % 8);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, mode, [] {},
                           [](Side &sd, int side) { sd.vt2[3] = side ? Addr(&Face::Read) : gImgKeys[3]; },
                           [&](Side &sd, Blob &out) {
                               const uint32_t ret =
                                   Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face2(), 3)(sd.Face2(), &gIn);
                               // (with no name the original returns what eax held)
                               out.push_back(gK.name ? ret : 0);
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Read", uint32_t(t));
        ++hits[!gK.target ? 0 : keys ? 2 : 1];
        ++hits[gK.count >= 3 ? 4 : 3];
        ++hits[gK.name ? 5 : 6];
        if (gK.held) ++hits[7];
        if (r[0][0] == 1) ++hits[8];
        if (r[0][0] == 1 && gThrowAt > int(10 + (gK.count >= 3)) && keys) ++hits[9];
        if (r[0][0] == 1 && gThrowAt == 2) ++hits[10];
    }
    gThrowAt = 0;
    CheckPaths(ctx, "Read", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_GetTypeName, 0x9e54d0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e54d0);
    static const char *const kNames[] = {"made", "the string's block fails", "the text's block fails"};
    unsigned hits[3] = {};
    for (int t = 0; t < 300; ++t) {
        Shape sh = RandomShape(rng, 2, 2);
        gFailAt = int(t % 3);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[4] = side ? Addr(&Face::GetTypeName) : gImgKeys[4]; },
                           [&](Side &sd, Blob &out) {
                               SharedChannelTypeName rec = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333};
                               auto *ret = Slot<SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *)>(
                                   sd.Face2(), 4)(sd.Face2(), &rec);
                               out.push_back(ret == &rec);
                               out.push_back(rec.typeId);
                               out.push_back(rec.count);
                               const auto *str = static_cast<const uint8_t *>(rec.name);
                               const void *vt = *reinterpret_cast<const void *const *>(str);
                               out.push_back(vtpair::IsTable(vt, 0xd9b470));
                               const auto *text = reinterpret_cast<const std::string *>(str + 4);
                               out.push_back(Hash(text->c_str()));
                               out.push_back(uint32_t(text->size()));
                               out.push_back(uint32_t(text->capacity()));
                               uint32_t refs;
                               std::memcpy(&refs, str + 0x1c, 4);
                               out.push_back(refs);
                               out.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, str)));
                               // released through its own vtable (refs 1 to 0 frees both blocks)
                               gArmed = false;
                               reinterpret_cast<uint32_t(__thiscall *)(const void *)>(
                                   (*reinterpret_cast<void *const *const *>(str))[2])(str);
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "GetTypeName", uint32_t(t));
        ++hits[t % 3];
    }
    gFailAt = 0;
    CheckPaths(ctx, "GetTypeName", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_Write, 0x9e56f0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e56f0);
    static const char *const kNames[] = {"no target", "no components", "keys", "stream throws in ours",
                                         "stream throws in a key", "allocation throws", "a label's allocation throws",
                                         "a big list", "ten or more channels (a count label past the short string)"};
    unsigned hits[9] = {};
    for (int t = 0; t < 3500; ++t) {
        const bool many = rng() % 8 == 0;
        Shape sh = RandomShape(rng, many ? 13 : 4, 3, 30);
        gK.target = rng() % 5 == 0 ? 0 : P(&F(kTarget));
        gK.components = int32_t(many ? sh.lists.size() : rng() % (sh.lists.size() + 1));
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng();
        gK.w28 = rng() % 2 ? rng() : rng() & ~0xffu;
        gK.w27 = rng() % 3 == 0 ? rng() : rng() % 2;
        gK.w53 = rng() % 3 == 0 ? rng() : rng() % 2;
        uint32_t calls = 11, keys = 0;
        bool big = false;
        if (gK.target)
            for (int32_t c = 0; c < gK.components; ++c) {
                const uint32_t n = uint32_t(sh.lists[c].keys.size());
                calls += 1 + 4 * n;
                keys += n;
                big |= n >= 256;
            }
        // the stream call that throws: 1 (ours's record), 3..9 (cSharedChannel's but its own record, 2, which our base
        // does not unwind), 10, 11 the flag bytes, then the counts and the floats. The allocation that fails: 1, 2 ours's
        // type name; 3, 4 cSharedChannel's; then the labels'.
        gThrowAt = gFailAt = 0;
        const uint32_t r4 = rng() % 4;
        if (r4 == 1) {
            const uint32_t pick = rng() % (calls - 1);
            gThrowAt = pick == 0 ? 1 : int(2 + pick);
        } else if (r4 == 2) {
            gFailAt = int(keys && rng() % 4 ? 5 + rng() % (2 * (keys + 1)) : 1 + rng() % 4);
        }
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[5] = side ? Addr(&Face::Write) : gImgKeys[5]; },
                           [&](Side &sd, Blob &out) {
                               const uint32_t ret =
                                   Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face2(), 5)(sd.Face2(), &gOut);
                               // (after keys the original returns what eax held)
                               out.push_back(!gK.target || gK.components == 0 ? ret : 0);
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "Write", uint32_t(t));
        ++hits[!gK.target ? 0 : gK.components == 0 ? 1 : 2];
        if (r[0][0] == 1) ++hits[3];
        if (r[0][0] == 1 && gThrowAt > 11 && keys) ++hits[4];
        if (r[0][0] == 2) ++hits[5];
        if (r[0][0] == 2 && gFailAt > 4) ++hits[6];
        if (big && gK.target) ++hits[7];
        if (gK.target && gK.components > 10) ++hits[8];
    }
    gThrowAt = gFailAt = 0;
    CheckPaths(ctx, "Write", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_SetTarget, 0x9e46a0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e46a0);
    static const char *const kNames[] = {"no components", "components", "negative count", "had a target",
                                         "the same target", "lists already", "an allocation fails", "the list of lists grows"};
    unsigned hits[8] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 3, 2);
        const uint32_t r3 = rng() % 4;
        sh.target = r3 == 0 ? 0 : P(&F(r3 == 1 ? kTarget : kOldTarget));
        const uint32_t rc = rng() % 8;
        gK.components = rc == 0 ? 0 : rc == 1 ? -int32_t(1 + rng() % 3) : rc == 2 ? int32_t(rng() | 0x80000000) : int32_t(1 + rng() % 6);
        const uint32_t word = rng() % 3 == 0 ? rng() % 2 : rng();
        gFailAt = rng() % 4 == 0 ? int(1 + rng() % (2 * (gK.components > 0 ? gK.components : 0) + 1)) : 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[7] = side ? Addr(&Face::SetTarget) : gImgKeys[7]; },
                           [&](Side &sd, Blob &out) {
                               Slot<void(__thiscall *)(void *, void *, uint32_t)>(sd.Face2(), 7)(sd.Face2(), &F(kTarget), word);
                               out.push_back(0x5e7);
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "SetTarget", uint32_t(t));
        ++hits[gK.components > 0 ? 1 : 0];
        if (gK.components < 0) ++hits[2];
        if (sh.target == P(&F(kOldTarget))) ++hits[3];
        if (sh.target == P(&F(kTarget))) ++hits[4];
        if (!sh.lists.empty()) ++hits[5];
        if (r[0][0] == 2) ++hits[6];
        if (gK.components > 0 && sh.lists.size() + uint32_t(gK.components) > sh.outerCap) ++hits[7];
    }
    gFailAt = 0;
    CheckPaths(ctx, "SetTarget", kNames, hits);
}
