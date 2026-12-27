#pragma once
// cTSUIThumbnailService: the UI's thumbnail service. It renders, scales, caches and forgets the pictures of sims, families,
// objects, products and lots that the panels show. RVAs are 1.18.0.187.
//
// Where a picture comes from: every kind of picture has a resource type and a thumbnail factory registered for it (Init).
// A picture is asked for by its resource key; the service reads it from the database segment that has it, or lets the
// factory render it and writes it back. Pictures scaled for one control are kept in a small most-recently-used cache.
//
// The pictures are kept in packages: one per kind for the whole game (objects, build mode, design mode, CAS, neighbourhood
// decorations) and two per neighbourhood (its sims and its families). A package's group is not fixed, so the service looks
// up the groups as the game starts and as neighbourhoods come and go (DoMessage).
//
// Written by lanes 261222zm (the private helpers and slots 3..39: cTSUIThumbnailService.cpp) and 261222zv (the products:
// cTSUIThumbnailServiceProducts.cpp; lots, neighbourhoods and plain keys: cTSUIThumbnailServiceKeys.cpp; the packages:
// cTSUIThumbnailServicePackages.cpp).
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/MessageIdSet.h"
#include "rz/cRZString.h"
#include "ts/cITSDataContainer.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <unordered_map>

class cIGZPersistResourceFactory;
class cIGZString;
class cIProductMaterial;
class cITSBaseLotInfo;
class cITSModelMaterialEntry;
class cITSNeighborhoodInfo;
class cITSObject;
class cITSObjectSelector;
class cITSPerson;

namespace ui_image {

// 0x7422fc (__cdecl): a new buffer of `source`'s size and format with its pixels, asked for `iid`.
bool __cdecl CopyBuffer(cIGZBuffer *source, uint32_t iid, void **out);

// 0x74206a (__cdecl): `source` resampled to a square of the longer of `width` and `height`, then cropped evenly on both
// sides of the shorter one, so the picture keeps its proportions.
bool __cdecl FitBuffer(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out);

} // namespace ui_image

// What the service tells a thumbnail factory before it asks for a picture (class 0x2c323bec, cTSUIThumbnailFactoryContext,
// game vtable 0xdf57f8, 21 slots). Everything set here stays set until it is replaced, so the service undoes it afterwards.
class cITSUIThumbnailFactoryContext : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x2c323bec;
    static constexpr uint32_t kIid = 0x2c323be7;

    virtual uint32_t GetMaterialCount() = 0;                             // 3
    virtual cITSModelMaterialEntry *GetMaterialAt(uint32_t index) = 0;   // 4 (0x73c40a)
    virtual void AddMaterial(cITSModelMaterialEntry *material) = 0;      // 5
    virtual void ClearMaterials() = 0;                                   // 6
    virtual void SetModelName(const cIGZString *name) = 0;               // 7
    virtual const cIGZString *GetModelName() = 0;                        // 8
    virtual void SetModelGroup(uint32_t group) = 0;                      // 9
    virtual uint32_t GetModelGroup() = 0;                                // 10
    virtual void SetSelector(cITSObjectSelector *selector) = 0;          // 11: counted
    virtual cITSObjectSelector *GetSelector() = 0;                       // 12
    virtual void SetProduct(cIProductMaterial *product) = 0;             // 13: counted; the service's slots 40 and 41 set it
    virtual cIProductMaterial *GetProduct() = 0;                         // 14
    // The cITSObject being drawn, for the factories to show the lot's object itself (cTSUIThumbnailFactoryObject.cpp)
    // (+0x3c, counted). Only GetScaledSceneThumbnail (0x72a3d8) sets it, around a render with no key.
    virtual void SetScene(cIGZUnknown *scene) = 0;                       // 15
    virtual cIGZUnknown *GetScene() = 0;                                 // 16
    virtual void SetSize(uint32_t width, uint32_t height) = 0;           // 17: the size to render at
    virtual void ResetSize() = 0;                                        // 18: back to the default size
    virtual uint32_t GetWidth() = 0;                                     // 19
    virtual uint32_t GetHeight() = 0;                                    // 20
};

// Renders the pictures of one resource type (18 classes, registered by cTSUIThumbnailService::Init).
class cITSUIThumbnailFactory : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c279410;

    virtual cIGZPersistResourceFactory *GetResourceFactory() = 0;                  // 3: reads and writes the picture resource
    virtual bool Init() = 0;                                                       // 4
    virtual bool Shutdown() = 0;                                                   // 5
    virtual void SetContext(cITSUIThumbnailFactoryContext *context) = 0;           // 6
    virtual void ResolveKey(cGZPersistResourceKey *key) = 0;                       // 7: the key the picture is stored under
    // 8: false when this kind has nothing special to do with the flags and properties (Render is asked then)
    virtual bool RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                                      uint32_t iid, void **out) = 0;
    virtual bool Render(uint32_t instance, uint32_t resource, uint32_t iid, void **out) = 0; // 9
};

