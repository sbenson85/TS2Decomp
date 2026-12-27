#pragma once
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemIface.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASBodyPartSystemTypes.h"
#include "cas/cTSCASLockedObjectManager.h"
#include "game/game.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocate / GZServiceFree for implementation TUs
#include "rz/RZSystemServiceBase.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// nTSCASCore::cTSCASBodyPartSystem: Create-a-Sim's body-part system (RTTI name; service id 0xeb7d6513). The object
// derives from cRZSystemService (vftable 0xeba13c at +0, vftable 0xeba17c at +4) and from the interface
// nTSCASCore::cITSCASBodyPartSystem, whose subobject sits at +0x1c with vftable 0xeba198 (89 slots, slot N at byte
// offset 4N). Nearly every method lives on that subobject (the game's names vf28_N are the slot numbers there), and the
// game calls them with `this` pointing AT the subobject, so they are members of BodyPartSystemIface below, whose offsets
// are relative to the subobject (system offset = iface offset + 0x1c).
//
namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIGeometryDataContainer;
class cIGeometryNode;
} // namespace nGZSceneGraph

namespace nTSCASCore {

class cITSBodyPartData;
class cITSHairToneEntry;
class cITSSkinEntryBase;
class cTSCASBodyPartSystem;
struct PartShape; // cas/cTSCASBodyPartSystemMesh.h
struct TextureLayer; // cas/SkinTextureLayers.h
using TextureLayers = std::vector<TextureLayer>;

// The whole system object (0x168 bytes), in the standalone shape (docs/standalone-shape.md, stage A): a real class on
// rz::cRZSystemService (+0 cIGZSystemService, vftable 0xeba13c, 15 slots with the class's 13 and 14; +4 cRZUnknownMT,
// 0xeba17c) and cITSCASBodyPartSystem (+0x1c, 0xeba198), with the compiler's vtables and thunks. The interface's slots
// forward to the hook-shaped bodies of BodyPartSystemIface (`this` = the +0x1c face, as the original's); the +0 face's own
// slots are the class's members. The creator 0xcebc20 (registered by address by cTSCASCOMDirector) is the only caller of the
// constructor 0xcddf40; the vtables are referenced only by the constructor and the destructor 0xcdfb50. With the two hooks on,
// every system carries our vtables.
class cTSCASBodyPartSystem : public rz::cRZSystemService, public cITSCASBodyPartSystem {
public:
    static constexpr uint32_t kVTable = 0xeba13c, kVTable4 = 0xeba17c, kIfaceVTable = 0xeba198;
    static constexpr uint32_t kServiceId = 0xeb7d6513;
    static constexpr int32_t kPriority = -3000000; // 0xffd23940

    // 0xcddf40: cRZSystemService(0xeb7d6513, -3000000); the embedded maps (+0x4c, the four per-age maps, +0x74, +0xa0) and
    // vectors empty, the name empty, the blocks zeroed and the fields set (+0x12c 6, +0x130 2, +0x138 0x3f, +0x13c 1, +0x145
    // 1; +0x124 left alone); the locked-object manager built and +0x158 null; the heap maps (+0x20, +0x28, +0x2c,
    // +0x30, +0x3c, +0x44, +0x48), the record vector and the two stacks (+0x24, +0x34, +0x38) and the float name map (+0x40)
    // new; the three filters built (+0x15c, +0x160, +0x164, each AddRef'd); then InitCategoryLists, InitTargetSurfaceNames,
    // the face's slots 10 and 9 (direct calls) and ResetKeys.
    cTSCASBodyPartSystem();
    // 0xcdfb50 (deleting 0xce0970, +4 thunk 0xce08c2): the face's slots 10 and 9 (direct), the heap containers deleted (+0x20,
    // +0x24, +0x28, the float name map's deleting destructor, +0x2c, +0x30, +0x34, +0x38, +0x3c, +0x44, +0x48), the filters
    // released (+0x164, +0x160, +0x15c), +0x158 deleted, the locked-object manager destroyed, then the members
    // from the name down to +0x4c and the service.
    ~cTSCASBodyPartSystem() override;
    cTSCASBodyPartSystem(const cTSCASBodyPartSystem &) = delete;
    cTSCASBodyPartSystem &operator=(const cTSCASBodyPartSystem &) = delete;
    static cTSCASBodyPartSystem *__cdecl Create(); // 0xcebc20: a new system (null when new failed)

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcf5f00, ret 8: cITSCASBodyPartSystem -> the +0x1c face; thunks 0xcf5f31 (+4), 0xcf5f39 (+0x1c)
    uint32_t AddRef() override;                              // folded 0x1cc320 (the service's); ITS thunk 0x1cc32d
    uint32_t Release() override;                             // folded 0x1cd7a0 (the service's); ITS thunk 0x1cd7ad

