// Differential tests of the overlay geometries (lane 261113a, scenegraph row LTO1; src/sg/cTerrainOverlayGeometry.h): the
// base's constructor, destructors and slot bodies, the lot skirt's geometry whole, and cTSOverlayTable::SetRecordActive.
//
// Each side builds its own geometry (the image's constructor on a block of 0xc8 bytes filled with 0xa5, or ours through the
// hook's adapter) and calls the image's functions by RVA or our hooked entry points with the same raw words (flags with
// garbage high bytes, bools as words). The world is the same on both sides: the fakes of tests/drawfx_core.h for the node,
// the lot skirt (two of them), the bounds helper, the format and declaration managers, the graphic system, the device
// state, the device, four dynamic arrays, the world DB, the state service and its lighting, the texture manager and a
// texture; a real cTSOverlayTable (the node's entries) through a stand-in allocator service. The game's operator new and
// deletes are ours, so either side's blocks may be freed by the other's code.
//
// Compared after every operation: the result, every call the code made (arguments by kind: pointers as records, render
// state commands field by field, the vertex and index buffers word for word), the object's words (pointers as records;
// the message-id set's head as present or not, the mask vector as its sizes and words), the fakes' counts, and the table
// (each record's active byte, the free list in order).
//
//   OverlayGeometry_Construct           0x3ae3d0 (lot) and 0x3ae6d0 (base), the object they leave; the destructors after
//                                       (0x3aea20 for the base)
//   OverlayGeometry_DeletingDestructor  0x3aeab0 (lot) and 0x29bb30 (base), flags 0-3: the deletes recorded
//   OverlayGeometry_Slots               random sequences of SetSkirt 0x3af6c0, IsSupported 0x3af000, GetFlags 0x3af180, both
//                                       GetDrawInfo (0x3af590, 0x3af4a0), Begin 0x3af140, Attach 0x3af360, both Detach
//                                       (0x3b17d0, 0x3b16c0), Build 0x3b1c60, CreateVertexFormat 0x3af0e0, SetDrawState
//                                       0x3af7b0, Render 0x3b0530 and BuildMask 0x3b1860, with the helper and the
//                                       declaration poked in between
//   OverlayGeometry_SetRecordActive     0x3afe70 on tables of 0-12 records: indices in and out of range, active words
//                                       with garbage high bytes, active bytes other than 0 / 1
#include "sg_overlay_geometry_fakes.h"


