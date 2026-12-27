// Differential tests for the functions a simulator script calls without an instance (src/ts/SimulatorLuaUtilities.cpp). How the two sides
// run and what the fakes answer: ts_simulator_lua_town.h. A function is called as a script calls it, by the name the library gives it.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x567e90 (GetStringBySelector): not run with the GUID of no object: 0x567eda asks the missing selector for its group unchecked.
//
// Functions under test:
// - GetString 0x567dc0, GetStringBySelector 0x567e90, CreateObjectGuid 0x5605c0, SplitObjectGuid 0x572a70, RoundFloat 0x5700e0,
//   IsBitSet 0x56b4a0, SetBit 0x5708b0, ClearBit 0x55f420, BitwiseAnd 0x55f150, BitwiseOr 0x55f1b0, BitwiseXOr 0x55f210,
//   ShiftLeft 0x55f090, ShiftRight 0x55f0f0
// - nMessaging: SubscribeMessage 0x573030, PostScriptMessage 0x56ce50
// - nGameState: GetLotTripInfo 0x563e40, GetTransitionsEnabled 0x569350, GetSaveLotEnabled 0x5677a0, GetCurrentState 0x5620c0,
//   GetInstalledEps 0x562f70, IsEpInstalled 0x56b420, GetGameProperty 0x567110, SetGameProperty 0x571580
// - nBusiness: LotHasBusiness 0x56c0a0, CreateBusiness 0x55fa20, RemoveBusiness 0x56fb70
#include "ts_simulator_lua_town.h"

#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "rz/RZMemory.h"
#include "ts/PersistKey.h"

#include <cstring>

namespace {

using namespace luatown;

// A global of the game that holds something else for a while.
template <class T> class CellValue {
public:
    CellValue(difftest::Context &ctx, uint32_t rva, T value) : mCell(ctx.image.At<T>(rva)), mSaved(*mCell) { *mCell = value; }
    ~CellValue() { *mCell = mSaved; }
    CellValue(const CellValue &) = delete;
    CellValue &operator=(const CellValue &) = delete;
    void Set(T value) { *mCell = value; }

private:
    T *mCell;
    T mSaved;
};

// ---- texts ----

DIFF_TEST(SimulatorLua_Strings, 0x567dc0)
{
    World world(ctx);
    tsfake::ManagerFixture strings(ctx);
    strings.InstallManagerOnly();
    tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
        const difftest::NotCounted quiet;
        char answer[96];
        std::snprintf(answer, sizeof answer, "text of %x %x %x %x, flags %d", ask.type, ask.group, ask.instance, ask.keyWord3, ask.loadFlags);
        text = answer;
        return ask.group != 0x404;
    };
    Compare(world, "texts", [&](World &) {
        Town town(ctx);
        town.AddDefinition(0x80001234).group = 0x7f000001;
        ScriptRunner scripts(town);
        scripts.Run("log(GetString(301, 2, 2130706433), GetString(65537, -1, -2), GetString(1, 2, 1028))");
        scripts.Run("log(GetStringBySelector(301, 65538, -2147478988))");
    });
}

// ---- numbers ----

DIFF_TEST(SimulatorLua_Numbers, 0x5605c0)
{
    World world(ctx);
    Compare(world, "numbers", [&](World &) {
        Town town(ctx);
        ScriptRunner scripts(town);
        scripts.Run("log(CreateObjectGUID(1, 2), CreateObjectGUID(65535, 65537), CreateObjectGUID(-1, -1), CreateObjectGUID(32768, 0), CreateObjectGUID(2, 65539))");
        scripts.Run("log(SplitObjectGUID(65539)) log(SplitObjectGUID(-2)) log(SplitObjectGUID(CreateObjectGUID(4660, 22136)))");
        scripts.Run("log(RoundFloat(0), RoundFloat(0.5), RoundFloat(1.5), RoundFloat(2.5), RoundFloat(2.4999), RoundFloat(1000000.51))");
        scripts.Run("log(RoundFloat(-0.5), RoundFloat(-1.5), RoundFloat(-2.5), RoundFloat(-2.51), RoundFloat(4194303.4), RoundFloat(-4194304))");
        scripts.Run("log(RoundFloat(10000000), RoundFloat(-20000000), RoundFloat(0.1 + 0.4))"); // the first two have no such integer
    });
}

