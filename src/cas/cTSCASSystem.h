#pragma once
// nTSCASCore::cTSCASSystem: Create-a-Sim's top-level system service (service id 0x4cf22ab5, priority 0xffd23940; the sim
// COM director's class object 0x2cf22aa2 creates it for cITSCASSystem 0x2cf22a9b). 0x140 bytes, /O2. Lanes IU, JI.
//
// What it holds: three queues of sim-building jobs (+0xf8 new sims, +0x100 children of two parents, +0x108 outfit jobs),
// worked one step per OnTick through the job steppers (0x5083b0, 0x507600 and 0x508c60, all ours); the
// outcome of each finished job by sim id (+0x110); the family being edited (+0xac, with its members at +0xb0);
// caches of what CAS asked the catalogs before (+0x2c skin-fragment queries by kind, +0x4c fragments by type, +0x6c / +0x8c
// keys by name, +0xd8 "is not the default" by resource group), and the free-will / detail settings CAS mode saves.
//
// Faces (RTTI order): +0 cRZSystemService / cIGZSystemService (vtable 0xdce5f4, 13 slots), +4 cRZUnknownMT (0xdce62c, 6),
// +0x1c nTSCASCore::cITSCASSystem (0xdce648, 40 slots), +0x20 cIGZMessageTarget2 (0xdce6ec, 4). The original's interface
// slot bodies take `this` as their face; ours are members (the compiler adjusts).
//
// Standalone shape (docs/standalone-shape.md): the creator 0x502860 (registered by address with the sim COM director) is
// the only caller of the constructor 0x4ff850; the vtables are referenced only by the constructor and the destructor
// 0x5006d0. Both hooks on: every system carries our vtables.
#include "cas/CASFragmentFilters.h"      // the filters the gathers hand the catalog
#include "cas/cTSSkinCatalog.h"          // SkinKey / SkinKeyLess (the resource key and the order the game's sets use)
#include "gz/cGZDBSegmentPackedFile.h"   // GZServiceAllocator
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZRandom.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include "rz/MessageIdSet.h"
#include <string>
#include <unordered_map>
#include <vector>

class cITSFamily;
class cITSNeighbor;
class cITSObjectSelector;

namespace nGZSceneGraph {
class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
} // namespace nGZSceneGraph

namespace nTSCASCore {

class cITSBinInfo;
class cITSSimFragment;
class cITSSimOutfitData;

using CASRef = cRZAutoRefCount<cIGZUnknown>;

// A catalog item a gather hands out (0x28 bytes; copy 0x50c7b0, destructor 0x500050): nine counted objects (the fragment,
// its outfit, the property set and what the gatherer 0x506c80 looked up for it) and a flag.
struct CASItem {
    enum RefSlot : unsigned {
        kRefFragment = 0,    // the sim fragment
        kRefBinSkin = 1,     // 0xebcf3e27 (iid 0xebcf3e20)
        kRefOverlay = 2,     // texture/mesh overlay properties (0x2c1fd8a1 / 0x0c1fe246, iid 0x8c1571d6)
        kRefArchetype = 3,   // 0x8c93e35c (iid 0x8c93e358)
        kRefModifier = 4,    // 0x0c93e3de (iid 0x0c93e3da)
        kRefOutfit = 5,      // 0xac598eac (iid 0xac598ea8)
        kRefSkinTone = 6,    // 0x4c158081 (iid 0x4c15807c)
        kRefSkinToneAlt = 7, // 0x8c1580b5 (iid 0x8c1580ae)
        kRefBodyOptions = 8, // 0xd1954460 (iid 0xd1954459)
        kRefCount = 9,
    };

