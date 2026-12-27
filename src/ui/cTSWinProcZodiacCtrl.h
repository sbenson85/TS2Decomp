#pragma once
#include "ui/cTSWinProcRadioGroup.h"

// cTSWinProcZodiacCtrl (0x1c bytes; the game's vtable 0xdf8760, 26 slots; RVAs 1.18.0.187): the window that chooses a
// star sign: twelve buttons, a picture of the chosen sign and its name.
class cTSWinProcZodiacCtrl : public cTSWinProcRadioGroup {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdf8760;
    static const void *OwnVTable();

    // The windows of a sign, with its number (from 1) or'ed in, and the one with the chosen sign's name.
    static constexpr uint32_t kSignButtons = 0xacdc0000;
    static constexpr uint32_t kSignPictures = 0x4cdc0000;
    static constexpr uint32_t kSignName = 0x2be35d53;

    cTSWinProcZodiacCtrl();                    // 0x75e4b0
    ~cTSWinProcZodiacCtrl() noexcept override; // 0x75e4ec (deleting: slot 5, 0x75e536)

    // 0x75e56f: this as the procedure of `window`. False when it does not have all signs' buttons.
    bool Attach(cIGZUnknown *window);
    uint16_t GetSign() const; // 0x75e555
    void SetSign(int16_t sign); // 0x75e5ef

    // cRZWinProc4
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x75e6b8: detached

    // cTSWinProcRadioGroup
    void OnButton(uint32_t id) override; // slot 25, 0x75e5d1

    cRZAutoRefCount<cIGZWin> mName; // +0x18

private:
    void ShowPicture(); // 0x75e614
    void ShowName();    // 0x75e653
};
static_assert(sizeof(cTSWinProcZodiacCtrl) == cTSWinProcZodiacCtrl::kSize, "size");
static_assert(offsetof(cTSWinProcZodiacCtrl, mName) == 0x18, "layout");
