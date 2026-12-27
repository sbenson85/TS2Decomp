// Who is related to whom: the family ties of a neighbourhood (cTSFamilyRelationshipArray), read as a family tree, and the
// households (cTSFamily).
#include "areas.h"
#include "model_world.h"
#include "stream_bytes.h"

#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSFamilyRelationshipArray.h"

#include <algorithm>
#include <set>
#include <string>

// Caches of services a household asks for its clothes, which no test here does (as standalone/hood_load.cpp has them).
TS2_OWNED_STATIC(void *, 10faf74){}; // the skin catalogue
TS2_OWNED_STATIC(void *, 10faf78){}; // the clothes catalogue

namespace golden {
namespace {

// The Sims of the tests.
enum Sim : uint16_t {
    kAda = 11,
    kBen = 12,   // Ada's husband
    kCleo = 13,  // their children: Cleo, Dan
    kDan = 14,
    kEve = 15,   // Cleo's husband
    kFay = 16,   // Cleo and Eve's child
    kGus = 17,   // Fay's child
    kHal = 18,   // Dan's child
    kStranger = 90,
};

const char *TieName(int32_t type)
{
    constexpr const char *kNames[] = {"mother", "father", "spouse", "sibling", "child"};
    return type >= 0 && type < 5 ? kNames[type] : "nothing";
}

using SimSet = std::set<uint16_t>;

std::string Text(const SimSet &sims)
{
    std::string text;
    for (const uint16_t sim : sims) text += std::to_string(sim) + " ";
    return text;
}

// The ties of a neighbourhood, with the questions a family tree answers.
class Ties {
public:
    explicit Ties(ModelWorld &world) : mArray(Hold(cTSFamilyRelationshipArray::Create()))
    {
        world.AddClass(cTSFamilyRelationship::kClassId, &cTSFamilyRelationship::Create);
    }

    cTSFamilyRelationshipArray &Array() { return *mArray; }

