// Differential tests for cTSMainToolbar's messages (src/ui/cTSMainToolbarMessages.size.cpp): 0x61b99c (DoMessage of the window
// manager's messages) and 0x61bc58 (DoMessage of the game's), and the pairs of the class's six vtables.
//
// The toolbar is a block of memory whose cITSMainToolbar face is a fake (ui_main_toolbar_fixture.h), and so is every service.
// Each case is one message, a real cRZMessage2Standard, with an id drawn from all it handles and data drawn for that id.
// Stood in for on both sides, each logged: the toolbar's own bodies with tests of their own (0x61acca, 0x6224f4, 0x62177d,
// 0x621f50, 0x6206fc), 0x691825 / 0x690e7a (static tables), 0x74376f and 0x743877 (resources), 0x742c1c (ElidePath), 0x743aef
// (JoinFullName), 0x1d0e90 (a table's text), 0xb39490 (the installed packs), the stopwatch (0x1c95cf, 0x1c9256, 0x1c95dd,
// 0x1c982b, 0x1c9842), 0x7731f6 and 0x7744da (the cheats, tests/ui_toolbar_cheats.cpp and tests/ui_build_mode_cheats.cpp) and
// the constructors of what the start makes (0x76b963, 0x7746ed, 0x774b40, 0x76cfc2, 0x775645; the event sink's 0x619413 is
// real on both sides).
//
// Not compared: 0x61bc58: how often a service is asked for and given back (0x61caf9 holds the settings for two reads, ours has a hold
// for each; the balance is compared). The XBreak checks at 0x61bc79, 0x61bd4d, 0x61d0de, 0x61d2eb and 0x61d66b, dropped by
// contract (docs/contracts/xbreak-drm.md), and so 0x61b99c's three messages that only answer them (0x61b9e6, 0x61bad5,
// 0x61bae0): they are sent with the checks' values in place, and have to do nothing.
// Narrowings: 0x61bc58: message 0xd1 starts with what the constructor leaves in +0xa0 and +0x127: with a settings service that
// lacks the two settings 0x61cb3b and 0x61cb84 write the same values again. The recorder's movie path has a drive (0x61d519
// goes on from it), as every path it makes: one without asks for the current directory. A language's name has its only space
// at the third character, or none: 0x61db30 loops for ever over any other.
#include "ui_main_toolbar_fixture.h"

#include "app/AppInit.h"
#include "gz/cFileParser.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ui/BuildModeCheats.h"
#include "ui/ToolbarCheats.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/ElidePath.h"
#include "ui/PaintToolStatics.h"
#include "ui/UINameText.h"
#include "ui/UIQueries.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcPIP.h"
#include "ui/cTSWinSceneGraph.h"

#include <list>

