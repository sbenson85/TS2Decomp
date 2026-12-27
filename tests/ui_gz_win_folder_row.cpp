// Differential tests for cGZWinFolderRow (src/ui/cGZWinFolderRow.h / src/ui/cGZWinFolderRow.size.cpp):
// whole standalone-shape 2-face MI class (cIGZWinFolderRow at +0, vtable 0xe59be0; cGZWin at +4, vtable 0xe59c18).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ui/cGZWinFolderRow.h"
#include "ui/cGZWinFolders.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using Word = uint32_t;
using Log = std::vector<Word>;

Log gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0, Word d = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
    gLog.push_back(d);
}

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}

void __cdecl TestGameDelete(void *p, uint32_t size)
{
    ::operator delete(p, size);
}

// ---- Recording fakes ----

struct FakeFont {
    void **vptr = nullptr;
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    uint32_t mCharWidth = 7;
    uint32_t mLineHeight = 12;
    const void *mExpectedBuffer = nullptr;

    static uint32_t __fastcall AddRef(FakeFont *self, void *)
    {
        ++self->mRefs;
        Emit(0x101, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeFont *self, void *)
    {
        --self->mRefs;
        Emit(0x102, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall GetLineHeight(FakeFont *self, void *, uint32_t a, uint32_t b)
    {
        Emit(0x125, self->mTag, a, b, self->mLineHeight);
        return self->mLineHeight;
    }
    static uint32_t __fastcall GetWidth(FakeFont *self, void *, const void *text, uint32_t length)
    {
        const uint32_t w = length * self->mCharWidth;
        const uint32_t first = (text && length > 0) ? static_cast<const uint8_t *>(text)[0] : 0u;
        Emit(0x131, self->mTag, length, first, w);
        return w;
    }
    static bool __fastcall DrawBox(FakeFont *self, void *, cIGZBuffer *buffer, const cGZRect *rect, const void *text,
                                   uint32_t length, uint32_t align, uint32_t colour, uint32_t colour2,
                                   const cGZRect *clip, int32_t *pos)
    {
        uint32_t hash = 2166136261u;
        if (text) {
            const auto *bytes = static_cast<const uint8_t *>(text);
            for (uint32_t i = 0; i < length; ++i) {
                hash = (hash ^ bytes[i]) * 16777619u;
            }
        }
        const uint32_t bufKind =
            (buffer == nullptr) ? 0u : (buffer == self->mExpectedBuffer ? 2u : 1u);
        Emit(0x135, self->mTag, bufKind, length, hash);
        Emit(0x136, static_cast<Word>(rect->left), static_cast<Word>(rect->top), static_cast<Word>(rect->right),
             static_cast<Word>(rect->bottom));
        Emit(0x137, align, colour, colour2, (clip ? 1u : 0u) | (pos ? 2u : 0u));
        return true;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[37] = reinterpret_cast<void *>(&GetLineHeight);
            slots[49] = reinterpret_cast<void *>(&GetWidth);
            slots[53] = reinterpret_cast<void *>(&DrawBox);
            init = true;
        }
        return slots;
    }

    FakeFont() : vptr(Table()) {}
};

struct FakeImage final : public cIGZLegacyImage {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    int32_t mWidth = 40;
    int32_t mHeight = 24;
    int32_t mRect[4] = {0, 0, 40, 24};

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x201, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x202, mTag, mRefs);
        return mRefs;
    }
    int32_t GetWidth() override
    {
        Emit(0x209, mTag, static_cast<Word>(mWidth));
        return mWidth;
    }
    int32_t GetHeight() override
    {
        Emit(0x20a, mTag, static_cast<Word>(mHeight));
        return mHeight;
    }
    void GetImageRect(int32_t *outRect) override { std::memcpy(outRect, mRect, sizeof(mRect)); }
    const int32_t *GetRect() override { return mRect; }
};

struct FakeDrawContext {
    void **vptr = nullptr;
    uint32_t mTag = 0x33u;

