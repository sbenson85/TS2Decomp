// Differential tests for the callout about a hobby (docs/subsystems/ui-game.md):
//   - cTSWinProcEnthusiasmPopup  (0xe0 bytes, vtables 0xdfda04, +8 0xdfda80, +0x90 0xdfdad8)
// and the two functions that read which hobbies' meeting places a Sim knows, FindHobbyToken (0x54a7c0) and TokenHasProperty
// (0x54b450), with real inventories.
//
// A scenario runs on an object the original's constructor made, on ours through our tables, and on ours through the image's
// tables with the hook rows in them (tests/ui_vacation_dialogs_fx.h). The world is the live mode panel's
// (tests/ui_winproc_live_panel_fx.h); the base class's slots run as they are.
//
// Narrowings:
//   - 0x789fc1: the words the constructor and the base's (called at 0x789fc4) leave unset are 0 in ours (kUnset; the
//     DEVIATION(init) at cTSWinProcPopup's constructor and at mEnthusiasm).
//   - 0x78a4e6 (the texts) asks for the bottoms of the controls (0x78a740), and for the person data 0x2e (0x78a595), and
//     drops the answers; getters without an effect are not compared.
//   - 0x54b450 with a negative number of properties runs on through 0x54b46f's unsigned comparison; no list has one.
#include "ui_winproc_live_panel_fx.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ui/cTSWinProcEnthusiasmPopup.h"

#include <random>

using HobbyPopup = cTSWinProcEnthusiasmPopup;

namespace {
const vacdlg::ClassFacts kPopupFacts{HobbyPopup::kSize,
                                     0x789fc1,
                                     0x78a184,
                                     {{0, HobbyPopup::kOriginalVTable, 30},
                                      {8, HobbyPopup::kOriginalPopupVTable, 21},
                                      {0x90, HobbyPopup::kOriginalFaceVTable, 5}}};
}
namespace vacdlg {
template <> inline const ClassFacts &FactsOf<HobbyPopup>() { return kPopupFacts; }

// The constructor takes a word it does not use.
template <> inline Subject<HobbyPopup>::Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
{
    std::memset(mMemory, 0, sizeof mMemory);
    if (route == Route::kOriginal) {
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kPopupFacts.constructor)(mMemory, 0x55);
        return;
    }
    ::new (static_cast<void *>(mMemory)) HobbyPopup(0x55);
    if (route != Route::kHooked) return;
    for (const FaceTable &face : kPopupFacts.faces) {
        difftest::NotCounted quiet;
        mTables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
        const uint32_t word = mTables.back()->Word();
        std::memcpy(mMemory + face.offset, &word, sizeof word);
    }
}
} // namespace vacdlg

