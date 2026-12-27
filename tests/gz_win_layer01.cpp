// Differential tests for cGZWin's leaf and first-level slot bodies (src/gz/cGZWinSlots.size.cpp): the child walks,
// geometry, colours, properties and message hooks.
//
// The fixture (fakes, worlds, the comparison) is in gz_win_fixture.h.
#include "gz_win_fixture.h"

// ---- reference counting and the manager ----

// 0x932619: the count above 1 decrements; at 1 or 0 the window deletes itself (slot 170).
DIFF_TEST(cGZWin_Release, 0x932619)
{
    Each(ctx, "Release", 0x932619, reinterpret_cast<void *>(&cGZWinAdapters::Release), kWord, 9101,
         [](World &w, std::mt19937 &rng, int i) {
             static const uint32_t kCounts[] = {0, 1, 2, 3, 0x80000000u};
             Set32(w.base, 0x0c, i % 2 ? kCounts[i / 2 % 5] : static_cast<uint32_t>(rng()));
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_AttachWinMgr, 0x933fb1)
{
    static uint32_t arg;
    Each(ctx, "AttachWinMgr", 0x933fb1, reinterpret_cast<void *>(&cGZWinAdapters::AttachWinMgr), kBool, 9102,
         [](World &, std::mt19937 &rng, int i) { arg = i % 3 == 0 ? 0u : static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_SetKeyboard, 0x932f42)
{
    static uint32_t arg;
    Each(ctx, "SetKeyboard", 0x932f42, reinterpret_cast<void *>(&cGZWinAdapters::SetKeyboard), kBool, 9103,
         [](World &, std::mt19937 &rng, int i) { arg = i % 3 == 0 ? 0u : static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_GetMainWindow, 0x93175b)
{
    Each(ctx, "GetMainWindow", 0x93175b, reinterpret_cast<void *>(&cGZWinAdapters::GetMainWindow), kPtr, 9104, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_DestroyWindow, 0x93061f)
{
    static uint32_t arg;
    Each(ctx, "DestroyWindow", 0x93061f, reinterpret_cast<void *>(&cGZWinAdapters::DestroyWindow), kBool, 9105,
         [](World &, std::mt19937 &rng, int) { arg = RandomPoolArg(rng); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_WindowAtPoint, 0x9317c4)
{
    static uint32_t x, y;
    Each(ctx, "WindowAtPoint", 0x9317c4, reinterpret_cast<void *>(&cGZWinAdapters::WindowAtPoint), kPtr, 9106,
         [](World &, std::mt19937 &rng, int) { x = static_cast<uint32_t>(rng()), y = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, x, y); });
}

DIFF_TEST(cGZWin_IsWindowRegistered, 0x931c2c)
{
    static uint32_t arg;
    Each(ctx, "IsWindowRegistered", 0x931c2c, MemberAddress(&cGZWin::IsWindowRegistered), kBool, 9107,
         [](World &, std::mt19937 &rng, int) { arg = RandomPoolArg(rng); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_PostMessageStruct, 0x9321eb)
{
    static uint32_t target;
    Each(ctx, "PostMessageStruct", 0x9321eb, reinterpret_cast<void *>(&cGZWinAdapters::PostMessageStruct), kBool, 9108,
         [](World &, std::mt19937 &rng, int) {
             target = RandomPoolArg(rng);
             for (auto &m : gMessage) m = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, target, Word(gMessage)); });
}

// 0x932200: the four words as a message on the stack, through slot 169.
DIFF_TEST(cGZWin_PostWindowMessage, 0x932200)
{
    static uint32_t a[5];
    Each(ctx, "PostWindowMessage", 0x932200, reinterpret_cast<void *>(&cGZWinAdapters::PostWindowMessage), kBool, 9109,
         [](World &, std::mt19937 &rng, int) {
             a[0] = RandomPoolArg(rng);
             for (int i = 1; i < 5; ++i) a[i] = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, a[0], a[1], a[2], a[3], a[4]); });
}

// ---- the child list ----

DIFF_TEST(cGZWin_LockChildren, 0x933c35)
{
    Each(ctx, "LockChildren", 0x933c35, MemberAddress(&cGZWin::LockChildren), kIsList, 9110, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x933fea: the window's own list only unlocks; another block (a list replaced while locked) is released and deleted
// at its last unlock. Deletes are recorded on both sides, so the block can still be read afterwards.
DIFF_TEST(cGZWin_UnlockChildren, 0x933fea)
{
    static int mode;
    static uint32_t otherLock;
    static std::vector<ifaces::cIGZWin *> otherWindows;
    Each(ctx, "UnlockChildren", 0x933fea, MemberAddress(&cGZWin::UnlockChildren), kVoid, 9111,
         [](World &w, std::mt19937 &rng, int i) {
             mode = i % 2;
             w.lockCount = 1 + static_cast<uint32_t>(rng() % 3);
             otherLock = 1 + static_cast<uint32_t>(rng() % 3);
             otherWindows.clear();
             for (int n = static_cast<int>(rng() % 5); n > 0; --n) otherWindows.push_back(PoolWin(static_cast<int>(rng() % 8)));
         },
         [](void *fn, Side &s) {
             if (mode == 0) return Call(fn, s, Word(s.list));
             auto *block = new cGZWin::ChildList{{otherWindows.begin(), otherWindows.end()}, otherLock};
             shape::DeleteRecorder deletes;
             deletes.Begin();
             Call(fn, s, Word(block));
             deletes.End();
             const bool deleted = deletes.Deleted(block);
             s.extra.push_back(deleted ? 1u : 0u);
             s.extra.push_back(static_cast<uint32_t>(deletes.Count()));
             for (int k = 0; k < deletes.Count(); ++k) s.extra.push_back(deletes.At(k).size); // the image's delete or ours
             if (!deleted) {
                 s.extra.push_back(block->lockCount);
                 delete block;
             }
             deletes.Release();
             return 0u;
         });
}

DIFF_TEST(cGZWin_CountChildrenMatching, 0x931252)
{
    Each(ctx, "CountChildrenMatching", 0x931252, reinterpret_cast<void *>(&cGZWinAdapters::CountChildrenMatching), kWord, 9112, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter)); });
}

DIFF_TEST(cGZWin_CountChildrenWithID, 0x9312aa)
{
    static uint32_t id;
    Each(ctx, "CountChildrenWithID", 0x9312aa, reinterpret_cast<void *>(&cGZWinAdapters::CountChildrenWithID), kWord, 9113,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng() % 4); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_GetChildCount, 0x9312f7)
{
    Each(ctx, "GetChildCount", 0x9312f7, reinterpret_cast<void *>(&cGZWinAdapters::GetChildCount), kWord, 9114, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_CountMatchingInTree, 0x931310)
{
    Each(ctx, "CountMatchingInTree", 0x931310, reinterpret_cast<void *>(&cGZWinAdapters::CountMatchingInTree), kWord, 9115, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter)); });
}

DIFF_TEST(cGZWin_CountWithIDInTree, 0x931370)
{
    static uint32_t id;
    Each(ctx, "CountWithIDInTree", 0x931370, reinterpret_cast<void *>(&cGZWinAdapters::CountWithIDInTree), kWord, 9116,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng() % 4); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_GetDescendantCount, 0x9313c7)
{
    Each(ctx, "GetDescendantCount", 0x9313c7, reinterpret_cast<void *>(&cGZWinAdapters::GetDescendantCount), kWord, 9117, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x930676: the manager's DestroyWindow removes each child from the list; its results vary per call.
DIFF_TEST(cGZWin_DestroyChildren, 0x930676)
{
    Each(ctx, "DestroyChildren", 0x930676, reinterpret_cast<void *>(&cGZWinAdapters::DestroyChildren), kBool, 9118, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_HasChildWithID, 0x9306ba)
{
    static uint32_t id;
    Each(ctx, "HasChildWithID", 0x9306ba, reinterpret_cast<void *>(&cGZWinAdapters::HasChildWithID), kBool, 9119,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng() % 4); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_HasChild, 0x930704)
{
    static uint32_t arg;
    Each(ctx, "HasChild", 0x930704, reinterpret_cast<void *>(&cGZWinAdapters::HasChild), kBool, 9120,
         [](World &, std::mt19937 &rng, int) { arg = RandomPoolArg(rng); },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

// 0x931bbf: the original passes on al from the children's IsAncestorOf (slot 27), so they return bools here, as
// every IsAncestorOf does.
DIFF_TEST(cGZWin_IsAncestorOf, 0x931bbf)
{
    static uint32_t arg;
    Each(ctx, "IsAncestorOf", 0x931bbf, reinterpret_cast<void *>(&cGZWinAdapters::IsAncestorOf), kBool, 9121,
         [](World &, std::mt19937 &rng, int) {
             arg = RandomPoolArg(rng);
             for (auto &p : gPool) p.ret[27] = rng() % 2;
         },
         [](void *fn, Side &s) { return Call(fn, s, arg); });
}

DIFF_TEST(cGZWin_BringChildToFrontByID, 0x9308de)
{
    static uint32_t id;
    Each(ctx, "BringChildToFrontByID", 0x9308de, reinterpret_cast<void *>(&cGZWinAdapters::BringChildToFrontByID), kBool, 9122,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_GetChildWindowFromID, 0x9314f0)
{
    static uint32_t id;
    Each(ctx, "GetChildWindowFromID", 0x9314f0, reinterpret_cast<void *>(&cGZWinAdapters::GetChildWindowFromID), kPtr, 9123,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng() % 4); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_GetChildWindowFromIDRecursive, 0x931546)
{
    static uint32_t id;
    Each(ctx, "GetChildWindowFromIDRecursive", 0x931546, reinterpret_cast<void *>(&cGZWinAdapters::GetChildWindowFromIDRecursive), kPtr, 9124,
         [](World &, std::mt19937 &rng, int) { id = static_cast<uint32_t>(rng() % 4); },
         [](void *fn, Side &s) { return Call(fn, s, id); });
}

DIFF_TEST(cGZWin_FindChild, 0x931405)
{
    Each(ctx, "FindChild", 0x931405, reinterpret_cast<void *>(&cGZWinAdapters::FindChild), kPtr, 9125, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter)); });
}

DIFF_TEST(cGZWin_FindInTree, 0x93162a)
{
    Each(ctx, "FindInTree", 0x93162a, reinterpret_cast<void *>(&cGZWinAdapters::FindInTree), kPtr, 9126, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter)); });
}

DIFF_TEST(cGZWin_GetMatchingChildInterface, 0x9311be)
{
    static uint32_t iid;
    Each(ctx, "GetMatchingChildInterface", 0x9311be, reinterpret_cast<void *>(&cGZWinAdapters::GetMatchingChildInterface), kBool, 9127,
         [](World &, std::mt19937 &rng, int) { iid = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter), iid, OutWord(s)); });
}

DIFF_TEST(cGZWin_GetMatchingInterfaceInTree, 0x931208)
{
    static uint32_t iid;
    Each(ctx, "GetMatchingInterfaceInTree", 0x931208, reinterpret_cast<void *>(&cGZWinAdapters::GetMatchingInterfaceInTree), kBool, 9128,
         [](World &, std::mt19937 &rng, int) { iid = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, Word(&gFilter), iid, OutWord(s)); });
}

DIFF_TEST(cGZWin_FindVisibleWindowAt, 0x9315a7)
{
    static uint32_t x, y;
    Each(ctx, "FindVisibleWindowAt", 0x9315a7, reinterpret_cast<void *>(&cGZWinAdapters::FindVisibleWindowAt), kPtr, 9129,
         [](World &, std::mt19937 &rng, int) { x = static_cast<uint32_t>(rng()), y = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, x, y); });
}

DIFF_TEST(cGZWin_FindActiveWindowAt, 0x931458)
{
    static uint32_t x, y;
    Each(ctx, "FindActiveWindowAt", 0x931458, reinterpret_cast<void *>(&cGZWinAdapters::FindActiveWindowAt), kPtr, 9130,
         [](World &, std::mt19937 &rng, int) {
             x = static_cast<uint32_t>(rng()), y = static_cast<uint32_t>(rng());
             // Children with flag 0x200000 or flag 1 alone, so both tests of each child are reached.
             for (auto &p : gPool) {
                 static const uint32_t kFlags[] = {0, 1, 0x200000u, 0x200001u};
                 p.ret[82] = kFlags[rng() % 4];
             }
         },
         [](void *fn, Side &s) { return Call(fn, s, x, y); });
}

DIFF_TEST(cGZWin_FindChildWithKey, 0x9319f9)
{
    static uint32_t lo, hi;
    Each(ctx, "FindChildWithKey", 0x9319f9, reinterpret_cast<void *>(&cGZWinAdapters::FindChildWithKey), kPtr, 9131,
         [](World &, std::mt19937 &rng, int) { lo = static_cast<uint32_t>(rng()), hi = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, lo, hi); });
}

