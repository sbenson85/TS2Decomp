// ts::cTSAppFW in the standalone shape (lane FG). Built for size, as the game's (0xc26147..0xc2a7de are packed).
#include "rz/cRZProcessMemoryInfo.h"
#include "rz/RZMessageServer.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSAppFW.h"

#include "app/AppBase.h"
#include "app/AppCOMDirectors.h"
#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "world/cWorldDB.h"
#include "app/AppServices.h"
#include "app/AppServices3.h"
#include "app/ReportFinish.h"
#include "game/game.h"
#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/cCanvasW32.h"
#include "gz/cGZClipboardManager.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "gz/cGZRegistry.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZFrameWork.h"
#include "rz/COMDirectors.h"
#include "rz/DirectoryScan.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZWildcard.h"
#include "rz/cRZLanguageManager.h"
#include "app/AppServices2.h"
#include "app/IniFile.h"
#include "app/ProductInfo.h"
#include "app/ReportFinish.h"
#include "app/SpecialFolders.h"
#include "app/WinMain.h"
#include "gz/GZCOM.h"
#include "gz/cGZAny.h"
#include "rz/RZTextConvert.h"
#include "gz/cIGZPropertySet.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZCallbackSystemService.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZNetManager.h"
#include "rz/cRZNetSSLManager.h"
#include "rz/nGZLog.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "ts/DynamicLibraryList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAppFWHelpers.h"
#include "ts/cTSAppPropertyFiles.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSFamily.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUserToolHandler.h"

#define NOMINMAX
#include <windows.h>

#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <new>
#include "ifaces/cIGZFile.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMutex.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cRZMessage2Standard.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZCOMDllDirectorShape.h"

namespace ts {

namespace {

// Imports, called through owned IAT slots (tests point these slots at fakes).
constexpr IatSlot kIatRegisterWindowMessageA = &ts2_rva_d9a4e4;
constexpr IatSlot kIatCoInitialize = &ts2_rva_d9a6d4;
constexpr IatSlot kIatCoUninitialize = &ts2_rva_d9a6e8;
constexpr IatSlot kIatOpenEventA = &ts2_rva_d9a3e4;
constexpr IatSlot kIatSetEvent = &ts2_rva_d9a10c;
constexpr IatSlot kIatCloseHandle = &ts2_rva_d9a17c;

// Delegate at +0x80 (service 0x9b3798f7 / iid 0xfb3798e8): slot 3 forwards window messages.
class cITSPreTranslateDelegate : public cIGZUnknown {
public:
    virtual bool PreTranslateMessage(void *msg) = 0; // slot 3
};

// Esper service (0x8d127822 / 0xad127830): slot 4 ends an Esper session on shutdown.
class cITSEsperSession : public cIGZUnknown {
public:
    virtual uint32_t UnusedSlot() = 0; // slot 3 (not called here)
    virtual void EndSession() = 0;     // slot 4
};

// cIGZCmdLine::IsSwitchPresent(name, value, trimQuotes) and IsSwitchPresent(name), preserving the raw al byte returned
// by the command line (PreFrameworkInit forwards it verbatim to LaunchExceptionUploader). Distinct method names keep
// MSVC from reversing overloaded virtual slots in the vtable.
class cICmdLineSwitchView : public padslots::PurePadAfter<cIGZUnknown, 5> {
public:
    virtual uint8_t IsSwitchPresentWithValue(const cIGZString *name, cIGZString *value, uint32_t trimQuotes) = 0; // slot 8
    virtual uint8_t IsSwitchPresent(const cIGZString *name) = 0;                                                 // slot 9
};

uint8_t SwitchWithValue(cIGZCmdLine *commandLine, const char *name, cRZString *value)
{
    cRZString key(name);
    return reinterpret_cast<cICmdLineSwitchView *>(commandLine)->IsSwitchPresentWithValue(&key, value, 1);
}

uint8_t SwitchPresent(cIGZCmdLine *commandLine, const char *name)
{
    cRZString key(name);
    return reinterpret_cast<cICmdLineSwitchView *>(commandLine)->IsSwitchPresent(&key);
}

// A named mutex made the way the constructor makes them (a null from operator new, which the original tests for, is
// passed on as a null mutex).
cRZMutex *MakeMutex(const char *name)
{
    auto *mutex = static_cast<cRZMutex *>(::operator new(cRZMutex::kSize));
    if (!mutex) return nullptr;
    cRZString text(name);
    cRZMutex *made = mutex->Construct(*text.AsInterface());
    return made;
}

constexpr uint32_t kIidLogService = 0x287fb697; // the cIGZSystemService face of the log service and the file system
constexpr uint32_t kIidMessageStandard = 0x65297976;

// The application's message ids (DoMessage).
constexpr uint32_t kMsgStateQuery = 0xc3, kMsgReleaseObject60 = 0xcd, kMsgFlag4 = 0xce;
constexpr uint32_t kMsgFatal = 0xb627ad3, kMsgCrashData = 0xb627ad4, kMsgIgnoredA = 0xb627ad2, kMsgIgnoredB = 0xb627ad5;
constexpr uint32_t kMsgStringTables = 0xce1505fd;
constexpr uint32_t kStateQueryKey = 0x89b7dc8;

constexpr const char *kAppNameText = "Sims2.ini"; // InitOptions's text (0xe99000)

// ---- OnTick / Shutdown

constexpr IatSlot kIatSleep = &ts2_rva_d9a144;
constexpr uint32_t kSettingsService = 0x0ac1887e, kSettingsIid = 0x4bb0d269; // the property manager (0x1cbaf3)
constexpr uint32_t kViewService = 0xfb6372ee, kViewIid = 0x5b637209;         // 0x18ae10
constexpr uint32_t kEsperService = 0x8d127822, kEsperIid = 0xad127830;       // 0xc260e1
constexpr const char *kOnTickSleepTimeText = "onTickSleepTime";              // 0xe98c4c
constexpr const char *kEsperSessionText = "EsperSession";                    // 0xe98c1c
constexpr uint32_t kTickStateStep = 0xbea28c2;
constexpr uint32_t kMsgShutdown = 0xb466ab3;

// The framework service's slot 5 (GetSystemService(id, iid, out)) into a fresh reference, null when there is no service
// object: the 37-byte getters 0x1cbaf3, 0x18ae10, 0xc260e1.
void *QueryFrameworkService(uint32_t id, uint32_t iid)
{
    void *out = nullptr;
    if (cIGZFrameWork *service = RZFramework())
        As<ifaces::cGZFramework>(service)->GetSystemService(id, iid, &out);
    return out;
}

// A local reference the frame releases when an exception escapes; Release() is the normal path's explicit release.
struct LocalReference {
    void *mObject;
    explicit LocalReference(void *object) : mObject(object) {}
    LocalReference(const LocalReference &) = delete;
    LocalReference &operator=(const LocalReference &) = delete;
    ~LocalReference()
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
    }
    void Release()
    {
        void *object = mObject;
        mObject = nullptr;
        if (object) static_cast<cIGZUnknown *>(object)->Release();
    }
};

// A new standard message (RZMemory); null when the allocation failed.
cRZMessage2Standard *NewStandardMessage()
{
    return new cRZMessage2Standard;
}

// ---- PreFrameworkInit / SetupUserDataDirectories

// A cRZString on the stack, built and torn down by its own (hook-shaped) members.
struct Text {
    union {
        cRZString s;
    };
    Text() { s.Construct(); }
    explicit Text(const char *text) { s.Construct(text); }
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;
    ~Text() { s.Destruct(); }
    cIGZString &Face() { return *s.AsInterface(); }
};

// The options (cTSAppCommonImpl keys) these two read and write.
constexpr uint32_t kOptionResources = 0xec432753;          // "Res/" of the data root
constexpr uint32_t kOptionUserData = 0x2bcfce83;           // the user-data root
constexpr uint32_t kOptionAllUsersData = 0xebcfce8e;       // the all-users data root
constexpr uint32_t kOptionUserDataFolders = 0xcce45144;    // what the user-data folders are relative to
constexpr uint32_t kOptionNeighborhoods = 0x4c4324c5;
constexpr uint32_t kOptionConfig = 0xade2e3ba;
constexpr uint32_t kOptionLogs = 0x4d4896ba;
constexpr uint32_t kOptionLocale = 0x6cd89f8d;
constexpr uint32_t kOptionPackageDirectories = 0xcc9f6e91; // the directories holding eCAS.package / uitext.package
constexpr uint32_t kOptionLibraryConfiguration = 0x6c253729; // the ini file naming the libraries
constexpr uint32_t kOptionAppDirectory = 0x6bcfce93;         // where the executable and default libraries live
constexpr int32_t kProductMask = 0x20000;                  // this executable's product (0xb39360)

// Engine/path/command-line string constants (verified against 1.18.0.187 image).
constexpr const char *kProductNameText = "The Sims 2";                     // 0xe98108
constexpr const char *kEAGamesText = "EA Games";                           // 0xe9900c
constexpr const char *kUserDataModeText = "userDataMode";                  // 0xe99018
constexpr const char *kInstallText = "install";                            // 0xe99028
constexpr const char *kDevelopText = "develop";                            // 0xe99030
constexpr const char *kUserDataText = "UserData/";                         // 0xe99038
constexpr const char *kActiveUserDataDirText = "activeUserDataDir";        // 0xe98b80
constexpr const char *kTemplateDevText = "templatedev";                    // 0xda6394
constexpr const char *kHoodDevText = "nhdev";                              // 0xda63a0
constexpr const char *kNeighborhoodTemplateText = "NeighborhoodTemplate/"; // 0xe990e0
constexpr const char *kNeighborhoodsText = "Neighborhoods/";               // 0xe99044
constexpr const char *kLotCatalogText = "LotCatalog/";                     // 0xe990bc
constexpr const char *kActiveAllUsersDataDirText = "activeAllUsersDataDir"; // 0xe990f8
constexpr const char *kAllUsersDataText = "AllUsersData/";                 // 0xe99110
constexpr const char *kEmptyText = "";                                     // 0xd9b9d0
constexpr const char *kCasPackageName = "eCAS";                            // 0xe98f90
constexpr const char *kUiTextPackageName = "uitext";                       // 0xda62f4
constexpr const char *kPackageExtension = ".package";                      // 0xda62b0
constexpr const char *kNoExceptionUploadText = "noExceptionUpload";        // 0xe98b44
constexpr const char *kLocaleText = "Locale";                              // 0xe98f98
constexpr const char *kImeText = "IME";                                    // 0xe98fa0

constexpr int kFolderDocuments = 8, kFolderAllUsers = 9; // 0x1c50d6's folder kinds
constexpr uint32_t kImeServiceA = 0x2ac4516b, kImeServiceB = 0x2ac4516d;

// The user-data folders, relative to kOptionUserDataFolders, in the original's order.
struct UserDataFolder {
    uint32_t key;
    const char *text;
};
constexpr UserDataFolder kUserDataFolders[] = {
    {0x8ce453ed, "Neighborhoods/"}, {0x2d4852ce, "Collections/"}, {0x518033cd, "PetBreeds/"}, {0x31883954, "PetCoats/"},
    {0xad62b375, "Storytelling/"}, {0x6d93abe7, "Thumbnails/"},   {0x4dbdda90, "SC4Terrains/"}, {0x8dd48787, "Cameras/"},
    {0xcde2e39b, "Config/"},       {0x0df2a7ca, "LotCatalog/"},   {0x31a54f14, "LockedBins/"}, {0x71d33748, "Paintings/"},
};

// 0x1c5031 (ours, lane LY): DirectoryExists, else CreateDirectories.
void EnsureDirectory(Text &path) { folders::EnsureDirectory(&path.s); }

// "<special folder>/EA Games/<product>/": 0x1c50d6 (ours, lane LY: the shell folder of the kind, created when missing)
// with '/' separators.
void UserDataRoot(int folder, Text &path, const Text &product)
{
    folders::GetSpecialFolderPath(folder, &path.s, 1);
    cRZFileName::NormaliseSeparators(&path.s, '/');
    path.s.mString.append(kEAGamesText, 8);
    path.s.mString.push_back('/');
    path.s.mString.append(product.s.mString);
    path.s.mString.push_back('/');
}

} // namespace

