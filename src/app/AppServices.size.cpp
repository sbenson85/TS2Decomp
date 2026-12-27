#include "app/AppServices.h"

#include "app/AppServices2.h" // VolumeName
#include "app/ExceptionReporter.h" // GetModuleDirectory
#include "game/owned.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZFrameWork.h"
#include "rz/DirectoryScan.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/Singleton_20ddfb.h"

#include <cstring>
#include <list>
#include <new>
#include <string>

// Default plug-in directory name pointer (cGZFileSystem::kPluginDirectoryNameGlobal).
TS2_OWNED_STATIC(const char *, 1085c18);

// ---- cGZFileSystem ----

cGZFileSystem::cGZFileSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    // A word write to +0x20 and a byte write to +0x22; +0x23 is left alone.
    mDataDirectorySet = 0;
    mPlugInDirectorySet = 0;
    mAppDirectorySet = 0;
    mAppDrive.Construct();
    mAppDirectory.Construct();
    mAppName.Construct();
    mAppExtension.Construct();
    mDataDirectory.Construct();
    mPlugInDirectory.Construct();
    const char *defaultPluginDir = ts2_rva_1085c18;
    mPluginDirectoryName.Construct(defaultPluginDir);
    mCDResolved = 0;
    mCDAppDrive.Construct();
    mCDAppDirectory.Construct();
    mCDDataDirectory.Construct();
    mCDPlugInDirectory.Construct();
    mExpectedCDName.Construct();
    mExpectedCDAppPath.Construct();
    mUseCDIniFile = 0;
    mAllowRecursiveCDSearch = 0;
}

cGZFileSystem::~cGZFileSystem()
{
    mExpectedCDAppPath.Destruct();
    mExpectedCDName.Destruct();
    mCDPlugInDirectory.Destruct();
    mCDDataDirectory.Destruct();
    mCDAppDirectory.Destruct();
    mCDAppDrive.Destruct();
    mPluginDirectoryName.Destruct();
    mPlugInDirectory.Destruct();
    mDataDirectory.Destruct();
    mAppExtension.Destruct();
    mAppName.Destruct();
    mAppDirectory.Destruct();
    mAppDrive.Destruct();
}

bool cGZFileSystem::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kInterfaceId) return rz::cRZSystemService::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZFileSystem *>(this); // no check on ppv
    AddRef();
    return true;
}

uint32_t cGZFileSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cGZFileSystem::Release() { return rz::cRZSystemService::Release(); }

const char *cGZFileSystem::AppDirectory()
{
    if (!mAppDirectorySet) {
        ResolveApplicationPaths();
        mAppDirectorySet = 1;
    }
    return mAppDirectory.mString.c_str();
}

const char *cGZFileSystem::AppDrive()
{
    if (!mAppDirectorySet) {
        ResolveApplicationPaths();
        mAppDirectorySet = 1;
    }
    return mAppDrive.mString.c_str();
}

const char *cGZFileSystem::AppExtension()
{
    if (!mAppDirectorySet) {
        ResolveApplicationPaths();
        mAppDirectorySet = 1;
    }
    return mAppExtension.mString.c_str();
}

const char *cGZFileSystem::AppName()
{
    if (!mAppDirectorySet) {
        ResolveApplicationPaths();
        mAppDirectorySet = 1;
    }
    return mAppName.mString.c_str();
}

const char *cGZFileSystem::CDAppDirectory()
{
    if (!mCDResolved) CDAppDrive();
    return mCDAppDirectory.mString.c_str();
}

const char *cGZFileSystem::CDAppDrive()
{
    if (!mCDResolved) {
        if (!mAppDirectorySet) ResolveApplicationPaths(); // the flag is not set here
        if (!mDataDirectorySet) DataDirectory();
        if (!mPlugInDirectorySet) PlugInDirectory();
        FindCDDrive();
    }
    return mCDAppDrive.mString.c_str();
}

const char *cGZFileSystem::CDDataDirectory()
{
    if (!mCDResolved) CDAppDrive();
    return mCDDataDirectory.mString.c_str();
}

const char *cGZFileSystem::CDPlugInDirectory()
{
    if (!mCDResolved) CDAppDrive();
    return mCDPlugInDirectory.mString.c_str();
}

void cGZFileSystem::GetPluginDirectoryName(cIGZString *dest)
{
    const std::string &name = mPluginDirectoryName.mString;
    dest->FromChar(name.c_str(), static_cast<uint32_t>(name.size()));
}

void cGZFileSystem::AllowRecursiveCDSearch(uint8_t value)
{
    mAllowRecursiveCDSearch = value;
}

void cGZFileSystem::UseCDIniFile(uint8_t value)
{
    mUseCDIniFile = value;
}

void *cGZFileSystem::SetExpectedCDAppPath(const cIGZString *text)
{
    return &(*mExpectedCDAppPath.AsInterface() = *text);
}

void *cGZFileSystem::SetExpectedCDName(const cIGZString *text)
{
    return &(*mExpectedCDName.AsInterface() = *text);
}

void *cGZFileSystem::SetPluginDirectoryName(const cIGZString *text)
{
    return &(*mPluginDirectoryName.AsInterface() = *text);
}

// ---- CheckCDDrive (slot 14) ----

