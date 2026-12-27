#pragma once
// Shared by tests/ts_product_catalog_objects.cpp and tests/ts_product_catalog_objects_parsers.cpp: roof patterns, user tool
// proxies, objects and neighbourhood decorations (ts/cTSProductCatalogObjects.h) as either side builds them, readable dumps of
// their members, and the object selectors an object takes its catalogue entry from. The ways of working are those of
// tests/ts_product_partition.h.
#include "ts_product_partition.h"

#include "ifaces/cITSObjectDefinitionStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSProductCatalogObjects.h"

#include <cstdlib>

namespace objfx {

using namespace prodfx;
using nTSCatalogProducts::cITSProductNeighborhoodObject;
using partfx::Code;
using partfx::DumpFaces;
using partfx::kUnknownIid;
using partfx::MembersAt;

// A type of its own, so that the functions below are the better match beside those partfx has for its products.
struct ProductClass : partfx::ProductClass {
    bool hasGuid;
};

// The virtual bases end the object: cIGZUnknown's table, then a vtordisp word, a table and a virtual base table pointer each.
template <class T>
ProductClass DescribeWithGuid(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor,
                              const uint8_t *ourDestructor, uint32_t iid)
{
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
              {iid, kLast, T::kOwnVTable, 4}}},
            true};
}
template <class T>
ProductClass Describe(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor,
                      const uint8_t *ourDestructor, uint32_t iid)
{
    constexpr size_t kLast = T::kSize - 8;
    return {{name,
             constructor,
             destructor,
             ourConstructor,
             ourDestructor,
             T::kSize,
             T::kPrimaryVTable,
             {{kUnknownIid, kLast - 0x14, T::kRootVTable, 0},
              {cITSProduct::kIid, kLast - 0xc, T::kProductVTable, 2},
              {iid, kLast, T::kOwnVTable, 3}}},
            false};
}

inline const ProductClass kPattern =
    DescribeWithGuid<cTSProductRoofPattern>("cTSProductRoofPattern", 0xc1655f, 0xc1669d, &AN_cTSProductRoofPattern_Constructor,
                                            &AN_cTSProductRoofPattern_Destructor, cITSProductRoofPattern::kIid);
inline const ProductClass kProxy =
    Describe<cTSProductUserToolProxy>("cTSProductUserToolProxy", 0xc24c6e, 0xc24d3b, &AN_cTSProductUserToolProxy_Constructor,
                                      &AN_cTSProductUserToolProxy_Destructor, cITSProductUserToolProxy::kIid);
inline const ProductClass kObject =
    Describe<cTSProductObject>("cTSProductObject", 0xc15270, 0xc15355, &AN_cTSProductObject_Constructor, &AN_cTSProductObject_Destructor,
                               cITSProductObject::kIid);
inline const ProductClass kDecoration = DescribeWithGuid<cTSProductNeighborhoodObject>(
    "cTSProductNeighborhoodObject", 0xc16b86, 0xc16cbb, &AN_cTSProductNeighborhoodObject_Constructor,
    &AN_cTSProductNeighborhoodObject_Destructor, cITSProductNeighborhoodObject::kIid);

// A proxy's class id, which the original's constructor (0xc24c6e, up to 0xc24d38) leaves as the memory was, made the 0 ours
// starts with, after a look that it did leave it.
constexpr size_t kUserToolClassId = 0xfc;
inline void SettleClassId(difftest::Context &ctx, const ProductClass &c, void *object, vtpair::Side side, uint32_t junk)
{
    if (&c != &kProxy || side != vtpair::Side::Original) return;
    if (vtpair::WordAt(object, kUserToolClassId) != junk) ctx.Fail("the original's constructor did write the class id");
    std::memset(static_cast<uint8_t *>(object) + kUserToolClassId, 0, 4);
}

// A new object of the class on junk memory, as the most derived, with no reference yet.
inline cTSProduct *Build(difftest::Context &ctx, const ProductClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    SettleClassId(ctx, c, memory, side, 0xc9c9c9c9);
    return static_cast<cTSProduct *>(memory);
}

// The object an interface QueryInterface answered belongs to.
inline cTSProduct *ObjectOf(const ProductClass &c, uint32_t iid, void *interfacePointer)
{
    for (const partfx::Face &face : c.faces) {
        if (face.iid == iid) return reinterpret_cast<cTSProduct *>(static_cast<uint8_t *>(interfacePointer) - face.offset);
    }
    return nullptr;
}

// ---- the object selectors ----

// A catalogue text that logs what is done with it. The selector keeps the first reference.
class LoggedString : public cRZString {
public:
    explicit LoggedString(const char *what) : mWhat(what) { cRZString::AddRef(); }
    uint32_t AddRef() override { return cRZString::AddRef(); }
    uint32_t Release() override
    {
        const uint32_t left = cRZString::Release();
        gCalls.push_back(Format("%s.Release, %u left", mWhat, left));
        return left;
    }
    const char *ToChar() const override
    {
        gCalls.push_back(Format("%s.ToChar", mWhat));
        return cRZString::ToChar();
    }

private:
    const char *mWhat;
};

