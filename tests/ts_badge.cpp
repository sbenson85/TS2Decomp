// Differential tests for a Sim's talent badges (src/ts/cTSBadge.h):
//   - cTSBadge (0x18 bytes, vtables 0xdd83b0, +8 0xdd83cc), its factory and the list of badge objects
//   - CollectBadges and CollectBadgesOf, the badges in a neighbour's inventory
//
// Every case runs on an object the original made, on what our hook rows make, and on the latter with the image's tables
// and the hook rows in them. Folded slots, reached through the vtables: 0x147a30, 0x46390, 0x57cc90, 0x145770.
#include "ui_live_panel_fx.h"

#include "ts/cTSBadge.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

using namespace livefx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSBadge+0", cTSBadge::kOriginalVTable, &cTSBadge::OwnVTable},
    {"cTSBadge+8", cTSBadge::kOriginalFaceVTable, &cTSBadge::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kGuids[] = {0x505fdc28, 0x705fdc8f, 0x905fdbb5, 0x505fdbc6, 0xb05fdc1b, 0x105fdc52,
                               0xd05fdb91, 0x1215a8c1, 0x12297157, 0xf3d9b8da, 0xd3db2a27};
constexpr uint32_t kOtherGuids[] = {0, 1, 0x505fdc27, 0xf087ac5c, 0xffffffff};
constexpr uint16_t kProgress[] = {0, 1, 332, 333, 665, 666, 998, 999, 1000, 0x7fff, 0x8000, 0xffff};

struct BadgeStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    svcfx::AllocatorScope allocator;
};

// An inventory's entry (cITSInventoryToken): the progress is its first property.
struct Entry : Obj {
    uint32_t guid;
    uint16_t progress;
    Entry(uint32_t itsGuid, uint16_t itsProgress) : Obj("entry" + X(itsGuid)), guid(itsGuid), progress(itsProgress)
    {
        Get<6>(guid);
        On<21, 1>([this](const uint32_t *a) {
            if (static_cast<int16_t>(a[0]) != 0) std::abort();
            return 0x5a5a0000u | progress; // only the low half is the answer
        });
    }
};

struct BadgeWorld : World {
    Obj inventoryObj{"inventory"}, neighbor{"neighbor"};
    Obj *inventoryAnswer = &inventoryObj;
    std::vector<Entry *> entries;
    // What the inventory's iterators point to: the entries, the token, and the ends of both lists. An entry at the end is
    // there to be seen when the end is taken for one.
    Entry pastEnd{kGuids[0], 999};
    Obj *slots[16] = {}, *tokens[2] = {};
    bool hasToken = false;
    uint32_t neighborId = 0x5a5a0021;

    explicit BadgeWorld(difftest::Context &ctx) : World(ctx)
    {
        for (Obj *&slot : slots) slot = &pastEnd;
        neighborhood.On<39, 1>([this](const uint32_t *a) { return a[0] == 0x21 ? U(inventoryAnswer) : 0u; });
        neighbor.Get<8>(neighborId);
        inventoryObj.On<25, 7>([this](const uint32_t *a) {
            Log("FindToken(" + X(a[1]) + "," + N(static_cast<int16_t>(a[2])) + "," + N(a[3] & 0xffff) + "," +
                N(a[4] & 0xffff) + "," + N(a[5] & 0xff) + "," + N(static_cast<int16_t>(a[6])) + ")");
            return Hand(a[0], &tokens[hasToken ? 0 : 1]);
        });
        inventoryObj.On<29, 1>([this](const uint32_t *a) { return Hand(a[0], &tokens[1]); });
        inventoryObj.On<37, 3>([this](const uint32_t *a) {
            if ((a[2] & 0xffff) != 0) std::abort();
            if (std::find(std::begin(kGuids), std::end(kGuids), a[1]) == std::end(kGuids)) Log("FindEntry of no badge");
            size_t i = 0;
            while (i < entries.size() && entries[i]->guid != a[1]) ++i;
            return Hand(a[0], &slots[i]);
        });
        inventoryObj.On<43, 1>([this](const uint32_t *a) { return Hand(a[0], &slots[entries.size()]); });
        for (const uint32_t guid : kGuids) AddDefinition(guid);
        watched.push_back(&inventoryObj);
        watched.push_back(&neighbor);
        watched.push_back(&pastEnd);
    }
    static uint32_t Hand(uint32_t out, Obj **iterator)
    {
        Put(out, iterator);
        return out;
    }
    void AddDefinition(uint32_t guid)
    {
        Record &record = AddRecord(guid, "definition" + X(guid), kSourceGroup);
        record.On<49, 1>([&record](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("name of " + record.name));
            return 0xabcdef01u;
        });
        record.On<53, 1>([&record](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("text of " + record.name));
            return 0xabcdef00u; // only al is the answer
        });
    }
    Entry &AddEntry(uint32_t guid, uint16_t progress)
    {
        Entry &entry = Make<Entry>(guid, progress);
        difftest::NotCounted quiet;
        entries.push_back(&entry);
        slots[entries.size() - 1] = &entry;
        return entry;
    }
};