DIFF_TEST(OverlayGeometry_Construct, 0x3ae3d0)
{
    GameHeap heap;
    sgfx::CheckSides(ctx, "construct lot", 16, Build, [&](bool original, std::mt19937 &) {
        uint8_t *const mem = NewBlock(cLotSkirtOverlayGeometry::kSize);
        void *const geometry = ConstructLot(ctx, original, mem);
        drawfx::Note("returned", drawfx::Ptr(geometry));
        NoteObject("object", mem, cLotSkirtOverlayGeometry::kSize);
        DeleteLot(ctx, original, geometry);
        NoteRefs();
        ::operator delete(mem);
        gTable.reset();
    });
    sgfx::CheckSides(ctx, "construct base", 16, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometryBase::kSize);
        void *const geometry = Pick2<CtorFn>(ctx, original, 0x3ae6d0, Code(&Adapters::ConstructBase))(mem, nullptr);
        drawfx::Note("returned", drawfx::Ptr(geometry));
        NoteObject("object", mem, cTerrainOverlayGeometryBase::kSize);
        // What the destructor releases: the helper, the declaration, the format.
        if (rng() % 2) At<void *>(P(mem) + 0x8c) = &gHelper, ++gHelper.refs;
        if (rng() % 2) At<void *>(P(mem) + 0x74) = &gDeclPre, ++gDeclPre.refs;
        if (rng() % 2) At<void *>(P(mem) + 0x70) = &gFormat, ++gFormat.refs;
        Pick2<DtorFn>(ctx, original, 0x3aea20, Code(&Adapters::DestructBase))(geometry, nullptr);
        NoteRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_DeletingDestructor, 0x3aeab0)
{
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    for (const bool lot : {true, false}) {
        sgfx::CheckSides(ctx, lot ? "deleting lot" : "deleting base", 16, Build, [&](bool original, std::mt19937 &rng) {
            const size_t size = lot ? cLotSkirtOverlayGeometry::kSize : cTerrainOverlayGeometryBase::kSize;
            uint8_t *const mem = NewBlock(size);
            void *const geometry =
                lot ? ConstructLot(ctx, original, mem)
                    : Pick2<CtorFn>(ctx, original, 0x3ae6d0, Code(&Adapters::ConstructBase))(mem, nullptr);
            if (rng() % 2) At<void *>(P(mem) + 0x8c) = &gHelper, ++gHelper.refs;
            if (rng() % 2) At<void *>(P(mem) + 0x74) = &gDeclPre, ++gDeclPre.refs;
            if (lot && rng() % 2) At<void *>(P(mem) + 0x9c) = &gSkirts[0], ++gSkirts[0].refs;
            const uint32_t flags = rng() % 4 | (rng() % 2 ? 0 : rng() & ~3u);
            void *result;
            {
                shape::DeleteRecorder deletes;
                deletes.Begin();
                result = lot ? reinterpret_cast<void *>(uintptr_t(
                                   Pick2<Fn1>(ctx, original, 0x3aeab0, Code(&Adapters::DeletingDestructorLot))(geometry, nullptr, flags)))
                             : reinterpret_cast<void *>(uintptr_t(Pick2<Fn1>(ctx, original, 0x29bb30,
                                                                             Code(&Adapters::DeletingDestructorBase))(
                                   geometry, nullptr, flags)));
                deletes.End();
                // The object's delete (and its size), and how many deletes there were (the set's head).
                drawfx::Note("deletes", {uint32_t(deletes.Count()), uint32_t(deletes.Deleted(mem)),
                                         uint32_t(deletes.Is(deletes.Count() - 1, mem, uint32_t(size)))});
                if (!deletes.Deleted(mem)) ::operator delete(mem);
            }
            drawfx::Note("returned", uint32_t(result == geometry));
            NoteRefs();
            gTable.reset();
        });
    }
}

