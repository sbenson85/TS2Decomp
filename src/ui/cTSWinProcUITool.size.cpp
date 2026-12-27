// cTSWinProcUITool (src/ui/cTSWinProcUITool.h): the developers' UI browser. Built /O1 as the game's.
#include "ui/cTSWinProcUITool.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZDrawContextEngine.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "ui/NeighborhoodDialogParts.h" // WindowManagerRef
#include "ui/cGZWinGen.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cGZWinTreeView.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinScrollbar.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUIScriptServiceRefs.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <list>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUITool_vftable=??_7cTSWinProcUITool@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUITool_face_vftable=??_7cTSWinProcUITool@@6BcITSWinProcUITool@@@")

using Window = ifaces::cIGZWin;
using nhood_ui::WindowManagerRef;

namespace {

// The controls of the tool's script.
constexpr uint32_t kTree = 1;
constexpr uint32_t kFirstFlagCheckBox = 0xa1; // kFlagCount of them, in the order of kFlags
constexpr uint32_t kRefreshButton = 0xc1;
constexpr uint32_t kManagerCheckBox1 = 0xc2; // three switches of the window manager that do nothing in this build
constexpr uint32_t kManagerCheckBox2 = 0xc3;
constexpr uint32_t kManagerCheckBox3 = 0xc4;
constexpr uint32_t kDetailsText = 0xc5;
constexpr uint32_t kMoveLeftButton = 0xc6;
constexpr uint32_t kMoveDownButton = 0xc7;
constexpr uint32_t kMoveUpButton = 0xc8;
constexpr uint32_t kMoveRightButton = 0xc9;
constexpr uint32_t kMoveBackButton = 0xca; // to where it was when it was selected
constexpr uint32_t kLeftEdit = 0xcb;
constexpr uint32_t kTopEdit = 0xcc;
constexpr uint32_t kWidthEdit = 0xcd;
constexpr uint32_t kHeightEdit = 0xce;
constexpr uint32_t kTrackMouseCheckBox = 0xcf;
constexpr uint32_t kTowardStartButton = 0xd0; // among its siblings
constexpr uint32_t kTowardEndButton = 0xd1;
constexpr uint32_t kBookmarkButton = 0xd2;
constexpr uint32_t kHelpButton = 0xd3;
constexpr uint32_t kScreenLeftEdit = 0xdb;
constexpr uint32_t kScreenTopEdit = 0xdc;
constexpr uint32_t kSearchEdit = 0xe1;
constexpr uint32_t kSearchOptionCheckBox = 0xe2; // hidden
constexpr uint32_t kFindNextButton = 0xe3;
constexpr uint32_t kSearchResultText = 0xe4;
constexpr uint32_t kBookmarkList = 0x4e9cd44f;

constexpr uint32_t kFrameWindow = 0xc9e9580; // our red frame's id
// The windows of the outfit browser: AddWindowNode (0x675676) leaves them out of the tree, as it does the frame.
constexpr uint32_t kUnlistedWindow = 0x4baffc15;

constexpr uint32_t kButtonClicked = 0x287259f6; // cGZWinBtn's command
constexpr uint32_t kEnterKey = 0xd;
constexpr uint32_t kAltKey = 4;
constexpr uint32_t kModalFlag = 0x1000; // a window has it while it runs modal
constexpr uint32_t kInputEventEndModal = 0xf;

// What the flag check boxes show, in the order of their ids.
constexpr uint32_t kFlags[cTSWinProcUITool::kFlagCount] = {
    cGZWin::kFlagVisible,       cGZWin::kFlagOwnBuffer,    cGZWin::kFlagTransparent, cGZWin::kFlagClearBuffer,
    cGZWin::kFlagHitOpaqueOnly, cGZWin::kFlagIgnoresMouse, cGZWin::kFlagBlended,     cGZWin::kFlagBufferAlpha,
    cGZWin::kFlagCutOut,        cGZWin::kFlagFades,        cGZWin::kFlagDrawsItself, cGZWin::kFlagBufferDrawn,
    cGZWin::kFlagEnabled,
};

struct InterfaceName {
    uint32_t iid;
    const char *name;
};

// A window is called after the first of these it answers to.
constexpr InterfaceName kWindowTypes[] = {
    {cIGZWinFlatRect::kIID, "FlatRectangle"},
    {0x212cdc1f, "StaticText"},
    {cIGZWinTextEdit::kIID, "TextEdit"},
    {cIGZWinListBox::kIID, "ListBox"},
    {0x412ce496, "ComboBox"},
    {cIGZWinBtn::kIID, "Button"},
    {cIGZWinBitmap::kIID, "Bitmap"},
    {cIGZWinScrollbar::kIID, "Scrollbar"},
    {cIGZWinSlider::kIID, "Slider"},
    {0x21335c59, "LineInput"},
    {0xa1336cc0, "OptionGroup"},
    {0x612ce0c3, "Spinner"},
    {0xe303e5ae, "Outline"},
    {0x032f0b3c, "TextTicker"},
    {cIGZWinGen::kIID, "WinGen"},
    {0x3aa52e64, "FileBrowser"},
    {cIGZWinTreeView::kIID, "TreeView"},
    {0xa13351b8, "Folders"},
    {0xdaa6b9be, "Grid"},
    {0x678d1e84, "Custom"},
    {cIGZWin::kIid, "Window"},
};

constexpr InterfaceName kWinProcTypes[] = {
    {0x17d98e40, "kGZIID_cITSWinProcBuildPanel"},
    {0x37d98e44, "kGZIID_cITSWinProcBuyPanel"},
    {0x27e17d0a, "kGZIID_cITSWinProcPanelJob"},
    {0x1155d4c8, "kGZIID_cITSWinProcPanelPetCareer"},
    {0x67e17d05, "kGZIID_cITSWinProcPanelPersonality"},
    {0x2c4484bf, "kGZIID_cITSWinProcPanelInterests"},
    {0x77d98e47, "kGZIID_cITSWinProcLivePanel"},
    {0x915335b8, "kGZIID_cITSWinProcLivePetPanel"},
    {0x37e17d16, "kGZIID_cITSWinProcPanelMotives"},
    {0xcb98319f, "kGZIID_cITSWinProcMotiveBar"},
    {0x27d98e37, "kGZIID_cITSWinProcOptionsPanel"},
    {0x47e17d0f, "kGZIID_cITSWinProcPanelRelationships"},
    {0x6ba17dc8, "kGZIID_cITSWinProcRelationshipThumbnail"},
    {0x0b93f5cb, "kGZIID_cITSWinProcSimChooser"},
    {0x6b943be0, "kGZCLSID_cTSWinProcSimChooserThumbnail"},
    {0x17d5d3d7, "kGZIID_cITSWinProcUCP"},
    {0x0ba6a8a5, "kGZIID_cITSWinProcModalSelectionDialog"},
    {0xbb6729da, "kGZIID_cITSWinProcSceneGraph"},
    {0xb5342276, "kGZIID_cITSWinProcPanelSatisfaction"},
};

// DEVIATION(prose): <0x6786ac> the original's help says the same in its own words.
constexpr char kHelpText[] = "With a window selected, these keys switch its flags:\n"
                             "P: a buffer of its own\n"
                             "B: blending\n"
                             "V: visible\n"
                             "E: enabled\n"
                             "Alt+B adds the window to the bookmarks.\n"
                             "Alt+T switches \"Track Mouse\".\n"
                             "\n"
                             "The keys need the keyboard focus: click the browser's title bar to give it back.";

Window *AsWindow(void *window) { return As<Window>(window); }

cIGZString *CaptionOf(Window *window) { return static_cast<cIGZString *>(window->GetCaption()); }

// The interface `T` of the control `id` in the tool's window.
template <class T> cRZAutoRefCount<T> Child(Window *window, uint32_t id)
{
    cRZAutoRefCount<T> child;
    window->GetChildInterfaceRecursive(id, T::kIID, child.AsPPVoid());
    return child;
}

void SetChecked(Window *window, uint32_t id, bool checked)
{
    if (const auto button = Child<cIGZWinBtn>(window, id)) button->SetStyle(cIGZWinBtn::kStyleOn, checked);
}

void SetChildEnabled(Window *window, uint32_t id, bool enabled)
{
    if (Window *const child = AsWindow(window->GetChildWindowFromIDRecursive(id)))
        child->SetFlag(cGZWin::kFlagEnabled, enabled);
}

// Makes the window follow its parent's edges in the ways `flags` says.
void Anchor(Window *window, std::initializer_list<uint32_t> flags)
{
    for (const uint32_t flag : flags) window->SetFlag(flag, true);
    window->UpdateAnchors();
}

// Whether `window` still exists, by the window manager of `asked`.
bool IsRegistered(Window *asked, Window *window)
{
    return As<ifaces::cIGZWinMgr>(asked->GetWinMgr())->IsWindowRegistered(window);
}

uint32_t Kilobytes(uint32_t bytes) { return (bytes + 1023) / 1024; }

using Images = std::vector<cRZAutoRefCount<cIGZBuffer>>;

// The controls hand their images out as cIGZLegacyImage, another view of cIGZBuffer.
void AddImage(Images &images, cIGZLegacyImage *image)
{
    if (image != nullptr) images.emplace_back(static_cast<cIGZBuffer *>(static_cast<cIGZUnknown *>(image)));
}

// The images a window draws, by what kind of control it is.
void CollectImages(Window *window, Images &images)
{
    cIGZLegacyImage *image = nullptr;
    int32_t rect[4];

    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (window->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid())) {
        cRZAutoRefCount<cIGZBuffer> buffer;
        if (bitmap->GetImage(cIGZBuffer::kIid, buffer.AsPPVoid())) images.push_back(buffer);
        return;
    }
    cRZAutoRefCount<cIGZWinBtn> button;
    if (window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
        if (button->GetImage(&image)) AddImage(images, image);
        return;
    }
    cRZAutoRefCount<cIGZWinGen> gen;
    if (window->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid())) {
        int32_t type;
        if (gen->GetBackImageInfo(&type, &image)) AddImage(images, image);
        return;
    }
    cRZAutoRefCount<cIGZWinScrollbar> scrollbar;
    if (window->QueryInterface(cIGZWinScrollbar::kIID, scrollbar.AsPPVoid())) {
        int32_t flag;
        if (scrollbar->GetImage(rect, &image, &flag)) AddImage(images, image);
        return;
    }
    cRZAutoRefCount<cIGZWinScrollbar2> scrollbar2;
    if (window->QueryInterface(cIGZWinScrollbar2::kIID, scrollbar2.AsPPVoid())) {
        AddImage(images, scrollbar2->GetArrowsImage());
        AddImage(images, scrollbar2->GetContainerImage());
        AddImage(images, scrollbar2->GetThumbImage());
        return;
    }
    cRZAutoRefCount<cIGZWinTextEdit> text;
    if (window->QueryInterface(cIGZWinTextEdit::kIID, text.AsPPVoid())) {
        bool nineSlice;
        text->GetBackgroundImage(&image, &nineSlice);
        AddImage(images, image);
        image = nullptr;
        text->GetVScrollImage(&image, rect);
        AddImage(images, image);
        image = nullptr;
        text->GetHScrollImage(&image, rect);
        AddImage(images, image);
        return;
    }
    cRZAutoRefCount<cIGZWinSlider> slider;
    if (window->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid())) {
        slider->GetImage(&image, rect);
        AddImage(images, image);
    }
}

