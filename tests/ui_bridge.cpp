// Differential tests for the UI bridge (docs/subsystems/ui-game.md, "UI bridge and live mode panels"):
//   - cTSUIBridge                  (0x18 bytes, vtables 0xde1954, +4 0xde19ac)
//   - cTSUIBridgeRelationshipInfo  (0x98 bytes, vtable 0xde19d8)
//   - the zodiac signs' names      (0xc0c42e, 0xc0c466)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs.
// Only calls with an effect are logged: a getter's answer shows in what is done with it.
//
// Slots: cTSUIBridge 0 0x6180d3, 2 0x618149, 3 0x617902, 4 0x6181f6, 5 0x617bfa, 6 0x618009, 7 0x61825c, 8 0x6181ad,
// 9 0x6178b7, 10 0x617859, 11 0x617755, 12 0x617772, 13 0x616c34, 14 0x61764a, 15 0x616860, 16 0x616a2d, 17 0x616930,
// 18 0x617e12, 19 0x61681f, 20 0x6178d4; at +4 slot 3 0x616cb4.
// cTSUIBridgeRelationshipInfo 0 0x61811d, 2 0x618166, 11 0x6175eb, 12 0x617639, 13 0x6175d9, 14 0x6175ca, 15 0x617630,
// 16 0x617642, 19 0x6175e2, 20 0x61760c, 21 0x6175d3, 22 0x6175f4, 26 0x6175fd, 27 0x61761e, 28 0x617615, 29 0x617627,
// 34 0x6175c4, 35 0x61683e.
//
// Narrowings:
//   - 0x616633: the head of the set (+0xc, made at 0x616662) is a node of its own on each side; the ids in it are compared
//     instead.
//   - 0x61675b: +0x14 to +0x20 of a new relationship info stay unset (0x61677b is followed by +0x24 at 0x61677e); ours
//     clears them. The four are not compared. Load clears them (0x61799c) before anybody sees the object: 0x616c34 makes,
//     loads and hands out.
//   - 0x61811d: a null out pointer is not run with interface 1, for which the original stores through it unchecked
//     (0x61812f), as ours.
//   - 0x617772: only runs with a person, used unchecked (0x6177a2), as in ours; the callers have one.
//   - 0x616a2d, 0x616930, 0x617e12: the COM always makes the test Sim and the container here; the original uses them
//     unchecked (0x616a93, 0x616bc6, 0x6169a2, 0x617ecb), as ours. The two classes are always registered. 0x617e12 only runs
//     with an object, used unchecked too (0x617e42).
//   - 0x616a2d, 0x617e12: the settings go back at the end (0x616bff, 0x617fd3), in ours when the cheats are read. The
//     framework holds that service as well, so nothing shows when: the order of the releases is not compared, the balance is.
#include "ui_live_panel_fx.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer.h"
#include "gz/cGZPropertyManager.h"
#include "simantics/ServiceRefVector.h"
#include "ts/ZodiacNames.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <string>
#include <vector>

