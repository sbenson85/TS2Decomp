#include "game/game.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMisc.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"

#include <vector>

using gscmisc::RefRow;
using gscref::PlainRef;

// GenericSimCall (opcode 0x01) cases, group I: 81 (outfit rows).

namespace {

// cITSBinInfo slot 12 (src/cas/cTSBinInfo.h): the type mask of the bin's contents (case 81).
struct BinInfoView : padslots::PadAfter<cIGZUnknown, 9> {
    virtual int32_t GetTypeMask() = 0; // slot 12
};

// Case 81 asks a fragment for cITSMeshOverlayEntry (iid 0x0c1fe23e, src/cas/cTSMeshOverlayEntry.h) and compares its
// subtype with 8. Slot 3 is called on the fragment itself: its own resource key.
struct MeshOverlayEntryView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual const uint32_t *GetResourceKey(uint8_t *scratch) = 0; // slot 3
    virtual int32_t GetSubtype() = 0;                         // slot 4
};

} // namespace

// Case 81 (always 0): the object of argument 0 answers the attribute interface; the "outfit table" resource {0x6c4f359d,
// 0x4f184aa9, 0xb343967f, 0} (kind 0x10, slot 12) is listed by the text service (slot 26) as rows of ten references; the entries
// of rows argument 1 and argument 2 (unless -1), column 2, each give a key (slot 3) whose resource (interface 0xc1fe23e, kind
// 8 on its slot 4) is handed to the entry the sim's word 0x3d names (slot 10).
uint32_t GenericSimCall::Case81()
{
    void *const textService = gscview::CASSystem();
    void *const keyService = gscref::KeyService();
    PlainRef object(ObjectTable()->FindObject(Arg(0)));
    PlainRef iface;
    if (!textService || !keyService || !object.Get()) return 0;
    if (As<ifaces::cTSObject>(object.Get())->QueryInterface(gscref::kAttributeIid, iface.Reset()) == 0) return 0;
    PlainRef table;
    const Key16 tableKey{{0x6c4f359du, 0x4f184aa9u, 0xb343967fu, 0u}};
    auto *const persist = As<ifaces::cITSPersistSystem>(keyService);
    if (persist->GetResource(&tableKey, 0x6c4f3599u, table.Reset(), 0, 0) == 0) return 0;
    if (As<BinInfoView>(table.Get())->GetTypeMask() != 0x10) return 0;
    PlainRef resource;
    std::vector<RefRow> rows;
    As<gscview::CASSystemView>(gscview::CASSystem())->GetCosmetics(
        table.Get(), &rows, static_cast<uint32_t>(-1), static_cast<uint32_t>(-1), 1u, 0u, 0u, 0u, 0u,
        static_cast<uint32_t>(-2));
    const int32_t rowA = Arg(1);
    const int32_t rowB = Arg(2);
    Key16 key{};
    // Hands the resource that column 2 of `row` points to over to the entry of the sim's word 0x3d.
    auto apply = [&](RefRow &row) {
        void *const holder = row.mRefs[2];
        if (!holder) return;
        PlainRef typed;
        (void)As<cIGZUnknown>(holder)->QueryInterface(0xc1fe23eu, typed.Reset());
        if (!typed.Get() || As<MeshOverlayEntryView>(typed.Get())->GetSubtype() != 8) return;
        uint8_t scratch[16];
        const uint32_t *const made = As<MeshOverlayEntryView>(holder)->GetResourceKey(scratch);
        key.w[0] = made[0];
        key.w[1] = made[1];
        key.w[2] = made[2];
        key.w[3] = made[3];
        if (persist->GetResource(&key, 0xc1fe23eu, resource.Reset(), 0, 0) == 0) return;
        cITSGlobals *const singleton = TSGlobals();
        void *const entries = singleton->GetFamilyManager();
        const int32_t entryId = static_cast<int16_t>(As<ifaces::cITSPerson>(iface.Get())->GetPersonData(0x3du, 1u));
        void *const entry = As<ifaces::GscEntryTable>(entries)->FindEntry(entryId);
        if (entry) As<gscview::FamilyView>(entry)->InsertKeyIntoGroup1(&key);
    };
    // Guarded OOB read; tests/simantics_gsc_case81.cpp keeps indices within bounds.
    if (rowA >= 0 && static_cast<size_t>(rowA) < rows.size()) apply(rows.data()[rowA]);
    if (rowB != -1 && rowB >= 0 && static_cast<size_t>(rowB) < rows.size()) apply(rows.data()[rowB]);
    return 0;
}
