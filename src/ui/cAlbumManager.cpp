#include "ui/cAlbumManager.h"

#include "app/AppInit.h" // GetAppOptionText
#include "app/ReportText.h" // cRZDate
#include "app/cTSWinCheatConsole.h" // WriteTextFileLine
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZApp.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZWinProc.h"
#include "misc/HexParse.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZStringSub.h"
#include "rz/cRZTextFile.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSString.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinProcViewStoryAlbum.h"

#include "ifaces/cITSDataImportExportContext.h"

#include <cstring>
#include <new>
#include <unordered_map>

namespace nTSUI {
using namespace album;
namespace {

constexpr uint32_t kUserStorytellingOption = 0x8ce431ee;
constexpr char kAlbumFilePrefix[] = "webentry_";
constexpr uint32_t kIdDigits = 8;

// 0xb390c0: the persist system. CreateAlbum asks for it and does not use it.
void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, kPersistResourceManagerService, 0x9af5e924>(); }

void WriteText(cIGZXmlWriter &xml, const char *element, const char *text)
{
    xml.StartElement(element);
    xml.Text(text);
    xml.EndElement(element);
}

void WriteCData(cIGZXmlWriter &xml, const char *element, const char *text)
{
    xml.StartElement(element);
    xml.CData(text);
    xml.EndElement(element);
}

void WriteEntry(cIGZXmlWriter &xml, cIAlbumEntry &entry)
{
    cRZString text;
    xml.StartElement("Entry");
    text = *entry.GetTitle();
    WriteCData(xml, "Title", text.ToChar());
    text = *entry.GetThumbnailFilename();
    WriteText(xml, "ThumbnailFilename", text.ToChar());
    text = *entry.GetSnapshot();
    WriteText(xml, "Snapshot", text.ToChar());
    text = *entry.GetText();
    WriteCData(xml, "Text", text.ToChar());
    text.Sprintf("0x%08lx", entry.GetTextResourceId());
    WriteText(xml, "TextResourceId", text.ToChar());

    const uint32_t seconds = *entry.GetTime();
    const appbase::cRZDate date(*entry.GetDate());
    xml.StartElement("TimeStamp");
    cRZString day;
    date.Format(&day, 0);
    text.Sprintf("%s %ld:%ld:%ld", day.ToChar(), seconds % 86400 / 3600, seconds % 3600 / 60, seconds % 60);
    xml.Text(text.ToChar());
    xml.EndElement("TimeStamp");
    xml.EndElement("Entry");
}

void WriteAlbum(cIGZXmlWriter &xml, cIAlbum &album)
{
    cRZString text;
    text.Sprintf("0x%08lx", album.GetId());
    WriteText(xml, "ID", text.ToChar());
    text = *album.GetFamilyName();
    WriteCData(xml, "FamilyName", text.ToChar());
    text.Sprintf("%ld", album.GetFamilyId());
    WriteText(xml, "FamilyId", text.ToChar());
    text = *album.GetLinkName();
    WriteText(xml, "LinkName", text.ToChar());
    text = *album.GetNeighborhoodName();
    WriteCData(xml, "NeighborhoodName", text.ToChar());
    text.Sprintf("0x%08lx", album.GetLotId());
    WriteText(xml, "LotID", text.ToChar());
    text = *album.GetLotName();
    WriteCData(xml, "LotName", text.ToChar());
    text = *album.GetTitle();
    WriteCData(xml, "Title", text.ToChar());
    WriteText(xml, "Style", album.GetStyle() == cIAlbum::kStyleBlog ? "Blog" : "Album");

    for (uint32_t i = 0; i < album.GetEntryCount(); ++i) {
        if (cIAlbumEntry *const entry = album.GetEntry(i)) WriteEntry(xml, *entry);
    }

    xml.StartElement("KeywordList");
    for (const cRZAutoRefCount<cRZString> &keyword : *album.GetKeywords()) {
        WriteText(xml, "Keyword", keyword->ToChar());
    }
    xml.EndElement("KeywordList");

    xml.StartElement("UploadDescription");
    const cRZString description(*album.GetUploadDescription());
    xml.CData(description.ToChar());
    xml.EndElement("UploadDescription");
}

void PutKindLetterInFront(cIGZString &name)
{
    cRZString result;
    GetNeighborhoodKindLetter(&result);
    if (result.IsEmpty()) return;
    result.mString += name.ToChar();
    name = result;
}

// The names an import changes: the text to look for, and what replaces it.
using RenameMap = std::unordered_map<std::string, cRZString>;

// Copies the scan's images into `target` under their new ids; adds each old name to `renames`.
void ImportImages(DirectoryScan &scan, const cRZString &target, cITSNeighborhoodDataImportExportContext &hood,
                  RenameMap &renames)
{
    const cRZString pattern("*.jpg");
    scan.SetPattern(&pattern, true);
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        const dscan::Entry &file = *scan.EntryAt(i);
        if (!(file.mKind & dscan::kFile)) continue;
        const ScannedFile found(file);
        uint32_t id = 0;
        uint32_t index = 0;
        uint32_t newId = 0;
        if (!ParseImageFilename(&found.name, &id, &index) || !hood.GetAux(id, &newId)) continue;

        cRZString newName;
        const bool isSnapshot = found.name.StartsWith(cRZString("snapshot"), true);
        if (!(isSnapshot ? FormatSnapshotFilename : FormatThumbnailFilename)(newId, index, &newName, false)) continue;
        renames[found.name.ToChar()].mString = newName.mString;
        cRZFile::CopyPath(found.path, Joined(target, newName), 1);
    }
}

