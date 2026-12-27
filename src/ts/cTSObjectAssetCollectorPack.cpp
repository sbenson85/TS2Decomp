// cTSObjectAssetCollector: the jobs it does (an object asked for by its GUID, or the configuration files the watched directory
// names) and what comes out of one: a package, a picture and an XML description (see the header). RVAs are 1.18.0.187.
#include "app/AppInit.h" // GetAppOptionText, LanguageManager
#include "app/AppServices2.h" // DirectoryExists
#include "app/ReportBlockers.h" // CreateDirectories
#include "app/ReportFinish.h" // cRZVersion
#include "cas/cTSMaterialCatalog.h"
#include "gz/cFileParser.h" // SplitDirectory
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h" // EndsWith
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZLanguageManager.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSObjectAssetCollector.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSPersistDBSegmentT.h"

using namespace object_assets;

namespace {

constexpr uint32_t kLightingDirectoryOption = 0x0defbdbb; // options (GetAppOptionText)
constexpr uint32_t kOutputDirectoryOption = 0xece41771;

constexpr uint32_t kXmlFileWriterClass = 0x0c7e8d17;

constexpr const char *kCrcIdentifier = "crc"; // the content key of the package
constexpr const char *kVersionIdentifier = "version";

bool EndsWithSlash(const cRZString &path) { return rzstring::EndsWith(path, "/", 1, true) || rzstring::EndsWith(path, "\\", 1, true); }

// `path` of a configuration file, from the file's directory.
cRZString ResolveBeside(cRZFileName *configuration, const cRZString &path, bool asDirectory)
{
    return ResolvePath(path.ToChar(), DrivePathOf(configuration).ToChar(), asDirectory);
}

// The same for a directory, without its last slash.
cRZString ResolveDirectoryBeside(cRZFileName *configuration, const cRZString &path)
{
    cRZString resolved = ResolveBeside(configuration, path, true);
    if (EndsWithSlash(resolved)) resolved.mString.pop_back();
    return resolved;
}

// Those of `names` that are directories, their paths resolved.
void AddExistingDirectories(cRZFileName *configuration, const NameSet &names, NameSet *found)
{
    for (const cRZString &name : names) {
        cRZFileName directory(ResolveBeside(configuration, name, true));
        if (IsExistingDirectory(&directory)) found->insert(FullPathOf(&directory));
    }
}

bool HasIdentifier(const IdentifierMap &identifiers, const char *name) { return identifiers.count(InternIdentifier(name)) != 0; }

// An element of the description, ended with its scope.
class Element {
public:
    Element(cIGZXmlWriter *writer, const char *name) : mWriter(writer), mName(name) { writer->StartElement(name); }
    ~Element() { mWriter->EndElement(mName); }
    Element(const Element &) = delete;
    Element &operator=(const Element &) = delete;

private:
    cIGZXmlWriter *mWriter;
    const char *mName;
};

void WriteElement(cIGZXmlWriter *writer, const char *name, const char *text)
{
    const Element element(writer, name);
    writer->Text(text);
}

// The game's version, language and region. `languageId` gets the language's text.
void WriteClientEnvironment(cIGZXmlWriter *writer, cITSCommonSystem *common, cRZString *languageId)
{
    const Element environment(writer, "ClientEnvironment");
    cRZString text;
    appbase::cRZVersion executable;
    executable.GetFileVersion(&text);
    WriteElement(writer, "AppVersion", text.ToChar());

    cIGZLanguageManager *languages = nullptr;
    {
        const Element element(writer, "LanguageCode");
        cRZString language, country;
        languages = appinit::LanguageManager();
        languages->GetLanguageCode(&language, 0);
        languages->GetCountryCode(&country, 0);
        writer->Text((language.mString + "-" + country.mString).c_str());
    }
    {
        const Element element(writer, "LanguageId");
        languageId->Sprintf("%d", languages->GetLanguage());
        writer->Text(languageId->ToChar());
    }
    {
        const Element element(writer, "SKU");
        cRZString region;
        common->GetRegionCode(&region);
        writer->Text(region.ToChar());
    }
    WriteElement(writer, "GameVersion", "2141707388.153.1");
}

// The name and extension of the segment's file.
cRZString PackageFileOf(cIGZPersistDBSegment *segment)
{
    constexpr uint32_t kNameAndExtension = 0xc;
    cRZString path;
    segment->GetPath(path);
    cRZFileName file(path);
    file.Assemble(kNameAndExtension);
    return file.mFull;
}

uint32_t SizeOfRecords(cIGZPersistDBSegment *segment)
{
    uint32_t size = 0;
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    for (const cGZPersistResourceKey &key : keys) size += segment->GetRecordSize(key);
    return size;
}

void DeleteAllRecords(cIGZPersistDBSegment *segment)
{
    cIGZPersistResourceKeyList keys;
    segment->GetResourceKeyList(&keys, nullptr);
    for (const cGZPersistResourceKey &key : keys) segment->DeleteRecord(key);
    cRZAutoRefCount<cIGZDBSegmentPackedFile> file;
    if (segment->QueryInterface(cIGZDBSegmentPackedFile::kIid, file.AsPPVoid())) file->Compact();
    segment->Flush();
}

} // namespace

