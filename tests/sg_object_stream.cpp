// Differential tests of cObject's stream helpers (lane 261126t, src/sg/cObjectStream.cpp): original vs ours, each
// called directly. The game's operator new / delete (0x824632 / 0x824624) are patched to ours on both sides, so the
// strings either side builds are freed alike.
//
//   SG_RZStringFromStd   0x2574c0   nTSSG::cObjectStreamAdapters::ConstructRZStringFromStd: a cRZString built on a block of marker words from
//       a drawn std::string (empty, short, exactly 15 and 16 characters, long, past 0x1000 so the aligned allocation
//       is taken; embedded NULs). Noted: eax, the vtable word, the refcount, the string's size, capacity and bytes
//       (the text pointer itself is heap and not compared), the source unchanged.
//   SG_SplitCutoutName   0x25d390   nTSSG::SplitCutoutName: a drawn text (no "-cutout-", one, two, at the start or
//       the end, a near miss "-cutout", short and long parts) split into two real cRZStrings with drawn contents
//       whose vtable is a copy of the game's with slots 4 (FromChar) and 7 (Strlen) logging before they run the game's
//       own. Noted: the answer (low byte), both strings' size, capacity and text, and the slot calls in order.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "game/game.h"
#include "sg/cObjectStream.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

constexpr uint32_t kMarker = 0xcdcdcdcdu;

std::string DrawText(std::mt19937 &rng)
{
    static constexpr unsigned kLengths[] = {0, 1, 5, 14, 15, 16, 17, 22, 23, 40, 0xfff, 0x1000, 0x1234};
    const unsigned length = rng() % 4 ? kLengths[rng() % std::size(kLengths)] : rng() % 64;
    std::string s;
    for (unsigned i = 0; i < length; ++i) s.push_back(rng() % 50 ? char('a' + rng() % 26) : '\0');
    return s;
}

void NoteString(const char *what, const std::string &s)
{
    drawfx::Note(what, {uint32_t(s.size()), uint32_t(s.capacity())});
    // The bytes in words, so embedded NULs and the terminator are compared too.
    std::vector<uint32_t> words;
    for (size_t i = 0; i <= s.size(); i += 4) {
        uint32_t w = 0;
        for (size_t k = 0; k < 4 && i + k <= s.size(); ++k) w |= uint32_t(uint8_t(s.c_str()[i + k])) << (8 * k);
        words.push_back(w);
    }
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = what;
    c.words = std::move(words);
    drawfx::gLog.push_back(std::move(c));
}

// The logging copy of the game's cRZString vtable (34 slots).
std::array<const void *, 34> gTable;
using FromCharFn = void(__thiscall *)(void *, const char *);
using StrlenFn = uint32_t(__thiscall *)(const void *);
void __fastcall LoggedFromChar(void *self, void *, const char *text)
{
    drawfx::Note("slot 4", drawfx::Norm(drawfx::P(self)));
    sgfx::NoteText("slot 4 text", text);
    reinterpret_cast<FromCharFn>(GameAddress<const void *>(cRZString::kVTable)[4])(self, text);
}
uint32_t __fastcall LoggedStrlen(const void *self, void *)
{
    const uint32_t n = reinterpret_cast<StrlenFn>(GameAddress<const void *>(cRZString::kVTable)[7])(self);
    drawfx::Note("slot 7", {drawfx::Norm(drawfx::P(self)), n});
    return n;
}

cRZString gHead, gRest;
uint32_t gFromStd[10];

void BuildFromStd(uint32_t, drawfx::Cells &)
{
    std::fill(std::begin(gFromStd), std::end(gFromStd), kMarker);
    drawfx::AddRange(gFromStd, sizeof gFromStd, 0x78000000);
}

void BuildSplit(uint32_t, drawfx::Cells &)
{
    const void *const *game = GameAddress<const void *>(cRZString::kVTable);
    for (size_t i = 0; i < gTable.size(); ++i) gTable[i] = game[i];
    gTable[4] = reinterpret_cast<const void *>(&LoggedFromChar);
    gTable[7] = reinterpret_cast<const void *>(&LoggedStrlen);
    drawfx::AddRange(&gHead, sizeof gHead, 0x78000000);
    drawfx::AddRange(&gRest, sizeof gRest, 0x79000000);
}

std::string DrawCutoutText(std::mt19937 &rng)
{
    static constexpr const char *kPieces[] = {"-cutout-", "-cutout-", "-cutout", "cutout-", "-", "body", "hair",
                                              "a",        "",         "x-cutout-y"};
    std::string s;
    const unsigned parts = rng() % 5;
    for (unsigned i = 0; i < parts; ++i) {
        if (rng() % 3) s += kPieces[rng() % std::size(kPieces)];
        else s += DrawText(rng).c_str();
    }
    return s;
}

} // namespace

DIFF_TEST(SG_RZStringFromStd, 0x2574c0)
{
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    using Fn = cRZString *(__thiscall *)(cRZString *, const std::string *);
    const Fn original = ctx.Original<Fn>(0x2574c0);
    sgfx::CheckSides(ctx, "rz string from std", 600, &BuildFromStd, [&](bool isOriginal, std::mt19937 &rng) {
        for (unsigned call = 0; call < 2; ++call) {
            std::fill(std::begin(gFromStd), std::end(gFromStd), kMarker);
            const std::string text = DrawText(rng);
            auto *const out = reinterpret_cast<cRZString *>(gFromStd + 1);
            cRZString *const r =
                isOriginal ? original(out, &text) : nTSSG::cObjectStreamAdapters::ConstructRZStringFromStd(out, nullptr, &text);
            drawfx::Note("eax", drawfx::Norm(drawfx::P(r)));
            drawfx::Note("vtable, refcount, edges", {drawfx::Norm(gFromStd[1]), gFromStd[8], gFromStd[0], gFromStd[9]});
            NoteString("string", out->mString);
            NoteString("source", text);
            out->mString.~basic_string();
        }
    });
}

DIFF_TEST(SG_SplitCutoutName, 0x25d390)
{
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    using Fn = bool(__cdecl *)(const char *, cRZString *, cRZString *);
    const Fn original = ctx.Original<Fn>(0x25d390);
    sgfx::CheckSides(ctx, "split cutout name", 1500, &BuildSplit, [&](bool isOriginal, std::mt19937 &rng) {
        const std::string text = DrawCutoutText(rng);
        const std::string head = DrawText(rng), rest = DrawText(rng);
        gHead.Construct(head.c_str());
        gRest.Construct(rest.c_str());
        gHead.mVTable = gTable.data();
        gRest.mVTable = gTable.data();
        const bool r = isOriginal ? original(text.c_str(), &gHead, &gRest)
                                  : nTSSG::SplitCutoutName(text.c_str(), &gHead, &gRest);
        drawfx::Note("answer", uint32_t(uint8_t(r)));
        NoteString("head", gHead.mString);
        NoteString("rest", gRest.mString);
        drawfx::Note("refcounts", {gHead.mRefCount, gRest.mRefCount});
        gHead.mString.~basic_string();
        gRest.mString.~basic_string();
    });
}
