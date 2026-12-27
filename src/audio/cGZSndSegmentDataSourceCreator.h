#pragma once
// cGZSndSegmentDataSourceCreator (lane 261225zr): finds the data of a sound in the resource database and makes the data
// source that reads it (class 0xdc1f73d6, iid 0x9b75709e). HIT's settings file makes one and gives it the resource groups to
// look in. 0x14 bytes, /O1, vtable 0xe8120c. RVAs 1.18.0.187.
//
// Only the constructor and the destructor name the vtable, and only the factory calls the constructor.
#include "gz/cGZSndMgr.h" // cIGZSndDataSourceCreator
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <list>

class cGZSndSegmentDataSourceCreator : public cIGZSndDataSourceCreator {
public:
    static constexpr uint32_t kVTable = 0xe8120c; // the game's

    cGZSndSegmentDataSourceCreator(); // 0xb268ca
    cGZSndSegmentDataSourceCreator(const cGZSndSegmentDataSourceCreator &) = delete;
    cGZSndSegmentDataSourceCreator &operator=(const cGZSndSegmentDataSourceCreator &) = delete;

    static cGZSndSegmentDataSourceCreator *__cdecl Create(); // 0xb22362: the class's COM factory

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb26c66
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xb26c9e

    // A source, asked for `iid`, that supports the sound's data in the first group that has any it can read.
    bool CreateObject(uint64_t id, uint32_t a, uint32_t b, uint32_t iid, void **out) override; // slot 3, 0xb26999
    // The group that the text names is searched after the others, once `type` isn't one of them any more.
    bool AddType(uint32_t type, const cIGZString *classId) override; // slot 4, 0xb26947
    void ForgetGroup(uint32_t group) override;                       // slot 5, 0xb26cb9

    virtual ~cGZSndSegmentDataSourceCreator();                       // slot 6, 0xb26928 (0xb26909)

private:
    uint32_t mRefCount = 0;                                 // +0x04
    cRZAutoRefCount<cIGZPersistResourceManager> mResources; // +0x08
    std::list<uint32_t> mGroups;                            // +0x0c

    static void CheckLayout();
};
static_assert(sizeof(cGZSndSegmentDataSourceCreator) == 0x14);
