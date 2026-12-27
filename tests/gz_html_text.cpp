// The text helpers of the HTML parser (src/gz/HTMLText.size.cpp): positions, white space, tags and attribute values.
//
// Texts are drawn from the characters the functions look for, whole and broken UTF-8 characters among them.
//
// Narrowings:
// - 0x987ec2: positions run up to the end of the text, not past it: every caller compares with the length first (0x98749a,
//   0x9873d9, 0x98135a), and 0x987eda takes the bytes left without a look at the sign.
// - 0x98736f: a tag of nothing but white space has at most 15 characters: 0x9873a7 reads the byte before the text, which
//   is the string's own vtable word for a short text and the heap's for a longer one.
#include "gz_html_fixture.h"

#include "gz/HTMLText.h"

using namespace htmlfx;

namespace {

const char *const kPieces[] = {" ",  "\t",  "\n",    "\r",   "\f",         "\v",       "a",    "Z",    "z",
                               "A",  "[",   "`",     "@",    "{",          "/",        "=",    "\"",   "'",
                               "-",  "0",   "9",     ":",    "g",          "G",        "f",    "F",    "#",
                               "%",   "x",     "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80", "\xc3", "\x80", "\xff"};

std::string RandomText(std::mt19937 &rng, uint32_t pieces)
{
    std::string out;
    while (pieces--) out += Pick(rng, kPieces);
    return out;
}
std::string RandomSpace(std::mt19937 &rng, uint32_t most)
{
    std::string out;
    for (uint32_t n = rng() % (most + 1); n; --n) out += " \t\n\r\f"[rng() % 5];
    return out;
}
std::string RandomWord(std::mt19937 &rng)
{
    static const char *const words[] = {"br", "IMG", "table", "/P", "a", "!DOCTYPE", "\xc3\xa9t\xc3\xa9", "h1", "x/", "blockquote-long-name"};
    return Pick(rng, words);
}

// `text` with the case of every letter drawn anew.
std::string AnyCase(std::mt19937 &rng, std::string text)
{
    for (char &c : text) {
        if (rng() % 2 && c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    return text;
}

} // namespace

DIFF_TEST(HTMLText_NextPosition, 0x987ec2)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(const cRZString &, uint32_t)>(0x987ec2);
    std::mt19937 rng(0x987ec2);
    for (int i = 0; i < 4000; ++i) {
        const cRZString text(RandomText(rng, rng() % 8).c_str());
        for (uint32_t position = 0; position <= text.Strlen(); ++position) {
            const uint32_t a = original(text, position), b = htmltext::NextPosition(text, position);
            ++ctx.cases;
            if (a != b) ctx.Fail("%s at %u: %u vs %u", Quoted(text.mString).c_str(), position, a, b);
        }
    }
}

DIFF_TEST(HTMLText_IsSpace, 0x987f42)
{
    const auto original = ctx.Original<bool(__cdecl *)(const char *, int32_t)>(0x987f42);
    for (int c = 0; c < 256; ++c) {
        const char text[2] = {static_cast<char>(c), ' '};
        for (const int32_t length : {-1, 0, 1, 2}) {
            ++ctx.cases;
            if (original(text, length) != htmltext::IsSpace(text, length)) ctx.Fail("%02x, length %d", c, length);
        }
    }
}

DIFF_TEST(HTMLText_IsSpaceAt, 0x987f1b)
{
    const auto original = ctx.Original<bool(__cdecl *)(const cRZString &, uint32_t)>(0x987f1b);
    std::mt19937 rng(0x987f1b);
    uint32_t spaces = 0;
    for (int i = 0; i < 2000; ++i) {
        cRZString text(RandomText(rng, rng() % 8).c_str());
        const uint32_t length = text.Strlen();
        text.mString += "    "; // cut off again: white space stays in the buffer past the end
        text.mString.resize(length);
        for (uint32_t position = 0; position <= length + 2; ++position) {
            const bool a = original(text, position), b = htmltext::IsSpaceAt(text, position);
            ++ctx.cases;
            spaces += a;
            if (a != b) ctx.Fail("%s at %u: %d vs %d", Quoted(text.mString).c_str(), position, a, b);
        }
    }
    if (!spaces) ctx.Fail("no white space seen");
}

DIFF_TEST(HTMLText_Characters, 0x981412)
{
    const auto letter = ctx.Original<bool(__cdecl *)(char)>(0x981412);
    const auto digit = ctx.Original<bool(__cdecl *)(char)>(0x987fe4);
    for (int c = -128; c < 128; ++c) {
        ++ctx.cases;
        if (letter(static_cast<char>(c)) != htmltext::IsLetter(static_cast<char>(c))) ctx.Fail("letter %02x", c & 0xff);
        if (digit(static_cast<char>(c)) != htmltext::IsHexDigit(static_cast<char>(c))) ctx.Fail("digit %02x", c & 0xff);
    }
}

DIFF_TEST(HTMLText_TrimSpace, 0x98746c)
{
    const auto original = ctx.Original<void(__cdecl *)(cRZString &)>(0x98746c);
    std::mt19937 rng(0x98746c);
    for (int i = 0; i < 6000; ++i) {
        const std::string text = RandomSpace(rng, 3) + RandomText(rng, rng() % 12) + RandomSpace(rng, 3);
        cRZString a(text.c_str(), text.size()), b(text.c_str(), text.size());
        original(a);
        htmltext::TrimSpace(b);
        ++ctx.cases;
        if (a.mString != b.mString) ctx.Fail("%s: %s vs %s", Quoted(text).c_str(), Quoted(a.mString).c_str(), Quoted(b.mString).c_str());
    }
}

DIFF_TEST(HTMLText_SplitTag, 0x98736f)
{
    const auto original = ctx.Original<void(__cdecl *)(cRZString &, cRZString &)>(0x98736f);
    std::mt19937 rng(0x98736f);
    for (int i = 0; i < 12000; ++i) {
        std::string text;
        switch (rng() % 4) {
        case 0: text = RandomSpace(rng, 15); break;
        case 1: text = RandomText(rng, rng() % 10); break;
        default:
            text = RandomSpace(rng, 1) + RandomWord(rng) + RandomSpace(rng, 2) + RandomText(rng, rng() % 8) +
                   (rng() % 3 ? "" : "/") + RandomSpace(rng, 2);
        }
        cRZString tag[2], attributes[2] = {cRZString("before"), cRZString("before")};
        for (int side = 0; side < 2; ++side) {
            tag[side].mString = text;
            (side ? &htmltext::SplitTag : original)(tag[side], attributes[side]);
        }
        ++ctx.cases;
        if (tag[0].mString != tag[1].mString || attributes[0].mString != attributes[1].mString) {
            ctx.Fail("%s: %s %s vs %s %s", Quoted(text).c_str(), Quoted(tag[0].mString).c_str(),
                     Quoted(attributes[0].mString).c_str(), Quoted(tag[1].mString).c_str(), Quoted(attributes[1].mString).c_str());
        }
    }
}

DIFF_TEST(HTMLText_EndsWith, 0x98842c)
{
    const auto original = ctx.Original<bool(__cdecl *)(const cRZString &, char)>(0x98842c);
    std::mt19937 rng(0x98842c);
    uint32_t yes = 0;
    for (int i = 0; i < 4000; ++i) {
        const cRZString text(RandomText(rng, rng() % 5).c_str());
        const char last = rng() % 2 && !text.IsEmpty() ? text.mString.back() : *Pick(rng, kPieces);
        const bool a = original(text, last), b = htmltext::EndsWith(text, last);
        ++ctx.cases;
        yes += a;
        if (a != b) ctx.Fail("%s, %02x: %d vs %d", Quoted(text.mString).c_str(), last & 0xff, a, b);
    }
    if (!yes) ctx.Fail("no text ended so");
}

namespace {

std::string RandomNumber(std::mt19937 &rng)
{
    static const char *const kBegin[] = {"", "", "", "0x", "0X", "0", "-", "+", " ", "#"};
    static const char *const kEnd[] = {"", "", "%", "%", "px", "%%", " %"};
    std::string digits;
    switch (rng() % 4) {
    case 0: digits = std::to_string(98 + rng() % 5); break; // about the most a percentage may be
    case 1: digits = std::to_string(rng()) + std::to_string(rng() % 100); break;
    case 2: digits = RandomText(rng, rng() % 4); break;
    default: digits = std::to_string(rng() % 1000);
    }
    return Pick(rng, kBegin) + digits + Pick(rng, kEnd);
}

} // namespace

DIFF_TEST(HTMLText_ParseNumber, 0x98839f)
{
    const auto original = ctx.Original<void(__cdecl *)(const cRZString &, uint32_t *)>(0x98839f);
    std::mt19937 rng(0x98839f);
    for (int i = 0; i < 6000; ++i) {
        const cRZString text(RandomNumber(rng).c_str());
        uint32_t a = 0xcccccccc, b = 0xcccccccc;
        original(text, &a);
        htmltext::ParseNumber(text, &b);
        ++ctx.cases;
        if (a != b) ctx.Fail("%s: %x vs %x", Quoted(text.mString).c_str(), a, b);
    }
}

DIFF_TEST(HTMLText_ParseLength, 0x988308)
{
    const auto original = ctx.Original<void(__cdecl *)(const cRZString &, htmltext::Length *)>(0x988308);
    std::mt19937 rng(0x988308);
    for (int i = 0; i < 8000; ++i) {
        const cRZString text(RandomNumber(rng).c_str());
        htmltext::Length a{0xcccccccc, 0xcccccccc}, b = a;
        original(text, &a);
        htmltext::ParseLength(text, &b);
        ++ctx.cases;
        if (a.isPercent != b.isPercent || a.value != b.value) {
            ctx.Fail("%s: %x %x vs %x %x", Quoted(text.mString).c_str(), a.isPercent, a.value, b.isPercent, b.value);
        }
    }
}

DIFF_TEST(HTMLText_ParseColor, 0x988008)
{
    static const char *const kNames[] = {"BLACK", "SILVER", "GRAY", "WHITE",  "MAROON", "RED",  "PURPLE", "FUCHSIA",
                                         "GREEN", "LIME",   "OLIVE", "YELLOW", "NAVY",   "BLUE", "TEAL",   "AQUA"};
    const auto original = ctx.Original<void(__cdecl *)(const cRZString &, uint32_t *)>(0x988008);
    std::mt19937 rng(0x988008);
    uint32_t named = 0, numbers = 0;
    const auto compare = [&](const std::string &text) {
        const cRZString value(text.c_str(), text.size());
        uint32_t a = 0x12345678, b = 0x12345678;
        original(value, &a);
        htmltext::ParseColor(value, &b);
        ++ctx.cases;
        if (a != b) ctx.Fail("%s: %x vs %x", Quoted(text).c_str(), a, b);
        if (value.mString != text) ctx.Fail("%s changed", Quoted(text).c_str());
        return a != 0x12345678;
    };
    for (const char *name : kNames) {
        for (int i = 0; i < 4; ++i) named += compare(AnyCase(rng, name));
        compare(std::string("#") + name);
        compare(std::string(name) + " ");
    }
    for (int i = 0; i < 8000; ++i) {
        std::string text = rng() % 2 ? "#" : "";
        for (uint32_t n = rng() % 4 ? 6 : rng() % 9; n; --n) {
            text += rng() % 40 ? "0123456789abcdefABCDEF"[rng() % 22] : "gG/:@`#x "[rng() % 9];
        }
        numbers += compare(text);
    }
    if (named != 64 || !numbers) ctx.Fail("%u names and %u numbers known", named, numbers);
}

DIFF_TEST(HTMLText_ParseAlignment, 0x983549)
{
    static const char *const kWords[] = {"LEFT", "RIGHT", "TOP", "MIDDLE", "BOTTOM", "CENTER", "", "LEF", "LEFTS", "JUSTIFY"};
    const auto original = ctx.Original<uint32_t(__cdecl *)(cRZString &)>(0x983549);
    const auto horizontal = ctx.Original<uint32_t(__cdecl *)(cRZString &)>(0x9835c5);
    std::mt19937 rng(0x983549);
    for (const char *word : kWords) {
        for (int i = 0; i < 6; ++i) {
            const std::string text = AnyCase(rng, word);
            cRZString a(text.c_str()), b(text.c_str());
            const uint32_t first = original(a), second = static_cast<uint32_t>(htmltext::ParseAlignment(b));
            if (first != second || a.mString != b.mString) ctx.Fail("%s: %u vs %u", text.c_str(), first, second);
            cRZString c(text.c_str()), d(text.c_str());
            const uint32_t third = horizontal(c), fourth = static_cast<uint32_t>(htmltext::ParseHorizontalAlignment(d));
            if (third != fourth || c.mString != d.mString) ctx.Fail("horizontal %s: %u vs %u", text.c_str(), third, fourth);
            ctx.cases += 2;
        }
    }
}
