// Differential tests for the parts of cGZWinGrid that need no grid (src/gz/cGZWinGrid.h, cGZWinGridHelpers.cpp): the
// records' constructors, the pools of contents and styles, the rectangle helpers, the sort order and the sparse tables with
// their iterators. The grid's own functions are in tests/gz_win_grid_slice1.cpp.
//
// Preconditions (what the callers keep to, so no case leaves them):
// - No line without entries (Set makes a line with its first entry, Remove and RemoveEntries drop an emptied one): MaxEntry
//   0x945555, MinEntry 0x945703, LastLine 0x9455b8, FirstLine 0x945752 and EntrySpan 0x9455eb read a line's first or last
//   entry unasked. CellBegin 0x86e9ea and the cell iterator 0x86e505 step over such lines, so theirs have some.
// - An iterator is moved on only from a value (0x940f4d reads the entry it is at, 0x86e505 the line).
// - A cell iterator's entry at the end is not compared: 0x86e505 leaves the last line's end node in it.
// - 0x945b09 (Grow): an item size of 4 or more and a chunk of at least one item, as the two pools have.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "gz/cGZWinGrid.h"
#include "rz/RZMemory.h"

#include <climits>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using wingrid::CellContent;
using wingrid::CellStyle;
using wingrid::ContentMatrix;
using wingrid::FormatMatrix;
using wingrid::LineFormat;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

template <class Ret, class... Args> Ret Orig(difftest::Context &ctx, uint32_t rva, void *self, Args... args)
{
    return ctx.Original<Ret(__thiscall *)(void *, Args...)>(rva)(self, args...);
}

constexpr uint32_t kContentPool = 0x106222c;
constexpr uint32_t kStylePool = 0x106220c;

// ---- values of the two kinds of table ----

// A content's pointer is a value like any other to the table: never followed.
void MakeValue(std::mt19937 &rng, CellContent *&value) { value = GameAddress<CellContent>(0x1000 + rng() % 1000 * 4); }
void MakeValue(std::mt19937 &rng, LineFormat &value)
{
    uint32_t words[sizeof(LineFormat) / 4];
    for (uint32_t &w : words) w = rng();
    std::memcpy(&value, words, sizeof value);
}
template <class Value> void AddWords(std::vector<uint32_t> &out, const Value &value)
{
    uint32_t words[sizeof(Value) / 4];
    std::memcpy(words, &value, sizeof value);
    out.insert(out.end(), std::begin(words), std::end(words));
}

template <class Value> std::vector<uint32_t> Snapshot(const wingrid::Matrix<Value> &matrix)
{
    std::vector<uint32_t> out = {matrix.mCount, matrix.mFlag, uint32_t(matrix.mLines.size())};
    for (const auto &[index, line] : matrix.mLines) {
        out.insert(out.end(), {uint32_t(index), uint32_t(line.mIndex), uint32_t(line.mEntries.size())});
        for (const auto &[at, entry] : line.mEntries) {
            out.insert(out.end(), {uint32_t(at), uint32_t(entry.mIndex)});
            AddWords(out, entry.mValue);
        }
    }
    return out;
}

constexpr int32_t kSpan = 6; // the lines and the entries of the tables below

template <class Value> void Fill(wingrid::Matrix<Value> &matrix, std::mt19937 &rng, bool emptyLines = false)
{
    const uint32_t share = rng() % 4; // 0: an empty table
    for (int32_t line = 0; line < kSpan; ++line)
        for (int32_t entry = 0; entry < kSpan; ++entry) {
            Value value;
            MakeValue(rng, value);
            if (rng() % 4 < share && rng() % 3) matrix.Set(entry - 1, line - 1, &value, nullptr);
        }
    if (emptyLines)
        for (int32_t line : {2, kSpan, kSpan + 1})
            if (rng() % 2 && !matrix.mLines.contains(line)) matrix.mLines.try_emplace(line, line);
    matrix.mFlag = uint8_t(rng() % 3);
    if (rng() % 3 == 0) {
        matrix.mLineMin = 0;
        matrix.mLineMax = kSpan - 3;
        matrix.mEntryMin = 1;
        matrix.mEntryMax = kSpan - 2;
    }
}

