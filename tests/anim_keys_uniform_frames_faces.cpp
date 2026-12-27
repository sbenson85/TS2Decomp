// Differential tests for nGZSceneDBAnim::cSharedChannelUniformFrames' own face slots (lane 261117e, row AN-1g2;
// src/sg/cSharedChannelUniformFrames.cpp): face 1 (cISharedChannel, object + 0x94) slots 0, 3, 4, 5, 12, 13, 14, 18,
// 26, 27; face 2 (the frame list, object + 0x9c) slots 2, 3, 4, 6, 7; the type id.
//
// Each trial builds the same object twice (side A runs the original, side B ours) with the image's constructor over the
// same garbage, then gives each side its own copies of the three vtables: the slot under test is the image's entry on A
// (the vtordisp thunk, which reaches the body) and ours on B, and every other slot the bodies call is a logging fake
// (face 1 slots 1, 7, 12, 15, 16, 21, 22, 28; primary slot 2; face 2 slots 2 and 3), or, for face 2's GetFrame (slots
// 0 / 1) and Count (slot 5), which are folded with other classes and stay the image's, a logging wrapper that forwards
// to the image's entry. Everything else (the stream, the target and its evaluator, the frames and their virtual bases,
// the framework's factory) is an svcfx recording fake (tests/ts_services_fixture.h): the frames F(8..15) are held
// through their virtual bases F(16..23) (fwfx::VirtualBaseFace), whose AddRef / Release also log the vector's size and
// capacity at that moment, so the growth's element copies and the erase's assignments are compared in order. The frame
// vector is a raw block with 12 zero words past its capacity (the original reads past the end on some paths).
//
// Per side: the log, the return value, the object's words (but its vtable and vector words), the vector (size,
// capacity, whether its block moved, its words as fake ids), every fake's reference count, the allocations (blocks and
// bytes still held, and each allocation's size, logged by the operator new stand-in in order), the frees' sizes in
// order, and how the call ended (returned, a stream throw, a bad_alloc). Throws: the stream fakes throw at a chosen
// call (Read, Write), operator new (the image's and ours) at a chosen allocation (GetTypeName, Write, PushBack).
// The float slots run at x87 24 and 53 bits under the four rounding modes (x87 and MXCSR both set).
#include "anim_keys_uniform_frames_tables.h"
#include "code_patch.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "sg_framework_factory_fakes.h"
#include "ts_services_fixture.h"
#include "rz/cRZString.h"
#include "sg/cSharedChannelUniformFrames.h"

#include <float.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace ufx {

using namespace svcfx;
using Face = nGZSceneDBAnim::cSharedChannelUniformFramesAdapters;
using List = nGZSceneDBAnim::cSharedChannelUniformFramesAdapters;
using nGZSceneDBAnim::SharedChannelTypeName;

template <typename T> void *Addr(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance member pointers or function pointers only");
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

constexpr uint32_t kObjTag = 0x00100000;
constexpr unsigned kStream = 1, kHeld = 2, kTarget = 3, kTargetUnknown = 4, kEval = 5, kOther = 6, kData = 7;
constexpr unsigned kFrame0 = 8, kUnknown0 = 16, kFrames = 8;
constexpr unsigned kSlack = 12; // zero words past the vector's capacity
enum : uint32_t { evFace = 0x70, evPrimary = 0x71, evList = 0x72, evSize = 0x73, evNew = 0x74, evFlag = 0x75, evRecord = 0x76 };

// ---- the image's tables and the constructor / destructor that build both sides ----
void *gImgFace[29], *gImgList[8], *gImgPrimary[3];
using CtorFn = void *(__thiscall *)(void *, uint32_t);
using DtorFn = void(__thiscall *)(void *);
CtorFn gCtor;
DtorFn gDtor;

struct Side {
    alignas(16) uint8_t obj[0xa4];
    void *vt1[29], *vt2[8], *vt0[3];
    uint32_t *block = nullptr; // the vector's block as built
    uint8_t *Face1() { return obj + 0x94; }
    uint8_t *Face2() { return obj + 0x9c; }
    uint32_t *Vec() { return reinterpret_cast<uint32_t *>(obj + 0x84); }
};
Side gSides[2];
Side *gCur = nullptr;

// The vector's size | capacity << 16 (the AddRef / Release fakes log it).
uint32_t VecSize()
{
    if (!gCur) return 0xffffffffu;
    const uint32_t *v = gCur->Vec();
    return (v[1] - v[0]) / 4 | ((v[2] - v[0]) / 4) << 16;
}

// ---- knobs and scripted answers (identical on both sides; Rewind restarts the scripts) ----
struct Knobs {
    uint32_t target;  // face 1 slot 15's answer
    uint32_t held;    // what stream slot 26 writes
    uint32_t components;
    uint32_t w12, w16, w21, w22, w28;
    uint32_t flag8[kFrames]; // frame slot 8 answers (junk above the byte)
} gK;
float gValues[kFrames][8];

struct Seq {
    uint32_t w[24];
    unsigned n = 0, at = 0;
    void Clear() { n = at = 0; }
    void Add(uint32_t v) { w[n++] = v; }
    uint32_t Next() { return at < n ? w[at++] : (n ? w[n - 1] : 0); }
};
Seq gT0, gT4, gO5, gS10;
int gThrowAt = 0, gTick = 0; // the stream call (counted from 1) that throws
int gFailAt = 0, gNews = 0;  // the allocation (counted from 1) that throws
unsigned gMade = 0;
bool gArmed = false;
DWORD gThread = 0;

void Rewind()
{
    gT0.at = gT4.at = gO5.at = gS10.at = 0;
    gTick = gNews = 0;
    gMade = 0;
}

void Tick()
{
    if (++gTick == gThrowAt) throw 0x5eed;
}

// ---- operator new (the image's and ours): logs each allocation's size, fails the chosen one ----
void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew);
        Ev(uint32_t(n));
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
struct NewPatch {
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&NewStub)};
};

uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- svcfx customs ----
uint32_t RetV0(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t T0(Obj *, uint32_t *) { return gT0.Next(); }
uint32_t T4(Obj *, uint32_t *) { return gT4.Next(); }
uint32_t O5(Obj *, uint32_t *) { return gO5.Next(); }
unsigned FrameIndex(const Obj *self) { return unsigned(self - &F(kFrame0)); }
uint32_t FrData(Obj *, uint32_t *) { return P(&F(kData)); }
uint32_t FrSetFlag(Obj *, uint32_t *a)
{
    Ev(evFlag);
    Ev(a[0] & 0xff);
    return 0x4444;
}
uint32_t FrValues(Obj *self, uint32_t *) { return P(gValues[FrameIndex(self)]); }
uint32_t FrFlag(Obj *self, uint32_t *) { return gK.flag8[FrameIndex(self)]; }
uint32_t UAddRef(Obj *self, uint32_t *)
{
    Ev(evSize);
    Ev(VecSize());
    return uint32_t(++self->refs);
}
// Set by EraseAt's test: Release also logs the vector's words as they stand then (a slot is overwritten before the old
// frame in it is released).
bool gLogVec = false;
uint32_t URelease(Obj *self, uint32_t *)
{
    Ev(evSize);
    Ev(VecSize());
    if (gLogVec && gCur) {
        const uint32_t *v = gCur->Vec();
        for (uint32_t p = v[0]; p != v[1]; p += 4) Ev(Norm(*reinterpret_cast<const uint32_t *>(uintptr_t(p))));
    }
    return uint32_t(--self->refs);
}
// The framework's factory: frames F(8..15) in turn, counted on their virtual bases.
uint32_t Make(Obj *, uint32_t *a)
{
    const unsigned k = gMade++ % kFrames;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&F(kFrame0 + k));
    ++F(kUnknown0 + k).refs;
    return 1;
}
// The stream (Read).
uint32_t S26(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gK.held;
    Tick();
    return 0x26;
}
uint32_t S24Read(Obj *, uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = 0;
    Tick();
    return 0x24;
}
uint32_t S10Read(Obj *, uint32_t *)
{
    const uint32_t w = gS10.Next();
    Tick();
    return w;
}
uint32_t STick(Obj *, uint32_t *)
{
    Tick();
    return 0x5151;
}
// The stream (Write): the type-name record's contents.
uint32_t S28(Obj *, uint32_t *a)
{
    const auto *r = reinterpret_cast<const SharedChannelTypeName *>(uintptr_t(a[0]));
    Ev(evRecord);
    const auto *s = static_cast<const uint8_t *>(r->name);
    if (!s) {
        Ev(0);
    } else {
        const void *vt = *reinterpret_cast<const void *const *>(s);
        Ev(vtpair::IsTable(vt, 0xd9b470) ? 1 : vt == ::cRZString::VTable() ? 2 : 3);
        uint32_t refs;
        std::memcpy(&refs, s + 0x1c, 4);
        Ev(refs);
        const auto *text = reinterpret_cast<const std::string *>(s + 4);
        Ev(Hash(text->c_str()));
        Ev(uint32_t(text->size()));
        Ev(uint32_t(text->capacity()));
    }
    Ev(r->typeId);
    Ev(r->count);
    Tick();
    return 0x28;
}

