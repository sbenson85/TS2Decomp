// Differential tests for the ui-game Layer-0 hub base classes (lane 261219at, U1a):
//   - cTSUIPropertyTable (src/ui/cTSUIPropertyTable.h, 0x24 bytes; +0 0xdf6ab4)
//   - cTSUCPState (src/ui/cTSUCPState.h, 0x14 bytes; +0 0xde7b7c, +8 0xde7b98)
//
// Our side constructs every class with our constructors and dispatches every slot through our compiler-emitted vtables
// (docs/standalone-shape.md); the original side runs the same calls through the game's vtables and the same heap.

#include "code_patch.h"
#include "difftest.h"
#include "ui_world_fx.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcBaseUIDialog.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <vector>

namespace hubbases_test {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIPropertyTable+0", cTSUIPropertyTable::kOriginalVTable, &cTSUIPropertyTable::OwnVTable},
    {"cTSUCPState+0", cTSUCPState::kOriginalVTable, &cTSUCPState::OwnVTable},
    {"cTSUCPState+8", cTSUCPState::kOriginalStateVTable, &cTSUCPState::OwnStateVTable},
    {"cTSWinProcBaseUIDialog+0", cTSWinProcBaseUIDialog::kOriginalVTable, &cTSWinProcBaseUIDialog::OwnVTable},
    {"cTSWinProcBaseObjectDialog+0", cTSWinProcBaseObjectDialog::kOriginalVTable, &cTSWinProcBaseObjectDialog::OwnVTable},
    {"cTSWinProcBaseObjectDialog+0xc", cTSWinProcBaseObjectDialog::kOriginalFaceVTable,
     &cTSWinProcBaseObjectDialog::OwnFaceVTable},
    {"cTSWinProcUCPSubPanel+0", cTSWinProcUCPSubPanel::kOriginalVTable, &cTSWinProcUCPSubPanel::OwnVTable},
    {"cTSWinProcUCPSubPanel+8", cTSWinProcUCPSubPanel::kOriginalFaceVTable, &cTSWinProcUCPSubPanel::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}

std::string Fmt(const char *tag, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s(%08x,%08x,%08x)", tag, a, b, c);
    return buf;
}

// One scripted run over a cTSUCPState reached through its two faces; the log is what both sides must agree on.
std::vector<std::string> DriveState(void *primary)
{
    std::vector<std::string> log;
    void *face = static_cast<uint8_t *>(primary) + 8;
    const uint32_t keys[] = {0x10u, 0x5u, 0xfffffff0u, 0x7777u};

    // Absent keys read false and leave the out value alone.
    for (uint32_t key : keys) {
        uint32_t u = 0xa5a5a5a5u;
        uint8_t b = 0xa5u;
        int32_t s = 0x5a5a5a5a;
        log.push_back(Fmt("getAbsent", key, CallSlot<bool>(face, 7, key, &u), u));
        log.push_back(Fmt("getAbsentB", key, CallSlot<bool>(face, 6, key, &b), b));
        log.push_back(Fmt("getAbsentS", key, CallSlot<bool>(face, 8, key, &s), uint32_t(s)));
    }

    log.push_back(Fmt("setU", 0x10u, CallSlot<bool>(face, 4, 0x10u, 0xdeadbeefu)));
    log.push_back(Fmt("setS", 0x5u, CallSlot<bool>(face, 5, 0x5u, int32_t(-42))));
    log.push_back(Fmt("setB", 0xfffffff0u, CallSlot<bool>(face, 3, 0xfffffff0u, uint8_t(1))));
    for (uint32_t key : keys) {
        uint32_t u = 0xa5a5a5a5u;
        uint8_t b = 0xa5u;
        int32_t s = 0x5a5a5a5a;
        const bool gu = CallSlot<bool>(face, 7, key, &u);
        const bool gb = CallSlot<bool>(face, 6, key, &b);
        const bool gs = CallSlot<bool>(face, 8, key, &s);
        log.push_back(Fmt("get", key, (gu ? 1u : 0u) | (gb ? 2u : 0u) | (gs ? 4u : 0u), u));
        log.push_back(Fmt("getBS", key, b, uint32_t(s)));
    }

    // Overwrite with another type, set more keys (the map grows past a rebalance), then read the survivors.
    log.push_back(Fmt("reset", 0x10u, CallSlot<bool>(face, 3, 0x10u, uint8_t(0))));
    for (uint32_t i = 0; i < 24; ++i) CallSlot<bool>(face, 4, 0x100u + i * 7u, i * 3u);
    for (uint32_t i = 0; i < 24; i += 5) {
        uint32_t u = 0;
        const bool ok = CallSlot<bool>(face, 7, 0x100u + i * 7u, &u);
        log.push_back(Fmt("grown", i, ok, u));
    }
    uint8_t b = 0xa5u;
    log.push_back(Fmt("afterReset", CallSlot<bool>(face, 6, 0x10u, &b), b));

    // Clear drops every value; later reads are absent and writes work again.
    CallSlot<void>(face, 9);
    uint32_t u = 7;
    log.push_back(Fmt("afterClear", CallSlot<bool>(face, 7, 0x100u, &u), u));
    log.push_back(Fmt("setAfterClear", CallSlot<bool>(face, 4, 0x100u, 99u)));
    log.push_back(Fmt("getAfterClear", CallSlot<bool>(face, 7, 0x100u, &u), u));

    // Refcounts through both faces, and QueryInterface across both.
    log.push_back(Fmt("addRef0", CallSlot<uint32_t>(primary, 1)));
    log.push_back(Fmt("addRef8", CallSlot<uint32_t>(face, 1)));
    log.push_back(Fmt("release8", CallSlot<uint32_t>(face, 2)));
    log.push_back(Fmt("refCount", CallSlot<uint32_t>(primary, 5)));
    log.push_back(Fmt("removeRef", CallSlot<uint32_t>(primary, 4)));
    CallSlot<uint32_t>(primary, 1); // a hold, so the QI releases below never reach zero
    const uint32_t iids[] = {1u, cITSUCPState::kIID, 0x12345678u};
    for (int f = 0; f < 2; ++f) {
        void *qiFace = f == 0 ? primary : face;
        log.push_back(Fmt("qiNull", uint32_t(f), CallSlot<bool>(qiFace, 0, cITSUCPState::kIID, static_cast<void **>(nullptr))));
        for (uint32_t iid : iids) {
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
            const bool ok = CallSlot<bool>(qiFace, 0, iid, &out);
            const uint32_t rel = ok ? uint32_t(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(primary))
                                    : (out == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au)) ? 0x5a5a5a5au : 0xffffffffu);
            log.push_back(Fmt("qi", uint32_t(f) << 16 | (iid & 0xffffu), ok, rel));
            if (ok) CallSlot<uint32_t>(out, 2);
        }
    }
    log.push_back(Fmt("finalRefs", ReadU32(primary, 4)));
    return log;
}

