#pragma once
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h"
#include "cas/cTSCASBodyPartSystemTypes.h"
#include "cas/cTSCASLockedObjectManager.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nTSCASCore {

class cTSCASBodyPartSystem;
class cTSOverlayFilter;
class cTSSkinBaseFilter;
class cTSSkinFilter;

// The cITSCASBodyPartSystem subobject of a system. `this` is the subobject, whose vtable is at +0 (the game's vftable
// 0xeba198). A view of the system: never built or destroyed itself.
struct BodyPartSystemIface : cIGZUnknown {
    BodyPartSystemIface() = delete;
    ~BodyPartSystemIface() = delete;
    static constexpr uint32_t kVTable = 0xeba198; // 89 slots

    OffsetLimitTable *mOffsetLimits;   // +0x04  (system +0x20)
    std::vector<SurfaceRecord, CasAlloc<SurfaceRecord>> *mRecords; // +0x08  (system +0x24)
    PartShapeMap *mShapes;             // +0x0c  (system +0x28)
    PartMeshTable *mMeshes;            // +0x10  (system +0x2c)
    RegionMaskTable *mRegionMasks;     // +0x14  (system +0x30)
    BodyPartEntryVector *mRedoStack;   // +0x18
    BodyPartEntryVector *mStack;       // +0x1c
    ActiveRegionTable *mActiveRegions; // +0x20  (system +0x3c)
    cFloatNameMap *mFloatNameMap;      // +0x24  (system +0x40)
    SnapshotMap *mSnapshots;           // +0x28  (system +0x44)
    PartMaterialTable *mMaterials;     // +0x2c  (system +0x48)
    ResourceMap mResources;            // +0x30  (system +0x4c)
    ArchetypeTable mArchetypes[4];     // +0x38  (system +0x54) indexed by +0x118 (unchecked)
    PartModifierTable mModifiers;      // +0x58  (system +0x74)
    IdVector mListA;                   // +0x60  (system +0x7c) the part kinds
    IdVector mListB;                   // +0x6c  (system +0x88) the part keys
    IdVector mListC;                   // +0x78  (system +0x94) the part ids
    SurfaceMap mSurfaceMap;            // +0x84  (system +0xa0)
    SurfaceSetVector mSurfaceSets;     // +0x8c  (system +0xa8)
    cRZString mRegion;                  // +0x98  (system +0xb4)
    uint8_t mBlockB8[16];              // +0xb8
    uint8_t mBlockC8[16];              // +0xc8
    uint8_t mBlockD8[16];              // +0xd8
    uint8_t mKeys[2][16];              // +0xe8 / +0xf8
    uint32_t mCoatFlags;               // +0x108
    // +0x10c  a pet is shown in its species' plain coat (system +0x128); slot 62 stores it, slot 71 zeroes it
    uint8_t mUsesPlainCoat;
    uint32_t mLastKind;                // +0x110  the part kind slot 24 last applied (7 counted as 3)
    uint32_t mLastKey;                 // +0x114  its key (0 for a non-zero id)
    uint32_t mAge;                     // +0x118
    uint32_t mCategoryMask;            // +0x11c  (system +0x138, 0x3f after construction) slot 88 ANDs it with an item's
                                       //         category mask and the id's (0xb5fd30)
    // +0x120  the levels of detail other than 0 are refreshed too (system +0x13c); slots 68-70 set and answer it
    uint8_t mAllLevelsOfDetail;
    uint32_t mLastPartId;              // +0x124  the part id slot 24 last applied
    uint8_t mUnused128;          // +0x128  unused: zero after construction, never read
    uint8_t mCheckOffsetLimits;        // +0x129  slot 63 checks the offset limits when nonzero
    uint8_t mKind6Dirty;               // +0x12a  set by PushKind6, taken by ApplyAll / ApplyAllPasses
    uint32_t mMaterialSerial;          // +0x12c  counts the material names slots 26 / 27 generate
    cTSCASLockedObjectManager mLockedObjects; // +0x130  (system +0x14c)
    PartGeometryCache mGeometry;       // +0x13c  (system +0x158)
    cTSSkinBaseFilter *mSkinBaseFilter; // +0x140  (system +0x15c)
    cTSSkinFilter *mSkinFilter;        // +0x144  (system +0x160)
    cTSOverlayFilter *mOverlayFilter;  // +0x148  (system +0x164) the filter slot 40 queries with

