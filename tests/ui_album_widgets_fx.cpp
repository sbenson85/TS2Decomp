// The storytelling album's world and stand-ins (tests/ui_album_widgets_fx.h).
#include "ui_album_widgets_fx.h"

#include "app/ReportText.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"
#include "rz/GameAllocator.h"

#include <new>

namespace clothing_test {
namespace {
cRZString *__cdecl StandAlbumDirectory()
{
    const InFake inFake;
    static cRZString sDirectory(kAlbumDirectory);
    return &sDirectory;
}
} // namespace

AlbumWorld *gAlbumWorld = nullptr;

// ---- The world ------------------------------------------------------------------------------------------------------

AlbumWorld::AlbumWorld(World &w) : world(w)
{
    const InFake inFake;
    gAlbumWorld = this;
    for (Thing *t : {&services, &manager, &oldMessages, &defaults, &font, &hoods, static_cast<Thing *>(&album),
                     static_cast<Thing *>(&otherAlbum), static_cast<Thing *>(&scaled), static_cast<Thing *>(&frames), static_cast<Thing *>(&mask),
                     static_cast<Thing *>(&hood),
                     static_cast<Thing *>(&mainHood), static_cast<Thing *>(&subHood), static_cast<Thing *>(&lastHood),
                     static_cast<Thing *>(&smiths), static_cast<Thing *>(&joneses)}) {
        w.Know(*t);
    }
    currentFamily = activeFamily = lotFamily = &smiths;
    lotOfGame = &w.lot;
    otherAlbum.id = 0x99;
    mainOfHood = &mainHood;
    w.products[cGZBuffer::kClassId] = {&scaled};
    w.cells.Set(kCellUIServices, services.get());
    w.cells.Set(kCellGameState, w.gameState.get());
    w.cells.Set(kCellUIDefaults, defaults.get());
    w.cells.Set(kCellOldMessages, oldMessages.get());
    Extend(w.window);
    Extend(w.mainWindow);
    w.window.parent = &w.mainWindow;

    // The services that are asked for each time instead of kept: (interface, service).
    w.framework.Do(5, 3, [this](const uint32_t *a) {
        const struct {
            uint32_t service, iid;
            Thing *thing;
        } known[] = {{0x441e5070, 0x54b7d5, &world.languages},
                     {0x0bd09b0b, 0xebd09b07, &services},
                     {0x64063387, 0xc1085722, &oldMessages},
                     {0x4fa845b, 0x652294c7, &world.messages},
                     {0xa417445e, 0x5a4, &world.winMgr}};
        for (const auto &entry : known) {
            if (a[0] != entry.service || a[1] != entry.iid) continue;
            entry.thing->HandOut(a[2]);
            return Answered<bool>(1);
        }
        Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
        return Answered<bool>(0);
    });
    services.Get(&cITSUIServiceManager::GetService5, [this] { return hasManager ? U(manager.get()) : 0u; });
    manager.Get(&cIAlbumManager::GetCurrentAlbum, [this] { return hasCurrentAlbum ? U(album.get()) : 0u; });
    manager.Spy(&cIAlbumManager::UnidentifiedSlot24, "UnidentifiedSlot24");
    // For callers in CurrentAlbumDirectory's own file, which its stand-in need not reach.
    manager.Get(&cIAlbumManager::GetNeighborhoodDirectory, [] { return U(StandAlbumDirectory()); });
    manager.Get(&cIAlbumManager::GetUserDirectory, [] { return U(StandAlbumDirectory()); });

    using WinMgr = ifaces::cIGZWinMgr;
    w.winMgr.Get(&WinMgr::GetFocus, [this] { return focus != nullptr ? U(focus->get()) : 0u; });
    w.winMgr.Spy(&WinMgr::SetFocus, "SetFocus");
    w.winMgr.Do(SlotOf(&WinMgr::PostWinMessageStruct), 2, [](const uint32_t *a) {
        const auto *words = reinterpret_cast<const uint32_t *>(a[1]);
        Log("winMgr.Post(" + Tag(reinterpret_cast<void *>(a[0])) + "," + KeyText(words) + ")");
        return 0u;
    });

    // The new message server (messages) and the old one.
    const auto said = [](const char *how, const uint32_t *a) {
        auto *message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
        std::string text = std::string("messages.") + how + "(" + Hex(message->GetType());
        if (message->HasData1()) text += ",data1 " + Hex(message->GetData1());
        if (message->HasData2()) text += ",data2 " + Hex(message->GetData2());
        void *string = nullptr;
        if (message->HasString() && message->GetString(cRZString::kGZIID_cIGZString, &string)) {
            text += ",\"" + TextOf(static_cast<cIGZString *>(string)) + "\"";
            static_cast<cIGZString *>(string)->Release();
        }
        Log(text + ")");
        return Answered<bool>(1);
    };
    w.messages.Do(SlotOf(&cIGZMessageServer2::MessageSend), 1, [said](const uint32_t *a) { return said("Send", a); });
    w.messages.Do(SlotOf(&cIGZMessageServer2::MessagePost), 2, [said](const uint32_t *a) {
        return said((a[1] & 0xff) != 0 ? "Post, urgent" : "Post", a);
    });
    w.messages.Spy(&cIGZMessageServer2::AddNotification, "AddNotification");
    w.messages.Spy(&cIGZMessageServer2::RemoveNotification, "RemoveNotification");
    oldMessages.Spy(&ifaces::cIGZMessageServer::RemoveNotification, "RemoveNotification");

    defaults.Get(&cIGZUIDefaults::GetFont, [this](const uint32_t *a) {
        Log("defaults.GetFont(" + Hex(a[0]) + ")");
        return U(font.get());
    });
    font.SpyWide<46>(&cIGZFont::FitRect, "FitRect", [this](const uint32_t *) { return uint32_t(textFits); });

    // Whose album it is.
    using Game = cITSGameStateController;
    w.gameState.Get(&Game::GetModeId, [this] { return mode; });
    w.gameState.Get(&Game::GetNeighborhoodInfo, [this] { return hasHood ? U(hood.get()) : 0u; });
    w.gameState.Get(&Game::GetCurrentFamily, [this] { return currentFamily != nullptr ? U(currentFamily->get()) : 0u; });
    w.gameState.Get(&Game::GetActiveFamily, [this] { return activeFamily != nullptr ? U(activeFamily->get()) : 0u; });
    w.gameState.Get(&Game::CurrentLot, [this] { return lotOfGame != nullptr ? U(lotOfGame->get()) : 0u; });
    w.lot.Get(&cITSLotInfo::GetLotNumber, [] { return 0x17; });
    w.families.Do(SlotOf(&cITSFamilyManager::GetFamilyIds), 1, [](const uint32_t *a) {
        auto *ids = reinterpret_cast<std::vector<int16_t, GZServiceAllocator<int16_t>> *>(a[0]);
        for (const int16_t id : {int16_t(-1), int16_t(3), int16_t(4)}) ids->push_back(id);
        return 1u;
    });
    w.families.Get(&cITSFamilyManager::GetFamily,
                   [this](const uint32_t *a) { return a[0] == 3 ? U(joneses.get()) : a[0] == 4 ? U(smiths.get()) : 0u; });
    w.families.Get(&cITSFamilyManager::FindFamilyByLot, [this](const uint32_t *a) {
        return a[0] == 0x17 && lotFamily != nullptr ? U(lotFamily->get()) : 0u;
    });
    w.globals.Get(&cITSGlobals::GetNeighborhoodManager, [this] { return hasHoods ? U(hoods.get()) : 0u; });
    hoods.Get(&cITSNeighborhoodManager::GetByName, [this](const uint32_t *a) {
        if (std::strcmp(reinterpret_cast<const char *>(a[0]), "N002") != 0) return 0u;
        return mainOfHood != nullptr ? U(mainOfHood->get()) : 0u;
    });
    hoods.Do(SlotOf(&cITSNeighborhoodManager::GetNamedList), 2, [this](const uint32_t *a) {
        auto *list = reinterpret_cast<ServiceRefVector *>(a[1]);
        for (HoodThing *each : {&subHood, &lastHood}) list->PushBack(each->get());
        return Answered<bool>(1);
    });
}

AlbumWorld::~AlbumWorld() { gAlbumWorld = nullptr; }

void AlbumWorld::Extend(WindowThing &window)
{
    WindowThing *const w = &window;
    visible[w] = true;
    window.Get(&Win::GetWinMgr, [this] { return U(world.winMgr.get()); });
    window.Get(&Win::IsVisible, [this, w] { return visible[w]; });
    window.Get(&Win::GetUserData, [this, w] { return userData[w]; });
    window.Spy(&Win::BringToFront, "BringToFront");
    window.Spy(&Win::Invalidate, "Invalidate");
    window.Do(SlotOf(&Win::DoMessage), 1, [w](const uint32_t *a) {
        Log(w->obj.label + ".DoMessage(" + KeyText(reinterpret_cast<void *>(a[0])) + ")");
        return Answered<bool>(1);
    });
    window.Do(SlotOf(&Win::AddMessageHook), 1, [this, w](const uint32_t *a) {
        auto *hook = reinterpret_cast<cIGZUnknown *>(a[0]);
        Log(w->obj.label + ".AddMessageHook");
        hook->AddRef();
        hooks.push_back(hook);
        return Answered<bool>(1);
    });
}

ButtonThing &AlbumWorld::Extend(ButtonThing &button)
{
    Extend(button.window);
    button.Spy(&cIGZWinBtn::SetType, "SetType");
    button.Do(SlotOf(&cIGZWinBtn::SetStyle), 2, [&button](const uint32_t *a) {
        Log(button.obj.label + ".SetStyle(" + Hex(a[0]) + "," + Hex(a[1] & 0xff) + ")");
        return Answered<bool>(1);
    });
    button.Spy(&cIGZWinBtn::SetFontID, "SetFontID");
    button.Get(&cIGZWinBtn::IsChecked, [&button] { return button.on; });
    return button;
}

BadgeThing &AlbumWorld::NewBadge(const std::string &name, uint32_t id, WindowThing &parent)
{
    BadgeThing &made = world.New<BadgeThing>(name, id);
    world.Know(made.window);
    parent.directParts[{id, cIGZWinBitmap::kIID}] = &made;
    difftest::NotCounted notCounted;
    badges.push_back(&made);
    return made;
}

PictureThing &AlbumWorld::NewPicture(const std::string &path, int32_t width, int32_t height)
{
    PictureThing &made = world.New<PictureThing>("picture of " + path, width, height);
    difftest::NotCounted notCounted;
    pictures[path] = &made;
    return made;
}

EntryThing &AlbumWorld::NewEntry(AlbumThing &to, const std::string &picture)
{
    EntryThing &made = world.New<EntryThing>("entry" + N(to.entries.size()), picture);
    difftest::NotCounted notCounted;
    to.entries.push_back(&made);
    return made;
}

void AlbumWorld::AddFiles(const std::string &letter, uint32_t albumId, uint32_t number, uint32_t time)
{
    difftest::NotCounted notCounted;
    char ids[32];
    std::snprintf(ids, sizeof ids, "%08x_%08x.jpg", albumId, number);
    files[kAlbumDirectory + letter + "snapshot_" + ids] = time;
    files[kAlbumDirectory + letter + "thumbnail_" + ids] = time;
}

std::string AlbumWorld::StateText() const
{
    std::string text = " badges:";
    for (const BadgeThing *badge : badges) text += badge->shown;
    text += " files:";
    for (const auto &[path, time] : files) text += path.substr(path.rfind('/') + 1) + " ";
    text += " on:";
    for (const uint32_t id : pressed) text += Hex(id) + " ";
    return text;
}

void AlbumWorld::FillSnapshotCell(WindowThing &cell)
{
    Extend(cell);
    BitmapThing &frame = world.NewBitmap(cell.obj.label + ".frame", 1, cell);
    frame.image = &frames;
    LogImageRects(frame);
    BitmapThing &picture = world.NewBitmap(cell.obj.label + ".picture", 2, cell);
    picture.image = &mask;
    cell.parts[{2, cIGZWinBitmap::kIID}] = &picture;
    Extend(frame.window);
    Extend(picture.window);
    Extend(world.NewButton(cell.obj.label + ".button", 3, cell));
    for (const uint32_t badge : {4u, 5u, 6u}) NewBadge(cell.obj.label + ".badge", badge, cell);
}

void AlbumWorld::FillShotCell(WindowThing &cell)
{
    // The original leaves the number of the entry in the album as it was (0x761a56 goes from +0x50 to +0x58), and the bin
    // asks for it in cells that show no entry, which are hidden.
    static_cast<cTSWinProcAlbumShotsThumbnail *>(world.cellProcedure)->mAlbumIndex = 0;
    Extend(cell);
    Extend(world.NewBitmap(cell.obj.label + ".image", 1, cell).window);
    Extend(world.NewButton(cell.obj.label + ".button", 0x4c916d2b, cell));
    BitmapThing &shape = world.NewBitmap(cell.obj.label + ".mask", 0x2c8006cc, cell);
    shape.image = &mask;
    cell.parts[{0x2c8006cc, cIGZWinBitmap::kIID}] = &shape;
    for (const uint32_t badge : {2u, 3u, 4u}) NewBadge(cell.obj.label + ".badge", badge, cell);
}

void AlbumWorld::FillBlogCell(WindowThing &cell)
{
    // As the shots': 0x764d19 goes from +0xc to +0x18.
    static_cast<cTSWinProcAlbumBlogBinThumbnail *>(world.cellProcedure)->mSlotId = 0;
    static_cast<cTSWinProcAlbumBlogBinThumbnail *>(world.cellProcedure)->mAlbumIndex = 0;
    Extend(cell);
    for (const uint32_t bitmap : {0x2dee4991u, 0x0dee5360u}) {
        BitmapThing &made = world.NewBitmap(cell.obj.label + ".bitmap" + Hex(bitmap & 0xf), bitmap, cell);
        Extend(made.window);
        cell.parts[{bitmap, cIGZWinBitmap::kIID}] = &made;
    }
    ButtonThing &button = Extend(world.NewButton(cell.obj.label + ".button", 0x4dee49b3, cell));
    cell.parts[{0x4dee49b3, cIGZWinBtn::kIID}] = &button;
    NewEdit(cell.obj.label + ".edit", 0x4dee49be, cell);
}

EditThing &AlbumWorld::NewEdit(const std::string &name, uint32_t id, WindowThing &parent)
{
    EditThing &made = world.New<EditThing>(name, id);
    world.Know(made.window);
    parent.directParts[{id, cIGZWinTextEdit::kIID}] = &made;
    parent.parts[{id, cIGZWinTextEdit::kIID}] = &made;
    return made;
}

void LogImageRects(BitmapThing &bitmap)
{
    bitmap.Do(SlotOf(&cIGZWinBitmap::SetImageRect), 1, [&bitmap](const uint32_t *a) {
        Log(bitmap.obj.label + ".SetImageRect(" + KeyText(reinterpret_cast<void *>(a[0])) + ")");
        return 1u;
    });
}

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

namespace {

bool __cdecl StandLoadPicture(const char *path, uint32_t format, cIGZBuffer **out)
{
    const InFake inFake;
    Log(std::string("LoadPicture(") + path + "," + Hex(format) + ")");
    const auto it = gAlbumWorld->pictures.find(path);
    if (it == gAlbumWorld->pictures.end()) return false;
    it->second->HandOut(U(out));
    return true;
}
bool __cdecl StandHoodDirectory(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    const InFake inFake;
    Log("StorytellingPath(" + TextOf(name) + "," + N(userData) + "," + N(mask) + ")");
    out->FromChar("C:/N002/"); // short: no allocation
    return true;
}
bool __fastcall StandScan(DirectoryScan *scan, void *)
{
    const std::string directory = scan->mDirectory.mString;
    Log("Scan(" + directory + scan->mPattern.mString + ")");
    scan->mEntries.clear();
    uint32_t count = 0;
    const auto add = [&](const std::string &name, uint32_t kind) {
        scan->mEntries.emplace_back(scan);
        scan->mEntries.back().mName.mString = name;
        scan->mEntries.back().mKind = kind;
        ++count;
    };
    add("a folder", dscan::kFolder);
    for (const auto &[path, time] : gAlbumWorld->files)
        if (path.compare(0, directory.size(), directory) == 0) add(path.substr(directory.size()), dscan::kFile);
    scan->mCount = count;
    scan->mCursorIndex = -1;
    return true;
}
bool __fastcall StandListFiles(DirectoryScan *scan, void *, dscan::PathList *out)
{
    const std::string directory = scan->mDirectory.mString;
    Log("ListFiles(" + directory + scan->mPattern.mString + ")");
    for (const auto &[path, time] : gAlbumWorld->files)
        if (path.compare(0, directory.size(), directory) == 0) out->emplace_back(cRZString(path.substr(directory.size())));
    return !out->empty();
}
uint32_t __cdecl StandFileTime(const cIGZString *path, int32_t which)
{
    const InFake inFake;
    if (which != 2) Log("PathFileTime(" + TextOf(path) + "," + N(which) + ")");
    const auto it = gAlbumWorld->files.find(path->ToChar());
    return it == gAlbumWorld->files.end() ? 0 : it->second;
}
bool __cdecl StandPathDelete(const cIGZString *path)
{
    const InFake inFake;
    Log("PathDelete(" + TextOf(path) + ")");
    return gAlbumWorld->files.erase(path->ToChar()) != 0;
}
bool __cdecl StandSetAttributes(const cIGZString *path, uint32_t mask, bool enable)
{
    Log("PathSetAttributes(" + TextOf(path) + "," + Hex(mask) + "," + N(enable) + ")");
    return true;
}
bool __cdecl StandSetTime(const cIGZString *path, int32_t which, int32_t seconds)
{
    const bool isNow = std::abs(int64_t(std::time(nullptr)) - seconds) < 100;
    Log("PathSetTime(" + TextOf(path) + "," + N(which) + (isNow ? ",now)" : "," + N(seconds) + ")"));
    return true;
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    const InFake inFake;
    return gAlbumWorld->files.count(path.ToChar()) != 0;
}
bool __cdecl StandCopyPath(const cIGZString &from, const cIGZString &to, uint8_t overwrite)
{
    const InFake inFake;
    Log("CopyPath(" + TextOf(&from) + "," + TextOf(&to) + "," + N(overwrite) + ")");
    if (gAlbumWorld->uncopyable.count(to.ToChar()) != 0) return false;
    gAlbumWorld->files[to.ToChar()] = 5000;
    return true;
}
bool __cdecl StandResample(cIGZBuffer *target, cIGZBuffer *source, uint8_t zeroTransparent)
{
    Log("ResampleBuffer(" + Tag(target) + "," + Tag(source) + "," + N(zeroTransparent) + ")");
    return true;
}
bool __cdecl StandApplyMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")");
    return true;
}
void __cdecl StandElide(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap)
{
    const InFake inFake;
    Log("ElideText(" + TextOf(text) + "," + Hex(fontId) + "," + N(width) + "," + N(height) + "," + N(wrap) + ")");
    text->FromChar("elided"); // short: no allocation
}
bool __cdecl StandKeyDown(uint32_t key)
{
    if (key != 0x11) Log("AsyncKeyDown(" + Hex(key) + ")");
    return gAlbumWorld->controlHeld;
}
uint8_t __cdecl StandPressButton(void *window, uint32_t id, uint32_t pressed)
{
    const InFake inFake;
    // Not when it is put in the state it was last put in: the viewer does two buttons twice (0x610fc9, 0x610fd7).
    const auto [last, isFirst] = gAlbumWorld->putIn.try_emplace(id, (pressed & 0xff) != 0);
    if (isFirst || last->second != ((pressed & 0xff) != 0))
        Log("PressButton(" + Tag(window) + "," + Hex(id) + "," + Hex(pressed & 0xff) + ")");
    last->second = (pressed & 0xff) != 0;
    if ((pressed & 0xff) != 0) {
        gAlbumWorld->pressed.insert(id);
    } else {
        gAlbumWorld->pressed.erase(id);
    }
    return 1;
}
uint8_t __cdecl StandIsPressed(void *window, uint32_t id)
{
    if (window != gWorld->window.get()) Log("IsPressed(" + Tag(window) + ")");
    return gAlbumWorld->pressed.count(id) != 0;
}

