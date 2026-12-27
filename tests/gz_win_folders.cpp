// Differential tests for cGZWinFolders (src/ui/cGZWinFolders.h / src/ui/cGZWinFolders.size.cpp):
// whole standalone-shape 2-face MI class (cIGZWinFolders at +0, vtable 0xe59ed0; cGZWin at +4, vtable 0xe59f28).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "rz/cRZString.h"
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
    static uint32_t __fastcall GetWidth(FakeFont *self, void *, const void *text, uint32_t length)
    {
        const uint32_t w = length * self->mCharWidth;
        const uint32_t first = (text && length > 0) ? static_cast<const uint8_t *>(text)[0] : 0u;
        Emit(0x131, self->mTag, length, first, w);
        return w;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[49] = reinterpret_cast<void *>(&GetWidth);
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

struct FakeCtrlMgr {
    void **vptr = nullptr;
    FakeFont *mFontA = nullptr;
    FakeFont *mFontB = nullptr;
    FakeImage *mDefaultImage = nullptr;

    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
    {
        Emit(0x305, fontId);
        return (fontId == cGZWinFolders::kDefaultFontId) ? self->mFontA : self->mFontB;
    }
    static void *__fastcall GetImage(FakeCtrlMgr *self, void *, uint32_t imgId)
    {
        Emit(0x307, imgId);
        return self->mDefaultImage;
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

// Fake cGZWinFolderRow matching its 2-face layout (+0 cIGZWinFolderRow, +4 cGZWin, size 0x120).
struct FakeFolderRow {
    void **faceVptr = nullptr; // +0
    void **winVptr = nullptr;  // +4
    uint32_t mId = 0;
    uint32_t mRefs = 0;
    uint32_t mCapacity = 2;
    uint32_t mCount = 0;
    int32_t mMatchData = -999;
    std::string mMatchText;
    std::string mSelectedText = "sel";
    int32_t mSelectedData = 0;
    bool mHasSelection = false;

    static uint32_t __fastcall AddRef(FakeFolderRow *self, void *)
    {
        ++self->mRefs;
        Emit(0x401, self->mId, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeFolderRow *self, void *)
    {
        --self->mRefs;
        Emit(0x402, self->mId, self->mRefs);
        return self->mRefs;
    }
    static bool __fastcall AddElement(FakeFolderRow *self, void *, const cIGZString *text, int32_t data)
    {
        const uint32_t len = text ? text->Strlen() : 0u;
        const bool ok = self->mCount < self->mCapacity;
        if (ok) {
            ++self->mCount;
            self->mMatchData = data;
            if (text && text->ToChar()) self->mMatchText = text->ToChar();
            self->mSelectedData = data;
            self->mSelectedText = self->mMatchText;
            self->mHasSelection = true;
        }
        Emit(0x404, self->mId, len, static_cast<Word>(data), ok ? 1u : 0u);
        return ok;
    }
    static bool __fastcall ExpandTabs(FakeFolderRow *self, void *)
    {
        Emit(0x405, self->mId);
        return true;
    }
    static void __fastcall SetFont(FakeFolderRow *self, void *, cIGZFont *font)
    {
        const uint32_t tag = font ? reinterpret_cast<FakeFont *>(font)->mTag : 0u;
        Emit(0x406, self->mId, tag);
    }
    static void __fastcall ClearSelection(FakeFolderRow *self, void *)
    {
        self->mHasSelection = false;
        Emit(0x407, self->mId);
    }
    static bool __fastcall GetSelectedText(FakeFolderRow *self, void *, cIGZString *out)
    {
        Emit(0x409, self->mId, self->mHasSelection ? 1u : 0u);
        if (!self->mHasSelection) return false;
        out->FromChar(self->mSelectedText.c_str(), static_cast<uint32_t>(self->mSelectedText.size()));
        return true;
    }
    static bool __fastcall GetSelectedData(FakeFolderRow *self, void *, int32_t *out)
    {
        Emit(0x40a, self->mId, self->mHasSelection ? 1u : 0u);
        if (!self->mHasSelection) return false;
        *out = self->mSelectedData;
        return true;
    }
    static bool __fastcall SelectByData(FakeFolderRow *self, void *, int32_t data)
    {
        const bool ok = (self->mMatchData == data);
        if (ok) {
            self->mHasSelection = true;
            self->mSelectedData = data;
        }
        Emit(0x40b, self->mId, static_cast<Word>(data), ok ? 1u : 0u);
        return ok;
    }
    static bool __fastcall SelectByText(FakeFolderRow *self, void *, const cIGZString *text)
    {
        const bool ok = (text && text->ToChar() && self->mMatchText == text->ToChar());
        if (ok) {
            self->mHasSelection = true;
            self->mSelectedText = self->mMatchText;
        }
        Emit(0x40c, self->mId, text ? text->Strlen() : 0u, ok ? 1u : 0u);
        return ok;
    }

    // Window face (+4) slots called by cGZWinFolders: 5 (Teardown), 64 (SetArea), 66 (MoveTo), 83 (SetFlag), 101 (Draw).
    static FakeFolderRow *FromWin(void *winFace)
    {
        return reinterpret_cast<FakeFolderRow *>(static_cast<uint8_t *>(winFace) - 4);
    }
    static bool __fastcall WinTeardown(void *winFace, void *)
    {
        Emit(0x455, FromWin(winFace)->mId);
        return true;
    }
    static void __fastcall WinSetArea(void *winFace, void *, int32_t l, int32_t t, int32_t r, int32_t b)
    {
        Emit(0x464, FromWin(winFace)->mId, static_cast<Word>(l), static_cast<Word>(r), static_cast<Word>(b));
        (void)t;
    }
    static void __fastcall WinMoveTo(void *winFace, void *, int32_t x, int32_t y)
    {
        Emit(0x466, FromWin(winFace)->mId, static_cast<Word>(x), static_cast<Word>(y));
    }
    static uint32_t __fastcall WinSetFlag(void *winFace, void *, uint32_t mask, uint32_t val)
    {
        Emit(0x483, FromWin(winFace)->mId, mask, val);
        return 1;
    }
    static bool __fastcall WinDraw(void *winFace, void *)
    {
        Emit(0x4a1, FromWin(winFace)->mId);
        return true;
    }

    static void **FaceTable()
    {
        static void *slots[13]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[4] = reinterpret_cast<void *>(&AddElement);
            slots[5] = reinterpret_cast<void *>(&ExpandTabs);
            slots[6] = reinterpret_cast<void *>(&SetFont);
            slots[7] = reinterpret_cast<void *>(&ClearSelection);
            slots[9] = reinterpret_cast<void *>(&GetSelectedText);
            slots[10] = reinterpret_cast<void *>(&GetSelectedData);
            slots[11] = reinterpret_cast<void *>(&SelectByData);
            slots[12] = reinterpret_cast<void *>(&SelectByText);
            init = true;
        }
        return slots;
    }
    static void **WinTable()
    {
        static void *slots[173]{};
        static bool init = false;
        if (!init) {
            slots[5] = reinterpret_cast<void *>(&WinTeardown);
            slots[64] = reinterpret_cast<void *>(&WinSetArea);
            slots[66] = reinterpret_cast<void *>(&WinMoveTo);
            slots[83] = reinterpret_cast<void *>(&WinSetFlag);
            slots[101] = reinterpret_cast<void *>(&WinDraw);
            init = true;
        }
        return slots;
    }
};

uint32_t gNextRowId = 1;
uint32_t gRowCapacity = 2;
std::vector<FakeFolderRow *> gAllocatedRows;

cIGZWinFolderRow *__fastcall FakeRowCtor(void *mem, void *)
{
    auto *row = ::new (mem) FakeFolderRow();
    row->faceVptr = FakeFolderRow::FaceTable();
    row->winVptr = FakeFolderRow::WinTable();
    row->mId = gNextRowId++;
    row->mCapacity = gRowCapacity;
    gAllocatedRows.push_back(row);
    Emit(0x400, row->mId);
    return reinterpret_cast<cIGZWinFolderRow *>(row);
}

void __fastcall FakeRowSetImage(cIGZWinFolderRow *rawRow, void *, cIGZLegacyImage *image)
{
    auto *row = reinterpret_cast<FakeFolderRow *>(rawRow);
    const uint32_t tag = image ? static_cast<FakeImage *>(image)->mTag : 0u;
    Emit(0x4f0, row->mId, tag);
}

void FreeAllocatedRows()
{
    for (FakeFolderRow *r : gAllocatedRows) {
        r->~FakeFolderRow();
        ::operator delete(r, cGZWinFolderRow::kSize);
    }
    gAllocatedRows.clear();
}

// Stand-ins for cGZWin methods invoked by cGZWinFolders.
bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    self->mFlags |= 0x4000u;
    Emit(0x504, self->mFlags);
    return true;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    self->mFlags &= ~0x4000u;
    Emit(0x505, self->mFlags);
    return true;
}
bool __fastcall FakeInsertChild(cGZWin *, void *, ifaces::cIGZWin *child)
{
    const uint32_t id = child ? FakeFolderRow::FromWin(child)->mId : 0u;
    Emit(0x513, id);
    return true;
}
bool __fastcall FakeDestroyWindow(cGZWin *, void *, ifaces::cIGZWin *child)
{
    const uint32_t id = child ? FakeFolderRow::FromWin(child)->mId : 0u;
    Emit(0x515, id);
    return true;
}
void __fastcall FakeSetHeight(cGZWin *self, void *, int32_t h)
{
    self->mArea[3] = self->mArea[1] + h;
    Emit(0x53d, static_cast<Word>(h));
}
void __fastcall FakeInvalidate(cGZWin *self, void *)
{
    self->mNeedsRedraw = 1;
    Emit(0x569, self->mID);
}
bool __fastcall FakeSendWindowMessage(cGZWin *self, void *, ifaces::cIGZWin *target, uint32_t msgId, uint32_t d1,
                                      uint32_t d2, uint32_t d3)
{
    Emit(0x5a6, target ? 1u : 0u, msgId, d1, d2);
    Emit(0x5a7, d3, self ? self->mID : 0u);
    return true;
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

void DumpFolders(Log &out, const void *obj, const FakeFont *fA, const FakeFont *fB, const FakeImage *img0,
                 const FakeImage *img1)
{
    const auto *f = static_cast<const cGZWinFolders *>(obj);
    out.push_back(vtpair::ToGame(ReadWord(obj, 0)));
    out.push_back(vtpair::ToGame(ReadWord(obj, 4)));
    out.push_back(f->mRefCount);
    out.push_back(f->mFlags);
    out.push_back(f->mNeedsRedraw);
    for (int k = 0; k < 4; ++k) out.push_back(static_cast<Word>(f->mArea[k]));
    out.push_back(static_cast<Word>(f->mEntries.size()));
    for (const auto &e : f->mEntries) {
        out.push_back(e.mText.Strlen());
        out.push_back(static_cast<Word>(e.mData));
    }
    out.push_back(static_cast<Word>(f->mRows.size()));
    for (cIGZWinFolderRow *r : f->mRows) {
        out.push_back(reinterpret_cast<FakeFolderRow *>(r)->mId);
    }
    out.push_back(f->mFontId);
    out.push_back(f->mFont.Get() == reinterpret_cast<const cIGZFont *>(fA) ? 1u
                  : (f->mFont.Get() == reinterpret_cast<const cIGZFont *>(fB) ? 2u : 0u));
    out.push_back(f->mImage == img0 ? 1u : (f->mImage == img1 ? 2u : 0u));
    out.push_back(f->mTabImageHalfWidth);
    out.push_back(static_cast<Word>(f->mTabImageHeight));
    out.push_back(f->mDirty ? 1u : 0u);
    out.push_back(f->mRowCount);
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

DIFF_TEST(WinFolders_Run, 0x92f640)
{
    // Also reaches: 0x96b4e7 (ctor), 0x96b5ca (dtor), 0x96b62d (deleting dtor), 0x96c02d (QueryInterface),
    // 0x1c04e0 (GetWindow), 0x96b677 (AddElement), 0x96b6c8 (InsertElement), 0x96c627 (SelectByData),
    // 0x96c5b9 (SelectByText), 0x96b8e3 (RemoveElements), 0x96b8cc (ClearElements), 0x96be60 (GetSelectedText),
    // 0x96be42 (GetSelectedData), 0x96c45d (SetFontObject), 0x96be29 (GetFont), 0x96c48a (SetFont),
    // 0x96c544 (SetImage), 0x2112e7 (GetImage), 0x96c057 (RebuildRows), 0x96bd8c (GetElementCount),
    // 0x96bddd (GetElementWithData), 0x96bd9b (GetElement), 0x96bf5b (Activate), 0x96c6bd (Teardown),
    // 0x96bd26 (Draw), 0x96bbbe (OnMouseDown).
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn rowCtorPatch(0x96b487, const_cast<uint8_t *>(&ts2_cGZWinFolderRow_Constructor), &FakeRowCtor);
    shape::StandIn rowImgPatch(0x96c4db, &cGZWinFolderRow::SetImage, &FakeRowSetImage);
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn insChild(0x9334c2, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &FakeInsertChild);
    shape::StandIn dstWin(0x93061f, shape::OurVirtualBody<cGZWin>(&cGZWin::DestroyWindow), &FakeDestroyWindow);
    shape::StandIn setH(0x932f1b, shape::OurVirtualBody<cGZWin>(&cGZWin::SetHeight), &FakeSetHeight);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidate);
    shape::StandIn sendMsg(0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x92f640);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96b4e7);

    static const char *const kTabNames[] = {"TabA", "LongerTabB", "C", "FolderD", "ExtraTabE"};

    constexpr uint32_t kSeeds = 300;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        std::vector<Log> sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 0x85ebca6bu + 13u);
            gNextRowId = 1;
            gRowCapacity = (rng() % 3) + 1;

            FakeFont fontA;
            fontA.mTag = 1;
            fontA.mCharWidth = 6;
            FakeFont fontB;
            fontB.mTag = 2;
            fontB.mCharWidth = 9;

            FakeImage img0;
            img0.mTag = 10;
            img0.mWidth = (rng() % 2 == 0) ? 40 : 120; // tests sidePad <= 4 and > 4
            img0.mHeight = 20 + static_cast<int32_t>(rng() % 12);
            FakeImage img1;
            img1.mTag = 11;
            img1.mWidth = 80;
            img1.mHeight = 28;

            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFontA = &fontA;
            ctrlMgr.mFontB = &fontB;
            ctrlMgr.mDefaultImage = (rng() % 5 == 0) ? nullptr : &img0;
            globals.SetWord(0x10f51b0, std::bit_cast<uint32_t>(&ctrlMgr));

            void *obj = nullptr;
            const bool viaFactory = (seed % 2 == 0);
            if (side == 0) {
                if (viaFactory) {
                    obj = origCreate();
                } else {
                    void *mem = TestGameNew(cGZWinFolders::kSize);
                    obj = origCtor(mem);
                }
            } else {
                if (viaFactory) {
                    obj = cGZWinFolders::Create();
                } else {
                    void *mem = TestGameNew(cGZWinFolders::kSize);
                    obj = ::new (mem) cGZWinFolders();
                }
            }

            auto *fld = static_cast<cGZWinFolders *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;
            {
                Log snap;
                DumpFolders(snap, obj, &fontA, &fontB, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }
            fld->mID = 0x2000u + seed;
            fld->mArea[0] = 0;
            fld->mArea[1] = 0;
            fld->mArea[2] = 100 + static_cast<int32_t>(rng() % 180);
            fld->mArea[3] = 40;

            for (int op = 0; op < 32; ++op) {
                gLog.clear();
                Log snap;
                const uint32_t kind = rng() % 21;
                switch (kind) {
                case 0: { // QueryInterface on +0 or +4
                    static constexpr uint32_t kIids[] = {cIGZWinFolders::kIID, 1u, 0x22ba0121u, 0xe98b2f57u, 0xbad00001u};
                    const uint32_t iid = kIids[rng() % 5];
                    void *out = reinterpret_cast<void *>(0x11112222u);
                    const bool viaWin = (rng() & 1u) != 0;
                    const bool ok = CallSlot<bool>(viaWin ? winFace : obj, 0, iid, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out == obj ? 1u : (out == winFace ? 2u : 0u));
                    break;
                }
                case 1: { // GetWindow (slot 3)
                    void *w = CallSlot<void *>(obj, 3);
                    snap.push_back(w == winFace ? 1u : 0u);
                    break;
                }
                case 2: { // AddElement (slot 4)
                    cRZString s(kTabNames[rng() % 5]);
                    const int32_t data = static_cast<int32_t>(rng() % 6);
                    const bool ok = CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&s), data);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 3: { // InsertElement (slot 5)
                    cRZString s(kTabNames[rng() % 5]);
                    const uint32_t idx = rng() % 6;
                    const int32_t data = static_cast<int32_t>(rng() % 6);
                    const bool ok = CallSlot<bool>(obj, 5, idx, static_cast<const cIGZString *>(&s), data);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 4: { // SelectByData (slot 6)
                    if (fld->mFont.Get() == nullptr && fld->mDirty && fld->IsActivated()) {
                        CallSlot<void>(obj, 12, reinterpret_cast<cIGZFont *>(&fontA));
                    }
                    const int32_t data = static_cast<int32_t>(rng() % 7);
                    const bool ok = CallSlot<bool>(obj, 6, data);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 5: { // SelectByText (slot 7)
                    if (fld->mFont.Get() == nullptr && fld->mDirty && fld->IsActivated()) {
                        CallSlot<void>(obj, 12, reinterpret_cast<cIGZFont *>(&fontA));
                    }
                    cRZString s(kTabNames[rng() % 5]);
                    const bool ok = CallSlot<bool>(obj, 7, static_cast<const cIGZString *>(&s));
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 6: { // RemoveElements (slot 8)
                    if (!fld->mEntries.empty()) {
                        const int32_t start = static_cast<int32_t>(rng() % fld->mEntries.size());
                        const uint32_t count = rng() % 4;
                        const bool ok = CallSlot<bool>(obj, 8, start, count);
                        snap.push_back(ok ? 1u : 0u);
                    }
                    break;
                }
                case 7: { // ClearElements (slot 9)
                    CallSlot<void>(obj, 9);
                    break;
                }
                case 8: { // GetSelectedText (slot 10)
                    cRZString out("init");
                    const bool ok = CallSlot<bool>(obj, 10, static_cast<cIGZString *>(&out));
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out.Strlen());
                    break;
                }
                case 9: { // GetSelectedData (slot 11)
                    int32_t out = -77;
                    const bool ok = CallSlot<bool>(obj, 11, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(static_cast<Word>(out));
                    break;
                }
                case 10: { // SetFontObject (slot 12)
                    const uint32_t pick = rng() % 3;
                    cIGZFont *fn = (pick == 0) ? nullptr
                                               : reinterpret_cast<cIGZFont *>(pick == 1 ? &fontA : &fontB);
                    CallSlot<void>(obj, 12, fn);
                    break;
                }
                case 11: { // GetFont (slot 13)
                    uint32_t out = 0x55555555u;
                    const bool ok = CallSlot<bool>(obj, 13, &out);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out);
                    break;
                }
                case 12: { // SetFont (slot 14)
                    static constexpr uint32_t kIds[] = {0u, cGZWinFolders::kDefaultFontId, 0x12345678u};
                    const bool ok = CallSlot<bool>(obj, 14, kIds[rng() % 3]);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 13: { // SetImage / GetImage (slots 15, 16)
                    const uint32_t pick = rng() % 3;
                    cIGZLegacyImage *img = (pick == 0) ? nullptr : (pick == 1 ? &img0 : &img1);
                    CallSlot<void>(obj, 15, img);
                    cIGZLegacyImage *got = CallSlot<cIGZLegacyImage *>(obj, 16);
                    snap.push_back(got == img ? 1u : 0u);
                    break;
                }
                case 14: { // RebuildRows (slot 17)
                    if (fld->mFont.Get() == nullptr && fld->mDirty && fld->IsActivated()) {
                        CallSlot<void>(obj, 12, reinterpret_cast<cIGZFont *>(&fontA));
                    }
                    const bool ok = CallSlot<bool>(obj, 17);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 15: { // GetElementCount (slot 18)
                    uint32_t cnt = 999u;
                    CallSlot<void>(obj, 18, &cnt);
                    snap.push_back(cnt);
                    break;
                }
                case 16: { // GetElementWithData (slot 19)
                    cRZString out("init");
                    int32_t data = -88;
                    const int32_t idx = static_cast<int32_t>(rng() % 7) - 1;
                    const bool ok = CallSlot<bool>(obj, 19, idx, static_cast<cIGZString *>(&out), &data);
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out.Strlen());
                    snap.push_back(static_cast<Word>(data));
                    break;
                }
                case 17: { // GetElement (slot 20)
                    cRZString out("init");
                    const int32_t idx = static_cast<int32_t>(rng() % 7) - 1;
                    const bool ok = CallSlot<bool>(obj, 20, idx, static_cast<cIGZString *>(&out));
                    snap.push_back(ok ? 1u : 0u);
                    snap.push_back(out.Strlen());
                    break;
                }
                case 18: { // Activate (winFace slot 4)
                    const bool ok = CallSlot<bool>(winFace, 4);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 19: { // Teardown (winFace slot 5)
                    const bool ok = CallSlot<bool>(winFace, 5);
                    snap.push_back(ok ? 1u : 0u);
                    break;
                }
                case 20: { // Draw (winFace slot 101) & OnMouseDown (winFace slot 155)
                    if (fld->mFont.Get() == nullptr && fld->mDirty && fld->IsActivated()) {
                        CallSlot<void>(obj, 12, reinterpret_cast<cIGZFont *>(&fontA));
                    }
                    const bool dOk = CallSlot<bool>(winFace, 101);
                    snap.push_back(dOk ? 1u : 0u);
                    if (fld->mTabImageHeight > 4 && fld->mRowCount > 0) {
                        const int32_t y = static_cast<int32_t>(rng() % 120);
                        const bool mOk = CallSlot<bool>(winFace, 155, 10, y, 0u);
                        snap.push_back(mOk ? 1u : 0u);
                    }
                    break;
                }
                }
                snap.insert(snap.end(), gLog.begin(), gLog.end());
                DumpFolders(snap, obj, &fontA, &fontB, &img0, &img1);
                sideLogs[side].push_back(std::move(snap));
            }

            // Destroy via deleting destructor on +4 face (slot 170, flags = 1).
            gLog.clear();
            CallSlot<void *>(winFace, 170, 1u);
            Log dtorSnap = gLog;
            dtorSnap.push_back(fontA.mRefs);
            dtorSnap.push_back(fontB.mRefs);
            dtorSnap.push_back(img0.mRefs);
            dtorSnap.push_back(img1.mRefs);
            sideLogs[side].push_back(std::move(dtorSnap));

            FreeAllocatedRows();
        }

        ++ctx.cases;
        for (size_t i = 0; i < sideLogs[0].size(); ++i) {
            if (!SameLogs(ctx, sideLogs[0][i], sideLogs[1][i], "WinFolders_Run", seed, static_cast<int>(i))) {
                return;
            }
        }
    }
}

// Narrow edge cases for RebuildRows (narrow window failing maxTabWidth > GetWidth, and Activate with null ctrlMgr).
DIFF_TEST(WinFolders_Edges, 0x96c057)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn rowCtorPatch(0x96b487, const_cast<uint8_t *>(&ts2_cGZWinFolderRow_Constructor), &FakeRowCtor);
    shape::StandIn rowImgPatch(0x96c4db, &cGZWinFolderRow::SetImage, &FakeRowSetImage);
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn insChild(0x9334c2, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &FakeInsertChild);
    shape::StandIn dstWin(0x93061f, shape::OurVirtualBody<cGZWin>(&cGZWin::DestroyWindow), &FakeDestroyWindow);
    shape::StandIn setH(0x932f1b, shape::OurVirtualBody<cGZWin>(&cGZWin::SetHeight), &FakeSetHeight);
    shape::StandIn inv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidate);
    shape::StandIn sendMsg(0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x92f640);

    for (uint32_t mode = 0; mode < 3; ++mode) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gNextRowId = 1;
            gRowCapacity = 1;
            gLog.clear();
            FakeFont font;
            font.mTag = 1;
            font.mCharWidth = (mode == 0) ? 20 : 6;
            FakeImage img;
            img.mTag = 2;
            img.mWidth = 40;
            img.mHeight = 20;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFontA = &font;
            ctrlMgr.mFontB = &font;
            ctrlMgr.mDefaultImage = &img;
            globals.SetWord(0x10f51b0, (mode == 1) ? 0u : std::bit_cast<uint32_t>(&ctrlMgr));

            void *obj = (side == 0) ? origCreate() : cGZWinFolders::Create();
            auto *fld = static_cast<cGZWinFolders *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;

            if (mode == 0) {
                // maxTabWidth > GetWidth(): RebuildRows returns false and stays dirty.
                fld->mArea[0] = 0;
                fld->mArea[2] = 30;
                cRZString longName("VeryLongFolderTabName");
                CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&longName), 1);
                CallSlot<bool>(winFace, 4);
                logs[side].push_back(CallSlot<bool>(obj, 17) ? 1u : 0u);
            } else if (mode == 1) {
                // Null ctrlMgr during Activate: stays null font/image, no crash when empty entries.
                CallSlot<bool>(winFace, 4);
            } else {
                // Overflow row creation when existing rows reject AddElement, then exercise multi-row SelectByData /
                // SelectByText / Draw / OnMouseDown.
                fld->mArea[0] = 0;
                fld->mArea[2] = 200;
                cRZString a("A"), b("B"), c("C"), miss("Missing");
                CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&a), 1);
                CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&b), 2);
                CallSlot<bool>(obj, 4, static_cast<const cIGZString *>(&c), 3);
                CallSlot<bool>(winFace, 4);
                logs[side].push_back(fld->mRowCount);
                logs[side].push_back(CallSlot<bool>(obj, 6, 2) ? 1u : 0u);
                logs[side].push_back(CallSlot<bool>(obj, 7, static_cast<const cIGZString *>(&c)) ? 1u : 0u);
                logs[side].push_back(CallSlot<bool>(obj, 7, static_cast<const cIGZString *>(&miss)) ? 1u : 0u);
                logs[side].push_back(CallSlot<bool>(winFace, 101) ? 1u : 0u);
                logs[side].push_back(CallSlot<bool>(winFace, 155, 10, 20, 0u) ? 1u : 0u);
            }
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            DumpFolders(logs[side], obj, &font, &font, &img, &img);
            CallSlot<void *>(winFace, 170, 1u);
            FreeAllocatedRows();
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "WinFolders_Edges", mode, 0)) {
            return;
        }
    }
}
