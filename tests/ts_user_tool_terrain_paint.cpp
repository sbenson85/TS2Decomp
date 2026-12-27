// Differential tests for the tool that paints the terrain (src/ts/cTSUserToolTerrainPaint.h, vtables 0xde9830 and 0xde9854)
// and for the parameters its brush reads. The tool, its services and what stands in for them:
// tests/user_tool_terrain_tool_fx.h.
//
// A test takes some steps with a tool (the slots the game calls), then the one it is about, then a few more, and compares
// everything the tool told the world and what it holds after each. What it does to a vertex, and its private steps, are seen
// through the strokes. Its records are the side's own (tests/ts_user_tool_undoable_terrain.cpp).
//
// Narrowings (docs/verification.md):
// 0x690658 narrowed: the catalogue has the tool's paint; 0x6906fc calls through it unchecked.
// 0x690658, 0x690797, 0x690867 and 0x690aad narrowed: the tool is initialised and not shut down since; 0x6906dd and 0x6908b9
//   call through the undo manager and the terrain unchecked, and 0x690ac5 divides by the vertices' step (+0xfc), which only Init sets.
// 0x6900dd narrowed: the tools' mask is loaded; 0x79bdb2 calls through it unchecked. It is one of the game's own images.
#include "user_tool_terrain_tool_fx.h"

#include "app/AppInit.h"
#include "rz/RZTextParse.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "ts/cTSUserToolTerrainPaint.h"
#include "ui/PaintToolStatics.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <list>

using namespace terraintoolfx;

#define PAINT_TOOL_TABLES(X)                                                                                                \
    X(TerrainPaintToolVt, "??_7cTSUserToolTerrainPaint@@6BcTSUserToolTerrainBrush@@@", 0xde9830)                            \
    X(TerrainPaintToolVt64, "??_7cTSUserToolTerrainPaint@@6BcTSUserToolGroundCursor@@@", 0xde9854)
VTFACES_TABLES(PAINT_TOOL_TABLES);

