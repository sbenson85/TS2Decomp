// Wants and fears: the definitions and tree nodes read from property sets, instances matched against events and locked
// or fulfilled, their records of every age, and the memories a Sim keeps of them.
#include "areas.h"
#include "fakes.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "ifaces/cITSWantInstance.h"
#include "ifaces/cITSWantSimulatorStub.h"
#include "rz/cRZString.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantSimulator.h"
#include "game/vtable.h"

#include <new>
#include <string>
#include <vector>

namespace golden {
namespace {

// The want simulator as instances and memory stores see it: the definitions and the clock.
class WantService final : public Refusing<ifaces::cITSWantSimulatorStub, WantService> {
public:
    void *GetWantDefinition(uint32_t guid) override
    {
        const auto found = mDefinitions.find(guid);
        return found == mDefinitions.end() ? nullptr : static_cast<cITSWantDefinition *>(found->second.get());
    }
    uint32_t GetTick() override { return mTick; }
    void vf1_cITSWantSimulator() override {} // AddRef, as the globals hold it
    void vf2_cITSWantSimulator() override {} // Release

    cTSWantDefinition &Define(uint32_t guid, int32_t score, int32_t influence, uint32_t compare = 1)
    {
        Counted<cTSWantDefinition> &made = mDefinitions[guid];
        made = Hold(new cTSWantDefinition);
        made->mId = guid;
        made->mScore = score;
        made->mInfluence = influence;
        made->mIntegerOperator = compare;
        return *made;
    }

