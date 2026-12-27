#pragma once
// A saved lot's world loaded without its picture: the framework, the services and the packages a lot's world database
// needs, and the load itself. lot_geometry does the same with the window, the device and the scene graph around it;
// here there is none of those, for the programs that ask the world itself (standalone/lot_route.cpp) and for the tests
// that run the original beside them.
//
//  1. Start: the framework and COM registry, then as services the event system, the message server, the settings, the
//     persist system with the products' packages, the globals (the catalogue read from the products' scripts) and the
//     world database.
//  2. Load: the neighbourhood's package and the lot's in the persist system, opened for reading only; the lot's record
//     (cTSLotInfo) from the neighbourhood; a cTSObjectFileRef bound to the lot's package; the world loaded from it.
//  3. Shutdown: the services in the reverse order of their start.
//
// The classes the load creates by id come from Parts::makeClass and the world database from Parts::makeWorld: the
// program gives ours (RegisterClasses, NewWorld); a test gives the original's on the original's side.
#include "gz/cBaseParser.h"
#include "gz/cEventSystemService.h"
#include "gz/cFileParser.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZSystemService.h"
#include "lot_geometry_catalog.h"
#include "lot_geometry_standins.h"
#include "numerics/PerlinNoise.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "sg/cSceneGraphFactory.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSKeyXlate.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistDBRecord.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSpeculativeLoader.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
#include "ts/cTSResourceFactoryString.h"
#include "ts/cTSStringPool.h"
#include "ts/cTSStringSet.h"
#include "world/cPartitionManager.h"
#include "world/cProxyManager.h"
#include "world/cRoomManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldPool.h"
#include "world/cWorldRoof.h"
#include "world/cWorldTerrain.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <map>
#include <new>
#include <string>
#include <vector>