// Runs `run(side, matrix, rng, out)` on the same table for the original (side 0) and ours; what it adds to `out` and the
// table afterwards are compared.
template <class Value, class Run>
void Tables(difftest::Context &ctx, const char *what, Run &&run, bool emptyLines = false, uint32_t count = 600)
{
    GameHeap heap;
    for (uint32_t seed = 0; seed < count; ++seed) {
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            wingrid::Matrix<Value> matrix;
            std::mt19937 rng(seed * 7919u + 11);
            Fill(matrix, rng, emptyLines);
            run(side, matrix, rng, out[side]);
            const std::vector<uint32_t> after = Snapshot(matrix);
            out[side].insert(out[side].end(), after.begin(), after.end());
        }
        ++ctx.cases;
        if (out[0] == out[1]) continue;
        size_t at = 0;
        while (at < out[0].size() && at < out[1].size() && out[0][at] == out[1][at]) ++at;
        ctx.Fail("%s seed %u: word %u of %u/%u: orig %08x ours %08x", what, seed, unsigned(at), unsigned(out[0].size()),
                 unsigned(out[1].size()), at < out[0].size() ? out[0][at] : 0, at < out[1].size() ? out[1][at] : 0);
        return;
    }
}

int32_t Index(std::mt19937 &rng) { return int32_t(rng() % (kSpan + 2)) - 2; }

// What an iterator is at, in words that compare across the sides.
template <class Entry> uint32_t EntryWord(const Entry *entry) { return entry ? uint32_t(entry->mIndex) + 0x100 : 0; }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Records

// Also 0x940abe, 0x940a96, 0x940ad5, 0x940a3e, 0x940d28.
DIFF_TEST(GZWinGrid_Records, 0x940a6e)
{
    GameHeap heap;
    std::mt19937 rng(5);
    alignas(8) uint8_t block[2][0x40];
    const auto compare = [&](const char *what, size_t size) {
        ++ctx.cases;
        if (std::memcmp(block[0], block[1], size) != 0) ctx.Fail("%s: the records differ", what);
    };
    const auto fill = [&] {
        for (uint8_t &b : block[0]) b = uint8_t(rng());
        std::memcpy(block[1], block[0], sizeof block[0]);
    };
    const auto returned = [&](const char *what, const void *orig, const void *ours) {
        if (orig != block[0] || ours != block[1]) ctx.Fail("%s: not the record returned", what);
    };
    using Adapters = cGZWinGridAdapters;
    for (int i = 0; i < 20; ++i) {
        fill();
        returned("style", Orig<void *>(ctx, 0x940a6e, block[0]), Adapters::ConstructStyle(block[1]));
        compare("style", sizeof block[0]);
        fill();
        returned("format", Orig<void *>(ctx, 0x940abe, block[0]), Adapters::ConstructFormat(block[1]));
        compare("format", sizeof block[0]);

        uint32_t words[sizeof(CellStyle) / 4];
        for (uint32_t &w : words) w = rng();
        CellStyle style;
        std::memcpy(&style, words, sizeof style);
        fill();
        returned("format from a style", Orig<void *>(ctx, 0x940a96, block[0], &style),
                 Adapters::ConstructFormatFrom(block[1], nullptr, &style));
        compare("format from a style", sizeof block[0]);

        fill();
        returned("hit", Orig<void *>(ctx, 0x940ad5, block[0]), Adapters::ConstructHit(block[1]));
        compare("hit", sizeof block[0]);

        const uint32_t type = rng();
        const int32_t column = int32_t(rng()), row = int32_t(rng());
        fill();
        returned("content",
                 Orig<void *>(ctx, 0x940a3e, block[0], type, column, row, &words[0], &style, &words[1]),
                 Adapters::ConstructContent(block[1], nullptr, type, column, row, &words[0], &style, &words[1]));
        compare("content", sizeof block[0]);
    }
    const std::string text = "a text longer than a string's own buffer";
    for (uint32_t length : {0u, 1u, 15u, 16u, uint32_t(text.size())}) {
        fill();
        auto *const orig = Orig<cRZString *>(ctx, 0x940d28, block[0], text.c_str(), length);
        cRZString *const ours = Adapters::ConstructString(block[1], nullptr, text.c_str(), length);
        returned("string", orig, ours);
        ++ctx.cases;
        if (orig->mString != ours->mString || orig->mString != text.substr(0, length)) ctx.Fail("string of %u differs", length);
        for (size_t i = sizeof(cRZString); i < sizeof block[0]; ++i)
            if (block[0][i] != block[1][i]) ctx.Fail("string of %u: byte %u past it written", length, unsigned(i));
        orig->~cRZString();
        ours->~cRZString();
    }
}

