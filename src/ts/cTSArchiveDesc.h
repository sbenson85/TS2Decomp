#pragma once
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiver.h" // cITSArchiveDesc

#include <cstddef>
#include <cstdint>
#include <map>

// cTSArchiveDesc (0x14 bytes, the game's vtables 0xdcdeec at +0 and 0xdcdf08 at +8): the string bag that describes an
// archive to cITSArchiver::Archive. The caller fills in what the archive is made of (a Sim's name, its description) and
// reads back what was made (the archive's path); the keys are cTSArchiver's. Reference counted by cRZUnknown. /O2.
// Lane 261217h (standalone shape). RVAs are 1.18.0.187.
class cTSArchiveDesc : public cRZUnknown, public cITSArchiveDesc {
public:
    static constexpr uint32_t kVTable = 0xdcdeec; // the game's
    static constexpr uint32_t kArchiveDescVTable = 0xdcdf08;
    static constexpr uint32_t kIid = 0x71a37d33; // cITSArchiveDesc's
    static const void *OwnVTable();              // ours: the words our constructor stores
    static const void *OwnArchiveDescVTable();

    static cITSArchiveDesc *__cdecl Create(); // 0x4f0280: the COM factory, a new one, not counted

    cTSArchiveDesc() = default;
    ~cTSArchiveDesc() override = default; // +0 slot 3, 0x4efc90 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0x4f0850 (+8 thunk 0x4f088f)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cRZUnknown::Release(); } // slot 2, folded

    // cITSArchiveDesc (face at +8)
    bool GetString(uint32_t key, cIGZString *out) override;         // slot 3, 0x4f07f0: false, `out` untouched, if not set
    void SetString(uint32_t key, const cIGZString *value) override; // slot 4, 0x4f08f0
    void Clear() override;                                          // slot 5, 0x4f0250

    std::map<uint32_t, cRZString> mStrings; // +0x0c
};
static_assert(offsetof(cTSArchiveDesc, mStrings) == 0x0c);
static_assert(sizeof(cTSArchiveDesc) == 0x14);

// The compiler's vtables of the class, as plain symbols.
extern "C" const uint8_t ts2_cTSArchiveDesc_vftable;
extern "C" const uint8_t ts2_cTSArchiveDesc_archive_desc_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveDesc_vftable=??_7cTSArchiveDesc@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveDesc_archive_desc_vftable=??_7cTSArchiveDesc@@6BcITSArchiveDesc@@@")
inline const void *cTSArchiveDesc::OwnVTable() { return &ts2_cTSArchiveDesc_vftable; }
inline const void *cTSArchiveDesc::OwnArchiveDescVTable() { return &ts2_cTSArchiveDesc_archive_desc_vftable; }