// A text of the string tables: which one it is, and a place for a name.
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    const InFake inFake;
    if (group != 0x7fa7dc7c || type != cTSString::kStringTableType) Log("table text " + Hex(group) + "," + Hex(type));
    self->ConstructEmpty();
    self->mString.FromChar(("T" + N(table & 0xffff) + "," + N(entry & 0xffff) + " %s").c_str()); // short: no allocation
    return self;
}

// The original's strings of the neighbourhood kinds' letters, which its static initialisers would have built: the shots'
// thumbnails' three and the snapshots' four.
struct KindLetters {
    static constexpr std::pair<uint32_t, const char *> kLetters[] = {
        {0x10de7f8, "t"}, {0x10de818, "f"}, {0x10de838, "m"}, {0x10de878, "t"}, {0x10de898, "f"}, {0x10de8b8, "m"}, {0x10de8d8, "n"}};
    alignas(4) uint8_t saved[std::size(kLetters)][sizeof(std::string)];

    KindLetters()
    {
        for (size_t i = 0; i < std::size(kLetters); ++i) {
            void *const cell = GameAddress<void>(kLetters[i].first);
            std::memcpy(saved[i], cell, sizeof(std::string));
            ::new (cell) std::string(kLetters[i].second);
        }
    }
    ~KindLetters()
    {
        for (size_t i = 0; i < std::size(kLetters); ++i)
            std::memcpy(GameAddress<void>(kLetters[i].first), saved[i], sizeof(std::string)); // short texts: nothing to free
    }
};

