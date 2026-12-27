// Differential tests for the business rewards' dialog (docs/subsystems/ui-game.md):
//   - cTSWinProcBusinessRewards      (0xf8 bytes, vtables 0xdfc57c, +8 0xdfc5f4)
//   - cTSWinProcBusinessRewardPopup  (0xd8 bytes, 0xdfc608, +8 0xdfc688)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h); functions without a slot are called at their RVA, on our
// side through their hook row. The image functions (0x7444d5, 0x74206a, 0x7422fc, 0x741d03) and the UI scripts' loader
// (0xb41b50) are stood in on both sides; everything else runs, down to the fakes of the game's interfaces.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - 0x77cb4a (at 0x77cb85), 0x77cf60 (at 0x77d11e), 0x77d3c6 (at 0x77d442),
//     0x77d489 (at 0x77d4b0), 0x77d537 (at 0x77d62f), 0x77dd26 (at 0x77ddae),
//     0x77de6e (at 0x77debe):
//     getters without an effect are not compared, neither how often nor in which order they are asked; their answers
//     show in what the code does.
//   - 0x77da19 (SetContent) without a picture measures a null one at 0x77dafa; only run where the popup has no place
//     for a picture. Ours keeps the old picture.
//   - 0x77c968 (AcceptRewards) without a controller object calls through null at 0x77caa4; not run with a reward
//     chosen. Ours records the reward and runs no script.
//   - 0x77c968: a flag's three upper bytes, which the value made at 0x77ca7c leaves as they were on the stack; a flag is
//     read as a byte. Ours clears them.
#include "ui_winproc_business_rewards_fx.h"
#include "vt_pairs.h"

#include "gz/cGZScriptableControlSet.h"
#include "ts/DataTableValue.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace rewfx;
using Rewards = cTSWinProcBusinessRewards;
using RewardPopup = cTSWinProcBusinessRewardPopup;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBusinessRewards+0", Rewards::kOriginalVTable, &Rewards::OwnVTable},
    {"cTSWinProcBusinessRewards+8", Rewards::kOriginalFilterVTable, &Rewards::OwnFilterVTable},
    {"cTSWinProcBusinessRewardPopup+0", RewardPopup::kOriginalVTable, &RewardPopup::OwnVTable},
    {"cTSWinProcBusinessRewardPopup+8", RewardPopup::kOriginalFaceVTable, &RewardPopup::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the owner's data and the scripts' names -------------------------------------------------------------------------

std::string Show(const DataTableValue &value)
{
    if (value.GetKind() == DataTableValue::kString) return std::string("'") + value.GetString() + "'";
    if (value.GetKind() == DataTableValue::kBool) return value.AsFlagByte() ? "true" : "false";
    return N(static_cast<int32_t>(value.GetKind())) + ":" + N(value.AsInt());
}

// fakes: cITSStringPool, cITSCommonSystem
struct StringPool : Obj {
    std::set<std::string> texts;
    int32_t held = 0;
    Obj common{"common"};
    StringPool() : Obj("stringPool")
    {
        On<6, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            ++held;
            return U(texts.insert(reinterpret_cast<const char *>(a[0])).first->c_str());
        });
        On<7, 1>([this](const uint32_t *) { return static_cast<uint32_t>(--held); });
        common.On<20, 0>([this](const uint32_t *) { return U(this); });
    }
};

// fakes: cITSDataTables. One table, with the points and a flag for each reward.
struct OwnerData : Obj {
    int32_t points = 4;
    std::map<std::string, uint32_t> flags;
    OwnerData() : Obj("data")
    {
        On<27, 3>([](const uint32_t *a) {
            Log("data.SetValue(" + N(static_cast<int32_t>(a[0])) + "," + Show(*reinterpret_cast<const DataTableValue *>(a[1])) +
                "," + Show(*reinterpret_cast<const DataTableValue *>(a[2])) + ")");
            return 1u;
        });
        On<29, 2>([this](const uint32_t *a) {
            return Junk(a[0] == 1 && Entry(reinterpret_cast<const DataTableValue *>(a[1])->GetString()));
        });
        On<33, 2>([this](const uint32_t *a) {
            const bool known = a[0] == 1 && std::strcmp(reinterpret_cast<const char *>(a[1]), "Reward Points") == 0;
            return static_cast<uint32_t>(known ? points : -999);
        });
        On<35, 2>([this](const uint32_t *a) {
            const uint32_t *const flag = a[0] == 1 ? Entry(reinterpret_cast<const char *>(a[1])) : nullptr;
            if (!flag) Log("a flag asked without an entry");
            return flag ? 0xabcdef00u | *flag : 0xabcdef00u;
        });
    }
    const uint32_t *Entry(const char *name) const
    {
        for (const auto &flag : flags)
            if (flag.first == name) return &flag.second;
        return nullptr;
    }
};

// fakes: cITSScriptParser, cIGZLua5, cIGZLua5Thread. A Lua stack, with what the rewards' names are read by.
struct Lua : Obj {
    enum Type : int32_t { kNil = 0, kNumber = 3, kString = 4, kTable = 5 };
    struct Value {
        int32_t type = kNil;
        double number = 0;
        const char *text = "";
    };
    static Value Number(double number) { return {kNumber, number, ""}; }
    static Value String(const char *text) { return {kString, 0, text}; }