using namespace livefx;
using Info = cTSUIBridgeRelationshipInfo;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIBridge+0", cTSUIBridge::kOriginalVTable, &cTSUIBridge::OwnVTable},
    {"cTSUIBridge+4", cTSUIBridge::kOriginalTargetVTable, &cTSUIBridge::OwnTargetVTable},
    {"cTSUIBridgeRelationshipInfo+0", Info::kOriginalVTable, &Info::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kBridge{0x18, 0x616633, 0x6167a9, {{0, 0xde1954, 21}, {4, 0xde19ac, 4}}};
const ClassFacts kInfo{0x98, 0x61675b, 0x6167ed, {{0, 0xde19d8, 36}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<cTSUIBridge>() { return kBridge; }
template <> const ClassFacts &FactsOf<Info>() { return kInfo; }
} // namespace vacdlg

namespace {

// ---- the world -------------------------------------------------------------------------------------------------------

std::string F(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return X(bits);
}

struct RelationshipTable : Obj {
    struct Entry {
        uint32_t count = 10;
        std::map<uint32_t, uint32_t> values;
    };
    std::map<int32_t, Entry> entries;
    explicit RelationshipTable(const std::string &label) : Obj(label)
    {
        On<5, 1>([this](const uint32_t *a) { return Find(entries, a[0], 0u); });
        On<9, 2>([this](const uint32_t *a) {
            const auto found = entries.find(static_cast<int32_t>(a[0]));
            if (found == entries.end()) return 0xdeadu; // asked for the wrong Sim
            const auto value = found->second.values.find(a[1]);
            return value == found->second.values.end() ? 0u : value->second;
        });
    }
    static uint32_t Find(const std::map<int32_t, Entry> &map, uint32_t key, uint32_t none)
    {
        const auto found = map.find(static_cast<int32_t>(key));
        return found == map.end() ? none : found->second.count;
    }
};

struct Sim : Neighbor {
    RelationshipTable table;
    Obj *tableObj = &table;
    std::map<uint32_t, uint16_t> attributes;
    uint32_t gender1 = 0, flagged = 1;
    int32_t levels[2] = {0, 0}; // by kind
    float ratioA = 0.25f, ratioB = 0.5f;
    bool writesRatios = true;
    Sim(int16_t neighborId, uint32_t personData, const std::string &firstName, const std::string &lastName)
        : Neighbor(neighborId, personData, firstName, lastName), table(name + ".table")
    {
        attributes[0x3d] = 1;
        On<8, 0>([this](const uint32_t *) { return 0x5a5a0000u | id; }); // only ax is the answer
        GetObj<12>(tableObj);
        On<16, 1>([this](const uint32_t *a) {
            const auto found = attributes.find(a[0]);
            return 0x5a5a0000u | (found == attributes.end() ? 0u : found->second);
        });
        On<25, 0>([this](const uint32_t *) { return 0xabcdef00u | gender1; }); // only al
        On<35, 0>([this](const uint32_t *) { return 0xabcdef00u | flagged; });
        On<45, 2>([this](const uint32_t *a) {
            if (a[1] > 1) std::abort();
            Log(name + ".Level(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")");
            return static_cast<uint32_t>(levels[a[1]]);
        });
        On<46, 2>([this](const uint32_t *a) { return Ratio(ratioA, a); });
        On<47, 2>([this](const uint32_t *a) { return Ratio(ratioB, a); });
    }
    uint32_t Ratio(float value, const uint32_t *a) const
    {
        const float before = *reinterpret_cast<const float *>(a[1]);
        Log(name + ".Ratio of " + N(static_cast<int16_t>(a[0])) + " from " + F(before));
        if (writesRatios) std::memcpy(reinterpret_cast<void *>(a[1]), &value, sizeof value);
        return writesRatios ? 1u : 0u;
    }
};

struct Interaction : Obj {
    uint32_t kind = 1;
    Obj *actor, *stack;
    Interaction(const std::string &label, Obj *itsActor, Obj *itsStack) : Obj(label), actor(itsActor), stack(itsStack)
    {
        Get<11>(kind);
        GetObj<16>(stack);
        GetObj<17>(actor);
    }
};

// A list the bridge fills. The items are fakes, or relationship infos.
struct ListFake : Obj {
    uint32_t count = 0;
    bool accepts = true, holdsInfos = false;
    explicit ListFake(const std::string &label) : Obj(label)
    {
        Get<3>(count);
        On<9, 1>([this](const uint32_t *a) {
            if (holdsInfos) {
                void *const info = reinterpret_cast<void *>(a[0]);
                Log(name + ".PushBack(info of " + X(CallSlot<uint32_t>(info, 5)) + "), references " +
                    N(CallSlot<uint32_t>(info, 1) - 1));
                CallSlot<uint32_t>(info, 2);
            } else {
                Log(name + ".PushBack(" + NameOf(a[0]) + ")");
            }
            if (accepts) ++count;
            return accepts ? 0xabcdef01u : 0xabcdef00u;
        });
        On<14, 0>([this](const uint32_t *) { return Log(name + ".Clear"), count = 0, 1u; });
    }
};

struct MessageFake : Obj {
    static constexpr uint32_t kIid = 0x65297976;
    uint32_t type = 0, data[4] = {0, 0, 0, 0};
    bool has[4] = {false, false, false, false};
    Obj *about = nullptr;
    explicit MessageFake(const std::string &label) : Obj(label)
    {
        faces[kIid] = this;
        Get<4>(type);
        On<8, 0>([this](const uint32_t *) { return 0xabcdef00u | (has[1] ? 1u : 0u); });
        Get<9>(data[1]);
        On<13, 0>([this](const uint32_t *) { return 0xabcdef00u | (has[2] ? 1u : 0u); });
        Get<14>(data[2]);
        Get<19>(data[3]);
        On<31, 0>([this](const uint32_t *) { return 0xabcdef00u | (about ? 1u : 0u); });
        GetObj<32>(about);
    }
};

// The names' cells for the length of a scenario: strings nobody read yet.
class ZodiacCells {
public:
    ZodiacCells()
    {
        std::memcpy(mNames, ts2_rva_10fd558, sizeof mNames);
        std::memcpy(mOthers[0], &ts2_rva_10805e0, sizeof mOthers[0]);
        std::memcpy(mOthers[1], &ts2_rva_1080600, sizeof mOthers[1]);
        mAreRead = ts2_rva_10fd6d8;
        Construct();
    }
    ~ZodiacCells()
    {
        Destroy();
        std::memcpy(static_cast<void *>(ts2_rva_10fd558), mNames, sizeof mNames);
        std::memcpy(static_cast<void *>(&ts2_rva_10805e0), mOthers[0], sizeof mOthers[0]);
        std::memcpy(static_cast<void *>(&ts2_rva_1080600), mOthers[1], sizeof mOthers[1]);
        ts2_rva_10fd6d8 = mAreRead;
    }
    ZodiacCells(const ZodiacCells &) = delete;
    ZodiacCells &operator=(const ZodiacCells &) = delete;
    void Reset() { Destroy(), Construct(); }

private:
    template <class Use> static void ForEach(Use use)
    {
        for (cRZString &name : ts2_rva_10fd558) use(name);
        use(ts2_rva_10805e0);
        use(ts2_rva_1080600);
    }
    static void Construct()
    {
        ForEach([](cRZString &name) { ::new (static_cast<void *>(&name)) cRZString; });
        ts2_rva_10fd6d8 = false;
    }
    static void Destroy()
    {
        ForEach([](cRZString &name) { name.~cRZString(); });
    }
    uint8_t mNames[sizeof(cRZString) * kZodiacSignCount];
    uint8_t mOthers[2][sizeof(cRZString)];
    bool mAreRead;
};

struct BridgeWorld : SeasonsWorld {
    ZodiacCells zodiac;
    Obj messageServer2{"messageServer2"}, propertyManager{"propertyManager"}, settings{"settings"}, esper{"esper"},
        queue{"queue"}, simSystem{"simSystem"}, testSim{"testSim"}, container{"container"}, stateController{"stateController"},
        activeFamily{"activeFamily"}, thing{"thing"}, definition{"definition"}, plain{"plain"};
    Obj *propertyManagerObj = &propertyManager, *settingsObj = &settings, *esperObj = &esper, *queueObj = &queue,
        *simSystemObj = &simSystem, *thumbnailService = &thumbnails, *simulatorObj = &simulator, *familyObj = &activeFamily,
        *definitionObj = &definition, *lotNow = &lot, *selected = nullptr;
    Person person{"person"}, otherPerson{"otherPerson"}, stranger{"stranger"};
    std::vector<Obj *> persons;               // on the lot
    std::map<uint32_t, Obj *> objectByHandle; // the object table's
    std::vector<uint32_t *> memberIds;        // the family's, by index
    std::map<std::string, bool> cheats;       // the settings that are there
    std::vector<int16_t> neighborOrder;
    std::map<int32_t, uint32_t> queryAnswers; // the neighbour manager's
    std::vector<Obj *> interactions;          // what the test Sim finds
    std::map<uint32_t, Obj *> cheatInteractions;
    ListFake list{"list"};
    uint32_t conditions = 0, accumulationType = 0, accumulationLevel = 0, flag45 = 1;
    int32_t gameSpeed = 2;
    bool paused = false;

    explicit BridgeWorld(difftest::Context &ctx) : SeasonsWorld(ctx)
    {
        const Handler services = framework.on[5];
        framework.On<5, 3>([this, services](const uint32_t *a) {
            const std::pair<uint32_t, uint32_t> asked{a[0], a[1]};
            Obj *service;
            if (asked == std::pair{0x04fa845bu, 0x652294c7u}) service = &messageServer2;
            else if (asked == std::pair{0x0ac1887eu, 0x6bb22f38u}) service = propertyManagerObj;
            else if (asked == std::pair{0x0ac1887eu, 0x4bb0d269u}) service = settingsObj;
            else if (asked == std::pair{0x8d127822u, 0x6d1922a7u}) service = esperObj;
            else return services(a);
            if (service) ++service->refs;
            Put(a[2], service);
            return service ? 1u : 0u;
        });
        messageServer.On<3, 1>([](const uint32_t *a) { return Log("send" + MessageText(a[0])), 1u; });
        messageServer.On<4, 2>([](const uint32_t *a) {
            return Log("post" + MessageText(a[0]) + ", " + N(a[1] & 0xff)), 1u;
        });
        messageServer2.On<4, 2>([](const uint32_t *a) {
            Log("post2 " + X(CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 4)) + ", " + N(a[1] & 0xff));
            return 1u;
        });
        messageServer2.On<5, 2>([this](const uint32_t *a) { return Log("add2 " + Target(a[0]) + X(a[1])), 1u; });
        messageServer2.On<6, 2>([this](const uint32_t *a) { return Log("remove2 " + Target(a[0]) + X(a[1])), 1u; });
        propertyManager.On<4, 4>([this](const uint32_t *a) {
            Log("watch " + Target(a[0]) + X(a[1]) + " " + reinterpret_cast<const GZServiceString *>(a[2])->c_str() + " " +
                X(a[3]));
            return 1u;
        });
        propertyManager.On<6, 1>([this](const uint32_t *a) { return Log("unwatch " + Target(a[0])), 1u; });
        settings.On<9, 2>([this](const uint32_t *a) {
            const std::string key = reinterpret_cast<const GZServiceString *>(a[0])->c_str();
            Log("setting " + key);
            const auto found = cheats.find(key);
            if (found == cheats.end()) return 0xabcdef00u; // only al
            reinterpret_cast<uint8_t *>(a[1])[4] = found->second ? 1 : 0;
            return 1u;
        });
        esper.On<24, 1>([](const uint32_t *a) { return Log("esper.InteractionStarted(" + NameOf(a[0]) + ")"), 0u; });
        uiServices.GetObj<4>(thumbnailService);
        uiServices.GetObj<11>(queueObj);
        thumbnails.On<20, 1>([](const uint32_t *a) { return Log("thumbnails.Remove(" + X(a[0]) + ")"), 1u; });
        queue.On<3, 1>([](const uint32_t *a) { return Log("queue.Add(" + NameOf(a[0]) + ")"), 0u; });

        globals.GetObj<3>(simulatorObj);
        globals.GetObj<13>(lotNow);
        static Obj *controllerObj;
        controllerObj = &stateController;
        globals.GetObj<23>(controllerObj);
        stateController.GetObj<14>(familyObj);
        simulator.Get<21>(gameSpeed);
        simulator.Get<26>(paused);
        activeFamily.On<24, 1>([this](const uint32_t *a) {
            return a[0] == 3 ? static_cast<uint32_t>(memberIds.size()) : 0u;
        });
        activeFamily.On<26, 1>([this](const uint32_t *a) { return U(memberIds.at(a[0])); });
        weather.Get<29>(accumulationLevel);
        weather.Get<31>(accumulationType);

        objects.GetObj<39>(selected);
        objects.On<40, 1>([](const uint32_t *a) { return Log("objects.SetSelectedPerson(" + NameOf(a[0]) + ")"), 0u; });
        objects.On<43, 1>([this](const uint32_t *a) { return U(Find(objectByHandle, a[0])); });
        objects.On<46, 0>([this](const uint32_t *) { return U(&persons); });

        neighbors.On<14, 3>([this](const uint32_t *a) {
            if ((a[1] & 0xffff) != 1 || a[2] != 0) std::abort();
            return 0x5a5a0000u | Find(queryAnswers, static_cast<int16_t>(a[0]));
        });
        neighbors.On<15, 2>([this](const uint32_t *a) {
            if ((a[1] & 0xff) != 1) std::abort();
            size_t at = 0;
            const auto after = static_cast<int16_t>(a[0]);
            if (after != 0)
                while (neighborOrder.at(at++) != after) {}
            const int16_t next = at < neighborOrder.size() ? neighborOrder[at] : int16_t{0};
            return 0x5a5a0000u | static_cast<uint16_t>(next);
        });

        cells.Set(0x10cc290, &simSystem);
        cells.Set(0x10f519c, &messageServer2);
        simSystem.Get<53>(flag45);
        thing.GetObj<64>(definitionObj);
        definition.On<3, 1>([this](const uint32_t *a) { return a[0] == 0x5b ? conditions : 0xffffffffu; });
        testSim.faces[0xdc130260] = &testSim;
        testSim.On<3, 4>([](const uint32_t *a) {
            return Log("testSim.Begin(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3] & 0xff) + ")"), 1u;
        });
        testSim.On<6, 3>([this](const uint32_t *a) {
            Log("testSim.Append(" + X(a[1]) + "," + N(a[2]) + ")");
            for (Obj *interaction : interactions) reinterpret_cast<ServiceRefVector *>(a[0])->PushBack(interaction);
            return 0u;
        });
        testSim.On<8, 2>([this](const uint32_t *a) {
            Log("testSim.AppendDebug(" + X(a[0]) + ")");
            if (Obj *const interaction = Find(cheatInteractions, a[0]))
                reinterpret_cast<ServiceRefVector *>(a[1])->PushBack(interaction);
            return 0u;
        });
        container.faces[0xdacfb8d5] = &container;
        container.On<3, 1>([](const uint32_t *a) { return Log("container.Add(" + NameOf(a[0]) + ")"), 0u; });

        otherPerson.guid = 0x5678;
        otherPerson.row = 0xfffd;
        for (const Obj *object : std::initializer_list<const Obj *>{
                 &messageServer, &messageServer2, &propertyManager, &settings, &esper, &queue, &simSystem, &testSim, &container,
                 &person, &otherPerson, &stranger, &plain, &thing, &list})
            watched.push_back(object);
        for (int16_t sign = 1; sign <= 12; ++sign) Text_(kTripGroup, 0xa4, static_cast<uint16_t>(sign), "sign " + N(sign));
        Text_(kTripGroup, 0x9a, 7, "other text 7");
        Text_(kTripGroup, 0x9a, 8, "other text 8");
    }
    static std::string MessageText(uint32_t message)
    {
        const auto *const at = reinterpret_cast<const cGZMessage *>(message);
        return " " + X(at->mId) + " " + X(at->mData1) + " " + X(at->mNumber);
    }
    std::string Target(uint32_t target) const { return U(subject) + 4 == target ? "bridge " : "another object "; }
    void RemoveGlobalObjects() { objectsObj = nullptr; }
    Sim &AddSim(int16_t id, uint32_t personDataId, const std::string &first, const std::string &last)
    {
        Sim &sim = Make<Sim>(id, personDataId, first, last);
        neighborById[id] = &sim;
        neighborOrder.push_back(id);
        watched.push_back(&sim.table);
        return sim;
    }
    // Ada (12) knows Cy (-3) and Eve (7), not Gus (20); Ida (21) has no person data flag.
    Sim *ada = nullptr;
    std::vector<Sim *> others;
    void AddSims()
    {
        difftest::NotCounted quiet;
        ada = &AddSim(12, 0x1234, "Ada", "Bee");
        others = {&AddSim(-3, 0x5678, "Cy", "Dee"), &AddSim(7, 0x700, "Eve", "Fay"), &AddSim(20, 0x2000, "Gus", "Hill"),
                  &AddSim(21, 0x2100, "Ida", "Jay")};
        others[3]->flagged = 0;
        ada->table.entries[-3].values = {{0, 55}, {1, 0x8031}, {2, 5}, {3, 0}, {9, 1}};
        ada->table.entries[7].values = {{0, static_cast<uint32_t>(-20)}, {1, 0x8080}, {2, static_cast<uint32_t>(-5)}, {3, 9}};
        ada->table.entries[20].count = 0;
        ada->table.entries[21];
        ada->table.entries[12]; // herself
        ada->levels[0] = 2, ada->levels[1] = 3;
        others[0]->attributes = {{0xba, 0xffff}, {0x44, 3}, {0x46, 5}};
        others[1]->attributes = {{0xba, 2}, {0x44, 2}, {0x46, 0xfff0}};
        others[1]->gender1 = 1;
        queryAnswers = {{-3, 1}, {7, 2}};
    }

    void *subject = nullptr;
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

BridgeWorld *World_() { return static_cast<BridgeWorld *>(gWorld); }

cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Obj *const made = a[0] == 0xdc130261u ? &World_()->testSim : a[0] == 0xdacfb8d6u ? &World_()->container : nullptr;
        if (!made) std::abort();
        return made->Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}
void __cdecl StandUpdateScriptScreenSize() { Log("UpdateScriptScreenSize"); }

struct BridgeStands : Stands {
    shape::StandIn bridgeCom{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn screenSize{0xb429b0, &UpdateScriptScreenSize, &StandUpdateScriptScreenSize};
};

using Tweak = std::function<void(BridgeWorld &)>;
const Tweak kAsItIs = [](BridgeWorld &) {};

template <class T, class Scenario>
void CompareBridge(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                   Scenario scenario)
{
    Compare<T, BridgeWorld>(ctx, what, expected, tweak, [&](Subject<T> &subject, BridgeWorld &world) {
        gLogReleases = false;
        world.subject = subject.get();
        scenario(subject, world);
    });
    gLogReleases = false;
}

using Bridge = Subject<cTSUIBridge>;
constexpr void *kNothing = nullptr;

} // namespace

// ---- the bridge ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSUIBridge_Construct, 0x616633)
{
    BridgeStands stands;
    CheckConstructor<cTSUIBridge>(ctx, 0x616633, 0x6167a9, {0xc}); // the head of the set
    CheckDeleting<cTSUIBridge>(ctx, 19);
    CheckRelease<cTSUIBridge>(ctx);
    CompareBridge<cTSUIBridge>(ctx, "ids and interfaces", "+0x4", kAsItIs, [](Bridge &bridge, BridgeWorld &) {
        for (uint32_t id : bridge->mMessageIds) Log("id " + X(id));
        bridge.Call<uint32_t>(1); // never down to none: that deletes it
        for (uint32_t face : {0u, 4u}) {
            for (uint32_t iid : {0x1ab66099u, 0x452294aau, 1u, 0u, 0x652294c7u}) {
                void *out = nullptr;
                const bool found = bridge.CallFace<bool>(face, 0, iid, &out);
                Log(X(iid) + " " + N(found) + (out ? " +" + X(U(out) - U(bridge.get())) : " none"));
                Log("references " + N(static_cast<int32_t>(bridge->mRefCount)));
                if (found) bridge.CallFace<uint32_t>(face, 2);
                Log("null " + N(bridge.CallFace<bool>(face, 0, iid, static_cast<void **>(nullptr))));
            }
        }
        Log("references " + N(static_cast<int32_t>(bridge->mRefCount)));
    });
    CompareBridge<cTSUIBridge>(ctx, "the destructor lets go", "messageServer released", kAsItIs,
                               [](Bridge &bridge, BridgeWorld &world) {
                                   bridge->mWindows = world.messageServer.As<cIGZMessageServer>();
                                   gLogReleases = true;
                               });
}

DIFF_TEST(TSUIBridge_Create, 0x61757c)
{
    BridgeStands stands;
    BridgeWorld world(ctx);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        shape::DeleteRecorder deletes;
        void *const made = CallFree<void *>(ctx, route, 0x61757c);
        const auto *const bridge = static_cast<const cTSUIBridge *>(static_cast<cITSUIBridge *>(made));
        ctx.cases += 2;
        if (bridge->mRefCount != 0 || bridge->mWindows || bridge->mMessageIds.size() != 18)
            ctx.Fail("%s: made with %u references, %zu ids", RouteName(route), bridge->mRefCount, bridge->mMessageIds.size());
        deletes.Begin();
        CallSlot<uint32_t>(made, 1);
        const uint32_t left = CallSlot<uint32_t>(made, 2);
        deletes.End();
        if (left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, made, sizeof(cTSUIBridge)))
            ctx.Fail("%s: the last release does not delete it", RouteName(route));
        deletes.Release();
    }
}

