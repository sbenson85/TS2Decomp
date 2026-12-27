#pragma once

// A saved neighbourhood loaded as the game loads one, for standalone/hood_load.cpp and its acceptance test
// (tests/hood_load_acceptance.cpp). The services (events, messages, settings, the persist system) are our sources on both
// sides of the test; the neighbourhood's own classes come from `makeClass`, so the test can ask for the game's.
//
// Left out, and why:
//   cTSNeighborhoodManager::Load   makes the tutorial's missing folders, and nothing may be written beside the game's
//                                  files: the neighbourhood's record is read by its key and given to Add instead.
//   the product catalogue          every guid is a product of height 0, so no CRES model is read for an occupant.
//   object definitions             see hood_load_standins.h: people's person data and the inventories' tokens.
//   0x2c310f46, 0x3053cf74         the genetic table's record factory and the extra data tables are not rebuilt.

#include "hood_load_standins.h"
#include "lot_world_load.h"

#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyHistory.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodGroupData.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSPersistResourceFactoryFamilyRelationshipArray.h"
#include "ts/cTSStringSet.h"
#include "ts/cTSStringSetInternal.h"
#include "ts/cTSWeatherInfo.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hoodload {

// Classes whose headers name no class id.
inline constexpr uint32_t kGroupDataClass = 0xf05f6b60;
inline constexpr uint32_t kFamilyManagerClass = 0x2c1e46ae;
inline constexpr uint32_t kNeighborClass = 0xaace2efb;
inline constexpr uint32_t kFamilyRelationshipFactoryClass = 0xac870757;

inline constexpr uint32_t kInfoIid = 0xac8a7a29;
inline constexpr uint32_t kManagerIid = 0xcc8a6a62;
inline constexpr uint32_t kGroupDataIid = 0xf05f6b5a;
inline constexpr uint32_t kFamilyManagerIid = 0x0c1e4682;
inline constexpr uint32_t kNeighborManagerIid = 0xcc2a6a30;
inline constexpr uint32_t kTerrainIid = 0xabcb5d7a;
inline constexpr uint32_t kOccupantManagerIid = 0x6bd0dc57;
inline constexpr uint32_t kWeatherIid = 0xd21be2b7;
inline constexpr uint32_t kFamilyHistoryIid = 0x7ab5bcbc;

// The application options that name the neighbourhoods' folder (the user's and the product's), and the terrain settings.
inline constexpr uint32_t kUserNeighbourhoodsOption = 0x4c4324c5;
inline constexpr uint32_t kProductNeighbourhoodsOption = 0x8ce453ed;
inline constexpr uint32_t kTerrainIniOption = 0x4c4f2aeb;

// The string sets ask the language service for the language once and keep it; here it is US English from the start.
inline constexpr signed char kLanguage = 0;

#pragma warning(push)
#pragma warning(disable : 4250) // the product's virtual bases are implemented by the mixed-in classes
class HoodProduct final : public cITSProductNeighborhoodObject,
                          public lotcatalog::Product,
                          public lotcatalog::MaterialFace,
                          public lotcatalog::NumberIdentity {
public:
    explicit HoodProduct(uint32_t guid) { mKey = guid; }

    // UNKNOWN: what the product face's UnidentifiedNeighborhoodObjectSlotN do (src/ts declares them so). The occupants call
    // none of them while a neighbourhood is loaded, or they would end the program (Unasked).
    void UnidentifiedNeighborhoodObjectSlot0() override { Unasked("occupant product", "slot 0"); }
    void UnidentifiedNeighborhoodObjectSlot1() override { Unasked("occupant product", "slot 1"); }
    void UnidentifiedNeighborhoodObjectSlot2() override { Unasked("occupant product", "slot 2"); }
    void UnidentifiedNeighborhoodObjectSlot3() override { Unasked("occupant product", "slot 3"); }
    void UnidentifiedNeighborhoodObjectSlot4() override { Unasked("occupant product", "slot 4"); }
    void UnidentifiedNeighborhoodObjectSlot5() override { Unasked("occupant product", "slot 5"); }
    void SetHeight(float) override { Unasked("occupant product", "SetHeight"); }
    void UnidentifiedNeighborhoodObjectSlot7() override { Unasked("occupant product", "slot 7"); }
    const cIGZString *GetModelName() override { return mModelName.AsInterface(); }
    bool GetProductFlag() override { return false; }
    void UnidentifiedNeighborhoodObjectSlot10() override { Unasked("occupant product", "slot 10"); }
    void UnidentifiedNeighborhoodObjectSlot11() override { Unasked("occupant product", "slot 11"); }
    void UnidentifiedNeighborhoodObjectSlot12() override { Unasked("occupant product", "slot 12"); }
    float GetHeight() override { return 0.0f; } // a negative height would be measured from the model

private:
    cRZString mModelName;
};
#pragma warning(pop)

