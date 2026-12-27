// Differential tests for cTSTutorialParser (+ cTSTutorialEpisodeInfo and its 10 commands)
// and cTSAlbumLoader (+ cTSAlbumEntryLoader, Load, nTSUI::LoadAlbumById, nTSUI::FormatAlbumFilename).
//
// Verified RVAs:
//   cTSTutorialParser: 0x7c93b0, 0x7c9475, 0x7c9525, 0x7c9b14, 0x7c9af1, 0x7c9b24, 0x7c9547,
//     0x7c9fdf, 0x7c9b44, 0x7c95f2, 0x7c95fa, 0x7c9b64 (body 0x7c9b6c), 0x7dab22, 0x7daba0,
//     0x7dac19, 0x7dac3b, 0x7dac78, 0x7c965d, 0x7c9675, 0x7c9720, 0x7c9762, 0x7c9867, 0x7c9912,
//     0x7c9979, 0x7c99e0, 0x7c9a53, 0x7c9a83.
//   cTSAlbumLoader: 0x760001, 0x760163, 0x76020e, 0x7609fd, 0x7605c9, 0x7602bc, 0x7602e8,
//     0x760b1d, 0x60aaac, 0x60a674, 0x75ff8f, 0x7600ce, 0x7601ef, 0x76022d, 0x7609ee, 0x76032e,
//     0x760274.

#include "app/AppInit.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cArguments.h"
#include "gz/cBaseParser.h"
#include "gz/cGZExpatXmlParser.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZExpatXmlParser.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "ts_services_fixture.h"
#include "ui/cAlbumManager.h"
#include "ui/cTSAlbumLoader.h"
#include "ui/cTSTutorialParser.h"
#include "vt_pairs.h"

#include <Windows.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <list>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;

// ---- Vtable pairs -----------------------------------------------------------------------------------

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kTutorialAndAlbumVtPairs[] = {
    {"cTSTutorialParser", cTSTutorialParser::kPrimaryVTable, &OwnVTable<cTSTutorialParser, 0>},
    {"cTSTutorialParser+448", cTSTutorialParser::kUnknownVTable, &OwnVTable<cTSTutorialParser, 448>},
    {"cTSTutorialParser+456", cTSTutorialParser::kParserVTable, &OwnVTable<cTSTutorialParser, 456>},
    {"cTSTutorialEpisodeInfo", cTSTutorialEpisodeInfo::kPrimaryVTable, &OwnVTable<cTSTutorialEpisodeInfo, 0>},
    {"cTSTutorialEpisodeInfo+8", cTSTutorialEpisodeInfo::kInfoVTable, &OwnVTable<cTSTutorialEpisodeInfo, 8>},
    {"cTSAlbumLoader", cTSAlbumLoader::kContentVTable, &OwnVTable<cTSAlbumLoader, 0>},
    {"cTSAlbumLoader+4", cTSAlbumLoader::kCommentVTable, &OwnVTable<cTSAlbumLoader, 4>},
    {"cTSAlbumLoader+8", cTSAlbumLoader::kDefaultVTable, &OwnVTable<cTSAlbumLoader, 8>},
    {"cTSAlbumLoader+12", cTSAlbumLoader::kDtdVTable, &OwnVTable<cTSAlbumLoader, 12>},
    {"cTSAlbumLoader+16", cTSAlbumLoader::kExtEntityVTable, &OwnVTable<cTSAlbumLoader, 16>},
    {"cTSAlbumLoader+20", cTSAlbumLoader::kPiVTable, &OwnVTable<cTSAlbumLoader, 20>},
    {"cTSAlbumEntryLoader", cTSAlbumEntryLoader::kContentVTable, &OwnVTable<cTSAlbumEntryLoader, 0>},
    {"cTSAlbumEntryLoader+4", cTSAlbumEntryLoader::kCommentVTable, &OwnVTable<cTSAlbumEntryLoader, 4>},
    {"cTSAlbumEntryLoader+8", cTSAlbumEntryLoader::kDefaultVTable, &OwnVTable<cTSAlbumEntryLoader, 8>},
    {"cTSAlbumEntryLoader+12", cTSAlbumEntryLoader::kDtdVTable, &OwnVTable<cTSAlbumEntryLoader, 12>},
    {"cTSAlbumEntryLoader+16", cTSAlbumEntryLoader::kExtEntityVTable, &OwnVTable<cTSAlbumEntryLoader, 16>},
    {"cTSAlbumEntryLoader+20", cTSAlbumEntryLoader::kPiVTable, &OwnVTable<cTSAlbumEntryLoader, 20>},
};
REGISTER_VT_PAIRS(kTutorialAndAlbumVtPairs);

// ---- Shared fake logging & helpers ------------------------------------------------------------------

std::vector<std::string> gLog;

void LogMsg(const char *msg) { gLog.emplace_back(msg); }

void LogFmt(const char *prefix, uint32_t value)
{
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s:%08x", prefix, value);
    gLog.emplace_back(buf);
}

void LogStr(const char *prefix, const char *s)
{
    std::string entry(prefix);
    entry.push_back(':');
    entry.append(s ? s : "<null>");
    gLog.push_back(entry);
}

// ---- Minimal fakes for cTSTutorialParser ------------------------------------------------------------

class FakeBuffer : public cIGZUnknown {
public:
    uint32_t refs = 1;
    uint32_t tag = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        LogFmt("buf.AddRef", tag);
        return ++refs;
    }
    uint32_t Release() override
    {
        LogFmt("buf.Release", tag);
        return refs > 0 ? --refs : 0;
    }
};

class FakeBufferResource : public cIGZPersistBufferResource {
public:
    uint32_t refs = 1;
    bool queryOk = true;
    FakeBuffer *buffer = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        LogMsg("bufres.Release");
        return refs > 0 ? --refs : 0;
    }
    cIGZBuffer *GetBuffer() override { return nullptr; }
    bool QueryBuffer(uint32_t iid, void **out) override
    {
        LogFmt("bufres.QueryBuffer", iid);
        if (!queryOk || !buffer) {
            return false;
        }
        *out = buffer;
        buffer->AddRef();
        return true;
    }
    void SetBuffer(cIGZBuffer *) override {}
};

class FakeStringSet : public cIGZUnknown {
public:
    uint32_t refs = 1;
    bool returnOk = true;
    std::string reply;
    uint32_t lastIndex = 0;
    int32_t lastLang = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        LogMsg("strset.AddRef");
        return ++refs;
    }
    uint32_t Release() override
    {
        LogMsg("strset.Release");
        return refs > 0 ? --refs : 0;
    }
    virtual void Slot3() {}
    virtual void Slot4() {}
    virtual void Slot5() {}
    virtual void Slot6() {}
    virtual bool GetStringInto(cIGZString *out, uint32_t index, int32_t lang)
    {
        lastIndex = index;
        lastLang = lang;
        LogFmt("strset.GetStringInto", index);
        LogFmt("strset.GetStringInto.lang", static_cast<uint32_t>(lang));
        if (!returnOk) {
            return false;
        }
        out->FromChar(reply.c_str(), static_cast<uint32_t>(reply.size()));
        return true;
    }
};

class FakePersistSystem {
public:
    struct VTable {
        void *slots[11];
    };
    const VTable *vt;
    uint32_t groupReply = 0x12345678;
    bool getResourceOk = true;
    FakeStringSet *stringSet = nullptr;
    uint32_t lastKey[4]{};
    uint32_t lastIid = 0;

    static uint32_t __fastcall GetResource(FakePersistSystem *self, void *, const uint32_t *key, uint32_t iid,
                                           void **out, uint32_t a4, uint32_t a5)
    {
        std::memcpy(self->lastKey, key, sizeof(self->lastKey));
        self->lastIid = iid;
        LogFmt("ps.GetRes.type", key[0]);
        LogFmt("ps.GetRes.grp", key[1]);
        LogFmt("ps.GetRes.inst", key[2]);
        LogFmt("ps.GetRes.res", key[3]);
        LogFmt("ps.GetRes.iid", iid);
        LogFmt("ps.GetRes.flags", a4 ^ a5);
        if (!self->getResourceOk || !self->stringSet) {
            return 0;
        }
        *out = self->stringSet;
        self->stringSet->AddRef();
        return 1;
    }
    static uint32_t __fastcall GetGroupIdForPathChars(FakePersistSystem *self, void *, const char *path)
    {
        LogStr("ps.GetGroup", path);
        return self->groupReply;
    }

    FakePersistSystem()
    {
        static VTable kVt{};
        kVt.slots[5] = reinterpret_cast<void *>(&GetResource);
        kVt.slots[10] = reinterpret_cast<void *>(&GetGroupIdForPathChars);
        vt = &kVt;
    }
};

