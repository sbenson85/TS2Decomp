// cTSUIServiceManager (lane KM; UI setup completed lane 261219ah): the whole class in the standalone shape
// (src/ui/cTSUIServiceManager.h). Built for size (/O1).
#include "ui/cTSUIServiceManager.h"

#include "app/AppInit.h"         // GetAppOptionList
#include "app/AppServices2.h"    // DirectoryExists
#include "gz/cGZAny.h"           // GZString, gz::AnyBoolean
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cGZScriptTerp.h"    // cGZScriptVocab, cIGZScriptVocab
#include "gz/cGZWinCtrlMgr.h"    // cIGZWinCtrlMgr
#include "gz/cGZWinProcMgr.h"    // cIGZWinProcMgr
#include "gz/cIGZBuffer.h"       // cIGZBuffer
#include "gz/cIGZCOM.h"
#include "gz/cIGZFontSys.h"      // cIGZFontSys
#include "gz/cIGZPersistBufferResource.h" // cIGZPersistBufferResource
#include "gz/cRZCursor.h"        // cRZCursor, cRZCursorManager
#include "ifaces/cGZScriptTerp.h"
#include "ifaces/cIGZFont.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cIGZUIScriptService.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cIGZWinToolTipMgr.h"
#include "misc/HexParse.h"       // hexparse::ParseHex32
#include "misc/UtilitiesC.h"       // ServiceQueryHolder
#include "rz/MiscHelpersB.h"       // GetCachedServiceObjectB
#include "rz/RZAutoRef.h"          // RZAutoRef
#include "rz/RZFrameworkHelpers.h" // RZUnknownSlot
#include "rz/RZMessageServer.h"
#include "rz/RZTextParse.h"      // rztext::SplitText, rztext::ParseDouble
#include "rz/ServiceGetters.h"     // QueryServiceInto, kPersistResourceManagerService/Iid
#include "rz/Singleton_20ddfb.h"   // RZFramework, ScopedRef
#include "rz/StaticGetters.h"      // GZCOM
#include "rz/StringKeyParser.h"  // StringKeyParser::ParseNumber, rzstring::LowerCase
#include "rz/cRZFile.h"            // cRZFile::PathExists
#include "rz/cRZFileName.h"        // cRZFileName
#include "rz/cRZIniFile.h"         // cRZIniFile
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"   // PersistHasAppOption
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIScriptServiceRefs.h" // AcquireUIScriptService
#include "ui/cTSWinAnimationRecorder.h" // CachedFontSys (ts2_rva_10f51c0)

#include <algorithm>
#include <cstdlib>
#include <list>

