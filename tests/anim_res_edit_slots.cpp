// Differential tests for cAnimResource's face slot bodies (lane 261120b, row AN-5b), each through the face's vtable copy
// at +0xcc: SetEventText (slot 1, 0xa10410), SetEventProperty (2, 0xa10290), SetKind (5, 0xa10300), SetFloat9C (11,
// 0xa10440), SetByteAD (27, 0xa10330), SetWord34 (30, 0xa103a0), SetFlags (31, 0xa102c0), NameText (33, 0xa105a0),
// EventProperty (35, 0xa0f4d0), ValidTargetCount (52, 0xa0f790), HasFlags (57, 0xa0f570). Fixture: anim_res_edit_fx.h.
#include "anim_res_edit_fx.h"

namespace {

using namespace erfx;

// One case of a slot: the object laid from `s` on each side, the slot's entry the side's body, `call` run (it returns
// the words to compare), then the object dumped.
// A logging copy of the image's cRZString vtable, put on the name and the event text for a call: slot 4 (FromChar) logs
// its text and does the image's work but answers a drawn word; slot 5 (ToChar) logs and answers gToCharText, not the
// buffer. So a body that works on a string's characters directly instead of through these slots shows. The image's
// vtable is put back before the dump (DumpString reads through it).
constexpr uint32_t kStringVTable = 0xd9b470;
void *gStrVt[24];
uint32_t gFromCharAnswer = 0;
char gToCharText[0x100];
uint32_t __fastcall LogFromChar(void *s, void *, const char *text)
{
    Ev(0x5704u), Ev(Rec(P(s)));
    if (text) LogText(text);
    else Ev(0xffffffffu);
    using Fn = uint32_t(__fastcall *)(void *, void *, const char *);
    reinterpret_cast<Fn>(GameAddress<void *>(kStringVTable)[4])(s, nullptr, text);
    return gFromCharAnswer;
}
const char *__fastcall LogToChar(void *s, void *)
{
    Ev(0x5705u), Ev(Rec(P(s)));
    return gToCharText;
}
void LogStrings(uint32_t fromChar, const std::string &toChar)
{
    void *const *const image = GameAddress<void *>(kStringVTable);
    for (unsigned i = 0; i < std::size(gStrVt); ++i) gStrVt[i] = image[i];
    gStrVt[4] = reinterpret_cast<void *>(&LogFromChar);
    gStrVt[5] = reinterpret_cast<void *>(&LogToChar);
    gFromCharAnswer = fromChar;
    std::memcpy(gToCharText, toChar.c_str(), toChar.size() + 1);
    PutP(gRes + 0x3c, gStrVt), PutP(gRes + 0x5c, gStrVt);
}
void UnlogStrings()
{
    for (uint32_t at : {0x3cu, 0x5cu})
        if (Word(gRes + at) == P(gStrVt)) PutP(gRes + at, GameAddress<void>(kStringVTable));
}

template <class Call> bool RunSlot(difftest::Context &ctx, const void *const (&fns)[2], unsigned slot, const State &s,
                                   unsigned layout, const char *what, uint32_t seed, Call &&call, int *ended = nullptr)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kEdCtor);
    Blob out[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        StartRes();
        std::mt19937 fill(layout);
        Lay(imageCtor, s, fill);
        FaceTable();
        gFaceVt[slot] = const_cast<void *>(fns[side]);
        Blob &b = out[side];
        // The call's own words, in room made before the allocators are armed (a push that grows a blob while they
        // are would hand it a registered block that EndSide frees).
        Blob got;
        got.reserve(64);
        const int how = Ended(b, [&] { call(got, side); });
        UnlogStrings();
        b.insert(b.end(), got.begin(), got.end());
        if (ended && !side) *ended = how;
        gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
        Dump(b);
        Events(b);
        EndSide(b);
    }
    return svcfx::Same(ctx, out[0], out[1], what, seed);
}

uint8_t *Face() { return gRes + kFace; }

} // namespace

