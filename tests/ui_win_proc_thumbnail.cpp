// Differential tests for cTSWinProcThumbnail (src/ui/cTSWinProcThumbnail.h).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcThumbnail.h"
#include "ui_world_fx.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

constexpr uint32_t kCellUIServiceMgr = 0x10cc2a0;
constexpr uint32_t kRvaCtor = 0x75e6d8;
constexpr uint32_t kRvaDtor = 0x75e7ea;
constexpr uint32_t kRvaDelDtor = 0x75e8e2;
constexpr uint32_t kRvaQI = 0x75eac2;
constexpr uint32_t kRvaQIThumbThunk = 0x75eaff;
constexpr uint32_t kRvaQIMsgThunk = 0x75eb07;
constexpr uint32_t kRvaDoWinProcMessage = 0x75ea4b;
constexpr uint32_t kRvaOnGenMessage5 = 0x75efa3;
constexpr uint32_t kRvaOnGenMessage6 = 0x75f29a;
constexpr uint32_t kRvaRefreshThumbnail = 0x75eb0f;
constexpr uint32_t kRvaAttachToChild = 0x75e901;
constexpr uint32_t kRvaSetObject = 0x75eedb;
constexpr uint32_t kRvaSetObjectInfo = 0x75ef1e;
constexpr uint32_t kRvaSetImageKey = 0x75ef43;
constexpr uint32_t kRvaUpdateThumbnail = 0x75ee1f;
constexpr uint32_t kRvaSetUnidentifiedFlag = 0x75eed1;
constexpr uint32_t kRvaSetCaption = 0x75ef8e;
constexpr uint32_t kRvaDoMessage = 0x75e980;
constexpr uint32_t kRvaGZCOM = 0x1ae18du;

constexpr uint32_t kThumbFaceOffset = 8;
constexpr uint32_t kMsgFaceOffset = 12;

const vtpair::Entry kWinProcThumbnailVtPairs[] = {
    {"cTSWinProcThumbnail", cTSWinProcThumbnail::kOriginalVTable, &cTSWinProcThumbnail::OwnVTable},
    {"cTSWinProcThumbnail_thumb", cTSWinProcThumbnail::kOriginalThumbVTable, &cTSWinProcThumbnail::OwnThumbVTable},
    {"cTSWinProcThumbnail_msg", cTSWinProcThumbnail::kOriginalMessageVTable, &cTSWinProcThumbnail::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kWinProcThumbnailVtPairs);

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

void WriteOutPtr(uint32_t addr, const void *ptr)
{
    void *val = const_cast<void *>(ptr);
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &val, sizeof(val));
}

void Check(difftest::Context &ctx, bool cond, const char *msg)
{
    if (!cond) ctx.Fail("%s", msg);
}

template <class A, class B>
void CheckEq(difftest::Context &ctx, const A &a, const B &b, const char *msg)
{
    if (!(a == b)) ctx.Fail("%s: mismatch", msg);
}

void CheckLogs(difftest::Context &ctx, const std::vector<std::string> &orig, const std::vector<std::string> &ours,
               const char *msg)
{
    if (orig == ours) return;
    const size_t n = orig.size() < ours.size() ? orig.size() : ours.size();
    size_t i = 0;
    for (; i < n && orig[i] == ours[i]; ++i) {}
    ctx.Fail("%s: log diff at %zu (orig=%zu ours=%zu; orig='%s' ours='%s')", msg, i, orig.size(), ours.size(),
             i < orig.size() ? orig[i].c_str() : "<end>", i < ours.size() ? ours[i].c_str() : "<end>");
}

// 7/8/9-arg thumbnail service fake (cfx::Fake handles arities 0..5).
struct ThumbServiceFake {
    void *vt[40]{};
    void **vptr = nullptr;
    void *portalOut = nullptr;
    void *shadowOut = nullptr;
    void *objOut = nullptr;
    void *infoOut = nullptr;
    uint8_t objCached = 0;
    uint8_t infoCached = 0;
    bool portalRet = false;
    bool shadowRet = false;
    bool objRet = false;
    bool infoRet = false;

    static ThumbServiceFake *&Current()
    {
        static ThumbServiceFake *p = nullptr;
        return p;
    }

    static bool __fastcall GetPortalThumbnail(void *, void *, void *src, uint32_t w, uint32_t h, uint32_t iid,
                                              void **out, uint32_t flag49, uint32_t smallIcon)
    {
        auto *s = Current();
        Log("thumb.GetPortal(" + std::to_string(src != nullptr) + "," + std::to_string(w) + "x" + std::to_string(h) +
            "," + Hex(iid) + "," + std::to_string(flag49 & 0xffu) + "," + std::to_string(smallIcon & 0xffu) + ")");
        if (out && s->portalOut) {
            *out = s->portalOut;
            static_cast<cIGZUnknown *>(s->portalOut)->AddRef();
        }
        return s->portalRet;
    }

    static bool __fastcall GetShadowThumbnail(void *, void *, void *src, uint32_t w, uint32_t h, int32_t ox,
                                              int32_t oy, uint32_t iid, void **out, uint32_t flag49,
                                              uint32_t smallIcon)
    {
        auto *s = Current();
        Log("thumb.GetShadow(" + std::to_string(src != nullptr) + "," + std::to_string(w) + "x" + std::to_string(h) +
            "," + std::to_string(ox) + "," + std::to_string(oy) + "," + Hex(iid) + "," +
            std::to_string(flag49 & 0xffu) + "," + std::to_string(smallIcon & 0xffu) + ")");
        if (out && s->shadowOut) {
            *out = s->shadowOut;
            static_cast<cIGZUnknown *>(s->shadowOut)->AddRef();
        }
        return s->shadowRet;
    }

    static bool __fastcall RenderObjectThumbnail(void *, void *, uint8_t *isCached, void *src, uint32_t w, uint32_t h,
                                                 uint32_t iid, void **out, uint32_t one, uint32_t option)
    {
        auto *s = Current();
        Log("thumb.RenderObject(" + std::to_string(src != nullptr) + "," + std::to_string(w) + "x" +
            std::to_string(h) + "," + Hex(iid) + "," + std::to_string(one & 0xffu) + "," + std::to_string(option) +
            ")");
        if (isCached) *isCached = s->infoCached;
        if (out && s->infoOut) {
            *out = s->infoOut;
            static_cast<cIGZUnknown *>(s->infoOut)->AddRef();
        }
        return s->infoRet;
    }