    Obj owner{"parserOwner"}, parser{"parser"}, interpreter{"interpreter"};
    std::vector<Value> stack{Number(99)}; // something is on it already
    std::vector<std::pair<Value, Value>> names;
    int32_t globalType = kTable;
    size_t next = 0;

    Lua() : Obj("lua")
    {
        owner.On<67, 0>([this](const uint32_t *) { return U(&parser); });
        parser.On<14, 2>([this](const uint32_t *a) { return interpreter.Query(a[0], a[1]); });
        interpreter.faces[0x6b2811a6] = &interpreter;
        interpreter.On<3, 0>([this](const uint32_t *) { return U(this); });
        On<14, 0>([this](const uint32_t *) { return static_cast<uint32_t>(stack.size()); });
        On<19, 1>([this](const uint32_t *a) {
            stack.resize(stack.size() - a[0]);
            return 0u;
        });
        On<24, 1>([this](const uint32_t *a) { return static_cast<uint32_t>(At(a[0]).type); });
        table[42] = reinterpret_cast<void *>(&ToNumber);
        On<44, 1>([this](const uint32_t *a) { return U(At(a[0]).text); });
        On<50, 0>([this](const uint32_t *) { return Push({}); });
        On<53, 1>([this](const uint32_t *a) { return Push(String(reinterpret_cast<const char *>(a[0]))); });
        On<59, 1>([this](const uint32_t *a) {
            Log("lua.GetTable(" + N(static_cast<int32_t>(a[0])) + ",'" + stack.back().text + "')");
            stack.back() = {globalType, 0, ""};
            return 0u;
        });
        On<82, 1>([this](const uint32_t *a) {
            // How a table is walked: with nil first, then with the key before.
            if (At(a[0]).type != kTable || (next == 0) != (stack.back().type == kNil)) std::abort();
            stack.pop_back();
            if (next == names.size()) {
                next = 0;
                return 0u;
            }
            Push(names[next].first);
            Push(names[next].second);
            ++next;
            return 1u;
        });
    }
    uint32_t Push(const Value &value)
    {
        difftest::NotCounted quiet;
        stack.push_back(value);
        return 0;
    }
    const Value &At(uint32_t index) const
    {
        const auto i = static_cast<int32_t>(index);
        return stack[static_cast<size_t>(i < 0 ? static_cast<int32_t>(stack.size()) + i : i - 1)];
    }
    static double __fastcall ToNumber(Obj *self, void *, uint32_t index) { return static_cast<Lua *>(self)->At(index).number; }
};

// fakes: cITSBehaviorConstants
struct Constants : Obj {
    std::vector<int16_t> values;
    Constants(const std::string &label, std::vector<int16_t> list) : Obj(label), values(std::move(list))
    {
        faces[0x5b267c89] = this;
        On<9, 0>([this](const uint32_t *) { return static_cast<uint32_t>(values.size()); });
        On<11, 1>([this](const uint32_t *a) { // only ax is the answer; 0 for one that is not there
            return 0x5a5a0000u | static_cast<uint16_t>(a[0] < values.size() ? values[a[0]] : 0);
        });
    }
};

// ---- the dialog's world ----------------------------------------------------------------------------------------------

constexpr uint32_t kRewardGroup = 0x44440001;

