// Differential test for ui_text::AppendLocalizedFormat (0x7439b0), the influence callout's Sprintf with numbers in the
// player's language.
//
// Narrowings:
//   - 0x7439b0: no format ends in a single %: 0x743a3a steps over its end, and 0x743aca reads on behind it. Ours stops
//     there (a test of its own, on our side alone).
//   - 0x7439b0: how the text's block grows (0x743a00 reserves the format's length first) is not compared, only what is in
//     it and that none is left.
#include "ui_vacation_dialogs_fx.h"

#include "ui/LocalizedFormat.h"

#include <cstdint>
#include <string>

using namespace vacdlg;

namespace {

using FormatFn = uint32_t(__cdecl *)(cRZString *, const char *, ...);

// The language: it writes the number with its upper half apart, or, when it fails, nothing.
struct Language {
    bool answers = true;
    explicit Language(World &world)
    {
        world.languages.On<38, 1>([&world](const uint32_t *a) {
            if (a[0] != 0) Log("language " + N(a[0]));
            return U(&world.language);
        });
        world.language.On<18, 3>([this](const uint32_t *a) {
            Log("format " + X(a[1]) + ":" + X(a[0]));
            if (answers) reinterpret_cast<cIGZString *>(a[2])->Copy(cRZString("<" + N(static_cast<int32_t>(a[0])) + ">"));
            return answers ? 1u : 0xabcdef00u;
        });
    }
};

enum class Service { kThere, kFails, kNoLanguage, kNone };

template <class... A>
void CompareFormat(difftest::Context &ctx, Service service, const char *before, const char *format, A... arguments)
{
    std::vector<std::string> original;
    for (bool isOriginal : {true, false}) {
        World world(ctx);
        Language language(world);
        language.answers = service == Service::kThere;
        if (service == Service::kNoLanguage) world.languages.On<38, 1>([](const uint32_t *) { return 0u; });
        if (service == Service::kNone) world.cells.Set(0x10f51c8, nullptr);
        difftest::AllocationCounter counter;
        {
            cRZString text(before);
            const FormatFn run = isOriginal ? ctx.Original<FormatFn>(0x7439b0) : &ui_text::AppendLocalizedFormat;
            const uint32_t length = run(&text, format, arguments...);
            Log("'" + std::string(text.ToChar()) + "' " + N(static_cast<int32_t>(length)));
        }
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("'%s': %d blocks left", format, static_cast<int>(counter.Blocks()));
        world.LogReferences();
        if (isOriginal) {
            original = gLog;
        } else {
            SameLogs(ctx, "'" + std::string(format) + "'", original, gLog);
        }
    }
}

} // namespace

DIFF_TEST(AppendLocalizedFormat, 0x7439b0)
{
    Stands stands;
    for (Service service : {Service::kThere, Service::kFails, Service::kNoLanguage, Service::kNone}) {
        for (const char *before : {"", "what was there, longer than a short string "}) {
            CompareFormat(ctx, service, before, "");
            CompareFormat(ctx, service, before, "plain text");
            CompareFormat(ctx, service, before, "%d", 0);
            CompareFormat(ctx, service, before, "%d of %d points", 1234567, -5);
            CompareFormat(ctx, service, before, "%d%d", INT32_MIN, INT32_MAX);
            CompareFormat(ctx, service, before, "%s has %d, %s none", "Ann", 7, "a Sim with a very long name");
            CompareFormat(ctx, service, before, "%s", "");
            CompareFormat(ctx, service, before, "100%% of %d%%", 3);
            CompareFormat(ctx, service, before, "%%d%%s");
            CompareFormat(ctx, service, before, "%0 %05d, %d", 4);
            CompareFormat(ctx, service, before, "50% off, %x%i%D%S %d.", 6);
            CompareFormat(ctx, service, before, "\xc3\xa4\xff%s", "\xe4");
        }
    }

    // Ours alone: a format that ends in a single % (0x743aca).
    World world(ctx);
    cRZString text;
    const uint32_t length = ui_text::AppendLocalizedFormat(&text, "5%\0behind the end");
    ++ctx.cases;
    if (length != 2 || std::string(text.ToChar()) != "5%") ctx.Fail("a single %% at the end: '%s'", text.ToChar());
}
