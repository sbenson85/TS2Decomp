// Differential tests for the parsers of the catalogue's roof pattern and user tool proxy scripts
// (src/ts/cTSProductCatalogObjectsParser.h), with the eight commands they register. Each script's lines run on a parser the image
// built and on ours. The image's parser makes the image's products, ours makes ours; the errors and all members of all products
// are compared after every line.
//
// Covered, by table:
//   primary         slot 0 0xc1db2e 0xc1e25e, a proxy parser's HasProduct 0xc1e47d and HasDuplicateProducts 0xc1e388
//   cIBaseParser    Initialise 0xc1df44 0xc1e563
//   the commands (Execute, GetName), in the order they are registered
//     roof patterns     roofPattern 0xc1dc54 0xc1e14f, rooftop 0xc1dddd 0xc1e15b, rooftopbump 0xc1dd68 0xc1e155, roofunder 0xc1dec7
//                       0xc1e167, roofedges 0xc1dbdf 0xc1e149, rooftrim 0xc1de52 0xc1e161, mayUseBump 0xc1db50 0xc1e143
//     user tool proxies userToolProxy 0xc1e280 0xc1e5cc
//
// Not compared:
// - The original gives the number of an id used twice to a "%s": 0xc1dc54 (0xc1dd3d), 0xc1e280 (0xc1e35d). Ours gives the script's
//   word. The scripts here use ids whose number is the address of a text that is the word itself, so that both read the same.
// - A command that fills in the last product runs only once there is one: GetProductAt (0xc1864e) reads the list at -1
//   unchecked, and the commands call through what it answers: 0xc1db50 (0xc1dbad), 0xc1dbdf (0xc1dc23), 0xc1dd68 (0xc1ddac),
//   0xc1dddd (0xc1de21), 0xc1de52 (0xc1de96), 0xc1dec7 (0xc1df0b).
// - A proxy parser is asked only about products that are user tool proxies: 0xc1e47d calls through the candidate's interface
//   unchecked (0xc1e4c1). Its own products need not be.
// - The order in which a destructor frees the commands and the lists of the base class is cBaseParser's and the library's:
//   0xc1dad6 (0xc1db29), 0xc1e206 (0xc1e259). The same blocks are freed, which is compared.
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc1da3d (0xc1da4d-0xc1da7b), 0xc1e16d
//   (0xc1e17d-0xc1e1ab). The class's own tables overwrite them before anything reads them, so only the finished object is
//   compared. The members of cBaseParser and cTSProductParser are compared through what the parser does: those classes have tests
//   of their own.
#include "ts_product_catalog_objects_fixture.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "ts/cTSProductCatalogObjectsParser.h"
#include "ts_services_fixture.h"

#include <windows.h>

#include <algorithm>
#include <memory>

using namespace objfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductRoofPatternParser", cTSProductRoofPatternParser::kPrimaryVTable, &OwnVTable<cTSProductRoofPatternParser, 0>},
    {"cTSProductRoofPatternParser cIGZUnknown", cTSProductRoofPatternParser::kRootVTable, &OwnVTable<cTSProductRoofPatternParser, 0x1d0>},
    {"cTSProductRoofPatternParser cIBaseParser", cTSProductRoofPatternParser::kParserVTable,
     &OwnVTable<cTSProductRoofPatternParser, 0x1d8>},
    {"cTSProductUserToolProxyParser", cTSProductUserToolProxyParser::kPrimaryVTable, &OwnVTable<cTSProductUserToolProxyParser, 0>},
    {"cTSProductUserToolProxyParser cIGZUnknown", cTSProductUserToolProxyParser::kRootVTable,
     &OwnVTable<cTSProductUserToolProxyParser, 0x1d0>},
    {"cTSProductUserToolProxyParser cIBaseParser", cTSProductUserToolProxyParser::kParserVTable,
     &OwnVTable<cTSProductUserToolProxyParser, 0x1d8>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr vtpair::Side kSides[] = {vtpair::Side::Original, vtpair::Side::Ours};

struct ParserClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    uint32_t primary, unknown, parser; // the tables
    uint32_t baseUnknown, baseParser;  // those of the base class
    const ProductClass *product;       // what its script makes
    const char *maker;                 // the command that makes a product
    std::vector<const char *> commands; // the others, which fill in the last one
};

