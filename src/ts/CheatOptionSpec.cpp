#include "ts/CheatOptionSpec.h"

#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "rz/RZTextParse.h"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <string.h> // _stricmp

using nGZCommandParser::cError;
using nGZCommandParser::cIArguments;
using nGZCommandParser::cIBaseParser;

namespace {

// The type codes of an argument (the low 14 bits of its type word); enumerations follow from kFirstEnum.
enum : uint32_t {
    kInvalid = 0, kBool = 1, kInt = 2, kFloat = 3, kDouble = 4, kCString = 5, kString = 6, kVector2 = 7, kVector3 = 8,
    kVector4 = 9, kColorRGB = 10, kColorRGBA = 11, kColorARGB = 12, kFirstEnum = 13,
};
constexpr uint32_t kTypeMask = 0x3fff;
constexpr uint32_t kArray = 0x4000;    // the argument is a vector of values
constexpr uint32_t kRepeated = 0x8000; // `...`: the argument takes every value left

constexpr int kNotEnough = 2;
constexpr int kUnknownType = 4;
constexpr int kUnknownOption = 5;
constexpr int kUnknownEnum = 6;
constexpr int kHelpRequested = 1;

bool IsLetter(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
bool IsOptionText(const char *text) { return text[0] == '-' && IsLetter(static_cast<unsigned char>(text[1])); }

// The printf the help and error texts use: the game's formats into a 0x400-byte static buffer (0xafc240 assigns it,
// 0xafc290 appends it). Ours keeps the buffer on the stack and ends the text where it was cut. ORIGINAL-BUG: the
// original leaves a text of 0x400 characters or more unterminated and runs on past the buffer.
std::string Vformat(const char *format, va_list args)
{
    char buffer[0x400];
    _vsnprintf(buffer, sizeof(buffer), format, args);
    buffer[sizeof(buffer) - 1] = '\0';
    return buffer;
}

void Assign(std::string &out, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    out = Vformat(format, args);
    va_end(args);
}

void Append(std::string &out, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    out += Vformat(format, args);
    va_end(args);
}

// 0xafb260: the first word of `rest` (words are separated by blanks); `rest` keeps what follows it.
std::string Split(std::string &rest)
{
    const char *const delimiters = " \t\n";
    std::string word = std::move(rest);
    rest.clear();
    size_t at = word.find_first_of(delimiters);
    while (at == 0) {
        word.erase(0, 1);
        at = word.find_first_of(delimiters);
    }
    if (at != std::string::npos) {
        rest = word.substr(at + 1);
        word.resize(at);
    }
    return word;
}

// 0xaf8d50: `text` one line at a time, each after `prefix`.
void PrintLines(std::string &out, const char *prefix, const std::string &text)
{
    size_t start = 0;
    for (;;) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            Append(out, "%s%s\n", prefix, text.c_str() + start);
            return;
        }
        Append(out, "%s%s\n", prefix, text.substr(start, end - start).c_str());
        start = end + 1;
    }
}

// The element types of an argument's vector (Define's destination for a repeated argument).
using Vec2 = std::array<float, 2>;
using Vec3 = std::array<float, 3>;
using Vec4 = std::array<float, 4>;

float ReadFloat(cIBaseParser *parser, const char *text)
{
    return parser ? parser->EvalFloat(text) : static_cast<float>(rztext::ParseStrtod(text));
}

} // namespace

// ---- construction ----

CheatOptionSpec::CheatOptionSpec(bool helpOption)
    : mHelpOption(helpOption)
{
    // mBits is not set here (the original leaves it as the memory was); Parse starts it from zero.
}

CheatOptionSpec::~CheatOptionSpec() = default;

// ---- Define ----

