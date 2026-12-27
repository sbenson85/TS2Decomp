// Differential tests for the UI command hierarchy (lane 261219v):
//   - cTSUICommand (src/ui/cTSUICommand.h, clsid 0x0c33b779, 0xa4 bytes; +0 0xdf58ec, +8 0xdf5908)
//   - cTSUICommandTarget (src/ui/cTSUICommandTarget.h, clsid 0x4c3388f0, 0x68 bytes; +0 0xdf5b48, +8 0xdf5b6c)
//   - cTSUICommandTargetWindow (src/ui/cTSUICommandTargetWindow.h, clsid 0x2c3388bb, 0x74 bytes;
//       +0 0xdf5bf4, +8 0xdf5c1c, +0x68 0xdf5c84)
//   - Window search & message helpers: SendWindowMessageValues (0xb6e1f0), FindWindowByCaption (0x73ccff),
//       FindWindowByCaptionVisitor (0x73cd65), FindWindowByIdPath (0x73cdc4), CollectWindowsByIdVisitor (0x73cfde),
//       WindowSearchContext::~WindowSearchContext (0x73ca47).
//
// Standalone shape (docs/standalone-shape.md): our side constructs every class with our constructors/factories and
// dispatches every slot through our compiler-emitted vtables; vtable words are registered via REGISTER_VT_PAIRS and
// compared with vtpair::Same / vtpair::IsTableOf.
//
// Narrowings documented:
//   - cTSUICommand constructor 0x73c49e initializes +0x0c..+0x2c and leaves +0x30 (mRemainingDelayTicks) uninitialised
//     (it is written by SetDelayTicks 0x73c8f7 and ResetDelay 0x73c8a3). Our class zero-initialises mRemainingDelayTicks
//     to avoid UB, so the constructor byte comparison skips the 4 bytes at +0x30.
//   - cTSUICommandTargetWindow has 3 trailing padding bytes at +0x71..+0x73 after bool mResolveWindowCommands (+0x70);
//     constructor comparisons check mResolveWindowCommands (+0x70) and skip unwritten padding.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZFrameWorkStub.h"
#include "ifaces/cIGZWinMgrStub.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICommand.h"
#include "ui/cTSUICommandTarget.h"
#include "ui/cTSUICommandTargetWindow.h"

#include <algorithm>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace tsuicmd_test {

// ---- Vtable pair registration for all 7 faces of the 3 classes ----
const vtpair::Entry kVtPairs[] = {
    {"cTSUICommand+0", cTSUICommand::kOriginalVTable, &cTSUICommand::OwnVTable},
    {"cTSUICommand+8", cTSUICommand::kOriginalCommandVTable, &cTSUICommand::OwnCommandVTable},
    {"cTSUICommandTarget+0", cTSUICommandTarget::kOriginalVTable, &cTSUICommandTarget::OwnVTable},
    {"cTSUICommandTarget+8", cTSUICommandTarget::kOriginalTargetVTable, &cTSUICommandTarget::OwnTargetVTable},
    {"cTSUICommandTargetWindow+0", cTSUICommandTargetWindow::kOriginalVTable, &cTSUICommandTargetWindow::OwnVTable},
    {"cTSUICommandTargetWindow+8", cTSUICommandTargetWindow::kOriginalTargetVTable,
     &cTSUICommandTargetWindow::OwnTargetVTable},
    {"cTSUICommandTargetWindow+68", cTSUICommandTargetWindow::kOriginalTargetWindowVTable,
     &cTSUICommandTargetWindow::OwnTargetWindowVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- Shared heap patches for cross-side allocation/free observation ----
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint8_t *ByteAt(void *p, ptrdiff_t off) { return static_cast<uint8_t *>(p) + off; }

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}

// ---- Deterministic event log for comparing call order and side effects ----
struct EventLog {
    std::vector<std::string> items;
    void Clear() { items.clear(); }
    void Add(std::string s) { items.push_back(std::move(s)); }
};

std::string Fmt(const char *tag, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s(%08x,%08x,%08x,%08x)", tag, a, b, c, d);
    return buf;
}

// ---- Scoped global director / framework override ----
struct DirectorFrameworkScope {
    void *savedDirector = nullptr;
    int32_t savedGuard = 0;
    void *savedFramework = nullptr;
    static inline void *gDirectorVt[16]{};
    static inline cIGZCOM *gCurrentCom = nullptr;

    static cIGZCOM *__fastcall GetComThunk(void *, void *) { return gCurrentCom; }

    explicit DirectorFrameworkScope(cIGZCOM *com, void *framework)
    {
        savedDirector = *GameAddress<void *>(0x10c9390);
        savedGuard = *GameAddress<int32_t>(0x10c93f4);
        savedFramework = *GameAddress<void *>(0x10c9378);
        gCurrentCom = com;
        gDirectorVt[12] = reinterpret_cast<void *>(&GetComThunk);
        *GameAddress<void *>(0x10c9390) = gDirectorVt;
        *GameAddress<int32_t>(0x10c93f4) = INT32_MIN;
        *GameAddress<void *>(0x10c9378) = framework;
    }
    ~DirectorFrameworkScope()
    {
        *GameAddress<void *>(0x10c9390) = savedDirector;
        *GameAddress<int32_t>(0x10c93f4) = savedGuard;
        *GameAddress<void *>(0x10c9378) = savedFramework;
        gCurrentCom = nullptr;
    }
    void SetFramework(void *framework) { *GameAddress<void *>(0x10c9378) = framework; }
};

// ---- Recording fake cITSUICommand ----
class FakeCommand : public cITSUICommand {
public:
    EventLog *log = nullptr;
    uint32_t tag = 0;
    int32_t refs = 0;
    uint32_t categoryId = 0;
    uint32_t commandId = 0;
    uint32_t params[6]{};
    uint32_t delayTicks = 0;
    uint32_t remainingTicks = 0;
    bool overrideTickResult = false;
    bool forcedTickResult = false;
    cRZString name;
    cRZString desc;
    cRZString strParam;
    void *targetObject = nullptr;
    std::vector<cITSUICommand *> subs;

    void Note(const std::string &s)
    {
        if (log) log->Add("cmd#" + std::to_string(tag) + ":" + s);
    }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Note(Fmt("QI", riid));
        if (!out) return false;
        if (riid == 1 || riid == cITSUICommand::kIID) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Note(Fmt("AddRef", static_cast<uint32_t>(refs)));
        return static_cast<uint32_t>(refs);
    }
    uint32_t Release() override
    {
        --refs;
        Note(Fmt("Release", static_cast<uint32_t>(refs)));
        return static_cast<uint32_t>(refs);
    }
    uint32_t GetCategoryId() override { Note("GetCat"); return categoryId; }
    void SetCategoryId(uint32_t v) override { Note(Fmt("SetCat", v)); categoryId = v; }
    uint32_t GetCommandId() override { Note("GetCmdId"); return commandId; }
    void SetCommandId(uint32_t v) override { Note(Fmt("SetCmdId", v)); commandId = v; }
    cIGZString *GetName() override { Note("GetName"); return &name; }
    void SetName(const cIGZString &s) override
    {
        Note(std::string("SetName:") + s.ToChar());
        name = s;
    }
    cIGZString *GetDescription() override { Note("GetDesc"); return &desc; }
    void SetDescription(const cIGZString &s) override
    {
        Note(std::string("SetDesc:") + s.ToChar());
        desc = s;
    }
    uint32_t GetParam1() override { Note("GetP1"); return params[0]; }
    void SetParam1(uint32_t v) override { Note(Fmt("SetP1", v)); params[0] = v; }
    uint32_t GetParam2() override { Note("GetP2"); return params[1]; }
    void SetParam2(uint32_t v) override { Note(Fmt("SetP2", v)); params[1] = v; }
    uint32_t GetParam3() override { Note("GetP3"); return params[2]; }
    void SetParam3(uint32_t v) override { Note(Fmt("SetP3", v)); params[2] = v; }
    uint32_t GetParam4() override { Note("GetP4"); return params[3]; }
    void SetParam4(uint32_t v) override { Note(Fmt("SetP4", v)); params[3] = v; }
    uint32_t GetParam5() override { Note("GetP5"); return params[4]; }
    void SetParam5(uint32_t v) override { Note(Fmt("SetP5", v)); params[4] = v; }
    uint32_t GetParam6() override { Note("GetP6"); return params[5]; }
    void SetParam6(uint32_t v) override { Note(Fmt("SetP6", v)); params[5] = v; }
    cIGZString *GetStringParam() override { Note("GetStr"); return &strParam; }
    void SetStringParam(const cIGZString &s) override
    {
        Note(std::string("SetStr:") + s.ToChar());
        strParam = s;
    }
    void *GetTargetObject() override { Note("GetTarget"); return targetObject; }
    void SetTargetObject(void *p) override
    {
        Note(Fmt("SetTarget", p ? 1u : 0u));
        targetObject = p;
    }
    cITSUICommand *CreateSubCommand(uint32_t cid, uint32_t p1, void *tgt, uint32_t delay, const cIGZString &n,
                                    const cIGZString &d) override
    {
        Note(Fmt("CreateSub", cid, p1, tgt ? 1u : 0u, delay) + ":" + n.ToChar() + "|" + d.ToChar());
        return nullptr;
    }
    void AddSubCommand(cITSUICommand *c) override
    {
        Note(Fmt("AddSub", c ? 1u : 0u));
        subs.push_back(c);
    }
    uint32_t GetSubCommandCount() override
    {
        Note("GetSubCount");
        return static_cast<uint32_t>(subs.size());
    }
    cITSUICommand *GetSubCommand(uint32_t idx) override
    {
        Note(Fmt("GetSub", idx));
        return idx < subs.size() ? subs[idx] : nullptr;
    }
    void SetDelayTicks(uint32_t t) override
    {
        Note(Fmt("SetDelay", t));
        delayTicks = t;
        remainingTicks = t;
    }
    uint32_t GetDelayTicks() override
    {
        Note("GetDelay");
        return delayTicks;
    }
    bool TickDelay() override
    {
        Note("TickDelay");
        if (overrideTickResult) return forcedTickResult;
        if (remainingTicks != 0) --remainingTicks;
        return remainingTicks == 0;
    }
    void OnBeforeExecute() override { Note("OnBeforeExec"); }
    void ResetDelay() override
    {
        Note("ResetDelay");
        remainingTicks = delayTicks;
    }
    bool Clone(uint32_t riid, void **out) override
    {
        Note(Fmt("Clone", riid, out ? 1u : 0u));
        return false;
    }
};

// ---- Recording fake cIGZCOM ----
class FakeCOM : public cIGZCOM {
public:
    EventLog *log = nullptr;
    uint32_t resultNoise = 0;
    bool succeed = true;
    bool createRealCommand = false;
    bool currentSideOurs = false;
    difftest::Context *ctx = nullptr;
    std::vector<cITSUICommand *> nextObjects;
    size_t nextIndex = 0;

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **ppv) override
    {
        if (log) log->Add(Fmt("COM.GetClassObject", classId, iid, succeed ? 1u : 0u));
        if (!succeed) return resultNoise & ~0xffu;
        if (createRealCommand && classId == cTSUICommand::kClassId && iid == cITSUICommand::kIID) {
            cITSUICommand *cmd = currentSideOurs
                                     ? cTSUICommand::Create()
                                     : ctx->Original<cITSUICommand *(__cdecl *)()>(0x73c819)();
            cmd->AddRef();
            *ppv = cmd;
            return (resultNoise & ~0xffu) | 1u;
        }
        if (nextIndex < nextObjects.size()) {
            cITSUICommand *cmd = nextObjects[nextIndex++];
            if (cmd) cmd->AddRef();
            *ppv = cmd;
            return (resultNoise & ~0xffu) | 1u;
        }
        return resultNoise & ~0xffu;
    }
    cIGZFrameWork *FrameWork() override { std::abort(); }
    bool AddLibrary(const cIGZString &) override { std::abort(); }
    void FreeUnusedLibraries() override { std::abort(); }
    bool CreateGuid(uint32_t *) override { std::abort(); }
    bool CreateGuids(uint32_t *, uint32_t) override { std::abort(); }
    bool RealInit() override { std::abort(); }
    void RealShutdown() override { std::abort(); }
    void SetServiceRunning(bool) override { std::abort(); }
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { std::abort(); }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { std::abort(); }
};

// ---- Recording fake cIGZWinTextEdit ----
class FakeTextEdit : public cIGZWinTextEdit {
public:
    EventLog *log = nullptr;
    uint32_t tag = 0;
    int32_t refs = 0;

