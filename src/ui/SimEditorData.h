#pragma once
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPerson.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cILocomotable.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSSimDNA.h"
#include "ui/cITSUISimEditor.h" // SimOverlayKeys

#include <cstddef>
#include <cstdint>
#include <map>

// The model of a person in the scene (class 0xfa1c39f7, asked for as 0x1a34f3f4), which wears an outfit. Like the views of
// this face in sg/cObjectMessages.cpp and sg/cObjectModelTree.cpp it derives virtually from cILocomotable: it is counted
// through the object aggregate (the first virtual base, 0x210cfc) and is a scene node as a cIObject (the second, 0x75424c).
class cISimEditorPersonModel : public virtual nTSSG::cILocomotable {
public:
    using cIEdithObjectAggregate::AddRef;
    using cIEdithObjectAggregate::Release;
    nGZSceneGraph::cICompositionTreeNode *Node() { return static_cast<nTSSG::cIObject *>(this); }

    // Slots 0 to 7 (WearOverrideHair, ClearOverrideHair, UpdateFitness, ToggleFaceOverlay, SaveOutfit, DropKeptSkins,
    // PrepareForAge, PreloadOutfit) are not called here: 0x7541a0 to 0x7542a2 calls slot 8 alone.
    virtual void UnidentifiedSlot0() = 0;
    virtual void UnidentifiedSlot1() = 0;
    virtual void UnidentifiedSlot2() = 0;
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void ApplyAgeAndOutfit(int32_t outfitKind, uint32_t hasPacked, uint32_t outfitPacked, uint32_t parts,
                                   uint32_t flag) = 0; // slot 8
};

// The Sim a sim editor works on: the neighbour it is, the person that stands for it on the lot, its genes, and the outfit
// being edited, with what is worn over that outfit's own clothes in each category. 0x2d8 bytes; RVAs are 1.18.0.187.
struct SimEditorData {
    using Key = cGZPersistResourceKey;
    using Outfit = nTSCASCore::cITSSimOutfitData;
    using HairKeys = std::map<uint32_t, Key>;                  // by category index
    using CategoryOverlays = std::map<uint32_t, SimOverlayKeys>; // by category index

    static constexpr uint32_t kAgeCount = 8;
    static constexpr uint32_t kGenderCount = 2;
    // SetHairKey's genders: outfit gender bits, or the Sim's own.
    static constexpr uint32_t kHairOfGender1 = 1;
    static constexpr uint32_t kHairOfGender0 = 2;
    static constexpr uint32_t kHairOfOwnGender = 3;

    SimEditorData();  // 0x752e8a
    ~SimEditorData(); // 0x5de0f1
    SimEditorData(const SimEditorData &) = default;       // 0x5ddad8
    SimEditorData &operator=(const SimEditorData &) = delete;
    // 0x5de4db: takes the hair and overlay keys from `other` and copies the rest (the text class has no move).
    SimEditorData &operator=(SimEditorData &&other);

    // 0x753142: forgets the Sim. The categories keep their entries, with zero keys; the active category stays.
    void Clear();
    // 0x754b50: the Sim becomes the neighbour with this id; nothing when there is none.
    void SetNeighborById(int32_t neighborId);
    // 0x754ba9: the Sim becomes this neighbour, with its person, genes and stored outfit. Nothing without person data.
    void SetNeighbor(cITSNeighbor *neighbor);

    // Each changes the outfit and the neighbour with it, and answers whether anything was different.
    bool SetAge(uint32_t age);         // 0x75454d
    bool SetGender(uint32_t gender);   // 0x754cec: the genes for the face are drawn again
    bool SetSpecies(uint32_t species); // 0x75556d

    void SetHairKey(uint32_t category, const Key *key, uint32_t genders); // 0x754db9: `genders`: kHairOf...
    void SetOverlayKey(uint32_t category, uint32_t layer, Key key); // 0x754e88

    // What was set, or a zero key / no overlays. kEveryCategoryIndex stands for the first category here.
    const Key *HairKey(uint32_t category);                                      // 0x753e84
    const Key *HairKey(uint32_t category, uint32_t gender) const;               // 0x753e96
    const SimOverlayKeys *OverlayKeys(uint32_t category);                       // 0x753ee7
    const SimOverlayKeys *OverlayKeys(uint32_t category, uint32_t gender) const; // 0x753ef9

    // 0x753f40: the outfit a pet wears at an age (code) and gender, made on demand. Null for a code out of range.
    Outfit *OutfitFor(uint32_t age, uint32_t gender, bool create);

    // 0x753fbb: the same outfit when it has been made, or null.
    Outfit *MadeOutfit(uint32_t age, uint32_t gender);

    // 0x7540fe: the outfit's species code; false, with `out` left alone, without an outfit.
    bool GetSpecies(uint32_t *out);

    // 0x754a7c: the first name, trimmed; the character file's name and catalog name follow it.
    void SetFirstName(const char *name);
    // 0x754f7d: the last name, trimmed.
    void SetLastName(const char *name);

    // 0x7534a5: becomes what `source` is, with outfits and genes of its own. `storeInNeighbor`: the neighbour gets the
    // person data that was copied, too.
    void CopyStateFrom(const SimEditorData &source, bool storeInNeighbor);

    // 0x754196: has the CAS system store the Sim's look (`kind`: RunOutfitJob's) and loads the outfit again. `dress`:
    // the Sim on the lot is dressed in it. False without an outfit or when the CAS system could not.
    bool StoreOutfit(bool dress, uint32_t kind);

