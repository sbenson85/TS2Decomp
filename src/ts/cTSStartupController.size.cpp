#include "ts/cTSStartupController.h"

#include "gz/cGZMessageServer2.h"
#include "ifaces/cITSGameStateController.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"

#include <new>

namespace {

constexpr uint32_t kUnknownId = 1; // cIGZUnknown

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// The three things the start and step messages carry.
struct StepArguments {
    uint32_t startupFlags = 0;
    uint32_t finishedMessage = 0;
    cRZAutoRefCount<cIGZString> text;

    // False when the message lacks one of them.
    bool ReadFrom(cIGZMessage2Standard &message)
    {
        if (!message.HasData1() || !message.HasData2() || !message.HasString()) return false;
        startupFlags = message.GetData1();
        finishedMessage = message.GetData2();
        message.GetString(cRZString::kGZIID_cIGZString, text.AsPPVoid());
        return true;
    }
};

} // namespace

cTSStartupController::cTSStartupController()
{
    mMessageIds.insert(kMsgStart);
    mMessageIds.insert(kMsgRequestAnswered);
    mMessageIds.insert(kMsgStep);
}

cTSStartupController::~cTSStartupController() noexcept = default;

bool cTSStartupController::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kMessageTarget2Iid && riid != kUnknownId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSStartupController::AddRef() { return ++mRefCount; }

uint32_t cTSStartupController::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) delete this;
    return refs;
}

bool cTSStartupController::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSStartupController::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

bool cTSStartupController::DoMessage(void *message)
{
    if (message == nullptr) return false;
    auto *received = static_cast<cIGZMessage2 *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!received->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;

    StepArguments arguments;
    switch (received->GetType()) {
    case kMsgStart:
        if (arguments.ReadFrom(*standard.Get()))
            Start(arguments.startupFlags, arguments.finishedMessage, arguments.text.Get());
        return true;
    case kMsgStep:
        if (arguments.ReadFrom(*standard.Get()))
            Step(arguments.startupFlags, arguments.finishedMessage, arguments.text.Get());
        return true;
    case kMsgRequestAnswered:
        mRequestAnswered = true;
        return true;
    default:
        return false;
    }
}

// Start and Step stay out of line, as in the original, so the tests can stand in for them under DoMessage.
__declspec(noinline) void cTSStartupController::Start(uint32_t startupFlags, uint32_t finishedMessage,
                                                      const cIGZString *text)
{
    mState = kStateBegin;
    mGlobals = TSGlobals();

    cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
    step->SetType(kMsgStep);
    step->SetData1(startupFlags);
    step->SetData2(finishedMessage);
    step->SetString(text);
    MessageServer()->MessagePost(step.Get(), false);
}

__declspec(noinline) void cTSStartupController::Step(uint32_t startupFlags, uint32_t finishedMessage,
                                                     const cIGZString *text)
{
    cRZAutoRefCount<cRZMessage2Standard> next(new cRZMessage2Standard);
    const bool more = StepStateMachine(startupFlags);
    next->SetData1(startupFlags);
    next->SetString(text);
    if (more) {
        next->SetType(kMsgStep);
        next->SetData2(finishedMessage);
    } else {
        next->SetType(finishedMessage);
        next->SetData2(mState == kStateFinished ? 1 : 0);
        mEdithObjectModule = nullptr;
        mGlobals = nullptr;
    }

    auto *gameState = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (gameState != nullptr && gameState->ShouldDeferLoadStep()) {
        cRZAutoRefCount<cRZMessage2Standard> deferred(new cRZMessage2Standard);
        deferred->SetType(kMsgDeferredStep);
        deferred->SetIGZUnknown(next.Get());
        deferred->SetData1(more ? 0 : 1);
        MessageServer()->MessageSend(deferred.Get());
    } else {
        MessageServer()->MessagePost(next.Get(), false);
    }
}

cTSStartupController *__fastcall cTSStartupControllerAdapters::Construct(void *storage, void *)
{
    return ::new (storage) cTSStartupController;
}
