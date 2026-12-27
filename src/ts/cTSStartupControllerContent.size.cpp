// cTSStartupController's steps for downloaded content: staged packages, the content log uContent.xml, the directories of an
// option, and the character packages' UK English names. Lane 261222ze. See cTSStartupController.h.
#include "ts/cTSStartupController.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/ReportBlockers.h" // CreateDirectories
#include "app/SpecialFolders.h"
#include "cas/cTSSkinBase.h"
#include "game/import_slots.h"
#include "gz/cGZAny.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/PathFileOps.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFileName.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cTSAppCommonImpl.h" // OptionStringList
#include "ts/cTSNeighborhoodInternal.h"
#include "ts/cTSStartupControllerInternal.h"
#include "ts/cTSStartupControllerManifest.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#define NOMINMAX
#include <windows.h>

#include <cstring>
#include <vector>

using appbase::CreateDirectories;
using as2::DirectoryExists;
using nbhood::PersistSystem;
using namespace startup;

namespace {

constexpr uint32_t kContentLogDirectoryOption = 0xf4876cc9;

constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kPatternEntryIid = 0xcca8e918;
constexpr uint32_t kPatternRecordType = 0xcca8e925;
constexpr uint32_t kObjectDefinitionRecordType = 0x4f424a44; // 'OBJD'

template <class T>
bool LoadResource(ifaces::cITSPersistSystem &persist, const cGZPersistResourceKey &key, uint32_t iid,
                  cRZAutoRefCount<T> &out)
{
    return persist.GetResource(reinterpret_cast<const Key16 *>(&key), iid, out.AsPPVoid(), 0, 0) != 0;
}

cRZString ContentLogPath()
{
    cRZString directory;
    appinit::GetAppOptionText(kContentLogDirectoryOption, &directory, 1, 0, kEveryProduct);
    folders::EnsureDirectory(&directory);

    cRZFileName fileName(directory);
    const cRZString name("uContent");
    fileName.SetName(&name);
    const cRZString extension(".xml");
    fileName.SetExtension(&extension);
    cRZString path;
    fileName.GetFullPath(&path);
    return path;
}

// The version a package gives itself: a text list whose record starts with the name "SCVersion" and whose first text is the
// version. Empty when there is none; a text list of the version's number with another name ends the search.
cRZString ReadContentVersion(ifaces::cITSPersistSystem &persist, PersistSegment &segment,
                             const cIGZPersistResourceKeyList &keys)
{
    constexpr uint32_t kVersionInstance = 0xff648785;
    constexpr char kVersionName[] = "SCVersion";
    constexpr uint32_t kNoRecord = 0xffffffff;

    cRZString version;
    for (const cGZPersistResourceKey &key : keys) {
        if (key.type != cTSStringSet::kTypeSTR || key.instance != kVersionInstance) continue;
        uint32_t size = 0;
        size = segment.ReadRecord(&key, nullptr, &size);
        if (size == kNoRecord) continue;
        // DEVIATION(leak-fix): 0xc3e374, 0xc3ea24 and 0xc3f189 never free the record.
        std::vector<char> record(size);
        if (segment.ReadRecord(&key, record.data(), &size) == 0) continue;
        // DEVIATION(ub-fix): they also compare past the end of a record shorter than the name.
        if (record.size() < sizeof kVersionName || std::memcmp(record.data(), kVersionName, sizeof kVersionName) != 0) break;

        cRZAutoRefCount<cITSStringSet> texts;
        // DEVIATION(ub-fix): and they use the text list even when it can't be loaded.
        if (LoadResource(persist, key, cITSStringSet::kIid, texts)) texts->GetStringInto(&version, 1, -1);
        break;
    }
    return version;
}

} // namespace

// What the three kinds of staged content do differently.
struct cTSStartupController::ContentKind {
    uint32_t mStagingOption;       // the directory the staged packages are in
    uint32_t mInstallOption;       // the directory of the installed package
    uint32_t mInstallOptionFlag;   // GetAppOptionText's fourth argument for it
    const char *mPackageName;      // the installed package
    bool mUsesRollback;            // the installed package goes into rollback mode while content is added
    bool mRemembersNewVersion;     // an update's version replaces the known one
    bool mShutsPackagesDown;       // the packages are flushed and shut down, not only closed
    void (*mInstallRecord)(ifaces::cITSPersistSystem &persist, const cGZPersistResourceKey &key,
                           cITSPersistDBSegment &staged, cITSPersistDBSegment &installed);

