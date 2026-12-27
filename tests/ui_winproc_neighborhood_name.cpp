// Differential tests for cTSWinProcNeighborhoodName (lane 261225zl; src/ui/cTSWinProcNeighborhoodName.h): every slot of
// its own on every face, the constructor, the destructors, and 0x78c933 and 0x78cb3f, which have no slot.
// tests/ui_sim_dialog_fx.h says how a case runs. The choosers it makes have their own tests: their constructors, stood in on
// both sides, make objects that log what they are asked, so what is compared is that they are made, asked and shown.
//
// Narrowings: getters are not logged, so neither their number nor their order is compared.
// Preconditions: 0x78cb3f reads the name through the state controller's neighbourhood unchecked (0x78cb91), 0x78d1f7 and
// 0x78d3c4 ask the globals for the state controller unchecked (0x78d2ea, 0x78d459): a running game has them.

#include "ui_nhood_lot_fx.h"

#include "app/AppInit.h"
#include "hook/hooks.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cTSWinProcNeighborhoodName.h"
#include "ui/cTSWinProcSeasonSequenceUIDialog.h"

#include <random>

namespace neighborhood_name_test {

using namespace nhoodlot;
using Name = cTSWinProcNeighborhoodName;
using A = cTSWinProcNeighborhoodNameAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodName+0", Name::kOriginalVTable, &Name::OwnVTable},
    {"cTSWinProcNeighborhoodName+8", Name::kOriginalFaceVTable, &Name::OwnFaceVTable},
    {"cTSWinProcNeighborhoodName+c", Name::kOriginalMsgTargetVTable, &Name::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x78caf2, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x78c914, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x78d1f7, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x78d516, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x5d6cc9, 0, 13, nullptr}; // folded
const Entry kOnButtonClick{0x78d3c4, 0, 25, Code(&A::OnButtonClick)};
const Entry kOpenChooser{0x78ce89, 0, 26, Code(&A::OpenChooser)};
const Entry kDoMessage{0x78c9dd, 0xc, 3, Code(&A::DoMessage)};
const Entry kMeasureSpace{0x78c933, 0, -1, MemberAddress<&Name::MeasureSpace>()};
const Entry kShowName{0x78cb3f, 0, -1, MemberAddress<&Name::ShowName>()};

uint32_t gOptions = 0;
uint32_t __cdecl StandHasOptions(uint32_t bits)
{
    // Only the low byte is the answer; the rest is left over.
    return 0x5700u | static_cast<uint32_t>((gOptions & bits) == bits);
}
bool __fastcall StandLoadLayout(cTSUIPropertyTable *, void *, cIGZWin *window)
{
    difftest::NotCounted notCounted;
    Log("LoadLayout(" + Tag(window) + ")");
    return true;
}

// What the choosers' constructors, stood in on both sides, make: each class has its own test.
struct MadeChooser : cITSWinProcNeighborhoodMainMenu {
    const char *mClass;
    void *mBlock;
    uint32_t mCount = 0, mKind = 0, mCategory = 0;
    MadeChooser(const char *className, void *block) : mClass(className), mBlock(block) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override
    {
        if (--mCount != 0) return mCount;
        Log(std::string(mClass) + " let go for good");
        std::free(mBlock);
        return 0;
    }
    bool Init(cIGZScriptableControlSet **controls, uint32_t kind, uint32_t category) override
    {
        Log(std::string(mClass) + ".Init(" + (*controls == nullptr ? "" : "not empty, ") + N(int32_t(kind)) + "," + Hex(category) + ")");
        mKind = kind;
        mCategory = category;
        gScene->controls.HandOut(U(controls));
        return true;
    }
    void Show(bool modal, bool openLearn) override
    {
        Log(std::string(mClass) + ".Show(" + N(modal) + "," + N(openLearn) + ")");
    }
    ifaces::cIGZWin *GetWindow() override { return nullptr; }
};
template <uint32_t kFace> void *Made(void *memory, const char *className)
{
    static_assert(sizeof(MadeChooser) <= 0x54);
    ::new (static_cast<char *>(memory) + kFace) MadeChooser(className, memory);
    return memory;
}
void *__fastcall StandMainMenu(void *memory) { return Made<0x160>(memory, "main menu"); }
void *__fastcall StandSeasonDialog(void *memory) { return Made<0x18>(memory, "season dialog"); }

struct NameStands : LotStands {
    shape::StandIn mainMenu{0x766450, const_cast<uint8_t *>(&cTSWinProcNeighborhoodMainMenu_Constructor), &StandMainMenu};
    shape::StandIn seasonDialog{0x7d7fb6, const_cast<uint8_t *>(&cTSWinProcSeasonSequenceUIDialog_Constructor),
                                &StandSeasonDialog};
    shape::StandIn options{0xb39490, &appinit::HasOptionBits, &StandHasOptions};
    shape::StandIn layout{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadLayout};
};

// fakes: cIGZWinText, whose window takes a size when it is told to fit its text
struct TextThing : Thing {
    FullWindow window;
    int32_t textWidth, textHeight;
    TextThing(const std::string &name, uint32_t id, int32_t width, int32_t height)
        : Thing(name), window(name + ".win", id), textWidth(width), textHeight(height)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetCaption", "s");
        Do(5, 2, [this](const uint32_t *a) {
            Log(obj.label + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.Size(textWidth, textHeight);
            return 1u;
        });
    }
};

struct NameScene : LotScene {
    Name *n = nullptr;
    Thing controller{"controller"}, manager{"manager"}, mainInfo{"mainInfo"}, panel{"panel"};
    Thing menus[2]{Thing("menu0"), Thing("menu1")}, menuControls[2]{Thing("menuControls0"), Thing("menuControls1")};
    FullWindow menuWindow{"menuWindow", 0x500};
    FullWindow packButtons[3]{{"universities", 4}, {"downtowns", 6}, {"vacations", 8}};
    FullWindow frame{"frame", 1};
    Thing goToMain{"goToMain"}; // fakes: cIGZWinBtn
    TextThing texts[3]{{"large", 3, 180, 30}, {"middle", 0xb3, 120, 20}, {"small", 0xa3, 90, 12}};
    cRZString name, mainName, prefix, tooltip;
    bool hasController = true, hasManager = true, hasMain = true, hasPanel = true;

