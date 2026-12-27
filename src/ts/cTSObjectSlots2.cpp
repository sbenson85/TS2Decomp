// Primary-vtable slots of cTSObject, second batch (field map and conventions: src/ts/cTSObject.h). Slot and field names are tentative.
#include "game/vtable.h"
#include "ts/cTSObject.h"
#include "ts/cTSRouteManager.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/FootprintPlacer.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h" // CachedRouteManager
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSObjectErrorText.h"
#include "ts/cTSObjectHeld.h"

#include <cstdint>

using namespace tsobject_held;

namespace {

constexpr uint32_t kHelperInterfaceId = 0xaae90adb;
constexpr size_t kAttrPlacementFlag = 0x62;

// ---- Local interface views for external collaborators without canonical headers ----

#define TSOBJ2_PAD_SLOT(n) virtual void UnidentifiedSlot##n() = 0
#define TSOBJ2_PAD_10(base) \
    TSOBJ2_PAD_SLOT(base##0); TSOBJ2_PAD_SLOT(base##1); TSOBJ2_PAD_SLOT(base##2); TSOBJ2_PAD_SLOT(base##3); \
    TSOBJ2_PAD_SLOT(base##4); TSOBJ2_PAD_SLOT(base##5); TSOBJ2_PAD_SLOT(base##6); TSOBJ2_PAD_SLOT(base##7); \
    TSOBJ2_PAD_SLOT(base##8); TSOBJ2_PAD_SLOT(base##9)

// The cIEdithObject face (cTSObject +0x74; simantics/cEdithObject.h) as QuerySpatialFacingNotch (0x540fc0) calls it: slot
// 10 lists the object's components.
class EdithHelperSource : public cIGZUnknown {
public:
    TSOBJ2_PAD_SLOT(3); TSOBJ2_PAD_SLOT(4); TSOBJ2_PAD_SLOT(5); TSOBJ2_PAD_SLOT(6);
    TSOBJ2_PAD_SLOT(7); TSOBJ2_PAD_SLOT(8); TSOBJ2_PAD_SLOT(9);
    virtual void FillHelpers(HeldRefList *list) = 0; // slot 10
};

// cITSSimSystem (GetCachedSingletonC; ts/cTSSimSystem.h) as 0x5290e0 and 0x543ae0 call it: the tree location string (slot
// 27) and the texts that tell where an object may be placed (slots 33-38, cIGZStrings).
class SimSystemTextView : public cIGZUnknown {
public:
    TSOBJ2_PAD_SLOT(3); TSOBJ2_PAD_SLOT(4); TSOBJ2_PAD_SLOT(5); TSOBJ2_PAD_SLOT(6);
    TSOBJ2_PAD_SLOT(7); TSOBJ2_PAD_SLOT(8); TSOBJ2_PAD_SLOT(9);
    TSOBJ2_PAD_10(1);
    TSOBJ2_PAD_SLOT(20); TSOBJ2_PAD_SLOT(21); TSOBJ2_PAD_SLOT(22); TSOBJ2_PAD_SLOT(23);
    TSOBJ2_PAD_SLOT(24); TSOBJ2_PAD_SLOT(25); TSOBJ2_PAD_SLOT(26);
    virtual cIGZString *GetTreeLocation() = 0; // slot 27
    TSOBJ2_PAD_SLOT(28); TSOBJ2_PAD_SLOT(29);
    TSOBJ2_PAD_SLOT(30); TSOBJ2_PAD_SLOT(31); TSOBJ2_PAD_SLOT(32);
    virtual uint8_t GetPlacementListStart(void *text) = 0;                    // slot 33
    virtual uint8_t GetPlacementListSeparator(void **out) = 0;                   // slot 34
    virtual uint8_t GetPlacementFlagText(uint32_t bit, void **out) = 0;               // slot 35
    virtual uint8_t GetPlacementKindText(uint32_t kind, void **out) = 0;             // slot 36
    virtual uint8_t GetSinglePlacementFlagText(uint32_t bit, void *text) = 0;         // slot 37
    virtual uint8_t GetSinglePlacementKindText(uint32_t kind, void *text) = 0;       // slot 38
};

// An object slot (class 0xfba4da53, cITSObjectSlot 0xfba4da4d; ts/cTSSlot.h) as CollectSelectedTargets (0x543ae0) calls it:
// slot 11 (GetMaskForKind) maps a placement kind to its bit.
class ObjectSlotView : public cIGZUnknown {
public:
    TSOBJ2_PAD_SLOT(3); TSOBJ2_PAD_SLOT(4); TSOBJ2_PAD_SLOT(5); TSOBJ2_PAD_SLOT(6);
    TSOBJ2_PAD_SLOT(7); TSOBJ2_PAD_SLOT(8); TSOBJ2_PAD_SLOT(9);
    TSOBJ2_PAD_SLOT(10);
    virtual uint32_t MaskForKind(uint32_t kind) = 0; // slot 11
};

// The text CollectSelectedTargets (0x543ae0) adds to (*target), a cIGZString: slot 19 appends another.
class PlacementTextView : public cIGZUnknown {
public:
    TSOBJ2_PAD_SLOT(3); TSOBJ2_PAD_SLOT(4); TSOBJ2_PAD_SLOT(5); TSOBJ2_PAD_SLOT(6);
    TSOBJ2_PAD_SLOT(7); TSOBJ2_PAD_SLOT(8); TSOBJ2_PAD_SLOT(9);
    TSOBJ2_PAD_SLOT(10); TSOBJ2_PAD_SLOT(11); TSOBJ2_PAD_SLOT(12); TSOBJ2_PAD_SLOT(13);
    TSOBJ2_PAD_SLOT(14); TSOBJ2_PAD_SLOT(15); TSOBJ2_PAD_SLOT(16); TSOBJ2_PAD_SLOT(17);
    TSOBJ2_PAD_SLOT(18);
    virtual void Append(void *object) = 0; // slot 19
};

#undef TSOBJ2_PAD_10
#undef TSOBJ2_PAD_SLOT

} // namespace

// Slot 325, 0x540fc0 (ret 4; meaning tentative: ask the first helper for a value, or the default facing offset). The sibling of vf324.
uint32_t cTSObject::QuerySpatialFacingNotch(uint32_t a)
{
    HeldRef helper;
    HeldRefList list;
    auto *const sub = reinterpret_cast<EdithHelperSource *>(static_cast<cIEdithObject *>(this));
    sub->FillHelpers(&list);
    const uint32_t count = static_cast<uint32_t>(list.mLast - list.mFirst);
    for (uint32_t i = 0; i < count; ++i) {
        auto *const entry = static_cast<cIGZUnknown *>(list.mFirst[i]);
        void **const out = helper.Renew();
        if (entry->QueryInterface(kHelperInterfaceId, out)) {
            auto *const found = static_cast<nTSSG::cISpatialDataSource *>(helper.Get());
            // `a` stays uint32_t to match ifaces::cTSObject::QuerySpatialFacingNotch (slot 325) and cTSObject.h.
            return static_cast<uint32_t>(found->GetNodeFacing(reinterpret_cast<const char *>(a)));
        }
    }
    // No helper: facing 0 as a notch offset.
    return static_cast<uint32_t>(simgeom::FacingToNotchOffset(0));
}

// Slot 261, 0x5290e0 (ret 4; meaning tentative: describe the tree sim's current error). The error code is the tree
// sim's slot 17 (sub-object at +4, a signed word); its text comes from TreeErrorText, with these exceptions: 0x9b and
// 0xa1 take the text of the cached service C's slot 27 string; 0x25 gets the route manager's debug string appended;
// 0x80 and 0x81 (route callback errors) become the text followed by one or two data references (element, node,
// on-object and stack numbers: what RunRoutingStep left with the route manager of the primitive and of the route it ran
// in) when the first one is set. A code without text, or no message at all, gives the game's "unrecognized code" format
// with the code. The message is assigned to `out` (its slot 16); except for 0x9b/0xa1 the cached service's slot 27
// string (the current tree location) is then added with out->Sprintf(location format, message, location) when it is not
// empty. The format strings are internal engine tokens verified in .rdata (notes/feedback/261214a.md).
void cTSObject::FormatTreeError(cIGZString *out)
{
    constexpr const char *kOneRecordFormat = "%s \n(el=%d, nd=%d, onObj=%d, stk=%d).";                                         // 0xdd20c4 (.rdata)
    constexpr const char *kTwoRecordFormat = "%s \n(el=%d, nd=%d, onObj=%d, stk=%d), \n(el=%d, nd=%d, onObj=%d, stk=%d).";    // 0xdd2078 (.rdata)
    constexpr const char *kUnrecognizedFormat = "Unrecognized error condition : %d";                                          // 0xdd265c (.rdata)
    constexpr const char *kLocationFormat = "%s\n%s";                                                                         // 0xdd2680 (.rdata)
    constexpr int32_t kServiceTextCode = 0x9b;
    constexpr int32_t kServiceTextCode2 = 0xa1;
    constexpr int32_t kRoutingSlotCode = 0x25;
    constexpr int32_t kBeforeRouteCode = 0x80;
    constexpr int32_t kAlongRouteCode = 0x81;

    auto *const treeSim = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this));
    const int32_t code = static_cast<int16_t>(treeSim->GetErrorCode());
    HeldEmptyString message;
    std::string &text = message.Text();

    if (code == kServiceTextCode || code == kServiceTextCode2) {
        auto *const cache = static_cast<SimSystemTextView *>(GetCachedSingletonC());
        cIGZString *const source = cache->GetTreeLocation();
        *message.Get()->AsInterface() = *source;
    } else if (const char *const fixed = TreeErrorText(code)) {
        if (code == kBeforeRouteCode || code == kAlongRouteCode) {
            HeldEmptyString routeText; // the fixed text waits here; the message is built from it or replaces it
            routeText.Text().assign(fixed);
            uint16_t first[4] = {}, second[4] = {}; // element, node, on-object, stack
            if (cITSRouteManager *const routeManager = CachedRouteManager()) {
                routeManager->GetRouteBounds(0, &first[0], &first[1], &first[2], &first[3]);
                routeManager->GetRouteBounds(1, &second[0], &second[1], &second[2], &second[3]);
            }
            if (first[0] != 0) {
                const char *const prefix = routeText.Get()->ToChar();
                const int32_t el = static_cast<int16_t>(first[0]), nd = first[1];
                const int32_t onObj = static_cast<int16_t>(first[2]), stk = static_cast<int16_t>(first[3]);
                if (second[0] == 0) {
                    message.Get()->Sprintf(kOneRecordFormat, prefix, el, nd, onObj, stk);
                } else {
                    message.Get()->Sprintf(kTwoRecordFormat, prefix, el, nd,
                                           onObj, stk, static_cast<int32_t>(static_cast<int16_t>(second[0])),
                                           static_cast<int32_t>(second[1]),
                                           static_cast<int32_t>(static_cast<int16_t>(second[2])),
                                           static_cast<int32_t>(static_cast<int16_t>(second[3])));
                }
            } else {
                text.assign(routeText.Text().data(), routeText.Text().size());
            }
        } else {
            text.assign(fixed);
            if (code == kRoutingSlotCode) {
                if (cITSRouteManager *const routeManager = CachedRouteManager()) {
                    HeldString extra(routeManager->GetDebugString());
                    text.append(extra.Get()->mString);
                }
            }
        }
    }
    if (text.empty()) message.Get()->Sprintf(kUnrecognizedFormat, code);

    *out = *message.Get()->AsInterface();
    if (code == kServiceTextCode || code == kServiceTextCode2) return;

    // The location of the tree sim, from the cached service C.
    auto *const cache = static_cast<SimSystemTextView *>(GetCachedSingletonC());
    cIGZString *const location = cache->GetTreeLocation();
    const uint32_t locationLength = location->Strlen();
    const char *const locationText = location->Data();
    HeldEmptyString locationString;
    locationString.Text().assign(locationText, locationLength);
    if (!locationString.Text().empty()) out->Sprintf(kLocationFormat, text.c_str(), locationString.Text().c_str());
}

namespace {

// The six bits of attribute 0x2a and eight object kinds (verified in .rdata: 0xdd3688 and 0xdd36a0).
constexpr uint32_t kCountedBits[] = {0x1, 0x2, 0x4000, 0x4, 0x800, 0x2000};
constexpr uint32_t kCountedKinds[] = {0x2, 0x3, 0x4, 0x7, 0x8, 0x9, 0xa, 0xc};

} // namespace

// Slot 195, 0x543ae0 (ret 4; meaning tentative: give a list-like target the entries that attributes 4 and 0x2a select). The
// director framework (0xfba4da53, 0xfba4da4d) gives a service whose slot 11 maps a kind to a bit mask; attribute 4 (a) is tested against
// those masks. Returns 0 for a null target. Attribute 0x2a (b) selects up to six bits, attribute 4 up to eight kinds: with exactly one
// selection in all the cache service (GetCachedSingletonC) is asked for it directly (slot 37 for the bit, 38 for the kind); with
// several, it makes a separator (slot 34) and every selected bit and kind is looked up (slots 35, 36) and added to the target
// through the target's own slot 19, after the separator itself. With no selection the answer is 1 and nothing else happens.
uint8_t cTSObject::CollectSelectedTargets(void **target)
{
    if (!target) return 0;
    auto *const self = As<ifaces::cTSObject>(this);
    const uint32_t a = self->GetAttribute(4) & 0xffff;
    const uint32_t b = self->GetAttribute(0x2a) & 0xffff;
    const int32_t aSigned = static_cast<int16_t>(a);
    const int32_t bSigned = static_cast<int16_t>(b);

    HeldRef masks; // the service mapping a kind to its mask
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(0xfba4da53, 0xfba4da4d, masks.Renew());
    auto *const mapper = static_cast<ObjectSlotView *>(masks.Get());
    const auto maskOf = [&](uint32_t kind) { return mapper->MaskForKind(kind); };

    const uint32_t gate = maskOf(1) & static_cast<uint32_t>(aSigned);
    int32_t bitCount = 0;
    uint32_t lastBit = 0;
    if (gate != 0) {
        // The last of the six bits that b has is the one named when only one is.
        for (const uint32_t bit : kCountedBits) {
            if (static_cast<uint32_t>(bSigned) & bit) {
                ++bitCount;
                lastBit = bit;
            }
        }
    }

    int32_t kindCount = 0;
    uint32_t lastKind = 0;
    if (static_cast<uint16_t>(a) != 0) {
        for (const uint32_t kind : kCountedKinds) {
            if ((maskOf(kind) & static_cast<uint32_t>(aSigned)) != 0) {
                ++kindCount;
                lastKind = kind;
            }
        }
    }

    auto *const cache = static_cast<SimSystemTextView *>(GetCachedSingletonC());
    const int32_t total = bitCount + kindCount;
    if (total == 1) {
        if (kindCount > 0) return cache->GetSinglePlacementKindText(lastKind, target);
        return cache->GetSinglePlacementFlagText(lastBit, target);
    }
    if (total < 1) return 1;

    if (cache->GetPlacementListStart(target) == 0) return 0;
    HeldRef separator;
    if (cache->GetPlacementListSeparator(separator.Out()) == 0) return 0;
    // ORIGINAL-BUG (0x543ae0): found.Out() overwrites the previous held pointer on every loop iteration without
    // releasing intermediate references, leaking all but the last ref; difftest checks exact refcounts.
    HeldRef found;
    auto *const text = static_cast<PlacementTextView *>(*target);
    if (gate != 0) {
        for (const uint32_t bit : kCountedBits) {
            if ((bit & static_cast<uint32_t>(bSigned)) == 0) continue;
            text->Append(separator.Get());
            if (cache->GetPlacementFlagText(bit, found.Out()) != 0) text->Append(found.Get());
        }
    }
    if (static_cast<uint16_t>(a) != 0) {
        for (const uint32_t kind : kCountedKinds) {
            if ((static_cast<uint32_t>(aSigned) & maskOf(kind)) == 0) continue;
            text->Append(separator.Get());
            if (cache->GetPlacementKindText(kind, found.Out()) != 0) text->Append(found.Get());
        }
    }
    return 1;
}

namespace {

constexpr float kAttributeStep = 0.01f;    // game constant at 0xda74e8
constexpr float kAttributeBase = 1.0f;     // game constant at 0xd9c698
constexpr float kNoLimit = 3.4028235e+38f; // game constant at 0xda7660 (FLT_MAX)

// The footprint rectangle list a slot hands out: begin and end of 16-byte rectangles (x1, y1, x2, y2 floats).
struct FootprintRectRange {
    const float *mBegin;
    const float *mEnd;
};

// The game skips a rectangle unless x1 < x2 and y1 < y2 with `jae` after comiss: a NaN passes (the flags say "below").
bool RectUsable(const float *rect)
{
    return !(rect[0] >= rect[2]) && !(rect[1] >= rect[3]);
}

constexpr uint32_t kGroupInterfaceId = 1; // the interface id slot 0 is asked for on the group path

// 1.0 + 0.01 * (attribute 10, a signed word): computed in single precision like the game's (convert, multiply, add).
float ComputeAttributeWeight(uint32_t rawAttribute10)
{
    const float scaled = static_cast<float>(static_cast<int32_t>(static_cast<int16_t>(rawAttribute10))) * kAttributeStep;
    return scaled + kAttributeBase;
}

} // namespace

// The callback vf330 hands the placer (0x545f90, cdecl): asks `owner` (a counted object) for interface 0x9b25d761 and whether it
// accepts event 5 for the object id; if so, *outFlag = 0 and *outWeight = AttributeWeight and the answer is true. Without an id
// pointer the answer is false at once. The queried interface is not checked for null (as in the original).
uint8_t __cdecl PlacementEventCheck(int32_t *outFlag, float *outWeight, void *owner, const uint16_t *objectId)
{
    constexpr uint32_t kEventInterface = 0x9b25d761;
    constexpr uint32_t kPlacementEvent = 5;

    if (!objectId) return 0;
    HeldRef held;
    if (owner) static_cast<cIGZUnknown *>(owner)->QueryInterface(kEventInterface, held.Out());
    auto *const object = As<ifaces::cTSObject>(held.Get());
    const uint32_t id = *objectId;
    uint8_t accepted = 0;
    if (object->NotifyObjectEvent(kPlacementEvent, id, 0, 1, 0) != 0) {
        *outFlag = 0;
        *outWeight = ComputeAttributeWeight(object->GetAttribute(10));
        accepted = 1;
    }
    return accepted;
}

// Slot 330, 0x53fbb0 (ret; meaning tentative: put the object's footprint into the placer). Does nothing for an object that is
// unavailable (slot 219), has a pending value (slot 71), is a kind 0x12/0xd one without the forwarding flag and with attribute 0x46
// set, has HasSiteFlag12, or (kinds 8, 9, 0xc) whose attribute table flag 0x4b is not 0x93. Otherwise (after
// AddRouteObstacles when IsRoutingContainer says so, and UpdateCompanionObject) and only when the cIEdithObject helper interface 0xaae90adb answers and slot 188 says it is available: the
// footprint rectangles of GetFootprintRects(position, facing) are given to the placer (slot 18 of the +0x40 context, slot 23)
// together with the object id, the level and a weight (1 + attribute 10 / 100, or no limit) and a mode (9 or 11; 0 for the first
// placement; 3 or 5 when the object answers slot 93(5) with a group, then with PlacementEventCheck as callback). When the flag
// bit 0 of the byte at +0x16a (low byte of mData[0x62]) is set the tile of GetTileBytes is placed first as a unit rectangle.
void cTSObject::PlaceFootprintRects()
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    if (self->HasPendingRouteWait()) return;
    if (self->GetLinkedObject() != nullptr) return;
    int32_t kind = self->ObjectKind();
    if ((kind == 0x12 || kind == 0xd) && self->ForwardsPrimitives() == 0 && self->GetAttribute(0x46) != 0) return;
    if (self->HasSiteFlag12()) return;
    if (self->IsRoutingContainer()) self->AddRouteObstacles();
    kind = self->ObjectKind();
    if (kind == 9 || kind == 0xc || kind == 8) {
        if (self->GetAttributeTable()->GetFlags(0x4b) != 0x93) return;
    }
    self->UpdateCompanionObject();

