#pragma once
// nTSSG::cLotImposterDisplay (lane 261112f, scenegraph row LT2c): the neighbourhood view's lot imposters, one entry per
// lot (map A) plus a second map of the same entry type (map B), drawn through the scene graph system's slot-33 part.
//
// 0x60 bytes, three interfaces: cRZUnknown at +0 (6 slots: 0 QueryInterface, 1 AddRef, 2 Release, 3 deleting
// destructor, 4 RemoveRef, 5 RefCount), cILotImposterDisplay at +8 (Face, 13 slots; the factory hands this face out)
// and cIGZMessageTarget2 at +0xc (MessageFace, 4 slots). Each slot is hooked at its RVA in
// src/hook/tables/cLotImposterDisplay.cpp.
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZRefCount.h"   // cRZUnknown
#include "sg/SgSystemService.h" // GetCachedStateService (the class's callers include this header)
#include "ts/CountedRef.h"
#include "ts/cTSNeighborhood.h" // cITSNeighborhood (mNeighborhood)

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/MessageIdSet.h"

class cIGZString;
class cRZString;

TS2_OWNED_STATIC(float, ffae00);             // ImposterZOffset tunable (default 1.0f)
TS2_OWNED_STATIC(float, ffae28)[3];          // lot rotation axis ({0, 0, 1})

namespace nTSSG {

inline float &ImposterZOffset() { return ts2_rva_ffae00; }
inline const float *ImposterTurnAxis() { return ts2_rva_ffae28; }

// One lot's imposter state (0x40 bytes; a map node's value at +0x14). refs[0] is the lot (its slot 13 the tile
// rectangle), refs[1] the imposter's scene node, refs[2] its shadow node, refs[3] what refs[1]'s slot 46 is given when
// cleared, refs[5] a part told slot 4 (1) before it is dropped.
struct LotEntry {
    fx::CountedRef<cIGZUnknown> refs[6]; // +0x00
    int32_t mOriginX = 0;                // +0x18
    int32_t mOriginY = 0;                // +0x1c
    uint8_t m20 = 0;                     // +0x20
    uint8_t m21 = 0;                     // +0x21
    int32_t m24 = 0;                     // +0x24
    uint8_t mInScene = 0;                // +0x28
    // +0x29 cILotImposter::HasImposter as BuildLot found it; copied with the entry, never tested by the display.
    uint8_t mHasImposter = 0;
    uint8_t mShapeColored = 0;           // +0x2a
    int32_t mKeptRect[4] = {};           // +0x2c the lot's tile rectangle as of the last keep-rect message (0xb1)
    uint8_t mRectKept = 0;               // +0x3c mKeptRect is valid
    uint8_t mTilesMarked = 0;            // +0x3d the lot's tiles are marked (Clear unmarks them)