    void ReleasePackage(ifaces::cITSPersistSystem &persist, PersistSegment &segment) const
    {
        persist.GetResourceManager()->RemoveSegment(&segment);
        if (mShutsPackagesDown) segment.Flush();
        segment.Close();
        if (mShutsPackagesDown) segment.Shutdown();
    }
};

// Whether a staged package is to be installed: it is new (then the content log gets its entry), or its version is higher than
// the one installed before.
bool cTSStartupController::ShouldInstall(const cRZString &packageName, const cRZString &version, bool remembersNewVersion)
{
    const auto known = mInstalledVersions.find(packageName);
    if (known != mInstalledVersions.end()) {
        cRZString &installedVersion = known->second;
        if (version.IsEmpty() || _stricmp(version.ToChar(), installedVersion.ToChar()) <= 0) return false;
        if (remembersNewVersion) installedVersion.mString = version.mString;
        return true;
    }
    // DEVIATION(ub-fix): the originals use the writer even when the log couldn't be opened.
    if (mLogWriter) {
        mLogWriter->StartElement(kContentDefElement);
        mLogWriter->Attribute("uContentId", packageName.ToChar());
        mLogWriter->Attribute("uContentVer", version.IsEmpty() ? "1.0" : version.ToChar());
        mLogWriter->EndElement(kContentDefElement);
    }
    return true;
}

void cTSStartupController::InstallStagedContent(const ContentKind &kind)
{
    cRZString stagingDirectory;
    appinit::GetAppOptionText(kind.mStagingOption, &stagingDirectory, 1, 0, kEveryProduct);
    cRZString installDirectory;
    appinit::GetAppOptionText(kind.mInstallOption, &installDirectory, 1, kind.mInstallOptionFlag, kEveryProduct);
    if (!DirectoryExists(&stagingDirectory)) return;

    DirectoryScan scan(&stagingDirectory, false, false, false);
    ScanPackages(scan);
    const uint32_t count = scan.mCount;
    if (count == 0) return;
    if (!DirectoryExists(&installDirectory)) CreateDirectories(&installDirectory);

    ifaces::cITSPersistSystem &persist = *PersistSystem();
    cRZString installedName(kind.mPackageName);
    cRZAutoRefCount<cITSPersistDBSegment> installed;
    persist.OpenSegment(cITSPersistDBSegment::kIid, installed.AsPPVoid(), kOpenReadWrite, &installDirectory, &installedName,
                        1, 1);
    // DEVIATION(ub-fix): the originals use the installed package even when it can't be opened or created.
    if (!installed) return;
    SegmentVector changed;
    changed.emplace_back(SegmentOf(*installed.Get()));
    if (kind.mUsesRollback) persist.FlushRollbackSegments(SegmentList(changed));

    for (uint32_t i = 0; i < count; ++i) {
        cRZString path;
        scan.EntryAt(i)->FullPath(&path);
        cRZFileName fileName(path);
        cRZString &packageName = *fileName.GetNameSplit();
        cRZAutoRefCount<cITSPersistDBSegment> staged;
        persist.OpenSegment(cITSPersistDBSegment::kIid, staged.AsPPVoid(), kOpenReadWrite, &stagingDirectory, &packageName,
                            1, 1);
        if (staged) {
            PersistSegment &segment = *SegmentOf(*staged.Get());
            cIGZPersistResourceKeyList keys;
            if (segment.GetResourceKeyList(&keys, nullptr) != 0 &&
                ShouldInstall(packageName, ReadContentVersion(persist, segment, keys), kind.mRemembersNewVersion)) {
                for (const cGZPersistResourceKey &key : keys) {
                    kind.mInstallRecord(persist, key, *staged.Get(), *installed.Get());
                }
            }
            kind.ReleasePackage(persist, segment);
        }
        PathDelete(&path);
    }

    persist.CommitSegmentsWithBackup(&changed, 1);
    kind.ReleasePackage(persist, *changed.front().Get());
}

