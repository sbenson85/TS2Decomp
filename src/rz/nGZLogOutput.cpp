// nGZLog's output back ends (lane LY, F4; real classes since lane 261209h): the base's constructor, destructor and
// configuration text (slot 19), the default (stream) back end, the log file back end and the window caption back end,
// and the service's two slots that make back ends. The base's small slots are in nGZLogBackEndSlots.size.cpp.
#include "rz/nGZLog.h"

#include "game/import_slots.h"
#include "gz/cIGZFrameWork.h"
#include "rz/RZFileStreams.h"
#include "rz/Singleton_20ddfb.h"

#include <new>

#include <windows.h>

// The compiler's tables, constructors and destructors under the C names the hook rows, the vt_pairs registry and the
// owned-statics check use.
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cOutputBackEnd_vftable=??_7cOutputBackEnd@nGZLog@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cDefaultOutputBackEnd_vftable=??_7cDefaultOutputBackEnd@nGZLog@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cGZLogFileOutputBackEnd_vftable=??_7cGZLogFileOutputBackEnd@nGZLog@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZLog_cW32CaptionOutputBackEnd_vftable=??_7cW32CaptionOutputBackEnd@nGZLog@@6B@")
#pragma comment(linker, "/alternatename:_nGZLog_cOutputBackEnd_Constructor=??0cOutputBackEnd@nGZLog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nGZLog_cOutputBackEnd_Destructor=??1cOutputBackEnd@nGZLog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_nGZLog_cDefaultOutputBackEnd_Constructor=??0cDefaultOutputBackEnd@nGZLog@@QAE@PBDPAVcIGZOStream@@@Z")
#pragma comment(linker, "/alternatename:_nGZLog_cDefaultOutputBackEnd_Destructor=??1cDefaultOutputBackEnd@nGZLog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_nGZLog_cGZLogFileOutputBackEnd_Constructor=??0cGZLogFileOutputBackEnd@nGZLog@@QAE@PBD0EE@Z")
#pragma comment(linker, "/alternatename:_nGZLog_cGZLogFileOutputBackEnd_Destructor=??1cGZLogFileOutputBackEnd@nGZLog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_nGZLog_cW32CaptionOutputBackEnd_Constructor=??0cW32CaptionOutputBackEnd@nGZLog@@QAE@PBD@Z")
#pragma comment(linker, "/alternatename:_nGZLog_cW32CaptionOutputBackEnd_Destructor=??1cW32CaptionOutputBackEnd@nGZLog@@UAE@XZ")

