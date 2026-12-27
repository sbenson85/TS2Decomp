#pragma once
// What the tests of the live mode panels share (tests/ui_season_wheel.cpp, ui_live_panel_base.cpp, ui_bridge.cpp): calls of
// the functions that are no slots, the checks of constructors and deleting destructors, and on top of the vacation dialogs'
// world (tests/ui_vacation_dialogs_fx.h) the weather, the neighbourhood's seasons, and windows that remember whether they
// are shown.
//
// fakes: cITSWeatherInfo, cITSNeighborhoodInfo, cIGZWinBtn, cIGZWinBitmap, cIGZWin, cITSPerson, cITSObjectSelector
#include "ui_vacation_dialogs_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace livefx {

using namespace vacdlg;

// The function at `rva` on an object of `route`: the original's code, or what the hook row there installs.
template <class R, class... A> R CallRva(difftest::Context &ctx, Route route, uint32_t rva, void *self, A... a)
{
    using Fn = R(__thiscall *)(void *, A...);
    if (route == Route::kOriginal) return ctx.Original<Fn>(rva)(self, a...);
    const HookSpec *const row = hookedtable::HookAt(rva);
    if (!row) std::abort(); // the row is missing
    return reinterpret_cast<Fn>(row->replacement)(self, a...);
}
template <class R, class... A> R CallFree(difftest::Context &ctx, Route route, uint32_t rva, A... a)
{
    using Fn = R(__cdecl *)(A...);
    if (route == Route::kOriginal) return ctx.Original<Fn>(rva)(a...);
    const HookSpec *const row = hookedtable::HookAt(rva);
    if (!row) std::abort();
    return reinterpret_cast<Fn>(row->replacement)(a...);
}

// Constructs an object on a filled buffer with the original's constructor and with ours (the hook row's), and compares
// every word but those of `skip`. The destructors run after it. `arguments` here and below are the constructor's.
template <class T, class... A>
void CheckConstructor(difftest::Context &ctx, uint32_t constructor, uint32_t destructor, std::initializer_list<uint32_t> skip,
                      A... arguments)
{
    alignas(8) uint8_t memory[2][sizeof(T)];
    std::memset(memory, 0xcd, sizeof memory);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        uint8_t *const at = memory[route == Route::kOurs];
        ++ctx.cases;
        if (CallRva<void *>(ctx, route, constructor, at, arguments...) != at) ctx.Fail("0x%x: does not return the object", constructor);
    }
    for (uint32_t offset = 0; offset < sizeof(T); offset += 4) {
        bool skipped = false;
        for (uint32_t other : skip) skipped = skipped || other == offset;
        ++ctx.cases;
        const uint32_t original = vtpair::WordAt(memory[0], offset), ours = vtpair::WordAt(memory[1], offset);
        if (!skipped && !vtpair::Same(original, ours))
            ctx.Fail("0x%x: +0x%x is %x, ours %x", constructor, offset, original, ours);
    }
    CallRva<void>(ctx, Route::kOriginal, destructor, memory[0]);
    CallRva<void>(ctx, Route::kOurs, destructor, memory[1]);
}

// The deleting destructor `slot` of an object the class's own constructor made, with and without the flag, on each route.
// `fill` gives the object something its destructor must free.
template <class T, class... A>
void CheckDeleting(difftest::Context &ctx, int slot, void (*fill)(T &) = nullptr, A... arguments)
{
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (Route route : kRoutes) {
            void *block = ::operator new(sizeof(T));
            shape::DeleteRecorder deletes;
            const ClassFacts &facts = FactsOf<T>();
            std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
            CallRva<void *>(ctx, route, facts.constructor, block, arguments...);
            if (fill) fill(*static_cast<T *>(block));
            if (route == Route::kHooked) {
                for (const FaceTable &face : facts.faces) {
                    tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                    const uint32_t word = tables.back()->Word();
                    std::memcpy(static_cast<uint8_t *>(block) + face.offset, &word, sizeof word);
                }
            }
            deletes.Begin();
            void *const result = CallSlot<void *>(block, slot, flags);
            deletes.End();
            const bool isDeleted = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, sizeof(T));
            ++ctx.cases;
            if (result != block || isDeleted != ((flags & 1) != 0))
                ctx.Fail("deleting destructor (%s, flags %u): returned %p for %p, deleted %d", RouteName(route), flags, result,
                         block, isDeleted);
            const int membersFreed = static_cast<int>(deletes.Count()) - (isDeleted ? 1 : 0);
            ++ctx.cases;
            if (fill && membersFreed == 0) ctx.Fail("deleting destructor (%s, flags %u): frees no member", RouteName(route), flags);
            deletes.Release();
            if (!isDeleted) ::operator delete(block);
        }
    }
}

