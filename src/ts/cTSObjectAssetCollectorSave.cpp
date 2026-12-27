// cTSObjectAssetCollector: the files, effects, lights, shapes and textures an object uses, saved to its package (see the
// header). RVAs are 1.18.0.187.
#include "app/AppInit.h" // GetAppOptionText
#include "app/cTSWinCheatConsole.h" // WriteTextFileLine
#include "gz/CommandParser.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"
#include "rz/cRZTextFile.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cTextureManager.h" // ResolveResourceName
#include "ts/cTSEffectsParser.h"
#include "ts/cTSObjectAssetCollector.h"
#include "ts/cTSPersistDBSegmentT.h"

using namespace object_assets;
using nGZSceneGraph::cILight;
using nGZSceneGraph::cISGResource;
using nGZSceneGraph::cIShape;

namespace {

constexpr uint32_t kSoundGroup = 0x0b8ab3cd;
constexpr uint32_t kSoundDataGroup = 0xeb8ab356; // track settings and hit lists
constexpr uint32_t kLightingType = 0xadee8d84;   // a model's lighting file (.nlo)
constexpr uint32_t kPrivateGroup = 0xffffffff;   // stands for the group of the package a key is in

constexpr uint32_t kEffectsParserClass = 0xa956ad14;     // cTSEffectsParser
constexpr uint32_t kEffectsCollectionClass = 0xedfa5b9e; // cTSEffectsCollection
constexpr uint32_t kEffectsCollectionIid = 0xc97cf5ce;

cIGZPersistDBSegment *SegmentOf(cITSPersistDBSegment *target)
{
    return static_cast<cIGZPersistDBSegment *>(target->GetPersistDBSegment());
}

// A sound file stored under its name.
void ImportSound(cIGZDBSegmentPackedFile *target, cRZString *path)
{
    cRZFileName file(*path);
    const cRZString name(*file.GetName());
    const uint32_t type = SoundTypeOf(file.GetExtension());
    const cGZPersistResourceKey key{type, type == kSoundType ? kSoundGroup : kSoundDataGroup,
                                    StringKeyParser::Crc24(name.ToChar(), false) | 0xff000000,
                                    StringKeyParser::Crc32(name.ToChar(), true)};
    target->ImportFile(&key.type, path);
}

// Runs an effects script. False when it has a mistake.
bool RunScript(nGZCommandParser::cIBaseParser *parser, const char *path)
{
    try {
        parser->RunFile(path, 0);
        return true;
    } catch (const nGZCommandParser::cError &) {
        return false;
    }
}

cRZString NameInGroup(const cRZString &name, uint32_t group)
{
    cRZString resolved;
    nGZSceneGraph::ResolveResourceName(&resolved, name.ToChar(), group, nullptr);
    return resolved;
}

// Renames the resource and writes it to `target`.
void SaveAs(cISGResource *resource, const cRZString &name, cITSPersistDBSegment *target)
{
    resource->AssignAndSubmit(name.ToChar(), SegmentOf(target));
    resource->SetFlag(true);
    resource->SubmitKeyToService();
}

} // namespace

// 0x38a5c0 (468 B).
void cTSObjectAssetCollector::SaveObjects(cITSPersistDBSegment *target)
{
    if (mObjects.empty()) return;
    if (mObjects.size() == 1) {
        if (mObjects.front().mGroup == 0) return;
        CopyTranslatedPackages(&mObjects.front(), target);
    } else {
        for (const CollectedObject &object : mObjects)
            if (object.mGroup != 0 && !CopyObjectPackages(&object, target)) return;
    }

    const cRZAutoRefCount<cIGZPersistDBSegment> segment(SegmentOf(target));
    segment->Flush();
    cGZPersistResourceKey key{};
    if (!FindLeadDefinition(segment.Get(), nullptr, &key)) return;
    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (!segment->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) return;
    uint32_t size = segment->GetRecordSize(key);
    std::vector<char> definition(size);
    segment->ReadRecord(key, definition.data(), &size);
    segment->DeleteRecord(key);
    file->Compact();
    segment->WriteRecord(key, definition.data(), size);
    segment->Flush();
}

// 0x386680 (1199 B).
void cTSObjectAssetCollector::SaveAudioFiles(cIGZPersistDBSegment *target)
{
    if (mAudioFiles.empty()) return;
    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (!target->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) return;
    cRZString directory;
    appinit::GetAppOptionText(kPackDirectoryOption, &directory, 1, 0, -1);
    for (const cRZString &name : mAudioFiles) {
        cRZString path(directory);
        path.mString += name.mString;
        if (cRZFile::PathExists(path)) ImportSound(file.Get(), &path);
    }
}

// 0x38a0f0 (1135 B).
void cTSObjectAssetCollector::SaveAudioDirectories(cIGZPersistDBSegment *target)
{
    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (!target->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) return;
    for (const cRZString &directory : mFoundAudioDirectories) {
        DirectoryScan scan(&directory, false, false, false);
        const cRZString anyFile("*.*");
        scan.SetPattern(&anyFile, true);
        const uint32_t count = scan.mCount;
        for (uint32_t i = 0; i < count; ++i) {
            const dscan::Entry *const entry = scan.EntryAt(i);
            if (!entry) continue;
            cRZString path;
            entry->FullPath(&path);
            ImportSound(file.Get(), &path);
        }
    }
}