    void Note(const std::string &s)
    {
        if (log) log->Add("te#" + std::to_string(tag) + ":" + s);
    }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Note(Fmt("QI", riid));
        if (out && (riid == 1 || riid == cIGZWinTextEdit::kIID)) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { ++refs; Note(Fmt("AddRef", uint32_t(refs))); return uint32_t(refs); }
    uint32_t Release() override { --refs; Note(Fmt("Release", uint32_t(refs))); return uint32_t(refs); }
    bool SetText(const cIGZString *text, bool notify) override
    {
        Note(std::string("SetText:") + (text ? text->ToChar() : "<null>") + ":" + (notify ? "1" : "0"));
        return true;
    }

    [[noreturn]] void Unasked() const { std::abort(); }
    bool Activate() override { Unasked(); }
    bool Teardown() override { Unasked(); }
    void *GetWindow() override { Unasked(); }
    void SetArea(int32_t, int32_t, int32_t, int32_t) override { Unasked(); }
    void GetClientRect(cGZRect *) override { Unasked(); }
    cIGZFont *GetFontObject() override { Unasked(); }
    void SetFontObject(cIGZUnknown *) override { Unasked(); }
    bool SetFont(uint32_t) override { Unasked(); }
    bool GetFont(uint32_t *) override { Unasked(); }
    bool SetColor(uint32_t, uint32_t) override { Unasked(); }
    bool SetDefaultTextColor(uint32_t) override { Unasked(); }
    bool GetColor(uint32_t, uint32_t *) override { Unasked(); }
    bool SetColorRGB(uint32_t, uint32_t) override { Unasked(); }
    bool GetColorRGB(uint32_t, uint32_t *) override { Unasked(); }
    bool ResetColor(uint32_t) override { Unasked(); }
    void SetCaretColor(uint32_t) override { Unasked(); }
    bool GetCaretColor(uint32_t *) override { Unasked(); }
    bool SetBackgroundColorValue(uint32_t) override { Unasked(); }
    void SetBackgroundColor(uint32_t) override { Unasked(); }
    uint32_t GetHighlightColor() override { Unasked(); }
    void SetHighlightColor(uint32_t) override { Unasked(); }
    void GetBackgroundImage(cIGZLegacyImage **, bool *) override { Unasked(); }
    void SetBackgroundImage(cIGZLegacyImage *, bool) override { Unasked(); }
    bool ScrollUp() override { Unasked(); }
    bool ScrollDown() override { Unasked(); }
    bool ScrollToTop() override { Unasked(); }
    bool ScrollToBottom() override { Unasked(); }
    bool PageUp() override { Unasked(); }
    bool PageDown() override { Unasked(); }
    int32_t GetMaxText() override { Unasked(); }
    void SetMaxText(uint32_t) override { Unasked(); }
    int32_t GetMaxGlyphs() override { Unasked(); }
    void SetMaxGlyphs(uint32_t) override { Unasked(); }
    int32_t GetTopLine() override { Unasked(); }
    uint32_t GetLineCount() override { Unasked(); }
    int32_t GetLineHeight() override { Unasked(); }
    void SetOutlineColor(bool, uint32_t) override { Unasked(); }
    uint32_t GetOutlineColor(uint8_t *, uint32_t *) override { Unasked(); }
    int32_t GetGutterX() override { Unasked(); }
    void SetGutterX(int32_t) override { Unasked(); }
    int32_t GetGutterY() override { Unasked(); }
    void SetGutterY(int32_t) override { Unasked(); }
    void Autofit() override { Unasked(); }
    void GetTextBuffer(char *, uint32_t *) override { Unasked(); }
    void GetText(cIGZString &) override { Unasked(); }
    const char *GetInitialValue() override { Unasked(); }
    uint32_t GetTextLength() override { Unasked(); }
    bool SetTextRaw(const char *, uint32_t, bool) override { Unasked(); }
    uint32_t InsertTextAtPos(const char *, uint32_t, uint32_t, uint32_t) override { Unasked(); }
    uint32_t InsertText(const char *, uint32_t, uint32_t) override { Unasked(); }
    bool DeleteCharAt(uint32_t, bool, cIGZString *) override { Unasked(); }
    uint32_t DeleteRangePos(uint32_t, uint32_t, uint32_t, uint32_t, cIGZString *) override { Unasked(); }
    uint32_t DeleteAtPos(uint32_t, uint32_t, uint32_t, cIGZString *) override { Unasked(); }
    uint32_t DeleteRange(uint32_t, uint32_t, cIGZString *) override { Unasked(); }
    uint32_t FindText(const char *, uint32_t, uint32_t, bool) override { Unasked(); }
    bool HasPrompt() override { Unasked(); }
    bool GetPrompt(cRZString *) override { Unasked(); }
    void SetPrompt(const cRZString *, int32_t) override { Unasked(); }
    void ShowPrompt() override { Unasked(); }
    void PointToIndex(uint32_t *, int32_t, int32_t) override { Unasked(); }
    void XToLineCol(uint32_t, uint32_t *, int32_t) override { Unasked(); }
    void PointToLineCol(uint32_t *, uint32_t *, int32_t, int32_t) override { Unasked(); }
    void LineColToPoint(uint32_t, uint32_t, int32_t *, int32_t *) override { Unasked(); }
    void IndexToLineCol(uint32_t *, uint32_t *, uint32_t) override { Unasked(); }
    bool LineColToIndex(uint32_t, uint32_t, uint32_t *) override { Unasked(); }
    uint32_t GetLineLength(uint32_t) override { Unasked(); }
    bool SetInsertMode(bool) override { Unasked(); }
    bool GetInsertMode() override { Unasked(); }
    bool SetInsertIndex(uint32_t) override { Unasked(); }
    bool GetInsertIndex(uint32_t *) override { Unasked(); }
    bool SetInsertPos(int32_t, int32_t) override { Unasked(); }
    bool GetInsertPos(int32_t *, int32_t *) override { Unasked(); }
    void MoveInsertByChars(int32_t) override { Unasked(); }
    void MoveInsertByWords(int32_t) override { Unasked(); }
    bool SetCaretPeriod(uint32_t) override { Unasked(); }
    bool GetCaretPeriod(uint32_t *) override { Unasked(); }
    bool GetSelection(uint32_t *, uint32_t *) override { Unasked(); }
    bool SetSelection(uint32_t, uint32_t) override { Unasked(); }
    void SetFlagBits(uint32_t) override { Unasked(); }
    void SetFlags(uint32_t) override { Unasked(); }
    void ClearFlagBits(uint32_t) override { Unasked(); }
    bool IsEditFlagSet(uint32_t) override { Unasked(); }
    uint32_t GetFlags() override { Unasked(); }
    void SetMaxUndo(uint32_t) override { Unasked(); }
    int32_t GetMaxUndo() override { Unasked(); }
    bool Undo() override { Unasked(); }
    bool Redo() override { Unasked(); }
    bool GetVScrollImage(cIGZLegacyImage **, int32_t *) override { Unasked(); }
    bool GetHScrollImage(cIGZLegacyImage **, int32_t *) override { Unasked(); }
    bool SetVScrollImage(cIGZLegacyImage *, const int32_t *) override { Unasked(); }
    bool SetHScrollImage(cIGZLegacyImage *, const int32_t *) override { Unasked(); }
    bool SetExternalVScrollbar(cIGZWinScrollbar2 *) override { Unasked(); }
    bool SetExternalHScrollbar(cIGZWinScrollbar2 *) override { Unasked(); }
    bool IsVScrollbarVisible() override { Unasked(); }
    bool IsHScrollbarVisible() override { Unasked(); }
    bool SetSound(uint32_t, uint32_t) override { Unasked(); }
};

// ---- Minimal dummy button interface holder (only AddRef/Release needed) ----
class FakeBtn : public cIGZUnknown {
public:
    EventLog *log = nullptr;
    uint32_t tag = 0;
    int32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        if (log) log->Add("btn#" + std::to_string(tag) + ":AddRef");
        return uint32_t(refs);
    }
    uint32_t Release() override
    {
        --refs;
        if (log) log->Add("btn#" + std::to_string(tag) + ":Release");
        return uint32_t(refs);
    }
};

// ---- Recording fake cIGZWin ----
class FakeWin : public cIGZWin {
public:
    EventLog *log = nullptr;
    uint32_t tag = 0;
    int32_t refs = 0;
    uint32_t winId = 0;
    bool visible = true;
    int32_t width = 0;
    int32_t height = 0;
    bool doMsgResult = true;
    uint32_t userData = 0;
    cRZString caption;
    FakeWin *mainWin = nullptr;
    FakeWin *parentWin = nullptr;
    FakeTextEdit *textEditFace = nullptr;
    FakeBtn *btnFace = nullptr;
    std::vector<FakeWin *> children;
    bool allowNullChildVisit = false;

    void Note(const std::string &s)
    {
        if (log) log->Add("win#" + std::to_string(tag) + ":" + s);
    }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Note(Fmt("QI", riid));
        if (!out) return false;
        if (riid == 1 || riid == cIGZWin::kIid) {
            *out = this;
            AddRef();
            return true;
        }
        if (riid == cIGZWinTextEdit::kIID && textEditFace != nullptr) {
            *out = textEditFace;
            textEditFace->AddRef();
            return true;
        }
        if (riid == cIGZWinBtn::kIID && btnFace != nullptr) {
            *out = btnFace;
            btnFace->AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { ++refs; Note(Fmt("AddRef", uint32_t(refs))); return uint32_t(refs); }
    uint32_t Release() override { --refs; Note(Fmt("Release", uint32_t(refs))); return uint32_t(refs); }
    bool DoMessage(cGZMessage *message) override
    {
        WindowMessage *wm = AsWindowMessage(message);
        Note(Fmt("DoMsg", wm->id, static_cast<uint32_t>(wm->param1), static_cast<uint32_t>(wm->param2), wm->param3));
        return doMsgResult;
    }
    ifaces::cIGZWin *GetMainWindow() override
    {
        Note("GetMainWin");
        return As<ifaces::cIGZWin>(mainWin ? mainWin : this);
    }
    bool IsDescendantOf(ifaces::cIGZWin *ancestor) override
    {
        Note("IsDescendantOf");
        FakeWin *cur = parentWin;
        while (cur != nullptr) {
            if (As<ifaces::cIGZWin>(cur) == ancestor) return true;
            cur = cur->parentWin;
        }
        return false;
    }
    bool VisitChildren(uint32_t iid, ChildVisitor visitor, void *context) override
    {
        Note(Fmt("VisitChildren", iid));
        bool allOk = true;
        if (allowNullChildVisit) {
            if (!visitor(this, 0, nullptr, context)) allOk = false;
        }
        for (FakeWin *ch : children) {
            void *iface = nullptr;
            if (ch == nullptr) {
                if (!visitor(this, 0, nullptr, context)) allOk = false;
                continue;
            }
            if (iid == cIGZWin::kIid) iface = ch;
            if (iface) {
                if (!visitor(this, ch->winId, iface, context)) allOk = false;
            }
        }
        return allOk;
    }
    FakeWin *FindByIdRec(uint32_t id)
    {
        for (FakeWin *ch : children) {
            if (!ch) continue;
            if (ch->winId == id) return ch;
            if (FakeWin *deep = ch->FindByIdRec(id)) return deep;
        }
        return nullptr;
    }
    ifaces::cIGZWin *GetChildWindowFromIDRecursive(uint32_t id) override
    {
        Note(Fmt("GetChildRec", id));
        return As<ifaces::cIGZWin>(FindByIdRec(id));
    }
    bool GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out) override
    {
        Note(Fmt("GetChildIfaceRec", id, iid));
        FakeWin *ch = FindByIdRec(id);
        if (!ch) return false;
        return ch->QueryInterface(iid, out);
    }
    int32_t GetWidth() override { Note("GetWidth"); return width; }
    int32_t GetHeight() override { Note("GetHeight"); return height; }
    uint32_t GetID() override { Note("GetID"); return winId; }
    bool IsVisible() override { Note("IsVisible"); return visible; }
    cIGZString *GetCaption() override { Note("GetCaption"); return &caption; }
    bool SetCaption(const cIGZString *text) override
    {
        Note(std::string("SetCaption:") + (text ? text->ToChar() : "<null>"));
        if (text) caption = *text;
        return true;
    }
    uint32_t GetUserData() override { Note("GetUserData"); return userData; }

