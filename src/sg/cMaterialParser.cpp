// nGZSceneGraph::cMaterialParser (lanes RH, 261202a): see sg/cMaterialParser.h.
#include "sg/cMaterialParser.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "gz/GraphicServices.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZPropertySet.h"
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZUnknown.h"
#include "sg/cMaterialDefinition.h"
#include "sg/MaterialParserFunctions.h"
#include "sg/cLODLevels.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cShaderInit.h"
#include "misc/UtilitiesB.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/SGResourceBlockers.h"
#include "sg/cStringPool.h"

#include <algorithm>
#include <cstring>
#include <new>
#include "ifaces/cGZFramework.h"

// The hooks' names for the compiler's constructor and destructor (see the header).
#pragma comment(linker, "/alternatename:_AN_cMaterialParser_Constructor=??0cMaterialParser@nGZSceneGraph@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cMaterialParser_Destructor=??1cMaterialParser@nGZSceneGraph@@UAE@XZ")

namespace nGZSceneGraph {

using nGZCommandParser::cBaseParser;

namespace {

// A list emptied: nothing happens to a list that already is (the original compares first; the storage is kept).
template <class V> void EmptyList(V &list)
{
    if (list.begin() != list.end()) list.clear();
}

// The strings' reset: size zero and a NUL first byte, the storage kept.
void EmptyText(std::string &text) { text.clear(); }

// The commands and functions Initialise registers, in the original's order (the game's vtables, which nothing else
// references: commands 0xe7a13c, 0xe7a19c, 0xe7a1d8, 0xe7a224, 0xe7a330, 0xe7bfac, 0xe7bff4, 0xe7b4e0, 0xe7bf74;
// functions 0xe7c030, 0xe7c12c, 0xe7c0c8, 0xe7c1c0, 0xe7c254, 0xe7c2bc, 0xe7c32c, 0xe7c3d0, 0xe7c444, 0xe7c4c4,
// 0xe7c52c, 0xe7c570, 0xe7c5d8, 0xe7c634, each face table 0x10 above). Ours are built in their place. A failed new
// registers null; nothing is counted before the parser takes it.
template <class Command> nGZCommandParser::cICommand *NewCommand() { return new (std::nothrow) Command; }

template <class Function> gzexpr::cIExpressionFunction *NewFunction()
{
    Function *const function = new (std::nothrow) Function;
    return function ? static_cast<gzexpr::cIExpressionFunction *>(function) : nullptr;
}

using NewCommandFn = nGZCommandParser::cICommand *(*)();
constexpr NewCommandFn kCommands[] = {
    NewCommand<cFlushMaterialsCommand>,
    NewCommand<cBindMaterialsCommand>,
    NewCommand<cEnableSoftwareVertexProgramsCommand>,
    NewCommand<cEnableShaderProgramDebuggingCommand>,
    NewCommand<cMaterialDefinitionCommand>,
    NewCommand<cDefaultStateCommand>,
    NewCommand<cDefaultMaterialCommand>,
    NewCommand<cShaderProgramCommand>,
    NewCommand<cMaterialCommand>,
};
using NewFunctionFn = gzexpr::cIExpressionFunction *(*)();
constexpr NewFunctionFn kFunctions[] = {
    NewFunction<cQueryIntegerDeviceCapFunction>,
    NewFunction<cQueryBooleanDeviceCapFunction>,
    NewFunction<cQueryAvailableVideoMemoryFunction>,
    NewFunction<cRSCNumLightsOfTypeFunction>,
    NewFunction<cRSCShapeHasBlendFunction>,
    NewFunction<cRSCHasVertexFormatElementFunction>,
    NewFunction<cRSCMaxBonesPerVertexFunction>,
    NewFunction<cRSCVertexFormatElementRangeFunction>,
    NewFunction<cRSCHasDeformationsFunction>,
    NewFunction<cRSCNumTransformsFunction>,
    NewFunction<cRSCNumPoseTransformsFunction>,
    NewFunction<cRSCNumMorphTargetsFunction>,
    NewFunction<cRSCViewerRenderTypeFunction>,
    NewFunction<cRSCIsEnabledFunction>,
};

// The cell of a name: the string pool's handle for the text (0xae87d0 with flag 0, 0xae88d0 with flag 1), the empty cell for no
// name.
struct NameCell : OwnedCell {
    NameCell(const char *name, uint32_t flag)
    {
        if (name) cell.Open(name, flag);
    }
};

// A list's order: by the name cell's handle, unsigned (std::equal_range over the list, as 0xacebc0).
struct PairLess {
    bool operator()(const CellPair &a, const OwnedCell &b) const { return a.first.cell.mValue < b.cell.mValue; }
    bool operator()(const OwnedCell &a, const CellPair &b) const { return a.cell.mValue < b.first.cell.mValue; }
};

// ---- what the material builders call ----

// The stand-in's data as the shader's Build reads it (cShader.h's view of cShaderInit.h's ShaderInitData).

constexpr uint32_t kStandInClass = 0x7c17ff25, kStandInIid = 0x5c17ff18;
constexpr uint32_t kShaderClass = 0xebfb3834, kShaderIid = 0xfc17e651;
constexpr uint32_t kSettingsClass = 0x0ac1887e, kSettingsIid = 0x4bb0d269;

const char *DefName(cIMaterialDefinition *definition) { return definition->GetMaterialName(); }

// The cell `target` set to the cell of `name` (0xae87d0, ours: OpenNameCell).
void AssignNameCell(OwnedCell &target, const char *name)
{
    ServiceCell cell;
    nGZSceneGraph::OpenNameCell(&cell, name);
    target.cell.Assign(&cell.mValue);
    cell.Close();
}

// The definition's resource group: the group of the resource key of slot 8's object (the whole key is written: 16 bytes).
uint32_t DefinitionGroup(cIMaterialDefinition *definition)
{
    cGZPersistResourceKey key;
    return definition->GetResourceConst()->CopyKeyTo(&key)->group;
}

// "verboseShaderValidation" from the settings service's property set (false when it has none); the set is released when
// the builder ends (ScopedRef::ReleaseObject, as the original).
struct VerboseSetting {
    ScopedRef set{nullptr};
    uint8_t value;
    VerboseSetting()
    {
        gz::AnyBoolean any(0);
        if (cIGZFrameWork *service = RZFramework())
            As<ifaces::cGZFramework>(service)->GetSystemService(kSettingsClass, kSettingsIid, &set.mObject);
        {
            GZServiceString key("verboseShaderValidation");
            As<cIGZPropertySetString>(set.mObject)->GetPropertyValue(&key, &any);
        }
        value = any.mValue;
    }
    VerboseSetting(const VerboseSetting &) = delete;
    VerboseSetting &operator=(const VerboseSetting &) = delete;
    ~VerboseSetting() { set.ReleaseObject(); }
};

// "create <name>()", the line that runs a material script.
std::string CreateLine(const char *name)
{
    std::string line("create ");
    line += name;
    line += "()";
    return line;
}

// The cell `cell`'s text (ServiceCell::GetText, 0xaeb800).
const char *CellText(const OwnedCell &cell) { return cell.cell.GetText(); }

// A list's cells set as the parser's variables (the value's text asked for first).
void SetCellVariables(cBaseParser &parser, const std::vector<CellPair> &cells)
{
    for (const CellPair &pair : cells) {
        const char *const value = CellText(pair.second);
        const char *const name = CellText(pair.first);
        parser.RunExpandedText(name, value);
    }
}

// The reason strings of BuildErrorShader (jump table 0xad12b0).
const char *ErrorScript(int32_t reason)
{
    switch (reason) {
    case 1: return "VisualizeValidationFailure";
    case 2: return "VisualizeUnknownMaterialNameError";
    case 3: return "VisualizeParseMaterialFailure";
    case 4: return "VisualizeInconsistentSupportedRenderShaderContexts";
    default: return nullptr;
    }
}

// The text a definition's script runs: its own, or the alias the alias map has for the material's name cell.
const char *ScriptText(const std::map<OwnedCell, OwnedCell, CellLess> &aliases, const OwnedCell &name, const char *text)
{
    const auto found = aliases.find(name.cell.mValue);
    return found != aliases.end() ? CellText(found->second) : text;
}

} // namespace

OwnedCell::OwnedCell(const OwnedCell &other)
{
    cell.mValue = other.cell.mValue;
    static_cast<cIStringPool *>(GetCachedObjectB())->AddRefHandle(cell.mValue);
}

OwnedCell &OwnedCell::operator=(const OwnedCell &other)
{
    cell.Assign(&other.cell.mValue);
    return *this;
}

// ---- construction and destruction ------------------------------------------------------------------------------------

cMaterialParser::cMaterialParser() = default;
cMaterialParser::~cMaterialParser() noexcept = default;

// ---- the bodies ------------------------------------------------------------------------------------------------------

bool cMaterialParser::Initialise(uint8_t caseSensitive)
{
    cBaseParser::Initialise(caseSensitive);
    SetVersionRange(1, 4);
    for (NewCommandFn make : kCommands) RegisterCommand(make());
    for (NewFunctionFn make : kFunctions) RegisterMetaCommand(make());
    return true;
}

void cMaterialParser::ResetBlocks()
{
    cBaseParser::ResetBlocks();
    mMaterialDefinition.Assign(nullptr);
    mAttributes.Assign(nullptr);
    mValidShader.Assign(nullptr);
    mShader.Assign(nullptr);
    mPixelProgram.Assign(nullptr);
    mDeformations = 0;
    mInShader = mInPass = mInStage = mInSampler = 0;
    mFixedFunctionPass = mHasPreprocessProgram = mHasVertexProgram = mHasPixelProgram = 0;
    mOptimize = 1;
    mShaderProgramDebugging = 0;
    mProgramTarget = 4;
    mCompileMethod = 4;
    mPassIndex = -1;
    mTextureStageCascade = -1;
    mSamplerCount = 0;
    EmptyList(mViewerRenderTypes);
    EmptyList(mLights);
    EmptyText(mCompileVersion);
    EmptyList(mSource);
    EmptyText(mDumpSourcePath);
    EmptyText(mDisassemblyPath);
    EmptyList(mOutputVertexFormat);
}

void cMaterialParser::ResetState()
{
    mBlock = 0;
    mAttributes.Assign(nullptr);
    mDeformations = 0;
    EmptyList(mViewerRenderTypes);
    EmptyList(mLights);
}

void cMaterialParser::EraseCell(const char *name)
{
    ServiceCell cell;
    nGZSceneGraph::OpenNameCell(&cell, name);
    const auto found = mAliases.find(cell.mValue);
    if (found != mAliases.end()) mAliases.erase(found);
    cell.Close();
}

std::vector<CellPair> &cMaterialParser::GroupCells(const char *group)
{
    if (!group) return mCells;
    NameCell key(group, 0);
    return mGroupCells[key];
}

void cMaterialParser::SetPair(const char *group, const char *name, const char *value)
{
    std::vector<CellPair> &cells = GroupCells(group);
    std::pair<std::vector<CellPair>::iterator, std::vector<CellPair>::iterator> range;
    {
        NameCell key(name, 1);
        range = std::equal_range(cells.begin(), cells.end(), static_cast<const OwnedCell &>(key), PairLess());
    }
    if (range.first == range.second) {
        NameCell newName(name, 1);
        NameCell newValue(value, 1);
        const CellPair pair{newName, newValue};
        cells.insert(range.first, pair);
    } else {
        NameCell newValue(value, 1);
        range.first->second = newValue;
    }
}

void cMaterialParser::RemovePair(const char *group, const char *name)
{
    std::vector<CellPair> &cells = GroupCells(group);
    if (!name) {
        cells.clear();
        return;
    }
    std::pair<std::vector<CellPair>::iterator, std::vector<CellPair>::iterator> range;
    {
        NameCell key(name, 1);
        range = std::equal_range(cells.begin(), cells.end(), static_cast<const OwnedCell &>(key), PairLess());
    }
    if (range.first != range.second) cells.erase(range.first);
}

void cMaterialParser::SetAlias(const char *from, const char *to)
{
    NameCell key(from, 0);
    OwnedCell target;
    target.cell.Open(to, 0);
    mAliases[key] = target;
}

bool cMaterialParser::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cIMaterialParser::kIID) {
        *out = static_cast<cIMaterialParser *>(this);
        AddRef();
        return true;
    }
    return cBaseParser::QueryInterface(iid, out);
}