namespace {

using GZDirectoryList = std::list<GZString, GZServiceAllocator<GZString>>;

constexpr uint32_t kWinMgrServiceId = 0xc2c2eb0f, kWinMgrIid = 0x22c2eb1f;
constexpr uint32_t kViewServiceId = 0xfb6372ee, kViewServiceIid = 0x5b637209;
constexpr uint32_t kSettingsServiceId = 0x0ac1887e, kSettingsServiceIid = 0x4bb0d269;
constexpr uint32_t kFontSysServiceId = 0x20673960, kFontSysServiceIid = 0x673960;
constexpr uint32_t kWinProcMgrServiceId = 0x17aa3541, kWinProcMgrServiceIid = 0x47aa34da;
constexpr uint32_t kGraphicSystemServiceId = 0xc416025c, kGraphicSystemIid = 0x73283c;
constexpr uint32_t kUseFontColor = 0x08000000u;

constexpr uint32_t kStyleBold = 0x1u;
constexpr uint32_t kStyleItalic = 0x2u;
constexpr uint32_t kStyleUnderline = 0x4u;
constexpr uint32_t kStyleStrikeout = 0x8u;
constexpr uint32_t kStyleShadow = 0x10u;

constexpr uint32_t kOptionCursors = 0xcbe74f30;
constexpr uint32_t kOptionFontStyles = 0xec4f2a83;
constexpr uint32_t kUIResourceType = 0x856ddbac;
constexpr uint32_t kUIResourceGroup = 0x499db772;
constexpr uint32_t kColorKeyId = 0x08963f6c;
constexpr uint32_t kDebugGrayColorId = 0x62e56a2b;
constexpr uint8_t kDebugGray = 0xa0;
constexpr uint32_t kDefaultFontId = 0x68963c4c;
constexpr uint32_t kDebugFontCopyId = 0x17a63892;
constexpr uint32_t kToolTipFontId = 0xa85f1a83;
constexpr uint32_t kMainWindowClassId = 0x57aa295e;
constexpr uint32_t kMainWindowIid = 0x22ba0121;
constexpr uint32_t kMainWindowId = 0x47a799ae;

struct UIPersistKey {
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    uint32_t reserved;
};

struct ColorEntry {
    uint32_t id;
    uint8_t r, g, b;
};

constexpr ColorEntry kDefaultColors[] = {
    {0xbb5b2ec6, 0x7c, 0x90, 0xff},
    {0xbb5b2ec7, 0xa8, 0xb4, 0xff},
    {0x08963f6c, 0xff, 0x00, 0xff},
    {0x68963f6f, 0xda, 0xdd, 0xff},
    {0xc8963f7a, 0xff, 0xff, 0xff},
    {0xa8963fb2, 0xff, 0xff, 0xff},
    {0x88963fb4, 0x1a, 0x20, 0x6b},
    {0x28963fbc, 0xff, 0xff, 0xff},
    {0x08963fb9, 0xa0, 0xa0, 0xa0},
    {0xa8963fad, 0x7f, 0x88, 0xff},
    {0x08963faf, 0xff, 0xf2, 0xff},
    {0x44440000, 0x00, 0x00, 0x52},
    {0x44440001, 0xc3, 0xcd, 0xcd},
};

struct FallbackStringEntry {
    uint32_t id;
    const char *text;
};

constexpr FallbackStringEntry kFallbackStrings[] = {
    {0x5377be31, "..."},
    {0x53018146, "Abort"},
    {0x53018147, "Cancel"},
    {0x53018148, "Ignore"},
    {0x53018149, "No"},
    {0x5301814a, "Ok"},
    {0x5301814b, "Retry"},
    {0x5301814c, "Yes"},
};

struct ImageEntry {
    uint32_t instance;
    bool applyColorKey;
    uint32_t imageId;
};

constexpr ImageEntry kDefaultImages[] = {
    {0x1001, false, 0xe2b14588},
    {0x1000, false, 0xe2b14589},
    {0x1003, false, 0xe8963ec7},
    {0x1002, false, 0xe8963ef1},
    {0x1004, true, 0xc8963ef6},
    {0x1005, false, 0xa8963ef3},
    {0x1006, false, 0x48963eee},
    {0x1007, false, 0x68963ed8},
    {0x1009, false, 0x88963ec1},
    {0x1008, false, 0xa8963ec4},
    {0x100b, false, 0x28963ecb},
    {0x100c, false, 0x11110002},
};

struct CursorEntry {
    uint32_t id;
    const char *name;
};

constexpr CursorEntry kDefaultCursors[] = {
    {0x01, "arrow"},             {0x0f, "hourglass"},        {0x03, "edit"},
    {0x12, "finger"},            {0x15, "simsdelete"},       {0x16, "simslevel"},
    {0x17, "simslower"},         {0x19, "simsmove"},         {0x1a, "simsplace"},
    {0x18, "simsraise"},         {0x1b, "simsrotate"},       {0x1c, "simsrotatenw"},
    {0x1d, "simsrotatene"},      {0x1e, "simsrotatesw"},     {0x1f, "simsrotatese"},
    {0x20, "left"},              {0x21, "right"},            {0x22, "up"},
    {0x23, "down"},              {0x24, "upright"},          {0x25, "upleft"},
    {0x26, "downright"},         {0x27, "downleft"},         {0x28, "explore"},
    {0x29, "deadexpl"},          {0x2a, "pan"},              {0x2c, "liveperson"},
    {0x2b, "livenothing"},       {0x2d, "liveobjectavail"},  {0x2e, "liveobjectunavail"},
    {0x2f, "addpts"},            {0x30, "movein"},           {0x31, "bulldoze"},
    {0x32, "evictFamily"},       {0x33, "Cursor_EvictStudents"}, {0x34, "moveLotToCatalog"},
    {0x35, "taxi"},              {0x36, "simsflip"},         {0x37, "removepts"},
    {0x38, "eyedropperTool"},    {0x39, "designTool"},       {0x3a, "railingtool"},
    {0x3b, "forsale"},           {0x3c, "Sledgehammer"},     {0x3d, "roof_cursor"},
};

void *MessageServer() { return GetCachedMessageServer(); }

// 0x1c85f3: true if an absolute file exists, or if a non-absolute resolved path exists as a directory (0x1c858d).
bool CursorFileExists(cRZFileName &fileName)
{
    if (fileName.IsAbsoluteFile()) return fileName.Exists();
    cRZString fullPath;
    fileName.GetFullPath(&fullPath);
    return as2::DirectoryExists(&fullPath);
}

void TryLoadCursor(RZUnknownSlot &out, const std::string &path)
{
    cRZString pathStr;
    pathStr.mString = path;
    cRZFileName fileName(pathStr);
    if (!CursorFileExists(fileName)) return;
    cRZString fullPath;
    fileName.GetFullPath(&fullPath);
    cRZCursor *const cursor = new cRZCursor(*fullPath.AsInterface());
    out.Assign(static_cast<cIGZCursor *>(cursor));
}

std::list<UIServiceRef>::iterator FindService(std::list<UIServiceRef> &list, cIGZUnknown *service)
{
    return std::find_if(list.begin(), list.end(), [service](const UIServiceRef &held) { return held.Get() == service; });
}

RZUnknownSlot &ToolTipCell()
{
    return *reinterpret_cast<RZUnknownSlot *>(&ts2_rva_10de488);
}

uint32_t ConvertRGBToNativeColor(ifaces::cIGZGraphicSystem *gfx, uint8_t r, uint8_t g, uint8_t b)
{
    return gfx->ConvertRGBToNative(r, g, b);
}

void AcquireGraphicSystem(ScopedRef &gfx)
{
    if (cIGZFrameWork *const fw = RZFramework()) {
        fw->GetSystemService(kGraphicSystemServiceId, kGraphicSystemIid, &gfx.mObject);
    }
}

} // namespace