// The service's interface (iid 0xec278fb1, game vtable 0xdf3858, 64 slots). Every getter answers whether it made a picture
// and leaves the object asked for (`iid`, normally cIGZBuffer's) in `*out`. `useCache` keeps the scaled picture in the
// service's cache; `shrink` draws the picture at 70% in the middle of its frame first.
class cITSUIThumbnailService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec278fb1;

    // 3: forgets the cached pictures of a resource type, or all of them for 0.
    virtual bool ClearCache(uint32_t type) = 0;
    // 4 / 5: whether GetResourceThumbnail scales a picture smaller than its frame up, instead of centring it.
    // cTSUIPaintingService sets it around the pictures it asks for and restores it.
    virtual void SetEnlargesSmallPictures(bool on) = 0;
    virtual bool EnlargesSmallPictures() = 0;

    // Families: by family id in the current neighbourhood.
    virtual bool GetFittedFamilyThumbnail(uint32_t familyId, uint32_t width, uint32_t height, uint32_t iid,
                                          void **out) = 0;                                           // 6
    virtual bool GetFamilyThumbnail(uint32_t familyId, uint32_t iid, void **out) = 0;                // 7
    virtual bool RemoveFamilyThumbnail(uint32_t familyId) = 0;                                       // 8

    // Sims: by the person, the object selector, the sim's GUID or the neighbour id.
    virtual bool GetScaledPersonThumbnail(cITSPerson *person, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                          bool useCache, bool shrink) = 0;                           // 9
    virtual bool GetScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t iid,
                                            void **out, bool useCache, bool shrink) = 0;             // 10
    virtual bool GetScaledSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                       bool useCache, bool shrink) = 0;                              // 11
    virtual bool GetSimThumbnailWithProperties(uint32_t guid, uint32_t iid, void **out,
                                               cIGZUnknown *properties) = 0;                         // 12
    virtual bool GetPersonThumbnail(cITSPerson *person, uint32_t iid, void **out) = 0;               // 13
    virtual bool GetSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out) = 0;   // 14
    virtual bool GetSimThumbnail(uint32_t guid, uint32_t iid, void **out) = 0;                       // 15
    // The last argument is never read (0x72a388).
    virtual bool GetScaledNeighborThumbnail(int32_t neighborId, uint32_t width, uint32_t height, uint32_t iid,
                                            void **out, bool useCache, bool shrink) = 0;             // 16
    // A fresh picture (neither read from a file nor stored) of the sim with these properties.
    virtual bool GetRealtimeSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out, bool shrink,
                                         cIGZUnknown *properties) = 0;                               // 17
    virtual bool RemovePersonThumbnail(cITSPerson *person) = 0;                                      // 18
    virtual bool RemoveSelectorThumbnail(cITSObjectSelector *selector) = 0;                          // 19
    virtual bool RemoveSimThumbnail(uint32_t guid) = 0;                                              // 20

    // The shadow behind a sim's picture, moved right and down by the offsets.
    virtual bool GetScaledPersonShadow(cITSPerson *person, uint32_t width, uint32_t height, uint32_t offsetX,
                                       uint32_t offsetY, uint32_t iid, void **out, bool useCache, bool shrink) = 0;   // 21
    virtual bool GetScaledSelectorShadow(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t offsetX,
                                         uint32_t offsetY, uint32_t iid, void **out, bool useCache, bool shrink) = 0; // 22
    virtual bool GetScaledSimShadow(uint32_t guid, uint32_t width, uint32_t height, uint32_t offsetX, uint32_t offsetY,
                                    uint32_t iid, void **out, bool useCache, bool shrink) = 0;                        // 23
    virtual bool GetPersonShadow(cITSPerson *person, uint32_t iid, void **out) = 0;                  // 24
    virtual bool GetSelectorShadow(cITSObjectSelector *selector, uint32_t iid, void **out) = 0;      // 25
    virtual bool GetSimShadow(uint32_t guid, uint32_t iid, void **out) = 0;                          // 26

    // Objects: by the selector (and up to two recolours), or by the placed object. `state` is the object state to show,
    // 0 for the definition's default. The forms with `isPrebuilt` try the picture shipped with the object first and say
    // whether that is what they answered.
    virtual bool GetScaledMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                            cITSModelMaterialEntry *second, uint32_t width, uint32_t height,
                                            uint32_t iid, void **out, bool useCache, int32_t state) = 0;              // 27
    virtual bool GetMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                      cITSModelMaterialEntry *second, uint32_t iid, void **out) = 0; // 28
    virtual bool GetScaledCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t width,
                                           uint32_t height, uint32_t iid, void **out, bool useCache,
                                           int32_t state) = 0;                                       // 29
    virtual bool RenderScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                               uint32_t iid, void **out, bool useCache, int32_t state) = 0;           // 30
    virtual bool GetCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t iid, void **out,
                                     int32_t state) = 0;                                             // 31
    virtual bool RenderSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out, int32_t state) = 0;  // 32
    virtual bool GetScaledObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t width, uint32_t height,
                                          uint32_t iid, void **out, bool useCache, int32_t state) = 0;                // 33
    virtual bool RenderScaledObjectThumbnail(cITSObject *object, uint32_t width, uint32_t height, uint32_t iid,
                                             void **out, bool useCache, int32_t state) = 0;          // 34
    virtual bool GetObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t iid, void **out) = 0;              // 35
    virtual bool RenderObjectThumbnail(cITSObject *object, uint32_t iid, void **out) = 0;            // 36
    virtual bool GetScaledSceneThumbnail(cIGZUnknown *scene, uint32_t width, uint32_t height, uint32_t iid,
                                         void **out) = 0;                                            // 37
    // Always rendered anew, at twice the size asked for.
    virtual bool RenderScaledPreview(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                     cITSModelMaterialEntry *second, uint32_t width, uint32_t height, uint32_t iid,
                                     void **out) = 0;                                                // 38
    virtual bool RemoveObjectThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                       cITSModelMaterialEntry *second) = 0;                          // 39

    // Products of the catalogue: an object by its selector, the rest by the key or name their kind goes by. Some products
    // name a picture of their own instead (cIProductMaterial's slot 25).
    virtual bool GetScaledProductThumbnail(cIProductMaterial *product, uint32_t width, uint32_t height, uint32_t iid,
                                           void **out, bool useCache) = 0;                           // 40
    virtual bool GetProductThumbnail(cIProductMaterial *product, uint32_t iid, void **out) = 0;      // 41
    virtual bool RemoveProductThumbnail(cIProductMaterial *product) = 0;                             // 42

    // Lots: by the lot's group (its newest stored picture), or by the picture's own key. A lot with no picture shows the
    // one of an empty lot its size.
    virtual bool GetScaledLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t width, uint32_t height, uint32_t iid,
                                       void **out) = 0;                                              // 43
    virtual bool GetLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t iid, void **out) = 0; // 44
    virtual bool GetScaledLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t width,
                                     uint32_t height, uint32_t iid, void **out) = 0;                 // 45
    virtual bool GetLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t iid, void **out) = 0; // 46
    virtual bool StoreLotThumbnail(uint32_t group, cIGZBuffer *image, uint32_t format, uint32_t quality) = 0;         // 47
    // Writes a picture into the file that holds the key's group. `format` and `quality` are cIGZGimexFactory's.
    virtual bool StoreThumbnail(const cGZPersistResourceKey *key, cIGZBuffer *image, uint32_t format,
                                uint32_t quality) = 0;                                               // 48
    // The instance of a lot picture and back. DecodeLotPicture knows older instances too: 2 is one, any other instance is no
    // lot picture's.
    // UNKNOWN: what the parts (bits 8-15, 2-7, 0 and 1) stand for. EncodeLotPicture (0x726d2a) and DecodeLotPicture (0x725c48)
    // only pack them; cTSCustomContentSupport names the pictures it exports by the last three.
    virtual uint32_t EncodeLotPicture(uint32_t high, uint32_t number, bool first, bool second) = 0;     // 49
    virtual bool DecodeLotPicture(uint32_t instance, uint32_t *high, uint32_t *number, bool *first, bool *second) = 0;   // 50

    // Neighbourhoods: the image file beside the neighbourhood's own package.
    virtual bool GetScaledNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t width, uint32_t height, uint32_t iid,
                                                void **out) = 0;                                     // 51
    virtual bool GetNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t iid, void **out) = 0; // 52

    // Pictures of the default type and group, by their ids; and any picture by a key, whose missing type and group are the
    // default ones.
    virtual bool GetDefaultThumbnail(cIGZUnknown *properties, uint32_t instance, uint32_t resource, uint32_t iid,
                                     void **out) = 0;                                                // 53
    virtual bool GetThumbnailWithProperties(cIGZUnknown *properties, const cGZPersistResourceKey *key, uint32_t iid,
                                            void **out, bool renderAnew) = 0;                        // 54
    // The resource id is never read (0x72ac5a).
    virtual bool HasDefaultThumbnail(uint32_t instance, uint32_t resource) = 0;                      // 55
    virtual bool HasKeyThumbnail(const cGZPersistResourceKey *key) = 0;                              // 56
    virtual bool RemoveKeyThumbnail(const cGZPersistResourceKey *key) = 0;                           // 57
    virtual bool RemoveDefaultThumbnail(uint32_t instance, uint32_t resource) = 0;                   // 58
    // Any stored image resource. Never rendered.
    virtual bool GetResourceThumbnail(const cGZPersistResourceKey *key, uint32_t width, uint32_t height, uint32_t iid,
                                      void **out, bool useCache) = 0;                                // 59
    virtual bool GetKeyThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out) = 0;    // 60
    // The picture shipped in the object's own package, one per state.
    virtual bool GetScaledPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t iid,
                                            void **out, int32_t state, bool useCache) = 0;           // 61
    virtual bool GetPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out, int32_t state) = 0; // 62
    // Always rendered anew, from the properties alone.
    virtual bool GetCustomThumbnail(cIGZUnknown *properties, uint32_t iid, void **out) = 0;          // 63
};

