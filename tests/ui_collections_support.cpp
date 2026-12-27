// Differential tests for cTSUICollectionsSupport (src/ui/cTSUICollectionsSupport.*, standalone shape):
// factory 0x721128, ctor 0x720660, dtor 0x72070b, deleting dtor 0x7207f9, QueryInterface 0x721956 (+8 thunk 0x721993),
// Shutdown 0x721dde, +8 interface slots 3..23: 0x721abe, 0x7213c3, 0x7212aa, 0x7213cd, 0x7211a8, 0x72116b, 0x7211f8,
// 0x72123f, 0x7218c0, 0x721806, 0x720818, 0x721e69->0xb613e0, 0x721e57->0xb609d0, 0x721e7b->0xb60b40, 0x720ee9,
// 0x720cce, 0x72199b, 0x7217d6, 0x7217ef, 0x7213f9, 0x721558; helpers 0x721679, 0x721725, 0x7210b4, 0x721dc2, 0x720eac,
// 0x72079e.
//
// Also includes a populated 4-way cross-side construct/destroy test proving CRT vs GZServiceAllocator match on all
// three container members (mIconCache CRT map, mFragmentsByCollection CRT map -> GZServiceAllocator inner vector,
// mCollectionKeys GZServiceAllocator vector).
#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinInfoFactory.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "gz/cIGZPersistDBSegment.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts/cTSStringSet.h"
#include "ts_services_fixture.h"
#include "ts_win_cheat_console_fakes.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#define DIFF_CHECK(cond)                                                                                               \
    do {                                                                                                               \
        ++ctx.cases;                                                                                                   \
        if (!(cond)) ctx.Fail("line %d: %s", __LINE__, #cond);                                                         \
    } while (0)

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#pragma comment(linker, "/alternatename:_CSFX_PrimaryVT=??_7cTSUICollectionsSupport@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_CSFX_IfaceVT=??_7cTSUICollectionsSupport@@6BcITSUICollectionsSupport@@@")
extern "C" const char CSFX_PrimaryVT[];
extern "C" const char CSFX_IfaceVT[];

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

const void *PrimaryVT() { return CSFX_PrimaryVT; }
const void *IfaceVT() { return CSFX_IfaceVT; }

const vtpair::Entry kVtPairs[] = {
    {"cTSUICollectionsSupport", cTSUICollectionsSupport::kPrimaryVTable, &PrimaryVT},
    {"cTSUICollectionsSupport_8", cTSUICollectionsSupport::kInterfaceVTable, &IfaceVT},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCellResMgr = 0x10cc2d8;
constexpr uint32_t kCellPersistSys = 0x10faf6c;
constexpr uint32_t kCellBinCatalog = 0x10faf78;
constexpr uint32_t kCellMsgServer = 0x10f519c;
constexpr uint32_t kCellComObj = 0x10c9378;
constexpr uint32_t kRvaCreate = 0x721128;
constexpr uint32_t kRvaCtor = 0x720660;
constexpr uint32_t kRvaDtor = 0x72070b;
constexpr uint32_t kRvaDelDtor = 0x7207f9;
constexpr uint32_t kRvaQI = 0x721956;
constexpr uint32_t kRvaGetAppOptionText = 0x1d0c00;
constexpr uint32_t kRvaEnsureDir = 0x1c5031;
constexpr uint32_t kRvaGetDirector = 0x1ae18d;
constexpr uint32_t kRvaGetResMgr = 0x20deb5;
constexpr uint32_t kRvaGetPersistSys = 0xb390c0;
constexpr uint32_t kRvaGetBinCatalog = 0xb38e50;
constexpr uint32_t kRvaGetMsgServer = 0x9c5a89;
constexpr uint32_t kRvaTSGlobals = 0x20ddfb;
constexpr uint32_t kRvaSprintf = 0x1ad6f7;
constexpr uint32_t kRvaCrc32 = 0x9cbc3e;

using GameNew = void *(__cdecl *)(size_t);
using GameDelete = void(__cdecl *)(void *, size_t);
using CreateFn = void *(__cdecl *)();
using CtorFn = void *(__fastcall *)(void *);
using DtorFn = void(__fastcall *)(void *);
using DelDtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using QIFn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
using GameOptFn = bool(__cdecl *)(uint32_t, cIGZString *, uint32_t, uint32_t, int32_t);
using GameDirFn = uint8_t(__cdecl *)(cRZString *);
using GamePtrFn = void *(__cdecl *)();

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
void StorePtr(uint32_t addr, void *ptr)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &ptr, sizeof(ptr));
}
void StorePtrAt(void *addr, void *ptr) { std::memcpy(addr, &ptr, sizeof(ptr)); }
void *const *ReadVt(const void *obj)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

// Patch helper using shape::StandIn on game RVAs and restoring on scope exit.
struct CollEnv {
    svcfx::AllocatorScope alloc;
    difftest::Context &ctx;
    uiworld::Cells cells;
    uiworld::RefTracker refs;
    Fake resMgr{"resMgr"}, persistSys{"persistSys"}, binCatalog{"binCatalog"}, msgServer{"msgServer"},
        comObj{"comObj"}, globals{"globals"}, catalog{"catalog"}, defTable{"defTable"},
        dirSeg{"dirSeg"}, extMap{"extMap"}, userSeg{"userSeg"}, otherSeg{"otherSeg"},
        pkg{"pkg"}, pkgSeg{"pkgSeg"}, strSet{"strSet"}, strPersist{"strPersist"},
        bufRes{"bufRes"}, buffer{"buffer"}, msg{"msg"};

    bool optOk = true;
    std::string optText = "C:\\Colls\\";
    uint32_t optCalls = 0;
    uint32_t ensureDirCalls = 0;
    bool haveResMgr = true, havePersistSys = true, haveBinCatalog = true, haveMsgServer = true;
    bool haveGlobals = true, haveCatalog = true, haveDefTable = true;
    bool comReturnsDirSeg = true, comReturnsBinInfo = true, comReturnsStrSet = true, comReturnsFrag = true,
         comReturnsMsg = true;
    uint32_t nextGuid = 0x12345678;

    static inline CollEnv *sActive = nullptr;

    static uint32_t __fastcall FakeOpenSegmentFromValues(void *, void *, uint32_t type, uint32_t outPkg, uint32_t flag1,
                                                         uint32_t dirPtr, uint32_t namePtr, uint32_t flag2,
                                                         uint32_t flag3)
    {
        const char *const dir = dirPtr ? reinterpret_cast<const char *>(dirPtr) : "";
        const char *const name = namePtr ? reinterpret_cast<const char *>(namePtr) : "";
        Log("persistSys.OpenSegmentFromValues(" + Hex(type) + "," + std::to_string(flag1) + "," + dir + "," + name +
            "," + std::to_string(flag2) + "," + std::to_string(flag3) + ")");
        sActive->refs.Bump(sActive->pkg);
        StorePtr(outPkg, sActive->pkg.get());
        return 1u;
    }

    static cRZString *__cdecl FakeSprintf(cRZString *self, const char *fmt, ...)
    {
        char buf[256] = {};
        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        self->mString = buf;
        Log(std::string("Sprintf(") + buf + ")");
        return self;
    }

    static bool __cdecl FakeGetAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
    {
        ++sActive->optCalls;
        Log("GetAppOptionText(" + Hex(id) + "," + std::to_string(a) + "," + std::to_string(b) + "," +
            std::to_string(mask) + ")");
        if (!sActive->optOk) return false;
        out->FromChar(sActive->optText.c_str());
        return true;
    }
    static uint8_t __cdecl FakeEnsureDir(cRZString *path)
    {
        ++sActive->ensureDirCalls;
        Log(std::string("EnsureDir(") + path->ToChar() + ")");
        return 1;
    }
    static void *__cdecl FakeGetDirector()
    {
        Log("GZCOM");
        return sActive->comObj.get();
    }
    static void *__cdecl FakeGetResMgr() { return sActive->haveResMgr ? sActive->resMgr.get() : nullptr; }
    static void *__cdecl FakeGetPersistSys() { return sActive->havePersistSys ? sActive->persistSys.get() : nullptr; }
    static void *__cdecl FakeGetBinCatalog() { return sActive->haveBinCatalog ? sActive->binCatalog.get() : nullptr; }
    static void *__cdecl FakeGetMsgServer() { return sActive->haveMsgServer ? sActive->msgServer.get() : nullptr; }
    static void *__cdecl FakeTSGlobals() { return sActive->haveGlobals ? sActive->globals.get() : nullptr; }