// ---------------------------------------------------------------------------------------------------------
// Pools

namespace {

alignas(8) uint8_t gChunks[4][0x24 * 128 + 8];
int gMallocs;
uint32_t gMallocBytes[4];
void *__cdecl StandMalloc(uint32_t bytes)
{
    if (gMallocs >= 4) std::abort();
    gMallocBytes[gMallocs] = bytes;
    return gChunks[gMallocs++];
}

struct PoolState {
    uint32_t words[4];
    std::vector<uint32_t> free;
    int mallocs;
    uint32_t bytes[4];
    std::vector<uint32_t> taken;
    std::vector<uint8_t> memory;
    bool operator==(const PoolState &) const = default;
};

} // namespace

// Also 0x940e68, 0x940e89, 0x940eaa, 0x940ec0.
DIFF_TEST(GZWinGrid_Pools, 0x945b09)
{
    shape::StandIn malloc(0x1be3b0, static_cast<void *(__cdecl *)(uint32_t)>(&RZMemory::Malloc), &StandMalloc);
    struct Kind {
        const char *name;
        uint32_t pool, size, take, give;
        void *(__cdecl *ourTake)(uint32_t);
        void(__cdecl *ourGive)(void *);
    };
    const Kind kinds[] = {
        {"contents", kContentPool, sizeof(CellContent), 0x940e68, 0x940eaa, &cGZWinGridAdapters::NewContent,
         &cGZWinGridAdapters::DeleteContent},
        {"styles", kStylePool, sizeof(CellStyle), 0x940e89, 0x940ec0, &cGZWinGridAdapters::NewStyle,
         &cGZWinGridAdapters::DeleteStyle},
    };
    for (const Kind &kind : kinds) {
        auto &pool = *GameAddress<wingrid::Pool>(kind.pool);
        uint8_t saved[sizeof pool];
        std::memcpy(saved, &pool, sizeof pool);
        for (uint32_t seed = 0; seed < 40; ++seed) {
            PoolState state[2];
            for (int side = 0; side < 2; ++side) {
                std::mt19937 rng(seed);
                PoolState &s = state[side];
                std::memset(gChunks, 0xcd, sizeof gChunks);
                gMallocs = 0;
                pool.elementSize = kind.size;
                pool.chunkBytes = kind.size * (seed % 4 == 3 ? 128 : 1 + rng() % 5);
                pool.chunks = nullptr;
                pool.freeItems = nullptr;
                const auto grow = [&] {
                    if (side == 0) Orig<void>(ctx, 0x945b09, &pool);
                    else pool.Grow();
                };
                if (seed % 3 == 0) grow();
                if (seed % 6 == 0) grow(); // with items still free: they are lost to the new chunk's
                std::vector<void *> taken;
                for (int i = 0; i < 12 && gMallocs < 4; ++i) {
                    if (taken.empty() || rng() % 3) {
                        void *const item = side == 0 ? ctx.Original<void *(__cdecl *)(uint32_t)>(kind.take)(kind.size)
                                                     : kind.ourTake(kind.size);
                        s.taken.push_back(uint32_t(reinterpret_cast<uintptr_t>(item)));
                        taken.push_back(item);
                    } else {
                        void *const item = rng() % 5 ? taken.back() : nullptr;
                        if (side == 0) ctx.Original<void(__cdecl *)(void *)>(kind.give)(item);
                        else kind.ourGive(item);
                        if (item) taken.pop_back();
                    }
                }
                std::memcpy(s.words, &pool, sizeof s.words);
                for (const wingrid::Pool::Item *item = pool.freeItems; item; item = item->next)
                    s.free.push_back(uint32_t(reinterpret_cast<uintptr_t>(item)));
                s.mallocs = gMallocs;
                for (int i = 0; i < 4; ++i) s.bytes[i] = i < gMallocs ? gMallocBytes[i] : 0;
                s.memory.assign(&gChunks[0][0], &gChunks[0][0] + sizeof gChunks);
            }
            ++ctx.cases;
            if (!(state[0] == state[1])) ctx.Fail("%s seed %u: the pools differ", kind.name, seed);
        }
        std::memcpy(&pool, saved, sizeof pool);
    }
}

