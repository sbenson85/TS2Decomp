// Differential tests for nTSUI::cScreenGrabber (src/ui/cScreenGrabber.*, standalone shape):
// ctor 0x60db06 (base 0x60da42), dtor 0x60db29 (base 0x60db22), deleting dtor 0x60db53, QueryInterface 0x60e5d7,
// AddRef 0x145260 (+8), Release 0x60e708 (+8), OnEvent 0x16a930 (no-op), GetEventIds 0x60db72, CaptureScreen 0x60de2d,
// SendSnapshotMessage 0x60e488, and ViewerTextureState helpers 0x60dabb / 0x363080.
#include "code_patch.h"
#include "difftest.h"
#include "gz/GraphicServices.h"
#include "gz/cGZAny.h"
#include "gz/cIGZBuffer.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cTextureManager.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ts_win_cheat_console_fakes.h"
#include "ui/cScreenGrabber.h"
#include "ui/cTSUIServiceManager.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#define DIFF_CHECK(cond)                                                                                               \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!(cond)) ctx.Fail("line %d: %s", __LINE__, #cond);                                                         \
    } while (0)

#include <cstdint>
#include <cstring>
#include <new>
#include <string>

#pragma comment(linker, "/alternatename:_SGFX_VT=??_7cScreenGrabber@nTSUI@@6B@")
extern "C" const char SGFX_VT[];

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

const void *GrabberVT() { return SGFX_VT; }

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cScreenGrabber", nTSUI::cScreenGrabber::kVTable, &GrabberVT},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kRvaCtor = 0x60db06;
constexpr uint32_t kRvaDtor = 0x60db29;
constexpr uint32_t kRvaDelDtor = 0x60db53;
constexpr uint32_t kRvaSendSnapshot = 0x60e488;
constexpr uint32_t kRvaAcquireUIMgr = 0x20dd4a;
constexpr uint32_t kRvaAcquireSettings = 0x1cbaf3;
constexpr uint32_t kRvaGetDevice = 0x18ae40;
constexpr uint32_t kRvaTexMgr = 0xae8750;
constexpr uint32_t kRvaTexInitName = 0xae8280;
constexpr uint32_t kRvaTexGet = 0xae8730;
constexpr uint32_t kRvaTexDestroy = 0xae82b0;
constexpr uint32_t kRvaGetStateSvc = 0x211da3;
constexpr uint32_t kRvaCaptureViewTex = 0xaf2450;
constexpr uint32_t kRvaApplyViewTex = 0xaf23f0;
constexpr uint32_t kRvaGetImgManip = 0x18d120;
constexpr uint32_t kRvaGetPixFmt = 0x18acd0;
constexpr uint32_t kRvaGZCOM = 0x1ae18d;
constexpr uint32_t kRvaGetMsgServer = 0x9c5a89;
constexpr uint32_t kRvaPathExists = 0x1c1242;
constexpr uint32_t kRvaPathSetAttr = 0x1c3505;
constexpr uint32_t kRvaPathDelete = 0x1c2e25;

using GameNew = void *(__cdecl *)(size_t);
using GameDelete = void(__cdecl *)(void *, size_t);
using CtorFn = void *(__fastcall *)(void *);
using DelDtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using SendSnapFn = void(__fastcall *)(void *, void *, uint32_t);

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
void StorePtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &ptr, sizeof(ptr));
}
void *const *ReadVt(const void *obj)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

struct GrabEnv {
    svcfx::AllocatorScope alloc;
    Fake uiMgr{"uiMgr"}, svc2{"svc2"}, svc2Sub{"svc2Sub"}, svc5{"svc5"}, settings{"settings"}, device{"device"},
        texMgr{"texMgr"}, tex{"tex"}, rtProv{"rtProv"}, renderTex{"renderTex"}, capSurf{"capSurf"},
        stateSvc{"stateSvc"}, viewerHolder{"viewerHolder"}, sub23{"sub23"}, viewer{"viewer"}, backBuf{"backBuf"},
        imgManip{"imgManip"}, pixFmt{"pixFmt"}, imgSurf{"imgSurf"}, comObj{"comObj"}, msgServer{"msgServer"},
        msg{"msg"};

