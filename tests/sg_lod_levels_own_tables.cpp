// Differential test for the scene graph's vtables (lane VK; cLODLevelsTable's since lane 261202a): cLODLevelsTable's
// compiler tables (a real class: the vtable pairs of tests/vt_pairs.cpp), its LOD command's owned vtable
// (src/sg/cLODLevelsTables.cpp), and cBranchNodesIIDFilter's (src/misc/SmallVirtuals.cpp): what an image-free program
// stores in place of the image's tables (standalone/owned_statics.cpp aliases the owned statics to them).
//
// The command's slots: its other slots are the image's cCommand or include command entries (so ours are those of our
// tables), and its Execute / GetName are the members the hooks install; then the command's name through each table.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/CommandParser.h"
#include "gz/cBaseParser.h"
#include "hook/hooks.h"
#include "misc/SmallVirtuals.h"
#include "sg/cLODLevels.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <new>
#include <random>
#include <string>

extern "C" const void *ts2_own_vt_e7d72c[10]; // cCommand's (gz/CommandParserTables.cpp)
extern "C" const void *ts2_own_vt_e7cf54[2];  // cBranchNodesIIDFilter's (misc/SmallVirtuals.cpp)

using nGZCommandParser::cBaseParser;
using nGZSceneGraph::cLODCommand;
using nGZSceneGraph::cLODLevelsTable;

namespace {

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

template <typename T> const void *Member(T pmf)
{
    const void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

constexpr uint32_t kCommandVTable = 0xe7d72c;
constexpr uint32_t kIncludeCommandVTable = 0xe7dc6c;

} // namespace

// Our tables against the image's (the pairs registered in tests/vt_pairs.cpp): the virtual base tables' words are the
// image's; the primary table's slots 1..4 are cBaseParser's own on both sides (the image's its image entries, ours our
// cBaseParser's); the faces' slots are checked by LODLevelsTable_FaceThunks and the body tests; and each side's whole
// object holds its own side's tables and dispatches slot for slot through them: the same results.
DIFF_TEST(LODLevelsTable_VTables, 0xe767b8)
{
    struct Vb {
        const char *name;
        uint32_t image;
        size_t count;
    };
    for (const Vb &t : {Vb{"vbtable", cLODLevelsTable::kVbTable, 3}, Vb{"cIBaseParser vbtable", cLODLevelsTable::kParserFaceVbTable, 2}}) {
        ++ctx.cases;
        const void *ours = vtpair::OurTable(t.image);
        if (!ours) ctx.Fail("%s: no pair registered", t.name);
        else if (std::memcmp(GameAddress<int32_t>(t.image), ours, 4 * t.count) != 0) ctx.Fail("%s: differs from the image's", t.name);
    }
    {
        const uint32_t *image = GameAddress<uint32_t>(cLODLevelsTable::kVTable), *imageBase = GameAddress<uint32_t>(cBaseParser::kVTable);
        void **ours = vtpair::OurTable(cLODLevelsTable::kVTable), **oursBase = vtpair::OurTable(cBaseParser::kVTable);
        for (size_t i = 1; i <= 4; ++i) {
            ++ctx.cases;
            if (image[i] != imageBase[i]) ctx.Fail("primary slot %zu: the image's is not cBaseParser's", i);
            if (!ours || !oursBase || ours[i] != oursBase[i]) ctx.Fail("primary slot %zu: ours is not our cBaseParser's", i);
        }
    }

    // Dispatch on whole objects (the original's built by the image's constructor, ours by our constructor), both initialised.
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    using Fn0 = uint32_t(__thiscall *)(void *);
    using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
    using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    using QiFn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    std::mt19937 gen(0xe767b8);
    for (int round = 0; round < 8; ++round) {
        const int32_t version = round == 0 ? -1 : static_cast<int32_t>(gen());
        const uint32_t lowest = gen() % 8, highest = lowest + gen() % 8, field = gen();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            auto *t = static_cast<cLODLevelsTable *>(::operator new(cLODLevelsTable::kSize));
            auto *bytes = reinterpret_cast<uint8_t *>(t);
            if (side == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xab6b00)(t, 1);
                ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0xab7203)(bytes + 0x1c4, round & 1);
            } else {
                new (t) cLODLevelsTable;
                t->Initialise(static_cast<uint8_t>(round & 1));
            }
            const vtpair::Side who = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
            struct Word {
                const char *name;
                size_t off;
                uint32_t rva;
            };
            for (const Word &w : {Word{"primary", 0, cLODLevelsTable::kVTable}, Word{"vbtable", 8, cLODLevelsTable::kVbTable},
                                  Word{"cIGZUnknown", 0x1bc, cLODLevelsTable::kUnknownVTable},
                                  Word{"cIBaseParser", 0x1c4, cLODLevelsTable::kParserVTable},
                                  Word{"cIBaseParser vbtable", 0x1c8, cLODLevelsTable::kParserFaceVbTable}}) {
                ++ctx.cases;
                uint32_t stored;
                std::memcpy(&stored, bytes + w.off, 4);
                if (!vtpair::IsTableOf(stored, who, w.rva)) ctx.Fail("side %d: the %s word is not its side's table", side, w.name);
            }
            auto *o = static_cast<cBaseParser *>(t);
            uint8_t *unknown = bytes + 0x1bc, *parser = bytes + 0x1c4;
            auto **uv = *reinterpret_cast<void ***>(unknown);
            auto **pv = *reinterpret_cast<void ***>(parser);
            auto **vt = *reinterpret_cast<void ***>(bytes);
            std::string &s = got[side];
            auto word = [&](uint32_t v) { s += " " + Hex(v); };
            word(reinterpret_cast<Fn0>(pv[40])(parser));                    // CommandCount
            word(reinterpret_cast<Fn0>(pv[42])(parser) & 0xff);             // IsInitialised
            word(reinterpret_cast<Fn0>(pv[43])(parser) & 0xff);             // IsCaseSensitive
            word(reinterpret_cast<Fn1>(pv[49])(parser, P("LOD")) & 0xff);   // HasCommand
            word(reinterpret_cast<Fn0>(pv[45])(parser));                    // GetVersion
            o->mVersion = version;
            word(reinterpret_cast<Fn0>(pv[45])(parser));
            reinterpret_cast<Fn2>(pv[2])(parser, lowest, highest);          // SetVersionRange
            word(reinterpret_cast<Fn0>(pv[45])(parser));
            word(static_cast<uint32_t>(o->mVersion));
            reinterpret_cast<Fn0>(pv[11])(parser);                          // the no-op
            word(reinterpret_cast<Fn0>(pv[47])(parser));                    // GetLine
            word(reinterpret_cast<Fn0>(uv[1])(unknown));                    // AddRef
            word(reinterpret_cast<Fn0>(uv[1])(unknown));
            word(reinterpret_cast<Fn0>(uv[2])(unknown));                    // Release
            for (uint32_t iid : {1u, 0x95035f4u, 0x1234u}) {                // QueryInterface
                void *out = nullptr;
                word(reinterpret_cast<QiFn>(uv[0])(unknown, iid, &out) & 0xff);
                s += " " + (out ? Hex(P(out) - P(bytes)) : std::string("null"));
                if (out) word(reinterpret_cast<Fn0>(uv[2])(unknown));
            }
            reinterpret_cast<Fn0>(pv[9])(parser);                           // Reset on the empty levels
            word(static_cast<uint32_t>(t->mLevels.size()));
            for (uint32_t value : {0x1234u + round, 0u, 0xffffffffu, field}) { // the folded setter and getter (slots 2, 3)
                reinterpret_cast<Fn1>(vt[2])(bytes, value);
                word(reinterpret_cast<Fn0>(vt[3])(bytes));
            }
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xab6c50)(t, 1);
            else reinterpret_cast<Fn1>(vt[0])(bytes, 1);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s / %s", round, got[0].c_str(), got[1].c_str());
    }
}

