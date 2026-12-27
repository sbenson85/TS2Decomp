// Differential tests for the parsers of the catalogue's partition scripts (src/ts/cTSProductPartitionParser.h):
// cTSProductPartitionParser and the wall, fence and fence arch parsers, with the 31 commands they register. Each script's lines
// run on a parser the image built and on ours. The image's parser makes the image's products, ours makes ours; the errors and all
// members of all products are compared after every line.
//
// Covered, by table:
//   primary         slot 0 0xc215da 0xc19cb3 0xc1a523 0xc1ac48, slot 17 0xc1c205, slot 18 0xc224fb, a wall parser's slot 19
//                   0xc1a309
//   cIBaseParser    Initialise 0xc21ff1 0xc1a0ac 0xc1a829 0xc1af60
//   the commands (Execute, GetName), in the order they are registered
//     partition     mayChangeSurface 0xc21aec 0xc224c5, mayAttachObjects 0xc21a5d 0xc224bf, mayCutAway 0xc21b7b 0xc224cb,
//                   requiresFlatBottom 0xc21d01 0xc224dd, requiresFlatTop 0xc21d90 0xc224e3, submersible 0xc21eaa 0xc224ef,
//                   mayPlaceDiagonally 0xc21c0a 0xc224d1, verticalSpan 0xc21f39 0xc224f5, blocksLocomotion 0xc2171a 0xc224a1,
//                   blocksPlacement 0xc217a9 0xc224a7, bearsLoad 0xc215fc 0xc22495, blocksLight 0xc2168b 0xc2249b,
//                   hasLightMap 0xc219ce 0xc224b9, notRendered 0xc21c99 0xc224d7, deleteTool 0xc21838 0xc224ad,
//                   deleteTools 0xc218f0 0xc224b3, requiresSupportUnderneath 0xc21e1f 0xc224e9
//     wall          wall 0xc19da1 0xc1a257, defaultPattern 0xc19d2d 0xc1a251, wallThickness 0xc19ec4 0xc1a25d,
//                   invisibleLightBlocking 0xc19f7c 0xc1a263, stageWall 0xc1a004 0xc1a269
//     fence         fence 0xc1a612 0xc1a98d, railModel 0xc1a7aa 0xc1a999, diagRailModel 0xc1a59d 0xc1a987, postModel 0xc1a735
//                   0xc1a993
//     fence arch    fenceArch 0xc1adc8 0xc1b0f3, archCenterModel 0xc1acdf 0xc1b0e7, archEastModel 0xc1ad53 0xc1b0ed,
//                   archWestModel 0xc1aeeb 0xc1b0f9, archPostModel 0xc1ac6a 0xc1b0e1
//
// Not compared:
// - The commands that work on the last product only run once there is one, and it is of the parser's own kind: with none they
//   ask for product -1, and GetProductAt reads the word before the vector (0xc1864e); the answer is called unchecked:
//   0xc21aec (0xc21b49), 0xc21a5d (0xc21aba), 0xc21b7b (0xc21bd8), 0xc21d01 (0xc21d5e), 0xc21d90 (0xc21ded), 0xc21eaa
//   (0xc21f07), 0xc21c0a (0xc21c67), 0xc21f39 (0xc21fb4), 0xc2171a (0xc21777), 0xc217a9 (0xc21806), 0xc215fc (0xc21659),
//   0xc2168b (0xc216e8), 0xc219ce (0xc21a2b), 0xc21c99 (0xc21cd1), 0xc21838 (0xc218b3), 0xc218f0 (0xc21980), 0xc21e1f
//   (0xc21e7a), 0xc19d2d (0xc19d71), 0xc19ec4 (0xc19f3f), 0xc19f7c (0xc19fbf), 0xc1a004 (0xc1a047), 0xc1a7aa (0xc1a7ee),
//   0xc1a59d (0xc1a5e1), 0xc1a735 (0xc1a779), 0xc1acdf (0xc1ad23), 0xc1ad53 (0xc1ad97), 0xc1aeeb (0xc1af2f), 0xc1ac6a
//   (0xc1acae).
// - The error for an id used twice: 0xc19da1 (0xc19e8b), 0xc1a612 (0xc1a6fc) and 0xc1adc8 (0xc1aeb2) push the id's number where
//   the message's "%s" wants a text, so the original reads the text from that address; ours prints the script's word. The ids
//   the scripts repeat are therefore the address of a buffer that holds the very word: both messages are then the same.
// - The order in which the base classes free their members, after 0xc2156c has freed the parser's own tables and goes on to
//   0xc21269 (0xc215d5): the same blocks are freed, which is compared. The frees before that are compared in order. 0xc19c50,
//   0xc1a4cb and 0xc1abf0 end in 0xc2156c (0xc19cae, 0xc1a51e, 0xc1ac43).
// - The original stores the virtual bases' pure tables first when it is the most derived: 0xc2149a (0xc214b1-0xc214df),
//   0xc19b92 (0xc19ba9-0xc19bd7), 0xc1a432 (0xc1a442-0xc1a470), 0xc1ab57 (0xc1ab67-0xc1ab95). The class's own tables overwrite
//   them before anything reads them, so only the finished object is compared. The members of cBaseParser and cTSProductParser
//   are compared through what the parser does: those classes have tests of their own.
#include "ts_product_partition.h"