    CASRef refs[kRefCount]; // +0x00
    bool flag;              // +0x24
};
static_assert(sizeof(CASItem) == 0x28, "CASItem");
// The gathers' out-parameter and the type cache's value (allocator service; growth 0x4fe430).
using CASItemVector = std::vector<CASItem, GZServiceAllocator<CASItem>>;

// The library's functions over CASItem that game code still calls: 0x5f3dd7 grows a vector of them, 0x75616b copies a
// range, 0x31c000 and 0x31c2e0 allocate for elements of the same size.
struct CASItemAdapters {
    // 0x4fe430: a copy of `item` at `where`, in a bigger block (the vector is full). The new element.
    static CASItem *__fastcall GrowAndInsert(CASItemVector *self, void *edx, CASItem *where, const CASItem &item);
    static void __fastcall CopyConstruct(void *allocator, void *edx, CASItem *memory, const CASItem &item); // 0x50c7b0
    static CASItem *__fastcall Construct(CASItem *memory, void *edx, const CASItem &item); // 0x5f421d: the copy constructor
    static CASItem *__fastcall Assign(CASItem *self, void *edx, const CASItem &item);      // 0x5002a0: operator=
    static void __fastcall Destroy(CASItem *self, void *edx);                                             // 0x500050
    // 0x31bf60: raw memory for `count` elements.
    static CASItem *__cdecl Allocate(GZServiceAllocator<CASItem> &allocator, const uint32_t &count);
    // 0x4ff0c0: copies [first, last) into raw memory. The end of the copies.
    static CASItem *__cdecl UninitializedCopy(const CASItem *first, const CASItem *last, CASItem *memory,
                                              GZServiceAllocator<CASItem> &allocator);
};

// What an outfit job does besides putting the stored skins on the outfit and saving it (the last argument of a job).
enum OutfitJobKind : uint32_t {
    kSaveFaceSkins = 0x1,       // face skins made from the look shown and saved with the outfit
    kEveryAge = 0x2,            // made for every age, not only the outfit's own
    kFillNames = 0x4,           // a new Sim gets names (StepNewSimJob; the outfit job does not look at it)
    kArchetypeInstance0 = 0x8,  // the archetype saved with the face skins has instance 0,
    kArchetypeInstance2 = 0x10, // or 2; 1 with neither
};

// A queued new Sim (CreateSim; node 0x38, copy 0x4ff570 = the implicit copy): stepped by StepNewSimJob 0x5083b0.
struct NewSimJob {
    uint32_t state;                                          // +0x00 the stepper's state (0 at the start)
    int32_t species;                                         // +0x04 its index: human, large dog, small dog, cat
    uint32_t ages;                                           // +0x08 -1: drawn
    uint32_t genders;                                        // +0x0c -1: drawn
    uint32_t skinTone;                                       // +0x10 1..4; anything else: drawn
    uint32_t outfitKind;                                     // +0x14 OutfitJobKind bits of the outfit job that follows
    bool done;                                               // +0x18 set by the stepper when the Sim was built
    cRZAutoRefCount<cITSNeighbor> neighbor;                  // +0x1c the neighbour the job builds
    cRZAutoRefCount<cITSObjectSelector> character;           // +0x20 its character's definition
    cRZAutoRefCount<cITSSimOutfitData> outfit;               // +0x24
    std::list<cRZAutoRefCount<cITSSimOutfitData>> extras;    // +0x28 outfits merged into its own
};
static_assert(sizeof(NewSimJob) == 0x30, "NewSimJob");

// A queued child of two parents (CreateChild; node 0x28): stepped by StepChildJob 0x507600.
struct ChildJob {
    uint32_t state;                                // +0x00 the stepper's state (0 at the start)
    int32_t parentA;                               // +0x04 the parents' neighbour ids
    int32_t parentB;                               // +0x08
    uint32_t species;                              // +0x0c the species bit (1, 2, 4, 8)
    bool done;                                     // +0x10 set by the stepper's last state
    cRZAutoRefCount<cITSNeighbor> neighbor;        // +0x14 the child
    cRZAutoRefCount<cITSObjectSelector> character; // +0x18 its character's definition
    cRZAutoRefCount<cITSSimOutfitData> outfit;     // +0x1c made in state 1
};
static_assert(sizeof(ChildJob) == 0x20, "ChildJob");

// A queued outfit job (RunOutfitJob, and the follow-up of a finished Sim; node 0x58, constructor 0x4ff710, destructor
// 0x500180 (the implicit one), copy in 0x50ca40): stepped by StepOutfitJob 0x508c60.
struct OutfitJob {
    uint32_t state = 0;                            // +0x00
    int32_t step = -1;                             // +0x04 (the stepper never reads it)
    uint32_t guid;                                 // +0x08 the character's GUID
    bool result = false;                           // +0x0c the outcome filed by sim id when done
    uint32_t kind;                                 // +0x10 OutfitJobKind bits
    uint32_t ageIndex = 0;                         // +0x14 the outfit's age and gender as the body part system's indices
    uint32_t genderIndex = 0;                      // +0x18
    cRZAutoRefCount<cITSNeighbor> neighbor;        // +0x1c found by the GUID when none
    cRZAutoRefCount<cITSObjectSelector> character; // +0x20 its character's definition
    cRZAutoRefCount<cITSSimOutfitData> outfit;     // +0x24 loaded from the character's file when none
    bool hasHairTone = false;                      // +0x28
    bool hasSkinTone = false;                      // +0x29
    SkinKey hairTone = {};                         // +0x2c shown instead of the outfit's own
    SkinKey skinTone = {};                         // +0x3c
    uint8_t reloadRecord = 0;                      // +0x4c the rollback of the character's file ended before it is flushed