struct RewardsWorld : FxWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, title{"title", Rewards::kTitleText}, points{"points", Rewards::kPointsText};
    Win track1{"track1", 0xab01}, track2{"track2", 0xab02}, track3{"track3", 0xab03}, track4{"track4", 0xab04};
    PopupParts popup{RewardPopup::kPicture, RewardPopup::kTitle, RewardPopup::kDescription};
    Buffer panelMask{"panelMask", 32, 32};
    StringPool pool;
    OwnerData data;
    Obj *dataObj = &data;
    Lua lua;
    Neighbor *owner;
    Record *rewards;
    std::map<uint32_t, Constants *> constants;
    Obj treeOwner{"treeOwner"};
    std::map<int32_t, Obj *> pictures; // by reward index
    int32_t panels = 0;
    std::function<void(Win &)> tweakPanel = [](Win &) {};

    explicit RewardsWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        scripts[Rewards::kScriptInstance] = &dialog;
        scripts[RewardPopup::kScriptInstance] = &popup.window;
        makePanel = [this] { return MakePanel(); };
        popup.Watch(*this);
        dialog.parent = &host;
        dialog.width = 401, dialog.height = 300;
        for (Win *window : {&host, &dialog, &title, &points, &track1, &track2, &track3, &track4}) Watch(*window);
        dialog.children = {&title, &points, &track1, &track2, &track3, &track4};
        captions[&title].mString = "Rewards of %s";
        properties = {{"kNumRewardTracks", "2"}, {"kNumRewardsPerTrack", "4"}};
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modal();
            return 0x1234u;
        });

        cells.Set(0x10faf64, &pool.common);
        cells.Set(0x10fc59c, &pool); // the original's cached pool, with its guard
        cells.Set(0x10fc5a0, 0x80000000u);
        cells.Set(0x10cc290, &lua.owner);
        for (const Obj *object : std::initializer_list<const Obj *>{&lua, &lua.parser, &lua.interpreter, &data, &panelMask})
            watched.push_back(object);

        // Three tracks: of three rewards, of two and of four; the last track's id does not fit in 15 bits.
        rewards = &AddRecord(0x50728f08, "rewards", kRewardGroup);
        AddConstants(0x1000, {0x1001, 0x1002, static_cast<int16_t>(0x9003)});
        AddConstants(0x1001, {11, 12, 13});
        AddConstants(0x1002, {21, -3});
        AddConstants(0x9003, {31, 32, 33, 34});
        rewards->behavior.On<29, 3>([this](const uint32_t *a) {
            Log("GetConstants(" + X(a[0]) + ")");
            const auto found = constants.find(a[0]);
            if (found != constants.end()) return found->second->Query(a[1], a[2]);
            Put(a[2], nullptr);
            return false;
        });
        lua.names = {{Lua::Number(11), Lua::String("eleven")},      {Lua::Number(12), Lua::String("twelve")},
                     {Lua::String("a key"), Lua::String("no")},     {Lua::Number(13), Lua::String("thirteen")},
                     {Lua::Number(21), Lua::String("twenty-one")},  {Lua::Number(21), Lua::Number(5)},
                     {Lua::Number(-3), Lua::String("minus three")}, {Lua::Number(31), Lua::String("thirty-one")},
                     {Lua::Number(32), Lua::String("thirty-two")},  {Lua::Number(33), Lua::String("thirty-three")},
                     {Lua::Number(34), Lua::String("thirty-four")}};
        data.flags = {{"eleven", 1}, {"twenty-one", 0}, {"thirty-one", 1}, {"thirty-three", 2}, {"thirty-four", 0}};

        // Of every size next to the icons' 32 x 32; 13 has none.
        AddPicture(11, 32, 32), AddPicture(12, 64, 32), AddPicture(21, 32, 64), AddPicture(-3, 16, 32);
        AddPicture(31, 32, 16), AddPicture(32, 33, 32), AddPicture(33, 32, 33), AddPicture(34, 31, 32);
        picture = [this](uint32_t index) { return vacdlg::Find(pictures, static_cast<int32_t>(index)); };
        for (int32_t index : {11, 12, 13, 21, -3, 31, 32, 33, 34})
            Text_(kRewardGroup, 0x93, static_cast<uint16_t>(index), "title " + N(index) + "|gives " + N(index) + "|more");

        owner = &AddNeighbor(41, 141, "Al", "Dee");
        owner->On<14, 1>([this](const uint32_t *a) { return (a[0] & 0xff) == 1 ? U(dataObj) : 0u; });
        controller.On<89, 0>([this](const uint32_t *) { return U(&treeOwner); });
    }
    void AddConstants(uint32_t id, std::vector<int16_t> values)
    {
        constants[id] = &Make<Constants>("constants" + X(id), std::move(values));
    }
    void AddPicture(int32_t index, uint32_t width, uint32_t height)
    {
        pictures[index] = &Make<Buffer>("picture" + N(index), width, height);
    }
    Win *MakePanel()
    {
        difftest::NotCounted quiet;
        const std::string name = "panel" + N(++panels);
        Win &panel = Make<Win>(name, 0x99u);
        panel.width = 80 + panels;
        panel.height = 60 + panels;
        const auto control = [&](Control &made) {
            Watch(made.window);
            made.window.screen[0] += panels;
            panel.children.push_back(&made);
        };
        control(Make<Button>(name + ".button", static_cast<uint32_t>(Rewards::kPanelButton)));
        control(Make<Button>(name + ".ownedButton", static_cast<uint32_t>(Rewards::kPanelOwnedButton)));
        Bitmap &icon = Make<Bitmap>(name + ".icon", static_cast<uint32_t>(Rewards::kPanelIcon));
        Bitmap &ownedIcon = Make<Bitmap>(name + ".ownedIcon", static_cast<uint32_t>(Rewards::kPanelOwnedIcon));
        Bitmap &mask = Make<Bitmap>(name + ".mask", static_cast<uint32_t>(Rewards::kPanelMask));
        icon.window.width = icon.window.height = ownedIcon.window.width = ownedIcon.window.height = 32;
        mask.image = &panelMask;
        control(icon);
        control(ownedIcon);
        control(mask);
        for (uint32_t mark : {0xaa01u, 0xaa02u, 0xaa0bu, 0xaa10u, 0xaa11u}) {
            Win &window = Make<Win>(name + "." + X(mark), mark);
            window.flags = mark & 1; // some are shown in the script
            panel.children.push_back(&window);
        }
        tweakPanel(panel);
        return &panel;
    }
    // A reward's button, once its panel is made.
    Button *ButtonOf(uint32_t track, uint32_t reward)
    {
        return static_cast<Button *>(dialog.Find(0x10000000 | track << 16 | reward, true));
    }
};

using Tweak = std::function<void(RewardsWorld &)>;
const Tweak kPlain = [](RewardsWorld &) {};