    LotEntry() = default;
    // The map pair's copy (AddLot, inlined in the original): refs[0..5] counted in order, the rest copied.
    LotEntry(const LotEntry &) = default;
    LotEntry &operator=(const LotEntry &other)
    {
        Assign(other);
        return *this;
    }
    // 0x2ae2d0 (ret 4): the six refs assigned (the new one counted, stored, the old released; nothing when the same),
    // then the other words and bytes copied. Only the display's FindLot (slot 11) calls it.
    __declspec(noinline) LotEntry *Assign(const LotEntry &other);
    // 0x29b940: the destructor (refs[5] .. refs[0] released). Also called by the original AddLot / RemoveLot (LT2c4).
    __declspec(noinline) void Destroy();
};
static_assert(sizeof(LotEntry) == 0x40);
static_assert(offsetof(LotEntry, mOriginX) == 0x18 && offsetof(LotEntry, mKeptRect) == 0x2c && offsetof(LotEntry, mTilesMarked) == 0x3d);

// A counted reference kept in step with a source object (two words; row LT2c3). 0x2b1fb0 (__thiscall): unless the held
// object's slot 4 accepts the source, the source's slot 3 becomes the held object (the new one counted, the old released;
// nothing when the same). Called by the display's 0x2aff70 and by 0xa92b20.
struct SourcedRef {
    cIGZUnknown *mObject; // +0
    cIGZUnknown *mSource; // +4
    __declspec(noinline) void Sync();
};
static_assert(sizeof(SourcedRef) == 8);

// 0x2b3560 (__thiscall, ecx and `hint` unused; ret 8): the map's node allocator (GZServiceAllocator, 0x54-byte nodes):
// count * 0x54 bytes from the cached allocator service's slot 3.
void *__fastcall AllocateLotNodes(void *allocator, void *edx, uint32_t count, const void *hint);

using LotEntryMap = std::map<int32_t, LotEntry, std::less<int32_t>, GZServiceAllocator<std::pair<const int32_t, LotEntry>>>;
static_assert(sizeof(LotEntryMap) == 8);

// A tile rectangle as a lot's slot 13 fills it: [x0, x1) x [y0, y1).
struct LotTileRect {
    int32_t x0, y0, x1, y1;
};

class cLotImposterDisplay : public cRZUnknown {
public:
    static constexpr size_t kSize = 0x60;
    static constexpr uint32_t kIid = 0x6c360cec;             // cILotImposterDisplay (the +8 face)
    static constexpr uint32_t kIidMessageTarget2 = 0x452294aa; // the +0xc face
    static constexpr uint32_t kSettingsClass = 0x0ac1887e, kSettingsIid = 0x6bb22f38; // what Shutdown unregisters from

    // The cILotImposterDisplay face (+8). Slots: 0 QueryInterface (0x2b20db), 1 AddRef, 2 Release, 3 Init,
    // 4 Shutdown, 5 Load3D, 6 Load2D (0x2b2000), 7 SetShown, 8 Refresh, 9 Update, 10 SecondMap, 11 FindLot, 12 IsDrawnKind.
    struct Face {
        virtual bool QueryInterface(uint32_t iid, void **out); // 0x2b20db slot 0 (adjustor thunk onto 0x2b2090)
        virtual uint32_t AddRef() { return Owner()->AddRef(); } // slot 1
        virtual uint32_t Release() { return Owner()->Release(); } // slot 2
        // 0x2b1860 slot 3 (sg/cLotImposterDisplayInit.cpp): ReadTunables; mNeighborhood the singleton's slot 6 (counted), the
        // grid's extent its slots 52 / 53; mGrid the singleton's slot 11, m5c the scene graph service's slot 40 (both
        // counted); the +0xc face registered for each message id (slot 5 walk); the settings service (framework slot 5)
        // told slot 4 (the +0xc face, 0x6fbda451, "neighborhoodPropFadeDistance", 0); mInitialised set. True.
        virtual bool Init();
        virtual bool Shutdown();                               // 0x2b2c20 slot 4
        virtual void Load3D(uint32_t arg, uint32_t unused);    // 0x2b2010 slot 5 (ret 8): the owner's Load3D (arg)
        virtual void Load2D(int32_t lotId);                    // 0x2b2000 slot 6 (adjustor thunk onto 0x2af250)
        virtual void SetShown(uint8_t shown);                  // 0x2b2790 slot 7 (ret 4)
        virtual void Refresh();                                // 0x2b2020 slot 8
        // 0x2b3040 slot 9 (ret 4; sg/cLotImposterDisplayInit.cpp): with mFadeDistanceSquared set, m3d clear and a view, each lot of map A
        // whose shape is drawn at the detail level faded by its distance from the view's position (outside the
        // camera's bounds only) through ShapeColor.
        virtual void Update(void *view);
        virtual uint32_t SecondMap(LotEntryMap **out);         // 0x2b1020 slot 10 (ret 4)
        virtual bool FindLot(int32_t key, LotEntry *out);      // 0x2b0fc0 slot 11 (ret 8)
        virtual bool IsDrawnKind(void *object);                // 0x2b2be0 slot 12 (ret 4)
        cLotImposterDisplay *Owner() { return reinterpret_cast<cLotImposterDisplay *>(reinterpret_cast<uint8_t *>(this) - 8); }
    };
    // The cIGZMessageTarget2 face (+0xc).
    struct MessageFace {
        virtual bool QueryInterface(uint32_t iid, void **out); // 0x2b20e3 slot 0 (adjustor thunk onto 0x2b2090)
        virtual uint32_t AddRef() { return Owner()->AddRef(); } // slot 1
        virtual uint32_t Release() { return Owner()->Release(); } // slot 2
        __declspec(noinline) virtual bool DoMessage(cIGZUnknown *message); // 0x2b0890 slot 3 (cLotImposterDisplayMessages.cpp)
        cLotImposterDisplay *Owner() { return reinterpret_cast<cLotImposterDisplay *>(reinterpret_cast<uint8_t *>(this) - 0xc); }
    };