DIFF_TEST(SimulatorLua_Bits, 0x56b4a0)
{
    World world(ctx);
    Compare(world, "bits", [&](World &) {
        Town town(ctx);
        ScriptRunner scripts(town);
        for (const char *function : {"IsBitSet", "SetBit", "ClearBit", "BitwiseAnd", "BitwiseOr", "BitwiseXOr", "BitShiftLeft", "BitShiftRight"}) {
            for (const char *number : {"0", "5", "-1", "-2147483648", "305419896"}) {
                const std::string call = std::string(function) + "(" + number + ", ";
                scripts.Run(("log(" + call + "0), " + call + "1), " + call + "3), " + call + "31), " + call + "32), " + call + "33), " + call + "-7))").c_str());
            }
        }
    });
}

// ---- messages ----

struct MessageServer : FakeObject {
    MessageServer();
};
void LogMessage(cIGZMessage2Standard *message)
{
    const difftest::NotCounted quiet;
    Log("type %x, data %d %x, %d %x, %d %x, %d %x, an object %d, extra %d", message->GetType(), message->HasData1(), message->GetData1(), message->HasData2(),
        message->GetData2(), message->HasData3(), message->GetData3(), message->HasData4(), message->GetData4(), message->HasIGZUnknown(), message->HasExtra());
    void *string = nullptr;
    if (message->HasString() && message->GetString(cRZString::kGZIID_cIGZString, &string)) {
        auto *const text = static_cast<cIGZString *>(string);
        Log("text '%s'", text->ToChar());
        text->Release();
        LogCountsOf(text);
    }
    LogCountsOf(message);
}
MessageServer::MessageServer() : FakeObject(nullptr)
{
    static const SlotTable<14> slots{On(3, [](MessageServer *, cIGZMessage2Standard *message) { return Log("sent"), LogMessage(message), Junk8(true); }),
                                     On(4, [](MessageServer *, cIGZMessage2Standard *message, uint8_t urgent) {
                                         return Log("posted, urgent %u", urgent), LogMessage(message), Junk8(true);
                                     })};
    table = slots.slots;
}

// The messages' blocks, which come from the game's general allocator, from the counted heap: what a function leaves is compared.
void *__cdecl NewMessageBlock(uint32_t size) { return ::operator new(size); }
void __cdecl FreeMessageBlock(void *block) { ::operator delete(block); }
struct MessageBlocks {
    shape::StandIn allocate{0x1be3b0u, &RZMemory::Malloc, &NewMessageBlock};
    shape::StandIn release{0x1be3a1u, &RZMemory::Free, &FreeMessageBlock};
};

DIFF_TEST(SimulatorLua_Messages, 0x56ce50)
{
    World world(ctx);
    const MessageBlocks blocks;
    MessageServer server;
    const CellValue<void *> cell(ctx, 0x10f519c, &server);
    Compare(world, "messages", [&](World &) {
        Town town(ctx);
        town.AddObject(-20);
        ScriptRunner scripts(town);
        scripts.Run("log(nMessaging.SubscribeMessage(-20, 4000000000, 'a tree with a name longer than a small string'))");
        scripts.Run("nMessaging.UnsubscribeMessage(-20, 5, 'tree')");
        scripts.Run("nMessaging.SubscribeMessage(21, 5, 'tree')");
        for (const char *arguments : {"4000000001", "1, 2", "1, 2, 3, 4, 5", "1, 2, 3, 4, 5, 6, 'seven'", "1, true, false, -1", "1, nil, 3", "1, 2, 'a text', 4",
                                      "1, 'a text longer than a small string'", "1, {}, 3, print, 5", "1, 'one', 'two'"})
            scripts.Run((std::string("log(nMessaging.PostMessage(") + arguments + "))").c_str());
    });
}

// ---- the state of the game ----