    // This subobject as the interface it is: a call through it is a call through the vtable at +0.
    cITSCASBodyPartSystem *Face() { return static_cast<cITSCASBodyPartSystem *>(static_cast<cIGZUnknown *>(this)); }
    cTSCASBodyPartSystem *System(); // the owning system (this - 0x1c; defined in cTSCASBodyPartSystem.h)
    // Slot 52's answer as the shape it is (GetPart hands out PartShape::mShape), not counted; null without one.
    nGZSceneGraph::cIShape *ShapeOf(uint32_t kind, uint32_t key, uint32_t id)
    {
        return static_cast<nGZSceneGraph::cIShape *>(Face()->GetPart(kind, key, id));
    }

    // ---- trivial stores and getters ----
    void StoreBlockB8(const void *src);        // slot 54, 0xb81a30: ret 4, 16 bytes to +0xb8
    void StoreBlockC8(const void *src);        // slot 74, 0xcf7f00: ret 4, 16 bytes to +0xc8
    void StoreBlockD8(const void *src);        // slot 56, 0xcf80c0: ret 4, 16 bytes to +0xd8
    void StoreDword108(uint32_t value);        // slot 60, 0xcf81c0: ret 4
    void StoreByte10C(uint8_t value);          // slot 62, 0xcf7f20: ret 4
    void StoreByte129(uint8_t value);          // slot 67, 0xcf7ef0: ret 4
    uint32_t ByteGate120(int32_t mode);        // slot 70, 0xcf3720: ret 4; mode 0 true, positive -> [+0x120] != 0, negative false (eax returned whole)
    const char *GetText();                     // slot 11, 0xceaae0: ret 0, c_str() of the string at +0x9c
    int32_t RedoStackCount();                  // slot 19, 0xcf6810: ret 0, entries in the redo stack
    int32_t StackCount();                      // slot 18, 0xcfab60: ret 0, entries in the modifier stack
    const void *GetKey(uint32_t index);        // slot 59, 0xcf2160: ret 4, +0xe8 + 16*index for index 0/1, else the zero GUID
    uint32_t AgeMask();                        // slot 72, 0xcf3210: ret 0, 0x267350 applied to the +0x118 selector

    // ---- queries on the modifier stack ----
    bool HasActiveMorph(const char *name);     // slot 8, 0xcf3220: ret 4, a kind-1 record with a non-zero weight and this name
    float TopMorphWeight(const char *name);    // slot 51, 0xce1690: ret 4, weight of the newest record if it is kind 1 with this name, else 0
    float SumNamedWeights(const char *name, uint32_t unused); // slot 50, 0xcf4310: ret 8, kind 2/7 weights by name, newest first, up to a kind-1 record
    bool ClearPartWeight(int32_t value, int32_t category);    // slot 17, 0xcf7370: ret 8, zeroes the weight of kind-3 records with this value (+8) and category (+4; -1 = any)
    void ClearGuidPartWeights(const uint32_t *guid);          // slot 39, 0xcf7220: ret 4, zeroes the weight of kind-3 records named by this GUID