// ---- the object's own vtable slots, as logging fakes ----
static uint32_t *gWatch = nullptr;  // an out word the slot 1 (AddRef) fake logs as it stands then: QI's store order
uint32_t __fastcall V1(uint8_t *self, void *)
{
    Ev(evFace), Ev(1), Ev(Norm(P(self)));
    if (gWatch) Ev(NormOut(*gWatch));
    return 0x7001;
}
uint32_t __fastcall V7(uint8_t *self, void *, uint32_t target, uint32_t word)
{
    Ev(evFace), Ev(7), Ev(Norm(P(self))), Ev(Norm(target)), Ev(word);
    return 0x7007;
}
uint32_t __fastcall V12(uint8_t *self, void *)
{
    Ev(evFace), Ev(12), Ev(Norm(P(self)));
    return gK.w12;
}
uint32_t __fastcall V15(uint8_t *self, void *)
{
    Ev(evFace), Ev(15), Ev(Norm(P(self)));
    return gK.target;
}
uint32_t __fastcall V16(uint8_t *self, void *)
{
    Ev(evFace), Ev(16), Ev(Norm(P(self)));
    return gK.w16;
}
uint32_t __fastcall V21(uint8_t *self, void *)
{
    Ev(evFace), Ev(21), Ev(Norm(P(self)));
    return gK.w21;
}
uint32_t __fastcall V22(uint8_t *self, void *)
{
    Ev(evFace), Ev(22), Ev(Norm(P(self)));
    return gK.w22;
}
uint32_t __fastcall V28(uint8_t *self, void *)
{
    Ev(evFace), Ev(28), Ev(Norm(P(self)));
    return gK.w28;
}
uint32_t __fastcall P2(uint8_t *self, void *, uint32_t flag)
{
    Ev(evPrimary), Ev(2), Ev(Norm(P(self))), Ev(flag & 0xff);
    return 0x8002;
}
using GetFrameFn = uint32_t(__thiscall *)(void *, int32_t);
uint32_t __fastcall L0(uint8_t *self, void *, int32_t i)
{
    Ev(evList), Ev(0), Ev(Norm(P(self))), Ev(uint32_t(i));
    return reinterpret_cast<GetFrameFn>(gImgList[0])(self, i);
}
uint32_t __fastcall L1(uint8_t *self, void *, int32_t i)
{
    Ev(evList), Ev(1), Ev(Norm(P(self))), Ev(uint32_t(i));
    return reinterpret_cast<GetFrameFn>(gImgList[1])(self, i);
}
uint32_t __fastcall L5(uint8_t *self, void *)
{
    Ev(evList), Ev(5), Ev(Norm(P(self)));
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(gImgList[5])(self);
}
uint32_t __fastcall L2(uint8_t *self, void *, uint32_t frame)
{
    Ev(evList), Ev(2), Ev(Norm(P(self))), Ev(Norm(frame));
    return 0x9002;
}
uint32_t __fastcall L3(uint8_t *self, void *, uint32_t index)
{
    Ev(evList), Ev(3), Ev(Norm(P(self))), Ev(index);
    return 0x9003;
}

// ---- the fakes ----
void Fakes()
{
    ResetAll();
    fwfx::VirtualBaseFace(kTarget, kTargetUnknown);
    Obj &t = F(kTarget);
    t.Set(0, "", 0u, &T0);
    t.Set(1, "", 0u, &RetV0);
    t.value[0] = gK.components;
    t.Set(4, "", 0u, &T4);
    F(kEval).Set(2, "ppdpdd", 0x2222u);
    F(kEval).Set(4, "p", 0x4444u);
    Obj &o = F(kOther);
    o.Set(5, "", 0u, &O5);
    o.Set(3, "p", 0x3333u);
    o.Set(4, "x", 0u, &FrSetFlag); // cIChannelData::SetFlag takes uint8_t; compare the defined flag byte
    for (unsigned k = 0; k < kFrames; ++k) {
        fwfx::VirtualBaseFace(kFrame0 + k, kUnknown0 + k);
        Obj &f = F(kFrame0 + k);
        f.Set(0, "p", 0x1010u);
        f.Set(1, "", 0u, &FrData);
        f.Set(4, "x", 0u, &FrSetFlag);
        f.Set(7, "", 0u, &FrValues);
        f.Set(8, "", 0u, &FrFlag);
        F(kUnknown0 + k).Set(1, "", 0u, &UAddRef);
        F(kUnknown0 + k).Set(2, "", 0u, &URelease);
    }
    gFrameworkIndex = 0;
    F(0).Set(3, "ddp", 0u, &Make);
}
void ReadStream()
{
    Obj &s = F(kStream);
    s.Set(26, "p", 0u, &S26);
    s.Set(22, "p", 0u, &STick);
    s.Set(10, "", 0u, &S10Read);
    s.Set(24, "dp", 0u, &S24Read);
    s.Set(20, "pd", 0u, &STick);
}
void WriteStream()
{
    Obj &s = F(kStream);
    s.Set(28, "p", 0u, &S28);
    s.Set(24, "p", 0u, &STick);
    s.Set(25, "p", 0u, &STick);
    s.Set(10, "d", 0u, &STick);
    s.Set(20, "pd", 0u, &STick);
}

// ---- building a side ----
struct Shape {
    uint32_t seed = 0;
    uint32_t cap = 0;
    std::vector<uint8_t> elems; // 0 null, k + 1 frame k
};