int CheatOptionSpec::Define(const char *description, const char *spec, ...)
{
    mDescription = description;
    mPositionalHelp.clear();
    mPositional.clear();
    mOptions.clear();
    mEnums.clear();
    mError = "no error";

    va_list args;
    va_start(args, spec);
    int result = 0;
    for (; spec && result == 0; spec = va_arg(args, const char *)) {
        std::string rest = spec;

        // ":name" and its table: an enumeration type.
        if (!rest.empty() && rest[0] == ':') {
            const NameValueEntry *table = va_arg(args, const NameValueEntry *);
            EnumType type;
            type.name = rest.substr(1);
            NameValueTable sorted;
            sorted.Construct(table);
            for (const NameValueTable::Entry &entry : sorted.mEntries)
                type.names.entries.push_back({entry.first, static_cast<int32_t>(entry.second)});
            type.table = table;
            mEnums.push_back(std::move(type));
            continue;
        }

        // An option starts with `-` and a letter, and a `^` after its name asks for its bit.
        Option option;
        option.bit = -1;
        bool isOption = false;
        std::string word = Split(rest);
        if (word.size() >= 2 && word[0] == '-' && IsLetter(static_cast<unsigned char>(word[1]))) {
            isOption = true;
            if (word.back() == '^') {
                word.pop_back();
                option.bit = va_arg(args, int);
            }
            option.name = word.substr(1);
            word = Split(rest);
        }
        std::vector<Entry> &target = isOption ? option.args : mPositional;

        int depth = 0;    // the brackets open
        int previous = 0; // the depth after the last argument
        while (!word.empty()) {
            if (_stricmp(word.c_str(), "...") == 0) {
                // It repeats the last argument, and nothing may follow it.
                if (!rest.empty() || target.empty()) {
                    result = 2;
                    break;
                }
                target.back().type |= kArray | kRepeated;
                word = Split(rest);
                continue;
            }

            if (word[0] == '[') {
                ++depth;
                word.erase(0, 1);
            }
            bool required = depth == previous;
            while (!word.empty() && word.back() == ']') {
                --depth;
                word.pop_back();
            }
            void *dest = va_arg(args, void *);
            int bit = -1;
            if (!word.empty() && word.back() == '^') {
                word.pop_back();
                bit = va_arg(args, int);
            }

            // `%b %d %f %g %s`, or `<name:type>` / `name:type` / `type`.
            uint32_t type = kInvalid;
            std::string name;
            if (word.size() >= 2 && word[0] == '%') {
                switch (word[1]) {
                case 'b': type = kBool; break;
                case 'd': type = kInt; break;
                case 'f':
                case 'g': type = kFloat; break;
                case 's': type = kCString; break;
                }
            } else if (!word.empty()) {
                if (word[0] == '<' && word.back() == '>') {
                    word.erase(0, 1);
                    word.pop_back();
                }
                size_t colon = word.find(':');
                if (colon != std::string::npos) {
                    name = word.substr(0, colon);
                    type = ParseType(word.substr(colon + 1));
                } else {
                    type = ParseType(word);
                }
            }
            target.push_back(Entry{type, name, dest, required, bit});
            previous = depth;
            word = Split(rest);
        }
        if (result != 0)
            break;
        if (depth != 0) {
            result = 1; // the option being built is dropped
            break;
        }

        const char *help = va_arg(args, const char *);
        if (isOption) {
            option.help = help;
            mOptions.push_back(std::move(option));
        } else {
            mPositionalHelp.append(help);
        }
    }
    va_end(args);
    return result;
}

// 0xaf8ea0: the type word of a type's name. ORIGINAL-BUG: the "[]" of an array type is only taken into account after
// the names have been compared with it, so no array type matches a name and the result is 0 (an invalid type).
uint32_t CheatOptionSpec::ParseType(const std::string &text) const
{
    uint32_t array = (text.size() > 2 && text.compare(text.size() - 2, 2, "[]") == 0) ? kArray : 0;
    static const struct {
        const char *name;
        uint32_t type;
    } kNames[] = {
        {"bool", kBool},         {"int", kInt},           {"float", kFloat},           {"double", kDouble},
        {"string", kString},     {"cstr", kCString},      {"cstring", kCString},       {"vector2", kVector2},
        {"vector3", kVector3},   {"vector4", kVector4},   {"colorRGB", kColorRGB},     {"colorRGBA", kColorRGBA},
        {"colorARGB", kColorARGB},
    };
    for (const auto &known : kNames) {
        if (_stricmp(text.c_str(), known.name) == 0)
            return array | known.type;
    }
    for (size_t i = 0; i < mEnums.size(); ++i) {
        if (_stricmp(mEnums[i].name.c_str(), text.c_str()) == 0)
            return array | static_cast<uint32_t>(kFirstEnum + i);
    }
    return 0;
}

// ---- Parse ----