FakeBufferResource *gFakeBufRes = nullptr;
bool gFakeResMgrGetOk = true;
bool gFakeHasFramework = true;

class FakePersistResourceManager {
public:
    struct VTable {
        void *slots[6];
    };
    const VTable *vt;
    uint32_t lastKey[4]{};

    static uint32_t __fastcall Release(FakePersistResourceManager *, void *)
    {
        LogMsg("prm.Release");
        return 1;
    }
    static uint32_t __fastcall GetResource(FakePersistResourceManager *self, void *, const uint32_t *key, uint32_t iid,
                                           void **out, uint32_t a4, uint32_t a5)
    {
        std::memcpy(self->lastKey, key, sizeof(self->lastKey));
        LogFmt("prm.GetRes.type", key[0]);
        LogFmt("prm.GetRes.grp", key[1]);
        LogFmt("prm.GetRes.inst", key[2]);
        LogFmt("prm.GetRes.res", key[3]);
        LogFmt("prm.GetRes.iid", iid);
        LogFmt("prm.GetRes.flags", a4 ^ a5);
        if (!gFakeResMgrGetOk || !gFakeBufRes) {
            return 0;
        }
        *out = gFakeBufRes;
        gFakeBufRes->AddRef();
        return 1;
    }
    FakePersistResourceManager()
    {
        static VTable kVt{};
        kVt.slots[2] = reinterpret_cast<void *>(&Release);
        kVt.slots[3] = reinterpret_cast<void *>(&GetResource);
        vt = &kVt;
    }
};

FakePersistResourceManager gFakePrm;

class FakeFramework {
public:
    struct VTable {
        void *slots[6];
    };
    const VTable *vt;
    static bool __fastcall GetSystemService(FakeFramework *, void *, uint32_t svc, uint32_t iid, void **out)
    {
        LogFmt("fw.GetSvc", svc);
        LogFmt("fw.GetIid", iid);
        if (svc == kPersistResourceManagerService && iid == kPersistResourceManagerIid) {
            *out = &gFakePrm;
            return true;
        }
        return false;
    }
    FakeFramework()
    {
        static VTable kVt{};
        kVt.slots[5] = reinterpret_cast<void *>(&GetSystemService);
        vt = &kVt;
    }
};

FakeFramework gFakeFramework;

class ScopedPersistCache {
public:
    explicit ScopedPersistCache(void *ptr) : mPrev(ts2_rva_10faf6c) { ts2_rva_10faf6c = ptr; }
    ~ScopedPersistCache() { ts2_rva_10faf6c = mPrev; }

private:
    void *mPrev;
};

cIGZFrameWork *__cdecl StandFramework()
{
    return gFakeHasFramework ? reinterpret_cast<cIGZFrameWork *>(&gFakeFramework) : nullptr;
}

bool __cdecl NoOptionText(uint32_t, cIGZString *, uint32_t, uint32_t, int32_t) { return false; }

// ---- Minimal fakes for cTSAlbumLoader ---------------------------------------------------------------

template <class T> T *Unexpected(const char *slot)
{
    LogMsg(slot);
    return nullptr;
}

class FakeAlbumEntry : public nTSUI::cIAlbumEntry {
public:
    uint32_t refs = 1;
    uint32_t textResId = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        LogMsg("entry.AddRef");
        return ++refs;
    }
    uint32_t Release() override
    {
        LogMsg("entry.Release");
        return refs > 0 ? --refs : 0;
    }
    void SetTitle(const char *s) override { LogStr("entry.Title", s); }
    void SetFamilyName(const char *s) override { LogStr("entry.FamilyName", s); }
    void SetThumbnailFilename(const char *s) override { LogStr("entry.Thumb", s); }
    void SetSnapshot(const char *s) override { LogStr("entry.Snapshot", s); }
    void SetText(const char *s) override { LogStr("entry.Text", s); }
    // Slots the loader does not call: each logs, so a call on either side shows.
    cIGZString *GetTitle() override { return Unexpected<cIGZString>("entry.GetTitle"); }
    cIGZString *GetFamilyName() override { return Unexpected<cIGZString>("entry.GetFamilyName"); }
    void SetTime(const uint32_t *) override { LogMsg("entry.SetTime"); }
    const uint32_t *GetTime() override { return Unexpected<uint32_t>("entry.GetTime"); }
    void SetDate(const appbase::cRZDate *) override { LogMsg("entry.SetDate"); }
    const appbase::cRZDate *GetDate() override { return Unexpected<appbase::cRZDate>("entry.GetDate"); }
    cIGZString *GetThumbnailFilename() override { return Unexpected<cIGZString>("entry.GetThumbnailFilename"); }
    cIGZString *GetSnapshot() override { return Unexpected<cIGZString>("entry.GetSnapshot"); }
    cIGZString *GetText() override { return Unexpected<cIGZString>("entry.GetText"); }
    void SetTextResourceId(uint32_t id) override
    {
        textResId = id;
        LogFmt("entry.SetTextResId", id);
    }
    uint32_t GetTextResourceId() override
    {
        LogFmt("entry.GetTextResId", textResId);
        return textResId;
    }
};

class FakeAlbum : public nTSUI::cIAlbum {
public:
    uint32_t refs = 1;
    KeywordList keywords;
    bool returnNullKeywords = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        LogMsg("album.AddRef");
        return ++refs;
    }
    uint32_t Release() override
    {
        LogMsg("album.Release");
        return refs > 0 ? --refs : 0;
    }
    void SetId(uint32_t id) override { LogFmt("album.Id", id); }
    bool AddEntry(nTSUI::cIAlbumEntry *entry, int32_t idx) override
    {
        LogFmt("album.AddEntry", static_cast<uint32_t>(idx));
        return entry != nullptr;
    }
    void SetLinkName(const char *s) override { LogStr("album.LinkName", s); }
    KeywordList *GetKeywords() override
    {
        LogMsg("album.GetKeywords");
        return returnNullKeywords ? nullptr : &keywords;
    }
    void SetUploadDescription(const char *s) override { LogStr("album.UploadDesc", s); }
    void SetNeighborhoodName(const char *s) override { LogStr("album.Neighborhood", s); }
    void SetLotId(uint32_t id) override { LogFmt("album.LotId", id); }
    void SetLotName(const char *s) override { LogStr("album.LotName", s); }
    void SetFamilyName(const char *s) override { LogStr("album.FamilyName", s); }
    void SetFamilyId(uint32_t id) override { LogFmt("album.FamilyId", id); }
    void SetTitle(const char *s) override { LogStr("album.Title", s); }
    bool SetStyle(uint32_t style) override
    {
        LogFmt("album.Style", style);
        return true;
    }
    void SetThumbnailFilename(const char *s) override { LogStr("album.Thumb", s); }
    void SetDirty(bool dirty) override { LogFmt("album.SetDirty", dirty ? 1u : 0u); }
    // Slots the loader does not call: each logs, so a call on either side shows.
    uint32_t GetId() override { return Unasked("album.GetId"); }
    uint32_t GetEntryCount() override { return Unasked("album.GetEntryCount"); }
    nTSUI::cIAlbumEntry *GetEntry(uint32_t) override { return Unexpected<nTSUI::cIAlbumEntry>("album.GetEntry"); }
    bool CreateEntry(int32_t) override { return Unasked("album.CreateEntry") != 0; }
    bool RemoveEntry(int32_t) override { return Unasked("album.RemoveEntry") != 0; }
    bool ClearEntries() override { return Unasked("album.ClearEntries") != 0; }
    bool UnidentifiedSlot11(uint32_t, uint32_t) override
    {
        LogMsg("album.Slot11");
        return false;
    }
    bool CollectPictureNames(PictureNames *) override { return Unasked("album.CollectPictureNames") != 0; }
    cIGZString *GetLinkName() override { return Unexpected<cIGZString>("album.GetLinkName"); }
    cIGZString *GetUploadDescription() override { return Unexpected<cIGZString>("album.GetUploadDescription"); }
    cIGZString *GetNeighborhoodName() override { return Unexpected<cIGZString>("album.GetNeighborhoodName"); }
    uint32_t GetLotId() override { return Unasked("album.GetLotId"); }
    cIGZString *GetLotName() override { return Unexpected<cIGZString>("album.GetLotName"); }
    cIGZString *GetFamilyName() override { return Unexpected<cIGZString>("album.GetFamilyName"); }
    uint32_t GetFamilyId() override { return Unasked("album.GetFamilyId"); }
    cIGZString *GetTitle() override { return Unexpected<cIGZString>("album.GetTitle"); }
    uint32_t GetStyle() override { return Unasked("album.GetStyle"); }
    cIGZString *GetThumbnailFilename() override { return Unexpected<cIGZString>("album.GetThumbnailFilename"); }
    bool IsDirty() override { return Unasked("album.IsDirty") != 0; }

