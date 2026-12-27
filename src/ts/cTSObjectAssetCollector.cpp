// cTSObjectAssetCollector: the class and its services, the walks over an object's models, scenes, animations and materials,
// and the copying of its packages (see the header). RVAs are 1.18.0.187.
#include "ts/cTSObjectAssetCollector.h"

#include "app/AppInit.h" // GetAppOptionText
#include "cas/SubsetBindings.h"
#include "cas/cTSMaterialCatalog.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cGZPersistDirectoryWatcher.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/GameAllocator.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "sg/cDataListExtension.h"
#include "sg/cEventChannel.h"
#include "sg/cEventHandlerCinematics.h"
#include "sg/cLightRefNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cResourceNode.h"
#include "sg/SgSystemService.h" // the scene system's cell
#include "sg/cShapeRefNode.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <cstring>
#include <memory>
#include <new>

using namespace object_assets;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cILight;
using nGZSceneGraph::cICompositionTreeNode;

namespace {

using SegmentRef = cRZAutoRefCount<cIGZPersistDBSegment>;
using SegmentList = std::vector<SegmentRef, GZServiceAllocator<SegmentRef>>;

constexpr uint32_t kReferenceListType = 0xac506764;    // '3IDR', the keys a resource refers to (cTSPersistResKeyList)
constexpr uint32_t kReferenceListMarker = 0xdeadbeef;  // its first word
constexpr uint32_t kObjectDefinitionType = 0x4f424a44; // 'OBJD'
constexpr uint32_t kPackageNameType = 0x4e524546;      // 'NREF', the name of the package a definition comes from
constexpr uint32_t kPrivateGroup = 0xffffffff;         // stands for the group of the package a key is in

constexpr uint32_t kSerialRecordIid = 0xc56b8f08;     // cIGZPersistDBSerialRecord
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;  // cIGZPersistResource
constexpr uint32_t kGroupTranslationClass = 0xedbf32a7; // cTSPersistGroupIDTranslation
constexpr uint32_t kObjectGuidField = 0xca;
constexpr uint32_t kPreviewSize = 300;

constexpr uint32_t kStringTableType = 0x53545223;     // 'STR#'

// An object's string tables, by what they name.
constexpr uint32_t kModelTable = 0x85;
constexpr uint32_t kEffectTable = 0x8f;
constexpr uint32_t kSceneTable = 0x97;
constexpr uint32_t kSoundTable = 0x4132;
constexpr uint32_t kAnimationTables[] = {0x81, 0x82, 0x86, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x9a, 0x99, 0x91,
                                         0x92, 0x190, 0x191, 0x192, 0x193, 0x194, 0x195, 0x196, 0x197, 0x198}; // 0xdbc150
constexpr uint32_t kInteractionAnimationTable = 0x83;

// The packages of a resource group.
SegmentList SegmentsOf(cITSPersistSystem *persist, uint32_t group)
{
    SegmentList segments;
    persist->GetSegmentsForGroup(group, &segments);
    return segments;
}

// The name of the segment's file, without its directory and extension.
cRZString FileNameOf(cIGZPersistDBSegment *segment)
{
    cRZString path;
    segment->GetPath(path);
    return cRZString(*cRZFileName(path).GetName());
}

// The words of a reference list record, for `group` instead of the private one: the marker, the version, the count and for
// each key its type, group and instance, and from version 2 on its resource. False when the record is no such list.
bool ReadReferenceList(cIGZPersistDBSerialRecord *stream, uint32_t group, std::unique_ptr<uint32_t[]> *words, uint32_t *wordCount)
{
    uint32_t marker = 0, count = 0;
    int32_t version = 0;
    stream->GetFieldUint32(&marker);
    if (marker != kReferenceListMarker) return false;
    stream->GetFieldSint32(&version);
    stream->GetFieldUint32(&count);

    const bool hasResource = version >= 2;
    *wordCount = 3 + count * (hasResource ? 4 : 3);
    words->reset(new uint32_t[*wordCount]);
    uint32_t *next = words->get();
    *next++ = marker;
    *next++ = static_cast<uint32_t>(version);
    *next++ = count;
    for (uint32_t i = 0; i < count; ++i) {
        stream->GetFieldUint32(next++); // the type
        stream->GetFieldUint32(next);
        if (*next == kPrivateGroup) *next = group;
        ++next;
        stream->GetFieldUint32(next++); // the instance
        if (hasResource) stream->GetFieldUint32(next++);
    }
    return true;
}

// Copies the reference list `key` of `source` to `targetKey`, the private group in it replaced by `group`.
bool CopyReferenceList(cIGZPersistDBSegment *source, const cGZPersistResourceKey &key, cIGZDBSegmentPackedFile *target,
                       const cGZPersistResourceKey &targetKey, uint32_t group)
{
    constexpr uint32_t kRead = 1;
    cRZAutoRefCount<cIGZPersistDBRecord> record;
    if (!source->OpenRecord(key, record.AsOut(), kRead)) return false;
    cRZAutoRefCount<cIGZPersistDBSerialRecord> stream;
    record->QueryInterface(kSerialRecordIid, stream.AsPPVoid());

    std::unique_ptr<uint32_t[]> words;
    uint32_t wordCount = 0;
    const bool read = ReadReferenceList(stream.Get(), group, &words, &wordCount);
    if (read) target->WriteRecordData(&targetKey.type, words.get(), wordCount * sizeof(uint32_t));
    record->Close();
    return read;
}

// Copies a record's stored bytes, compressed ones as they are.
void CopyStoredRecord(cIGZPersistDBSegment *segment, cIGZDBSegmentPackedFile *source, const cGZPersistResourceKey &key,
                      cIGZDBSegmentPackedFile *target, const cGZPersistResourceKey &targetKey)
{
    const uint32_t fullSize = segment->GetRecordSize(key);
    uint32_t storedSize = source->GetRecordStoredSize(&key.type);
    const bool compressed = source->IsRecordCompressed(&key.type);
    const std::unique_ptr<uint8_t[]> data(new uint8_t[storedSize]);
    source->ReadRecordData(&key.type, data.get(), &storedSize);
    target->WriteRecordData(&targetKey.type, data.get(), storedSize);
    target->SetRecordFullSize(&targetKey.type, compressed, fullSize);
}

// The model a model's data names as its thumbnail's; null when the data is of another kind or empty.
const char *ThumbnailModelOf(nGZSceneGraph::cIDataListExtension *list)
{
    if (!list->GetListName() || !cRZString("thumbnailExtension").IsEqual(list->GetListName(), true)) return nullptr;
    return list->GetCount() != 0 ? list->GetItemName(0) : nullptr;
}

struct CollectorVTables {
    const void *primary;
    const void *collector;
    const void *message;
    CollectorVTables()
    {
        const cTSObjectAssetCollector sample;
        const cITSObjectAssetCollector *const collectorFace = &sample;
        const cIGZMessageTarget2 *const messageFace = &sample;
        std::memcpy(&primary, &sample, sizeof(primary));
        std::memcpy(&collector, collectorFace, sizeof(collector));
        std::memcpy(&message, messageFace, sizeof(message));
    }
};

const CollectorVTables &OwnVTables()
{
    static const CollectorVTables tables;
    return tables;
}

} // namespace

