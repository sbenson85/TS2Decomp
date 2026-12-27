// Differential tests for cTSWinProcFamilyDetails (lane 261225o; src/ui/cTSWinProcFamilyDetails.h): every slot of its own on
// both faces, the constructor, the destructors and its four helpers. tests/ui_sim_dialog_fx.h says how a case runs.
//
// Stand-ins (both sides): the constructor of cTSWinProcThumbnail (0x75e6d8, ours; tests/ui_win_proc_thumbnail.cpp), which
// gives a fake; SecondaryAspirationOfNeighbor (0x54ad00, ours; tests/ts_neighbor_queries.cpp); the random generator's
// clock as a seed (0x1b8bc8); and NhoodStands.
//
// Narrowings (what the original does that is not compared):
//  - 0x7b6f9a: only the low byte of the flag it shows the aspiration bar with (0x7b740f sets only that).
// Preconditions (the original reads through these unchecked, at the second address): a member with the index picked when
// there are any (0x7b6f9a, 0x7b6fcb), a window in the functions that show something (0x7b7446, 0x7b745b; 0x7b77da,
// 0x7b77fe; 0x7b79b5, 0x7b79cd), a thumbnail for each member shown (0x7b79b5, 0x7b7a5c).

#include "ui_nhood_dialogs_fx.h"

#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "hook/hooks.h" // MemberAddress
#include "rz/cRZRandom.h"
#include "ts/NeighborQueries.h"
#include "ui/cTSWinProcFamilyDetails.h"
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits

#include <random>
#include <utility>

namespace family_details_test {

using namespace nhoodfx;
using Dialog = cTSWinProcFamilyDetails;
using A = cTSWinProcFamilyDetailsAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFamilyDetails+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcFamilyDetails+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7b6e92, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x7b2b89, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x7b8621, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x7b8c2c, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnButtonClick{0x7b8bec, 0, 25, Code(&A::OnButtonClick)};
const Entry kSetFamily{0x7b767c, 8, 3, Code(&A::SetFamily)};
const Entry kShowSelectedMember{0x7b6f9a, 0, -1, MemberAddress<&Dialog::ShowSelectedMember>()};
const Entry kUpdateMemberButtons{0x7b7446, 0, -1, MemberAddress<&Dialog::UpdateMemberButtons>()};
const Entry kShowLevel{0x7b77da, 0, -1, MemberAddress<&Dialog::ShowLevel>()};
const Entry kShowMembers{0x7b79b5, 0, -1, MemberAddress<&Dialog::ShowMembers>()};
const Entry kOnCommand{0x5d6cc9, 0, 13, nullptr}; // folded, through the vtable only

constexpr uint32_t kNameText = 0xc110, kLevelText = 0xc120, kBarWindow = 0xc200, kAspirationButton = 0xc299;
constexpr uint32_t kAspirationAttribute = 0x2e, kAgeAttribute = 0x3a, kGenderAttribute = 0x41;
constexpr uint32_t kTexts = cIGZWinText::kIID;

// fakes: cITSNeighbor
struct MemberThing : Thing {
    Thing personData;
    bool hasPersonData = true, isHuman = true, isPet = false;
    int16_t secondary = -1;
    std::map<uint32_t, uint16_t> attributes;
    explicit MemberThing(const std::string &name) : Thing(name), personData(name + ".data")
    {
        Answer(10, [this] { return hasPersonData ? U(personData.get()) : 0u; });
        Do(16, 1, [this](const uint32_t *a) { return 0xabcd0000u | attributes[a[0]]; });
        Do(17, 2, [this](const uint32_t *a) {
            Log(obj.label + ".SetAttribute(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + ")");
            attributes[a[0]] = static_cast<uint16_t>(a[1]);
            return 1u;
        });
        Answer(22, [this] { return Al(isHuman); });
        Answer(23, [this] { return Al(isPet); });
        On(40, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cRZString *>(a[0])->FromChar(("the long name of " + obj.label).c_str());
            return Al(true);
        });
    }
};

