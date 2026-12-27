// Differential tests for the storytelling album itself (nTSUI::cAlbum) and the window procedure of the camera's viewfinder
// (nTSUI::cTSWinProcViewfinder) (lane 261226w; src/ui/). The world: tests/ui_album_widgets_fx.h; how the sides are run and
// what is compared: tests/ui_clothing_dialogs_fx.h; the factories: tests/ui_album_and_viewfinder_fx.h. The bodies folded
// with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x608752: an album's style (+0x24) is compared once something has set it: the constructor leaves it as it was (0x60878d
//    sets +0x20 and 0x608794 +0x28).
// Preconditions (the original uses these unchecked): an index of AddEntry and CreateEntry is negative or at most the number of
// entries (0x608624 inserts there), one of RemoveEntry is of an entry (0x60c36f).

#include "ui_album_and_viewfinder_fx.h"

#include "ui/cAlbum.h"
#include "ui/cTSWinProcViewfinder.h"

#include <optional>

namespace clothing_test {
namespace {

using nTSUI::cAlbum;
using Viewfinder = nTSUI::cTSWinProcViewfinder;

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cAlbum", cAlbum::kOriginalVTable, &cAlbum::OwnVTable},
    {"nTSUI::cTSWinProcViewfinder+0", Viewfinder::kOriginalVTable, &Viewfinder::OwnVTable},
    {"nTSUI::cTSWinProcViewfinder+4", Viewfinder::kOriginalFaceVTable, &Viewfinder::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- nTSUI::cAlbum --------------------------------------------------------------------------------------------------

Entry AlbumSlot(uint32_t rva, int slot) { return SlotEntry(rva, 0, slot, cAlbum::OwnVTable()); }

const Entry kAlbumConstructor{0x608752, 0, -1, &nTSUI_cAlbum_Constructor};

struct StoryScene : AlbumScene<cAlbum> {
    bool hasStyle = false;

    StoryScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kAlbumConstructor, AlbumSlot(0x608e09, 36))
    {
    }
    cIAlbum *Album() const { return static_cast<cIAlbum *>(object); }
    // Through the getters, most of them folded bodies.
    std::string Fields() override
    {
        cIAlbum *const album = Album();
        std::string text = "id=" + Hex(album->GetId()) + " lot=" + Hex(album->GetLotId()) + " family=" +
                           Hex(album->GetFamilyId()) + " dirty=" + N(album->IsDirty()) +
                           (hasStyle ? " style=" + Hex(album->GetStyle()) : "");
        for (const cIGZString *string : {album->GetNeighborhoodName(), album->GetLotName(), album->GetFamilyName(),
                                         album->GetTitle(), album->GetThumbnailFilename(), album->GetLinkName(),
                                         album->GetUploadDescription()})
            text += " " + Hex(U(string) - U(object)) + ":" + TextOf(string);
        text += " keywords " + Hex(U(album->GetKeywords()) - U(object)) + ":" + N(int64_t(album->GetKeywords()->size()));
        text += " entries " + N(album->GetEntryCount()) + "/" + N(int64_t(d->mEntries.size())) + ":";
        for (const auto &entry : d->mEntries) text += RefText(entry) + " ";
        return text;
    }
    EntryThing &NewEntry(const std::string &name, const std::string &picture = "") { return New<EntryThing>(name, picture); }
    void Add(EntryThing *entry, int32_t index)
    {
        CallBool("AddEntry", AlbumSlot(0x608f2e, 7), entry != nullptr ? entry->get() : nullptr, index);
    }
    void Fill()
    {
        Counted([this] {
            const char *const text = "a text that does not fit in the string itself";
            Album()->SetTitle(text);
            Album()->SetLinkName(text);
            Album()->SetUploadDescription(text);
            Album()->SetNeighborhoodName(text);
            Album()->SetLotName(text);
            Album()->SetFamilyName(text);
            Album()->SetThumbnailFilename(text);
            for (int i = 0; i < 2; ++i)
                Album()->GetKeywords()->push_back(cRZAutoRefCount<cRZString>(new cRZString(text)));
        });
        for (const char *name : {"one", "two"}) Add(&NewEntry(name), -1);
    }
};

void RunStory(difftest::Context &ctx, const std::string &what, const std::function<void(StoryScene &)> &body)
{
    RunAlbum<StoryScene>(ctx, what, body);
}

DIFF_TEST(Album_Factory, 0x60a5b8) { MadeByFactory(ctx, 0x60a5b8, &cAlbum::Create, 0, {{0, cAlbum::kOriginalVTable}}); }

DIFF_TEST(Album_Lifetime, 0x608752)
{
    AlbumStands stands;
    RunStory(ctx, "constructed", [](StoryScene &s) {
        s.Dump("new");
        LogTables(s, {{0, cAlbum::kOriginalVTable}});
        Expect(s, Logged("id=0x66666666"), "a new album has no id");
        std::string counts;
        for (const int slot : {1, 1, 1, 2, 2}) counts += N(cc_test::CallSlot<uint32_t>(s.object, slot)) + " ";
        Log("counts " + counts);
        Expect(s, Logged("counts 1 2 3 2 1"), "it is counted");
    });
    RunStory(ctx, "filled", [](StoryScene &s) { s.Fill(); });
    DestroyedByEither<StoryScene, cAlbum>(ctx, 0x608b2f, &nTSUI_cAlbum_Destructor, AlbumSlot(0x608e09, 36),
                                          [](StoryScene &s) { s.Fill(); });
}

DIFF_TEST(Album_LastReleaseDeletes, 0x60bad8)
{
    AlbumStands stands;
    for (const uint32_t held : {2u, 1u, 0u}) {
        for (const int side : {0, 1}) {
            gLog.clear();
            StoryScene s(ctx, side, true);
            s.Fill();
            s.d->mRefCount = held;
            if (held == 2) {
                const uint32_t left = s.Call<uint32_t>(AlbumSlot(0x60bad8, 2));
                Log("released " + N(left) + " " + N(s.d->mRefCount));
            }
            Log("last " + N(s.Call<uint32_t>(AlbumSlot(0x60bad8, 2))));
            // The object's own block was allocated outside the counts.
            if (!Logged("last 0") || Logged("released 1 1") != (held == 2) || s.blocks != -1 || s.CountsText() != "model:0" ||
                ServiceBlocks() != 0)
                ctx.Fail("side %d, %u held: the last release leaves %s, %ld blocks, %ld of the service", side, held,
                         s.CountsText().c_str(), s.blocks + 1, ServiceBlocks());
            ++ctx.cases;
            gLog.clear();
        }
    }
}

DIFF_TEST(Album_QueryInterface, 0x60b168)
{
    AlbumStands stands;
    for (const uint32_t iid : {1u, uint32_t(cIAlbum::kIid), uint32_t(cIAlbumEntry::kIid), 0u})
        RunStory(ctx, "iid " + Hex(iid), [&](StoryScene &s) { AskInterface(s, AlbumSlot(0x60b168, 0), iid, {}, false); });
}

DIFF_TEST(Album_Setters, 0x60cbd3)
{
    AlbumStands stands;
    const struct {
        const char *what;
        uint32_t rva;
        int slot;
    } texts[] = {{"SetLinkName", 0x60cbd3, 13},         {"SetUploadDescription", 0x60cc55, 16},
                 {"SetNeighborhoodName", 0x60cbe6, 18}, {"SetLotName", 0x60cbde, 22},
                 {"SetFamilyName", 0x60cbb6, 24},       {"SetTitle", 0x60cc42, 28},
                 {"SetThumbnailFilename", 0x60cc1d, 32}};
    for (const auto &setter : texts) {
        RunStory(ctx, setter.what, [&](StoryScene &s) {
            for (const char *text : {"a longer text than a string has room for", "short", ""}) {
                s.CallVoid(setter.what, AlbumSlot(setter.rva, setter.slot), text);
                s.Dump("set");
            }
            Expect(s, Logged(":short"), "the text is kept");
        });
    }
    RunStory(ctx, "numbers", [](StoryScene &s) {
        s.CallVoid("SetId", AlbumSlot(0x458280, 3), 0x1234567u);
        s.CallVoid("SetLotId", AlbumSlot(0x3a6450, 20), 0x2345678u);
        s.CallVoid("SetFamilyId", AlbumSlot(0x1f9ac0, 26), 0x3456789u);
        s.hasStyle = true;
        for (const uint32_t style : {7u, uint32_t(cIAlbum::kStyleBlog), 0u}) {
            s.CallBool("SetStyle", AlbumSlot(0x60cbf9, 30), style);
            s.Dump("set");
        }
        for (const bool dirty : {true, false, true}) {
            s.CallVoid("SetDirty", AlbumSlot(0x60cbc6, 34), dirty);
            s.CallBool("IsDirty", AlbumSlot(0x60aa82, 35));
        }
        const struct {
            const char *what;
            uint32_t rva;
            int slot;
        } getters[] = {{"GetLinkName", 0x60aaa5, 14},         {"GetUploadDescription", 0x5b17f0, 17},
                       {"GetNeighborhoodName", 0x4e42d0, 19}, {"GetFamilyName", 0x60a5b4, 25},
                       {"GetThumbnailFilename", 0x60d707, 33}};
        for (const auto &getter : getters)
            Log(getter.what + (" " + Hex(s.Call<uint32_t>(AlbumSlot(getter.rva, getter.slot)) - U(s.object))));
        s.CallBool("slot 11", AlbumSlot(0x1474b0, 11), 1u, 2u);
        s.Dump("numbers");
        Expect(s, Logged("id=0x1234567 lot=0x2345678 family=0x3456789 dirty=1"), "the numbers are kept");
    });
}

DIFF_TEST(Album_Entries, 0x608f2e)
{
    AlbumStands stands;
    const auto get = [](StoryScene &s) {
        std::string text;
        for (const uint32_t index : {0u, 1u, 2u, 3u, 100u, 0xffffffffu})
            text += Tag(s.Call<void *>(AlbumSlot(0x60a599, 6), index)) + " ";
        Log("GetEntry " + text);
    };
    const Entry remove = AlbumSlot(0x60c35b, 9), clear = AlbumSlot(0x60c348, 10);
    RunStory(ctx, "added and removed", [&](StoryScene &s) {
        s.CallBool("RemoveEntry, none", remove, 0);
        s.Add(nullptr, -1);
        s.Dump("empty");
        const struct {
            const char *name;
            int32_t index;
        } added[] = {{"a", -1}, {"b", -1}, {"c", 0}, {"d", 1}, {"e", 4}, {"f", INT32_MIN}, {"g", 3}, {"h", 0}, {"i", 8}};
        for (const auto &one : added) {
            s.Add(&s.NewEntry(one.name), one.index);
            s.Dump(one.name);
            get(s);
        }
        s.Add(nullptr, 0);
        Expect(s, Logged("entries 9/9:h c d a g b e f i"), "the entries are where they were put");
        for (const int32_t index : {8, 0, 3, 0}) {
            s.CallBool("RemoveEntry", remove, index);
            s.Dump("removed");
            get(s);
        }
        Expect(s, Logged("entries 5/5:d a b e f"), "the entries that were removed are gone");
        for (int i = 0; i < 2; ++i) {
            s.CallBool("ClearEntries", clear);
            s.Dump("cleared");
            get(s);
        }
        s.CallBool("RemoveEntry, none", remove, 0);
        s.Add(&s.NewEntry("again"), 0);
        s.Dump("again");
    });
    RunStory(ctx, "removed to the last", [&](StoryScene &s) {
        for (const char *name : {"a", "b"}) s.Add(&s.NewEntry(name), -1);
        for (int i = 0; i < 3; ++i) s.CallBool("RemoveEntry", remove, 0);
        s.Dump("none");
    });
}

DIFF_TEST(Album_CreateEntry, 0x608e8b)
{
    AlbumStands stands;
    const Entry create = AlbumSlot(0x608e8b, 8);
    RunStory(ctx, "created", [&](StoryScene &s) {
        s.CallBool("CreateEntry, no class", create, -1);
        s.Dump("no class");
        std::vector<Thing *> made;
        for (const char *name : {"a", "b", "c", "d"}) made.push_back(&s.NewEntry(name));
        s.products[cIAlbumEntry::kClassId] = made;
        for (const int32_t index : {-1, 0, 1, -5}) {
            s.CallBool("CreateEntry", create, index);
            s.Dump("created");
        }
        Expect(s, Logged("com.GetClassObject(0x2c78b5c0,0x2c78b5ac)"), "the COM object makes the entry");
        Expect(s, Logged("entries 4/4:b c a d"), "the entries are where they were put");
    });
}

DIFF_TEST(Album_CollectPictureNames, 0x609778)
{
    AlbumStands stands;
    for (const uint32_t before : {0u, 1u, 3u}) {
        RunStory(ctx, N(before) + " names before", [&](StoryScene &s) {
            std::optional<cIAlbum::PictureNames> names;
            s.Counted([&] {
                names.emplace();
                for (uint32_t i = 0; i < before; ++i) names->push_back(cRZAutoRefCount<cRZString>(new cRZString("before")));
            });
            const Entry collect = AlbumSlot(0x609778, 12);
            s.CallBool("none", collect, &*names);
            EntryThing *const entries[] = {&s.NewEntry("both", "C:/a long directory/|11_01.jpg"), &s.NewEntry("neither"),
                                           &s.NewEntry("snapshot", "x|11_02.jpg"), &s.NewEntry("thumbnail", "y|11_03.jpg")};
            entries[2]->thumbnail.FromChar("");
            entries[3]->snapshot.FromChar("");
            for (EntryThing *entry : entries) s.Add(entry, -1);
            s.d->mEntries[1] = nullptr; // the original looks for one
            s.Add(entries[1], 1);
            s.CallBool("collected", collect, &*names);
            std::string text;
            for (const auto &name : *names) text += TextOf(name.Get()) + "(" + N(name->mRefCount) + ") ";
            Log(text);
            Expect(s, names->size() == before + 4, "every name there is comes");
            Expect(s, Logged("C:/a long directory/snapshot_11_01.jpg(1) C:/a long directory/thumbnail_11_01.jpg(1) "
                             "xsnapshot_11_02.jpg(1) ythumbnail_11_03.jpg(1)"),
                   "the snapshot is before the thumbnail");
            s.Counted([&] { names.reset(); });
        });
    }
}

// ---- nTSUI::cTSWinProcViewfinder ------------------------------------------------------------------------------------

Entry FinderSlot(uint32_t rva, int slot) { return SlotEntry(rva, 0, slot, Viewfinder::OwnVTable()); }
Entry FinderFaceSlot(uint32_t rva, int slot) { return SlotEntry(rva, 4, slot, Viewfinder::OwnFaceVTable()); }

const Entry kFinderConstructor{0x612cf0, 0, -1, &nTSUI_cTSWinProcViewfinder_Constructor};

struct FinderScene : AlbumScene<Viewfinder> {
    FinderScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kFinderConstructor, FinderSlot(0x612d12, 5))
    {
    }
    std::string Fields() override { return "count=" + N(d->mRefCount); }
    // As Scene's, whose dump takes the word at +4 for the count: here it is the face's vtable.
    void Finish()
    {
        Log("end: " + Fields() + " counts " + CountsText());
        names.erase(object);
        Call<void *>(destroy, 1u);
        ++blocks;
        object = nullptr;
        Log("destroyed: counts " + CountsText() + " blocks " + N(blocks) + "/" + N(ServiceBlocks()));
    }
};

DIFF_TEST(Viewfinder_Factory, 0x612dc1)
{
    MadeByFactory(ctx, 0x612dc1, &Viewfinder::Create, 4,
                  {{0, Viewfinder::kOriginalVTable}, {4, Viewfinder::kOriginalFaceVTable}});
}

DIFF_TEST(Viewfinder_Lifetime, 0x612cf0)
{
    AlbumStands stands;
    RunAlbum<FinderScene>(ctx, "constructed", [](FinderScene &s) {
        Log(s.Fields());
        LogTables(s, {{0, Viewfinder::kOriginalVTable}, {4, Viewfinder::kOriginalFaceVTable}});
        std::string counts;
        for (const int slot : {1, 1, 1, 2, 2}) counts += N(cc_test::CallSlot<uint32_t>(s.object, slot)) + " ";
        Log("counts " + counts + s.Fields());
        Expect(s, Logged("counts 1 2 3 2 1 count=1"), "it is counted");
    });
    DestroyedByEither<FinderScene, Viewfinder>(ctx, 0x612d04, &nTSUI_cTSWinProcViewfinder_Destructor,
                                               FinderSlot(0x612d12, 5), [](FinderScene &) {});
}

DIFF_TEST(Viewfinder_LastReleaseDeletes, 0x612e38)
{
    AlbumStands stands;
    for (const Entry &release : {FinderSlot(0x612e38, 2), FinderFaceSlot(0x612e4f, 2)}) {
        for (const int side : {0, 1}) {
            gLog.clear();
            FinderScene s(ctx, side, true);
            s.d->mRefCount = 2;
            const uint32_t left = s.Call<uint32_t>(release);
            Log("released " + N(left) + " " + s.Fields());
            Log("last " + N(s.Call<uint32_t>(release)));
            if (s.blocks != -1 || !Logged("released 1 count=1") || !Logged("last 0"))
                ctx.Fail("side %d, face +%d: the last release leaves %ld blocks", side, release.face, s.blocks + 1);
            ++ctx.cases;
            gLog.clear();
        }
    }
}

DIFF_TEST(Viewfinder_QueryInterface, 0x612df0)
{
    AlbumStands stands;
    for (const uint32_t iid :
         {1u, uint32_t(cIGZWinProc::kIid), uint32_t(nTSUI::cITSWinProcViewfinder::kIid), 0u, 0xdeadbeefu}) {
        RunAlbum<FinderScene>(ctx, "iid " + Hex(iid), [&](FinderScene &s) {
            AskInterface(s, FinderSlot(0x612df0, 0), iid, {4}, false);
            AskInterface(s, FinderFaceSlot(0x612e30, 0), iid, {}, false);
        });
    }
}

DIFF_TEST(Viewfinder_EscapeClosesTheCamera, 0x612d31)
{
    AlbumStands stands;
    for (const uint32_t id : {5u, 6u, 4u, 0u}) {
        for (const uint32_t key : {0x1bu, 0x1au, 0x1cu, 5u}) {
            RunAlbum<FinderScene>(ctx, "message " + N(id) + " of " + Hex(key), [&](FinderScene &s) {
                WindowMessage message = Message(id, key, 0x1b, 5);
                s.CallBool("DoWinProcMessage", FinderSlot(0x612d31, 3), s.window.get(), &message);
                Expect(s, Logged("messages.Post(0x6d1bb700)") == (id == 5 && key == 0x1b),
                       "Escape, and nothing else, puts the camera away");
                s.CallBool("HandlesMessage", FinderSlot(0x18a5a0, 4), s.window.get(), id, key, 0u, 0u);
            });
        }
    }
}

} // namespace
} // namespace clothing_test