// 0x38aa40 (1053 B).
void cTSObjectAssetCollector::SaveLightingFiles(cITSPersistDBSegment *target)
{
    if (mModelNames.empty()) return;
    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (!target->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) return;
    cGZPersistResourceKey key{kLightingType, kPrivateGroup, 0, 0};
    uint32_t nextInstance = 1;
    for (const cRZString &model : mModelNames) {
        for (const cRZString &directory : mFoundLightingDirectories) {
            cRZString path;
            path.mString = directory.mString + model.mString + ".nlo";
            if (!cRZFile::PathExists(path)) continue;
            key.instance = nextInstance++;
            file->ImportFile(&key.type, &path);
            break;
        }
    }
}

// 0x383670 (1171 B).
bool cTSObjectAssetCollector::WriteEffectsScript(const cRZString *path)
{
    constexpr uint32_t kWrite = 2, kCreateAlways = 1;
    if (mEffectFiles.empty()) return false;
    cRZTextFile file(path->ToChar());
    if (!file.Open(kWrite, kCreateAlways, 0)) return false;
    appdebugger::WriteTextFileLine(&file, cRZString("version 5"));

    uint32_t id = 0;
    GZCOM()->CreateGuid(&id);
    cRZString line;
    line.Sprintf("resource %u %s", id, mEffectFiles.begin()->ToChar());
    appdebugger::WriteTextFileLine(&file, line);
    for (const cRZString &effects : mEffectFiles) {
        line.Sprintf("sinclude %s", effects.ToChar());
        appdebugger::WriteTextFileLine(&file, line);
    }
    appdebugger::WriteTextFileLine(&file, cRZString("end"));
    file.Close();
    return true;
}

// 0x3802f0 (1026 B).
void cTSObjectAssetCollector::SaveEffects(cITSPersistDBSegment *target)
{
    if (mEffectFiles.empty()) return;
    cRZString script, packagePath;
    if (!MakeTempPath(&script) || !WriteEffectsScript(&script)) return;
    if (!MakeTempPath(&packagePath)) return;

    cRZAutoRefCount<cGZDBSegmentPackedFile> package(new cGZDBSegmentPackedFile);
    cIGZDBSegmentPackedFile *const packageFile = package.Get();
    cIGZPersistDBSegment *const compiled = package.Get();
    packageFile->Init();
    packageFile->SetPath(packagePath);
    if (!compiled->Open(false, true)) return;
    mResources->AddSegment(compiled);
    mPersist->RegisterSegment(compiled);

    // The parser saves what the script describes to the package.
    cRZAutoRefCount<cITSEffectsParser> parser;
    GZCOM()->GetClassObject(kEffectsParserClass, cITSEffectsParser::kIID, parser.AsPPVoid());
    cRZAutoRefCount<cIGZUnknown> collection;
    GZCOM()->GetClassObject(kEffectsCollectionClass, kEffectsCollectionIid, collection.AsPPVoid());
    parser->Initialise(false);
    parser->SetDescriptions(collection.Get());
    parser->SetResourceManager(mResources.Get());
    parser->SetTargetSegment(compiled);
    if (RunScript(parser.Get(), script.ToChar()))
        mPersist->CopySegmentResources(target->GetPersistDBSegment(), compiled, nullptr, nullptr);
    parser->Shutdown();
    collection = nullptr;
    parser = nullptr;
    compiled->Close();
    packageFile->Shutdown();
    package = nullptr;

    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (!target->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) return;
    file->CopyToFile(&packagePath, nullptr, true, true);
    PathDelete(&packagePath);
    PathDelete(&script);
}

void cTSObjectAssetCollector::SaveCopy(cRZAutoRefCount<cISGResource> &resource, const cRZString &name, uint32_t iid,
                                       cITSPersistDBSegment *target)
{
    const cRZString newName = NameInGroup(name, target->GetSegmentGroup());
    cGZPersistResourceKey key;
    cRZAutoRefCount<cIGZUnknown> copy;
    mResources->GetPrivateResource(*resource->CopyKeyTo(&key), iid, copy.AsPPVoid(), 0, 0);
    copy->QueryInterface(cISGResource::kIid, resource.AsPPVoid());
    SaveAs(resource.Get(), newName, target);
}

// 0x38b2e0 (231 B).
void cTSObjectAssetCollector::SaveModels(cITSPersistDBSegment *target, const uint32_t *group)
{
    SaveNodes(mModels, target, group);
}

// 0x38bc00 (231 B).
void cTSObjectAssetCollector::SaveAttachedModels(cITSPersistDBSegment *target, const uint32_t *group)
{
    SaveNodes(mAttachedModels, target, group);
}

void cTSObjectAssetCollector::SaveNodes(const ResourceNodeSet &nodes, cITSPersistDBSegment *target, const uint32_t *group)
{
    for (const auto &node : nodes) {
        cRZAutoRefCount<cISGResource> resource;
        if (node && node->QueryInterface(cISGResource::kIid, resource.AsPPVoid())) SaveResource(resource.Get(), target, "_cres", group);
    }
}

