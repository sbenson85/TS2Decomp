#pragma once
// nTSSG::cNHoodFloraGeometryNode (lane 261216h, neighbourhood): the geometry node that merges neighbourhood flora
// occupants into spatially bucketed vertex and index buffers. Standalone shape:
//
//   class cNHoodFloraGeometryNode : public virtual cINHoodFloraGeometryNode, public cBaseGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h; node vtable 0xdb9bc4, 56 slots: 51-55 cBaseGeometryNode's)
//   +0x12c cBaseGeometryNode's bounds by name (sg/cBaseGeometryNode.h)
//   +0x134 the groups (map<string, cGroup>), +0x13c the names (multimap<const void *, string>)
//   +0x144 an unidentified counted reference (zeroed in ctor, released in dtor; unused elsewhere)
//   +0x148 the vtordisp, +0x14c the virtual base cINHoodFloraGeometryNode (vtable 0xdb9d28, 7 slots)
//   +0x150 the vtordisp, +0x154 the virtual base cISGResource (vtable 0xdb9d48, 25 slots)
//
// MSVC gives that layout from the declaration: the virtual bases in the order a depth-first walk meets them (this
// class's own first, so it sits below cGeometryNode's cISGResource), both with vtordisps (the class overrides
// QueryInterface and has a user constructor); the vbtable (0xdb9dac) lists cISGResource first (cGeometryNode's vbptr
// at +0x30 is reused). The class is final in the game: its COM factory 0x34d030 is the constructor's only caller and
// the deleting destructor 0x34b7f0 the destructor's only one.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

class cITSNHoodFloraOccupant;

namespace nGZSceneGraph {
class cIGeometryDataContainer;
class cIShape;
} // namespace nGZSceneGraph

namespace nTSSG {

using nGZCompGeom::BoundBox;

// nTSSG::cINHoodFloraGeometryNode (interface id 0x4ef8f0b9; slot names ours).
class cINHoodFloraGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4ef8f0b9;
    // 3 (0x34c3b1 / 0x34c3c0, ret 8): loads the flora occupant's model (with seasonal variant when `useSeason` is set),
    // builds its pieces transformed by the occupant's position and Z rotation, and files them by spatial sector; true on success.
    virtual bool AddSource(cITSNHoodFloraOccupant *source, bool useSeason) = 0;
    // 4 (0x34d36f / 0x34d380, ret 4): removes every piece filed by `source` (erasing empty groups) and its name entries.
    virtual void RemoveSource(cITSNHoodFloraOccupant *source) = 0;
    // 5 (0x34cd53 / 0x34cd60, ret 0): clears all groups and name entries.
    virtual void Clear() = 0;
    // 6 (0x34d684 / 0x34d690, ret 8): appends each subset name filed by `source` (full name and material prefix before
    // "_sub[") to `out`; returns whether `out` is non-empty.
    virtual bool ListSubsetNames(cITSNHoodFloraOccupant *source, GeometrySubsetNames *out) = 0;
};

// The three strings and spatial-sector key a flora piece is filed under (0x6c bytes, a local of BuildPieces 0x34bcd0).
struct cFloraPieceNames {
    static constexpr const char *kSubFormat = "%s_sub[%s]_sX%d_sY%d_id0x%X"; // image 0x1004440
    static constexpr uint32_t kSplitIndexThreshold = 1500;                   // 0x5dc: pieces above this get a random id

    cRZString mGroup;        // +0x00
    cRZString mShape;        // +0x20
    cRZString mName;         // +0x40
    int32_t mSectorX = -1;   // +0x60
    int32_t mSectorY = -1;   // +0x64
    uint32_t mId = 0;        // +0x68

    void SetShape(const char *text); // 0x332710 (cMergedPieceNames::SetShape)
    void SetGroup(const char *text); // mGroup.FromChar(text)
    // 0x34d660 (thiscall, ret 8): stores mSectorX, mSectorY, then calls Compose.
    void SetSector(int32_t sectorX, int32_t sectorY);
    // 0x34cee0 (thiscall, ret 0): mName.Sprintf(kSubFormat, mShape.mString.c_str(), mGroup.ToChar(), mSectorX, mSectorY, mId).
    void Compose();
    // 0x34cf20 (stdcall, ret 0x14): computes 256-unit sector from occupant position, sets shape/group, assigns random id
    // when indexCount > 1500, and calls SetSector. Kept noinline so BuildPieces' test can stand it in.
    __declspec(noinline) static void __stdcall Set(cITSNHoodFloraOccupant *source, const char *shape, const char *group,
                                                   uint32_t indexCount, cFloraPieceNames *names);
};
static_assert(sizeof(cFloraPieceNames) == 0x6c, "cFloraPieceNames size");