    cLotImposterDisplay();  // 0x2adfa0
    ~cLotImposterDisplay() override; // 0x2ae1d0
    cLotImposterDisplay(const cLotImposterDisplay &) = delete;
    cLotImposterDisplay &operator=(const cLotImposterDisplay &) = delete;

    // 0x2b0f50 (__cdecl): a new display's +8 face (null when the allocation fails).
    static Face *__cdecl Create();
    // 0x2b0fb0 (__cdecl): the class id the nTSSG COM director registers for the display.
    static uint32_t __cdecl ClassId();

    bool QueryInterface(uint32_t iid, void **out) override;    // 0x2b2090 slot 0
    cLotImposterDisplay *DeletingDestructor(uint32_t flags);   // 0x2ae440 slot 3

    // 0x2b24c0: the shown node (m50) taken out of the scene (slot 33's slot 10, when shown) and dropped; each lot of map
    // A unmarked (MarkTiles with 0) when marked, its node (refs[1]) given refs[3] through slot 46 when both are set;
    // then both maps emptied.
    __declspec(noinline) void Clear();
    // 0x2b1040 (ret 0x10): with a lot and the tile grid (m58), every tile of the lot's rectangle (`rect` when `useRect`,
    // else the lot's slot 13) told twice to the grid's slot 23 (the tile, `value`, 1), rows outer; nothing when a corner
    // is off the grid (0..m30 x 0..m34).
    __declspec(noinline) void MarkTiles(cIGZUnknown *lot, uint32_t value, const LotTileRect *rect, bool useRect);
    // 0x2b1a70 (ret 8): whether (x, y) lies in 0..m30 x 0..m34 (signed, inclusive).
    __declspec(noinline) bool InGrid(int32_t x, int32_t y);

    // __stdcall leaves (the original passes ecx through unused).
    // 0x2b26d0: refs[5] told slot 4 (1), then dropped.
    __declspec(noinline) static void __stdcall DropPart(LotEntry *entry);
    // 0x2b2d00: (x, y) moved by (dx, dy) turned by `rotation` quarter turns; `out` untouched for another rotation.
    __declspec(noinline) static void __stdcall RotateOffset(uint8_t rotation, int32_t dx, int32_t dy, int32_t x, int32_t y,
                                                            int32_t *out);
    // 0x2b34c0: refs[1]'s position (slot 53) lowered by ImposterZOffset() given to refs[2] (slot 63).
    __declspec(noinline) static void __stdcall PlaceShadow(LotEntry *entry);
    // 0x2b1aa0 (__thiscall, ecx unused; ret 8): the lot's origin (slot 10) moved to the corner its rotation (slot 23)
    // faces, by its footprint (slot 4's slot 5).
    __declspec(noinline) static void __fastcall LotCorner(void *unused, void *edx, int32_t *out, cIGZUnknown **lot);
    // 0x2af4b0 (__cdecl): whether the name string contains "tree" (Find("tree", 0, false) != -1).
    __declspec(noinline) static bool __cdecl HasTree(cIGZString *text);

