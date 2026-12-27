// Differential tests for nGZSceneDBAnim::cSharedChannelUniformFrames (lane 261116o, row AN-1g): the constructor, destructor,
// deleting destructor and factory (src/sg/cSharedChannelUniformFrames.cpp). No floating point: the x87 precision does
// not apply to these four.
//
// Each trial builds the same object twice (sides A and B, the original on A and ours on B, from the same garbage) in a
// buffer with canaries. The destructor tests fill every container: the three strings (long, so each has a block to
// free), the target (released once through its virtual base) and the frame vector (0 to 6 frames, each released through
// its own virtual base, with spare capacity; some of them the big-block allocation). The fakes record each Release (with
// how many frees had happened by then) and a DeleteRecorder records every free (which block, which size, in which
// order); both sides' records must match the original's.
#include "anim_keys_uniform_frames_tables.h"
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "rz/cRZString.h"
#include "sg/cSharedChannelUniformFrames.h"

#include <windows.h>

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using nGZSceneDBAnim::cSharedChannelUniformFrames;

template <typename T> void *Addr(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance member pointers or function pointers only");
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

constexpr uint32_t kBuf = 0x140;
constexpr uint32_t kObj = 0x20;
constexpr uint32_t kSize = 0xa4;

// An object held through its virtual base (a frame, the target): vbptr at +4, vbtable {-4, 8}, interface at +12.
const int32_t kVObjVbt[2] = {-4, 8};
struct VObj {
    const void *vt;
    const int32_t *vbptr;
    uint32_t pad;
    const void *ivt;
    uint32_t id;
};

shape::DeleteRecorder *gDel = nullptr;
std::vector<std::pair<uint32_t, uint32_t>> gEv; // (object id, frees made so far)

uint32_t __fastcall FkBad(void *, void *)
{
    gEv.push_back({0xdead, 0});
    return 0;
}
uint32_t __fastcall FkRelease(void *self, void *)
{
    const VObj *o = reinterpret_cast<const VObj *>(static_cast<uint8_t *>(self) - 12);
    gEv.push_back({o->id, static_cast<uint32_t>(gDel ? gDel->Count() : 0)});
    return 0;
}

const void *gIVt[3] = {reinterpret_cast<const void *>(&FkBad), reinterpret_cast<const void *>(&FkBad),
                       reinterpret_cast<const void *>(&FkRelease)};
VObj gObjs[16];

void InitFakes()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (uint32_t i = 0; i < 16; ++i) gObjs[i] = {gIVt, kVObjVbt, 0, gIVt, i + 1};
    gEv.reserve(64);
}

std::string *StringOf(uint8_t *rz) { return reinterpret_cast<std::string *>(rz + 4); }

struct Side {
    alignas(16) uint8_t buf[kBuf];
    uint8_t *Obj() { return buf + kObj; }
};

constexpr uint32_t kStringOffsets[3] = {0x0c, 0x2c, 0x60};

// One trial's contents.
struct Shape {
    uint32_t seed = 0;
    std::string strings[3];
    uint32_t count = 0, cap = 0;
    int target = -1; // index into gObjs (ids 9..16 are the target's), or -1
};

Shape RandomShape(std::mt19937 &rng)
{
    Shape s;
    s.seed = rng();
    for (int k = 0; k < 3; ++k) {
        switch (rng() % 4) {
        case 0: s.strings[k] = ""; break;
        case 1: s.strings[k] = std::string(1 + rng() % 14, 'q'); break;
        case 2: s.strings[k] = std::string(16 + rng() % 40, static_cast<char>('a' + k)); break;
        default: s.strings[k] = std::string(0x1000 + rng() % 40, static_cast<char>('m' + k)); break;
        }
    }
    s.count = rng() % 7;
    s.cap = s.count + rng() % 3;
    if (rng() % 8 == 0) s.cap = 1100 + rng() % 8; // the vector's own big-block allocation
    s.target = rng() % 3 == 0 ? -1 : static_cast<int>(8 + rng() % 8);
    return s;
}

// Where the vector's buffer's blocks came from (to name them in the free record).
struct Blocks {
    void *vec = nullptr;
    uint32_t vecSize = 0;
};