// ---------------------------------------------------------------------------------------------------------
// Rectangles and the sort order

// Also 0x5c9060.
DIFF_TEST(GZWinGrid_Rects, 0x5c69b3)
{
    std::mt19937 rng(3);
    for (int i = 0; i < 4000; ++i) {
        cGZRect rects[2];
        for (cGZRect &r : rects)
            for (int32_t *side : {&r.left, &r.top, &r.right, &r.bottom}) *side = int32_t(rng() % 5) - 2;
        ++ctx.cases;
        if (Orig<bool>(ctx, 0x5c69b3, &rects[0]) != cGZWinGridAdapters::IsRectEmpty(&rects[0])) ctx.Fail("IsRectEmpty case %d", i);

        // The result may be one of the two.
        cGZRect out[2][3];
        bool any[2];
        for (int side = 0; side < 2; ++side) {
            cGZRect(&r)[3] = out[side];
            r[0] = rects[0], r[1] = rects[1], r[2] = {7, 7, 7, 7};
            cGZRect *const to = &r[i % 3];
            any[side] = side == 0 ? Orig<bool>(ctx, 0x5c9060, to, &r[0], &r[1])
                                  : cGZWinGridAdapters::UniteRects(to, nullptr, &r[0], &r[1]);
        }
        ++ctx.cases;
        if (any[0] != any[1] || std::memcmp(out[0], out[1], sizeof out[0]) != 0) ctx.Fail("UniteRects case %d", i);
    }
}

namespace {
int __cdecl CompareRows(const CellContent *a, const CellContent *b) { return a->mRow - b->mRow; }
} // namespace

DIFF_TEST(GZWinGrid_ContentOrder, 0x940fa3)
{
    CellContent contents[4];
    std::vector<CellContent *> order;
    for (int32_t i = 0; i < 4; ++i) {
        contents[i].mRow = i == 3 ? 1 : i;
        order.push_back(&contents[i]);
    }
    for (int32_t a = 0; a < 4; ++a)
        for (int32_t b = 0; b < 4; ++b)
            for (bool ascending : {false, true}) {
                wingrid::ContentOrder compare{&CompareRows, &order, ascending};
                ++ctx.cases;
                if (Orig<bool>(ctx, 0x940fa3, &compare, &a, &b) != compare(a, b)) ctx.Fail("ContentOrder %d %d %d", a, b, ascending);
            }
}

// ---------------------------------------------------------------------------------------------------------
// The tables

