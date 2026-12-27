#pragma once
// The world of the loading screen (tests/ui_winproc_game_load*.cpp): the neighbourhood chooser's
// (tests/ui_winproc_neighborhood_fx.h) with a tree of windows that keep their places, flags and captions, the controls
// the screen makes through the COM, a movie decoder that is also a window, the movie's file and the folders it is in.
//
// fakes: cIGZWin, cIGZWinText, cIGZWinBtn, cIGZWinFlatRect, cIGZWinBitmap, cIGZVideoDecoder, cIGZFile, cITSWinReiaPlayer,
// cIGZDrawContext
//
// Only calls with an effect are logged. The clock is the world's: Wait moves it on.
#include "ui_winproc_neighborhood_fx.h"

#include "fuzz_helpers.h"
#include "gz/cGZAny.h" // GZString
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "rz/cRZMessage2Standard.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSWinProcGameLoad.h"

#include <array>
#include <cstdint>
#include <list>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace vacdlg {
inline const ClassFacts kGameLoad{
    0xc8,
    0x5c014a,
    0x5c0240,
    {{0, cTSWinProcGameLoad::kOriginalVTable, 5},
     {4, cTSWinProcGameLoad::kOriginalWinProcVTable, 5},
     {8, cTSWinProcGameLoad::kOriginalMessageTargetVTable, 4}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcGameLoad>() { return kGameLoad; }
} // namespace vacdlg

namespace loadfx {

using namespace hoodfx;
using Loader = cTSWinProcGameLoad;
using State = Loader::State;

constexpr uint32_t kMovieClass = 0x8c466cf9, kFileClass = 0xeb0abb55, kTextClass = 0x592, kButtonClass = 0x22ecfc47,
                   kPlayerClass = 0x8da279cb, kBitmapClass = 0x82fe68c4, kFlatRectClass = 0xc2afa76e;
constexpr uint32_t kStringGroup = 0x7fa7dc7c;

inline std::string Float(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return X(bits);
}
inline std::string Rect(const int32_t *r) { return N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]); }

struct LoadWorld;
inline LoadWorld *gLoad = nullptr;

struct LoadWorld : HoodWorld {
    Obj context{"context"};
    Win desk{"desk", 1}, screen{"screen", 2}; // the main window, and the one with the procedure on it
    std::set<uint32_t> missingClasses;
    std::set<uint32_t> notGeneric; // window ids without a cIGZWinGen face

    // The movie.
    std::list<std::string> firstFolders{"first/a/", "first/b/"}, otherFolders{"other/a/", "other/b/"};
    std::set<std::string> files;
    bool fileOpens = true;
    bool moviePlaying = true;
    uint32_t movieWidth = 640, movieHeight = 480;
    Win *movieWindow = nullptr;

    // The animation.
    bool animationPlaying = false, animationThere = true;
    uint32_t animationWidth = 700, animationHeight = 500, frameCount = 160;

    bool hasLanguages = true;
    uint32_t languageId = 1;
    int madeCount = 0;

