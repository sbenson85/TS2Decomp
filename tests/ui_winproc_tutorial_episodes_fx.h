#pragma once
// The world of the tutorial dialog and its catalog of episodes (tests/ui_winproc_tutorial_episodes.cpp): the family
// catalog's (tests/ui_winproc_family_catalog_fx.h) with episodes, the cells' windows and the dialog's controls in it.
#include "ui_winproc_family_catalog_fx.h"

#include "ui/cTSWinProcTutorialDialog.h"
#include "ui/cTSWinProcTutorialEpisodeCatalog.h"

namespace vacdlg {
inline const ClassFacts kEpisodeCatalog{
    0x17c, 0x7dacab, 0x7dad50, {{0, 0xe03388, 46}, {8, 0xe03444, 4}, {0xc, 0xe03458, 4}, {0x160, 0xe0346c, 10}}};
inline const ClassFacts kEpisodeThumbnail{0x28, 0x7dad06, 0x7dad84, {{0, 0xe034c4, 25}, {8, 0xe0352c, 10}}};
inline const ClassFacts kTutorialDialog{0x20, 0x7ca0c8, 0x7ca112, {{0, 0xe02198, 26}, {8, 0xe02204, 6}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcTutorialEpisodeCatalog>() { return kEpisodeCatalog; }
template <> inline const ClassFacts &FactsOf<cTSWinProcTutorialEpisodeThumbnail>() { return kEpisodeThumbnail; }
template <> inline const ClassFacts &FactsOf<cTSWinProcTutorialDialog>() { return kTutorialDialog; }
} // namespace vacdlg

namespace episodefx {

using namespace catfx;
using Episodes = cTSWinProcTutorialEpisodeCatalog;
using Cell = cTSWinProcTutorialEpisodeThumbnail;
using Tutorial = cTSWinProcTutorialDialog;

// ---- the base grid -----------------------------------------------------------------------------------------------------

inline bool gGridHandles = false;

inline Episodes *CatalogOf(cITSWinProcGrid *face) { return static_cast<Episodes *>(static_cast<cTSWinProcGrid *>(face)); }

inline std::string EpisodesOf(const Episodes &catalog)
{
    std::string line = "episodes";
    for (const auto &episode : catalog.mEpisodes) line += " " + NameOf(U(episode.Get()));
    return line + ", chosen " + N(I(catalog.mChosen));
}
inline void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    Log("grid.UpdateLayout for " + N(I(CallSlot<uint32_t>(CatalogOf(face), 25))) + ": " + EpisodesOf(*CatalogOf(face)));
}
inline bool __fastcall StandAttached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    std::string line = "grid attached to " + NameOf(U(window)) + (message ? " by " + X(message->id) : "") + ", flags " +
                       X(grid->mFlags) + ", layouts";
    for (int i = 0; i < 2; ++i)
        line += " " + N(I(grid->mRows[i])) + "/" + N(I(grid->mMaxCells[i])) + "/" + N(grid->mThumbMarginX[i]) + "/" +
                N(grid->mThumbMarginY[i]);
    Log(line);
    grid->mWindow = window;
    return gGridHandles;
}
inline bool __fastcall StandDetached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    Log("grid detached from " + NameOf(U(window)) + " by " + X(message->id) + ", " +
        EpisodesOf(*static_cast<Episodes *>(grid)));
    grid->mWindow = nullptr;
    return gGridHandles;
}
inline bool __fastcall StandCommand(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    Log("grid.OnCommand(" + NameOf(U(window)) + "," + X(static_cast<uint32_t>(message->param1)) + "," +
        X(static_cast<uint32_t>(message->param2)) + ")");
    return gGridHandles;
}
inline bool __cdecl StandScaleOrFail(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out, uint32_t mode)
{
    if (NameOf(U(source)) == "unscalable") return *out = nullptr, false;
    return StandScale(source, width, height, iid, out, mode & 0xff);
}

