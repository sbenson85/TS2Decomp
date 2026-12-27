// cLotImposterDisplay's message handler (the +0xc face's slot 3, DoMessage 0x2b0890) against the original (row LT2c4c,
// lane 261112l).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cLotImposterDisplay.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace lotimpmsg_test {

using namespace svcfx;
using namespace lotimpdisp_test;
using nTSSG::cLotImposterDisplay;
using nTSSG::LotEntry;
using Disp = cLotImposterDisplay;

enum : uint32_t {
    evAdd = 0x6300, evRefresh, evRemove, evClear, evTurn, evOutline, evOutline2, evMove, evReload, evColor, evRect,
};
enum : unsigned { mApp = 0, mView, mMsg, mQ, mSource, mM54, mLotObj, mLot, mPart, mOther };
static_assert(mOther < kFakes);

const uint32_t kIds[] = {0xa4, 0xa6, 0xae, 0xaf, 0xb1, 0xb9, 0x4c4cccec, 0x52001524, 0x522ced95, 0x6c363981, 0x6ce2f90b,
                         0x6fbda451, 0xb23b7d66, 0xb23b7d6f};
// Unknown ids: next to the known ones (the original's switch subtracts and compares), 0 and the top bit.
const uint32_t kUnknown[] = {0, 0xa5, 0xa3, 0xa7, 0xad, 0xb0, 0xb2, 0xb8, 0xba, 0x4c4ccceb, 0x52001523, 0x52001525,
                             0x6fbda450, 0x6fbda452, 0xb23b7d67, 0xb23b7d6e, 0xb23b7d70, 0xffffffff, 0x80000000};
const uint32_t kBools[] = {0, 1, 0xffffff00u, 0x5a5a5a01u, 0x100u};
const int32_t kInts[] = {0, 1, -1, 3, 9, 0x10000, 46341, INT32_MIN, INT32_MAX, 0x8000};

struct PreEntry {
    int32_t key;
    bool part, tree;  // refs[5], refs[3] set
    uint8_t bytes[0x28];
};
struct MsgWorld {
    uint32_t id;
    bool msg;          // a message given
    uint32_t qiResult; // its slot 0
    bool q;            // slot 0 hands out the data
    int32_t key;       // the data's slot 9
    uint32_t has, first, has2, second, flag; // slots 13, 14, 18, 19, 24
    bool block;        // slot 15 gives a value block
    int32_t value[2];  // the block
    uint32_t sourceResult; // slot 29
    bool source;           // slot 29 hands one out
    bool mNeighborhood, lotObj;      // mNeighborhood set; its slot 57 gives a lot
    int32_t objKind, objId; // that lot's slots 32 / 36
    int32_t viewMode, viewSub; // the singleton's slot 33's slots 17 / 31
    uint8_t m3d, initialised;
    int32_t mFadeDistanceSquared;
    int32_t rect[4];       // the entries' lot's slot 13
    std::vector<PreEntry> pre;
};
MsgWorld gW;
uint8_t gValueBlock[8];

uint32_t QueryData(Obj *, uint32_t *a) // the message's slot 0 (iid, &out)
{
    if (gW.q) HandOutFake(a[1], mQ);
    return gW.qiResult;
}
uint32_t QuerySource(Obj *, uint32_t *a) // the data's slot 29 (iid, &out)
{
    if (gW.source) HandOutFake(a[1], mSource);
    return gW.sourceResult;
}
uint32_t LotRect(Obj *, uint32_t *a) // the entries' lot's slot 13 (&rect): all four words
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gW.rect, 16);
    return 0;
}

int32_t KeyOf(const void *entry) { return *reinterpret_cast<const int32_t *>(static_cast<const uint8_t *>(entry) - 4); }

// Stood in on both sides: each logs its arguments (an entry by its key and its address).
bool __fastcall StandAdd(void *self, void *, void *lot) { Ev(evAdd), Ev(Norm(P(self))), Ev(Norm(P(lot))); return true; }
void __fastcall StandRefresh(void *self, void *, LotEntry *e)
{
    Ev(evRefresh), Ev(Norm(P(self))), Ev(uint32_t(KeyOf(e))), Ev(Norm(P(e)));
}
bool __fastcall StandRemove(void *self, void *, int32_t key) { Ev(evRemove), Ev(Norm(P(self))), Ev(uint32_t(key)); return true; }
void __fastcall StandClear(void *self, void *) { Ev(evClear), Ev(Norm(P(self))); }
// The flags are bytes (the callees read the low byte; the original's MoveLot argument has stale upper bytes).
bool __fastcall StandTurn(void *self, void *, int32_t key, int32_t turn, uint32_t shown)
{
    Ev(evTurn), Ev(Norm(P(self))), Ev(uint32_t(key)), Ev(uint32_t(turn)), Ev(shown & 0xff);
    return true;
}
void __fastcall StandOutline(void *self, void *, int32_t mode, uint32_t arg) { Ev(evOutline), Ev(Norm(P(self))), Ev(uint32_t(mode)), Ev(arg); }
void __fastcall StandOutline2(void *self, void *, int32_t mode, int32_t limit, uint32_t extra)
{
    Ev(evOutline2), Ev(Norm(P(self))), Ev(uint32_t(mode)), Ev(uint32_t(limit)), Ev(extra);
}
bool __fastcall StandMove(void *self, void *, int32_t key, int32_t x, int32_t y, uint32_t shown)
{
    Ev(evMove), Ev(Norm(P(self))), Ev(uint32_t(key)), Ev(uint32_t(x)), Ev(uint32_t(y)), Ev(shown & 0xff);
    return true;
}
void __fastcall StandReload(void *self, void *) { Ev(evReload), Ev(Norm(P(self))); }
void __stdcall StandColor(uint32_t on, uint32_t alpha, LotEntry *e)
{
    Ev(evColor), Ev(on & 0xff), Ev(alpha), Ev(uint32_t(KeyOf(e))), Ev(Norm(P(e)));
}

