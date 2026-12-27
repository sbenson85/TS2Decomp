// Differential tests for nTSSG::cNHoodFloraGeometryNode (lane 261216h, src/sg/cNHoodFloraGeometryNode.{h,cpp}).
//
//   NHoodFlora_Construct   Create 0x34d030, Construct 0x34b210, Destruct 0x34b4e0, DeletingDestruct 0x34b7f0,
//                          cGroup::~cGroup 0x34b470: all 6 face vtables + vbtable, mUnidentified144 release,
//                          map/multimap teardown, delete flags + DeleteRecorder check.
//   NHoodFlora_Faces       QueryInterface 0x34d2e0 through all 6 faces & direct, Read (folded 0x2ef8a0 via vtables),
//                          GetTypeInfo 0x34dd60 (+8/+340/direct), Write 0x34de50 (+8/+340/direct).
//   NHoodFlora_PieceNames  cFloraPieceNames::Compose 0x34cee0, SetSector 0x34d660, Set 0x34cf20 (sector floor/256 across
//                          neg/zero/pos/exact-int, indexCount <= 1500 vs > 1500 rand split).
//   NHoodFlora_Container   AddPiece 0x34b820, RemoveSource 0x34d380, Clear 0x34cd60 (vtordisp 0x34cd53),
//                          ListSubsetNames 0x34d690, cGroup::~cGroup 0x34b470 (case-insensitive groups, mDirty,
//                          refcounts, empty-group erasure, "_sub[" split & allocs).
//   NHoodFlora_Rebuild     Rebuild 0x34c9a0, UpdateBounds 0x34cdb0, UpdateGroup 0x34cdf0, PassGroups 0x34c860,
//                          MakeDeviceBuffers 0x34cb30, FillVertices 0x34d190, FillIndices 0x34d0c0.
//   NHoodFlora_BuildPieces BuildPieces 0x34bcd0 (0..3 groups, buffers/indices/bounds, cFloraOccPiece refcounts).
//   NHoodFlora_AddSource   AddSource 0x34c3c0 (vtordisp 0x34c3b1: GetModelName, useSeason, product/GetResource,
//                          FindModel, FirstShape, FillGeometryContainer, Z-rotation quaternion/matrix, BuildPieces,
//                          release order).
#include "code_patch.h"
#include "difftest.h"
#include "gz_registry_fx.h"
#include "sgfx.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "compgeom/Matrix4.h"
#include "compgeom/Rigid.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cEventFaces.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cNHoodFloraGeometryNode.h"
#include "sg/cSeasonManager.h"
#include "sg/cShape.h"
#include "sg/cTSSGSystem.h"
#include "ts/cTSNHoodOccupant.h"

#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace flora_geom_test {

using svcfx::AllocatorScope;
using nGZCompGeom::BoundBox;
using nGZGraphic4::cIVertexFormat;
using nGZSceneGraph::cGeometryNode;
using nTSSG::cBaseGeometryNode;
using nTSSG::cFloraPieceNames;
using nTSSG::cINHoodFloraGeometryNode;
using nTSSG::cNHoodFloraGeometryNode;
using nTSSG::cNHoodFloraGroup;
using nTSSG::cNHoodFloraOccPiece;
using A = nTSSG::cNHoodFloraGeometryNodeAdapters;

constexpr uint32_t kCreate = 0x34d030;
constexpr uint32_t kConstruct = 0x34b210;
constexpr uint32_t kDestruct = 0x34b4e0;
constexpr uint32_t kDeletingDestruct = 0x34b7f0;
constexpr uint32_t kQueryInterface = 0x34d2e0;
constexpr uint32_t kGetTypeInfo = 0x34dd60;
constexpr uint32_t kWrite = 0x34de50;
constexpr uint32_t kRebuild = 0x34c9a0;
constexpr uint32_t kUpdateBounds = 0x34cdb0;
constexpr uint32_t kUpdateGroup = 0x34cdf0;
constexpr uint32_t kPassGroups = 0x34c860;
constexpr uint32_t kMakeDeviceBuffers = 0x34cb30;
constexpr uint32_t kFillVertices = 0x34d190;
constexpr uint32_t kFillIndices = 0x34d0c0;
constexpr uint32_t kAddSource = 0x34c3c0;
constexpr uint32_t kAddSourceThunk = 0x34c3b1;
constexpr uint32_t kRemoveSource = 0x34d380;
constexpr uint32_t kClear = 0x34cd60;
constexpr uint32_t kClearThunk = 0x34cd53;
constexpr uint32_t kListSubsetNames = 0x34d690;
constexpr uint32_t kBuildPieces = 0x34bcd0;
constexpr uint32_t kAddPiece = 0x34b820;
constexpr uint32_t kGroupDestruct = 0x34b470;
constexpr uint32_t kPieceNamesSet = 0x34cf20;
constexpr uint32_t kPieceNamesSetSector = 0x34d660;
constexpr uint32_t kPieceNamesCompose = 0x34cee0;

constexpr uint32_t kFaceOffset = 0x14c;

static std::vector<uint32_t> gLocalEvents;
void ResetLog() { gLocalEvents.clear(); }
void Ev(uint32_t v) { gLocalEvents.push_back(v); }

// ---- Vtable slot patcher for virtual stand-ins on both sides ----
struct VtablePatch {
    void **mSlot;
    void *mSaved;
    VtablePatch(void **table, unsigned index, void *replacement) : mSlot(table + index), mSaved(table[index])
    {
        DWORD old;
        VirtualProtect(mSlot, sizeof(void *), PAGE_READWRITE, &old);
        *mSlot = replacement;
    }
    ~VtablePatch() { *mSlot = mSaved; }
};

// ---- Minimal environment so cGeometryNode::cGeometryNode() / ~cGeometryNode() run cleanly ----
struct FloraNodeEnv {
    static constexpr sgfx::RegistryStatics kRegistry{0x10f6074, 0x10f607c, 0x10f6084, 0x10f608c};
    static inline void *sGraphicsVt[28]{};
    struct FakeGraphics {
        void **vt;
        static uint32_t __fastcall Ret0(void *, void *) { return 0; }
        static uint32_t __fastcall Connect(void *, void *, uint32_t, void *, uint32_t) { return 1; }
    };
    static inline FakeGraphics sGraphics{sGraphicsVt};

    static inline void *sSettingsVt[12]{};
    struct FakeSettings {
        void **vt;
        static uint32_t __fastcall Ret1(void *, void *) { return 1; }
        static bool __fastcall GetProp(void *, void *, void *, void *) { return false; }
    };
    static inline FakeSettings sSettings{sSettingsVt};

    static uint32_t EnvService(drawfx::Fake &self, const uint32_t *a)
    {
        auto *out = reinterpret_cast<uintptr_t *>(uintptr_t(a[2]));
        if (a[0] == 0x85522803u) {
            *out = reinterpret_cast<uintptr_t>(&sGraphics);
            return 1;
        }
        if (a[0] == 0x0ac1887eu) {
            *out = reinterpret_cast<uintptr_t>(&sSettings);
            return 1;
        }
        return sgfx::detail::GetSystemService(self, a);
    }

    svcfx::AllocatorScope mAlloc;
    sgfx::RegistryScope mReg{kRegistry};
    drawfx::Cells mCells;
    sgfx::Manager mMgr;

    FloraNodeEnv()
    {
        sGraphicsVt[1] = reinterpret_cast<void *>(&FakeGraphics::Ret0);
        sGraphicsVt[2] = reinterpret_cast<void *>(&FakeGraphics::Ret0);
        sGraphicsVt[8] = reinterpret_cast<void *>(&FakeGraphics::Connect);
        sGraphicsVt[9] = reinterpret_cast<void *>(&FakeGraphics::Connect);
        sGraphicsVt[21] = reinterpret_cast<void *>(&FakeGraphics::Ret0);
        sGraphicsVt[24] = reinterpret_cast<void *>(&FakeGraphics::Ret0);
        sSettingsVt[1] = reinterpret_cast<void *>(&FakeSettings::Ret1);
        sSettingsVt[2] = reinterpret_cast<void *>(&FakeSettings::Ret1);
        sSettingsVt[9] = reinterpret_cast<void *>(&FakeSettings::GetProp);

        drawfx::gLog.clear();
        sgfx::gPool.Reset(mCells);
        sgfx::gReader.Reset();
        sgfx::gWriter.Reset();
        sgfx::gResources.Reset(mCells);
        sgfx::gResources.framework.On(5, &EnvService);
        mMgr.Use(mCells, nGZSceneGraph::cGeometryNodeBehaviorTraits::kEventManagerCell);
        static void *sDirVt[16]{};
        static auto *dirCom = +[](void *, void *) -> void * { return &sgfx::gResources.framework; };
        sDirVt[12] = reinterpret_cast<void *>(dirCom);
        mCells.Set(0x10c9390u, drawfx::P(sDirVt));
        mCells.Set(0x10c93f4u, 0x80000000u);
        mCells.Set(0x10ca87cu, &sGraphics);
    }
    ~FloraNodeEnv() { mMgr.Drop(); }
};

// Helper to cast a raw node buffer to cNHoodFloraGeometryNode*.
cNHoodFloraGeometryNode *FloraOf(void *base)
{
    return static_cast<cNHoodFloraGeometryNode *>(static_cast<cBaseGeometryNode *>(static_cast<cGeometryNode *>(base)));
}