// ---- 0xc26147: the bases, the members, then the switches of the process command line

cTSAppFW::cTSAppFW(uint32_t serviceId, const char *name, cIGZCmdLine *commandLine)
    : gz::cGZApp(serviceId, name), mPropertyFiles(nullptr), mSkipFirstTick(1), mOtherInstance(0), mOtherBodyShop(0), mDevelopMode(0),
      mMutex(nullptr), mPreTranslateDelegate(nullptr), mUnidentified88(0), mUnidentified8c(0), mUnidentified90(0), mShutdownMessage(0)
{
    mReporter.Construct();
    mString244.Construct();
    mCrashFlags = static_cast<uint8_t>(mCrashFlags & 0xf8); // bits 0..2 cleared, the rest as it was
    appbase::DebuggerPresentCached();                    // the answer is not used

    cRZString value;
    value.Construct();

    // "ExceptionHandling": the reporter is enabled only for "on" or "enabled" (absent, "off", "disabled" and anything
    // else leave it off).
    bool enableReporter = false;
    if (SwitchWithValue(commandLine, "ExceptionHandling", &value)) {
        if (value.mString == "on") enableReporter = true;
        else if (value.mString == "enabled") enableReporter = true;
        else if (value.mString == "off") enableReporter = false;
        else if (value.mString == "disabled") enableReporter = false;
    }
    appbase::ExceptionReporterObject *const reporter = &mReporter;
    reporter->SetEnabled(enableReporter);
    mShutdownMessage = ImportSlot<uint32_t(WINAPI *)(const char *), kIatRegisterWindowMessageA>()("EA_LAUNCHER_SHUTDOWN_REQUEST_SIMS2EP");

    {
        cRZString reportName, dumpName;
        dumpName.Construct("Sims2Exception"); // built first, passed second
        reportName.Construct("Sims2Exception");
        reporter->SetNames(&reportName, &dumpName);
        // The temporaries die in reverse order: the one built first (passed second) last.
        reportName.Destruct();
        dumpName.Destruct();
    }
    reporter->SetExecuteHandler(1);

    // "quietCrash" and "noExceptionUpload" become bits 0 and 1 of the flag byte; only bit 0 of the answer is used.
    {
        uint8_t quiet = SwitchPresent(commandLine, "quietCrash");
        mCrashFlags = static_cast<uint8_t>((mCrashFlags & ~1) | (quiet & 1));
        uint8_t noUpload = SwitchPresent(commandLine, "noExceptionUpload");
        mCrashFlags = static_cast<uint8_t>((mCrashFlags & ~2) | ((noUpload & 1) << 1));
    }

    mMessageIds.insert(kMsgStateQuery);
    mMessageIds.insert(kMsgStringTables);
    mMessageIds.insert(kMsgFlag4);
    mMessageIds.insert(kMsgReleaseObject60);

    ImportSlot<long(WINAPI *)(void *), kIatCoInitialize>()(nullptr);

    // The single-instance mutexes: the application's own is kept, the Body Shop's only probed.
    mMutex = MakeMutex("Global\\The Sims 2");
    cRZMutex *bodyShop = MakeMutex("Global\\The Sims 2 Body Shop");

    if (SwitchPresent(commandLine, "installUserData")) {
        // Both flags clear (one 16-bit store); the Body Shop mutex is released without having been taken.
        // ORIGINAL-BUG: ReleaseMutex on a mutex this thread does not own (fails harmlessly).
        mOtherInstance = 0;
        mOtherBodyShop = 0;
        As<ifaces::cIGZMutex>(bodyShop)->Unlock();
    } else {
        uint32_t ours = As<ifaces::cIGZMutex>(mMutex)->TryLock();
        mOtherInstance = ours == 0;
        uint32_t theirs = As<ifaces::cIGZMutex>(bodyShop)->TryLock();
        mOtherBodyShop = theirs == 0;
        if (theirs != 0) As<ifaces::cIGZMutex>(bodyShop)->Unlock();
    }
    static_cast<cIGZMutex *>(bodyShop)->Delete();

    // The switch the developers use to test the crash reporter: a write to address 4.
    if (SwitchPresent(commandLine, "crashTest")) *reinterpret_cast<volatile uint8_t *>(4) = 0x7b;

    value.Destruct();
}

// ---- 0xc266b9: the mutex unlocked and deleted (a null mutex faults, as in the original), COM released, the two
// hook-shaped members torn down, the delegate released; then the list, the id set and the bases (the compiler's)

cTSAppFW::~cTSAppFW()
{
    As<ifaces::cIGZMutex>(mMutex)->Unlock();
    static_cast<cIGZMutex *>(mMutex)->Delete();
    ImportSlot<void(WINAPI *)(), kIatCoUninitialize>()();
    mString244.Destruct();
    mReporter.Destruct();
    if (mPreTranslateDelegate) mPreTranslateDelegate->Release();
}

// ---- 0xc297fa and the folded AddRef / Release

bool cTSAppFW::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kIidMessageTarget) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
        AddRef();
        return true;
    }
    if (riid == kIidAppFW) {
        *out = static_cast<cITSAppFW *>(this);
        AddRef();
        return true;
    }
    if (gz::cGZApp::QueryInterface(riid, out)) return true;
    return cTSAppCommonImpl::QueryInterface(riid, out);
}

uint32_t cTSAppFW::AddRef() { return gz::cGZApp::AddRef(); }
uint32_t cTSAppFW::Release() { return gz::cGZApp::Release(); }

// ---- 0xc27c3e (cIGZSystemService slot 8): the installation checks, then the application's start-up work