// What a cached picture was made for.
struct cTSUIThumbnailCacheKey {
    bool operator==(const cTSUIThumbnailCacheKey &other) const; // 0x725830

    cGZPersistResourceKey mKey; // +0
    uint32_t mWidth;            // +0x10
    uint32_t mHeight;           // +0x14
    bool mShrink;               // +0x18
};
static_assert(sizeof(cTSUIThumbnailCacheKey) == 0x1c, "cTSUIThumbnailCacheKey layout");

struct cTSUIThumbnailCacheEntry {
    cTSUIThumbnailCacheKey mKey;
    cRZAutoRefCount<cIGZBuffer> mImage; // +0x1c
};
static_assert(sizeof(cTSUIThumbnailCacheEntry) == 0x20, "cTSUIThumbnailCacheEntry layout");

// The part of an object picture's key that tells the object, its recolours and its state apart.
struct cTSUIObjectThumbnailId {
    uint32_t mInstance; // CRC32 of the object group, the model and the recolours' subsets and names
    uint32_t mResource; // the group the object's resources come from
};

// Neighbourhood file prefixes to the group their pictures are stored under, without regard to case.
struct NeighborhoodPrefixLess {
    bool operator()(const cRZString &a, const cRZString &b) const; // 0x725865 (the image's std::map calls its own copy)
};
using NeighborhoodThumbnailGroups = std::map<cRZString, uint32_t, NeighborhoodPrefixLess>;