void RecordString(const std::string &s)
{
    Ev(uint32_t(s.size()));
    for (char c : s) Ev(uint8_t(c));
}

void RecordCstr(const char *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    const size_t n = std::strlen(s);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; ++i) Ev(uint8_t(s[i]));
}

void RecordBox(const BoundBox &b)
{
    uint32_t w[6];
    std::memcpy(w, &b, sizeof w);
    for (uint32_t x : w) Ev(x);
}

// ---- Counted dummy unknown for mUnidentified144 / pieces / formats ----
struct CountedObj : cIGZUnknown {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Ev(0x1001u);
        Ev(mTag);
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Ev(0x1002u);
        Ev(mTag);
        return --mRefs;
    }
};

// ---- Fake flora piece (same layout as cNHoodFloraOccPiece) ----
struct TestPiece : cNHoodFloraOccPiece {
    uint32_t mTag = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Ev(0x1101u);
        Ev(mTag);
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        Ev(0x1102u);
        Ev(mTag);
        return --mRefCount;
    }
};

// ---- Fake product with real virtual bases (cIGZUnknown, cIProductMaterial, cIProductIdentity<uint32_t>) ----
struct FakeProduct : cITSProductNeighborhoodObject {
    uint32_t mRefs = 1;
    bool mHasResource = false;
    uint32_t mResourceGroup = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Ev(0x2001u);
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Ev(0x2002u);
        return --mRefs;
    }

    // cIProductMaterial
    void SetSideValues(uint32_t, uint32_t, uint32_t) override {}
    void UnidentifiedMaterialSlot1() override {}
    void UnidentifiedMaterialSlot2() override {}
    void UnidentifiedMaterialSlot3() override {}
    void UnidentifiedMaterialSlot4() override {}
    void UnidentifiedMaterialSlot5() override {}
    void UnidentifiedMaterialSlot6() override {}
    void SetKindOneFlag(uint32_t) override {}
    void UnidentifiedMaterialSlot8() override {}
    void SetMaterialValue(uint32_t) override {}
    void UnidentifiedMaterialSlot10() override {}
    void UnidentifiedMaterialSlot11() override {}
    void UnidentifiedMaterialSlot12() override {}
    void NoteNamedMaterial() override {}
    void UnidentifiedMaterialSlot14() override {}
    void SetObjectSortValue(uint32_t) override {}
    void SetFireplaceValue(uint32_t) override {}
    void UnidentifiedMaterialSlot17() override {}
    void UnidentifiedMaterialSlot18() override {}
    void UnidentifiedMaterialSlot19() override {}
    int32_t SortKey() override { return 0; }
    float ScoreScale() override { return 0.0f; }
    float ScoreBase() override { return 0.0f; }
    void UnidentifiedMaterialSlot23() override {}
    void UnidentifiedMaterialSlot24() override {}
    void UnidentifiedMaterialSlot25() override {}
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; }
    void UnidentifiedMaterialSlot27() override {}
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    void UnidentifiedMaterialSlot30() override {}
    const char *GetMaterialName() override { return ""; }
    void UnidentifiedMaterialSlot32() override {}
    void UnidentifiedMaterialSlot33() override {}
    bool GetResource(uint32_t *resource) override
    {
        Ev(0x2003u);
        Ev(mHasResource ? 1u : 0u);
        if (mHasResource) {
            *resource = mResourceGroup;
            return true;
        }
        return false;
    }

    // cIProductIdentity<uint32_t>
    void SetId(uint32_t) override {}
    void SetDefaultKey(uint32_t) override {}
    uint32_t GetKey() override { return 0; }
    uint32_t GetDefaultKey() override { return 0; }
    bool HasOwnDefault() override { return false; }

    // cITSProductNeighborhoodObject
    void UnidentifiedNeighborhoodObjectSlot0() override {}
    void UnidentifiedNeighborhoodObjectSlot1() override {}
    void UnidentifiedNeighborhoodObjectSlot2() override {}
    void UnidentifiedNeighborhoodObjectSlot3() override {}
    void UnidentifiedNeighborhoodObjectSlot4() override {}
    void UnidentifiedNeighborhoodObjectSlot5() override {}
    void SetHeight(float) override {}
    void UnidentifiedNeighborhoodObjectSlot7() override {}
    const cIGZString *GetModelName() override { return nullptr; }
    bool GetProductFlag() override { return false; }
    void UnidentifiedNeighborhoodObjectSlot10() override {}
    void UnidentifiedNeighborhoodObjectSlot11() override {}
    void UnidentifiedNeighborhoodObjectSlot12() override {}
    float GetHeight() override { return 0.0f; }
};

// ---- Fake flora occupant (implements cITSNHoodOccupant + cITSNHoodFloraOccupant) ----
struct FakeFloraOccupant : cITSNHoodOccupant, cITSNHoodFloraOccupant {
    uint32_t mRefs = 1;
    uint32_t mTag = 1;
    bool mHasModelName = true;
    std::string mModelName = "treePine_cres";
    float mPos[3] = {0.0f, 0.0f, 0.0f};
    float mRotation = 0.0f;
    cITSProductNeighborhoodObject *mProduct = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Ev(0x2101u);
        Ev(mTag);
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Ev(0x2102u);
        Ev(mTag);
        return --mRefs;
    }

    // cITSNHoodOccupant
    uint8_t GetOccupantType() override { return 1; }
    uint32_t GetLayer() override { return 0; }
    void SetPosition(const float *p) override { std::memcpy(mPos, p, 12); }
    void GetPosition(float *outPos) override
    {
        Ev(0x2103u);
        std::memcpy(outPos, mPos, 12);
    }
    void GetBounds(float *, float *) override {}
    void GetTileBounds(int32_t *) override {}
    bool IntersectsBounds(const float *, const float *) override { return false; }
    void SetSceneNode(nGZSceneGraph::cICompositionTreeNode *) override {}
    nGZSceneGraph::cICompositionTreeNode *GetSceneNode() override { return nullptr; }
    cITSProductNeighborhoodObject *GetCatalogResource() override
    {
        Ev(0x2104u);
        Ev(mProduct != nullptr ? 1u : 0u);
        return mProduct;
    }
    bool GetProductFlag() override { return false; }
    bool Write(ifaces::cIGZOStream *) override { return false; }
    bool Read(ifaces::cIGZIStream *) override { return false; }
    void ComputeBounds(float *, float *) override {}

    // cITSNHoodFloraOccupant
    cITSNHoodOccupant *AsOccupant() override { return this; }
    void SetProduct(cITSProductNeighborhoodObject *p) override { mProduct = p; }
    bool GetModelName(cIGZString *outName) override
    {
        Ev(0x2105u);
        Ev(mHasModelName ? 1u : 0u);
        if (!mHasModelName) return false;
        outName->FromChar(mModelName.c_str());
        return true;
    }
    void SetRotation(float d) override { mRotation = d; }
    float GetRotation() override
    {
        Ev(0x2106u);
        return mRotation;
    }
    float GetHeight() override { return 0.0f; }
    bool Read(ifaces::cIGZIStream *, uint32_t) override { return false; }
};

// ---- Fake season manager ----
struct FakeSeasonManager : nTSSG::cISeasonManager {
    std::string mSuffix = "_snow";
    bool mChange = true;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool ApplySeason(void *, cIGZString *, void *) override { return false; }
    bool ApplySeasonToObject(void *, void *) override { return false; }
    bool SelectSeasonVariant(cIGZString *base, cIGZString *variant, void *weather, uint8_t apply) override
    {
        Ev(0x2201u);
        RecordCstr(base->ToChar());
        RecordCstr(variant->ToChar());
        Ev(weather != nullptr ? 1u : 0u);
        Ev(apply);
        if (mChange) {
            std::string next = std::string(base->ToChar()) + mSuffix;
            variant->FromChar(next.c_str());
        }
        return mChange;
    }
    bool SelectMaterialVariant(cIGZString *, cIGZString *, void *) override { return false; }
    void UpdateSeasonEffects() override {}
};

// ---- Stand-in state for AddSource / BuildPieces / Rebuild / PieceNames ----
struct StandState {
    // PieceNames
    static int __cdecl StandRand() { return std::rand(); }

    // AddSource
    static inline FakeSeasonManager sSeason;
    static inline CountedObj sModelObj;
    static inline CountedObj sShapeObj;
    static inline CountedObj sContainerObj;
    static inline bool sReturnModel = true;
    static inline bool sReturnShape = true;
    static inline bool sReturnContainer = true;
    static inline void *sExpectedNode = nullptr;