    OutfitJob(uint32_t guid, uint32_t kind);
};
static_assert(sizeof(OutfitJob) == 0x50, "OutfitJob");

// A cached skin-fragment query (QueryFragments; node 0x68): its arguments and what GetSkinFragments answered.
struct FragmentQuery {
    CASRef bin;                // +0x00 the bin asked (counted)
    uint32_t kind;             // +0x04
    int32_t arg4;              // +0x08
    SkinKey keyA;              // +0x0c
    SkinKey keyB;              // +0x1c
    uint32_t args[4];          // +0x2c arguments 7..10
    SkinKey keyC;              // +0x3c (the zero key)
    uint8_t allowCustom;       // +0x4c AllowCustomContent's byte when asked
    CASItemVector items;       // +0x50
    int32_t count;             // +0x5c
};
static_assert(sizeof(FragmentQuery) == 0x60, "FragmentQuery");

// MSVC 14.40 std::unordered_map / list / set as in the game (unordered_map 0x20 bytes: max load factor, list, bucket
// vector, mask, max index; std::hash<uint32_t> / std::hash<std::string> are the game's FNV-1a).
using QueryCache = std::unordered_map<uint32_t, std::list<FragmentQuery>>;          // node 0x14; destructor 0x4ffc50
using TypeCache = std::unordered_map<uint32_t, CASItemVector>;                      // node 0x18; destructor 0x4ffbf0
using NamedKeys = std::unordered_map<std::string, std::set<SkinKey, SkinKeyLess>>;  // node 0x28; destructor 0x4ffcc0
using FlagCache = std::unordered_map<uint32_t, bool>;                               // node 0x10; destructor 0x15d6a0
static_assert(sizeof(QueryCache) == 0x20 && sizeof(TypeCache) == 0x20 && sizeof(NamedKeys) == 0x20, "unordered_map");
static_assert(sizeof(std::list<NewSimJob>) == 8 && sizeof(std::set<uint32_t>) == 8, "list / set");

// nTSCASCore::cITSCASSystem (iid 0x2cf22a9b): slots 3-39. Arity from each original's `ret N`.
class cITSCASSystem : public cIGZUnknown {
public:
    virtual uint32_t GetEditedSimId() = 0;                                       // 3 (folded 0x145770): +0x28
    virtual void SetEditedSimId(uint32_t id) = 0;                                // 4 (folded 0x149c60)
    // 5 (0x5011d0): a new Sim made from a template (-1: that of the species, an index 0..3) and its job, queued or (`now`'s
    // low byte) worked to the end with its outfit job. `extra`: an outfit (or none) merged into the Sim's own. The Sim's
    // id, -1 when it failed.
    virtual int32_t CreateSim(int32_t species, uint32_t ages, uint32_t genders, uint32_t skinTone, uint32_t templateId,
                              uint32_t outfitKind, void *extra, uint32_t now) = 0;
    // 6 (0x500e50): the same for a child of two parents, given by their neighbour ids (template -1: that of the species of
    // one of them, drawn at random).
    virtual int32_t CreateChild(int32_t parentA, int32_t parentB, uint32_t templateId, uint32_t now) = 0;
    virtual bool SetEditedSim(void *family) = 0;                                 // 7 (0x50b590): the family being edited
    // 8 (0x50b750): an outfit job (OutfitJobKind bits) for the character worked to the end at once; its outcome.
    virtual bool RunOutfitJob(uint32_t guid, uint32_t kind, const SkinKey *hairTone, const SkinKey *skinTone,
                              uint32_t reloadRecord) = 0;
    // 9 (0x502490): the Sim's outfit checked part by part in each category (FixOutfitPart 0x502120; the maternity one is
    // drawn at random) and, when anything changed, saved; whether it was (true also for a pet or a Servo, which need none).
    // `pickOne`'s low byte: a random skin for a part, not the first.
    virtual bool FixOutfitParts(uint32_t simId, uint32_t pickOne) = 0;
    // 10 (0x5009b0): the special outfit a key names applied to a sim (by id) and shown; false when nothing was found.
    virtual bool ApplySpecialOutfit(const SkinKey *key, uint32_t simId, uint32_t wear) = 0;
    virtual bool IsIdle() = 0;                                                   // 11 (0x5008b0): no job queued
    virtual bool GetResult(uint32_t simId, bool *out) = 0;                       // 12 (0x50b3d0)
    virtual bool IsNotDefault(const SkinKey *key) = 0;                           // 13 (0x504aa0)
    // 14 (0x50a9f0): the resources of the package the key's resource is in dropped by the skin catalog or the persist
    // system, the caches they touch emptied and the fragment types they change gathered again; false when the key is the
    // default or in no such package.
    virtual bool RefreshContent(const SkinKey *key) = 0;
    virtual bool IsCustomOrNotDefault(const SkinKey *key) = 0;                   // 15 (0x500cd0)
    virtual bool DeleteContent(const SkinKey *key) = 0;                          // 16 (0x50a980)
    virtual bool ResetCaches() = 0;                                              // 17 (0x500d00)
    virtual bool FillTypeCaches() = 0;                                           // 18 (0x506a10)
    // 19 (0x501dd0): the first bin the catalog lists whose name (its string resource's entry) is `name` (case ignored),
    // asked for `iid`; whether it had one.
    virtual bool FindBinByName(const char *name, uint32_t iid, void **out) = 0;
    // 20 (0x506ee0): a character's first and last names (its definition; in each of 44 languages) drawn from the name
    // tables for the neighbour's gender, or the last names emptied; false without either or the definition's fields.
    virtual bool FillNames(void *sim, void *description) = 0;
    virtual void ReloadOutfits(void *family) = 0;                                // 21 (0x500d30)
    // 22 (0x504910): QueryFragments without a bin, into a vector of its own (a8 = a3, a9 = a4, a10 = -2): any fragment.
    virtual bool HasFragments(uint32_t kind, int32_t a4, uint32_t a8, uint32_t a9, const SkinKey *keyA,
                              const SkinKey *keyB, uint32_t a7) = 0;
    // 23 (0x5039b0): eleven dwords (`ret 0x2c`; the game's callers, e.g. 0x757705, push eleven). The body reads ten and
    // passes nine of them on to GetSkinFragments; `unused` (+0x30) is never read. Declared with ten, the forwarder left the
    // caller's stack 4 bytes off (lane JJ: the Create-a-Sim crash in 0x5fe69f).
    virtual int32_t QueryFragments(void *bin, CASItemVector *out, uint32_t kind, int32_t a4, const SkinKey *keyA,
                                   const SkinKey *keyB, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                                   uint32_t unused) = 0;
    virtual bool LoadResource(const SkinKey *key, uint32_t iid, void **out) = 0; // 24 (thunk 0x50a970 -> 0x502dc0)
    virtual bool FilterFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t flags,
                                 const SkinKey *keyA, const SkinKey *keyB, uint32_t type) = 0; // 25 (0x50a590)
    virtual bool GetCosmetics(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles,
                              const SkinKey *keyB, const SkinKey *keyA, const SkinKey *keyC, uint32_t parts,
                              uint32_t flags) = 0; // 26 (0x50a0c0): cTSCosmeticsFragFilter
    virtual bool GetArchetypes(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5) = 0; // 27 (0x509f60)
    virtual bool GetModifiers(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5) = 0;  // 28 (0x50a4f0)
    virtual bool GetSkinTones(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5,
                              uint32_t a6) = 0;                                  // 29 (0x50a790)
    virtual bool GetBodyOptions(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5,
                                uint32_t a6) = 0;                                // 30 (0x50a000)
    // 31 (0x50a840): eleven dwords (`ret 0x2c`); the keys are compared with a skin part's (cTSBinSkinFragFilter).
    virtual bool GetSkinFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                                  const SkinKey *keyB, uint32_t styles, uint32_t categories, uint32_t parts,
                                  uint32_t allowedFlags, const SkinKey *keyC) = 0;
    // 32 (0x502e40): a skin for outfit categories (`parts`) that fits the masks and tones (keyA the skin tone, keyB the hair
    // tone): the skin itself or a stand-in (not counted; none without a skin or keyB).
    virtual void *FindSkinPart(uint32_t parts, void *part, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                               const SkinKey *keyB, uint32_t strict) = 0;
    virtual bool ApplyParts(void *target, const SkinKey *key, uint32_t part) = 0; // 33 (0x505de0)
    // 34 (0x503580): the same for a mesh overlay (either key may be none).
    virtual void *FindMeshOverlay(uint32_t parts, void *overlay, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                                  const SkinKey *keyB) = 0;
    // 35 (0x505fb0): the outfit's accessories for a category (`parts`, its index; 13: every one) without those of the bin
    // `excludeId` (a zero key) or of the bin of the mesh overlay `key` names, which is then put on (or a stand-in
    // FindMeshOverlay picks); whether `key` named an accessory.
    virtual bool ApplyMeshOverlay(void *sim, const SkinKey *key, uint32_t parts, uint32_t excludeId) = 0;
    // 36 (0x501730): an outfit's face shown in CAS (`show`'s low byte: with its stored face data); whether it has one.
    virtual bool ShowFace(void *sim, uint32_t show) = 0;
    // 37 (0x501d20): an outfit's face for the age and gender written to a file.
    virtual bool ExportFace(const char *path, void *outfit, uint32_t ages, uint32_t genders) = 0;
    // 38 (0x504230): with flags bit 1, whether the material of the outfit's face names (its cafOverlay<i> properties, a GUID
    // before a comma) an overlay that is custom content. Other non-zero flags: the outfit's parts asked for in every
    // category, and false.
    virtual bool FindFaceOverlay(void *sim, uint32_t flags) = 0;
    // 39 (0x5028d0): a random outfit of an object definition's group for the ages / genders (uncounted; null for none).
    virtual void *PickRandomOutfit(uint32_t definitionId, uint32_t seed, uint32_t ages, uint32_t genders) = 0;
};