    NameScene(difftest::Context &context, int whichSide, bool directRoute) : LotScene(context, whichSide, directRoute)
    {
        name.FromChar("the name of this one, a longer one");
        mainName.FromChar("the main one");
        prefix.FromChar("N001");
        tooltip.FromChar("to %s, main"); // short: made while the heap is not counted, let go while it is
        for (Thing *t : {&controller, &manager, &mainInfo, &panel, &menus[0], &menus[1], &menuControls[0], &menuControls[1],
                         static_cast<Thing *>(&menuWindow), static_cast<Thing *>(&frame), &goToMain})
            Know(*t);
        globals.Answer(8, [this] { return hasManager ? U(manager.get()) : 0u; });
        globals.Answer(23, [this] { return hasController ? U(controller.get()) : 0u; });
        controller.Answer(5, [] { return 1u; });
        controller.Answer(6, [this] { return hasInfo ? U(info.get()) : 0u; });
        info.Answer(4, [this] { return U(static_cast<cIGZString *>(&name)); });
        info.Answer(8, [this] { return U(static_cast<cIGZString *>(&prefix)); });
        mainInfo.Answer(4, [this] { return U(static_cast<cIGZString *>(&mainName)); });
        manager.Do(10, 1, [this](const uint32_t *a) {
            Log(std::string("GetByName ") + reinterpret_cast<const char *>(a[0]));
            return hasMain ? U(mainInfo.get()) : 0u;
        });
        toolbar.Answer(88, [this] { return hasPanel ? U(panel.get()) : 0u; });
        panel.Say(4, "SetMode", "d");
        panel.Say(5, "Show");
        panel.Say(6, "Hide");
        for (int i = 0; i < 2; ++i) {
            menus[i].Say(4, "Show", "bb");
            menus[i].Answer(5, [this, i] { return i == 0 ? U(menuWindow.get()) : 0u; });
        }
        window.Say(21, "DestroyWindow", "p");
        for (FullWindow &button : packButtons) {
            Know(button);
            window.children[button.id] = &button;
        }
        goToMain.Do(36, 1, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(tooltip.ToChar());
            return Al(true);
        });
        goToMain.Say(35, "SetTooltip", "s");
        window.directParts[{5, cIGZWinBtn::kIID}] = &goToMain;
        for (TextThing &text : texts) {
            Know(text);
            Know(text.window);
            window.directParts[{text.window.id, 0x212cdc1f}] = &text;
        }
        window.directParts[{1, ::cIGZWin::kIid}] = &frame;
        window.area = {5, 6, 400, 60};
        mainWindow.area = {0, 0, 300, 601};
        frame.area = {4, 3, 104, 43};
        scriptLoads = false; // the choosers'
    }
    void Make()
    {
        Build(Name::kSize, 0x78c7f0, cTSWinProcNeighborhoodName_Constructor, "name", {8, 0xc});
        n = static_cast<Name *>(static_cast<cRZWinProc4 *>(object));
    }
    void MakeLoaded()
    {
        Make();
        WindowMessage message = Message(5);
        CallSlotBool("load", kOnGenMessage5, window.get(), &message);
    }
    // A chooser that is there already.
    void PutMenu(int which, uint32_t kind, uint32_t category, bool hasMenu = true)
    {
        difftest::AllocationCounter counter;
        Name::Chooser &chooser = n->mChoosers[uint64_t(kind) << 32 | category];
        blocks += long(counter.Blocks());
        if (hasMenu) menus[which].HandOut(U(&chooser.mMenu));
        menuControls[which].HandOut(U(&chooser.mControls));
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(n->mWindow.Get()) + " widths " + N(n->mMinWidth) + " " + N(n->mMaxWidth) + " height " +
            N(n->mMinHeight));
        std::map<uint64_t, std::string> choosers;
        for (const auto &[key, chooser] : n->mChoosers) {
            std::string line = Tag(chooser.mMenu.Get()) + " " + Tag(chooser.mControls.Get());
            if (auto *const menu = chooser.mMenu.Get(); menu != nullptr && Tag(menu) == "<unknown>") {
                const auto *const made = static_cast<const MadeChooser *>(menu);
                line += std::string(" a new ") + made->mClass + " " + N(int32_t(made->mKind)) + "/" + Hex(made->mCategory);
            }
            choosers[key] = line;
        }
        for (const auto &[key, line] : choosers)
            Log(at + "chooser " + N(int32_t(key >> 32)) + "/" + Hex(uint32_t(key)) + ": " + line);
    }
};

