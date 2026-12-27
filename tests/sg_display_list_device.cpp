// Differential test of nGZSceneGraph::cDisplayList's device event (src/sg/cDisplayList.cpp): slot 3 OnEvent (0xaa0f80)
// and DeviceChanged (0xaa0eb0) behind it.
//
// The world is the display list tests' (tests/sg_display_list_world.h): one object buffer both sides run on in turn, the
// game's vtable on the original's side and ours on ours, the four dynamic arrays and the device as svcfx fakes (the
// buffers' RecreateBuffers 0xaa11f0 is covered by its own test; here it runs as the event's first step). The new screen
// rectangle is each side's own cDynamicGeometryRect (the game's constructor 0xa43ec0 against ours), built on a vertex
// formats manager fake in cell 0x10caa24 whose EndFormat hands out one format fake (stride and offsets drawn).
//
// Cases: the device event (0xca7ccbbc) with a new-device event (word 1 == 1) or another kind (0, 2, random); the
// connection manager's 0x5b51e806, which the base slot answers (the event manager is a fake in its cell 0x10f6628 whose
// HasConnectionsFrom answers 0 or 1, the reference word's active bit drawn either way); other event types; the old
// rectangle a fake or none; the device absent, ready or not; the arrays' Create answers drawn. Compared: the object's words (the rectangle pointer as which one: none, the old fake, a new
// rectangle), a new rectangle's bytes (but its vtable and the two words its constructor leaves), every fake call in order
// with the fakes' reference counts.
#include "sg_display_list_world.h"

#include "sg/cDynamicGeometryRect.h"

namespace {

constexpr unsigned kOldRect = 10, kFormats = 11, kFormat = 12, kManager = 13;
constexpr uint32_t kRectSize = 0xb0;
constexpr uint32_t kConnectionChanged = 0x5b51e806;

uint32_t EndFormat(svcfx::Obj *, uint32_t *args)
{
    *reinterpret_cast<void **>(static_cast<uintptr_t>(args[0])) = &svcfx::F(kFormat);
    svcfx::F(kFormat).refs++;
    return 1;
}

// A new rectangle's words: the vtable (the game's or ours, by side), +0x3c and the short at +0x6a (the high half of the
// word at +0x68), which the constructor does not write (tests/sg_dynamic_geometry_rect.cpp), left out; the low half
// (+0x68) is compared.
void CaptureRect(Blob &o, const uint8_t *rect)
{
    for (uint32_t off = 4; off < kRectSize; off += 4) {
        uint32_t word;
        std::memcpy(&word, rect + off, 4);
        if (off == 0x3c) continue;
        if (off == 0x68) word &= 0xffffu;
        o.push_back(word == svcfx::P(&svcfx::F(kFormat)) ? 0xf0f0f0f0u : word);
    }
}

} // namespace

DIFF_TEST(sg_display_list_device_event, 0xaa0f80)
{
    Fixture fixture;
    using OnEventFn = void(__thiscall *)(void *, uint32_t, uint32_t, void *, void *);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 7919u + 0xaa0f80u);
            World world(gen, seed % 9 != 4);
            svcfx::Globals cells;
            cells.Set(0x10caa24, &svcfx::F(kFormats));
            cells.Set(0x10f6628, &svcfx::F(kManager));
            svcfx::F(kManager).Set(6, "p", gen() % 2); // HasConnectionsFrom(face)
            svcfx::F(kFormats).Set(3, "");
            svcfx::F(kFormats).Set(4, "dddd");
            svcfx::F(kFormats).Set(5, "x", 0, &EndFormat); // the out pointer: inside the new rectangle (its bytes compared)
            svcfx::F(kFormat).Set(11, "d", gen() % 64);
            svcfx::F(kFormat).Set(15, "dd", gen() % 32);
            svcfx::F(kOldRect).refs = 1 + gen() % 3;
            Fresh(side);
            cDisplayList *const self = Self();
            self->mVertexBytes = gen() % 0x10000;
            self->mIndexBytes = gen() % 0x10000;
            self->mBuffersReady = static_cast<uint8_t>(gen() % 2);
            self->mVertices1.Adopt(static_cast<nGZGraphic4::cIDynamicVertexArray *>(World::Array(0)));
            self->mVertices2.Adopt(static_cast<nGZGraphic4::cIDynamicVertexArray *>(World::Array(1)));
            self->mIndices1.Adopt(static_cast<nGZGraphic4::cIDynamicVertexArray *>(World::Array(2)));
            self->mIndices2.Adopt(static_cast<nGZGraphic4::cIDynamicVertexArray *>(World::Array(3)));
            const bool hadRect = gen() % 3 != 0;
            self->mScreenRect.Adopt(hadRect ? reinterpret_cast<nGZSceneGraph::cIGeometryRender *>(&svcfx::F(kOldRect)) : nullptr);
            // +4: the reference count with the active bit (the base slot's connection-changed event syncs the bit).
            const uint32_t count = (1 + gen() % 4) | (gen() % 2 ? 0x80000000u : 0u);
            std::memcpy(gObject + 4, &count, 4);
            uint32_t type = cDisplayList::kDeviceEvent;
            const uint32_t draw = gen() % 8;
            if (draw < 2) {
                type = kConnectionChanged;
            } else if (draw == 2 || draw == 3) {
                type = gen();
                if (type == kConnectionChanged || type == cDisplayList::kDeviceEvent) type ^= 1;
            }
            const uint32_t kinds[] = {1, 1, 1, 0, 2, gen()};
            uint32_t event[2] = {gen(), kinds[gen() % 6]};
            const uint32_t arg1 = gen();
            ctx.Mark(side ? "ours" : "original");
            Slot<OnEventFn>(3)(gObject, type, arg1, event, nullptr);
            Blob &o = outcome[side];
            uint8_t *const rect = reinterpret_cast<uint8_t *>(self->mScreenRect.Get());
            const bool fresh = rect && rect != reinterpret_cast<uint8_t *>(&svcfx::F(kOldRect));
            self->mScreenRect.Adopt(reinterpret_cast<nGZSceneGraph::cIGeometryRender *>(uintptr_t(rect ? fresh ? 2 : 1 : 0)));
            Capture(o);
            if (fresh) {
                CaptureRect(o, rect);
                ::operator delete(rect); // not destroyed: the format fake's reference is the test's
            }
            o.insert(o.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned i : {kOldRect, kFormats, kFormat}) o.push_back(static_cast<uint32_t>(svcfx::F(i).refs));
            for (unsigned i = 0; i < 4; ++i) o.push_back(static_cast<uint32_t>(svcfx::F(kArray0 + i).refs));
            o.push_back(event[0]);
            o.push_back(event[1]);
            self->mVertices1.Adopt(nullptr);
            self->mVertices2.Adopt(nullptr);
            self->mIndices1.Adopt(nullptr);
            self->mIndices2.Adopt(nullptr);
            self->mScreenRect.Adopt(nullptr);
            FreeAll();
        }
        Same(ctx, outcome[0], outcome[1], "device event", seed);
    }
}