    static bool __fastcall GetObjectInstanceThumbnail(void *, void *, uint8_t *isCached, void *obj, uint32_t w,
                                                      uint32_t h, uint32_t iid, void **out, uint32_t one,
                                                      uint32_t option)
    {
        auto *s = Current();
        Log("thumb.GetObjectInstance(" + std::to_string(obj != nullptr) + "," + std::to_string(w) + "x" +
            std::to_string(h) + "," + Hex(iid) + "," + std::to_string(one & 0xffu) + "," + std::to_string(option) +
            ")");
        if (isCached) *isCached = s->objCached;
        if (out && s->objOut) {
            *out = s->objOut;
            static_cast<cIGZUnknown *>(s->objOut)->AddRef();
        }
        return s->objRet;
    }

    ThumbServiceFake()
    {
        vt[10] = reinterpret_cast<void *>(&GetPortalThumbnail);
        vt[22] = reinterpret_cast<void *>(&GetShadowThumbnail);
        vt[29] = reinterpret_cast<void *>(&RenderObjectThumbnail);
        vt[33] = reinterpret_cast<void *>(&GetObjectInstanceThumbnail);
        vptr = vt;
    }

    void *get() { return &vptr; }
};

cIGZCOM *gFakeCom = nullptr;
cIGZCOM *__cdecl StandGZCOM() { return gFakeCom; }

void AttachBasicWin(Fake &w, int32_t width, int32_t height, bool visible = true, Fake *parent = nullptr,
                    uint32_t id = 0)
{
    uiworld::CountRefs(w);
    w.On(uiworld::slot::kWinGetParent, 0, [parent](void *, const uint32_t *) {
        return parent ? U(parent->get()) : 0u;
    });
    w.On(uiworld::slot::kWinGetWidth, 0, [width](void *, const uint32_t *) { return static_cast<uint32_t>(width); });
    w.On(uiworld::slot::kWinGetHeight, 0, [height](void *, const uint32_t *) { return static_cast<uint32_t>(height); });
    w.On(uiworld::slot::kWinGetID, 0, [&w, id](void *, const uint32_t *) {
        Log(w.obj.label + ".GetID");
        return id;
    });
    w.On(uiworld::slot::kWinSetFlag, 2, [&w](void *, const uint32_t *a) {
        Log(w.obj.label + ".SetFlag(" + Hex(a[0]) + "," + std::to_string(a[1] & 0xffu) + ")");
        return 0u;
    });
    w.On(uiworld::slot::kWinSetVisible, 1, [&w](void *, const uint32_t *a) {
        Log(w.obj.label + ".SetVisible(" + std::to_string(a[0]) + ")");
        return 0u;
    });
    w.On(uiworld::slot::kWinHide, 0, [&w](void *, const uint32_t *) {
        Log(w.obj.label + ".Hide");
        return 0u;
    });
    w.On(uiworld::slot::kWinIsVisible, 0, [visible](void *, const uint32_t *) { return visible ? 1u : 0u; });
    w.On(uiworld::slot::kWinInvalidate, 0, [&w](void *, const uint32_t *) {
        Log(w.obj.label + ".Invalidate");
        return 0u;
    });
    w.On(90, 1, [&w](void *, const uint32_t *a) {
        auto *str = reinterpret_cast<const cIGZString *>(a[0]);
        Log(w.obj.label + ".SetCaption(" + std::string(str && str->Data() ? str->Data() : "") + ")");
        return 1u;
    });
}

void AttachBmpFace(Fake &bmp, Fake &win, Fake *image, bool getImageOk = true)
{
    uiworld::CountRefs(bmp);
    bmp.On(3, 0, [&win](void *, const uint32_t *) { return U(win.get()); });
    bmp.On(4, 1, [&bmp](void *, const uint32_t *a) {
        Log(bmp.obj.label + ".SetImage(" + std::to_string(a[0] != 0) + ")");
        return 0u;
    });
    bmp.On(5, 2, [&bmp, image, getImageOk](void *, const uint32_t *a) {
        Log(bmp.obj.label + ".GetImage(" + Hex(a[0]) + ")");
        if (getImageOk && image) {
            image->obj.vt; // touch
            WriteOutPtr(a[1], image->get());
            static_cast<cIGZUnknown *>(image->get())->AddRef();
            return 1u;
        }
        WriteOutPtr(a[1], nullptr);
        return 0u;
    });
}

void AttachBuffer(Fake &buf, uint32_t w, uint32_t h, uint32_t format, uint32_t bits, bool lockOk,
                  void *pixels = nullptr, uint32_t stride = 0)
{
    uiworld::CountRefs(buf);
    buf.On(3, 4, [&buf](void *, const uint32_t *a) {
        Log(buf.obj.label + ".Init(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
            std::to_string(a[2]) + "," + std::to_string(a[3]) + ")");
        return 1u;
    });
    buf.On(6, 1, [&buf, lockOk](void *, const uint32_t *a) {
        Log(buf.obj.label + ".Lock(" + Hex(a[0]) + ")");
        return lockOk ? 1u : 0u;
    });
    buf.On(7, 1, [&buf](void *, const uint32_t *a) {
        Log(buf.obj.label + ".Unlock(" + Hex(a[0]) + ")");
        return 1u;
    });
    buf.On(9, 0, [w](void *, const uint32_t *) { return w; });
    buf.On(10, 0, [h](void *, const uint32_t *) { return h; });
    buf.On(15, 1, [format, bits](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<cGZColorType *>(a[0]);
        out->format = format;
        out->bits = bits;
        return a[0];
    });
    buf.On(18, 2, [&buf](void *, const uint32_t *a) {
        Log(buf.obj.label + ".Fill(" + Hex(a[0]) + "," + std::to_string(a[1] != 0) + ")");
        return 1u;
    });
    buf.On(34, 0, [pixels](void *, const uint32_t *) { return U(pixels); });
    buf.On(35, 0, [stride](void *, const uint32_t *) { return stride; });
}

void AttachMsgServer(Fake &srv, Fake &fw)
{
    uiworld::CountRefs(srv);
    srv.On(uiworld::slot::kMsgServerAddNotification, 2, [](void *, const uint32_t *a) {
        Log("msg.Add(" + Hex(a[1]) + ")");
        return 1u;
    });
    srv.On(uiworld::slot::kMsgServerRemoveNotification, 2, [](void *, const uint32_t *a) {
        Log("msg.Remove(" + Hex(a[1]) + ")");
        return 1u;
    });
    fw.On(uiworld::slot::kFrameworkGetSystemService, 3, [&srv](void *, const uint32_t *a) {
        WriteOutPtr(a[2], srv.get());
        static_cast<cIGZUnknown *>(srv.get())->AddRef();
        return 1u;
    });
}