template <class M> void *Slot(M member, const void *table)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(table)));
}
struct EpisodeStands : CatStands {
    const void *const grid = cTSWinProcGrid::OwnVTable();
    shape::StandIn layoutOfGrid{0x747151, Slot(&cTSWinProcGrid::UpdateLayout, cTSWinProcGrid::OwnGridVTable()),
                                &StandUpdateLayout};
    shape::StandIn attached{0x74892f, Slot(&cTSWinProcGrid::OnGenMessage5, grid), &StandAttached};
    shape::StandIn detached{0x748c31, Slot(&cTSWinProcGrid::OnGenMessage6, grid), &StandDetached};
    shape::StandIn command{0x748b8a, Slot(&cTSWinProcGrid::OnCommand, grid), &StandCommand};
    shape::StandIn scaleOrFail{0x7444d5, &ui_image::ScaleBuffer, &StandScaleOrFail};
};

// ---- the worlds --------------------------------------------------------------------------------------------------------

struct EpisodeFake : Obj {
    uint32_t state, group, reward = 0;
    cRZString title, description;
    Buffer picture;
    Obj *pictureObj = &picture;

    EpisodeFake(const std::string &label, uint32_t itsGroup, uint32_t itsState)
        : Obj(label), state(itsState), group(itsGroup), title("title of " + label), description("about " + label),
          picture("picture of " + label, 64, 48)
    {
        Get<13>(state);
        On<14, 0>([this](const uint32_t *) { return U(&title); });
        On<15, 0>([this](const uint32_t *) { return U(&description); });
        GetObj<18>(pictureObj);
        Get<19>(reward);
        Get<21>(group);
    }
};

struct EpisodeWorld : CatWorld {
    Win owner{"owner", 0x54}, window{"window", 0x55};
    std::vector<EpisodeFake *> episodes;
    int cellsMade = 0;
    bool haveOwner = true, haveFrame = true, havePicture = true, haveMask = true, haveButton = true;

    explicit EpisodeWorld(difftest::Context &ctx) : CatWorld(ctx)
    {
        AddWindow(owner), AddWindow(window);
        window.On<100, 0>([this](const uint32_t *) { return haveOwner ? U(&owner) : 0u; });
        makePanel = [this] { return &AddCell(); };
        tutorials.On<4, 0>([this](const uint32_t *) { return static_cast<uint32_t>(episodes.size()); });
        tutorials.On<5, 1>([this](const uint32_t *a) { return U(episodes.at(a[0])); });
        AddEpisode(1, tutorial_ui::kEpisodeComplete);
        AddEpisode(2, tutorial_ui::kEpisodeComplete);
        AddEpisode(2, tutorial_ui::kEpisodeLocked);
        AddEpisode(2, 0);
        AddEpisode(1, 0);
        AddEpisode(2, 1);
        gLog.clear();
    }
    EpisodeFake &AddEpisode(uint32_t group, uint32_t state)
    {
        difftest::NotCounted quiet;
        EpisodeFake &episode = Make<EpisodeFake>("episode" + N(I(episodes.size())), group, state);
        watched.push_back(&episode.picture);
        episodes.push_back(&episode);
        return episode;
    }
    template <class T> T &AddControl(Win &parent, const char *what, uint32_t id)
    {
        T &control = Make<T>(parent.name + "." + what, id);
        AddWindow(control.window);
        parent.children.push_back(&control);
        return control;
    }
    // A cell's window: the controls are its children, and a group before them has others with the same ids, which only a
    // search through the children's children comes to first.
    Win &AddCell()
    {
        difftest::NotCounted quiet;
        Win &cell = Make<Win>("cell" + N(cellsMade), 0x90u + static_cast<uint32_t>(cellsMade));
        ++cellsMade;
        AddWindow(cell);
        cell.On<100, 0>([this](const uint32_t *) { return haveOwner ? U(&window) : 0u; });
        Win &group = Make<Win>(cell.name + ".group", 0xb0);
        AddWindow(group);
        cell.children.push_back(&group);
        for (Win *parent : {&group, &cell}) {
            if (haveFrame) {
                Bitmap &frame = AddControl<Bitmap>(*parent, "frame", Cell::kUnplayableFrame);
                if (haveMask) frame.image = &Make<Buffer>(frame.name + ".image", 9, 9);
            }
            if (havePicture) AddControl<Bitmap>(*parent, "picture", Cell::kPicture).window.width = 33;
            if (haveButton) AddControl<Button>(*parent, "button", Cell::kButton);
        }
        for (uint32_t id : {uint32_t{Cell::kPlayableFrame}, uint32_t{Cell::kCompleteMark}, uint32_t{Cell::kLockedMark}}) {
            Win &mark = Make<Win>(cell.name + ".mark" + X(id), id);
            AddWindow(mark);
            cell.children.push_back(&mark);
        }
        return cell;
    }
};
using EpisodeVariants = std::vector<Variant<EpisodeWorld>>;