// fakes: cITSWinProcThumbnail, cITSWinProcFillBar, cIGZWinText
struct ThumbnailThing : Thing {
    explicit ThumbnailThing(const std::string &name) : Thing(name)
    {
        Say(4, "AttachToChild", "px");
        Say(7, "SetObjectInfo", "p");
        Say(10, "SetUseSmallIcon", "b");
        Say(11, "SetUsesCache", "b");
    }
};
struct BarThing : Thing {
    Thing proc;
    explicit BarThing(const std::string &name) : Thing(name), proc(name + ".proc")
    {
        Answer(3, [this] { return U(proc.get()); });
        Say(4, "SetOrientation", "d");
        Say(6, "SetMin", "d");
        Say(7, "SetMax", "d");
        Say(8, "SetValue", "dbb");
        Say(12, "SetEditable", "b");
        Say(14, "SetHostWindow", "p");
    }
};
struct TextThing : Thing {
    WindowThing window;
    explicit TextThing(const std::string &name) : Thing(name), window(name + ".win", 0)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetCaption", "s");
        Say(5, "SizeToText", "bb");
    }
};

uint32_t gClockSeed = 1;

struct DialogScene : NhoodScene {
    Dialog *d = nullptr;
    // fakes: ifaces::cITSNeighborManager, cITSWantSimulator, cITSFamily
    Thing neighbors{"neighbors"}, wants{"wants"}, family{"family"};
    bool hasGlobals = true, hasNeighbors = true, hasWants = true, comHasBar = true;
    uint32_t level = 3, score = 41;
    std::vector<MemberThing *> members;
    std::vector<uint32_t> memberIds;
    std::vector<ThumbnailThing *> thumbnails;
    uint32_t thumbnailsMade = 0;
    TextThing nameText{"nameText"}, levelText{"levelText"};
    ButtonThing aspirationButton{"aspirationButton", kAspirationButton};
    Thing barHost{"barHost"}; // fakes: cIGZWinProcHost
    BarThing bar{"bar"};

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&neighbors, &wants, &family, static_cast<Thing *>(&nameText), static_cast<Thing *>(&nameText.window),
                         static_cast<Thing *>(&levelText), static_cast<Thing *>(&levelText.window),
                         static_cast<Thing *>(&aspirationButton), static_cast<Thing *>(&aspirationButton.window), &barHost,
                         static_cast<Thing *>(&bar), &bar.proc}) {
            Know(*t);
        }
        globals.Answer(4, [this] { return hasWants ? U(wants.get()) : 0u; });
        globals.Answer(10, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        neighbors.Do(17, 1, [this](const uint32_t *a) {
            return a[0] < members.size() ? U(members[a[0]]->get()) : 0u;
        });
        family.Do(24, 1, [this](const uint32_t *a) { return a[0] == 3 ? uint32_t(memberIds.size()) : 0u; });
        family.Do(27, 1, [this](const uint32_t *a) { return memberIds.at(a[0]); });
        wants.Do(9, 1, [this](const uint32_t *a) {
            Log("wants.LevelForObject(" + Tag(a[0]) + ")");
            return level;
        });
        wants.Do(11, 2, [this](const uint32_t *a) {
            Log("wants.ScoreMotiveA2(" + Tag(a[0]) + "," + Hex(a[1] & 0xff) + ")");
            return score;
        });
        com.Do(3, 3, [this](const uint32_t *a) {
            if (!comHasBar || a[0] != 0x4bdf049e || a[1] != 0x6bdf04ba) return Al(false);
            bar.HandOut(a[2]);
            return Al(true);
        });
        barHost.Say(7, "SetWinProc", "p");
        for (int i = 0; i < 16; ++i) thumbnails.push_back(&New<ThumbnailThing>("thumbnail" + N(i)));
        PlaceParts(0x20);
        Build(Dialog::kSize, 0x7b2816, cTSWinProcFamilyDetails_Constructor, "details", {8});
        d = static_cast<Dialog *>(object);
    }
    // The window with everything in it, with this id.
    void PlaceParts(uint32_t id)
    {
        window.id = id;
        window.parts[{kNameText, kTexts}] = &nameText;
        window.directParts[{kLevelText, kTexts}] = &levelText;
        window.parts[{kAspirationButton, cIGZWinBtn::kIID}] = &aspirationButton;
        window.parts[{kBarWindow, cIGZWinProcHost::kIID}] = &barHost;
        for (uint32_t i = 0; i < 9; ++i) {
            window.parts[{id + 1 + i, cIGZWinBtn::kIID}] = &NewButton("button" + N(int32_t(i)), id + 1 + i);
            NewWindow("picture" + N(int32_t(i)), id + 0x11 + i, window);
            window.directParts.erase({id + 0x11 + i, ::cIGZWin::kIid}); // the dialog looks further down
        }
    }
    MemberThing &Join()
    {
        MemberThing &member = New<MemberThing>("member" + N(int32_t(members.size())));
        Know(member.personData);
        memberIds.push_back(static_cast<uint32_t>(members.size()));
        members.push_back(&member);
        member.attributes[kAgeAttribute] = 0x13;
        member.attributes[kAspirationAttribute] = 4;
        return member;
    }
    void Fill(uint32_t memberCount)
    {
        while (members.size() < memberCount) Join();
        WindowMessage message = Message(5);
        CallBool("fill", kOnGenMessage5, window.get(), &message);
        CallVoid("family", kSetFamily, family.get());
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    void DumpFields(const std::string &at) override
    {
        std::string line = at + "selected " + N(int32_t(d->mSelected)) + " window " + Tag(d->mWindow.Get()) + " bar " +
                           Tag(d->mAspirationBar.Get()) + " thumbnails";
        for (const auto &thumbnail : d->mThumbnails) line += " " + Tag(thumbnail.Get());
        line += " members";
        for (const auto &member : d->mMembers) line += " " + Tag(member.Get());
        for (const auto &list : d->mUnidentified30) line += " " + N(int32_t(list.size()));
        Log(line);
    }
};