struct FakeDefinition final : ifaces::cITSObjectDefinitionStub<FakeDefinition> {
    int32_t price = 0, scoreScale = 0; // all of eax: the upper half is not part of the field
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    int32_t GetWordField(uint32_t field) override
    {
        gCalls.push_back(Format("GetWordField %x", field));
        return field == 0x12 ? price : field == 0x2d ? scoreScale : 0x5a5a5a5a;
    }
};

struct FakeSelector final : ifaces::cITSObjectSelectorStub<FakeSelector> {
    static constexpr size_t kMark = 0x9a4;
    unsigned tag = 0;
    uint32_t references = 1;
    LoggedString name{"name"}, description{"description"};
    std::string nameText;
    FakeDefinition definition;
    uint32_t tipTable = 0;
    int32_t tipEntry = 0;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    void Note(const std::string &call) const { gCalls.push_back(Format("selector %u.", tag) + call); }
    ::cITSObjectSelector *Face() { return reinterpret_cast<::cITSObjectSelector *>(this); } // the same slots

    void Randomise(Rng &rng)
    {
        name.FromChar(RandomText(rng).c_str());
        description.FromChar(RandomText(rng).c_str());
        nameText = RandomText(rng);
        definition.price = static_cast<int32_t>(RandomWord(rng));
        definition.scoreScale = static_cast<int32_t>(RandomWord(rng));
        tipTable = RandomWord(rng);
        tipEntry = static_cast<int32_t>(RandomWord(rng));
    }

    uint32_t AddRef() override
    {
        Note("AddRef");
        return ++references;
    }
    uint32_t Release() override
    {
        Note("Release");
        ::operator delete(::operator new(kMark)); // where this is among the frees of a destructor
        return --references;
    }
    bool GetCatalogName(void *out) override { return Answer("GetCatalogName", name, out); }
    bool GetCatalogText(void *out) override { return Answer("GetCatalogText", description, out); }
    ifaces::cITSObjectDefinition *GetDefinition() override
    {
        Note("GetDefinition");
        return &definition;
    }
    uint32_t GetNameText() override
    {
        Note("GetNameText");
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(nameText.c_str()));
    }
    int32_t GetPlacementKind(uint32_t *out) override
    {
        Note(Format("GetPlacementKind, %x there", *out));
        if (tipTable % 4 != 1) *out = tipTable; // an object without one leaves it
        return tipEntry;
    }

private:
    bool Answer(const char *slot, LoggedString &text, void *out)
    {
        auto **const slotOut = static_cast<cIGZString **>(out);
        Note(Format("%s, %s", slot, *slotOut ? "not clear" : "clear"));
        text.AddRef();
        *slotOut = &text;
        return true;
    }
};

// ---- dumps ----

// The members after the base class's as they lie in memory, whichever side built them.
struct PatternMembers {
    cRZString names[5];
    uint8_t mayUseBump;
};
struct DecorationMembers {
    uint32_t kind;
    cRZString modelName;
    uint8_t flags[3], pad;
    uint32_t surface;
    uint32_t height; // the float's bits
};
constexpr size_t kMembersAfterProduct = 0xfc, kMembersAfterGuid = 0x108;
static_assert(offsetof(PatternMembers, mayUseBump) == 0xa0 && offsetof(DecorationMembers, flags) == 0x24 &&
              offsetof(DecorationMembers, height) == 0x2c);

inline void DumpMembers(Log &log, const ProductClass &c, const void *object)
{
    DumpProductMembers(log, object);
    if (c.hasGuid) DumpGuidMembers(log, object);
    if (&c == &kPattern) {
        const auto &pattern = MembersAt<PatternMembers>(object, kMembersAfterGuid);
        for (const cRZString &name : pattern.names) log.push_back(TextOf(name));
        log.push_back(Format("may use bump %x", pattern.mayUseBump));
    } else if (&c == &kDecoration) {
        const auto &decoration = MembersAt<DecorationMembers>(object, kMembersAfterGuid);
        log.push_back(Format("kind %x flags %x %x %x surface %x height %x ", decoration.kind, decoration.flags[0], decoration.flags[1],
                             decoration.flags[2], decoration.surface, decoration.height) +
                      TextOf(decoration.modelName));
    } else {
        // A proxy's class id, or an object's selector: the same one on both sides.
        log.push_back(Format("word %x", vtpair::WordAt(object, kMembersAfterProduct)));
    }
}

inline void LogLookups(Log &log)
{
    log.insert(log.end(), gCalls.begin(), gCalls.end());
    gCalls.clear();
}

} // namespace objfx