// Also 0x945531, 0x944e28.
DIFF_TEST(GZWinGrid_MatrixFind, 0x9454f9)
{
    const auto run = [&](int side, auto &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        using Table = std::remove_reference_t<decltype(matrix)>;
        using Value = std::remove_reference_t<decltype(*std::declval<typename Table::Item &>().value)>;
        for (int i = 0; i < 8; ++i) {
            const int32_t entry = Index(rng), at = Index(rng);
            typename Table::Line *line = nullptr;
            const bool known = side == 0 ? Orig<bool>(ctx, 0x945531, &matrix, at, &line) : matrix.FindLine(at, &line);
            out.insert(out.end(), {known, EntryWord(line)});
            if (line) {
                typename Table::Entry *found = nullptr;
                const bool has = side == 0 ? Orig<bool>(ctx, 0x9454f9, line, entry, &found)
                                           : cGZWinGridAdapters::FindEntry(line, nullptr, entry, &found);
                out.insert(out.end(), {has, EntryWord(found)});
            }
            Value **value = nullptr;
            Value ***const want = rng() % 4 ? &value : nullptr;
            out.push_back(side == 0 ? Orig<bool>(ctx, 0x944e28, &matrix, entry, at, want) : matrix.Find(entry, at, want));
            if (value) AddWords(out, *value);
        }
    };
    Tables<CellContent *>(ctx, "Find", run);
}

// Also 0x945d0e.
DIFF_TEST(GZWinGrid_MatrixSet, 0x945c08)
{
    const auto run = [&](uint32_t rva) {
        return [&ctx, rva](int side, auto &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
            for (int i = 0; i < 10; ++i) {
                const int32_t entry = Index(rng), line = Index(rng);
                std::remove_reference_t<decltype(std::declval<typename std::remove_reference_t<decltype(matrix)>::Item &>().value)>
                    value, previous;
                MakeValue(rng, value);
                MakeValue(rng, previous);
                auto *const old = rng() % 3 ? &previous : nullptr;
                out.push_back(side == 0 ? Orig<bool>(ctx, rva, &matrix, entry, line, &value, old)
                                        : matrix.Set(entry, line, &value, old));
                AddWords(out, previous);
            }
        };
    };
    Tables<CellContent *>(ctx, "Set content", run(0x945c08));
    Tables<LineFormat>(ctx, "Set format", run(0x945d0e));
}

// Also 0x946b5f, 0x946bfe, 0x949253, 0x94926d.
DIFF_TEST(GZWinGrid_MatrixRemove, 0x946b05)
{
    Tables<CellContent *>(ctx, "Remove", [&](int side, ContentMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        for (int i = 0; i < 10; ++i) {
            const int32_t entry = Index(rng), line = Index(rng);
            CellContent *removed = nullptr;
            CellContent **const want = rng() % 4 ? &removed : nullptr;
            out.push_back(side == 0 ? Orig<bool>(ctx, 0x946b05, &matrix, entry, line, want) : matrix.Remove(entry, line, want));
            AddWords(out, removed);
        }
    });
    Tables<CellContent *>(ctx, "RemoveEntries", [&](int side, ContentMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        const int32_t first = Index(rng), count = int32_t(rng() % 9) - 1;
        out.push_back(side == 0 ? Orig<bool>(ctx, 0x946b5f, &matrix, first, count) : matrix.RemoveEntries(first, count));
    });
    Tables<CellContent *>(ctx, "RemoveLines", [&](int side, ContentMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        const int32_t first = Index(rng), count = int32_t(rng() % 9) - 1;
        out.push_back(side == 0 ? Orig<bool>(ctx, 0x946bfe, &matrix, first, count) : matrix.RemoveLines(first, count));
    });
    Tables<CellContent *>(ctx, "ClearIfFlagged contents",
                          [&](int side, ContentMatrix &matrix, std::mt19937 &, std::vector<uint32_t> &out) {
                              out.push_back(side == 0 ? Orig<bool>(ctx, 0x949253, &matrix) : matrix.ClearIfFlagged());
                          });
    Tables<LineFormat>(ctx, "ClearIfFlagged formats",
                       [&](int side, FormatMatrix &matrix, std::mt19937 &, std::vector<uint32_t> &out) {
                           out.push_back(side == 0 ? Orig<bool>(ctx, 0x94926d, &matrix) : matrix.ClearIfFlagged());
                       });
}