    cRZString dir{"C:\\Shots\\"};
    bool postProc = false;
    bool haveDevice = true, deviceReady = true, hasTex = true, texValid = true;
    bool prep1 = true, prep2 = true, qiTex = true, haveSub23 = true, haveBackBuf = true;
    bool initSurfOk = true, pathExists = false, saveOk = true;
    bool haveMsgServer = true, comReturnsMsg = true;
    int prepCallNo = 0;

    struct LayerData {
        uint32_t pad0 = 0;
        uint8_t useAlpha = 1;
        uint8_t pad[3] = {};
        float x = 0.1f, y = 0.2f, w = 0.3f, h = 0.4f;
        uint32_t unused[6] = {};
        float alpha = 0.5f;
    } layer;

    static inline GrabEnv *sActive = nullptr;

    static ScopedRef *__fastcall FakeAcquireUIMgr(ScopedRef *ref, void *)
    {
        sActive->refs.Bump(sActive->uiMgr);
        ref->mObject = sActive->uiMgr.get();
        Log("AcquireUIMgr");
        return ref;
    }
    static ScopedRef *__fastcall FakeAcquireSettings(ScopedRef *ref, void *)
    {
        ref->mObject = sActive->settings.get();
        Log("AcquireSettings");
        return ref;
    }
    static void *__cdecl FakeGetDevice() { return sActive->haveDevice ? sActive->device.get() : nullptr; }
    static void *__cdecl FakeTexMgr() { return sActive->texMgr.get(); }
    static nGZSceneGraph::cTextureHandle *__fastcall FakeTexInit(nGZSceneGraph::cTextureHandle *h, void *,
                                                                   const char *name)
    {
        Log(std::string("TexHandle.Init(") + name + ")");
        h->mId = 0x55;
        return h;
    }
    static cIGZUnknown *__fastcall FakeTexGet(const nGZSceneGraph::cTextureHandle *, void *)
    {
        return sActive->texValid ? static_cast<cIGZUnknown *>(sActive->tex.get()) : nullptr;
    }
    static void __fastcall FakeTexDestroy(nGZSceneGraph::cTextureHandle *h, void *)
    {
        Log("TexHandle.Destroy(" + Hex(h->mId) + ")");
        h->mId = nGZSceneGraph::cTextureHandle::kNone;
    }
    static void *__cdecl FakeGetStateSvc() { return sActive->stateSvc.get(); }
    static void __cdecl FakeCaptureViewTex(nGZSceneGraph::ViewerTextureState *out, void *)
    {
        Log("CaptureViewerTextures");
        out->mCount = 1;
    }
    static void __cdecl FakeApplyViewTex(void *, const nGZSceneGraph::ViewerTextureState *)
    {
        Log("ApplyViewerTextures");
    }
    static void *__cdecl FakeGetImgManip() { return sActive->imgManip.get(); }
    static void *__cdecl FakeGetPixFmt() { return sActive->pixFmt.get(); }
    static void *__cdecl FakeGZCOM() { return sActive->comObj.get(); }
    static void *__cdecl FakeGetMsgServer() { return sActive->haveMsgServer ? sActive->msgServer.get() : nullptr; }
    static bool __cdecl FakePathExists(const cIGZString &p)
    {
        Log(std::string("PathExists(") + p.ToChar() + ")");
        return sActive->pathExists;
    }
    static bool __cdecl FakePathSetAttr(const cIGZString &p, uint32_t mask, bool en)
    {
        Log(std::string("PathSetAttr(") + p.ToChar() + "," + Hex(mask) + "," + std::to_string(en) + ")");
        return true;
    }
    static bool __cdecl FakePathDelete(const cIGZString &p)
    {
        Log(std::string("PathDelete(") + p.ToChar() + ")");
        return true;
    }

    uiworld::RefTracker refs;