// The draw system, held.
class DrawSystemRef {
public:
    DrawSystemRef() { AcquireDrawSystem(&mHolder); }
    ~DrawSystemRef() noexcept(false) { mHolder.ReleaseObject(); }
    DrawSystemRef(const DrawSystemRef &) = delete;
    DrawSystemRef &operator=(const DrawSystemRef &) = delete;
    cIGZDrawSystem *operator->() const { return static_cast<cIGZDrawSystem *>(mHolder.mObject); }

private:
    ScopedRef mHolder{};
};

} // namespace

// ---- The search -----------------------------------------------------------------------------------------------------

cTSWinProcUITool::cSearchFilter::cSearchFilter() {}

bool cTSWinProcUITool::cSearchFilter::Matches(Window *window)
{
    if (window == nullptr || window->GetID() != mID) return false;
    ++mCount;
    return mIndex < 0 || mCount == mIndex + 1;
}

void cTSWinProcUITool::cSearchFilter::SetSearch(uint32_t id, bool)
{
    // ORIGINAL-BUG: the option is not kept (0x677f6b), so with its check box on every search looks like a new one to
    // FindNext, which then finds the first window again and again. The box is hidden.
    if (id == mID) return;
    mID = id;
    Restart();
}

uint32_t cTSWinProcUITool::cSearchFilter::GetSearch(bool *option) const
{
    if (option != nullptr) *option = mOption;
    return mID;
}