// Copies the scan's albums into `target` under their new ids, with every name of `renames` changed in their text.
void ImportAlbums(DirectoryScan &scan, const cRZString &target, cITSNeighborhoodDataImportExportContext &hood,
                  RenameMap &renames)
{
    const cRZString pattern("*.xml");
    scan.SetPattern(&pattern, true);
    for (uint32_t i = 0; i < scan.mCount; ++i) {
        const dscan::Entry &file = *scan.EntryAt(i);
        if (!(file.mKind & dscan::kFile)) continue;
        const ScannedFile found(file);
        const uint32_t id = AlbumIdFromFilename(&found.name);
        uint32_t newId = 0;
        if (!id || !hood.GetAux(id, &newId)) continue;

        renames[IdTag(id).ToChar()].mString = IdTag(newId).mString;

        const cRZString newPath = Joined(target, AlbumFilename(newId));
        std::list<cRZString> lines;
        cRZTextFile in(found.path);
        if (in.Open(1, 2, 1)) {
            cRZString line;
            while (in.ReadLine(line)) lines.push_back(line);
            in.Close();
        }
        cRZTextFile out(newPath);
        PathCreateOrTouch(&newPath, false);
        if (out.Open(2, 2, 1)) {
            for (const cRZString &original : lines) {
                cRZString line(original);
                ApplyRenames(line, renames);
                appdebugger::WriteTextFileLine(&out, line);
            }
            out.Close();
        }
    }
}

} // namespace

cAlbumManager::cAlbumManager()
{
    appinit::GetAppOptionText(kUserStorytellingOption, &mUserDirectory, 1, 0, -1);
    for (const uint32_t id : {0x8ca297e2u, 0x6d1bb700u, 0xcc7ab4bdu, 0xad98d9d9u, 0xccbf5043u, 0x6dade3b4u, 0xecbf5058u,
                              0x2cbfccefu, 0xad0cfda4u, 0xcd63f35cu, 0x8c801b18u, 0x0ccf2ce5u, 0xdau, 0xc5u, 0xc6u, 0xb6u,
                              0x72b20b2cu, 0xcde2cc2du}) {
        mMessageIds.insert(id);
    }
}

cAlbumManager::~cAlbumManager() noexcept {}

bool cAlbumManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kDataContainerIid) {
        *out = static_cast<cITSDataContainer *>(this);
    } else if (riid == cIAlbumManager::kIid) {
        *out = static_cast<cIAlbumManager *>(this);
    } else {
        return cTSUIService::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool cAlbumManager::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cAlbumManager::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mCurrentAlbum = nullptr;
    mCaptureWindow = nullptr;
    mCameraFlash = nullptr;
    mCaptureControls = nullptr;
    mViewStoryAlbum = nullptr;
    if (mNeighborhoodWelcome) mNeighborhoodWelcome->Shutdown();
    mNeighborhoodWelcome = nullptr;
    mUnidentifiedf8 = nullptr;
    mUnidentified144 = nullptr;
    return true;
}

cIAlbumManager *__cdecl cAlbumManager::Create() { return new cAlbumManager; }