#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "ts/cTSProductPartitionParser.h"
#include "ts_services_fixture.h"

#include <windows.h>

#include <algorithm>

using namespace partfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSProductPartitionParser", cTSProductPartitionParser::kPrimaryVTable, &OwnVTable<cTSProductPartitionParser, 0>},
    {"cTSProductPartitionParser cIGZUnknown", cTSProductPartitionParser::kRootVTable, &OwnVTable<cTSProductPartitionParser, 0x1e8>},
    {"cTSProductPartitionParser cIBaseParser", cTSProductPartitionParser::kParserVTable, &OwnVTable<cTSProductPartitionParser, 0x1f0>},
    {"cTSProductWallParser", cTSProductWallParser::kPrimaryVTable, &OwnVTable<cTSProductWallParser, 0>},
    {"cTSProductWallParser cIGZUnknown", cTSProductWallParser::kRootVTable, &OwnVTable<cTSProductWallParser, 0x1f4>},
    {"cTSProductWallParser cIBaseParser", cTSProductWallParser::kParserVTable, &OwnVTable<cTSProductWallParser, 0x1fc>},
    {"cTSProductFenceParser", cTSProductFenceParser::kPrimaryVTable, &OwnVTable<cTSProductFenceParser, 0>},
    {"cTSProductFenceParser cIGZUnknown", cTSProductFenceParser::kRootVTable, &OwnVTable<cTSProductFenceParser, 0x1e8>},
    {"cTSProductFenceParser cIBaseParser", cTSProductFenceParser::kParserVTable, &OwnVTable<cTSProductFenceParser, 0x1f0>},
    {"cTSProductFenceArchParser", cTSProductFenceArchParser::kPrimaryVTable, &OwnVTable<cTSProductFenceArchParser, 0>},
    {"cTSProductFenceArchParser cIGZUnknown", cTSProductFenceArchParser::kRootVTable, &OwnVTable<cTSProductFenceArchParser, 0x1e8>},
    {"cTSProductFenceArchParser cIBaseParser", cTSProductFenceArchParser::kParserVTable, &OwnVTable<cTSProductFenceArchParser, 0x1f0>},
};
REGISTER_VT_PAIRS(kPairs);

constexpr vtpair::Side kSides[] = {vtpair::Side::Original, vtpair::Side::Ours};

struct ParserClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    uint32_t primary, unknown, parser; // the tables
    size_t size;
    const ProductClass *product;         // what its script makes
    std::vector<const char *> commands; // its own, after the partitions'; the first makes a product
};