void Build(Side &sd, const Shape &sh)
{
    std::mt19937 fill(sh.seed);
    for (uint8_t &b : sd.obj) b = uint8_t(fill());
    gCtor(sd.obj, 1);
    std::memcpy(sd.vt1, gImgFace, sizeof(sd.vt1));
    std::memcpy(sd.vt2, gImgList, sizeof(sd.vt2));
    std::memcpy(sd.vt0, gImgPrimary, sizeof(sd.vt0));
    sd.vt1[1] = reinterpret_cast<void *>(&V1);
    sd.vt1[7] = reinterpret_cast<void *>(&V7);
    sd.vt1[12] = reinterpret_cast<void *>(&V12);
    sd.vt1[15] = reinterpret_cast<void *>(&V15);
    sd.vt1[16] = reinterpret_cast<void *>(&V16);
    sd.vt1[21] = reinterpret_cast<void *>(&V21);
    sd.vt1[22] = reinterpret_cast<void *>(&V22);
    sd.vt1[28] = reinterpret_cast<void *>(&V28);
    sd.vt2[0] = reinterpret_cast<void *>(&L0);
    sd.vt2[1] = reinterpret_cast<void *>(&L1);
    sd.vt2[2] = reinterpret_cast<void *>(&L2);
    sd.vt2[3] = reinterpret_cast<void *>(&L3);
    sd.vt2[5] = reinterpret_cast<void *>(&L5);
    sd.vt0[2] = reinterpret_cast<void *>(&P2);
    *reinterpret_cast<void **>(sd.obj) = sd.vt0;
    *reinterpret_cast<void **>(sd.obj + 0x94) = sd.vt1;
    *reinterpret_cast<void **>(sd.obj + 0x9c) = sd.vt2;
    uint32_t *v = sd.Vec();
    v[0] = v[1] = v[2] = 0;
    sd.block = nullptr;
    if (sh.cap) {
        const uint32_t bytes = sh.cap * 4, extra = kSlack * 4;
        uint32_t *e;
        if (bytes >= 0x1000) { // the vector's own big-block layout: 32-aligned, the raw block in the word before
            uint8_t *raw = static_cast<uint8_t *>(::operator new(bytes + extra + 0x23));
            e = reinterpret_cast<uint32_t *>((reinterpret_cast<uintptr_t>(raw) + 0x23) & ~uintptr_t(0x1f));
            reinterpret_cast<void **>(e)[-1] = raw;
        } else {
            e = static_cast<uint32_t *>(::operator new(bytes + extra));
        }
        std::memset(e, 0, bytes + extra);
        for (size_t i = 0; i < sh.elems.size(); ++i) e[i] = sh.elems[i] ? P(&F(kFrame0 + sh.elems[i] - 1)) : 0;
        v[0] = P(e);
        v[1] = P(e + sh.elems.size());
        v[2] = P(e + sh.cap);
        sd.block = e;
    }
}

struct FpMode {
    difftest::X87Pc pc;
    unsigned rc;
};
const FpMode kModes[] = {{difftest::X87Pc::Bits24, _RC_NEAR}, {difftest::X87Pc::Bits24, _RC_UP},
                         {difftest::X87Pc::Bits24, _RC_DOWN}, {difftest::X87Pc::Bits24, _RC_CHOP},
                         {difftest::X87Pc::Bits53, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_UP},
                         {difftest::X87Pc::Bits53, _RC_DOWN}, {difftest::X87Pc::Bits53, _RC_CHOP}};
// The rounding mode of both the x87 and the SSE unit, for a scope.
struct Rounding {
    unsigned x87 = 0, sse = 0;
    explicit Rounding(unsigned rc)
    {
        __control87_2(0, 0, &x87, &sse);
        unsigned a, b;
        __control87_2(rc, _MCW_RC, &a, &b);
    }
    ~Rounding()
    {
        unsigned a, b;
        __control87_2(x87, _MCW_RC, &a, nullptr);
        __control87_2(sse, _MCW_RC, nullptr, &b);
    }
};

template <typename Fn> Fn Slot(void *face, unsigned slot)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(face))[slot]);
}
uint32_t FloatBits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

// Runs one side: builds it, lets `install` put the slot under test in its vtable copy, runs `call` (which pushes its
// results onto the blob) and records the rest. `mode` < 0: the harness's floating-point mode.
template <class Prepare, class Install, class Call>
Blob RunSide(int s, const Shape &sh, int mode, Prepare &&prepare, Install &&install, Call &&call)
{
    Side &sd = gSides[s];
    Fakes();
    prepare();
    Rewind();
    Build(sd, sh);
    install(sd, s);
    AddRange(sd.obj, sizeof(sd.obj), kObjTag);
    gCur = &sd;
    Blob out;
    long long blocks = 0, bytes = 0;
    size_t sizes[64];
    size_t frees = 0;
    uint32_t thrown = 0;
    {
        difftest::FreeRecorder freed;
        difftest::AllocationCounter count;
        gArmed = true;
        try {
            if (mode >= 0) {
                difftest::X87Precision precision(kModes[mode].pc);
                Rounding rounding(kModes[mode].rc);
                call(sd, out);
            } else {
                call(sd, out);
            }
        } catch (int) {
            thrown = 1;
        } catch (const std::bad_alloc &) {
            thrown = 2;
        }
        gArmed = false;
        count.Stop();
        freed.Stop();
        blocks = count.Blocks();
        bytes = count.Bytes();
        frees = freed.Count();
        for (size_t i = 0; i < frees && i < 64; ++i) sizes[i] = freed.Size(i);
    }
    Blob b;
    b.push_back(thrown);
    b.insert(b.end(), out.begin(), out.end());
    b.push_back(0xe0e0e0e0);
    b.insert(b.end(), gEv.begin(), gEv.end());
    b.push_back(0xe1e1e1e1);
    // the object's words but the vtables (each side's own copies) and the vector
    const auto *w = reinterpret_cast<const uint32_t *>(sd.obj);
    for (uint32_t off = 0; off < 0xa4; off += 4)
        if (off != 0 && off != 0x94 && off != 0x9c && (off < 0x84 || off > 0x8c)) b.push_back(w[off / 4]);
    b.push_back(w[0] == P(sd.vt0) && w[0x94 / 4] == P(sd.vt1) && w[0x9c / 4] == P(sd.vt2));
    // the vector
    const uint32_t *v = sd.Vec();
    const bool moved = v[0] != P(sd.block);
    b.push_back(moved);
    b.push_back((v[1] - v[0]) / 4);
    b.push_back((v[2] - v[0]) / 4);
    const uint32_t *e = reinterpret_cast<const uint32_t *>(uintptr_t(v[0]));
    const uint32_t shown = moved ? (v[1] - v[0]) / 4 : (v[0] ? sh.cap + kSlack : 0);
    for (uint32_t i = 0; i < shown; ++i) FakeOrData(b, e[i]);
    for (unsigned i = 0; i < kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(uint32_t(blocks));
    b.push_back(uint32_t(bytes));
    b.push_back(uint32_t(frees));
    for (size_t i = 0; i < frees && i < 64; ++i) b.push_back(uint32_t(sizes[i]));
    gDtor(sd.obj);
    gCur = nullptr;
    return b;
}

void Init(difftest::Context &ctx)
{
    std::memcpy(gImgFace, ctx.image.At(0xe633ac), sizeof(gImgFace));
    std::memcpy(gImgList, ctx.image.At(0xe63424), sizeof(gImgList));
    std::memcpy(gImgPrimary, ctx.image.At(0xe6339c), sizeof(gImgPrimary));
    gCtor = ctx.Original<CtorFn>(0x9e5a60);
    gDtor = ctx.Original<DtorFn>(0x9e5b20);
    gThread = GetCurrentThreadId();
    gEv.reserve(1 << 18);
    gThrowAt = gFailAt = 0;
    std::memset(&gK, 0, sizeof(gK));
    gT0.Clear(), gT4.Clear(), gO5.Clear(), gS10.Clear();
}

// Path counters: every path must be taken at least 40 times.
template <size_t N> void CheckPaths(difftest::Context &ctx, const char *test, const char *const (&names)[N], const unsigned (&hits)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (hits[i] < 40) ctx.Fail("%s: path '%s' taken %u times (< 40)", test, names[i], hits[i]);
}

Shape RandomShape(std::mt19937 &rng, uint32_t maxCount, bool nulls, bool frame0 = false)
{
    Shape sh;
    sh.seed = rng();
    const uint32_t count = rng() % (maxCount + 1);
    for (uint32_t i = 0; i < count; ++i)
        sh.elems.push_back(uint8_t(nulls && (i || !frame0) && rng() % 5 == 0 ? 0 : 1 + rng() % kFrames));
    sh.cap = count + (rng() % 3 == 0 ? 0 : rng() % 4);
    return sh;
}

void RandomValues(std::mt19937 &rng)
{
    for (auto &row : gValues)
        for (float &f : row) f = float(int(rng() % 2001) - 1000) / 8.0f;
}

const float kNaN = std::numeric_limits<float>::quiet_NaN();
const float kInf = std::numeric_limits<float>::infinity();

// A time near the frames: exact frame times (as the code computes them), between them, before, after, NaN, infinities.
float RandomTime(std::mt19937 &rng, uint32_t count)
{
    const uint32_t r = rng() % 16;
    const int k = int(rng() % (count + 4)) - 1;
    const float exact = float(k) * 1000.0f / 30.0f;
    if (r < 5) return exact;
    if (r < 7) return std::nextafter(exact, r == 5 ? -kInf : kInf);
    if (r == 7) return -float(rng() % 1000) / 7.0f;
    if (r == 8) return rng() % 3 == 0 ? kNaN : (rng() % 2 ? kInf : -kInf);
    if (r == 9) return 0.0f;
    return float(rng() % ((count + 3) * 3334)) / 100.0f;
}

} // namespace ufx

