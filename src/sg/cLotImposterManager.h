#pragma once
// nTSSG::cLotImposterManager (lane 261108j, scenegraph row LT2b): the scene graph's lot imposter manager (framework
// class made by the factory 0x367790; cTSSGSystem keeps it), which builds the neighbourhood view's low-detail lot models
// (cLotImposter, sg/cLotImposter.h). This row is its life cycle and its definitions file: construction, destruction,
// the COM slots, Init / Shutdown, the message face and the object-imposter definitions (the parser that reads them).
// The generation path (slot 5 0x367800 and what it calls, slots 6 / 7 / 9 and the definitions command
// cObjectImposterCommand, vtable 0xdbb480) is row LT2b2 (split in docs/subsystems/scenegraph.md, "LT2b2 scout").
// RVAs 1.18.0.187. Names of slots and fields are ours (tentative unless the status entry says otherwise).
//
// 0x1c4 bytes. Interfaces: the manager at +0 (vtable 0xdbb3c4, 10 slots: 0 QueryInterface, 1 AddRef (shared 0x15e520),
// 2 Release, 3 Init, 4 Shutdown, 5 generate, 6, 7, 8 the deleting destructor, 9), cIGZMessageTarget2 at +4 (vtable
// 0xdbb3f0: QueryInterface / Release thunks, AddRef shared 0x1f4daf, 3 DoMessage).
//
// Standalone shape (docs/standalone-shape.md): a real class on its two interfaces since lane 261213z (cILotImposterManager
// at +0, cIGZMessageTarget2 at +4; our compiler's tables). The factory is the only caller of the constructor and is
// hooked, so no live manager carries the image's tables and the original slots are trapped (in effect through callers);
// LoadDefinitions (also called by slot 5) and the non-virtual leaves stay hooked at their RVAs. The definitions' Clear 0x3f7a20 and the map erase 0x362470 are reached only from
// ours (in effect through callers).
#include "game/owned.h"
#include "gz/CommandParser.h" // cCommandT, cIArguments
#include "gz/cIGZMessageTarget2.h"
#include "gz/cTextureAtlas.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "rz/cRZString.h"
#include "sg/cImposterSliceRecord.h"
#include "sg/cLotImposterDesignModes.h"
#include "sg/cShape.h" // ShapeMaterialHandle
#include "sg/cTSSliceImposterCreator.h"
#include "ts/CountedRef.h"
#include "ts/PersistKey.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include "rz/MessageIdSet.h"
#include <string>
#include <vector>

class cIGZUnknown;
namespace nGZSceneGraph {
class cIIndexedMeshBuilder; // sg/cIndexedMeshBuilder.h
}
namespace nTSWorld {
class cIWallEdge;
class cIWorldDB; // world/cWorldDB.h
class cIWorldRoof;
}

namespace nTSSG {

// A cRZString member built and destroyed by hand, as the original's inlined code does (Construct 0x144f5b's work;
// Destruct: the vtable stored again, then the std::string destroyed).
struct cImposterString {
    union {
        cRZString s;
    };
    cImposterString() { s.Construct(); }
    explicit cImposterString(const char *text) { s.Construct(text); }
    // The library's copy (the map nodes' keys and values): the text copied, the refcount 0.
    cImposterString(const cImposterString &other)
    {
        s.Construct();
        s.mString = other.s.mString;
    }
    // The text assigned unless it is the same string (the refcount kept).
    cImposterString &operator=(const cImposterString &other)
    {
        if (this != &other) s.mString.assign(other.s.mString.data(), other.s.mString.size());
        return *this;
    }
    ~cImposterString() { s.Destruct(); }
};
static_assert(sizeof(cImposterString) == 0x20, "cRZString");

// Two strings (0x40 bytes; destroyed by 0x257860: the second, then the first).
struct cImposterStringPair {
    cImposterString first;
    cImposterString second;
    cImposterStringPair() = default;
    cImposterStringPair(const char *a, const char *b) : first(a), second(b) {}
};
static_assert(sizeof(cImposterStringPair) == 0x40, "two cRZStrings");

// The definitions map's order: std::operator< on the texts (0x144a19).
struct cImposterKeyLess {
    bool operator()(const cImposterString &a, const cImposterString &b) const { return a.s.mString < b.s.mString; }
};
// The entries map's order: the first texts, then the second (each by std::operator<).
struct cImposterPairLess {
    bool operator()(const cImposterStringPair &a, const cImposterStringPair &b) const
    {
        if (a.first.s.mString < b.first.s.mString) return true;
        if (b.first.s.mString < a.first.s.mString) return false;
        return a.second.s.mString < b.second.s.mString;
    }
};
using cImposterEntries = std::map<cImposterStringPair, cImposterStringPair, cImposterPairLess>;

// One object-imposter definition (the definitions map's value: 0x28 bytes): the model's name and its entries (node 0x90,
// erased by 0x362410): a design mode (subset, material) of the model -> the one the imposter uses. Filled by the
// definitions command (lane 261111u).
struct cImposterDefinition {
    cImposterString name;     // +0x00
    cImposterEntries entries; // +0x20