void *__fastcall StandThumbnail(void *block)
{
    auto &scene = static_cast<DialogScene &>(*gScene);
    {
        difftest::NotCounted notCounted;
        Log("cTSWinProcThumbnail(" + N(int32_t(_msize(block))) + " bytes)");
    }
    ::operator delete(block);
    return static_cast<uint8_t *>(scene.thumbnails.at(scene.thumbnailsMade++)->get()) - 8;
}
int16_t __cdecl StandSecondaryAspiration(cITSNeighbor *neighbor)
{
    for (const MemberThing *member : static_cast<DialogScene &>(*gScene).members)
        if (member->obj.vt && Tag(neighbor) == member->obj.label) return member->secondary;
    std::abort();
}
cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    return self->Construct(seed == ~0u ? gClockSeed : seed);
}

struct FamilyStands : NhoodStands {
    shape::CodePatch thumbnail{0x75e6d8u, Code(&StandThumbnail)};
    shape::CodePatch ourThumbnail{const_cast<uint8_t *>(&cTSWinProcThumbnail_Constructor), Code(&StandThumbnail)};
    shape::StandIn secondary{0x54ad00, &SecondaryAspirationOfNeighbor, &StandSecondaryAspiration};
    shape::CodePatch random{0x1b8bc8u, Code(&StandRandom)};
    decltype(gRZRandomClockSeedOverride) before =
        std::exchange(gRZRandomClockSeedOverride, [](int, uint32_t) { return gClockSeed; });
    ~FamilyStands() { gRZRandomClockSeedOverride = before; }
};

DIFF_TEST(FamilyDetails_Lifetime, 0x7b2816)
{
    FamilyStands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Dump("new");
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0),
                                           s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, Dialog::kOriginalVTable)));
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x7b29f7, cTSWinProcFamilyDetails_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) {
                                        s.Fill(3);
                                        int i = 0;
                                        for (auto &list : s.d->mUnidentified30)
                                            for (int n = 0; n < 2; ++n)
                                                list.emplace_back(s.New<Thing>("extra" + N(i++)).As<cIGZUnknown>());
                                    });
}

DIFF_TEST(FamilyDetails_QueryInterface, 0x7b6e92)
{
    FamilyStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcFamilyDetails::kIID, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            void *out = &s;
            const bool found = s.Call<bool>(kQueryInterface, iid, &out);
            Log("found " + N(found) + (out == &s ? " untouched" : " " + Tag(out)));
            Log("no out " + N(s.Call<bool>(kQueryInterface, iid, static_cast<void **>(nullptr))));
        });
    }
}