const void *cTSObjectAssetCollector::OwnVTable() { return OwnVTables().primary; }
const void *cTSObjectAssetCollector::OwnCollectorVTable() { return OwnVTables().collector; }
const void *cTSObjectAssetCollector::OwnMessageVTable() { return OwnVTables().message; }

// ---- the class ----

// 0x37f430 (1519 B).
cTSObjectAssetCollector::cTSObjectAssetCollector() = default;

// 0x384950 (88 B).
cITSObjectAssetCollector *__cdecl cTSObjectAssetCollector::Create() { return new (std::nothrow) cTSObjectAssetCollector; }

// 0x389020 (27 B).
bool cTSObjectAssetCollector::QueryInterface(uint32_t, void **out)
{
    *out = static_cast<cITSObjectAssetCollector *>(this);
    AddRef();
    return true;
}

// 0x385770 (405 B).
bool cTSObjectAssetCollector::Init()
{
    mObjectModule = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable());
    mObjectDefinitions = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
    mPersist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    mMaterialCatalog = CachedService<cITSMaterialCatalog, ts2_rva_10faf7c, cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid>();
    mResources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    mMaterials = GetCachedQueriedObject();
    mSceneSystem = CachedService<nTSSG::cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    return true;
}

// 0x389770 (158 B).
bool cTSObjectAssetCollector::Shutdown()
{
    mObjects.clear();
    mObjectModule = nullptr;
    mObjectDefinitions = nullptr;
    mMaterialCatalog = nullptr;
    mPersist = nullptr;
    if (mWatcher) {
        mWatcher->Shutdown();
        mWatcher = nullptr;
    }
    return true;
}