namespace {

// A directory scan on the stack: our ::DirectoryScan (src/rz/DirectoryScan.h; lane LY switched it from the original
// callees), built and destroyed through its adapters, the addressable entry points tests stand in for.
struct LocalScan {
    alignas(::DirectoryScan) unsigned char raw[sizeof(::DirectoryScan)];
    ::DirectoryScan *scan;
    explicit LocalScan(const cRZString *directory)
        : scan(DirectoryScanAdapters::Construct(raw, nullptr, directory, false, false, false))
    {
    }
    ~LocalScan() { DirectoryScanAdapters::Destruct(scan, nullptr); }
    ::DirectoryScan *operator->() const { return scan; }
    LocalScan(const LocalScan &) = delete;
    LocalScan &operator=(const LocalScan &) = delete;
};

} // namespace

bool cGZFileSystem::CheckCDDrive()
{
    if (mCDAppDrive.mString.empty()) return false;
    if (mUseCDIniFile) {
        // "<drive>Maxis.ini": [<application name>] App= / Data= / PlugIn=, each appended to the drive.
        cRZString iniPath;
        iniPath.mString = mCDAppDrive.mString + "Maxis.ini";
        if (!cRZFile::PathExists(*iniPath.AsInterface())) return false;
        cIGZFrameWork *framework = RZFramework();
        cRZString section(framework->Application()->ModuleName());
        cRZString value;
        if (section.mString.empty()) return false;
        cRZIniFile ini(*iniPath.AsInterface());
        struct Entry {
            const char *key;
            cRZString *target;
        };
        const Entry entries[] = {{"App", &mCDAppDirectory}, {"Data", &mCDDataDirectory}, {"PlugIn", &mCDPlugInDirectory}};
        for (const Entry &entry : entries) {
            bool found;
            {
                cRZString key(entry.key);
                found = ini.GetString(*section.AsInterface(), *key.AsInterface(), value.AsInterface());
            }
            if (found) reinterpret_cast<RZStringSlot *>(&entry.target->mString)->Assign(mCDAppDrive.mString + value.mString);
        }
        return true;
    }
    if (!mAllowRecursiveCDSearch) return false;
    LocalScan scan(&mCDAppDrive);
    if (mExpectedCDName.mString.empty() && mExpectedCDAppPath.mString.empty()) {
        // The executable's name searched for on the whole drive; its first match's folder is the CD application
        // directory, and the data and plug-in directories are the installed ones.
        cRZString pattern;
        pattern.mString = mAppName.mString + mAppExtension.mString;
        dscan::PathList found;
        scan->SetPattern(&pattern, false);
        if (!scan->ListFilesBelow(&mCDAppDrive, &found, true) || found.empty()) return false;
        appbase::GetModuleDirectory(found.front().s.AsInterface(), mCDAppDirectory.AsInterface());
        mCDDataDirectory.mString.assign(DataDirectory());
        mCDPlugInDirectory.mString.assign(PlugInDirectory());
        return true;
    }
    bool result = true;
    cRZString volume;
    if (!mExpectedCDName.mString.empty()) {
        if (!as2::VolumeName(mCDAppDrive.AsInterface(), volume.AsInterface())) return false;
        const char *expected = mExpectedCDName.AsInterface()->ToChar();
        result = _stricmp(volume.mString.c_str(), expected) == 0;
        if (!result) return false;
    }
    if (!mExpectedCDAppPath.mString.empty()) {
        cRZString path;
        path.mString = mCDAppDrive.mString + mExpectedCDAppPath.mString;
        if (!cRZFile::PathExists(*path.AsInterface())) return false;
        appbase::GetModuleDirectory(path.AsInterface(), mCDAppDirectory.AsInterface());
        reinterpret_cast<RZStringSlot *>(&mCDDataDirectory.mString)->Assign(mCDAppDirectory.mString);
        reinterpret_cast<RZStringSlot *>(&mCDPlugInDirectory.mString)->Assign(mCDAppDirectory.mString);
    }
    return result;
}

// ---- adapters ----

cGZFileSystem *__fastcall cGZFileSystemAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZFileSystem;
}

void __fastcall cGZFileSystemAdapters::UseCDIniFile(cIGZFileSystem *face, void *, uint8_t value)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object cast
    [[msvc::forceinline_calls]] return static_cast<cGZFileSystem &>(*face).cGZFileSystem::UseCDIniFile(value);
}

void __fastcall cGZFileSystemAdapters::AllowRecursiveCDSearch(cIGZFileSystem *face, void *, uint8_t value)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object cast
    [[msvc::forceinline_calls]] return static_cast<cGZFileSystem &>(*face).cGZFileSystem::AllowRecursiveCDSearch(value);
}

void *__fastcall cGZFileSystemAdapters::SetExpectedCDName(cIGZFileSystem *face, void *, const cIGZString *text)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object cast
    [[msvc::forceinline_calls]] return static_cast<cGZFileSystem &>(*face).cGZFileSystem::SetExpectedCDName(text);
}

void *__fastcall cGZFileSystemAdapters::SetExpectedCDAppPath(cIGZFileSystem *face, void *, const cIGZString *text)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object cast
    [[msvc::forceinline_calls]] return static_cast<cGZFileSystem &>(*face).cGZFileSystem::SetExpectedCDAppPath(text);
}

void *__fastcall cGZFileSystemAdapters::SetPluginDirectoryName(cIGZFileSystem *face, void *, const cIGZString *text)
{
    __assume(face != nullptr); // a slot's this is never null: no null test in the face-to-object cast
    [[msvc::forceinline_calls]] return static_cast<cGZFileSystem &>(*face).cGZFileSystem::SetPluginDirectoryName(text);
}