void cTSWinProcUITool::cSearchFilter::SetIndex(int32_t index)
{
    mIndex = index;
    Restart();
}

void cTSWinProcUITool::cSearchFilter::Restart() { mCount = 0; }

bool cTSWinProcUITool::ReadSearch(uint32_t *id, bool *option)
{
    if (mWindow == nullptr || !mSearchText || mSearchText->GetTextLength() == 0) return false;
    *id = StringKeyParser::ParseNumber(mSearchText->GetInitialValue());
    const auto checkBox = Child<cIGZWinBtn>(mWindow, kSearchOptionCheckBox);
    *option = checkBox && checkBox->IsChecked();
    return true;
}

void cTSWinProcUITool::FindNext()
{
    uint32_t id = 0;
    bool option = false;
    if (!ReadSearch(&id, &option)) {
        const cRZString none;
        ui_text::SetChildCaption(mWindow, kSearchResultText, &none);
        return;
    }
    const WindowManagerRef manager;
    if (!manager) return;
    Window *const main = manager.GetMainWindow();
    if (main == nullptr) return;

    bool oldOption = false;
    if (mSearch.GetSearch(&oldOption) != id || oldOption != option) {
        mSearch.SetSearch(id, option);
        mSearch.SetIndex(-1);
        mMatchCount = main->CountMatchingInTree(&mSearch);
    }
    if (mMatchCount == 0) {
        const cRZString text("No windows found");
        ui_text::SetChildCaption(mWindow, kSearchResultText, &text);
        return;
    }
    int32_t next = mSearch.mIndex + 1;
    if (static_cast<uint32_t>(next) == mMatchCount) next = 0;
    if (next == mSearch.mIndex) return; // the only one
    mSearch.SetIndex(next);
    Window *const found = AsWindow(main->FindInTree(&mSearch));
    ShowNode(found);
    SelectWindow(found);
    cRZString text;
    text.Sprintf("%d of %d", next + 1, mMatchCount);
    ui_text::SetChildCaption(mWindow, kSearchResultText, &text);
}

// ---- Construction ---------------------------------------------------------------------------------------------------

cTSWinProcUITool::cTSWinProcUITool() {}

cTSWinProcUITool::~cTSWinProcUITool() noexcept {}

cITSWinProcUITool *__cdecl cTSWinProcUITool::Create() { return new cTSWinProcUITool; }

bool cTSWinProcUITool::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != cITSWinProcUITool::kIid) return cRZWinProc4::QueryInterface(riid, out);
    *out = static_cast<cITSWinProcUITool *>(this);
    AddRef();
    return true;
}

// ---- Names ----------------------------------------------------------------------------------------------------------

cRZString cTSWinProcUITool::WindowTypeName(Window *window)
{
    if (window == nullptr) return cRZString();
    cRZAutoRefCount<cIGZUnknown> face;
    for (const InterfaceName &type : kWindowTypes)
        if (window->QueryInterface(type.iid, face.AsPPVoid())) return cRZString(type.name);
    return cRZString();
}