// 0x3895f0 (372 B).
void cTSObjectAssetCollector::WatchDirectory(const char *directory)
{
    constexpr uint32_t kSizeOrTimeChanged = 0x18; // FILE_NOTIFY_CHANGE_SIZE, FILE_NOTIFY_CHANGE_LAST_WRITE
    if (mWatcher) {
        mWatcher->Shutdown();
        mWatcher = nullptr;
    }
    cRZAutoRefCount<cIGZPersistDirectoryWatcher> watcher;
    GZCOM()->GetClassObject(cIGZPersistDirectoryWatcher::kClassId, cIGZPersistDirectoryWatcher::kIID, watcher.AsPPVoid());
    if (watcher) {
        cRZString path(directory);
        watcher->Init();
        watcher->SetTarget(this);
        watcher->SetDirectory(&path, kSizeOrTimeChanged, 0);
        watcher->Start();
    }
    mWatcher = watcher;
}

// 0x384500 (38 B).
bool cTSObjectAssetCollector::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2Standard *>(message)->GetType() != cGZPersistDirectoryWatcher::kChangedMessage) return false;
    mUpdateRequested = true;
    return true;
}

// 0x387260 (121 B).
void cTSObjectAssetCollector::Report()
{
    ReportNames(&mModelNames);
    ReportNames(&mMaterialNames);
    ReportNames(&mAnimationNames);
    ReportNames(&mTextureNames);
    ReportNames(&mEffectNames);
    ReportNames(&mListedSoundNames);
    ReportNames(&mSoundNames);
    ReportNames(&mSceneNames);
}

// 0x37fcc0 (1147 B): the members, last first.
cTSObjectAssetCollector::~cTSObjectAssetCollector() noexcept = default;

// 0x381410 (899 B).
void cTSObjectAssetCollector::Clear()
{
    mObjects.clear();

    mPackages.clear();
    mSourceDirectories.clear();
    mDesignModeDirectories.clear();
    mLightingDirectories.clear();
    mFoundLightingDirectories.clear();
    mAudioDirectories.clear();
    mFoundAudioDirectories.clear();

    mModelNames.clear();
    mModels.clear();
    mAttachedModels.clear();
    mShapes.clear();
    mLights.clear();
    mMaterialNames.clear();
    mMaterialEntries.clear();
    mTextureNames.clear();
    mAnimationNames.clear();
    mAnimations.clear();
    mEffectNames.clear();
    mSoundNames.clear();
    mListedSoundNames.clear();
    mSceneNames.clear();
    mScenes.clear();

    mEffectFiles.clear();
    mEffectMaterials.clear();
    mEffectTextures.clear();
    mAudioFiles.clear();
    mIdentifiers.clear();
}

// 0x384530 (570 B).
void cTSObjectAssetCollector::SetObject(CollectedObject *object, cITSObjectSelector *selector)
{
    object->mNameGroup = -1;
    object->mSelector = selector;
    object->mGroup = GroupOf(selector);
    if (object->mGroup == 0) return;
    const SegmentList packages = SegmentsOf(mPersist.Get(), object->mGroup);
    if (packages.empty()) return;

    cRZString name = FileNameOf(packages.front().Get());
    const int32_t dot = name.Find(".", 0, false);
    if (dot != -1) name.mString.resize(static_cast<uint32_t>(dot));
    object->mNameGroup = static_cast<int32_t>(mPersist->GetGroupIdForPath(&name));
}