    [[noreturn]] void Unasked() const { std::abort(); }
    bool Activate() override { Unasked(); }
    bool Teardown() override { Unasked(); }
    ifaces::cIGZWinMgr *GetWinMgr() override { Unasked(); }
    bool AttachWinMgr(ifaces::cIGZWinMgr *) override { Unasked(); }
    cIGZKeyboard *GetKeyboard() override { Unasked(); }
    bool SetKeyboard(cIGZKeyboard *) override { Unasked(); }
    ifaces::cIGZWin *GetParent() override { Unasked(); }
    bool SetParent(ifaces::cIGZWin *) override { Unasked(); }
    uint32_t CountChildrenMatching(WindowFilter *) override { Unasked(); }
    uint32_t CountChildrenWithID(uint32_t) override { Unasked(); }
    uint32_t GetChildCount() override { Unasked(); }
    uint32_t CountMatchingInTree(WindowFilter *) override { Unasked(); }
    uint32_t CountWithIDInTree(uint32_t) override { Unasked(); }
    uint32_t GetDescendantCount() override { Unasked(); }
    bool InsertChild(ifaces::cIGZWin *) override { Unasked(); }
    bool RemoveChild(ifaces::cIGZWin *) override { Unasked(); }
    bool DestroyWindow(ifaces::cIGZWin *) override { Unasked(); }
    bool RemoveAndDestroyChild(ifaces::cIGZWin *) override { Unasked(); }
    bool DestroyChildren() override { Unasked(); }
    bool HasChildWithID(uint32_t) override { Unasked(); }
    bool HasChild(ifaces::cIGZWin *) override { Unasked(); }
    bool IsAncestorOf(ifaces::cIGZWin *) override { Unasked(); }
    bool BringToFront() override { Unasked(); }
    bool MoveToEnd() override { Unasked(); }
    bool BringChildToFrontByID(uint32_t) override { Unasked(); }
    bool BringChildToFront(ifaces::cIGZWin *) override { Unasked(); }
    bool MoveChildToEnd(ifaces::cIGZWin *) override { Unasked(); }
    bool MoveChildTowardStart(ifaces::cIGZWin *) override { Unasked(); }
    bool MoveChildTowardEnd(ifaces::cIGZWin *) override { Unasked(); }
    bool MoveNextTo(ifaces::cIGZWin *, bool) override { Unasked(); }
    bool MoveChildNextTo(ifaces::cIGZWin *, ifaces::cIGZWin *, bool) override { Unasked(); }
    ifaces::cIGZWin *GetChildWindowFromID(uint32_t) override { Unasked(); }
    ifaces::cIGZWin *FindChild(WindowFilter *) override { Unasked(); }
    ifaces::cIGZWin *FindInTree(WindowFilter *) override { Unasked(); }
    bool GetMatchingChildInterface(WindowFilter *, uint32_t, void **) override { Unasked(); }
    bool GetChildInterface(uint32_t, uint32_t, void **) override { Unasked(); }
    bool GetMatchingInterfaceInTree(WindowFilter *, uint32_t, void **) override { Unasked(); }
    ifaces::cIGZWin *WindowAtPoint(int32_t, int32_t) override { Unasked(); }
    ifaces::cIGZWin *FindVisibleWindowAt(int32_t, int32_t) override { Unasked(); }
    ifaces::cIGZWin *FindActiveWindowAt(int32_t, int32_t) override { Unasked(); }
    int32_t GetLeft() override { Unasked(); }
    int32_t GetTop() override { Unasked(); }
    int32_t GetRight() override { Unasked(); }
    int32_t GetBottom() override { Unasked(); }
    void GetArea(int32_t *) override { Unasked(); }
    int32_t *GetAreaPtr() override { Unasked(); }
    int32_t *GetAnchorAreaPtr() override { Unasked(); }
    void GetScreenArea(int32_t *) override { Unasked(); }
    int32_t *GetScreenAreaPtr() override { Unasked(); }
    void SetWidth(int32_t) override { Unasked(); }
    void SetHeight(int32_t) override { Unasked(); }
    void SetSize(int32_t, int32_t) override { Unasked(); }
    void SetAreaRect(const int32_t *) override { Unasked(); }
    void SetArea(int32_t, int32_t, int32_t, int32_t) override { Unasked(); }
    void SetAnchorArea(const int32_t *) override { Unasked(); }
    void MoveTo(int32_t, int32_t) override { Unasked(); }
    void MoveBy(int32_t, int32_t) override { Unasked(); }
    bool FitRect(int32_t *, int32_t) override { Unasked(); }
    void UpdateAnchors() override { Unasked(); }
    void PlaceRelativeTo(ifaces::cIGZWin *, uint32_t, int32_t, int32_t) override { Unasked(); }
    bool IsAlignedWith(ifaces::cIGZWin *, uint32_t) override { Unasked(); }
    uint32_t GetAlignment(ifaces::cIGZWin *) override { Unasked(); }
    void FitToChildren(bool, bool) override { Unasked(); }
    void ScreenToWindow(int32_t *, int32_t *) override { Unasked(); }
    void AddOffset(int32_t *, int32_t *) override { Unasked(); }
    bool ConvertPointTo(ifaces::cIGZWin *, int32_t *, int32_t *) override { Unasked(); }
    bool ContainsScreenPoint(int32_t, int32_t) override { Unasked(); }
    void SetID(uint32_t) override { Unasked(); }
    uint32_t GetStyle() override { Unasked(); }
    bool SetStyle(uint32_t) override { Unasked(); }
    bool IsFlagSet(uint32_t) override { Unasked(); }
    uint32_t SetFlag(uint32_t, uint32_t) override { Unasked(); }
    void SetVisible(uint32_t) override { Unasked(); }
    void Hide() override { Unasked(); }
    bool IsVisibleInTree() override { Unasked(); }
    bool IsEnabled() override { Unasked(); }
    uint32_t GetKey() override { Unasked(); }
    void SetKey(uint32_t) override { Unasked(); }
    bool HasKey(uint32_t, uint32_t) override { Unasked(); }
    uint32_t PackKey(uint32_t, uint32_t) override { Unasked(); }
    ifaces::cIGZWin *FindChildWithKey(uint32_t, uint32_t) override { Unasked(); }
    bool RouteMouseMessage(WindowMessage *) override { Unasked(); }
    void UpdateCursor() override { Unasked(); }
    void SetCursor(cIGZCursor *, bool) override { Unasked(); }
    void SetUserData(uint32_t) override { Unasked(); }
    bool Draw() override { Unasked(); }
    bool DrawTree() override { Unasked(); }
    void UpdateScreenArea() override { Unasked(); }
    void SetNeedsRedraw() override { Unasked(); }
    void Invalidate() override { Unasked(); }
    cIGZDrawContext *GetDrawContext() override { Unasked(); }
    cIGZBuffer *GetTargetBuffer() override { Unasked(); }
    void UpdateClip() override { Unasked(); }
    void UpdateClipInTree() override { Unasked(); }
    void UpdateLocalArea() override { Unasked(); }
    void UpdateLocalAreaInTree() override { Unasked(); }
    int32_t *GetLocalAreaPtr() override { Unasked(); }
    bool SetActiveChain(bool) override { Unasked(); }
    cIGZBuffer *GetBuffer() override { Unasked(); }
    bool GetBackgroundColorValue(uint32_t *) override { Unasked(); }
    uint32_t GetNativeBackgroundColor() override { Unasked(); }
    void GetBackgroundRGB(uint8_t *, uint8_t *, uint8_t *) override { Unasked(); }
    bool SetBackgroundColorValue(uint32_t) override { Unasked(); }
    void SetNativeBackgroundColor(uint32_t) override { Unasked(); }
    void SetBackgroundColor(uint8_t, uint8_t, uint8_t) override { Unasked(); }
    uint32_t ConvertRGBToNative(uint8_t, uint8_t, uint8_t) override { Unasked(); }
    void SetDelays(uint32_t, uint32_t) override { Unasked(); }
    void GetDelays(uint32_t *, uint32_t *) override { Unasked(); }
    void SetTag(uint32_t) override { Unasked(); }
    void GetTag(uint32_t *) override { Unasked(); }
    bool GetProperty(uint32_t, ifaces::cIGZVariant **) override { Unasked(); }
    bool SetProperty(uint32_t, ifaces::cIGZVariant *) override { Unasked(); }
    bool VisitProperties(PropertyVisitor, void *) override { Unasked(); }
    bool AddMessageHook(ifaces::cIGZWinMessageFilter *) override { Unasked(); }
    bool RemoveMessageHook(ifaces::cIGZWinMessageFilter *) override { Unasked(); }
    void SetSizeFrom(const int32_t *) override { Unasked(); }
    void CenterIn(const int32_t *) override { Unasked(); }
    void CenterInOptional(const int32_t *) override { Unasked(); }
    bool ContainsPoint(uint32_t, uint32_t) override { Unasked(); }
    bool ContainsParentPoint(int32_t, int32_t) override { Unasked(); }
    bool DrawWindow(WinDrawState *) override { Unasked(); }
    bool DrawBuffer(WinDrawState *) override { Unasked(); }
    bool DrawTreeInto(WinDrawState *) override { Unasked(); }
    bool NeedsRedraw() override { Unasked(); }
    void SetBackgroundColorRaw(uint32_t) override { Unasked(); }
    uint32_t GetBackgroundColorRaw() override { Unasked(); }
    uint32_t GetBackgroundColor() override { Unasked(); }
    uint32_t ColorFromRGB(uint32_t) override { Unasked(); }
    uint32_t ColorToRGB(uint32_t) override { Unasked(); }
    cIGZUnknown *GetOwner() override { Unasked(); }
    void SetOwner(cIGZUnknown *) override { Unasked(); }
    bool OwnerHandles(WindowMessage *) override { Unasked(); }
    bool CallMessageHooks(WindowMessage *) override { Unasked(); }
    bool HandleMessage(WindowMessage *) override { Unasked(); }
    bool OnKeyChar(uint8_t) override { Unasked(); }
    bool OnKeyDown(uint32_t, uint32_t) override { Unasked(); }
    bool OnKeyUp(uint32_t, uint32_t) override { Unasked(); }
    bool OnFocusGained(ifaces::cIGZWin *) override { Unasked(); }
    bool OnFocusLost(ifaces::cIGZWin *) override { Unasked(); }
    bool OnMouseDown(int32_t, int32_t, uint32_t) override { Unasked(); }
    bool OnMouseDownR(int32_t, int32_t, uint32_t) override { Unasked(); }
    bool OnMouseUp(int32_t, int32_t, uint32_t) override { Unasked(); }
    bool OnMouseUpR(int32_t, int32_t, uint32_t) override { Unasked(); }
    bool OnMouseMove(int32_t, int32_t, uint32_t) override { Unasked(); }
    bool OnMouseWheel(int32_t, int32_t, uint32_t, int32_t) override { Unasked(); }
    bool OnCaptureChanged(ifaces::cIGZWin *, ifaces::cIGZWin *) override { Unasked(); }
    bool OnMouseEnter(uint32_t) override { Unasked(); }
    bool OnMouseExit(uint32_t) override { Unasked(); }
    bool OnTick(uint32_t) override { Unasked(); }
    bool OnCommand(uint32_t, uint32_t) override { Unasked(); }
    bool SendWindowMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked(); }
    bool SendMessageStruct(ifaces::cIGZWin *, WindowMessage *) override { Unasked(); }
    bool PostWindowMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked(); }
    bool PostMessageStruct(ifaces::cIGZWin *, WindowMessage *) override { Unasked(); }
    bool IsBufferPixelTransparent(int32_t, int32_t) override { Unasked(); }
    bool CreateBuffer(int32_t, int32_t) override { Unasked(); }
};

class FakeWinMgr : public ifaces::cIGZWinMgrStub<FakeWinMgr> {
public:
    EventLog *log = nullptr;
    int32_t refs = 0;
    std::vector<void *> registered;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    void vf1_cIGZWinMgr() override { ++refs; if (log) log->Add("wm:AddRef"); }
    void vf2_cIGZWinMgr() override { --refs; if (log) log->Add("wm:Release"); }
    void BumpRef() { ++refs; if (log) log->Add("wm:AddRef"); }
    bool IsWindowRegistered(void *win) override
    {
        bool ok = std::find(registered.begin(), registered.end(), win) != registered.end();
        if (log) log->Add(Fmt("wm:IsReg", ok ? 1u : 0u));
        return ok;
    }
};

class FakeFramework : public ifaces::cIGZFrameWorkStub<FakeFramework> {
public:
    EventLog *log = nullptr;
    FakeWinMgr *winMgr = nullptr;

    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **out) override
    {
        if (log) log->Add(Fmt("fw:GetSvc", serviceId, iid));
        if (serviceId == 0xa417445eu && iid == 0x5a4u && winMgr != nullptr && out != nullptr) {
            *out = winMgr;
            winMgr->BumpRef();
            return true;
        }
        return false;
    }
};