namespace {

using PaintTool = cTSUserToolTerrainPaint;
using Record = cTSUserToolUndoableTerrainPaint;
using Brush = cTSUserToolTerrainBrush;

const vtpair::Entry kPairs[] = {PAINT_TOOL_TABLES(TERRAINFX_PAIR)};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kTrials = 900;

// ---- the catalogue's paints ----

const char *const kPaintNames[] = {"grass", "sand", "dirt", "grass"}; // the last is another product of the first's name

struct Products {
    cTSProductTerrainPaint *paint[4];
    cTSProductTerrainSculptBrush *brush; // no paint
    int missing;                         // one the catalogue does not have, or -1
    bool noFloorManager;
};
Products gProducts;

void ResetProducts(Rng &rng)
{
    if (!gProducts.brush) {
        gProducts.brush = new cTSProductTerrainSculptBrush;
        gProducts.brush->AddRef();
        gProducts.brush->SetStringId("brush");
        for (int i = 0; i < 4; ++i) {
            gProducts.paint[i] = new cTSProductTerrainPaint;
            gProducts.paint[i]->AddRef();
            gProducts.paint[i]->SetStringId(kPaintNames[i]);
        }
    }
    for (cTSProductTerrainPaint *const paint : gProducts.paint) paint->SetPrice(rng.Below(3000));
    gProducts.missing = rng.Chance(6) ? int(rng.Below(3)) : -1;
    gProducts.noFloorManager = rng.Chance(8);

    static Table catalog = [] {
        Table table = FloorT().catalog;
        return table.On(50, [](Plain *, void *, const char *name) -> void * {
            Log("find paint '%s'", name);
            for (int i = 0; i < 3; ++i) {
                if (std::strcmp(name, kPaintNames[i]) == 0 && i != gProducts.missing) {
                    return static_cast<nTSCatalogProducts::cITSProductTerrainPaint *>(gProducts.paint[i]);
                }
            }
            return nullptr;
        });
    }();
    static Table scene = [] {
        Table table = FloorT().scene;
        return table.On(38, [](Plain *, void *) -> void * { return gProducts.noFloorManager ? nullptr : &F().floorManager; })
            .On(39, [](Plain *, void *) -> void * { return &G().scene; });
    }();
    F().catalog.vt = catalog.Slots();
    W().sceneSystem.vt = scene.Slots();
}
int PaintIndex(nTSCatalogProducts::cITSProductTerrainPaint *paint)
{
    int i = 0;
    while (i < 4 && paint != gProducts.paint[i]) ++i;
    return i;
}
void LogProducts()
{
    for (int i = 0; i < 4; ++i) {
        const uint32_t count = gProducts.paint[i]->AddRef() - 1;
        gProducts.paint[i]->Release();
        if (count != 1) Log("paint %d counted %u", i, count);
    }
    const uint32_t count = gProducts.brush->AddRef() - 1;
    gProducts.brush->Release();
    if (count != 1) Log("the brush counted %u", count);
}

// ---- what the paint tools share, and the files it is read from ----

struct ParameterFile {
    const char *path;
    bool exists;
    const char *strength, *interval; // null: the file does not say
};
struct Parameters {
    ParameterFile file[3];
    int count;
    const ParameterFile *open;
};
Parameters gParameters;

void ResetParameters(Rng &rng)
{
    static const char *const kPaths[] = {"first.ini", "second.ini", "third.ini"};
    static const char *const kStrengths[] = {"0.5", "0.25", "1.5", "0", nullptr};
    static const char *const kIntervals[] = {"50", "0x20", "250", "0", nullptr};
    gParameters.count = int(rng.Below(4));
    gParameters.open = nullptr;
    for (int i = 0; i < 3; ++i) {
        gParameters.file[i] = {kPaths[i], rng.Chance(75), rng.Pick(kStrengths), rng.Pick(kIntervals)};
    }
}

bool __cdecl StandOptionList(uint32_t option, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Log("options %#x %u %u %d", option, a, b, mask);
    auto &paths = *static_cast<std::list<GZString, GZServiceAllocator<GZString>> *>(list);
    for (int i = 0; i < gParameters.count; ++i) paths.emplace_back(gParameters.file[i].path);
    return true;
}
bool __cdecl StandPathExists(const cIGZString &path)
{
    const char *const name = const_cast<cIGZString &>(path).ToChar();
    Log("exists %s", name);
    for (const ParameterFile &file : gParameters.file) {
        if (std::strcmp(name, file.path) == 0) return file.exists;
    }
    return false;
}
void __fastcall StandSetPath(cRZIniFile *, void *, const cIGZString *path)
{
    const char *const name = const_cast<cIGZString *>(path)->ToChar();
    Log("reads %s", name);
    for (const ParameterFile &file : gParameters.file) {
        if (std::strcmp(name, file.path) == 0) gParameters.open = &file;
    }
}
bool __fastcall StandGetString(cRZIniFile *, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    const char *const name = const_cast<cIGZString *>(key)->ToChar();
    Log("asks [%s] %s", const_cast<cIGZString *>(section)->ToChar(), name);
    const char *const value = std::strcmp(name, "PaintBrushStrength") == 0 ? gParameters.open->strength
                              : std::strcmp(name, "PaintBrushApplicationInterval") == 0
                                  ? gParameters.open->interval
                                  : nullptr;
    if (value) out->FromChar(value);
    return value != nullptr;
}
double __cdecl StandParseDouble(const char *text) { return std::atof(text); }
uint32_t __cdecl StandParseNumber(const char *text) { return uint32_t(std::strtoul(text, nullptr, 0)); }

// The four words, given back afterwards.
struct Statics {
    Cell loaded{0x10dce78, *GameAddress<const void *>(0x10dce78)}, mask{0x10dce84, nullptr},
        strength{0x1026f78, *GameAddress<const void *>(0x1026f78)}, interval{0x1026f7c, *GameAddress<const void *>(0x1026f7c)};