    GrabEnv()
    {
        sActive = this;
        for (Fake *f : {&uiMgr, &svc2, &svc2Sub, &svc5, &settings, &device, &texMgr, &tex, &rtProv, &renderTex,
                        &capSurf, &stateSvc, &viewerHolder, &sub23, &viewer, &backBuf, &imgManip, &pixFmt, &imgSurf,
                        &comObj, &msgServer, &msg}) {
            refs.Track(*f);
        }

        uiMgr.On(5, 0, [this](void *, const uint32_t *) { return U(svc2.get()); });
        uiMgr.On(7, 0, [this](void *, const uint32_t *) { return U(svc5.get()); });
        svc2.On(13, 0, [this](void *, const uint32_t *) { return U(svc2Sub.get()); });
        svc2Sub.On(5, 0, [](void *, const uint32_t *) { Log("svc2Sub.GetChild"); return 0u; });
        svc5.On(3, 0, [this](void *, const uint32_t *) { return U(&dir); });

        settings.On(9, 2, [this](void *, const uint32_t *a) {
            auto *any = reinterpret_cast<gz::AnyBoolean *>(a[1]);
            any->mValue = postProc ? 1 : 0;
            Log("settings.GetProperty");
            return 1u;
        });

        device.On(35, 0, [this](void *, const uint32_t *) { return deviceReady ? 1u : 0u; });
        device.On(39, 1, [this](void *, const uint32_t *) { return haveBackBuf ? U(backBuf.get()) : 0u; });

        texMgr.On(25, 1, [this](void *, const uint32_t *a) {
            Log(std::string("texMgr.Has(") + reinterpret_cast<const char *>(a[0]) + ")");
            return hasTex ? 1u : 0u;
        });
        tex.On(6, 0, [this](void *, const uint32_t *) {
            Log("tex.Prepare");
            return ((prepCallNo++ & 1) == 0 ? prep1 : prep2) ? 1u : 0u;
        });
        tex.On(8, 1, [this](void *, const uint32_t *a) {
            Log("tex.GetTarget(" + std::to_string(a[0]) + ")");
            return U(rtProv.get());
        });
        rtProv.On(19, 0, [](void *, const uint32_t *) { Log("rtProv.Apply"); return 0u; });
        rtProv.On(0, 2, [this](void *, const uint32_t *a) {
            Log("rtProv.QI(" + Hex(a[0]) + ")");
            if (qiTex && a[0] == 0x5b891e1e) {
                StorePtr(a[1], renderTex.get());
                return 1u;
            }
            return 0u;
        });
        renderTex.On(26, 1, [this](void *, const uint32_t *) { return U(capSurf.get()); });
        capSurf.On(5, 4, [](void *, const uint32_t *a) {
            Log("capSurf.CreateDesc(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                std::to_string(a[3]) + ")");
            return 0x77u;
        });
        capSurf.On(18, 1, [](void *, const uint32_t *) { Log("capSurf.SetBackBuffer"); return 0u; });
        capSurf.On(20, 0, [](void *, const uint32_t *) { return 640u; });
        capSurf.On(21, 0, [](void *, const uint32_t *) { return 480u; });

        stateSvc.On(33, 0, [this](void *, const uint32_t *) { return U(viewerHolder.get()); });
        stateSvc.On(34, 0, [this](void *, const uint32_t *) { return haveSub23 ? U(sub23.get()) : 0u; });
        stateSvc.On(75, 3, [](void *, const uint32_t *a) {
            const auto *dst = reinterpret_cast<const cGZRect *>(a[0]);
            const auto *src = reinterpret_cast<const cGZRect *>(a[2]);
            Log("stateSvc.Blit(" + std::to_string(dst->right) + "x" + std::to_string(dst->bottom) + "<-" +
                std::to_string(src->right) + "x" + std::to_string(src->bottom) + ")");
            return 0u;
        });
        viewerHolder.On(18, 0, [this](void *, const uint32_t *) { return U(viewer.get()); });
        sub23.On(23, 0, [](void *, const uint32_t *) { Log("sub23.PrepareCapture"); return 0u; });

        viewer.On(94, 1, [](void *, const uint32_t *a) { Log("viewer.SetTex(" + Hex(a[0]) + ")"); return 0u; });
        viewer.On(123, 0, [](void *, const uint32_t *) { Log("viewer.Render"); return 0u; });
        viewer.On(128, 5, [](void *, const uint32_t *a) {
            Log("viewer.SetRect(" + std::to_string(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ")");
            return 0u;
        });
        viewer.On(129, 5, [](void *, const uint32_t *a) {
            Log("viewer.SetUv(" + std::to_string(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ")");
            return 0u;
        });
        viewer.On(130, 2, [](void *, const uint32_t *a) {
            Log("viewer.SetUseAlpha(" + std::to_string(a[0]) + "," + std::to_string(a[1] & 0xff) + ")");
            return 0u;
        });
        viewer.On(131, 2, [](void *, const uint32_t *a) {
            Log("viewer.SetAlpha(" + std::to_string(a[0]) + "," + Hex(a[1]) + ")");
            return 0u;
        });
        viewer.On(139, 1, [this](void *, const uint32_t *) { return U(&layer); });

        imgManip.On(11, 3, [this](void *, const uint32_t *a) {
            Log(std::string("imgManip.SaveBitmap(") + reinterpret_cast<const char *>(a[0]) + "," +
                std::to_string(a[2]) + ")");
            return saveOk ? 1u : 0u;
        });
        pixFmt.On(6, 5, [](void *, const uint32_t *a) {
            Log("pixFmt.GetARGB(" + std::to_string(a[0]) + ")");
            return 0x1234u;
        });
        imgSurf.On(29, 1, [this](void *, const uint32_t *a) {
            Log("imgSurf.InitFromDesc(" + Hex(a[0]) + ")");
            return initSurfOk ? 1u : 0u;
        });
        comObj.On(3, 3, [this](void *, const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (a[0] == 0x3b75b71b) {
                StorePtr(a[2], imgSurf.get());
                return 1u;
            }
            if (a[0] == 0x46df45e7 && comReturnsMsg) {
                StorePtr(a[2], msg.get());
                return 1u;
            }
            return 0u;
        });
        msg.On(5, 1, [](void *, const uint32_t *a) { Log("msg.SetType(" + Hex(a[0]) + ")"); return a[0]; });
        msg.On(11, 1, [](void *, const uint32_t *a) { Log("msg.SetData1(" + Hex(a[0]) + ")"); return 0u; });
        msg.On(30, 1, [](void *, const uint32_t *a) {
            auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            Log(std::string("msg.SetString(") + (s ? s->ToChar() : "") + ")");
            return 0u;
        });
        msgServer.On(4, 2, [](void *, const uint32_t *a) {
            Log("msgServer.MessagePost(" + std::to_string(a[1] & 0xff) + ")");
            return 1u;
        });
    }
    ~GrabEnv() { sActive = nullptr; }

    struct Patches {
        shape::StandIn uiMgr, settings, device, texMgr, texInit, texGet, texDestroy, stateSvc, capTex, appTex,
            imgManip, pixFmt, com, msgSrv, exists, setAttr, del;
        explicit Patches(difftest::Context &)
            : uiMgr(kRvaAcquireUIMgr, &ScopedRef::AcquireUIServiceManagerRef, &FakeAcquireUIMgr),
              settings(kRvaAcquireSettings, &AcquireSettingsService, &FakeAcquireSettings),
              device(kRvaGetDevice, &nGZGraphic4::GetCurrentDeviceCached, &FakeGetDevice),
              texMgr(kRvaTexMgr, &nGZSceneGraph::TextureManager, &FakeTexMgr),
              texInit(kRvaTexInitName, &nGZSceneGraph::cTextureHandle::InitFromName, &FakeTexInit),
              texGet(kRvaTexGet, &nGZSceneGraph::cTextureHandle::Get, &FakeTexGet),
              texDestroy(kRvaTexDestroy, &nGZSceneGraph::cTextureHandle::Destroy, &FakeTexDestroy),
              stateSvc(kRvaGetStateSvc, &nTSSG::GetCachedStateService, &FakeGetStateSvc),
              capTex(kRvaCaptureViewTex, &nGZSceneGraph::CaptureViewerTextures, &FakeCaptureViewTex),
              appTex(kRvaApplyViewTex, &nGZSceneGraph::ApplyViewerTextures, &FakeApplyViewTex),
              imgManip(kRvaGetImgManip, &nGZGraphic4::GetImageManipCached, &FakeGetImgManip),
              pixFmt(kRvaGetPixFmt, &nGZGraphic4::GetPixelFormatsManagerCached, &FakeGetPixFmt),
              com(kRvaGZCOM, &GZCOM, &FakeGZCOM),
              msgSrv(kRvaGetMsgServer, &GetCachedMessageServer, &FakeGetMsgServer),
              exists(kRvaPathExists, &cRZFile::PathExists, &FakePathExists),
              setAttr(kRvaPathSetAttr, &PathSetAttributes, &FakePathSetAttr),
              del(kRvaPathDelete, &PathDelete, &FakePathDelete)
        {
        }
    };
};

struct Pair {
    difftest::Context &ctx;
    void *orig = nullptr;
    nTSUI::cScreenGrabber *ours = nullptr;

    explicit Pair(difftest::Context &c) : ctx(c)
    {
        orig = ctx.Original<GameNew>(0x824632)(nTSUI::cScreenGrabber::kObjectSize);
        ctx.Original<CtorFn>(kRvaCtor)(orig);
        void *const mem = ::operator new(nTSUI::cScreenGrabber::kObjectSize);
        ours = nTSUI::cScreenGrabberAdapters::Construct(mem, nullptr);
    }
    ~Pair()
    {
        if (orig) ctx.Original<DelDtorFn>(kRvaDelDtor)(orig, nullptr, 1);
        delete ours;
    }

    template <typename Ret, typename... Args>
    Ret OrigSlot(int slot, Args... args)
    {
        void *const *vt = ReadVt(orig);
        using Fn = Ret(__fastcall *)(void *, void *, Args...);
        return reinterpret_cast<Fn>(vt[slot])(orig, nullptr, args...);
    }
};

} // namespace

// 1. Ctor, dtor, deleting dtor, QI, AddRef/Release (+8, NOT +4!), OnEvent (no-op), GetEventIds.
DIFF_TEST(ScreenGrabber_LifecycleQIAndEvents, 0x60db06)
{
    Pair p(ctx);
    DIFF_CHECK(vtpair::Same(*reinterpret_cast<uint32_t *>(p.orig), *reinterpret_cast<uint32_t *>(p.ours)));

    // QI for 1, cITSScreenGrabber::kIid, base iids, unknown; null out
    for (uint32_t iid : {0u, 1u, cITSScreenGrabber::kIid, 0x3b253dc7u, 0xfb859324u, 0xdeadbeefu}) {
        void *oOut = nullptr, *uOut = nullptr;
        DIFF_CHECK(p.OrigSlot<bool>(0, iid, &oOut) == p.ours->QueryInterface(iid, &uOut));
        DIFF_CHECK((oOut == p.orig) == (uOut == p.ours));
        DIFF_CHECK(p.OrigSlot<bool>(0, iid, static_cast<void **>(nullptr)) == p.ours->QueryInterface(iid, nullptr));
    }

    // Verify +8 refcount (NOT +4)
    const uint32_t oBaseBefore = *reinterpret_cast<uint32_t *>(static_cast<char *>(p.orig) + 4);
    const uint32_t uBaseBefore = p.ours->mRefCount;
    for (int i = 0; i < 3; ++i) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(1) == p.ours->AddRef());
    }
    DIFF_CHECK(*reinterpret_cast<uint32_t *>(static_cast<char *>(p.orig) + 4) == oBaseBefore);
    DIFF_CHECK(p.ours->mRefCount == uBaseBefore);
    for (int i = 0; i < 3; ++i) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(2) == p.ours->Release());
    }

    // Release to 0 deletes object (verify exact 0x1c-byte free on both sides)
    void *delOrig = ctx.Original<GameNew>(0x824632)(nTSUI::cScreenGrabber::kObjectSize);
    ctx.Original<CtorFn>(kRvaCtor)(delOrig);
    auto *delOurs = new nTSUI::cScreenGrabber();
    void *const *oVt = ReadVt(delOrig);
    reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(oVt[1])(delOrig, nullptr);
    delOurs->AddRef();
    {
        shape::DeleteRecorder deletes;
        deletes.Begin();
        const uint32_t oRet = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(oVt[2])(delOrig, nullptr);
        deletes.End();
        DIFF_CHECK(oRet == 0u);
        DIFF_CHECK(deletes.Is(0, delOrig, nTSUI::cScreenGrabber::kObjectSize));
        deletes.Release();
    }
    {
        shape::DeleteRecorder deletes;
        deletes.Begin();
        const uint32_t uRet = delOurs->Release();
        deletes.End();
        DIFF_CHECK(uRet == 0u);
        DIFF_CHECK(deletes.Is(0, delOurs, nTSUI::cScreenGrabber::kObjectSize));
        deletes.Release();
    }

    // Deleting dtor flag 0 does not free
    void *rawOrig = ctx.Original<GameNew>(0x824632)(nTSUI::cScreenGrabber::kObjectSize);
    ctx.Original<CtorFn>(kRvaCtor)(rawOrig);
    DIFF_CHECK(ctx.Original<DelDtorFn>(kRvaDelDtor)(rawOrig, nullptr, 0) == rawOrig);
    ctx.Original<GameDelete>(0x824624)(rawOrig, nTSUI::cScreenGrabber::kObjectSize);

    // OnEvent is a no-op
    p.OrigSlot<void>(3, nGZEvent::cConnectionChangedEvent::kType, 0u, static_cast<void *>(nullptr),
                     static_cast<cIGZUnknown *>(nullptr));
    p.ours->OnEvent(nGZEvent::cConnectionChangedEvent::kType, 0u, nullptr, nullptr);
    DIFF_CHECK(p.ours->mRefCount == uBaseBefore);

    // GetEventIds (slot 13, 0x60db72). Stand in for 0x60e453 so the image's static map getter does not register an
    // atexit destructor against the uninitialized image CRT.
    shape::CodePatch regPatch(0x60e453, reinterpret_cast<const void *>(&nTS::behavior_copies::ScreenGrabberRegistry));
    nGZEvent::cAttributeIDRange oRange = {}, uRange = {};
    p.OrigSlot<nGZEvent::cAttributeIDRange *>(13, &oRange);
    uRange = p.ours->GetEventIds();
    while (!oRange.mCurrent->IsEqual(oRange.mEnd) && !uRange.mCurrent->IsEqual(uRange.mEnd)) {
        DIFF_CHECK(oRange.mCurrent->Get() == uRange.mCurrent->Get());
        oRange.mCurrent->Next();
        uRange.mCurrent->Next();
    }
    DIFF_CHECK(oRange.mCurrent->IsEqual(oRange.mEnd) == uRange.mCurrent->IsEqual(uRange.mEnd));
    cIGZUnknown *oRangePtrs[3] = {};
    cIGZUnknown *uRangePtrs[3] = {};
    std::memcpy(oRangePtrs, &oRange, sizeof(oRangePtrs));
    std::memcpy(uRangePtrs, &uRange, sizeof(uRangePtrs));
    nGZEvent::ReleaseIteratorRange(oRangePtrs);
    nGZEvent::ReleaseIteratorRange(uRangePtrs);
}