bool CompareLogs(difftest::Context &ctx, const char *label, const EventLog &orig, const EventLog &ours)
{
    if (orig.items == ours.items) return true;
    ctx.Fail("%s: event log mismatch (orig=%u, ours=%u)", label, unsigned(orig.items.size()),
             unsigned(ours.items.size()));
    const size_t n = (std::min)(orig.items.size(), ours.items.size());
    for (size_t i = 0; i < n; ++i) {
        if (orig.items[i] != ours.items[i]) {
            ctx.Fail("  first diff at %u: orig='%s' ours='%s'", unsigned(i), orig.items[i].c_str(),
                     ours.items[i].c_str());
            break;
        }
    }
    return false;
}

std::string SnapshotCommand(void *cmdFace)
{
    char buf[512];
    const uint32_t cat = CallSlot<uint32_t>(cmdFace, 3);
    const uint32_t cid = CallSlot<uint32_t>(cmdFace, 5);
    cIGZString *nm = CallSlot<cIGZString *>(cmdFace, 7);
    cIGZString *ds = CallSlot<cIGZString *>(cmdFace, 9);
    const uint32_t p1 = CallSlot<uint32_t>(cmdFace, 11);
    const uint32_t p2 = CallSlot<uint32_t>(cmdFace, 13);
    const uint32_t p3 = CallSlot<uint32_t>(cmdFace, 15);
    const uint32_t p4 = CallSlot<uint32_t>(cmdFace, 17);
    const uint32_t p5 = CallSlot<uint32_t>(cmdFace, 19);
    const uint32_t p6 = CallSlot<uint32_t>(cmdFace, 21);
    cIGZString *sp = CallSlot<cIGZString *>(cmdFace, 23);
    void *tgt = CallSlot<void *>(cmdFace, 25);
    const uint32_t subs = CallSlot<uint32_t>(cmdFace, 29);
    const uint32_t delay = CallSlot<uint32_t>(cmdFace, 32);
    std::snprintf(buf, sizeof(buf),
                  "cat=%x cid=%x p=%x,%x,%x,%x,%x,%x delay=%x tgt=%d subs=%u n=%s d=%s s=%s",
                  cat, cid, p1, p2, p3, p4, p5, p6, delay, tgt ? 1 : 0, subs, nm->ToChar(), ds->ToChar(),
                  sp->ToChar());
    std::string out(buf);
    for (uint32_t i = 0; i < subs; ++i) {
        void *sub = CallSlot<void *>(cmdFace, 30, i);
        out += " [";
        out += sub ? SnapshotCommand(sub) : "null";
        out += "]";
    }
    return out;
}

// Helper for verifying patched ExecuteCommand slot 7 on cTSUICommandTarget
EventLog *gPatchedExecLog = nullptr;
void __fastcall PatchedExecuteCommand(void *, void *, cITSUICommand *cmd)
{
    if (gPatchedExecLog) gPatchedExecLog->Add(Fmt("target:ExecuteCommand", cmd ? 1u : 0u));
}

bool gPatchedAddCmdReturn = true;
bool __fastcall PatchedAddCommand(void *, void *, cITSUICommand *cmd)
{
    if (gPatchedExecLog) gPatchedExecLog->Add(Fmt("target:AddCommand", cmd ? 1u : 0u, gPatchedAddCmdReturn ? 1u : 0u));
    return gPatchedAddCmdReturn;
}

} // namespace tsuicmd_test

using namespace tsuicmd_test;

// =================================================================================================
// 1. cTSUICommand: ctor 0x73c49e, dtor 0x73c513, deleting dtor 0x73c55e, factory 0x73c819,
//    QI 0x73c8aa (+8 thunk 0x73c8e7), all 6 +0 slots and all 37 +8 slots.
// =================================================================================================
DIFF_TEST(TSUICommand_LifecycleAndSlots, 0x73c49e)
{
    // Also covers: 0x73c513, 0x73c55e, 0x73c819, 0x73c8aa, 0x73c8e7, 0x73c904, 0x73c8ef, 0x73c90c,
    // 0x73c580, 0x73c65f, 0x73c882, 0x73c85f, 0x73c8f7, 0x73c892, 0x73c8a3, 0x73c6c3,
    // plus folded slots 0x146a50, 0x146a55, 0x1f9aa0, 0x1f9aa5, 0x1b9538, 0x147a30, 0x1489e0,
    // 0x46390, 0x14a260, 0x4e42d0, 0x1d3f80, 0x145770, 0x149c60, 0x149cf0, 0x1eeb80, 0x149d00,
    // 0x20daf0, 0x148ba0, 0x47fc80, 0x147d00, 0x229f50, 0x15e550, 0x458280, 0x237d60, 0x22fa70,
    // 0x230b00, 0x15e970, 0x140fe0.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    // A. Placement constructor on seeded bytes + destructor + deleting destructor (flags 0 and 1).
    alignas(8) uint8_t buf[2][cTSUICommand::kSize];
    for (size_t i = 0; i < cTSUICommand::kSize; ++i) {
        const uint8_t v = static_cast<uint8_t>((i * 37u + 0x5au) & 0xffu);
        buf[0][i] = v;
        buf[1][i] = v;
    }
    ctx.Original<void *(__thiscall *)(void *)>(0x73c49e)(buf[0]);
    ::new (buf[1]) cTSUICommand();

    // Verify vtables and every initialized field; skip +0x30..+0x33 (mRemainingDelayTicks left uninitialised by 0x73c49e).
    if (!vtpair::IsTableOf(ReadU32(buf[0], 0), vtpair::Side::Original, cTSUICommand::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 0), vtpair::Side::Ours, cTSUICommand::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[0], 8), vtpair::Side::Original, cTSUICommand::kOriginalCommandVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 8), vtpair::Side::Ours, cTSUICommand::kOriginalCommandVTable)) {
        ctx.Fail("cTSUICommand ctor vtable mismatch");
        return;
    }
    for (size_t off = 0; off < cTSUICommand::kSize; off += 4) {
        if (off == 0x30) continue; // uninitialised in 0x73c49e
        if (!vtpair::Same(ReadU32(buf[0], off), ReadU32(buf[1], off))) {
            ctx.Fail("cTSUICommand ctor mismatch at +0x%x: orig=%08x ours=%08x", unsigned(off),
                     ReadU32(buf[0], off), ReadU32(buf[1], off));
            return;
        }
    }
    // Destroy via deleting destructor (flags=0: no free) through slot 3.
    CallSlot<void *>(buf[0], 3, 0u);
    CallSlot<void *>(buf[1], 3, 0u);

    // B. Full operational trace through both sides' vtables (factory, QI, refcounts, all 37 +8 slots, Clone).
    EventLog logs[2];
    std::string snapshots[2];
    int32_t heapDelta[2]{};
    int32_t freesCount[2]{};
    int32_t fakeSubRefs[2][3]{};

    for (int side = 0; side < 2; ++side) {
        EventLog &log = logs[side];
        FakeCOM com;
        com.log = &log;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        DirectorFrameworkScope scope(&com, nullptr);

        FakeCommand fsub[3];
        for (int i = 0; i < 3; ++i) {
            fsub[i].log = &log;
            fsub[i].tag = uint32_t(i + 1);
            fsub[i].commandId = 0x1000u + uint32_t(i);
            fsub[i].name = "sub";
        }

        difftest::AllocationCounter allocs;
        difftest::FreeRecorder frees;

        void *face = side == 1 ? static_cast<void *>(cTSUICommand::Create())
                               : ctx.Original<void *(__cdecl *)()>(0x73c819)();
        void *primary = ByteAt(face, -8);

        // Drive refcount >= 3 via both faces and check RemoveRef / RefCount / Release.
        log.Add(Fmt("AddRef0", CallSlot<uint32_t>(primary, 1)));
        log.Add(Fmt("AddRef8", CallSlot<uint32_t>(face, 1)));
        log.Add(Fmt("AddRef0b", CallSlot<uint32_t>(primary, 1)));
        log.Add(Fmt("RefCount", CallSlot<uint32_t>(primary, 5)));
        log.Add(Fmt("RemoveRef", CallSlot<uint32_t>(primary, 4)));
        log.Add(Fmt("Release8", CallSlot<uint32_t>(face, 2)));

        // QueryInterface across both faces (+0 and +8) for null out, IID 1, kIID, unknown.
        const uint32_t iids[3] = {1u, cITSUICommand::kIID, 0xdeadbeefu};
        for (int f = 0; f < 2; ++f) {
            void *qiFace = f == 0 ? primary : face;
            log.Add(Fmt("QInull", uint32_t(CallSlot<bool>(qiFace, 0, cITSUICommand::kIID, static_cast<void **>(nullptr)))));
            for (uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
                const bool ok = CallSlot<bool>(qiFace, 0, iid, &out);
                uint32_t relOff = 0xffffffffu;
                if (ok) relOff = static_cast<uint32_t>(ByteAt(out, 0) - ByteAt(primary, 0));
                else if (out == reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au))) relOff = 0x5a5a5a5au;
                log.Add(Fmt("QI", uint32_t(f), iid, ok ? 1u : 0u, relOff));
                if (ok) CallSlot<uint32_t>(out, 2);
            }
        }

        // Exercise all scalar getters/setters (slots 3..26).
        CallSlot<void>(face, 4, 0x11223344u);
        CallSlot<void>(face, 6, 0x22334455u);
        cRZString sName("CmdAlpha");
        cRZString sDesc("DescBeta");
        cRZString sStr("StrGamma");
        CallSlot<void>(face, 8, static_cast<const cIGZString *>(&sName));
        CallSlot<void>(face, 10, static_cast<const cIGZString *>(&sDesc));
        CallSlot<void>(face, 12, 0x101u);
        CallSlot<void>(face, 14, 0x202u);
        CallSlot<void>(face, 16, 0x303u);
        CallSlot<void>(face, 18, 0x404u);
        CallSlot<void>(face, 20, 0x505u);
        CallSlot<void>(face, 22, 0x606u);
        CallSlot<void>(face, 24, static_cast<const cIGZString *>(&sStr));
        int dummyTarget = 0;
        CallSlot<void>(face, 26, static_cast<void *>(&dummyTarget));
        log.Add(Fmt("GetTgtEq", CallSlot<void *>(face, 25) == &dummyTarget ? 1u : 0u));

        // Delay ticks: SetDelayTicks(2) -> TickDelay (false -> true -> true), ResetDelay -> TickDelay (false -> true),
        // SetDelayTicks(0) -> TickDelay (true), OnBeforeExecute (slot 34).
        CallSlot<void>(face, 31, 2u);
        log.Add(Fmt("Delay", CallSlot<uint32_t>(face, 32)));
        log.Add(Fmt("Tick1", uint32_t(CallSlot<bool>(face, 33))));
        log.Add(Fmt("Tick2", uint32_t(CallSlot<bool>(face, 33))));
        log.Add(Fmt("Tick3", uint32_t(CallSlot<bool>(face, 33))));
        CallSlot<void>(face, 35);
        log.Add(Fmt("TickR1", uint32_t(CallSlot<bool>(face, 33))));
        log.Add(Fmt("TickR2", uint32_t(CallSlot<bool>(face, 33))));
        CallSlot<void>(face, 31, 0u);
        log.Add(Fmt("Tick0", uint32_t(CallSlot<bool>(face, 33))));
        CallSlot<void>(face, 34);
        CallSlot<void>(face, 31, 3u);

        // CreateSubCommand: fail (with noisy upper byte 0xab00), then succeed (noisy 0xab01) x2 (forces vector growth).
        cRZString subN1("SubOne");
        cRZString subD1("SubDescOne");
        com.succeed = false;
        com.resultNoise = 0xab00u;
        void *subFail = CallSlot<void *>(face, 27, 0xaa11u, 0xbb22u, static_cast<void *>(&dummyTarget), 7u,
                                         static_cast<const cIGZString *>(&subN1),
                                         static_cast<const cIGZString *>(&subD1));
        log.Add(Fmt("SubFail", subFail ? 1u : 0u));

        com.succeed = true;
        com.resultNoise = 0xcd00u;
        com.nextObjects = {&fsub[0], &fsub[1]};
        void *sub1 = CallSlot<void *>(face, 27, 0xaa11u, 0xbb22u, static_cast<void *>(&dummyTarget), 7u,
                                      static_cast<const cIGZString *>(&subN1),
                                      static_cast<const cIGZString *>(&subD1));
        log.Add(Fmt("Sub1Eq", sub1 == &fsub[0] ? 1u : 0u));
        void *sub2 = CallSlot<void *>(face, 27, 0xcc33u, 0xdd44u, static_cast<void *>(nullptr), 4u,
                                      static_cast<const cIGZString *>(&subD1),
                                      static_cast<const cIGZString *>(&subN1));
        log.Add(Fmt("Sub2Eq", sub2 == &fsub[1] ? 1u : 0u));

        // AddSubCommand: nullptr (ignored) + real fake (reallocation) + out-of-bounds GetSubCommand.
        CallSlot<void>(face, 28, static_cast<void *>(nullptr));
        CallSlot<void>(face, 28, static_cast<void *>(&fsub[2]));
        log.Add(Fmt("SubCount", CallSlot<uint32_t>(face, 29)));
        log.Add(Fmt("SubIdx0", CallSlot<void *>(face, 30, 0u) == &fsub[0] ? 1u : 0u));
        log.Add(Fmt("SubIdx2", CallSlot<void *>(face, 30, 2u) == &fsub[2] ? 1u : 0u));
        log.Add(Fmt("SubIdxOOB", CallSlot<void *>(face, 30, 3u) == nullptr ? 1u : 0u));

        snapshots[side] = SnapshotCommand(face);

        // Clone (slot 36): null out, unknown IID (verifies temp clone freed), kIID (verifies full copy + release).
        log.Add(Fmt("CloneNull", uint32_t(CallSlot<bool>(face, 36, cITSUICommand::kIID, static_cast<void **>(nullptr)))));
        void *cloned = reinterpret_cast<void *>(uintptr_t(0x77777777u));
        log.Add(Fmt("CloneBadIid", uint32_t(CallSlot<bool>(face, 36, 0xbad00001u, &cloned)),
                    cloned == reinterpret_cast<void *>(uintptr_t(0x77777777u)) ? 1u : 0u));
        const bool clonedOk = CallSlot<bool>(face, 36, cITSUICommand::kIID, &cloned);
        log.Add(Fmt("CloneOk", clonedOk ? 1u : 0u));
        if (clonedOk) {
            snapshots[side] += " || CLONE: " + SnapshotCommand(cloned);
            log.Add(Fmt("CloneRelease", CallSlot<uint32_t>(cloned, 2)));
        }

        // Also test Clone on a command with 0 subcommands.
        void *emptyFace = side == 1 ? static_cast<void *>(cTSUICommand::Create())
                                    : ctx.Original<void *(__cdecl *)()>(0x73c819)();
        CallSlot<uint32_t>(emptyFace, 1);
        void *clonedEmpty = nullptr;
        log.Add(Fmt("CloneEmpty", uint32_t(CallSlot<bool>(emptyFace, 36, 1u, &clonedEmpty))));
        if (clonedEmpty) CallSlot<uint32_t>(clonedEmpty, 2);
        CallSlot<uint32_t>(emptyFace, 2);

        // Final Release deletes the command and releases all subcommands.
        log.Add(Fmt("FinalRelease", CallSlot<uint32_t>(face, 2)));

        for (int i = 0; i < 3; ++i) fakeSubRefs[side][i] = fsub[i].refs;
        heapDelta[side] = allocs.Blocks();
        freesCount[side] = int32_t(frees.Count());
    }

    CompareLogs(ctx, "TSUICommand", logs[0], logs[1]);
    if (snapshots[0] != snapshots[1]) {
        ctx.Fail("TSUICommand snapshot mismatch:\n  orig=%s\n  ours=%s", snapshots[0].c_str(), snapshots[1].c_str());
    }
    for (int i = 0; i < 3; ++i) {
        if (fakeSubRefs[0][i] != 0 || fakeSubRefs[1][i] != 0) {
            ctx.Fail("TSUICommand sub %d refcount leak: orig=%d ours=%d", i, fakeSubRefs[0][i], fakeSubRefs[1][i]);
        }
    }
    if (heapDelta[0] != heapDelta[1]) {
        ctx.Fail("TSUICommand heap delta mismatch: orig=%d ours=%d", heapDelta[0], heapDelta[1]);
    }
    // Separate zero-leak check with logging disabled so only object allocations are counted.
    for (int side = 0; side < 2; ++side) {
        FakeCOM com;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        com.createRealCommand = true;
        DirectorFrameworkScope scope(&com, nullptr);
        cRZString nm("LeakCheck"), ds("LeakDesc");
        difftest::AllocationCounter leakCheck;
        void *f = side == 1 ? static_cast<void *>(cTSUICommand::Create())
                            : ctx.Original<void *(__cdecl *)()>(0x73c819)();
        CallSlot<uint32_t>(f, 1);
        CallSlot<void>(f, 8, static_cast<const cIGZString *>(&nm));
        CallSlot<void *>(f, 27, 1u, 2u, static_cast<void *>(nullptr), 3u, static_cast<const cIGZString *>(&nm),
                         static_cast<const cIGZString *>(&ds));
        void *cl = nullptr;
        CallSlot<bool>(f, 36, cITSUICommand::kIID, &cl);
        if (cl) CallSlot<uint32_t>(cl, 2);
        CallSlot<uint32_t>(f, 2);
        if (leakCheck.Blocks() != 0) ctx.Fail("TSUICommand side %d leaked %d blocks", side, leakCheck.Blocks());
    }
    if (freesCount[0] == 0 || freesCount[1] == 0) {
        ctx.Fail("TSUICommand expected non-zero frees: orig=%d ours=%d", freesCount[0], freesCount[1]);
    }
}

