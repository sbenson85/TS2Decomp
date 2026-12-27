#pragma once
// The thumbnail factories that draw objects, deck foundations, neighbourhood decorations and the photo booth's strip, and
// the context the thumbnail service hands every factory. RVAs are 1.18.0.187.
//
//   cTSUIThumbnailFactoryDeckFoundation  one tile of a deck, foundation or pool (cTSUIThumbnailFactoryDeckFoundation.cpp)
//   cTSUIThumbnailFactoryObject          an object of the lot, or a catalogue object by its model's name
//   cTSUIThumbnailFactoryCANHObjects     a neighbourhood decoration (both in cTSUIThumbnailFactoryObject.cpp)
//   cTSUIThumbnailFactoryPhotoBooth      two sims posing in a photo booth, four pictures in one
//   cTSUIThumbnailFactoryContext         what to draw besides the key (cTSUIThumbnailFactoryObject.cpp)
//
// The COM director makes each through its Create (src/rz/COMDirectorData.cpp has the class ids).
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h" // cRigidTransform
#include "ts/cTSCustomContentSupportProducts.h" // cIContentProduct
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSObject;
class cITSPerson;

namespace nGZSceneGraph {
class cIShapeRefNode;
} // namespace nGZSceneGraph

class cTSUIThumbnailFactoryDeckFoundation : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kVTable = 0xdf48a4;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf4934; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0xac43cc57;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x735575: the director's factory

    // What the picture of a deck foundation needs of its product.
    enum Shape : uint32_t { kSquare = 0, kDiagonal = 1 };
    enum Kind : uint32_t { kFoundation = 1, kPool = 3 };

    cTSUIThumbnailFactoryDeckFoundation();                    // 0x735525
    ~cTSUIThumbnailFactoryDeckFoundation() noexcept override; // 0x735544; slot 7 the deleting destructor 0x735556

    // Slot 12 (0x7357b9): `instance` is the product's id in the catalogue.
    bool AddSubject(uint32_t instance, uint32_t resource) override;

    // 0x7355b8 (__cdecl): the materials of the walls (left alone when there are none) and of the floor, the name of the
    // model that stands under or on the tile (left empty without one), and the product's shape, kind and whether it has
    // walls. False when the product or something it names is not in the catalogue; what was filled in by then stays.
    static bool __cdecl GetDeckInfo(uint32_t productId, cRZString *wallMaterial, cRZString *floorMaterial,
                                    cRZString *modelName, uint32_t *shape, uint32_t *kind, bool *hasWalls);
};
static_assert(sizeof(cTSUIThumbnailFactoryDeckFoundation) == 0x70, "cTSUIThumbnailFactoryDeckFoundation: 0x70 bytes");

class cTSUIThumbnailFactoryObject : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kVTable = 0xdf42fc;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf438c; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0x4c2a20a3;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x7324e6: the director's factory

    cTSUIThumbnailFactoryObject();                    // 0x73230c
    ~cTSUIThumbnailFactoryObject() noexcept override; // 0x7323a2; slot 7 the deleting destructor 0x7323e5

    // Slot 12 (0x7326f2): the context's lot object, borrowed from the lot's scene while the picture is taken, or else the
    // model the context names. The key is not used.
    bool AddSubject(uint32_t instance, uint32_t resource) override;
    // Slot 13 (0x732588): a borrowed object's model goes back where it was.
    void RemoveSubject(uint32_t instance, uint32_t resource) override;

    // 0x73252c (__cdecl): the object, or one in its slots, has attribute 0x47 at 4: it is drawn by the "ShapeColor"
    // shaders, which want a light of their own.
    static bool __cdecl NeedsShapeColorLight(cITSObject *shown);
    void AddShapeColorLight(); // 0x732407: that light, in the scene

private:
    bool ShowLotObject();
    bool ShowNamedModel(cRZString &name);

    bool mBorrowed = false;                                             // +0x70: mModel is a lot object's model
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mOldParent;   // +0x74: where it was, null when out of the scene
    nGZSceneGraph::cRigidTransform mOldTransform = {{0, 0, 0, 0, 0, 0, 1.0f}};     // +0x78
    bool mRootTurned = false;                                           // +0x94: its "root_rot" node was set straight
    nGZSceneGraph::cRigidTransform mOldRootTransform = {{0, 0, 0, 0, 0, 0, 1.0f}}; // +0x98: that node's before
};
static_assert(sizeof(cTSUIThumbnailFactoryObject) == 0xb4, "cTSUIThumbnailFactoryObject: 0xb4 bytes");