// ---- the jobs ----

// 0x381ea0 (1356 B).
bool cTSObjectAssetCollector::Collect(uint32_t guid, const cIGZString *name)
{
    const cRZString packageName(*name);
    if (packageName.IsEmpty()) return false;
    Clear();
    const cRZAutoRefCount<cITSObjectSelector> selector(static_cast<cITSObjectSelector *>(mObjectDefinitions->FindObject(guid)));
    if (!selector || !selector->GetSourceFileRef()) return false;
    mObjects.resize(1);
    SetObject(&mObjects.front(), selector.Get());
    ReadEffectsConfiguration(&packageName);

    cRZString lightingDirectory;
    appinit::GetAppOptionText(kLightingDirectoryOption, &lightingDirectory, 1, 0, -1);
    if (as2::DirectoryExists(&lightingDirectory)) mFoundLightingDirectories.insert(lightingDirectory);
    cRZString audioDirectory;
    appinit::GetAppOptionText(kPackDirectoryOption, &audioDirectory, 1, 0, -1);
    if (as2::DirectoryExists(&audioDirectory)) mFoundAudioDirectories.insert(audioDirectory);

    CollectAssets(&mObjects.front());

    cRZString outputDirectory;
    appinit::GetAppOptionText(kOutputDirectoryOption, &outputDirectory, 1, 0, -1);
    Pack(&outputDirectory, &packageName);
    return true;
}

// 0x386b30 (1839 B).
void cTSObjectAssetCollector::Update()
{
    if (!mUpdateRequested || mUpdating) return;
    mUpdateRequested = false;
    mUpdating = true;
    Init();
    if (mWatcher) PackRequested();
    mUpdating = false;
}

void cTSObjectAssetCollector::PackRequested()
{
    cRZString watched;
    mWatcher->GetDirectory(&watched);
    if (!EndsWithSlash(watched)) watched += "/";

    // The semaphore is written last, when the other files are complete.
    cRZString semaphorePath(watched);
    semaphorePath += "Semaphore.txt";
    cRZFile semaphore(semaphorePath);
    if (!semaphore.Exists()) return;
    cRZString controlPath(watched);
    controlPath += "Control.txt";
    cRZFile control(controlPath);
    if (!control.Exists()) {
        semaphore.Remove();
        return;
    }

    cRZIniFile requests;
    cRZFileName base(watched);
    requests.SetPath(controlPath);
    cRZString output(watched);
    output += "Output/";
    NameSet files;
    requests.ForEachKey(cRZString("OutputDirectory"), &CopyListedValue, &output);
    requests.ForEachKey(cRZString("SourceFiles"), &AddListedValue, &files);

    output.mString = ResolveBeside(&base, output, true).mString;
    for (const cRZString &file : files) {
        cRZFileName configuration(ResolveBeside(&base, file, false));
        if (!IsExistingPath(&configuration)) continue;
        cRZString directory(output);
        directory.mString += configuration.GetName()->mString + "/";
        if (!as2::DirectoryExists(&directory)) appbase::CreateDirectories(&directory);
        PackConfiguration(&configuration, &directory);
    }
    semaphore.Remove();
}

