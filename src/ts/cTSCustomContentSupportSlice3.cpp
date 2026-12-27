// cTSCustomContentSupport: preparing a Sim for upload (slot 14), and the steps of preparing a lot (slot 13,
// cTSCustomContentSupportSlice4.cpp) that pack its family and the people in it. RVAs are 1.18.0.187.
#include "ts/cTSCustomContentSupport.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCustomContentSupportUpload.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotCatalog.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistDBSegmentInfo.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUIServiceManager.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

using namespace custom_content;

namespace {

using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::cITSSkinCatalog;
using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSTextureOverlayEntry;

constexpr uint32_t kSkinEntryBaseIid = 0x8c1571d6;
constexpr uint32_t kSkinEntryIid = 0xebcf3e20;
constexpr uint32_t kTextureOverlayIid = 0x2c1fd89d;
constexpr uint32_t kMeshOverlayIid = 0x0c1fe23e;
constexpr uint32_t kSimOutfitType = 0xac598eac;
constexpr uint32_t kSimOutfitIid = 0xac598ea8;
constexpr uint32_t kSegmentInfoClass = 0x51509ded, kSegmentInfoIid = 0x51509de7; // cTSPersistDBSegmentInfo
constexpr uint32_t kGroupTranslationClass = 0xedbf32a7;                          // cTSPersistGroupIDTranslation
constexpr uint32_t kStringSetType = 0x53545223;                                  // 'STR#' resources

constexpr int16_t kCustomContent = 0; // content registry entry
constexpr uint32_t kPetState = 4;     // StateCode

// The thumbnail service (cTSUIThumbnailService) and what tells it which picture of a Sim to make
// (cTSUIThumbnailFactoryCASContext, class 0x4c7eada6, vtable 0xdf53f0), as this code calls them.
enum SimPicture : uint32_t { kBodyPicture = 0xe, kFacePicture = 0xf };
constexpr uint32_t kOutfitSubject = 1; // ui/cITSUIThumbnailFactoryCASContext.h's Subject: an outfit
class SimPictureChoiceView : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void SetPicture(uint32_t picture) = 0; // slot 4 (0x739a30)
};
class SimPictureFlagView : public padslots::PadAfter<SimPictureChoiceView, 1> {
public:
    virtual void SetSubject(uint32_t subject) = 0; // slot 6 (0x739b90): what the Sim shows
};
class SimPictureOutfitView : public padslots::PadAfter<SimPictureFlagView, 11> {
public:
    virtual void SetOutfit(cITSSimOutfitData *outfit) = 0; // slot 18 (0x739ac5)
};
class SimPictureContext : public padslots::PadAfter<SimPictureOutfitView, 15> {
public:
    static constexpr uint32_t kClassId = 0x4c7eada6;
    static constexpr uint32_t kIid = 0x4c7eadaa;
    virtual void SetInstance(uint32_t instance, uint32_t resource) = 0; // slot 34 (0x739aa2): of the key
    virtual const cGZPersistResourceKey *GetKey() = 0;                  // slot 35 (0x237d60): what the picture is kept under
};
class SimThumbnailView : public padslots::PadAfter<cIGZUnknown, 51> {
public:
    // slot 54 (0x7263e8)
    virtual bool GetPicture(SimPictureContext *context, const cGZPersistResourceKey *key, uint32_t iid, void **picture,
                            uint32_t flag) = 0;
};

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// ---- what an outfit is made of ----

// The resource is a part of a Sim, and one somebody made.
bool NamesCreator(const cGZPersistResourceKey &key)
{
    cRZAutoRefCount<cITSSkinEntryBase> part;
    return LoadResource(GetPersistSystem().Get(), key, kSkinEntryBaseIid, part.AsPPVoid()) &&
           !SameKey(*part->GetCreator(), *nTSCASCore::GetZeroResourceKey());
}

