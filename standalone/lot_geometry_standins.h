#pragma once
// lot_geometry's stand-in services: what the game's application object and a few not yet reimplemented (or not yet
// image-free) services answer while a lot is loaded and drawn. Each answers only what that path asks; any other call
// stops the program and names itself.
//
//  - AppCommon         cTSAppCommonImpl (0xebabd35c), the option store: its start-up still calls the original
//  - CommonSystem      cTSCommonSystem (service 0x8af76dc8): the same
//  - EffectsManager    cTSEffectsManager: the parser its start-up makes still calls the original; no effect is known, so
//                      the lot is drawn without its particles
//  - CheatSystem       cTSCheatSystem (service 0x2a4915ea): no console here, so no command is ever given
//  - CameraControllers cTSCameraControllerManager (class 0x6afa13be): its event registry is still the image's; the
//                      frame's camera is placed by lot_geometry itself
//  - LotImposterDisplay cLotImposterDisplay (class 0x8c360cf7): its Update (0x2b3040) still calls the original's box
//                      test (0x19d340), and its strings and tables are the image's; the setting that shows the
//                      neighbouring lots' pictures is off, so it is only hidden
//  - MainToolbar       cTSMainToolbar (service 0xe92db716), which needs the game's windows
//  - PaintingService   cTSUIPaintingService (service 0x1835d96f): its thumbnails come from the game's dialogs (0x20e031)
//  - LotGlobals        our cTSGlobals without the simulation its Init would start
//  - ConfigurationChangeManager (with its RenderStrategy), GameStateController: the two of the globals' objects the
//                      scene graph asks
#include "gz/cGZAny.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSConfigurationChangeManager.h"
#include "ifaces/cITSDisplayListRenderStrategy.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cITSGameStateController.h"
#include "lot_geometry_catalog.h"
#include "lot_geometry_surroundings.h"
#include "rz/RZSystemServiceBase.h"
#include "sg/cITSCameraControllerManager.h"
#include "ts/cITSAppFW.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSEffectsMaps.h"
#include "ts/cTSGlobals.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSMainToolbar.h"

#include <windows.h>

#include <bitset>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace lotstandins {

using lotcatalog::Unasked;

// ---- the installed products ----

// The products beside the one given on the command line, the base game's first, in the order they came out: where two
// hold the same thing, the later one's is the game's.
class Products {
public:
    explicit Products(std::string newest)
    {
        static constexpr const char *kReleaseOrder[] = {"Base", "EP1", "EP2", "EP3", "SP1", "SP2", "EP4", "EP5", "SP4",
                                                        "SP5",  "EP6", "SP6", "EP7", "SP7", "SP8", "EP8", "EP9"};
        while (!newest.empty() && (newest.back() == '\\' || newest.back() == '/')) newest.pop_back();
        const size_t slash = newest.find_last_of("\\/");
        const std::string parent = slash == std::string::npos ? "" : newest.substr(0, slash + 1);
        for (const char *name : kReleaseOrder) {
            const std::string data = parent + name + "\\TSData\\";
            if (GetFileAttributesA(data.c_str()) != INVALID_FILE_ATTRIBUTES) mDataFolders.push_back(data);
            if (lotcatalog::SameName(newest.substr(parent.size()), name)) break;
        }
    }

    // `path` (under TSData) in every product that has it, or in the newest of them only.
    std::vector<std::string> Find(const std::string &path, bool newestOnly = false) const
    {
        std::vector<std::string> found;
        for (const std::string &folder : mDataFolders) {
            if (GetFileAttributesA((folder + path).c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            if (newestOnly) found.clear();
            found.push_back(folder + path);
        }
        return found;
    }

private:
    std::vector<std::string> mDataFolders;
};

// ---- the application ----

// The option store (slot 37's application, asked for 0xebabd35c), answering the paths the game's resource configuration
// gives each key. A key it does not know has no value, as for a game without that setting.
class AppCommon : public cITSAppCommon {
public:
    void SetProducts(const Products *products) { mProducts = products; }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kIid) return false;
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    bool GetOptionText(uint32_t id, cIGZString *out, uint32_t, uint32_t, int32_t) override
    {
        const std::vector<std::string> paths = Paths(id);
        if (paths.empty()) return false;
        out->FromChar(paths.back().c_str());
        return true;
    }
    bool GetOptionList(uint32_t id, void *list, uint32_t, uint32_t, int32_t) override
    {
        auto *const out = static_cast<GZStringList *>(list);
        out->clear();
        for (const std::string &path : Paths(id)) out->emplace_back(path.c_str());
        return !out->empty();
    }
    bool ReadOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t c) override
    {
        return GetOptionText(id, out, a, b, c);
    }
    bool ReadOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t c) override
    {
        return GetOptionList(id, list, a, b, c);
    }
    bool HasOption(uint32_t key) override { return !Paths(key).empty(); }

    // The store's own start-up and its writers.
    bool AddOption(uint32_t, uint32_t, const char *, uint32_t, int32_t) override { return Unasked("option", "AddOption"); }
    bool IsNameUnused(cIGZString *) override { return Unasked("option", "IsNameUnused"); }
    bool IsOptionNameUnused(uint32_t) override { return Unasked("option", "IsOptionNameUnused"); }
    void SetAppName(const char *) override { Unasked("option", "SetAppName"); }
    bool InitOptions() override { return Unasked("option", "InitOptions"); }
    bool FindProductDirectories() override { return Unasked("option", "FindProductDirectories"); }
    bool SetupUserDataDirectories() override { return Unasked("option", "SetupUserDataDirectories"); }
    bool ReadResourceConfiguration() override { return Unasked("option", "ReadResourceConfiguration"); }
    void RegisterRegistryHandlers() override { Unasked("option", "RegisterRegistryHandlers"); }