// ---- service getter wrappers (0x18ae10, 0x1cbaf3, 0x20db1f, 0x20dbfd, 0x20e05c) ----

ScopedRef *__fastcall AcquireViewService(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(kViewServiceId, kViewServiceIid, &ref->mObject);
    return ref;
}

ScopedRef *__fastcall AcquireSettingsService(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(kSettingsServiceId, kSettingsServiceIid, &ref->mObject);
    return ref;
}

ScopedRef *__fastcall AcquireFontSysService(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(kFontSysServiceId, kFontSysServiceIid, &ref->mObject);
    return ref;
}

ScopedRef *__fastcall AcquireWinProcMgrService(ScopedRef *ref)
{
    ref->mObject = nullptr;
    if (cIGZFrameWork *const fw = RZFramework()) fw->GetSystemService(kWinProcMgrServiceId, kWinProcMgrServiceIid, &ref->mObject);
    return ref;
}

cIGZWinCtrlMgr *__cdecl GetCachedWinCtrlMgr()
{
    if (!ts2_rva_10cc2e0) {
        ServiceQueryHolder holder;
        holder.QueryWithIdsC();
        ts2_rva_10cc2e0 = holder.mObject;
        holder.ReleaseObject();
    }
    return static_cast<cIGZWinCtrlMgr *>(ts2_rva_10cc2e0);
}

// 0x9c59ad: cached cIGZFontSys getter sharing ts2_rva_10f51c0 with cTSWinAnimationRecorder.
cIGZFontSys *__cdecl GetCachedFontSysService()
{
    auto *&cache = cTSWinAnimationRecorder::CachedFontSys();
    if (!cache) {
        RZAutoRef ref{nullptr};
        AcquireFontSysService(reinterpret_cast<ScopedRef *>(&ref));
        cache = static_cast<winrec_detail::cIGZFontSysRecorder *>(ref.mObject);
        ref.ReleaseObject();
    }
    return reinterpret_cast<cIGZFontSys *>(cache);
}