// ---- the material builders ---------------------------------------------------------------------------------------------

MaterialDefinitionInfo *cMaterialParser::ParseDefinition(MaterialDefinitionInfo *out, cIMaterialDefinition *definition)
{
    mBlock = 1;
    AssignNameCell(mResourceName, DefName(definition));
    mDefinitionGroup = DefinitionGroup(definition);
    VerboseSetting verbose;
    mVerboseValidation = verbose.value;
    const char *const text = ScriptText(mAliases, mResourceName, definition->GetMaterialType());
    if (text) {
        try {
            PushNamespace(DefName(definition));
            RunExpandedText("currentMaterialName", DefName(definition));
            for (uint32_t i = 0; i < definition->CountProperties(); ++i) {
                MaterialPropertyText valueOut, nameOut;
                const MaterialPropertyText *const value = definition->GetProperty(&valueOut, i);
                const MaterialPropertyText *const name = definition->GetProperty(&nameOut, i);
                RunExpandedText(name->mName, value->mValue);
            }
            SetCellVariables(*this, mCells);
            const auto group = mGroupCells.find(mResourceName.cell.mValue);
            if (group != mGroupCells.end()) SetCellVariables(*this, group->second);
            RunLine(CreateLine(text).c_str());
            PopNamespace();
        } catch (const nGZCommandParser::cError &) {
        }
    }
    out->definition = mAttributes.Get();
    out->count1e0 = static_cast<uint32_t>(mViewerRenderTypes.size());
    out->list1e0 = mViewerRenderTypes.empty() ? nullptr : mViewerRenderTypes.data();
    out->count1ec = static_cast<uint32_t>(mLights.size());
    out->list1ec = mLights.empty() ? nullptr : mLights.data();
    out->deformations = mDeformations;
    return out;
}