// ---- geometry ----

DIFF_TEST(cGZWin_SetWidth, 0x933084)
{
    static uint32_t v;
    Each(ctx, "SetWidth", 0x933084, reinterpret_cast<void *>(&cGZWinAdapters::SetWidth), kVoid, 9132,
         [](World &w, std::mt19937 &rng, int) { RandomArea(w, rng), v = static_cast<uint32_t>(Coord(rng)); },
         [](void *fn, Side &s) { return Call(fn, s, v); });
}

DIFF_TEST(cGZWin_SetHeight, 0x932f1b)
{
    static uint32_t v;
    Each(ctx, "SetHeight", 0x932f1b, reinterpret_cast<void *>(&cGZWinAdapters::SetHeight), kVoid, 9133,
         [](World &w, std::mt19937 &rng, int) { RandomArea(w, rng), v = static_cast<uint32_t>(Coord(rng)); },
         [](void *fn, Side &s) { return Call(fn, s, v); });
}

DIFF_TEST(cGZWin_SetSize, 0x933059)
{
    static uint32_t a, b;
    Each(ctx, "SetSize", 0x933059, reinterpret_cast<void *>(&cGZWinAdapters::SetSize), kVoid, 9134,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             a = static_cast<uint32_t>(Coord(rng)), b = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, a, b); });
}