MsgWorld Draw(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    MsgWorld w{};
    w.id = draw(5) ? kIds[draw(14)] : kUnknown[draw(19)];
    w.msg = draw(20) != 0;
    w.qiResult = draw(6) ? 1u : kBools[draw(5)];
    // Answering yes hands the data out (neither side checks it); answering no may or may not.
    w.q = (w.qiResult & 0xff) != 0 || draw(2) != 0;
    w.key = draw(2) ? int32_t(draw(5)) - 2 : kInts[draw(10)];
    w.has = kBools[draw(5)], w.has2 = kBools[draw(5)], w.flag = kBools[draw(5)];
    w.first = draw(2) ? draw(4) : uint32_t(kInts[draw(10)]);
    w.second = draw(2) ? kBools[draw(5)] : uint32_t(kInts[draw(10)]);
    w.block = draw(5) != 0;
    w.value[0] = int32_t(gen()), w.value[1] = kInts[draw(10)];
    w.sourceResult = kBools[draw(5)];
    w.source = draw(2) != 0;
    w.mNeighborhood = draw(5) != 0;
    w.lotObj = draw(4) != 0;
    w.objKind = draw(2) ? 9 : kInts[draw(10)];
    w.objId = draw(2) ? int32_t(draw(5)) - 2 : kInts[draw(10)];
    w.viewMode = draw(3) ? 3 : kInts[draw(10)];
    w.viewSub = draw(3) ? int32_t(draw(3)) : kInts[draw(10)];
    static const uint8_t kBytes[] = {0, 1, 0x80};
    w.m3d = kBytes[draw(3)], w.initialised = kBytes[draw(3)];
    w.mFadeDistanceSquared = int32_t(gen());
    for (int32_t &c : w.rect) c = int32_t(gen());
    w.pre.resize(draw(5));
    for (PreEntry &p : w.pre) {
        p.key = draw(2) ? int32_t(draw(5)) - 2 : kInts[draw(10)];
        p.part = draw(2) != 0, p.tree = draw(2) != 0;
        for (uint8_t &b : p.bytes) b = uint8_t(gen());
    }
    // The lot-refreshed message must reach a lot (the original checks neither mNeighborhood nor the lot it gives).
    if (w.id == 0xa6) w.mNeighborhood = w.lotObj = true;
    return w;
}

uint8_t *Begin(Globals &globals, const MsgWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 10);
    gW = w;
    F(mApp).Set(33, "", P(&F(mView)));
    F(mView).Set(17, "", uint32_t(w.viewMode));
    F(mView).Set(31, "", uint32_t(w.viewSub));
    F(mMsg).Set(0, "dp", 0u, &QueryData);
    Obj &q = F(mQ);
    q.Set(4, "", w.id);
    q.Set(9, "", uint32_t(w.key));
    q.Set(13, "", w.has);
    q.Set(14, "", w.first);
    std::memcpy(gValueBlock, w.value, 8);
    q.Set(15, "", w.block ? P(gValueBlock) : 0u);
    q.Set(18, "", w.has2);
    q.Set(19, "", w.second);
    q.Set(24, "", w.flag);
    q.Set(29, "dp", 0u, &QuerySource);
    F(mM54).Set(57, "d", w.lotObj ? P(&F(mLotObj)) : 0u);
    F(mLotObj).Set(32, "", uint32_t(w.objKind));
    F(mLotObj).Set(36, "", uint32_t(w.objId));
    F(mLot).Set(13, "p", 0u, &LotRect);
    globals.Set(kAppCell, &F(mApp));

    uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
    std::memset(o, 0xc5, Disp::kSize);
    new (o) Disp();
    o[0x10] = w.initialised;
    o[0x3d] = w.m3d;
    std::memcpy(o + 0x48, &w.mFadeDistanceSquared, 4);
    void *mNeighborhood = w.mNeighborhood ? &F(mM54) : nullptr;
    std::memcpy(o + 0x54, &mNeighborhood, 4);
    auto &lots = *reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x14);
    for (const PreEntry &p : w.pre) {
        if (lots.count(p.key)) continue;
        auto *e = reinterpret_cast<uint8_t *>(&lots[p.key]);
        void *refs[6] = {&F(mLot), &F(mOther), nullptr, p.tree ? &F(mOther) : nullptr, nullptr, p.part ? &F(mPart) : nullptr};
        std::memcpy(e, refs, sizeof(refs));
        std::memcpy(e + 0x18, p.bytes, sizeof(p.bytes));
    }
    AddRange(o, Disp::kSize, 0xd1000000u);
    return o;
}
void End(uint8_t *o)
{
    o[0x10] = 0; // not initialised: the destructor's Shutdown does nothing
    reinterpret_cast<Disp *>(o)->~Disp();
    ::operator delete(o);
}