// -----------------------------------------------------------------------------
// 1. Ctor, Dtor, DeletingDestructor, Folded slots, SetUsesCache, SetCaption
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_CtorDtorAndSimpleSlots, 0x75e6d8)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using SetByteFn = void(__thiscall *)(void *, uint32_t);
    using SetCaptionFn = void(__thiscall *)(void *, const cIGZString *);
    using AsWinProcFn = void *(__thiscall *)(void *);
    using GetWinFn = void *(__thiscall *)(void *);

    auto origCtor = ctx.Original<CtorFn>(kRvaCtor);
    auto origDtor = ctx.Original<DtorFn>(kRvaDtor);
    auto origDelDtor = ctx.Original<DelDtorFn>(kRvaDelDtor);
    auto origSetUnid = ctx.Original<SetByteFn>(kRvaSetUnidentifiedFlag);
    auto origSetCaption = ctx.Original<SetCaptionFn>(kRvaSetCaption);
    auto origAsWinProc = ctx.Original<AsWinProcFn>(0x5bde30);
    auto origGetWin = ctx.Original<GetWinFn>(0x149cf0);
    auto origSetSmall = ctx.Original<SetByteFn>(0x44cfc0);

    // Constructor state & AllocationCounter balance across ctor+dtor.
    {
        auto snapshot = [&](bool ours) {
            std::vector<uint32_t> vals;
            vals.reserve(16);
            difftest::AllocationCounter alloc;
            const auto before = alloc.Blocks();
            {
                auto *mem = static_cast<uint8_t *>(::operator new(cTSWinProcThumbnail::kSize));
                std::memset(mem, 0xaa, cTSWinProcThumbnail::kSize);
                if (ours) {
                    new (mem) cTSWinProcThumbnail();
                } else {
                    origCtor(mem);
                }
                auto *obj = reinterpret_cast<cTSWinProcThumbnail *>(mem);
                CheckEq(ctx, obj->mMessageIds.size(), static_cast<size_t>(1), "ctor mMessageIds.size");
                Check(ctx, obj->mMessageIds.count(cTSWinProcThumbnail::kMsgObjectChanged) == 1, "ctor has 0xc7");
                vals.push_back(obj->mRefCount);
                vals.push_back(obj->mBgColor);
                vals.push_back(static_cast<uint32_t>(obj->mShadowOffsetX));
                vals.push_back(static_cast<uint32_t>(obj->mShadowOffsetY));
                vals.push_back(obj->mUseSmallIcon ? 1u : 0u);
                vals.push_back(obj->mUsesCache ? 1u : 0u);
                vals.push_back(U(obj->mWindow.Get()));
                vals.push_back(U(obj->mThumbBmp.Get()));
                vals.push_back(U(obj->mThumbMask.Get()));
                vals.push_back(U(obj->mShadowBmp.Get()));
                vals.push_back(U(obj->mShadowMask.Get()));
                vals.push_back(U(obj->mBgBmp.Get()));
                vals.push_back(U(obj->mBgMask.Get()));
                vals.push_back(U(obj->mObject.Get()));
                vals.push_back(U(obj->mObjectInfo.Get()));

                if (ours) {
                    obj->~cTSWinProcThumbnail();
                } else {
                    origDtor(mem);
                }
                ::operator delete(mem);
            }
            CheckEq(ctx, alloc.Blocks(), before, ours ? "our ctor+dtor alloc leak" : "orig ctor+dtor alloc leak");
            return vals;
        };
        Check(ctx, snapshot(false) == snapshot(true), "ctor fields");
    }

    // Dtor exact reverse release order of all 9 counted refs.
    {
        std::array<Fake, 9> fakes = {Fake{"win"}, Fake{"tBmp"}, Fake{"tMsk"}, Fake{"sBmp"}, Fake{"sMsk"},
                                     Fake{"bBmp"}, Fake{"bMsk"}, Fake{"obj"}, Fake{"info"}};
        std::array<std::shared_ptr<uiworld::RefState>, 9> refs;
        for (size_t i = 0; i < fakes.size(); ++i) refs[i] = uiworld::CountRefs(fakes[i]);
        auto runDtor = [&](bool ours) {
            auto *mem = static_cast<uint8_t *>(::operator new(cTSWinProcThumbnail::kSize));
            if (ours) new (mem) cTSWinProcThumbnail();
            else origCtor(mem);
            auto *obj = reinterpret_cast<cTSWinProcThumbnail *>(mem);
            obj->mWindow.Assign(static_cast<ifaces::cIGZWin *>(fakes[0].get()));
            obj->mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[1].get()));
            obj->mThumbMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[2].get()));
            obj->mShadowBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[3].get()));
            obj->mShadowMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[4].get()));
            obj->mBgBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[5].get()));
            obj->mBgMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[6].get()));
            obj->mObject.Assign(reinterpret_cast<cIGZUnknown *>(fakes[7].get()));
            obj->mObjectInfo.Assign(reinterpret_cast<cITSObjectSelector *>(fakes[8].get()));
            for (auto &r : refs) r->Reset();
            gLog.clear();
            if (ours) obj->~cTSWinProcThumbnail();
            else origDtor(mem);
            ::operator delete(mem);
            return gLog;
        };
        CheckLogs(ctx, runDtor(false), runDtor(true), "dtor release order");
    }

    // DeletingDestructor with flags=0 and flags=1 (check AllocationCounter).
    for (uint32_t flags : {0u, 1u}) {
        auto runDel = [&](bool ours) {
            difftest::AllocationCounter alloc;
            const auto before = alloc.Blocks();
            auto *mem = static_cast<uint8_t *>(::operator new(cTSWinProcThumbnail::kSize));
            if (ours) new (mem) cTSWinProcThumbnail();
            else origCtor(mem);
            void *ret = ours ? static_cast<void *>(cTSWinProcThumbnailAdapters::DeletingDestructor(
                                   reinterpret_cast<cTSWinProcThumbnail *>(mem), nullptr, flags))
                             : origDelDtor(mem, flags);
            Check(ctx, ret == mem, "DeletingDestructor returns self");
            const auto afterCall = alloc.Blocks() - before;
            if ((flags & 1u) == 0) {
                CheckEq(ctx, afterCall, static_cast<decltype(afterCall)>(1), "DeletingDestructor(0) keeps outer block");
                ::operator delete(mem);
            } else {
                CheckEq(ctx, afterCall, static_cast<decltype(afterCall)>(0), "DeletingDestructor(1) frees outer block");
            }
            CheckEq(ctx, alloc.Blocks(), before, "DeletingDestructor balanced allocs");
        };
        runDel(false);
        runDel(true);
    }

    // Folded slots + SetUsesCache (junk upper bytes) + real vtable check.
    {
        Fake win{"win"};
        AttachBasicWin(win, 64, 64);
        cTSWinProcThumbnail a, b;
        Check(ctx, origAsWinProc(reinterpret_cast<uint8_t *>(&a) + kThumbFaceOffset) == &a, "orig AsWinProc");
        Check(ctx, static_cast<cITSWinProcThumbnail *>(&b)->AsWinProc() == &b, "our AsWinProc");

        a.mWindow.Assign(static_cast<ifaces::cIGZWin *>(win.get()));
        b.mWindow.Assign(static_cast<ifaces::cIGZWin *>(win.get()));
        Check(ctx, origGetWin(reinterpret_cast<uint8_t *>(&a) + kThumbFaceOffset) == win.get(), "orig GetWindow");
        Check(ctx, static_cast<cITSWinProcThumbnail *>(&b)->GetWindow() == win.get(), "our GetWindow");

        for (uint32_t arg : {0xffffff00u, 0x0000ff01u, 0u, 1u}) {
            origSetSmall(reinterpret_cast<uint8_t *>(&a) + kThumbFaceOffset, arg);
            static_cast<cITSWinProcThumbnail *>(&b)->SetUseSmallIcon((arg & 0xffu) != 0);
            CheckEq(ctx, a.mUseSmallIcon, b.mUseSmallIcon, "SetUseSmallIcon");

            origSetUnid(reinterpret_cast<uint8_t *>(&a) + kThumbFaceOffset, arg);
            cTSWinProcThumbnailAdapters::SetUsesCache(&b, nullptr, arg);
            CheckEq(ctx, a.mUsesCache, b.mUsesCache, "SetUsesCache");
        }
    }

    // SetCaption with null and non-null mWindow.
    for (int hasWin = 0; hasWin <= 1; ++hasWin) {
        Fake win{"win"};
        AttachBasicWin(win, 32, 32);
        cRZString caption("Portrait");
        auto runCap = [&](bool ours) {
            gLog.clear();
            cTSWinProcThumbnail obj;
            if (hasWin) obj.mWindow.Assign(static_cast<ifaces::cIGZWin *>(win.get()));
            if (ours) {
                cTSWinProcThumbnailAdapters::SetCaption(&obj, nullptr, caption.AsInterface());
            } else {
                origSetCaption(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, caption.AsInterface());
            }
            return gLog;
        };
        CheckLogs(ctx, runCap(false), runCap(true), hasWin ? "SetCaption win" : "SetCaption null");
    }
}

