// Differential tests for the memories page of the simology and petology panels (docs/subsystems/ui-game/live-mode-panels.md):
//   - cTSWinProcPanelMemories      (0x18c bytes, vtables 0xdfd448, +8 0xdfd504, +0xc 0xdfd518, +0x160 0xdfd52c, +0x164
//                                  0xdfd570)
//   - cTSWinProcMemoryThumbnail    (0x20 bytes, vtables 0xdfd5a4, +8 0xdfd60c)
//   - cTSWinProcMemoryDescription  (0xa8 bytes, vtables 0xdfd648, +8 0xdfd6c4, +0x90 0xdfd71c)
//
// How a scenario runs: tests/ui_winproc_live_panels_finish_fx.h. The grid's and the callout's base classes are stood in on
// both sides, and so is what the collection of mementos does when it opens (0x70c149); they have tests of their own. The
// panel makes real thumbnails and a real callout. Only calls with an effect are logged.
//
// Slots of the panel: 0 0x788d8e, 3 0x7884a4, 5 0x788374, 6 0x7893a6, 7 0x78955e, 13 0x789476, 27 0x788fe5, 28 0x788396, 35
// 0x78856d; at +0x160 4 0x788e06; folded 25 0x77f9e3 and at +0x160 5 0x660a04, 7 0x662417, 8 0x661f79, 10 0x662264. No slots:
// 0x7885d4 ListMemories, 0x78909b ShowDescription, 0x7884e0 HideDescription. Slots of the thumbnail: 0 0x788d49, 5 0x788355, 6
// 0x789311, 7 0x78952d, 13 0x789428; at +8 3 0x788e1c, 4 0x788fca; folded 5 0x1489e0, 6 0x147a30, 7 0x46390. Of the callout:
// 0 0x788cf6, 5 0x788333, 6 0x7892a2, 7 0x78950a, 25 0x7884da, 26 0x7887ab, folded 27 0x780674; at +0x90 folded 3 0x5d723b, 4
// 0x662308.
//
// Narrowings:
//   - 0x788126: what the grid's constructor leaves unset (called at 0x78813a) is zero in ours. The head of the set of message
//     ids (+0x16c) is a node of its own on each side.
//   - 0x788087: the same for the popup's constructor, and +0x9c, +0xa0 and +0xa4 are 0 in ours; the original writes them when
//     the script is there (0x7892a2).
//   - 0x7880df: the index is 0 in ours; the original leaves it unset, and the panel sets it with the memory (0x789047 calls
//     slot 5). So every cell is filled before the panel compares its index (0x78919a).
//   - 0x789428: a thumbnail that is clicked has a window: 0x78944c uses it unchecked, as ours.
//   - 0x662264: asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x66228a).
#include "ui_winproc_live_panels_b_fx.h"