    static void __fastcall DrawTextureStretched(FakeDrawContext *self, void *, cIGZUnknown *texture, const cGZRect *src,
                                                const cGZRect *dst)
    {
        const uint32_t tag = texture ? static_cast<FakeImage *>(texture)->mTag : 0u;
        Emit(0x327, (self->mTag << 16) | tag, static_cast<Word>(src->left), static_cast<Word>(src->top),
             static_cast<Word>(src->right));
        Emit(0x328, static_cast<Word>(src->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
             static_cast<Word>(dst->right));
        Emit(0x329, static_cast<Word>(dst->bottom));
    }
    static void __fastcall DrawTextureClipped(FakeDrawContext *self, void *, cIGZUnknown *texture, const cGZRect *clip,
                                              const cGZRect *dst, int32_t x, int32_t y)
    {
        const uint32_t tag = texture ? static_cast<FakeImage *>(texture)->mTag : 0u;
        Emit(0x32a, (self->mTag << 16) | tag, static_cast<Word>(clip->left), static_cast<Word>(clip->top),
             static_cast<Word>(clip->right));
        Emit(0x32b, static_cast<Word>(clip->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
             static_cast<Word>(dst->right));
        Emit(0x32c, static_cast<Word>(dst->bottom), static_cast<Word>(x), static_cast<Word>(y));
    }

    static void **Table()
    {
        static void *slots[49]{};
        static bool init = false;
        if (!init) {
            slots[39] = reinterpret_cast<void *>(&DrawTextureStretched);
            slots[40] = reinterpret_cast<void *>(&DrawTextureClipped);
            init = true;
        }
        return slots;
    }

    FakeDrawContext() : vptr(Table()) {}
};

struct FakeCtrlMgr {
    void **vptr = nullptr;
    FakeFont *mFont = nullptr;
    FakeImage *mImage = nullptr;

    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
    {
        Emit(0x405, fontId);
        return self->mFont;
    }
    static void *__fastcall GetImage(FakeCtrlMgr *self, void *, uint32_t imgId)
    {
        Emit(0x407, imgId);
        return self->mImage;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[5] = reinterpret_cast<void *>(&GetFont);
            slots[7] = reinterpret_cast<void *>(&GetImage);
            init = true;
        }
        return slots;
    }

    FakeCtrlMgr() : vptr(Table()) {}
};

// Stand-ins for cGZWin methods invoked by cGZWinFolderRow.
bool gSendMsgResult = true;

bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    self->mFlags |= cGZWin::kFlagActivated;
    Emit(0x504, self->mFlags);
    return true;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    self->mFlags &= ~cGZWin::kFlagActivated;
    Emit(0x505, self->mFlags);
    return true;
}
bool __fastcall FakeInsertChildNoop(cGZWin *, void *, ifaces::cIGZWin *child)
{
    if (child) {
        child->AddRef();
    }
    Emit(0x513, child ? 1u : 0u);
    return true;
}
bool __fastcall FakeDestroyWindowNoop(cGZWin *, void *, ifaces::cIGZWin *child)
{
    Emit(0x515, child ? 1u : 0u);
    return true;
}
void __fastcall FakeSetHeightNoop(cGZWin *self, void *, int32_t h)
{
    self->mArea[3] = self->mArea[1] + h;
    Emit(0x53d, static_cast<Word>(h));
}
void __fastcall FakeInvalidateNoop(cGZWin *self, void *)
{
    self->mNeedsRedraw = 1;
    Emit(0x569, self->mID);
}
bool __fastcall FakeConvertPointTo(cGZWin *, void *, ifaces::cIGZWin *other, int32_t *x, int32_t *y)
{
    Emit(0x54c, other ? 1u : 0u, static_cast<Word>(*x), static_cast<Word>(*y));
    *x += 17;
    *y += 29;
    return true;
}
bool __fastcall FakeSendWindowMessage(cGZWin *, void *, ifaces::cIGZWin *target, uint32_t msgId, uint32_t d1,
                                      uint32_t d2, uint32_t d3)
{
    Emit(0x5a6, target ? 1u : 0u, msgId, d1, d2);
    Emit(0x5a7, d3, gSendMsgResult ? 1u : 0u);
    return gSendMsgResult;
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

void DumpRow(Log &out, const void *obj, const FakeFont *fA, const FakeFont *fB, const FakeImage *img0,
             const FakeImage *img1)
{
    const auto *row = static_cast<const cGZWinFolderRow *>(obj);
    out.push_back(vtpair::ToGame(ReadWord(obj, 0)));
    out.push_back(vtpair::ToGame(ReadWord(obj, 4)));
    out.push_back(row->mRefCount);
    out.push_back(row->mFlags);
    out.push_back(row->mImage == img0 ? 1u : (row->mImage == img1 ? 2u : 0u));
    out.push_back(row->mTabImageHalfWidth);
    out.push_back(static_cast<Word>(row->mTabImageHeight));
    out.push_back(row->mUnidentified110);
    out.push_back(row->mFont == reinterpret_cast<const cIGZFont *>(fA) ? 1u
                  : (row->mFont == reinterpret_cast<const cIGZFont *>(fB) ? 2u : 0u));
    out.push_back(static_cast<Word>(row->mSelectedIndex));
    out.push_back(row->mTabCount);
    out.push_back(static_cast<Word>(row->mTabs.size()));
    for (const auto &t : row->mTabs) {
        out.push_back(t.mText.Strlen());
        out.push_back(static_cast<Word>(t.mTabRect.left));
        out.push_back(static_cast<Word>(t.mTabRect.top));
        out.push_back(static_cast<Word>(t.mTabRect.right));
        out.push_back(static_cast<Word>(t.mTabRect.bottom));
        out.push_back(static_cast<Word>(t.mData));
    }
    out.push_back(fA->mRefs);
    out.push_back(fB->mRefs);
    out.push_back(img0->mRefs);
    out.push_back(img1->mRefs);
}

template <class R, class... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    void **vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    using Fn = R(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label, uint32_t seed, int step)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s seed %u step %d: log size orig %zu vs ours %zu", label, seed, step, a.size(), b.size());
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s seed %u step %d word %zu: orig 0x%x vs ours 0x%x", label, seed, step, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

} // namespace

