#pragma once
// cTSObjectAssetCollector: lists everything an object is made of (packages, models, shapes, textures, sounds, effects,
// animations, scenes) and packs it with its files into a package of its own. RVAs are 1.18.0.187.
//
// 0x140 bytes, class id 0xeda217dc, in the original's cRZUnknown shape: the count's face at +0 (vtable 0xdbc1dc), the
// collector's at +8 (0xdbc1f8, 9 slots) and the message target's at +0xc (0xdbc220).
//
// An object is packed on request (Collect, by its GUID) or from a watched directory (WatchDirectory, Update): a file
// "Semaphore.txt" there asks for the configuration files "Control.txt" names to be packed, each into a directory of its own.
// The result is a package, a picture and an XML description. Objects are made only by Create (0x384950), registered with the
// COM director.
//
// cTSObjectAssetCollector.cpp has the class's services and lists the assets, cTSObjectAssetCollectorPack.cpp does the jobs
// asked for, cTSObjectAssetCollectorSave.cpp saves each kind of asset to the package.
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDirectoryWatcher.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cCinematicScene.h"
#include "sg/cITSSGSystem.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h" // OwnedCell, CellLess
#include "sg/cShape.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

class cIGZXmlWriter;
class cRZFile;
class cRZFileName;
class cITSMaterialCatalog;
class cITSObjectFolder;
class cITSPersistDBSegment;
struct ContentKey;
namespace nGZSceneGraph {
class cIGeometryNode;
} // namespace nGZSceneGraph
namespace nGZSceneDBAnim {
class cILocoSet;
} // namespace nGZSceneDBAnim

namespace object_assets {

struct NameLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};
using NameSet = std::set<cRZString, NameLess>;

// Counted objects, ordered by address.
template <class T> struct RefLess {
    bool operator()(const cRZAutoRefCount<T> &a, const cRZAutoRefCount<T> &b) const { return a.Get() < b.Get(); }
};
template <class T> using RefSet = std::set<cRZAutoRefCount<T>, RefLess<T>>;
using LightSet = RefSet<nGZSceneGraph::cILight>;
using ShapeSet = RefSet<nGZSceneGraph::cIShape>;
using ResourceNodeSet = RefSet<nGZSceneGraph::cIResourceNode>;
using MaterialEntrySet = RefSet<cITSModelMaterialEntry>;
using IdentifierMap = std::map<nGZSceneGraph::OwnedCell, nGZSceneGraph::OwnedCell, nGZSceneGraph::CellLess>;

// One object to collect: a multi-tile object has one for each tile.
struct CollectedObject {
    uint32_t mGroup = 0;                          // +0 its package's resource group (0: no package)
    int32_t mNameGroup = -1;                      // +4 the group its package's file name stands for
    cRZAutoRefCount<cITSObjectSelector> mSelector; // +8
};
static_assert(sizeof(CollectedObject) == 0xc, "CollectedObject layout");

// The package made for the objects.
struct PackedObject {
    uint32_t mSize = 0;                            // +0 all its records'
    cRZAutoRefCount<cIGZPersistDBSegment> mSegment; // +4 null when it could not be made
};
static_assert(sizeof(PackedObject) == 8, "PackedObject layout");

// ---- helpers (src/ts/cTSObjectAssetCollectorHelpers.cpp) ----

// The resource types of sound files.
constexpr uint32_t kSoundType = 0x2026960b;
constexpr uint32_t kTrackSettingsType = 0x0b9eb87e;
constexpr uint32_t kHitListType = 0x7b1acfcd;

constexpr uint32_t kPackDirectoryOption = 0x4df92c03; // the option (GetAppOptionText) naming the PackObject directory

// The name, `suffix` added when it does not end with it (inlined in the original).
cRZString WithSuffix(const cRZString &name, const char *suffix);
// The key a resource of this type has by its name (inlined in the original).
cGZPersistResourceKey KeyOfName(const cRZString &name, uint32_t type);

// The whole path, and its drive and directory (cRZFileName's GetFullPath and GetDrivePath).
cRZString FullPathOf(cRZFileName *path);
cRZString DrivePathOf(cRZFileName *path);

