// The command line, a command's words and switches, the command parser with its expressions, and the typed options of the
// cheat commands (all command names, options and help texts here are the tests' own).
#include "tests/gfx/support.h"

#include "gz/CommandBase.h"
#include "gz/cArguments.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZString.h"
#include "ts/CheatOptionSpec.h"

#include <array>

namespace golden {
namespace {

using namespace gfx;
using nGZCommandParser::cArguments;

std::string ArgumentsOf(const cRZCmdLine &line)
{
    std::string text;
    for (int32_t i = 0; i < line.ArgC(); ++i) text += "[" + std::string(line.ArgV(i)) + "]";
    return text;
}
std::string TextOf(const cRZCmdLine &line)
{
    cRZString text;
    line.GetCommandLineText(text);
    return text.mString;
}

void CommandLineWords(Test &test)
{
    const cRZCmdLine line("viewer.exe  \"two words\" -w /Size:640");
    test.Equal("words", ArgumentsOf(line), "[viewer.exe][two words][-w][/Size:640]");
    test.Equal("found without case", line.Find(cRZString("TWO WORDS"), false), 1);
    test.Equal("not found with case", line.Find(cRZString("TWO WORDS"), true), -1);
    test.Equal("a part of a word", line.FindSubString(cRZString("size"), false), 3);
    test.Equal("a part, with case", line.FindSubString(cRZString("size"), true), -1);
    test.Equal("a whole word only", line.Find(cRZString("viewer"), false), -1);
    const cRZCmdLine empty("");
    test.Equal("no words", empty.ArgC(), 0);
}

void CommandLineSwitches(Test &test)
{
    const cRZCmdLine line("viewer.exe -w /Size:640 \\deep -name:'quoted' -r1024 plain");
    test.True("a dash", line.IsSwitchPresent(cRZString("w")));
    test.True("a backslash", line.IsSwitchPresent(cRZString("DEEP")));
    test.True("with a value", line.IsSwitchPresent(cRZString("size")));
    test.True("a word is no switch", !line.IsSwitchPresent(cRZString("plain")));
    test.True("only a whole name", !line.IsSwitchPresent(cRZString("dee")));
    cRZString value;
    test.True("a value", line.IsSwitchPresent(cRZString("SIZE"), value, true));
    test.Equal("the value", value.mString, "640");
    line.IsSwitchPresent(cRZString("name"), value, true);
    test.Equal("a value without its quotes", value.mString, "quoted");
    line.IsSwitchPresent(cRZString("name"), value, false);
    test.Equal("a value with its quotes", value.mString, "'quoted'");
    test.True("no value to give", !line.IsSwitchPresent(cRZString("w"), value, true));
    test.True("a letter with its value", line.IsSwitchPresent('R', value, true));
    test.Equal("the letter's value", value.mString, "1024");
    test.Equal("a letter's place", line.GetIndexOfSwitch('w', 0), 1);
    test.Equal("not from there on", line.GetIndexOfSwitch('w', 2), -1);
    test.Equal("a name's place", line.GetIndexOfSwitch(cRZString("deep"), 0), 3);
}

void CommandLineChanges(Test &test)
{
    cRZCmdLine line("a b");
    line.InsertArgument(cRZString("c d"), 1);
    test.Equal("put in between", ArgumentsOf(line), "[a][c d][b]");
    test.Equal("the text follows, with quotes", TextOf(line), "a \"c d\" b");
    line.EraseArgument(0);
    test.Equal("taken out", ArgumentsOf(line), "[c d][b]");
    test.Equal("and from the text", TextOf(line), "\"c d\" b");
    line.EraseArgument(99);
    test.Equal("past the end: the last", ArgumentsOf(line), "[c d]");
}

std::string Words(cArguments &arguments)
{
    std::string text;
    for (int32_t i = 0; i < arguments.Count(); ++i) text += "[" + std::string(arguments.Argument(uint32_t(i))) + "]";
    return text;
}

void ArgumentWords(Test &test)
{
    cArguments arguments;
    arguments.Parse("make  \"a (b\" (1, (2,3)) tail -on -size 4 -5", 1, 0);
    test.Equal("words", Words(arguments), "[make][a (b][1, (2,3)][tail][-on][-size][4][-5]");
    test.Equal("positional words, the name left out", arguments.PositionalCount(), 3u);
    test.Equal("switches; a negative number is none", arguments.SwitchCount(), 2);
    uint32_t count = 0;
    const char *const *words = arguments.Positional(&count, 1, 3);
    test.Equal("given", count, 3u);
    test.Equal("the first", std::string(words[0]), "a (b");
    const auto error = [](const char *text) {
        cArguments parsed;
        return ErrorOf([&] { parsed.Parse(text, 0, 0); });
    };
    test.Equal("open quote", error("say \"hello"), "missing end quote");
    test.Equal("open parenthesis", error("say (1,2"), "missing ')'");
    test.Equal("closing parenthesis alone", error("say 1)"), "unexpected ')'");
    test.Equal("a dash alone", error("say - x"), "illegal switch string");
    test.True("too few", ErrorOf([&] { arguments.Positional(&count, 4, 9); }) != "(no error)");
    test.True("too many", ErrorOf([&] { arguments.Positional(&count, 0, 2); }) != "(no error)");
    test.True("not the number", ErrorOf([&] { arguments.PositionalExactly(2); }) != "(no error)");
}

void ArgumentSwitches(Test &test)
{
    cArguments arguments;
    arguments.Parse("make -Fast -size 4 5 -colour red", 1, 0);
    test.True("there", arguments.HasSwitch("fast"));
    test.True("not there", !arguments.HasSwitch("slow"));
    test.Equal("none used yet", arguments.UnusedSwitchCount(), 3);
    test.True("taken", arguments.TakeSwitch("fast"));
    test.Equal("one used", arguments.UnusedSwitchCount(), 2);
    uint32_t count = 0;
    const char *const *values = arguments.TakeSwitchArguments("size", &count, 1, 2);
    test.Equal("its values", count, 2u);
    test.Equal("the second value", std::string(values ? values[1] : ""), "5");
    test.True("a switch is taken once", arguments.TakeSwitchArguments("size", &count, 1, 2) == nullptr);
    test.True("no such switch", arguments.TakeSwitchArguments("weight", &count, 1, 2) == nullptr);
    test.True("too few values", ErrorOf([&] { arguments.TakeSwitchArgumentsExactly("colour", 2); }) != "(no error)");
    test.True("too many values", ErrorOf([&] { arguments.TakeSwitchArgumentsExactly("colour", 0); }) != "(no error)");
    test.True("a switch nobody took is an error",
              Contains(ErrorOf([&] { arguments.CheckSwitchesUsed(); }), "colour"));
    arguments.TakeSwitchArgumentsExactly("colour", 1);
    test.Equal("all taken", ErrorOf([&] { arguments.CheckSwitchesUsed(); }), "(no error)");
    arguments.Parse("make -Fast", 1, 1);
    test.True("with case", arguments.HasSwitch("Fast") && !arguments.HasSwitch("fast"));
}

void Expressions(Test &test)
{
    ParserRef<> parser;
    const auto value = [&](const char *text) { return parser->EvalFloat(text); };
    test.Equal("products first", value("1 + 2 * 3"), 7.0f);
    test.Equal("parentheses", value("(1 + 2) * 3"), 9.0f);
    test.Equal("from the left", value("10 - 4 - 3"), 3.0f);
    test.Equal("signs", value("-2 * -3"), 6.0f);
    test.Equal("remainder", value("7 % 4"), 3.0f);
    test.Equal("fractions", value("0.5 / 4"), 0.125f);
    test.Equal("a choice", value("2 > 1 ? 10 : 20"), 10.0f);
    test.Equal("the other choice", value("2 < 1 ? 10 : 20"), 20.0f);
    test.Equal("a function", value("sqrt(16) + abs(-3)"), 7.0f);
    test.Equal("a function of two", value("pow(2, 10)"), 1024.0f);
    Near(test, "degrees", value("deg2rad(180)"), 3.14159265, 1e-6);
    test.True("and, or, not", parser->EvalBool("true and not false or false"));
    test.True("not equal", parser->EvalBool("3 != 4"));
    test.True("at least", !parser->EvalBool("3 >= 4"));
    test.Equal("whole numbers", parser->EvalInt("6 * 7"), 42);
    test.Equal("rounded to the nearest", parser->EvalInt("2.75"), 3);
    test.Equal("halves to the even one", parser->EvalInt("2.5"), 2);
    test.Equal("division by zero", ErrorOf([&] { value("1 / 0"); }), "division by zero");
    test.Equal("an unknown name", ErrorOf([&] { value("sideways"); }), "Unknown operand: sideways");
    test.True("a vector is no number", ErrorOf([&] { value("(1, 2)"); }) != "(no error)");
    test.True("something left over", ErrorOf([&] { value("1 2"); }) != "(no error)");
}

void VectorExpressions(Test &test)
{
    ParserRef<> parser;
    float v[4] = {9, 9, 9, 9};
    const auto equal = [&](const std::string &what, float x, float y, float z, float w) {
        test.Equal(what + " x", v[0], x);
        test.Equal(what + " y", v[1], y);
        test.Equal(what + " z", v[2], z);
        test.Equal(what + " w", v[3], w);
    };
    parser->EvalVector4(v, "(1, 2, 3, 4)", 1);
    equal("four numbers", 1, 2, 3, 4);
    parser->EvalVector4(v, "(1, 2, 3, 4) * (2, 3, 4, 5)", 1);
    equal("a product, element by element", 2, 6, 12, 20);
    parser->EvalVector3(v, "(1, 2, 3) + (10, 20, 30)", 1);
    equal("a sum of three", 11, 22, 33, 20);
    // A number is a vector of one element, the others 0: it does not scale the whole vector.
    parser->EvalVector4(v, "(1, 2, 3, 4) * 2", 1);
    equal("times a number", 2, 0, 0, 0);
    parser->EvalVector4(v, "(1, 2, 3, 4).wzyx", 1);
    equal("in another order", 4, 3, 2, 1);
    parser->EvalColorRGBA(v, "(0.5, 0.25, 0.125, 0.75)");
    equal("a colour with alpha", 0.5f, 0.25f, 0.125f, 0.75f);
    test.True("too few elements", ErrorOf([&] { parser->EvalVector3(v, "(1, 2)", 3); }) != "(no error)");
    test.True("too many elements", ErrorOf([&] { parser->EvalVector2(v, "(1, 2, 3)", 1); }) != "(no error)");
    test.True("five elements", ErrorOf([&] { parser->EvalVector4(v, "(1, 2, 3, 4, 5)", 1); }) != "(no error)");
}

void Variables(Test &test)
{
    ParserRef<> parser;
    parser.Run("set name lamp\n"
               "seti count \"3 + 4\"\n"
               "setf ratio (1 / 8)\n"
               "setb flag 2>1\n"
               "setv3 up \"(0, 0, 2) / (1, 1, 2)\"\n"
               "seti twice \"$count * 2\"\n"
               "set joined ${name}_${count}\n"
               "sete side left \"left right\"\n");
    test.Equal("text", parser.Variable("name"), "lamp");
    test.Equal("a whole number", parser.Variable("count"), "7");
    test.Equal("a fraction", parser.Variable("ratio"), "0.125");
    test.Equal("a truth value", parser.Variable("flag"), "1");
    test.Equal("a vector", parser.Variable("up"), "(0,0,1)");
    test.Equal("from another variable", parser.Variable("twice"), "14");
    test.Equal("inside a word", parser.Variable("joined"), "lamp_7");
    test.Equal("one of the choices", parser.Variable("side"), "left");
    test.Equal("not set", parser.Variable("colour"), "(none)");
    test.True("not one of the choices", ErrorOf([&] { parser.Run("sete side up \"left right\"\n"); }) != "(no error)");
    test.Equal("kept", parser.Variable("side"), "left");

    cRZString text("$count and ${count} for $$1");
    parser->ExpandVariables(&text, true);
    test.Equal("put into a text", text.mString, "(7) and 7 for $1");
    cRZString missing("$nothing");
    test.True("an unknown variable", Contains(ErrorOf([&] { parser->ExpandVariables(&missing, true); }), "nothing"));
}

void Conditions(Test &test)
{
    ParserRef<> parser;
    const char *const script = "if ($n < 0)\n"
                               "  set size negative\n"
                               "elseif ($n < 10)\n"
                               "  if ($n = 5)\n"
                               "    set size five\n"
                               "  else\n"
                               "    set size small\n"
                               "  endif\n"
                               "else\n"
                               "  set size large\n"
                               "endif\n";
    const auto size = [&](const char *n) {
        parser->SetVariable("n", n);
        parser.Run(script);
        return parser.Variable("size");
    };
    test.Equal("the first branch", size("-1"), "negative");
    test.Equal("a nested one", size("5"), "five");
    test.Equal("its else", size("6"), "small");
    test.Equal("the last else", size("12"), "large");
    const auto error = [](const char *text) {
        ParserRef<> other;
        return ErrorOf([&] { other.Run(text); });
    };
    test.True("else alone", error("else\n") != "(no error)");
    test.True("two elses", error("if true\nelse\nelse\nendif\n") != "(no error)");
    test.True("endif alone", error("endif\n") != "(no error)");
}

void Definitions(Test &test)
{
    ParserRef<> parser;
    parser.Run("set log start\n"
               "define add(what times)\n"
               "  set log \"${log},&{what}*&{times}\"\n"
               "enddef\n");
    test.True("known", parser->HasDefinition("add"));
    test.Equal("not run by itself", parser.Variable("log"), "start");
    parser.Run("create add(plum 3)\ncreate add(\"red fig\" 1)\n");
    test.Equal("run with its arguments in place", parser.Variable("log"), "start,plum*3,red fig*1");
    test.True("unknown", ErrorOf([&] { parser.Run("create subtract(1 2)\n"); }) != "(no error)");
    test.True("not enough arguments", ErrorOf([&] { parser.Run("create add(1)\n"); }) != "(no error)");
    parser.Run("undefine add\n");
    test.True("forgotten", !parser->HasDefinition("add"));

    // An alias is a command of its own that runs its line with the words after it.
    parser.Run("alias keep \"set kept\"\nkeep 42\n");
    test.True("a command", parser->HasCommand("keep"));
    test.Equal("run", parser.Variable("kept"), "42");
}

void Namespaces(Test &test)
{
    ParserRef<> parser;
    parser.Run("set size outer\n"
               "namespace room\n"
               "  set size inner\n"
               "  set seen $size\n"
               "  set above $:size\n"
               "end\n");
    test.Equal("outside", parser.Variable("size"), "outer");
    test.Equal("inside, by its path", parser.Variable("room:size"), "inner");
    test.Equal("the innermost first", parser.Variable("room:seen"), "inner");
    test.Equal("the outermost, by a leading colon", parser.Variable("room:above"), "outer");
    test.Equal("not outside", parser.Variable("seen"), "(none)");
    parser->PushNamespace("room");
    test.Equal("opened again", parser.Variable("size"), "inner");
    parser->PopNamespace();
    test.Equal("closed again", parser.Variable("size"), "outer");
}

// A command that keeps what it was run with.
class RecordCommand : public gzcmd::cCommand {
public:
    explicit RecordCommand(std::string *log) : mLog(log) {}
    void Execute(nGZCommandParser::cIArguments *arguments) override
    {
        const bool loud = arguments->TakeSwitch("loud");
        uint32_t count = 0;
        const char *const *words = arguments->Positional(&count, 0, 9);
        for (uint32_t i = 0; i < count; ++i) *mLog += std::string(words[i]) + (loud ? "!" : ".");
    }
    const char *GetName() override { return "record"; }
    bool ChecksSwitches() override { return true; }

private:
    std::string *mLog;
};

void Commands(Test &test)
{
    std::string log;
    ParserRef<> parser;
    test.True("not known yet", !parser->HasCommand("record"));
    parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(new RecordCommand(&log)));
    test.True("known, without case", parser->HasCommand("RECORD"));
    parser.Run("record one\r\n"
               "Record two three -loud # a comment\n"
               "#< a comment\n"
               "record over several lines\n"
               "#>\n"
               "\n"
               "record \"four five\"\n");
    test.Equal("run with their words", log, "one.two!three!four five.");
    const std::string error = ErrorOf([&] { parser.Run("record six\nrecord seven -soft\nrecord eight\n", "test.txt"); });
    test.True("a switch it does not take", Contains(error, "soft"));
    test.True("the file and line", Contains(error, "test.txt(2): error: "));
    test.Equal("the lines before the error ran", log, "one.two!three!four five.six.seven.");
    const std::string unknown = ErrorOf([&] { parser->RunLine("rewind 1"); });
    test.True("an unknown command", Contains(unknown, "Unknown command") && Contains(unknown, "rewind 1"));
    test.True("taken out", parser->UnregisterCommand("record") && !parser->HasCommand("record"));
}

void Assertions(Test &test)
{
    ParserRef<> parser;
    test.Equal("a condition that holds", ErrorOf([&] { parser.Run("assert (1 < 2) \"in order\"\n"); }), "(no error)");
    test.True("one that does not", Contains(ErrorOf([&] { parser.Run("assert (2 < 1) \"out of order\"\n"); }), "out of order"));
    // Errors can be passed over, line by line.
    parser.Run("ignoreErrors true\nnonsense\nset after yes\nignoreErrors false\n");
    test.Equal("the lines after an ignored error run", parser.Variable("after"), "yes");
    test.True("no longer ignored", ErrorOf([&] { parser.Run("nonsense\n"); }) != "(no error)");
}

const NameValueEntry kFlavours[] = {{"sweet", 1}, {"sour", 2}, {"salty", 40}, {nullptr, 0}};

// Parses `words` ("name word word...") with the specification; the text of the error it throws, or "(no error)".
std::string ParseOptions(CheatOptionSpec &spec, const char *words, nGZCommandParser::cIBaseParser *parser = nullptr)
{
    cArguments arguments;
    arguments.Parse(words, 0, 0);
    return ErrorOf([&] { spec.Parse(&arguments, parser); });
}

void OptionValues(Test &test)
{
    int32_t count = 0;
    float ratio = 0.5f;
    bool on = false;
    std::string label;
    const char *const end = nullptr;
    CheatOptionSpec spec(true);
    test.Equal("a good specification", spec.Define("test options", "<count:int> [<ratio:float>]", &count, &ratio, "numbers",
                                                   "-on^ <state:bool>", 3, &on, "a switch", "-label <text:string>", &label,
                                                   "a text", end), 0);
    test.Equal("every value", ParseOptions(spec, "taste 12 0.25 -on 1 -label plum"), "(no error)");
    test.Equal("whole number", count, 12);
    test.Equal("fraction", ratio, 0.25f);
    test.True("switch", on);
    test.Equal("text", label, "plum");
    test.True("the option's bit", spec.Has(3));
    test.Equal("and no other", spec.Bits(), 8u);

    ratio = 0.5f;
    test.Equal("the least", ParseOptions(spec, "taste -7"), "(no error)");
    test.Equal("a negative number is no option", count, -7);
    test.Equal("left as it was", ratio, 0.5f);
    test.Equal("no bits", spec.Bits(), 0u);
    test.Equal("options before the numbers", ParseOptions(spec, "taste -LABEL fig 5"), "(no error)");
    test.Equal("the option takes its own", label, "fig");
    test.Equal("the number after it", count, 5);
    // Without a parser a number is read as far as it goes; with one the word is an expression.
    ParseOptions(spec, "taste 3+4");
    test.Equal("read as far as it goes", count, 3);
    ParserRef<> parser;
    ParseOptions(spec, "taste 3+4", parser.Face());
    test.Equal("an expression", count, 7);
}

void OptionErrors(Test &test)
{
    int32_t a = 0, b = 0;
    const char *const end = nullptr;
    CheatOptionSpec spec(true);
    spec.Define("test options", "<a:int>", &a, "a number", "-pair <x:int> <y:int>", &a, &b, "two numbers", end);
    test.Equal("too few", ParseOptions(spec, "taste"), "Not enough arguments");
    test.Equal("too many", ParseOptions(spec, "taste 1 2"), "Too many default arguments (expecting at most 1)\n");
    test.Equal("an unknown option", ParseOptions(spec, "taste 1 -sideways"), "Unknown option 'sideways'");
    test.Equal("an option cut short", ParseOptions(spec, "taste 1 -pair 5"),
               "Not enough arguments: expecting at least 1 more in -pair");
    const auto define = [&](const char *text) { return spec.Define("bad", text, &a, &b, "help", end); };
    test.Equal("unbalanced brackets", define("<a:int> [<b:int>"), 1);
    test.Equal("dots that are not last", spec.Define("bad", "<a:int> ... <b:int>", &a, &b, "help", end), 2);
}

void OptionLists(Test &test)
{
    std::vector<int32_t> numbers;
    std::vector<std::array<float, 3>> points;
    int32_t flavour = 0;
    const char *const end = nullptr;
    CheatOptionSpec spec(false);
    spec.Define("test options", ":Flavour", kFlavours, "[<numbers:int>] ...", &numbers, "numbers", "-points [<p:vector3>] ...",
                &points, "points", "-flavour <f:Flavour>", &flavour, "a flavour", end);
    ParserRef<> parser;
    test.Equal("lists", ParseOptions(spec, "taste (1 2 3) -points (1,2,3) (4,5,6) -flavour salty", parser.Face()), "(no error)");
    test.Equal("numbers", numbers.size(), 3u);
    test.Equal("their sum", numbers.empty() ? 0 : numbers.front() + numbers.back(), 4);
    test.Equal("points", points.size(), 2u);
    test.Equal("the last point's height", points.empty() ? 0.0f : points.back()[2], 6.0f);
    test.Equal("a name's value", flavour, 40);
    const std::string error = ParseOptions(spec, "taste -flavour bitter", parser.Face());
    test.Equal("a name that is none of them", error, "Unknown enum 'bitter' of type Flavour in -flavour");
    test.Equal("the value stays", flavour, 40);
}

void OptionHelp(Test &test)
{
    int32_t a = 0, flavour = 0;
    const char *const end = nullptr;
    CheatOptionSpec spec(true);
    spec.Define("mixes a drink", ":Flavour", kFlavours, "<cups:int> [<more:int>]", &a, &a, "how many", "-taste <f:Flavour>",
                &flavour, "which one\nor another", end);
    test.Equal("one line", std::string(spec.Help("mix", 0)), "mix, mixes a drink");
    const std::string full = "mix <cups:int> [<more:int>]\n"
                             "    how many\n"
                             "\n"
                             "    Options:\n"
                             "    -taste <f:Flavour>\n"
                             "        which one\n"
                             "        or another\n"
                             "\n"
                             "    Flavour:\n"
                             "       sweet\n"
                             "       sour\n"
                             "       salty\n";
    test.Equal("the whole help", std::string(spec.Help("mix", 1)), full);
    test.Equal("asked for by an option", ParseOptions(spec, "mix -help"), full);
    const std::string html = spec.Help("mix", 2);
    test.True("as a web page", Contains(html, "<b>mix</b>") && Contains(html, "<i>&lt;cups:int&gt; [&lt;more:int&gt;]</i>"));
}

} // namespace

Area ParserTests()
{
    return {"command lines and parsers",
            {{"command line words", CommandLineWords},
             {"command line switches", CommandLineSwitches},
             {"changing a command line", CommandLineChanges},
             {"a command's words", ArgumentWords},
             {"a command's switches", ArgumentSwitches},
             {"expressions", Expressions},
             {"vector expressions", VectorExpressions},
             {"variables", Variables},
             {"conditions", Conditions},
             {"definitions and aliases", Definitions},
             {"namespaces", Namespaces},
             {"commands", Commands},
             {"assertions and ignored errors", Assertions},
             {"option values", OptionValues},
             {"option errors", OptionErrors},
             {"option lists and names", OptionLists},
             {"option help", OptionHelp}}};
}

} // namespace golden
