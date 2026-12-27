#pragma once
// The storytelling album around its viewer, bins and thumbnails (lane 261223zp), on top of the widgets' world of
// tests/ui_clothing_dialogs_fx.h: the album manager with an album and its entries, the picture files, the neighbourhoods and
// families whose albums they are, and the windows' extra slots.
//
// Used by tests/ui_album_thumbnails.cpp, tests/ui_album_bins.cpp and tests/ui_winproc_view_story_album.cpp.
// The picture files are a list of paths and times that the stand-ins for the game's file functions read and change; both
// sides go through the same stand-ins (shape::StandIn).
#include "ui_widget_checks.h"

#include "gz/cGZBuffer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZKeyboard.h"
#include "misc/UtilitiesD.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "simantics/ServiceRefVector.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/AlbumPictures.h"
#include "ui/ElideText.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cIGZUIDefaults.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSAlbumLoader.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcGrid.h"

#include <algorithm>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace clothing_test {

using nTSUI::cIAlbum;
using nTSUI::cIAlbumEntry;
using nTSUI::cIAlbumManager;

inline const char kAlbumDirectory[] = "C:/a player's/Storytelling/";
inline constexpr uint32_t kOwnAlbum = 0x11, kHoodAlbum = 0x22, kFamilyAlbum = 0x33;

inline std::string TextOf(const cIGZString *text) { return text != nullptr ? std::string(text->ToChar()) : "null"; }

// ---- Fakes ----------------------------------------------------------------------------------------------------------

// fakes: nTSUI::cIAlbumEntry
struct EntryThing : Thing {
    cRZString text, thumbnail, snapshot;

    EntryThing(const std::string &name, const std::string &picture) : Thing(name)
    {
        text.FromChar(("text of " + name).c_str());
        if (!picture.empty()) { // "<letter>|<album>_<number>.jpg"
            const std::string letter = picture.substr(0, picture.find('|'));
            const std::string rest = picture.substr(picture.find('|') + 1);
            thumbnail.FromChar((letter + "thumbnail_" + rest).c_str());
            snapshot.FromChar((letter + "snapshot_" + rest).c_str());
        }
        Get(&cIAlbumEntry::GetText, [this] { return U(static_cast<cIGZString *>(&text)); });
        Get(&cIAlbumEntry::GetThumbnailFilename, [this] { return U(static_cast<cIGZString *>(&thumbnail)); });
        Get(&cIAlbumEntry::GetSnapshot, [this] { return U(static_cast<cIGZString *>(&snapshot)); });
        Spy(&cIAlbumEntry::SetText, "SetText", [this](const uint32_t *a) {
            text.FromChar(reinterpret_cast<const char *>(a[0]));
            return 1u;
        });
    }
};

// fakes: nTSUI::cIAlbum
struct AlbumThing : Thing {
    uint32_t id = kOwnAlbum, style = 0;
    bool dirty = false;
    cRZString title;
    std::vector<EntryThing *> entries;

    explicit AlbumThing(const std::string &name) : Thing(name)
    {
        Get(&cIAlbum::GetId, [this] { return id; });
        Get(&cIAlbum::GetEntryCount, [this] { return uint32_t(entries.size()); });
        Get(&cIAlbum::GetEntry, [this](const uint32_t *a) { return a[0] < entries.size() ? U(entries[a[0]]->get()) : 0u; });
        Do(SlotOf(&cIAlbum::AddEntry), 2, [this](const uint32_t *a) {
            auto *const entry = reinterpret_cast<cIAlbumEntry *>(a[0]);
            const std::string thumbnail = TextOf(entry->GetThumbnailFilename());
            Log(obj.label + ".AddEntry(" + thumbnail + "|" + TextOf(entry->GetSnapshot()) + "|" + TextOf(entry->GetText()) +
                "," + N(int32_t(a[1])) + ")");
            const auto at = entries.begin() + std::min<size_t>(a[1], entries.size());
            for (const Thing *known : gWorld->all) {
                if (known->obj.vt == *static_cast<void ***>(static_cast<void *>(entry))) {
                    entries.insert(at, static_cast<EntryThing *>(const_cast<Thing *>(known)));
                    return Answered<bool>(1);
                }
            }
            EntryThing &added = gWorld->New<EntryThing>("added", "");
            added.thumbnail.FromChar(thumbnail.c_str());
            added.snapshot.FromChar(TextOf(entry->GetSnapshot()).c_str());
            entries.insert(at, &added);
            return Answered<bool>(1);
        });
        Spy(&cIAlbum::RemoveEntry, "RemoveEntry", [this](const uint32_t *a) {
            if (a[0] >= entries.size()) return 0u;
            entries.erase(entries.begin() + a[0]);
            return 1u;
        });
        Get(&cIAlbum::GetTitle, [this] { return U(static_cast<cIGZString *>(&title)); });
        Spy(&cIAlbum::SetTitle, "SetTitle", [this](const uint32_t *a) {
            title.FromChar(reinterpret_cast<const char *>(a[0]));
            return 1u;
        });
        Get(&cIAlbum::GetStyle, [this] { return style; });
        Get(&cIAlbum::IsDirty, [this] { return uint32_t(dirty); });
        Spy(&cIAlbum::SetStyle, "SetStyle", [this](const uint32_t *a) { return style = a[0], 1u; });
    }
};

