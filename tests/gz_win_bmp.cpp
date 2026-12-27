// Differential tests for cGZWinBMP (src/ui/cGZWinBMP.h / src/ui/cGZWinBMP.size.cpp):
// whole standalone-shape 2-face MI class (cGZWin at +0, vtable 0xe541a8; cIGZWinBitmap at +0xf8, vtable 0xe54460).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "ui/GZWinHelpers.h"
#include "ui/cGZWinBMP.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Word = uint32_t;
using Log = std::vector<Word>;

Log gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0, Word d = 0, Word e = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
    gLog.push_back(d);
    gLog.push_back(e);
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

struct FakeImage final : public cIGZLegacyImage {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    int32_t mWidth = 64;
    int32_t mHeight = 48;
    int32_t mRect[4] = {0, 0, 64, 48};
    bool mQueryOk = true;
    int32_t mWidthJitter = 0;
    int32_t mHeightJitter = 0;

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        Emit(0x100, mTag, riid);
        if (mQueryOk) {
            *ppv = this;
            ++mRefs;
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x101, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x102, mTag, mRefs);
        return mRefs;
    }
    int32_t GetWidth() override
    {
        const int32_t w = mWidth;
        mWidth += mWidthJitter;
        Emit(0x109, mTag, static_cast<Word>(w));
        return w;
    }
    int32_t GetHeight() override
    {
        const int32_t h = mHeight;
        mHeight += mHeightJitter;
        Emit(0x10a, mTag, static_cast<Word>(h));
        return h;
    }
    void GetImageRect(int32_t *outRect) override
    {
        std::memcpy(outRect, mRect, sizeof(mRect));
        Emit(0x10b, mTag);
    }
    const int32_t *GetRect() override
    {
        Emit(0x10c, mTag, static_cast<Word>(mRect[0]), static_cast<Word>(mRect[1]), static_cast<Word>(mRect[2]),
             static_cast<Word>(mRect[3]));
        return mRect;
    }
};

struct FakeDrawContext {
    void **vptr = nullptr;
    uint32_t mTag = 0x99;

    static void *__fastcall SetColor(FakeDrawContext *self, void *, uint32_t color)
    {
        Emit(0x215, self->mTag, color);
        return nullptr;
    }
    static void *__fastcall FillRect(FakeDrawContext *self, void *, const cGZRect *r)
    {
        Emit(0x224, self->mTag, static_cast<Word>(r->left), static_cast<Word>(r->top), static_cast<Word>(r->right),
             static_cast<Word>(r->bottom));
        return nullptr;
    }
    static void *__fastcall DrawTextureStretched(FakeDrawContext *self, void *, void *img, const cGZRect *src,
                                                 const cGZRect *dst)
    {
        const uint32_t imgTag = img ? static_cast<FakeImage *>(img)->mTag : 0;
        Emit(0x227, self->mTag, imgTag, static_cast<Word>(src->left), static_cast<Word>(src->top),
             static_cast<Word>(src->right));
        Emit(0x228, static_cast<Word>(src->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
             static_cast<Word>(dst->right), static_cast<Word>(dst->bottom));
        return nullptr;
    }

    static void **Table()
    {
        static void *slots[64]{};
        static bool init = false;
        if (!init) {
            slots[21] = reinterpret_cast<void *>(&SetColor);
            slots[36] = reinterpret_cast<void *>(&FillRect);
            slots[39] = reinterpret_cast<void *>(&DrawTextureStretched);
            init = true;
        }
        return slots;
    }

    FakeDrawContext() : vptr(Table()) {}
};

struct FakeParent {
    void **vptr = nullptr;
    uint32_t mTag = 0x77;
    bool mRet = true;

    static bool __fastcall DoMessage(FakeParent *self, void *, WindowMessage *msg)
    {
        Emit(0x303, self->mTag, msg->id, static_cast<Word>(msg->param1), static_cast<Word>(msg->param2),
             static_cast<Word>(msg->param3));
        return self->mRet;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[3] = reinterpret_cast<void *>(&DoMessage);
            init = true;
        }
        return slots;
    }

    FakeParent() : vptr(Table()) {}
};

struct FakeNotifyTarget {
    void **vptr = nullptr;
    uint32_t mTag = 0x88;
    bool mRet = true;

