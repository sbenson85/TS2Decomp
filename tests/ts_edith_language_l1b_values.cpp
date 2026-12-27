// Differential tests for the node describers of src/ts/cEdithLanguageFormattersL1B2.cpp (values, the user interface, calls of
// trees): the text each appends, the strings it asks for and in which order, and that it leaves nothing allocated.
//
// Narrowings, besides those of tests/ts_edith_language_l1b.h:
// 0x43e3d0: the original names the left variable a second time (0x43e5dd), only for an argument that slot 15 of the language
//   doesn't read. What that asks for was asked before, so each question for a string is compared once, and the calls for the
//   names of a tree's variables are not (their effect on the text and the counts is).
// 0x43a780, 0x43d2d0: there is always an object with a behaviour. The original checks (0x43a832, 0x43d99b), but its only
//   caller 0x4444a0 has done so.
// 0x43b340: the original looks a definition up by the object's portal index and drops the answer (0x43b3df), not compared.
#include "ts_edith_language_l1b.h"

using namespace edithl1b;

DIFF_TEST(EdithDescribe_Expression, 0x43e3d0)
{
    static uint64_t namedFlags;
    namedFlags = 0;
    static const uint16_t kFlagWords[] = {5, 8, 0xd, 0x22, 0x28, 0x2a, 0x3f, 0x62}; // of an object's data: flags with names
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Word(6) = Value(r);
        param.Byte(9) = static_cast<uint8_t>(r() % 4 ? 7 + r() % 5 : r());
        param.Byte(0xa) = static_cast<uint8_t>(r() % 0x38);
        if (r() % 3) param.Byte(0xb) = 7;
        if (r() % 2) {
            param.Byte(0xa) = static_cast<uint8_t>(3 + r() % 2);
            param.Word(4) = kFlagWords[r() % std::size(kFlagWords)];
            namedFlags += param.Byte(9) >= 8 && param.Byte(9) <= 0xa && param.Byte(0xb) == 7;
        }
    };
    Options options;
    options.seeds = 6000;
    options.adjust = [](Seen &seen) {
        std::vector<tsfake::Ask> once;
        for (const tsfake::Ask &ask : seen.asks)
            if (std::find(once.begin(), once.end(), ask) == once.end()) once.push_back(ask);
        seen.asks = once;
        seen.calls.erase(seen.calls.begin(), seen.calls.end() - std::size(kCounted));
    };
    CompareDescriber(ctx, 0x43e3d0, Replacement<edith::DescribeExpression>(), shape, {"\""}, options);
    fuzz::RequireOccurred(ctx, "a flag with a name", namedFlags, 200);
}

DIFF_TEST(EdithDescribe_ArrayOperation, 0x43a780)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Byte(5) = static_cast<uint8_t>(r() % 16);
        if (r() % 2) param.Byte(6) = 0;
        param.Word(7) = Value(r);
        PutVariable(param, 9, r);
        PutVariable(param, 0xc, r);
    };
    Options options;
    options.seeds = 3000;
    CompareDescriber(ctx, 0x43a780, Replacement<edith::DescribeArrayOperation>(), shape,
                     {"Stack Object's", "My Object", "Clear", "Return", "Resize", "Init", "front of", "back of", "position indicated",
                      "Remove front", "Remove back", "position given", "Advance", "Swap", "Sort", "Fennell"},
                     options);
}

DIFF_TEST(EdithDescribe_FindFunctionalObject, 0x43edd0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        if (r() % 2) param.Byte(6) &= static_cast<uint8_t>(r() & r());
        PutVariable(param, 7, r);
    };
    Options options;
    options.seeds = 3000;
    CompareDescriber(ctx, 0x43edd0, Replacement<edith::DescribeFindFunctionalObject>(), shape,
                     {"Outside", "Inside", ", In Room", "Not In", "Room In Temp", "Array Only", "Site", "Lockout", "Relative"}, options);
}

DIFF_TEST(EdithDescribe_UIEffect, 0x448940)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Byte(4) = static_cast<uint8_t>(r() % 13);
        param.Word(5) = Value(r);
        param.Word(7) = Value(r);
        if (r() % 2) param.Word(0xa) = static_cast<uint16_t>(r() % 2 ? 0 : 0x100);
        param.Word(0xc) = Value(r);
        param.Byte(0xe) = static_cast<uint8_t>(r() % 4);
        param.Word(0xf) = Value(r);
        param.Byte(0x11) = static_cast<uint8_t>(r() % 0x38);
    };
    Options options;
    options.seeds = 4000;
    CompareDescriber(ctx, 0x448940, Replacement<edith::DescribeUIEffect>(), shape,
                     {"Press", "Disable Control", "Enable", "Play", "Set Event tree", "Reset State", "Disable All", "Reset event",
                      "TNS node", "Visible", "Hidden", "in window ???", "Control ???", "Starting", "Stopping", "Private", "SemiGlobal",
                      "Global", "No Event Tree", "TNS ID"},
                     options);
}