namespace {

constexpr IatSlot kIatGetCommandLineW = &ts2_rva_d9a398;
constexpr IatSlot kIatGetDiskFreeSpaceExA = &ts2_rva_d9a3e0;
constexpr IatSlot kIatRegOpenKeyExA = &ts2_rva_d9a028;
constexpr IatSlot kIatRegQueryValueExA = &ts2_rva_d9a054;
constexpr IatSlot kIatRegCloseKey = &ts2_rva_d9a02c;
constexpr IatSlot kIatRegCreateKeyExA = &ts2_rva_d9a030;
constexpr IatSlot kIatRegSetValueExA = &ts2_rva_d9a024;
constexpr uint32_t kRegistryTextSize = 0x104;              // the key and value buffers of 0xc27a16

constexpr uint32_t kOptionControlDirectory = 0x2ce990aa; // where control0.dat / control1.dat are
constexpr uint32_t kOptionUserDataCheck = 0x4bcfce5e;    // the directory that must exist and have entries
constexpr const char *kExecutableName = "Sims2EP9.exe";  // 0x10819b8
constexpr const char *kSkinExtension = ".Sims2Skin";     // 0x1081a94
constexpr const char *kInstallUserDataText = "installUserData"; // 0xe98884
constexpr uint32_t kStringGroup = 0x7fa7dc7c;            // the group of the start-up error texts (table 0xb0 / 0xcd / 0xb5)
constexpr uint16_t kErrTableA = 0xb0, kErrTableB = 0xcd, kStrTableEdition = 0x12;
constexpr uint16_t kStrEntryB = 0xb, kStrEntryD = 0xd, kStrEntryE = 0xe;
constexpr uint64_t kMinimumFreeBytes = 2000000000;       // below this on the user-data drive: the disk-space question
constexpr uint32_t kMsgUserData = 0xebf16aac, kMsgLoadList = 0x2bea2063, kMsgLoadOne = 0xcbea26d7; // the start message's ids
constexpr uint32_t kSettingsTargetService = 0x9b3798f7, kSettingsTargetIid = 0xfb3798e8;       // 0xc260bc: the +0x80 delegate

using RegOpenKeyExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD, REGSAM, HKEY *);
using RegQueryValueExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD *, DWORD *, BYTE *, DWORD *);
using RegCloseKeyFn = LONG(WINAPI *)(HKEY);
using RegCreateKeyExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD, char *, DWORD, REGSAM, void *, HKEY *, DWORD *);
using RegSetValueExAFn = LONG(WINAPI *)(HKEY, const char *, DWORD, DWORD, const BYTE *, DWORD);

// GetProductPaths (0xcb4690, src/app/ProductInfo.h): the product's registry key ("Software\Electronic Arts\...\") and the
// executable's product directory (under the game's root), each copied out with its length when asked for.
void ProductPaths(const char *executable, char *key, uint32_t *keyLength, char *directory, uint32_t *directoryLength)
{
    product::GetProductPaths(executable, key, keyLength, directory, directoryLength, nullptr, nullptr, nullptr);
}

// A start-up error text (string table `table`, entry `entry`, group kStringGroup) assigned to `message`.
void AssignErrorText(Text &message, uint16_t table, uint16_t entry)
{
    cTSString text;
    text.Construct(table, entry, kStringGroup, cTSString::kStringTableType);
    reinterpret_cast<RZStringSlot *>(&message.s.mString)->Assign(text.mString.mString);
    text.Destruct();
}

// The skin file type: HKEY_CLASSES_ROOT\.Sims2Skin = "The Sims 2 Package Installer", and when that was set, the
// installer's DefaultIcon ("<dir>\CSBin\PackageInstaller.exe,1") and Shell\Open\Command ("<dir>\...exe "%1""). The
// last two keys' creation is not checked: a failed one sets the value on the handle left from before (closed).
void RegisterSkinFileType(const char *installDirectory)
{
    Text program(installDirectory);
    program.s.mString.append("\\CSBin\\PackageInstaller.exe", 0x1b);
    Text name("The Sims 2 Package Installer");
    Text iconKey, icon, commandKey, command;
    iconKey.s.mString = name.s.mString + "\\DefaultIcon";
    icon.s.mString = program.s.mString + ",1";
    commandKey.s.mString = name.s.mString + "\\Shell\\Open\\Command";
    command.s.mString = program.s.mString + " \"%1\"";

    const auto create = ImportSlot<RegCreateKeyExAFn, kIatRegCreateKeyExA>();
    const auto close = ImportSlot<RegCloseKeyFn, kIatRegCloseKey>();
    HKEY key;
    DWORD disposition;
    auto setDefault = [&](Text &value) {
        return ImportSlot<RegSetValueExAFn, kIatRegSetValueExA>()(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE *>(value.s.ToChar()), value.s.Strlen() + 1);
    };
    if (create(HKEY_CLASSES_ROOT, kSkinExtension, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, &disposition) != ERROR_SUCCESS)
        return;
    const LONG set = setDefault(name);
    close(key);
    if (set != ERROR_SUCCESS) return;
    create(HKEY_CLASSES_ROOT, iconKey.s.ToChar(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, &disposition);
    setDefault(icon);
    close(key);
    create(HKEY_CLASSES_ROOT, commandKey.s.ToChar(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, &disposition);
    setDefault(command);
    close(key);
}

} // namespace

// The start-up work after the checks passed (the second half of Init 0xc27c3e).
void cTSAppFW::StartUp(char *productKey, uint32_t *keyLength, char *installDirectory, uint32_t *directoryLength, const char *newerExecutable)
{
    mSkipFirstTick = 1;
    cIGZFrameWork *framework = RZFramework();
    cIGZCmdLine *commandLine = framework->CommandLine();
    ProductPaths(newerExecutable, productKey, keyLength, installDirectory, directoryLength);
    if (installDirectory[0]) RegisterSkinFileType(installDirectory);
    framework->AddToTick(static_cast<cIGZSystemService *>(this));
    {
        LocalReference delegate{QueryFrameworkService(kSettingsTargetService, kSettingsTargetIid)}; // 0xc260bc
        reinterpret_cast<RZUnknownSlot *>(&mPreTranslateDelegate)->Assign(delegate.mObject);
        delegate.Release();
    }

    // The start message: installUserData, or the neighbourhood / lot to load (one, or a ';' list), else the default.
    cRZMessage2Standard *message = NewStandardMessage();
    if (message) message->AddRef();
    {
        Text value;
        if (SwitchPresent(commandLine, kInstallUserDataText)) {
            As<ifaces::cIGZMessage2Standard>(message)->SetType(kMsgUserData);
            As<ifaces::cIGZMessage2Standard>(message)->SetData1(0x8000);
        } else if (SwitchWithValue(commandLine, "load", &value.s)) {
            if (value.s.Find(";", 0, true) != -1) {
                As<ifaces::cIGZMessage2Standard>(message)->SetType(kMsgLoadList);
                As<ifaces::cIGZMessage2Standard>(message)->SetData1(0);
                As<ifaces::cIGZMessage2Standard>(message)->SetData2(0xffffffff);
            } else {
                As<ifaces::cIGZMessage2Standard>(message)->SetType(kMsgLoadOne);
                As<ifaces::cIGZMessage2Standard>(message)->SetData1(0);
            }
            auto *copy = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
            if (copy) copy->Construct(value.s, 0, 0xffffffff);
            As<ifaces::cIGZMessage2Standard>(message)->SetExtra(copy);
        } else {
            As<ifaces::cIGZMessage2Standard>(message)->SetType(kMsgUserData);
            As<ifaces::cIGZMessage2Standard>(message)->SetData1(0);
        }
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->SetAlwaysClearQueueOnTick(false);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message, false);

        // sysMem=<megabytes>: what the crash report gives as the memory (cRZVersion::GetMemory's override).
        if (SwitchWithValue(commandLine, "sysMem", &value.s)) {
            const int megabytes = std::atoi(value.s.ToChar());
            if (megabytes) appbase::SetSystemMemoryOverride(static_cast<uint32_t>(megabytes), static_cast<uint32_t>(megabytes));
        }

        // A property set for the configuration (+0x60, no null test) and the globals' target.
        auto *target = static_cast<cITSConfigurationManager *>(static_cast<cITSGlobals *>(TSGlobals())->GetConfigurationManager());
        void *memory = ::operator new(sizeof(::cGZPropertySetString));
        ::cGZPropertySetString *properties = nullptr;
        if (memory) {
            std::memset(memory, 0, sizeof(::cGZPropertySetString));
            properties = ::cGZPropertySetStringAdapters::Construct(memory, nullptr); // 0x22b157
        }
        if (properties) properties->AddRef();
        mPropertyFiles->LoadGlobalInto(properties);
        target->SetListener(properties);
        if (properties) properties->Release();
    }
    if (message) message->Release();
}