// 0xc3e374: every record copied; an object definition then gets the product of downloaded content and is saved again.
void cTSStartupController::InstallStagedObjects()
{
    static constexpr ContentKind kObjects = {
        0x543599d6, 0xd431eedd, 0, "SCObjects", false, true, true,
        [](ifaces::cITSPersistSystem &persist, const cGZPersistResourceKey &key, cITSPersistDBSegment &staged,
           cITSPersistDBSegment &installed) {
            constexpr uint32_t kFieldProduct = 0xd2;
            constexpr int32_t kDownloadedContentProduct = 0x1000;

            persist.CopyRecord(&key, SegmentOf(staged), &key, SegmentOf(installed));
            if (key.type != kObjectDefinitionRecordType) return;
            cRZAutoRefCount<cITSObjectDefinition> definition;
            LoadResource(persist, key, cEdithObjectDefinition::kInterfaceId, definition);
            if (!definition) return;
            definition->SetField(kFieldProduct, kDownloadedContentProduct);
            installed.SetSegmentGroup(key.group);
            cRZAutoRefCount<ifaces::cIGZPersistResource> resource;
            definition->QueryInterface(kPersistResourceIid, resource.AsPPVoid());
            persist.SaveResource(resource.Get(), SegmentOf(installed));
        }};
    InstallStagedContent(kObjects);
}

// 0xc3ea24: every record copied; the skin entries are saved again as resources.
void cTSStartupController::InstallStagedSkins()
{
    static constexpr ContentKind kSkins = {
        0x74876d49, 0xf431eeea, 1, "SCSkins", true, true, true,
        [](ifaces::cITSPersistSystem &persist, const cGZPersistResourceKey &key, cITSPersistDBSegment &staged,
           cITSPersistDBSegment &installed) {
            cRZAutoRefCount<cIGZUnknown> skin;
            LoadResource(persist, key, nTSCASCore::cITSSkinEntryBase::kInterfaceId, skin);
            installed.SetSegmentGroup(key.group);
            persist.CopyRecord(&key, SegmentOf(staged), &key, SegmentOf(installed));
            if (!skin) return;
            cRZAutoRefCount<ifaces::cIGZPersistResource> resource;
            skin->QueryInterface(kPersistResourceIid, resource.AsPPVoid());
            if (resource) persist.SaveResource(resource.Get(), SegmentOf(installed));
        }};
    InstallStagedContent(kSkins);
}

// 0xc3f189: a pattern is loaded and saved back into the staged package, then every record is copied.
// ORIGINAL-BUG: an update's version is not remembered, so an older staged package read after it is installed over it
// (0xc3f189).
void cTSStartupController::InstallStagedPatterns()
{
    static constexpr ContentKind kPatterns = {
        0x3505f6c3, 0x3505f6b5, 0, "SCPatterns", true, false, false,
        [](ifaces::cITSPersistSystem &persist, const cGZPersistResourceKey &key, cITSPersistDBSegment &staged,
           cITSPersistDBSegment &installed) {
            if (key.type == kPatternRecordType) {
                cRZAutoRefCount<cIGZUnknown> pattern;
                LoadResource(persist, key, kPatternEntryIid, pattern);
                if (pattern) {
                    cRZAutoRefCount<ifaces::cIGZPersistResource> resource;
                    pattern->QueryInterface(kPersistResourceIid, resource.AsPPVoid());
                    persist.SaveResource(resource.Get(), SegmentOf(staged));
                }
            }
            persist.CopyRecord(&key, SegmentOf(staged), &key, SegmentOf(installed));
        }};
    InstallStagedContent(kPatterns);
}

void cTSStartupController::OpenContentLog()
{
    constexpr uint32_t kXmlWriterClass = 0x0c7e8d17;
    constexpr uint32_t kWriteAccess = 2, kCreateAlways = 3, kShareRead = 1;

    mLogPath.mString = ContentLogPath().mString;
    mLogFile.SetPath(mLogPath);
    if (!mLogFile.Open(kWriteAccess, kCreateAlways, kShareRead)) return;

    cRZAutoRefCount<cIGZXmlFileWriter> fileWriter;
    GZCOM()->GetClassObject(kXmlWriterClass, cIGZXmlFileWriter::kIid, fileWriter.AsPPVoid());
    if (!fileWriter) return;
    fileWriter->SetStream(&mLogFile, true);
    fileWriter->QueryInterface(cIGZXmlWriter::kIid, mLogWriter.AsPPVoid());
    mLogWriter->StartDocument();
    mLogWriter->StartElement("uContentList");
    mLogWriter->StartElement("targetContent");
    mLogWriter->Attribute("ContentId", "sims2_club");
}

