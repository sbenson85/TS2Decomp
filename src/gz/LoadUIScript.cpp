// LoadUIScript and its window helpers (lane MD, foundations F5b): src/gz/LoadUIScript.h. Built for speed, as the game's.
#include "gz/LoadUIScript.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZPropertyManager.h"        // cGZPropertyManagerString, cIGZPropertyManagerString
#include "gz/cGZPropertySet.h"            // gzany:: type ids
#include "gz/cGZScriptableControlSet.h"   // cIGZScriptableControlSet
#include "gz/cGZUIScriptService.h"        // cIGZUIScriptService, cIGZUILegacyScriptService
#include "gz/cGZWin.h"                    // cGZWin::kFlag*
#include "gz/cGZWinMgrW32.h"              // cIGZWinMgr
#include "gz/cIBaseParser.h"              // nGZCommandParser::cIBaseParser
#include "gz/cIGZAny.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSCheatSystem.h"
#include "misc/HexParse.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/cRZIniFile.h"       // rzini::TrimBoth
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"

#include <cstdio>
#include <new>
#include <string>
#include <vector>

// The thread-safe statics helpers of our CRT, used on the game's guard (as src/rz/COMDirectors.cpp).
extern "C" void __cdecl _Init_thread_header(int *target) noexcept;
extern "C" __declspec(thread) int _Init_thread_epoch; // our CRT's statics epoch, not the image's TLS block (docs/standalone-shape.md, "Owned statics")
extern "C" void __cdecl _Init_thread_footer(int *target) noexcept;
extern "C" void __cdecl _Init_thread_abort(int *target) noexcept;

