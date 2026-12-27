// Differential tests for cTSCtrlCreator (src/ui/cTSCtrlCreator.h / .cpp): a whole standalone-shape class.
//   cITSCtrlCreator +0 (0xde8374, 4 slots with the deleting destructor), cIGZCtrlCreator +4 (0xde8388, 10 slots),
//   sizeof 0x10.
//
// Covered RVAs (all verified through our vtables and factory):
//   0x679077 Create, 0x678fca ctor, 0x678fee dtor, 0x679034 deleting dtor, 0x6791cb QI (thunk 0x6791e3 on +4),
//   0x67922c Release (and the folded AddRef 0x145260), 0x6790a9 GetClassId, 0x6790af OnAdd, 0x6791be OnRemove,
//   0x679053 CreateControl, 0x1474b0 slot 7 (folded), 0x3a5990 slot 8 (folded), 0x67906f slot 9,
//   0x679450 type dispatcher, 0x679249 / 0x6795db plain controls, 0x6792b3 list box, 0x679333 generic window,
//   0x679642 system colour set, 0x67968a background from colour.
//
// The control manager, the controls and the window are recording fakes behind raw vtables; GetSysColorBrush and
// GetSysColor (IAT 0xd9a5b4 / 0xd9a5b8) are fakes too. Original and ours run the same random scripts: the logs of
// every call the fakes see, every result and the heap block count must be identical.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "ui/cTSCtrlCreator.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

const vtpair::Entry kPairs[] = {
    {"cTSCtrlCreator", 0xde8374, &cTSCtrlCreator::OwnVTable},
    {"cTSCtrlCreator+4", 0xde8388, &cTSCtrlCreator::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kPairs);

using Word = uint32_t;
std::vector<Word> gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0, Word d = 0)
{
    gLog.insert(gLog.end(), {tag, a, b, c, d});
}

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}
void __cdecl TestGameDelete(void *p, uint32_t size) { ::operator delete(p, size); }