// Before anything else: neither another instance nor the Body Shop running, and no newer product installed (0xcb4cc0),
// both control files present (control<i>.dat in option 0x2ce990aa) and, unless the globals' slot 31 says so, the
// product's registry key and installation directory known (then 0xc2896d), and the user-data directory (option
// 0x4bcfce5e) existing with entries. Each failure picks a string-table text; a newer product is accepted with the
// process's own activeUserDataDir switch, else its DisplayName goes into the text. Then the free space on the user-data
// drive is checked (below 2 GB: a question box, false when declined). Any failure: the fatal message box and false.
// Otherwise the start-up work: the skin file type registered, the application added to the tick, the +0x80 delegate
// taken from the framework, the start message (installUserData / load) posted, the sysMem override, and a property set
// handed to the configuration and to the globals' target.
bool cTSAppFW::Init()
{
    bool result = true;
    bool installBroken = false; // a control file missing, or the product's paths unknown
    bool userDataOk = true;
    char installDirectory[0x104] = {};
    char productKey[0x104] = {};
    uint32_t keyLength = 0x104, directoryLength = 0x104;
    char newerExecutable[0x104] = {}; // FindNewerProduct leaves it untouched when ListProductExecutables fails
    bool newerProduct = product::FindNewerProduct(newerExecutable, nullptr);

    // The process's own command line (not the framework's).
    const wchar_t *wide = ImportSlot<const wchar_t *(WINAPI *)(), kIatGetCommandLineW>()();
    Text commandText;
    ConvertBytesToString(wide, static_cast<uint32_t>(std::wcslen(wide)), 0x10, &commandText.Face());
    cRZCmdLine processCommandLine(commandText.s.ToChar());

    if (!mOtherInstance && !mOtherBodyShop && !newerProduct) {
        {
            Text path, directory;
            appinit::GetAppOptionText(kOptionControlDirectory, &directory.s, 1, 0, 0xffffffff);
            bool controlFiles = true;
            for (int i = 0; i < 2 && controlFiles; ++i) {
                path.s.Sprintf("%scontrol%d.dat", directory.s.ToChar(), i);
                cRZFile *file = new cRZFile; // the game tests the allocation (dead with a throwing new)
                file->AddRef();
                file->SetPath(path.Face());
                if (!file->Exists()) {
                    installBroken = true;
                    controlFiles = false;
                }
                file->Release();
            }
            if (controlFiles) {
                if (static_cast<cITSGlobals *>(TSGlobals())->TestingCheatsEnabled()) {
                    appfw::IsUserAdministrator();
                } else {
                    ProductPaths(kExecutableName, productKey, &keyLength, installDirectory, &directoryLength);
                    if (!productKey[0] || !installDirectory[0]) installBroken = true;
                    else appfw::IsUserAdministrator();
                }
            }
        }
        Text userData;
        userDataOk = static_cast<uint8_t>(appinit::GetAppOptionText(kOptionUserDataCheck, &userData.s, 1, 0, 0xffffffff)) != 0;
        if (userDataOk) {
            userDataOk = as2::DirectoryExists(&userData.s);
            if (userDataOk) {
                // Our directory scan (lane LY), through its adapters (the entry points tests stand in for).
                alignas(::DirectoryScan) uint8_t scanMemory[sizeof(::DirectoryScan)];
                ::DirectoryScan *scan = DirectoryScanAdapters::Construct(scanMemory, nullptr, &userData.s, true, false, false);
                userDataOk = scan->mCount != 0;
                DirectoryScanAdapters::Destruct(scan, nullptr);
            }
        }
    }

    Text message;
    if (mOtherInstance) AssignErrorText(message, kErrTableA, 2);
    if (mOtherBodyShop) {
        AssignErrorText(message, kErrTableB, 1);
        if (message.s.mString.empty()) appfw::BodyShopProductName(&message.Face());
    }
    if (installBroken) AssignErrorText(message, kErrTableA, 3);
    if (!userDataOk) AssignErrorText(message, kErrTableB, 3);
    bool accepted = false;
    if (newerProduct) {
        Text name(kActiveUserDataDirText);
        accepted = processCommandLine.IsSwitchPresent(name.Face());
    }
    if (accepted) {
        newerProduct = false;
    } else if (newerProduct) {
        // The newer product's DisplayName (HKEY_CURRENT_USER\<its key>) in the text.
        Text name;
        char key[0x104] = {};
        uint32_t length = 0x104;
        ProductPaths(newerExecutable, key, &length, nullptr, nullptr);
        HKEY handle;
        if (ImportSlot<RegOpenKeyExAFn, kIatRegOpenKeyExA>()(HKEY_CURRENT_USER, key, 0, KEY_READ, &handle) == ERROR_SUCCESS) {
            DWORD type, size = 0x104;
            char displayName[0x104] = {}; // zeroed so a missing DisplayName value does not read stack garbage
            ImportSlot<RegQueryValueExAFn, kIatRegQueryValueExA>()(handle, "DisplayName", nullptr, &type, reinterpret_cast<BYTE *>(displayName), &size);
            ImportSlot<RegCloseKeyFn, kIatRegCloseKey>()(handle);
            Text text(displayName);
            ConvertBytesToString(text.s.ToChar(), text.s.Strlen(), -1, &name.Face());
        }
        cTSString format;
        format.Construct(0xb5, 9, kStringGroup, cTSString::kStringTableType);
        message.s.Sprintf(format.mString.ToChar(), name.s.ToChar());
        format.Destruct();
    }

    // The free space where the user data goes.
    ULARGE_INTEGER available{}, total{}, free{};
    {
        Text userData, system;
        appinit::GetAppOptionText(kOptionUserData, &userData.s, 1, 0, 0xffffffff);
        RZText::ConvertStringToString(userData.Face(), system.Face(), -1);
        ImportSlot<BOOL(WINAPI *)(const char *, ULARGE_INTEGER *, ULARGE_INTEGER *, ULARGE_INTEGER *), kIatGetDiskFreeSpaceExA>()(
            system.s.ToChar(), &available, &total, &free);
        if (free.QuadPart < kMinimumFreeBytes) {
            cTSString question;
            question.Construct(kErrTableA, 4, kStringGroup, cTSString::kStringTableType);
            const bool goOn = winmain::AskYesNo(question.mString.ToChar(), winmain::AppCaptionString().ToChar());
            question.Destruct();
            if (!goOn) result = false;
        }
        if (result) {
            if (mOtherInstance || mOtherBodyShop || installBroken || !userDataOk || newerProduct) {
                winmain::ShowFatalMessage(message.s.ToChar(), winmain::AppCaptionString().ToChar());
                result = false;
            } else {
                StartUp(productKey, &keyLength, installDirectory, &directoryLength, newerExecutable);
            }
        }
    }
    return result;
}

// ---- 0xc28fcc (cIGZSystemService slot 10): the first tick after construction only clears the flag; the others read
// the "onTickSleepTime" setting (and sleep that long when it is set) and step four cached services; every tick then
// asks the view service's flags and refreshes it unless bit 3 is set

bool cTSAppFW::OnTick(uint32_t)
{
    if (mSkipFirstTick) {
        mSkipFirstTick = 0;
    } else {
        // The settings service (0x1cbaf3; used without a null test, as the original).
        LocalReference settings{QueryFrameworkService(kSettingsService, kSettingsIid)};
        gz::AnyUint32 sleepTime{0};
        bool haveSleep;
        {
            GZServiceString name(kOnTickSleepTimeText);
            haveSleep = static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&name, &sleepTime);
        }
        if (haveSleep) ImportSlot<void(WINAPI *)(DWORD), kIatSleep>()(sleepTime.mValue);
        if (As<ifaces::cITSGameStateController>(GetGameStateController())->GetModeId() == kTickStateStep)
            static_cast<cITSSimulator *>(GetCachedSimulator())->Simulate();
        if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB()))
            if (cITSUserToolHandler *const tools = toolbar->GetToolHandler()) tools->DispatchQueued();
        As<ifaces::cITSSGSystem>(nTSSG::GetCachedStateService())->Update();
        settings.Release(); // ScopedRef::ReleaseObject 0x1cbd79
    }
    // The view service (0x18ae10; used without a null test).
    LocalReference view{QueryFrameworkService(kViewService, kViewIid)};
    auto *window = static_cast<nGZGraphic4::cICanvasW32Behavior *>(view.mObject);
    if (!(window->GetPowerFlags() & 8)) window->Repaint();
    view.Release(); // RZAutoRef::ReleaseObject 0x1466e0
    return true;
}

// ---- 0xc2a1e3 (cIGZSystemService slot 9): a memory snapshot taken (unused), the shutdown message sent, the delegate
// dropped, the application removed from the framework and from its message ids, the configuration at +0x60 saved and
// deleted, and with the EsperSession switch the esper service told and the exception uploader started