uint32_t cMaterialParser::BuildShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data)
{
    *out = nullptr;
    const char *const text = ScriptText(mAliases, mResourceName, definition->GetMaterialType());
    if (!text) return 2;
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady()) {
        // No usable device: the framework's stand-in shader, set up for the context.
        // The original uses the stand-in unchecked (the framework always registers it); only the release is guarded.
        void *standInObject = nullptr;
        GZCOM()->GetClassObject(kStandInClass, kStandInIid, &standInObject);
        cShaderInit *const standIn = static_cast<cShaderInit *>(standInObject);
        GZCOM()->GetClassObject(kShaderClass, kShaderIid, out);
        static_cast<cShader *>(*out)->Build(device, standIn->GetData(), context, data, false);
        if (standIn) standIn->Release();
        return 0;
    }
    AssignNameCell(mResourceName, DefName(definition));
    mDefinitionGroup = DefinitionGroup(definition);
    mRenderShaderContext = context;
    mRenderShaderContextData = *data;
    VerboseSetting verbose;
    mVerboseValidation = verbose.value;
    std::string space(DefName(definition));
    space += ':';
    PurgeNamespace(space.c_str());
    uint32_t status;
    try {
        PushNamespace(DefName(definition));
        RunExpandedText("currentMaterialName", DefName(definition));
        const uint32_t count = definition->CountProperties();
        for (uint32_t i = 0; i < count; ++i) {
            MaterialPropertyText pair;
            definition->GetProperty(&pair, i);
            RunExpandedText(pair.mName, pair.mValue);
        }
        SetCellVariables(*this, mCells);
        const auto group = mGroupCells.find(mResourceName.cell.mValue);
        if (group != mGroupCells.end()) SetCellVariables(*this, group->second);
        mBlock = 2;
        mValidShader.Assign(nullptr);
        mShader.Assign(nullptr);
        RunLine(CreateLine(text).c_str());
        // Nothing validated: the fallback material's script when there is one.
        if (!mValidShader && !reinterpret_cast<const SGResourceBlockers::cInvalidDwordTag *>(&mDefaultMaterial)->IsInvalid()) {
            mBlock = 2;
            mValidShader.Assign(nullptr);
            mShader.Assign(nullptr);
            RunLine(CreateLine(CellText(mDefaultMaterial)).c_str());
        }
        if (mBlock == 6) {
            status = 1;
            mValidShader.Assign(nullptr);
            mShader.Assign(nullptr);
        } else {
            status = mValidShader ? 0 : 3;
        }
        PopNamespace();
    } catch (const nGZCommandParser::cError &) {
        status = 3;
    }
    PurgeNamespace(space.c_str());
    if (mValidShader) {
        *out = mValidShader.Get();
        mValidShader->AddRef();
    }
    mBlock = 0;
    mAttributes.Assign(nullptr);
    mValidShader.Assign(nullptr);
    mShader.Assign(nullptr);
    mRenderShaderContext = nullptr;
    mRenderShaderContextData = {};
    return status;
}