// The table's contents, as a sorted log (the object may be the game's or ours: the layouts are one).
void LogProperties(std::vector<std::string> &log, void *object, const char *tag)
{
    const auto *table = static_cast<const cTSUIPropertyTable *>(object);
    std::map<std::string, std::string> sorted;
    for (const auto &kv : table->mProperties) sorted[kv.first] = kv.second.ToChar();
    log.push_back(std::string(tag) + ":n=" + std::to_string(table->mProperties.size()));
    for (const auto &kv : sorted) log.push_back(kv.first + "=" + kv.second);
}

std::vector<std::string> DriveProperties(void *object)
{
    std::vector<std::string> log;
    CallSlot<void>(object, 1, static_cast<const char *>(nullptr), "x");
    CallSlot<void>(object, 1, "k", static_cast<const char *>(nullptr));
    CallSlot<void>(object, 1, static_cast<const char *>(nullptr), static_cast<const char *>(nullptr));
    LogProperties(log, object, "afterNulls");
    CallSlot<void>(object, 1, "alpha", "one");
    CallSlot<void>(object, 1, "", "empty key");
    CallSlot<void>(object, 1, "beta", "");
    CallSlot<void>(object, 1, "alpha", "a replacement long enough to leave the small-string buffer behind");
    LogProperties(log, object, "afterSets");
    char key[16];
    for (int i = 0; i < 40; ++i) { // past the first rehash
        std::snprintf(key, sizeof(key), "key%02d", i);
        CallSlot<void>(object, 1, static_cast<const char *>(key), i % 2 ? "odd" : "an even value, past sso");
    }
    LogProperties(log, object, "afterGrow");
    return log;
}

} // namespace hubbases_test