#include "rz/cRZUnknownList.h"
#include "ts/cTSMemoryDefinition.h"
#include "ts/cTSMemoryInstance.h"
#include "ui/cTSWinProcMemoryDescription.h"
#include "ui/cTSWinProcMemoryThumbnail.h"
#include "ui/cTSWinProcPanelMemories.h"
#include "ui/cTSWinProcVacationCollection.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace livepb;
using Panel = cTSWinProcPanelMemories;
using Thumbnail = cTSWinProcMemoryThumbnail;
using Description = cTSWinProcMemoryDescription;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelMemories+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelMemories+8", Panel::kOriginalGridVTable, &Panel::OwnGridVTable},
    {"cTSWinProcPanelMemories+12", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSWinProcPanelMemories+352", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelMemories+356", Panel::kOriginalPanelVTable, &Panel::OwnPanelVTable},
    {"cTSWinProcMemoryThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcMemoryThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
    {"cTSWinProcMemoryDescription+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcMemoryDescription+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcMemoryDescription+144", Description::kOriginalFaceVTable, &Description::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanelFacts{Panel::kSize,
                             0x788126,
                             0x7882bf,
                             {{0, Panel::kOriginalVTable, 46},
                              {8, Panel::kOriginalGridVTable, 4},
                              {0xc, Panel::kOriginalMsgTargetVTable, 4},
                              {0x160, Panel::kOriginalFaceVTable, 16},
                              {0x164, Panel::kOriginalPanelVTable, 3}}};
const ClassFacts kThumbnailFacts{
    Thumbnail::kSize, 0x7880df, 0x788242, {{0, Thumbnail::kOriginalVTable, 25}, {8, Thumbnail::kOriginalFaceVTable, 8}}};
const ClassFacts kDescriptionFacts{Description::kSize,
                                   0x788087,
                                   0x7881dc,
                                   {{0, Description::kOriginalVTable, 30},
                                    {8, Description::kOriginalPopupVTable, 21},
                                    {0x90, Description::kOriginalFaceVTable, 5}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanelFacts; }
template <> const ClassFacts &FactsOf<Thumbnail>() { return kThumbnailFacts; }
template <> const ClassFacts &FactsOf<Description>() { return kDescriptionFacts; }
} // namespace vacdlg

namespace {

constexpr uint32_t kMoodChanged = 0xeddeaf8d, kMemoryClicked = 0x0bd78a8b, kPackOptions = 0x10faf94, kMementos = 0x400;

struct Memory : Obj {
    cRZString title, text;
    bool isKindUpTo2 = true;
    Obj *definition = nullptr, *subject = nullptr;
    explicit Memory(const std::string &label) : Obj(label), title(label + " title"), text(label + " text")
    {
        faces[cITSMemoryInstance::kIid] = this;
        On<10, 0>([this](const uint32_t *) { return 0xabcdef00u | (isKindUpTo2 ? 1u : 0u); });
        On<14, 0>([this](const uint32_t *) { return U(static_cast<cIGZString *>(&title)); });
        On<15, 0>([this](const uint32_t *) { return U(static_cast<cIGZString *>(&text)); });
        GetObj<16>(definition);
        GetObj<17>(subject);
    }
};

bool __fastcall StandShowModal(cITSWinProcVacationCollection *) { return Log("mementos.ShowModal"), true; }

struct MemoriesStands {
    panelfx::PanelStands panel;
    panelfx::PopupStands popup;
    panelfx::GridStands grid;
    panelfx::BaseStand<decltype(StandShowModal)> modal{0x70c149, cTSWinProcVacationCollection::OwnFaceVTable(), 3,
                                                       StandShowModal};
};

struct MemoriesWorld : LivePanelWorld {
    Obj memorySimulator{"memorySimulator"}, definition{"definition"}, subject{"subject"}, notMemory{"notMemory"};
    Obj *memorySimulatorObj = &memorySimulator, *thumbnailsObj = &thumbnails;
    std::vector<Memory *> memories;
    std::vector<Obj *> remembered; // what the simulator lists
    std::string firstName = "Ada", lastName = "Lo";
    bool simulatorAnswers = true, subjectIsSim = true, hasPictures = true, isPrebuilt = false, picturesHaveMasks = true;
    std::set<uint32_t> missing; // controls a cell or the callout does not have
    int cellsMade = 0;

    explicit MemoriesWorld(difftest::Context &ctx) : LivePanelWorld(ctx)
    {
        cells.Set(kPackOptions, kMementos);
        Text_(kTextGroup, 0x91, 0x11, "about %s");
        for (int i = 0; i < 4; ++i) {
            Memory &memory = Make<Memory>("memory" + N(i));
            memory.definition = &definition;
            memory.subject = &subject;
            memory.isKindUpTo2 = i != 1;
            memories.push_back(&memory);
            remembered.push_back(&memory);
            watched.push_back(&memory);
        }
        globals.GetObj<5>(memorySimulatorObj);
        memorySimulator.On<5, 2>([this](const uint32_t *a) {
            Log("memories of " + NameOf(a[0]));
            for (Obj *item : remembered) reinterpret_cast<cIGZUnknownList *>(a[1])->PushBack(item->As<cIGZUnknown>());
            return 0xabcdef00u | (simulatorAnswers ? 1u : 0u);
        });
        definition.On<10, 0>([](const uint32_t *) { return 0x5550u; });
        subject.On<38, 0>([this](const uint32_t *) { return 0xabcdef00u | (subjectIsSim ? 1u : 0u); });
        subject.On<49, 1>([this](const uint32_t *a) { return panelfx::Sim::Hand(a[0], firstName); });
        subject.On<51, 1>([this](const uint32_t *a) { return panelfx::Sim::Hand(a[0], lastName); });
        uiServices.GetObj<4>(thumbnailsObj);
        thumbnails.On<59, 6>([this](const uint32_t *a) {
            Log("GetResourceThumbnail(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + B(a[5]) + ")");
            return Picture("resource", a[3], a[4]);
        });
        thumbnails.On<10, 7>([this](const uint32_t *a) {
            Log("GetScaledSelectorThumbnail(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + B(a[5]) + "," + B(a[6]) + ")");
            return Picture("portrait", a[3], a[4]);
        });
        thumbnails.On<29, 8>([this](const uint32_t *a) {
            Log("GetScaledCatalogThumbnail(" + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + B(a[6]) + "," + N(a[7]) + ")");
            *reinterpret_cast<uint8_t *>(a[0]) = isPrebuilt;
            return Picture("object", a[4], a[5]);
        });
        for (const Obj *object : {&memorySimulator, &definition, &subject, &notMemory}) watched.push_back(object);
        makePanel = [this] { return &MakeCell("cell" + N(cellsMade++) + "."); };
    }
    bool Picture(const char *kind, uint32_t iid, uint32_t out)
    {
        difftest::NotCounted quiet;
        if (!hasPictures) return Put(out, nullptr), false;
        return Make<Buffer>(kind, 8u, 9u).Query(iid, out);
    }
    bool Has(uint32_t id) const { return missing.count(id) == 0; }
    Bitmap &AddPicture(Win &parent, const std::string &label, uint32_t id)
    {
        Bitmap &picture = AddControl<Bitmap>(parent, label, id);
        if (picturesHaveMasks) picture.image = &Make<Buffer>(label + ".mask", 40u, 30u);
        return picture;
    }
    // A thumbnail's window as its script has it.
    Win &MakeCell(const std::string &label)
    {
        difftest::NotCounted quiet;
        Win &cell = Make<Win>(label + "window", Panel::kCellScript);
        Watch(cell);
        Dress(cell);
        cell.parent = &window;
        AddWin(cell, label + "other", Thumbnail::kOtherKindMark);
        AddWin(cell, label + "upTo2", Thumbnail::kKindUpTo2Mark);
        Win &inner = AddWin(cell, label + "inner", 0x70);
        if (Has(Thumbnail::kPicture)) AddPicture(inner, label + "picture", Thumbnail::kPicture);
        if (Has(Thumbnail::kButton)) AddControl<Button>(inner, label + "button", Thumbnail::kButton);
        return cell;
    }
    // The callout's window as its script has it.
    Win &MakeCallout(int32_t height)
    {
        difftest::NotCounted quiet;
        Win &callout = Make<Win>("callout", Description::kScript);
        Watch(callout);
        Dress(callout);
        callout.height = height;
        int32_t top = 10;
        for (const uint32_t id : {Description::kTitle, Description::kSubjectName, Description::kDescription}) {
            if (!Has(id)) continue;
            TextControl &text = AddControl<TextControl>(callout, "text" + X(id), id);
            text.window.top = top;
            text.window.height = 20;
            text.window.left = 3;
            text.bottomAfterSizing = 160;
            top += 25;
        }
        if (!Has(Description::kPictureFrame)) return callout;
        Win &frame = AddWin(callout, "frame", Description::kPictureFrame);
        frame.left = 7;
        frame.top = 40;
        frame.height = 60;
        if (Has(Description::kPicture)) AddPicture(frame, "subjectPicture", Description::kPicture);
        return callout;
    }
};

using ThumbnailCalls = Calls<Thumbnail, MemoriesWorld>;
using DescriptionCalls = Calls<Description, MemoriesWorld>;
using PanelCalls = Calls<Panel, MemoriesWorld>;
using Tweak = std::function<void(MemoriesWorld &)>;
using Variant = std::pair<const char *, Tweak>;
const Tweak kAsItIs = [](MemoriesWorld &) {};

void RemoveServices(MemoriesWorld &w) { w.cells.Set(0x10cc2a0, nullptr), w.cells.Set(0x10c9378, nullptr); }

void *Pointer(Obj *object) { return object; }

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

void LogThumbnail(ThumbnailCalls &call)
{
    Log("window " + NameOf(U(call->mWindow.Get())) + " " + NameOf(call.Face<uint32_t>(8, 7)) + ", button " +
        NameOf(U(call->mButton.Get())) + ", picture " + NameOf(U(call->mPicture.Get())) + ", mask " +
        NameOf(U(call->mPictureMask.Get())));
}

} // namespace

DIFF_TEST(TSMemoryThumbnail_Lifetime, 0x7880df) // and 0x788242, 0x788355, 0x788d49
{
    MemoriesStands stands;
    livefin::CheckConstructed<Thumbnail>(ctx, {0x0c});
    livefin::CheckDeleted<Thumbnail>(ctx, 5, nullptr);
    livefin::CheckInterfaces<Thumbnail, MemoriesWorld>(
        ctx, {cITSWinProcMemoryThumbnail::kIid, 1u, livefin::kWinProcIid, 0u, cITSWinProcPanelMemories::kIid});
    Play<Thumbnail, MemoriesWorld>(ctx, "the destructor lets go", "picture.mask released", kAsItIs, [](ThumbnailCalls &call) {
        call.Attach(&call.world.MakeCell(""));
        gLogReleases = true;
    });
}

DIFF_TEST(TSMemoryThumbnail_Attach, 0x789311) // and 0x78952d
{
    MemoriesStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](MemoriesWorld &w) { w.missing = {Thumbnail::kButton}; }},
        {"no picture", [](MemoriesWorld &w) { w.missing = {Thumbnail::kPicture}; }},
        {"no mask", [](MemoriesWorld &w) { w.picturesHaveMasks = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, MemoriesWorld>(ctx, what, "attached true", tweak, [](ThumbnailCalls &call) {
            Log("attached " + B(call.Attach(nullptr)));
            LogThumbnail(call);
            Win &cell = call.world.MakeCell("");
            Log("attached " + B(call.Attach(&cell)));
            LogThumbnail(call);
            Log("again " + B(call.Attach(&cell)));
            gLogReleases = true;
            Log("detached " + B(call.Detach(&cell)));
            gLogReleases = false;
            LogThumbnail(call);
        });
    }
}

DIFF_TEST(TSMemoryThumbnail_Memory, 0x788e1c) // and 0x788fca
{
    MemoriesStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](MemoriesWorld &w) { w.missing = {Thumbnail::kButton}; }},
        {"no picture", [](MemoriesWorld &w) { w.missing = {Thumbnail::kPicture}; }},
        {"no mask", [](MemoriesWorld &w) { w.picturesHaveMasks = false; }},
        {"no pictures", [](MemoriesWorld &w) { w.hasPictures = false; }},
        {"no definition", [](MemoriesWorld &w) { w.memories[0]->definition = nullptr; }},
        {"no thumbnails", [](MemoriesWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no services", RemoveServices},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Thumbnail, MemoriesWorld>(ctx, what, "window.SetFlag(0x1,1)", tweak, [](ThumbnailCalls &call) {
            const auto show = [&call](Memory *memory) {
                Log(memory ? memory->name : "no memory");
                call.Face<void>(8, 3, Pointer(memory));
            };
            const auto select = [&call] {
                for (const uint32_t selected : {1u, 0u, 0x100u, 0x101u}) call.Face<void>(8, 4, selected);
            };
            show(call.world.memories[0]); // without a window
            select();
            call.Attach(&call.world.MakeCell(""));
            call->mWindow->SetFlag(1, 0);
            for (Memory *memory : {call.world.memories[0], call.world.memories[1], static_cast<Memory *>(nullptr)}) show(memory);
            select();
        });
    }
}