// ---- the names listed for the objects, and what they name ----

// 0x3853c0 (419 B).
void cTSObjectAssetCollector::ReadStrings(const CollectedObject *object, uint32_t instance, std::vector<cRZString> *out)
{
    const cGZPersistResourceKey key{kStringTableType, GroupOf(object->mSelector.Get()), instance, 0};
    cRZAutoRefCount<cITSStringSet> strings;
    if (!static_cast<uint8_t>(mPersist->GetResource(&key.type, cITSStringSet::kIid, strings.AsPPVoid(), 0, 0))) return;
    const int32_t count = static_cast<int32_t>(strings->GetStringCount(0));
    cRZString text;
    for (int32_t i = 1; i <= count; ++i) {
        strings->GetStringInto(&text, static_cast<uint32_t>(i), 0);
        if (!text.IsEmpty()) out->push_back(text);
    }
}

// 0x385190 (557 B).
void cTSObjectAssetCollector::AddStrings(const CollectedObject *object, uint32_t instance, NameSet *names)
{
    std::vector<cRZString> strings;
    ReadStrings(object, instance, &strings);
    AddNames(&strings, names);
}

// 0x384d30 (190 B).
void cTSObjectAssetCollector::AddStringLists(const CollectedObject *object, uint32_t instance, NameSet *names)
{
    std::vector<cRZString> lists;
    ReadStrings(object, instance, &lists);
    AddNameLists(&lists, names);
}

// 0x382c80 (21 B).
void cTSObjectAssetCollector::ListModels(const CollectedObject *object) { AddStrings(object, kModelTable, &mModelNames); }
// 0x382660 (24 B).
void cTSObjectAssetCollector::ListEffects(const CollectedObject *object) { AddStrings(object, kEffectTable, &mEffectNames); }
// 0x3823f0 (24 B).
void cTSObjectAssetCollector::ListScenes(const CollectedObject *object) { AddStrings(object, kSceneTable, &mSceneNames); }
// 0x382ef0 (24 B).
void cTSObjectAssetCollector::ListSounds(const CollectedObject *object) { AddStrings(object, kSoundTable, &mListedSoundNames); }

// 0x3817a0 (432 B).
void cTSObjectAssetCollector::ListAnimations(const CollectedObject *object)
{
    for (const uint32_t table : kAnimationTables) AddStringLists(object, table, &mAnimationNames);

    std::vector<cRZString> names;
    AppendWalkAnimationNames(GroupOf(object->mSelector.Get()), &names, nullptr);
    AddNames(&names, &mAnimationNames);

    NameSet interactions;
    AddStringLists(object, kInteractionAnimationTable, &interactions);
    for (const cRZString &interaction : interactions) {
        names.clear();
        AppendInteractionAnimationNames(&interaction, &names);
        AddNames(&names, &mAnimationNames);
    }
}

// 0x386020 (418 B).
bool cTSObjectAssetCollector::FindModel(const cRZString *name, uint32_t iid, void **out)
{
    const cRZString modelName = WithSuffix(*name, "_cres");
    if (_stricmp(modelName.ToChar(), "nomodel_cres") == 0) return false;
    cRZAutoRefCount<cICompositionTreeNode> model;
    mResources->GetResource(KeyOfName(modelName, nGZSceneGraph::cResourceNode::kClassId), cICompositionTreeNode::kIid,
                            model.AsPPVoid(), 0, 0);
    return model && model->QueryInterface(iid, out);
}

// 0x380700 (551 B).
void cTSObjectAssetCollector::AddDistantModels(const CollectedObject *)
{
    constexpr int32_t kDistantLevel = 90;
    std::vector<cRZString> found;
    cRZAutoRefCount<nGZSceneGraph::cIResourceNode> model;
    for (const cRZString &name : mModelNames) {
        cRZString distantName;
        distantName.Sprintf("%sLOD%d", name.ToChar(), kDistantLevel);
        if (FindModel(&distantName, nGZSceneGraph::cIResourceNode::kIid, model.AsPPVoid())) found.push_back(distantName);
    }
    AddNames(&found, &mModelNames);
}

