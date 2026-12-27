#pragma once
// What the tests of the live mode's sell, interests and satisfaction panels share (tests/ui_winproc_live_panels_finish*.cpp).
// Only the factories and the few functions the game's own code still calls are hooked, so a scenario runs on an object the
// original's constructor made and on ours, through each one's own vtables; members that are no slots are the original's
// code or our members.
#include "ui_live_panel_fx.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <set>
#include <string>

namespace livefin {

using namespace livefx;

constexpr Route kBoth[] = {Route::kOriginal, Route::kOurs};
constexpr uint32_t kWinProcIid = 0x22e85d8e, kSubPanelIid = 0xcbb39432, kMessageTarget2Iid = 0x452294aa;

inline std::string B(uint32_t answer) { return (answer & 0xff) != 0 ? "true" : "false"; } // a bool result: only al counts
inline std::string S(int32_t v) { return std::to_string(v); }

template <class T, class... A> void *ConstructAt(difftest::Context &ctx, Route route, void *memory, A... arguments)
{
    if (route == Route::kOriginal)
        return ctx.Original<void *(__thiscall *)(void *, A...)>(FactsOf<T>().constructor)(memory, arguments...);
    return ::new (memory) T(arguments...);
}
template <class T> void DestructAt(difftest::Context &ctx, Route route, void *memory)
{
    if (route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *)>(FactsOf<T>().destructor)(memory);
    else static_cast<T *>(memory)->~T();
}

// Constructs an object on filled memory on each route and compares every word but those of `skip`.
template <class T, class... A>
void CheckConstructed(difftest::Context &ctx, const std::set<uint32_t> &skip, A... arguments)
{
    alignas(8) uint8_t memory[2][sizeof(T)];
    std::memset(memory, 0xcd, sizeof memory);
    for (const Route route : kBoth) {
        uint8_t *const at = memory[route == Route::kOurs];
        ++ctx.cases;
        if (ConstructAt<T>(ctx, route, at, arguments...) != at) ctx.Fail("%s: does not return the object", RouteName(route));
    }
    for (uint32_t offset = 0; offset < sizeof(T); offset += 4) {
        if (skip.count(offset)) continue;
        const uint32_t original = vtpair::WordAt(memory[0], offset), ours = vtpair::WordAt(memory[1], offset);
        ++ctx.cases;
        if (!vtpair::Same(original, ours)) ctx.Fail("+0x%x is %x, ours %x", offset, original, ours);
    }
    for (const Route route : kBoth) DestructAt<T>(ctx, route, memory[route == Route::kOurs]);
}

// The deleting destructor `slot` with each combination of the two flags: it gives back `T`'s block with the first only, and
// always what `fill` made the object hold.
template <class T, class... A>
void CheckDeleted(difftest::Context &ctx, int slot, void (*fill)(T &), A... arguments)
{
    for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
        for (const Route route : kBoth) {
            void *const block = ::operator new(sizeof(T));
            shape::DeleteRecorder deletes;
            ConstructAt<T>(ctx, route, block, arguments...);
            if (fill) fill(*static_cast<T *>(block));
            deletes.Begin();
            void *const result = CallSlot<void *>(block, slot, flags);
            deletes.End();
            const bool isDeleted = deletes.Count() > 0 && deletes.Is(deletes.Count() - 1, block, sizeof(T));
            const int membersFreed = static_cast<int>(deletes.Count()) - (isDeleted ? 1 : 0);
            ++ctx.cases;
            if (result != block || isDeleted != ((flags & 1) != 0))
                ctx.Fail("deleting destructor (%s, flags %u): returned %p for %p, deleted %d", RouteName(route), flags,
                         result, block, isDeleted);
            ++ctx.cases;
            if (fill && membersFreed == 0) ctx.Fail("deleting destructor (%s, flags %u): frees no member", RouteName(route), flags);
            deletes.Release();
            if (!isDeleted) ::operator delete(block);
        }
    }
}