DIFF_TEST(TSMemoryThumbnail_Command, 0x789428)
{
    MemoriesStands stands;
    Play<Thumbnail, MemoriesWorld>(ctx, "commands", "post to panel 0x3,0xbd78a8b,0x7,0x4906500a", kAsItIs,
                                   [](ThumbnailCalls &call) {
        Win &cell = call.world.MakeCell("");
        Log("answer " + B(call.Send(13, &cell, WindowMessage::kCommand, kClicked + 1)));
        call.Attach(&cell);
        for (const uint32_t index : {7u, 0u}) {
            call.Face<void>(8, 5, index);
            Log("index " + N(call.Face<int32_t>(8, 6)));
            for (const uint32_t command : {kClicked, kClicked + 1, 0u})
                Log("answer " + X(command) + " " + B(call.Send(13, &cell, WindowMessage::kCommand, command, 0xd)));
        }
    });
}

// ---- the callout -----------------------------------------------------------------------------------------------------

namespace {

void LogDescription(DescriptionCalls &call)
{
    Log("window " + NameOf(U(call->mWindow.mObject)) + ", memory " + NameOf(U(call->mMemory.Get())) + ", mask " +
        NameOf(U(call->mPictureMask.Get())));
}

} // namespace

DIFF_TEST(TSMemoryDescription_Lifetime, 0x788087) // and 0x7881dc, 0x788333, 0x788cf6, 0x7884da
{
    MemoriesStands stands;
    livefin::CheckConstructed<Description>(ctx, {0x18, 0x1c, 0x20, 0x24, 0x50, 0x7c, 0x80, 0x84, 0x88, 0x9c, 0xa0, 0xa4});
    livefin::CheckDeleted<Description>(ctx, 5, nullptr);
    livefin::CheckInterfaces<Description, MemoriesWorld>(ctx, {cITSWinProcMemoryDescription::kIid, 0xacc9d81cu, 1u,
                                                               livefin::kWinProcIid, 0u, cITSWinProcMemoryThumbnail::kIid});
    Play<Description, MemoriesWorld>(ctx, "the destructor lets go", "memory0 released", kAsItIs, [](DescriptionCalls &call) {
        Log("script " + X(call.Slot<uint32_t>(25)) + ", popup +" + X(call.Face<uint32_t>(0x90, 3) - U(call.subject.get())));
        call.Attach(&call.world.MakeCallout(200));
        call.Face<void>(0x90, 4, Pointer(call.world.memories[0]));
        call.Slot<void>(26);
        gLogReleases = true;
    });
}