    void Reset(Rng &rng, bool isLoaded)
    {
        ts2_rva_10dce78 = isLoaded;
        ts2_rva_10dce84 = isLoaded ? AsBuffer(G().mask) : nullptr;
        if (ts2_rva_10dce84) G().mask.count.Add();
        ts2_rva_1026f78 = float(1 + rng.Below(16)) * 0.0625f;
        ts2_rva_1026f7c = rng.Below(200);
    }
    void LogState()
    {
        Log("loaded %d mask %s strength %08x interval %u", ts2_rva_10dce78, Name(ts2_rva_10dce84).c_str(),
            Bits(ts2_rva_1026f78), ts2_rva_1026f7c);
    }
};

// ---- the tool ----

void *(__cdecl *gOriginalRecord)();

struct PaintServices : ToolServices {
    Statics statics;
    shape::StandIn loadImage{0x79c548, &LoadBrushImage, &StandLoadImage};
    shape::StandIn optionList{0x1d0c60, &appinit::GetAppOptionList, &StandOptionList};
    shape::StandIn pathExists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn setPath{0x9c6b06, IniCode(&cRZIniFile::SetPath), &StandSetPath};
    shape::StandIn getString{0x9c679f, IniCode(&cRZIniFile::GetString), &StandGetString};
    shape::StandIn parseDouble{0x1b1008, &rztext::ParseDouble, &StandParseDouble};
    shape::StandIn parseNumber{0x1b10f3, &StringKeyParser::ParseNumber, &StandParseNumber};