using namespace ufx;

DIFF_TEST(AnimKeys_UniformFrames_TypeId, 0x9e6330)
{
    auto orig = ctx.Original<uint32_t(__cdecl *)()>(0x9e6330);
    ++ctx.cases;
    const uint32_t a = orig(), b = nGZSceneDBAnim::UniformFramesTypeId();
    if (a != b) ctx.Fail("TypeId: %08x, ours %08x", a, b);
}

namespace {
void RunConstant(difftest::Context &ctx, unsigned slot, void *ours, const char *what)
{
    Init(ctx);
    Shape sh;
    for (int mode = 0; mode < 8; ++mode) {
        sh.seed = uint32_t(mode);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, mode, [] {}, [&](Side &sd, int side) { sd.vt2[slot] = side ? ours : gImgList[slot]; },
                           [&](Side &sd, Blob &out) {
                               const float f = Slot<float(__thiscall *)(void *)>(sd.Face2(), slot)(sd.Face2());
                               out.push_back(FloatBits(f));
                           });
        Same(ctx, r[0], r[1], what, uint32_t(mode));
    }
}
} // namespace

DIFF_TEST(AnimKeys_UniformFrames_FrameSeconds, 0x9e62b0)
{
    RunConstant(ctx, 6, Addr(&List::FrameSeconds), "FrameSeconds");
}

DIFF_TEST(AnimKeys_UniformFrames_FrameMilliseconds, 0x9e67e0)
{
    RunConstant(ctx, 7, Addr(&List::FrameMilliseconds), "FrameMilliseconds");
}