    cImposterDefinition() = default;
    // 0x3f72b0 (thiscall, ret 4, returns this): the name from `model` (empty for null), no entries.
    explicit cImposterDefinition(const char *model);
    // 0x3f73b0: the entries, then the name.
    ~cImposterDefinition() = default;
    cImposterDefinition(const cImposterDefinition &) = default;
    // 0x3f7430 (ret 4, returns this): the name assigned (unless the same string), the entries replaced by a copy of
    // `other`'s (unless the same map).
    cImposterDefinition &operator=(const cImposterDefinition &other);
    // 0x3f7500 (ret 0x10): entries[(a, b)] = (c, d), inserted or overwritten; nothing when any of the four is null.
    void AddEntry(const char *a, const char *b, const char *c, const char *d);
    // 0x3f8300 (ret 8): the entry for `key` copied into `out` (each string assigned unless the same one): true; false,
    // `out` untouched, without one.
    bool Find(const cImposterStringPair *key, cImposterStringPair *out);

    // The hook shapes of the constructor and destructor (this in ecx).
    static cImposterDefinition *__fastcall Construct(cImposterDefinition *self, void *edx, const char *model);
    static void __fastcall Destruct(cImposterDefinition *self, void *edx);
};
static_assert(sizeof(cImposterDefinition) == 0x28, "definition");

// The object-imposter definitions (manager +0x18c): a word the constructor sets, then the map by name (node 0x58).
struct cImposterDefinitions {
    uint32_t mId = 0x0c9a719c;                                                   // +0x00 (not read)
    std::map<cImposterString, cImposterDefinition, cImposterKeyLess> mDefinitions; // +0x04

    void Clear(); // 0x3f7a20 (thiscall): every definition destroyed (the erase 0x362470), the map left empty
    // 0x3f7890 (ret 8): a definition `name` -> `model` (no entries) unless `name` is already defined (then nothing).
    // `name` must not be null (its length is taken unchecked).
    void Define(const char *name, const char *model);
    // 0x3f76e0 (ret 0x18): as the two-argument form with the entry (a, b) -> (c, d) added (AddEntry); when `name` is
    // already defined the entry goes to that definition and `model` is ignored.
    void Define(const char *name, const char *a, const char *b, const char *model, const char *c, const char *d);
    // 0x3f83d0 (ret 8): `out` cleared; the first definition, in key order, whose key (a wildcard pattern) matches
    // `loaded`'s tag (case-insensitive) names `out` (SetName, no level-of-detail strip), and each of `loaded`'s modes with
    // an entry there adds the entry's pair to `out` (AddDesignMode): true. False when none matches.
    __declspec(noinline) bool Map(cDesignModes *loaded, cDesignModes *out); // (stood in for by tests of its callers)
};
static_assert(sizeof(cImposterDefinitions) == 0xc, "definitions");

// A pointer released through its virtual base (vbptr at +4, entry 1; slot 2 there).
struct cVirtualBaseRef {
    void *mObject = nullptr;
    cVirtualBaseRef() = default;
    cVirtualBaseRef(const cVirtualBaseRef &) = delete;
    cVirtualBaseRef &operator=(const cVirtualBaseRef &) = delete;
    ~cVirtualBaseRef();
    void Reset(); // empties the slot, then releases the old object (if any)
};

// The +0xb0 member: cTSSliceImposterCreator (src/sg/cTSSliceImposterCreator.h, lane 261129n).

// A point of the +0x1bc height map (x, y) and the map's order: by x, then by y (plain float compares, so NaN keys are
// equivalent to everything at their level).
struct cHeightKey {
    float x;
    float y;
};
struct cHeightKeyLess {
    bool operator()(const cHeightKey &a, const cHeightKey &b) const
    {
        if (a.x < b.x) return true;
        if (b.x < a.x) return false;
        return a.y < b.y;
    }
};

// The m140 slice record (0x50 bytes) is cImposterSliceRecord (sg/cImposterSliceRecord.h).

// A lot tile as the world database's slot 62 takes it.
struct cImposterTile {
    int32_t x;
    int32_t y;
    int32_t level;
};

// The manager's interface (iid 0x0bc4a393; the image's table 0xdbb3c4, 10 slots).
class cILotImposterManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;                                                               // 3
    virtual bool Shutdown() = 0;                                                           // 4
    virtual void Generate() = 0;                                                           // 5
    virtual void LoadNamedLot(const char *text) = 0;                                       // 6
    virtual uint8_t LoadImposterScene(const char *name, const char *text, void **out) = 0; // 7
    virtual ~cILotImposterManager() = default;                                             // 8 (deleting)
    virtual void LoadCurrentLot() = 0;                                                     // 9
};