cRZString cTSWinProcUITool::WinProcName(cIGZWinProc *procedure)
{
    if (procedure == nullptr) return cRZString();
    cRZAutoRefCount<cIGZUnknown> face;
    for (const InterfaceName &type : kWinProcTypes)
        if (procedure->QueryInterface(type.iid, face.AsPPVoid())) return cRZString(type.name);
    return cRZString("Unknown");
}

// ---- The tree -------------------------------------------------------------------------------------------------------

void cTSWinProcUITool::SetNodeVisible(bool visible, uint32_t node)
{
    if (!mTree) return;
    const uint32_t shown = mTree->GetDefaultColor(0);
    const uint32_t background = mTree->GetDefaultColor(1);
    // Half way between the two: each byte's average, rounded up.
    const uint32_t hidden = (background | shown) - (((background ^ shown) >> 1) & 0x7f7f7f7f);
    cGZWinTreeViewNodeInfo info;
    mTree->GetNodeInfo(node, &info);
    info.mColorNormalFg = visible ? shown : hidden;
    mTree->SetNodeInfo(node, &info);
}

uint32_t cTSWinProcUITool::FindNode(Window *window, uint32_t node)
{
    if (!mTree) return kNoNode;
    cGZWinTreeViewNodeInfo info;
    mTree->GetNodeInfo(node, &info);
    if (reinterpret_cast<Window *>(info.mData) == window) return node;
    for (const uint32_t child : info.mChildIds) {
        const uint32_t found = FindNode(window, child);
        if (found != kNoNode) return found;
    }
    return kNoNode;
}

void cTSWinProcUITool::ShowNode(Window *window)
{
    if (!mTree || window == nullptr) return;
    const uint32_t node = FindNode(window, 0);
    if (node == kNoNode) return;
    mTree->EnsureNodeVisible(node);
    mTree->SetNodeSelected(node, true);
}

bool __cdecl cTSWinProcUITool::AddChildNode(cIGZWin *, uint32_t, void *child, void *tool)
{
    if (child != nullptr && tool != nullptr) static_cast<cTSWinProcUITool *>(tool)->AddWindowNode(AsWindow(child));
    return true;
}

void cTSWinProcUITool::AddWindowNode(Window *window)
{
    if (window == nullptr || window->GetID() == kUnlistedWindow || window->GetID() == kFrameWindow) return;
    const uint32_t parent = mParentNodes.empty() ? 0 : mParentNodes.back();

    cRZString text;
    text.Append(WindowTypeName(window));
    cRZString id;
    id.Sprintf("_0x%08x", window->GetID());
    text.Append(id);

    cRZAutoRefCount<cIGZWinGen> gen;
    if (window->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid()) && gen->GetWinProc() != nullptr) {
        text += "_ProcIID: ";
        text.Append(WinProcName(gen->GetWinProc()));
    }
    cRZAutoRefCount<cIGZWinBtn> button;
    if (window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
        cRZString label(*CaptionOf(window));
        if (label.IsEmpty()) button->GetTooltip(&label);
        if (!label.IsEmpty()) {
            text += " \"";
            text.Append(label);
            text += "\"";
        }
    }

    constexpr int32_t kLastChild = -3;
    const uint32_t node = mTree->AddNode(parent, kLastChild, &text, reinterpret_cast<uint32_t>(window));
    if (node == kNoNode) return;
    SetNodeVisible(window->IsVisible(), node);
    if (window->GetChildCount() == 0) return;
    mParentNodes.push_back(node);
    As<cIGZWin>(window)->VisitChildren(cIGZWin::kIid, &AddChildNode, this);
    mParentNodes.pop_back();
}

void cTSWinProcUITool::BookmarkWindow(Window *window)
{
    if (window == nullptr || !mBookmarks) return;
    cRZString text(WindowTypeName(window));
    cRZString id;
    id.Sprintf("_0x%08x", window->GetID());
    text.Append(id);
    if (CaptionOf(window)->Strlen() != 0) {
        cRZString caption;
        caption.Sprintf("_(%s)", CaptionOf(window)->ToChar());
        text.Append(caption);
    }
    constexpr int32_t kAtEnd = -2;
    mBookmarks->AddElement(&text, kAtEnd, reinterpret_cast<uint32_t>(window));
}

// ---- The selected window --------------------------------------------------------------------------------------------

void cTSWinProcUITool::SelectWindow(Window *window)
{
    mSelected = window;
    if (window != nullptr) {
        mOriginalLeft = window->GetLeft();
        mOriginalTop = window->GetTop();
    }
    ShowDetails();
}

bool __cdecl cTSWinProcUITool::CollectWindow(cIGZWin *, uint32_t, void *child, void *windows)
{
    if (child == nullptr) return true;
    As<cIGZWin>(child)->VisitChildren(cIGZWin::kIid, &CollectWindow, windows);
    static_cast<std::list<Window *> *>(windows)->push_front(AsWindow(child));
    return true;
}

