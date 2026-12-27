// Differential tests for what the buttons and the edits of cTSWinProcLotInfoDialog do (lane 261225zl): entering a lot, picking
// an apartment, packaging, renaming, the arches to the family's relations, and the descriptions the player types.
// tests/ui_winproc_lot_info_dialog_fx.h has the scene and the narrowings.
//
// Preconditions (the original reads through these unchecked, at the address given): the toolbar, the globals and the family
// manager of a lot that is entered (0x7b58d2, 0x7b5aae), the neighbourhood of a lot elsewhere (0x7b5af3), the UI's services
// and their dialog manager when a lot is renamed (0x7b693c), the neighbourhood of an apartment (0x7b7649).

#include "ui_winproc_lot_info_dialog_fx.h"

namespace lot_info_commands_test {

using namespace lotinfo;

template <auto Member> Entry Part(uint32_t rva) { return {rva, 0, -1, MemberAddress<Member>()}; }

const Entry kDoWinProcMessage{0x7b56b7, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kEnterLot = Part<&Dialog::EnterLot>(0x7b585f);
const Entry kCountRelated = Part<&Dialog::CountRelatedNeighbors>(0x7b66b5);
const Entry kShowRelations = Part<&Dialog::ShowRelations>(0x7b8367);
const Entry kOnApartmentClick = Part<&Dialog::OnApartmentClick>(0x7b6e0f);
const Entry kSelectApartment = Part<&Dialog::SelectApartment>(0x7b842f);
const Entry kAskAndPackageLot = Part<&Dialog::AskAndPackageLot>(0x7b82d2);
const Entry kPackageLot = Part<&Dialog::PackageLot>(0x7b6bc7);

// ---- the stopwatch's clock -------------------------------------------------------------------------------------------

int64_t gCounter = 1000;
BOOL WINAPI FakeCounter(LARGE_INTEGER *out)
{
    out->QuadPart = gCounter;
    return TRUE;
}
void OurCounter(uint64_t *out) { *out = uint64_t(gCounter); }
constexpr uint32_t kImportQueryPerformanceCounter = 0xd9a24c;
constexpr float kMillisecondsPerTick = 0.5f;

// The stopwatch counts two ticks to a millisecond while this lives.
struct Clock {
    difftest::Context &ctx;
    void **import;
    void *savedImport;
    float *scales;
    float savedScales[5];
    explicit Clock(difftest::Context &context)
        : ctx(context), import(ctx.image.At<void *>(kImportQueryPerformanceCounter)), savedImport(*import),
          scales(ctx.image.At<float>(cRZStopwatch::kScalesRva))
    {
        gCounter = 1000;
        Write(import, reinterpret_cast<void *>(&FakeCounter));
        std::copy_n(scales, 5, savedScales);
        std::fill_n(scales, 5, kMillisecondsPerTick);
        cRZStopwatch::sPerformanceCounterOverride = &OurCounter;
    }
    ~Clock()
    {
        cRZStopwatch::sPerformanceCounterOverride = nullptr;
        std::copy_n(savedScales, 5, scales);
        Write(import, savedImport);
    }
    static void Write(void **slot, void *value)
    {
        DWORD old = 0;
        VirtualProtect(slot, sizeof value, PAGE_READWRITE, &old);
        *slot = value;
        VirtualProtect(slot, sizeof value, old, &old);
    }
};

// A dialog that shows a lot, of any kind that has the button.
LotThing &ShowSome(InfoScene &s, std::mt19937 &rng, bool isBuilding, uint32_t mode)
{
    LotThing *lot;
    if (isBuilding) {
        lot = &s.AddBuilding(1 + int(rng() % 4), 4);
        for (const int32_t number : lot->tenants) {
            MixFamily(*s.homes[uint32_t(number)], rng);
            MixLot(*s.lots[uint32_t(number)], rng);
            s.lots[uint32_t(number)]->building = int32_t(kLot);
            s.lots[uint32_t(number)]->tenants = lot->tenants;
        }
    } else {
        lot = &s.AddLot(kLot, std::array{0u, 1u, 0u, 2u, 6u}[rng() % 5]);
        if (OneIn(rng, 2)) MixFamily(s.AddFamily(rng() % 100 + 1, kLot), rng);
    }
    MixLot(*lot, rng);
    s.MakeLoaded();
    s.ShowLot(kLot, OneIn(rng, 2) ? 0 : 6, mode);
    s.centerIsSet = true;
    return *lot;
}
void MixAnswers(InfoScene &s, std::mt19937 &rng)
{
    s.dialogAnswer = OneIn(rng, 2) ? cGZWinMsgBox::kButtonYes : 0;
    s.packageAnswer = rng() % 4;
    s.hasNameDialog = !OneIn(rng, 5);
    s.accepts = !OneIn(rng, 4);
    s.renames = !OneIn(rng, 4);
    s.archiveError = OneIn(rng, 3) ? 5 : 0;
    if (OneIn(rng, 2)) s.ownerFamily = &s.AddFamily(55, 88);
    if (OneIn(rng, 2)) s.lotElsewhere = &s.New<LotThing>("elsewhere", 40);
}

constexpr uint32_t kCommands[] = {
    0xa002,  0xb002,  0xc002,  0xd0002, 0xd0009, 0xd000b, 0xd005,  0xc0005, 0xe005,  0xa003,  0xb003,
    0xc003,  0xd0003, 0xa004,  0xb004,  0xc004,  0xd0004, 0xc005,  0xc00b,  0xd006,  0xe006,  0xa0006,
    0xc0006, 0xcfff,  0xd0122, 0xd0222, 0xd0322, 0xd0422, 0xa00a,  0xb00a,  0xc00a,  0xd000a, 0xd007,
    0xe007,  0xc0007, 0xa001,  0xa005,  0xb005,  0xe002,  0xe008,  0xd0005, 0xd0121, 0xd0123, 0xd0522,
    0xd0022, 0,       0xffffffff, 0xf002, 0xf005, 0xa0007, 0xa0005, 0xb0005, 0xb0007, 0xa0002, 0xb0002};

DIFF_TEST(LotInfoDialog_OnCommandId, 0x7b6728)
{
    InfoStands stands;
    Clock clock(ctx);
    const Wanted wanted(ctx, {"SetProperty(lotInfoAdvancedMode,1)", "SetProperty(lotInfoAdvancedMode,0)", "RenameLot(",
                              "archive.GetString(", "EndModal(window,0x0)", "EndModal(window,0x15)", "post 0x2bea2063", "post 0xe3 1:0x1",
                              "DrawArches(", "from building 1", "package dialog.ShowModal()"});
    for (const uint32_t seed : fuzz::Seeds(12)) {
        for (const uint32_t command : kCommands) {
            Both<InfoScene>(ctx, "command " + Hex(command) + ", seed " + N(int32_t(seed)), [&](InfoScene &s) {
                std::mt19937 rng(seed * 1000 + command);
                gCounter = 1000;
                s.FillPages();
                MixWorld(s, rng);
                MixAnswers(s, rng);
                const bool isBuilding = command == 0xc005 || (command >> 12 == 0xd0 && !OneIn(rng, 6)) || OneIn(rng, 4);
                ShowSome(s, rng, isBuilding, rng() % 4);
                s.CallBool("command", kOnCommandId, command);
                s.Dump("after");
                gCounter += 100 + 300 * (rng() % 3);
                if (s.d->mLot) s.CallBool("command again", kOnCommandId, command);
            });
        }
    }
}

DIFF_TEST(LotInfoDialog_EnterLot, 0x7b585f)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"post 0x2bea2063 1:0x0 2:0x7 ", "post 0x2bea2063 1:0x0 2:0xffffffff ", "'*40' object otherInfo",
                              "SetBusinessLot(0x5)", "ShowDialog('text 0xd2/0x6/", "ShowDialog('text name of", "FamilyOfNeighbor("});
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Both<InfoScene>(ctx, "enter, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            s.FillPages();
            MixWorld(s, rng);
            MixAnswers(s, rng);
            LotThing &lot = s.AddLot(kLot, std::array{0u, 0u, 1u, 1u, 2u, 5u, 9u}[rng() % 7]);
            MixLot(lot, rng);
            FamilyThing *const family = OneIn(rng, 3) ? nullptr : &s.AddFamily(4, kLot);
            if (family != nullptr) MixFamily(*family, rng);
            s.MakeLoaded();
            s.Hold(OneIn(rng, 12) ? nullptr : &lot, family);
            if (OneIn(rng, 2)) s.dialogAnswer = cGZWinMsgBox::kButtonYes;
            s.CallBool("enter", kEnterLot, OneIn(rng, 2) ? 0xffffffffu : 7u);
        });
    }
}