void AddResourcePackage(nGZSceneGraph::cISGResource *resource, ContentPackages *packages, const cIGZPersistDBSegment *own)
{
    cGZPersistResourceKey key;
    custom_content::AddCustomPackageOf(resource->CopyKeyTo(&key), packages, own);
}

// The packages of the materials bound to the subsets of the shape's first part, and of the overlays the face's names.
void AddMaterialPackages(nGZSceneGraph::cIShape *shape, ContentPackages *packages, const cIGZPersistDBSegment *own)
{
    using namespace nGZSceneGraph;
    cGeometrySubsetRange range;
    static_cast<cIGeometryNode *>(shape->FirstPartObject2())->GetSubsetNames(&range);
    auto *const subset = static_cast<cIGeometryNameIterator *>(range.mCursor);
    for (; !subset->IsEqual(static_cast<cIGeometryNameIterator *>(range.mEnd)); subset->Next()) {
        const char *const name = shape->MaterialNameOf(subset->Get());
        if (!name) continue;
        cIMaterialManager *const materials = GetCachedQueriedObject();
        const MaterialInfo info = materials->GetInfo(static_cast<int32_t>(materials->FindOrLoad(name)));
        auto *const material = static_cast<cIMaterialDefinition *>(info.material);
        if (!material) continue;
        if (_stricmp(subset->Get(), "face") == 0) custom_content::AddOverlayPackages(material, packages, own);
        AddResourcePackage(material->GetResourceConst(), packages, own);
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCursor) range.mCursor->Release();
}

// The packages of the materials of every shape the node, or the first below it with shapes, shows.
void AddNodeMaterialPackages(cITSPersistSystem *persist, const cGZPersistResourceKey &nodeKey, ContentPackages *packages,
                             const cIGZPersistDBSegment *own)
{
    using namespace nGZSceneGraph;
    cRZAutoRefCount<cICompositionTreeNode> node;
    if (!LoadResource(persist, nodeKey, cICompositionTreeNode::kIid, node.AsPPVoid())) return;
    auto *const shapes = static_cast<cIShapeRefNode *>(ShapeRefOfNodeOrSubtree(node.Get()));
    if (!shapes) return;
    const cShapeRange range = shapes->GetShapes();
    for (cIShape **shown = range.mFirst; shown != range.mEnd; ++shown) {
        cRZAutoRefCount<cIShape> shape;
        cGZPersistResourceKey key;
        if (LoadResource(persist, *(*shown)->GetResource()->CopyKeyTo(&key), cIShape::kIid, shape.AsPPVoid()))
            AddMaterialPackages(shape.Get(), packages, own);
    }
}

void AddPartPackages(cITSPersistSystem *persist, const cGZPersistResourceKey &partKey, ContentPackages *packages,
                     const cIGZPersistDBSegment *own)
{
    custom_content::AddCustomPackageOf(&partKey, packages, own);
    cRZAutoRefCount<cITSSkinEntry> part;
    if (!LoadResource(persist, partKey, kSkinEntryIid, part.AsPPVoid())) return;
    const cGZPersistResourceKey shapeKey = part->GetShapeKey();
    const cGZPersistResourceKey nodeKey = part->GetResourceKey();
    if (shapeKey.instance) custom_content::AddCustomPackageOf(&shapeKey, packages, own);
    if (nodeKey.instance) {
        custom_content::AddCustomPackageOf(&nodeKey, packages, own);
        AddNodeMaterialPackages(persist, nodeKey, packages, own);
    }
    nTSCASCore::MaterialOverrideList overrides; // not counted
    part->GetMaterialOverrides(overrides);
    for (nTSCASCore::cITSSkinMaterialOverride *const material : overrides) {
        const cGZPersistResourceKey key = material->GetResourceKey();
        custom_content::AddCustomPackageOf(&key, packages, own);
    }
}