bool cTSWinProcUITool::AddMemoryUsage(Window *window, uint32_t *bufferBytes, uint32_t *videoBytes, uint32_t *imageBytes,
                                      bool wholeTree)
{
    if (window == nullptr) return false;
    Window *const main = AsWindow(mWindow->GetMainWindow());
    std::list<Window *> windows;
    if (wholeTree) As<cIGZWin>(window)->VisitChildren(cIGZWin::kIid, &CollectWindow, &windows);
    else windows.push_front(window);

    for (Window *const each : windows) {
        if (each == mWindow || As<cIGZWin>(each)->IsDescendantOf(mWindow)) continue;

        // Up to the main window while everything on the way is visible, counting the buffers between the window and the
        // screen; above a window that draws itself there are none.
        uint32_t buffers = 0;
        bool drawsItself = false;
        Window *above = each;
        while (above != nullptr) {
            if ((!wholeTree || above == window) && above == main) break;
            if (!drawsItself) {
                if (above->IsFlagSet(cGZWin::kFlagOwnBuffer)) ++buffers;
                drawsItself = above->IsFlagSet(cGZWin::kFlagDrawsItself);
            }
            if (!above->IsVisible()) break;
            above = AsWindow(above->GetParent());
        }
        if (above == (wholeTree ? window : main) && each->IsFlagSet(cGZWin::kFlagOwnBuffer)) {
            const int32_t *const area = each->GetAreaPtr();
            const uint32_t bytes = static_cast<uint32_t>((area[2] - area[0]) * (area[3] - area[1])) * 4;
            if (buffers == 1) *videoBytes += bytes;
            *bufferBytes += bytes;
        }

        Images images;
        CollectImages(each, images);
        for (const auto &image : images)
            if (image) *imageBytes += image->GetMemoryUsage();
    }
    return true;
}

void cTSWinProcUITool::ShowNumber(uint32_t editId)
{
    const auto edit = Child<cIGZWinTextEdit>(mWindow, editId);
    if (!edit) return;
    edit->SetFlagBits(cGZWinTextEdit::kStyleNotifyReturn);
    edit->SetFlagBits(cGZWinTextEdit::kStyleNotifyFocusLost);
    edit->ClearFlagBits(cGZWinTextEdit::kStyleNotifyChange);
    cRZString text;
    if (mSelected != nullptr) {
        switch (editId) {
        case kLeftEdit: text.Sprintf("%d", mSelected->GetLeft()); break;
        case kTopEdit: text.Sprintf("%d", mSelected->GetTop()); break;
        case kWidthEdit: text.Sprintf("%d", mSelected->GetWidth()); break;
        case kHeightEdit: text.Sprintf("%d", mSelected->GetHeight()); break;
        case kScreenLeftEdit: text.Sprintf("%d", mSelected->GetScreenAreaPtr()[0]); break;
        case kScreenTopEdit: text.Sprintf("%d", mSelected->GetScreenAreaPtr()[1]); break;
        }
        edit->SetFlagBits(cGZWinTextEdit::kStyleEditable);
    } else {
        edit->ClearFlagBits(cGZWinTextEdit::kStyleEditable);
    }
    edit->SetText(&text, false);
}

void cTSWinProcUITool::ShowDetails()
{
    if (mWindow == nullptr) return;
    if (mDetails) {
        cRZString text;
        mDetails->SetText(&text, false);
        const WindowManagerRef manager;
        if (manager && mSelected != nullptr) {
            if (manager->IsWindowRegistered(mSelected)) {
                SetNodeVisible(mSelected->IsVisible(), mTree->GetFirstSelectedNode());
                DescribeSelected(text);
            } else {
                text = "The window is invalid and probably no longer exists.";
                mSelected = nullptr;
            }
        }
        mDetails->SetText(&text, false);
    }

    for (uint32_t i = 0; i < kFlagCount; ++i) {
        const auto checkBox = Child<cIGZWinBtn>(mWindow, kFirstFlagCheckBox + i);
        if (!checkBox) continue;
        if (mSelected != nullptr) checkBox->SetStyle(cIGZWinBtn::kStyleOn, mSelected->IsFlagSet(mFlagMasks[i]));
        else checkBox->SetOff();
        AsWindow(checkBox->GetWindow())->SetFlag(cGZWin::kFlagEnabled, mSelected != nullptr);
    }
    for (const uint32_t edit : {kLeftEdit, kTopEdit, kScreenLeftEdit, kScreenTopEdit, kWidthEdit, kHeightEdit})
        ShowNumber(edit);
    for (const uint32_t button : {kMoveLeftButton, kMoveRightButton, kMoveUpButton, kMoveDownButton, kMoveBackButton})
        SetChildEnabled(mWindow, button, mSelected != nullptr);
    SetChildEnabled(mWindow, kFindNextButton, mSearchText && mSearchText->GetTextLength() != 0);

    if (!mFrame) return;
    if (mSelected != nullptr) FrameSelected();
    else AsWindow(mFrame->GetWindow())->Hide();
}

void cTSWinProcUITool::DescribeSelected(cRZString &text)
{
    text.Append(WindowTypeName(mSelected));
    text += "\n";
    cRZAutoRefCount<cIGZWinGen> gen;
    if (mSelected->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid()) && gen->GetWinProc() != nullptr) {
        text.Append(WinProcName(gen->GetWinProc()));
        text += "\n";
    }
    cRZString line;
    uint32_t bufferBytes = 0, videoBytes = 0, imageBytes = 0;
    if (AddMemoryUsage(mSelected, &bufferBytes, &videoBytes, &imageBytes, false)) {
        line.Sprintf("Memory Usage: PB: %uK SRAM, %uK VRAM.  B: %uK SRAM\n", Kilobytes(bufferBytes), Kilobytes(videoBytes),
                     Kilobytes(imageBytes));
        text.Append(line);
    }
    text += "Caption: ";
    text += CaptionOf(mSelected)->ToChar();
    text += "\n";
    line.Sprintf("Position: %d x %d\n", mSelected->GetLeft(), mSelected->GetTop());
    text.Append(line);
    line.Sprintf("Size: %d x %d\n", mSelected->GetWidth(), mSelected->GetHeight());
    text.Append(line);
    line.Sprintf("Children count: %d\n", mSelected->GetChildCount());
    text.Append(line);
}