template <typename R, typename... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt;
    std::memcpy(&vt, face, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

// ---- fakes ----

struct Fake {
    void **vt;
    Word tag;
    int refs;
};
void *gFrameworkVt[16], *gManagerVt[64], *gControlVt[96], *gWindowVt[128];
Fake gFramework{gFrameworkVt, 1, 1000}, gManager{gManagerVt, 2, 1000}, gControl{gControlVt, 3, 1000},
    gWindow{gWindowVt, 4, 1000};

struct Config {
    bool service = true;     // the framework answers the control-manager query
    bool createOk = true;    // CreateDefaultControl succeeds
    bool qiOk = true;        // the control answers QueryInterface
    bool hasWindow = true;   // GetWindow gives a window
    uint32_t brushNullMask = 0; // bit n: GetSysColorBrush(n) fails
} gCfg;

#define FAKE __fastcall
Word FAKE FwQuery(Fake *self, void *, Word a, Word b, void **out)
{
    Emit(0x10, self->tag, a, b);
    if (gCfg.service) *out = &gManager;
    return gCfg.service;
}
Word FAKE AddRef(Fake *self, void *)
{
    Emit(0x11, self->tag, ++self->refs);
    return Word(self->refs);
}
Word FAKE Release(Fake *self, void *)
{
    Emit(0x12, self->tag, --self->refs);
    return Word(self->refs);
}
Word FAKE MgrGetColor(Fake *, void *, Word id, uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = uint8_t(id);
    *g = uint8_t(id >> 8);
    *b = uint8_t(id >> 16);
    Emit(0x20, id);
    return 1;
}
Word FAKE MgrSetColor(Fake *, void *, Word id, Word r, Word g, Word b)
{
    Emit(0x21, id, r & 0xff, g & 0xff, b & 0xff);
    return 1;
}
Word FAKE MgrCreate(Fake *, void *, Word type, Word iid, void **out)
{
    Emit(0x22, type, iid, *out ? 1u : 0u, gCfg.createOk);
    if (!gCfg.createOk) return 0;
    ++gControl.refs; // the control is handed out with a reference
    *out = &gControl;
    return 1;
}
Word FAKE CtlQuery(Fake *, void *, Word iid, void **out)
{
    Emit(0x30, iid);
    if (!gCfg.qiOk) return 0;
    if (iid == 0x5386d516 || iid == 0x4132242b) { // the interfaces the creator calls through
        ++gControl.refs;
        *out = &gControl;
    } else
        *out = reinterpret_cast<void *>(Word(0x7000) + (iid & 0xff));
    return 1;
}
void *FAKE CtlGetWindow(Fake *, void *)
{
    Emit(0x31);
    return gCfg.hasWindow ? &gWindow : nullptr;
}
Word FAKE CtlSetGenFlag(Fake *, void *, Word mask, Word on)
{
    Emit(0x32, mask, on & 0xff);
    return 1;
}
void FAKE CtlSetPost(Fake *, void *, Word on) { Emit(0x33, on & 0xff); }
void FAKE WinSetBack(Fake *, void *, Word r, Word g, Word b) { Emit(0x40, r & 0xff, g & 0xff, b & 0xff); }

void *__stdcall FakeGetSysColorBrush(int idx)
{
    Emit(0x50, Word(idx));
    return (gCfg.brushNullMask >> idx & 1) ? nullptr : reinterpret_cast<void *>(0x1000 + idx);
}
Word __stdcall FakeGetSysColor(int idx)
{
    Emit(0x51, Word(idx));
    return 0x00a1b2c3u ^ (Word(idx) * 0x010101u);
}

struct IatPatch {
    void **slot;
    void *old;
    IatPatch(difftest::Context &ctx, uint32_t rva, const void *fake) : slot(ctx.image.At<void *>(rva)), old(*slot)
    {
        *slot = const_cast<void *>(fake);
    }
    ~IatPatch() { *slot = old; }
    IatPatch(const IatPatch &) = delete;
};

void SetupFakes()
{
    std::memset(gFrameworkVt, 0, sizeof(gFrameworkVt));
    std::memset(gManagerVt, 0, sizeof(gManagerVt));
    std::memset(gControlVt, 0, sizeof(gControlVt));
    std::memset(gWindowVt, 0, sizeof(gWindowVt));
    gFrameworkVt[5] = reinterpret_cast<void *>(&FwQuery);
    for (auto *vt : {gManagerVt, gControlVt, gWindowVt, gFrameworkVt}) {
        vt[1] = reinterpret_cast<void *>(&AddRef);
        vt[2] = reinterpret_cast<void *>(&Release);
    }
    gManagerVt[31] = reinterpret_cast<void *>(&MgrGetColor);
    gManagerVt[33] = reinterpret_cast<void *>(&MgrSetColor);
    gManagerVt[42] = reinterpret_cast<void *>(&MgrCreate);
    gControlVt[0] = reinterpret_cast<void *>(&CtlQuery);
    gControlVt[3] = reinterpret_cast<void *>(&CtlGetWindow);
    gControlVt[6] = reinterpret_cast<void *>(&CtlSetGenFlag);
    gControlVt[63] = reinterpret_cast<void *>(&CtlSetPost);
    gWindowVt[120] = reinterpret_cast<void *>(&WinSetBack);
    gFramework.refs = gManager.refs = gControl.refs = gWindow.refs = 1000;
}

// The control types the dispatcher knows, and some it does not.
const Word kTypes[] = {0x88963e15, 0x68963e21, 0x68963e48, 0xa8963e4b, 0xc8963e1d, 0xe8963e24, // plain, make iid 0x8810
                       0x28963e2c, 0x48963e30, 0x48963e33, 0x68963e45, 0xc8963e3c, 0xe8963e41, 0xe8963e4d, // plain, iid 1
                       0x28963e36,                                                                         // list box
                       0x88963e39,                                                                         // generic window
                       0x48963e28, 0, 0x88963e14, 0x88963e16, 0xdeadbeef};
const Word kIids[] = {1, 0x8810, 0x4132242b, 0x5386d516, 0xa2ed067f, 0x2786ddc5, 0x12345678};

void ReportDiff(difftest::Context &ctx, const char *name, const std::vector<Word> &a, const std::vector<Word> &b)
{
    size_t n = a.size() < b.size() ? a.size() : b.size(), first = n;
    for (size_t i = 0; i < n; ++i)
        if (a[i] != b[i]) {
            first = i;
            break;
        }
    char buf[400];
    int len = 0;
    for (size_t i = first >= 6 ? first - 6 : 0; i < first + 6 && i < n; ++i)
        len += snprintf(buf + len, sizeof(buf) - len, "%s%x/%x", i == first ? " >>" : " ", a[i], b[i]);
    ctx.Fail("%s: logs differ at %zu (orig %zu words, ours %zu):%s", name, first, a.size(), b.size(), buf);
}

using CreateFn = void *(__cdecl *)();

} // namespace

