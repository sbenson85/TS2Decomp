// nGZCommandParser::cFileParser (lane IM): the command files a parser runs, and the watchers of their directories.
// src/gz/cFileParser.h has the layout.
#include "gz/cFileParser.h"

#include "app/IniFile.h"
#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "gz/cFileSource.h" // cIParserSource
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZFileName.h"
#include "rz/cRZMessage2Standard.h"

#include <cctype>
#include <new>
#include <string>

namespace nGZCommandParser {

namespace {

// The change filter a watched directory is given.
constexpr uint32_t kWatchFilter = 0x18;

// The parser's cIGZUnknown, its virtual base (found through the face's vbtable at +4).
cIGZUnknown *UnknownOf(cIBaseParser *parser)
{
    return static_cast<cIGZUnknown *>(parser);
}

// A cRZString local built and destroyed by the game's bodies (Construct / Destruct).
struct LocalString {
    union {
        cRZString value;
    };
    explicit LocalString(const char *text) { value.Construct(text); }
    ~LocalString() { value.Destruct(); }
    LocalString(const LocalString &) = delete;
    LocalString &operator=(const LocalString &) = delete;
};

} // namespace

// ---- the members' helpers ----

FileString::FileString()
{
    ::new (&value) cRZString();
}

FileString::FileString(const std::string &text)
{
    ::new (&value) cRZString(text);
}

FileString::FileString(const FileString &other)
{
    ::new (&value) cRZString(other.value);
}

FileString::~FileString()
{
    value.mString.~basic_string();
}

ParserRef::~ParserRef()
{
    if (p) UnknownOf(p)->Release();
}

WatcherRef::~WatcherRef()
{
    if (p) p->Release();
}

void WatcherRef::Assign(cIGZPersistDirectoryWatcher *other)
{
    cIGZPersistDirectoryWatcher *old = p;
    if (other == old) return;
    if (other) other->AddRef();
    p = other;
    if (old) old->Release();
}

// ---- the class ----

rz::cRZUnknown *__cdecl cFileParser::Create()
{
    return new cFileParser;
}

// What Shutdown does when still initialised, then the members: the stopwatch, the watchers (each released), the file list,
// the parser (released), and cRZUnknown.
cFileParser::~cFileParser()
{
    if (mInitialised) cFileParser::Shutdown();
}

// 0x1cf94583: this (the first face), counted through slot 1; anything else as cRZUnknown answers.
bool cFileParser::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kInterfaceId) {
        *out = static_cast<cIFileParser *>(this);
        AddRef();
        return true;
    }
    return rz::cRZUnknown::QueryInterface(riid, out);
}

uint32_t cFileParser::AddRef()
{
    return rz::cRZUnknown::AddRef();
}

uint32_t cFileParser::Release()
{
    return rz::cRZUnknown::Release();
}

bool cFileParser::Init()
{
    mInitialised = true;
    return true;
}

// Once initialised: the parser shut down (its slot 1) and let go, every watcher shut down (its slot 5) and the watchers
// dropped (released). False when not initialised.
bool cFileParser::Shutdown()
{
    if (!mInitialised) return false;
    mInitialised = false;
    if (mParser.p) {
        mParser.p->Shutdown();
        if (cIBaseParser *parser = mParser.p) {
            mParser.p = nullptr;
            UnknownOf(parser)->Release();
        }
    }
    for (auto &watcher : mWatchers) watcher.second.p->Shutdown();
    mWatchers.clear();
    return true;
}

// The current parser is shut down first (even when it is the one given), the new one held (counted), then initialised with
// `caseSensitive` (its slot 0).
void cFileParser::SetParser(cIBaseParser *parser, uint32_t caseSensitive)
{
    if (mParser.p) mParser.p->Shutdown();
    cIBaseParser *old = mParser.p;
    if (parser != old) {
        if (parser) UnknownOf(parser)->AddRef();
        mParser.p = parser;
        if (old) UnknownOf(old)->Release();
    }
    // Initialise reads the low byte only (0xb02880).
    if (mParser.p) mParser.p->Initialise(static_cast<uint8_t>(caseSensitive));
}

// The path is made absolute (inifile::AbsolutePathString) unless letters and ":/" start it (a URL-like "scheme:/"); the
// entry gets that path, the source's name for it (the parser's slot 50, then the source's slot 7) and flags bit 0. With
// flags bit 1 and a non-empty name, the name's drive and directory get a watcher unless they have one: the framework's
// class object (0xe953da68, 0xe953da64) initialised, pointed at this (the message target face), given the directory (filter
// 0x18, subdirectories) and started, then kept. The list is dirty after.
void cFileParser::AddFile(const char *path, uint32_t flags)
{
    LocalString full(path);
    const char *at = path;
    while (isalpha(static_cast<unsigned char>(*at))) ++at;
    if (!(at[0] == ':' && at[1] == '/')) inifile::AbsolutePathString(&full.value, &full.value);

    FileEntry entry{FileString(full.value.mString), FileString(), static_cast<bool>(flags & 1)};
    auto *source = static_cast<cIParserSource *>(mParser.p->GetSource());
    source->CanonicalPath(full.value.mString.c_str(), entry.resolved.Face());
    mFiles.push_back(entry);

    if ((flags & 2) && !entry.resolved.value.mString.empty()) {
        cRZFileName name(*entry.resolved.RZ());
        cRZString *directory = SplitDirectory(&name);
        cRZString *drive = SplitDrive(&name);
        FileString key(drive->mString + directory->mString);
        if (mWatchers.find(key.value.mString) == mWatchers.end()) {
            WatcherRef watcher;
            cIGZCOM *com = GZCOM();
            com->GetClassObject(cIGZPersistDirectoryWatcher::kClassId, cIGZPersistDirectoryWatcher::kIID,
                                reinterpret_cast<void **>(&watcher.p));
            if (watcher.p) {
                watcher.p->Init();
                watcher.p->SetTarget(static_cast<cIGZMessageTarget2 *>(this));
                watcher.p->SetDirectory(key.Face(), kWatchFilter, true);
                watcher.p->Start();
                mWatchers.try_emplace(key.value.mString).first->second.Assign(watcher.p);
            }
        }
    }
    mDirty = true;
}