// The group of the scenegraph resources of the game's own objects, and of what is packed with an object.
constexpr uint32_t kObjectResourceGroup = 0x1c0532fa;

// 0x3849c0: the names an interaction's animation can have: `baseName` after the code of each pair of actors ("a2" and "c-",
// an adult with a child). Appended to `names`.
void __cdecl AppendInteractionAnimationNames(const cRZString *baseName, std::vector<cRZString> *names);
// 0x386520 / 0x389450.
void __cdecl AddNames(const std::vector<cRZString> *names, NameSet *set);
void __cdecl RemoveNames(const std::vector<cRZString> *names, NameSet *set);
// 0x380cc0: what is done with each key of a list in the configuration file (cRZIniFile::ForEachKey): added to `set`, a NameSet.
void __cdecl AddListedKey(const cIGZString *key, const cIGZString *value, void *set);
// The same for other sections. 0x380d70: the value added to `set`, a NameSet. 0x380ce0: the value filed under the key in
// `identifiers`, an IdentifierMap. 0x385160: the value copied to `text`, a cRZString.
void __cdecl AddListedValue(const cIGZString *key, const cIGZString *value, void *set);
void __cdecl AddIdentifier(const cIGZString *key, const cIGZString *value, void *identifiers);
void __cdecl CopyListedValue(const cIGZString *key, const cIGZString *value, void *text);
// 0x387310: the names in lists separated by commas, each up to its first '(', but for empty ones.
void __cdecl AddNameLists(const std::vector<cRZString> *lists, NameSet *set);
// 0x284a10: the walking and running animations the string table 0x84 of `group` names, for each kind of Sim: appended to
// `names` and added to `set`, as ParseWalkStyle does. Either can be null.
void __cdecl AppendWalkAnimationNames(uint32_t group, std::vector<cRZString> *names, nGZSceneDBAnim::cILocoSet *set);
// 0x270850: the name of the animation that moves the reach targets ("jig") of `animation`.
void __cdecl JigAnimationName(const cRZString *animation, cRZString *out);
// 0x389350: `out` becomes the text without any `what`. `text` is used up: what follows its last `what` stays.
void __cdecl RemoveText(cRZString *text, const char *what, cRZString *out);
// 0x3831f0: `digits` becomes the last 32 characters of the GUID text without its dashes and braces. `guid` is used up.
void __cdecl GuidDigits(cRZString *guid, cRZString *digits);
// 0x384df0: the resource type of a sound file, by its extension (with the dot).
uint32_t __cdecl SoundTypeOf(const cRZString *extension);
// 0x385570: a path in the PackObject directory that names nothing yet. False when all the names tried are taken.
bool __cdecl MakeTempPath(cRZString *path);
// 0x3895c0: drops the text from the first '(' on.
void __cdecl CutAtParenthesis(cIGZString *text);
// 0x389810: the string pool's handle for the text, upper and lower case apart.
nGZSceneGraph::OwnedCell __cdecl InternIdentifier(const char *text);
// 0x389830: the resource group of the package the object comes from; 0 without one.
uint32_t __cdecl GroupOf(cITSObjectSelector *selector);
// 0x1c858d: whether the path names a directory. 0x1c85f3: whether it names a file, or a directory when it is not the
// absolute path of a file.
bool __fastcall IsExistingDirectory(cRZFileName *path);
bool __fastcall IsExistingPath(cRZFileName *path);
// 0x389850: `path` made absolute with `base`: `base` itself for an empty path, the path as it is with a drive, else the path
// after the base (after its drive and directory when the path starts with a slash or a dot; that dot is dropped).
// `asDirectory`: a trailing "\." is cut to "\" and a missing trailing slash added.
cRZString __cdecl ResolvePath(const char *path, const char *base, bool asDirectory);
// 0x38b3d0: <element>value</element> for a field of the definition; nothing when it has no such field.
void __cdecl WriteField(cIGZXmlWriter *writer, ifaces::cITSObjectDefinition *definition, uint32_t field, const char *element);
// 0xb5a360: what ContentKey::Format (0xb5a340) does.
bool __cdecl FormatContentKey(const ContentKey *key, cIGZString *out, bool bare);

} // namespace object_assets