DIFF_TEST(CtrlCreator_LifecycleAndQI, 0x679077)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    std::vector<Word> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        SetupFakes();
        gLog.reserve(1u << 20);
        difftest::AllocationCounter heap;
        std::mt19937 gen(5);
        for (int i = 0; i < 40; ++i) {
            void *c = side == 0 ? ctx.Original<CreateFn>(0x679077)() : static_cast<void *>(cTSCtrlCreator::Create());
            gLog.push_back(c ? 1u : 0u);
            void *face4 = static_cast<uint8_t *>(c) + 4;
            gLog.push_back(CallSlot<Word>(c, 1)); // AddRef: count 1
            for (Word iid : {Word(1), Word(0x2786ddc5), Word(0xa2ed067f), Word(0x5386d516), Word(gen())}) {
                for (void *face : {c, face4}) {
                    void *out = reinterpret_cast<void *>(0xcafe);
                    Word r = CallSlot<bool>(face, 0, iid, &out);
                    gLog.insert(gLog.end(), {r, r ? Word(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(c)) : 0u});
                    gLog.push_back(CallSlot<Word>(face, 1));
                }
            }
            // A null out pointer: a miss answers false, the known ids do not touch it.
            if (i % 4 == 0) gLog.push_back(CallSlot<bool>(c, 0, Word(0x12345), static_cast<void **>(nullptr)));
            gLog.push_back(CallSlot<Word>(face4, 3)); // GetClassId
            gLog.push_back(CallSlot<bool>(face4, 7, gen(), gen()));
            gLog.push_back(Word(reinterpret_cast<uintptr_t>(CallSlot<const char *>(face4, 8)) != 0));
            const char *a = CallSlot<const char *>(face4, 8);
            const char *b = CallSlot<const char *>(face4, 9, gen());
            gLog.push_back(a == b);
            gLog.push_back(Word(a ? a[0] : 7));
            // Drop every reference but the last, through both faces; the last one deletes.
            while (true) {
                Word left = CallSlot<Word>(i % 2 ? face4 : c, 2);
                gLog.push_back(left);
                if (left == 0) break;
            }
            gLog.push_back(Word(heap.Blocks()));
        }
        // The deleting destructor slot, directly.
        for (int i = 0; i < 4; ++i) {
            void *c = side == 0 ? ctx.Original<CreateFn>(0x679077)() : static_cast<void *>(cTSCtrlCreator::Create());
            CallSlot<void>(c, 3, 1u);
            gLog.push_back(Word(heap.Blocks()));
        }
        gLog.push_back(Word(heap.Blocks()));
        logs[side] = gLog;
    }
    ++ctx.cases;
    if (logs[0] != logs[1]) ReportDiff(ctx, "CtrlCreator_LifecycleAndQI", logs[0], logs[1]);
}

DIFF_TEST(CtrlCreator_OnAddCreateControl, 0x6790af)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    IatPatch brush(ctx, 0xd9a5b4, reinterpret_cast<const void *>(&FakeGetSysColorBrush));
    IatPatch color(ctx, 0xd9a5b8, reinterpret_cast<const void *>(&FakeGetSysColor));
    uint32_t *service = ctx.image.At<uint32_t>(0x10c9378);
    const uint32_t savedService = *service;
    std::vector<Word> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        SetupFakes();
        gLog.reserve(1u << 20);
        difftest::AllocationCounter heap;
        std::mt19937 gen(77);
        for (int i = 0; i < 300; ++i) {
            // Every independent switch varies on its own: the seed mixes them, i alone would correlate them.
            gCfg.service = gen() % 4 != 0;
            gCfg.createOk = gen() % 4 != 0;
            gCfg.qiOk = gen() % 3 != 0;
            gCfg.hasWindow = gen() % 4 != 0;
            gCfg.brushNullMask = (gen() % 5 == 0) ? gen() : 0;
            *service = (gen() % 8 == 0) ? 0 : Word(reinterpret_cast<uintptr_t>(&gFramework));
            void *c = side == 0 ? ctx.Original<CreateFn>(0x679077)() : static_cast<void *>(cTSCtrlCreator::Create());
            void *face4 = static_cast<uint8_t *>(c) + 4;
            CallSlot<Word>(c, 1);
            // CreateControl before the manager is held, then OnAdd (sometimes twice), the controls, OnRemove.
            const int phases = int(gen() % 3);
            for (int phase = 0; phase < 3; ++phase) {
                if (phase == 0 && phases == 0) {
                    // nothing held yet
                } else {
                    Word added = CallSlot<bool>(face4, 4);
                    gLog.push_back(added);
                    if (gen() % 4 == 0) gLog.push_back(CallSlot<bool>(face4, 4)); // a second OnAdd
                }
                const int n = 4 + int(gen() % 8);
                for (int k = 0; k < n; ++k) {
                    Word type = kTypes[gen() % (sizeof(kTypes) / sizeof(kTypes[0]))];
                    Word iid = kIids[gen() % (sizeof(kIids) / sizeof(kIids[0]))];
                    void *out = reinterpret_cast<void *>(0xabcd);
                    Word r = CallSlot<bool>(face4, 6, type, iid, &out);
                    gLog.push_back(r);
                    gLog.push_back(Word(reinterpret_cast<uintptr_t>(out)));
                }
                gLog.push_back(CallSlot<bool>(face4, 5)); // OnRemove
                gLog.push_back(Word(gManager.refs));
                gLog.push_back(Word(gControl.refs));
            }
            while (CallSlot<Word>(c, 2) != 0) {
            }
            gLog.push_back(Word(heap.Blocks()));
        }
        logs[side] = gLog;
    }
    *service = savedService;
    ++ctx.cases;
    if (logs[0] != logs[1]) ReportDiff(ctx, "CtrlCreator_OnAddCreateControl", logs[0], logs[1]);
}
