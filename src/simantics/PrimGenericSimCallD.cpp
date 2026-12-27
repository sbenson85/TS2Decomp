#include "game/game.h"
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscGate.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallHelpers.h"
#include "simantics/PrimGenericSimCallOriginals.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"

using gscref::KeyService;
using gscref::PackWords;
using gscref::PlainRef;
using gscref::ResourceService;
using gscref::VBaseRef;

// GenericSimCall (opcode 0x01) cases, group D: the cases that hold references through the object's interface 9 query (the
// "virtual base" holders: a reference to an object that is released through its virtual base) and the cases that look keys up
// in the cached services.

// The GUID text case 41 hands on (a .data cell no code writes; standalone/owned_statics.cpp defines it image-free).
TS2_OWNED_STATIC(const char *, 10171cc);

namespace {
constexpr uint32_t kDefaultResult = 1;

// nTSSG::cIPerson (iid 0x1a34f3f4, src/sg/cIPerson.h): ToggleFaceOverlay 0x28e720, PrepareForAge 0x28bb20,
// PreloadOutfit 0x28dee0 (cases 41, 24 and 30).
struct PersonModelViewThrough3 : padslots::PadAfter<cIGZUnknown, 0> {
    virtual void ToggleFaceOverlay(const uint8_t *guid, uint32_t flag) = 0; // slot 3
};
struct PersonModelView : padslots::PadAfter<PersonModelViewThrough3, 2> {
    virtual void PrepareForAge(int32_t a0) = 0; // slot 6
    virtual void PreloadOutfit(int32_t a0) = 0; // slot 7
};

// cITSGlobals slot 6: the current neighbourhood, only tested for null here (cases 48, 74 and 75).
struct GlobalsNeighborhoodView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual uint32_t GetNeighborhood() = 0; // slot 6
};

// cITSLotInfo slot 8: the current lot's file name.
struct LotInfoFileView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual void *GetFileName() = 0; // slot 8
};

// cTSPersistSystem's primary face, slot 3 (0x1e0890).
struct PersistSystemView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual uint8_t GetResource(const Key16 *key, uint32_t lookupId, void **out, uint32_t a, uint32_t b) = 0; // slot 3
};

// The data import/export contexts of an installed lot (src/ts/cTSNeighborDataImportExportContext.h and its family and
// neighbourhood siblings). Slot 32 is the neighbour context's GetMapA (case 48); slot 25 is the neighbourhood
// context's GetMappedNeighborhoodId (case 74) or the family context's GetMappedFamilyId (case 75).
struct ImportExportContextViewThrough25 : padslots::PadAfter<cIGZUnknown, 22> {
    virtual uint32_t GetMappedId(int32_t a0, int32_t *answer) = 0; // slot 25
};
struct ImportExportContextView : padslots::PadAfter<ImportExportContextViewThrough25, 6> {
    virtual uint32_t GetMapA(int32_t a0, int32_t *answer) = 0; // slot 32
};

// cITSSkinCatalog (0xb39110) slot 37 (src/cas/cTSSkinCatalog.h): the skin entry of a key, asked for iid 0xebcf3e20
// (cITSSkinEntry).
struct SkinCatalogView : padslots::PadAfter<cIGZUnknown, 34> {
    virtual uint8_t ApplyEntry(const Key16 *key, uint32_t typeId, void **out) = 0; // slot 37
};

// cTSObject slot 9 (FindModelInterface), asked for the routing aggregate in case 67.
struct ObjectModelQueryView : padslots::PadAfter<cIGZUnknown, 6> {
    virtual uint8_t FindModelInterface(uint32_t a, uint32_t b, void **out) = 0; // slot 9
};

// cTSTreeStackElem slot 3: the frame's stack object id (case 67).
struct FrameStackObjectView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual uint16_t GetStackObjectId() = 0; // slot 3
};

// cITSPerson slot 43 (0x51c220): a young adult, for which case 76 uses its own age bit.
struct PersonAgeView : padslots::PadAfter<cIGZUnknown, 40> {
    virtual uint8_t IsYoungAdult() = 0; // slot 43
};

} // namespace

// Asks the object for interface (0xfa1c39f7, 0xfa1c39ed) through its slot 9, holding the answer in `ref`.
void GenericSimCall::QueryGraphInterface(void *object, VBaseRef &ref)
{
    As<ifaces::cTSObject>(object)->FindModelInterface(0xfa1c39f7u, 0xfa1c39edu, ref.Reset());
}