DIFF_TEST(LotInfoDialog_PackageLot, 0x7b6bc7)
{
    InfoStands stands;
    for (const uint32_t error : {0u, 1u, 0xffffffffu}) {
        Both<InfoScene>(ctx, "package, error " + Hex(error), [error](InfoScene &s) {
            s.archiveError = error;
            s.MakeLoaded();
            s.Hold(&s.AddLot(kLot, 0));
            s.CallVoid("package", kPackageLot);
        });
    }
}

DIFF_TEST(LotInfoDialog_AskAndPackageLot, 0x7b82d2)
{
    InfoStands stands;
    for (const uint32_t answer : {0u, 1u, 2u, 3u}) {
        for (const int state : {0, 1, 2}) {
            Both<InfoScene>(ctx, "ask, answer " + Hex(answer) + ", state " + N(state), [&](InfoScene &s) {
                s.packageAnswer = answer;
                if (state != 0) s.MakeLoaded();
                else s.Make();
                s.Hold(&s.AddLot(kLot, 0));
                s.windowShown.isShown = state == 2;
                s.CallVoid("ask", kAskAndPackageLot);
                s.CallVoid("ask again", kAskAndPackageLot);
            });
        }
    }
}

// ---- apartments ------------------------------------------------------------------------------------------------------

