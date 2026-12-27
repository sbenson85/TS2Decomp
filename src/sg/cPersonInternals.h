#pragma once
// What the files of nTSSG::cPerson share (cPerson.cpp, cPersonOutfit.cpp, cPersonAnimation.cpp, cPersonScene.cpp): the
// person data the body reads and writes, the services it asks, and the game's free functions between them. RVAs are
// 1.18.0.187.
#include "game/owned.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSPersistSystem.h"
#include "compgeom/CompGeom.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "sg/cIChoreoQueue.h"

#include <cstdint>

namespace nTSCASCore {
class cITSBinCatalog;    // cas/cTSBinCatalog.h
class cITSSimOutfitData; // cas/cTSSimOutfitData.h
} // namespace nTSCASCore

// 0xff97e4: the walk styles of every category are still to be loaded (the first person's SetUpSkeleton does it). Starts
// true.
TS2_OWNED_STATIC(bool, ff97e4);

namespace nGZSceneGraph {
class cISkinExtension; // sg/cSkinExtension.h
} // namespace nGZSceneGraph

namespace nTSSG {

namespace person {

constexpr uint32_t kSimPersonIid = 0x5a69d3d5; // cITSPerson: what the simulator's object of a person answers

// Person data (cITSPerson's slots 10 and 11) by number, as the body uses them.
enum PersonDataField : uint32_t {
    kOutfitIndexData = 0x08,         // what ChangeOutfit last put on
    kCensoredPartsData = 0x1e,       // the body parts to blur (AddCensorBoxes' CensoredPart bits)
    kAgeData = 0x3a,                 // the simulator's age code
    kFamilyData = 0x3d,              // the family's number
    kFitnessData = 0x51,             // bit 0 fat, bit 4 fit; between them the pregnancy's stage
    kAppearanceData = 0x54,          // bit 2: not seen in mirrors
    kDefaultSpecialOutfitData = 0x69, // the special outfit without one in the next two
    kSpecialOutfitLowData = 0x77,    // the special outfit's id
    kSpecialOutfitHighData = 0x78,
    kYoungAdultData = 0xaf,          // 1 at the young adults' age
    kSpeciesData = 0xba,             // 0 human, 1 large dog, 2 small dog, 3 cat
};

inline uint16_t DataOf(ifaces::cITSPerson *person, PersonDataField field) { return person->GetPersonData(field, 1); }
inline int16_t SignedDataOf(ifaces::cITSPerson *person, PersonDataField field)
{
    return static_cast<int16_t>(DataOf(person, field));
}
inline void SetDataOf(ifaces::cITSPerson *person, PersonDataField field, uint32_t value)
{
    person->SetPersonData(field, value, 1);
}

// The framework's system service `service` under its interface `iid`, counted; null while there is no framework.
template <class Iface> cRZAutoRefCount<Iface> SystemService(uint32_t service, uint32_t iid)
{
    cRZAutoRefCount<Iface> held;
    if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(service, iid, held.AsPPVoid());
    return held;
}

// 0x28c780 (cdecl): the world box around what these skins (each may be null) hang on one bone of the queue's skeleton
// (the CRC of its name). An inside-out box (FLT_MAX to -FLT_MAX) when that is nothing.
__declspec(noinline) nGZCompGeom::BoundBox __cdecl BodyPartBox(nGZSceneDBAnim::cIChoreoQueue *queue, int32_t bone,
                                                               nGZSceneGraph::cISkinExtension *skinA,
                                                               nGZSceneGraph::cISkinExtension *skinB,
                                                               nGZSceneGraph::cISkinExtension *skinC);

// Now, as the queue's animations count it.
int32_t QueueTicks(nGZSceneDBAnim::cIChoreoQueue *queue);

// The walk styles' first load (0xff97e4 above).
inline bool &WalkStylesToLoad() { return ts2_rva_ff97e4; }

// The outfit skins that show a face at one age (0x28cc00's filter): keys of face overlays whose skin is of that age. It
// stops at the first: no key after it is included.
class cFaceFilter : public cGZPersistResourceKeyFilter {
public:
    explicit cFaceFilter(uint32_t age);
    ~cFaceFilter() override; // slot 4, 0x28aba0 (deleting)

    bool IsKeyIncluded(const uint32_t *key) override; // slot 3, 0x28cf20

private:
    uint32_t mAge;                          // +0x08: an OutfitAge
    ifaces::cITSPersistSystem *mPersist;    // +0x0c: uncounted
    bool mFound = false;                    // +0x10
};
static_assert(sizeof(cFaceFilter) == 0x14);

// 0x28cc00 (cdecl): whether the package that holds the outfit `key` has a face skin for `age`.
__declspec(noinline) bool __cdecl HasFaceSkins(const cGZPersistResourceKey *key, uint32_t age);

// 0x28b000 (cdecl): whether the package that holds the outfit can take it back: writable, and not one of the game's own
// (kind 2). False for none.
__declspec(noinline) bool __cdecl MayBeSaved(nTSCASCore::cITSSimOutfitData *outfit);

// 0x28a630 (thiscall on the holder): the bin catalog (service 0x0c4f252f), counted; null while there is none.
class BinCatalogRef : public cRZAutoRefCount<nTSCASCore::cITSBinCatalog> {
public:
    __declspec(noinline) BinCatalogRef();
};

} // namespace person
} // namespace nTSSG
