#include "ui/cTSCtrlCreator.h"

#include "game/import_slots.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "rz/cRZString.h"    // the empty text
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinListBox.h"

#include <windows.h>

#pragma comment(linker, "/alternatename:_ts2_cTSCtrlCreator_vftable=??_7cTSCtrlCreator@@6BcITSCtrlCreator@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSCtrlCreator_face_vftable=??_7cTSCtrlCreator@@6BcIGZCtrlCreator@@@")

namespace {

// The import address table slots 0x679642 calls through.
constexpr IatSlot kIatGetSysColorBrush = &ts2_rva_d9a5b4;
constexpr IatSlot kIatGetSysColor = &ts2_rva_d9a5b8;

// The interface number CreateDefaultControl is given for the plain controls.
constexpr uint32_t kPlainControlIid = 0x8810;
constexpr uint32_t kUnknownIid = 1;

// The colour id of the generic window's background.
constexpr uint32_t kWindowBackColorId = 0x67b4c9e6;

// One control-manager colour the creator keeps equal to a Windows system colour when it is added.
struct SystemColor {
    uint32_t id;
    int index;
};
constexpr SystemColor kSystemColors[] = {
    {0x67b4c9e6, COLOR_BTNFACE},
    {0x17b4c9e7, COLOR_BTNSHADOW},
    {0x37b4c9e8, COLOR_3DDKSHADOW},
    {0x37b4c9e9, COLOR_3DLIGHT},
    {0x17b4c9eb, COLOR_3DHILIGHT},
    {0x67bb52cb, COLOR_ACTIVECAPTION},
    {0x17bb5301, COLOR_INACTIVECAPTION},
    {0x27bb52f7, COLOR_ACTIVECAPTION},
    {0x67bb52cb, COLOR_GRADIENTACTIVECAPTION},
    {0x77bb5300, COLOR_INACTIVECAPTION},
    {0x17bb5301, COLOR_GRADIENTINACTIVECAPTION},
    {0x37bb81bc, COLOR_CAPTIONTEXT},
    {0x57bba946, COLOR_INACTIVECAPTIONTEXT},
};

// Hands the caller the control the manager makes by default for `type`, asked for by `makeIid`; `controlOut` is counted.
bool MakeDefaultControl(cIGZWinCtrlMgr *manager, uint32_t type, uint32_t makeIid, cRZAutoRefCount<cIGZUnknown> &control)
{
    return manager->CreateDefaultControl(type, makeIid, control.AsPPVoid());
}

} // namespace

// 0x679077 (called only from the COM director's registration thunk 0x679098)
cITSCtrlCreator *__cdecl cTSCtrlCreator::Create()
{
    return new cTSCtrlCreator();
}

// 0x678fca
cTSCtrlCreator::cTSCtrlCreator() : mRefCount(0) {}

// 0x678fee (deleting: 0x679034)
cTSCtrlCreator::~cTSCtrlCreator() noexcept = default;

// 0x6791cb
bool cTSCtrlCreator::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1: // cIGZUnknown
        *ppv = static_cast<cITSCtrlCreator *>(this);
        AddRef();
        return true;
    case cITSCtrlCreator::kIid:
        if (!ppv) return false;
        *ppv = static_cast<cITSCtrlCreator *>(this);
        AddRef();
        return true;
    case cIGZCtrlCreator::kIid:
        if (!ppv) return false;
        *ppv = static_cast<cIGZCtrlCreator *>(this);
        AddRef();
        return true;
    default:
        return false;
    }
}

// 0x67922c
uint32_t cTSCtrlCreator::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// 0x6790af
bool cTSCtrlCreator::OnAdd()
{
    ServiceQueryHolder holder;
    holder.QueryWithIdsC();
    auto *manager = static_cast<cIGZWinCtrlMgr *>(holder.mObject);
    if (manager) {
        mWinMgr.Assign(manager);
        for (const SystemColor &color : kSystemColors) {
            SetSystemColor(manager, color.id, color.index);
        }
    }
    const bool found = manager != nullptr;
    holder.ReleaseObject();
    return found;
}

// 0x6791be
bool cTSCtrlCreator::OnRemove()
{
    mWinMgr.Assign(nullptr);
    return true;
}

// 0x679053
bool cTSCtrlCreator::CreateControl(uint32_t type, uint32_t iid, void **out)
{
    return Dispatch(type, iid, out);
}

// 0x3a5990 (folded)
const char *cTSCtrlCreator::GetName() { return ts2_rva_d9b9d0; }

// 0x67906f
const char *cTSCtrlCreator::GetNameOf(uint32_t) { return ts2_rva_d9b9d0; }