DIFF_TEST(TSUIBridge_Init, 0x617902)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no property manager", [](BridgeWorld &w) { w.propertyManagerObj = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(ctx, what, "init 1", tweak, [](Bridge &bridge, BridgeWorld &world) {
            gLogReleases = true;
            for (int i = 0; i < 2; ++i) {
                Log("init " + N(bridge.Call<bool>(3)));
                Log("windows " + NameOf(U(bridge->mWindows.Get())) + ", references " + N(world.messageServer.refs));
            }
            for (int i = 0; i < 2; ++i) {
                bridge.Call<void>(4);
                Log("windows " + NameOf(U(bridge->mWindows.Get())));
            }
        });
    }
}

DIFF_TEST(TSUIBridge_SendCommand, 0x617bfa)
{
    BridgeStands stands;
    const uint32_t commands[] = {
        0x08cea748, 0x4d1bd97b, 0x6c4f28a2, 0x0ddeafa2, 0xeda61371, 0xadac8d22, 0xce938ff8, 0x0db8735e, 0x2f5d1e51, 0xcea98f8d,
        0xcea98f92, 0x0d950c88, 0x0d950c8c, 0x2d926b24, 0xe8cea74c, 0xed7fa1df, 0x326eea86, 0x1416002d, 0x08cea72f, 0x08cea744,
        0x68cea755, 0xc8cea757, 0xc8cea759, 0x1566035a, 0x2c4489c8, 0xd3de9b29, 0x6e1797f8, 0x7533fd56,
    };
    for (bool hasWindows : {true, false}) {
        CompareBridge<cTSUIBridge>(ctx, hasWindows ? "commands" : "before Init", "0x8cea748", kAsItIs,
                                   [&](Bridge &bridge, BridgeWorld &world) {
                                       if (hasWindows) bridge->mWindows = world.messageServer.As<cIGZMessageServer>();
                                       for (uint32_t command : commands) {
                                           for (uint32_t sent : {command - 1, command, command + 1}) {
                                               for (uint32_t post : {0u, 1u, 0x100u, 0x80u}) {
                                                   Log("command " + X(sent) + " " + X(post));
                                                   bridge.Call<void>(5, sent, 0x11u + post, 0xfffffff0u, post);
                                               }
                                           }
                                       }
                                       bridge.Call<void>(5, 0u, 1u, 2u, 0u);
                                       bridge.Call<void>(5, 0xffffffffu, 1u, 2u, 1u);
                                   });
    }
}

