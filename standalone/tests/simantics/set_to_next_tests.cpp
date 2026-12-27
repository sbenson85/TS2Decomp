// Set To Next (opcode 0x1f): walking the lot's objects, its people and the neighbourhood's Sims one at a time.
#include "areas.h"
#include "sim_world.h"

namespace golden {
namespace {

// What a walk goes over (the node's mode byte).
enum Kind : uint8_t {
    kAnyObject = 0x00, kHumans = 0x01, kThings = 0x02, kOfDefinition = 0x04, kHumanNeighbors = 0x05, kOfCategoryParam = 0x06,
    kNeighborOfDefinition = 0x07, kNothing = 0x0a, kOfCategoryTemp = 0x0c, kObjectOfNeighbor = 0x0f, kOfFamily = 0x11,
    kOfDefinitionTemps = 0x12, kGroupForward = 0x13, kGroupBackward = 0x14, kParents = 0x15, kSiblings = 0x16,
    kChildren = 0x17, kOwnedBy = 0x19, kObjectExists = 0x1a, kPortals = 0x1b, kRelated = 0x1c, kNeighborExists = 0x1d,
    kIsPerson = 0x1e, kSpouse = 0x1f, kUsers = 0x20, kHauntable = 0x21, kLiked = 0x23, kFlagged = 0x24, kWanted = 0x25,
    kDefinitions = 0x26, kNotIgnored = 0x27, kPeople = 0x28, kPets = 0x29, kDogs = 0x2a, kBigDogs = 0x2b,
    kSmallDogs = 0x2c, kCats = 0x2d, kNeighbors = 0x2e, kPetNeighbors = 0x2f, kDogNeighbors = 0x30, kCatNeighbors = 0x33,
};
enum Filter : uint8_t { kWithDisabled = 1, kWithAttribute = 2, kWithOwnMenu = 4 };

constexpr uint32_t kDeleted = 0x10000, kHidden = 0x20000;
constexpr int kStateAttribute = 0x38, kCategoryAttribute = 0x3b, kMenuAttribute = 0x6b;
constexpr int kSpecies = 0xba, kFamily = 0x3d, kGuidLow = 0x59, kGuidHigh = 0x5a;

constexpr int kCursor = 7; // the temp that holds the place of a walk

Operands Next(uint8_t kind, uint8_t filter = 0, int attribute = 0, int value = 0)
{
    return Operands(0x1f)
        .Byte(4, kind | 0x80)
        .Byte(5, kTemp)
        .Byte(7, kCursor)
        .Byte(8, filter)
        .Word(9, attribute)
        .Word(11, value);
}

// Everything a walk finds from the start: the ids in the order they come, and where the cursor is at the end.
std::string Walk(SimWorld &world, SimObject &self, const Node &node, int stackObject = 0, int start = 0,
                 std::array<int, 4> params = {})
{
    self.mTemps[kCursor] = static_cast<int16_t>(start);
    std::string found;
    for (int i = 0; i < 20; ++i) {
        const std::string exit = world.Run(self, node, stackObject, params);
        if (exit == "false") return found + "end " + std::to_string(self.mTemps[kCursor]);
        if (exit != "true") return found + exit;
        found += std::to_string(self.mTemps[kCursor]) + " ";
    }
    return found + "...";
}

// ---- objects of the lot ----

void AnyObject(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    SimObject *others[7];
    for (SimObject *&other : others) other = &world.AddObject(); // 2 to 8
    t.Equal("everything", Walk(world, self, Next(kAnyObject)), "1 2 3 4 5 6 7 8 end 8");
    others[0]->mFlags = kDeleted;
    others[1]->mFlags = kHidden;
    others[2]->mAttributes[kStateAttribute] = 1;
    others[3]->mAttributes[kStateAttribute] = 4;
    others[4]->mAttributes[kStateAttribute] = 2;
    others[5]->mAttributes[kMenuAttribute] = 3;
    t.Equal("neither deleted, hidden, disabled nor with a menu of its own", Walk(world, self, Next(kAnyObject)),
            "1 6 8 end 8");
    t.Equal("disabled ones too", Walk(world, self, Next(kAnyObject, kWithDisabled)), "1 4 5 6 8 end 8");
    t.Equal("those with their own menu too", Walk(world, self, Next(kAnyObject, kWithOwnMenu)), "1 6 7 8 end 8");
    t.Equal("both", Walk(world, self, Next(kAnyObject, kWithDisabled | kWithOwnMenu)), "1 4 5 6 7 8 end 8");
    t.Equal("from the fifth, itself disabled", Walk(world, self, Next(kAnyObject), 0, 5), "6 8 end 8");
    // An id nobody has sends the walk past the end of the list, which is where it starts.
    t.Equal("from an object that is gone", Walk(world, self, Next(kAnyObject), 0, 99), "1 6 8 end 8");

    // Without an explicit destination the stack object is the cursor.
    Node first = Operands(0x1f);
    first.onTrue = 1;
    t.Equal("the stack object as the cursor",
            world.Run(self, {first, Expression(Temp(0), kExprAssign, StackObjectId(), kTrue)}, 1), "true");
    t.Equal("the stack object after the first", self.mTemps[0], 6);
}

void ObjectsByValue(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (int i = 2; i <= 6; ++i) {
        SimObject &other = world.AddObject();
        other.mAttributes[kCategoryAttribute] = static_cast<int16_t>(i % 2 ? 40 : 41);
        other.mAttributes[20] = static_cast<int16_t>(i * 10);
        other.mOwnerId = static_cast<int16_t>(i / 3);
    }
    t.Equal("an attribute of one value", Walk(world, self, Next(kAnyObject, kWithAttribute, 20, 50)), "5 end 5");
    t.Equal("a value nobody has", Walk(world, self, Next(kAnyObject, kWithAttribute, 20, 51)), "end 0");
    t.Equal("the category of parameter 0", Walk(world, self, Next(kOfCategoryParam), 0, 0, {41}), "2 4 6 end 6");
    self.mTemps[0] = 40;
    t.Equal("the category of temp 0", Walk(world, self, Next(kOfCategoryTemp)), "3 5 end 5");
    self.mTemps[0] = 1;
    t.Equal("the owner in temp 0", Walk(world, self, Next(kOwnedBy)), "3 4 5 end 5");
    t.Equal("no portal", Walk(world, self, Next(kPortals)), "end 0");
    static_cast<SimObject *>(world.mObjectTable.FindObject(3))->mAttributes[0x4c] = 1;
    static_cast<SimObject *>(world.mObjectTable.FindObject(5))->mAttributes[0x4d] = 2;
    t.Equal("portals of either kind", Walk(world, self, Next(kPortals)), "3 5 end 5");
    t.Equal("never anything", Walk(world, self, Next(kNothing)), "end 0");
    t.Equal("no such kind", Walk(world, self, Next(0x7f)), "error 0x1e");
    t.Equal("a cursor that cannot be written",
            world.Run(self, Operands(0x1f).Byte(4, 0x80).Byte(5, kLiteral)), "error 0x13");
}

void ObjectsByDefinition(Test &t)
{
    SimWorld world;
    SimSelector &sofa = world.AddDefinition(0x10020), &lamp = world.AddDefinition(0x20030);
    SimObject &self = world.AddObject(sofa); // 1
    world.AddObject(lamp);                   // 2
    world.AddObject(sofa).mFlags = kDeleted; // 3
    world.AddObject(sofa);                   // 4
    world.AddObject(lamp);                   // 5
    t.Equal("sofas", Walk(world, self, Next(kOfDefinition).Dword(0, sofa.mGuid)), "1 4 end 0");
    t.Equal("lamps", Walk(world, self, Next(kOfDefinition).Dword(0, lamp.mGuid)), "2 5 end 0");
    t.Equal("of an unknown definition", Walk(world, self, Next(kOfDefinition).Dword(0, 0x999)), "end 0");
    self.mTemps[0] = 0x30;
    self.mTemps[1] = 2;
    t.Equal("the definition in temps 0 and 1", Walk(world, self, Next(kOfDefinitionTemps)), "2 5 end 0");
    lamp.mDefinition.mFields[0x1c] = 1;
    t.Equal("those ghosts may haunt", Walk(world, self, Next(kHauntable)), "2 5 end 5");
    lamp.mDefinition.mFields[0x2f] = 6;
    sofa.mDefinition.mFields[0x2f] = 7;
    self.mTemps[0] = 7;
    t.Equal("those wanted for 7", Walk(world, self, Next(kWanted)), "1 4 end 4");

    // The definitions themselves: the cursor counts them, their GUID goes to temps 2 and 3.
    sofa.mDefinition.mFields[0x4b] = 3;
    sofa.mDefinition.mFields[0x4c] = 1;
    lamp.mDefinition.mFields[0x4b] = 3;
    lamp.mDefinition.mFields[0x4c] = 2;
    world.AddDefinition(0x30040).mDefinition.mFields[0x4b] = 4;
    self.mTemps[0] = 3;
    self.mTemps[1] = -1;
    t.Equal("definitions of category 3", Walk(world, self, Next(kDefinitions)), "1 2 end 2");
    t.Equal("the last GUID's low word", self.mTemps[2], 0x30);
    t.Equal("the last GUID's high word", self.mTemps[3], 2);
    self.mTemps[1] = 2;
    t.Equal("and of subcategory 2", Walk(world, self, Next(kDefinitions)), "2 end 2");
    self.mTemps[0] = -1;
    t.Equal("of any category", Walk(world, self, Next(kDefinitions)), "1 2 3 end 3");
}

void PeopleOfTheLot(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (const int species : {0, 1, 2, 3, 0}) world.AddPerson().mPerson.mData[kSpecies] = static_cast<uint16_t>(species);
    world.AddObject(); // 7
    t.Equal("things", Walk(world, self, Next(kThings)), "1 7 end 7");
    t.Equal("everybody", Walk(world, self, Next(kPeople)), "2 3 4 5 6 end 0");
    t.Equal("humans", Walk(world, self, Next(kHumans)), "2 6 end 0");
    t.Equal("pets", Walk(world, self, Next(kPets)), "3 4 5 end 0");
    t.Equal("dogs", Walk(world, self, Next(kDogs)), "3 4 end 0");
    t.Equal("big dogs", Walk(world, self, Next(kBigDogs)), "3 end 0");
    t.Equal("small dogs", Walk(world, self, Next(kSmallDogs)), "4 end 0");
    t.Equal("cats", Walk(world, self, Next(kCats)), "5 end 0");
    static_cast<SimObject *>(world.mObjectTable.FindObject(6))->mFlags = kHidden;
    t.Equal("humans to be seen", Walk(world, self, Next(kHumans)), "2 end 0");
}

void StackObjectQuestions(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &person = world.AddPerson(), &gone = world.AddObject();
    gone.mFlags = kDeleted;
    world.AddNeighbor(31, person.mSelector);
    world.AddNeighbor(32, person.mSelector).mRetired = true;
    const auto ask = [&](uint8_t kind, int stackObject) { return world.Run(self, Next(kind), stackObject); };
    t.Equal("an object exists", ask(kObjectExists, self.mId), "true");
    t.Equal("a deleted one does not", ask(kObjectExists, gone.mId), "false");
    t.Equal("nothing does not", ask(kObjectExists, 0), "false");
    t.Equal("a person is one", ask(kIsPerson, person.mId), "true");
    t.Equal("a thing is none", ask(kIsPerson, self.mId), "false");
    t.Equal("a deleted object is none", ask(kIsPerson, gone.mId), "false");
    t.Equal("a neighbour exists", ask(kNeighborExists, 31), "true");
    t.Equal("a retired one does not", ask(kNeighborExists, 32), "false");
    t.Equal("a stranger does not", ask(kNeighborExists, 33), "false");
    t.Equal("the cursor stays", self.mTemps[kCursor], 0);
}

void ObjectGroups(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (int i = 2; i <= 6; ++i) world.AddObject();
    world.mObjectTable.mGroups.push_back(Hold(new cTSObjectGroup));
    for (const int member : {5, 2, 4, 6, 3})
        world.mObjectTable.mGroups[0]->AddMember(static_cast<int16_t>(member));
    self.mTemps[0] = 2;
    t.Equal("an object of no group", Walk(world, self, Next(kGroupForward)), "end 0");
    SimObject &second = *static_cast<SimObject *>(world.mObjectTable.FindObject(2));
    second.mGroupIndex = 0;
    t.Equal("the members in order", Walk(world, self, Next(kGroupForward)), "5 2 4 6 3 end 0");
    // ORIGINAL-BUG: the walk back passes over every other member.
    t.Equal("the members backwards", Walk(world, self, Next(kGroupBackward)), "3 4 5 end 0");
    static_cast<SimObject *>(world.mObjectTable.FindObject(4))->mFlags = kHidden;
    t.Equal("without a hidden one", Walk(world, self, Next(kGroupForward)), "5 2 6 3 end 0");
    self.mTemps[0] = 99;
    t.Equal("the group of nothing", Walk(world, self, Next(kGroupForward), 0, 5), "end 0");
}

// ---- the neighbourhood ----

void Neighbors(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    const int kSpeciesOf[] = {0, 1, 2, 3, 0};
    for (int i = 0; i < 5; ++i) {
        SimSelector &character = world.AddDefinition(0x500 + i);
        SimNeighbor &neighbor = world.AddNeighbor(static_cast<int16_t>(10 * (i + 1)), character);
        neighbor.mData[kSpecies] = static_cast<uint16_t>(kSpeciesOf[i]);
        neighbor.mData[kFamily] = static_cast<uint16_t>(i / 2);
        neighbor.mData[kGuidLow] = static_cast<uint16_t>(character.mGuid);
    }
    t.Equal("humans", Walk(world, self, Next(kHumanNeighbors)), "10 50 end 0");
    t.Equal("everybody", Walk(world, self, Next(kNeighbors)), "10 20 30 40 50 end 0");
    t.Equal("pets", Walk(world, self, Next(kPetNeighbors)), "20 30 40 end 0");
    t.Equal("dogs", Walk(world, self, Next(kDogNeighbors)), "20 30 end 0");
    t.Equal("cats", Walk(world, self, Next(kCatNeighbors)), "40 end 0");
    self.mTemps[0] = 1;
    t.Equal("family 1", Walk(world, self, Next(kOfFamily)), "30 40 end 0");

    world.mDefinitions.mSelectors[4]->mDefinition.mFields[9] = 2; // the character of neighbour 40
    t.Equal("the one with this GUID", Walk(world, self, Next(kNeighborOfDefinition).Dword(0, 0x503)), "40 end 0");

    // Two of them are on the lot; one is hidden there.
    SimObject &visitor = world.AddObject(*world.mDefinitions.mSelectors[1], true); // neighbour 10
    SimObject &hidden = world.AddObject(*world.mDefinitions.mSelectors[5], true);  // neighbour 50
    hidden.mFlags = kHidden;
    t.Equal("humans who are not hidden", Walk(world, self, Next(kHumanNeighbors)), "10 end 0");
    self.mTemps[kCursor] = 10;
    t.Equal("the Sim of neighbour 10", world.Run(self, Next(kObjectOfNeighbor)), "true");
    t.Equal("is the visitor", self.mTemps[kCursor], static_cast<int16_t>(visitor.mId));
    self.mTemps[kCursor] = 20;
    t.Equal("the Sim of neighbour 20", world.Run(self, Next(kObjectOfNeighbor)), "true");
    t.Equal("is not on the lot", self.mTemps[kCursor], 0);
    self.mTemps[kCursor] = 11;
    t.Equal("the Sim of no neighbour", world.Run(self, Next(kObjectOfNeighbor)), "error 0x37");
}

void FamilyTies(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    // 1 and 2 are the parents of 3, 4 and 5; 6 is a stranger; 7 is the child of 1 alone.
    for (int16_t id = 1; id <= 7; ++id) world.AddNeighbor(id, world.AddDefinition(0x600 + id));
    cTSFamilyRelationshipArray &ties = *world.mFamilyTies;
    ties.Relate(1, 2, kFamilyTieSpouse);
    for (uint16_t child = 3; child <= 5; ++child) {
        ties.Relate(child, 1, kFamilyTieChild);
        ties.Relate(child, 2, kFamilyTieChild);
    }
    const auto of = [&](uint8_t kind, int sim) {
        self.mTemps[0] = static_cast<int16_t>(sim);
        return Walk(world, self, Next(kind));
    };
    t.Equal("the parents of 3", of(kParents, 3), "1 2 end 0");
    t.Equal("the parents of 6", of(kParents, 6), "end 0");
    t.Equal("the siblings of 4", of(kSiblings, 4), "3 5 end 0");
    t.Equal("the children of 1", of(kChildren, 1), "3 4 5 end 0");
    t.Equal("the children of 3", of(kChildren, 3), "end 0");
    t.Equal("the spouse of 1", (self.mTemps[0] = 1, world.Run(self, Next(kSpouse))), "true");
    t.Equal("is 2", self.mTemps[kCursor], 2);
    t.Equal("the spouse of 3", of(kSpouse, 3), "end 0");
    for (const uint8_t kind : {kParents, kSiblings, kChildren, kSpouse})
        t.Equal("the family of nobody, kind " + std::to_string(kind), of(kind, 99), "error 0x77");
    // A retired Sim is no longer walked to.
    world.mNeighbors.mNeighbors[1]->mRetired = true;
    world.mNeighbors.mNeighbors[4]->mRetired = true;
    t.Equal("one parent is retired", of(kParents, 3), "end 1");
    t.Equal("one child is retired", of(kChildren, 2), "3 5 end 0");
}

void Relationships(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (int16_t id = 1; id <= 5; ++id) world.AddNeighbor(id, world.AddDefinition(0x700 + id));
    // What 1 thinks of the others: score, flags, family.
    cTSRelationshipTable &table = *world.mNeighbors.mNeighbors[1]->mRelationships;
    const int kValues[][5] = {{2, 40, 1, 0, 0}, {3, -20, 0x8002, 0, 1}, {4, 90, 6, 0, 2}};
    for (const auto &row : kValues) {
        table.SetValueCount(1, row[0], 4);
        for (int i = 0; i < 4; ++i) table.SetValue(row[0], i, row[i + 1]);
    }
    self.mTemps[0] = 1;
    t.Equal("relatives", Walk(world, self, Next(kRelated)), "3 4 end 0");
    self.mTemps[1] = 39;
    t.Equal("liked above 39", Walk(world, self, Next(kLiked)), "2 4 end 0");
    self.mTemps[1] = 40;
    t.Equal("liked above 40", Walk(world, self, Next(kLiked)), "4 end 0");
    self.mTemps[1] = 2;
    t.Equal("with flag 2", Walk(world, self, Next(kFlagged)), "3 4 end 0");
    t.Equal("everybody else but the ignored", Walk(world, self, Next(kNotIgnored)), "2 4 5 end 0");
    for (const uint8_t kind : {kRelated, kLiked, kFlagged, kNotIgnored}) {
        const std::string name = "kind " + std::to_string(kind);
        self.mTemps[0] = 99;
        t.Equal("of nobody, " + name, Walk(world, self, Next(kind)), "error 0x77");
        self.mTemps[0] = 5;
        world.mNeighbors.mNeighbors[5]->mHasRelationships = false;
        t.Equal("without a table, " + name, Walk(world, self, Next(kind)), "error 0x68");
        self.mTemps[0] = 1;
        world.mNeighbors.mNeighbors[5]->mHasRelationships = true;
    }
}

// Who used an object: its counters have a second value of at least temp 1.
void Users(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject(), &toy = world.AddObject();
    for (const auto &[person, uses] : {std::pair{11, 3}, {12, 1}, {13, 5}}) {
        toy.mUseCounters->SetValueCount(toy.mId, person, 2);
        toy.mUseCounters->SetValue(person, 1, uses);
    }
    toy.mUseCounters->SetValueCount(toy.mId, 14, 1);
    self.mTemps[0] = static_cast<int16_t>(toy.mId);
    self.mTemps[1] = 3;
    const std::string often = Walk(world, self, Next(kUsers)); // in the order of the hash table
    t.True("three times or more", often == "11 13 end -1" || often == "13 11 end -1");
    self.mTemps[1] = 0;
    const std::string all = Walk(world, self, Next(kUsers));
    t.Equal("at all", all.size(), std::string("11 12 13 end -1").size());
    for (const char *const user : {"11 ", "12 ", "13 "}) t.True(user, all.find(user) != std::string::npos);
    toy.mFlags = kDeleted;
    t.Equal("a deleted object", Walk(world, self, Next(kUsers)), "error 0x17");
    self.mTemps[0] = 99;
    t.Equal("no object", Walk(world, self, Next(kUsers)), "end 0");
}

} // namespace

Area SetToNextTests()
{
    return {"Set to next", {
        {"any object, and who is passed over", &AnyObject},
        {"objects by category, owner and attribute", &ObjectsByValue},
        {"objects by definition, and definitions", &ObjectsByDefinition},
        {"people and things of the lot", &PeopleOfTheLot},
        {"questions about the stack object", &StackObjectQuestions},
        {"the members of a group", &ObjectGroups},
        {"neighbours by species, family and character", &Neighbors},
        {"parents, siblings, children, spouse", &FamilyTies},
        {"neighbours by relationship", &Relationships},
        {"the users of an object", &Users},
    }};
}

} // namespace golden
