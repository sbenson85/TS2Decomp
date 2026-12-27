#pragma once
#include "gz/cIGZExpatXmlParser.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <vector>

namespace appbase {
struct cRZDate;
}

namespace nTSUI {

class cAlbumManager;

// An album's entry and an album: the storytelling objects the COM object creates (nTSUI::cAlbumEntry; nTSUI::cAlbum, vtable
// 0xde1160). The names are this project's, from what the loader and the album manager read and write through them. Slot
// orders and ret N widths are those of Sims2EP9.exe 1.18.0.187.
class cIAlbumEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x2c78b5c0;
    static constexpr uint32_t kIid = 0x2c78b5ac;

    virtual void SetTitle(const char *title) = 0;            // slot 3
    virtual cIGZString *GetTitle() = 0;                      // slot 4
    virtual void SetFamilyName(const char *name) = 0;        // slot 5
    virtual cIGZString *GetFamilyName() = 0;                 // slot 6
    virtual void SetTime(const uint32_t *seconds) = 0;       // slot 7
    virtual const uint32_t *GetTime() = 0;                   // slot 8: the time of day, in seconds
    virtual void SetDate(const appbase::cRZDate *date) = 0;  // slot 9
    virtual const appbase::cRZDate *GetDate() = 0;           // slot 10
    virtual void SetThumbnailFilename(const char *name) = 0; // slot 11
    virtual cIGZString *GetThumbnailFilename() = 0;          // slot 12
    virtual void SetSnapshot(const char *name) = 0;          // slot 13
    virtual cIGZString *GetSnapshot() = 0;                   // slot 14
    virtual void SetText(const char *text) = 0;              // slot 15
    virtual cIGZString *GetText() = 0;                       // slot 16
    virtual void SetTextResourceId(uint32_t id) = 0;         // slot 17
    virtual uint32_t GetTextResourceId() = 0;                // slot 18
};

class cIAlbum : public cIGZUnknown {
public:
    static constexpr uint32_t kClassId = 0x4c78b5de;
    static constexpr uint32_t kIid = 0x4c78b5db;
    static constexpr uint32_t kStyleBlog = 1; // GetStyle: a blog; anything else is an album

    using KeywordList = std::list<cRZAutoRefCount<cRZString>, GZServiceAllocator<cRZAutoRefCount<cRZString>>>;
    using PictureNames = std::vector<cRZAutoRefCount<cRZString>, GZServiceAllocator<cRZAutoRefCount<cRZString>>>;

    virtual void SetId(uint32_t id) = 0;                            // slot 3
    virtual uint32_t GetId() = 0;                                   // slot 4
    virtual uint32_t GetEntryCount() = 0;                           // slot 5
    virtual cIAlbumEntry *GetEntry(uint32_t index) = 0;             // slot 6
    virtual bool AddEntry(cIAlbumEntry *entry, int32_t index) = 0;  // slot 7
    virtual bool CreateEntry(int32_t index) = 0;                    // slot 8: a new entry before `index` (-1: last)
    virtual bool RemoveEntry(int32_t index) = 0;                    // slot 9
    virtual bool ClearEntries() = 0;                                // slot 10: true
    // Slot 11 does nothing and answers false (folded 0x1474b0, ret 8).
    virtual bool UnidentifiedSlot11(uint32_t, uint32_t) = 0;        // slot 11
    virtual bool CollectPictureNames(PictureNames *names) = 0;      // slot 12: appends the entries' files; true
    virtual void SetLinkName(const char *name) = 0;                 // slot 13
    virtual cIGZString *GetLinkName() = 0;                          // slot 14
    virtual KeywordList *GetKeywords() = 0;                         // slot 15
    virtual void SetUploadDescription(const char *description) = 0; // slot 16
    virtual cIGZString *GetUploadDescription() = 0;                 // slot 17
    virtual void SetNeighborhoodName(const char *name) = 0;         // slot 18
    virtual cIGZString *GetNeighborhoodName() = 0;                  // slot 19
    virtual void SetLotId(uint32_t id) = 0;                         // slot 20
    virtual uint32_t GetLotId() = 0;                                // slot 21
    virtual void SetLotName(const char *name) = 0;                  // slot 22
    virtual cIGZString *GetLotName() = 0;                           // slot 23
    virtual void SetFamilyName(const char *name) = 0;               // slot 24
    virtual cIGZString *GetFamilyName() = 0;                        // slot 25
    virtual void SetFamilyId(uint32_t id) = 0;                      // slot 26
    virtual uint32_t GetFamilyId() = 0;                             // slot 27
    virtual void SetTitle(const char *title) = 0;                   // slot 28
    virtual cIGZString *GetTitle() = 0;                             // slot 29
    virtual bool SetStyle(uint32_t style) = 0;                      // slot 30
    virtual uint32_t GetStyle() = 0;                                // slot 31
    virtual void SetThumbnailFilename(const char *name) = 0;        // slot 32
    virtual cIGZString *GetThumbnailFilename() = 0;                 // slot 33
    virtual void SetDirty(bool dirty) = 0;                          // slot 34
    virtual bool IsDirty() = 0;                                     // slot 35
};