constexpr const char *kDispKinds = "ddddd pdpd d pd ddddddd ppppp";

// Map A in order: key, the entry's 16 words; map B's size.
void DumpLots(Blob &b, uint8_t *o)
{
    auto &lots = *reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x14);
    b.push_back(0xc1c1), b.push_back(uint32_t(lots.size()));
    for (auto &lot : lots) {
        b.push_back(uint32_t(lot.first));
        DumpWords(b, &lot.second, 0x40, "ppppppdddddddddd");
    }
    b.push_back(uint32_t(reinterpret_cast<nTSSG::LotEntryMap *>(o + 0x1c)->size()));
}

using DoMessageFn = uint32_t(__thiscall *)(void *, void *);

} // namespace lotimpmsg_test

// DoMessage 0x2b0890 (the +0xc face's slot 3): each message id the display registers for (and the settings service's
// 0x6fbda451) and unknown ones (next to each known id, 0, the top bit), drawn alone per seed; no message at times; the
// message's QueryInterface (slot 0) answering 1, 0 or with junk upper bytes, handing out its data or not. The data's
// getters answer the key (slot 9: small, the int32 edges), the flags (slots 13, 18, 24: 0, 1, junk upper bytes) and the
// values (slots 14 / 19), a value block (slot 15, or null) whose int at +4 squares into mFadeDistanceSquared (0, 46341 wrapping, the
// edges), a source for the lot-added message (slot 29: answered and handed out or not). mNeighborhood set or null; its slot 57 a
// lot (kind 9 or not, slots 32 / 36) or null; the singleton's slot 33's slots 17 / 31 the view's mode (3 or not, 1 or
// not); m3d / mInitialised 0, 1 or 0x80; map A holding 0-4 entries (small keys, negative, the edges), refs[3] / refs[5]
// set or not. Stood in on both sides (logging their arguments; the flag bytes only): AddLot, RefreshLot, RemoveLot,
// Clear, TurnLot, SetOutlineMode, SetOutlineMode2, MoveLot, Reload2D, ShapeColor. Compared: the result's low byte, the
// call log in order (the counted references' Release order), the display's words, map A's entries (mKeptRect and mRectKept the
// 0xb1 message writes), map B's size, every fake.
DIFF_TEST(LotImposterDisplay_DoMessage, 0x2b0890)
{
    using namespace lotimpmsg_test;
    const auto original = ctx.Original<DoMessageFn>(0x2b0890);
    AllocatorScope allocator;
    void *const *msgVt = nullptr;
    {
        Disp probe;
        std::memcpy(&msgVt, &probe.mMessageFace, sizeof(msgVt));
    }
    const auto ours = reinterpret_cast<DoMessageFn>(shape::VirtualMemberCode(&Disp::MessageFace::DoMessage, msgVt));
    Globals globals;
    shape::StandIn add(0x2ae460, &Disp::AddLot, &StandAdd);
    shape::StandIn refresh(0x2aeb80, &Disp::RefreshLot, &StandRefresh);
    shape::StandIn remove(0x2b25a0, &Disp::RemoveLot, &StandRemove);
    shape::StandIn clear(0x2b24c0, &Disp::Clear, &StandClear);
    shape::StandIn turn(0x2b2700, &Disp::TurnLot, &StandTurn);
    shape::StandIn outline(0x2b17c0, &Disp::SetOutlineMode, &StandOutline);
    shape::StandIn outline2(0x2b1810, &Disp::SetOutlineMode2, &StandOutline2);
    shape::StandIn move(0x2b1ec0, &Disp::MoveLot, &StandMove);
    shape::StandIn reload(0x2b3520, &Disp::Reload2D, &StandReload);
    shape::StandIn color(0x2b0d30, &Disp::ShapeColor, &StandColor);
    for (uint32_t seed = 0; seed < 8000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2b0890);
        const MsgWorld w = Draw(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *o = Begin(globals, w);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = (side ? ours : original)(o + 0xc, w.msg ? &F(mMsg) : nullptr);
            Blob b = Take(result & 0xff);
            DumpWords(b, o, Disp::kSize, kDispKinds);
            DumpLots(b, o);
            CaptureFakes(b);
            outcome[side] = b;
            End(o);
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "message", seed)) return;
    }
}
