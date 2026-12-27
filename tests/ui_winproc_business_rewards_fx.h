#pragma once
// What the tests of the business rewards' dialog (tests/ui_winproc_business_rewards.cpp) and of the badge grid
// (tests/ui_winproc_badge_grid.cpp) have in common, on top of the vacation dialogs' world of fakes
// (tests/ui_vacation_dialogs_fx.h, which explains the three routes): windows with the slots these classes need besides,
// calls of the functions that have no slot, and the lifetime checks.
#include "ui_vacation_dialogs_fx.h"

#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcBadgePopup.h"
#include "ui/cTSWinProcBusinessRewardPopup.h"
#include "ui/cTSWinProcBusinessRewards.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace vacdlg {

inline const ClassFacts kRewardsFacts{0xf8, 0x77c6b4, 0x77c826, {{0, 0xdfc57c, 29}, {8, 0xdfc5f4, 4}}};
inline const ClassFacts kRewardPopupFacts{0xd8, 0x77c65e, 0x77c7a1, {{0, 0xdfc608, 31}, {8, 0xdfc688, 21}}};
inline const ClassFacts kBadgePopupFacts{0xd8, 0x77e361, 0x77e474, {{0, 0xdfc878, 31}, {8, 0xdfc8f8, 21}}};
inline const ClassFacts kBadgeThumbnailFacts{0x24, 0x77e3b7, 0x77e4f9, {{0, 0xdfc96c, 25}, {8, 0xdfc9d4, 6}}};
inline const ClassFacts kBadgeGridFacts{
    0x174, 0x77e2fa, 0x77e404, {{0, 0xdfc774, 46}, {8, 0xdfc830, 4}, {0xc, 0xdfc844, 4}, {0x160, 0xdfc858, 7}}};

