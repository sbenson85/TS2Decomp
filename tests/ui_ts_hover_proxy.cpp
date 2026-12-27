// Differential tests for cTSHoverProxyFilter (src/ui/cTSHoverProxyFilter.*, standalone shape): the constructor 0x7417fb
// (the hooked entry), QueryInterface 0x743f16, Release 0x743f8d and the message filter 0x7429b6. AddRef is the folded
// 0x146a40 (reached through the vtable on both sides).
//
// The original side is the original constructor on game memory; ours is the hooked adapter's object. One script of
// operations is run on both: QueryInterface, AddRef, Release, and the filter's mouse enter / exit messages. The world is
// five fakes: the window (QueryInterface for the button face, GetCaption, GetScreenArea, IsAncestorOf), the button face
// (GetTooltip, IsStyleSet), another window, and the message server (whose MessageSend logs the message and fills in the
// tooltip request's id).
#include "code_patch.h"
#include "difftest.h"
#include "free_scope.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "rz/cRZString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSHoverProxyFilter.h"

#include <new>
#include <random>

namespace ui_hover_proxy_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using Filter = cTSHoverProxyFilter;

constexpr uint32_t kTag = 0x7e500000;
enum : unsigned { kWindow = 1, kButton, kOther, kServer };
constexpr uint32_t kMessageServerCell = 0x10f5198; // the cache cell of GetMessageServer 0x9c5ab4

const void *OwnVTable()
{
    static alignas(Filter) unsigned char storage[sizeof(Filter)];
    auto *sample = ::new (storage) Filter(nullptr);
    const void *vt = nullptr;
    std::memcpy(&vt, static_cast<cIGZWinMessageFilter *>(sample), sizeof(vt)); // object-representation read of vptr
    return vt;
}
const vtpair::Entry kPairs[] = {{"cTSHoverProxyFilter", Filter::kVTable, &OwnVTable}};
REGISTER_VT_PAIRS(kPairs);

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// The world's knobs, drawn per case.
struct World {
    bool hasButton;
    bool serverTakes;
    bool style1, style2;
    bool ancestor;
    int32_t area[4];
} gWorld;
cRZString gCaption, gTip;

uint32_t WindowQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (a[0] != cIGZWinBtn::kIID || !gWorld.hasButton) return 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = svcfx::P(&F(kButton));
    return 1;
}
uint32_t WindowArea(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gWorld.area, sizeof(gWorld.area));
    return 0;
}
uint32_t ButtonTooltip(Obj *, uint32_t *a)
{
    *reinterpret_cast<cIGZString *>(uintptr_t(a[0])) = gTip; // slot 16
    return 0;
}
uint32_t ButtonStyle(Obj *, uint32_t *a)
{
    return a[0] == cIGZWinBtn::kStyleTooltipFlag1 ? gWorld.style1 : gWorld.style2;
}
uint32_t ServerSend(Obj *, uint32_t *a)
{
    const auto *message = reinterpret_cast<const cGZMessage *>(uintptr_t(a[0]));
    Ev(message->mId);
    Ev(message->mNumber);
    Ev(message->mData3);
    if (message->mId == Filter::kShowTooltipMessage) {
        auto *request = reinterpret_cast<GZWinTooltipRequest *>(uintptr_t(message->mData1));
        Ev(request->version);
        Ev(request->flags);
        Ev(request->text->Strlen());
        for (int32_t v : request->area) Ev(uint32_t(v));
        for (uint32_t v : request->color) Ev(v);
        request->id = 0x1000 + uint32_t(gRng() & 0xff);
    } else {
        Ev(message->mData1);
    }
    return gWorld.serverTakes;
}

uint32_t *NewObject(int side, difftest::Context &ctx)
{
    auto *mem = static_cast<uint32_t *>(::operator new(Filter::kSize));
    auto *window = reinterpret_cast<cIGZWin *>(Draw(8) == 0 ? nullptr : &F(kWindow));
    if (side == 0) {
        using Fn = void *(__thiscall *)(void *, void *);
        ctx.Original<Fn>(0x7417fb)(mem, window);
    } else {
        ::new (mem) Filter(window);
    }
    svcfx::AddRange(mem, Filter::kSize, kTag);
    return mem;
}

} // namespace ui_hover_proxy_test

