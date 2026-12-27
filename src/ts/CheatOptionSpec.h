#pragma once
// CheatOptionSpec: the option parser of the cheat commands (the effect, effectsManager, overlay and render target manager
// cheats). A cheat describes its arguments once, in a small pattern language (Define); Parse then reads the command's
// arguments into the fields the pattern names and sets one bit per option seen; Help prints the pattern as text. RVAs are
// 1.18.0.187 (the class at 0xaf7ff0-0xafc2a0).
//
// The pattern language. Define(description, spec, ...) takes specs until a null one; each spec is a text followed by the
// arguments the text asks for:
//   ":name"  an enumeration type: the next argument is its table, an array of {name, value} ended by a null name; later
//            patterns may then use `<value:name>`.
//   "[-option^] <name:type> [<name:type>^] ..." positional arguments (no leading option) or one option (`-option`). A `^`
//            after the option name asks for a bit number (an int argument), after an argument asks for a bit number that
//            follows that argument's destination. Every argument takes a destination pointer; the spec's last argument is
//            the help text. `[` and `]` make the arguments inside optional; a trailing `...` repeats the last argument
//            (the destination is then a std::vector of the type). Types: bool int float double string cstr (a
//            `const char *` that keeps the text) vector2 vector3 vector4 colorRGB colorRGBA colorARGB or an enumeration
//            name; `%b %d %f %g %s` are the short forms of bool, int, float, float and cstr.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "gz/CommandParser.h" // EnumTable
#include "std/StdInstances.h"

namespace nGZCommandParser {
class cIArguments;
class cIBaseParser;
} // namespace nGZCommandParser

class CheatOptionSpec {
public:
    // `helpOption`: `-help` and `-h` are options of their own (Parse then throws the help text).
    explicit CheatOptionSpec(bool helpOption); // 0xaf88a0 (ret 4)
    ~CheatOptionSpec();                        // 0x2b3ef0
    CheatOptionSpec(const CheatOptionSpec &) = delete;
    CheatOptionSpec &operator=(const CheatOptionSpec &) = delete;

    // 0xaf90e0 (__cdecl, varargs): replaces the description, the argument patterns and the types. Returns 0, 1 when the
    // brackets of a spec do not balance, 2 when a `...` has nothing to repeat or is not last.
    int Define(const char *description, const char *spec, ...);

    // 0xafb500 (ret 8): reads the arguments (the command's name first) into the destinations, sets mBits; throws a
    // cError with the problem (or, for -help, the help text).
    void Parse(nGZCommandParser::cIArguments *args, nGZCommandParser::cIBaseParser *parser);

    // 0xafa670 (ret 8): the help text of the command `name`; `mode` 0 is the one-line description, 2 is HTML and any
    // other value is plain text. The text stays until the next call.
    const char *Help(const char *name, uint32_t mode);

    uint32_t Bits() const { return mBits; }
    bool Has(uint32_t bit) const { return (mBits >> bit) & 1; }

private:
    // One argument: its type word (the type in the low 14 bits, 0x4000 for an array, 0x8000 for a repeated one), the name
    // it was given, where its value goes, whether it is not inside brackets and the bit it sets (-1 for none).
    struct Entry {
        uint32_t type;
        std::string name;
        void *dest;
        bool required;
        int bit;
    };
    struct Option {
        std::string name;
        std::string help;
        std::vector<Entry> args;
        int bit;
    };
    struct EnumType {
        std::string name;
        nGZCommandParser::EnumTable names; // the type's names in the order the lookup searches
        const NameValueEntry *table;
    };

    // Format and Help build text; the printers add to it.
    void Format(const char *name, std::string &out, uint32_t mode) const; // 0xafa210
    void PrintArgs(std::string &out, const std::vector<Entry> &args, uint32_t mode) const; // 0xaf8b80
    std::string TypeName(uint32_t type) const; // 0xafa6b0
    uint32_t ParseType(const std::string &text) const; // 0xaf8ea0
    int OptionParse(const char *const **cursor, const char *const *end, nGZCommandParser::cIBaseParser *parser); // 0xafbb40
    int StoreValue(const Entry &entry, const char *text, nGZCommandParser::cIBaseParser *parser); // 0xafb660
    int VectorAppend(const Entry &entry, const char *text, nGZCommandParser::cIBaseParser *parser); // 0xafbd40

    // UNKNOWN: constructed empty by 0xaf88a0 at +0x00; no spec function reads or writes it.
    std::string mUnidentifiedString0;   // +0x00
    std::string mDescription;           // +0x18
    std::string mPositionalHelp;        // +0x30
    std::vector<Entry> mPositional;     // +0x48
    std::vector<Option> mOptions;       // +0x54
    std::vector<EnumType> mEnums;       // +0x60
    bool mHelpOption;                   // +0x6c

public:
    // The options seen by the last Parse. The constructor leaves it as it finds it (Parse starts from zero).
    uint32_t mBits; // +0x70

private:
    std::string mError; // +0x74 the problem (or the help text) of the last call
};

static_assert(sizeof(CheatOptionSpec) == 0x8c && offsetof(CheatOptionSpec, mBits) == 0x70, "CheatOptionSpec layout");
