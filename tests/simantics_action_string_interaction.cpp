// Differential tests for what the MakeActionString primitive offers while an interaction's check tree runs
// (src/simantics/ActionStringInteraction.h, lane 261217p): SetCheckedInteractionParameters 0x4529d0 and
// AddActionStringInteraction 0x4526a0.
//
// Every object is a recording fake (tests/ts_services_fixture.h): the framework (slot 3 GetClassObject hands out a counted
// interaction or table entry by class id), the checked interaction (global 0x10da968, also null: only the fake it would be
// copied to sees it), the created interaction (its name logged by content, its four arguments a real array), the created
// entry, the person, the person's object and the simulation service (cache 0x10cc290; slot 63 gives the entry under check).
// The menu's sim and list (globals 0x10da960 / 0x10da964) and the person's two search lists are each there or not; the lists
// are real vectors in the game's allocator, empty, full (push_back grows them) or with room. The flags are passed as whole
// dwords with random upper bytes: only the low byte is the argument.
//
// Compared: every call with its arguments, in order; the created interaction's arguments; the three lists' elements and
// capacity; every fake's reference count.
#include "difftest.h"
#include "ts_services_fixture.h"

#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "simantics/ActionStringInteraction.h"
#include "simantics/ServiceRefVector.h"

#include <cstdint>
#include <iterator>
#include <random>
#include <utility>

namespace {
using namespace svcfx;

constexpr uint32_t kMenuSimCell = 0x10da960, kMenuListCell = 0x10da964, kCheckedCell = 0x10da968, kSimServiceCell = 0x10cc290;

enum : unsigned { kFramework, kChecked, kOtherChecked, kInteraction, kEntry, kPerson, kObject, kService, kCheckedEntry, kMenuSim, kElements };
enum : uint32_t { evText = 0x100, evByte, evWord };

int16_t gArguments[4];
Globals *gGlobals; // the running test's, for a fake that changes a global during the call

// GetClassObject(class, interface, out): a counted interaction or table entry.
uint32_t CreateObject(Obj *, uint32_t *args)
{
    Obj &made = args[0] == 0xfc5ecc3d ? F(kInteraction) : F(kEntry);
    ++made.refs;
    void *const out = reinterpret_cast<void *>(args[2]);
    *static_cast<void **>(out) = &made;
    return 1;
}
uint32_t LogName(Obj *, uint32_t *args)
{
    const auto *name = reinterpret_cast<const cIGZString *>(args[0]);
    Ev(evText);
    Ev(name->Strlen());
    for (uint32_t i = 0; i < name->Strlen(); ++i) Ev(uint8_t(name->Data()[i]));
    return 0;
}
// A bool argument: one byte of the pushed dword, logged as it is (2 is not 1).
uint32_t LogByte(Obj *, uint32_t *args)
{
    Ev(evByte);
    Ev(args[0] & 0xff);
    return 0;
}
// An int16 argument.
uint32_t LogWord(Obj *, uint32_t *args)
{
    Ev(evWord);
    Ev(args[0] & 0xffff);
    return 0;
}

// A list with `count` counted elements and room for `capacity`, in the game's allocator.
struct List {
    ServiceRefVector vector{};
    List(unsigned count, unsigned capacity)
    {
        if (!capacity) return;
        vector.mFirst = static_cast<void **>(RZMemory::Malloc(capacity * sizeof(void *)));
        vector.mLast = vector.mFirst + count;
        vector.mEnd = vector.mFirst + capacity;
        for (unsigned i = 0; i < count; ++i) {
            Obj &element = F(kElements + i % 3);
            ++element.refs;
            vector.mFirst[i] = &element;
        }
    }
    ~List()
    {
        if (vector.mFirst) RZMemory::Free(vector.mFirst);
    }
    List(const List &) = delete;
    List &operator=(const List &) = delete;

