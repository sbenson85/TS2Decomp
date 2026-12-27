// nTSUI::cTSWinProcViewfinder (src/ui/cTSWinProcViewfinder.h). Built /O1 as the game's.
#include "ui/cTSWinProcViewfinder.h"

#include "ui/AlbumPictures.h"

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewfinder_vftable=??_7cTSWinProcViewfinder@nTSUI@@6BcIGZWinProc@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewfinder_face_vftable=??_7cTSWinProcViewfinder@nTSUI@@6BcITSWinProcViewfinder@1@@")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewfinder_Constructor=??0cTSWinProcViewfinder@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewfinder_Destructor=??1cTSWinProcViewfinder@nTSUI@@UAE@XZ")

namespace nTSUI {

namespace {

constexpr uint32_t kKeyDown = 5; // the window message
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kMsgCameraClosed = 0x6d1bb700; // the album manager stops the capture

} // namespace

cTSWinProcViewfinder::cTSWinProcViewfinder() {}

cTSWinProcViewfinder::~cTSWinProcViewfinder() {}

cITSWinProcViewfinder *__cdecl cTSWinProcViewfinder::Create() { return new cTSWinProcViewfinder; }

bool cTSWinProcViewfinder::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case cIGZWinProc::kIid: *out = static_cast<cIGZWinProc *>(this); break;
    case cITSWinProcViewfinder::kIid: *out = static_cast<cITSWinProcViewfinder *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cTSWinProcViewfinder::AddRef() { return ++mRefCount; }

uint32_t cTSWinProcViewfinder::Release()
{
    if (mRefCount != 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSWinProcViewfinder::DoWinProcMessage(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->id == kKeyDown && message->param1 == kKeyEscape) album::Post(kMsgCameraClosed);
    return false;
}

} // namespace nTSUI