// AddRef and Release of an object the class's own constructor made: deleted by the last release only.
template <class T, class... A> void CheckRelease(difftest::Context &ctx, A... arguments)
{
    for (Route route : kRoutes) {
        void *const block = ::operator new(sizeof(T));
        shape::DeleteRecorder deletes;
        const ClassFacts &facts = FactsOf<T>();
        std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
        CallRva<void *>(ctx, route, facts.constructor, block, arguments...);
        if (route == Route::kHooked) {
            for (const FaceTable &face : facts.faces) {
                tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                const uint32_t word = tables.back()->Word();
                std::memcpy(static_cast<uint8_t *>(block) + face.offset, &word, sizeof word);
            }
        }
        const uint32_t added = CallSlot<uint32_t>(block, 1) * 16 + CallSlot<uint32_t>(block, 1);
        deletes.Begin();
        const uint32_t first = CallSlot<uint32_t>(block, 2);
        const auto early = deletes.Count();
        const uint32_t second = CallSlot<uint32_t>(block, 2);
        deletes.End();
        const bool isDeleted = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, sizeof(T));
        ++ctx.cases;
        if (added != 0x12 || first != 1 || second != 0 || early != 0 || !isDeleted)
            ctx.Fail("references (%s): added %x, then %u, %u, deleted %d", RouteName(route), added, first, second, isDeleted);
        deletes.Release();
    }
}

// Shown and hidden for the window to see: World's windows only log it.
inline void KeepsVisibility(Win &window)
{
    window.On<84, 1>([&window](const uint32_t *a) {
        window.flags = (a[0] & 0xff) != 0 ? window.flags | 1 : window.flags & ~1u;
        Log(window.name + ".SetVisible(" + N(a[0] & 0xff) + ")");
        return 0u;
    });
}

// A Sim on the lot (cITSPerson) with its object and its person data (cITSObjectSelector).
struct Person : Obj {
    Obj object, info;
    Obj *objectObj = &object, *infoObj = &info;
    uint32_t guid = 0x1234, row = 12, objectId = 40, state = 0;
    bool youngAdult = false, autonomy = true, accepts = true;
    explicit Person(const std::string &label) : Obj(label), object(label + ".object"), info(label + ".info")
    {
        faces[0x5a69d3d5] = this;
        GetObj<8>(objectObj);
        On<10, 2>([this](const uint32_t *a) {
            if (a[0] != 0x34 || (a[1] & 0xff) != 1) std::abort();
            return 0x7b7b0000u | (state & 0xffff); // only the low half is the answer
        });
        On<31, 0>([this](const uint32_t *) { return 0xabcdef00u | (autonomy ? 1u : 0u); }); // only al
        Get<43>(youngAdult);
        On<57, 0>([this](const uint32_t *) { return 0x5a5a0000u | row; });
        On<122, 1>([this](const uint32_t *a) {
            Log(name + ".PushInteraction(" + NameOf(a[0]) + ")");
            return accepts ? 1u : 0xabcdef00u;
        });
        object.On<47, 0>([this](const uint32_t *) { return 0x5a5a0000u | (objectId & 0xffff); });
        object.GetObj<61>(infoObj);
        info.Get<28>(guid);
    }
};

struct SeasonsWorld : World {
    Obj weather{"weather"}, neighborhoodInfo{"neighborhoodInfo"};
    Obj *weatherObj = &weather, *neighborhoodInfoObj = &neighborhoodInfo;
    uint32_t season = 1, quadrant = 2;
    int32_t daysLeft = 3, daysAdded = 0;
    uint32_t seasonOf[4] = {0, 1, 2, 3}; // by quadrant; also the row of the season lengths