// Faces (RTTI order): +0 cTSUIService (game vtable 0xdf3838, 7 slots), +8 cITSUIThumbnailService (0xdf3858, 64),
// +0xc cIGZMessageTarget2 (0xdf395c, 4), +0x10 cITSDataContainer (0xdf3970, 6).
class cTSUIThumbnailService : public cTSUIService,
                              public cITSUIThumbnailService,
                              public cIGZMessageTarget2,
                              public cITSDataContainer {
public:
    // The game's vtables, by face (tests/vt_pairs.cpp relates ours to them).
    static constexpr uint32_t kVTable = 0xdf3838;
    static constexpr uint32_t kThumbnailVTable = 0xdf3858;
    static constexpr uint32_t kMessageVTable = 0xdf395c;
    static constexpr uint32_t kDataVTable = 0xdf3970;

    static constexpr uint32_t kDataContainerIid = 0x8db5bf48;
    static constexpr uint32_t kMaxCachedBytes = 2000000;

    // The picture types (Init registers a factory for each but kImageType, a stored image of any origin).
    static constexpr uint32_t kSimHeadType = 0x6c27daef;
    static constexpr uint32_t kSimShadowType = 0x4d4ee395;
    static constexpr uint32_t kFamilyType = 0x8c3ce95a;
    static constexpr uint32_t kObjectType = 0xac2950c1;
    static constexpr uint32_t kFenceType = 0xcc30cdf8;
    static constexpr uint32_t kFenceArchType = 0x2c30e040;
    static constexpr uint32_t kFloorPatternType = 0x8c311262;
    static constexpr uint32_t kWallPatternType = 0x8c31125e;
    static constexpr uint32_t kTerrainPaintType = 0xec3126c4;
    static constexpr uint32_t kDeckFoundationType = 0x2c43cbd4;
    static constexpr uint32_t kAwningType = 0xf03d464c;
    static constexpr uint32_t kModularStairsType = 0xcc44b5ec;
    static constexpr uint32_t kRoofType = 0x2c488bca;
    static constexpr uint32_t kRoofPatternType = 0xcc489e46;
    static constexpr uint32_t kFireplaceType = 0xcc48c51f;
    static constexpr uint32_t kNeighborhoodObjectType = 0x4d533edd;
    static constexpr uint32_t kCustomType = 0x4f84a091;
    static constexpr uint32_t kDefaultType = 0x0c7e9a76;
    static constexpr uint32_t kImageType = 0x856ddbac;

    cTSUIThumbnailService();                    // 0x7255c4
    ~cTSUIThumbnailService() noexcept override; // 0x725791; deleting slot 6, 0x725935

    // What the UI's class factory calls: a new service by its thumbnail interface, with no reference yet.
    static cITSUIThumbnailService *__cdecl Create(); // 0x72639e

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x72bb24
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Init() override;     // slot 3, 0x72ad5e
    bool Shutdown() override; // slot 4, 0x72c718

    // cIGZMessageTarget2: `message` is a cIGZMessage2. True for the messages the service listens to.
    bool DoMessage(void *message) override; // slot 3, 0x725cb2

    // cITSDataContainer: nothing to collect or export (both the folded `return false`). Import copies the family pictures
    // that come with an imported neighbourhood's families into the current neighbourhood's package.
    bool CollectReferenced(ifaces::cITSDataImportExportContext *) override { return false; }
    bool Export(ifaces::cITSDataImportExportContext *) override { return false; }
    bool Import(ifaces::cITSDataImportExportContext *context) override; // slot 5, 0x72bb88

    // cITSUIThumbnailService
    bool ClearCache(uint32_t type) override;                                                       // 3, 0x725a29
    void SetEnlargesSmallPictures(bool on) override { mEnlargesSmallPictures = on; }               // 4, folded 0x72c497
    bool EnlargesSmallPictures() override { return mEnlargesSmallPictures; }                       // 5, folded 0x7263e4
    bool GetFittedFamilyThumbnail(uint32_t familyId, uint32_t width, uint32_t height, uint32_t iid,
                                  void **out) override;                                            // 6, 0x7269d9
    bool GetFamilyThumbnail(uint32_t familyId, uint32_t iid, void **out) override;                 // 7, 0x726a3f
    bool RemoveFamilyThumbnail(uint32_t familyId) override;                                        // 8, 0x72af26
    bool GetScaledPersonThumbnail(cITSPerson *person, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                  bool useCache, bool shrink) override;                            // 9, 0x72a313
    bool GetScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t iid,
                                    void **out, bool useCache, bool shrink) override;              // 10, 0x72a258
    bool GetScaledSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out, bool useCache,
                               bool shrink) override;                                              // 11, 0x729f2e
    bool GetSimThumbnailWithProperties(uint32_t guid, uint32_t iid, void **out,
                                       cIGZUnknown *properties) override;                          // 12, 0x72a1db
    bool GetPersonThumbnail(cITSPerson *person, uint32_t iid, void **out) override;                // 13, 0x72a354
    bool GetSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out) override;    // 14, 0x72a2c4
    bool GetSimThumbnail(uint32_t guid, uint32_t iid, void **out) override;                        // 15, 0x72a160
    bool GetScaledNeighborThumbnail(int32_t neighborId, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                    bool useCache, bool shrink) override;                          // 16, 0x72a388
    bool GetRealtimeSimThumbnail(uint32_t guid, uint32_t width, uint32_t height, uint32_t iid, void **out, bool shrink,
                                 cIGZUnknown *properties) override;                                // 17, 0x72979e
    bool RemovePersonThumbnail(cITSPerson *person) override;                                       // 18, 0x72b834
    bool RemoveSelectorThumbnail(cITSObjectSelector *selector) override;                           // 19, 0x72b812
    bool RemoveSimThumbnail(uint32_t guid) override;                                               // 20, 0x72b789
    bool GetScaledPersonShadow(cITSPerson *person, uint32_t width, uint32_t height, uint32_t offsetX, uint32_t offsetY,
                               uint32_t iid, void **out, bool useCache, bool shrink) override;     // 21, 0x729eb3
    bool GetScaledSelectorShadow(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t offsetX,
                                 uint32_t offsetY, uint32_t iid, void **out, bool useCache,
                                 bool shrink) override;                                            // 22, 0x729e4c
    bool GetScaledSimShadow(uint32_t guid, uint32_t width, uint32_t height, uint32_t offsetX, uint32_t offsetY,
                            uint32_t iid, void **out, bool useCache, bool shrink) override;        // 23, 0x729a3e
    bool GetPersonShadow(cITSPerson *person, uint32_t iid, void **out) override;                   // 24, 0x729efa
    bool GetSelectorShadow(cITSObjectSelector *selector, uint32_t iid, void **out) override;       // 25, 0x729e89
    bool GetSimShadow(uint32_t guid, uint32_t iid, void **out) override;                           // 26, 0x729dd1
    bool GetScaledMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                                    cITSModelMaterialEntry *second, uint32_t width, uint32_t height, uint32_t iid,
                                    void **out, bool useCache, int32_t state) override;            // 27, 0x727d15
    bool GetMaterialThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                              cITSModelMaterialEntry *second, uint32_t iid, void **out) override;  // 28, 0x727e6f
    bool GetScaledCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t width, uint32_t height,
                                   uint32_t iid, void **out, bool useCache, int32_t state) override; // 29, 0x7277e5
    bool RenderScaledSelectorThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t iid,
                                       void **out, bool useCache, int32_t state) override;         // 30, 0x727b26
    bool GetCatalogThumbnail(bool *isPrebuilt, cITSObjectSelector *selector, uint32_t iid, void **out,
                             int32_t state) override;                                              // 31, 0x727840
    bool RenderSelectorThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out,
                                 int32_t state) override;                                          // 32, 0x727c20
    bool GetScaledObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t width, uint32_t height, uint32_t iid,
                                  void **out, bool useCache, int32_t state) override;              // 33, 0x7274bc
    bool RenderScaledObjectThumbnail(cITSObject *object, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                     bool useCache, int32_t state) override;                       // 34, 0x72788c
    bool GetObjectThumbnail(bool *isPrebuilt, cITSObject *object, uint32_t iid, void **out) override; // 35, 0x727699
    bool RenderObjectThumbnail(cITSObject *object, uint32_t iid, void **out) override;             // 36, 0x7279fb
    bool GetScaledSceneThumbnail(cIGZUnknown *scene, uint32_t width, uint32_t height, uint32_t iid,
                                 void **out) override;                                             // 37, 0x72a3d8
    bool RenderScaledPreview(cITSObjectSelector *selector, cITSModelMaterialEntry *first, cITSModelMaterialEntry *second,
                             uint32_t width, uint32_t height, uint32_t iid, void **out) override;  // 38, 0x72a4c5
    bool RemoveObjectThumbnail(cITSObjectSelector *selector, cITSModelMaterialEntry *first,
                               cITSModelMaterialEntry *second) override;                           // 39, 0x72af98
    bool GetScaledProductThumbnail(cIProductMaterial *product, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                   bool useCache) override;                                        // 40, 0x728316
    bool GetProductThumbnail(cIProductMaterial *product, uint32_t iid, void **out) override;       // 41, 0x728d95
    bool RemoveProductThumbnail(cIProductMaterial *product) override;                              // 42, 0x72b01f
    bool GetScaledLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t width, uint32_t height, uint32_t iid,
                               void **out) override;                                               // 43, 0x726c14
    bool GetLotThumbnail(uint32_t group, cITSBaseLotInfo *lot, uint32_t iid, void **out) override; // 44, 0x726c81
    bool GetScaledLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t width, uint32_t height,
                             uint32_t iid, void **out) override;                                   // 45, 0x726aba
    bool GetLotPicture(const cGZPersistResourceKey *key, cITSBaseLotInfo *lot, uint32_t iid,
                       void **out) override;                                                       // 46, 0x726b27
    bool StoreLotThumbnail(uint32_t group, cIGZBuffer *image, uint32_t format, uint32_t quality) override; // 47, 0x72c6e1
    bool StoreThumbnail(const cGZPersistResourceKey *key, cIGZBuffer *image, uint32_t format,
                        uint32_t quality) override;                                                // 48, 0x72c4a1
    uint32_t EncodeLotPicture(uint32_t high, uint32_t number, bool first, bool second) override;      // 49, 0x726d2a
    bool DecodeLotPicture(uint32_t instance, uint32_t *high, uint32_t *number, bool *first, bool *second) override; // 50, 0x725c48
    bool GetScaledNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t width, uint32_t height, uint32_t iid,
                                        void **out) override;                                      // 51, 0x726d58
    bool GetNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t iid, void **out) override;  // 52, 0x726dc2
    bool GetDefaultThumbnail(cIGZUnknown *properties, uint32_t instance, uint32_t resource, uint32_t iid,
                             void **out) override;                                                 // 53, 0x72641b
    bool GetThumbnailWithProperties(cIGZUnknown *properties, const cGZPersistResourceKey *key, uint32_t iid, void **out,
                                    bool renderAnew) override;                                     // 54, 0x7263e8
    bool HasDefaultThumbnail(uint32_t instance, uint32_t resource) override;                       // 55, 0x72ac5a
    bool HasKeyThumbnail(const cGZPersistResourceKey *key) override;                               // 56, 0x72ac35
    bool RemoveKeyThumbnail(const cGZPersistResourceKey *key) override;                            // 57, 0x72aee6
    bool RemoveDefaultThumbnail(uint32_t instance, uint32_t resource) override;                    // 58, 0x72af0b
    bool GetResourceThumbnail(const cGZPersistResourceKey *key, uint32_t width, uint32_t height, uint32_t iid, void **out,
                              bool useCache) override;                                             // 59, 0x7264ef
    bool GetKeyThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out) override;     // 60, 0x7267e1
    bool GetScaledPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t width, uint32_t height, uint32_t iid, void **out,
                                    int32_t state, bool useCache) override;                        // 61, 0x72687c
    bool GetPrebuiltThumbnail(cITSObjectSelector *selector, uint32_t iid, void **out, int32_t state) override; // 62, 0x726931
    bool GetCustomThumbnail(cIGZUnknown *properties, uint32_t iid, void **out) override;           // 63, 0x7282e0

    // The picture for a key: from the first segment that has it (without a resource id first, then the full key), or
    // rendered by the type's factory and written back. `renderAnew` skips both the stored picture and the writing back.
    bool LoadThumbnail(const cGZPersistResourceKey *key, uint32_t iid, void **out, uint32_t loadFlags,
                       cIGZUnknown *properties, bool renderAnew);                                  // 0x72a65b
    bool GetThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource, uint32_t iid, void **out,
                      uint32_t loadFlags, cIGZUnknown *properties);                                // 0x72abfc
    bool GetScaledThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource, uint32_t width,
                            uint32_t height, uint32_t iid, void **out, bool useCache);             // 0x72aaac
    // `variant` picks one of the product's pictures.
    bool LoadProductThumbnail(cIProductMaterial *product, uint32_t variant, uint32_t iid, void **out); // 0x729745
    bool LoadScaledProductThumbnail(cIProductMaterial *product, uint32_t variant, uint32_t width, uint32_t height,
                                    uint32_t iid, void **out);                                     // 0x7296da
    bool HasThumbnail(const cGZPersistResourceKey *key);                                           // 0x72ac87

    // Drops a picture from the cache, the resource manager and its file, and tells the UI (message 0xc7). Whether there was
    // one.
    bool ForgetThumbnail(const cGZPersistResourceKey *key);                                        // 0x72b860
    bool RemoveThumbnail(uint32_t type, uint32_t group, uint32_t instance, uint32_t resource);     // 0x72ba84

    bool FindCached(const cTSUIThumbnailCacheKey &key, uint32_t iid, void **out);                  // 0x726443
    // False when the picture alone is over the limit (it is dropped again at once).
    bool AddCached(const cTSUIThumbnailCacheKey &key, cIGZBuffer *image);                          // 0x72596f

    // `source` scaled by `scale` (below 1) in the middle of an empty buffer of its own size.
    bool ShrinkIntoCenter(cIGZBuffer *source, float scale, uint32_t iid, void **out);              // 0x725a68

    bool RegisterFactory(uint32_t classId, uint32_t type);                                         // 0x72c008
    bool UnregisterFactory(uint32_t classId, uint32_t type);                                       // 0x72c895
    cGZPersistResourceKey WithDefaults(const cGZPersistResourceKey &key) const;                    // 0x726372

    // The object of the portals sims come and go through, which has a picture of its own.
    bool IsPortal(cITSObjectSelector *selector);                                                   // 0x72c984

    // An object picture's id, and the name of the model to render. False when the object has no model.
    bool GetObjectThumbnailId(cITSObjectSelector *selector, cITSModelMaterialEntry *first, cITSModelMaterialEntry *second,
                              int32_t state, cTSUIObjectThumbnailId *id, cIGZString *modelName);   // 0x727fd8
    bool GetPlainObjectThumbnailId(cITSObjectSelector *selector, int32_t state, cTSUIObjectThumbnailId *id,
                                   cIGZString *modelName);                                         // 0x727fbc
    // The group of the package the object comes from (looked up by file name for the groups given out at run time).
    static uint32_t __cdecl GetObjectSourceGroup(cITSObjectSelector *master);                      // 0x729934

    // Opens the package at `path` and moves the pictures in it that are stored under `*group`, or under the group its name
    // stands for, to the group it has now, which `*group` becomes. False when it does not open.
    bool AdoptPackage(uint32_t *group, const cRZString *path);                                     // 0x72c0fd
    // AdoptPackage for each path of an application option, the last first. Whether any opened.
    bool AdoptPackages(uint32_t *group, uint32_t option);                                          // 0x72c3cb