    static void ResetGlobals(difftest::Context &ctx)
    {
        *ctx.image.At<uint32_t>(kCellResMgr) = 0;
        *ctx.image.At<uint32_t>(kCellPersistSys) = 0;
        *ctx.image.At<uint32_t>(kCellBinCatalog) = 0;
        *ctx.image.At<uint32_t>(kCellMsgServer) = 0;
    }

    explicit CollEnv(difftest::Context &c) : ctx(c), cells(c)
    {
        sActive = this;
        for (Fake *f : {&resMgr, &persistSys, &binCatalog, &msgServer, &comObj, &globals, &catalog, &defTable,
                        &dirSeg, &extMap, &userSeg, &otherSeg, &pkg, &pkgSeg, &strSet, &strPersist, &bufRes, &buffer,
                        &msg}) {
            refs.Track(*f);
        }

        // Default harmless handlers
        extMap.On(3, 2, [](void *, const uint32_t *a) {
            auto *s = reinterpret_cast<const cIGZString *>(a[1]);
            Log("extMap.Add(" + Hex(a[0]) + "," + (s ? s->ToChar() : "") + ")");
            return 1u;
        });
        dirSeg.On(16, 1, [](void *, const uint32_t *a) {
            Log("dirSeg.SetHashNameInstances(" + std::to_string(a[0] & 0xff) + ")");
            return 0u;
        });
        dirSeg.On(12, 0, [this](void *, const uint32_t *) { return U(extMap.get()); });
        dirSeg.On(4, 0, [](void *, const uint32_t *) { Log("dirSeg.Init"); return 1u; });
        dirSeg.On(9, 1, [](void *, const uint32_t *a) {
            auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            Log(std::string("dirSeg.SetPath(") + (s ? s->ToChar() : "") + ")");
            return 1u;
        });
        dirSeg.On(0, 2, [this](void *, const uint32_t *a) {
            Log("dirSeg.QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZPersistDBSegment::kIID) {
                refs.Bump(userSeg);
                StorePtr(a[1], userSeg.get());
                userSeg.obj.label = "userSeg";
                Log("userSeg.AddRef");
                return 1u;
            }
            return 0u;
        });
        userSeg.On(4, 0, [](void *, const uint32_t *) { Log("userSeg.Shutdown"); return 1u; });
        userSeg.On(10, 0, [](void *, const uint32_t *) { Log("userSeg.Flush"); return 1u; });
        userSeg.On(19, 2, [](void *, const uint32_t *) { Log("userSeg.GetResourceKeyList"); return 0u; });
        userSeg.On(26, 1, [](void *, const uint32_t *) { Log("userSeg.DeleteRecord"); return 1u; });
        userSeg.On(0, 2, [this](void *, const uint32_t *a) {
            if (a[0] == cTSUICollectionsSupport::kCollectionPackageType) {
                refs.Bump(pkg);
                StorePtr(a[1], pkg.get());
                Log("userSeg.QI(pkg)");
                return 1u;
            }
            if (a[0] == cIGZPersistDBSegment::kIID) {
                refs.Bump(userSeg);
                StorePtr(a[1], userSeg.get());
                return 1u;
            }
            return 0u;
        });
        userSeg.On(15, 0, [](void *, const uint32_t *) { return 0x42u; });
        otherSeg.On(4, 0, [](void *, const uint32_t *) { Log("otherSeg.Shutdown"); return 1u; });
        otherSeg.On(10, 0, [](void *, const uint32_t *) { Log("otherSeg.Flush"); return 1u; });
        otherSeg.On(26, 1, [](void *, const uint32_t *) { Log("otherSeg.DeleteRecord"); return 1u; });

        pkg.On(3, 0, [this](void *, const uint32_t *) { return U(pkgSeg.get()); });
        pkg.On(4, 0, [](void *, const uint32_t *) { return 0x777u; });
        pkgSeg.On(10, 0, [](void *, const uint32_t *) { Log("pkgSeg.Flush"); return 1u; });

        strSet.On(3, 0, [this](void *, const uint32_t *) { return U(strPersist.get()); });
        strSet.On(7, 3, [](void *, const uint32_t *a) {
            Log("strSet.GetStringInto(" + std::to_string(a[1]) + "," + std::to_string(int32_t(a[2])) + ")");
            reinterpret_cast<cIGZString *>(a[0])->FromChar("OldName");
            return 1u;
        });
        strSet.On(10, 3, [](void *, const uint32_t *a) {
            Log(std::string("strSet.SetString(") + reinterpret_cast<const cIGZString *>(a[0])->ToChar() + "," +
                std::to_string(a[1]) + "," + std::to_string(int32_t(a[2])) + ")");
            return 0u;
        });
        strSet.On(11, 3, [](void *, const uint32_t *a) {
            Log(std::string("strSet.InsertString(") + reinterpret_cast<const cIGZString *>(a[0])->ToChar() + "," +
                std::to_string(a[1]) + "," + std::to_string(int32_t(a[2])) + ")");
            return 0u;
        });
        strSet.On(21, 0, [](void *, const uint32_t *) { Log("strSet.Commit"); return 0u; });
        strSet.On(23, 0, [](void *, const uint32_t *) { Log("strSet.LoadAll"); return 0u; });
        strSet.On(26, 0, [](void *, const uint32_t *) { return 3u; });
        strSet.On(27, 1, [](void *, const uint32_t *a) {
            Log("strSet.SetInstance(" + std::to_string(int32_t(int16_t(a[0]))) + ")");
            return 0u;
        });
        strPersist.On(4, 1, [](void *, const uint32_t *) { Log("strPersist.SetKey"); return 1u; });

        resMgr.On(27, 1, [](void *, const uint32_t *) { Log("resMgr.AddSegment"); return 1u; });
        resMgr.On(30, 1, [](void *, const uint32_t *) { Log("resMgr.RemoveSegment"); return 1u; });
        resMgr.On(14, 3, [](void *, const uint32_t *) { Log("resMgr.SaveResourceTo"); return 1u; });
        resMgr.On(34, 2, [this](void *, const uint32_t *a) {
            Log("resMgr.FindSegmentWithKey");
            refs.Bump(userSeg);
            StorePtr(a[1], userSeg.get());
            return 1u;
        });
        resMgr.On(3, 5, [this](void *, const uint32_t *a) {
            Log("resMgr.GetResource(" + Hex(a[1]) + ")");
            refs.Bump(bufRes);
            StorePtr(a[2], bufRes.get());
            return 1u;
        });
        bufRes.On(4, 2, [this](void *, const uint32_t *a) {
            Log("bufRes.QueryBuffer(" + Hex(a[0]) + ")");
            refs.Bump(buffer);
            StorePtr(a[1], buffer.get());
            return 1u;
        });

        persistSys.On(3, 0, [this](void *, const uint32_t *) { return U(resMgr.get()); });
        persistSys.On(5, 5, [this](void *, const uint32_t *a) {
            Log("persistSys.GetResource(" + Hex(a[1]) + ")");
            refs.Bump(strSet);
            StorePtr(a[2], strSet.get());
            return 1u;
        });
        persistSys.On(16, 2, [](void *, const uint32_t *) { Log("persistSys.SaveResource"); return 1u; });
        persistSys.obj.table[21] = reinterpret_cast<void *>(&FakeOpenSegmentFromValues);
        persistSys.On(25, 2, [](void *, const uint32_t *a) {
            Log("persistSys.ReleaseSegmentsForFile(" + std::to_string(a[1]) + ")");
            return 1u;
        });
        persistSys.On(31, 2, [](void *, const uint32_t *a) {
            Log("persistSys.GetSegmentPath(" + std::to_string(a[0] != 0) + ")");
            reinterpret_cast<cIGZString *>(a[1])->FromChar("C:\\Colls\\x.package");
            return 1u;
        });
        persistSys.On(35, 2, [](void *, const uint32_t *) { Log("persistSys.ListKeysOfType"); return 0u; });
        persistSys.On(37, 4, [](void *, const uint32_t *) { Log("persistSys.CopyResource"); return 1u; });

        binCatalog.On(4, 2, [](void *, const uint32_t *a) {
            Log("binCatalog.AddSource(" + std::to_string(a[1] & 0xff) + ")");
            return 1u;
        });
        binCatalog.On(5, 1, [](void *, const uint32_t *) { Log("binCatalog.RemoveSource"); return 1u; });
        binCatalog.On(8, 2, [](void *, const uint32_t *) { Log("binCatalog.AddBin"); return 1u; });
        binCatalog.On(11, 1, [](void *, const uint32_t *) { Log("binCatalog.RemoveBin"); return 1u; });
        binCatalog.On(13, 2, [](void *, const uint32_t *a) {
            Log("binCatalog.GetBinsOfType(" + Hex(a[1]) + ")");
            return 0u;
        });
        binCatalog.On(14, 2, [](void *, const uint32_t *a) {
            Log("binCatalog.GetBins(" + Hex(a[1]) + ")");
            return 0u;
        });
        binCatalog.On(17, 3, [](void *, const uint32_t *a) {
            Log("binCatalog.MoveBinAt(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
            return a[0] + 100u;
        });
        binCatalog.On(18, 1, [](void *, const uint32_t *) { Log("binCatalog.RenumberBins"); return 1u; });
        binCatalog.On(20, 3, [](void *, const uint32_t *a) {
            Log("binCatalog.AddFragment(" + std::to_string(a[2] & 0xff) + ")");
            return 1u;
        });
        binCatalog.On(22, 3, [](void *, const uint32_t *a) {
            Log("binCatalog.MoveFragment(" + std::to_string(int32_t(a[2])) + ")");
            return 1u;
        });
        binCatalog.On(26, 1, [](void *, const uint32_t *) { Log("binCatalog.RemoveFragment"); return 1u; });
        binCatalog.On(32, 3, [](void *, const uint32_t *) { Log("binCatalog.GetBinFragments"); return 0u; });

        msg.On(5, 1, [](void *, const uint32_t *a) {
            Log("msg.SetType(" + Hex(a[0]) + ")");
            return a[0];
        });
        msg.On(11, 1, [](void *, const uint32_t *a) {
            Log("msg.SetData1(" + Hex(a[0]) + ")");
            return 0u;
        });
        msgServer.On(4, 2, [](void *, const uint32_t *a) {
            Log("msgServer.MessagePost(" + std::to_string(a[1] & 0xff) + ")");
            return 1u;
        });

        comObj.On(7, 1, [this](void *, const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[0]) = nextGuid;
            Log("com.CreateGuid(" + Hex(nextGuid) + ")");
            return 1u;
        });
        comObj.On(3, 3, [this](void *, const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (a[0] == cTSUICollectionsSupport::kDirSegmentClassId && comReturnsDirSeg) {
                refs.Bump(dirSeg);
                StorePtr(a[2], dirSeg.get());
                return 1u;
            }
            if (a[0] == cTSStringSet::kClassId && comReturnsStrSet) {
                refs.Bump(strSet);
                StorePtr(a[2], strSet.get());
                return 1u;
            }
            if (a[0] == 0x46df45e7 && comReturnsMsg) {
                refs.Bump(msg);
                StorePtr(a[2], msg.get());
                return 1u;
            }
            return 0u;
        });

        globals.On(16, 0, [this](void *, const uint32_t *) { return haveCatalog ? U(catalog.get()) : 0u; });
        globals.On(24, 0, [this](void *, const uint32_t *) { return haveDefTable ? U(defTable.get()) : 0u; });
        ResetGlobals(c);
        gLog.clear();
    }
    ~CollEnv() { sActive = nullptr; }

