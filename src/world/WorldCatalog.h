#pragma once
#include <cstdint>

// The wall-part face of a catalog product: what cITSCatalog::FindWallPartByKey (slot 19) answers. Only the queries below
// are typed; the flag queries return a byte (the original tail-jumps into them, so the caller sees their al).
class cIWallPartEntry {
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
    virtual void SetSide(uint32_t side) = 0; // 18: which side the part is for (TENTATIVE; cTSCatalog)
    virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0;
    virtual void UnidentifiedSlot21() = 0;
    virtual void CreatePart(uint32_t type, void **part) = 0; // 22: creates the part of that type (TENTATIVE; cTSCatalog)
    virtual uint32_t PartKey() = 0; // 23: the number walls of this part are stored by
    virtual int32_t Kind() = 0; // 24
    // 25 to 30 are, as in ts/cITSProductPartition.h, MayChangeSurface, MayAttachObjects, MayCutAway,
    // RequiresFlatBottom, RequiresFlatTop and IsSubmersible. A wrapper each: 0x7ef990, 0x7ef920 and 0x7ef940 are the
    // first three's.
    virtual uint8_t UnidentifiedQueryA() = 0; // 25
    virtual uint8_t UnidentifiedQueryB() = 0; // 26
    virtual uint8_t UnidentifiedQueryC() = 0; // 27
    virtual uint8_t UnidentifiedQueryD() = 0; // 28
    virtual uint8_t UnidentifiedQueryE() = 0; // 29
    virtual void UnidentifiedSlot30() = 0;
    virtual void UnidentifiedSlot31() = 0;
    virtual int32_t GraphRole() = 0; // 32: 1, 4 or 2 file the wall in the partition manager's graph 0, 1 or 2
    virtual void UnidentifiedSlot33() = 0;
    virtual void UnidentifiedSlot34() = 0;
    virtual uint8_t IsSolid() = 0;          // 35
    virtual uint8_t DividesRoomKind2() = 0; // 36: partition graph 6
    virtual uint8_t DividesRoomKind1() = 0; // 37: partition graph 5
    virtual uint8_t DividesRoomKind0() = 0; // 38: partition graph 4
    virtual void UnidentifiedSlot39() = 0;
    virtual uint8_t UsesRoleGraphs() = 0; // 40: filed by GraphRole / kind rather than as a bare segment
};

// The deck-foundation part of a catalog product: what cITSCatalog::FindDeckFoundationByKey (slot 39) answers. Only its kind
// (slot 12: 3 and 5 are the deck foundations the world treats as decks) is typed.
class cIDeckFoundationEntry {
public:
    // The face is ts/cITSProductDeckFoundation.h's: slots 0-9 set the kind, the id, the wall style's id, the floor
    // pattern's name, the support object's name and GUID, the upper support object's name and GUID, and the supports'
    // spacing and layout. Our callers use slot 12 alone.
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
    virtual void SetSide(uint32_t side) = 0; // 10 (TENTATIVE; cTSCatalog)
    virtual void CreatePart(uint32_t type, void **part) = 0; // 11 (TENTATIVE; cTSCatalog)
    virtual uint32_t DeckKind() = 0; // 12
    virtual uint32_t PartKey() = 0; // 13: the number its parts are stored by
};

// The face of a fence product (cITSCatalog::FindFenceByKey, slot 26; a half wall's virtual base; the default fence).
class cIFenceFace {
public:
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void AdoptHalfWall(void *halfWall) = 0; // 3 (TENTATIVE; cTSCatalog)
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    // 6 / 7 / 8: the fence's three model names, cRZString members of cTSProductFence (+0x138 / +0x158 / +0x178,
    // destroyed in that order by 0xc159fd) set by face slots 0 / 1 / 2 from the RailModelName (0xc1a7aa),
    // DiagRailModelName (0xc1a59d) and PostModelName (0xc1a735) script commands. cFenceGeometryNode's FindFenceShape
    // 0x347890 picks the diagonal rail for its first-and-second pieces, the rail for first-only ones, else the post.
    virtual const char *RailModelName() = 0;     // 6
    virtual const char *DiagRailModelName() = 0; // 7
    virtual const char *Name() = 0;       // 8: the post model name
    virtual uint32_t Resource() = 0;      // 9
    virtual uint8_t HasNoSunHeight() = 0; // 10: the sun height map adds no region height for it
    virtual uint8_t DividesRoomKind1() = 0; // 11
};