class cTSCASSystem : public rz::cRZSystemService, public cITSCASSystem, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xdce5f4;
    static constexpr uint32_t kVTable4 = 0xdce62c;
    static constexpr uint32_t kCASVTable = 0xdce648;
    static constexpr uint32_t kMessageVTable = 0xdce6ec;
    static constexpr uint32_t kSize = 0x140;
    static constexpr uint32_t kServiceId = 0x4cf22ab5;
    static constexpr int32_t kPriority = int32_t(0xffd23940);
    static constexpr uint32_t kIid = 0x2cf22a9b;              // cITSCASSystem
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    cTSCASSystem();                    // 0x4ff850
    ~cTSCASSystem() noexcept override; // 0x5006d0 (deleting; +4 thunk 0x50067a)
    cTSCASSystem(const cTSCASSystem &) = delete;
    cTSCASSystem &operator=(const cTSCASSystem &) = delete;

    // 0x502860 (__cdecl): the sim COM director's creator: a new system (its +0 face; null when new failed).
    static cTSCASSystem *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x50a910; thunks 0x50a94d (+4), 0x50a955 (+0x1c), 0x50a95d (+0x20)
    uint32_t AddRef() override;                              // folded 0x1cc320 (thunks 0x1cc325 / 0x1cc32d / 0x1cc335)
    uint32_t Release() override;                             // folded 0x1cd7a0 (thunks 0x1cd7a5 / 0x1cd7ad / 0x1cd7b5)

    // ---- cIGZSystemService ----
    bool Init() override;                   // 0x5049d0
    bool Shutdown() override;               // 0x50bb10
    bool OnTick(uint32_t counter) override; // 0x506720

    // ---- cIGZMessageTarget2 (+0x20) ----
    bool DoMessage(void *message) override; // 0x5015c0

    // ---- cITSCASSystem (+0x1c) ----
    uint32_t GetEditedSimId() override { return mEditedSimId; }
    void SetEditedSimId(uint32_t id) override { mEditedSimId = id; }
    int32_t CreateSim(int32_t species, uint32_t ages, uint32_t genders, uint32_t skinTone, uint32_t templateId,
                      uint32_t outfitKind, void *extra, uint32_t now) override;
    int32_t CreateChild(int32_t parentA, int32_t parentB, uint32_t templateId, uint32_t now) override;
    bool SetEditedSim(void *family) override;
    bool RunOutfitJob(uint32_t guid, uint32_t kind, const SkinKey *hairTone, const SkinKey *skinTone,
                      uint32_t reloadRecord) override;
    bool FixOutfitParts(uint32_t simId, uint32_t pickOne) override;
    bool ApplySpecialOutfit(const SkinKey *key, uint32_t simId, uint32_t wear) override;
    bool IsIdle() override;
    bool GetResult(uint32_t simId, bool *out) override;
    bool IsNotDefault(const SkinKey *key) override;
    bool RefreshContent(const SkinKey *key) override;
    bool IsCustomOrNotDefault(const SkinKey *key) override;
    bool DeleteContent(const SkinKey *key) override;
    bool ResetCaches() override;
    bool FillTypeCaches() override;
    bool FindBinByName(const char *name, uint32_t iid, void **out) override;
    bool FillNames(void *sim, void *description) override;
    void ReloadOutfits(void *family) override;
    bool HasFragments(uint32_t kind, int32_t a4, uint32_t a8, uint32_t a9, const SkinKey *keyA, const SkinKey *keyB,
                      uint32_t a7) override;
    int32_t QueryFragments(void *bin, CASItemVector *out, uint32_t kind, int32_t a4, const SkinKey *keyA,
                           const SkinKey *keyB, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                           uint32_t unused) override;
    bool LoadResource(const SkinKey *key, uint32_t iid, void **out) override;
    bool FilterFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t flags,
                         const SkinKey *keyA, const SkinKey *keyB, uint32_t type) override;
    bool GetCosmetics(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles, const SkinKey *keyB,
                      const SkinKey *keyA, const SkinKey *keyC, uint32_t parts, uint32_t flags) override;
    bool GetArchetypes(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5) override;
    bool GetModifiers(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5) override;
    bool GetSkinTones(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) override;
    bool GetBodyOptions(void *bin, CASItemVector *out, uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6) override;
    bool GetSkinFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                          const SkinKey *keyB, uint32_t styles, uint32_t categories, uint32_t parts, uint32_t allowedFlags,
                          const SkinKey *keyC) override;
    void *FindSkinPart(uint32_t parts, void *part, uint32_t ages, uint32_t genders, const SkinKey *keyA, const SkinKey *keyB,
                       uint32_t strict) override;
    bool ApplyParts(void *target, const SkinKey *key, uint32_t part) override;
    void *FindMeshOverlay(uint32_t parts, void *overlay, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                          const SkinKey *keyB) override;
    bool ApplyMeshOverlay(void *sim, const SkinKey *key, uint32_t parts, uint32_t excludeId) override;
    bool ShowFace(void *sim, uint32_t show) override;
    bool ExportFace(const char *path, void *outfit, uint32_t ages, uint32_t genders) override;
    bool FindFaceOverlay(void *sim, uint32_t flags) override;
    void *PickRandomOutfit(uint32_t definitionId, uint32_t seed, uint32_t ages, uint32_t genders) override;

    // 0x5008e0 (__cdecl): the settings' "allowCustomContent" byte (1 without a settings service or the setting). Hooked:
    // game code (the forwarded slots) calls it.
    static uint8_t __cdecl AllowCustomContent();

    // ---- the gathers (non-slot members, `this` the +0 face) ----
    // 0x509b90: the fragments of a type the filter accepts, from the type cache (filled first when the type is missing),
    // or (cache off) from the catalog (GetAllFragments) over the type's bins. Whether any. Hooked (the filter slots call it).
    bool GatherByType(CASItemVector *out, uint32_t type, cITSFragEntryFilter *filter);
    // 0x50a1d0: the fragments of one bin the filter (each once without one) accepts (the catalog's GetBinFragments). Hooked.
    bool GatherFromBin(CASItemVector *out, cITSBinInfo *bin, cITSFragEntryFilter *filter);
    // 0x50bc00: the type cache's entry for a type, from the catalog's GetAllFragments (each fragment once). Hooked (0x503e20).
    void FillTypeCache(uint32_t type);
    // 0x506c80: the item for a fragment of a type: the resource its key names in the type's place (two tries for type 8;
    // type 0x20000 by the key's own type), then the fragment and whether it is of the base game.
    bool GatherItem(uint32_t type, cITSSimFragment *fragment, CASItem *item);
    // 0x502c00: the resource a key names, loaded into the item's place for the key's type. Hooked (0x503e20).
    bool LoadByKeyType(const SkinKey *key, CASItem *item);

    // ---- CAS mode (DoMessage's; lane JS) ----
    // 0x50b960 (424 B): in CAS mode; the settings' "freeWill" saved (its raw byte) and, when set, turned off; the app
    // options' 0x21 saved and given bits 6; the display settings' "ObjectDetail" / "Reflection" saved and set to 3 / 1.
    void EnterCASMode();
    // 0x50b830 (293 B): out of CAS mode; "freeWill" back on when it was, option 0x21 and the display settings restored.
    void LeaveCASMode();

    // ---- the job steppers (CreateSim / CreateChild / OnTick / RunOutfitJob; lane JT) ----
    // 0x5083b0 (2081 B, ret 4): one step of a queued new Sim (states 0..7): its outfit made and set up, the neighbour's
    // attributes and personality, the look (the extras merged in), its genes, its names. True while steps are left; state
    // 7 marks the job done and answers false (as does no app).
    bool StepNewSimJob(NewSimJob *job);
    // 0x507600 (3440 B, ret 4; lane JU): one step of a queued child of two parents (states 0..6): the parents' face data
    // queued for loading, the child's attributes and its outfit, its genes bred and shown, what the outfit misses drawn,
    // its name from the string tables and the parents' last name. True while steps are left; state 6 marks the job done
    // and answers false.
    bool StepChildJob(ChildJob *job);
    // 0x508c60 (3752 B, ret 4; lane JV): one step of a queued outfit job (states 0..7): the outfit and its look given to the
    // body part system, the character's file cleared of stale skins and (kSaveFaceSkins) given new ones; those skins put
    // on in each category; the outfit saved; the Sim's thumbnail made anew; the file flushed (the result); the save-game
    // info told. True while steps are left; state 7 answers false (as does state 0, with the result false, for a character
    // that cannot be placed).
    bool StepOutfitJob(OutfitJob *job);

    // 0x503e20 (ret 0x10; only ApplySpecialOutfit calls it): adds the items of a special-outfit bin that the Sim of the
    // outfit can wear (cTSSpecialOutfitFragFilter; the skin tone's low byte: whether it has to fit too), from the type cache
    // or the bin catalog. False when the key names no such bin.
    bool SpecialOutfitItems(const SkinKey *binKey, cITSSimOutfitData *outfit, uint32_t matchSkinTone, CASItemVector *out);
    cIGZMessageTarget2 *MessageTarget() { return this; }
    cITSCASSystem *Face() { return this; }

