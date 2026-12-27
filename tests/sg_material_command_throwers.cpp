// Differential tests for the material commands' throw helpers ThrowIfNullTexture (0xace6b0) and ThrowIfNullReleasing
// (0xace750) (src/gz/MaterialCommandThrowers.h, lane 261127h), as tests/gz_material_commands_program.cpp tests their
// twin: words 0, 1 and others, formats with and without arguments; the 2 KB buffer (filled the same before each case),
// what was thrown (the cError's message) and, for the releasing one, the Release calls on a fake reference, compared.
//
// Narrowing (beyond what the game reaches: the game's messages carry no conversions of their own): the error is built
// with the message as its format, and a message's own conversions read the helper's frame. The cases' messages read the
// first three words (the buffer, its size, the format), the fifth (the error's vtable) and the eleventh; they never print
// the fourth (the va_list, a stack address that differs between the sides: skipped with %.0s) or read past the eleventh
// (the releasing original's exception registration, whose previous handler depends on the caller, and the texture
// original's twelfth, a word of the caller's frame; ours reproduce neither). For the same reason the releasing helper
// gets no 2048-character message: unterminated, it would be read on into the game data after its buffer as a format.
#include "command_parser.h" // first: it defines NOMINMAX before windows.h
#include "code_patch.h"
#include "gz/MaterialCommandThrowers.h"

#include <cstdio>
#include <iterator>
#include <vector>

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

struct Case {
    const char *fmt;
    uint32_t a, b;
};
const char kLong[] = "abcdefghijklmnopqrstuvwxyz0123456789";
const Case kCases[] = {
    {"plain", 0, 0},
    {"", 0, 0},
    {"%s", reinterpret_cast<uint32_t>("hello"), 0},
    {"%s %d", reinterpret_cast<uint32_t>("n"), 42},
    {"%s", reinterpret_cast<uint32_t>("100%%"), 0},
    {"%x:%u", 0xabc, 7},
    {"%s%s", reinterpret_cast<uint32_t>(kLong), reinterpret_cast<uint32_t>(kLong)},
    {"%s", reinterpret_cast<uint32_t>("v%.0s%.0s%.0s%.0s%x"), 0},
    {"%s", reinterpret_cast<uint32_t>("%x %x %x"), 0},
    {"%s", reinterpret_cast<uint32_t>("w%.0s%.0s%.0s%.0s%.0s%.0s%.0s%.0s%.0s%.0s%x"), 0}, // the eleventh word (0xf)
};

// Messages at the buffer's edge (2046, 2047 and 2048 characters: terminated with room, terminated exactly, unterminated).
char gEdge[3][0x810];
const Case kTextureOnly[] = {
    {"%s", reinterpret_cast<uint32_t>(gEdge[2]), 0},
};
const Case kEdges[] = {
    {"%s", reinterpret_cast<uint32_t>(gEdge[0]), 0},
    {"%s", reinterpret_cast<uint32_t>(gEdge[1]), 0},
};

void FillEdges()
{
    for (int k = 0; k < 3; ++k) {
        const int length = 0x7fe + k;
        for (int c = 0; c < length; ++c) gEdge[k][c] = static_cast<char>('a' + (c * 7 + k) % 26);
        gEdge[k][length] = 0;
    }
}

void FillBuffer(uint8_t *buffer)
{
    for (int b = 0; b < 0x800; ++b) buffer[b] = static_cast<uint8_t>(0x41 + b % 26);
}

// A counted reference: Release (slot 2) logged with the object's address.
void *gRefVTable[4];
uint32_t __fastcall RefRelease(void *self, void *)
{
    difftest::NotCounted bookkeeping;
    cptest::gLog.push_back({40, 2, reinterpret_cast<uint32_t>(self), {0, 0, 0, 0}});
    return 7;
}

} // namespace

DIFF_TEST(MaterialCommands_ThrowIfNullTexture, 0xace6b0)
{
    Allocators allocators;
    using Fn = void(__cdecl *)(uint32_t, const char *, ...);
    auto orig = ctx.Original<Fn>(0xace6b0);
    const uint32_t words[] = {0, 1, 0x100, 0xff000000, 0x12345600};
    uint8_t *buffer = ctx.image.At<uint8_t>(0x10f7bc8);
    // An unterminated message reads on into the next buffer (the releasing helper's): filled and terminated the same.
    uint8_t *next = ctx.image.At<uint8_t>(0x10f83c8);
    FillEdges();
    std::vector<Case> cases(std::begin(kCases), std::end(kCases));
    cases.insert(cases.end(), std::begin(kEdges), std::end(kEdges));
    cases.insert(cases.end(), std::begin(kTextureOnly), std::end(kTextureOnly));
    for (uint32_t word : words)
        for (const Case &c : cases) {
            FillBuffer(buffer);
            FillBuffer(next);
            next[0x20] = 0;
            char what[96];
            std::snprintf(what, sizeof(what), "ThrowIfNullTexture %x '%.40s'", word, c.fmt);
            cptest::Differential(
                ctx, what, {{buffer, 0x800}, {next, 0x800}}, [&] { return cptest::RunGuarded([&] { orig(word, c.fmt, c.a, c.b); }); },
                [&] { return cptest::RunGuarded([&] { reinterpret_cast<Fn>(&nGZSceneGraph::ThrowIfNullTexture)(word, c.fmt, c.a, c.b); }); });
        }
}

DIFF_TEST(MaterialCommands_ThrowIfNullReleasing, 0xace750)
{
    Allocators allocators;
    using Fn = void(__cdecl *)(void *, const char *, ...);
    auto orig = ctx.Original<Fn>(0xace750);
    for (auto &s : gRefVTable) s = nullptr;
    gRefVTable[2] = reinterpret_cast<void *>(&RefRelease);
    void *objects[2] = {gRefVTable, gRefVTable};
    void *const refs[] = {nullptr, &objects[0], &objects[1]};
    uint8_t *buffer = ctx.image.At<uint8_t>(0x10f83c8);
    FillEdges();
    std::vector<Case> cases(std::begin(kCases), std::end(kCases));
    cases.insert(cases.end(), std::begin(kEdges), std::end(kEdges));
    for (void *ref : refs)
        for (const Case &c : cases) {
            FillBuffer(buffer);
            char what[96];
            std::snprintf(what, sizeof(what), "ThrowIfNullReleasing %p '%s'", ref, c.fmt);
            cptest::Differential(
                ctx, what, {{buffer, 0x800}}, [&] { return cptest::RunGuarded([&] { orig(ref, c.fmt, c.a, c.b); }); },
                [&] { return cptest::RunGuarded([&] { reinterpret_cast<Fn>(&nGZSceneGraph::ThrowIfNullReleasing)(ref, c.fmt, c.a, c.b); }); });
        }
}