DIFF_TEST(FamilyDetails_WindowMessages, 0x7b8621)
{
    FamilyStands stands;
    const auto fill = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("fill", kOnGenMessage5, s.window.get(), &message);
            s.Dump("filled");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", [](DialogScene &) {});
    fill("filled before", [](DialogScene &s) { s.Fill(2); });
    fill("no place for the bar", [](DialogScene &s) { s.window.parts.erase({kBarWindow, cIGZWinProcHost::kIID}); });
    fill("no bar", [](DialogScene &s) { s.comHasBar = false; });
    fill("no bar the second time", [](DialogScene &s) {
        s.Fill(1);
        s.comHasBar = false;
    });
    Both<DialogScene>(ctx, "no window", [&](DialogScene &s) {
        s.Fill(1);
        WindowMessage message = Message(5);
        s.CallBool("fill", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
}

// Families of every size, also larger than the window has room for, some of whose members are not to be found.
DIFF_TEST(FamilyDetails_SetFamily, 0x7b767c)
{
    FamilyStands stands;
    uint32_t missing = 0, crowded = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::mt19937 rng(seed);
        const uint32_t count = seed % 11, windowIds[] = {0x20, 0xd00ff, 0xd0100, 0xd0200};
        const uint32_t windowId = windowIds[rng() % 4], traits = rng();
        crowded += count > Dialog::kMaxMembers;
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            s.PlaceParts(windowId);
            for (uint32_t i = 0; i < count; ++i) {
                MemberThing &member = s.Join();
                member.hasPersonData = (traits >> i & 1) != 0 || i % 3 == 0;
                member.isHuman = (traits >> (i + 8) & 3) != 0;
                member.isPet = !member.isHuman;
                if ((traits >> (i + 16) & 7) == 0) {
                    s.memberIds[i] = 0x1000;
                    ++missing;
                }
            }
            s.Fill(count);
            s.d->mSelected = 1;
            s.Dump("a family");
            s.CallVoid("family again", kSetFamily, s.family.get());
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(8), 5)));
            s.CallVoid("nobody", kSetFamily, static_cast<void *>(nullptr));
            cc_test::CallSlot<void>(s.Face(8), 4, 5u);
        });
    }
    fuzz::RequireOccurred(ctx, "a member not to be found", missing);
    fuzz::RequireOccurred(ctx, "more members than places", crowded);
    for (const int what : {0, 1}) {
        Both<DialogScene>(ctx, what == 0 ? "no globals" : "no neighbours", [&](DialogScene &s) {
            s.Fill(2);
            if (what == 0) s.cells.Set(kCellGlobals, nullptr);
            else s.hasNeighbors = false;
            s.CallVoid("family", kSetFamily, s.family.get());
        });
    }
}

DIFF_TEST(FamilyDetails_ShowMembers, 0x7b79b5)
{
    FamilyStands stands;
    for (const uint32_t windowId : {0x20u, 0xd0100u}) {
        for (const int missing : {-1, 0, 1, 2}) {
            Both<DialogScene>(ctx, "window " + Hex(windowId) + " without " + N(missing), [&](DialogScene &s) {
                s.PlaceParts(windowId);
                s.Fill(4);
                if (missing == 0) s.window.parts.erase({windowId + 2, cIGZWinBtn::kIID});
                if (missing == 1) s.window.parts.erase({windowId + 0x12, ::cIGZWin::kIid});
                if (missing == 2) s.d->mMembers[1] = nullptr;
                s.CallVoid("members", kShowMembers);
                s.CallVoid("buttons", kUpdateMemberButtons);
            });
        }
    }
}

DIFF_TEST(FamilyDetails_UpdateMemberButtons, 0x7b7446)
{
    FamilyStands stands;
    for (const uint32_t windowId : {0x20u, 0xd00ffu, 0xd0100u, 0xffffff00u}) {
        for (const uint32_t count : {0u, 1u, 7u, 8u, 9u}) {
            Both<DialogScene>(ctx, "window " + Hex(windowId) + " of " + N(int32_t(count)), [&](DialogScene &s) {
                s.PlaceParts(windowId);
                s.Fill(count);
                s.d->mSelected = 3;
                s.window.parts.erase({windowId + 6, cIGZWinBtn::kIID});
                s.window.parts.erase({windowId + 0x17, ::cIGZWin::kIid});
                s.CallVoid("buttons", kUpdateMemberButtons);
            });
        }
    }
}

// Which buttons are the members', and that pressing one shows that member.
DIFF_TEST(FamilyDetails_OnButtonClick, 0x7b8bec)
{
    FamilyStands stands;
    for (const uint32_t windowId : {0x20u, 0xd0100u}) {
        for (const uint32_t button : {0u, 1u, 2u, 7u, 8u, 9u, 10u}) {
            Both<DialogScene>(ctx, "window " + Hex(windowId) + " button " + N(int32_t(button)), [&](DialogScene &s) {
                s.PlaceParts(windowId);
                s.Fill(8);
                WindowMessage click = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, windowId + button);
                s.CallBool("click", kOnButtonClick, s.window.get(), &click);
                s.Dump("clicked");
                s.CallVirtual("as a command", kOnCommand, s.window.get(), &click);
                ++click.param1;
                s.CallVirtual("another command", kOnCommand, s.window.get(), &click);
            });
        }
    }
    Both<DialogScene>(ctx, "no window", [&](DialogScene &s) {
        s.Fill(2);
        WindowMessage click = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, 0x22);
        s.CallBool("click", kOnButtonClick, static_cast<void *>(nullptr), &click);
    });
}