bool cTSAppFW::Shutdown()
{
    rz::cRZProcessMemoryInfo memory; // sampled; nothing reads it
    memory.Snapshot(nullptr);

    // A standard message (RZMalloc 0x1c03b7, 0x1c033d), referenced when the allocation worked, then used untested.
    cRZMessage2Standard *message = NewStandardMessage();
    if (message) message->AddRef();
    As<ifaces::cIGZMessage2Standard>(message)->SetType(kMsgShutdown);
    void *server = GetCachedMessageServer();
    As<ifaces::cIGZMessageServer2>(server)->MessageSend(message);

    reinterpret_cast<RZUnknownSlot *>(&mPreTranslateDelegate)->Assign(nullptr);
    RZFramework()->RemoveFromTick(static_cast<cIGZSystemService *>(this));
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);

    // The configuration: saved with no null test (a null +0x60 faults, as in the original), then deleted.
    mPropertyFiles->Save();
    if (cTSAppPropertyFiles *files = mPropertyFiles) {
        files->Destruct();
        ::operator delete(files, cTSAppPropertyFiles::kSize);
    }
    mPropertyFiles = nullptr;

    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    if (SwitchPresent(commandLine, kEsperSessionText)) {
        LocalReference session{QueryFrameworkService(kEsperService, kEsperIid)}; // 0xc260e1
        if (session.mObject) static_cast<cITSEsperSession *>(session.mObject)->EndSession();
        LaunchExceptionUploader(0, 1, 1);
        session.Release();
    }
    if (message) message->Release();
    return true;
}
// ---- 0xc290d8 (cIGZApp slot 6): the CAS and UI text packages of every package directory opened and kept, the
// reporter pointed at the log directory (and the exception uploader started), the resource configuration and the
// locale option, the IME services unless the IME switch turns them off, the configuration object at +0x60 built and
// loaded, and the application registered for its message ids

bool cTSAppFW::PreFrameworkInit()
{
    Text cas(kCasPackageName), uiText(kUiTextPackageName);
    {
        OptionStringList directories; // 0x20e147 / 0x20fadb
        appinit::GetAppOptionList(kOptionPackageDirectories, &directories, 1, 0, 0xffffffff);
        // The directories last to first (the original's reverse walk).
        for (auto it = directories.rbegin(); it != directories.rend(); ++it) {
            Text path;
            for (const Text *name : {&cas, &uiText}) {
                Text extension(kPackageExtension);
                path.s.mString = (it->c_str() + name->s.mString) + std::move(extension.s.mString);
                if (!cRZFile::PathExists(path.Face())) continue;
                cRZFile *file = new cRZFile(path.s.ToChar());
                file->Open(1, 2, 1);
                file->AddRef();
                LocalReference held{file};
                static_cast<cIGZUnknown *>(held.mObject)->AddRef(); // the list's copy of the reference (0x213c8e)
                mList.emplace_back(held.mObject);
                held.Release();
            }
        }
        cIGZFrameWork *framework = RZFramework();
        cIGZCmdLine *commandLine = framework->CommandLine();
        {
            Text logs;
            appinit::GetAppOptionText(kOptionLogs, &logs.s, 1, 0, 0xffffffff);
            mReporter.SetDirectory(&logs.s);
            mReporter.AddListener(static_cast<cIGZMessageTarget2 *>(this));
            const uint32_t noUpload = SwitchPresent(commandLine, kNoExceptionUploadText);
            LaunchExceptionUploader(static_cast<uint8_t>(noUpload), 0, 0); // the answer's byte, as the original
            cTSAppCommonImpl::ReadResourceConfiguration();

            // The locale option: "Locale/<language name>/" under the resource directory.
            Text locale(kLocaleText), language;
            static_cast<cIGZLanguageManager *>(appinit::GetLanguageService())->HasLanguageName(&language.s, 0);
            locale.s.mString.append("/", 1);
            locale.s.mString.append(language.s.mString);
            locale.s.mString.append("/", 1);
            appinit::AddAppOption(kOptionLocale, kOptionResources, locale.s.Data(), 0, 0xffffffff);
            RegisterRegistryHandlers();

            // The IME services: on unless the IME switch says "off" or "disabled" (any case).
            Text ime;
            bool imeOn = true;
            if (SwitchWithValue(commandLine, kImeText, &ime.s)) {
                reinterpret_cast<cRZStringHelpers *>(&ime.s)->LowerCase();
                const std::string &v = ime.s.mString;
                if (v == "off" || v == "disabled") imeOn = false;
            }
            if (imeOn) {
                cIGZCOM *director = GZCOM();
                LocalReference first{nullptr};
                if (static_cast<uint8_t>(director->GetClassObject(kImeServiceA, kIidLogService, &first.mObject)))
                    framework->AddSystemService(static_cast<cIGZSystemService *>(first.mObject));
                LocalReference second{nullptr};
                if (static_cast<uint8_t>(director->GetClassObject(kImeServiceB, kIidLogService, &second.mObject)))
                    framework->AddSystemService(static_cast<cIGZSystemService *>(second.mObject));
                second.Release();
                first.Release();
            }

            // The configuration object (0xf0 bytes), built and loaded without null tests.
            void *memory = ::operator new(cTSAppPropertyFiles::kSize);
            mPropertyFiles = memory ? static_cast<cTSAppPropertyFiles *>(memory)->Construct(true) : nullptr;
            mPropertyFiles->SetupPaths();
            mPropertyFiles->LoadProperties();
            mPropertyFiles->LoadConfigProperties();
            mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
        }
    }
    return true;
}

// ---- 0xc27a16: the product's registered name

void cTSAppFW::RegisteredProductName(cIGZString *out)
{
    char key[kRegistryTextSize] = {};
    uint32_t keyLength = kRegistryTextSize;
    char name[kRegistryTextSize] = "The Sims 2 Legacy";
    DWORD nameLength = kRegistryTextSize;
    DWORD type;
    ProductPaths("Sims2.exe", key, &keyLength, nullptr, nullptr);
    HKEY handle;
    if (ImportSlot<RegOpenKeyExAFn, kIatRegOpenKeyExA>()(HKEY_CURRENT_USER, key, 0, KEY_READ, &handle) != ERROR_SUCCESS) return;
    // The answer is not checked: a missing value leaves the default text.
    ImportSlot<RegQueryValueExAFn, kIatRegQueryValueExA>()(handle, "DisplayName", nullptr, &type, reinterpret_cast<BYTE *>(name),
                                                           &nameLength);
    ImportSlot<RegCloseKeyFn, kIatRegCloseKey>()(handle);
    out->FromChar(name);
    // The text converted onto itself from the ANSI code page.
    const uint32_t length = out->Strlen();
    const char *data = out->Data();
    ConvertBytesToString(data, length, -1, out);
}

// ---- 0xc2a7de (cITSAppCommon slot 15): the base's directories, then the user-data layout. Install mode (the default,
// or userDataMode=install): the folders under "UserData/" of the resources, the user-data and all-users roots in
// "<Documents>/EA Games/<product>/" (or the activeUserDataDir / activeAllUsersDataDir switches) created, and the
// templatedev / nhdev overrides. Develop mode (userDataMode=develop, +0x70 = 1): the folders under the user-data root,
// which stays "UserData/" of the resources (falling back to the Documents root when that does not exist), the same for
// "AllUsersData/". Then the log directory is created.

bool cTSAppFW::SetupUserDataDirectories()
{
    if (!cTSAppCommonImpl::SetupUserDataDirectories()) return false;
    Text product(kProductNameText);
    RegisteredProductName(&product.Face());
    Text documents;
    UserDataRoot(kFolderDocuments, documents, product);
    Text allUsers;
    UserDataRoot(kFolderAllUsers, allUsers, product);
    mDevelopMode = 0;
    Text mode;
    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    if (SwitchWithValue(commandLine, kUserDataModeText, &mode.s)) {
        if (mode.s.IsEqual(kInstallText, 0xffffffff, false)) mDevelopMode = 0;
        else if (mode.s.IsEqual(kDevelopText, 0xffffffff, false)) mDevelopMode = 1;
    }

    if (mDevelopMode == 0) {
        AddOption(kOptionUserDataFolders, kOptionResources, kUserDataText, 0, -1);
        for (const UserDataFolder &f : kUserDataFolders) AddOption(f.key, kOptionUserDataFolders, f.text, 0, -1);
        Text userData;
        appinit::GetAppOptionText(kOptionUserDataFolders, &userData.s, 1, 0, 0xffffffff);
        Text active;
        bool useDocuments = true;
        if (SwitchWithValue(commandLine, kActiveUserDataDirText, &active.s)) {
            inifile::AbsolutePathString(&active.s, &active.s);
            cRZFileName::NormaliseSeparators(&active.s, '/');
            useDocuments = active.s.mString == userData.s.mString;
        }
        if (useDocuments) active.s.mString = documents.s.mString;
        EnsureDirectory(active);
        AddOption(kOptionUserData, 0, active.s.Data(), 0, -1);

        const bool templateDev = SwitchPresent(commandLine, kTemplateDevText) != 0;
        const bool hoodDev = SwitchPresent(commandLine, kHoodDevText) != 0;
        if (templateDev || hoodDev) {
            AddOption(0xce9b3252, 0, nullptr, 0, -1);
            AddOption(0x8ce453ed, 0, nullptr, 0, -1);
            AddOption(kOptionNeighborhoods, 0, nullptr, 0, -1);
            if (templateDev)
                AddOption(kOptionNeighborhoods, kOptionResources, kNeighborhoodTemplateText, 1, kProductMask);
            else
                AddOption(kOptionNeighborhoods, kOptionUserDataFolders, kNeighborhoodsText, 1, kProductMask);
            AddOption(0xdf2a7ca, 0, nullptr, 0, -1);
            AddOption(0x8c5aedd5, 0, nullptr, 0, -1);
            AddOption(0x8c5aedd5, kOptionUserDataFolders, kLotCatalogText, 0, -1);
        }

        Text activeAllUsers;
        if (SwitchWithValue(commandLine, kActiveAllUsersDataDirText, &activeAllUsers.s)) {
            inifile::AbsolutePathString(&activeAllUsers.s, &activeAllUsers.s);
            cRZFileName::NormaliseSeparators(&activeAllUsers.s, '/');
        } else {
            activeAllUsers.s.mString = allUsers.s.mString;
        }
        EnsureDirectory(activeAllUsers);
        AddOption(kOptionAllUsersData, 0, activeAllUsers.s.Data(), 0, -1);
    } else {
        AddOption(kOptionUserDataFolders, kOptionUserData, kEmptyText, 0, -1);
        for (const UserDataFolder &f : kUserDataFolders) AddOption(f.key, kOptionUserDataFolders, f.text, 0, -1);
        AddOption(kOptionUserData, kOptionResources, kUserDataText, 0, -1);
        Text userData;
        appinit::GetAppOptionText(kOptionUserData, &userData.s, 1, 0, 0xffffffff);
        if (!as2::DirectoryExists(&userData.s)) {
            AddOption(kOptionUserData, kOptionResources, nullptr, 0, -1);
            AddOption(kOptionUserData, 0, documents.s.Data(), 0, -1);
            EnsureDirectory(documents);
        }
        AddOption(kOptionAllUsersData, kOptionResources, kAllUsersDataText, 0, -1);
        Text allUsersData;
        appinit::GetAppOptionText(kOptionAllUsersData, &allUsersData.s, 1, 0, 0xffffffff);
        if (!as2::DirectoryExists(&allUsersData.s)) {
            AddOption(kOptionAllUsersData, kOptionResources, nullptr, 0, -1);
            AddOption(kOptionAllUsersData, 0, allUsers.s.Data(), 0, -1);
            EnsureDirectory(allUsers);
        }
        Text config;
        appinit::GetAppOptionText(kOptionConfig, &config.s, 1, 0, 0xffffffff);
        EnsureDirectory(config);
    }

    Text logs;
    appinit::GetAppOptionText(kOptionLogs, &logs.s, 1, 0, 0xffffffff);
    EnsureDirectory(logs);
    return true;
}