template <class T, class TBase>
ParserClass DescribeParser(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor,
                           const uint8_t *ourDestructor, const ProductClass &product, const char *maker, std::vector<const char *> commands)
{
    return {name,           constructor,      destructor,         ourConstructor,       ourDestructor, T::kPrimaryVTable,
            T::kRootVTable, T::kParserVTable, TBase::kRootVTable, TBase::kParserVTable, &product,      maker,
            std::move(commands)};
}

const ParserClass kPatternParser = DescribeParser<cTSProductRoofPatternParser, cTSProduct32BitGUIDParser>(
    "cTSProductRoofPatternParser", 0xc1da3d, 0xc1dad6, &AN_cTSProductRoofPatternParser_Constructor,
    &AN_cTSProductRoofPatternParser_Destructor, kPattern, "roofPattern",
    {"rooftop", "rooftopbump", "roofunder", "roofedges", "rooftrim", "mayUseBump"});
const ParserClass kProxyParser = DescribeParser<cTSProductUserToolProxyParser, cTSProductParser>(
    "cTSProductUserToolProxyParser", 0xc1e16d, 0xc1e206, &AN_cTSProductUserToolProxyParser_Constructor,
    &AN_cTSProductUserToolProxyParser_Destructor, kProxy, "userToolProxy", {});

cTSProductParser *BuildParser(difftest::Context &ctx, const ParserClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(cTSProductParser::kSize);
    std::memset(memory, 0xc9, cTSProductParser::kSize);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProductParser *>(memory);
}

template <class Body> bool Guarded(Log &log, Body body)
{
    try {
        body();
        return true;
    } catch (const nGZCommandParser::cError &error) {
        log.push_back("error " + Quoted(error.GetText()));
        return false;
    }
}

void DumpProducts(Log &log, const ParserClass &c, cTSProductParser *parser)
{
    const uint32_t iid = c.product->faces.back().iid; // the class's own interface
    const int32_t count = parser->GetProductCount();
    log.push_back(Format("%d products, some the same: %d", count, parser->HasDuplicateProducts()));
    for (int32_t i = 0; i < count; ++i) {
        void *out = nullptr;
        parser->GetProductAt(i, iid, &out);
        cTSProduct *const product = ObjectOf(*c.product, iid, out);
        DumpMembers(log, *c.product, product);
        product->Release();
    }
}

void SetId(const ProductClass &c, cTSProduct *product, uint32_t id)
{
    if (&c == &kPattern) {
        static_cast<cTSProductRoofPattern *>(product)->SetRoofPatternId(id);
    } else {
        static_cast<cTSProductUserToolProxy *>(product)->SetUserToolClassId(id);
    }
}

// ---- ids ----

constexpr unsigned kIdWords = 6;

// The ids of the scripts: each parser makes of each the address of the word itself (see the header comment). EvalUint rounds a
// float by adding 1.5 * 2^23 and taking the bits, so a roof pattern's word is the number whose bits come out as the address; a
// proxy's is the address in hexadecimal.
const char *IdWord(const ParserClass &c, unsigned which)
{
    constexpr size_t kSpacing = 0x40, kStep = 0x100000;
    constexpr uintptr_t kFirst = 0x10000000, kLast = 0x34000000; // the numbers for these are finite and far above 1.5 * 2^23
    static char *const block = [] {
        for (uintptr_t at = kFirst; at < kLast; at += kStep) {
            if (void *const page = VirtualAlloc(reinterpret_cast<void *>(at), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) {
                return static_cast<char *>(page);
            }
        }
        return static_cast<char *>(nullptr);
    }();
    if (!block) return "no-block"; // not a number: the scripts then make no product, which the coverage counts catch
    which %= kIdWords;
    const bool hexadecimal = &c == &kProxyParser;
    char *const word = block + (hexadecimal ? kIdWords + which : which) * kSpacing;
    const auto address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(word));
    if (hexadecimal) {
        std::snprintf(word, kSpacing, which % 3 == 0 ? "0x%X" : "%x", address);
    } else {
        const uint32_t bits = address + 0x4b400000;
        float number;
        std::memcpy(&number, &bits, sizeof(number));
        std::snprintf(word, kSpacing, "%.0f", number);
    }
    return word;
}

// ---- constructors and destructors ----