using namespace hubbases_test;
using uiworld::Fake;

DIFF_TEST(TSUCPState_LifecycleAndSlots, 0x671b29)
{
    // Also covers: 0x671d64, 0x671f42, 0x6729fe, 0x672a3b, 0x67281e, 0x672b6b, 0x672b45, 0x672b1f, 0x6727fa,
    // 0x6727d6, 0x6727b2, 0x672076.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    long long blocks[2]{}, bytes[2]{};
    size_t allocs[2]{}, frees[2]{};
    for (int side = 0; side < 2; ++side) {
        difftest::AllocationCounter count;
        void *primary = nullptr;
        if (side == 0) {
            primary = GameNew(cTSUCPState::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x671b29)(primary);
        } else {
            primary = static_cast<void *>(new cTSUCPState());
        }
        if (!vtpair::IsTableOf(ReadU32(primary, 0), side ? vtpair::Side::Ours : vtpair::Side::Original,
                               cTSUCPState::kOriginalVTable) ||
            !vtpair::IsTableOf(ReadU32(primary, 8), side ? vtpair::Side::Ours : vtpair::Side::Original,
                               cTSUCPState::kOriginalStateVTable)) {
            ctx.Fail("cTSUCPState constructor vtable words (side %d)", side);
            return;
        }
        if (ReadU32(primary, 4) != 0 || ReadU32(primary, 0xc) == 0 || ReadU32(primary, 0x10) != 0) {
            ctx.Fail("cTSUCPState constructor fields (side %d): refs=%u size=%u", side, ReadU32(primary, 4),
                     ReadU32(primary, 0x10));
            return;
        }
        logs[side] = DriveState(primary);
        // The deleting destructor (flags 1) releases every node and the head, then the object.
        CallSlot<void *>(primary, 3, 1u);
        count.Stop();
        blocks[side] = count.Blocks();
        bytes[side] = count.Bytes();
        allocs[side] = count.Allocations();
        frees[side] = count.Frees();
    }
    if (logs[0] != logs[1]) {
        for (size_t i = 0; i < logs[0].size() && i < logs[1].size(); ++i) {
            if (logs[0][i] != logs[1][i]) {
                ctx.Fail("cTSUCPState trace differs at %zu: orig=%s ours=%s", i, logs[0][i].c_str(), logs[1][i].c_str());
                return;
            }
        }
        ctx.Fail("cTSUCPState trace length: orig=%zu ours=%zu", logs[0].size(), logs[1].size());
        return;
    }
    // The trace log's own strings stay counted on both sides; what the object leaves must be equal.
    if (blocks[0] != blocks[1]) {
        ctx.Fail("cTSUCPState leaks: orig=%lld ours=%lld blocks", blocks[0], blocks[1]);
        return;
    }
    if (allocs[0] != allocs[1] || frees[0] != frees[1] || bytes[0] != bytes[1]) {
        ctx.Fail("cTSUCPState heap traffic: orig %zu/%zu ours %zu/%zu", allocs[0], frees[0], allocs[1], frees[1]);
    }
}

// The populated map crosses the allocator boundary both ways: built by one side and destroyed by the other.
DIFF_TEST(TSUCPState_PopulatedAcrossSides, 0x671d64)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    for (int builtBy = 0; builtBy < 2; ++builtBy) {
        difftest::AllocationCounter count;
        void *primary = nullptr;
        if (builtBy == 0) {
            primary = GameNew(cTSUCPState::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x671b29)(primary);
        } else {
            primary = static_cast<void *>(new cTSUCPState());
        }
        void *face = static_cast<uint8_t *>(primary) + 8;
        for (uint32_t i = 0; i < 40; ++i) {
            if (i % 3 == 0) CallSlot<bool>(face, 4, i * 11u, i);
            else if (i % 3 == 1) CallSlot<bool>(face, 5, i * 11u, int32_t(-int32_t(i)));
            else CallSlot<bool>(face, 3, i * 11u, uint8_t(i & 1u));
        }
        uint32_t u = 0;
        if (!CallSlot<bool>(face, 7, 33u, &u) || u != 3u) {
            ctx.Fail("cTSUCPState populated read-back (built by %d): u=%u", builtBy, u);
            return;
        }
        if (builtBy == 0) {
            // The original-built object is taken over by our class (our vtables) and destroyed by our destructor.
            const void *vt0 = cTSUCPState::OwnVTable();
            const void *vt8 = cTSUCPState::OwnStateVTable();
            std::memcpy(primary, &vt0, 4);
            std::memcpy(static_cast<uint8_t *>(primary) + 8, &vt8, 4);
            CallSlot<void *>(primary, 3, 1u);
            count.Stop();
            if (count.Blocks() != 0) {
                ctx.Fail("cTSUCPState original-built, ours-destroyed leaked %lld blocks", count.Blocks());
                return;
            }
            continue;
        }
        // Destroy the ours-built object through the original deleting destructor body (0x671f42).
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x671f42)(primary, 1u);
        count.Stop();
        if (count.Blocks() != 0) {
            ctx.Fail("cTSUCPState cross-side destroy leaked %lld blocks (built by %d)", count.Blocks(), builtBy);
            return;
        }
    }
}

