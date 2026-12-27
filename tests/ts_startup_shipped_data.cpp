// The start-up's copy of the installed products' shipped data to the user's folder, state 8 of 0xc3fd0a:
// cTSStartupController::CopyShippedDataToUserData, inline in the original (0xc4009b to 0xc41452). Both sides run the state
// with an application that has no data version, over a made-up disk: which directories, files, options and packages exist follows
// from the seed. Every call of the option, directory, file, settings, package and lot catalogue functions is logged with its
// arguments in one text log and compared, with the references left. The thumbnails' packages are real files in the sandbox, found
// by the real DirectoryScan.
//
// Stood in on both sides, each logging: GetAppOptionText (0x1d0c00), GetAppOptionList (0x1d0c60), DirectoryExists (0x1c4f94),
// EnsureDirectory (0x1c5031), RemoveDirectoryPath (0x1c5fa0), PrepareTreeForDelete (0x1c628f), CopyDirectoryTree (0x1c4a73),
// cRZFile's PathExists (0x1c1242) and CopyPath (0x1c0ff8), PathDelete (0x1c2e25), CopyOptionDirectories (0xc3d9df),
// CopyUSToUKEnglishNames (0xc3d49a), GetOptionMask (0xb39380), HighestOptionBit (0xb39470), AcquireSettingsService (0x1cbaf3).
//
// Narrowings (also in 0xc3fd0a's status row):
//   - The original also asks for the texts of the options 0x2bcfce83 (0xc40158) and 0xebcfce8e (0xc40180) and never uses them;
//     ours doesn't, and the log leaves those two queries out.
//   - The original builds, and drops, each thumbnail package's path in the user's folder (0xc40681): no call that could be seen.
#include "code_patch.h"
#include "difftest.h"
#include "startup_content_world.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "ts/cTSAppCommonImpl.h"
#include "ts/cTSStartupController.h"
#include "ui/cTSUIServiceManager.h"

#include <functional>
#include <map>
#include <new>
#include <set>
#include <cstring>
#include <string>

namespace startup_content {
namespace {

using Ctrl = cTSStartupController;
using svcfx::F;
using svcfx::Obj;

enum : unsigned { kFramework, kGlobals, kApplication, kCommandLine, kLots };

constexpr uint32_t kShippedThumbnails = 0x6d93abe7;
constexpr int kThumbnailProducts = 5;

// The world a seed describes.
uint32_t gSeed;
uint32_t gProducts;
std::set<std::string> gSwitches;
std::map<std::string, bool> gExists; // what the calls changed

uint32_t Dice(const std::string &what) { return std::hash<std::string>()(what + "#" + std::to_string(gSeed)) >> 7; }

bool Exists(const std::string &path)
{
    const auto changed = gExists.find(path);
    return changed != gExists.end() ? changed->second : Dice(path) % 3 != 0;
}
const char *Text(const void *string) { return static_cast<const cRZString *>(string)->ToChar(); }

bool __cdecl StandText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    if (id != 0x2bcfce83 && id != 0xebcfce8e) Log("option %x %u %u %d", id, a, b, mask);
    const std::string name = std::to_string(id) + "-" + std::to_string(mask);
    if ((a == 0 || mask != -1) && Dice("option " + name) % 4 == 0) return false;
    std::string text = (a == 0 ? "S:\\shipped\\" : "C:\\user\\") + name;
    if (id == kShippedThumbnails) {
        for (int bit = 0; bit < kThumbnailProducts; ++bit)
            if (mask == 1 << bit) text = Box("thumbs" + std::to_string(bit) + "\\");
    }
    static_cast<cRZString *>(out)->mString = text;
    return true;
}
bool __cdecl StandList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Log("list %x %u %u %d", id, a, b, mask);
    const uint32_t count = Dice("list " + std::to_string(id)) % 4;
    for (uint32_t i = 0; i < count; ++i) {
        const std::string text = "L:\\list " + std::to_string(id) + " " + std::to_string(i) + "\\";
        static_cast<ts::OptionStringList *>(list)->emplace_back(text.c_str());
    }
    return count != 0;
}
bool __cdecl StandDirectoryExists(cRZString *path)
{
    const bool exists = Exists(Text(path));
    Log("directory %s? %d", Shown(Text(path)).c_str(), exists);
    return exists;
}
uint8_t __cdecl StandEnsure(cRZString *path)
{
    Log("ensure %s", Text(path));
    gExists[Text(path)] = true;
    return 1;
}
bool __cdecl StandRemove(const cRZString *path, bool recursive)
{
    Log("remove tree %s %d", Text(path), recursive);
    gExists[Text(path)] = false;
    return true;
}
bool __cdecl StandPrepare(const cRZString *path, uint32_t mask, bool enable)
{
    Log("prepare %s %x %d", Text(path), mask, enable);
    return true;
}
bool __cdecl StandCopyTree(const cRZString *from, const cRZString *to, bool overwrite)
{
    Log("copy tree %s -> %s %d", Text(from), Text(to), overwrite);
    gExists[Text(to)] = true;
    return true;
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    const bool exists = Exists(Text(&path));
    Log("file %s? %d", Text(&path), exists);
    return exists;
}
bool __cdecl StandCopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    Log("copy %s -> %s %u", Text(&from), Text(&to), overwrite);
    gExists[Text(&to)] = true;
    return true;
}
bool __cdecl StandDelete(const cIGZString *path)
{
    Log("delete %s", Text(path));
    gExists[Text(path)] = false;
    return true;
}
void __cdecl StandCopyOption(uint32_t target, uint32_t source, uint32_t products, bool clear)
{
    Log("copy option %x from %x, products %x, clear %d", target, source, products, clear);
}
void __cdecl StandNames() { Log("UK English names"); }
uint32_t __cdecl StandProducts() { return gProducts; }
uint32_t __cdecl StandHighest()
{
    uint32_t highest = 0;
    for (uint32_t bit = 0; bit < 32; ++bit)
        if ((gProducts >> bit & 1) != 0) highest = bit;
    return highest;
}