namespace {

using namespace simpanel;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcEnthusiasmPopup+0", HobbyPopup::kOriginalVTable, &HobbyPopup::OwnVTable},
    {"cTSWinProcEnthusiasmPopup+8", HobbyPopup::kOriginalPopupVTable, &HobbyPopup::OwnPopupVTable},
    {"cTSWinProcEnthusiasmPopup+144", HobbyPopup::kOriginalFaceVTable, &HobbyPopup::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const std::initializer_list<uint32_t> kUnset = {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88, 0x94,
                                                0x98, 0x9c, 0xa0, 0xa4, 0xa8, 0xac, 0xb0};

constexpr uint32_t kHobbyToken = 0x53f9df4e;
constexpr uint32_t kFirstHobby = 0xcc;

// ---- the world -------------------------------------------------------------------------------------------------------

struct HobbyText : PanelText {
    HobbyText(const std::string &label, uint32_t id) : PanelText(label, id)
    {
        On<8, 2>([this](const uint32_t *a) { return Log(name + ".SetColorRGB(" + S(a[0]) + "," + X(a[1]) + ")"), true; });
    }
};

struct HobbyWorld : PanelWorld {
    PlainWin popup{"popup", 0x900};
    cTSInventory items;
    std::string simName = "Ada";

    explicit HobbyWorld(difftest::Context &ctx) : PanelWorld(ctx)
    {
        sim.On<146, 0>([this](const uint32_t *) { return U(static_cast<cITSInventory *>(&items)); });
        sim.info.On<49, 1>([this](const uint32_t *a) { return HandText(a[0], simName); });
        for (uint32_t hobby = 0; hobby < 11; ++hobby) sim.data[kFirstHobby + hobby] = static_cast<uint16_t>(100 * hobby);
        Watch(popup);
        popup.width = 210, popup.height = 390;
        Win &body = AddWin(popup, "body", 1);
        Win &pointer = AddWin(popup, "pointer", 2);
        AddWin(pointer, "pointerTip", 1);
        body.width = 200;
        AddControl<HobbyText>(popup, "title", 0xa0);
        AddWin(popup, "descriptionArea", 0xa1);
        AddControl<HobbyText>(popup, "description", 0xa2);
        AddControl<HobbyText>(popup, "simHeading", 0xa3);
        AddControl<HobbyText>(popup, "level", 0xa5);
        AddControl<HobbyText>(popup, "rewardsHeading", 0xa6);
        AddWin(popup, "rewardsArea", 0xa7);
        AddControl<HobbyText>(popup, "place", 0xa8);
        AddControl<PanelBitmap>(popup, "picture", 0xa9);
        for (uint32_t id = 0xb0; id < 0xba; ++id) AddControl<HobbyText>(popup, "reward" + X(id), id);
        Text_(kTexts, 0xf2, 0xf, "nobody knows");
        Text_(kTexts, 0xf2, 0x10, "meets at %s");
        Text_(kTexts, 0xf2, 0x11, "%s's fun");
        for (uint16_t hobby = 0; hobby < 11; ++hobby) {
            const std::string name = "hobby" + N(hobby);
            // The images' ids are in hexadecimal; every other hobby has a meeting place.
            Text_(kTexts, 0xf3, hobby + 1, name + "|about " + name + (hobby % 2 ? "|the " + name + " lot" : "") + "|0x4c3" +
                                               N(hobby) + "|0x77|");
            for (uint16_t i = 0; i < 10; ++i)
                Text_(kTexts, 0xf5 + hobby, i + 1, name + " gives " + N(i) + "|" + N(100 * i + hobby));
            for (uint16_t i = 0; i < 5; ++i)
                Text_(kTexts, 0x100 + hobby, i + 1, name + " level " + N(i) + "|" + N(200 * i));
        }
    }
    void AddToken(uint32_t guid, std::initializer_list<int16_t> properties, uint16_t flags = 0, int16_t category = 0)
    {
        difftest::NotCounted quiet;
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->SetGuid(guid);
        token->SetFlags(flags);
        token->SetCategory(category);
        for (int16_t property : properties) token->AddProperty(property);
        items.AddToken(token);
    }
};

struct HobbyStands : PanelStands {
    shape::StandIn tokenCOM{0x1ae18d, &GZCOM, &vacdlg::StandTokenCOM}; // the popup itself makes nothing
};

struct PopupCalls {
    Subject<HobbyPopup> &subject;
    HobbyWorld &world;
    HobbyPopup *operator->() { return subject.get(); }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.Call<R>(slot, a...); }
    void Attach(Win *window)
    {
        Log("attached " + B(Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr))));
    }
    void SetEnthusiasm(uint32_t personData) { subject.CallFace<void>(0x90, 3, personData); }
    void Show() { Slot<void>(26); }
    void LogGaps()
    {
        std::string line = "gaps";
        for (const int32_t gap : subject->mGaps) line += " " + N(gap);
        Log(line);
    }
};

using HobbyTweak = std::function<void(HobbyWorld &)>;
const HobbyTweak kPlain = [](HobbyWorld &) {};