// The collector's face (interface id 0xeda217d1). The names are ours, from what the original's bodies do.
class cITSObjectAssetCollector : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeda217d1;

    virtual bool Init() = 0;     // slot 3 (0x385770)
    virtual bool Shutdown() = 0; // slot 4 (0x389770)
    // 5 (0x381ea0, ret 8): the object with this GUID packed under `name` (also the effects configuration's file name). False
    // for no name and an unknown object, or one that comes from no file.
    virtual bool Collect(uint32_t guid, const cIGZString *name) = 0;
    virtual void Report() = 0;                              // slot 6 (0x387260): ReportNames for each list of names
    virtual void WatchDirectory(const char *directory) = 0; // slot 7 (0x3895f0, ret 4): from now on instead of any other
    virtual void Update() = 0;                              // slot 8 (0x386b30): what a change in that directory asks for
};

class cTSObjectAssetCollector : public cRZUnknown, public cITSObjectAssetCollector, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kClassId = 0xeda217dc;
    static constexpr uint32_t kVTable = 0xdbc1dc; // the original's
    static constexpr uint32_t kCollectorVTable = 0xdbc1f8;
    static constexpr uint32_t kMessageVTable = 0xdbc220;

    // Our vtables of the three faces (tests/ts_object_asset_collector_class.cpp pairs them with the original's).
    static const void *OwnVTable();
    static const void *OwnCollectorVTable();
    static const void *OwnMessageVTable();

    cTSObjectAssetCollector();                    // 0x37f430
    ~cTSObjectAssetCollector() noexcept override; // 0x37fcc0; deleting 0x3802c0
    // 0x384950 (__cdecl): the COM director's creator: a new collector (null when new failed).
    static cITSObjectAssetCollector *__cdecl Create();

    // 0x389020 (thunks 0x38903b at +8, 0x389043 at +0xc): the collector's face, whatever is asked for.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    bool Init() override;     // fetches the services
    bool Shutdown() override; // stops watching; the resource manager, the material manager and the scene system stay
    bool Collect(uint32_t guid, const cIGZString *name) override;
    void Report() override;
    void WatchDirectory(const char *directory) override;
    void Update() override;
    bool DoMessage(void *message) override; // 0x384500: a change in the watched directory: Update is to look at it

    // 0x381410: forgets the objects and all that was listed for them, and what the configuration file said. The picture's
    // name and the services stay.
    void Clear();
    // 0x384530: fills in an entry for the object: its selector, its package's group and that of its package's file name.
    void SetObject(object_assets::CollectedObject *object, cITSObjectSelector *selector);

    // ---- the names listed for the objects, and what they name ----
    // 0x3853c0: the object's string table `instance`, but for its empty strings, appended to `out`.
    void ReadStrings(const object_assets::CollectedObject *object, uint32_t instance, std::vector<cRZString> *out);
    // 0x385190: the same strings added to a set. 0x384d30: the names in them, separated by commas.
    void AddStrings(const object_assets::CollectedObject *object, uint32_t instance, object_assets::NameSet *names);
    void AddStringLists(const object_assets::CollectedObject *object, uint32_t instance, object_assets::NameSet *names);
    // 0x382c80, 0x382660, 0x3823f0, 0x382ef0: the names in the object's string table of each.
    void ListModels(const object_assets::CollectedObject *object);
    void ListEffects(const object_assets::CollectedObject *object);
    void ListScenes(const object_assets::CollectedObject *object);
    void ListSounds(const object_assets::CollectedObject *object);
    // 0x3817a0: the animations in the object's string tables: Sims' and its own, the walks and the interactions'.
    void ListAnimations(const object_assets::CollectedObject *object);
    // 0x386020: the model `name` ("_cres" added when missing) as its `iid` interface. False for "nomodel" too.
    bool FindModel(const cRZString *name, uint32_t iid, void **out);
    // 0x380700: the models shown from far away, listed with the models whose names they extend.
    void AddDistantModels(const object_assets::CollectedObject *object);
    // 0x385e90: the listed models, with the shapes and lights below them.
    void CollectModels(const object_assets::CollectedObject *object);
    // 0x3861d0: the models the data of the listed models names as their thumbnail's.
    void CollectAttachedModels(const object_assets::CollectedObject *object);
    // 0x385c90: the listed cinematic scenes, and the animations they play.
    void CollectScenes(const object_assets::CollectedObject *object);
    // 0x385910: the listed animations and their jigs'. The names without an animation are dropped, the jigs' added.
    void CollectAnimations(const object_assets::CollectedObject *object);
    // 0x389050: the lists of effect files, materials and textures and of sound files in the configuration file `fileName` of
    // the PackObject directory.
    void ReadEffectsConfiguration(const cRZString *fileName);

    // ---- what the listed models, scenes and animations use ----
    // 0x380930 / 0x380ae0: the lights / the shapes (their parts loaded) referred to anywhere below `node`.
    void CollectLights(nGZSceneGraph::cICompositionTreeNode *node, object_assets::LightSet *lights);
    void CollectShapes(nGZSceneGraph::cICompositionTreeNode *node, object_assets::ShapeSet *shapes);
    // 0x381960: the animations a cinematic scene plays: its own, one a take, and those of its actors' lists.
    void AddSceneAnimations(const object_assets::CollectedObject *object, nGZSceneDBAnim::cICinematicScene *scene);
    // 0x382410 / 0x382ca0: the effects / the sounds the listed animations' event keys start.
    void CollectEffects(const object_assets::CollectedObject *object);
    void CollectSounds(const object_assets::CollectedObject *object);
    // 0x382680: the object's Design Mode materials, from the catalogue.
    void CollectObjectMaterials(const object_assets::CollectedObject *object);
    // 0x3829b0: the materials bound to the listed shapes, but for the effects' materials.
    void CollectMaterials(const object_assets::CollectedObject *object);
    // 0x382f90: the textures of a material, listed with the effects' textures or, unless they are there already, the object's.
    void CollectTextures(const object_assets::CollectedObject *object, const cIGZString *materialName, bool effectMaterial);
    // 0x382f10: the textures of all the listed materials.
    void CollectAllTextures(const object_assets::CollectedObject *object);
    // 0x3872e0: walks the names and does nothing with them (a report the released game leaves out).
    void ReportNames(const object_assets::NameSet *names);

    // ---- packing ----
    // 0x387680: the objects a configuration file names, packed into `directory` under the file's name. What the file refers to
    // is found from the file's directory.
    void PackConfiguration(cRZFileName *configuration, const cRZString *directory);
    // 0x389b80: the package `name` of `directory` emptied, and all that was collected saved to it. `packed` gets it, unless
    // it cannot be opened. Without a "crc" and a "version" the identifiers get them.
    void WritePackage(const cRZString *directory, const cRZString *name, object_assets::PackedObject *packed);
    // 0x383b10: the XML description of the object and its package, as the exchange takes it. False without a package or an
    // object, or when it cannot be written.
    bool WriteDescription(const object_assets::CollectedObject *object, cRZFile *file, const object_assets::PackedObject *packed);

    // ---- writing the package ----
    // 0x3834b0: the records of the object's packages copied into `target`, their group translated to the target's.
    void CopyTranslatedPackages(const object_assets::CollectedObject *object, cITSPersistDBSegment *target);
    // 0x380d90: the records of the object's packages copied byte for byte into `target`, the private group (-1) in keys and
    // in the reference lists replaced by the object's name group, and each definition's package named by a record of its own.
    // False without packages, when `target` is no package file, or (the copy cut short) for an unreadable reference list.
    bool CopyObjectPackages(const object_assets::CollectedObject *object, cITSPersistDBSegment *target);
    // 0x384770: the object definition of a single-tile object or of a multi-tile object's lead tile in `segment`: its GUID
    // field and its key. False without one.
    bool FindLeadDefinition(cIGZPersistDBSegment *segment, int32_t *guid, cGZPersistResourceKey *key);
    // 0x38b120: the Design Mode materials saved to `segment`.
    void SaveMaterials(cIGZPersistDBSegment *segment);
    // 0x38a5c0: the packages of all the objects written to `target` (translated for one object, byte for byte for several), and
    // the lead object's definition moved to the end of it.
    void SaveObjects(cITSPersistDBSegment *target);
    // 0x386680 / 0x38a0f0: the sound files the configuration names / all the files of the audio directories.
    void SaveAudioFiles(cIGZPersistDBSegment *target);
    void SaveAudioDirectories(cIGZPersistDBSegment *target);
    // 0x38aa40: each model's lighting file (<model>.nlo) from the first lighting directory that has one.
    void SaveLightingFiles(cITSPersistDBSegment *target);
    // 0x383670: the effects script that includes the listed effect files. False without any, or when it cannot be written.
    bool WriteEffectsScript(const cRZString *path);
    // 0x3802f0: the listed effect files, compiled into a package of their own and copied to `target`.
    void SaveEffects(cITSPersistDBSegment *target);
    // 0x38ae60: the listed lights, renamed into the target's group.
    void SaveLights(cITSPersistDBSegment *target);
    // 0x38b2e0 / 0x38bc00: the listed models / those attached to them, in `group` (null: the target's).
    void SaveModels(cITSPersistDBSegment *target, const uint32_t *group);
    void SaveAttachedModels(cITSPersistDBSegment *target, const uint32_t *group);
    void SaveShapes(cITSPersistDBSegment *target); // 0x38b9d0: the listed shapes
    // 0x38b220: the material definitions of these names, in `group` (null: the target's).
    void SaveMaterialDefinitions(const object_assets::NameSet *names, cITSPersistDBSegment *target, const uint32_t *group);
    // 0x389b20 / 0x38a560: the animations / the scenes, in the group of the game's own.
    void SaveAnimations(cITSPersistDBSegment *target);
    void SaveScenes(cITSPersistDBSegment *target);
    // 0x38b730 / 0x38a7a0: a shape with the geometry of all its levels of detail / one geometry, renamed likewise.
    void SaveShape(nGZSceneGraph::cIShape *shape, cITSPersistDBSegment *target);
    void SaveGeometry(nGZSceneGraph::cIGeometryNode *geometry, cITSPersistDBSegment *target);
    // 0x38ba40: the textures of these names, in `group` (null: the target's).
    void SaveTextures(const object_assets::NameSet *names, cITSPersistDBSegment *target, const uint32_t *group);
    // 0x38b490: the resource written to `target` under its name (`suffix` added when missing) in `group` (null: the target's);
    // it keeps its own name and package.
    void SaveResource(nGZSceneGraph::cISGResource *resource, cITSPersistDBSegment *target, const char *suffix, const uint32_t *group);
    // 0x384b50: a picture of the object, framed, written to `directory` as `name`.jpg.
    bool WritePicture(const object_assets::CollectedObject *object, const cIGZString *directory, const cIGZString *name);

    // From the configuration file (0x387680); "lighting override" is spelled LightingOveride there.
    object_assets::NameSet mPackages;                // +0x10
    object_assets::NameSet mSourceDirectories;       // +0x18
    object_assets::NameSet mDesignModeDirectories;   // +0x20
    object_assets::NameSet mLightingDirectories;     // +0x28
    object_assets::NameSet mFoundLightingDirectories; // +0x30 those that exist, their paths resolved
    object_assets::NameSet mAudioDirectories;        // +0x38
    object_assets::NameSet mFoundAudioDirectories;   // +0x40

    // What the objects are made of.
    object_assets::NameSet mModelNames;              // +0x48
    object_assets::ResourceNodeSet mModels;          // +0x50
    object_assets::ResourceNodeSet mAttachedModels;  // +0x58 the "_cres" nodes the models' data names
    object_assets::ShapeSet mShapes;                 // +0x60
    object_assets::IdentifierMap mIdentifiers;       // +0x68 from the configuration file: a name and what stands for it
    object_assets::LightSet mLights;                 // +0x70
    object_assets::NameSet mMaterialNames;           // +0x78
    object_assets::MaterialEntrySet mMaterialEntries; // +0x80 Design Mode's
    object_assets::NameSet mTextureNames;            // +0x88
    object_assets::NameSet mAnimationNames;          // +0x90
    std::vector<cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource>> mAnimations; // +0x98
    object_assets::NameSet mEffectNames;             // +0xa4
    object_assets::NameSet mSoundNames;              // +0xac
    object_assets::NameSet mListedSoundNames;        // +0xb4 the object's string table 0x4132 (tentative: sounds)
    object_assets::NameSet mSceneNames;              // +0xbc
    std::vector<cRZAutoRefCount<nGZSceneDBAnim::cICinematicScene>> mScenes; // +0xc4

    // From the configuration file.
    object_assets::NameSet mEffectFiles;             // +0xd0
    object_assets::NameSet mAudioFiles;              // +0xd8
    object_assets::NameSet mEffectMaterials;         // +0xe0 and the names of mMaterialEntries: not listed in mMaterialNames
    object_assets::NameSet mEffectTextures;          // +0xe8 not listed in mTextureNames

    cRZString mPictureName;                          // +0xf0
    bool mUpdateRequested = false;                   // +0x110 set by DoMessage, for Update
    bool mUpdating = false;                          // +0x111
    std::vector<object_assets::CollectedObject> mObjects; // +0x114

    // The services Init fetches.
    cRZAutoRefCount<cIEdithObjectModule> mObjectModule;               // +0x120
    cRZAutoRefCount<cITSObjectFolder> mObjectDefinitions;             // +0x124
    cRZAutoRefCount<cITSPersistSystem> mPersist;                      // +0x128
    cRZAutoRefCount<cITSMaterialCatalog> mMaterialCatalog;            // +0x12c
    cRZAutoRefCount<cIGZPersistResourceManager> mResources;           // +0x130
    cRZAutoRefCount<nGZSceneGraph::cIMaterialManager> mMaterials;     // +0x134
    cRZAutoRefCount<nTSSG::cITSSGSystem> mSceneSystem;                // +0x138
    cRZAutoRefCount<cIGZPersistDirectoryWatcher> mWatcher;            // +0x13c

