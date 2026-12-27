#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZScriptableControlSet;
class cIGZString;
namespace ifaces {
class cIGZWin;
}

// Control interface for cTSWinProcGraphicsOptionsDialog (iid 0xebf081cb, vtable 0xdff548, 5 slots).
class cITSWinProcGraphicsOptionsDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xebf081cb;

    virtual bool LoadDialog(cIGZScriptableControlSet **out) = 0; // slot 3, 0x7af45b
    virtual void ShowModal() = 0;                                // slot 4, 0x7afb98
};

// cTSWinProcGraphicsOptionsDialog (0x28 bytes; RVAs 1.18.0.187): cRZWinProc4 (+0, vtable 0xdff4d8, 27 slots) and
// cITSWinProcGraphicsOptionsDialog (+8, vtable 0xdff548, 5 slots). Builds dynamic graphics option controls (boolean
// checkboxes, string-boolean checkboxes, and uint32 sliders with optional tick marks) from an INI file's
// [DialogEntries] section and synchronizes them with the settings property set service (0x0ac1887e / 0x4bb0d269).
class cTSWinProcGraphicsOptionsDialog : public cRZWinProc4, public cITSWinProcGraphicsOptionsDialog {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kFaceOffset = 0x08;
    static constexpr uint32_t kOriginalVTable = 0xdff4d8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdff548;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // One dynamically created option control entry (0x34 bytes; stored in CRT std::vector<OptionEntry>).
    struct OptionEntry {
        uint32_t mType = 0;      // +0x00: 1 = bool, 2 = bool string ("true"/"false"), 3 = uint32 slider
        cRZString mKey;          // +0x04: setting property name (0x20 bytes)
        uint32_t mControlId = 0; // +0x24: 0xb000 + index
        uint8_t mBoolValue = 0;  // +0x28: checkbox state (types 1 & 2)
        uint32_t mIntValue = 0;  // +0x2c: slider value (type 3)
        uint8_t mDirty = 0;      // +0x30: modified since last SyncFromSettings / ApplySettings

        OptionEntry() = default;
        OptionEntry(const OptionEntry &other)
            : mType(other.mType), mKey(other.mKey), mControlId(other.mControlId), mBoolValue(other.mBoolValue),
              mIntValue(other.mIntValue), mDirty(other.mDirty)
        {
        }
        OptionEntry &operator=(const OptionEntry &other)
        {
            if (this != &other) {
                mType = other.mType;
                mKey.mString = other.mKey.mString;
                mControlId = other.mControlId;
                mBoolValue = other.mBoolValue;
                mIntValue = other.mIntValue;
                mDirty = other.mDirty;
            }
            return *this;
        }
    };
    static_assert(sizeof(OptionEntry) == 0x34, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mKey) == 0x04, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mControlId) == 0x24, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mBoolValue) == 0x28, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mIntValue) == 0x2c, "OptionEntry layout");
    static_assert(offsetof(OptionEntry, mDirty) == 0x30, "OptionEntry layout");

    cTSWinProcGraphicsOptionsDialog();           // 0x7ae819
    ~cTSWinProcGraphicsOptionsDialog() override; // 0x7ae8d7 (deleting: slot 5, 0x7ae935)

    cTSWinProcGraphicsOptionsDialog(const cTSWinProcGraphicsOptionsDialog &) = delete;
    cTSWinProcGraphicsOptionsDialog &operator=(const cTSWinProcGraphicsOptionsDialog &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7af847 (thunk 0x7af884)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7af3ae
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7afc79
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7afeee
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x7afebb

    // Dialog-specific virtuals (slots 25..26)
    virtual bool OnButtonCommand(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7afdea
    virtual bool OnSliderCommand(ifaces::cIGZWin *window, WindowMessage *message); // slot 26, 0x7afef7

    // cITSWinProcGraphicsOptionsDialog (+8 face)
    bool LoadDialog(cIGZScriptableControlSet **out) override; // slot 3, 0x7af45b
    void ShowModal() override;                                // slot 4, 0x7afb98

    // Local helpers (hooked at their original RVAs)
    bool AddOptionControl(uint32_t type, const cIGZString *key, const cIGZString *label, int32_t minVal,
                          int32_t maxVal); // 0x7ae97d
    void ApplySettings();                  // 0x7af189
    void SyncFromSettings();               // 0x7af88c
    static void __cdecl ParseOptionKeyCallback(const cIGZString *key, const cIGZString *value, void *context); // 0x7af5ca

    std::vector<OptionEntry> mOptions; // +0x0c (CRT allocator, verified via 0x7afc41 -> 0x141405)
    ifaces::cIGZWin *mWindow;          // +0x18 (not counted; cleared by OnGenMessage6)
    uint8_t mModalActive;              // +0x1c (re-entrancy guard in ShowModal)
    RZUnknownSlot mCheckImage;         // +0x20 (counted cIGZLegacyImage, resource 0x1005)
    RZUnknownSlot mSliderImage;        // +0x24 (counted cIGZLegacyImage, resource 0xcbf33422)
};
static_assert(sizeof(cTSWinProcGraphicsOptionsDialog) == cTSWinProcGraphicsOptionsDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcGraphicsOptionsDialog, mOptions) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcGraphicsOptionsDialog, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcGraphicsOptionsDialog, mModalActive) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcGraphicsOptionsDialog, mCheckImage) == 0x20, "layout");
static_assert(offsetof(cTSWinProcGraphicsOptionsDialog, mSliderImage) == 0x24, "layout");

extern "C" const uint8_t cTSWinProcGraphicsOptionsDialog_Constructor; // 0x7ae819
extern "C" const uint8_t cTSWinProcGraphicsOptionsDialog_Destructor;  // 0x7ae8d7

extern "C" const OwnedVTable ts2_cTSWinProcGraphicsOptionsDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGraphicsOptionsDialog_face_vftable;
inline const void *cTSWinProcGraphicsOptionsDialog::OwnVTable()
{
    return &ts2_cTSWinProcGraphicsOptionsDialog_vftable;
}
inline const void *cTSWinProcGraphicsOptionsDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcGraphicsOptionsDialog_face_vftable;
}

namespace cTSWinProcGraphicsOptionsDialogAdapters {
cTSWinProcGraphicsOptionsDialog *__fastcall DeletingDestruct(void *self, void *, uint32_t flags);         // 0x7ae935
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv);                            // 0x7af847
bool __fastcall DoWinProcMessage(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x7af3ae
bool __fastcall OnGenMessage5(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);       // 0x7afc79
bool __fastcall OnGenMessage6(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);       // 0x7afeee
bool __fastcall OnCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);           // 0x7afebb
bool __fastcall OnButtonCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);     // 0x7afdea
bool __fastcall OnSliderCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);     // 0x7afef7
bool __fastcall LoadDialog(void *face, void *, cIGZScriptableControlSet **out);                           // 0x7af45b
void __fastcall ShowModal(void *face, void *);                                                            // 0x7afb98
bool __fastcall AddOptionControl(void *self, void *, uint32_t type, const cIGZString *key, const cIGZString *label,
                                 int32_t minVal, int32_t maxVal);                                         // 0x7ae97d
void __fastcall ApplySettings(void *self, void *);                                                        // 0x7af189
void __fastcall SyncFromSettings(void *self, void *);                                                     // 0x7af88c
} // namespace cTSWinProcGraphicsOptionsDialogAdapters