void cTSWinProcUITool::FrameSelected()
{
    Window *const frame = AsWindow(mFrame->GetWindow());
    frame->SetAreaRect(mSelected->GetScreenAreaPtr());
    frame->SetVisible(true);
    frame->BringToFront();
}

void cTSWinProcUITool::Refresh()
{
    if (mTree) {
        SelectWindow(nullptr);
        mTree->RemoveAllNodes();
        mBookmarks->ClearElements();
        const cRZString root("Sims2 UI Structure");
        mTree->SetNodeText(0, &root);
        const WindowManagerRef manager;
        if (manager && manager.GetMainWindow() != nullptr) {
            AddWindowNode(manager.GetMainWindow());
            if (mWindow != nullptr) {
                SetChecked(mWindow, kManagerCheckBox1, manager->Unused56());
                SetChecked(mWindow, kManagerCheckBox2, manager->Unused58());
                SetChecked(mWindow, kManagerCheckBox3, manager->Unused60());
                SetChecked(mWindow, kTrackMouseCheckBox, mTrackMouse);
            }
        }
    }
    if (mWindow == nullptr) return;

    uint32_t bufferBytes = 0, videoBytes = 0, imageBytes = 0;
    if (!AddMemoryUsage(AsWindow(mWindow->GetMainWindow()), &bufferBytes, &videoBytes, &imageBytes, true)) return;
    cRZString caption;
    caption.Sprintf("%s - PBuffers: %uK SRAM, %uK VRAM. Other UI Buffers: %uK SRAM", mTitle.ToChar(),
                    Kilobytes(bufferBytes), Kilobytes(videoBytes), Kilobytes(imageBytes));
    const DrawSystemRef drawSystem;
    uint32_t total = 0, totalBytes = 0; // this build's draw system leaves them at 0
    drawSystem->UnidentifiedSlot18(&total, &totalBytes);
    uint32_t cached = 0, cachedBytes = 0;
    drawSystem->GetHardwareCacheUsage(&cached, &cachedBytes);
    uint32_t transient = 0, ready = 0, transientBytes = 0;
    drawSystem->GetTransientBufferUsage(&transient, &ready, &transientBytes);
    cRZString buffers;
    buffers.Sprintf(" System-wide Buffers - Total: %d (%uK). Cached: %d (%uK). Transient: %d/%d (%uK).", total,
                    Kilobytes(totalBytes), cached, Kilobytes(cachedBytes), transient, ready, Kilobytes(transientBytes));
    caption.Append(buffers);
    mWindow->SetCaption(&caption);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcUITool::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow != nullptr) {
        mWindow->SetFlag(cGZWin::kFlagFades, true);
        mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
        mWindow->SetFlag(cGZWin::kFlagCanFocus, true);
        mTitle = *CaptionOf(mWindow);

        cRZAutoRefCount<cIGZWinGen> gen;
        if (mWindow->QueryInterface(cIGZWinGen::kIID, gen.AsPPVoid())) gen->SetGenFlag(cIGZWinGen::kFlagDefaultKeys, false);

        mWindow->GetChildInterfaceRecursive(kTree, cIGZWinTreeView::kIID, mTree.AsPPVoid());
        mWindow->GetChildInterfaceRecursive(kDetailsText, cIGZWinTextEdit::kIID, mDetails.AsPPVoid());
        mWindow->GetChildInterfaceRecursive(kBookmarkList, cIGZWinListBox::kIID, mBookmarks.AsPPVoid());
        mWindow->GetChildInterfaceRecursive(kSearchEdit, cIGZWinTextEdit::kIID, mSearchText.AsPPVoid());
        AnchorControls();
        if (Window *const option = AsWindow(mWindow->GetChildWindowFromIDRecursive(kSearchOptionCheckBox)))
            option->SetVisible(false);
    }
    std::copy(std::begin(kFlags), std::end(kFlags), mFlagMasks);

    GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, mFrame.AsPPVoid());
    if (mFrame) {
        const WindowManagerRef manager;
        Window *const main = manager ? manager.GetMainWindow() : nullptr;
        Window *const frame = AsWindow(mFrame->GetWindow());
        if (main != nullptr && main->InsertChild(frame)) {
            mFrame->SetStyle(cIGZWinFlatRect::kBorderLeft | cIGZWinFlatRect::kBorderTop | cIGZWinFlatRect::kBorderRight |
                             cIGZWinFlatRect::kBorderBottom | cIGZWinFlatRect::kNoFill);
            mFrame->SetBorderColor(255, 0, 0);
            frame->SetID(kFrameWindow);
            frame->Hide();
            frame->SetFlag(cGZWin::kFlagIgnoresMouse, true);
            frame->SetFlag(cGZWin::kFlagOwnBuffer, false);
        }
    }
    Refresh();
    return true;
}

