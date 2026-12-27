#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>

class cIGZWin; // gz/cIGZWin.h

// cTSUIPropertyTable (0x24 bytes; vtable 0xdf6ab4, 2 slots; RVAs 1.18.0.187): a string-to-string property bag the UI
// windows fill from their scripts (49 callers read it through non-virtual helpers that walk the map). Built by value on
// the stack and by `new`; no base class and no reference count.
//
// A real class: the constructor and destructor RVAs are hooked to ours by C names (cTSUIPropertyTable.cpp), so every
// object the game builds carries our vtable; slot 0 (the deleting destructor 0x744973) and slot 1 (SetProperty 0x744eb8)
// then run only as ours.
class cTSUIPropertyTable {
public:
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xdf6ab4;
    static const void *OwnVTable();

    cTSUIPropertyTable();          // 0x744927
    virtual ~cTSUIPropertyTable(); // slot 0 (the deleting destructor 0x744973); the destructor 0x744954 clears the map

    cTSUIPropertyTable(const cTSUIPropertyTable &) = delete;
    cTSUIPropertyTable &operator=(const cTSUIPropertyTable &) = delete;

    // slot 1, 0x744eb8 (ret 8): stores the value under the key, replacing an earlier one; does nothing for a null key
    // or a null value.
    virtual void SetProperty(const char *key, const char *value);

    // The non-virtual readers (0x744a5b, 0x744cd6, 0x744cbb, 0x744c97, 0x744e3c, 0x744b68). A null key is never present.
    bool Has(const char *key) const;                     // 0x744a5b
    const char *GetText(const char *key) const;          // 0x744cd6: the value's text, or null when the key is absent
    int32_t GetInt(const char *key) const;               // 0x744cbb: atoi of the text, 0 when absent
    float GetFloat(const char *key) const;               // 0x744c97: rztext::ParseDouble narrowed to float, 0.0f when absent
    uint32_t GetNumber(const char *key, bool hex) const; // 0x744e3c: atoi, or the hex parse when `hex`; 0 when absent
    bool GetBool(const char *key) const;                 // 0x744b68: whether the text is "true", in any case

    // Loaders: every child of the window whose caption holds `key=value` stores that pair (0x744e65, 0x744e87).
    bool LoadFromWindow(cIGZWin *window);                       // 0x744e65
    bool LoadFromChild(cIGZWin *window, uint32_t childId);      // 0x744e87: the child found recursively by id

    // 0x74499a (__cdecl): the VisitChildren callback behind the loaders; `context` is the table.
    static bool __cdecl AddCaptionProperty(cIGZWin *window, uint32_t id, void *child, void *context);

    // Each value is a cRZString (vtable, text, count: 0x20 bytes), not a bare string.
    std::unordered_map<std::string, cRZString> mProperties; // +4
};
static_assert(sizeof(cTSUIPropertyTable) == cTSUIPropertyTable::kSize, "layout: the size the game allocates");
static_assert(offsetof(cTSUIPropertyTable, mProperties) == 4, "layout");

// The constructor and destructor as C names for their hook rows (`??0` / `??1`, cTSUIPropertyTable.cpp, /alternatename).
extern "C" const uint8_t cTSUIPropertyTable_Constructor; // 0x744927
extern "C" const uint8_t cTSUIPropertyTable_Destructor;  // 0x744954

extern "C" const OwnedVTable ts2_cTSUIPropertyTable_vftable;
inline const void *cTSUIPropertyTable::OwnVTable() { return &ts2_cTSUIPropertyTable_vftable; }

// Hook adapters of the non-virtual helpers (__thiscall at the old RVAs, cTSUIPropertyTable.cpp).
namespace cTSUIPropertyTableAdapters {
bool __fastcall Has(cTSUIPropertyTable *self, void *, const char *key);
const char *__fastcall GetText(cTSUIPropertyTable *self, void *, const char *key);
int32_t __fastcall GetInt(cTSUIPropertyTable *self, void *, const char *key);
float __fastcall GetFloat(cTSUIPropertyTable *self, void *, const char *key);
uint32_t __fastcall GetNumber(cTSUIPropertyTable *self, void *, const char *key, uint32_t hex);
bool __fastcall GetBool(cTSUIPropertyTable *self, void *, const char *key);
bool __fastcall LoadFromWindow(cTSUIPropertyTable *self, void *, cIGZWin *window);
bool __fastcall LoadFromChild(cTSUIPropertyTable *self, void *, cIGZWin *window, uint32_t id);
} // namespace cTSUIPropertyTableAdapters