// -----------------------------------------------------------------------------
// 2. QueryInterface (0x75eac2) and +8/+12 adjustor thunks (0x75eaff, 0x75eb07)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_QueryInterface, 0x75eac2)
{
    using QIFn = bool(__thiscall *)(void *, uint32_t, void **);
    auto origQI = ctx.Original<QIFn>(kRvaQI);
    auto origQIThumb = ctx.Original<QIFn>(kRvaQIThumbThunk);
    auto origQIMsg = ctx.Original<QIFn>(kRvaQIMsgThunk);

    for (uint32_t iid : {cITSWinProcThumbnail::kIID, cIGZWinProc::kIid, 1u, 0xdeadbeefu}) {
        for (int nullOut = 0; nullOut <= 1; ++nullOut) {
            cTSWinProcThumbnail a, b;
            void *pA = reinterpret_cast<void *>(0x1234u), *pB = reinterpret_cast<void *>(0x1234u);
            const bool rA = origQI(&a, iid, nullOut ? nullptr : &pA);
            const bool rB = cTSWinProcThumbnailAdapters::QueryInterface(&b, nullptr, iid, nullOut ? nullptr : &pB);
            CheckEq(ctx, rA, rB, "QI return");
            if (!nullOut && rA) {
                CheckEq(ctx, static_cast<uint8_t *>(pA) - reinterpret_cast<uint8_t *>(&a),
                        static_cast<uint8_t *>(pB) - reinterpret_cast<uint8_t *>(&b), "QI face offset");
                CheckEq(ctx, a.mRefCount, b.mRefCount, "QI refcount");
                a.mRefCount = 0;
                b.mRefCount = 0;
            }
            if (!nullOut) {
                void *tA = nullptr, *tB = nullptr;
                const bool trA = origQIThumb(reinterpret_cast<uint8_t *>(&a) + kThumbFaceOffset, iid, &tA);
                const bool trB = static_cast<cITSWinProcThumbnail *>(&b)->QueryInterface(iid, &tB);
                CheckEq(ctx, trA, trB, "QI +8 thunk ret");
                if (trA) {
                    CheckEq(ctx, static_cast<uint8_t *>(tA) - reinterpret_cast<uint8_t *>(&a),
                            static_cast<uint8_t *>(tB) - reinterpret_cast<uint8_t *>(&b), "QI +8 thunk offset");
                    a.mRefCount = 0;
                    b.mRefCount = 0;
                }
                void *mA = nullptr, *mB = nullptr;
                const bool mrA = origQIMsg(reinterpret_cast<uint8_t *>(&a) + kMsgFaceOffset, iid, &mA);
                const bool mrB = static_cast<cIGZMessageTarget2 *>(&b)->QueryInterface(iid, &mB);
                CheckEq(ctx, mrA, mrB, "QI +12 thunk ret");
                if (mrA) {
                    CheckEq(ctx, static_cast<uint8_t *>(mA) - reinterpret_cast<uint8_t *>(&a),
                            static_cast<uint8_t *>(mB) - reinterpret_cast<uint8_t *>(&b), "QI +12 thunk offset");
                    a.mRefCount = 0;
                    b.mRefCount = 0;
                }
            }
        }
    }
}