DIFF_TEST(AnimKeys_UniformFrames_IndexOf, 0x9e6360)
{
    Init(ctx);
    std::mt19937 rng(0x1e6360);
    static const char *const kNames[] = {"found", "not found", "start past the end", "null searched"};
    unsigned hits[4] = {};
    for (int t = 0; t < 1500; ++t) {
        Shape sh = RandomShape(rng, 9, true);
        const uint32_t count = uint32_t(sh.elems.size());
        const uint32_t pick = rng() % (kFrames + 2);
        const uint32_t frame = pick < kFrames ? P(&F(kFrame0 + pick)) : pick == kFrames ? 0u : P(&F(kOther));
        uint32_t start = rng() % (count + 3);
        if (rng() % 10 == 0) start = 0x80000000u + rng() % 4;
        if (rng() % 10 == 0) start = 0xffffffffu - rng() % 3;
        Blob r[2];
        int32_t got = 0;
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[4] = side ? Addr(&List::IndexOf) : gImgList[4]; },
                           [&](Side &sd, Blob &out) {
                               got = Slot<int32_t(__thiscall *)(void *, uint32_t, uint32_t)>(sd.Face2(), 4)(sd.Face2(), frame, start);
                               out.push_back(uint32_t(got));
                           });
        Same(ctx, r[0], r[1], "IndexOf", uint32_t(t));
        ++hits[start >= count ? 2 : got >= 0 ? 0 : 1];
        if (!frame) ++hits[3];
    }
    CheckPaths(ctx, "IndexOf", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_QueryInterface, 0x9e64d0)
{
    Init(ctx);
    std::mt19937 rng(0x1e64d0);
    static const char *const kNames[] = {"no ppv", "the list's iid", "a base iid", "an unknown iid"};
    static const uint32_t kIids[] = {0x5b1aa57c, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x5b1aa574, 0};
    unsigned hits[4] = {};
    for (int t = 0; t < 1000; ++t) {
        Shape sh = RandomShape(rng, 3, false);
        uint32_t iid = kIids[rng() % 7];
        if (rng() % 7 == 0) iid = rng();
        const bool ppv = rng() % 6 != 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt1[0] = side ? Addr(&Face::QueryInterface) : gImgFace[0]; },
                           [&](Side &sd, Blob &out) {
                               uint32_t got = 0x5e5e5e5e;
                               gWatch = ppv ? &got : nullptr;
                               const uint32_t ret = Slot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t *)>(sd.Face1(), 0)(
                                   sd.Face1(), iid, ppv ? &got : nullptr);
                               gWatch = nullptr;
                               out.push_back(ret & 0xff);
                               out.push_back(NormOut(got));
                           });
        Same(ctx, r[0], r[1], "QueryInterface", uint32_t(t));
        const bool base = iid == 1 || iid == 0x5b0aaa74 || iid == 0xbb11a53e || iid == 0xfb01a840;
        ++hits[!ppv ? 0 : iid == 0x5b1aa57c ? 1 : base ? 2 : 3];
    }
    CheckPaths(ctx, "QueryInterface", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_Duration, 0x9e6220)
{
    Init(ctx);
    std::mt19937 rng(0x1e6220);
    static const char *const kNames[] = {"fewer than two", "two or more", "big vector", "count past 2^24"};
    unsigned hits[4] = {};
    for (int t = 0; t < 640; ++t) {
        Shape sh = RandomShape(rng, 8, true);
        if (t % 16 == 15) {
            sh.elems.assign(1000 + rng() % 200, 1);
            sh.cap = uint32_t(sh.elems.size()) + rng() % 3;
        }
        // Counts of 2^24 and more (not representable as floats: the conversion rounds before the scaling), read only by
        // Count: the vector's end moved for the call, put back before the side records it.
        const uint32_t huge = t % 8 == 3 ? (1u << 24) + 1 + rng() % (1u << 27) : 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, t % 8, [] {},
                           [](Side &sd, int side) { sd.vt1[26] = side ? Addr(&Face::Duration) : gImgFace[26]; },
                           [&](Side &sd, Blob &out) {
                               uint32_t *v = sd.Vec();
                               const uint32_t end = v[1];
                               if (huge) v[1] = v[0] + huge * 4;
                               out.push_back(FloatBits(Slot<float(__thiscall *)(void *)>(sd.Face1(), 26)(sd.Face1())));
                               v[1] = end;
                           });
        Same(ctx, r[0], r[1], "Duration", uint32_t(t));
        ++hits[huge ? 3 : sh.elems.size() > 900 ? 2 : sh.elems.size() < 2 ? 0 : 1];
    }
    CheckPaths(ctx, "Duration", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_FirstFrameFlag, 0x9e63b0)
{
    Init(ctx);
    std::mt19937 rng(0x1e63b0);
    static const char *const kNames[] = {"no frames", "frames"};
    unsigned hits[2] = {};
    for (int t = 0; t < 400; ++t) {
        Shape sh = RandomShape(rng, 4, true, true);
        for (uint32_t &f : gK.flag8) f = rng() % 3 == 0 ? rng() % 2 : rng();
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt1[27] = side ? Addr(&Face::FirstFrameFlag) : gImgFace[27]; },
                           [&](Side &sd, Blob &out) {
                               // cIChannelData::GetFlag returns uint8_t; compare the defined flag byte.
                               out.push_back(Slot<uint32_t(__thiscall *)(void *)>(sd.Face1(), 27)(sd.Face1()) & 0xffu);
                           });
        Same(ctx, r[0], r[1], "FirstFrameFlag", uint32_t(t));
        ++hits[sh.elems.empty() ? 0 : 1];
    }
    CheckPaths(ctx, "FirstFrameFlag", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_IsConstant, 0x9e6120)
{
    Init(ctx);
    std::mt19937 rng(0x1e6120);
    static const char *const kNames[] = {"no frames", "constant", "differs", "NaN", "signed zeros", "no components"};
    unsigned hits[6] = {};
    for (int t = 0; t < 2400; ++t) {
        Shape sh = RandomShape(rng, 6, false);
        const uint32_t count = uint32_t(sh.elems.size());
        gK.target = P(&F(kTarget));
        gK.components = rng() % 10 == 0 ? uint32_t(-int(rng() % 3)) : rng() % 9;
        // every frame's values the first's, then maybe one changed
        for (unsigned j = 0; j < 8; ++j) gValues[0][j] = float(int(rng() % 200) - 100) / 4.0f;
        for (unsigned k = 1; k < kFrames; ++k) std::memcpy(gValues[k], gValues[0], sizeof(gValues[0]));
        const uint32_t change = rng() % 5;
        const unsigned fk = rng() % kFrames, fj = rng() % 8;
        if (change == 1) gValues[fk][fj] += 0.25f;
        if (change == 2) gValues[fk][fj] = kNaN;
        if (change == 3) {
            for (auto &row : gValues) row[fj] = 0.0f;
            gValues[fk][fj] = -0.0f;
        }
        Blob r[2];
        uint32_t ret = 0;
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, t % 8, [] {},
                           [](Side &sd, int side) { sd.vt1[12] = side ? Addr(&Face::IsConstant) : gImgFace[12]; },
                           [&](Side &sd, Blob &out) {
                               ret = Slot<uint32_t(__thiscall *)(void *)>(sd.Face1(), 12)(sd.Face1()) & 0xff;
                               out.push_back(ret);
                           });
        Same(ctx, r[0], r[1], "IsConstant", uint32_t(t));
        if (!count) ++hits[0];
        else if (ret) ++hits[1];
        else ++hits[2];
        if (count > 1 && change == 2) ++hits[3];
        if (count > 1 && change == 3) ++hits[4];
        if (count > 1 && int32_t(gK.components) <= 0) ++hits[5];
    }
    CheckPaths(ctx, "IsConstant", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_Collapse, 0x9e6450)
{
    Init(ctx);
    std::mt19937 rng(0x1e6450);
    static const char *const kNames[] = {"not constant", "constant, one frame or none", "constant, frames erased"};
    unsigned hits[3] = {};
    for (int t = 0; t < 600; ++t) {
        Shape sh = RandomShape(rng, 6, true);
        gK.w12 = rng();
        const uint32_t r3 = rng() % 3;
        gK.w28 = r3 == 0 ? rng() & ~0xffu : r3 == 1 ? (rng() & ~0xffu) | (1 + rng() % 255) : 1;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt1[13] = side ? Addr(&Face::Collapse) : gImgFace[13]; },
                           [&](Side &sd, Blob &) { Slot<void(__thiscall *)(void *)>(sd.Face1(), 13)(sd.Face1()); });
        Same(ctx, r[0], r[1], "Collapse", uint32_t(t));
        ++hits[!(gK.w28 & 0xff) ? 0 : sh.elems.size() < 2 ? 1 : 2];
    }
    CheckPaths(ctx, "Collapse", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_PushBack, 0x9e5bb0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0x1e5bb0);
    static const char *const kNames[] = {"room", "growth", "growth from empty", "big growth", "null frame", "allocation throws"};
    unsigned hits[6] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 7, true);
        const uint32_t kind = rng() % 8;
        if (kind < 3) sh.cap = uint32_t(sh.elems.size()); // full: grows
        if (kind == 3) sh.elems.clear(), sh.cap = rng() % 2;
        if (kind == 4 && t % 3 == 0) {
            sh.elems.resize(1000 + rng() % 100);
            for (uint8_t &e : sh.elems) e = uint8_t(rng() % 5 == 0 ? 0 : 1 + rng() % kFrames);
            sh.cap = uint32_t(sh.elems.size());
        }
        const uint32_t pick = rng() % (kFrames + 2);
        const uint32_t frame = pick < kFrames ? P(&F(kFrame0 + pick)) : 0u;
        const bool grows = sh.elems.size() == sh.cap;
        gFailAt = grows && rng() % 4 == 0 ? 1 : 0;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[2] = side ? Addr(&List::PushBack) : gImgList[2]; },
                           [&](Side &sd, Blob &) {
                               Slot<void(__thiscall *)(void *, uint32_t)>(sd.Face2(), 2)(sd.Face2(), frame);
                           });
        gFailAt = 0;
        Same(ctx, r[0], r[1], "PushBack", uint32_t(t));
        if (!grows) ++hits[0];
        else if (sh.cap > 900) ++hits[3];
        else if (sh.cap == 0) ++hits[2];
        else ++hits[1];
        if (!frame) ++hits[4];
        if (grows && r[0][0] == 2) ++hits[5];
    }
    CheckPaths(ctx, "PushBack", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_EraseAt, 0x9e66d0)
{
    Init(ctx);
    std::mt19937 rng(0x1e66d0);
    static const char *const kNames[] = {"the last", "later frames moved", "equal neighbours", "null moved in", "null replaced"};
    unsigned hits[5] = {};
    for (int t = 0; t < 1500; ++t) {
        Shape sh;
        sh.seed = rng();
        const uint32_t count = 1 + rng() % 8;
        for (uint32_t i = 0; i < count; ++i) sh.elems.push_back(uint8_t(rng() % 4)); // null or one of three frames
        sh.cap = count + rng() % 3;
        const uint32_t index = rng() % count;
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt2[3] = side ? Addr(&List::EraseAt) : gImgList[3]; },
                           [&](Side &sd, Blob &) {
                               gLogVec = true;
                               Slot<void(__thiscall *)(void *, uint32_t)>(sd.Face2(), 3)(sd.Face2(), index);
                               gLogVec = false;
                           });
        Same(ctx, r[0], r[1], "EraseAt", uint32_t(t));
        if (index == count - 1) ++hits[0];
        else ++hits[1];
        for (uint32_t i = index; i + 1 < count; ++i) {
            if (sh.elems[i] == sh.elems[i + 1]) ++hits[2];
            else if (!sh.elems[i + 1]) ++hits[3];
            else if (!sh.elems[i]) ++hits[4];
        }
    }
    CheckPaths(ctx, "EraseAt", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_GetTypeName, 0x9e67f0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0x1e67f0);
    static const char *const kNames[] = {"made", "the string's block fails", "the text's block fails"};
    unsigned hits[3] = {};
    for (int t = 0; t < 300; ++t) {
        Shape sh = RandomShape(rng, 2, false);
        gFailAt = int(t % 3);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] {},
                           [](Side &sd, int side) { sd.vt1[4] = side ? Addr(&Face::GetTypeName) : gImgFace[4]; },
                           [&](Side &sd, Blob &out) {
                               SharedChannelTypeName rec = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333};
                               auto *ret = Slot<SharedChannelTypeName *(__thiscall *)(void *, SharedChannelTypeName *)>(sd.Face1(), 4)(
                                   sd.Face1(), &rec);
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
                               reinterpret_cast<uint32_t(__thiscall *)(const void *)>((*reinterpret_cast<void *const *const *>(str))[2])(str);
                           });
        Same(ctx, r[0], r[1], "GetTypeName", uint32_t(t));
        ++hits[t % 3];
    }
    gFailAt = 0;
    CheckPaths(ctx, "GetTypeName", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_Read, 0x9e6540)
{
    Init(ctx);
    Globals globals; // the director's framework (slot 12) is F(0), whose slot 3 makes the frames
    std::mt19937 rng(0x1e6540);
    static const char *const kNames[] = {"no frames", "frames", "held", "no held", "stream throws in ours", "throws in a frame",
                                         "held, base's held read throws"};
    unsigned hits[7] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 3, true);
        const uint32_t frames = rng() % 4 == 0 ? 0 : 1 + rng() % 5;
        gS10.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng()); // cSharedChannel's words
        gS10.Add(frames);
        gS10.Add(rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? 1 : rng());
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        gK.target = frames || rng() % 2 ? P(&F(kTarget)) : 0;
        gK.components = rng() % 9;
        // the stream call that throws: Read's own calls (1: the held object; 10, 11: the count and the flag; 12 on:
        // each frame's values). cSharedChannel's (2..9) are left out: its held object has no unwind in our base. Except
        // 2, its own held read, which throws before either base guards what it received: there only Read's own held
        // object (received at 1) is unwound, which shows when it is guarded.
        gThrowAt = 0;
        if (rng() % 3 == 0) {
            const int pick = int(rng() % (3 + frames));
            gThrowAt = pick == 0 ? 1 : 9 + pick;
        } else if (rng() % 8 == 0) {
            gThrowAt = 2;
        }
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] { ReadStream(); },
                           [](Side &sd, int side) { sd.vt1[3] = side ? Addr(&Face::Read) : gImgFace[3]; },
                           [&](Side &sd, Blob &out) {
                               out.push_back(Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face1(), 3)(sd.Face1(), &F(kStream)));
                           });
        Same(ctx, r[0], r[1], "Read", uint32_t(t));
        ++hits[frames ? 1 : 0];
        ++hits[gK.held ? 2 : 3];
        if (r[0][0] == 1) ++hits[4];
        if (r[0][0] == 1 && gThrowAt >= 12) ++hits[5];
        if (gThrowAt == 2 && gK.held) ++hits[6];
    }
    gThrowAt = 0;
    CheckPaths(ctx, "Read", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_Write, 0x9e68e0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0x1e68e0);
    static const char *const kNames[] = {"no frames", "frames", "stream throws", "allocation throws", "no target"};
    unsigned hits[5] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 5, false);
        const uint32_t count = uint32_t(sh.elems.size());
        gK.target = count || rng() % 2 ? P(&F(kTarget)) : 0;
        gK.components = rng() % 9;
        gK.w16 = rng(), gK.w21 = rng(), gK.w22 = rng();
        gK.w28 = rng() % 2 ? rng() : rng() & ~0xffu;
        for (uint32_t &f : gK.flag8) f = rng() % 3 == 0 ? rng() % 2 : rng();
        RandomValues(rng);
        // the stream call that throws (1: ours's record; 2: cSharedChannel's record, left out: our base has no unwind
        // for it; 3..9 its other calls; 10, 11: the count and the flag; 12 on: each frame), or the allocation (1, 2:
        // ours's type name; 3, 4: cSharedChannel's).
        gThrowAt = gFailAt = 0;
        const uint32_t r4 = rng() % 4;
        if (r4 == 1) {
            const int pick = int(rng() % (11 + count));
            gThrowAt = pick == 0 ? 1 : 2 + pick;
        } else if (r4 == 2) {
            gFailAt = int(1 + rng() % 4);
        }
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, -1, [] { WriteStream(); },
                           [](Side &sd, int side) { sd.vt1[5] = side ? Addr(&Face::Write) : gImgFace[5]; },
                           [&](Side &sd, Blob &out) {
                               out.push_back(Slot<uint32_t(__thiscall *)(void *, void *)>(sd.Face1(), 5)(sd.Face1(), &F(kStream)));
                           });
        Same(ctx, r[0], r[1], "Write", uint32_t(t));
        ++hits[count ? 1 : 0];
        if (r[0][0] == 1) ++hits[2];
        if (r[0][0] == 2) ++hits[3];
        if (!gK.target) ++hits[4];
    }
    gThrowAt = gFailAt = 0;
    CheckPaths(ctx, "Write", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_ForEachFrameBetween, 0x9e5f90)
{
    Init(ctx);
    std::mt19937 rng(0x1e5f90);
    static const char *const kNames[] = {"no target", "no evaluator", "from after to", "equal and skipped", "nothing between",
                                         "frames handed", "from exactly on a frame", "to exactly on a frame"};
    unsigned hits[8] = {};
    for (int t = 0; t < 4000; ++t) {
        Shape sh = RandomShape(rng, 8, true);
        const uint32_t count = uint32_t(sh.elems.size());
        gK.target = rng() % 12 == 0 ? 0 : P(&F(kTarget));
        gT4.Clear();
        gT4.Add(rng() % 12 == 0 ? 0 : P(&F(kEval)));
        gT4.Add(P(&F(kEval)));
        float from = RandomTime(rng, count), to = RandomTime(rng, count);
        if (rng() % 3 == 0 && !(from <= to)) std::swap(from, to);
        if (rng() % 8 == 0) to = from;
        const uint32_t skip = rng() % 2 ? rng() & ~0xffu : rng();
        const uint32_t unused = rng();
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, t % 8, [] {},
                           [](Side &sd, int side) { sd.vt1[14] = side ? Addr(&Face::ForEachFrameBetween) : gImgFace[14]; },
                           [&](Side &sd, Blob &) {
                               Slot<void(__thiscall *)(void *, float, float, uint32_t, uint32_t)>(sd.Face1(), 14)(
                                   sd.Face1(), from, to, unused, skip);
                           });
        Same(ctx, r[0], r[1], "ForEachFrameBetween", uint32_t(t));
        bool handed = false;
        for (size_t i = 0; i + 4 <= r[0].size(); ++i)
            if (r[0][i] == evCall && r[0][i + 1] == 200 + kEval && r[0][i + 2] == 4) handed = true;
        const float fromFrame = float(int(from * 30.0f / 1000.0f)) * 1000.0f / 30.0f;
        const float toFrame = float(int(to * 30.0f / 1000.0f)) * 1000.0f / 30.0f;
        if (!gK.target) ++hits[0];
        else if (!gT4.w[0]) ++hits[1];
        else if (from > to) ++hits[2];
        else if ((skip & 0xff) && from == to) ++hits[3];
        else if (!handed) ++hits[4];
        else {
            ++hits[5];
            if (fromFrame == from) ++hits[6];
            if (toFrame == to) ++hits[7];
        }
    }
    CheckPaths(ctx, "ForEachFrameBetween", kNames, hits);
}