// Cases 24 and 30: when the gate's busy count is below 4 and the object has a person model: prepares it for the age (case
// 24) or preloads the outfit (case 30) in argument 0.
uint32_t GenericSimCall::Case24()
{
    if (ContextView()->GetGate()->GetBusyCount() >= 4) return kDefaultResult;
    const int32_t a0 = Arg(0);
    VBaseRef first;
    QueryGraphInterface(mSelf, first);
    if (first.Get()) {
        VBaseRef second;
        // Matches original: checks QueryFrom's bool return without separately null-checking second.Get().
        if (second.QueryFrom(first.Get(), 0x1a34f3f4u)) {
            As<PersonModelView>(second.Get())->PrepareForAge(a0);
        }
    }
    return kDefaultResult;
}

uint32_t GenericSimCall::Case30()
{
    if (ContextView()->GetGate()->GetBusyCount() >= 4) return kDefaultResult;
    const int32_t a0 = Arg(0);
    VBaseRef first;
    QueryGraphInterface(mSelf, first);
    if (first.Get()) {
        VBaseRef second;
        // Matches original: checks QueryFrom's bool return without separately null-checking second.Get().
        if (second.QueryFrom(first.Get(), 0x1a34f3f4u)) {
            As<PersonModelView>(second.Get())->PreloadOutfit(a0);
        }
    }
    return kDefaultResult;
}

// Case 47: result 0 when the object has no scene model. Otherwise that is asked for its person model (the answer is not
// looked at, but none throws 0x1c), which gets one more reference; the result is 1.
uint32_t GenericSimCall::Case47()
{
    VBaseRef first;
    QueryGraphInterface(mSelf, first);
    if (!first.Get()) return 0;
    VBaseRef second;
    (void)second.QueryFrom(first.Get(), 0x1a34f3f4u);
    if (!second.Get()) Throw(0x1c);
    As<cIGZUnknown>(second.Get())->AddRef();
    return 1;
}

// Cases 48, 74, 75: argument 1 = the low word of the number that an imported lot's id map gives for argument 0, -1 without
// one. The map is a resource of the current lot's file (keys {first word, the file's group, 2, 0}, the first that is
// there), asked for only with a neighborhood, a current lot, and the game mode 0xbea28c2 or 0x2c1805b0. `slot` tells which
// of the maps: 32 GetMapA, else GetMappedId.
void GenericSimCall::LookupByKeys(const uint32_t *firstWords, int keyCount, uint32_t lookupId, int slot)
{
    const int32_t a0 = Arg(0);
    int32_t answer = -1;
    ifaces::GscContext *const ctx = ContextView();
    void *const g = ctx->GetHolder();
    if (As<GlobalsNeighborhoodView>(Context())->GetNeighborhood() != 0 && g != nullptr &&
        As<gscview::GameStateControllerView>(g)->HasCurrentLotInfo() != 0) {
        auto *const controller = As<ifaces::cITSGameStateController>(g);
        bool typeOk = controller->GetModeId() == 0x0bea28c2u;
        if (!typeOk) typeOk = controller->GetModeId() == 0x2c1805b0u;
        if (typeOk) {
            void *const thing = As<gscview::GameStateControllerView>(g)->GetCurrentLotInfo();
            auto *const service = As<ifaces::cITSPersistSystem>(KeyService());
            const uint32_t entry = service->GetGroupIdForPath(As<LotInfoFileView>(thing)->GetFileName());
            PlainRef held;
            Key16 keys[2];
            for (int i = 0; i < keyCount; ++i) keys[i] = Key16{{firstWords[i], entry, 2u, 0u}};
            bool hit = false;
            for (int i = 0; i < keyCount && !hit; ++i) {
                void *const lookup = service->GetResourceManager();
                hit = As<PersistSystemView>(lookup)->GetResource(&keys[i], lookupId, held.Reset(), 0u, 0u) != 0;
            }
            if (hit) {
                auto *const keyed = As<ImportExportContextView>(held.Get());
                if (slot == 32) {
                    keyed->GetMapA(a0, &answer);
                } else {
                    keyed->GetMappedId(a0, &answer);
                }
            }
        }
    }
    SetArg(1, static_cast<uint16_t>(answer));
}