// The package of an overlay (a texture's or a mesh's entry) when it belongs to the family.
template <class Overlay>
void AddOverlayPackage(Overlay *overlay, const cGZPersistResourceKey &family, ContentPackages *packages,
                       const cIGZPersistDBSegment *own)
{
    if (!SameKey(*overlay->GetFamily(), family)) return;
    const cGZPersistResourceKey key = overlay->GetSkinEntryBase()->GetKey();
    custom_content::AddCustomPackageOf(&key, packages, own);
}

// ---- the XML file ----

void WritePackageFile(cIGZXmlWriter *xml, const cRZString &path)
{
    cRZFileName file(path);
    WriteText(xml, "PackageFile", NameAndExtension(file).ToChar());
}
void WritePackageFile(cIGZXmlWriter *xml, cIGZPersistDBSegment *package)
{
    cRZString path;
    package->GetPath(path);
    WritePackageFile(xml, path);
}

const char *FurName(uint32_t coatFlags)
{
    switch (coatFlags) {
    case 1: return "Smooth";
    case 2: return "Shag";
    case 4: return "Furry";
    case 8: return "Flowing";
    case 0x10: return "Curly";
    default: return "";
    }
}
const char *GenderName(uint32_t genders)
{
    switch (genders) {
    case 1: return "female";
    case 2: return "male";
    default: return "unisex";
    }
}
// Null for an outfit that suits several ages, or none.
const char *AgeName(uint32_t ages)
{
    switch (ages) {
    case nTSCASCore::kAgeToddler: return "toddler";
    case nTSCASCore::kAgeChild: return "child";
    case nTSCASCore::kAgeTeen: return "teen";
    case nTSCASCore::kAgeAdult: return "adult";
    case nTSCASCore::kAgeElder: return "elder";
    case nTSCASCore::kAgeBaby: return "baby";
    case nTSCASCore::kAgeYoungAdult: return "youngadult";
    default: return nullptr;
    }
}

void WritePetDetails(cIGZXmlWriter *xml, cITSSimOutfitData *pet, uint32_t species)
{
    const bool dog = species == nTSCASCore::kSpeciesLargeDog || species == nTSCASCore::kSpeciesSmallDog;
    WriteText(xml, "Species", dog ? "Dog" : species == nTSCASCore::kSpeciesCat ? "Cat" : "");
    WriteText(xml, "Size", species == nTSCASCore::kSpeciesLargeDog ? "Large" : "Small");
    cRZString breed;
    custom_content::GetBreedName(pet, &breed);
    WriteCData(xml, "Breed", breed.ToChar());
    WriteText(xml, "Fur", FurName(pet->GetCoatFlags()));
}

// Who the outfit is for. One without hair is a mannequin's.
void WriteOutfitDetails(cIGZXmlWriter *xml, cITSSimOutfitData *outfit)
{
    using namespace nTSCASCore;
    constexpr uint32_t kEligibleAges = kAgeToddler | kAgeElder | kAgeBaby;
    const bool mannequin = (outfit->GetValidParts() & kPartHair) == 0;
    const bool eligible = mannequin || (outfit->GetAges() & kEligibleAges) != 0;
    WriteText(xml, "Eligible", eligible ? "true" : "false");
    WriteText(xml, "Gender", GenderName(outfit->GetGenders()));
    {
        const XmlElement age(xml, "Age");
        if (const char *const name = AgeName(outfit->GetAges())) xml->Text(name);
    }
    WriteText(xml, "Mannequin", mannequin ? "true" : "false");
}

void WritePart(cIGZXmlWriter *xml, const ContentRecord &part, const char *typeName)
{
    const XmlElement element(xml, "Part");
    xml->Attribute("Type", typeName);
    WriteCData(xml, "HoverText", part.mDescription.s.ToChar());
    WritePackageFile(xml, part.mPackagePath.s);
    if (part.mType == kContentHairtone) {
        const XmlElement none(xml, "Thumbnails");
    }
    WriteContentKey(xml, part.mKey);
}

} // namespace

