// Differential test for CheckAttribute (0x57ee10), the helper GenericSimCall (0x58bc50) reaches through gscorig. The original
// and ours run on the same drawn world: a fake game-state controller (its lot-transition block, busy answer, lot-info
// object), TS globals, family manager and family, simulator, service, neighborhood manager and message server, each logging
// its calls and arguments. The message server records what a sent or posted message holds (type, flags, data words, string,
// counted object). A family missing for the transition's lot makes the call throw the short 0x9a, which both sides must.
#include "code_patch.h"
#include "difftest.h"
#include "simantics/PrimGenericSimCallHelpers.h"
#include "ts_services_fixture.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"

namespace {

constexpr uint32_t kRva = 0x57ee10;
constexpr unsigned kSlots = 64;

std::vector<uint32_t> gLog;

struct Fake {
    void **vt;
    uint32_t id;
    std::array<uint32_t, kSlots> ret;
};

enum Id : uint32_t { kCtrl = 1, kServer, kGlobals, kFamMgr, kFamily, kSim, kSvc, kLotInfo, kLotSub, kNbhMgr, kNbhObj, kCount };
Fake gFakes[kCount];
void *gVts[kCount][kSlots];

// One word per fake pointer, so the log does not hold addresses.
uint32_t Norm(uint32_t v)
{
    for (uint32_t i = 1; i < kCount; ++i)
        if (v == reinterpret_cast<uint32_t>(&gFakes[i])) return 0xf0000000u | i;
    return v;
}

struct LotTransition {
    uint16_t active;
    uint16_t pad;
    int32_t a;
    int32_t lot;
    int32_t b;
    uint8_t flag;
    uint8_t pad2[3];
};
LotTransition gInfo;

uint32_t Enter(Fake *self, uint32_t slot, uint32_t args, const uint32_t *argv)
{
    gLog.push_back((self->id << 8) | slot);
    for (uint32_t i = 0; i < args; ++i) gLog.push_back(Norm(argv[i]));
    return self->ret[slot];
}

template <unsigned S> uint32_t __fastcall S0(Fake *self, void *) { return Enter(self, S, 0, nullptr); }
template <unsigned S> uint32_t __fastcall S1(Fake *self, void *, uint32_t a) { return Enter(self, S, 1, &a); }
template <unsigned S> uint32_t __fastcall S2(Fake *self, void *, uint32_t a, uint32_t b)
{
    const uint32_t v[2] = {a, b};
    return Enter(self, S, 2, v);
}

uint32_t __fastcall GetTransition(Fake *self, void *, LotTransition *out)
{
    Enter(self, 28, 0, nullptr);
    *out = gInfo;
    return 0;
}
uint32_t __fastcall SetTransition(Fake *self, void *, const LotTransition *info)
{
    Enter(self, 29, 0, nullptr);
    gLog.push_back(info->active);
    gLog.push_back(static_cast<uint32_t>(info->a));
    gLog.push_back(static_cast<uint32_t>(info->lot));
    gLog.push_back(static_cast<uint32_t>(info->b));
    gLog.push_back(info->flag);
    return 0;
}

void LogMessage(const char *how, cRZMessage2Standard *m)
{
    gLog.push_back(how[7] == 'S' ? 0x5e4du : 0x9057u);
    gLog.push_back(m->mType);
    gLog.push_back(m->mFlags);
    for (uint32_t w : m->mData) gLog.push_back(w);
    gLog.push_back(Norm(reinterpret_cast<uint32_t>(m->mObject)));
    gLog.push_back(Norm(reinterpret_cast<uint32_t>(m->mExtra)));
    if (m->mString) {
        const char *text = m->mString->ToChar();
        for (; *text; ++text) gLog.push_back(static_cast<uint8_t>(*text));
    }
    gLog.push_back(0xe0d0u);
}
uint32_t __fastcall ServerSend(Fake *self, void *, cRZMessage2Standard *m)
{
    Enter(self, 3, 0, nullptr);
    LogMessage("MessageSend", m);
    return self->ret[3];
}
uint32_t __fastcall ServerPost(Fake *self, void *, cRZMessage2Standard *m, uint32_t urgent)
{
    Enter(self, 4, 1, &urgent);
    LogMessage("MessagePost", m);
    return self->ret[4];
}

template <unsigned... I> void FillSlots(std::integer_sequence<unsigned, I...>, void **vt, const std::array<uint8_t, kSlots> &arity)
{
    ((vt[I] = arity[I] == 0   ? reinterpret_cast<void *>(&S0<I>)
              : arity[I] == 1 ? reinterpret_cast<void *>(&S1<I>)
                              : reinterpret_cast<void *>(&S2<I>)),
     ...);
}

void Build(uint32_t id, std::initializer_list<std::pair<unsigned, uint8_t>> arities)
{
    std::array<uint8_t, kSlots> arity{};
    for (auto [slot, n] : arities) arity[slot] = n;
    FillSlots(std::make_integer_sequence<unsigned, kSlots>(), gVts[id], arity);
    gFakes[id].vt = gVts[id];
    gFakes[id].id = id;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Outcome {
    std::vector<uint32_t> log;
    uint32_t result = 0;
    int thrown = -1;
    bool operator==(const Outcome &o) const { return log == o.log && result == o.result && thrown == o.thrown; }
};

} // namespace

DIFF_TEST(GscHelpers_CheckAttribute, kRva)
{
    using Fn = uint8_t(__cdecl *)(int32_t, int32_t);
    Fn original = ctx.Original<Fn>(kRva);
    Fn ours = &gschelpers::GscHelperAdapters::CheckAttribute;

    svcfx::AllocatorScope allocator; // the messages' blocks (RZMemory), made and freed through the game's allocator service

    Build(kCtrl, {{28, 1}, {29, 1}});
    gVts[kCtrl][28] = reinterpret_cast<void *>(&GetTransition);
    gVts[kCtrl][29] = reinterpret_cast<void *>(&SetTransition);
    Build(kServer, {});
    gVts[kServer][3] = reinterpret_cast<void *>(&ServerSend);
    gVts[kServer][4] = reinterpret_cast<void *>(&ServerPost);
    Build(kGlobals, {});
    Build(kFamMgr, {{10, 1}});
    Build(kFamily, {{45, 1}, {54, 1}, {56, 1}});
    Build(kSim, {});
    Build(kSvc, {});
    Build(kLotInfo, {});
    Build(kLotSub, {{23, 1}, {24, 1}});
    Build(kNbhMgr, {{9, 1}});
    Build(kNbhObj, {});

    struct Cell {
        void **p;
        uint32_t saved;
        Cell(difftest::Context &c, uint32_t rva, const void *value) : p(c.image.At<void *>(rva)), saved(*reinterpret_cast<uint32_t *>(p))
        {
            *p = const_cast<void *>(value);
        }
        void Set(const void *value) { *p = const_cast<void *>(value); }
        ~Cell() { *reinterpret_cast<uint32_t *>(p) = saved; }
    };
    Cell globalsCell(ctx, 0x10cc288, &gFakes[kGlobals]);
    Cell ctrlCell(ctx, 0x10cc2a8, &gFakes[kCtrl]);
    Cell svcCell(ctx, 0x10cc290, &gFakes[kSvc]);
    Cell serverCell(ctx, 0x10f519c, &gFakes[kServer]);
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    auto run = [&](Fn fn, int32_t a, int32_t b) {
        Outcome out;
        gLog.clear();
        gLog.reserve(512);
        try {
            out.result = fn(a, b);
        } catch (const int16_t &code) {
            out.thrown = code;
        }
        out.log = gLog;
        return out;
    };

    std::mt19937 rng(kRva);
    const auto pick = [&](std::initializer_list<uint32_t> values) {
        return *(values.begin() + rng() % values.size());
    };
    for (int i = 0; i < 4000; ++i) {
        for (Fake &f : gFakes) f.ret.fill(0);
        gInfo = {};
        gInfo.active = static_cast<uint16_t>(pick({0, 1, 1, 0x100, 0xff01}));
        gInfo.a = static_cast<int32_t>(pick({0, 7, 0x1234, 0xfffffff0u}));
        gInfo.lot = static_cast<int32_t>(pick({0, 5, 7, 0x1234, 99}));
        gInfo.b = static_cast<int32_t>(rng());
        gInfo.flag = static_cast<uint8_t>(pick({0, 1, 2, 3}));
        Fake &ctrl = gFakes[kCtrl];
        ctrl.ret[25] = pick({0, 1, 1, 0x100, 0xffffff01u});
        ctrl.ret[10] = reinterpret_cast<uint32_t>(&gFakes[kLotInfo]);
        gFakes[kServer].ret[3] = pick({0, 1});
        gFakes[kServer].ret[4] = pick({0, 1});
        gFakes[kGlobals].ret[3] = reinterpret_cast<uint32_t>(&gFakes[kSim]);
        gFakes[kGlobals].ret[8] = reinterpret_cast<uint32_t>(&gFakes[kNbhMgr]);
        gFakes[kGlobals].ret[9] = reinterpret_cast<uint32_t>(&gFakes[kFamMgr]);
        gFakes[kFamMgr].ret[10] = pick({0, 1, 1, 1, 1}) ? reinterpret_cast<uint32_t>(&gFakes[kFamily]) : 0u;
        gFakes[kFamily].ret[44] = pick({0, 3, 5});
        gFakes[kFamily].ret[46] = pick({0, 0, 11, 12});
        gFakes[kSim].ret[29] = rng();
        gFakes[kSvc].ret[8] = pick({0, 1, 2, 3, 0xffffff01u});
        gFakes[kLotInfo].ret[4] = reinterpret_cast<uint32_t>(&gFakes[kLotSub]);
        gFakes[kLotInfo].ret[18] = pick({0, 3, 5});
        gFakes[kLotInfo].ret[32] = pick({5, 5, 4, 0});
        gFakes[kLotSub].ret[24] = pick({0, 1, 0x100, 0xffffff01u});
        gFakes[kNbhMgr].ret[9] = pick({0, 1}) ? reinterpret_cast<uint32_t>(&gFakes[kNbhObj]) : 0u;
        svcCell.Set(pick({0, 1, 1}) ? static_cast<const void *>(&gFakes[kSvc]) : nullptr);
        const int32_t a = static_cast<int32_t>(pick({0, 0, 7, 0x1234, 99, 5, 0xfffffff0u, 42}));
        const int32_t b = static_cast<int32_t>(pick({0, 4, 0x77, 0xffffffffu}));

        const Outcome o = run(original, a, b);
        const Outcome u = run(ours, a, b);
        ++ctx.cases;
        if (!(o == u)) {
            size_t at = 0;
            while (at < o.log.size() && at < u.log.size() && o.log[at] == u.log[at]) ++at;
            ctx.Fail("case %d (a=%d b=%d): result %u/%u thrown %d/%d, call logs %zu/%zu words, first difference at word %zu (%x / %x)", i,
                     a, b, o.result, u.result, o.thrown, u.thrown, o.log.size(), u.log.size(), at,
                     at < o.log.size() ? o.log[at] : 0xdeadu, at < u.log.size() ? u.log[at] : 0xdeadu);
            break;
        }
    }
}