#define CONSTRUCTOR_NAME(Class)                                                                                         \
    extern "C" const uint8_t ts2test_##Class##_Constructor;                                                             \
    __pragma(comment(linker, "/alternatename:_ts2test_" #Class "_Constructor=??0" #Class "@@QAE@XZ"))
CONSTRUCTOR_NAME(cTSUserToolHandler)
CONSTRUCTOR_NAME(cTSUserToolUndoManager)
CONSTRUCTOR_NAME(cTSUIPauseIndicator)
CONSTRUCTOR_NAME(cTSWinProcPIP)
CONSTRUCTOR_NAME(cTSWinAnimationRecorder)

namespace toolbar_messages_test {

using namespace toolbar_fx;
using Layout = cTSMainToolbarLayout;

enum : unsigned {
    kFace, kFramework, kCommandLine, kSettings, kProperties, kPropertySet, kCanvas, kWindows, kMainWindow, kSimulator, kWorld,
    kScene, kGlobals, kObjects, kBridge, kPerson, kSim, kSimInfo, kGame, kNeighborhood, kServices, kAccelerators, kUndo, kTools,
    kTool, kIndicator, kLivePicture, kRecorder, kControlPanel, kPanelState, kNeighborhoodPanel, kLanguages, kCom, kPicture, kSound,
    kWindow, kFlag, kTable, kLastTable = kTable + 6, kOther, kRecorderFace, kFakeCount,
};
Wide gFakes[kFakeCount];
Wide &W(unsigned i) { return gFakes[i]; }

constexpr uint32_t kSimulatorCell = 0x10cc2ac, kWindowsCell = 0x10f51ac, kServicesCell = 0x10cc2a0, kWorldCell = 0x10cc45c,
                   kGameCell = 0x10cc2a8, kWinMgrCell = 0x10cc2e4, kSceneCell = 0x10cc460, kLanguageCell = 0x10f51c8,
                   kSoundCell = 0x10f51b4;

struct Draws {
    std::mt19937 rng;
    explicit Draws(uint32_t seed) : rng(seed * 2654435761u + 29) {}
    uint32_t operator()(uint32_t n) { return static_cast<uint32_t>(rng() % n); }
    Wide *Maybe(unsigned fake, uint32_t oneIn = 4) { return (*this)(oneIn) ? &W(fake) : nullptr; }
};

Block gToolbar;
uint32_t gBits; // what the stand-ins answer, by the case
using TickList = std::list<void *>;
TickList &Ticks() { return *reinterpret_cast<TickList *>(&gToolbar.bytes[0x80]); }

// ---- stand-ins ----

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
template <uint32_t Rva> void __cdecl StandPlain() { Ev(Rva); }
template <uint32_t Rva> void __fastcall StandSelf(void *self)
{
    Ev(Rva);
    Ev(Norm(P(self)));
}
template <uint32_t Rva> void __fastcall StandBool(void *self, void *, uint32_t on)
{
    StandSelf<Rva>(self);
    Ev(on & 0xff);
}
void __fastcall StandPieMenu(void *self, void *, uint32_t object, uint32_t other)
{
    StandSelf<0x621f50>(self);
    Ev(object);
    Ev(other);
}
bool __cdecl StandAccelerator(uint32_t id, void **out)
{
    Ev(0x74376f);
    Ev(id);
    return Wide::Hand(gBits >> (id & 7) & 1 ? &W(kTable + (id & 7) % 6) : nullptr, P(out)) & 1;
}
bool __cdecl StandImage(uint32_t id, uint32_t iid, void **out, uint32_t group)
{
    Ev(0x743877);
    Ev(id), Ev(iid), Ev(group);
    return Wide::Hand(gBits & 1 ? &W(kPicture) : nullptr, P(out)) & 1;
}
void __cdecl StandElide(cIGZString *path, uint32_t font, int32_t width)
{
    Ev(0x742c1c);
    LogText(path->ToChar());
    Ev(font), Ev(static_cast<uint32_t>(width));
}
const cRZString *__cdecl StandFullName(const cRZString *first, const cRZString *last)
{
    static const cRZString name("Full Name");
    Ev(0x743aef);
    LogText(first->ToChar());
    LogText(last->ToChar());
    return &name;
}
cTSString *__fastcall StandTableText(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group, uint32_t type)
{
    Ev(0x1d0e90);
    Ev(table), Ev(entry), Ev(group), Ev(type);
    char text[40];
    std::snprintf(text, sizeof(text), "text %x %x: %%s", table, entry);
    self->mString.Construct(text);
    return self;
}
uint32_t __cdecl StandOptionBits(uint32_t bits)
{
    Ev(0xb39490);
    Ev(bits);
    return gBits >> 5 & 1;
}
void __cdecl StandReset(cRZStopwatch *watch) { StandSelf<0x1c95dd>(watch); }
bool __fastcall StandRunning(void *) { return Ev(0x1c95cf), (gBits >> 6 & 1) != 0; }
uint32_t __fastcall StandElapsed(void *) { return Ev(0x1c9256), 999 + (gBits >> 7 & 3); }
void *__cdecl StandCom() { return &W(kCom); }

// Makes the object at `self` one whose every face calls the fake's slots.
template <uint32_t Rva, unsigned Fake> void *__fastcall StandConstructor(void *self)
{
    Ev(Rva);
    void *const *const table = W(Fake).table;
    for (unsigned i = 0; i < 4; ++i) static_cast<void *const **>(self)[i] = table;
    svcfx::AddRange(self, 0x10, 0x6e000000u | Fake << 8);
    return self;
}

struct StandIns {
    shape::StandIn simulator{0x20df9a, &GetCachedSimulator, &CellGetter<kSimulatorCell>};
    shape::StandIn services{0x20e031, &GetUIServiceManager, &CellGetter<kServicesCell>};
    shape::StandIn sound{0x9c5b7e, &GetCachedSoundProbe, &CellGetter<kSoundCell>};
    shape::StandIn languages{0x9c5a5d, &appinit::GetLanguageService, &CellGetter<kLanguageCell>};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCom};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn startLot{0x61acca, Layout::kStartLot, &StandSelf<0x61acca>};
    shape::StandIn indicator{0x6224f4, Layout::kUpdatePauseIndicator, &StandSelf<0x6224f4>};
    shape::StandIn livePictures{0x62177d, Layout::kSetLivePictures, &StandBool<0x62177d>};
    shape::StandIn levelView{0x6206fc, &Sys::SetLevelViewOverride, &StandBool<0x6206fc>};
    shape::StandIn pieMenu{0x621f50, Layout::kOpenPieMenu, &StandPieMenu};
    shape::StandIn water{0x691825, &ReleaseWaterStatics, &StandPlain<0x691825>};
    shape::StandIn terrain{0x690e7a, &ReleaseTerrainPaintStatics, &StandPlain<0x690e7a>};
    shape::StandIn toolbarCheats{0x7731f6, &toolbarcheats::RegisterCheats, &StandPlain<0x7731f6>};
    shape::StandIn buildCheats{0x7744da, &buildmodecheats::RegisterCheats, &StandPlain<0x7744da>};
    shape::StandIn accelerator{0x74376f, &LoadAcceleratorResource, &StandAccelerator};
    shape::StandIn image{0x743877, &ui_image::LoadUIImageResource, &StandImage};
    shape::StandIn elide{0x742c1c, &ui_text::ElidePath, &StandElide};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandFullName};
    using TableTextConstruct = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t);
    shape::StandIn tableText{0x1d0e90, static_cast<TableTextConstruct>(&cTSString::Construct), &StandTableText};
    shape::StandIn optionBits{0xb39490, &appinit::HasOptionBits, &StandOptionBits};
    shape::StandIn running{0x1c95cf, &cRZStopwatch::IsRunning, &StandRunning};
    shape::StandIn elapsed{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed};
    shape::CodePatch reset{0x1c95dd, shape::CodeOf(&StandSelf<0x1c95dd>)}; // a member there, a function in ours
    shape::CodePatch oursReset{shape::CodeOf(&nGZCommandParser::ResetStopwatch), shape::CodeOf(&StandReset)};
    shape::StandIn startWatch{0x1c982b, &cRZStopwatch::Start, &StandSelf<0x1c982b>};
    shape::StandIn stopWatch{0x1c9842, &cRZStopwatch::Stop, &StandSelf<0x1c9842>};
    shape::StandIn tools{0x76b963, &ts2test_cTSUserToolHandler_Constructor, &StandConstructor<0x76b963, kTools>};
    shape::StandIn undo{0x7746ed, &ts2test_cTSUserToolUndoManager_Constructor, &StandConstructor<0x7746ed, kUndo>};
    shape::StandIn pause{0x774b40, &ts2test_cTSUIPauseIndicator_Constructor, &StandConstructor<0x774b40, kIndicator>};
    shape::StandIn picture{0x76cfc2, &ts2test_cTSWinProcPIP_Constructor, &StandConstructor<0x76cfc2, kLivePicture>};
    shape::StandIn recorder{0x775645, &ts2test_cTSWinAnimationRecorder_Constructor, &StandConstructor<0x775645, kRecorder>};
};