private:
    static constexpr uint32_t kIid = 0xebabd35c;

    std::vector<std::string> Paths(uint32_t id) const
    {
        static constexpr struct {
            uint32_t id;
            const char *path; // under a product's TSData
            bool newestOnly;
        } kPaths[] = {
            {0xcc9f7591, "Res\\Config\\", true},
            {0xcc9f7985, "Res\\Config\\TS2Config.txt", false},
            {0xac9f7a5a, "Res\\Config\\LODConfig.txt", false},
            {0xcc9a696d, "Res\\Config\\objectImposters.txt", false},
            {0xcdefbd7d, "Res\\Lights\\", false},
            {0x6c9f7a1f, "Res\\Lights\\Lighting.txt", false},
            {0x4c9f79fd, "Res\\Lights\\LightRig.txt", false},
            {0x2e5c023e, "Res\\Lighting\\", false},
            {0x4ea750fe, "Res\\Cameras\\", false},
            {0x2ea751e4, "Res\\Cameras\\cameras.txt", false},
            {0xee5c0210, "Res\\Terrain\\", false},
            {0x2bd0234d, "Res\\Objects\\", true},
            {0xcdd17ed5, "Res\\Materials\\", true},
            {0x2bd051f9, "Res\\Catalog\\", false},
            {0x0c4f28ba, "Sys\\Terrain.ini", true},
        };
        for (const auto &entry : kPaths)
            if (entry.id == id) return mProducts->Find(entry.path, entry.newestOnly);
        return {};
    }

    const Products *mProducts = nullptr;
};

// ---- the services ----

// The effects manager of a game that knows no effect: what the scene graph registers with it is kept alive and never used.
class EffectsManager final : public cITSEffectsManager, public rz::cRZUnknown {
public:
    // `parser`: the parser the effects' scripts would be read with.
    explicit EffectsManager(void *parser) : mParser(parser) { mMaps.Init(); }

    bool QueryInterface(uint32_t iid, void **out) override { return rz::cRZUnknown::QueryInterface(iid, out); }
    uint32_t AddRef() override { return rz::cRZUnknown::AddRef(); }
    uint32_t Release() override { return rz::cRZUnknown::Release(); }

    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool HasEffectVariant(const void *) override { return false; }
    bool HasEffect(const char *) override { return false; }
    bool CreateEffect(uint32_t, uint32_t, void **) override { return false; }
    bool CreateVisualEffect(const char *, void **) override { return false; }
    void SetDetail(float) override {}
    void SetTimeMode(int32_t) override {}
    void Update(float, float) override {}
    void UpdateMs(uint32_t, uint32_t) override {}
    void *GetBCC() override { return static_cast<cITSEffectsMaps *>(&mMaps); }
    void SetSlotObject(int32_t, cIGZUnknown *object) override { Keep(object); }
    void SetNamedA(const char *, cIGZUnknown *collider) override { Keep(collider); }
    void SetNamedB(const char *, cIGZUnknown *constraint) override { Keep(constraint); }
    // The scene's state bits, which the material scripts read back: the lighting manager sets bit 0 by day (tsIsDay).
    void SetDebugBit(uint32_t bit, bool value) override { mBits.set(bit, value); }
    bool GetDebugBit(uint32_t bit) override { return mBits.test(bit); }
    void *GetRendererBase() override { return mParser; }
    void SetScene(cIGZUnknown *) override {}
    void SetCamera(cIGZUnknown *) override {}