// 0x679450: the control types the creator answers, by the way the control is made.
bool cTSCtrlCreator::Dispatch(uint32_t type, uint32_t iid, void **out)
{
    if (!mWinMgr) return false;
    switch (type) {
    case 0x88963e15:
    case 0x68963e21:
    case 0x68963e48:
    case 0xa8963e4b:
    case 0xc8963e1d:
    case 0xe8963e24:
        return MakeDefault(type, iid, out);
    case 0x28963e2c:
    case 0x48963e30:
    case 0x48963e33:
    case 0x68963e45:
    case 0xc8963e3c:
    case 0xe8963e41:
    case 0xe8963e4d:
        return MakeDefaultAsUnknown(type, iid, out);
    case kTypeListBox:
        return MakeListBox(type, iid, out);
    case kTypeGenericWindow:
        return MakeGenericWindow(type, iid, out);
    default:
        return false;
    }
}

// 0x679249: the plain controls, made as interface 0x8810
bool cTSCtrlCreator::MakeDefault(uint32_t type, uint32_t iid, void **out) { return MakeDefaultAs(type, kPlainControlIid, iid, out); }

// 0x6795db (thunk 0x67932e): the other controls, made as interface 1
bool cTSCtrlCreator::MakeDefaultAsUnknown(uint32_t type, uint32_t iid, void **out) { return MakeDefaultAs(type, kUnknownIid, iid, out); }

bool cTSCtrlCreator::MakeDefaultAs(uint32_t type, uint32_t makeIid, uint32_t iid, void **out)
{
    if (!mWinMgr) return false;
    cRZAutoRefCount<cIGZUnknown> control;
    bool result = false;
    if (MakeDefaultControl(mWinMgr.Get(), type, makeIid, control)) {
        result = control->QueryInterface(iid, out);
    }
    return result;
}

// 0x6792b3: a list box, asked for as the list box interface; once it answers, it posts its notifications.
bool cTSCtrlCreator::MakeListBox(uint32_t type, uint32_t iid, void **out)
{
    if (!mWinMgr) return false;
    cRZAutoRefCount<cIGZUnknown> control;
    bool result = false;
    if (MakeDefaultControl(mWinMgr.Get(), type, cIGZWinListBox::kIID, control)) {
        result = control->QueryInterface(iid, out);
        if (result) {
            static_cast<cIGZWinListBox *>(control.Get())->SetPostNotifications(true);
        }
    }
    return result;
}

// 0x679333: the generic window with the frame buttons and the buttons' bars off or on as the game has them, and the
// game's background colour.
bool cTSCtrlCreator::MakeGenericWindow(uint32_t type, uint32_t iid, void **out)
{
    cRZAutoRefCount<cIGZUnknown> control;
    if (!MakeDefaultAsUnknown(type, cIGZWinGen::kIID, control.AsPPVoid())) return false;
    auto *window = static_cast<cIGZWinGen *>(control.Get());
    constexpr uint32_t kOnFlags[] = {cIGZWinGen::kFlagMoveable, cIGZWinGen::kFlagSizeable, cIGZWinGen::kFlagDefaultKeys,
                                     cIGZWinGen::kFlagCloseVisible};
    constexpr uint32_t kOffFlags[] = {cIGZWinGen::kFlagGoBackVisible,   cIGZWinGen::kFlagMinMaxVisible,
                                      cIGZWinGen::kFlagCloseDisabled,   cIGZWinGen::kFlagGoBackDisabled,
                                      cIGZWinGen::kFlagMinMaxDisabled,  cIGZWinGen::kFlagNoTitleBar,
                                      cIGZWinGen::kFlagNoFill,          cIGZWinGen::kFlagNoOutline,
                                      cIGZWinGen::kFlagNoPaint};
    for (uint32_t mask : kOnFlags) window->SetGenFlag(mask, true);
    for (uint32_t mask : kOffFlags) window->SetGenFlag(mask, false);
    SetBackgroundFromColor(window->GetWindow(), kWindowBackColorId);
    return control->QueryInterface(iid, out);
}

// 0x67968a
bool cTSCtrlCreator::SetBackgroundFromColor(cIGZWin *window, uint32_t colorId)
{
    if (!mWinMgr || !window) return false;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    mWinMgr->GetColorRGB(colorId, &r, &g, &b);
    window->SetBackgroundColor(r, g, b);
    return true;
}

// 0x679642
bool __stdcall cTSCtrlCreator::SetSystemColor(cIGZWinCtrlMgr *manager, uint32_t colorId, int sysColorIndex)
{
    if (!manager) return false;
    if (!ImportSlot<HBRUSH(WINAPI *)(int), kIatGetSysColorBrush>()(sysColorIndex)) return false;
    const DWORD color = ImportSlot<DWORD(WINAPI *)(int), kIatGetSysColor>()(sysColorIndex);
    manager->SetColor(colorId, static_cast<uint8_t>(color), static_cast<uint8_t>(color >> 8),
                      static_cast<uint8_t>(color >> 16));
    return true;
}
