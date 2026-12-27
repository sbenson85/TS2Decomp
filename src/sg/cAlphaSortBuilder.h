#pragma once
// nGZSceneGraph::cAlphaSortBuilder (lane 261127p, scenegraph SG-ALPHA): the geometry builder that reorders the triangles
// of named triangle-list groups so that transparent geometry draws back to front without a per-frame sort. It keeps a
// table of group names (case blind) to a word; Build takes each named group's triangles, works out for every pair which
// must draw first (each triangle classified against the other's plane), and writes the group's indices back in an order
// that honours as many of those constraints as it can, with the table's word as the group's word 0x10 (container
// slot 22). Class 0xac689a41 of the scene graph's COM director. Standalone shape (docs/standalone-shape.md), on our
// cGeometryBuilder (src/sg/cGeometryBuilder.h), as cOptimizedGeometryBuilder:
//
//   class cAlphaSortBuilder : public cGeometryBuilder, public virtual cIAlphaSortBuilder
//
//   +0x00 the behaviour template's vtable (0xe747c8: the deleting destructor 0xa91830)
//   +0x04 the vbptr, +0x08 the count, +0x0c cIGZPersistSerializable2 (vtable 0xe747d0), +0x10 the extra listener
//   +0x14 mValues         group name -> word (std::map, case-blind order; persisted)
//   +0x1c the vtordisp, +0x20 the virtual base cIGeometryBuilder (vtable 0xe747ec, 18 slots)
//   +0x24 the vtordisp, +0x28 the virtual base cIAlphaSortBuilder (vtable 0xe74838, 1 slot), vbptr at +0x2c
//
// The factory 0xa92550 (new 0x30, the constructor 0xa914f0) is the only hook: every other body is reached through the
// vtables our objects carry, or from Build (db/status/cAlphaSortBuilder.jsonl).
#include "gz/cGZLegacyGridMatrix.h"
#include "sg/cGeometryBuilder.h"
#include "sg/cGeometryIterators.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>

namespace nGZSceneGraph {

struct cGeometryGroupInfo;

// nGZSceneGraph::cIAlphaSortBuilder (interface id 0xac689a34).
class cIAlphaSortBuilder : public virtual cIGeometryBuilder {
public:
    static constexpr uint32_t kIid = 0xac689a34;
    // 0: the vtordisp thunk 0xa91850 to 0xa91860: the word for the groups called `name` (case blind), added or replaced.
    virtual void SetValue(const char *name, uint32_t value) = 0;
};

// C4250: intended, as cOptimizedGeometryBuilder's (cGeometryBuilder's bodies are the final overriders of the shared
// base).
#pragma warning(push)
#pragma warning(disable : 4250)
class cAlphaSortBuilder : public cGeometryBuilder, public virtual cIAlphaSortBuilder {
public:
    static constexpr uint32_t kClassId = 0xac689a41;
    static constexpr uint32_t kVersion = 1; // the type-info record's version (0xa93bb0)

    // The table's order: _stricmp of the names.
    struct NoCaseLess {
        bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
    };
    using ValueMap = std::map<std::string, uint32_t, NoCaseLess>;

    // The pair tables Build fills (Dependencies): line i, entry j of the "first" table holds 2 when Combine answers 2
    // for triangle i against triangle j; the "relation" table holds, at (j, i), Combine's answer the other way round.
    using PairMatrix = legacygrid::GridMatrix<int32_t>;

    // A triangle's three corners (36 bytes, as the original's vector of them).
    struct Triangle {
        cGeometryVector<3> v[3];
    };

    // What Classify answers: where a triangle's corners lie against another triangle's plane.
    enum Side : int32_t { kBehind = 0, kInFront = 1, kStraddles = 2, kOnPlane = 3 };

    // 0xa92550 (__cdecl): the COM director's factory for kClassId: a new builder (count 0), as its cIGeometryBuilder.
    static cIGZUnknown *__cdecl Create();

    cAlphaSortBuilder();                    // 0xa914f0
    cAlphaSortBuilder(const cAlphaSortBuilder &) = delete;
    cAlphaSortBuilder &operator=(const cAlphaSortBuilder &) = delete;
    ~cAlphaSortBuilder() override;          // 0xa91640 (deleting 0xa91830)

    // ---- the persist face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa92630 (thunk 0xa92618): kIid, else cGeometryBuilder's
    void Read(ifaces::cIGZPersistReader *reader) override;  // 0xa92680: its record, the base's, then the table
    cPersistTypeInfo GetTypeInfo() override;                // 0xa93bb0: {"cAlphaSortBuilder", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0xa93c40: its record, the base's, then the table

    // ---- cIGeometryBuilder ----
    void Build(cIGeometryDataContainer *container) override; // 16: the thunk 0xa925fd, the body 0xa935d0
    const char *GetName() override;                          // 17: 0xa918e8, "AlphaSortBuilder"

    // ---- cIAlphaSortBuilder ----
    void SetValue(const char *name, uint32_t value) override; // 0xa91860

    // 0xa925e0 (__cdecl): whether `id` is one of the three vertex numbers.
    static bool __cdecl IsSharedVertex(uint16_t id, const uint32_t *three);

    // 0xa93980 (ret 0x10): the corners of `points` (those whose vertex number is not one of `planeIds`) against the plane
    // of `plane`: kStraddles when some lie on each side, kBehind / kInFront when all that are off the plane lie on one
    // side, kOnPlane when none is off it.
    static Side __stdcall Classify(const Triangle *points, const Triangle *plane, const uint32_t *pointIds,
                                   const uint32_t *planeIds);

    // 0xa93b40 (ret 8): the drawing constraint two Classify answers give (`a` of the first triangle's corners against
    // the second's plane, `b` the reverse): 0 none, 1 or 2 an order, 3 both (a cycle).
    static int32_t __stdcall Combine(int32_t a, int32_t b);

    // 0xa92a30 (__thiscall on the matrix, ret 8): entries first .. first+count-1 removed from every line (the count
    // lowered by each), lines left empty removed. Answers true.
    static bool __fastcall EraseColumns(PairMatrix *matrix, void *, int32_t first, int32_t count);

    // 0xa91900 (__thiscall, this unused; ret 0x18): the group's triangles (its index list through the linkage's alias
    // list into the position vectors), then every pair classified both ways: where Combine answers 2 for one of the
    // pair against the other, 2 goes into `first` at (that one, the other) and Combine's answer the other way round
    // into `relation` at (the other, that one).
    static void __fastcall Dependencies(void *self, void *, const cGeometryGroupInfo *info,
                                        cGeometryRange<cGeometryVector<3>> *positions, cGeometryRange<uint16_t> *indices,
                                        cGeometryRange<uint16_t> *aliases, PairMatrix *first, PairMatrix *relation);

    // 0xa92b20 (ret 0x18, ecx unused): the triangles ordered by repeatedly taking the one with the fewest entries left
    // in its `first` line (ties broken by the fewest entries among the tied), each taken one removed from both tables
    // (its line and its column); the group's
    // indices rewritten in that order with `value` as its word (container slot 22).
    static void __stdcall SortGroup(cIGeometryDataContainer *container, const cGeometryGroupInfo *info,
                                    cGeometryRange<uint16_t> *indices, PairMatrix *first, PairMatrix *relation,
                                    uint32_t value);

    ValueMap mValues; // +0x14
};
#pragma warning(pop)

} // namespace nGZSceneGraph