    explicit LoadWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        difftest::NotCounted quiet;
        gLoad = this;
        cells.Set(0x10f51ac, &winMgr);
        cells.Set(0x10f51b0, &controls);
        cells.Set(0x10f51c8, &languages);
        mainWindow = &desk;
        Equip(desk), Equip(screen);
        desk.width = 1024, desk.height = 768;
        screen.width = 1024, screen.height = 768;
        screen.parent = &desk;
        desk.children.push_back(&screen);

        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) {
                ++messages.refs;
                return Put(a[2], &messages), Bool(true);
            }
            if (a[0] != 0x441e5070 || a[1] != 0x54b7d5) return others(a);
            if (hasLanguages) ++languages.refs;
            Put(a[2], hasLanguages ? &languages : nullptr);
            return Bool(hasLanguages);
        });
        languages.Get<7>(languageId);
        controller_.On<23, 1>([](const uint32_t *a) { return Log("game.SetDeferLoadStep(" + N(a[0] & 0xff) + ")"), 0u; });
        controls.On<5, 1>([this](const uint32_t *a) {
            Log("controls.GetFont(" + X(a[0]) + ")");
            return missingFonts.count(a[0]) ? 0u : U(&FontOf(a[0]));
        });
        context.On<21, 1>([](const uint32_t *a) { return Log("context.SetColor(" + X(a[0]) + ")"), 0u; });
        context.On<36, 1>([](const uint32_t *a) {
            return Log("context.FillRect(" + Rect(reinterpret_cast<const int32_t *>(a[0])) + ")"), 0u;
        });
        com.On<3, 3>([this](const uint32_t *a) {
            Obj *const made = missingClasses.count(a[0]) ? nullptr : MakeOf(a[0]);
            Log("make " + X(a[0]) + (made ? "" : " failed"));
            if (!made) return Put(a[2], nullptr), Bool(false);
            return Bool(made->Query(a[1], a[2]));
        });
        for (uint32_t entry = 0; entry < 200; ++entry)
            Text_(kStringGroup, 900, static_cast<uint16_t>(entry), "tip " + std::string(entry * 7 % 23, 'x') + N(entry));
        Text_(kStringGroup, 0x9a, 6, "(c) 2009 the makers");
        for (Obj *object : {&languages, &context, &controls, &winMgr}) watched.push_back(object);
        gLog.clear();
    }
    ~LoadWorld() { gLoad = nullptr; }

    void MakePlain(Win &window)
    {
        difftest::NotCounted quiet;
        window.faces.erase(kIidWinGen);
    }
    void Wait(uint32_t milliseconds) { counter += milliseconds; }
    Obj &FontOf(uint32_t id)
    {
        difftest::NotCounted quiet;
        Obj *&font = fonts[id];
        if (!font) font = &Make<Obj>("font" + X(id));
        return *font;
    }
    std::map<uint32_t, Obj *> fonts;

    // What the screen asks of a window.
    void Equip(Win &window)
    {
        difftest::NotCounted quiet;
        Add(window);
        window.flags = 1;
        window.GetObj<6>(winMgrService);
        window.gen.On<6, 2>([&window](const uint32_t *a) {
            Log(window.name + ".SetGenFlag(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return Bool(true);
        });
        window.On<19, 1>([&window](const uint32_t *a) {
            Log(window.name + ".InsertChild(" + NameOf(a[0]) + ")");
            difftest::NotCounted quietly;
            auto *const child = reinterpret_cast<Win *>(a[0]);
            child->parent = &window;
            window.children.push_back(child);
            return Bool(true);
        });
        window.On<21, 1>([&window](const uint32_t *a) {
            Log(window.name + ".DestroyWindow(" + NameOf(a[0]) + ")");
            difftest::NotCounted quietly;
            const auto wasThere = std::erase(window.children, reinterpret_cast<Obj *>(a[0]));
            if (!wasThere) Log("  which is not its child");
            return Bool(wasThere != 0);
        });
        window.On<29, 0>([&window](const uint32_t *) { return Log(window.name + ".MoveToEnd"), Bool(true); });
        window.On<55, 1>([&window](const uint32_t *a) {
            const int32_t area[4] = {window.left, window.top, window.left + window.width, window.top + window.height};
            std::memcpy(reinterpret_cast<void *>(a[0]), area, sizeof area);
            return 0u;
        });
        auto &area = placeOf.emplace_back(std::make_unique<std::array<int32_t, 4>>());
        window.On<56, 0>([&window, area = area->data()](const uint32_t *) {
            area[0] = window.left, area[1] = window.top;
            area[2] = window.left + window.width, area[3] = window.top + window.height;
            return U(area);
        });
        auto &local = placeOf.emplace_back(std::make_unique<std::array<int32_t, 4>>());
        window.On<112, 0>([&window, area = local->data()](const uint32_t *) {
            area[0] = area[1] = 0, area[2] = window.width, area[3] = window.height;
            return U(area);
        });
        window.On<62, 2>([&window](const uint32_t *a) {
            window.width = static_cast<int32_t>(a[0]), window.height = static_cast<int32_t>(a[1]);
            return Log(window.name + ".SetSize(" + N(window.width) + "," + N(window.height) + ")"), 0u;
        });
        const auto place = [&window](const int32_t *to) {
            window.left = to[0], window.top = to[1], window.width = to[2] - to[0], window.height = to[3] - to[1];
            return Log(window.name + ".SetArea(" + Rect(to) + ")"), 0u;
        };
        window.On<63, 1>([place](const uint32_t *a) { return place(reinterpret_cast<const int32_t *>(a[0])); });
        window.On<64, 4>([place](const uint32_t *a) { return place(reinterpret_cast<const int32_t *>(a)); });
        window.On<85, 0>([&window](const uint32_t *) {
            window.flags &= ~1u;
            return Log(window.name + ".Hide"), 0u;
        });
        window.On<86, 0>([&window](const uint32_t *) { return Bool((window.flags & 1) != 0); });
        window.On<90, 1>([this, &window](const uint32_t *a) {
            Log(window.name + ".SetCaption(" + Text(a[0]) + ")");
            SetCaption(window, Text(a[0]));
            return Bool(true);
        });
        window.On<99, 1>([this, &window](const uint32_t *a) {
            return Log(window.name + ".SetUserData(" + (a[0] == U(&screen) ? "screen" : X(a[0])) + ")"), 0u;
        });
        window.On<104, 0>([&window](const uint32_t *) { return Log(window.name + ".SetNeedsRedraw"), 0u; });
        window.On<106, 0>([this](const uint32_t *) { return U(&context); });
        window.On<124, 1>([&window](const uint32_t *a) { return Log(window.name + ".SetTag(" + X(a[0]) + ")"), 0u; });
    }
    std::vector<std::unique_ptr<std::array<int32_t, 4>>> placeOf;

    std::string NextName(const char *kind) { return kind + N(++madeCount); }

    Obj *MakeOf(uint32_t classId)
    {
        difftest::NotCounted quiet;
        switch (classId) {
        case kMovieClass: return &MakeMovie();
        case kFileClass: return &MakeFile();
        case kTextClass: return &MakeText();
        case kButtonClass: return &MakeButton();
        case kBitmapClass: {
            auto &bitmap = Make<Bitmap>(NextName("bitmap"), 0x100 + madeCount);
            Equip(bitmap.window);
            return &bitmap;
        }
        case kFlatRectClass: {
            auto &bar = Make<Control>(NextName("bar"), 0x100 + madeCount, cIGZWinFlatRect::kIID);
            Equip(bar.window);
            bar.On<12, 1>([&bar](const uint32_t *a) { return Log(bar.name + ".SetStyle(" + X(a[0]) + ")"), Bool(true); });
            return &bar;
        }
        case kPlayerClass: return &MakePlayer();
        default: return nullptr;
        }
    }
    Control &MakeMovie()
    {
        auto &movie = Make<Control>(NextName("movie"), 0x100 + madeCount, nTSSG::cIGZVideoDecoder::kIid);
        Equip(movie.window);
        movieWindow = &movie.window;
        movie.On<5, 2>([&movie](const uint32_t *a) {
            return Log(movie.name + ".Open(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")"), Bool(true);
        });
        movie.On<7, 0>([&movie](const uint32_t *) { return Log(movie.name + ".Play"), Bool(true); });
        movie.On<8, 0>([&movie](const uint32_t *) { return Log(movie.name + ".Stop"), Bool(true); });
        movie.On<9, 0>([this](const uint32_t *) { return Bool(moviePlaying); });
        movie.On<12, 2>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &movieWidth, 4);
            std::memcpy(reinterpret_cast<void *>(a[1]), &movieHeight, 4);
            return Bool(true);
        });
        return movie;
    }
    Obj &MakeFile()
    {
        auto &file = Make<Obj>(NextName("file"));
        file.faces[cRZFile::kGZIID_cIGZFile] = &file;
        file.On<3, 3>([this, &file](const uint32_t *a) {
            Log(file.name + ".Open(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            return Bool(fileOpens);
        });
        file.On<5, 0>([&file](const uint32_t *) { return Log(file.name + ".Close"), Bool(true); });
        file.On<29, 1>([&file](const uint32_t *a) { return Log(file.name + ".SetPath(" + Quoted(a[0]) + ")"), 0u; });
        return file;
    }
    TextControl &MakeText()
    {
        auto &text = Make<TextControl>(NextName("text"), 0x100 + madeCount);
        Equip(text.window);
        text.On<5, 2>([this, &text](const uint32_t *a) {
            text.window.width = 9 * static_cast<int32_t>(captions[&text.window].mString.size());
            return Log(text.name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")"), Bool(true);
        });
        text.On<7, 2>([&text](const uint32_t *a) {
            return Log(text.name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), Bool(true);
        });
        text.On<9, 2>([&text](const uint32_t *a) {
            return Log(text.name + ".SetColor(" + X(a[0]) + "," + X(a[1]) + ")"), Bool(true);
        });
        text.On<10, 1>([&text](const uint32_t *a) { return Log(text.name + ".SetTextColor(" + X(a[0]) + ")"), Bool(true); });
        text.On<18, 1>([&text](const uint32_t *a) { return Log(text.name + ".SetFont(" + NameOf(a[0]) + ")"), Bool(true); });
        text.On<21, 1>([&text](const uint32_t *a) { return Log(text.name + ".SetAlignment(" + X(a[0]) + ")"), Bool(true); });
        return text;
    }
    Control &MakeButton()
    {
        auto &button = Make<Control>(NextName("button"), 0x100 + madeCount, kIidButton);
        Equip(button.window);
        button.On<5, 2>([&button](const uint32_t *a) {
            return Log(button.name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), Bool(true);
        });
        button.On<12, 3>([&button](const uint32_t *a) {
            return Log(button.name + ".SetImage(" + X(a[0]) + "," + NameOf(a[1]) + "," + (a[2] ? "part" : "null") + ")"),
                   Bool(true);
        });
        return button;
    }
    Control &MakePlayer()
    {
        auto &animation = Make<Control>(NextName("animation"), 0x100 + madeCount, cITSWinReiaPlayer::kIID);
        Equip(animation.window);
        animation.On<4, 1>([this, &animation](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log(animation.name + ".Play(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + ")");
            return Bool(animationThere);
        });
        animation.On<6, 1>([this](const uint32_t *a) {
            const uint32_t size[2] = {animationWidth, animationHeight};
            std::memcpy(reinterpret_cast<void *>(a[0]), size, sizeof size);
            return Bool(true);
        });
        animation.Get<7>(frameCount);
        animation.On<9, 1>([&animation](const uint32_t *a) {
            return Log(animation.name + ".PlayUntil(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
        });
        animation.On<11, 0>([this](const uint32_t *) { return Bool(animationPlaying); });
        return animation;
    }

    // A member the screen has already, inside its window.
    template <class I> Control &Give(cRZAutoRefCount<I> &member, uint32_t classId, Win *into = nullptr)
    {
        auto &made = static_cast<Control &>(*MakeOf(classId));
        member = made.As<I>();
        difftest::NotCounted quiet;
        Win &parent = into ? *into : screen;
        made.window.parent = &parent;
        parent.children.push_back(&made.window);
        return made;
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline bool __cdecl StandFolders(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    auto &folders = *static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(list);
    Log("folders " + X(id) + "," + N(a) + "," + N(b) + "," + N(mask) + " into " + N(static_cast<int32_t>(folders.size())));
    folders.clear();
    for (const std::string &folder : b == 0 ? gLoad->firstFolders : gLoad->otherFolders) folders.emplace_back(folder.c_str());
    return true;
}
inline bool __cdecl StandMovieExists(const cIGZString &path)
{
    Log("exists " + Quoted(U(&path)));
    return gLoad->files.count(path.ToChar()) != 0;
}
inline bool __cdecl StandLoadPicture(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImage(" + X(instance) + "," + X(group) + ")");
    const bool isBackground = instance == 0xccc9af80;
    return gWorld->Make<Buffer>("image" + X(instance), isBackground ? 800 : 412, isBackground ? 601 : 207)
               .Query(iid, U(out)) != 0;
}

struct LoadStands : HoodStands {
    shape::StandIn folders{0x1d0c60, &appinit::GetAppOptionList, &StandFolders};
    shape::StandIn movieExists{0x1c1242, &cRZFile::PathExists, &StandMovieExists};
    shape::StandIn picture{0x743877, &ui_image::LoadUIImageResource, &StandLoadPicture};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

inline std::string Watch(const cRZStopwatch &watch)
{
    return N(static_cast<int32_t>(watch.mStart)) + "+" + N(static_cast<int32_t>(watch.mAccumulated));
}

// Everything the screen holds.
inline void LogScreen(Loader &screen)
{
    Log("state " + N(static_cast<int32_t>(screen.mState)) + ", skips " + N(screen.mSkips) + ", loaded " + N(screen.mIsLoaded) +
        ", color " + X(screen.mBackgroundColor) + ", window " + NameOf(U(screen.mWindow)) + " " + N(screen.mWidth) + "x" +
        N(screen.mHeight) + ", steps " + N(static_cast<int32_t>(screen.mStepCount)) + ", tip " + N(screen.mTipIndex) + ", ticks " +
        N(static_cast<int32_t>(screen.mTickCount)) + ", scrolled " + N(screen.mScrollOffset) + ", watches " +
        Watch(screen.mScrollWatch) + " " + Watch(screen.mTipWatch) + " " + Watch(screen.mStateWatch) + ", ids " +
        N(static_cast<int32_t>(screen.mMessageIds.size())) + ", refs " + N(static_cast<int32_t>(screen.mRefCount)) + ", " +
        N(screen.mUnidentified10) + " " + X(screen.mUnidentified14) + (screen.mDeferredStep ? ", a step waits" : ""));
    Log(Names({screen.mScript.Get(), screen.mMovie.Get(), screen.mMovieFile.Get(), screen.mAnimation.Get(),
               screen.mUnidentified38.Get(), screen.mSkipButton.Get(), screen.mPicture.Get(), screen.mBackground.Get(),
               screen.mTipBar.Get(), screen.mLastTip.Get(), screen.mTip.Get(), screen.mCopyright.Get()}));
}

// The loading screen on one of the sides, on its window.
class Screen {
public:
    Screen(Subject<Loader> &itsSubject, LoadWorld &itsWorld) : subject(itsSubject), world(itsWorld)
    {
        subject->mWindow = world.screen.As<cIGZWin>();
        subject->mWidth = world.screen.width, subject->mHeight = world.screen.height;
        subject->mRefCount = 1;
        HoodWorld::listener = U(subject.get()) + 8;
    }
    Loader *operator->() { return subject.get(); }
    void Send(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
    {
        WindowMessage message = Message(id, param1, param2);
        const bool handled = subject.CallFace<bool>(4, 3, &world.screen, &message);
        Log("message " + X(id) + " " + N(handled));
        LogScreen(*subject.get());
    }
    void Tick() { Send(WindowMessage::kTick); }
    // A load step is due: `next` is the message that lets it go ahead.
    void Step(bool isLast, uint32_t next = 0x5e7, uint32_t type = Loader::kMsgDeferredStep)
    {
        cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard), message(new cRZMessage2Standard);
        step->SetType(next);
        message->SetType(type);
        message->SetData1(isLast ? 0x100u : 0u);
        message->SetIGZUnknown(step.Get());
        const bool handled = subject.CallFace<bool>(8, 3, static_cast<void *>(message.Get()));
        Log("step " + N(handled));
        LogScreen(*subject.get());
    }

    Subject<Loader> &subject;
    LoadWorld &world;
};

inline bool Holds(const std::string &part)
{
    for (const std::string &line : gLog)
        if (line.find(part) != std::string::npos) return true;
    return false;
}

// Runs `scenario(screen, world)` on both sides and compares what they did. The original must have done `expected`.
template <class Build, class Scenario>
void CompareScreens(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build,
                    Scenario scenario)
{
    CompareSides<Loader, LoadWorld>(ctx, what, expected, build, [&](Subject<Loader> &subject, LoadWorld &world) {
        Screen screen(subject, world);
        scenario(screen, world);
        LogScreen(*subject.get());
    });
}
inline void AsItIs(LoadWorld &) {}

} // namespace loadfx
