#pragma once
// Runs a scenario of the inventory's tests three times, each in a world of its own (tests/ui_inventory_fx.h): on an object
// the original built, on ours through our tables, and on ours through the image's tables with the hook rows in them
// (tests/hooked_table.h), which runs the adapters. The logs must be the same, every reference must be given back, and as
// many blocks as with the original.
//
// Three of the classes are abstract. Ours are made through the symbols the hooks install, as the game's derived classes make
// them, so the tests need no derived class of their own.
#include "ui_inventory_fx.h"

#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"
#include "ui/cTSWinProcInventory.h"
#include "ui/cTSWinProcInventoryPanelBase.h"
#include "ui/cTSWinProcInventoryPopup.h"
#include "ui/cTSWinProcInventoryThumbnail.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace invfx {

using GridThumbnail = cTSWinProcGridThumbnail;
using Grid2 = cTSWinProcGrid2;
using PanelBase = cTSWinProcInventoryPanelBase;
using Panel = cTSWinProcInventory;
using Thumbnail = cTSWinProcInventoryThumbnail;
using Popup = cTSWinProcInventoryPopup;

using MakeFn = void *(__thiscall *)(void *, uint32_t);
using PlainFn = void *(__thiscall *)(void *);

constexpr size_t kLogLines = 0x4000; // room for any scenario's log, so that no route pays for its growth

struct Facts {
    size_t size;
    uint32_t constructor, destructor;
    bool hasArgument;       // the constructor's
    const uint8_t *ourMake; // the constructor's symbol, null for the class that needs none
    std::vector<FaceTable> faces;
};
template <class T> const Facts &FactsFor();
template <> inline const Facts &FactsFor<GridThumbnail>()
{
    static const Facts facts{GridThumbnail::kSize, 0x601bcb, 0x601da0, false, &cTSWinProcGridThumbnail_Constructor,
                             {{0, GridThumbnail::kOriginalVTable, 30}}};
    return facts;
}
template <> inline const Facts &FactsFor<Grid2>()
{
    static const Facts facts{Grid2::kSize, 0x601ba5, 0x74668e, false, &cTSWinProcGrid2_Constructor,
                             {{0, Grid2::kOriginalVTable, 47},
                              {8, Grid2::kOriginalGridVTable, 4},
                              {0xc, Grid2::kOriginalMsgTargetVTable, 4}}};
    return facts;
}
template <> inline const Facts &FactsFor<PanelBase>()
{
    static const Facts facts{PanelBase::kSize, 0x667a38, 0x6680f2, true, &cTSWinProcInventoryPanelBase_Constructor,
                             {{0, PanelBase::kOriginalVTable, 58},
                              {8, PanelBase::kOriginalGridVTable, 4},
                              {0xc, PanelBase::kOriginalMsgTargetVTable, 4},
                              {0x160, PanelBase::kOriginalCatalogVTable, 9}}};
    return facts;
}
template <> inline const Facts &FactsFor<Panel>()
{
    static const Facts facts{Panel::kSize, 0x667902, 0x667fe3, true, &cTSWinProcInventory_Constructor,
                             {{0, Panel::kOriginalVTable, 68},
                              {8, Panel::kOriginalGridVTable, 4},
                              {0xc, Panel::kOriginalMsgTargetVTable, 4},
                              {0x160, Panel::kOriginalCatalogVTable, 9}}};
    return facts;
}
template <> inline const Facts &FactsFor<Thumbnail>()
{
    static const Facts facts{
        Thumbnail::kSize, 0x667adf, 0x668109, false, nullptr, {{0, Thumbnail::kOriginalVTable, 30}}};
    return facts;
}
template <> inline const Facts &FactsFor<Popup>()
{
    static const Facts facts{Popup::kSize, 0x783d64, 0x783dfd, true, &cTSWinProcInventoryPopup_Constructor,
                             {{0, Popup::kOriginalVTable, 30},
                              {8, Popup::kOriginalPopupVTable, 21},
                              {0x90, Popup::kOriginalInventoryVTable, 6}}};
    return facts;
}