// ---- the packages custom content comes from ----

// 0x398720 (668 B).
void __cdecl custom_content::AddCustomPackageOf(const cGZPersistResourceKey *key, ContentPackages *packages,
                                                const cIGZPersistDBSegment *own)
{
    const auto registry = GetContentRegistry();
    const auto persist = GetPersistSystem();
    ContentPackageRef package;
    const bool found = ResourceManager(persist.Get())->FindSegmentWithKey(*key, package.AsOut()) != 0;
    if (!found || package.Get() == own) return;
    const bool listed = std::any_of(packages->begin(), packages->end(),
                                    [&](const ContentPackageRef &other) { return other.Get() == package.Get(); });
    if (listed) return;

    int16_t entry = -1;
    if (registry->FindEntryForResource(key, &entry)) {
        if (entry == kCustomContent) packages->push_back(package);
        return;
    }
    if (NamesCreator(*key)) packages->push_back(package);
}

// 0x38ff60 (1173 B). Each overlay property of the material is a list; its first item is the family.
void __cdecl custom_content::AddOverlayPackages(nGZSceneGraph::cIMaterialDefinition *face, ContentPackages *packages,
                                                const cIGZPersistDBSegment *own)
{
    constexpr uint8_t kAnyAge = 0xff, kAnyGender = 0xff, kAnySpecies = 0xf;
    constexpr uint16_t kAnyCategory = 0xffff;
    if (!face) return;
    const auto catalog =
        GetService<cITSSkinCatalog, nTSCASCore::cTSSkinCatalog::kServiceId, nTSCASCore::cTSSkinCatalog::kIid>();
    nTSCASCore::SkinPtrVector overlays;
    catalog->FindOverlayProps(&overlays, kAnyAge, kAnyGender, kAnySpecies, nullptr, nullptr, nullptr, kAnyCategory);
    const char *const countText = face->FindPropertyNoCase("cafNumOverlays");
    if (!countText) return;
    const int32_t count = std::atoi(countText);
    for (int32_t i = 0; i < count; ++i) {
        cRZString name;
        name.Sprintf("%s%d", "cafOverlay", i);
        const char *const value = face->FindPropertyNoCase(name.ToChar());
        if (!value) continue;
        cRZString rest(value);
        cRZString familyText;
        rzini::SplitOff(rest, ",", familyText);
        cGZPersistResourceKey family;
        hexparse::ParseGuidText(&family, familyText.ToChar());
        for (void *const listed : overlays) {
            auto *const overlay = static_cast<cITSSkinEntryBase *>(listed);
            cRZAutoRefCount<cITSTextureOverlayEntry> texture;
            cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
            if (overlay->QueryInterface(kTextureOverlayIid, texture.AsPPVoid()))
                AddOverlayPackage(texture.Get(), family, packages, own);
            else if (overlay->QueryInterface(kMeshOverlayIid, mesh.AsPPVoid()))
                AddOverlayPackage(mesh.Get(), family, packages, own);
        }
    }
}

// 0x39b480 (1606 B).
void __cdecl custom_content::CollectCustomOutfitPackages(cITSSimOutfitData *outfit, ContentPackages *packages)
{
    constexpr uint32_t kSkintoneCategory = 0x80;
    static constexpr uint32_t kParts[] = {8, 4, 0x10, 2, 1, 0x20}; // body, top, bottom, face, hair, accessory
    const auto persist = GetPersistSystem();
    packages->clear();
    if (!outfit) return;
    ContentPackageRef own;
    if (!ResourceManager(persist.Get())->FindSegmentWithKey(outfit->GetKey(), own.AsOut())) return;
    const uint32_t categories[] = {kSkintoneCategory, outfit->GetActiveCategory()};
    for (const uint32_t category : categories) {
        for (const uint32_t part : kParts) {
            const nTSCASCore::ResourceKeyVector *const keys = outfit->FindPartKeys(part, category);
            if (!keys) continue;
            for (const cGZPersistResourceKey &key : *keys) AddPartPackages(persist.Get(), key, packages, own.Get());
        }
    }
}