// 0x387680 (6554 B).
void cTSObjectAssetCollector::PackConfiguration(cRZFileName *configuration, const cRZString *directory)
{
    Clear();
    ReadConfiguration(configuration);
    FindDirectories(configuration);

    SegmentRefs opened; // held until the objects are packed
    std::set<int32_t> guids;
    OpenPackages(configuration, &opened, &guids);
    if (!guids.empty()) {
        OpenSourceDirectories(configuration, &opened);
        OpenDesignModeDirectories(configuration, &opened);
        mObjectDefinitions->LoadGlobals();
        for (const int32_t guid : guids) {
            auto *const selector = static_cast<cITSObjectSelector *>(mObjectDefinitions->FindObject(static_cast<uint32_t>(guid)));
            if (!selector) continue;
            CollectedObject object;
            SetObject(&object, selector);
            mObjects.push_back(object);
        }
        for (const CollectedObject &object : mObjects) CollectAssets(&object);
        const cRZString name(*configuration->GetName());
        Pack(directory, &name);
    }
}

void cTSObjectAssetCollector::ReadConfiguration(cRZFileName *configuration)
{
    cRZIniFile file;
    file.SetPath(FullPathOf(configuration));
    file.ForEachKey(cRZString("Packages"), &AddListedValue, &mPackages);
    file.ForEachKey(cRZString("SourceDirectories"), &AddListedValue, &mSourceDirectories);
    file.ForEachKey(cRZString("DesignModeDirectories"), &AddListedValue, &mDesignModeDirectories);
    file.ForEachKey(cRZString("LightingOverideDirectories"), &AddListedValue, &mLightingDirectories);
    file.ForEachKey(cRZString("AudioDirectories"), &AddListedValue, &mAudioDirectories);
    file.ForEachKey(cRZString("EffectFiles"), &AddListedKey, &mEffectFiles);
    file.ForEachKey(cRZString("EffectMaterials"), &AddListedKey, &mEffectMaterials);
    file.ForEachKey(cRZString("EffectTextures"), &AddListedKey, &mEffectTextures);
    // ORIGINAL-BUG: 0x387a01: listed as directories, so these files are never found; they belong in mAudioFiles.
    file.ForEachKey(cRZString("AudioFiles"), &AddListedKey, &mAudioDirectories);
    file.ForEachKey(cRZString("Identifiers"), &AddIdentifier, &mIdentifiers);

    if (HasIdentifier(mIdentifiers, kCrcIdentifier)) {
        cRZString crc(mIdentifiers[InternIdentifier(kCrcIdentifier)].cell.GetText());
        cRZString digits;
        GuidDigits(&crc, &digits);
        mIdentifiers[InternIdentifier(kCrcIdentifier)] = InternIdentifier(digits.ToChar());
    }
}

void cTSObjectAssetCollector::FindDirectories(cRZFileName *configuration)
{
    AddExistingDirectories(configuration, mLightingDirectories, &mFoundLightingDirectories);
    AddExistingDirectories(configuration, mAudioDirectories, &mFoundAudioDirectories);
}

void cTSObjectAssetCollector::OpenPackages(cRZFileName *configuration, SegmentRefs *opened, std::set<int32_t> *guids)
{
    for (const cRZString &package : mPackages) {
        cRZFileName file(ResolveBeside(configuration, package, false));
        if (!IsExistingPath(&file)) continue;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        mPersist->OpenSegment(cIGZPersistDBSegment::kIID, segment.AsPPVoid(), 1, file.GetDirectory(), file.GetName(), 1, 1);
        opened->push_back(segment);
        mPersist->RegisterSegment(segment.Get());
        int32_t guid = 0;
        if (FindLeadDefinition(segment.Get(), &guid, nullptr)) guids->insert(guid);
    }
}

