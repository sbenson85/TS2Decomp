#pragma once
// Shared by tests/ts_product_build_structures.cpp and tests/ts_product_build_parsers.cpp: the five build structure products
// (ts/cTSProductBuildStructures.h) as either side builds them, readable dumps of their members, and the object definitions a
// deck foundation looks its support objects up in. The ways of working are those of tests/ts_product_partition.h.
#include "ts_product_partition.h"

#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ts/cTSProductBuildStructures.h"

#include <cstdlib>

namespace buildfx {

using namespace prodfx;
using partfx::Code;
using partfx::DumpFaces;
using partfx::kUnknownIid;
using partfx::MembersAt;

// A type of its own, so that the functions below are the better match beside those partfx has for its products.
struct ProductClass : partfx::ProductClass {};

template <class T>
ProductClass Describe(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor,
                      const uint8_t *ourDestructor, uint32_t iid)
{
    // The four virtual bases end the object: cIGZUnknown's table, then a vtordisp word, a table and a virtual base table pointer each.
    constexpr size_t kLast = T::kSize - 8;
    return {{name,
             constructor,
             destructor,
             ourConstructor,
             ourDestructor,
             T::kSize,
             T::kPrimaryVTable,
             {{kUnknownIid, kLast - 0x20, T::kRootVTable, 0},
              {cITSProduct::kIid, kLast - 0x18, T::kProductVTable, 2},
              {cITSProduct32BitGUID::kIid, kLast - 0xc, T::kGuidVTable, 3},
              {iid, kLast, T::kOwnVTable, 4}}}};
}

inline const ProductClass kAwning = Describe<cTSProductAwning>("cTSProductAwning", 0xc240a4, 0xc241da, &AN_cTSProductAwning_Constructor,
                                                               &AN_cTSProductAwning_Destructor, cITSProductAwning::kIid);
inline const ProductClass kDeck =
    Describe<cTSProductDeckFoundation>("cTSProductDeckFoundation", 0xc22e99, 0xc22fee, &AN_cTSProductDeckFoundation_Constructor,
                                       &AN_cTSProductDeckFoundation_Destructor, cITSProductDeckFoundation::kIid);
inline const ProductClass kFireplace =
    Describe<cTSProductFireplace>("cTSProductFireplace", 0xc23c03, 0xc23d3b, &AN_cTSProductFireplace_Constructor,
                                  &AN_cTSProductFireplace_Destructor, cITSProductFireplace::kIid);
inline const ProductClass kStairs =
    Describe<cTSProductModularStairs>("cTSProductModularStairs", 0xc2379b, 0xc238a9, &AN_cTSProductModularStairs_Constructor,
                                      &AN_cTSProductModularStairs_Destructor, cITSProductModularStairs::kIid);
inline const ProductClass kRoof = Describe<cTSProductRoof>("cTSProductRoof", 0xc2473a, 0xc2485b, &AN_cTSProductRoof_Constructor,
                                                           &AN_cTSProductRoof_Destructor, cITSProductRoof::kIid);

// A new object of the class on junk memory, as the most derived, with no reference yet.
inline cTSProduct32BitGUID *Build(difftest::Context &ctx, const ProductClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProduct32BitGUID *>(memory);
}

// The object an interface QueryInterface answered belongs to.
inline cTSProduct32BitGUID *ObjectOf(const ProductClass &c, uint32_t iid, void *interfacePointer)
{
    for (const partfx::Face &face : c.faces) {
        if (face.iid == iid) return reinterpret_cast<cTSProduct32BitGUID *>(static_cast<uint8_t *>(interfacePointer) - face.offset);
    }
    return nullptr;
}

// ---- dumps ----

// The members after cTSProduct32BitGUID's as they lie in memory, whichever side built them.
struct AwningMembers {
    uint32_t awningId;
    cRZString names[12];
};
struct DeckMembers {
    uint32_t kind, deckFoundationId, wallStyleId;
    cRZString names[3];
    uint32_t guids[2], spacing, layout, variant;
};
struct FireplaceMembers {
    cRZString names[5];
};
struct StairsMembers {
    uint32_t guids[5];
};
struct RoofMembers {
    cRZString names[2];
    uint32_t slope; // the float's bits
};
constexpr size_t kOwnMembers = 0x108;
static_assert(offsetof(DeckMembers, guids) == 0x6c && sizeof(DeckMembers) == 0x80 && offsetof(RoofMembers, slope) == 0x40);

inline void DumpMembers(Log &log, const ProductClass &c, const void *object)
{
    DumpProductMembers(log, object);
    DumpGuidMembers(log, object);
    if (&c == &kAwning) {
        const auto &awning = MembersAt<AwningMembers>(object, kOwnMembers);
        log.push_back(Format("awning %x", awning.awningId));
        for (const cRZString &name : awning.names) log.push_back(TextOf(name));
    } else if (&c == &kDeck) {
        const auto &deck = MembersAt<DeckMembers>(object, kOwnMembers);
        log.push_back(Format("kind %x id %x wall style %x guids %x %x spacing %x layout %x variant %x", deck.kind, deck.deckFoundationId,
                             deck.wallStyleId, deck.guids[0], deck.guids[1], deck.spacing, deck.layout, deck.variant));
        for (const cRZString &name : deck.names) log.push_back(TextOf(name));
    } else if (&c == &kFireplace) {
        for (const cRZString &name : MembersAt<FireplaceMembers>(object, kOwnMembers).names) log.push_back(TextOf(name));
    } else if (&c == &kStairs) {
        const auto &stairs = MembersAt<StairsMembers>(object, kOwnMembers);
        log.push_back(Format("objects %x %x %x %x %x", stairs.guids[0], stairs.guids[1], stairs.guids[2], stairs.guids[3], stairs.guids[4]));
    } else {
        const auto &roof = MembersAt<RoofMembers>(object, kOwnMembers);
        for (const cRZString &name : roof.names) log.push_back(TextOf(name));
        log.push_back(Format("slope %x", roof.slope));
    }
}

// ---- the object definitions ----

struct FakeDefinition final : ifaces::cITSObjectSelectorStub<FakeDefinition> {
    uint32_t guid = 0;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    uint32_t GetGUID() override
    {
        gCalls.push_back("GetGUID");
        return guid;
    }
};
// There is no definition for a name whose length is a multiple of three; the others' ids follow from the name.
struct FakeDefinitions final : ifaces::GscObjectDefTableStub<FakeDefinitions> {
    FakeDefinition definition;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    void *SelectByName(const char *name) override
    {
        gCalls.push_back("SelectByName " + Quoted(name));
        if (std::strlen(name) % 3 == 0) return nullptr;
        definition.guid = 0;
        for (const char *at = name; *at; ++at) definition.guid = definition.guid * 31 + static_cast<uint8_t>(*at);
        return &definition;
    }
};
struct FakeGlobals final : ifaces::cITSGlobalsStub<FakeGlobals> {
    ifaces::GscObjectDefTable *definitions = nullptr;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    ifaces::GscObjectDefTable *GetObjectDefTable() override
    {
        gCalls.push_back("GetObjectDefTable");
        return definitions;
    }
};

enum class Definitions { Present, NoTable, NoGlobals };

// The game's globals (the cell of TSGlobals, 0x10cc288) for the life of the object. Without them TSGlobals asks the framework,
// which tsfake::ManagerFixture leaves out.
class GlobalsScope {
public:
    explicit GlobalsScope(Definitions what) : mCell(GameAddress<void *>(0x10cc288)), mSaved(*mCell)
    {
        if (what == Definitions::Present) mGlobals.definitions = &mDefinitions;
        *mCell = what == Definitions::NoGlobals ? nullptr : &mGlobals;
    }
    ~GlobalsScope() { *mCell = mSaved; }
    GlobalsScope(const GlobalsScope &) = delete;
    GlobalsScope &operator=(const GlobalsScope &) = delete;

private:
    void **mCell;
    void *mSaved;
    FakeDefinitions mDefinitions;
    FakeGlobals mGlobals;
};

inline void LogLookups(Log &log)
{
    log.insert(log.end(), gCalls.begin(), gCalls.end());
    gCalls.clear();
}

} // namespace buildfx