bool cAlbumManager::AlbumExists(uint32_t id) const
{
    return cRZFile::PathExists(Joined(mNeighborhoodDirectory, AlbumFilename(id)));
}

bool cAlbumManager::SelectAlbum(uint32_t id)
{
    if (mCurrentAlbum && mCurrentAlbum->GetId() != id) mCurrentAlbum = nullptr;
    if (id != kNoAlbum && !mCurrentAlbum) {
        if (AlbumExists(id)) LoadAlbumById(id);
        if (!mCurrentAlbum) CreateAlbum(id);
    }
    return static_cast<bool>(mCurrentAlbum);
}

bool cAlbumManager::LoadAlbumById(uint32_t id)
{
    mCurrentAlbum = nullptr;
    const cRZString path = Joined(mNeighborhoodDirectory, AlbumFilename(id));
    cRZAutoRefCount<cTSAlbumLoader> loader(new (std::nothrow) cTSAlbumLoader());
    loader->Load(path.ToChar(), mCurrentAlbum.AsOut());
    if (mCurrentAlbum) mCurrentAlbum->SetDirty(false);
    return static_cast<bool>(mCurrentAlbum);
}

bool cAlbumManager::CreateAlbum(uint32_t id)
{
    GZCOM()->GetClassObject(cIAlbum::kClassId, cIAlbum::kIid, mCurrentAlbum.AsPPVoid());
    if (!mCurrentAlbum) return false;

    cITSGameStateController *const gameState = GameState();
    cRZString title;
    if (cITSFamily *const family = As<cITSFamily>(gameState->GetCurrentFamily())) {
        mCurrentAlbum->SetFamilyName(family->GetName()->ToChar());
        const uint32_t familyAlbumId = family->GetUniqueId(1);
        if (!id) id = familyAlbumId;
        mCurrentAlbum->SetFamilyId(family->GetFamilyId());
        mCurrentAlbum->SetLotId(uint32_t(gameState->CurrentLot()->GetLotNumber()));
        const cRZString lotName(*static_cast<const cIGZString *>(gameState->CurrentLot()->GetBaseName()));
        mCurrentAlbum->SetLotName(lotName.ToChar());
        PersistSystem();
        const TableText format = family->GetField0C() == 2 ? TableText(0xc8, 1) : TableText(0x16, 8);
        title.Sprintf(format.ToChar(), family->GetName()->ToChar());
    } else {
        PersistSystem();
        const TableText format(0x84, 0xf);
        const cRZString neighborhoodName(*gameState->GetNeighborhoodInfo()->GetName());
        title.Sprintf(format.ToChar(), neighborhoodName.ToChar());
    }
    mCurrentAlbum->SetTitle(title.ToChar());

    const cRZString neighborhoodName(*gameState->GetNeighborhoodInfo()->GetName());
    mCurrentAlbum->SetNeighborhoodName(neighborhoodName.ToChar());
    mCurrentAlbum->SetId(id);
    return true;
}

bool cAlbumManager::DeleteAlbum(uint32_t id)
{
    if (!AlbumExists(id)) return false;
    const cRZString filename = AlbumFilename(id);
    const cRZString userPath = Joined(mUserDirectory, filename);
    const cRZString path = Joined(mNeighborhoodDirectory, filename);
    if (cRZFile::PathExists(path)) {
        PathDelete(&path);
    } else if (cRZFile::PathExists(userPath)) {
        PathDelete(&userPath);
    }
    if (mCurrentAlbum && mCurrentAlbum->GetId() == id) {
        mCurrentAlbum->ClearEntries();
        SaveAlbum();
    }
    return true;
}

bool cAlbumManager::SaveAlbum()
{
    GetCachedCommonSystem(); // 0xb38f60: fetched and not used
    const cRZString filename = AlbumFilename(mCurrentAlbum->GetId());
    const cRZString path = Joined(mCurrentAlbum->IsDirty() ? mUserDirectory : mNeighborhoodDirectory, filename);
    if (cRZFile::PathExists(path)) {
        PathSetAttributes(&path, 2, true); // writable
        PathDelete(&path);
    }

    cRZFile file(path);
    if (!file.Open(2, 1, 1)) return false;
    cRZAutoRefCount<cIGZXmlFileWriter> fileWriter;
    GZCOM()->GetClassObject(0x0c7e8d17, cIGZXmlFileWriter::kIid, fileWriter.AsPPVoid());
    if (!fileWriter) return false;
    fileWriter->SetStream(&file, true);
    cRZAutoRefCount<cIGZXmlWriter> xml;
    fileWriter->QueryInterface(cIGZXmlWriter::kIid, xml.AsPPVoid());

    xml->StartDocument();
    xml->StartElement("StoryCreator");
    xml->StartElement("ExchangeMetadata");
    xml->StartElement("Album");
    WriteAlbum(*xml.Get(), *mCurrentAlbum.Get());
    xml->EndElement("Album");
    xml->EndElement("ExchangeMetadata");
    xml->EndElement("StoryCreator");
    file.Close();
    return true;
}

