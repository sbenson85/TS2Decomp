// Differential tests for the want simulator's cheat commands (src/ts/cTSWantCheats.h):
//   - cAspirationCheat (vtable 0xdcb348), cAspirationLevelCheat (0xdcb448), cAspirationPointsCheat (0xdcb3bc) and
//     cDumpWants (0xdcb278), 0xc bytes each, and dumpWants' 0x498ae0 FindNeighborId.
//
// A command is an object with the image's table on the original's side, as cTSWantSimulator::Init (0x4905e0) builds it
// inline, and ours on ours. Both run on the same command lines, parsed by the real cArguments, in the world of
// tests/ui_vacation_dialogs_fx.h with a want simulator that logs what it is told. The logs must be the same.
//
// Where a test asks less than "the same calls in the same order" (also in the status rows' notes): getters without an
// effect are not compared, neither how often nor in which order they are asked; so 0x48c5b0's question for the switch -f,
// whose answer it drops, is left out of ours.
#include "ui_vacation_dialogs_fx.h"
#include "vt_pairs.h"

#include "gz/cArguments.h"
#include "gz/cIGZMessage2Standard.h"
#include "ts/cTSWantCheats.h"

#include <algorithm>
#include <iterator>
#include <random>

extern "C" const uint8_t ts2_cAspirationCheat_vftable, ts2_cAspirationLevelCheat_vftable,
    ts2_cAspirationPointsCheat_vftable, ts2_cDumpWants_vftable;
#pragma comment(linker, "/alternatename:_ts2_cAspirationCheat_vftable=??_7cAspirationCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAspirationLevelCheat_vftable=??_7cAspirationLevelCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAspirationPointsCheat_vftable=??_7cAspirationPointsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cDumpWants_vftable=??_7cDumpWants@@6B@")

namespace {

using namespace vacdlg;

const vtpair::Entry kVtPairs[] = {
    {"cAspirationCheat", cAspirationCheat::kVTable, []() -> const void * { return &ts2_cAspirationCheat_vftable; }},
    {"cAspirationLevelCheat", cAspirationLevelCheat::kVTable,
     []() -> const void * { return &ts2_cAspirationLevelCheat_vftable; }},
    {"cAspirationPointsCheat", cAspirationPointsCheat::kVTable,
     []() -> const void * { return &ts2_cAspirationPointsCheat_vftable; }},
    {"cDumpWants", cDumpWants::kVTable, []() -> const void * { return &ts2_cDumpWants_vftable; }},
};
REGISTER_VT_PAIRS(kVtPairs);

int32_t I(uint32_t value) { return static_cast<int32_t>(value); }
std::string Sim(uint32_t id) { return N(static_cast<int16_t>(id)); } // a sim's id is a word: the rest may be anything

// The real parser's arguments, which tell how many words the command asked for. `anyNumber`: it gets them all the same.
struct LoggedArguments : nGZCommandParser::cArguments {
    bool anyNumber = false;
    const char *const *Positional(uint32_t *count, uint32_t least, uint32_t most) override
    {
        Log("asks for " + N(I(least)) + " to " + N(I(most)) + " words");
        return anyNumber ? cArguments::Positional(count, 0, 100) : cArguments::Positional(count, least, most);
    }
};

struct PersonFake : Obj {
    uint32_t neighborId;
    uint32_t points = 0; // person data 0xa1, in tens
    PersonFake(const std::string &label, uint32_t id) : Obj(label), neighborId(id)
    {
        On<10, 2>([this](const uint32_t *a) {
            Log(name + ".GetPersonData(" + X(a[0]) + "," + N(I(a[1])) + ")");
            return 0x5a5a0000u | (points & 0xffff); // only ax is the answer
        });
        On<11, 3>([this](const uint32_t *a) {
            Log(name + ".SetPersonData(" + X(a[0]) + "," + N(I(a[1])) + "," + N(I(a[2])) + ")");
            return 0u;
        });
        On<57, 0>([this](const uint32_t *) { return 0x5a5a0000u | (neighborId & 0xffff); });
    }
};

struct CheatWorld : World {
    Obj wants{"wants"}, *wantsObj = &wants;
    PersonFake selected{"selected", 21}, second{"second", 0xfff0}, third{"third", 5};
    Obj *selectedObj = &selected;
    std::vector<void *> persons{&second, &selected, &third};
    int32_t rewardPoints = 370;