// ---- the world ----

template <unsigned Slot> void Text(Wide &fake, const char *text)
{
    fake.On<Slot>("x", [text](uint32_t *a) { return At<cIGZString>(a[0])->FromChar(text), 1u; });
}
// The sink of the toolbar in hand: made by the code under test, so logged by whose it is.
uint32_t LogSink(uint32_t *a)
{
    uint32_t held;
    std::memcpy(&held, &gToolbar.bytes[0x98], 4);
    Ev(a[1] != 0 && a[1] == held);
    return 1;
}

void Build(Draws &draw)
{
    svcfx::ResetAll();
    svcfx::DeclareMessage(0x8ca297e2, "----");
    for (unsigned i = 0; i < kFakeCount; ++i) {
        W(i).Reset(i);
        svcfx::AddRange(&W(i), sizeof(Wide), 0x70000000u | i << 16);
    }
    gBits = draw.rng();

    Wide &face = W(kFace);
    gToolbar.Reset(face);
    svcfx::AddRange(&gToolbar, sizeof(gToolbar), 0x6d000000);
    face.On<4>("");
    face.On<16>("dbb");
    face.On<17>("bb");
    face.On<23>("", draw(14));
    face.On<25>("db");
    face.On<26>("", draw(9) - 3);
    face.On<27>("d");
    face.On<28>("", draw(5));
    face.On<29>("d");
    face.On<32>("b");
    face.On<36>("", P(&W(kTools)));
    face.On<39>("");
    face.On<42>("");
    face.On<47>("", P(draw.Maybe(kUndo)));
    face.On<51>("b");
    face.On<82>("SSddp");
    face.On<88>("", P(draw.Maybe(kNeighborhoodPanel)));

    UseAsFramework(W(kFramework), W(kCommandLine),
                   {{kSettingsIid, draw.Maybe(kSettings)}, {kPropertyManagerIid, &W(kProperties)}, {kCanvasIid, draw.Maybe(kCanvas)}});
    const uint32_t settings = draw.rng();
    W(kSettings).On<9>("ka", [settings](uint32_t *a) {
        const uint32_t two = settings >> KeyText(a[0]).size();
        if (two & 1) At<gz::AnyBoolean>(a[1])->mValue = two >> 1 & 1;
        return 0xff00u | (two & 1);
    });
    W(kProperties).Returns<3>(&W(kPropertySet));
    W(kProperties).On<4>("pdka", 1);
    W(kProperties).On<6>("p");
    W(kPropertySet).On<3>("ka", 1);
    W(kCanvas).On<8>("dxd", &LogSink);
    W(kCanvas).On<9>("dxd");

    W(kWindows).Returns<3>(&W(kMainWindow));
    W(kWindows).On<13>("pw");
    W(kMainWindow).On<19>("p", 1);
    W(kMainWindow).On<24>("d", 0x100u | draw(2));
    W(kSimulator).On<26>("", 0x700u | draw(2));
    W(kWorld).On<89>("", draw(5));
    W(kScene).On<19>("", draw(6) - 3);
    W(kScene).On<20>("", draw(6) - 1);
    W(kGlobals).Returns<26>(&W(kObjects));
    W(kGlobals).Returns<15>(draw.Maybe(kBridge));
    W(kObjects).On<37>("", 0x300u | draw(2));
    W(kObjects).Returns<39>(draw.Maybe(kPerson));
    W(kObjects).On<69>("", 0x300u | draw(2));
    W(kPerson).On<8>("", P(&W(kSim)));
    const uint32_t ages[] = {0, 1, 2, 3, 0xf, 0x10, 0x12, 0x13, 0x32, 0x33, 0xffff, 0x8000};
    const uint32_t age = ages[draw(12)], species = draw(6) == 5 ? 0xffffu : draw(5), youngAdult = draw(2) << draw(16);
    W(kPerson).On<10>("dd", [=](uint32_t *a) {
        return 0xabcd0000u | (a[0] == 0x3a ? age : a[0] == 0xba ? species : a[0] == 0xaf ? youngAdult : 0x7777u);
    });
    W(kPerson).On<19>("", draw(12) - 1);
    W(kPerson).On<36>("", 0x100u | draw(2));
    W(kSim).Returns<61>(&W(kSimInfo));
    Text<49>(W(kSimInfo), "First");
    Text<51>(W(kSimInfo), "Last");
    const uint32_t gameMode[] = {0xbea28c2, 0xabea28c7, 0x2c1805b0};
    W(kGame).On<5>("", gameMode[draw(3)]);
    W(kGame).Returns<6>(&W(kNeighborhood));
    W(kNeighborhood).On<18>("", draw(9));
    W(kServices).Returns<8>(draw.Maybe(kAccelerators));
    W(kAccelerators).On<5>("p");
    W(kUndo).On<5>("");
    W(kUndo).On<6>("");
    W(kUndo).On<8>("", 0x100u | draw(2));
    W(kUndo).On<9>("", 0x100u | draw(2));
    W(kTools).On<4>("");
    W(kTools).Returns<5>(draw.Maybe(kTool, 3));
    W(kTools).On<9>("");
    W(kTool).On<10>("md");
    W(kIndicator).On<3>("");
    W(kIndicator).On<4>("");
    W(kLivePicture).On<3>("");
    W(kLivePicture).On<4>("");
    W(kRecorder).On<28>("");
    W(kRecorder).On<79>("d");
    W(kRecorder).On<83>("db");
    W(kRecorder).On<85>("");
    W(kRecorder).On<86>("", 0x100u | draw(2));
    W(kRecorder).On<173>("");
    static const char *const kMovies[] = {"C:\\Movies\\Sims\\movie_1.avi", "D:/a/b/c.d/movie", "E:\\x.avi"};
    static cRZString movie;
    movie.FromChar(kMovies[draw(3)]);
    W(kRecorder).FaceAt(0xf8, W(kRecorderFace)); // cITSWinAnimationRecorder
    W(kRecorderFace).On<3>("", P(static_cast<cIGZString *>(&movie)));
    W(kControlPanel).On<3>("w");
    W(kPanelState).On<9>("");
    W(kNeighborhoodPanel).On<4>("d");
    W(kLanguages).On<16>("xd", [text = draw(2) ? "US English" : draw(2) ? "French" : "UK English"](uint32_t *a) {
        return At<cIGZString>(a[0])->FromChar(text), 1u;
    });
    W(kCom).On<3>("ddx", [](uint32_t *a) { return Wide::Hand(&W(kOther), a[2]); });

    *GameAddress<void *>(kFrameworkCell) = &W(kFramework);
    *GameAddress<void *>(kSimulatorCell) = draw.Maybe(kSimulator);
    *GameAddress<void *>(kServicesCell) = draw.Maybe(kServices);
    *GameAddress<void *>(kWindowsCell) = &W(kWindows);
    *GameAddress<void *>(kWinMgrCell) = &W(kWindows);
    *GameAddress<void *>(kWorldCell) = &W(kWorld);
    *GameAddress<void *>(kSceneCell) = &W(kScene);
    *GameAddress<void *>(kGameCell) = &W(kGame);
    *GameAddress<void *>(kLanguageCell) = &W(kLanguages);
    *GameAddress<void *>(kSoundCell) = draw.Maybe(kSound);
    *GameAddress<void *>(svcfx::kAppCell) = &W(kGlobals);

    new (&Ticks()) TickList;
    for (uint32_t i = draw(4); i; --i) Ticks().push_back(&W(kOther)), ++W(kOther).refs;
    gToolbar.Put(0x4c, draw(3) == 0 ? 1 + draw(3) : 0);
    gToolbar.Put(0x58, draw(3) ? 2 : draw(13));
    gToolbar.Put(0x78, draw.Maybe(kControlPanel));
    gToolbar.Put(0x90, &W(kTools));
    gToolbar.Put(0xbc, draw.Maybe(kRecorder, 3));
    gToolbar.Put(0xe4, draw.Maybe(kPanelState));
    for (const uint32_t flag : {0x30u, 0x31u, 0x32u, 0x70u, 0x7cu, 0x9eu, 0x9cu, 0xa0u, 0xa9u, 0x125u, 0x127u, 0x128u})
        gToolbar.bytes[flag] = static_cast<uint8_t>(draw(2));
}