template <> inline const ClassFacts &FactsOf<cTSWinProcBusinessRewards>() { return kRewardsFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcBusinessRewardPopup>() { return kRewardPopupFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcBadgePopup>() { return kBadgePopupFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcBadgeThumbnail>() { return kBadgeThumbnailFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcBadgeGrid>() { return kBadgeGridFacts; }

} // namespace vacdlg

namespace rewfx {

using namespace vacdlg;

constexpr char kLongText[] = "a text too long for the string's own buffer";

// A narrow argument or answer: only the low byte counts.
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = static_cast<int32_t>(param3);
    return message;
}

// The function at `rva` on the subject: the game's, or what our hook row puts there.
template <class R, class T, class... A> R CallAt(difftest::Context &ctx, Subject<T> &subject, uint32_t rva, A... a)
{
    void *code = ctx.image.At<void>(rva);
    if (subject.route != Route::kOriginal) {
        const HookSpec *const hook = hookedtable::HookAt(rva);
        if (!hook) std::abort(); // no such row: the test is wrong
        code = hook->replacement;
    }
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(code)(subject.get(), a...);
}

// ---- the world -------------------------------------------------------------------------------------------------------

struct FxWorld : World {
    std::map<const Win *, cRZString> captions; // what a window's caption is
    std::vector<WindowMessage> posted;

    explicit FxWorld(difftest::Context &ctx) : World(ctx)
    {
        Extend(main);
        toolbar.On<23, 0>([](const uint32_t *) { return 0u; }); // not the build panels: the grids' standard controls
        winMgr.On<13, 2>([this](const uint32_t *a) {
            const auto *words = reinterpret_cast<const uint32_t *>(a[1]);
            Log("winMgr.Post(" + NameOf(a[0]) + "," + X(words[0]) + "," + X(words[1]) + "," + NameOf(words[2]) + "," +
                NameOf(words[3]) + ")");
            difftest::NotCounted quiet;
            posted.push_back(Message(words[0], words[1], words[2], words[3]));
            return 1u;
        });
        winMgr.On<33, 0>([this](const uint32_t *) { return U(&cursors); });
        cursors.On<12, 1>([](const uint32_t *) { return 1u; });
        cursors.On<13, 0>([](const uint32_t *) { return 1u; });
    }

    // The slots the vacation dialogs' windows do without.
    void Extend(Win &window)
    {
        Win *const w = &window;
        w->On<6, 0>([this](const uint32_t *) { return U(&winMgr); });
        w->On<21, 1>([w](const uint32_t *a) {
            Win *const child = reinterpret_cast<Obj *>(a[0])->win;
            Log(w->name + ".DestroyWindow(" + child->name + ")");
            child->parent = nullptr;
            if (child->proc) CallSlot<bool>(std::exchange(child->proc, nullptr), 7, child, nullptr);
            return 1u;
        });
        w->On<60, 1>([w](const uint32_t *a) {
            w->width = static_cast<int32_t>(a[0]);
            Log(w->name + ".SetWidth(" + N(w->width) + ")");
            return 0u;
        });
        w->On<62, 2>([w](const uint32_t *a) {
            w->width = static_cast<int32_t>(a[0]);
            w->height = static_cast<int32_t>(a[1]);
            Log(w->name + ".SetSize(" + N(w->width) + "," + N(w->height) + ")");
            return 0u;
        });
        w->On<63, 1>([w](const uint32_t *a) {
            const auto *area = reinterpret_cast<const int32_t *>(a[0]);
            Log(w->name + ".SetArea(" + N(area[0]) + "," + N(area[1]) + "," + N(area[2]) + "," + N(area[3]) + ")");
            return 0u;
        });
        w->On<89, 0>([this, w](const uint32_t *) {
            const auto found = captions.find(w);
            return found != captions.end() ? U(&found->second) : U(&noCaption);
        });
    }
    void Watch(Win &window)
    {
        Extend(window);
        watched.push_back(&window);
        watched.push_back(&window.gen);
    }
    void Watch(Control &control)
    {
        watched.push_back(&control);
        Watch(control.window);
    }

    Obj cursors{"cursors"};
    cRZString noCaption;
};

template <class World_> struct Variant {
    const char *name;
    std::function<void(World_ &)> tweak;
};

// Takes the child with this id away from its window.
inline void Remove(Win &window, uint32_t id)
{
    for (size_t i = 0; i < window.children.size(); ++i) {
        if (window.children[i]->win->id != id) continue;
        window.children.erase(window.children.begin() + static_cast<ptrdiff_t>(i));
        return;
    }
    std::abort(); // no such child: the test is wrong
}

// ---- lifetimes -------------------------------------------------------------------------------------------------------

// The deleting destructor (slot 5) on every route: what it returns, that it lets go what `fill` gave the object, and that
// it frees the block for an odd flag only.
template <class T>
void CheckDeleting(difftest::Context &ctx, const char *name, const std::function<void(T &, World &)> &fill)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            FxWorld world(ctx);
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
            fill(*reinterpret_cast<T *>(memory), world);
            gLogReleases = true;
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            gLogReleases = false;
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            {
                difftest::NotCounted quiet;
                std::vector<std::unique_ptr<hookedtable::HookedTable>>().swap(tables);
            }
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (%s, flags %u)", name, RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, std::string(name) + " deleting (" + RouteName(route) + ")", original, gLog);
        }
        ++ctx.cases;
        const char *const expected = (flags & 1) ? "itself, freed" : "itself, kept";
        if (original.empty() || original.back() != expected) ctx.Fail("%s: flags %u: not '%s'", name, flags, expected);
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object, which was built over 0xcd bytes.
template <class T>
void CheckLifetime(difftest::Context &ctx, const char *name, const std::function<void(T &, World &)> &fill,
                   const std::function<void(const T &)> &state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        FxWorld world(ctx);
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
            if (expected.size() < 3) ctx.Fail("%s: nothing let go", name);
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

// ---- the two popups --------------------------------------------------------------------------------------------------

// A popup's window: a body and a pointer (cTSWinProcPopup's own children 1 and 2), a picture, a title and a description.
struct PopupParts {
    Win window{"popup", 0x77};
    Win body{"popupBody", 1}, pointer{"popupPointer", 2};
    Bitmap picture;
    Win title;
    TextControl text;
    Buffer mask{"popupMask", 40, 30};

    PopupParts(uint32_t pictureId, uint32_t titleId, uint32_t textId)
        : picture("popupPicture", pictureId), title("popupTitle", titleId), text("popupText", textId)
    {
        window.children = {&picture, &title, &text};
        window.height = 90;
        text.window.top = 40, text.window.height = 35;
        text.bottomAfterSizing = 123;
        picture.image = &mask;
        // What is set is there from then on: the picture is the one shown, and the text's window follows its caption.
        picture.On<4, 1>([this](const uint32_t *a) {
            Log(picture.name + ".SetImage(" + NameOf(a[0]) + ")");
            picture.image = reinterpret_cast<Obj *>(a[0]);
            return 0u;
        });
        text.On<4, 1>([this](const uint32_t *a) {
            Log(text.name + ".SetCaption(" + Text(a[0]) + ")");
            text.window.height += 5;
            return 1u;
        });
    }
    void Watch(FxWorld &world)
    {
        window.parent = &world.main;
        for (Win *w : {&window, &body, &pointer, &title}) world.Watch(*w);
        for (Control *control : std::initializer_list<Control *>{&picture, &text}) world.Watch(*control);
        world.watched.push_back(&mask);
    }
};

template <class T> struct PopupWorld : FxWorld {
    PopupParts popup{T::kPicture, T::kTitle, T::kDescription};
    explicit PopupWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        scripts[T::kScriptInstance] = &popup.window;
        popup.Watch(*this);
    }
};

// What both popups' classes are asked for: their lifetime, and SetContent (slot 30) with pictures of every size next to
// the mask's 40 x 30. `pictureNeeded`: the class's original crashes without a picture.
template <class T> void CheckPopup(difftest::Context &ctx, const char *name, bool pictureNeeded)
{
    const auto fill = [](T &popup, World &world) {
        Fill(world, popup.mImage, "image");
        Fill(world, popup.mMask, "mask");
        popup.mTitle.mString = popup.mDescription.mString = kLongText;
    };
    CheckDeleting<T>(ctx, name, fill);
    CheckLifetime<T>(
        ctx, name, fill,
        [](const T &popup) {
            Log("image " + N(static_cast<bool>(popup.mImage)) + ", mask " + N(static_cast<bool>(popup.mMask)) + " '" +
                popup.mTitle.mString + "' '" + popup.mDescription.mString + "'");
        });

    using Place = PopupWorld<T>;
    struct Case {
        const char *name;
        uint32_t width, height;
        std::function<void(Place &)> tweak;
    };
    const std::function<void(Place &)> plain = [](Place &) {};
    std::vector<Case> cases = {
        {"right size", 40, 30, plain},
        {"too wide", 41, 30, plain},
        {"too high", 40, 31, plain},
        {"wide and low", 50, 20, plain},
        {"narrow and high", 20, 50, plain},
        {"too narrow", 39, 30, plain},
        {"too low", 40, 29, plain},
        {"a description that needs less room", 40, 30, [](Place &w) { w.popup.text.bottomAfterSizing = 60; }},
        {"one that ends where the popup does", 40, 30, [](Place &w) { w.popup.text.bottomAfterSizing = 90; }},
        {"one that ends just above", 40, 30, [](Place &w) { w.popup.text.bottomAfterSizing = 89; }},
        {"nowhere for the picture", 40, 31, [](Place &w) { Remove(w.popup.window, T::kPicture); }},
        {"no title", 40, 30, [](Place &w) { Remove(w.popup.window, T::kTitle); }},
        {"no description", 40, 30, [](Place &w) { Remove(w.popup.window, T::kDescription); }},
        {"no picture, nor a place", 0, 0, [](Place &w) { Remove(w.popup.window, T::kPicture); }},
    };
    if (!pictureNeeded) cases.push_back({"no picture", 0, 0, plain});
    for (const Case &c : cases) {
        Compare<T, Place>(ctx, std::string(name) + ": " + c.name, "popup.SetHeight(", c.tweak,
                          [&c](Subject<T> &popup, Place &world) {
                              Log("script " + X(popup.template Call<uint32_t>(25)));
                              Log("loaded " + N(popup.template CallFace<bool>(8, 3)));
                              Obj *const image = c.width ? &world.template Make<Buffer>("shown", c.width, c.height) : nullptr;
                              const cRZString title("The title"), description("The description");
                              for (int time = 0; time < 2; ++time) { // the second time, the mask is known
                                  popup.template Call<void>(30, image, &title, &description);
                                  Log("'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " +
                                      NameOf(U(popup->mImage.Get())) + " " + NameOf(U(popup->mMask.Get())));
                              }
                              gLogReleases = true;
                              WindowMessage message{};
                              Log("detached " + N(popup.template Call<bool>(7, &world.popup.window, &message)));
                              gLogReleases = false;
                              Log(NameOf(U(popup->mImage.Get())) + " " + NameOf(U(popup->mMask.Get())));
                              popup.template Call<void>(30, image, &title, &description); // no window: kept for later
                              Log(NameOf(U(popup->mImage.Get())) + " " + NameOf(U(popup->mMask.Get())));
                          });
    }
}

} // namespace rewfx