struct DialogWorld : EpisodeWorld {
    Win list{"list", Tutorial::kCatalogId}, start{"start", Tutorial::kStartButtonId}, panel{"panel", 0x77};
    TextControl title{"title", Tutorial::kTitleId};
    TextEdit description{"description", Tutorial::kDescriptionId};
    Bitmap picture{"picture", Tutorial::kPictureId}, frame{"frame", Tutorial::kRewardFrameId},
        reward{"reward", Tutorial::kRewardPictureId};
    Button rewardButton{"rewardButton", Tutorial::kRewardButtonId};
    Buffer mask{"mask", 9, 9};
    Obj chair{"chair"}; // the object that every other episode gives
    enum { kNothing, kPicture, kPictureOnly, kAnswerOnly } rendered = kPicture;

    explicit DialogWorld(difftest::Context &ctx) : EpisodeWorld(ctx)
    {
        for (Win *part : {&list, &start, &panel, &title.window, &description.window, &picture.window, &frame.window,
                          &reward.window, &rewardButton.window}) {
            AddWindow(*part);
        }
        difftest::NotCounted quiet;
        // All of them are in a panel in the window.
        window.children = {&panel};
        panel.children = {&list, &start, &title, &description, &picture, &frame, &reward, &rewardButton};
        frame.image = &mask;
        picture.window.width = 310, picture.window.height = 211;
        reward.window.width = 77, reward.window.height = 66;
        list.On<100, 0>([this](const uint32_t *) { return U(&window); });
        for (const Obj *object : std::initializer_list<const Obj *>{&title, &description, &picture, &frame, &reward,
                                                                    &rewardButton, &mask, &chair, &definitions}) {
            watched.push_back(object);
        }
        for (size_t i = 0; i < episodes.size(); ++i) episodes[i]->reward = i % 2 ? 0x1234 : 0x99;
        records[0x1234] = &chair;
        chair.On<49, 1>([](const uint32_t *a) { return Neighbor::Hand(a[0], "a chair"); });
        thumbnails.On<30, 7>([this](const uint32_t *a) {
            Log("render(" + NameOf(a[0]) + "," + N(I(a[1])) + "," + N(I(a[2])) + ", cached " + N(a[5] & 0xff) + "," +
                N(I(a[6])) + ")");
            if (rendered == kNothing || rendered == kAnswerOnly) return Put(a[4], nullptr), rendered == kAnswerOnly;
            Make<Buffer>("render of " + NameOf(a[0]), a[1], a[2]).Query(a[3], a[4]);
            return rendered == kPicture;
        });
        gLog.clear();
    }
    void Drop(Obj &control)
    {
        difftest::NotCounted quiet;
        std::erase(panel.children, &control);
    }
};

// ---- what is compared -------------------------------------------------------------------------------------------------

inline void LogCell(const Cell &cell)
{
    Log(Names({cell.mWindow.Get(), cell.mPicture.Get(), cell.mMask.Get(), cell.mButton.Get(), cell.mEpisode.Get()}) + ", " +
        N(I(cell.mIndex)) + (cell.mSelected ? "*" : ""));
}
inline void LogCatalog(const Episodes &catalog)
{
    std::string line = EpisodesOf(catalog) + ", cells";
    for (const Episodes::GridCell &cell : catalog.mCells) {
        const auto *const thumbnail = static_cast<const Cell *>(cell.mWinProc.Get());
        line += thumbnail ? " " + N(I(thumbnail->mIndex)) + (thumbnail->mSelected ? "*" : "") + "/" +
                                NameOf(U(thumbnail->mEpisode.Get()))
                          : " none";
    }
    Log(line);
}

} // namespace episodefx
