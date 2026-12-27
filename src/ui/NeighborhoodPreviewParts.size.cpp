// The parts the neighbourhood preview, tutorial and import dialogs share (src/ui/NeighborhoodPreviewParts.h). Built /O1 as
// the game's.
#include "ui/NeighborhoodPreviewParts.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinListBox.h"

#include <algorithm>
#include <iterator>

using Window = ifaces::cIGZWin;

namespace nhood_preview {

namespace {

// In the order the terrain's name is compared with them.
const TerrainType kTerrainTypes[] = {
    {&ts2_rva_10df288, "_desert", 11},
    {&ts2_rva_10df2a8, "_lush", 10},
    {&ts2_rva_10df2c8, "_dirt", 12},
    {&ts2_rva_10df2e8, "_concrete", 13},
};
const TerrainType &kDesert = kTerrainTypes[0];
const TerrainType &kTemperate = kTerrainTypes[1];

const char *const kTemperateFiles[] = {"Alpinloch.sc4",   "BrineyFjord.sc4",  "CrystalSprings.sc4", "Driftwood.sc4",
                                       "IslaSegundo.sc4", "Pleasantview.sc4", "Veronaville.sc4"};
const char *const kDesertFiles[] = {"Aridia.sc4", "OasisValley.sc4", "ViperCanyon.sc4", "Sedona.sc4", "Strangetown.sc4"};

bool IsOneOf(const cIGZString &name, const char *const *first, const char *const *last)
{
    return std::any_of(first, last, [&](const char *other) { return name.CompareTo(other, false) == 0; });
}

} // namespace

WindowMessage ButtonClick(uint32_t button)
{
    WindowMessage message{};
    message.id = WindowMessage::kCommand;
    message.param1 = kCommandButtonClick;
    message.param2 = static_cast<int32_t>(button);
    message.param3 = 1;
    return message;
}

cITSUIServiceManager *UIServicesRef::operator->() const { return static_cast<cITSUIServiceManager *>(mHolder.mObject); }

void ListParts::Clear()
{
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
}

void LoadListStyle(cTSUIPropertyTable &properties, ListParts &parts, ListStyle &style)
{
    using cTSUIWinListBoxAdapters::ParseColorProperty;
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarThumb", parts.mScrollbarThumb);
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarArrows", parts.mScrollbarArrows);
    vacation_ui::LoadPropertyImage(properties, "kListBoxScrollbarContainer", parts.mScrollbarContainer);
    style.mColors.Load(properties);
    ParseColorProperty(&properties, nullptr, "kListBoxBgColorNormal", &style.mNormalRow);
    ParseColorProperty(&properties, nullptr, "kListBoxBgColorHighlited", &style.mHighlightedRow);
    ParseColorProperty(&properties, nullptr, "kListBoxBgColorDisabled", &style.mDisabledRow);
    vacation_ui::LoadListFont(properties, parts.mFont);
    style.mRowHeight = properties.GetNumber("kListBoxRowHeight", false);
}

bool SetUpListBox(Window *window, uint32_t id, const ListParts &parts, const ListStyle &style, uint32_t iid, void **out)
{
    constexpr int32_t kScrollbarPadding = 3;
    if (window == nullptr) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!window->GetChildInterfaceRecursive(id, cITSWinListBox::kIid, list.AsPPVoid())) return false;
    list->SetFont(As<cIGZFont>(parts.mFont.Get()));
    list->SetRowHeight(style.mRowHeight);
    const auto height = static_cast<uint32_t>(As<Window>(list->AsIGZWin())->GetHeight());
    list->SetVisibleRowCount(height / list->GetRowHeight());
    list->SetTransparentBackground(true);
    if (parts.mScrollbarArrows && parts.mScrollbarContainer && parts.mScrollbarThumb) {
        // ORIGINAL-BUG: the arrows are loaded and asked for, but the list is given none. (0x7d08b8, 0x7d1e97)
        list->SetScrollbar(true, false, nullptr, parts.mScrollbarContainer.Get(), parts.mScrollbarThumb.Get(),
                           kScrollbarPadding);
    }
    list->SetSelectedBgColor(style.mColors.mSelectedRow, true);
    list->SetHoverBgColor(style.mHighlightedRow, true);
    list->SetNormalBgColor(style.mNormalRow, true);
    list->SetDisabledBgColor(style.mDisabledRow, true);
    return list->QueryInterface(iid, out);
}

void AddListColumns(cITSWinListBox *list)
{
    constexpr uint32_t kEmptyColumnWidth = 3;
    list->AddColumn(kEmptyColumnWidth);
    list->AddColumn(As<Window>(list->AsIGZWin())->GetWidth() - kEmptyColumnWidth);
}

void AddTextRow(cITSWinListBox *list, const cIGZString *text, const ListStyle &style, uint32_t rowKey)
{
    const cRZString empty;
    list->AddTextRow(&empty, nullptr, 0, rowKey);
    list->AddTextCellWithColors(list->GetRowCount() - 1, text, style.mColors.mText, nullptr, 0);
}

bool LoadDialogWindow(uint32_t instance, cRZWinProc4 *procedure, cIGZScriptableControlSet **controls)
{
    if (!LoadUIScript(instance, nullptr, nullptr, controls, true) || *controls == nullptr) return false;
    auto *const window = As<Window>((*controls)->GetWindowAt(0));
    if (window == nullptr) return false;
    if (auto *const parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    return window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid()) && host->SetWinProc(procedure);
}

void LoadDefaultImage(cIGZWinBitmap *picture, cRZAutoRefCount<cIGZLegacyImage> &image)
{
    cRZAutoRefCount<cIGZBuffer> original;
    ui_image::LoadUIImageResource(kDefaultImage, cIGZBuffer::kIid, original.AsPPVoid(), cTSUIWinListBox::kImageGroupId);
    if (!original) return;
    auto *const frame = static_cast<Window *>(picture->GetWindow());
    ui_image::ScaleBuffer(original.Get(), frame->GetWidth(), frame->GetHeight(), cIGZBuffer::kIid, image.AsPPVoid(), 0);
}

const TerrainType &TemperateTerrain() { return kTemperate; }

const TerrainType *FindTerrainType(const cIGZString &name)
{
    for (const TerrainType &terrain : kTerrainTypes) {
        if (name.CompareTo(*terrain.mName, true) == 0) return &terrain;
    }
    return nullptr;
}

const TerrainType *FindTerrainType(uint32_t button)
{
    for (const TerrainType &terrain : kTerrainTypes) {
        if (terrain.mButton == button) return &terrain;
    }
    return nullptr;
}

const TerrainType *TerrainTypeOfFile(const cIGZString &fileName, const char *arbordale)
{
    if (fileName.CompareTo(arbordale, false) == 0 || IsOneOf(fileName, std::begin(kTemperateFiles), std::end(kTemperateFiles)))
        return &kTemperate;
    return IsOneOf(fileName, std::begin(kDesertFiles), std::end(kDesertFiles)) ? &kDesert : nullptr;
}

bool __cdecl GetChildCaption(Window *window, uint32_t id, cIGZString *caption)
{
    auto *const child = static_cast<Window *>(window->GetChildWindowFromIDRecursive(id));
    if (child == nullptr) return false;
    caption->Copy(*static_cast<const cIGZString *>(child->GetCaption()));
    return true;
}

bool __cdecl IsChildEnabled(Window *window, uint32_t id)
{
    auto *const child = static_cast<Window *>(window->GetChildWindowFromIDRecursive(id));
    return child != nullptr && child->IsEnabled();
}

} // namespace nhood_preview