// =================================================================================================
// 2. cTSUICommandTarget: ctor 0x73e020, dtor 0x73e08b, deleting dtor 0x73e0d0, factory 0x73e335,
//    QI 0x73e448 (+8 thunk 0x73e485), ProcessCommand 0x73e0ef, all 8 +0 slots and 25 +8 slots.
// =================================================================================================
DIFF_TEST(TSUICommandTarget_LifecycleAndSlots, 0x73e020)
{
    // Also covers: 0x73e08b, 0x73e0d0, 0x73e335, 0x73e448, 0x73e485, 0x73e0ef, 0x300a0, 0x57ea10,
    // 0x73e5ad, 0x4e42d0, 0x73c904, 0x73e48d, 0x73e546, 0x73e3d1, 0x73e378, 0x73e395, 0x73e130,
    // 0x73e1e3, 0x73e2d3, 0x73e295, 0x73e2f7, 0x73e3db, 0x73e417, 0x229b60, 0x73e5b5.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    // A. Placement constructor on seeded bytes + deleting destructor (flags=0).
    alignas(8) uint8_t buf[2][cTSUICommandTarget::kSize];
    std::memset(buf[0], 0xc5, sizeof(buf[0]));
    std::memset(buf[1], 0xc5, sizeof(buf[1]));
    ctx.Original<void *(__thiscall *)(void *)>(0x73e020)(buf[0]);
    ::new (buf[1]) cTSUICommandTarget();

    if (!vtpair::IsTableOf(ReadU32(buf[0], 0), vtpair::Side::Original, cTSUICommandTarget::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 0), vtpair::Side::Ours, cTSUICommandTarget::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[0], 8), vtpair::Side::Original, cTSUICommandTarget::kOriginalTargetVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 8), vtpair::Side::Ours, cTSUICommandTarget::kOriginalTargetVTable)) {
        ctx.Fail("cTSUICommandTarget ctor vtable mismatch");
        return;
    }
    // Compare fixed fields +0x00..+0x5f (mPendingCommands sentinel pointer at +0x60 is heap address; size at +0x64 is 0).
    if (!vtpair::SameBytes(buf[0], buf[1], 0x60) || ReadU32(buf[0], 0x64) != 0 || ReadU32(buf[1], 0x64) != 0) {
        ctx.Fail("cTSUICommandTarget ctor layout mismatch");
        return;
    }
    CallSlot<void *>(buf[0], 3, 0u);
    CallSlot<void *>(buf[1], 3, 0u);

    // B. Full operational trace through both sides' vtables.
    EventLog logs[2];
    int32_t heapDelta[2]{};
    int32_t fakeRefs[2][5]{};

    for (int side = 0; side < 2; ++side) {
        EventLog &log = logs[side];
        gPatchedExecLog = &log;
        FakeCOM com;
        com.log = &log;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        DirectorFrameworkScope scope(&com, nullptr);

        FakeCommand fc[5];
        for (int i = 0; i < 5; ++i) {
            fc[i].log = &log;
            fc[i].tag = uint32_t(i + 1);
            fc[i].commandId = 0x2000u + uint32_t(i);
        }
        fc[0].name = "OpenDoor";
        fc[1].name = "CloseDoor";
        fc[2].name = "SubAction";
        fc[2].delayTicks = 4;
        fc[3].name = "NestedSub";
        fc[3].delayTicks = 1;
        fc[4].name = "QueuedNew";

        // fc[1] has 3 subcommands: fc[2], nullptr, fc[3] (exercises null sub + recursive QueueCommand).
        fc[1].subs = {&fc[2], nullptr, &fc[3]};

        difftest::AllocationCounter allocs;

        void *face = side == 1 ? static_cast<void *>(cTSUICommandTarget::Create())
                               : ctx.Original<void *(__cdecl *)()>(0x73e335)();
        void *primary = ByteAt(face, -8);
        CallSlot<uint32_t>(primary, 1);

        // QI across both faces (+0 and +8).
        for (int f = 0; f < 2; ++f) {
            void *qiFace = f == 0 ? primary : face;
            log.Add(Fmt("QInull", uint32_t(CallSlot<bool>(qiFace, 0, cITSUICommandTarget::kIID,
                                                          static_cast<void **>(nullptr)))));
            for (uint32_t iid : {1u, cITSUICommandTarget::kIID, 0x12345678u}) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x6b6b6b6bu));
                const bool ok = CallSlot<bool>(qiFace, 0, iid, &out);
                uint32_t code = ok ? uint32_t(ByteAt(out, 0) - ByteAt(primary, 0))
                                   : (out == reinterpret_cast<void *>(uintptr_t(0x6b6b6b6bu)) ? 0x6b6b6b6bu : 0xbadu);
                log.Add(Fmt("QI", uint32_t(f), iid, ok ? 1u : 0u, code));
                if (ok) CallSlot<uint32_t>(out, 2);
            }
        }

        // Scalar accessors (slots 3..10).
        CallSlot<void>(face, 4, 0xaaaa1111u);
        CallSlot<void>(face, 6, 0xbbbb2222u);
        cRZString tName("TargetMain");
        cRZString tDesc("TargetDesc");
        CallSlot<void>(face, 8, static_cast<const cIGZString *>(&tName));
        CallSlot<void>(face, 10, static_cast<const cIGZString *>(&tDesc));
        log.Add(Fmt("IdType", CallSlot<uint32_t>(face, 3), CallSlot<uint32_t>(face, 5)));
        log.Add(std::string("NameDesc:") + CallSlot<cIGZString *>(face, 7)->ToChar() + "|" +
                CallSlot<cIGZString *>(face, 9)->ToChar());

        // ProcessCommand (primary slot 6): nullptr, TickDelay=false, TickDelay=true (with patched slot 7).
        log.Add(Fmt("ProcNull", uint32_t(CallSlot<bool>(primary, 6, static_cast<void *>(nullptr)))));
        fc[0].overrideTickResult = true;
        fc[0].forcedTickResult = false;
        log.Add(Fmt("ProcWait", uint32_t(CallSlot<bool>(primary, 6, static_cast<void *>(&fc[0])))));
        fc[0].forcedTickResult = true;
        // Call with real base ExecuteCommand (slot 7 nop4) first.
        log.Add(Fmt("ProcBase", uint32_t(CallSlot<bool>(primary, 6, static_cast<void *>(&fc[0])))));
        // Now patch a copy of primary vtable slot 7 to verify ProcessCommand calls ExecuteCommand between
        // OnBeforeExecute and ResetDelay.
        void **origPrimaryVt = shape::VTableAt(primary, 0);
        void *copyPrimaryVt[8];
        std::memcpy(copyPrimaryVt, origPrimaryVt, sizeof(copyPrimaryVt));
        copyPrimaryVt[7] = reinterpret_cast<void *>(&PatchedExecuteCommand);
        shape::VTableAt(primary, 0) = copyPrimaryVt;
        log.Add(Fmt("ProcPatched", uint32_t(CallSlot<bool>(primary, 6, static_cast<void *>(&fc[0])))));
        shape::VTableAt(primary, 0) = origPrimaryVt;
        fc[0].overrideTickResult = false;

        // CreateCommand (slot 11): COM fail, COM succeed + AddCommand true, COM succeed + AddCommand false.
        cRZString cN("CmdName");
        cRZString cD("CmdDesc");
        int dummyTgt = 0;
        com.succeed = false;
        com.resultNoise = 0x7700u;
        log.Add(Fmt("CreateFail",
                    CallSlot<void *>(face, 11, 0x3001u, 0x42u, static_cast<void *>(&dummyTgt),
                                     static_cast<const cIGZString *>(&cN), static_cast<const cIGZString *>(&cD)) != nullptr
                        ? 1u
                        : 0u));

        com.succeed = true;
        com.resultNoise = 0x8800u;
        com.nextObjects = {&fc[0], &fc[4]};
        void *created1 = CallSlot<void *>(face, 11, 0x3001u, 0x42u, static_cast<void *>(&dummyTgt),
                                          static_cast<const cIGZString *>(&cN), static_cast<const cIGZString *>(&cD));
        log.Add(Fmt("CreateOk", created1 == &fc[0] ? 1u : 0u));

        // Patch face slot 12 (AddCommand) to return false so CreateCommand returns nullptr and releases temp ref.
        void **origFaceVt = shape::VTableAt(face, 0);
        void *copyFaceVt[25];
        std::memcpy(copyFaceVt, origFaceVt, sizeof(copyFaceVt));
        copyFaceVt[12] = reinterpret_cast<void *>(&PatchedAddCommand);
        gPatchedAddCmdReturn = false;
        shape::VTableAt(face, 0) = copyFaceVt;
        void *createdReject = CallSlot<void *>(face, 11, 0x3002u, 0x43u, static_cast<void *>(nullptr),
                                               static_cast<const cIGZString *>(&cN),
                                               static_cast<const cIGZString *>(&cD));
        log.Add(Fmt("CreateReject", createdReject == nullptr ? 1u : 0u));
        shape::VTableAt(face, 0) = origFaceVt;
        gPatchedAddCmdReturn = true;

        // AddCommand (slot 12): nullptr, fc[1], GetCommandCount (13), GetCommand (14), FindCommand (15).
        log.Add(Fmt("AddNull", uint32_t(CallSlot<bool>(face, 12, static_cast<void *>(nullptr)))));
        log.Add(Fmt("Add1", uint32_t(CallSlot<bool>(face, 12, static_cast<void *>(&fc[1])))));
        log.Add(Fmt("CmdCount", CallSlot<uint32_t>(face, 13)));
        log.Add(Fmt("GetCmd0", CallSlot<void *>(face, 14, 0u) == &fc[0] ? 1u : 0u));
        log.Add(Fmt("GetCmd1", CallSlot<void *>(face, 14, 1u) == &fc[1] ? 1u : 0u));
        log.Add(Fmt("GetCmdOOB", CallSlot<void *>(face, 14, 2u) == nullptr ? 1u : 0u));

        cRZString qCase("closedoor"); // case-insensitive match for "CloseDoor"
        cRZString qMiss("NoSuchCommand");
        log.Add(Fmt("FindHit", CallSlot<void *>(face, 15, static_cast<const cIGZString *>(&qCase)) == &fc[1] ? 1u : 0u));
        log.Add(Fmt("FindMiss", CallSlot<void *>(face, 15, static_cast<const cIGZString *>(&qMiss)) == nullptr ? 1u : 0u));

        // QueueNewCommand (slot 16): fail + succeed.
        com.succeed = false;
        log.Add(Fmt("QNewFail",
                    uint32_t(CallSlot<bool>(face, 16, 0x4001u, 11u, static_cast<void *>(nullptr),
                                            static_cast<const cIGZString *>(&cN),
                                            static_cast<const cIGZString *>(&cD), 2u))));
        com.succeed = true;
        com.nextObjects = {&fc[4]};
        com.nextIndex = 0;
        log.Add(Fmt("QNewOk",
                    uint32_t(CallSlot<bool>(face, 16, 0x4001u, 11u, static_cast<void *>(&dummyTgt),
                                            static_cast<const cIGZString *>(&cN),
                                            static_cast<const cIGZString *>(&cD), 2u))));

        // QueueCommand (slot 17): nullptr, then QueueCommandByName (18), QueueCommandByNameWithParams (19),
        // QueueCommandByIndexWithParams (20) — both miss and hit!
        log.Add(Fmt("QNull", uint32_t(CallSlot<bool>(face, 17, static_cast<void *>(nullptr), 1u))));
        log.Add(Fmt("QNameMiss", uint32_t(CallSlot<bool>(face, 18, static_cast<const cIGZString *>(&qMiss), 1u))));
        log.Add(Fmt("QNameHit", uint32_t(CallSlot<bool>(face, 18, static_cast<const cIGZString *>(&qCase), 2u))));

        cRZString pStr("ParamText");
        log.Add(Fmt("QNamePMiss",
                    uint32_t(CallSlot<bool>(face, 19, static_cast<const cIGZString *>(&qMiss), 0x99u,
                                            static_cast<const cIGZString *>(&pStr), 1u))));
        cRZString qCmd0("cmdname"); // fc[0] was renamed to "CmdName" by CreateCommand
        log.Add(Fmt("QNamePHit",
                    uint32_t(CallSlot<bool>(face, 19, static_cast<const cIGZString *>(&qCmd0), 0x99u,
                                            static_cast<const cIGZString *>(&pStr), 1u))));
        log.Add(Fmt("QIdxPMiss",
                    uint32_t(CallSlot<bool>(face, 20, 99u, 0x88u, static_cast<const cIGZString *>(&pStr), 1u))));
        log.Add(Fmt("QIdxPHit",
                    uint32_t(CallSlot<bool>(face, 20, 0u, 0x77u, static_cast<const cIGZString *>(&pStr), 1u))));

        // HasPendingCommandNamed (21), HasPendingCommandId (22), GetPendingCommandCount (23).
        cRZString qSub("subaction");
        log.Add(Fmt("PendCount", CallSlot<uint32_t>(face, 23)));
        log.Add(Fmt("HasNameHit", uint32_t(CallSlot<bool>(face, 21, static_cast<const cIGZString *>(&qSub)))));
        log.Add(Fmt("HasNameMiss", uint32_t(CallSlot<bool>(face, 21, static_cast<const cIGZString *>(&qMiss)))));
        log.Add(Fmt("HasIdHit", uint32_t(CallSlot<bool>(face, 22, 0x2002u))));
        log.Add(Fmt("HasIdMiss", uint32_t(CallSlot<bool>(face, 22, 0x9999u))));

        // UpdatePendingCommands (24): tick multiple times (first fails TickDelay -> stays, second passes -> pops).
        CallSlot<void>(face, 24);
        log.Add(Fmt("PendAfter1", CallSlot<uint32_t>(face, 23)));
        CallSlot<void>(face, 24);
        log.Add(Fmt("PendAfter2", CallSlot<uint32_t>(face, 23)));

        // Also test UpdatePendingCommands on an empty target + HasPending* on empty target.
        void *emptyFace = side == 1 ? static_cast<void *>(cTSUICommandTarget::Create())
                                    : ctx.Original<void *(__cdecl *)()>(0x73e335)();
        CallSlot<uint32_t>(emptyFace, 1);
        log.Add(Fmt("EmptyHasN", uint32_t(CallSlot<bool>(emptyFace, 21, static_cast<const cIGZString *>(&qSub)))));
        log.Add(Fmt("EmptyHasI", uint32_t(CallSlot<bool>(emptyFace, 22, 0x2002u))));
        CallSlot<void>(emptyFace, 24);
        CallSlot<uint32_t>(emptyFace, 2);

        // Destroy target while both mCommands and mPendingCommands are non-empty (tests dtor cleanup of both!).
        log.Add(Fmt("FinalRelease", CallSlot<uint32_t>(face, 2)));

        for (int i = 0; i < 5; ++i) fakeRefs[side][i] = fc[i].refs;
        heapDelta[side] = allocs.Blocks();
        gPatchedExecLog = nullptr;
    }

    CompareLogs(ctx, "TSUICommandTarget", logs[0], logs[1]);
    for (int i = 0; i < 5; ++i) {
        if (fakeRefs[0][i] != 0 || fakeRefs[1][i] != 0) {
            ctx.Fail("TSUICommandTarget fake cmd %d refcount leak: orig=%d ours=%d", i, fakeRefs[0][i], fakeRefs[1][i]);
        }
    }
    if (heapDelta[0] != heapDelta[1]) {
        ctx.Fail("TSUICommandTarget heap delta mismatch: orig=%d ours=%d", heapDelta[0], heapDelta[1]);
    }
    for (int side = 0; side < 2; ++side) {
        FakeCOM com;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        com.createRealCommand = true;
        DirectorFrameworkScope scope(&com, nullptr);
        cRZString nm("LeakTgt"), ds("LeakTgtDesc");
        difftest::AllocationCounter leakCheck;
        void *f = side == 1 ? static_cast<void *>(cTSUICommandTarget::Create())
                            : ctx.Original<void *(__cdecl *)()>(0x73e335)();
        CallSlot<uint32_t>(f, 1);
        CallSlot<void *>(f, 11, 1u, 2u, static_cast<void *>(nullptr), static_cast<const cIGZString *>(&nm),
                         static_cast<const cIGZString *>(&ds));
        CallSlot<bool>(f, 18, static_cast<const cIGZString *>(&nm), 0u);
        CallSlot<void>(f, 24);
        CallSlot<uint32_t>(f, 2);
        if (leakCheck.Blocks() != 0) ctx.Fail("TSUICommandTarget side %d leaked %d blocks", side, leakCheck.Blocks());
    }
}