DIFF_TEST(NeighborhoodName_Lifetime, 0x78c7f0)
{
    NameStands stands;
    Both<NameScene>(ctx, "constructed", [&](NameScene &s) {
        s.Make();
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const auto &[face, table] : {std::pair{0, Name::kOriginalVTable}, {8, Name::kOriginalFaceVTable},
                                          {0xc, Name::kOriginalMsgTargetVTable}})
            Log("table " + N(face) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, face), side, table)));
        for (const int face : {8, 0xc}) {
            Log("counts " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(face), 1))));
            Log("counts " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(face), 1))));
            Log("counts " + N(int32_t(cc_test::CallSlot<uint32_t>(s.Face(face), 2))));
        }
    });
    DestroyedEitherWay<NameScene>(ctx, 0x78c8b2, cTSWinProcNeighborhoodName_Destructor, kDeletingDestructor,
                                  [](NameScene &s) {
                                      s.Make();
                                      s.window.HandOut(U(&s.n->mWindow));
                                      s.PutMenu(0, 1, 0);
                                  });
}

DIFF_TEST(NeighborhoodName_QueryInterface, 0x78caf2)
{
    NameStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcNeighborhoodName::kIID, 0x452294aau, 0xdeadbeefu}) {
        for (const int face : {0, 8, 0xc}) {
            Both<NameScene>(ctx, "iid " + Hex(iid) + " face " + N(face), [&](NameScene &s) {
                s.Make();
                void *out = &s;
                const bool found = face == 0 ? s.Call<bool>(kQueryInterface, iid, &out)
                                             : cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
                Log("no out " + N(s.Call<bool>(kQueryInterface, iid, static_cast<void **>(nullptr))));
            });
        }
    }
}