// The face of a fence arch product (cITSCatalog::FindFenceArchByKey, slot 34; cTSProductFenceArch's face at +0x1e8,
// vtable 0xe9733c; its slots are vtordisp thunks). Its four model names are cRZString members of the product, at -0xb0 /
// -0x90 / -0x70 / -0x50 from the face after the vtordisp adjustment: slots 0-3 set them, from the CenterModelName /
// EastModelName / WestModelName / ArchPostModelName script commands (0xc1acdf / 0xc1ad53 / 0xc1aeeb / 0xc1ac6a),
// lower-cased; slots 4-7 answer them in the same order.
class cIFenceArchFace {
public:
    // Slots 0-3 (0xc22b52, 0xc22b77, 0xc22bbe, 0xc22b9c) set the four names, each from a const char *, in the order
    // below; only the script commands above call them.
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual const char *CenterModelName() = 0;  // 4 (0xc228b0)
    virtual const char *EastModelName() = 0;    // 5 (0xc228c3)
    virtual const char *WestModelName() = 0;    // 6 (0xc228e6)
    virtual const char *ArchPostModelName() = 0; // 7 (0xc228d6)
};

// The catalog accessors of nTSWorld's helper module (lane RY, 0x7ef640-0x7efa00): one entry of the game's catalog (the
// object cITSGlobals::GetCatalog answers, slot 19 of which finds an entry by id) and a flag or number from it. All are
// __cdecl with one argument, a pointer to the 32-bit id; a missing entry gives the function's default. RVAs 1.18.0.187.
//
// The entry is a cIWallPartEntry; each function's default is what a missing entry gives.
namespace worldcatalog {

// 0x7ef640: the entry for an id: TSGlobals()'s slot 16 object's slot 19 (id). Null when there is none.
cIWallPartEntry *__cdecl Entry(const uint32_t *id);

// Entry queries that answer true when the entry is missing.
uint8_t __cdecl DividesRoomKind1(const uint32_t *id); // 0x7ef660
uint8_t __cdecl DividesRoomKind0(const uint32_t *id); // 0x7ef680
uint8_t __cdecl IsSolidWall(const uint32_t *id);      // 0x7ef6a0
uint8_t __cdecl DividesRoomKind2(const uint32_t *id); // 0x7ef6c0
bool __cdecl RequiresSupportUnderneath(const uint32_t *id); // 0x7ef880
bool __cdecl MayPlaceDiagonally(const uint32_t *id);        // 0x7ef960

// 0x7ef6e0: the entry exists.
bool __cdecl Exists(const uint32_t *id);
// 0x7ef700: the entry exists, its kind is 1 or 3 and it divides rooms of kind 1.
bool __cdecl IsKind1Or3DividingRooms(const uint32_t *id);
// 0x7ef760: kind is 1 or 3 (the kind is asked twice when it is not 1).
bool __cdecl IsKind1Or3(const uint32_t *id);
// 0x7ef790 / 0x7ef7b0: kind is 2 / kind is 3.
bool __cdecl IsKind2(const uint32_t *id);
bool __cdecl IsKind3(const uint32_t *id);
// 0x7ef7d0: the id itself is 0x1d (no catalog needed).
// 0x1d is the wall of a pool; cFloorColorGrid keeps it as a divider whatever its entry says.
bool __cdecl IsUnidentifiedWallId(const uint32_t *id);
// 0x7ef800: the id is the fences' 0x12d (no catalog needed).
bool __cdecl IsFenceId(const uint32_t *id);
// 0x7ef810: kind is 0 or 3 (the kind is asked twice when it is not 0).
bool __cdecl IsKind0Or3(const uint32_t *id);

// Entry queries that answer false when the entry is missing.
uint8_t __cdecl UsesRoleGraphs(const uint32_t *id);     // 0x7ef7e0
uint8_t __cdecl UnidentifiedQueryD(const uint32_t *id); // 0x7ef840: the wall needs a level bottom
uint8_t __cdecl UnidentifiedQueryE(const uint32_t *id); // 0x7ef860: and a level top
uint8_t __cdecl IsSubmersible(const uint32_t *id);      // 0x7ef900: the wall may stand in water
uint8_t __cdecl UnidentifiedQueryB(const uint32_t *id); // 0x7ef920
uint8_t __cdecl UnidentifiedQueryC(const uint32_t *id); // 0x7ef940
uint8_t __cdecl UnidentifiedQueryA(const uint32_t *id); // 0x7ef990

// 0x7ef9b0: the entry's graph role (0 when the entry is missing) and its tests: 0x7ef8a0 / 0x7ef8c0 / 0x7ef8e0 are
// "equals 1 / 4 / 2".
int32_t __cdecl GraphRole(const uint32_t *id);
bool __cdecl HasGraphRole1(const uint32_t *id);
bool __cdecl HasGraphRole4(const uint32_t *id);
bool __cdecl HasGraphRole2(const uint32_t *id);
// 0x7ef9d0: the entry's kind (-1 when the entry is missing).
int32_t __cdecl Kind(const uint32_t *id);

// Sets of kinds, a bit (1 << PartitionKind) each: what the wall may not stand beside (wallplacement::ConflictsWithWalls).
// 0x7ef9f0: kinds that may not be on the same edge. Without an entry walls, fences and fence arches.
uint32_t __cdecl KindsExcludedOnEdge(const uint32_t *id);
// 0x7ef3d0: kinds that may not touch its ends. Without an entry none.
uint32_t __cdecl KindsExcludedAtEnds(const uint32_t *id);

// ---- deck foundations (0x7e1760, 0x7e24f0) ----

// 0x7e1760: the catalog's deck foundation for the key has the given kind; false without one.
bool __cdecl DeckFoundationHasKind(const uint32_t *key, uint32_t kind);
// 0x7e24f0: the deck foundation of the key is of kind 3 or 5.
bool __cdecl IsDeckFoundation(const uint32_t *key);
// 0x7e2520: the deck foundation of the key is of kind 4.
bool __cdecl IsDeckFoundationKind4(const uint32_t *key);

// ---- helpers over the catalog's fence faces and the world's partitions (lane RZ, 0x7ef3f0-0x7ef590) ----

// 0x7ef3f0 / 0x7ef430: kind 1 or 3 and a fence found by key: its query (tail-called: the caller sees its al). False
// otherwise.
uint8_t __cdecl FenceHasNoSunHeight(const uint32_t *id);
uint8_t __cdecl FenceDividesRoomKind1(const uint32_t *id);
// 0x7ef470 (float in st0): the partitions' region height for the id (0x2d0ea907 instead when the id has no entry), when
// that id is kind 1 or 3; 0 otherwise.
float __cdecl FenceRegionHeight(const uint32_t *id);
// 0x7ef510: kind 1 or 3: the resource of the fence (by key, else the half wall's, else the default), when its name is
// non-empty and the resource non-zero; 0 otherwise.
uint32_t __cdecl FenceResource(const uint32_t *id);
// The fence face for an id: the fence found by key, else the half wall's, else the catalog's default (null only when
// there is no default). Shared by FenceResource (0x7ef510) and cFenceGeometryNode's FindFenceShape (0x347890).
cIFenceFace *FenceFace(uint32_t id);
// 0x7ef590: some wall of the world's partitions has the id.
bool __cdecl AnyWallUses(const uint32_t *id);
// The fence arch for an id (cITSCatalog::FindFenceArchByKey, falling back to the catalog's default arch). Used by
// cFenceGeometryNode's FindArchShape (0x347670), which reads the face unchecked.
cIFenceArchFace *FenceArchFace(uint32_t id);

} // namespace worldcatalog