class cLotImposterManager : public cILotImposterManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdbb3c4;        // cILotImposterManager at +0
    static constexpr uint32_t kMessageVTable = 0xdbb3f0; // cIGZMessageTarget2 at +4
    static constexpr size_t kSize = 0x1c4;
    static constexpr uint32_t kIid = 0x0bc4a393;
    static constexpr uint32_t kIidMessageTarget2 = 0x452294aa;
    static constexpr uint32_t kMessageGenerate = 0xdc;      // the message the constructor registers for
    static constexpr uint32_t kDefinitionsOption = 0xcc9a696d; // the app's file list for the definitions
    static constexpr uint32_t kParserClass = 0xeaaad987;    // the command parser (framework class, iid 0x95035f4)
    static constexpr uint32_t kParserIid = 0x095035f4;

    cLotImposterManager();           // 0x362a10
    ~cLotImposterManager() override; // 0x362de0 (slot 8, the deleting destructor 0x3630f0)
    cLotImposterManager(const cLotImposterManager &) = delete;
    cLotImposterManager &operator=(const cLotImposterManager &) = delete;

    // 0x367790 (__cdecl): a new manager (null when the allocation fails).
    static cLotImposterManager *__cdecl Create();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x369530 slot 0 (thunk 0x36957d at +4)
    uint32_t AddRef() override { return ++mRefCount; }      // slot 1 (the shared 0x15e520; thunk 0x1f4daf at +4)
    uint32_t Release() override;                            // 0x3697e0 slot 2 (thunk 0x3697f5 at +4)
    bool Init() override;                                   // 0x369140 slot 3
    bool Shutdown() override;                               // 0x36c630 slot 4
    // 0x3668d0 (the +4 face's slot 3): message 0xdc runs Generate when mGenerateOnMessage is set (the message's
    // 0x65297976 holder asked for and released around it).
    bool DoMessage(void *message) override;
    __declspec(noinline) void LoadDefinitions();   // 0x369590

    // Generation-path leaves (lane 261111q, row LT2b2).
    __declspec(noinline) void ReleaseGenerationState();    // 0x369800: m03c[4..7] reset, m05c / m068 / m074 emptied, the slice creator's Release
    __declspec(noinline) void ReleaseGenerationServices(); // 0x3698f0: m038, then m03c[0..3] reset (each slot emptied, then released)
    int32_t SliceCount() const;       // 0x368f50: (m0a4 - 2 * m150) / m14c, signed
    float SliceCountF() const;        // 0x368f70: the same as a float
    bool HasSliceBorder() const;      // 0x366fc0: m198[2] set and m150 > 0
    // 0x368fa0 (__cdecl): builds `out` as "LotSnapshot_<W/S/E/N>_<n>" for direction 0..3, else "LotSnapshot_<n>".
    __declspec(noinline) static cRZString *__cdecl SnapshotName(cRZString *out, int32_t n, int32_t direction);

    // Lane 261111r (row LT2b2a). mPlacement is the world database (nTSWorld::cIWorldDB, src/world/cWorldDB.h): the slots
    // named below are its.
    // 0x3677f0 (__cdecl): the class id the nTSSG COM director registers for the manager.
    static uint32_t __cdecl ClassId();
    // 0x369430: every atlas destroyed (the vector keeps its storage).
    __declspec(noinline) void ClearAtlases();
    // 0x369070 (ret 4): the ground height (slot 64) at the tile nearest to the point (x, y) in world units (slot 87 the
    // tile size; each coordinate divided by it, rounded half up through double).
    __declspec(noinline) float GroundHeightAt(const float *xy);
    // 0x369460: whether every tile of the lot rectangle's size is within 0.1 of tile (0, 0)'s ground height (slot 64).
    // ORIGINAL-BUG: the tiles read are (0..width-1, 0..height-1) from the world's corner, not the lot's.
    __declspec(noinline) bool IsFlat();
    // 0x363120 (ret 8): the height map's value at `key` raised to `height` (inserted when absent).
    __declspec(noinline) void KeepHighest(const cHeightKey *key, float height);
    // 0x363250 (ret 8): KeepHighest for (p[0], p[1]) with p[2], or with the ground height there when not `given`.
    __declspec(noinline) void AddHeight(const float *p, bool given);
    // 0x36c7a0: the lot rectangle from the world (slots 81-84, the insets m178, ten tiles off each side the current
    // lot's view (cached slot-23 service, kinds 0xbea28c2 / 0x2c1805b0 / 0xcc181346) asks for), every tile's elevation
    // asked once (slot 62, results unused), then the ground height range, the top level's walls added to the maximum.
    __declspec(noinline) void ComputeLotBounds();
    // 0x368de0 (__stdcall): the current lot's name (the cached slot-23 service's slot 9, its slot 19) into `out` (its
    // slot 17); false without a lot.
    __declspec(noinline) static bool __stdcall CurrentLotName(void *out);
    // 0x36c690 (__cdecl): every pixel's colour (slot 38, three channels) of level 0 scaled by 1 / the scene graph
    // system's (0x20defb) slot 48 object's slot 23 (`which`), written back opaque (slot 19).
    __declspec(noinline) static void __cdecl ScaleImage(void *image, int32_t which);
    // 0x366fe0 (ret 4): when m198[1] is set and m150 > 0, for every slice record on texture `index` (m05c), the border rings 1..m150
    // around the slice's pixel rectangle filled from its edge pixels (slots 39 / 20 of the texture image).
    __declspec(noinline) void CopySliceBorders(int32_t index);
    // 0x3632b0 (ret 4): a place for the slice record's tiles (its columns x m14c by 0x3f6a30's rows x m14c, plus the
    // border on each side) in the first atlas with room, else in a new m0a4-square one (dropped again when even that
    // has no room: the record's texture stays -1); the record gets the atlas index and the inner rectangle in 0..1.
    __declspec(noinline) void PlaceSlice(cImposterSliceRecord *record);
    // 0x368e20 (__stdcall, ret 0x10; ecx unused): the lot `name` names (the app's slot 56 with it, else the cached
    // slot-23 service's slot 9; none: false). Its slot 8 string (slot 7 length, slot 6 text) is given to the persist
    // system's (0x10faf6c) slot 11, whose answer is the resource group (*group); then the persist system's slot 34 opens
    // {0xe519c933, group, 1, 0} as type 0x656b8f0c into *out, and its answer is the result. `unused` is never read.
    __declspec(noinline) static bool __stdcall OpenLotResource(void *name, void *unused, uint32_t *group, void **out);
    // 0x366460 (ret 4): OpenLotResource for `name` (given a string of the current lot's name, slot 23's 6 / 8, which
    // it does not read); when it opens, every key in the resource manager's (0x20deb5) slot 5 list for
    // {0xac506764, group, 0x486d, 0} (type 0x6cd04176) is forgotten (the manager's ForgetResource, slot 10) and
    // deleted from the opened segment (DeleteRecord, slot 26), then that key itself; the list and the segment are
    // released.
    __declspec(noinline) void LoadLotResources(cRZString *name);
    // 0x36c510 (ret 4): the lot `text` names (the app's slot 56 with a string of it, else the cached slot-23 service's
    // slot 9); when there is one, m080 becomes its slot 8 string (m080's slot 16) followed by "!" when m01c, else "_".
    __declspec(noinline) void SetImposterName(const char *text);

    // Lane 261111s (LT2b2a's left rows and row LT2b2).
    // 0x365410 (ret 8): `target`'s SetFromObject with `object` first (true: done, true). Otherwise two fresh design mode
    // sets: the first loaded from `object` (LoadFromObject, answer unused), the definitions (+0x18c, Map) asked to map it
    // into the second; when they do, `target` takes the second (Take) and that is the answer, else false. Both sets are
    // destroyed (the second first).
    __declspec(noinline) bool ApplyDefinition(void *object, cDesignModeNode *target);
    // 0x364940: the generation services made through the director framework (slot 3), each slot emptied and its old
    // object released first (the framework fetched before that): m038 the indexed mesh builder (0x9bffc10d), m03c[0] the
    // geometry node (0x7ba3838c), m03c[2] the shape-ref node (0x65245517), m03c[1] the shape (0xfc6eb1f7), m03c[3] the
    // resource node (0xe519c933). Then wired: m03c[0]'s slot 32 with m038's virtual base, a new bounding volume builder
    // (0x1cfeceb8, held for the call) the same way, m03c[1]'s slot 41 (m03c[0], 0), m03c[2]'s slot 94 (m03c[1]) and
    // m03c[3]'s slot 45 (m03c[2]); the builder released.
    __declspec(noinline) void CreateGenerationServices();
    // 0x369960 slot 6 (ret 4): LoadLotResources for a string of `text`.
    void LoadNamedLot(const char *text) override;
    // 0x369a30 slot 9: LoadLotResources for the current lot's name, when there is a current lot (CurrentLotName).
    void LoadCurrentLot() override;

    // Lane 261111v (row LT2b2b): the lot's wall, roof and terrain geometry. m038's object is the indexed mesh builder
    // (slots 0 Begin, 1 End, 9 position, 10 normal, 11 uv, 27 material, 28 / 29 primitive begin / end, 34 indices).
    // 0x365990: the atlases cleared (ClearAtlases) and m140 emptied, then the roof partitions (the world's slot 39, its
    // slot 40 kind 7) walked with the roofs (slot 36) held: every level cell's (slot 11) wall rings 0 and 2 (slot 2), each
    // piece not skipped (slot 34) built into a record (Build, at most SliceCount columns); one taller than SliceCountF is
    // split (Split) first. Each record (or piece of it) is placed (PlaceSlice) and kept in m140 when it got a texture.
    __declspec(noinline) void CollectRoofSlices();
    // 0x365d40: the same for the wall partitions (kind 10), without the clears; a cell whose first ring's id (the
    // partitions' slot 50 with the first piece's two vertex positions) is flagged (DividesRoomKind1) or of kind 3
    // (IsKind3) is skipped whole.
    __declspec(noinline) void CollectWallSlices();
    // 0x3661a0: both collections, then (when any slice was kept) one quad per slice into m038 (stage 0), material
    // "walls_<texture>" per change of texture; slices below level 0 add their top corners to the height map first.
    __declspec(noinline) void BuildWallMesh();
    // 0x366180: the flat (IsFlat) or the triangulated terrain.
    __declspec(noinline) void BuildTerrain();
    // The folded 0x144910 on this: whether the terrain meshes carry normals (always).
    bool HasTerrainNormals() const { return true; }
    // 0x365670: the lot rectangle as a grid of ten-tile cells into m038 (stage 1, "terrain"): the ground height (slot 64)
    // at every grid point, uv sets per the 0x2919e0 flags, an up normal when normals are on.
    __declspec(noinline) void BuildFlatTerrain();
    // 0x363b90: the height map, the grid points and every lot point whose ring of ground heights differs from its
    // elevation (slot 62) by more than 4.1 in total triangulated by a local mesh (0xb544f0 family) into m038 as "terrain".
    __declspec(noinline) void BuildTerrainMesh();
    // 0x3654d0: every roof (the world's slot 36, ids from its slot 28, each its slot 25) drawn into m038 as
    // "rooves_<i>" (0x400d60).
    __declspec(noinline) void DrawRoofs();
    // 0x364b60: when the level service (0x20df51) shows imposters (slot 17), every awning (the cached world's slot 60) of
    // every lot tile on every level placed by a cAwningImposter (Place 0x401210, sg/cAwningImposter.h) under m03c[2].
    __declspec(noinline) void PlaceObjectImposters();

    // Lane 261112a (row LT2b2d): saving a generated imposter. The images m03c[4..7] (terrain, canvas, terrain light map,
    // roofs), the slice creator's images (mSliceCreator.Image), m05c's wall atlases and m068's materials each have a
    // resource face (images: slot 5; materials: slot 9) that is named, keyed, given the opened lot resource, marked
    // (slot 16 with 1), its key (slot 22) appended to the resource list's keys (the framework's 0xac506764 list, its
    // slot 7) and saved (slot 10); then m03c[0]'s 0x9b4bbca3 face, m03c[1]'s slot 33 and m03c[3]'s slot 62 resources;
    // the list stored under {0xac506764, group, 0x486d, 0} (its slot 5's slot 4) and closed (its slot 4 with 0).
    // 0x369cc0 (ret 8): by instance: each face keyed (slot 13) with `group` and an instance counting up from 0x486d (the
    // images named first, slot 13 of the image: m080 followed by "terrain" and so on), given `opened` with slot 15.
    // ORIGINAL-BUG: m03c[4] (the terrain) is used without a null check, unlike the other images.
    __declspec(noinline) void SaveByInstance(void *opened, uint32_t group);
    // 0x36a6f0 (ret 8): by name: an imposter desc for `opened` first (AddImposterDesc), then each face named (slot 12,
    // with `opened`): m080 followed by "terrain_txtr" ..., the fences and walls "%sslices_%d%s" / "%swalls_%d%s" with
    // the face's slot 18 text, the materials their slot 19 text then the face's slot 18; the shape (m03c[1]'s slot 33)
    // and the 0x9b4bbca3 face only named and marked (no key, no save).
    __declspec(noinline) void SaveByName(void *opened, uint32_t group);
    // 0x369ae0 (ret 4): the lot `text` names opened (OpenLotResource, given the current lot's name too); when it opens,
    // saved by name when m01c, else by instance; the opened resource released.
    __declspec(noinline) void SaveImposter(const char *text);
    // 0x366980: every image written (cImposterImageWriter::WriteTop, format 0x33) as a PNG under the app's directory
    // option 0x0be3ca74 (GetAppOptionText) followed by m080: "walls_<i>.png" (m05c), "slices_<i>.png" (the fences),
    // "terrain.png", "canvas.png", "terrainLmap.png", "roofs.png" (m03c[4..7], when set).
    __declspec(noinline) void WriteImages();

    // Lane 261112b (row LT2b2e): the generated shape's materials and textures.
    // 0x3672e0: m03c[0]'s slot 34, then m03c[1]'s slot 41 with (m03c[0], 0); the shape (m03c[1], slot 34 with a
    // material name and a group name) given m080 + "TerrainMaterial" for "terrain", "<m080>Wall<i>Material" for
    // "walls_<i>" per atlas, the slice creator's materials, and for every roof "rooves_<i>" the greenhouse preview
    // material (0x400fb0, when 0x7e1d90 says its kind is 15) or "RoofMaterial", each after m080.
    __declspec(noinline) void AssignMaterials();
    // 0x367c20: the imposter's textures rendered through the "@@PostEffectsTexture@@" render target (only when the
    // texture manager has it, it is ready and at least m0a0 square): a framework viewer (0xdca76dbb) added to the scene
    // looks down on the lot (ortho 64 x 64 from 100 high) and each pass is copied out of the target's m0a0 square into
    // an image (made when missing, 0x1c4a276c): the ground into m03c[4] (m0a8; "Ground", or "GroundNoCanvas" without
    // the canvas m170[1]), the floor light map texture into m03c[6] (scaled, or dropped when LoadTextureImage fails on
    // it), the roofs into m03c[7] (m0a4, when there are roofs), the slice creator's floor levels into its own images,
    // and per atlas every placed slice record on it (wall layers, the viewer facing the slice from 5 units out, its
    // atlas rectangle widened by the border when HasSliceBorder) into m05c[atlas] (sized to the atlases), borders
    // copied (CopySliceBorders). Last, with m188 > 0, the ground, canvas and light map images faded at the edge
    // (FadeBorder) and the light map framed (PaintFrame).
    __declspec(noinline) void RenderTextures();

    // Lane 261112c (row LT2b2c; cLotImposterManagerSetup.cpp): the generation's set-up steps.
    // 0x3691a0: the slice creator named m080, given (0, 0) and (64, 64) (SetOrigin / SetExtent); the settings service
    // (0x0ac1887e) asked for "customSliceHeights" (the answer is not used); the creator's slice heights cleared, every
    // slice record's bottom (MinBottom) and top (MaxTop) added, then the range from the ceiling of mMinHeight to that of
    // mMaxHeight by mLevelStep.
    __declspec(noinline) void PrepareSliceHeights();
    // 0x366670: when there is a current lot (CurrentLotName), its resource opened (OpenLotResource, given a string of the
    // slot-23 service's current lot name, which it does not read); when it opens, the keys of its images (slot 19 with a
    // filter for type 0x856ddbac into a vector of keys): each loaded by the resource manager (0x20deb5, slot 10) and
    // added to the opened resource (slot 26), then (when there were any) its slot 10. The filter, then the resource,
    // released.
    __declspec(noinline) void LoadLotImages();
    // 0x364cd0: the level service's (0x20df51) slot 17 scene, when there is one: its objects (slot 44 with a
    // cTSSGObjectsFilter; the cursor moved to the begin first when not there, by assigning the begin's slot 3 copy), each
    // asked (slot 0) for its 0xfa1c39ed face; with one, a design-mode node given it by ApplyDefinition: when that takes,
    // a new 0x65246462 / 0xe51c10f5 object from the director framework gets the cursor object's slot 54 transform (its
    // slot 63) and the node's resource node (slot 45), and is added to m03c[3] (slot 45). The face is released through
    // its virtual base.
    __declspec(noinline) void ApplyDefinitionsToObjects();

    // Lane 261112d (row LT2b2c2; cLotImposterManagerSetup.cpp).
    // 0x364f40 slot 7 (ret 0xc): the lot `name` names opened (OpenLotResource, given a string of `text` too); when it
    // opens, its imposter scene loaded into `*out`: the lot group's resource list (the resource manager's 0x20deb5 slot 5
    // for {0xac506764, group, 0x486d, 0}, type 0x6cd04176) through LoadImposterResources with the list's keys (slot 7),
    // else the group's "imposter_cres" scene graph (ResolveResourceName, ParseKey with preset 0xe519c933, the manager's
    // slot 3 as 0xe519c92c). With an answer and a scene, every shape reference node (0xa516cd10, through a branch-node
    // filter) gets the "Props" and "Shade" layers (slot 77) and every object imposter its design modes
    // (cDesignModeNode::Set, ApplyDesignModesToTree). The list, then the opened resource, released. The answer is the
    // loading call's byte as it is (0 when the lot does not open).
    uint8_t LoadImposterScene(const char *name, const char *text, void **out) override;
    // 0x364170 (no args): the imposter's materials made again. m068 and m074 emptied; material definitions from the
    // director framework (0x49596978 / 0x49596972): the terrain's (<m080>TerrainMaterial, ImposterTerrainMaterial,
    // includeCanvas / includeLightMap from m170[1] / m170[2], textureCoordSet 1, lightMapTint by 0x7df930), one wall
    // material per atlas (<m080>Wall<i>Material, ImposterWallMaterial, page <i>), then the slice creator's
    // (AddMaterials), the roof's (<m080>RoofMaterial, ImposterRoofMaterial), and clones of the material manager's
    // greenhouse materials 23-25 (0x400fb0) named <m080><name>; each added to m068. m074 resized to m068's count and each handle set to the manager's
    // AddMaterial(material, 2).
    __declspec(noinline) void BuildMaterials();

    // Lane 261112e (row LT2b2f).
    // 0x36b3e0 (ret 8): the lot's snapshots (thumbnails). Runs when m198[0] is set or `writeFiles`, with the current
    // viewer service (0xb38ef0), its camera (slot 33), the 0x8af76dc8 service's slot 5 answer, the cached 0x10cc28c
    // service, the world's roofs (slot 36) and the scene graph system's (0x20defb) slots 34 / 32. Two images of m19c x
    // m1a0 (0x1c4a276c, and 0xc470d325 in format {9, 0x20}), the current lot's name and centre (GroundHeightAt), its
    // resource opened (OpenLotResource) and the "@@PostEffectsTexture@@" target (ready and at least m19c x m1a0). For
    // each view the viewer service accepts (slot 20 with SnapshotName's text, the direction from the slot-23 service;
    // when the first is refused and has a direction, "LotSnapshot_0"): the camera looks at the lot centre (event
    // 0xbb661106), then for every level 0..L (the level service's slot 20) walls down / up, and on the top level roof
    // up, the target is drawn, copied into the image (m19c x m1a0), handed to the 0x0bd09b0b exporter (slots 49 / 48)
    // when m198[0] and the resource opened, and written as "<lot>_Thumbnail_<view>_Lev<n>_Walls<Up|Down>_Roof<Up|Down>"
    // with mImageExtension under `dir` (or the app's directory option 0x0be3ca74) when `writeFiles`. The camera, the
    // viewer's view, the roofs and the 0x10cc28c service's state are restored after.
    // ORIGINAL-BUG: the 0x8af76dc8 service's answer is used without a null check.
    __declspec(noinline) void Snapshot(bool writeFiles, cRZString *dir);
    // 0x367800 slot 5: the imposter generated for the current lot. Slot 9 (the lot's resources), LoadLotImages and
    // LoadDefinitions first; the scene graph system's view (slot 49) set to "neighbourhoodImposter" when it is another
    // (slots 19 / 20; given back after), its slot-34 part's scale (slot 18) 0.01 (0.15 after), the 0x10cc28c settings'
    // walls 2 and level the level service's (0x20df51) slot 20, the roofs shown. With a current lot name: the heights
    // emptied, then the steps in order (SetImposterName ... PlaceObjectImposters, the slice creator given m138 and m038
    // between RenderTextures and BuildMaterials), then SaveImposter (m170[0]), WriteImages (m174) and Snapshot (m198[0],
    // no files). Settings, roofs and view given back, then ReleaseGenerationServices and ReleaseGenerationState.
    void Generate() override;

    // The held world database (mPlacement) and indexed mesh builder (mMeshBuilder) by their faces.
    nTSWorld::cIWorldDB *World() const;
    nGZSceneGraph::cIIndexedMeshBuilder *Mesh() const;

    void CollectRing(nTSWorld::cIWallEdge *first, nTSWorld::cIWorldRoof *walls, float maxHeight);

    // +0x000 cILotImposterManager's table, +0x004 cIGZMessageTarget2's.
    bool mInitialised = false;                    // +0x008
    uint32_t mRefCount = 0;                       // +0x00c
    MessageIdSet mMessageIds;                     // +0x010 the messages the face registers for (0xdc)
    fx::CountedRef<cIGZUnknown> mPlacement;       // +0x018 the world database (nTSWorld::cIWorldDB, getter 0x20e0b2) while initialised
    uint8_t mSaveByName = 1;                      // +0x01c save imposter resources by name (with "!" suffix) vs by instance
    // The lot's tile rectangle (ComputeLotBounds; inclusive) and its ground height range.
    int32_t mLotMinX = 0;                         // +0x020
    int32_t mLotMaxX = 0;                         // +0x024
    int32_t mLotMinY = 0;                         // +0x028
    int32_t mLotMaxY = 0;                         // +0x02c
    float mMinHeight = 0.0f;                      // +0x030
    float mMaxHeight = 0.0f;                      // +0x034 the highest ground plus the top level's walls
    cVirtualBaseRef mMeshBuilder;                 // +0x038 cIIndexedMeshBuilder (0x9bffc10d)
    fx::CountedRef<cIGZUnknown> mGeneratedRefs[8]; // +0x03c [0..3]: geometry, shape, shape-ref, resource nodes; [4..7]: terrain, canvas, lightMap, roofs images
    std::vector<fx::CountedRef<cIGZUnknown>> mWallAtlases; // +0x05c
    std::vector<fx::CountedRef<cIGZUnknown>> mMaterialDefs; // +0x068
    std::vector<nGZSceneGraph::ShapeMaterialHandle> mMaterialHandles; // +0x074 material indices (destroyed: 0xae8870 each)
    cImposterString mImposterName;                // +0x080
    uint32_t mRenderTargetSize = 0x200;           // +0x0a0
    uint32_t mAtlasSize = 0x80;                   // +0x0a4
    uint32_t mTerrainTextureSize = 0x80;          // +0x0a8
    uint32_t mImageFormat = 1;                    // +0x0ac
    ::cTSSliceImposterCreator mSliceCreator;      // +0x0b0
    uint32_t mSliceSize = 0x10;                   // +0x138
    float mLevelStep = 1.0f;                      // +0x13c the slice heights' step between the lot's lowest and highest ground
    std::vector<cImposterSliceRecord> mSlices;    // +0x140 the placed wall and roof slices (CollectRoofSlices / CollectWallSlices)
    uint32_t mSliceTilePixels = 8;                // +0x14c
    uint32_t mSliceBorderPixels = 1;              // +0x150
    std::vector<nGZGraphic4::cTextureAtlas> mAtlases; // +0x154 the slice textures' packers (destroyed: 0x14c410 each)
    float mSliceTexelShift[4] = {};               // +0x160
    uint8_t mSaveImposter = 1;                    // +0x170
    uint8_t mIncludeCanvas = 0;                   // +0x171
    uint8_t mIncludeLightMap = 1;                 // +0x172
    bool mGenerateOnMessage = true;               // +0x173 DoMessage runs slot 5 on message 0xdc when set
    bool mWriteDebugImages = false;               // +0x174
    // The lot rectangle's insets (ComputeLotBounds): +0x178 from the low x, +0x17c from the high y, +0x180 from the high
    // x, +0x184 from the low y.
    int32_t mLotInsets[4] = {};                   // +0x178
    uint32_t mEdgeFadeWidth = 4;                  // +0x188
    cImposterDefinitions mDefinitions;            // +0x18c
    uint8_t mGenerateSnapshots = 1;               // +0x198
    uint8_t mCopySliceBorders = 1;                // +0x199
    uint8_t mUseSliceBorder = 1;                  // +0x19a
    // UNKNOWN: +0x19b, fourth byte of the +0x198 flag block initialized to 1 in constructor (0x362a10); no reader in reimplemented methods
    uint8_t mUnidentified19b = 1;                 // +0x19b
    uint32_t mSnapshotWidth = 300;                // +0x19c
    uint32_t mSnapshotHeight = 300;               // +0x1a0
    std::string mImageExtension{"jpg"};           // +0x1a4
    std::map<cHeightKey, float, cHeightKeyLess> mHeights; // +0x1bc the highest height seen per point (KeepHighest)
};