// 0x385e90 (395 B).
void cTSObjectAssetCollector::CollectModels(const CollectedObject *)
{
    for (const cRZString &name : mModelNames) {
        cRZAutoRefCount<nGZSceneGraph::cIResourceNode> model;
        if (!FindModel(&name, nGZSceneGraph::cIResourceNode::kIid, model.AsPPVoid())) continue;
        if (!mModels.insert(model).second) continue;
        CollectShapes(model.Get(), &mShapes);
        CollectLights(model.Get(), &mLights);
    }
}

// 0x3861d0 (844 B).
void cTSObjectAssetCollector::CollectAttachedModels(const CollectedObject *)
{
    for (const cRZAutoRefCount<nGZSceneGraph::cIResourceNode> model : mModels) { // a reference held for the walk
        cRZAutoRefCount<cICompositionTreeNode> node;
        if (!model->QueryInterface(cICompositionTreeNode::kIid, node.AsPPVoid())) continue;
        nGZSceneGraph::cIExtension *extension = node->GetFirstExtension();
        while (extension) {
            cRZAutoRefCount<nGZSceneGraph::cIDataListExtension> list;
            const char *name = nullptr;
            if (extension->QueryInterface(nGZSceneGraph::cIDataListExtension::kIid, list.AsPPVoid())) name = ThumbnailModelOf(list.Get());
            if (name && mResources) {
                cRZAutoRefCount<nGZSceneGraph::cIResourceNode> attached;
                const cGZPersistResourceKey key = KeyOfName(WithSuffix(cRZString(name), "_cres"), nGZSceneGraph::cResourceNode::kClassId);
                if (static_cast<uint8_t>(mResources->GetResource(key, nGZSceneGraph::cIResourceNode::kIid, attached.AsPPVoid(), 0, 0)))
                    mAttachedModels.insert(attached);
            }
            extension = extension->GetNext();
        }
    }
}

// 0x385c90 (503 B).
void cTSObjectAssetCollector::CollectScenes(const CollectedObject *object)
{
    for (const cRZString &name : mSceneNames) {
        cRZAutoRefCount<nGZSceneDBAnim::cICinematicScene> scene;
        const cGZPersistResourceKey key = KeyOfName(WithSuffix(name, "_cine"), nGZSceneDBAnim::cCinematicScene::kTypeId);
        if (!static_cast<uint8_t>(mResources->GetResource(key, nGZSceneDBAnim::cCinematicScene::kIid, scene.AsPPVoid(), 0, 0)))
            continue;
        mScenes.push_back(scene);
        AddSceneAnimations(object, scene.Get());
    }
}

// 0x385910 (883 B).
void cTSObjectAssetCollector::CollectAnimations(const CollectedObject *)
{
    constexpr uint32_t kReachTarget = 3;
    if (!mSceneSystem) return;
    std::vector<cRZString> missing, jigs;
    for (const cRZString &name : mAnimationNames) {
        cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource> animation;
        if (!mSceneSystem->FindAnimation(name.ToChar(), animation.AsPPVoid(), true)) {
            missing.push_back(name);
            continue;
        }
        mAnimations.push_back(animation);
        if (!animation->FindTargetByKindConst(kReachTarget, 0)) continue;
        cRZString jigName;
        JigAnimationName(&name, &jigName);
        cRZAutoRefCount<nGZSceneDBAnim::cIAnimResource> jig;
        if (mSceneSystem->FindAnimation(jigName.ToChar(), jig.AsPPVoid(), true)) {
            jigs.push_back(jigName);
            mAnimations.push_back(jig);
        }
    }
    RemoveNames(&missing, &mAnimationNames);
    AddNames(&jigs, &mAnimationNames);
}