// With a parser: restarted (its slot 8), each file run in turn (slot 12 with the path and 0) under the stopwatch; a
// cIGZExceptionBase from a required file marks the run failed (others are ignored; any other exception goes on up). When
// none failed the parser's slot 11; then the message server, when there is one, gets a "files ran" message carrying the
// parser's cIGZUnknown. The list is clean after. True when no required file failed.
bool cFileParser::RunFiles()
{
    bool failed = false;
    if (mParser.p) {
        mParser.p->RestartViaReset();
        for (uint32_t i = 0; i < mFiles.size(); ++i) {
            mStopwatch.value.Start();
            FileEntry &entry = mFiles[i];
            try {
                mParser.p->RunFile(entry.path.value.mString.c_str(), 0u);
            } catch (const cIGZExceptionBase &) {
                if (entry.required) failed = true;
            }
            float seconds;
            mStopwatch.value.ElapsedAsFloat(&seconds);
            ResetStopwatch(&mStopwatch.value);
        }
        // Slot 11, after every file ran without a required one failing.
        if (!failed) mParser.p->NoOp();
        if (auto *server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())) {
            // A cRZMessage2Standard in RZMemory (0x1c03b7); null when the allocation failed.
            auto *message = new cRZMessage2Standard;
            if (message) message->AddRef();
            message->SetType(kRanMessage);
            message->SetIGZUnknown(mParser.p ? UnknownOf(mParser.p) : nullptr);
            server->MessageSend(message);
            if (message) message->Release();
        }
    }
    mDirty = false;
    return !failed;
}

void cFileParser::SetDirty(bool dirty)
{
    mDirty = dirty;
}

cIBaseParser *cFileParser::GetParser()
{
    return mParser.p;
}

bool cFileParser::IsDirty()
{
    return mDirty;
}

// A watcher's "changed" message marks the list dirty.
bool cFileParser::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2Standard *>(message)->GetType() != kChangedMessage) return false;
    mDirty = true;
    return true;
}

// ---- helpers ----

cRZString *SplitDirectory(cRZFileName *name)
{
    if (name->mDir.mString.empty() && !name->mFull.mString.empty())
        cRZFileName::SplitInto(&name->mFull, nullptr, &name->mDir, nullptr, nullptr);
    cRZFileName::NormaliseDirectory(&name->mDir);
    return &name->mDir;
}

cRZString *SplitDrive(cRZFileName *name)
{
    if (name->mDrive.mString.empty() && !name->mFull.mString.empty())
        cRZFileName::SplitInto(&name->mFull, &name->mDrive, nullptr, nullptr, nullptr);
    cRZFileName::NormaliseDrive(&name->mDrive);
    return &name->mDrive;
}

void ResetStopwatch(cRZStopwatch *stopwatch)
{
    stopwatch->mStart = 0;
    stopwatch->mAccumulated = 0;
}

// ---- adapters ----

// The deleting destructor's two steps by hand (no name to call it by without dispatch).
cFileParser *__fastcall cFileParserAdapters::DeletingDestructor(cFileParser *self, void *, uint32_t flags)
{
    self->cFileParser::~cFileParser();
    if (flags & 1) ::operator delete(self, sizeof(cFileParser));
    return self;
}
void __fastcall cFileParserAdapters::Destructor(cFileParser *self, void *)
{
    self->cFileParser::~cFileParser();
}
bool __fastcall cFileParserAdapters::QueryInterface(cFileParser *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cFileParser::QueryInterface(riid, out);
}
bool __fastcall cFileParserAdapters::Init(cFileParser *self, void *)
{
    [[msvc::forceinline_calls]] return self->cFileParser::Init();
}
bool __fastcall cFileParserAdapters::Shutdown(cFileParser *self, void *)
{
    [[msvc::forceinline_calls]] return self->cFileParser::Shutdown();
}
void __fastcall cFileParserAdapters::SetParser(cFileParser *self, void *, cIBaseParser *parser, uint32_t caseSensitive)
{
    [[msvc::forceinline_calls]] self->cFileParser::SetParser(parser, caseSensitive);
}
void __fastcall cFileParserAdapters::AddFile(cFileParser *self, void *, const char *path, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->cFileParser::AddFile(path, flags);
}
bool __fastcall cFileParserAdapters::RunFiles(cFileParser *self, void *)
{
    [[msvc::forceinline_calls]] return self->cFileParser::RunFiles();
}
bool __fastcall cFileParserAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    [[msvc::forceinline_calls]] return static_cast<cFileParser *>(face)->cFileParser::DoMessage(message);
}
cRZString *__fastcall cFileParserAdapters::SplitDirectory(cRZFileName *name, void *)
{
    return nGZCommandParser::SplitDirectory(name);
}
cRZString *__fastcall cFileParserAdapters::SplitDrive(cRZFileName *name, void *)
{
    return nGZCommandParser::SplitDrive(name);
}
void __fastcall cFileParserAdapters::ResetStopwatch(cRZStopwatch *stopwatch, void *)
{
    nGZCommandParser::ResetStopwatch(stopwatch);
}

} // namespace nGZCommandParser
