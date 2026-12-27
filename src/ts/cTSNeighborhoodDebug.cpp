// cTSNeighborhood: RunLotResetCommands (slot 17, 0x479cd0), lane EG.
#include "ts/cTSNeighborhood.h"
#include "game/game.h"
#include "game/vtable.h"

#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "ifaces/GscObjectTable.h"
#include "ifaces/SGDebugDraw.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSNHoodTerrain.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cTSSGSystem.h"
#include "ifaces/cTSSimulator.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cNHoodTerrain.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodConstants.h"

#include <set>
#include <string>
#include <vector>

namespace {
constexpr char kResetLotText[] = "reset lot";
constexpr uint32_t kSgSystemIdA = 0x9a353ce8;
constexpr uint32_t kSgSystemIdB = 0xfa353cdb;
constexpr char kArchMaterial[] = "RelationshipArchGreen";
constexpr char kDefaultHighlightMaterial[] = "DefaultLotHighlight";
constexpr float kCellSize = 10.0f;                 // 0xda8658
constexpr float kHalf = 0.5f;                      // 0xd9c694
constexpr float kArchDrop = 2.0f;                  // 0xd9c69c: the arch ends sit this far below the terrain
constexpr float kArchWidth = 1.0f;
constexpr uint32_t kArchSegments = 8;
constexpr uint32_t kArchArg7 = 0x20;
constexpr float kArchAngle = 45.0f;

// The vectors the family and neighbour managers fill: blocks of the game's allocator service.
using FamilyIdVector = std::vector<int16_t, GZServiceAllocator<int16_t>>;
using NeighborIdVector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

using nTSSG::NHoodTerrainRect;
struct Point3 {
    float x, y, z;
};

NHoodTerrainRect BoundsOf(void *lot)
{
    int32_t corners[4];
    static_cast<cITSLotInfo *>(lot)->GetBounds(corners);
    return {corners[0], corners[1], corners[2], corners[3]};
}
ifaces::cTSSGSystem *SgSystem()
{
    return As<ifaces::cTSSGSystem>(CachedServiceGetter<ts2_rva_10cc458, kSgSystemIdA, kSgSystemIdB>());
}

// The neighbourhood's drawn terrain, where a lot's highlight lies. The scene graph's generated interface still calls it a
// render id registry: the ids are the keys AddLotTerrain answers.
nTSSG::cINHoodTerrain *DrawnTerrain() { return As<nTSSG::cINHoodTerrain>(SgSystem()->GetRenderIdRegistry()); }

bool HasDrawnTerrain() { return SgSystem() && DrawnTerrain(); }

// The terrain's height at a cell (cITSNHoodTerrain slot 10; an x87 float result).
float HeightAt(void *terrain, int32_t x, int32_t y) { return As<ifaces::cITSNHoodTerrain>(terrain)->GetHeightAt(x, y); }

// The class of `c`, whose slot 54 takes the text "reset lot" and four zeros, and who calls 0x479cd0: xrefs.py finds
// only the vtable entry 0xdc9c24.
class UnidentifiedLotResetTarget {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void UnidentifiedSlot22() = 0;
    virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0;
    virtual void UnidentifiedSlot25() = 0;
    virtual void UnidentifiedSlot26() = 0;
    virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0;
    virtual void UnidentifiedSlot29() = 0;
    virtual void UnidentifiedSlot30() = 0;
    virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0;
    virtual void UnidentifiedSlot33() = 0;
    virtual void UnidentifiedSlot34() = 0;
    virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0;
    virtual void UnidentifiedSlot37() = 0;
    virtual void UnidentifiedSlot38() = 0;
    virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0;
    virtual void UnidentifiedSlot41() = 0;
    virtual void UnidentifiedSlot42() = 0;
    virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0;
    virtual void UnidentifiedSlot45() = 0;
    virtual void UnidentifiedSlot46() = 0;
    virtual void UnidentifiedSlot47() = 0;
    virtual void UnidentifiedSlot48() = 0;
    virtual void UnidentifiedSlot49() = 0;
    virtual void UnidentifiedSlot50() = 0;
    virtual void UnidentifiedSlot51() = 0;
    virtual void UnidentifiedSlot52() = 0;
    virtual void UnidentifiedSlot53() = 0;
    virtual void UnidentifiedSlot54(cRZString *text, uint32_t, uint32_t, uint32_t, uint32_t) = 0;
};
} // namespace