// The start and the stop: nothing there yet, or all of it.
void Stopped()
{
    gToolbar.Put(0x90, 0u);
    gToolbar.bytes[0xa0] = 0;
    gToolbar.bytes[0x127] = 1;
}
void Started(Draws &draw)
{
    gToolbar.Put(0x48, &W(kBridge));
    gToolbar.Put(0x8c, draw.Maybe(kOther));
    gToolbar.Put(0x90, draw.Maybe(kTools));
    gToolbar.Put(0x94, draw.Maybe(kUndo));
    gToolbar.Put(0x98, draw.Maybe(kOther));
    gToolbar.Put(0xb8, draw.Maybe(kIndicator));
    gToolbar.Put(0xdc, draw.Maybe(kLivePicture));
    gToolbar.Put(0xe0, draw.Maybe(kNeighborhoodPanel));
    for (unsigned i = 0; i < 7; ++i) gToolbar.Put(0xe8 + 4 * i, draw.Maybe(kTable + i));
}

constexpr uint32_t kMessages[] = {
    0x86,       0x93,       0x93,       0x93,       0x96,       0x98,       0xb5,       0xb7,       0xc0,       0xcc,
    0xd1,       0xd2,       0xd5,       0xdd,       0xde,       0xdf,       0xe3,       0x0ca297f4, 0x6ca297fc, 0x0ccf2ce5,
    0x0ccf2ce5, 0x0dab45a0, 0xcdafda21, 0x0dd96f8f, 0x0e9dd622, 0x4b46aebf, 0x4ca29b60, 0x4cb22952, 0x4d6543b0, 0x62ba7b44,
    0x6ca29b13, 0x6ca29b2d, 0x6ca29b91, 0x6da7796c, 0x8e9dce8e, 0x8e9dce8e, 0x8e9dce8e, 0x8e9dce8e, 0xac646794, 0xcbccdece,
    0xd25c46dd, 0xed5059d3, 0x11abd5ff, 0x4be8ab8e, 0x7284197d, 0x8bd69098, 0x8e00d3c9, 0x8e9dde80, 0xadd6f987, 0xcbf4911f,
    0xcc02e7a2, 0xec02e7a7, 0xec02e7ac, 0,
};
bool IsSetting(uint32_t id)
{
    for (const uint32_t setting : {0x11abd5ffu, 0x4be8ab8eu, 0x7284197du, 0x8bd69098u, 0x8e00d3c9u, 0xadd6f987u, 0xcbf4911fu,
                                   0xcc02e7a2u, 0xec02e7a7u, 0xec02e7acu})
        if (setting == id) return true;
    return false;
}