namespace {

// ---- the script ----
constexpr uint32_t kScriptGroup = 0xa99d8a11;
constexpr char kScreenGroupFormat[] = "0x%.4u%.4u";
constexpr uint32_t kMinimumWidth = 0x400;
constexpr uint32_t kMinimumHeight = 0x300;
constexpr uint32_t kFallbackWidth = 800;
constexpr uint32_t kFallbackHeight = 600;

// ---- window properties ----
constexpr uint32_t kAnnounceProperty = 0x30000ef;
constexpr uint32_t kVisibleCondition = 0x30000f0;
constexpr uint32_t kEnabledCondition = 0x30000f1;
constexpr uint32_t kShownCondition = 0x30000f2;
constexpr uint32_t kNotifyProperty = 0x30000f3;

// ---- scrollbars ----
constexpr uint32_t kFirstScrollbarId = 0;
constexpr uint32_t kSecondScrollbarId = 1;
constexpr uint32_t kVertical = 1;

// ---- messages ----
constexpr uint32_t kAskConditionMessage = 0x8e9dce8e;
constexpr uint32_t kNotifyMessage = 0x0f70f296;
constexpr uint32_t kAnnounceMessage = 0x0e9dd622;

// ---- condition text ----
constexpr char kTermSeparator = ' ';
constexpr char kNotEqualText[] = "!=";
constexpr char kEqualText[] = "=";
constexpr char kNotEqualMark = '!';
constexpr char kEqualMark = '=';
constexpr char kAndText[] = "and";
constexpr char kOrText[] = "or";
constexpr char kValueSeparator = ' ';

cIGZWin *Win(cIGZUnknown *window) { return static_cast<cIGZWin *>(window); }

// The cached message server (0x9c5a89, cell 0x10f519c).
ifaces::cIGZMessageServer *MessageServer()
{
    return As<ifaces::cIGZMessageServer>(GetCachedMessageServer());
}

// The cached cheat system (0xb38f10, cell 0x10faf68). Its GetCommandParser returns the command parser (cIBaseParser)
// used to parse typed setting values (EvalBool, EvalFloat, EvalInt, EvalUint).
ifaces::cITSCheatSystem *Console()
{
    return As<ifaces::cITSCheatSystem>(GetCachedCheatSystem());
}

nGZCommandParser::cIBaseParser *Parser(ifaces::cITSCheatSystem *console)
{
    return As<nGZCommandParser::cIBaseParser>(console->GetCommandParser());
}

const cIGZAny *ReadSetting(cIGZPropertyManagerString *settings, const char *name)
{
    GZServiceString key(name);
    return static_cast<const cIGZAny *>(settings->GetPropertySet()->GetProperty(&key));
}

// A heap string of the game's class (refcount 0) holding a copy of `text`; null when the allocation fails.
cIGZString *NewString(const cRZString &text)
{
    auto *memory = static_cast<cRZString *>(::operator new(sizeof(cRZString), std::nothrow));
    return memory ? memory->Construct(text, 0, 0xffffffffu)->AsInterface() : nullptr;
}

// The cRZString helper 0x1ad622's split (as src/ts/DynamicLibraryList.size.cpp): the text before the first `delimiter`
// into `head`, removed from `text` with the delimiter; without one, all of `text` moves to `head` (head cleared, then
// the two swapped).
void SplitAt(std::string &text, char delimiter, std::string &head)
{
    const size_t at = text.find(delimiter);
    if (at == std::string::npos) {
        head.erase(0);
        text.swap(head);
        return;
    }
    head.assign(text, 0, at);
    text.erase(0, at + 1);
}

// A standard message from RZMemory (0x2c bytes, constructed; operator new is noexcept). Counted when allocated and
// released at scope exit; callers dereference m directly (a failed allocation faults on the first call, matching the
// original at 0xb41f95..0xb41fb8).
struct Message {
    cIGZMessage2Standard *m = nullptr;
    Message()
    {
        m = new cRZMessage2Standard;
        if (m) m->AddRef();
    }
    ~Message()
    {
        if (m) m->Release();
    }
    Message(const Message &) = delete;
    Message &operator=(const Message &) = delete;
};

// A counted local released (when set) at the end of its scope.
template <class T> struct Held {
    T *p = nullptr;
    Held() = default;
    explicit Held(T *object) : p(object) {}
    ~Held() { Clear(); }
    void Clear()
    {
        if (T *old = p) {
            p = nullptr;
            old->Release();
        }
    }
    bool Query(cIGZUnknown *source, uint32_t iid)
    {
        void *raw = nullptr;
        const bool ok = source->QueryInterface(iid, &raw);
        p = static_cast<T *>(raw);
        return ok;
    }
    bool AcquireService(uint32_t serviceId, uint32_t iid)
    {
        cIGZFrameWork *framework = RZFramework();
        if (!framework) return false;
        void *raw = nullptr;
        const bool ok = framework->GetSystemService(serviceId, iid, &raw);
        p = static_cast<T *>(raw);
        return ok;
    }
    bool ReadProperty(cIGZUnknown *window, uint32_t propertyId)
    {
        return Win(window)->GetProperty(propertyId, &p);
    }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
};

// The settings manager, a function-local static of the game's (cell 0x10fb348 and guard 0x10fb34c as owned statics,
// the thread's epoch our CRT's): asked of the framework once (the reference handed back at once, so the static holds
// none).
cIGZPropertyManagerString *Settings()
{
    int &guard = ts2_rva_10fb34c;
    cIGZPropertyManagerString *&settings = ts2_rva_10fb348;
    if (guard > _Init_thread_epoch) {
        _Init_thread_header(&guard);
        if (guard == -1) {
            try {
                Held<cIGZPropertyManagerString> service;
                service.AcquireService(cGZPropertyManagerString::kServiceId, cIGZPropertyManagerString::kIid);
                settings = service.p;
            } catch (...) {
                _Init_thread_abort(&guard);
                throw;
            }
            _Init_thread_footer(&guard);
        }
    }
    return settings;
}

// One term "name=value" (or "!=") against a setting: the value parsed as the setting's type and compared. False in
// `known` for a type it cannot compare.
bool CompareSetting(const cIGZAny *setting, const cRZString &value, ifaces::cITSCheatSystem *console, bool *known)
{
    *known = true;
    switch (setting->GetType()) {
    case gzany::kTypeString: {
        cIGZString *text = static_cast<const gz::AnyString *>(setting)->mString;
        const uint32_t length = text->Strlen();
        cRZString copy(text->Data(), length);
        return value.IsEqual(*copy.AsInterface(), false);
    }
    case gzany::kTypeSint32:
        return Parser(console)->EvalInt(value.ToChar()) == static_cast<const gz::AnySint32 *>(setting)->mValue;
    case gzany::kTypeUint32:
        return Parser(console)->EvalUint(value.ToChar()) == static_cast<const gz::AnyUint32 *>(setting)->mValue;
    case gzany::kTypeBoolean:
        return uint8_t(Parser(console)->EvalBool(value.ToChar())) ==
               static_cast<const gz::AnyBoolean *>(setting)->mValue;
    case gzany::kTypeFloat32:
        return Parser(console)->EvalFloat(value.ToChar()) == static_cast<const gz::AnyFloat32 *>(setting)->mValue;
    default:
        *known = false;
        return false;
    }
}

// One term whose name is no setting: asked of the message server (the name as the message's string, the value as its
// object; the answer is data 1). False in `sent` when the server refuses the message; no server answers false.
bool AskServer(const cRZString &name, const cRZString &value, bool *sent)
{
    *sent = true;
    if (!MessageServer()) return false;
    Message message;
    message.m->SetType(kAskConditionMessage);
    message.m->SetData1(0);
    message.m->SetString(NewString(name));
    message.m->SetIGZUnknown(NewString(value));
    if (!MessageServer()->MessageSend(message.m)) {
        *sent = false;
        return false;
    }
    return message.m->GetData1() != 0;
}

// The condition text evaluated into *out (EvaluateWindowCondition after the property was found).
bool EvaluateText(ifaces::cIGZVariant *property, uint8_t *out)
{
    cRZString text;
    property->TextOf(text.AsInterface(), 0, kValueSeparator);
    ifaces::cITSCheatSystem *const console = Console();
    cIGZPropertyManagerString *const settings = Settings();
    if (!console || !settings) return false;

    std::vector<std::string> terms;
    while (!text.mString.empty()) {
        std::string term;
        SplitAt(text.mString, kTermSeparator, term);
        terms.push_back(std::move(term));
    }

    cRZString joiner;
    for (const std::string &term : terms) {
        cRZString value(term);
        cRZString name;
        bool negate = false;
        if (value.mString.find(kNotEqualText, 0) != std::string::npos) {
            negate = true;
            SplitAt(value.mString, kNotEqualMark, name.mString);
            value.Erase(0, 1); // the '=' after the '!'
        } else if (value.mString.find(kEqualText, 0) != std::string::npos) {
            SplitAt(value.mString, kEqualMark, name.mString);
        } else {
            joiner.mString.assign(value.mString.data(), value.mString.size());
            rzini::TrimBoth(joiner);
            continue;
        }
        rzini::TrimBoth(name);
        rzini::TrimBoth(value);

        bool equal = false;
        bool known = false;
        {
            GZServiceString key(name.ToChar());
            known = settings->GetPropertySet()->HasProperty(&key);
        }
        if (known) {
            const cIGZAny *setting = ReadSetting(settings, name.ToChar());
            equal = CompareSetting(setting, value, console, &known);
            if (!known) return false;
        } else {
            bool sent = true;
            equal = AskServer(name, value, &sent);
            if (!sent) return false;
        }
        const uint8_t result = negate ? !equal : equal;
        if (joiner.mString.empty())
            *out = result;
        else if (joiner.IsEqual(kAndText, false))
            *out &= result;
        else if (joiner.IsEqual(kOrText, false))
            *out |= result;
        else
            return false;
    }
    return true;
}

// Sends the window's notify text (message kNotifyMessage: the text as the message's string, the window as its object).
void SendNotify(ifaces::cIGZVariant *property, cIGZUnknown *window)
{
    cRZString text;
    property->TextOf(text.AsInterface(), 0, kValueSeparator);
    Message message;
    message.m->SetType(kNotifyMessage);
    message.m->SetString(NewString(text));
    message.m->SetIGZUnknown(window);
    MessageServer()->MessageSend(message.m);
}

// A text edit's two scrollbars (ids 0 and 1 under its window) attached by their orientation: vertical via
// SetExternalVScrollbar, horizontal via SetExternalHScrollbar.
void AttachScrollbars(cIGZWinTextEdit *textEdit)
{
    Held<cIGZWinScrollbar2> scrollbar;
    for (uint32_t id = kFirstScrollbarId; id <= kSecondScrollbarId; ++id) {
        auto *window = As<ifaces::cIGZWin>(textEdit->GetWindow());
        scrollbar.Clear();
        void *raw = nullptr;
        const bool ok = window->GetChildInterface(id, cIGZWinScrollbar2::kIID, &raw);
        scrollbar.p = static_cast<cIGZWinScrollbar2 *>(raw);
        if (!ok) continue;
        uint32_t orientation = 0;
        if (!scrollbar.p->GetVertical(&orientation)) continue;
        if (orientation == kVertical)
            textEdit->SetExternalVScrollbar(scrollbar.p);
        else
            textEdit->SetExternalHScrollbar(scrollbar.p);
    }
}

// A script window made ready for the UI by its kind: a generic window clears kFlagDefaultKeys; a button's window clears
// kFlagCanFocus; a text edit attaches its scrollbars. Returns the cIGZWinGen face (counted) so LoadUIScript keeps it
// alive across condition evaluation and announce, matching the original's release order (0xb42001).
cIGZWinGen *PrepareWindow(cIGZUnknown *window)
{
    void *rawGen = nullptr;
    const bool isGen = window->QueryInterface(cIGZWinGen::kIID, &rawGen);
    auto *gen = static_cast<cIGZWinGen *>(rawGen);
    if (isGen) {
        gen->SetGenFlag(cIGZWinGen::kFlagDefaultKeys, false);
        return gen;
    }
    Held<cIGZWinBtn> button;
    if (button.Query(window, cIGZWinBtn::kIID)) {
        button.p->GetWindow()->SetFlag(cGZWin::kFlagCanFocus, 0);
        return nullptr;
    }
    Held<cIGZWinTextEdit> textEdit;
    if (textEdit.Query(window, cIGZWinTextEdit::kIID)) AttachScrollbars(textEdit.p);
    return nullptr;
}

} // namespace