    void SetPaths(const char *, const char *) override { Unasked("effects", "SetPaths"); }
    void AddPaths(const char *, const char *) override { Unasked("effects", "AddPaths"); }
    void SetFlag(uint32_t, bool) override { Unasked("effects", "SetFlag"); }
    bool GetFlag(uint32_t) override { return Unasked("effects", "GetFlag"); }
    void LoadEffects() override { Unasked("effects", "LoadEffects"); }
    void ParseResources(const void *) override { Unasked("effects", "ParseResources"); }
    void SetState(int32_t) override { Unasked("effects", "SetState"); }
    void SetMaxDetail(uint32_t) override { Unasked("effects", "SetMaxDetail"); }
    EffectsParameters *GetParams() override { return Unasked("effects", "GetParams"); }
    EffectsParameters *GetParams2() override { return Unasked("effects", "GetParams2"); }
    int32_t GetState() override { return Unasked("effects", "GetState"); }
    cIGZUnknown *GetSlotObject(int32_t) override { return Unasked("effects", "GetSlotObject"); }
    cIGZUnknown *GetNamedA(const char *) override { return Unasked("effects", "GetNamedA"); }
    cIGZUnknown *GetNamedB(const char *) override { return Unasked("effects", "GetNamedB"); }
    uint32_t GetEffectNameCount() override { return Unasked("effects", "GetEffectNameCount"); }
    void PrintStats(void *) override { Unasked("effects", "PrintStats"); }
    void ListActive(void *, const char *) override { Unasked("effects", "ListActive"); }
    void ListEffects(void *, const char *) override { Unasked("effects", "ListEffects"); }
    int32_t CopyEffectNames(char **, int32_t, int32_t, const char *) override
    {
        return Unasked("effects", "CopyEffectNames");
    }
    void SetCameraAndRefresh(cIGZUnknown *) override { Unasked("effects", "SetCameraAndRefresh"); }
    cIGZUnknown *GetScene() override { return Unasked("effects", "GetScene"); }
    cIGZUnknown *GetCamera() override { return Unasked("effects", "GetCamera"); }
    int32_t GetDebugValue() override { return Unasked("effects", "GetDebugValue"); }

private:
    void Keep(cIGZUnknown *object)
    {
        if (object) object->AddRef(); // for the whole run
    }

    std::bitset<32> mBits;
    void *mParser;
    cTSEffectsMaps mMaps;
};

// cTSCommonSystem's managers.
class CommonSystem final : public cITSCommonSystem, public rz::cRZSystemService {
public:
    static constexpr uint32_t kServiceId = 0x8af76dc8;

    CommonSystem(cIGZUnknown *cameraControllers, cITSEffectsManager *effects)
        : rz::cRZSystemService(kServiceId, 0), mCameraControllers(cameraControllers), mEffects(effects)
    {
    }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cITSCommonSystem::kIid) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSCommonSystem *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    cIGZUnknown *GetCameraControllerManager() override { return mCameraControllers; }
    cIGZUnknown *GetEffectsManager() override { return mEffects; }
    cIGZUnknown *GetRenderTargetTextureManager() override { return nullptr; }
    // The registry holds none of the game's settings here.
    bool ReadAppDword(const char *, uint32_t *, const char *) override { return false; }
    bool ReadAppString(const char *, cIGZString *, const char *) override { return false; }
    bool ReadAppStringAny(const char *, cIGZString *, const char *) override { return false; }
    bool ReadProductDword(const char *, const char *, uint32_t *, const char *) override { return false; }
    bool ReadProductString(const char *, const char *, cIGZString *, const char *) override { return false; }
    bool ReadProductStringAny(const char *, const char *, cIGZString *, const char *) override { return false; }

    bool CollectTextureKeys(cIGZUnknown *, CommonTextureKeys *) override { return Unasked("common", "CollectTextureKeys"); }
    uint32_t NextId() override { return Unasked("common", "NextId"); }
    bool IsValidId(uint32_t) override { return Unasked("common", "IsValidId"); }
    bool WriteAppString(const char *, cIGZString *, const char *) override { return Unasked("common", "WriteAppString"); }
    bool WriteProductString(const char *, const char *, cIGZString *, const char *) override
    {
        return Unasked("common", "WriteProductString");
    }
    bool GetRegionCode(cIGZString *) override { return Unasked("common", "GetRegionCode"); }
    uint32_t GetRegion() override { return Unasked("common", "GetRegion"); }
    bool GetContentVersions(cIGZString *) override { return Unasked("common", "GetContentVersions"); }
    cIGZUnknown *GetStringPool() override { return Unasked("common", "GetStringPool"); }
    bool GetUserGuid(uint32_t *) override { return Unasked("common", "GetUserGuid"); }