private:
    static uint32_t Unasked(const char *slot)
    {
        LogMsg(slot);
        return 0;
    }
};

class FakeXmlParser : public cIGZExpatXmlParser {
public:
    uint32_t refs = 1;
    bool parseOk = true;
    cIGZExpatContentHandler *content = nullptr;
    cIGZExpatCommentHandler *comment = nullptr;
    cIGZExpatDefaultHandler *defaultHandler = nullptr;
    cIGZExpatDtdHandler *dtd = nullptr;
    cIGZExpatExternalEntityReferenceHandler *ext = nullptr;
    cIGZExpatProcessingInstructionHandler *pi = nullptr;

    void DetachAll()
    {
        if (content) { content->Release(); content = nullptr; }
        if (ext) { ext->Release(); ext = nullptr; }
        if (dtd) { dtd->Release(); dtd = nullptr; }
        if (comment) { comment->Release(); comment = nullptr; }
        if (defaultHandler) { defaultHandler->Release(); defaultHandler = nullptr; }
        if (pi) { pi->Release(); pi = nullptr; }
    }
    ~FakeXmlParser() { DetachAll(); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        LogMsg("xml.AddRef");
        return ++refs;
    }
    uint32_t Release() override
    {
        LogMsg("xml.Release");
        return refs > 0 ? --refs : 0;
    }
    bool Parse(const char *data, uint32_t len, bool isFinal) override
    {
        LogFmt("xml.Parse.len", len);
        LogFmt("xml.Parse.final", isFinal ? 1u : 0u);
        (void)data;
        return parseOk;
    }
    void *GetBuffer(uint32_t) override { return nullptr; }
    bool ParseBuffer(uint32_t, bool) override { return false; }
    bool SetEncoding(const cIGZString &) override { return true; }
    bool SetIgnoreNamespaces(bool) override { return true; }
    bool SetContentHandler(cIGZExpatContentHandler *h) override
    {
        if (content) content->Release();
        content = h;
        if (content) content->AddRef();
        LogFmt("xml.SetContent", h ? 1u : 0u);
        return true;
    }
    bool SetExternalEntityReferenceHandler(cIGZExpatExternalEntityReferenceHandler *h) override
    {
        if (ext) ext->Release();
        ext = h;
        if (ext) ext->AddRef();
        LogFmt("xml.SetExt", h ? 1u : 0u);
        return true;
    }
    bool SetDtdHandler(cIGZExpatDtdHandler *h) override
    {
        if (dtd) dtd->Release();
        dtd = h;
        if (dtd) dtd->AddRef();
        LogFmt("xml.SetDtd", h ? 1u : 0u);
        return true;
    }
    bool SetCommentHandler(cIGZExpatCommentHandler *h) override
    {
        if (comment) comment->Release();
        comment = h;
        if (comment) comment->AddRef();
        LogFmt("xml.SetComment", h ? 1u : 0u);
        return true;
    }
    bool SetDefaultHandler(cIGZExpatDefaultHandler *h) override
    {
        if (defaultHandler) defaultHandler->Release();
        defaultHandler = h;
        if (defaultHandler) defaultHandler->AddRef();
        LogFmt("xml.SetDefault", h ? 1u : 0u);
        return true;
    }
    bool SetProcessingInstructionHandler(cIGZExpatProcessingInstructionHandler *h) override
    {
        if (pi) pi->Release();
        pi = h;
        if (pi) pi->AddRef();
        LogFmt("xml.SetPI", h ? 1u : 0u);
        return true;
    }
    void PushHandlers(const char *name) override { LogStr("xml.Push", name); }
    void PopHandlers() override { LogMsg("xml.Pop"); }
    uint32_t GetErrorCode() override
    {
        LogMsg("xml.GetErrCode");
        return 2;
    }
    bool GetErrorString(cIGZString &out, uint32_t code) override
    {
        LogFmt("xml.GetErrStr", code);
        out.FromChar("err", 3);
        return true;
    }
    int32_t GetCurrentLineNumber() override
    {
        LogMsg("xml.GetLine");
        return 1;
    }
    int32_t GetCurrentColumnNumber() override
    {
        LogMsg("xml.GetCol");
        return 2;
    }
    int32_t GetCurrentByteIndex() override
    {
        LogMsg("xml.GetIdx");
        return 3;
    }
    int32_t GetCurrentByteCount() override
    {
        LogMsg("xml.GetCnt");
        return 4;
    }
    bool SetBase(const cIGZString &) override { return true; }
    bool GetBase(cIGZString &) override { return true; }
};

FakeAlbum *gFakeAlbum = nullptr;
FakeAlbumEntry *gFakeEntry = nullptr;
FakeXmlParser *gFakeXml = nullptr;
bool gFakeAlbumOk = true;
bool gFakeXmlOk = true;

class FakeGZCOM : public cIGZCOM {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void **out) override
    {
        LogFmt("com.clsid", clsid);
        LogFmt("com.iid", iid);
        if (clsid == nTSUI::cIAlbum::kClassId && iid == nTSUI::cIAlbum::kIid) {
            if (!gFakeAlbumOk || !gFakeAlbum) {
                return 0;
            }
            *out = gFakeAlbum;
            gFakeAlbum->AddRef();
            return 1;
        }
        if (clsid == nTSUI::cIAlbumEntry::kClassId && iid == nTSUI::cIAlbumEntry::kIid) {
            if (!gFakeEntry) {
                return 0;
            }
            *out = gFakeEntry;
            gFakeEntry->AddRef();
            return 1;
        }
        if (clsid == 0x6b6b01d1 && iid == cIGZExpatXmlParser::kIid) {
            if (!gFakeXmlOk || !gFakeXml) {
                return 0;
            }
            *out = gFakeXml;
            gFakeXml->AddRef();
            return 1;
        }
        return 0;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &) override { return false; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return false; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }
};

FakeGZCOM gFakeCom;
cIGZCOM *__cdecl StandGZCOM() { return &gFakeCom; }

void *RawSlot(void *obj, size_t slot)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt[slot];
}

// Helper to create/delete a temporary XML file inside the difftest file sandbox.
std::string WriteTempXml(const char *tag, const std::string &contents)
{
    const std::wstring wname = std::wstring(L"ts2_album_test_") + std::wstring(tag, tag + std::strlen(tag)) + L".xml";
    const std::wstring wpath = difftest::SandboxPath(wname);
    FILE *fp = _wfopen(wpath.c_str(), L"wb");
    if (fp) {
        if (!contents.empty()) {
            std::fwrite(contents.data(), 1, contents.size(), fp);
        }
        std::fclose(fp);
    }
    char utf8[MAX_PATH * 2]{};
    WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), -1, utf8, static_cast<int>(sizeof(utf8)), nullptr, nullptr);
    return utf8;
}

// ---- cTSTutorialParser tests ------------------------------------------------------------------------

