// Differential tests for nGZSceneDBAnim::cBlendFunction2 (lane 261119b, row AN-3e): its constructor, destructors and
// factory, its cIGZUnknown's QueryInterface, and its face's SetWord, PushBack, Insert, Erase, Clear, Read and Write.
// Fixture: tests/anim_blend_function_fixture.h. The face slots are called through the fixture's vtable copies; ours
// through the hook rows' adapters (real C++ inheritance since lane 261123c; the slots through our own tables:
// tests/anim_blend_function_slots.cpp).
#include "anim_blend_function_fixture.h"

namespace {

using namespace bffx;

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a shifted table ----
DIFF_TEST(BlendFunction_Construct, 0xa1e270)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa1e270),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendFunction2_Constructor))};
    FunctionScope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (shifted table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        const int32_t s1 = pick == 3 ? 4 * (int32_t(rng() % 9) - 4) : 0, s2 = pick == 3 ? 4 * (int32_t(rng() % 9) - 4) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 3);
            FillObjects(fill);
            if (pick >= 2) {
                const int32_t *const real = GameAddress<int32_t>(kVbTable);
                gVbt[0][0] = real[0], gVbt[0][1] = real[1] + s1, gVbt[0][2] = real[2] + s2, gVbt[0][3] = 0;
                PutP(Obj() + 4, pick == 3 ? static_cast<const void *>(gVbt[0]) : GameAddress<void>(kVbTable));
                NoteLaid(Obj() + 4, 4);
            }
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](Obj(), nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObjects(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "function construct", seed)) return;
    }
    paths.Check(ctx, "function construct");
}

// ---- the destructor and the deleting destructor (primary slot 0): the pieces erased (the image's slots: the
// destructor stores the real vtables), the vector freed ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0xa1e370 : 0xa1e320),
                          deleting ? reinterpret_cast<void *>(&cBlendFunction2Adapters::DeletingDestructor)
                                   : reinterpret_cast<void *>(&cBlendFunction2Adapters::Destruct)};
    FunctionScope scope;
    static const char *const names[] = {"no pieces", "one piece", "many pieces", "null vector", "kept (0)",
                                        "freed (1)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const unsigned count = DrawCount(rng), room = rng() % 3 ? 0 : rng() % 4;
        const bool nulls = !count && !room && rng() % 2;
        unsigned list[16];
        DrawList(rng, list, count);
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 5);
            FillObjects(fill);
            LayPieces(fill);
            LayFunction(fill, list, count, room, fill(), nulls);
            Blob &b = out[side];
            void *result = nullptr;
            // The deleting destructor's object lives in a block of the case (a delete of it is recorded and freed),
            // copied back to Obj() for the dump; the destructor's runs at Obj().
            uint8_t *self = Obj();
            if (deleting) {
                Building([&] { self = static_cast<uint8_t *>(::operator new(0x34)); });
                std::memcpy(self, Obj(), 0x34);
            }
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(self, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(self, nullptr);
            });
            if (deleting) b.push_back(Rec(P(result))), std::memcpy(Obj(), self, 0x34);
            DumpObjects(b);
            DumpPieces(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(nulls ? 3 : count == 0 ? 0 : count == 1 ? 1 : 2);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "function deleting destructor" : "function destruct", seed))
            return;
    }
    paths.Check(ctx, deleting ? "function deleting destructor" : "function destruct");
}
DIFF_TEST(BlendFunction_Destruct, 0xa1e320) { TestDestruct(ctx, false); }
DIFF_TEST(BlendFunction_DeletingDestructor, 0xa1e370) { TestDestruct(ctx, true); }

