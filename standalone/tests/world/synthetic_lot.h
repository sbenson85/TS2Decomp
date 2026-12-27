#pragma once
// A lot's world with nothing behind it: our world database, partitions, terrain, roofs and the services they ask for,
// started as lot_world_load.h starts them, but with no persist system, no package and no catalogue script. The lot is
// what the suites build through the world's own interfaces, and the few products it is built of are made here.
#include "lot_world_load.h"

#include "gz/cGZPersistResourceManager.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cStringPool.h"

#include <cstdint>
#include <string>
#include <utility>

namespace golden {

using nTSWorld::WorldTile;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

inline constexpr uint32_t kWallProduct = 0x100, kArchProduct = 0x101;
inline constexpr uint32_t kFenceProduct = 0x12d; // the id the partitions file a fence by (cPartitionManager.cpp)
inline constexpr int8_t kWholeTile = 0x0f; // all four quarters

// The scene-graph system, asked only for the string pool a resource's name is interned in.
class SceneGraph final : public nGZSceneGraph::cISceneGraphSystem {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    nGZSceneGraph::cSceneNodeRange GetSceneNodes() override { lotworld::Unexpected("GetSceneNodes"); }
    nGZSceneGraph::cISceneGraphFactory *GetFactory() override { lotworld::Unexpected("GetFactory"); }
    nGZSceneGraph::cMaterialManager *GetMaterialManager() override { lotworld::Unexpected("GetMaterialManager"); }
    nGZSceneGraph::cTextureManager *GetTextureManager() override { lotworld::Unexpected("GetTextureManager"); }
    nGZSceneGraph::cIRenderGroupManager *GetRenderGroups() override { lotworld::Unexpected("GetRenderGroups"); }
    nGZSceneGraph::cStringPool *GetStringPool() override { return nGZSceneGraph::cStringPool::Instance(); }
    nGZSceneGraph::cIDisplayList *GetDisplayList() override { lotworld::Unexpected("GetDisplayList"); }
    nGZCommandParser::cIFileParser *GetFileParser() override { lotworld::Unexpected("GetFileParser"); }
    nGZSceneGraph::cIMaterialParser *GetMaterialParser() override { lotworld::Unexpected("GetMaterialParser"); }
    nGZSceneGraph::cILODLevelsStore *GetLODLevels() override { lotworld::Unexpected("GetLODLevels"); }
};

// The lot's framework, with the two services a scene-graph resource asks for when it is read or written: a resource
// manager without a single segment, and the scene graph's string pool.
class Framework final : public lotworld::Framework {
public:
    explicit Framework(const lotworld::ClassMaker &makeClass) : lotworld::Framework(makeClass) { mResources.AddRef(); }

    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (serviceId == cGZPersistResourceManager::kServiceId) return mResources.QueryInterface(iid, ppv);
        if (serviceId != nGZSceneGraph::cSceneGraphSystem::kServiceId)
            return lotworld::Framework::GetSystemService(serviceId, iid, ppv);
        if (iid != SceneGraph::kIid) return false;
        *ppv = static_cast<nGZSceneGraph::cISceneGraphSystem *>(&mSceneGraph);
        return true;
    }

private:
    cGZPersistResourceManager mResources;
    SceneGraph mSceneGraph;
};

// The products the lots are built of: a wall, an open arch (which lets light and people through, so that it divides
// rooms of kinds 1 and 2 but not of kind 0), a fence, a wall pattern and two floor patterns.
class Catalogue final : public lotcatalog::ScriptCatalog {
public:
    Catalogue()
    {
        mWall.mKey = kWallProduct;
        mArch.mKey = kArchProduct;
        mArch.mRules.blocksLight = mArch.mRules.blocksLocomotion = false;
        mWall.mDefaultPattern = mArch.mDefaultPattern = "blank";
        mFence.mKey = kFenceProduct;
        DefinePattern(kWallPattern, "blank", "wall_blank");
        DefinePattern(kFloorPattern, "tiles", "floor_tiles")->mRouteCost = 0.5f;
        DefinePattern(kFloorPattern, "carpet", "floor_carpet")->mRouteCost = 2.0f;
    }

    void *FindWallPartByKey(uint32_t key) override
    {
        if (key == kFenceProduct) return static_cast<cIWallPartProduct *>(&mFence);
        lotcatalog::Wall *const wall = WallOf(key);
        return wall ? static_cast<cIWallPartProduct *>(wall) : nullptr;
    }
    void *FindWallByKey(uint32_t key) override
    {
        lotcatalog::Wall *const wall = WallOf(key);
        return wall ? static_cast<cIWallPatternDefault *>(wall) : nullptr;
    }
    void *FindFenceByKey(uint32_t key, bool orDefault) override
    {
        return key == kFenceProduct || orDefault ? static_cast<cIFenceFace *>(&mFence) : nullptr;
    }
    void *GetDefaultFence() override { return static_cast<cIFenceFace *>(&mFence); }

private:
    lotcatalog::Wall *WallOf(uint32_t key)
    {
        return key == kWallProduct ? &mWall : key == kArchProduct ? &mArch : nullptr;
    }

    lotcatalog::Wall mWall, mArch;
    lotcatalog::Fence mFence;
};