// How the controls follow the window's size; most sit in a panel that has to follow it too.
void cTSWinProcUITool::AnchorControls()
{
    if (mTree) {
        Window *const tree = AsWindow(mTree->GetWindow());
        Anchor(AsWindow(tree->GetParent()), {cGZWin::kFlagStretchWidth, cGZWin::kFlagStretchHeight});
        Anchor(tree, {cGZWin::kFlagStretchWidth, cGZWin::kFlagStretchHeight});
    }
    if (mDetails) {
        Window *const details = AsWindow(mDetails->GetWindow());
        Anchor(AsWindow(details->GetParent()), {cGZWin::kFlagAnchorRight, cGZWin::kFlagStretchHeight});
        Anchor(details, {cGZWin::kFlagStretchHeight});
    }
    if (mBookmarks) Anchor(AsWindow(mBookmarks->GetWindow()), {cGZWin::kFlagStretchWidth, cGZWin::kFlagAnchorBottom});
    if (Window *const refresh = AsWindow(mWindow->GetChildWindowFromIDRecursive(kRefreshButton)))
        Anchor(AsWindow(refresh->GetParent()), {cGZWin::kFlagStretchWidth, cGZWin::kFlagAnchorBottom});
    for (const uint32_t id : {kFirstFlagCheckBox, kMoveLeftButton})
        if (Window *const control = AsWindow(mWindow->GetChildWindowFromIDRecursive(id)))
            Anchor(AsWindow(control->GetParent()), {cGZWin::kFlagAnchorRight});
}