// 0x60a674 (__cdecl): formats "webentry_%08lx.xml" into *out and returns out.
cRZString *__cdecl FormatAlbumFilename(cRZString *out, uint32_t albumId);

} // namespace nTSUI

// cTSAlbumLoader (0x2c bytes; game vtables 0xdf8ab8+0, 0xdf8af4+4, 0xdf8b08+8, 0xdf8b1c+12, 0xdf8b30+16, 0xdf8b44+20).
// Expat SAX handler implementing all 6 handler interfaces to parse album XML files.
class cTSAlbumLoader : public cIGZExpatContentHandler,
                       public cIGZExpatCommentHandler,
                       public cIGZExpatDefaultHandler,
                       public cIGZExpatDtdHandler,
                       public cIGZExpatExternalEntityReferenceHandler,
                       public cIGZExpatProcessingInstructionHandler {
public:
    static constexpr uint32_t kContentVTable = 0xdf8ab8;
    static constexpr uint32_t kCommentVTable = 0xdf8af4;
    static constexpr uint32_t kDefaultVTable = 0xdf8b08;
    static constexpr uint32_t kDtdVTable = 0xdf8b1c;
    static constexpr uint32_t kExtEntityVTable = 0xdf8b30;
    static constexpr uint32_t kPiVTable = 0xdf8b44;
    static constexpr size_t kSize = 0x2c;

    static constexpr uint32_t kIidContent = 0x4b6b9c9b;
    static constexpr uint32_t kIidComment = 0x6b6b9ca9;
    static constexpr uint32_t kIidDefault = 0x6b6b9ca6;
    static constexpr uint32_t kIidDtd = 0x4b6b9ca3;
    static constexpr uint32_t kIidExtEntity = 0x4b6b9c9f;
    static constexpr uint32_t kIidPi = 0x6b6b9cad;

    cTSAlbumLoader();           // 0x760001
    virtual ~cTSAlbumLoader();  // slot 12 (0x76020e; body 0x760163)

    // cIGZUnknown (shared folded bodies 0x1ac1d1 / 0x165e30 / 0x1ac25a in the image; implemented cleanly here).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZExpatContentHandler (+0).
    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override; // slot 3 (0x7609fd)
    bool EndElement(const char *name) override;                   // slot 4 (0x7605c9)
    bool CharacterData(const char *text, uint32_t length) override; // slot 5 (0x7602bc)
    bool StartCdataSection() override;                            // slot 6 (folded 0x144910)
    bool EndCdataSection() override;                              // slot 7 (folded 0x144910)
    bool UnidentifiedSlot8(uint32_t a, uint32_t b) override;      // slot 8 (folded 0x1477b0)
    bool UnidentifiedSlot9(uint32_t a) override;                  // slot 9 (folded 0x148260)
    bool InternalParsedEntityDecl(const char *name, const char *text) override; // slot 10 (folded 0x1477b0)
    bool NotationDecl(const char *name, const char *base, const char *systemId,
                      const char *publicId) override;             // slot 11 (folded 0x1ac160)
    // Slot 13 does nothing and answers true (folded 0x147a70, ret 0xc).
    virtual bool UnidentifiedSlot13(uint32_t a, uint32_t b, uint32_t c); // slot 13 (folded 0x147a70)

    // cIGZExpatCommentHandler (+4).
    bool Comment(const char *data) override; // 0x148260

    // cIGZExpatDefaultHandler (+8).
    bool Default(const char *text, uint32_t length) override; // 0x7602e8

    // cIGZExpatDtdHandler (+12).
    bool UnparsedEntityDecl(const char *entityName, const char *base, const char *systemId, const char *publicId,
                            const char *notationName) override; // 0x1ac110

    // cIGZExpatExternalEntityReferenceHandler (+16).
    bool UnidentifiedExternalEntityReference(uint32_t a, uint32_t b, uint32_t c, uint32_t d,
                                             uint32_t e) override; // 0x1ac110

    // cIGZExpatProcessingInstructionHandler (+20).
    bool ProcessingInstruction(const char *target, const char *data) override; // 0x1477b0

    // 0x760b1d (__thiscall, ret 8): loads an album XML file from `path` into `*outAlbum`.
    bool Load(const char *path, nTSUI::cIAlbum **outAlbum);

    uint32_t mRefCount = 0;                          // +0x18
    char *mBuffer = nullptr;                         // +0x1c
    uint32_t mLength = 0;                            // +0x20
    cRZAutoRefCount<nTSUI::cIAlbum> mAlbum;          // +0x24
    cRZAutoRefCount<cIGZExpatXmlParser> mParser;     // +0x28
};

