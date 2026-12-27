// Differential tests for the parsers of the catalogue's build structure scripts (src/ts/cTSProductBuildStructuresParser.h): the
// awning, deck foundation, fireplace, modular stairs and roof parsers, with the 34 commands they register. Each script's lines
// run on a parser the image built and on ours. The image's parser makes the image's products, ours makes ours; the errors and all
// members of all products are compared after every line.
//
// Covered, by table:
//   primary         slot 0 0xc1ca98 0xc1b1f0 0xc1c440 0xc1be2d 0xc1d631, a stairs parser's slot 17 0xc1c205
//   cIBaseParser    Initialise 0xc1d161 0xc1ba43 0xc1c7c7 0xc1c096 0xc1d8f0
//   the commands (Execute, GetName), in the order they are registered
//     awning           awning 0xc1caba 0xc1d4f2, QCrossModel 0xc1cf85 0xc1d528, QExtModel 0xc1cffa 0xc1d52e, QTModel 0xc1d06f
//                      0xc1d534, QCapModel 0xc1cf10 0xc1d522, HCrossModel 0xc1cd3c 0xc1d50a, HExtModel 0xc1cdb1 0xc1d510,
//                      HTModel 0xc1ce26 0xc1d516, HCapModel 0xc1cbdd 0xc1d4f8, HCapPoleModel 0xc1cc52 0xc1d4fe, HCornerModel
//                      0xc1ccc7 0xc1d504, TileModel 0xc1d0e4 0xc1d53a, PoleModel 0xc1ce9b 0xc1d51c
//     deck foundation  deck 0xc1b287 0xc1bce2, foundation 0xc1b3bb 0xc1bce8, pool 0xc1b4ef 0xc1bcee, stage 0xc1b623 0xad9920,
//                      wallStyle 0xc1b9af 0xc1bd06, floorPattern 0xc1b212 0xc1919d, supportObject 0xc1b86d 0xc1bcfa,
//                      supportObjectUpperLevel 0xc1b90e 0xc1bd00, supportLayout 0xc1b757 0xc1bcf4
//     fireplace        fireplace 0xc1c636 0xc1c99b, mantle 0xc1c74a 0xc1c9a1, chimneyhearth 0xc1c4d7 0xc1c989, chimneytop
//                      0xc1c5c1 0xc1c995, chimneytopfp 0xc1c54c 0xc1c98f, chimneyfoundation 0xc1c462 0xc1c983
//     modular stairs   modularStairs 0xc1bea7 0xc1c180, objectID 0xc1bfbb 0xc1c186
//     roof             roof 0xc1d73d 0xc1da31, defaultRoofPattern 0xc1d653 0xc1da25, roofFloorPattern 0xc1d6c8 0xc1da2b,
//                      roofSlope 0xc1d851 0xc1da37
//
// Not compared:
// - The commands that work on the last product only run once there is one: with none they ask for product -1, and GetProductAt
//   reads the word before the vector (0xc1864e); the answer is called unchecked: 0xc1cf85 (0xc1cfc7), 0xc1cffa (0xc1d03c),
//   0xc1d06f (0xc1d0b1), 0xc1cf10 (0xc1cf52), 0xc1cd3c (0xc1cd7e), 0xc1cdb1 (0xc1cdf3), 0xc1ce26 (0xc1ce68), 0xc1cbdd
//   (0xc1cc1f), 0xc1cc52 (0xc1cc94), 0xc1ccc7 (0xc1cd09), 0xc1d0e4 (0xc1d126), 0xc1ce9b (0xc1cedd), 0xc1b9af (0xc1ba07),
//   0xc1b212 (0xc1b254), 0xc1b86d (0xc1b8c9, 0xc1b8da), 0xc1b90e (0xc1b96a, 0xc1b97b), 0xc1b757 (0xc1b7c6, 0xc1b80d),
//   0xc1c74a (0xc1c78c), 0xc1c4d7 (0xc1c519), 0xc1c5c1 (0xc1c603), 0xc1c54c (0xc1c58e), 0xc1c462 (0xc1c4a4), 0xc1bfbb
//   (0xc1c041), 0xc1d653 (0xc1d695), 0xc1d6c8 (0xc1d70a), 0xc1d851 (0xc1d8af).
// - The error for an id used twice: 0xc1caba (0xc1cba4), 0xc1b287 (0xc1b382), 0xc1b3bb (0xc1b4b6), 0xc1b4ef (0xc1b5ea), 0xc1b623
//   (0xc1b71e), 0xc1c636 (0xc1c711), 0xc1bea7 (0xc1bf82) and 0xc1d73d (0xc1d818) push the id's number where the message's "%s"
//   wants a text, so the original reads the text from that address; ours prints the script's word. The ids the scripts repeat
//   are therefore the address of a buffer that holds the very word: both messages are then the same.
// - The order in which the base classes free their members, after the parser's own destructor goes on to 0xc21269: 0xc1ca40
//   (0xc1ca93), 0xc1b198 (0xc1b1eb), 0xc1c3e8 (0xc1c43b), 0xc1bdca (0xc1be28), 0xc1d5d9 (0xc1d62c). The same blocks are freed,
//   which is compared. The frees of a stairs parser before that are compared in order.
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc1c9a7 (0xc1c9b7-0xc1c9e5),
//   0xc1b0ff (0xc1b10f-0xc1b13d), 0xc1c34f (0xc1c35f-0xc1c38d), 0xc1bd0c (0xc1bd23-0xc1bd51), 0xc1d540 (0xc1d550-0xc1d57e). The
//   class's own tables overwrite them before anything reads them, so only the finished object is compared. The members of
//   cBaseParser and cTSProductParser are compared through what the parser does: those classes have tests of their own.
#include "ts_product_build_fixture.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "ts/cTSProductBuildStructuresParser.h"
#include "ts_services_fixture.h"