DIFF_TEST(UITutorialParser_EpisodeInfoLifecycleAndSlots, 0x7dab22)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7dab22);
    auto *origMem = static_cast<uint8_t *>(::operator new(cTSTutorialEpisodeInfo::kSize));
    std::memset(origMem, 0xaa, cTSTutorialEpisodeInfo::kSize);
    long long epCtorBlocksA = 0;
    {
        AllocationCounter allocA;
        origCtor(origMem);
        allocA.Stop();
        epCtorBlocksA = allocA.Blocks();
    }
    auto *origInfo = reinterpret_cast<cITSTutorialEpisodeInfo *>(origMem + 8);
    auto *origUnk = reinterpret_cast<cIGZUnknown *>(origMem);

    auto *ourMem = static_cast<uint8_t *>(::operator new(cTSTutorialEpisodeInfo::kSize));
    long long epCtorBlocksB = 0;
    cTSTutorialEpisodeInfo *ourObj = nullptr;
    {
        AllocationCounter allocB;
        ourObj = new (ourMem) cTSTutorialEpisodeInfo();
        allocB.Stop();
        epCtorBlocksB = allocB.Blocks();
    }
    ++ctx.cases;
    if (epCtorBlocksA != epCtorBlocksB) {
        ctx.Fail("cTSTutorialEpisodeInfo ctor alloc count mismatch: %lld/%lld", epCtorBlocksA, epCtorBlocksB);
    }
    auto *ourInfo = static_cast<cITSTutorialEpisodeInfo *>(ourObj);
    auto *ourUnk = static_cast<cRZUnknown *>(ourObj);

    // Keep refcount >= 1 across QueryInterface/Release checks so refcount doesn't hit 0 mid-test.
    origUnk->AddRef();
    ourUnk->AddRef();

    const uint32_t iids[] = {0, 1, cITSTutorialEpisodeInfo::kIid, 0xdeadbeef};
    for (uint32_t iid : iids) {
        void *oa = nullptr;
        void *ob = nullptr;
        const bool ra = origUnk->QueryInterface(iid, &oa);
        const bool rb = ourUnk->QueryInterface(iid, &ob);
        ++ctx.cases;
        const int offA = oa ? static_cast<int>(static_cast<uint8_t *>(oa) - origMem) : -1;
        const int offB = ob ? static_cast<int>(static_cast<uint8_t *>(ob) - reinterpret_cast<uint8_t *>(ourObj)) : -1;
        if (ra != rb || offA != offB) {
            ctx.Fail("QI 0x%x mismatch: %d/%d off %d/%d", iid, ra, rb, offA, offB);
        }
        if (oa) {
            origUnk->Release();
        }
        if (ob) {
            ourUnk->Release();
        }
    }
    // Null out-pointer check.
    if (origInfo->QueryInterface(cITSTutorialEpisodeInfo::kIid, nullptr) !=
        ourInfo->QueryInterface(cITSTutorialEpisodeInfo::kIid, nullptr)) {
        ctx.Fail("QI null out mismatch");
    }

    cRZString title("TitleA"), desc("DescB"), prefix("N001"), lot("LotC");
    FakeBuffer buf;
    gLog.clear();
    origInfo->SetId(42);
    origInfo->SetEpisodeGroup(7);
    origInfo->SetRewardObjectGuid(0x11223344);
    origInfo->SetAutoMoveInFamily(true);
    origInfo->SetUnidentified90(99);
    origInfo->SetTitle(*title.AsInterface());
    origInfo->SetDescription(*desc.AsInterface());
    origInfo->SetNeighborhoodPrefix(*prefix.AsInterface());
    origInfo->SetLotName(*lot.AsInterface());
    origInfo->SetThumbnail(reinterpret_cast<cIGZBuffer *>(&buf));
    const auto logA = gLog;

    gLog.clear();
    ourInfo->SetId(42);
    ourInfo->SetEpisodeGroup(7);
    ourInfo->SetRewardObjectGuid(0x11223344);
    ourInfo->SetAutoMoveInFamily(true);
    ourInfo->SetUnidentified90(99);
    ourInfo->SetTitle(*title.AsInterface());
    ourInfo->SetDescription(*desc.AsInterface());
    ourInfo->SetNeighborhoodPrefix(*prefix.AsInterface());
    ourInfo->SetLotName(*lot.AsInterface());
    ourInfo->SetThumbnail(reinterpret_cast<cIGZBuffer *>(&buf));
    const auto logB = gLog;

    ++ctx.cases;
    if (logA != logB || origInfo->GetId() != ourInfo->GetId() ||
        origInfo->GetEpisodeGroup() != ourInfo->GetEpisodeGroup() ||
        origInfo->GetRewardObjectGuid() != ourInfo->GetRewardObjectGuid() ||
        origInfo->GetAutoMoveInFamily() != ourInfo->GetAutoMoveInFamily() ||
        origInfo->GetUnidentified90() != ourInfo->GetUnidentified90() ||
        std::strcmp(origInfo->GetTitle()->ToChar(), ourInfo->GetTitle()->ToChar()) != 0 ||
        std::strcmp(origInfo->GetDescription()->ToChar(), ourInfo->GetDescription()->ToChar()) != 0 ||
        std::strcmp(origInfo->GetNeighborhoodPrefix()->ToChar(), ourInfo->GetNeighborhoodPrefix()->ToChar()) != 0 ||
        std::strcmp(origInfo->GetLotName()->ToChar(), ourInfo->GetLotName()->ToChar()) != 0 ||
        origInfo->GetThumbnail() != ourInfo->GetThumbnail()) {
        ctx.Fail("episode info getter/setter mismatch");
    }

    // Deleting destructor (slot 3 on +0).
    using DelDtor = void(__thiscall *)(void *, uint32_t);
    reinterpret_cast<DelDtor>(RawSlot(origMem, 3))(origMem, 1);
    delete ourObj;
}