private:
    cITSUIThumbnailFactory *FindFactory(uint32_t type) const;
    bool DeliverScaled(const cTSUIThumbnailCacheKey &key, cIGZBuffer *image, bool useCache, uint32_t iid, void **out);
    void ShrinkInPlace(cRZAutoRefCount<cIGZBuffer> &image);
    void DescribeMaterials(cITSModelMaterialEntry *first, cITSModelMaterialEntry *second);
    void ForgetModelName();
    void AddNeighborhood(const cIGZString &prefix);
    void RemoveNeighborhood(const cIGZString &prefix);
    void AdoptGamePackages();

public:
    cRZAutoRefCount<cITSUIThumbnailFactoryContext> mContext; // +0x14 shared by the factories; made by Init
    MessageIdSet mMessageIds;                                // +0x18 0xc3, 0xc4, 0xc6, 0xcd, 0x2bea2063, 0x2f90ce2e
    std::list<cTSUIThumbnailCacheEntry> mCache;              // +0x20 the scaled pictures, the last used first
    uint32_t mCachedBytes;                                   // +0x28 their size (set by Init, not by the constructor)
    uint32_t mMaxCachedBytes;                                // +0x2c
    NeighborhoodThumbnailGroups mSimGroups;                  // +0x30 filled as neighbourhoods are added (DoMessage)
    NeighborhoodThumbnailGroups mFamilyGroups;               // +0x38
    std::map<uint32_t, cRZAutoRefCount<cIGZBuffer>> mNeighborhoodImages; // +0x40 by the neighbourhood's number
    // +0x48 is never set: the constructor (0x7255c4) clears it and the destructor (0x725791) releases it; none of the
    // class's 91 functions stores to it.
    cRZAutoRefCount<cIGZUnknown> mUnidentified48;
    std::unordered_map<uint32_t, cRZAutoRefCount<cITSUIThumbnailFactory>> mFactories; // +0x4c by picture type
    uint32_t mObjectGroup;                                   // +0x6c 0x6c2a22c3: pictures of objects as shipped
    uint32_t mProductGroup;                                  // +0x70 0x0c30ce1e: pictures of build mode products
    uint32_t mRecoloredObjectGroup;                          // +0x74 0x6c59e3ea: pictures of recoloured objects
    uint32_t mDefaultGroup;                                  // +0x78 0xec7e9a54: for keys that name none
    uint32_t mNeighborhoodObjectGroup;                       // +0x7c 0xcd53415f: pictures of neighbourhood decorations
    bool mEnlargesSmallPictures;                             // +0x80
};
static_assert(sizeof(cTSUIThumbnailService) == 0x84, "cTSUIThumbnailService size");
static_assert(offsetof(cTSUIThumbnailService, mContext) == 0x14, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mMessageIds) == 0x18, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mCache) == 0x20, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mCachedBytes) == 0x28, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mSimGroups) == 0x30, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mFamilyGroups) == 0x38, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mNeighborhoodImages) == 0x40, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mUnidentified48) == 0x48, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mFactories) == 0x4c, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mObjectGroup) == 0x6c, "cTSUIThumbnailService layout");
static_assert(offsetof(cTSUIThumbnailService, mEnlargesSmallPictures) == 0x80, "cTSUIThumbnailService layout");

