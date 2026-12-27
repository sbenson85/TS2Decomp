// Differential test of the image's out-of-line cRZAutoRefCount<T>::operator= (0x257cb0, lane 261126f;
// src/gz/cRZAutoRefCount.h). Held objects are fakes whose slot 1 (AddRef) and slot 2 (Release) log the object and what
// the holder holds at that moment, so the order of the count, the store and the release is compared. Cases: assigned to
// itself, the same pointer, null to object, object to null, null to null, one object to another, and a Release that
// throws (the store is already made; the original has no frame of its own and the exception passes through).
#include "difftest.h"
#include "gz/cRZAutoRefCount.h"

#include <vector>

namespace {

struct Event {
    int slot;
    const void *self;
    const void *held; // the holder's word when the slot ran
    bool operator==(const Event &o) const { return slot == o.slot && self == o.self && held == o.held; }
};

std::vector<Event> gEvents;
void **gHolder = nullptr;      // the holder being assigned
const void *gThrower = nullptr; // Release of this object throws

uint32_t __fastcall FakeAddRef(void *self, void *)
{
    gEvents.push_back({1, self, *gHolder});
    return 0x11;
}

uint32_t __fastcall FakeRelease(void *self, void *)
{
    gEvents.push_back({2, self, *gHolder});
    if (self == gThrower) throw 0x257cb0;
    return 0x22;
}

void *gVTable[3];

struct FakeObject {
    void **vtable;
    uint32_t pad;
};

FakeObject gA{}, gB{};

struct Outcome {
    void *returned;
    void *held;
    void *otherHeld;
    bool threw;
    std::vector<Event> events;
};

using Holder = cRZAutoRefCount<cIGZUnknown>;
static_assert(sizeof(Holder) == 4);

template <class Run> Outcome RunSide(void *start, void *other, bool self, Run run)
{
    // Both holders live in a two-word block so the test can set their words directly.
    alignas(4) void *words[2] = {start, other};
    gHolder = &words[0];
    gEvents.clear();
    Outcome out{};
    try {
        out.returned = run(&words[0], self ? &words[0] : &words[1]);
    } catch (int) {
        out.threw = true;
    }
    out.held = words[0];
    out.otherHeld = words[1];
    out.events = gEvents;
    // Make the result relative so the two sides' stack blocks compare.
    if (out.returned == &words[0]) out.returned = reinterpret_cast<void *>(1);
    words[0] = words[1] = nullptr; // nothing to release: the holders are plain words
    return out;
}

} // namespace

DIFF_TEST(RZAutoRefCount_Assign, 0x257cb0)
{
    gVTable[0] = nullptr;
    gVTable[1] = reinterpret_cast<void *>(&FakeAddRef);
    gVTable[2] = reinterpret_cast<void *>(&FakeRelease);
    gA.vtable = gB.vtable = gVTable;
    using Fn = void *(__fastcall *)(void *self, void *edx, const void *other);
    Fn original = ctx.Original<Fn>(0x257cb0);
    struct Case {
        const char *what;
        void *start, *other;
        bool self;
        const void *thrower;
    };
    const Case cases[] = {
        {"self, held", &gA, &gB, true, nullptr},
        {"self, null", nullptr, &gB, true, nullptr},
        {"same pointer", &gA, &gA, false, nullptr},
        {"null to object", nullptr, &gA, false, nullptr},
        {"object to null", &gA, nullptr, false, nullptr},
        {"null to null", nullptr, nullptr, false, nullptr},
        {"object to other", &gA, &gB, false, nullptr},
        {"other to object", &gB, &gA, false, nullptr},
        {"old release throws", &gA, &gB, false, &gA},
        {"new addref, old release throws", &gB, &gA, false, &gB},
    };
    for (const Case &c : cases) {
        gThrower = c.thrower;
        const Outcome a = RunSide(c.start, c.other, c.self, [&](void **holder, void **other) {
            return original(holder, nullptr, other);
        });
        const Outcome b = RunSide(c.start, c.other, c.self, [&](void **holder, void **other) -> void * {
            Holder &h = *reinterpret_cast<Holder *>(holder);
            return &(h = *reinterpret_cast<const Holder *>(other));
        });
        ++ctx.cases;
        if (a.returned != b.returned || a.held != b.held || a.otherHeld != b.otherHeld || a.threw != b.threw || !(a.events == b.events))
            ctx.Fail("%s: original returned %p held %p other %p threw %d (%zu events); ours %p %p %p %d (%zu events)", c.what, a.returned,
                     a.held, a.otherHeld, a.threw, a.events.size(), b.returned, b.held, b.otherHeld, b.threw, b.events.size());
    }
    gThrower = nullptr;
}
