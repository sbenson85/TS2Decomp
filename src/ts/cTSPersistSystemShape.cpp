// cTSPersistSystem in the standalone shape (lane FX): constructor, AddRef / Release, the folded slot 29 and the
// adapter of the constructor. The slot bodies and their adapters are in cTSPersistSystem.cpp (lane GD).
#include "ts/cTSPersistSystem.h"
#include "game/original.h"
#include "rz/nGZLog.h"
#include "simantics/cTSBehaviorTree.h"

#include <new>

// 0x1d8b90 (1274 B): the resource manager base, then (after the vtables) the word 0x100 at +0xb4, 5000, the handler,
// segment and cache fields zero, +0xf0 = 1, the hash tables (node sizes 0x2c, 0x18, 0x10, 0x3c), the word 0 at +0x174, the
// two segment tables (0x1d8a50: node 0x2c), the resource-name tree, the loader 0, the flush stopwatch (mode 4), +0x1e0 and
// +0x1e4 zero, the path groups (node 0x2c) and the next group 1, the change records (node 0x30), the word 0 at +0x22d, the
// listener vector, the category tree, the keyed objects (node 0x10) and the owner thread id. +0xb6, +0xb8..+0xc7, +0x1c4,
// +0x22c and +0x22f are not written.
cTSPersistSystem::cTSPersistSystem()
{
    mVersionSigFound = 0;
    mAssignGroupToNewFiles = 1;
    mNextSegmentId = 5000;
    mDefaultSegmentType = 1;
    mOpeningContent = 0;
    mContentOpened = 0;
    mFlushTimer.Construct(4);
    mFlushIntervalMs = 0;
    mBackgroundThread = nullptr;
    mNextPathGroup = 1;
    mDeferWrites = 0;
    mChecksCopiedRecords = 0;
    nGZLog::StoreCurrentThreadId(&mOwnerThreadId);
}

// The destructor 0x1d9cb0 and its adapter are in cTSPersistSystem.cpp (lane HZ): it stores our vtables, so that unit
// emits them too.

// cIGZUnknown: AddRef 0x1dab30 and Release 0x1e3980 jump to the system service's (the secondary faces' thunks adjust).
uint32_t cTSPersistSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSPersistSystem::Release() { return rz::cRZSystemService::Release(); }

// Primary slot 29, 0x1e36e0: the base's vf27 body (the same RVA as base slot 27).
// ORIGINAL-BUG: 0x1e36e0 the segment goes to the front: the body jumps to slot 28 (AddSegmentToFront), so
// AddSegmentToBack adds to the front (declared in cTSPersistSystem.h).
uint8_t cTSPersistSystem::AddSegmentToBack(cIGZPersistDBSegment *segment)
{
    return static_cast<uint8_t>(this->cGZPersistResourceManager::AddSegment(segment));
}

// The constructor's adapter.
cTSPersistSystem *__fastcall cTSPersistSystemAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSPersistSystem;
}