DIFF_TEST(LotInfoDialog_SelectApartment, 0x7b842f)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"NoArches", "0xd0003,0x1)", "SetOn()"});
    for (const uint32_t seed : fuzz::Seeds(100)) {
        Both<InfoScene>(ctx, "select, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            LotThing &building = s.AddBuilding(3, 4);
            s.MakeLoaded();
            s.Hold(&building);
            for (int i = 0; i < 3; ++i) s.d->mFamilies[1 + i] = s.homes[kFirstApartmentLot + uint32_t(i)]->As<cITSFamily>();
            if (OneIn(rng, 2)) s.d->mFamilies[0] = s.homes[kFirstApartmentLot + 1]->As<cITSFamily>(); // the lot's own
            s.d->mShowsRelations = OneIn(rng, 2);
            s.hasNeighborhood = !OneIn(rng, 8);
            s.hasFamilies = !OneIn(rng, 8);
            s.hasNeighbors = !OneIn(rng, 8);
            if (OneIn(rng, 6)) s.lots.erase(kFirstApartmentLot + 1);
            if (OneIn(rng, 8)) s.window.children.erase(0xd0000);
            s.CallVoid("select", kSelectApartment, int(rng() % 6) - 1);
        });
    }
    // A page with a fifth button: the dialog has four apartments and leaves it alone.
    for (int family = -1; family <= 4; ++family) {
        Both<InfoScene>(ctx, "select " + N(family) + " with a fifth button", [family](InfoScene &s) {
            s.FillPages();
            ButtonControl &fifth = s.New<ButtonControl>("fifth button", 0xd0522u);
            s.Know(fifth.window);
            s.pages[0xd0000]->directParts[{0xd0522u, cIGZWinBtn::kIID}] = &fifth;
            LotThing &building = s.AddBuilding(4, 4);
            s.MakeLoaded();
            s.Hold(&building);
            s.CallVoid("select", kSelectApartment, family);
        });
    }
}

DIFF_TEST(LotInfoDialog_OnApartmentClick, 0x7b6e0f)
{
    InfoStands stands;
    Clock clock(ctx);
    for (const uint32_t mode : {0u, 1u, 2u, 3u}) {
        for (const int64_t ticks : {0, 1, 400, 499, 500, 501, 502, 503, 5000}) {
            Both<InfoScene>(ctx, "clicks " + N(int32_t(ticks)) + " ticks apart, mode " + N(int32_t(mode)), [&](InfoScene &s) {
                gCounter = 1000;
                s.FillPages();
                s.modalAnswer = 1;
                LotThing &building = s.AddBuilding(3, 4);
                building.owner = 0;
                s.MakeLoaded();
                s.ShowLot(kLot, 0, 0);
                s.centerIsSet = true;
                s.d->mMode = mode;
                s.CallVoid("click", kOnApartmentClick, 2);
                s.Dump("clicked");
                gCounter += ticks;
                s.CallVoid("click again", kOnApartmentClick, 3);
                Log("clock " + N(int32_t(s.d->mSinceClick.mStart)));
            });
        }
    }
}