uint32_t cAlbumManager::CreateEntry(uint32_t albumId)
{
    SelectAlbum(albumId);
    mCurrentAlbum->CreateEntry(-1);
    return 0;
}

bool cAlbumManager::SelectContextAlbum()
{
    mSelectedContextId = GetContextAlbumId();
    return SelectAlbum(mSelectedContextId);
}

void cAlbumManager::ShowAlbum()
{
    cITSGameStateController *const gameState = GameState();
    if (gameState && gameState->GetModeId() == kLotMode && !gameState->GetActiveFamily()) return;

    if (!mViewStoryAlbum) {
        mViewStoryAlbum = cTSWinProcViewStoryAlbum::Create();
        if (mViewStoryAlbum) mViewStoryAlbum->CreateViewWindow(mViewStoryAlbumWindow.AsPPVoid());
    }
    cITSMainToolbar *const toolbar = MainToolbar();
    const bool wasPaused = toolbar->PausePushed();
    if (!wasPaused) toolbar->PushPause();
    SelectContextAlbum();
    const int32_t panel = toolbar->PanelMode();
    if (gameState->GetModeId() == kLotMode) toolbar->SetPanelMode(5, 1);
    if (mViewStoryAlbum) mViewStoryAlbum->Show();
    SaveAlbum();
    if (!wasPaused) toolbar->PopPause();
    if (gameState->GetModeId() == kLotMode) toolbar->SetPanelMode(uint32_t(panel), 1);
}

uint32_t cAlbumManager::GetContextAlbumId()
{
    cITSGameStateController *const gameState = GameState();
    if (cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood()) {
        if (auto *const lot = static_cast<cITSLotInfo *>(neighborhood->GetLot(int32_t(mLotNumber)))) {
            mLotName = *static_cast<const cIGZString *>(lot->GetBaseName());
            mLotNumber = uint32_t(gameState->CurrentLot()->GetLotNumber());
        }
    }

    const uint32_t mode = gameState->GetModeId();
    if (mode == kLotMode) {
        if (cITSFamily *const family = As<cITSFamily>(gameState->GetCurrentFamily())) {
            const uint32_t id = family->GetUniqueId(1);
            mFamilyName = *static_cast<const cIGZString *>(family->GetName());
            return id;
        }
    } else if (mode != kNeighborhoodMode) {
        return kDefaultAlbumId;
    }
    return uint32_t(gameState->GetNeighborhoodInfo()->GetNumber());
}

void cAlbumManager::ShowFirstUseMessage()
{
    cITSGameStateController *const gameState = GlobalGameState();
    if (!gameState) return;
    uint16_t entry = 0;
    if (gameState->CurrentLot() && gameState->CurrentLot()->GetLotNumber()) {
        if (!mLotMessageShown) {
            entry = 0x2c;
            mLotMessageShown = true;
        }
    } else if (!mNeighborhoodMessageShown) {
        entry = 0x2d;
        mNeighborhoodMessageShown = true;
    }
    if (!entry) return;
    const TableText text(0xa9, entry);
    ShowMessageBox(text.AsInterface());
}