    struct Patches {
        shape::StandIn opt, dir, com, res, per, cat, msg, glob, sprintfStand;
        shape::CodePatch crcPatch;
        explicit Patches(difftest::Context &)
            : opt(kRvaGetAppOptionText, &appinit::GetAppOptionText, &FakeGetAppOptionText),
              dir(kRvaEnsureDir, &folders::EnsureDirectory, &FakeEnsureDir),
              com(kRvaGetDirector, &GZCOM, &FakeGetDirector),
              res(kRvaGetResMgr, &GetCachedPersistResourceManager, &FakeGetResMgr),
              per(kRvaGetPersistSys,
                  static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>),
                  &FakeGetPersistSys),
              cat(kRvaGetBinCatalog,
                  static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>),
                  &FakeGetBinCatalog),
              msg(kRvaGetMsgServer, &GetCachedMessageServer, &FakeGetMsgServer),
              glob(kRvaTSGlobals, &TSGlobals, &FakeTSGlobals),
              sprintfStand(kRvaSprintf, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &FakeSprintf),
              crcPatch(kRvaCrc32, reinterpret_cast<const void *>(&StringKeyParser::Crc32))
        {
        }
    };
};

// Concrete fake bin info with real fields for tests.
struct BinFake {
    Fake f{"bin"};
    nTSCASCore::BinKey key = {0, 0x100, 1, 0};
    uint32_t typeMask = 0x500;
    cGZPersistResourceKey iconKey = {0x856ddbac, 0x100, 5, 0};
    cGZPersistResourceKey strKey = {0x53545223, 0x100, 1, 0};
    int32_t sortIndex = 7;
    uint32_t flags = 0;
    uint16_t nameIndex = 2;
    std::shared_ptr<uiworld::RefState> refState;

    BinFake(const char *label = "bin") : f(label)
    {
        refState = uiworld::CountRefs(f);
        f.On(3, 1, [this](void *, const uint32_t *a) {
            *reinterpret_cast<nTSCASCore::BinKey *>(a[0]) = key;
            return a[0];
        });
        f.On(4, 1, [this](void *, const uint32_t *a) {
            key = *reinterpret_cast<const nTSCASCore::BinKey *>(a[0]);
            Log(f.obj.label + ".SetKey(" + Hex(key.group) + "," + Hex(key.instance) + ")");
            return 0u;
        });
        f.On(12, 0, [this](void *, const uint32_t *) { return typeMask; });
        f.On(13, 1, [this](void *, const uint32_t *a) {
            typeMask = a[0];
            Log(f.obj.label + ".SetTypeMask(" + Hex(a[0]) + ")");
            return 0u;
        });
        f.On(14, 0, [this](void *, const uint32_t *) { return U(&iconKey); });
        f.On(15, 1, [this](void *, const uint32_t *a) {
            iconKey = *reinterpret_cast<const cGZPersistResourceKey *>(a[0]);
            Log(f.obj.label + ".SetIconKey(" + Hex(iconKey.group) + "," + Hex(iconKey.instance) + ")");
            return 0u;
        });
        f.On(16, 0, [this](void *, const uint32_t *) { return U(&strKey); });
        f.On(17, 1, [this](void *, const uint32_t *a) {
            strKey = *reinterpret_cast<const cGZPersistResourceKey *>(a[0]);
            Log(f.obj.label + ".SetStringSetKey(" + Hex(strKey.group) + "," + Hex(strKey.instance) + ")");
            return 0u;
        });
        f.On(22, 0, [this](void *, const uint32_t *) { return uint32_t(sortIndex); });
        f.On(23, 1, [this](void *, const uint32_t *a) {
            sortIndex = int32_t(a[0]);
            Log(f.obj.label + ".SetSortIndex(" + std::to_string(sortIndex) + ")");
            return 0u;
        });
        f.On(26, 1, [this](void *, const uint32_t *a) {
            flags = a[0];
            Log(f.obj.label + ".SetFlags(" + Hex(flags) + ")");
            return 0u;
        });
        f.On(29, 0, [this](void *, const uint32_t *) { return uint32_t(nameIndex); });
    }
    cIGZUnknown *get() { return static_cast<cIGZUnknown *>(f.get()); }
};