void cMaterialParser::BuildErrorShader(void **out, cIMaterialDefinition *definition, const ShaderBufferTable *context, const ShaderKey *data,
                                       int32_t reason)
{
    *out = nullptr;
    AssignNameCell(mResourceName, DefName(definition));
    mDefinitionGroup = DefinitionGroup(definition);
    mRenderShaderContext = context;
    mRenderShaderContextData = *data;
    mVerboseValidation = 0;
    std::string space(DefName(definition));
    space += ':';
    PurgeNamespace(space.c_str());
    const char *const script = ErrorScript(reason);
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (device && device->IsDeviceReady() && script) {
        try {
            PushNamespace(DefName(definition));
            RunExpandedText("currentMaterialName", DefName(definition));
            mBlock = 2;
            mValidShader.Assign(nullptr);
            mShader.Assign(nullptr);
            RunLine(CreateLine(script).c_str());
            PopNamespace();
        } catch (const nGZCommandParser::cError &) {
        }
    }
    PurgeNamespace(space.c_str());
    if (!mValidShader) {
        // Nothing built: the framework's stand-in shader for the context (the framework asked for before each slot is
        // emptied).
        cIGZCOM *const framework = GZCOM();
        void **const standIn = mShader.AsPPVoid();
        framework->GetClassObject(kStandInClass, kStandInIid, standIn);
        cIGZCOM *const framework2 = GZCOM();
        void **const shader = mValidShader.AsPPVoid();
        framework2->GetClassObject(kShaderClass, kShaderIid, shader);
        cShaderInit *const init = reinterpret_cast<cShaderInit *>(mShader.Get());
        cShader *const built = reinterpret_cast<cShader *>(mValidShader.Get());
        built->Build(device, init->GetData(), mRenderShaderContext, &mRenderShaderContextData, false);
    }
    // ORIGINAL-BUG: no test for a framework that made no shader (the AddRef goes through a null pointer).
    *out = mValidShader.Get();
    mValidShader->AddRef();
    mBlock = 0;
    mAttributes.Assign(nullptr);
    mValidShader.Assign(nullptr);
    mShader.Assign(nullptr);
    mRenderShaderContext = nullptr;
    mRenderShaderContextData = {};
}

} // namespace nGZSceneGraph