    // ---- row LT2c2 (sg/cLotImposterDisplayOutline.cpp) ----
    // 0x2af160 (__cdecl): `out` set to "<name>_imposter" (its slot 31); unless the material manager (GetCachedQueriedObject)
    // has that loaded (slot 31), the named material's definition (slot 33's) is cloned (slot 7, counted), renamed to it
    // (slot 10), given "isImposter" "true" (slot 13) and added to the manager (slot 23, flags 2).
    __declspec(noinline) static void __cdecl NameImposter(const char *name, cIGZString *out);
    // 0x2b0d30 (__stdcall, ecx unused): on, refs[3] coloured (alpha, 1, 1, 1) and, unless m2a, given the "ShapeColor"
    // layer, every shape-ref node under it told slot 29 (0x15, 1), m2a set; off (only when m2a), m2a cleared, the colour
    // white, the layer taken off and the nodes told (0x15, 0).
    __declspec(noinline) static void __stdcall ShapeColor(uint8_t on, float alpha, LotEntry *entry);
    // 0x2b1c70 (ret 4): with the lot's rectangle on the grid, each corner height of the lot (slot 4's slot 16, (w+1) x
    // (d+1) of them, raised by the lot's slot 16) that differs from the grid's (m58 slot 10) by more than 0.01 given to
    // m5c's slot 10, unless the part has flag 0x80 and the lot sits below the grid's base, the ground above it. False
    // when off the grid or the heights don't fit.
    __declspec(noinline) bool PlaceOnGrid(cIGZUnknown **lotRef);
    // 0x2b1140 (ret 0xc): refs[4] (the outline) taken off m50 and dropped; then for `mode` 1-5 the outline material the
    // lot's kind and state call for (none: no outline), the outline made by m5c's slot 14 into refs[4] and put under m50.
    __declspec(noinline) void UpdateOutline(LotEntry *entry, int32_t mode, uint32_t arg);
    // 0x2b1480 (ret 0x10): the same with modes 1-4, mode 4 choosing by the family's size (`extra` added) or mNeighborhood's count
    // (against `limit`).
    __declspec(noinline) void UpdateOutline2(LotEntry *entry, int32_t mode, int32_t limit, uint32_t extra);
    // 0x2b17c0 (ret 8) / 0x2b1810 (ret 0xc): a new mode (m38) redoes every lot's outline of map A.
    __declspec(noinline) void SetOutlineMode(int32_t mode, uint32_t arg);
    __declspec(noinline) void SetOutlineMode2(int32_t mode, int32_t limit, uint32_t extra);
    void DropOutline(LotEntry *entry);
    void PutOutline(LotEntry *entry, cRZString &name);

    // ---- row LT2c2b (sg/cLotImposterDisplayInit.cpp) ----
    // 0x2b20f0 (no arguments, ecx unused): for each directory of the app's option 0x4c9faa54 list, last first, that
    // exists, the ini there read for [ImposterDisplayTunables] ImposterZOffset into the game float 0xffae00 (1.0 when
    // the key is missing).
    __declspec(noinline) static void ReadTunables();

    // ---- row LT2c3 (sg/cLotImposterDisplayBuild.cpp) ----
    // 0x2b1b40 (__cdecl): the node's children (slot 52 / 42, first each time) moved, counted across the move, under a new
    // node of class 0xe519c933 (framework slot 3, id 0xe519c92c; slots 46 / 45); when any moved, that node's shapes merged
    // (MergeShapes) and, merged, the result added to the node (slot 45).
    __declspec(noinline) static void __cdecl GroupChildren(cIGZUnknown *node);
    // 0x3bbbc0 (__cdecl): the node's shape children (slot 44 over id 0xa516cd10) with a positive count (slot 98) given to
    // a combiner (class 0xafd79c10); with any given, a group node (0x65245517) with one flora part (0xfc6eb1f7) built from
    // the combiner's builder face (0x5ba38381), "Props" and "Shade" layers around the part, the combiner's props named on
    // the part (slot 34), the combiner finished, and the group's shape face into `out` (the result). False otherwise.
    __declspec(noinline) static bool __cdecl MergeShapes(cIGZUnknown *node, cIGZUnknown **out);