void cTSObjectAssetCollector::OpenSourceDirectories(cRZFileName *configuration, SegmentRefs *opened)
{
    constexpr uint32_t kPackedFile = 1, kDirectoryOfFiles = 3; // the kinds of segment
    for (const cRZString &source : mSourceDirectories) {
        cRZFileName directory(ResolveDirectoryBeside(configuration, source));
        if (!IsExistingPath(&directory)) continue;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        mPersist->SetDefaultSegmentType(kDirectoryOfFiles);
        mPersist->OpenSegment(cIGZPersistDBSegment::kIID, segment.AsPPVoid(), 1, nGZCommandParser::SplitDirectory(&directory),
                              directory.GetName(), kDirectoryOfFiles, 0);
        mPersist->SetDefaultSegmentType(kPackedFile);
        cRZAutoRefCount<cITSPersistDBSegment> group;
        if (segment->QueryInterface(cITSPersistDBSegment::kIid, group.AsPPVoid())) group->SetSegmentGroup(kObjectResourceGroup);
        opened->push_back(segment);
    }
}

void cTSObjectAssetCollector::OpenDesignModeDirectories(cRZFileName *configuration, SegmentRefs *opened)
{
    for (const cRZString &name : mDesignModeDirectories) {
        cRZFileName path(ResolveDirectoryBeside(configuration, name));
        if (!IsExistingPath(&path)) continue;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        if (IsExistingDirectory(&path))
            mMaterialCatalog->CreateSegment(FullPathOf(&path).ToChar(), segment.AsPPVoid());
        else
            mMaterialCatalog->OpenSegment(FullPathOf(&path).ToChar(), segment.AsPPVoid());
        opened->push_back(segment);
    }
}

// ---- what comes out ----

void cTSObjectAssetCollector::Pack(const cRZString *directory, const cRZString *name)
{
    PackedObject packed;
    WritePackage(directory, name, &packed);
    if (!packed.mSegment) return;
    const CollectedObject *const lead = mObjects.data();
    WritePicture(lead, directory, name);

    cRZString fileName;
    fileName.Sprintf("%s.xml", name->ToChar());
    cRZString path(*directory);
    path.mString += fileName.mString;
    cRZFile description(path);
    WriteDescription(lead, &description, &packed);

    mResources->RemoveSegment(packed.mSegment.Get());
    packed.mSegment->Close();
}

// 0x389b80 (1382 B).
void cTSObjectAssetCollector::WritePackage(const cRZString *directory, const cRZString *name, PackedObject *packed)
{
    cRZAutoRefCount<cITSPersistDBSegment> target;
    if (!mPersist->OpenSegment(cITSPersistDBSegment::kIid, target.AsPPVoid(), 1, const_cast<cRZString *>(directory),
                               const_cast<cRZString *>(name), 1, 1))
        return;
    auto *const segment = static_cast<cIGZPersistDBSegment *>(target->GetPersistDBSegment());
    DeleteAllRecords(segment);

    SaveObjects(target.Get());
    SaveModels(target.Get(), &kObjectResourceGroup);
    SaveAttachedModels(target.Get(), &kObjectResourceGroup);
    SaveShapes(target.Get());
    SaveLights(target.Get());
    SaveMaterialDefinitions(&mMaterialNames, target.Get(), nullptr);
    SaveMaterialDefinitions(&mEffectMaterials, target.Get(), &kObjectResourceGroup);
    SaveMaterials(segment);
    SaveAnimations(target.Get());
    SaveScenes(target.Get());
    SaveTextures(&mTextureNames, target.Get(), nullptr);
    SaveTextures(&mEffectTextures, target.Get(), &kObjectResourceGroup);
    SaveLightingFiles(target.Get());
    SaveAudioFiles(segment);
    SaveAudioDirectories(segment);
    segment->Flush();
    SaveEffects(target.Get());
    segment->Flush();

    packed->mSegment = segment;
    packed->mSize = SizeOfRecords(segment);

    auto *const registry =
        CachedService<cITSContentRegistry, ts2_rva_10faf80, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
    if (HasIdentifier(mIdentifiers, kCrcIdentifier)) {
        ContentPropertyIds properties;
        for (const auto &[identifier, value] : mIdentifiers) properties.emplace_back(identifier.cell.mValue, value.cell.mValue);
        registry->WriteProperties(segment, &properties);
    } else {
        ContentKey key{};
        registry->ComputeKey(segment, &key);
        cRZString digits;
        key.Format(&digits, true);
        mIdentifiers[InternIdentifier(kCrcIdentifier)] = InternIdentifier(digits.ToChar());
    }
    if (!HasIdentifier(mIdentifiers, kVersionIdentifier)) mIdentifiers[InternIdentifier(kVersionIdentifier)] = InternIdentifier("0");
}