// -----------------------------------------------------------------------------
// 3. DoWinProcMessage (0x75ea4b) and AttachToChild (0x75e901)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_MessagesAndAttach, 0x75ea4b)
{
    uiworld::World world(ctx);
    world.haveWinMgr = false;
    world.cells.Set(uiworld::kCellWinMgrCache, 0u);

    using DoWinMsgFn = bool(__thiscall *)(void *, ifaces::cIGZWin *, WindowMessage *);
    using AttachFn = bool(__thiscall *)(void *, cIGZWin *, uint32_t);
    auto origDoWinMsg = ctx.Original<DoWinMsgFn>(kRvaDoWinProcMessage);
    auto origAttach = ctx.Original<AttachFn>(kRvaAttachToChild);

    // DoWinProcMessage: null mWindow, null parent, kMouseDown (7), kMouseDownR (8), other (0x10).
    for (int sc = 0; sc < 5; ++sc) {
        Fake parent{"parent"}, win{"win"}, wm{"wm"};
        AttachBasicWin(parent, 100, 100, true, nullptr, 0x10u);
        AttachBasicWin(win, 32, 32, true, sc == 1 ? nullptr : &parent, 0x77u);
        wm.On(13, 2, [](void *, const uint32_t *a) {
            auto *msg = reinterpret_cast<const WindowMessage *>(a[1]);
            Log("wm.Post(" + Hex(msg->id) + "," + Hex(static_cast<uint32_t>(msg->param1)) + "," +
                Hex(static_cast<uint32_t>(msg->param2)) + "," + Hex(msg->param3) + ")");
            return 1u;
        });
        parent.On(6, 0, [&wm](void *, const uint32_t *) { return U(wm.get()); });

        WindowMessage msg{};
        msg.id = (sc == 2) ? WindowMessage::kMouseDown
                           : ((sc == 3) ? WindowMessage::kMouseDownR : WindowMessage::kFocusLost);
        auto run = [&](bool ours) {
            gLog.clear();
            cTSWinProcThumbnail obj;
            if (sc != 0) obj.mWindow.Assign(static_cast<ifaces::cIGZWin *>(win.get()));
            bool r = ours ? cTSWinProcThumbnailAdapters::DoWinProcMessage(
                                &obj, nullptr, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg)
                          : origDoWinMsg(&obj, reinterpret_cast<ifaces::cIGZWin *>(win.get()), &msg);
            return std::make_pair(r, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, o.first, n.first, ("DoWinProcMessage ret " + std::to_string(sc)).c_str());
        CheckLogs(ctx, o.second, n.second, ("DoWinProcMessage log " + std::to_string(sc)).c_str());
    }

    // AttachToChild: null parent, missing child, SetWinProc=false, SetWinProc=true.
    for (int sc = 0; sc < 4; ++sc) {
        Fake parent{"parent"}, child{"child"};
        auto childRefs = uiworld::CountRefs(child);
        child.On(uiworld::slot::kWinGenSetWinProc, 1, [sc](void *, const uint32_t *a) {
            Log("child.SetWinProc(" + std::to_string(a[0] != 0) + ")");
            return (sc == 3) ? 1u : 0u;
        });
        parent.On(uiworld::slot::kWinGetChildInterface, 3, [sc, &child](void *, const uint32_t *a) {
            Log("parent.GetChildIface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (sc >= 2) {
                WriteOutPtr(a[2], child.get());
                static_cast<cIGZUnknown *>(child.get())->AddRef();
                return 1u;
            }
            WriteOutPtr(a[2], nullptr);
            return 0u;
        });
        auto run = [&](bool ours) {
            childRefs->Reset();
            gLog.clear();
            cTSWinProcThumbnail obj;
            bool r = ours ? cTSWinProcThumbnailAdapters::AttachToChild(
                                &obj, nullptr, sc == 0 ? nullptr : reinterpret_cast<cIGZWin *>(parent.get()), 0x3001u)
                          : origAttach(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset,
                                       sc == 0 ? nullptr : reinterpret_cast<cIGZWin *>(parent.get()), 0x3001u);
            return std::make_pair(r, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, o.first, n.first, ("AttachToChild ret " + std::to_string(sc)).c_str());
        CheckLogs(ctx, o.second, n.second, ("AttachToChild log " + std::to_string(sc)).c_str());
    }
}

// -----------------------------------------------------------------------------
// 4. OnGenMessage5 (0x75efa3) and OnGenMessage6 (0x75f29a)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_OnGenMessage5And6, 0x75efa3)
{
    uiworld::World world(ctx);
    Fake msgSrv{"msgSrv"}, fw{"fw"};
    AttachMsgServer(msgSrv, fw);
    world.cells.Set(uiworld::kCellFramework, fw.get());
    world.cells.Set(uiworld::kCellMsgServer, msgSrv.get());

    Fake com{"com"};
    gFakeCom = reinterpret_cast<cIGZCOM *>(com.get());
    shape::StandIn comPatch(kRvaGZCOM, &GZCOM, &StandGZCOM);

    using MsgFn = bool(__thiscall *)(void *, ifaces::cIGZWin *, WindowMessage *);
    auto origMsg5 = ctx.Original<MsgFn>(kRvaOnGenMessage5);
    auto origMsg6 = ctx.Original<MsgFn>(kRvaOnGenMessage6);

    struct Case {
        bool hasWin;
        bool hasProps;
        bool hasX;
        bool hasY;
        bool hasThumb;
        bool hasThumbMask;
        bool hasShadow;
        bool hasShadowMask;
        bool hasBg;
        bool hasBgMask;
        uint32_t comRet;
        bool prePopulate;
    };
    const std::vector<Case> cases = {
        {false, false, false, false, false, false, false, false, false, false, 0u, false},
        {true, true, true, true, true, true, true, true, true, true, 1u, true},
        {true, true, true, false, true, false, false, false, true, false, 1u, false},
        {true, true, false, true, false, false, true, false, true, true, 0x00000100u, false},
        {true, false, false, false, false, false, false, false, false, false, 0u, false},
    };

    for (size_t ci = 0; ci < cases.size(); ++ci) {
        const auto &tc = cases[ci];
        Fake win{"win"}, propWin{"propWin"}, propX{"propX"}, propY{"propY"};
        Fake tBmp{"tBmp"}, tWin{"tWin"}, tMask{"tMask"};
        Fake sBmp{"sBmp"}, sWin{"sWin"}, sMask{"sMask"};
        Fake bBmp{"bBmp"}, bWin{"bWin"}, bMask{"bMask"};
        Fake newBgBuf{"newBgBuf"};
        Fake oldT{"oldT"}, oldTM{"oldTM"}, oldS{"oldS"}, oldSM{"oldSM"}, oldB{"oldB"}, oldBM{"oldBM"};

        AttachBasicWin(win, 100, 100);
        AttachBasicWin(tWin, 40, 40);
        AttachBasicWin(sWin, 44, 44);
        AttachBasicWin(bWin, 48, 36);
        AttachBuffer(tMask, 32, 32, 9, 32, false);
        AttachBuffer(sMask, 34, 34, 9, 32, false);
        AttachBuffer(bMask, 24, 28, 7, 16, false);
        AttachBuffer(newBgBuf, 24, 28, 7, 16, false);
        AttachBmpFace(tBmp, tWin, tc.hasThumbMask ? &tMask : nullptr, tc.hasThumbMask);
        AttachBmpFace(sBmp, sWin, tc.hasShadowMask ? &sMask : nullptr, tc.hasShadowMask);
        AttachBmpFace(bBmp, bWin, tc.hasBgMask ? &bMask : nullptr, tc.hasBgMask);

        for (Fake *old : {&oldT, &oldTM, &oldS, &oldSM, &oldB, &oldBM}) uiworld::CountRefs(*old);

        cRZString capX("kShadowOffsetX=11"), capY("kShadowOffsetY=-7"), capOther("kOther=3");
        propX.On(uiworld::slot::kWinGetCaption, 0, [&capX](void *, const uint32_t *) { return U(capX.AsInterface()); });
        propY.On(uiworld::slot::kWinGetCaption, 0, [&capY](void *, const uint32_t *) { return U(capY.AsInterface()); });
        propWin.On(uiworld::slot::kWinVisitChildren, 3, [&](void *, const uint32_t *a) {
            auto visitor = reinterpret_cast<cIGZWin::ChildVisitor>(a[1]);
            auto *ctxPtr = reinterpret_cast<void *>(a[2]);
            if (tc.hasX) visitor(nullptr, 1, propX.get(), ctxPtr);
            if (tc.hasY) visitor(nullptr, 2, propY.get(), ctxPtr);
            return 1u;
        });

        win.On(uiworld::slot::kWinGetChildById, 1, [&](void *, const uint32_t *a) {
            return (tc.hasProps && a[0] == 4u) ? U(propWin.get()) : 0u;
        });
        win.On(uiworld::slot::kWinGetChildInterface, 3, [&](void *, const uint32_t *a) {
            Fake *hit = nullptr;
            if (a[0] == 1u && tc.hasThumb) hit = &tBmp;
            else if (a[0] == 2u && tc.hasShadow) hit = &sBmp;
            else if (a[0] == 3u && tc.hasBg) hit = &bBmp;
            if (hit) {
                WriteOutPtr(a[2], hit->get());
                static_cast<cIGZUnknown *>(hit->get())->AddRef();
                return 1u;
            }
            WriteOutPtr(a[2], nullptr);
            return 0u;
        });
        win.On(129, 1, [](void *, const uint32_t *a) {
            Log("win.AddMessageHook(" + std::to_string(a[0] != 0) + ")");
            return 1u;
        });
        com.On(3, 3, [&](void *, const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if ((tc.comRet & 0xffu) != 0) {
                WriteOutPtr(a[2], newBgBuf.get());
                static_cast<cIGZUnknown *>(newBgBuf.get())->AddRef();
            } else {
                WriteOutPtr(a[2], nullptr);
            }
            return tc.comRet;
        });

        auto run = [&](bool ours) {
            gLog.clear();
            cTSWinProcThumbnail obj;
            if (tc.prePopulate) {
                obj.mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(oldT.get()));
                obj.mThumbMask.Assign(reinterpret_cast<cIGZBuffer *>(oldTM.get()));
                obj.mShadowBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(oldS.get()));
                obj.mShadowMask.Assign(reinterpret_cast<cIGZBuffer *>(oldSM.get()));
                obj.mBgBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(oldB.get()));
                obj.mBgMask.Assign(reinterpret_cast<cIGZBuffer *>(oldBM.get()));
            }
            WindowMessage msg{};
            bool r = ours ? cTSWinProcThumbnailAdapters::OnGenMessage5(
                                &obj, nullptr, tc.hasWin ? reinterpret_cast<ifaces::cIGZWin *>(win.get()) : nullptr,
                                &msg)
                          : origMsg5(&obj, tc.hasWin ? reinterpret_cast<ifaces::cIGZWin *>(win.get()) : nullptr, &msg);
            const std::vector<int32_t> offsets = {obj.mShadowOffsetX, obj.mShadowOffsetY};
            return std::make_tuple(r, offsets, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("OnGenMessage5 ret " + std::to_string(ci)).c_str());
        Check(ctx, std::get<1>(o) == std::get<1>(n), ("OnGenMessage5 offsets " + std::to_string(ci)).c_str());
        CheckLogs(ctx, std::get<2>(o), std::get<2>(n), ("OnGenMessage5 log " + std::to_string(ci)).c_str());
    }

    // OnGenMessage6: RemoveNotifications + exact release order of all 9 refs.
    {
        std::array<Fake, 9> fakes = {Fake{"win"}, Fake{"tBmp"}, Fake{"tMsk"}, Fake{"sBmp"}, Fake{"sMsk"},
                                     Fake{"bBmp"}, Fake{"bMsk"}, Fake{"obj"}, Fake{"info"}};
        std::array<std::shared_ptr<uiworld::RefState>, 9> refs;
        for (size_t i = 0; i < fakes.size(); ++i) refs[i] = uiworld::CountRefs(fakes[i]);
        auto run6 = [&](bool ours) {
            cTSWinProcThumbnail obj;
            obj.mWindow.Assign(static_cast<ifaces::cIGZWin *>(fakes[0].get()));
            obj.mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[1].get()));
            obj.mThumbMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[2].get()));
            obj.mShadowBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[3].get()));
            obj.mShadowMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[4].get()));
            obj.mBgBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(fakes[5].get()));
            obj.mBgMask.Assign(reinterpret_cast<cIGZBuffer *>(fakes[6].get()));
            obj.mObject.Assign(reinterpret_cast<cIGZUnknown *>(fakes[7].get()));
            obj.mObjectInfo.Assign(reinterpret_cast<cITSObjectSelector *>(fakes[8].get()));
            for (auto &r : refs) r->Reset();
            gLog.clear();
            WindowMessage msg{};
            bool r = ours ? cTSWinProcThumbnailAdapters::OnGenMessage6(&obj, nullptr, nullptr, &msg)
                          : origMsg6(&obj, nullptr, &msg);
            Check(ctx, !obj.mWindow && !obj.mThumbBmp && !obj.mThumbMask && !obj.mShadowBmp && !obj.mShadowMask &&
                           !obj.mBgBmp && !obj.mBgMask && !obj.mObject && !obj.mObjectInfo,
                  "Msg6 cleared all slots");
            return std::make_pair(r, gLog);
        };
        auto o = run6(false);
        auto n = run6(true);
        CheckEq(ctx, o.first, n.first, "OnGenMessage6 ret");
        CheckLogs(ctx, o.second, n.second, "OnGenMessage6 log");
    }
}