void CheatOptionSpec::Parse(cIArguments *args, cIBaseParser *parser)
{
    int32_t count = 0;
    const char *const *words = nullptr;
    args->GetAll(&count, &words);
    const char *name = words[0];
    mError = "no error";
    mBits = 0;

    const char *const *cursor = words + 1;
    const char *const *end = words + count;
    size_t next = 0; // the next positional argument
    while (cursor < end) {
        if (IsOptionText(*cursor)) {
            int problem = OptionParse(&cursor, end, parser);
            if (problem != 0) {
                if (problem == kHelpRequested)
                    Format(name, mError, 1);
                // The original takes the text as the error's format, so a '%' in it would read the stack (a bug nothing relies on); ours
                // passes it as a %s argument.
                throw cError("%s", mError.c_str());
            }
        } else {
            if (next >= mPositional.size()) {
                Assign(mError, "Too many default arguments (expecting at most %d)\n", static_cast<int>(mPositional.size()));
                throw cError("%s", mError.c_str());
            }
            // The problem of a positional value (an unknown enumeration name) is left in mError, not thrown.
            StoreValue(mPositional[next], *cursor, parser);
            ++next;
            ++cursor;
        }
    }
    if (next < mPositional.size() && mPositional[next].required) {
        mError = "Not enough arguments";
        throw cError("%s", mError.c_str());
    }
}

// 0xafbb40: the option at *cursor and its values; leaves *cursor after them. Returns 0, or a problem (mError has it).
int CheatOptionSpec::OptionParse(const char *const **cursor, const char *const *end, cIBaseParser *parser)
{
    const char *name = **cursor + 1;
    ++*cursor;
    if (mHelpOption && (_stricmp(name, "help") == 0 || _stricmp(name, "h") == 0))
        return kHelpRequested;

    const Option *found = nullptr;
    for (const Option &option : mOptions) {
        if (_stricmp(option.name.c_str(), name) == 0) {
            found = &option;
            break;
        }
    }
    if (!found) {
        Assign(mError, "Unknown option '%s'", name);
        return kUnknownOption;
    }

    if (found->bit >= 0)
        mBits |= 1u << found->bit;

    const std::vector<Entry> &values = found->args;
    size_t at = 0; // the argument the next text is for
    int problem = 0;
    while (*cursor < end) {
        if (at >= values.size())
            return 0;
        const char *text = **cursor;
        if (IsOptionText(text))
            break;
        if (at == values.size() - 1 && (values[at].type & kRepeated)) {
            problem = VectorAppend(values[at], text, parser);
        } else {
            problem = StoreValue(values[at], text, parser);
            ++at;
        }
        if (problem != 0)
            break;
        ++*cursor;
    }

    if (problem == 0) {
        if (at >= values.size() || !values[at].required)
            return 0;
        size_t missing = 0;
        for (size_t i = at; i < values.size() && values[i].required; ++i)
            ++missing;
        Assign(mError, "Not enough arguments: expecting at least %d more", static_cast<int>(missing));
        problem = kNotEnough;
    }
    mError.append(" in -");
    mError.append(name);
    return problem;
}