// =================================================================================================
// 3. cTSUICommandTargetWindow: ctor 0x73e620, dtor 0x73e668, deleting dtor 0x73e6b2, factory 0x73ed25,
//    QI 0x73f19d (+8 0x73f1da, +0x68 0x73f1e2), AsCommandTarget 0x73e6d9, SetWindow 0x73e6e5,
//    CreateCommand 0x73f1ea, CreateClickCommand 0x73e701, ExecuteCommand 0x73e923,
//    SendWindowMessageValues 0xb6e1f0.
// =================================================================================================
DIFF_TEST(TSUICommandTargetWindow_LifecycleAndExecute, 0x73e620)
{
    // Also covers: 0x73e668, 0x73e6b2, 0x73ed25, 0x73f19d, 0x73f1da, 0x73f1e2, 0x73e6d1, 0x73f216,
    // 0x242f65, 0x2430f8, 0x73e6d9, 0x73e6e5, 0x73e923, 0x73e701, 0x73f1ea, 0xb6e1f0.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    // A. Direct SendWindowMessageValues (0xb6e1f0) test: null window + real window (true and false return).
    {
        EventLog ml[2];
        for (int side = 0; side < 2; ++side) {
            FakeWin w;
            w.log = &ml[side];
            w.tag = 9;
            auto callSend = [&](ifaces::cIGZWin *win, uint32_t id, int32_t p1, int32_t p2, uint32_t p3) {
                return side == 1
                           ? SendWindowMessageValues(win, id, p1, p2, p3)
                           : ctx.Original<bool(__cdecl *)(ifaces::cIGZWin *, uint32_t, int32_t, int32_t, uint32_t)>(
                                 0xb6e1f0)(win, id, p1, p2, p3);
            };
            ml[side].Add(Fmt("SendNull", uint32_t(callSend(nullptr, 7, 1, 2, 3))));
            w.doMsgResult = true;
            ml[side].Add(Fmt("SendT", uint32_t(callSend(As<ifaces::cIGZWin>(&w), 0x13, -5, 17, 0xabcdu))));
            w.doMsgResult = false;
            ml[side].Add(Fmt("SendF", uint32_t(callSend(As<ifaces::cIGZWin>(&w), 3, 0x287259f6, 0x42, 1u))));
        }
        CompareLogs(ctx, "SendWindowMessageValues", ml[0], ml[1]);
    }

    // B. Placement constructor on seeded bytes + deleting destructor (flags=0).
    alignas(8) uint8_t buf[2][cTSUICommandTargetWindow::kSize];
    std::memset(buf[0], 0xd3, sizeof(buf[0]));
    std::memset(buf[1], 0xd3, sizeof(buf[1]));
    ctx.Original<void *(__thiscall *)(void *)>(0x73e620)(buf[0]);
    ::new (buf[1]) cTSUICommandTargetWindow();

    if (!vtpair::IsTableOf(ReadU32(buf[0], 0), vtpair::Side::Original, cTSUICommandTargetWindow::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 0), vtpair::Side::Ours, cTSUICommandTargetWindow::kOriginalVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[0], 8), vtpair::Side::Original,
                           cTSUICommandTargetWindow::kOriginalTargetVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 8), vtpair::Side::Ours, cTSUICommandTargetWindow::kOriginalTargetVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[0], 0x68), vtpair::Side::Original,
                           cTSUICommandTargetWindow::kOriginalTargetWindowVTable) ||
        !vtpair::IsTableOf(ReadU32(buf[1], 0x68), vtpair::Side::Ours,
                           cTSUICommandTargetWindow::kOriginalTargetWindowVTable) ||
        ReadU32(buf[0], 0x6c) != 0 || ReadU32(buf[1], 0x6c) != 0 || buf[0][0x70] != 0 || buf[1][0x70] != 0) {
        ctx.Fail("cTSUICommandTargetWindow ctor state mismatch");
        return;
    }
    CallSlot<void *>(buf[0], 3, 0u);
    CallSlot<void *>(buf[1], 3, 0u);

    // C. Full lifecycle, QI on all 3 faces, SetWindow/GetWindow/AsCommandTarget, CreateCommand/CreateClickCommand,
    //    and ExecuteCommand across every branch and switch arm.
    EventLog logs[2];
    std::string clickSnaps[2];
    int32_t heapDelta[2]{};
    int32_t refCheck[2][6]{};

    for (int side = 0; side < 2; ++side) {
        EventLog &log = logs[side];
        FakeWinMgr wm;
        wm.log = &log;
        FakeFramework fw;
        fw.log = &log;
        fw.winMgr = &wm;
        FakeCOM com;
        com.log = &log;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        com.createRealCommand = true;
        DirectorFrameworkScope scope(&com, &fw);

        FakeWin rootWin, childWin, directWin, notifyWin;
        FakeTextEdit teDirect, teChild;
        rootWin.log = childWin.log = directWin.log = notifyWin.log = &log;
        teDirect.log = teChild.log = &log;
        rootWin.tag = 1;
        rootWin.winId = 0x10;
        rootWin.width = 100;
        rootWin.height = 50;
        childWin.tag = 2;
        childWin.winId = 0x20;
        childWin.width = 41;   // odd width -> 20
        childWin.height = -15; // negative odd height -> -7 (checks signed / 2!)
        childWin.textEditFace = &teChild;
        directWin.tag = 3;
        directWin.winId = 0x30;
        directWin.width = 83;
        directWin.height = 37;
        notifyWin.tag = 4;
        notifyWin.winId = 0x40;
        teDirect.tag = 1;
        teChild.tag = 2;
        rootWin.children = {&childWin};
        childWin.parentWin = &rootWin;

        difftest::AllocationCounter allocs;

        void *winFace = side == 1 ? static_cast<void *>(cTSUICommandTargetWindow::Create())
                                  : ctx.Original<void *(__cdecl *)()>(0x73ed25)();
        void *primary = ByteAt(winFace, -0x68);
        void *targetFace = ByteAt(primary, 8);

        // AddRef/Release across all 3 faces (exercises +8 and +0x68 thunks).
        log.Add(Fmt("Add0", CallSlot<uint32_t>(primary, 1)));
        log.Add(Fmt("Add8", CallSlot<uint32_t>(targetFace, 1)));
        log.Add(Fmt("Add68", CallSlot<uint32_t>(winFace, 1)));
        log.Add(Fmt("Rel8", CallSlot<uint32_t>(targetFace, 2)));
        log.Add(Fmt("Rel68", CallSlot<uint32_t>(winFace, 2)));

        // QI across all 3 faces.
        for (int f = 0; f < 3; ++f) {
            void *qif = f == 0 ? primary : (f == 1 ? targetFace : winFace);
            log.Add(Fmt("QInull", uint32_t(CallSlot<bool>(qif, 0, cITSUICommandTargetWindow::kIID,
                                                          static_cast<void **>(nullptr)))));
            for (uint32_t iid : {1u, cITSUICommandTarget::kIID, cITSUICommandTargetWindow::kIID, 0xfeedfaceu}) {
                void *out = reinterpret_cast<void *>(uintptr_t(0x4c4c4c4cu));
                const bool ok = CallSlot<bool>(qif, 0, iid, &out);
                uint32_t code = ok ? uint32_t(ByteAt(out, 0) - ByteAt(primary, 0))
                                   : (out == reinterpret_cast<void *>(uintptr_t(0x4c4c4c4cu)) ? 0x4c4c4c4cu : 0xbadu);
                log.Add(Fmt("QI", uint32_t(f), iid, ok ? 1u : 0u, code));
                if (ok) CallSlot<uint32_t>(out, 2);
            }
        }

        // AsCommandTarget (slot 3), SetWindow (slot 4: null -> root -> root same-ptr -> child -> root), GetWindow (5).
        log.Add(Fmt("AsTarget", CallSlot<void *>(winFace, 3) == targetFace ? 1u : 0u));
        log.Add(Fmt("GetWinInit", CallSlot<void *>(winFace, 5) == nullptr ? 1u : 0u));
        log.Add(Fmt("SetWin1", uint32_t(CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), true))));
        log.Add(Fmt("SetWinSame", uint32_t(CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), false))));
        log.Add(Fmt("SetWin2", uint32_t(CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&childWin), true))));
        log.Add(Fmt("GetWin2", CallSlot<void *>(winFace, 5) == &childWin ? 1u : 0u));
        log.Add(Fmt("SetWinNull", uint32_t(CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(nullptr), false))));

        // CreateCommand (face +8 slot 11): non-click delegates to base, kCmdClickWindow calls CreateClickCommand (+0 slot 8).
        cRZString cN("ClickBtn");
        cRZString cD("ClickDesc");
        void *plainCmd = CallSlot<void *>(targetFace, 11, 0x11111111u, 0x20u, static_cast<void *>(&childWin),
                                          static_cast<const cIGZString *>(&cN), static_cast<const cIGZString *>(&cD));
        clickSnaps[side] = "PLAIN:" + SnapshotCommand(plainCmd);

        void *clickCmd = CallSlot<void *>(targetFace, 11, cTSUICommandTargetWindow::kCmdClickWindow, 0x20u,
                                          static_cast<void *>(&childWin), static_cast<const cIGZString *>(&cN),
                                          static_cast<const cIGZString *>(&cD));
        clickSnaps[side] += " | CLICK:" + SnapshotCommand(clickCmd);

        // CreateClickCommand when COM fails -> returns nullptr cleanly without adding subcommands.
        com.succeed = false;
        void *clickFail = CallSlot<void *>(primary, 8, cTSUICommandTargetWindow::kCmdClickWindow, 0x20u,
                                           static_cast<void *>(&childWin), static_cast<const cIGZString *>(&cN),
                                           static_cast<const cIGZString *>(&cD));
        log.Add(Fmt("ClickFail", clickFail == nullptr ? 1u : 0u));

        // ExecuteCommand (+0 slot 7):
        FakeCommand cmd;
        cmd.log = &log;
        cmd.tag = 1;

        // 1) null command, 2) null mWindow
        CallSlot<void>(primary, 7, static_cast<void *>(nullptr));
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));

        // 3) winMgr == nullptr -> clears mWindow!
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), false);
        fw.winMgr = nullptr;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        log.Add(Fmt("WinClearedNoMgr", CallSlot<void *>(winFace, 5) == nullptr ? 1u : 0u));

        // 4) mWindow not registered -> clears mWindow!
        fw.winMgr = &wm;
        wm.registered.clear();
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), false);
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        log.Add(Fmt("WinClearedUnreg", CallSlot<void *>(winFace, 5) == nullptr ? 1u : 0u));

        // 5) mWindow not visible -> clears mWindow!
        wm.registered = {&rootWin, &directWin};
        rootWin.visible = false;
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), false);
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        log.Add(Fmt("WinClearedHidden", CallSlot<void *>(winFace, 5) == nullptr ? 1u : 0u));

        // Now keep rootWin registered & visible for all command switch arms.
        rootWin.visible = true;
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&rootWin), false);

        // 6) All 6 mouse/hover commands: direct registered target, unregistered target -> child fallback,
        //    null target -> child found, null target -> child missing!
        const uint32_t mouseCmds[6] = {
            cTSUICommandTargetWindow::kCmdMouseEnter,    cTSUICommandTargetWindow::kCmdMouseExit,
            cTSUICommandTargetWindow::kCmdMouseDownLeft, cTSUICommandTargetWindow::kCmdMouseDownRight,
            cTSUICommandTargetWindow::kCmdMouseUpLeft,   cTSUICommandTargetWindow::kCmdMouseUpRight,
        };
        for (uint32_t mc : mouseCmds) {
            cmd.commandId = mc;
            // Direct registered target
            cmd.targetObject = &directWin;
            cmd.params[0] = 0x20;
            CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
            // Unregistered target -> falls back to child 0x20
            cmd.targetObject = &notifyWin;
            CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
            // Null target -> child 0x20 found
            cmd.targetObject = nullptr;
            CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
            // Null target -> missing child 0x999
            cmd.params[0] = 0x999;
            CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        }

        // 7) kCmdButtonClick (0x6c338215): handled by rootWin; rejected + userData=0; rejected + userData=notifyWin.
        cmd.commandId = cTSUICommandTargetWindow::kCmdButtonClick;
        cmd.params[0] = 0x555;
        rootWin.doMsgResult = true;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        rootWin.doMsgResult = false;
        rootWin.userData = 0;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        rootWin.userData = std::bit_cast<uint32_t>(static_cast<cIGZWin *>(&notifyWin));
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));

        // 8) kCmdSetText (0xec338576): direct textEdit target, null -> child textEdit found, null -> missing.
        cmd.commandId = cTSUICommandTargetWindow::kCmdSetText;
        cmd.strParam = "HelloSims2";
        cmd.targetObject = &teDirect;
        cmd.params[0] = 0x20;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        cmd.targetObject = nullptr;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));
        cmd.params[0] = 0x999;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));

        // 9) Unknown command ID -> falls through to base nop.
        cmd.commandId = 0x77777777u;
        CallSlot<void>(primary, 7, static_cast<void *>(&cmd));

        // Final Release deletes targetWindow while mWindow is non-null (verifies dtor releases mWindow!).
        log.Add(Fmt("FinalRel", CallSlot<uint32_t>(winFace, 2)));

        refCheck[side][0] = rootWin.refs;
        refCheck[side][1] = childWin.refs;
        refCheck[side][2] = directWin.refs;
        refCheck[side][3] = teDirect.refs;
        refCheck[side][4] = teChild.refs;
        refCheck[side][5] = wm.refs;
        heapDelta[side] = allocs.Blocks();
    }

    CompareLogs(ctx, "TSUICommandTargetWindow_Exec", logs[0], logs[1]);
    if (clickSnaps[0] != clickSnaps[1]) {
        ctx.Fail("CreateClickCommand snapshot mismatch:\n  orig=%s\n  ours=%s", clickSnaps[0].c_str(),
                 clickSnaps[1].c_str());
    }
    for (int i = 0; i < 6; ++i) {
        if (refCheck[0][i] != 0 || refCheck[1][i] != 0) {
            ctx.Fail("TSUICommandTargetWindow ref %d leak: orig=%d ours=%d", i, refCheck[0][i], refCheck[1][i]);
        }
    }
    if (heapDelta[0] != heapDelta[1]) {
        ctx.Fail("TSUICommandTargetWindow heap delta mismatch: orig=%d ours=%d", heapDelta[0], heapDelta[1]);
    }
    for (int side = 0; side < 2; ++side) {
        FakeCOM com;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        com.createRealCommand = true;
        DirectorFrameworkScope scope(&com, nullptr);
        cRZString nm("LeakWin"), ds("LeakWinDesc");
        difftest::AllocationCounter leakCheck;
        void *wf = side == 1 ? static_cast<void *>(cTSUICommandTargetWindow::Create())
                             : ctx.Original<void *(__cdecl *)()>(0x73ed25)();
        void *tf = CallSlot<void *>(wf, 3);
        CallSlot<uint32_t>(wf, 1);
        CallSlot<void *>(tf, 11, cTSUICommandTargetWindow::kCmdClickWindow, 1u, static_cast<void *>(nullptr),
                         static_cast<const cIGZString *>(&nm), static_cast<const cIGZString *>(&ds));
        CallSlot<uint32_t>(wf, 2);
        if (leakCheck.Blocks() != 0) {
            ctx.Fail("TSUICommandTargetWindow side %d leaked %d blocks", side, leakCheck.Blocks());
        }
    }
}