    static void __fastcall SgFindModel(void *, void *, const char *name, const uint32_t *group, const char *fallback,
                                       uint32_t iid, void **out, const char *unused)
    {
        Ev(0x2301u);
        RecordCstr(name);
        Ev(group != nullptr ? 1u : 0u);
        if (group) Ev(*group);
        Ev(fallback != nullptr ? 1u : 0u);
        Ev(iid);
        Ev(unused != nullptr ? 1u : 0u);
        if (sReturnModel) {
            sModelObj.mRefs = 1;
            *out = &sModelObj;
        } else {
            *out = nullptr;
        }
    }
    static void *__fastcall SgGetSeasonManager(void *, void *)
    {
        Ev(0x2302u);
        return &sSeason;
    }
    static bool __cdecl StandFirstShape(cIGZUnknown *node, cIGZUnknown **out)
    {
        Ev(0x2303u);
        Ev(node == &sModelObj ? 1u : 0u);
        if (sReturnShape) {
            sShapeObj.mRefs = 1;
            *out = &sShapeObj;
            return true;
        }
        *out = nullptr;
        return false;
    }
    static void __cdecl StandFillContainer(nGZSceneGraph::cICompositionTreeNode *shape, cIGZUnknown **out)
    {
        Ev(0x2304u);
        Ev(static_cast<void *>(shape) == static_cast<void *>(&sShapeObj) ? 1u : 0u);
        if (sReturnContainer) {
            sContainerObj.mRefs = 1;
            *out = &sContainerObj;
        } else {
            *out = nullptr;
        }
    }
    static void __fastcall StandBuildPieces(cNHoodFloraGeometryNode *self, void *, cITSNHoodFloraOccupant *source,
                                            nGZSceneGraph::cIShape *shape,
                                            nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix)
    {
        Ev(0x2305u);
        Ev(static_cast<void *>(self) == sExpectedNode ? 1u : 0u);
        Ev(source != nullptr ? 1u : 0u);
        Ev(static_cast<void *>(shape) == static_cast<void *>(&sShapeObj) ? 1u : 0u);
        Ev(static_cast<void *>(container) == static_cast<void *>(&sContainerObj) ? 1u : 0u);
        for (int i = 0; i < 16; ++i) {
            uint32_t bits;
            std::memcpy(&bits, &matrix[i], 4);
            // Documented narrowing (docs/verification.md steady-state floats): normalize -0.0f to +0.0f because x87 vs
            // SSE2 sin/cos/matrix-multiply sign-of-zero is unobservable to rendering and gameplay.
            if (bits == 0x80000000u) bits = 0;
            Ev(bits);
        }
    }
};

// ---- Rebuild / Helpers fakes ----
struct RebuildWorld {
    static inline bool sHasDevice = true;
    static inline bool sDeviceReady = true;
    static inline bool sResetOk = true;
    static inline int sVertexCreateResult = 1; // 1 = ok, 0 = fail, 2 = throw int
    static inline int sIndexCreateResult = 1;
    static inline uint32_t sStreamCount = 1;
    static inline uint32_t sStreamSize = 12;
    static inline uint32_t sElementCount = 2;
    static inline bool sBoundsElsewhere = false;
    static inline BoundBox sStandBox{};
    static inline BoundBox sReturnBox{};
    static inline alignas(16) uint8_t sVertexLock[4096]{};
    static inline uint16_t sIndexLock[512]{};

    static inline CountedObj sFormats[3];
    static inline CountedObj sHeldObjs[3];

    static nGZGraphic4::cIDeviceDX *__cdecl StandGetDevice()
    {
        Ev(0x3001u);
        return sHasDevice ? reinterpret_cast<nGZGraphic4::cIDeviceDX *>(&sDeviceObj) : nullptr;
    }

    struct FakeDevice {
        void **vt;
        static bool __fastcall IsReady(void *, void *)
        {
            Ev(0x3002u);
            return sDeviceReady;
        }
    };
    static inline void *sDeviceVt[40]{};
    static inline FakeDevice sDeviceObj{sDeviceVt};

    static bool __fastcall StandResetDeviceState(cGeometryNode *, void *, uint8_t a, uint8_t b)
    {
        Ev(0x3003u);
        Ev(a);
        Ev(b);
        return sResetOk;
    }

    struct FakeArray {
        void **vt;
        bool isIndex;
        uint32_t refs;
        static uint32_t __fastcall AddRef(FakeArray *self, void *) { return ++self->refs; }
        static uint32_t __fastcall Release(FakeArray *self, void *)
        {
            Ev(self->isIndex ? 0x3012u : 0x3011u);
            return --self->refs;
        }
        static void *__fastcall Lock(FakeArray *self, void *, uint32_t flags, uint32_t off, uint32_t len)
        {
            Ev(self->isIndex ? 0x3014u : 0x3013u);
            Ev(flags);
            Ev(off);
            Ev(len);
            return self->isIndex ? static_cast<void *>(sIndexLock) : static_cast<void *>(sVertexLock);
        }
        static void __fastcall Unlock(FakeArray *self, void *) { Ev(self->isIndex ? 0x3016u : 0x3015u); }
        static bool __fastcall Create(FakeArray *self, void *, void *dev, uint32_t bytes, uint32_t kind)
        {
            Ev(self->isIndex ? 0x3018u : 0x3017u);
            Ev(dev == &sDeviceObj ? 1u : 0u);
            Ev(bytes);
            Ev(kind);
            const int mode = self->isIndex ? sIndexCreateResult : sVertexCreateResult;
            if (mode == 2) throw int(42);
            return mode != 0;
        }
    };
    static inline void *sArrayVt[24]{};
    static inline FakeArray sVertexArray{sArrayVt, false, 0};
    static inline FakeArray sIndexArray{sArrayVt, true, 0};

    struct FakeCom {
        void **vt;
        static bool __fastcall GetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
        {
            Ev(0x3020u);
            Ev(clsid);
            Ev(iid);
            if (clsid == 0x3bffec52u) {
                sVertexArray.refs = 1;
                *out = &sVertexArray;
            } else {
                sIndexArray.refs = 1;
                *out = &sIndexArray;
            }
            return true;
        }
    };
    static inline void *sComVt[8]{};
    static inline FakeCom sComObj{sComVt};
    static cIGZCOM *__cdecl StandGzCom() { return reinterpret_cast<cIGZCOM *>(&sComObj); }

    struct FakeVertexFormat {
        void **vt;
        uint32_t tag;
        uint32_t refs;
        static uint32_t __fastcall AddRef(FakeVertexFormat *self, void *) { return ++self->refs; }
        static uint32_t __fastcall Release(FakeVertexFormat *self, void *)
        {
            Ev(0x3030u);
            Ev(self->tag);
            return --self->refs;
        }
        static uint32_t __fastcall GetStreamCount(FakeVertexFormat *, void *)
        {
            Ev(0x3031u);
            return sStreamCount;
        }
        static uint32_t __fastcall GetTotalElementCount(FakeVertexFormat *, void *)
        {
            Ev(0x3032u);
            return sElementCount;
        }
        static nGZGraphic4::cVertexElement *__fastcall GetElement(FakeVertexFormat *self, void *,
                                                                  nGZGraphic4::cVertexElement *out, uint32_t stream,
                                                                  uint32_t idx)
        {
            Ev(0x3033u);
            Ev(stream);
            Ev(idx);
            out->usage = 0x5b830000u + self->tag * 0x10u + idx;
            out->index = uint8_t(idx);
            out->pad0[0] = out->pad0[1] = out->pad0[2] = 0;
            out->type = idx % 3;
            out->stream = uint8_t(stream);
            out->position = uint8_t(idx);
            out->pad1[0] = out->pad1[1] = 0;
            return out;
        }
        static uint32_t __fastcall GetStreamSize(FakeVertexFormat *, void *, uint32_t stream)
        {
            Ev(0x3034u);
            Ev(stream);
            return sStreamSize;
        }
    };
    static inline void *sFormatVt[20]{};
    static inline FakeVertexFormat sVFormats[3]{{sFormatVt, 0, 0}, {sFormatVt, 1, 0}, {sFormatVt, 2, 0}};

    static void __cdecl StandMakeFormat(const uint32_t *flags, cIVertexFormat **out)
    {
        Ev(0x3040u);
        Ev(*flags);
        Ev(*out != nullptr ? 1u : 0u);
        FakeVertexFormat &f = sVFormats[*flags % 3];
        ++f.refs;
        *out = reinterpret_cast<cIVertexFormat *>(&f);
    }

    static BoundBox *__fastcall StandComputeBounds(cBaseGeometryNode *, void *, BoundBox *out)
    {
        Ev(0x3041u);
        BoundBox *dst = sBoundsElsewhere ? &sStandBox : out;
        *dst = sReturnBox;
        return dst;
    }

    static void __fastcall StandAddGroup(cBaseGeometryNode *self, void *, const char *name, uint32_t *count,
                                         uint32_t *vertexTotal, uint32_t *indexTotal, uint32_t vertexCount,
                                         uint32_t indexCount, cIVertexFormat *format, const BoundBox *bounds)
    {
        Ev(0x3042u);
        RecordCstr(name);
        Ev(*count);
        Ev(*vertexTotal);
        Ev(*indexTotal);
        Ev(vertexCount);
        Ev(indexCount);
        Ev(format != nullptr ? reinterpret_cast<FakeVertexFormat *>(format)->tag : 0xffffffffu);
        RecordBox(*bounds);
        // Append a real cGeometryNodeElement so FillVertices/FillIndices can read mBaseVertex/mFirstIndex.
        nGZSceneGraph::cGeometryNodeElement elem{};
        elem.mBaseVertex = *vertexTotal;
        elem.mFirstIndex = *indexTotal;
        self->mElements.push_back(elem);
        *vertexTotal += vertexCount;
        *indexTotal += indexCount;
        ++(*count);
    }