    explicit PaintServices(difftest::Context &ctx)
    {
        gOriginalRecord = ctx.Original<void *(__cdecl *)()>(0x6b9e09);
        gToolWorld.pushes = 0;
    }
    void Reset(Rng &rng)
    {
        ToolServices::Reset(rng);
        ResetProducts(rng);
        if (rng.Chance(45)) W().funds = int32_t(rng.Below(6));
        ResetParameters(rng);
        statics.Reset(rng, rng.Chance(75));
        gToolWorld.noImage = false; // see the narrowings
        gToolWorld.makeRecord = [](uint32_t classId) -> void * {
            if (classId != Record::kClassId) Die("record", std::to_string(classId).c_str());
            return gSide ? Record::Create() : gOriginalRecord();
        };
        gToolWorld.logRecord = [](cTSUserToolUndoable *record) { LogPaint(static_cast<Record *>(record)); };
    }

private:
    template <class Member> static void *IniCode(Member member)
    {
        return shape::VirtualMemberCode(member, static_cast<void *const *>(cRZIniFile::OwnVTable()));
    }
};

const char *ActionName(Brush::VertexAction action)
{
    if (!action) return "none";
    if (gSide) return action == &Brush::AddPaint ? "add" : action == &Brush::RemovePaint ? "remove" : "?";
    const void *code;
    std::memcpy(&code, &action, sizeof(code));
    // The original's calls through slots 5 and 6.
    return code == GameAddress<void>(0x2b5b00) ? "add" : code == GameAddress<void>(0x1a9f00) ? "remove" : "?";
}
void LogBrush(PaintTool *tool)
{
    const Brush::Brush &brush = tool->mBrush;
    Log("brush %d, %u a tile, %d %d %d %d, %s with %s", tool->mBrushInitialized, tool->mVerticesPerTile, tool->mMinVertexX,
        tool->mMinVertexY, tool->mMaxVertexX, tool->mMaxVertexY, ActionName(brush.mAction), Name(brush.mMask.Get()).c_str());
    Log("brush over %u strength %08x size %08x angle %08x at %s, was %s, sample %u, touched %s", brush.mThreshold,
        Bits(brush.mStrength), Bits(brush.mSize), Bits(brush.mAngle), Words(&brush.mPosition, 2).c_str(),
        Words(&brush.mLastPosition, 2).c_str(), brush.mSample, Words(&brush.mTouched, 4).c_str());
}
// But for the brush.
void LogToolState(PaintTool *tool)
{
    Log("tool %d paints %d removed %d can %d removing %u next %u tiles %s vertices %d %d, %u by %08x size %u layer %u last %s",
        tool->mInitialized, tool->mPainting, tool->mPaintRemoved, tool->mCanPaint, tool->mRemoving, tool->mNextTime,
        Words(&tool->mTiles, 4).c_str(), tool->mVerticesX, tool->mVerticesY, tool->mPaintVerticesPerTile,
        Bits(tool->mVertexStep), tool->mBrushSize, tool->mLayer, Words(&tool->mLastPos, 3).c_str());
    Log("tool holds %d %s %s %s", tool->mPaint ? PaintIndex(tool->mPaint.Get()) : -1, Name(tool->mWorld.Get()).c_str(),
        Name(tool->mTerrain.Get()).c_str(), Name(tool->mTimer.Get()).c_str());
    Log("base %u down %d valid %d flag %u", tool->mRefCount, tool->mButtonDown, tool->mHasValidPos, tool->mCursorOnLot);
    for (const uint32_t id : tool->mMessageIds) Log("listens to %#x", id);
    LogReports("tool errors", tool->mErrors);
    Log("error reported %d", tool->mErrorReported);
    if (tool->mRecord) LogPaint(tool->mRecord.Get());
}
void LogTool(PaintTool *tool)
{
    LogBrush(tool);
    LogToolState(tool);
}
// What the constructor leaves as the memory was.
void SettleFields(PaintTool *tool)
{
    tool->mTiles = {};
    tool->mVerticesX = tool->mVerticesY = 0;
    tool->mPaintVerticesPerTile = 0;
    tool->mVertexStep = 0.0f;
    tool->mLayer = 0;
}

struct MadePaintTool : MadeTool<PaintTool> {
    explicit MadePaintTool(difftest::Context &ctx) : MadeTool(ctx, 0x68fe53, 0x68ff5a) { SettleFields(Get()); }
};

enum Step { kMessage = 3, kInit = 4, kShutdown = 5, kCommand = 11, kTick = 13, kPaintRemoved = 14, kClassId = 15,
            kActivate = 38, kDeactivate = 49, kMove = 55, kPress = 56, kRelease = 57, kDrag = 58 };

struct Counts {
    uint64_t painted, unpainted, unpaid, reported, removed, gone, offTerrain, loads;
};
Counts gCounts;

void SendAnyMessage(MadePaintTool &tool, Rng &rng)
{
    if (rng.Chance(12)) {
        SendOtherMessage(tool);
    } else if (rng.Chance(45)) {
        SendMessage(tool, kMsgBrushSize, rng.Below(5), nullptr);
    } else if (rng.Chance(10)) {
        SendMessage(tool, 0x1234, rng.Below(5), nullptr);
    } else {
        const uint32_t which = rng.Below(8);
        cIGZUnknown *const product = which < 4   ? static_cast<cIGZUnknown *>(gProducts.paint[which])
                                     : which < 6 ? static_cast<cIGZUnknown *>(gProducts.paint[0])
                                     : which < 7 ? static_cast<cIGZUnknown *>(gProducts.brush)
                                                 : nullptr;
        Log("product %u goes", which);
        SendMessage(tool, kMsgProductRemoved, 0, product);
        gCounts.gone += tool->mPaintRemoved;
    }
}

// One of the tool's slots, as the game calls it.
void Run(MadePaintTool &tool, Rng &rng, Step step)
{
    static const char *const kNames[] = {"grass", "grass", "sand", "dirt", "marble"};
    // See the narrowings.
    if (!tool->mInitialized && (step == kPress || step == kTick || step == kDrag || step == kMove)) step = kInit;
    if (step == kPress && !tool->mPaint) step = kRelease;
    Log("step %d", step);
    gToolWorld.now += rng.Below(130);
    GroundCursorPos position = AnyPosition(rng, 12);
    const uint32_t word = rng.Next();
    // A press puts the first two back, so a stroke has to use what the brush and the tool hold.
    if (rng.Chance(25)) {
        tool->mBrush.mThreshold = uint8_t(rng.Below(256));
        tool->mBrush.mAngle = float(rng.Below(8)) * 0.25f;
        ++(rng.Chance(50) ? tool->mTiles.x0 : tool->mTiles.y0);
    }
    switch (step) {
    case kMessage: SendAnyMessage(tool, rng); break;
    case kInit:
        tool.GiveWindow();
        gCounts.loads += !tool->mInitialized && !ts2_rva_10dce78;
        gToolWorld.argument = rng.Pick(kNames);
        Log("answers %d", tool.Slot<bool>(kInit, &gToolWorld.variant));
        break;
    case kShutdown:
        Log("answers %d", tool.Slot<bool>(kShutdown));
        tool.GiveWindow();
        break;
    case kCommand: tool.Slot<void>(kCommand, (word << 16) | rng.Below(4)); break;
    case kTick: tool.Slot<void>(kTick); break;
    case kPaintRemoved: Log("answers %d", tool.Slot<bool>(kPaintRemoved)); break;
    case kClassId: Log("answers %#x", tool.Slot<uint32_t>(kClassId)); break;
    case kActivate:
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kActivate);
        break;
    case kDeactivate:
        tool->mHasValidPos = true;
        tool->mCursorOnLot = uint8_t(word & 1);
        tool.Slot<void>(kDeactivate);
        break;
    case kMove:
    case kPress:
    case kRelease:
    case kDrag: tool.Slot<void>(step, &position); break;
    }
    LogTool(tool.Get());
    if (step == kPress || step == kDrag || step == kTick) {
        ++(tool->HasTouched() ? gCounts.painted : gCounts.unpainted);
        gCounts.unpaid += !tool->mCanPaint;
        gCounts.reported += tool->mErrorReported;
        gCounts.removed += tool->mRemoving == 1 && tool->HasTouched();
        gCounts.offTerrain += position.level != 0;
    }
}
Step AnyStep(Rng &rng)
{
    static constexpr Step kSteps[] = {kMessage, kMessage, kInit,       kShutdown, kCommand, kCommand, kTick,
                                      kTick,    kActivate, kDeactivate, kMove,    kPress,   kPress,   kPress,
                                      kPress,   kRelease, kRelease,    kDrag,     kDrag,    kDrag,    kDrag};
    return rng.Pick(kSteps);
}