    // ---- row LT2c3c (sg/cLotImposterDisplayGeometry.cpp) ----
    // 0x2aff70 (__stdcall, ecx unused; ret 8): with refs[3], a geometry node (0x7ba3838c) holding an indexed mesh builder
    // (0x9bffc10d, needed) and a bounding volume builder (0x1cfeceb8); refs[3]'s container (ContainerOfSubtree) gives the
    // "terrain" triangle group's positions and normals (each re-indexed by its linkage alias) and, for each subset 0 ..
    // lastSubset, a group "subset%d" of the group's corners. Unless the positions number 4 or the lot's corner count
    // (refs[0] slot 13): the mesh finished, a new shape (0xfc6eb1f7) given the node (slot 41) and the terrain material's
    // names (BindNamedBuilderItems), and added to refs[2] (slot 94); true. False otherwise.
    __declspec(noinline) static bool __stdcall BuildTerrainShape(LotEntry *entry, uint32_t lastSubset);

    // ---- row LT2c3b (sg/cLotImposterDisplayNode.cpp) ----
    // 0x2af4d0 (ret 8): the entry rebuilt for the lot (false without one): refs[0] the lot, refs[1..4] emptied, the lot's
    // slot 10 into m18 / m1c, m20 set, m21 cleared, m24 its part's slot 10. A creator (class 0x4d892b0b) that takes the
    // lot (slot 3 of its slot 18) gives the tree (refs[3], slot 5; m29 its slot 8): the tree's children taken off one by
    // one, shape children kept (the last), the others sorted into two new groups (0xe519c933) by their group name ("SWX"
    // or a tree with the app's slot-33 weather on), each group's shapes merged back in, the kept shape grouped
    // (GroupChildren, "WeatherLight" bits with weather) and added, and the tree's resource key handed to the persist
    // system's manager (slot 10). With a tree, refs[1] a new imposter node (0x65246462) holding it and, in 3D, refs[2] a
    // shadow node (0x65245517) tagged 999; without one, the system's builder (cTSSGSystem slot 40, its slot 13 over the
    // lot's rectangle) builds refs[1] (m21 set). refs[1] tagged 999 in 3D, else given the "Practical" bit; true with it.
    __declspec(noinline) bool BuildLot(cIGZUnknown *lot, LotEntry *entry);

    // ---- row LT2c4 (sg/cLotImposterDisplayLots.cpp) ----
    // 0x2b2da0 (ret 8): the lot's terrain names (m5c's slot 20 fills a vector of cRZStrings for `place`, the lot's
    // {x, y, corner x, corner y}); with any, and BuildTerrainShape done for their count, each name's imposter material
    // (NameImposter) set on refs[2]'s first shape (slot 93, counted) for subset i (slot 34, "subset%d"); then PlaceShadow
    // when refs[2] is set (mTilesMarked set), the lot's tiles marked (MarkTiles, 1) and its heights put on the grid
    // (PlaceOnGrid). The names destroyed (slot 33 (0)) and their buffer freed either way.
    __declspec(noinline) void BuildLotTerrain(LotEntry *entry, const int32_t *place);
    // 0x2b27e0 (ret 4): unless the entry lacks the lot or its node, or its node was built by the builder (m21): the
    // lot's quarter turn (m24 less its part's slot 10) and its footprint (the part's slot 5); off the grid, the node (and
    // the 3D shadow node, when it hangs under mNode) taken out of mNode (slot 46) if shown (m28 cleared); on it, put in
    // (slot 45; in 3D the shadow node too, after BuildLotTerrain when it has no shapes, slot 98) if not (m28 set), the
    // node turned about the game's axis 0xffae28 by the turn less m44 (slot 65, a quaternion) and moved (slot 64) to the
    // corner the turn faces, in tiles of 10: in 3D at the lot's height (slot 16) plus the Z offset 0xffae00 when m20, else
    // at the grid's (mGrid slot 12) plus it, or 0; in 2D through the state service's mapper (slot 37's slot 14) at the
    // lot's height less m40.
    __declspec(noinline) void PlaceLot(LotEntry *entry);
    // 0x2b1ec0 (ret 0x10): with mNeighborhood, map A's entry for `key` (false without one) given the lot's origin (m18 / m1c) and
    // `shown` (m20); nothing more when all three were already so. Else PlaceLot; shown, with mRectKept and the tiles marked, the
    // old rectangle (mKeptRect) unmarked, the shadow placed, the lot's tiles marked again and mRectKept cleared; then RefreshLot when
    // `shown`, else DropPart. True.
    __declspec(noinline) bool MoveLot(int32_t key, int32_t x, int32_t y, uint8_t shown);
    // 0x2b2700 (ret 0xc): the same for the lot's turn (m24) and `shown` (m20), without the tiles.
    __declspec(noinline) bool TurnLot(int32_t key, int32_t turn, uint8_t shown);
    // 0x2b25a0 (ret 4): map A's entry for `key` (false without one) dropped (DropPart), its tiles unmarked when marked;
    // with a node: taken out of mNode (and, in 3D, the shadow node) when shown (m28 cleared), the tree (refs[3]) taken off
    // the node (slot 46), the shadow released. The entry erased. True.
    __declspec(noinline) bool RemoveLot(int32_t key);
    // 0x2af430 (ret 4, the argument unused; face slot 5 through 0x2b2010): 3D (m3d set, m40 / m44 cleared), mNeighborhood the
    // singleton's slot 6 (counted); with it, Clear and every lot mNeighborhood lists (slots 54 / 55) added (AddLot).
    __declspec(noinline) void Load3D(uint32_t unused);
    // 0x2af250 (ret 4; face slot 6 through the thunk 0x2b2000): mNeighborhood as Load3D, then 2D (m3d, m40, m44 cleared); with mNeighborhood,
    // Clear; the lot mNeighborhood gives for `lotId` (slot 57), when there is one, must be drawn (face slot 12, else nothing more):
    // m40 its height (slot 16), m44 its turn (slot 23's byte). The view's area (the state service's slot 37's slot 13)
    // less one tile each side; every other lot mNeighborhood lists (slot 18 its id) whose rectangle (slot 12) lies inside added.
    __declspec(noinline) void Load2D(int32_t lotId);
    // 0x2b3520: when shown (mShown), the view (GetGameStateController) of kind 0xbea28c2 (slot 5) with a lot (slot 9): Load2D
    // for that lot's id (slot 18).
    __declspec(noinline) void Reload2D();