struct Settings : cIGZPropertySetString {
    std::map<std::string, uint32_t> mValues; // the ones that are set

    bool QueryInterface(uint32_t, void **) override { Unscripted("settings", "QueryInterface"); }
    uint32_t AddRef() override { return Counted(1); }
    uint32_t Release() override { return Counted(-1); }
    bool SetProperty(const GZServiceString *key, void *value) override
    {
        const auto *const any = static_cast<const cIGZAny *>(value);
        mValues[key->c_str()] = ValueOf(*any);
        Log("setting %s = %x (%s)", key->c_str(), ValueOf(*any), any->GetTypeName());
        return true;
    }
    bool RemoveProperty(const GZServiceString *) override { Unscripted("settings", "RemoveProperty"); }
    void Clear() override { Unscripted("settings", "Clear"); }
    bool GetFirst(GZServiceString *, void **) override { Unscripted("settings", "GetFirst"); }
    bool GetNext(GZServiceString *, void **) override { Unscripted("settings", "GetNext"); }
    void *GetProperty(const GZServiceString *) override { Unscripted("settings", "GetProperty"); }
    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *const any = static_cast<cIGZAny *>(out);
        Log("setting %s? (%x, %s)", key->c_str(), ValueOf(*any), any->GetTypeName());
        const auto known = mValues.find(key->c_str());
        if (known == mValues.end()) {
            if (IsNumber(*any)) static_cast<gz::AnyUint32 *>(any)->mValue = 0x55; // not to be used
            return false;
        }
        if (IsNumber(*any)) static_cast<gz::AnyUint32 *>(any)->mValue = known->second;
        else static_cast<gz::AnyBoolean *>(any)->mValue = known->second != 0;
        return true;
    }
    bool HasProperty(const GZServiceString *) override { Unscripted("settings", "HasProperty"); }
    uint32_t GetCount() override { Unscripted("settings", "GetCount"); }
    void CopyFrom(cIGZPropertySetT *) override { Unscripted("settings", "CopyFrom"); }
    const char *KeyToString(uint32_t, cIGZString *) override { Unscripted("settings", "KeyToString"); }

private:
    static bool IsNumber(const cIGZAny &any) { return any.GetType() == 0xeb61e4f7; }
    static uint32_t ValueOf(const cIGZAny &any)
    {
        return IsNumber(any) ? static_cast<const gz::AnyUint32 &>(any).mValue : static_cast<const gz::AnyBoolean &>(any).mValue;
    }
};
Settings *gSettings;
ScopedRef *__fastcall StandSettings(ScopedRef *ref)
{
    ref->mObject = gSettings;
    Counted(1);
    return ref;
}