// 0x389050 (764 B).
void cTSObjectAssetCollector::ReadEffectsConfiguration(const cRZString *fileName)
{
    cRZIniFile configuration;
    cRZString path;
    appinit::GetAppOptionText(kPackDirectoryOption, &path, 1, 0, -1);
    path += fileName->ToChar();
    if (!cRZFile::PathExists(path)) return;
    configuration.SetPath(path);
    configuration.ForEachKey(cRZString("EffectFiles"), &AddListedKey, &mEffectFiles);
    configuration.ForEachKey(cRZString("EffectMaterials"), &AddListedKey, &mEffectMaterials);
    configuration.ForEachKey(cRZString("EffectTextures"), &AddListedKey, &mEffectTextures);
    configuration.ForEachKey(cRZString("AudioFiles"), &AddListedKey, &mAudioFiles);
}

// ---- what the listed models, scenes and animations use ----

// 0x380930 (426 B).
void cTSObjectAssetCollector::CollectLights(cICompositionTreeNode *node, LightSet *lights)
{
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        cRZAutoRefCount<nGZSceneGraph::cILightRefNode> lightNode;
        if (child->QueryInterface(nGZSceneGraph::cILightRefNode::kIid, lightNode.AsPPVoid())) {
            const cRZAutoRefCount<cILight> light(lightNode->GetLight());
            if (light) lights->insert(light);
        }
        CollectLights(child, lights);
    }
}

// 0x380ae0 (466 B).
void cTSObjectAssetCollector::CollectShapes(cICompositionTreeNode *node, ShapeSet *shapes)
{
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> shapeNode;
        if (child->QueryInterface(nGZSceneGraph::cIShapeRefNode::kIid, shapeNode.AsPPVoid())) {
            const nGZSceneGraph::cShapeRange range = shapeNode->GetShapes();
            for (cIShape **shape = range.mFirst; shape != range.mEnd; ++shape) {
                const cRZAutoRefCount<cIShape> held(*shape);
                held->LoadNamedParts();
                shapes->insert(held);
            }
        }
        CollectShapes(child, shapes);
    }
}

// 0x381960 (1339 B).
void cTSObjectAssetCollector::AddSceneAnimations(const CollectedObject *, nGZSceneDBAnim::cICinematicScene *scene)
{
    if (!scene) return;
    const uint32_t takes = scene->GetUnidentified2c();
    for (uint32_t take = 1; take <= takes; ++take) {
        cRZString name;
        if (takes > 1)
            name.Sprintf("%s-%1d", scene->GetSceneName(), take);
        else
            name = scene->GetSceneName();
        mAnimationNames.insert(name);
    }

    const int32_t actors = scene->Count();
    for (int32_t actor = 0; actor < actors; ++actor) {
        const char *const text = scene->GetAutoAnimList(actor);
        if (!text) continue;
        cRZString list(text);
        while (!list.IsEmpty()) {
            cRZString name;
            list.SplitAt(',', name);
            rzini::TrimBoth(name);
            if (!name.IsEmpty()) mAnimationNames.insert(name);
        }
    }
}

void cTSObjectAssetCollector::AddEventProperties(int32_t eventKind, const char *property, NameSet *names)
{
    for (const auto &animation : mAnimations) {
        auto *const events = static_cast<nGZSceneDBAnim::cIEventKeyList *>(animation->EventChannelConst());
        if (!events) continue;
        const int32_t count = static_cast<int32_t>(events->Count());
        for (int32_t i = 0; i < count; ++i) {
            auto *const event = static_cast<nGZSceneDBAnim::cIEventKey *>(events->GetAt(i));
            if (!event || event->GetValue() != eventKind) continue;
            cRZString name;
            event->GetProperty(property, &name);
            if (!name.IsEmpty()) names->insert(name);
        }
    }
}

// 0x382410 (588 B).
void cTSObjectAssetCollector::CollectEffects(const CollectedObject *)
{
    AddEventProperties(nTSSG::cEventHandlerCinematics::kEffectKey, "effectName", &mEffectNames);
}

// 0x382ca0 (590 B).
void cTSObjectAssetCollector::CollectSounds(const CollectedObject *)
{
    AddEventProperties(nTSSG::cEventHandlerCinematics::kSoundKey, "sound_name", &mSoundNames);
}