bool cAlbumManager::StartCapture(uint32_t mode, int32_t arg)
{
    mCaptureArgument = arg;
    if (!mCaptureWindow || mCaptureMode != mode) {
        mCaptureWindow = nullptr;
        mCaptureControls = nullptr;
        cRZAutoRefCount<cIGZWinProc> winProc;
        if (static_cast<uint8_t>(GZCOM()->GetClassObject(0x4c968065, cIGZWinProc::kIid, winProc.AsPPVoid()))) {
            uint32_t script = mode;
            switch (mode) {
            case 0: script = 0x3c605f90; break;
            case 1: script = 0x3c605f97; break;
            case 2: script = 0x3c605f95; break;
            }
            if (LoadUIScript(script, nullptr, winProc.Get(), mCaptureControls.AsOut(), true)) {
                mCaptureWindow = static_cast<cIGZWin *>(mCaptureControls->GetWindowAt(0));
                mCaptureMode = mode;
            }
        }
    }
    if (!mCaptureWindow) return false;

    constexpr uint32_t kFlag = 0x800;
    const bool wasSet = mCaptureWindow->IsFlagSet(kFlag);
    mCaptureWindow->SetFlag(kFlag, 1);
    mCaptureWindow->BringToFront();
    mCaptureWindow->SetFlag(kFlag, wasSet);
    mCaptureWindow->SetVisible(1);
    mCaptureActive = true;
    return true;
}

bool cAlbumManager::AddSnapshot(const char *path, const cGZRect *bounds, uint32_t quality)
{
    return AddAlbumPicture(path, bounds, quality, true);
}

bool cAlbumManager::StopCapture()
{
    if (mCaptureWindow) mCaptureWindow->Hide();
    mCaptureActive = false;
    return static_cast<bool>(mCaptureWindow);
}

bool cAlbumManager::HasCapturedFile() { return !mCapturedFile.IsEmpty() && !mCaptureActive; }

bool cAlbumManager::GetCapturedFilePath(cIGZString *out)
{
    out->Copy(mCapturedFile);
    return !mCapturedFile.IsEmpty();
}

bool cAlbumManager::Import(ifaces::cITSDataImportExportContext *context)
{
    if (!context) return false;
    cRZAutoRefCount<cITSNeighborhoodDataImportExportContext> hood;
    if (!context->QueryInterface(cITSNeighborhoodDataImportExportContext::kIid, hood.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    if (!context->QueryHeld(cIGZPersistDBSegment::kIID, segment.AsPPVoid())) return false;

    cRZString source;
    segment->GetPath(source);
    cRZFileName segmentPath(source);
    source.mString = BuiltString([&](cRZString *out) { segmentPath.GetDrivePath(out); }).mString;
    cRZFileName::NormaliseSeparators(&source, '/');
    source.mString += "Storytelling";
    cRZFileName::NormaliseSeparators(&source, '/');

    cRZString target;
    BuildNeighborhoodStorytellingPath(GlobalGameState()->GetNeighborhoodInfo()->GetFilePrefix(), &target, true, -1);

    RenameMap renames;
    DirectoryScan scan(&source, false, false, false);
    ImportImages(scan, target, *hood.Get(), renames);
    ImportAlbums(scan, target, *hood.Get(), renames);
    return true;
}

uint32_t __cdecl AlbumIdFromFilename(const cRZString *path)
{
    cRZFileName parts(*path);
    const cRZString name(*parts.GetName());
    constexpr uint32_t kPrefixLength = sizeof(kAlbumFilePrefix) - 1;
    if (path->Strlen() < kPrefixLength + kIdDigits) return 0;
    const cRZString digits = BuiltString([&](cRZString *out) { Sub(name).Mid(out, kPrefixLength, kIdDigits); });
    return hexparse::ParseHex32(digits.ToChar());
}

bool __cdecl ParseImageFilename(const cIGZString *name, uint32_t *id, uint32_t *index)
{
    cRZString rest(*name);
    cRZString kind;
    cRZString idText;
    cRZString indexText;
    const bool hasKind = rest.SplitAt('_', kind);
    const bool hasId = rest.SplitAt('_', idText);
    const bool hasIndex = rest.SplitAt('.', indexText);
    if (!hasKind || !hasId || !hasIndex) return false;
    *id = hexparse::ParseHex32(idText.ToChar());
    *index = hexparse::ParseHex32(indexText.ToChar());
    return true;
}

bool __cdecl GetNeighborhoodKindLetter(cIGZString *out)
{
    cITSNeighborhoodInfo *const info = GlobalGameState()->GetSeasonController();
    if (!info) return false;
    const char *letter = "n";
    switch (info->GetKind()) {
    case 5: letter = "f"; break;
    case 6: letter = "m"; break;
    case 7: letter = "t"; break;
    }
    *out = cRZString(letter);
    return true;
}

bool __cdecl FormatSnapshotFilename(uint32_t id, uint32_t index, cIGZString *out, bool withKind)
{
    out->Sprintf("snapshot_%08lx_%08lx.jpg", id, index);
    if (withKind) PutKindLetterInFront(*out);
    return true;
}

bool __cdecl FormatThumbnailFilename(uint32_t id, uint32_t index, cIGZString *out, bool withKind)
{
    out->Sprintf("thumbnail_%08lx_%08lx.jpg", id, index);
    if (withKind) PutKindLetterInFront(*out);
    return true;
}

void __cdecl ShowMessageBox(const cIGZString *text)
{
    const cRZString title(RZFramework()->Application()->ModuleName());
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
        toolbar->ShowDialog(text, &title, 0, 0, nullptr);
    }
}

// ---- the original's entry points ----

void *__fastcall cAlbumManagerAdapters::DeletingDestructor(cAlbumManager *self, void *, uint32_t flags)
{
    self->cAlbumManager::~cAlbumManager();
    if (flags & 1) ::operator delete(self, sizeof(cAlbumManager));
    return self;
}

void __fastcall cAlbumManagerAdapters::Destruct(cAlbumManager *self, void *) { self->cAlbumManager::~cAlbumManager(); }

bool __fastcall cAlbumManagerAdapters::QueryInterface(cAlbumManager *self, void *, uint32_t riid, void **out)
{
    return self->cAlbumManager::QueryInterface(riid, out);
}

bool __fastcall cAlbumManagerAdapters::Init(cAlbumManager *self, void *) { return self->cAlbumManager::Init(); }

cAlbumManager *__fastcall cAlbumManagerAdapters::Construct(void *memory, void *) { return ::new (memory) cAlbumManager; }

bool __fastcall cAlbumManagerAdapters::Shutdown(cAlbumManager *self, void *) { return self->cAlbumManager::Shutdown(); }

bool __fastcall cAlbumManagerAdapters::AddSnapshot(cIAlbumManager *face, void *, const char *path, const cGZRect *bounds,
                                                   uint32_t quality)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::AddSnapshot(path, bounds, quality);
}