class cNHoodFloraGeometryNode : public virtual cINHoodFloraGeometryNode, public cBaseGeometryNode {
public:
    // nTSSG::cNHoodFloraGeometryNode::cFloraOccPiece (RTTI 0x10a1070, vtable 0xdb9ba8, 0x94 bytes): one group of a flora
    // occupant's geometry, held counted by its group. Its deleting destructor 0x34b6f0 is folded with
    // cMergedGeometryNode::cPiece (never hooked; implemented natively here).
    class cFloraOccPiece : public cRZUnknown {
    public:
        static constexpr uint32_t kVTable = 0xdb9ba8;
        static constexpr size_t kSize = 0x94;

        cFloraOccPiece();
        ~cFloraOccPiece() override;

        LotGeometryVectors mBuffers;    // +0x08
        std::vector<uint16_t> mIndices; // +0x6c
        BoundBox mBox;                  // +0x78 (initialized empty: FLT_MAX mins, -FLT_MAX maxes)
        nGZSceneGraph::cGeometryNodeRef<cITSNHoodFloraOccupant> mSource; // +0x90 the flora occupant, counted

        uint32_t VertexCount() const { return uint32_t(mBuffers.mPositions.size()); }
    };

    // A spatial/material group (0x30 bytes, value of the +0x134 map).
    struct cGroup {
        BoundBox mBox{};                                                      // +0x00
        bool mDirty = false;                                                  // +0x18
        uint32_t mVertexCount = 0;                                            // +0x1c
        uint32_t mIndexCount = 0;                                             // +0x20
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x24
        std::map<const void *, nGZSceneGraph::cGeometryNodeRef<cFloraOccPiece>> mSources; // +0x28 (nodes 0x18)
    };

    static constexpr size_t kSize = 0x158;
    static constexpr uint32_t kTypeId = 0x4ef8f0c0; // COM class id and persist type-info id
    static constexpr uint32_t kVersion = 1;

    // 0x34b210 (thiscall, ret 4: most-derived flag). User-provided so MSVC emits vtordisps for both virtual bases.
    cNHoodFloraGeometryNode();
    // 0x34b4e0: releases mUnidentified144, clears mNames, mGroups, then ~cBaseGeometryNode.
    ~cNHoodFloraGeometryNode() override;

    // 0x34d030 (cdecl; COM director factory): returns a new node's cINHoodFloraGeometryNode face, uncounted.
    static cINHoodFloraGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x34d2e0: null out -> false; kIid -> +0x14c face counted through it; else cGeometryNode::QueryInterface.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIGeometryNode ----
    // 34 (0x34c9a0): updates dirty groups, clears built state, builds elements (PassGroups) and device buffers
    // (MakeDeviceBuffers when non-empty), notifies and asks listeners.
    void Rebuild() override;

    // ---- persist face (+8 and +0x154) ----
    // 3 (Read): folded shared body 0x2ef8a0 (never hooked): reads and drops type info, then cGeometryNode::Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                 // 4 (0x34dd60): {"cNHoodFloraGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x34de50): writes type info, then cGeometryNode::Write

    // ---- cINHoodFloraGeometryNode (+0x14c) ----
    bool AddSource(cITSNHoodFloraOccupant *source, bool useSeason) override; // 3 (0x34c3b1 / 0x34c3c0)
    void RemoveSource(cITSNHoodFloraOccupant *source) override;              // 4 (0x34d36f / 0x34d380) eax-ignored: leftover from map::erase
    void Clear() override;                                                   // 5 (0x34cd53 / 0x34cd60)
    bool ListSubsetNames(cITSNHoodFloraOccupant *source, GeometrySubsetNames *out) override; // 6 (0x34d684 / 0x34d690)