    // ---- cIGZSystemService ----
    bool Init() override;     // 0xcf3580: factory, cheats, persist registrations; slot 4 of the face
    bool Shutdown() override; // 0xcfa200: slots 10 and 9 of the face, records and maps emptied

    // ---- the +0 face's own slots (lane JY) ----
    // Slot 13, 0xcf6ff0, ret 0: erases every record of kind 0, 1, 2 or 7 from the modifier stack (the vector's erase:
    // later records assigned down with the record assignment 0xce01a0, the last destroyed), then 0xcebb70.
    virtual void RemoveMorphRecords();
    // Slot 14, 0xcf43f0, ret 0xc: the part resource for (kind, key, flag) from the cache at +0x4c (key: flag byte, kind (7
    // as 3) and the low bit of the key when the flag is 0), loaded on a miss: 0xcf18b0 names it, "_cres" is appended, the
    // key parsed (type 0xe519c933) and the persist service's slot 5 asked for interface 0x4512dd13.
    virtual void *GetPartResource(uint32_t kind, uint32_t key, uint32_t flag);

    // ---- cITSCASBodyPartSystem (+0x1c): each forwards to the body of the same name on Iface() ----
    void ClearData(uint32_t flags) override;
    void LoadFaceData() override;
    void ImportPartData(void *source, const char *name) override;
    void EraseAgeName(const char *name) override;
    bool HasAgeName(const char *name) override;
    bool HasActiveMorph(const char *name) override;
    void ResetState() override;
    void ClearRegionMasks() override;
    const char *GetText() override;
    void SaveSnapshot(int32_t id) override;
    bool RestoreSnapshot(int32_t id) override;
    void PopEntry(uint32_t moveToRedo) override;
    void RedoEntry() override;
    void ClearStacks() override;
    bool ClearPartWeight(int32_t value, int32_t category) override;
    int32_t StackCount() override;
    int32_t RedoStackCount() override;
    void RefreshPart(uint32_t a, uint32_t b, uint32_t id) override;
    void VisitIds(uint32_t a, uint32_t b) override;
    void ApplyAll(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5, uint32_t p6) override;
    void ApplyAllPasses(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4) override;
    void ApplyPart(uint32_t kind, uint32_t key, uint32_t id, uint8_t allKinds, uint8_t allKeys, uint8_t allIds, uint8_t rebuild,
                   uint8_t refresh, uint8_t firstPass, uint8_t resetIndex) override;
    bool RebuildPartMaterials(uint32_t kind, uint32_t key, uint32_t materialArg, uint8_t applyToParts) override;
    const char *CreateSkinMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg,
                                   uint8_t eyeGizmo) override;
    const char *CreateHairMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg, uint32_t a,
                                   uint32_t b, uint32_t species, uint8_t hair) override;
    void ApplyOutfitProperties(const char *baseMaterial, uint8_t reset) override;
    void CopyFrom(void *source, uint8_t resetBlocks, uint8_t copyWord, uint8_t copyKeys, uint8_t copyNamed, uint8_t copyItems,
                  uint8_t copyNames5) override;
    uint8_t ApplyToAllParts(void *target) override;
    void RefreshGeometry(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId) override;
    void PushMarker() override;
    void PushKind5(const void *items) override;
    bool ItemsMatchNewestKind5(const BodyPartItemVector *items) override;
    void PushKind6(const NamedWeight *source) override;
    bool MatchesNewestKind6(const NamedWeight *named) override;
    void ApplyPartGuid(const uint32_t *guid, uint8_t on, uint8_t asNew) override;
    void ApplyGuidText(const char *text, uint32_t a, uint32_t b) override;
    void ClearGuidPartWeights(const uint32_t *guid) override;
    uint32_t IsGuidApplied(uint32_t a, uint32_t b, const char *guidText) override;
    void ApplyModifierTexts(const NameVector *texts) override;
    void ExportModifierTexts(NameVector *out) override;
    void ApplyNamesValue0B(const NameVector *names) override;
    void CollectNamesValue0B(NameVector *out) override;
    void ApplyNamesValue5(const NameVector *names) override;
    void CollectNamesValue5(NameVector *out) override;
    void PushKind0(const char *name) override;
    void AddMorph(const char *name, float weight, uint8_t merge) override;
    void AddNamedWeight(const char *name, float weight) override;
    float SumNamedWeights(const char *name, uint32_t unused) override;
    float TopMorphWeight(const char *name) override;
    void *GetPart(uint32_t a, uint32_t b, uint32_t id) override;
    void CollectLinkedParts(uint32_t a, uint32_t b, uint32_t id, ::ServiceRefVector *objects, IdVector *values,
                            GuidVector *guids) override;
    void StoreBlockB8(const void *src) override;
    const void *GetBlockB8() override { return mGuids[0]; } // folded 0x418bd0: lea eax, [ecx + 0xb8]
    void StoreBlockD8(const void *src) override;
    const void *GetBlockD8() override { return mGuids[2]; } // folded 0x60d700: lea eax, [ecx + 0xd8]
    void StoreKey(uint32_t index, const void *key) override;
    const void *GetKey(uint32_t index) override;
    void StoreDword108(uint32_t value) override;
    uint32_t GetDword108() override { return mCoatFlags; } // folded 0x418b60: mov eax, [ecx + 0x108]
    void StoreByte10C(uint8_t value) override;
    void CheckRegionPairs(void *outfitA, void *outfitB, const ServiceStringVector *flags, ServiceStringVector *out) override;
    void SetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float low, float high) override;
    void GetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float *low, float *high) override;
    void CollectRecordTexts(ServiceStringVector *out) override;
    void StoreByte129(uint8_t value) override;
    void SetByte120(uint8_t value) override { mAllLevelsOfDetail = value; } // folded 0x4e7f40: the byte at [ecx + 0x120]
    uint8_t GetByte120() override { return mAllLevelsOfDetail; }            // folded 0x1cc650: mov al, [ecx + 0x120]
    uint32_t ByteGate120(int32_t mode) override;
    void SetAge(uint32_t code) override;
    uint32_t AgeMask() override;
    IdVector *GetIds() override { return &mListC; } // folded 0x4a6cf0: lea eax, [ecx + 0x78]
    void StoreBlockC8(const void *src) override;
    const void *GetBlockC8() override { return mGuids[1]; } // folded 0x931190: lea eax, [ecx + 0xc8]
    void ExportPointDeltas(void *source, void *target) override;
    void ExportPointPositions(void *source, void *target) override;
    void ExportPositionsByUv(void *source, void *target, uint32_t mode) override;
    void Unused79(uint32_t, uint32_t, uint32_t, uint32_t) override {} // folded 0x16a930: ret 0x10
    bool AverageWeightedOffset(uint32_t kind, uint32_t key, uint32_t id, const char *region, float *out) override;
    uint8_t ApplyToChildren(uint32_t a, uint32_t b, void *target) override;
    bool ApplyBoneAdjusts(uint32_t kind, uint32_t key, uint32_t id, void *target) override;
    bool GetNodeTransform(uint32_t a, uint32_t b, const char *name, void *position, void *rotation) override;
    bool ExportFaceObj(const char *path, uint32_t kind, uint32_t key) override;
    void ReportVertexIds(const char *name, void *out) override;
    void ReportGroupVertexIds(const char *name, uint32_t group, void *out) override;
    void ReportRegionMasks(const char *regions, void *out) override;
    void ReportBones(void *out) override;

    // The +0x1c subobject as the hook-shaped bodies take it.
    BodyPartSystemIface *Iface() { return reinterpret_cast<BodyPartSystemIface *>(static_cast<cITSCASBodyPartSystem *>(this)); }

    // +0x00 .. +0x1b: rz::cRZSystemService; +0x1c: the cITSCASBodyPartSystem vtable
    // The containers behind a pointer are the system's own: made by the constructor, and by ClearData anew.
    OffsetLimitTable *mOffsetLimits;   // +0x20
    std::vector<SurfaceRecord, CasAlloc<SurfaceRecord>> *mRecords; // +0x24  the region pairs slot 63 checks
    PartShapeMap *mShapes;             // +0x28
    PartMeshTable *mMeshes;            // +0x2c
    RegionMaskTable *mRegionMasks;     // +0x30
    BodyPartEntryVector *mRedoStack;   // +0x34
    BodyPartEntryVector *mStack;       // +0x38
    ActiveRegionTable *mActiveRegions; // +0x3c
    cFloatNameMap *mFloatNameMap;      // +0x40
    SnapshotMap *mSnapshots;           // +0x44
    PartMaterialTable *mMaterials;     // +0x48
    ResourceMap mResources;            // +0x4c  the face-0 slot 14 cache
    ArchetypeTable mArchetypes[4];     // +0x54  by age
    PartModifierTable mModifiers;      // +0x74
    IdVector mListA;                   // +0x7c  category lists filled by InitCategoryLists
    IdVector mListB;                   // +0x88
    IdVector mListC;                   // +0x94  (the ids slots 21/64/65 visit)
    SurfaceMap mSurfaceMap;            // +0xa0  surface name -> region name
    SurfaceSetVector mSurfaceSets;     // +0xa8  five name sets
    cRZString mRegion;                 // +0xb4  the regions of the last mesh ApplyModifierStack went through
    uint8_t mGuids[5][16];            // +0xd4  blocks of slots 54/74/56 and the two keys (iface +0xb8..+0xf8)
    // The pet's coats (cITSSkinEntryBase::GetPetCoats' bits), which its fur textures must be for: StoreDword108 (slot 60) with
    // the outfit's coat flags; 1 after ResetState.
    uint32_t mCoatFlags;               // +0x124
    // Whether a pet is shown in its species' plain third default coat instead of its own: while it is set the materials
    // of the layers from 4 up are that gene's (CollectMaterialLayers). StoreByte10C (slot 62, 0xcf7f20) sets it, for
    // the thumbnails of what a pet wears; SetAge (slot 71) and ClearData (slot 3) clear it.
    uint8_t mUsesPlainCoat;          // +0x128
    uint32_t mLastKind;                // +0x12c  (iface +0x110) 6 after construction; last kind ApplyPart applied
    uint32_t mLastKey;                 // +0x130  (iface +0x114) 2 after construction; last key ApplyPart applied
    uint32_t mAge;                     // +0x134  the age / species selector
    uint32_t mCategoryMask;            // +0x138  (iface +0x11c) 0x3f after construction; category mask ANDed in slot 88
    // +0x13c (iface +0x120): whether the levels of detail other than 0 are kept up to date too, 1 after construction.
    // SetByte120 (slot 68, 0x4e7f40) and GetByte120 (slot 69, 0x1cc650) are its accessors, ByteGate120 (slot 70,
    // 0xcf3720) asks for a level.
    uint8_t mAllLevelsOfDetail;          // +0x13c  1
    uint32_t mLastPartId;              // +0x140  (iface +0x124) last part id ApplyPart applied
    // +0x144 (iface +0x128), unused: zeroed by the constructor (0xcddf40), never read.
    uint8_t mUnused144;          // +0x144
    uint8_t mCheckOffsetLimits;        // +0x145  (iface +0x129) 1 after construction; slot 63 checks offset limits when nonzero
    uint8_t mKind6Dirty;               // +0x146  (iface +0x12a) set by PushKind6, consumed by ApplyAll / ApplyAllPasses
    uint32_t mDirectorCookie;          // +0x148  handed by address to the COM director's slot 7 in Init
    cTSCASLockedObjectManager mLockedObjects; // +0x14c
    PartGeometryCache mGeometry;       // +0x158
    cTSSkinBaseFilter *mSkinBaseFilter; // +0x15c  the three filters are counted (cas/cTSSkinFilters.h)
    cTSSkinFilter *mSkinFilter;        // +0x160
    cTSOverlayFilter *mOverlayFilter;  // +0x164

    BodyPartEntry *FindNewestKind5(); // 0xcec4a0: ret 0, the newest record of kind 5 in the modifier stack, or null
    BodyPartEntry *FindNewestKind6(); // 0xcec4d0: ret 0, the same for kind 6

    // ---- the archetypes (cTSCASBodyPartSystemArchetypes.cpp; not inlined: tests stand in for them) ----
    // 0xcec500 (ret 0x1c, never null): the archetype with this name for a level of a part (mArchetypes, at the system's age).
    // The first time, when `load` says so, it is made from the skin catalog's entry of the family the name is the GUID text of;
    // where the catalog has none it is the part's own shape. An empty name's is made anew, and left empty, every time.
    __declspec(noinline) Archetype *GetOrLoadArchetype(const char *name, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId,
                                                       bool load, bool imported);
    // 0xce34b0 (ret 8): the archetype's points from the geometry of `level`: matched to the part's vertices by vertex id, or by
    // texture coordinates at age 0. It stays as it is without a level, geometry or mesh.
    __declspec(noinline) void LoadArchetypeShape(Archetype *archetype, nGZSceneGraph::cIGeometryNode *level);

    // ---- the modifier stack on the meshes (cTSCASBodyPartSystemModifierStack.cpp; not inlined: tests stand in for them) ----
    // 0xcfbbb0 (ret 4): brings the mesh up to date with the modifier stack: loaded when it is stale (mStackIndex -1), then every
    // record from the one it was built for on.
    __declspec(noinline) void ApplyModifierStack(PartMeshEntry *mesh);
    // 0xce18c0 (ret 8): moves the mesh towards the archetype a stack record names, by the record's weight, within the active
    // region; the vertices of the hair's neck stay. The newest fitness record's modifier is taken off as far.
    __declspec(noinline) void ApplyArchetype(const BodyPartEntry *record, PartMeshEntry *mesh);
    // 0xced3b0 (ret 0x10): the mask of the active region group for a level of a part (mActiveRegions), empty when it is new.
    RegionMaskEntry *GetActiveRegion(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId);
    // 0xceab00 (ret 8): whether morphs move the bone while `region` is the active region: a bone in one of the group's
    // regions, or in none.
    bool RegionMovesBone(const RegionMaskEntry &region, const BoneAdjust &bone) const;
    // 0xce5830 (ret 0x18): every level of a part, brought up to date when `apply`, and its points (a position and a normal for
    // each vertex) handed to `target` when `write`. False without a target or such a part.
    __declspec(noinline) bool ExportPartPoints(cITSBodyPartData *target, uint32_t kind, uint32_t key, uint32_t id, bool apply, bool write);

    // ---- the composite materials (cTSCASBodyPartSystemPartMaterials.cpp) ----
    // 0xcfb1d0 (ret 0x14): makes the material of a part (of a pet species when `age` is not 0) from the textures it wears, and
    // notes on it what it was made for (one there is already is made again when `reloadExisting` is 1). Its name, the material's
    // own; null when there is nothing to make it of.
    __declspec(noinline) const char *BuildPartMaterial(const PartMaterial *material, uint32_t kind, uint32_t key, uint32_t age,
                                                       uint8_t reloadExisting);
    // 0xcef2e0 (ret 0x24): the textures of a part's material from the lowest up (the skin or the fur, then the overlays that are
    // on, by their layer), and the names of those overlays.
    __declspec(noinline) void CollectMaterialLayers(uint32_t kind, uint32_t key, const PartMaterial *material, TextureLayers *layers,
                                                    std::vector<std::string> *overlays);

    // 0xcf2fd0 (ret 0x10): returns (inserting empty inner maps as needed) the RegionMaskMap in mRegionMasks for
    // (kind, key, id, partId). Kind 7 shares kind 3; key is masked to 0 when id is nonzero; the outer key packs
    // (((id & 0xff) << 7) | (kind & 0x7f)) << 1 | (effectiveKey & 1).
    RegionMaskMap *GetOrCreateRegionMaskMap(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId);

    // 0xcef0d0 (ret 0x14): the material of `layer` in mMaterials for the part (kind, key), keyed as
    // PartTableKey. One found is returned as it is; a new one gets the group, the layer and, unless null, the text.
    PartMaterial *GetOrCreatePartMaterial(uint32_t kind, uint32_t key, uint32_t group, int32_t layer, const char *text);

    // ---- the parts' meshes (cTSCASBodyPartSystemMesh.cpp; not inlined: tests stand in for them) ----
    // 0xcf04b0 (ret 0x10): the mesh of one level (partId) of a part's shape (mMeshes), loaded the first
    // time. Kind 7 shares kind 3's, and the key only counts for id 0.
    __declspec(noinline) PartMeshEntry *GetOrLoadPartMesh(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId);
    // 0xce4590 (ret 4): fills the entry from the part's shape: its groups' vertices, faces and names, and for level 0 the
    // bones the shape's resource adjusts. Registers the part with the materials of its subsets. Without a shape, or without
    // that level or its geometry, the entry stays as it is.
    __declspec(noinline) void LoadPartMesh(PartMeshEntry *entry);
    // 0xcebca0 (ret 0xc, always true): the node's "bone_adjust" lists whose bone is one of the id's target surfaces.
    __declspec(noinline) bool CollectBoneAdjusts(uint32_t id, nGZSceneGraph::cICompositionTreeNode *node, BoneAdjustVector *out);
    // 0xcf1670 (ret 0xc): the part's shape (mShapes), looked for in the skin catalog while it has none.
    __declspec(noinline) PartShape *GetPartShape(uint32_t kind, uint32_t key, uint32_t id);

    // ---- the region masks (cTSCASBodyPartSystemRegionMasks.cpp) ----
    // 0xcf29b0 (ret 0x14, never null): the mask of a named region (any case) for a part's mesh, looked for in the skin catalog
    // the first time. Where the catalog has no such region the weights stay empty, but for "tail": there all of part id 4 is
    // tail and nothing else is. Where it has one that is not for this part, they are all 0.
    RegionMaskEntry *GetRegionMask(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId, const char *region);
    // 0xce8850 (ret 8): the mask's weights from the geometry of `level`, for the mesh of the mask's part: matched by vertex id,
    // or by texture coordinates at age 0. False without a level, geometry or mesh.
    bool LoadRegionMaskWeights(RegionMaskEntry *mask, nGZSceneGraph::cIGeometryNode *level);
    // 0xce1600 (ret 0xc, `this` unused): moves the mesh's vertices up by `amount` times their weight in the region. False for a
    // mask without weights.
    bool RaiseRegion(const RegionMaskEntry *mask, PartMeshEntry *mesh, float amount);
    // 0xce7430 (ret 4): the planes of the mesh's faces and, except where the "normals" mask keeps them, the vertices' normals,
    // smoothed over the vertices of a group that share a vertex id (or, without one, the normal they were loaded with).
    // cTSCASBodyPartSystemNormals.cpp.
    void RecomputeNormals(PartMeshEntry *mesh);

    // ---- the part modifiers (cTSCASBodyPartSystemPartModifiers.cpp; not inlined: tests stand in for them) ----
    // 0xce6ba0 (ret 0x14): a side's offsets, one per vertex of `mesh`: from the shape's vertex (in `container`) back to
    // `shapeMesh`'s, the mesh the shape was made from. Vertices correspond by their vertex id. Also counts the matches.
    __declspec(noinline) void LoadModifierOffsetsByVertexId(PartModifier *modifier, const PartMeshEntry *shapeMesh,
                                                            const PartMeshEntry *mesh,
                                                            nGZSceneGraph::cIGeometryDataContainer *container, uint32_t side);
    // 0xce5cf0 (ret 0x14): the same by texture coordinates, for age 0; leaves the counts alone.
    __declspec(noinline) void LoadModifierOffsetsByUv(PartModifier *modifier, const PartMeshEntry *shapeMesh,
                                                      const PartMeshEntry *mesh,
                                                      nGZSceneGraph::cIGeometryDataContainer *container, uint32_t side);
    // 0xce5bf0 (ret 0xc): a side's offsets from the geometry of `level`, a level of its shape: one of the two above, by the
    // system's age. The side stays as it is when either mesh is empty or the level has no geometry.
    __declspec(noinline) void LoadModifierOffsets(PartModifier *modifier, nGZSceneGraph::cIGeometryNode *level, uint32_t side);
    // 0xce1280 (ret 0x10): moves the mesh's vertices and, at level 0, its bones by `weight` times a side of the modifier.
    // A side without offsets does nothing, whatever bones it has.
    __declspec(noinline) void ApplyModifier(const PartModifier *modifier, float weight, uint32_t side, PartMeshEntry *mesh);
    // 0xce1150 (ret 0x14): takes a mesh the modifier was applied to with the weight `from` to the weight `to`. Side 0 of a
    // two-sided modifier is for the weights of 0 and up when `positiveFirst`, else for those below 0.
    void ChangeModifierWeight(PartMeshEntry *mesh, const PartModifier *modifier, float from, float to, bool positiveFirst);
    // 0xcf07a0 (ret 0x18, never null): the modifier with this name for a level of a part (mModifiers). The
    // first time it is made from the skin catalog's entries of the family the name is the GUID text of, or left without
    // offsets when there are none or `load` is false. What was left so is not looked for again.
    // cTSCASBodyPartSystemModifierLookup.cpp.
    __declspec(noinline) PartModifier *GetOrLoadPartModifier(const char *name, uint32_t kind, uint32_t key, uint32_t id,
                                                             uint32_t partId, bool load);
    // 0xce1550 (ret 0x10): the same change of weight for the modifier a stack record names, each weight times the modifier's
    // scale for its sign.
    void ChangeNamedModifierWeight(const BodyPartEntry *record, PartMeshEntry *mesh, float from, float to);

    // ---- the modifier stack's helpers ----
    // 0xcf5930 (ret 0xc): a named weight pushed on the modifier stack, above what the name already has (slot 50): of kind 2
    // when `merged`, else 7. cTSCASBodyPartSystemMorph.cpp.
    void PushNamedWeight(const char *name, float weight, bool merged);
    // 0xcf06e0 (ret 4): `out` becomes every mesh loaded so far, by part and level.
    void CollectMeshes(PartMeshPointers *out);
    // 0xceefb0 (ret 0): the skin catalog's first hair tone (entry type 3) of the hair family (iface +0xc8) for the current
    // age, or null; not counted. cTSCASBodyPartSystemCatalog.cpp.
    __declspec(noinline) cITSHairToneEntry *FindHairTone();
    // 0xcf18b0 (ret 0x10): the name a part's resources have: age, sex and part. False when there is no such part, with the
    // start of the name left in *name. cTSCASBodyPartSystemMorph.cpp.
    bool GetPartResourceName(uint32_t kind, uint32_t key, uint32_t id, cRZString *name) const;

    // ---- what is kept of a part (cTSCASBodyPartSystemState.cpp) ----
    void ForgetRegionGroup();       // 0xce9530 (ret 0): the active regions and the group's name
    void ClearPartMeshes();         // 0xcebb70 (ret 0): every mesh and part material
    void ForgetParts(uint32_t id);  // 0xcf69a0 (ret 4): all that is kept of the parts with this id, whatever their kind
    void UpdateCategoryMask();      // 0xcf8670 (ret 0): the categories the species has; the parts of those lost are forgotten

    // ---- the region pairs and their limits (cTSCASBodyPartSystemRegionPairs.cpp) ----
    // 0xce0b30 (ret 0x10): one more pair of regions for slot 63 to keep apart; a null name stays empty.
    void AddRegionPair(const char *first, const char *second, const char *movedAbove, const char *movedBelow);
    // 0xcf7700 (ret 0x1c): how far apart the centres of two regions of a part may be.
    void SetPartOffsetLimits(uint32_t kind, uint32_t key, uint32_t id, const char *first, const char *second, float low, float high);
    // 0xcecea0 (ret 0x1c): the same read back; -9999 and 9999 where none were set.
    void GetPartOffsetLimits(uint32_t kind, uint32_t key, uint32_t id, const char *first, const char *second, float *low,
                             float *high) const;

    // ---- the seams (cTSCASBodyPartSystemSeams.cpp) ----
    // 0xcfa2d0 (ret 0x10): vertices of the meshes of one body (level, age and sex) that share a seam vertex id meet at their
    // mean position and normal. Of the meshes of (kind, key), or of any key of the kind, or of any kind.
    void AverageMeshSeams(uint32_t kind, uint32_t key, bool allKinds, bool allKeys);
    // 0xcfa6e0 (ret 0x10): the same for the points of the locked objects on those meshes.
    void AverageLockedObjectSeams(uint32_t kind, uint32_t key, bool allKinds, bool allKeys);

    // ---- the locked objects on the meshes (cTSCASBodyPartSystemLockedObjects.cpp; not inlined: tests stand in for them) ----
    // 0xcf8960 (ret 8): what the parts (kind, key) wear by the modifier stack: on each level of each of them an object for every
    // overlay the stack puts on; the shapes of those no longer worn are let go.
    __declspec(noinline) void UpdateLockedObjects(uint32_t kind, uint32_t key);
    // 0xcfb180 (ret 0xc, `this` unused): the objects worn on a mesh follow it (cTSCASLockedObject::FollowPart).
    __declspec(noinline) void MoveLockedObjects(const PartMeshEntry *mesh, bool move, bool refresh);
    // 0xcfc1f0 (ret 0xc): the subsets of an object that takes the part's composite materials noted as their users, or no longer.
    void UpdateMaterialUsers(const PartMeshEntry &mesh, const cTSCASLockedObject &object, bool wearsThem);
    // 0xced350 (ret 0): the coat colour of a pet's fur, 0 for humans and pets without genes.
    int32_t GetCoatColor();
    // 0xcf8960's step for one overlay.
    void WearOverlay(PartMeshEntry &mesh, const cGZPersistResourceKey &family, int32_t coatColor);

    // ---- start-up helpers (called by the constructor) ----
    void InitCategoryLists();       // 0xcf8fd0: the three id lists for the current age
    void InitTargetSurfaceNames();  // 0xcf9340: five empty name sets; for a non-zero age, sets 1-3 and the surface map filled
    __declspec(noinline) void ResetKeys(); // 0xce9690 (not inlined into ResetState: tests stand in for it there): slot 58 with keys 0 and 1 set to the static default GUID
};
static_assert(sizeof(cTSCASBodyPartSystem) == 0x168, "cTSCASBodyPartSystem size");
static_assert(offsetof(cTSCASBodyPartSystem, mOffsetLimits) == 0x20, "cTSCASBodyPartSystem layout: the members after the +0x1c face");
static_assert(offsetof(cTSCASBodyPartSystem, mResources) == 0x4c && offsetof(cTSCASBodyPartSystem, mModifiers) == 0x74,
              "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mGeometry) == 0x158, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mListA) == 0x7c, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mSurfaceMap) == 0xa0, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mRegion) == 0xb4, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mCoatFlags) == 0x124, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mUsesPlainCoat) == 0x128, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mLastKind) == 0x12c, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mLastKey) == 0x130, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mAge) == 0x134, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mCategoryMask) == 0x138, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mAllLevelsOfDetail) == 0x13c, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mLastPartId) == 0x140, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mUnused144) == 0x144, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mCheckOffsetLimits) == 0x145, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mKind6Dirty) == 0x146, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mDirectorCookie) == 0x148, "cTSCASBodyPartSystem layout");
static_assert(offsetof(cTSCASBodyPartSystem, mOverlayFilter) == 0x164, "cTSCASBodyPartSystem layout");

inline cTSCASBodyPartSystem *BodyPartSystemIface::System() { return static_cast<cTSCASBodyPartSystem *>(Face()); }

// The RVA hooks' entry points for the class's members that are virtual (docs/standalone-shape.md, step 6): `this` in ecx (the
// +0 face), the dummy edx, the stack arguments; qualified calls (no dispatch). The constructor's places our class.
struct cTSCASBodyPartSystemAdapters {
    static cTSCASBodyPartSystem *__fastcall Construct(void *memory, void *edx);                                // 0xcddf40
    static bool __fastcall QueryInterface(cTSCASBodyPartSystem *self, void *edx, uint32_t riid, void **out);  // 0xcf5f00
    static bool __fastcall Init(cTSCASBodyPartSystem *self, void *edx);                                       // 0xcf3580
    static bool __fastcall Shutdown(cTSCASBodyPartSystem *self, void *edx);                                   // 0xcfa200
    static void __fastcall RemoveMorphRecords(cTSCASBodyPartSystem *self, void *edx);                         // 0xcf6ff0
    static void *__fastcall GetPartResource(cTSCASBodyPartSystem *self, void *edx, uint32_t kind, uint32_t key,
                                            uint32_t flag);                                                   // 0xcf43f0
};

// 0xce9710 (ret 0x10, `this` unused): the mean position of the mesh's vertices whose weight in the region is at least
// `leastWeight`; false when there is none. cTSCASBodyPartSystemRegionMasks.cpp.
bool RegionCentre(const RegionMaskEntry &mask, float leastWeight, const PartMeshEntry &mesh, float centre[3]);
// 0xce3010 (ret 0xc, `this` unused): moves each vertex of the mesh towards the outfit's own shape of the part by the vertex's
// weight in the region. False when the outfit has no such part.
bool FitRegionToOutfit(const RegionMaskEntry &mask, PartMeshEntry *mesh, cITSBodyPartData *outfit);
// 0xcf1c20 (cdecl): where an overlay of the skin catalog goes: a texture overlay's bin and subtype or a mesh overlay's,
// and its priority. False for an entry of another type. cTSCASBodyPartSystemCopy.cpp.
__declspec(noinline) bool __cdecl GetOverlayPlacement(cITSSkinEntryBase *entry, uint32_t *bin, uint32_t *subtype, uint16_t *priority);

// ---- CAS part/region mask leaf helpers (src/cas/cTSCASBodyPartSystemNormals.cpp) -------------------------------------
// 0xb5fc80 (cdecl): maps a CAS part kind selector (0..7) to its bitmask (0->1, 1->2, 2->4, 4->0x10, 5->0x20, 7->0x40,
// else 8).
uint32_t __cdecl PartKindBit(uint32_t kind);
// 0xb5fd20 (cdecl): returns 1 when value == 1, else 2.
uint32_t __cdecl PartSubKindCode(uint32_t value);
// 0xb5fd30 (cdecl): maps a part id (0..4) to its category bitmask (0/2->2, 1->8, 3->0x280, 4->0x3d40, else 0).
uint32_t __cdecl PartIdCategoryMask(uint32_t id);
// 0xb5fdc0 (cdecl; al, always true): what a material subset of a part is, by its name: the group (0 none, 1 face, 2 body,
// 3 tail) and the layer its material belongs to, and whether it is a human's face or a pet's eye. The species mask is 1 for
// humans, whose only subset known here is the face. A pet's eyes go with its body, except that `separateLeftEye` (0 or 1)
// gives the left one group 4 and layer 3.
bool __cdecl ClassifySubset(uint32_t speciesMask, const char *subset, uint8_t separateLeftEye, uint8_t *isFaceOrEye,
                            uint32_t *group, int32_t *layer);
// 0xcec420 (cdecl, al only): true when `container` is non-null and any linkage contains element 0x114113c3 (rep 0, fmt 4).
bool __cdecl HasVertexIdElement(nGZSceneGraph::cIGeometryDataContainer *container);
// 0xce89b0 (stdcall, ret 0xc, al only): extracts region weights by matching UV coordinates (element 0xbb8307ab) and
// mask alpha byte (element 0xdb830795) against meshEntry's vertex UVs (tolerance 1e-4).
bool __stdcall FillRegionMaskWeightsByUv(RegionMaskEntry *entry, const PartMeshEntry *meshEntry,
                                         nGZSceneGraph::cIGeometryDataContainer *container);
// 0xce8d90 (stdcall, ret 0xc, al only): extracts region weights by matching vertex ids (element 0x114113c3) and mask
// alpha byte (element 0xdb830795) against meshEntry's vertex ids (+0x54), updating entry's match counts.
bool __stdcall FillRegionMaskWeightsByVertexId(RegionMaskEntry *entry, const PartMeshEntry *meshEntry,
                                               nGZSceneGraph::cIGeometryDataContainer *container);

} // namespace nTSCASCore