private:
    cIGZUnknown *mCameraControllers;
    cITSEffectsManager *mEffects;
};

// Takes the systems' cheat commands and never runs one.
class CheatSystem final : public cITSCheatSystem, public rz::cRZSystemService {
public:
    // `parser`: the parser the commands are defined in (the game's is the console's own).
    explicit CheatSystem(nGZCommandParser::cIBaseParser *parser) : rz::cRZSystemService(kClsid, 0), mParser(parser) {}

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cITSCheatSystem::kIid) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSCheatSystem *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    nGZCommandParser::cIBaseParser *GetParser() override { return mParser; }
    void AddCommand(nGZCommandParser::cICommand *) override {}
    bool RemoveCommandNamed(const char *) override { return Unasked("cheats", "RemoveCommandNamed"); }
    bool RemoveCommand(nGZCommandParser::cICommand *) override { return true; }
    bool ExecuteCommand(const char *) override { return Unasked("cheats", "ExecuteCommand"); }
    bool GetMatchingCommands(const char *, nGZCommandParser::NameVector *) override
    {
        return Unasked("cheats", "GetMatchingCommands");
    }

private:
    nGZCommandParser::cIBaseParser *mParser;
};

// ---- the scene graph's two parts not yet free of the image ----

class CameraControllers final : public cITSCameraControllerManager {
public:
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kIid) return false;
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void LoadConfig(cIGZString *) override {}
    void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer) override { mViewer = viewer; }
    nGZSceneGraph::cIViewerRefNode *GetViewer() override { return mViewer; }
    uint32_t GetControllerCount() override { return 0; }
    int32_t FindController(const char *) override { return -1; }
    cITSCameraGenericController *GetController(uint32_t) override { return nullptr; }
    cITSCameraGenericController *GetActiveController() override { return nullptr; }
    cITSCameraGenericController *GetPreviousController() override { return nullptr; }
    int32_t GetActiveIndex() override { return -1; }
    bool IsHeld() override { return false; }
    void Update(uint32_t) override {} // no controller moves the camera

    bool Init() override { return Unasked("camera", "Init"); }
    bool Shutdown() override { return Unasked("camera", "Shutdown"); }
    void ActivateNext() override { Unasked("camera", "ActivateNext"); }
    void ActivatePrevious() override { Unasked("camera", "ActivatePrevious"); }
    bool ActivateController(const char *) override { return Unasked("camera", "ActivateController"); }
    void SetActive(int32_t) override { Unasked("camera", "SetActive"); }
    void AddController(cITSCameraGenericController *) override { Unasked("camera", "AddController"); }
    void RemoveController(int32_t) override { Unasked("camera", "RemoveController"); }
    void Hold() override { Unasked("camera", "Hold"); }
    void Unhold() override { Unasked("camera", "Unhold"); }
    bool TranslateInput(const nGZEvent::cInputRecord *) override { return Unasked("camera", "TranslateInput"); }
    void SetClearColor(uint8_t, uint8_t, uint8_t) override { Unasked("camera", "SetClearColor"); }
    bool SaveState(ifaces::cIGZOStream *) override { return Unasked("camera", "SaveState"); }
    bool LoadState(ifaces::cIGZIStream *) override { return Unasked("camera", "LoadState"); }
    void SetControllerParam(const char *, uint32_t) override { Unasked("camera", "SetControllerParam"); }

    // cIAbstractBehavior
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override { Unasked("camera", "OnEvent"); }
    bool OnQuery(uint32_t, uint32_t, void *) override { return Unasked("camera", "OnQuery"); }
    void NotifyListeners(uint32_t, uint32_t, void *) override { Unasked("camera", "NotifyListeners"); }
    bool AskListeners(uint32_t, uint32_t, void *) override { return Unasked("camera", "AskListeners"); }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override { Unasked("camera", "SetAttribute"); }
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override { Unasked("camera", "Connect"); }
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override { Unasked("camera", "Disconnect"); }
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override { Unasked("camera", "GetAttribute"); }
    uint32_t IsActive() override { return Unasked("camera", "IsActive"); }
    uint32_t GetEventCount() override { return Unasked("camera", "GetEventCount"); }
    nGZEvent::cAttributeIDRange GetEventIds() override { return Unasked("camera", "GetEventIds"); }
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t) override { return Unasked("camera", "GetEventAttribute"); }

private:
    nGZSceneGraph::cIViewerRefNode *mViewer = nullptr;
};