// 0xb824b0: parses "<families>,<size>,<opt1|opt2|...>,<hexStyleId>" into a cIGZFont* and *outStyleId.
cIGZFont *__cdecl ParseFontStyleDefinition(const cRZString *definition, uint32_t *outStyleId)
{
    cIGZFontSys *const fontSys = GetCachedFontSysService();
    if (!fontSys) return nullptr;

    int32_t quality = 0;
    float gamma = 0.0f;
    float sharpness = 0.0f;
    float xScale = 1.0f;
    float yScale = 1.0f;
    uint32_t fgColor = 0;
    uint32_t bgColor = 0;
    int32_t charSpacing = 0;
    int32_t lineSpacing = 0;
    uint32_t styleFlags = 0;
    bool hasColor = false;
    bool isPrivate = false;

    cRZString parts[4];
    uint32_t partCount = 4;
    rztext::SplitText(definition->mString.c_str(), static_cast<uint32_t>(definition->mString.size()), ',', parts,
                      &partCount);
    const uint32_t fontSize = StringKeyParser::ParseNumber(parts[1].mString.c_str());

    cRZString options[12];
    uint32_t optionCount = 12;
    rztext::SplitText(parts[2].mString.c_str(), static_cast<uint32_t>(parts[2].mString.size()), '|', options,
                      &optionCount);

    for (uint32_t i = 0; i < optionCount; ++i) {
        cRZString key(options[i]);
        cRZString value;
        const int32_t eqPos = key.Find("=", 0, true);
        if (eqPos > 0) {
            value.mString.assign(key.mString, static_cast<size_t>(eqPos + 1), std::string::npos);
            key.mString.erase(static_cast<size_t>(eqPos));
        }
        rzstring::LowerCase(key);

        if (key.mString == "bold") {
            styleFlags |= kStyleBold;
        } else if (key.mString == "italic") {
            styleFlags |= kStyleItalic;
        } else if (key.mString == "under" || key.mString == "underline") {
            styleFlags |= kStyleUnderline;
        } else if (key.mString == "strike" || key.mString == "strikethrough") {
            styleFlags |= kStyleStrikeout;
        } else if (key.mString == "shadow") {
            styleFlags |= kStyleShadow;
        } else if (key.mString == "aa") {
            if (value.mString == "none") {
                quality = 1;
            } else if (value.mString == "color") {
                quality = 2;
            } else if (value.mString == "bg" || value.mString == "background") {
                quality = 3;
            }
        } else if (key.mString == "color" || key.mString == "bgcolor") {
            cRZString rgb[3];
            uint32_t rgbCount = 3;
            rztext::SplitText(value.mString.c_str(), static_cast<uint32_t>(value.mString.size()), ',', rgb, &rgbCount);
            const int r = rgb[0].Strlen() != 0 ? std::atoi(rgb[0].ToChar()) : 0;
            const int g = rgb[1].Strlen() != 0 ? std::atoi(rgb[1].ToChar()) : 0;
            const int b = rgb[2].Strlen() != 0 ? std::atoi(rgb[2].ToChar()) : 0;
            ScopedRef gfx{nullptr};
            AcquireGraphicSystem(gfx);
            const uint32_t native = ConvertRGBToNativeColor(static_cast<ifaces::cIGZGraphicSystem *>(gfx.mObject),
                                                            static_cast<uint8_t>(r), static_cast<uint8_t>(g),
                                                            static_cast<uint8_t>(b));
            if (key.mString == "color") {
                fgColor = native;
            } else {
                bgColor = native;
            }
            gfx.ReleaseObject();
            hasColor = true;
        } else if (key.mString == "gamma") {
            if (value.Strlen() != 0) gamma = static_cast<float>(rztext::ParseDouble(value.ToChar()));
        } else if (key.mString == "sharpness") {
            if (value.Strlen() != 0) sharpness = static_cast<float>(rztext::ParseDouble(value.ToChar()));
        } else if (key.mString == "xscale") {
            if (value.Strlen() != 0) xScale = static_cast<float>(rztext::ParseDouble(value.ToChar()));
        } else if (key.mString == "yscale") {
            if (value.Strlen() != 0) yScale = static_cast<float>(rztext::ParseDouble(value.ToChar()));
        } else if (key.mString == "linespacing") {
            if (value.Strlen() != 0) lineSpacing = std::atoi(value.ToChar());
        } else if (key.mString == "charspacing") {
            if (value.Strlen() != 0) charSpacing = std::atoi(value.ToChar());
        } else if (key.mString == "private") {
            isPrivate = true;
        }
    }

    *outStyleId = hexparse::ParseHex32(parts[3].mString.c_str());
    cRZString familyCopy(parts[0]);
    cIGZFont *const font = fontSys->FindFont(familyCopy.AsInterface(), 0, fontSize, styleFlags, !isPrivate);
    if (font && GetCachedServiceObjectB()) {
        if (quality != 0) font->SetQuality(static_cast<uint32_t>(quality));
        if (hasColor) {
            font->SetColours(fgColor, bgColor);
        } else {
            ScopedRef gfx{nullptr};
            AcquireGraphicSystem(gfx);
            font->SetColours(
                ConvertRGBToNativeColor(static_cast<ifaces::cIGZGraphicSystem *>(gfx.mObject), 0, 0, 0), kUseFontColor);
            gfx.ReleaseObject();
        }
        if (gamma != 0.0f) font->SetGamma(gamma);
        if (sharpness != 0.0f) font->SetContrast(sharpness);
        if (xScale != 1.0f || yScale != 1.0f) font->SetScale(xScale, yScale);
        if (charSpacing != 0 || lineSpacing != 0) font->SetSpacing(charSpacing, lineSpacing);
    }
    return font;
}

// ---- cTSUIServiceManager ----

cTSUIServiceManager::cTSUIServiceManager() : rz::cRZSystemService(kServiceId, kPriority)
{
    mMessageTypes.insert(kMsgAppInit);
    mMessageTypes.insert(kMsgAppShutdown);
    mMessageTypes.insert(kMsgD03ffba0);
}

// The message types, the held services (last first), the tick list, the service part.
cTSUIServiceManager::~cTSUIServiceManager() noexcept {}

cITSUIServiceManager *__cdecl cTSUIServiceManager::Create() { return new cTSUIServiceManager; }