// ---- the factory: a new, constructed function's interface cIGZUnknown; the allocation may fail ----
DIFF_TEST(BlendFunction_Create, 0xa1e850)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa1e850), reinterpret_cast<Fn>(&cBlendFunction2::Create)};
    FunctionScope scope;
    static const char *const names[] = {"created", "allocation failed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const bool fail = rng() % 4 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            Blob &b = out[side];
            void *result = nullptr;
            gFailAt = fail ? 1 : 0;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            if (gBlockCount) // the new object's words
                for (uint32_t i = 0; i < cBlendFunction2::kSize; i += 4)
                    b.push_back(Rec(VtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(fail);
        if (!svcfx::Same(ctx, out[0], out[1], "function create", seed)) return;
    }
    paths.Check(ctx, "function create");
}

// ---- QueryInterface (the cIGZUnknown's slot 0): the real table, or word 1 leading to a fake (its AddRef logged) ----
DIFF_TEST(BlendFunction_QueryInterface, 0xa1f250)
{
    FunctionScope scope;
    static const char *const names[] = {"iid 1", "iid of the function", "other iid", "no out pointer",
                                        "AddRef of a fake", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIidFunction ^ 1, 0x8b969d64, 0x4b96aa0d, kIidFunction + 0x100};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? kIidUnknown : pick == 1 ? kIidFunction
                              : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 9) - 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 1);
            FillObjects(fill);
            FillArea(fill);
            LayFunction(fill, nullptr, 0, 0, fill(), true);
            const int32_t *const real = GameAddress<int32_t>(kVbTable);
            gVbt[0][0] = real[0], gVbt[0][1] = real[1], gVbt[0][2] = real[2] + s2, gVbt[0][3] = 0;
            if (fake) gVbt[0][1] = int32_t(P(&gFakes[0]) - P(Obj() + 4));
            PutP(Obj() + 4, gVbt[0]);
            NoteLaid(Obj() + 4, 4);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // what the AddRef'd fake sees of the out word
            Ended(b, [&] {
                result = reinterpret_cast<QueryFn>(gVt[1][0])(Obj() + 0x24, nullptr, riid,
                                                              noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObjects(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(noOut ? 3 : pick);
        if (fake && !noOut && pick < 2) paths.Hit(4);
        if (s2 && !noOut && pick == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "function query interface", seed)) return;
    }
    paths.Check(ctx, "function query interface");
}

// ---- SetWord (face slot 3), the face's vtordisp drawn ----
DIFF_TEST(BlendFunction_SetWord, 0xa1f5c0)
{
    FunctionScope scope;
    static const char *const names[] = {"vtordisp 0", "vtordisp moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const int32_t fd = DrawVd(rng);
        const uint32_t v = rng() % 3 ? rng() % 10 : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 2);
            FillObjects(fill);
            LayFunction(fill, nullptr, 0, 0, fill(), true, fd);
            FnSlot<SetFn>(3)(Face(), nullptr, v);
            DumpObjects(out[side]);
        }
        paths.Hit(fd ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "function set word", seed)) return;
    }
    paths.Check(ctx, "function set word");
}

// ---- PushBack, Insert, Erase (face slots 5, 6, 7): room left or a reallocation (which may fail), null pieces, a
// piece already in the list ----
enum ListOp { kPush, kInsert, kErase };
void TestList(difftest::Context &ctx, ListOp op)
{
    static const char *const what[] = {"function push back", "function insert", "function erase"};
    FunctionScope scope;
    static const char *const names[] = {"into room", "reallocated", "allocation failed", "null piece",
                                        "piece already listed", "at the front", "at the back", "inside",
                                        "empty vector"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed * 3 + op);
        unsigned count = DrawCount(rng);
        if (op == kErase && !count) count = 1 + rng() % 3;
        const unsigned room = rng() % 2 ? 0 : 1 + rng() % 3;
        const bool nulls = !count && !room && rng() % 2;
        unsigned list[16];
        DrawList(rng, list, count);
        const unsigned index = rng() % (op == kErase ? count : count + 1);
        const unsigned kind = rng() % 8;
        void *const piece = kind == 0 ? nullptr : kind == 1 && count ? &gPieces[list[rng() % count]]
                                                                     : &gPieces[kListPieces + rng() % 8];
        const bool fail = op != kErase && !room && rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 4);
            FillObjects(fill);
            LayPieces(fill);
            LayFunction(fill, list, count, room, fill(), nulls);
            Blob &b = out[side];
            gFailAt = fail ? 1 : 0;
            Ended(b, [&] {
                if (op == kPush) FnSlot<void(__fastcall *)(void *, void *, void *)>(5)(Face(), nullptr, piece);
                else if (op == kInsert)
                    FnSlot<void(__fastcall *)(void *, void *, void *, uint32_t)>(6)(Face(), nullptr, piece, index);
                else FnSlot<SetFn>(7)(Face(), nullptr, index);
            });
            DumpAll(b);
        }
        if (op != kErase) {
            paths.Hit(fail ? 2 : room ? 0 : 1);
            if (!piece) paths.Hit(3);
            if (piece && PieceIndex(piece) < kListPieces) paths.Hit(4);
            if (!count) paths.Hit(8);
        } else paths.hits[0] = paths.hits[1] = paths.hits[2] = paths.hits[3] = paths.hits[4] = paths.hits[8] = 40;
        if (op == kPush) paths.hits[5] = paths.hits[6] = paths.hits[7] = 40;
        else {
            const unsigned last = op == kErase ? count - 1 : count;
            paths.Hit(index == 0 ? 5 : index == last ? 6 : 7);
        }
        if (!svcfx::Same(ctx, out[0], out[1], what[op], seed)) return;
    }
    paths.Check(ctx, what[op]);
}
DIFF_TEST(BlendFunction_PushBack, 0xa1e3a0) { TestList(ctx, kPush); }
DIFF_TEST(BlendFunction_Insert, 0xa1ee50) { TestList(ctx, kInsert); }
DIFF_TEST(BlendFunction_Erase, 0xa1f3c0) { TestList(ctx, kErase); }

