// Differential tests for the popup that describes a lot of the lot catalog
// (docs/subsystems/ui-game/neighbourhood-dialogs.md, "The lot info dialog, ..."):
//   - cTSWinProcLotDescription (0xa0 bytes, vtables 0xddb488, +8 0xddb508, +0x90 0xddb560)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_lot_catalog_fx.h.
// cTSWinProcPopup::OnGenMessage5 (0x7496dc) has tests of its own and is stood in on both sides.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5dac93 cuts the picture to a missing shape as well (0x741d03 with a null mask, which does nothing), ours does not
//     ask: a mask that is not there is not logged.
#include "ui_winproc_lot_catalog_fx.h"
#include "vt_pairs.h"

using namespace lotfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLotDescription+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcLotDescription+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcLotDescription+144", Description::kOriginalFaceVTable, &Description::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kFace = 0x90;
constexpr uint32_t kShowSize = 0x5dabb8, kShowPicture = 0x5dac93;
constexpr uint32_t kPageShowers[] = {0x5d962c, 0x5d97dd, 0x5d9aec, 0x5d9bea}; // community, family, society, home

// An edit that may show scroll bars.
struct ScrolledEdit : TextEdit {
    bool vertical = false, horizontal = false;
    ScrolledEdit(const std::string &label, uint32_t id) : TextEdit(label, id)
    {
        Get<97>(vertical);
        Get<98>(horizontal);
    }
};

struct PopupWorld : LotWorld {
    Win popup{"popup", 0x66};
    Win familyPage{"family page", Description::kFamilyPage}, homePage{"home page", Description::kHomePage},
        communityPage{"community page", Description::kCommunityPage}, societyPage{"society page", Description::kSocietyPage};
    ScrolledEdit story{"story", Description::kFamilyStory}, about{"about", Description::kCommunityDescription};
    Bitmap homePicture{"home picture", Description::kHomePicture};
    Buffer shape{"shape", 5, 6};
    std::vector<Obj *> parts; // of the pages

    explicit PopupWorld(difftest::Context &ctx) : LotWorld(ctx)
    {
        AddWindow(popup);
        int32_t place = 200;
        for (Win *page : {&familyPage, &homePage, &communityPage, &societyPage}) {
            AddWindow(*page);
            popup.children.push_back(page);
            for (int32_t &edge : page->screen) edge = place += 40;
        }
        const auto text = [this](Win &page, uint32_t id) {
            Win &label = Make<Win>("text " + X(id), id);
            AddWindow(label);
            page.children.push_back(&label);
            parts.push_back(&label);
        };
        for (uint32_t id : {Description::kFamilyName, Description::kFamilyLotName, Description::kFamilyWorth,
                            Description::kFamilyLotSize})
            text(familyPage, id);
        for (uint32_t id : {Description::kHomeName, Description::kHomeValue, Description::kHomeSize}) text(homePage, id);
        for (uint32_t id : {Description::kCommunityName, Description::kCommunityValue, Description::kCommunitySize})
            text(communityPage, id);
        for (uint32_t id : {Description::kSocietyName, Description::kSocietySize}) text(societyPage, id);
        const auto put = [this](Win &page, Control &control) {
            Place(page, control);
            AddWindow(control.window);
            control.window.width = static_cast<int32_t>(control.window.id & 0xff) + 50;
            control.window.height = static_cast<int32_t>(control.window.id >> 12) + 30;
            parts.push_back(&control);
        };
        put(familyPage, story), put(communityPage, about), put(homePage, homePicture);
        put(familyPage, Make<Bitmap>("family picture", Description::kFamilyPicture));
        put(communityPage, Make<Bitmap>("community picture", Description::kCommunityPicture));
        put(societyPage, Make<Bitmap>("society picture", Description::kSocietyPicture));
        for (ScrolledEdit *edit : {&story, &about})
            for (int32_t &edge : edit->window.screen) edge = place += 30;
        homePicture.image = &shape;
        watched.push_back(&shape);
        CatFamily &smiths = AddFamily(5, 1);
        for (uint32_t type = 0; type <= 10; ++type) AddLot(0, type);
        AddLot(1, nhood_ui::kHomeLot, &smiths), AddLot(1, nhood_ui::kCommunityLot, &smiths);
        gLog.clear();
    }
    std::vector<Lot *> AllLots() const
    {
        std::vector<Lot *> all = lots[0];
        all.insert(all.end(), lots[1].begin(), lots[1].end());
        return all;
    }
    void DropPart(uint32_t id)
    {
        for (Win *page : {&familyPage, &homePage, &communityPage, &societyPage})
            std::erase_if(page->children, [id](Obj *child) { return child->win->id == id; });
        std::erase_if(popup.children, [id](Obj *child) { return child->win->id == id; });
    }
};
using PopupVariants = std::vector<Variant<PopupWorld>>;