class cTSUIThumbnailFactoryCANHObjects : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kVTable = 0xdf54ac;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf553c; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0xad533a3c;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x73ab9e: the director's factory

    cTSUIThumbnailFactoryCANHObjects();                    // 0x73ab4e
    ~cTSUIThumbnailFactoryCANHObjects() noexcept override; // 0x73ab6d; slot 7 the deleting destructor 0x73ab7f

    // Slot 12 (0x73abe1): `instance` is the decoration's GUID in the catalogue.
    bool AddSubject(uint32_t instance, uint32_t resource) override;
};
static_assert(sizeof(cTSUIThumbnailFactoryCANHObjects) == 0x70, "cTSUIThumbnailFactoryCANHObjects: 0x70 bytes");

// Draws only with properties ("type", "simA", "simB", "successCase"): four poses of the two sims in one picture of twice
// the width and height.
class cTSUIThumbnailFactoryPhotoBooth : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kVTable = 0xdf5664;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf5704; // and its cITSUIThumbnailFactory face's
    static constexpr uint32_t kClassId = 0x6f84a1b4;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create(); // 0x73be32: the director's factory

    // A sim in the booth: its model, copied from its outfit, and the queue that animates it.
    struct cPoser {
        cPoser(cITSPerson *person, nGZSceneGraph::cITransformNode *transform, nGZSceneGraph::cICompositionTreeNode *model,
               nGZSceneDBAnim::cIChoreoQueue *queue, uint32_t number); // 0x73b13a
        cPoser(const cPoser &) = default;
        cPoser &operator=(const cPoser &) = delete;
        ~cPoser(); // 0x73b243

        cRZAutoRefCount<nGZSceneGraph::cITransformNode> mTransform;   // +0x00: the model's parent, moved to the spot
        cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mModel; // +0x04
        cRZAutoRefCount<nGZSceneDBAnim::cIChoreoQueue> mQueue;        // +0x08
        cRZAutoRefCount<cITSPerson> mPerson;                          // +0x0c
        uint32_t mNumber;                                             // +0x10: from 1; the spot it stands on
        cRZString mAnimation;                                         // +0x14: the pose's name (ChoosePose)
    };

    enum Mood : uint32_t { kNormal = 0, kRomantic = 1, kGoofy = 2, kMoodCount = 3 };
    static constexpr uint32_t kPoseCount = 4; // pictures taken, and poses there are

    cTSUIThumbnailFactoryPhotoBooth();                    // 0x73b1ba
    ~cTSUIThumbnailFactoryPhotoBooth() noexcept override; // 0x73b2bc; slot 7 the deleting destructor 0x73b320

    // Slot 12 (0x73c0cc): the posers take the pose of picture `instance` (0..3).
    bool AddSubject(uint32_t instance, uint32_t resource) override;

    virtual bool ClearPosers();                         // slot 35 (0x73b7b2): and the ids they came from; true
    virtual bool AddPoser(cITSPerson *person);          // slot 36 (0x73b342): a copy of the sim in the scene
    virtual void PlacePoser(cPoser *poser);             // slot 37 (0x73be78): on its spot, its pose's animation started
    virtual void ChoosePose(cPoser *poser, int32_t pose); // slot 38 (0x73bd70): the name of its animation for `pose`

    // ---- cITSUIThumbnailFactory (+0x10) ----
    bool Shutdown() override;                                          // slot 5 (0x73c127)
    bool RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                              uint32_t iid, void **out) override;      // slot 8 (0x73b7d4)
    bool Render(uint32_t instance, uint32_t resource, uint32_t iid, void **out) override; // slot 9: false (folded 0x147110)

