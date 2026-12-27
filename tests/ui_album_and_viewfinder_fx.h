#pragma once
// What the tests of the classes behind three COM factories share (lane 261226w): nTSUI::cAlbum
// (tests/ui_album_and_viewfinder.cpp), nTSUI::cTSWinProcViewfinder (the same file) and nTSUI::cTSWinProcAlbumUpload
// (tests/ui_album_and_viewfinder_upload.cpp). Only the factories are hooked, so "our function" of a slot is what our vtable
// holds.
#include "ui_album_widgets_fx.h"

namespace clothing_test {

// The entry of a virtual: the game's RVA and our vtable's word.
inline Entry SlotEntry(uint32_t rva, int face, int slot, const void *ourTable)
{
    return {rva, face, slot, static_cast<const void *const *>(ourTable)[slot]};
}

// What a factory answers: the object's face at `face`, its tables, and that the last release through it deletes it.
template <class Face>
void MadeByFactory(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *ours)(), int face,
                   std::initializer_list<std::pair<uint32_t, uint32_t>> tables)
{
    AlbumStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        difftest::AllocationCounter counter;
        void *const made = side == 0 ? ctx.Original<void *(__cdecl *)()>(rva)() : static_cast<void *>(ours());
        const long allocated = long(counter.Blocks());
        struct {
            int side;
            void *object;
        } s{side, static_cast<uint8_t *>(made) - face};
        LogTables(s, tables);
        uint32_t counts[4];
        for (int i = 0; i < 4; ++i) counts[i] = cc_test::CallSlot<uint32_t>(made, i < 2 ? 1 : 2);
        const long left = long(counter.Blocks());
        Log("allocated " + N(allocated));
        Log("counts " + N(counts[0]) + " " + N(counts[1]) + " " + N(counts[2]) + " " + N(counts[3]) + " blocks " + N(left));
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "made", logs[0], logs[1]);
    if (logs[0].back() != "counts 1 2 1 0 blocks 0") ctx.Fail("original: %s", logs[0].back().c_str());
}

} // namespace clothing_test