// The original opens its own file: the one 0xc3fa67 makes for it (0xc3dea8's argument) is never used. It also answers whether
// the log was parsed and mUnidentifiedfc has elements, which nothing reads.
void cTSStartupController::ReadContentLog()
{
    constexpr uint32_t kExpatParserClass = 0x6b6b01d1;
    constexpr uint32_t kReadAccess = 1, kOpenExisting = 2, kShareRead = 1;

    cRZFile file(ContentLogPath());
    mUnidentifiedfc.clear();
    if (!file.Open(kReadAccess, kOpenExisting, kShareRead)) return;
    std::vector<char> text(file.Length());
    if (!file.Read(text.data(), static_cast<uint32_t>(text.size()))) return;

    cRZAutoRefCount<cManifestXMLHandler> handler(new cManifestXMLHandler(&mUnidentifiedfc));
    cRZAutoRefCount<cIGZExpatXmlParser> parser;
    GZCOM()->GetClassObject(kExpatParserClass, cIGZExpatXmlParser::kIid, parser.AsPPVoid());
    handler->AttachTo(parser.Get());
    parser->Parse(text.data(), static_cast<uint32_t>(text.size()), true);
    for (size_t i = 0; i < handler->mContentVersions.size(); ++i) {
        mInstalledVersions[handler->mContentIds[i]].mString = handler->mContentVersions[i].mString;
    }
}

bool __cdecl cTSStartupController::AddStagingDirectoryOption()
{
    using RegOpenKeyExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD, REGSAM, HKEY *);
    using RegQueryValueExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD *, DWORD *, BYTE *, DWORD *);
    using RegCloseKeyFn = LONG(WINAPI *)(HKEY);
    constexpr IatSlot kRegOpenKeyExA = &ts2_rva_d9a028;
    constexpr IatSlot kRegQueryValueExA = &ts2_rva_d9a054;
    constexpr IatSlot kRegCloseKey = &ts2_rva_d9a02c;

    cRZString path;
    folders::GetSpecialFolderPath(folders::kDocuments, &path, true);
    cRZFileName::NormaliseSeparators(&path, '/');
    path.mString.append("EA Games/Sims Club/");

    HKEY key;
    if (ImportSlot<RegOpenKeyExAFn, kRegOpenKeyExA>()(HKEY_CURRENT_USER, "SOFTWARE\\EA GAMES\\The Sims 2 SE", 0, KEY_READ,
                                                      &key) == ERROR_SUCCESS) {
        // DEVIATION(ub-fix): 0xc3faaf reads its uninitialised buffer when the key has no StagingDir, and past its end when the
        // value fills it; here a missing value keeps the default directory and the buffer always ends in a zero.
        char stagingDirectory[0x401] = {};
        DWORD size = sizeof stagingDirectory - 1;
        DWORD type;
        if (ImportSlot<RegQueryValueExAFn, kRegQueryValueExA>()(key, "StagingDir", nullptr, &type,
                                                                reinterpret_cast<BYTE *>(stagingDirectory),
                                                                &size) == ERROR_SUCCESS) {
            path = stagingDirectory;
        }
        ImportSlot<RegCloseKeyFn, kRegCloseKey>()(key);
    }

    if (!folders::EnsureDirectory(&path)) return false;
    appinit::AddAppOption(kContentLogDirectoryOption, 0, path.ToChar(), 0, -1);
    return true;
}

void __cdecl cTSStartupController::CopyOptionDirectories(uint32_t targetOption, uint32_t sourceOption, uint32_t productMask,
                                                         bool clearFirst)
{
    cRZString target;
    appinit::GetAppOptionText(targetOption, &target, 1, 0, kEveryProduct);
    if (clearFirst) {
        PrepareTreeForDelete(&target, kTreeWritable, true);
        RemoveDirectoryPath(&target, true);
    }

    if (!DirectoryExists(&target)) {
        ts::OptionStringList sources;
        appinit::GetAppOptionList(sourceOption, &sources, 1, 0, kEveryProduct);
        for (auto text = sources.rbegin(); text != sources.rend(); ++text) {
            const cRZString source(text->c_str());
            CopyDirectoryTree(&source, &target, true);
            PrepareTreeForDelete(&target, kTreeWritable, true);
        }
        return;
    }

    for (uint32_t remaining = productMask; remaining != 0; remaining &= remaining - 1) {
        const uint32_t product = remaining & (0u - remaining); // the lowest bit
        cRZString source;
        if (!appinit::GetAppOptionText(sourceOption, &source, 0, 0, static_cast<int32_t>(product))) continue;
        if (!DirectoryExists(&source)) continue;
        PrepareTreeForDelete(&target, kTreeWritable, true);
        CopyDirectoryTree(&source, &target, true);
        PrepareTreeForDelete(&target, kTreeWritable, true);
    }
}