DIFF_TEST(UITutorialParser_CtorSlotsAndCommands, 0x7c93b0)
{
    // Make sure CachedServiceGetter returns our fake (and test null via setting cache to null with no framework).
    svcfx::AllocatorScope allocator;
    shape::StandIn fwStand{0x1427b5, &RZFramework, &StandFramework};
    gFakeHasFramework = false;

    auto origCtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x7c93b0);
    auto *origMem = static_cast<uint8_t *>(::operator new(cTSTutorialParser::kSize));
    std::memset(origMem, 0, cTSTutorialParser::kSize);
    origCtor(origMem, 1);
    auto *origFace = reinterpret_cast<nGZCommandParser::cIBaseParser *>(origMem + 456);

    auto *ourObj = new cTSTutorialParser();
    auto *ourFace = static_cast<nGZCommandParser::cIBaseParser *>(ourObj);

    using GetCountFn = uint32_t(__thiscall *)(void *);
    using GetAtFn = cITSTutorialEpisodeInfo *(__thiscall *)(void *, uint32_t);
    using GetCurFn = cITSTutorialEpisodeInfo *(__thiscall *)(void *);
    using CreateEpFn = bool(__thiscall *)(void *);
    using LoadStrFn = bool(__thiscall *)(void *, const char *, uint32_t);
    using GetStrFn = bool(__thiscall *)(void *, uint32_t, cIGZString *);

    // Empty state checks.
    ++ctx.cases;
    if (reinterpret_cast<GetCountFn>(RawSlot(origMem, 5))(origMem) != ourObj->GetEpisodeCount() ||
        reinterpret_cast<GetAtFn>(RawSlot(origMem, 6))(origMem, 0) != ourObj->GetEpisodeAt(0) ||
        reinterpret_cast<GetCurFn>(RawSlot(origMem, 7))(origMem) != ourObj->GetCurrentEpisode()) {
        ctx.Fail("empty state mismatch");
    }

    // Initialise twice (second returns false).
    const bool initA1 = origFace->Initialise(0);
    const bool initB1 = ourFace->Initialise(0);
    const bool initA2 = origFace->Initialise(0);
    const bool initB2 = ourFace->Initialise(0);
    ++ctx.cases;
    if (initA1 != initB1 || initA2 != initB2 || origFace->CommandCount() != ourFace->CommandCount()) {
        ctx.Fail("Initialise mismatch: (%d,%d) vs (%d,%d), cmds %u/%u", initA1, initA2, initB1, initB2,
                 origFace->CommandCount(), ourFace->CommandCount());
    }

    const char *const kCmdNames[] = {
        "TextResource", "Episode", "TitleTextIndex", "ThumbnailResource", "DescriptionTextIndex",
        "EpisodeGroup", "NeighborhoodPrefix", "LotName", "RewardObjectGUID", "AutoMoveInFamily",
    };
    for (const char *name : kCmdNames) {
        ++ctx.cases;
        if (origFace->HasCommand(name) != ourFace->HasCommand(name) || !ourFace->HasCommand(name)) {
            ctx.Fail("HasCommand(%s) mismatch", name);
        }
    }

    // Commands with no current episode should be no-ops.
    const char *const kNoEpLines[] = {
        "TitleTextIndex 1", "ThumbnailResource 0x10 0x20", "DescriptionTextIndex 2",
        "EpisodeGroup 3", "NeighborhoodPrefix N001", "LotName TestLot",
        "RewardObjectGUID 0x1234", "AutoMoveInFamily",
    };
    for (const char *line : kNoEpLines) {
        origFace->RunLine(line);
        ourFace->RunLine(line);
    }
    ++ctx.cases;
    if (ourObj->GetEpisodeCount() != 0 || reinterpret_cast<GetCountFn>(RawSlot(origMem, 5))(origMem) != 0) {
        ctx.Fail("no-episode commands created episode");
    }

    // Direct GetString with null mStringSet.
    cRZString tmpA, tmpB;
    ++ctx.cases;
    if (reinterpret_cast<GetStrFn>(RawSlot(origMem, 10))(origMem, 1, tmpA.AsInterface()) !=
        ourObj->GetString(1, tmpB.AsInterface())) {
        ctx.Fail("GetString without mStringSet mismatch");
    }

    // LoadStringSet with null persist system.
    {
        ScopedPersistCache nullCache(nullptr);
        ++ctx.cases;
        if (reinterpret_cast<LoadStrFn>(RawSlot(origMem, 9))(origMem, "pkg", 5) != ourObj->LoadStringSet("pkg", 5)) {
            ctx.Fail("LoadStringSet null persist mismatch");
        }
    }

    // Happy path: all 10 commands + Reset + second episode + out-of-bounds GetEpisodeAt.
    FakePersistSystem ps;
    FakeStringSet ss;
    ss.reply = "EpisodeText";
    ps.stringSet = &ss;
    ScopedPersistCache persistCache(&ps);

    FakeBuffer buf;
    buf.tag = 0x77;
    FakeBufferResource bufRes;
    bufRes.buffer = &buf;
    gFakeBufRes = &bufRes;
    gFakeResMgrGetOk = true;
    gFakeHasFramework = true;

    const char *const kLines[] = {
        "TextResource tutorial.package 100",
        "Episode 1",
        "TitleTextIndex 1",
        "DescriptionTextIndex 2",
        "EpisodeGroup 5",
        "NeighborhoodPrefix E001",
        "LotName TutorialHouse",
        "RewardObjectGUID 0x0a0b0c0d",
        "AutoMoveInFamily",
        "ThumbnailResource 0x1111 0x2222",
        "Episode 2",
    };

    gLog.clear();
    for (const char *line : kLines) {
        origFace->RunLine(line);
    }
    const auto logA = gLog;

    gLog.clear();
    for (const char *line : kLines) {
        ourFace->RunLine(line);
    }
    const auto logB = gLog;

    ++ctx.cases;
    const uint32_t countA = reinterpret_cast<GetCountFn>(RawSlot(origMem, 5))(origMem);
    const uint32_t countB = ourObj->GetEpisodeCount();
    if (logA != logB || countA != countB || countB != 2) {
        ctx.Fail("commands mismatch: counts %u/%u, logs %zu/%zu", countA, countB, logA.size(), logB.size());
    }

    cITSTutorialEpisodeInfo *epA = reinterpret_cast<GetAtFn>(RawSlot(origMem, 6))(origMem, 0);
    cITSTutorialEpisodeInfo *epB = ourObj->GetEpisodeAt(0);
    ++ctx.cases;
    if (!epA || !epB || epA->GetId() != epB->GetId() || epA->GetEpisodeGroup() != epB->GetEpisodeGroup() ||
        epA->GetRewardObjectGuid() != epB->GetRewardObjectGuid() ||
        epA->GetAutoMoveInFamily() != epB->GetAutoMoveInFamily() ||
        std::strcmp(epA->GetTitle()->ToChar(), epB->GetTitle()->ToChar()) != 0 ||
        std::strcmp(epA->GetDescription()->ToChar(), epB->GetDescription()->ToChar()) != 0 ||
        std::strcmp(epA->GetNeighborhoodPrefix()->ToChar(), epB->GetNeighborhoodPrefix()->ToChar()) != 0 ||
        std::strcmp(epA->GetLotName()->ToChar(), epB->GetLotName()->ToChar()) != 0 ||
        epA->GetThumbnail() != epB->GetThumbnail()) {
        ctx.Fail("episode 0 fields mismatch");
    }

    // Last valid index (size - 1) and exact boundary out-of-bounds (size, 99) GetEpisodeAt.
    ++ctx.cases;
    cITSTutorialEpisodeInfo *epLastA = reinterpret_cast<GetAtFn>(RawSlot(origMem, 6))(origMem, 1);
    cITSTutorialEpisodeInfo *epLastB = ourObj->GetEpisodeAt(1);
    if (!epLastA || !epLastB || epLastA->GetId() != epLastB->GetId()) {
        ctx.Fail("episode 1 (last valid index) mismatch");
    }
    ++ctx.cases;
    if (reinterpret_cast<GetAtFn>(RawSlot(origMem, 6))(origMem, 2) != ourObj->GetEpisodeAt(2) ||
        reinterpret_cast<GetAtFn>(RawSlot(origMem, 6))(origMem, 99) != ourObj->GetEpisodeAt(99)) {
        ctx.Fail("GetEpisodeAt OOB mismatch");
    }

    // Reloading string set releases previous mStringSet.
    gLog.clear();
    const bool lsA = reinterpret_cast<LoadStrFn>(RawSlot(origMem, 9))(origMem, "other.package", 200);
    const auto lsLogA = gLog;
    gLog.clear();
    const bool lsB = ourObj->LoadStringSet("other.package", 200);
    const auto lsLogB = gLog;
    ++ctx.cases;
    if (lsA != lsB || lsLogA != lsLogB) {
        ctx.Fail("LoadStringSet reload mismatch");
    }

    // ThumbnailResource error branches: no framework, GetResource fail, QueryBuffer fail.
    gFakeHasFramework = false;
    origFace->RunLine("ThumbnailResource 1 2");
    ourFace->RunLine("ThumbnailResource 1 2");
    gFakeHasFramework = true;
    gFakeResMgrGetOk = false;
    origFace->RunLine("ThumbnailResource 1 2");
    ourFace->RunLine("ThumbnailResource 1 2");
    gFakeResMgrGetOk = true;
    bufRes.queryOk = false;
    bool threwA = false, threwB = false;
    try { origFace->RunLine("ThumbnailResource 1 2"); } catch (...) { threwA = true; }
    try { ourFace->RunLine("ThumbnailResource 1 2"); } catch (...) { threwB = true; }
    bufRes.queryOk = true;
    ++ctx.cases;
    if (threwA != threwB || !threwB) {
        ctx.Fail("ThumbnailResource throw mismatch: %d/%d", threwA, threwB);
    }

    // TextResource, TitleTextIndex, DescriptionTextIndex failure throws.
    ss.returnOk = false;
    threwA = threwB = false;
    try { origFace->RunLine("TitleTextIndex 1"); } catch (...) { threwA = true; }
    try { ourFace->RunLine("TitleTextIndex 1"); } catch (...) { threwB = true; }
    if (threwA != threwB || !threwB) ctx.Fail("TitleTextIndex throw mismatch");
    threwA = threwB = false;
    try { origFace->RunLine("DescriptionTextIndex 1"); } catch (...) { threwA = true; }
    try { ourFace->RunLine("DescriptionTextIndex 1"); } catch (...) { threwB = true; }
    if (threwA != threwB || !threwB) ctx.Fail("DescriptionTextIndex throw mismatch");
    ps.getResourceOk = false;
    threwA = threwB = false;
    try { origFace->RunLine("TextResource bad.package 1"); } catch (...) { threwA = true; }
    try { ourFace->RunLine("TextResource bad.package 1"); } catch (...) { threwB = true; }
    if (threwA != threwB || !threwB) ctx.Fail("TextResource throw mismatch");

    // Reset clears episodes and releases mStringSet.
    gLog.clear();
    origFace->Reset();
    const auto rstLogA = gLog;
    gLog.clear();
    ourFace->Reset();
    const auto rstLogB = gLog;
    ++ctx.cases;
    if (rstLogA != rstLogB || ourObj->GetEpisodeCount() != 0 ||
        reinterpret_cast<GetCountFn>(RawSlot(origMem, 5))(origMem) != 0) {
        ctx.Fail("Reset mismatch");
    }

    // AllocationCounter::Blocks() parity on CreateNewEpisode.
    long long blocksA = 0;
    long long blocksB = 0;
    {
        AllocationCounter allocA;
        reinterpret_cast<CreateEpFn>(RawSlot(origMem, 8))(origMem);
        allocA.Stop();
        blocksA = allocA.Blocks();
    }
    {
        AllocationCounter allocB;
        ourObj->CreateNewEpisode();
        allocB.Stop();
        blocksB = allocB.Blocks();
    }
    ++ctx.cases;
    if (blocksA != blocksB) {
        ctx.Fail("CreateNewEpisode allocation count mismatch: %lld/%lld", blocksA, blocksB);
    }

    // Deleting destructor (slot 0 on +0).
    using DelDtor = void(__thiscall *)(void *, uint32_t);
    reinterpret_cast<DelDtor>(RawSlot(origMem, 0))(origMem, 1);
    delete ourObj;

    gFakeBufRes = nullptr;
}

// ---- cTSAlbumLoader tests ---------------------------------------------------------------------------