class LotImposterDisplay final : public ifaces::cILotImposterDisplay {
public:
    static void *__cdecl Create()
    {
        static LotImposterDisplay display;
        return static_cast<ifaces::cILotImposterDisplay *>(&display);
    }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kIid) return false;
        *out = this;
        return true;
    }
    void vf1_cILotImposterDisplay() override {} // AddRef: a static
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    void SetShown(uint8_t shown) override
    {
        if (shown) Unasked("lot imposter display", "SetShown(true)");
    }

    void Start(void *, uint32_t) override { Unasked("lot imposter display", "Start"); }
    void Load2D(int32_t) override { Unasked("lot imposter display", "Load2D"); }
    void Refresh() override {} // hidden
    void vf9_cILotImposterDisplay() override { Unasked("lot imposter display", "slot 9"); }
    uint32_t SecondMap(void *) override { return Unasked("lot imposter display", "SecondMap"); }
    bool FindLot(int32_t, void *) override { return Unasked("lot imposter display", "FindLot"); }
    bool IsDrawnKind(void *) override { return Unasked("lot imposter display", "IsDrawnKind"); }

private:
    static constexpr uint32_t kIid = 0x6c360cec;
};

// ---- the painting service ----

// Asked for the average colour of each floor and wall covering, which the room light takes up. The service reads it from
// the covering's thumbnail; without thumbnails every covering has the colour it gives for a missing one.
class PaintingService final : public cITSUIPaintingService, public rz::cRZSystemService {
public:
    PaintingService() : rz::cRZSystemService(kPaintingService, 0) {}

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cITSUIPaintingService::kIID) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSUIPaintingService *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    // Stand-in value: no thumbnails here, so every name gets the grey the original gives one without a thumbnail.
    void GetLotColor(int32_t, const char *, float *rgb) override { rgb[0] = rgb[1] = rgb[2] = 0.5f; }
    uint32_t ComposeLayers(cTSUIPaintLayers, cIGZString *, bool) override { return Unasked("painting", "ComposeLayers"); }
    uint32_t CreateTexture(cIGZUnknown *, cIGZString *, bool) override { return Unasked("painting", "CreateTexture"); }
    uint32_t CreateThumbnailTexture(cIGZString *, cIGZUnknown *, bool, uint32_t) override
    {
        return Unasked("painting", "CreateThumbnailTexture");
    }
    uint32_t CreateNumberTexture(int32_t, cIGZString *) override { return Unasked("painting", "CreateNumberTexture"); }
    uint32_t CreateTextTexture(cIGZString *, cIGZString *) override { return Unasked("painting", "CreateTextTexture"); }

private:
    static constexpr uint32_t kPaintingService = 0x1835d96f;
};

// ---- the toolbar ----

// How the toolbar's view buttons show the walls (cTSMainToolbar's numbers). Only the last shows the roofs.
enum class WallView : int32_t { kDown = 0, kCutaway = 1, kUp = 2, kRoofs = 3 };

