// nTSSG::cLotSkirt's render groups (lane 261112r, row LT1a3; see sg/cLotSkirt.h): the sea's reflection 0x2f7740 and
// the visibility filter its viewer draws through.
#include "sg/cLotSkirt.h"

#include "compgeom/ConvexMath.h" // X87Pick, Negated
#include "compgeom/Rigid.h"      // Dot87
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "misc/X87.h"
#include "rz/RZUnknownBase.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/StaticGetters.h"    // GZCOM
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"      // BindNamedBuilderItems
#include "sg/SgSystemService.h"  // GetCachedStateService
#include "sg/cIViewerRefNode.h"
#include "sg/cPoolManager.h"
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cShapeRefNode.h"            // cShapeRange
#include "sg/cITSSGSystem.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

namespace {

namespace convex = nGZCompGeom::convex;
using nGZSceneGraph::cIBoundedNode;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cIViewerRefNodeRecursive;
using nGZSceneGraph::cShapeRange;

constexpr uint32_t kSettingsId = 0x0ac1887e, kSettingsIid = 0x4bb0d269;
constexpr char kWaterReflectionText[] = "nhoodWaterReflection";     // verified 0xdb30dc
constexpr char kOceanReflectionText[] = "enableOceanReflection";    // verified 0xdb7500
constexpr char kSeaText[] = "lotSkirtSea";                          // verified 0xdb7518
constexpr char kSeaPlainText[] = "lotSkirtSeaNoReflection";         // verified 0xdb74d8
constexpr char kSkyboxText[] = "lotSkirtReflectionSkybox";          // verified 0xdb6154
constexpr char kReflectedText[] = "VisibleInWaterReflection";       // verified 0xdb34f4
constexpr char kPropsText[] = "Props";                              // verified 0xdb076c
// Sits in .data (0xffebc8..0xffebd0); verified read-only via xrefs (5 read sites, 0 writers).
constexpr float kUpNormal[3] = {0.0f, 0.0f, 1.0f};

constexpr uint32_t kViewerClass = 0x0c152b8e, kViewerIid = 0x0c152b84; // cViewerRefNodeRecursive
constexpr uint32_t kFilterIid = 0x8a67504e;                            // cIVisibilityQueryFilter
constexpr uint32_t kRenderableIid = 0x1c585e30;                        // cIRenderableNode

constexpr uint32_t kSeaTestArg = 0x80;
constexpr uint32_t kPlaneFlags = 5;
constexpr uint32_t kReflectionRenderType = 9;
constexpr uint32_t kNodeFlagFlagged = 4;

// The viewer's visibility filter (the original's cRenderGroupsVisibilityQueryFilter in an anonymous namespace; 0x14
// bytes, vtables 0xdb7444 / 0xdb7460, made only by ConfigureOceanReflection): a renderable node is drawn when its layer bits
// meet mVisible, or, when its flag 4 is set, mFlagged.
class cSeaFilter : public rz::cRZUnknown, public nGZSceneGraph::cIVisibilityQueryFilter {
public:
    cSeaFilter(uint32_t visible, uint32_t flagged) : mVisible(visible), mFlagged(flagged) {}

    // 0x263950 (shared with three other classes; the face's thunk 0x2fbadf): the filter's interface id gets the face
    // written and counted, but the answer is still cRZUnknown's (riid 1 only).
    // ORIGINAL-BUG: asked for the filter's own id it says no, having written and counted the face.
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid == kFilterIid) {
            *out = static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(this);
            AddRef();
        }
        return rz::cRZUnknown::QueryInterface(riid, out);
    }
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }   // 0x146a50 (face 0x2f717d)
    uint32_t Release() override { return rz::cRZUnknown::Release(); } // 0x1f9aa0 (face 0x2fbf50)

    // 0x2fc110 (ret 8).
    bool Accept(cIBoundedNode *node, void *) override
    {
        void *renderableRaw = nullptr;
        bool drawn = false;
        if (node->QueryInterface(kRenderableIid, &renderableRaw)) {
            auto *const renderable = static_cast<cIRenderableNode *>(renderableRaw);
            uint32_t state[2];
            renderable->GetLayerState(state); // the local is read, not the returned pointer
            if (state[0] & mVisible) drawn = true;
            else if (node->GetFlags() & kNodeFlagFlagged) drawn = (state[0] & mFlagged) != 0;
        }
        if (renderableRaw) static_cast<cIRenderableNode *>(renderableRaw)->Release();
        return drawn;
    }

    uint32_t mVisible; // +0xc
    uint32_t mFlagged; // +0x10
};
static_assert(offsetof(cSeaFilter, mVisible) == 0xc && offsetof(cSeaFilter, mFlagged) == 0x10 &&
                  sizeof(cSeaFilter) == 0x14,
              "cSeaFilter layout");

uint8_t ReadBool(void *settings, const char *name, uint8_t fallback)
{
    GZServiceString key(name);
    gz::AnyBoolean value(fallback);
    As<ifaces::cIGZPropertySetString>(settings)->GetPropertyValue(&key, static_cast<cIGZAny *>(&value));
    return value.mValue;
}