// 2. CaptureScreen (0x60de2d) and SendSnapshotMessage (0x60e488) across branches.
DIFF_TEST(ScreenGrabber_CaptureAndSnapshot, 0x60de2d)
{
    GrabEnv env;
    GrabEnv::Patches patches(ctx);
    Pair p(ctx);

    const cGZRect crop = {10, 20, 210, 120};
    auto runBoth = [&](uint32_t w, uint32_t h, uint32_t msgData, uint8_t useAlpha, float alpha, const cGZRect *r) {
        env.refs.Reset();
        gLog.clear();
        const bool oOk = p.OrigSlot<bool>(15, w, h, msgData, useAlpha, alpha, r);
        const auto oLog = gLog;
        env.refs.Reset();
        gLog.clear();
        const bool uOk = p.ours->CaptureScreen(w, h, msgData, useAlpha, alpha, r);
        DIFF_CHECK(oOk == uOk);
        DIFF_CHECK(gLog == oLog);
    };

    // Full happy path with crop, custom alpha, postProc=true, existing file
    env.postProc = true;
    env.pathExists = true;
    runBoth(320, 240, 0x42, 1, 0.75f, &crop);

    // No crop, default alpha, postProc=false, file does not exist
    env.postProc = false;
    env.pathExists = false;
    runBoth(128, 128, 0x99, 0, 0.25f, nullptr);

    // SaveBitmap false still sends snapshot message
    env.saveOk = false;
    runBoth(64, 64, 0x11, 0, 1.0f, nullptr);
    env.saveOk = true;

    // Early exits
    env.haveDevice = false;
    runBoth(64, 64, 0, 0, 1.0f, nullptr);
    env.haveDevice = true;
    env.deviceReady = false;
    runBoth(64, 64, 0, 0, 1.0f, nullptr);
    env.deviceReady = true;
    env.hasTex = false;
    runBoth(64, 64, 0, 0, 1.0f, nullptr);
    env.hasTex = true;
    env.texValid = false;
    runBoth(64, 64, 0, 0, 1.0f, nullptr);
    env.texValid = true;
    env.initSurfOk = false;
    runBoth(64, 64, 0, 0, 1.0f, nullptr);
    env.initSurfOk = true;

    // SendSnapshotMessage directly: success, null server, GZCOM fail
    env.refs.Reset();
    gLog.clear();
    ctx.Original<SendSnapFn>(kRvaSendSnapshot)(p.orig, nullptr, 0x555);
    const auto oSnapLog = gLog;
    env.refs.Reset();
    gLog.clear();
    p.ours->SendSnapshotMessage(0x555);
    DIFF_CHECK(gLog == oSnapLog);

    env.haveMsgServer = false;
    env.refs.Reset();
    gLog.clear();
    ctx.Original<SendSnapFn>(kRvaSendSnapshot)(p.orig, nullptr, 0x555);
    const auto oNoSrv = gLog;
    env.refs.Reset();
    gLog.clear();
    p.ours->SendSnapshotMessage(0x555);
    DIFF_CHECK(gLog == oNoSrv);
    env.haveMsgServer = true;

    env.comReturnsMsg = false;
    env.refs.Reset();
    gLog.clear();
    ctx.Original<SendSnapFn>(kRvaSendSnapshot)(p.orig, nullptr, 0x555);
    const auto oNoMsg = gLog;
    env.refs.Reset();
    gLog.clear();
    p.ours->SendSnapshotMessage(0x555);
    DIFF_CHECK(gLog == oNoMsg);
}