    static void __fastcall StandCopyElement(cBaseGeometryNode *, void *, uint8_t *dest, cIVertexFormat *format,
                                            uint32_t usage, uint32_t index, nTSSG::LotGeometryBuffers *buffers)
    {
        Ev(0x3043u);
        Ev(uint32_t(dest - sVertexLock));
        Ev(format != nullptr ? reinterpret_cast<FakeVertexFormat *>(format)->tag : 0xffffffffu);
        Ev(usage);
        Ev(index);
        Ev(uint32_t(buffers->mCount));
        if (dest >= sVertexLock && dest + 4 <= sVertexLock + sizeof(sVertexLock)) {
            uint32_t stamp = usage ^ (index << 8) ^ buffers->mCount;
            std::memcpy(dest, &stamp, 4);
        }
    }

    static void __fastcall StandNotify(cGeometryNode *, void *, uint32_t evId, uint32_t arg, void *)
    {
        Ev(0x3050u);
        Ev(evId);
        Ev(arg);
    }
    static uint32_t __fastcall StandAsk(cGeometryNode *, void *, uint32_t evId, uint32_t arg, void *)
    {
        Ev(0x3051u);
        Ev(evId);
        Ev(arg);
        return 0;
    }

    static void InitTables()
    {
        sDeviceVt[35] = reinterpret_cast<void *>(&FakeDevice::IsReady);
        sArrayVt[1] = reinterpret_cast<void *>(&FakeArray::AddRef);
        sArrayVt[2] = reinterpret_cast<void *>(&FakeArray::Release);
        sArrayVt[15] = reinterpret_cast<void *>(&FakeArray::Lock);
        sArrayVt[16] = reinterpret_cast<void *>(&FakeArray::Unlock);
        sArrayVt[20] = reinterpret_cast<void *>(&FakeArray::Create);
        sComVt[3] = reinterpret_cast<void *>(&FakeCom::GetClassObject);
        sFormatVt[1] = reinterpret_cast<void *>(&FakeVertexFormat::AddRef);
        sFormatVt[2] = reinterpret_cast<void *>(&FakeVertexFormat::Release);
        sFormatVt[4] = reinterpret_cast<void *>(&FakeVertexFormat::GetStreamCount);
        sFormatVt[6] = reinterpret_cast<void *>(&FakeVertexFormat::GetTotalElementCount);
        sFormatVt[7] = reinterpret_cast<void *>(&FakeVertexFormat::GetElement);
        sFormatVt[11] = reinterpret_cast<void *>(&FakeVertexFormat::GetStreamSize);
    }
};

// ---- BuildPieces fakes ----
struct BuildPiecesWorld {
    static inline uint32_t sGroupCount = 0;
    static inline uint32_t sShrinkAfter = 100;
    static inline uint32_t sCountCalls = 0;
    static inline nGZSceneGraph::cGeometryGroupInfo sGroups[4]{};
    static inline const char *sMaterials[4] = {"oakBark", "oakLeaf", "pineBark", "pineLeaf"};
    static inline uint32_t sBufferCount = 2;
    static inline BoundBox sGroupBox{};

    struct FakeContainer {
        void **vt;
        static uint32_t __fastcall CountGroups(void *, void *)
        {
            Ev(0x4001u);
            ++sCountCalls;
            return sCountCalls > sShrinkAfter ? 0 : sGroupCount;
        }
        static void __fastcall GetGroupInfo(void *, void *, nGZSceneGraph::cGeometryGroupInfo *out, uint32_t idx)
        {
            Ev(0x4002u);
            Ev(idx);
            *out = sGroups[idx % 4];
        }
        static void __fastcall GetGroupVertexIndices(void *, void *, nGZSceneGraph::cGeometryRange<uint16_t> *out,
                                                     uint32_t idx)
        {
            Ev(0x4003u);
            Ev(idx);
            out->mCurrent = nullptr;
            out->mBegin = nullptr;
            out->mEnd = nullptr;
        }
    };
    static inline void *sContainerVt[50]{};
    static inline FakeContainer sContainer{sContainerVt};

    struct FakeShape {
        void **vt;
        static const char *__fastcall MaterialNameOf(void *, void *, const char *groupName)
        {
            Ev(0x4004u);
            RecordCstr(groupName);
            for (uint32_t i = 0; i < 4; ++i)
                if (sGroups[i].mName && std::strcmp(sGroups[i].mName, groupName) == 0) return sMaterials[i];
            return "defaultMat";
        }
    };
    static inline void *sShapeVt[60]{};
    static inline FakeShape sShape{sShapeVt};

    static void __cdecl StandFillBuffers(nGZSceneGraph::cIGeometryDataContainer *c, const float *matrix,
                                         std::vector<nTSSG::LotGeometryVectors> *out)
    {
        Ev(0x4010u);
        Ev(static_cast<void *>(c) == static_cast<void *>(&sContainer) ? 1u : 0u);
        for (int i = 0; i < 4; ++i) {
            uint32_t b;
            std::memcpy(&b, &matrix[i * 4], 4);
            Ev(b);
        }
        out->clear();
        out->resize(sBufferCount);
        for (uint32_t i = 0; i < sBufferCount; ++i) {
            (*out)[i].mPositions.resize(i + 1);
            for (uint32_t v = 0; v <= i; ++v) {
                (*out)[i].mPositions[v].v[0] = float(i + v);
                (*out)[i].mPositions[v].v[1] = float(v);
                (*out)[i].mPositions[v].v[2] = 1.0f;
            }
            (*out)[i].mFlags = std::bitset<7>(i + 1);
        }
    }

    static void __stdcall StandSetNames(cITSNHoodFloraOccupant *source, const char *shape, const char *group,
                                        uint32_t indexCount, cFloraPieceNames *names)
    {
        Ev(0x4011u);
        Ev(source != nullptr ? 1u : 0u);
        RecordCstr(shape);
        RecordCstr(group);
        Ev(indexCount);
        std::string composed = std::string(shape ? shape : "") + "_sub[" + (group ? group : "") + "]_sX0_sY0_id0x0";
        names->mName.AsInterface()->FromChar(composed.c_str());
    }

    static void __cdecl StandAppendIndices(nGZSceneGraph::cGeometryRange<uint16_t> *, std::vector<uint16_t> *out)
    {
        Ev(0x4012u);
        out->push_back(0);
        out->push_back(1);
        out->push_back(2);
    }

    static BoundBox *__fastcall StandGroupBounds(cBaseGeometryNode *, void *, BoundBox *out, const char *name,
                                                 nGZSceneGraph::cIGeometryDataContainer *, const float *, uint32_t link,
                                                 uint32_t group)
    {
        Ev(0x4013u);
        RecordCstr(name);
        Ev(link);
        Ev(group);
        *out = sGroupBox;
        return out;
    }

    static void __fastcall StandAddPiece(cNHoodFloraGeometryNode *, void *, cITSNHoodFloraOccupant *key,
                                         cNHoodFloraOccPiece *piece, const char *name)
    {
        Ev(0x4014u);
        Ev(key != nullptr ? 1u : 0u);
        RecordCstr(name);
        Ev(piece->VertexCount());
        Ev(uint32_t(piece->mIndices.size()));
        Ev(uint32_t(piece->mBuffers.mFlags.to_ulong()));
        RecordBox(piece->mBox);
        Ev(piece->mSource.mPtr == key ? 1u : 0u);
    }

    static void InitTables()
    {
        sContainerVt[44] = reinterpret_cast<void *>(&FakeContainer::CountGroups);
        sContainerVt[45] = reinterpret_cast<void *>(&FakeContainer::GetGroupInfo);
        sContainerVt[46] = reinterpret_cast<void *>(&FakeContainer::GetGroupVertexIndices);
        sShapeVt[53] = reinterpret_cast<void *>(&FakeShape::MaterialNameOf);
    }
};

} // namespace flora_geom_test

using namespace flora_geom_test;