bool cTSUIServiceManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUIServiceManager::kIid) {
        *out = static_cast<cITSUIServiceManager *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

bool cTSUIServiceManager::Init()
{
    RZFramework()->AddToTick(static_cast<rz::cRZSystemService *>(this));
    mMessageTypes.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

bool cTSUIServiceManager::Shutdown()
{
    mMessageTypes.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    RZFramework()->RemoveFromTick(static_cast<rz::cRZSystemService *>(this));
    return true;
}

bool cTSUIServiceManager::OnTick(uint32_t counter)
{
    for (const UIServiceRef &service : mTickServices) static_cast<cITSUIService *>(service.Get())->OnTick(counter);
    return true;
}

bool cTSUIServiceManager::AddTickService(cIGZUnknown *service)
{
    if (FindService(mTickServices, service) != mTickServices.end()) return false;
    const UIServiceRef held(service); // the argument held around the append, as the original
    mTickServices.push_back(held);
    return true;
}

bool cTSUIServiceManager::RemoveTickService(cIGZUnknown *service)
{
    const auto it = FindService(mTickServices, service);
    if (it == mTickServices.end()) return false;
    mTickServices.erase(it);
    return true;
}

bool cTSUIServiceManager::InitService(uint32_t classId, uint32_t iid, void **out)
{
    UIServiceRef service;
    cIGZCOM *const com = GZCOM();
    // The original tests the low byte of the result.
    if (!static_cast<uint8_t>(com->GetClassObject(classId, kUIServiceIid, service.AsPPVoid()))) return false;
    if (!static_cast<cITSUIService *>(service.Get())->Init()) return false;
    mTickServices.push_back(service);
    return service->QueryInterface(iid, out);
}

void cTSUIServiceManager::ReleaseCell10de488()
{
    RZUnknownSlot &cell = ToolTipCell();
    if (!cell.mObject) return;
    As<ifaces::cIGZWinToolTipMgr>(cell.mObject)->Shutdown();
    cell.Assign(nullptr);
}

// 0x73f91c: loads a UI image buffer resource into the control manager, optionally applying colour key 0x08963f6c.
bool __cdecl cTSUIServiceManager::LoadControlImage(ifaces::cIGZPersistResourceManager *resMgr, uint32_t group,
                                                   uint32_t instance, bool applyColorKey, cIGZWinCtrlMgr *winCtrlMgr,
                                                   uint32_t imageId, uint32_t, uint32_t, uint32_t)
{
    if (!resMgr || !winCtrlMgr) return false;
    bool loaded = false;
    const UIPersistKey key{kUIResourceType, group, instance, 0};
    void *rawResource = nullptr;
    if (resMgr->GetResource(&key, cIGZPersistBufferResource::kIid, &rawResource, 0, 0)) {
        auto *const resource = static_cast<cIGZPersistBufferResource *>(rawResource);
        void *rawBuffer = nullptr;
        if (resource->QueryBuffer(cIGZBuffer::kIid, &rawBuffer)) {
            auto *const buffer = static_cast<cIGZBuffer *>(rawBuffer);
            if (applyColorKey) {
                uint8_t r = 0, g = 0, b = 0;
                winCtrlMgr->GetColorRGB(kColorKeyId, &r, &g, &b);
                buffer->SetTransparency(buffer->ConvertRGBValueToNative(r, g, b));
            }
            winCtrlMgr->SetImage(imageId, buffer);
            loaded = true;
        }
        if (rawBuffer) static_cast<cIGZBuffer *>(rawBuffer)->Release();
    }
    if (rawResource) static_cast<cIGZPersistBufferResource *>(rawResource)->Release();
    return loaded;
}

// 0x7408f4: loads font styles, seeds default UI colours, and sets fallback dialog button strings.
void cTSUIServiceManager::SetUpUIControls()
{
    ServiceQueryHolder ctrlMgr;
    ctrlMgr.QueryWithIdsC();
    ScopedRef fileSys{nullptr};
    fileSys.AcquireFileSystemRef();
    RZAutoRef resMgr{nullptr};
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(&resMgr.mObject);
    LoadFontStyles();
    auto *const controls = static_cast<cIGZWinCtrlMgr *>(ctrlMgr.mObject);
    for (const ColorEntry &c : kDefaultColors) controls->SetColor(c.id, c.r, c.g, c.b);
    for (const FallbackStringEntry &entry : kFallbackStrings) {
        cRZString *const str = new cRZString;
        if (str) str->mString = entry.text;
        controls->SetUnidentified8C(entry.id, str ? str->AsInterface() : nullptr);
    }
    resMgr.ReleaseObject();
    fileSys.ReleaseObject();
    ctrlMgr.ReleaseObject();
}

// 0x7406c1: configures the default debug font alias and loads the 12 built-in UI images.
bool __stdcall cTSUIServiceManager::SetUpFontsAndImages(cIGZWinCtrlMgr *winCtrlMgr)
{
    if (!winCtrlMgr) return false;
    winCtrlMgr->SetColor(kDebugGrayColorId, kDebugGray, kDebugGray, kDebugGray);
    winCtrlMgr->SetFont(kDebugFontCopyId, winCtrlMgr->GetFont(kDefaultFontId));
    if (cIGZUnknown *const font = winCtrlMgr->GetFont(kDefaultFontId)) {
        cRZString family;
        As<ifaces::cIGZFont>(font)->GetFamily(family.AsInterface());
        RZAutoRef fontSys{nullptr};
        AcquireFontSysService(reinterpret_cast<ScopedRef *>(&fontSys));
        cRZString alias;
        alias.mString = "DebugFont";
        static_cast<cIGZFontSys *>(fontSys.mObject)->AddAlias(family.AsInterface(), alias.AsInterface());
        fontSys.ReleaseObject();
    }
    RZAutoRef resMgr{nullptr};
    QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(&resMgr.mObject);
    auto *const resources = static_cast<ifaces::cIGZPersistResourceManager *>(resMgr.mObject);
    for (const ImageEntry &img : kDefaultImages) {
        LoadControlImage(resources, kUIResourceGroup, img.instance, img.applyColorKey, winCtrlMgr, img.imageId, 0, 0, 0);
    }
    resMgr.ReleaseObject();
    return true;
}

// 0x740c99: replaces the main window via the window-procedure manager and shows it.
bool __cdecl cTSUIServiceManager::SetUpMainWindow()
{
    RZAutoRef viewSvc{nullptr};
    AcquireViewService(reinterpret_cast<ScopedRef *>(&viewSvc));
    bool ok = false;
    if (viewSvc.mObject) {
        ServiceQueryHolder winMgr;
        winMgr.QueryWithIdsA();
        if (winMgr.mObject) {
            ScopedRef procMgr{nullptr};
            AcquireWinProcMgrService(&procMgr);
            if (procMgr.mObject) {
                void *rawWindow = nullptr;
                if (static_cast<cIGZWinProcMgr *>(procMgr.mObject)
                        ->CreateProcForDefaultWindow(kMainWindowClassId, kMainWindowIid, &rawWindow)) {
                    auto *const window = static_cast<ifaces::cIGZWin *>(rawWindow);
                    window->SetID(kMainWindowId);
                    auto *const oldMain = static_cast<ifaces::cIGZWin *>(As<ifaces::cIGZWinMgr>(winMgr.mObject)->GetMainWindow());
                    oldMain->Teardown();
                    As<ifaces::cIGZWinMgr>(winMgr.mObject)->SetMainWindow(window);
                }
                if (rawWindow) static_cast<ifaces::cIGZWin *>(rawWindow)->Release();
            }
            auto *const mainWindow = static_cast<ifaces::cIGZWin *>(As<ifaces::cIGZWinMgr>(winMgr.mObject)->GetMainWindow());
            mainWindow->SetVisible(1);
            ok = true;
            procMgr.ReleaseObject();
        }
        winMgr.ReleaseObject();
    }
    viewSvc.ReleaseObject();
    return ok;
}

// 0x7436b1: creates and initialises the global tooltip manager (cTSToolTipManager, 0x80 bytes) at 0x10de488.
void __cdecl cTSUIServiceManager::SetUpToolTipManager()
{
    RZUnknownSlot &cell = ToolTipCell();
    if (cell.mObject) return;
    cIGZUnknown *const tipMgr = new cTSToolTipManager();
    if (!cell.Assign(tipMgr)->mObject) return;
    cIGZWinCtrlMgr *const ctrlMgr = GetCachedWinCtrlMgr();
    cIGZUnknown *font = nullptr;
    if (ctrlMgr) {
        font = ctrlMgr->GetFont(kToolTipFontId);
        if (!font) font = ctrlMgr->GetFont(kDefaultFontId);
    }
    As<ifaces::cIGZWinToolTipMgr>(cell.mObject)->Init(reinterpret_cast<ifaces::cIGZFont *>(font), 4, 2);
}

// 0x73fbc4: loads `<dir><name><suffix>.ani` or `.cur`, falling back to `<dir><name>.cur`, and replaces cursorId.
void __cdecl cTSUIServiceManager::LoadCursorFile(cRZCursorManager *cursorMgr, uint32_t cursorId, const cRZString &dir,
                                                 const char *name, const char *suffix)
{
    RZUnknownSlot cursor{nullptr};
    if (suffix) {
        std::string stem = name;
        stem.append(suffix);
        TryLoadCursor(cursor, dir.mString + stem + ".ani");
        if (!cursor.mObject) TryLoadCursor(cursor, dir.mString + stem + ".cur");
    }
    if (!cursor.mObject) {
        TryLoadCursor(cursor, dir.mString + name + ".cur");
    }
    if (cursor.mObject) {
        cursorMgr->RemoveCursor(cursorId);
        cursorMgr->AddCursor(static_cast<cIGZCursor *>(cursor.mObject), cursorId);
        static_cast<cIGZUnknown *>(cursor.mObject)->Release();
    }
}

// 0x73ffae: reads the Cursor bit-depth option ("_8" vs "_1") and loads all 45 standard cursors from configured dirs.
void __cdecl cTSUIServiceManager::LoadCursors()
{
    ScopedRef settings{nullptr};
    AcquireSettingsService(&settings);
    gz::AnyBoolean highColor(1);
    GZString cursorKey("Cursor");
    As<ifaces::cIGZPropertySetString>(settings.mObject)->GetPropertyValue(&cursorKey, &highColor);
    const char *const suffix = highColor.mValue ? "_8" : "_1";
    ServiceQueryHolder winMgr;
    winMgr.QueryWithIdsA();
    auto *const cursorMgr = static_cast<cRZCursorManager *>(As<ifaces::cIGZWinMgr>(winMgr.mObject)->GetCursorManager());
    GZDirectoryList dirs;
    appinit::GetAppOptionList(kOptionCursors, &dirs, 1, 0, -1);
    for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
        cRZString dir;
        dir.mString = it->c_str();
        for (const CursorEntry &cursor : kDefaultCursors) {
            LoadCursorFile(cursorMgr, cursor.id, dir, cursor.name, suffix);
        }
    }
    winMgr.ReleaseObject();
    settings.ReleaseObject();
}

// 0x73faea: cRZIniFile::ForEachKey callback for [Font Aliases].
void __cdecl cTSUIServiceManager::FontAliasCallback(const cIGZString *key, const cIGZString *value, void *)
{
    AddFontAlias(key, value);
}

// 0x73facf: registers a font alias (value -> key) with the cached font system.
void __stdcall cTSUIServiceManager::AddFontAlias(const cIGZString *key, const cIGZString *value)
{
    if (cIGZFontSys *const fontSys = GetCachedFontSysService()) fontSys->AddAlias(value, key);
}

// 0x73fbb2: cRZIniFile::ForEachKey callback for [Font Styles].
void __cdecl cTSUIServiceManager::FontStyleCallback(const cIGZString *key, const cIGZString *value, void *)
{
    AddFontStyleEntry(key, value);
}

// 0x73fafc: parses one [Font Styles] entry via ParseFontStyleDefinition (0xb824b0) and installs it.
void __stdcall cTSUIServiceManager::AddFontStyleEntry(const cIGZString *key, const cIGZString *value)
{
    uint32_t styleId = 0;
    cIGZFont *const font = ParseFontStyleDefinition(static_cast<const cRZString *>(value), &styleId);
    if (!font) return;
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())) {
        ctrlMgr->SetFont(styleId, font);
        cRZString *const nameStr = new cRZString;
        if (nameStr) nameStr->mString = static_cast<const cRZString *>(key)->mString;
        ctrlMgr->SetUnidentifiedAC(styleId, nameStr ? nameStr->AsInterface() : nullptr);
        if (ts2_rva_10de470) static_cast<cIGZScriptVocab *>(ts2_rva_10de470)->AddId(*key, styleId);
    }
    font->Release();
}