struct FragFake {
    Fake f{"frag"};
    nTSCASCore::BinKey key = {0, 0x200, 1, 0};
    nTSCASCore::BinKey collKey = {0, 0x100, 1, 0};
    CollectionItemId itemId = {0x69da3f9f, 0, 0xabcd};
    int32_t sortIndex = 0;
    uint16_t layer = 1;
    std::shared_ptr<uiworld::RefState> refState;

    FragFake(const char *label = "frag") : f(label)
    {
        refState = uiworld::CountRefs(f);
        f.On(3, 1, [this](void *, const uint32_t *a) {
            *reinterpret_cast<nTSCASCore::BinKey *>(a[0]) = key;
            return a[0];
        });
        f.On(4, 1, [this](void *, const uint32_t *a) {
            key = *reinterpret_cast<const nTSCASCore::BinKey *>(a[0]);
            Log(f.obj.label + ".SetKey(" + Hex(key.group) + ")");
            return 0u;
        });
        f.On(19, 0, [this](void *, const uint32_t *) { return U(&collKey); });
        f.On(18, 1, [this](void *, const uint32_t *a) {
            collKey = *reinterpret_cast<const nTSCASCore::BinKey *>(a[0]);
            Log(f.obj.label + ".SetCollectionKey(" + Hex(collKey.group) + ")");
            return 0u;
        });
        f.On(20, 1, [this](void *, const uint32_t *a) {
            itemId = *reinterpret_cast<const CollectionItemId *>(a[0]);
            Log(f.obj.label + ".SetItemId(" + Hex(itemId.mProductType) + "," + Hex(itemId.mSubType) + "," +
                Hex(itemId.mId) + ")");
            return 0u;
        });
        f.On(21, 0, [this](void *, const uint32_t *) { return U(&itemId); });
        f.On(24, 1, [this](void *, const uint32_t *a) {
            sortIndex = int32_t(a[0]);
            Log(f.obj.label + ".SetSortIndex(" + std::to_string(sortIndex) + ")");
            return 0u;
        });
        f.On(25, 0, [this](void *, const uint32_t *) {
            Log(f.obj.label + ".GetSortIndex");
            return uint32_t(sortIndex);
        });
        f.On(27, 0, [this](void *, const uint32_t *) {
            Log(f.obj.label + ".GetLayer");
            return uint32_t(layer);
        });
    }
    cIGZUnknown *get() { return static_cast<cIGZUnknown *>(f.get()); }
};

// Concrete virtual-base product fakes exercising real MSVC vbtable layout.
struct FakeObjDef : cITSProductObjectDef {
    uint32_t guid = 0xfeedface;
    uint32_t GetGUID() override { return guid; }
};

struct FakeProductObject : cITSProductObjectView {
    FakeObjDef *def = nullptr;
    uint32_t refs = 1;
    bool answerObj = true;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (answerObj && riid == cTSUICollectionsSupport::kProductObjectIid) {
            *out = static_cast<cITSProductObjectView *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    const char *GetName() override { return nullptr; }
    void *GetObjectDef() override { return def; }
};

struct FakeProductPattern : cITSProductPatternView {
    uint32_t patternType = 1;
    const char *name = "MyWallPattern";
    uint32_t refs = 1;
    bool answerPattern = true;
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (answerPattern && riid == cTSUICollectionsSupport::kProductPatternIid) {
            *out = static_cast<cITSProductPatternView *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    const char *GetName() override { return name; }
    uint32_t GetPatternType() override { return patternType; }
};

struct Pair {
    difftest::Context &ctx;
    void *origPrimary = nullptr;
    void *origIface = nullptr;
    cTSUICollectionsSupport *ours = nullptr;
    cITSUICollectionsSupport *oursIface = nullptr;

    explicit Pair(difftest::Context &c) : ctx(c)
    {
        origIface = ctx.Original<CreateFn>(kRvaCreate)();
        origPrimary = static_cast<char *>(origIface) - 8;
        oursIface = cTSUICollectionsSupportAdapters::Create();
        ours = static_cast<cTSUICollectionsSupport *>(oursIface);
    }
    ~Pair()
    {
        if (origPrimary) ctx.Original<DelDtorFn>(kRvaDelDtor)(origPrimary, nullptr, 1);
        delete ours;
    }

    template <typename Ret, typename... Args>
    Ret OrigSlot(int slot, Args... args)
    {
        void *const *vt = ReadVt(origIface);
        using Fn = Ret(__fastcall *)(void *, void *, Args...);
        return reinterpret_cast<Fn>(vt[slot])(origIface, nullptr, args...);
    }
    template <typename Ret, typename... Args>
    Ret OrigPrimarySlot(int slot, Args... args)
    {
        void *const *vt = ReadVt(origPrimary);
        using Fn = Ret(__fastcall *)(void *, void *, Args...);
        return reinterpret_cast<Fn>(vt[slot])(origPrimary, nullptr, args...);
    }
};

} // namespace

// 1. Factory, ctor, dtor, deleting dtor, QueryInterface, AddRef/Release, Shutdown.
DIFF_TEST(CollectionsSupport_LifecycleAndQI, 0x721128)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    Pair p(ctx);

    // Vtable pair check
    DIFF_CHECK(vtpair::Same(*reinterpret_cast<uint32_t *>(p.origPrimary), *reinterpret_cast<uint32_t *>(p.ours)));
    DIFF_CHECK(vtpair::Same(*reinterpret_cast<uint32_t *>(p.origIface), *reinterpret_cast<uint32_t *>(p.oursIface)));

    // QI on both faces
    for (uint32_t iid : {0u, 1u, cITSUIService::kIid, cITSUICollectionsSupport::kIid, 0xdeadbeefu}) {
        void *oOut = reinterpret_cast<void *>(0x11);
        void *uOut = reinterpret_cast<void *>(0x11);
        const bool oOk = p.OrigPrimarySlot<bool>(0, iid, &oOut);
        const bool uOk = p.ours->QueryInterface(iid, &uOut);
        DIFF_CHECK(oOk == uOk);
        if (oOk) {
            DIFF_CHECK((oOut == p.origPrimary) == (uOut == p.ours));
            DIFF_CHECK((oOut == p.origIface) == (uOut == p.oursIface));
        }
        DIFF_CHECK(p.OrigPrimarySlot<bool>(0, iid, static_cast<void **>(nullptr)) == p.ours->QueryInterface(iid, nullptr));
        // Also via +8 thunk
        void *oOut8 = nullptr, *uOut8 = nullptr;
        DIFF_CHECK(p.OrigSlot<bool>(0, iid, &oOut8) ==
                   p.oursIface->QueryInterface(iid, &uOut8));
        DIFF_CHECK((oOut8 == p.origIface) == (uOut8 == p.oursIface));
    }

    // Drive refcount >= 3 before releasing down
    for (int i = 0; i < 3; ++i) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(1) == p.oursIface->AddRef());
    }
    for (int i = 0; i < 3; ++i) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(2) == p.oursIface->Release());
    }

    // Shutdown with segments populated at +0x28 and +0x2c
    env.refs.Reset();
    gLog.clear();
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x28, env.otherSeg.get());
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x2c, env.userSeg.get());
    DIFF_CHECK(p.OrigPrimarySlot<bool>(4) == true);
    const auto oLog = gLog;
    env.refs.Reset();
    gLog.clear();
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x28, env.otherSeg.get());
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x2c, env.userSeg.get());
    DIFF_CHECK(p.ours->Shutdown() == true);
    DIFF_CHECK(gLog == oLog);
    // Clear so dtor doesn't double release
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x28, nullptr);
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x2c, nullptr);
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x28, nullptr);
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x2c, nullptr);

    // Shutdown with null resMgr
    env.haveResMgr = false;
    env.refs.Reset();
    gLog.clear();
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x28, env.otherSeg.get());
    StorePtrAt(static_cast<char *>(p.origPrimary) + 0x2c, env.userSeg.get());
    DIFF_CHECK(p.OrigPrimarySlot<bool>(4) == true);
    const auto oLog2 = gLog;
    env.refs.Reset();
    gLog.clear();
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x28, env.otherSeg.get());
    StorePtrAt(reinterpret_cast<char *>(p.ours) + 0x2c, env.userSeg.get());
    DIFF_CHECK(p.ours->Shutdown() == true);
    DIFF_CHECK(gLog == oLog2);

    // Deleting dtor flag 0 (must not free)
    void *rawOrig = ctx.Original<GameNew>(0x824632)(0x30);
    ctx.Original<CtorFn>(kRvaCtor)(rawOrig);
    DIFF_CHECK(ctx.Original<DelDtorFn>(kRvaDelDtor)(rawOrig, nullptr, 0) == rawOrig);
    ctx.Original<GameDelete>(0x824624)(rawOrig, 0x30);
}