DIFF_TEST(cGZWin_SetSizeFrom, 0x933045)
{
    Each(ctx, "SetSizeFrom", 0x933045, reinterpret_cast<void *>(&cGZWinAdapters::SetSizeFrom), kVoid, 9135, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s)); });
}

DIFF_TEST(cGZWin_MoveTo, 0x930f79)
{
    static uint32_t a, b;
    Each(ctx, "MoveTo", 0x930f79, reinterpret_cast<void *>(&cGZWinAdapters::MoveTo), kVoid, 9136,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             a = static_cast<uint32_t>(Coord(rng)), b = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, a, b); });
}

DIFF_TEST(cGZWin_MoveBy, 0x930fae)
{
    static uint32_t a, b;
    Each(ctx, "MoveBy", 0x930fae, reinterpret_cast<void *>(&cGZWinAdapters::MoveBy), kVoid, 9137,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             a = static_cast<uint32_t>(Coord(rng)), b = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, a, b); });
}

// 0x930e70: rectangles that start inside, cross each edge, or are larger than the window.
DIFF_TEST(cGZWin_FitRect, 0x930e70)
{
    static uint32_t margin;
    Each(ctx, "FitRect", 0x930e70, reinterpret_cast<void *>(&cGZWinAdapters::FitRect), kBool, 9138,
         [](World &w, std::mt19937 &rng, int) {
             const int32_t width = static_cast<int32_t>(rng() % 800), height = static_cast<int32_t>(rng() % 600);
             const int32_t left = Coord(rng) / 64, top = Coord(rng) / 64;
             Set32(w.base, 0xc8, static_cast<uint32_t>(left));
             Set32(w.base, 0xcc, static_cast<uint32_t>(top));
             Set32(w.base, 0xd0, static_cast<uint32_t>(left + width));
             Set32(w.base, 0xd4, static_cast<uint32_t>(top + height));
             int32_t rect[4];
             rect[0] = static_cast<int32_t>(rng() % 1000) - 200;
             rect[1] = static_cast<int32_t>(rng() % 800) - 200;
             rect[2] = rect[0] + static_cast<int32_t>(rng() % 900);
             rect[3] = rect[1] + static_cast<int32_t>(rng() % 700);
             margin = rng() % 16;
             // Exact boundaries: a left or top edge at 0 (not moved), and a rectangle that fits with the margin
             // to the pixel (or one past it).
             switch (rng() % 4) {
             case 0: rect[0] = 0, rect[1] = 0; break;
             case 1:
                 rect[0] = 0, rect[1] = 0;
                 rect[2] = width - static_cast<int32_t>(margin) + static_cast<int32_t>(rng() % 2);
                 rect[3] = height - static_cast<int32_t>(margin) + static_cast<int32_t>(rng() % 2);
                 break;
             default: break;
             }
             std::memcpy(OutArea(w.base), rect, sizeof rect);
         },
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s), margin); });
}

