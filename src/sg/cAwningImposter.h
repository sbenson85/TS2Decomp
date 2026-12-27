#pragma once
// nTSSG::cAwningImposter (lane 261129m, scenegraph row LT2a2c): how the lot imposter places one awning tile's parts.
// cLotImposterManager::PlaceObjectImposters (0x364b60) builds one per awning tile on the stack and lets go of it after
// Place. The object is a single counted reference: the scene node the awning's shape-ref nodes are added to. The class
// name is ours; the original passes the reference's address as `this`.
// RVAs 1.18.0.187. Names are ours (tentative unless the status entry says otherwise).
//
// Standalone shape (docs/standalone-shape.md): PlaceObjectImposters is the only caller of Place, and Place the only
// caller of PlacePosts and LoadShapes, so all three are in effect through that caller (trapped at their RVAs).
#include <cstdint>

class cIGZUnknown;

namespace nTSWorld {
struct WorldTile;
struct WorldPair;
} // namespace nTSWorld

namespace nTSSG {

struct cAwningImposter {
    cIGZUnknown *mNode; // the scene node the parts go to (counted)

    // 0x401210 (__thiscall, ret 0xc): `node` made mNode (counted; the old one released). The awning's shape kind and
    // quarter turns from its catalog index (pair->second, 0x7f2b50); a kind 9 awning whose tile has edge points
    // (TileEdgeQuery 0x7f29a0 against the cached world) becomes kind 10. Its model and post model from LoadShapes; when
    // both load, one shape-ref node (class 0x65245517) with the model's first shape, at the tile's centre on the ground
    // turned about z, is added to mNode, and kinds 5, 8 and 9 get their posts (PlacePosts). True when the models
    // loaded.
    __declspec(noinline) bool Place(const nTSWorld::WorldTile *tile, const nTSWorld::WorldPair *pair, cIGZUnknown *node);
    // 0x400fe0 (__thiscall, ret 0xc; `pair` unused): a shape-ref node with the post model's first shape at each of the
    // tile's edge points (TileEdgeQuery, lifted to the ground), unturned, added to mNode.
    __declspec(noinline) void PlacePosts(const nTSWorld::WorldTile *tile, const nTSWorld::WorldPair *pair,
                                         cIGZUnknown *postModel);
    // 0x401590 (__cdecl): the catalog's awning for pair->first (slot 61); none, false. Its model name for *kind (slot 25)
    // and its post model name (slot 26), each with "LOD90" appended, looked up through the SG system's FindModel (slot
    // 23, as composition nodes 0x4512dd13) into *model and *postModel, the post model first; a null name is skipped.
    // True when both are set.
    static __declspec(noinline) bool __cdecl LoadShapes(const nTSWorld::WorldPair *pair, const int32_t *kind,
                                                        cIGZUnknown **model, cIGZUnknown **postModel);
};

static_assert(sizeof(cAwningImposter) == 4, "cAwningImposter layout");

} // namespace nTSSG