DIFF_TEST(UIAlbumLoader_InterfacesAndDefaultSlots, 0x760001)
{
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x760001);
    auto *origMem = static_cast<uint8_t *>(::operator new(cTSAlbumLoader::kSize));
    std::memset(origMem, 0xcc, cTSAlbumLoader::kSize);
    origCtor(origMem);
    auto *ourObj = new cTSAlbumLoader();
    auto *ourMem = reinterpret_cast<uint8_t *>(ourObj);

    const uint32_t iids[] = {
        1,
        cTSAlbumLoader::kIidContent,
        cTSAlbumLoader::kIidComment,
        cTSAlbumLoader::kIidDefault,
        cTSAlbumLoader::kIidDtd,
        cTSAlbumLoader::kIidExtEntity,
        cTSAlbumLoader::kIidPi,
        0xdeadbeef,
    };
    const size_t faces[] = {0, 4, 8, 12, 16, 20};
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using AddRefFn = uint32_t(__thiscall *)(void *);
    using RelFn = uint32_t(__thiscall *)(void *);

    for (size_t face : faces) {
        void *oFace = origMem + face;
        void *uFace = ourMem + face;
        for (uint32_t iid : iids) {
            void *oa = nullptr;
            void *ob = nullptr;
            const bool ra = reinterpret_cast<QiFn>(RawSlot(oFace, 0))(oFace, iid, &oa);
            const bool rb = reinterpret_cast<QiFn>(RawSlot(uFace, 0))(uFace, iid, &ob);
            ++ctx.cases;
            const int offA = oa ? static_cast<int>(static_cast<uint8_t *>(oa) - origMem) : -1;
            const int offB = ob ? static_cast<int>(static_cast<uint8_t *>(ob) - ourMem) : -1;
            if (ra != rb || offA != offB) {
                ctx.Fail("face +%zu QI 0x%x mismatch: %d/%d off %d/%d", face, iid, ra, rb, offA, offB);
            }
            if (oa) reinterpret_cast<RelFn>(RawSlot(oa, 2))(oa);
            if (ob) reinterpret_cast<RelFn>(RawSlot(ob, 2))(ob);
        }
        const uint32_t rA = reinterpret_cast<AddRefFn>(RawSlot(oFace, 1))(oFace);
        const uint32_t rB = reinterpret_cast<AddRefFn>(RawSlot(uFace, 1))(uFace);
        const uint32_t dA = reinterpret_cast<RelFn>(RawSlot(oFace, 2))(oFace);
        const uint32_t dB = reinterpret_cast<RelFn>(RawSlot(uFace, 2))(uFace);
        ++ctx.cases;
        if (rA != rB || dA != dB) {
            ctx.Fail("face +%zu AddRef/Release mismatch", face);
        }
    }

    // Default returning-true slots across all 6 faces.
    auto *oContent = reinterpret_cast<cIGZExpatContentHandler *>(origMem);
    auto *uContent = static_cast<cIGZExpatContentHandler *>(ourObj);
    auto *oComment = reinterpret_cast<cIGZExpatCommentHandler *>(origMem + 4);
    auto *uComment = static_cast<cIGZExpatCommentHandler *>(ourObj);
    auto *oDefault = reinterpret_cast<cIGZExpatDefaultHandler *>(origMem + 8);
    auto *uDefault = static_cast<cIGZExpatDefaultHandler *>(ourObj);
    auto *oDtd = reinterpret_cast<cIGZExpatDtdHandler *>(origMem + 12);
    auto *uDtd = static_cast<cIGZExpatDtdHandler *>(ourObj);
    auto *oExt = reinterpret_cast<cIGZExpatExternalEntityReferenceHandler *>(origMem + 16);
    auto *uExt = static_cast<cIGZExpatExternalEntityReferenceHandler *>(ourObj);
    auto *oPi = reinterpret_cast<cIGZExpatProcessingInstructionHandler *>(origMem + 20);
    auto *uPi = static_cast<cIGZExpatProcessingInstructionHandler *>(ourObj);

    using Slot13Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);
    ++ctx.cases;
    if (oContent->StartCdataSection() != uContent->StartCdataSection() ||
        oContent->EndCdataSection() != uContent->EndCdataSection() ||
        oContent->UnidentifiedSlot8(1, 2) != uContent->UnidentifiedSlot8(1, 2) ||
        oContent->UnidentifiedSlot9(3) != uContent->UnidentifiedSlot9(3) ||
        oContent->InternalParsedEntityDecl("a", "b") != uContent->InternalParsedEntityDecl("a", "b") ||
        oContent->NotationDecl("a", "b", "c", "d") != uContent->NotationDecl("a", "b", "c", "d") ||
        reinterpret_cast<Slot13Fn>(RawSlot(origMem, 13))(origMem, 1, 2, 3) != ourObj->UnidentifiedSlot13(1, 2, 3) ||
        oComment->Comment("hi") != uComment->Comment("hi") ||
        oDefault->Default("hello", 5) != uDefault->Default("hello", 5) ||
        oDtd->UnparsedEntityDecl("a", "b", "c", "d", "e") != uDtd->UnparsedEntityDecl("a", "b", "c", "d", "e") ||
        oExt->UnidentifiedExternalEntityReference(1, 2, 3, 4, 5) !=
            uExt->UnidentifiedExternalEntityReference(1, 2, 3, 4, 5) ||
        oPi->ProcessingInstruction("t", "d") != uPi->ProcessingInstruction("t", "d")) {
        ctx.Fail("default handler slot mismatch");
    }

    // Release from 1 -> 0 deletes both objects.
    reinterpret_cast<AddRefFn>(RawSlot(origMem, 1))(origMem);
    reinterpret_cast<AddRefFn>(RawSlot(ourMem, 1))(ourMem);
    if (reinterpret_cast<RelFn>(RawSlot(origMem, 2))(origMem) !=
        reinterpret_cast<RelFn>(RawSlot(ourMem, 2))(ourMem)) {
        ctx.Fail("final release mismatch");
    }
}