// ============================================================================
// 1. Construct, Create, Destruct, DeletingDestruct (0x34d030, 0x34b210, 0x34b4e0, 0x34b7f0)
// ============================================================================
DIFF_TEST(NHoodFlora_Construct, kCreate)
{
    FloraNodeEnv env;
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origConstruct = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kConstruct);
    auto *origDestruct = ctx.Original<void(__fastcall *)(void *, void *)>(kDestruct);
    auto *origDelDtor = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kDeletingDestruct);
    shape::DeleteRecorder deletes;
    auto freedBlock = [&](const void *blk, uint32_t sz) -> uint32_t {
        for (int i = 0; i < deletes.Count(); ++i)
            if (deletes.At(i).block == blk && deletes.At(i).size == sz) return 1u;
        return 0u;
    };

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        std::mt19937 rng(seed);
        ResetLog();

        // 1. Create() -> check all 6 vtables + vbtable + initial empty state, then deleting dtor with flag 1.
        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        static constexpr uint32_t kOffsets[] = {0x00, 0x08, 0x14, 0x30, 0x40, 0x14c, 0x154};
        for (uint32_t off : kOffsets) {
            uint32_t word = 0;
            std::memcpy(&word, base + off, 4);
            Ev(vtpair::ToGame(word));
        }
        cNHoodFloraGeometryNode *node = FloraOf(base);
        Ev(node->mGroups.empty() ? 1u : 0u);
        Ev(node->mNames.empty() ? 1u : 0u);
        Ev(node->mUnidentified144.mPtr == nullptr ? 1u : 0u);

        // Populate mUnidentified144, mGroups, mNames, mBoundsByName before deleting dtor.
        CountedObj obj144;
        obj144.mTag = 144;
        obj144.mRefs = 2;
        node->mUnidentified144.mPtr = &obj144;

        TestPiece piece;
        piece.mTag = 7;
        piece.mRefCount = 2;
        cNHoodFloraGroup &grp = node->mGroups["treeGroup"];
        grp.mSources[reinterpret_cast<const void *>(0x1000)].mPtr = &piece;
        node->mNames.emplace(reinterpret_cast<const void *>(0x1000), "treeGroup");
        node->mBoundsByName["boxA"] = BoundBox{{0, 0, 0}, {1, 1, 1}};

        deletes.Begin();
        if (ours)
            A::DeletingDestruct(node, nullptr, 1);
        else
            origDelDtor(node, nullptr, 1);
        deletes.End();
        Ev(freedBlock(node, cNHoodFloraGeometryNode::kSize));
        deletes.Release();
        Ev(obj144.mRefs);
        Ev(piece.mRefCount);

        // 2. Construct on raw buffer + DeletingDestruct with flags 0, 2, 0x80000000 (no delete), and Destruct direct.
        alignas(16) uint8_t raw[cNHoodFloraGeometryNode::kSize];
        for (uint8_t &b : raw) b = uint8_t(rng());
        cNHoodFloraGeometryNode *built = ours ? A::Construct(FloraOf(raw), nullptr, 1) : origConstruct(raw, nullptr, 1);
        Ev(built == FloraOf(raw) ? 1u : 0u);
        Ev(built->mUnidentified144.mPtr == nullptr ? 1u : 0u);
        Ev(built->mGroups.empty() ? 1u : 0u);
        Ev(built->mNames.empty() ? 1u : 0u);

        CountedObj obj2;
        obj2.mTag = 244;
        obj2.mRefs = 3;
        built->mUnidentified144.mPtr = &obj2;

        const uint32_t mode = seed % 3;
        if (mode == 0) {
            if (ours)
                A::Destruct(built, nullptr);
            else
                origDestruct(built, nullptr);
        } else {
            const uint32_t flags = mode == 1 ? 0u : 0x80000002u;
            deletes.Begin();
            cNHoodFloraGeometryNode *ret = ours ? A::DeletingDestruct(built, nullptr, flags)
                                                : origDelDtor(built, nullptr, flags);
            deletes.End();
            Ev(ret == built ? 1u : 0u);
            Ev(freedBlock(built, cNHoodFloraGeometryNode::kSize));
            deletes.Release();
        }
        Ev(obj2.mRefs);

        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 30; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) {
            ctx.Fail("NHoodFlora_Construct mismatch at seed %u (orig=%zu ours=%zu)", seed, a.size(), b.size());
        }
    }
}

// ============================================================================
// 2. QueryInterface, Read, GetTypeInfo, Write (0x34d2e0, 0x2ef8a0, 0x34dd60, 0x34de50)
// ============================================================================
DIFF_TEST(NHoodFlora_Faces, kQueryInterface)
{
    FloraNodeEnv env;
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origQI = ctx.Original<bool(__fastcall *)(void *, void *, uint32_t, void **)>(kQueryInterface);
    auto *origGetTypeInfo = ctx.Original<cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *)>(kGetTypeInfo);
    auto *origWrite = ctx.Original<void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *)>(kWrite);

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        drawfx::gLog.clear();
        sgfx::gReader.Reset();
        sgfx::gWriter.Reset();
        sgfx::gReader.Version(1) // cNHoodFloraGeometryNode::Read
            .Version(4)          // cGeometryNode::Read (v4: no old part creation, no container ref)
            .Version(4)          // cObjectGraphNodeImpl::Read
            .Word(0)             // 0 extensions
            .Text("")
            .Version(0)          // cSGResource::Read
            .Text("")
            .Word(0);            // 0 parts

        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        face->AddRef(); // hold a live ref so QI+Release below does not delete the node at refcount 0
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        cNHoodFloraGeometryNode *node = FloraOf(base);

        // QueryInterface through all 6 faces and direct adapter.
        static constexpr uint32_t kFaceOffsets[] = {0x00, 0x08, 0x14, 0x40, 0x14c, 0x154};
        static constexpr uint32_t kIids[] = {cINHoodFloraGeometryNode::kIid, 0x00000001u, 0x5ba38381u, 0x0000deadu};
        for (uint32_t off : kFaceOffsets) {
            auto *unk = reinterpret_cast<cIGZUnknown *>(base + off);
            const uint32_t iid = kIids[(seed + off) % 4];
            void *out = reinterpret_cast<void *>(0xccccccccu);
            const bool ok = unk->QueryInterface(iid, &out);
            Ev(ok ? 1u : 0u);
            if (ok) {
                Ev(uint32_t(static_cast<uint8_t *>(out) - base));
                static_cast<cIGZUnknown *>(out)->Release();
            }
        }
        // Null out check & direct call.
        {
            const bool okNull = ours ? A::QueryInterface(node, nullptr, cINHoodFloraGeometryNode::kIid, nullptr)
                                     : origQI(node, nullptr, cINHoodFloraGeometryNode::kIid, nullptr);
            Ev(okNull ? 1u : 0u);
            void *out = nullptr;
            const bool okDirect = ours ? A::QueryInterface(node, nullptr, cINHoodFloraGeometryNode::kIid, &out)
                                       : origQI(node, nullptr, cINHoodFloraGeometryNode::kIid, &out);
            Ev(okDirect ? 1u : 0u);
            if (okDirect) {
                Ev(uint32_t(static_cast<uint8_t *>(out) - base));
                static_cast<cIGZUnknown *>(out)->Release();
            }
        }

        // Persist face (+8) and virtual base (+0x154): Read, GetTypeInfo, Write.
        auto *persist8 = reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
        auto *persist340 = reinterpret_cast<cIGZPersistSerializableReferent *>(base + 0x154);
        auto *reader = reinterpret_cast<ifaces::cIGZPersistReader *>(&sgfx::gReader.fake);
        auto *writer = reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake);

        (seed & 1 ? persist340 : persist8)->Read(reader);
        {
            cPersistTypeInfo info = (seed & 1 ? persist340 : persist8)->GetTypeInfo();
            RecordCstr(info.mName ? static_cast<cIGZString *>(info.mName)->ToChar() : nullptr);
            Ev(info.mTypeId);
            Ev(info.mVersion);
            if (info.mName) info.mName->Release();
        }
        // Provide a minimal container/key for cGeometryNode::Write.
        static void *sResVt[28]{};
        struct FakeRes {
            void **vt;
            static uint32_t __fastcall AddRef(void *, void *) { return 1; }
            static uint32_t __fastcall Release(void *, void *) { return 1; }
            static void __fastcall SetFlag(void *, void *, uint8_t) {}
            static cGZPersistResourceKey *__fastcall CopyKeyTo(void *, void *, cGZPersistResourceKey *k)
            {
                k->type = 0xac4f8687u;
                k->group = 0x105u;
                k->instance = 0x205u;
                k->resource = 0x305u;
                return k;
            }
        };
        static FakeRes sRes{sResVt};
        sResVt[1] = reinterpret_cast<void *>(&FakeRes::AddRef);
        sResVt[2] = reinterpret_cast<void *>(&FakeRes::Release);
        sResVt[16] = reinterpret_cast<void *>(&FakeRes::SetFlag);
        sResVt[22] = reinterpret_cast<void *>(&FakeRes::CopyKeyTo);

        static void *sContVt[12]{};
        struct FakeCont {
            void **vt;
            static uint32_t __fastcall AddRef(void *, void *) { return 1; }
            static uint32_t __fastcall Release(void *, void *) { return 1; }
            static void *__fastcall GetRes(void *, void *) { return &sRes; }
        };
        static FakeCont sCont{sContVt};
        sContVt[1] = reinterpret_cast<void *>(&FakeCont::AddRef);
        sContVt[2] = reinterpret_cast<void *>(&FakeCont::Release);
        sContVt[7] = reinterpret_cast<void *>(&FakeCont::GetRes);
        sContVt[8] = reinterpret_cast<void *>(&FakeCont::GetRes);
        node->mKey.type = 0x1000u + seed;
        node->mContainer.mPtr = reinterpret_cast<decltype(node->mContainer.mPtr)>(&sCont);

        (seed & 1 ? persist340 : persist8)->Write(writer);

        // Direct adapter calls for GetTypeInfo and Write.
        {
            cPersistTypeInfo out{};
            cPersistTypeInfo *ret =
                ours ? A::GetTypeInfo(base + 8, nullptr, &out) : origGetTypeInfo(base + 8, nullptr, &out);
            Ev(ret == &out ? 1u : 0u);
            RecordCstr(out.mName ? static_cast<cIGZString *>(out.mName)->ToChar() : nullptr);
            Ev(out.mTypeId);
            Ev(out.mVersion);
            if (out.mName) out.mName->Release();
        }
        if (ours)
            A::Write(base + 8, nullptr, writer);
        else
            origWrite(base + 8, nullptr, writer);
        node->mContainer.mPtr = nullptr;

        Ev(uint32_t(drawfx::gLog.size()));
        for (const auto &c : drawfx::gLog) {
            Ev(c.object);
            Ev(c.slot);
            RecordString(c.text);
        }

        face->Release();
        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 20; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_Faces mismatch at seed %u", seed);
    }
}

