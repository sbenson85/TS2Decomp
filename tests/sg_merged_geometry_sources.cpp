// Differential tests for row LT3a2 (lane 261113f): the helpers cMergedGeometryNode's AddSource (0x34ef50) builds its
// pieces with. Each original at its RVA against ours on recording fakes (tests/ts_services_fixture.h).
//
// SG_BaseGeometryNode_AppendIndexRange (0x314290, __cdecl (range, vector)): the counted range world of
// tests/sg_geometry_range_fakes.h ({cursor, begin, end} of iterator fakes, the cursor at begin, past it or on another
// list, the end 0-9 places on, begin's Clone handing a clone, begin itself or the cursor), each iterator's Get (slot 5)
// answering a drawn word in eax (16-bit values with junk upper bytes, 0xffff and 0x8000 patterns among them) and logging
// it; Next logs the vector's size so far. The vector starts with 0-4 values and a capacity of its size or up to 4 more
// (so the copy grows it or not); the image's new / delete over 0x824632 / 0x824624. Compared: the event log, the range's
// three words, the vector's size, capacity and every value, every fake's count and words.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_geometry_range_fakes.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cBaseGeometryNode.h"
#include "sg/cMergedGeometryNode.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace mergedsrc_test {

using namespace svcfx;
using namespace geomrange_test;
using lotimpdisp_test::GameDelete;
using lotimpdisp_test::GameNew;
using nTSSG::cMergedPieceNames;

using IndexRange = nGZSceneGraph::cGeometryRange<uint16_t>;
using IndexIterator = nGZSceneGraph::cIGeometryIterator<uint16_t>;

inline uint32_t IndexGet(Obj *self, uint32_t *) // slot 5: the value in eax, upper bytes as drawn
{
    const uint32_t v = gCw.elements[(self->value[0] + self->value[1]) % 12][0];
    Ev(0xc0e9), Ev(v);
    return v;
}

// ---- the piece names (0x34fc00 chain): three cRZString-shaped test strings {vtable, std::string, refs} ----
// Slot 4 FromChar, 5 ToChar and 31 Sprintf log which string (0 group, 1 shape, 2 name) and what they were handed; every
// other slot is null (a call faults, and the side fails). Sprintf logs the format pointer as a word (the same on both
// sides) and reads its two variadic texts, joining them in the string.
struct TString {
    const void *const *vt;
    std::string text;
    uint32_t refs;
};
static_assert(sizeof(TString) == 0x20, "TString size");

std::vector<std::string> gNameLog;
const uint8_t *gNamesBase;

std::string Which(const TString *s)
{
    return std::to_string((reinterpret_cast<const uint8_t *>(s) - gNamesBase) / 0x20);
}

bool __fastcall NameFromChar(TString *s, void *, const char *t)
{
    gNameLog.push_back("from " + Which(s) + " " + (t ? std::string("'") + t + "'" : std::string("null")));
    s->text = t ? t : "";
    return true;
}

const char *__fastcall NameToChar(TString *s, void *)
{
    gNameLog.push_back("tochar " + Which(s));
    return s->text.c_str();
}

int __cdecl NameSprintf(TString *s, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const char *a = va_arg(args, const char *);
    const char *b = va_arg(args, const char *);
    va_end(args);
    gNameLog.push_back("sprintf " + Which(s) + " '" + (fmt ? fmt : "null") + "' '" + (a ? a : "null") + "' '" +
                       (b ? b : "null") + "'");
    s->text = std::string(a ? a : "") + "|" + (b ? b : "");
    return int(s->text.size());
}

const void *gNameVTable[34];

const char *DrawText(std::mt19937 &gen, bool allowNull)
{
    static const char *const kTexts[] = {"", "w", "wall", "fifteen chars!!", "sixteen chars!!!", "a long piece name past sixteen",
                                         "Floor_01", "ROOF"};
    if (allowNull && gen() % 10 == 0) return nullptr;
    return kTexts[gen() % 8];
}

} // namespace mergedsrc_test