// As the most derived: the tables and the state. As the base part of a bigger object: the tables and vtordisps go where that
// object's virtual base table says, and nothing between the members and them is written.
void CheckConstruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
        DumpTables(logs[side], reinterpret_cast<const uint8_t *>(parser), kSides[side], 8, c.primary, {{c.unknown, false}, {c.parser, true}});
        DumpProducts(logs[side], c, parser);
        logs[side].push_back(Format("state %x, initialised %d", vtpair::WordAt(parser, 4), parser->IsInitialised()));
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    static const int32_t kOffsets[] = {-8, 0x228, 0x240}, kFaceOffsets[] = {-4, -0x1c};
    constexpr size_t kBlock = 0x280, kMembers = cTSProductParser::kSize - 0x14; // a parser ends with its virtual bases
    std::vector<uint8_t> bytes[2];
    auto *const block = static_cast<uint8_t *>(::operator new(kBlock));
    for (int side = 0; side < 2; ++side) {
        std::memset(block, 0xb7, kBlock);
        const int32_t *const table = kOffsets, *const faceTable = kFaceOffsets;
        std::memcpy(block + 8, &table, 4);
        std::memcpy(block + 8 + kOffsets[2] + 4, &faceTable, 4);
        const Constructor construct = side == 0 ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
        const Destructor destroy = side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor);
        difftest::AllocationCounter counter;
        construct(block, 0);
        {
            difftest::NotCounted ownBookkeeping;
            bytes[side].assign(block, block + kBlock);
        }
        destroy(block);
        counter.Stop();
        if (counter.Blocks() != 0) ctx.Fail("%s as a base part, side %d: %lld blocks left", c.name, side, counter.Blocks());
    }
    ::operator delete(block);
    ++ctx.cases;
    if (!vtpair::Same(vtpair::WordAt(bytes[0].data()), vtpair::WordAt(bytes[1].data()))) ctx.Fail("%s as a base part: the table", c.name);
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data() + kMembers, bytes[1].data() + kMembers, kBlock - kMembers);
    if (at != kBlock - kMembers) ctx.Fail("%s as a base part: byte %zx differs", c.name, kMembers + at);
}

// A parser with or without its commands lets its products go and frees all it has. The test keeps a reference to the products to
// see them go: they are the last.
void CheckDestruct(difftest::Context &ctx, const ParserClass &c, bool initialised, bool deleting, uint32_t flags)
{
    Log logs[2];
    for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
        for (int side = 0; side < 2; ++side) {
            Log log;
            cTSProduct *products[3];
            difftest::AllocationCounter counter;
            cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
            if (initialised) parser->Initialise(1);
            for (uint32_t i = 0; i < 3; ++i) {
                products[i] = Build(ctx, *c.product, kSides[side]);
                products[i]->AddRef();
                SetId(*c.product, products[i], i);
                if (!parser->AddProduct(products[i])) ctx.Fail("%s: a product was refused", c.name);
            }
            void *result = parser;
            bool freed;
            {
                difftest::FreeRecorder frees;
                if (deleting) {
                    result = SlotOf<Deleting>(parser, 0)(parser, flags);
                } else {
                    (side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(parser);
                }
                frees.Stop();
                freed = frees.Freed(parser);
                difftest::NotCounted ownBookkeeping;
                if (frees.Overflowed()) ctx.Fail("%s destructor, side %d: too many frees to record", c.name, side);
                for (size_t i = 0; i < frees.Count(); ++i) {
                    log.push_back(Format("freed %4zu%s", frees.Size(i), frees.Pointer(i) == parser ? " (the object)" : ""));
                }
                std::sort(log.begin(), log.end());
            }
            if (!freed) ::operator delete(parser);
            uint32_t left = 0;
            for (cTSProduct *product : products) left += product->Release();
            counter.Stop();
            log.push_back(Format("returned the object: %d, freed it: %d, %u references left, %lld blocks left", result == parser, freed, left,
                                 counter.Blocks()));
            if (left != 0) ctx.Fail("%s destructor, side %d: %u references to the products left", c.name, side, left);
            if (time == 1 && counter.Blocks() != 0) ctx.Fail("%s destructor, side %d: %lld blocks left", c.name, side, counter.Blocks());
            logs[side].swap(log);
        }
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
}

void CheckDestruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    for (bool initialised : {false, true}) {
        CheckDestruct(ctx, c, initialised, false, 0);
        for (uint32_t flags : {0u, 1u, 2u}) CheckDestruct(ctx, c, initialised, true, flags);
    }
}