// 0x382680 (800 B).
void cTSObjectAssetCollector::CollectObjectMaterials(const CollectedObject *object)
{
    if (!mMaterialCatalog || !object->mSelector) return;
    MaterialList materials{};
    mMaterialCatalog->GetByGroup(&materials, static_cast<uint32_t>(object->mSelector->GetGUID()), nullptr, nullptr, nullptr);
    for (void **item = materials.mFirst; item != materials.mLast; ++item) {
        auto *const material = static_cast<cITSModelMaterialEntry *>(*item);
        mMaterialEntries.insert(cRZAutoRefCount<cITSModelMaterialEntry>(material));
        mEffectMaterials.insert(cRZString(material->GetMaterialBase()->GetName()));
    }
    materials.ReleaseAndFree();
}

// 0x3829b0 (706 B).
void cTSObjectAssetCollector::CollectMaterials(const CollectedObject *)
{
    for (const auto &shape : mShapes) {
        for (nTSCASCore::SubsetBindings bindings(shape.Get()); !bindings.AtEnd(); bindings.Next()) {
            const cRZString name(mMaterials->GetInfo(static_cast<int32_t>(bindings.Get().mMaterial)).name);
            if (!name.IsEmpty() && mEffectMaterials.count(name) == 0) mMaterialNames.insert(name);
        }
    }
}

// 0x382f90 (602 B).
void cTSObjectAssetCollector::CollectTextures(const CollectedObject *, const cIGZString *materialName, bool effectMaterial)
{
    const nGZSceneGraph::ShapeMaterialHandle handle(materialName->ToChar());
    auto *const material = static_cast<nGZSceneGraph::cIMaterialDefinition *>(mMaterials->GetInfo(handle.mIndex).material);
    const uint32_t count = material->CountTextures();
    for (uint32_t i = 0; i < count; ++i) {
        const cRZString name(material->GetTextureName(i));
        if (!name.IsEmpty()) {
            if (effectMaterial)
                mEffectTextures.insert(name);
            else if (mEffectTextures.count(name) == 0)
                mTextureNames.insert(name);
        }
    }
}

// 0x382f10 (118 B).
void cTSObjectAssetCollector::CollectAllTextures(const CollectedObject *object)
{
    if (!mMaterials) return;
    for (const cRZString &material : mMaterialNames) CollectTextures(object, &material, false);
    for (const cRZString &material : mEffectMaterials) CollectTextures(object, &material, true);
}

void cTSObjectAssetCollector::CollectAssets(const CollectedObject *object)
{
    ListModels(object);
    ListAnimations(object);
    ListEffects(object);
    ListSounds(object);
    ListScenes(object);
    CollectObjectMaterials(object);
    AddDistantModels(object);
    CollectScenes(object);
    CollectModels(object);
    CollectAttachedModels(object);
    CollectMaterials(object);
    CollectAllTextures(object);
    CollectAnimations(object);
    CollectEffects(object);
    CollectSounds(object);
}

// 0x3872e0 (36 B).
void cTSObjectAssetCollector::ReportNames(const NameSet *names)
{
    for ([[maybe_unused]] const cRZString &name : *names) {
    }
}

// ---- writing the package ----

// 0x3834b0 (441 B).
void cTSObjectAssetCollector::CopyTranslatedPackages(const CollectedObject *object, cITSPersistDBSegment *target)
{
    cRZAutoRefCount<cITSPersistGroupIDTranslation> translation;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kGroupTranslationClass, cITSPersistGroupIDTranslation::kIid, translation.AsPPVoid())))
        return;
    translation->SetGroupTranslation(object->mGroup, target->GetSegmentGroup());
    for (const SegmentRef &package : SegmentsOf(mPersist.Get(), object->mGroup)) {
        cRZString path;
        package->GetPath(path); // asked for and not used
        cITSPersistKeyTranslation *const keys = translation->GetKeyTranslation();
        mPersist->CopySegmentResources(target->GetPersistDBSegment(), package.Get(), keys, nullptr);
    }
}