bool __fastcall cAlbumManagerAdapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::DoMessage(message);
}

bool __fastcall cAlbumManagerAdapters::SelectAlbum(cIAlbumManager *face, void *, uint32_t id)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::SelectAlbum(id);
}

bool __fastcall cAlbumManagerAdapters::CreateAlbum(cIAlbumManager *face, void *, uint32_t id)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::CreateAlbum(id);
}

bool __fastcall cAlbumManagerAdapters::DeleteAlbum(cIAlbumManager *face, void *, uint32_t id)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::DeleteAlbum(id);
}

bool __fastcall cAlbumManagerAdapters::SaveAlbum(cIAlbumManager *face, void *)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::SaveAlbum();
}

uint32_t __fastcall cAlbumManagerAdapters::CreateEntry(cIAlbumManager *face, void *, uint32_t albumId)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::CreateEntry(albumId);
}

bool __fastcall cAlbumManagerAdapters::SelectContextAlbum(cIAlbumManager *face, void *)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::SelectContextAlbum();
}

uint32_t __fastcall cAlbumManagerAdapters::GetContextAlbumId(cIAlbumManager *face, void *)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::GetContextAlbumId();
}

void __fastcall cAlbumManagerAdapters::ShowFirstUseMessage(cIAlbumManager *face, void *)
{
    static_cast<cAlbumManager *>(face)->cAlbumManager::ShowFirstUseMessage();
}

bool __fastcall cAlbumManagerAdapters::StartCapture(cIAlbumManager *face, void *, uint32_t mode, int32_t arg)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::StartCapture(mode, arg);
}

bool __fastcall cAlbumManagerAdapters::StopCapture(cIAlbumManager *face, void *)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::StopCapture();
}

bool __fastcall cAlbumManagerAdapters::HasCapturedFile(cIAlbumManager *face, void *)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::HasCapturedFile();
}

bool __fastcall cAlbumManagerAdapters::GetCapturedFilePath(cIAlbumManager *face, void *, cIGZString *out)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::GetCapturedFilePath(out);
}

bool __fastcall cAlbumManagerAdapters::Import(cITSDataContainer *face, void *,
                                              ifaces::cITSDataImportExportContext *context)
{
    return static_cast<cAlbumManager *>(face)->cAlbumManager::Import(context);
}

bool __fastcall cAlbumManagerAdapters::AlbumExists(const cAlbumManager *self, void *, uint32_t id)
{
    return self->AlbumExists(id);
}

} // namespace nTSUI