private:
    // An outfit job for the neighbour's character worked to the end at once; its outcome.
    bool RunOutfitNow(cITSNeighbor *neighbor, uint32_t kind, bool askCharacter);
    // What the filter accepts of the bin, or of the type without one. Whether any.
    bool GatherWith(void *bin, CASItemVector *out, uint32_t type, cITSFragEntryFilter &filter);

public:
    // +0x00 .. +0x1b: cRZSystemService; +0x1c, +0x20: the faces' vtables
    bool mCachesFilled;            // 0x24 FillTypeCaches ran (cleared by ResetCaches)
    bool mCacheTypes;              // 0x25 the type cache is used (true)
    uint8_t mPadding26[2];    // 0x26 padding
    uint32_t mEditedSimId;         // 0x28 the edited family's id (-1 when none)
    QueryCache mQueries;           // 0x2c kind -> the skin-fragment queries answered (QueryFragments)
    TypeCache mTypes;              // 0x4c type -> the fragments gathered (0x509b90)
    NamedKeys mNamedKeysA;         // 0x6c
    NamedKeys mNamedKeysB;         // 0x8c
    cRZAutoRefCount<cITSFamily> mEditedFamily; // 0xac the family being edited (SetEditedSim)
    std::list<uint32_t> mEditedMembers; // 0xb0 the GUIDs of its members
    cRZRandom mRandom;             // 0xb8 seeded from the clock (constructor, Init)
    uint8_t mUnusedC4[0xc];  // 0xc4 unused: never written nor read
    MessageIdSet mMessageIds; // 0xd0 0xd9, 0xda, 0xdb, 0xb5, 0x91a4f0d0 (Init registers each)
    FlagCache mNotDefault;         // 0xd8 resource group -> IsNotDefault's answer
    std::list<NewSimJob> mNewSims; // 0xf8
    std::list<ChildJob> mChildren; // 0x100
    std::list<OutfitJob> mOutfitJobs; // 0x108
    FlagCache mResults;            // 0x110 sim id -> its finished job's outcome (GetResult)
    uint32_t mObjectDetail;        // 0x130 the "ObjectDetail" setting CAS mode saved (3)
    uint32_t mReflection;          // 0x134 the "Reflection" setting (0)
    uint8_t mFreeWill;             // 0x138 the "freeWill" setting's raw byte before CAS mode (1)
    bool mInCASMode;               // 0x139
    uint16_t mSavedOption21;       // 0x13a the app's option 0x21 before CAS mode
    uint32_t mUnused13C;     // 0x13c unused: never written nor read
};