DIFF_TEST(TSUIBridge_DoInteraction, 0x618009)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nobody selected", [](BridgeWorld &w) { w.selected = nullptr; }},
        {"refused", [](BridgeWorld &w) { w.person.accepts = w.otherPerson.accepts = false; }},
        {"no statistics", [](BridgeWorld &w) { w.esperObj = nullptr; }},
        {"no queue", [](BridgeWorld &w) { w.queueObj = nullptr; }},
        {"no objects", [](BridgeWorld &w) { w.objectsObj = nullptr; }},
        {"no UI services", [](BridgeWorld &w) {
             w.cells.Set(0x10cc2a0, nullptr);
             w.cells.Set(0x10c9378, nullptr);
         }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "kind ",
            [&](BridgeWorld &w) {
                w.selected = &w.otherPerson;
                tweak(w);
            },
            [](Bridge &bridge, BridgeWorld &world) {
                gLogReleases = true;
                Interaction &interaction = world.Make<Interaction>("interaction", &world.person, &world.thing);
                for (uint32_t kind : {1u, 0u, 2u, 0x101u}) {
                    interaction.kind = kind;
                    Log("kind " + X(kind));
                    bridge.Call<void>(6, &interaction);
                }
                interaction.kind = 1;
                interaction.actor = nullptr;
                bridge.Call<void>(6, &interaction);
                bridge.Call<void>(6, kNothing);
            });
    }
}