#include <windows.h>

#include <algorithm>

using namespace buildfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductAwningParser", cTSProductAwningParser::kPrimaryVTable, &OwnVTable<cTSProductAwningParser, 0>},
    {"cTSProductAwningParser cIGZUnknown", cTSProductAwningParser::kRootVTable, &OwnVTable<cTSProductAwningParser, 0x1d0>},
    {"cTSProductAwningParser cIBaseParser", cTSProductAwningParser::kParserVTable, &OwnVTable<cTSProductAwningParser, 0x1d8>},
    {"cTSProductDeckFoundationParser", cTSProductDeckFoundationParser::kPrimaryVTable, &OwnVTable<cTSProductDeckFoundationParser, 0>},
    {"cTSProductDeckFoundationParser cIGZUnknown", cTSProductDeckFoundationParser::kRootVTable,
     &OwnVTable<cTSProductDeckFoundationParser, 0x1d0>},
    {"cTSProductDeckFoundationParser cIBaseParser", cTSProductDeckFoundationParser::kParserVTable,
     &OwnVTable<cTSProductDeckFoundationParser, 0x1d8>},
    {"cTSProductFireplaceParser", cTSProductFireplaceParser::kPrimaryVTable, &OwnVTable<cTSProductFireplaceParser, 0>},
    {"cTSProductFireplaceParser cIGZUnknown", cTSProductFireplaceParser::kRootVTable, &OwnVTable<cTSProductFireplaceParser, 0x1d0>},
    {"cTSProductFireplaceParser cIBaseParser", cTSProductFireplaceParser::kParserVTable, &OwnVTable<cTSProductFireplaceParser, 0x1d8>},
    {"cTSProductModularStairsParser", cTSProductModularStairsParser::kPrimaryVTable, &OwnVTable<cTSProductModularStairsParser, 0>},
    {"cTSProductModularStairsParser cIGZUnknown", cTSProductModularStairsParser::kRootVTable,
     &OwnVTable<cTSProductModularStairsParser, 0x1dc>},
    {"cTSProductModularStairsParser cIBaseParser", cTSProductModularStairsParser::kParserVTable,
     &OwnVTable<cTSProductModularStairsParser, 0x1e4>},
    {"cTSProductRoofParser", cTSProductRoofParser::kPrimaryVTable, &OwnVTable<cTSProductRoofParser, 0>},
    {"cTSProductRoofParser cIGZUnknown", cTSProductRoofParser::kRootVTable, &OwnVTable<cTSProductRoofParser, 0x1d0>},
    {"cTSProductRoofParser cIBaseParser", cTSProductRoofParser::kParserVTable, &OwnVTable<cTSProductRoofParser, 0x1d8>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr vtpair::Side kSides[] = {vtpair::Side::Original, vtpair::Side::Ours};

struct ParserClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    uint32_t primary, unknown, parser; // the tables
    size_t size;
    const ProductClass *product;        // what its script makes
    std::vector<const char *> makers;   // the commands that make a product
    std::vector<const char *> commands; // the others, which fill in the last one
};