DIFF_TEST(OverlayGeometry_Slots, 0x3b0530)
{
    GameHeap heap;
    shape::StandIn world{0x20e0b2u, &GetWorldDB, &WorldDB};
    sgfx::CheckSides(ctx, "slots", 400, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const mem = NewBlock(cLotSkirtOverlayGeometry::kSize);
        void *const g = ConstructLot(ctx, original, mem);
        // Each Release of a held object and the formats manager's Begin / End log the members as they are then.
        gHolder = mem;
        gHolderLot = true;
        const uint32_t records = uint32_t(gTable->mRecords.size());
        bool attached = false, format = false, sized = false, helper = false, declaration = false;
        const unsigned ops = 4 + rng() % 24;
        // Usually attached and with a skirt first, so that the drawing paths run.
        unsigned script[3] = {6, 0, 12};
        for (unsigned k = 0; k < ops; ++k) {
            unsigned op = k < 3 && rng() % 4 ? script[k] : rng() % 17;
            char step[48];
            std::snprintf(step, sizeof step, "op %u (%u)", k, op);
            sgfx::MarkStep(ctx, step);
            const uint32_t index = records && rng() % 6 ? rng() % records : rng() % 3;
            uint32_t r = 0;
            switch (op) {
            case 0: { // SetSkirt
                const unsigned which = rng() % 5;
                Fake *const skirt = which < 2 ? &gSkirts[0] : which < 4 ? &gSkirts[1] : nullptr;
                Pick2<Fn1>(ctx, original, 0x3af6c0, MemberAddress<&cLotSkirtOverlayGeometry::SetSkirt>())(g, nullptr,
                                                                                                         P(skirt));
                sized = sized || skirt; // the grid's size and origin stay the last skirt's
                break;
            }
            case 1: r = Pick2<Fn1>(ctx, original, 0x3af000, Code(&Adapters::IsSupported))(g, nullptr, rng()) & 0xff; break;
            case 2:
                if (!attached) continue;
                r = drawfx::Ptr(Pick2<Fn0>(ctx, original, 0x3af180, Code(&Adapters::GetFlags))(g, nullptr));
                break;
            case 3:
                if (!attached || !records) continue;
                r = drawfx::Ptr(Pick2<Fn1>(ctx, original, 0x3af590, Code(&Adapters::GetDrawInfo))(g, nullptr, index));
                break;
            case 4:
                if (!attached || !records || !At<uint32_t>(P(mem) + 0x9c)) continue;
                r = drawfx::Ptr(Pick2<Fn1>(ctx, original, 0x3af4a0, Code(&Adapters::LotGetDrawInfo))(g, nullptr, index));
                break;
            case 5: {
                const uint32_t which = rng() % 3 ? index : At<uint32_t>(P(mem) + 0x78);
                Pick2<Fn3>(ctx, original, 0x3af140, Code(&Adapters::Begin))(g, nullptr, which, P(&gContext), rng());
                break;
            }
            case 6:
                r = Pick2<Fn1>(ctx, original, 0x3af360, Code(&Adapters::Attach))(g, nullptr, P(&gNode)) & 0xff;
                attached = format = true;
                break;
            case 7:
                r = Pick2<Fn0>(ctx, original, 0x3b17d0, Code(&Adapters::Detach))(g, nullptr) & 0xff;
                attached = helper = false;
                break;
            case 8:
                r = Pick2<Fn0>(ctx, original, 0x3b16c0, Code(&Adapters::LotDetach))(g, nullptr) & 0xff;
                attached = helper = false;
                break;
            case 9:
                Pick2<Fn1>(ctx, original, 0x3b1c60, Code(&Adapters::LotBuild))(g, nullptr, P(&*gTable));
                break;
            case 10:
                Pick2<Fn0>(ctx, original, 0x3af0e0, Code(&Adapters::CreateVertexFormat))(g, nullptr);
                format = true;
                break;
            case 11:
                if (!attached || !records) continue;
                gNode.value[1] = rng() % 4 ? gNode.value[1] : rng() % 5;
                Pick2<Fn2>(ctx, original, 0x3af7b0, Code(&Adapters::SetDrawState))(g, nullptr,
                                                                                    P(&gTable->mRecords[index]),
                                                                                    P(&gContext));
                break;
            case 12: {
                if (!format || !records || !sized) continue;
                static const uint32_t flags[] = {0, 1, 1, 0, 0x100, 0xffffff01u, 0x80};
                r = Pick2<Fn4>(ctx, original, 0x3b0530, Code(&Adapters::LotRender))(g, nullptr, index, P(&gContext),
                                                                                    Pick(rng, flags, 7), rng());
                break;
            }
            case 13:
                if (!sized) continue;
                Pick2<Fn0>(ctx, original, 0x3b1860, MemberAddress<&cLotSkirtOverlayGeometry::BuildMask>())(g, nullptr);
                break;
            case 14: // the helper (nothing in the game sets it)
                if (helper) continue;
                At<void *>(P(mem) + 0x8c) = &gHelper;
                ++gHelper.refs;
                helper = true;
                break;
            case 15: // a declaration made earlier, created or lost
                if (declaration || At<uint32_t>(P(mem) + 0x74)) continue;
                At<void *>(P(mem) + 0x74) = &gDeclPre;
                ++gDeclPre.refs;
                declaration = true;
                break;
            default: // the world changes between calls
                gNode.value[2] = rng() % 2;
                gDecls.value[0] = rng() % 2;
                gDeclPre.value[0] = rng() % 2 ? 1 : 0x100;
                break;
            }
            drawfx::Note("result", r);
            NoteObject("object", mem, cLotSkirtOverlayGeometry::kSize);
            NoteRefs();
            NoteTable();
        }
        gHolder = nullptr;
        DeleteLot(ctx, original, g);
        NoteRefs();
        ::operator delete(mem);
        gTable.reset();
    });
}