// ---- 0xc26bf5: the application director added to the root and started, the language, then the audio director

bool cTSAppFW::AddCOMDirectorsHere()
{
    rz::cRZCOMDllDirector *app = comdir::GetDirector(comdir::kDir_TSAppFW);
    GetCOMDirector()->AddDirector(app);
    rz::cRZCOMDllDirector *director = comdir::GetDirector(comdir::kDir_TSAppFW);
    director->OnStart(GZCOM());
    appinit::InitLanguage();
    appcom::AddAudioDirector();
    return false; // the original's al is whatever the tail-called AddAudioDirector left (no caller reads it)
}

// ---- 0xc267fb: the application's services, created and registered with the framework (docs/startup-map.md 4.5)

bool cTSAppFW::AddApplicationServicesHere()
{
    cIGZFrameWork *framework = RZFramework();
    auto add = [framework](void *service) { framework->AddSystemService(static_cast<cIGZSystemService *>(service)); };
    auto faceAt = [](void *object, uint32_t offset) -> void * {
        return object ? static_cast<char *>(object) + offset : nullptr;
    };
    RZUnknownSlot held{nullptr}; // the original's one smart pointer, reused for three services

    // The allocator service: referenced through its +0 face for the whole call, registered through its +4 face.
    void *const allocatorMemory = ::operator new(cGZAllocatorService::kSize);
    auto *allocator = allocatorMemory ? cGZAllocatorServiceAdapters::Construct(allocatorMemory, nullptr) : nullptr;
    if (allocator) reinterpret_cast<cIGZUnknown *>(allocator)->AddRef();
    add(faceAt(allocator, 4));

    // The log service: named first (its +0x1c face, slot 20; no null test), then registered through its own
    // QueryInterface into the smart pointer (emptied first).
    void *const logMemory = ::operator new(nGZLog::cService::kSize);
    auto *log = logMemory ? nGZLog::cServiceAdapters::Construct(logMemory, nullptr) : nullptr;
    static_cast<nGZLog::cIService *>(log)->SetOutputGroupLevel("AppDebugger", "NoGroup", 4);
    if (void *old = held.mObject) {
        held.mObject = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
    reinterpret_cast<cIGZUnknown *>(log)->QueryInterface(kIidLogService, &held.mObject);
    add(held.mObject);

    // The property manager, assigned to the smart pointer (which releases the log service's reference).
    void *const propertiesMemory = ::operator new(cGZPropertyManagerString::kSize);
    held.Assign(faceAt(propertiesMemory ? cGZPropertyManagerStringAdapters::Construct(propertiesMemory, nullptr) : nullptr,
                       cGZPropertyManagerString::kSystemFace));
    add(held.mObject);

    void *const netMemory = ::operator new(cRZNetManager::kSize);
    add(faceAt(netMemory ? cRZNetManagerAdapters::Construct(netMemory, nullptr) : nullptr, cRZNetManager::kSystemFace));
    void *const sslMemory = ::operator new(cRZNetSSLManager::kSize);
    add(faceAt(sslMemory ? cRZNetSSLManagerAdapters::Construct(sslMemory, nullptr) : nullptr, cRZNetSSLManager::kSystemFace));

    // The file system: its +0x1c face held for the rest of the call, registered through its QueryInterface when that
    // answers.
    void *const fileSystemMemory = ::operator new(cGZFileSystem::kSize);
    void *fileSystem = faceAt(fileSystemMemory ? cGZFileSystemAdapters::Construct(fileSystemMemory, nullptr) : nullptr, cGZFileSystem::kFace);
    if (fileSystem) static_cast<cIGZUnknown *>(fileSystem)->AddRef();
    if (void *old = held.mObject) {
        held.mObject = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
    static_cast<cIGZUnknown *>(fileSystem)->QueryInterface(kIidLogService, &held.mObject);
    if (held.mObject) add(held.mObject);

    bool result = false;
    if (SetupUserDataDirectories()) {
        appservices3::AppendIniCommandLine();
        appdebugger::SetupLogging();
        void *const timerMemory = ::operator new(cGZTimerService::kSize);
        add(timerMemory ? cGZTimerServiceAdapters::Construct(timerMemory, nullptr) : nullptr);
        void *const registryMemory = ::operator new(cGZRegistry::kSize);
        add(faceAt(registryMemory ? cGZRegistryAdapters::Construct(registryMemory, nullptr) : nullptr, 4));
        void *const clipboardMemory = ::operator new(cGZClipboardManager::kSize);
        add(faceAt(clipboardMemory ? cGZClipboardManagerAdapters::Construct(clipboardMemory, nullptr) : nullptr, 4));
        void *const callbacksMemory = ::operator new(cRZCallbackSystemService::kSize);
        cRZCallbackSystemService *const callbackService = callbacksMemory ? cRZCallbackSystemServiceAdapters::Construct(callbacksMemory, nullptr) : nullptr;
        void *callbacks = faceAt(callbackService, 4);
        if (callbacks) static_cast<cIGZUnknown *>(callbacks)->AddRef();
        add(callbacks);
        void *const globalsMemory = ::operator new(cTSGlobals::kSize);
        void *globals = faceAt(globalsMemory ? cTSGlobalsAdapters::Construct(globalsMemory, nullptr) : nullptr, 4);
        if (globals) static_cast<cIGZUnknown *>(globals)->AddRef();
        add(globals);
        void *const worldMemory = ::operator new(nTSWorld::cWorldDB::kSize);
        void *world = worldMemory ? nTSWorld::cWorldDBAdapters::Construct(worldMemory, nullptr) : nullptr;
        if (world) static_cast<cIGZUnknown *>(world)->AddRef();
        add(world);
        appinit::ReadApplicationOptions();
        if (world) static_cast<cIGZUnknown *>(world)->Release();
        if (globals) static_cast<cIGZUnknown *>(globals)->Release();
        if (callbacks) static_cast<cIGZUnknown *>(callbacks)->Release();
        result = true;
    }
    if (fileSystem) static_cast<cIGZUnknown *>(fileSystem)->Release();
    if (allocator) reinterpret_cast<cIGZUnknown *>(allocator)->Release();
    if (held.mObject) static_cast<cIGZUnknown *>(held.mObject)->Release();
    return result;
}

// ---- 0xc26c30 (cIGZApp slot 11): the debug libraries

namespace {

// The debug builds' libraries, loaded from the library directory when no configuration file names them.
constexpr const char *kDebugLibraries[] = {"GZLogMFCWinD.dll", "GZPerforceD.dll", "EdithEditorD.dll", "TSDebugD.dll",
                                           "TSTestD.dll",      "TSEsperD.dll",    "TSAutomation.dll"};

} // namespace

// The editor and debug libraries must have the executable's own file version; the libraries come from the configuration
// file (option 0x6c253729, with configuration "monolithic") when it exists and has a "DLLs" section, else the seven
// debug libraries in the library directory, all optional. The bench switches add "-perfTrackExecution" at the end of
// the command line; metrics / perf / perfTrackExecution / nosound are asked and the answers dropped. Then the list is
// loaded and torn down. Returns the list destructor's al: our adapter's 0 (the original's was what its operator delete
// left in eax; the caller ignores it). The list is ours (src/ts/DynamicLibraryList.h, lane LV; switched by lane LY), built
// and destroyed through its adapters, the entry points tests stand in for; `this` is not used.
bool cTSAppFW::AddDynamicLibrariesHere()
{
    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    alignas(DynamicLibraryList) uint8_t listMemory[sizeof(DynamicLibraryList)];
    DynamicLibraryList &libraries = *DynamicLibraryListAdapters::Construct(listMemory, nullptr);
    {
        alignas(appbase::cRZVersion) uint8_t versionMemory[sizeof(appbase::cRZVersion)];
        appbase::cRZVersion &version = *reinterpret_cast<appbase::cRZVersion *>(versionMemory)->Construct(); // the executable's
        {
            Text fileVersion;
            version.GetFileVersion(&fileVersion.s);
            for (const char *editor : {"EdithEditorD", "TSDebugD"}) {
                Text name(editor);
                libraries.RequireVersion(&name.s, &fileVersion.s, 1);
            }

            Text configuration;
            appinit::GetAppOptionText(kOptionLibraryConfiguration, &configuration.s, 1, 0, 0xffffffff);
            Text path, directory;
            appinit::GetAppOptionText(kOptionAppDirectory, &directory.s, 1, 0, 0xffffffff);
            bool configured = false;
            if (cRZFile::PathExists(configuration.Face())) {
                Text name("monolithic"); // 0x140fd0
                configured = libraries.ReadConfiguration(&configuration.Face(), &name.s);
            }
            if (!configured) {
                for (const char *library : kDebugLibraries) {
                    path.s.mString = directory.s.mString + library;
                    libraries.Add(&path.s, 0);
                }
            }

            const bool bench = SwitchPresent(commandLine, "benchLengthMS") || SwitchPresent(commandLine, "benchLengthSimTicks");
            if (bench) {
                Text argument("-perfTrackExecution");
                const int32_t end = commandLine->ArgC();
                commandLine->InsertArgument(argument.Face(), end);
            } else if (!SwitchPresent(commandLine, "metrics") && !SwitchPresent(commandLine, "perf")) {
                SwitchPresent(commandLine, "perfTrackExecution");
            }
            SwitchPresent(commandLine, "nosound");

            libraries.LoadAll();
            libraries.Report();
        }
        version.Destruct();
    }
    return DynamicLibraryListAdapters::Destruct(&libraries, nullptr) != 0;
}

// ---- 0xc296b4: the launcher's shutdown request becomes a standard message to the message server (and the launcher's
// event is signalled); any other message goes to the delegate at +0x80

bool cTSAppFW::PreTranslateMessage(void *msg)
{
    if (!msg) return false;
    uint32_t message = static_cast<const MSG *>(msg)->message;
    if (message == mShutdownMessage && mShutdownMessage != 0) {
        // A new standard message (RZMemory; referenced when the allocation worked, then used untested) with the id
        // 0x4beb45bb (slot 5) and the value 0x40000 (slot 11), posted (slot 4).
        cRZMessage2Standard *raw = NewStandardMessage();
        if (raw) raw->AddRef();
        As<ifaces::cIGZMessage2Standard>(raw)->SetType(0x4beb45bb);
        As<ifaces::cIGZMessage2Standard>(raw)->SetData1(0x40000);
        void *server = GetCachedMessageServer();
        As<ifaces::cIGZMessageServer2>(server)->MessagePost(raw, false);
        HANDLE event = ImportSlot<HANDLE(WINAPI *)(DWORD, BOOL, const char *), kIatOpenEventA>()(EVENT_MODIFY_STATE, FALSE, "EA_LAUNCHER_SHUTDOWN_REQUEST_SIMS2EP");
        if (event) {
            ImportSlot<BOOL(WINAPI *)(HANDLE), kIatSetEvent>()(event);
            ImportSlot<BOOL(WINAPI *)(HANDLE), kIatCloseHandle>()(event);
        }
        if (raw) raw->Release();
        return true;
    }
    if (mPreTranslateDelegate)
        return static_cast<cITSPreTranslateDelegate *>(mPreTranslateDelegate)->PreTranslateMessage(msg);
    return false;
}

// ---- folded 0x1457d0, 0xc299da, 0xc2a7bb

uint32_t cTSAppFW::GetWord70() { return mDevelopMode; }

void cTSAppFW::SetAppName(const char *text) { mName.mString.assign(text); }

bool cTSAppFW::InitOptions()
{
    AddOption(kOptionLibraryConfiguration, kOptionAppDirectory, kAppNameText, 0, -1);
    return FindProductDirectories();
}

// ---- 0xc27605: the application's messages (asked for the standard message interface first)

bool cTSAppFW::DoMessage(void *message)
{
    if (!message) return false;
    void *standard = nullptr;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(kIidMessageStandard, &standard)) {
        handled = true;
        switch (As<ifaces::cIGZMessage2Standard>(message)->GetType()) {
        case kMsgStateQuery: {
            void *value = nullptr;
            if (As<ifaces::cRZMessage2Standard>(standard)->GetString(kStateQueryKey, &value))
                UnlockNeighborhoodFiles(static_cast<cIGZString *>(value));
            if (value) static_cast<cIGZUnknown *>(value)->Release();
            break;
        }
        case kMsgReleaseObject60:
            if (mPropertyFiles) mPropertyFiles->Save();
            break;
        case kMsgFlag4:
            mCrashFlags |= 4;
            break;
        case kMsgFatal:
            ReportFatal();
            break;
        case kMsgCrashData:
            AddCrashData();
            break;
        case kMsgIgnoredA:
        case kMsgIgnoredB:
            break;
        case kMsgStringTables:
            LoadStringTableTexts();
            break;
        default:
            handled = false;
            break;
        }
    }
    if (standard) static_cast<cIGZUnknown *>(standard)->Release();
    return handled;
}

// The 0xce1505fd case: a cached service's slot 43 with 0xf000, the application string's text from table 0x99 entry 8,
// then six string-table texts into the game's text globals 0x10fda54.. (cRZStrings), each only when it was found; the
// first one goes through 0xc27961 with the language's slot 7 answer first.
void cTSAppFW::LoadStringTableTexts()
{
    constexpr uint32_t kGroupA = 0x7f2128d7, kGroupB = 0x7fa7dc7c, kType = cTSString::kStringTableType;
    constexpr uint16_t kTableA = 0x99;
    auto *service = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    service->OpenContentPaths(0xf000);
    {
        cTSString text;
        text.Construct(kTableA, 8, kGroupA, kType);
        reinterpret_cast<RZStringSlot *>(&mString244.mString)->Assign(text.mString.mString);
        text.Destruct();
    }
    cTSString texts[6];
    texts[0].Construct(1, kStrTableEdition, kGroupB, kType);
    texts[1].Construct(kTableA, 9, kGroupA, kType);
    texts[2].Construct(kTableA, 10, kGroupA, kType);
    texts[3].Construct(kTableA, kStrEntryB, kGroupA, kType);
    texts[4].Construct(kTableA, kStrEntryD, kGroupA, kType);
    texts[5].Construct(kTableA, kStrEntryE, kGroupA, kType);
    if (texts[0].mLoaded) {
        cTSString expanded;
        expanded.ConstructEmpty();
        const uint32_t language = static_cast<cIGZLanguageManager *>(appinit::GetLanguageService())->GetLanguage();
        appfw::AppendEditionSuffix(texts[0].mString.AsInterface(), expanded.mString.AsInterface(), language);
        reinterpret_cast<RZStringSlot *>(&ts2_rva_10fda54.mString)->Assign(expanded.mString.mString);
        expanded.Destruct();
    }
    cRZString *const globals[6] = {nullptr, &ts2_rva_10fda74, &ts2_rva_10fda94, &ts2_rva_10fdab4, &ts2_rva_10fdad4, &ts2_rva_10fdaf4};
    for (int i = 1; i < 6; ++i)
        if (texts[i].mLoaded) reinterpret_cast<RZStringSlot *>(&globals[i]->mString)->Assign(texts[i].mString.mString);
    for (int i = 5; i >= 0; --i) texts[i].Destruct();
}

// ---- lane MB: the helpers (0xc28b7d, 0xc28de0, 0xc28e32, 0xc2a3d6)

namespace {

constexpr const char *kNoIffUnlockingText = "noStupidIFFUnlocking"; // 0xdcd0dc
constexpr const char *kWildcardText = "*";                          // 0xda33f8

} // namespace

void cTSAppFW::LaunchExceptionUploader(uint8_t noUpload, uint8_t noLog, uint8_t esper)
{
    Text path;
    appinit::GetAppOptionText(kOptionAppDirectory, &path.s, 1, 0, 0xffffffff);
    path.s.mString.append("ExceptionUploader.exe");
    if (!cRZFile::PathExists(path.Face())) return;
    RZText::ConvertStringToString(path.Face(), path.Face(), -1);

    Text arguments("-logDir:");
    arguments.s.mString.push_back('"');
    {
        Text logs;
        appinit::GetAppOptionText(kOptionLogs, &logs.s, 1, 0, 0xffffffff);
        RZText::ConvertStringToString(logs.Face(), logs.Face(), -1);
        arguments.s.mString.append(logs.s.mString);
    }
    arguments.s.mString.push_back('"');

    // ORIGINAL-BUG: the original places "-noLog" / "-esper" at argv[2 + noUpload] with the raw byte, so a noUpload other
    // than 0 or 1 together with either of them writes past its five-entry argv. No caller does that (PreFrameworkInit
    // passes noLog = esper = 0, the others constants), so ours indexes as for 0 / 1 and stays in bounds.
    const char *argv[6] = {path.s.ToChar(), arguments.s.ToChar(), noUpload == 1 ? "-noUpload" : nullptr, nullptr, nullptr, nullptr};
    int next = noUpload == 1 ? 3 : 2;
    if (noLog == 1) argv[next++] = "-noLog";
    if (esper == 1) argv[next] = "-esper";
    // The program's own path with backslashes (in place: argv[0] still points at it).
    for (char &c : path.s.mString)
        if (c == '/') c = '\\';
    appfw::SpawnAndWait(path.s.mString.c_str(), argv);
}

void cTSAppFW::ReportFatal()
{
    RZFramework()->CommandLine(); // asked, not used
    if (!(mCrashFlags & 1)) {
        const char *caption = winmain::AppCaptionString().ToChar();
        winmain::ShowFatalMessage(mString244.AsInterface()->ToChar(), caption);
    }
    if (!(mCrashFlags & 2)) LaunchExceptionUploader(0, 1, 0);
}

void cTSAppFW::AddCrashData()
{
    mReporter.AddExtraData("Shutdown", (mCrashFlags & 4) ? "1" : "0", 1);
    alignas(appbase::cRZVersion) uint8_t versionMemory[sizeof(appbase::cRZVersion)];
    appbase::cRZVersion *version = reinterpret_cast<appbase::cRZVersion *>(versionMemory)->Construct();
    {
        Text host;
        // cRZVersion's host name (0x1c99d2, ret 8): GetComputerNameA, "localhost" when it fails and no default is given.
        version->GetHostName(&host.s, nullptr);
        mReporter.AddExtraData("HostName", host.s.mString.c_str(), 1);
        if (const uint32_t usage = appfw::ProcessPagefileUsage()) {
            Text memory;
            memory.Face().Sprintf("%uK", usage >> 10);
            mReporter.AddExtraData("MemoryUsage", memory.Face().ToChar(), 1);
        }
        if (auto *state = As<ifaces::cITSGameStateController>(GetGameStateController())) {
            if (ifaces::cITSNeighborhoodInfo *neighborhood = state->GetNeighborhoodInfo()) {
                mReporter.AddExtraData("Neighborhood Name", As<cIGZString>(neighborhood->GetName())->ToChar(), 1);
                mReporter.AddExtraData("Neighborhood Prefix", As<cIGZString>(neighborhood->GetFilePrefix())->ToChar(), 1);
            }
            if (cITSLotInfo *lot = As<nTSSG::cITSGameStateControllerLots>(state)->GetLotInfo())
                mReporter.AddExtraData("Lot Name", static_cast<cIGZString *>(lot->GetBaseName())->ToChar(), 1);
            if (ifaces::cITSFamily *family = state->GetActiveFamily())
                mReporter.AddExtraData("Family Name", As<cITSFamily>(family)->GetName()->ToChar(), 1);
        }
    }
    version->Destruct();
}

void cTSAppFW::UnlockNeighborhoodFiles(cIGZString *neighborhood)
{
    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    gz::AnyBoolean setting{0};
    bool found;
    {
        GZServiceString name(kNoIffUnlockingText);
        // The settings service (0x1cbaf3; used without a null test, as the original).
        LocalReference settings{QueryFrameworkService(kSettingsService, kSettingsIid)};
        found = static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&name, &setting);
        settings.Release(); // ScopedRef::ReleaseObject 0x1cbd79
    }
    bool noUnlocking = found && setting.mValue;
    // The same globals slot as Init's install-check skip lets the switch say it too.
    if (static_cast<cITSGlobals *>(TSGlobals())->TestingCheatsEnabled() &&
        SwitchPresent(commandLine, kNoIffUnlockingText))
        noUnlocking = true;
    if (noUnlocking) return;

    auto *packages = As<ifaces::cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    Text directory; // lives to the end, as the original's
    {
        // The neighbourhood's directory (0xc0b314: the neighbourhoods option, the name, a separator).
        BuildNeighborhoodPath(static_cast<const cIGZString *>(neighborhood), &directory.Face(), true, -1);
        alignas(::DirectoryScan) uint8_t scanMemory[sizeof(::DirectoryScan)];
        ::DirectoryScan *scan = DirectoryScanAdapters::Construct(scanMemory, nullptr, &directory.s, true, false, false);
        {
            Text pattern(kWildcardText);
            const uint32_t count = scan->mCount;
            for (uint32_t i = 0; i < count; ++i) {
                dscan::Entry *entry = DirectoryScanAdapters::EntryAt(scan, nullptr, i);
                if (!entry) continue;
                // The wildcard match (0x9cce18, case-insensitive).
                if (!RZWildcard::MatchCaseString(entry->mName.AsInterface(), &pattern.Face(), 0))
                    continue;
                Text path;
                DirectoryScanAdapters::FullPath(entry, nullptr, &path.s);
                packages->ReopenSegmentsForPath(&path.Face());
            }
        }
        DirectoryScanAdapters::Destruct(scan, nullptr);
    }
    Text manager;
    appinit::GetAppOptionText(kOptionNeighborhoods, &manager.s, 1, 0, 0xffffffff);
    manager.s.mString.append("NeighborhoodManager.package");
    packages->ReopenSegmentsForPath(&manager.Face());
}

