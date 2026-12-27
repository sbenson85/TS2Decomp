#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMath.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/PrimXCommon.h"

#include <cmath>

using gscmath::RectCenter;
using gscmsg::MessageRef;
using gscmsg::MessageServer;

// GenericSimCall (opcode 0x01) cases, group E: a distance between two rectangles' centres (34) and a copy-then-post case (45).

namespace {
constexpr uint32_t kDefaultResult = 1;

// cITSNeighborhood slot 57 (0x475000): the cITSLotInfo of a lot number (case 34).
struct NeighborhoodLotView : padslots::PadAfter<cIGZUnknown, 54> {
    virtual void *GetLot(int32_t id) = 0; // slot 57
};

// cITSLotInfo slot 12 (0x4c9230): the lot's rectangle in the neighbourhood.
struct LotInfoBoundsView : padslots::PadAfter<cIGZUnknown, 9> {
    virtual void GetBounds(int32_t *rect) = 0; // slot 12
};

// cITSObjectSelector (the object's definition record) in case 45.
struct SelectorSaveView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual void Save() = 0;  // slot 3
    virtual void *GetDefinition() = 0; // slot 4
};
struct SelectorCatalogView : padslots::PadAfter<cIGZUnknown, 51> {
    virtual void *GetCatalogResource() = 0; // slot 54
};
// cITSObjectSelector slot 67 really takes no argument: the one declared here is the second argument of the enclosing
// Save call, which the original pushes first (see case 45).
struct SelectorFileRefView : padslots::PadAfter<cIGZUnknown, 64> {
    virtual void *GetSourceFileRef(void *inner) = 0; // slot 67
};

// cITSCatalogResource (src/ts/cTSCatalogResource.h): Save 0x1f0230, CopyFamilyName 0x1eff00, SetFamilyName 0x1f0670.
struct CatalogResourceViewThrough4 : padslots::PadAfter<cIGZUnknown, 1> {
    virtual void Save(void *value) = 0; // slot 4
};
struct CatalogResourceViewThrough7 : padslots::PadAfter<CatalogResourceViewThrough4, 2> {
    virtual void CopyFamilyName(cRZString *text) = 0;  // slot 7
};
struct CatalogResourceView : padslots::PadAfter<CatalogResourceViewThrough7, 4> {
    virtual void SetFamilyName(cRZString *text) = 0; // slot 12
};

// cITSObjectDefinition slot 3; field 0x29 is the id of the object's catalog string table.
struct DefinitionFieldView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual void *GetField(uint32_t id) = 0; // slot 3
};

// cITSPerson slot 57: the Sim's neighbour id.
struct PersonSimRowView : padslots::PadAfter<cIGZUnknown, 54> {
    virtual int16_t GetSimRow() = 0; // slot 57
};
} // namespace

// Case 34: argument 2 = the distance between the centres of the lots in arguments 0 and 1, truncated, as an unsigned word;
// 0x7fff when either is missing.
uint32_t GenericSimCall::Case34()
{
    uint16_t result = 0x7fff;
    const int32_t a = Arg(0);
    const int32_t b = Arg(1);
    void *const list = ContextView()->GetLookupList();
    auto *const lookup = As<NeighborhoodLotView>(list);
    void *const first = lookup->GetLot(a);
    void *const second = lookup->GetLot(b);
    if (first && second) {
        // The rectangles are 16 bytes of ints the callees write; zero-initialized here for determinism.
        int32_t r1[4] = {};
        int32_t r2[4] = {};
        As<LotInfoBoundsView>(first)->GetBounds(r1);
        As<LotInfoBoundsView>(second)->GetBounds(r2);
        const gscmath::Pair c1 = RectCenter(r1);
        const gscmath::Pair c2 = RectCenter(r2);
        const int32_t dx = c1.x - c2.x;
        const int32_t dy = c1.y - c2.y;
        const int32_t squares = dx * dx + dy * dy;
        result = static_cast<uint16_t>(static_cast<int32_t>(std::sqrt(static_cast<double>(squares))));
    }
    SetArg(2, result);
    return kDefaultResult;
}

// Case 45: gives the stack object's catalog resource the family name of the one of the object in argument 0 (either missing
// throws 0xa) and saves the stack object's catalog resource and definition. Then sends message 0x93: data 1 the selected
// person's object id, data 2 1, data 3 their neighbor number (0 and 0 with nobody selected).
uint32_t GenericSimCall::Case45()
{
    ifaces::cTSObject *const stackObject = StackObject();
    void *const other = ObjectTable()->FindObject(static_cast<int32_t>(Arg(0)));
    if (!other) Throw(0xa);

    primX::Text text;
    {
        auto *const a = As<ifaces::cTSObject>(other)->GetObjectInfo();
        void *const b = As<SelectorCatalogView>(a)->GetCatalogResource();
        As<CatalogResourceView>(b)->CopyFamilyName(&text.mText);
    }
    {
        auto *const a = stackObject->GetObjectInfo();
        void *const b = As<SelectorCatalogView>(a)->GetCatalogResource();
        As<CatalogResourceView>(b)->SetFamilyName(&text.mText);
    }
    {
        auto *const a = stackObject->GetObjectInfo();
        void *const t15 = As<SelectorSaveView>(a)->GetDefinition();
        auto *const t16 = stackObject->GetObjectInfo();
        auto *const t17 = stackObject->GetObjectInfo();
        void *const t18 = As<SelectorCatalogView>(t17)->GetCatalogResource();
        void *const inner = As<DefinitionFieldView>(t15)->GetField(0x29u);
        void *const value = As<SelectorFileRefView>(t16)->GetSourceFileRef(inner);
        As<CatalogResourceView>(t18)->Save(value);
    }
    {
        auto *const a = stackObject->GetObjectInfo();
        As<SelectorSaveView>(a)->Save();
    }

    MessageRef msg;
    msg.SetId(0x93);
    int32_t value0 = 0;
    int32_t value2 = 0;
    auto *const objectTable = ContextView()->GetObjectTable();
    ifaces::cITSPerson *const info = objectTable->GetSelectedPerson();
    if (info) {
        ifaces::cTSObject *const inner = info->GetSimObject();
        value0 = static_cast<int16_t>(inner->GetObjectId());
        value2 = As<PersonSimRowView>(info)->GetSimRow();
    }
    auto *const msgView = As<ifaces::cIGZMessage2Standard>(msg.mMessage);
    msgView->SetData1(value0);
    msgView->SetData2(1u);
    msgView->SetData3(value2);
    As<ifaces::cIGZMessageServer2>(MessageServer())->MessageSend(msg.mMessage);
    return kDefaultResult;
}