    std::map<uint32_t, Counted<cTSWantDefinition>> mDefinitions;
    uint32_t mTick = 100;
};

struct World {
    World()
    {
        world.Globals().SetWantFearService(static_cast<ifaces::cITSWantSimulatorStub<WantService> *>(&wants));
    }
    WantService wants;
    ModelWorld world;
};

WantInstanceParam Param(uint32_t kind, uint32_t value, int16_t extra)
{
    WantInstanceParam param{};
    param.kind = kind;
    param.value = value;
    param.extra = extra;
    return param;
}

Counted<cTSWantInstance> Want(int16_t sim, uint32_t guid, uint32_t kind = 0, uint32_t value = 0, int16_t extra = 0)
{
    const WantInstanceParam param = Param(kind, value, extra);
    return Hold(new cTSWantInstance(sim, guid, &param, nullptr, nullptr));
}

// A property set made of names and values.
class Properties {
public:
    Properties &Number(const char *name, uint32_t value)
    {
        gz::AnyUint32 any(value);
        return Put(name, &any);
    }
    Properties &Signed(const char *name, int32_t value)
    {
        gz::AnySint32 any(value);
        return Put(name, &any);
    }
    Properties &Flag(const char *name, bool value)
    {
        gz::AnyBoolean any(value);
        return Put(name, &any);
    }
    Properties &Text(const char *name, const char *value)
    {
        cRZString text(value);
        gz::AnyString any;
        any.mString = &text;
        any.mString->AddRef();
        Put(name, &any);
        return *this;
    }
    cIGZPropertySetString *Set() { return &mSet; }

private:
    Properties &Put(const char *name, cIGZAny *value)
    {
        const GZServiceString key(name);
        mSet.SetProperty(&key, value);
        return *this;
    }
    cGZPropertySetString mSet;
};

void DefinitionFromProperties(Test &t)
{
    World w;
    const Counted<cTSWantDefinition> made = Hold(new cTSWantDefinition);
    Properties p;
    p.Number("id", 77).Signed("score", -500).Signed("influence", 3).Flag("eventRequiresObject", true);
    made->ReadProperties(p.Set());
    t.Equal("the id", made->GetId(), 77u);
    t.Equal("the score", made->GetScore(), -500);
    t.Equal("the influence", made->GetInfluence(), 3);
    t.Equal("a negative score is a fear", made->IsFear(), 1);
    t.Equal("needs an object", made->GetObjectType(), 2u);

    const Counted<cTSWantDefinition> other = Hold(new cTSWantDefinition);
    Properties q;
    q.Signed("score", -5).Flag("isFear", false).Flag("eventRequiresSim", true);
    other->ReadProperties(q.Set());
    t.Equal("said not to be a fear", other->IsFear(), 0);
    t.Equal("needs a Sim", other->GetObjectType(), 1u);
}

void NodeFromProperties(Test &t)
{
    World w;
    const Counted<cTSWantNode> plain = Hold(new cTSWantNode);
    Properties p;
    p.Number("id", 4).Number("wantID", 900).Number("subjectType", 4).Signed("lifetime", 2).Signed("adFrequency", 3)
        .Number("objectField", 5).Number("integerField", 6).Signed("scoreOverride", 1234).Flag("visible", true)
        .Signed("relationshipMin", -10).Signed("relationshipMax", 10);
    plain->SetProperties(p.Set());
    t.Equal("the node id", plain->GetNodeId(), 4u);
    t.Equal("the subject type", plain->GetSubjectType(), 4u);
    t.Equal("lifetime in seconds", plain->GetLifetime(), 7200);
    t.Equal("ad frequency in seconds", plain->GetAdFrequency(), 10800);
    t.Equal("object", plain->GetObjectField(), 5u);
    t.Equal("integer", plain->GetIntegerField(), 6u);
    t.Equal("the override is the score", plain->GetScore(), 1234);
    int32_t least = 0, most = 0;
    t.Equal("a relationship range", plain->GetRelationshipRange(&least, &most), true);
    t.Equal("from", least, -10);
    t.Equal("to", most, 10);
    t.Equal("no mood range", plain->GetMoodRange(&least, &most), false);
}

void RegeneratingNodes(Test &t)
{
    World w;
    const auto made = [](Properties &p) {
        Counted<cTSWantNode> node = Hold(new cTSWantNode);
        node->SetProperties(p.Set());
        return node;
    };
    Properties flag, number, negative;
    flag.Flag("regeneration", true).Signed("lifetime", 1);
    number.Number("regeneration", 0).Signed("lifetime", 1).Signed("adFrequency", 4);
    negative.Number("regeneration", 0x80000000).Signed("lifetime", 1);
    const Counted<cTSWantNode> a = made(flag), b = made(number), c = made(negative);
    t.Equal("regenerates", a->Regenerates(), 1);
    t.Equal("comes back each lifetime", a->GetAdFrequency(), 3600);
    t.Equal("and never expires", a->GetLifetime(), 0);
    t.Equal("a number 0 counts as on", b->Regenerates(), 1);
    t.Equal("its own frequency", b->GetAdFrequency(), 14400);
    t.Equal("keeps its lifetime", b->GetLifetime(), 3600);
    t.Equal("a number with the top bit is off", c->Regenerates(), 0);
    t.Equal("expires", c->GetLifetime(), 3600);
}

void NodeTree(Test &t)
{
    World w;
    const Counted<cTSWantNode> root = Hold(new cTSWantNode), child = Hold(new cTSWantNode),
                               grandchild = Hold(new cTSWantNode);
    root->AddChild(child.get());
    child->SetParent(root.get());
    child->AddChild(grandchild.get());
    grandchild->SetParent(child.get());
    t.Equal("the root's depth", root->GetDepth(), 0);
    t.Equal("the child's", child->GetDepth(), 1);
    t.Equal("the grandchild's", grandchild->GetDepth(), 2);
    t.Equal("children", root->GetChildren()->size(), size_t{1});
    root->RemoveChild(grandchild.get());
    t.Equal("removing no child", root->GetChildren()->size(), size_t{1});
    root->Detach();
    t.Equal("detached", root->GetChildren()->size(), size_t{0});
    t.Equal("all the way down", grandchild->GetParent() == nullptr, true);
    t.Equal("held only by us", grandchild->mRefCount, 1);
    t.Equal("so is the root", root->mRefCount, 1);
}

void IntegerComparisons(Test &t)
{
    // value against operand, for the operators 1 to 5 and one that is none.
    const auto row = [](int32_t value, int32_t operand) {
        std::string s;
        for (uint32_t op = 1; op <= 6; ++op) s += WantCompareIntegers(op, value, operand) ? '1' : '0';
        return s;
    };
    t.Equal("equal", row(5, 5), "100111");
    t.Equal("below", row(-5, 5), "010101");
    t.Equal("above", row(9, 5), "001011");
}

void NodeMatching(Test &t)
{
    World w;
    w.wants.Define(1, 0, 0, 5); // at least
    const auto node = [](uint32_t subjectType, uint32_t object, uint32_t integer) {
        Counted<cTSWantNode> made = Hold(new cTSWantNode);
        Properties p;
        p.Number("wantID", 1).Number("subjectType", subjectType).Number("objectField", object).Number("integerField",
                                                                                                   integer);
        made->SetProperties(p.Set());
        return made;
    };
    const auto matches = [](cTSWantNode &n, uint32_t id, int16_t integer, uint32_t guid = 1) {
        const Counted<cTSWantInstance> want = Want(2, guid, 2, id, integer);
        return n.Matches(static_cast<cITSWantInstance *>(want.get()));
    };
    t.Equal("another want", matches(*node(0, 0, 0), 0, 0, 2), false);
    t.Equal("at least 3: 4", matches(*node(0, 0, 3), 0, 4), true);
    t.Equal("at least 3: 2", matches(*node(0, 0, 3), 0, 2), false);
    t.Equal("an object: the same", matches(*node(2, 8, 0), 8, 0), true);
    t.Equal("an object: another", matches(*node(2, 8, 0), 9, 0), false);
    t.Equal("an object: none given", matches(*node(2, 8, 0), 0, 0), true);
    t.Equal("a type 4 subject compares 16 bits", matches(*node(4, 8, 0), 0x10008, 0), true);
    t.Equal("a type 5 subject compares all", matches(*node(5, 8, 0), 0x10008, 0), false);
    t.Equal("type 5 with no object wants the integer exactly", matches(*node(5, 0, 3), 8, 4), false);
    t.Equal("a subject type of 6 is ignored", matches(*node(6, 0, 3), 8, 4), true);
}

void EventMatching(Test &t)
{
    World w;
    w.wants.Define(1, 0, 0, 5); // at least
    const auto match = [](cTSWantInstance &want, uint32_t kind, uint32_t value, int16_t extra, int16_t sim = 3) {
        const Counted<cTSWantInstance> event = Want(sim, 1, kind, value, extra);
        return want.MatchesEvent(event.get());
    };
    const Counted<cTSWantInstance> count = Want(3, 1, 0, 0, 4), sim = Want(3, 1, 1, 7, 2), thing = Want(3, 1, 2, 500, 1),
                                   skill = Want(3, 1, 4, 2, 5), any = Want(3, 1, 5, 0, 0);
    t.Equal("enough", match(*count, 0, 0, 5), true);
    t.Equal("too few", match(*count, 0, 0, 3), false);
    t.Equal("another Sim's event", match(*count, 0, 0, 5, 4), false);
    t.Equal("with the right Sim", match(*sim, 1, 7, 2), true);
    t.Equal("with another", match(*sim, 1, 8, 9), false);
    t.Equal("an object", match(*thing, 2, 500, 1), true);
    t.Equal("another object", match(*thing, 2, 501, 1), false);
    t.Equal("no object said", match(*thing, 2, 0, 1), true);
    t.Equal("a skill at its level", match(*skill, 4, 2, 5), true);
    t.Equal("another level", match(*skill, 4, 2, 6), false);
    t.Equal("another skill", match(*skill, 4, 3, 5), false);
    t.Equal("any at all", match(*any, 5, 99, 12), true);
}

void EqualAndMoreGeneral(Test &t)
{
    World w;
    const Counted<cTSWantInstance> general = Want(3, 1, 2, 0, 0), special = Want(3, 1, 2, 40, 2),
                                   same = Want(3, 1, 2, 40, 2), other = Want(4, 1, 2, 40, 2),
                                   low = Want(3, 1, 1, 0x10007, 1), high = Want(3, 1, 1, 7, 1);
    t.Equal("the same", special->Equals(same.get()), true);
    t.Equal("another Sim", special->Equals(other.get()), false);
    t.Equal("a Sim is compared by 16 bits", low->Equals(high.get()), true);
    t.Equal("general", general->IsMoreGeneralThan(special.get()), true);
    t.Equal("not the other way", special->IsMoreGeneralThan(general.get()), false);
    t.Equal("not than itself", special->IsMoreGeneralThan(same.get()), false);
    t.Equal("another kind", general->IsMoreGeneralThan(low.get()), false);
}

void ScoresFromDefinitionsAndNodes(Test &t)
{
    World w;
    w.wants.Define(1, 300, 4);
    const Counted<cTSWantInstance> known = Want(3, 1), unknown = Want(3, 2);
    t.Equal("the definition's score", known->GetScore(), 300);
    t.Equal("its influence", known->GetInfluence(), 4);
    t.Equal("an unknown want scores nothing", unknown->GetScore(), 0);
    const Counted<cTSWantNode> node = Hold(new cTSWantNode);
    Properties p;
    p.Number("wantID", 1).Signed("scoreOverride", 75);
    node->SetProperties(p.Set());
    const WantInstanceParam param = Param(0, 0, 0);
    const Counted<cTSWantInstance> fromNode = Hold(new cTSWantInstance(3, 1, &param, node.get(), known.get()));
    t.Equal("the node's score", fromNode->GetScore(), 75);
    t.Equal("the definition's influence", fromNode->GetInfluence(), 4);
    t.Equal("holds its node", node->mRefCount, 2);
    t.Equal("holds its parent", known->mRefCount, 2);
    t.Equal("its parent", fromNode->GetParentInstance() == known.get(), true);
    fromNode->ClearParentInstance();
    t.Equal("let go", known->mRefCount, 1);
}

std::string State(cTSWantInstance &w)
{
    return std::string(w.IsLocked() ? "L" : "-") + (w.IsFulfilled() ? "F" : "-") + (w.IsTransient() ? "T" : "-") +
           std::to_string(w.GetCheckState());
}

void LockFulfilAndCheck(Test &t)
{
    World w;
    const Counted<cTSWantInstance> want = Want(3, 1);
    t.Equal("new", State(*want), "---0");
    want->SetLocked(true);
    t.Equal("locked", State(*want), "L--0");
    want->SetFulfilled(true);
    t.Equal("and done", State(*want), "LF-0");
    want->SetCheckState(1);
    t.Equal("checked and passed", State(*want), "LF-1");
    want->SetCheckState(2);
    t.Equal("checked and failed", State(*want), "LF-2");
    want->SetCheckState(0);
    want->SetTransient(true);
    want->SetLocked(false);
    t.Equal("unlocked", State(*want), "-FT0");
    want->SetFulfilled(false);
    want->SetTransient(false);
    t.Equal("cleared", State(*want), "---0");
}

void InstanceRecord(Test &t)
{
    World w;
    for (uint32_t kind = 0; kind <= 6; ++kind) {
        const Counted<cTSWantInstance> original = Want(5, 9, kind, 1234, -6), loaded = Want(0, 0);
        original->SetId(42);
        original->SetScore(-70);
        original->SetInfluence(8);
        original->SetLocked(true);
        const Bytes bytes = Saved(*original);
        const std::string name = "kind " + std::to_string(kind) + ": ";
        t.True(name + "Read", Load(*loaded, bytes));
        t.True(name + "the same record again", Saved(*loaded) == bytes);
        t.Equal(name + "the id", loaded->GetId(), 42u);
        t.Equal(name + "the score", loaded->GetScore(), -70);
        t.Equal(name + "the lock", loaded->IsLocked(), true);
        t.Equal(name + "the value", loaded->GetParam()->value, kind == 0 ? 0u : 1234u);
    }
}

void OldInstanceRecords(Test &t)
{
    World w;
    w.wants.Define(9, 111, 2);
    const auto record = [](uint32_t version, std::initializer_list<uint8_t> tail) {
        Bytes bytes = Words({version});
        for (const uint8_t b : {5, 0, 9, 0, 0, 0}) bytes.push_back(b); // Sim 5, want 9
        bytes.insert(bytes.end(), tail);
        return bytes;
    };
    // Version 3 and earlier halve the id in the file; no score or influence: the definition's.
    const Counted<cTSWantInstance> old = Want(0, 0);
    t.Equal("version 1 read", Load(*old, record(1, {2, 40, 0, 0, 0, 21, 0, 0, 0})), true);
    t.Equal("its Sim", old->GetSimId(), 5);
    t.Equal("its object", old->GetParamGuid(), 40u);
    t.Equal("the id doubled", old->GetId(), 42u);
    t.Equal("the definition's score", old->GetScore(), 111);
    t.Equal("the definition's influence", old->GetInfluence(), 2);
    const Counted<cTSWantInstance> career = Want(0, 0);
    // Version 2 to 9 keep a career as a small number.
    t.Equal("version 5 read", Load(*career, record(5, {6, 3, 0, 2, 0, 7, 0, 0, 0, 1})), true);
    t.Equal("the career's object", career->GetParam()->value, 0x505fdbc6u);
    t.Equal("the level", career->GetParam()->extra, 2);
    t.Equal("locked", career->IsLocked(), true);
    const Counted<cTSWantInstance> newer = Want(0, 0);
    t.Equal("a version that is not yet", Load(*newer, Words({11})), false);
}

// The store of a Sim's memories and its clock.
struct Store {
    Store()
    {
        store.Construct();
        store.SyncTick();
    }
    ~Store() { store.Destruct(); }
    union { WantMemoryStore store; }; // made and unmade by the two calls, as the simulator does
};

void Remember(Store &s, cTSWantInstance &want)
{
    s.store.AddMemory(As<ifaces::cITSWantInstance>(static_cast<cITSWantInstance *>(&want)));
}

std::string Ids(MemoryList &list)
{
    std::string ids;
    for (MemoryNode *node = list.head->next; node != list.head; node = node->next)
        ids += std::to_string(As<cITSWantInstance>(node->memory)->GetId()) + " ";
    return ids;
}

std::string All(Store &s, bool everything)
{
    MemoryList list;
    s.store.CollectMemories(&list, everything);
    return Ids(list);
}

void MemoriesNumberedByTicks(Test &t)
{
    World w;
    Store s;
    const Counted<cTSWantInstance> first = Want(3, 1), second = Want(3, 2), third = Want(3, 1), old = Want(3, 1);
    w.wants.mTick += 50;
    Remember(s, *first);
    Remember(s, *second); // the same tick: still one higher
    w.wants.mTick += 7;
    Remember(s, *third);
    old->SetId(500);
    Remember(s, *old);
    t.Equal("by the ticks between", first->GetId(), 50u);
    t.Equal("at least one higher", second->GetId(), 51u);
    t.Equal("later", third->GetId(), 58u);
    t.Equal("an id it has lifts the counter", s.store.nextId, 500);
    t.Equal("by guid, in order", All(s, true), "50 58 500 51 ");
    MemoryList ones;
    s.store.CollectMemoriesForGuid(2, &ones);
    t.Equal("one guid", Ids(ones), "51 ");
    w.wants.mTick += 10;
    t.Equal("advancing", s.store.AdvanceToTick(), 510);
    s.store.RestartIds(3);
    t.Equal("restarted", s.store.nextId, 3);
}

void TransientMemories(Test &t)
{
    World w;
    Store s;
    const Counted<cTSWantInstance> kept = Want(3, 1), passing = Want(3, 1);
    Remember(s, *kept);
    Remember(s, *passing);
    passing->SetTransient(true);
    t.Equal("all", All(s, true), "1 2 ");
    t.Equal("those that last", All(s, false), "1 ");
    t.Equal("held by the store and by us", passing->mRefCount, 2);
}

void MemoriesMatchingANode(Test &t)
{
    World w;
    w.wants.Define(1, 0, 0, 1); // equal
    Store s;
    const Counted<cTSWantInstance> a = Want(3, 1, 2, 8, 0), b = Want(3, 1, 2, 9, 0), c = Want(3, 1, 2, 8, 0),
                                   d = Want(3, 2, 2, 8, 0);
    for (const Counted<cTSWantInstance> *each : {&a, &b, &c, &d}) Remember(s, **each);
    c->SetTransient(true);
    const Counted<cTSWantNode> node = Hold(new cTSWantNode);
    Properties p;
    p.Number("wantID", 1).Number("subjectType", 2).Number("objectField", 8);
    node->SetProperties(p.Set());
    MemoryList matching;
    s.store.CollectMemoriesForNode(node.get(), &matching);
    std::string ids;
    for (MemoryNode *n = matching.head->next; n != matching.head; n = n->next) {
        ids += std::to_string(As<cITSWantInstance>(n->memory)->GetId()) + " ";
    }
    t.Equal("the lasting ones that match", ids, "1 ");
}

void MemoryStoreRecord(Test &t)
{
    World w;
    w.wants.Define(1, 10, 1);
    w.wants.Define(2, 20, 2);
    Store s;
    const Counted<cTSWantInstance> a = Want(3, 2, 2, 8, 0), b = Want(3, 1), dropped = Want(3, 1), lost = Want(3, 99);
    w.wants.mTick += 5;
    Remember(s, *a);
    w.wants.mTick += 5;
    Remember(s, *b);
    Remember(s, *dropped);
    Remember(s, *lost);
    dropped->SetTransient(true);
    cRZSerializableStream out(1);
    t.Equal("Write", s.store.Write(As<ifaces::cIGZOStream>(out.GetOStream())), true);
    const Bytes bytes(out.GetData(), out.GetData() + out.GetDataSize());
    t.Equal("writing drops the passing ones", dropped->mRefCount, 1);

    Store loaded;
    cRZSerializableStream in(1);
    in.GetOStream()->SetVoid(bytes.data(), static_cast<uint32_t>(bytes.size()));
    t.Equal("Read", loaded.store.Read(As<ifaces::cIGZIStream>(in.GetIStream())), true);
    t.Equal("all used", in.Remaining(), 0u);
    t.Equal("a want with no definition is not kept", All(loaded, true), "10 5 ");
    t.Equal("the counter", loaded.store.nextId, 12);
    // The loaded store goes on where the saved one stopped.
    loaded.store.SyncTick();
    w.wants.mTick += 3;
    const Counted<cTSWantInstance> later = Want(3, 1);
    Remember(loaded, *later);
    t.Equal("the next memory", later->GetId(), 15u);
    cRZSerializableStream newer(1);
    const Bytes version3 = Words({3});
    newer.GetOStream()->SetVoid(version3.data(), static_cast<uint32_t>(version3.size()));
    t.Equal("a newer record is refused", loaded.store.Read(As<ifaces::cIGZIStream>(newer.GetIStream())), false);
}

// A Sim's wants over a long stretch: each event fulfils the wants it matches, locked ones stay, the rest are replaced.
void WantsOverManyTicks(Test &t)
{
    World w;
    for (uint32_t guid = 1; guid <= 4; ++guid) w.wants.Define(guid, static_cast<int32_t>(guid) * 100, 1, 5);
    Store s;
    std::vector<Counted<cTSWantInstance>> slots;
    uint32_t next = 1;
    const auto roll = [&next] {
        const uint32_t guid = next;
        next = next % 4 + 1;
        return Want(3, guid, 0, 0, 2);
    };
    for (int i = 0; i < 3; ++i) slots.push_back(roll());
    slots[2]->SetLocked(true);
    int32_t points = 0;
    int fulfilled = 0;
    for (int tick = 1; tick <= 60; ++tick) {
        w.wants.mTick += 1;
        const Counted<cTSWantInstance> event =
            Want(3, static_cast<uint32_t>(tick % 5), 0, 0, static_cast<int16_t>(tick % 4));
        for (Counted<cTSWantInstance> &slot : slots) {
            if (slot->IsFulfilled() || !slot->MatchesEvent(event.get())) continue;
            slot->SetFulfilled(true);
            points += slot->GetScore();
            ++fulfilled;
            Remember(s, *slot);
            if (slot->IsLocked()) slot->SetFulfilled(false);
            else slot = roll();
        }
    }
    MemoryList memories;
    s.store.CollectMemories(&memories, false);
    t.Equal("wants fulfilled", fulfilled, 24);
    t.Equal("points earned", points, 6300);
    t.Equal("memories kept", memories.size, 24u);
    t.Equal("the slots now", std::to_string(slots[0]->GetGuid()) + std::to_string(slots[1]->GetGuid()) +
                                 std::to_string(slots[2]->GetGuid()),
            "213");
}

} // namespace

Area WantTests()
{
    return {"wants and memories",
            {{"a definition from its properties", &DefinitionFromProperties},
             {"a tree node from its properties", &NodeFromProperties},
             {"regenerating nodes", &RegeneratingNodes},
             {"a tree of nodes", &NodeTree},
             {"integer comparisons", &IntegerComparisons},
             {"nodes against wants", &NodeMatching},
             {"wants against events", &EventMatching},
             {"equal and more general wants", &EqualAndMoreGeneral},
             {"scores from definitions and nodes", &ScoresFromDefinitionsAndNodes},
             {"locked, fulfilled and checked", &LockFulfilAndCheck},
             {"a want through its record", &InstanceRecord},
             {"wants of old records", &OldInstanceRecords},
             {"memories numbered by ticks", &MemoriesNumberedByTicks},
             {"passing memories", &TransientMemories},
             {"memories that match a node", &MemoriesMatchingANode},
             {"memories through their record", &MemoryStoreRecord},
             {"wants over many ticks", &WantsOverManyTicks}}};
}

} // namespace golden