// Randomized full-lifecycle fuzzing of cGZWinFolderRow through its real vtables (+0 and +4) and non-virtuals.
DIFF_TEST(WinFolderRow_Run, 0x96b487)
{
    // Also reaches: 0x96b5b3 (dtor), 0x96b60b (deleting dtor, thunk 0x96b5fb), 0x96c003 (QueryInterface, thunk
    // 0x96c025), 0x96b82b (CanFitElement), 0x96b732 (AddElement), 0x96c6eb (ExpandTabsToWidth), 0x96c448 (SetFont),
    // 0x96b8a5 (ClearSelection), 0x2309ea (GetSelectedIndex), 0x96beab (GetSelectedText), 0x96be7e (GetSelectedData),
    // 0x96c417 (SelectByData), 0x96c3d5 (SelectByText), 0x96c4db (SetImage), 0x96b8ad (CalcUsedWidth),
    // 0x96b945 (DrawTab), 0x96bedc (Activate), 0x96c695 (Teardown), 0x96bc8c (Draw), 0x96bb5a (OnMouseDown).
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn insChild(0x9334c2, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &FakeInsertChildNoop);
    shape::StandIn dstWin(0x93061f, shape::OurVirtualBody<cGZWin>(&cGZWin::DestroyWindow), &FakeDestroyWindowNoop);
    shape::StandIn setH(0x932f1b, shape::OurVirtualBody<cGZWin>(&cGZWin::SetHeight), &FakeSetHeightNoop);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidateNoop);
    shape::StandIn convPt(0x93333c, shape::OurVirtualBody<cGZWin>(&cGZWin::ConvertPointTo), &FakeConvertPointTo);
    shape::StandIn sendMsg(0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage);

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96b487);
    auto origSetImage = ctx.Original<void(__thiscall *)(void *, cIGZLegacyImage *)>(0x96c4db);
    auto origCalcUsed = ctx.Original<int32_t(__thiscall *)(const void *)>(0x96b8ad);

    static const char *const kTabNames[] = {
        "TabA",
        "taba",
        "C",
        "FolderD",
        "LongHeapAllocatedTabTitle12345",
    };

    constexpr uint32_t kSeeds = 200;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        std::vector<Log> sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 0x9e3779b9u + 7u);
            gSendMsgResult = (rng() & 1u) != 0;

            FakeFont fontA;
            fontA.mTag = 1;
            fontA.mCharWidth = 6;
            fontA.mLineHeight = 11;
            FakeFont fontB;
            fontB.mTag = 2;
            fontB.mCharWidth = 9;
            fontB.mLineHeight = 14;

            FakeImage img0;
            img0.mTag = 10;
            img0.mWidth = (rng() % 2 == 0) ? 41 : 120; // tests odd width >> 1 and capWidth <= 4 vs > 4
            img0.mHeight = 20 + static_cast<int32_t>(rng() % 11);
            FakeImage img1;
            img1.mTag = 11;
            img1.mWidth = 96;
            img1.mHeight = 25;

            FakeDrawContext drawCtx;
            uint32_t fakeTargetBuffer = 0xdeadbeefu;
            uint32_t fakeParent = 0xfeedfaceu;
            fontA.mExpectedBuffer = &fakeTargetBuffer;
            fontB.mExpectedBuffer = &fakeTargetBuffer;

            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFont = &fontA;
            ctrlMgr.mImage = (rng() % 5 == 0) ? nullptr : &img0;
            globals.SetWord(0x10f51b0, std::bit_cast<uint32_t>(&ctrlMgr));

            void *mem = TestGameNew(cGZWinFolderRow::kSize);
            void *obj = (side == 0) ? origCtor(mem) : ::new (mem) cGZWinFolderRow();
            auto *row = static_cast<cGZWinFolderRow *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;

            {
                Log snap;
                DumpRow(snap, obj, &fontA, &fontB, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }

            row->mArea[0] = 0;
            row->mArea[1] = 0;
            row->mArea[2] = 60 + static_cast<int32_t>(rng() % 240);
            row->mArea[3] = 24;
            row->mLocalArea[0] = static_cast<int32_t>(rng() % 15);
            row->mLocalArea[1] = static_cast<int32_t>(rng() % 13);
            row->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&drawCtx);
            row->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&fakeTargetBuffer);
            row->mParent = reinterpret_cast<ifaces::cIGZWin *>(&fakeParent);

            for (int op = 0; op < 28; ++op) {
                gLog.clear();
                Log snap;
                const uint32_t kind = rng() % 16;
                switch (kind) {
                case 0: { // QueryInterface on +0 or +4
                    static constexpr uint32_t kIids[] = {cIGZWinFolderRow::kIID, 1u, 0x22ba0121u, 0xe98b2f57u,
                                                         0xbad00001u};
                    const uint32_t iid = kIids[rng() % 5];
                    void *out = reinterpret_cast<void *>(0x11112222u);
                    const bool viaWin = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(viaWin ? winFace : obj, 0, iid, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out == obj ? 1u : (out == winFace ? 2u : 0u));
                    break;
                }
                case 1: { // CanFitElement (slot 3)
                    if (row->mFont == nullptr) {
                        CallSlot<void>(obj, 6, reinterpret_cast<cIGZFont *>(&fontA));
                    }
                    cRZString s(kTabNames[rng() % 5]);
                    const bool ok = CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&s));
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 2: { // AddElement (slot 4)
                    cRZString s(kTabNames[rng() % 5]);
                    const int32_t data = static_cast<int32_t>(rng() % 6) - 1;
                    const bool ok = CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&s), data);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 3: { // ExpandTabsToWidth (slot 5)
                    const bool ok = CallSlot<bool>(obj, 5);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 4: { // SetFont (slot 6)
                    const uint32_t pick = rng() % 3;
                    cIGZFont *fn = (pick == 0) ? nullptr : reinterpret_cast<cIGZFont *>(pick == 1 ? &fontA : &fontB);
                    CallSlot<void>(obj, 6, fn);
                    break;
                }
                case 5: { // ClearSelection (slot 7) + GetSelectedIndex (slot 8)
                    CallSlot<void>(obj, 7);
                    snap.push_back(static_cast<Word>(CallSlot<int32_t>(obj, 8)));
                    break;
                }
                case 6: { // GetSelectedText (slot 9)
                    cRZString out("init");
                    const bool ok = CallSlot<bool>(obj, 9, static_cast<cIGZString *>(&out));
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out.Strlen());
                    break;
                }
                case 7: { // GetSelectedData (slot 10)
                    int32_t out = -77;
                    const bool ok = CallSlot<bool>(obj, 10, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(static_cast<Word>(out));
                    break;
                }
                case 8: { // SelectByData (slot 11) + GetSelectedIndex (slot 8)
                    const int32_t data = static_cast<int32_t>(rng() % 7) - 1;
                    const bool ok = CallSlot<bool>(obj, 11, data);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(static_cast<Word>(CallSlot<int32_t>(obj, 8)));
                    break;
                }
                case 9: { // SelectByText (slot 12) + GetSelectedIndex (slot 8)
                    cRZString s(kTabNames[rng() % 5]);
                    const bool ok = CallSlot<bool>(obj, 12, static_cast<const cIGZString *>(&s));
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(static_cast<Word>(CallSlot<int32_t>(obj, 8)));
                    break;
                }
                case 10: { // SetImage (non-virtual 0x96c4db)
                    const uint32_t pick = rng() % 3;
                    cIGZLegacyImage *img = (pick == 0) ? nullptr : (pick == 1 ? &img0 : &img1);
                    if (side == 0) {
                        origSetImage(obj, img);
                    } else {
                        row->SetImage(img);
                    }
                    break;
                }
                case 11: { // CalcUsedWidth (non-virtual 0x96b8ad)
                    const int32_t used = (side == 0) ? origCalcUsed(obj) : row->CalcUsedWidth();
                    snap.push_back(static_cast<Word>(used));
                    break;
                }
                case 12: { // Activate (winFace slot 4)
                    const bool ok = CallSlot<bool>(winFace, 4);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 13: { // Teardown (winFace slot 5)
                    const bool ok = CallSlot<bool>(winFace, 5);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 14: { // Draw (winFace slot 101 -> DrawTab 0x96b945)
                    const bool ok = CallSlot<bool>(winFace, 101);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 15: { // OnMouseDown (winFace slot 155)
                    gSendMsgResult = (rng() & 1u) != 0;
                    const int32_t x = static_cast<int32_t>(rng() % 300) - 10;
                    const int32_t y = static_cast<int32_t>(rng() % 40);
                    const uint32_t keys = rng() & 0xffu;
                    const bool ok = CallSlot<bool>(winFace, 155, x, y, keys);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                }
                snap.insert(snap.end(), gLog.begin(), gLog.end());
                DumpRow(snap, obj, &fontA, &fontB, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }

            // Destroy via deleting destructor on +4 face (slot 170): test both flags=0 (non-deleting) and flags=1.
            gLog.clear();
            if (seed % 4 == 0) {
                CallSlot<void *>(winFace, 170, 0u);
                TestGameDelete(obj, cGZWinFolderRow::kSize);
            } else {
                CallSlot<void *>(winFace, 170, 1u);
            }
            Log dtorSnap = gLog;
            dtorSnap.push_back(fontA.mRefs);
            dtorSnap.push_back(fontB.mRefs);
            dtorSnap.push_back(img0.mRefs);
            dtorSnap.push_back(img1.mRefs);
            sideLogs[side].push_back(std::move(dtorSnap));
        }

        ++ctx.cases;
        for (size_t i = 0; i < sideLogs[0].size(); ++i) {
            if (!SameLogs(ctx, sideLogs[0][i], sideLogs[1][i], "WinFolderRow_Run", seed, static_cast<int>(i))) {
                return;
            }
        }
    }
}

// Targeted edge cases: CanFitElement wide-text-on-empty-row, exact boundaries, DrawTab all (selected, isFirst, isLast)
// combinations with null/non-null font and large/small capWidth, Activate with null ctrlMgr when mImage is already set,
// OnMouseDown exact boundary clicks, and caller integration through cGZWinFolders::RebuildRows with real rows.
DIFF_TEST(WinFolderRow_Edges, 0x96b945)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn insChild(0x9334c2, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &FakeInsertChildNoop);
    shape::StandIn dstWin(0x93061f, shape::OurVirtualBody<cGZWin>(&cGZWin::DestroyWindow), &FakeDestroyWindowNoop);
    shape::StandIn setH(0x932f1b, shape::OurVirtualBody<cGZWin>(&cGZWin::SetHeight), &FakeSetHeightNoop);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidateNoop);
    shape::StandIn convPt(0x93333c, shape::OurVirtualBody<cGZWin>(&cGZWin::ConvertPointTo), &FakeConvertPointTo);
    shape::StandIn sendMsg(0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage);

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96b487);
    auto origSetImage = ctx.Original<void(__thiscall *)(void *, cIGZLegacyImage *)>(0x96c4db);
    auto origDrawTab =
        ctx.Original<void(__thiscall *)(void *, const cGZWinFolderRow::TabEntry *, bool, bool, bool)>(0x96b945);

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeFont font;
        font.mTag = 1;
        font.mCharWidth = 10;
        font.mLineHeight = 11;
        FakeImage imgSmall;
        imgSmall.mTag = 10;
        imgSmall.mWidth = 40; // halfWidth = 20 -> >>3 = 2 <= 4 -> capWidth = 4
        imgSmall.mHeight = 24;
        FakeImage imgWide;
        imgWide.mTag = 11;
        imgWide.mWidth = 160; // halfWidth = 80 -> >>3 = 10 > 4 -> capWidth = 10
        imgWide.mHeight = 25;
        FakeDrawContext drawCtx;
        uint32_t fakeBuf = 1u;
        uint32_t fakeParent = 2u;
        font.mExpectedBuffer = &fakeBuf;

        void *mem = TestGameNew(cGZWinFolderRow::kSize);
        void *obj = (side == 0) ? origCtor(mem) : ::new (mem) cGZWinFolderRow();
        auto *row = static_cast<cGZWinFolderRow *>(obj);
        void *winFace = static_cast<uint8_t *>(obj) + 4;
        row->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&drawCtx);
        row->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&fakeBuf);
        row->mParent = reinterpret_cast<ifaces::cIGZWin *>(&fakeParent);
        row->mLocalArea[0] = 5;
        row->mLocalArea[1] = 7;

        // 1. Activate with mImage already set and null ctrlMgr (font lookup sees null ctrlMgr and stays null).
        if (side == 0) {
            origSetImage(obj, &imgSmall);
        } else {
            row->SetImage(&imgSmall);
        }
        globals.SetWord(0x10f51b0, 0u);
        logs[side].push_back(CallSlot<bool>(winFace, 4) ? 1u : 0u);
        logs[side].push_back(row->mFont == nullptr ? 1u : 0u);

        // 2. CanFitElement: empty row with textWidth >= rowWidth returns true (both > and == boundaries).
        CallSlot<void>(obj, 6, reinterpret_cast<cIGZFont *>(&font));
        row->mArea[0] = 0;
        row->mArea[2] = 50; // width = 50
        cRZString wide("SixChr"); // textWidth = 60 > 50
        cRZString fiveA("AAAAA"); // textWidth = 50 == 50
        logs[side].push_back(CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&wide)) ? 1u : 0u);
        logs[side].push_back(CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&fiveA)) ? 1u : 0u);
        // Exact fit boundary: sidePad=4 -> 2*4+10 = 18; "AAA" = 30 -> totalWidth = 48 == rowWidth (48).
        row->mArea[2] = 48;
        cRZString fitExact("AAA");
        cRZString noFit("AAAA");
        logs[side].push_back(CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&fitExact)) ? 1u : 0u);
        logs[side].push_back(CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&noFit)) ? 1u : 0u);
        // Add one tab at exact fit (right == 48 == rowWidth), then restore width=50 and verify wide text fails.
        logs[side].push_back(CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&fitExact), 100) ? 1u : 0u);
        row->mArea[2] = 50;
        logs[side].push_back(CallSlot<bool>(obj, 3, static_cast<const cIGZString *>(&wide)) ? 1u : 0u);

        // 3. Add 2 more tabs on wider row, test SelectByText case sensitivity & GetSelectedText/Data on index > 0.
        row->mArea[2] = 200;
        cRZString t1("Second");
        cRZString t2("ThirdLongHeapTabName12345");
        cRZString t1Lower("second");
        logs[side].push_back(CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t1), 200) ? 1u : 0u);
        font.mCharWidth = 2;
        logs[side].push_back(CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t2), 300) ? 1u : 0u);
        logs[side].push_back(CallSlot<bool>(obj, 12, static_cast<const cIGZString *>(&t1Lower)) ? 1u : 0u);
        logs[side].push_back(CallSlot<bool>(obj, 12, static_cast<const cIGZString *>(&t1)) ? 1u : 0u);
        cRZString selText;
        int32_t selData = -1;
        logs[side].push_back(CallSlot<bool>(obj, 9, static_cast<cIGZString *>(&selText)) ? 1u : 0u);
        logs[side].push_back(selText.Strlen());
        logs[side].push_back(CallSlot<bool>(obj, 10, &selData) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(selData));

        // 4. ExpandTabsToWidth on 3 tabs, then Draw with selected = 0, 1, 2, and -1.
        CallSlot<bool>(obj, 5);
        for (int32_t sel : {-1, 0, 1, 2}) {
            row->mSelectedIndex = sel;
            CallSlot<bool>(winFace, 101);
        }

        // 5. Direct DrawTab calls across all (selected, isFirst, isLast) with wide image and null font.
        if (side == 0) {
            origSetImage(obj, &imgWide);
        } else {
            row->SetImage(&imgWide);
        }
        const auto &firstTab = row->mTabs.front();
        const auto &lastTab = row->mTabs.back();
        for (int s = 0; s < 2; ++s) {
            for (int f = 0; f < 2; ++f) {
                for (int l = 0; l < 2; ++l) {
                    const auto *t = (s == 0) ? &firstTab : &lastTab;
                    if (side == 0) {
                        origDrawTab(obj, t, s != 0, f != 0, l != 0);
                    } else {
                        row->DrawTab(t, s != 0, f != 0, l != 0);
                    }
                }
            }
        }
        // Null font in DrawTab: skips GetLineHeight and DrawBox.
        CallSlot<void>(obj, 6, nullptr);
        if (side == 0) {
            origDrawTab(obj, &firstTab, true, true, true);
        } else {
            row->DrawTab(&firstTab, true, true, true);
        }

        // 6. OnMouseDown boundary clicks: left edge, right edge, miss left, miss right.
        row->mSelectedIndex = -1;
        gSendMsgResult = false;
        logs[side].push_back(CallSlot<bool>(winFace, 155, firstTab.mTabRect.left - 1, 5, 0x11u) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(row->mSelectedIndex));
        gSendMsgResult = true;
        logs[side].push_back(CallSlot<bool>(winFace, 155, lastTab.mTabRect.right, 5, 0x22u) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(row->mSelectedIndex));
        logs[side].push_back(CallSlot<bool>(winFace, 155, firstTab.mTabRect.left, 5, 0x33u) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(row->mSelectedIndex));
        logs[side].push_back(CallSlot<bool>(winFace, 155, lastTab.mTabRect.right + 1, 5, 0x44u) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(row->mSelectedIndex));

        CallSlot<bool>(winFace, 5); // Teardown
        CallSlot<void *>(winFace, 170, 1u);
        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
    }

    ++ctx.cases;
    SameLogs(ctx, logs[0], logs[1], "WinFolderRow_Edges", 0, 0);
}