    cRZString mDescription;                          // +0x00: the text about the Sim, as typed (0x5e7830)
    cRZAutoRefCount<ifaces::cITSPerson> mPerson;     // +0x20: on the running lot
    cRZAutoRefCount<cISimEditorPersonModel> mModel;  // +0x24
    cRZAutoRefCount<cITSNeighbor> mNeighbor;         // +0x28
    cRZAutoRefCount<nTSGenetics::cITSSimDNA> mDNA;   // +0x2c
    cRZAutoRefCount<Outfit> mOutfit;                 // +0x30
    uint16_t mPersonData[cTSNeighbor::kAttributeCount] = {}; // +0x34: only cleared here
    uint32_t mPersonDataId = 0;                      // +0x204; in an undo step, the step's edit number (0x5e4e43)
    int32_t mChanges = 0;                            // +0x208: in an undo step, what the edit changed (SimEditorChange)
    CategoryOverlays mOverlayKeys[kGenderCount];     // +0x20c
    SimOverlayKeys mNoOverlays;                      // +0x21c: always empty
    Key mNoKey{};                                    // +0x224
    HairKeys mHairKeys[kGenderCount];                // +0x234
    uint32_t mSimId = 0;                             // +0x244: the CAS system's; also the person data id
    uint32_t mAge = kEditorAdult;                    // +0x248
    uint32_t mGender = 0;                            // +0x24c
    cRZString mFirstName;                            // +0x250: typed into Create-a-Sim's name boxes (0x5e984c, 0x5e98d1)
    cRZString mLastName;                             // +0x270
    uint32_t mCategory = 1;                          // +0x290: a category index
    bool mAllCategories = false; // +0x294. DEVIATION(init): 0x752e8a leaves it unset
    cRZAutoRefCount<Outfit> mOutfits[kAgeCount][kGenderCount]; // +0x298

private:
    // The parts of CopyStateFrom.
    void CopyPersonData(const SimEditorData &source, bool storeInNeighbor);
    void CopyAgeOutfit(const SimEditorData &source, uint32_t age, uint32_t gender);
};
static_assert(sizeof(SimEditorData) == 0x2d8, "SimEditorData layout");
static_assert(offsetof(SimEditorData, mPerson) == 0x20 && offsetof(SimEditorData, mOutfit) == 0x30 &&
              offsetof(SimEditorData, mPersonData) == 0x34 && offsetof(SimEditorData, mPersonDataId) == 0x204 &&
              offsetof(SimEditorData, mOverlayKeys) == 0x20c && offsetof(SimEditorData, mNoKey) == 0x224 &&
              offsetof(SimEditorData, mHairKeys) == 0x234 && offsetof(SimEditorData, mSimId) == 0x244 &&
              offsetof(SimEditorData, mCategory) == 0x290 && offsetof(SimEditorData, mOutfits) == 0x298);

// The RVA hooks' entry points: the full editor, not ours yet, still calls the originals.
struct SimEditorDataAdapters {
    using Self = SimEditorData;
    using Key = cGZPersistResourceKey;
    static Self *__fastcall Construct(Self *self, void *);                                                  // 0x752e8a
    static void __fastcall Destroy(Self *self, void *);                                                     // 0x5de0f1
    static void __fastcall Clear(Self *self, void *);                                                       // 0x753142
    static void __fastcall SetNeighborById(Self *self, void *, int32_t neighborId);                         // 0x754b50
    static void __fastcall SetNeighbor(Self *self, void *, cITSNeighbor *neighbor);                         // 0x754ba9
    static bool __fastcall SetAge(Self *self, void *, uint32_t age);                                        // 0x75454d
    static bool __fastcall SetGender(Self *self, void *, uint32_t gender);                                  // 0x754cec
    static bool __fastcall SetSpecies(Self *self, void *, uint32_t species);                                // 0x75556d
    static void __fastcall SetHairKey(Self *self, void *, uint32_t category, const Key *key, uint32_t genders); // 0x754db9
    static void __fastcall SetOverlayKey(Self *self, void *, uint32_t category, uint32_t layer, Key key);   // 0x754e88
    static const Key *__fastcall HairKey(Self *self, void *, uint32_t category);                            // 0x753e84
    static const Key *__fastcall HairKeyOf(Self *self, void *, uint32_t category, uint32_t gender);         // 0x753e96
    static const SimOverlayKeys *__fastcall OverlayKeys(Self *self, void *, uint32_t category);             // 0x753ee7
    static const SimOverlayKeys *__fastcall OverlayKeysOf(Self *self, void *, uint32_t category, uint32_t gender); // 0x753ef9
    static SimEditorData::Outfit *__fastcall OutfitFor(Self *self, void *, uint32_t age, uint32_t gender,
                                                       uint32_t create);                                   // 0x753f40
    static bool __fastcall StoreOutfit(Self *self, void *, uint32_t dress, uint32_t kind);                  // 0x754196
    static Self *__fastcall CopyConstruct(Self *self, void *, const Self &other);                           // 0x5ddad8
    static Self *__fastcall MoveAssign(Self *self, void *, Self &other);                                    // 0x5de4db
    static SimEditorData::Outfit *__fastcall MadeOutfit(Self *self, void *, uint32_t age, uint32_t gender); // 0x753fbb
    static bool __fastcall GetSpecies(Self *self, void *, uint32_t *out);                                   // 0x7540fe
    static void __fastcall SetFirstName(Self *self, void *, const char *name);                              // 0x754a7c
    static void __fastcall SetLastName(Self *self, void *, const char *name);                               // 0x754f7d
    static void __fastcall CopyStateFrom(Self *self, void *, const Self &source, uint32_t storeInNeighbor); // 0x7534a5
};