static_assert(offsetof(cTSAlbumLoader, mRefCount) == 0x18, "cTSAlbumLoader mRefCount offset");
static_assert(offsetof(cTSAlbumLoader, mBuffer) == 0x1c, "cTSAlbumLoader mBuffer offset");
static_assert(offsetof(cTSAlbumLoader, mLength) == 0x20, "cTSAlbumLoader mLength offset");
static_assert(offsetof(cTSAlbumLoader, mAlbum) == 0x24, "cTSAlbumLoader mAlbum offset");
static_assert(offsetof(cTSAlbumLoader, mParser) == 0x28, "cTSAlbumLoader mParser offset");
static_assert(sizeof(cTSAlbumLoader) == cTSAlbumLoader::kSize, "cTSAlbumLoader size");

// cTSAlbumEntryLoader (0x40 bytes; game vtables 0xdf8b58+0, 0xdf8b94+4, 0xdf8ba8+8, 0xdf8bbc+12, 0xdf8bd0+16, 0xdf8be4+20).
// Nested Expat content handler pushed by cTSAlbumLoader::StartElement for <Entry> elements.
class cTSAlbumEntryLoader : public cTSAlbumLoader {
public:
    static constexpr uint32_t kContentVTable = 0xdf8b58;
    static constexpr uint32_t kCommentVTable = 0xdf8b94;
    static constexpr uint32_t kDefaultVTable = 0xdf8ba8;
    static constexpr uint32_t kDtdVTable = 0xdf8bbc;
    static constexpr uint32_t kExtEntityVTable = 0xdf8bd0;
    static constexpr uint32_t kPiVTable = 0xdf8be4;
    static constexpr size_t kSize = 0x40;
    static constexpr uint32_t kInitialBufferCapacity = 0x3e8; // 1000 bytes (0x75ffd9)

    cTSAlbumEntryLoader();           // 0x75ff8f
    ~cTSAlbumEntryLoader() override; // slot 12 (0x7601ef; body 0x7600ce)

    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override; // slot 3 (0x7609ee)
    bool EndElement(const char *name) override;                   // slot 4 (0x76032e)
    bool CharacterData(const char *text, uint32_t length) override; // slot 5 (0x760274)

    // 0x76022d (__thiscall, ret 4): reallocates mEntryBuffer to newCapacity bytes, preserving old contents.
    bool ResizeEntryBuffer(uint32_t newCapacity);

    cRZAutoRefCount<nTSUI::cIAlbumEntry> mEntry;       // +0x2c
    cRZAutoRefCount<cIGZExpatXmlParser> mEntryParser;  // +0x30
    char *mEntryBuffer = nullptr;                      // +0x34
    uint32_t mEntryCapacity = 0;                       // +0x38
    uint32_t mEntryLength = 0;                         // +0x3c
};

static_assert(offsetof(cTSAlbumEntryLoader, mEntry) == 0x2c, "cTSAlbumEntryLoader mEntry offset");
static_assert(offsetof(cTSAlbumEntryLoader, mEntryParser) == 0x30, "cTSAlbumEntryLoader mEntryParser offset");
static_assert(offsetof(cTSAlbumEntryLoader, mEntryBuffer) == 0x34, "cTSAlbumEntryLoader mEntryBuffer offset");
static_assert(offsetof(cTSAlbumEntryLoader, mEntryCapacity) == 0x38, "cTSAlbumEntryLoader mEntryCapacity offset");
static_assert(offsetof(cTSAlbumEntryLoader, mEntryLength) == 0x3c, "cTSAlbumEntryLoader mEntryLength offset");
static_assert(sizeof(cTSAlbumEntryLoader) == cTSAlbumEntryLoader::kSize, "cTSAlbumEntryLoader size");

// Hook entry points (src/hook/tables/cTSAlbumLoader.cpp).
struct cTSAlbumLoaderAdapters {
    static cTSAlbumLoader *__fastcall Construct(void *memory, void *);                         // 0x760001
    static void __fastcall Destruct(cTSAlbumLoader *self, void *);                             // 0x760163
    static void __fastcall EntryDestruct(cTSAlbumEntryLoader *self, void *);                   // 0x7600ce
    static bool __fastcall Load(cTSAlbumLoader *self, void *, const char *path,
                                nTSUI::cIAlbum **outAlbum);                                    // 0x760b1d
    static bool __fastcall LoadAlbumById(nTSUI::cAlbumManager *self, void *, uint32_t albumId);   // 0x60aaac
};