// 0xafb660: one value of an argument into its destination.
int CheatOptionSpec::StoreValue(const Entry &entry, const char *text, cIBaseParser *parser)
{
    if (entry.bit >= 0)
        mBits |= 1u << entry.bit;

    if (entry.type & kArray) {
        nGZCommandParser::cArguments words;
        words.Parse(text, 0, 0);
        for (int32_t i = 0; i < words.Count(); ++i) {
            int problem = VectorAppend(entry, words.Argument(static_cast<uint32_t>(i)), parser);
            if (problem != 0)
                return problem;
        }
        return 0;
    }

    void *dest = entry.dest;
    switch (entry.type) {
    case kBool:
        if (dest)
            *static_cast<bool *>(dest) = parser ? parser->EvalBool(text) : std::atoi(text) != 0;
        return 0;
    case kInt:
        if (dest)
            *static_cast<int32_t *>(dest) = parser ? parser->EvalInt(text) : std::atoi(text);
        return 0;
    case kFloat:
        if (dest)
            *static_cast<float *>(dest) = ReadFloat(parser, text);
        return 0;
    case kDouble:
        if (dest)
            *static_cast<double *>(dest) = parser ? static_cast<double>(parser->EvalFloat(text)) : rztext::ParseStrtod(text);
        return 0;
    case kCString:
        if (dest)
            *static_cast<const char **>(dest) = text;
        return 0;
    case kString:
        // ORIGINAL-BUG (the declarations are the cheats'): the destination is taken as a std::string whatever it is
        // (cTSEffectCheat declares its `const char *` texture a string); the layout is the game's, so the writes agree.
        if (dest)
            *static_cast<std::string *>(dest) = text;
        return 0;
    case kVector2:
        if (dest && parser) {
            float values[2];
            const float *got = parser->EvalVector2(values, text, 1);
            std::memcpy(dest, got, sizeof(Vec2));
        }
        return 0;
    case kVector3:
        if (dest && parser) {
            float values[3];
            const float *got = parser->EvalVector3(values, text, 1);
            std::memcpy(dest, got, sizeof(Vec3));
        }
        return 0;
    case kVector4:
        if (dest && parser) {
            float values[4];
            const float *got = parser->EvalVector4(values, text, 1);
            std::memcpy(dest, got, sizeof(Vec4));
        }
        return 0;
    case kColorRGB:
        if (dest && parser) {
            float values[3];
            const float *got = parser->EvalColorRGB(values, text);
            std::memcpy(dest, got, sizeof(Vec3));
        }
        return 0;
    case kColorRGBA:
    case kColorARGB:
        if (dest && parser) {
            float values[4];
            const float *got = entry.type == kColorRGBA ? parser->EvalColorRGBA(values, text)
                                                        : parser->EvalColorARGB(values, text);
            std::memcpy(dest, got, sizeof(Vec4));
        }
        return 0;
    default:
        break;
    }

    // An enumeration: its values are the table's.
    if (entry.type > kColorARGB && entry.type < kFirstEnum + mEnums.size()) {
        const EnumType &type = mEnums[entry.type - kFirstEnum];
        int32_t value = 0;
        if (!type.names.TryLookup(text, &value)) {
            Assign(mError, "Unknown enum '%s' of type %s", text, type.name.c_str());
            return kUnknownEnum;
        }
        // The destination is not checked: an enumeration needs one.
        *static_cast<int32_t *>(dest) = value;
        return 0;
    }
    Assign(mError, "Unknown arg type %d", static_cast<int>(entry.type));
    return kUnknownType;
}

// 0xafbd40: one value appended to the vector at the argument's destination (the element type is the argument's).
int CheatOptionSpec::VectorAppend(const Entry &entry, const char *text, cIBaseParser *parser)
{
    void *dest = entry.dest;
    switch (entry.type & kTypeMask) {
    case kBool:
        if (dest)
            static_cast<std::vector<bool> *>(dest)->push_back(parser ? parser->EvalBool(text) : std::atoi(text) != 0);
        return 0;
    case kInt:
        if (dest)
            static_cast<std::vector<int32_t> *>(dest)->push_back(parser ? parser->EvalInt(text) : std::atoi(text));
        return 0;
    case kFloat:
        if (dest)
            static_cast<std::vector<float> *>(dest)->push_back(ReadFloat(parser, text));
        return 0;
    case kDouble:
        if (dest)
            static_cast<std::vector<double> *>(dest)->push_back(parser ? static_cast<double>(parser->EvalFloat(text))
                                                                        : rztext::ParseStrtod(text));
        return 0;
    case kCString:
        if (dest)
            static_cast<std::vector<const char *> *>(dest)->push_back(text);
        return 0;
    case kString:
        if (dest)
            static_cast<std::vector<std::string> *>(dest)->push_back(std::string(text));
        return 0;
    case kVector2:
        if (dest && parser) {
            Vec2 value;
            const float *got = parser->EvalVector2(value.data(), text, 1);
            static_cast<std::vector<Vec2> *>(dest)->push_back({got[0], got[1]});
        }
        return 0;
    case kVector3:
    case kColorRGB:
        if (dest && parser) {
            Vec3 value;
            const float *got = (entry.type & kTypeMask) == kVector3 ? parser->EvalVector3(value.data(), text, 1)
                                                                      : parser->EvalColorRGB(value.data(), text);
            static_cast<std::vector<Vec3> *>(dest)->push_back({got[0], got[1], got[2]});
        }
        return 0;
    case kVector4:
    case kColorRGBA:
    case kColorARGB:
        if (dest && parser) {
            Vec4 value;
            uint32_t type = entry.type & kTypeMask;
            const float *got = type == kVector4    ? parser->EvalVector4(value.data(), text, 1)
                               : type == kColorRGBA ? parser->EvalColorRGBA(value.data(), text)
                                                    : parser->EvalColorARGB(value.data(), text);
            static_cast<std::vector<Vec4> *>(dest)->push_back({got[0], got[1], got[2], got[3]});
        }
        return 0;
    default:
        Assign(mError, "Unknown vector arg type %d", static_cast<int>(entry.type));
        return kUnknownType;
    }
}