const std::vector<const char *> kPartitionCommands = {
    "mayChangeSurface", "mayAttachObjects",   "mayCutAway",       "requiresFlatBottom", "requiresFlatTop",          "submersible",
    "verticalSpan",     "mayPlaceDiagonally", "blocksLocomotion", "blocksPlacement",    "bearsLoad",                "blocksLight",
    "hasLightMap",      "notRendered",        "deleteTool",       "deleteTools",        "requiresSupportUnderneath"};

const ParserClass kPartitionParser{"cTSProductPartitionParser",
                                   0xc2149a,
                                   0xc2156c,
                                   &AN_cTSProductPartitionParser_Constructor,
                                   &AN_cTSProductPartitionParser_Destructor,
                                   cTSProductPartitionParser::kPrimaryVTable,
                                   cTSProductPartitionParser::kRootVTable,
                                   cTSProductPartitionParser::kParserVTable,
                                   cTSProductPartitionParser::kSize,
                                   &kPartition,
                                   {}};
const ParserClass kWallParser{"cTSProductWallParser",
                              0xc19b92,
                              0xc19c50,
                              &AN_cTSProductWallParser_Constructor,
                              &AN_cTSProductWallParser_Destructor,
                              cTSProductWallParser::kPrimaryVTable,
                              cTSProductWallParser::kRootVTable,
                              cTSProductWallParser::kParserVTable,
                              cTSProductWallParser::kSize,
                              &kWall,
                              {"wall", "defaultPattern", "wallThickness", "invisibleLightBlocking", "stageWall"}};
const ParserClass kFenceParser{"cTSProductFenceParser",
                               0xc1a432,
                               0xc1a4cb,
                               &AN_cTSProductFenceParser_Constructor,
                               &AN_cTSProductFenceParser_Destructor,
                               cTSProductFenceParser::kPrimaryVTable,
                               cTSProductFenceParser::kRootVTable,
                               cTSProductFenceParser::kParserVTable,
                               cTSProductPartitionParser::kSize,
                               &kFence,
                               {"fence", "railModel", "diagRailModel", "postModel"}};
const ParserClass kArchParser{"cTSProductFenceArchParser",
                              0xc1ab57,
                              0xc1abf0,
                              &AN_cTSProductFenceArchParser_Constructor,
                              &AN_cTSProductFenceArchParser_Destructor,
                              cTSProductFenceArchParser::kPrimaryVTable,
                              cTSProductFenceArchParser::kRootVTable,
                              cTSProductFenceArchParser::kParserVTable,
                              cTSProductPartitionParser::kSize,
                              &kFenceArch,
                              {"fenceArch", "archCenterModel", "archEastModel", "archWestModel", "archPostModel"}};
const ParserClass *const kParsers[] = {&kPartitionParser, &kWallParser, &kFenceParser, &kArchParser};

cTSProductPartitionParser *BuildParser(difftest::Context &ctx, const ParserClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProductPartitionParser *>(memory);
}

// "add <id>" for the plain parser, which has no command that makes a product.
class AddCommand : public gzcmd::cCommandT {
public:
    AddCommand(difftest::Context &ctx, vtpair::Side side) : mContext(ctx), mSide(side) {}
    void Execute(nGZCommandParser::cIArguments *arguments) override
    {
        const char *const *const words = arguments->PositionalExactly(1);
        auto *const parser = static_cast<cTSProductParser *>(mState);
        const uint32_t id = parser->EvalUint(words[0]);
        cTSProductPartition *const product = Build(mContext, kPartition, mSide);
        product->AddRef();
        product->SetGuid(id);
        parser->AddProduct(product);
        product->Release();
    }
    const char *GetName() override { return "add"; }

private:
    difftest::Context &mContext;
    vtpair::Side mSide;
};

