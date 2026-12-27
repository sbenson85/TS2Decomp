// cGZWinCustom (src/ui/cGZWinCustom.h). Built for size (/O1) in the game.
#include "ui/cGZWinCustom.h"

#include "gz/cGZDrawContext.h"
#include "ifaces/cIGZWin.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cGZWinCustom_vftable=??_7cGZWinCustom@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinCustom_cIGZWinCustom_vftable=??_7cGZWinCustom@@6BcIGZWinCustom@@@")

// 0x85b28c
cIGZWinCustom *__cdecl cGZWinCustom::Create() { return new (std::nothrow) cGZWinCustom; }

// 0x86e38e
cGZWinCustom::cGZWinCustom() = default;

// 0x86e3aa (deleting: 0x86e3ca)
cGZWinCustom::~cGZWinCustom() noexcept { cGZWinCustom::Teardown(); }

// 0x86e4c0
bool cGZWinCustom::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinCustom::kIID) return cGZWin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cIGZWinCustom *>(this);
    AddRef();
    return true;
}

// 0x86e3ec
bool cGZWinCustom::DoMessage(cGZMessage *message)
{
    switch (message->mId) {
    case WindowMessage::kMouseDown:
    case WindowMessage::kMouseUp:
    case WindowMessage::kMouseMove:
        message->mData1 += GetLeft(); // the point: x, y
        message->mNumber += GetTop();
        break;
    default:
        break;
    }
    return mParent && mParent->DoMessage(message);
}

// 0x86e48b
bool cGZWinCustom::Draw()
{
    mDrawContext->SetColor(GetBackgroundColor());
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    mDrawContext->FillRect(&localRect);
    return true;
}

// 0x86e431
bool cGZWinCustom::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    cGZMessage message{WindowMessage::kKeyDown, key, nullptr, 0};
    message.mNumber = modifiers;
    return FocusFallback()->DoMessage(&message);
}

// 0x86e45e
bool cGZWinCustom::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    cGZMessage message{WindowMessage::kKeyUp, key, nullptr, 0};
    message.mNumber = modifiers;
    return FocusFallback()->DoMessage(&message);
}
