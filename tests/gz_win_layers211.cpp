// Differential tests for cGZWin's slot bodies above the leaves (src/gz/cGZWinSlots.size.cpp and, for slot 138,
// cGZWinSlots.cpp): messages and focus, child insertion and ordering, geometry, flags with side effects, drawing.
//
// The fixture (fakes, worlds, the comparison) is in gz_win_fixture.h. The window's own pointers that these bodies
// follow (parent, focus fallback, owner, buffer) are set to fakes, since the random body would crash them. The
// direct cGZWin callees below (0x9335b5, 0x933e31, 0x933f60, 0x930e20) and the graphics and framework getters are
// stood in for on both sides; other callees we replaced run as ours on our side and as the image's on the other,
// which both sides' logs then compare.
#include "gz_win_fixture.h"
#include "hooked_table.h"

namespace {

// mParent (+0x58), mUserData (+0x5c, the focus fallback), mOwner (+0x94, a pool window: slot 14 takes one argument
// like the owner's HandleOwnedMessage) and mBuffer (+0x80).
void SetPointers(World &w, std::mt19937 &rng)
{
    const uint32_t parent = PoolOrNull(rng);
    Set32(w.base, 0x58, parent);
    Set32(w.base, 0x5c, rng() % 3 == 0 ? parent : PoolOrNull(rng));
    Set32(w.base, 0x94, PoolOrNull(rng));
    Set32(w.base, 0x80, rng() % 3 ? Word(&gBuffer) : 0u);
}

// A message in the case's output area (so both sides pass the same normalised address).
void SetMessage(World &w, uint32_t id, std::mt19937 &rng)
{
    uint32_t words[4] = {id, static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng()), static_cast<uint32_t>(rng())};
    if (rng() % 2) words[1] = static_cast<uint32_t>(rng() % 4); // small words: pool-free window ids and flags
    std::memcpy(OutArea(w.base), words, sizeof(words));
}

uint32_t OutPtr(Side &s, int word = 0)
{
    return Word(OutArea(s.c) + 4 * word);
}

// The direct cGZWin callees stood in for: logged, with what the caller passes.
uint32_t gStandRet;

uint32_t __fastcall StandActiveChainOff(void *self, void *, uint32_t on) // 0x9335b5 (this, bool)
{
    gLog.push_back(0x9335b5u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back((on & 0xffu) != 0);
    return gStandRet;
}

void __fastcall StandFadeTo(void *self, void *, uint32_t alpha, uint32_t delay) // 0x933e31 (this, alpha, delay)
{
    gLog.push_back(0x933e31u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back(alpha & 0xffu);
    gLog.push_back(delay);
}

uint32_t __fastcall StandSetTimer(void *self, void *, uint32_t on) // 0x933f60 (this, bool)
{
    gLog.push_back(0x933f60u);
    gLog.push_back(Norm(Word(self)));
    gLog.push_back((on & 0xffu) != 0);
    return gStandRet;
}

void __fastcall StandDrawQueued(void *state, void *, uint32_t queuedBefore) // 0x930e20 (WinDrawState *, count)
{
    gLog.push_back(0x930e20u);
    gLog.push_back(Norm(Word(state)));
    gLog.push_back(queuedBefore);
}

// AcquireGraphicSystem: the image's is thiscall on the reference, ours a cdecl function taking it.
void *__fastcall StandAcquireImage(void *ref, void *)
{
    gLog.push_back(0xAC90u);
    *static_cast<void **>(ref) = gGraphicsPtr;
    return ref;
}

ScopedRef *__cdecl StandAcquireOurs(ScopedRef *ref)
{
    gLog.push_back(0xAC90u);
    ref->mObject = gGraphicsPtr;
    return ref;
}

void *gFrameworkPtr;

void *__cdecl StandFramework()
{
    gLog.push_back(0xF4A3u);
    return gFrameworkPtr;
}

// The flag tests' stand-ins, on both sides.
struct OriginalStands {
    shape::StandIn chain{0x9335b5u, &cGZWin::SetActiveInChildren, &StandActiveChainOff};
    shape::StandIn fade{0x933e31u, &cGZWin::FadeTo, &StandFadeTo};
    shape::StandIn timer{0x933f60u, &cGZWin::ApplyBufferTransparency, &StandSetTimer};
};

// A flags word with the bits these bodies test set at random.
uint32_t RandomFlags(std::mt19937 &rng)
{
    static const uint32_t kBits[] = {1, 2, 0x10, 0x20, 0x40, 0x80, 0x800, 0x2000, 0x10000, 0x20000, 0x80000,
                                     0x200000, 0x400000, 0x800000, 0x1000000, 0x2000000, 0x8000000};
    uint32_t flags = rng() % 4 == 0 ? static_cast<uint32_t>(rng()) : 0u;
    for (uint32_t bit : kBits)
        if (rng() % 2) flags |= bit;
    return flags;
}

// The fixture's IsFlagSet (slot 82) answers from the slot's result word: random flags for every window.
void RandomFlagResults(std::mt19937 &rng)
{
    gWinRet[82] = RandomFlags(rng);
    for (auto &p : gPool) p.ret[82] = RandomFlags(rng);
}

} // namespace

// ---- messages and focus ----

// 0x9328cd: the five words as a message on the stack, through slot 167.
DIFF_TEST(cGZWin_SendWindowMessage, 0x9328cd)
{
    static uint32_t a[5];
    Each(ctx, "SendWindowMessage", 0x9328cd, reinterpret_cast<void *>(&cGZWinAdapters::SendWindowMessage), kWord, 9201,
         [](World &, std::mt19937 &rng, int) {
             a[0] = Word(PoolWin(static_cast<int>(rng() % 8)));
             for (int i = 1; i < 5; ++i) a[i] = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2], a[3], a[4]); });
}

