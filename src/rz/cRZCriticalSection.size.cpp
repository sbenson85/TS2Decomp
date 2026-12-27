#include "rz/cRZCriticalSection.h"

#include "game/game.h"

#include <windows.h>

#include <cstdlib>
#include <cstring>

// Our vtable under a C name (cRZCriticalSection::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZCriticalSection_vftable=??_7cRZCriticalSection@@6B@")
// The constructor and destructor under C names, for their hook rows (the header): the game's 0x1af64e and 0x1af68a are
// these functions themselves, so a caller of ours that constructs or destroys a lock calls the same function the
// original calls at those RVAs.
#pragma comment(linker, "/alternatename:_cRZCriticalSection_Constructor=??0cRZCriticalSection@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cRZCriticalSection_Destructor=??1cRZCriticalSection@@UAE@XZ")

namespace {

CRITICAL_SECTION *Cs(cRZCriticalSection::Block *block)
{
    return reinterpret_cast<CRITICAL_SECTION *>(block);
}

} // namespace

cRZCriticalSection::cRZCriticalSection() : mBlock(nullptr)
{
    auto *block = static_cast<Block *>(std::malloc(sizeof(Block)));
    if (block) std::memset(block, 0, sizeof(Block));
    mBlock = block;
    InitializeCriticalSection(Cs(block));
}

cRZCriticalSection::~cRZCriticalSection()
{
    Block *block = mBlock;
    DeleteCriticalSection(Cs(block));
    if (block) std::free(block);
}

int32_t cRZCriticalSection::Release()
{
    delete this; // the deleting destructor, slot 6 of this lock's vtable (as the original: null-checked)
    return 0;
}

int32_t cRZCriticalSection::Lock()
{
    Block *block = mBlock;
    EnterCriticalSection(Cs(block));
    return ++block->lockCount;
}

int32_t cRZCriticalSection::Unlock()
{
    Block *block = mBlock;
    int32_t count = --block->lockCount;
    LeaveCriticalSection(Cs(block));
    return count;
}

int32_t cRZCriticalSection::TryLock()
{
    using TryEnter = BOOL(WINAPI *)(CRITICAL_SECTION *);
    TryEnter tryEnter = reinterpret_cast<TryEnter>(ts2_rva_10caea0);
    Block *block = mBlock;
    if (tryEnter) {
        if (!tryEnter(Cs(block))) return 0;
    } else {
        EnterCriticalSection(Cs(block));
    }
    return ++block->lockCount;
}

int32_t cRZCriticalSection::IsLocked()
{
    return mBlock->lockCount;
}

// ---- the game's RVAs (src/hook/tables/cRZCriticalSection.cpp) ----

cRZCriticalSection *__fastcall cRZCriticalSectionAdapters::DeletingDestructor(cRZCriticalSection *self, void *,
                                                                               uint32_t flags)
{
    self->cRZCriticalSection::~cRZCriticalSection();
    if (flags & 1) ::operator delete(self, sizeof(cRZCriticalSection));
    return self;
}

int32_t __fastcall cRZCriticalSectionAdapters::Release(cRZCriticalSection *self)
{
    [[msvc::forceinline_calls]] return self->cRZCriticalSection::Release();
}

int32_t __fastcall cRZCriticalSectionAdapters::Lock(cRZCriticalSection *self)
{
    [[msvc::forceinline_calls]] return self->cRZCriticalSection::Lock();
}

int32_t __fastcall cRZCriticalSectionAdapters::Unlock(cRZCriticalSection *self)
{
    [[msvc::forceinline_calls]] return self->cRZCriticalSection::Unlock();
}

int32_t __fastcall cRZCriticalSectionAdapters::TryLock(cRZCriticalSection *self)
{
    [[msvc::forceinline_calls]] return self->cRZCriticalSection::TryLock();
}

int32_t __fastcall cRZCriticalSectionAdapters::IsLocked(cRZCriticalSection *self)
{
    [[msvc::forceinline_calls]] return self->cRZCriticalSection::IsLocked();
}