namespace lotworld {

constexpr uint32_t kFileRefClass = 0x0b54e37d, kFileRefIid = 0xeb54e473; // cTSObjectFileRef (the load controller's)
constexpr uint32_t kLotInfoIid = 0x6bf97e03;                             // cITSLotInfo
constexpr uint32_t kPackedFileKind = 1;                                  // SetUpSegment: a .package
constexpr uint32_t kBindAsLot = 4;                                       // BindFile's flags for a lot's package
constexpr uint32_t kBindAsRecordFile = 0;                                // ... for a package read as records

// Four factories of the simulation's object records (TTAB and three more: the head of cTSPersistSystem.cpp's
// kFactories). The persist system asks for them when it starts and does without: a lot's world has no such records.
constexpr uint32_t kObjectRecordFactories[] = {0xaba91de9, 0xcc3113e4, 0xac870753, 0xac870757};
// The packed file the persist system asks for when it shuts down, to write Groups.cache into the user folder
// (cTSPersistSystem::SaveGroupMap). It gets none, and so writes nothing.
constexpr uint32_t kGroupCacheFile = 0x086d4a89;

// Whether a class is one the lot is meant to do without.
inline bool DoneWithout(uint32_t classId)
{
    return classId == kGroupCacheFile ||
           std::ranges::find(kObjectRecordFactories, classId) != std::end(kObjectRecordFactories);
}

using ClassMaker = std::function<bool(uint32_t classId, uint32_t iid, void **ppv)>;

// Where the objects the original has its own of come from.
struct Parts {
    ClassMaker makeClass;
    std::function<nTSWorld::cWorldDB *()> makeWorld;
};

// ---- the classes ----

using Factory = void *(__cdecl *)();

struct ClassEntry {
    uint32_t classId;
    Factory factory;
};

inline void *__cdecl NewBinaryReader() { return new (std::nothrow) cGZPersistBinaryReader; }
inline void *__cdecl NewBaseParser() { return static_cast<cIGZUnknown *>(new nGZCommandParser::cBaseParser); }

// What a lot's world is read with: records, streams, parsers, strings. The tests share ours between the sides.
inline const std::vector<ClassEntry> &ReadingClasses()
{
    static const std::vector<ClassEntry> classes = {
        {0x2b70a71b, reinterpret_cast<Factory>(&cTSPersistDBRecord::Create)}, // a record held in memory
        {nGZSceneGraph::cSceneGraphFactory::kReaderClass, &NewBinaryReader},
        {nGZCommandParser::cFileParser::kClassId, reinterpret_cast<Factory>(&nGZCommandParser::cFileParser::Create)},
        {0xeaaad987, &NewBaseParser},
        {cGZBuffer::kClassId, reinterpret_cast<Factory>(&cGZBuffer::Create)},
        {cTSResourceFactoryForIGZSerializable::kClassId,
         reinterpret_cast<Factory>(&cTSResourceFactoryForIGZSerializable::Create)},
        {cTSResourceFactoryStringSet::kClassId, reinterpret_cast<Factory>(&cTSResourceFactoryStringSet::Create)},
        {cTSResourceFactoryString::kClassId, reinterpret_cast<Factory>(&cTSResourceFactoryString::Create)},
        {cTSResourceFactoryStringDescription::kClassId,
         reinterpret_cast<Factory>(&cTSResourceFactoryStringDescription::Create)},
        {cTSLotInfo::kClassId, reinterpret_cast<Factory>(&cTSLotInfo::Create)},
        {cTSBaseLotInfo::kClassId, reinterpret_cast<Factory>(&cTSBaseLotInfo::Create)},
        {cITSStringPool::kClassId, reinterpret_cast<Factory>(&cTSStringPool::Create)},
        {SpecLoader::kClassId, reinterpret_cast<Factory>(&cTSPersistSpeculativeLoader::Create)},
        {kFileRefClass, reinterpret_cast<Factory>(&cTSObjectFileRef::Create)},
    };
    return classes;
}

// The world database's own parts.
inline const std::vector<ClassEntry> &WorldClasses()
{
    static const std::vector<ClassEntry> classes = {
        {nTSWorld::cProxyManager::kClassId, reinterpret_cast<Factory>(&nTSWorld::cProxyManager::Create)},
        {0x4b58975b, reinterpret_cast<Factory>(&nTSWorld::cWorldTerrain::Create)},
        {0xab9406aa, reinterpret_cast<Factory>(&nTSWorld::cWorldRoofAdapters::Create)},
        {0x0c900fdb, reinterpret_cast<Factory>(&nTSWorld::cWorldPoolAdapters::Create)},
        {0x916da14d, reinterpret_cast<Factory>(&nTSWorld::cWorldCurvedPoolAdapters::Create)},
        {0x6ca2a642, reinterpret_cast<Factory>(&nTSWorld::cPartitionManager::Create)},
        {nTSWorld::cRoomManager::kClassId, reinterpret_cast<Factory>(&nTSWorld::cRoomManager::Create)},
        {nTSWorld::cWorldOutsideSupport::kClassId,
         reinterpret_cast<Factory>(&nTSWorld::cWorldOutsideSupportAdapters::Create)},
        {0x9d332114, reinterpret_cast<Factory>(&nGZNumerics::cPerlinNoise::Create)}, // the roofs' noise
    };
    return classes;
}

inline void RegisterClasses(const std::vector<ClassEntry> &classes)
{
    for (const ClassEntry &entry : classes)
        GetCOMDirector()->AddCls(entry.classId, reinterpret_cast<void *>(entry.factory));
}

inline nTSWorld::cWorldDB *NewWorld() { return new nTSWorld::cWorldDB; }

// ---- the framework ----

[[noreturn]] inline void Unexpected(const char *what)
{
    std::fprintf(stderr, "lot load: an unexpected call: %s\n", what);
    std::abort();
}

class ComRegistry : public cIGZCOM {
public:
    explicit ComRegistry(const ClassMaker &makeClass) : mMakeClass(makeClass) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **ppv) override
    {
        const bool made = mMakeClass(classId, iid, ppv);
        if (!made && !DoneWithout(classId))
            std::fprintf(stderr, "lot load: no class 0x%08x (interface 0x%08x)\n", classId, iid);
        return made;
    }
    cIGZFrameWork *FrameWork() override { Unexpected("FrameWork"); }
    bool AddLibrary(const cIGZString &) override { Unexpected("AddLibrary"); }
    void FreeUnusedLibraries() override { Unexpected("FreeUnusedLibraries"); }
    bool CreateGuid(uint32_t *) override { Unexpected("CreateGuid"); }
    bool CreateGuids(uint32_t *, uint32_t) override { Unexpected("CreateGuids"); }
    bool RealInit() override { Unexpected("RealInit"); }
    void RealShutdown() override { Unexpected("RealShutdown"); }
    void SetServiceRunning(bool) override { Unexpected("SetServiceRunning"); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { Unexpected("EnumerateLibraries"); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { Unexpected("EnumerateLibrariesToArray"); }

private:
    ClassMaker mMakeClass;
};

// The application, asked only for its option store.
class Application : public cIGZApp {
public:
    lotstandins::AppCommon &Options() { return mOptions; }

    bool QueryInterface(uint32_t iid, void **ppv) override { return mOptions.QueryInterface(iid, ppv); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZSystemService *AsIGZSystemService() override { Unexpected("AsIGZSystemService"); }
    bool AddApplicationService(cIGZSystemService *) override { Unexpected("AddApplicationService"); }
    const char *ModuleName() override { Unexpected("ModuleName"); }
    bool PreFrameworkInit() override { Unexpected("PreFrameworkInit"); }
    bool PostFrameworkInit() override { Unexpected("PostFrameworkInit"); }
    bool GZRun() override { Unexpected("GZRun"); }
    bool PreFrameworkShutdown() override { Unexpected("PreFrameworkShutdown"); }
    cIGZFrameWork *Framework() override { Unexpected("Framework"); }
    bool AddDynamicLibrariesHere() override { Unexpected("AddDynamicLibrariesHere"); }
    bool AddCOMDirectorsHere() override { Unexpected("AddCOMDirectorsHere"); }
    bool AddApplicationServicesHere() override { Unexpected("AddApplicationServicesHere"); }
    bool LoadRegistry() override { Unexpected("LoadRegistry"); }

private:
    lotstandins::AppCommon mOptions;
};

class Framework : public cIGZFrameWork {
public:
    explicit Framework(const ClassMaker &makeClass) : mCom(makeClass) {}

    lotstandins::AppCommon &Options() { return mApplication.Options(); }
    // The services in the order they were added.
    const std::vector<cIGZSystemService *> &Services() const { return mServices; }

    bool QueryInterface(uint32_t, void **ppv) override
    {
        if (ppv) *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *service) override
    {
        if (!service || Find(service->GetServiceID())) return false;
        service->AddRef();
        mServices.push_back(service);
        return true;
    }
    bool RemoveSystemService(cIGZSystemService *service) override
    {
        const auto found = std::find(mServices.begin(), mServices.end(), service);
        if (found == mServices.end()) return false;
        mServices.erase(found);
        service->Release();
        return true;
    }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        cIGZSystemService *const service = ppv ? Find(serviceId) : nullptr;
        return service && service->QueryInterface(iid, ppv);
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { Unexpected("EnumSystemServices"); }
    // The hooks and ticks are the game's message loop's, which there is none of.
    bool AddHook(cIGZFrameWorkHooks *) override { return true; }
    bool RemoveHook(cIGZFrameWorkHooks *) override { return true; }
    bool AddToTick(cIGZSystemService *) override { return true; }
    bool RemoveFromTick(cIGZSystemService *) override { return true; }
    bool AddToOnIdle(cIGZSystemService *) override { Unexpected("AddToOnIdle"); }
    bool RemoveFromOnIdle(cIGZSystemService *) override { Unexpected("RemoveFromOnIdle"); }
    uint32_t GetOnIdleInterval() override { Unexpected("GetOnIdleInterval"); }
    void SetOnIdleInterval(int32_t) override { Unexpected("SetOnIdleInterval"); }
    void OnTick(uint32_t) override { Unexpected("OnTick"); }
    void OnIdle() override { Unexpected("OnIdle"); }
    uint8_t IsTickEnabled() override { return 0; }
    void ToggleTick(uint32_t) override {}
    void Quit(int32_t) override { Unexpected("Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { return &mCommandLine; } // none of the game's switches is given
    uint8_t IsInstall() override { Unexpected("IsInstall"); }
    cIGZCOM *GetCOMObject() override { return &mCom; }
    uint32_t GetState() override { Unexpected("GetState"); }
    void *GetDebugStream() override { return nullptr; } // no standard streams
    void *DefaultDebugStream() override { return nullptr; }
    void *DebugStream() override { return nullptr; }
    void SetDebugStream(void *) override { Unexpected("SetDebugStream"); }
    bool SetDebugLevel(int32_t) override { Unexpected("SetDebugLevel"); }
    int32_t GetDebugLevel() override { Unexpected("GetDebugLevel"); }
    void *StdOut() override { return nullptr; }
    void *StdErr() override { return nullptr; }
    void *StdIn() override { return nullptr; }
    bool GetStream(uint32_t, uint32_t, void **) override { Unexpected("GetStream"); }
    bool SetStream(uint32_t, void *) override { Unexpected("SetStream"); }
    void SetApplication(cIGZApp *) override { Unexpected("SetApplication"); }
    cIGZApp *Application() override { return &mApplication; }
    void ReportException(const char *) override { Unexpected("ReportException"); }
    void *ExceptionNotificationObj() override { Unexpected("ExceptionNotificationObj"); }

private:
    cIGZSystemService *Find(uint32_t serviceId) const
    {
        for (cIGZSystemService *service : mServices)
            if (service->GetServiceID() == serviceId) return service;
        return nullptr;
    }

    ComRegistry mCom;
    lotworld::Application mApplication;
    cRZCmdLine mCommandLine;
    std::vector<cIGZSystemService *> mServices;
};

// The framework in the globals the game's code finds it by, for as long as this lives; then what they held before.
class FrameworkGlobals {
public:
    explicit FrameworkGlobals(Framework &framework)
        : mFace(GlobalFrameworkFace()), mReference(UnidentifiedFrameworkReference())
    {
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&framework);
    }
    ~FrameworkGlobals()
    {
        GlobalFrameworkFace() = mFace;
        UnidentifiedFrameworkReference() = mReference;
    }
    FrameworkGlobals(const FrameworkGlobals &) = delete;
    FrameworkGlobals &operator=(const FrameworkGlobals &) = delete;

private:
    void *const mFace;
    void *const mReference;
};

// ---- the packages ----

// One package opened as the persist system's AddPackageFile (0x1e3180) opens one, but for reading only, so that nothing
// can write to the game or to the save, and put first in the list: a newer product's record replaces an older one's.
inline bool AddPackage(cTSPersistSystem &persist, const std::string &path)
{
    auto *const file = new cTSPersistDBSegmentPackedFile;
    file->AddRef();
    cGZPersistDBSegment *const segment = file;
    const size_t nameStart = path.find_last_of("\\/") + 1;
    cRZString fullPath(path), name(path.substr(nameStart, path.rfind('.') - nameStart));
    rzstring::LowerCase(name);
    persist.SetUpSegment(&fullPath, &name, 0, kPackedFileKind, segment);
    InstallSegmentKeyTranslations(static_cast<cITSPersistDBSegment *>(file));
    const bool added = segment->Init() && segment->Open(true, false) && persist.AddSegmentToFront(segment);
    if (added)
        segment->AutoOpen(true, false); // adding it allowed a reopening for writing
    else
        std::fprintf(stderr, "lot load: cannot open %s\n", path.c_str());
    segment->Release(); // the list keeps its own
    return added;
}

// Every package of a folder (which ends with a separator), by name.
inline bool AddPackagesIn(cTSPersistSystem &persist, const std::string &folder)
{
    std::vector<std::string> names;
    WIN32_FIND_DATAA found;
    const HANDLE search = FindFirstFileA((folder + "*.package").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return true;
    do names.push_back(found.cFileName);
    while (FindNextFileA(search, &found));
    FindClose(search);
    std::sort(names.begin(), names.end());
    return std::all_of(names.begin(), names.end(),
                       [&](const std::string &name) { return AddPackage(persist, folder + name); });
}

// The products that come as resources (property sets, Res\Catalog\Patterns) instead of script entries.
inline void ReadPackagedProducts(cTSPersistSystem &persist, lotcatalog::ScriptCatalog &catalogue)
{
    for (const uint32_t type : lotcatalog::ScriptCatalog::kPackagedTypes) {
        cIGZPersistResourceKeyList keys;
        persist.GetResourceKeyListOfType(&keys, type);
        for (const cGZPersistResourceKey &key : keys) {
            cIGZPersistDBSegment *segment = nullptr;
            if (!persist.FindSegmentWithKey(key, &segment) || !segment) continue;
            uint32_t size = segment->GetRecordSize(key);
            std::string record(size == 0xffffffffu ? 0 : size, '\0');
            if (!record.empty() && segment->ReadRecord(key, record.data(), &size))
                catalogue.ReadPackagedProduct(record);
            segment->Release();
        }
    }
}

// ---- the load ----

// The saved lot: its number and the two packages that hold it.
struct SavedLot {
    int32_t number = 0;
    std::string neighbourhoodPackage, lotPackage;

    // Lot `number` of the neighbourhood folder `folder` (whose last part names its files).
    static SavedLot In(std::string folder, int32_t number)
    {
        while (!folder.empty() && (folder.back() == '\\' || folder.back() == '/')) folder.pop_back();
        const std::string prefix = folder.substr(folder.find_last_of("\\/") + 1);
        return {number, folder + "\\" + prefix + "_Neighborhood.package",
                folder + "\\Lots\\" + prefix + "_Lot" + std::to_string(number) + ".package"};
    }
};

// One run: the framework with its services, and the lot's world once Load has answered.
//
// Ownership: the framework and the stand-ins that are members go with this object. What Start and Load make with `new`
// or from a class factory (the services, the persist system, the globals, the world database, the lot's record and its
// files) is kept until the process ends, as the game keeps its services: Shutdown stops the services and frees nothing.
// So a process makes only a few of these.
class LotWorld {
public:
    // `game`: the newest product's folder; `objects`: the simulation's object table the globals hold.
    LotWorld(const std::string &game, Parts parts, lotstandins::ObjectTable &objects)
        : mParts(std::move(parts)), mProducts(game), mFramework(mParts.makeClass), mNeighbourhood(&mNeighbourhoodInfo),
          mObjects(objects)
    {
        mFramework.Options().SetProducts(&mProducts);
    }

    Framework &GetFramework() { return mFramework; }
    nTSWorld::cWorldDB *World() { return mWorld; }
    lotstandins::LotGlobals &Globals() { return *mGlobals; } // once Start has answered
    const char *Error() const { return mError.c_str(); }

    // The caller holds a FrameworkGlobals from before this until after Shutdown.
    bool Start()
    {
        auto *const settings = new cGZPropertyManagerString;
        if (!AddService(nGZEvent::cEventSystemService::Create(), "the event system") ||
            !AddService(cGZMessageServer2::Create(), "the message server") || !AddService(settings, "the settings"))
            return false;
        // The neighbourhood's other lots and passers-by are not on the lot.
        for (const char *name : {"enableLotImpostersInLot", "enableNeighborhoodOccupantsInLot"}) {
            const GZServiceString key(name);
            gz::AnyBoolean off(0);
            static_cast<cIGZPropertySetString *>(settings)->SetProperty(&key, &off);
        }

        mPersist = new cTSPersistSystem;
        mPersist->AddRef();
        if (!AddService(mPersist, "the persist system")) return false;
        for (const char *folder : {"Res\\Catalog\\Patterns\\", "Res\\Catalog\\Materials\\"})
            for (const std::string &path : mProducts.Find(folder))
                if (!AddPackagesIn(*mPersist, path)) return Fail("a product's package did not open");

        for (const std::string &scripts : mProducts.Find("Res\\Catalog\\Scripts\\")) mCatalogue.ReadScripts(scripts);
        ReadPackagedProducts(*mPersist, mCatalogue);
        mGlobals = new lotstandins::LotGlobals(&mCatalogue, &mConfiguration, &mGameState, &mNeighbourhood, &mObjects,
                                               &mSimulator);
        if (!AddService(static_cast<cITSGlobals *>(mGlobals), "the globals")) return false;
        mWorld = mParts.makeWorld();
        return AddService(mWorld, "the world database");
    }

    bool Load(const SavedLot &lot)
    {
        if (!AddPackage(*mPersist, lot.neighbourhoodPackage) || !AddPackage(*mPersist, lot.lotPackage))
            return Fail("the lot's packages did not open");
        cITSObjectFileRef *const records = NewFileRef(), *const file = NewFileRef();
        if (!records || !file) return Fail("no object file reference");
        // As the neighbourhood reads its lots (cTSNeighborhood::LoadLots): the record by its key, then the file's name.
        cRZString neighbourhoodPath(lot.neighbourhoodPackage);
        void *record = nullptr;
        if (records->BindFile(&neighbourhoodPath, kBindAsRecordFile) != 0 ||
            !mPersist->GetResource(
                cGZPersistResourceKey{cTSLotInfo::kClassId, records->GetGroup(), uint32_t(lot.number), 0}, kLotInfoIid,
                &record, 0, 0) ||
            !record)
            return Fail("the neighbourhood has no such lot");
        auto *const lotInfo = static_cast<cITSLotInfo *>(record);
        lotInfo->SetNameText(lot.lotPackage.c_str()); // not in the record: LoadLots sets it
        mGameState.SetLotInfo(lotInfo);
        mNeighbourhood.SetLot(lot.number, lotInfo);
        if (file->BindFile(lotInfo->GetName(), kBindAsLot) != 0) return Fail("the lot's package is not a segment");
        return mWorld->Load(file, lotInfo) || Fail("the world database did not load");
    }

    // Adds a service and starts it (Init), as the framework's start-up does.
    template <class Service> bool AddService(Service *object, const char *name)
    {
        void *face = nullptr;
        if (!object || !object->QueryInterface(cIGZSystemService::kIID, &face) || !face)
            return Fail(std::string(name) + " has no system service face");
        auto *const service = static_cast<cIGZSystemService *>(face);
        if (!mFramework.AddSystemService(service) || !service->Init())
            return Fail(std::string(name) + " did not start");
        service->SetServiceRunning(true);
        return true;
    }

    // Stops the services, the last started first; whether each said it stopped.
    bool Shutdown()
    {
        if (mPersist) mPersist->PreAppShutdown(); // ends its loader's thread
        bool stopped = true;
        const std::vector<cIGZSystemService *> services = mFramework.Services();
        for (auto it = services.rbegin(); it != services.rend(); ++it) stopped = (*it)->Shutdown() && stopped;
        return stopped;
    }

private:
    bool Fail(std::string why)
    {
        mError = std::move(why);
        return false;
    }
    cITSObjectFileRef *NewFileRef()
    {
        void *ref = nullptr;
        if (!mParts.makeClass(kFileRefClass, kFileRefIid, &ref)) return nullptr;
        return static_cast<cITSObjectFileRef *>(ref);
    }

    Parts mParts;
    lotstandins::Products mProducts;
    Framework mFramework;
    lotcatalog::ScriptCatalog mCatalogue;
    lotstandins::ConfigurationChangeManager mConfiguration;
    lotstandins::GameStateController mGameState;
    lotstandins::NeighborhoodInfo mNeighbourhoodInfo;
    lotstandins::Neighborhood mNeighbourhood;
    lotstandins::ObjectTable &mObjects;
    lotstandins::Simulator mSimulator;
    cTSPersistSystem *mPersist = nullptr;
    lotstandins::LotGlobals *mGlobals = nullptr;
    nTSWorld::cWorldDB *mWorld = nullptr;
    std::string mError;
};

} // namespace lotworld