bool __cdecl StandMaskIfAny(cIGZBuffer *mask, cIGZBuffer *target)
{
    return mask && StandMask(mask, target);
}
struct PopupStands : CatStands {
    shape::StandIn maskIfAny{0x741d03, &ui_image::ApplyAlphaMask, &StandMaskIfAny};
};

bool __fastcall StandPopupAttached(cTSWinProcPopup *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    Log("popup attached to " + NameOf(U(window)) + " by " + X(message->id));
    return message->id == 1;
}

const std::function<void(Description &, World &)> kFillDescription = [](Description &description, World &world) {
    Fill(world, description.mLot, "lot"), Fill(world, description.mMask, "mask");
};

void LogDescription(Description *description)
{
    const cTSWinProcPopup::Rect &r = description->mAvoidRect;
    Log(Names({description->mLot.Get(), description->mMask.Get()}) + ", avoids " + N(r.left) + "," + N(r.top) + "," +
        N(r.right) + "," + N(r.bottom) + ", " + N(description->mUseAvoidRect));
}
void GiveWindow(Description *description, PopupWorld &world)
{
    description->mWindow.mObject = &world.popup;
    ++world.popup.refs;
    description->mAvoidRect = {210, 290, 390, 600};
}

} // namespace

DIFF_TEST(TSWinProcLotDescription_Lifetime, 0x5d915d) // and 0x5d92e2, 0x5d94a4, 0x5da5ba, 0x5da15b
{
    PopupStands stands;
    CheckInterfaces<Description>(ctx, "description", {cITSWinProcLotDescription::kIid, 0x4c4bb9a2u});
    CheckDeleting<Description>(ctx, "description", kFillDescription);
    CheckDeletingBody<Description>(ctx, 0x5d94a4, kFillDescription);
    CheckLifetime<Description>(ctx, "description", kFillDescription, [](const Description &description) {
        Log(Names({description.mLot.Get(), description.mMask.Get()}));
    });
    Compare<Description, PopupWorld>(
        ctx, "description: getters", "script 0x49001011", [](PopupWorld &) {},
        [](Subject<Description> &description, PopupWorld &world) {
            void *out = nullptr;
            for (uint32_t iid : {cITSWinProcLotDescription::kIid, 0x999u}) {
                const bool known = description.Call<bool>(0, iid, &out);
                Log("interface " + N(known) + (known ? " at " + N(static_cast<int32_t>(U(out) - U(description.get()))) : ""));
            }
            Log("script " + X(description.Call<uint32_t>(25)));
            Log("popup at " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kFace, 3) - U(description.get()))));
            for (Lot *lot : {world.lots[0][0], static_cast<Lot *>(nullptr), world.lots[0][1]}) {
                description.CallFace<void>(kFace, 4, lot);
                LogDescription(description.get());
            }
            description.Call<void>(27);
            LogDescription(description.get());
            for (int i = 0; i < 2; ++i)
                Log("references " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kFace, 1))));
            Log("references " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kPopupFace, 2))));
        });
}

DIFF_TEST(TSWinProcLotDescription_Attach, 0x5db431) // folded: 0x5d8cf7, 0x1474b0
{
    PopupStands stands;
    shape::StandIn attached{0x7496dc,
                            shape::VirtualMemberCode(&cTSWinProcPopup::OnGenMessage5,
                                                     static_cast<void *const *>(const_cast<void *>(cTSWinProcPopup::OwnVTable()))),
                            &StandPopupAttached};
    const PopupVariants variants = {
        {"as it is", [](PopupWorld &) {}},
        {"an empty picture", [](PopupWorld &w) { w.homePicture.image = nullptr; }},
        {"no picture", [](PopupWorld &w) { w.DropPart(Description::kHomePicture); }},
    };
    for (const auto &variant : variants) {
        Compare<Description, PopupWorld>(
            ctx, "attach: " + variant.name, "attached", variant.tweak, [](Subject<Description> &description, PopupWorld &world) {
                for (uint32_t id : {2u, 1u}) {
                    WindowMessage message = Message(id);
                    Log("attached " + N(description.Call<bool>(6, &world.popup, &message)));
                    LogDescription(description.get());
                }
                for (uint32_t command : {uint32_t{Description::kButtonClicked}, 0x287259f7u}) {
                    WindowMessage message = Clicked(command);
                    Log("command " + N(description.Call<bool>(13, &world.popup, &message)));
                }
            });
    }
}