DIFF_TEST(TSUIBridge_Lot, 0x617859)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nobody selected", [](BridgeWorld &w) { w.selected = nullptr; }},
        {"no objects", [](BridgeWorld &w) { w.objectsObj = nullptr; }},
        {"nobody on the lot", [](BridgeWorld &w) { w.persons.clear(); }},
        {"no lot", [](BridgeWorld &w) { w.lotNow = nullptr; }},
        {"no family", [](BridgeWorld &w) { w.familyObj = nullptr; }},
        {"nobody in the family", [](BridgeWorld &w) { w.memberIds.clear(); }},
        {"the list refuses", [](BridgeWorld &w) { w.list.accepts = false; }},
        {"no simulator", [](BridgeWorld &w) { w.simulatorObj = nullptr; }},
        {"paused", [](BridgeWorld &w) { w.paused = true; }},
    };
    for (const auto &[what, tweak] : variants) {
        static uint32_t ids[] = {40, 41, 42, 99};
        CompareBridge<cTSUIBridge>(
            ctx, what, "speed ",
            [&](BridgeWorld &w) {
                w.selected = &w.person;
                w.otherPerson.autonomy = false;
                w.stranger.infoObj = nullptr;
                w.persons = {&w.person, nullptr, &w.otherPerson, &w.stranger};
                w.objectByHandle = {{40, &w.person}, {41, &w.otherPerson}, {42, &w.stranger}, {0xffffffd8, &w.stranger}};
                w.memberIds = {&ids[1], nullptr, &ids[0], &ids[2], &ids[3]};
                tweak(w);
            },
            [](Bridge &bridge, BridgeWorld &world) {
                Log("selected " + NameOf(bridge.Call<uint32_t>(9)));
                for (uint32_t id : {40u, 41u, 42u, 99u, 0xffffffd8u, 0u}) {
                    Log("find " + NameOf(bridge.Call<uint32_t>(11, id)));
                    Log("select " + N(bridge.Call<bool>(8, id)));
                }
                world.list.count = 5;
                Log("on lot " + N(bridge.Call<bool>(10, &world.list)));
                Log("on lot " + N(bridge.Call<bool>(10, kNothing)));
                Log("family " + N(bridge.Call<int32_t>(15, &world.list)));
                Log("family " + N(bridge.Call<int32_t>(15, kNothing)));
                for (int32_t speed : {-1, 0, 1, 2, 3, 4, 5, 100, INT32_MIN}) {
                    world.gameSpeed = speed;
                    Log("speed " + N(speed) + ": " + N(bridge.Call<int32_t>(7)));
                }
            });
    }
}

