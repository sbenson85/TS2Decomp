#pragma once
// What the tests of nTSUICAS::cTSUICASComponent (tests/ui_ts_uicas_component.cpp and _items.cpp) build their scenarios from:
// a panel placed in the world of tests/ui_ts_uicas_component_fx.h, its state as log lines, and the panels inside it.
#include "ui_ts_uicas_component_fx.h"

#include <cstring>
#include <list>
#include <memory>
#include <string>
#include <utility>

namespace uipanelfx {

using PanelSubject = TestSubject<Component>;
constexpr uint32_t kFace = 0x168; // cITSUICASComponent

inline const Key kItem = MakeKey(0x11, 0x22, 0x33, 0x44);

inline std::string Names(const std::list<cRZString> &names)
{
    std::string text = "[";
    for (const cRZString &name : names) text += (text.size() > 1 ? " " : "") + std::string(name.ToChar());
    return text + "]";
}
inline void LogPanel(const Component &panel)
{
    difftest::NotCounted quiet;
    Log("panel: items " + Names(panel.mItemNames) + ", page " + Names(panel.mPageNames));
    Log(std::string("  CAS ") + (panel.mCASSystem ? "set" : "null") + ", editor " + (panel.mSimEditor ? "set" : "null") +
        ", catalog " + (panel.mCatalog ? "set" : "null") + ", held " + (panel.mHeldObject ? "set" : "null") + ", " +
        N(static_cast<int32_t>(panel.mPendingThumbnails.size())) + " pending, " +
        N(static_cast<int32_t>(panel.mImages.size())) + " images, " + N(static_cast<int32_t>(panel.mPanels.size())) +
        " panels, " + N(static_cast<int32_t>(panel.mContexts.size())) + " contexts, " +
        N(static_cast<int32_t>(panel.mThumbnailWindows.size())) + " scripts, " +
        N(static_cast<int32_t>(panel.mButtonHandlers.size())) + " handlers");
    Log("  changed " + N(panel.mItemsChanged) + ", from " + N(panel.mFirstItem) + ", step " + N(panel.mItemsPerStep) + ", of " +
        N(panel.mItemCount) + ", buttons " + X(panel.mNextButtonId) + " " + X(panel.mPreviousButtonId) + ", per update " +
        X(panel.mThumbnailsPerUpdate) + ", active " + N(panel.mIsActive) + ", flags " + X(panel.mPanelFlags) + ", tab " +
        X(panel.mTabs.mSelected) + ", listed " + X(panel.mListedPartFlags));
    for (const auto &text : panel.mTexts) Log("  text " + X(text.first) + " '" + text.second.ToChar() + "'");
    for (const auto &image : panel.mImages) Log("  image " + KeyText(image.first) + " " + NameOf(U(image.second.Get())));
}
inline void LogPending(const Pending &pending)
{
    Log("pending " + NameOf(U(pending.mContext.Get())) + "," + NameOf(U(pending.mWindow.Get())) + "," +
        NameOf(U(pending.mButton.Get())) + "," + NameOf(U(pending.mBitmap.Get())) + "," + NameOf(U(pending.mImage.Get())));
}

// The panel in its editor, with a catalog, and the window tree below it.
struct Setup {
    bool editor = true, catalog = true, active = true, visible = true;
};
inline void Place(PanelSubject &panel, PanelWorld &world, Setup setup = {})
{
    if (setup.editor) panel->mSimEditor = world.editor.As<cITSUISimEditor>();
    panel->mCASSystem = world.casSystem.As<nTSCASCore::cITSCASSystem>();
    if (setup.catalog) panel->mCatalog.Assign(world.catalog.As<cITSWinProcCollectionsCatalog>());
    panel->mIsActive = setup.active;
    panel->mFlags = setup.visible ? panel->mFlags | 1 : panel->mFlags & ~1u;
    panel->mID = 0x4242;
    panel.On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
}
inline void AddNames(std::list<cRZString> &names, int count)
{
    for (int i = 0; i < count; ++i) names.push_back(cRZString("i" + N(i)));
}
// A panel with something in each of its members.
inline void Fill(PanelSubject &panel, PanelWorld &world, ThumbnailContext &context)
{
    Place(panel, world);
    AddNames(panel->mItemNames, 2);
    AddNames(panel->mPageNames, 1);
    panel->mContexts[1].Assign(context.get());
    panel->mTexts[4].mString = "text";
    panel->mHeldObject.Assign(world.collection.As<cIGZUnknown>());
    panel->mPendingThumbnails.emplace_back(context.get(), nullptr, nullptr, nullptr, nullptr);
    panel->mThumbnailWindows[9];
    panel->mImages[kItem].Assign(world.collection.As<cIGZBuffer>());
}

// The list of items is left to the class that knows its items; what it finds then is logged.
inline void StandInItems(PanelSubject &panel)
{
    panel.On<0, 175, 0>([&panel](const uint32_t *) {
        Log("RefreshItems: changed " + N(panel->mItemsChanged) + ", from " + N(panel->mFirstItem) + ", " +
            N(static_cast<int32_t>(panel->mImages.size())) + " pictures");
        return 0u;
    });
}
inline void StandInButtons(PanelSubject &panel)
{
    panel.On<0, 176, 0>([](const uint32_t *) { return Log("UpdateButtons"), 0u; });
}
// The key of the item selected, asked of the class that knows the items; null for none.
inline void SelectItem(PanelSubject &panel, const Key *key)
{
    const bool has = key != nullptr;
    const Key selected = has ? *key : Key{};
    panel.On<0x168, 13, 1>([has, selected](const uint32_t *a) {
        if (has) std::memcpy(reinterpret_cast<void *>(a[0]), &selected, sizeof selected);
        return Al(has);
    });
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return message;
}

// Something of the test's own that lives in the scenario: not the code's allocations.
template <class T, class... A> std::unique_ptr<T> Quiet(A &&...a)
{
    difftest::NotCounted quiet;
    return std::make_unique<T>(std::forward<A>(a)...);
}
template <class T> void QuietReset(std::unique_ptr<T> &object)
{
    if (object->refs != 0) Log(object->name + " has " + N(object->refs) + " references");
    difftest::NotCounted quiet;
    object.reset();
}

// The panels inside the panel, two with a null between them. They are taken out again at the end of the scenario.
struct InnerPanels {
    struct Two {
        InnerPanel a{"panelA"}, b{"panelB"};
    };
    PanelSubject &subject;
    std::unique_ptr<Two> panels;
    explicit InnerPanels(PanelSubject &panel) : subject(panel), panels(Quiet<Two>())
    {
        for (nTSUICAS::cITSUICASComponent *inner : {panels->a.get(), static_cast<nTSUICAS::cITSUICASComponent *>(nullptr), panels->b.get()})
            panel->mPanels.emplace_back(inner);
    }
    ~InnerPanels()
    {
        Log("panels held: " + N(panels->a.refs) + N(panels->b.refs));
        subject->mPanels.clear();
        Log("then: " + N(panels->a.refs) + N(panels->b.refs));
        difftest::NotCounted quiet;
        panels.reset();
    }
};

} // namespace uipanelfx