// fakes: cIGZBuffer
struct PictureThing : Thing {
    cGZRect bounds{};
    PictureThing(const std::string &name, int32_t width, int32_t height) : Thing(name)
    {
        bounds.left = 3;
        bounds.top = 5;
        bounds.right = 3 + width;
        bounds.bottom = 5 + height;
        Get(&cIGZBuffer::GetWidth, [this] { return bounds.right - bounds.left; });
        Get(&cIGZBuffer::GetHeight, [this] { return bounds.bottom - bounds.top; });
        Get(&cIGZBuffer::GetBoundsPtr, [this] { return U(&bounds); });
        Spy(&cIGZBuffer::Init, "Init");
        faces[cIGZBuffer::kIid] = this;
    }
};

// A badge: what it shows in the end counts, not the steps to it. fakes: cIGZWinBitmap
struct BadgeThing : BitmapThing {
    std::string shown = "?";
    BadgeThing(const std::string &name, uint32_t id) : BitmapThing(name, id)
    {
        window.Get(&Win::SetVisible, [this](const uint32_t *a) { return shown = N(a[0] & 0xff), 1u; });
        window.Get(&Win::Hide, [this] { return shown = "0", 1u; });
    }
};

void LogImageRects(BitmapThing &bitmap); // SetImageRect, with its four words

// fakes: cIGZWinTextEdit
struct EditThing : Thing {
    WindowThing window;
    cRZString text;
    EditThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        using Edit = cIGZWinTextEdit;
        faces[Edit::kIID] = this;
        Get(&Edit::GetWindow, [this] { return U(window.get()); });
        Get(&Edit::GetText, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(text.ToChar());
            return 1u;
        });
        Spy(&Edit::SetText, "SetText", [this](const uint32_t *a) {
            text.FromChar(reinterpret_cast<const cIGZString *>(a[0])->ToChar());
            return 1u;
        });
        Spy(&Edit::SetFlagBits, "SetFlagBits");
        Spy(&Edit::ScrollToTop, "ScrollToTop");
        Spy(&Edit::ScrollToBottom, "ScrollToBottom");
        Spy(&Edit::SetInsertIndex, "SetInsertIndex");
    }
};

// fakes: cITSNeighborhoodInfo
struct HoodThing : Thing {
    cRZString name, prefix;
    int32_t number;
    HoodThing(const std::string &label, int32_t id) : Thing(label), number(id)
    {
        name.FromChar(("the " + label).c_str());
        prefix.FromChar("N002");
        Get(&cITSNeighborhoodInfo::GetName, [this] { return U(&name); });
        Get(&cITSNeighborhoodInfo::GetFilePrefix, [this] { return U(&prefix); });
        Get(&cITSNeighborhoodInfo::GetNumber, [this] { return number; });
    }
};

// fakes: cITSFamily
struct FamilyThing : Thing {
    cRZString name;
    uint32_t id, kind = 1;
    FamilyThing(const std::string &label, uint32_t uniqueId) : Thing(label), id(uniqueId)
    {
        name.FromChar(("the " + label).c_str());
        Get(&cITSFamily::GetName, [this] { return U(&name); });
        Get(&cITSFamily::GetUniqueId, [this](const uint32_t *a) {
            if ((a[0] & 0xff) != 0) Log(obj.label + ".GetUniqueId(create)");
            return id;
        });
        Get(&cITSFamily::GetField0C, [this] { return kind; });
    }
};

// ---- The album's world ----------------------------------------------------------------------------------------------

struct AlbumWorld;
extern AlbumWorld *gAlbumWorld;