// 0x740422: loads font directories, FontStyle.ini aliases, and font styles (exposing style IDs to UI scripts).
void cTSUIServiceManager::LoadFontStyles()
{
    RZAutoRef fontSysRef{nullptr};
    AcquireFontSysService(reinterpret_cast<ScopedRef *>(&fontSysRef));
    if (!fontSysRef.mObject) return;
    auto *const fontSys = static_cast<cIGZFontSys *>(fontSysRef.mObject);
    fontSys->SetEncoding(0xfffffffeu);
    fontSys->SetQuality(3);
    uint8_t firstPass = 1;
    cRZString iniPath;
    for (;;) {
        GZDirectoryList dirs;
        appinit::GetAppOptionList(kOptionFontStyles, &dirs, 1, firstPass, -1);
        for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
            cRZString dir;
            dir.mString = it->c_str();
            fontSys->AddFontDirectory(dir.AsInterface());
            cRZString candidate;
            candidate.mString = dir.mString;
            candidate.mString.append("FontStyle.ini", 13);
            if (cRZFile::PathExists(*candidate.AsInterface())) iniPath.mString = candidate.mString;
        }
        firstPass ^= 1;
        if (firstPass != 0) break;
        if (!PersistHasAppOption(kOptionFontStyles)) break;
    }
    cRZIniFile ini;
    ini.SetPath(*iniPath.AsInterface());
    cRZString aliasesSection;
    aliasesSection.mString = "Font Aliases";
    ini.ForEachKey(*aliasesSection.AsInterface(), &FontAliasCallback, this);
    ScopedRef uiScript{nullptr};
    AcquireUIScriptService(&uiScript);
    if (auto *const scriptNode = static_cast<ifaces::cGZScriptTerp *>(As<ifaces::cIGZUIScriptService>(uiScript.mObject)->GetScriptNode())) {
        if (GZCOM()->GetClassObject(cGZScriptVocab::kClassId, cIGZScriptVocab::kIID, &ts2_rva_10de470)) {
            scriptNode->PushVocab(ts2_rva_10de470);
        }
    }
    cRZString stylesSection;
    stylesSection.mString = "Font Styles";
    ini.ForEachKey(*stylesSection.AsInterface(), &FontStyleCallback, this);
    if (ts2_rva_10de470) {
        static_cast<cIGZUnknown *>(ts2_rva_10de470)->Release();
        ts2_rva_10de470 = nullptr;
    }
    uiScript.ReleaseObject();
    fontSysRef.ReleaseObject();
}