// 0x38b9d0 (103 B).
void cTSObjectAssetCollector::SaveShapes(cITSPersistDBSegment *target)
{
    for (const auto &shape : mShapes) SaveShape(shape.Get(), target);
}

// 0x38b220 (187 B).
void cTSObjectAssetCollector::SaveMaterialDefinitions(const NameSet *names, cITSPersistDBSegment *target, const uint32_t *group)
{
    if (!mMaterials) return;
    for (const cRZString &name : *names) {
        const nGZSceneGraph::ShapeMaterialHandle handle(name.ToChar());
        auto *const material = static_cast<nGZSceneGraph::cIMaterialDefinition *>(mMaterials->GetInfo(handle.mIndex).material);
        if (cISGResource *const resource = material->GetResourceConst()) SaveResource(resource, target, "_txmt", group);
    }
}

// 0x389b20 (90 B).
void cTSObjectAssetCollector::SaveAnimations(cITSPersistDBSegment *target)
{
    for (const auto &animation : mAnimations)
        if (animation) SaveResource(animation.Get(), target, "_anim", &kObjectResourceGroup);
}

// 0x38a560 (90 B).
void cTSObjectAssetCollector::SaveScenes(cITSPersistDBSegment *target)
{
    for (const auto &scene : mScenes)
        if (scene) SaveResource(scene.Get(), target, "_cine", &kObjectResourceGroup);
}

// 0x38ae60 (700 B).
void cTSObjectAssetCollector::SaveLights(cITSPersistDBSegment *target)
{
    for (const auto &light : mLights) {
        cRZAutoRefCount<cISGResource> resource(light->GetResource());
        const cRZString name(resource->GetName());
        SaveCopy(resource, name, cILight::kIid, target);
    }
}

// 0x38b730 (671 B).
void cTSObjectAssetCollector::SaveShape(cIShape *shape, cITSPersistDBSegment *target)
{
    cRZAutoRefCount<cISGResource> resource(shape->GetResource());
    const cRZString name(resource->GetName());
    nGZSceneGraph::ShapeLodVector lods;
    shape->GetPartLods(&lods);
    for (const int32_t lod : lods) {
        cIGZUnknown *const part = shape->PartObjectAtLod2(static_cast<uint32_t>(lod));
        if (part) SaveGeometry(static_cast<nGZSceneGraph::cIGeometryNode *>(part), target);
    }
    SaveCopy(resource, name, cIShape::kIid, target);
}

// 0x38a7a0 (671 B).
void cTSObjectAssetCollector::SaveGeometry(nGZSceneGraph::cIGeometryNode *geometry, cITSPersistDBSegment *target)
{
    using nGZSceneGraph::cIGeometryDataContainer;
    cRZAutoRefCount<cISGResource> resource;
    geometry->QueryInterface(cISGResource::kIid, resource.AsPPVoid());
    cGZPersistResourceKey key;
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> copy;
    mResources->GetPrivateResource(*resource->CopyKeyTo(&key), nGZSceneGraph::cIGeometryNode::kIid, copy.AsPPVoid(), 0, 0);

    // The copy shares the original's mesh: give it one of its own.
    cRZAutoRefCount<cIGeometryDataContainer> mesh, meshCopy;
    geometry->GetContainer(mesh.AsOut());
    mesh->Clone(cIGeometryDataContainer::kIid, meshCopy.AsPPVoid());
    copy->SetContainer(meshCopy.Get());

    const cRZString name(resource->GetName());
    const cRZString newName = NameInGroup(name, target->GetSegmentGroup());
    copy->QueryInterface(cISGResource::kIid, resource.AsPPVoid());
    SaveAs(resource.Get(), newName, target);
}

// 0x38ba40 (433 B).
void cTSObjectAssetCollector::SaveTextures(const NameSet *names, cITSPersistDBSegment *target, const uint32_t *group)
{
    for (const cRZString &name : *names) {
        cRZAutoRefCount<nGZSceneGraph::cIImageData> image;
        const cGZPersistResourceKey key = KeyOfName(WithSuffix(name, "_txtr"), nGZSceneGraph::cImageData::kClassId);
        if (static_cast<uint8_t>(mResources->GetResource(key, nGZSceneGraph::cIImageData::kIid, image.AsPPVoid(), 0, 0)))
            SaveResource(image->GetResource(), target, "_txtr", group);
    }
}

// 0x38b490 (663 B).
void cTSObjectAssetCollector::SaveResource(cISGResource *resource, cITSPersistDBSegment *target, const char *suffix,
                                           const uint32_t *group)
{
    const cRZString name(resource->GetName());
    cIGZUnknown *const segment = resource->GetSegment();
    SaveAs(resource, NameInGroup(WithSuffix(name, suffix), group ? *group : target->GetSegmentGroup()), target);

    cGZPersistResourceKey key;
    mResources->ForgetResource(*resource->CopyKeyTo(&key));
    resource->AssignAndSubmit(name.ToChar(), segment);
}