// A badge's words but its tables, with the definition by its name.
std::string TextOf(const void *badge)
{
    if (!badge) return "none";
    return "references " + N(vtpair::WordAt(badge, 4)) + ", guid " + X(vtpair::WordAt(badge, 0xc)) + ", level " +
           N(static_cast<int32_t>(vtpair::WordAt(badge, 0x10))) + ", definition " + NameOf(vtpair::WordAt(badge, 0x14));
}

// A badge on one of the routes.
class Badge {
public:
    Badge(difftest::Context &ctx, Route itsRoute, Obj *entry, int32_t extraLevels) : route(itsRoute), mCtx(ctx)
    {
        std::memset(mMemory, 0xcd, sizeof mMemory);
        ++ctx.cases;
        if (CallRva<void *>(ctx, route, 0x5b0ca0, mMemory, entry, extraLevels) != mMemory)
            ctx.Fail("0x5b0ca0 (%s): does not return the badge", RouteName(route));
        ++ctx.cases;
        const auto side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!vtpair::IsTableOf(vtpair::WordAt(mMemory, 0), side, cTSBadge::kOriginalVTable) ||
            !vtpair::IsTableOf(vtpair::WordAt(mMemory, 8), side, cTSBadge::kOriginalFaceVTable))
            ctx.Fail("0x5b0ca0 (%s): not the badge's tables", RouteName(route));
        if (route != Route::kHooked) return;
        const uint32_t words[] = {mTable.Word(), mFace.Word()};
        std::memcpy(mMemory, &words[0], 4);
        std::memcpy(mMemory + 8, &words[1], 4);
    }
    ~Badge() { CallSlot<void *>(mMemory, 3, 0); }
    Badge(const Badge &) = delete;
    Badge &operator=(const Badge &) = delete;

    void *get() { return mMemory; }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory + 8, slot, a...); }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(cTSBadge)];
    hookedtable::HookedTable mTable{cTSBadge::kOriginalVTable, 6}, mFace{cTSBadge::kOriginalFaceVTable, 11};
};

// Runs the scenario in a world of its own on every route; the original's log must hold `expected`.
template <class Scenario>
void CompareRoutes(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    std::vector<std::string> original;
    for (const Route route : kRoutes) {
        BadgeWorld world(ctx);
        difftest::AllocationCounter counter;
        scenario(route, world);
        const int64_t blocks = counter.Blocks();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
        world.LogReferences();
        if (route != Route::kOriginal) {
            SameLogs(ctx, what + " (" + RouteName(route) + ")", original, gLog);
            continue;
        }
        original = gLog;
        bool found = false;
        for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
        ++ctx.cases;
        if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
    }
}

} // namespace

DIFF_TEST(TSBadge_IsBadgeGuid, 0x5b0ff0)
{
    for (const Route route : {Route::kOriginal, Route::kHooked}) {
        for (const uint32_t guid : kGuids) {
            ++ctx.cases;
            if ((CallFree<uint32_t>(ctx, route, 0x5b0ff0, guid) & 0xff) != 1)
                ctx.Fail("0x5b0ff0 (%s): 0x%x is none", RouteName(route), guid);
        }
        for (const uint32_t guid : kOtherGuids) {
            ++ctx.cases;
            if ((CallFree<uint32_t>(ctx, route, 0x5b0ff0, guid) & 0xff) != 0)
                ctx.Fail("0x5b0ff0 (%s): 0x%x is one", RouteName(route), guid);
        }
    }
    int kinds = 0;
    for (; kinds < cTSBadge::kKinds; ++kinds) {
        ++ctx.cases;
        if (cTSBadge::GuidOfKind(kinds) != kGuids[kinds]) ctx.Fail("kind %d", kinds);
    }
    ++ctx.cases;
    if (cTSBadge::GuidOfKind(-1) != 0 || cTSBadge::GuidOfKind(kinds) != 0) ctx.Fail("a guid for no kind");
}

