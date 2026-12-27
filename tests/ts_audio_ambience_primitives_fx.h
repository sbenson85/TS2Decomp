#pragma once
// What the tests of the ambience's primitives share (tests/ts_audio_ambience_primitives_partition.cpp and _global.cpp): a
// table row per class, and the life every primitive has whatever it answers.
#include "code_patch.h"
#include "difftest.h"
#include "ts_audio_ambience_fixture.h"
#include "vt_pairs.h"

#include "audio/cITSAudioAmbiencePrimitive.h"

#include <cstring>

namespace primfx {

using svcfx::Blob;

struct Kind {
    const char *name;
    uint32_t vtable, create, answer, destroy, classId; // `answer`: slot 7, GetValue or Test; `destroy`: slot 8
    size_t size;
    cIGZUnknown *(__cdecl *ours)();
};
template <class T> constexpr Kind KindOf(const char *name, uint32_t create, uint32_t answer, uint32_t destroy)
{
    return {name, T::kVTable, create, answer, destroy, T::kClassId, sizeof(T), &T::Create};
}

template <class T> const void *TableOf()
{
    const T sample;
    const void *table;
    std::memcpy(&table, &sample, sizeof(table));
    return table;
}
#define PRIMITIVE_PAIR(T) {#T, T::kVTable, &primfx::TableOf<T>}

inline vtpair::Side SideOf(bool ours) { return ours ? vtpair::Side::Ours : vtpair::Side::Original; }

// A new primitive from its factory, which hands it out without a reference.
template <class Interface> Interface *Make(difftest::Context &ctx, const Kind &kind, bool ours)
{
    return static_cast<Interface *>(ours ? kind.ours() : ctx.Original<cIGZUnknown *(__cdecl *)()>(kind.create)());
}

// Slot 8, called as the last Release does (flags 1) or for an object whose memory stays (0).
inline bool Destroy(void *object, uint32_t flags)
{
    const auto destroy = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(shape::VTableAt(object, 0)[8]);
    return destroy(object, flags) == object;
}

// The factory's object word by word, every slot all primitives answer alike, and both ways it is destroyed.
template <class Interface> Blob Life(difftest::Context &ctx, const Kind &kind, bool ours, uint32_t baseTable)
{
    Blob b;
    const void *const *const table = static_cast<const void *const *>(ctx.image.At(kind.vtable));
    if (table[7] != ctx.image.At(kind.answer) || table[8] != ctx.image.At(kind.destroy)) ctx.Fail("%s: other slots", kind.name);
    shape::DeleteRecorder deletes;
    const auto fields = [&](const void *object) {
        b.push_back(vtpair::IsTableOf(shape::Word(object, 0), SideOf(ours), kind.vtable));
        for (uint32_t offset = 4; offset < kind.size; offset += 4) b.push_back(shape::Word(object, offset));
    };
    const auto deleted = [&](const void *object) {
        deletes.End();
        b.push_back(uint32_t(deletes.Count()));
        b.push_back(deletes.Is(0, object, uint32_t(kind.size)));
        deletes.Release();
    };

    Interface *object = Make<Interface>(ctx, kind, ours);
    fields(object);
    for (int i = 0; i < 3; ++i) b.push_back(object->AddRef());
    for (const uint32_t iid : {1u, cITSAudioAmbiencePrimitive::kIID, cITSAudioAmbienceGlobalPrimitive::kIID,
                               cITSAudioAmbiencePartitionPrimitive::kIID, 0u, 2u, kind.classId}) {
        void *out = reinterpret_cast<void *>(0x5e5e5e5eu);
        b.push_back(object->QueryInterface(iid, &out));
        b.push_back(out == object ? 1 : svcfx::P(out));
        fields(object);
    }
    b.push_back(object->GetId());
    if (kind.size == 0xc) b.push_back(object->Init()); // the outdoors one's own Init has its own test
    b.push_back(object->Shutdown());
    object->Update(7);
    fields(object);

    deletes.Begin();
    while (const uint32_t references = object->Release()) b.push_back(references);
    deleted(object);

    object = Make<Interface>(ctx, kind, ours);
    deletes.Begin();
    b.push_back(Destroy(object, 0));
    deletes.End();
    b.push_back(uint32_t(deletes.Count()));
    b.push_back(vtpair::IsTableOf(shape::Word(object, 0), SideOf(ours), baseTable));
    b.push_back(shape::Word(object, 8));
    ::operator delete(static_cast<void *>(object));
    return b;
}

// The abstract bases' own deleting destructor, which only their tables name: on a block with that table.
inline void DestroyBase(difftest::Context &ctx, uint32_t gameTable, const void *ourTable)
{
    ambfx::Heap heap;
    for (const uint32_t flags : {0u, 1u}) {
        Blob results[2];
        for (const bool ours : {false, true}) {
            auto *const object = static_cast<uint32_t *>(::operator new(0xc));
            object[0] = svcfx::P(ours ? ourTable : ctx.image.At(gameTable));
            object[1] = 5;
            object[2] = 0x1234;
            Blob &b = results[ours];
            shape::DeleteRecorder deletes;
            deletes.Begin();
            b.push_back(Destroy(object, flags));
            deletes.End();
            b.push_back(uint32_t(deletes.Count()));
            b.push_back(deletes.Is(0, object, 0xc));
            b.push_back(vtpair::IsTableOf(object[0], SideOf(ours), gameTable));
            b.insert(b.end(), {object[1], object[2]});
            if (deletes.Count()) deletes.Release();
            else ::operator delete(object);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "flags", flags)) return;
    }
}

} // namespace primfx