DIFF_TEST(NeighborhoodName_Window, 0x78d1f7)
{
    NameStands stands;
    const auto take = [&](const std::string &what, uint32_t options, std::function<void(NameScene &)> prepare) {
        gOptions = options;
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.Make();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("take", kOnGenMessage5, s.window.get(), &message);
            s.Dump("taken");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
            s.Dump("let go");
        });
    };
    const auto nothing = [](NameScene &) {};
    for (const uint32_t options : {0u, 2u, 4u, 0x400u, 0x406u}) take("packs " + Hex(options), options, nothing);
    for (const uint32_t id : {4u, 6u, 8u})
        take("without the button " + N(id), 0x406, [id](NameScene &s) { s.window.children.erase(id); });
    take("no text", 0, [](NameScene &s) { s.window.directParts.erase({3, 0x212cdc1f}); });
    take("no main window", 0, [](NameScene &s) { s.window.Answer(10, [] { return 0u; }); });
    take("no way back", 0, [](NameScene &s) { s.window.directParts.erase({5, cIGZWinBtn::kIID}); });
    take("no neighbourhood", 0, [](NameScene &s) { s.hasInfo = false; });
    take("no main neighbourhood", 0, [](NameScene &s) { s.hasMain = false; });
    take("choosers", 0, [](NameScene &s) {
        s.PutMenu(0, 1, 0);
        s.PutMenu(1, 4, 0x1234, false);
    });
    take("a chooser without a window", 0, [](NameScene &s) { s.PutMenu(1, 1, 0); });
    Both<NameScene>(ctx, "no window", [&](NameScene &s) {
        s.Make();
        WindowMessage message = Message(5);
        s.CallBool("take", kOnGenMessage5, static_cast<void *>(nullptr), &message);
        s.Dump("not taken");
        s.CallVoid("measure", kMeasureSpace);
        s.CallVoid("show", kShowName);
    });
}

DIFF_TEST(NeighborhoodName_OpenChooser, 0x78ce89)
{
    NameStands stands;
    const auto open = [&](const std::string &what, bool openLearn, uint32_t kind, uint32_t category,
                          std::function<void(NameScene &)> prepare) {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.MakeLoaded();
            prepare(s);
            s.CallVoid("open", kOpenChooser, openLearn, kind, category);
            s.Dump("opened");
            s.CallVoid("open again", kOpenChooser, !openLearn, kind, category);
            s.Dump("opened again");
        });
    };
    const auto menus = [](NameScene &s) {
        s.PutMenu(0, 1, 0);
        s.PutMenu(1, 4, 0x1234);
    };
    open("there", false, 1, 0, menus);
    open("there, with the tutorials", true, 4, 0x1234, menus);
    open("made", false, 2, 1, menus);
    open("the kind alone is there", true, 4, 0, menus);
    open("the category alone is there", true, 2, 0x1234, menus);
    open("the season dialog", false, 1, 7, menus);
    open("the season dialog, another kind", true, 5, 7, menus);
    open("no panel", false, 1, 0, [&](NameScene &s) {
        menus(s);
        s.hasPanel = false;
    });
    open("there without a chooser", false, 1, 0, [](NameScene &s) { s.PutMenu(0, 1, 0, false); });
}

DIFF_TEST(NeighborhoodName_Buttons, 0x78d3c4)
{
    NameStands stands;
    const auto press = [&](const std::string &what, const Entry &entry, WindowMessage message,
                           std::function<void(NameScene &)> prepare) {
        Both<NameScene>(ctx, what + ", " + Hex(message.param1) + " " + Hex(message.param2) + " " + N(message.param3),
                        [&](NameScene &s) {
                            s.MakeLoaded();
                            s.PutMenu(0, 1, 0);
                            s.PutMenu(1, 4, 0x1234);
                            prepare(s);
                            if (entry.ours == nullptr) s.CallSlotBool("press", entry, s.window.get(), &message);
                            else s.CallBool("press", entry, s.window.get(), &message);
                            s.Dump("pressed");
                        });
    };
    const auto nothing = [](NameScene &) {};
    for (const uint32_t param3 : {0u, 2u, 3u, 4u}) {
        for (const uint32_t button : {2u, 4u, 6u, 8u, 5u, 0x10001234u, 0x10000000u, 0x90000007u, 0x30000001u})
            press("button", kOnButtonClick, Message(3, 0x287259f6, button, param3), nothing);
    }
    for (const uint32_t button : {0u, 1u, 3u, 7u, 9u, 10u, 0x20000002u, 0xefffffffu, 0xffffffffu})
        press("no button", kOnButtonClick, Message(3, 0x287259f6, button, 0), nothing);
    press("no neighbourhood", kOnButtonClick, Message(3, 0x287259f6, 5), [](NameScene &s) { s.hasInfo = false; });
    press("no manager", kOnButtonClick, Message(3, 0x287259f6, 5), [](NameScene &s) { s.hasManager = false; });
    press("no main one", kOnButtonClick, Message(3, 0x287259f6, 5), [](NameScene &s) { s.hasMain = false; });
    press("command", kOnCommand, Message(3, 0x287259f6, 2, 3), nothing);
    press("command", kOnCommand, Message(3, 0x287259f6, 3, 3), nothing);
    press("another command", kOnCommand, Message(3, 0x287259f7, 2, 3), nothing);
}