DIFF_TEST(UIAlbumLoader_TagsEntryAndWhitespace, 0x7605c9)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn comStand{0x1ae18d, &GZCOM, &StandGZCOM};

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x760001);
    auto *origMem = static_cast<uint8_t *>(::operator new(cTSAlbumLoader::kSize));
    origCtor(origMem);
    auto *origLoader = reinterpret_cast<cTSAlbumLoader *>(origMem);
    auto *ourLoader = new cTSAlbumLoader();

    FakeAlbum albumA, albumB;
    FakeXmlParser xmlA, xmlB;
    FakeAlbumEntry entryA, entryB;

    origLoader->mBuffer = new char[256];
    ourLoader->mBuffer = new char[256];
    origLoader->mAlbum = &albumA;
    ourLoader->mAlbum = &albumB;
    origLoader->mParser = &xmlA;
    ourLoader->mParser = &xmlB;
    albumA.AddRef();
    albumB.AddRef();
    xmlA.AddRef();
    xmlB.AddRef();

    struct TagCase {
        const char *tag;
        const char *val;
    };
    const TagCase kAlbumTags[] = {
        {"ID", "0x2a"},
        {"LotName", "SunnyLot"},
        {"FamilyName", "Goth"},
        {"FamilyId", "123"},
        {"LinkName", "link_a"},
        {"LotID", "0x10"},
        {"NeighborhoodName", "Pleasantview"},
        {"ThumbnailFilename", "thumb.png"},
        {"Style", "Blog"},
        {"Style", "Album"},
        {"Style", "Blog2"},
        {"Title", "MyTitle"},
        {"Keyword", "tag1"},
        {"Keyword", " \n  "},
        {"UploadDescription", "desc text"},
        {"UnknownTag", "ignored"},
    };

    gLog.clear();
    gLog.reserve(256);
    long long tagBlocksA = 0;
    {
        AllocationCounter allocA;
        for (const TagCase &tc : kAlbumTags) {
            ++ctx.cases;
            origLoader->StartElement(tc.tag, nullptr, 0, 0);
            origLoader->CharacterData(tc.val, static_cast<uint32_t>(std::strlen(tc.val)));
            origLoader->EndElement(tc.tag);
        }
        allocA.Stop();
        tagBlocksA = allocA.Blocks();
    }
    const auto logA = gLog;

    gLog.clear();
    long long tagBlocksB = 0;
    {
        AllocationCounter allocB;
        for (const TagCase &tc : kAlbumTags) {
            ourLoader->StartElement(tc.tag, nullptr, 0, 0);
            ourLoader->CharacterData(tc.val, static_cast<uint32_t>(std::strlen(tc.val)));
            ourLoader->EndElement(tc.tag);
        }
        allocB.Stop();
        tagBlocksB = allocB.Blocks();
    }
    const auto logB = gLog;

    ++ctx.cases;
    if (logA != logB || albumA.keywords.size() != albumB.keywords.size() || tagBlocksA != tagBlocksB) {
        ctx.Fail("album tag handling mismatch: kw %zu/%zu, blocks %lld/%lld", albumA.keywords.size(),
                 albumB.keywords.size(), tagBlocksA, tagBlocksB);
    }
    auto itA = albumA.keywords.begin();
    auto itB = albumB.keywords.begin();
    for (; itA != albumA.keywords.end() && itB != albumB.keywords.end(); ++itA, ++itB) {
        if (std::strcmp((*itA)->ToChar(), (*itB)->ToChar()) != 0) {
            ctx.Fail("keyword text mismatch: '%s' vs '%s'", (*itA)->ToChar(), (*itB)->ToChar());
        }
    }

    // Split CharacterData across two chunks to verify mLength advances by exact length.
    gLog.clear();
    origLoader->StartElement("LotName", nullptr, 0, 0);
    origLoader->CharacterData("Part", 4);
    origLoader->CharacterData("Two", 3);
    origLoader->EndElement("LotName");
    const auto splitLogA = gLog;
    gLog.clear();
    ourLoader->StartElement("LotName", nullptr, 0, 0);
    ourLoader->CharacterData("Part", 4);
    ourLoader->CharacterData("Two", 3);
    ourLoader->EndElement("LotName");
    const auto splitLogB = gLog;
    ++ctx.cases;
    if (splitLogA != splitLogB) {
        ctx.Fail("split CharacterData mismatch");
    }

    // Null keyword list branch.
    albumA.returnNullKeywords = albumB.returnNullKeywords = true;
    origLoader->StartElement("Keyword", nullptr, 0, 0);
    origLoader->CharacterData("skip", 4);
    origLoader->EndElement("Keyword");
    ourLoader->StartElement("Keyword", nullptr, 0, 0);
    ourLoader->CharacterData("skip", 4);
    ourLoader->EndElement("Keyword");
    albumA.returnNullKeywords = albumB.returnNullKeywords = false;

    // Nested <Entry> element test (exercises cTSAlbumEntryLoader ctor, StartElement, CharacterData + grow, EndElement, dtor).
    gFakeEntry = &entryA;
    gLog.clear();
    origLoader->StartElement("Entry", nullptr, 0, 0);
    const auto entryStartA = gLog;
    auto *origEntryHandler = xmlA.content;

    gFakeEntry = &entryB;
    gLog.clear();
    ourLoader->StartElement("Entry", nullptr, 0, 0);
    const auto entryStartB = gLog;
    auto *ourEntryHandler = xmlB.content;

    ++ctx.cases;
    if (entryStartA != entryStartB || !origEntryHandler || !ourEntryHandler) {
        ctx.Fail("Entry StartElement mismatch");
    }

    const TagCase kEntryTags[] = {
        {"FamilyName", "Smith"},
        {"Title", "Entry1"},
        {"ThumbnailFilename", "t.jpg"},
        {"Snapshot", "s.jpg"},
        {"Text", "Hello caption"},
        {"TextResourceId", "0"},
        {"Text", "After zero id"},
        {"UnknownEntryTag", "x"},
    };
    gLog.clear();
    for (const TagCase &tc : kEntryTags) {
        ++ctx.cases;
        origEntryHandler->StartElement(tc.tag, nullptr, 0, 0);
        origEntryHandler->CharacterData(tc.val, static_cast<uint32_t>(std::strlen(tc.val)));
        origEntryHandler->EndElement(tc.tag);
    }
    // Grow buffer (> 1000 bytes).
    std::string big(1100, 'Z');
    ++ctx.cases;
    origEntryHandler->StartElement("Text", nullptr, 0, 0);
    origEntryHandler->CharacterData(big.data(), static_cast<uint32_t>(big.size()));
    origEntryHandler->EndElement("Text");
    ++ctx.cases;
    origEntryHandler->EndElement("Entry");
    const auto entryLogA = gLog;

    gLog.clear();
    for (const TagCase &tc : kEntryTags) {
        ourEntryHandler->StartElement(tc.tag, nullptr, 0, 0);
        ourEntryHandler->CharacterData(tc.val, static_cast<uint32_t>(std::strlen(tc.val)));
        ourEntryHandler->EndElement(tc.tag);
    }
    ourEntryHandler->StartElement("Text", nullptr, 0, 0);
    ourEntryHandler->CharacterData(big.data(), static_cast<uint32_t>(big.size()));
    ourEntryHandler->EndElement("Text");
    ourEntryHandler->EndElement("Entry");
    const auto entryLogB = gLog;

    ++ctx.cases;
    if (entryLogA != entryLogB) {
        ctx.Fail("Entry tags mismatch");
    }

    // Text with nonzero TextResourceId should be skipped.
    entryA.textResId = entryB.textResId = 5;
    gLog.clear();
    origEntryHandler->StartElement("Text", nullptr, 0, 0);
    origEntryHandler->CharacterData("ignored", 7);
    origEntryHandler->EndElement("Text");
    const auto skipA = gLog;
    gLog.clear();
    ourEntryHandler->StartElement("Text", nullptr, 0, 0);
    ourEntryHandler->CharacterData("ignored", 7);
    ourEntryHandler->EndElement("Text");
    const auto skipB = gLog;
    ++ctx.cases;
    if (skipA != skipB) {
        ctx.Fail("Entry Text skip with nonzero id mismatch");
    }

    // Close entry handlers (held by FakeXmlParser) and parent loaders; verify mBuffer / mEntryBuffer freed.
    char *const ourEntryBuf = reinterpret_cast<cTSAlbumEntryLoader *>(ourEntryHandler)->mEntryBuffer;
    char *const ourParentBuf = ourLoader->mBuffer;
    FreeRecorder entryFree;
    xmlA.SetContentHandler(nullptr);
    xmlB.SetContentHandler(nullptr);
    entryFree.Stop();
    ++ctx.cases;
    if (!entryFree.Freed(ourEntryBuf)) {
        ctx.Fail("cTSAlbumEntryLoader dtor did not free mEntryBuffer");
    }
    FreeRecorder parentFree;
    using DelDtor = void(__thiscall *)(void *, uint32_t);
    reinterpret_cast<DelDtor>(RawSlot(origMem, 12))(origMem, 1);
    delete ourLoader;
    parentFree.Stop();
    ++ctx.cases;
    if (!parentFree.Freed(ourParentBuf)) {
        ctx.Fail("cTSAlbumLoader dtor did not free mBuffer");
    }
    gFakeEntry = nullptr;
}