// ---- scripts ----

// The arguments command `name` takes, or now and then a wrong number of them or a wrong word.
std::string ArgumentsFor(Rng &rng, const std::string &name)
{
    static const char *const kNames[] = {"Roof_Top_Slate", "\"Two Words\"", "\"\"", "TEXTURE", "a.b-C", "7"};
    static const char *const kBools[] = {"true", "false", "1", "0", "True", "yes", "off", "(1 + 1)", "what"};
    const unsigned odd = rng() % 16;
    if (odd == 0) return "";
    if (odd == 1) return " one two three";
    return std::string(" ") + (name == "mayUseBump" ? kBools[rng() % 9] : kNames[rng() % 6]);
}

struct Coverage {
    int products = 0, duplicates = 0, errors = 0, lines = 0;
};

void RunScript(difftest::Context &ctx, Log &log, const ParserClass &c, vtpair::Side side, unsigned seed, Coverage &coverage)
{
    Rng rng(seed);
    cTSProductParser *const parser = BuildParser(ctx, c, side);
    log.push_back(Format("Initialise %d", parser->Initialise(rng() % 2)));
    for (int step = 0; step < 60; ++step) {
        const int32_t before = parser->GetProductCount();
        const unsigned what = rng() % 24;
        if (what == 0) {
            parser->Reset(); // as the catalogue does before the next file
            log.push_back("Reset");
            DumpProducts(log, c, parser);
            continue;
        }
        std::string line;
        if (what < 3) {
            line = Format("version %u", rng() % 4);
        } else if (c.commands.empty() || before == 0 || rng() % 8 == 0) {
            line = c.maker;
            if (rng() % 8 == 0) {
                line += rng() % 2 ? "" : " 1 2";
            } else {
                line += std::string(" ") + IdWord(c, rng());
            }
        } else {
            const std::string name = c.commands[rng() % c.commands.size()];
            line = name + ArgumentsFor(rng, name);
        }
        log.push_back(line);
        ++coverage.lines;
        if (!Guarded(log, [&] { parser->RunLine(line.c_str()); })) {
            ++coverage.errors;
            if (log.back().find("used twice") != std::string::npos) ++coverage.duplicates;
        }
        if (parser->GetProductCount() > before) ++coverage.products;
        log.push_back(Format("version %d", parser->GetVersion()));
        DumpProducts(log, c, parser);
    }
    delete parser;
}

void CheckScripts(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Coverage coverage;
    for (unsigned seed = 1; seed <= 150 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) RunScript(ctx, logs[side], c, kSides[side], seed, coverage);
        CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
    }
    if (coverage.products < 300 || coverage.errors < 500 || coverage.duplicates < 200) {
        ctx.Fail("%s: only %d products, %d errors and %d ids used twice in %d lines", c.name, coverage.products, coverage.errors,
                 coverage.duplicates, coverage.lines);
    }
}

// What each word makes, one script each: a word that is no number has no id in common with another here.
void CheckIdWords(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    for (const char *word : {"0", "7", "0x2f", "2F", "ffffffff", "0XABCDEF01", "123456789a", "12z4", "zz", "(3 + 4)", "2.5", "-3", "\"\"",
                             "\" 1f\"", "wrong("}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
            parser->Initialise(0);
            logs[side].push_back(word);
            Guarded(logs[side], [&] { parser->RunLine((std::string(c.maker) + " " + word).c_str()); });
            DumpProducts(logs[side], c, parser);
            delete parser;
        }
        CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
    }
}

// Every line of a script with all commands, errors among them, frees what it allocates.
void CheckNothingLeaks(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    std::vector<std::string> lines;
    lines.push_back(c.maker);
    for (int twice = 0; twice < 2; ++twice) lines.push_back(c.maker + std::string(" ") + IdWord(c, 0));
    for (const char *command : c.commands) {
        for (const char *arguments : {" 1", " \"a name that is long enough for a block of its own\"", ""}) {
            lines.push_back(command + std::string(arguments));
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
            difftest::AllocationCounter counter;
            cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
            parser->Initialise(0);
            for (const std::string &line : lines) {
                try {
                    parser->RunLine(line.c_str());
                } catch (const nGZCommandParser::cError &) {
                }
            }
            delete parser;
            counter.Stop();
            ++ctx.cases;
            if (time == 1 && counter.Blocks() != 0) ctx.Fail("%s, side %d: %lld blocks left", c.name, side, counter.Blocks());
        }
    }
}