// The step after others, and a few more after it.
void CompareStep(difftest::Context &ctx, Step step)
{
    PaintServices services(ctx);
    gCounts = {};
    CompareSeeded(ctx, 400, kTrials, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadePaintTool tool(ctx);
            if (rng.Chance(90)) Run(tool, rng, kInit);
            if (rng.Chance(40)) Run(tool, rng, kCommand); // some strokes take paint off
            if (rng.Chance(50)) Run(tool, rng, kPress);
            for (uint32_t n = rng.Below(6); n; --n) Run(tool, rng, AnyStep(rng));
            Run(tool, rng, step);
            for (uint32_t n = rng.Below(4); n; --n) Run(tool, rng, AnyStep(rng));
            if (rng.Chance(70)) Run(tool, rng, kRelease);
        }
        services.statics.LogState();
        LogTerrain();
        LogProducts();
    });
    fuzz::RequireOccurred(ctx, "a stroke painted", gCounts.painted, 200);
    fuzz::RequireOccurred(ctx, "a stroke painted nothing", gCounts.unpainted, 50);
    fuzz::RequireOccurred(ctx, "a stroke could not be paid", gCounts.unpaid, 20);
    fuzz::RequireOccurred(ctx, "a vertex was not on the terrain", gCounts.reported, 50);
    fuzz::RequireOccurred(ctx, "a stroke took paint off", gCounts.removed, 20);
    fuzz::RequireOccurred(ctx, "the tool's paint was gone", gCounts.gone, 30);
    fuzz::RequireOccurred(ctx, "the cursor was off the ground", gCounts.offTerrain, 50);
    fuzz::RequireOccurred(ctx, "the tools' statics were loaded", gCounts.loads, 30);
    fuzz::RequireOccurred(ctx, "a record was pushed", gToolWorld.pushes, 25);
}

} // namespace

DIFF_TEST(TerrainPaintTool_Constructor, 0x68fe53)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        MadePaintTool tool(ctx);
        LogTool(tool.Get());
    });
}
DIFF_TEST(TerrainPaintTool_Create, 0x6903b0)
{
    CompareCreate<PaintTool>(ctx, 0x6903b0, [](PaintTool *tool) {
        SettleFields(tool);
        LogToolState(tool);
    });
}
// With a stroke going on or not.
DIFF_TEST(TerrainPaintTool_Destructor, 0x68ff5a)
{
    PaintServices services(ctx);
    CompareSeeded(ctx, 100, 300, [&](Rng &rng) {
        services.Reset(rng);
        {
            MadePaintTool tool(ctx);
            for (const Step step : {kInit, kPress, kRelease}) {
                if (rng.Chance(70)) Run(tool, rng, step);
            }
        }
        LogTerrain();
        LogProducts();
    });
}
DIFF_TEST(TerrainPaintTool_DeletingDestructor, 0x690032)
{
    CompareDeletingDestructor<PaintTool>(ctx, 0x6903b0, Through::Brush);
}
DIFF_TEST(TerrainPaintTool_DeletingDestructorThunk, 0x69002a)
{
    CompareDeletingDestructor<PaintTool>(ctx, 0x6903b0, Through::Tool);
}