template <class T>
ParserClass Describe(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor, const uint8_t *ourDestructor,
                     const ProductClass &product, std::vector<const char *> makers, std::vector<const char *> commands)
{
    return {name,           constructor,      destructor, ourConstructor, ourDestructor,     T::kPrimaryVTable,
            T::kRootVTable, T::kParserVTable, sizeof(T),  &product,       std::move(makers), std::move(commands)};
}

const ParserClass kAwningParser = Describe<cTSProductAwningParser>(
    "cTSProductAwningParser", 0xc1c9a7, 0xc1ca40, &AN_cTSProductAwningParser_Constructor, &AN_cTSProductAwningParser_Destructor, kAwning,
    {"awning"},
    {"QCrossModel", "QExtModel", "QTModel", "QCapModel", "HCrossModel", "HExtModel", "HTModel", "HCapModel", "HCapPoleModel",
     "HCornerModel", "TileModel", "PoleModel"});
const ParserClass kDeckParser = Describe<cTSProductDeckFoundationParser>(
    "cTSProductDeckFoundationParser", 0xc1b0ff, 0xc1b198, &AN_cTSProductDeckFoundationParser_Constructor,
    &AN_cTSProductDeckFoundationParser_Destructor, kDeck, {"deck", "foundation", "pool", "stage"},
    {"wallStyle", "floorPattern", "supportObject", "supportObjectUpperLevel", "supportLayout"});
const ParserClass kFireplaceParser = Describe<cTSProductFireplaceParser>(
    "cTSProductFireplaceParser", 0xc1c34f, 0xc1c3e8, &AN_cTSProductFireplaceParser_Constructor, &AN_cTSProductFireplaceParser_Destructor,
    kFireplace, {"fireplace"}, {"mantle", "chimneyhearth", "chimneytop", "chimneytopfp", "chimneyfoundation"});
const ParserClass kStairsParser = Describe<cTSProductModularStairsParser>(
    "cTSProductModularStairsParser", 0xc1bd0c, 0xc1bdca, &AN_cTSProductModularStairsParser_Constructor,
    &AN_cTSProductModularStairsParser_Destructor, kStairs, {"modularStairs"}, {"objectID"});
const ParserClass kRoofParser = Describe<cTSProductRoofParser>(
    "cTSProductRoofParser", 0xc1d540, 0xc1d5d9, &AN_cTSProductRoofParser_Constructor, &AN_cTSProductRoofParser_Destructor, kRoof, {"roof"},
    {"defaultRoofPattern", "roofFloorPattern", "roofSlope"});
const ParserClass *const kParsers[] = {&kAwningParser, &kDeckParser, &kFireplaceParser, &kStairsParser, &kRoofParser};

cTSProduct32BitGUIDParser *BuildParser(difftest::Context &ctx, const ParserClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProduct32BitGUIDParser *>(memory);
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

void DumpProducts(Log &log, const ParserClass &c, cTSProduct32BitGUIDParser *parser)
{
    const uint32_t iid = c.product->faces.back().iid; // the class's own interface
    const int32_t count = parser->GetProductCount();
    log.push_back(Format("%d products", count));
    for (int32_t i = 0; i < count; ++i) {
        void *out = nullptr;
        parser->GetProductAt(i, iid, &out);
        cTSProduct32BitGUID *const product = ObjectOf(*c.product, iid, out);
        DumpMembers(log, *c.product, product);
        product->Release();
    }
}

// The ids of the scripts: EvalUint makes of each the address of the word itself (see the header comment). It rounds a float by
// adding 1.5 * 2^23 and taking the bits, so a word is the number whose bits come out as the address.
const char *IdWord(unsigned which)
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
    char *const word = block + which % 6 * kSpacing;
    const uint32_t bits = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(word)) + 0x4b400000;
    float number;
    std::memcpy(&number, &bits, sizeof(number));
    std::snprintf(word, kSpacing, "%.0f", number);
    return word;
}

// ---- constructors and destructors ----

const char *const kPieceWords[] = {"landing", "placeholder", "step", "topstep", "bottomstep", "stairs", "", "Step"};