class HoodCatalogue final : public lotcatalog::ScriptCatalog {
public:
    void *FindExtra(uint32_t guid) override
    {
        std::unique_ptr<HoodProduct> &product = mProducts[guid];
        if (!product) product = std::make_unique<HoodProduct>(guid);
        return static_cast<cITSProductNeighborhoodObject *>(product.get());
    }
    float GetValueScale() override { return 1.0f; }

private:
    std::map<uint32_t, std::unique_ptr<HoodProduct>> mProducts;
};

class HoodOptions final : public lotstandins::AppCommon {
public:
    HoodOptions(std::string root, const lotstandins::Products &products)
        : mRoot(std::move(root)), mTerrainSettings(products.Find("Sys\\NeighborhoodTerrain.ini"))
    {
        SetProducts(&products);
    }

    bool GetOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t c) override
    {
        if (id != kUserNeighbourhoodsOption && id != kProductNeighbourhoodsOption)
            return AppCommon::GetOptionText(id, out, a, b, c);
        out->FromChar(mRoot.c_str());
        return true;
    }
    bool GetOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t c) override
    {
        if (id != kTerrainIniOption) return AppCommon::GetOptionList(id, list, a, b, c);
        auto *const out = static_cast<GZStringList *>(list);
        out->clear();
        for (const std::string &path : mTerrainSettings) out->emplace_back(path.c_str());
        return !out->empty();
    }
    bool HasOption(uint32_t id) override
    {
        if (id == kUserNeighbourhoodsOption || id == kProductNeighbourhoodsOption) return true;
        return id == kTerrainIniOption ? !mTerrainSettings.empty() : AppCommon::HasOption(id);
    }

private:
    std::string mRoot; // ends with '/'
    std::vector<std::string> mTerrainSettings;
};

class HoodApplication final : public lotworld::Application {
public:
    HoodApplication(std::string root, const lotstandins::Products &products) : mHoodOptions(std::move(root), products) {}
    bool QueryInterface(uint32_t iid, void **out) override { return mHoodOptions.QueryInterface(iid, out); }

private:
    HoodOptions mHoodOptions;
};

class HoodFramework final : public lotworld::Framework {
public:
    HoodFramework(const lotworld::ClassMaker &makeClass, std::string root, const lotstandins::Products &products)
        : Framework(makeClass), mHoodApplication(std::move(root), products)
    {
    }
    cIGZApp *Application() override { return &mHoodApplication; }

private:
    HoodApplication mHoodApplication;
};

// The globals with the neighbourhood's managers, each put in as it is made.
class HoodGlobals final : public cTSGlobals {
public:
    HoodGlobals(cITSCatalog *catalogue, lotstandins::ConfigurationChangeManager *configuration,
                NobodyPlays *state, NoPeople *people, PersonDataCache *personData)
    {
        mCatalog.Assign(catalogue);
        mConfigurationChangeManager.Assign(configuration);
        mGameStateController.Assign(state);
        mObjectTable.Assign(people);
        mObjectDefTable.Assign(personData);
    }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }

    void HoldNeighborhoodManager(void *manager) { mNeighborhoodManager.Assign(manager); }
    void HoldNeighborhood(void *neighborhood) { mNeighborhood.Assign(neighborhood); }
    void HoldNeighborManager(void *manager) { mNeighborManager.Assign(manager); }
    void HoldFamilyManager(void *manager) { mFamilyManager.Assign(manager); }
    void HoldTerrain(void *terrain) { mNeighborhoodTerrain.Assign(terrain); }
    void HoldOccupantManager(void *manager) { mUnidentified6C.Assign(manager); }
    void HoldWeather(void *weather) { mWeatherInfo.Assign(weather); }
};

