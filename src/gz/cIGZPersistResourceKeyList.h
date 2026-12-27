#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "rz/GameAllocator.h"             // GZServiceAllocator

#include <vector>

// cIGZPersistResourceKeyList: the list a segment's GetResourceKeyList (cIGZPersistDBSegment slot 19, protected slot 45)
// appends keys to. Despite the interface-style name it is no COM interface in this game (no RTTI, no table): every
// implementation takes it as a vector of 16-byte keys {begin, end, capacity} and appends in place or through the
// vector's grow-and-insert (the directory segment 0x9a0810, the DBPF indexes' slot 10 such as 0x9ac040), and
// cGZDBSegmentPackedFile::CopyRecordsTo (0x9a8fe0) builds one on its stack and frees its block through the allocator
// service. The DBPF indexes name the same vector cGZDBPFResourceKeyList (cIGZDBPFIndex.h).
class cIGZPersistResourceKeyList : public std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>> {
public:
    using vector::vector;
};
static_assert(sizeof(cIGZPersistResourceKeyList) == 0xc, "begin, end, capacity");
static_assert(sizeof(cGZPersistResourceKey) == 0x10, "16-byte keys");