// What a stairs parser's slot answers for each word it knows, and for some it does not.
void DumpWords(Log &log, const ParserClass &c, cTSProduct32BitGUIDParser *parser)
{
    if (&c != &kStairsParser) return;
    auto *const stairsParser = static_cast<cTSProductModularStairsParser *>(parser);
    for (const char *word : kPieceWords) {
        Guarded(log, [&] { log.push_back(Quoted(word) + Format(" %x", static_cast<uint32_t>(stairsParser->GetPiece(word)))); });
    }
}

// As the most derived: the tables, the words and the state. As the base part of a bigger object: the tables and vtordisps go where
// that object's virtual base table says, and nothing between the members and them is written.
void CheckConstruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, kSides[side]);
        DumpTables(logs[side], reinterpret_cast<const uint8_t *>(parser), kSides[side], 8, c.primary, {{c.unknown, false}, {c.parser, true}});
        DumpWords(logs[side], c, parser);
        DumpProducts(logs[side], c, parser);
        logs[side].push_back(Format("state %x, initialised %d", vtpair::WordAt(parser, 4), parser->IsInitialised()));
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    static const int32_t kOffsets[] = {-8, 0x228, 0x240}, kFaceOffsets[] = {-4, -0x1c};
    constexpr size_t kBlock = 0x280, kVirtualPart = 0x14; // a parser ends with its virtual bases
    const size_t members = c.size - kVirtualPart;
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
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data() + members, bytes[1].data() + members, kBlock - members);
    if (at != kBlock - members) ctx.Fail("%s as a base part: byte %zx differs", c.name, members + at);
}

// A parser with or without its commands lets its products go and frees all it has: a stairs parser the commands and then its
// table of words, each block in the original's order, and every parser what the base classes have. The test keeps a reference to
// the products to see them go: they are the last.
void CheckDestruct(difftest::Context &ctx, const ParserClass &c, bool initialised, bool deleting, uint32_t flags)
{
    constexpr size_t kPieces = 0x1cc; // cTSProductModularStairsParser's table
    Log logs[2];
    for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
        for (int side = 0; side < 2; ++side) {
            Log log;
            cTSProduct32BitGUID *products[3];
            difftest::AllocationCounter counter;
            cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, kSides[side]);
            if (initialised) parser->Initialise(1);
            for (uint32_t i = 0; i < 3; ++i) {
                products[i] = Build(ctx, *c.product, kSides[side]);
                products[i]->AddRef();
                products[i]->SetGuid(i);
                if (!parser->AddProduct(products[i])) ctx.Fail("%s: a product was refused", c.name);
            }
            void *result = parser;
            const uint32_t pieces = &c == &kStairsParser ? vtpair::WordAt(parser, kPieces) : 0;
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
                size_t own = 0;
                if (pieces) {
                    while (own < frees.Count() && reinterpret_cast<uintptr_t>(frees.Pointer(own)) != pieces) ++own;
                    if (own == frees.Count()) ctx.Fail("%s destructor, side %d: the table was not freed", c.name, side);
                }
                for (size_t i = 0; i < own; ++i) log.push_back(Format("freed %zu", frees.Size(i)));
                Log rest;
                for (size_t i = own; i < frees.Count(); ++i) {
                    rest.push_back(Format("then freed %4zu%s", frees.Size(i), frees.Pointer(i) == parser ? " (the object)" : ""));
                }
                std::sort(rest.begin(), rest.end());
                log.insert(log.end(), rest.begin(), rest.end());
            }
            if (!freed) ::operator delete(parser);
            uint32_t left = 0;
            for (cTSProduct32BitGUID *product : products) left += product->Release();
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

std::string MixedCase(Rng &rng, std::string word)
{
    for (char &letter : word) {
        if (letter >= 'a' && letter <= 'z' && rng() % 4 == 0) letter = static_cast<char>(letter - 'a' + 'A');
    }
    return word;
}