// Integration test: cGZWinFolders::RebuildRows constructing real cGZWinFolderRow instances (no row stand-in).
DIFF_TEST(WinFolderRow_FoldersIntegration, 0x96c057)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn insChild(0x9334c2, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &FakeInsertChildNoop);
    shape::StandIn dstWin(0x93061f, shape::OurVirtualBody<cGZWin>(&cGZWin::DestroyWindow), &FakeDestroyWindowNoop);
    shape::StandIn setH(0x932f1b, shape::OurVirtualBody<cGZWin>(&cGZWin::SetHeight), &FakeSetHeightNoop);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidateNoop);

    auto origFoldersCreate = ctx.Original<void *(__cdecl *)()>(0x92f640);

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeFont font;
        font.mTag = 1;
        font.mCharWidth = 8;
        font.mLineHeight = 12;
        FakeImage img;
        img.mTag = 10;
        img.mWidth = 40;
        img.mHeight = 24;
        FakeCtrlMgr ctrlMgr;
        ctrlMgr.mFont = &font;
        ctrlMgr.mImage = &img;
        globals.SetWord(0x10f51b0, std::bit_cast<uint32_t>(&ctrlMgr));

        void *obj = (side == 0) ? origFoldersCreate() : cGZWinFolders::Create();
        auto *fld = static_cast<cGZWinFolders *>(obj);
        void *winFace = static_cast<uint8_t *>(obj) + 4;
        fld->mArea[0] = 0;
        fld->mArea[1] = 0;
        fld->mArea[2] = 160;
        fld->mArea[3] = 40;

        cRZString t1("Alpha"), t2("Bravo"), t3("Charlie"), t4("Delta");
        CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t1), 10);
        CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t2), 20);
        CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t3), 30);
        CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&t4), 40);
        CallSlot<bool>(winFace, 4); // Activate -> RebuildRows with real cGZWinFolderRow

        logs[side].push_back(fld->mRowCount);
        logs[side].push_back(static_cast<Word>(fld->mRows.size()));
        for (cIGZWinFolderRow *r : fld->mRows) {
            const auto *rr = static_cast<const cGZWinFolderRow *>(r);
            logs[side].push_back(rr->mTabCount);
            logs[side].push_back(rr->mTabImageHalfWidth);
            logs[side].push_back(static_cast<Word>(rr->mTabImageHeight));
            for (const auto &tab : rr->mTabs) {
                logs[side].push_back(static_cast<Word>(tab.mTabRect.left));
                logs[side].push_back(static_cast<Word>(tab.mTabRect.right));
                logs[side].push_back(static_cast<Word>(tab.mData));
            }
        }
        // Select across real rows and read back.
        logs[side].push_back(CallSlot<bool>(obj, 6, 30) ? 1u : 0u);
        int32_t selData = -1;
        cRZString selText;
        logs[side].push_back(CallSlot<bool>(obj, 11, &selData) ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(selData));
        logs[side].push_back(CallSlot<bool>(obj, 10, static_cast<cIGZString *>(&selText)) ? 1u : 0u);
        logs[side].push_back(selText.Strlen());

        // Tear down and destroy rows + folders cleanly.
        for (cIGZWinFolderRow *r : fld->mRows) {
            void *rw = static_cast<uint8_t *>(static_cast<void *>(r)) + 4;
            CallSlot<bool>(rw, 5);
            CallSlot<void *>(rw, 170, 1u);
        }
        fld->mRows.clear();
        fld->mRowCount = 0;
        CallSlot<bool>(winFace, 5);
        CallSlot<void *>(winFace, 170, 1u);
        logs[side].push_back(font.mRefs);
        logs[side].push_back(img.mRefs);
        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
    }

    ++ctx.cases;
    SameLogs(ctx, logs[0], logs[1], "WinFolderRow_FoldersIntegration", 0, 0);
}