bool __cdecl EvaluateWindowCondition(uint32_t propertyId, cIGZUnknown *window, uint8_t *out)
{
    if (!window) return false;
    Held<ifaces::cIGZVariant> property;
    if (!property.ReadProperty(window, propertyId)) return false;
    return EvaluateText(property.p, out);
}

bool __cdecl ApplyScriptConditions(cIGZUnknown *window)
{
    if (!window) return false;
    bool applied = false;
    uint8_t condition = 0;
    if (EvaluateWindowCondition(kVisibleCondition, window, &condition)) {
        Win(window)->SetFlag(cGZWin::kFlagVisible, condition);
        applied = true;
    }
    if (EvaluateWindowCondition(kEnabledCondition, window, &condition)) {
        Win(window)->SetFlag(cGZWin::kFlagEnabled, condition);
        applied = true;
    }
    Held<ifaces::cIGZVariant> notify;
    if (notify.ReadProperty(window, kNotifyProperty)) {
        applied = true;
        SendNotify(notify.p, window);
    }
    return applied;
}

void __cdecl UpdateScriptScreenSize()
{
    Held<cIGZWinMgr> manager;
    manager.AcquireService(cGZWinMgrW32::kServiceId, cIGZWinMgr::kIid);
    if (!manager.p) return;
    cIGZWin *main = Win(manager.p->GetMainWindow());
    if (!main) return;
    uint32_t &width = ts2_rva_10fb340;
    uint32_t &height = ts2_rva_10fb344;
    // Unsigned compare matches original 0xb42a1d/0xb42a32 (negative sizes wrap above the minimum).
    width = uint32_t(main->GetWidth());
    height = uint32_t(main->GetHeight());
    if (width < kMinimumWidth || height < kMinimumHeight) {
        width = kFallbackWidth;
        height = kFallbackHeight;
    }
}