// ---- the interfaces' tables ----

// Where a slot leads: through the compiler's vtordisp thunk (sub ecx, [ecx - 4]; sub ecx, N; jmp), if there is one, to a body.
struct Lead {
    const uint8_t *body;
    int32_t displacement; // N, -1 without a thunk
};
Lead Follow(const void *code)
{
    const auto *at = static_cast<const uint8_t *>(code);
    if (std::memcmp(at, "\x2b\x49\xfc", 3) != 0) return {at, -1};
    at += 3;
    int32_t displacement = 0;
    if (at[0] == 0x83 && at[1] == 0xe9) {
        displacement = static_cast<int8_t>(at[2]);
        at += 3;
    } else if (at[0] == 0x81 && at[1] == 0xe9) {
        std::memcpy(&displacement, at + 2, 4);
        at += 6;
    }
    int32_t distance = 0;
    if (at[0] == 0xe9) {
        std::memcpy(&distance, at + 1, 4);
        at += 5 + distance;
    } else if (at[0] == 0xeb) {
        at += 2 + static_cast<int8_t>(at[1]);
    }
    return {at, displacement};
}

// Every slot of the two interfaces' tables: the thunk's displacement, and whether it leads to the body the base class's own table
// leads to. Only Initialise does not.
template <class TBase> void CheckInterfaceTables(difftest::Context &ctx, const ParserClass &c)
{
    constexpr unsigned kUnknownSlots = 3, kParserSlots = 51, kInitialise = 0;
    constexpr size_t kVirtualBases = 8; // the virtual base table pointer
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
        TBase base;
        const auto *const bytes = reinterpret_cast<const uint8_t *>(parser), *const baseBytes = reinterpret_cast<const uint8_t *>(&base);
        const uint32_t baseTables[] = {c.baseUnknown, c.baseParser};
        const size_t baseFaces[] = {cTSProductParser::kRootFace, cTSProductParser::kParserFace};
        for (int face = 0; face < 2; ++face) {
            void *const *const table = TableOf(bytes + kVirtualBases + OffsetsAt(bytes, kVirtualBases)[face + 1]);
            void *const *const baseTable =
                side == 0 ? GameAddress<void *const>(baseTables[face]) : TableOf(baseBytes + baseFaces[face]);
            for (unsigned slot = 0; slot < (face == 0 ? kUnknownSlots : kParserSlots); ++slot) {
                const Lead lead = Follow(table[slot]);
                const bool inherited = lead.body == Follow(baseTable[slot]).body;
                logs[side].push_back(Format("face %d slot %u: displacement %d, inherited %d", face, slot, lead.displacement, inherited));
                if (inherited == (face == 1 && slot == kInitialise)) {
                    ctx.Fail("%s, side %d: face %d slot %u, inherited %d", c.name, side, face, slot, inherited);
                }
            }
        }
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

// The commands a parser has after Initialise, by their answers in the slots of the command interface, in the order they were
// registered, and that a script may be of any version. A second Initialise registers them again and is true all the same.
void CheckInitialise(difftest::Context &ctx, const ParserClass &c)
{
    constexpr size_t kVersionRange = 0x5c; // cBaseParser's: a flag, then the lowest and the highest
    svcfx::AllocatorScope allocator;
    for (uint8_t caseSensitive : {uint8_t{0}, uint8_t{1}}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            cTSProductParser *const parser = BuildParser(ctx, c, kSides[side]);
            Log &log = logs[side];
            for (int time = 0; time < 2; ++time) {
                log.push_back(Format("Initialise %d", parser->Initialise(caseSensitive)));
                const uint32_t count = parser->CommandCount();
                log.push_back(Format("%u commands, case sensitive %d", count, parser->IsCaseSensitive()));
                for (uint32_t i = 0; i < count; ++i) {
                    auto *const command = static_cast<nGZCommandParser::cICommand *>(parser->CommandAt(i));
                    log.push_back(Quoted(command->GetName()) + Quoted(command->GetHelp(0)) + Quoted(command->GetHelp(1)) +
                                  Format(" %d %u", command->ChecksSwitches(), command->GetLevelOffset()));
                }
                log.push_back(Format("versions %d", MembersAt<uint8_t>(parser, kVersionRange)));
            }
            if (!parser->HasCommand(c.maker)) ctx.Fail("%s, side %d: no command %s", c.name, side, c.maker);
            for (const char *name : c.commands) {
                if (!parser->HasCommand(name)) ctx.Fail("%s, side %d: no command %s", c.name, side, name);
            }
            delete parser;
        }
        CompareLogs(ctx, c.name, caseSensitive, logs[0], logs[1]);
    }
}