DIFF_TEST(TSUIBridge_IsSelectedPerson, 0x617b75)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nobody selected", [](BridgeWorld &w) { w.selected = nullptr; }},
        {"no objects", [](BridgeWorld &w) { w.objectsObj = nullptr; }},
        {"no person data", [](BridgeWorld &w) { w.person.infoObj = nullptr; }},
        {"the other has none", [](BridgeWorld &w) { w.otherPerson.infoObj = nullptr; }},
        {"the same person data", [](BridgeWorld &w) { w.otherPerson.guid = w.person.guid; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "person ",
            [&](BridgeWorld &w) {
                w.selected = &w.person;
                tweak(w);
            },
            [&](Bridge &bridge, BridgeWorld &world) {
                for (Obj *person : {static_cast<Obj *>(&world.person), static_cast<Obj *>(&world.otherPerson), static_cast<Obj *>(nullptr)})
                    Log("person " + NameOf(U(person)) + " " +
                        N(CallRva<bool>(ctx, bridge.route, 0x617b75, bridge.get(), static_cast<void *>(person))));
            });
    }
}

// ---- relationships ---------------------------------------------------------------------------------------------------

namespace {

// What every getter answers.
void LogInfo(void *info)
{
    std::string line = "info:";
    for (unsigned slot : {4u, 5u, 9u, 10u, 30u, 31u}) line += " " + X(CallSlot<uint32_t>(info, slot));
    line += ", flags";
    for (unsigned slot : {3u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 34u})
        line += " " + N(CallSlot<uint32_t>(info, slot) & 0xff);
    line += ", ratios " + F(CallSlot<float>(info, 32)) + " " + F(CallSlot<float>(info, 33)) + ", texts";
    for (unsigned slot : {6u, 7u, 8u}) line += std::string(" '") + CallSlot<const cIGZString *>(info, slot)->ToChar() + "'";
    Log(line);
}

} // namespace

DIFF_TEST(TSUIBridgeRelationshipInfo_Construct, 0x61675b)
{
    BridgeStands stands;
    CheckConstructor<Info>(ctx, 0x61675b, 0x6167ed, {0x14, 0x18, 0x1c, 0x20});
    CheckDeleting<Info>(ctx, 35, [](Info &info) { info.mDisplayName.FromChar("a display name too long to be kept in place"); });
    CheckRelease<Info>(ctx);
    CompareBridge<Info>(ctx, "interfaces and empty values", "info:", kAsItIs, [&](Subject<Info> &info, BridgeWorld &) {
        LogInfo(info.get());
        info.Call<uint32_t>(1);
        for (uint32_t iid : {0x37f2931fu, 1u, 0u, 2u, 0x1ab66099u}) {
            void *out = nullptr;
            Log(X(iid) + " " + N(info.Call<bool>(0, iid, &out)) + (out == info.get() ? " itself" : out ? " else" : " none"));
            if (iid != 1) Log("null " + N(info.Call<bool>(0, iid, static_cast<void **>(nullptr))));
            Log("references " + N(static_cast<int32_t>(info->mRefCount)));
        }
        while (info->mRefCount > 1) Log("released, " + N(info.Call<int32_t>(2)));
        Log("empty flags " + N(info->mIsAcquaintance));
    });
}

DIFF_TEST(TSUIBridgeRelationshipInfo_Load, 0x617996)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no relationship table", [](BridgeWorld &w) { w.ada->tableObj = nullptr; }},
        {"no neighbour manager", [](BridgeWorld &w) { w.neighborsObj = nullptr; }},
        {"no globals", [](BridgeWorld &w) {
             w.cells.Set(0x10cc288, nullptr);
             w.cells.Set(0x10c9378, nullptr);
         }},
        {"no level 1", [](BridgeWorld &w) { w.ada->levels[1] = 0; }},
        {"negative levels", [](BridgeWorld &w) { w.ada->levels[1] = -1, w.ada->levels[0] = -2; }},
        {"no ratios", [](BridgeWorld &w) { w.ada->writesRatios = false; }},
        {"other answers", [](BridgeWorld &w) { w.queryAnswers = {{-3, 0xffff}, {7, 1}}; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<Info>(
            ctx, what, "loaded ",
            [&](BridgeWorld &w) {
                w.AddSims();
                tweak(w);
            },
            [&](Subject<Info> &info, BridgeWorld &world) {
                const auto load = [&](Obj *neighbor, Obj *other) {
                    info->mIsAcquaintance = false; // Load and Reset set it
                    Log("loaded " + N(CallRva<bool>(ctx, info.route, 0x617996, info.get(), static_cast<void *>(neighbor),
                                                    static_cast<void *>(other))));
                    LogInfo(info.get());
                };
                for (Sim *other : world.others) load(world.ada, other);
                RelationshipTable::Entry &entry = world.ada->table.entries[-3];
                for (uint32_t bit = 0; bit < 32; ++bit) {
                    entry.values[1] = 1u << bit;
                    entry.values[9] = bit < 2 ? bit : 0xfffffffeu + (bit & 1);
                    entry.values[2] = bit - 8; // around the marks at 4 and -4
                    entry.values[3] = bit % 3 ? 0u : bit << 8;
                    load(world.ada, world.others[0]);
                }
                Log("reset " + N(CallRva<bool>(ctx, info.route, 0x61817e, info.get())));
                LogInfo(info.get());
                load(world.ada, world.others[1]);
                load(world.ada, nullptr);
                load(world.ada, world.others[1]);
                load(nullptr, world.others[1]);
                load(world.others[0], world.ada); // who knows nobody
            });
    }
}