uint32_t BitOf(const char *group)
{
    // shl takes the count mod 32.
    return 1u << (nGZSceneGraph::RenderGroupRegistry()->BitOfName(group) & 31);
}

// The sea's first shape (its shape-reference node's slot 93 range).
// ORIGINAL-BUG: the range is not checked: with no shapes (all null) the null first is read (0x2f7aea / 0x2f7b33).
cIGZUnknown *FirstSeaShape(nGZSceneGraph::cIShapeRefNode *shapes)
{
    const cShapeRange range = shapes->GetShapes();
    return reinterpret_cast<cIGZUnknown *>(*range.mFirst);
}

} // namespace

// 0x2f7740.
void cLotSkirt::ConfigureOceanReflection()
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    auto *const sg = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const reflections = static_cast<cIPoolManager *>(sg->GetPoolManager());
    const bool waterReflections = reflections->CausticsEnabled();
    // ORIGINAL-BUG: the settings are not checked (0x2f7808): without them the read faults.
    const uint8_t water = ReadBool(settings.mObject, kWaterReflectionText, 1);
    const uint8_t ocean = ReadBool(settings.mObject, kOceanReflectionText, 0);
    auto *const baseLot =
        static_cast<cITSBaseLotInfo *>(static_cast<cITSLotInfo *>(mLotTerrain)->GetBaseLotInfo());
    const bool lotSea = baseLot->HasFlags(kSeaTestArg);
    const uint8_t reflecting = ocean && water && mHasSea && waterReflections && lotSea;

    // The viewer is re-read at each use (a callee may change it), as the original does; where the original uses a value
    // read earlier, so does this.
    const auto viewer = [this] { return static_cast<cIViewerRefNodeRecursive *>(mSeaViewer); };
    if (mSeaReflecting != reflecting) {
        auto *const group = mRenderGroup.Get();
        mSeaReflecting = reflecting;
        if (group) {
            const char *const name = reflecting ? kSeaText : kSeaPlainText;
            cIViewerRefNodeRecursive *const held = viewer();
            if (reflecting) {
                if (!held) {
                    cIGZCOM *const com = GZCOM();
                    if (auto *const old = static_cast<cIGZUnknown *>(mSeaViewer)) {
                        mSeaViewer = nullptr;
                        old->Release();
                    }
                    com->GetClassObject(kViewerClass, kViewerIid, &mSeaViewer);
                    // ORIGINAL-BUG: the viewer is not checked (0x2f792e): a refused create faults here.
                    viewer()->SetBoundFlag(true);

                    // The plane through the skirt terrain's height less the lot terrain's along the normal (x87: the
                    // skirt's height stored as a float, the lot's subtracted from it, the difference stored as a float).
                    const float skirtHeight = static_cast<cITSNHoodTerrain *>(mSkirtTerrain)->GetWaterLevel();
                    const double lotHeight = static_cast<cITSLotInfo *>(mLotTerrain)->GetElevation();
                    const double diff = (skirtHeight != skirtHeight && lotHeight != lotHeight)
                                            ? convex::X87Pick(skirtHeight, lotHeight)
                                            : x87::Rounded(double(skirtHeight) - lotHeight);
                    float plane[4] = {kUpNormal[0], kUpNormal[1], kUpNormal[2], 0.0f};
                    const float point[3] = {0.0f, 0.0f, static_cast<float>(diff)};
                    // The sign is flipped by bits (xorps), a NaN's too.
                    plane[3] = convex::Negated(static_cast<float>(nGZCompGeom::Dot87(kUpNormal, point)));

                    viewer()->SetBoundAndPlane(mSeaShapes, plane, kPlaneFlags);
                    viewer()->SetRenderType(kReflectionRenderType);
                    viewer()->SetMaterialCount(1);
                    viewer()->SetMaterial(0, kSkyboxText);
                    viewer()->RemoveLayerBits(0xffffffffu);
                    viewer()->AddLayer(kReflectedText);
                    const uint32_t visible = BitOf(kReflectedText);
                    const uint32_t flagged = BitOf(kPropsText);
                    cSeaFilter *const filter = new cSeaFilter(visible, flagged);
                    viewer()->SetVisibilityFilter(filter ? static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(filter) : nullptr);
                }
                void *const builder = mSeaBuilder; // read before the shapes here, after them below
                nGZSceneGraph::BindNamedBuilderItems(name, static_cast<cIGZUnknown *>(builder),
                                                     FirstSeaShape(mSeaShapes));
                mRenderGroup
                    ->AddChild(static_cast<cICompositionTreeNode *>(mSeaViewer)); // both re-read
            } else {
                // The viewer is kept (not released): a later enable adds it back.
                if (held) group->RemoveChild(held);
                cIGZUnknown *const first = FirstSeaShape(mSeaShapes);
                nGZSceneGraph::BindNamedBuilderItems(name, static_cast<cIGZUnknown *>(mSeaBuilder), first);
            }
        }
    }
    settings.ReleaseObject();
}

} // namespace nTSSG
