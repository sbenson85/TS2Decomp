#pragma once
// nTSSG::cAwningDataExtension: the extension the awning manager puts on the node of a tile's awning, remembering the
// tile and the node (lane 261207c, WL-B1b).
//
// The game's object (0x34 bytes) is cExtension's part (sg/cExtension.h), then cIAwningDataExtension at +0x18, the tile
// at +0x1c, the node at +0x28, the vtordisp and the virtual base cIExtension (+0x30). Nothing but the manager
// builds one (inlined in 0x333920), so the bodies are hooked at their RVAs for the objects the game builds; ours are our
// compiler's.
#include "sg/cExtension.h"
#include "world/WorldIterators.h"

#include <cstdint>

namespace nTSSG {

// A tile as the awning code keeps one: x, y, level. A new one is (-1, -1, 0).
using AwningCell = worlditer::TileCoord;

class cIAwningDataExtension : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf05242bc;

    virtual nGZSceneGraph::cIExtension *AsExtension() = 0;                             // 3
    virtual nGZSceneGraph::cIObjectGraphNode *GetData(AwningCell *tile) = 0;           // 4: the node, uncounted
    virtual void SetData(const AwningCell &tile, nGZSceneGraph::cIObjectGraphNode *node) = 0; // 5
};

#pragma warning(push)
#pragma warning(disable : 4250) // cExtension's bodies override cIExtension's slots through the virtual base
class cAwningDataExtension : public nGZSceneGraph::cExtension, public cIAwningDataExtension {
public:
    cAwningDataExtension() = default;
    cAwningDataExtension(const cAwningDataExtension &) = delete;
    cAwningDataExtension &operator=(const cAwningDataExtension &) = delete;
    ~cAwningDataExtension() override = default; // deleting 0x3338b0: cExtension's part only

    bool QueryInterface(uint32_t iid, void **out) override; // 0x3349f0 (the referent face)
    uint32_t AddRef() override;
    uint32_t Release() override;

    // ---- cIAwningDataExtension (+0x18) ----
    nGZSceneGraph::cIExtension *AsExtension() override;                                  // folded 0x2a56a0
    nGZSceneGraph::cIObjectGraphNode *GetData(AwningCell *tile) override;                // 0x334380
    void SetData(const AwningCell &tile, nGZSceneGraph::cIObjectGraphNode *node) override; // 0x334c10

    // ---- cIExtension ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: no copy (folded 0x6c6b0)
    bool IsKindOf(uint32_t iid) override;         // 23: 0x335077
    bool IsPersistent() override;                 // 24: not written with the node (folded 0x147480)
    const char *GetTypeName() override;           // 25: 0x3342e2

    AwningCell mTile{-1, -1, 0};                                 // +0x1c
    nGZSceneGraph::cIObjectGraphNode *mNode = nullptr;           // +0x28 uncounted
};
#pragma warning(pop)

// Hook entry points (src/hook/tables/cAwningDataExtension.cpp): each takes the `this` the game's vtables deliver.
struct cAwningDataExtensionAdapters {
    static void *__fastcall DeletingDestruct(cAwningDataExtension *self, void *, uint32_t flags); // 0x3338b0
    static bool __fastcall QueryInterface(void *referent, void *, uint32_t iid, void **out);      // 0x3349f0
    static nGZSceneGraph::cIObjectGraphNode *__fastcall GetData(cIAwningDataExtension *face, void *,
                                                                AwningCell *tile);                // 0x334380
    static void __fastcall SetData(cIAwningDataExtension *face, void *, const AwningCell *tile,
                                   nGZSceneGraph::cIObjectGraphNode *node);                       // 0x334c10
    static bool __fastcall IsKindOf(void *base, void *, uint32_t iid);                            // 0x335077
    static const char *__fastcall GetTypeName(void *base, void *);                                // 0x3342e2
};

} // namespace nTSSG