// Also 0x945703, 0x9455b8, 0x945752, 0x9455eb, 0x94563e, 0x945190, 0x9457c1.
DIFF_TEST(GZWinGrid_MatrixExtents, 0x945555)
{
    Tables<CellContent *>(ctx, "Extents", [&](int side, ContentMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        const bool orig = side == 0;
        int32_t other = 77;
        const auto note = [&](int32_t result) { out.insert(out.end(), {uint32_t(result), uint32_t(other)}); };
        note(orig ? Orig<int32_t>(ctx, 0x945555, &matrix, &other) : matrix.MaxEntry(&other));
        note(orig ? Orig<int32_t>(ctx, 0x945703, &matrix, &other) : matrix.MinEntry(&other));
        note(orig ? Orig<int32_t>(ctx, 0x9455b8, &matrix, &other) : matrix.LastLine(&other));
        note(orig ? Orig<int32_t>(ctx, 0x945752, &matrix, &other) : matrix.FirstLine(&other));
        for (int32_t at = -2; at <= kSpan; ++at) {
            int32_t first = 5, last = 6;
            const bool inLine = orig ? Orig<bool>(ctx, 0x9455eb, &matrix, at, &first, &last) : matrix.EntrySpan(at, &first, &last);
            out.insert(out.end(), {inLine, uint32_t(first), uint32_t(last)});
            first = 5, last = 6;
            const bool inLines = orig ? Orig<bool>(ctx, 0x94563e, &matrix, at, &first, &last) : matrix.LineSpan(at, &first, &last);
            out.insert(out.end(), {inLines, uint32_t(first), uint32_t(last)});
            out.push_back(uint32_t(orig ? Orig<int32_t>(ctx, 0x945190, &matrix, at) : matrix.CountInLine(at)));
            out.push_back(uint32_t(orig ? Orig<int32_t>(ctx, 0x9457c1, &matrix, at) : matrix.CountInColumn(at)));
        }
        (void)rng;
    });
}

// Also 0x944e68.
DIFF_TEST(GZWinGrid_MatrixCollect, 0x944a5d)
{
    Tables<CellContent *>(ctx, "Collect", [&](int side, ContentMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        for (int i = 0; i < 6; ++i) {
            const int32_t firstEntry = Index(rng), lastEntry = i ? Index(rng) : INT_MAX;
            const int32_t firstLine = i ? Index(rng) : INT_MIN, lastLine = Index(rng);
            out.push_back(uint32_t(side == 0
                                       ? Orig<int32_t>(ctx, 0x944a5d, &matrix, firstEntry, lastEntry, firstLine, lastLine)
                                       : matrix.CountInRange(firstEntry, lastEntry, firstLine, lastLine)));
            ContentMatrix::Item items[kSpan * kSpan + 1];
            std::memset(items, 0x5a, sizeof items);
            ContentMatrix::Item *const to = i == 3 ? nullptr : items;
            out.push_back(uint32_t(side == 0 ? Orig<int32_t>(ctx, 0x944e68, &matrix, firstEntry, lastEntry, firstLine, lastLine, to)
                                             : matrix.Collect(firstEntry, lastEntry, firstLine, lastLine, to)));
            for (const ContentMatrix::Item &item : items) AddWords(out, item);
        }
    });
}

// ---------------------------------------------------------------------------------------------------------
// The iterators

