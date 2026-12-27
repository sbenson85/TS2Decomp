// Differential tests for the two vacation dialogs (docs/subsystems/ui-game.md):
//   - cTSWinProcGoOnVacationDialog      (0x154 bytes, vtables 0xdf1b10, +8 0xdf1bcc, +0xc 0xdf1be0)
//   - cTSWinProcVacationBenefitsDialog  (0xa4 bytes, 0xdf1f60, +8 0xdf200c, +0xc 0xdf2044, +0x10 0xdf2058)
//   - cTSWinProcVacationBenefitsPopup   (0xd8 bytes, 0xdf206c, +8 0xdf20ec) and VacationBenefitRow (0x74 bytes)
// and their helpers: ui_text::JoinFullName, GetWeekdayName and GetWeekdayShortName, FindControllerObject. The two image copies they call,
// ui_image::FitBuffer (0x74206a) and ui_image::CopyBuffer (0x7422fc), are stood in on both sides.
//
// Each dialog scenario runs on an object the original built, on ours through our table, and on ours through the image's
// table with the hook rows in it (tests/ui_vacation_dialogs_fx.h).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the
//     classes' slots, 0x70c92e's class included, and 0x6f274e. Their answers show in what the code does.
//   - 0x7433ae (GetWeekdayShortName), as 0x7431f3: the getters asked (0x7433bd), and how often, are not compared.
//   - 0x70824d (FillDayList) without a simulator, or on a day past 6, never ends in the original; not run.
//   - 0x70d733 (AcceptBenefits) without a controller object reads through null in the original; ours gives nothing. Not
//     run with a benefit chosen.
//   - 0x70e40a (UpdateSelection) without a list, or with an empty one, reads a row that is not there; not run.
//   - 0x70d643 (ApplyToAll) and 0x70ddb9 (SetBenefit) with an accept button but no benefit object read through null in
//     the original; not run.
//   - 0x706bfe and 0x70c862 (the constructors) leave fields unset: +0x80 to +0x8c and +0x128 of the first, +0x18, +0x70,
//     +0x78 and +0x7c of the second. Compared once something set them.
//   - 0x70da08 (ListTravelers) leaves +0x18 unset without a vacation token; the points are compared only with one.
//   - 0x70dee3, 0x70e623 and 0x70cbe1 add the benefits up in 16 bits; run with the 0 and 1 the dialog writes.
//   - 0x70d330 (SetRows) divides by the row height; row height 0 is not run.
#include "ui_vacation_dialogs_fx.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "gz/cIGZWinProc.h"
#include "rz/StaticGetters.h"
#include "ui/UINameText.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace vacdlg;
using Trip = cTSWinProcGoOnVacationDialog;
using Benefits = cTSWinProcVacationBenefitsDialog;
using Popup = cTSWinProcVacationBenefitsPopup;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGoOnVacationDialog+0", Trip::kOriginalVTable, &Trip::OwnVTable},
    {"cTSWinProcGoOnVacationDialog+8", Trip::kOriginalFaceVTable, &Trip::OwnFaceVTable},
    {"cTSWinProcGoOnVacationDialog+12", Trip::kOriginalObjectDialogVTable, &Trip::OwnObjectDialogVTable},
    {"cTSWinProcVacationBenefitsDialog+0", Benefits::kOriginalVTable, &Benefits::OwnVTable},
    {"cTSWinProcVacationBenefitsDialog+8", Benefits::kOriginalObjectDialogVTable, &Benefits::OwnObjectDialogVTable},
    {"cTSWinProcVacationBenefitsDialog+12", Benefits::kOriginalFilterVTable, &Benefits::OwnFilterVTable},
    {"cTSWinProcVacationBenefitsDialog+16", Benefits::kOriginalFaceVTable, &Benefits::OwnFaceVTable},
    {"cTSWinProcVacationBenefitsPopup+0", Popup::kOriginalVTable, &Popup::OwnVTable},
    {"cTSWinProcVacationBenefitsPopup+8", Popup::kOriginalFaceVTable, &Popup::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

// A narrow argument as the game may push it: only the low byte counts.
uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

// The frame a dialog shows a Sim's portrait in.
struct PortraitFrame {
    Win frame{"frame", 0x9000};
    Bitmap mask{"portraitMask", 0x9001}, picture{"portrait", 0x9002};
    Buffer maskImage{"portraitMaskImage", 64, 72};
    PortraitFrame()
    {
        mask.image = &maskImage;
        frame.children = {&mask, &picture};
    }
};

// What both dialogs' worlds have: the dialog's window under a host, a portrait frame and the list boxes' properties.
struct DialogWorld : World {
    Win host{"host", 2}, dialog{"dialog", 1};
    PortraitFrame portrait;

    explicit DialogWorld(difftest::Context &ctx) : World(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        portraitWidth = 64;
        properties = {{"kListBoxScrollbarThumb", "0x101"},       {"kListBoxScrollbarArrows", "0x102"},
                      {"kListBoxScrollbarContainer", "0x103"},   {"kListBoxIconEnemy", "0x104"},
                      {"kListBoxIconFriend", "0x105"},           {"kListBoxIconLove", "0x106"},
                      {"kListBoxIconCrush", "0x107"},            {"kListBoxIconPetFriend", "0x108"},
                      {"kListBoxTextColorNormal", "(1,2,3)"},    {"kListBoxTextColorSelected", "(4,5,6)"},
                      {"kListBoxTextColorHighlited", "(7,8,9)"}, {"kListBoxTextColorDisabled", "(10,11,12)"},
                      {"kListBoxSelectedRowColor", "(13,14,15)"}, {"kListBoxFont", "0x5005"},
                      {"kListBoxRowHeight", "20"}};
        for (const Win *window : {&host, &dialog, &portrait.frame}) WatchWindow(*window);
        for (const Control *control : {&portrait.mask, &portrait.picture}) WatchControl(*control);
        watched.push_back(&portrait.maskImage);
    }
    void WatchWindow(const Win &window)
    {
        watched.push_back(&window);
        watched.push_back(&window.gen);
    }
    void WatchControl(const Control &control)
    {
        watched.push_back(&control);
        WatchWindow(control.window);
    }
};

template <class World_> struct Variant {
    const char *name;
    std::function<void(World_ &)> tweak;
};

void LogStyle(const vacation_ui::ListColors &colors, uint32_t rowHeight)
{
    std::string line = "row height " + N(static_cast<int32_t>(rowHeight)) + ", colours";
    for (uint32_t color : colors.mText) line += " " + X(color);
    Log(line + " " + X(colors.mSelectedRow));
}

// ---- lifetimes -------------------------------------------------------------------------------------------------------

// The +offset face `Create` hands out, back to the object.
void *ObjectOf(void *face, uint32_t offset) { return static_cast<uint8_t *>(face) - offset; }

// Runs Create (0 `rva`) on both sides: the interfaces the new object answers for, and its end through slot 5.
template <class Face>
void CheckCreate(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *ours)(), uint32_t faceOffset,
                 std::initializer_list<uint32_t> iids)
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        World world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        Face *const face = side == 0 ? ctx.Original<Face *(__cdecl *)()>(rva)() : ours();
        void *const object = ObjectOf(face, faceOffset);
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        for (uint32_t iid : iids) {
            void *out = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool known = CallSlot<bool>(object, 0, iid, &out);
            Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(object))) : "no, " + X(U(out))));
            Log("without out: " + N(CallSlot<bool>(object, 0, iid, static_cast<void **>(nullptr))));
            if (known) Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 2))));
        }
        CallSlot<uint32_t>(face, 2); // the last reference: gone
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("Create %x side %d: blocks left", rva, side);
        logs[side] = gLog;
    }
    SameLogs(ctx, "Create " + X(rva), logs[0], logs[1]);
}

// The deleting destructor (slot 5) on every route: what it returns, and that it frees the block for an odd flag only.
template <class T> void CheckDeleting(difftest::Context &ctx, const char *name)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            World world(ctx);
            gLog.clear();
            std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            if (route == Route::kHooked) {
                difftest::NotCounted quiet;
                for (const FaceTable &face : facts.faces) {
                    tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                    const uint32_t word = tables.back()->Word();
                    std::memcpy(memory + face.offset, &word, sizeof word);
                }
            }
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (%s, flags %u)", name, RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, std::string(name) + " deleting (" + RouteName(route) + ")", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object.
template <class T>
void CheckLifetime(difftest::Context &ctx, const char *name, const std::function<void(T &, World &)> &fill,
                   const std::function<void(const T &)> &state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        World world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        if (way & 1) {
            ::new (static_cast<void *>(memory)) T;
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
        }
        T &object = *reinterpret_cast<T *>(memory);
        state(object);
        fill(object, world);
        gLogReleases = true;
        if (way & 2) {
            object.~T();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(facts.destructor)(memory);
        }
        gLogReleases = false;
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (way %d)", name, way);
        if (way == 0) {
            expected = gLog;
        } else {
            SameLogs(ctx, std::string(name) + " lifetime, way " + N(way), expected, gLog);
        }
    }
}

// Gives a reference member an object of its own, named after it.
template <class I> void Fill(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = world.Make<Obj>(name).template As<I>();
}

constexpr char kLongText[] = "a text too long for the string's own buffer";

} // namespace

// ---- cTSWinProcGoOnVacationDialog ------------------------------------------------------------------------------------

namespace {

// Two families, seven Sims the target knows more or less, and the dialog's children.
struct TripWorld : DialogWorld {
    Button accept{"accept", 0xaaaa}, cancel{"cancel", 0xbbbb}, add{"add", 0x2000}, remove{"remove", 0x1000},
        availableByName{"availableByName", 0xb3000}, availableByRelationship{"availableByRelationship", 0xb4000},
        availableBySortValue{"availableBySortValue", 0xbe000}, chosenByName{"chosenByName", 0xb7000},
        chosenByRelationship{"chosenByRelationship", 0xb8000}, chosenBySortValue{"chosenBySortValue", 0xbf000};
    ListBox available{"available", 0x5000}, chosen{"chosen", 0x6000}, durations{"durations", 0x7000}, days{"days", 0x8000};
    TextControl cost{"cost", 0xaccdf819};
    Family home{"home", {111, 112, 113}, 7}, homeless{"homeless", {114}, 0}, elsewhere{"elsewhere", {115}, 8};