    explicit SeasonsWorld(difftest::Context &ctx) : World(ctx)
    {
        weather.Get<17>(season);
        weather.Get<19>(quadrant);
        weather.Get<21>(daysLeft);
        weather.Get<23>(daysAdded);
        globals.GetObj<33>(weatherObj);
        neighborhood.GetObj<15>(neighborhoodInfoObj);
        neighborhoodInfo.On<29, 1>([this](const uint32_t *a) {
            if (a[0] >= 4) std::abort();
            return seasonOf[a[0]];
        });
        SetLengths({5, 10, 20, 7});
        const char *const texts[] = {"%d days of spring", "%d days of summer", "%d days of autumn", "%d days of winter"};
        const uint16_t entries[] = {0xf, 0x10, 0x11, 0x12};
        for (int i = 0; i < 4; ++i) Text_(kTripGroup, 0x1f4, entries[i], texts[i]);
        for (uint16_t entry = 0x14; entry <= 0x1b; ++entry) Text_(kTripGroup, 0x1f4, entry, "season text " + N(entry));
        for (const Obj *object : {&weather, &neighborhoodInfo, &neighborhood}) watched.push_back(object);
    }
    void SetLengths(std::initializer_list<int16_t> lengths)
    {
        if (!mLengths) mLengths = &AddRecord(0x322e8b61, "seasonLengths", kSourceGroup);
        mLengthCount = 0;
        for (int16_t length : lengths) mLengths->values[mLengthCount++] = length;
        mLengths->constants.Get<9>(mLengthCount);
    }

private:
    Record *mLengths = nullptr;
    int32_t mLengthCount = 0;
};

struct SeasonButton : Button {
    SeasonButton(const std::string &label, uint32_t id) : Button(label, id) { KeepsVisibility(window); }
};

// The window of the season wheel with all its parts.
struct WheelWindow {
    Win window{"wheel", 0x7235f4c7};
    std::vector<std::unique_ptr<Win>> quarters;
    std::vector<std::unique_ptr<Button>> buttons;  // four for each quarter
    std::vector<std::unique_ptr<Button>> tooltips; // one for each quarter
    struct Progress : Bitmap {
        int32_t rect[4] = {60, 7, 90, 27};
        Progress(const std::string &label, uint32_t id) : Bitmap(label, id)
        {
            window.On<104, 0>([this](const uint32_t *) { return Log(window.name + ".SetNeedsRedraw"), 0u; });
            On<9, 1>([this](const uint32_t *a) {
                std::memcpy(reinterpret_cast<void *>(a[0]), rect, sizeof rect);
                return 1u;
            });
            On<8, 1>([this](const uint32_t *a) {
                std::memcpy(rect, reinterpret_cast<const void *>(a[0]), sizeof rect);
                Log(name + ".SetImageRect(" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
                return 1u;
            });
        }
    };
    std::vector<std::unique_ptr<Progress>> images;

    WheelWindow()
    {
        for (uint32_t i = 0; i < 4; ++i) {
            quarters.push_back(std::make_unique<Win>("quarter" + N(i), 0xb000 + i));
            window.children.push_back(quarters.back().get());
            for (uint32_t season = 0; season < 4; ++season) {
                buttons.push_back(std::make_unique<SeasonButton>("quarter" + N(i) + ".season" + N(season), 0xa000 + season));
                quarters.back()->children.push_back(buttons.back().get());
            }
            images.push_back(std::make_unique<Progress>("progress" + N(i), 0xc000 + i));
            window.children.push_back(images.back().get());
            tooltips.push_back(std::make_unique<Button>("tooltip" + N(i), 0xd001 + i));
            window.children.push_back(tooltips.back().get());
        }
    }
    void Watch(World &world) const
    {
        world.watched.push_back(&window);
        for (const auto &button : buttons) world.watched.push_back(button.get());
        for (const auto &image : images) world.watched.push_back(image.get());
        for (const auto &button : tooltips) world.watched.push_back(button.get());
    }
};

} // namespace livefx