// What the game's vtable slots are hooked to: `face` is the subobject whose vtable holds the slot. Each runs the member
// qualified, never through the object's (the game's) vtable.
struct cTSUIThumbnailServiceAdapters {
    using Service = cTSUIThumbnailService;
    using Face = cITSUIThumbnailService;

    static bool __fastcall QueryInterface(Service *self, void *, uint32_t riid, void **out);
    static bool __fastcall Init(Service *self);
    static bool __fastcall Shutdown(Service *self);
    static Service *__fastcall Construct(void *memory);
    static void __fastcall Destruct(Service *self);
    static Service *__fastcall DeletingDestructor(Service *self, void *, uint32_t flags);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall Import(cITSDataContainer *face, void *, ifaces::cITSDataImportExportContext *context);

    static bool __fastcall ClearCache(Face *face, void *, uint32_t type);
    static bool __fastcall GetFittedFamilyThumbnail(Face *face, void *, uint32_t familyId, uint32_t width, uint32_t height,
                                                    uint32_t iid, void **out);
    static bool __fastcall GetFamilyThumbnail(Face *face, void *, uint32_t familyId, uint32_t iid, void **out);
    static bool __fastcall RemoveFamilyThumbnail(Face *face, void *, uint32_t familyId);
    static bool __fastcall GetScaledPersonThumbnail(Face *face, void *, cITSPerson *person, uint32_t width, uint32_t height,
                                                    uint32_t iid, void **out, bool useCache, bool shrink);
    static bool __fastcall GetScaledSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t width,
                                                      uint32_t height, uint32_t iid, void **out, bool useCache, bool shrink);
    static bool __fastcall GetScaledSimThumbnail(Face *face, void *, uint32_t guid, uint32_t width, uint32_t height,
                                                 uint32_t iid, void **out, bool useCache, bool shrink);
    static bool __fastcall GetSimThumbnailWithProperties(Face *face, void *, uint32_t guid, uint32_t iid, void **out,
                                                         cIGZUnknown *properties);
    static bool __fastcall GetPersonThumbnail(Face *face, void *, cITSPerson *person, uint32_t iid, void **out);
    static bool __fastcall GetSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t iid, void **out);
    static bool __fastcall GetSimThumbnail(Face *face, void *, uint32_t guid, uint32_t iid, void **out);
    static bool __fastcall GetScaledNeighborThumbnail(Face *face, void *, int32_t neighborId, uint32_t width,
                                                      uint32_t height, uint32_t iid, void **out, bool useCache, bool shrink);
    static bool __fastcall GetRealtimeSimThumbnail(Face *face, void *, uint32_t guid, uint32_t width, uint32_t height,
                                                   uint32_t iid, void **out, bool shrink, cIGZUnknown *properties);
    static bool __fastcall RemovePersonThumbnail(Face *face, void *, cITSPerson *person);
    static bool __fastcall RemoveSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector);
    static bool __fastcall RemoveSimThumbnail(Face *face, void *, uint32_t guid);
    static bool __fastcall GetScaledPersonShadow(Face *face, void *, cITSPerson *person, uint32_t width, uint32_t height,
                                                 uint32_t offsetX, uint32_t offsetY, uint32_t iid, void **out, bool useCache,
                                                 bool shrink);
    static bool __fastcall GetScaledSelectorShadow(Face *face, void *, cITSObjectSelector *selector, uint32_t width,
                                                   uint32_t height, uint32_t offsetX, uint32_t offsetY, uint32_t iid,
                                                   void **out, bool useCache, bool shrink);
    static bool __fastcall GetScaledSimShadow(Face *face, void *, uint32_t guid, uint32_t width, uint32_t height,
                                              uint32_t offsetX, uint32_t offsetY, uint32_t iid, void **out, bool useCache,
                                              bool shrink);
    static bool __fastcall GetPersonShadow(Face *face, void *, cITSPerson *person, uint32_t iid, void **out);
    static bool __fastcall GetSelectorShadow(Face *face, void *, cITSObjectSelector *selector, uint32_t iid, void **out);
    static bool __fastcall GetSimShadow(Face *face, void *, uint32_t guid, uint32_t iid, void **out);
    static bool __fastcall GetScaledMaterialThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                      cITSModelMaterialEntry *first, cITSModelMaterialEntry *second,
                                                      uint32_t width, uint32_t height, uint32_t iid, void **out,
                                                      bool useCache, int32_t state);
    static bool __fastcall GetMaterialThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                cITSModelMaterialEntry *first, cITSModelMaterialEntry *second, uint32_t iid,
                                                void **out);
    static bool __fastcall GetScaledCatalogThumbnail(Face *face, void *, bool *isPrebuilt, cITSObjectSelector *selector,
                                                     uint32_t width, uint32_t height, uint32_t iid, void **out,
                                                     bool useCache, int32_t state);
    static bool __fastcall RenderScaledSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t width,
                                                         uint32_t height, uint32_t iid, void **out, bool useCache,
                                                         int32_t state);
    static bool __fastcall GetCatalogThumbnail(Face *face, void *, bool *isPrebuilt, cITSObjectSelector *selector,
                                               uint32_t iid, void **out, int32_t state);
    static bool __fastcall RenderSelectorThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t iid,
                                                   void **out, int32_t state);
    static bool __fastcall GetScaledObjectThumbnail(Face *face, void *, bool *isPrebuilt, cITSObject *object,
                                                    uint32_t width, uint32_t height, uint32_t iid, void **out,
                                                    bool useCache, int32_t state);
    static bool __fastcall RenderScaledObjectThumbnail(Face *face, void *, cITSObject *object, uint32_t width,
                                                       uint32_t height, uint32_t iid, void **out, bool useCache,
                                                       int32_t state);
    static bool __fastcall GetObjectThumbnail(Face *face, void *, bool *isPrebuilt, cITSObject *object, uint32_t iid,
                                              void **out);
    static bool __fastcall RenderObjectThumbnail(Face *face, void *, cITSObject *object, uint32_t iid, void **out);
    static bool __fastcall GetScaledSceneThumbnail(Face *face, void *, cIGZUnknown *scene, uint32_t width, uint32_t height,
                                                   uint32_t iid, void **out);
    static bool __fastcall RenderScaledPreview(Face *face, void *, cITSObjectSelector *selector,
                                               cITSModelMaterialEntry *first, cITSModelMaterialEntry *second, uint32_t width,
                                               uint32_t height, uint32_t iid, void **out);
    static bool __fastcall RemoveObjectThumbnail(Face *face, void *, cITSObjectSelector *selector,
                                                 cITSModelMaterialEntry *first, cITSModelMaterialEntry *second);
    static bool __fastcall GetScaledProductThumbnail(Face *face, void *, cIProductMaterial *product, uint32_t width,
                                                     uint32_t height, uint32_t iid, void **out, bool useCache);
    static bool __fastcall GetProductThumbnail(Face *face, void *, cIProductMaterial *product, uint32_t iid, void **out);
    static bool __fastcall RemoveProductThumbnail(Face *face, void *, cIProductMaterial *product);
    static bool __fastcall GetScaledLotThumbnail(Face *face, void *, uint32_t group, cITSBaseLotInfo *lot, uint32_t width,
                                                 uint32_t height, uint32_t iid, void **out);
    static bool __fastcall GetLotThumbnail(Face *face, void *, uint32_t group, cITSBaseLotInfo *lot, uint32_t iid, void **out);
    static bool __fastcall GetScaledLotPicture(Face *face, void *, const cGZPersistResourceKey *key, cITSBaseLotInfo *lot,
                                               uint32_t width, uint32_t height, uint32_t iid, void **out);
    static bool __fastcall GetLotPicture(Face *face, void *, const cGZPersistResourceKey *key, cITSBaseLotInfo *lot,
                                         uint32_t iid, void **out);
    static bool __fastcall StoreLotThumbnail(Face *face, void *, uint32_t group, cIGZBuffer *image, uint32_t format,
                                             uint32_t quality);
    static bool __fastcall StoreThumbnail(Face *face, void *, const cGZPersistResourceKey *key, cIGZBuffer *image,
                                          uint32_t format, uint32_t quality);
    static uint32_t __fastcall EncodeLotPicture(Face *face, void *, uint32_t high, uint32_t number, bool first, bool second);
    static bool __fastcall DecodeLotPicture(Face *face, void *, uint32_t instance, uint32_t *high, uint32_t *number, bool *first,
                                            bool *second);
    static bool __fastcall GetScaledNeighborhoodThumbnail(Face *face, void *, cITSNeighborhoodInfo *info, uint32_t width,
                                                          uint32_t height, uint32_t iid, void **out);
    static bool __fastcall GetNeighborhoodThumbnail(Face *face, void *, cITSNeighborhoodInfo *info, uint32_t iid, void **out);
    static bool __fastcall GetDefaultThumbnail(Face *face, void *, cIGZUnknown *properties, uint32_t instance,
                                               uint32_t resource, uint32_t iid, void **out);
    static bool __fastcall GetThumbnailWithProperties(Face *face, void *, cIGZUnknown *properties,
                                                      const cGZPersistResourceKey *key, uint32_t iid, void **out,
                                                      bool renderAnew);
    static bool __fastcall HasDefaultThumbnail(Face *face, void *, uint32_t instance, uint32_t resource);
    static bool __fastcall HasKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key);
    static bool __fastcall RemoveKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key);
    static bool __fastcall RemoveDefaultThumbnail(Face *face, void *, uint32_t instance, uint32_t resource);
    static bool __fastcall GetResourceThumbnail(Face *face, void *, const cGZPersistResourceKey *key, uint32_t width,
                                                uint32_t height, uint32_t iid, void **out, bool useCache);
    static bool __fastcall GetKeyThumbnail(Face *face, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out);
    static bool __fastcall GetScaledPrebuiltThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t width,
                                                      uint32_t height, uint32_t iid, void **out, int32_t state,
                                                      bool useCache);
    static bool __fastcall GetPrebuiltThumbnail(Face *face, void *, cITSObjectSelector *selector, uint32_t iid, void **out,
                                                int32_t state);
    static bool __fastcall GetCustomThumbnail(Face *face, void *, cIGZUnknown *properties, uint32_t iid, void **out);
};