    static bool __fastcall DoMessage(FakeNotifyTarget *self, void *, WindowMessage *msg)
    {
        Emit(0x403, self->mTag, msg->id, static_cast<Word>(msg->param1), static_cast<Word>(msg->param2),
             static_cast<Word>(msg->param3));
        return self->mRet;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[3] = reinterpret_cast<void *>(&DoMessage);
            init = true;
        }
        return slots;
    }

    FakeNotifyTarget() : vptr(Table()) {}
};

// Stand-in for GZWinDraw9SliceImage (0x92bd70) so Draw's 9-slice arm is checked cleanly.
void __cdecl FakeDraw9Slice(cIGZDrawContext *dc, cIGZUnknown *image, const cGZRect *corner, const cGZRect *dest,
                            bool fillCenter)
{
    const uint32_t dcTag = dc ? reinterpret_cast<FakeDrawContext *>(dc)->mTag : 0;
    const uint32_t imgTag = image ? static_cast<FakeImage *>(static_cast<cIGZLegacyImage *>(image))->mTag : 0;
    Emit(0x500, dcTag, imgTag, static_cast<Word>(corner->left), static_cast<Word>(corner->top),
         static_cast<Word>(corner->right));
    Emit(0x501, static_cast<Word>(corner->bottom), static_cast<Word>(dest->left), static_cast<Word>(dest->top),
         static_cast<Word>(dest->right), (static_cast<Word>(dest->bottom) << 1) | (fillCenter ? 1u : 0u));
}

// Stand-in for cGZWin::SendWindowMessage (0x9328cd) to log notifications cleanly without needing a full WinMgr.
bool gSendRet = true;
bool __fastcall FakeSendWindowMessage(cGZWin *self, void *, ifaces::cIGZWin *target, uint32_t msgId, uint32_t d1,
                                      uint32_t d2, uint32_t d3)
{
    const uint32_t targetTag = target ? reinterpret_cast<FakeNotifyTarget *>(target)->mTag : 0;
    Emit(0x600, targetTag, msgId, d1, d2, d3);
    Emit(0x601, self ? self->mID : 0);
    return gSendRet;
}

// Stand-in for cGZWin::CallMessageHooks (0x930cba) and cGZWin::DoMessage (0x930c91) for DoMessage tests.
bool gHookRet = false;
bool gBaseDoMsgRet = false;
bool __fastcall FakeCallMessageHooks(cGZWin *, void *, WindowMessage *msg)
{
    Emit(0x610, msg->id, static_cast<Word>(msg->param1), static_cast<Word>(msg->param2));
    return gHookRet;
}
bool __fastcall FakeBaseDoMessage(cGZWin *, void *, WindowMessage *msg)
{
    Emit(0x611, msg->id, static_cast<Word>(msg->param1), static_cast<Word>(msg->param2));
    return gBaseDoMsgRet;
}