// Members of every kind: each aspiration alone and with a secondary one, and those that get one now.
DIFF_TEST(FamilyDetails_ShowSelectedMember, 0x7b6f9a)
{
    FamilyStands stands;
    uint32_t given = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 rng(seed);
        gClockSeed = rng();
        const uint16_t bits[] = {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x8000, 0x8001, 3};
        const uint16_t aspiration = bits[seed % std::size(bits)];
        const int16_t secondaries[] = {-1, 0, 1, 4, 0x20, int16_t(aspiration)};
        const int16_t secondary = secondaries[rng() % 6];
        const uint16_t ages[] = {1, 2, 3, 0x10, 0x13, 0x33, 0x40, 0xffff};
        const uint16_t age = ages[rng() % 8];
        const uint32_t kind = rng() % 6, without = rng() % 24, selected = rng() % 3;
        given += kind != 0 && aspiration == 0 && secondary <= 0;
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            s.Fill(3);
            s.d->mSelected = selected;
            MemberThing &member = *s.members[selected];
            member.attributes[kAspirationAttribute] = aspiration;
            member.attributes[kAgeAttribute] = age;
            member.attributes[kGenderAttribute] = uint16_t(seed & 1);
            member.secondary = secondary;
            member.isHuman = kind != 0;
            member.isPet = kind == 0;
            s.level = seed % 7;
            s.score = seed * 3 - 100;
            switch (without) {
            case 0: member.hasPersonData = false; break;
            case 1: s.window.parts.erase({kNameText, kTexts}); break;
            case 2: s.window.parts.erase({kAspirationButton, cIGZWinBtn::kIID}); break;
            case 3: s.d->mAspirationBar = nullptr; break;
            case 4: s.hasWants = false; break;
            case 5: s.cells.Set(kCellGlobals, nullptr); break;
            case 6: s.window.directParts.clear(); break;
            case 7: s.d->mMembers[selected] = nullptr; break;
            default: break;
            }
            s.CallVoid("selected", kShowSelectedMember);
        });
    }
    fuzz::RequireOccurred(ctx, "an aspiration given", given);
    Both<DialogScene>(ctx, "nobody", [&](DialogScene &s) {
        s.Fill(0);
        s.CallVoid("selected", kShowSelectedMember);
    });
}

// The text for every age on both sides of each limit, aspiration and gender.
DIFF_TEST(FamilyDetails_ShowLevel, 0x7b77da)
{
    FamilyStands stands;
    const auto show = [&](const std::string &what, int32_t aspiration, std::function<void(DialogScene &, MemberThing &)> set) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.Fill(1);
            set(s, *s.members[0]);
            s.CallVoid("level", kShowLevel, s.members[0]->get(), aspiration);
        });
    };
    for (const uint32_t age : {0u, 1u, 2u, 3u, 0xfu, 0x10u, 0x12u, 0x13u, 0x32u, 0x33u, 0x40u, 0x7fffu, 0x8000u, 0xffffu}) {
        for (const int32_t aspiration : {0, 1, 2, 3, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, -1}) {
            const std::string what = "age " + Hex(age) + " aspiration " + N(aspiration);
            for (const int gender : {0, 1, 2}) {
                show(what + " gender " + N(gender), aspiration, [&](DialogScene &s, MemberThing &member) {
                    s.level = age % 7;
                    member.attributes[kAgeAttribute] = uint16_t(age);
                    member.attributes[kGenderAttribute] = uint16_t(gender);
                });
            }
        }
    }
    show("no want simulator", 1, [](DialogScene &s, MemberThing &) { s.hasWants = false; });
    show("no globals", 1, [](DialogScene &s, MemberThing &) { s.cells.Set(kCellGlobals, nullptr); });
    show("no text", 1, [](DialogScene &s, MemberThing &) { s.window.directParts.clear(); });
    show("a pet", 1, [](DialogScene &, MemberThing &member) { member.isPet = true, member.isHuman = false; });
    show("neither", 1, [](DialogScene &, MemberThing &member) { member.isHuman = false; });
    Both<DialogScene>(ctx, "nobody", [&](DialogScene &s) {
        s.Fill(1);
        s.CallVoid("level", kShowLevel, static_cast<void *>(nullptr), 1);
    });
}

} // namespace family_details_test