// Logs what goes through the parser's tables while it is set up, while a script line makes a product and while it looks through
// its products, and runs our body. No members of its own: Initialise wants the faces where a whole parser of the class has them.
Log *gSteps;
const ProductClass *gStepProduct;
template <class TParser> class LoggingParser : public TParser {
public:
    void RegisterCommand(void *command) override
    {
        gSteps->push_back("register " + Quoted(static_cast<nGZCommandParser::cICommand *>(command)->GetName()));
        TParser::RegisterCommand(command);
    }
    bool AddProduct(cITSProduct *product) override
    {
        gSteps->push_back("add");
        DumpMembers(*gSteps, *gStepProduct, ObjectOf(*gStepProduct, cITSProduct::kIid, product));
        return TParser::AddProduct(product);
    }
    int32_t GetProductCount() override
    {
        gSteps->push_back("GetProductCount");
        return TParser::GetProductCount();
    }
    bool GetProductAt(int32_t index, uint32_t iid, void **out) override
    {
        gSteps->push_back(Format("GetProductAt %d %x, %s", index, iid, *out ? "not clear" : "clear"));
        return TParser::GetProductAt(index, iid, out);
    }
};

// The commands go through the parser's tables, and a new product has all its line gives it when it is added.
template <class TParser> void CheckSteps(difftest::Context &ctx, const ParserClass &c, uint32_t initialise)
{
    using Initialise = bool(__thiscall *)(void *, uint8_t);
    using Logging = LoggingParser<TParser>;
    static_assert(sizeof(Logging) == sizeof(TParser));
    svcfx::AllocatorScope allocator;
    gStepProduct = c.product;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gSteps = &logs[side];
        Logging parser;
        void *const face = reinterpret_cast<uint8_t *>(&parser) + cTSProductParser::kParserFace;
        logs[side].push_back(Format("%d", side == 0 ? ctx.Original<Initialise>(initialise)(face, 1) : parser.TParser::Initialise(1)));
        parser.RunLine(Format("%s 77", c.maker).c_str());
        for (const char *command : c.commands) parser.RunLine(Format("%s 1", command).c_str());
        parser.RunLine(Format("%s 78", c.maker).c_str());
        DumpProducts(logs[side], c, &parser);
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

// ---- which proxies are the same ----

// A proxy that logs what it is asked, and that can stop being one for whoever asks.
class LoggingProxy : public cTSProductUserToolProxy {
public:
    unsigned mTag = 0;
    bool mIsProxy = true;

    void Note(const std::string &call) const { gSteps->push_back(Format("%u.", mTag) + call); }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Note(Format("QueryInterface %x", iid));
        if (iid == cITSProductUserToolProxy::kIid && !mIsProxy) return false;
        return cTSProductUserToolProxy::QueryInterface(iid, out);
    }
    uint32_t AddRef() override
    {
        Note("AddRef");
        return cTSProductUserToolProxy::AddRef();
    }
    uint32_t Release() override
    {
        Note("Release");
        return cTSProductUserToolProxy::Release();
    }
    uint32_t GetUserToolClassId() override
    {
        Note("GetUserToolClassId");
        return cTSProductUserToolProxy::GetUserToolClassId();
    }
};