DIFF_TEST(cGZWin_SendMessageStruct, 0x9328ab)
{
    static uint32_t target;
    Each(ctx, "SendMessageStruct", 0x9328ab, reinterpret_cast<void *>(&cGZWinAdapters::SendMessageStruct), kBool, 9202,
         [](World &, std::mt19937 &rng, int) { target = Word(PoolWin(static_cast<int>(rng() % 8))); },
         [](void *fn, Side &s) { return Call(fn, s, target, Word(gMessage)); });
}

DIFF_TEST(cGZWin_HasCapture, 0x930f07)
{
    Each(ctx, "HasCapture", 0x930f07, MemberAddress(&cGZWin::HasCapture), kBool, 9203,
         [](World &, std::mt19937 &rng, int i) { gMgr.ret[29] = i % 2 ? kSelf : PoolOrNull(rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_ReleaseCapture, 0x930f61)
{
    Each(ctx, "ReleaseCapture", 0x930f61, MemberAddress(&cGZWin::ReleaseCapture), kBool, 9204, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_SetCapture, 0x930f6d)
{
    Each(ctx, "SetCapture", 0x930f6d, MemberAddress(&cGZWin::SetCapture), kBool, 9208, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_GetFocus, 0x931743)
{
    Each(ctx, "GetFocus", 0x931743, MemberAddress(&cGZWin::GetFocus), kPtr, 9205,
         [](World &, std::mt19937 &rng, int i) { gMgr.ret[37] = i % 2 ? kSelf : PoolOrNull(rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_GetCursorManager, 0x93169b)
{
    Each(ctx, "GetCursorManager", 0x93169b, MemberAddress(&cGZWin::GetCursorManager), kPtr, 9209,
         [](World &, std::mt19937 &rng, int) { gMgr.ret[33] = PoolOrNull(rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_TakeFocus, 0x932ee3)
{
    Each(ctx, "TakeFocus", 0x932ee3, MemberAddress(&cGZWin::TakeFocus), kVoid, 9206, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_SetFocusTo, 0x932ef2)
{
    static uint32_t arg;
    Each(ctx, "SetFocusTo", 0x932ef2, MemberAddress(&cGZWin::SetFocusTo), kBool, 9207,
         [](World &, std::mt19937 &rng, int) { arg = PoolOrNull(rng); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_DestroyFromMessage, 0x930f19)
{
    static uint32_t a[2];
    Each(ctx, "DestroyFromMessage", 0x930f19, MemberAddress(&cGZWin::DestroyFromMessage), kBool, 9208,
         [](World &, std::mt19937 &rng, int) { a[0] = PoolOrNull(rng), a[1] = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// ---- message dispatch ----

DIFF_TEST(cGZWin_DoMessage, 0x930c91)
{
    Each(ctx, "DoMessage", 0x930c91, reinterpret_cast<void *>(&cGZWinAdapters::DoMessage), kBool, 9209, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, Word(gMessage)); });
}

DIFF_TEST(cGZWin_OwnerHandles, 0x93018f)
{
    Each(ctx, "OwnerHandles", 0x93018f, reinterpret_cast<void *>(&cGZWinAdapters::OwnerHandles), kBool, 9210,
         [](World &w, std::mt19937 &rng, int) { SetPointers(w, rng); },
         [](void *fn, Side &s) { return Call(fn, s, Word(gMessage)); });
}

// 0x930a99: every handled id, and some that are not.
DIFF_TEST(cGZWin_HandleMessage, 0x930a99)
{
    Each(ctx, "HandleMessage", 0x930a99, reinterpret_cast<void *>(&cGZWinAdapters::HandleMessage), kBool, 9211,
         [](World &w, std::mt19937 &rng, int i) {
             static const uint32_t kIds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0xa, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x11,
                                             0x12, 0x13, 0x14, 0x15, 0x1b, 0x1c, 0x1d, 0x100};
             SetPointers(w, rng);
             SetMessage(w, i % 3 == 2 ? static_cast<uint32_t>(rng()) : kIds[i % 26], rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, OutPtr(s)); });
}

DIFF_TEST(cGZWin_OnFocusGained, 0x930f25)
{
    static uint32_t arg;
    Each(ctx, "OnFocusGained", 0x930f25, reinterpret_cast<void *>(&cGZWinAdapters::OnFocusGained), kBool, 9212,
         [](World &w, std::mt19937 &rng, int) {
             SetPointers(w, rng);
             arg = PoolOrNull(rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

// 0x932462: the children's answers (visible, flag 0x200000, under the point, enabled) vary per window; the message
// is rewritten in place by ScreenToWindow (the fake's offset).
DIFF_TEST(cGZWin_RouteMouseMessage, 0x932462)
{
    Each(ctx, "RouteMouseMessage", 0x932462, reinterpret_cast<void *>(&cGZWinAdapters::RouteMouseMessage), kBool, 9213,
         [](World &w, std::mt19937 &rng, int i) {
             static const uint32_t kIds[] = {7, 8, 9, 0xa, 0xd, 0xe};
             SetMessage(w, kIds[i % 6], rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             RandomFlagResults(rng);
             for (auto &p : gPool) {
                 p.ret[86] = rng() % 3 != 0;
                 p.ret[77] = rng() % 3 == 0;
                 p.ret[88] = rng() % 3 != 0;
             }
             gWinRet[86] = rng() % 4 != 0;
             gWinRet[88] = rng() % 4 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, OutPtr(s)); });
}

// ---- the child list ----

// 0x933c3c: a locked list is copied (each window referenced again) and the copy becomes the window's.
DIFF_TEST(cGZWin_WritableChildren, 0x933c3c)
{
    Each(ctx, "WritableChildren", 0x933c3c, MemberAddress(&cGZWin::WritableChildren), kIsList, 9214, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x9334c2: registered or not, present or not, a parent change and activation that may fail.
DIFF_TEST(cGZWin_InsertChild, 0x9334c2)
{
    static uint32_t arg;
    Each(ctx, "InsertChild", 0x9334c2, reinterpret_cast<void *>(&cGZWinAdapters::InsertChild), kBool, 9215,
         [](World &w, std::mt19937 &rng, int) {
             SetPointers(w, rng);
             RandomFlagResults(rng);
             arg = RandomPoolArg(rng);
             gMgr.ret[22] = rng() % 4 != 0;
             for (auto &p : gPool) p.ret[12] = rng() % 4 != 0, p.ret[4] = rng() % 4 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_RemoveChild, 0x93369f)
{
    static uint32_t arg;
    Each(ctx, "RemoveChild", 0x93369f, reinterpret_cast<void *>(&cGZWinAdapters::RemoveChild), kBool, 9216,
         [](World &w, std::mt19937 &rng, int) {
             arg = !w.children.empty() && rng() % 3 ? Word(w.children[rng() % w.children.size()]) : RandomPoolArg(rng);
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

// 0x933c85 (cdecl): the flag byte +0x8e set up a pool window's parent chain.
DIFF_TEST(cGZWin_MarkTreeDirty, 0x933c85)
{
    static uint32_t arg;
    Each(ctx, "MarkTreeDirty", 0x933c85, shape::CodeOf(&cGZWin::MarkTreeDirty), kVoid, 9217,
         [](World &, std::mt19937 &rng, int i) { arg = i % 5 == 0 ? 0u : Word(&gPool[rng() % 8]); },
         [](void *fn, Side &) {
             reinterpret_cast<void(__cdecl *)(uint32_t)>(fn)(arg);
             return 0u;
         });
}

DIFF_TEST(cGZWin_SetParent, 0x932ff7)
{
    static uint32_t arg;
    Each(ctx, "SetParent", 0x932ff7, reinterpret_cast<void *>(&cGZWinAdapters::SetParent), kBool, 9218,
         [](World &w, std::mt19937 &rng, int i) {
             SetPointers(w, rng);
             arg = PoolOrNull(rng);
             if (i % 4 == 0) std::memcpy(&arg, w.base.obj + 0x58, 4); // the same parent
             for (auto &p : gPool) p.ret[20] = rng() % 3 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_RemoveAndDestroyChild, 0x930627)
{
    static uint32_t arg;
    Each(ctx, "RemoveAndDestroyChild", 0x930627, reinterpret_cast<void *>(&cGZWinAdapters::RemoveAndDestroyChild), kBool, 9219,
         [](World &w, std::mt19937 &rng, int) {
             arg = !w.children.empty() && rng() % 3 ? Word(w.children[rng() % w.children.size()]) : RandomPoolArg(rng);
             gMgr.ret[22] = rng() % 3 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_BringToFront, 0x9325c5)
{
    Each(ctx, "BringToFront", 0x9325c5, reinterpret_cast<void *>(&cGZWinAdapters::BringToFront), kBool, 9220,
         [](World &w, std::mt19937 &rng, int) { SetPointers(w, rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_MoveToEnd, 0x9328fe)
{
    Each(ctx, "MoveToEnd", 0x9328fe, reinterpret_cast<void *>(&cGZWinAdapters::MoveToEnd), kBool, 9221,
         [](World &w, std::mt19937 &rng, int) { SetPointers(w, rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// A child argument: mostly one in the list (the first on some cases), else any pool window.
uint32_t ChildArg(World &w, std::mt19937 &rng)
{
    if (w.children.empty() || rng() % 4 == 0) return RandomPoolArg(rng);
    return Word(w.children[rng() % 3 == 0 ? 0 : rng() % w.children.size()]);
}

DIFF_TEST(cGZWin_BringChildToFront, 0x9308f9)
{
    static uint32_t arg;
    Each(ctx, "BringChildToFront", 0x9308f9, reinterpret_cast<void *>(&cGZWinAdapters::BringChildToFront), kBool, 9222,
         [](World &w, std::mt19937 &rng, int) {
             arg = ChildArg(w, rng);
             gMgr.ret[22] = rng() % 4 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
             RandomFlagResults(rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_MoveChildToEnd, 0x93087e)
{
    static uint32_t arg;
    Each(ctx, "MoveChildToEnd", 0x93087e, reinterpret_cast<void *>(&cGZWinAdapters::MoveChildToEnd), kBool, 9223,
         [](World &w, std::mt19937 &rng, int) {
             arg = ChildArg(w, rng);
             gMgr.ret[22] = rng() % 4 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
             gWinRet[25] = rng() % 4 != 0;
             RandomFlagResults(rng);
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_MoveChildTowardStart, 0x930828)
{
    static uint32_t arg;
    Each(ctx, "MoveChildTowardStart", 0x930828, reinterpret_cast<void *>(&cGZWinAdapters::MoveChildTowardStart), kBool, 9224,
         [](World &w, std::mt19937 &rng, int) {
             arg = ChildArg(w, rng);
             gMgr.ret[22] = rng() % 4 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_MoveChildTowardEnd, 0x9307d1)
{
    static uint32_t arg;
    Each(ctx, "MoveChildTowardEnd", 0x9307d1, reinterpret_cast<void *>(&cGZWinAdapters::MoveChildTowardEnd), kBool, 9225,
         [](World &w, std::mt19937 &rng, int) {
             arg = ChildArg(w, rng);
             gMgr.ret[22] = rng() % 4 != 0;
             if (arg == Word(&gRefs[0])) gMgr.ret[22] = 0; // not a window, so never registered
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

// 0x931c18, where slot 26 (0x931c10) goes: any of the parents, one that is none of them, or no window at all. Ours is
// what the hook row installs.
DIFF_TEST(cGZWin_IsDescendantOf, 0x931c18)
{
    static uint32_t arg;
    const HookSpec *const hook = hookedtable::HookAt(0x931c18);
    if (!hook) return ctx.Fail("no hook row");
    Each(ctx, "IsDescendantOf", 0x931c18, hook->replacement, kBool, 9225,
         [](World &, std::mt19937 &rng, int) { arg = PoolOrNull(rng); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_MoveNextTo, 0x931c72)
{
    static uint32_t a[2];
    Each(ctx, "MoveNextTo", 0x931c72, reinterpret_cast<void *>(&cGZWinAdapters::MoveNextTo), kBool, 9226,
         [](World &, std::mt19937 &rng, int i) { a[0] = PoolOrNull(rng), a[1] = static_cast<uint32_t>(i % 2); },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// 0x930753: HasChild (slot 25) answers from its result word; both found in the list, or the moves are no-ops.
DIFF_TEST(cGZWin_MoveChildNextTo, 0x930753)
{
    static uint32_t a[3];
    Each(ctx, "MoveChildNextTo", 0x930753, reinterpret_cast<void *>(&cGZWinAdapters::MoveChildNextTo), kBool, 9227,
         [](World &w, std::mt19937 &rng, int i) {
             if (w.children.empty()) w.children.push_back(PoolWin(static_cast<int>(rng() % 8)));
             a[0] = Word(w.children[rng() % w.children.size()]);
             a[1] = Word(w.children[rng() % w.children.size()]);
             a[2] = static_cast<uint32_t>(i % 2);
             gWinRet[25] = rng() % 5 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2]); });
}

DIFF_TEST(cGZWin_VisitChildren, 0x930cff)
{
    static uint32_t a[3];
    Each(ctx, "VisitChildren", 0x930cff, reinterpret_cast<void *>(&cGZWinAdapters::VisitChildren), kBool, 9228,
         [](World &, std::mt19937 &rng, int i) {
             a[0] = i % 2 ? 0x22ba0121u : static_cast<uint32_t>(rng());
             a[1] = i % 7 == 0 ? 0u : Word(shape::CodeOf(&FakeVisitor));
             a[2] = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2]); });
}

DIFF_TEST(cGZWin_GetChildInterface, 0x9311e3)
{
    static uint32_t a[2];
    Each(ctx, "GetChildInterface", 0x9311e3, reinterpret_cast<void *>(&cGZWinAdapters::GetChildInterface), kBool, 9229,
         [](World &, std::mt19937 &rng, int) { a[0] = static_cast<uint32_t>(rng()), a[1] = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], OutPtr(s)); });
}

DIFF_TEST(cGZWin_GetChildInterfaceRecursive, 0x93122d)
{
    static uint32_t a[2];
    Each(ctx, "GetChildInterfaceRecursive", 0x93122d, reinterpret_cast<void *>(&cGZWinAdapters::GetChildInterfaceRecursive), kBool, 9230,
         [](World &, std::mt19937 &rng, int) { a[0] = static_cast<uint32_t>(rng()), a[1] = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], OutPtr(s)); });
}

// ---- geometry ----

void RandomRect(World &w, std::mt19937 &rng)
{
    int32_t rect[4] = {Coord(rng), Coord(rng), Coord(rng), Coord(rng)};
    std::memcpy(OutArea(w.base), rect, sizeof(rect));
}

DIFF_TEST(cGZWin_SetAreaRect, 0x62ab36)
{
    Each(ctx, "SetAreaRect", 0x62ab36, reinterpret_cast<void *>(&cGZWinAdapters::SetAreaRect), kVoid, 9231,
         [](World &w, std::mt19937 &rng, int) { RandomRect(w, rng); },
         [](void *fn, Side &s) { return Call(fn, s, OutPtr(s)); });
}

// 0x932914: same size or not (a moved window keeps its size on some cases); the children's anchor flags vary.
DIFF_TEST(cGZWin_SetArea, 0x932914)
{
    static int32_t a[4];
    Each(ctx, "SetArea", 0x932914, reinterpret_cast<void *>(&cGZWinAdapters::SetArea), kVoid, 9232,
         [](World &w, std::mt19937 &rng, int i) {
             RandomArea(w, rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             RandomFlagResults(rng);
             for (auto &v : a) v = Coord(rng);
             if (i % 3 == 0) { // the same size, moved
                 int32_t area[4];
                 std::memcpy(area, w.base.obj + 0xc8, sizeof(area));
                 const int32_t dx = Coord(rng) / 8, dy = Coord(rng) / 8;
                 a[0] = area[0] + dx, a[1] = area[1] + dy, a[2] = area[2] + dx, a[3] = area[3] + dy;
             }
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2], a[3]); });
}

DIFF_TEST(cGZWin_SetAnchorArea, 0x932f82)
{
    Each(ctx, "SetAnchorArea", 0x932f82, reinterpret_cast<void *>(&cGZWinAdapters::SetAnchorArea), kVoid, 9233,
         [](World &w, std::mt19937 &rng, int) {
             RandomRect(w, rng);
             RandomArea(w, rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, OutPtr(s)); });
}

// 0x933d91: the area equal to the anchored one on some cases (no SetArea).
DIFF_TEST(cGZWin_ApplyAnchors, 0x933d91)
{
    Each(ctx, "ApplyAnchors", 0x933d91, MemberAddress(&cGZWin::ApplyAnchors), kVoid, 9234,
         [](World &w, std::mt19937 &rng, int i) {
             RandomArea(w, rng);
             for (uint32_t off = 0x14; off < 0x24; off += 4) Set32(w.base, off, static_cast<uint32_t>(Coord(rng)));
             Set32(w.base, 0xe8, i % 3 == 0 ? 0u : RandomFlags(rng));
             if (i % 3 == 0) std::memcpy(w.base.obj + 0xc8, w.base.obj + 0x14, 16);
             if (i % 6 == 0) gWinRet[11] = 0;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_FitToChildren, 0x9326b9)
{
    static uint32_t a[2];
    Each(ctx, "FitToChildren", 0x9326b9, reinterpret_cast<void *>(&cGZWinAdapters::FitToChildren), kVoid, 9235,
         [](World &, std::mt19937 &rng, int i) {
             a[0] = static_cast<uint32_t>(i % 2), a[1] = static_cast<uint32_t>(i / 2 % 2);
             for (auto &v : gAreaPtr) v = static_cast<int32_t>(rng() % 200) - 100;
             if (rng() % 2) gAreaPtr[2] = gAreaPtr[0] + static_cast<int32_t>(rng() % 150);
             if (rng() % 2) gAreaPtr[3] = gAreaPtr[1] + static_cast<int32_t>(rng() % 150);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

DIFF_TEST(cGZWin_ContainsScreenPoint, 0x931a81)
{
    static uint32_t a[2];
    Each(ctx, "ContainsScreenPoint", 0x931a81, reinterpret_cast<void *>(&cGZWinAdapters::ContainsScreenPoint), kBool, 9236,
         [](World &w, std::mt19937 &rng, int) {
             for (uint32_t off = 0x24; off < 0x34; off += 4) Set32(w.base, off, static_cast<uint32_t>(Coord(rng)));
             a[0] = static_cast<uint32_t>(Coord(rng)), a[1] = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

DIFF_TEST(cGZWin_UpdateLocalAreaInTree, 0x932a6d)
{
    Each(ctx, "UpdateLocalAreaInTree", 0x932a6d, reinterpret_cast<void *>(&cGZWinAdapters::UpdateLocalAreaInTree), kVoid, 9237, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x933c9e: the walk ends at a self-drawing window, a missing parent or a parent with a buffer.
DIFF_TEST(cGZWin_UpdateBufferArea, 0x933c9e)
{
    Each(ctx, "UpdateBufferArea", 0x933c9e, MemberAddress(&cGZWin::UpdateBufferArea), kBool, 9238,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             for (auto &v : gAreaPtr) v = Coord(rng) / 4;
             gWinRet[82] = rng() % 4 == 0 ? 0x8000000u : 0u;
             for (auto &p : gPool) {
                 p.ret[82] = rng() % 4 == 0 ? 0x8000000u : 0u;
                 if (rng() % 2) p.ret[114] = 0;
             }
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x931a9c: points inside and outside the size; flag 0x80 asks the children, flag 0x80000 the buffer's pixel.
DIFF_TEST(cGZWin_ContainsPoint, 0x931a9c)
{
    static uint32_t a[2];
    Each(ctx, "ContainsPoint", 0x931a9c, reinterpret_cast<void *>(&cGZWinAdapters::ContainsPoint), kBool, 9239,
         [](World &w, std::mt19937 &rng, int) {
             const int32_t left = Coord(rng) / 4, top = Coord(rng) / 4;
             const int32_t area[4] = {left, top, left + static_cast<int32_t>(rng() % 300),
                                      top + static_cast<int32_t>(rng() % 300)};
             std::memcpy(w.base.obj + 0xc8, area, sizeof(area));
             for (uint32_t off = 0x24; off < 0x34; off += 4) Set32(w.base, off, static_cast<uint32_t>(Coord(rng)));
             Set32(w.base, 0xe8, RandomFlags(rng));
             RandomFlagResults(rng);
             a[0] = rng() % 8 == 0 ? static_cast<uint32_t>(rng()) : static_cast<uint32_t>(rng() % 320);
             a[1] = rng() % 8 == 0 ? static_cast<uint32_t>(rng()) : static_cast<uint32_t>(rng() % 320);
             // The exact edges: the width and height themselves are outside, one less inside.
             const uint32_t width = static_cast<uint32_t>(area[2] - area[0]);
             const uint32_t height = static_cast<uint32_t>(area[3] - area[1]);
             switch (rng() % 6) {
             case 0: a[0] = width; break;
             case 1: a[0] = width - 1; break;
             case 2: a[1] = height; break;
             case 3: a[1] = height - 1; break;
             default: break;
             }
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// ---- redraw and flags ----

DIFF_TEST(cGZWin_Invalidate, 0x93186a)
{
    Each(ctx, "Invalidate", 0x93186a, reinterpret_cast<void *>(&cGZWinAdapters::Invalidate), kVoid, 9240,
         [](World &, std::mt19937 &rng, int) { RandomFlagResults(rng); },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_InvalidateParents, 0x931819)
{
    Each(ctx, "InvalidateParents", 0x931819, MemberAddress(&cGZWin::InvalidateParents), kVoid, 9241,
         [](World &, std::mt19937 &rng, int) {
             RandomFlagResults(rng);
             gWinRet[86] = rng() % 4 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x932c88: each mask with side effects, changing the flags or not; the focus, capture and mouse-over window are
// this window on some cases (the mouse-over window's parent chain reaching it on others).
DIFF_TEST(cGZWin_SetFlag, 0x932c88)
{
    static uint32_t a[2];
    OriginalStands stands;
    Each(ctx, "SetFlag", 0x932c88, reinterpret_cast<void *>(&cGZWinAdapters::SetFlag), kWord, 9242,
         [](World &w, std::mt19937 &rng, int i) {
             static const uint32_t kMasks[] = {1, 2, 0x20, 0x2000, 0x10000, 0x20000, 0x8000000, 4, 0x40};
             SetPointers(w, rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             RandomFlagResults(rng);
             a[0] = kMasks[i % 9];
             a[1] = rng() % 4 == 0 ? static_cast<uint32_t>(rng()) : static_cast<uint32_t>(i / 9 % 2);
             gMgr.ret[29] = rng() % 2 ? kSelf : PoolOrNull(rng);
             gMgr.ret[37] = rng() % 2 ? kSelf : PoolOrNull(rng);
             gMgr.ret[25] = rng() % 3 == 0 ? kSelf : PoolOrNull(rng);
             for (auto &p : gPool)
                 if (rng() % 4 == 0) p.ret[11] = kSelf;
             gWinRet[86] = rng() % 2;
             gStandRet = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// ---- drawing ----

DIFF_TEST(cGZWin_DrawTree, 0x931cfc)
{
    Each(ctx, "DrawTree", 0x931cfc, reinterpret_cast<void *>(&cGZWinAdapters::DrawTree), kBool, 9243, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x931ca0: the state in the output area; queued windows are drawn unless the parent draws into a buffer (its flag
// byte +0x8d, the pool window's slot-32 result byte 1).
DIFF_TEST(cGZWin_DrawTreeInto, 0x931ca0)
{
    shape::StandIn queued{0x930e20u, &cGZWin::WinDrawState::DrawQueuedFrom, &StandDrawQueued};
    Each(ctx, "DrawTreeInto", 0x931ca0, reinterpret_cast<void *>(&cGZWinAdapters::DrawTreeInto), kBool, 9244,
         [](World &w, std::mt19937 &rng, int) {
             SetPointers(w, rng);
             Set32(w.base, 0xe8, RandomFlags(rng));
             for (auto &p : gPool) p.ret[32] = rng() % 2 ? 0x100u : 0u;
             gWinRet[136] = rng() % 4 != 0;
             gWinRet[137] = rng() % 4 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, OutPtr(s)); });
}

// 0x932aa9: the window's own buffer, a parent's (up to a self-drawing one), or the graphics system's draw buffer;
// then the draw context through the buffer's interface.
DIFF_TEST(cGZWin_UpdateClip, 0x932aa9)
{
    shape::CodePatch acquireImage{0x7ae7f4u, shape::CodeOf(&StandAcquireImage)};
    shape::CodePatch acquireOurs{shape::CodeOf(&AcquireGraphicSystem), shape::CodeOf(&StandAcquireOurs)};
    Each(ctx, "UpdateClip", 0x932aa9, reinterpret_cast<void *>(&cGZWinAdapters::UpdateClip), kVoid, 9245,
         [](World &, std::mt19937 &rng, int) {
             RandomFlagResults(rng);
             if (rng() % 2) gWinRet[114] = 0;
             for (auto &p : gPool)
                 if (rng() % 2) p.ret[114] = 0;
             gGraphicsPtr = rng() % 4 ? &gGraphics : nullptr;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_UpdateClipInTree, 0x932ba1)
{
    Each(ctx, "UpdateClipInTree", 0x932ba1, reinterpret_cast<void *>(&cGZWinAdapters::UpdateClipInTree), kVoid, 9246, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x933b37: the buffer's transparency, its lock, the pixel and the colour format (formats 2, 6, 7, 9 and others).
DIFF_TEST(cGZWin_IsBufferPixelTransparent, 0x933b37)
{
    static uint32_t a[2];
    Each(ctx, "IsBufferPixelTransparent", 0x933b37, reinterpret_cast<void *>(&cGZWinAdapters::IsBufferPixelTransparent), kBool, 9247,
         [](World &w, std::mt19937 &rng, int) {
             static const uint32_t kFormats[] = {2, 6, 7, 9, 1, 3, 10};
             Set32(w.base, 0x80, rng() % 6 ? Word(&gBuffer) : 0u);
             Set32(w.base, 0xe8, RandomFlags(rng));
             gBuffer.ret[24] = rng() % 3 == 0;
             gBuffer.ret[6] = rng() % 4 != 0;
             gBuffer.ret[15] = kFormats[rng() % 7] | (static_cast<uint32_t>(rng() % 33) << 8);
             const uint32_t kPixels[] = {0, 0x8000, 0x7fff, 0xf000, 0x0fff, 0xff000000u, 0x00ffffffu};
             gBuffer.ret[21] = rng() % 3 ? kPixels[rng() % 7] : static_cast<uint32_t>(rng());
             a[0] = static_cast<uint32_t>(Coord(rng)), a[1] = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}

// 0x933728: an empty size, the draw system (from the framework) or the graphics system, an existing buffer or not,
// and Init failing.
DIFF_TEST(cGZWin_CreateBuffer, 0x933728)
{
    static uint32_t a[2];
    shape::StandIn framework{0x14323fu, &RZFramework, &StandFramework};
    shape::StandIn graphics{0x9c5a05u, &GetGraphicSystem, &FakeGraphics};
    Each(ctx, "CreateBuffer", 0x933728, reinterpret_cast<void *>(&cGZWinAdapters::CreateBuffer), kBool, 9248,
         [](World &w, std::mt19937 &rng, int) {
             Set32(w.base, 0x80, rng() % 2 ? Word(&gBuffer) : 0u);
             gFrameworkPtr = rng() % 3 ? &gFramework : nullptr;
             gGraphicsPtr = rng() % 4 ? &gGraphics : nullptr;
             a[0] = static_cast<uint32_t>(static_cast<int32_t>(rng() % 600) - 100);
             a[1] = static_cast<uint32_t>(static_cast<int32_t>(rng() % 600) - 100);
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1]); });
}