std::string CountsOf(const Rewards::RewardCounts &counts)
{
    std::string text;
    for (const auto &count : std::map<int32_t, int32_t>(counts.begin(), counts.end()))
        text += " " + N(count.first) + ":" + N(count.second);
    return text;
}
void LogRewards(Rewards *dialog, RewardsWorld &world)
{
    difftest::NotCounted quiet;
    Log(std::string(dialog->mShowing ? "showing" : "not showing") + ", id " + N(dialog->mNeighborId) + ", window " +
        NameOf(U(dialog->mWindow.Get())) + ", controls " + NameOf(U(dialog->mControls.Get())) + ", format '" +
        dialog->mTitleFormat.mString + "', " + N(dialog->mTrackCount) + " tracks of " + N(dialog->mRewardsPerTrack) +
        ", points " + N(dialog->mPoints));
    Log("owned" + CountsOf(dialog->mOwned) + ", chosen" + CountsOf(dialog->mChosen));
    std::string lists, names;
    for (int32_t track = 0; track < 6; ++track) {
        const auto found = dialog->mTrackRewards.find(track);
        if (found != dialog->mTrackRewards.end()) lists += " " + N(track) + ":" + NameOf(U(found->second.Get()));
    }
    for (int32_t index = -10; index < 100; ++index) {
        const auto found = dialog->mRewardNames.find(index);
        if (found != dialog->mRewardNames.end()) names += " " + N(index) + ":" + (found->second ? found->second : "null");
    }
    Log("object " + NameOf(U(dialog->mRewardObject.Get())) + ", tracks " + NameOf(U(dialog->mTracks.Get())) + ", lists" +
        lists + " (" + N(static_cast<int32_t>(dialog->mTrackRewards.size())) + "), names" + names + " (" +
        N(static_cast<int32_t>(dialog->mRewardNames.size())) + ")");
    Log("popup " + N(static_cast<bool>(dialog->mPopup)) + ", strings held " + N(world.pool.held) + ", lua stack " +
        N(static_cast<int32_t>(world.lua.stack.size())));
}

void Open(Subject<Rewards> &dialog) { Log("loaded " + N(dialog.Call<bool>(26, 41))); }
void Close(Subject<Rewards> &dialog, RewardsWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(dialog.Call<bool>(7, &world.dialog, &message)));
}
void Click(Subject<Rewards> &dialog, RewardsWorld &world, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, Rewards::kCommandButtonClick, id);
    const bool handled = dialog.Call<bool>(13, &world.dialog, &message);
    Log("clicked " + X(id) + ": " + N(handled));
}
// A reward's button as the player turns it on or off.
void Toggle(Subject<Rewards> &dialog, RewardsWorld &world, uint32_t track, uint32_t reward, bool on)
{
    world.ButtonOf(track, reward)->isOn = on;
    Click(dialog, world, 0x10000000 | track << 16 | reward);
}

template <class Scenario>
void CompareRewards(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                    Scenario scenario)
{
    Compare<Rewards, RewardsWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcBusinessRewards_Lifetime, 0x77c6b4) // and 0x77c826, 0x77c946
{
    Stands stands;
    const auto fill = [](Rewards &dialog, World &world) {
        Fill(world, dialog.mWindow, "window");
        Fill(world, dialog.mControls, "controls");
        Fill(world, dialog.mPopup, "popup");
        Fill(world, dialog.mRewardObject, "rewardObject");
        Fill(world, dialog.mTracks, "tracks");
        Fill(world, dialog.mTrackRewards[1], "list1");
        dialog.mTitleFormat.mString = kLongText;
        dialog.mOwned[1] = dialog.mChosen[2] = 3;
        dialog.mRewardNames[7] = "seven";
    };
    CheckDeleting<Rewards>(ctx, "BusinessRewards", fill);
    CheckLifetime<Rewards>(
        ctx, "BusinessRewards", fill,
        [](const Rewards &dialog) {
            Log("state " + N(dialog.mShowing) + ", id " + N(dialog.mNeighborId) + ", " + N(dialog.mTrackCount) + " of " +
                N(dialog.mRewardsPerTrack) + ", points " + N(dialog.mPoints) + " '" + dialog.mTitleFormat.mString + "' " +
                N(static_cast<bool>(dialog.mWindow)) + N(static_cast<bool>(dialog.mControls)) +
                N(static_cast<bool>(dialog.mPopup)) + N(static_cast<bool>(dialog.mRewardObject)) +
                N(static_cast<bool>(dialog.mTracks)) + " " +
                N(static_cast<int32_t>(dialog.mOwned.size() + dialog.mChosen.size() + dialog.mTrackRewards.size() +
                                       dialog.mRewardNames.size())));
        });
    // The interfaces, through both faces.
    CompareRewards(ctx, "interfaces", "0x34a1b5", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &) {
        dialog.Call<uint32_t>(1);
        for (uint32_t offset : {0u, 8u}) {
            for (uint32_t iid : {1u, static_cast<uint32_t>(cIGZWinProc::kIid), 0x999u, 0x34a1b5u}) {
                void *out = nullptr;
                const bool known = dialog.CallFace<bool>(offset, 0, iid, &out);
                Log(X(iid) + ": " + N(known) + (out ? " +" + N(static_cast<int32_t>(U(out) - U(dialog.get()))) : ""));
                if (known) Log("references " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(offset, 2))));
            }
            Log("references " + N(static_cast<int32_t>(dialog.CallFace<uint32_t>(offset, 1))));
        }
    });
}