DIFF_TEST(TSUIPropertyTable_LifecycleAndSetProperty, 0x744927)
{
    // Also covers: 0x744954, 0x744973, 0x744eb8.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    long long blocks[2]{};
    size_t allocs[2]{}, frees[2]{};
    for (int side = 0; side < 2; ++side) {
        difftest::AllocationCounter count;
        void *object = nullptr;
        if (side == 0) {
            object = GameNew(cTSUIPropertyTable::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x744927)(object);
        } else {
            object = static_cast<void *>(new cTSUIPropertyTable());
        }
        if (!vtpair::IsTableOf(ReadU32(object, 0), side ? vtpair::Side::Ours : vtpair::Side::Original,
                               cTSUIPropertyTable::kOriginalVTable)) {
            ctx.Fail("cTSUIPropertyTable constructor vtable word (side %d)", side);
            return;
        }
        logs[side] = DriveProperties(object);
        CallSlot<void *>(object, 0, 1u); // the deleting destructor frees the nodes, the buckets and the object
        count.Stop();
        blocks[side] = count.Blocks();
        allocs[side] = count.Allocations();
        frees[side] = count.Frees();
    }
    if (logs[0] != logs[1]) {
        for (size_t i = 0; i < logs[0].size() && i < logs[1].size(); ++i)
            if (logs[0][i] != logs[1][i]) {
                ctx.Fail("cTSUIPropertyTable trace differs at %zu: orig=%s ours=%s", i, logs[0][i].c_str(),
                         logs[1][i].c_str());
                return;
            }
        ctx.Fail("cTSUIPropertyTable trace length: orig=%zu ours=%zu", logs[0].size(), logs[1].size());
        return;
    }
    // Narrowed: the blocks left must match; the allocation traffic need not (the original builds a temporary string for
    // each value, ours assigns the text in place), only the final state and the heap coming back whole.
    if (blocks[0] != blocks[1])
        ctx.Fail("cTSUIPropertyTable heap: blocks left %lld/%lld (allocs %zu/%zu, frees %zu/%zu)", blocks[0], blocks[1],
                 allocs[0], allocs[1], frees[0], frees[1]);
}

// A table on the stack: the destructor body 0x744954 runs on either side's population, and the heap comes back whole.
DIFF_TEST(TSUIPropertyTable_DestructorAcrossSides, 0x744954)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    for (int builtBy = 0; builtBy < 2; ++builtBy) {
        for (int destroyedBy = 0; destroyedBy < 2; ++destroyedBy) {
            alignas(8) uint8_t buffer[cTSUIPropertyTable::kSize];
            difftest::AllocationCounter count;
            if (builtBy == 0) ctx.Original<void *(__thiscall *)(void *)>(0x744927)(buffer);
            else ::new (buffer) cTSUIPropertyTable();
            for (int i = 0; i < 20; ++i) {
                char key[16];
                std::snprintf(key, sizeof(key), "k%d", i);
                static_cast<cTSUIPropertyTable *>(static_cast<void *>(buffer))->SetProperty(key, "a value past the small string");
            }
            if (destroyedBy == 0) ctx.Original<void(__thiscall *)(void *)>(0x744954)(buffer);
            else static_cast<cTSUIPropertyTable *>(static_cast<void *>(buffer))->~cTSUIPropertyTable();
            count.Stop();
            if (count.Blocks() != 0)
                ctx.Fail("cTSUIPropertyTable built by %d, destroyed by %d: %lld blocks left", builtBy, destroyedBy,
                         count.Blocks());
        }
    }
}

