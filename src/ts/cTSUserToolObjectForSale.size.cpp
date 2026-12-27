// The tool that puts objects up for sale (src/ts/cTSUserToolObjectForSale.h). Built for size, as the original is.
#include "ts/cTSUserToolObjectForSale.h"

#include "game/vtable.h"
#include "gz/FpuPrecision.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/cObject.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/ObjectParts.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObject.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#include <cmath>

using Object = ifaces::cTSObject;
using objectparts::PartRef;

namespace {

constexpr uint32_t kCursorArrow = 1;

// Asks the mode for a tool: data 1 is the tool's class id, data 2 what it is to use.
constexpr uint32_t kMessageChooseTool = 0xac4dffc4;
constexpr uint32_t kObjectTool = 0x492def1c;

// An object's trees.
constexpr char kIsSellableTree[] = "CT - Is Sellable?";
constexpr char kWholesalePriceTree[] = "CT - Custom Wholesale Price";
constexpr char kIsDisplayEmptyTree[] = "CT - Is Display Empty";
constexpr char kToggleSellBitTree[] = "Debug - Toggle Sell Bit";

// An object's attributes.
constexpr uint32_t kDrawModeAttribute = 0x47;
constexpr uint32_t kWholesaleAttribute = 0x69; // what the business paid for it
constexpr uint32_t kSaleAttribute = 0x6a;      // the flags below
constexpr uint32_t kForSale = 1;
constexpr uint32_t kOutOfStockFlag = 2;

constexpr uint32_t kNotForSaleField = 0x3c; // of its attribute table
constexpr uint32_t kNotForSale = 1;

// Fields of its definition.
constexpr uint32_t kFunctionSortField = 0x28;
constexpr int32_t kSurfaces = 2;
constexpr uint32_t kFunctionSubsortField = 0x5e;
constexpr int32_t kOtherSurfaces = 0x20;

constexpr int32_t kHighlightDrawMode = 6;
constexpr int32_t kTreeKind = 0x13; // cTSObject::ObjectKind; its leaves hide the highlight

constexpr uint32_t kStockExpense = 6; // the expense report's category

constexpr uint32_t kPriceLevels = 7;

struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry, uint32_t group) { Construct(table, entry, group, kStringTableType); }
};

int32_t TooltipStyle() { return ts2_rva_10dd368; }
cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// Runs the object's tree of the name about itself: the answer of CallTree, false without such a tree.
bool RunOwnTree(Object *subject, const char *name)
{
    cITSObject *const self = As<cITSObject>(subject);
    cITSBehavior *const trees = self->GetTreeOwner();
    cRZString treeName(name);
    const auto treeId = static_cast<uint16_t>(trees->FindTree(&treeName, false, false));
    if (!treeId) return false;
    const uint16_t id = self->GetObjectId();
    return self->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(trees), id, treeId, id, 3, nullptr, 0, 0);
}

// What the active family pays for something of the price.
int32_t FamilyPrice(int32_t price)
{
    auto *const state = As<cITSGameStateController>(TSGlobals()->GetGameStateController());
    auto *const family = state ? As<cITSFamily>(state->GetActiveFamily()) : nullptr;
    return family ? family->ScaleByLotModifiers(price) : price;
}

// The object, or the main object of the lead part of a multi-tile one.
Object *LeadObject(Object *part)
{
    PartRef tracker;
    if (!part->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return part;
    ifaces::ObjectTrackerHost *const lead = tracker->GetLeadHost();
    return lead ? lead->GetMainObject() : part;
}

} // namespace

void cTSUserToolObjectForSale::ModelHold::Assign(nTSSG::cIObject *model)
{
    if (model == mModel) return;
    if (model) static_cast<cIEdithObjectAggregate *>(model)->AddRef();
    nTSSG::cIObject *const old = mModel;
    mModel = model;
    if (old) static_cast<cIEdithObjectAggregate *>(old)->Release();
}

// 0x6b338b
cTSUserToolObjectForSale::cTSUserToolObjectForSale() : mHasTarget(false) { cTSUserToolObjectForSale::SetButtonMask(1); }

// 0x6b33ce
cTSUserToolObjectForSale::~cTSUserToolObjectForSale() noexcept = default;

// 0x6b34eb
cIGZUnknown *__cdecl cTSUserToolObjectForSale::Create() { return new cTSUserToolObjectForSale; }

// 0x6b351d
uint32_t cTSUserToolObjectForSale::UnidentifiedSlot15() { return kClassId; }

// 0x6b3406
void cTSUserToolObjectForSale::OnActivateTool()
{
    if (mSceneGraphWin) SetCursor(kSaleCursor);
}

