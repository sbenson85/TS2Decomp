// Differential tests for the pages of cTSWinProcLotInfoDialog (lane 261225zl): each run on lots and families of every kind,
// with controls that the script may lack. tests/ui_winproc_lot_info_dialog_fx.h has the scene and the narrowings.
//
// Preconditions (the original reads through these unchecked, at the address given): the selected family of a family's page
// (0x7b4718, 0x7b4232, 0x7b3dd8); the neighbourhood of a page that shows the lot's value (0x7b537c, 0x7b31a2); the persist
// system for a lot with an owner (0x7b301e).

#include "ui_winproc_lot_info_dialog_fx.h"

namespace lot_info_pages_test {

using namespace lotinfo;

template <auto Member> Entry Page(uint32_t rva) { return {rva, 0, -1, MemberAddress<Member>()}; }

const Entry kCommunityPage = Page<&Dialog::ShowCommunityPage>(0x7b2bec);
const Entry kApartmentsPage = Page<&Dialog::ShowApartmentsPage>(0x7b3297);
const Entry kOptionsPage = Page<&Dialog::ShowFamilyOptionsPage>(0x7b3bb8);
const Entry kStoryPage = Page<&Dialog::ShowFamilyStoryPage>(0x7b4096);
const Entry kFamilyPage = Page<&Dialog::ShowFamilyPage>(0x7b457b);
const Entry kEmptyPage = Page<&Dialog::ShowEmptyPage>(0x7b498e);
const Entry kHotelPage = Page<&Dialog::ShowHotelPage>(0x7b4f87);
const Entry kVacationHomePage = Page<&Dialog::ShowVacationHomePage>(0x7b5194);
const Entry kHidePages = Page<&Dialog::HidePages>(0x7b6572);

using Setup = std::function<LotThing &(InfoScene &, std::mt19937 &)>; // the lot, with its family in homes

void RunPage(difftest::Context &ctx, const char *what, const Entry &entry, uint32_t pageId, int cases, const Setup &setUp,
             std::initializer_list<const char *> words)
{
    InfoStands stands;
    const Wanted wanted(ctx, words);
    for (const uint32_t seed : fuzz::Seeds(cases)) {
        Both<InfoScene>(ctx, std::string(what) + ", seed " + N(int32_t(seed)), [&](InfoScene &s) {
            std::mt19937 rng(seed);
            FillSome(s, rng);
            MixWorld(s, rng);
            LotThing &lot = setUp(s, rng);
            const bool isLoaded = !OneIn(rng, 12), hasLot = !OneIn(rng, 12), hasPage = !OneIn(rng, 12);
            const bool wantsOutline = !OneIn(rng, 5);
            if (isLoaded) s.MakeLoaded();
            else s.Make();
            if (!hasPage) s.window.children.erase(pageId);
            const auto family = s.homes.find(uint32_t(lot.number));
            s.Hold(hasLot ? &lot : nullptr, family == s.homes.end() ? nullptr : family->second);
            s.d->mLotNumber = 0x1234; // Show's
            s.d->mFromBuilding = OneIn(rng, 3);
            s.d->mMode = rng() % 3;
            s.d->mFamilyId = 77;
            s.d->mShowsPrompt = OneIn(rng, 2);
            s.d->mShowsRelations = OneIn(rng, 2);
            for (const int again : {0, 1}) {
                cIGZWin *outline = s.oldParent.As<cIGZWin>();
                s.CallVoid(again == 0 ? "page" : "page again", entry, wantsOutline ? &outline : nullptr);
                Log("outline " + Tag(outline));
                s.Dump("shown");
            }
        });
    }
}

LotThing &FamilyLot(InfoScene &s, std::mt19937 &rng)
{
    LotThing &lot = s.AddLot(kLot, std::array{nhood_ui::kHomeLot, nhood_ui::kDormitory, nhood_ui::kGreekHouse}[rng() % 3]);
    MixLot(lot, rng);
    MixFamily(s.AddFamily(rng() % 100 + 1, kLot), rng);
    return lot;
}

DIFF_TEST(LotInfoDialog_FamilyPage, 0x7b457b)
{
    RunPage(ctx, "family", kFamilyPage, 0xb000, 60, &FamilyLot, {"SetImage(picture)", "SetCaption('$", "SetCaption('')"});
}
DIFF_TEST(LotInfoDialog_FamilyStoryPage, 0x7b4096) { RunPage(ctx, "story", kStoryPage, 0xa000, 80, &FamilyLot,
            {"SetImage(picture)", "SetText('prompt of edit0xa009", "SetText('prompt of edit0xa00b", "SetText('the story"}); }
DIFF_TEST(LotInfoDialog_FamilyOptionsPage, 0x7b3bb8) { RunPage(ctx, "options", kOptionsPage, 0xc000, 80, &FamilyLot,
            {"button0xc004 of 0xc000.SetOn", "button0xc005 of 0xc000.SetOn", "details0.SetFamily(family", "SetText('the story",
             "SetChildFlagNotify(window,0xc00b,0x1", "SetChildFlagNotify(window,0xc00b,0x0"}); }

DIFF_TEST(LotInfoDialog_EmptyPage, 0x7b498e)
{
    for (const uint32_t type : {nhood_ui::kHomeLot, nhood_ui::kDormitory, nhood_ui::kSecretSociety, nhood_ui::kApartmentBuilding}) {
        const uint32_t page = type == nhood_ui::kApartmentBuilding ? 0xc0000 : 0xd000;
        RunPage(ctx, ("empty " + N(int32_t(type))).c_str(), kEmptyPage, page, 40, [type](InfoScene &s, std::mt19937 &rng) -> LotThing & {
            LotThing &lot = s.AddLot(kLot, type);
            MixLot(lot, rng);
            lot.homes = int32_t(rng() % 5);
            s.hasNeighborhood = !OneIn(rng, 6);
            return lot;
        }, {"text 0x", "SetChildFlagNotify(window,0xd006,0x1", "SetText('what is said"});
    }
}

LotThing &AnyLot(InfoScene &s, std::mt19937 &rng)
{
    LotThing &lot = s.AddLot(kLot, std::array{nhood_ui::kCommunityLot, nhood_ui::kHobbyLot, nhood_ui::kHotel}[rng() % 3]);
    MixLot(lot, rng);
    s.businessFamily = OneIn(rng, 2) ? nullptr : &s.AddFamily(9, 77);
    s.hasFamilies = !OneIn(rng, 6);
    if (OneIn(rng, 6)) s.cells.Set(kCellToolbar, nullptr);
    return lot;
}
DIFF_TEST(LotInfoDialog_HotelPage, 0x7b4f87)
{
    RunPage(ctx, "hotel", kHotelPage, 0xb0000, 60, &AnyLot, {"0xe006,0x1,", "SetText('prompt", "SetText('what is said"});
}
DIFF_TEST(LotInfoDialog_VacationHomePage, 0x7b5194) { RunPage(ctx, "vacation home", kVacationHomePage, 0xa0000, 80, &AnyLot,
            {"0xa0006,0x1,", "home of a neighbour", "home of , on", "SetChildCaption(page0xa0000,0xa0009,'')"}); }
DIFF_TEST(LotInfoDialog_CommunityPage, 0x7b2bec)
{
    RunPage(ctx, "community", kCommunityPage, 0xe000, 60, &AnyLot,
            {"SetChildFlagNotify(page0xe000,0xe006,0x0", "SetChildFlagNotify(page0xe000,0xe006,0x1", "SetWindowEnabled(page0xe000,0xe006,0x0"});
    RunPage(ctx, "owned", kCommunityPage, 0xf000, 120, [](InfoScene &s, std::mt19937 &rng) -> LotThing & {
        LotThing &lot = AnyLot(s, rng);
        lot.owner = 12;
        return lot;
    }, {"owned by a neighbour", "rank text ", "n5 pairs", "n12 records", "0xf00a,'')"});
}

DIFF_TEST(LotInfoDialog_ApartmentsPage, 0x7b3297)
{
    RunPage(ctx, "apartments", kApartmentsPage, 0xd0000, 250, [](InfoScene &s, std::mt19937 &rng) -> LotThing & {
        const int homes = int(rng() % 5), tenants = homes == 0 ? 0 : int(rng() % uint32_t(homes + 1));
        LotThing &building = s.AddBuilding(tenants, homes);
        MixLot(building, rng);
        for (int i = 0; i < tenants; ++i) {
            const uint32_t number = kFirstApartmentLot + uint32_t(i);
            MixFamily(*s.homes[number], rng);
            // An apartment that is gone, one without a family, and one whose own list has others (the page asks the
            // apartment it selected for the next ones).
            if (OneIn(rng, 10)) s.lots.erase(number);
            else if (OneIn(rng, 8)) s.homes.erase(number);
            else if (OneIn(rng, 2)) s.lots[number]->tenants = building.tenants;
        }
        return building;
    }, {"RemoveConnectionByFirst", "SetColorRGB(0x0,0xffff0638)", "SetTextColor(", "SetColorRGB(0x2,0xffa0a0a0)", "details1.SetFamily(",
        "ElideText('text 0xdf/0x3", "0xd0322,0x0"});
}

DIFF_TEST(LotInfoDialog_HidePages, 0x7b6572)
{
    InfoStands stands;
    for (const bool loaded : {true, false}) {
        Both<InfoScene>(ctx, std::string("hidden, loaded ") + N(loaded), [loaded](InfoScene &s) {
            s.FillPages();
            if (loaded) s.MakeLoaded();
            else s.Make();
            s.CallVoid("hide", kHidePages);
        });
    }
}

} // namespace lot_info_pages_test