// 0x9332bd: every combination of the four anchor flags, with and without a parent.
DIFF_TEST(cGZWin_UpdateAnchors, 0x9332bd)
{
    Each(ctx, "UpdateAnchors", 0x9332bd, reinterpret_cast<void *>(&cGZWinAdapters::UpdateAnchors), kVoid, 9139,
         [](World &w, std::mt19937 &rng, int i) {
             RandomArea(w, rng);
             uint32_t flags = static_cast<uint32_t>(rng()) & ~0x03800010u;
             if (i & 1) flags |= 0x10u;
             if (i & 2) flags |= 0x2000000u;
             if (i & 4) flags |= 0x800000u;
             if (i & 8) flags |= 0x1000000u;
             Set32(w.base, 0xe8, flags);
             if (i & 16) gWinRet[11] = 0;
             for (auto &p : gPool) p.ret[49] = static_cast<uint32_t>(Coord(rng)), p.ret[50] = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_ScreenToWindow, 0x93282a)
{
    Each(ctx, "ScreenToWindow", 0x93282a, reinterpret_cast<void *>(&cGZWinAdapters::ScreenToWindow), kVoid, 9140, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s, 0), OutWord(s, 1)); });
}

DIFF_TEST(cGZWin_ConvertPointTo, 0x93333c)
{
    static uint32_t other;
    Each(ctx, "ConvertPointTo", 0x93333c, reinterpret_cast<void *>(&cGZWinAdapters::ConvertPointTo), kBool, 9141,
         [](World &, std::mt19937 &rng, int i) { other = i % 3 == 0 ? 0u : Word(&gPool[rng() % 8]); },
         [](void *fn, Side &s) { return Call(fn, s, other, OutWord(s, 0), OutWord(s, 1)); });
}