// Every type of dialog.
DIFF_TEST(EdithDescribe_Dialog, 0x43d2d0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        static const uint8_t types[] = {8, 9, 0xa, 0xe, 0x16, 0x19};
        param.Byte(9) = static_cast<uint8_t>(r() % 3 ? r() % 0x5a : types[r() % std::size(types)]);
        if (r() % 2) param.Byte(0xc) &= ~2;
        param.Byte(0x10) = static_cast<uint8_t>(r() % 7);
        param.Word(0x11) = Value(r);
    };
    Options options;
    options.seeds = 12000;
    CompareDescriber(ctx, 0x43d2d0, Replacement<edith::DescribeDialog>(), shape,
                     {"message: ", "choice: ", ":= tri choice", "text entry", "tutorial: ", "Phone Services", "Phone Invite",
                      "Phone Party", "Notification ", "Notification Stop", "Notification Modify", "Magazine", "Jewelry", "VideoGame",
                      "Food", "Phone Special", "Clothing Purchase", "Clothing Selection", "Tutorial Tasks", "ListSelect", "Try On",
                      "Tutorial Next ", "Baby Name", "Aspirations", "Next Modal", "Major", "Resurr", "Fire Forget", "Grave",
                      "Another Lot", "Dating", "Manage Groups", "Phone Groups", "Turn On/Off", "Hire", "Transportation",
                      "Sew Clothing", "Sew Customized", "Roommate", "Private :", "Semiglobal :", "Global :", "string error", "...",
                      "message Index", "Yes", "No button", "Title", "Cancel", "Sim Type", "System Type", "System Dialog", "Birthday",
                      "about Object", "putting", "getting", "icon: #5", "icon: name", "Getting Text", "passing through"},
                     options);
}

DIFF_TEST(EdithDescribe_Debug, 0x43ceb0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        for (const uint32_t offset : {4, 7, 0xa, 0xd}) PutVariable(param, offset, r);
        param.Byte(0x11) = static_cast<uint8_t>(r() % 9);
    };
    CompareDescriber(ctx, 0x43ceb0, Replacement<edith::DescribeDebug>(), shape,
                     {"param 3", "Toggle Window", "Ticker", "Slots", "Bones", "Anim Info", "Cheat", "Happy Log"});
}

DIFF_TEST(EdithDescribe_CallNamedTree, 0x43b340)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        for (const uint32_t offset : {0xa, 0xd, 0x10}) PutVariable(param, offset, r);
    };
    CompareDescriber(ctx, 0x43b340, Replacement<edith::DescribeCallNamedTree>(), shape,
                     {"???", "truetrue", "truefalse", "falsetrue", "falsefalse", "current tree", "param 0 = "});
}

// A call of a tree, and a primitive nobody describes.
DIFF_TEST(EdithDescribe_TreeCall, 0x447ac0)
{
    using TreeCall = void(__thiscall *)(void *, const XPrimParam *, void *, cIGZString *, uint32_t, uint32_t);
    Fixture fixture(ctx);
    const TreeCall sides[] = {ctx.Original<TreeCall>(0x447ac0), reinterpret_cast<TreeCall>(&edith::DescriberAdapters::TreeCall)};
    Scenarios scenarios;
    bool warm = false;
    for (const uint32_t seed : fuzz::Seeds(8000)) {
        std::mt19937 r(seed * 2654435761u + 0x447ac0);
        XPrimParam param = RandomParam(r);
        static const uint8_t passes[] = {0, 1, 2, 3, 4, 0xfe, 0xff};
        for (const uint32_t offset : {4, 7, 0xa, 0xd}) PutVariable(param, offset, r);
        param.Byte(0x10) = passes[r() % std::size(passes)];
        const unsigned unset = r() % 4; // which halves of the first eight bytes are -1
        if (unset & 1) param.Dword(4) = 0xffffffff;
        if (unset & 2) param.Dword(8) = 0xffffffff;
        static const uint16_t opcodes[] = {0x15, 0xff, 0x100, 0x101, 0x1000, 0x7fff, 0x8000};
        const uint32_t opcode = opcodes[r() % std::size(opcodes)], treeId = r() & 0xffff;
        const std::string initial = r() % 3 ? TextFor(r()) : "";
        gWorld = Fixture::Draw(seed, r);
        const auto run = [&](int side) {
            return fixture.Observe(side, initial, [&](void *language, cIGZString *out) {
                sides[side](language, &param, &F(kObject), out, opcode, treeId);
            });
        };
        if (!warm) run(0), run(1), warm = true;
        const Seen original = run(0);
        if (!fixture.Same(original, run(1))) return;
        for (const char *const word : {"(params ", "(stack ", "(with ", "original param 0", "original param 9"})
            scenarios.Note(word, original.text.find(word) != std::string::npos);
        const bool isCall = opcode >= 0x100 && opcode < 0x8000;
        const bool showsNumbers = isCall && gWorld.hasProperties && !gWorld.isNameless && !gWorld.hasTree;
        scenarios.Note("numbers for more than eight parameters",
                       showsNumbers && unset != 3 && gWorld.parameterCount > 8 && (gWorld.parameterFlags & 0x180) == 0x180);
        scenarios.Note("temps for more than four parameters", showsNumbers && unset == 3 && gWorld.parameterCount > 4);
        scenarios.Note("no properties", isCall && !gWorld.hasProperties);
        scenarios.Note("a tree without parameters", showsNumbers && !gWorld.parameterCount);
        scenarios.Note("a tree whose parameters go unnamed", isCall && gWorld.hasProperties && gWorld.isNameless && unset == 3);
    }
    scenarios.Require(ctx, 5);
}