// A loader that is content without having made controls.
bool __cdecl LoadsNothing(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                          bool screenSized)
{
    StandLoadUIScript(instance, arg, proc, nullptr, screenSized);
    if (out) *out = nullptr;
    return true;
}

DIFF_TEST(TSWinProcBusinessRewards_LoadAndDetach, 0x77d808) // and 0x77e1ad; the folded 0x77e0df, 0x149cf0
{
    Stands stands;
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"no property host", [](RewardsWorld &w) { w.haveProperties = false; }},
        {"no title", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kTitleText); }},
        {"no parent", [](RewardsWorld &w) { w.dialog.parent = nullptr; }},
        {"no window procedure to be", [](RewardsWorld &w) { w.dialog.faces.erase(kIidWinGen); }},
        {"no script", [](RewardsWorld &w) { w.scriptsLoad = false; }},
        {"a script that failed halfway", [](RewardsWorld &w) { w.scriptsReport = false; }},
        {"a script without a window", [](RewardsWorld &w) {
             w.scripts.erase(Rewards::kScriptInstance);
             w.makePanel = nullptr;
         }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("load: ") + variant.name, "LoadUIScript(0xabba4020", variant.tweak,
                       [](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Log("window " + NameOf(dialog.Call<uint32_t>(28)));
                           LogRewards(dialog.get(), world);
                           gLogReleases = true;
                           Open(dialog); // again, without the controls it had
                           Close(dialog, world);
                           gLogReleases = false;
                           LogRewards(dialog.get(), world);
                       });
    }
    {
        const shape::StandIn loadsNothing{0xb41b50, &LoadUIScript, &LoadsNothing};
        CompareRewards(ctx, "load: no controls", "loaded 0", kPlain,
                       [](Subject<Rewards> &dialog, RewardsWorld &) { Open(dialog); });
    }
    CompareRewards(ctx, "attach: null window", "attached 0", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &world) {
        WindowMessage message{};
        dialog->mWindow = world.host.As<ifaces::cIGZWin>();
        Log("attached " + N(dialog.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        LogRewards(dialog.get(), world);
    });
}

DIFF_TEST(TSWinProcBusinessRewards_LoadRewards, 0x77cb4a) // and 0x77d489, 0x77d3c6, 0x77cf60, 0x77d7ae
{
    Stands stands;
    const auto dropFromPanels = [](uint32_t id) {
        return [id](RewardsWorld &w) { w.tweakPanel = [id](Win &panel) { Remove(panel, id); }; };
    };
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"nothing owned", [](RewardsWorld &w) { w.data.flags.clear(); }},
        {"all owned", [](RewardsWorld &w) {
             for (const char *name : {"eleven", "twelve", "thirteen", "twenty-one", "minus three", "thirty-four"})
                 w.data.flags[name] = 1;
         }},
        {"no points", [](RewardsWorld &w) { w.data.points = 0; }},
        {"less than no points", [](RewardsWorld &w) { w.data.points = -5; }},
        {"no place for track 2", [](RewardsWorld &w) { Remove(w.dialog, 0xab02); }},
        {"no points text", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kPointsText); }},
        {"no title", [](RewardsWorld &w) { Remove(w.dialog, Rewards::kTitleText); }},
        {"no tracks", [](RewardsWorld &w) { w.constants[0x1000]->values.clear(); }},
        {"a track without rewards", [](RewardsWorld &w) { w.constants[0x1002]->values.clear(); }},
        {"no buttons in the panels", dropFromPanels(Rewards::kPanelButton)},
        {"no owned buttons in the panels", dropFromPanels(Rewards::kPanelOwnedButton)},
        {"no icons in the panels", dropFromPanels(Rewards::kPanelIcon)},
        {"no owned icons in the panels", dropFromPanels(Rewards::kPanelOwnedIcon)},
        {"no masks in the panels", dropFromPanels(Rewards::kPanelMask)},
        {"no chosen marks in the panels", dropFromPanels(Rewards::kPanelChosenMark)},
        {"masks higher than the icons", [](RewardsWorld &w) { w.panelMask.height = 40; }},
        {"masks lower than the icons", [](RewardsWorld &w) { w.panelMask.height = 24; }},
        {"masks wider than the icons", [](RewardsWorld &w) { w.panelMask.width = 40; }},
        {"no names in the scripts", [](RewardsWorld &w) {
             w.lua.globalType = Lua::kNil;
             w.constants[0x1000]->values.clear();
         }},
        {"an empty list of names", [](RewardsWorld &w) {
             w.lua.names.clear();
             w.constants[0x1000]->values.clear();
         }},
        {"no reward object, no tracks", [](RewardsWorld &w) {
             w.records.clear();
             w.properties["kNumRewardTracks"] = "0";
         }},
        {"no owner", [](RewardsWorld &w) { w.neighborById.clear(); }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("rewards: ") + variant.name, "rewards loaded", variant.tweak,
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           Log("rewards loaded " + N(CallAt<bool>(ctx, dialog, 0x77cb4a)));
                           LogRewards(dialog.get(), world);
                           gLogReleases = true;
                           Close(dialog, world);
                           gLogReleases = false;
                           LogRewards(dialog.get(), world);
                       });
    }
    CompareRewards(ctx, "rewards: no window", "rewards loaded 0", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &) {
                       dialog->mNeighborId = 41;
                       Log("rewards loaded " + N(CallAt<bool>(ctx, dialog, 0x77cb4a)));
                   });
    // Loaded twice: the panels are made anew, and what the owner has got since then counts.
    CompareRewards(ctx, "rewards: again", "track1.DestroyChildren", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       world.data.points = 9;
                       {
                           difftest::NotCounted quiet;
                           world.data.flags["twelve"] = 1;
                       }
                       Log("again");
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       LogRewards(dialog.get(), world);
                       Close(dialog, world);
                   });
}