DIFF_TEST(LODCommand_OwnTable, 0xe76914)
{
    const uint32_t base = P(GameAddress<void>(0));
    const uint32_t *image = GameAddress<uint32_t>(cLODCommand::kVTable);
    const uint32_t *command = GameAddress<uint32_t>(kCommandVTable);
    const uint32_t *include = GameAddress<uint32_t>(kIncludeCommandVTable);
    for (size_t i = 0; i < std::size(cLODCommand::kOwnVTable); ++i) {
        ++ctx.cases;
        const void *ours = cLODCommand::kOwnVTable[i];
        if (i == 4 || i == 5) {
            const HookSpec *h = HookAt(image[i] - base);
            const void *member = i == 4 ? Member(&cLODCommand::Execute) : Member(&cLODCommand::GetName);
            if (!h) ctx.Fail("slot %zu: the image's entry %x is not hooked", i, image[i] - base);
            if (ours != member) ctx.Fail("slot %zu: ours is not the member the hook's adapter forwards to", i);
            continue;
        }
        // cCommand's entry where the image's is cCommand's (0..2, 6..8), else cCommandT's (the include command's: 3, 9).
        if (image[i] == command[i]) {
            if (ours != ts2_own_vt_e7d72c[i]) ctx.Fail("slot %zu: ours is not our cCommand table's", i);
        } else if (image[i] == include[i]) {
            // The include command is a real class now: the image's cCommandT entries are CommandLayout's (gz/CommandLayout.h).
            const void *layout = i == 3 ? Member(&nGZCommandParser::cCommandT::SetContextAdjusted)
                                        : Member(&nGZCommandParser::cCommandT::DeletingDestructor);
            if ((i != 3 && i != 9) || ours != layout) ctx.Fail("slot %zu: ours is not CommandLayout's cCommandT member", i);
        } else {
            ctx.Fail("slot %zu: the image's entry %x is neither cCommand's nor the include command's", i, image[i] - base);
        }
    }
    // The name through each table.
    alignas(4) uint8_t junk[16] = {};
    using Fn = const char *(__thiscall *)(void *);
    const char *a = reinterpret_cast<Fn>(image[5])(junk);
    const char *b = reinterpret_cast<Fn>(cLODCommand::kOwnVTable[5])(junk);
    ++ctx.cases;
    if (!a || !b || std::strcmp(a, b) != 0) ctx.Fail("the names differ");
}

DIFF_TEST(cBranchNodesIIDFilter_OwnTable, 0xe7cf54)
{
    const uint32_t base = P(GameAddress<void>(0));
    const uint32_t *image = GameAddress<uint32_t>(nRZSceneGraph::cBranchNodesIIDFilter::kVTable);
    for (size_t i = 0; i < std::size(ts2_own_vt_e7cf54); ++i) {
        ++ctx.cases;
        const HookSpec *h = HookAt(image[i] - base);
        if (!h) ctx.Fail("slot %zu: the image's entry %x is not hooked", i, image[i] - base);
        else if (h->replacement != ts2_own_vt_e7cf54[i])
            ctx.Fail("slot %zu: ours is %p, the hook of %x installs %p", i, ts2_own_vt_e7cf54[i], image[i] - base, h->replacement);
    }
}