static_assert(sizeof(cTSCASSystem) == cTSCASSystem::kSize, "cTSCASSystem size");
static_assert(offsetof(cTSCASSystem, mCachesFilled) == 0x24, "mCachesFilled");
static_assert(offsetof(cTSCASSystem, mEditedSimId) == 0x28, "mEditedSimId");
static_assert(offsetof(cTSCASSystem, mQueries) == 0x2c, "mQueries");
static_assert(offsetof(cTSCASSystem, mTypes) == 0x4c, "mTypes");
static_assert(offsetof(cTSCASSystem, mNamedKeysA) == 0x6c, "mNamedKeysA");
static_assert(offsetof(cTSCASSystem, mNamedKeysB) == 0x8c, "mNamedKeysB");
static_assert(offsetof(cTSCASSystem, mEditedFamily) == 0xac, "mEditedFamily");
static_assert(offsetof(cTSCASSystem, mEditedMembers) == 0xb0, "mEditedMembers");
static_assert(offsetof(cTSCASSystem, mRandom) == 0xb8, "mRandom");
static_assert(offsetof(cTSCASSystem, mMessageIds) == 0xd0, "mMessageIds");
static_assert(offsetof(cTSCASSystem, mNotDefault) == 0xd8, "mNotDefault");
static_assert(offsetof(cTSCASSystem, mNewSims) == 0xf8, "mNewSims");
static_assert(offsetof(cTSCASSystem, mChildren) == 0x100, "mChildren");
static_assert(offsetof(cTSCASSystem, mOutfitJobs) == 0x108, "mOutfitJobs");
static_assert(offsetof(cTSCASSystem, mResults) == 0x110, "mResults");
static_assert(offsetof(cTSCASSystem, mObjectDetail) == 0x130, "mObjectDetail");
static_assert(offsetof(cTSCASSystem, mFreeWill) == 0x138, "mFreeWill");
static_assert(offsetof(cTSCASSystem, mSavedOption21) == 0x13a, "mSavedOption21");