using namespace mergedsrc_test;

// SG_MergedPieceNames (0x332710 SetShape, 0x350090 SetGroup, 0x34fbd0 Compose, 0x34fc00 Set): one of the four on three
// strings drawn short or long (the shape's text is read inline from its std::string, so both buffer shapes count), the
// texts handed short, long, empty or null. Compared: the strings' call log and each string's text, size and capacity.
DIFF_TEST(SG_MergedPieceNames, 0x34fc00)
{
    using SetText = void(__fastcall *)(cMergedPieceNames *, void *, const char *);
    using Compose = void(__fastcall *)(cMergedPieceNames *, void *);
    using Set = void(__stdcall *)(void *, const char *, const char *, cMergedPieceNames *);
    using A = nTSSG::cMergedGeometryNodeAdapters;
    gNameVTable[4] = reinterpret_cast<const void *>(&NameFromChar);
    gNameVTable[5] = reinterpret_cast<const void *>(&NameToChar);
    gNameVTable[31] = reinterpret_cast<const void *>(&NameSprintf);
    unsigned hits[4] = {};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x34fc00);
        const unsigned which = seed % 4;
        const char *initial[3];
        for (const char *&t : initial) t = DrawText(gen, false);
        const char *shape = DrawText(gen, which != 2);
        const char *group = DrawText(gen, which == 3);
        const uint32_t unused = gen();
        std::vector<std::string> outcome[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t raw[0x60];
            TString *strings = reinterpret_cast<TString *>(raw);
            for (unsigned k = 0; k < 3; ++k) {
                new (&strings[k]) TString{gNameVTable, initial[k], 0x100 + k};
            }
            gNamesBase = raw;
            gNameLog.clear();
            cMergedPieceNames *names = reinterpret_cast<cMergedPieceNames *>(raw);
            ctx.Mark(side ? "ours" : "original");
            switch (which) {
            case 0:
                (side ? &A::SetShape : ctx.Original<SetText>(0x332710))(names, nullptr, shape);
                break;
            case 1:
                (side ? &A::SetGroup : ctx.Original<SetText>(0x350090))(names, nullptr, group ? group : "");
                break;
            case 2:
                (side ? &A::Compose : ctx.Original<Compose>(0x34fbd0))(names, nullptr);
                break;
            case 3:
                (side ? &cMergedPieceNames::Set : ctx.Original<Set>(0x34fc00))(reinterpret_cast<void *>(uintptr_t(unused)),
                                                                                shape, group, names);
                break;
            }
            ++hits[which];
            std::vector<std::string> &out = outcome[side];
            out = gNameLog;
            for (unsigned k = 0; k < 3; ++k) {
                out.push_back("final " + std::to_string(k) + " '" + strings[k].text + "' " +
                              std::to_string(strings[k].text.size()) + " " + std::to_string(strings[k].text.capacity()) +
                              " " + std::to_string(strings[k].refs) + " " +
                              (strings[k].vt == gNameVTable ? "vt" : "other"));
                strings[k].~TString();
            }
        }
        if (outcome[0] != outcome[1]) {
            const size_t n = (std::max)(outcome[0].size(), outcome[1].size());
            for (size_t i = 0; i < n; ++i) {
                const char *a = i < outcome[0].size() ? outcome[0][i].c_str() : "-";
                const char *b = i < outcome[1].size() ? outcome[1][i].c_str() : "-";
                if (std::strcmp(a, b) != 0) {
                    ctx.Fail("seed %u (call %u) line %zu: original %s, ours %s", seed, which, i, a, b);
                    return;
                }
            }
        }
        ++ctx.cases;
    }
    if (hits[0] < 100 || hits[3] < 100) ctx.Fail("draws thin");
}