// ---- help ----

const char *CheatOptionSpec::Help(const char *name, uint32_t mode)
{
    Format(name, mError, mode);
    return mError.c_str();
}

// 0xafa6b0: how a type is written in the help.
std::string CheatOptionSpec::TypeName(uint32_t type) const
{
    std::string text;
    uint32_t code = type & kTypeMask;
    switch (code) {
    case kInvalid: text = "invalid"; break;
    case kBool: text = "bool"; break;
    case kInt: text = "int"; break;
    case kFloat: text = "float"; break;
    case kDouble: text = "double"; break;
    case kCString:
    case kString: text = "string"; break;
    case kVector2: text = "vector2"; break;
    case kVector3: text = "vector3"; break;
    case kVector4: text = "vector4"; break;
    case kColorRGB: text = "rgb"; break;
    case kColorRGBA:
    case kColorARGB: text = "rgba"; break;
    default:
        text = (code < kFirstEnum + 0x100 && code < kFirstEnum + mEnums.size()) ? mEnums[code - kFirstEnum].name
                                                                                : std::string("unknown");
        break;
    }
    if ((type & (kArray | kRepeated)) == kArray)
        text += "[]";
    return text;
}

// 0xaf8b80: an argument list as `<name:type> [<name:type>]`, and a line end.
void CheatOptionSpec::PrintArgs(std::string &out, const std::vector<Entry> &args, uint32_t mode) const
{
    bool html = mode == 2;
    if (html)
        out.append("<i>");
    int depth = 0;
    for (size_t i = 0; i < args.size(); ++i) {
        const Entry &entry = args[i];
        if (i != 0)
            out.append(" ");
        if (!entry.required) {
            out.append("[");
            ++depth;
        }
        out.append(html ? "&lt;" : "<");
        if (entry.name.empty())
            Append(out, "%s", TypeName(entry.type).c_str());
        else
            Append(out, "%s:%s", entry.name.c_str(), TypeName(entry.type).c_str());
        out.append(html ? "&gt;" : ">");
        if (entry.type & kRepeated)
            out.append(" ...");
    }
    for (; depth > 0; --depth)
        out.append("]");
    if (html)
        out.append("</i>");
    out.append("\n");
}

// 0xafa210: the help of the command `name` into `out`.
void CheatOptionSpec::Format(const char *name, std::string &out, uint32_t mode) const
{
    if (mode == 0) {
        Assign(out, "%s, %s", name, mDescription.c_str());
        return;
    }
    bool html = mode == 2;
    if (html) {
        Assign(out, "<tr><td><a name=\"%s\"></a><b>%s</b> ", name, name);
        PrintArgs(out, mPositional, mode);
        out.append("<br><blockquote><p>");
        PrintLines(out, "", mPositionalHelp);
        out.append(" Options:</p>");
    } else {
        out.assign(name);
        out.append(" ");
        PrintArgs(out, mPositional, mode);
        PrintLines(out, "    ", mPositionalHelp);
        out.append("\n    Options:\n");
    }

    for (const Option &option : mOptions) {
        Append(out, html ? "<b>-%s</b> " : "    -%s ", option.name.c_str());
        PrintArgs(out, option.args, mode);
        if (html) {
            out.append("<br><blockquote>");
            PrintLines(out, "", option.help);
            out.append("</blockquote>");
        } else {
            PrintLines(out, "        ", option.help);
        }
    }

    if (!mEnums.empty()) {
        if (html)
            out.append("\n<p>Types:</p>");
        out.append("\n");
        for (const EnumType &type : mEnums) {
            if (html)
                Append(out, "<p><b>%s</b></p><blockquote><i>", type.name.c_str());
            else
                Append(out, "%s%s:\n", "    ", type.name.c_str());
            for (const NameValueEntry *entry = type.table; entry->name; ++entry) {
                if (html)
                    Append(out, "%s</br>\n", entry->name);
                else
                    Append(out, "%s   %s\n", "    ", entry->name);
            }
            if (html)
                out.append("</i></blockquote>");
        }
    }
    if (html)
        out.append("</blockquote></td></tr>");
}