namespace {

// A character's catalogue texts: 1 the first name, 2 the biography, 3 the family name.
struct CharacterTexts {
    cRZString mFirstName, mBiography, mFamilyName;

    void ReadFrom(cITSStringSet &texts, int32_t language)
    {
        texts.GetStringInto(&mFirstName, 1, language);
        texts.GetStringInto(&mBiography, 2, language);
        texts.GetStringInto(&mFamilyName, 3, language);
    }
    void WriteTo(cITSStringSet &texts, int32_t language) const
    {
        texts.SetString(&mFirstName, 1, language);
        texts.SetString(&mBiography, 2, language);
        texts.SetString(&mFamilyName, 3, language);
    }
};

void CopyCharacterNames(ifaces::cITSPersistSystem &persist, cRZString &directory, const cRZString &file)
{
    constexpr int32_t kRunningLanguage = -1, kDefaultLanguage = 0;
    constexpr uint32_t kCharacterTextsInstance = 2000;

    cRZFileName fileName(file);
    cRZAutoRefCount<cITSPersistDBSegment> package;
    persist.OpenSegment(cITSPersistDBSegment::kIid, package.AsPPVoid(), kOpenRead, &directory, fileName.GetNameSplit(), 1, 1);
    if (!package) return;

    PersistSegment *segment = SegmentOf(*package.Get());
    const cGZPersistResourceKey key = {cTSStringSet::kTypeCTSS, package->GetSegmentGroup(), kCharacterTextsInstance, 0};
    cRZAutoRefCount<cITSStringSet> texts;
    if (LoadResource(persist, key, cITSStringSet::kIid, texts)) {
        CharacterTexts current, original;
        current.ReadFrom(*texts.Get(), kRunningLanguage);
        original.ReadFrom(*texts.Get(), kDefaultLanguage);
        if (current.mFirstName.mString != original.mFirstName.mString ||
            current.mFamilyName.mString != original.mFamilyName.mString) {
            persist.ReopenSegment(segment);
            original.WriteTo(*texts.Get(), kRunningLanguage);
            texts->Commit();
        }
    }
    persist.GetResourceManager()->RemoveSegment(segment);
    segment->Close();
}

void CopyAllCharacterNames()
{
    ifaces::cITSPersistSystem &persist = *PersistSystem();
    cRZString root;
    appinit::GetAppOptionText(kUserDataOption, &root, 1, 0, kEveryProduct);
    if (!DirectoryExists(&root)) return;

    dscan::PathList neighborhoods;
    DirectoryScan(&root, false, false, false).ListFolders(&neighborhoods, 0);
    for (const dscan::Path &neighborhood : neighborhoods) {
        cRZString directory;
        BuildNeighborhoodCharactersPath(&neighborhood.s, &directory, true, kEveryProduct);
        if (!DirectoryExists(&directory)) continue;
        DirectoryScan scan(&directory, false, false, false);
        ScanPackages(scan);
        dscan::PathList files;
        scan.ListFiles(&files);
        for (const dscan::Path &file : files) CopyCharacterNames(persist, directory, file.s);
    }
}

} // namespace

void __cdecl cTSStartupController::CopyUSToUKEnglishNames()
{
    constexpr uint32_t kUKEnglish = 2;

    ScopedRef service;
    AcquireSettingsService(&service);
    auto &settings = *static_cast<cIGZPropertySetString *>(service.mObject);
    const GZServiceString setting("copiedUSToUKEnglishNames");
    const bool isUKEnglish = appinit::LanguageManager()->GetLanguage() == kUKEnglish;
    gz::AnyBoolean copied(false);
    if (!isUKEnglish || !settings.GetPropertyValue(&setting, &copied) || !copied.mValue) {
        if (isUKEnglish) CopyAllCharacterNames();
        gz::AnyBoolean done(isUKEnglish);
        settings.SetProperty(&setting, &done);
    }
    service.ReleaseObject();
}