// The arguments command `name` takes, or now and then a wrong number of them or a wrong word.
std::string ArgumentsFor(Rng &rng, const std::string &name)
{
    static const char *const kNames[] = {"Fireplace_Mantle_Oak", "\"Two Words\"", "\"\"", "PATTERN", "a.b-C", "7"};
    static const char *const kNumbers[] = {"0", "1", "0x2f", "4096", "0xABCDEF01", "(3 + 4)", "2.5", "-3", "what"};
    static const char *const kSlopes[] = {"0", "1", "0.5", "(1 / 3)", "2.9999", "3.5", "-1", "0.00001", "steep"};
    static const char *const kSwitches[] = {" -floodfill", " -edgefill", " -corners", " -spacing 3", " -spacing (2 + 2)", " -spacing",
                                            " -FloodFill", " -middle",   " -spacing wide"};
    if (name == "supportLayout") {
        std::string switches;
        for (unsigned n = rng() % 4; n > 0; --n) switches += kSwitches[rng() % 6 == 0 ? rng() % 9 : rng() % 5];
        return switches;
    }
    const unsigned odd = rng() % 16;
    if (odd == 0) return "";
    if (odd == 1) return " one two three";
    if (name == "wallStyle") return std::string(" ") + kNumbers[rng() % 9];
    if (name == "roofSlope") return std::string(" ") + kSlopes[rng() % 9];
    if (name == "supportObject" || name == "supportObjectUpperLevel") {
        return std::string(" ") + (rng() % 2 ? kNumbers[rng() % 5] : kNames[rng() % 6]);
    }
    if (name == "objectID") {
        const char *const word = kPieceWords[rng() % 8 == 0 ? rng() % 8 : rng() % 5];
        return " " + (*word ? MixedCase(rng, word) : std::string("\"\"")) + " " + kNumbers[rng() % 9];
    }
    return std::string(" ") + kNames[rng() % 6];
}

struct Coverage {
    int products = 0, duplicates = 0, errors = 0, lines = 0;
};

void RunScript(difftest::Context &ctx, Log &log, const ParserClass &c, vtpair::Side side, unsigned seed, Coverage &coverage)
{
    Rng rng(seed);
    cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, side);
    log.push_back(Format("Initialise %d", parser->Initialise(rng() % 2)));
    for (int step = 0; step < 60; ++step) {
        const int32_t before = parser->GetProductCount();
        std::string line;
        if (rng() % 12 == 0) {
            line = Format("version %u", rng() % 4);
        } else if (before == 0 || rng() % 8 == 0) {
            static const char *const kBadIds[] = {" wrong(", "", " 1 2"};
            line = c.makers[rng() % c.makers.size()] + (rng() % 8 == 0 ? std::string(kBadIds[rng() % 3]) : std::string(" ") + IdWord(rng()));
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
        LogLookups(log);
        DumpProducts(log, c, parser);
    }
    delete parser;
}