template <class Scenario>
void RunHobby(difftest::Context &ctx, const std::string &what, const std::string &expected, const HobbyTweak &tweak,
              Scenario scenario)
{
    Compare<HobbyPopup, HobbyWorld>(ctx, what, expected, tweak, [&](Subject<HobbyPopup> &subject, HobbyWorld &world) {
        PopupCalls call{subject, world};
        scenario(call);
    });
}
// Every hobby in turn, in the popup's window.
void CheckTexts(difftest::Context &ctx, const std::string &what, const std::string &expected, const HobbyTweak &tweak)
{
    RunHobby(ctx, what, expected, tweak, [](PopupCalls &call) {
        call.Attach(&call.world.popup);
        for (uint32_t hobby = 0; hobby < 11; ++hobby) {
            call.SetEnthusiasm(kFirstHobby + hobby);
            call.Show();
        }
    });
}

} // namespace

DIFF_TEST(TSWinProcEnthusiasmPopup_Lifetime, 0x789fc1) // and 0x78a184, 0x78a2ff, 0x78a4a6
{
    HobbyStands stands;
    for (const uint32_t unused : {0u, 0x12345678u}) CheckConstructor<HobbyPopup>(ctx, 0x789fc1, 0x78a184, kUnset, unused);
    gLog.reserve(4096); // nothing of the test's own is freed while deletes are recorded
    CheckDeleting<HobbyPopup>(ctx, 5, nullptr, 0u);
    CheckRelease<HobbyPopup>(ctx, 0u);
    RunHobby(ctx, "script and faces", "script 0xbb40014", kPlain, [](PopupCalls &call) {
        for (const uint32_t script : {HobbyPopup::kDefaultScript, 0u, 0x12345678u}) {
            call->mScript = script;
            Log("script " + X(call.Slot<uint32_t>(25)));
        }
        call.SetEnthusiasm(0x5a5a1234);
        Log("hobby " + X(call->mEnthusiasm));
        Log("popup at +" + X(call.subject.CallFace<uint32_t>(0x90, 4) - U(call.subject.get())));
    });
    RunHobby(ctx, "the destructor lets go", "attached true", kPlain, [](PopupCalls &call) { call.Attach(&call.world.popup); });
}

DIFF_TEST(TSWinProcEnthusiasmPopup_QueryInterface, 0x78afec)
{
    HobbyStands stands;
    RunHobby(ctx, "interfaces", "0xb435d6ae true +0x90", kPlain, [](PopupCalls &call) {
        call.Slot<uint32_t>(1); // never down to none: that deletes it
        for (const uint32_t offset : {0u, 8u, 0x90u}) {
            for (const uint32_t iid : {1u, 0xb435d6aeu, 0xacc9d81cu, 0x22e85d8eu, 0x12345678u}) {
                void *out = &call;
                const uint32_t found = call.subject.CallFace<uint32_t>(offset, 0, iid, &out);
                Log(X(iid) + " " + B(found) + ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    S(call.subject.CallFace<uint32_t>(offset, 1)));
                call.subject.CallFace<uint32_t>(offset, 2);
                if ((found & 0xff) != 0) call.subject.CallFace<uint32_t>(offset, 2);
            }
        }
        Log("nowhere " + B(call.Slot<uint32_t>(0, 0xb435d6aeu, static_cast<void **>(nullptr))));
    });
}