    // What `other` is to `sim`.
    std::string Of(uint16_t sim, uint16_t other)
    {
        auto *const relations = mArray->GetRelationship(sim);
        int32_t type = -1;
        return relations && relations->GetTieType(other, &type) ? TieName(type) : "nothing";
    }
    // The one Sim that is this to `sim`; 0 for none.
    uint16_t The(int32_t type, uint16_t sim)
    {
        auto *const relations = mArray->GetRelationship(sim);
        uint16_t other = 0;
        return relations && relations->GetTie(type, &other) ? other : uint16_t{0};
    }
    SimSet Children(uint16_t sim)
    {
        SimIdVector children;
        if (auto *const relations = mArray->GetRelationship(sim)) relations->GetChildren(&children);
        return {children.begin(), children.end()};
    }
    SimSet Siblings(uint16_t sim)
    {
        SimIdVector siblings;
        if (auto *const relations = mArray->GetRelationship(sim)) relations->GetSiblings(&siblings);
        return {siblings.begin(), siblings.end()};
    }
    SimSet Ancestors(uint16_t sim)
    {
        SimSet found;
        for (const int32_t parent : {kFamilyTieMother, kFamilyTieFather}) {
            if (const uint16_t other = The(parent, sim)) {
                found.insert(other);
                found.merge(Ancestors(other));
            }
        }
        return found;
    }
    SimSet Descendants(uint16_t sim)
    {
        SimSet found = Children(sim);
        for (const uint16_t child : Children(sim)) found.merge(Descendants(child));
        return found;
    }

private:
    Counted<cTSFamilyRelationshipArray> mArray;
};

// Four generations, told in the order of the births.
void AddFourGenerations(Ties &ties)
{
    cTSFamilyRelationshipArray &array = ties.Array();
    array.Relate(kAda, kBen, kFamilyTieSpouse);
    for (const uint16_t child : {kCleo, kDan}) {
        array.Relate(child, kAda, kFamilyTieChild);
        array.Relate(child, kBen, kFamilyTieChild);
    }
    array.Relate(kCleo, kEve, kFamilyTieSpouse);
    array.Relate(kFay, kCleo, kFamilyTieChild);
    array.Relate(kFay, kEve, kFamilyTieChild);
    array.Relate(kGus, kFay, kFamilyTieChild);
    array.Relate(kHal, kDan, kFamilyTieChild);
}

void Genealogy(Test &t)
{
    ModelWorld world;
    Ties ties(world);
    AddFourGenerations(ties);

    t.Equal("Cleo's mother", ties.The(kFamilyTieMother, kCleo), kAda);
    t.Equal("Cleo's father", ties.The(kFamilyTieFather, kCleo), kBen);
    t.Equal("Ada's children", Text(ties.Children(kAda)), Text({kCleo, kDan}));
    t.Equal("Ben's children", Text(ties.Children(kBen)), Text({kCleo, kDan}));
    t.Equal("children of one parent are siblings", Text(ties.Siblings(kDan)), Text({kCleo}));
    t.Equal("Fay's ancestors", Text(ties.Ancestors(kFay)), Text({kAda, kBen, kCleo, kEve}));
    t.Equal("Gus's ancestors", Text(ties.Ancestors(kGus)), Text({kAda, kBen, kCleo, kEve, kFay}));
    t.Equal("Hal's ancestors", Text(ties.Ancestors(kHal)), Text({kAda, kBen, kDan}));
    t.Equal("Ada's descendants", Text(ties.Descendants(kAda)), Text({kCleo, kDan, kFay, kGus, kHal}));
    t.Equal("Eve's descendants", Text(ties.Descendants(kEve)), Text({kFay, kGus}));
    t.Equal("Gus's descendants", Text(ties.Descendants(kGus)), "");
    t.Equal("a grandparent is no tie of its own", ties.Of(kFay, kAda), "nothing");
    t.Equal("cousins are no tie either", ties.Of(kFay, kHal), "nothing");

    // Every tie is told on both sides.
    for (uint16_t sim = kAda; sim <= kHal; ++sim) {
        for (uint16_t other = kAda; other <= kHal; ++other) {
            const std::string one = ties.Of(sim, other), back = ties.Of(other, sim);
            const auto isParent = [](const std::string &tie) { return tie == "mother" || tie == "father"; };
            const bool fits = isParent(one) ? back == "child" : one == "child" ? isParent(back) : back == one;
            if (!fits || one != "nothing")
                t.True(std::to_string(other) + ", " + one + " of " + std::to_string(sim) + ", its " + back, fits);
        }
    }
}

void Marriages(Test &t)
{
    ModelWorld world;
    Ties ties(world);
    cTSFamilyRelationshipArray &array = ties.Array();
    t.Equal("a Sim nobody related", array.GetRelationship(kAda) == nullptr, true);
    t.Equal("marry", array.Relate(kAda, kBen, kFamilyTieSpouse), true);
    t.Equal("Ada's spouse", ties.The(kFamilyTieSpouse, kAda), kBen);
    t.Equal("Ben's spouse", ties.The(kFamilyTieSpouse, kBen), kAda);

    t.Equal("another marriage", array.Relate(kCleo, kDan, kFamilyTieSpouse), true);
    t.Equal("marry out of both", array.Relate(kBen, kCleo, kFamilyTieSpouse), true);
    t.Equal("Ben's new spouse", ties.The(kFamilyTieSpouse, kBen), kCleo);
    t.Equal("Cleo's new spouse", ties.The(kFamilyTieSpouse, kCleo), kBen);
    t.Equal("Ada is left", ties.The(kFamilyTieSpouse, kAda), 0);
    t.Equal("Dan is left", ties.The(kFamilyTieSpouse, kDan), 0);

    t.Equal("nobody marries oneself", array.Relate(kAda, kAda, kFamilyTieSpouse), false);
    t.Equal("an unknown role", array.Relate(kAda, kDan, 5), false);
    t.Equal("an unknown role ties nothing", ties.Of(kAda, kDan), "nothing");
    // One pair has one tie: the new one takes the old one's place.
    array.Relate(kBen, kCleo, kFamilyTieSibling);
    t.Equal("a spouse who turns out a sibling", ties.Of(kBen, kCleo), "sibling");
    t.Equal("and is no spouse any more", ties.The(kFamilyTieSpouse, kCleo), 0);
}

void Parents(Test &t)
{
    ModelWorld world;
    Ties ties(world);
    AddFourGenerations(ties);
    cTSFamilyRelationshipArray &array = ties.Array();
    t.Equal("a third parent is refused", array.Relate(kFay, kStranger, kFamilyTieChild), false);
    t.Equal("the stranger has no child", Text(ties.Children(kStranger)), "");
    t.Equal("Fay's mother is still", ties.The(kFamilyTieMother, kFay), kCleo);

    // A second child of Hal's parent becomes Hal's sibling.
    t.Equal("a new father", array.Relate(kDan, kStranger, kFamilyTieFather), true);
    t.Equal("Dan's children", Text(ties.Children(kDan)), Text({kHal, kStranger}));
    t.Equal("the stranger's sibling", Text(ties.Siblings(kStranger)), Text({kHal}));
    t.Equal("Hal's sibling", Text(ties.Siblings(kHal)), Text({kStranger}));

    array.Unrelate(kCleo, kFay);
    t.Equal("Fay's mother is gone", ties.The(kFamilyTieMother, kFay), 0);
    t.Equal("Cleo's children", Text(ties.Children(kCleo)), "");
    t.Equal("Gus's ancestors on the father's side", Text(ties.Ancestors(kGus)), Text({kEve, kFay}));
    t.Equal("the free place is taken", array.Relate(kFay, kAda, kFamilyTieChild), true);
    t.Equal("Fay's new mother", ties.The(kFamilyTieMother, kFay), kAda);

    t.Equal("remove Fay", array.RemoveRelationship(kFay), true);
    t.Equal("Fay is removed", array.GetRelationship(kFay) == nullptr, true);
    t.Equal("remove Fay twice", array.RemoveRelationship(kFay), false);
}

void TiesSaved(Test &t)
{
    ModelWorld world;
    Ties ties(world);
    AddFourGenerations(ties);
    const Bytes bytes = Saved(ties.Array());
    // Two words, then for each Sim its id, two words and six bytes for each of its ties; the tree has 11 pairs.
    t.Equal("the record's size", bytes.size(), 8 + 8 * (2 + 8) + 2 * 11 * 6);

    Ties loaded(world);
    if (!t.True("Read", Load(loaded.Array(), bytes))) return;
    for (uint16_t sim = kAda; sim <= kHal; ++sim)
        for (uint16_t other = kAda; other <= kHal; ++other)
            t.Equal("what " + std::to_string(other) + " is to " + std::to_string(sim), loaded.Of(sim, other),
                    ties.Of(sim, other));
    t.Equal("Ada's descendants", Text(loaded.Descendants(kAda)), Text({kCleo, kDan, kFay, kGus, kHal}));
    t.True("written again, the same bytes", Saved(loaded.Array()) == bytes);
    loaded.Array().Clear();
    t.Equal("nothing is left after Clear", loaded.Array().GetRelationship(kAda) == nullptr, true);
    t.Equal("the empty record's size", Saved(loaded.Array()).size(), 8);
}

void Household(Test &t)
{
    ModelWorld world;
    const Counted<cTSFamily> family = Hold(cTSFamily::Create());
    family->SetFamilyId(7);
    const cRZString name("Family Seven");
    family->SetName(name.AsInterface());
    t.Equal("the id", family->GetFamilyId(), 7);
    t.Equal("the name", family->GetName()->ToChar(), "Family Seven");

    for (const uint32_t id : {501u, 502u, 503u, 502u}) family->AddMemberId(id);
    family->RemoveMemberId(501);
    family->RemoveMemberId(999);
    t.Equal("the first member", family->GetMemberId(0), 502);
    t.Equal("the second member", family->GetMemberId(1), 503);
    t.Equal("no third member", family->GetMemberId(2), 0);
    t.Equal("a member", family->HasMemberId(503) != 0, true);
    t.Equal("who left is none", family->HasMemberId(501) != 0, false);

    family->SetHomeLot(21);
    family->SetBusinessLot(22);
    family->SetVacationLot(23);
    t.Equal("the home is the family's lot", family->IsFamilyLot(21) != 0, true);
    t.Equal("the holiday home is too", family->IsFamilyLot(23) != 0, true);
    t.Equal("the business is not", family->IsFamilyLot(22) != 0, false);
    t.Equal("no lot is not", family->IsFamilyLot(0) != 0, false);

    family->SetFunds(20000);
    family->SetFunds(family->GetFunds() - 1250);
    t.Equal("the funds", family->GetFunds(), 18750);
    t.Equal("no unique id yet", family->GetUniqueId(0), 0);
    t.Equal("a unique id when asked for", Hex(family->GetUniqueId(1)), "0x5e000001");
    t.Equal("it stays", Hex(family->GetUniqueId(1)), "0x5e000001");
}

void HouseholdSaved(Test &t)
{
    ModelWorld world;
    const Counted<cTSFamily> family = Hold(cTSFamily::Create());
    family->SetHomeLot(21);
    family->SetBusinessLot(22);
    family->SetVacationLot(23);
    family->SetFunds(-350);
    family->SetUniqueId(0xabcd0123);
    family->SetFlagBit1(1);
    family->SetFlagBit3(1);
    for (const uint32_t id : {601u, 602u, 603u}) family->AddMemberId(id);
    const Bytes bytes = Saved(*family);
    t.Equal("the record's size", bytes.size(), 4 * (14 + 3));

    const Counted<cTSFamily> loaded = Hold(cTSFamily::Create());
    loaded->AddMemberId(1); // the record's members take the place of what was there
    if (!t.True("Read", Load(*loaded, bytes))) return;
    t.Equal("the home", loaded->GetHomeLot(), 21);
    t.Equal("the business", loaded->GetBusinessLot(), 22);
    t.Equal("the holiday home", loaded->GetVacationLot(), 23);
    t.Equal("the funds", loaded->GetFunds(), -350);
    t.Equal("the unique id", Hex(loaded->GetUniqueId(0)), "0xabcd0123");
    const int flags = loaded->GetFlagBit0() | loaded->GetFlagBit1() << 1 | loaded->GetFlagBit2() << 2 |
                      loaded->GetFlagBit3() << 3;
    t.Equal("the flags", flags, 0b1010);
    for (int i = 0; i < 4; ++i)
        t.Equal("member " + std::to_string(i), loaded->GetMemberId(i), i < 3 ? 601 + i : 0);
    t.True("written again, the same bytes", Saved(*loaded) == bytes);
}

void OldHouseholds(Test &t)
{
    ModelWorld world;
    // Class id, version, a spare word; the home; the order of creation; funds, a word no longer used, the number of ids;
    // the flags; one member; what each version added.
    constexpr uint32_t kFamily = cTSFamily::kClassId;
    const Counted<cTSFamily> first = Hold(cTSFamily::Create());
    if (!t.True("read version 7", Load(*first, Words({kFamily, 7, 0, 31, 2, 5000, 0xdead, 0, 4, 1, 701})))) return;
    t.Equal("version 7: the home", first->GetHomeLot(), 31);
    t.Equal("version 7: the business is at home", first->GetBusinessLot(), 31);
    t.Equal("version 7: no holiday home", first->GetVacationLot(), 0);
    t.Equal("version 7: the funds", first->GetFunds(), 5000);
    t.Equal("version 7: flag 2", first->GetFlagBit2() != 0, true);
    t.Equal("version 7: the member", first->GetMemberId(0), 701);
    t.Equal("version 7: no unique id", first->GetUniqueId(0), 0);

    const Counted<cTSFamily> second = Hold(cTSFamily::Create());
    const Bytes record = Words({kFamily, 0x50, 0, 41, 42, 3, 6000, 0, 1, 2, 801, 802, 0x77, 1});
    if (!t.True("read version 0x50", Load(*second, record))) return;
    t.Equal("version 0x50: the home", second->GetHomeLot(), 41);
    t.Equal("version 0x50: the business", second->GetBusinessLot(), 42);
    t.Equal("version 0x50: the funds", second->GetFunds(), 6000);
    t.Equal("version 0x50: flag 0", second->GetFlagBit0() != 0, true);
    t.Equal("version 0x50: the second member", second->GetMemberId(1), 802);
    t.Equal("version 0x50: the unique id", second->GetUniqueId(0), 0x77);
    // The funds at the last save, a word of its own from version 0x51 on, are the funds.
    const Bytes today = Saved(*second);
    t.True("version 0x50: the last word of today's record", std::equal(today.end() - 4, today.end(), Words({6000}).begin()));

    const Counted<cTSFamily> broken = Hold(cTSFamily::Create());
    t.Equal("a record that ends too soon", Load(*broken, Words({kFamily, 0x55, 0, 51})), false);
}

} // namespace

Area FamilyTests()
{
    return {"families",
            {{"four generations as a family tree", &Genealogy},
             {"marriages", &Marriages},
             {"parents, siblings and Sims who leave", &Parents},
             {"the ties through their record", &TiesSaved},
             {"a household", &Household},
             {"a household through its record", &HouseholdSaved},
             {"households of old records", &OldHouseholds}}};
}

} // namespace golden