// ---- adapters

cTSAppFW *__fastcall cTSAppFWAdapters::Construct(void *memory, void *, uint32_t serviceId, const char *name, cIGZCmdLine *commandLine)
{
    return ::new (memory) cTSAppFW(serviceId, name, commandLine);
}

void __fastcall cTSAppFWAdapters::Destruct(cTSAppFW *self, void *) { self->cTSAppFW::~cTSAppFW(); }

cTSAppFW *__fastcall cTSAppFWAdapters::DeletingDestructor(cTSAppFW *self, void *, uint32_t flags)
{
    self->cTSAppFW::~cTSAppFW();
    if (flags & 1) ::operator delete(self, sizeof(cTSAppFW));
    return self;
}

bool __fastcall cTSAppFWAdapters::QueryInterface(cTSAppFW *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSAppFW::QueryInterface(riid, out);
}

bool __fastcall cTSAppFWAdapters::Init(cTSAppFW *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSAppFW::Init();
}

bool __fastcall cTSAppFWAdapters::Shutdown(cTSAppFW *self, void *)
{
    [[msvc::forceinline_calls]] return self->cTSAppFW::Shutdown();
}

bool __fastcall cTSAppFWAdapters::OnTick(cTSAppFW *self, void *, uint32_t counter)
{
    [[msvc::forceinline_calls]] return self->cTSAppFW::OnTick(counter);
}