// Builds the object in `obj` as the original's constructor (flag 1) leaves it, then fills the containers.
void Build(uint8_t *obj, const Shape &shape, void *(__thiscall *ctor)(void *, uint32_t), Blocks &blocks)
{
    std::mt19937 fill(shape.seed);
    for (uint32_t i = 0; i < kSize; ++i) obj[i] = static_cast<uint8_t>(fill());
    ctor(obj, 1);
    for (int k = 0; k < 3; ++k) StringOf(obj + kStringOffsets[k])->assign(shape.strings[k]);
    *reinterpret_cast<void **>(obj + 0x54) = shape.target < 0 ? nullptr : &gObjs[shape.target];
    uint32_t **words = reinterpret_cast<uint32_t **>(obj + 0x84);
    words[0] = words[1] = words[2] = nullptr;
    if (shape.cap) {
        const uint32_t bytes = shape.cap * 4;
        uint8_t *p;
        if (bytes >= 0x1000) {
            uint8_t *raw = static_cast<uint8_t *>(::operator new(bytes + 0x23));
            p = reinterpret_cast<uint8_t *>((reinterpret_cast<uintptr_t>(raw) + 0x23) & ~uintptr_t(0x1f));
            reinterpret_cast<void **>(p)[-1] = raw;
            blocks.vec = raw;
            blocks.vecSize = bytes + 0x23;
        } else {
            p = static_cast<uint8_t *>(::operator new(bytes));
            blocks.vec = p;
            blocks.vecSize = bytes;
        }
        uint32_t *e = reinterpret_cast<uint32_t *>(p);
        for (uint32_t i = 0; i < shape.count; ++i) e[i] = reinterpret_cast<uint32_t>(&gObjs[i]);
        words[0] = e;
        words[1] = e + shape.count;
        words[2] = e + shape.cap;
    }
}

struct Record {
    std::vector<std::pair<uint32_t, uint32_t>> events;
    std::vector<std::pair<uint32_t, uint32_t>> frees; // (label, size) in order
};

// Runs `call` with the free recorder on; labels: 1..3 the strings' buffers, 4 the vector's, 5 the object block, 9 other.
template <typename F> Record Run(uint8_t *obj, const Blocks &blocks, void *objBlock, F call)
{
    void *strBuf[3];
    for (int k = 0; k < 3; ++k) strBuf[k] = *reinterpret_cast<void **>(obj + kStringOffsets[k] + 4);
    gEv.clear();
    gDel->Begin();
    call();
    gDel->End();
    Record r;
    r.events = gEv;
    for (int i = 0; i < gDel->Count(); ++i) {
        const void *b = gDel->At(i).block;
        uint32_t label = 9;
        for (int k = 0; k < 3; ++k)
            if (b == strBuf[k]) label = 1 + k;
        if (b == blocks.vec) label = 4;
        if (b == objBlock) label = 5;
        r.frees.push_back({label, gDel->At(i).size});
    }
    gDel->Release();
    return r;
}

// The bytes compared after a destructor: everything but the strings' (freed) buffers.
bool SameAfterDestruct(const uint8_t *a, const uint8_t *b)
{
    return std::memcmp(a, b, 0x0c) == 0 && std::memcmp(a + 0x4c, b + 0x4c, 0x14) == 0 && std::memcmp(a + 0x80, b + 0x80, kSize - 0x80) == 0;
}

void CompareRecords(difftest::Context &ctx, const char *what, const Record &a, const Record &b)
{
    if (a.events != b.events) ctx.Fail("%s: release events differ (%zu vs ours %zu)", what, a.events.size(), b.events.size());
    if (a.frees != b.frees) ctx.Fail("%s: frees differ (%zu vs ours %zu)", what, a.frees.size(), b.frees.size());
}

} // namespace