// ---- slot 1: SetEventText ----
DIFF_TEST(AnimResource_SetEventText, 0xa10410)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa10410), Our(&EA::SetEventText)};
    arfx::Scope scope;
    static const char *const names[] = {"null text", "empty", "one byte", "15 bytes", "long", "short to long",
                                        "long to short", "allocation fails", "null text, empty string",
                                        "null text, string not empty"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const bool null = rng() % 4 == 0;
        const std::string text = DrawText(rng);
        const int failAt = rng() % 4 == 0 ? 1 : 0;
        const uint32_t fromChar = rng();
        const std::string toChar = DrawText(rng);
        int ended = 0;
        if (!RunSlot(ctx, fns, 1, s, rng(), "set event text", seed, [&](Blob &b, int) {
                std::memcpy(gText, text.c_str(), text.size() + 1);
                LogStrings(fromChar, toChar);
                gFailAt = failAt;
                // With text the image returns what FromChar left in eax (the stand-in's drawn answer): undefined, no
                // caller reads it, so only the null-text answer (the string) is compared.
                const auto answer = Slot(Face(), 1, null ? nullptr : gText);
                b.push_back(Rec(null ? answer : decltype(answer){}));
            }, &ended))
            return;
        if (ended == 2) paths.Hit(7);
        else if (null) paths.Hit(0), paths.Hit(s.events.empty() ? 8 : 9);
        else {
            paths.Hit(text.empty() ? 1 : text.size() == 1 ? 2 : text.size() == 15 ? 3 : text.size() > 15 ? 4 : 1);
            if (s.events.size() <= 15 && text.size() > 15) paths.Hit(5);
            if (s.events.size() > 15 && text.size() <= 15) paths.Hit(6);
        }
    }
    paths.Check(ctx, "set event text");
}

// ---- slot 2: SetEventProperty ----
DIFF_TEST(AnimResource_SetEventProperty, 0xa10290)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa10290), Our(&EA::SetEventProperty)};
    arfx::Scope scope;
    static const char *const names[] = {"value set", "value removed", "key present", "empty text", "allocation fails",
                                        "long text"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        State s = DrawState(rng);
        s.events = DrawList(rng, '\n');
        if (rng() % 6 == 0) s.events += "\nlongkeylongkey16=0123456789012345678901234567890123456789";
        std::string key = DrawKey(rng);
        if (rng() % 2) { // a key the text holds
            const size_t eq = s.events.find('=');
            if (eq != std::string::npos) {
                const size_t at = s.events.rfind('\n', eq);
                const size_t from = at == std::string::npos ? 0 : at + 1;
                key = s.events.substr(from, eq - from);
            }
        }
        const bool remove = rng() % 4 == 0;
        const std::string value = DrawValue(rng);
        const int failAt = rng() % 4 == 0 ? int(1 + rng() % 4) : 0;
        int ended = 0;
        if (!RunSlot(ctx, fns, 2, s, rng(), "set event property", seed, [&](Blob &, int) {
                std::memcpy(gText, key.c_str(), key.size() + 1);
                std::memcpy(gText + 0x40, value.c_str(), value.size() + 1);
                gFailAt = failAt;
                Slot(Face(), 2, gText, remove ? nullptr : gText + 0x40);
            }, &ended))
            return;
        if (ended == 2) paths.Hit(4);
        else paths.Hit(remove ? 1 : 0);
        if (s.events.find(key + "=") != std::string::npos) paths.Hit(2);
        if (s.events.empty()) paths.Hit(3);
        if (s.events.size() > 15) paths.Hit(5);
    }
    paths.Check(ctx, "set event property");
}

namespace {
// EventProperty's out string (a fake): its slot 17 (Copy) logs the source's text.
uint32_t PropertyOut(Fake *, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return 0;
}
} // namespace