DIFF_TEST(NeighborhoodName_Name, 0x78cb3f)
{
    NameStands stands;
    const auto show = [&](const std::string &what, std::function<void(NameScene &)> prepare) {
        Both<NameScene>(ctx, what, [&](NameScene &s) {
            s.MakeLoaded();
            prepare(s);
            s.CallVoid("measure", kMeasureSpace);
            s.Dump("measured");
            s.CallVoid("show", kShowName);
            s.Dump("shown");
        });
    };
    show("shown", [](NameScene &) {});
    show("no controller", [](NameScene &s) { s.hasController = false; });
    show("no globals", [](NameScene &s) { s.cells.Set(kCellGlobals, nullptr); });
    show("no frame", [](NameScene &s) { s.window.directParts.erase({1, ::cIGZWin::kIid}); });
    for (int missing = 1; missing < 8; ++missing) {
        for (const int32_t right : {60, 300}) {
            show("texts without " + N(missing) + ", right " + N(right), [missing, right](NameScene &s) {
                s.mainWindow.area.right = right;
                for (int i = 0; i < 3; ++i)
                    if (missing & 1 << i) s.window.directParts.erase({s.texts[i].window.id, 0x212cdc1f});
            });
        }
    }
    // The widths and heights at the borders: 0x28 less than the space, the least width, the least height.
    for (const int32_t space : {179, 180, 181, 119, 120, 121, 0, -5}) {
        show("space for " + N(space), [space](NameScene &s) { s.mainWindow.area.right = 10 + 40 + space; });
    }
    for (const int32_t width : {49, 50, 51})
        for (const int32_t height : {19, 200, 201, 202})
            show("size " + N(width) + "x" + N(height), [=](NameScene &s) {
                s.texts[0].textWidth = width;
                s.texts[0].textHeight = height;
            });
    uint32_t each[3] = {};
    for (const uint32_t seed : fuzz::Seeds(40)) {
        show("seed " + N(int32_t(seed)), [&](NameScene &s) {
            std::mt19937 rng(seed);
            for (TextThing &text : s.texts) {
                text.textWidth = int32_t(rng() % 300);
                text.textHeight = int32_t(rng() % 60);
                text.window.area.left = int32_t(rng() % 100);
                text.window.area.bottom = text.window.area.top + int32_t(rng() % 60);
            }
            s.mainWindow.area.right = int32_t(rng() % 500);
            const int32_t space = s.mainWindow.area.right - s.texts[0].window.area.left - 40;
            ++each[s.texts[0].textWidth <= space ? 0 : s.texts[1].textWidth <= space ? 1 : 2];
        });
    }
    for (const uint32_t count : each) fuzz::RequireOccurred(ctx, "a text was chosen", count);
}

DIFF_TEST(NeighborhoodName_DoMessage, 0x78c9dd)
{
    NameStands stands;
    const auto tell = [&](const std::string &what, uint32_t type, std::function<void(cRZMessage2Standard &)> fill) {
        Both<NameScene>(ctx, what + " " + Hex(type), [&](NameScene &s) {
            s.MakeLoaded();
            s.PutMenu(0, 1, 0);
            s.mainWindow.area.right = 200;
            {
                const auto message = nhood_ui::NewMessage(type);
                fill(*message.Get());
                s.CallBool("message", kDoMessage, static_cast<void *>(message.Get()));
            }
            s.Dump("told");
        });
    };
    for (const uint32_t type : {0xbau, 0xedb60de4u, 0xede66b7fu, 0x0dab45a0u, 0u, 0xbbu, 0xffffffffu})
        tell("plain", type, [](cRZMessage2Standard &) {});
    for (const uint32_t data : {0u, 1u, 2u, 0x101u})
        tell("data 4 " + Hex(data), 0xba, [data](cRZMessage2Standard &m) { m.SetData4(data); });
    tell("data 3", 0xba, [](cRZMessage2Standard &m) { m.SetData3(1); });
    Both<NameScene>(ctx, "nothing and not a message", [&](NameScene &s) {
        s.MakeLoaded();
        s.CallBool("nothing", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("not a message", kDoMessage, static_cast<void *>(s.panel.get()));
    });
}

} // namespace neighborhood_name_test