    explicit CheatWorld(difftest::Context &ctx) : World(ctx)
    {
        difftest::NotCounted quiet;
        cells.Set(0x10f519c, &messageServer);
        globals.GetObj<4>(wantsObj);
        objects.GetObj<39>(selectedObj);
        objects.On<45, 0>([this](const uint32_t *) { return U(&persons); });
        neighbors.On<15, 2>([this](const uint32_t *a) {
            if (a[1] & 0xff) Log("the next of all neighbours");
            uint32_t next = 0x10000; // the ids are words
            for (const auto &entry : neighborById) {
                const uint32_t id = static_cast<uint16_t>(entry.first);
                if (id > (a[0] & 0xffff)) next = (std::min)(next, id);
            }
            return 0x5a5a0000u | (next & 0xffff);
        });
        wants.On<15, 1>([this](const uint32_t *a) {
            if (a[0] != U(selectedObj)) Log("the points of another");
            return static_cast<uint32_t>(rewardPoints);
        });
        wants.On<31, 2>([](const uint32_t *a) {
            return Log("wants.SpendRewardPoints(" + NameOf(a[0]) + "," + N(I(a[1])) + ")"), 0u;
        });
        wants.On<40, 3>([](const uint32_t *a) {
            Log("wants.SetAspirationScore(" + NameOf(a[0]) + "," + N(I(a[1])) + "," + N(I(a[2])) + ")");
            return 0u;
        });
        wants.On<41, 2>([](const uint32_t *a) {
            return Log("wants.MidpointScoreForPerson(" + NameOf(a[0]) + "," + N(I(a[1])) + ")"), 0u;
        });
        wants.On<36, 1>([](const uint32_t *a) { return Log("wants.RecheckWants(" + Sim(a[0]) + ")"), 0u; });
        wants.On<45, 1>([](const uint32_t *a) { return Log("wants.ResetMemories(" + Sim(a[0]) + ")"), 0u; });
        wants.On<46, 1>([](const uint32_t *a) { return Log("wants.ClearMemoryFlags(" + Sim(a[0]) + ")"), 0u; });
        wants.On<52, 4>([](const uint32_t *a) {
            Log("wants.DumpScoredWants(" + Sim(a[0]) + ", history " + N(a[1] & 0xff) + ", plain names " + N(a[2] & 0xff) +
                ", keep options " + N(a[3] & 0xff) + ")");
            return 0u;
        });
        wants.On<53, 0>([](const uint32_t *) { return Log("wants.WriteDebugXml"), 0u; });
        wants.On<54, 1>([](const uint32_t *a) { return Log("wants.ValidateDefinitions(" + N(a[0] & 0xff) + ")"), 0u; });
        wants.On<56, 0>([](const uint32_t *) { return Log("wants.TogglePaused"), 0u; });
        wants.On<58, 0>([](const uint32_t *) { return Log("wants.SaveTreeTestCase"), true; });
        wants.On<59, 0>([](const uint32_t *) { return Log("wants.RunTreeTests"), true; });
        wants.On<60, 1>([](const uint32_t *a) { return Log("wants.LoadMemoryHistory(" + Sim(a[0]) + ")"), 0u; });
        wants.On<61, 1>([](const uint32_t *a) { return Log("wants.SaveMemoryHistory(" + Sim(a[0]) + ")"), 0u; });
        messageServer.On<4, 2>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            Log("post " + X(message->GetType()) + (message->HasData1() ? " with data" : "") + " about " +
                (message->HasIGZUnknown() ? NameOf(U(message->GetIGZUnknown())) : "nothing") + ", urgent " +
                N(a[1] & 0xff));
            return true;
        });
        watched.insert(watched.end(), {&wants, &selected, &second, &third, &messageServer, &objects, &neighbors});
        for (const auto &[id, first] : std::initializer_list<std::pair<int16_t, const char *>>{
                 {3, "Bella"}, {5, "Mortimer"}, {21, "Dina"}, {40, "bella"}, {77, "Clear"}, {-16, "Nervous"}}) {
            AddNeighbor(id, 0x700u + static_cast<uint32_t>(id), first, "Goth");
        }
        gLog.clear();
    }
};