const char *const kConditions[] = {"currentNeighborhoodType", "epInstalled", "language", "mode", "MODE", "other"};
const char *const kValues[] = {"primary", "University", "downtown", "suburb", "vacation", "EP5",     "SP17",       "EP",     "E",
                               "USEnglish", "US English", "French", "CAS",    "LiveM",    "Buy",     "Build",      "Album",  "Options",
                               "Neighborhood", "Trip", "Cinematic", "Reward", "Painting", "ABCD",    ""};

// The data of one message.
struct MessageData {
    gz::AnyBoolean value{0};
    cRZString name, text;
    void *out = nullptr;
    MessageData() { name.AddRef(), text.AddRef(); }

    void Fill(cRZMessage2Standard &message, uint32_t id, Draws &draw)
    {
        message.SetType(id);
        if (IsSetting(id)) {
            value.mValue = static_cast<uint8_t>(draw(2));
            if (draw(6)) message.SetVoid2(&value);
            // 0x61d7ab and 0x61d8d7 read the values of 0x8bd69098 and 0xcbf4911f without asking whether there is one.
            else if (id == 0x8e00d3c9 && draw(2)) message.SetVoid2(&value), message.SetVoid2(nullptr);
            return;
        }
        if (id == 0x62ba7b44) {
            if (draw(4)) message.SetData1(draw(1000));
            if (draw(4)) message.SetVoid2(&out);
            return;
        }
        if (id == 0x8e9dce8e) {
            name.FromChar(kConditions[draw(6)]);
            text.FromChar(kValues[draw(sizeof(kValues) / sizeof(kValues[0]))]);
            if (draw(12)) message.SetString(&name);
            if (draw(12)) message.SetIGZUnknown(&text);
            else if (draw(2)) message.SetIGZUnknown(As<cIGZUnknown>(&W(kOther)));
            W(kOther).On<0>("dx");
            return;
        }
        if (id == 0x0e9dd622) {
            if (draw(5)) message.SetIGZUnknown(As<cIGZUnknown>(&W(kWindow)));
            W(kWindow).Queries(draw(3) ? 0x22ba0121 : 1, &W(kFlag));
            return;
        }
        const auto word = [&] { return draw(3) == 0 ? draw(3) : draw(2) ? draw(8) - 4 : draw.rng(); };
        if (draw(5)) message.SetData1(word());
        if (draw(3)) message.SetData2(word());
        if (draw(3)) message.SetData3(word());
    }
};

