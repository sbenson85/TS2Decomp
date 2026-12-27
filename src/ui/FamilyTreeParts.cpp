// The free functions of the family tree window (src/ui/FamilyTreeParts.h).
#include "ui/FamilyTreeParts.h"

#include "gz/cGZWin.h"
#include "gz/cGZWinGrid.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cIGZVariant.h"
#include "ts/UserTools.h"
#include "ts/cTSFamilyRelationship.h"
#include "ui/cGZWinDragAndDropManager.h"

#include <algorithm>

namespace family_tree {

void Unite(cGZRect &area, const cGZRect &other) { wingrid::UniteRects(&area, area, other); }

bool Overlap(const cGZRect &a, const cGZRect &b) { return cTSUserToolPlaceLotHelpers::RectsOverlapStrict(&a, &b); }

bool Contains(const std::list<uint32_t> &ids, uint32_t id)
{
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

void EraseFirst(std::list<uint32_t> &ids, uint32_t id)
{
    const auto found = std::find(ids.begin(), ids.end(), id);
    if (found != ids.end()) ids.erase(found);
}

int32_t __cdecl GetAgeBand(int32_t age)
{
    for (const int32_t band : {kToddler, kUnusedBand, kChild, kTeen, kAdult}) {
        if (age <= band) return band;
    }
    return kElder;
}

void __cdecl SetConnectorId(ifaces::cIGZWin *window, uint32_t imageId)
{
    if (!window) return;
    switch (imageId) {
    case kUpperToLeft:
    case kLowerToRight:
    case kUpperToRight:
    case kLowerToLeft:
        window->SetID(kCornerId);
        break;
    case kVerticalLine:
        window->SetID(kVerticalLineId);
        break;
    case kLineAbove:
    case kLineBelow:
        window->SetID(kHorizontalLineId);
        break;
    default:
        break;
    }
}

bool __cdecl CopyTies(cITSFamilyRelationship *source, cITSFamilyRelationship *target)
{
    if (!source || !target) return false;
    for (const FamilyTieType type : {kFamilyTieSpouse, kFamilyTieMother, kFamilyTieFather}) {
        uint16_t sim = 0;
        if (source->GetTie(type, &sim)) target->SetTie(type, sim);
    }
    SimIdVector sims;
    if (source->GetSiblings(&sims)) {
        for (const uint16_t sibling : sims) target->SetTie(kFamilyTieSibling, sibling);
        sims.clear();
    }
    if (source->GetChildren(&sims)) {
        for (const uint16_t child : sims) target->SetTie(kFamilyTieChild, child);
    }
    return true;
}

bool __cdecl GetWindowUint32(ifaces::cIGZWin *window, uint32_t propertyId, uint32_t *out)
{
    if (!window) return false;
    cRZAutoRefCount<cIGZVariant> value;
    return window->GetProperty(propertyId, value.AsPPVoid()) && value->GetValUint32(out);
}

ScopedRef *__fastcall AcquireDragAndDropManager(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(cGZWinDragAndDropManager::kServiceId, cIGZWinDragAndDropManager::kIid,
                                    &ref->mObject);
    }
    return ref;
}

bool __stdcall DeliverMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    return window && window->DoMessage(message);
}

bool __stdcall DeliverNewMessage(ifaces::cIGZWin *window, uint32_t id, uint32_t param1, uint32_t param2,
                                 uint32_t param3)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return DeliverMessage(window, &message);
}

bool __cdecl UniteChildArea(cIGZWin *, uint32_t, void *child, void *context)
{
    auto &area = *static_cast<cGZRect *>(context);
    const cGZRect &childArea = AreaOf(As<ifaces::cIGZWin>(child));
    if (area == cGZRect{}) {
        area = childArea;
    } else {
        Unite(area, childArea);
    }
    return true;
}

bool __cdecl MoveToOrigin(cIGZWin *, uint32_t, void *child, void *context)
{
    const auto &area = *static_cast<const cGZRect *>(context);
    auto *const window = As<cIGZWin>(child);
    window->MoveTo(window->GetLeft() - area.left, window->GetTop() - area.top);
    return true;
}

bool __cdecl CenterInParent(cIGZWin *parent, uint32_t, void *child, void *context)
{
    const auto &area = *static_cast<const cGZRect *>(context);
    auto *const window = As<cIGZWin>(child);
    const int32_t dx = (parent->GetWidth() - (area.right - area.left)) / 2;
    const int32_t dy = (parent->GetHeight() - (area.bottom - area.top)) / 2;
    window->MoveTo(window->GetLeft() + dx, window->GetTop() + dy);
    return true;
}

bool __cdecl RaiseWithId(cIGZWin *, uint32_t, void *child, void *context)
{
    auto *const window = As<cIGZWin>(child);
    if (window->GetID() == *static_cast<const uint32_t *>(context)) {
        window->SetFlag(cGZWin::kFlagRaisable, 1);
        window->MoveToEnd();
        window->SetFlag(cGZWin::kFlagRaisable, 0);
    }
    return true;
}

} // namespace family_tree
