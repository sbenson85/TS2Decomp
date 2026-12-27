// The standard action tool's questions (src/ts/StandardActionQueries.h). Built for size, as the original is.
#include "ts/StandardActionQueries.h"

#include "compgeom/Linear3.h"
#include "ts/cTSUserToolObjectForSale.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cDataListExtension.h"
#include "sg/cITSSGSystem.h"
#include "sg/cQueryStrategyManager.h"
#include "ts/ObjectParts.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSString.h"
#include "ts/cTSWeatherInfo.h"
#include "ui/cTSWinSceneGraph.h"

#include <cfloat>
#include <cstring>

using ifaces::cITSPerson;

namespace standardaction {

namespace {

// Person data 0x3d; families from 32000 on are not households (townies, service sims).
constexpr uint32_t kFamilyNumberField = 0x3d;
constexpr int16_t kFirstSpecialFamily = 32000;

constexpr uint32_t kSnow = 1; // cITSWeatherInfo::GetAccumulationType

// The object id (GUID) of the sign.
constexpr uint32_t kOutOfStockSignId = 0xf06cfe3c;

constexpr uint32_t kNamedAttribute = 0x6a;
constexpr uint16_t kNamedBit = 1u << 0;

constexpr uint32_t kAskedWithShift = 0x2000; // state flag

constexpr uint32_t kObjectClickedMessage = 0xc0;

// Entry 1: there is nothing to do; 2: this is the selected sim.
constexpr uint32_t kStringIid = 0x089b7dc8;
constexpr uint32_t kInterfaceTextGroup = 0x7fa7dc7c;
constexpr uint32_t kNothingToDoTable = 0x9f;

// The label that goes before the name of a sold-out article.
constexpr uint32_t kCatalogTextGroup = 0x7f606c7a;
constexpr uint16_t kOutOfStockTable = 0x91;
constexpr uint16_t kOutOfStockEntry = 0x20;

// The data list on a lot imposter's node, and its entry with the lot's number.
constexpr const char kLotDataList[] = "LotData";
constexpr const char kLotIdName[] = "LotId";

} // namespace

// 0x68c554
cITSPerson *__cdecl SelectedPerson() { return TSGlobals()->GetObjectTable()->GetSelectedPerson(); }

// 0x54b300
bool __cdecl HasHouseholdNumber(cITSPerson *person)
{
    const auto family = static_cast<int16_t>(person->GetPersonData(kFamilyNumberField, 1));
    return family > 0 && family < kFirstSpecialFamily;
}

// 0x68c58d
bool __cdecl HasDeepSnow()
{
    const cRZAutoRefCount<cITSWeatherInfo> weather(static_cast<cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo()));
    return weather && weather->GetAccumulationType() == kSnow && weather->GetAccumulationLevel() > 1;
}

// 0x68bf4c
bool __cdecl PickLotImposter(const int32_t *mousePos, float *point, cITSWinSceneGraph *win, uint32_t iid, void **lot)
{
    if (!win) return false;
    auto *const scene = static_cast<nGZSceneGraph::cISceneNode *>(win->GetRootSceneNode());
    if (!scene) return false;

    nGZCompGeom::Ray3 mouse;
    nGZCompGeom::cRay3 ray(*win->ScreenToWorldRay(&mouse, mousePos[0], mousePos[1]));
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    auto *const strategies = static_cast<nTSSG::cIQueryStrategyManager *>(system->GetQueryStrategyManager());
    if (!strategies) return false;
    const cRZAutoRefCount<nGZSceneGraph::cINearerIntersectionQueryStrategy> strategy(
        strategies->GetNearer400Excluding760104());

    float distance = FLT_MAX;
    const cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> hit(
        reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(scene->SceneRayCast(&distance, strategy.Get(), &ray)));
    for (cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> node(hit); node; node = node->GetParent()) {
        cRZAutoRefCount<nGZSceneGraph::cIDataListExtension> data;
        if (!node->FindExtension(nGZSceneGraph::cIDataListExtension::kIid, data.AsPPVoid(), nullptr)) continue;
        if (std::strcmp(data->GetListName(), kLotDataList) != 0) continue;
        int32_t lotId = 0;
        if (!data->GetSint32(kLotIdName, &lotId)) continue;
        auto *const found = static_cast<cIGZUnknown *>(TSGlobals()->GetNeighborhood()->GetLot(lotId));
        if (!found) continue;
        const nGZCompGeom::Vec3 where = ray.PointAt(distance);
        std::memcpy(point, &where, sizeof(where));
        return found->QueryInterface(iid, lot);
    }
    return false;
}

