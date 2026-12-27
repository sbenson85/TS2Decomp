#pragma once
// Two-sided COM objects: the same class built by the game's creator (side 0) and by ours (side 1), every slot called
// through the object's own vtables. For the differential tests of small standalone-shape classes (lane 261217h).
//
// Vtable words are compared through the vtable pairs (tests/vt_pairs.cpp): a face's word must be that class's table on
// the side that built the object. Everything else is compared as it is.
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"

#include "game/game.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace sided {

using Blob = std::vector<uint32_t>;

template <class Fn> Fn Game(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }
inline vtpair::Side SideOf(int side) { return side == 0 ? vtpair::Side::Original : vtpair::Side::Ours; }
inline uint8_t *At(void *object, uint32_t offset) { return static_cast<uint8_t *>(object) + offset; }

// Slot `slot` of the vtable at `face`, called as the game's code calls it.
template <class R, class... A> R CallSlot(const void *face, int slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

struct Face {
    uint32_t offset;
    uint32_t gameRva; // the game's vtable there
};

// The vtable word of a face as a code: the side's own table of that class, or the word itself.
inline void TableWord(Blob &b, int side, const void *object, Face face)
{
    const uint32_t word = vtpair::WordAt(object, face.offset);
    b.push_back(vtpair::IsTableOf(word, SideOf(side), face.gameRva) ? 0xface0000u | face.offset : word);
}

// Where an out-parameter points: untouched, null, into the object (its offset), or elsewhere.
constexpr uint32_t kUntouched = 0x5151;
inline uint32_t Where(const void *p, const void *object, uint32_t size)
{
    const auto value = uint32_t(reinterpret_cast<uintptr_t>(p)), base = uint32_t(reinterpret_cast<uintptr_t>(object));
    if (p == nullptr) return 0;
    if (value == kUntouched) return kUntouched;
    return value - base < size ? 0x100 + (value - base) : 0xffff;
}

inline void FreedSizes(Blob &b, const difftest::FreeRecorder &rec)
{
    size_t sizes[64];
    const size_t n = rec.SortedSizes(sizes, 64);
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

struct Spec {
    uint32_t size;                 // of the object
    uint32_t countAt;              // the reference count's offset
    std::vector<Face> faces;       // [0] is the primary one
    Face base;                     // the table the destructor leaves at +0 (the base class's); gameRva 0: not compared
    int deletingSlot;              // of the primary vtable, or of the face at deletingAt
    std::vector<uint32_t> ids;     // interface ids to ask for
    void *(*build)(int side);      // a new object, contents and all; the same on both sides
    uint32_t deletingAt = 0;       // the offset of the face that has the deleting destructor (one of `faces`)
};

// QueryInterface, AddRef and Release through every face, and the deleting destructor with flags 0 and 1. Compared:
// results, out-parameters, the count, the vtable words and the sizes of the blocks freed.
inline void UnknownSlots(difftest::Context &ctx, const Spec &spec)
{
    uint32_t deletingRva = 0;
    for (const Face &face : spec.faces)
        if (face.offset == spec.deletingAt) deletingRva = face.gameRva;
    auto run = [&](const char *what, uint32_t at, uint32_t arg, uint32_t count, auto &&call) {
        Blob runs[2];
        for (int side = 0; side < 2; ++side) {
            Blob &b = runs[side];
            void *const object = spec.build(side);
            for (const Face &face : spec.faces) TableWord(b, side, object, face);
            std::memcpy(At(object, spec.countAt), &count, 4);
            difftest::FreeRecorder rec;
            call(b, object);
            rec.Stop();
            FreedSizes(b, rec);
            const bool freed = rec.Freed(object);
            b.push_back(freed);
            if (freed) continue;
            b.push_back(vtpair::WordAt(object, spec.countAt));
            const bool destroyed = !vtpair::IsTableOf(vtpair::WordAt(object, spec.deletingAt), SideOf(side), deletingRva);
            b.push_back(destroyed);
            if (!destroyed) {
                CallSlot<void *>(At(object, spec.deletingAt), spec.deletingSlot, 1u);
            } else {
                if (spec.base.gameRva != 0) TableWord(b, side, object, spec.base);
                ::operator delete(object);
            }
        }
        ++ctx.cases;
        if (runs[0] != runs[1]) ctx.Fail("%s: face +%x, argument %08x, count %08x differs", what, at, arg, count);
    };

    for (const Face &face : spec.faces) {
        const uint32_t at = face.offset;
        for (uint32_t id : spec.ids)
            run("QueryInterface", at, id, 3, [&](Blob &b, void *object) {
                auto *out = reinterpret_cast<void *>(uintptr_t(kUntouched));
                b.push_back(CallSlot<uint8_t>(At(object, at), 0, id, &out));
                b.push_back(Where(out, object, spec.size));
            });
        for (uint32_t count : {0u, 1u, 2u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
            run("AddRef", at, 0, count, [&](Blob &b, void *object) { b.push_back(CallSlot<uint32_t>(At(object, at), 1)); });
            run("Release", at, 0, count, [&](Blob &b, void *object) { b.push_back(CallSlot<uint32_t>(At(object, at), 2)); });
        }
    }
    for (uint32_t flags : {0u, 1u, 2u, 3u})
        run("deleting destructor", 0, flags, 5, [&](Blob &b, void *object) {
            // (Through a face past the start the thunk's result is the whole object, as the compiler makes it.)
            b.push_back(CallSlot<void *>(At(object, spec.deletingAt), spec.deletingSlot, flags) == object);
        });
}

} // namespace sided