    explicit TripWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        scripts[Trip::kScriptInstance] = &dialog;
        for (Control *control : std::initializer_list<Control *>{
                 &accept, &cancel, &add, &remove, &availableByName, &availableByRelationship, &availableBySortValue,
                 &chosenByName, &chosenByRelationship, &chosenBySortValue, &available, &chosen, &durations, &days, &cost}) {
            dialog.children.push_back(control);
            WatchControl(*control);
        }
        dialog.children.push_back(&portrait.frame);
        add.window.flags = remove.window.flags = 2; // enabled by the script

        Text_(kTripGroup, 0x258, 8, "now");
        Text_(kTripGroup, 0x258, 10, "%d d %d n");
        Text_(kTripGroup, 0x258, 11, "3,4,0x7");
        Text_(kTripGroup, 0x258, 12, "1000");
        Text_(kTripGroup, 0x258, 13, "costs %s");
        Text_(kTripGroup, 0x258, 14, "399");

        AddNeighbor(11, 111, "Cy", "Dee");
        AddNeighbor(12, 112, "Al", "Dee");
        AddNeighbor(13, 113, "Bo", "Dee");
        AddNeighbor(14, 114, "Di", "Ash");
        AddNeighbor(15, 115, "Ed", "Ash");
        AddNeighbor(-16, 116, "Flo", "Cox");
        AddNeighbor(17, 117, "Gus", "Cox");
        familyById = {{1, nullptr}, {2, &homeless}, {3, &home}, {4, &elsewhere}};
        KnownSim &friendly = AddKnown(111);
        friendly.friend11 = true, friendly.scoreA = 40, friendly.scoreB = 30, friendly.sortValue = 5;
        KnownSim &enemy = AddKnown(112);
        enemy.enemy = true, enemy.scoreA = -40, enemy.scoreB = -10, enemy.sortValue = 9;
        KnownSim &lover = AddKnown(113);
        lover.love = true, lover.friend14 = true, lover.scoreA = 90, lover.scoreB = 80, lover.sortValue = 1;
        KnownSim &crush = AddKnown(114);
        crush.crush = true, crush.enemy = true, crush.scoreA = 10, crush.scoreB = 5, crush.sortValue = 7;
        AddKnown(999);
        stackObject.SetIds({11, 12, 13, 99, 14, 15, 11, -16, 17});
    }
};

void LogEntries(const char *name, const Trip::EntryList &entries)
{
    for (const Trip::EntryRef &entry : entries) {
        cITSUIPhoneBookEntryNeighbor *const e = entry.Get();
        if (!e) {
            Log(std::string(name) + ": no entry");
            continue;
        }
        Log(std::string(name) + ": " + N(static_cast<int32_t>(e->GetNeighborId())) + "/" +
            N(static_cast<int32_t>(e->GetFamilyId())) + " '" + e->GetFirstName()->ToChar() + "' '" +
            e->GetLastName()->ToChar() + "' '" + e->GetHouseholdName()->ToChar() + "' '" + e->GetExtraText()->ToChar() +
            "' " + N(e->GetUnidentified8C()) + N(e->GetUnidentified8D()) + N(e->GetUnidentified8E()) +
            N(e->GetUnidentified8F()) + " " + N(e->GetRelationshipScore()) + " " + N(e->GetSortValue()));
    }
}

void LogTrip(Trip *trip)
{
    Log("state " + N(static_cast<int32_t>(trip->mState)) + (trip->mShowing ? ", showing" : "") + ", script " +
        X(trip->mScriptInstance) + ", target " + NameOf(U(trip->mTarget)) + ", stack " + NameOf(U(trip->mStackObject)));
    LogStyle(trip->mColors, trip->mRowHeight);
    LogEntries("available", trip->mAvailable);
    LogEntries("chosen", trip->mChosen);
    std::string ids = "entries";
    for (const auto &entry : trip->mEntries) ids += " " + N(static_cast<int32_t>(entry.first));
    Log(ids);
    for (const cRZString &text : trip->mTexts) Log("text '" + text.mString + "'");
}

// The dialog bound to its objects and attached to its window.
void OpenTrip(Subject<Trip> &trip, TripWorld &world)
{
    trip->mTarget = world.target.As<ifaces::cTSObject>();
    trip->mStackObject = world.stackObject.As<ifaces::cTSObject>();
    Log("loaded " + N(trip.Call<bool>(30)));
}

bool Command(Subject<Trip> &trip, TripWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = trip.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
    return handled;
}
bool Click(Subject<Trip> &trip, TripWorld &world, uint32_t id)
{
    return Command(trip, world, Trip::kCommandButtonClick, id);
}
void Select(Subject<Trip> &trip, TripWorld &world, ListBox &list, int32_t row)
{
    list.selected = row;
    Command(trip, world, Trip::kCommandListSelection, list.window.id);
}

template <class Scenario>
void CompareTrip(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(TripWorld &)> &tweak, Scenario scenario)
{
    Compare<Trip, TripWorld>(ctx, what, expected, tweak, scenario);
}
const std::function<void(TripWorld &)> kAsItIs = [](TripWorld &) {};

} // namespace