// ---- slot 35: EventProperty ----
DIFF_TEST(AnimResource_EventProperty, 0xa0f4d0)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa0f4d0), Our(&EA::GetProperty)};
    arfx::Scope scope;
    static const char *const names[] = {"found", "not found", "empty text", "copy throws", "allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        State s = DrawState(rng);
        s.events = DrawList(rng, '\n');
        std::string key = DrawKey(rng);
        if (rng() % 2) {
            const size_t eq = s.events.find('=');
            if (eq != std::string::npos) {
                const size_t at = s.events.rfind('\n', eq);
                const size_t from = at == std::string::npos ? 0 : at + 1;
                key = s.events.substr(from, eq - from);
            }
        }
        const unsigned how = rng() % 6;
        const uint32_t throwAt = how == 0 ? 1 : 0;
        const int failAt = how == 1 || how == 2 ? int(1 + rng() % 2) : 0;
        // What the event text's slot 5 answers (not its buffer): another list, half the time holding the key.
        std::string toChar = DrawList(rng, '\n');
        if (rng() % 2) toChar = key + "=" + DrawValue(rng) + (toChar.empty() ? "" : "\n" + toChar);
        if (toChar.size() > 0xf0) toChar.resize(0xf0);
        int ended = 0;
        if (!RunSlot(ctx, fns, 35, s, rng(), "event property", seed, [&](Blob &, int) {
                std::memcpy(gText, key.c_str(), key.size() + 1);
                LogStrings(0, toChar);
                gFakes[11].Set(17, "p", 0, &PropertyOut);
                gThrowAt = throwAt;
                gFailAt = failAt;
                Slot(Face(), 35, gText, &gFakes[11]);
            }, &ended))
            return;
        const bool found = toChar.find(key + "=") != std::string::npos; // the text the body reads, through slot 5
        if (ended == 1) paths.Hit(3);
        else if (ended == 2) paths.Hit(4);
        else paths.Hit(found ? 0 : 1);
        if (s.events.empty()) paths.Hit(2);
    }
    paths.Check(ctx, "event property");
}

namespace {
// The one-word setters: slots 5 (+0x84), 27 (the byte +0xad), 30 (+0x34).
void RunWordSetter(difftest::Context &ctx, uint32_t rva, const void *ours, unsigned slot, const char *what)
{
    const void *const fns[2] = {ctx.Original<const void *>(rva), ours};
    arfx::Scope scope;
    static const char *const names[] = {"zero", "low byte only", "upper bytes", "same as before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const unsigned how = seed % 4;
        uint32_t value = how == 0 ? 0 : how == 1 ? 1 + rng() % 0xff : rng() | 0x100;
        if (how == 3) value = 0xdeadbeef; // compared against the object's word below
        if (!RunSlot(ctx, fns, slot, s, rng(), what, seed, [&](Blob &, int) {
                if (how == 3) value = slot == 27 ? gRes[0xad] : Word(gRes + (slot == 5 ? 0x84 : 0x34));
                Slot(Face(), slot, value);
            }))
            return;
        paths.Hit(how);
    }
    paths.Check(ctx, what);
}
} // namespace

DIFF_TEST(AnimResource_SetKind, 0xa10300)
{
    RunWordSetter(ctx, 0xa10300, Our(&EA::SetKind), 5, "set kind");
}
DIFF_TEST(AnimResource_SetByteAD, 0xa10330)
{
    RunWordSetter(ctx, 0xa10330, Our(&EA::SetHeaderFlagBit1), 27, "set byte ad");
}
DIFF_TEST(AnimResource_SetWord34, 0xa103a0)
{
    RunWordSetter(ctx, 0xa103a0, Our(&EA::SetPreviousLink), 30, "set word 34");
}

// ---- slot 11: SetFloat9C, the float's bits under every x87 precision and rounding mode ----
DIFF_TEST(AnimResource_SetFloat9C, 0xa10440)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa10440), Our(&EA::SetTurnAngle)};
    arfx::Scope scope;
    static const char *const names[] = {"signalling NaN", "denormal", "other", "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        for (uint32_t seed = 0; seed < 160; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const bool otherSse = rng() % 2;
            difftest::X87Precision precision(mode.pc);
            Rounding rounding(mode.rc, otherSse ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
            const State s = DrawState(rng);
            uint32_t bits = blfx::EdgeBits(rng);
            if (seed % 5 == 0) bits = 0x7f800001u | (rng() & 0x803ffffeu); // a signalling NaN
            if (seed % 5 == 1) bits = (rng() & 0x807fffffu) | 1;           // a denormal
            if (!RunSlot(ctx, fns, 11, s, rng(), "set float 9c", seed, [&](Blob &, int) { Slot(Face(), 11, bits); }))
                return;
            const bool snan = (bits & 0x7fc00000u) == 0x7f800000u && (bits & 0x3fffff);
            paths.Hit(snan ? 0 : (bits & 0x7f800000u) == 0 && (bits & 0x7fffff) ? 1 : 2);
            if (otherSse) paths.Hit(3);
        }
    }
    paths.Check(ctx, "set float 9c");
}