DIFF_TEST(TSWinProcLotDescription_Show, 0x5da4d2) // and 0x5d962c, 0x5d97dd, 0x5d9aec, 0x5d9bea, 0x5dabb8, 0x5dac93
{
    PopupStands stands;
    PopupVariants variants = {
        {"as it is", [](PopupWorld &) {}},
        {"no shape", [](PopupWorld &) {}},
        {"no pictures", [](PopupWorld &w) { for (Lot *lot : w.AllLots()) lot->picture = lot->thumbnail = nullptr; }},
        {"no records", [](PopupWorld &w) { for (Lot *lot : w.AllLots()) lot->baseObj = nullptr; }},
        {"a story to scroll", [](PopupWorld &w) { w.story.vertical = w.about.horizontal = true; }},
        {"a wide story", [](PopupWorld &w) { w.story.horizontal = w.about.vertical = true; }},
        {"pictures that cannot be scaled", [](PopupWorld &) {}},
    };
    std::vector<uint32_t> parts;
    {
        PopupWorld world(ctx);
        for (Obj *part : world.parts) parts.push_back(part->win->id);
    }
    for (uint32_t page : {Description::kFamilyPage, Description::kHomePage, Description::kCommunityPage, Description::kSocietyPage})
        parts.push_back(page);
    for (uint32_t id : parts) variants.push_back({"without " + X(id), [id](PopupWorld &w) { w.DropPart(id); }});
    for (const auto &variant : variants) {
        std::optional<CannotScale> cannotScale;
        if (variant.name == "pictures that cannot be scaled") cannotScale.emplace();
        Compare<Description, PopupWorld>(
            ctx, "show: " + variant.name, "begin", variant.tweak, [&](Subject<Description> &description, PopupWorld &world) {
                Log("begin");
                description.Call<void>(26); // neither window nor lot
                description.CallFace<void>(kFace, 4, world.lots[0][0]);
                description.Call<void>(26); // no window
                GiveWindow(description.get(), world);
                if (variant.name != "no shape") description->mMask = world.shape.As<cIGZBuffer>();
                for (Lot *lot : world.AllLots()) {
                    Log("shows " + lot->name);
                    description.CallFace<void>(kFace, 4, lot);
                    for (int again = 0; again < 2; ++again) description.Call<void>(26);
                    LogDescription(description.get());
                }
            });
    }
}

// The pages' own functions with whatever lot, also one that is not the popup's.
DIFF_TEST(TSWinProcLotDescription_Pages, 0x5d97dd) // and 0x5d962c, 0x5d9aec, 0x5d9bea, 0x5dabb8, 0x5dac93
{
    PopupStands stands;
    for (uint32_t rva : kPageShowers) {
        Compare<Description, PopupWorld>(
            ctx, "page " + X(rva), "shows", [](PopupWorld &) {}, [&](Subject<Description> &description, PopupWorld &world) {
                Lot *const own = world.lots[0][3];
                description.CallFace<void>(kFace, 4, own);
                famtree::Member<void>(ctx, description.route, rva, description.get(), static_cast<void *>(world.lots[1][0]));
                GiveWindow(description.get(), world);
                famtree::Member<void>(ctx, description.route, rva, description.get(), static_cast<void *>(nullptr));
                for (Lot *lot : world.AllLots()) {
                    Log("shows " + lot->name);
                    famtree::Member<void>(ctx, description.route, rva, description.get(), static_cast<void *>(lot));
                    LogDescription(description.get());
                }
            });
    }
    Compare<Description, PopupWorld>(
        ctx, "parts", "SetCaption(3 by 4)", [](PopupWorld &) {}, [&](Subject<Description> &description, PopupWorld &world) {
            Win &label = *world.parts[0]->win;
            Lot &lot = *world.lots[0][0];
            for (Win *window : {&label, static_cast<Win *>(nullptr)}) {
                for (Obj *base : {static_cast<Obj *>(&lot.base), static_cast<Obj *>(nullptr)}) {
                    famtree::Member<void>(ctx, description.route, kShowSize, description.get(), static_cast<void *>(window),
                                          static_cast<void *>(base));
                }
            }
            for (Win *window : {&label, static_cast<Win *>(nullptr), &world.homePicture.window}) {
                for (Obj *picture : {static_cast<Obj *>(&lot.itsThumbnail), static_cast<Obj *>(nullptr)}) {
                    famtree::Member<void>(ctx, description.route, kShowPicture, description.get(), static_cast<void *>(window),
                                          static_cast<void *>(picture));
                }
            }
        });
}