DIFF_TEST(AnimKeys_UniformFrames_Construct, 0x9e5a60)
{
    InitFakes();
    std::mt19937 rng(0x7f01);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e5a60);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&nGZSceneDBAnim::AN_cSharedChannelUniformFrames_Constructor));
    for (int t = 0; t < 600; ++t) {
        Side a, b;
        const uint32_t seed = rng();
        std::mt19937 fa(seed), fb(seed);
        for (uint8_t &x : a.buf) x = static_cast<uint8_t>(fa());
        for (uint8_t &x : b.buf) x = static_cast<uint8_t>(fb());
        const uint32_t flag = t % 3 == 0 ? 0 : (t % 3 == 1 ? 1 : (rng() % 2 ? rng() | 1 : (rng() | 2) & ~1u)); // any nonzero: odd and even
        // flag 0: the virtual-base pointer is already set (the most-derived constructor's work)
        // (a copy of the table at another address, so a constructor that stores the image's table shows)
        static const int32_t kTableCopy[3] = {-4, 0x90, 0x98};
        static const int32_t kWordCopy[2] = {-4, -0xc};
        const void *const vb = flag == 0 ? static_cast<const void *>(kTableCopy) : ctx.image.At(cSharedChannelUniformFrames::kVbTable);
        *reinterpret_cast<const void **>(a.Obj() + 4) = vb;
        *reinterpret_cast<const void **>(b.Obj() + 4) = vb;
        if (flag == 0) {
            // the faces' words are as the most-derived constructor left them: the vtordisp-free image values
            for (Side *s : {&a, &b}) *reinterpret_cast<const void **>(s->Obj() + 0xa0) = kWordCopy;
        }
        void *ra = orig(a.Obj(), flag);
        void *rb = ours(b.Obj(), flag);
        uniform_frames_tables::MapTables(b.Obj()); // our compiler's tables (and vbtables, with flag 1), as the image's
        ++ctx.cases;
        if (ra != a.Obj() || rb != b.Obj()) ctx.Fail("Construct: return value");
        if (const size_t first = vtpair::FirstDiffBytes(a.buf, b.buf, kBuf); first != kBuf) {
            ctx.Fail("Construct: flag %u: buffers differ first at buffer offset 0x%x (object +0x%x)", flag, first,
                     static_cast<int>(first) - static_cast<int>(kObj));
        }
    }
}

DIFF_TEST(AnimKeys_UniformFrames_Destruct, 0x9e5b20)
{
    InitFakes();
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0x7f02);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x9e5b20);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(Addr(&nGZSceneDBAnim::cSharedChannelUniformFramesAdapters::Destruct));
    auto ctor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e5a60);
    for (int t = 0; t < 400; ++t) {
        const Shape shape = RandomShape(rng);
        Side a, b;
        Blocks ba, bb;
        Build(a.Obj(), shape, ctor, ba);
        Build(b.Obj(), shape, ctor, bb);
        // a derived class's destructor leaves its own vtables and vtordisps: this destructor puts its own back
        for (Side *s : {&a, &b}) {
            *reinterpret_cast<uint32_t *>(s->Obj() + 0x00) = 0x11111111;
            *reinterpret_cast<uint32_t *>(s->Obj() + 0x90) = 0x22222222;
            *reinterpret_cast<uint32_t *>(s->Obj() + 0x94) = 0x33333333;
            *reinterpret_cast<uint32_t *>(s->Obj() + 0x98) = 0x44444444;
            *reinterpret_cast<uint32_t *>(s->Obj() + 0x9c) = 0x55555555;
        }
        std::memset(a.buf, 0xA5, kObj), std::memset(b.buf, 0xA5, kObj);
        std::memset(a.buf + kObj + kSize, 0x5A, kBuf - kObj - kSize), std::memset(b.buf + kObj + kSize, 0x5A, kBuf - kObj - kSize);
        const Record ra = Run(a.Obj(), ba, nullptr, [&] { orig(a.Obj()); });
        const Record rb = Run(b.Obj(), bb, nullptr, [&] { ours(b.Obj()); });
        uniform_frames_tables::MapTables(b.Obj()); // our base destructor's tables, as the image's
        ++ctx.cases;
        CompareRecords(ctx, "Destruct", ra, rb);
        if (!SameAfterDestruct(a.Obj(), b.Obj())) ctx.Fail("Destruct: object differs");
        for (uint32_t i = 0; i < kObj; ++i)
            if (a.buf[i] != b.buf[i]) ctx.Fail("Destruct: canary before the object differs");
        for (uint32_t i = kObj + kSize; i < kBuf; ++i)
            if (a.buf[i] != b.buf[i]) ctx.Fail("Destruct: canary after the object differs");
        if (*reinterpret_cast<void *const *>(b.Obj()) != ctx.image.At(0xe623e4)) ctx.Fail("Destruct: vtable not cSharedChannel's");
    }
    gDel = nullptr;
}