// ---- the window procedures (cTSWinProcBaseDialog and the three classes under it) ----

namespace hubbases_test {

// What the abstract game classes need to be built here: slot 25 (the script instance) is the derived classes' own.
class TestUIDialog : public cTSWinProcBaseUIDialog {
public:
    uint32_t GetScriptInstance() override { return 0; }
};
class TestObjectDialog : public cTSWinProcBaseObjectDialog {
public:
    uint32_t GetScriptInstance() override { return 0; }
};

// The words of an object after its vtable, with the world's fakes named (addresses differ between runs and sides).
// The word at +0x10 holds a byte field (the constructors write one byte, the padding after it is left as it was).
std::string Dump(const uiworld::World &world, const void *object, size_t size, size_t skipFaceAt = 0,
                 bool byteAt10 = false)
{
    std::string text;
    for (size_t off = 4; off < size; off += 4) {
        if (off == skipFaceAt) continue; // a second face's vtable word: the game's on one side, ours on the other
        uint32_t word = ReadU32(object, off);
        if (off == 0x10 && byteAt10) word &= 0xff;
        const std::string name = world.Name(reinterpret_cast<const void *>(static_cast<uintptr_t>(word)));
        char buf[40];
        if (word != 0 && name != "<ptr>") std::snprintf(buf, sizeof(buf), " +%zx=%s", off, name.c_str());
        else std::snprintf(buf, sizeof(buf), " +%zx=%x", off, word);
        text += buf;
    }
    return text;
}

void Note(const std::string &line) { cc_test::cfx::Log(line); }

std::string B(bool v) { return v ? "true" : "false"; }

// The two sides' logs must be equal line for line.
bool SameLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &orig,
              const std::vector<std::string> &ours)
{
    for (size_t i = 0; i < orig.size() && i < ours.size(); ++i)
        if (orig[i] != ours[i]) {
            ctx.Fail("%s differs at %zu: orig=[%s] ours=[%s]", what, i, orig[i].c_str(), ours[i].c_str());
            return false;
        }
    if (orig.size() != ours.size()) {
        ctx.Fail("%s log length: orig=%zu ours=%zu", what, orig.size(), ours.size());
        return false;
    }
    return true;
}

} // namespace hubbases_test

