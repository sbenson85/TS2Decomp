#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "rz/cRZRefCount.h"
#include "ts/cTSPersistDBSegmentT.h"      // cITSPersistKeyTranslation

#include <cstdint>

// cTSKeyXlate (0x14 bytes, the game's vtables 0xda5cc0 and 0xda5cd4): one key translation rule of the saved-data
// segment (see cTSPersistKeyTranslations): a key in the rule's source group moves to its destination group. The
// segment's setup builds three of them, each with a fixed side and a group taken from the segment (0x1dab60), and hands
// them to the segment's rule lists. The reference counting is cRZUnknown's, which the rule's interface face reaches
// through adjustor thunks as the game's do.
//
// Ours: TranslateKey (0x1e5770) and InstallSegmentKeyTranslations (0x1dab60).
class cTSKeyXlate : public cITSPersistKeyTranslation, public cRZUnknown {
public:
    cTSKeyXlate(uint32_t fromGroup, uint32_t toGroup) : mFromGroup(fromGroup), mToGroup(toGroup) {}

    bool QueryInterface(uint32_t riid, void **out) override { return cRZUnknown::QueryInterface(riid, out); }
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // Slot 3, 0x1e5770 (ret 8): `to` is `from` with the group replaced when it is the source group (true), else a plain
    // copy (false).
    bool TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) override;

    uint32_t mFromGroup; // +0x0c: the group a key must be in for the rule to apply
    uint32_t mToGroup;   // +0x10: the group it is moved to
};
static_assert(sizeof(cTSKeyXlate) == 0x14, "cTSKeyXlate layout: face, cRZUnknown, two groups");

// 0x1dab60 (__cdecl, lane 261213n): installs the three standard group key-translation rules on a saved-data segment's
// cITSPersistDBSegment face: (-1 -> group) on load (slot 8), (group -> -1) on save (slot 9), (-2 -> group) on load (slot 8).
void __cdecl InstallSegmentKeyTranslations(cIGZUnknown *segment);