inline void CallConstructor(void *code, const Facts &facts, void *memory, uint32_t argument)
{
    if (facts.hasArgument) {
        reinterpret_cast<MakeFn>(code)(memory, argument);
    } else {
        reinterpret_cast<PlainFn>(code)(memory);
    }
}
template <class T> void Make(difftest::Context &ctx, bool isOriginal, void *memory, uint32_t argument)
{
    const Facts &facts = FactsFor<T>();
    if (isOriginal) {
        CallConstructor(ctx.image.At<void>(facts.constructor), facts, memory, argument);
    } else if (facts.ourMake) {
        CallConstructor(const_cast<uint8_t *>(facts.ourMake), facts, memory, argument);
    } else if constexpr (std::is_default_constructible_v<T>) {
        ::new (memory) T;
    }
}
template <class T> void End(difftest::Context &ctx, bool isOriginal, void *memory)
{
    if (isOriginal) {
        ctx.Original<void(__thiscall *)(void *)>(FactsFor<T>().destructor)(memory);
    } else {
        static_cast<T *>(memory)->T::~T();
    }
}

// The image's tables with the hook rows in them, for one object.
class HookedTables {
public:
    void PutInto(const Facts &facts, uint8_t *object)
    {
        difftest::NotCounted quiet;
        for (const FaceTable &face : facts.faces) {
            mTables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
            const uint32_t word = mTables.back()->Word();
            std::memcpy(object + face.offset, &word, sizeof word);
        }
    }
    ~HookedTables()
    {
        difftest::NotCounted quiet;
        std::vector<std::unique_ptr<hookedtable::HookedTable>>().swap(mTables);
    }

private:
    std::vector<std::unique_ptr<hookedtable::HookedTable>> mTables;
};

// An object of the class on one of the routes. Its fields are read through our class: the layouts are the same.
template <class T> class Tested {
public:
    Tested(difftest::Context &ctx, Route itsRoute, uint32_t argument) : route(itsRoute), mCtx(ctx)
    {
        std::memset(mMemory, 0, sizeof mMemory);
        Make<T>(ctx, route == Route::kOriginal, mMemory, argument);
        if (route == Route::kHooked) mTables.PutInto(FactsFor<T>(), mMemory);
    }
    Tested(const Tested &) = delete;
    Tested &operator=(const Tested &) = delete;
    ~Tested() { End<T>(mCtx, route == Route::kOriginal, mMemory); }

    T *get() { return reinterpret_cast<T *>(mMemory); }
    T *operator->() { return get(); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }
    // A non-virtual member: the original's at `rva`, or ours.
    template <class C, class R, class... A> R Member(uint32_t rva, R (C::*ours)(A...), std::type_identity_t<A>... args)
    {
        if (route == Route::kOriginal) return mCtx.Original<R(__thiscall *)(void *, A...)>(rva)(get(), args...);
        return (get()->*ours)(args...);
    }
    // The same for a hooked member, which has an adapter.
    template <class C, class R, class... A>
    R Member(uint32_t rva, R (C::*ours)(A...), R(__fastcall *adapter)(C *, void *, A...), std::type_identity_t<A>... args)
    {
        if (route == Route::kHooked) return adapter(get(), nullptr, args...);
        return Member(rva, ours, args...);
    }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(T)];
    HookedTables mTables;
};

using Tweak = std::function<void(InventoryWorld &)>;
struct Variant {
    std::string name;
    Tweak tweak;
};
inline const Tweak kAsItIs = [](InventoryWorld &) {};

inline void Expect(difftest::Context &ctx, uint32_t original, uint32_t ours, const std::string &what)
{
    ++ctx.cases;
    if (original != ours) ctx.Fail("%s: original %x, ours %x", what.c_str(), original, ours);
}