// The live mode's toolbar with no panel open. A lot opens on the ground level with its walls up; lot_geometry's --walls
// and --level press the view and level buttons (PressViewButtons), which set what it answers here.
class MainToolbar final : public cITSMainToolbar, public rz::cRZSystemService {
public:
    MainToolbar() : rz::cRZSystemService(kToolbarService, 0) {}

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cITSMainToolbar::kIID) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSMainToolbar *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }

    int32_t PanelMode() override { return 0; }
    int32_t Level() override { return mLevel; }
    int32_t View() override { return static_cast<int32_t>(mView); }
    bool AreTilesUnlocked() override { return false; }
    int32_t SeasonView() override { return 0; }

    void Show(int32_t level, WallView view)
    {
        mLevel = level;
        mView = view;
    }

    bool Init() override { return true; }
    void MarkModified() override { Unasked("toolbar", "MarkModified"); }
    bool IsModified() override { return Unasked("toolbar", "IsModified"); }
    bool IsLotChanged() override { return Unasked("toolbar", "IsLotChanged"); }
    bool SaveTo(cITSObjectFileRef *) override { return Unasked("toolbar", "SaveTo"); }
    bool LoadFrom(cITSObjectFileRef *) override { return Unasked("toolbar", "LoadFrom"); }
    void ResetGameState() override { Unasked("toolbar", "ResetGameState"); }
    void SetControlPanel(ifaces::cIGZWin *) override { Unasked("toolbar", "SetControlPanel"); }
    ifaces::cIGZWin *GetControlPanel() override { return Unasked("toolbar", "GetControlPanel"); }
    void SetController(cIGZUnknown *) override { Unasked("toolbar", "SetController"); }
    cIGZUnknown *GetSceneGraphWindow() override { return Unasked("toolbar", "GetSceneGraphWindow"); }
    cITSUCPState *GetControlPanelState() override { return Unasked("toolbar", "GetControlPanelState"); }
    cIGZUnknown *GetControlPanelWindow(uint32_t) override { return Unasked("toolbar", "GetControlPanelWindow"); }
    void SetGameSpeed(int32_t, bool, bool) override { Unasked("toolbar", "SetGameSpeed"); }
    void SetPaused(bool, bool) override { Unasked("toolbar", "SetPaused"); }
    void PushPause() override { Unasked("toolbar", "PushPause"); }
    void PopPause() override { Unasked("toolbar", "PopPause"); }
    bool PausePushed() override { return Unasked("toolbar", "PausePushed"); }
    void SetApplicationActive(bool) override { Unasked("toolbar", "SetApplicationActive"); }
    void OnWindowActivated(bool) override { Unasked("toolbar", "OnWindowActivated"); }
    uint32_t RequestedPanelMode() override { return Unasked("toolbar", "RequestedPanelMode"); }
    void SetPanelMode(uint32_t, bool) override { Unasked("toolbar", "SetPanelMode"); }
    void SetLevel(int32_t) override { Unasked("toolbar", "SetLevel"); }
    void SetView(int32_t) override { Unasked("toolbar", "SetView"); }
    void SetUnidentifiedB4(uint16_t) override { Unasked("toolbar", "SetUnidentifiedB4"); }
    uint16_t UnidentifiedB4() override { return Unasked("toolbar", "UnidentifiedB4"); }
    void SetQuickTips(bool) override { Unasked("toolbar", "SetQuickTips"); }
    void SetUnidentified9F(bool) override { Unasked("toolbar", "SetUnidentified9F"); }
    bool Unidentified9F() override { return Unasked("toolbar", "Unidentified9F"); }
    bool RotatesCameraSims1Way() override { return Unasked("toolbar", "RotatesCameraSims1Way"); }
    cITSUserToolHandler *GetToolHandler() override { return Unasked("toolbar", "GetToolHandler"); }
    void GoToObject(uint32_t) override { Unasked("toolbar", "GoToObject"); }
    void FollowPerson(ifaces::cITSPerson *) override { Unasked("toolbar", "FollowPerson"); }
    void FocusSelected() override { Unasked("toolbar", "FocusSelected"); }
    void FollowSelectedPerson(bool) override { Unasked("toolbar", "FollowSelectedPerson"); }
    void SetFollowedPerson(ifaces::cITSPerson *, bool) override { Unasked("toolbar", "SetFollowedPerson"); }
    void SelectNextPerson() override { Unasked("toolbar", "SelectNextPerson"); }
    uint32_t GetFollowedObject() override { return Unasked("toolbar", "GetFollowedObject"); }
    void ShowLivePicture(uint32_t) override { Unasked("toolbar", "ShowLivePicture"); }
    cRZString *GetGameTitle() override { return Unasked("toolbar", "GetGameTitle"); }
    cIGZUnknown *GetEventSink() override { return Unasked("toolbar", "GetEventSink"); }
    cITSUserToolUndoManager *GetUndoManager() override { return Unasked("toolbar", "GetUndoManager"); }
    void SetRewardToolActive(bool) override { Unasked("toolbar", "SetRewardToolActive"); }
    void PlaceReward(uint32_t, bool) override { Unasked("toolbar", "PlaceReward"); }
    void SelectBuildTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectBuildTool"); }
    void SetTilesUnlocked(bool) override { Unasked("toolbar", "SetTilesUnlocked"); }
    void SetUnidentifiedAC(bool) override { Unasked("toolbar", "SetUnidentifiedAC"); }
    void SetUnidentifiedAD(bool) override { Unasked("toolbar", "SetUnidentifiedAD"); }
    bool ConstrainsFloorElevation() override { return Unasked("toolbar", "ConstrainsFloorElevation"); }
    bool SnapsObjectsToGrid() override { return Unasked("toolbar", "SnapsObjectsToGrid"); }
    bool UnidentifiedAC() override { return Unasked("toolbar", "UnidentifiedAC"); }
    bool UnidentifiedAD() override { return Unasked("toolbar", "UnidentifiedAD"); }
    void SetUnidentifiedB0(float) override { Unasked("toolbar", "SetUnidentifiedB0"); }
    bool UnidentifiedB0(float *) override { return Unasked("toolbar", "UnidentifiedB0"); }
    void SelectBuyTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectBuyTool"); }
    void PlaceObject(uint32_t) override { Unasked("toolbar", "PlaceObject"); }
    void SetSeasonView(int32_t) override { Unasked("toolbar", "SetSeasonView"); }
    int32_t Unidentified68() override { return Unasked("toolbar", "Unidentified68"); }
    int32_t Zoom() override { return Unasked("toolbar", "Zoom"); }
    void SetZoom(int32_t) override { Unasked("toolbar", "SetZoom"); }
    void StepZoom(int32_t) override { Unasked("toolbar", "StepZoom"); }
    void SwitchDayAndNight() override { Unasked("toolbar", "SwitchDayAndNight"); }
    void SetBuildMode(bool) override { Unasked("toolbar", "SetBuildMode"); }
    bool IsBuildMode() override { return Unasked("toolbar", "IsBuildMode"); }
    void SetCeilingMode(bool) override { Unasked("toolbar", "SetCeilingMode"); }
    bool IsCeilingMode() override { return Unasked("toolbar", "IsCeilingMode"); }
    bool IsUnidentified129Clear() override { return Unasked("toolbar", "IsUnidentified129Clear"); }
    void SelectTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectTool"); }
    uint32_t PickLotPoint(int32_t, int32_t, int32_t *) override { return Unasked("toolbar", "PickLotPoint"); }
    void StartTools(cIGZUnknown *) override { Unasked("toolbar", "StartTools"); }
    void RegisterCameraTools() override { Unasked("toolbar", "RegisterCameraTools"); }
    void UnregisterCameraTools() override { Unasked("toolbar", "UnregisterCameraTools"); }
    cIGZUnknown *GetSceneGraphWindowUnchecked() override { return Unasked("toolbar", "GetSceneGraphWindowUnchecked"); }
    uint32_t RunPaused(void *, bool, uint32_t) override { return Unasked("toolbar", "RunPaused"); }
    uint32_t ShowDialog(const cIGZString *, const cIGZString *, uint32_t, uint32_t, cIGZBuffer *) override
    {
        return Unasked("toolbar", "ShowDialog");
    }
    cITSUIPauseIndicator *GetPauseIndicator() override { return Unasked("toolbar", "GetPauseIndicator"); }
    cITSWinAnimationRecorder *GetAnimationRecorder() override { return Unasked("toolbar", "GetAnimationRecorder"); }
    cIGZUnknown *UnidentifiedD8() override { return Unasked("toolbar", "UnidentifiedD8"); }
    void SetUnidentifiedD8(cIGZUnknown *) override { Unasked("toolbar", "SetUnidentifiedD8"); }
    bool ControlsPets() override { return Unasked("toolbar", "ControlsPets"); }
    cIGZUnknown *GetNeighborhoodPanel() override { return Unasked("toolbar", "GetNeighborhoodPanel"); }
    void SetNeighborhoodPanel(cIGZUnknown *) override { Unasked("toolbar", "SetNeighborhoodPanel"); }
    bool ShowsXRayCursor() override { return Unasked("toolbar", "ShowsXRayCursor"); }
    bool IsRunningDialog() override { return Unasked("toolbar", "IsRunningDialog"); }
    bool IsLotTerrainEditEnabled() override { return Unasked("toolbar", "IsLotTerrainEditEnabled"); }
    void OnWindowSized(bool) override { Unasked("toolbar", "OnWindowSized"); }