DIFF_TEST(TSUIBridge_Relationships, 0x617772)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"no such neighbour", [](BridgeWorld &w) { w.neighborById.erase(12); }},
        {"a hole in the list", [](BridgeWorld &w) { w.neighborById.erase(7); }},
        {"no relationship table", [](BridgeWorld &w) { w.ada->tableObj = nullptr; }},
        {"no relationships here", [](BridgeWorld &w) { w.ada->attributes[0x3d] = 0; }},
        {"strangers", [](BridgeWorld &w) { w.ada->ratioB = 0.001f; }},
        {"nearly strangers", [](BridgeWorld &w) { w.ada->ratioB = 0.0011f; }},
        {"disliked", [](BridgeWorld &w) { w.ada->ratioB = -1.0f; }},
        {"no neighbours", [](BridgeWorld &w) { w.neighborOrder.clear(); }},
        {"a negative one", [](BridgeWorld &w) { w.person.row = 0xfffd; }},
        {"all acquaintances", [](BridgeWorld &w) {
             for (auto &entry : w.ada->table.entries) entry.second.values[1] = 0xffffffcfu, entry.second.count = 1;
         }},
        {"a friend", [](BridgeWorld &w) { w.ada->table.entries[7].values[1] = 0x10; }},
        {"a best friend", [](BridgeWorld &w) { w.ada->table.entries[7].values[1] = 0x20; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "listed ",
            [&](BridgeWorld &w) {
                w.AddSims();
                w.list.holdsInfos = true;
                tweak(w);
            },
            [&](Bridge &bridge, BridgeWorld &world) {
                Log("listed " + N(bridge.Call<bool>(12, &world.person, &world.list)));
                Log("listed " + N(bridge.Call<bool>(12, &world.person, kNothing)));
                Log("acquaintances " + N(bridge.Call<int32_t>(14, &world.person)));
                Log("acquaintances " + N(bridge.Call<int32_t>(14, kNothing)));
                std::vector<cITSNeighbor *> known;
                known.push_back(nullptr); // cleared
                for (Sim *sim : {world.ada, static_cast<Sim *>(nullptr), world.others[0]}) {
                    Log("found " + N(CallRva<bool>(ctx, bridge.route, 0x6182a4, bridge.get(), static_cast<void *>(sim), &known)));
                    for (cITSNeighbor *neighbor : known) Log("  " + NameOf(U(neighbor)));
                }
                for (uint32_t iid : {0x37f2931fu, 1u, 5u}) {
                    void *info = nullptr;
                    Log("info " + N(bridge.Call<bool>(13, world.ada, world.others[1], iid, &info)) + (info ? "" : " none"));
                    if (!info) continue;
                    LogInfo(info);
                    Log("references " + N(CallSlot<int32_t>(info, 2)));
                }
                void *info = nullptr;
                Log("info of nobody " + N(bridge.Call<bool>(13, kNothing, world.others[1], 0x37f2931fu, &info)));
                LogInfo(info);
                CallSlot<uint32_t>(info, 2);
            });
    }
}

// ---- the zodiac ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSUIBridge_ZodiacSignName, 0x6178d4)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"long and missing names", [](BridgeWorld &w) {
             w.Text_(kTripGroup, 0xa4, 5, "a name that is longer than a short string holds");
             w.strings.erase({kTripGroup, 0xa4u << 16 | 7});
         }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "sign 5 ",
            [&](BridgeWorld &w) {
                w.AddSims();
                tweak(w);
            },
            [](Bridge &bridge, BridgeWorld &world) {
                for (int32_t sign : {5, 1, 0, -1, 12, 13, 7, 2, 32767, -32768}) {
                    world.others[0]->attributes[0x46] = static_cast<uint16_t>(sign);
                    cRZString name("before");
                    const bool found = bridge.Call<bool>(20, world.others[0], &name);
                    Log("sign " + N(sign) + " " + N(found) + " " + name.ToChar());
                }
                world.zodiac.Reset();
            });
    }
}

DIFF_TEST(ZodiacSignNames_Load, 0xc0c466)
{
    BridgeStands stands;
    CompareBridge<cTSUIBridge>(ctx, "names", "read 1", kAsItIs, [&](Bridge &bridge, BridgeWorld &world) {
        const auto logNames = [] {
            for (const cRZString &name : ts2_rva_10fd558) Log(std::string("name ") + name.mString.c_str());
            Log(std::string(ts2_rva_10805e0.mString.c_str()) + ", " + ts2_rva_1080600.mString.c_str() + ", " +
                N(ts2_rva_10fd6d8));
        };
        logNames();
        for (int i = 0; i < 2; ++i) {
            Log("read " + N(CallFree<bool>(ctx, bridge.route, 0xc0c466)));
            logNames();
            // Read once: other texts change nothing.
            world.Text_(kTripGroup, 0xa4, 3, "another name");
            world.Text_(kTripGroup, 0x9a, 7, "another text");
        }
        for (int32_t sign : {3, 1, 12, 0, 13, -5, 0x10003})
            Log("sign " + N(sign) + " " + CallFree<const char *>(ctx, bridge.route, 0xc0c42e, sign));
        world.zodiac.Reset();
        Log(std::string("read when asked: ") + CallFree<const char *>(ctx, bridge.route, 0xc0c42e, 4));
        logNames();
        world.zodiac.Reset();
    });
}

// ---- interactions ----------------------------------------------------------------------------------------------------