DIFF_TEST(TSWinProcBusinessRewards_Panels, 0x77cf60) // and 0x77d489, 0x77d3c6, 0x77de6e by themselves
{
    Stands stands;
    CompareRewards(ctx, "panels", "one panel", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        CallAt<bool>(ctx, dialog, 0x77cb4a);
        Log("anew");
        CallAt<void>(ctx, dialog, 0x77d489);
        Log("one track");
        dialog->mRewardsPerTrack = 2;
        CallAt<void>(ctx, dialog, 0x77d3c6, 1, &world.track4);
        Log("one panel");
        Win *const panel = world.MakePanel();
        CallAt<void>(ctx, dialog, 0x77cf60, 3, 2, panel);
        CallAt<void>(ctx, dialog, 0x77cf60, 3, 2, panel); // its button is known by the reward now
        CallAt<void>(ctx, dialog, 0x77cf60, 3, 4, panel); // another's panel: no such button
        dialog->mChosen[1] = 3, dialog->mPoints = 0;
        CallAt<void>(ctx, dialog, 0x77cf60, 1, 3, world.MakePanel()); // new, and chosen already
        Log("all of them");
        CallAt<void>(ctx, dialog, 0x77de6e);
        Log("no panel script");
        world.scriptsLoad = false;
        CallAt<void>(ctx, dialog, 0x77d3c6, 1, &world.track4);
        dialog->mTrackCount = 0;
        dialog->mPoints = -12;
        CallAt<void>(ctx, dialog, 0x77de6e);
        Remove(world.dialog, Rewards::kPointsText);
        CallAt<void>(ctx, dialog, 0x77de6e);
        Close(dialog, world);
    });
    CompareRewards(ctx, "panels: no place for one of the tracks", "updated", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       Remove(world.dialog, 0xab01);
                       Log("updated");
                       CallAt<void>(ctx, dialog, 0x77de6e);
                       Close(dialog, world);
                   });
}

