// Relationship (opcode 0x1a) and Test Object Type (opcode 0x20): what objects are to each other, and what they are.
#include "areas.h"
#include "sim_world.h"

namespace golden {
namespace {

enum RelationFlag { kFailIfTooSmall = 1, kNeighborIds = 2, kWrite = 4, kUseCounters = 8 };

Node Relationship(int variable, int flags, Operand from, Operand to, Operand value)
{
    return Operands(0x1a).Byte(0, variable).Byte(1, flags).OwnerThenId(2, from).OwnerThenId(5, to).OwnerThenId(8, value);
}

void BetweenPeople(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddPerson(), &friendly = world.AddPerson();
    SimNeighbor &me = world.AddNeighbor(21, self.mSelector);
    world.AddNeighbor(22, friendly.mSelector);
    const auto run = [&](int variable, int flags, Operand value) {
        return world.Run(self, Relationship(variable, flags, Literal(self.mId), Literal(friendly.mId), value));
    };
    t.Equal("nothing is known yet", run(0, kFailIfTooSmall, Temp(0)), "false");
    t.Equal("nobody was changed for a question", me.mRelationships->GetValueCount(22), 0);
    t.Equal("write the third value", run(2, kWrite, Literal(-45)), "true");
    t.Equal("three values now", me.mRelationships->GetValueCount(22), 3);
    t.Equal("the first is zero", static_cast<int32_t>(me.mRelationships->GetValue(22, 0)), 0);
    t.Equal("the third", static_cast<int32_t>(me.mRelationships->GetValue(22, 2)), -45);
    t.Equal("read it", run(2, 0, Temp(3)), "true");
    t.Equal("the value read", self.mTemps[3], -45);
    t.Equal("a fourth, made on the way", run(3, 0, Temp(3)), "true");
    t.Equal("is zero", self.mTemps[3], 0);
    t.Equal("four values", me.mRelationships->GetValueCount(22), 4);
    t.Equal("read into a literal", run(0, 0, Literal(1)), "error 0x13");
    t.Equal("the other's feelings are not known",
            world.mNeighbors.mNeighbors[22]->mRelationships->GetValueCount(21), 0);
}

void BetweenNeighbors(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddObject();
    for (const int id : {31, 32}) world.AddNeighbor(id, world.AddDefinition(0x300 + id));
    self.mTemps[0] = 31;
    self.mTemps[1] = 32;
    t.Equal("write", world.Run(self, Relationship(0, kNeighborIds | kWrite, Temp(0), Temp(1), Literal(77))), "true");
    t.Equal("written", world.mNeighbors.mNeighbors[31]->mRelationships->GetValue(32, 0), 77);
    t.Equal("both families are saved", world.mNeighbors.mChanged, "31 32 ");
    t.Equal("a stranger", world.Run(self, Relationship(0, kNeighborIds, Temp(0), Literal(33), Temp(2))), "error 0x1c");
    world.mNeighbors.mNeighbors[31]->mHasRelationships = false;
    t.Equal("a Sim without a table", world.Run(self, Relationship(0, kNeighborIds, Temp(0), Temp(1), Temp(2))),
            "error 0x68");
}

// Between a thing and a person the thing keeps the values, by the person's object id.
void WithThings(Test &t)
{
    SimWorld world;
    SimObject &self = world.AddPerson(), &toy = world.AddObject();
    t.Equal("the toy remembers me",
            world.Run(self, Relationship(1, kWrite, Literal(toy.mId), Literal(self.mId), Literal(8))),
            "true");
    t.Equal("by my id", toy.mUseCounters->GetValue(self.mId, 1), 8);
    t.Equal("its counters by any number",
            world.Run(self, Relationship(1, kWrite | kUseCounters, Literal(toy.mId), Literal(500), Literal(9))), "true");
    t.Equal("by that number", toy.mUseCounters->GetValue(500, 1), 9);
    t.Equal("nothing remembers nobody", world.Run(self, Relationship(0, 0, Literal(9), Literal(self.mId), Temp(0))),
            "error 0x17");
    t.Equal("nor is anybody known to nothing",
            world.Run(self, Relationship(0, 0, Literal(self.mId), Literal(9), Temp(0))),
            "error 0x17");
    t.Equal("the counters of nothing", world.Run(self, Relationship(0, kUseCounters, Literal(9), Literal(1), Temp(0))),
            "error 0x17");
}

Node TestType(uint32_t guid, Operand object, int mode)
{
    return Operands(0x20).Dword(0, guid).Word(4, object.id).Byte(6, object.owner).Byte(7, mode);
}

void ObjectTypes(Test &t)
{
    enum Mode { kExact = 0, kOriginal = 1, kNeighbor = 2, kReturnGuid = 4 };
    SimWorld world;
    SimSelector &sofa = world.AddDefinition(0x30001), &copy = world.AddDefinition(0x30002),
                &part = world.AddDefinition(0x30003);
    copy.mRecord = &sofa;
    part.mMaster = &sofa;
    SimObject &self = world.AddObject(sofa), &copied = world.AddObject(copy), &tile = world.AddObject(part);
    world.AddNeighbor(44, copy);
    const auto is = [&](uint32_t guid, int object, int mode) {
        return world.Run(self, TestType(guid, Literal(object), mode));
    };
    t.Equal("a sofa is a sofa", is(0x30001, self.mId, kExact), "true");
    t.Equal("a sofa is no copy", is(0x30002, self.mId, kExact), "false");
    t.Equal("a copy is a copy", is(0x30002, copied.mId, kExact), "true");
    t.Equal("a copy is not itself a sofa", is(0x30001, copied.mId, kExact), "false");
    t.Equal("a copy was made from a sofa", is(0x30001, copied.mId, kOriginal), "true");
    t.Equal("a part belongs to its lead", is(0x30001, tile.mId, kExact), "true");
    t.Equal("a part is one itself", is(0x30003, tile.mId, kExact), "true");
    t.Equal("nothing is no sofa", is(0x30001, 99, kExact), "false");
    t.Equal("a neighbour's character", is(0x30002, 44, kNeighbor), "true");
    t.Equal("no neighbour", is(0x30002, 45, kNeighbor), "false");

    t.Equal("the GUID of a type", is(0x30002, 0, kReturnGuid), "true");
    t.Equal("its low word", self.mTemps[0], 2);
    t.Equal("its high word", self.mTemps[1], 3);
    t.Equal("the object keeps it", Hex(self.mInventoryGuid), "0x00030002");
    t.Equal("the GUID of an unknown type", is(0x99999, 0, kReturnGuid), "false");
    t.Equal("the object still keeps the last", Hex(self.mInventoryGuid), "0x00030002");

    // One GUID stands for the type in the object's inventory entry.
    const int32_t kept = 0x30003;
    std::memcpy(&self.mInventoryEntry[10], &kept, sizeof kept);
    t.Equal("the type of the inventory entry", is(0x4c7cab2b, tile.mId, kExact), "true");
    t.Equal("another object", is(0x4c7cab2b, self.mId, kExact), "false");
}

} // namespace

Area RelationTests()
{
    return {"Relationships and types", {
        {"between two people of the lot", &BetweenPeople},
        {"between neighbours by id", &BetweenNeighbors},
        {"between people and things", &WithThings},
        {"what type an object is", &ObjectTypes},
    }};
}

} // namespace golden