void cTSNeighborhood::RunLotResetCommands(void *a, void *b, void *c)
{
    As<ifaces::GscObjectTable>(a)->ResetObjectAndNotify(0);
    auto *const simulator = As<ifaces::cTSSimulator>(b);
    simulator->SetDateTime(static_cast<uint16_t>(ts_neighborhood_constants::NewFamilyStartHour()), 0, -1, -1, -1, -1);
    simulator->ResetSimulationState();
    simulator->ResetTime(1);
    cRZString text(kResetLotText);
    static_cast<UnidentifiedLotResetTarget *>(c)->UnidentifiedSlot54(&text, 0, 0, 0, 0);
}

namespace {
// The centre of a lot's bounds in world units, at the terrain height of its first corner minus the drop.
Point3 LotCentre(void *terrain, const NHoodTerrainRect &rect)
{
    Point3 at;
    at.x = static_cast<float>(rect.maxX - rect.minX) * kCellSize * kHalf + static_cast<float>(rect.minX) * kCellSize;
    at.y = static_cast<float>(rect.maxY - rect.minY) * kCellSize * kHalf + static_cast<float>(rect.minY) * kCellSize;
    at.z = HeightAt(terrain, rect.minX, rect.minY) - kArchDrop;
    return at;
}
} // namespace

void cTSNeighborhood::HighlightLot(int32_t number, const char *material)
{
    const auto known = mPlain.find(static_cast<uint32_t>(number));
    if (known != mPlain.end()) {
        if (HasDrawnTerrain()) DrawnTerrain()->RemoveLotTerrain(known->second);
        mPlain.erase(known);
    }
    void *lot = GetLot(number);
    if (!lot) return;
    const NHoodTerrainRect bounds = BoundsOf(lot);
    if (!HasDrawnTerrain()) return;
    nTSSG::cINHoodTerrain *terrain = DrawnTerrain();
    const cRZString name(material ? material : kDefaultHighlightMaterial);
    mPlain[static_cast<uint32_t>(number)] = terrain->AddLotTerrain(&bounds, 0.0f, &name, static_cast<uint32_t>(number));
}

void cTSNeighborhood::DebugDrawFamilyArches(void *family)
{
    UnregisterRenderIds();
    ifaces::SGDebugDraw *draw = SgSystem()->GetDebugDraw();
    if (!draw || !family) return;
    draw->Begin();
    cITSGlobals *app = TSGlobals();
    void *terrain;
    void *home;
    void *families;
    if (app && (terrain = app->GetNeighborhoodTerrain()) != nullptr &&
        (home = GetLot(static_cast<int32_t>(As<ifaces::cITSFamily>(family)->GetHomeLot()))) != nullptr) {
        const Point3 from = LotCentre(terrain, BoundsOf(home));
        families = app->GetFamilyManager(); // the family manager
        if (families) {
            std::set<uint32_t> lots; // the home lots of the families the relatives belong to
            FamilyIdVector familyIds;
            As<ifaces::cITSFamilyManager>(families)->GetFamilyIds(&familyIds);
            NeighborIdVector relatives;
            void *neighbors = app->GetNeighborManager(); // the neighbour manager
            if (!neighbors) {
                draw->End();
                return;
            }
            As<ifaces::cITSNeighborManager>(neighbors)->CollectRelatedIds(family, &relatives, 1);
            for (uint32_t relative : relatives) {
                for (int16_t id : familyIds) {
                    auto *const other = As<ifaces::cITSFamilyManager>(families)->GetFamily(static_cast<uint32_t>(id));
                    if (other && other->HasMemberId(relative)) {
                        lots.insert(other->GetHomeLot());
                        break;
                    }
                }
            }
            for (uint32_t number : lots) {
                if (void *lot = GetLot(static_cast<int32_t>(number))) {
                    const Point3 to = LotCentre(terrain, BoundsOf(lot));
                    draw->DrawArch(const_cast<Point3 *>(&from), to.x, to.y, to.z, kArchMaterial, kArchWidth,
                                   kArchSegments, kArchArg7, kArchAngle);
                    HighlightLot(static_cast<int32_t>(number), nullptr);
                }
            }
        }
    }
    draw->End();
}

// ---- adapters (the RVA hooks; src/hook/tables/cTSNeighborhood.cpp): next to the bodies they inline ----

using Adapters = cTSNeighborhoodAdapters;

void __fastcall Adapters::RunLotResetCommands(Self *self, void *, void *a, void *b, void *c)
{
    [[msvc::forceinline_calls]] self->Self::RunLotResetCommands(a, b, c);
}

void __fastcall Adapters::HighlightLot(Self *self, void *, int32_t number, const char *material)
{
    [[msvc::forceinline_calls]] self->Self::HighlightLot(number, material);
}

void __fastcall Adapters::DebugDrawFamilyArches(Self *self, void *, void *family)
{
    [[msvc::forceinline_calls]] self->Self::DebugDrawFamilyArches(family);
}