DIFF_TEST(AnimKeys_UniformFrames_DeletingDestructor, 0x9e5b80)
{
    InitFakes();
    shape::DeleteRecorder deletes;
    gDel = &deletes;
    std::mt19937 rng(0x7f03);
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e5b80);
    auto ours = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Addr(&nGZSceneDBAnim::cSharedChannelUniformFramesAdapters::DeletingDestructor));
    auto ctor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e5a60);
    for (int t = 0; t < 400; ++t) {
        const Shape shape = RandomShape(rng);
        const uint32_t flags = t % 4 == 0 ? 0 : (t % 4 == 1 ? 1 : (rng() % 2 ? 3 : 2));
        uint8_t *oa = static_cast<uint8_t *>(::operator new(kSize));
        uint8_t *ob = static_cast<uint8_t *>(::operator new(kSize));
        Blocks ba, bb;
        Build(oa, shape, ctor, ba);
        Build(ob, shape, ctor, bb);
        void *resA = nullptr, *resB = nullptr;
        const Record ra = Run(oa, ba, oa, [&] { resA = orig(oa, flags); });
        const Record rb = Run(ob, bb, ob, [&] { resB = ours(ob, flags); });
        ++ctx.cases;
        CompareRecords(ctx, "DeletingDestructor", ra, rb);
        if (resA != oa || resB != ob) ctx.Fail("DeletingDestructor: return value");
        const bool freed = !ra.frees.empty() && ra.frees.back().first == 5;
        if (freed != ((flags & 1) != 0)) ctx.Fail("DeletingDestructor: object freed %d for flags %u", freed, flags);
        // A freed object's block went back with the recorder's Release; free the others here.
        if (!freed) {
            ::operator delete(oa, kSize);
            ::operator delete(ob, kSize);
        }
    }
    gDel = nullptr;
}

DIFF_TEST(AnimKeys_UniformFrames_Create, 0x9e62c0)
{
    InitFakes();
    std::mt19937 rng(0x7f04);
    auto orig = ctx.Original<void *(__cdecl *)()>(0x9e62c0);
    auto ours = reinterpret_cast<void *(__cdecl *)()>(&cSharedChannelUniformFrames::Create);
    auto del = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9e5b80);
    for (int t = 0; t < 50; ++t) {
        void *fa, *fb;
        long long blocksA, blocksB;
        {
            difftest::AllocationCounter count;
            fa = orig();
            blocksA = count.Blocks();
        }
        {
            difftest::AllocationCounter count;
            fb = ours();
            blocksB = count.Blocks();
        }
        ++ctx.cases;
        if (!fa || !fb) {
            ctx.Fail("Create: null result");
            continue;
        }
        uint8_t *oa = static_cast<uint8_t *>(fa) - 0x94;
        uint8_t *ob = static_cast<uint8_t *>(fb) - 0x94;
        uniform_frames_tables::MapTables(ob); // our compiler's tables, as the image's
        if (blocksA != blocksB) ctx.Fail("Create: blocks %lld, ours %lld", blocksA, blocksB);
        if (std::memcmp(oa, ob, 8) != 0 || std::memcmp(oa + 0x84, ob + 0x84, kSize - 0x84) != 0) ctx.Fail("Create: object differs");
        if (std::memcmp(oa + 0x4c, ob + 0x4c, 0x14) != 0) ctx.Fail("Create: base fields differ");
        if (*reinterpret_cast<void *const *>(ob + 0x94) != ctx.image.At(cSharedChannelUniformFrames::kFaceVTable)) ctx.Fail("Create: face vtable");
        del(oa, 1);
        del(ob, 1);
        (void)rng;
    }
}