bool InitialiseWithAdd(difftest::Context &ctx, const ParserClass &c, cTSProductPartitionParser *parser, vtpair::Side side, uint8_t caseSensitive)
{
    const bool initialised = parser->Initialise(caseSensitive);
    if (&c == &kPartitionParser) parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new AddCommand(ctx, side)));
    return initialised;
}
const char *MakeCommand(const ParserClass &c) { return c.commands.empty() ? "add" : c.commands[0]; }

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

void DumpProducts(Log &log, const ParserClass &c, cTSProductPartitionParser *parser)
{
    const int32_t count = parser->GetProductCount();
    log.push_back(Format("%d products", count));
    for (int32_t i = 0; i < count; ++i) {
        void *out = nullptr;
        parser->GetProductAt(i, cITSProductPartition::kIid, &out);
        cTSProductPartition *const product = ObjectOf(*c.product, cITSProductPartition::kIid, out);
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

const char *const kSpanWords[] = {"floortofloor", "floortoroof", "fixedheight", "floortostairs", "floortofloorbasedceiling", "stage",
                                  "floor",        "",            "FloorToRoof"};
const char *const kToolWords[] = {"partition", "roof", "levelroom", "modularstairs", "stairs", "part", "", "Roof"};
const char *const kThicknessWords[] = {"standard", "none", "thick", "", "None"};

// What the parser's slots answer for each word of the sets, and for some that are in none.
void DumpWords(Log &log, const ParserClass &c, cTSProductPartitionParser *parser)
{
    for (const char *word : kSpanWords) {
        Guarded(log, [&] { log.push_back(Quoted(word) + Format(" %x", static_cast<uint32_t>(parser->GetVerticalSpan(word)))); });
    }
    for (const char *word : kToolWords) Guarded(log, [&] { log.push_back(Quoted(word) + Format(" %x", parser->GetDeleteTool(word))); });
    if (&c != &kWallParser) return;
    auto *const wallParser = static_cast<cTSProductWallParser *>(parser);
    for (const char *word : kThicknessWords) {
        Guarded(log, [&] { log.push_back(Quoted(word) + Format(" %x", static_cast<uint32_t>(wallParser->GetThickness(word)))); });
    }
}

// As the most derived: the tables, the words and the state. As the base part of a bigger object: the tables and vtordisps go where
// that object's virtual base table says, and nothing between the members and them is written.
void CheckConstruct(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductPartitionParser *const parser = BuildParser(ctx, c, kSides[side]);
        DumpTables(logs[side], reinterpret_cast<const uint8_t *>(parser), kSides[side], 8, c.primary, {{c.unknown, false}, {c.parser, true}});
        DumpWords(logs[side], c, parser);
        DumpProducts(logs[side], c, parser);
        logs[side].push_back(Format("state %x, initialised %d", vtpair::WordAt(parser, 4), parser->IsInitialised()));
        delete parser;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    static const int32_t kOffsets[] = {-8, 0x228, 0x240}, kFaceOffsets[] = {-4, -0x1c};
    constexpr size_t kBlock = 0x280, kAfterMembers = 0x1e4;
    const size_t members = &c == &kWallParser ? kAfterMembers + 0xc : kAfterMembers;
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

// A parser with or without its commands lets its products go and frees all it has: the commands, then the classes' own tables of
// words, each block in the original's order, and then what the base classes have. The test keeps a reference to the products to
// see them go: they are the last.
void CheckDestruct(difftest::Context &ctx, const ParserClass &c, bool initialised, bool deleting, uint32_t flags)
{
    constexpr size_t kVerticalSpans = 0x1cc; // the table freed last: it is cTSProductPartitionParser's first member
    Log logs[2];
    for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
        for (int side = 0; side < 2; ++side) {
            Log log;
            cTSProductPartition *products[3];
            difftest::AllocationCounter counter;
            cTSProductPartitionParser *const parser = BuildParser(ctx, c, kSides[side]);
            if (initialised) InitialiseWithAdd(ctx, c, parser, kSides[side], 1);
            for (uint32_t i = 0; i < 3; ++i) {
                products[i] = Build(ctx, *c.product, kSides[side]);
                products[i]->AddRef();
                products[i]->SetGuid(i);
                if (!parser->AddProduct(products[i])) ctx.Fail("%s: a product was refused", c.name);
            }
            void *result = parser;
            const uint32_t lastTable = vtpair::WordAt(parser, kVerticalSpans);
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
                while (own < frees.Count() && reinterpret_cast<uintptr_t>(frees.Pointer(own)) != lastTable) ++own;
                if (own == frees.Count()) ctx.Fail("%s destructor, side %d: a table was not freed", c.name, side);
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
            for (cTSProductPartition *product : products) left += product->Release();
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
template <size_t N> std::string WordOf(Rng &rng, const char *const (&words)[N], size_t known)
{
    const char *const word = words[rng() % 8 == 0 ? rng() % N : rng() % known];
    return *word ? MixedCase(rng, word) : "\"\"";
}

// The arguments command `name` takes, or now and then a wrong number of them or a wrong word.
std::string ArgumentsFor(Rng &rng, const std::string &name)
{
    static const char *const kTruths[] = {"true", "false", "1", "0", "(2 > 1)", "TRUE", "perhaps"};
    static const char *const kNames[] = {"Fence_Rail_Oak", "\"Two Words\"", "\"\"", "PATTERN", "a.b-C", "7"};
    const unsigned odd = rng() % 16;
    if (odd == 0) return "";
    if (odd == 1) return " true partition";
    if (name == "notRendered" || name == "invisibleLightBlocking" || name == "stageWall") return "";
    if (name == "verticalSpan") return " " + WordOf(rng, kSpanWords, 5);
    if (name == "deleteTool") return " " + WordOf(rng, kToolWords, 4);
    if (name == "wallThickness") return " " + WordOf(rng, kThicknessWords, 2);
    if (name == "deleteTools") {
        std::string words;
        for (unsigned n = rng() % 5; n > 0; --n) words += " " + WordOf(rng, kToolWords, 4);
        return words;
    }
    if (name == "defaultPattern" || name.find("Model") != std::string::npos) return std::string(" ") + kNames[rng() % 6];
    return std::string(" ") + kTruths[rng() % 7];
}

struct Coverage {
    int products = 0, duplicates = 0, errors = 0, lines = 0;
};

void RunScript(difftest::Context &ctx, Log &log, const ParserClass &c, vtpair::Side side, unsigned seed, Coverage &coverage)
{
    Rng rng(seed);
    cTSProductPartitionParser *const parser = BuildParser(ctx, c, side);
    log.push_back(Format("Initialise %d", InitialiseWithAdd(ctx, c, parser, side, rng() % 2)));
    std::vector<const char *> commands = kPartitionCommands;
    if (!c.commands.empty()) commands.insert(commands.end(), c.commands.begin() + 1, c.commands.end());
    for (int step = 0; step < 60; ++step) {
        const int32_t before = parser->GetProductCount();
        const bool makes = before == 0 || rng() % 10 == 0;
        std::string line;
        if (makes) {
            static const char *const kBadIds[] = {" wrong(", "", " 1 2"};
            line = MakeCommand(c) + (rng() % 8 == 0 ? std::string(kBadIds[rng() % 3]) : std::string(" ") + IdWord(rng()));
        } else {
            const std::string name = commands[rng() % commands.size()];
            line = name + ArgumentsFor(rng, name);
        }
        log.push_back(line);
        ++coverage.lines;
        if (!Guarded(log, [&] { parser->RunLine(line.c_str()); })) {
            ++coverage.errors;
            if (log.back().find("used twice") != std::string::npos) ++coverage.duplicates;
        }
        if (parser->GetProductCount() > before) ++coverage.products;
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
    if (coverage.products < 300 || coverage.errors < 500 || (!c.commands.empty() && coverage.duplicates < 200)) {
        ctx.Fail("%s: only %d products, %d errors and %d ids used twice in %d lines", c.name, coverage.products, coverage.errors,
                 coverage.duplicates, coverage.lines);
    }
}

// Every line of a script with all commands, errors among them, frees what it allocates.
void CheckNothingLeaks(difftest::Context &ctx, const ParserClass &c)
{
    svcfx::AllocatorScope allocator;
    std::vector<std::string> lines;
    const std::string make = MakeCommand(c);
    for (const char *arguments : {" 5", " wrong(", ""}) lines.push_back(make + arguments);
    lines.push_back(make + " " + IdWord(1));
    lines.push_back(make + " " + IdWord(1));
    for (const char *command : kPartitionCommands) {
        for (const char *arguments : {" true", " roof", " floorToFloor", ""}) lines.push_back(command + std::string(arguments));
    }
    for (size_t i = 1; i < c.commands.size(); ++i) {
        for (const char *arguments : {" none", " \"a name that is long enough for a block of its own\"", ""}) {
            lines.push_back(c.commands[i] + std::string(arguments));
        }
    }
    for (int side = 0; side < 2; ++side) {
        for (int time = 0; time < 2; ++time) { // the first time is to have what is allocated only once
            difftest::AllocationCounter counter;
            cTSProductPartitionParser *const parser = BuildParser(ctx, c, kSides[side]);
            InitialiseWithAdd(ctx, c, parser, kSides[side], 0);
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
void CheckInterfaceTables(difftest::Context &ctx, const ParserClass &c)
{
    constexpr unsigned kUnknownSlots = 3, kParserSlots = 51, kInitialise = 0;
    constexpr size_t kVirtualBases = 8; // the virtual base table pointer
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProductPartitionParser *const parser = BuildParser(ctx, c, kSides[side]);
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

} // namespace

DIFF_TEST(TSProductPartitionParser_InterfaceTables, 0xc21ff1)
{
    svcfx::AllocatorScope allocator;
    for (const ParserClass *c : kParsers) CheckInterfaceTables(ctx, *c);
}

DIFF_TEST(TSProductPartitionParser_Construct, 0xc2149a) { CheckConstruct(ctx, kPartitionParser); }
DIFF_TEST(TSProductWallParser_Construct, 0xc19b92) { CheckConstruct(ctx, kWallParser); }
DIFF_TEST(TSProductFenceParser_Construct, 0xc1a432) { CheckConstruct(ctx, kFenceParser); }
DIFF_TEST(TSProductFenceArchParser_Construct, 0xc1ab57) { CheckConstruct(ctx, kArchParser); }

DIFF_TEST(TSProductPartitionParser_Destruct, 0xc2156c) { CheckDestruct(ctx, kPartitionParser); }
DIFF_TEST(TSProductWallParser_Destruct, 0xc19c50) { CheckDestruct(ctx, kWallParser); }
DIFF_TEST(TSProductFenceParser_Destruct, 0xc1a4cb) { CheckDestruct(ctx, kFenceParser); }
DIFF_TEST(TSProductFenceArchParser_Destruct, 0xc1abf0) { CheckDestruct(ctx, kArchParser); }

DIFF_TEST(TSProductPartitionParser_Scripts, 0xc21aec) { CheckScripts(ctx, kPartitionParser); }
DIFF_TEST(TSProductWallParser_Scripts, 0xc19da1) { CheckScripts(ctx, kWallParser); }
DIFF_TEST(TSProductFenceParser_Scripts, 0xc1a612) { CheckScripts(ctx, kFenceParser); }
DIFF_TEST(TSProductFenceArchParser_Scripts, 0xc1adc8) { CheckScripts(ctx, kArchParser); }

DIFF_TEST(TSProductPartitionParser_NothingLeaks, 0xc21838)
{
    for (const ParserClass *c : kParsers) CheckNothingLeaks(ctx, *c);
}

// The commands a parser has after Initialise, by their answers in the slots of the command interface, in the order they were
// registered. A second Initialise registers them again and is true all the same.
DIFF_TEST(TSProductPartitionParser_Initialise, 0xc21ff1)
{
    svcfx::AllocatorScope allocator;
    for (const ParserClass *c : kParsers) {
        for (uint8_t caseSensitive : {uint8_t{0}, uint8_t{1}}) {
            Log logs[2];
            for (int side = 0; side < 2; ++side) {
                cTSProductPartitionParser *const parser = BuildParser(ctx, *c, kSides[side]);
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
                }
                for (const char *name : kPartitionCommands) {
                    if (!parser->HasCommand(name)) ctx.Fail("%s, side %d: no command %s", c->name, side, name);
                }
                for (const char *name : c->commands) {
                    if (!parser->HasCommand(name)) ctx.Fail("%s, side %d: no command %s", c->name, side, name);
                }
                delete parser;
            }
            CompareLogs(ctx, c->name, caseSensitive, logs[0], logs[1]);
        }
    }
}

// The vtordisp thunks of the game's tables, by the first class with the slot. The interface slots of a parser lead through them;
// TSProductPartitionParser_InterfaceTables compares where each leads and by how much it moves the object.
//   cTSProductWallParser
//     0xc19cd5 0xc19ce0 0xc19ceb 0xc19cf6 0xc19d01 0xc19d0c 0xc19d17 0xc19d22 0xc1a0a1 0xc1a0ac 0xc1a230 0xc1a23b
//     0xc1a246 0xc1a26f 0xc1a27a 0xc1a285 0xc1a290 0xc1a29b 0xc1a2a6 0xc1a2b1 0xc1a2bc 0xc1a2c7 0xc1a2d2 0xc1a2dd
//     0xc1a2e8 0xc1a2f3 0xc1a2fe 0xc1a314 0xc1a31f 0xc1a32a 0xc1a335 0xc1a340 0xc1a34b 0xc1a356 0xc1a361 0xc1a36c
//     0xc1a377 0xc1a382 0xc1a38d 0xc1a398 0xc1a3a3 0xc1a3ae 0xc1a3b9 0xc1a3c4 0xc1a3cf 0xc1a3da 0xc1a3e5 0xc1a3f0
//     0xc1a3fb 0xc1a406 0xc1a411 0xc1a41c 0xc1a427
//   cTSProductPartitionParser
//     0xc1a545 0xc1a550 0xc1a55b 0xc1a566 0xc1a571 0xc1a57c 0xc1a587 0xc1a592 0xc1a81e 0xc1a966 0xc1a971 0xc1a97c
//     0xc1a99f 0xc1a9aa 0xc1a9b5 0xc1a9c0 0xc1a9cb 0xc1a9d6 0xc1a9e1 0xc1a9ec 0xc1a9f7 0xc1aa02 0xc1aa0d 0xc1aa18
//     0xc1aa23 0xc1aa2e 0xc1aa39 0xc1aa44 0xc1aa4f 0xc1aa5a 0xc1aa65 0xc1aa70 0xc1aa7b 0xc1aa86 0xc1aa91 0xc1aa9c
//     0xc1aaa7 0xc1aab2 0xc1aabd 0xc1aac8 0xc1aad3 0xc1aade 0xc1aae9 0xc1aaf4 0xc1aaff 0xc1ab0a 0xc1ab15 0xc1ab20
//     0xc1ab2b 0xc1ab36 0xc1ab41 0xc1ab4c 0xc21ff1
//   cTSProductFenceParser
//     0xc1a829
//   cTSProductFenceArchParser
//     0xc1af60