DIFF_TEST(OverlayGeometry_SetRecordActive, 0x3afe70)
{
    sgfx::CheckSides(ctx, "set record active", 300, Build, [&](bool original, std::mt19937 &rng) {
        const int32_t records = int32_t(gTable->mRecords.size());
        const unsigned calls = 1 + rng() % 16;
        for (unsigned k = 0; k < calls; ++k) {
            int32_t index = records && rng() % 5 ? int32_t(rng() % uint32_t(records)) : int32_t(rng() % 4) - 2;
            if (rng() % 16 == 0) index = records + int32_t(rng() % 3);
            if (rng() % 32 == 0) index = INT_MIN;
            static const uint32_t actives[] = {0, 1, 1, 0, 0x100, 0xffffff01u, 0x5a5a5a00u, 0xff, 2};
            const uint32_t active = Pick(rng, actives, unsigned(std::size(actives)));
            Pick2<Fn2>(ctx, original, 0x3afe70, MemberAddress(&cTSOverlayTable::SetRecordActive))(&*gTable, nullptr,
                                                                                                  uint32_t(index), active);
            NoteTable();
        }
        gTable.reset();
    });
}

namespace {
const uint8_t *gHelperOwner; // the geometry whose helper word a helper's AddRef / Release logs
uint32_t HelperRefLogged(Fake &self, const uint32_t *, int32_t step)
{
    self.refs += step;
    drawfx::Note(step > 0 ? "helper addref sees" : "helper release sees",
                 drawfx::Ptr(At<void *>(P(gHelperOwner) + 0x8c)));
    return uint32_t(self.refs);
}
uint32_t HelperAddRef(Fake &self, const uint32_t *a) { return HelperRefLogged(self, a, 1); }
uint32_t HelperRelease(Fake &self, const uint32_t *a) { return HelperRefLogged(self, a, -1); }
} // namespace

// 0x3afe20: the helper word null, one helper or the other, set again with null, the same one or the other; a run of calls
// per object, the AddRef / Release each logging the word they see (the store comes between them).
DIFF_TEST(OverlayGeometry_SetHelper, 0x3afe20)
{
    sgfx::CheckSides(ctx, "set helper", 200, Build, [&](bool original, std::mt19937 &rng) {
        for (Fake *helper : {&gHelper, &gHelper2}) {
            helper->On(1, &HelperAddRef);
            helper->On(2, &HelperRelease);
            helper->refs = int32_t(rng() % 3);
        }
        uint8_t *const mem = NewBlock(cTerrainOverlayGeometryBase::kSize);
        std::memset(mem, 0x5c, cTerrainOverlayGeometryBase::kSize);
        gHelperOwner = mem;
        Fake *const choices[] = {nullptr, &gHelper, &gHelper2};
        At<void *>(P(mem) + 0x8c) = choices[rng() % 3];
        const unsigned calls = 1 + rng() % 6;
        for (unsigned k = 0; k < calls; ++k) {
            Fake *const next = choices[rng() % 3];
            Pick2<Fn1>(ctx, original, 0x3afe20, MemberAddress<&cTerrainOverlayGeometryBase::SetHelper>())(
                mem, nullptr, P(next));
            // The helper word, and every other byte as it was (the fill).
            drawfx::Note("helper", drawfx::Ptr(At<void *>(P(mem) + 0x8c)));
            drawfx::Note("rest", {Hash(mem, 0x8c), Hash(mem + 0x90, cTerrainOverlayGeometryBase::kSize - 0x90)});
            NoteRefs();
        }
        ::operator delete(mem);
        gTable.reset();
    });
}
