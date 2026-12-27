#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cITSObjectFileRef;

// cITSCatalogResource (interface id 0xfb7e1e6b): the catalog texts of an object or a character file: its name, its
// description and (characters only) its family name, which cTSNeighbor reads through slot 7. RTTI: cITSCatalogResource >
// cIGZUnknown; slot order from the game's table 0xda6a18. Callers of other objects still use the generated
// ifaces::cITSCatalogResource view, whose slot 7 and 8 names are guesses from before this class was read.
//
// The Copy* slots copy the text into the caller's string; the Get* slots hand out the string itself, counted for the
// caller. Every accessor answers false when the resource has no such string (an allocation failed), and Get* also for a
// null `out`.
class cITSCatalogResource : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfb7e1e6b;

    // Loads the texts of `id` from the file: the 'CATS' record (the description, then the name), else the 'CTSS' string
    // set. 0, or -1 when the file has neither. The last argument is never read.
    virtual int32_t Init(cITSObjectFileRef *file, uint32_t id, bool unused) = 0; // slot 3
    // Writes the texts into the file's 'CTSS' string set and deletes an old 'CATS' record. The string set's answer.
    virtual int32_t Save(cITSObjectFileRef *file, uint32_t id) = 0;              // slot 4
    virtual bool CopyName(cIGZString *out) = 0;                                  // slot 5
    virtual bool GetName(cIGZString **out) = 0;                                  // slot 6
    virtual bool CopyFamilyName(cIGZString *out) = 0;                            // slot 7
    virtual bool GetFamilyName(cIGZString **out) = 0;                            // slot 8
    virtual bool CopyDescription(cIGZString *out) = 0;                           // slot 9
    virtual bool GetDescription(cIGZString **out) = 0;                           // slot 10
    virtual bool SetName(const cIGZString *text) = 0;                            // slot 11
    virtual bool SetFamilyName(const cIGZString *text) = 0;                      // slot 12
    virtual bool SetDescription(const cIGZString *text) = 0;                     // slot 13
    virtual ~cITSCatalogResource() noexcept(false) = default; // slot 14
};

// cTSCatalogResource: 0x14 bytes, made by Create 0x1efd10 (class 0xfb7e1e6c of the cTSPersistCOMDirector), the only
// creation site.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the vtable. Create hooks directly; the slot bodies are
// then reached only through the game's vtable and are trapped ("in_effect": "callers").
class cTSCatalogResource : public cITSCatalogResource {
public:
    static constexpr uint32_t kVTable = 0xda6a18; // the game's, 15 slots
    static constexpr uint32_t kSize = 0x14;

    cTSCatalogResource();
    ~cTSCatalogResource() override = default; // slot 14: deleting destructor 0x1efc80
    cTSCatalogResource(const cTSCatalogResource &) = delete;
    cTSCatalogResource &operator=(const cTSCatalogResource &) = delete;

    // 0x1efd10 (cdecl): a resource with three empty texts, or null when the allocation fails.
    static cTSCatalogResource *Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x1f01e0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1f0210

    // cITSCatalogResource
    int32_t Init(cITSObjectFileRef *file, uint32_t id, bool unused) override; // slot 3, 0x1eff40
    int32_t Save(cITSObjectFileRef *file, uint32_t id) override;              // slot 4, 0x1f0230
    bool CopyName(cIGZString *out) override;                                  // slot 5, 0x1efec0
    bool GetName(cIGZString **out) override;                                  // slot 6, 0x1efee0
    bool CopyFamilyName(cIGZString *out) override;                            // slot 7, 0x1eff00
    bool GetFamilyName(cIGZString **out) override;                            // slot 8, 0x1eff20
    bool CopyDescription(cIGZString *out) override;                           // slot 9, 0x1efe80
    bool GetDescription(cIGZString **out) override;                           // slot 10, 0x1efea0
    bool SetName(const cIGZString *text) override;                            // slot 11, 0x1f0650
    bool SetFamilyName(const cIGZString *text) override;                      // slot 12, 0x1f0670
    bool SetDescription(const cIGZString *text) override;                     // slot 13, 0x1f0630

    uint32_t mRefCount;                        // +0x04
    cRZAutoRefCount<cIGZString> mName;         // +0x08 string 1 of the 'CTSS' set
    cRZAutoRefCount<cIGZString> mFamilyName;   // +0x0c string 3
    cRZAutoRefCount<cIGZString> mDescription;  // +0x10 string 2
};
static_assert(sizeof(cTSCatalogResource) == 0x14, "cTSCatalogResource layout (Create news 0x14)");
static_assert(offsetof(cTSCatalogResource, mRefCount) == 0x04);
static_assert(offsetof(cTSCatalogResource, mName) == 0x08);
static_assert(offsetof(cTSCatalogResource, mFamilyName) == 0x0c);
static_assert(offsetof(cTSCatalogResource, mDescription) == 0x10);