// The classes the neighbourhood is made of: ours here, the game's on the original side of the test.
inline const std::vector<lotworld::ClassEntry> &HoodClasses()
{
    using lotworld::Factory;
    static const std::vector<lotworld::ClassEntry> classes = {
        {cTSNeighborhood::kClassId, reinterpret_cast<Factory>(&cTSNeighborhood::Create)},
        {cTSNeighborhoodInfo::kClassId, reinterpret_cast<Factory>(&cTSNeighborhoodInfo::Create)},
        {cTSNeighborhoodManager::kClassId, reinterpret_cast<Factory>(&cTSNeighborhoodManager::Create)},
        {kGroupDataClass, reinterpret_cast<Factory>(&cTSNeighborhoodGroupData::Create)},
        {kFamilyManagerClass, reinterpret_cast<Factory>(&cTSFamilyManager::Create)},
        {cTSFamily::kClassId, reinterpret_cast<Factory>(&cTSFamily::Create)},
        {cTSFamilyHistory::kClassId, reinterpret_cast<Factory>(&cTSFamilyHistory::Create)},
        {cTSFamilyRelationship::kClassId, reinterpret_cast<Factory>(&cTSFamilyRelationship::Create)},
        {cTSFamilyRelationshipArray::kClassId, reinterpret_cast<Factory>(&cTSFamilyRelationshipArray::Create)},
        {kFamilyRelationshipFactoryClass,
         reinterpret_cast<Factory>(&cTSPersistResourceFactoryFamilyRelationshipArray::Create)},
        {kNeighborClass, reinterpret_cast<Factory>(&cTSNeighbor::Create)},
        {cTSNeighborManager::kClassId, reinterpret_cast<Factory>(&cTSNeighborManager::Create)},
        {cTSLotInfo::kClassId, reinterpret_cast<Factory>(&cTSLotInfo::Create)},
        {cTSBaseLotInfo::kClassId, reinterpret_cast<Factory>(&cTSBaseLotInfo::Create)},
        {cTSWeatherInfo::kClassId, reinterpret_cast<Factory>(&cTSWeatherInfo::Create)},
        {cTSNHoodTerrain::kClassId, reinterpret_cast<Factory>(&cTSNHoodTerrain::Create)},
        {cTSNHoodOccupantManager::kClassId, reinterpret_cast<Factory>(&cTSNHoodOccupantManager::Create)},
        {cTSStringSet::kClassId, reinterpret_cast<Factory>(&cTSStringSet::Create)},
        {Inventory::kClassId, &Inventory::Create},
    };
    return classes;
}

// The classes that are ours on both sides of the test: the readers, and the saved simulator no lot's worth is read from.
inline std::vector<lotworld::ClassEntry> SharedClasses()
{
    std::vector<lotworld::ClassEntry> shared = {{SavedSimulator::kClassId, &SavedSimulator::Create}};
    for (const lotworld::ClassEntry &entry : lotworld::ReadingClasses()) {
        const bool own = std::any_of(HoodClasses().begin(), HoodClasses().end(),
                                     [&](const lotworld::ClassEntry &hood) { return hood.classId == entry.classId; });
        if (!own) shared.push_back(entry);
    }
    return shared;
}

// The neighbourhood's folder (".../Neighborhoods/N001"), split into the folder above it and its prefix.
struct HoodFolder {
    std::string root; // ends with '/'
    std::string prefix;

    explicit HoodFolder(std::string folder)
    {
        std::replace(folder.begin(), folder.end(), '\\', '/');
        while (!folder.empty() && folder.back() == '/') folder.pop_back();
        const size_t name = folder.rfind('/') + 1;
        root = name ? folder.substr(0, name) : "./";
        prefix = folder.substr(name);
    }
    std::string Package() const { return root + prefix + "/" + prefix + "_Neighborhood.package"; }
    std::string Lots() const { return root + prefix + "/Lots/"; }
    std::string Characters() const { return root + prefix + "/Characters/"; }
};

// One loaded neighbourhood. What it makes lives until the process ends, as the game's does.
class HoodWorld {
public:
    // `game`: the newest product's folder.
    HoodWorld(const std::string &game, const std::string &folder, lotworld::ClassMaker makeClass)
        : mFolder(folder), mMakeClass(std::move(makeClass)), mProducts(game),
          mFramework(mMakeClass, mFolder.root, mProducts)
    {
    }

    lotworld::Framework &GetFramework() { return mFramework; }
    const char *Error() const { return mError.c_str(); }

