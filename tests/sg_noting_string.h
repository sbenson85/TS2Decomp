#pragma once
// Noting strings (lane 261113i, shared since lane 261115a): a copy of the game's string vtable whose reads and writes
// note themselves (the text after a write) before or after forwarding to the game's bodies, so the order of calls on a
// string both sides really use shows in the log. Used by tests/sg_season_manager.cpp and
// tests/sg_material_name_parts.cpp. SetUpStrings(ctx) once per test, before the first NotingString.
#include "drawfx_core.h"

#include "rz/cRZString.h"

#include <cstdint>
#include <cstring>
#include <utility>

namespace notingstr {

inline void *gGameString[34];
inline void *gNotingString[34];
template <unsigned S, class Fn> Fn GameSlot() { return reinterpret_cast<Fn>(gGameString[S]); }
inline void NoteString(const char *what, const void *self, uint32_t a = 0, uint32_t b = 0)
{
    difftest::NotCounted bookkeeping;
    drawfx::Call c;
    c.note = what;
    c.words = {a, b};
    c.text = static_cast<const cRZString *>(self)->mString;
    drawfx::gLog.push_back(std::move(c));
}
inline const char *__fastcall S5(void *self, void *)
{
    NoteString("string s5 ToChar", self);
    return GameSlot<5, const char *(__thiscall *)(void *)>()(self);
}
inline const char *__fastcall S6(void *self, void *)
{
    NoteString("string s6 Data", self);
    return GameSlot<6, const char *(__thiscall *)(void *)>()(self);
}
inline uint32_t __fastcall S7(void *self, void *)
{
    NoteString("string s7 Strlen", self);
    return GameSlot<7, uint32_t(__thiscall *)(void *)>()(self);
}
inline bool __fastcall S8(void *self, void *)
{
    NoteString("string s8 IsEmpty", self);
    return GameSlot<8, bool(__thiscall *)(void *)>()(self);
}
inline void *__fastcall S16(void *self, void *, const void *other)
{
    void *const r = GameSlot<16, void *(__thiscall *)(void *, const void *)>()(self, other);
    NoteString("string s16 assigned", self);
    return r;
}
inline void *__fastcall S19(void *self, void *, const void *other)
{
    void *const r = GameSlot<19, void *(__thiscall *)(void *, const void *)>()(self, other);
    NoteString("string s19 appended", self);
    return r;
}
inline void *__fastcall S22(void *self, void *, uint32_t at, const void *other)
{
    void *const r = GameSlot<22, void *(__thiscall *)(void *, uint32_t, const void *)>()(self, at, other);
    NoteString("string s22 inserted", self, at);
    return r;
}
inline void *__fastcall S26(void *self, void *, uint32_t at, uint32_t count)
{
    void *const r = GameSlot<26, void *(__thiscall *)(void *, uint32_t, uint32_t)>()(self, at, count);
    NoteString("string s26 erased", self, at, count);
    return r;
}
// Find(text, pos, case): noted before (the text searched for is the note's second word's string: logged as its pointer
// is not comparable, so only the position and the flag's byte).
inline int32_t __fastcall S28(void *self, void *, const char *text, uint32_t pos, uint32_t caseSensitive)
{
    NoteString("string s28 find", self, pos, caseSensitive & 0xff);
    return GameSlot<28, int32_t(__thiscall *)(void *, const char *, uint32_t, uint32_t)>()(self, text, pos,
                                                                                          caseSensitive);
}
inline void SetUpStrings(const difftest::Context &ctx)
{
    std::memcpy(gGameString, ctx.image.At(cRZString::kVTable), sizeof(gGameString));
    std::memcpy(gNotingString, gGameString, sizeof(gNotingString));
    gNotingString[5] = reinterpret_cast<void *>(&S5);
    gNotingString[6] = reinterpret_cast<void *>(&S6);
    gNotingString[7] = reinterpret_cast<void *>(&S7);
    gNotingString[8] = reinterpret_cast<void *>(&S8);
    gNotingString[16] = reinterpret_cast<void *>(&S16);
    gNotingString[19] = reinterpret_cast<void *>(&S19);
    gNotingString[22] = reinterpret_cast<void *>(&S22);
    gNotingString[26] = reinterpret_cast<void *>(&S26);
    gNotingString[28] = reinterpret_cast<void *>(&S28);
}
// A cRZString on the noting vtable; the game's back for its destruction (the union keeps the implicit destructor away).
struct NotingString {
    union {
        cRZString s;
    };
    explicit NotingString(const char *text)
    {
        s.Construct(text);
        s.mVTable = gNotingString;
    }
    ~NotingString()
    {
        s.mVTable = gGameString;
        s.Destruct();
    }
    NotingString(const NotingString &) = delete;
    NotingString &operator=(const NotingString &) = delete;
    cIGZString *I() { return s.AsInterface(); }
};

} // namespace notingstr