struct Kind {
    const char *name;
    uint32_t table;
    cCheatCommand *(*make)();
};
template <class T> Kind KindOf(const char *name)
{
    return {name, T::kVTable, []() -> cCheatCommand * { return new T; }};
}
const Kind kAspiration = KindOf<cAspirationCheat>("aspiration"), kLevel = KindOf<cAspirationLevelCheat>("aspirationLevel"),
           kPoints = KindOf<cAspirationPointsCheat>("aspirationPoints"), kDump = KindOf<cDumpWants>("dumpWants");

cCheatCommand *Make(const Kind &kind, bool ours)
{
    if (ours) return kind.make();
    auto *const words = static_cast<uint32_t *>(::operator new(sizeof(cCheatCommand)));
    words[0] = U(GameAddress<void>(kind.table)), words[1] = 0, words[2] = 0;
    return reinterpret_cast<cCheatCommand *>(words);
}

// Runs `line` after the command's name on both sides. The original's log must hold `expected` ("" for any).
void CompareLine(difftest::Context &ctx, const Kind &kind, const std::string &line, const std::string &expected = "",
                 const std::function<void(CheatWorld &)> &tweak = [](CheatWorld &) {}, bool anyNumber = false)
{
    std::vector<std::string> original;
    for (bool ours : {false, true}) {
        CheatWorld world(ctx);
        tweak(world);
        cCheatCommand *const command = Make(kind, ours);
        LoggedArguments args;
        args.anyNumber = anyNumber;
        args.Parse((std::string(kind.name) + " " + line).c_str(), true, true);
        gLog.clear();
        {
            difftest::AllocationCounter counter;
            CallSlot<void>(command, 4, static_cast<nGZCommandParser::cIArguments *>(&args));
            const int64_t blocks = counter.Blocks();
            Log("blocks left " + N(static_cast<int32_t>(blocks)));
        }
        CallSlot<void *>(command, 9, 1u);
        world.LogReferences();
        if (!ours) {
            original = gLog;
            bool found = expected.empty();
            for (const std::string &entry : original) found = found || entry == expected;
            ++ctx.cases;
            if (!found) ctx.Fail("%s %s: the original's log has no '%s'", kind.name, line.c_str(), expected.c_str());
        } else {
            SameLogs(ctx, std::string(kind.name) + " " + line, original, gLog);
        }
    }
}
void NobodySelected(CheatWorld &world) { world.selectedObj = nullptr; }

const char *const kNumbers[] = {"0",  "7",   "-7",  "99",    "100",        "101",         "-99",       "-100", "-101",
                                "250", "0x20", "010", "-0x3f", "2147483647", "-2147483648", "99999999999", "12b",  "many"};

} // namespace

DIFF_TEST(WantCheats_NamesAndLifetime, 0x491a60) // and 0x491a70, 0x491a80, 0x491a90, 0x487d90, 0x487da0, 0x487db0, 0x487dc0
{
    Stands stands;
    for (const Kind &kind : {kAspiration, kLevel, kPoints, kDump}) {
        std::vector<std::string> original;
        for (bool ours : {false, true}) {
            gLog.clear();
            cCheatCommand *command = Make(kind, ours);
            Log(std::string("name ") + CallSlot<const char *>(command, 5));
            // The sentences are ours (DEVIATION(prose)): compared are the "[num]" syntax in front, where there is one,
            // and that there is a text.
            const auto syntax = [](const char *text) {
                const std::string s = text ? text : "";
                return s.empty() ? std::string("none") : s[0] == '[' ? s.substr(0, s.find(']') + 1) : std::string("text");
            };
            Log("description " + syntax(CallSlot<const char *>(command, 10)));
            for (uint32_t which : {0u, 1u}) Log("help " + syntax(CallSlot<const char *>(command, 6, which)));
            // Slot 9, the deleting destructor (0x3a0650, folded): frees the block for an odd flag only.
            for (uint32_t flags : {0u, 2u, 1u, 3u}) {
                command = Make(kind, ours);
                difftest::FreeRecorder frees;
                void *const result = CallSlot<void *>(command, 9, flags);
                frees.Stop();
                const bool freed = frees.Freed(command);
                Log("deleted with " + N(I(flags)) + (result == command ? ", itself" : ", another") + (freed ? ", freed" : ", kept"));
                if (!freed) ::operator delete(command);
            }
            // The last reference frees it.
            command = Make(kind, ours);
            Log("references " + N(I(CallSlot<uint32_t>(command, 1))) + " " + N(I(CallSlot<uint32_t>(command, 1))) + " " +
                N(I(CallSlot<uint32_t>(command, 2))));
            difftest::FreeRecorder frees;
            const uint32_t left = CallSlot<uint32_t>(command, 2);
            frees.Stop();
            Log("released " + N(I(left)) + (frees.Freed(command) ? ", freed" : ", kept"));
            if (!ours) original = gLog;
            else SameLogs(ctx, kind.name, original, gLog);
        }
        ++ctx.cases;
        if (original.empty() || original[0] != std::string("name ") + kind.name) ctx.Fail("%s: another command", kind.name);
    }
}