DIFF_TEST(TSWinProcGoOnVacationDialog_Lifetime, 0x706bfe) // and 0x706d37, 0x706f70, 0x707661, 0x707cd4
{
    Stands stands;
    CheckCreate(ctx, 0x707661, &Trip::Create, 8,
                {cITSObjectDialog::kIID, cITSWinProcGoOnVacationDialog::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Trip>(ctx, "GoOnVacation");
    CheckLifetime<Trip>(
        ctx, "GoOnVacation",
        [](Trip &trip, World &world) {
            Fill(world, trip.mWindow, "window");
            Fill(world, trip.mAcceptBtn, "accept");
            Fill(world, trip.mCancelBtn, "cancel");
            Fill(world, trip.mFont, "font");
            Fill(world, trip.mScrollbarContainer, "container");
            Fill(world, trip.mScrollbarArrows, "arrows");
            Fill(world, trip.mScrollbarThumb, "thumb");
            Fill(world, trip.mEnemyIcon, "enemy");
            Fill(world, trip.mFriendIcon, "friend");
            Fill(world, trip.mLoveIcon, "love");
            Fill(world, trip.mCrushIcon, "crush");
            Fill(world, trip.mPetFriendIcon, "petFriend");
            Fill(world, trip.mAvailableList, "available");
            Fill(world, trip.mChosenList, "chosen");
            Fill(world, trip.mDurationList, "durations");
            Fill(world, trip.mDayList, "days");
            Fill(world, trip.mCostText, "cost");
            Trip::EntryRef entry;
            for (const char *name : {"entryA", "entryB"}) {
                Fill(world, entry, name);
                trip.mAvailable.push_back(entry);
                trip.mEntries.emplace(U(entry.Get()), nullptr);
            }
            Fill(world, entry, "entryC");
            trip.mChosen.push_back(entry);
            trip.mEntries.clear();
            trip.mEntries.emplace(1u, entry);
            for (cRZString &text : trip.mTexts) text.mString = kLongText;
        },
        [](const Trip &trip) {
            Log("state " + N(static_cast<int32_t>(trip.mState)) + N(trip.mShowing) + " script " + X(trip.mScriptInstance) +
                " window " + N(static_cast<bool>(trip.mWindow)) + " target " + X(U(trip.mTarget)) + " stack " +
                X(U(trip.mStackObject)) + " lists " + N(static_cast<int32_t>(trip.mAvailable.size() + trip.mChosen.size())) +
                " entries " + N(static_cast<int32_t>(trip.mEntries.size())));
            for (uint32_t color : trip.mColors.mText) Log("colour " + X(color));
            Log("selected row " + X(trip.mColors.mSelectedRow));
            for (const cRZString &text : trip.mTexts) Log("text '" + text.mString + "'");
        });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_AttachAndDetach, 0x708b10) // and 0x709166, 0x706fa9, 0x7086a0
{
    Stands stands;
    const Variant<TripWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no property host", [](TripWorld &w) { w.haveProperties = false; }},
        {"no pet friend icon", [](TripWorld &w) { w.properties.erase("kListBoxIconPetFriend"); }},
        {"no love or friend icon (fall-through)", [](TripWorld &w) {
             w.properties.erase("kListBoxIconLove");
             w.properties.erase("kListBoxIconFriend");
             w.missingImages.insert(0);
             for (KnownSim *k : w.known) {
                 if (k->personDataId == 113) {
                     k->crush = true;
                     k->enemy = true;
                 }
             }
         }},
        {"no colours", [](TripWorld &w) {
             w.properties.erase("kListBoxTextColorNormal");
             w.properties.erase("kListBoxSelectedRowColor");
         }},
        {"no list font", [](TripWorld &w) { w.missingFonts[0x5005] = true; }},
        {"no font manager", [](TripWorld &w) { w.controlsService = nullptr; }},
        {"nobody to choose", [](TripWorld &w) { w.stackObject.SetIds({}); }},
        {"no parent", [](TripWorld &w) { w.dialog.parent = nullptr; }},
        {"no portrait", [](TripWorld &w) { w.portraitWidth = 0; }},
        {"no portrait frame", [](TripWorld &w) { w.dialog.children.pop_back(); }},
        {"no portrait mask", [](TripWorld &w) { w.portrait.frame.children = {&w.portrait.picture}; }},
        {"no portrait mask image", [](TripWorld &w) { w.portrait.mask.image = nullptr; }},
        {"no portrait picture", [](TripWorld &w) { w.portrait.frame.children = {&w.portrait.mask}; }},
        {"only sort buttons missing", [](TripWorld &w) {
             auto &children = w.dialog.children;
             children.erase(std::remove(children.begin(), children.end(), &w.chosenByName), children.end());
         }},
    };
    for (const auto &variant : variants) {
        CompareTrip(ctx, std::string("attach: ") + variant.name, "LoadProperties(dialog,0xcccc)", variant.tweak,
                    [](Subject<Trip> &trip, TripWorld &world) {
                        OpenTrip(trip, world);
                        LogTrip(trip.get());
                        gLogReleases = true;
                        WindowMessage message{};
                        Log("detached " + N(trip.Call<bool>(7, &world.dialog, &message)));
                        gLogReleases = false;
                        LogTrip(trip.get());
                        trip.Call<void>(42); // no window: nothing to show a portrait in
                        trip.Call<void>(37);
                        Log("lists " + N(static_cast<bool>(trip->mAvailableList)) + ", cost " +
                            N(static_cast<bool>(trip->mCostText)));
                    });
    }
    // Without a window, a script or a child for the lists.
    CompareTrip(ctx, "attach: null window", "attached 0", kAsItIs, [](Subject<Trip> &trip, TripWorld &) {
        WindowMessage message{};
        Log("attached " + N(trip.Call<bool>(6, static_cast<void *>(nullptr), &message)));
    });
    CompareTrip(ctx, "load: no script", "loaded 0", [](TripWorld &w) { w.scriptsLoad = false; }, OpenTrip);
    CompareTrip(ctx, "load: a script that failed halfway", "loaded 0", [](TripWorld &w) { w.scriptsReport = false; }, OpenTrip);
    CompareTrip(ctx, "load: no window in the script", "loaded 0", [](TripWorld &w) { w.scripts.clear(); }, OpenTrip);
    CompareTrip(ctx, "load: twice", "loaded 1", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        OpenTrip(trip, world);
    });
    CompareTrip(ctx, "lists: none there", "without lists", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        world.dialog.children.clear();
        trip->mWindow = world.dialog.As<ifaces::cIGZWin>();
        trip.Call<void>(37);
        Log("without lists " + N(static_cast<bool>(trip->mAvailableList)) + N(static_cast<bool>(trip->mDayList)));
        trip.Call<void>(42);
        Trip::EntryList none;
        trip.Call<void>(41, &none, static_cast<void *>(nullptr), Junk(true));
    });
    CompareTrip(ctx, "messages", "escape 1", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        WindowMessage escape = Message(WindowMessage::kKeyDown, 0x1b);
        Log("escape " + N(trip.Call<bool>(3, &world.dialog, &escape)));
        WindowMessage other = Message(WindowMessage::kKeyDown, 0x1c);
        Log("other key " + N(trip.Call<bool>(3, &world.dialog, &other)));
        WindowMessage focus = Message(WindowMessage::kFocusGained);
        Log("focus " + N(trip.Call<bool>(3, &world.dialog, &focus)));
        LogTrip(trip.get());
        trip.Call<void>(31, Junk(false));
        trip.Call<void>(31, Junk(true));
        Log("found " + N(trip.Call<void *>(36, 113u) != nullptr) + N(trip.Call<void *>(36, 5u) != nullptr));
        Log("after modal " + N(trip.Call<bool>(28)) + N(trip.Call<bool>(29)));
        Log("after modal " + N(trip.Call<bool>(29)));
        trip.Call<void>(31, 1u); // no button any more
    });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_GatherCandidates, 0x707172)
{
    Stands stands;
    const Variant<TripWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no globals", [](TripWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no neighbours", [](TripWorld &w) { w.neighborsObj = nullptr; }},
        {"no families", [](TripWorld &w) { w.familiesObj = nullptr; }},
        {"no neighbourhood", [](TripWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no lot", [](TripWorld &w) { w.lotObj = nullptr; }},
        {"no bridge", [](TripWorld &w) { w.bridgeObj = nullptr; }},
        {"the target is no person", [](TripWorld &w) { w.target.faces.clear(); }},
        {"nobody known", [](TripWorld &w) { w.known.clear(); }},
        {"known, but not as such", [](TripWorld &w) { w.known[0]->faces.clear(); }},
        {"known twice", [](TripWorld &w) { w.AddKnown(111).crush = true; }},
        {"no ids", [](TripWorld &w) { w.stackObject.ids.reset(); }},
        {"no neighbours of these ids", [](TripWorld &w) { w.neighborById.clear(); }},
        {"in two families", [](TripWorld &w) { w.homeless.members = {111, 114}; }},
    };
    for (const auto &variant : variants) {
        CompareTrip(ctx, std::string("gather: ") + variant.name, "entries", variant.tweak,
                    [](Subject<Trip> &trip, TripWorld &world) {
                        trip->mTarget = world.target.As<ifaces::cTSObject>();
                        trip->mStackObject = world.stackObject.As<ifaces::cTSObject>();
                        Trip::EntryRef old;
                        old = new cTSUIPhoneBookEntryNeighbor;
                        trip->mAvailable.push_back(old);
                        trip->mChosen.push_back(old);
                        trip->mEntries.emplace(5u, old);
                        old = nullptr;
                        trip.Call<void>(32);
                        LogTrip(trip.get());
                        trip.Call<void>(32); // again: the same Sims
                        LogEntries("again", trip->mAvailable);
                    });
    }
    CompareTrip(ctx, "gather: no stack object", "entries", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        trip->mTarget = world.target.As<ifaces::cTSObject>();
        trip.Call<void>(32);
        LogTrip(trip.get());
    });
    CompareTrip(ctx, "gather: no target", "available: 111", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        trip->mStackObject = world.stackObject.As<ifaces::cTSObject>();
        trip.Call<void>(32);
        LogTrip(trip.get());
    });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_Sort, 0x7088d8) // and 0x7088fe, 0x7088be
{
    Stands stands;
    for (uint32_t seed = 0; seed < 12; ++seed) {
        const int count = seed < 4 ? static_cast<int>(seed) : static_cast<int>(seed) * 7;
        const auto fill = [seed, count](Trip::EntryList &entries) {
            std::mt19937 random(seed);
            for (int i = 0; i < count; ++i) {
                Trip::EntryRef entry;
                entry = new cTSUIPhoneBookEntryNeighbor;
                entry->SetNeighborId(static_cast<uint32_t>(i));
                entry->SetHouseholdName(cRZString("n" + std::to_string(random() % 1000)));
                entry->SetRelationshipScore(static_cast<int32_t>(random() % 200) - 100);
                entry->SetSortValue(static_cast<int32_t>(random() % 50) - 25);
                entry->SetUnidentified8E(random() % 5 == 0);
                entry->SetUnidentified8F(random() % 5 == 0);
                entries.push_back(entry);
            }
        };
        for (unsigned slot : {33u, 34u, 35u}) {
            CompareTrip(ctx, "sort " + N(static_cast<int32_t>(slot)) + " of " + N(count), "sorted", kAsItIs,
                        [&](Subject<Trip> &trip, TripWorld &) {
                            Trip::EntryList entries;
                            fill(entries);
                            trip.Call<void>(slot, &entries);
                            Log("sorted");
                            LogEntries("entry", entries);
                        });
        }
    }
    // An empty reference counts as equal to any.
    for (unsigned slot : {33u, 34u, 35u}) {
        CompareTrip(ctx, "sort with a gap", "no entry", kAsItIs, [slot](Subject<Trip> &trip, TripWorld &) {
            Trip::EntryList entries(3);
            entries[0] = new cTSUIPhoneBookEntryNeighbor;
            entries[0]->SetNeighborId(1);
            entries[2] = new cTSUIPhoneBookEntryNeighbor;
            entries[2]->SetNeighborId(2);
            entries[2]->SetRelationshipScore(50);
            trip.Call<void>(slot, &entries);
            LogEntries("entry", entries);
        });
    }
}