// 2. Populated 4-way cross-side construct/destroy test proving CRT vs GZServiceAllocator match, Release order, and
// zero leaked blocks across all four (ctor, dtor) combinations.
DIFF_TEST(CollectionsSupport_FourWayContainerLifetime, 0x72070b)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    Fake buf("icon");
    Fake s28("s28");
    Fake s2c("s2c");
    FragFake frag("frg");
    uiworld::CountRefs(buf);
    uiworld::CountRefs(s28);
    uiworld::CountRefs(s2c);
    auto populate = [&](cTSUICollectionsSupport *obj) {
        obj->mUnidentified28 = reinterpret_cast<cIGZPersistDBSegment *>(s28.get());
        obj->mUserSegment = reinterpret_cast<cIGZPersistDBSegment *>(s2c.get());
        const nTSCASCore::BinKey k1{0x856ddbac, 1, 2, 3};
        const nTSCASCore::BinKey k2{0x856ddbac, 1, 2, 4};
        obj->mIconCache[k1] = static_cast<cIGZUnknown *>(buf.get());
        obj->mIconCache[k2] = static_cast<cIGZUnknown *>(buf.get());
        auto &list = obj->mFragmentsByCollection[k1];
        list.push_back(nTSCASCore::BinRef(frag.get()));
        list.push_back(nTSCASCore::BinRef(frag.get()));
        obj->mCollectionKeys.push_back({1, 2, 3, 4});
        obj->mCollectionKeys.push_back({5, 6, 7, 8});
    };

    std::vector<std::string> firstLog;
    bool haveFirst = false;
    gLog.reserve(64);
    for (int ctorOrig = 0; ctorOrig <= 1; ++ctorOrig) {
        for (int dtorOrig = 0; dtorOrig <= 1; ++dtorOrig) {
            alignas(16) uint8_t mem[cTSUICollectionsSupport::kObjectSize] = {};
            gLog.clear();
            difftest::AllocationCounter heap;
            if (ctorOrig)
                ctx.Original<CtorFn>(kRvaCtor)(mem);
            else
                new (mem) cTSUICollectionsSupport();

            auto *obj = reinterpret_cast<cTSUICollectionsSupport *>(mem);
            populate(obj);
            gLog.clear();

            if (dtorOrig)
                ctx.Original<DtorFn>(kRvaDtor)(mem);
            else
                obj->~cTSUICollectionsSupport();

            heap.Stop();
            const std::vector<std::string> runLog = gLog;
            if (!haveFirst) {
                firstLog = runLog;
                haveFirst = true;
                DIFF_CHECK(firstLog.size() == 6u);
                DIFF_CHECK(firstLog[0] == "s2c.Release" && firstLog[1] == "s28.Release");
            } else {
                DIFF_CHECK(runLog == firstLog);
            }
            DIFF_CHECK(heap.Blocks() == 0);
            DIFF_CHECK(heap.Bytes() == 0);
        }
    }
}

// 3. InitCollections, GetCollectionKeyCount, GetCollectionKeyAt, GetCollectionIcon.
DIFF_TEST(CollectionsSupport_InitAndIcons, 0x721abe)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    Pair p(ctx);

    std::vector<cGZPersistResourceKey> segKeys = {{1, 2, 3, 4}, {5, 6, 7, 8}};
    std::vector<cGZPersistResourceKey> sysKeys = {{9, 10, 11, 12}};
    env.persistSys.On(35, 2, [&](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<cTSUICollectionsSupport::KeyVector *>(a[0]);
        for (auto &k : sysKeys) out->push_back(k);
        return uint32_t(sysKeys.size());
    });
    env.userSeg.On(19, 2, [&](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<cTSUICollectionsSupport::KeyVector *>(a[0]);
        for (auto &k : segKeys) out->push_back(k);
        return uint32_t(segKeys.size());
    });

    gLog.clear();
    const bool oInit = p.OrigSlot<bool>(3);
    const auto oLog = gLog;
    gLog.clear();
    const bool uInit = p.oursIface->InitCollections();
    DIFF_CHECK(oInit == uInit);
    DIFF_CHECK(gLog == oLog);
    DIFF_CHECK(p.OrigSlot<uint32_t>(4) == p.oursIface->GetCollectionKeyCount());
    DIFF_CHECK(p.oursIface->GetCollectionKeyCount() == 3u);

    for (uint32_t i = 0; i <= 3; ++i) {
        cGZPersistResourceKey ok = {}, uk = {};
        const bool oAt = p.OrigSlot<bool>(6, i, &ok);
        const bool uAt = p.oursIface->GetCollectionKeyAt(i, &uk);
        DIFF_CHECK(oAt == uAt);
        if (oAt) DIFF_CHECK(std::memcmp(&ok, &uk, sizeof(ok)) == 0);
    }

    // GetCollectionIcon: miss, then cache hit, then out-of-range
    gLog.clear();
    void *oIcon1 = p.OrigSlot<void *>(5, 0);
    const auto oIconLog1 = gLog;
    gLog.clear();
    void *uIcon1 = p.oursIface->GetCollectionIcon(0);
    DIFF_CHECK(oIcon1 == uIcon1 && oIcon1 == env.buffer.get());
    DIFF_CHECK(gLog == oIconLog1);

    // Cache hit (must not call GetResource again)
    gLog.clear();
    void *oIcon2 = p.OrigSlot<void *>(5, 0);
    const auto oIconLog2 = gLog;
    gLog.clear();
    void *uIcon2 = p.oursIface->GetCollectionIcon(0);
    DIFF_CHECK(oIcon2 == uIcon2);
    DIFF_CHECK(gLog == oIconLog2);
    DIFF_CHECK(p.OrigSlot<void *>(5, 99) == p.oursIface->GetCollectionIcon(99));

    // Negative icon paths
    env.haveResMgr = false;
    DIFF_CHECK(p.OrigSlot<void *>(5, 1) == p.oursIface->GetCollectionIcon(1));
    env.haveResMgr = true;
    env.resMgr.On(3, 5, [](void *, const uint32_t *) { return 0u; });
    DIFF_CHECK(p.OrigSlot<void *>(5, 1) == p.oursIface->GetCollectionIcon(1));
    env.resMgr.On(3, 5, [&](void *, const uint32_t *a) {
        env.refs.Bump(env.bufRes);
        StorePtr(a[2], env.bufRes.get());
        return 1u;
    });
    env.bufRes.On(4, 2, [](void *, const uint32_t *) { return 0u; });
    DIFF_CHECK(p.OrigSlot<void *>(5, 1) == p.oursIface->GetCollectionIcon(1));

    // InitCollections with option false
    Pair p2(ctx);
    env.optOk = false;
    sysKeys.clear();
    segKeys.clear();
    DIFF_CHECK(p2.OrigSlot<bool>(3) == p2.oursIface->InitCollections());
    env.optOk = true;
    env.comReturnsDirSeg = false;
    DIFF_CHECK(p2.OrigSlot<bool>(3) == p2.oursIface->InitCollections());
}