// -----------------------------------------------------------------------------
// 5. DoMessage (0x75e980)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_DoMessage, 0x75e980)
{
    uiworld::World world(ctx);
    ThumbServiceFake thumbSvc;
    ThumbServiceFake::Current() = &thumbSvc;
    Fake uiMgr{"uiMgr"};
    uiMgr.On(4, 0, [&thumbSvc](void *, const uint32_t *) { return U(thumbSvc.get()); });
    world.cells.Set(kCellUIServiceMgr, uiMgr.get());

    using DoMsgFn = bool(__thiscall *)(void *, void *);
    auto origDoMsg = ctx.Original<DoMsgFn>(kRvaDoMessage);

    for (int sc = 0; sc < 9; ++sc) {
        // sc: 0=hidden win, 1=null msg, 2=QI fail, 3=wrong type, 4=no info, 5=wrong kind, 6=wrong guid,
        //     7=primary kind+guid, 8=secondary kind+guid.
        Fake win{"win"}, msg{"msg"}, info{"info"}, bmp{"bmp"}, bmpWin{"bmpWin"};
        AttachBasicWin(win, 32, 32, sc != 0);
        AttachBasicWin(bmpWin, 24, 24, true);
        AttachBmpFace(bmp, bmpWin, nullptr, false);
        uiworld::CountRefs(info);
        info.On(28, 0, [](void *, const uint32_t *) { return 0x4242u; });
        info.On(38, 0, [](void *, const uint32_t *) { return 0u; });
        auto msgRefs = uiworld::CountRefs(msg);
        msg.On(0, 2, [sc, &msg](void *, const uint32_t *a) {
            if (sc != 2 && a[0] == cIGZMessage2Standard::kIid) {
                WriteOutPtr(a[1], msg.get());
                static_cast<cIGZUnknown *>(msg.get())->AddRef();
                return 1u;
            }
            WriteOutPtr(a[1], nullptr);
            return 0u;
        });
        msg.On(4, 0, [sc](void *, const uint32_t *) { return (sc == 3) ? 0x12u : 0xc7u; });
        msg.On(9, 0, [sc](void *, const uint32_t *) {
            if (sc == 5) return 0xdeadbeefu;
            return (sc == 8) ? cTSWinProcThumbnail::kDirtyKindSecondary : cTSWinProcThumbnail::kDirtyKindPrimary;
        });
        msg.On(14, 0, [sc](void *, const uint32_t *) { return (sc == 6) ? 0x9999u : 0x4242u; });

        auto run = [&](bool ours) {
            msgRefs->Reset();
            gLog.clear();
            cTSWinProcThumbnail obj;
            obj.mWindow.Assign(static_cast<ifaces::cIGZWin *>(win.get()));
            obj.mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(bmp.get()));
            if (sc != 4) obj.mObjectInfo.Assign(reinterpret_cast<cITSObjectSelector *>(info.get()));
            void *msgArg = (sc == 1) ? nullptr : msg.get();
            bool r = ours ? cTSWinProcThumbnailAdapters::DoMessage(&obj, nullptr, msgArg)
                          : origDoMsg(reinterpret_cast<uint8_t *>(&obj) + kMsgFaceOffset, msgArg);
            return std::make_pair(r, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, o.first, n.first, ("DoMessage ret " + std::to_string(sc)).c_str());
        CheckLogs(ctx, o.second, n.second, ("DoMessage log " + std::to_string(sc)).c_str());
    }
}