// 0x501f80 (__cdecl; hooked): the first shape of a model whose mesh has a subset `name` (without case), handed out counted
// with that mesh; both null when none.
void __cdecl FindNamedPart(nGZSceneGraph::cIShapeRefNode *model, const char *name, nGZSceneGraph::cIShape **shape,
                           nGZSceneGraph::cIGeometryNode **mesh);

// 0x502120 (__cdecl; only FixOutfitParts calls it): the skins an outfit has for a part in a category kept when all are
// available and fit the outfit's ages and genders, the part and the category: false. Else (none, or a misfit) one the skin
// catalog finds for the outfit (cTSOutfitMatchSkinFilter; a random one when `pickOne`'s low byte is set, else the first to
// wear by default) put in their place; whether one was.
bool __cdecl FixOutfitPart(cITSSimOutfitData *outfit, uint32_t part, uint32_t category, uint32_t pickOne);

class cITSSkinEntryBase;

// Stack filter matching cITSSkinEntryBase::GetFamily() (slot 17) against a target hair colour key.
// Original vtable 0xe87d14 (5 slots; only constructed inside HairColorKey 0xb5cce0).
class cHairColorFilter : public cIGZUnknown {
public:
    explicit cHairColorFilter(const SkinKey &family) : mFamily(family) {}