// =================================================================================================
// 4. cTSUICommandTargetWindow::FindCommand (0x73ed68) + helpers:
//    FindWindowByCaption (0x73ccff), FindWindowByCaptionVisitor (0x73cd65),
//    FindWindowByIdPath (0x73cdc4), CollectWindowsByIdVisitor (0x73cfde),
//    WindowSearchContext::~WindowSearchContext (0x73ca47).
// =================================================================================================
DIFF_TEST(TSUICommandTargetWindow_FindCommandAndHelpers, 0x73ed68)
{
    // Also covers: 0x73ccff, 0x73cd65, 0x73cdc4, 0x73cfde, 0x73ca47.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    EventLog logs[2];
    std::string results[2];
    int32_t heapDelta[2]{};
    int32_t refsLeft[2][8]{};

    for (int side = 0; side < 2; ++side) {
        EventLog &log = logs[side];
        FakeCOM com;
        com.log = &log;
        com.currentSideOurs = (side == 1);
        com.ctx = &ctx;
        com.createRealCommand = true;
        DirectorFrameworkScope scope(&com, nullptr);

        // Build a window tree:
        //   mainRoot (0x01, "Main")
        //     ├── outsideWin (0x50, "Outside")
        //     └── panelWin (0x10, "Panel") [bound to targetWindow]
        //           ├── hiddenDup (0x20, "Hidden", visible=false)
        //           ├── branchA (0x20, "BranchA", btn)
        //           │     └── leafNoMatch (0x99, "WrongLeaf")
        //           ├── branchB (0x20, "BranchB")
        //           │     └── deepText (0x30, "DeepEdit", textEdit)
        //           └── holder (0x40, "Holder")
        //                 └── deepBtn (0x35, "DeepBtn", btn)
        FakeWin mainRoot, outsideWin, panelWin, hiddenDup, branchA, leafNoMatch, branchB, deepText, holder, deepBtn;
        FakeTextEdit teDeep, tePanel;
        FakeBtn btnA, btnDeep;

        FakeWin *allWins[] = {&mainRoot, &outsideWin, &panelWin, &hiddenDup, &branchA,
                              &leafNoMatch, &branchB, &deepText, &holder, &deepBtn};
        uint32_t tag = 1;
        for (FakeWin *w : allWins) {
            w->log = &log;
            w->tag = tag++;
            w->mainWin = &mainRoot;
        }
        teDeep.log = tePanel.log = btnA.log = btnDeep.log = &log;
        teDeep.tag = 1;
        tePanel.tag = 2;
        btnA.tag = 1;
        btnDeep.tag = 2;

        mainRoot.winId = 0x01;
        mainRoot.caption = "Main";
        mainRoot.children = {&outsideWin, &panelWin};

        outsideWin.winId = 0x50;
        outsideWin.caption = "Outside";
        outsideWin.parentWin = &mainRoot;

        panelWin.winId = 0x10;
        panelWin.caption = "Panel";
        panelWin.parentWin = &mainRoot;
        panelWin.children = {&hiddenDup, &branchA, &branchB, &holder};

        hiddenDup.winId = 0x20;
        hiddenDup.caption = "Hidden";
        hiddenDup.visible = false;
        hiddenDup.parentWin = &panelWin;

        branchA.winId = 0x20;
        branchA.caption = "BranchA";
        branchA.btnFace = &btnA;
        branchA.parentWin = &panelWin;
        branchA.children = {&leafNoMatch};

        leafNoMatch.winId = 0x99;
        leafNoMatch.caption = "WrongLeaf";
        leafNoMatch.parentWin = &branchA;

        branchB.winId = 0x20;
        branchB.caption = "BranchB";
        branchB.parentWin = &panelWin;
        branchB.children = {&deepText};

        deepText.winId = 0x30;
        deepText.caption = "DeepEdit";
        deepText.textEditFace = &teDeep;
        deepText.parentWin = &branchB;

        holder.winId = 0x40;
        holder.caption = "Holder";
        holder.parentWin = &panelWin;
        holder.children = {&deepBtn};

        deepBtn.winId = 0x35;
        deepBtn.caption = "DeepBtn";
        deepBtn.btnFace = &btnDeep;
        deepBtn.parentWin = &holder;

        difftest::AllocationCounter allocs;

        // ---- A. Direct helper tests (0x73ccff, 0x73cd65, 0x73cdc4, 0x73cfde, 0x73ca47) ----
        auto callFindByCap = [&](const cIGZString *cap, cIGZWin *root, cIGZWin **out) {
            return side == 1
                       ? FindWindowByCaption(cap, root, out)
                       : ctx.Original<bool(__cdecl *)(const cIGZString *, cIGZWin *, cIGZWin **)>(0x73ccff)(cap, root,
                                                                                                             out);
        };
        auto callFindByPath = [&](const std::list<uint32_t> *path, cIGZWin *root, uint32_t iid, void **out,
                                  bool checkRoot) {
            return side == 1
                       ? FindWindowByIdPath(path, root, iid, out, checkRoot)
                       : ctx.Original<bool(__cdecl *)(const std::list<uint32_t> *, cIGZWin *, uint32_t, void **, bool)>(
                             0x73cdc4)(path, root, iid, out, checkRoot);
        };

        // FindWindowByCaption: direct hit, deep hit, case-sensitive miss, already-filled *out short-circuit.
        {
            cRZString q1("BranchA"), q2("DeepBtn"), q3("deepbtn");
            cIGZWin *out = nullptr;
            log.Add(Fmt("CapDirect", uint32_t(callFindByCap(&q1, &panelWin, &out)), out == &branchA ? 1u : 0u));
            if (out) { out->Release(); out = nullptr; }

            log.Add(Fmt("CapDeep", uint32_t(callFindByCap(&q2, &panelWin, &out)), out == &deepBtn ? 1u : 0u));
            // Call again with *out already non-null to cover the short-circuit branch in 0x73cd65!
            log.Add(Fmt("CapPreSet", uint32_t(callFindByCap(&q1, &panelWin, &out)), out == &deepBtn ? 1u : 0u));
            if (out) { out->Release(); out = nullptr; }

            log.Add(Fmt("CapCaseMiss", uint32_t(callFindByCap(&q3, &panelWin, &out)), out == nullptr ? 1u : 0u));
        }

        // FindWindowByIdPath: empty list, root match (single & multi), checkRoot=false, direct match with backtrack
        // (branchA fails 0x30 -> branchB succeeds 0x30), deep recursive fallback (0x35 not direct child of panelWin).
        {
            std::list<uint32_t> emptyPath;
            void *out = nullptr;
            log.Add(Fmt("PathEmpty", uint32_t(callFindByPath(&emptyPath, &panelWin, cIGZWin::kIid, &out, true))));

            std::list<uint32_t> rootOnly = {0x10};
            log.Add(Fmt("PathRoot1", uint32_t(callFindByPath(&rootOnly, &panelWin, cIGZWin::kIid, &out, true)),
                        out == &panelWin ? 1u : 0u));
            if (out) { static_cast<cIGZUnknown *>(out)->Release(); out = nullptr; }
            log.Add(Fmt("PathRootNoChk", uint32_t(callFindByPath(&rootOnly, &panelWin, cIGZWin::kIid, &out, false))));

            std::list<uint32_t> rootMulti = {0x10, 0x20, 0x30};
            log.Add(Fmt("PathRootMulti", uint32_t(callFindByPath(&rootMulti, &panelWin, cIGZWin::kIid, &out, true)),
                        out == &deepText ? 1u : 0u));
            if (out) { static_cast<cIGZUnknown *>(out)->Release(); out = nullptr; }

            // First matching sibling stops the loop (branchA and branchB both have ID 0x20).
            std::list<uint32_t> firstSib = {0x20};
            log.Add(Fmt("PathFirstSib", uint32_t(callFindByPath(&firstSib, &panelWin, cIGZWin::kIid, &out, false)),
                        out == &branchA ? 1u : 0u));
            if (out) { static_cast<cIGZUnknown *>(out)->Release(); out = nullptr; }

            // Deep descendant not at direct child level (forces mDirectChildrenOnly=false second pass in 0x73cdc4/0x73cfde!).
            std::list<uint32_t> deepOnly = {0x35};
            log.Add(Fmt("PathDeepRec", uint32_t(callFindByPath(&deepOnly, &panelWin, cIGZWin::kIid, &out, true)),
                        out == &deepBtn ? 1u : 0u));
            if (out) { static_cast<cIGZUnknown *>(out)->Release(); out = nullptr; }
        }

        // ---- B. cTSUICommandTargetWindow::FindCommand (0x73ed68) across every branch ----
        void *winFace = side == 1 ? static_cast<void *>(cTSUICommandTargetWindow::Create())
                                  : ctx.Original<void *(__cdecl *)()>(0x73ed25)();
        void *primary = ByteAt(winFace, -0x68);
        void *targetFace = ByteAt(primary, 8);
        CallSlot<uint32_t>(primary, 1);

        // Add a registered base command "StaticCmd" to verify mResolveWindowCommands == false delegates to base.
        cRZString staticName("StaticCmd");
        cRZString staticDesc("StaticDesc");
        CallSlot<void *>(targetFace, 11, 0x5555u, 1u, static_cast<void *>(nullptr),
                         static_cast<const cIGZString *>(&staticName), static_cast<const cIGZString *>(&staticDesc));

        // 1) mResolveWindowCommands == false -> delegates to cTSUICommandTarget::FindCommand.
        {
            cRZString q("staticcmd");
            void *c = CallSlot<void *>(targetFace, 15, static_cast<const cIGZString *>(&q));
            results[side] += "BASE:" + (c ? SnapshotCommand(c) : "null") + "\n";
        }

        // 2) mResolveWindowCommands == true, mWindow == nullptr -> nullptr.
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(nullptr), true);
        {
            cRZString q("Panel");
            void *c = CallSlot<void *>(targetFace, 15, static_cast<const cIGZString *>(&q));
            log.Add(Fmt("FindNoWin", c == nullptr ? 1u : 0u));
        }

        // Bind panelWin with mResolveWindowCommands = true.
        CallSlot<bool>(winFace, 4, static_cast<cIGZWin *>(&panelWin), true);

        auto runFind = [&](const char *tagName, const char *queryStr) {
            cRZString q(queryStr);
            void *c = CallSlot<void *>(targetFace, 15, static_cast<const cIGZString *>(&q));
            results[side] += std::string(tagName) + ":" + (c ? SnapshotCommand(c) : "null") + "\n";
        };

        // 3) Hex ID path found directly under mWindow -> TextEdit command (kCmdSetText).
        runFind("HexTextEdit", "0x20;0x30");
        // 4) Hex ID path found via mainRoot fallback & IsDescendantOf(panelWin) == true -> Button click command!
        runFind("HexMainDesc", "0x01;0x10;0x40;0x35");
        // 5) Hex ID path found via mainRoot fallback & equals panelWin itself -> Click command (non-btn, non-textedit).
        runFind("HexMainSelf", "0x01;0x10");
        // 6) Hex ID path found via mainRoot fallback but NOT descendant of panelWin (outsideWin) -> rejected (nullptr)!
        runFind("HexOutside", "0x01;0x50");
        // 7) Hex ID path with leading/missing match -> nullptr.
        runFind("HexMiss", "0xdead;0xbeef");
        // 8) Caption equal to mWindow's own caption ("Panel") -> Click command.
        runFind("CapSelf", "Panel");
        // 9) Caption found in descendant ("DeepEdit" -> TextEdit; "DeepBtn" -> Btn click).
        runFind("CapDescTE", "DeepEdit");
        runFind("CapDescBtn", "DeepBtn");
        // 10) Uppercase "0X20" does NOT match case-sensitive StartsWith("0x", 2, true) -> caption path -> miss.
        runFind("CapUpper0X", "0X20");
        // 11) "String" special case: when mWindow does NOT answer cIGZWinTextEdit -> nullptr.
        runFind("StrNoTE", "String");
        // 12) "String" special case: when mWindow DOES answer cIGZWinTextEdit -> sets caption to "String" & returns SetText cmd!
        panelWin.textEditFace = &tePanel;
        runFind("StrWithTE", "String");
        log.Add(std::string("PanelCapAfterStr:") + panelWin.caption.ToChar());

        CallSlot<uint32_t>(winFace, 2);

        refsLeft[side][0] = mainRoot.refs;
        refsLeft[side][1] = outsideWin.refs;
        refsLeft[side][2] = panelWin.refs;
        refsLeft[side][3] = branchA.refs;
        refsLeft[side][4] = deepText.refs;
        refsLeft[side][5] = deepBtn.refs;
        refsLeft[side][6] = teDeep.refs + tePanel.refs;
        refsLeft[side][7] = btnA.refs + btnDeep.refs;
        heapDelta[side] = allocs.Blocks();
    }

    CompareLogs(ctx, "TSUICommandTargetWindow_Find", logs[0], logs[1]);
    if (results[0] != results[1]) {
        ctx.Fail("TSUICommandTargetWindow_Find results mismatch:\n--- orig ---\n%s--- ours ---\n%s",
                 results[0].c_str(), results[1].c_str());
    }
    for (int i = 0; i < 8; ++i) {
        if (refsLeft[0][i] != 0 || refsLeft[1][i] != 0) {
            ctx.Fail("Find test ref %d leak: orig=%d ours=%d", i, refsLeft[0][i], refsLeft[1][i]);
        }
    }
    if (heapDelta[0] != heapDelta[1]) {
        ctx.Fail("Find test heap delta mismatch: orig=%d ours=%d", heapDelta[0], heapDelta[1]);
    }
}
