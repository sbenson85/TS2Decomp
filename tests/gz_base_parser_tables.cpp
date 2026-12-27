// Differential test for cBaseParser's tables (src/gz/cBaseParser.h, a real class since lane 261201s): the compiler's
// primary vtable, its two face vtables and its two virtual base tables, which our constructor stores where the
// original's stores the image's (the pairs are registered in tests/vt_pairs.cpp), and the pure tables of the virtual
// bases (cBaseParserTables.cpp, still stored by the hand-built derived parsers).
//
// The virtual base tables' words are the image's. The vtables' slots are checked by what they do: whole parsers, the
// original's built by the image's constructor (the image's tables), ours by ours (our tables), dispatched slot for
// slot through each side's own table words; the same results. The pure tables are _purecall throughout, as the image's
// are one entry throughout.
#include "difftest.h"
#include "gz_base_parser_form.h"
#include "vt_pairs.h"

#include "gz/cBaseParser.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

extern "C" int __cdecl _purecall();

using nGZCommandParser::cBaseParser;

namespace {

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

std::string Hex(uint32_t v)
{
    char b[16];
    std::snprintf(b, sizeof(b), "%x", v);
    return b;
}

std::string Text(const char *s) { return s ? std::string("'") + s + "'" : std::string("null"); }

} // namespace

DIFF_TEST(cBaseParser_OwnTables, 0xe7db24)
{
    const uint32_t base = P(GameAddress<void>(0));

    // The virtual base tables: the image's words.
    struct Vb { const char *name; uint32_t image; size_t count; };
    for (const Vb &t : {Vb{"vbtable", cBaseParser::kVbTable, 3}, Vb{"cIBaseParser vbtable", cBaseParser::kParserFaceVbTable, 2}}) {
        ++ctx.cases;
        const void *ours = vtpair::OurTable(t.image);
        if (!ours) ctx.Fail("%s: no pair registered", t.name);
        else if (std::memcmp(GameAddress<int32_t>(t.image), ours, 4 * t.count) != 0) ctx.Fail("%s: differs from the image's", t.name);
    }

    // The pure tables: the image's one entry (0x8261ba, _purecall) throughout, ours the toolchain's _purecall throughout.
    struct Pure { const char *name; uint32_t image; const void *const *ours; size_t count; };
    const Pure pures[] = {
        {"cIGZUnknown", cBaseParser::kIGZUnknownVTable, cBaseParser::kOwnPureUnknownVTable, 3},
        {"cIBaseParser", cBaseParser::kIBaseParserVTable, cBaseParser::kOwnPureParserVTable, 51},
        {"cIBaseParser's cIGZUnknown", cBaseParser::kIBaseParserUnknownVTable, cBaseParser::kOwnPureUnknownVTable, 3},
    };
    for (const Pure &t : pures) {
        const uint32_t *image = GameAddress<uint32_t>(t.image);
        for (size_t i = 0; i < t.count; ++i) {
            ++ctx.cases;
            if (image[i] - base != 0x8261ba) ctx.Fail("%s pure slot %zu: the image's entry is %x", t.name, i, image[i] - base);
            if (t.ours[i] != reinterpret_cast<const void *>(&_purecall)) ctx.Fail("%s pure slot %zu: ours is not _purecall", t.name, i);
        }
    }

    // Dispatch on whole parsers.
    using Fn0 = uint32_t(__thiscall *)(void *);
    using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
    using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
    using FnS = uint32_t(__thiscall *)(void *, const char *);
    using FnT = const char *(__thiscall *)(void *);
    using FnST = const char *(__thiscall *)(void *, const char *);
    std::mt19937 gen(0xe7db24);
    for (int round = 0; round < 8; ++round) {
        const int32_t version = round == 0 ? -1 : static_cast<int32_t>(gen());
        const uint32_t lowest = gen() % 8, highest = lowest + gen() % 8, field = gen();
        std::string got[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) static uint8_t memory[2][sizeof(cBaseParser) + 0x10];
            auto *o = reinterpret_cast<cBaseParser *>(memory[side]);
            uint8_t *bytes = memory[side];
            if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xafd800)(o, 1);
            else nGZCommandParser::ConstructBaseParser(o, 1);
            uint8_t *unknown = bytes + 8 + cBaseParser::kUnknownOffset, *parser = bytes + 8 + cBaseParser::kParserOffset;
            // Each side's object holds its own side's tables.
            const vtpair::Side who = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
            struct Word { const char *name; const void *at; uint32_t rva; };
            for (const Word &w : {Word{"primary", bytes, cBaseParser::kVTable}, Word{"vbtable", bytes + 8, cBaseParser::kVbTable},
                                  Word{"cIGZUnknown", unknown, cBaseParser::kUnknownVTable},
                                  Word{"cIBaseParser", parser, cBaseParser::kParserVTable},
                                  Word{"cIBaseParser vbtable", parser + 4, cBaseParser::kParserFaceVbTable}}) {
                ++ctx.cases;
                if (!vtpair::IsTableOf(vtpair::WordAt(w.at), who, w.rva)) ctx.Fail("side %d: the %s word is not its side's table", side, w.name);
            }
            auto **uv = *reinterpret_cast<void ***>(unknown);
            auto **pv = *reinterpret_cast<void ***>(parser);
            auto **vt = *reinterpret_cast<void ***>(o);
            std::string &s = got[side];
            auto word = [&](uint32_t v) { s += " " + Hex(v); };
            word(reinterpret_cast<Fn0>(pv[40])(parser));        // CommandCount
            word(reinterpret_cast<Fn0>(pv[42])(parser) & 0xff); // IsInitialised
            word(reinterpret_cast<Fn0>(pv[43])(parser) & 0xff); // IsCaseSensitive
            word(reinterpret_cast<Fn0>(pv[45])(parser));        // GetVersion
            o->mVersion = version;
            word(reinterpret_cast<Fn0>(pv[45])(parser));
            reinterpret_cast<Fn2>(pv[2])(parser, lowest, highest); // SetVersionRange
            word(reinterpret_cast<Fn0>(pv[45])(parser));
            word(static_cast<uint32_t>(o->mVersion));
            reinterpret_cast<Fn0>(pv[11])(parser);               // the no-op
            word(reinterpret_cast<Fn0>(pv[47])(parser));        // GetLine
            s += " " + Text(reinterpret_cast<FnT>(pv[28])(parser)); // GetNamespacePath
            s += " " + Text(reinterpret_cast<FnST>(pv[27])(parser, "undefined")); // FindVariable
            word(reinterpret_cast<FnS>(pv[48])(parser, "undefined") & 0xff); // HasDefinition
            word(reinterpret_cast<FnS>(pv[49])(parser, "undefined") & 0xff); // HasCommand
            word(reinterpret_cast<Fn0>(uv[1])(unknown));        // AddRef
            word(reinterpret_cast<Fn0>(uv[1])(unknown));
            word(reinterpret_cast<Fn0>(uv[2])(unknown));        // Release
            word(o->mRefCount);
            for (uint32_t value : {0x1234u + round, 0u, 0xffffffffu, field}) {
                reinterpret_cast<Fn1>(vt[2])(o, value);          // SetDefinitionLevel
                word(reinterpret_cast<Fn0>(vt[3])(o));           // GetDefinitionLevel
                word(o->mDefinitionLevel);
            }
            parserform::TearDownParser(*o);
        }
        ++ctx.cases;
        if (got[0] != got[1]) ctx.Fail("round %d: %s / %s", round, got[0].c_str(), got[1].c_str());
    }
}