// ---- a pet's breed ----

// 0xb5e0c0 (32 B).
cGZPersistResourceKey __cdecl custom_content::BreedNamesKey(uint32_t group)
{
    constexpr uint32_t kBreedNames = 600;
    return {kStringSetType, group, kBreedNames, 1};
}

// 0xb5ce90 (192 B).
bool __cdecl custom_content::GetBreedName(cITSSimOutfitData *outfit, cRZString *name)
{
    constexpr uint32_t kNameString = 1;
    constexpr int32_t kAnyLanguage = -1;
    if (!outfit) return false;
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, kPersistService, kPersistSystemIid>();
    cRZAutoRefCount<cITSStringSet> names;
    return LoadResource(persist, BreedNamesKey(outfit->GetKey().group), cITSStringSet::kIid, names.AsPPVoid()) &&
           names->GetStringInto(name, kNameString, kAnyLanguage);
}

// ---- preparing a Sim for upload (slot 14) ----

// 0x3923f0 (1165 B).
bool cTSCustomContentSupport::PrepareSim(cIGZUnknown *outfit, const cIGZString *name, const cIGZString *description,
                                         ServiceRefVector *keys, uint32_t *size)
{
    if (!outfit || !keys || !size) return false;
    mCurrent = static_cast<cITSSimOutfitData *>(outfit);
    mRecords.clear();
    *size = 0;
    ContentPackages packages;
    ContentProductIds products;
    CollectParts(&packages, &products);
    if (StateCode() == kPetState) AddBreedRecord();

    ContentStrings files; // not used here
    cRZString versions;
    CollectRequirements(packages, &products, &files, &versions);
    ExportSimPictures();
    if (!WriteSimMetadata(versions, packages, name, description)) {
        Cleanup();
        return false;
    }
    CollectUpload(keys, size);
    return true;
}

// The pet's own package copied to the downloads directory and recorded as a breed.
void cTSCustomContentSupport::AddBreedRecord()
{
    const auto persist = GetPersistSystem();
    ContentPackageRef source;
    const cGZPersistResourceKey outfitKey = mCurrent->GetKey();
    persist->FindBestSegment(&outfitKey.type, cIGZPersistDBSegment::kIID, source.AsPPVoid());
    if (!source) return;
    cRZString path;
    source->GetPath(path);
    cRZFileName file(path);
    file.SetDrivePath(&mDownloadsPath.s);
    cRZFile::CopyPath(path, FullPath(file), 1);

    cRZAutoRefCount<cITSPersistDBSegmentInfo> info;
    GZCOM()->GetClassObject(kSegmentInfoClass, kSegmentInfoIid, info.AsPPVoid());
    info->SetFromFilePath(FullPath(file));
    ContentPackageRef package;
    persist->OpenSegmentByInfo(cIGZPersistDBSegment::kIID, package.AsPPVoid(), info.Get());
    ContentRecord record;
    record.mType = kContentBreed;
    SetContentKey(&record, mRegistry.Get(), package.Get());
    mRegistry->GetVersion(package.Get(), &record.mVersion.s);
    record.mResource = package;
    mRecords.push_back(record);
    package->Close();
    ResourceManager(persist.Get())->RemoveSegment(package.Get());
}