DIFF_TEST(AnimKeys_UniformFrames_Apply, 0x9e5c70)
{
    Init(ctx);
    std::mt19937 rng(0x1e5c70);
    static const char *const kNames[] = {"no other", "other has no target", "no target", "another target",
                                         "first words differ, fourth too", "first words differ, fourth equal", "no frames",
                                         "before 0, no first frame", "before 0", "at the end", "between, a frame missing",
                                         "between"};
    unsigned hits[12] = {};
    for (int t = 0; t < 6000; ++t) {
        Shape sh = RandomShape(rng, 6, true);
        const uint32_t count = uint32_t(sh.elems.size());
        RandomValues(rng);
        for (uint32_t &f : gK.flag8) f = rng() % 3 == 0 ? rng() % 2 : rng();
        const bool other = rng() % 20 != 0;
        gK.target = rng() % 20 == 0 ? 0 : P(&F(kTarget));
        gO5.Clear();
        const uint32_t o5 = rng() % 20;
        gO5.Add(o5 == 0 ? 0 : P(&F(kTarget)));
        gO5.Add(o5 == 1 ? P(&F(kEval)) : P(&F(kTarget)));
        gT0.Clear();
        gT4.Clear();
        const uint32_t w0 = rng(), r5 = rng() % 6;
        gT0.Add(w0);
        gT0.Add(r5 < 4 ? w0 : w0 ^ (1 + rng() % 0xffff));
        if (r5 >= 4) {
            const uint32_t w4 = rng();
            gT4.Add(w4);
            gT4.Add(r5 == 4 ? w4 : w4 + 1);
        }
        gT4.Add(P(&F(kEval)));
        const float time = rng() % 10 == 0 ? -float(1 + rng() % 500) / 3.0f : RandomTime(rng, count);
        const uint32_t unused = rng();
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, t % 8, [] {},
                           [](Side &sd, int side) { sd.vt1[18] = side ? Addr(&Face::Apply) : gImgFace[18]; },
                           [&](Side &sd, Blob &out) {
                               out.push_back(Slot<uint32_t(__thiscall *)(void *, float, uint32_t, void *)>(sd.Face1(), 18)(
                                                 sd.Face1(), time, unused, other ? &F(kOther) : nullptr) &
                                             0xff);
                           });
        Same(ctx, r[0], r[1], "Apply", uint32_t(t));
        const bool ret = r[0].size() > 1 && r[0][1];
        if (!other) ++hits[0];
        else if (o5 == 0) ++hits[1];
        else if (!gK.target) ++hits[2];
        else if (o5 == 1) ++hits[3];
        else if (r5 == 5) ++hits[4];
        else {
            if (r5 == 4) ++hits[5];
            if (!count) ++hits[6];
            else if (0.0f > time) ++hits[ret ? 8 : 7];
            else {
                const int index = int(time * 30.0f / 1000.0f);
                const bool lastSet = sh.elems[count - 1] != 0;
                if (index >= int(count) - 1 && lastSet) ++hits[9];
                else ++hits[ret ? 11 : 10];
            }
        }
    }
    CheckPaths(ctx, "Apply", kNames, hits);
}