DIFF_TEST(TSWinProcGoOnVacationDialog_Commands, 0x709042) // and 0x708f23, 0x707903, 0x707d4f, 0x707a9b, 0x708918
{
    Stands stands;
    CompareTrip(ctx, "move and sort", "chosen: 11", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        const uint32_t sorts[] = {0xb4000, 0xbe000, 0xb3000, 0xb8000, 0xbf000, 0xb7000};
        for (uint32_t id : sorts) Click(trip, world, id);
        LogTrip(trip.get());
        // One by one to the chosen, by whatever is selected, then back.
        for (int32_t row : {1, 0, 4, 2, 9, -1}) {
            Select(trip, world, world.available, row < static_cast<int32_t>(world.available.rows.size()) ? row : 0);
            world.available.selected = row;
            Click(trip, world, 0x2000);
            LogTrip(trip.get());
        }
        for (uint32_t id : sorts) {
            Click(trip, world, id);
            LogTrip(trip.get());
        }
        for (int32_t row : {1, 0, 7, -1}) {
            world.available.selected = -1;
            if (row < static_cast<int32_t>(world.chosen.rows.size())) Select(trip, world, world.chosen, row);
            world.chosen.selected = row;
            Click(trip, world, 0x1000);
            LogTrip(trip.get());
        }
    });
    CompareTrip(ctx, "other commands", "command 0x5: 0", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        Command(trip, world, Trip::kCommandListSelection, 0x5000); // nothing attached yet
        Command(trip, world, Trip::kCommandListSelection, 0x6000);
        Trip::EntryList from(1), to;
        Log("unattached " + N(trip.Call<bool>(40, &from, &to, 0)));
        OpenTrip(trip, world);
        Click(trip, world, 0x1234);
        Log("command 0x5: " + N(Command(trip, world, 5, 0x2000)));
        for (ListBox *list : {&world.available, &world.chosen, &world.days}) { // no selection command
            list->selected = 0;
            Command(trip, world, 5, list->window.id);
        }
        WindowMessage click = Message(WindowMessage::kCommand, Trip::kCommandButtonClick, 0xb3000);
        Log("no window " + N(trip.Call<bool>(13, static_cast<void *>(nullptr), &click)));
        for (ListBox *list : {&world.available, &world.chosen, &world.durations, &world.days}) {
            world.available.selected = world.chosen.selected = -1;
            Command(trip, world, Trip::kCommandListSelection, list->window.id);
        }
        // Moving: out of range, and a gap in the list.
        Log("moved " + N(trip.Call<bool>(40, &from, &to, 0)) + N(static_cast<int32_t>(from.size())) +
            N(static_cast<int32_t>(to.size())));
        Log("moved " + N(trip.Call<bool>(40, &from, &to, 1)) + N(trip.Call<bool>(40, &from, &to, -1)));
    });
    CompareTrip(ctx, "a full party", "add.win.SetFlag(0x2,0)", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        Trip::EntryRef companion;
        companion = trip->mAvailable[0];
        for (int size = 6; size < 10; ++size) {
            trip->mChosen.assign(static_cast<size_t>(size), companion);
            Select(trip, world, world.available, 0);
        }
    });
    CompareTrip(ctx, "selection kept", "available.SelectRow", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        for (int32_t selected : {-1, 0, 3, 6, 40}) {
            for (bool keep : {false, true}) {
                world.available.selected = selected;
                world.available.top = static_cast<uint32_t>(selected + 2);
                // The portrait goes by the selection left after the rows are back.
                trip.Call<void>(41, &trip->mAvailable, &world.available, Junk(keep));
            }
        }
        for (int32_t sort : {-1, 1, 2, 3}) {
            for (int32_t chosenSort : {-1, 1, 2, 3}) {
                trip.Call<void>(39, sort, chosenSort, Junk(sort > 1));
                Log("sorts " + N(trip->mAvailableSort) + N(trip->mChosenSort));
            }
        }
        Trip::EntryList gap(2);
        trip.Call<void>(41, &gap, &world.chosen, Junk(false));
    });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_DaysDurationsAndCost, 0x70824d) // and 0x7083c0, 0x708918
{
    Stands stands;
    for (int32_t today = 0; today < 7; ++today) {
        CompareTrip(ctx, "days from " + N(today), "days.AddTextRow", [today](TripWorld &w) { w.today = today; },
                    [](Subject<Trip> &trip, TripWorld &world) {
                        OpenTrip(trip, world);
                        world.days.rows.clear();
                        trip.Call<void>(43);
                        for (const ListBox::Row &row : world.days.rows) Log("day " + N(static_cast<int32_t>(row.key)));
                    });
    }
    CompareTrip(ctx, "no day names", "days.AddTextRow", [](TripWorld &w) { w.dayNamesThere = false; }, OpenTrip);

    const char *const counts[] = {"", "5", "3,,4", "1,2,3,4,5,6,7,8", "x,010,0x10,-2,"};
    for (const char *text : counts) {
        CompareTrip(ctx, std::string("durations ") + text, "durations.SelectRow(0,1,1,0)",
                    [text](TripWorld &w) { w.Text_(kTripGroup, 0x258, 11, text); },
                    [](Subject<Trip> &trip, TripWorld &world) {
                        OpenTrip(trip, world);
                        for (const ListBox::Row &row : world.durations.rows)
                            Log("duration " + N(static_cast<int32_t>(row.key)));
                    });
    }

    const struct {
        const char *highest, *lowest;
    } prices[] = {{"1000", "399"}, {"500", "500"}, {"0x100", "7"}, {"33333", "1"}, {"0", "0"}, {"700", "1000"}};
    for (const auto &price : prices) {
        CompareTrip(ctx, std::string("cost ") + price.highest + " to " + price.lowest, "cost.SetCaption",
                    [&price](TripWorld &w) {
                        w.Text_(kTripGroup, 0x258, 12, price.highest);
                        w.Text_(kTripGroup, 0x258, 14, price.lowest);
                    },
                    [](Subject<Trip> &trip, TripWorld &world) {
                        OpenTrip(trip, world);
                        Trip::EntryRef companion;
                        companion = trip->mAvailable[0];
                        for (size_t companions : {0u, 1u, 3u, 8u}) {
                            trip->mChosen.assign(companions, companion);
                            for (int32_t day = 0; day < 7; ++day) {
                                Select(trip, world, world.days, day);
                                Log("total " + N(static_cast<int32_t>(trip->mTotalCost)));
                            }
                        }
                    });
    }
}

DIFF_TEST(TSWinProcGoOnVacationDialog_AcceptAndCancel, 0x70798a) // and 0x707963, 0x706f92, 0x707d30
{
    Stands stands;
    for (uint32_t total : {0u, 9999u, 10000u, 123456u, 700000u}) {
        CompareTrip(ctx, "accept at " + N(static_cast<int32_t>(total)), "target.SetArgument(3,",
                    [](TripWorld &w) { w.stackObject.ids->reserve(20); },
                    [total](Subject<Trip> &trip, TripWorld &world) {
                        OpenTrip(trip, world);
                        trip->mChosen = trip->mAvailable;
                        trip->mChosen.insert(trip->mChosen.begin() + 1, Trip::EntryRef());
                        world.days.selected = 3;
                        world.durations.selected = 1;
                        world.duringInput = [&trip] { Log("state " + N(static_cast<int32_t>(trip->mState))); };
                        trip->mTotalCost = total;
                        Click(trip, world, 0xaaaa);
                        Log(world.stackObject.IdsText() + ", state " + N(static_cast<int32_t>(trip->mState)));
                    });
    }
    CompareTrip(ctx, "accept alone", "winMgr.SendInputEvent(0xf,dialog,1)", kAsItIs,
                [](Subject<Trip> &trip, TripWorld &world) {
                    OpenTrip(trip, world);
                    Click(trip, world, 0xaaaa);
                    Log(world.stackObject.IdsText());
                });
    CompareTrip(ctx, "accept without ids", "accepted 0", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        Log("unattached " + N(trip.Call<bool>(26)) + N(trip.Call<bool>(27)));
        OpenTrip(trip, world);
        difftest::NotCounted quiet;
        const std::unique_ptr<ObjectIds> ids = std::move(world.stackObject.ids);
        Log("accepted " + N(trip.Call<bool>(26)) + ", state " + N(static_cast<int32_t>(trip->mState)));
    });
    CompareTrip(ctx, "cancel", "winMgr.SendInputEvent(0xf,dialog,0)", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        world.duringInput = [&trip] { Log("state " + N(static_cast<int32_t>(trip->mState))); };
        Click(trip, world, 0xbbbb);
        Log("state " + N(static_cast<int32_t>(trip.CallFace<uint32_t>(0xc, 7))));
        trip.CallFace<void>(0xc, 9);
        Log("state " + N(static_cast<int32_t>(trip.CallFace<uint32_t>(0xc, 7))));
        trip->mState = 1;
        trip.CallFace<void>(0xc, 10);
        Log("state " + N(static_cast<int32_t>(trip.CallFace<uint32_t>(0xc, 7))));
    });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_Bind, 0x707ebb) // and 0x707d3b, 0x7077b6
{
    Stands stands;
    const auto texts = [](TripWorld &w) {
        for (uint32_t group : {kSourceGroup, kObjectFileGroup, kGlobalsGroup}) {
            for (uint16_t entry : {uint16_t(0), uint16_t(3), uint16_t(4), uint16_t(5), uint16_t(0x206)})
                w.Text_(group, 0x12d, entry, X(group) + ":" + N(entry));
        }
    };
    // First 3, second 0x206, third 4, fourth 5; other bytes that would show if they were read.
    std::vector<uint8_t> parameters(0x20, 0x77);
    parameters[7] = 4, parameters[8] = 5, parameters[10] = 3, parameters[0x11] = 6, parameters[0x12] = 2;
    const auto bind = [&](Subject<Trip> &trip, uint8_t flags, void *object) {
        parameters[0xc] = flags;
        trip->mState = 3;
        for (cRZString &text : trip->mTexts) text.mString = "old";
        trip.CallFace<void>(0xc, 6, object, static_cast<const void *>(parameters.data()));
        Log("stack " + NameOf(U(trip->mStackObject)) + ", state " + N(static_cast<int32_t>(trip->mState)));
        for (const cRZString &text : trip->mTexts) Log("text '" + text.mString + "'");
    };
    const Variant<TripWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no globals", [](TripWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no objects", [](TripWorld &w) { w.objectsObj = nullptr; }},
        {"no definitions", [](TripWorld &w) { w.definitionsObj = nullptr; }},
        {"no definition", [](TripWorld &w) { w.records.clear(); }},
        {"no source", [](TripWorld &w) { static_cast<World::Record *>(w.records[0x4000])->sourceObj = nullptr; }},
        {"no object file", [](TripWorld &w) { static_cast<World::Record *>(w.records[0x4000])->objectFileObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        CompareTrip(ctx, std::string("bind: ") + variant.name, "stack",
                    [&](TripWorld &w) {
                        texts(w);
                        variant.tweak(w);
                    },
                    [&](Subject<Trip> &trip, TripWorld &world) {
                        bind(trip, 0, &world.frame); // no target yet
                        trip->mState = 3;
                        trip.CallFace<void>(0xc, 5, &world.target);
                        Log("target " + NameOf(trip.CallFace<uint32_t>(0xc, 12)) + ", state " +
                            N(static_cast<int32_t>(trip->mState)));
                        bind(trip, 0, nullptr);
                        for (uint8_t flags : {0x00, 0x01, 0x40, 0x41, 0xbe}) bind(trip, flags, &world.frame);
                    });
    }
    CompareTrip(ctx, "faces", "name ''", kAsItIs, [](Subject<Trip> &trip, TripWorld &) {
        cRZString *const name = trip.CallFace<cRZString *>(0xc, 11);
        Log("name '" + name->mString + "' " + N(name == trip.CallFace<cRZString *>(0xc, 11)));
        trip.CallFace<void>(0xc, 3, 1u);
        trip.CallFace<void>(0xc, 4, 1u);
        Log("object dialog at +" + N(static_cast<int32_t>(U(trip.CallFace<void *>(8, 3)) - U(trip.get()))));
        for (uint32_t offset : {0u, 8u, 0xcu}) {
            void *out = nullptr;
            const bool known = trip.CallFace<bool>(offset, 0, cITSObjectDialog::kIID, &out);
            const uint32_t references = trip.CallFace<uint32_t>(offset, 1);
            Log("asked " + N(known) + " +" + N(static_cast<int32_t>(U(out) - U(trip.get()))) + ", references " +
                N(static_cast<int32_t>(references)));
        }
    });
}