// 3. Direct differential test for DestroyViewerTextureState hook entry point (0x363080).
DIFF_TEST(ScreenGrabber_DestroyViewerTextureState, 0x363080)
{
    GrabEnv env;
    GrabEnv::Patches patches(ctx);
    Fake depth("depth"), t0("t0"), t1("t1"), t2("t2"), t3("t3");
    uiworld::RefTracker refs;
    for (Fake *f : {&depth, &t0, &t1, &t2, &t3}) refs.Track(*f);

    auto fillState = [&](nGZSceneGraph::ViewerTextureState &st) {
        st = {};
        st.mTextures[0] = static_cast<cIGZUnknown *>(t0.get());
        st.mTextures[1] = static_cast<cIGZUnknown *>(t1.get());
        st.mTextures[2] = static_cast<cIGZUnknown *>(t2.get());
        st.mTextures[3] = static_cast<cIGZUnknown *>(t3.get());
        st.mTextureDepthSurface = static_cast<cIGZUnknown *>(depth.get());
        st.mHandle = 0x55u;
    };

    using DestroyStateFn = void(__fastcall *)(nGZSceneGraph::ViewerTextureState *, void *);
    nGZSceneGraph::ViewerTextureState oState{}, uState{};
    fillState(oState);
    fillState(uState);

    refs.Reset();
    gLog.clear();
    ctx.Original<DestroyStateFn>(0x363080)(&oState, nullptr);
    const auto oLog = gLog;

    refs.Reset();
    gLog.clear();
    nTSUI::cScreenGrabberAdapters::DestroyViewerTextureState(&uState, nullptr);
    DIFF_CHECK(gLog == oLog);
    DIFF_CHECK(oState.mHandle == uState.mHandle && uState.mHandle == nGZSceneGraph::cTextureHandle::kNone);
    DIFF_CHECK(gLog.size() == 6u);
    DIFF_CHECK(gLog[1] == "depth.Release" && gLog[2] == "t3.Release" && gLog[5] == "t0.Release");
}