// 0x6b34a7
void cTSUserToolObjectForSale::OnDeactivateTool()
{
    if (!mSceneGraphWin) return;
    // ORIGINAL-BUG: 0x6b34b0: the target is let go of without Unhighlight, so it keeps the highlight.
    mTarget.Assign(nullptr);
    mHasTarget = false;
    SetCursor(kCursorArrow);
}

// 0x6ae134
void cTSUserToolObjectForSale::UnidentifiedSlot50()
{
    OnDeactivateTool();
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMessageChooseTool);
    message->SetData1(kObjectTool);
    message->SetData2(0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// ---- the mouse ----

// 0x6b38c9
void cTSUserToolObjectForSale::OnEventDown(const int32_t *pos)
{
    UpdateTarget(pos[0], pos[1]);
    if (mHasTarget) SetCursor(kSaleCursor);
}

// 0x6b38f7
void cTSUserToolObjectForSale::OnEventUp(const int32_t *pos)
{
    cTSUserToolBuyBuild::OnEventUp(pos);
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget) return;
    Object *const object = LeadObject(mTarget->GetOwner());
    if (!IsSellable(object)) return;

    const uint16_t before = object->GetAttribute(kSaleAttribute);
    if (!(before & kOutOfStockFlag)) {
        const bool wasForSale = (before & kForSale) != 0;
        if (wasForSale && IsTooDearToKeep(object)) {
            RemoveAllTooltips();
            cTSUserToolBuyBuild::ShowErrorTooltip(false);
            return;
        }

        const int32_t price = object->GetDefinitionField12();
        uint16_t arguments[4] = {static_cast<uint16_t>(Toolbar()->Zoom()),
                                 static_cast<uint16_t>(FamilyPrice(WholesalePrice(price))), 0, 0};
        object->RunTreeByName(object->GetTreeOwner(), object->GetObjectId(), const_cast<char *>(kToggleSellBitTree),
                              arguments, 0, 0, 0);

        const uint16_t after = object->GetAttribute(kSaleAttribute);
        auto *const simulator = static_cast<cITSSimulator *>(GetCachedSimulator());
        if (after == before) {
            if (!wasForSale) ShowHint(kNotSellable);
        } else if (after & kForSale) {
            RemoveAllTooltips();
            ShowPrice(object);
            if (!HasOwnWholesalePrice(object)) ToWholesale(object, object->GetDefinitionField12(), simulator, !mSuppressUndoCost);
        } else {
            RemoveAllTooltips();
            if (!mSuppressUndoCost && !HasOwnWholesalePrice(object))
                ToFullPrice(object, object->GetDefinitionField12(), simulator);
        }
    }
    SetCursor(kSaleCursor);
    // ORIGINAL-BUG: 0x6b3b99: the target is still highlighted and held; when the mouse is over another object the next time it
    // is looked at, Unhighlight does nothing and the highlight stays.
    mHasTarget = false;
}

// 0x6b3ba9
void cTSUserToolObjectForSale::OnEventMove(const int32_t *pos)
{
    UpdateTarget(pos[0], pos[1]);
    if (!mHasTarget) {
        RemoveAllTooltips();
        SetCursor(kSaleCursor);
        return;
    }
    if (!mButtonDown) SetCursor(kSaleCursor);

    Object *const object = mTarget->GetOwner();
    const uint16_t sale = object->GetAttribute(kSaleAttribute);
    if (sale & kOutOfStockFlag) {
        ShowHint(kOutOfStock);
    } else if (sale & kForSale) {
        RemoveAllTooltips();
        if (IsTooDearToKeep(object)) cTSUserToolBuyBuild::ShowErrorTooltip(false);
        else ShowPrice(object);
    } else if (!IsSellable(object)) {
        ShowHint(kNotSellable);
    } else if (IsDisplay(object) && IsEmptyDisplay(object)) {
        ShowHint(kNoContents);
    } else {
        RemoveAllTooltips();
    }
}

bool cTSUserToolObjectForSale::IsTooDearToKeep(Object *object)
{
    const int32_t price = object->GetDefinitionField12();
    return !UserToolBuyBuildHelpers::CanAfford(price - FamilyPrice(WholesalePrice(price))) && !mSuppressUndoCost;
}

void cTSUserToolObjectForSale::ShowHint(Hint hint)
{
    constexpr uint16_t kTable = 0x91;
    constexpr uint32_t kGroup = 0x7f606c7a;
    RemoveAllTooltips();
    ShowTooltipAtLastMouse(TableText(kTable, hint, kGroup).AsInterface(), TooltipStyle());
}

void cTSUserToolObjectForSale::ShowPrice(Object *object)
{
    cRZString text;
    DescribePrice(object, &text);
    ShowTooltipAtLastMouse(&text, TooltipStyle());
}

// ---- the target ----

