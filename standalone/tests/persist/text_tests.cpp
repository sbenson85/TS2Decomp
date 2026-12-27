// Numbers, lists and paths read from text.
#include "fixtures.h"

#include "app/AppInit.h"
#include "app/IniFile.h"
#include "misc/HexParse.h"
#include "rz/RZTextParse.h"
#include "rz/cRZFileName.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSAppFW.h"

#include <cstring>

namespace golden {
namespace {

using namespace persist;

void HexNumbers(Test &t)
{
    const auto parse = [](const char *text) { return Hex(hexparse::ParseHex32(text)); };
    t.Equal("digits", parse("1aF"), "0x000001af");
    t.Equal("with 0x", parse("0xDEADbeef"), "0xdeadbeef");
    t.Equal("with 0X, after blanks", parse(" \t\n0X12"), "0x00000012");
    t.Equal("eight digits, no more", parse("123456789"), "0x12345678");
    t.Equal("0x and eight digits, no more", parse("0x123456789"), "0x12345678");
    t.Equal("up to something else", parse("12g4"), "0x00000012");
    t.Equal("nothing", parse(""), "0x00000000");
    t.Equal("0x alone", parse("0x"), "0x00000000");
    t.Equal("no sign", parse("-1"), "0x00000000");
    t.Equal("a byte above 0x7f is no blank", parse("\xa0" "12"), "0x00000000");
}

void Guids(Test &t)
{
    const auto parse = [](const char *text) {
        uint32_t words[4] = {9, 9, 9, 9};
        hexparse::ParseGuidText(words, text);
        std::string all;
        for (const uint32_t word : words) all += Hex(word) + " ";
        return all;
    };
    t.Equal("a GUID", parse("{01234567-89ab-cdef-0011-223344556677}"), "0x01234567 0x89abcdef 0x00112233 0x44556677 ");
    t.Equal("without signs", parse("0123456789abcdef0011223344556677"), "0x01234567 0x89abcdef 0x00112233 0x44556677 ");
    t.Equal("an unfinished group is dropped", parse("01234567-89ab"), "0x01234567 0x00000000 0x00000000 0x00000000 ");
    t.Equal("nothing", parse(""), "0x00000000 0x00000000 0x00000000 0x00000000 ");
}

void LongNumbers(Test &t)
{
    t.Equal("sixteen hexadecimal digits", rztext::ParseHex64("0x0123456789abcdef"), 0x0123456789abcdefull);
    t.Equal("no more than sixteen", rztext::ParseHex64("1111111111111111f"), 0x1111111111111111ull);
    t.Equal("a decimal number", rztext::ParseInt64("  1234567890123"), 1234567890123ull);
    t.Equal("a negative one", static_cast<int64_t>(rztext::ParseInt64("-42")), -42);
    t.Equal("with a plus", rztext::ParseInt64("+42"), 42);
    t.Equal("a hexadecimal one", rztext::ParseInt64("0xFf"), 255);
    t.Equal("a negative hexadecimal one", static_cast<int64_t>(rztext::ParseInt64("-0x10")), -16);
    t.Equal("an octal one", rztext::ParseInt64("0777"), 511);
    t.Equal("an octal one ends at 8", rztext::ParseInt64("0178"), 15);
    t.Equal("a decimal one ends at a letter", rztext::ParseInt64("12a"), 12);
    t.Equal("beyond 64 bits it wraps", rztext::ParseInt64("18446744073709551617"), 1);
}

void Fractions(Test &t)
{
    t.Equal("a power", rztext::PowerOf(2, 10), 1024.0);
    t.Equal("a negative power", rztext::PowerOf(2, -2), 0.25);
    t.Equal("a whole number", rztext::ParseDouble("  250"), 250.0);
    t.Equal("a half", rztext::ParseDouble("-0.5"), -0.5);
    t.Equal("no digit before the point", rztext::ParseDouble(".5"), 0.5);
    t.Equal("an exponent", rztext::ParseDouble("1.5e3"), 1500.0);
    t.Equal("a negative exponent", rztext::ParseDouble("5E-1"), 0.5);
    t.Equal("no number", rztext::ParseDouble("abc"), 0.0);
    // Its fractions are sums of rounded tenths; strtod's are the nearest numbers.
    t.Equal("strtod's 0.1", rztext::ParseStrtod("0.1"), 0.1);
    t.Equal("strtod's exponent", rztext::ParseStrtod("-2.5e-2"), -0.025);
    const char *const text = "3.25,4";
    const char *end = nullptr;
    t.Equal("the first of two", rztext::ReadDouble(text, &end), 3.25);
    t.Equal("where it ends", end - text, 4);
}

// The parts of `text`, each in brackets; "!" at the end when it is not all taken.
std::string Split(const char *text, char separator, uint32_t room)
{
    cRZString parts[8];
    uint32_t count = room;
    const bool complete = rztext::SplitText(text, static_cast<uint32_t>(std::strlen(text)), separator, parts, &count);
    std::string all;
    for (uint32_t i = 0; i < count && i < 8; ++i) all += "[" + parts[i].mString + "]";
    return all + (complete ? "" : "!");
}

void Lists(Test &t)
{
    t.Equal("three parts", Split("a,b,c", ',', 8), "[a][b][c]");
    t.Equal("blanks around them", Split("  one , two,  three", ',', 8), "[one][two][three]");
    t.Equal("an empty part", Split("a,,c", ',', 8), "[a][][c]");
    t.Equal("a separator at the end", Split("a,b,", ',', 8), "[a][b]");
    t.Equal("a separator in quotes", Split("\"a,b\",c", ',', 8), "[a,b][c]");
    t.Equal("words", Split("one  two\tthree", ' ', 8), "[one][two][three]");
    t.Equal("words in quotes", Split("say \"two words\"", ' ', 8), "[say][two words]");
    t.Equal("another separator", Split("1;2,3", ';', 8), "[1][2,3]");
    t.Equal("nothing", Split("", ',', 8), "");
    t.Equal("blanks", Split(" \t ", ',', 8), "");
    t.Equal("more parts than room", Split("a,b,c", ',', 2), "[a][b]!");
}

std::string Combined(const char *path, const char *base, int32_t room = 0x208)
{
    char text[0x210];
    return inifile::CombinePath(text, path, room, base) != nullptr ? text : "none";
}

void CombinedPaths(Test &t)
{
    t.Equal("a file below a folder", Combined("sub\\file.txt", "C:\\base"), "C:\\base\\sub\\file.txt");
    t.Equal("a folder with its separator", Combined("file.txt", "C:\\base\\"), "C:\\base\\file.txt");
    t.Equal("the folder itself", Combined(".", "C:\\base"), "C:\\base");
    t.Equal("dots in between", Combined(".\\a\\.\\b", "C:\\base"), "C:\\base\\a\\b");
    t.Equal("the folder above", Combined("..\\other", "C:\\base\\deep"), "C:\\base\\other");
    t.Equal("two above", Combined("a\\..\\..\\b", "C:\\base\\deep"), "C:\\base\\b");
    t.Equal("the drive's root", Combined("..", "C:\\base"), "C:\\");
    t.Equal("nothing above the root", Combined("..\\..\\x", "C:\\base"), "none");
    t.Equal("a separator at the end stays", Combined("sub\\", "C:\\base"), "C:\\base\\sub\\");
    t.Equal("a slash at the end becomes one", Combined("sub/", "C:\\base"), "C:\\base\\sub\\");
    t.Equal("names with dots", Combined("..a\\b..\\.c", "C:\\base"), "C:\\base\\..a\\b..\\.c");
    t.Equal("without a folder", Combined("a\\b", ""), "a\\b");
    t.Equal("room for it", Combined("ab", "C:\\", 6), "C:\\ab");
    t.Equal("one byte too little", Combined("ab", "C:\\", 5), "none");
    t.Equal("a path that is too long", Combined(std::string(0x208, 'x').c_str(), "C:\\"), "none");

    cRZString out;
    const cRZString relative("a\\..\\b"), canonical("D:\\x\\y"), base("C:\\base");
    t.True("a path is resolved", inifile::ResolvePathString(&out, &relative, &base));
    t.Equal("against the folder", out.ToChar(), "C:\\base\\b");
    t.True("an absolute one too", inifile::ResolvePathString(&out, &canonical, &base));
    t.Equal("it stays", out.ToChar(), "D:\\x\\y");
}

void AbsolutePaths(Test &t)
{
    const auto absolute = [](const char *path) {
        char text[0x210];
        return std::string(inifile::MakeAbsolutePath(text, path, 0x208) != nullptr ? text : "none");
    };
    t.Equal("a drive's letter becomes a capital", absolute("c:\\a\\.\\b"), "C:\\a\\b");
    t.Equal("slashes stay but for the first", absolute("d:/a/b"), "D:\\a/b");
    t.Equal("another computer's folder", absolute("\\\\host\\share\\x\\..\\y"), "\\\\host\\share\\y");
    t.Equal("above the root", absolute("c:\\.."), "none");
    // The rest depends on the folder the test runs in: only that it is resolved the same way.
    char here[0x210];
    inifile::MakeAbsolutePath(here, ".", 0x208);
    t.Equal("the folder we are in starts at a drive or computer", here[1] == ':' ? here[2] : here[0], '\\');
    t.True("a file in it", absolute("some\\file") == Combined("some\\file", here));

    t.True("a drive's path is canonical", inifile::IsCanonicalAbsolutePath("C:\\a\\b.txt"));
    t.True("another computer's is", inifile::IsCanonicalAbsolutePath("\\\\host\\share"));
    t.True("one with dots isn't", !inifile::IsCanonicalAbsolutePath("C:\\a\\..\\b"));
    t.True("a relative one isn't", !inifile::IsCanonicalAbsolutePath("a\\b"));
    t.True("a drive alone isn't", !inifile::IsCanonicalAbsolutePath("C:a"));
    t.True("a letter", inifile::IsAsciiLetter('z') && inifile::IsAsciiLetter('A'));
    t.True("no letter", !inifile::IsAsciiLetter('[') && !inifile::IsAsciiLetter('@') && !inifile::IsAsciiLetter('1'));
}

void FileNames(Test &t)
{
    cRZFileName name(cRZString("C:\\folder\\sub\\file.tar.gz"));
    t.Equal("the drive", name.GetDrive()->ToChar(), "C:");
    t.Equal("the folder", name.GetDirectory()->ToChar(), "\\folder\\sub\\");
    t.Equal("the name", name.GetName()->ToChar(), "file.tar");
    t.Equal("the extension", name.GetExtension()->ToChar(), ".gz");
    t.True("a file's whole path", name.IsAbsoluteFile());
    t.True("not a folder's", !name.IsAbsoluteDirectory());
    const cRZString extension("txt"), directory("other");
    name.SetExtension(&extension);
    name.SetDirectory(&directory);
    name.Assemble(0xf);
    t.Equal("put together with new parts", name.mFull.ToChar(), "C:\\other\\file.tar.txt");
    name.Assemble(0xc);
    t.Equal("the name and the extension", name.mFull.ToChar(), "file.tar.txt");
    name.Assemble(3);
    t.Equal("the drive and the folder", name.mFull.ToChar(), "C:\\other\\");
    cRZString mixed("a/b\\c");
    cRZFileName::NormaliseSeparators(&mixed, '/');
    t.Equal("one kind of separator", mixed.ToChar(), "a/b/c/");
}

// The application's options, of which the neighborhoods' folders are two: the text names the option and the mask.
class Options final : public cITSAppCommon {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddOption(uint32_t, uint32_t, const char *, uint32_t, int32_t) override { return false; }
    bool GetOptionText(uint32_t id, cIGZString *out, uint32_t, uint32_t, int32_t mask) override
    {
        const char *const folder = id == 0x4c4324c5u ? "user" : id == 0x8ce453edu ? "base" : "unknown";
        out->Sprintf("%s%d/", folder, mask);
        return true;
    }
    bool GetOptionList(uint32_t, void *, uint32_t, uint32_t, int32_t) override { return false; }
    bool HasOption(uint32_t) override { return false; }
    bool IsNameUnused(cIGZString *) override { return false; }
    bool IsOptionNameUnused(uint32_t) override { return false; }
    void SetAppName(const char *) override {}
    bool ReadOptionText(uint32_t, cIGZString *, uint32_t, uint32_t, int32_t) override { return false; }
    bool ReadOptionList(uint32_t, void *, uint32_t, uint32_t, int32_t) override { return false; }
    bool InitOptions() override { return false; }
    bool FindProductDirectories() override { return false; }
    bool SetupUserDataDirectories() override { return false; }
    bool ReadResourceConfiguration() override { return false; }
    void RegisterRegistryHandlers() override {}
};

void NeighborhoodPaths(Test &t)
{
    // The options are asked for once and kept: ours are there for the time of the test.
    static Options options;
    struct Kept {
        Kept() { ts2_rva_10cc040 = &options; }
        ~Kept() { ts2_rva_10cc040 = nullptr; }
    } const kept;
    const cRZString name("T001");
    cRZString path;
    using Build = bool(__cdecl *)(const cIGZString *, cIGZString *, bool, int32_t);
    const auto built = [&](Build build, bool userData, int32_t mask) {
        return std::string(build(name.AsInterface(), path.AsInterface(), userData, mask) ? path.ToChar() : "none");
    };
    t.Equal("a neighborhood's folder", built(&BuildNeighborhoodPath, true, 7), "user7/T001/");
    t.Equal("the game's own", built(&BuildNeighborhoodPath, false, -1), "base-1/T001/");
    t.Equal("its characters", built(&BuildNeighborhoodCharactersPath, true, 1), "user1/T001/Characters/");
    t.Equal("its lots", built(&BuildNeighborhoodLotsPath, true, 1), "user1/T001/Lots/");
    t.Equal("its story", built(&BuildNeighborhoodStorytellingPath, true, 1), "user1/T001/Storytelling/");
    t.Equal("its pictures", built(&BuildNeighborhoodThumbnailsPath, false, 2), "base2/T001/Thumbnails/");
    using BuildFromChars = bool(__cdecl *)(const char *, cIGZString *, bool, int32_t);
    const auto builtFromChars = [&](BuildFromChars build) {
        return std::string(build("T002", path.AsInterface(), true, 3) ? path.ToChar() : "none");
    };
    t.Equal("by a plain name", builtFromChars(&BuildNeighborhoodPathFromChars), "user3/T002/");
    t.Equal("its characters", builtFromChars(&BuildNeighborhoodCharactersPathFromChars), "user3/T002/Characters/");
    t.Equal("its lots", builtFromChars(&BuildNeighborhoodLotsPathFromChars), "user3/T002/Lots/");
    t.Equal("its pictures", builtFromChars(&BuildNeighborhoodThumbnailsPathFromChars), "user3/T002/Thumbnails/");
    t.True("nowhere to put it", !BuildNeighborhoodPath(name.AsInterface(), nullptr, true, 1));
}

} // namespace

Area ParsingTests()
{
    return {"numbers, lists and paths in text",
            {{"hexadecimal numbers", HexNumbers},
             {"GUIDs", Guids},
             {"64-bit numbers", LongNumbers},
             {"fractions", Fractions},
             {"lists and quotes", Lists},
             {"combined paths", CombinedPaths},
             {"absolute paths", AbsolutePaths},
             {"the parts of a file's name", FileNames},
             {"a neighborhood's folders", NeighborhoodPaths}}};
}

} // namespace golden