private:
    using SegmentRefs = std::vector<cRZAutoRefCount<cIGZPersistDBSegment>>;
    // Lists all the object is made of: the names in its string tables first, then what they name.
    void CollectAssets(const object_assets::CollectedObject *object);
    // The parts of PackConfiguration (inlined in the original): the file's sections read; the directories that exist; the
    // packages opened and the GUIDs of their objects' lead definitions; the directories the objects take resources from.
    void ReadConfiguration(cRZFileName *configuration);
    void FindDirectories(cRZFileName *configuration);
    void OpenPackages(cRZFileName *configuration, SegmentRefs *opened, std::set<int32_t> *guids);
    void OpenSourceDirectories(cRZFileName *configuration, SegmentRefs *opened);
    void OpenDesignModeDirectories(cRZFileName *configuration, SegmentRefs *opened);
    // Writes the package, the picture and the description of the objects, and closes the package again.
    void Pack(const cRZString *directory, const cRZString *name);
    // Update's work (inlined in the original): what the watched directory asks for, once a semaphore file is there.
    void PackRequested();
    // Saves a private copy of a light's or shape's (`iid`) resource as `name` in the target's group. `resource` becomes the copy's.
    void SaveCopy(cRZAutoRefCount<nGZSceneGraph::cISGResource> &resource, const cRZString &name, uint32_t iid,
                  cITSPersistDBSegment *target);
    void SaveNodes(const object_assets::ResourceNodeSet &nodes, cITSPersistDBSegment *target, const uint32_t *group);
    // The named property of the listed animations' events of one kind.
    void AddEventProperties(int32_t eventKind, const char *property, object_assets::NameSet *names);
};
static_assert(sizeof(cTSObjectAssetCollector) == 0x140, "cTSObjectAssetCollector size");
static_assert(offsetof(cTSObjectAssetCollector, mPackages) == 0x10 && offsetof(cTSObjectAssetCollector, mModelNames) == 0x48 &&
                  offsetof(cTSObjectAssetCollector, mAnimations) == 0x98 && offsetof(cTSObjectAssetCollector, mScenes) == 0xc4 &&
                  offsetof(cTSObjectAssetCollector, mPictureName) == 0xf0 &&
                  offsetof(cTSObjectAssetCollector, mUpdateRequested) == 0x110 && offsetof(cTSObjectAssetCollector, mObjects) == 0x114 &&
                  offsetof(cTSObjectAssetCollector, mPersist) == 0x128 && offsetof(cTSObjectAssetCollector, mWatcher) == 0x13c,
              "cTSObjectAssetCollector layout");