// ---- Clear (face slot 8): through its own slots 30 and 7 (logged); a count of 2^31 or more (signed: nothing
// erased), a smaller one, a throw from a call ----
DIFF_TEST(BlendFunction_Clear, 0xa1f370)
{
    FunctionScope scope;
    static const char *const names[] = {"no pieces", "one piece", "many", "count 2^31 or more", "count smaller",
                                        "a call throws", "pieces changed by a call"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = DrawCount(rng);
        unsigned list[16];
        DrawList(rng, list, count);
        const unsigned lie = rng() % 6;
        // Not 0x80000000 itself: count - 1 wraps to 0x7fffffff, an index the image's Erase runs off the vector with.
        const uint32_t told = lie == 0 ? 0x80000001u + (rng() % 2 ? 0 : rng() % 0x7ffffffeu)
                                       : lie == 1 && count ? rng() % count : count;
        const uint32_t throwAt = rng() % 5 ? 0 : 1 + rng() % (count + 1);
        const unsigned odds = rng() % 4 ? 0 : 3, room = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side, seed, odds);
            std::mt19937 fill(seed * 7 + 6);
            FillObjects(fill);
            LayPieces(fill);
            LayFunction(fill, list, count, room, fill());
            gLie = told != count, gCountLie = told, gThrowAt = throwAt, gKeepSize = true;
            Blob &b = out[side];
            Ended(b, [&] { FnSlot<void(__fastcall *)(void *, void *)>(8)(Face(), nullptr); });
            DumpAll(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : 2);
        if (told >= 0x80000000u) paths.Hit(3);
        else if (told != count) paths.Hit(4);
        if (throwAt) paths.Hit(5);
        if (odds && count > 1) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "function clear", seed)) return;
    }
    paths.Check(ctx, "function clear");
}