bool __fastcall cTSAppFWAdapters::PreFrameworkInit(cIGZApp *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::PreFrameworkInit();
}

bool __fastcall cTSAppFWAdapters::SetupUserDataDirectories(cTSAppCommonImpl *self, void *)
{
    __assume(self != nullptr);
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW &>(*self).cTSAppFW::SetupUserDataDirectories();
}

bool __fastcall cTSAppFWAdapters::AddDynamicLibrariesHere(cIGZApp *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::AddDynamicLibrariesHere();
}

bool __fastcall cTSAppFWAdapters::AddCOMDirectorsHere(cIGZApp *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::AddCOMDirectorsHere();
}

bool __fastcall cTSAppFWAdapters::AddApplicationServicesHere(cIGZApp *self, void *)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::AddApplicationServicesHere();
}

bool __fastcall cTSAppFWAdapters::PreTranslateMessage(cITSAppFW *self, void *, void *msg)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::PreTranslateMessage(msg);
}

// A slot's `this` is never null: `__assume` and the reference cast drop the face-to-object cast's null test (the
// one-statement form keeps it and loses the byte match; docs/standalone-shape.md).
bool __fastcall cTSAppFWAdapters::InitOptions(cTSAppCommonImpl *self, void *)
{
    __assume(self != nullptr);
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW &>(*self).cTSAppFW::InitOptions();
}

bool __fastcall cTSAppFWAdapters::DoMessage(cIGZMessageTarget2 *self, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<cTSAppFW *>(self)->cTSAppFW::DoMessage(message);
}

} // namespace ts
