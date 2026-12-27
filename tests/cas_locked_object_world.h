#pragma once
// The world a locked object is worked out in (cas_locked_object_build.cpp, cas_locked_object_manager.cpp): the shape of a worn
// mesh and that of its mask, the overlay entries that name them, a part with vertices to hang on, and the packages the result
// is looked for and saved in. Built twice from one seed over the part-mesh tests' world (cas_part_mesh_world.h), which gives
// the shape's bindings and the material manager.
//
// The geometry is in real cGeometryDataContainers. Points lie on a small lattice, exactly or a little off it (around the two
// distances the code compares with), so that points of the mesh, of its mask and of the part often meet, and several are as
// far away as each other. Everything a fake is asked is logged (partmesh::gLog).
// fakes: cIShape, cIGeometryNode, cIGZPersistResourceManager, cITSPersistSystem, cITSPersistDBSegment, cIGZPersistDBSegment,
// fakes: cITSMeshOverlayEntry, cIGZCOM
#include "cas_locked_object_fixture.h"
#include "cas_part_mesh_world.h"

#include "cas/cTSCASLockedObjectManager.h"
#include "cas/cTSSkinMaterialOverride.h"

#include <deque>
#include <initializer_list>
#include <random>
#include <vector>

namespace lockedfx {

using nGZSceneGraph::cIGeometryDataContainer;
using nTSCASCore::cTSCASLockedObjectData;
using nTSCASCore::MeshOverlayVector;
using nTSCASCore::PartMeshEntry;
using nTSCASCore::PartPoint;
using partmesh::Fake;
using partmesh::Key;
using partmesh::Rng;

struct MeshLevel : Fake {
    cIGeometryDataContainer *container = nullptr; // null: the level has none
    cIGeometryDataContainer *byKey = nullptr;     // another one, what the resource manager has for that one's key (or null)
};
struct MeshShape : Fake {
    Key key = {};
    uint32_t partCount = 1;
    bool hasLevel[2] = {true, true};
    MeshLevel levels[2];
};

struct Overlay : Fake {
    uint32_t subtype = 0, coatColor = 0, category = 0; // the category's upper half is not part of it
    Key family = {}, shape = {}, mask = {};
    std::deque<nTSCASCore::cTSSkinMaterialOverride> overrides;
};

// A package: the persist system's face of it, and the database's.
struct Package : Fake {
    Fake segment;
    bool isWritable = true;
};

struct LockedWorld : partmesh::World {
    difftest::Context &ctx;
    const int side;
    MeshShape worn, mask;
    std::deque<Overlay> overlays;
    Fake com;
    Package saved, cache;    // one that has the key's type already, and the accessory cache
    bool findsPackage, opensCache;
    bool isCacheOpen = false;
    const char *cachePath;
    std::vector<cTSCASLockedObjectData *> made; // by the class factory and by loading, in order

    LockedWorld(difftest::Context &ctx, int side, uint32_t seed);
    ~LockedWorld();

    MeshOverlayVector Worn(Rng &rng); // what is worn: often some of the overlays, with nulls among them
    uint32_t NumberOf(const void *data) const; // 1 for the first made, 0 for null
    void LogAll() const;                       // the calls so far and the references left on every fake, as events
};

// Makes a world the one the services lead to.
struct EnterLocked {
    explicit EnterLocked(LockedWorld &world);
    ~EnterLocked();

private:
    partmesh::Enter mEnter;
    LockedWorld *mPrevious;
};

// Stands for the class factory's and the application options' getters, on both sides.
struct Services {
    Services();

private:
    shape::StandIn mCom, mOptionText;
};

PartPoint SomePoint(Rng &rng);
void FillPart(PartMeshEntry &part, Rng &rng);
// The Sim, at a level its shapes mostly have.
nTSCASCore::LockedObjectKey SomeKey(Rng &rng);

} // namespace lockedfx