// 0x68d975
int16_t __cdecl CreateMarker(uint8_t flags)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const definitions = As<cITSObjectFolder>(globals->GetObjectDefTable());
    void *definition;
    if (flags & kMarkerInPool) {
        definition = definitions->FindObject45();
    } else if (flags & kMarkerInOpenAir) {
        definition = definitions->FindObject46();
    } else if (flags & kMarkerOnRoad) {
        definition = definitions->FindObject47();
    } else {
        definition = definitions->FindObject44();
    }
    return definition ? globals->GetObjectTable()->CreateObject(definition, 0, 0, 0) : 0;
}

// 0x68c601
bool __cdecl IsOutOfStockSign(ifaces::cTSObject *candidate)
{
    return candidate->GetObjectInfo()->GetLinkedInfo()->GetDataId() == kOutOfStockSignId;
}

// 0x68c56a
bool __cdecl IsNamedToPlayer(ifaces::cTSObject *candidate)
{
    return (candidate->GetAttribute(kNamedAttribute) & kNamedBit) != 0 || IsOutOfStockSign(candidate);
}

// 0x68c18f
bool __cdecl DescribeOutOfStock(ifaces::cTSObject *sign, cIGZString *text)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const article = static_cast<ifaces::cTSObject *>(globals->GetObjectTable()->FindObject(sign->GetOwnerWord(0)));
    if (!article) return false;
    cTSString label;
    label.Construct(kOutOfStockTable, kOutOfStockEntry, kCatalogTextGroup, cTSString::kStringTableType);
    cITSCatalog *const catalog = globals->GetCatalog();
    ifaces::TokenObjectInfo *const info = article->GetObjectInfo();
    if (!info) return false;
    auto *const product = static_cast<cITSProductObject *>(catalog->FindObject(info->GetLinkedInfo()));
    if (!product) return false;
    text->Sprintf("%s  %s", label.AsInterface()->ToChar(), product->GetNameText());
    return true;
}

// 0x68bea2
bool __cdecl DescribePrice(ifaces::cTSObject *article, cIGZString *text)
{
    if (!article || !article->IsSlotBlocked1B()) return false;
    const int32_t price = article->GetTableEntry1OrField12();
    const int32_t wholesale = article->GetTableEntry2OrField12();
    cRZString level;
    cTSUserToolObjectForSale::DescribePriceLevel(price, wholesale, &level);
    text->Sprintf("%s: %s", level.ToChar(), UIMakeMoneyString(price)->ToChar());
    return true;
}

// 0x68da51
bool __cdecl GetNothingToDoText(bool isSelectedPerson, cIGZString **text)
{
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    const uint32_t entry = isSelectedPerson ? 2 : 1;
    const cGZPersistResourceKey key = {cTSString::kStringTableType, kInterfaceTextGroup, kNothingToDoTable << 16 | entry, 0};
    if (*text) (*text)->Release();
    void *found = nullptr;
    const bool isFound = static_cast<uint8_t>(resources->GetResource(key, kStringIid, &found, 0, 0)) != 0;
    *text = static_cast<cIGZString *>(found);
    return isFound;
}

// 0x68dcae
void __cdecl SetAskedWithShift(ifaces::cTSObject *clicked, bool shiftHeld)
{
    const uint32_t flags = clicked->GetStateFlags() & 0xffff;
    clicked->SetStateFlags(shiftHeld ? flags | kAskedWithShift : flags & ~kAskedWithShift);
}

// 0x68dc28
void __cdecl SetAskedWithShiftOnParts(ifaces::cTSObject *clicked, bool shiftHeld)
{
    if (!clicked->ForwardsPrimitives()) {
        SetAskedWithShift(clicked, shiftHeld);
        return;
    }
    for (objectparts::PartRef part = objectparts::LeadPart(clicked); part; part = part->GetNextHost())
        SetAskedWithShift(part->GetMainObject(), shiftHeld);
}

// 0x68daa9
void __cdecl SendObjectClicked(ifaces::cTSObject *clicked, ifaces::cTSObject *marker)
{
    const cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kObjectClickedMessage);
    message->SetData1(clicked ? static_cast<int16_t>(clicked->GetObjectId()) : 0);
    if (marker) message->SetData2(static_cast<int16_t>(marker->GetObjectId()));
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
}

} // namespace standardaction