// Packages by directory and name: whether one opens, and its records, follow from the seed.
struct Packages : FakePersist {
    uint8_t OpenSegment(uint32_t iid, void **out, uint32_t mode, void *directory, void *name, uint32_t create,
                        uint32_t share) override
    {
        const std::string package = Shown(Text(directory)) + "|" + Text(name);
        Log("open %x mode %u %s %u %u", iid, mode, package.c_str(), create, share);
        if (Dice("package " + package) % 6 == 0) return 0;
        if (mPackages.find(package) == mPackages.end()) {
            FakePackage &added = AddPackage(package);
            added.mGroup = Dice("group " + package);
            const uint32_t records = Dice("records " + package) % 4;
            for (uint32_t i = 0; i < records; ++i) added.Add(0xac2950c1, 0x700 + i, 0x10 + i, i);
        }
        *out = static_cast<cITSPersistDBSegment *>(mPackages[package].get());
        return static_cast<uint8_t>(Counted(1));
    }
    uint8_t CopyRecord(const void *from, ifaces::cIGZPersistDBSegment *source, const void *to,
                       ifaces::cIGZPersistDBSegment *target) override
    {
        const auto *const key = static_cast<const uint32_t *>(to);
        Log("to %x-%x-%x-%x", key[0], key[1], key[2], key[3]);
        return FakePersist::CopyRecord(from, source, to, target);
    }
};

uint32_t IsSwitchPresent(Obj *, uint32_t *a)
{
    const std::string name = Text(reinterpret_cast<const void *>(uintptr_t(a[0])));
    const bool present = gSwitches.count(name) != 0;
    Log("switch %s? %d", name.c_str(), present);
    return present;
}
uint32_t ImportLots(Obj *, uint32_t *a)
{
    Log("import lots %s", Text(reinterpret_cast<const void *>(uintptr_t(a[0]))));
    return 1;
}
uint32_t CreateLots(Obj *, uint32_t *a)
{
    Log("create %x %x", a[0], a[1]);
    ++F(kLots).refs;
    void *const given = &F(kLots);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof given);
    return 1;
}
bool gServicesUp;
uint32_t GetService(Obj *, uint32_t *a)
{
    if (!gServicesUp) return 0;
    ++F(kApplication).refs;
    void *const given = &F(kApplication);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof given);
    return 1;
}

constexpr const char *kSwitches[] = {
    "templatedev", "nhdev", "forceNeighborhoodReInstall", "forceGroupsCacheReInstall", "forceGlobalThumbnailReInstall",
    "forceStorytellingReInstall", "forceCollectionsReInstall", "forceSC4TerrainsReInstall", "forceCamerasInstall",
    "forceLotCatalogReInstall", "forcePetBreedsReInstall", "forcePetCoatsReInstall", "noAccessoryCacheInstall",
    "forceAccessoryCacheReInstall", "forceLockedBinsReInstall", "forceUserPaintingsReInstall", "forceConfigInstall"};

struct Patches {
    ReadOnlySearches searches;
    shape::StandIn text{0x1d0c00, &appinit::GetAppOptionText, &StandText};
    shape::StandIn list{0x1d0c60, &appinit::GetAppOptionList, &StandList};
    shape::StandIn exists{0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsure};
    shape::StandIn remove{0x1c5fa0, &RemoveDirectoryPath, &StandRemove};
    shape::StandIn prepare{0x1c628f, &PrepareTreeForDelete, &StandPrepare};
    shape::StandIn copyTree{0x1c4a73, &CopyDirectoryTree, &StandCopyTree};
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn copyPath{0x1c0ff8, &cRZFile::CopyPath, &StandCopyPath};
    shape::StandIn pathDelete{0x1c2e25, &PathDelete, &StandDelete};
    shape::StandIn copyOption{0xc3d9df, &Ctrl::CopyOptionDirectories, &StandCopyOption};
    shape::StandIn names{0xc3d49a, &Ctrl::CopyUSToUKEnglishNames, &StandNames};
    shape::StandIn products{0xb39380, &appinit::GetOptionMask, &StandProducts};
    shape::StandIn highest{0xb39470, &appinit::HighestOptionBit, &StandHighest};
    shape::StandIn settings{0x1cbaf3, &AcquireSettingsService, &StandSettings};
};