DIFF_TEST(TSWinProcGoOnVacationDialog_Show, 0x708551)
{
    Stands stands;
    const Variant<TripWorld> variants[] = {
        {"as it is", kAsItIs},
        {"no toolbar", [](TripWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no main window", [](TripWorld &w) { w.mainWindow = nullptr; }},
        {"no window manager", [](TripWorld &w) { w.winMgrService = nullptr; }},
        {"no script", [](TripWorld &w) { w.scriptsLoad = false; }},
        {"odd sizes", [](TripWorld &w) { w.dialog.width = 1100, w.dialog.height = 772; }},
    };
    for (const auto &variant : variants) {
        CompareTrip(ctx, std::string("show: ") + variant.name, "shown", variant.tweak,
                    [](Subject<Trip> &trip, TripWorld &world) {
                        trip->mTarget = world.target.As<ifaces::cTSObject>();
                        trip->mStackObject = world.stackObject.As<ifaces::cTSObject>();
                        world.modal = [&trip, &world] {
                            Log("modal, state " + N(static_cast<int32_t>(trip->mState)) + N(trip->mShowing));
                            Click(trip, world, 0xbbbb);
                        };
                        Log("shown " + N(trip.CallFace<bool>(0xc, 8)));
                        Log("state " + N(static_cast<int32_t>(trip->mState)) + N(trip->mShowing) +
                            N(static_cast<bool>(trip->mWindow)));
                    });
    }
    CompareTrip(ctx, "show: already", "shown 0", kAsItIs, [](Subject<Trip> &trip, TripWorld &world) {
        OpenTrip(trip, world);
        trip->mShowing = true;
        Log("shown " + N(trip.CallFace<bool>(0xc, 8)) + N(trip->mShowing));
    });
}

// ---- cTSWinProcVacationBenefitsDialog --------------------------------------------------------------------------------

namespace {

struct BenefitsWorld : DialogWorld {
    Button accept{"accept", 0xaaaa}, applyToAll{"applyToAll", 0x2000};
    ListBox travelers{"travelers", 0x5000};
    TextControl points{"points", 0xab07};
    Win panelHost{"panels", 0x1359b998};
    Win popup{"popup", 0x77};
    Bitmap popupPicture{"popupPicture", 0x1001};
    Win popupTitle{"popupTitle", 0x2001};
    TextControl popupText{"popupText", 0x2003};
    Buffer popupMask{"popupMask", 40, 30}, panelMask{"panelMask", 32, 32};
    cTSInventory items;
    Record *benefits;
    int32_t panels = 0;

    explicit BenefitsWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        scripts[Benefits::kScriptInstance] = &dialog;
        scripts[Popup::kScriptInstance] = &popup;
        for (Control *control : std::initializer_list<Control *>{&accept, &applyToAll, &travelers, &points}) {
            dialog.children.push_back(control);
            WatchControl(*control);
        }
        WatchControl(popupPicture);
        WatchControl(popupText);
        for (Win *window : {&panelHost, &popup, &popupTitle}) WatchWindow(*window);
        watched.push_back(&popupMask);
        watched.push_back(&panelMask);
        dialog.children.push_back(&panelHost);
        dialog.children.push_back(&portrait.frame);
        popup.children = {&popupPicture, &popupTitle, &popupText};
        popup.height = 90;
        popupText.window.top = 40, popupText.window.height = 35;
        popupText.bottomAfterSizing = 123;
        popupPicture.image = &popupMask;
        makePanel = [this] { return MakePanel(); };

        benefits = &AddRecord(0x534cb40b, "benefits", kBenefitGroup);
        watched.push_back(&benefits->constants);
        benefits->values = {{0, 77}, {1, 1}, {2, 2}, {3, 3}, {4, 6}};
        for (uint16_t entry = 0; entry < 5; ++entry) Text_(kBenefitGroup, 0x94, entry, "dialog text " + N(entry));
        for (uint16_t entry = 1; entry < 9; ++entry)
            Text_(kBenefitGroup, 0x93, entry, "title " + N(entry) + "|what it does " + N(entry) + "|more");

        // Benefit 1 has no picture; the others are too small, the right size, too wide, too high and too low.
        const uint32_t sizes[][2] = {{0, 0}, {0, 0}, {16, 32}, {32, 32}, {64, 32}, {32, 64}, {32, 16}, {8, 8}};
        static std::vector<Obj *> pictures;
        difftest::NotCounted quiet;
        pictures.assign(std::size(sizes), nullptr);
        for (size_t i = 0; i < std::size(sizes); ++i)
            if (sizes[i][0]) pictures[i] = &Make<Buffer>("picture" + N(static_cast<int32_t>(i)), sizes[i][0], sizes[i][1]);
        picture = [](uint32_t index) { return index < pictures.size() ? pictures[index] : nullptr; };

        AddNeighbor(21, 121, "Al", "Dee");
        AddNeighbor(22, 122, "Bo", "Dee");
        AddNeighbor(24, 124, "Cy", "Ash");
        inventory = &items;
        AddToken(0x11112222, {9, 1, 1, 24});
        AddToken(0x334f2151, {9, 1, 1});         // too short
        AddToken(0x334f2151, {8, 1, 1, 24});     // another kind
        AddToken(0x334f2151, {9, 1, 3, 21, 22, 23}); // 23 is no neighbour
        AddToken(0x334f2151, {9, 3, 1, 24});     // a second one waits
    }
    void AddToken(uint32_t guid, std::initializer_list<int16_t> properties)
    {
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->SetGuid(guid);
        for (int16_t property : properties) token->AddProperty(property);
        items.AddToken(token);
    }
    // Only this token.
    void UseToken(std::initializer_list<int16_t> properties)
    {
        items.ClearTokens(false);
        AddToken(0x334f2151, properties);
    }
    Win *MakePanel()
    {
        difftest::NotCounted quiet;
        const std::string name = "panel" + N(++panels);
        Win &panel = Make<Win>(name, 0x99u);
        panel.width = 80 + panels;
        panel.height = 60 + panels;
        Button &button = Make<Button>(name + ".button", 0xaa03u);
        Bitmap &icon = Make<Bitmap>(name + ".icon", 0xaa0cu), &mask = Make<Bitmap>(name + ".mask", 0xaa0au);
        icon.window.width = icon.window.height = 32;
        mask.image = &panelMask;
        Win &disabled = Make<Win>(name + ".disabled", 0xaa0bu), &chosen = Make<Win>(name + ".chosen", 0xaa10u);
        panel.children = {&button, &icon, &mask, &disabled, &chosen};
        for (const Control *control : std::initializer_list<const Control *>{&button, &icon, &mask}) WatchWindow(control->window);
        return &panel;
    }
};

const VacationBenefitRow *RowOf(const ListBox::Row &row) { return reinterpret_cast<const VacationBenefitRow *>(row.data); }

void LogBenefits(Benefits *dialog, BenefitsWorld &world, bool points = true)
{
    Log("state " + N(static_cast<int32_t>(dialog->mState)) + (dialog->mShowing ? ", showing" : "") + ", id " +
        N(dialog->mNeighborId) + (points ? ", points " + N(dialog->mPoints) : "") + ", target " +
        NameOf(U(dialog->mTarget)) + ", stack " + NameOf(U(dialog->mStackObject)) + ", object " +
        NameOf(U(dialog->mBenefitObject.Get())));
    LogStyle(dialog->mColors, dialog->mRowHeight);
    for (const ListBox::Row &row : world.travelers.rows) {
        const VacationBenefitRow *const traveler = RowOf(row);
        std::string line = "traveler " + N(traveler->mNeighborId) + "/" + N(static_cast<int32_t>(traveler->mPersonDataId)) +
                           " '" + traveler->mName.mString + "' '" + traveler->mUnusedTexts[0].mString + "' '" +
                           traveler->mUnusedTexts[1].mString + "' ";
        for (int16_t benefit : traveler->mBenefits) line += N(benefit);
        Log(line + (dialog->mSelectedBenefits == traveler->mBenefits ? ", selected" : ""));
    }
}

void OpenBenefits(Subject<Benefits> &dialog, BenefitsWorld &world)
{
    dialog->mTarget = world.target.As<ifaces::cTSObject>();
    dialog->mStackObject = world.stackObject.As<ifaces::cTSObject>();
    Log("loaded " + N(dialog.Call<bool>(28)));
}
void CloseBenefits(Subject<Benefits> &dialog, BenefitsWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(dialog.Call<bool>(7, &world.dialog, &message)));
}
bool Command(Subject<Benefits> &dialog, BenefitsWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
    return handled;
}
void Select(Subject<Benefits> &dialog, BenefitsWorld &world, int32_t row)
{
    world.travelers.selected = row;
    Command(dialog, world, Benefits::kCommandListSelection, 0x5000);
}
// The button of benefit 1 to 6 as the player turns it on or off.
void Toggle(Subject<Benefits> &dialog, BenefitsWorld &world, uint32_t benefit, bool on)
{
    if (Obj *const button = world.dialog.Find(0x10000000 | benefit, true)) static_cast<Button *>(button)->isOn = on;
    Command(dialog, world, Benefits::kCommandButtonClick, 0x10000000 | benefit);
}

template <class Scenario>
void CompareBenefits(difftest::Context &ctx, const std::string &what, const std::string &expected,
                     const std::function<void(BenefitsWorld &)> &tweak, Scenario scenario)
{
    Compare<Benefits, BenefitsWorld>(ctx, what, expected, tweak, scenario);
}
const std::function<void(BenefitsWorld &)> kPlain = [](BenefitsWorld &) {};

} // namespace