DIFF_TEST(TSMemoryDescription_Show, 0x7887ab) // and 0x7892a2, 0x78950a
{
    MemoriesStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"an object", [](MemoriesWorld &w) { w.subjectIsSim = false; }},
        {"an object with a picture of its own", [](MemoriesWorld &w) { w.subjectIsSim = false, w.isPrebuilt = true; }},
        {"nobody", [](MemoriesWorld &w) { w.memories[0]->subject = nullptr; }},
        {"no last name", [](MemoriesWorld &w) { w.lastName.clear(); }},
        {"no title", [](MemoriesWorld &w) { w.missing = {Description::kTitle}; }},
        {"no name", [](MemoriesWorld &w) { w.missing = {Description::kSubjectName}; }},
        {"no description", [](MemoriesWorld &w) { w.missing = {Description::kDescription}; }},
        {"no texts", [](MemoriesWorld &w) { w.missing = {0xa1, 0xa2, 0xa3}; }},
        {"no frame", [](MemoriesWorld &w) { w.missing = {Description::kPictureFrame}; }},
        {"no picture", [](MemoriesWorld &w) { w.missing = {Description::kPicture}; }},
        {"no mask", [](MemoriesWorld &w) { w.picturesHaveMasks = false; }},
        {"no pictures", [](MemoriesWorld &w) { w.hasPictures = false; }},
        {"no thumbnails", [](MemoriesWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no services", RemoveServices},
        {"refused by the base", [](MemoriesWorld &w) { w.popupAttaches = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const int32_t height : {120, 400}) { // lower than the texts need, and higher
            Play<Description, MemoriesWorld>(ctx, what, "shown", tweak, [height](DescriptionCalls &call) {
                Win &callout = call.world.MakeCallout(height);
                call.Face<void>(0x90, 4, Pointer(call.world.memories[0]));
                call.Slot<void>(26); // without a window
                Log("attached " + B(call.Attach(&callout)));
                if (call.world.popupAttaches)
                    Log("least " + N(call->mLeastHeight) +
                        (call.world.Has(0xa5) ? ", frame at " + N(call->mFrameTop) + ", below " + N(call->mBelowFrame) : ""));
                for (int i = 0; i < 2; ++i) {
                    call.Slot<void>(26);
                    Log("shown");
                    LogDescription(call);
                }
                call.Slot<void>(27);
                call.Slot<void>(26); // without a memory
                LogDescription(call);
                call.Face<void>(0x90, 4, Pointer(call.world.memories[1]));
                gLogReleases = true;
                Log("detached " + B(call.Detach(&callout)));
                gLogReleases = false;
                LogDescription(call);
            });
        }
    }
}

// ---- the panel -------------------------------------------------------------------------------------------------------

namespace {

std::string S(uint32_t value) { return N(static_cast<int32_t>(value)); }

void LogPanel(PanelCalls &call)
{
    std::string line = "window " + NameOf(U(call->mWindow.Get())) + ", " + N(call.Slot<int32_t>(25)) + " memories:";
    for (const auto &memory : call->mMemories) line += " " + NameOf(U(memory.Get()));
    line += ", selected " + S(call->mSelected);
    if (call->mDescription)
        line += ", callout about " + NameOf(U(static_cast<Description *>(call->mDescription.Get())->mMemory.Get()));
    if (call->mMementos) line += ", mementos";
    Log(line);
}
void Fill(PanelCalls &call)
{
    for (uint32_t i = 0; i < call->mCells.size(); ++i) call.Slot<uint32_t>(27, &call->mCells[i], i);
}
// Attached, with `count` cells in its window, and the selected Sim's memories in them.
void Open(PanelCalls &call, uint32_t count)
{
    call.Attach(&call.world.window);
    call->mCells.reserve(8);
    for (uint32_t i = 0; i < count; ++i) {
        call->mCells.emplace_back();
        Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &call->mCells.back())));
    }
    call->mVisibleCellCount = count;
    call.Do<void>(0x7885d4, &Panel::ListMemories);
    Fill(call);
}

} // namespace