// 0x6b3e8d
void cTSUserToolObjectForSale::UpdateTarget(int32_t x, int32_t y)
{
    float point[3];
    nTSSG::cIObject *const model = PickObjectNear(x, y, point, nullptr);
    if (model != mTarget.Get()) {
        Unhighlight();
        mTarget.Assign(model);
    }
    mHasTarget = static_cast<bool>(mTarget);
    Highlight();
}

bool cTSUserToolObjectForSale::IsTargetSellable() const
{
    return mHasTarget && mTarget && mTarget->GetOwner() && IsSellable(mTarget->GetOwner());
}

// 0x6b3414
void cTSUserToolObjectForSale::Unhighlight()
{
    if (!IsTargetSellable()) return;
    Object *const object = mTarget->GetOwner();
    mTarget->LoadAttribute47();
    mTarget->SetDrawMode(static_cast<int16_t>(object->GetAttribute(kDrawModeAttribute)));
    if (object->ObjectKind() == kTreeKind) mTarget->SetTreeHidden(true, false);
}

// 0x6b3e23
void cTSUserToolObjectForSale::Highlight()
{
    if (!IsTargetSellable()) return;
    mTarget->SetDrawMode(kHighlightDrawMode);
    if (mTarget->GetOwner()->ObjectKind() == kTreeKind) mTarget->SetTreeHidden(false, false);
}

// ---- what an object says of its sale ----

// 0x6b371e
bool __cdecl cTSUserToolObjectForSale::IsSellable(Object *object)
{
    ifaces::AttributeTable *const attributes = object->GetAttributeTable();
    if (attributes && (attributes->GetMarginAttribute(kNotForSaleField) & kNotForSale)) return false;
    return !RunOwnTree(object, kIsSellableTree) || object->GetArgument(0) == 1;
}

// 0x6b3690
bool __cdecl cTSUserToolObjectForSale::IsDisplay(Object *object)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return false;
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return false;
    auto *const selector = static_cast<ifaces::cITSObjectSelector *>(
        definitions->FindRecord(object->GetObjectInfo()->GetLinkedInfo()->GetDataId()));
    if (!selector) return false;
    ifaces::cITSObjectDefinition *const definition = selector->GetDefinition();
    if (!definition) return false;

    int32_t sort;
    int32_t subsort;
    return definition->TryGetField(kFunctionSortField, &sort) && definition->TryGetField(kFunctionSubsortField, &subsort) &&
           sort == kSurfaces && subsort == kOtherSurfaces;
}

// 0x6b3808
bool __cdecl cTSUserToolObjectForSale::IsEmptyDisplay(Object *object) { return RunOwnTree(object, kIsDisplayEmptyTree); }

// 0x6b35cf
bool __cdecl cTSUserToolObjectForSale::HasOwnWholesalePrice(Object *object) { return RunOwnTree(object, kWholesalePriceTree); }

// 0x6b3523
bool __cdecl cTSUserToolObjectForSale::DescribePrice(Object *object, cRZString *text)
{
    if (!object || !(object->GetAttribute(kSaleAttribute) & kForSale)) return false;
    const int32_t price = object->GetTableEntry1OrField12();
    const int32_t wholesale = object->GetTableEntry2OrField12();
    cRZString level;
    DescribePriceLevel(price, wholesale, &level);
    text->Sprintf("%s: %s", level.ToChar(), UIMakeMoneyString(price)->ToChar());
    return true;
}

// 0x54cda0
void __cdecl cTSUserToolObjectForSale::DescribePriceLevel(int32_t price, int32_t wholesale, cRZString *text)
{
    constexpr uint16_t kTable = 0x12d;
    constexpr uint32_t kGroup = 0x7fa7dc7c;

    const ScopedLuaPrecision precision;
    uint16_t level = 1;
    for (; level <= kPriceLevels; ++level) {
        const double factor = business_ui::PriceLevelFactor(level);
        // DEVIATION(domain): the original rounds by adding 1.5 * 2^23 (0x54ce17), which is off for results from 2^22 on; no
        // price gets there.
        if (price == std::lrint(static_cast<float>(factor * wholesale))) break;
    }
    *text = *TableText(kTable, level, kGroup).AsInterface();
}

// ---- the wholesale price ----

// 0x6b3dc7
void __cdecl cTSUserToolObjectForSale::ToWholesale(Object *object, int32_t price, cITSSimulator *simulator, bool refund)
{
    const int32_t paid = FamilyPrice(PriceForLotBusiness(price));
    object->SetAttribute(kWholesaleAttribute, static_cast<uint32_t>(paid));
    if (refund) simulator->Spend(kStockExpense, paid - price);
}

// 0x6b34c9
void __cdecl cTSUserToolObjectForSale::ToFullPrice(Object *object, int32_t price, cITSSimulator *simulator)
{
    simulator->Spend(kStockExpense, price - static_cast<int16_t>(object->GetAttribute(kWholesaleAttribute)));
}