DIFF_TEST(TSWinProcEnthusiasmPopup_Attach, 0x78b5e3)
{
    HobbyStands stands;
    const auto attach = [](PopupCalls &call) {
        call.Attach(&call.world.popup);
        call.LogGaps();
    };
    RunHobby(ctx, "attach", "attached true", kPlain, attach);
    RunHobby(ctx, "no window", "attached false", kPlain, [](PopupCalls &call) {
        for (int32_t &gap : call->mGaps) gap = 77;
        call.Attach(nullptr);
        call.LogGaps();
    });
    for (const uint32_t id : {1u, 2u, 0xa1u, 0xa2u, 0xa3u, 0xa5u, 0xa6u, 0xa7u, 0xa8u, 0xa9u})
        RunHobby(ctx, "without " + X(id), "attached true", [id](HobbyWorld &world) { world.Remove(world.popup, id); }, attach);
    // These two are looked for anywhere below the window, but for the picture's gap.
    RunHobby(ctx, "the place deeper down", "attached true",
             [](HobbyWorld &world) {
                 for (const uint32_t id : {0xa7u, 0xa8u}) {
                     Obj *const moved = world.popup.Find(id, false);
                     world.Remove(world.popup, id);
                     world.popup.Find(1, false)->win->children.push_back(moved);
                 }
             },
             attach);
    int apart = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        RunHobby(ctx, "drawn places " + S(seed), "attached true",
                 [seed](HobbyWorld &world) {
                     std::mt19937 rng(seed);
                     for (Obj *child : world.popup.children) {
                         child->win->top = static_cast<int32_t>(rng() % 400) - 20;
                         child->win->height = static_cast<int32_t>(rng() % 90);
                     }
                     world.popup.height = static_cast<int32_t>(rng() % 600);
                 },
                 [&](PopupCalls &call) {
                     attach(call);
                     for (const int32_t gap : call->mGaps) apart += gap != 0;
                 });
    }
    fuzz::RequireOccurred(ctx, "the texts were apart", apart);
}

DIFF_TEST(TSWinProcEnthusiasmPopup_Texts, 0x78a4e6) // and 0x78a4cb, which splits its texts
{
    HobbyStands stands;
    CheckTexts(ctx, "hobbies", "simHeading.SetCaption(Ada's fun)", kPlain);
    CheckTexts(ctx, "a hobby's image", "LoadUIImage(0x4c35,0x499db772)", kPlain);
    CheckTexts(ctx, "a place unknown", "place.SetCaption(meets at nobody knows)", kPlain);
    CheckTexts(ctx, "known places", "place.SetCaption(meets at the hobby3 lot)",
               [](HobbyWorld &world) { world.AddToken(kHobbyToken, {0xcd, 0xcf, 0xd0}); });
    CheckTexts(ctx, "a reward's colour", "reward0xb5.SetColorRGB(0,0xff808080)", kPlain);
    for (const int16_t level : {-1, 0, 99, 100, 101, 200, 201, 799, 800, 1000}) {
        CheckTexts(ctx, "at level " + N(level), "level.SetCaption(", [level](HobbyWorld &world) {
            for (uint32_t hobby = 0; hobby < 11; ++hobby) world.sim.data[kFirstHobby + hobby] = static_cast<uint16_t>(level);
        });
    }
    for (uint32_t id = 0xa0; id < 0xba; ++id) {
        if (id == 0xa4 || (id > 0xa9 && id < 0xb0)) continue;
        CheckTexts(ctx, "without " + X(id), "attached true", [id](HobbyWorld &world) { world.Remove(world.popup, id); });
    }
    CheckTexts(ctx, "images missing", "LoadUIImage(0x4c30,0x499db772)",
               [](HobbyWorld &world) { world.missingImages = {0x4c30, 0x4c35}; });
    CheckTexts(ctx, "the picture is no bitmap", "attached true",
               [](HobbyWorld &world) { world.popup.Find(0xa9, false)->win->faces.erase(kIidBitmap); });
    CheckTexts(ctx, "a long name", "'s fun", [](HobbyWorld &world) { world.simName = std::string(300, 'x'); });
    // Texts with fewer and more parts than they should have.
    const char *const texts[] = {"", "one", "one|two", "one|two|0x10", "one|two|0x10|", "a|b|c|d|e", "a|b|c|1f|e|f", "a|b|c|1f|e|f|g",
                                 "|||||", "a|b|0|5|", "a|b|zz|5|"};
    for (const char *text : texts) {
        CheckTexts(ctx, std::string("the text '") + text + "'", "attached true", [text](HobbyWorld &world) {
            for (uint16_t entry = 1; entry <= 11; ++entry) world.Text_(kTexts, 0xf3, entry, text);
            for (uint16_t entry = 1; entry <= 5; ++entry) world.Text_(kTexts, 0x100, entry, text);
            for (uint16_t entry = 1; entry <= 10; ++entry) world.Text_(kTexts, 0xf5, entry, text);
        });
    }
    const std::pair<const char *, HobbyTweak> nothing[] = {
        {"nobody", [](HobbyWorld &world) { world.selected = nullptr; }},
        {"no bridge", [](HobbyWorld &world) { world.bridgeObj = nullptr; }},
        {"no globals", [](HobbyWorld &world) { world.RemoveGlobals(); }},
    };
    for (const auto &[what, tweak] : nothing) CheckTexts(ctx, what, "attached true", tweak);
    RunHobby(ctx, "no window", "done", kPlain, [](PopupCalls &call) {
        call.Show();
        Log("done");
    });
}