    // ---- helpers (thiscall, no slots) ----
    void UpdateBounds();                                                    // 0x34cdb0
    void UpdateGroup(cGroup *group);                                        // 0x34cdf0 (ret 4; `this` unused)
    void PassGroups(uint32_t *vertexTotal, uint32_t *indexTotal);           // 0x34c860 eax-ignored: leftover from bounding box vector
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal);      // 0x34cb30
    void FillVertices(cGroup *group, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i); // 0x34d190
    void FillIndices(cGroup *group, uint16_t *indices, uint32_t i);         // 0x34d0c0

    // 0x34b820 (ret 0xc): files `piece` in mGroups[name] (marking mDirty = true) under `key` (counted) and appends
    // {key, name} to mNames. Kept noinline so BuildPieces' test can stand it in.
    __declspec(noinline) void AddPiece(cITSNHoodFloraOccupant *key, cFloraOccPiece *piece, const char *name);
    // 0x34bcd0 (ret 0x10): fills LotGeometryBuffers, creates one cFloraOccPiece per container group, computes bounds
    // and spatial-sector name, and files via AddPiece. Kept noinline so AddSource's test can stand it in.
    __declspec(noinline) void BuildPieces(cITSNHoodFloraOccupant *source, nGZSceneGraph::cIShape *shape,
                                          nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix);

    std::map<std::string, cGroup, cGeometryNameLess> mGroups;           // +0x134 (nodes 0x58)
    std::multimap<const void *, std::string> mNames;                    // +0x13c (nodes 0x2c)
    // UNKNOWN: +0x144 is zeroed in ctor 0x34b210 and released via slot 2 in dtor 0x34b4e0; none of the other checked
    // methods (0x34d030, 0x34b7f0, 0x34d2e0, 0x34dd60, 0x34de50, 0x34c9a0, 0x34cdb0, 0x34cdf0, 0x34c860, 0x34cb30,
    // 0x34d190, 0x34d0c0, 0x34c3c0, 0x34d380, 0x34cd60, 0x34d690, 0x34bcd0, 0x34b820) read or write it.
    nGZSceneGraph::cGeometryNodeRef<cIGZUnknown> mUnidentified144;      // +0x144
};

using cNHoodFloraOccPiece = cNHoodFloraGeometryNode::cFloraOccPiece;
using cNHoodFloraGroup = cNHoodFloraGeometryNode::cGroup;
static_assert(sizeof(cNHoodFloraOccPiece) == 0x94, "cNHoodFloraOccPiece size");
static_assert(sizeof(cNHoodFloraGroup) == 0x30, "cNHoodFloraGroup size");

// The RVA hooks' entry points (src/hook/tables/cNHoodFloraGeometryNode.cpp).
struct cNHoodFloraGeometryNodeAdapters {
    using Self = cNHoodFloraGeometryNode;
    static constexpr int kPersistOffset = 0x08;
    static constexpr int kFloraFaceOffset = 0x14c;

    static Self *FromPersist(void *face)
    {
        return static_cast<Self *>(
            reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - kPersistOffset));
    }
    static Self *FromFace(void *face)
    {
        return static_cast<Self *>(
            reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - kFloraFaceOffset));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);                // 0x34b210
    static void __fastcall Destruct(Self *self, void *);                                        // 0x34b4e0
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);               // 0x34b7f0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);        // 0x34d2e0
    static void __fastcall Rebuild(Self *self, void *);                                         // 0x34c9a0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x34dd60
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);        // 0x34de50
    static bool __fastcall AddSource(void *face, void *, cITSNHoodFloraOccupant *source,
                                     uint32_t useSeason);                                       // 0x34c3c0
    static void __fastcall RemoveSource(void *face, void *, cITSNHoodFloraOccupant *source);    // 0x34d380 eax-ignored: leftover from map::erase
    static void __fastcall Clear(void *face, void *);                                           // 0x34cd60
    static bool __fastcall ListSubsetNames(void *face, void *, cITSNHoodFloraOccupant *source,
                                           GeometrySubsetNames *out);                           // 0x34d690
    static void __fastcall UpdateBounds(Self *self, void *);                                    // 0x34cdb0
    static void __fastcall UpdateGroup(Self *self, void *, cNHoodFloraGroup *group);            // 0x34cdf0
    static void __fastcall PassGroups(Self *self, void *, uint32_t *vertexTotal,
                                      uint32_t *indexTotal);                                    // 0x34c860 eax-ignored: leftover from bounding box vector
    static void __fastcall MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal,
                                             uint32_t indexTotal);                              // 0x34cb30
    static void __fastcall FillVertices(Self *self, void *, cNHoodFloraGroup *group, uint8_t *lock,
                                        nGZGraphic4::cIVertexFormat *format, uint32_t i);       // 0x34d190
    static void __fastcall FillIndices(Self *self, void *, cNHoodFloraGroup *group, uint16_t *indices,
                                       uint32_t i);                                             // 0x34d0c0
    static void __fastcall AddPiece(Self *self, void *, cITSNHoodFloraOccupant *key, cNHoodFloraOccPiece *piece,
                                    const char *name);                                          // 0x34b820
    static void __fastcall BuildPieces(Self *self, void *, cITSNHoodFloraOccupant *source,
                                       nGZSceneGraph::cIShape *shape,
                                       nGZSceneGraph::cIGeometryDataContainer *container,
                                       const float *matrix);                                    // 0x34bcd0
    static void __fastcall SetSector(cFloraPieceNames *names, void *, int32_t sectorX, int32_t sectorY); // 0x34d660
    static void __fastcall Compose(cFloraPieceNames *names, void *);                            // 0x34cee0
};

} // namespace nTSSG

#pragma warning(pop)