namespace nGZLog {
namespace {

// The configuration text's words.
constexpr char kReporterWord[] = "logReporterProp ";
constexpr char kFormatterOption[] = " -formatter ";
constexpr char kFilterOption[] = " -filter ";
constexpr char kFlushOption[] = " -flush ";
constexpr char kSynchOption[] = " -synch ";
constexpr char kEnabledOption[] = " -enabled ";
constexpr char kTrue[] = "true";
constexpr char kFalse[] = "false";
constexpr char kNewline[] = "\n";
constexpr char kNoName[] = "\"\""; // a missing filter or formatter is written as a pair of quotes

// The caption back end: the framework's Win32 face (cIGZFrameWorkW32), which gives the main window.
constexpr uint32_t kWindowInterface = 0x23ea70a1;
constexpr uint32_t kCaptionLimit = 0x50;
constexpr IatSlot kIatIsWindow = &ts2_rva_d9a5c4;
constexpr IatSlot kIatSetWindowTextA = &ts2_rva_d9a598;
using IsWindowFn = BOOL(WINAPI *)(HWND);
using SetWindowTextAFn = BOOL(WINAPI *)(HWND, const char *);

} // namespace

// ---- the base ----------------------------------------------------------------------------------------

cOutputBackEnd::cOutputBackEnd() = default;
cOutputBackEnd::~cOutputBackEnd() noexcept(false) = default; // the members release in the original's order

void cOutputBackEnd::WriteConfig(cIGZOStream *stream)
{
    const char *filter = mFilter ? mFilter->Name() : kNoName;
    const char *formatter = mFormatter ? mFormatter->Name() : kNoName;
    stream->SetRZCharStr(kReporterWord);
    stream->SetGZStr(mText.AsInterface());
    stream->SetRZCharStr(kFormatterOption);
    stream->SetRZCharStr(formatter);
    stream->SetRZCharStr(kFilterOption);
    stream->SetRZCharStr(filter);
    stream->SetRZCharStr(kFlushOption);
    stream->SetSint32(mInterval);
    stream->SetRZCharStr(kSynchOption);
    stream->SetRZCharStr(mSynchronous ? kTrue : kFalse);
    stream->SetRZCharStr(kEnabledOption);
    stream->SetRZCharStr(mEnabled ? kTrue : kFalse);
    stream->SetRZCharStr(kNewline);
}

// ---- the default back end: a stream ---------------------------------------------------------------------

cDefaultOutputBackEnd::cDefaultOutputBackEnd(const char *name, cIGZOStream *stream)
{
    cOutputBackEnd::SetName(name); // the original calls the base's slot 10 directly
    mStream = stream;
}

cDefaultOutputBackEnd::~cDefaultOutputBackEnd() noexcept(false) = default;

void cDefaultOutputBackEnd::Output(cIGZLogRecord *record)
{
    if (!mStream) return;
    cRZString *text = mFormatter->Format(record);
    if (static_cast<uint8_t>(mStream->SetGZStr(text)) == 0) { // the original tests only al
        // The stream failed: drop it and turn this back end off.
        mStream = nullptr;
        SetEnabled(0);
        return;
    }
    if (FlushDue()) mStream->Flush();
}

// ---- the log file back end ----------------------------------------------------------------------------

cGZLogFileOutputBackEnd::cGZLogFileOutputBackEnd(const char *name, const char *path, uint8_t append, uint8_t deferOpen)
    : cDefaultOutputBackEnd(name, deferOpen ? nullptr : new cRZOFStream(path, 0, 0, 0, append)), mDeferOpen(deferOpen)
{
}

cGZLogFileOutputBackEnd::~cGZLogFileOutputBackEnd() noexcept(false) = default;

cRZOFStream *cGZLogFileOutputBackEnd::OpenStream() { return new cRZOFStream(*mPath.AsInterface(), 0, 0, 0, mAppend); }

void cGZLogFileOutputBackEnd::Output(cIGZLogRecord *record)
{
    if (mDeferOpen && !mStream) mStream = OpenStream();
    cDefaultOutputBackEnd::Output(record);
}

void cGZLogFileOutputBackEnd::Reopen()
{
    if (mAppend && mStream) return;
    mStream = nullptr;
    mStream = OpenStream();
}

// ---- the window caption back end ---------------------------------------------------------------------

cW32CaptionOutputBackEnd::cW32CaptionOutputBackEnd(const char *name)
{
    cOutputBackEnd::SetName(name); // the original calls the base's slot 10 directly
}

cW32CaptionOutputBackEnd::~cW32CaptionOutputBackEnd() noexcept(false) = default;

void cW32CaptionOutputBackEnd::Output(cIGZLogRecord *record)
{
    mLock.Lock();
    mCaption = *mFormatter->Format(record)->AsInterface();
    if (mCaption.Strlen() > kCaptionLimit) mCaption.mString.resize(kCaptionLimit, 0);
    for (uint32_t i = 0; i < mCaption.Strlen(); ++i) {
        if (mCaption.mString[i] == '\n') mCaption.mString[i] = ' ';
    }
    mLock.Unlock();
}

void cW32CaptionOutputBackEnd::Flush()
{
    mLock.Lock();
    if (!mCaption.mString.empty()) {
        cRZAutoRefCount<cIGZFrameWorkW32> window;
        if (RZFramework()->QueryInterface(kWindowInterface, window.AsPPVoid())) {
            HWND handle = static_cast<HWND>(window->GetMainHWND());
            if (handle && ImportSlot<IsWindowFn, kIatIsWindow>()(handle)) {
                ImportSlot<SetWindowTextAFn, kIatSetWindowTextA>()(handle, mCaption.ToChar());
                mCaption.mString.clear();
            }
        }
    }
    mLock.Unlock();
}

// ---- the service's slots that make back ends -------------------------------------------------------------

// ORIGINAL-BUG: both leak the new back end when `name` is already taken: AddOutput returns 0 before taking a
// reference, so the object (count 0) is never deleted (0xc9ce52, 0xc9caba).
uint8_t cService::AddStreamOutput(const char *name, cIGZOStream *stream)
{
    return AddOutput(name, new cDefaultOutputBackEnd(name, stream));
}

uint8_t cService::AddFileOutput(const char *name, const char *path, uint8_t append, uint8_t deferOpen)
{
    return AddOutput(name, new cGZLogFileOutputBackEnd(name, path, append, deferOpen));
}

// ---- the hook rows' entry points ---------------------------------------------------------------------------

template <class T> static T *DeleteBackEnd(T *backEnd, uint32_t flags)
{
    backEnd->T::~T();
    if (flags & 1) ::operator delete(backEnd, T::kSize);
    return backEnd;
}

cOutputBackEnd *__fastcall cOutputBackEndAdapters::DeletingDestructor(cOutputBackEnd *self, void *, uint32_t flags)
{
    return DeleteBackEnd(self, flags);
}
void __fastcall cOutputBackEndAdapters::WriteConfig(cOutputBackEnd *self, void *, cIGZOStream *stream)
{
    self->cOutputBackEnd::WriteConfig(stream);
}

cDefaultOutputBackEnd *__fastcall cDefaultOutputBackEndAdapters::DeletingDestructor(cDefaultOutputBackEnd *self, void *, uint32_t flags)
{
    return DeleteBackEnd(self, flags);
}
void __fastcall cDefaultOutputBackEndAdapters::Output(cDefaultOutputBackEnd *self, void *, cIGZLogRecord *record)
{
    self->cDefaultOutputBackEnd::Output(record);
}

cGZLogFileOutputBackEnd *__fastcall cGZLogFileOutputBackEndAdapters::DeletingDestructor(cGZLogFileOutputBackEnd *self, void *, uint32_t flags)
{
    return DeleteBackEnd(self, flags);
}
void __fastcall cGZLogFileOutputBackEndAdapters::Output(cGZLogFileOutputBackEnd *self, void *, cIGZLogRecord *record)
{
    self->cGZLogFileOutputBackEnd::Output(record);
}
void __fastcall cGZLogFileOutputBackEndAdapters::Reopen(cGZLogFileOutputBackEnd *self) { self->cGZLogFileOutputBackEnd::Reopen(); }

cW32CaptionOutputBackEnd *__fastcall cW32CaptionOutputBackEndAdapters::DeletingDestructor(cW32CaptionOutputBackEnd *self, void *, uint32_t flags)
{
    return DeleteBackEnd(self, flags);
}
void __fastcall cW32CaptionOutputBackEndAdapters::Output(cW32CaptionOutputBackEnd *self, void *, cIGZLogRecord *record)
{
    self->cW32CaptionOutputBackEnd::Output(record);
}
void __fastcall cW32CaptionOutputBackEndAdapters::Flush(cW32CaptionOutputBackEnd *self) { self->cW32CaptionOutputBackEnd::Flush(); }

uint8_t __fastcall cServiceAdapters::AddStreamOutput(cIService *face, void *, const char *name, cIGZOStream *stream)
{
    return static_cast<cService *>(face)->cService::AddStreamOutput(name, stream);
}
uint8_t __fastcall cServiceAdapters::AddFileOutput(cIService *face, void *, const char *name, const char *path, uint8_t append,
                                                      uint8_t deferOpen)
{
    return static_cast<cService *>(face)->cService::AddFileOutput(name, path, append, deferOpen);
}

} // namespace nGZLog