// Up to five products with few ids between them, some no proxies: whether `candidate` is one of them, or whether two are the same.
void CheckSameProxies(difftest::Context &ctx, bool duplicates)
{
    using HasProduct = bool(__thiscall *)(cTSProductUserToolProxyParser *, cITSProduct *);
    using HasDuplicates = bool(__thiscall *)(cTSProductUserToolProxyParser *);
    svcfx::AllocatorScope allocator;
    int answered[2] = {};
    for (unsigned seed = 1; seed <= 400 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Rng rng(seed);
            Log setUp;
            gSteps = &setUp;
            LoggingProxy *products[6];
            const unsigned count = rng() % 6;
            {
                LoggingParser<cTSProductUserToolProxyParser> parser;
                for (unsigned i = 0; i <= count; ++i) { // the last one is the candidate
                    products[i] = new LoggingProxy;
                    products[i]->AddRef();
                    products[i]->mTag = i;
                    products[i]->SetUserToolClassId(0x100 + i);
                    if (i < count) parser.cTSProductParser::AddProduct(products[i]);
                }
                for (unsigned i = 0; i <= count; ++i) {
                    products[i]->SetUserToolClassId(rng() % 6);
                    products[i]->mIsProxy = i == count || rng() % 5 != 0;
                }
                gSteps = &logs[side];
                bool answer;
                if (duplicates) {
                    answer = side == 0 ? ctx.Original<HasDuplicates>(0xc1e388)(&parser)
                                       : parser.cTSProductUserToolProxyParser::HasDuplicateProducts();
                } else {
                    answer = side == 0 ? ctx.Original<HasProduct>(0xc1e47d)(&parser, products[count])
                                       : parser.cTSProductUserToolProxyParser::HasProduct(products[count]);
                }
                logs[side].push_back(Format("answers %d", answer));
                ++answered[answer];
                gSteps = &setUp;
            }
            uint32_t left = 0;
            for (unsigned i = 0; i <= count; ++i) left += products[i]->Release();
            if (left != 0) ctx.Fail("seed %u, side %d: %u references left", seed, side, left);
        }
        CompareLogs(ctx, duplicates ? "HasDuplicateProducts" : "HasProduct", seed, logs[0], logs[1]);
    }
    if (answered[0] < 100 || answered[1] < 100) ctx.Fail("only %d times no and %d times yes", answered[0], answered[1]);
}

} // namespace

DIFF_TEST(TSProductRoofPatternParser_InterfaceTables, 0xc1df44) { CheckInterfaceTables<cTSProduct32BitGUIDParser>(ctx, kPatternParser); }
DIFF_TEST(TSProductUserToolProxyParser_InterfaceTables, 0xc1e563) { CheckInterfaceTables<cTSProductParser>(ctx, kProxyParser); }

DIFF_TEST(TSProductRoofPatternParser_Construct, 0xc1da3d) { CheckConstruct(ctx, kPatternParser); }
DIFF_TEST(TSProductUserToolProxyParser_Construct, 0xc1e16d) { CheckConstruct(ctx, kProxyParser); }

DIFF_TEST(TSProductRoofPatternParser_Destruct, 0xc1dad6) { CheckDestruct(ctx, kPatternParser); }
DIFF_TEST(TSProductUserToolProxyParser_Destruct, 0xc1e206) { CheckDestruct(ctx, kProxyParser); }

DIFF_TEST(TSProductRoofPatternParser_Initialise, 0xc1df44) { CheckInitialise(ctx, kPatternParser); }
DIFF_TEST(TSProductUserToolProxyParser_Initialise, 0xc1e563) { CheckInitialise(ctx, kProxyParser); }

DIFF_TEST(TSProductRoofPatternParser_Steps, 0xc1df44) { CheckSteps<cTSProductRoofPatternParser>(ctx, kPatternParser, 0xc1df44); }
DIFF_TEST(TSProductUserToolProxyParser_Steps, 0xc1e563) { CheckSteps<cTSProductUserToolProxyParser>(ctx, kProxyParser, 0xc1e563); }

DIFF_TEST(TSProductRoofPatternParser_Scripts, 0xc1dc54)
{
    CheckScripts(ctx, kPatternParser);
    CheckIdWords(ctx, kPatternParser);
}
DIFF_TEST(TSProductUserToolProxyParser_Scripts, 0xc1e280)
{
    CheckScripts(ctx, kProxyParser);
    CheckIdWords(ctx, kProxyParser);
}

DIFF_TEST(TSProductRoofPatternParser_NothingLeaks, 0xc1dbdf) { CheckNothingLeaks(ctx, kPatternParser); }
DIFF_TEST(TSProductUserToolProxyParser_NothingLeaks, 0xc1e280) { CheckNothingLeaks(ctx, kProxyParser); }

DIFF_TEST(TSProductUserToolProxyParser_HasProduct, 0xc1e47d) { CheckSameProxies(ctx, false); }
DIFF_TEST(TSProductUserToolProxyParser_HasDuplicateProducts, 0xc1e388) { CheckSameProxies(ctx, true); }

// The vtordisp thunks in front of the two Initialise bodies listed at the top:
//     0xc1df3c 0xc1e55b