private:
    void LoadRoom();
    void SetUpBooth(cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> &holder);
    void PickPoses();
    bool TakePictures(uint32_t iid, void **out);

    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> mRoom; // +0x70: the booth's model, kept between pictures
    // The next three are not set by the constructor: RenderWithProperties writes them before anything reads them.
    // +0x74, the "successCase" property: stored by slot 8 (0x73b7d4) and read by nothing in the class.
    uint8_t mSuccessCase;
    uint32_t mMood;                 // +0x78: Mood, the "type" property
    int32_t mPoserCount;            // +0x7c
    std::vector<uint32_t> mPersonIds; // +0x80: the object ids of "simA" and "simB"
    std::vector<cPoser> mPosers;    // +0x8c
    std::vector<int32_t> mPoses;    // +0x98: the pose of each picture, 1..4 in a random order
};
static_assert(sizeof(cTSUIThumbnailFactoryPhotoBooth::cPoser) == 0x34, "cPoser: 0x34 bytes");
static_assert(sizeof(cTSUIThumbnailFactoryPhotoBooth) == 0xa4, "cTSUIThumbnailFactoryPhotoBooth: 0xa4 bytes");

// 0x3a9bd0 (__cdecl): dresses `model` in the skins of `source` (a sim's scene object) that show the outfit parts
// `parts` (OutfitPart bits). Nothing when it has none of them.
__declspec(noinline) void __cdecl CopyOutfitSkins(nGZSceneGraph::cIObjectGraphNode *source,
                                                  nGZSceneGraph::cICompositionTreeNode *model, uint32_t parts);

class cTSUIThumbnailFactoryContext : public cRZUnknown, public cITSUIThumbnailFactoryContext {
public:
    static constexpr uint32_t kVTable = 0xdf57dc;        // the game's
    static constexpr uint32_t kContextVTable = 0xdf57f8; // and its cITSUIThumbnailFactoryContext face's
    static const void *OwnVTable();
    static const void *OwnContextVTable();
    static cITSUIThumbnailFactoryContext *__cdecl Create(); // 0x73c3c7: the director's factory

    cTSUIThumbnailFactoryContext();                    // 0x73c263
    ~cTSUIThumbnailFactoryContext() noexcept override; // 0x73c2c4; slot 3 the deleting destructor 0x73c339

    // ---- cIGZUnknown (both faces; the second's are thunks) ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (0x73c427)
    uint32_t AddRef() override;
    uint32_t Release() override;

    // ---- cITSUIThumbnailFactoryContext (+8); the slots without an RVA are folded bodies ----
    uint32_t GetMaterialCount() override;
    cITSModelMaterialEntry *GetMaterialAt(uint32_t index) override; // slot 4 (0x73c40a): null past the end
    void AddMaterial(cITSModelMaterialEntry *material) override;    // slot 5 (0x73c358): counted; null is ignored
    void ClearMaterials() override;
    void SetModelName(const cIGZString *name) override;             // slot 7 (0x73c47d)
    const cIGZString *GetModelName() override;
    void SetModelGroup(uint32_t group) override;
    uint32_t GetModelGroup() override;
    void SetSelector(cITSObjectSelector *selector) override;
    cITSObjectSelector *GetSelector() override;
    void SetProduct(cIProductMaterial *product) override;
    cIProductMaterial *GetProduct() override;
    void SetScene(cIGZUnknown *scene) override; // the lot object to draw, a cITSObject
    cIGZUnknown *GetScene() override;
    void SetSize(uint32_t width, uint32_t height) override;         // slot 17 (0x73c48d)
    void ResetSize() override;                                      // slot 18 (0x73c46c)
    uint32_t GetWidth() override;
    uint32_t GetHeight() override;

private:
    std::vector<cRZAutoRefCount<cITSModelMaterialEntry>> mMaterials; // +0x0c
    cRZString mModelName;                                            // +0x18
    uint32_t mModelGroup = 0xffffffff;                               // +0x38
    cRZAutoRefCount<cITSObjectSelector> mSelector;                   // +0x3c
    cRZAutoRefCount<cIContentProduct> mProduct;                      // +0x40
    cRZAutoRefCount<cIGZUnknown> mScene;                             // +0x44
    uint32_t mWidth = 0;                                             // +0x48: 0: the factory's own size
    uint32_t mHeight = 0;                                            // +0x4c
};
static_assert(sizeof(cTSUIThumbnailFactoryContext) == 0x50, "cTSUIThumbnailFactoryContext: 0x50 bytes");