// 4. GetCollectionsOfType, GetCollectionsOfTypeRaw, GetCollectionItemsPtr, GetCollectionItems, helpers.
DIFF_TEST(CollectionsSupport_QueryAndItems, 0x7211a8)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    BinFake bin("binA");
    FragFake frag1("frag1"), frag2("frag2");
    Pair p(ctx);
    frag1.itemId = {0, 0, 0x1111}; // triggers 0x69da3f9f upgrade!
    frag2.itemId = {0x69da3f9f, 0, 0x2222};

    env.binCatalog.On(13, 2, [&](void *, const uint32_t *a) {
        Log("binCatalog.GetBinsOfType(" + Hex(a[1]) + ")");
        auto *out = reinterpret_cast<nTSCASCore::BinList *>(a[0]);
        out->push_back(nTSCASCore::BinRef(bin.get()));
        return 1u;
    });
    env.binCatalog.On(14, 2, [&](void *, const uint32_t *a) {
        Log("binCatalog.GetBins(" + Hex(a[1]) + ")");
        auto *out = reinterpret_cast<nTSCASCore::BinList *>(a[0]);
        out->push_back(nTSCASCore::BinRef(bin.get()));
        return 1u;
    });
    env.binCatalog.On(32, 3, [&](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<nTSCASCore::BinList *>(a[1]);
        out->push_back(nTSCASCore::BinRef(frag1.get()));
        out->push_back(nTSCASCore::BinRef(frag2.get()));
        return 1u;
    });

    // Null out checks
    DIFF_CHECK(p.OrigSlot<bool>(7, static_cast<void *>(nullptr), static_cast<void *>(nullptr), true) ==
               p.oursIface->GetCollectionsOfType(nullptr, nullptr, true));
    DIFF_CHECK(p.OrigSlot<bool>(8, static_cast<void *>(nullptr), 0x500u) ==
               p.oursIface->GetCollectionsOfTypeRaw(nullptr, 0x500u));

    nTSCASCore::BinList oBins, uBins;
    gLog.clear();
    const bool oOk = p.OrigSlot<bool>(7, &oBins, 0x500u, true);
    const auto oLog = gLog;
    gLog.clear();
    const bool uOk = p.oursIface->GetCollectionsOfType(&uBins, reinterpret_cast<nTSCASCore::cITSBinFilter *>(0x500u), true);
    DIFF_CHECK(oOk == uOk && oBins.size() == uBins.size());
    DIFF_CHECK(gLog == oLog);

    // Raw & renumber=false
    gLog.clear();
    const bool oUnnumbered = p.OrigSlot<bool>(7, &oBins, 0x500u, false);
    const auto oUnnumberedLog = gLog;
    gLog.clear();
    DIFF_CHECK(oUnnumbered ==
               p.oursIface->GetCollectionsOfType(&uBins, reinterpret_cast<nTSCASCore::cITSBinFilter *>(0x500u), false));
    DIFF_CHECK(gLog == oUnnumberedLog);
    gLog.clear();
    const bool oRaw = p.OrigSlot<bool>(8, &oBins, 0x500u);
    const auto oRawLog = gLog;
    gLog.clear();
    const bool uRaw = p.oursIface->GetCollectionsOfTypeRaw(&uBins, 0x500u);
    DIFF_CHECK(oRaw == uRaw);
    DIFF_CHECK(gLog == oRawLog);

    // GetCollectionItemsPtr & GetCollectionItems
    DIFF_CHECK(p.OrigSlot<void *>(9, static_cast<void *>(nullptr)) == p.oursIface->GetCollectionItemsPtr(nullptr));
    DIFF_CHECK(p.OrigSlot<bool>(10, bin.get(), static_cast<void *>(nullptr)) ==
               p.oursIface->GetCollectionItems(bin.get(), nullptr));
    DIFF_CHECK(p.OrigSlot<bool>(10, static_cast<void *>(nullptr), &uBins) ==
               p.oursIface->GetCollectionItems(nullptr, &uBins));

    frag1.itemId = {0, 0, 0x1111, 0};
    auto *oPtr = p.OrigSlot<nTSCASCore::BinList *>(9, bin.get());
    const CollectionItemId oUpgraded = frag1.itemId;
    frag1.itemId = {0, 0, 0x1111, 0};
    auto *uPtr = p.oursIface->GetCollectionItemsPtr(bin.get());
    const CollectionItemId uUpgraded = frag1.itemId;
    DIFF_CHECK(oPtr && uPtr && oPtr->size() == uPtr->size() && oPtr->size() == 2);
    DIFF_CHECK(std::memcmp(&oUpgraded, &uUpgraded, sizeof(oUpgraded)) == 0);
    DIFF_CHECK(uUpgraded.mProductType == cTSUICollectionsSupport::kProductObjectIid);

    nTSCASCore::BinList oItems, uItems;
    // Grow path (0 -> 2), then shrink path (3 -> 2)
    oItems.reserve(0);
    uItems.reserve(0);
    DIFF_CHECK(p.OrigSlot<bool>(10, bin.get(), &oItems) == p.oursIface->GetCollectionItems(bin.get(), &uItems));
    DIFF_CHECK(oItems.size() == uItems.size() && oItems.size() == 2);
    oItems.push_back(nTSCASCore::BinRef(frag1.get()));
    uItems.push_back(nTSCASCore::BinRef(frag1.get()));
    DIFF_CHECK(p.OrigSlot<bool>(10, bin.get(), &oItems) == p.oursIface->GetCollectionItems(bin.get(), &uItems));
    DIFF_CHECK(oItems.size() == uItems.size() && oItems.size() == 2);
}