bool __cdecl LoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *winProc,
                          cIGZScriptableControlSet **out, bool screenSized)
{
    Held<cIGZUIScriptService> service;
    service.AcquireService(cGZUIScriptService::kServiceId, cIGZUIScriptService::kIID);
    if (!service.p) return false;
    Held<cIGZUILegacyScriptService> legacy;
    if (!legacy.Query(service.p, cIGZUILegacyScriptService::kIID)) return false;
    legacy.p->PushNewScript(scriptArg);
    legacy.p->SetCompilerArgument(nullptr);

    cGZPersistResourceKey key = {0, kScriptGroup, instance, 0};
    if (screenSized) {
        Held<ifaces::cIGZPersistResourceManager> manager;
        manager.AcquireService(kPersistResourceManagerService, kPersistResourceManagerIid);
        if (manager.p) {
            const uint32_t &width = ts2_rva_10fb340;
            const uint32_t &height = ts2_rva_10fb344;
            if (!height || !width) UpdateScriptScreenSize();
            char text[0x48];
            std::snprintf(text, sizeof(text), kScreenGroupFormat, width, height);
            key.group = hexparse::ParseHex32(text);
            if (!manager.p->TestForKey(&key)) key.group = kScriptGroup;
        }
    }

    auto *set = static_cast<cIGZScriptableControlSet *>(service.p->CompileNode(&key));
    if (!set) return false;

    std::vector<cIGZUnknown *> heldBack; // counted
    const uint32_t count = set->GetCount();
    for (uint32_t i = 0; i < count; ++i) {
        // GetWindowAt returns an uncounted pointer; AddRef pairs with Held's Release at the end of the iteration.
        Held<cIGZUnknown> window(set->GetWindowAt(i));
        if (!window.p) continue;
        window.p->AddRef();
        Held<cIGZWinGen> gen(PrepareWindow(window.p));
        uint8_t shown = 0;
        if (EvaluateWindowCondition(kShownCondition, window.p, &shown) && !shown) {
            window.p->AddRef();
            heldBack.push_back(window.p);
        } else {
            ApplyScriptConditions(window.p);
        }
        if (MessageServer()) {
            Held<ifaces::cIGZVariant> announce;
            if (announce.ReadProperty(window.p, kAnnounceProperty) && announce.p->ValBool()) {
                Message message;
                message.m->SetType(kAnnounceMessage);
                message.m->SetIGZUnknown(window.p);
                MessageServer()->MessagePost(message.m, 0);
            }
        }
    }

    for (cIGZUnknown *window : heldBack) {
        window->AddRef();
        if (Win(window)->GetParent()) Win(window)->GetParent()->DestroyWindow(window);
        window->Release();
    }

    if (winProc) {
        Held<cIGZWinGen> gen;
        if (gen.Query(set->GetWindowAt(0), cIGZWinGen::kIID)) gen.p->SetWinProc(winProc);
    }

    for (cIGZUnknown *window : heldBack) window->Release();
    heldBack.clear();

    if (out) {
        *out = set;
    } else {
        set->SetOwnsWindows(false);
        set->Release();
    }
    return true;
}