// ---- The vtable route (lane 261122l: real C++ inheritance) ----
// Every slot of the object's three vtables (primary 3, the cISharedChannel face 29, the frame list 8), called through
// the tables the object carries: the image's (0xe6339c, 0xe633ac, 0xe63424 and the vbtables 0xe63444 at +4 and
// 0xe63450 at +0xa0, as the image's constructor stores them) on the original side, ours (the compiler's:
// tests/anim_keys_uniform_frames_tables.h) on our side, `this` the face the slot belongs to. Unlike the per-slot tests
// above (one slot's adapter in a copy of the image's table, its sibling slots logging fakes), the bodies' calls through
// the object's own tables reach the real bodies on each side (cSharedChannel's fields stand in for the fakes' answers):
// a slot-order mistake, a dropped override, a wrong thunk or a body calling the wrong slot shows here. Primary slot 0
// is the compiler's scalar deleting destructor (flags 0: the object stays in the buffer; the image's constructor builds
// it again after the record). Every list has one frame or more and no null frames (the null paths are the per-slot
// tests'); the texts given to slots 9 and 10 fit the strings' own buffers (RunSide records the object's words raw).
namespace {

// A slot and its stack words, by kind:
//   q an iid, o an out word (0x5e5e5e5e), r the stream (reading), W the stream (writing), R the type record,
//   t a target (or null), w a word, T a text, f a time, O the other channel (Apply's), Z the string fake (slot 20),
//   i an index in range, F a frame, b a bool, 0 the flags 0.
// What it answers: v nothing, d a word, b a bool (al), p a pointer, f a float (st0), R the type record, D destroys.
struct UfCase {
    uint8_t face, slot;
    const char *args;
    char ret;
};
// face 0 the primary (+0), 1 the cISharedChannel face (+0x94), 2 the frame list (+0x9c)
constexpr UfCase kUfCases[] = {
    {1, 0, "qo", 'b'},    {1, 1, "", 'd'},      {1, 2, "", 'd'},   {1, 3, "r", 'd'},  {1, 4, "R", 'R'},
    {1, 5, "W", 'd'},     {1, 6, "", 'd'},      {1, 7, "tw", 'v'}, {1, 8, "w", 'v'},  {1, 9, "T", 'd'},
    {1, 10, "T", 'p'},    {1, 11, "w", 'v'},    {1, 12, "", 'b'},  {1, 13, "", 'v'},  {1, 14, "ffww", 'v'},
    {1, 15, "", 'p'},     {1, 16, "", 'd'},     {1, 17, "fwww", 'b'}, {1, 18, "fwO", 'b'}, {1, 19, "", 'p'},
    {1, 20, "Z", 'd'},    {1, 21, "", 'd'},     {1, 22, "", 'd'},  {1, 23, "", 'p'},  {1, 24, "", 'd'},
    {1, 25, "", 'p'},     {1, 26, "", 'f'},     {1, 27, "", 'b'},  {1, 28, "", 'b'}, // slot 27 returns uint8_t GetFlag()
    {2, 0, "i", 'p'},     {2, 1, "i", 'p'},     {2, 2, "F", 'v'},  {2, 3, "i", 'v'},  {2, 4, "Fw", 'd'},
    {2, 5, "", 'd'},      {2, 6, "", 'f'},      {2, 7, "", 'f'},
    {0, 0, "0", 'D'},     {0, 1, "", 'p'},      {0, 2, "b", 'v'},
};
constexpr unsigned kUfCount = sizeof(kUfCases) / sizeof(kUfCases[0]);

template <class R, size_t... I> R UfCallWords(void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    using Fn = R(__fastcall *)(void *, void *, decltype((void)I, uint32_t())...);
    return reinterpret_cast<Fn>(fn)(self, nullptr, a[I]...);
}
// Slot `slot` of `self`'s own vtable with `n` stack words (thiscall through __fastcall).
template <class R> R UfCallSlot(void *self, unsigned slot, unsigned n, const uint32_t *a)
{
    void *const fn = (*static_cast<void *const *const *>(self))[slot];
    switch (n) {
    case 0: return UfCallWords<R>(fn, self, a, std::make_index_sequence<0>());
    case 1: return UfCallWords<R>(fn, self, a, std::make_index_sequence<1>());
    case 2: return UfCallWords<R>(fn, self, a, std::make_index_sequence<2>());
    case 3: return UfCallWords<R>(fn, self, a, std::make_index_sequence<3>());
    default: return UfCallWords<R>(fn, self, a, std::make_index_sequence<4>());
    }
}

// The object's words after the destructor: all but the strings (their buffers are freed); the vector's words as null
// or not; our side's table words as the image's.
void UfAfterDestroy(const uint8_t *obj, bool ours, Blob &b)
{
    const auto *w = reinterpret_cast<const uint32_t *>(obj);
    for (uint32_t off = 0; off < 0xa4; off += 4) {
        if ((off >= 0x0c && off < 0x4c) || (off >= 0x60 && off < 0x80)) continue;
        const uint32_t v = w[off / 4];
        if (off >= 0x84 && off < 0x90) b.push_back(v != 0);
        else b.push_back(ours ? uniform_frames_tables::VtWord(v) : v);
    }
}

} // namespace