DIFF_TEST(TSWinProcBusinessRewards_Choosing, 0x77d8e6) // and 0x77e149, 0x77d969, 0x77d9d1, 0x77de6e; the folded 0x5d6cc9
{
    Stands stands;
    for (int32_t points : {0, 1, 2, 6}) {
        CompareRewards(ctx, "choosing with " + N(points), "clicked 0x10010002: 1",
                       [points](RewardsWorld &w) { w.data.points = points; },
                       [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           CallAt<bool>(ctx, dialog, 0x77cb4a);
                           const auto answers = [&] {
                               std::string line = "choosable and chosen:";
                               for (int32_t track = 1; track <= 4; ++track)
                                   for (int32_t reward = 0; reward <= 5; ++reward)
                                       line += " " + N(CallAt<bool>(ctx, dialog, 0x77d969, track, reward)) +
                                               N(CallAt<bool>(ctx, dialog, 0x77d9d1, track, reward));
                               Log(line);
                               LogRewards(dialog.get(), world);
                           };
                           answers();
                           Toggle(dialog, world, 1, 2, true);
                           answers();
                           Toggle(dialog, world, 1, 3, true);
                           Toggle(dialog, world, 1, 4, true);
                           Toggle(dialog, world, 3, 4, true);
                           answers();
                           Toggle(dialog, world, 1, 2, false); // and with it the two after it
                           answers();
                           Toggle(dialog, world, 3, 4, false);
                           Toggle(dialog, world, 1, 3, true); // both at once
                           answers();
                           Toggle(dialog, world, 3, 1, false); // the owner's already: it stays so
                           answers();
                           Close(dialog, world);
                       });
    }
    CompareRewards(ctx, "rewards by id", "set 1", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        CallAt<bool>(ctx, dialog, 0x77cb4a);
        for (bool chosen : {true, false}) {
            Log("set " + N(CallAt<bool>(ctx, dialog, 0x77d8e6, 0x20003u, Junk(chosen))));
            LogRewards(dialog.get(), world);
        }
        Close(dialog, world);
    });
    CompareRewards(ctx, "other clicks", "other 0", kPlain, [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        CallAt<bool>(ctx, dialog, 0x77cb4a);
        WindowMessage other = Message(WindowMessage::kCommand, 7, Rewards::kCancelButton);
        Log("other " + N(dialog.Call<bool>(13, &world.dialog, &other)));
        for (uint32_t id : {0u, 0xa6001u, 0xa6004u, 0x20000000u, 0x0fffffffu}) Click(dialog, world, id);
        for (uint32_t id : {Rewards::kAcceptButton + 0u, Rewards::kCancelButton + 0u, 0x10010002u}) {
            WindowMessage click = Message(WindowMessage::kCommand, Rewards::kCommandButtonClick, id);
            Log("no window " + N(dialog.Call<bool>(25, static_cast<void *>(nullptr), &click)));
        }
        Click(dialog, world, 0x10010009); // a button that is not there is off
        LogRewards(dialog.get(), world);
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcBusinessRewards_Accept, 0x77c968) // and 0x77e149
{
    Stands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const Tweak &tweak, bool choose) {
        CompareRewards(ctx, "accept: " + what, expected, tweak,
                       [&ctx, choose](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           CallAt<bool>(ctx, dialog, 0x77cb4a);
                           if (choose) {
                               // Two of track 1, both of track 2, the last of track 3.
                               dialog->mChosen[1] = 3, dialog->mChosen[2] = 2, dialog->mChosen[3] = 4;
                               dialog->mPoints = 1;
                           }
                           Log("accept");
                           Click(dialog, world, Rewards::kAcceptButton);
                           LogRewards(dialog.get(), world);
                           Close(dialog, world);
                       });
    };
    run("some rewards", "CT - Business Rewards Callback", kPlain, true);
    CompareRewards(ctx, "accept: by itself", "data.SetValue(1,'twenty-one',true)", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       dialog->mChosen[2] = 1;
                       CallAt<void>(ctx, dialog, 0x77c968);
                       Close(dialog, world);
                   });
    run("nothing chosen", "data.SetValue(1,'Reward Points',1:4)", kPlain, false);
    run("nothing chosen, no controller", "data.SetValue(1,'Reward Points',1:4)",
        [](RewardsWorld &w) { w.lotObjects.clear(); }, false);
    // Nobody to give them to.
    for (int variant = 0; variant < 2; ++variant) {
        CompareRewards(ctx, "accept: nobody " + N(variant), "winMgr.SendInputEvent(0xf,dialog,0)", kPlain,
                       [&ctx, variant](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           CallAt<bool>(ctx, dialog, 0x77cb4a);
                           dialog->mChosen[2] = 2;
                           if (variant == 0) world.neighborById[41] = nullptr;
                           else world.dataObj = nullptr;
                           CallAt<void>(ctx, dialog, 0x77c968);
                           Click(dialog, world, Rewards::kAcceptButton);
                           Close(dialog, world);
                       });
    }
    CompareRewards(ctx, "cancel", "winMgr.SendInputEvent(0xf,dialog,0)", kPlain,
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       dialog->mChosen[2] = 2;
                       Click(dialog, world, Rewards::kCancelButton);
                       Close(dialog, world);
                   });

    // Ours alone: without a controller the reward is still the owner's (the original crashes, see above).
    RewardsWorld world(ctx);
    Subject<Rewards> dialog(ctx, Route::kOurs);
    Open(dialog);
    dialog->LoadRewards();
    world.lotObjects.clear();
    dialog->mChosen[2] = 1;
    gLog.clear();
    dialog->AcceptRewards();
    const std::vector<std::string> expected = {"data.SetValue(1,'twenty-one',true)", "data.SetValue(1,'Reward Points',1:4)"};
    ++ctx.cases;
    if (gLog != expected) ctx.Fail("no controller: ours does something else");
    Close(dialog, world);
}