uint32_t GenericSimCall::Case48()
{
    static const uint32_t kFirst[2] = {0x2db5c0f4u, 0x6e9c59cfu};
    LookupByKeys(kFirst, 2, 0x0db5c0c2u, 32);
    return kDefaultResult;
}

uint32_t GenericSimCall::Case74()
{
    static const uint32_t kFirst[1] = {0x6e9c59cfu};
    LookupByKeys(kFirst, 1, 0x4e9c59c7u, 25);
    return kDefaultResult;
}

uint32_t GenericSimCall::Case75()
{
    static const uint32_t kFirst[2] = {0x2db5c0f4u, 0x6e9c59cfu};
    LookupByKeys(kFirst, 2, 0x6db6f3ffu, 25);
    return kDefaultResult;
}

// Case 84: applies the skin catalog's entry with the key {arg7 | arg6 << 16, arg5 | arg4 << 16, arg3 | arg2 << 16, 0}
// (interface 0xebcf3e20; the entry is not kept). The result is whether it could.
uint32_t GenericSimCall::Case84()
{
    // Read in the original's order (see KeyedEntry): the last pair first, each pair low word first.
    const int16_t a3 = Arg(3);
    const int16_t a2 = Arg(2);
    const uint32_t third = PackWords(a3, a2);
    const int16_t a5 = Arg(5);
    const int16_t a4 = Arg(4);
    const uint32_t second = PackWords(a5, a4);
    const int16_t a7 = Arg(7);
    const int16_t a6 = Arg(6);
    const uint32_t first = PackWords(a7, a6);
    const Key16 key{{first, second, third, 0u}};
    void *const service = ResourceService();
    PlainRef held;
    // The branch result is the service's answer (1 when its low byte is nonzero, else 0).
    return As<SkinCatalogView>(service)->ApplyEntry(&key, 0xebcf3e20u, held.Reset()) != 0 ? 1u : 0u;
}

// Case 67: the lot's Sim of the neighbor in argument 0 (throws 0x37 without such a neighbor, 0x1c when their Sim is not on
// the lot): when its model has a route, the route's target becomes the frame's stack object with arguments 1, 2 and 3. The
// result is whether it did.
uint32_t GenericSimCall::Case67()
{
    void *const person = PeopleTable()->FindPerson(static_cast<int32_t>(Arg(0)), 1u);
    if (!person) Throw(0x37);
    void *const target = ObjectTable()->FindObjectByHandle(As<ifaces::cITSNeighbor>(person)->GetPersonDataId());
    if (!target) Throw(0x1c);
    VBaseRef held;
    uint32_t result = 0;
    void *const owner = As<gscview::PersonSimObjectView>(target)->GetSimObject();
    if (As<ObjectModelQueryView>(owner)->FindModelInterface(0xbc66baecu, 0x3c66baf1u, held.Reset()) != 0) {
        auto *const fp = As<gscview::RoutingAggregateView>(held.Get());
        if (fp->HasRoute() != 0) {
            uint16_t block[4];
            block[0] = As<FrameStackObjectView>(mFrame)->GetStackObjectId();
            block[1] = static_cast<uint16_t>(Arg(1));
            block[2] = static_cast<uint16_t>(Arg(2));
            block[3] = static_cast<uint16_t>(Arg(3));
            if (fp->SetTargetIfRouting(block) != 0) result = 1; // the answer of the held object is the result
        }
    }
    return result;
}