DIFF_TEST(SimulatorLua_GameState, 0x563e40)
{
    World world(ctx);
    CellValue<uint32_t> options(ctx, 0x10faf94, 0x80001009);
    Compare(world, "state", [&](World &) {
        Town town(ctx);
        ScriptRunner scripts(town);
        options.Set(0x80001009);
        const char *const all = "log(nGameState.GetLotTripInfo()) log(nGameState.GetTransitionsEnabled(), nGameState.GetSaveLotEnabled(), nGameState.GetCurrentState())";
        scripts.Run(all);
        town.trip.mActive = true;
        town.trip.mUnidentified01 = true;
        town.trip.mUnidentified04 = 0x80000004;
        town.trip.mLotNumber = -8;
        town.savesTransition = true;
        town.mode = 0x8ea1056c;
        scripts.Run(all);
        town.trip.mActive = false;
        town.savesTransition = false;
        town.canReset = true;
        scripts.Run(all);
        scripts.Run("log(nGameState.GetInstalledEps())");
        scripts.Run("log(nGameState.IsEPInstalled(0), nGameState.IsEPInstalled(1), nGameState.IsEPInstalled(3), nGameState.IsEPInstalled(12))");
        scripts.Run("log(nGameState.IsEPInstalled(31), nGameState.IsEPInstalled(32), nGameState.IsEPInstalled(33), nGameState.IsEPInstalled(-1))");
    });
}

// ---- the settings ----

struct Settings : FakeObject {
    Settings();
    std::map<std::string, std::unique_ptr<cIGZAny>> values;
};
void LogValue(const cIGZAny *value)
{
    const difftest::NotCounted quiet;
    uint32_t payload;
    std::memcpy(&payload, reinterpret_cast<const char *>(value) + 4, sizeof payload);
    switch (value->GetType()) {
    case gzany::kTypeBoolean: Log("  a flag %u", payload & 0xff); break;
    case gzany::kTypeString: Log("  a text '%s'", static_cast<const gz::AnyString *>(value)->mString->ToChar()); break;
    default: Log("  type %x: %x", value->GetType(), payload);
    }
}
Settings::Settings() : FakeObject(nullptr)
{
    static const SlotTable<15> slots{CountedRef(1), CountedRef(2), On(3, [](Settings *, const GZServiceString *key, const cIGZAny *value) {
                                         return Log("%s =", key->c_str()), LogValue(value), Junk8(true);
                                     }),
                                     On(8, [](Settings *self, const GZServiceString *key) -> cIGZAny * {
                                         const difftest::NotCounted quiet;
                                         const auto found = self->values.find(key->c_str());
                                         return found != self->values.end() ? found->second.get() : nullptr;
                                     })};
    table = slots.slots;
}
struct FrameWork : FakeObject {
    FrameWork();
    Settings settings;
};
FrameWork::FrameWork() : FakeObject(nullptr)
{
    static const SlotTable<20> slots{On(5, [](FrameWork *self, uint32_t service, uint32_t iid, void **out) {
        if (service != 0x0ac1887e || iid != 0x4bb0d269) return Junk8(false);
        ++self->settings.count;
        *out = &self->settings;
        return Junk8(true);
    })};
    table = slots.slots;
}

DIFF_TEST(SimulatorLua_Properties, 0x567110)
{
    World world(ctx);
    FrameWork framework;
    auto &values = framework.settings.values;
    values["signed"] = std::make_unique<gz::AnySint32>(-5);
    values["unsigned"] = std::make_unique<gz::AnyUint32>(0xfffffff0u);
    values["float"] = std::make_unique<gz::AnyFloat32>(0.1f);
    values["yes"] = std::make_unique<gz::AnyBoolean>(uint8_t(1));
    values["no"] = std::make_unique<gz::AnyBoolean>(uint8_t(0));
    values["a text with a name longer than a small string"] = std::make_unique<gz::AnyString>("a text longer than a small string");
    values["odd"] = std::make_unique<gz::AnyAny>(nullptr);
    const CellValue<void *> cell(ctx, 0x10c9378, &framework);
    Compare(world, "properties", [&](World &) {
        Town town(ctx);
        ScriptRunner scripts(town);
        for (const char *name : {"signed", "unsigned", "float", "yes", "no", "a text with a name longer than a small string", "odd", "none"})
            scripts.Run((std::string("log(nGameState.GetProperty('") + name + "'))").c_str());
        framework.settings.LogCount("settings");
        for (const char *name : {"signed", "unsigned", "float", "yes", "a text with a name longer than a small string", "none"}) {
            for (const char *value : {"-3.75", "4000000000", "true", "false", "'a text'", "'a text longer than a small string'"})
                scripts.Run((std::string("log(nGameState.SetProperty('") + name + "', " + value + "))").c_str());
        }
        for (const char *arguments : {"", "'signed'", "'signed', 1, 2", "'signed', nil", "'signed', {}"})
            scripts.Run((std::string("nGameState.SetProperty(") + arguments + ")").c_str());
        framework.settings.LogCount("settings");
    });
}

