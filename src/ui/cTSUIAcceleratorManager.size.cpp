// cTSUIAcceleratorManager (src/ui/cTSUIAcceleratorManager.h). The game built this code with /O1 (the 0x72* UI objects);
// so does ours.
#include "ui/cTSUIAcceleratorManager.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cIGZWin.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"

#include <new>

// 0x74376f (src/ui/cTSWinSceneGraphSlots.size.cpp): the accelerator table resource, counted, into *table.
bool __cdecl LoadAcceleratorResource(uint32_t resId, void **outSlot);

namespace {

constexpr uint32_t kTranslatedKeyDown = WindowMessage::kKeyDown;

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// A message of the given type and data, with a count of one.
cRZMessage2Standard *NewMessage(const uint32_t (&words)[4])
{
    auto *const message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(words[0]);
    message->SetData1(words[1]);
    message->SetData2(words[2]);
    message->SetData3(words[3]);
    return message;
}

} // namespace

bool cTSUIAcceleratorManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUIAcceleratorManager::kIid) {
        *out = static_cast<cITSUIAcceleratorManager *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

bool cTSUIAcceleratorManager::Shutdown()
{
    while (!mAccelerators.empty()) {
        mAccelerators.front().mAccelerator->Release();
        mAccelerators.pop_front();
    }
    return true;
}

bool cTSUIAcceleratorManager::LoadAcceleratorResource(uint32_t resourceId, void **table)
{
    return ::LoadAcceleratorResource(resourceId, table);
}

void cTSUIAcceleratorManager::AddAccelerator(cIGZWinKeyAccelerator *accelerator, bool continueOnMiss)
{
    if (!accelerator) return;
    accelerator->AddRef();
    mAccelerators.push_front({accelerator, continueOnMiss});
}

void cTSUIAcceleratorManager::RemoveAccelerator(cIGZWinKeyAccelerator *accelerator)
{
    for (auto it = mAccelerators.begin(); it != mAccelerators.end(); ++it) {
        if (it->mAccelerator == accelerator) {
            accelerator->Release();
            mAccelerators.erase(it);
            return;
        }
    }
}

// DEVIATION(robustness): the original calls the message server without checking that there is one.
void cTSUIAcceleratorManager::AddNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count)
{
    cIGZMessageServer2 *const server = MessageServer();
    if (!server) return;
    for (int32_t i = 0; i < count; ++i) server->AddNotification(target, types[i]);
}

// DEVIATION(robustness): as AddNotifications.
void cTSUIAcceleratorManager::RemoveNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count)
{
    cIGZMessageServer2 *const server = MessageServer();
    if (!server) return;
    for (int32_t i = 0; i < count; ++i) server->RemoveNotification(target, types[i]);
}

bool cTSUIAcceleratorManager::TranslateWindowMessage(const WindowMessage *message)
{
    cIGZMessageServer2 *const server = MessageServer();
    for (const Entry &entry : mAccelerators) {
        cGZMessage translated = {};
        if (entry.mAccelerator->TranslateMessageToMessage(*message, &translated)) {
            // The game message goes out wrapping the window message it came from; a key press is told so.
            const uint32_t original[4] = {message->id, static_cast<uint32_t>(message->param1),
                                          static_cast<uint32_t>(message->param2), message->param3};
            const uint32_t out[4] = {translated.mId, translated.mData1, translated.mNumber, translated.mData3};
            cRZMessage2Standard *const source = NewMessage(original);
            cRZMessage2Standard *const result = NewMessage(out);
            result->SetData4(message->id == kTranslatedKeyDown);
            result->SetIGZUnknown(source);
            server->MessageSend(result);
            result->Release();
            source->Release();
            return true;
        }
        if (!entry.mContinueOnMiss) break;
    }
    return false;
}

cITSUIAcceleratorManager *cTSUIAcceleratorManagerAdapters::Create() { return new (std::nothrow) cTSUIAcceleratorManager(); }