// The services' cells get back what they held.
void HoldCells(svcfx::Globals &globals)
{
    for (const uint32_t cell : {kFrameworkCell, kSimulatorCell, kWindowsCell, kServicesCell, kWorldCell, kGameCell, kWinMgrCell,
                                kSceneCell, kLanguageCell, kSoundCell, svcfx::kAppCell})
        globals.SetWord(cell, *GameAddress<uint32_t>(cell));
}

} // namespace toolbar_messages_test

using namespace toolbar_messages_test;

DIFF_TEST(MainToolbar_DoMessage2, 0x61bc58)
{
    char flag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    HoldCells(globals);
    StandIns standIns;
    for (uint32_t seed = 1; seed <= 12000; ++seed) {
        Blob results[2];
        uint32_t id = 0;
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Build(draw);
            id = kMessages[seed % (sizeof(kMessages) / 4)];
            if (id == 0) id = draw(3) ? 0x80 + draw(0x80) : draw.rng(); // most of these are nobody's
            if (id == 0xd1) Stopped();
            if (id == 0x4d6543b0) gToolbar.Put(0xbc, &W(kRecorder));
            if (id == 0xd2) Started(draw);
            if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d message %08x\n", seed, side, id);

            Blob &b = results[side];
            {
                MessageData data;
                cRZMessage2Standard message;
                message.AddRef();
                data.Fill(message, id, draw);
                Wide &refusing = W(kOther);
                void *argument = static_cast<cIGZMessage2 *>(&message);
                if (draw(200) == 0) argument = nullptr;
                else if (draw(200) == 0 && id != 0x8e9dce8e) refusing.On<0>("dx"), argument = &refusing;
                uint32_t handled;
                if (side == 1)
                    handled = gToolbar.Ours().cTSMainToolbar::DoMessage(argument);
                else
                    handled = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x61bc58)(&gToolbar.bytes[0x24], argument);
                b.push_back(handled & 0xff);
                b.push_back(message.HasData1());
                b.push_back(message.GetData1());
                b.push_back(static_cast<uint32_t>(message.mRefCount));
                b.push_back(static_cast<uint32_t>(data.name.mRefCount));
                b.push_back(static_cast<uint32_t>(data.text.mRefCount));
                b.push_back(Norm(P(data.out)));
            }
            uint32_t sink;
            std::memcpy(&sink, &gToolbar.bytes[0x98], 4);
            if (id == 0xd1 && sink) { // the event sink: the class's own test looks at the rest
                b.push_back(At<const uint32_t>(sink)[1]);
                b.push_back(Norm(At<const uint32_t>(sink)[2]));
                ::operator delete(At(sink));
                gToolbar.Put(0x98, 0u);
            }
            b.push_back(static_cast<uint32_t>(Ticks().size()));
            for (void *const window : Ticks()) b.push_back(Norm(P(window)));
            Ticks().~TickList();
            gToolbar.Log(b);
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "DoMessage2", seed)) {
            ctx.Fail("  message %08x", id);
            break;
        }
    }
}