// ============================================================================
// 3. cFloraPieceNames: Compose, SetSector, Set (0x34cee0, 0x34d660, 0x34cf20)
// ============================================================================
DIFF_TEST(NHoodFlora_PieceNames, kPieceNamesSet)
{
    auto *origCompose = ctx.Original<void(__fastcall *)(cFloraPieceNames *, void *)>(kPieceNamesCompose);
    auto *origSetSector = ctx.Original<void(__fastcall *)(cFloraPieceNames *, void *, int32_t, int32_t)>(kPieceNamesSetSector);
    auto *origSet =
        ctx.Original<void(__stdcall *)(cITSNHoodFloraOccupant *, const char *, const char *, uint32_t, cFloraPieceNames *)>(
            kPieceNamesSet);

    // Route image's CRT rand (0x83c90a) to our std::rand so both sides share identical PRNG sequences.
    shape::CodePatch patchRand{0x83c90au, reinterpret_cast<const void *>(&StandState::StandRand)};

    static constexpr float kCoords[] = {-513.2f, -512.0f, -256.5f, -256.0f, -1.0f, -0.25f, 0.0f,
                                        0.5f,    1.0f,    255.9f,  256.0f,  512.0f, 777.7f};
    static constexpr uint32_t kIndexCounts[] = {0, 100, 1499, 1500, 1501, 4000};
    static const char *const kShapes[] = {"oak", "long_material_name_exceeding_sso_buffer"};
    static const char *const kGroups[] = {"leaves", "long_subset_group_name_exceeding_sso"};

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        std::srand(1000u + seed);

        FakeFloraOccupant occ;
        occ.mPos[0] = kCoords[seed % 13];
        occ.mPos[1] = kCoords[(seed * 5 + 3) % 13];
        occ.mPos[2] = 12.5f;
        const uint32_t indexCount = kIndexCounts[seed % 6];
        const char *shape = kShapes[seed % 2];
        const char *group = kGroups[(seed / 2) % 2];

        cFloraPieceNames names;
        if (ours)
            cFloraPieceNames::Set(&occ, shape, group, indexCount, &names);
        else
            origSet(&occ, shape, group, indexCount, &names);

        Ev(uint32_t(names.mSectorX));
        Ev(uint32_t(names.mSectorY));
        Ev(names.mId);
        RecordCstr(names.mName.ToChar());

        // Also test SetSector and Compose directly.
        if (ours)
            A::SetSector(&names, nullptr, int32_t(seed) - 7, int32_t(seed) * 2 - 5);
        else
            origSetSector(&names, nullptr, int32_t(seed) - 7, int32_t(seed) * 2 - 5);
        RecordCstr(names.mName.ToChar());

        names.mId = 0x1234u + seed;
        if (ours)
            A::Compose(&names, nullptr);
        else
            origCompose(&names, nullptr);
        RecordCstr(names.mName.ToChar());

        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 40; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_PieceNames mismatch at seed %u", seed);
    }
}

// ============================================================================
// 4. AddPiece, RemoveSource, Clear, ListSubsetNames (0x34b820, 0x34d380, 0x34cd53, 0x34d690)
// ============================================================================
DIFF_TEST(NHoodFlora_Container, kAddPiece)
{
    FloraNodeEnv env;
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origAddPiece = ctx.Original<void(__fastcall *)(void *, void *, cITSNHoodFloraOccupant *, cNHoodFloraOccPiece *, const char *)>(kAddPiece);
    auto *origRemove = ctx.Original<void(__fastcall *)(void *, void *, cITSNHoodFloraOccupant *)>(kRemoveSource);
    auto *origClear = ctx.Original<void(__fastcall *)(void *, void *)>(kClear);
    auto *origList = ctx.Original<bool(__fastcall *)(void *, void *, cITSNHoodFloraOccupant *, nTSSG::GeometrySubsetNames *)>(kListSubsetNames);
    auto *origDelDtor = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kDeletingDestruct);

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        cNHoodFloraGeometryNode *node = FloraOf(base);

        auto *occA = reinterpret_cast<cITSNHoodFloraOccupant *>(0x10010u);
        auto *occB = reinterpret_cast<cITSNHoodFloraOccupant *>(0x10020u);
        auto *occC = reinterpret_cast<cITSNHoodFloraOccupant *>(0x10030u);

        TestPiece pieces[4];
        for (uint32_t i = 0; i < 4; ++i) {
            pieces[i].mTag = i + 1;
            pieces[i].mRefCount = 10;
        }

        auto add = [&](cITSNHoodFloraOccupant *occ, TestPiece *p, const char *name) {
            if (ours)
                A::AddPiece(node, nullptr, occ, p, name);
            else
                origAddPiece(node, nullptr, occ, p, name);
        };

        // Add pieces across same/different groups (case-insensitive match, long names, with/without "_sub[").
        // Each (occ, group) pair is distinct here so RemoveSource (0x34d380) hits valid game state (original's
        // 0x34d380 does not check for missing source on duplicate mNames entries — ORIGINAL-BUG).
        add(occA, &pieces[0], "OakBark_sub[trunk]_sX0_sY0_id0x0");
        add(occB, &pieces[1], "oakbark_sub[trunk]_sX0_sY0_id0x0"); // case-insensitive same group
        add(occA, &pieces[2], "VeryLongMaterialNameExceedingSixteenChars_sub[leaves]_sX1_sY2_id0x0");
        add(occA, &pieces[3], "NoSeparatorName");

        Ev(uint32_t(node->mGroups.size()));
        Ev(uint32_t(node->mNames.size()));
        for (const auto &g : node->mGroups) {
            RecordString(g.first);
            Ev(g.second.mDirty ? 1u : 0u);
            Ev(uint32_t(g.second.mSources.size()));
        }

        // ListSubsetNames for occA, occC (none), and pre-populated vector.
        {
            nTSSG::GeometrySubsetNames list;
            if (seed & 1) {
                nTSSG::GeometrySubsetName pre;
                pre.mName = "pre";
                pre.mMaterial = "preMat";
                list.push_back(pre);
            }
            const bool rA = (seed & 2) ? face->ListSubsetNames(occA, &list)
                                       : (ours ? A::ListSubsetNames(face, nullptr, occA, &list)
                                               : origList(face, nullptr, occA, &list));
            Ev(rA ? 1u : 0u);
            Ev(uint32_t(list.size()));
            for (const auto &item : list) {
                RecordCstr(item.mName.c_str());
                RecordCstr(item.mMaterial.c_str());
                Ev(item.mValue);
            }

            nTSSG::GeometrySubsetNames emptyList;
            const bool rC = face->ListSubsetNames(occC, &emptyList);
            Ev(rC ? 1u : 0u);
            Ev(uint32_t(emptyList.size()));
        }

        // RemoveSource: occA (leaves occB in OakBark group, erases the other two groups!), then occC (no-op).
        if (seed & 4)
            face->RemoveSource(occA);
        else if (ours)
            A::RemoveSource(face, nullptr, occA);
        else
            origRemove(face, nullptr, occA);

        face->RemoveSource(occC);
        Ev(uint32_t(node->mGroups.size()));
        Ev(uint32_t(node->mNames.size()));
        for (const auto &g : node->mGroups) {
            RecordString(g.first);
            Ev(uint32_t(g.second.mSources.size()));
        }

        // Also test replacing same piece (no-op) and different piece (Release old) in AddPiece before Clear.
        add(occB, &pieces[1], "OakBark_sub[trunk]_sX0_sY0_id0x0");
        add(occB, &pieces[3], "OakBark_sub[trunk]_sX0_sY0_id0x0");

        // Clear via vtable (exercises vtordisp thunk 0x34cd53) or direct body (0x34cd60).
        if (seed & 8)
            face->Clear();
        else if (ours)
            A::Clear(face, nullptr);
        else
            origClear(face, nullptr);

        Ev(uint32_t(node->mGroups.size()));
        Ev(uint32_t(node->mNames.size()));
        for (uint32_t i = 0; i < 4; ++i) Ev(pieces[i].mRefCount);

        if (ours)
            A::DeletingDestruct(node, nullptr, 1);
        else
            origDelDtor(node, nullptr, 1);
        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 24; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_Container mismatch at seed %u", seed);
    }
}