    // ---- rows LT2c4b / LT2c4c (sg/cLotImposterDisplayAdd.cpp) ----
    // 0x2aeb80 (ret 4): with the entry's node (refs[1]), the effect (refs[5]) the lot's state calls for: the families
    // (the singleton's slot 9) and owners (slot 10) asked about the lot (its id, kind (slot 32), owner (slot 33), its
    // families (slots 42 / 43)) for whether it wants one and its name (one of eight static strings). A lot without one
    // yet must be on the grid (mGrid slot 43 at its centre). Wanted and missing: made by the effects manager (0xb39000,
    // slot 14 by name), started (slot 3 (0)) and moved (slots 19 / 10) over the lot's centre, 2 above the top of its
    // node's bounds (GrowByShapeBounds; the grid's height when they are empty). Not wanted and there: DropPart.
    __declspec(noinline) void RefreshLot(LotEntry *entry);
    // 0x2ae460 (ret 4): the lot's entry (key its id), unless its part takes slot 24 (0x10) or the one-lot view shows it
    // (true). BuildLot fails: the entry (as built) into map B only, false. Else, in 3D, its outline (UpdateOutline2 with
    // m38); a data holder ("LotData", "LotId") given to its node; mNode made (framework class 0x65246462, put in the
    // scene when shown) if missing, and the node (and in 3D the shadow) put under it (m28 set); the entry into map A,
    // then map B; map A's entry (the one already there for the key, if any) turned (m24 the lot's slot 22) and placed
    // (PlaceLot), and in 3D refreshed (RefreshLot) and, on the grid, its terrain built (BuildLotTerrain over slot 12's
    // rectangle). True.
    __declspec(noinline) bool AddLot(cIGZUnknown *lot);