// Runs `scenario(object, world)` on every route, after `build(world)`. The original's log must hold `expected`, so a
// scenario that does nothing fails. The constructor is given `argument`, or the rewards panel for 0.
template <class T, class Scenario>
void CompareRoutes(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &build,
             Scenario scenario, uint32_t argument = 0)
{
    std::vector<std::string> original;
    int64_t originalBlocks = 0;
    for (Route route : kRoutes) {
        InventoryWorld world(ctx);
        build(world);
        gLog.clear();
        gLog.reserve(kLogLines);
        FactsFor<T>();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            {
                Tested<T> subject(ctx, route, argument ? argument : U(&world.rewardsPanel));
                scenario(subject, world);
            }
            blocks = counter.Blocks();
        }
        world.TakeEverythingOut();
        world.LogReferences();
        if (route == Route::kOriginal) {
            original = gLog;
            originalBlocks = blocks;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            if (found) continue;
            std::string log;
            for (const std::string &line : original) log += "\n  " + line;
            ctx.Fail("%s: the original's log has no '%s'%s", what.c_str(), expected.c_str(), log.c_str());
        } else {
            Expect(ctx, static_cast<uint32_t>(originalBlocks), static_cast<uint32_t>(blocks),
                   what + " (" + RouteName(route) + "): blocks left");
            SameLogs(ctx, what + " (" + RouteName(route) + ")", original, gLog);
        }
    }
}

// QueryInterface through every face: what is known, where it is, and that it is counted.
template <class T>
void CheckInterfaces(difftest::Context &ctx, const std::string &name, std::vector<uint32_t> iids, uint32_t argument = 0)
{
    iids.push_back(cIGZWinProc::kIid);
    iids.push_back(1);
    iids.push_back(0x999);
    const auto scenario = [&](Tested<T> &subject, InventoryWorld &) {
        for (const FaceTable &face : FactsFor<T>().faces) {
            const std::string at = "+" + Count(face.offset) + " ";
            for (uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = subject.template CallFace<bool>(face.offset, 0, iid, &out);
                Log(at + X(iid) + " known " + N(known) +
                    (known ? " at +" + N(static_cast<int32_t>(U(out) - U(subject.get()))) : " " + X(U(out))));
                if (iid == 1 && std::is_same_v<T, GridThumbnail>) continue; // cRZWinProc4's writes without a look
                Log("without out: " + N(subject.template CallFace<bool>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            }
            Log("references " + Count(subject.template CallFace<uint32_t>(face.offset, 1)));
        }
    };
    CompareRoutes<T>(ctx, name + " interfaces", "known 1", kAsItIs, scenario, argument);
}

// The deleting destructor (slot 5) on every route: what it returns, that it frees the block for an odd flag only, and that
// it lets go of what `fill` gave the object.
template <class T>
void CheckDeleting(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill)
{
    FactsFor<T>(); // initialise static vector before AllocationCounter
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            InventoryWorld world(ctx);
            gLog.clear();
            HookedTables tables;
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(FactsFor<T>().size));
            std::memset(memory, 0, FactsFor<T>().size);
            Make<T>(ctx, route == Route::kOriginal, memory, 0);
            if (route == Route::kHooked) tables.PutInto(FactsFor<T>(), memory);
            fill(*reinterpret_cast<T *>(memory), world);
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
            const int64_t blocks = counter.Blocks();
            world.LogReferences();
            Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left (" + RouteName(route) + ")");
            if (route == Route::kOriginal) {
                original = gLog;
            } else {
                SameLogs(ctx, name + " deleting (" + RouteName(route) + ")", original, gLog);
            }
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and in
// which order. `state` logs the new object.
template <class T>
void CheckLifetime(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill,
                   const std::function<void(const T &)> &state, uint32_t argument = 0)
{
    FactsFor<T>(); // initialise static vector before AllocationCounter
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        InventoryWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        Make<T>(ctx, (way & 1) == 0, memory, argument);
        state(*reinterpret_cast<T *>(memory));
        fill(*reinterpret_cast<T *>(memory), world);
        gLogReleases = true;
        End<T>(ctx, (way & 2) == 0, memory);
        gLogReleases = false;
        const int64_t blocks = counter.Blocks();
        world.LogReferences();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left, way " + N(way));
        if (way == 0) {
            expected = gLog;
        } else {
            SameLogs(ctx, name + " lifetime, way " + N(way), expected, gLog);
        }
    }
}

// Gives a reference member an object of its own, named after it.
template <class I> void Fill(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = world.Make<Obj>(name).template As<I>();
}

inline std::string Names(std::initializer_list<const void *> objects)
{
    std::string line = "has";
    for (const void *object : objects) line += " " + NameOf(U(object));
    return line;
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    return message;
}

} // namespace invfx