void __fastcall cTSUIServiceManager::Adapters::SetUpUIControls(cTSUIServiceManager *self, void *)
{
    self->cTSUIServiceManager::SetUpUIControls();
}

void __fastcall cTSUIServiceManager::Adapters::LoadFontStyles(cTSUIServiceManager *self, void *)
{
    self->cTSUIServiceManager::LoadFontStyles();
}

void __cdecl cTSUIServiceManager::Adapters::LoadCursorFile(cRZCursorManager *cursorMgr, uint32_t cursorId,
                                                            const cRZString *dir, const char *name, const char *suffix)
{
    cTSUIServiceManager::LoadCursorFile(cursorMgr, cursorId, *dir, name, suffix);
}

bool cTSUIServiceManager::DoMessage(void *message)
{
    if (!message) return false;
    UIServiceRef message2;
    bool handled = false;
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    if (unknown->QueryInterface(kMessage2Iid, message2.AsPPVoid())) {
        const uint32_t type = As<ifaces::cIGZMessage2Standard>(message)->GetType();
        if (type == kMsgAppInit) {
            for (unsigned i = 0; i < kServices; ++i) InitService(kServiceIds[i].classId, kServiceIds[i].iid, mServices[i].AsPPVoid());
            SetUpUIControls();
            ScopedRef winMgr{nullptr};
            if (cIGZFrameWork *const framework = RZFramework())
                framework->GetSystemService(kWinMgrServiceId, kWinMgrIid, &winMgr.mObject);
            SetUpFontsAndImages(static_cast<cIGZWinCtrlMgr *>(winMgr.mObject));
            winMgr.ReleaseObject();
            SetUpMainWindow();
            SetUpToolTipManager();
            LoadCursors();
            void *const ready = new cRZMessage2Standard;
            if (ready) static_cast<cIGZUnknown *>(ready)->AddRef();
            As<ifaces::cIGZMessage2Standard>(ready)->SetType(kMsgUIReady); // unchecked, as the original
            As<ifaces::cIGZMessageServer>(MessageServer())->MessagePost(ready, 0);
            if (ready) static_cast<cIGZUnknown *>(ready)->Release();
            handled = true;
        } else if (type == kMsgAppShutdown) {
            ReleaseCell10de488();
            ServiceQueryHolder holder;
            holder.QueryWithIdsA();
            if (holder.mObject) {
                if (void *const object = As<ifaces::cIGZWinMgr>(holder.mObject)->GetMainWindow()) {
                    As<ifaces::cIGZWin>(object)->Hide();
                    As<ifaces::cIGZWin>(object)->Teardown();
                }
            }
            for (const UIServiceRef &service : mTickServices) static_cast<cITSUIService *>(service.Get())->Shutdown();
            mTickServices.clear();
            for (unsigned i = 0; i < 9; ++i) mServices[i].Assign(nullptr);
            mServices[10].Assign(nullptr); // +0x54 before +0x50, as the original
            mServices[9].Assign(nullptr);
            if (holder.mObject) static_cast<cIGZUnknown *>(holder.mObject)->Release();
            handled = true;
        } else if (type == kMsgD03ffba0) {
            LoadFontStyles();
            handled = true;
        }
    }
    return handled;
}
