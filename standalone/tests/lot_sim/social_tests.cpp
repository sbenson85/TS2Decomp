// What Sims are attracted by (their turn-ons and turn-offs), the entry of one relationship, and the tokens of badges and shopping.
#include "areas.h"
#include "fakes.h"

#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ts/cTSAttractionManager.h"
#include "ts/cTSBadge.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSRelationshipEntry.h"
#include "ts/cTSShoppingToken.h"

#include <map>
#include <string>
#include <vector>

namespace golden {
namespace {

class Neighbor final : public Refusing<ifaces::cITSNeighborStub, Neighbor> {
public:
    uint16_t GetAttribute(int32_t index) override { return mData[index]; }
    std::map<int32_t, uint16_t> mData;
};

class Neighbors final : public Refusing<ifaces::cITSNeighborManagerStub, Neighbors> {
public:
    ifaces::cITSNeighbor *GetNeighbor(int32_t id, uint8_t) override
    {
        const auto found = mPeople.find(id);
        return found == mPeople.end() ? nullptr : &found->second;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    std::map<int32_t, Neighbor> mPeople;
};

struct World {
    World()
    {
        world.Globals().SetObjectDefTable(&definitions);
        world.Globals().SetNeighborManager(&neighbors);
        world.AddClass<cITSInventoryToken>(cTSInventoryToken::kClassId, &cTSInventoryToken::Create);
        attraction = Hold(cTSAttractionManager::Create());
        attraction->Init();
    }
    DefTable definitions;
    Neighbors neighbors;
    ModelWorld world;
    Counted<cTSAttractionManager> attraction;
};

std::string Names(const cTSAttractionPtrVector &list)
{
    std::string names;
    for (const cTSAttraction *each : list) names += std::string(each->mDebugName) + ";";
    return names;
}

void TheCatalogue(Test &t)
{
    World w;
    cTSAttractionPtrVector all;
    w.attraction->GetAvailableAttractions(&all);
    t.Equal("how many", all.size(), size_t{34});
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < all.size(); ++i) {
        wrong += all[i]->mIndex != i || all[i]->mNameString != i + 1 || w.attraction->GetAttraction(i) != all[i];
    }
    t.Equal("numbered in order", wrong, 0u);
    t.Equal("past the end", w.attraction->GetAttraction(34) == nullptr, true);
    w.attraction->Shutdown();
    t.Equal("shut down", w.attraction->GetAttraction(0) == nullptr, true);
}

void ChoicesAsBits(Test &t)
{
    World w;
    uint16_t words[3] = {};
    const auto choose = [&](uint32_t index, bool on) {
        w.attraction->SetFlag(w.attraction->GetAttraction(index), on, &words[0], &words[1], &words[2]);
    };
    choose(0, true);
    choose(13, true);
    choose(14, true);
    choose(33, true);
    t.Equal("the first word", words[0], 0x2001);
    t.Equal("the second", words[1], 0x0001);
    t.Equal("the third", words[2], 0x0008);
    choose(34, true);
    t.Equal("nothing sets nothing", words[0] + words[1] + words[2], 0x200a);
}

void TurnOnsAndTurnOffs(Test &t)
{
    World w;
    Neighbor &sim = w.neighbors.mPeople[4];
    sim.mData = {{kTurnOns1, 0x3}, {kTurnOns2, 0x8000}, {kTurnOns3, 0x1}, {kTurnOffs1, 0x4}, {kTurnOffs2, 0x0},
                 {kTurnOffs3, 0x8}};
    cTSAttractionPtrVector on, off, nobody;
    w.attraction->GetTurnOns(4, &on);
    w.attraction->GetTurnOffs(4, &off);
    w.attraction->GetTurnOns(5, &nobody);
    t.Equal("turned on by", Names(on), "Cologne;Stink;Zombie;Robot;");
    t.Equal("turned off by", Names(off), "Fatness;Witch;");
    t.Equal("nobody", nobody.size(), size_t{0});
}

struct Key {
    static cGZPersistResourceKey Of(uint32_t instance) { return {0x11, 0x22, instance, 0}; }
};

void RelationshipEntry(Test &t)
{
    World w;
    const Counted<cTSRelationshipEntry> entry = Hold(new cTSRelationshipEntry(Key::Of(0x30004)));
    t.Equal("no values", entry->GetValueCount(), 0u);
    t.Equal("writing past the end", entry->SetValue(0, 1), false);
    t.Equal("four values", entry->SetValueCount(4), true);
    entry->SetValue(0, static_cast<uint32_t>(-20));
    entry->SetValue(3, 99);
    entry->SetValueCount(2);
    entry->SetValueCount(5);
    t.Equal("the daily score kept", static_cast<int32_t>(entry->GetValue(0)), -20);
    t.Equal("cut values are zero", entry->GetValue(3), 0u);
    t.Equal("out of range", entry->GetValue(5), 0u);
    t.Equal("its key", entry->GetInstance(), 0x30004u);
    t.Equal("it does not write to streams", entry->Write(nullptr), false);
    // Its other form is the count and the values in a stream.
    t.Equal("read", Load(*static_cast<cIGZSerializable *>(entry.get()), Words({3, 5, 0xffffffff, 7})), true);
    t.Equal("three", entry->GetValueCount(), 3u);
    t.Equal("the second", static_cast<int32_t>(entry->GetValue(1)), -1);
    t.Equal("a negative count", Load(*static_cast<cIGZSerializable *>(entry.get()), Words({0xffffffff})), false);
    t.Equal("leaves it empty", entry->GetValueCount(), 0u);
}

// A badge's object in the definitions table.
class BadgeObject final : public Refusing<ifaces::cITSObjectSelectorStub, BadgeObject> {
public:
    uint32_t AddRef() override { return ++mHeld; }
    uint32_t Release() override { return --mHeld; }
    uint32_t mHeld = 0;
};

Counted<cTSInventoryToken> Token(uint32_t guid, uint16_t progress)
{
    Counted<cTSInventoryToken> token = Hold(static_cast<cTSInventoryToken *>(cTSInventoryToken::Create()));
    token->SetGuid(guid);
    token->AddProperty(static_cast<int16_t>(progress));
    return token;
}

void BadgeLevels(Test &t)
{
    BadgeObject object;
    World w;
    const uint32_t guid = cTSBadge::GuidOfKind(2);
    w.definitions.mRecords[guid] = static_cast<ifaces::cITSObjectSelector *>(&object);
    struct Case {
        uint16_t progress;
        int level, better;
    };
    for (const Case &c : {Case{0, 0, 1}, Case{332, 0, 1}, Case{333, 1, 2}, Case{665, 1, 2}, Case{666, 2, 3},
                          Case{998, 2, 3}, Case{999, 3, 3}, Case{1200, 3, 3}}) {
        const Counted<cTSInventoryToken> token = Token(guid, c.progress);
        cTSBadge plain(token.get(), 0), helped(token.get(), 1);
        t.Equal("level at " + std::to_string(c.progress), plain.GetLevel(), c.level);
        t.Equal("with the talent at " + std::to_string(c.progress), helped.GetLevel(), c.better);
    }
    t.Equal("all let go", object.mHeld, 0u);
}

void BadgesAndOtherThings(Test &t)
{
    BadgeObject object;
    World w;
    const uint32_t known = cTSBadge::GuidOfKind(0), missing = cTSBadge::GuidOfKind(1);
    w.definitions.mRecords[known] = static_cast<ifaces::cITSObjectSelector *>(&object);
    uint32_t badges = 0;
    for (int kind = -1; kind <= cTSBadge::kKinds; ++kind) badges += cTSBadge::IsBadgeGuid(cTSBadge::GuidOfKind(kind)) && cTSBadge::GuidOfKind(kind) != 0;
    t.Equal("kinds of badge", badges, 11u);
    t.Equal("another object is no badge", cTSBadge::Create(Token(0x1234, 500).get(), 0) == nullptr, true);
    t.Equal("nothing is no badge", cTSBadge::Create(nullptr, 0) == nullptr, true);
    cTSBadge lost(Token(missing, 900).get(), 1), found(Token(known, 900).get(), 0), same(Token(known, 800).get(), 0),
        higher(Token(known, 999).get(), 0);
    t.Equal("no definition: no badge", lost.GetGuid(), 0u);
    t.Equal("nor a level", lost.GetLevel(), 0);
    t.Equal("has a definition", found.HasDefinition(), true);
    t.Equal("equal badges", found.IsEqual(&same), true);
    t.Equal("a level apart", found.IsNotEqual(&higher), true);
}

void ShoppingTokens(Test &t)
{
    World w;
    cTSShoppingToken token;
    t.Equal("empty", token.IsEmpty(), true);
    t.Equal("a price of nothing", token.GetPrice(), 0);
    t.Equal("no keys", token.GetKeyCount(), 0);
    token.SetNeighborId(12);
    token.SetProduct(cTSShoppingToken::kCollars);
    token.SetCategoryIndex(3);
    token.SetPrice(150);
    token.SetSecondPrice(90);
    token.SetTotal(123456);
    token.SetSecondTotal(9999);
    if (!t.True("made", !token.IsEmpty())) return;
    t.Equal("whose shop", token.GetNeighborId(), 12);
    t.Equal("what", token.GetProduct(), 3);
    t.Equal("which", token.GetCategoryIndex(), 3);
    t.Equal("for", token.GetPrice(), 150);
    t.Equal("or", token.GetSecondPrice(), 90);
    t.Equal("the total's ten thousands", token.Get()->GetProperty(1), 12);
    t.Equal("and rest", token.Get()->GetProperty(2), 3456);
    t.Equal("the second total", token.Get()->GetProperty(4), 9999);
}

void ShoppingTokenKeys(Test &t)
{
    World w;
    cTSShoppingToken token;
    nTSCASCore::ResourceKeyVector keys;
    keys.push_back({0x12345678, 0x9abcdef0, 0x00010002, 0x80000001});
    keys.push_back({1, 2, 3, 4});
    token.SetPrice(10);
    token.SetKeys(keys);
    t.Equal("two keys", token.GetKeyCount(), 2);
    cGZPersistResourceKey out{9, 9, 9, 9};
    t.Equal("the first", token.GetKey(0, &out), true);
    t.True("as put in", out.type == keys[0].type && out.group == keys[0].group && out.instance == keys[0].instance &&
                            out.resource == keys[0].resource);
    t.Equal("past the end", token.GetKey(2, &out), false);
    t.Equal("before the start", token.GetKey(-1, &out), false);
    keys.pop_back();
    token.SetKeys(keys);
    t.Equal("replaced", token.GetKeyCount(), 1);
    t.Equal("the price stays", token.GetPrice(), 10);
}

constexpr uint32_t kNewestToken = 0xcb; // a save with every field of a token

void ShoppingTokenSaved(Test &t)
{
    World w;
    cTSShoppingToken token;
    token.SetNeighborId(4);
    token.SetPrice(75);
    nTSCASCore::ResourceKeyVector keys{{5, 6, 7, 8}};
    token.SetKeys(keys);
    const Bytes bytes = Saved(*token.Get());
    const Counted<cTSInventoryToken> loaded = Hold(static_cast<cTSInventoryToken *>(cTSInventoryToken::Create()));
    if (!t.True("Read", Load(*loaded, bytes, kNewestToken))) return;
    const cTSShoppingToken back(loaded.get());
    t.Equal("a shopping token again", back.IsEmpty(), false);
    t.Equal("whose", back.GetNeighborId(), 4);
    t.Equal("price", back.GetPrice(), 75);
    t.Equal("keys", back.GetKeyCount(), 1);
    loaded->AddProperty(1);
    const cTSShoppingToken odd(loaded.get());
    t.Equal("a broken one is refused", odd.IsEmpty(), true);
}

} // namespace

Area SocialTests()
{
    return {"attraction, relationships and tokens",
            {{"the catalogue of attractions", &TheCatalogue},
             {"choices as bits", &ChoicesAsBits},
             {"turn-ons and turn-offs of a neighbour", &TurnOnsAndTurnOffs},
             {"a relationship's values", &RelationshipEntry},
             {"badge levels", &BadgeLevels},
             {"badges and other things", &BadgesAndOtherThings},
             {"a shopping token", &ShoppingTokens},
             {"a shopping token's keys", &ShoppingTokenKeys},
             {"a shopping token saved", &ShoppingTokenSaved}}};
}

} // namespace golden