DIFF_TEST(TSUIBridge_Interactions, 0x616a2d)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nothing to do", [](BridgeWorld &w) { w.interactions.clear(); }},
        {"no simulation", [](BridgeWorld &w) {
             w.simSystemObj = nullptr;
             w.cells.Set(0x10cc290, nullptr);
             w.cells.Set(0x10c9378, nullptr);
         }},
        {"flag 45 is off", [](BridgeWorld &w) { w.flag45 = 0; }},
        {"cheats", [](BridgeWorld &w) { w.cheats = {{"bAgeSimsCheat", true}, {"bAddNeighborToFamilyCheat", true}}; }},
        {"cheats alone", [](BridgeWorld &w) {
             w.interactions.clear();
             w.cheats = {{"bAgeSimsCheat", true}, {"bAddNeighborToFamilyCheat", true}};
         }},
        {"the second cheat alone", [](BridgeWorld &w) {
             w.interactions.clear();
             w.cheats = {{"bAgeSimsCheat", false}, {"bAddNeighborToFamilyCheat", true}};
         }},
        {"cheats that add nothing", [](BridgeWorld &w) {
             w.interactions.clear();
             w.cheatInteractions.clear();
             w.cheats = {{"bAgeSimsCheat", true}, {"bAddNeighborToFamilyCheat", false}};
         }},
        {"no definition", [](BridgeWorld &w) { w.definitionObj = nullptr, w.accumulationType = 1, w.accumulationLevel = 2; }},
        {"deep snow", [](BridgeWorld &w) { w.conditions = 4, w.accumulationType = 1, w.accumulationLevel = 2; }},
        {"deep snow, other conditions",
         [](BridgeWorld &w) { w.conditions = 0xfffffffb, w.accumulationType = 1, w.accumulationLevel = 2; }},
        {"some snow", [](BridgeWorld &w) { w.conditions = 0xff, w.accumulationType = 1, w.accumulationLevel = 1; }},
        {"more snow", [](BridgeWorld &w) { w.conditions = 0xff, w.accumulationType = 1, w.accumulationLevel = 3; }},
        {"no snow", [](BridgeWorld &w) { w.conditions = 4, w.accumulationType = 2, w.accumulationLevel = 2; }},
        {"no weather", [](BridgeWorld &w) { w.conditions = 4, w.weatherObj = nullptr; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "created ",
            [&](BridgeWorld &w) {
                difftest::NotCounted quiet;
                w.interactions = {&w.Make<Interaction>("sit", &w.person, &w.thing), nullptr,
                                  &w.Make<Interaction>("without an object", &w.person, nullptr),
                                  &w.Make<Interaction>("look", &w.person, &w.thing)};
                w.cheatInteractions = {{0x1, &w.Make<Interaction>("age", &w.person, &w.thing)},
                                       {0x10, &w.Make<Interaction>("add to family", &w.person, &w.thing)}};
                tweak(w);
            },
            [](Bridge &bridge, BridgeWorld &world) {
                for (uint32_t iid : {0xdacfb8d5u, 1u}) {
                    void *out = nullptr;
                    Log("created " + N(bridge.Call<bool>(16, &world.person, &world.thing, iid, &out)) + " " + NameOf(U(out)));
                    if (out) CallSlot<uint32_t>(out, 2);
                }
                void *out = nullptr;
                Log("for nobody " + N(bridge.Call<bool>(16, kNothing, &world.thing, 0xdacfb8d5u, &out)) + " " + NameOf(U(out)));
                Log("listed " + N(bridge.Call<bool>(17, &world.person, &world.thing, &world.container)));
                Log("listed " + N(bridge.Call<bool>(17, kNothing, &world.thing, &world.container)));
                Log("listed " + N(bridge.Call<bool>(17, &world.person, &world.thing, kNothing)));
                Log("has some " + N(bridge.Call<bool>(18, &world.person, &world.thing)));
                Log("has some " + N(bridge.Call<bool>(18, kNothing, &world.thing)));
            });
    }
}

// ---- the game's messages ---------------------------------------------------------------------------------------------

DIFF_TEST(TSUIBridge_Messages, 0x616cb4)
{
    BridgeStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"nobody selected", [](BridgeWorld &w) { w.selected = nullptr; }},
        {"no objects", [](BridgeWorld &w) { w.objectsObj = nullptr; }},
        {"no person data", [](BridgeWorld &w) { w.person.infoObj = nullptr; }},
        {"no thumbnails", [](BridgeWorld &w) { w.thumbnailService = nullptr; }},
    };
    const uint32_t types[] = {
        0x86, 0x87, 0x88, 0x89, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0xe1, 0xe2, 0xe3, 0xe4, 0xe5, 0x0ea990be, 0x0ea990bf,
        0x0ea990c0, 0x0ea990d0, 0x0ea990d1, 0x0ea990d2, 0x0ea990d3, 0x2d2fa4e5, 0x2d2fa4e6, 0x2d2fa4e7, 0x2d2fa4e8, 0x2d2fa4e9,
        0x2d2fa4ea, 0x2d2fa4eb, 0x2d2fa4ec, 0x726ef7d4, 0x726ef7d5, 0x726ef7d6, 0x8dab58fc, 0x8dab58fd, 0x8dab58fe, 0x9415ffb0,
        0x9415ffb1, 0x9415ffb2, 0, 0xffffffff,
    };
    for (const auto &[what, tweak] : variants) {
        CompareBridge<cTSUIBridge>(
            ctx, what, "done ",
            [&](BridgeWorld &w) {
                w.selected = &w.person;
                tweak(w);
            },
            [&](Bridge &bridge, BridgeWorld &world) {
                bridge->mWindows = world.messageServer.As<cIGZMessageServer>();
                MessageFake &message = world.Make<MessageFake>("message");
                const auto send = [&] {
                    Log("type " + X(message.type) + " about " + NameOf(U(message.about)) + ", " + X(message.data[1]));
                    Log("done " + N(bridge.CallFace<bool>(4, 3, &message)));
                };
                message.data[3] = 0x333;
                Obj *const subjects[] = {&world.person, &world.otherPerson, &world.plain, nullptr};
                for (uint32_t type : types) {
                    message.type = type;
                    for (Obj *about : subjects) {
                        message.about = about;
                        // The selected Sim's person data and another's, with and without data 1 and 2.
                        for (uint32_t data1 : {0x1234u, 0x5678u}) {
                            message.data[1] = data1;
                            message.data[2] = data1 == 0x1234u ? 0u : 2u;
                            message.has[1] = data1 == 0x1234u;
                            message.has[2] = about == &world.otherPerson || data1 == 0x1234u;
                            send();
                        }
                    }
                }
                Log("done " + N(bridge.CallFace<bool>(4, 3, &world.plain))); // no standard message
                Log("done " + N(bridge.CallFace<bool>(4, 3, kNothing)));
                bridge->mWindows = nullptr;
                message.type = 0x88;
                send();
            });
    }
}