DIFF_TEST(WantCheats_Aspiration, 0x48c070)
{
    Stands stands;
    CompareLine(ctx, kAspiration, "meter 40", "wants.SetAspirationScore(selected,40,1)");
    CompareLine(ctx, kAspiration, "score 400", "wants.SetAspirationScore(selected,400,0)");
    CompareLine(ctx, kAspiration, "reward 100", "wants.SpendRewardPoints(selected,270)");
    for (const char *what : {"meter", "score", "reward", "Meter", "SCORE", "rewards", "7", ""}) {
        CompareLine(ctx, kAspiration, what);
        for (const char *number : kNumbers) {
            const std::string line = std::string(what) + " " + number;
            CompareLine(ctx, kAspiration, line);
            CompareLine(ctx, kAspiration, line, "", NobodySelected);
        }
    }
    CompareLine(ctx, kAspiration, "meter 40", "blocks left 0", NobodySelected);
    // More words than the command takes, for the way it goes through them.
    const char *const words[] = {"meter", "score", "reward", "5", "-60", "x"};
    for (uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 rng(seed);
        std::string line;
        for (uint32_t n = rng() % 8; n > 0; --n) line += std::string(line.empty() ? "" : " ") + words[rng() % std::size(words)];
        const int32_t points = static_cast<int32_t>(rng() % 2000) - 1000;
        CompareLine(ctx, kAspiration, line, "", [points](CheatWorld &w) { w.rewardPoints = points; }, true);
    }
}