// Also 0x940f4d, 0x940ed6.
DIFF_TEST(GZWinGrid_MatrixColumnIterator, 0x949ddc)
{
    Tables<LineFormat>(ctx, "ColumnIterator", [&](int side, FormatMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        using Iterator = FormatMatrix::ColumnIterator;
        const int32_t column = Index(rng);
        const auto begin = [&](int32_t of) {
            Iterator it;
            if (side != 0) return matrix.ColumnBegin(of);
            if (Orig<Iterator *>(ctx, 0x949ddc, &matrix, &it, of) != &it) ctx.Fail("ColumnBegin's result");
            return it;
        };
        const auto equal = [&](Iterator &a, const Iterator &b) { return side == 0 ? Orig<bool>(ctx, 0x940ed6, &a, &b) : a == b; };
        const Iterator end = matrix.ColumnEnd();
        const Iterator other = begin(Index(rng));
        Iterator it = begin(column);
        for (;;) {
            out.insert(out.end(), {it.mMatrix == &matrix, it.mLine == matrix.mLines.end(), EntryWord(it.mEntry), equal(it, end),
                                   equal(it, other), equal(it, it)});
            Iterator elsewhere = it; // the same entry reached through another line
            elsewhere.mLine = matrix.mLines.end();
            out.push_back(equal(it, elsewhere));
            if (!it.mEntry) break;
            Iterator *const same = side == 0 ? Orig<Iterator *>(ctx, 0x940f4d, &it) : &++it;
            if (same != &it) ctx.Fail("ColumnIterator++'s result");
        }
    });
}

// Also 0x949e92, 0x940f06.
DIFF_TEST(GZWinGrid_MatrixLineIterator, 0x949e51)
{
    Tables<LineFormat>(ctx, "LineIterator", [&](int side, FormatMatrix &matrix, std::mt19937 &rng, std::vector<uint32_t> &out) {
        using Iterator = FormatMatrix::LineIterator;
        const auto make = [&](bool atEnd, int32_t line) {
            Iterator it;
            if (side != 0) return atEnd ? matrix.LineEnd(line) : matrix.LineBegin(line);
            if (Orig<Iterator *>(ctx, atEnd ? 0x949e92 : 0x949e51, &matrix, &it, line) != &it) ctx.Fail("LineBegin's result");
            return it;
        };
        const auto equal = [&](Iterator &a, const Iterator &b) { return side == 0 ? Orig<bool>(ctx, 0x940f06, &a, &b) : a == b; };
        const int32_t line = Index(rng);
        const Iterator end = make(true, line);
        const Iterator other = make(false, Index(rng));
        const Iterator otherEnd = make(true, Index(rng));
        Iterator it = make(false, line);
        for (;;) {
            const bool atEnd = equal(it, end);
            out.insert(out.end(), {it.mMatrix == &matrix, EntryWord(it.mLine), atEnd, equal(it, other), equal(it, otherEnd)});
            if (it.mLine) {
                Iterator elsewhere = it; // the same entry with another line
                elsewhere.mLine = nullptr;
                out.push_back(equal(it, elsewhere));
                out.push_back(it.mEntry == it.mLine->mEntries.end());
            }
            if (atEnd || !it.mLine) break;
            out.push_back(uint32_t(it.mEntry->second.mIndex));
            ++it.mEntry;
        }
    });
}

// Also 0x86e505.
DIFF_TEST(GZWinGrid_MatrixCellIterator, 0x86e9ea)
{
    Tables<CellContent *>(
        ctx, "CellIterator",
        [&](int side, ContentMatrix &matrix, std::mt19937 &, std::vector<uint32_t> &out) {
            using Iterator = ContentMatrix::CellIterator;
            Iterator it;
            if (side != 0) it = matrix.CellBegin();
            else if (Orig<Iterator *>(ctx, 0x86e9ea, &matrix, &it) != &it) ctx.Fail("CellBegin's result");
            if (it.mLine == matrix.mLines.end()) out.push_back(it.mEntry == ContentMatrix::Entries::iterator());
            out.push_back(it.mMatrix == &matrix);
            while (it.mLine != matrix.mLines.end()) {
                out.insert(out.end(), {uint32_t(it.mLine->second.mIndex), uint32_t(it.mEntry->second.mIndex)});
                Iterator *const same = side == 0 ? Orig<Iterator *>(ctx, 0x86e505, &it) : &++it;
                if (same != &it) ctx.Fail("CellIterator++'s result");
            }
        },
        true);
}