DIFF_TEST(MainToolbar_DoMessage, 0x61b99c)
{
    svcfx::Globals globals;
    HoldCells(globals);
    // What the two XBreak checks find in a game whose probes are set.
    static uint32_t probes[2][4];
    probes[0][2] = 0xc5, probes[1][3] = 0x14;
    globals.SetWord(0x101ede4, P(probes[0]));
    globals.SetWord(0x101ee44, P(probes[1]));
    for (uint32_t cell = 0x10de58c; cell <= 0x10de598; cell += 4) globals.SetWord(cell, cell ^ 0x5a5a5a5a);
    StandIns standIns;
    for (uint32_t seed = 1; seed <= 1500; ++seed) {
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            Draws draw(seed);
            Build(draw);
            W(kSound).On<11>("ddddd");
            W(kWindow).On<82>("d", 0x100u | draw(2));
            W(kWindow).On<126>("dx", [answer = draw.Maybe(kFlag, 2)](uint32_t *a) { return Wide::Hand(answer, a[1]); });
            W(kFlag).On<11>("x", [bits = draw.rng()](uint32_t *a) {
                if (bits & 1) *At<uint8_t>(a[0]) = bits >> 1 & 1;
                return bits & 1;
            });
            constexpr uint32_t kIds[] = {0x62ba7b42, 0x62ba7b43, 0x8ecc276b, 0xaecc2782, 0xcecc27a8, 0x62ba7b41, 0x62ba7b44};
            cGZMessage message{};
            message.mId = kIds[draw(7)];
            message.mObject = draw(6) ? static_cast<void *>(&W(kWindow)) : nullptr;
            uint32_t handled;
            if (side == 1)
                handled = gToolbar.Ours().cTSMainToolbar::DoMessage(&message);
            else
                handled = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x61b99c)(&gToolbar.bytes[0x20], &message);
            Ticks().~TickList();
            Blob &b = results[side];
            b.push_back(handled & 0xff);
            gToolbar.Put(0x80, 0u), gToolbar.Put(0x84, 0u);
            gToolbar.Log(b);
            for (const Wide &fake : gFakes) b.push_back(static_cast<uint32_t>(fake.refs));
            Finish(b);
        }
        if (!svcfx::Same(ctx, results[0], results[1], "DoMessage", seed)) break;
    }
}