DIFF_TEST(AnimKeys_UniformFrames_Slots, 0x9e5a60)
{
    Init(ctx);
    NewPatch patch;
    Globals globals; // the director's framework (slot 12) is F(0), whose slot 3 makes the frames (Read)
    std::mt19937 rng(0xe5a60);
    static const uint32_t kIids[] = {0x5b1aa57c, 1, 0x5b0aaa74, 0xbb11a53e, 0xfb01a840, 0x5b1aa574, 0, 0x5b1aa57d};
    static const char *const kTexts[] = {"", "ArmL", "spine_twist_up", "l_hand_a"};
    const void *const tables[2][5] = {
        {ctx.image.At(0xe6339c), ctx.image.At(0xe633ac), ctx.image.At(0xe63424), ctx.image.At(0xe63444),
         ctx.image.At(0xe63450)},
        {&uniform_frames_tables::VTF_UfVt, &uniform_frames_tables::VTF_UfFaceVt, &uniform_frames_tables::VTF_UfListVt,
         &uniform_frames_tables::VTF_UfVb, &uniform_frames_tables::VTF_UfListVb}};
    unsigned hits[kUfCount] = {};
    for (int t = 0; t < 40 * int(kUfCount); ++t) {
        const unsigned c = unsigned(t) % kUfCount;
        const UfCase k = kUfCases[c];
        Shape sh = RandomShape(rng, 6, false);
        if (sh.elems.empty()) sh.elems.push_back(uint8_t(1 + rng() % kFrames)), sh.cap = sh.cap ? sh.cap : 1;
        const uint32_t count = uint32_t(sh.elems.size());
        RandomValues(rng);
        for (uint32_t &f : gK.flag8) f = rng() % 3 == 0 ? rng() % 2 : rng();
        gK.components = rng() % 9;
        gK.held = rng() % 3 == 0 ? 0 : P(&F(kHeld));
        // the target's (slots 0 and 4) and the other channel's (slot 5) scripts: Apply's and ForEachBetween's paths
        gT0.Clear(), gT4.Clear(), gO5.Clear();
        // Apply compares the target's and the other's slot 4 words only when their slot 0 words differ
        const uint32_t w0 = rng(), w1 = rng() % 4 ? w0 : rng();
        gT0.Add(w0), gT0.Add(w1);
        if (k.slot == 18 && w1 != w0) gT4.Add(rng() % 4 ? w0 : rng()), gT4.Add(w0);
        // the evaluator: never null for Apply, which uses it unchecked (as its own test has it)
        gT4.Add(k.slot != 18 && rng() % 8 == 0 ? 0 : P(&F(kEval))), gT4.Add(P(&F(kEval)));
        gO5.Add(rng() % 8 == 0 ? 0 : P(&F(kTarget))), gO5.Add(P(&F(kTarget)));
        // Read's stream words: cSharedChannel's four, the frame count, the flag
        gS10.Clear();
        for (int i = 0; i < 4; ++i) gS10.Add(rng() % 3 == 0 ? rng() % 2 : rng());
        gS10.Add(rng() % 4 == 0 ? 0 : 1 + rng() % 5);
        gS10.Add(rng() % 3 == 0 ? 0 : rng());
        // cSharedChannel's fields (the same on both sides)
        const uint32_t crc1 = rng(), crc2 = rng(), word = rng() % 3 == 0 ? rng() % 2 : rng();
        // Read, Write, IsConstant and Collapse (face 1 slots 3, 5, 12, 13) use the target with no null check when there
        // are frames, as their own tests have it: there a channel with frames always has a target
        const bool needsTarget = k.face == 1 && (k.slot == 3 || k.slot == 5 || k.slot == 12 || k.slot == 13);
        const uint32_t target = !needsTarget && rng() % 6 == 0 ? 0 : P(&F(kTarget));
        const uint8_t flag = uint8_t(rng() % 3 == 0 ? rng() : rng() % 2);
        // the arguments, the same on both sides
        uint32_t a[4] = {};
        unsigned n = 0;
        for (const char *p = k.args; *p; ++p, ++n) {
            uint32_t &w = a[n];
            switch (*p) {
            case 'q': w = rng() % 4 == 0 ? rng() : kIids[rng() % 8]; break;
            case 'o': w = 0; break; // the out word's address, per side
            case 'r':
            case 'W': w = P(&F(kStream)); break;
            case 'R': w = 0; break; // the record's address, per side
            case 't': w = rng() % 4 == 0 ? 0 : P(&F(kTarget)); break;
            case 'w': w = rng() % 3 == 0 ? rng() % 2 : rng(); break;
            case 'T': w = P(kTexts[rng() % 4]); break;
            case 'f': w = FloatBits(RandomTime(rng, count)); break;
            case 'O': w = rng() % 10 == 0 ? 0 : P(&F(kOther)); break;
            case 'Z': w = P(&F(kOther)); break;
            case 'i': w = rng() % count; break;
            case 'F': w = P(&F(kFrame0 + rng() % kFrames)); break;
            case 'b': w = rng() % 2; break;
            case '0': w = 0; break;
            default: std::abort(); // a test bug
            }
        }
        const bool destroys = k.ret == 'D';
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(
                s, sh, -1,
                [&] {
                    if (k.face == 1 && k.slot == 3) ReadStream();
                    if (k.face == 1 && k.slot == 5) WriteStream();
                    F(kOther).Set(16, "p", 0x1616u); // the string slot 20 copies the swapped name into
                    F(kHeld).Set(6, "", 0x6006u);    // the owner's slot 6, GetOwnerInfo's answer (face slot 6)
                },
                [&](Side &sd, int side) {
                    uint8_t *o = sd.obj;
                    *reinterpret_cast<const void **>(o) = tables[side][0];
                    *reinterpret_cast<const void **>(o + 0x94) = tables[side][1];
                    *reinterpret_cast<const void **>(o + 0x9c) = tables[side][2];
                    *reinterpret_cast<const void **>(o + 4) = tables[side][3];
                    *reinterpret_cast<const void **>(o + 0xa0) = tables[side][4];
                    const uint32_t refs = 3, owner = P(&F(kHeld));
                    std::memcpy(o + 8, &refs, 4);
                    std::memcpy(o + 0x4c, &crc1, 4);
                    std::memcpy(o + 0x50, &crc2, 4);
                    std::memcpy(o + 0x54, &target, 4);
                    std::memcpy(o + 0x58, &owner, 4);
                    std::memcpy(o + 0x5c, &word, 4);
                    o[0x80] = flag;
                },
                [&](Side &sd, Blob &out) {
                    uint8_t *o = sd.obj;
                    uint32_t words[4];
                    std::memcpy(words, a, sizeof(words));
                    uint32_t outWord = 0x5e5e5e5e;
                    SharedChannelTypeName rec = {reinterpret_cast<void *>(0x11111111), 0x22222222, 0x33333333};
                    for (unsigned i = 0; k.args[i]; ++i) {
                        if (k.args[i] == 'o') words[i] = P(&outWord);
                        if (k.args[i] == 'R') words[i] = P(&rec);
                    }
                    void *self = k.face == 0 ? static_cast<void *>(o) : static_cast<void *>(o + (k.face == 1 ? 0x94 : 0x9c));
                    switch (k.ret) {
                    case 'f': out.push_back(FloatBits(UfCallSlot<float>(self, k.slot, n, words))); break;
                    case 'b': out.push_back(UfCallSlot<uint32_t>(self, k.slot, n, words) & 0xff); break;
                    case 'd': out.push_back(UfCallSlot<uint32_t>(self, k.slot, n, words)); break;
                    case 'p': out.push_back(Norm(UfCallSlot<uint32_t>(self, k.slot, n, words))); break;
                    case 'R': {
                        out.push_back(UfCallSlot<uint32_t>(self, k.slot, 1, words) == P(&rec));
                        out.push_back(rec.typeId);
                        out.push_back(rec.count);
                        const auto *str = static_cast<const uint8_t *>(rec.name);
                        out.push_back(vtpair::IsTable(vtpair::WordAt(str), 0xd9b470));
                        out.push_back(Hash(reinterpret_cast<const std::string *>(str + 4)->c_str()));
                        uint32_t refs;
                        std::memcpy(&refs, str + 0x1c, 4);
                        out.push_back(refs);
                        // released through its own vtable (refs 1 to 0 frees both blocks)
                        gArmed = false;
                        reinterpret_cast<uint32_t(__thiscall *)(const void *)>(
                            (*reinterpret_cast<void *const *const *>(str))[2])(str);
                        break;
                    }
                    case 'D':
                        UfCallSlot<uint32_t>(self, k.slot, n, words);
                        UfAfterDestroy(o, s == 1, out);
                        gCtor(o, 1); // built again (the image's tables) for RunSide's record and destructor
                        break;
                    default: UfCallSlot<uint32_t>(self, k.slot, n, words); break;
                    }
                    for (unsigned i = 0; k.args[i]; ++i)
                        if (k.args[i] == 'o') out.push_back(NormOut(outWord));
                    if (s == 1 && !destroys) uniform_frames_tables::MapTables(o);
                });
        ++ctx.cases;
        ++hits[c];
        char what[48];
        std::snprintf(what, sizeof(what), "Slots: face %u slot %u", k.face, k.slot);
        Same(ctx, r[0], r[1], what, uint32_t(t));
    }
    for (unsigned c = 0; c < kUfCount; ++c)
        if (hits[c] < 40) ctx.Fail("Slots: face %u slot %u ran %u times", kUfCases[c].face, kUfCases[c].slot, hits[c]);
}