using namespace ui_hover_proxy_test;

DIFF_TEST(HoverProxy_Run, 0x7429b6)
{
    // Also reached: 0x7417fb (constructor), 0x743f16 (QueryInterface), 0x743f8d (Release).
    svcfx::Globals globals;
    globals.Set(kMessageServerCell, &F(kServer));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            gRng.seed(seed);
            gWorld = {Draw(4) != 0, Draw(4) != 0, Draw(2) != 0, Draw(2) != 0, Draw(2) != 0,
                      {int32_t(Draw(50)), int32_t(Draw(50)), int32_t(Draw(50)), int32_t(Draw(50))}};
            gCaption = Draw(3) == 0 ? "" : "caption";
            gTip = Draw(3) == 0 ? "" : "tip";
            F(kWindow).Set(0, "dx", 0u, &WindowQuery);
            F(kWindow).Set(27, "p", 0u, [](Obj *, uint32_t *) -> uint32_t { return gWorld.ancestor; });
            F(kWindow).Set(58, "x", 0u, &WindowArea);
            F(kWindow).Set(89, 0, &gCaption);
            F(kButton).Set(36, "x", 0u, &ButtonTooltip);
            F(kButton).Set(4, "d", 0u, &ButtonStyle);
            F(kServer).Set(3, "x", 0u, &ServerSend);
            uint32_t *mem = NewObject(side, ctx);
            auto *filter = reinterpret_cast<Filter *>(mem);
            Blob &b = results[side];
            using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
            using RefFn = uint32_t(__thiscall *)(void *);
            using MsgFn = bool(__thiscall *)(void *, void *, void *);
            bool alive = true;
            for (int step = 0; step < 6 && alive; ++step) {
                const unsigned op = Draw(5);
                if (op == 0) {
                    void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
                    const uint32_t iid = Draw(2) ? cIGZWinMessageFilter::kIid : 0x1234 + Draw(3);
                    const bool r = side ? filter->QueryInterface(iid, &out) : ctx.Original<QiFn>(0x743f16)(mem, iid, &out);
                    b.push_back(r);
                    b.push_back(svcfx::NormOut(svcfx::P(out), 0x5a5a5a5a) == svcfx::NormOut(svcfx::P(mem), 0x5a5a5a5a));
                } else if (op == 1) {
                    b.push_back(side ? filter->AddRef() : ctx.Original<RefFn>(0x146a40)(mem));
                } else if (op == 2) {
                    WindowMessage m{};
                    m.id = Draw(2) ? WindowMessage::kMouseEnter : WindowMessage::kMouseExit;
                    m.object = Draw(3) == 0 ? nullptr : Draw(2) ? static_cast<void *>(&F(kWindow)) : &F(kOther);
                    auto *window = reinterpret_cast<ifaces::cIGZWin *>(&F(kWindow));
                    const bool r = side ? filter->FilterMessage(window, &m) : ctx.Original<MsgFn>(0x7429b6)(mem, window, &m);
                    b.push_back(r);
                } else if (op == 3) {
                    WindowMessage m{};
                    m.id = Draw(0x20);
                    const bool r = side ? filter->FilterMessage(nullptr, &m) : ctx.Original<MsgFn>(0x7429b6)(mem, nullptr, &m);
                    b.push_back(r);
                } else {
                    difftest::BeginFrees();
                    const uint32_t r = side ? filter->Release() : ctx.Original<RefFn>(0x743f8d)(mem);
                    b.push_back(r);
                    if (difftest::FreedSinceBegin(mem)) alive = false;
                    b.push_back(alive);
                    if (!alive) mem = nullptr;
                }
            }
            if (mem) {
                svcfx::DumpWords(b, mem, 20, "ppbdd"); // vtable, window, the shown flag (a byte), the tooltip id, the count
                ::operator delete(mem);
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::gEv.clear();
            svcfx::CaptureFakes(b);
            svcfx::gRanges.clear();
        }
        if (!svcfx::Same(ctx, results[0], results[1], "HoverProxy_Run", seed)) break;
    }
}