// Case 76: whether the outfit resource with the instance id in argument 0 (sign-extended) exists in the current lot's group
// and suits the person in argument 1. Its age mask (slot 22), when nonzero, must have the person's age (person data 0x3a:
// 0x10 above 0x32, 8 above 0x12, 4 above 0xf, 2 above 2, 1 above 1, 0x20 above 0, 0x40 for -1, which a young adult counts
// as; else all ones), and its gender mask (slot 23), when nonzero, the person's gender (person data 0x41: 1 for 1, 2 for 0;
// else all ones).
uint32_t GenericSimCall::Case76()
{
    const int32_t id = Arg(0);
    // The holder takes its reference in its constructor (an AddRef that throws leaves nothing to release, as in the original).
    PlainRef target(ObjectTable()->FindObject(static_cast<int32_t>(Arg(1))));
    PlainRef iface;
    int32_t mask22 = -1;
    int32_t mask23 = -1;
    if (target.Get() && As<ifaces::cTSObject>(target.Get())->QueryInterface(0x5a69d3d5u, iface.Reset()) != 0) {
        auto *const person = As<ifaces::cITSPerson>(iface.Get());
        int16_t w54 = static_cast<int16_t>(person->GetPersonData(0x3au, 1u));
        const int16_t w210 = static_cast<int16_t>(person->GetPersonData(0x41u, 1u));
        if (As<PersonAgeView>(iface.Get())->IsYoungAdult() != 0) w54 = -1;
        if (w54 > 0x32) mask22 = 0x10;
        else if (w54 > 0x12) mask22 = 8;
        else if (w54 > 0xf) mask22 = 4;
        else if (w54 > 2) mask22 = 2;
        else if (w54 > 1) mask22 = 1;
        else if (w54 > 0) mask22 = 0x20;
        else if (w54 == -1) mask22 = 0x40;
        if (w210 == 1) mask23 = 1;
        else if (w210 == 0) mask23 = 2;
    }
    void *const service = KeyService();
    PlainRef found;
    uint32_t cached = 0;
    if (void *const gameStateController = GetGameStateController()) {
        cached = As<gscview::GameStateControllerView>(gameStateController)->GetCurrentLotGroupId(); // 0x54a380
    }
    const Key16 key{{0xac598eacu, cached, static_cast<uint32_t>(id), 0xb0858c5fu}};
    if (As<ifaces::cITSPersistSystem>(service)->GetResource(&key, 0xac598ea8u, found.Reset(), 0, 0) != 0) {
        auto *const res = As<gscview::SimOutfitDataView>(found.Get());
        bool drop = false;
        // Original evaluates slot 22 and slot 23 twice (once for the nonzero guard, once for the mask test).
        if (res->GetAges() != 0) {
            if ((res->GetAges() & static_cast<uint32_t>(mask22)) == 0) drop = true;
        }
        if (!drop && res->GetGenders() != 0) {
            if ((res->GetGenders() & static_cast<uint32_t>(mask23)) == 0) drop = true;
        }
        if (drop) found.Assign(nullptr);
    }
    return found.Get() != nullptr ? 1 : 0;
}

// Case 41: asks the stack object (none throws 0xa; argument 0 is read first) for the interface (0xfa1c39f7, 0xfa1c39ed) through
// its slot 9 (none throws 0x1c) and that for 0x1a34f3f4 through its virtual base. If that answers, its slot 3 gets the GUID the
// text in the cell 0x10171cc parses to (0x4f8eb0) and a flag (argument 0 == 1); if it does not answer and the holder is
// empty, throws 0x1c.
uint32_t GenericSimCall::Case41()
{
    const int32_t a0 = Arg(0);
    void *const obj = StackObject();
    VBaseRef first;
    QueryGraphInterface(obj, first);
    if (!first.Get()) Throw(0x1c);
    VBaseRef second;
    if (second.QueryFrom(first.Get(), 0x1a34f3f4u)) {
        const uint8_t flag = a0 == 1 ? 1 : 0;
        alignas(16) uint8_t guid[16] = {};
        gscorig::ParseGuid(guid, ts2_rva_10171cc);
        As<PersonModelView>(second.Get())->ToggleFaceOverlay(guid, static_cast<uint32_t>(flag));
    } else if (!second.Get()) {
        Throw(0x1c);
    }
    return kDefaultResult;
}

// Case 42: the stack object (none throws 0xa) is asked for the interface 0x5a69d3d5 (none throws 0x1c) and for the interface of
// case 41's first query. When that exists and the check 0x54b2d0 on the stack object says no (al zero), the second query goes
// through its virtual base and the answer is released once more (slot 2).
uint32_t GenericSimCall::Case42()
{
    void *const obj = StackObject();
    PlainRef iface;
    As<ifaces::cTSObject>(obj)->QueryInterface(0x5a69d3d5u, iface.Reset());
    if (!iface.Get()) Throw(0x1c);
    const uint8_t check = gschelpers::GscHelperAdapters::CheckStackObject(obj);
    VBaseRef graph;
    QueryGraphInterface(obj, graph);
    if (graph.Get() && check == 0) {
        VBaseRef second;
        if (second.QueryFrom(graph.Get(), 0x1a34f3f4u)) {
            As<cIGZUnknown>(second.Get())->Release();
        }
    }
    return kDefaultResult;
}