// 0x380d90 (1661 B).
bool cTSObjectAssetCollector::CopyObjectPackages(const CollectedObject *object, cITSPersistDBSegment *target)
{
    cRZAutoRefCount<cIGZDBSegmentPackedFile> targetFile;
    if (!target->QueryInterface(cIGZDBSegmentPackedFile::kIid, targetFile.AsPPVoid())) return false;
    const uint32_t group = static_cast<uint32_t>(object->mNameGroup);
    const SegmentList packages = SegmentsOf(mPersist.Get(), object->mGroup);
    if (packages.empty()) return false;

    for (const SegmentRef &package : packages) {
        cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
        if (!package->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) continue;
        const cRZString packageName = FileNameOf(package.Get());
        cIGZPersistResourceKeyList keys;
        package->GetResourceKeyList(&keys, nullptr);
        for (const cGZPersistResourceKey &key : keys) {
            cGZPersistResourceKey targetKey = key;
            if (targetKey.group == kPrivateGroup) targetKey.group = group;
            if (key.type == kReferenceListType) {
                // ORIGINAL-BUG: 0x3812dc, 0x3812f4: the package is left open.
                if (!CopyReferenceList(package.Get(), key, targetFile.Get(), targetKey, group)) return false;
            } else {
                CopyStoredRecord(package.Get(), file.Get(), key, targetFile.Get(), targetKey);
            }
            if (targetKey.type == kObjectDefinitionType) {
                targetKey.type = kPackageNameType;
                targetFile->WriteRecordData(&targetKey.type, packageName.ToChar(), packageName.Strlen());
            }
        }
        package->Close();
    }
    return true;
}

// 0x384770 (477 B).
bool cTSObjectAssetCollector::FindLeadDefinition(cIGZPersistDBSegment *segment, int32_t *guid, cGZPersistResourceKey *key)
{
    cRZAutoRefCount<cIGZPersistResource> resource;
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    for (const cGZPersistResourceKey &candidate : keys) {
        if (candidate.type != kObjectDefinitionType) continue;
        auto *const resources = static_cast<cIGZPersistResourceManager *>(mPersist->GetResourceManager());
        cRZAutoRefCount<cITSObjectDefinition> definition;
        if (!resources->GetPrivateResource(candidate, kPersistResourceIid, resource.AsPPVoid(), 0, 0)) continue;
        if (!resource->QueryInterface(cEdithObjectDefinition::kInterfaceId, definition.AsPPVoid())) continue;
        if (!definition->IsSingleTile() && !definition->IsMultiTileLead()) continue;
        if (key) *key = candidate;
        if (guid) *guid = definition->GetField(kObjectGuidField);
        return true;
    }
    return false;
}

// 0x38b120 (247 B).
void cTSObjectAssetCollector::SaveMaterials(cIGZPersistDBSegment *segment)
{
    for (const auto &entry : mMaterialEntries) {
        cRZAutoRefCount<cITSModelMaterialEntryBase> material;
        if (entry->QueryInterface(cTSMaterialBase::kIid, material.AsPPVoid())) mResources->SaveResource(material->GetKey(), segment);
    }
}

// 0x384b50 (467 B).
bool cTSObjectAssetCollector::WritePicture(const CollectedObject *object, const cIGZString *directory, const cIGZString *name)
{
    cRZAutoRefCount<cITSCustomContentSupport> customContent;
    QueryServiceInto<cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid>(customContent.AsPPVoid());
    if (!customContent) return false;

    mPictureName.Sprintf("%s.jpg", name->ToChar());
    cRZString path(*directory);
    path += mPictureName.ToChar();

    cRZAutoRefCount<cITSUIServiceManager> services;
    QueryServiceInto<cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid>(services.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!services || !services->GetService3()) return false;
    auto *const thumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());
    return thumbnails->RenderScaledPreview(object->mSelector.Get(), nullptr, nullptr, kPreviewSize, kPreviewSize, cIGZBuffer::kIid,
                                           picture.AsPPVoid()) &&
           customContent->WriteFramedPicture(picture.Get(), &path);
}