// 0x383b10 (2531 B).
bool cTSObjectAssetCollector::WriteDescription(const CollectedObject *object, cRZFile *file, const PackedObject *packed)
{
    constexpr uint32_t kWrite = 2, kCreateAlways = 1, kShareRead = 1;
    constexpr uint32_t kPrice = 0x12, kFunctionFlags = 0x28, kFunctionSubsort = 0x5e, kRoomFlags = 0x27, kCommunitySort = 0x64;
    constexpr int32_t kTransaction = 123456;
    if (!packed->mSegment || !object->mSelector) return false;
    ifaces::cITSObjectDefinition *const definition = object->mSelector->GetDefinition();
    if (!file->Open(kWrite, kCreateAlways, kShareRead)) return false;
    cRZAutoRefCount<cIGZXmlFileWriter> fileWriter;
    GZCOM()->GetClassObject(kXmlFileWriterClass, cIGZXmlFileWriter::kIid, fileWriter.AsPPVoid());
    if (!fileWriter) return false;
    fileWriter->SetStream(file, true);
    cRZAutoRefCount<cIGZXmlWriter> held;
    fileWriter->QueryInterface(cIGZXmlWriter::kIid, held.AsPPVoid());
    cIGZXmlWriter *const writer = held.Get();
    cRZAutoRefCount<cITSCommonSystem> common;
    QueryServiceInto<cTSCommonSystem::kServiceId, cITSCommonSystem::kIid>(common.AsPPVoid());

    writer->StartDocument();
    {
        const Element root(writer, "Object");
        WriteElement(writer, "Type", "Object");
        cRZString text;
        WriteClientEnvironment(writer, common.Get(), &text);
        {
            const Element metadata(writer, "ExchangeMetadata");
            // ORIGINAL-BUG: 0x3840b4: an object without a catalogue name leaves the text as it was: it is named by the language's
            // number, and one without a catalogue text described by its name.
            {
                const Element element(writer, "Name");
                object->mSelector->CopyCatalogName(&text);
                writer->CData(text.ToChar());
            }
            {
                const Element element(writer, "Description");
                object->mSelector->CopyCatalogText(&text);
                writer->CData(text.ToChar());
            }
            {
                const Element thumbnails(writer, "Thumbnails");
                WriteElement(writer, "Object", mPictureName.ToChar());
            }
            WriteField(writer, definition, kPrice, "Price");
            WriteField(writer, definition, kFunctionFlags, "FunctionFlags");
            WriteField(writer, definition, kFunctionSubsort, "FunctionSubsort");
            WriteField(writer, definition, kRoomFlags, "RoomFlags");
            WriteField(writer, definition, kCommunitySort, "CommunitySort");

            const Element parts(writer, "PartsList");
            const Element part(writer, "Part");
            WriteElement(writer, "Type", "Object");
            WriteElement(writer, "PackageFile", PackageFileOf(packed->mSegment.Get()).ToChar());
            text.Sprintf("%d", packed->mSize);
            WriteElement(writer, "FileSize", text.ToChar());
            const Element identifiers(writer, "identifiers");
            for (const auto &[identifier, value] : mIdentifiers) {
                writer->StartElement(identifier.cell.GetText());
                writer->Text(value.cell.GetText());
                writer->EndElement(identifier.cell.GetText());
            }
        }
        const Element teleport(writer, "teleport");
        cRZString transaction;
        transaction.Sprintf("%d", kTransaction);
        WriteElement(writer, "transactionid", transaction.ToChar());
    }
    file->Close();
    return true;
}