// What a seed's products and settings are; the switches are mostly absent.
void SetUpWorld(uint32_t seed, Settings &settings)
{
    gSeed = seed;
    gExists.clear();
    gSwitches.clear();
    gProducts = 1 | (Dice("products") & (seed % 7 == 0 ? 0x80000016 : 0x1f));
    if (Dice("copied before") % 4 != 0) {
        const uint32_t copied = Dice("all copied") % 3 == 0 ? gProducts : Dice("copied") & 0x3f;
        settings.mValues["copiedShippedDataToUserDataFolder"] = copied;
    }
    if (Dice("disable set") % 2 != 0) settings.mValues["disableCustomObjects"] = Dice("disable") % 2;
    const uint32_t oneIn = seed % 4 == 0 ? 2 : 12;
    for (const char *name : kSwitches)
        if (Dice(std::string("switch ") + name) % oneIn == 0) gSwitches.insert(name);
}

Lines Run(difftest::Context &ctx, svcfx::Globals &globals, int side, uint32_t seed)
{
    gLog.clear();
    gLiveReferences = 0;
    svcfx::ResetAll();
    F(kFramework).Set(3, "ddp", 0, &CreateLots);
    F(kFramework).Set(5, "ddp", 0, &GetService);
    F(kFramework).Set(21, "", &F(kCommandLine));
    F(kCommandLine).Set(9, "p", 0, &IsSwitchPresent);
    F(kApplication).Set(4, "", 0u);
    F(kLots).Set(15, "p", 0, &ImportLots);

    Settings settings;
    Packages packages;
    gSettings = &settings;
    SetUpWorld(seed, settings);
    globals.Set(svcfx::kPersistCell, static_cast<ifaces::cITSPersistSystem *>(&packages));

    gServicesUp = false; // nothing for the constructor to connect to
    alignas(Ctrl) unsigned char storage[sizeof(Ctrl)] = {};
    Ctrl *const c = ::new (storage) Ctrl;
    c->mState = Ctrl::kStateInstallUserData;
    gServicesUp = true;
    const bool more = side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0xc3fd0a)(c, 0) : c->StepStateMachine(0);
    gServicesUp = false;
    Log("more %d, state %d, references left %d, application %d, lot catalogue %d", more, c->mState, gLiveReferences,
        F(kApplication).refs, F(kLots).refs);
    c->~Ctrl();
    return gLog;
}

} // namespace

DIFF_TEST(StartupShippedData_Copy, 0xc3fd0a)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    svcfx::gFrameworkIndex = kFramework;
    globals.Set(0x10c9378, &F(kFramework));
    globals.Set(svcfx::kAppCell, &F(kGlobals));
    difftest::EmptySandbox();
    // The products share package names, so that a user's package gets the records of several.
    for (int bit = 0; bit < kThumbnailProducts; ++bit) {
        const std::string directory = "thumbs" + std::to_string(bit) + "\\";
        MakeFile(directory + "ObjectThumbnails.package", "");
        MakeFile(directory + "notes.txt", "");
        if (bit % 2 == 0) MakeFile(directory + "BuildThumbnails.package", "");
        if (bit == 3) MakeFile(directory + "p" + std::to_string(bit) + ".package", "");
    }
    Patches patches;

    // Each of these has to happen under some seed.
    static const char *const kSeen[] = {"import lots", "copy tree", "copy L:", "delete ", "ensure ", "remove tree", "rollback ",
                                        "commit guarded ", "to ac2950c1", "displayCustomObjectInfo"};
    bool seen[std::size(kSeen)] = {};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const Lines original = Run(ctx, globals, 0, seed), ours = Run(ctx, globals, 1, seed);
        ++ctx.cases;
        Compare(ctx, "seed " + std::to_string(seed), original, ours);
        if (!Has(ours, "references left 0, application 1000, lot catalogue 1000")) ctx.Fail("seed %u: %s", seed, ours.back().c_str());
        for (size_t i = 0; i < std::size(kSeen); ++i) seen[i] = seen[i] || Has(original, kSeen[i]);
    }
    for (size_t i = 0; i < std::size(kSeen); ++i)
        if (!seen[i]) ctx.Fail("no seed has \"%s\"", kSeen[i]);
}

} // namespace startup_content