// ---- Read (face slot 0): a scripted stream (fake 0: GetSint32 8, GetUint32 9, GetFloat32 12); a read may store
// nothing (where the original's local already holds a value); counts of 0, few, 2^31 or more (stopped by a throw);
// pieces from the framework, pushed through slot 5 (whose reallocation may fail) ----
uint32_t gScript[64];
unsigned gPos = 0;
uint64_t gSkip = 0;
uint32_t ReadWord(Fake *self, unsigned, const uint32_t *a)
{
    const unsigned i = gPos++ % 64;
    if (!(gSkip >> i & 1)) Put(Ptr(a[0]), gScript[i]);
    return self->word[0] >> (i % 32);
}
DIFF_TEST(BlendFunction_Read, 0xa1f060)
{
    FunctionScope scope;
    static const char *const names[] = {"no pieces", "one piece", "several", "count 2^31 or more", "a read stores nothing",
                                        "a call throws", "allocation failed", "pieces before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 6;
        const uint32_t count = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 0x80000000u + rng() % 4 : 2 + rng() % 5;
        uint32_t script[64];
        for (unsigned i = 0; i < 64; ++i) {
            const unsigned field = i < 5 ? i : 5 + (i - 5) % 4;
            script[i] = field == 0 || field == 1 ? (rng() % 2 ? rng() : 1)
                        : field == 2 || field == 5 ? DrawMode(rng)
                        : field == 4 ? count : DrawBits(rng);
        }
        uint64_t skip = 0;
        if (rng() % 3 == 0) // the type, the version, the start, a mode, any float but the first
            for (unsigned i = 0; i < 64; ++i)
                if ((i < 2 || i == 3 || (i >= 5 && ((i - 5) % 4 == 0 || i > 6))) && rng() % 4 == 0) skip |= 1ull << i;
        const unsigned before = rng() % 3 ? 0 : 1 + rng() % 3;
        unsigned list[16];
        DrawList(rng, list, before);
        const uint32_t throwAt = pick == 2 ? 20 + rng() % 60 : rng() % 5 ? 0 : 1 + rng() % 30;
        const bool fail = rng() % 6 == 0;
        const unsigned room = rng() % 2 ? 0 : 2;
        const uint32_t failAt = 1 + rng() % 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 8);
            FillObjects(fill);
            LayPieces(fill);
            LayFunction(fill, list, before, room, fill());
            std::memcpy(gScript, script, sizeof(script));
            gPos = 0, gSkip = skip;
            Fake &in = gFakes[0];
            in.word[0] = fill();
            in.Set(8, "p", 0, &ReadWord), in.Set(9, "p", 0, &ReadWord), in.Set(12, "p", 0, &ReadWord);
            gThrowAt = throwAt, gFailAt = fail ? int(failAt) : 0;
            Blob &b = out[side];
            uint32_t result = 0;
            Ended(b, [&] { result = FnSlot<uint32_t(__fastcall *)(void *, void *, void *)>(0)(Face(), nullptr, &in); });
            b.push_back(result & 0xff);
            DumpAll(b);
        }
        paths.Hit(count == 0 ? 0 : count == 1 ? 1 : pick == 2 ? 3 : 2);
        if (skip) paths.Hit(4);
        if (throwAt) paths.Hit(5);
        if (fail) paths.Hit(6);
        if (before) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "function read", seed)) return;
    }
    paths.Check(ctx, "function read");
}

// ---- Write (face slot 1): fake 1 (SetSint32 8, SetUint32 9, SetFloat32 12) logs what it gets; the count re-read
// after each piece (a lying count of 2^31 or more stopped by a throw; pieces changed by a call) ----
DIFF_TEST(BlendFunction_Write, 0xa1f4a0)
{
    FunctionScope scope;
    static const char *const names[] = {"no pieces", "one piece", "several", "count 2^31 or more", "a call throws",
                                        "pieces changed by a call", "answers beyond a float"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = DrawCount(rng);
        unsigned list[16];
        DrawList(rng, list, count);
        const bool lie = count && rng() % 6 == 0;
        const uint32_t throwAt = lie ? 20 + rng() % 60 : rng() % 6 ? 0 : 1 + rng() % 20;
        const unsigned odds = rng() % 4 ? 0 : 4;
        Blob out[2];
        bool wide = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side, seed, odds);
            std::mt19937 fill(seed * 7 + 9);
            FillObjects(fill);
            LayPieces(fill);
            LayFunction(fill, list, count, 0, DrawBits(fill));
            for (unsigned i = 0; i < count; ++i) {
                const Piece &p = gPieces[list[i]];
                for (double v : {p.ra, p.rb, p.rd})
                    if (double(float(v)) != v && v == v) wide = true;
            }
            gLie = lie, gCountLie = 0x80000000u + uint32_t(seed % 3), gThrowAt = throwAt;
            Fake &o = gFakes[1];
            o.Set(8, "d", fill()), o.Set(9, "d", fill()), o.Set(12, "d", fill());
            // Every third case, each stream call changes the function's word (the word is read when it is written).
            if (seed % 3 == 0) gMutate = [] { Put(Obj() + 0x18, (Word(Obj() + 0x18) & 0xffff) * 3 + 0x101); };
            Blob &b = out[side];
            uint32_t result = 0;
            Ended(b, [&] { result = FnSlot<uint32_t(__fastcall *)(void *, void *, void *)>(1)(Face(), nullptr, &o); });
            gMutate = nullptr;
            b.push_back(result & 0xff);
            DumpAll(b);
        }
        paths.Hit(lie ? 3 : count == 0 ? 0 : count == 1 ? 1 : 2);
        if (throwAt) paths.Hit(4);
        if (odds && count) paths.Hit(5);
        if (wide) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "function write", seed)) return;
    }
    paths.Check(ctx, "function write");
}

} // namespace