// 0x36d100 (__cdecl): the class id the nTSSG COM director registers for cLotImposter (sg/cLotImposter.h; done here
// with the manager's row).
uint32_t __cdecl LotImposterClassId();

// cObjectImposterCommand (vtable 0xdbb480, 16 bytes): the definitions command ("objectImposter").
// Real gzcmd::cCommand subclass (10 slots: QueryInterface, AddRef, Release, SetContext 0x369510, Execute 0x366f10,
// GetName 0x369500, GetHelp, ChecksSwitches, GetLevelOffset, deleting destructor 0x247a60).
class cObjectImposterCommand : public gzcmd::cCommand {
public:
    static constexpr uint32_t kVTable = 0xdbb480;
    cObjectImposterCommand() = default;
    ~cObjectImposterCommand() override = default; // slot 9: 0x247a60 (folded)

    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // slot 3: 0x369510
    // slot 4 (0x366f10, ret 4): the arguments' range of 2 to 6 strings (their slot 10); two go to the definitions'
    // two-argument Define, six to the six-argument one, any other count does nothing. A nGZCommandParser::cError thrown
    // inside is caught and dropped.
    void Execute(nGZCommandParser::cIArguments *args) override;
    const char *GetName() override; // slot 5: 0x369500 ("objectImposter")