private:
    static constexpr uint32_t kToolbarService = 0xe92db716;

    int32_t mLevel = 0;
    WallView mView = WallView::kUp;
};

// ---- the globals ----

// The configuration change manager's render strategy. The game's draws only what changed and is told when the light did;
// this program's viewer draws the whole frame with the default strategy, so it has nothing to do.
class RenderStrategy final : public ifaces::cITSDisplayListRenderStrategy {
public:
    void Invalidate() override {}
    void vf5_cITSDisplayListRenderStrategy() override {} // Clear: a frame starts

    // One object for the whole run, so neither counts.
    void vf1_cITSDisplayListRenderStrategy() override {} // AddRef
    uint32_t Release() override { return 1; }

    void Register(void *) override { Unasked("render strategy", "Register"); }
    void Unregister(void *) override { Unasked("render strategy", "Unregister"); }
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cITSDisplayListRenderStrategy() override { Unasked("render strategy", "slot " #slot); }
    LOT_UNASKED(0)
    LOT_UNASKED(3)
    LOT_UNASKED(4)
    LOT_UNASKED(7)
    LOT_UNASKED(8)
#undef LOT_UNASKED
};

// No configuration to change: one frame is drawn, by lot_geometry itself.
class ConfigurationChangeManager final : public ifaces::cITSConfigurationChangeManager {
public:
    void SetViewer(void *) override {}
    void *UnidentifiedSlot20() override { return &mRenderStrategy; }

    void vf1_cITSConfigurationChangeManager() override {} // the globals' reference counts it up and down
    void vf2_cITSConfigurationChangeManager() override {}
    void Init() override { Unasked("configuration change", "Init"); }
    void Shutdown() override { Unasked("configuration change", "Shutdown"); }
    void *GetConfigurationManager() override { return Unasked("configuration change", "GetConfigurationManager"); }
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cITSConfigurationChangeManager() override { Unasked("configuration change", "slot " #slot); }
    LOT_UNASKED(0)
    LOT_UNASKED(3)
    LOT_UNASKED(4)
    LOT_UNASKED(5)
    LOT_UNASKED(6)
    LOT_UNASKED(7)
    LOT_UNASKED(8)
    LOT_UNASKED(9)
    LOT_UNASKED(10)
    LOT_UNASKED(11)
    LOT_UNASKED(12)
    LOT_UNASKED(13)
    LOT_UNASKED(14)
    LOT_UNASKED(18)
#undef LOT_UNASKED

private:
    RenderStrategy mRenderStrategy;
};

// The game as it is while a lot is open and no neighbourhood or family object exists.
class GameStateController : public ifaces::cITSGameStateController {
public:
    void SetLotInfo(void *lotInfo) { mLotInfo = lotInfo; }

    uint32_t GetModeId() override { return kLotMode; }
    void *GetNeighborhoodSubInfo() override { return mLotInfo; }
    ifaces::cITSNeighborhoodInfo *GetNeighborhoodInfo() override { return nullptr; }
    ifaces::cITSNeighborhoodInfo *GetSeasonController() override { return nullptr; }
    ifaces::cITSNeighborhoodInfo *GetSecondaryNeighborhoodInfo() override { return nullptr; }
    bool IsBuildModeOnly() override { return false; }

    void vf1_cITSGameStateController() override {} // the globals' reference counts it up and down
    void vf2_cITSGameStateController() override {}
    void Init() override { Unasked("game state", "Init"); }
    void Shutdown() override { Unasked("game state", "Shutdown"); }
    ifaces::cITSFamily *GetActiveFamily() override { return Unasked("game state", "GetActiveFamily"); }
    ifaces::cITSFamily *GetCurrentFamily() override { return Unasked("game state", "GetCurrentFamily"); }
    uint8_t IsNeedDecayPaused() override { return Unasked("game state", "IsNeedDecayPaused"); }
    bool ShouldDeferLoadStep() override { return Unasked("game state", "ShouldDeferLoadStep"); }
    bool IsLotFlagsLocked() override { return Unasked("game state", "IsLotFlagsLocked"); }
    int32_t GetTransitionFamilyLotId() override { return Unasked("game state", "GetTransitionFamilyLotId"); }
    void GetLotTransitionInfo(void *) override { Unasked("game state", "GetLotTransitionInfo"); }
    void SetLotTransitionInfo(void *) override { Unasked("game state", "SetLotTransitionInfo"); }
    ifaces::cITSPersistContext *GetPersistContext(uint32_t) override { return Unasked("game state", "GetPersistContext"); }
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cITSGameStateController() override { Unasked("game state", "slot " #slot); }
    LOT_UNASKED(0)
    LOT_UNASKED(8)
    ifaces::cITSLotInfo *GetCurrentLotInfo() override { return Unasked("game state", "GetCurrentLotInfo"); }
    uint32_t GetCurrentLotGroupId() override { return Unasked("game state", "GetCurrentLotGroupId"); }
    LOT_UNASKED(12)
    LOT_UNASKED(13)
    LOT_UNASKED(15)
    LOT_UNASKED(18)
    LOT_UNASKED(20)
    LOT_UNASKED(23)
    LOT_UNASKED(24)
    LOT_UNASKED(25)
    LOT_UNASKED(30)
    LOT_UNASKED(31)
    LOT_UNASKED(32)
    LOT_UNASKED(33)
#undef LOT_UNASKED

private:
    static constexpr uint32_t kLotMode = 0x0bea28c2;

    void *mLotInfo = nullptr;
};

// The game's globals holding this program's catalogue, configuration, game state, neighbourhood and objects. The
// game's Init also makes the simulation's managers, which a lot's geometry does not ask for.
class LotGlobals final : public cTSGlobals {
public:
    LotGlobals(cITSCatalog *catalog, ConfigurationChangeManager *configuration, GameStateController *state,
               Neighborhood *neighborhood, ObjectTable *objects, Simulator *simulator)
    {
        mCatalog.Assign(catalog);
        mConfigurationChangeManager.Assign(configuration);
        mGameStateController.Assign(state);
        mNeighborhood.Assign(neighborhood);
        mObjectTable.Assign(objects);
        mSimulator.Assign(simulator);
    }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
};

} // namespace lotstandins
