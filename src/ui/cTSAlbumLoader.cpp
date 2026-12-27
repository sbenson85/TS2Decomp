#include "ui/cTSAlbumLoader.h"

#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "ts/cTSString.h"
#include "ui/cAlbumManager.h"

#include <cstring>
#include <new>

namespace {

constexpr uint32_t kAlbumTextGroup = 0x7fa7dc7c;
constexpr uint32_t kExpatParserClassId = 0x6b6b01d1;

} // namespace

namespace nTSUI {

cRZString *__cdecl FormatAlbumFilename(cRZString *out, uint32_t albumId) // 0x60a674
{
    new (out) cRZString();
    out->Sprintf("%s_%08lx%s", "webentry", albumId, ".xml");
    return out;
}

} // namespace nTSUI

// ---- cTSAlbumLoader ---------------------------------------------------------------------------------

cTSAlbumLoader::cTSAlbumLoader() {} // 0x760001

cTSAlbumLoader::~cTSAlbumLoader() // 0x760163 (deleting dtor 0x76020e)
{
    if (mBuffer) {
        delete[] mBuffer;
        mBuffer = nullptr;
    }
}

bool cTSAlbumLoader::QueryInterface(uint32_t riid, void **out) // 0x1ac1d1
{
    if (riid == 1) {
        *out = static_cast<cIGZExpatContentHandler *>(this);
        AddRef();
        return true;
    }
    if (riid == kIidContent) {
        *out = static_cast<cIGZExpatContentHandler *>(this);
    } else if (riid == kIidComment) {
        *out = static_cast<cIGZExpatCommentHandler *>(this);
    } else if (riid == kIidDefault) {
        *out = static_cast<cIGZExpatDefaultHandler *>(this);
    } else if (riid == kIidDtd) {
        *out = static_cast<cIGZExpatDtdHandler *>(this);
    } else if (riid == kIidExtEntity) {
        *out = static_cast<cIGZExpatExternalEntityReferenceHandler *>(this);
    } else if (riid == kIidPi) {
        *out = static_cast<cIGZExpatProcessingInstructionHandler *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSAlbumLoader::AddRef() // 0x165e30
{
    return ++mRefCount;
}

uint32_t cTSAlbumLoader::Release() // 0x1ac25a
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSAlbumLoader::StartElement(const char *name, const char **, uint32_t, uint32_t) // 0x7609fd
{
    mLength = 0;
    if (std::strcmp(name, "Entry") == 0) {
        mParser->PushHandlers(name);
        cRZAutoRefCount<cTSAlbumEntryLoader> entryLoader(new (std::nothrow) cTSAlbumEntryLoader());
        cRZAutoRefCount<nTSUI::cIAlbumEntry> entry;
        GZCOM()->GetClassObject(nTSUI::cIAlbumEntry::kClassId, nTSUI::cIAlbumEntry::kIid, entry.AsPPVoid());
        entryLoader->mEntry = entry.Get();
        mParser->SetContentHandler(entryLoader.Get());
        entryLoader->mEntryParser = mParser.Get();
        mAlbum->AddEntry(entry.Get(), -1);
    }
    return true;
}

bool cTSAlbumLoader::EndElement(const char *name) // 0x7605c9
{
    cRZString text(mBuffer);
    uint32_t i = 0;
    bool allWhitespace = true;
    const uint32_t len = text.Strlen();
    while (i < len && i < mLength) {
        const char ch = text.mString[i];
        if (ch != '\n' && ch != ' ') {
            allWhitespace = false;
            break;
        }
        ++i;
    }
    if (allWhitespace) {
        mBuffer[0] = '\0';
        mLength = 0;
    }

    if (std::strcmp(name, "ID") == 0) {
        mAlbum->SetId(StringKeyParser::ParseNumber(mBuffer));
    } else if (std::strcmp(name, "LotName") == 0) {
        mAlbum->SetLotName(mBuffer);
    } else if (std::strcmp(name, "FamilyName") == 0) {
        mAlbum->SetFamilyName(mBuffer);
    } else if (std::strcmp(name, "FamilyId") == 0) {
        mAlbum->SetFamilyId(StringKeyParser::ParseNumber(mBuffer));
    } else if (std::strcmp(name, "LinkName") == 0) {
        mAlbum->SetLinkName(mBuffer);
    } else if (std::strcmp(name, "LotID") == 0) {
        mAlbum->SetLotId(StringKeyParser::ParseNumber(mBuffer));
    } else if (std::strcmp(name, "NeighborhoodName") == 0) {
        mAlbum->SetNeighborhoodName(mBuffer);
    } else if (std::strcmp(name, "ThumbnailFilename") == 0) {
        mAlbum->SetThumbnailFilename(mBuffer);
    } else if (std::strcmp(name, "Style") == 0) {
        // Original compares up to 5 bytes including the NUL terminator against "Blog".
        const bool isBlog = std::strcmp(mBuffer, "Blog") == 0;
        mAlbum->SetStyle(isBlog ? 1u : 0u);
    } else if (std::strcmp(name, "Title") == 0) {
        mAlbum->SetTitle(mBuffer);
    } else if (std::strcmp(name, "Keyword") == 0) {
        if (nTSUI::cIAlbum::KeywordList *keywords = mAlbum->GetKeywords()) {
            cRZAutoRefCount<cRZString> keyword(new (std::nothrow) cRZString(mBuffer));
            if (keyword) {
                keywords->push_back(keyword);
            }
        }
    } else if (std::strcmp(name, "UploadDescription") == 0) {
        mAlbum->SetUploadDescription(mBuffer);
    }

    mLength = 0;
    return true;
}

bool cTSAlbumLoader::CharacterData(const char *text, uint32_t length) // 0x7602bc
{
    char *dst = mBuffer + mLength;
    std::memcpy(dst, text, length);
    dst[length] = '\0';
    mLength += length;
    return true;
}

bool cTSAlbumLoader::StartCdataSection() { return true; }
bool cTSAlbumLoader::EndCdataSection() { return true; }
bool cTSAlbumLoader::UnidentifiedSlot8(uint32_t, uint32_t) { return true; }
bool cTSAlbumLoader::UnidentifiedSlot9(uint32_t) { return true; }
bool cTSAlbumLoader::InternalParsedEntityDecl(const char *, const char *) { return true; }
bool cTSAlbumLoader::NotationDecl(const char *, const char *, const char *, const char *) { return true; }
bool cTSAlbumLoader::UnidentifiedSlot13(uint32_t, uint32_t, uint32_t) { return true; }
bool cTSAlbumLoader::Comment(const char *) { return true; }

bool cTSAlbumLoader::Default(const char *text, uint32_t length) // 0x7602e8
{
    cRZString temp;
    temp.FromChar(text, length);
    return true;
}

bool cTSAlbumLoader::UnparsedEntityDecl(const char *, const char *, const char *, const char *, const char *)
{
    return true;
}

bool cTSAlbumLoader::UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
    return true;
}

bool cTSAlbumLoader::ProcessingInstruction(const char *, const char *) { return true; }

bool cTSAlbumLoader::Load(const char *path, nTSUI::cIAlbum **outAlbum) // 0x760b1d
{
    mAlbum = nullptr;
    if (!GZCOM()->GetClassObject(nTSUI::cIAlbum::kClassId, nTSUI::cIAlbum::kIid, mAlbum.AsPPVoid())) {
        return false;
    }

    cRZString filePath(path);
    cRZFile file(*filePath.AsInterface());
    if (!file.Open(1, 2, 1)) {
        return false;
    }

    mParser = nullptr;
    bool ok = GZCOM()->GetClassObject(kExpatParserClassId, cIGZExpatXmlParser::kIid, mParser.AsPPVoid());
    if (ok) {
        mParser->SetContentHandler(this);
        mParser->SetExternalEntityReferenceHandler(this);
        mParser->SetDtdHandler(this);
        mParser->SetCommentHandler(this);
        mParser->SetDefaultHandler(this);
        mParser->SetProcessingInstructionHandler(this);

        const uint32_t fileLength = file.Length();
        mBuffer = new char[fileLength];
        char *readBuffer = new char[fileLength];
        ok = file.Read(readBuffer, fileLength);
        if (ok) {
            ok = mParser->Parse(readBuffer, fileLength, true);
            if (!ok) {
                const uint32_t errCode = mParser->GetErrorCode();
                cRZString errString;
                mParser->GetErrorString(*errString.AsInterface(), errCode);
                (void)mParser->GetCurrentLineNumber();
                (void)mParser->GetCurrentColumnNumber();
                (void)mParser->GetCurrentByteIndex();
                (void)mParser->GetCurrentByteCount();
            }
        }
        delete[] readBuffer;
        delete[] mBuffer;
        mBuffer = nullptr;
    }

    mParser = nullptr;
    file.Close();
    if (ok) {
        *outAlbum = mAlbum.Get();
        mAlbum->AddRef();
    }
    mAlbum = nullptr;
    return ok;
}

// ---- cTSAlbumEntryLoader ----------------------------------------------------------------------------

cTSAlbumEntryLoader::cTSAlbumEntryLoader() // 0x75ff8f
{
    ResizeEntryBuffer(kInitialBufferCapacity);
}

cTSAlbumEntryLoader::~cTSAlbumEntryLoader() // 0x7600ce (deleting dtor 0x7601ef)
{
    if (mEntryCapacity != 0 && mEntryBuffer) {
        delete[] mEntryBuffer;
    }
}

bool cTSAlbumEntryLoader::ResizeEntryBuffer(uint32_t newCapacity) // 0x76022d
{
    const uint32_t oldCapacity = mEntryCapacity;
    char *oldBuffer = mEntryBuffer;
    char *newBuffer = new (std::nothrow) char[newCapacity];
    mEntryBuffer = newBuffer;
    mEntryCapacity = newBuffer ? newCapacity : 0;
    if (oldCapacity != 0) {
        // DEVIATION(ub-fix): 0x760258 skips null-checking newBuffer before memcpy on OOM.
        if (newBuffer) {
            std::memcpy(newBuffer, oldBuffer, oldCapacity);
        }
        delete[] oldBuffer;
    }
    return mEntryBuffer != nullptr;
}

bool cTSAlbumEntryLoader::StartElement(const char *, const char **, uint32_t, uint32_t) // 0x7609ee
{
    mEntryLength = 0;
    mEntryBuffer[0] = '\0';
    return true;
}

bool cTSAlbumEntryLoader::EndElement(const char *name) // 0x76032e
{
    if (std::strcmp(name, "Entry") == 0) {
        mEntryParser->PopHandlers();
    } else if (std::strcmp(name, "FamilyName") == 0) {
        mEntry->SetFamilyName(mEntryBuffer);
    } else if (std::strcmp(name, "Title") == 0) {
        mEntry->SetTitle(mEntryBuffer);
    } else if (std::strcmp(name, "ThumbnailFilename") == 0) {
        mEntry->SetThumbnailFilename(mEntryBuffer);
    } else if (std::strcmp(name, "Snapshot") == 0) {
        mEntry->SetSnapshot(mEntryBuffer);
    } else if (std::strcmp(name, "Text") == 0) {
        if (mEntry->GetTextResourceId() == 0) {
            mEntry->SetText(mEntryBuffer);
        }
    } else if (std::strcmp(name, "TextResourceId") == 0) {
        const uint32_t id = StringKeyParser::ParseNumber(mEntryBuffer);
        mEntry->SetTextResourceId(id);
        if (id != 0) {
            cTSString text;
            text.Construct(static_cast<uint16_t>(id >> 16), static_cast<uint16_t>(id & 0xffff),
                           kAlbumTextGroup, cTSString::kStringTableType);
            cRZString copy;
            copy.mString.assign(text.mString.mString);
            text.Destruct();
            mEntry->SetText(copy.ToChar());
        }
    } else {
        return false;
    }
    return true;
}

bool cTSAlbumEntryLoader::CharacterData(const char *text, uint32_t length) // 0x760274
{
    if (mEntryLength + length + 1 > mEntryCapacity) {
        if (!ResizeEntryBuffer(mEntryCapacity * 2)) {
            return false;
        }
    }
    char *dst = mEntryBuffer + mEntryLength;
    std::memcpy(dst, text, length);
    dst[length] = '\0';
    mEntryLength += length;
    return true;
}

// ---- Adapters ---------------------------------------------------------------------------------------

cTSAlbumLoader *__fastcall cTSAlbumLoaderAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSAlbumLoader();
}

void __fastcall cTSAlbumLoaderAdapters::Destruct(cTSAlbumLoader *self, void *)
{
    // Qualified non-virtual call avoids dispatching through the vtable slot during teardown.
    self->cTSAlbumLoader::~cTSAlbumLoader();
}

void __fastcall cTSAlbumLoaderAdapters::EntryDestruct(cTSAlbumEntryLoader *self, void *)
{
    self->cTSAlbumEntryLoader::~cTSAlbumEntryLoader();
}

bool __fastcall cTSAlbumLoaderAdapters::Load(cTSAlbumLoader *self, void *, const char *path,
                                             nTSUI::cIAlbum **outAlbum)
{
    return self->Load(path, outAlbum);
}

bool __fastcall cTSAlbumLoaderAdapters::LoadAlbumById(nTSUI::cAlbumManager *self, void *, uint32_t albumId)
{
    return self->LoadAlbumById(albumId);
}