// 0x39a730 (1224 B).
void cTSCustomContentSupport::ExportSimPictures()
{
    static constexpr struct {
        const char *mFileName;
        SimPicture mPicture;
    } kPictures[] = {{"PetFace", kFacePicture}, {"PetBody", kBodyPicture}};
    mPackageFiles.clear();
    if (!mCurrent) return;
    const auto services = GetService<cITSUIServiceManager, cTSUIServiceManager::kServiceId, cITSUIServiceManager::kIid>();
    if (!services) return;
    auto *const thumbnails = static_cast<SimThumbnailView *>(services->GetService3());
    if (!thumbnails) return;

    cRZFileName file(mDownloadsPath.s);
    const cRZString extension(".jpg");
    file.SetExtension(&extension);
    auto *const outfit = mCurrent;
    cRZAutoRefCount<SimPictureContext> context;
    GZCOM()->GetClassObject(SimPictureContext::kClassId, SimPictureContext::kIid, context.AsPPVoid());
    context->SetOutfit(outfit);
    context->SetSubject(kOutfitSubject);
    cRZString keyText;
    keyText.Sprintf("%x-%x-%x-1", outfit->GetType(), outfit->GetGroup(), outfit->GetInstance());
    context->SetInstance(StringKeyParser::Crc32(keyText.ToChar(), true), StringKeyParser::Crc24(keyText.ToChar(), true));

    for (const auto &shot : kPictures) {
        const cRZString name(shot.mFileName);
        file.SetName(&name);
        context->SetPicture(shot.mPicture);
        cRZAutoRefCount<cIGZBuffer> picture;
        if (!thumbnails->GetPicture(context.Get(), context->GetKey(), cIGZBuffer::kIid, picture.AsPPVoid(), 1)) continue;
        if (!WriteFramedPicture(picture.Get(), &FullPath(file))) continue;
        mWrittenFiles.emplace_back(FullPath(file));
        mPackageFiles.emplace_back(NameAndExtension(file));
    }
}

// 0x394dd0 (4190 B).
bool cTSCustomContentSupport::WriteSimMetadata(const cRZString &versions, const ContentPackages &packages,
                                               const cIGZString *name, const cIGZString *description)
{
    if (!mCurrent) return false;
    const auto web = GetWebService();
    if (!web) return false;

    cRZString fileName(name->Data(), name->Strlen());
    const cRZString extension(".xml");
    cRZFileName::MakeUniqueName(&fileName, &mDownloadsPath.s, &extension);
    cRZFileName path(mDownloadsPath.s);
    path.SetName(&fileName);
    path.SetExtension(&extension);
    mXmlPath.s.mString = FullPath(path).mString;
    cRZFile file(mXmlPath.s);
    if (!file.Open(2, 1, 1)) return false;

    cRZAutoRefCount<cIGZXmlFileWriter> fileWriter;
    GZCOM()->GetClassObject(kXmlFileWriterClass, cIGZXmlFileWriter::kIid, fileWriter.AsPPVoid());
    fileWriter->SetStream(&file, true);
    cRZAutoRefCount<cIGZXmlWriter> writer;
    fileWriter->QueryInterface(cIGZXmlWriter::kIid, writer.AsPPVoid());
    cIGZXmlWriter *const xml = writer.Get();
    xml->StartDocument();
    auto *const outfit = mCurrent;
    const uint32_t species = outfit->GetSpecies();
    const bool human = species == nTSCASCore::kSpeciesHuman;
    {
        const XmlElement root(xml, human ? "sacas" : "PetCreator");
        web->WriteClientEnvironment(writer, versions.IsEmpty() ? nullptr : versions.ToChar());
        const XmlElement metadata(xml, "ExchangeMetadata");
        WriteCData(xml, "Name", name->ToChar());
        if (!human) WritePetDetails(xml, outfit, species);
        {
            const XmlElement thumbnails(xml, "Thumbnails");
            if (mPackageFiles.size() > 0) WriteText(xml, "Face", mPackageFiles[0].s.ToChar());
            if (mPackageFiles.size() > 1) WriteText(xml, "FullSim", mPackageFiles[1].s.ToChar());
        }
        WriteCData(xml, "HoverText", description->ToChar());
        cIGZPersistDBSegment *const package = packages.back().Get();
        WritePackageFile(xml, package);
        ContentKey key{};
        GetContentRegistry()->ComputeKey(package, &key);
        WriteContentKey(xml, key.mWords);
        WriteOutfitDetails(xml, outfit);
        {
            const XmlElement custom(xml, "Custom");
            for (const ContentRecord &record : mRecords) {
                if (record.mPackagePath.s.mString.empty()) continue;
                cRZString typeName;
                GetTypeName(record.mType, &typeName);
                WritePart(xml, record, typeName.ToChar());
            }
        }
        const XmlElement parts(xml, "PartsList");
        for (const ContentPackageRef &needed : packages) WritePackageFile(xml, needed.Get());
    }
    file.Close();
    return true;
}