DIFF_TEST(TSPanelMemories_Lifetime, 0x788126) // and 0x7882bf, 0x788374, 0x788d8e
{
    MemoriesStands stands;
    const std::set<uint32_t> skipped = {0x2c, 0x30, 0x80, 0x88, 0x8c, 0x90, 0xa0, 0xac, 0xb0, 0xb4, 0xb8, 0xbc, 0xc0, 0xc4,
                                        0xc8, 0xcc, 0xd0, 0xd4, 0xd8, 0xdc, 0xe0, 0xe4, 0xe8, 0xec, 0xf0, 0xf4, 0xf8, 0xfc,
                                        0x100, 0x104, 0x108, 0x10c, 0x110, 0x114, 0x118, 0x16c};
    livefin::CheckConstructed<Panel>(ctx, skipped);
    livefin::CheckDeleted<Panel>(ctx, 5, [](Panel &panel) { panel.mWindowMessages.mIds.insert(5); });
    livefin::CheckInterfaces<Panel, MemoriesWorld>(ctx, {cITSWinProcPanelMemories::kIid, livefin::kSubPanelIid, 0x2c69749du, 1u,
                                                         livefin::kWinProcIid, 0u, livefin::kMessageTarget2Iid});
    Play<Panel, MemoriesWorld>(ctx, "message ids", "window id 0xeddeaf8d", kAsItIs, [](PanelCalls &call) {
        for (const uint32_t id : call->mWindowMessages.mIds) Log("window id " + X(id));
    });
    Play<Panel, MemoriesWorld>(ctx, "the destructor lets go", "memory3 released", kAsItIs, [](PanelCalls &call) {
        Open(call, 2);
        call.Do<void>(0x78909b, &Panel::ShowDescription, 1u);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelMemories_Attach, 0x7893a6) // and 0x78955e
{
    MemoriesStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no mementos", [](MemoriesWorld &w) { w.cells.Set(kPackOptions, 0x3ffu); }},
        {"the grid does not attach", [](MemoriesWorld &w) { w.gridAttaches = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        for (const bool enabled : kBools) {
            Play<Panel, MemoriesWorld>(ctx, what, "detached true", tweak, [enabled](PanelCalls &call) {
                {
                    difftest::NotCounted quiet;
                    call.world.AddControl<Button>(call.world.window, "mementos", Panel::kMementosButton).window.flags =
                        enabled ? 3 : 1;
                }
                call->mFlags = 0xffffffff;
                for (int i = 0; i < 2; ++i)
                    call->mThumbMarginX[i] = call->mThumbMarginY[i] = 9, call->mRows[i] = call->mMaxCells[i] = 77;
                Log("attached " + B(call.Attach(&call.world.window)));
                call.Do<void>(0x7885d4, &Panel::ListMemories);
                call.Do<void>(0x78909b, &Panel::ShowDescription, 1u);
                LogPanel(call);
                gLogReleases = true;
                Log("detached " + B(call.Detach(&call.world.window)));
                gLogReleases = false;
                LogPanel(call);
                Log("detached " + B(call.Detach(&call.world.window)));
            });
        }
    }
}

DIFF_TEST(TSPanelMemories_List, 0x7885d4) // and 0x788e06
{
    MemoriesStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"something else is listed", [](MemoriesWorld &w) { w.remembered.insert(w.remembered.begin() + 1, &w.notMemory); }},
        {"no memories", [](MemoriesWorld &w) { w.remembered.clear(); }},
        {"no answer", [](MemoriesWorld &w) { w.simulatorAnswers = false; }},
        {"no simulator", [](MemoriesWorld &w) { w.memorySimulatorObj = nullptr; }},
        {"nobody", [](MemoriesWorld &w) { w.selected = nullptr; }},
        {"no bridge", [](MemoriesWorld &w) { w.RemoveBridge(); }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, MemoriesWorld>(ctx, what, "grid.SetPage", tweak, [](PanelCalls &call) {
            const auto list = [&call](const char *when) {
                Log(when);
                call.Do<void>(0x7885d4, &Panel::ListMemories);
                LogPanel(call);
            };
            list("without a window");
            Open(call, 3);
            LogPanel(call);
            call->mCurrentPage = 5;
            list("as many");
            call.Do<void>(0x78909b, &Panel::ShowDescription, 1u);
            LogPanel(call);
            list("with a callout");
            {
                difftest::NotCounted quiet;
                if (!call.world.remembered.empty()) call.world.remembered.pop_back();
                else call.world.remembered.assign(call.world.memories.begin(), call.world.memories.end());
            }
            list("another count");
            Fill(call);
            call.Do<void>(0x78909b, &Panel::ShowDescription, 0u);
            call->mVisibleCellCount = 0;
            list("no cells");
            call->mVisibleCellCount = 3;
            call.Do<void>(0x78909b, &Panel::ShowDescription, 0u);
            call.Face<void>(0x160, 4);
            LogPanel(call);
            call.world.RemoveGlobals();
            list("no globals");
        });
    }
}

DIFF_TEST(TSPanelMemories_Cells, 0x788fe5) // and 0x788396, 0x78856d
{
    MemoriesStands stands;
    Play<Panel, MemoriesWorld>(ctx, "cells", "cell1.button.SetOn", kAsItIs, [](PanelCalls &call) {
        Open(call, 3);
        call->mSelected = 3;
        const auto fill = [&call](Panel::GridCell &cell, uint32_t index) {
            Log("filled " + S(index) + " " + B(call.Slot<uint32_t>(27, &cell, index)));
        };
        for (const uint32_t index : {3u, 1u, 0u, 4u, 0xffffffffu}) fill(call->mCells[(index + 1) % 3], index);
        for (const Panel::GridCell &cell : call->mCells) {
            cRZAutoRefCount<cITSWinProcMemoryThumbnail> thumbnail;
            cell.mWinProc->QueryInterface(cITSWinProcMemoryThumbnail::kIid, thumbnail.AsPPVoid());
            Log("index " + N(thumbnail->GetIndex()) + " in " + NameOf(U(cell.mWindow.Get())));
        }
        call.Slot<void>(35, &call->mCells[1]);
        Panel::GridCell empty;
        fill(empty, 0);
        call.Slot<void>(35, &empty);
        Obj foreign("other"); // a cell with something else in it
        empty.mWinProc = foreign.As<cIGZWinProc>();
        empty.mWindow = call.world.outer.As<ifaces::cIGZWin>();
        fill(empty, 0);
        call.Slot<void>(35, &empty);
        empty.mWinProc = nullptr;
        Log("foreign " + N(foreign.refs));
    });
    const Variant variants[] = {
        {"no script", [](MemoriesWorld &w) { w.scriptsLoad = false; }},
        {"no report", [](MemoriesWorld &w) { w.scriptsReport = false; }},
        {"no window", [](MemoriesWorld &w) { w.makePanel = [] { return nullptr; }; }},
    };
    for (const auto &[what, tweak] : variants) {
        Play<Panel, MemoriesWorld>(ctx, what, "made false", tweak, [](PanelCalls &call) {
            Panel::GridCell cell;
            Log("made " + B(call.Slot<uint32_t>(28, static_cast<void *>(&call.world.window), &cell)));
            Log("window " + NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? ", procedure" : ""));
        });
    }
}

DIFF_TEST(TSPanelMemories_Callout, 0x78909b) // and 0x7884e0
{
    MemoriesStands stands;
    struct Case {
        const char *what;
        bool hasHeader, hasThumbnails, loads;
        uint32_t expanded;
    };
    const Case cases[] = {{"as it is", true, true, true, 0},   {"expanded", true, true, true, 1},
                          {"no header", false, true, true, 0}, {"no thumbnails", true, false, true, 0},
                          {"neither", false, false, true, 1},  {"no script", true, true, false, 0}};
    for (const Case &c : cases) {
        Play<Panel, MemoriesWorld>(ctx, c.what, c.loads ? "popup.Show in panel" : "popup.LoadWindow",
                                   [&c](MemoriesWorld &w) { w.popupLoads = c.loads; }, [&c](PanelCalls &call) {
            const auto show = [&call](uint32_t index) {
                Log("show " + S(index));
                call.Do<void>(0x78909b, &Panel::ShowDescription, index);
                LogPanel(call);
            };
            const auto hide = [&call] {
                Log("hide");
                call.Do<void>(0x7884e0, &Panel::HideDescription);
                LogPanel(call);
            };
            show(0); // without a window
            hide();
            Open(call, 3);
            for (int i = 0; i < 2; ++i) {
                difftest::NotCounted quiet;
                Win &header = call.world.AddWin(call.world.window, "header" + N(i), 0x90 + i);
                Win &thumbs = call.world.AddWin(call.world.window, "thumbs" + N(i), 0x92 + i);
                for (int side = 0; side < 4; ++side) {
                    header.screen[side] = 300 + side + 50 * i;
                    thumbs.screen[side] = 500 + side + 50 * i;
                }
                thumbs.width = 77 + i;
                if (c.hasHeader) call->mHeaderWin[i] = header.As<ifaces::cIGZWin>();
                if (c.hasThumbnails) call->mThumbArea[i] = thumbs.As<ifaces::cIGZWin>();
            }
            call->mExpanded = c.expanded;
            for (const uint32_t index : {1u, 2u, 3u, 4u, 0xffffffffu}) show(index);
            // A cell with nothing in it, and one beyond those that are shown.
            call->mCells.emplace_back();
            std::swap(call->mCells[0], call->mCells[3]);
            show(0);
            call->mMemories[1] = nullptr;
            show(1);
            hide();
            show(1);
            hide();
        });
    }
}

DIFF_TEST(TSPanelMemories_Messages, 0x7884a4) // and 0x789476
{
    MemoriesStands stands;
    for (const bool shown : kBools) {
        for (const bool outerShown : kBools) {
            Play<Panel, MemoriesWorld>(ctx, "messages", shown && outerShown ? "memories of sim" : "answer",
                                       [=](MemoriesWorld &w) { w.window.flags = shown, w.outer.flags = outerShown; },
                                       [](PanelCalls &call) {
                for (const uint32_t id : {3u, kMoodChanged + 1, kMoodChanged})
                    Log("answer " + X(id) + " " + B(call.Send(3, &call.world.window, id)));
                LogPanel(call);
            });
        }
    }
    Play<Panel, MemoriesWorld>(ctx, "commands", "mementos.ShowModal", kAsItIs, [](PanelCalls &call) {
        Open(call, 2);
        for (const uint32_t command : {kMemoryClicked, kClicked, kClicked + 1}) {
            for (const uint32_t what : {1u, 0x100du, 0x100cu, 0x100du}) {
                Log("command " + X(command) + " " + X(what));
                Log("answer " + B(call.Send(13, &call.world.window, WindowMessage::kCommand, command, what)));
                LogPanel(call);
            }
        }
    });
}

DIFF_TEST(TSPanelMemories_SubPanel, 0x788e06) // and the folded slots at +0x160
{
    MemoriesStands stands;
    Play<Panel, MemoriesWorld>(ctx, "sub-panel", "look0xb2", kAsItIs, [](PanelCalls &call) {
        {
            difftest::NotCounted quiet;
            call.world.AddLooks(call.world.window);
        }
        const auto all = [&call](const std::string &when) {
            Log(when);
            CallSubPanel(call, 0x160, [&call] { LogPanel(call); });
        };
        all("without a window");
        call.Face<void>(0x160, 14, static_cast<void *>(&call.world.window));
        all("with one");
        call.Face<void>(0x160, 14, static_cast<void *>(nullptr));
        all("without it again");
    });
}