// 5. MoveCollectionItem, MoveCollectionItemInList, MoveCollectionAt, CompareFragments/CompareLayerTypes.
DIFF_TEST(CollectionsSupport_MoveAndSort, 0x721806)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    FragFake f0("f0"), f1("f1"), f2("f2"), f3("f3"), f4("f4");
    Pair p(ctx);
    f0.layer = 0; f0.sortIndex = 10;
    f1.layer = 0; f1.sortIndex = 30;
    f2.layer = 2; f2.sortIndex = 5;
    f3.layer = 0xffff; f3.sortIndex = 1;
    f4.layer = 3; f4.sortIndex = 2;
    nTSCASCore::BinKey k = {0, 0x100, 1, 0};
    f0.collKey = f1.collKey = f2.collKey = f3.collKey = f4.collKey = k;

    auto *oMap = reinterpret_cast<nTSCASCore::FragmentIndex *>(static_cast<char *>(p.origPrimary) + 0x14);
    auto seed = [&](nTSCASCore::FragmentIndex &m) {
        auto &v = m[k];
        v.clear();
        v.push_back(nTSCASCore::BinRef(f3.get()));
        v.push_back(nTSCASCore::BinRef(f4.get()));
        v.push_back(nTSCASCore::BinRef(f2.get()));
        v.push_back(nTSCASCore::BinRef(f0.get()));
        v.push_back(nTSCASCore::BinRef(f1.get()));
    };
    seed(*oMap);
    seed(p.ours->mFragmentsByCollection);

    for (uint32_t dir : {0u, 1u, 2u, 3u, 99u}) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(11, 1u, dir, &k) == p.oursIface->MoveCollectionItem(1u, dir, &k));
    }
    DIFF_CHECK(p.OrigSlot<uint32_t>(11, 9u, 0u, &k) == p.oursIface->MoveCollectionItem(9u, 0u, &k));

    // MoveCollectionItemInList triggers sort
    nTSCASCore::BinList oList, uList;
    oList.push_back(nTSCASCore::BinRef(f0.get()));
    oList.push_back(nTSCASCore::BinRef(f1.get()));
    uList.push_back(nTSCASCore::BinRef(f0.get()));
    uList.push_back(nTSCASCore::BinRef(f1.get()));
    for (uint32_t dir : {0u, 1u, 2u, 3u, 99u}) {
        DIFF_CHECK(p.OrigSlot<uint32_t>(12, 1u, dir, &oList) == p.oursIface->MoveCollectionItemInList(1u, dir, &uList));
    }
    DIFF_CHECK((*oMap)[k].size() == p.ours->mFragmentsByCollection[k].size());
    for (size_t i = 0; i < (*oMap)[k].size(); ++i) {
        DIFF_CHECK((*oMap)[k][i].Get() == p.ours->mFragmentsByCollection[k][i].Get());
    }

    // MoveFailure
    env.binCatalog.On(22, 3, [](void *, const uint32_t *) { return 0u; });
    DIFF_CHECK(p.OrigSlot<uint32_t>(11, 1u, 0u, &k) == p.oursIface->MoveCollectionItem(1u, 0u, &k));
    DIFF_CHECK(p.OrigSlot<uint32_t>(12, 1u, 0u, &oList) == p.oursIface->MoveCollectionItemInList(1u, 0u, &uList));

    // MoveCollectionAt
    DIFF_CHECK(p.OrigSlot<uint32_t>(21, 2u, 1u, &oList) == p.oursIface->MoveCollectionAt(2u, 1u, &uList));
    env.haveBinCatalog = false;
    DIFF_CHECK(p.OrigSlot<uint32_t>(21, 2u, 1u, &oList) == p.oursIface->MoveCollectionAt(2u, 1u, &uList));

    // CompareLayerTypes (0x720eac): all 25 ordered pairs over {0, 1, 2, 3, 0xffff}.
    using CompareLayerFn = int32_t(__cdecl *)(uint16_t, uint16_t);
    auto origCmpLayer = ctx.Original<CompareLayerFn>(0x720eac);
    for (uint16_t a : {uint16_t(0), uint16_t(1), uint16_t(2), uint16_t(3), uint16_t(0xffff)}) {
        for (uint16_t b : {uint16_t(0), uint16_t(1), uint16_t(2), uint16_t(3), uint16_t(0xffff)}) {
            DIFF_CHECK(origCmpLayer(a, b) == cTSUICollectionsSupport::CompareLayerTypes(a, b));
        }
    }

    // CompareFragmentPtrs hook entry point (0x72079e, __stdcall ret 8): verify return value and call order.
    using CompareFragFn = bool(__stdcall *)(cIGZUnknown *, cIGZUnknown *);
    auto origCmpFrag = ctx.Original<CompareFragFn>(0x72079e);
    FragFake *const frags[] = {&f0, &f1, &f2, &f3, &f4};
    for (FragFake *a : frags) {
        for (FragFake *b : frags) {
            gLog.clear();
            const bool oLess = origCmpFrag(a->get(), b->get());
            const auto oCmpLog = gLog;
            gLog.clear();
            const bool uLess = cTSUICollectionsSupportAdapters::CompareFragmentPtrs(a->get(), b->get());
            DIFF_CHECK(oLess == uLess);
            DIFF_CHECK(gLog == oCmpLog);
        }
    }
}

// 6. CreateCollection, SetCollectionName/IconKey/Flags, DeleteCollection.
DIFF_TEST(CollectionsSupport_CreateSetDelete, 0x720818)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    BinFake newBin("newBin"), existingBin("existingBin");
    Pair p(ctx);
    existingBin.sortIndex = 4;

    env.comObj.On(3, 3, [&](void *, const uint32_t *a) {
        Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        if (a[0] == nTSCASCore::cTSBinInfoFactory::kTypeBinInfo) {
            StorePtr(a[2], newBin.get());
            return 1u;
        }
        if (a[0] == cTSStringSet::kClassId) {
            StorePtr(a[2], env.strSet.get());
            return 1u;
        }
        if (a[0] == 0x46df45e7) {
            StorePtr(a[2], env.msg.get());
            return 1u;
        }
        return 0u;
    });
    env.binCatalog.On(13, 2, [&](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<nTSCASCore::BinList *>(a[0]);
        out->push_back(nTSCASCore::BinRef(existingBin.get()));
        return 1u;
    });

    cRZString name("Favorites");
    cGZPersistResourceKey icon = {0x856ddbac, 1, 2, 0};
    cIGZUnknown *oCreated = nullptr, *uCreated = nullptr;
    env.refs.Reset();
    newBin.refState->Reset();
    existingBin.refState->Reset();
    gLog.clear();
    const bool oOk = p.OrigSlot<bool>(13, &name, &icon, 0x500u, &oCreated);
    const auto oLog = gLog;
    env.refs.Reset();
    newBin.refState->Reset();
    existingBin.refState->Reset();
    gLog.clear();
    const bool uOk = p.oursIface->CreateCollection(&name, &icon, 0x500u, &uCreated);
    DIFF_CHECK(oOk == uOk && oCreated == uCreated);
    DIFF_CHECK(gLog == oLog);
    auto *const oFragMap = reinterpret_cast<nTSCASCore::FragmentIndex *>(static_cast<char *>(p.origPrimary) + 0x14);
    const nTSCASCore::BinKey createdKey = {0, 0x777, 0, 0};
    DIFF_CHECK(oFragMap->count(createdKey) == p.ours->mFragmentsByCollection.count(createdKey));
    DIFF_CHECK(p.ours->mFragmentsByCollection.count(createdKey) == 1u);

    // SetCollectionName (equal vs different)
    cRZString oldName("OldName"), renamed("NewName");
    DIFF_CHECK(p.OrigSlot<bool>(14, static_cast<void *>(nullptr), &renamed) ==
               p.oursIface->SetCollectionName(nullptr, &renamed));
    DIFF_CHECK(p.OrigSlot<bool>(14, newBin.get(), &oldName) == p.oursIface->SetCollectionName(newBin.get(), &oldName));
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool oRen = p.OrigSlot<bool>(14, newBin.get(), &renamed);
    const auto oRenLog = gLog;
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool uRen = p.oursIface->SetCollectionName(newBin.get(), &renamed);
    DIFF_CHECK(oRen == uRen);
    DIFF_CHECK(gLog == oRenLog);

    // SetCollectionIconKey (same vs different)
    DIFF_CHECK(p.OrigSlot<bool>(15, static_cast<void *>(nullptr), &icon) ==
               p.oursIface->SetCollectionIconKey(nullptr, &icon));
    DIFF_CHECK(p.OrigSlot<bool>(15, newBin.get(), &newBin.iconKey) ==
               p.oursIface->SetCollectionIconKey(newBin.get(), &newBin.iconKey));
    cGZPersistResourceKey newIcon = {0x856ddbac, 9, 9, 0};
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool oIco = p.OrigSlot<bool>(15, newBin.get(), &newIcon);
    const auto oIcoLog = gLog;
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool uIco = p.oursIface->SetCollectionIconKey(newBin.get(), &newIcon);
    DIFF_CHECK(oIco == uIco);
    DIFF_CHECK(gLog == oIcoLog);

    // SetCollectionFlags (same vs different)
    DIFF_CHECK(p.OrigSlot<bool>(16, static_cast<void *>(nullptr), 0x100u) ==
               p.oursIface->SetCollectionFlags(nullptr, 0x100u));
    DIFF_CHECK(p.OrigSlot<bool>(16, newBin.get(), newBin.typeMask) ==
               p.oursIface->SetCollectionFlags(newBin.get(), newBin.typeMask));
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    newBin.typeMask = 0x500u;
    const bool oFlg = p.OrigSlot<bool>(16, newBin.get(), 0x100u);
    const auto oFlgLog = gLog;
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    newBin.typeMask = 0x500u;
    const bool uFlg = p.oursIface->SetCollectionFlags(newBin.get(), 0x100u);
    DIFF_CHECK(oFlg == uFlg);
    DIFF_CHECK(gLog == oFlgLog);

    // DeleteCollection
    DIFF_CHECK(p.OrigSlot<bool>(17, static_cast<void *>(nullptr)) == p.oursIface->DeleteCollection(nullptr));
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool oDel = p.OrigSlot<bool>(17, newBin.get());
    const auto oDelLog = gLog;
    env.refs.Reset();
    newBin.refState->Reset();
    gLog.clear();
    const bool uDel = p.oursIface->DeleteCollection(newBin.get());
    DIFF_CHECK(oDel == uDel);
    DIFF_CHECK(gLog == oDelLog);
    DIFF_CHECK(oFragMap->count(createdKey) == p.ours->mFragmentsByCollection.count(createdKey));
    DIFF_CHECK(p.ours->mFragmentsByCollection.count(createdKey) == 0u);
}