    Face mFace;                           // +0x08 0xdb38fc
    MessageFace mMessageFace;                // +0x0c 0xdb3934
    bool mInitialised = false;               // +0x10
    LotEntryMap mLots;                       // +0x14 map A, by lot id
    LotEntryMap mSecond;                     // +0x1c map B
    uint8_t mShown = 1;                      // +0x24 m50 is in the scene (the byte SetShown was given)
    MessageIdSet mMessageIds;          // +0x28 the messages the +0xc face registers for
    int32_t mGridMaxX;                       // +0x30 (not set by the constructor)
    int32_t mGridMaxY;                       // +0x34
    int32_t mOutlineMode = 0;                // +0x38
    // UNKNOWN: the constructor 0x2adfa0 writes the word at +0x3c as 0x100 (0x2ae06b: this byte 0, m3d 1); no display body in src/sg/cLotImposterDisplay*.cpp reads or writes it (the same offset in LotEntry is mRectKept)
    uint8_t mUnidentified3c = 0;                   // +0x3c
    uint8_t m3d = 1;                         // +0x3d
    float m40 = 0.0f;                        // +0x40 2D: what PlaceLot takes off the lot's height
    int32_t m44 = 0;                         // +0x44 quarter turns PlaceLot takes off each lot's
    int32_t mFadeDistanceSquared = 0x9c4;    // +0x48 the fade distance squared (the settings service's 0x6fbda451 message gives the distance); 0 turns the lots' colouring off
    // UNKNOWN: never read or written in cLotImposterDisplay*.cpp; released on destruction.
    fx::CountedRef<cIGZUnknown> mUnidentified4c; // +0x4c
    fx::CountedRef<cIGZUnknown> mNode;       // +0x50 the node shown in the scene (slot 33's slots 8 / 10)
    fx::CountedRef<cITSNeighborhood> mNeighborhood; // +0x54 the globals' neighbourhood (counted)
    fx::CountedRef<cIGZUnknown> mGrid;       // +0x58 the tile grid (slot 23)
    fx::CountedRef<cIGZUnknown> mNHoodTerrain; // +0x5c
};

static_assert(offsetof(cLotImposterDisplay, mFace) == 8 && offsetof(cLotImposterDisplay, mMessageFace) == 0xc);
static_assert(offsetof(cLotImposterDisplay, mLots) == 0x14 && offsetof(cLotImposterDisplay, mSecond) == 0x1c);
static_assert(offsetof(cLotImposterDisplay, mShown) == 0x24 && offsetof(cLotImposterDisplay, mMessageIds) == 0x28);
static_assert(offsetof(cLotImposterDisplay, mGridMaxX) == 0x30 && offsetof(cLotImposterDisplay, m3d) == 0x3d);
static_assert(offsetof(cLotImposterDisplay, mFadeDistanceSquared) == 0x48 && offsetof(cLotImposterDisplay, mNode) == 0x50);
static_assert(offsetof(cLotImposterDisplay, mNHoodTerrain) == 0x5c);
static_assert(sizeof(cLotImposterDisplay) == cLotImposterDisplay::kSize);

// Shared scene-graph helpers (__cdecl; sg/cLotImposterDisplayGeometry.cpp). Callers include the rug and flora geometry
// nodes as well as the lot imposter.
// 0x3bc4d0: the subtree's shape-ref node (ShapeRefOfNodeOrSubtree, counted), walked down first children (slot 40, as
// shape-ref nodes) while it has children (slot 52) and no shapes (slot 98); its first shape (slot 93) asked for the
// shape face (0x3c6eb1f0) into `out`. False when there is no node, no shape, or the shape says no.
__declspec(noinline) bool __cdecl FirstShapeOfSubtree(cIGZUnknown *node, cIGZUnknown **out);
// 0x3bbb30: that shape's slot 50 object given `out` (FillGeometryContainer); the shape released. `out` is written by the
// object only.
__declspec(noinline) bool __cdecl ContainerOfSubtree(cIGZUnknown *node, cIGZUnknown **out);
// 0x3bc690 (lane 261113f; callers cRugGeometryNode's vf3 0x315bd0 and cMergedGeometryNode's AddSource 0x34ef50): the
// same walk from `node` itself, uncounted: no shape-ref lookup first and no reference held on the nodes walked (each
// child's shape-ref face is taken, the walk moved to it, and the face released). False on a null node.
__declspec(noinline) bool __cdecl FirstShapeOfNode(cIGZUnknown *node, cIGZUnknown **out);

} // namespace nTSSG