    void Capture(Blob &b) const
    {
        b.push_back(vector.Size());
        b.push_back(uint32_t(vector.mEnd - vector.mFirst));
        for (void **p = vector.mFirst; p != vector.mLast; ++p) b.push_back(Norm(P(*p)));
    }
};

const char *const kNames[] = {"", "x", "Play Chess", "fifteen letters", "sixteen letters!",
                              "Ask the neighbour about the weather, then about lunch"};
constexpr int16_t kAttributes[] = {0, 1, -1, 0x7fff, -0x8000, 0x1234};

Blob RunAdd(difftest::Context &ctx, uint32_t seed, bool original, Globals &globals)
{
    std::mt19937 r(seed * 2654435761u + 11);
    ResetAll();
    F(kFramework).Set(3, "ddx", 0, &CreateObject); // the out pointer is the caller's stack

    Obj &made = F(kInteraction);
    made.Set(9, "p", 1);
    made.Set(40, "x", 0, &LogByte);
    made.Set(42, "x", 0, &LogByte);
    made.Set(26, "x", 0, &LogName);
    made.Set(15, "", gArguments);
    made.Set(38, "x", 0, &LogByte);
    made.Set(58, "x", 0, &LogByte);
    made.Set(60, "x", 0, &LogByte);
    made.Set(75, "x", 0, &LogWord);
    F(kEntry).Set(7, "p");
    F(kService).Set(63, "", &F(kCheckedEntry));

    // The upper half of the attribute's register is not its value.
    const uint32_t attribute = uint16_t(kAttributes[r() % std::size(kAttributes)]) | (r() & 0xffff) << 16;
    F(kObject).Set(13, "d", attribute);

    const auto makeList = [&r] {
        const unsigned count = r() % 5;
        return std::pair<unsigned, unsigned>(count, count + (r() % 2 ? 0 : 1 + r() % 3));
    };
    const auto menu = makeList(), first = makeList(), second = makeList();
    List menuList(menu.first, menu.second), interactions(first.first, first.second), entries(second.first, second.second);

    Obj &person = F(kPerson);
    person.Set(8, "", &F(kObject));
    person.Set(60, "", r() % 4 ? &interactions.vector : nullptr);
    person.Set(61, "", r() % 4 ? &entries.vector : nullptr);

    const bool noMenu = r() % 2;
    globals.Set(kMenuSimCell, !noMenu && r() % 5 ? &F(kMenuSim) : nullptr);
    globals.Set(kMenuListCell, r() % 5 ? &menuList.vector : nullptr);
    globals.Set(kCheckedCell, r() % 6 ? &F(kChecked) : nullptr);
    globals.Set(kSimServiceCell, &F(kService));

    uint16_t arguments[4];
    for (uint16_t &argument : arguments) argument = uint16_t(r());
    for (int16_t &argument : gArguments) argument = 0x5a5a;
    const uint32_t flag12 = r() % 2 | (r() & 0xffffff) << 8, flag13 = r() % 2 | (r() & 0xffffff) << 8;
    const char *name = kNames[r() % std::size(kNames)];

    // Both sides are called through a signature with dword flags on purpose: a bool argument is pushed as a dword of which
    // the callee may only use the low byte, and this passes garbage in the upper bytes, which a bool parameter could not.
    using Fn = void(__cdecl *)(const char *, const uint16_t *, void *, uint32_t, uint32_t);
    const Fn add = original ? ctx.Original<Fn>(0x4526a0) : reinterpret_cast<Fn>(&AddActionStringInteraction);
    add(name, arguments, &person, flag12, flag13);

    Blob b = gEv;
    for (int16_t argument : gArguments) b.push_back(uint16_t(argument));
    menuList.Capture(b);
    interactions.Capture(b);
    entries.Capture(b);
    CaptureFakes(b);
    return b;
}

// SetGroupObject switching the checked interaction under the caller: the global is read again for the parameters.
uint32_t SwitchChecked(Obj *, uint32_t *)
{
    gGlobals->Set(kCheckedCell, &F(kOtherChecked));
    return 0;
}

Blob RunSet(difftest::Context &ctx, uint32_t seed, bool original, Globals &globals)
{
    std::mt19937 r(seed * 2246822519u + 5);
    ResetAll();
    const bool switches = r() % 4 == 0;
    F(kChecked).Set(65, "p", 0, switches ? &SwitchChecked : nullptr);
    F(kChecked).Set(72, "dd");
    F(kOtherChecked).Set(72, "dd");
    globals.Set(kCheckedCell, &F(kChecked));
    gGlobals = &globals;

    constexpr uint32_t kIds[] = {0, 1, 0x100, 0x80000000, 0xffffffff};
    constexpr int32_t kAmounts[] = {0, 1, -1, 2, 0x100, INT32_MIN, INT32_MAX};
    const uint32_t id = r() % 2 ? 0 : kIds[r() % std::size(kIds)];
    const int32_t amount = kAmounts[r() % std::size(kAmounts)];
    void *const groupObject = r() % 3 ? &F(kObject) : nullptr;

    using Fn = void(__cdecl *)(uint32_t, int32_t, void *);
    (original ? ctx.Original<Fn>(0x4529d0) : &SetCheckedInteractionParameters)(id, amount, groupObject);
    Blob b = gEv;
    CaptureFakes(b);
    return b;
}
} // namespace

DIFF_TEST(ActionString_SetCheckedInteractionParameters, 0x4529d0)
{
    Globals globals;
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        const Blob original = RunSet(ctx, seed, true, globals), ours = RunSet(ctx, seed, false, globals);
        if (!Same(ctx, original, ours, "SetCheckedInteractionParameters", seed)) return;
    }
}

DIFF_TEST(ActionString_AddInteraction, 0x4526a0)
{
    gFrameworkIndex = kFramework;
    AllocatorScope allocator;
    Globals globals;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        const Blob original = RunAdd(ctx, seed, true, globals), ours = RunAdd(ctx, seed, false, globals);
        if (!Same(ctx, original, ours, "AddActionStringInteraction", seed)) return;
    }
}