    void *mState = nullptr; // +0x0c: the manager's cImposterDefinitions
};
static_assert(sizeof(cObjectImposterCommand) == 0x10 && offsetof(cObjectImposterCommand, mState) == 0xc,
              "cObjectImposterCommand layout");

struct cObjectImposterCommandAdapters {
    static const char *__fastcall GetName(cObjectImposterCommand *self, void *);
    static void __fastcall Execute(cObjectImposterCommand *self, void *, nGZCommandParser::cIArguments *args);
};

// 0x362950 (thiscall): cDesignModes' default constructor as the original calls it (memory in ecx): two empty strings and
// an empty map (its head node allocated). Returns `self`.
namespace cDesignModesAdapters {
cDesignModes *__fastcall ConstructDesignModes(cDesignModes *modes, void *edx);
}
using cDesignModesAdapters::ConstructDesignModes;

// 0x36b2b0 (__cdecl): a new cLotImposterDesc (framework class 0xcd8b6498) asked for its 0x456b8f1d face; with one, the
// desc's slot 4 with 1, the face's slot 9 with `value` and its key (slot 3) appended to `keys`, then the persist system
// told about the key (slot 17) and asked to add the face (slot 16, with 0): its answer's low byte as it is (not made 0 / 1).
// 0 without a desc or face. The face, then the desc, released. `unused` is never read.
__declspec(noinline) uint8_t __cdecl AddImposterDesc(void *unused, void *value, std::vector<PersistKey, GZServiceAllocator<PersistKey>> *keys);