DIFF_TEST(TSBadge_Slots, 0x5b0ca0) // and 0x5b0e80, 0x5b1090, 0x5b0fc0, 0x5b0f90, 0x5b0e10, 0x5b0e60
{
    BadgeStands stands;
    CompareRoutes(ctx, "levels", "level 3, definition definition0x505fdc28", [&](Route route, BadgeWorld &world) {
        for (const uint16_t progress : kProgress) {
            for (const int32_t extra : {0, 1, 2, -1, 0x5a5a0001}) {
                Entry &entry = world.Make<Entry>(kGuids[0], progress);
                Badge badge(ctx, route, &entry, extra);
                Log(N(progress) + "+" + X(extra) + ": " + TextOf(badge.get()));
            }
        }
    });
    CompareRoutes(ctx, "guids", "guid 0xd3db2a27, level 2", [&](Route route, BadgeWorld &world) {
        world.records[kGuids[3]] = nullptr;
        for (const uint32_t guid : kGuids) {
            Badge badge(ctx, route, &world.Make<Entry>(guid, uint16_t{700}), 0);
            Log(TextOf(badge.get()));
        }
        for (const uint32_t guid : kOtherGuids) {
            Badge badge(ctx, route, &world.Make<Entry>(guid, uint16_t{700}), 0);
            Log(TextOf(badge.get()));
        }
        Badge badge(ctx, route, nullptr, 1);
        Log(TextOf(badge.get()));
    });
    CompareRoutes(ctx, "slots", "name of definition0x705fdc8f", [&](Route route, BadgeWorld &world) {
        for (Entry *entry : {&world.Make<Entry>(kGuids[1], uint16_t{400}), static_cast<Entry *>(nullptr)}) {
            Badge badge(ctx, route, entry, 0);
            cRZString name("kept"), text("kept");
            const bool named = badge.Call<bool>(5, static_cast<cIGZString *>(&name));
            const bool described = badge.Call<bool>(6, static_cast<cIGZString *>(&text));
            Log(X(badge.Call<uint32_t>(3)) + ", level " + N(badge.Call<int32_t>(4)) + ", name " + N(named) + " " +
                name.ToChar() + ", text " + N(described) + " " + text.ToChar() + ", known " + N(badge.Call<bool>(7)) +
                ", definition " + NameOf(badge.Call<uint32_t>(10)));
            CallSlot<uint32_t>(badge.get(), 1); // never down to none: that deletes it
            for (const bool face : {false, true}) {
                void *const from = static_cast<uint8_t *>(badge.get()) + (face ? 8 : 0);
                for (const uint32_t iid : {1u, cITSBadge::kIid, 0x507354dfu}) {
                    void *out = &world;
                    const bool found = CallSlot<bool>(from, 0, iid, &out);
                    Log(X(iid) + ": " + N(found) + (found ? " +" + X(U(out) - U(badge.get())) : std::string()) +
                        ", then " + N(CallSlot<uint32_t>(from, 1)) + ", " + N(CallSlot<uint32_t>(from, 2)));
                }
                Log("nowhere " + N(CallSlot<bool>(from, 0, cITSBadge::kIid, static_cast<void **>(nullptr))));
            }
        }
    });
    CompareRoutes(ctx, "comparison", "same 1, not 0", [&](Route route, BadgeWorld &world) {
        const struct {
            uint32_t guid;
            uint16_t progress;
        } kinds[] = {{kGuids[0], 400}, {kGuids[0], 500}, {kGuids[0], 700}, {kGuids[1], 400}, {1, 400}};
        for (const auto &a : kinds) {
            for (const auto &b : kinds) {
                Badge one(ctx, route, &world.Make<Entry>(a.guid, a.progress), 0);
                Badge two(ctx, route, &world.Make<Entry>(b.guid, b.progress), 0);
                void *const other = static_cast<uint8_t *>(two.get()) + 8;
                Log("same " + N(one.Call<bool>(8, other)) + ", not " + N(one.Call<bool>(9, other)));
            }
        }
    });
    CompareRoutes(ctx, "deleting destructor", "deleted 1, definition's references 0", [&](Route route, BadgeWorld &world) {
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            Entry &entry = world.Make<Entry>(kGuids[2], uint16_t{700});
            void *const block = ::operator new(sizeof(cTSBadge));
            CallRva<void *>(ctx, route, 0x5b0ca0, block, &entry, 0);
            hookedtable::HookedTable table(cTSBadge::kOriginalVTable, 6);
            const uint32_t word = table.Word();
            if (route == Route::kHooked) std::memcpy(block, &word, sizeof word);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            const bool same = CallSlot<void *>(block, 3, flags) == block;
            deletes.End();
            const bool isDeleted = deletes.Count() == 1 && deletes.Is(0, block, sizeof(cTSBadge));
            Log("flags " + N(flags) + ": " + N(same) + ", deleted " + N(isDeleted) + ", definition's references " +
                N(world.records[kGuids[2]]->refs));
            deletes.Release();
            if (!isDeleted) ::operator delete(block);
        }
    });
}