// ============================================================================
// 5. Rebuild, UpdateBounds, UpdateGroup, PassGroups, MakeDeviceBuffers, FillVertices, FillIndices
//    (0x34c9a0, 0x34cdb0, 0x34cdf0, 0x34c860, 0x34cb30, 0x34d190, 0x34d0c0)
// ============================================================================
DIFF_TEST(NHoodFlora_Rebuild, kRebuild)
{
    FloraNodeEnv env;
    RebuildWorld::InitTables();
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origRebuild = ctx.Original<void(__fastcall *)(void *, void *)>(kRebuild);
    auto *origUpdateBounds = ctx.Original<void(__fastcall *)(void *, void *)>(kUpdateBounds);
    auto *origUpdateGroup = ctx.Original<void(__fastcall *)(void *, void *, cNHoodFloraGroup *)>(kUpdateGroup);
    auto *origPassGroups = ctx.Original<void(__fastcall *)(void *, void *, uint32_t *, uint32_t *)>(kPassGroups);
    auto *origMakeBuffers = ctx.Original<void(__fastcall *)(void *, void *, uint32_t, uint32_t)>(kMakeDeviceBuffers);
    auto *origFillVerts =
        ctx.Original<void(__fastcall *)(void *, void *, cNHoodFloraGroup *, uint8_t *, cIVertexFormat *, uint32_t)>(
            kFillVertices);
    auto *origFillIdx =
        ctx.Original<void(__fastcall *)(void *, void *, cNHoodFloraGroup *, uint16_t *, uint32_t)>(kFillIndices);
    auto *origDelDtor = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kDeletingDestruct);

    // Stand in for non-virtual shared callees on both sides.
    shape::StandIn sDev{0x18ae40u, &nGZGraphic4::GetCurrentDeviceCached, &RebuildWorld::StandGetDevice};
    shape::StandIn sCom{0x1ae18du, &GZCOM, &RebuildWorld::StandGzCom};
    shape::StandIn sFmt{0x3bba30u, &nTSSG::LotGeometryVertexFormat, &RebuildWorld::StandMakeFormat};
    shape::StandIn sReset{0xa419e0u, &cGeometryNode::ResetDeviceState, &RebuildWorld::StandResetDeviceState};

    // Patch virtual slots (5, 6, 52, 53, 54) on both the game vtable and our vtable.
    void **const gameVt = GameAddress<void *>(0xdb9bc4u);
    void **const ourVt = vtpair::OurTable(0xdb9bc4u);
    VtablePatch vNot1{gameVt, 5, reinterpret_cast<void *>(&RebuildWorld::StandNotify)};
    VtablePatch vNot2{ourVt, 5, reinterpret_cast<void *>(&RebuildWorld::StandNotify)};
    VtablePatch vAsk1{gameVt, 6, reinterpret_cast<void *>(&RebuildWorld::StandAsk)};
    VtablePatch vAsk2{ourVt, 6, reinterpret_cast<void *>(&RebuildWorld::StandAsk)};
    VtablePatch vBnd1{gameVt, 52, reinterpret_cast<void *>(&RebuildWorld::StandComputeBounds)};
    VtablePatch vBnd2{ourVt, 52, reinterpret_cast<void *>(&RebuildWorld::StandComputeBounds)};
    VtablePatch vAdd1{gameVt, 53, reinterpret_cast<void *>(&RebuildWorld::StandAddGroup)};
    VtablePatch vAdd2{ourVt, 53, reinterpret_cast<void *>(&RebuildWorld::StandAddGroup)};
    VtablePatch vCpy1{gameVt, 54, reinterpret_cast<void *>(&RebuildWorld::StandCopyElement)};
    VtablePatch vCpy2{ourVt, 54, reinterpret_cast<void *>(&RebuildWorld::StandCopyElement)};

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        std::memset(RebuildWorld::sVertexLock, 0xaa, sizeof(RebuildWorld::sVertexLock));
        std::memset(RebuildWorld::sIndexLock, 0x55, sizeof(RebuildWorld::sIndexLock));
        for (int i = 0; i < 3; ++i) {
            RebuildWorld::sVFormats[i].refs = 5;
            RebuildWorld::sHeldObjs[i].mTag = 50 + i;
            RebuildWorld::sHeldObjs[i].mRefs = 5;
        }

        // Select path: 0=empty, 1=no device, 2=not ready, 3=reset fail, 4=vtx create fail, 5=idx create fail,
        // 6=non-char* throw escapes, 7=indexTotal==0 (no unlock), 8=full success + direct helpers.
        const uint32_t path = seed % 9;
        RebuildWorld::sHasDevice = (path != 1);
        RebuildWorld::sDeviceReady = (path != 2);
        RebuildWorld::sResetOk = (path != 3);
        RebuildWorld::sVertexCreateResult = (path == 4) ? 0 : (path == 6 ? 2 : 1);
        RebuildWorld::sIndexCreateResult = (path == 5) ? 0 : 1;
        RebuildWorld::sStreamCount = (seed & 1) ? 1u : 0u;
        RebuildWorld::sStreamSize = 16;
        RebuildWorld::sElementCount = 1 + (seed % 3);
        RebuildWorld::sBoundsElsewhere = (seed & 2) != 0;
        RebuildWorld::sReturnBox = BoundBox{{-1.0f, -2.0f, -3.0f}, {4.0f, 5.0f, 6.0f}};

        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        cNHoodFloraGeometryNode *node = FloraOf(base);

        // Pre-populate held arrays/records/subsets/boxes so Rebuild clears them.
        node->mIndexArray.mPtr = &RebuildWorld::sHeldObjs[0];
        node->mVertexArray.mPtr = &RebuildWorld::sHeldObjs[1];
        node->mSecondStreamArray.mPtr = &RebuildWorld::sHeldObjs[2];
        if (seed & 4) node->mBoundingBoxes.resize(1);

        TestPiece p0, p1;
        p0.mTag = 10;
        p1.mTag = 11;
        p0.mRefCount = 10;
        p1.mRefCount = 10;
        p0.mBuffers.mPositions.resize(3);
        p1.mBuffers.mPositions.resize(2);
        p0.mBuffers.mFlags = std::bitset<7>(1);
        p1.mBuffers.mFlags = std::bitset<7>(2);
        p0.mBox = BoundBox{{0, 0, 0}, {2, 2, 2}};
        p1.mBox = BoundBox{{-1, 1, 0}, {3, 4, 5}};
        if (path != 7) {
            p0.mIndices = {0, 1, 2};
            p1.mIndices = {0xfffe, 0xffff, 1, 2}; // tests odd/even & 0xffff carry
        }

        if (path != 0) {
            cNHoodFloraGroup &g1 = node->mGroups["groupDirty"];
            g1.mDirty = true;
            g1.mFormat.mPtr = reinterpret_cast<cIVertexFormat *>(&RebuildWorld::sVFormats[0]);
            g1.mSources[reinterpret_cast<const void *>(0x10)].mPtr = &p0;
            g1.mSources[reinterpret_cast<const void *>(0x20)].mPtr = &p1;

            cNHoodFloraGroup &g2 = node->mGroups["groupClean"];
            g2.mDirty = false;
            g2.mVertexCount = 5;
            g2.mIndexCount = 0;
            g2.mBox = BoundBox{{1, 1, 1}, {2, 2, 2}};
            g2.mFormat.mPtr = reinterpret_cast<cIVertexFormat *>(&RebuildWorld::sVFormats[1]);
            g2.mSources[reinterpret_cast<const void *>(0x30)].mPtr = &p0;
        }

        bool caughtInt = false;
        try {
            if (seed & 8)
                node->Rebuild();
            else if (ours)
                A::Rebuild(node, nullptr);
            else
                origRebuild(node, nullptr);
        } catch (int x) {
            caughtInt = true;
            Ev(0x3999u);
            Ev(uint32_t(x));
        }
        Ev(caughtInt ? 1u : 0u);
        Ev(node->mRenderInfo.mElementCount);
        RecordBox(node->mRenderInfo.mBox);
        Ev(uint32_t(node->mBoundingBoxes.size()));
        Ev(node->mBoundsInfo);
        Ev(uint32_t(node->mBoundsRecords == node->mBoundingBoxes.data()));
        if (!node->mBoundingBoxes.empty()) {
            BoundBox bb;
            std::memcpy(&bb, node->mBoundingBoxes.data(), sizeof bb);
            RecordBox(bb);
        }
        for (int i = 0; i < 3; ++i) Ev(RebuildWorld::sHeldObjs[i].mRefs);
        for (int i = 0; i < 32; ++i) Ev(RebuildWorld::sVertexLock[i]);
        for (int i = 0; i < 12; ++i) Ev(RebuildWorld::sIndexLock[i]);

        // Also test direct calls to UpdateBounds, UpdateGroup, PassGroups, MakeDeviceBuffers, FillVertices, FillIndices.
        if (path == 8) {
            auto &g = node->mGroups["groupDirty"];
            g.mDirty = true;
            if (ours) {
                A::UpdateGroup(node, nullptr, &g);
                A::UpdateBounds(node, nullptr);
                uint32_t vt = 4, it = 2;
                A::PassGroups(node, nullptr, &vt, &it);
                Ev(vt);
                Ev(it);
                A::FillVertices(node, nullptr, &g, RebuildWorld::sVertexLock, g.mFormat.mPtr, 0);
                A::FillIndices(node, nullptr, &g, RebuildWorld::sIndexLock, 0);
                A::MakeDeviceBuffers(node, nullptr, vt, it);
            } else {
                origUpdateGroup(node, nullptr, &g);
                origUpdateBounds(node, nullptr);
                uint32_t vt = 4, it = 2;
                origPassGroups(node, nullptr, &vt, &it);
                Ev(vt);
                Ev(it);
                origFillVerts(node, nullptr, &g, RebuildWorld::sVertexLock, g.mFormat.mPtr, 0);
                origFillIdx(node, nullptr, &g, RebuildWorld::sIndexLock, 0);
                origMakeBuffers(node, nullptr, vt, it);
            }
            for (int i = 0; i < 12; ++i) Ev(RebuildWorld::sIndexLock[i]);
        }

        // Clear raw test pointers before dtor so test-owned TestPiece isn't destroyed via heap delete.
        node->mGroups.clear();
        node->mIndexArray.mPtr = nullptr;
        node->mVertexArray.mPtr = nullptr;
        node->mSecondStreamArray.mPtr = nullptr;
        if (ours)
            A::DeletingDestruct(node, nullptr, 1);
        else
            origDelDtor(node, nullptr, 1);
        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 36; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_Rebuild mismatch at seed %u (path %u)", seed, seed % 9);
    }
}

