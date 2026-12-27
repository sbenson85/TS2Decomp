#pragma once
// An ordered recording writer (cIGZPersistWriter) for the persistence difftests (lane 261120b, row AN-5b; reusable by
// AN-5e for cAnimResourceConst's Write). It is an evfx::Fake whose writer slots log, in call order, the slot and every
// argument's bytes: words as they are (a float argument as its bits), pointers as records (tests/norm_words.h), a
// cIGZString's text (through its own slots 7 and 5), a type record's three words and its name's text and count, an
// array's elements. Every call counts toward evfx::gThrowAt (the writer may throw at any call) and runs evfx::gMutate
// after it is logged. Each slot answers its own word (`answers`), so a body that returns or tests an answer shows it.
//   Slots (vtable offsets / 4): 4 SetUint8, 6 SetByte, 8 SetUint16, 9 SetSint32, 10 SetUint32, 11 SetFloat32,
//   15 SetVoid (data, size), 17 SetUint16Array, 20 SetFloat32Array (data, count), 23 WriteRZCharStr (text),
//   24 WriteGZStr (cIGZString), 26 WriteObjectRef, 27 WriteFlaggedObject (object), 28 WriteTypeInfo (record).
//   Any other slot aborts (evfx's unexpected-call stand-in).
#include "anim_events_fixture.h"

namespace wrfx {

using namespace evfx;

enum : uint32_t { evString = 0x5710, evRecord = 0x5711, evBytes = 0x5712, evArray = 0x5713 };
enum : unsigned {
    kSetUint8 = 4, kSetByte = 6, kSetUint16 = 8, kSetSint32 = 9, kSetUint32 = 10, kSetFloat32 = 11, kSetVoid = 15,
    kSetUint16Array = 17, kSetFloat32Array = 20, kWriteRZCharStr = 23, kWriteGZStr = 24, kWriteObjectRef = 26,
    kWriteFlaggedObject = 27, kWriteTypeInfo = 28
};

// A data block's bytes, packed (its length first).
inline void LogBytes(const void *data, uint32_t n)
{
    Ev(evBytes), Ev(n);
    if (!data) return Ev(0xffffffffu);
    const uint8_t *const p = static_cast<const uint8_t *>(data);
    for (uint32_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, p + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}

// WriteGZStr: the string's text (a null string logged as such).
inline uint32_t WriteString(Fake *self, unsigned slot, const uint32_t *a)
{
    Ev(evString);
    if (a[0]) LogString(Ptr(a[0]));
    else Ev(0xffffffffu);
    return self->ret[slot];
}
// WriteTypeInfo: the record's name (a record and its text and count), its type id and version.
inline uint32_t WriteRecord(Fake *self, unsigned slot, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t name = Word(record);
    Ev(evRecord), Ev(Rec(name)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (name) LogString(Ptr(name)), Ev(Word(static_cast<const uint8_t *>(Ptr(name)) + 0x1c));
    return self->ret[slot];
}
inline uint32_t WriteVoid(Fake *self, unsigned slot, const uint32_t *a)
{
    LogBytes(Ptr(a[0]), a[1] < 0x10000 ? a[1] : 0);
    return self->ret[slot];
}
inline uint32_t WriteArray(Fake *self, unsigned slot, const uint32_t *a)
{
    const uint32_t width = slot == kSetUint16Array ? 2 : 4;
    Ev(evArray);
    LogBytes(Ptr(a[0]), a[1] < 0x4000 ? a[1] * width : 0);
    return self->ret[slot];
}

// Makes `w` the writer: every slot above logged as described, each answering answers[slot] (0 when not given).
inline void SetWriter(Fake &w, const uint32_t (&answers)[32] = {})
{
    w.Set(kSetUint8, "d", answers[kSetUint8]);
    w.Set(kSetByte, "d", answers[kSetByte]);
    w.Set(kSetUint16, "d", answers[kSetUint16]);
    w.Set(kSetSint32, "d", answers[kSetSint32]);
    w.Set(kSetUint32, "d", answers[kSetUint32]);
    w.Set(kSetFloat32, "d", answers[kSetFloat32]); // the float's bits
    w.Set(kSetVoid, "pd", answers[kSetVoid], &WriteVoid);
    w.Set(kSetUint16Array, "pd", answers[kSetUint16Array], &WriteArray);
    w.Set(kSetFloat32Array, "pd", answers[kSetFloat32Array], &WriteArray);
    w.Set(kWriteRZCharStr, "t", answers[kWriteRZCharStr]);
    w.Set(kWriteGZStr, "p", answers[kWriteGZStr], &WriteString);
    w.Set(kWriteObjectRef, "p", answers[kWriteObjectRef]);
    w.Set(kWriteFlaggedObject, "p", answers[kWriteFlaggedObject]);
    w.Set(kWriteTypeInfo, "p", answers[kWriteTypeInfo], &WriteRecord);
}

// Drawn answers: small words, bools with upper bytes set, and anything.
inline void DrawAnswers(std::mt19937 &rng, uint32_t (&answers)[32])
{
    for (uint32_t &a : answers) a = rng() % 3 == 0 ? rng() : rng() % 3 == 0 ? (rng() & 0xffffff00u) : rng() % 4;
}

} // namespace wrfx