// 7. AddItemToCollection, RemoveItemFromCollection, CollectionHasItem.
DIFF_TEST(CollectionsSupport_AddRemoveHasItem, 0x720cce)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    BinFake bin("bin");
    FragFake fExisting("fExisting"), fNew("fNew");
    Pair p(ctx);
    fExisting.itemId = {0x69da3f9f, 0, 0x100};
    fExisting.sortIndex = 5;
    env.comObj.On(3, 3, [&](void *, const uint32_t *a) {
        if (a[0] == nTSCASCore::cTSBinInfoFactory::kTypeSimFragment) {
            StorePtr(a[2], fNew.get());
            return 1u;
        }
        return 0u;
    });
    env.binCatalog.On(32, 3, [&](void *, const uint32_t *a) {
        auto *out = reinterpret_cast<nTSCASCore::BinList *>(a[1]);
        out->push_back(nTSCASCore::BinRef(fExisting.get()));
        return 1u;
    });

    const CollectionItemId existingId = {0x69da3f9f, 0, 0x100};
    const CollectionItemId newId = {0x69da3f9f, 0, 0x200};
    DIFF_CHECK(p.OrigSlot<bool>(20, bin.get(), &existingId) == p.oursIface->CollectionHasItem(bin.get(), &existingId));
    DIFF_CHECK(p.OrigSlot<bool>(20, bin.get(), &newId) == p.oursIface->CollectionHasItem(bin.get(), &newId));
    // Duplicate rejected
    DIFF_CHECK(p.OrigSlot<bool>(18, bin.get(), &existingId) == p.oursIface->AddItemToCollection(bin.get(), &existingId));
    // Add new item (exercises vector growth 0x653df6)
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool oAdd = p.OrigSlot<bool>(18, bin.get(), &newId);
    const auto oAddLog = gLog;
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool uAdd = p.oursIface->AddItemToCollection(bin.get(), &newId);
    DIFF_CHECK(oAdd == uAdd);
    DIFF_CHECK(gLog == oAddLog);
    // Remove item
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool oRem = p.OrigSlot<bool>(19, bin.get(), &newId);
    const auto oRemLog = gLog;
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool uRem = p.oursIface->RemoveItemFromCollection(bin.get(), &newId);
    DIFF_CHECK(oRem == uRem);
    DIFF_CHECK(gLog == oRemLog);
    // Remove missing item (must match both result and empty call log — no FindSegmentWithKey call)
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool oMiss = p.OrigSlot<bool>(19, bin.get(), &newId);
    const auto oMissLog = gLog;
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool uMiss = p.oursIface->RemoveItemFromCollection(bin.get(), &newId);
    DIFF_CHECK(oMiss == uMiss && !uMiss);
    DIFF_CHECK(gLog == oMissLog);
    // Remove item at index 0
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool oRem0 = p.OrigSlot<bool>(19, bin.get(), &existingId);
    const auto oRem0Log = gLog;
    env.refs.Reset();
    bin.refState->Reset();
    fExisting.refState->Reset();
    fNew.refState->Reset();
    gLog.clear();
    const bool uRem0 = p.oursIface->RemoveItemFromCollection(bin.get(), &existingId);
    DIFF_CHECK(oRem0 == uRem0 && uRem0);
    DIFF_CHECK(gLog == oRem0Log);
}

// 8. GetItemIdForProduct and FindProductForItemId (virtual base layout check).
DIFF_TEST(CollectionsSupport_ProductLookup, 0x7213f9)
{
    CollEnv env(ctx);
    CollEnv::Patches patches(ctx);
    Pair p(ctx);

    FakeObjDef objDef;
    objDef.guid = 0xdead1234;
    FakeProductObject prodObj;
    prodObj.def = &objDef;
    FakeProductPattern prodPat;
    prodPat.patternType = 2;
    prodPat.name = "BrickWall";

    // Null product
    CollectionItemId oId = {}, uId = {};
    DIFF_CHECK(p.OrigSlot<bool>(22, static_cast<void *>(nullptr), &oId) ==
               p.oursIface->GetItemIdForProduct(nullptr, &uId));

    // Object with def
    DIFF_CHECK(p.OrigSlot<bool>(22, &prodObj, &oId) ==
               p.oursIface->GetItemIdForProduct(reinterpret_cast<cIGZUnknown *>(&prodObj), &uId));
    DIFF_CHECK(std::memcmp(&oId, &uId, sizeof(oId)) == 0);
    DIFF_CHECK(uId.mProductType == 0x69da3f9f && uId.mSubType == 0 && uId.mId == 0xdead1234);

    // Object with null def -> falls through to pattern (false)
    prodObj.def = nullptr;
    DIFF_CHECK(p.OrigSlot<bool>(22, &prodObj, &oId) ==
               p.oursIface->GetItemIdForProduct(reinterpret_cast<cIGZUnknown *>(&prodObj), &uId));
    prodObj.def = &objDef;

    // Pattern with name
    DIFF_CHECK(p.OrigSlot<bool>(22, &prodPat, &oId) ==
               p.oursIface->GetItemIdForProduct(reinterpret_cast<cIGZUnknown *>(&prodPat), &uId));
    DIFF_CHECK(std::memcmp(&oId, &uId, sizeof(oId)) == 0);
    DIFF_CHECK(uId.mProductType == 0xe9da450e && uId.mSubType == 2 && uId.mId == StringKeyParser::Crc32("BrickWall", true));

    // Pattern with null name
    prodPat.name = nullptr;
    DIFF_CHECK(p.OrigSlot<bool>(22, &prodPat, &oId) ==
               p.oursIface->GetItemIdForProduct(reinterpret_cast<cIGZUnknown *>(&prodPat), &uId));
    prodPat.name = "BrickWall";

    // FindProductForItemId: object path
    env.defTable.On(14, 1, [&](void *, const uint32_t *a) { return a[0] == 0xdead1234 ? 0x5555u : 0u; });
    env.catalog.On(14, 1, [&](void *, const uint32_t *a) { return a[0] == 0x5555u ? U(&prodObj) : 0u; });
    CollectionItemId qObj = {0x69da3f9f, 0, 0xdead1234};
    DIFF_CHECK(p.OrigSlot<void *>(23, &qObj) == p.oursIface->FindProductForItemId(&qObj));
    qObj.mId = 0x1;
    DIFF_CHECK(p.OrigSlot<void *>(23, &qObj) == p.oursIface->FindProductForItemId(&qObj));

    // Pattern path (subType 1, 2, invalid 3)
    env.catalog.On(40, 1, [](void *, const uint32_t *a) { return a[0] == 0u ? 1u : 0u; });
    env.catalog.On(41, 2, [&](void *, const uint32_t *a) { return (a[0] == 0u && a[1] == 0u) ? U(&prodPat) : 0u; });
    CollectionItemId qPat = {0xe9da450e, 2, StringKeyParser::Crc32("BrickWall", true)};
    DIFF_CHECK(p.OrigSlot<void *>(23, &qPat) == p.oursIface->FindProductForItemId(&qPat));
    qPat.mSubType = 1;
    DIFF_CHECK(p.OrigSlot<void *>(23, &qPat) == p.oursIface->FindProductForItemId(&qPat));
    qPat.mSubType = 3;
    DIFF_CHECK(p.OrigSlot<void *>(23, &qPat) == p.oursIface->FindProductForItemId(&qPat));

    // Null globals / catalog
    env.haveCatalog = false;
    DIFF_CHECK(p.OrigSlot<void *>(23, &qObj) == p.oursIface->FindProductForItemId(&qObj));
    env.haveGlobals = false;
    DIFF_CHECK(p.OrigSlot<void *>(23, &qObj) == p.oursIface->FindProductForItemId(&qObj));
}