// Stand-in for cGZWin::Activate (0x9317d9) and cGZWin::Teardown (0x9330c1) and cGZWin::Invalidate (0x93186a).
bool gBaseActivateRet = true;
bool gBaseTeardownRet = true;
bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    self->mFlags |= 0x4000u;
    Emit(0x620, self->mFlags);
    return gBaseActivateRet;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    self->mFlags &= ~0x4000u;
    Emit(0x621, self->mFlags);
    return gBaseTeardownRet;
}
void __fastcall FakeInvalidate(cGZWin *self, void *)
{
    self->mNeedsRedraw = 1;
    Emit(0x622, self->mID);
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

void DumpBMP(Log &out, const void *obj, const FakeImage *img0, const FakeImage *img1)
{
    const auto *b = static_cast<const cGZWinBMP *>(obj);
    out.push_back(vtpair::ToGame(ReadWord(obj, 0)));
    out.push_back(vtpair::ToGame(ReadWord(obj, 0xf8)));
    out.push_back(b->mRefCount);
    out.push_back(b->mFlags);
    out.push_back(b->mNeedsRedraw);
    out.push_back(b->mImage == img0 ? 1u : (b->mImage == img1 ? 2u : (b->mImage == nullptr ? 0u : 3u)));
    out.push_back(b->mAlphaEnabled ? 1u : 0u);
    out.push_back(std::bit_cast<uint32_t>(b->mAlpha));
    out.push_back(static_cast<Word>(b->mImageRect.left));
    out.push_back(static_cast<Word>(b->mImageRect.top));
    out.push_back(static_cast<Word>(b->mImageRect.right));
    out.push_back(static_cast<Word>(b->mImageRect.bottom));
    out.push_back(b->mBitmapFlags);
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

// Full lifecycle + all virtual/non-virtual operations through both vtables (original vs ours).
DIFF_TEST(WinBMP_Run, 0x92f6fd)
{
    // Also reaches: 0x93741a (ctor), 0x937470 (dtor), 0x937490 (deleting dtor), 0x937837 (QueryInterface),
    // 0x9374b2 (DoMessage), 0x9377bb (Activate), 0x9379de (Teardown), 0x93780c (ContainsScreenPoint),
    // 0x9375f7 (Draw), 0x937545 (OnKeyDown, folded: already verified in db/status/cGZWinSlider.jsonl),
    // 0x93755f (OnKeyUp, folded: already verified in db/status/cGZWinSlider.jsonl), 0x937579 (OnMouseDown),
    // 0x9375cd (OnMouseUp), 0x9375a3 (OnMouseMove), 0x937942 (ClampImageRectToBounds), 0x937898 (SetImage),
    // 0x93779e (GetImage), 0x937870 (SetAlpha), 0x937789 (GetAlpha), 0x9378e6 (SetImageRect), 0x5c29ad (GetImageRect),
    // 0x9377ae (IsFlagSet), 0x9379c0 (SetFlag).
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn draw9(0x92bd70, shape::CodeOf(&GZWinDraw9SliceImage), &FakeDraw9Slice);
    shape::StandIn sendMsg(0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage);
    shape::StandIn callHooks(0x930cba, shape::OurVirtualBody<cGZWin>(&cGZWin::CallMessageHooks), &FakeCallMessageHooks);
    shape::StandIn baseDoMsg(0x930c91, shape::OurVirtualBody<cGZWin>(&cGZWin::DoMessage), &FakeBaseDoMessage);
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidate);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x92f6fd);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x93741a);

    constexpr uint32_t kSeeds = 400;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        std::vector<Log> sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 0x9e3779b9u + 7u);
            FakeImage img0;
            img0.mTag = 1;
            img0.mWidth = static_cast<int32_t>(rng() % 200) + 10;
            img0.mHeight = static_cast<int32_t>(rng() % 150) + 10;
            img0.mRect[0] = static_cast<int32_t>(rng() % 20) - 5;
            img0.mRect[1] = static_cast<int32_t>(rng() % 20) - 5;
            img0.mRect[2] = img0.mWidth;
            img0.mRect[3] = img0.mHeight;
            img0.mWidthJitter = (rng() % 3 == 0) ? 3 : 0;
            img0.mHeightJitter = (rng() % 3 == 0) ? 5 : 0;

            FakeImage img1;
            img1.mTag = 2;
            img1.mWidth = static_cast<int32_t>(rng() % 120) + 12;
            img1.mHeight = static_cast<int32_t>(rng() % 90) + 12;
            img1.mRect[0] = 3;
            img1.mRect[1] = 6;
            img1.mRect[2] = img1.mWidth;
            img1.mRect[3] = img1.mHeight;

            FakeDrawContext dc;
            FakeParent parent;
            FakeNotifyTarget notifyTarget;

            void *obj = nullptr;
            const bool viaFactory = (seed % 2 == 0);
            if (side == 0) {
                if (viaFactory) {
                    obj = origCreate();
                } else {
                    void *mem = TestGameNew(cGZWinBMP::kSize);
                    obj = origCtor(mem);
                }
            } else {
                if (viaFactory) {
                    obj = cGZWinBMP::Create();
                } else {
                    void *mem = TestGameNew(cGZWinBMP::kSize);
                    obj = ::new (mem) cGZWinBMP();
                }
            }

            auto *win = static_cast<cGZWinBMP *>(obj);
            void *face = static_cast<uint8_t *>(obj) + 0xf8;
            win->mID = 0x1000u + seed;
            win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&dc);
            win->mUserData = std::bit_cast<uint32_t>(&notifyTarget);
            win->mLocalArea[0] = static_cast<int32_t>(rng() % 40) - 10;
            win->mLocalArea[1] = static_cast<int32_t>(rng() % 40) - 10;
            win->mLocalArea[2] = win->mLocalArea[0] + static_cast<int32_t>(rng() % 180) + 20;
            win->mLocalArea[3] = win->mLocalArea[1] + static_cast<int32_t>(rng() % 140) + 20;
            win->mArea[0] = static_cast<int32_t>(rng() % 50) - 20;
            win->mArea[1] = static_cast<int32_t>(rng() % 50) - 20;
            win->mArea[2] = win->mArea[0] + static_cast<int32_t>(rng() % 180) + 20;
            win->mArea[3] = win->mArea[1] + static_cast<int32_t>(rng() % 140) + 20;
            win->mTag = 0x80000000u | (rng() & 0xffffffu);
            win->mBackgroundColor = rng();

            // Record initial constructed state.
            {
                Log snap;
                DumpBMP(snap, obj, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }

            for (int op = 0; op < 30; ++op) {
                gLog.clear();
                Log snap;
                const uint32_t kind = rng() % 17;
                switch (kind) {
                case 0: { // QueryInterface on +0 or +0xf8
                    static constexpr uint32_t kIids[] = {cIGZWinBitmap::kIID, 1u, 0x22ba0121u, 0xe98b2f57u, 0xdeadbeefu};
                    const uint32_t iid = kIids[rng() % 5];
                    void *out = reinterpret_cast<void *>(0x12345678u);
                    const bool viaFace = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(viaFace ? face : obj, 0, iid, &out);
                    snap.push_back(ok ? 1u : 0u);
                    const uint32_t rel = (out == obj) ? 1u : (out == face ? 2u : (out == reinterpret_cast<void *>(0x12345678u) ? 0u : 3u));
                    snap.push_back(rel);
                    break;
                }
                case 1: { // GetWindow (face slot 3)
                    void *w = CallSlot<void *>(face, 3);
                    snap.push_back(w == obj ? 1u : 0u);
                    break;
                }
                case 2: { // SetImage (face slot 4)
                    const uint32_t pick = rng() % 3;
                    cIGZLegacyImage *img = (pick == 0) ? nullptr : (pick == 1 ? &img0 : &img1);
                    CallSlot<void>(face, 4, img);
                    break;
                }
                case 3: { // GetImage (face slot 5)
                    img0.mQueryOk = (rng() & 1u) != 0;
                    img1.mQueryOk = (rng() & 1u) != 0;
                    void *out = reinterpret_cast<void *>(0xabcdef01u);
                    const bool ok = CallSlot<bool>(face, 5, 0x11223344u, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out == &img0 ? 1u : (out == &img1 ? 2u : 0u));
                    break;
                }
                case 4: { // SetAlpha / GetAlpha (face slots 6, 7)
                    const bool en = (rng() & 1u) != 0;
                    const float a = static_cast<float>(rng() % 256) / 255.0f;
                    CallSlot<void>(face, 6, en, a);
                    bool outEn = !en;
                    float outA = -1.0f;
                    CallSlot<void>(face, 7, &outEn, &outA);
                    snap.push_back(outEn ? 1u : 0u);
                    snap.push_back(std::bit_cast<uint32_t>(outA));
                    break;
                }
                case 5: { // SetImageRect / GetImageRect (face slots 8, 9)
                    const int32_t r[4] = {
                        static_cast<int32_t>(rng() % 80) - 20,
                        static_cast<int32_t>(rng() % 80) - 20,
                        static_cast<int32_t>(rng() % 240) - 10,
                        static_cast<int32_t>(rng() % 200) - 10,
                    };
                    CallSlot<void>(face, 8, r);
                    int32_t outR[4] = {9, 9, 9, 9};
                    CallSlot<void>(face, 9, outR);
                    for (int k = 0; k < 4; ++k) snap.push_back(static_cast<Word>(outR[k]));
                    break;
                }
                case 6: { // SetFlag / IsFlagSet (face slots 11, 10)
                    static constexpr uint32_t kMasks[] = {0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x3fu};
                    const uint32_t mask = kMasks[rng() % 7];
                    const bool on = (rng() & 1u) != 0;
                    CallSlot<void>(face, 11, mask, on);
                    const bool isSet = CallSlot<bool>(face, 10, mask);
                    snap.push_back(isSet ? 1u : 0u);
                    break;
                }
                case 7: { // Activate (slot 4)
                    gBaseActivateRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 4);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 8: { // Teardown (slot 5)
                    gBaseTeardownRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 5);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 9: { // Draw (slot 101)
                    if (rng() & 1u) win->mFlags |= 8u;
                    else win->mFlags &= ~8u;
                    const bool ok = CallSlot<bool>(obj, 101);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 10: { // DoMessage (slot 3)
                    static constexpr uint32_t kTypes[] = {0x1cu, 5u, 6u, 7u, 8u, 10u, 0xdu, 14u, 15u, 0x42u};
                    WindowMessage msg{};
                    msg.id = kTypes[rng() % 10];
                    msg.param1 = static_cast<int32_t>(rng() % 500);
                    msg.param2 = static_cast<int32_t>(rng() % 500);
                    msg.param3 = static_cast<int32_t>(rng());
                    gHookRet = (rng() % 5 == 0);
                    gBaseDoMsgRet = (rng() & 1u) != 0;
                    parent.mRet = (rng() & 1u) != 0;
                    win->mParent = (rng() % 3 == 0) ? nullptr : reinterpret_cast<ifaces::cIGZWin *>(&parent);
                    const bool ok = CallSlot<bool>(obj, 3, &msg);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(static_cast<Word>(msg.param1));
                    snap.push_back(static_cast<Word>(msg.param2));
                    win->mParent = nullptr;
                    break;
                }
                case 11: { // OnKeyDown (slot 151)
                    gSendRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 151, rng(), rng());
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 12: { // OnKeyUp (slot 152)
                    gSendRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 152, rng(), rng());
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 13: { // OnMouseDown (slot 155)
                    gSendRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 155, static_cast<int32_t>(rng() % 300),
                                                   static_cast<int32_t>(rng() % 300), rng());
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 14: { // OnMouseUp (slot 157)
                    gSendRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 157, static_cast<int32_t>(rng() % 300),
                                                   static_cast<int32_t>(rng() % 300), rng());
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 15: { // OnMouseMove (slot 159)
                    gSendRet = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(obj, 159, static_cast<int32_t>(rng() % 300),
                                                   static_cast<int32_t>(rng() % 300), rng());
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 16: { // ContainsScreenPoint (slot 77)
                    win->mScreenArea[0] = 10;
                    win->mScreenArea[1] = 20;
                    win->mScreenArea[2] = 110;
                    win->mScreenArea[3] = 120;
                    const int32_t x = static_cast<int32_t>(rng() % 140);
                    const int32_t y = static_cast<int32_t>(rng() % 140);
                    const bool hit = CallSlot<bool>(obj, 77, x, y);
                    snap.push_back(hit ? 1u : 0u);
                    break;
                }
                }
                snap.insert(snap.end(), gLog.begin(), gLog.end());
                DumpBMP(snap, obj, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }

            // Destroy via deleting destructor (slot 170, flags = 1).
            gLog.clear();
            CallSlot<void *>(obj, 170, 1u);
            Log dtorSnap = gLog;
            dtorSnap.push_back(img0.mRefs);
            dtorSnap.push_back(img1.mRefs);
            sideLogs[side].push_back(std::move(dtorSnap));
        }

        ++ctx.cases;
        for (size_t i = 0; i < sideLogs[0].size(); ++i) {
            if (!SameLogs(ctx, sideLogs[0][i], sideLogs[1][i], "WinBMP_Run", seed, static_cast<int>(i))) {
                return;
            }
        }
    }
}

// Direct check of cGZWinBMPAdapters::Construct / Destruct / DeletingDestructor (used by unreplaced subclasses).
DIFF_TEST(WinBMP_Adapters, 0x93741a)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x93741a);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x937470);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x937490);

    for (uint32_t flags = 0; flags <= 1; ++flags) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            FakeImage img;
            img.mTag = 5;
            img.mRefs = 2;
            void *mem = TestGameNew(cGZWinBMP::kSize);
            void *obj = (side == 0) ? origCtor(mem) : cGZWinBMPAdapters::Construct(mem, nullptr);
            auto *bmp = static_cast<cGZWinBMP *>(obj);
            bmp->mImage = &img;
            gLog.clear();
            if (flags == 0) {
                if (side == 0) origDtor(obj);
                else cGZWinBMPAdapters::Destruct(bmp, nullptr);
                logs[side] = gLog;
                logs[side].push_back(img.mRefs);
                TestGameDelete(mem, cGZWinBMP::kSize);
            } else {
                if (side == 0) origDelDtor(obj, 1u);
                else cGZWinBMPAdapters::DeletingDestructor(bmp, nullptr, 1u);
                logs[side] = gLog;
                logs[side].push_back(img.mRefs);
            }
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "WinBMP_Adapters", flags, 0)) {
            return;
        }
    }
}