int64_t __cdecl HostTime(int64_t *out)
{
    const int64_t now = std::time(nullptr);
    if (out != nullptr) *out = now;
    return now;
}

} // namespace

struct AlbumStands::Patches {
    KindLetters letters;
    // The clock: the image's C runtime is not initialised, and its two callers have replacements with tests of their own.
    shape::CodePatch time{0x82fbf6u, Code(&HostTime)}, now{0x144ff4u, Code(&appbase::cRZTimeAdapters::Now)},
        today{0x1b96f1u, Code(&appbase::cRZDateAdapters::Today)};
    shape::StandIn directory{0x75fd9c, &nTSUI::CurrentAlbumDirectory, &StandAlbumDirectory};
    shape::StandIn loadPicture{0x75f4d6, &nTSUI::LoadPicture, &StandLoadPicture};
    shape::StandIn hoodDirectory{0xc0b3c0, &BuildNeighborhoodStorytellingPath, &StandHoodDirectory};
    shape::StandIn scan{0x1c5896, &DirectoryScan::Scan, &StandScan};
    shape::StandIn listFiles{0x1c5bbd, &DirectoryScan::ListFiles, &StandListFiles};
    shape::StandIn fileTime{0x1c2068, &PathFileTime, &StandFileTime};
    shape::StandIn deletePath{0x1c2e25, &PathDelete, &StandPathDelete};
    shape::StandIn setAttributes{0x1c3505, &PathSetAttributes, &StandSetAttributes};
    shape::StandIn setTime{0x1c37b1, &PathSetTime, &StandSetTime};
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn copyPath{0x1c0ff8, &cRZFile::CopyPath, &StandCopyPath};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandApplyMask};
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElide};
    shape::StandIn keyDown{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    shape::StandIn pressButton{0x9351fd, &FindChildAndSetEnabled, &StandPressButton};
    shape::StandIn isPressed{0x935100, &FindChildIsOn, &StandIsPressed};
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
};

AlbumStands::AlbumStands() : patches(std::make_unique<Patches>()) {}
AlbumStands::~AlbumStands() = default;

} // namespace clothing_test