DIFF_TEST(TSWinProcVacationBenefitsDialog_Lifetime, 0x70c862) // and 0x70c9a6, 0x70cb95, 0x70d2ea, 0x70dd55, 0x70cc49
{
    Stands stands;
    CheckCreate(ctx, 0x70d2ea, &Benefits::Create, 0x10,
                {cITSObjectDialog::kIID, cITSWinProcVacationBenefitsDialog::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Benefits>(ctx, "VacationBenefits");
    CheckLifetime<Benefits>(
        ctx, "VacationBenefits",
        [](Benefits &dialog, World &world) {
            Fill(world, dialog.mWindow, "window");
            Fill(world, dialog.mAcceptBtn, "accept");
            Fill(world, dialog.mFont, "font");
            Fill(world, dialog.mScrollbarContainer, "container");
            Fill(world, dialog.mScrollbarArrows, "arrows");
            Fill(world, dialog.mScrollbarThumb, "thumb");
            Fill(world, dialog.mBenefitObject, "benefitObject");
            Fill(world, dialog.mPopup, "popup");
            Fill(world, dialog.mList, "list");
            Fill(world, dialog.mPointsText, "points");
            Fill(world, dialog.mApplyToAllBtn, "applyToAll");
            dialog.mUnusedRows.resize(3);
            for (VacationBenefitRow &row : dialog.mUnusedRows) row.mName.mString = kLongText;
        },
        [](const Benefits &dialog) {
            Log("state " + N(static_cast<int32_t>(dialog.mState)) + N(dialog.mShowing) + " id " + N(dialog.mNeighborId) +
                " window " + N(static_cast<bool>(dialog.mWindow)) + " selected " + X(U(dialog.mSelectedBenefits)) +
                " rows " + N(static_cast<int32_t>(dialog.mUnusedRows.size())));
            for (uint32_t color : dialog.mColors.mText) Log("colour " + X(color));
            Log("selected row " + X(dialog.mColors.mSelectedRow));
        });

    // The rows of the list, which live on their own.
    for (int way = 0; way < 4; ++way) {
        difftest::AllocationCounter counter;
        alignas(4) uint8_t memory[sizeof(VacationBenefitRow)] = {};
        auto &row = *reinterpret_cast<VacationBenefitRow *>(memory);
        if (way & 1) {
            ::new (static_cast<void *>(memory)) VacationBenefitRow;
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(0x70c984)(memory);
        }
        ++ctx.cases;
        int32_t sum = row.mNeighborId + static_cast<int32_t>(row.mPersonDataId);
        for (int16_t benefit : row.mBenefits) sum += benefit;
        if (sum != 0 || !row.mName.IsEmpty() || !row.mUnusedTexts[0].IsEmpty() || !row.mUnusedTexts[1].IsEmpty())
            ctx.Fail("row: not empty (way %d)", way);
        row.mName.mString = row.mUnusedTexts[0].mString = row.mUnusedTexts[1].mString = kLongText;
        if (way & 2) {
            row.~VacationBenefitRow();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(0x70cb6a)(memory);
        }
        if (counter.Blocks() != 0) ctx.Fail("row: blocks left (way %d)", way);
    }
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_AttachAndDetach, 0x70e729) // and 0x70eac9, 0x70d577, 0x70cc55, 0x70d330, 0x70d03a
{
    Stands stands;
    const Variant<BenefitsWorld> variants[] = {
        {"as it is", kPlain},
        {"no property host", [](BenefitsWorld &w) { w.haveProperties = false; }},
        {"no list font", [](BenefitsWorld &w) { w.missingFonts[0x5005] = true; }},
        {"no parent", [](BenefitsWorld &w) { w.dialog.parent = nullptr; }},
        {"no panel host", [](BenefitsWorld &w) {
             auto &children = w.dialog.children;
             children.erase(std::remove(children.begin(), children.end(), &w.panelHost), children.end());
         }},
        {"no accept button", [](BenefitsWorld &w) { w.dialog.children.erase(w.dialog.children.begin()); }},
        {"no portrait", [](BenefitsWorld &w) { w.portraitWidth = 0; }},
        {"no icons in the panels", [](BenefitsWorld &w) {
             w.makePanel = [&w] {
                 Win *const panel = w.MakePanel();
                 panel->children.erase(panel->children.begin() + 1);
                 return panel;
             };
         }},
        {"no masks in the panels", [](BenefitsWorld &w) {
             w.makePanel = [&w] {
                 Win *const panel = w.MakePanel();
                 panel->children.erase(panel->children.begin() + 2);
                 return panel;
             };
         }},
        {"only marks in the panels", [](BenefitsWorld &w) {
             w.makePanel = [&w] {
                 Win *const panel = w.MakePanel();
                 panel->children.erase(panel->children.begin(), panel->children.begin() + 3);
                 return panel;
             };
         }},
        {"masks higher than the icons", [](BenefitsWorld &w) { w.panelMask.height = 40; }},
    };
    for (const auto &variant : variants) {
        CompareBenefits(ctx, std::string("attach: ") + variant.name, "LoadProperties(dialog,0xcccc)", variant.tweak,
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            OpenBenefits(dialog, world);
                            LogBenefits(dialog.get(), world, world.haveProperties);
                            gLogReleases = true;
                            CloseBenefits(dialog, world);
                            gLogReleases = false;
                            Log("list " + N(static_cast<bool>(dialog->mList)) + ", points " +
                                N(static_cast<bool>(dialog->mPointsText)));
                        });
    }
    CompareBenefits(ctx, "attach: null window", "attached 0", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        WindowMessage message{};
        Log("attached " + N(dialog.Call<bool>(6, static_cast<void *>(nullptr), &message)));
        dialog.Call<void>(29); // no window: no list, no panels
        dialog.Call<void>(33);
        CloseBenefits(dialog, world);
    });
    CompareBenefits(ctx, "load: no script", "loaded 0", [](BenefitsWorld &w) { w.scriptsLoad = false; }, OpenBenefits);
    CompareBenefits(ctx, "load: a script that failed halfway", "loaded 0", [](BenefitsWorld &w) { w.scriptsReport = false; },
                    OpenBenefits);
    CompareBenefits(ctx, "load: twice", "loaded 1", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        OpenBenefits(dialog, world);
        OpenBenefits(dialog, world);
        CloseBenefits(dialog, world);
    });
    CompareBenefits(ctx, "panels: no script", "panels.DestroyChildren", kPlain,
                    [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                        dialog->mWindow = world.dialog.As<ifaces::cIGZWin>();
                        world.scriptsLoad = false;
                        dialog.Call<void>(33);
                    });
    CompareBenefits(ctx, "lists: none there", "without a list", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        dialog->mRowHeight = 20;
        void *out = nullptr;
        Log("no window " + N(dialog.Call<bool>(30, 0x5000u, kIidList, &out)));
        dialog->mWindow = world.dialog.As<ifaces::cIGZWin>();
        const bool found = dialog.Call<bool>(30, 0x5000u, kIidWin, &out);
        Log("asked for a window " + N(found) + NameOf(U(out)));
        CallSlot<uint32_t>(out, 2);
        world.dialog.children.clear();
        dialog.Call<void>(29);
        Log("without a list " + N(static_cast<bool>(dialog->mList)));
        Log("all spent " + N(dialog.Call<bool>(41)) + ", applied " + N(dialog.Call<bool>(27)));
        dialog.Call<void>(31);
        dialog.Call<void>(38); // no panels, no points text
    });
    CompareBenefits(ctx, "messages", "focus 1", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        OpenBenefits(dialog, world);
        WindowMessage focus = Message(WindowMessage::kFocusGained);
        Log("focus " + N(dialog.Call<bool>(3, &world.dialog, &focus)));
        WindowMessage key = Message(WindowMessage::kKeyDown, 0x1b);
        Log("key " + N(dialog.Call<bool>(3, &world.dialog, &key)));
        CloseBenefits(dialog, world);
    });
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_ListTravelers, 0x70da08) // and 0x70e40a
{
    Stands stands;
    const Variant<BenefitsWorld> variants[] = {
        {"one traveler", [](BenefitsWorld &w) { w.UseToken({9, 2, 1, 22}); }},
        {"two travelers", [](BenefitsWorld &w) { w.UseToken({9, 0, 2, 24, 21, 5}); }},
        {"no points for the level", [](BenefitsWorld &w) { w.UseToken({9, 8, 1, 21}); }},
        {"no definition", [](BenefitsWorld &w) {
             w.records.clear();
             w.dialog.children.erase(w.dialog.children.begin()); // without it, nothing to say on the accept button
         }},
        {"no apply-to-all button", [](BenefitsWorld &w) {
             w.UseToken({9, 2, 1, 22});
             w.dialog.children.erase(w.dialog.children.begin() + 1);
         }},
        {"a high id", [](BenefitsWorld &w) {
             w.UseToken({9, 1, 1, -7});
             w.AddNeighbor(-7, 407, "Hi", "Low");
         }},
    };
    for (const auto &variant : variants) {
        CompareBenefits(ctx, std::string("travelers: ") + variant.name, "traveler ", variant.tweak,
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            dialog->mPoints = 0;
                            OpenBenefits(dialog, world);
                            LogBenefits(dialog.get(), world);
                            CloseBenefits(dialog, world);
                        });
    }
    // Cases that list nobody: on a list with a row already in it, for the selection afterwards.
    const Variant<BenefitsWorld> nobody[] = {
        {"no person", [](BenefitsWorld &w) { w.stackObject.faces.clear(); }},
        {"no globals", [](BenefitsWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no neighbourhood", [](BenefitsWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no inventory", [](BenefitsWorld &w) { w.inventory = nullptr; }},
        {"no neighbours", [](BenefitsWorld &w) { w.neighborsObj = nullptr; }},
        {"no tokens", [](BenefitsWorld &w) { w.items.ClearTokens(false); }},
        {"a token for nobody", [](BenefitsWorld &w) { w.UseToken({9, 2, 0, 0}); }},
    };
    for (const auto &variant : nobody) {
        CompareBenefits(ctx, std::string("travelers: ") + variant.name, "traveler 5", variant.tweak,
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            dialog->mWindow = world.dialog.As<ifaces::cIGZWin>();
                            dialog->mRowHeight = 20;
                            dialog.Call<void>(29);
                            VacationBenefitRow row;
                            row.mNeighborId = 5;
                            row.mPersonDataId = 105;
                            row.mBenefits[2] = 1;
                            {
                                difftest::NotCounted quiet;
                                world.travelers.rows.push_back({0, U(&row)});
                            }
                            dialog.Call<void>(31); // no stack object
                            dialog->mStackObject = world.stackObject.As<ifaces::cTSObject>();
                            for (int32_t selected : {-1, 0}) {
                                world.travelers.selected = selected;
                                dialog.Call<void>(31);
                                LogBenefits(dialog.get(), world, false);
                            }
                            dialog->mBenefitObject = nullptr;
                        });
    }
    CompareBenefits(ctx, "selection", "traveler 22", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        OpenBenefits(dialog, world);
        for (int32_t row : {1, 2, -1, 0}) {
            world.travelers.selected = row;
            dialog.Call<void>(32);
            LogBenefits(dialog.get(), world);
        }
        dialog->mWindow = nullptr;
        world.travelers.selected = 2;
        dialog.Call<void>(32); // no window: nothing
        LogBenefits(dialog.get(), world);
        CloseBenefits(dialog, world);
    });
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_Choosing, 0x70ea66) // and 0x70ea03, 0x70ddb9, 0x70d643, 0x70ccb3, 0x70e623,
                                                             // 0x70dee3, 0x70df23, 0x70cbe1
{
    Stands stands;
    for (int16_t level : {int16_t(0), int16_t(1), int16_t(3)}) {
        CompareBenefits(ctx, "choosing at level " + N(level), "command 0x287259f6 0x10000001: 1",
                        [level](BenefitsWorld &w) { w.UseToken({9, level, 2, 21, 22}); },
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            OpenBenefits(dialog, world);
                            const auto answers = [&] {
                                std::string line = "chosen and choosable:";
                                for (uint32_t benefit = 1; benefit <= 6; ++benefit)
                                    line += " " + N(dialog.Call<bool>(40, benefit)) + N(dialog.Call<bool>(39, benefit));
                                Log(line + ", all spent " + N(dialog.Call<bool>(41)));
                                LogBenefits(dialog.get(), world);
                            };
                            answers();
                            Select(dialog, world, 0);
                            for (uint32_t benefit : {1u, 4u, 6u, 2u, 3u, 5u}) {
                                Toggle(dialog, world, benefit, true);
                                answers();
                            }
                            Toggle(dialog, world, 4, false);
                            answers();
                            Select(dialog, world, 1);
                            answers();
                            Toggle(dialog, world, 5, true);
                            Command(dialog, world, Benefits::kCommandButtonClick, 0x2000);
                            answers();
                            Select(dialog, world, 0);
                            Command(dialog, world, Benefits::kCommandButtonClick, 0x2000);
                            answers();
                            CloseBenefits(dialog, world);
                        });
    }
    CompareBenefits(ctx, "other commands", "unhandled 0", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        Command(dialog, world, Benefits::kCommandListSelection, 0x5000); // no list yet
        Log("unselected " + N(dialog.Call<bool>(35, 1u, Junk(true))) + N(dialog.Call<bool>(40, 1u)));
        dialog->mPoints = 1;
        Log("choosable " + N(dialog.Call<bool>(39, 1u)));
        dialog->mPoints = 0;
        Log("choosable " + N(dialog.Call<bool>(39, 1u)));
        OpenBenefits(dialog, world);
        Log("unhandled " + N(Command(dialog, world, 7, 0x5000)));
        Command(dialog, world, Benefits::kCommandListSelection, 0x5001);
        Select(dialog, world, -1);
        Command(dialog, world, Benefits::kCommandButtonClick, 0x3000);
        WindowMessage click = Message(WindowMessage::kCommand, Benefits::kCommandButtonClick, 0x2000);
        Log("no window " + N(dialog.Call<bool>(13, static_cast<void *>(nullptr), &click)));
        // Without an accept button or points text.
        dialog->mAcceptBtn = nullptr;
        Select(dialog, world, 1);
        Log("set " + N(dialog.Call<bool>(35, 2u, Junk(true))) + N(dialog.Call<bool>(35, 3u, Junk(false))));
        LogBenefits(dialog.get(), world);
        CloseBenefits(dialog, world);
    });
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_Accept, 0x70d733) // and 0x6f274e
{
    Stands stands;
    struct Case {
        const char *name;
        uint8_t benefits[3]; // a bit for each benefit, by traveler
        int16_t bigfoot, child; // the neighbour that is one
        uint32_t answer;
    };
    const Case cases[] = {
        {"nothing chosen", {0, 0, 0}, 21, 22, 0},
        {"no warning", {0x07, 0x20, 0x00}, 21, 22, 0},
        {"bigfoot, go on", {0x08, 0x21, 0x02}, 21, 0, 1},
        {"bigfoot, go back", {0x08, 0x21, 0x02}, 21, 0, 2},
        {"bigfoot may", {0x10, 0x01, 0x02}, 21, 0, 2},
        {"child, fourth", {0x01, 0x08, 0x02}, 0, 22, 1},
        {"child, fifth", {0x01, 0x10, 0x00}, 0, 22, 1},
        {"child, both", {0x01, 0x18, 0x00}, 0, 22, 2},
        {"child, neither", {0x18, 0x27, 0x18}, 0, 22, 2},
        {"all of it", {0x3f, 0x3f, 0x3f}, 0, 0, 3},
        {"answer 0", {0x3f, 0x3f, 0x3f}, 21, 0, 0},
        {"answer 4", {0x3f, 0x3f, 0x3f}, 21, 0, 4},
    };
    for (const Case &c : cases) {
        CompareBenefits(ctx, std::string("accept: ") + c.name, "accepted",
                        [&c](BenefitsWorld &w) {
                            w.dialogAnswer = c.answer;
                            w.controller.script = [&c](const std::string &script, int16_t neighbor) {
                                if (script == "CT - Am I Bigfoot?") return neighbor == c.bigfoot;
                                return script == "CT - Am I Child?" && neighbor == c.child;
                            };
                        },
                        [&c](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            OpenBenefits(dialog, world);
                            for (size_t i = 0; i < 3; ++i) {
                                auto *const row = const_cast<VacationBenefitRow *>(RowOf(world.travelers.rows[i]));
                                for (int benefit = 0; benefit < 6; ++benefit)
                                    row->mBenefits[benefit] = (c.benefits[i] >> benefit) & 1;
                            }
                            world.duringInput = [&dialog] { Log("state " + N(static_cast<int32_t>(dialog->mState))); };
                            Log("accepted " + N(Command(dialog, world, Benefits::kCommandButtonClick, 0xaaaa)) + ", state " +
                                N(static_cast<int32_t>(dialog->mState)));
                            CloseBenefits(dialog, world);
                        });
    }
    CompareBenefits(ctx, "accept: no window, no list", "accepted 01", kPlain,
                    [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                        const bool unattached = dialog.Call<bool>(26);
                        dialog->mWindow = world.dialog.As<ifaces::cIGZWin>();
                        Log("accepted " + N(unattached) + N(dialog.Call<bool>(26)));
                    });

    // The controller: the first object with attribute 0x2a at 1.
    using Finder = ifaces::cTSObject *(__cdecl *)();
    const Finder original = ctx.Original<Finder>(0x6f274e);
    for (int variant = 0; variant < 5; ++variant) {
        World world(ctx);
        if (variant == 1) world.lotObjects.clear();
        if (variant == 2) world.controller.attribute2a = 2;
        if (variant == 3) world.other.attribute2a = 1;
        if (variant == 4) world.lotObjects = {nullptr, nullptr};
        ifaces::cTSObject *const a = original(), *const b = FindControllerObject();
        const std::string expected[] = {"controller", "null", "null", "other", "null"};
        ++ctx.cases;
        if (a != b || NameOf(U(a)) != expected[variant])
            ctx.Fail("controller %d: %s, ours %s", variant, NameOf(U(a)).c_str(), NameOf(U(b)).c_str());
    }
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_FilterMessage, 0x70d148) // and 0x70d542, 0x70d496
{
    Stands stands;
    CompareBenefits(ctx, "pointer over the benefits", "popupPicture.SetImage", kPlain,
                    [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                        OpenBenefits(dialog, world);
                        const auto send = [&](uint32_t id, void *window) {
                            WindowMessage message = Message(id);
                            Log("message " + X(id) + ": " + N(dialog.CallFace<bool>(0xc, 3, window, &message)));
                            Log("popup " + N(static_cast<bool>(dialog->mPopup)));
                        };
                        send(WindowMessage::kMouseMove, nullptr);
                        send(WindowMessage::kMouseEnter, nullptr);
                        send(WindowMessage::kMouseEnter, &world.dialog); // no button
                        send(WindowMessage::kMouseExit, &world.dialog);
                        for (uint32_t benefit = 1; benefit <= 6; ++benefit) {
                            Win &button = *world.dialog.Find(0x10000000 | benefit, true)->win;
                            button.screen[0] += static_cast<int32_t>(benefit);
                            send(WindowMessage::kMouseEnter, &button);
                            Popup *const popup = dialog->mPopup.Get();
                            Log("'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " +
                                NameOf(U(popup->mImage.Get())) + " " + N(popup->mUseAvoidRect) + X(popup->mAlignFlags) +
                                " " + N(popup->mAvoidRect.left) + "," + N(popup->mAvoidRect.top) + "," +
                                N(popup->mAvoidRect.right) + "," + N(popup->mAvoidRect.bottom));
                            send(WindowMessage::kMouseExit, &button);
                        }
                        CloseBenefits(dialog, world);
                        CallSlot<uint32_t>(&world.popup, 5);
                    });
    CompareBenefits(ctx, "leaving first", "popup 1", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        OpenBenefits(dialog, world);
        WindowMessage message = Message(WindowMessage::kMouseExit);
        Win &button = *world.dialog.Find(0x10000003, true)->win;
        Log("left " + N(dialog.CallFace<bool>(0xc, 3, &button, &message)) + ", popup " +
            N(static_cast<bool>(dialog->mPopup)));
        Log("popup " + N(static_cast<bool>(dialog->mPopup)));
        CloseBenefits(dialog, world);
        CallSlot<uint32_t>(&world.popup, 5);
    });
    // The texts and pictures by themselves.
    CompareBenefits(ctx, "texts", "'title 3' 'what it does 3'",
                    [](BenefitsWorld &w) {
                        w.Text_(kBenefitGroup, 0x93, 5, "no description");
                        w.Text_(kBenefitGroup, 0x93, 6, "");
                        w.Text_(kBenefitGroup, 0x93, 7, "|only a description");
                    },
                    [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                        dialog->mBenefitObject = world.benefits->As<cITSObjectSelector>();
                        for (uint32_t entry : {3u, 5u, 6u, 7u, 0x10003u}) {
                            cRZString title("old"), description("old");
                            Log("texts " + N(dialog.Call<bool>(37, entry, &title, &description)));
                            Log("'" + title.mString + "' '" + description.mString + "'");
                        }
                        for (uint32_t benefit : {1u, 3u, 99u}) {
                            void *image = reinterpret_cast<void *>(0x5a5a5a5a);
                            const bool found = dialog.Call<bool>(36, benefit, kIidBuffer, &image);
                            Log("picture " + N(found) + NameOf(U(image)));
                            if (image) CallSlot<uint32_t>(image, 2);
                        }
                    });
}