// The factory at `rva` (ours is the hook row's) hands out the face at +`offset`, `iid`, of a new object that nobody has
// counted and that the last Release deletes. `isRight` asks for what the factory tells the constructor, if anything.
template <class T>
void CheckFactory(difftest::Context &ctx, uint32_t rva, uint32_t offset, uint32_t iid, bool (*isRight)(const T &) = nullptr)
{
    for (const Route route : kBoth) {
        difftest::AllocationCounter counter;
        shape::DeleteRecorder deletes;
        auto *const face = static_cast<uint8_t *>(CallFree<void *>(ctx, route, rva));
        void *out = nullptr;
        ++ctx.cases;
        if (!CallSlot<bool>(face, 0, iid, &out) || out != face) {
            ctx.Fail("0x%x (%s): not the face it hands out", rva, RouteName(route));
            continue;
        }
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const FaceTable &table : FactsOf<T>().faces) {
            ++ctx.cases;
            if (!vtpair::IsTableOf(vtpair::WordAt(face - offset, table.offset), side, table.rva))
                ctx.Fail("0x%x (%s): not the class's table at +0x%x", rva, RouteName(route), table.offset);
        }
        if (isRight) {
            ++ctx.cases;
            if (!isRight(*reinterpret_cast<const T *>(face - offset)))
                ctx.Fail("0x%x (%s): made with another argument", rva, RouteName(route));
        }
        deletes.Begin();
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        deletes.End();
        ++ctx.cases;
        if (left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, face - offset, sizeof(T)))
            ctx.Fail("0x%x (%s): %u references, %d blocks deleted", rva, RouteName(route), left,
                     static_cast<int>(deletes.Count()));
        deletes.Release();
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("0x%x (%s): %d blocks left", rva, RouteName(route), static_cast<int>(blocks));
    }
}

// The calls of a scenario on one route.
template <class T, class Place> struct Calls {
    difftest::Context &ctx;
    Subject<T> &subject;
    Place &world;

    T *operator->() { return subject.get(); }
    // A member that is no slot: the original's at `rva`, or ours. `P` are the parameters as the original takes them.
    template <class R, class... P, class... A> R Do(uint32_t rva, R (T::*member)(P...), A... a)
    {
        if (subject.route == Route::kOriginal) return ctx.Original<R(__thiscall *)(void *, P...)>(rva)(subject.get(), a...);
        return (subject.get()->*member)(a...);
    }
    template <class R, class... A> R Slot(unsigned slot, A... a) { return subject.template Call<R>(slot, a...); }
    template <class R, class... A> R Face(uint32_t offset, unsigned slot, A... a)
    {
        return subject.template CallFace<R>(offset, slot, a...);
    }
    uint32_t Attach(Win *window) { return Slot<uint32_t>(6, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Detach(Win *window) { return Slot<uint32_t>(7, static_cast<void *>(window), static_cast<void *>(nullptr)); }
    uint32_t Send(uint32_t slot, Win *window, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
    {
        WindowMessage message{};
        message.id = id;
        message.param1 = static_cast<int32_t>(param1);
        message.param2 = static_cast<int32_t>(param2);
        return Slot<uint32_t>(slot, static_cast<void *>(window), &message);
    }
};

template <class T, class Place, class Scenario>
void Run(difftest::Context &ctx, const std::string &what, const std::string &expected,
         const std::function<void(Place &)> &tweak, Scenario scenario)
{
    Compare<T, Place>(
        ctx, what, expected, tweak,
        [&](Subject<T> &subject, Place &world) {
            gLogReleases = false; // a scenario that turns it on means the destructor's too
            Calls<T, Place> call{ctx, subject, world};
            scenario(call);
        },
        {Route::kOriginal, Route::kOurs});
    gLogReleases = false;
}

// QueryInterface through every face: what it hands out, and the count that goes with it. A null `ppv` is refused.
template <class T, class Place> void CheckInterfaces(difftest::Context &ctx, std::initializer_list<uint32_t> iids)
{
    Run<T, Place>(ctx, "interfaces", " true +", [](Place &) {}, [&](Calls<T, Place> &call) {
        call.template Slot<uint32_t>(1); // never down to none: that deletes it
        for (const FaceTable &face : FactsOf<T>().faces) {
            for (const uint32_t iid : iids) {
                void *out = &call;
                const uint32_t found = call.template Face<uint32_t>(face.offset, 0, iid, &out);
                Log(X(face.offset) + ": " + X(iid) + " " + B(found) +
                    ((found & 0xff) ? " +" + X(U(out) - U(call.subject.get())) : "") + ", " +
                    S(static_cast<int32_t>(call.template Face<uint32_t>(face.offset, 1))));
                call.template Face<uint32_t>(face.offset, 2);
                if ((found & 0xff) != 0) call.template Face<uint32_t>(face.offset, 2);
            }
            for (const uint32_t iid : iids)
                Log("none " + B(call.template Face<uint32_t>(face.offset, 0, iid, static_cast<void **>(nullptr))));
        }
    });
}

} // namespace livefin