DIFF_TEST(TerrainPaintTool_Message, 0x690228) { CompareStep(ctx, kMessage); }
DIFF_TEST(TerrainPaintTool_Init, 0x6903f6) { CompareStep(ctx, kInit); }
DIFF_TEST(TerrainPaintTool_Shutdown, 0x690dad) { CompareStep(ctx, kShutdown); }
DIFF_TEST(TerrainPaintTool_Command, 0x690e1b) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainPaintTool_Tick, 0x690867) { CompareStep(ctx, kTick); }
DIFF_TEST(TerrainPaintTool_PaintRemoved, 0x6903ac) { CompareStep(ctx, kPaintRemoved); }
DIFF_TEST(TerrainPaintTool_ClassId, 0x6903f0) { CompareStep(ctx, kClassId); }
DIFF_TEST(TerrainPaintTool_OnActivateTool, 0x690054) { CompareStep(ctx, kActivate); }
DIFF_TEST(TerrainPaintTool_OnDeactivateTool, 0x6901f4) { CompareStep(ctx, kDeactivate); }
DIFF_TEST(TerrainPaintTool_Move, 0x690aad) { CompareStep(ctx, kMove); }
DIFF_TEST(TerrainPaintTool_MoveThunk, 0x6907f6) { CompareStep(ctx, kMove); } // slot 55 of the tool's table
DIFF_TEST(TerrainPaintTool_Press, 0x690658) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainPaintTool_Release, 0x6907fe) { CompareStep(ctx, kRelease); }
DIFF_TEST(TerrainPaintTool_Drag, 0x690797) { CompareStep(ctx, kDrag); }

// What a stroke does to a vertex.
DIFF_TEST(TerrainPaintTool_AddPaint, 0x69087d) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainPaintTool_RemovePaint, 0x690a53) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainPaintTool_SetPosition, 0x690609) { CompareStep(ctx, kPress); }
DIFF_TEST(TerrainPaintTool_ReportError, 0x69007d) { CompareStep(ctx, kPress); }
// The steps of the slots.
DIFF_TEST(TerrainPaintTool_ResetErrors, 0x6901dd) { CompareStep(ctx, kDrag); }
DIFF_TEST(TerrainPaintTool_Paint, 0x6900dd) { CompareStep(ctx, kDrag); }
DIFF_TEST(TerrainPaintTool_UpdateAction, 0x690d29) { CompareStep(ctx, kCommand); }
DIFF_TEST(TerrainPaintTool_SetBrushSize, 0x690d41) { CompareStep(ctx, kMessage); }
DIFF_TEST(TerrainPaintTool_UpdateCursorEffect, 0x690e99) { CompareStep(ctx, kPress); }

// ==== the shared brush ====

DIFF_TEST(TerrainPaintTool_LoadStatics, 0x690e4e)
{
    const auto original = ctx.Original<bool(__cdecl *)()>(0x690e4e);
    PaintServices services(ctx);
    CompareSeeded(ctx, 50, 500, [&](Rng &rng) {
        services.Reset(rng);
        services.statics.Reset(rng, rng.Chance(20));
        gToolWorld.noImage = rng.Chance(20);
        for (int n = 0; n < 2; ++n) {
            Log("answers %d", gSide ? PaintTool::LoadStatics() : original());
            services.statics.LogState();
        }
    });
}
DIFF_TEST(TerrainPaintTool_LoadBrushParameters, 0x690b2f)
{
    const auto original = ctx.Original<void(__cdecl *)()>(0x690b2f);
    PaintServices services(ctx);
    uint64_t several = 0;
    CompareSeeded(ctx, 100, 1000, [&](Rng &rng) {
        services.Reset(rng);
        several += gParameters.count > 1 && gParameters.file[0].exists && gParameters.file[1].exists;
        const difftest::AllocationCounter allocations;
        if (gSide) PaintTool::LoadBrushParameters();
        else original();
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
        services.statics.LogState();
    });
    fuzz::RequireOccurred(ctx, "several files were read", several, 100);
}