DIFF_TEST(WantCheats_AspirationLevel, 0x48c290)
{
    Stands stands;
    CompareLine(ctx, kLevel, "Gold", "wants.MidpointScoreForPerson(selected,4)");
    // The original compares four letters of "Platinum", so the whole word is no level's name.
    CompareLine(ctx, kLevel, "Platinum", "wants.MidpointScoreForPerson(selected,0)");
    CompareLine(ctx, kLevel, "plat", "wants.MidpointScoreForPerson(selected,5)");
    for (const char *name : {"Failure", "Bad", "Neutral", "Green", "Gold", "Plat", "Platinum"}) {
        std::string upper = name, lower = name, shorter = name;
        for (char &c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        for (char &c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        shorter.pop_back();
        for (const std::string &line : {std::string(name), upper, lower, shorter, std::string(name) + "s", "3" + lower})
            CompareLine(ctx, kLevel, line);
        CompareLine(ctx, kLevel, name, "", NobodySelected);
    }
    for (const char *number : kNumbers) CompareLine(ctx, kLevel, number);
    CompareLine(ctx, kLevel, "", "", [](CheatWorld &) {}, true);
    CompareLine(ctx, kLevel, "2 3", "", [](CheatWorld &) {}, true);
}

DIFF_TEST(WantCheats_AspirationPoints, 0x48c430)
{
    Stands stands;
    CompareLine(ctx, kPoints, "55", "selected.SetPersonData(0xa1,5,1)");
    CompareLine(ctx, kPoints, "55", "post 0x2d2fa4e9 about selected, urgent 0");
    for (const char *number : kNumbers) {
        for (uint32_t points : {0u, 12u, 0x7fffu, 0x8000u, 0xfffdu})
            CompareLine(ctx, kPoints, number, "", [points](CheatWorld &w) { w.selected.points = points; });
        CompareLine(ctx, kPoints, number, "", NobodySelected);
    }
    CompareLine(ctx, kPoints, "", "", [](CheatWorld &) {}, true);
    CompareLine(ctx, kPoints, "4 5", "", [](CheatWorld &) {}, true);
}

DIFF_TEST(WantCheats_DumpWants, 0x48c5b0)
{
    Stands stands;
    const char *const commands[] = {"history", "clear",         "recheck",  "unpurge", "ids",    "verify",
                                    "import",  "skipCheckTree", "makeTest", "runTest", "export", "IDS",
                                    "Clear",   "HISTORY",       "historys", "21",      "Bella",  "nobody"};
    const char *const sims[] = {"", "21", "dina", "Mortimer", "999", "nobody", "-16", "0"};
    const char *const switches[] = {"", " -a", " -d", " -v", " -f", " -a -d -v", " -x", " -A"};
    CompareLine(ctx, kDump, "", "wants.DumpScoredWants(21, history 0, plain names 0, keep options 0)");
    CompareLine(ctx, kDump, "history 5 -d", "wants.DumpScoredWants(5, history 1, plain names 1, keep options 0)");
    CompareLine(ctx, kDump, "clear mortimer", "wants.ResetMemories(5)");
    CompareLine(ctx, kDump, "unpurge", "wants.ClearMemoryFlags(-16)");
    CompareLine(ctx, kDump, "verify -v", "wants.ValidateDefinitions(1)");
    CompareLine(ctx, kDump, "clear", "blocks left 0", NobodySelected);
    // Neither a switch nor the word after it is the command's second word, whatever a sim is called.
    CompareLine(ctx, kDump, "clear -d 5", "wants.ResetMemories(21)",
                [](CheatWorld &w) { w.AddNeighbor(50, 0x750, "-d", "Goth"); });
    CompareLine(ctx, kDump, "5 -a 3 -d mortimer", "wants.DumpScoredWants(5, history 0, plain names 1, keep options 1)");
    for (const char *set : switches) CompareLine(ctx, kDump, set);
    for (const char *command : commands) {
        for (const char *sim : sims) {
            const std::string line = std::string(command) + " " + sim;
            CompareLine(ctx, kDump, line);
            CompareLine(ctx, kDump, line, "", NobodySelected);
            CompareLine(ctx, kDump, line, "", [](CheatWorld &w) { w.selected.neighborId = 0; });
        }
        for (const char *set : switches) CompareLine(ctx, kDump, command + std::string(set));
        CompareLine(ctx, kDump, command, "", [](CheatWorld &w) { w.persons.clear(); });
    }
}

DIFF_TEST(WantCheats_FindNeighborId, 0x498ae0)
{
    Stands stands;
    const auto find = [&ctx](const std::string &text, bool nobody) {
        uint32_t found[2];
        for (int side = 0; side < 2; ++side) {
            CheatWorld world(ctx);
            if (nobody) world.neighborById.clear();
            const cRZString words(text);
            difftest::AllocationCounter counter;
            found[side] = side == 0 ? ctx.Original<uint16_t(__cdecl *)(const cRZString &)>(0x498ae0)(words)
                                    : cDumpWants::FindNeighborId(words);
            const int64_t blocks = counter.Blocks();
            ++ctx.cases;
            if (blocks != 0 || !gLog.empty()) ctx.Fail("'%s': blocks left, or an unexpected call", text.c_str());
        }
        ++ctx.cases;
        if (found[0] != found[1]) ctx.Fail("'%s': original %u, ours %u", text.c_str(), found[0], found[1]);
        return found[0];
    };
    ++ctx.cases;
    if (find("bella", false) != 3 || find("Nervous", false) != 0xfff0 || find("0x15", false) != 21)
        ctx.Fail("the original finds other neighbours than the world has");
    for (const char *text : {"Bella", "BELLA", "bella", "Bell", "Bellas", "clear", "Goth", "", "3", "05", "5x", "0", "0x0", "21",
                             "22", "-16", "65520", "65541", "65536", "-1", "32768", " 40", "x40", "a name longer than a small string"}) {
        for (bool nobody : {false, true}) find(text, nobody);
    }
}
