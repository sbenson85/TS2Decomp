// cGZUIScriptService in the standalone shape (lane KS). Built for size, as the game's (0x85b2df..0x85bf91 are packed).
#include "gz/cGZUIScriptService.h"
#include "gz/cGZScriptTerp.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWin.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <new>
#include <string>

namespace {

constexpr uint32_t kScriptObjectIid = cIGZLegacyControlWindow::kIID; // 0x9a4527cb
constexpr uint32_t kCompilerIid = cIGZScriptableControl::kIID;       // 0x1a356083
constexpr uint32_t kScriptObjectClass = 0xfa450242;
constexpr uint32_t kInterpreterClass = cGZScriptVocab::kClassId, kInterpreterIid = cIGZScriptVocab::kIID;
constexpr uint32_t kResultClass = cGZScriptableControlSet::kClassId, kResultIid = cIGZScriptableControlSet::kIID;
constexpr uint32_t kResourceManagerId = 0x056b906e, kResourceManagerIid = 0x656b8efc;
constexpr const char *kInstanceFormat = "0x%.4u%.4u"; // 0xe48144: resolution-specific resource group id from width/height
constexpr uint32_t kTextSourceType = 0x800e;          // cIGZVariant RZChar array

// A result tested in al (the original's `test al, al` on a slot it declares as a byte).
bool Byte(uint32_t value) { return static_cast<uint8_t>(value) != 0; }


// The names ReadScriptNode gives the script node's first vocabulary (lane MC), in the original's order:
// internal script markup and tag tokens before and after the target is set.
struct ScriptName {
    const char *text;
    uint32_t id;
};
constexpr ScriptName kMarkupNames[] = {
    {"_null", 0},       // 0xe480dc
    {"_children", 1},   // 0xe480e4
    {"_/children", 2},  // 0xe480f0
    {"_define", 3},     // 0xe480fc
    {"_name", 4},       // 0xe48104
    {"_val", 5},        // 0xe4810c
};
constexpr ScriptName kTagNames[] = {
    {"none", 0},              // 0xdad360
    {"children", 1},          // 0xdd4168
    {"/children", 2},         // 0xe48114
    {"define", 3},            // 0xe48120
    {"name", 4},              // 0xdcac08
    {"val", 5},               // 0xe48128
    {"LEGACY", 0xfa450242},   // 0xe4812c: the legacy control's class
    {"comic9", 0x12},         // 0xe48134
    {"comic10", 0x13},        // 0xe4813c
};

void ReleaseAndClear(cIGZUnknown *&p)
{
    if (p) {
        p->Release();
        p = nullptr;
    }
}

// The persist resource manager as the getter 0x20db69 fetches it (the service object's slot 5), released at scope end
// (0x1466e0).
struct ResourceManagerRef {
    void *p = nullptr;
    ResourceManagerRef()
    {
        if (cIGZFrameWork *const service = RZFramework()) service->GetSystemService(kResourceManagerId, kResourceManagerIid, &p);
    }
    ResourceManagerRef(const ResourceManagerRef &) = delete;
    ResourceManagerRef &operator=(const ResourceManagerRef &) = delete;
    ~ResourceManagerRef()
    {
        if (p) static_cast<cIGZUnknown *>(p)->Release();
    }
};

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cGZUIScriptService::cGZUIScriptService() : rz::cRZSystemService(kServiceId, kPriority) {}

// 0x85b434: Shutdown first (non-virtually); the pending list is empty after it.
cGZUIScriptService::~cGZUIScriptService() noexcept { cGZUIScriptService::Shutdown(); }

cIGZUIScriptService *__cdecl cGZUIScriptService::Create()
{
    return new cGZUIScriptService;
}

// ---- cIGZUnknown -----------------------------------------------------------------------------------------------------

// 0x85b818: no null check of ppv; the faces by id, the rest cRZSystemService's.
bool cGZUIScriptService::QueryInterface(uint32_t riid, void **ppv)
{
    switch (riid) {
    case 1:
    case cIGZUIScriptService::kIID: *ppv = static_cast<cIGZUIScriptService *>(this); break;
    case cIGZScriptTarget::kIID: *ppv = static_cast<cIGZScriptTarget *>(this); break;
    case cIGZScriptInterpretingTarget::kIID: *ppv = static_cast<cIGZScriptInterpretingTarget *>(this); break;
    case cIGZScriptCompilingTarget::kIID: *ppv = static_cast<cIGZScriptCompilingTarget *>(this); break;
    case cIGZUILegacyScriptService::kIID: *ppv = static_cast<cIGZUILegacyScriptService *>(this); break;
    default: return rz::cRZSystemService::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

uint32_t cGZUIScriptService::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cGZUIScriptService::Release() { return rz::cRZSystemService::Release(); }

// ---- the pending stack -----------------------------------------------------------------------------------------------

// 0x85b7f1
bool cGZUIScriptService::PushCurrent()
{
    if (mCurrent) {
        mCurrent->AddRef();
        mPending.push_front(mCurrent);
        mCurrent = nullptr;
    }
    return true;
}

// 0x85b7c9
bool cGZUIScriptService::PopPending()
{
    if (mPending.empty()) return false;
    mPending.front()->Release();
    mPending.pop_front();
    return true;
}

// 0x85bf7f
cIGZUnknown *cGZUIScriptService::PeekPending() const { return mPending.empty() ? nullptr : mPending.front(); }

// ---- cIGZUIScriptService ---------------------------------------------------------------------------------------------

bool cGZUIScriptService::QueryScriptObject(const cGZUIScriptKey *key, cIGZUnknown *loadArg, uint32_t objectArg,
                                           uint32_t iid, void **out)
{
    cIGZUnknown *const object = GetScriptObject(key, loadArg, objectArg);
    if (!object) return false;
    const bool found = object->QueryInterface(iid, out);
    object->Release();
    return found;
}

// 0x85b581. The group (+0x04) is replaced with the resolution-formatted id "<width><height>" when the resource
// manager's TestForKey (slot 15) accepts the key with it; otherwise the caller's group is kept.
cIGZUnknown *cGZUIScriptService::GetScriptObject(const cGZUIScriptKey *key, cIGZUnknown *loadArg, uint32_t objectArg)
{
    cIGZUnknown *result = nullptr;
    cGZUIScriptKey local = *key;
    ResourceManagerRef manager;
    if (manager.p) {
        ServiceQueryHolder query;
        query.QueryWithIdsA();
        if (query.mObject) {
            auto *const winMgr = static_cast<cIGZWinMgr *>(query.mObject);
            if (auto *const mainWin = static_cast<cIGZWin *>(winMgr->GetMainWindow())) {
                const uint32_t width = static_cast<uint32_t>(mainWin->GetWidth());
                const uint32_t height = static_cast<uint32_t>(mainWin->GetHeight());
                char text[40];
                std::snprintf(text, sizeof(text), kInstanceFormat, width, height); // at most 22 characters
                local.group = hexparse::ParseHex32(text);
                if (!static_cast<cIGZPersistResourceManager *>(manager.p)->TestForKey(local))
                    local.group = key->group;
            }
            winMgr->Release();
        }
    }
    static_cast<cIGZUILegacyScriptService *>(this)->PushNewScript(loadArg);
    auto *const script = static_cast<cIGZScriptableControlSet *>(CompileNode(&local));
    if (script) {
        if (cIGZScriptableControl *const object = script->FindById(objectArg)) {
            cIGZLegacyControlWindow *scriptObject = nullptr;
            if (object->QueryInterface(kScriptObjectIid, reinterpret_cast<void **>(&scriptObject))) {
                result = scriptObject->GetWindow();
                if (result) result->AddRef();
                scriptObject->Release();
            }
        }
        script->SetOwnsWindows(false);
        script->Release();
    }
    return result;
}

// 0x85b776 / 0x85b704 / 0x85b73d: the node's RunText / RunFile / RunResource (slots 6 / 7 / 8) with this service's +8
// face as its target first.
cIGZUnknown *cGZUIScriptService::RunNode6(void *arg)
{
    if (ReadScriptNode()) {
        auto *const node = static_cast<cIGZScriptTerp *>(mScriptNode);
        node->SetTarget(static_cast<cIGZScriptTarget *>(this));
        node->RunText(*static_cast<const cIGZString *>(arg));
    }
    cIGZUnknown *const result = mResult;
    mResult = nullptr;
    return result;
}

cIGZUnknown *cGZUIScriptService::RunNode7(void *arg)
{
    if (ReadScriptNode()) {
        auto *const node = static_cast<cIGZScriptTerp *>(mScriptNode);
        node->SetTarget(static_cast<cIGZScriptTarget *>(this));
        node->RunFile(*static_cast<const cIGZString *>(arg));
    }
    cIGZUnknown *const result = mResult;
    mResult = nullptr;
    return result;
}

cIGZUnknown *cGZUIScriptService::CompileNode(void *arg)
{
    if (ReadScriptNode()) {
        auto *const node = static_cast<cIGZScriptTerp *>(mScriptNode);
        node->SetTarget(static_cast<cIGZScriptTarget *>(this));
        node->RunResource(arg);
    }
    cIGZUnknown *const result = mResult;
    mResult = nullptr;
    return result;
}

// 0x85b7af
cIGZUnknown *cGZUIScriptService::GetScriptNode()
{
    ReadScriptNode();
    return mScriptNode;
}

cIGZUnknown *cGZUIScriptService::GetContext() { return mContext; }

// 0x85bbaf: counts the new one before releasing the old one.
void cGZUIScriptService::SetContext(cIGZUnknown *context)
{
    if (context == mContext) return;
    if (context) context->AddRef();
    if (mContext) mContext->Release();
    mContext = context;
}

// 0x85bc39 (lane MC)
bool cGZUIScriptService::ReadScriptNode()
{
    if (!mScriptNode &&
        Byte(GZCOM()->GetClassObject(cGZScriptTerp::kClassId, cIGZScriptTerp::kIID, reinterpret_cast<void **>(&mScriptNode)))) {
        auto *const node = static_cast<cIGZScriptTerp *>(mScriptNode);
        for (const ScriptName &name : kMarkupNames) {
            cRZString text;
            text.FromChar(name.text);
            node->AddId(*text.AsInterface(), name.id);
        }
        mSharedInterpreter = true;
        node->SetTarget(static_cast<cIGZScriptTarget *>(this));
        for (const ScriptName &name : kTagNames) {
            cRZString text;
            text.FromChar(name.text);
            node->AddId(*text.AsInterface(), name.id);
        }
        mSharedInterpreter = false;
    }
    return mScriptNode != nullptr;
}

// ---- cIGZUILegacyScriptService ---------------------------------------------------------------------------------------

// 0x85bb0c
bool cGZUIScriptService::PushNewScript(cIGZUnknown *window)
{
    cIGZUnknown *script = nullptr;
    if (Byte(GZCOM()->GetClassObject(kScriptObjectClass, kCompilerIid, reinterpret_cast<void **>(&script)))) {
        cIGZLegacyControlWindow *object = nullptr;
        if (script->QueryInterface(kScriptObjectIid, reinterpret_cast<void **>(&object))) {
            object->SetWindow(window);
            object->Release();
        }
        mCurrent = script;
        PushCurrent();
        script->Release();
    }
    return true;
}

// 0x85bb82: releases the old one before counting the new one.
bool cGZUIScriptService::SetCompilerArgument(cIGZUnknown *object)
{
    cIGZUnknown *const old = mCompilerArgument;
    if (object != old) {
        if (old) old->Release();
        mCompilerArgument = object;
        if (object) object->AddRef();
    }
    return true;
}

// ---- cIGZScriptTarget ------------------------------------------------------------------------------------------------

// 0x85b8ff: the interpreter (unless shared) handed to the host's slot 13, and the result object made. The class objects
// are written over the fields without releasing what they held (as the original).
bool cGZUIScriptService::Attach(void *host)
{
    if (!mSharedInterpreter) {
        if (Byte(GZCOM()->GetClassObject(kInterpreterClass, kInterpreterIid, reinterpret_cast<void **>(&mInterpreter))))
            static_cast<cIGZScriptTerp *>(host)->PushVocab(static_cast<cIGZScriptVocab *>(mInterpreter));
    }
    return Byte(GZCOM()->GetClassObject(kResultClass, kResultIid, reinterpret_cast<void **>(&mResult)));
}

// 0x85b956. Unless `keep`: the result and the compiler dropped, a compile in progress ended (the host's slot 14). Unless
// the interpreter is shared: the host's slot 14, the interpreter released (unchecked), the pending stack emptied.
bool cGZUIScriptService::Detach(void *host, bool keep)
{
    if (!keep) {
        ReleaseAndClear(mResult);
        ReleaseAndClear(mCompiler);
        if (mCompiling) {
            static_cast<cIGZScriptTerp *>(host)->PopVocab();
            mCompiling = false;
        }
    }
    if (mSharedInterpreter) return true;
    static_cast<cIGZScriptTerp *>(host)->PopVocab();
    mInterpreter->Release(); // ORIGINAL-BUG: unchecked (a Detach without an Attach that made the interpreter)
    mInterpreter = nullptr;
    while (PopPending()) {
    }
    mCurrent = nullptr;
    return true;
}

bool cGZUIScriptService::OnText(void *, cIGZString *) { return true; }

// ---- cIGZScriptInterpretingTarget ------------------------------------------------------------------------------------

// 0x85b4e1: the compiler of `classId` made (the old one released), given the compiler argument through its script-object
// face's slot 6, the top pending object (slot 9), made current, and the target told its slot 4 (slot 13).
bool cGZUIScriptService::BeginCompile(void *target, uint32_t classId)
{
    mCompilerClass = classId;
    ReleaseAndClear(mCompiler);
    if (!Byte(GZCOM()->GetClassObject(classId, kCompilerIid, reinterpret_cast<void **>(&mCompiler)))) return false;
    cIGZLegacyControlWindow *object = nullptr;
    if (mCompiler->QueryInterface(kScriptObjectIid, reinterpret_cast<void **>(&object))) {
        object->SetWinProc(mCompilerArgument);
        object->Release();
    }
    auto *const control = static_cast<cIGZScriptableControl *>(mCompiler);
    control->SetParent(PeekPending());
    mCurrent = mCompiler;
    static_cast<cIGZScriptTerp *>(target)->PushVocab(static_cast<cIGZScriptVocab *>(control->GetVocab()));
    mCompiling = true;
    return true;
}

// 0x85b6e8
bool cGZUIScriptService::EndCompile(void *target, uint32_t)
{
    if (mCompiling) {
        static_cast<cIGZScriptTerp *>(target)->PopVocab();
        mCompiling = false;
    }
    return true;
}

bool cGZUIScriptService::OnAttribute(void *, uint32_t, cIGZUnknown *) { return true; }

// ---- cIGZScriptCompilingTarget ---------------------------------------------------------------------------------------

// 0x85b9ed. With a compiler and a result: the compiler's slot 3 gets `data`, the result's slot 4 the compiler, which is
// dropped. Otherwise by `event`: 1 the current object pushed, 2 the top popped (the next one current), 3 `data` the
// argument list: the last source (kind 4) whose slot 3 is 0x800e writes its text (slot 56) for the compiler's slot 11,
// and the last value (kind 5) goes with it to slot 10. Other events answer false.
bool cGZUIScriptService::OnCompile(void *compiler, int32_t event, void *data)
{
    if (mCompiler && mResult) {
        auto *const control = static_cast<cIGZScriptableControl *>(mCompiler);
        control->Create(static_cast<cGZScriptAttributes *>(data));
        static_cast<cIGZScriptableControlSet *>(mResult)->Add(control);
        ReleaseAndClear(mCompiler);
        return true;
    }
    switch (event) {
    case 1:
        if (mCurrent) {
            PushCurrent();
            mCurrent = nullptr;
        }
        break;
    case 2:
        PopPending();
        mCurrent = PeekPending();
        break;
    case 3: {
        const auto &args = *static_cast<const cGZUIScriptArgs *>(data);
        cIGZUnknown *source = nullptr;
        cIGZUnknown *value = nullptr;
        for (const auto &arg : args) {
            if (arg.first == 4)
                source = arg.second;
            else if (arg.first == 5)
                value = arg.second;
        }
        auto *const variant = static_cast<cIGZVariant *>(source);
        if (variant && variant->GetType() == kTextSourceType) {
            cRZString text;
            variant->GetValString(*text.AsInterface(), 0u, ' ');
            auto *const terp = static_cast<cIGZScriptTerp *>(compiler);
            terp->Remove(*text.AsInterface());
            if (value) terp->AddObject(*text.AsInterface(), value);
        }
        break;
    }
    default: return false;
    }
    return true;
}

// ---- cIGZSystemService -----------------------------------------------------------------------------------------------

// 0x85b7bc
bool cGZUIScriptService::Init()
{
    if (!mInitialized) mInitialized = true;
    return true;
}

// 0x85bbdb: the node, the result, the compiler and the context released, the pending stack emptied.
bool cGZUIScriptService::Shutdown()
{
    if (mInitialized) {
        ReleaseAndClear(mScriptNode);
        ReleaseAndClear(mResult);
        ReleaseAndClear(mCompiler);
        ReleaseAndClear(mContext);
        while (PopPending()) {
        }
        mInitialized = false;
    }
    return true;
}