// -----------------------------------------------------------------------------
// 6. SetObject (0x75eedb), SetObjectInfo (0x75ef1e), SetImageKey (0x75ef43),
//    UpdateThumbnail (0x75ee1f), RefreshThumbnail (0x75eb0f)
// -----------------------------------------------------------------------------
DIFF_TEST(TSWinProcThumbnail_SettersAndRefresh, 0x75eb0f)
{
    uiworld::World world(ctx);
    ThumbServiceFake thumbSvc;
    ThumbServiceFake::Current() = &thumbSvc;
    Fake uiMgr{"uiMgr"}, fw{"fw"};
    fw.On(uiworld::slot::kFrameworkGetSystemService, 3, [](void *, const uint32_t *a) {
        WriteOutPtr(a[2], nullptr);
        return 0u;
    });
    uiMgr.On(4, 0, [&thumbSvc](void *, const uint32_t *) { return U(thumbSvc.get()); });
    world.cells.Set(uiworld::kCellFramework, fw.get());
    world.cells.Set(kCellUIServiceMgr, uiMgr.get());

    using SetPtrFn = bool(__thiscall *)(void *, void *);
    using RefreshFn = bool(__thiscall *)(void *);
    using UpdateColorFn = bool(__thiscall *)(void *, const uint32_t *);
    auto origSetObj = ctx.Original<SetPtrFn>(kRvaSetObject);
    auto origSetInfo = ctx.Original<SetPtrFn>(kRvaSetObjectInfo);
    auto origSetKey = ctx.Original<SetPtrFn>(kRvaSetImageKey);
    auto origUpdate = ctx.Original<UpdateColorFn>(kRvaUpdateThumbnail);
    auto origRefresh = ctx.Original<RefreshFn>(kRvaRefreshThumbnail);

    // SetObject, SetObjectInfo, SetImageKey (null & non-null).
    {
        Fake tsObj{"tsObj"}, info{"info"}, person{"person"}, tBmp{"tBmp"}, tWin{"tWin"}, outBuf{"outBuf"};
        uiworld::CountRefs(tsObj);
        uiworld::CountRefs(info);
        AttachBasicWin(tWin, 24, 24);
        AttachBmpFace(tBmp, tWin, nullptr, false);
        AttachBuffer(outBuf, 24, 24, 9, 32, false);
        tsObj.On(61, 0, [&info](void *, const uint32_t *) { return U(info.get()); });
        info.On(38, 0, [](void *, const uint32_t *) { return 0u; });
        person.On(8, 0, [&tsObj](void *, const uint32_t *) { return U(tsObj.get()); });
        thumbSvc.objOut = outBuf.get();
        thumbSvc.infoOut = outBuf.get();
        thumbSvc.objRet = true;
        thumbSvc.infoRet = true;

        for (int which = 0; which < 6; ++which) {
            auto run = [&](bool ours) {
                gLog.clear();
                cTSWinProcThumbnail obj;
                obj.mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(tBmp.get()));
                if (which >= 2) obj.mObject.Assign(reinterpret_cast<cIGZUnknown *>(tsObj.get()));
                bool r = false;
                if (which == 0) {
                    r = ours ? cTSWinProcThumbnailAdapters::SetObject(&obj, nullptr, nullptr)
                             : origSetObj(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, nullptr);
                } else if (which == 1) {
                    r = ours ? cTSWinProcThumbnailAdapters::SetObject(
                                   &obj, nullptr, reinterpret_cast<cIGZUnknown *>(tsObj.get()))
                             : origSetObj(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, tsObj.get());
                } else if (which == 2) {
                    r = ours ? cTSWinProcThumbnailAdapters::SetObjectInfo(&obj, nullptr, nullptr)
                             : origSetInfo(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, nullptr);
                } else if (which == 3) {
                    r = ours ? cTSWinProcThumbnailAdapters::SetObjectInfo(
                                   &obj, nullptr, reinterpret_cast<cITSObjectSelector *>(info.get()))
                             : origSetInfo(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, info.get());
                } else if (which == 4) {
                    r = ours ? cTSWinProcThumbnailAdapters::SetImageKey(&obj, nullptr, nullptr)
                             : origSetKey(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, nullptr);
                } else {
                    r = ours ? cTSWinProcThumbnailAdapters::SetImageKey(
                                   &obj, nullptr, reinterpret_cast<cIGZUnknown *>(person.get()))
                             : origSetKey(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, person.get());
                }
                return std::make_tuple(r, U(obj.mObject.Get()), U(obj.mObjectInfo.Get()), gLog);
            };
            auto o = run(false);
            auto n = run(true);
            CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("setter ret " + std::to_string(which)).c_str());
            CheckEq(ctx, std::get<1>(o), std::get<1>(n), ("setter mObject " + std::to_string(which)).c_str());
            CheckEq(ctx, std::get<2>(o), std::get<2>(n), ("setter mObjectInfo " + std::to_string(which)).c_str());
            CheckLogs(ctx, std::get<3>(o), std::get<3>(n), ("setter log " + std::to_string(which)).c_str());
        }
    }

    // UpdateThumbnail (0x75ee1f): all branches of bg color update.
    for (int sc = 0; sc < 6; ++sc) {
        Fake bBmp{"bBmp"}, bWin{"bWin"}, buf{"buf"}, mask{"mask"};
        AttachBasicWin(bWin, 16, 16);
        AttachBuffer(buf, 16, 16, 9, 32, sc != 3);
        AttachBuffer(mask, 16, 16, 9, 32, false);
        AttachBmpFace(bBmp, bWin, &buf, sc != 2);
        uint32_t color = (sc == 1) ? cTSWinProcThumbnail::kDefaultBgColor : 0xff112233u;

        auto run = [&](bool ours) {
            gLog.clear();
            cTSWinProcThumbnail obj;
            if (sc != 0) obj.mBgBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(bBmp.get()));
            if (sc == 5) obj.mBgMask.Assign(reinterpret_cast<cIGZBuffer *>(mask.get()));
            bool r = ours ? cTSWinProcThumbnailAdapters::UpdateThumbnail(&obj, nullptr, &color)
                          : origUpdate(reinterpret_cast<uint8_t *>(&obj) + kThumbFaceOffset, &color);
            return std::make_tuple(r, obj.mBgColor, gLog);
        };
        auto o = run(false);
        auto n = run(true);
        CheckEq(ctx, std::get<0>(o), std::get<0>(n), ("UpdateThumbnail ret " + std::to_string(sc)).c_str());
        CheckEq(ctx, std::get<1>(o), std::get<1>(n), ("UpdateThumbnail color " + std::to_string(sc)).c_str());
        CheckLogs(ctx, std::get<2>(o), std::get<2>(n), ("UpdateThumbnail log " + std::to_string(sc)).c_str());
    }

    // RefreshThumbnail (0x75eb0f): comprehensive matrix across null managers, portal/object/info, masks, shadows, flags.
    {
        struct RCase {
            bool hasMgr;
            bool hasSvc;
            bool hasThumb;
            bool hasThumbMask;
            bool hasShadow;
            bool hasShadowMask;
            bool hasObj;
            bool hasInfo;
            bool isPortal;
            bool thumbOut;
            bool shadowOut;
            uint8_t cached;
            bool flag49;
            bool smallIcon;
        };
        const std::vector<RCase> rcases = {
            {false, false, true, false, false, false, false, false, false, false, false, 0, true, true},
            {true, false, true, false, false, false, false, false, false, false, false, 0, true, true},
            {true, true, false, false, false, false, false, false, false, false, false, 0, true, true},
            {true, true, true, false, true, false, false, false, false, false, false, 0, true, true},
            {true, true, true, true, true, true, false, true, true, true, true, 0, false, false},
            {true, true, true, false, true, false, false, true, true, true, false, 1, true, false},
            {true, true, true, true, true, false, false, true, true, false, true, 0, false, true},
            {true, true, true, false, false, false, true, false, false, true, false, 0, true, true},
            {true, true, true, true, true, true, true, true, false, true, false, 1, true, true},
            {true, true, true, false, false, false, false, true, false, true, false, 1, true, true},
        };

        for (size_t ci = 0; ci < rcases.size(); ++ci) {
            const auto &tc = rcases[ci];
            Fake tBmp{"tBmp"}, tWin{"tWin"}, tMask{"tMask"}, sBmp{"sBmp"}, sWin{"sWin"}, sMask{"sMask"};
            Fake outBuf{"outBuf"}, shadowBuf{"shadowBuf"}, tsObj{"tsObj"}, info{"info"}, localMgr{"localMgr"};
            AttachBasicWin(tWin, 40, 30);
            AttachBasicWin(sWin, 42, 32);
            AttachBuffer(tMask, 20, 18, 9, 32, false);
            AttachBuffer(sMask, 22, 20, 9, 32, false);
            AttachBuffer(outBuf, 20, 18, 9, 32, false);
            AttachBuffer(shadowBuf, 22, 20, 9, 32, false);
            AttachBmpFace(tBmp, tWin, nullptr, false);
            AttachBmpFace(sBmp, sWin, nullptr, false);
            uiworld::CountRefs(tsObj);
            uiworld::CountRefs(info);
            info.On(38, 0, [tc](void *, const uint32_t *) { return tc.isPortal ? 1u : 0u; });
            localMgr.On(4, 0, [tc, &thumbSvc](void *, const uint32_t *) {
                return tc.hasSvc ? U(thumbSvc.get()) : 0u;
            });

            thumbSvc.portalOut = tc.thumbOut ? outBuf.get() : nullptr;
            thumbSvc.shadowOut = tc.shadowOut ? shadowBuf.get() : nullptr;
            thumbSvc.objOut = tc.thumbOut ? outBuf.get() : nullptr;
            thumbSvc.infoOut = tc.thumbOut ? outBuf.get() : nullptr;
            thumbSvc.objCached = tc.cached;
            thumbSvc.infoCached = tc.cached;

            world.cells.Set(kCellUIServiceMgr, tc.hasMgr ? localMgr.get() : nullptr);

            auto run = [&](bool ours) {
                gLog.clear();
                cTSWinProcThumbnail obj;
                obj.mUsesCache = tc.flag49;
                obj.mUseSmallIcon = tc.smallIcon;
                obj.mShadowOffsetX = 9;
                obj.mShadowOffsetY = -4;
                if (tc.hasThumb) obj.mThumbBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(tBmp.get()));
                if (tc.hasThumbMask) obj.mThumbMask.Assign(reinterpret_cast<cIGZBuffer *>(tMask.get()));
                if (tc.hasShadow) obj.mShadowBmp.Assign(reinterpret_cast<cIGZWinBitmap *>(sBmp.get()));
                if (tc.hasShadowMask) obj.mShadowMask.Assign(reinterpret_cast<cIGZBuffer *>(sMask.get()));
                if (tc.hasObj) obj.mObject.Assign(reinterpret_cast<cIGZUnknown *>(tsObj.get()));
                if (tc.hasInfo) obj.mObjectInfo.Assign(reinterpret_cast<cITSObjectSelector *>(info.get()));
                bool r = ours ? cTSWinProcThumbnailAdapters::RefreshThumbnail(&obj, nullptr) : origRefresh(&obj);
                return std::make_pair(r, gLog);
            };
            auto o = run(false);
            auto n = run(true);
            CheckEq(ctx, o.first, n.first, ("RefreshThumbnail ret " + std::to_string(ci)).c_str());
            CheckLogs(ctx, o.second, n.second, ("RefreshThumbnail log " + std::to_string(ci)).c_str());
        }
    }
}

} // namespace