// 0x39bad0 (947 B).
void cTSCustomContentSupport::CollectUpload(ServiceRefVector *keys, uint32_t *size)
{
    for (const ContentRecord &record : mRecords) {
        if (record.mResource) {
            const cRZAutoRefCount<cRZString> key(new cRZString);
            custom_content::FormatKey(record.mKey, key.Get());
            keys->PushBack(key.Get());
        }
        cRZString path;
        // ORIGINAL-BUG: a record without a package is not checked for, and those CollectParts makes have none: preparing a
        // Sim that wears a listed part crashes here (0x39bc62).
        record.mResource->GetPath(path);
        *size += FileSize(path);
    }
    *size += FileSize(mXmlPath.s);
    for (const ContentString &name : mPackageFiles) {
        cRZString path(mDownloadsPath.s);
        path.mString += name.s.mString;
        *size += FileSize(path);
    }
}

// ---- preparing a lot for upload (slot 13): its family and the people ----

// 0x3963a0 (769 B). The family has no unique id while it is copied.
void cTSCustomContentSupport::PackFamily(cITSFamily *family, ContentRecords *records, ContentNeighborIds *ids,
                                         ContentNeighborIds *resolved)
{
    if (!family) return;
    const auto persist = GetPersistSystem();
    const auto globals = GetGlobals();
    globals->GetNeighborManager(); // the original does not use it either
    auto *const lots = static_cast<cITSLotCatalog *>(globals->GetLotCatalog());
    cRZString name("familySegmentForUpload.sims");
    cRZFileName file;
    file.SetDrivePath(&mDownloadsPath.s);
    file.SetFileName(&name);
    PathDelete(&FullPath(file));

    const ContentPackageRef package = OpenPackage(persist.Get(), &mDownloadsPath.s, &name);
    const uint32_t packageGroup = persist->GetGroupIdForPath(&name);
    const uint32_t uniqueId = family->GetUniqueId(1);
    family->SetUniqueId(0);
    const uint32_t familyGroup = family->GetPersistFace()->GetGroup();
    lots->CopyFamilyToPackage(family->GetFamilyId(), familyGroup, packageGroup, As<ifaces::cIGZPersistDBSegment>(package.Get()),
                              ids, resolved);
    family->SetUniqueId(uniqueId);
    package->Flush();
    ContentRecord record;
    record.mType = kContentFamily;
    SetContentKey(&record, mRegistry.Get(), package.Get());
    package->Close();
    ResourceManager(persist.Get())->RemoveSegment(package.Get());
    record.mResource = package;
    records->push_back(record);
}