void CheckScripts(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    const GlobalsScope globals(Definitions::Present); // where a deck foundation looks its support objects up
    gCalls.clear();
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

// Every line of a script with all commands, errors among them, frees what it allocates.
void CheckNothingLeaks(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    const GlobalsScope globals(Definitions::NoTable);
    std::vector<std::string> lines;
    unsigned id = 0;
    for (const char *maker : c.makers) {
        for (const char *arguments : {" wrong(", ""}) lines.push_back(maker + std::string(arguments));
        for (int twice = 0; twice < 2; ++twice) lines.push_back(maker + std::string(" ") + IdWord(id));
        ++id;
    }
    for (const char *command : c.commands) {
        for (const char *arguments : {" 3", " \"a name that is long enough for a block of its own\"", "", " step 5", " nostep 5", " -corners",
                                      " -spacing", " -middle"}) {
            lines.push_back(command + std::string(arguments));
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
            difftest::AllocationCounter counter;
            cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, kSides[side]);
            parser->Initialise(0);
            for (const std::string &line : lines) {
                try {
                    parser->RunLine(line.c_str());
                } catch (const nGZCommandParser::cError &) {
                }
            }
            delete parser;
            {
                difftest::NotCounted ownBookkeeping;
                Log().swap(gCalls);
            }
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
void CheckInterfaceTables(difftest::Context &ctx, const ParserClass &c)
{
    constexpr unsigned kUnknownSlots = 3, kParserSlots = 51, kInitialise = 0;
    constexpr size_t kVirtualBases = 8; // the virtual base table pointer
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, kSides[side]);
        cTSProduct32BitGUIDParser base;
        const auto *const bytes = reinterpret_cast<const uint8_t *>(parser), *const baseBytes = reinterpret_cast<const uint8_t *>(&base);
        const uint32_t baseTables[] = {cTSProduct32BitGUIDParser::kRootVTable, cTSProduct32BitGUIDParser::kParserVTable};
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
// registered, and the versions a script may be of. A second Initialise registers them again and is true all the same.
void CheckInitialise(difftest::Context &ctx, const ParserClass &c)
{
    constexpr size_t kVersionRange = 0x5c; // cBaseParser's: a flag, then the lowest and the highest
    svcfx::AllocatorScope allocator;
    for (uint8_t caseSensitive : {uint8_t{0}, uint8_t{1}}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            cTSProduct32BitGUIDParser *const parser = BuildParser(ctx, c, kSides[side]);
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
                const bool hasVersions = MembersAt<uint8_t>(parser, kVersionRange) != 0;
                log.push_back(Format("versions %d", hasVersions));
                if (hasVersions) {
                    log.push_back(Format("from %d to %d", static_cast<int32_t>(vtpair::WordAt(parser, kVersionRange + 4)),
                                         static_cast<int32_t>(vtpair::WordAt(parser, kVersionRange + 8))));
                }
            }
            for (const auto *names : {&c.makers, &c.commands}) {
                for (const char *name : *names) {
                    if (!parser->HasCommand(name)) ctx.Fail("%s, side %d: no command %s", c.name, side, name);
                }
            }
            delete parser;
        }
        CompareLogs(ctx, c.name, caseSensitive, logs[0], logs[1]);
    }
}

// Logs what goes through the parser's tables while it is set up and while a script line makes a product, and runs our body.
// No members of its own: Initialise wants the faces where a whole parser of the class has them.
Log *gSteps;
const ProductClass *gStepProduct;
template <class TParser> class LoggingParser : public TParser {
public:
    void RegisterCommand(void *command) override
    {
        gSteps->push_back("register " + Quoted(static_cast<nGZCommandParser::cICommand *>(command)->GetName()));
        TParser::RegisterCommand(command);
    }
    void SetVersionRange(int32_t lowest, int32_t highest) override
    {
        gSteps->push_back(Format("versions %d to %d", lowest, highest));
        TParser::SetVersionRange(lowest, highest);
    }
    bool AddProduct(cITSProduct *product) override
    {
        gSteps->push_back("add");
        DumpMembers(*gSteps, *gStepProduct, ObjectOf(*gStepProduct, cITSProduct::kIid, product));
        return TParser::AddProduct(product);
    }
};

// The commands are registered before the versions are set, and a new product has all its line gives it when it is added.
template <class TParser> void CheckSteps(difftest::Context &ctx, const ParserClass &c, uint32_t initialise)
{
    using Initialise = bool(__thiscall *)(void *, uint8_t);
    using Logging = LoggingParser<TParser>;
    static_assert(sizeof(Logging) == sizeof(TParser));
    constexpr size_t kParserFace = sizeof(TParser) - 8; // cIBaseParser's table and virtual base table pointer end it
    svcfx::AllocatorScope allocator;
    gStepProduct = c.product;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gSteps = &logs[side];
        Logging parser;
        void *const face = reinterpret_cast<uint8_t *>(&parser) + kParserFace;
        logs[side].push_back(Format("%d", side == 0 ? ctx.Original<Initialise>(initialise)(face, 1) : parser.TParser::Initialise(1)));
        for (const char *maker : c.makers) parser.RunLine(Format("%s %d", maker, 77 + parser.GetProductCount()).c_str());
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);
}

} // namespace

DIFF_TEST(TSProductBuildParsers_InterfaceTables, 0xc1d161)
{
    svcfx::AllocatorScope allocator;
    for (const ParserClass *c : kParsers) CheckInterfaceTables(ctx, *c);
}

DIFF_TEST(TSProductAwningParser_Construct, 0xc1c9a7) { CheckConstruct(ctx, kAwningParser); }
DIFF_TEST(TSProductDeckFoundationParser_Construct, 0xc1b0ff) { CheckConstruct(ctx, kDeckParser); }
DIFF_TEST(TSProductFireplaceParser_Construct, 0xc1c34f) { CheckConstruct(ctx, kFireplaceParser); }
DIFF_TEST(TSProductModularStairsParser_Construct, 0xc1bd0c) { CheckConstruct(ctx, kStairsParser); }
DIFF_TEST(TSProductRoofParser_Construct, 0xc1d540) { CheckConstruct(ctx, kRoofParser); }