DIFF_TEST(TSWinProcBusinessRewards_ShowModal, 0x77dd26)
{
    Stands stands;
    const Variant<RewardsWorld> variants[] = {
        {"as it is", kPlain},
        {"no toolbar", [](RewardsWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no main window", [](RewardsWorld &w) { w.mainWindow = nullptr; }},
        {"no window manager", [](RewardsWorld &w) { w.winMgrService = nullptr; }},
        {"no owner", [](RewardsWorld &w) { w.neighborById.clear(); }},
        {"no script", [](RewardsWorld &w) { w.scriptsLoad = false; }},
        {"odd sizes", [](RewardsWorld &w) { w.dialog.width = 1101, w.dialog.height = 772; }},
    };
    for (const auto &variant : variants) {
        CompareRewards(ctx, std::string("show: ") + variant.name, "shown", variant.tweak,
                       [](Subject<Rewards> &dialog, RewardsWorld &world) {
                           Open(dialog);
                           world.dialog.On<5, 0>([&dialog, &world](const uint32_t *) {
                               Log("dialog.Teardown, showing " + N(dialog->mShowing));
                               world.dialog.proc = nullptr;
                               Close(dialog, world);
                               return 1u;
                           });
                           // The player chooses a reward, looks at it, and accepts.
                           world.modal = [&dialog, &world] {
                               Log("modal, showing " + N(dialog->mShowing));
                               if (!world.mainWindow) return; // no popup without it
                               Toggle(dialog, world, 1, 2, true);
                               WindowMessage enter = Message(WindowMessage::kMouseEnter);
                               dialog.CallFace<bool>(8, 3, &world.ButtonOf(1, 2)->window, &enter);
                               Click(dialog, world, Rewards::kAcceptButton);
                           };
                           Log("shown " + X(dialog.Call<uint32_t>(27)));
                           LogRewards(dialog.get(), world);
                           if (dialog->mWindow) Close(dialog, world);
                       });
    }
    CompareRewards(ctx, "show: already", "shown 0x0", kPlain, [](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        dialog->mShowing = true;
        Log("shown " + X(dialog.Call<uint32_t>(27)));
        LogRewards(dialog.get(), world);
        Close(dialog, world);
    });
}

DIFF_TEST(TSWinProcBusinessRewards_FilterMessage, 0x77d537) // and 0x77d6dd, 0x77d7ae
{
    Stands stands;
    const auto send = [](Subject<Rewards> &dialog, uint32_t id, void *window) {
        WindowMessage message = Message(id);
        Log("message " + X(id) + ": " + N(dialog.CallFace<bool>(8, 3, window, &message)));
        Log("popup " + N(static_cast<bool>(dialog->mPopup)));
    };
    CompareRewards(ctx, "pointer over the rewards", "popupPicture.SetImage", kPlain,
                   [&](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       send(dialog, WindowMessage::kMouseMove, &world.ButtonOf(1, 1)->window);
                       send(dialog, WindowMessage::kMouseEnter, nullptr);
                       send(dialog, WindowMessage::kMouseEnter, &world.dialog); // no button
                       send(dialog, WindowMessage::kMouseExit, &world.dialog);
                       const uint32_t rewards[][2] = {{1, 1}, {1, 2}, {2, 1}, {2, 2}, {3, 4}};
                       for (const auto &reward : rewards) {
                           Win &button = world.ButtonOf(reward[0], reward[1])->window;
                           send(dialog, WindowMessage::kMouseEnter, &button);
                           RewardPopup *const popup = dialog->mPopup.Get();
                           Log("'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " +
                               NameOf(U(popup->mImage.Get())) + " " + N(popup->mUseAvoidRect) + X(popup->mAlignFlags) + " " +
                               N(popup->mAvoidRect.left) + "," + N(popup->mAvoidRect.top) + "," +
                               N(popup->mAvoidRect.right) + "," + N(popup->mAvoidRect.bottom));
                           send(dialog, WindowMessage::kMouseExit, &button);
                       }
                       Close(dialog, world); // and the popup's window with it
                       LogRewards(dialog.get(), world);
                   });
    CompareRewards(ctx, "leaving first", "popup 1", kPlain, [&](Subject<Rewards> &dialog, RewardsWorld &world) {
        Open(dialog);
        CallAt<bool>(ctx, dialog, 0x77cb4a);
        send(dialog, WindowMessage::kMouseExit, &world.ButtonOf(1, 3)->window);
        Close(dialog, world);
    });
    // The texts and pictures by themselves.
    CompareRewards(ctx, "texts", "'title 13' 'gives 13'",
                   [](RewardsWorld &w) {
                       w.Text_(kRewardGroup, 0x93, 12, "no description");
                       w.Text_(kRewardGroup, 0x93, 21, "");
                       w.Text_(kRewardGroup, 0x93, 31, "|only a description");
                   },
                   [&ctx](Subject<Rewards> &dialog, RewardsWorld &world) {
                       Open(dialog);
                       CallAt<bool>(ctx, dialog, 0x77cb4a);
                       const int32_t rewards[][2] = {{1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2}, {3, 1}};
                       for (const auto &reward : rewards) {
                           cRZString title("old"), description("old");
                           Log("texts " + N(CallAt<bool>(ctx, dialog, 0x77d6dd, reward[0], reward[1], &title, &description)));
                           Log("'" + title.mString + "' '" + description.mString + "'");
                           void *image = nullptr;
                           const bool found = CallAt<bool>(ctx, dialog, 0x77d7ae, reward[0], reward[1], kIidBuffer, &image);
                           Log("picture " + N(found) + NameOf(U(image)));
                           if (image) CallSlot<uint32_t>(image, 2);
                       }
                       Close(dialog, world);
                   });
}

DIFF_TEST(TSWinProcBusinessRewardPopup_LifetimeAndContent, 0x77da19) // and 0x77c65e, 0x77c7a1, 0x77c924; the folded
                                                                    // 0x70eb5f, 0x70d571
{
    Stands stands;
    CheckPopup<RewardPopup>(ctx, "BusinessRewardPopup", true);

    // Ours alone: without a picture the popup keeps the last one (the original crashes, see above).
    PopupWorld<RewardPopup> world(ctx);
    Subject<RewardPopup> popup(ctx, Route::kOurs);
    popup->LoadWindow();
    const cRZString text("text");
    gLog.clear();
    popup->SetContent(nullptr, &text, &text);
    ++ctx.cases;
    for (const std::string &line : gLog)
        if (line.find("SetImage") != std::string::npos) ctx.Fail("no picture: %s", line.c_str());
    WindowMessage message{};
    popup.Call<bool>(7, &world.popup.window, &message);
}