DIFF_TEST(LotInfoDialog_RemoveLostApartment, 0x7b7637)
{
    InfoStands stands;
    for (const uint32_t number : {21u, 22u, 99u}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            InfoScene s(ctx, side, true);
            LotThing &building = s.AddBuilding(2, 4);
            building.tenants.push_back(99);
            using Fn = bool(__cdecl *)(cITSLotInfo *, uint32_t);
            const Fn remove = side == 0 ? ctx.Original<Fn>(0x7b7637) : &Dialog::RemoveLostApartment;
            Log("removed " + N(remove(building.As<cITSLotInfo>(), number)) + " left " + N(int32_t(building.tenants.size())) +
                " counts " + s.Counts());
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "lost apartment " + N(int32_t(number)), logs[0], logs[1]);
    }
}

// ---- relations -------------------------------------------------------------------------------------------------------

// Covers 0x7b66b5
DIFF_TEST(LotInfoDialog_Relations, 0x7b8367)
{
    InfoStands stands;
    const Wanted wanted(ctx, {"DrawArches(family4)", "NoArches", "related 3", "related 0"});
    for (const uint32_t seed : fuzz::Seeds(80)) {
        Both<InfoScene>(ctx, "relations, seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            s.FillPages();
            if (!OneIn(rng, 8)) s.MakeLoaded();
            else s.Make();
            LotThing &lot = s.AddLot(kLot, 0);
            s.Hold(OneIn(rng, 8) ? nullptr : &lot, OneIn(rng, 4) ? nullptr : &s.AddFamily(4, kLot));
            s.d->mShowsRelations = OneIn(rng, 2);
            s.hasNeighborhood = !OneIn(rng, 6);
            s.hasNeighbors = !OneIn(rng, 5);
            s.related = int32_t(rng() % 4);
            Log("related " + N(s.Call<int32_t>(kCountRelated)));
            const bool hasGlobals = !OneIn(rng, 8);
            if (!hasGlobals) s.cells.Set(kCellGlobals, nullptr);
            // Only the low byte of a bool argument means anything.
            for (int i = 0; i < 3; ++i) s.CallVoid("show", kShowRelations, fuzz::DirtyBool(OneIn(rng, 2)));
        });
    }
}

// ---- the edits -------------------------------------------------------------------------------------------------------

DIFF_TEST(LotInfoDialog_DoWinProcMessage, 0x7b56b7)
{
    InfoStands stands;
    for (const uint32_t control : {0xa009u, 0xa00bu, 0xc009u, 0xd008u, 0xe004u, 0xa0004u, 0xc0008u, 0xa00au, 0u}) {
        for (const uint32_t id : {0x9b1552d8u, 0x9b1552dau, 0x9b1552d9u, 3u}) {
            for (int kind = 0; kind < 8; ++kind) {
                Both<InfoScene>(ctx, "edit " + Hex(control) + " " + Hex(id) + " kind " + N(kind), [&](InfoScene &s) {
                    EditControl &edit = s.New<EditControl>("edit", control);
                    edit.text = "what the player typed into this edit";
                    s.Know(edit.window);
                    s.MakeLoaded();
                    s.Hold((kind & 1) != 0 ? nullptr : &s.AddLot(kLot, 0), (kind & 2) != 0 ? nullptr : &s.AddFamily(3, kLot));
                    s.d->mShowsPrompt = (kind & 4) != 0;
                    WindowMessage message{};
                    message.id = id;
                    message.object = edit.get();
                    s.CallBool("message", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &message);
                    message.object = nullptr;
                    if (id != 3) s.CallBool("no edit", kDoWinProcMessage, s.window.As<ifaces::cIGZWin>(), &message);
                });
            }
        }
    }
}

} // namespace lot_info_commands_test