constexpr uint32_t kCellGameState = 0x10cc2a8, kCellUIDefaults = 0x10f51b0, kCellOldMessages = 0x10f5198;

struct AlbumWorld {
    World &world;
    Thing services{"services"}, manager{"manager"}, oldMessages{"oldMessages"}, defaults{"defaults"}, font{"font"},
        hoods{"hoods"};
    AlbumThing album{"album"}, otherAlbum{"otherAlbum"};
    PictureThing scaled{"scaled", 1, 1}, frames{"frames", 401, 30}, mask{"mask", 33, 22};
    HoodThing hood{"hood", int32_t(kHoodAlbum)}, mainHood{"mainHood", 0x44}, subHood{"subHood", 0x55}, lastHood{"lastHood", 0x66};
    FamilyThing smiths{"Smiths", kFamilyAlbum}, joneses{"Joneses", 0x77};
    bool hasManager = true, hasServices = true, hasCurrentAlbum = true, hasHoods = true, hasHood = true, textFits = true;
    bool controlHeld = false;
    Thing *currentFamily = nullptr, *activeFamily = nullptr, *mainOfHood = nullptr, *lotFamily = nullptr, *lotOfGame = nullptr;
    Thing *focus = nullptr;
    uint32_t mode = 0x0bea28c2;

    std::map<std::string, uint32_t> files;            // the picture files' times by path
    std::map<std::string, PictureThing *> pictures;   // what loads
    std::set<std::string> uncopyable;                 // CopyPath fails for these targets
    std::set<uint32_t> pressed;                       // the buttons that are on
    std::map<uint32_t, bool> putIn;                   // the state each button was last put in
    std::vector<BadgeThing *> badges;
    std::vector<cIGZUnknown *> hooks;                 // the windows' message filters
    std::map<const WindowThing *, bool> visible;
    std::map<const WindowThing *, uint32_t> userData;

    explicit AlbumWorld(World &w);
    ~AlbumWorld();

    // The slots the album's classes ask windows for, beyond the clothing dialogs'.
    void Extend(WindowThing &window);
    ButtonThing &Extend(ButtonThing &button);
    // The windows of a thumbnail's script, for the three kinds of thumbnails.
    void FillSnapshotCell(WindowThing &cell);
    void FillShotCell(WindowThing &cell);
    void FillBlogCell(WindowThing &cell);
    EditThing &NewEdit(const std::string &name, uint32_t id, WindowThing &parent);
    BadgeThing &NewBadge(const std::string &name, uint32_t id, WindowThing &parent);
    PictureThing &NewPicture(const std::string &path, int32_t width, int32_t height);
    EntryThing &NewEntry(AlbumThing &to, const std::string &picture);
    // `name` in the album's directory: its snapshot and its thumbnail.
    void AddFiles(const std::string &letter, uint32_t albumId, uint32_t number, uint32_t time);

    // The filters the windows hold go before the counts are looked at.
    void DropHooks()
    {
        for (cIGZUnknown *hook : hooks) hook->Release();
        hooks.clear();
    }
    std::string StateText() const;
};

struct AlbumStands {
    struct Patches;
    Stands stands;
    std::unique_ptr<Patches> patches;
    AlbumStands();
    ~AlbumStands();
};

// A scene of T with an album around it.
template <class T> struct AlbumScene : Scene<T> {
    AlbumWorld a;

    AlbumScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor, const Entry &destructor)
        : Scene<T>(context, whichSide, directRoute, constructor, destructor), a(*this)
    {
    }
};

inline std::string GridText(cTSWinProcGrid *d)
{
    return "window=" + RefText(d->mWindow) + " flags=" + Hex(d->mFlags) + " page=" + N(d->mCurrentPage) + " rows=" +
           N(d->mRows[0]) + "," + N(d->mRows[1]) + " cells=" + N(d->mMaxCells[0]) + "," + N(d->mMaxCells[1]) + "/" +
           N(d->mCells.size()) + "/" + N(d->mVisibleCellCount) + " margins=" + N(d->mThumbMarginX[0]) + "," +
           N(d->mThumbMarginX[1]) + "," + N(d->mThumbMarginY[0]) + "," + N(d->mThumbMarginY[1]);
}

// The four runs, the windows' filters dropped at the end of each.
template <class S>
void RunAlbum(difftest::Context &ctx, const std::string &what, const std::function<void(S &)> &body)
{
    Both<S>(ctx, what, [&body](S &s) {
        body(s);
        s.Counted([&s] { s.a.DropHooks(); });
    });
}

} // namespace clothing_test