// 0x3966b0 (3545 B).
void cTSCustomContentSupport::PackPeople(const ContentNeighborIds &ids, const ContentNeighborIds &resolved, ContentRecords *records)
{
    const auto persist = GetPersistSystem();
    const auto globals = GetGlobals();
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    cRZFileName file;
    file.SetDrivePath(&mDownloadsPath.s);
    for (const uint32_t id : ids) {
        ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(static_cast<int32_t>(id), 1);
        if (!neighbor) continue;
        const uint32_t guid = neighbor->GetPersonDataId();
        auto *const person = As<ifaces::cITSObjectSelector>(globals->GetObjectDefTable()->FindRecord(guid));
        if (!person || person->IsClosedPortal()) continue;

        const cGZPersistResourceKey outfitKey{kSimOutfitType, As<cITSObjectFileRef>(person->GetSourceFileRef())->GetGroup(), 1, 0};
        cRZAutoRefCount<cITSSimOutfitData> outfit;
        if (LoadResource(persist.Get(), outfitKey, kSimOutfitIid, outfit.AsPPVoid())) {
            ContentPackages worn;
            custom_content::CollectCustomOutfitPackages(outfit.Get(), &worn);
            for (const ContentPackageRef &package : worn) {
                ContentRecord record;
                record.mType = kContentSimSkin;
                SetContentKey(&record, mRegistry.Get(), package.Get());
                mRegistry->GetVersion(package.Get(), &record.mVersion.s);
                record.mResource = package;
                records->push_back(record);
                package->Close();
                package->Open(true, false);
            }
        }

        auto *const source = As<cITSObjectFileRef>(person->GetSourceFileRef());
        cRZString name;
        name.Sprintf("characterSegmentForUpload_%08x.sims", guid);
        file.SetFileName(&name);
        cRZAutoRefCount<cITSPersistGroupIDTranslation> translation;
        const auto made = static_cast<uint8_t>(
            GZCOM()->GetClassObject(kGroupTranslationClass, cITSPersistGroupIDTranslation::kIid, translation.AsPPVoid()));
        if (!made) break; // nobody else is packed either
        const uint32_t packageGroup = persist->GetGroupIdForPath(&name);
        translation->SetGroupTranslation(source->GetGroup(), packageGroup);
        PathDelete(&FullPath(file));

        const ContentPackageRef package = OpenPackage(persist.Get(), &mDownloadsPath.s, &name);
        std::vector<ContentPackageRef, GZServiceAllocator<ContentPackageRef>> sources;
        persist->GetSegmentsForGroup(source->GetGroup(), &sources);
        for (const ContentPackageRef &from : sources)
            persist->CopySegmentResources(package.Get(), from.Get(), translation->GetKeyTranslation(), nullptr);
        if (std::find(resolved.begin(), resolved.end(), id) == resolved.end()) {
            const std::vector<cIGZPersistDBSegment *, GZServiceAllocator<cIGZPersistDBSegment *>> copies{package.Get()};
            neighbors->DeleteNeighborResources(&copies, 0);
        }
        package->Flush();
        ContentRecord record;
        record.mType = kContentPerson;
        SetContentKey(&record, mRegistry.Get(), package.Get());
        cRZString version; // stays empty, not "0", when the registry has none
        mRegistry->GetVersion(package.Get(), &version);
        record.mVersion.s.mString = version.mString;
        package->Close();
        ResourceManager(persist.Get())->RemoveSegment(package.Get());
        record.mResource = package;
        records->push_back(record);
    }
}

// ---- the hooks' entry points ----

using ContentAdapters = cTSCustomContentSupportAdapters;

void __fastcall ContentAdapters::ExportSimPictures(Self *self, void *) { self->ExportSimPictures(); }
bool __fastcall ContentAdapters::WriteSimMetadata(Self *self, void *, const cRZString *versions, const ContentPackages *packages,
                                                  const cIGZString *name, const cIGZString *description)
{
    return self->WriteSimMetadata(*versions, *packages, name, description);
}
void __fastcall ContentAdapters::CollectUpload(Self *self, void *, ServiceRefVector *keys, uint32_t *size)
{
    self->CollectUpload(keys, size);
}
void __fastcall ContentAdapters::PackFamily(Self *self, void *, cITSFamily *family, ContentRecords *records, ContentNeighborIds *ids,
                                            ContentNeighborIds *resolved)
{
    self->PackFamily(family, records, ids, resolved);
}
void __fastcall ContentAdapters::PackPeople(Self *self, void *, const ContentNeighborIds *ids, const ContentNeighborIds *resolved,
                                            ContentRecords *records)
{
    self->PackPeople(*ids, *resolved, records);
}