    // The caller holds a FrameworkGlobals from before this until after Shutdown.
    bool Start()
    {
        tsstringset_detail::CurrentLanguageCache() = kLanguage;
        if (!AddService(nGZEvent::cEventSystemService::Create(), "the event system") ||
            !AddService(cGZMessageServer2::Create(), "the message server") ||
            !AddService(new cGZPropertyManagerString, "the settings"))
            return false;
        mPersist = new cTSPersistSystem;
        mPersist->AddRef();
        if (!AddService(mPersist, "the persist system")) return false;
        mGlobals = new HoodGlobals(&mCatalogue, &mConfiguration, &mGameState, &mPeople, &mPersonData);
        return AddService(static_cast<cITSGlobals *>(mGlobals), "the globals");
    }

    bool Load()
    {
        return OpenPackages() && LoadNeighborhood() && LoadPeople() && LoadGround();
    }

    bool Shutdown()
    {
        if (mPersist) mPersist->PreAppShutdown();
        bool stopped = true;
        const std::vector<cIGZSystemService *> services = mFramework.Services();
        for (auto it = services.rbegin(); it != services.rend(); ++it) stopped = (*it)->Shutdown() && stopped;
        return stopped;
    }

    const std::string &Prefix() const { return mFolder.prefix; } // the folder's code, e.g. N001
    uint32_t Group() const { return mGroup; }
    cTSPersistSystem &Persist() { return *mPersist; }
    cITSNeighborhoodInfo *Info() const { return mInfo; }
    cITSNeighborhoodManager *Neighborhoods() const { return mNeighborhoods; }
    cITSNeighborhoodGroupData *GroupData() const { return mGroupData; }
    cITSNeighborhood *Neighborhood() const { return mNeighborhood; }
    cITSNeighborManager *Neighbors() const { return mNeighbors; }
    cITSFamilyManager *Families() const { return mFamilies; }
    cITSNHoodTerrain *Terrain() const { return mTerrain; }
    cITSNHoodOccupantManager *Occupants() const { return mOccupants; }
    cITSWeatherInfo *Weather() const { return mWeather; } // null before Seasons

    // The keys of the neighbourhood's records of one type, in the order of their instances.
    std::vector<cGZPersistResourceKey> Keys(uint32_t type)
    {
        cIGZPersistResourceKeyList list;
        mPersist->GetResourceKeyListOfType(&list, type);
        std::vector<cGZPersistResourceKey> keys;
        for (const cGZPersistResourceKey &key : list)
            if (key.group == mGroup) keys.push_back(key);
        std::sort(keys.begin(), keys.end(), [](const auto &a, const auto &b) { return a.instance < b.instance; });
        return keys;
    }

    template <class Face> Face *Resource(const cGZPersistResourceKey &key, uint32_t iid)
    {
        void *face = nullptr;
        return mPersist->GetResource(key, iid, &face, 0, 0) ? static_cast<Face *>(face) : nullptr;
    }

private:
    bool Fail(std::string error)
    {
        mError = std::move(error);
        return false;
    }

    template <class Service> bool AddService(Service *object, const char *name)
    {
        void *face = nullptr;
        if (!object || !object->QueryInterface(cIGZSystemService::kIID, &face) || !face)
            return Fail(std::string(name) + " has no system service face");
        auto *const service = static_cast<cIGZSystemService *>(face);
        if (!mFramework.AddSystemService(service) || !service->Init()) return Fail(std::string(name) + " did not start");
        service->SetServiceRunning(true);
        return true;
    }

    template <class Face> bool Make(uint32_t classId, uint32_t iid, Face **out, const char *name)
    {
        void *face = nullptr;
        if (!mMakeClass(classId, iid, &face) || !face) return Fail(std::string(name) + " was not made");
        *out = static_cast<Face *>(face);
        return true;
    }

    template <class Face> bool ReadFirst(uint32_t type, uint32_t iid, Face **out, const char *name)
    {
        const std::vector<cGZPersistResourceKey> keys = Keys(type);
        *out = keys.empty() ? nullptr : Resource<Face>(keys.front(), iid);
        return *out || Fail(std::string("the package has no ") + name);
    }