// ---- businesses ----

struct Business : FakeObject {
    Business();
};
Business::Business() : FakeObject(nullptr)
{
    static const SlotTable<40> slots{CountedRef(1), CountedRef(2), On(4, [](Business *, const PersistKey *key) {
                                         Log("business: key %x %x %x %x", key->mWords[0], key->mWords[1], key->mWords[2], key->mWords[3]);
                                         return Junk8(true);
                                     })};
    table = slots.slots;
}
struct Businesses : FakeObject {
    Businesses();
    std::map<uint32_t, Business *> byLot;
};
Businesses::Businesses() : FakeObject(nullptr)
{
    static const SlotTable<17> slots{On(3, [](Businesses *self, const PersistKey *key, uint32_t iid, void **out) {
                                         const auto &words = key->mWords;
                                         Log("business of %x %x %x %x as %x", words[0], words[1], words[2], words[3], iid);
                                         const auto found = self->byLot.find(words[2]);
                                         if (found == self->byLot.end()) return Junk8(false);
                                         ++found->second->count;
                                         *out = found->second;
                                         return Junk8(true);
                                     }),
                                     On(4, [](Businesses *, Business *business, uint8_t dirty, uint32_t priority, uint32_t mask) {
                                         return Log("add, held %d times, %u %u %x", business->count, dirty, priority, mask), Junk8(true);
                                     }),
                                     On(6, [](Businesses *self, const PersistKey *key) {
                                         Log("delete %x %x %x %x", key->mWords[0], key->mWords[1], key->mWords[2], key->mWords[3]);
                                         return Junk8(self->byLot.count(key->mWords[2]) != 0);
                                     })};
    table = slots.slots;
}
struct BusinessCom : Com {
    Business created;
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0x104f6a6e) return Com::GetClassObject(classId, iid, out);
        Log("a new business as %x", iid);
        ++created.count;
        *out = &created;
        return Junk8(true);
    }
};

DIFF_TEST(SimulatorLua_Businesses, 0x56c0a0)
{
    World world(ctx);
    const MessageBlocks blocks;
    MessageServer server;
    const CellValue<void *> cell(ctx, 0x10f519c, &server);
    CellValue<uint32_t> options(ctx, 0x10faf94, 0x1008);
    BusinessCom com;
    gCom = &com;
    Compare(world, "businesses", [&](World &) {
        Town town(ctx);
        Hood &hood = town.AddHood(nullptr);
        town.AddLot(hood, 13).persist.group = 0x7f000013;
        town.AddLot(hood, -14).persist.group = 0x7f000014;
        Business shop;
        Businesses businesses;
        businesses.byLot[uint32_t(-14)] = &shop;
        ScriptRunner scripts(town);
        options.Set(0x1008);
        scripts.Run("nBusiness.LotHasBusiness(13)"); // no context
        scripts.Run("nBusiness.CreateBusiness(13)");
        scripts.Run("nBusiness.RemoveBusiness(13)");
        town.persistContexts[0xd0590041] = &businesses;
        scripts.Run("log(nBusiness.LotHasBusiness(13), nBusiness.LotHasBusiness(-14))");
        scripts.Run("log(nBusiness.CreateBusiness(13))");
        scripts.Run("nBusiness.CreateBusiness(-14)"); // it has one
        scripts.Run("log(nBusiness.RemoveBusiness(13), nBusiness.RemoveBusiness(-14))");
        for (const char *script : {"nBusiness.LotHasBusiness(15)", "nBusiness.CreateBusiness(15)", "nBusiness.RemoveBusiness(15)"}) scripts.Run(script);
        options.Set(0x1007); // the expansion pack is not there
        scripts.Run("log(nBusiness.LotHasBusiness(-14), nBusiness.LotHasBusiness(15))");
        shop.LogCount("business");
        com.created.LogCount("new business");
        com.created.count = 0;
    });
    gCom = &world.com;
}

} // namespace
