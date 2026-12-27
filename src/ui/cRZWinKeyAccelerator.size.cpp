#include "ui/cRZWinKeyAccelerator.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZMessageServer.h"
#include "rz/Singleton_20ddfb.h"

#pragma comment(linker, "/alternatename:_ts2_cRZWinKeyAccelerator_vftable=??_7cRZWinKeyAccelerator@@6B@")

namespace {

constexpr uint32_t kVkShift = 0x10u;
constexpr uint32_t kVkControl = 0x11u;
constexpr uint32_t kVkMenu = 0x12u;
constexpr uint32_t kModifierInputMask = 0xffffff8fu;

} // namespace

// 0x96ef85
cRZWinKeyAccelerator::cRZWinKeyAccelerator() = default;

// 0x96efa6 (deleting destructor 0x96efb6)
cRZWinKeyAccelerator::~cRZWinKeyAccelerator() = default;

// 0x92f7ac
cRZWinKeyAccelerator *__cdecl cRZWinKeyAccelerator::Create()
{
    return new cRZWinKeyAccelerator();
}

// 0x96f11b
bool cRZWinKeyAccelerator::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZWinKeyAccelerator::kIid || riid == 1u) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// folded 0x148fb0
uint32_t cRZWinKeyAccelerator::AddRef()
{
    return ++mRefCount;
}

// 0x96f1b6
uint32_t cRZWinKeyAccelerator::Release()
{
    if (mRefCount > 1u) {
        return --mRefCount;
    }
    DeleteSelf();
    return 0;
}

// 0x96efd5
void cRZWinKeyAccelerator::DeleteSelf()
{
    Shutdown();
    delete this;
}

// 0x96f04f
bool cRZWinKeyAccelerator::Init()
{
    if (!mInitialized) {
        ScopedRef serverRef{};
        AcquireMessageServer(&serverRef);
        mMessageServer = static_cast<cIGZMessageServer *>(serverRef.mObject);
        if (mMessageServer != nullptr) {
            mMessageServer->AddRef();
        }
        mInitialized = true;
        serverRef.ReleaseObject();
    }
    return true;
}

// 0x96f1cb
bool cRZWinKeyAccelerator::Shutdown()
{
    if (mInitialized) {
        if (mMessageServer != nullptr) {
            mMessageServer->Release();
            mMessageServer = nullptr;
        }
        mInitialized = false;
    }
    return true;
}

// 0x96f153
bool cRZWinKeyAccelerator::AddKey(uint32_t keyCombination, const cGZMessage &message)
{
    mAccelerators.emplace(keyCombination, message);
    return true;
}

// 0x96f18f
bool cRZWinKeyAccelerator::AddKeyMessageId(uint32_t keyCombination, uint32_t messageId)
{
    cGZMessage message{};
    message.mId = messageId;
    return AddKey(keyCombination, message);
}

// 0x96f2fb
bool cRZWinKeyAccelerator::RemoveKey(uint32_t keyCombination)
{
    auto it = mAccelerators.find(keyCombination);
    if (it == mAccelerators.end()) {
        return false;
    }
    mAccelerators.erase(it);
    return true;
}

// 0x96f084
bool cRZWinKeyAccelerator::IsKeyAccelerated(uint32_t keyCombination, bool matchModifiers, bool matchKeyUp)
{
    for (const auto &entry : mAccelerators) {
        uint32_t key = entry.first;
        if (!matchModifiers) {
            key &= ~kModifierMask;
        }
        if (!matchKeyUp) {
            key &= ~kKeyUpFlag;
        }
        if (key == keyCombination) {
            return true;
        }
    }
    return false;
}

// 0x96f28e
bool cRZWinKeyAccelerator::TranslateKeyToMessage(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                                                 cGZMessage *outMessage)
{
    if (keyCode == kVkShift || keyCode == kVkControl || keyCode == kVkMenu || modifiers == 0xffffffffu) {
        return false;
    }
    uint32_t packedKey =
        ((static_cast<uint32_t>(isKeyDown) ^ 1u) << 28) | ((modifiers & kModifierInputMask) << 16) | keyCode;
    auto it = mAccelerators.find(packedKey);
    if (it == mAccelerators.end()) {
        return false;
    }
    *outMessage = it->second;
    return true;
}

// 0x96f252
bool cRZWinKeyAccelerator::TranslateKeyToMessageId(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                                                   uint32_t *outMessageId)
{
    cGZMessage message{};
    if (!TranslateKeyToMessage(keyCode, modifiers, isKeyDown, &message)) {
        return false;
    }
    *outMessageId = message.mId;
    return true;
}

// 0x96f222
bool cRZWinKeyAccelerator::TranslateMessageToMessage(const WindowMessage &inMessage, cGZMessage *outMessage)
{
    if (inMessage.id != WindowMessage::kKeyDown && inMessage.id != WindowMessage::kKeyUp) {
        return false;
    }
    return TranslateKeyToMessage(static_cast<uint32_t>(inMessage.param1),
                                 static_cast<uint32_t>(inMessage.param2),
                                 inMessage.id == WindowMessage::kKeyDown, outMessage);
}

// 0x96f1ec
bool cRZWinKeyAccelerator::TranslateMessageToMessageId(const WindowMessage &inMessage, uint32_t *outMessageId)
{
    cGZMessage message{};
    if (!TranslateMessageToMessage(inMessage, &message)) {
        return false;
    }
    *outMessageId = message.mId;
    return true;
}

// 0x96efe8
uint32_t cRZWinKeyAccelerator::GetKeysForMessage(uint32_t messageId, uint32_t *outKeys, uint32_t *inOutCount)
{
    uint32_t capacity = *inOutCount;
    *inOutCount = 0;
    uint32_t total = 0;
    for (const auto &entry : mAccelerators) {
        if (entry.second.mId == messageId) {
            ++total;
            if (*inOutCount < capacity) {
                outKeys[*inOutCount] = entry.first;
                ++(*inOutCount);
            }
        }
    }
    return total;
}

// 0x96f0d7
bool cRZWinKeyAccelerator::ProcessKeyMessage(const WindowMessage &inMessage)
{
    cGZMessage message{};
    if (!TranslateMessageToMessage(inMessage, &message)) {
        return false;
    }
    if (mMessageServer != nullptr) {
        mMessageServer->MessageSend(&message);
    }
    return true;
}
