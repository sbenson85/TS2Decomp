#include "ui/cGZWinDlg.h"

#include <bit>

#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinDlg_vftable=??_7cGZWinDlg@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDlg_cIGZWinDlg_vftable=??_7cGZWinDlg@@6BcIGZWinDlg@@@")

namespace {

constexpr uint32_t kInputEventEndModal = 0xf;

} // namespace

// 0x952858 (28 bytes)
cGZWinDlg::cGZWinDlg() = default;

// 0x970dbd (32 bytes; deleting destructor 0x95292b): tears down the window (qualified cGZWin::Teardown), then destroys
// the cGZWin base.
cGZWinDlg::~cGZWinDlg() noexcept
{
    cGZWin::Teardown();
}

// 0x970e4c (46 bytes; +0xf8 thunk 0x95339e)
bool cGZWinDlg::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinDlg::kIID) {
        *ppv = static_cast<cIGZWinDlg *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x970dfd (79 bytes): routes a key-down event to the child matching (key, modifiers), giving it focus first.
bool cGZWinDlg::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    bool handled = false;
    if (ifaces::cIGZWin *const target = FindChildWithKey(key, modifiers)) {
        GetWinMgr()->SetFocus(target);
        handled = SendWindowMessage(target, WindowMessage::kKeyDown, key, modifiers, 0);
    }
    return handled;
}

// 0x970ddd (32 bytes): signals the window manager to end this dialog's modal loop with `result`.
bool cGZWinDlg::EndDialog(uint32_t result)
{
    return GetWinMgr()->SendInputEvent(kInputEventEndModal, std::bit_cast<uint32_t>(static_cast<cIGZWin *>(this)),
                                       result);
}