DIFF_TEST(SG_BaseGeometryNode_AppendIndexRange, 0x314290)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    using Fn = void(__cdecl *)(IndexRange *, std::vector<uint16_t> *);
    const auto original = ctx.Original<Fn>(0x314290);
    static const uint32_t kSpecial[] = {0xffff, 0x8000, 0xffff8000u, 0x0001ffffu, 0, 0x12340000u};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x314290);
        CopyWorld w = DrawCopy(gen, 1);
        for (auto &e : w.elements)
            if (gen() % 4 == 0) e[0] = kSpecial[gen() % 6];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginCopy(w);
            for (unsigned f : {tCursor, tBegin, tEnd, tCloneA, tCloneB}) F(f).Set(5, 0, 0u, &IndexGet);
            std::vector<uint16_t> v;
            v.reserve(w.initialCapacity);
            for (uint32_t i = 0; i < w.initialSize; ++i) v.push_back(uint16_t(w.initial[i][0]));
            IndexRange range{reinterpret_cast<IndexIterator *>(&F(tCursor)), reinterpret_cast<IndexIterator *>(&F(tBegin)),
                             reinterpret_cast<IndexIterator *>(&F(tEnd))};
            gCopyVector = reinterpret_cast<const uint32_t *>(&v);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(&range, &v);
            else nTSSG::AppendIndexRange(&range, &v);
            gCopyVector = nullptr;
            Blob b = Take(0);
            const auto *words = reinterpret_cast<const uint32_t *>(&range);
            for (unsigned k = 0; k < 3; ++k) b.push_back(Norm(words[k]));
            b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
            for (uint16_t x : v) b.push_back(x);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "index range copy", seed)) return;
    }
}

// SG_BaseGeometryNode_AppendWordRange (0x3bb550, __cdecl (range, vector); lane 261113g): the index test's world with
// 32-bit words (Get answers the whole drawn word: NaN and infinity patterns, 0xffffffff, sign bits among them).
// Compared as there. Path counters: nothing copied, a copy that grows the vector, one that fits, a clone of begin that
// is begin itself or the cursor.
DIFF_TEST(SG_BaseGeometryNode_AppendWordRange, 0x3bb550)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    using WordRange = nGZSceneGraph::cGeometryRange<uint32_t>;
    using WordIterator = nGZSceneGraph::cIGeometryIterator<uint32_t>;
    using Fn = void(__cdecl *)(WordRange *, std::vector<uint32_t> *);
    const auto original = ctx.Original<Fn>(0x3bb550);
    static const uint32_t kSpecial[] = {0xffffffffu, 0x80000000u, 0x7fc00001u, 0xff800000u, 0, 0x0000ffffu};
    unsigned paths[4] = {};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3bb550);
        CopyWorld w = DrawCopy(gen, 1);
        for (auto &e : w.elements)
            if (gen() % 4 == 0) e[0] = kSpecial[gen() % 6];
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginCopy(w);
            for (unsigned f : {tCursor, tBegin, tEnd, tCloneA, tCloneB}) F(f).Set(5, 0, 0u, &IndexGet);
            std::vector<uint32_t> v;
            v.reserve(w.initialCapacity);
            for (uint32_t i = 0; i < w.initialSize; ++i) v.push_back(w.initial[i][0]);
            const size_t before = v.size(), capacity = v.capacity();
            WordRange range{reinterpret_cast<WordIterator *>(&F(tCursor)), reinterpret_cast<WordIterator *>(&F(tBegin)),
                            reinterpret_cast<WordIterator *>(&F(tEnd))};
            gCopyVector = reinterpret_cast<const uint32_t *>(&v);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(&range, &v);
            else nTSSG::AppendWordRange(&range, &v);
            gCopyVector = nullptr;
            Blob b = Take(0);
            const auto *words = reinterpret_cast<const uint32_t *>(&range);
            for (unsigned k = 0; k < 3; ++k) b.push_back(Norm(words[k]));
            b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
            for (uint32_t x : v) b.push_back(x);
            CaptureFakes(b);
            outcome[side] = b;
            if (side == 1) {
                ++paths[v.size() == before ? 0 : v.capacity() != capacity ? 1 : 2];
                if (w.beginClone == tBegin || w.beginClone == tCursor) ++paths[3];
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "word range copy", seed)) return;
    }
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}