    // ---- pushes onto the modifier stack (each builds a record, copies it onto the end, destroys the temporary) ----
    void PushMarker();                         // slot 32, 0xcf59e0: ret 0, a kind-8 record with nothing in it
    void PushKind5(const void *items);         // slot 33, 0xcf5ce0: ret 4, kind 5 weight 1.0 carrying a copy of the item vector (only when +0x118 != 0)
    void PushKind6(const NamedWeight *source); // slot 35, 0xcf5da0: ret 4, kind 6 named from the string at source+4, weight from source+0x20; sets +0x12a
    void PushKind0(const char *name);          // slot 47, 0xcf5e50: ret 4, kind 0 with weight 1.0

    // ---- dispatchers over the id lists (they call other slots of this object, and original helpers on the system) ----
    void VisitIds(uint32_t a, uint32_t b);     // slot 21, 0xce3280: ret 8, slot 20(a, b, id) for each id at +0x78
    // Slots 64 and 65, ret 0x18: the limits of a pair of regions set / read for the part (kind, key) of each id at +0x78.
    void SetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float low, float high); // slot 64, 0xcf76a0
    void GetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float *low, float *high); // slot 65, 0xcece60
    void ApplyGuidText(const char *text, uint32_t a, uint32_t b);  // slot 38, 0xcf5ca0: ret 0xc, parses the text into a GUID (0x4f8eb0) and calls slot 37
    void StoreKey(uint32_t index, const void *key);               // slot 58, 0xcf8140: ret 8, sets key 0/1 when it changes, then refreshes
    void ApplyAll(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5, uint32_t p6);  // slot 22, 0xcfac20: ret 0x18
    void ApplyAllPasses(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4);                       // slot 23, 0xcfade0: ret 0x10

    // Slots 44 and 46, ret 4: only when +0x118 != 0. Empties the vector of cRZString passed in (each element destroyed
    // through its own vtable slot 33 with flag 0), then appends the name of every kind-3 record with a non-zero weight
    // whose value (+8) is 0 or 0xb (slot 44) / 5 (slot 46) with the game's push_back 0x3a05e0.
    void CollectNamesValue0B(NameVector *out);   // slot 44, 0xcf1f70
    void CollectNamesValue5(NameVector *out);    // slot 46, 0xcf1d90

    // Slots 34 and 36: whether the newest kind-5 / kind-6 record equals the given contents (al only; the upper bits of eax
    // are leftovers in the original).
    bool ItemsMatchNewestKind5(const BodyPartItemVector *items);   // slot 34, 0xcf3360: ret 4, same item count and every item's two strings and dword equal
    bool MatchesNewestKind6(const NamedWeight *named);             // slot 36, 0xcf3410: ret 4, same name (text through slot 5) and weight

    // ---- resets ----
    void ClearRegionMasks();                   // slot 10, 0xcf71f0: ret 0
    void LoadFaceData();                       // slot 4, 0xcf3750: records and name map emptied, then the FACE resource of
                                               // the first package (of the directories 0x8ded6280) that has one is read
    void ResetState();                         // slot 9, 0xcf7110: ret 0: zero GUIDs into +0xb8/+0xc8/+0xd8, +0x108 = 1; the shapes, the age's archetypes (not at age 0), the modifiers, the geometry and the locked objects cleared, slot 16 called

    // ---- undo and redo ----
    void PopEntry(uint32_t moveToRedo);        // slot 14, 0xcfab70: ret 4 (byte flag): removes the newest record, optionally onto the redo stack
    void RedoEntry();                          // slot 15, 0xcf6820: ret 0: takes the newest redo record and replays it through the push slots
    void ClearStacks();                        // slot 16, 0xcf6e80: ret 0: destroys every record of both stacks

    // ---- parts (lane JA). A part is looked up by (a, b, id): the two outer keys and an id of the list at +0x78 ----
    // Slots 43 and 45, ret 4: only when +0x118 != 0. Zero the kind-3 weights for value 0 and 0xb (slot 43) / 5 (slot 45)
    // through slot 17, then apply each name of the vector through slot 38 (text, 1, 0): the counterparts of slots 44 / 46.
    void ApplyNamesValue0B(const NameVector *names); // slot 43, 0xcf80e0
    void ApplyNamesValue5(const NameVector *names);  // slot 45, 0xcf8070
    void ApplyNames(const NameVector *names);        // both: each name through slot 38 (text, 1, 0)
    void *GetPart(uint32_t a, uint32_t b, uint32_t id); // slot 52, 0xcf43d0: ret 0xc, the system's lookup 0xcf1670, its +0xc
    // Slot 30, ret 4: the target's slot 18, then for every (A, B, C) id triple of the three lists the system's 0xce5830
    // (target, a, b, c, flags); for a non-zero +0x118 two passes per (a, b) around 0xcfa2d0(a, b, 0, 0). The byte results
    // ANDed together (1 for no calls; 0 for a null target).
    uint8_t ApplyToAllParts(void *target);
    // Slot 81, ret 0xc: for each id, each child of the part (slot 21, then slot 20 of each child) that answers interface
    // 0x3ca0e8ab with its virtual base's slot 18 non-zero gets slot 82(a, b, id, system as 0x4512dd13); then slot 82(a, b,
    // id, target) for each id. The byte results ANDed (0 for a null target).
    uint8_t ApplyToChildren(uint32_t a, uint32_t b, void *target);
    // Slot 83, ret 0x14: the node `name` of the system's slot-14 object for (a, b): its transform (slot 53) copied out,
    // the 12-byte position and the 16 bytes from +0xc. False when there is no object or node.
    bool GetNodeTransform(uint32_t a, uint32_t b, const char *name, void *position, void *rotation);
    // Slot 20, ret 0xc: refreshes the part (a, b, id) and the parts linked to it (slot 53): for each id the object
    // lists (its slot 56), the entry of that id (slot 48) gets slot 34, ids other than 0 only while slot 69 is set.
    void RefreshPart(uint32_t a, uint32_t b, uint32_t id);
    // Slot 53, ret 0x18: the parts linked to part (a, b, id) through the system's entry 0xcf04b0 for the part's first id:
    // each enabled link (+8) with an object (+0xc) adds that object (counted) to `objects`, its value (0xcfeba0) to
    // `values` and its GUID (0xcff0c0 when its kind 0xd025f0 is 8, else the zero GUID) to `guids` (both optional).
    void CollectLinkedParts(uint32_t a, uint32_t b, uint32_t id, ::ServiceRefVector *objects, IdVector *values,
                            GuidVector *guids);

    // ---- copying in (lane JA) ----
    // Slot 29, ret 0x1c: copies state from `source` (another object's interface: slot 24 its kind, 30/31 two GUIDs, 32 a
    // key by index, 33 a word, 34-38 records) through this face's own slots; each flag byte selects one group. Nothing
    // when the source's kind is 1.
    void CopyFrom(void *source, uint8_t resetBlocks, uint8_t copyWord, uint8_t copyKeys, uint8_t copyNamed, uint8_t copyItems,
                  uint8_t copyNames5);
    // Slot 37, ret 0xc: the skin base filter narrowed to this age and GUID; for the skin catalog's first match whose
    // category, value and layer 0xcf1c20 gives, a kind-3 record named by the GUID text (weight 1 when `on`) replaces the
    // first matching kind-3 record (same category, a layer not above it, same value unless the age is 0; never when
    // `asNew`) or is appended.
    void ApplyPartGuid(const uint32_t *guid, uint8_t on, uint8_t asNew);
    // Slot 24, ret 0x28: for part (kind, key, id) and each of its ids (all of them through slot 56, else slot 57's)
    // that has an entry (slot 48), each (kind, key) pair (all of lists A / B, or the part's own) gets the system's entry
    // 0xcf04b0 rebuilt (0xcfbbb0, 0xce7430; +0x50 = -1 first when `resetIndex`), the objects worn on it moved (0xcfb180), and a
    // refresh (slot 31, then 0xcfb180 for those objects), each when its flag is set; +0x110/+0x114/+0x12c remember the last one.
    void ApplyPart(uint32_t kind, uint32_t key, uint32_t id, uint8_t allKinds, uint8_t allKeys, uint8_t allIds, uint8_t rebuild,
                   uint8_t refresh, uint8_t firstPass, uint8_t resetIndex);
    // Slot 80, ret 0x14: the mean of (position - base position) over the vertices of entry (kind, key, id, 0) whose
    // weight for `region` (0xcf29b0) is exactly 1; false (out untouched) for null `region`, no weights or no such vertex.
    bool AverageWeightedOffset(uint32_t kind, uint32_t key, uint32_t id, const char *region, float *out);

    // ---- lane JY ----
    // Slots 6 and 7, ret 4: the archetype `name` of the current age erased / looked up.
    void EraseAgeName(const char *name);       // slot 6, 0xcf6ee0
    bool HasAgeName(const char *name);         // slot 7, 0xcf3280
    // Slot 12, ret 4: the snapshot under `id` (inserted zero-filled when missing) set from the current state.
    void SaveSnapshot(int32_t id);             // 0xcf74c0
    // Slot 13, ret 4: false when there is no snapshot under `id`; else the system's 0xce9530 and 0xcebb70, the age (slot
    // 71 with the saved mask), the blocks (slots 54, 74, 56), the stack, the keys and +0x108 restored, then 0xcf8670.
    bool RestoreSnapshot(int32_t id);          // 0xcf73e0
    // Slot 71, ret 4: the age 0xb5b700 maps `code` to; when it changes, everything that depends on it is reset and
    // rebuilt (+0xd8 zeroed, keys, 0xcf8670, slots 10 and 9, +0x10c, the resource cache, the category lists and names).
    void SetAge(uint32_t code);                // 0xcf85e0
    // Slot 48, ret 0xc: with `merge` set and the newest record a kind-1 record of this name (any case), its weight
    // grows by `weight` (clamped to 0..1) and the mesh entries 0xcf06e0 collects that belong to the newest record (+0x50
    // the record count, enabled at +0x54) are rebuilt from their base positions and reweighted (0xce18c0) when they are of
    // the last part (+0x110/+0x114), else marked stale (+0x50 = -1); otherwise a kind-1 record is pushed.
    void AddMorph(const char *name, float weight, uint8_t merge);   // 0xcf54e0
    // Slot 49, ret 8: the same for kind-7 records (no clamp, no enabled flag): 0xce1550 moves the entries from the old
    // total (weight + extra) to the new one; otherwise a kind-7 record is pushed with slot 50's sum as its extra.
    void AddNamedWeight(const char *name, float weight);            // 0xcf5770
    // Slot 5, ret 8: for each id `source` lists (its slot 14), the points of that id (slot 13; its slot 16 gives the kind,
    // key and two more values) are copied into this system's part entry (0xcec500) for `name`.
    void ImportPartData(void *source, const char *name);            // 0xce09a0
    // Slots 85 and 86: a text line per id of +0x78 about the vertex ids of the id's part entry for `name` (0xcec500, or
    // 0xcf07a0 with a group index), handed to `out` (a cIGZString: emptied with slot 26, set with slot 16).
    void ReportVertexIds(const char *name, void *out);                       // slot 85, 0xcee3f0, ret 8
    void ReportGroupVertexIds(const char *name, uint32_t group, void *out);  // slot 86, 0xcee680, ret 0xc
    // Slot 87, ret 8 (lane JZ): for each region of the delimited list and each id of +0x78 whose part has weights for
    // it (0xcf29b0), a line when the region mask is missing (a region the part id must cover, +0x42 clear), the vertex
    // ids are missing (+0x30 clear) or fewer were matched (+0x3c < +0x34: the counts); handed to `out` like slot 85.
    void ReportRegionMasks(const char *regions, void *out);                  // 0xcee930
    // Slot 66, ret 4: `out` emptied, then one "a|b|c|d" text (the image's list delimiter) per record of +0x08.
    void CollectRecordTexts(std::vector<std::basic_string<char, std::char_traits<char>, CasAlloc<char>>,
                                        CasAlloc<std::basic_string<char, std::char_traits<char>, CasAlloc<char>>>> *out); // 0xced0e0
    // Slot 28, ret 8: (`reset`: slot 16 first) the property set the queried object (GetCachedQueriedObject, its slots
    // 19 and 33) gives for `id`: the hair and skin tone GUIDs to slots 74 and 54, then for each of the overlay count's
    // overlay properties the text before its first delimiter to slot 38 (text, 1, 0).
    void ApplyOutfitProperties(const char *baseMaterial, uint8_t reset); // 0xcf9f30

    // ---- lane JZ: the point exports. `source` lists ids (its slot 14), each id's 12-byte points (slot 13) and the
    // part entry key (slot 16: kind, key, part id, id); `target` is emptied first (its slot 18) and gets one point
    // vector per id (slot 12). They run at age 1: the state is saved under 0x91e37c4f (slot 12), the age set (slot
    // 71) and restored after (slot 13), each only when slot 72 says the age mask is not 1 already. ----
    // Slot 76, ret 8: per vertex of the id's part entry a (point - vertex origin) delta and the vertex's uv, reading
    // the points two at a time (an ORIGINAL-BUG stride: see the source).
    void ExportPointDeltas(void *source, void *target);                // 0xce9840
    // Slot 77, ret 8: per vertex the origin plus the point of the same index, then a zero point.
    void ExportPointPositions(void *source, void *target);             // 0xce9b30
    // Slot 78, ret 0xc: per vertex its origin and uv; the origin moved by the first (delta, uv) pair of the points whose
    // uv matches the vertex's (same signs, within 1e-4), except for the kinds `mode` 3 / 4 leaves alone.
    void ExportPositionsByUv(void *source, void *target, uint32_t mode); // 0xce9e20
    // Slot 41, ret 4: the morph records removed (face-0 slot 13) and an empty kind-0 group pushed (slot 47), then each
    // text parsed (0xb5ebe0: name, kind, weight): kind 1 a morph (slot 48, weight, no merge; before it, with no group
    // yet and a weight of at least 1, the morphs removed and the empty group pushed again), kinds 4 / 2 a named weight
    // (0xcf5930 with merge 0 / 1), kind 3 a group pushed (slot 47) when it differs from the last (the image's
    // "every region" list counting as the empty group).
    void ApplyModifierTexts(const NameVector *texts); // 0xcf81d0
    // Slot 42, ret 4, the inverse of slot 41: `out` emptied, then the stack's records (those of weight 0 only when kind
    // 0) as (name, code, weight): kind 1 code 1 (at weight >= 1 with no group seen yet, the list so far dropped), 7 code
    // 4, 2 code 2, 0 code 3 when its name differs from the last group's; each formatted by 0xb5f0b0 ("%s:%d:%f").
    void ExportModifierTexts(NameVector *out); // 0xcf2180
    // Slot 31, ret 0x10: part (kind, key, id) (slot 52) and its entry 0xcf04b0(kind, key, id, partId) written back into
    // the part's geometry (its slot 48(partId)): the geometry's mesh (slot 39) must have one group per entry group; per
    // group with a vertex block, the position and normal elements (0xaeda40) are read out (index and vertex iterators),
    // each entry vertex's position (+0) / normal (+0x30) stored at the slots the group's index maps give, and both
    // uploaded (mesh slot 12); the mesh is handed back (geometry slot 38).
    void RefreshGeometry(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId); // 0xce7ee0
    // Slot 40, ret 0xc, 0 / 1 in eax: the overlay filter (+0x148) set up (a and b mapped by 0xb5fc80 / 0xb5fd20, the age
    // mask, the +0xb8 / +0xc8 blocks, the GUID of `guidText`) and the resource catalog queried (retried with the skin
    // base's GUID 0xceefb0 in place of +0xc8 when nothing matched); the first match's value (its slot 7 / 6 for types
    // 4 / 5); then whether an enabled kind-3 record (weight above 0.5, the last of case-insensitively equal names
    // deciding) has a first match with the same GUID and that value.
    uint32_t IsGuidApplied(uint32_t a, uint32_t b, const char *guidText); // 0xcf45e0
    // Slot 82, ret 0x10, always true: for each bone adjust of the part entry (kind, key, id) (0xcf04b0 with part 0,
    // its 0x3c-byte records at +0x18), when the target has that bone (0xae7490), the target's "bone_adjust" extension
    // tagged with the bone (0xaeb5b0, slot 18) or a new one (the framework's slot 3, added with the target's slot 22)
    // gets the translation and rotation (its slots 5 and 7), and so does the bone node (its slots 64 and 65).
    bool ApplyBoneAdjusts(uint32_t kind, uint32_t key, uint32_t id, void *target); // 0xce0e60
    // Slots 26 and 27: a material from the property set the queried object (GetCachedQueriedObject, its slots 19 and
    // 33) gives for `id`: its material (slot 7, held) named `name` or a generated unique name (+0x12c counted, the
    // queried object's slot 31 says whether a name is taken), parameters set (its slot 13), handed to the queried
    // object (slot 23 with 2), then its "_txmt" resource key (0xae7340 with `keyArg`) and `resourceArg` set on the
    // material's slot-9 object, and the persist service told; the material's slot 19 returned (0 without properties).
    // Slot 26, ret 0x14: the age and gender come from the properties (both required; numbered with the name), plus
    // the eye gizmo flag and the overlay count and overlay texts copied.
    const char *CreateSkinMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg, uint8_t eyeGizmo); // 0xcea630
    // Slot 27, ret 0x20: `a`, `b` number a generated name; the species is set, and with `hair` the hair flag and
    // alpha blending.
    const char *CreateHairMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg, uint32_t a, uint32_t b,
                                   uint32_t species, uint8_t hair); // 0xcea2f0

    // ---- lane KA ----
    // Slot 25, ret 0x10: the part entries of (kind, key) made for each id of +0x78 (0xcf04b0 with part 0), then each
    // material of the part (mMaterials[PartTableKey(kind, key)]) that is rebuildable and used by some subset is rebuilt
    // (0xcfb1d0) and renamed after the new material; with `applyToParts`, each subset user's part (slot 52) gets the
    // (material, subset) names through its slot 34: directly when the user's GUID is the zero key, else on each linked
    // object of each of the part's ids (slot 56) whose link GUID (0xcff0c0) is the user's. True when any was renamed.
    bool RebuildPartMaterials(uint32_t kind, uint32_t key, uint32_t materialArg, uint8_t applyToParts); // 0xcfb830
    // Slot 3, ret 4: empties the containers `flags` selects: 1 the archetypes of every age, 2 the modifiers; 8 the meshes,
    // the geometry, the locked objects, the shapes and the materials; 4 the region masks; 0x10 slot 16, then the two
    // stacks and the snapshots. The containers behind a pointer (all but the first two) are replaced by new ones.
    void ClearData(uint32_t flags); // 0xcf4f50
    // The key of a part's per-part tables (the face-0 slot 14 cache and mMaterials): kind (7 as 3) in bits 1-7, the low
    // bit of `key` in bit 0 at age 0.
    int32_t PartTableKey(uint32_t kind, uint32_t key) const
    {
        const uint32_t k = kind == 7 ? 3 : kind;
        return static_cast<int32_t>((k & 0x7f) * 2 | (mAge == 0 ? key & 1 : 0));
    }

    ArchetypeTable &AgeArchetypes() { return mArchetypes[mAge]; } // unchecked, as the original indexes it

    // ---- lane KB ----
    // Slot 88, ret 4: `out` (a cIGZString) emptied (slot 26), then for a non-zero age a bone report appended line by line
    // (slot 19). The skin base filter (+0x140) is reset (its slot 7) and set to the age mask, 8 and 2; the catalog's
    // modifiers (slot 34) and archetypes (slot 32) for it are grouped by GUID (their slots 10 / 6), and per GUID and id
    // of +0x78 each bone of the GUID's part entry (0xcf07a0 per group, "MOD+" / "MOD-" when the entry is signed; 0xcec500
    // for archetypes) whose name the id's base part entry (0xcf04b0) also has is printed with the delta and both
    // positions, under the name of the first item of the GUID in the id's categories (+0x11c).
    void ReportBones(void *out); // 0xced540
    // Slot 63, ret 0x10: `out` emptied, the service 0xb390c0 fetched, and `flags` ("region,flag" texts; flag 1 picks
    // outfit A for the region, else B; A without a text) read. For each kind of +0x60, key of +0x6c and id of +0x78 whose
    // part (slot 52) exists, each part id of it (the part's slot 56): the entry 0xcf04b0 refreshed (0xce4590) and its
    // +0x50 zeroed; with groups, and both outfits having the part (their slot 15 then 13), each record of +0x08 whose two
    // regions have weights (0xcf29b0): each region fitted to its outfit once per part (0xce3010), the offset of their
    // centre heights (0xce9710 at 0.9) checked against the limits at +0x04 (only with +0x129; else +-9999): below moves
    // region 3, above region 2 (0xce1600 by the excess), and a "kind,key,a,b,verdict,offset" line is added (verdict 0
    // below, 1 above, 2 within); after the records 0xce7430 and slot 31 (kind, key, id, part id).
    void CheckRegionPairs(void *outfitA, void *outfitB, const ServiceStringVector *flags, ServiceStringVector *out); // 0xce1ff0
    // Slot 84, ret 0xc: writes the mesh of entry 0xcf04b0(kind, key, age ? 2 : 0, 0) (rebuilt with 0xcfbbb0 + 0xce7430)
    // as a Wavefront file `path` + ".obj" (false when it does not open): positions and normals keyed by the vertices'
    // indices (+0x4a / +0x4e; missing indices up to the largest filled in), texture coordinates per position index
    // (a corner whose coordinate differs by more than 1e-6 gets its own), then the faces. Then, when the part (slot 52)
    // has a "face" whose properties name a "compositeBaseTextureName" texture with a level-0 image, that image is saved
    // by the image service as `path` + ".bmp". True once the file was written.
    bool ExportFaceObj(const char *path, uint32_t kind, uint32_t key); // 0xceac20
};
static_assert(offsetof(BodyPartSystemIface, mSnapshots) == 0x28 && offsetof(BodyPartSystemIface, mResources) == 0x30 &&
                  offsetof(BodyPartSystemIface, mArchetypes) == 0x38 && offsetof(BodyPartSystemIface, mRegion) == 0x98 &&
                  offsetof(BodyPartSystemIface, mLockedObjects) == 0x130 && offsetof(BodyPartSystemIface, mGeometry) == 0x13c && offsetof(BodyPartSystemIface, mListA) == 0x60 &&
                  offsetof(BodyPartSystemIface, mCoatFlags) == 0x108 && offsetof(BodyPartSystemIface, mLastKind) == 0x110 &&
                  offsetof(BodyPartSystemIface, mAllLevelsOfDetail) == 0x120 && offsetof(BodyPartSystemIface, mMaterialSerial) == 0x12c &&
                  offsetof(BodyPartSystemIface, mOverlayFilter) == 0x148,
              "BodyPartSystemIface layout");

} // namespace nTSCASCore