DIFF_TEST(TSBadge_Create, 0x5b0ef0)
{
    BadgeStands stands;
    CompareRoutes(ctx, "factory", "level 2", [&](Route route, BadgeWorld &world) {
        const auto make = [&](Entry *entry, int32_t extra) {
            auto *const face = CallFree<uint8_t *>(ctx, route, 0x5b0ef0, entry, extra);
            uint8_t *const badge = face ? face - 8 : nullptr;
            Log(TextOf(badge));
            if (!badge) return;
            ++ctx.cases;
            if (!vtpair::IsTableOf(vtpair::WordAt(badge),
                                   route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours,
                                   cTSBadge::kOriginalVTable))
                ctx.Fail("0x5b0ef0 (%s): no badge", RouteName(route));
            CallSlot<uint32_t>(face, 1);
            Log("released, " + N(CallSlot<uint32_t>(face, 2)));
        };
        make(nullptr, 0);
        for (const uint32_t guid : kGuids) make(&world.Make<Entry>(guid, uint16_t{350}), 1);
        for (const uint32_t guid : kOtherGuids) make(&world.Make<Entry>(guid, uint16_t{350}), 1);
        make(&world.Make<Entry>(kGuids[4], uint16_t{0}), -1);
    });
}

DIFF_TEST(TSBadge_Collect, 0x54c610) // and 0x54c7e0
{
    BadgeStands stands;
    using Tweak = void (*)(BadgeWorld &);
    const auto compare = [&](const char *what, const char *expected, Tweak tweak) {
        for (const bool earnedOnly : {false, true}) {
            for (const bool ofNeighbor : {false, true}) {
                CompareRoutes(ctx, what, expected, [&](Route route, BadgeWorld &world) {
                    tweak(world);
                    BadgeList badges;
                    badges.push_back(cRZAutoRefCount<cITSBadge>()); // what is in the list stays
                    if (ofNeighbor) CallFree<void>(ctx, route, 0x54c7e0, &world.neighbor, &badges, earnedOnly);
                    else CallFree<void>(ctx, route, 0x54c610, 0x21u, &badges, earnedOnly);
                    Log(N(static_cast<int32_t>(badges.size())) + " badges");
                    for (const auto &badge : badges)
                        Log(badge ? TextOf(reinterpret_cast<const uint8_t *>(badge.Get()) - 8) : "the first");
                });
            }
        }
    };
    const Tweak some = [](BadgeWorld &world) {
        const uint16_t progress[] = {0, 333, 999, 700, 10, 332};
        for (int i = 5; i >= 0; --i) world.AddEntry(kGuids[i * 2], progress[i]);
    };
    compare("some badges", "level 3, definition definition0xb05fdc1b", some);
    compare("a level better", "level 1, definition definition0x505fdc28", [](BadgeWorld &world) {
        world.hasToken = true;
        for (const uint32_t guid : kGuids) world.AddEntry(guid, 10);
        world.AddEntry(kGuids[0], 999); // the first one counts
    });
    compare("all the levels", "level 3, definition definition0xd3db2a27", [](BadgeWorld &world) {
        const uint16_t progress[] = {0, 333, 666, 999, 998, 665, 332, 1000, 1, 334, 0xffff};
        for (int i = 0; i < cTSBadge::kKinds; ++i) world.AddEntry(kGuids[i], progress[i]);
    });
    compare("an object the game does not have", "level 2, definition definition0x905fdbb5", [](BadgeWorld &world) {
        world.records[kGuids[1]] = nullptr;
        world.AddEntry(kGuids[1], 700);
        world.AddEntry(kGuids[2], 700);
    });
    compare("no entries", "1 badges", [](BadgeWorld &world) { world.hasToken = true; });
    compare("no inventory", "1 badges", [](BadgeWorld &world) { world.inventoryAnswer = nullptr; });
    compare("no neighborhood", "1 badges", [](BadgeWorld &world) { world.neighborhoodObj = nullptr; });
    compare("no globals", "1 badges",
            [](BadgeWorld &world) { world.cells.Set(0x10cc288, nullptr), world.cells.Set(0x10c9378, nullptr); });
    CompareRoutes(ctx, "no neighbour", "1 badges", [&](Route route, BadgeWorld &) {
        BadgeList badges;
        badges.push_back(cRZAutoRefCount<cITSBadge>());
        CallFree<void>(ctx, route, 0x54c7e0, static_cast<void *>(nullptr), &badges, false);
        Log(N(static_cast<int32_t>(badges.size())) + " badges");
    });
}