// What BuildFlatTerrain and BuildTerrainMesh call at 0x2919e0 (a body the linker folded with the events' 0xc-returning
// slots, called non-virtually with the manager in ecx): the uv sets the terrain gets, always 0xc (sets 4 and 8). Our own
// function (not inline) so the tests can stand in for it on both sides.
__declspec(noinline) uint32_t __fastcall TerrainUvFlags(cLotImposterManager *self);

static_assert(offsetof(cLotImposterManager, mInitialised) == 0x8);
static_assert(offsetof(cLotImposterManager, mMessageIds) == 0x10);
static_assert(offsetof(cLotImposterManager, mMeshBuilder) == 0x38);
static_assert(offsetof(cLotImposterManager, mImposterName) == 0x80);
static_assert(offsetof(cLotImposterManager, mSliceCreator) == 0xb0);
static_assert(offsetof(cLotImposterManager, mSlices) == 0x140);
static_assert(offsetof(cLotImposterManager, mGenerateOnMessage) == 0x173);
static_assert(offsetof(cLotImposterManager, mDefinitions) == 0x18c);
static_assert(offsetof(cLotImposterManager, mImageExtension) == 0x1a4);
static_assert(offsetof(cLotImposterManager, mHeights) == 0x1bc);
static_assert(offsetof(cLotImposterManager, mAtlases) == 0x154);
static_assert(offsetof(cLotImposterManager, mMaxHeight) == 0x34);
static_assert(sizeof(cLotImposterManager) == cLotImposterManager::kSize);

} // namespace nTSSG

// Lot imposter render constants: clear/frame floor colour (0x10d9ca4, .bss), view direction (0x100830c, {0,1,0}),
// and up direction (0x1008318, {0,0,1}).
TS2_OWNED_STATIC(float, 10d9ca4)[4];
TS2_OWNED_STATIC(float, 100830c)[3];
TS2_OWNED_STATIC(float, 1008318)[3];