DIFF_TEST(TSWinProcBaseUIDialog_SlotsAndLifecycle, 0x7baa07)
{
    // Also covers: 0x7b2617, 0x7b264c, 0x7b2630, 0x7b24f0, 0x7b2526, 0x7b2517, 0x6c9659, 0x6c969d.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    uiworld::World world(ctx);

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        world.ResetRefs();
        cc_test::cfx::gLog.clear();
        void *dlg = nullptr;
        if (side == 0) {
            dlg = GameNew(cTSWinProcBaseUIDialog::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x7baa07)(dlg);
        } else {
            dlg = static_cast<void *>(new TestUIDialog());
        }
        // Ours is a TestUIDialog (the class is abstract: slot 29 is the script instance), so its word is the test
        // subclass's table; only the game's own constructor result is the base table.
        if (side == 0 && !vtpair::IsTableOf(ReadU32(dlg, 0), vtpair::Side::Original,
                                            cTSWinProcBaseUIDialog::kOriginalVTable)) {
            ctx.Fail("cTSWinProcBaseUIDialog constructor vtable word (side %d)", side);
            return;
        }
        Note("ctor:" + Dump(world, dlg, cTSWinProcBaseUIDialog::kSize, 0, true));
        WindowMessage message{};
        auto *win = static_cast<ifaces::cIGZWin *>(world.window.get());

        // slot 6 keeps the window (counted); a null one is refused; slot 7 lets go.
        Note("keep=" + B(CallSlot<bool>(dlg, 6, win, &message)));
        Note("dump:" + Dump(world, dlg, cTSWinProcBaseUIDialog::kSize, 0, true));
        Note("keepAgain=" + B(CallSlot<bool>(dlg, 6, win, &message)));
        Note("keepNull=" + B(CallSlot<bool>(dlg, 6, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        Note("dump:" + Dump(world, dlg, cTSWinProcBaseUIDialog::kSize, 0, true));
        Note("keepBack=" + B(CallSlot<bool>(dlg, 6, win, &message)));

        // slot 13: only the pick command, and its param1 chooses slot 27 or 28 (slot 26).
        for (uint32_t id : {0u, cTSWinProcBaseDialog::kCommandPickWindow}) {
            for (uint32_t param : {0u, cTSWinProcBaseDialog::kCommandShown, cTSWinProcBaseDialog::kCommandHidden, 0x33333333u}) {
                message.param1 = static_cast<int32_t>(id);
                message.param2 = static_cast<int32_t>(param);
                Note("command(" + Fmt("", id, param) + ")=" + B(CallSlot<bool>(dlg, 13, win, &message)));
            }
        }
        Note("id26(shown)=" + B(CallSlot<bool>(dlg, 26, cTSWinProcBaseDialog::kCommandShown)));
        Note("id26(hidden)=" + B(CallSlot<bool>(dlg, 26, cTSWinProcBaseDialog::kCommandHidden)));
        Note("id26(other)=" + B(CallSlot<bool>(dlg, 26, 7u)));
        Note("slot27=" + B(CallSlot<bool>(dlg, 27)));
        Note("slot28=" + B(CallSlot<bool>(dlg, 28)));
        CallSlot<void>(dlg, 29); // the base body is a bare return: the value left in eax means nothing

        Note("lose=" + B(CallSlot<bool>(dlg, 7, win, &message)));
        Note("dump:" + Dump(world, dlg, cTSWinProcBaseUIDialog::kSize, 0, true));
        // A held window, destroyed with the dialog: the deleting destructor lets it go.
        CallSlot<bool>(dlg, 6, win, &message);
        // The second held object (+0xc) is let go as well: put one there for the destructor to release.
        std::memcpy(static_cast<uint8_t *>(dlg) + 0xc, &win, sizeof win);
        CallSlot<void *>(dlg, 5, 1u);
        logs[side] = cc_test::cfx::gLog;
    }
    SameLogs(ctx, "cTSWinProcBaseUIDialog", logs[0], logs[1]);
}

DIFF_TEST(TSWinProcBaseObjectDialog_SlotsAndShow, 0x7c37dc)
{
    // Also covers: 0x7c3826, 0x7c39a8, 0x7c3995, 0x7c38c5, 0x7c3a08, 0x7c3a16, 0x7c3a77, 0x7c3857, 0x7c3a00, 0x7c386b.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    uiworld::World world(ctx);
    world.table.On(uiworld::slot::kTableFindObject, 1, [](void *, const uint32_t *a) {
        Note("table.FindObject(" + std::to_string(int16_t(a[0])) + ")");
        return 0x0badc0deu;
    });
    Fake handle("handle");
    auto handleRefs = uiworld::CountRefs(handle);
    handle.On(12, 0, [](void *, const uint32_t *) { return 0x1234u; });
    world.all.push_back(&handle);

    std::vector<std::string> logs[2];
    {
        // (Without a window manager the original's own service helper dereferences null: not a state the game reaches.)
        for (int side = 0; side < 2; ++side) {
            world.ResetRefs();
            handleRefs->Reset();
            cc_test::cfx::gLog.clear();
            void *dlg = nullptr;
            if (side == 0) {
                dlg = GameNew(cTSWinProcBaseObjectDialog::kSize);
                ctx.Original<void *(__thiscall *)(void *)>(0x7c37dc)(dlg);
            } else {
                dlg = static_cast<void *>(static_cast<cTSWinProcBaseDialog *>(new TestObjectDialog()));
            }
            void *face = static_cast<uint8_t *>(dlg) + 0xc;
            if (side == 1 && (static_cast<cITSObjectDialog *>(static_cast<TestObjectDialog *>(
                                  static_cast<cTSWinProcBaseDialog *>(dlg))) != face)) {
                ctx.Fail("cTSWinProcBaseObjectDialog face is not at +0xc");
                return;
            }
            Note("ctor:" + Dump(world, dlg, cTSWinProcBaseObjectDialog::kSize, 0xc, true));
            CallSlot<uint32_t>(dlg, 1); // a reference of the test's: the probes' Release never frees the object
            WindowMessage message{};
            auto *win = static_cast<ifaces::cIGZWin *>(world.window.get());

            Note("state=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            Note("target=" + std::to_string(CallSlot<uint32_t>(face, 12)));
            // QueryInterface: the object-dialog iid answers the face and counts; any other goes to the window proc's.
            for (uint32_t iid : {cITSObjectDialog::kIID, 0x1u, 0x5386d516u}) {
                void *out = nullptr;
                const bool found = CallSlot<bool>(face, 0, iid, &out);
                Note("qi(" + Fmt("", iid) + ")=" + B(found) + " at=" + std::to_string(found ? reinterpret_cast<intptr_t>(out) -
                                                                                     reinterpret_cast<intptr_t>(dlg) : 0) +
                     " refs=" + std::to_string(ReadU32(dlg, 4)));
                if (found) CallSlot<uint32_t>(face, 2);
            }
            // Nothing is bound without a target (the throw itself is not reachable with the imports trapped).
            CallSlot<void>(face, 5, 0x77u); // SetTarget
            Note("afterTarget:" + Dump(world, dlg, cTSWinProcBaseObjectDialog::kSize, 0xc, true));
            CallSlot<void>(face, 6, static_cast<void *>(nullptr), 0u); // Bind(null)
            CallSlot<void>(face, 6, handle.get(), 0u);
            Note("afterBind:" + Dump(world, dlg, cTSWinProcBaseObjectDialog::kSize, 0xc, true));

            // Show with the window held runs modal (without one it would load the dialog's script, which needs the
            // whole script loader: that path belongs to the loader's tests).
            CallSlot<bool>(dlg, 6, win, &message);
            Note("show=" + B(CallSlot<bool>(face, 8)));
            Note("afterShow:" + Dump(world, dlg, cTSWinProcBaseObjectDialog::kSize, 0xc, true));
            reinterpret_cast<uint8_t *>(dlg)[0x10] = 1; // busy: Show is refused and clears it
            Note("showBusy=" + B(CallSlot<bool>(face, 8)));
            Note("afterBusy:" + Dump(world, dlg, cTSWinProcBaseObjectDialog::kSize, 0xc, true));

            Note("slot27=" + B(CallSlot<bool>(dlg, 27)));
            Note("state27=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            Note("slot28=" + B(CallSlot<bool>(dlg, 28)));
            Note("state28=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            // Both SetTarget and Bind return the state to idle: they are called from a dirty state, not the fresh one.
            CallSlot<void>(face, 5, 0x78u);
            Note("targetFromCommand=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            CallSlot<bool>(dlg, 28);
            CallSlot<void>(face, 6, static_cast<void *>(nullptr), 0u);
            Note("bindFromCommand=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            Note("slot29=" + B(CallSlot<bool>(dlg, 29))); // a window is held: nothing to load
            CallSlot<void>(face, 10);
            Note("closed=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            CallSlot<void>(face, 9); // Accept
            Note("accepted=" + std::to_string(CallSlot<uint32_t>(face, 7)));
            // GetName's original keeps a function-local static behind the thread-safe-init guard, which reads the
            // game's thread-local index: it cannot run in this harness. Ours is checked on its own: one empty
            // string, the same each time.
            if (side == 1) {
                void *name = CallSlot<void *>(face, 11);
                if (name == nullptr || name != CallSlot<void *>(face, 11) || !static_cast<cRZString *>(name)->IsEmpty()) {
                    ctx.Fail("cTSWinProcBaseObjectDialog::GetName is not one empty string");
                    return;
                }
            }
            CallSlot<void *>(dlg, 5, 1u);
            logs[side] = cc_test::cfx::gLog;
        }
        if (!SameLogs(ctx, "cTSWinProcBaseObjectDialog", logs[0], logs[1]))
            return;
    }
}

void __fastcall RecordPanelSlot4(void *) { Note("panel.slot4"); }
void __fastcall RecordPanelSlot9(void *, void *, uint32_t shown) { Note("panel.slot9(" + std::to_string(shown) + ")"); }

DIFF_TEST(TSWinProcUCPSubPanel_SlotsAndLifecycle, 0x671ce6)
{
    // Also covers: 0x671e9b, 0x67382b, 0x67434e, 0x672d26, 0x6729ec.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    uiworld::World world(ctx);
    bool visible = false;
    auto &window = world.window;
    window.On(uiworld::slot::kWinIsVisible, 0, [&visible](void *, const uint32_t *) { return visible ? 1u : 0u; });
    window.On(uiworld::slot::kWinSetVisible, 1, [&visible](void *, const uint32_t *a) {
        Note("window.SetVisible(" + std::to_string(a[0]) + ")");
        visible = a[0] != 0;
        return 0u;
    });
    window.On(uiworld::slot::kWinHide, 0, [&visible](void *, const uint32_t *) {
        Note("window.Hide");
        visible = false;
        return 0u;
    });
    Fake other("other");
    uiworld::CountRefs(other);
    world.all.push_back(&other);

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        cc_test::cfx::gLog.clear();
        visible = false;
        void *panel = nullptr;
        if (side == 0) {
            panel = GameNew(cTSWinProcUCPSubPanel::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x671ce6)(panel);
        } else {
            panel = static_cast<void *>(static_cast<cRZWinProc4 *>(new cTSWinProcUCPSubPanel()));
        }
        void *face = static_cast<uint8_t *>(panel) + 8;
        Note("ctor:" + Dump(world, panel, cTSWinProcUCPSubPanel::kSize, 8));
        CallSlot<uint32_t>(panel, 1); // a reference of the test's: the probes' Release never frees the object
        WindowMessage message{};
        auto *win = static_cast<ifaces::cIGZWin *>(world.window.get());

        Note("slot6=" + B(CallSlot<bool>(panel, 6, win, &message)));
        Note("dump:" + Dump(world, panel, cTSWinProcUCPSubPanel::kSize, 8));
        Note("slot6null=" + B(CallSlot<bool>(panel, 6, static_cast<ifaces::cIGZWin *>(nullptr), &message)));
        Note("dump:" + Dump(world, panel, cTSWinProcUCPSubPanel::kSize, 8));
        // QueryInterface from the face.
        for (uint32_t iid : {cITSWinProcUCPSubPanel::kIID, 0x1u}) {
            void *out = nullptr;
            const bool found = CallSlot<bool>(face, 0, iid, &out);
            Note("qi(" + Fmt("", iid) + ")=" + B(found) + " at=" + std::to_string(reinterpret_cast<intptr_t>(out) -
                                                                                 reinterpret_cast<intptr_t>(panel)) +
                 " refs=" + std::to_string(ReadU32(panel, 4)));
            if (found) CallSlot<uint32_t>(face, 2);
        }
        // Shown with no window: nothing; then with the window held. Replace face slots 4 and 9 with recorders on both
        // sides so SetShown's virtual dispatch to UnidentifiedPanel4 (when shown) and UnidentifiedPanel9(shown) is
        // observed directly.
        void *const savedFaceVt = *reinterpret_cast<void **>(face);
        void *faceVt[16];
        std::memcpy(faceVt, savedFaceVt, sizeof(faceVt));
        faceVt[4] = reinterpret_cast<void *>(&RecordPanelSlot4);
        faceVt[9] = reinterpret_cast<void *>(&RecordPanelSlot9);
        *reinterpret_cast<void **>(face) = faceVt;
        CallSlot<void>(face, 7, uint32_t(1)); // SetShown(true)
        Note("shownNoWindow=" + B(CallSlot<bool>(face, 8)));
        CallSlot<void *>(face, 14, win); // SetSecond
        Note("second=" + world.Name(CallSlot<void *>(face, 15)));
        Note("isShown0=" + B(CallSlot<bool>(face, 8)));
        CallSlot<void>(face, 7, uint32_t(1));
        Note("isShown1=" + B(CallSlot<bool>(face, 8)));
        CallSlot<void>(face, 7, uint32_t(0));
        Note("isShown2=" + B(CallSlot<bool>(face, 8)));
        *reinterpret_cast<void **>(face) = savedFaceVt;
        Note("slot11=" + B(CallSlot<bool>(face, 11, 5u))); // returns false in al only: the rest of eax is left over
        CallSlot<void *>(face, 6, other.get()); // SetFirst
        Note("dump:" + Dump(world, panel, cTSWinProcUCPSubPanel::kSize, 8));
        Note("slot7=" + B(CallSlot<bool>(panel, 7, win, &message))); // lets go of both
        Note("dump:" + Dump(world, panel, cTSWinProcUCPSubPanel::kSize, 8));
        CallSlot<void *>(face, 14, win);
        CallSlot<void *>(face, 6, other.get());
        CallSlot<void *>(panel, 5, 1u); // the deleting destructor: both go
        logs[side] = cc_test::cfx::gLog;
    }
    SameLogs(ctx, "cTSWinProcUCPSubPanel", logs[0], logs[1]);
}