    static bool IsFolder(const std::string &path)
    {
        const DWORD attributes = GetFileAttributesA(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
    }

    // A lot counts only while its own package is one of the persist system's, so the lots' are opened too.
    bool OpenPackages()
    {
        // cTSNeighborhoodManager::Add makes these two when they are missing, and nothing may be written here.
        if (!IsFolder(mFolder.Lots()) || !IsFolder(mFolder.Characters()))
            return Fail("the neighbourhood has no Lots or no Characters folder");
        if (!lotworld::AddPackagesIn(*mPersist, mFolder.Lots()) || !lotworld::AddPackage(*mPersist, mFolder.Package()))
            return Fail("the neighbourhood's packages did not open");
        cITSObjectFileRef *records = nullptr;
        if (!Make(lotworld::kFileRefClass, lotworld::kFileRefIid, &records, "an object file reference")) return false;
        cRZString path(mFolder.Package());
        if (records->BindFile(&path, lotworld::kBindAsRecordFile) != 0) return Fail("the package has no group");
        mGroup = records->GetGroup();
        return true;
    }

    bool LoadNeighborhood()
    {
        if (!Make(cTSNeighborhoodManager::kClassId, kManagerIid, &mNeighborhoods, "the neighbourhood manager")) return false;
        mGlobals->HoldNeighborhoodManager(mNeighborhoods);
        if (!ReadFirst(cTSNeighborhoodInfo::kClassId, kInfoIid, &mInfo, "neighbourhood information")) return false;
        mInfo->LoadTexts();
        if (!mNeighborhoods->Add(mInfo)) return Fail("the neighbourhood manager refused the neighbourhood");

        if (!Make(kGroupDataClass, kGroupDataIid, &mGroupData, "the neighbourhood group")) return false;
        if (!mGroupData->Refresh(mInfo)) return Fail("the neighbourhood did not load");
        mNeighborhood = static_cast<cITSNeighborhood *>(mGroupData->GetCurrent());
        if (!mNeighborhood) return Fail("there is no current neighbourhood");
        mGlobals->HoldNeighborhood(mNeighborhood);
        return true;
    }

    bool LoadPeople()
    {
        if (!Make(cTSNeighborManager::kClassId, kNeighborManagerIid, &mNeighbors, "the neighbour manager")) return false;
        mGlobals->HoldNeighborManager(mNeighbors);
        // 0: people without person data stay, as none has any here.
        if (!mNeighbors->Reload(mGroup, 0)) return Fail("the neighbours did not load");
        if (!Make(kFamilyManagerClass, kFamilyManagerIid, &mFamilies, "the family manager")) return false;
        mGlobals->HoldFamilyManager(mFamilies);
        return mFamilies->Load(mGroup) || Fail("the families did not load");
    }

    bool LoadGround()
    {
        if (!ReadFirst(cTSNHoodTerrain::kClassId, kTerrainIid, &mTerrain, "terrain")) return false;
        mGlobals->HoldTerrain(mTerrain);
        if (!ReadFirst(cTSNHoodOccupantManager::kClassId, kOccupantManagerIid, &mOccupants, "occupants")) return false;
        mGlobals->HoldOccupantManager(mOccupants);
        if (Keys(cTSWeatherInfo::kClassId).empty()) return true;
        if (!ReadFirst(cTSWeatherInfo::kClassId, kWeatherIid, &mWeather, "weather")) return false;
        mGlobals->HoldWeather(mWeather);
        return true;
    }

    HoodFolder mFolder;
    lotworld::ClassMaker mMakeClass;
    lotstandins::Products mProducts;
    HoodFramework mFramework;
    HoodCatalogue mCatalogue;
    lotstandins::ConfigurationChangeManager mConfiguration;
    NobodyPlays mGameState;
    NoPeople mPeople;
    PersonDataCache mPersonData;
    std::string mError;

    cTSPersistSystem *mPersist = nullptr;
    HoodGlobals *mGlobals = nullptr;
    uint32_t mGroup = 0;
    cITSNeighborhoodInfo *mInfo = nullptr;
    cITSNeighborhoodManager *mNeighborhoods = nullptr;
    cITSNeighborhoodGroupData *mGroupData = nullptr;
    cITSNeighborhood *mNeighborhood = nullptr;
    cITSNeighborManager *mNeighbors = nullptr;
    cITSFamilyManager *mFamilies = nullptr;
    cITSNHoodTerrain *mTerrain = nullptr;
    cITSNHoodOccupantManager *mOccupants = nullptr;
    cITSWeatherInfo *mWeather = nullptr;
};

} // namespace hoodload