    bool QueryInterface(uint32_t /*iid*/, void ** /*out*/) override { return false; } // 0x1474b0 (folded)
    uint32_t AddRef() override { return 1; }                                           // 0x15e510 (folded)
    uint32_t Release() override { return 1; }                                          // 0x15e510 (folded)
    virtual bool Accept(cITSSkinEntryBase *entry);                                     // 0xb5b800 (in effect via 0xb5cce0)
    virtual bool AcceptsType(uint32_t /*type*/) { return true; }                       // 0x148260 (folded)

    SkinKey mFamily; // +0x04
};
static_assert(sizeof(cHairColorFilter) == 0x14 && offsetof(cHairColorFilter, mFamily) == 4,
              "cHairColorFilter layout");

// 0xb5cce0 (__cdecl): resolves the hair colour key for `key` (fixed GUID for age bit 0x10; otherwise queries the skin
// catalog's FindType3Matching with a cHairColorFilter and returns the first match's GetProxy() key, or *key when none).
// `genders` is unused.
__declspec(noinline) SkinKey *__cdecl HairColorKey(SkinKey *out, uint32_t ages, uint32_t genders, const SkinKey *key);

// The hooks' entry points: the constructor (placement new of ours) for the creator's call; the creator itself is hooked
// directly (Create).
struct cTSCASSystemAdapters {
    static cTSCASSystem *__fastcall Construct(void *memory, void *edx); // 0x4ff850
    // 0x502dc0 (the body behind slot 24's thunk): also called directly by 0x502c00 and 0x506c80 (game code), `this` the
    // system's +0 face.
    static bool __fastcall LoadResource(cTSCASSystem *self, void *edx, const SkinKey *key, uint32_t iid, void **out);
    static bool __fastcall GatherByType(cTSCASSystem *self, void *edx, CASItemVector *out, uint32_t type,
                                        cITSFragEntryFilter *filter);                                   // 0x509b90
    static bool __fastcall GatherFromBin(cTSCASSystem *self, void *edx, CASItemVector *out, cIGZUnknown *bin,
                                         cITSFragEntryFilter *filter);                                  // 0x50a1d0
    static void __fastcall FillTypeCache(cTSCASSystem *self, void *edx, uint32_t type);               // 0x50bc00
    static bool __fastcall LoadByKeyType(cTSCASSystem *self, void *edx, const SkinKey *key, CASItem *item); // 0x502c00
};

} // namespace nTSCASCore