    HeldRef helper;
    if (self->QueryEdithInterface(kHelperInterfaceId, helper.Out()) == 0) return;
    if (self->IsAvailable() == 0) return;

    self->GetObjectInfo()->GetCatalogName();
    ifaces::FootprintPlacer *const placer = As<ifaces::FootprintPlacer>(mContext->GetRouteManager());
    int32_t facing = self->GetFacingNotch();
    uint8_t scratch[12];
    const FootprintRectRange *const rects =
        static_cast<const FootprintRectRange *>(self->GetFootprintRects(self->GetDefinitionKey(scratch), &facing));

    // One placement: the level (GetCategory - 1) and then the object id (sign-extended) are asked for before the call.
    const auto place = [&](float y1, float x1, float y2, float x2, float weight, uint32_t mode, const void *callback, void *callbackObject,
                           uint32_t reserved) {
        const int32_t level = self->GetCategory() - 1;
        const int32_t id = static_cast<int16_t>(self->GetObjectId());
        placer->AddFootprintRect(id, y1, x1, y2, x2, level, weight, mode, callback, callbackObject, reserved);
    };

    if (static_cast<uint8_t>(mData[kAttrPlacementFlag]) & 1) {
        // The object's own tile as a unit rectangle (y, x, y + 1, x + 1), with the weight, no mode, and 1 in the last argument.
        uint8_t bytes[3];
        const uint8_t *const tileBytes = self->GetTileBytes(bytes);
        int32_t tile[3];
        simgeom::TileFromBytes(tile, tileBytes);
        uint8_t ignored[12];
        // Original calls GetDefinitionKey again here and discards the result (preserved for side-effect/call-order parity).
        self->GetDefinitionKey(ignored);
        const float weight = ComputeAttributeWeight(self->GetAttribute(10));
        place(static_cast<float>(tile[1]), static_cast<float>(tile[0]), static_cast<float>(tile[1] + 1), static_cast<float>(tile[0] + 1), weight, 0,
              nullptr, nullptr, 1);
    }