// ---- slot 31: SetFlags ----
DIFF_TEST(AnimResource_SetFlags, 0xa102c0)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa102c0), Our(&EA::SetFlagBits)};
    arfx::Scope scope;
    static const char *const names[] = {"off", "on, first", "on, second", "upper bytes only", "flags set before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        uint32_t on = rng() % 3 == 0 ? rng() & 0xffffff00u : rng() % 2 ? 1 + rng() % 0xff : rng();
        if (seed % 8 == 0) on = 0;
        const uint32_t second = rng() % 3 == 0 ? rng() & 0xffffff00u : rng() % 2 ? rng() % 2 : rng();
        bool before = false;
        if (!RunSlot(ctx, fns, 31, s, rng(), "set flags", seed, [&](Blob &, int) {
                before = Word(gRes + 0x2c) & 3;
                Slot(Face(), 31, on, second);
            }))
            return;
        if (!(on & 0xff)) paths.Hit(on ? 3 : 0);
        else paths.Hit(second & 0xff ? 2 : 1);
        if (before) paths.Hit(4);
    }
    paths.Check(ctx, "set flags");
}

// ---- slot 57: HasFlags (al) ----
DIFF_TEST(AnimResource_HasFlags, 0xa0f570)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa0f570), Our(&EA::HasFlagBits0To1)};
    arfx::Scope scope;
    static const char *const names[] = {"none", "bit 0", "bit 1", "both", "other bits"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const uint32_t flags = (rng() % 2 ? rng() & ~3u : 0) | seed % 4;
        if (!RunSlot(ctx, fns, 57, s, rng(), "has flags", seed, [&](Blob &b, int) {
                Put(gRes + 0x2c, flags);
                b.push_back(Slot(Face(), 57) & 0xff);
            }))
            return;
        paths.Hit(flags & 3);
        if (flags & ~3u) paths.Hit(4);
    }
    paths.Check(ctx, "has flags");
}

// ---- slot 33: NameText ----
DIFF_TEST(AnimResource_NameText, 0xa105a0)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa105a0), Our(&EA::NameText)};
    arfx::Scope scope;
    static const char *const names[] = {"empty", "short", "long"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        const std::string toChar = DrawText(rng); // what the name's slot 5 answers (not its buffer)
        if (!RunSlot(ctx, fns, 33, s, rng(), "name text", seed, [&](Blob &b, int) {
                LogStrings(0, toChar);
                const char *const r = Slot<const char *>(Face(), 33);
                b.push_back(Rec(P(r)));
                LogText(r);
            }))
            return;
        paths.Hit(s.name.empty() ? 0 : s.name.size() <= 15 ? 1 : 2);
    }
    paths.Check(ctx, "name text");
}

// ---- slot 52: ValidTargetCount (the count through slot 51 once, signed; each target through slot 20) ----
DIFF_TEST(AnimResource_ValidTargetCount, 0xa0f790)
{
    const void *const fns[2] = {ctx.Original<const void *>(0xa0f790), Our(&EA::CountValidTargets)};
    arfx::Scope scope;
    static const char *const names[] = {"none", "some valid", "count 2^31 and up", "answers with upper bytes",
                                        "throws", "count changes"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const State s = DrawState(rng);
        uint32_t counts[64];
        for (uint32_t &c : counts) c = rng() % 4 ? rng() % 9 : rng() % 2 ? 0x80000000u + rng() % 4 : rng() | 0x80000000u;
        uint32_t answers[64];
        bool upper = false;
        for (uint32_t &a : answers) {
            a = rng() % 4 == 0 ? rng() & 0xffffff00u : rng() % 2;
            upper |= a > 1;
        }
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 10 : 0;
        int ended = 0;
        if (!RunSlot(ctx, fns, 52, s, rng(), "valid target count", seed, [&](Blob &b, int) {
                StandInTargets();
                std::memcpy(gCounts, counts, sizeof(counts));
                std::memcpy(gTargetAnswers, answers, sizeof(answers));
                gThrowAt = throwAt;
                b.push_back(Slot(Face(), 52));
                b.push_back(gCountCalls);
            }, &ended))
            return;
        const int32_t count = int32_t(counts[0]);
        if (ended) paths.Hit(4);
        else if (count < 0) paths.Hit(2);
        else if (count == 0) paths.Hit(0);
        else {
            paths.Hit(1);
            if (upper) paths.Hit(3);
            if (counts[1] != counts[0]) paths.Hit(5);
        }
    }
    paths.Check(ctx, "valid target count");
}