DIFF_TEST(TSHobbyToken_Find, 0x54a7c0) // and 0x54b450
{
    HobbyStands stands;
    const std::pair<const char *, HobbyTweak> inventories[] = {
        {"empty", kPlain},
        {"others", [](HobbyWorld &world) { world.AddToken(0x1234, {1, 2}); }},
        {"the token", [](HobbyWorld &world) { world.AddToken(0x1234, {1}), world.AddToken(kHobbyToken, {0xcc, -3, 0x7fff}); }},
        {"two", [](HobbyWorld &world) { world.AddToken(kHobbyToken, {}), world.AddToken(kHobbyToken, {5}); }},
        {"marked for removal", [](HobbyWorld &world) { world.AddToken(kHobbyToken, {1}, 4), world.AddToken(kHobbyToken, {2}); }},
        {"with flags", [](HobbyWorld &world) { world.AddToken(kHobbyToken, {1}, 8), world.AddToken(kHobbyToken, {2}, 0x8000); }},
        {"another category", [](HobbyWorld &world) { world.AddToken(kHobbyToken, {1}, 0, 3); }},
    };
    int found = 0, had = 0;
    for (const auto &[what, tweak] : inventories) {
        for (const Route route : {Route::kOriginal, Route::kHooked}) {
            HobbyWorld world(ctx);
            tweak(world);
            const auto find = [&](Route on) {
                return CallFree<cITSInventoryToken *>(ctx, on, 0x54a7c0, world.sim.As<cITSPerson>());
            };
            cITSInventoryToken *const token = find(route), *const original = find(Route::kOriginal);
            ++ctx.cases;
            if (token != original) ctx.Fail("%s (%s): %p, not %p", what, RouteName(route), token, original);
            found += token != nullptr;
            for (const int32_t value : {0, 1, 2, 5, 0xcc, -3, 0xfffd, 0x7fff, 0x100cc}) {
                const uint32_t answer = CallFree<uint32_t>(ctx, route, 0x54b450, token, value) & 0xff;
                const uint32_t expected = CallFree<uint32_t>(ctx, Route::kOriginal, 0x54b450, original, value) & 0xff;
                ++ctx.cases;
                if (answer != expected) ctx.Fail("%s (%s): has %d: %u, not %u", what, RouteName(route), value, answer, expected);
                had += answer != 0;
            }
            // Neither is counted.
            ++ctx.cases;
            if (token && (token->AddRef(), token->Release()) != 1) ctx.Fail("%s (%s): references", what, RouteName(route));
        }
    }
    fuzz::RequireOccurred(ctx, "a token was found", found);
    fuzz::RequireOccurred(ctx, "a property was found", had);
}