    const float *rect = rects->mBegin;
    const float *const scanEnd = rects->mEnd;
    for (;; rect += 4) {
        if (rect == scanEnd) return;
        if (RectUsable(rect)) break;
    }

    float weight;
    uint32_t mode;
    const auto hasPlacementFlag = [&] { return self->HasFlag0OrAttribute28Bit12(); };
    const auto groupAnswer = [&] { return static_cast<uint16_t>(self->GetEntryTreeId(5)); };
    if (self->HasStateFlags14() != 0 && self->ObjectKind() != 9) {
        if (static_cast<int16_t>(self->GetAttribute(10)) <= 0 && groupAnswer() == 0) return;
        mode = 0;
        weight = ComputeAttributeWeight(self->GetAttribute(10));
    } else {
        weight = kNoLimit;
        mode = hasPlacementFlag() ? 9 : 11;
    }

    if (groupAnswer() == 0) {
        for (const float *r = rects->mBegin; r != rects->mEnd; r += 4)
            if (RectUsable(r)) place(r[1], r[0], r[3], r[2], weight, mode, nullptr, nullptr, 0);
        return;
    }
    // The object belongs to a group: the placements carry the group interface (interface id 1) and the event check callback.
    HeldRef group;
    self->QueryInterface(kGroupInterfaceId, group.Out());
    if (mode > 1) mode = hasPlacementFlag() ? 3 : 5;
    for (const float *r = rects->mBegin; r != rects->mEnd; r += 4)
        if (RectUsable(r)) place(r[1], r[0], r[3], r[2], weight, mode, reinterpret_cast<const void *>(&PlacementEventCheck), group.Get(), 0);
}