// ============================================================================
// 6. BuildPieces (0x34bcd0)
// ============================================================================
DIFF_TEST(NHoodFlora_BuildPieces, kBuildPieces)
{
    FloraNodeEnv env;
    BuildPiecesWorld::InitTables();
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origBuildPieces = ctx.Original<void(__fastcall *)(
        void *, void *, cITSNHoodFloraOccupant *, nGZSceneGraph::cIShape *, nGZSceneGraph::cIGeometryDataContainer *,
        const float *)>(kBuildPieces);
    auto *origDelDtor = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kDeletingDestruct);

    shape::StandIn sFill{0x3bbf30u, &nTSSG::FillLotGeometryBuffers, &BuildPiecesWorld::StandFillBuffers};
    shape::StandIn sSet{kPieceNamesSet, &cFloraPieceNames::Set, &BuildPiecesWorld::StandSetNames};
    shape::StandIn sIdx{0x314290u, &nTSSG::AppendIndexRange, &BuildPiecesWorld::StandAppendIndices};
    shape::StandIn sAdd{kAddPiece, &cNHoodFloraGeometryNode::AddPiece, &BuildPiecesWorld::StandAddPiece};

    void **const gameVt = GameAddress<void *>(0xdb9bc4u);
    void **const ourVt = vtpair::OurTable(0xdb9bc4u);
    VtablePatch vGb1{gameVt, 55, reinterpret_cast<void *>(&BuildPiecesWorld::StandGroupBounds)};
    VtablePatch vGb2{ourVt, 55, reinterpret_cast<void *>(&BuildPiecesWorld::StandGroupBounds)};

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        BuildPiecesWorld::sCountCalls = 0;
        BuildPiecesWorld::sGroupCount = seed % 4; // 0, 1, 2, 3
        BuildPiecesWorld::sShrinkAfter = (seed % 7 == 0) ? 1u : 100u;
        BuildPiecesWorld::sBufferCount = 2;
        BuildPiecesWorld::sGroupBox = BoundBox{{-1.5f, 0.0f, 2.0f}, {3.5f, 4.0f, 5.0f}};
        static const char *const kNames[] = {"trunk", "leaves", "branch", "roots"};
        for (uint32_t i = 0; i < 4; ++i) {
            BuildPiecesWorld::sGroups[i] = {i, 0, 100u * (i + 1), i % 2, 0, kNames[i], 0};
        }

        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        cNHoodFloraGeometryNode *node = FloraOf(base);

        FakeFloraOccupant occ;
        occ.mTag = 42;
        occ.mRefs = 5;
        cITSNHoodFloraOccupant *src = (seed % 5 == 0) ? nullptr : static_cast<cITSNHoodFloraOccupant *>(&occ);
        float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 10, 20, 30, 1};
        auto *shape = reinterpret_cast<nGZSceneGraph::cIShape *>(&BuildPiecesWorld::sShape);
        auto *cont = reinterpret_cast<nGZSceneGraph::cIGeometryDataContainer *>(&BuildPiecesWorld::sContainer);

        if (ours)
            A::BuildPieces(node, nullptr, src, shape, cont, matrix);
        else
            origBuildPieces(node, nullptr, src, shape, cont, matrix);

        Ev(occ.mRefs);

        if (ours)
            A::DeletingDestruct(node, nullptr, 1);
        else
            origDelDtor(node, nullptr, 1);
        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 24; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_BuildPieces mismatch at seed %u", seed);
    }
}

// ============================================================================
// 7. AddSource (0x34c3b1 / 0x34c3c0)
// ============================================================================
DIFF_TEST(NHoodFlora_AddSource, kAddSource)
{
    FloraNodeEnv env;
    auto *origCreate = ctx.Original<cINHoodFloraGeometryNode *(__cdecl *)()>(kCreate);
    auto *origAddSource =
        ctx.Original<bool(__fastcall *)(void *, void *, cITSNHoodFloraOccupant *, uint32_t)>(kAddSource);
    auto *origDelDtor = ctx.Original<cNHoodFloraGeometryNode *(__fastcall *)(void *, void *, uint32_t)>(kDeletingDestruct);

    // Fake cITSSGSystem in owned static ts2_rva_10cc458.
    static void *sSgVt[80]{};
    sSgVt[23] = reinterpret_cast<void *>(&StandState::SgFindModel);
    sSgVt[66] = reinterpret_cast<void *>(&StandState::SgGetSeasonManager);
    struct FakeSg {
        void **vt;
    } fakeSg{sSgVt};

    void *const savedSg = ts2_rva_10cc458;
    struct RestoreSg {
        void *saved;
        ~RestoreSg() { ts2_rva_10cc458 = saved; }
    } restoreSg{savedSg};

    shape::StandIn sFirst{0x3bc4d0u, &nTSSG::FirstShapeOfSubtree, &StandState::StandFirstShape};
    shape::StandIn sCont{0xaebc70u, &nGZSceneGraph::FillGeometryContainer, &StandState::StandFillContainer};
    shape::StandIn sBuild{kBuildPieces, &cNHoodFloraGeometryNode::BuildPieces, &StandState::StandBuildPieces};

    static constexpr float kRotations[] = {0.0f, 45.0f, 90.0f, 180.0f, -60.0f, 270.0f, 360.0f};

    auto run = [&](bool ours, uint32_t seed) -> std::vector<uint32_t> {
        ResetLog();
        ts2_rva_10cc458 = &fakeSg;

        StandState::sModelObj.mTag = 100;
        StandState::sShapeObj.mTag = 101;
        StandState::sContainerObj.mTag = 102;

        // Paths: 0=GetModelName fails, 1=FindModel null, 2=FirstShape null, 3=FillContainer null, 4+=full success.
        const uint32_t path = seed % 8;
        FakeProduct product;
        product.mRefs = 5;
        product.mHasResource = (seed & 1) != 0;
        product.mResourceGroup = 0x7f123456u + seed;

        FakeFloraOccupant occ;
        occ.mTag = 77;
        occ.mHasModelName = (path != 0);
        occ.mModelName = (seed & 2) ? "treeOak_cres" : "long_neighborhood_flora_model_name_cres";
        occ.mProduct = (seed & 4) ? &product : nullptr;
        occ.mPos[0] = float(int(seed) - 10) * 12.5f;
        occ.mPos[1] = float(int(seed) * 3 - 20) * 4.25f;
        occ.mPos[2] = 3.5f;
        occ.mRotation = kRotations[seed % 7];

        StandState::sReturnModel = (path != 1);
        StandState::sReturnShape = (path != 2);
        StandState::sReturnContainer = (path != 3);
        StandState::sSeason.mChange = (seed & 8) != 0;

        // Test high-byte junk on useSeason (0x100 = false, 0x201 = true).
        const uint32_t useSeasonWord = (seed % 3 == 0) ? 0x00000100u : ((seed % 3 == 1) ? 0x00000201u : 0u);

        cINHoodFloraGeometryNode *face = ours ? cNHoodFloraGeometryNode::Create() : origCreate();
        auto *base = reinterpret_cast<uint8_t *>(face) - kFaceOffset;
        cNHoodFloraGeometryNode *node = FloraOf(base);
        StandState::sExpectedNode = node;

        // Call via vtable (exercises vtordisp thunk 0x34c3b1) or direct body (0x34c3c0).
        bool ret = false;
        if (seed & 16)
            ret = face->AddSource(&occ, (useSeasonWord & 0xff) != 0);
        else if (ours)
            ret = A::AddSource(face, nullptr, &occ, useSeasonWord);
        else
            ret = origAddSource(face, nullptr, &occ, useSeasonWord);

        Ev(ret ? 1u : 0u);
        Ev(product.mRefs);
        Ev(StandState::sModelObj.mRefs);
        Ev(StandState::sShapeObj.mRefs);
        Ev(StandState::sContainerObj.mRefs);

        if (ours)
            A::DeletingDestruct(node, nullptr, 1);
        else
            origDelDtor(node, nullptr, 1);
        return gLocalEvents;
    };

    for (uint32_t seed = 0; seed < 32; ++seed) {
        ++ctx.cases;
        auto a = run(false, seed);
        auto b = run(true, seed);
        if (a != b) ctx.Fail("NHoodFlora_AddSource mismatch at seed %u (path %u)", seed, seed % 8);
    }
}