// 0x930463: parent chains of up to eight windows, then each child's slot 103.
DIFF_TEST(cGZWin_UpdateScreenArea, 0x930463)
{
    Each(ctx, "UpdateScreenArea", 0x930463, reinterpret_cast<void *>(&cGZWinAdapters::UpdateScreenArea), kVoid, 9142,
         [](World &, std::mt19937 &rng, int) {
             for (auto &p : gPool) p.ret[51] = static_cast<uint32_t>(Coord(rng)), p.ret[52] = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x932a20: with and without a buffer (+0x80); the buffer-area callee 0x933c9e is a stand-in on both sides.
DIFF_TEST(cGZWin_UpdateLocalArea, 0x932a20)
{
    shape::StandIn bufferArea{0x933c9e, &cGZWin::UpdateBufferArea, &FakeBufferArea};
    Each(ctx, "UpdateLocalArea", 0x932a20, reinterpret_cast<void *>(&cGZWinAdapters::UpdateLocalArea), kVoid, 9143,
         [](World &w, std::mt19937 &rng, int i) {
             RandomArea(w, rng);
             if (i % 2) Set32(w.base, 0x80, 0);
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_CenterIn, 0x93050e)
{
    Each(ctx, "CenterIn", 0x93050e, reinterpret_cast<void *>(&cGZWinAdapters::CenterIn), kVoid, 9144,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             for (int k = 0; k < 4; ++k) Set32(w.base, 0, 0), std::memcpy(OutArea(w.base) + 4 * k, &gAreaPtr[k], 4);
         },
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s)); });
}

DIFF_TEST(cGZWin_CenterInOptional, 0x93057f)
{
    static bool null;
    Each(ctx, "CenterInOptional", 0x93057f, reinterpret_cast<void *>(&cGZWinAdapters::CenterInOptional), kVoid, 9145,
         [](World &w, std::mt19937 &rng, int i) {
             RandomArea(w, rng);
             std::memcpy(OutArea(w.base), gAreaPtr, sizeof gAreaPtr);
             null = i % 4 == 0;
         },
         [](void *fn, Side &s) { return Call(fn, s, null ? 0u : OutWord(s)); });
}

DIFF_TEST(cGZWin_ContainsParentPoint, 0x931a60)
{
    static uint32_t x, y;
    Each(ctx, "ContainsParentPoint", 0x931a60, reinterpret_cast<void *>(&cGZWinAdapters::ContainsParentPoint), kBool, 9146,
         [](World &w, std::mt19937 &rng, int) {
             RandomArea(w, rng);
             x = static_cast<uint32_t>(Coord(rng)), y = static_cast<uint32_t>(Coord(rng));
         },
         [](void *fn, Side &s) { return Call(fn, s, x, y); });
}

// ---- flags and state ----

DIFF_TEST(cGZWin_IsVisible, 0x931b8c)
{
    Each(ctx, "IsVisible", 0x931b8c, reinterpret_cast<void *>(&cGZWinAdapters::IsVisible), kBool, 9147, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_IsVisibleInTree, 0x931b97)
{
    Each(ctx, "IsVisibleInTree", 0x931b97, reinterpret_cast<void *>(&cGZWinAdapters::IsVisibleInTree), kBool, 9148,
         [](World &, std::mt19937 &rng, int) {
             // Mostly visible, so long chains are walked.
             gWinRet[86] = rng() % 5 != 0;
             for (auto &p : gPool) p.ret[86] = rng() % 5 != 0;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_IsEnabled, 0x931a55)
{
    Each(ctx, "IsEnabled", 0x931a55, reinterpret_cast<void *>(&cGZWinAdapters::IsEnabled), kBool, 9149, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

// 0x932bdd: the caption is assigned through its slot 16. The original's result is that call's (the string's address,
// as a bool), which no caller reads; it is not compared.
DIFF_TEST(cGZWin_SetCaption, 0x932bdd)
{
    static cRZString text;
    static std::string value;
    Each(ctx, "SetCaption", 0x932bdd, reinterpret_cast<void *>(&cGZWinAdapters::SetCaption), kVoid, 9150,
         [](World &w, std::mt19937 &rng, int) {
             w.caption = rng() % 2 ? "old caption" : "";
             value.assign(rng() % 40, 'a');
             for (auto &ch : value) ch = static_cast<char>('a' + rng() % 26);
             text.~cRZString();
             new (&text) cRZString(value.c_str());
         },
         [](void *fn, Side &s) {
             Call(fn, s, Word(&text));
             const cRZString &caption = WinOf(s)->mCaption;
             s.extra.push_back(caption.Strlen());
             s.extra.push_back(std::string(caption.ToChar()) == value ? 1u : 0u);
             return 0u;
         });
}

DIFF_TEST(cGZWin_HasKey, 0x9305fa)
{
    static uint32_t lo, hi;
    Each(ctx, "HasKey", 0x9305fa, reinterpret_cast<void *>(&cGZWinAdapters::HasKey), kBool, 9151,
         [](World &w, std::mt19937 &rng, int i) {
             lo = static_cast<uint32_t>(rng()), hi = static_cast<uint32_t>(rng());
             if (i % 2) Set32(w.base, 0xbc, gWinRet[94]);
         },
         [](void *fn, Side &s) { return Call(fn, s, lo, hi); });
}

// 0x93328a: with and without a cursor of its own, and a default cursor or none.
DIFF_TEST(cGZWin_UpdateCursor, 0x93328a)
{
    Each(ctx, "UpdateCursor", 0x93328a, reinterpret_cast<void *>(&cGZWinAdapters::UpdateCursor), kVoid, 9152,
         [](World &w, std::mt19937 &rng, int i) {
             if (i % 2) Set32(w.base, 0x90, 0);
             gCursors.ret[9] = i % 3 ? static_cast<uint32_t>(rng()) : 0u;
         },
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_SetDelays, 0x932c01)
{
    static uint32_t a, b;
    Each(ctx, "SetDelays", 0x932c01, reinterpret_cast<void *>(&cGZWinAdapters::SetDelays), kVoid, 9153,
         [](World &, std::mt19937 &rng, int) { a = static_cast<uint32_t>(rng()), b = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, a, b); });
}

DIFF_TEST(cGZWin_GetDelays, 0x9316a6)
{
    Each(ctx, "GetDelays", 0x9316a6, reinterpret_cast<void *>(&cGZWinAdapters::GetDelays), kVoid, 9154, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s, OutWord(s, 0), OutWord(s, 2)); });
}

// 0x932f51: the same owner, another, or none, over an owner or none.
DIFF_TEST(cGZWin_SetOwner, 0x932f51)
{
    static uint32_t owner;
    Each(ctx, "SetOwner", 0x932f51, reinterpret_cast<void *>(&cGZWinAdapters::SetOwner), kVoid, 9155,
         [](World &w, std::mt19937 &rng, int) {
             const uint32_t current = rng() % 3 == 0 ? 0u : Word(&gRefs[rng() % 3]);
             Set32(w.base, 0x94, current);
             owner = rng() % 3 == 0 ? current : (rng() % 3 == 0 ? 0u : Word(&gRefs[rng() % 3]));
         },
         [](void *fn, Side &s) { return Call(fn, s, owner); });
}

// ---- colours ----

DIFF_TEST(cGZWin_GetNativeBackgroundColor, 0x9316c1)
{
    shape::StandIn graphics{0x9c5a05, &GetGraphicSystem, &FakeGraphics};
    gGraphicsPtr = &gGraphics;
    Each(ctx, "GetNativeBackgroundColor", 0x9316c1, reinterpret_cast<void *>(&cGZWinAdapters::GetNativeBackgroundColor), kWord, 9156, NoSetup,
         [](void *fn, Side &s) { return Call(fn, s); });
}

DIFF_TEST(cGZWin_SetNativeBackgroundColor, 0x932c3a)
{
    shape::StandIn graphics{0x9c5a05, &GetGraphicSystem, &FakeGraphics};
    gGraphicsPtr = &gGraphics;
    static uint32_t native;
    Each(ctx, "SetNativeBackgroundColor", 0x932c3a, reinterpret_cast<void *>(&cGZWinAdapters::SetNativeBackgroundColor), kVoid, 9157,
         [](World &, std::mt19937 &rng, int) { native = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, native); });
}

// The three converters: the window's own (+0x84), else the graphics system, else none.
void ConverterSetup(World &w, std::mt19937 &rng, int i)
{
    Set32(w.base, 0x84, i % 3 == 0 ? Word(&gBuffer) : 0u);
    gGraphicsPtr = i % 3 == 2 ? nullptr : &gGraphics;
    (void)rng;
}

DIFF_TEST(cGZWin_ConvertRGBToNative, 0x931c34)
{
    shape::StandIn graphics{0x9c5a05, &GetGraphicSystem, &FakeGraphics};
    static uint32_t rgb[3];
    Each(ctx, "ConvertRGBToNative", 0x931c34, reinterpret_cast<void *>(&cGZWinAdapters::ConvertRGBToNative), kWord, 9158,
         [](World &w, std::mt19937 &rng, int i) {
             ConverterSetup(w, rng, i);
             for (auto &c : rgb) c = static_cast<uint32_t>(rng()); // the upper bytes are not part of the argument
         },
         [](void *fn, Side &s) { return Call(fn, s, rgb[0], rgb[1], rgb[2]); });
}

DIFF_TEST(cGZWin_ColorFromRGB, 0x930a40)
{
    shape::StandIn graphics{0x9c5a05, &GetGraphicSystem, &FakeGraphics};
    static uint32_t color;
    Each(ctx, "ColorFromRGB", 0x930a40, reinterpret_cast<void *>(&cGZWinAdapters::ColorFromRGB), kWord, 9159,
         [](World &w, std::mt19937 &rng, int i) { ConverterSetup(w, rng, i), color = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, color); });
}

// 0x9309db: with neither converter the original returns its uninitialised stack bytes, so that case is not run (the
// window always has the graphics system in the game).
DIFF_TEST(cGZWin_ColorToRGB, 0x9309db)
{
    shape::StandIn graphics{0x9c5a05, &GetGraphicSystem, &FakeGraphics};
    static uint32_t native;
    Each(ctx, "ColorToRGB", 0x9309db, reinterpret_cast<void *>(&cGZWinAdapters::ColorToRGB), kWord, 9160,
         [](World &w, std::mt19937 &rng, int i) {
             ConverterSetup(w, rng, i % 2);
             native = static_cast<uint32_t>(rng());
         },
         [](void *fn, Side &s) { return Call(fn, s, native); });
}

// ---- properties and message hooks ----

void RandomProperties(World &w, std::mt19937 &rng, bool nulls)
{
    for (int n = static_cast<int>(rng() % 6); n > 0; --n) {
        Fake *value = (nulls && rng() % 4 == 0) ? nullptr : &gRefs[rng() % 6];
        w.properties.push_back({static_cast<uint32_t>(rng() % 8), value});
    }
}

DIFF_TEST(cGZWin_GetProperty, 0x931763)
{
    static uint32_t id;
    Each(ctx, "GetProperty", 0x931763, reinterpret_cast<void *>(&cGZWinAdapters::GetProperty), kBool, 9161,
         [](World &w, std::mt19937 &rng, int) { RandomProperties(w, rng, false), id = static_cast<uint32_t>(rng() % 8); },
         [](void *fn, Side &s) { return Call(fn, s, id, OutWord(s)); });
}

DIFF_TEST(cGZWin_SetProperty, 0x932f99)
{
    static uint32_t id, value;
    Each(ctx, "SetProperty", 0x932f99, reinterpret_cast<void *>(&cGZWinAdapters::SetProperty), kBool, 9162,
         [](World &w, std::mt19937 &rng, int) {
             RandomProperties(w, rng, true);
             id = static_cast<uint32_t>(rng() % 8);
             value = rng() % 3 == 0 ? 0u : Word(&gRefs[rng() % 6]);
         },
         [](void *fn, Side &s) { return Call(fn, s, id, value); });
}

DIFF_TEST(cGZWin_VisitProperties, 0x930dd8)
{
    static uint32_t context;
    Each(ctx, "VisitProperties", 0x930dd8, reinterpret_cast<void *>(&cGZWinAdapters::VisitProperties), kBool, 9163,
         [](World &w, std::mt19937 &rng, int) { RandomProperties(w, rng, true), context = static_cast<uint32_t>(rng()); },
         [](void *fn, Side &s) { return Call(fn, s, Word(reinterpret_cast<void *>(&FakeVisitor)), context); });
}

void RandomHooks(World &w, std::mt19937 &rng)
{
    for (int n = static_cast<int>(rng() % 5); n > 0; --n) w.hooks.push_back(&gRefs[rng() % 4]);
    for (int n = static_cast<int>(rng() % 3); n > 0; --n) w.removed.push_back(&gRefs[rng() % 4]);
}

DIFF_TEST(cGZWin_AddMessageHook, 0x9301a3)
{
    static uint32_t hook;
    Each(ctx, "AddMessageHook", 0x9301a3, reinterpret_cast<void *>(&cGZWinAdapters::AddMessageHook), kBool, 9164,
         [](World &w, std::mt19937 &rng, int) { RandomHooks(w, rng), hook = Word(&gRefs[rng() % 6]); },
         [](void *fn, Side &s) { return Call(fn, s, hook); });
}

// 0x932637: a hook in the list or not, while the hooks are being called (+0xb0) or not.
DIFF_TEST(cGZWin_RemoveMessageHook, 0x932637)
{
    static uint32_t hook;
    Each(ctx, "RemoveMessageHook", 0x932637, reinterpret_cast<void *>(&cGZWinAdapters::RemoveMessageHook), kBool, 9165,
         [](World &w, std::mt19937 &rng, int) { RandomHooks(w, rng), hook = Word(&gRefs[rng() % 6]); },
         [](void *fn, Side &s) { return Call(fn, s, hook); });
}

DIFF_TEST(cGZWin_CallMessageHooks, 0x930cba)
{
    Each(ctx, "CallMessageHooks", 0x930cba, reinterpret_cast<void *>(&cGZWinAdapters::CallMessageHooks), kBool, 9166,
         [](World &w, std::mt19937 &rng, int) {
             RandomHooks(w, rng);
             for (auto &r : gRefs) r.ret[3] = rng() % 3 == 0; // FilterMessage: taken or not
         },
         [](void *fn, Side &s) { return Call(fn, s, Word(gMessage)); });
}