bool cTSWinProcUITool::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcUITool::DoWinProcMessage(Window *window, WindowMessage *message)
{
    switch (message->id) {
    case cGZWinTreeView::kNotifySelectionChanged: {
        if (message->param1 != static_cast<int32_t>(kTree) || !mTree) return true;
        const uint32_t node = mTree->GetFirstSelectedNode();
        Window *const selected = node == kNoNode ? nullptr : reinterpret_cast<Window *>(mTree->GetNodeData(node));
        if (selected == nullptr || IsRegistered(window, selected)) SelectWindow(selected);
        return true;
    }
    case cGZWinTextEdit::kNotifyKey:
    case cGZWinTextEdit::kNotifyFocusLost: {
        // Enter, or the focus gone (which sends no key): the number typed goes to the selected window.
        auto *const edit = static_cast<cIGZWinTextEdit *>(message->object);
        if ((message->param2 != 0 && message->param2 != static_cast<int32_t>(kEnterKey)) || edit == nullptr) return true;
        const cRZString text(edit->GetInitialValue());
        if (!text.IsEmpty() && mSelected != nullptr) {
            const int32_t value = std::atoi(text.ToChar());
            switch (AsWindow(edit->GetWindow())->GetID()) {
            case kLeftEdit: mSelected->MoveTo(value, mSelected->GetTop()); break;
            case kTopEdit: mSelected->MoveTo(mSelected->GetLeft(), value); break;
            case kWidthEdit: mSelected->SetWidth(value); break;
            case kHeightEdit: mSelected->SetHeight(value); break;
            case kScreenLeftEdit: mSelected->MoveBy(value - mSelected->GetScreenAreaPtr()[0], 0); break;
            case kScreenTopEdit: mSelected->MoveBy(0, value - mSelected->GetScreenAreaPtr()[1]); break;
            }
        }
        ShowDetails();
        return true;
    }
    case cGZWinGen::kPaintFinishedMessage:
        if (!mFrame || mSelected == nullptr) return true;
        if (IsRegistered(window, mSelected)) {
            FrameSelected(); // it may have moved
            window->SetNeedsRedraw();
        } else {
            SelectWindow(nullptr);
        }
        return true;
    default: return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcUITool::OnCommand(Window *window, WindowMessage *message)
{
    const auto command = static_cast<uint32_t>(message->param1);
    if (command == kButtonClicked) return OnButtonClick(window, message);
    if (command != cGZWinListBox::kNotifySelectionChanged && command != cGZWinListBox::kNotifyDoubleClick) return false;

    if (!mBookmarks || AsWindow(mBookmarks->GetWindow())->GetID() != static_cast<uint32_t>(message->param2)) return true;
    const auto index = static_cast<int32_t>(message->param3);
    cRZString text;
    uint32_t data = 0;
    if (!mBookmarks->GetElement(index, &text, &data) || data == 0) return true;
    auto *const bookmarked = reinterpret_cast<Window *>(data);
    if (!IsRegistered(window, bookmarked)) return true;
    if (command == cGZWinListBox::kNotifyDoubleClick) {
        mBookmarks->RemoveElements(index, 1);
    } else {
        ShowNode(bookmarked);
        SelectWindow(bookmarked);
    }
    return true;
}

void cTSWinProcUITool::MoveSelected(int32_t dx, int32_t dy)
{
    if (mSelected == nullptr) return;
    mSelected->MoveBy(dx, dy);
    ShowDetails();
}

bool cTSWinProcUITool::OnButtonClick(Window *window, WindowMessage *message)
{
    if (mWindow == nullptr) return false;
    const auto button = static_cast<uint32_t>(message->param2);
    const bool on = message->param3 != 0;

    if (button >= kFirstFlagCheckBox && button < kFirstFlagCheckBox + kFlagCount) {
        if (mSelected != nullptr) {
            mSelected->SetFlag(mFlagMasks[button - kFirstFlagCheckBox], on);
            SetNodeVisible(mSelected->IsVisible(), mTree->GetFirstSelectedNode());
        }
        return false;
    }

    switch (button) {
    case kRefreshButton: Refresh(); return true;
    case kManagerCheckBox1:
        if (const WindowManagerRef manager; manager) manager->Unused57(on);
        return true;
    case kManagerCheckBox2:
        if (const WindowManagerRef manager; manager) manager->Unused59(on);
        return true;
    case kManagerCheckBox3:
        if (const WindowManagerRef manager; manager) manager->Unused61(on);
        return true;
    case kMoveLeftButton: MoveSelected(-1, 0); return true;
    case kMoveRightButton: MoveSelected(1, 0); return true;
    case kMoveUpButton: MoveSelected(0, -1); return true;
    case kMoveDownButton: MoveSelected(0, 1); return true;
    case kMoveBackButton:
        if (mSelected != nullptr) {
            mSelected->MoveTo(mOriginalLeft, mOriginalTop);
            ShowDetails();
        }
        return true;
    case kTrackMouseCheckBox: SetTrackMouse(on); return true;
    case kTowardStartButton:
    case kTowardEndButton:
        if (mSelected != nullptr) {
            const bool raisable = mSelected->IsFlagSet(cGZWin::kFlagRaisable);
            mSelected->SetFlag(cGZWin::kFlagRaisable, true);
            Window *const parent = AsWindow(mSelected->GetParent());
            if (button == kTowardStartButton) parent->MoveChildTowardStart(mSelected);
            else parent->MoveChildTowardEnd(mSelected);
            mSelected->SetFlag(cGZWin::kFlagRaisable, raisable);
            const cRZAutoRefCount<Window> moved(mSelected); // Refresh forgets the selection
            Refresh();
            SelectWindow(moved.Get());
            ShowNode(moved.Get());
        }
        return true;
    case kBookmarkButton: BookmarkWindow(mSelected); return true;
    case kHelpButton: {
        const cRZString title("Sims2 UI Browser Help");
        const cRZString text(kHelpText);
        mInModal = true;
        static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->DoMessageBox(&text, &title, 0, 1, 0);
        mInModal = false;
        return true;
    }
    case kFindNextButton: FindNext(); return true;
    case cGZWinGen::kResultClose:
    case cGZWinGen::kResultGoBack:
        if (mWindow->IsFlagSet(kModalFlag))
            As<ifaces::cIGZWinMgr>(mWindow->GetWinMgr())
                ->SendInputEvent(kInputEventEndModal, reinterpret_cast<uint32_t>(mWindow), 0);
        window->Hide();
        if (mFrame) AsWindow(mFrame->GetWindow())->Hide();
        return true;
    default: return false;
    }
}

bool cTSWinProcUITool::OnKeyDown(Window *window, WindowMessage *message)
{
    const bool alt = (message->param2 & kAltKey) != 0;
    uint32_t flag = 0;
    switch (message->param1) {
    case 'B':
        if (alt) {
            BookmarkWindow(mSelected);
            return true;
        }
        flag = cGZWin::kFlagBlended;
        break;
    case 'E': flag = cGZWin::kFlagEnabled; break;
    case 'P': flag = cGZWin::kFlagOwnBuffer; break;
    case 'V': flag = cGZWin::kFlagVisible; break;
    case 'T':
        if (alt) {
            mTrackMouse = !mTrackMouse;
            if (mWindow != nullptr) SetChecked(mWindow, kTrackMouseCheckBox, mTrackMouse);
            return true;
        }
        break;
    }
    if (flag == 0 || mSelected == nullptr) return cRZWinProc4::OnKeyDown(window, message);
    mSelected->SetFlag(flag, !mSelected->IsFlagSet(flag));
    ShowDetails();
    return true;
}

bool cTSWinProcUITool::OnTick(Window *)
{
    if (mWindow == nullptr || !mWindow->IsVisible()) return true;
    const WindowManagerRef manager;

    // Always in front, with some of it on the screen.
    constexpr int32_t kKeptOnScreen = 10;
    mWindow->SetFlag(cGZWin::kFlagRaisable, true);
    mWindow->BringToFront();
    mWindow->SetFlag(cGZWin::kFlagRaisable, false);
    Window *const main = AsWindow(mWindow->GetMainWindow());
    if (mWindow->GetTop() < 0) mWindow->MoveTo(mWindow->GetLeft(), 0);
    if (mWindow->GetTop() >= main->GetBottom()) mWindow->MoveTo(mWindow->GetLeft(), main->GetBottom() - kKeptOnScreen);
    if (mWindow->GetLeft() < 0) mWindow->MoveTo(0, mWindow->GetTop());
    if (mWindow->GetLeft() >= main->GetRight()) mWindow->MoveTo(main->GetRight() - kKeptOnScreen, mWindow->GetTop());

    // While another window runs modal the tool gets no input, so it goes modal itself, above that one.
    if (manager->IsModal() && !mInModal && !mWindow->IsFlagSet(kModalFlag)) {
        mInModal = true;
        manager->DoModal(mWindow);
        mInModal = false;
    }

    if (mTrackMouse) {
        int32_t x, y;
        manager->GetCursorPosIn(manager->GetMainWindow(), &x, &y);
        Window *const under = AsWindow(manager.GetMainWindow()->FindActiveWindowAt(x, y));
        if (under != nullptr && under != mSelected && under != mWindow && !mWindow->IsAncestorOf(under)) {
            ShowNode(under);
            SelectWindow(under);
        }
    }
    return true;
}