DIFF_TEST(UIAlbumLoader_LoadAndManagerHelper, 0x760b1d)
{
    svcfx::AllocatorScope allocator;
    shape::StandIn comStand{0x1ae18d, &GZCOM, &StandGZCOM};

    // FormatAlbumFilename (0x60a674).
    auto origFmt = ctx.Original<cRZString *(__cdecl *)(cRZString *, uint32_t)>(0x60a674);
    const uint32_t ids[] = {0, 1, 0x1234abcd, 0xffffffff};
    for (uint32_t id : ids) {
        alignas(cRZString) uint8_t bufA[sizeof(cRZString)]{};
        alignas(cRZString) uint8_t bufB[sizeof(cRZString)]{};
        auto *a = origFmt(reinterpret_cast<cRZString *>(bufA), id);
        auto *b = nTSUI::FormatAlbumFilename(reinterpret_cast<cRZString *>(bufB), id);
        ++ctx.cases;
        if (std::strcmp(a->ToChar(), b->ToChar()) != 0) {
            ctx.Fail("FormatAlbumFilename(0x%x): '%s' vs '%s'", id, a->ToChar(), b->ToChar());
        }
        a->~cRZString();
        b->~cRZString();
    }

    const std::string xmlPath = WriteTempXml("load", "<Album><ID>1</ID></Album>");
    const std::string missingPath = xmlPath + ".missing";
    // Hold a shared-read handle open so sharing mode 0 fails while mode 1 (FILE_SHARE_READ) succeeds.
    HANDLE sharedReader = CreateFileA(xmlPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);

    auto origLoad = ctx.Original<bool(__thiscall *)(void *, const char *, nTSUI::cIAlbum **)>(0x760b1d);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x760001);

    struct LoadCase {
        const char *name;
        const char *path;
        bool albumOk;
        bool xmlOk;
        bool parseOk;
    };
    const LoadCase kCases[] = {
        {"ok", xmlPath.c_str(), true, true, true},
        {"parse_fail", xmlPath.c_str(), true, true, false},
        {"no_xml", xmlPath.c_str(), true, false, true},
        {"missing_file", missingPath.c_str(), true, true, true},
        {"no_album", xmlPath.c_str(), false, true, true},
    };
    for (const LoadCase &lc : kCases) {
        FakeAlbum albumA, albumB;
        FakeXmlParser xmlA, xmlB;
        xmlA.parseOk = xmlB.parseOk = lc.parseOk;
        gFakeAlbumOk = gFakeXmlOk = true;
        gFakeAlbumOk = lc.albumOk;
        gFakeXmlOk = lc.xmlOk;

        auto *origMem = static_cast<uint8_t *>(::operator new(cTSAlbumLoader::kSize));
        origCtor(origMem);
        auto *origLoader = reinterpret_cast<cTSAlbumLoader *>(origMem);
        origLoader->AddRef();
        nTSUI::cIAlbum *outA = nullptr;
        gFakeAlbum = &albumA;
        gFakeXml = &xmlA;
        gLog.clear();
        gLog.reserve(256);
        long long loadBlocksA = 0;
        bool ra = false;
        {
            AllocationCounter allocA;
            ra = origLoad(origMem, lc.path, &outA);
            allocA.Stop();
            loadBlocksA = allocA.Blocks();
        }
        const auto logA = gLog;

        auto *ourLoader = new cTSAlbumLoader();
        ourLoader->AddRef();
        nTSUI::cIAlbum *outB = nullptr;
        gFakeAlbum = &albumB;
        gFakeXml = &xmlB;
        gLog.clear();
        long long loadBlocksB = 0;
        bool rb = false;
        {
            AllocationCounter allocB;
            rb = ourLoader->Load(lc.path, &outB);
            allocB.Stop();
            loadBlocksB = allocB.Blocks();
        }
        const auto logB = gLog;

        ++ctx.cases;
        if (ra != rb || (outA != nullptr) != (outB != nullptr) || logA != logB || loadBlocksA != loadBlocksB) {
            ctx.Fail("Load(%s) mismatch: ret %d/%d out %d/%d blocks %lld/%lld", lc.name, ra, rb, outA != nullptr,
                     outB != nullptr, loadBlocksA, loadBlocksB);
        }
        xmlA.DetachAll();
        xmlB.DetachAll();
        origLoader->Release();
        ourLoader->Release();
    }

    // nTSUI::LoadAlbumById (0x60aaac).
    const std::wstring wdir = difftest::SandboxDir();
    char dir[MAX_PATH * 2]{};
    WideCharToMultiByte(CP_UTF8, 0, wdir.c_str(), -1, dir, static_cast<int>(sizeof(dir)), nullptr, nullptr);
    std::string dirStr(dir);
    if (!dirStr.empty() && dirStr.back() != '\\' && dirStr.back() != '/') {
        dirStr.push_back('\\');
    }
    const uint32_t albumId = 0x00abcdef;
    cRZString fname;
    nTSUI::FormatAlbumFilename(&fname, albumId);
    const std::string mgrPath = dirStr + fname.ToChar();
    if (FILE *fp = std::fopen(mgrPath.c_str(), "wb")) {
        std::fputs("<Album/>", fp);
        std::fclose(fp);
    }
    // Also clear handlers when FakeXmlParser::LoadAlbumById finishes (the real parser owns them via cRZAutoRefCount).
    const shape::StandIn optionText{0x1d0c00, &appinit::GetAppOptionText, &NoOptionText}; // the managers' constructor
    auto origMgrLoad = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x60aaac);
    gFakeAlbumOk = gFakeXmlOk = true;
    for (int parseOk = 0; parseOk <= 1; ++parseOk) {
        FakeAlbum earlierA, earlierB; // the current album before
        nTSUI::cAlbumManager managerA, managerB;
        managerA.mCurrentAlbum = &earlierA;
        managerB.mCurrentAlbum = &earlierB;
        managerA.mNeighborhoodDirectory.mString = managerB.mNeighborhoodDirectory.mString = dirStr;
        FakeAlbum albumA, albumB;
        FakeXmlParser xmlA, xmlB;
        xmlA.parseOk = xmlB.parseOk = (parseOk != 0);

        gFakeAlbum = &albumA;
        gFakeXml = &xmlA;
        gLog.clear();
        const bool ra = origMgrLoad(&managerA, albumId);
        const auto logA = gLog;

        gFakeAlbum = &albumB;
        gFakeXml = &xmlB;
        gLog.clear();
        const bool rb = cTSAlbumLoaderAdapters::LoadAlbumById(&managerB, nullptr, albumId);
        const auto logB = gLog;

        ++ctx.cases;
        if (ra != rb || static_cast<bool>(managerA.mCurrentAlbum) != static_cast<bool>(managerB.mCurrentAlbum) || logA != logB ||
            earlierA.refs != earlierB.refs) {
            ctx.Fail("LoadAlbumById(parseOk=%d) mismatch: %d/%d", parseOk, ra, rb);
        }
    }

    if (sharedReader != INVALID_HANDLE_VALUE) {
        CloseHandle(sharedReader);
    }
    std::remove(xmlPath.c_str());
    std::remove(mgrPath.c_str());
    gFakeAlbum = nullptr;
    gFakeXml = nullptr;
}

DIFF_TEST(UIAlbumEntryLoader_TextResourceIdAndResize, 0x76022d)
{
    shape::StandIn fwStand{0x1427b5, &RZFramework, &StandFramework};
    gFakeHasFramework = false;

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x75ff8f);
    auto origResize = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x76022d);
    auto *origMem = static_cast<uint8_t *>(::operator new(cTSAlbumEntryLoader::kSize));
    origCtor(origMem);
    auto *origEntry = reinterpret_cast<cTSAlbumEntryLoader *>(origMem);
    auto *ourEntry = new cTSAlbumEntryLoader();

    FakeAlbumEntry entryA, entryB;
    origEntry->mEntry = &entryA;
    ourEntry->mEntry = &entryB;
    entryA.AddRef();
    entryB.AddRef();

    // Nonzero TextResourceId calls cTSString (no resource manager -> empty text) and SetTextResourceId/SetText.
    gLog.clear();
    origEntry->StartElement("TextResourceId", nullptr, 0, 0);
    origEntry->CharacterData("0x00010002", 10);
    const bool okA = origEntry->EndElement("TextResourceId");
    const auto logA = gLog;

    gLog.clear();
    ourEntry->StartElement("TextResourceId", nullptr, 0, 0);
    ourEntry->CharacterData("0x00010002", 10);
    const bool okB = ourEntry->EndElement("TextResourceId");
    const auto logB = gLog;

    ++ctx.cases;
    if (okA != okB || logA != logB || entryA.textResId != entryB.textResId) {
        ctx.Fail("TextResourceId differential mismatch");
    }

    // Direct ResizeEntryBuffer preserving content.
    origEntry->StartElement("Text", nullptr, 0, 0);
    origEntry->CharacterData("abc", 3);
    ourEntry->StartElement("Text", nullptr, 0, 0);
    ourEntry->CharacterData("abc", 3);
    const bool resA = origResize(origMem, 2048);
    const bool resB = ourEntry->ResizeEntryBuffer(2048);
    ++ctx.cases;
    if (resA != resB || origEntry->mEntryCapacity != ourEntry->mEntryCapacity ||
        std::strcmp(origEntry->mEntryBuffer, ourEntry->mEntryBuffer) != 0) {
        ctx.Fail("ResizeEntryBuffer differential mismatch");
    }

    // AllocationCounter::Blocks() parity on ctor.
    auto *mA = static_cast<uint8_t *>(::operator new(cTSAlbumEntryLoader::kSize));
    long long blocksA = 0;
    long long blocksB = 0;
    {
        AllocationCounter allocA;
        origCtor(mA);
        allocA.Stop();
        blocksA = allocA.Blocks();
    }
    auto *mB = static_cast<uint8_t *>(::operator new(cTSAlbumEntryLoader::kSize));
    {
        AllocationCounter allocB;
        new (mB) cTSAlbumEntryLoader();
        allocB.Stop();
        blocksB = allocB.Blocks();
    }
    ++ctx.cases;
    if (blocksA != blocksB) {
        ctx.Fail("cTSAlbumEntryLoader ctor alloc count mismatch: %lld/%lld", blocksA, blocksB);
    }

    using DelDtor = void(__thiscall *)(void *, uint32_t);
    reinterpret_cast<DelDtor>(RawSlot(origMem, 12))(origMem, 1);
    reinterpret_cast<DelDtor>(RawSlot(mA, 12))(mA, 1);
    reinterpret_cast<cTSAlbumEntryLoader *>(mB)->~cTSAlbumEntryLoader();
    ::operator delete(mB, cTSAlbumEntryLoader::kSize);
    delete ourEntry;
}

} // namespace