DIFF_TEST(TSProductAwningParser_Destruct, 0xc1ca40) { CheckDestruct(ctx, kAwningParser); }
DIFF_TEST(TSProductDeckFoundationParser_Destruct, 0xc1b198) { CheckDestruct(ctx, kDeckParser); }
DIFF_TEST(TSProductFireplaceParser_Destruct, 0xc1c3e8) { CheckDestruct(ctx, kFireplaceParser); }
DIFF_TEST(TSProductModularStairsParser_Destruct, 0xc1bdca) { CheckDestruct(ctx, kStairsParser); }
DIFF_TEST(TSProductRoofParser_Destruct, 0xc1d5d9) { CheckDestruct(ctx, kRoofParser); }

DIFF_TEST(TSProductAwningParser_Initialise, 0xc1d161) { CheckInitialise(ctx, kAwningParser); }
DIFF_TEST(TSProductDeckFoundationParser_Initialise, 0xc1ba43) { CheckInitialise(ctx, kDeckParser); }
DIFF_TEST(TSProductFireplaceParser_Initialise, 0xc1c7c7) { CheckInitialise(ctx, kFireplaceParser); }
DIFF_TEST(TSProductModularStairsParser_Initialise, 0xc1c096) { CheckInitialise(ctx, kStairsParser); }
DIFF_TEST(TSProductRoofParser_Initialise, 0xc1d8f0) { CheckInitialise(ctx, kRoofParser); }

DIFF_TEST(TSProductAwningParser_Steps, 0xc1d161) { CheckSteps<cTSProductAwningParser>(ctx, kAwningParser, 0xc1d161); }
DIFF_TEST(TSProductDeckFoundationParser_Steps, 0xc1ba43) { CheckSteps<cTSProductDeckFoundationParser>(ctx, kDeckParser, 0xc1ba43); }
DIFF_TEST(TSProductFireplaceParser_Steps, 0xc1c7c7) { CheckSteps<cTSProductFireplaceParser>(ctx, kFireplaceParser, 0xc1c7c7); }
DIFF_TEST(TSProductModularStairsParser_Steps, 0xc1c096) { CheckSteps<cTSProductModularStairsParser>(ctx, kStairsParser, 0xc1c096); }
DIFF_TEST(TSProductRoofParser_Steps, 0xc1d8f0) { CheckSteps<cTSProductRoofParser>(ctx, kRoofParser, 0xc1d8f0); }

DIFF_TEST(TSProductAwningParser_Scripts, 0xc1caba) { CheckScripts(ctx, kAwningParser); }
DIFF_TEST(TSProductDeckFoundationParser_Scripts, 0xc1b287) { CheckScripts(ctx, kDeckParser); }
DIFF_TEST(TSProductFireplaceParser_Scripts, 0xc1c636) { CheckScripts(ctx, kFireplaceParser); }
DIFF_TEST(TSProductModularStairsParser_Scripts, 0xc1bea7) { CheckScripts(ctx, kStairsParser); }
DIFF_TEST(TSProductRoofParser_Scripts, 0xc1d73d) { CheckScripts(ctx, kRoofParser); }

DIFF_TEST(TSProductBuildParsers_NothingLeaks, 0xc1b757)
{
    for (const ParserClass *c : kParsers) CheckNothingLeaks(ctx, *c);
}

// The vtordisp thunks of the game's tables that are these classes' own. The interface slots of a stairs parser lead through them;
// TSProductBuildParsers_InterfaceTables compares where each leads and by how much it moves the object.
//   cTSProductModularStairsParser
//     0xc1be4f 0xc1be5a 0xc1be65 0xc1be70 0xc1be7b 0xc1be86 0xc1be91 0xc1be9c 0xc1c083 0xc1c15f 0xc1c16a 0xc1c175
//     0xc1c18c 0xc1c197 0xc1c1a2 0xc1c1ad 0xc1c1b8 0xc1c1c3 0xc1c1ce 0xc1c1d9 0xc1c1e4 0xc1c1ef 0xc1c1fa 0xc1c210
//     0xc1c21b 0xc1c226 0xc1c231 0xc1c23c 0xc1c247 0xc1c252 0xc1c25d 0xc1c268 0xc1c273 0xc1c27e 0xc1c289 0xc1c294
//     0xc1c29f 0xc1c2aa 0xc1c2b5 0xc1c2c0 0xc1c2cb 0xc1c2d6 0xc1c2e1 0xc1c2ec 0xc1c2f7 0xc1c302 0xc1c30d 0xc1c318
//     0xc1c323 0xc1c32e 0xc1c339 0xc1c344
//   thunks right in front of the bodies listed at the top
//     0xc1ba3b 0xc1c08e 0xc1c7bf 0xc1d159 0xc1d8e8