// The world and its services. What Start makes with `new` lives until the process ends, as in the game.
class SyntheticLot {
public:
    SyntheticLot(const lotworld::ClassMaker &makeClass, lotstandins::ObjectTable &objects)
        : mProducts(""), mFramework(makeClass), mNeighbourhood(&mNeighbourhoodInfo), mObjects(objects)
    {
        mFramework.Options().SetProducts(&mProducts);
    }

    Framework &GetFramework() { return mFramework; }
    nTSWorld::cWorldDB &World() { return *mWorld; }
    nTSWorld::cIPartitionManager &Partitions() { return *mWorld->GetPartitions(); }
    nTSWorld::cIWorldRoof &Roofs() { return *static_cast<nTSWorld::cIWorldRoof *>(mWorld->GetRoofs()); }
    lotstandins::LotGlobals &Globals() { return *mGlobals; }

    // The caller holds a FrameworkGlobals from before this until after Shutdown.
    bool Start()
    {
        auto *const settings = new cGZPropertyManagerString;
        if (!AddService(nGZEvent::cEventSystemService::Create()) || !AddService(cGZMessageServer2::Create()) ||
            !AddService(settings))
            return false;
        for (const char *name : {"enableLotImpostersInLot", "enableNeighborhoodOccupantsInLot"}) {
            const GZServiceString key(name);
            gz::AnyBoolean off(0);
            static_cast<cIGZPropertySetString *>(settings)->SetProperty(&key, &off);
        }
        mGlobals = new lotstandins::LotGlobals(&mCatalogue, &mConfiguration, &mGameState, &mNeighbourhood, &mObjects,
                                               &mSimulator);
        mWorld = lotworld::NewWorld();
        return AddService(static_cast<cITSGlobals *>(mGlobals)) && AddService(mWorld);
    }

    template <class Service> bool AddService(Service *object)
    {
        void *face = nullptr;
        if (!object->QueryInterface(cIGZSystemService::kIID, &face) || !face) return false;
        auto *const service = static_cast<cIGZSystemService *>(face);
        if (!mFramework.AddSystemService(service) || !service->Init()) return false;
        service->SetServiceRunning(true);
        return true;
    }

    bool Shutdown()
    {
        bool stopped = true;
        const std::vector<cIGZSystemService *> services = mFramework.Services();
        for (auto it = services.rbegin(); it != services.rend(); ++it) stopped = (*it)->Shutdown() && stopped;
        return stopped;
    }

    // ---- building ----

    // A row of one-tile walls from (x0, y0) to (x1, y1), along an axis or a diagonal. Whether every one was added.
    bool BuildWall(int x0, int y0, int x1, int y1, int level, uint32_t product = kWallProduct)
    {
        return ForEachSegment(x0, y0, x1, y1, level, [&](const WallSegment &segment) {
            const nTSWorld::WorldName blank{"blank"};
            return product == kFenceProduct ? Partitions().AddFence(product, &blank, &blank, &segment)
                                            : Partitions().AddWall(product, &blank, &blank, &segment);
        });
    }
    bool RemoveWall(int x0, int y0, int x1, int y1, int level)
    {
        return ForEachSegment(x0, y0, x1, y1, level,
                              [&](const WallSegment &segment) { return Partitions().RemoveWall(&segment); });
    }
    // The four walls round the tiles from (x0, y0) up to but without (x1, y1).
    bool BuildRoom(int x0, int y0, int x1, int y1, int level)
    {
        return BuildWall(x0, y0, x1, y0, level) && BuildWall(x1, y0, x1, y1, level) &&
               BuildWall(x0, y1, x1, y1, level) && BuildWall(x0, y0, x0, y1, level);
    }
    void LayFloor(int x0, int y0, int x1, int y1, int level, const char *pattern)
    {
        const nTSWorld::WorldName name{pattern};
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                const WorldTile tile{x, y, level, kWholeTile, {}};
                mWorld->SetFloorPattern(&name, &tile);
            }
    }

    int16_t RoomAt(int x, int y, int level, uint8_t quarter = 1, int kind = 0)
    {
        const TileQuadrant tile{x, y, level, quarter};
        return Partitions().GetRoomAtTile(&tile, kind, false);
    }

private:
    template <class Action> static bool ForEachSegment(int x0, int y0, int x1, int y1, int level, Action action)
    {
        const auto step = [](int from, int to) { return (to > from) - (to < from); };
        const int stepX = step(x0, x1), stepY = step(y0, y1);
        for (int x = x0, y = y0; x != x1 || y != y1; x += stepX, y += stepY) {
            const WallSegment segment{{float(x), float(y), level}, {float(x + stepX), float(y + stepY), level}};
            if (!action(segment)) return false;
        }
        return true;
    }

    lotstandins::Products mProducts;
    Framework mFramework;
    Catalogue mCatalogue;
    lotstandins::ConfigurationChangeManager mConfiguration;
    lotstandins::GameStateController mGameState;
    lotstandins::NeighborhoodInfo mNeighbourhoodInfo;
    lotstandins::Neighborhood mNeighbourhood;
    lotstandins::ObjectTable &mObjects;
    lotstandins::Simulator mSimulator;
    lotstandins::LotGlobals *mGlobals = nullptr;
    nTSWorld::cWorldDB *mWorld = nullptr;
};

} // namespace golden