DIFF_TEST(TSWinProcVacationBenefitsDialog_BindAndShow, 0x70e2c8) // and 0x70e274, 0x70df41, 0x70cbd9, 0x70d43c
{
    Stands stands;
    const Variant<BenefitsWorld> variants[] = {
        {"as it is", kPlain},
        {"no toolbar", [](BenefitsWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"no main window", [](BenefitsWorld &w) { w.mainWindow = nullptr; }},
        {"no window manager", [](BenefitsWorld &w) { w.winMgrService = nullptr; }},
        {"no script", [](BenefitsWorld &w) { w.scriptsLoad = false; }},
        {"odd sizes", [](BenefitsWorld &w) { w.dialog.width = 1100, w.dialog.height = 772; }},
    };
    for (const auto &variant : variants) {
        CompareBenefits(ctx, std::string("show: ") + variant.name, "shown", variant.tweak,
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            dialog.CallFace<void>(8, 5, &world.target);
                            dialog.CallFace<void>(8, 6, &world.frame, 0u);
                            world.modal = [&dialog, &world] {
                                Log("modal, state " + N(static_cast<int32_t>(dialog->mState)) + N(dialog->mShowing));
                                Command(dialog, world, Benefits::kCommandButtonClick, 0xaaaa);
                            };
                            Log("shown " + N(dialog.CallFace<bool>(8, 8)));
                            Log("state " + N(static_cast<int32_t>(dialog->mState)) + N(dialog->mShowing) +
                                N(static_cast<bool>(dialog->mWindow)));
                            if (dialog->mWindow) CloseBenefits(dialog, world);
                        });
    }
    CompareBenefits(ctx, "show: already", "shown 0", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &world) {
        OpenBenefits(dialog, world);
        dialog->mShowing = true;
        Log("shown " + N(dialog.CallFace<bool>(8, 8)) + N(dialog->mShowing));
        CloseBenefits(dialog, world);
    });

    const Variant<BenefitsWorld> bindings[] = {
        {"as it is", kPlain},
        {"no globals", [](BenefitsWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no objects", [](BenefitsWorld &w) { w.objectsObj = nullptr; }},
    };
    for (const auto &variant : bindings) {
        CompareBenefits(ctx, std::string("bind: ") + variant.name, "bound", variant.tweak,
                        [](Subject<Benefits> &dialog, BenefitsWorld &world) {
                            const auto bind = [&](void *object) {
                                dialog->mState = 3;
                                dialog.CallFace<void>(8, 6, object, 0u);
                                Log("bound " + NameOf(U(dialog->mStackObject)) + " " + N(dialog->mNeighborId) + ", state " +
                                    N(static_cast<int32_t>(dialog.CallFace<uint32_t>(8, 7))));
                            };
                            bind(&world.frame); // no target yet
                            dialog->mState = 3;
                            dialog.CallFace<void>(8, 5, &world.target);
                            Log("target " + NameOf(dialog.CallFace<uint32_t>(8, 12)) + ", state " +
                                N(static_cast<int32_t>(dialog->mState)));
                            bind(nullptr);
                            bind(&world.frame);
                        });
    }
    CompareBenefits(ctx, "faces", "name ''", kPlain, [](Subject<Benefits> &dialog, BenefitsWorld &) {
        cRZString *const name = dialog.CallFace<cRZString *>(8, 11);
        Log("name '" + name->mString + "' " + N(name == dialog.CallFace<cRZString *>(8, 11)));
        for (unsigned slot : {9u, 10u}) {
            dialog->mState = 1;
            dialog.CallFace<void>(8, slot);
            Log("state " + N(static_cast<int32_t>(dialog->mState)));
        }
        dialog.CallFace<void>(8, 3, 1u);
        dialog.CallFace<void>(8, 4, 1u);
        Log("object dialog at +" + N(static_cast<int32_t>(U(dialog.CallFace<void *>(0x10, 3)) - U(dialog.get()))));
        for (uint32_t offset : {0u, 8u, 0xcu, 0x10u}) {
            void *out = nullptr;
            const bool known = dialog.CallFace<bool>(offset, 0, cITSObjectDialog::kIID, &out);
            const uint32_t references = dialog.CallFace<uint32_t>(offset, 1);
            Log("asked " + N(known) + " +" + N(static_cast<int32_t>(U(out) - U(dialog.get()))) + ", references " +
                N(static_cast<int32_t>(references)));
        }
    });
}

DIFF_TEST(TSWinProcVacationBenefitsPopup_LifetimeAndContent, 0x70df4f) // and 0x70c92e, 0x70cae5, 0x70cbb7
{
    Stands stands;
    CheckDeleting<Popup>(ctx, "VacationBenefitsPopup");
    CheckLifetime<Popup>(
        ctx, "VacationBenefitsPopup",
        [](Popup &popup, World &world) {
            Fill(world, popup.mImage, "image");
            Fill(world, popup.mMask, "mask");
            popup.mTitle.mString = popup.mDescription.mString = kLongText;
        },
        [](const Popup &popup) {
            Log("image " + N(static_cast<bool>(popup.mImage)) + ", mask " + N(static_cast<bool>(popup.mMask)) + " '" +
                popup.mTitle.mString + "' '" + popup.mDescription.mString + "'");
        });

    const struct {
        const char *name;
        uint32_t width, height;
        std::function<void(BenefitsWorld &)> tweak;
    } cases[] = {
        {"right size", 40, 30, kPlain},
        {"too wide", 41, 30, kPlain},
        {"too high", 40, 31, kPlain},
        {"wide and low", 50, 20, kPlain},
        {"too narrow", 39, 30, kPlain},
        {"too low", 40, 29, kPlain},
        {"no picture", 0, 0, kPlain},
        {"nowhere for the picture", 40, 31, [](BenefitsWorld &w) { w.popup.children.erase(w.popup.children.begin()); }},
        {"no title", 40, 30, [](BenefitsWorld &w) { w.popup.children.erase(w.popup.children.begin() + 1); }},
        {"no description", 40, 30, [](BenefitsWorld &w) { w.popup.children.pop_back(); }},
    };
    for (const auto &c : cases) {
        Compare<Popup, BenefitsWorld>(
            ctx, std::string("popup: ") + c.name, "popup.SetHeight(", c.tweak,
            [&c](Subject<Popup> &popup, BenefitsWorld &world) {
                Log("script " + X(popup.Call<uint32_t>(25)));
                Log("loaded " + N(popup.CallFace<bool>(8, 3)));
                Obj *const image = c.width ? &world.Make<Buffer>("shown", c.width, c.height) : nullptr;
                const cRZString title("The title"), description("The description");
                for (int time = 0; time < 2; ++time) { // the second time, the mask is known
                    popup.Call<void>(30, image, &title, &description);
                    Log("'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " +
                        NameOf(U(popup->mImage.Get())) + " " + NameOf(U(popup->mMask.Get())));
                }
                gLogReleases = true;
                WindowMessage message{};
                Log("detached " + N(popup.Call<bool>(7, &world.popup, &message)));
                gLogReleases = false;
                popup.Call<void>(30, image, &title, &description); // no window: kept for later
                Log(NameOf(U(popup->mImage.Get())) + " " + NameOf(U(popup->mMask.Get())));
            });
    }
}

// ---- the helpers -----------------------------------------------------------------------------------------------------

DIFF_TEST(UIText_JoinFullName, 0x743aef)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::CodePatch gameAtexit(0x824cbe, shape::CodeOf(&NoAtexit));
    using Fn = const cRZString *(__cdecl *)(const cRZString *, const cRZString *);
    const Fn original = ctx.Original<Fn>(0x743aef);
    const char *const names[][2] = {{"Al", "Dee"}, {"Al", ""}, {"", "Dee"}, {"", ""}, {"A first name of some length", "Dee"},
                                    {"Bo", "A last name of some length"}, {"Cy", "Ash"}};
    for (int service = 0; service < 3; ++service) {
        World world(ctx);
        if (service == 1) world.languages.On<38, 1>([](const uint32_t *) { return 0u; });
        if (service == 2) world.cells.Set(0x10f51c8, nullptr);
        for (const auto &name : names) {
            const cRZString first(name[0]), last(name[1]);
            const cRZString *const a = original(&first, &last), *const b = ui_text::JoinFullName(&first, &last);
            ++ctx.cases;
            if (a->mString != b->mString)
                ctx.Fail("'%s' '%s' (%d): '%s', ours '%s'", name[0], name[1], service, a->ToChar(), b->ToChar());
            if (service == 0 && a->mString != std::string(name[1]) + "," + name[0]) ctx.Fail("the language was not asked");
            if (b != ui_text::JoinFullName(&first, &last)) ctx.Fail("another string the second time");
        }
    }
}

namespace {

using DayTextFn = bool(__cdecl *)(uint8_t, cIGZString *);

void CompareDayTexts(difftest::Context &ctx, DayTextFn original, DayTextFn ours)
{
    for (int day = 0; day < 256; day += day < 12 ? 1 : 61) {
        for (bool there : {true, false}) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                World world(ctx);
                world.dayNamesThere = there;
                cRZString name("old");
                const bool found = (side == 0 ? original : ours)(static_cast<uint8_t>(day), &name);
                Log("found " + N(found) + " '" + name.mString + "'");
                world.LogReferences();
                logs[side] = gLog;
            }
            SameLogs(ctx, "day " + N(day), logs[0], logs[1]);
        }
    }
}

} // namespace

DIFF_TEST(UIText_GetWeekdayName, 0x7431f3)
{
    CompareDayTexts(ctx, ctx.Original<DayTextFn>(0x7431f3), &ui_text::GetWeekdayName);
}

DIFF_TEST(UIText_GetWeekdayShortName, 0x7433ae)
{
    CompareDayTexts(ctx, ctx.Original<DayTextFn>(0x7433ae), &ui_text::GetWeekdayShortName);
}
