// Owned statics for image-free programs (docs/standalone-shape.md, "Owned statics"). In the hooked game these objects
// are the image's (tools/origsyms.py defines each `ts2_rva_<hex>` at game base + RVA); ts2core_noimage drops those
// definitions, so a program linked against it defines them here, zero-initialised like the image's .bss, and runs from
// its own start-up what initialises them in the game.
#include "app/AppServices.h"
#include "app/ExceptionReporter.h"
#include "app/AppInit.h"
#include "app/WinMainInfra.h"
#include "app/AppServices2.h"
#include "platform/SteamStub.h"
#include "misc/UtilitiesE.h"
#include "audio/MmxResampleTables.h"
#include "audio/cTSAudioEvent.h"
#include "audio/cTSAudioSoundInstance.h"
#include "audio/cTSAudioSoundInstanceServices.h"
#include "app/ReporterDump.h"
#include "cas/cTSSkinBase.h"
#include "gz/FrameworkShape.h"
#include "gz/Gimex.h"
#include "sg/AnimPathsCommon.h"
#include "sg/FloorReflection.h"
#include "sg/cCameraFirstPersonController.h"
#include "sg/cWaterGeometryBuilder.h"
#include "gz/GZCOM.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZDrawContextRenderToHardware.h"
#include "gz/GimexFshEncode.h"
#include "gz/cGZBufferFontBlit.h"
#include "gz/cGZClipboardManagerClipboard.h"
#include "gz/cGZDBReadRecord.h"
#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "gz/cGZDBWriteRecordPackedFile.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZWinGrid.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/cBaseParser.h"
#include "gz/cGZLegacyControl.h"
#include "gz/LoadUIScript.h"
#include "gz/CommandParser.h"
#include "gz/MacroDefinition.h"
#include "gz/cParserTexts.h"
#include "gz/cOStreamStringBehaviourAdaptor.h"
#include "misc/UtilitiesC.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "rz/RZFastFixedAllocators.h"
#include "sg/cLightingManager.h"
#include "sg/cLotImposterDisplay.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "sg/DetailObject.h"
#include "sg/SGBehaviorCopies.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cSceneGraphFactory.h"
#include "sg/cShape.h"
#include "sg/cTextureManager.h"
#include "sg/cPathStrategyInPlace.h"
#include "sg/cPathStrategyCubic.h"
#include "rz/COMDirectors.h"
#include "rz/GeneralAllocator.h"
#include "ts/cTSPerson.h"
#include "rz/RZBlockPool.h"
#include "rz/PathFileOps.h"
#include "rz/RZFileStreams.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "gz/cAttributeIDIterator.h"
#include "gz/cConnectionManager.h"
#include "rz/cRZMemoryReport.h"
#include "rz/cRZNameLookup.h"
#include "rz/cRZRefCount.h"
#include "rz/RZTextConvert.h"
#include "rz/StaticGetters.h"
#include "ts/cTSCommonSystem.h" // cITSCommonSystem
#include "ts/cTSDirectoryCache.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/WinApiTables.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZLock.h"
#include "rz/cRZFastCompression3.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "rz/cRZStd.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZStopwatchCalibration.h"
#include "rz/cRZVariant.h"
#include "rz/DirectoryScan.h"
#include "std/StdInstances.h"
#include "ts/cPreloadedRecord.h"
#include "ts/cRAMShadowRecord.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhoodConstants.h"
#include "ts/cTSSimSystem.h"
#include "ts/nTSSGNHoodAutomata.h"
#include "simantics/AutonomyHelpers.h"
#include "simantics/PrimRFindDeleteHelpers.h"
#include "world/PathPlannerQuadTree.h"
#include "world/PathPlannerSearch.h"
#include "world/WorldService.h"

#include <cstdio>
#include <cstdlib>
#include <map>

#include <windows.h>
#include <shlobj.h>
#include "sg/cEventKey.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cChannelUberOutletXYZ.h"
#include "sg/ChannelTypeTable.h"
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelFunctionHair.h"
#include "sg/nTSSGChannelFunction.h"
#include "world/GlobalMenuSim.h"
#include "simantics/SimTraceLog.h"
#include "simantics/cTSBehavior.h"

// Particle pool (cTSParticlesEmit.cpp / cTSParticlesEffect.cpp): element size, block size, block list head (XC 0x140070),
// and free list head.
TS2_OWNED_STATIC(uint32_t, 107cfc8) = 0x7c;
TS2_OWNED_STATIC(uint32_t, 107cfcc) = 0x3e00;
TS2_OWNED_STATIC(uint32_t *, 107cfd0){};
TS2_OWNED_STATIC(void *, 107cfd4){};

TS2_OWNED_STATIC(gz::AnyFloat32, 107d500){1.0f};
TS2_OWNED_STATIC(gz::AnyFloat32, 107d50c){1.0f};
TS2_OWNED_STATIC(gz::AnyFloat32, 107d518){1.0f};
TS2_OWNED_STATIC(gz::AnyUint32, 107d524){10000};
TS2_OWNED_STATIC(gz::AnyFloat32, 107d530){0.9f};
TS2_OWNED_STATIC(gz::AnyUint32, 107d53c){0};
TS2_OWNED_STATIC(gz::AnyUint32, 107d548){3};
TS2_OWNED_STATIC(gz::AnyBoolean, 107d554){1};
TS2_OWNED_STATIC(gz::AnyFloat32, 107d560){0.0f};
TS2_OWNED_STATIC(gz::AnyBoolean, 107d56c){1};
TS2_OWNED_STATIC(gz::AnyBoolean, 107d578){1};

// RZMemory's general allocator (built in game by an XC static initialiser, destroyed by its atexit entry).
TS2_OWNED_STATIC(GeneralAllocator, 10cb098){};

// RZMemory's start-up slot pointing at the general allocator (nothing reads it; the address is the value).
TS2_OWNED_STATIC(void *, 10cb5b0) = &ts2_rva_10cb098;

// The allocator's default assert and trace callbacks, stored in the object by its constructor (GeneralAllocator.h).
#pragma comment(linker, "/alternatename:_ts2_rva_1c6970=?DefaultAssert@GeneralAllocator@@SAXPBDPAX@Z")
#pragma comment(linker, "/alternatename:_ts2_rva_1c7cac=?DebugString@GeneralAllocator@@SAXPBD@Z")

// The allocator service: its instance and guard, and the callers' cached pointer and guard (cGZAllocatorService.h).
TS2_OWNED_STATIC(void *, 10cb5b4){};
TS2_OWNED_STATIC(int, 10cb5b8){};
TS2_OWNED_STATIC(void *, 10c95d4){};
TS2_OWNED_STATIC(int, 10c95d8){};

// Files, compression, keys. The CRC tables fill on first use (StringKeyParser.cpp), so they start as .bss does.
TS2_OWNED_STATIC(uint32_t, 10f51d0)[256]{};
TS2_OWNED_STATIC(uint32_t, 10f55d0)[256]{};
TS2_OWNED_STATIC(uint8_t, 10f59d0){};
TS2_OWNED_STATIC(void *, 10f8f2c){};                // the key parser's cached service object
TS2_OWNED_STATIC(void *, 10f9070){};                // GetCachedObjectB's cache
TS2_OWNED_STATIC(uint32_t, 10f5030) = 0x46504244;   // 'FPBD': the packed-file header magic
TS2_OWNED_STATIC(const float, db13e8) = 0.8f;       // keep compressed record data when it is under this share of the original
TS2_OWNED_STATIC(const uint32_t, e5f440) = 0x59535542; // "BUSY": written at offset 0 of the file while it is being changed

// The key parser's name table: 14 texts sorted by the hash CRC24(lowercased text) | 0xff000000 (checked at compile time below).
#define TS2_NAME_TABLE_ENTRIES                                                                       \
    {0xff099215, "paintinghorizontallandscape_canvasback_txmt"},                                      \
    {0xff1780dc, "aftophalter-dots0_lifo"},                                                           \
    {0xff216be1, "aftophalter-dots1_lifo"},                                                           \
    {0xff287e4f, "afhairmeg_black_txmt"},                                                             \
    {0xff3529ce, "ambodysuperchef_japanblack_reflected_txmt"},                                        \
    {0xff3ac8a6, "a-teach-see_anim"},                                                                 \
    {0xff44b838, "o2a-counter-sandwich2tray-door-counter-animation_anim"},                            \
    {0xff633703, "o-accessorytoolswrench-maintain-stop-lhand_anim"},                                  \
    {0xff795b54, "afhairhatfirefighter_kinky_red_txmt"},                                              \
    {0xff879a2f, "wall-wallpaperwcoffer-bump_txtr"},                                                  \
    {0xff952348, "afhairmeg_blond_txmt"},                                                             \
    {0xffa7c99f, "amhairpgskater_black_alpha3_txmt"},                                                 \
    {0xffcd70b3, "wall-wallpaperwcoffer-bump0_lifo"},                                                 \
    {0xfffb9b8e, "wall-wallpaperwcoffer-bump1_lifo"}
TS2_OWNED_STATIC(StringKeyParser::HashedText, 10718c8)[14] = {TS2_NAME_TABLE_ENTRIES};

namespace {

// The table's hashes are CRC24 of the lowercased text (the parser's own function, StringKeyParser.cpp), | 0xff000000;
// checked here at compile time so that the data above cannot drift from its texts.
constexpr uint32_t ConstexprCrc24(const char *text)
{
    uint32_t h = 0xb704ce;
    for (const char *p = text; *p; ++p) {
        uint32_t c = static_cast<uint32_t>(*p);
        if (c >= 'A' && c <= 'Z') c += 32;
        uint32_t v = ((h >> 16) ^ c) & 0xff;
        v <<= 16;
        for (int k = 0; k < 8; ++k) {
            v <<= 1;
            if (v & 0x1000000) v ^= 0x1864cfb;
        }
        h = (h << 8) ^ v;
    }
    return h & 0xffffff;
}

constexpr bool NameTableHashesMatch(const StringKeyParser::HashedText *table, int count)
{
    for (int i = 0; i < count; ++i) {
        if (table[i].hash != (ConstexprCrc24(table[i].text) | 0xff000000)) return false;
        if (i > 0 && table[i - 1].hash >= table[i].hash) return false; // sorted: the lookup is a bsearch
    }
    return true;
}

constexpr StringKeyParser::HashedText kNameTableCheck[14] = {TS2_NAME_TABLE_ENTRIES};
static_assert(NameTableHashesMatch(kNameTableCheck, 14), "name table hashes");

} // namespace

// The wide file function table (filled below).
TS2_OWNED_STATIC(rz::WideFileFunctions, 10cb5e0){};

// The wide directory function table (filled below), the as2 directory helpers' import slots (kernel32's own entries) and
// their wildcard text pointer (AppServices2.h).
TS2_OWNED_STATIC(rz::WideDirectoryFunctions, 10cb614){};
TS2_OWNED_STATIC(void *, d9a1f8) = reinterpret_cast<void *>(::FindFirstFileA);
TS2_OWNED_STATIC(void *, d9a1f4) = reinterpret_cast<void *>(::FindClose);
TS2_OWNED_STATIC(const char *, ff2478) = "*";
// AppServices.size.cpp's default plug-in directory name pointer.
TS2_OWNED_STATIC(const char *, 1085c18) = "Plugins";
// Zero velocity fallback for collider drag exceeding speed squared (cTSParticlesForces.cpp).
TS2_OWNED_STATIC(float, 10fd170)[3]{};
// AppServices2.size.cpp's (the testing-cheats flag's cached managers and guards).
TS2_OWNED_STATIC(cIGZPropertyManagerString *, 10fdfd8){};
TS2_OWNED_STATIC(int, 10fdfdc){};
TS2_OWNED_STATIC(cIGZPropertyManagerString *, 10fdfe0){};
TS2_OWNED_STATIC(int, 10fdfe4){};

// PathDelete's DeleteFileA and GetTempDirectory's GetTempPathA import slots (rz/PathFileOps.h; the wide functions they
// prefer are in the table above), and RZText::SystemCodePage's cache (-3: not read yet).
TS2_OWNED_STATIC(void *, d9a1f0) = reinterpret_cast<void *>(::DeleteFileA);
TS2_OWNED_STATIC(void *, d9a21c) = reinterpret_cast<void *>(::GetTempPathA);
TS2_OWNED_STATIC(void *, d9a1ac) = reinterpret_cast<void *>(::CreateFileA);
TS2_OWNED_STATIC(void *, d9a1b0) = reinterpret_cast<void *>(::SetFilePointer);
TS2_OWNED_STATIC(void *, d9a210) = reinterpret_cast<void *>(::SetEndOfFile);
TS2_OWNED_STATIC(void *, d9a200) = reinterpret_cast<void *>(::GetDiskFreeSpaceA);
TS2_OWNED_STATIC(void *, d9a214) = reinterpret_cast<void *>(::SetFileAttributesA);
TS2_OWNED_STATIC(void *, d9a240) = reinterpret_cast<void *>(::RemoveDirectoryA);
TS2_OWNED_STATIC(void *, d9a118) = reinterpret_cast<void *>(::GetLastError);
TS2_OWNED_STATIC(int32_t, ff23a4) = -3;

// GZCOM's GetModulePath: whether GetModuleFileNameW has been looked up, and what the lookup found (gz/GZCOM.h).
TS2_OWNED_STATIC(bool, 10caeb5){};
TS2_OWNED_STATIC(GetModuleFileNameWFunction, 10caeb8){};

// cRZCriticalSection's TryEnterCriticalSection (in game set by an XC loader; every supported Windows has it).
TS2_OWNED_STATIC(cRZCriticalSection::TryEnterFn, 10caea0) = ::TryEnterCriticalSection;

// cGZDBSerialRecordAsIGZFile's GetPath: the function-local static path string (a cRZString built on first use) and its guard.
TS2_OWNED_STATIC(uint8_t, 10f500c)[0x20]{};
TS2_OWNED_STATIC(int, 10f502c){};

// The framework global (g_Framework and its second reference; gmdc_decode's StandUp stores the framework) and the root COM
// director's storage (built in place by GetCOMDirector, 0x64 bytes) with its init guard.
TS2_OWNED_STATIC(void *, 10c9378){};
TS2_OWNED_STATIC(void *, 10c937c){};
// The cached message server (rz/RZMessageServer.h; lane RW).
TS2_OWNED_STATIC(cIGZMessageServer *, 10f5198){};
TS2_OWNED_STATIC(void *, 10f519c){};
TS2_OWNED_STATIC(cIGZFileSystem *, 10f51c4){}; // CachedFileSystem (app/FileSystemService.h)
// cIEventHeader's table and the float, float2, float3 and float4 events' (real classes: gz/cIEventHeader.h,
// gz/cFloatEvents.h, gz/cVector4fEvent.h), for the events our callers still build by hand.
#pragma comment(linker, "/alternatename:_ts2_rva_d9ca58=??_7cIEventHeader@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_db07d4=??_7cVector4fEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_db07f4=??_7cFloatEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_db2bc8=??_7cVector2fEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_db5e70=??_7cVector3fEvent@nGZEvent@@6B@")
// nGZCommandParser::cError's table (gz/CommandParser.h, cError::VTable; lane 261206c): the word the material
// throw helpers pass, as the original's frame holds it.
#pragma comment(linker, "/alternatename:_ts2_rva_da5060=??_7cError@nGZCommandParser@@6B@")
TS2_OWNED_STATIC(COMDirectorStorage, 10c9390){};
TS2_OWNED_STATIC(int, 10c93f4){};

// Owned vtables (owned.h, OwnedVTable): each symbol is our own class's vtable, the rzface face whose slots run our
// members. OwnVTable() is referenced below so the face's vtable is emitted in this program.
#pragma comment(linker, "/alternatename:_ts2_rva_d9b470=??_7cRZString@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_e5fc58=??_7cGZDBSegmentPackedFile@@6BcIGZDBSegmentPackedFile@@@")
#pragma comment(linker, "/alternatename:_ts2_rva_e5fd48=??_7cGZDBSegmentPackedFile@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentPackedFile_vftable=??_7cGZDBSegmentPackedFile@@6BcIGZDBSegmentPackedFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSegmentPackedFile_segment_vftable=??_7cGZDBSegmentPackedFile@@6BcGZPersistDBSegment@@@")
#pragma comment(linker, "/alternatename:_ts2_rva_da2a20=??_7cRZIStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZOStream_vftable=??_7cRZOStream@@6B@")
// The reference-counting bases', cRZLock's, cRZFastCompression3's, cRZFile's and cPreloadedRecord's C names are in their own objects, which a standalone
// program need not pull in otherwise, so the names the list below takes are given here as well.
#pragma comment(linker, "/alternatename:_ts2_cRZLock_vftable=??_7cRZLock@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZUnknown_vftable=??_7cRZUnknown@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZRefCount_vftable=??_7cRZRefCount@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZUnknownMT_vftable=??_7cRZUnknownMT@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZRefCountMT_vftable=??_7cRZRefCountMT@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cConnectionChangedEvent_vftable=??_7cConnectionChangedEvent@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZFastCompression3_vftable=??_7cRZFastCompression3@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAttributeIDIterator_vftable=??_7cAttributeIDIterator@nGZEvent@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZFile_vftable=??_7cRZFile@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistDBSegment_vftable=??_7cGZPersistDBSegment@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSerialRecordAsIGZFile_vftable=??_7cGZDBSerialRecordAsIGZFile@@6BcIGZDBSerialRecordAsIGZFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZDBSerialRecordAsIGZFile_file_vftable=??_7cGZDBSerialRecordAsIGZFile@@6BcIGZFile@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_vftable=??_7cPreloadedRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_record_vftable=??_7cPreloadedRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_ostream_vftable=??_7cPreloadedRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cPreloadedRecord_istream_vftable=??_7cPreloadedRecord@@6BcRZIStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_vftable=??_7cRAMShadowRecord@@6BcIGZPersistDBSerialRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_record_vftable=??_7cRAMShadowRecord@@6BcGZPersistDBRecord@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_ostream_vftable=??_7cRAMShadowRecord@@6BcRZOStream@@@")
#pragma comment(linker, "/alternatename:_ts2_cRAMShadowRecord_istream_vftable=??_7cRAMShadowRecord@@6BcRZIStream@@@")
extern "C" const void *const ts2_own_vtables[] = {cRZString::OwnVTable(), cRZCriticalSection::OwnVTable(), cRZLock::OwnVTable(),
                                                 cRZUnknown::OwnVTable(), cRZRefCount::OwnVTable(),
                                                 cRZUnknownMT::OwnVTable(), cRZRefCountMT::OwnVTable(),
                                                 nGZEvent::cConnectionChangedEvent::OwnVTable(),
                                                 cRZFile::OwnVTable(), cRZFastCompression3::OwnVTable(),
                                                 nGZEvent::cAttributeIDIterator::OwnVTable(),
                                                 cGZPersistDBSegment::OwnVTable(), cGZDBSegmentPackedFile::OwnVTable(),
                                                 cGZDBSegmentPackedFile::OwnSegmentVTable(),
                                                 cGZDBReadRecordPackedFile::OwnVTable(), cGZDBReadRecordPackedFile::OwnRecordVTable(),
                                                 cGZDBReadRecordPackedFile::OwnOStreamVTable(), cGZDBReadRecordPackedFile::OwnIStreamVTable(),
                                                 cGZDBReadRecordRAM::OwnVTable(), cGZDBReadRecordRAM::OwnRecordVTable(),
                                                 cGZDBReadRecordRAM::OwnOStreamVTable(), cGZDBReadRecordRAM::OwnIStreamVTable(),
                                                 cGZDBWriteRecordPackedFile::OwnVTable(), cGZDBWriteRecordPackedFile::OwnRecordVTable(),
                                                 cGZDBWriteRecordPackedFile::OwnOStreamVTable(), cGZDBWriteRecordPackedFile::OwnIStreamVTable(),
                                                 cGZDBSerialRecordAsIGZFile::OwnVTable(), cGZDBSerialRecordAsIGZFile::OwnFileVTable(),
                                                 cGZPersistBinaryReader::OwnVTable(),
                                                 cGZPersistDBRecord::OwnVTable(), cRZOStream::OwnVTable(), cRZIStream::OwnVTable(),
                                                 cGZPersistDBSerialRecord::OwnVTable(), cGZPersistDBSerialRecord::OwnRecordVTable(),
                                                 cGZPersistDBSerialRecord::OwnOStreamVTable(),
                                                 cGZPersistDBSerialRecord::OwnIStreamVTable(),
                                                 cPreloadedRecord::OwnVTable(), cPreloadedRecord::OwnRecordVTable(),
                                                 cPreloadedRecord::OwnOStreamVTable(), cPreloadedRecord::OwnIStreamVTable(),
                                                 cRAMShadowRecord::OwnVTable(), cRAMShadowRecord::OwnRecordVTable(),
                                                 cRAMShadowRecord::OwnOStreamVTable(), cRAMShadowRecord::OwnIStreamVTable()};

// The scene-graph factory's singleton (sg/cSceneGraphFactory.h; null until its first Get).
TS2_OWNED_STATIC(nGZSceneGraph::cSceneGraphFactory *, 10f61b0){};

// The scene graph's behaviour copies' connection-manager cells (sg/SGBehaviorCopies.h): zero in the image's .data, each
// filled by its copy's GetEventManager on first use; nothing initialises them at start-up.
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f5f98){}; // cICompositionTreeNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f5ffc){}; // cITransformNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f616c){}; // cIExplicitBoundNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10fc820){}; // cIRenderableNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6080){}; // cIGeometryNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10da038){}; // cILight
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10da480){}; // cIStandardLight
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f614c){}; // cIDrawStateLight
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6148){}; // cILinearFogLight
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6144){}; // cITextureLight
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6324){}; // cIShape
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f62dc){}; // cIShapeRefNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6380){}; // cILightRefNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f63e0){}; // cIViewerRefNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6424){}; // cIViewerRefNodeRecursive
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f63dc){}; // cIObjectGraphNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6628){}; // cIDisplayList
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6998){}; // cIMaterialManager
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f8c50){}; // cITextureManager
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10d9c7c){}; // nTSSG::cICameraEffectsSupport
TS2_OWNED_STATIC(uint32_t, 10d9c6c){}; // nTSSG::cCameraEffectsSupport drift camera tries
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f61e8){}; // cSceneNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f61fc){}; // cResourceNode
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f6010){}; // cExtension
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f60f4){}; // cGeometryBuilder
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10f624c){}; // cLooseOctreePartitionNode

// The scene-graph classes' fixed-size pools (constructed here, as the game's static initialisers construct them;
// sizes from app/StaticInitAllocators.cpp).
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x9c>, 10f5f54){}; // cCompositionTreePreorderIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x9c>, 10f5f60){}; // cConstCompositionTreePreorderIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x9c>, 10f5f6c){}; // cCompositionTreePostorderIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x9c>, 10f5f78){}; // cConstCompositionTreePostorderIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f6020){}; // cGeometrySubsetNameIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0xc>, 10f602c){};  // cSubsetGeomPartIndexIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0xc>, 10f617c){};  // cSceneNodeIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f625c){}; // cShapeRefAttributeNameIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0xc>, 10f62f0){};  // cSubsetBindingIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x14>, 10f6340){}; // cLightRefAttributeNameIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x74>, 10cc1e8){}; // nPathPlanner::cQuadTreeCell
TS2_OWNED_STATIC(uint16_t, 10cc214){};                         // nPathPlanner::cAStarSearch::Generation
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x14>, 10f639c){}; // cViewerRefAttributeNameIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x98>, 10f6654){}; // cShader
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x58>, 10f6704){}; // cMaterialDefinition
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f6818){}; // cMaterialHandleIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0xc>, 10f6824){};  // cRenderShaderContextIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0xc>, 10f6830){};  // cShaderIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f8bd4){}; // cTextureHandleIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f8c60){}; // cStringHandleIterator
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x58>, 105f820){}; // cGZDrawContextAsBuffer
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSAudioEvent>, 10cc3e8){}; // cTSAudioEvent
TS2_OWNED_STATIC(cRZCriticalSection, 10cc3f4){};                              // its lock
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSBehaviorNode>, 1012908){}; // cTSBehaviorNode
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cGZSndEventStd>, 10fad94){}; // cGZSndEventStd
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cGenericDataTableContainer>, 10fc590){}; // cGenericDataTableContainer (cTSDataTables)
TS2_OWNED_STATIC(cRZCriticalSection, 10fada0){};                               // its lock
// The UI scale's heights (gz/cGZDrawContextRenderToHardware.h); the design height is static initialiser 503's copy of
// the smallest scaled height.
TS2_OWNED_STATIC(float, 105f808) = 1080.0f;
TS2_OWNED_STATIC(float, 10ecc88) = 1080.0f;
TS2_OWNED_STATIC(float, 105f80c) = 924.0f;
TS2_OWNED_STATIC(float, 105f810) = 768.0f;

// The game's identity frames (sg/cDisplayList.h): word 0 zero, the identity matrix, no offset; in the image's .data and
// only read.
TS2_OWNED_STATIC(const AffineTransform3, 106e3d8){0, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}, {}};
TS2_OWNED_STATIC(const AffineTransform3, 10728c8){0, {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f}, {}};

// The viewer reference's start vector (sg/cViewerRefNodeBaseImpl.cpp) and the material manager and parser caches (misc/UtilitiesE.cpp):
// zero in the image; the caches are filled on first use.
TS2_OWNED_STATIC(float, 10f8d1c)[4]{};
TS2_OWNED_STATIC(nGZSceneGraph::cIMaterialManager *, 10f8fcc){};
TS2_OWNED_STATIC(nGZSceneGraph::cIMaterialParser *, 10f8fd0){};

// The shape's preferred-level fallback and its guard (sg/cShape.h), the texture manager and detail object caches
// (sg/cTextureManager.h, sg/DetailObject.h): zero in the image, filled on first use.
TS2_OWNED_STATIC(nGZSceneGraph::cILODLevelsStore *, 10f6310){};
TS2_OWNED_STATIC(int, 10f6314){};
TS2_OWNED_STATIC(void *, 10f8f94){};
TS2_OWNED_STATIC(void *, 10f9028){};
TS2_OWNED_STATIC(cRZStopwatch, 10cc848){};
TS2_OWNED_STATIC(uint32_t, ff81d8){1}; // cTSSGSystem::Update detail-level frame cell (sg/cTSSGSystem.h)
TS2_OWNED_STATIC(uint8_t, ff81e0){1};  // cObject::PlacedShadowMode held-object shadow flag (sg/cObjectPlacement.cpp)
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cc8a8){}; // the scene graph system's event manager cache (sg/cTSSGSystem.h)

// The clear colour a new render target starts with (sg/cRenderTargetTexture.h): transparent black in the image's .data;
// nothing in the game writes it.
TS2_OWNED_STATIC(uint32_t, 10f675c)[4]{};

// The floor colour grid's colour off the lit floor (sg/cFloorColorGrid.cpp, GetColor): black in the image's .bss and only
// read.
TS2_OWNED_STATIC(const float, 10da6fc)[3]{};

// The light direction the shader constant sources project along (sg/ShaderConstantSources.cpp, LightDirection): +z in
// the image's .data; nothing in the game writes it.
TS2_OWNED_STATIC(const float, 106f428)[3] = {0.0f, 0.0f, 1.0f};

// cAnimColorScalarAlpha's starting colour (sg/SGShaderAttributes.cpp): a zero word past the image's initialised
// .data; its constructor's read is its only reference, so nothing in the game writes it (tools/xrefs.py).
TS2_OWNED_STATIC(const uint32_t, 10f67a0){};

// The display list's log texts (sg/cDisplayListLog.cpp, sg/cDisplayListDraw.cpp): the item lines' labels, the lights'
// table, the formats and the shader context's description.
TS2_OWNED_STATIC(const char, e75524)[] = "   -----View (viewer render type = ";
TS2_OWNED_STATIC(const char, e7551c)[] = ")-----\n";
TS2_OWNED_STATIC(const char, e75548)[] = "   Num geom parts: ";
TS2_OWNED_STATIC(const char, e75564)[] = "      >>>";
TS2_OWNED_STATIC(const char, e7555c)[] = "<<<\n";
TS2_OWNED_STATIC(const char, e75570)[] = "      Layer:                 ";
TS2_OWNED_STATIC(const char, e75590)[] = "      Shader:                ";
TS2_OWNED_STATIC(const char, e755bc)[] = "      Material:              '";
TS2_OWNED_STATIC(const char, e755b0)[] = "', Handle: ";
TS2_OWNED_STATIC(const char, e755dc)[] = "      Geometry:              ";
TS2_OWNED_STATIC(const char, e755fc)[] = "      Global part index:     ";
TS2_OWNED_STATIC(const char, e7561c)[] = "      Part index:            ";
TS2_OWNED_STATIC(const char, e7563c)[] = "      Flags:                ";
TS2_OWNED_STATIC(const char, e7565c)[] = " 0";
TS2_OWNED_STATIC(const char, e75660)[] = " kFlagRenderAlways";
TS2_OWNED_STATIC(const char, e75674)[] = " kFlagClippingRequired";
TS2_OWNED_STATIC(const char, e7568c)[] = " kFlagModifiedThisFrame";
TS2_OWNED_STATIC(const char, e756a4)[] = " kFlagIlluminatePerPart";
TS2_OWNED_STATIC(const char, e756bc)[] = "      Alpha sort:            ";
TS2_OWNED_STATIC(const char, dc5190)[] = ", ";
TS2_OWNED_STATIC(const char, e756dc)[] = "      Renderable node:       ";
TS2_OWNED_STATIC(const char, e756fc)[] = "      Last modified frame:   ";
TS2_OWNED_STATIC(const char, e7571c)[] = "      Render shader context: ";
TS2_OWNED_STATIC(const char, e75824)[] = "      Ambient:               ";
TS2_OWNED_STATIC(const char, e75764)[] = "      Lights:                ";
TS2_OWNED_STATIC(const char, e75784)[] = "      Address:               ";
TS2_OWNED_STATIC(const char, e757a4)[] = "      Diffuse color:         ";
TS2_OWNED_STATIC(const char, e757c4)[] = "      Specular color:        ";
TS2_OWNED_STATIC(const char, e757e4)[] = "      Falloff, range:        ";
TS2_OWNED_STATIC(const char, e75804)[] = "      Cone angle, penumbra:  ";
TS2_OWNED_STATIC(const char, e75760)[] = "NA";
TS2_OWNED_STATIC(const char, db1fcc)[] = "%08x";
TS2_OWNED_STATIC(const char, e7573c)[] = "%.2g %.2g %.2g";
TS2_OWNED_STATIC(const char, e7574c)[] = "%.2g";
TS2_OWNED_STATIC(const char, e75754)[] = "%.2g, %.2g";
TS2_OWNED_STATIC(const char, e7d4b0)[] = "vf:%s vrt:%d tfs:%d morphs:%d";
TS2_OWNED_STATIC(const char, e7d4d0)[] = " flags:";
TS2_OWNED_STATIC(const char, e7d4d8)[] = "hwvp";
TS2_OWNED_STATIC(const char, e74ea4)[] = "skin";
TS2_OWNED_STATIC(const char, e799f4)[] = "morph";
TS2_OWNED_STATIC(const char, dbcb18)[] = "blend";
TS2_OWNED_STATIC(const char, e7d4e0)[] = "hwvp|";
TS2_OWNED_STATIC(const char, e7d4e8)[] = "skin|";
TS2_OWNED_STATIC(const char, e7d4f0)[] = "morph|";
TS2_OWNED_STATIC(const char, e7d4f8)[] = "blend|";
TS2_OWNED_STATIC(const char, e7d500)[] = " lights:";
TS2_OWNED_STATIC(const char, e7d50c)[] = "%s %d%s";
TS2_OWNED_STATIC(const char, daa6c0)[] = ",";

// The records cImageData's slots 18 and 19 answer (sg/cImageData.cpp).
TS2_OWNED_STATIC(const char, db0818)[] = "_txtr";
TS2_OWNED_STATIC(const char, da6450)[] = "6tx";
// The record cTSTextureRecipeImageData's slot 19 answers (sg/cTSTextureRecipeImageData.cpp).
TS2_OWNED_STATIC(const char, da6468)[] = "6ty";

// The camera controllers' statics (sg/cTSCameraGenericController.h, sg/cTSCameraSmoothSims1Controller.h): the records
// answered for an unknown event (name the empty text), the event manager's cache (empty until first asked), the initial
// position and the Sims 1 camera's zero point (the image's .bss), and the up vector XC entry 677 copies from 0x1079b60.
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 107a300) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0};
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 1079b20) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0};
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 107a778) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0}; // sg/cTSCameraSmoothFirstPersonController.h
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 1087bc0) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0}; // sg/cTSCameraMouseController.h
TS2_OWNED_STATIC(nGZEvent::cEventAttribute, 10881a0) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0}; // sg/cTSCameraMayaController.h
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10fb3b8){};
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb3d8){};
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb378){};
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10fb36c) = {0.0f, 0.0f, 1.0f};
TS2_OWNED_STATIC(nGZCompGeom::Vec3, 10d9c00){}; // cCameraCameraManController::Reset's zero centre

// The empty text, and the texts cRZVariant's conversions parse and print with (cRZString.h, cRZVariant.h).
TS2_OWNED_STATIC(const char, d9b9d0)[] = "";
TS2_OWNED_STATIC(const char, df42c4)[] = "t";
TS2_OWNED_STATIC(const char, db137c)[] = "f";
TS2_OWNED_STATIC(const char, da2d44)[] = "true";
TS2_OWNED_STATIC(const char, da2d3c)[] = "false";
TS2_OWNED_STATIC(const char, da4af4)[] = "0";
TS2_OWNED_STATIC(const char, da4fac)[] = "1";
TS2_OWNED_STATIC(const char, dd41a0)[] = "True";
TS2_OWNED_STATIC(const char, dd41a8)[] = "False";
TS2_OWNED_STATIC(const char, da9bd8)[] = "0x";
TS2_OWNED_STATIC(const char, e61a20)[] = "0x%02hhx";
TS2_OWNED_STATIC(const char, e61a2c)[] = "0x%04hx";
TS2_OWNED_STATIC(const char, dacd24)[] = "0x%08lx";
TS2_OWNED_STATIC(const char, d9d510)[] = "%u";
TS2_OWNED_STATIC(const char, d9b648)[] = "%d";
TS2_OWNED_STATIC(const char, dab158)[] = ";";
TS2_OWNED_STATIC(const char, dc3728)[] = " = ";
TS2_OWNED_STATIC(const char, eb983c)[] = "%d;%s;%04x;%04x;%d;%s";
TS2_OWNED_STATIC(const char, eb9e3c)[] = "===== Save Game Info =====\n";
TS2_OWNED_STATIC(const char, eb9e58)[] = "Application Name";
TS2_OWNED_STATIC(const char, eb9e6c)[] = "Application Version";
TS2_OWNED_STATIC(const char, eb9e80)[] = "Language";
TS2_OWNED_STATIC(const char, eb9e8c)[] = "<unsupported value>";
TS2_OWNED_STATIC(const char *, 1087510) = "Sims2EP9.exe";
TS2_OWNED_STATIC(gz::AnyBoolean, 1087514){1};
TS2_OWNED_STATIC(gz::AnyBoolean, 108751c){1};
TS2_OWNED_STATIC(const char *, 10899e0) = "activeDeviceNum";
TS2_OWNED_STATIC(const char *, 10899e4) = "activeDeviceList";
TS2_OWNED_STATIC(const char *, 10899e8) = "activeDeviceUseSoftwareRasterizer";
TS2_OWNED_STATIC(const char *, 10899ec) = "configParserErrorCode";
TS2_OWNED_STATIC(const char *, 1085ef8) = "CN_PDBS";
TS2_OWNED_STATIC(const char *, 1085efc) = "CN_PRF";
TS2_OWNED_STATIC(std::string, 10899f0)("option");
TS2_OWNED_STATIC(const char, da2994)[] = "%llu";
TS2_OWNED_STATIC(const char, dce3c8)[] = "%f";
TS2_OWNED_STATIC(const char, da3e60)[] = "0x%08x";

// The framework's debug-level variable name and AbortiveQuit's debug lines (GZFramework.size.cpp), and the message box of
// ReportException: its message when the exception brings none, and its caption.
TS2_OWNED_STATIC(const char, d9b64c)[] = "GZFRAMEWORK_DEBUG_LEVEL";
TS2_OWNED_STATIC(const char, d9b664)[] = "cGZFrameWork::AbortiveQuit()\n";
TS2_OWNED_STATIC(const char, d9b684)[] = "cGZFrameWork::AbortiveQuit(): Calling exit().\n";
TS2_OWNED_STATIC(const char, d9b6b4)[] = "An exception was raised without a description."; // own text
TS2_OWNED_STATIC(const char, d9b6d0)[] = "Framework exception"; // own text

// g_App and g_ExitCode (gz/FrameworkShape.h), zero in the image.
TS2_OWNED_STATIC(cIGZApp *, 10c9380) = nullptr;
TS2_OWNED_STATIC(int32_t, 10c9384) = 0;
TS2_OWNED_STATIC(void *, 10fdfe8) = nullptr;

// The variant-tag to field-code table the serial record's SetFieldVariant reads (cGZPersistDBSerialRecord.h).
TS2_OWNED_STATIC(const uint32_t, e5e788)[20] = {0, 0xb, 1, 5, 2, 6, 3, 7, 4, 8, 9, 0xa, 0x11, 0x10, 0xc, 0x12, 0xd, 0xe, 0xf, 0x13};

// The seek origins the directory segment's record passes to its file (cGZDBSDFRecord.h).
TS2_OWNED_STATIC(const uint32_t, e5e9f4)[3] = {0, 1, 2};

// The command parser's texts (gz/cParserTexts.h; "\n", d9e644, is with cDebugStream's cell below). The separators and keywords are
// the language's and exact; the messages are ours, with the image's printf arguments in the same order.
TS2_OWNED_STATIC(const char, d9f86c)[] = "'\n";
TS2_OWNED_STATIC(const char, da9e7c)[] = ":";
TS2_OWNED_STATIC(const char, db12b0)[] = ")";
TS2_OWNED_STATIC(const char, db12b4)[] = "(";
TS2_OWNED_STATIC(const char, dddf9c)[] = "'";
TS2_OWNED_STATIC(const char, df7240)[] = "\n\t";
TS2_OWNED_STATIC(const char, e7eb00)[] = "' = '";
TS2_OWNED_STATIC(const char, e7f458)[] = "'#>' has no '#<' before it"; // own text
TS2_OWNED_STATIC(const char, e7f2a4)[] = "Unknown command";
TS2_OWNED_STATIC(const char, e7f2b4)[] = "%s\n      in command '%s' (parser temporary state cleared)"; // own text
TS2_OWNED_STATIC(const char, e7f2f4)[] = "%s (exception of unknown type)\n      in command '%s'"; // own text
TS2_OWNED_STATIC(const char, e7f1fc)[] = "%s(%d): error: ";
TS2_OWNED_STATIC(const char, e7f20c)[] = "Unbalanced block commands in '%s': the 'end's do not match the blocks.\n"; // own text
TS2_OWNED_STATIC(const char, e7f250)[] = "Unbalanced meta command in '%s': a closing tag (endif, enddef...) is missing\n"; // own text
TS2_OWNED_STATIC(const char, e7f1a4)[] = "Unsupported path type: %s"; // own text
TS2_OWNED_STATIC(const char, e7f1c0)[] = "File not found";
TS2_OWNED_STATIC(const char, e7f1d0)[] = "Errors while parsing files\n"; // own text
TS2_OWNED_STATIC(const char, e7f1e8)[] = "\n\tException of unknown type"; // own text
TS2_OWNED_STATIC(const char, e7f328)[] = "Not inside a meta command block"; // own text
TS2_OWNED_STATIC(const char, e7f34c)[] = "entering namespace '";
TS2_OWNED_STATIC(const char, e7f364)[] = "leaving namespace '";
TS2_OWNED_STATIC(const char, e7f378)[] = "purging namespace '";
TS2_OWNED_STATIC(const char, e7f38c)[] = "looking up variable '"; // own text
TS2_OWNED_STATIC(const char, e7f3a0)[] = ": found, value '"; // own text
TS2_OWNED_STATIC(const char, e7f3b8)[] = ": not found\n"; // own text
TS2_OWNED_STATIC(const char, e7e210)[] = "internal buffer overflow"; // own text
TS2_OWNED_STATIC(const char, e7f3c8)[] = "variable name missing"; // own text
TS2_OWNED_STATIC(const char, e7f3e0)[] = "invalid variable name"; // own text
TS2_OWNED_STATIC(const char, e7f3f4)[] = "'}' missing"; // own text
TS2_OWNED_STATIC(const char, e7f400)[] = "Unknown variable '%s'"; // own text
TS2_OWNED_STATIC(const char, e79e14)[] = "expression is not a scalar"; // own text
TS2_OWNED_STATIC(const char, e7f418)[] = "expression has too many elements"; // own text
TS2_OWNED_STATIC(const char, e7f438)[] = "expression has too few elements"; // own text
TS2_OWNED_STATIC(const char, de7c1c)[] = "expression is not 3 or 4 floats"; // own text
TS2_OWNED_STATIC(const char, e7f6d0)[] = ".-+(";
TS2_OWNED_STATIC(const char, e7f718)[] = "and";
TS2_OWNED_STATIC(const char, e7f71c)[] = "or";
TS2_OWNED_STATIC(const char, e5c4d4)[] = "not";
TS2_OWNED_STATIC(const char, e7f6ac)[] = "unexpected text after the expression: '%s'"; // own text
TS2_OWNED_STATIC(const char, e7f6d8)[] = "invalid numerical expression '%s'"; // own text
TS2_OWNED_STATIC(const char, e7f6f8)[] = "sequence has too many elements"; // own text
TS2_OWNED_STATIC(const char, e7f720)[] = "'=' expected"; // own text
TS2_OWNED_STATIC(const char, e7f730)[] = "division by zero";
TS2_OWNED_STATIC(const char, e7f744)[] = "Unknown operand: ";
TS2_OWNED_STATIC(const char, e7f758)[] = "invalid constant";
TS2_OWNED_STATIC(const char, e7f76c)[] = "'\"' missing"; // own text
TS2_OWNED_STATIC(const char, e7f778)[] = "'%c' expected"; // own text

// The command parser's commands (gz/cParserTexts.h; lane RS): names, words, separators and formats exact, help
// texts and messages ours (same printf arguments, help texts keep the leading '*').
TS2_OWNED_STATIC(const char, da2cd8)[] = ": ";
TS2_OWNED_STATIC(const char, da4ca4)[] = " ";
TS2_OWNED_STATIC(const char, df732c)[] = ")\n";
TS2_OWNED_STATIC(const char, dfd044)[] = "   ";
TS2_OWNED_STATIC(const char, e7e520)[] = "}\n";
TS2_OWNED_STATIC(const char, e7e524)[] = "if {";
TS2_OWNED_STATIC(const char, e7e5c8)[] = "else {";
TS2_OWNED_STATIC(const char, e7e6bc)[] = "endif\n";
TS2_OWNED_STATIC(const char, e7e7b0)[] = "enddef\n";
TS2_OWNED_STATIC(const char, e7ec08)[] = "arguments:\n";
TS2_OWNED_STATIC(const char, e7e2f8)[] = "(%g,%g)";
TS2_OWNED_STATIC(const char, e7e368)[] = "(%g,%g,%g)";
TS2_OWNED_STATIC(const char, e7d48c)[] = "(%g,%g,%g,%g)";
TS2_OWNED_STATIC(const char, e7e9f0)[] = "%s %s(%d %d)";
TS2_OWNED_STATIC(const char, e7e818)[] = "silent";
TS2_OWNED_STATIC(const char, e7eaf4)[] = "variables";
TS2_OWNED_STATIC(const char, e7eb08)[] = "definitions";
TS2_OWNED_STATIC(const char, e7eb14)[] = "scope";
TS2_OWNED_STATIC(const char, e7eb68)[] = "varAssignment";
TS2_OWNED_STATIC(const char, e7eb78)[] = "varLookup";
TS2_OWNED_STATIC(const char, e7eb84)[] = "conditionals";
TS2_OWNED_STATIC(const char, e7eb94)[] = "instantiations";
TS2_OWNED_STATIC(const char, daa7c8)[] = "alias";
TS2_OWNED_STATIC(const char, dbc1a4)[] = "version";
TS2_OWNED_STATIC(const char, dbc374)[] = "end";
TS2_OWNED_STATIC(const char, dcde40)[] = "debug";
TS2_OWNED_STATIC(const char, dd0b2c)[] = "trace";
TS2_OWNED_STATIC(const char, e09304)[] = "log";
TS2_OWNED_STATIC(const char, e48120)[] = "define";
TS2_OWNED_STATIC(const char, e7ae7c)[] = "else";
TS2_OWNED_STATIC(const char, e7dc94)[] = "include";
TS2_OWNED_STATIC(const char, e7dce4)[] = "sinclude";
TS2_OWNED_STATIC(const char, e7dd60)[] = "wildInclude";
TS2_OWNED_STATIC(const char, e7de60)[] = "ignoreErrors";
TS2_OWNED_STATIC(const char, e7dec8)[] = "list";
TS2_OWNED_STATIC(const char, e7df44)[] = "eval";
TS2_OWNED_STATIC(const char, e7dfa0)[] = "assert";
TS2_OWNED_STATIC(const char, e7e02c)[] = "set";
TS2_OWNED_STATIC(const char, e7e07c)[] = "sete";
TS2_OWNED_STATIC(const char, e7e108)[] = "setb";
TS2_OWNED_STATIC(const char, e7e164)[] = "seti";
TS2_OWNED_STATIC(const char, e7e1d8)[] = "setf";
TS2_OWNED_STATIC(const char, e7e258)[] = "setc";
TS2_OWNED_STATIC(const char, e7e2bc)[] = "setv2";
TS2_OWNED_STATIC(const char, e7e32c)[] = "setv3";
TS2_OWNED_STATIC(const char, e7e3a0)[] = "setv4";
TS2_OWNED_STATIC(const char, e7e414)[] = "namespace";
TS2_OWNED_STATIC(const char, e7e46c)[] = "purge";
TS2_OWNED_STATIC(const char, e7e500)[] = "if";
TS2_OWNED_STATIC(const char, e7e52c)[] = "elseif";
TS2_OWNED_STATIC(const char, e7e534)[] = "endif";
TS2_OWNED_STATIC(const char, e7e73c)[] = "enddef";
TS2_OWNED_STATIC(const char, e7e718)[] = "A definition inside a definition"; // own text
TS2_OWNED_STATIC(const char, e7e72c)[] = "Defined already"; // own text
TS2_OWNED_STATIC(const char, e7f474)[] = "A parameter has no name"; // own text
TS2_OWNED_STATIC(const char, e7f48c)[] = "A parameter name is not valid"; // own text
TS2_OWNED_STATIC(const char, e7f4a0)[] = "No such parameter: "; // own text
TS2_OWNED_STATIC(const char, e7e7e4)[] = "undefine";
TS2_OWNED_STATIC(const char, e7e878)[] = "create";
TS2_OWNED_STATIC(const char, e7e9a8)[] = "arrayCreate";
TS2_OWNED_STATIC(const char, e7eab8)[] = "dump";
TS2_OWNED_STATIC(const char, e7ebd0)[] = "showArguments";
TS2_OWNED_STATIC(const char, e7ec40)[] = "debuggerBreak";
TS2_OWNED_STATIC(const char, e7dc9c)[] = "*Reads and runs a script file"; // own text
TS2_OWNED_STATIC(const char, e7dcf0)[] = "*Reads and runs a script file; a missing file is not an error"; // own text
TS2_OWNED_STATIC(const char, e7dd70)[] = "*Reads and runs every script file whose name matches a wild card pattern ('subfolders' searches below too)"; // own text
TS2_OWNED_STATIC(const char, e7de10)[] = "*Closes a block"; // own text
TS2_OWNED_STATIC(const char, e7de70)[] = "*Keeps going after a script error"; // own text
TS2_OWNED_STATIC(const char, e7ded0)[] = "*Lists the commands and functions this parser knows"; // own text
TS2_OWNED_STATIC(const char, e7df4c)[] = "*Runs the argument as a command"; // own text
TS2_OWNED_STATIC(const char, e7dfa8)[] = "*Fails the script unless the argument is true"; // own text
TS2_OWNED_STATIC(const char, e7e030)[] = "*Assigns a variable"; // own text
TS2_OWNED_STATIC(const char, e7e088)[] = "*Assigns a variable one of a list of enumerated values"; // own text
TS2_OWNED_STATIC(const char, e7e110)[] = "*Assigns a variable a boolean"; // own text
TS2_OWNED_STATIC(const char, e7e16c)[] = "*Assigns a variable an integer"; // own text
TS2_OWNED_STATIC(const char, e7e1e0)[] = "*Assigns a variable a floating point number"; // own text
TS2_OWNED_STATIC(const char, e7e260)[] = "*Assigns a variable an RGB or ARGB colour"; // own text
TS2_OWNED_STATIC(const char, e7e2c4)[] = "*Assigns a variable a sequence of 2 numbers"; // own text
TS2_OWNED_STATIC(const char, e7e334)[] = "*Assigns a variable a sequence of 3 numbers"; // own text
TS2_OWNED_STATIC(const char, e7e3a8)[] = "*Assigns a variable a sequence of 4 numbers"; // own text
TS2_OWNED_STATIC(const char, e7e420)[] = "*Opens a namespace scope"; // own text
TS2_OWNED_STATIC(const char, e7e474)[] = "*Removes the variables of a namespace scope"; // own text
TS2_OWNED_STATIC(const char, e7e504)[] = "*Opens a conditional block"; // own text
TS2_OWNED_STATIC(const char, e7e568)[] = "*Another condition of a conditional block"; // own text
TS2_OWNED_STATIC(const char, e7e5fc)[] = "*The last branch of a conditional block"; // own text
TS2_OWNED_STATIC(const char, e7e680)[] = "*Closes a conditional block"; // own text
TS2_OWNED_STATIC(const char, e7e6f8)[] = "*Opens a macro definition"; // own text
TS2_OWNED_STATIC(const char, e7e770)[] = "*Closes a macro definition"; // own text
TS2_OWNED_STATIC(const char, e7e7f0)[] = "*Removes a macro definition"; // own text
TS2_OWNED_STATIC(const char, e7e880)[] = "*Runs a macro definition"; // own text
TS2_OWNED_STATIC(const char, e7e9b4)[] = "*Runs a macro definition a given number of times"; // own text
TS2_OWNED_STATIC(const char, e7ea2c)[] = "*Prints the argument"; // own text
TS2_OWNED_STATIC(const char, e7ea74)[] = "*Writes a log message"; // own text
TS2_OWNED_STATIC(const char, e7eac0)[] = "*Prints this parser's internal state"; // own text
TS2_OWNED_STATIC(const char, e7eb48)[] = "*Turns parser debugging aids on or off"; // own text
TS2_OWNED_STATIC(const char, e7ebe0)[] = "*Prints this command's arguments"; // own text
TS2_OWNED_STATIC(const char, e7ec50)[] = "*Stops in the debugger"; // own text
TS2_OWNED_STATIC(const char, e7ec98)[] = "*Declares the version of the running script"; // own text
TS2_OWNED_STATIC(const char, e7eda0)[] = "*[name] [replacement text] [brief help] [full help] Makes a command name stand for a piece of text."; // own text
TS2_OWNED_STATIC(const char, e7ee18)[] = "alias <name:string> <replacement:string> [<brief help:string> [<full help:string>]]\n    Makes a command name stand for a piece of text.\n"; // own text
TS2_OWNED_STATIC(const char, e7eeb8)[] = "alias for %s"; // own text
TS2_OWNED_STATIC(const char, e7eec8)[] = "%s <arguments>\n    Stands for '%s <arguments>'\n"; // own text
TS2_OWNED_STATIC(const char, db59cc)[] = "Wrong argument count"; // own text
TS2_OWNED_STATIC(const char, e7d628)[] = "No enumeration named '%s'"; // own text
TS2_OWNED_STATIC(const char, e7de20)[] = "Not in a block"; // own text
TS2_OWNED_STATIC(const char, e7e4b0)[] = "Invalid scope '%s'"; // own text
TS2_OWNED_STATIC(const char, e7ecbc)[] = "Script version too old: it has %d, the minimum is %d"; // own text
TS2_OWNED_STATIC(const char, e7ed00)[] = "Script version too new: it has %d, the maximum is %d"; // own text
TS2_OWNED_STATIC(const char, e7e0cc)[] = "No such enumeration value"; // own text
TS2_OWNED_STATIC(const char, e7e820)[] = "Not allowed inside a definition"; // own text
TS2_OWNED_STATIC(const char, e7e834)[] = "No definition named %s"; // own text
TS2_OWNED_STATIC(const char, e7e620)[] = "else with no if/elseif before it"; // own text
TS2_OWNED_STATIC(const char, e7e640)[] = "else after else"; // own text
TS2_OWNED_STATIC(const char, e7e58c)[] = "elseif with no if/elseif before it"; // own text
TS2_OWNED_STATIC(const char, e7e5b0)[] = "elseif after else"; // own text
TS2_OWNED_STATIC(const char, e7e698)[] = "endif with no if/elseif before it"; // own text
TS2_OWNED_STATIC(const char, e7dfe8)[] = "Assertion failed: '%s'"; // own text
TS2_OWNED_STATIC(const char, e7e790)[] = "enddef with no define before it"; // own text
TS2_OWNED_STATIC(const char, e7e8a4)[] = "No definition named '%s'"; // own text
TS2_OWNED_STATIC(const char, e7e8c0)[] = "Unbalanced meta commands: an endif or enddef may be missing."; // own text
TS2_OWNED_STATIC(const char, e7e954)[] = "%s\n      in definition '%s', line %d";
TS2_OWNED_STATIC(const char, e7e924)[] = "\n%s(%d): %s\n      in definition '%s', line %d";

// The parser functions (gz/cParserTexts.h; lane RS): names exact, help texts and the message ours.
TS2_OWNED_STATIC(const char, e83ec4)[] = "no property set";
TS2_OWNED_STATIC(const char, e7f090)[] = "minVersion";
TS2_OWNED_STATIC(const char, e7f104)[] = "maxVersion";
TS2_OWNED_STATIC(const char, e7ef44)[] = "varExists";
TS2_OWNED_STATIC(const char, e7f028)[] = "commandExists";
TS2_OWNED_STATIC(const char, e7efb8)[] = "definitionExists";
TS2_OWNED_STATIC(const char, e7f178)[] = "match";
TS2_OWNED_STATIC(const char, e8401c)[] = "propExists";
TS2_OWNED_STATIC(const char, e7f09c)[] = "*The oldest script version the parser accepts."; // own text
TS2_OWNED_STATIC(const char, e7f110)[] = "*The newest script version the parser accepts."; // own text
TS2_OWNED_STATIC(const char, e7ef50)[] = "*True when the variable has a value"; // own text
TS2_OWNED_STATIC(const char, e7f038)[] = "*True when the parser has the command"; // own text
TS2_OWNED_STATIC(const char, e7efcc)[] = "*True when the definition exists"; // own text
TS2_OWNED_STATIC(const char, e7f180)[] = "*True when the text matches the wild card pattern."; // own text
TS2_OWNED_STATIC(const char, e84028)[] = "<name:string>  true when the property set has the named property"; // own text

// The expression evaluator's built-in names: our table (gz/ExpressionEvaluator.h), the image's names and order.
#pragma comment(linker, "/alternatename:_ts2_rva_e7f590=_ts2_own_eval_builtins")

// The pure tables of cBaseParser's virtual bases, which the hand-built derived parsers store (gz/cBaseParser.h; our
// own, cBaseParserTables.cpp).
#pragma comment(linker, "/alternatename:_ts2_rva_d9b428=?kOwnPureUnknownVTable@cBaseParser@nGZCommandParser@@2QBQBXB")
#pragma comment(linker, "/alternatename:_ts2_rva_db581c=?kOwnPureUnknownVTable@cBaseParser@nGZCommandParser@@2QBQBXB")
#pragma comment(linker, "/alternatename:_ts2_rva_db574c=?kOwnPureParserVTable@cBaseParser@nGZCommandParser@@2QBQBXB")

// cLODCommand's vtable (sg/cLODLevels.h; our own, sg/cLODLevelsTables.cpp; lane VK; the table class's are the compiler's
// since lane 261202a) and the two branch filters' vtables (misc/SmallVirtuals.cpp).
#pragma comment(linker, "/alternatename:_ts2_rva_e7cf54=_ts2_own_vt_e7cf54")
#pragma comment(linker, "/alternatename:_ts2_rva_e7cf60=_ts2_own_vt_e7cf60")
#pragma comment(linker, "/alternatename:_ts2_rva_e76914=?kOwnVTable@cLODCommand@nGZSceneGraph@@2QBQBXB")
TS2_OWNED_STATIC(const char, e6f73c)[] = "LOD"; // cLODCommand's name

// The command parser's own tables (gz/CommandParserTables.h, CommandParserTables.cpp; lane RS): the command bases' and
// cError's (the expression functions have the compiler's).
#pragma comment(linker, "/alternatename:_ts2_rva_e7d72c=_ts2_own_vt_e7d72c")
#pragma comment(linker, "/alternatename:_ts2_rva_e7d758=_ts2_own_vt_e7d758")
#pragma comment(linker, "/alternatename:_ts2_rva_e7d790=_ts2_own_vt_e7d790")

// cMacroDefinition's next definition's id (gz/MacroDefinition.h) and
// nGZCommandParser::cError's formatting buffer (rz/RZFrameworkHelpers.h).
TS2_OWNED_STATIC(uint32_t, 10749a0) = 6;
TS2_OWNED_STATIC(char, 10cb840)[0x800]{};

// The text and file streams' tables: our compiler's (real classes; the output streams lane 261202b, the input file stream
// 261202d); their format cells and hex dump texts and the
// OutputDebugStringA import slot (rz/RZFileStreams.h).
#pragma comment(linker, "/alternatename:_ts2_rva_da2b4c=??_7cRZTextOStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_da2bb0=??_7cRZTextODSStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_da2c14=??_7cRZOFStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_da2c78=??_7cRZIFStream@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_dcf704=??_7cDebugStream@@6B@")
// The image's "\n" (the parser, the text streams, the device dump) and cDebugStream's cell holding it (rz/cDebugStream.h).
TS2_OWNED_STATIC(const char, d9e644)[] = "\n";
TS2_OWNED_STATIC(const char *, 1014980) = ts2_rva_d9e644;
// The cIGZAny tables code of ours still stores by hand (gz/cGZPropertySet.h): our compiler's (gz/cGZAny.cpp).
#pragma comment(linker, "/alternatename:_ts2_rva_d9c654=??_7cIGZAny@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_d9f534=??_7AnyUint32@gz@@6B@")
#pragma comment(linker, "/alternatename:_ts2_rva_d9c670=??_7AnyBoolean@gz@@6B@")
// The import slots cRZThreadSignal's members call through (rz/cRZThreadSignal.h, game/import_slots.h), each holding the
// function this program's own import table resolves.
TS2_OWNED_STATIC(void *, d9a10c) = reinterpret_cast<void *>(::SetEvent);
TS2_OWNED_STATIC(void *, d9a17c) = reinterpret_cast<void *>(::CloseHandle);
TS2_OWNED_STATIC(void *, d9a184) = reinterpret_cast<void *>(::WaitForSingleObject);
TS2_OWNED_STATIC(void *, d9a244) = reinterpret_cast<void *>(::CreateEventA);
TS2_OWNED_STATIC(void *, d9a3d8) = reinterpret_cast<void *>(::ResetEvent);
TS2_OWNED_STATIC(void *, d9a3dc) = reinterpret_cast<void *>(::PulseEvent);
TS2_OWNED_STATIC(cRZSlabAllocatorLarge *, 10cb088){}; // the block pools (rz/RZBlockPool.h), null until first use
TS2_OWNED_STATIC(cRZSlabAllocatorSmall *, 10cb08c){};
TS2_OWNED_STATIC(const char *, ff2414) = ts2_rva_d9b648;
TS2_OWNED_STATIC(const char *, ff2418) = ts2_rva_d9d510;
TS2_OWNED_STATIC(const char *, ff241c) = "%lld";
TS2_OWNED_STATIC(const char *, ff2420) = "%llu";
TS2_OWNED_STATIC(const char *, ff2424) = "%g";
TS2_OWNED_STATIC(const char, da2dcc)[] = "\nHEXDUMP:\n";
TS2_OWNED_STATIC(const char, da2dd8)[] = "%02x ";
TS2_OWNED_STATIC(void *, d9a110) = reinterpret_cast<void *>(::OutputDebugStringA);
// The Steam callback import slots cTSSimulator's overlay callback registers through (ts/cTSSimulator.h): the Steam
// stub's (platform/SteamStub.h).
TS2_OWNED_STATIC(void *, d9a6fc) = reinterpret_cast<void *>(&steamstub::RegisterCallback);
TS2_OWNED_STATIC(void *, d9a710) = reinterpret_cast<void *>(&steamstub::UnregisterCallback);

// The commands' data (gz/CommandParser.h). The log-level table is built in the initialisers below.
TS2_OWNED_STATIC(char, 10f6bc8)[0x800]{};
TS2_OWNED_STATIC(char, 10fa248)[0x800]{};
TS2_OWNED_STATIC(char, 10f9a48)[0x800]{};

// The directory scan's special names (rz/DirectoryScan.h) and the FindNextFileA import slot it calls through.
TS2_OWNED_STATIC(const char *, ff2470) = ".";
TS2_OWNED_STATIC(const char *, ff2474) = "..";
TS2_OWNED_STATIC(void *, d9a238) = reinterpret_cast<void *>(::FindNextFileA);

// The stopwatch's timebase (rz/cRZStopwatchCalibration.h), filled by the calibration object's constructor below, and
// the import slots it and the stopwatch call through. The frequency cache (the cRZTimer section's view) stays null.
// cRZStd's slots (lane FA): their import slots, the debug level, the message box's lock (built and destroyed below, as
// XC slot 9 and its atexit entry do) and the assertions' log group.
TS2_OWNED_STATIC(void *, d9a164) = reinterpret_cast<void *>(::GetEnvironmentVariableA);
TS2_OWNED_STATIC(void *, d9a16c) = reinterpret_cast<void *>(::GetModuleFileNameA);
TS2_OWNED_STATIC(void *, d9a1bc) = reinterpret_cast<void *>(::GetCurrentProcessId);
TS2_OWNED_STATIC(void *, d9a1cc) = reinterpret_cast<void *>(::VirtualQuery);
TS2_OWNED_STATIC(void *, d9a1ec) = reinterpret_cast<void *>(::GetFullPathNameA);
TS2_OWNED_STATIC(void *, d9a568) = reinterpret_cast<void *>(::MessageBoxA);
TS2_OWNED_STATIC(void *, d9a5c0) = reinterpret_cast<void *>(::GetWindowThreadProcessId);
TS2_OWNED_STATIC(void *, d9a5c4) = reinterpret_cast<void *>(::IsWindow);
TS2_OWNED_STATIC(int32_t, 10cb5d4) = 0;
TS2_OWNED_STATIC(const char, da3f88)[] = "ASSERT";
TS2_OWNED_STATIC(cRZStopwatchCalibration, 10cb640){};
TS2_OWNED_STATIC(cRZStopwatchTimebase, 10cb648){};
TS2_OWNED_STATIC(cRZStopwatchTimebase, 10cb678){};
TS2_OWNED_STATIC(uint64_t, ff2480) = 1; // the image's initial value: a frequency of 1 until calibration
TS2_OWNED_STATIC(uint64_t, ff2488) = 1;
TS2_OWNED_STATIC(uint64_t *, 10cb63c){}; // runtime-null: the timers' shared section; its readers do without it (rz/cRZStopwatchCalibration.h)

namespace {

// Runs before the program's own statics (init_seg(lib)), as the game's XC initialisers run before its user code.
#pragma warning(push)
#pragma warning(disable : 4073) // initializers put in library initialization area: intended
#pragma init_seg(lib)
#pragma warning(pop)

struct GeneralAllocatorLifetime {
    GeneralAllocatorLifetime() { ts2_rva_10cb098.Construct(nullptr, 0, 1, 0, nullptr, nullptr); }
    ~GeneralAllocatorLifetime() { ts2_rva_10cb098.Shutdown(); }
};
GeneralAllocatorLifetime gGeneralAllocatorLifetime;

// The block pools' lock (0x10cb090): a static object, constructed and destroyed as the image's XC initialiser and
// atexit entry do.
TS2_OWNED_STATIC(cRZCriticalSection, 10cb090){};

// The import slots the calibration and the stopwatch call through. Defined here, after init_seg(lib), so their
// dynamic initialisers (the address of a dllimport function is read from our own IAT) run before the calibration.
} // namespace
TS2_OWNED_STATIC(void *, d9a188) = reinterpret_cast<void *>(::SleepEx);
TS2_OWNED_STATIC(void *, d9a190) = reinterpret_cast<void *>(::GetCurrentThread);
TS2_OWNED_STATIC(void *, d9a198) = reinterpret_cast<void *>(::SetThreadPriority);
TS2_OWNED_STATIC(void *, d9a19c) = reinterpret_cast<void *>(::GetThreadPriority);
TS2_OWNED_STATIC(void *, d9a1b8) = reinterpret_cast<void *>(::GetCurrentProcess);
TS2_OWNED_STATIC(void *, d9a24c) = reinterpret_cast<void *>(::QueryPerformanceCounter);
TS2_OWNED_STATIC(void *, d9a250) = reinterpret_cast<void *>(::QueryPerformanceFrequency);
TS2_OWNED_STATIC(void *, d9a254) = reinterpret_cast<void *>(::SetPriorityClass);
TS2_OWNED_STATIC(void *, d9a258) = reinterpret_cast<void *>(::GetPriorityClass);
// cRZThread's slots, the log's thread / process queries, cRZProcessMemoryInfo's scan and the directory listing's
// volume query (rz/cRZThreadSlots.size.cpp, rz/nGZLog.size.cpp, rz/cRZProcessMemoryInfo.cpp, ts/DirectoryListing.cpp).
TS2_OWNED_STATIC(void *, d9a18c) = reinterpret_cast<void *>(::QueueUserAPC);
TS2_OWNED_STATIC(void *, d9a194) = reinterpret_cast<void *>(::GetCurrentThreadId);
TS2_OWNED_STATIC(void *, d9a1a0) = reinterpret_cast<void *>(::GetExitCodeThread);
TS2_OWNED_STATIC(void *, d9a1a4) = reinterpret_cast<void *>(::SuspendThread);
TS2_OWNED_STATIC(void *, d9a1a8) = reinterpret_cast<void *>(::ResumeThread);
TS2_OWNED_STATIC(void *, d9a1c4) = reinterpret_cast<void *>(::GetSystemInfo);
TS2_OWNED_STATIC(void *, d9a220) = reinterpret_cast<void *>(::GetVolumeInformationA);
TS2_OWNED_STATIC(void *, d9a2a4) = reinterpret_cast<void *>(::GetSystemTimeAsFileTime);
namespace {

// The stopwatch calibration (0x10cb640, XC slot 105: `mov ecx, 0x10cb640; jmp 0x1c8d8e`, no atexit entry). Only here:
// in a hooked game the image's own initialiser constructs it, and nothing of ours may run it a second time.
struct StopwatchCalibrationInit {
    StopwatchCalibrationInit() { ts2_rva_10cb640.Construct(); }
};
StopwatchCalibrationInit gStopwatchCalibrationInit;

// cRZCallbackTimer's statics: the live timers, their lock, and the default callback thread (.bss in the image).
TS2_OWNED_STATIC(std::set<const cRZCallbackTimer *>, 10f59d8){};
TS2_OWNED_STATIC(cRZCriticalSection, 10f59e0){};
TS2_OWNED_STATIC(alignas(void *) uint8_t, 10f59e8)[0x50]{};

// The name lookup's pending-request list and critical section (rz/cRZNameLookup.h).
TS2_OWNED_STATIC(std::list<RZNameLookupEntry>, 10f4ff0){};
TS2_OWNED_STATIC(cRZCriticalSection, 10f4ff8){};

// The reporter's DbgHelp table.
TS2_OWNED_STATIC(appbase::DbgHelpTable, 10cb000){};
TS2_OWNED_STATIC(uint8_t, 10caffc) = 0;
#pragma comment(lib, "version.lib")
TS2_OWNED_STATIC(void *, d9a5e8) = reinterpret_cast<void *>(::GetFileVersionInfoA);
TS2_OWNED_STATIC(void *, d9a5ec) = reinterpret_cast<void *>(::VerQueryValueA);
TS2_OWNED_STATIC(void *, d9a5f0) = reinterpret_cast<void *>(::GetFileVersionInfoSizeA);
// The memory report's heap list, count object, constructed instance, and report writer (rz/cRZMemoryReport.h).
TS2_OWNED_STATIC(std::vector<MemoryReportHeap *>, 1103054){};
TS2_OWNED_STATIC(CountFromOne *, 1103060){};
TS2_OWNED_STATIC(cRZMemoryReport *, 1103064){};
TS2_OWNED_STATIC(MemoryReportWriter, 1103068){};
TS2_OWNED_STATIC(int32_t, 110319c){};

// cRZStd's message-box lock (0x10cb5cc), a static object: XC slot 9 (0x13836f) and its atexit entry 0xd90741.
TS2_OWNED_STATIC(cRZCriticalSection, 10cb5cc){};

// Fills the wide file function table as 0x1c0d9b does on an NT system (always now): kernel32's entries, linked directly.
struct WideFileFunctionsInit {
    WideFileFunctionsInit()
    {
        rz::WideFileFunctions &t = ts2_rva_10cb5e0;
        t.createFile = reinterpret_cast<rz::Proc>(::CreateFileW);
        t.copyFile = reinterpret_cast<rz::Proc>(::CopyFileW);
        t.moveFileEx = reinterpret_cast<rz::Proc>(::MoveFileExW);
        t.findFirstFile = reinterpret_cast<rz::Proc>(::FindFirstFileW);
        t.deleteFile = reinterpret_cast<rz::Proc>(::DeleteFileW);
        t.getFileAttributes = reinterpret_cast<rz::Proc>(::GetFileAttributesW);
        t.setFileAttributes = reinterpret_cast<rz::Proc>(::SetFileAttributesW);
        t.getLongPathNameA = reinterpret_cast<rz::Proc>(::GetLongPathNameA);
        t.getLongPathName = reinterpret_cast<rz::Proc>(::GetLongPathNameW);
        t.getTempPath = reinterpret_cast<rz::Proc>(::GetTempPathW);
        t.getDiskFreeSpaceExA = reinterpret_cast<rz::Proc>(::GetDiskFreeSpaceExA);
        t.getDiskFreeSpaceEx = reinterpret_cast<rz::Proc>(::GetDiskFreeSpaceExW);
        t.wide = true;
    }
};
WideFileFunctionsInit gWideFileFunctionsInit;

// Fills the wide directory function table as 0x1c4830 does on an NT system: kernel32's entries and shell32's
// SHGetFolderPathW, linked directly.
struct WideDirectoryFunctionsInit {
    WideDirectoryFunctionsInit()
    {
        rz::WideDirectoryFunctions &t = ts2_rva_10cb614;
        t.moveFileEx = reinterpret_cast<rz::Proc>(::MoveFileExW);
        t.findFirstFile = reinterpret_cast<rz::Proc>(::FindFirstFileW);
        t.findNextFile = reinterpret_cast<rz::Proc>(::FindNextFileW);
        t.createDirectory = reinterpret_cast<rz::Proc>(::CreateDirectoryW);
        t.removeDirectory = reinterpret_cast<rz::Proc>(::RemoveDirectoryW);
        t.getWindowsDirectory = reinterpret_cast<rz::Proc>(::GetWindowsDirectoryW);
        t.shGetFolderPath = reinterpret_cast<rz::Proc>(::SHGetFolderPathW);
        t.wide = true;
    }
};
WideDirectoryFunctionsInit gWideDirectoryFunctionsInit;

// The command parser's token separators and log levels (gz/CommandParser.h), as the image's static data and its XC
// initialiser (0x13f530, a NameValueTable of the five level names) have them; destroyed at exit as the image's atexit does.
} // namespace
TS2_OWNED_STATIC(std::string, 107479c)(" \t\n\r");
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f9a30){};
namespace {
struct LogLevelsLifetime {
    LogLevelsLifetime()
    {
        static const NameValueEntry kLevels[] = {
            {"always", 4}, {"error", 2}, {"warning", 3}, {"info", 5}, {"debug", 6}, {nullptr, 0}};
        static_assert(sizeof(nGZCommandParser::EnumTable) == sizeof(NameValueTable), "the log levels are a name table");
        reinterpret_cast<NameValueTable *>(&ts2_rva_10f9a30)->Construct(kLevels);
    }
};
LogLevelsLifetime gLogLevelsLifetime;

} // namespace

// Audio: the MMX flag and the resampler's tables (audio/MmxResampleTables.h; .bss, filled by its initialiser).
TS2_OWNED_STATIC(uint32_t, 11032d8){};
TS2_OWNED_STATIC(uint8_t, 11033b8)[0x4000]{};

// Gimex: the codec lock (gz/Gimex.h; built in game by an XC initialiser), the FSH fitters' scratch and the single-colour
// table (gz/GimexFshEncode.h), the bits per channel and the three interpolation positions.
TS2_OWNED_STATIC(cRZCriticalSection, 10e6918){};
TS2_OWNED_STATIC(double, 10ebb20)[5]{};
TS2_OWNED_STATIC(double, 10ebb48)[5][16]{};
TS2_OWNED_STATIC(double, 10eb3b0)[16][3]{};
TS2_OWNED_STATIC(double, 10eb530)[16][3]{};
TS2_OWNED_STATIC(double, 10eb6b0)[3]{};
TS2_OWNED_STATIC(double, 10eb6c8)[16][3]{};
TS2_OWNED_STATIC(double, 10eb848)[16][3]{};
TS2_OWNED_STATIC(double, 10eb9c8)[16]{};
TS2_OWNED_STATIC(double, 10eba48)[3]{};
TS2_OWNED_STATIC(double, 10eba60)[3]{};
TS2_OWNED_STATIC(double, 10eba78)[3]{};
TS2_OWNED_STATIC(double, 10eba90)[3]{};
TS2_OWNED_STATIC(double, 10ebaa8)[2]{};
TS2_OWNED_STATIC(double, 10ebab8)[2][2][3]{};
TS2_OWNED_STATIC(double, 10ebb18){};
TS2_OWNED_STATIC(const int32_t, 105dea0)[3] = {5, 6, 5};
TS2_OWNED_STATIC(const gimex::fsh::SingleColourMix, 105deac)[3] = {{1, 0, 0, 1}, {1, 1, 0, 2}, {1, 2, 1, 3}};
TS2_OWNED_STATIC(double, 10e9840)[3]{};
TS2_OWNED_STATIC(uint8_t, 10e9858)[256 * 27]{};
TS2_OWNED_STATIC(int32_t, 10eb358){};
TS2_OWNED_STATIC(double, 10eb360)[2]{};
// The Gimex factory's cached services and IJL load state (gz/cGZGimexFactory.size.cpp).
TS2_OWNED_STATIC(void *, 10e6924){};
TS2_OWNED_STATIC(void *, 10e6928){};
TS2_OWNED_STATIC(uint8_t, 10e692c){};
TS2_OWNED_STATIC(HMODULE, 10e6930){};

// Scene graph: the blend-interval pool (sg/cBlendInterval.cpp: element size, block size, blocks, free list), the in-place
// path strategy's instance, and the system's record for an unknown attribute id (sg/cTSSGSystemBehavior.cpp).
TS2_OWNED_STATIC(uint32_t, 1068260) = 0x30;
TS2_OWNED_STATIC(uint32_t, 1068264) = 0x1800;
TS2_OWNED_STATIC(void *, 1068268){};
TS2_OWNED_STATIC(void *, 106826c){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cPathStrategyCubic *, 10f5d08){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cPathStrategyInPlace *, 10f5d0c){};
TS2_OWNED_STATIC(const nGZEvent::cEventAttribute, ff7848) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0};

// The world DB cell (world/WorldService.h) and the autonomy helpers' factor table, its ready byte, the tree-flag cache
// (built in game by an XC initialiser) and the action-string byte (simantics/AutonomyHelpers.cpp).
TS2_OWNED_STATIC(void *, 10cc45c){};
// The scene graph system and its scene manager (sg/SgSystemService.h).
TS2_OWNED_STATIC(void *, 10cc458){};
TS2_OWNED_STATIC(void *, 10cc460){};
TS2_OWNED_STATIC(float, 10cc5a0)[3]{}; // a new playing sound's points (.bss)
TS2_OWNED_STATIC(void *, 10cc29c){}; // the scene graph system's cache
TS2_OWNED_STATIC(void *, 10cc2b4){}; // the level service's
TS2_OWNED_STATIC(float, 10dac68)[4 * 4]{};
TS2_OWNED_STATIC(uint8_t, 10dac5a){};
TS2_OWNED_STATIC(TreeFlagCache, 10dac2c){};
TS2_OWNED_STATIC(uint8_t, 10da96c){};
TS2_OWNED_STATIC(int32_t, 10da95c){}; // cTSInteraction::kSerialCounter (simantics/cTSInteraction.h)
TS2_OWNED_STATIC(float, 1014400) = 5.0f;
TS2_OWNED_STATIC(float, 1014404) = 10.0f;
TS2_OWNED_STATIC(uint32_t, 1014408) = 1; // feature bits (src/ts/cTSPersonSlice5.cpp; bit 2 enables linked Sim rows)
TS2_OWNED_STATIC(float, 101450c) = 0.2f;
TS2_OWNED_STATIC(float, 1014510) = 0.05f;
TS2_OWNED_STATIC(float, 1014514) = 0.1f;
TS2_OWNED_STATIC(int32_t, 1014518) = 10;
TS2_OWNED_STATIC(uint32_t, 101451c) = 3; // random worst motive count (simantics/PrimPerson.h)
TS2_OWNED_STATIC(int32_t, 1014520) = 200;
TS2_OWNED_STATIC(int32_t, 1014524) = 7;
TS2_OWNED_STATIC(int32_t, 1014528) = 3600;
TS2_OWNED_STATIC(float, 1014530) = 2.0f;
TS2_OWNED_STATIC(int32_t, 10dac40){};
TS2_OWNED_STATIC(int32_t, 10dac44){};
// Remaining autonomy tuning globals written by cTSAutonomyConstantsClient::Load (src/ts/cTSAutonomyConstantsClient.h).
TS2_OWNED_STATIC(float, 101440c) = 0.33f;
TS2_OWNED_STATIC(float, 101452c) = 0.1f;
TS2_OWNED_STATIC(float, 1014534) = 4.0f;
TS2_OWNED_STATIC(float, 1014538) = 4.0f;
TS2_OWNED_STATIC(float, 101453c) = 1.0f;
TS2_OWNED_STATIC(float, 1014540) = 4.0f;
TS2_OWNED_STATIC(float, 1014544) = 1.0f;
TS2_OWNED_STATIC(float, 1014548) = 4.0f;
TS2_OWNED_STATIC(float, 101454c) = 1.0f;
TS2_OWNED_STATIC(float, 1014550) = 4.0f;
TS2_OWNED_STATIC(float, 1014554) = 2.0f;
TS2_OWNED_STATIC(float, 1014558) = 2.0f;
TS2_OWNED_STATIC(float, 101455c) = 2.0f;
TS2_OWNED_STATIC(float, 1014560) = 2.0f;
TS2_OWNED_STATIC(float, 1014564) = 2.0f;
TS2_OWNED_STATIC(float, 1014568) = 1.0f;
TS2_OWNED_STATIC(float, 101456c) = 1.0f;
TS2_OWNED_STATIC(float, 1014570) = 1.0f;
TS2_OWNED_STATIC(int32_t, 1014984) = 25;
TS2_OWNED_STATIC(int32_t, 10dac48){};
TS2_OWNED_STATIC(int32_t, 10dac4c){};

// ---- RVA-sorted owned statics (tools/py -I tools/ownedcheck.py --add; keep sorted by RVA) ----
TS2_OWNED_STATIC(const char, d9d538)[] = ""; // own text
TS2_OWNED_STATIC(const char, d9d544)[] = ""; // own text
TS2_OWNED_STATIC(const char, d9d548)[] = ""; // own text
TS2_OWNED_STATIC(const char, d9d54c)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30e8)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30f0)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30f8)[] = ""; // own text
TS2_OWNED_STATIC(const char, da30fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, da3100)[] = ""; // own text
TS2_OWNED_STATIC(const char, da3104)[] = ""; // own text
TS2_OWNED_STATIC(const char, da3108)[] = ""; // own text
TS2_OWNED_STATIC(const char, da310c)[] = ""; // own text
TS2_OWNED_STATIC(const char, da3110)[] = ""; // own text
TS2_OWNED_STATIC(const char, da3114)[] = ""; // own text
TS2_OWNED_STATIC(const char, da31d4)[] = ""; // own text
TS2_OWNED_STATIC(const char, db0888)[] = ""; // own text
TS2_OWNED_STATIC(const char, df3b38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095ac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095b0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095b8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095c4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095c8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095d0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095d8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095e0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e095f8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09600)[] = ""; // own text
TS2_OWNED_STATIC(const char, e0960c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09614)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09620)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09628)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09630)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09638)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09640)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09648)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09654)[] = ""; // own text
TS2_OWNED_STATIC(const char, e0965c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e09668)[] = ""; // own text
TS2_OWNED_STATIC(const char, e51e74)[] = ""; // own text
TS2_OWNED_STATIC(const char, e51e90)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f278)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f280)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f28c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f294)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f29c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2a4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2ac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2bc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2c4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2cc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2d4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2dc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2e8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2f0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f2fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f308)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f320)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f334)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f348)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f350)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f358)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f360)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f368)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f374)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f380)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f38c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f394)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f39c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3a8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3c8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3d0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3dc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3e4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f3f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f404)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f414)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f424)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f434)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f444)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f454)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f45c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f468)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f474)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f47c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f488)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f494)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f49c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f4a4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f4b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f4c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f4c8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f538)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f59c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f5d4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f5dc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f5e8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f5f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f5fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f604)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f60c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f618)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f620)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f628)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f630)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f63c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f644)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f654)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f65c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f664)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f66c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f674)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f67c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f684)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f68c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f698)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6a4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6ac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6bc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6c4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6cc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6d4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6dc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6e4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f6fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f708)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f714)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f71c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f728)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f730)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f73c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f744)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f74c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f758)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f764)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f770)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f778)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f780)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f78c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f794)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7a0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7a8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7b0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7d0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7d8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7e4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f7fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f804)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f80c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f818)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f820)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f82c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f834)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f840)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f848)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f854)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f860)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f86c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f874)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f87c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f884)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f88c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f894)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8a0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8a8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8b0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8b8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8d0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8dc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f8fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f908)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f910)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f918)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f920)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f92c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f938)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f940)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f94c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f954)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f95c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f968)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f974)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f980)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f98c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f994)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9a0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9ac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9c8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9d4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9e0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9f9fc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa04)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa0c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa14)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa1c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa24)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa30)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa3c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa48)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa54)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa60)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa6c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa78)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa84)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa90)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fa9c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9faa8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fab4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fac0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9facc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fad8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fae4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9faf0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fafc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb08)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb14)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb20)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb28)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb2c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb30)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb34)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb3c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb40)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb44)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb48)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb4c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb50)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb54)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb58)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb5c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb60)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb64)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb68)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb6c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb70)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb74)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb78)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb7c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb84)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb88)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb8c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb90)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb94)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fb9c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fba4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fba8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbb0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbb4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbb8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbbc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbc0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbc4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbc8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbcc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbd0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbd4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbd8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbdc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbe0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbe4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbe8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbf0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbf4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbf8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fbfc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc00)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc04)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc08)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc0c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc10)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc18)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc1c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc20)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc24)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc2c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc30)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc34)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc3c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc40)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc44)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc48)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc4c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc50)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc58)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc60)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc68)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc70)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc78)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc80)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc84)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc8c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc94)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fc9c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fca8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcb0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcbc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcc8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcd0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcd8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fce0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fce4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcec)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcf4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fcfc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd08)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd10)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd18)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd20)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd28)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd30)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd40)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd48)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd54)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd5c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd68)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd74)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd7c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd88)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd90)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fd98)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fda0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fda8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdb4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdbc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdc8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdd4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fddc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fde8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdf0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdf4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fdfc)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe04)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe08)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe14)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe1c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe28)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe30)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe40)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe48)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe54)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe5c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe68)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe74)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe7c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe88)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fe94)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fea0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9feac)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9feb4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fec0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fec8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fed0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fed8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fee4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fef0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fef8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff00)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff08)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff10)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff14)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff1c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff24)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff2c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff38)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff40)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff4c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff58)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff60)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff68)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff70)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff7c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff88)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff90)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ff9c)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffa8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffb8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffc4)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffd0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffd8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffe0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9ffe8)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fff0)[] = ""; // own text
TS2_OWNED_STATIC(const char, e9fff8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0000)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0008)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0010)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0018)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0020)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0028)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0030)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0038)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0040)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0048)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0050)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0058)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0060)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0068)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0070)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0078)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0080)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0088)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0090)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0098)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00a0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00a8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00b0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00b8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00c0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00c8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00d0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00d8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00e0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00ec)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00f0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00f4)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea00f8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0100)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0108)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea010c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0110)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0114)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0118)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea011c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0120)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0124)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0128)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea012c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0130)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0134)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0138)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea013c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0140)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0144)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0148)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea014c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0150)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0154)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0158)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea015c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0160)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0164)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0168)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea016c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0170)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0174)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0178)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea017c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0180)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0188)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea018c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0190)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0194)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0198)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01a0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01a4)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01a8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01ac)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01b0)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01b4)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01b8)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01bc)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea01c4)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea020c)[] = ""; // own text
TS2_OWNED_STATIC(const char, ea0210)[] = ""; // own text
TS2_OWNED_STATIC(const char *, ff9074) = "current-pose"; // LocomotableFollow EndPose IK pose name
TS2_OWNED_STATIC(float, ffd918)[3] = {0.0f, 0.0f, 1.0f}; // nTSSG lighting: the up normal
TS2_OWNED_STATIC(float, ffd994)[3] = {1.0f, 1.0f, 1.0f}; // nTSSG lighting: the grey a light set lerps towards
// nTSSG lighting: the switch rows as the image's .data holds them once the static initialisers 174-184 have run (each
// value, then its settings key; Init and Shutdown register and unregister each row under that key).
TS2_OWNED_STATIC(nTSSG::LightingOption, ffde30)[nTSSG::LightingOption::kCount] = {
    {gz::AnyBoolean(1), "lightingEnabled"},     {gz::AnyBoolean(1), "portalLighting"},
    {gz::AnyBoolean(1), "heightMapShadows"},    {gz::AnyBoolean(1), "floorAndWallNormalMapping"},
    {gz::AnyBoolean(0), "lerpLights"},          {gz::AnyBoolean(0), "testLightingUpdates"},
    {gz::AnyBoolean(0), "incrementalLighting"}, {gz::AnyBoolean(0), "useDirtyTiles"},
    {gz::AnyBoolean(0), "debugDirtyTiles"},     {gz::AnyBoolean(0), "allObjectLightsOn"},
    {gz::AnyBoolean(0), "integratedShadows"}};
TS2_OWNED_STATIC(uint8_t, 10091c8) = {1}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(uint32_t, 1009c54) = {0x30365056}; // the preferred capture codec's fcc ('VP60')
TS2_OWNED_STATIC(float, 100c870)[3] = {0.0f, 0.0f, 1.0f}; // the up axis (sg/FloorReflection.h)
TS2_OWNED_STATIC(const char *, 1011cb4) = "CT - Can Be Put In Personal Inventory Global Check"; // cTSPerson slot 153: the global check tree name
TS2_OWNED_STATIC(const char *, 1011cb8) = "CT - Can Be Put In Personal Inventory"; // cTSPerson slot 153: the object's own tree name
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x3c>, 1016994){}; // cTSTreeStackElem's pool (simantics/TreeFrame.h)
// SGUtilitiesDynamics.cpp: skeleton kind table ({cRZString, float}[4], XC slot 624 / 0x13f3a0).
// Entry 0 ("auskel") carries its vtable/size/capacity/scale in the image's .data before XC 624 runs; entries 1-3 are
// populated by XC 624. POD union storage with SSO text avoids class-valued static ctors/dtors and heap allocations so
// standalone works cleanly both before and after static init.
struct SkeletonKindEntry {
    const void *vtable; // +0x00: cRZString::OwnVTable()
    char text[16];      // +0x04: MSVC std::string SSO buffer
    uint32_t size;      // +0x14
    uint32_t capacity;  // +0x18
    uint32_t refCount;  // +0x1c: cRZString::mRefCount
    float scale;        // +0x20
};
union SkeletonKindStorageSlot {
    SkeletonKindEntry entry;
    uint8_t bytes[0x24];
};
static_assert(sizeof(cRZString) == 0x20, "cRZString layout");
static_assert(sizeof(SkeletonKindEntry) == 0x24, "SkeletonKindEntry layout");
static_assert(offsetof(SkeletonKindEntry, refCount) == 0x1c, "SkeletonKindEntry refCount offset");
static_assert(offsetof(SkeletonKindEntry, scale) == 0x20, "SkeletonKindEntry scale offset");
static_assert(sizeof(SkeletonKindStorageSlot) == 0x24, "SkeletonKindStorageSlot layout");
TS2_OWNED_STATIC(const char *, 10171cc) = "c5702693-eddc-467f-832a-f5746c798bc9"; // GenericSimCall case 41
TS2_OWNED_STATIC(SkeletonKindStorageSlot, 1071460)[4] = {
    {{&ts2_cRZString_vftable, "auskel", 6, 15, 0, 1.0f}},
    {{&ts2_cRZString_vftable, "tuskel", 6, 15, 0, 1.0f}},
    {{&ts2_cRZString_vftable, "cuskel", 6, 15, 0, 0.6f}},
    {{&ts2_cRZString_vftable, "puskel", 6, 15, 0, 0.4f}},
};
TS2_OWNED_STATIC(uint32_t, 107eef0) = 0x74; // meta-particle pool: node size (ts/cTSMetaParticlesEffect.h)
TS2_OWNED_STATIC(uint32_t, 107eef4) = 0x3a00; // meta-particle pool: chunk bytes
TS2_OWNED_STATIC(void *, 107eef8){}; // meta-particle pool: chunk list
TS2_OWNED_STATIC(void *, 107eefc){}; // meta-particle pool: free list
TS2_OWNED_STATIC(const char *, 1085d64) = "ALL"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d6c) = "ERROR"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d74) = "WARNING"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d7c) = "ALWAYS"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d84) = "INFO"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d8c) = "DEBUG"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d94) = "NONE"; // rz/nGZLog.h: level name
TS2_OWNED_STATIC(const char *, 1085d98) = "NoGroup"; // rz/nGZLog.h: the reserved no-group name
TS2_OWNED_STATIC(const char *, 1085d9c) = "AnyGroup"; // rz/nGZLog.h: the reserved any-group name
TS2_OWNED_STATIC(const char *, 1085da0) = "NoPreset"; // rz/nGZLog.h: the formatter's default preset name
TS2_OWNED_STATIC(uint32_t, 1085da4) = 1; // rz/nGZLog.h: how deep a log write may nest per thread
TS2_OWNED_STATIC(void *, 10cb074){}; // AppBase.size.cpp: the lazily looked-up IsDebuggerPresent
TS2_OWNED_STATIC(uint8_t, 10cb078){}; // AppBase.size.cpp: the cached IsDebuggerPresent answer
// Intentionally replaces 0xc2a36e (STEAMAPPS_INTERFACE_VERSION008 at 0xe98588) for standalone builds.
static void __cdecl InitSteamAppsContext(void **out)
{
    *out = steamstub::FindOrCreateUserInterface(steamstub::GetHSteamUser(), "STEAMAPPS_INTERFACE_VERSION008");
}
static void __cdecl InitSteamUserContext(void **out)
{
    *out = steamstub::FindOrCreateUserInterface(steamstub::GetHSteamUser(), "SteamUser023");
}
TS2_OWNED_STATIC(appinit::SteamContext, 1081a7c){&InitSteamUserContext, 0, nullptr}; // WinMain: ISteamUser context
TS2_OWNED_STATIC(appinit::SteamContext, 1081a88){&InitSteamAppsContext, 0, nullptr}; // AppInit: ISteamApps context

// WinMain / cTSAppFWHelpers owned statics & import slots.
TS2_OWNED_STATIC(uint8_t, 10dac2b){}; // cTSPerson slot 165: the BCON tables below are loaded
TS2_OWNED_STATIC(int16_t, 10dac50)[5]{}; // cTSPerson slot 165: BCON 0x1016 of object def 0xd216ee01
TS2_OWNED_STATIC(int16_t, 10dac5c)[4]{}; // cTSPerson slot 165: thresholds from global BCON 0x17f
TS2_OWNED_STATIC(cRZString, 10fb08c)[20]{};
// The application's name (window title, message-box caption, and ModuleName() for cTSSaveGameInfo::Fill / CheckCDDrive's
// Maxis.ini section; no path or registry key uses it) and the fatal graphics errors' messages. These are shown until
// cTSAppFW::LoadStringTableTexts puts the game's string tables' texts in their place. The Direct3D one is a format: like the
// game's, its one conversion is the exception's text.
TS2_OWNED_STATIC(cRZString, 10fda54)("The Sims 2 (TS2Decomp)"); // own text
TS2_OWNED_STATIC(cRZString, 10fda74)("The game has to close: a Direct3D call failed (%s)."); // own text
TS2_OWNED_STATIC(cRZString, 10fda94)("The game has to close: Direct3D 9 could not be started."); // own text
TS2_OWNED_STATIC(cRZString, 10fdab4)("The game has to close: no graphics adapter it can use was found."); // own text
TS2_OWNED_STATIC(cRZString, 10fdad4)("The game has to close: the graphics driver reported an internal error."); // own text
TS2_OWNED_STATIC(cRZString, 10fdaf4)("The game has to close: drawing failed."); // own text
TS2_OWNED_STATIC(const char, e98abc)[] = "Steam Initialization Failed.";
TS2_OWNED_STATIC(const char, e98adc)[] = "The game failed to launch from Steam."; // own text

TS2_OWNED_STATIC(void *, 10dfb80) = nullptr;
TS2_OWNED_STATIC(DWORD, 104f89c) = FLS_OUT_OF_INDEXES;
TS2_OWNED_STATIC(winmaininfra::MemoryReportStorageSlot, 10fda2c){};
TS2_OWNED_STATIC(winmaininfra::FrameworkStorageSlot, 10fdb50){};
TS2_OWNED_STATIC(int32_t, 10fdce8) = 0;
TS2_OWNED_STATIC(winmaininfra::AppStorageSlot, 10fdcf0){};
TS2_OWNED_STATIC(int32_t, 10fdf58) = 0;
TS2_OWNED_STATIC(void *, d9a130) = reinterpret_cast<void *>(::LocalFree);
TS2_OWNED_STATIC(void *, d9a134) = reinterpret_cast<void *>(::FormatMessageA);
TS2_OWNED_STATIC(void *, d9a1c0) = reinterpret_cast<void *>(::TerminateProcess);
TS2_OWNED_STATIC(void *, d9a2d8) = reinterpret_cast<void *>(::ExitProcess);
TS2_OWNED_STATIC(void *, d9a328) = reinterpret_cast<void *>(::GetModuleFileNameW);
TS2_OWNED_STATIC(void *, d9a330) = reinterpret_cast<void *>(::GetTempPathW);
TS2_OWNED_STATIC(void *, d9a398) = reinterpret_cast<void *>(::GetCommandLineW);
TS2_OWNED_STATIC(void *, d9a3e8) = reinterpret_cast<void *>(::LocalAlloc);
TS2_OWNED_STATIC(void *, d9a700) = reinterpret_cast<void *>(&steamstub::ContextInit);
TS2_OWNED_STATIC(void *, d9a708) = reinterpret_cast<void *>(&steamstub::Shutdown);
TS2_OWNED_STATIC(void *, d9a70c) = reinterpret_cast<void *>(&steamstub::SteamAPIInit);
#pragma comment(lib, "advapi32.lib")
TS2_OWNED_STATIC(void *, d9a004) = reinterpret_cast<void *>(::InitializeSecurityDescriptor);
TS2_OWNED_STATIC(void *, d9a008) = reinterpret_cast<void *>(::InitializeAcl);
TS2_OWNED_STATIC(void *, d9a00c) = reinterpret_cast<void *>(::GetLengthSid);
TS2_OWNED_STATIC(void *, d9a010) = reinterpret_cast<void *>(::FreeSid);
TS2_OWNED_STATIC(void *, d9a014) = reinterpret_cast<void *>(::DuplicateToken);
TS2_OWNED_STATIC(void *, d9a018) = reinterpret_cast<void *>(::AllocateAndInitializeSid);
TS2_OWNED_STATIC(void *, d9a01c) = reinterpret_cast<void *>(::AddAccessAllowedAce);
TS2_OWNED_STATIC(void *, d9a020) = reinterpret_cast<void *>(::AccessCheck);
TS2_OWNED_STATIC(void *, d9a034) = reinterpret_cast<void *>(::SetSecurityDescriptorOwner);
TS2_OWNED_STATIC(void *, d9a038) = reinterpret_cast<void *>(::SetSecurityDescriptorGroup);
TS2_OWNED_STATIC(void *, d9a04c) = reinterpret_cast<void *>(::OpenThreadToken);
TS2_OWNED_STATIC(void *, d9a050) = reinterpret_cast<void *>(::SetSecurityDescriptorDacl);
TS2_OWNED_STATIC(void *, d9a05c) = reinterpret_cast<void *>(::OpenProcessToken);
TS2_OWNED_STATIC(void *, d9a060) = reinterpret_cast<void *>(::IsValidSecurityDescriptor);
TS2_OWNED_STATIC(class cITSAppCommon *, 10cc040){}; // AppInit: cached common impl
TS2_OWNED_STATIC(void *, 10cc288){}; // TSGlobals cache (rz/Singleton_20ddfb.size.cpp)
TS2_OWNED_STATIC(void *, 10cc28c){}; // GetCachedSingletonB cache (rz/StaticGetters2.cpp)
TS2_OWNED_STATIC(void *, 10cc298){}; // GetWorldDB cache (rz/StaticGetters.size.cpp)
TS2_OWNED_STATIC(void *, 10cc2a0){}; // GetUIServiceManager cache (rz/StaticGetters2.cpp)
TS2_OWNED_STATIC(void *, 10cc2a4){}; // GetCachedPaintingService cache
TS2_OWNED_STATIC(void *, 10cc2a8){}; // GetGameStateController cache (rz/StaticGetters2.cpp)
TS2_OWNED_STATIC(void *, 10cc2ac){}; // GetCachedSimulator cache
TS2_OWNED_STATIC(void *, 10cc2b0){}; // GetWallPartitions cache (rz/StaticGetters.size.cpp)
TS2_OWNED_STATIC(void *, 10cc2b8){}; // CachedRouteManager cache (rz/Singleton_20ddfb.size.cpp)
TS2_OWNED_STATIC(void *, 10cc2c8){}; // GetCachedSceneGraphSystem cache
TS2_OWNED_STATIC(void *, 10cc2d0){}; // GetCachedTextureManager cache
TS2_OWNED_STATIC(void *, 10cc2d4){}; // GetCachedCatalog cache (rz/Singleton_20ddfb.size.cpp)
TS2_OWNED_STATIC(void *, 10cc2d8){}; // the persist resource manager cache (rz/ServiceGetters.h)
TS2_OWNED_STATIC(void *, 10cc2dc){}; // GetSecondLanguageService cache (rz/ServiceGetters.h)
TS2_OWNED_STATIC(uint32_t, 10cca44){}; // nTSSG::cAnimatable play track id counter
TS2_OWNED_STATIC(uint32_t, 10cca48){}; // nTSSG::cAnimatable reach track id counter
TS2_OWNED_STATIC(uint32_t, 10d92dc){}; // cSceneManager slot 23's call counter (sg/cSceneManager.h)
TS2_OWNED_STATIC(cRZRandom, 10d93f0){}; // the lighting's jitter source (sg/cLightingManagerDetail.h); src/app/StaticInitObjects.cpp seeds it
TS2_OWNED_STATIC(float, 10d9424)[3]{}; // nTSSG lighting: the zero vector (.bss)
TS2_OWNED_STATIC(uint8_t, 10d9d18) = {}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(uint8_t, 10d9d19) = {}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(uint32_t, 10d9d1c) = {}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(uint32_t, 10d9d20) = {}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(uint8_t, 10d9d24) = {}; // the dynamic render strategy's debug switches / outline kinds
TS2_OWNED_STATIC(startupobj::ZeroedVector20, 10da238){}; // the water depth curve: empty here; the render-parameter reader 0x3b7c40 fills it (no standalone start-up runs the image's static initialisers)
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x3c>, 10f620c){}; // cLooseOctreePartitionNode's pool
TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x10>, 10f6218){}; // cLooseOctreePartitionNode's pool

TS2_OWNED_STATIC(HMODULE, 10caff4){};                  // psapi.dll
TS2_OWNED_STATIC(class cIGZRealtimeDebugDisplay *, 10f51a0){}; // the realtime debug display
TS2_OWNED_STATIC(cITSCommonSystem *, 10faf64){}; // GetCachedCommonSystem cache (rz/ServiceGetters.cpp)
TS2_OWNED_STATIC(void *, 10faf6c){}; // the persist system cache (rz/ServiceGetters.h)
TS2_OWNED_STATIC(cIGZUnknown *, 10faf84){}; // GetCachedEffectsManager cache (rz/ServiceGetters.cpp)
TS2_OWNED_STATIC(uint32_t, 10faf94){}; // AppInit: option flag mask
TS2_OWNED_STATIC(void *, 10f5d04){}; // nGZSceneDBAnim::cPathStrategyLinear singleton instance
TS2_OWNED_STATIC(float, 10fd35c)[3]{}; // meta-particles: the no-preferred-direction vector
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::XPrimParam>, 10fd4c4){}; // XPrimParam
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSWantInstance>, 1015d58){}; // cTSWantInstance
TS2_OWNED_STATIC(uint8_t, 11074ba) = 0; // rz/nGZLog.h: nonzero turns logging off
// cChannelData's fixed-size pool: in the image's .data, not .bss (element size 0x2c and block size 0x1600 preset, no
// blocks, empty free list), so its value-initialisation takes cChannelDataPool's member defaults rather than zero.
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelDataPool, 10632a8){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cEventKeyPool, 10632b8){}; // cEventKey's fixed-size pool
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<1> *, 10f5b60){}; // the channel types' singletons
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<2> *, 10f5b64){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<3> *, 10f5b68){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<4> *, 10f5b6c){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeXYZ *, 10f5b74){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeQ *, 10f5b88){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategy *, 10f5b98){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategyXYZ *, 10f5b9c){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelStrategyQ *, 10f5ba0){};
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberOutletQPool, 1064314){}; // the Q outlet record pool
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberOutletXYZPool, 1064604){}; // the XYZ outlet record pool
TS2_OWNED_STATIC(nGZSceneDBAnim::ChannelTypeTable, 10f5ea4){}; // the channel class-object table

// Uber channel pools (src/sg/AnimChannels.h).
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 1064be8){0x164, 0xb200, nullptr, nullptr}; // cChannelUberQ
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 1064ed8){0xd4, 0x6a00, nullptr, nullptr};  // cChannelUberXYZ
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelUberPool, 10651c8){0xdc, 0x6e00, nullptr, nullptr};  // cChannelUberAttribute

// cChannelFunctionHair pool and globals (src/sg/cChannelFunctionHair.h).
TS2_OWNED_STATIC(nGZSceneDBAnim::cChannelFunctionHairPool, 1065514){0xac, 0x5600, nullptr, nullptr};
TS2_OWNED_STATIC(float, 1065524) = 25.0f;
TS2_OWNED_STATIC(float, 1065528) = 5.0f;
TS2_OWNED_STATIC(float, 106552c) = 35.0f;
TS2_OWNED_STATIC(float, 1065530) = 10.0f;
TS2_OWNED_STATIC(float, 1065534)[3] = {4000.0f, 5000.0f, 3500.0f};
TS2_OWNED_STATIC(float, 1065540)[3] = {8.0f, 7.0f, 1.5f};
TS2_OWNED_STATIC(float, 106554c)[3] = {-1.4f, -1.25f, 0.0f};
TS2_OWNED_STATIC(float, 1065558) = 0.5f;
TS2_OWNED_STATIC(uint32_t, 106555c) = 5u;
TS2_OWNED_STATIC(float, 10f5c68)[9]{-22.5f, -22.5f, -22.5f, -5.5f, -5.5f, -5.5f, -11.25f, -11.25f, -11.25f};
TS2_OWNED_STATIC(float, 10f5c8c)[9]{22.5f, 22.5f, 22.5f, 5.5f, 5.5f, 5.5f, 11.25f, 11.25f, 11.25f};
TS2_OWNED_STATIC(float, 10f5cb0)[9]{-3.375f, -3.375f, -3.375f, -0.825f, -0.825f, -0.825f, -1.6875f, -1.6875f, -1.6875f};
TS2_OWNED_STATIC(float, 10f5cd4)[9]{3.375f, 3.375f, 3.375f, 0.825f, 0.825f, 0.825f, 1.6875f, 1.6875f, 1.6875f};

// nTSSG::cChannelFunction pool and platform turn rate (src/sg/nTSSGChannelFunction.h).
TS2_OWNED_STATIC(nTSSG::cChannelFunctionPool, ffc7d0){0x50, 0x2800, nullptr, nullptr};
TS2_OWNED_STATIC(float, ffc4f4) = 0.00078539824f;

// cTSNHoodTerrain tunable globals and terrain-type tables (src/ts/cTSNHoodTerrain.h).
TS2_OWNED_STATIC(float, 10131a8) = 4.0f;                                // MaxBeachAltitude
TS2_OWNED_STATIC(uint8_t, 10131ac) = 2;                                 // MaxBeachWidthInCells
TS2_OWNED_STATIC(uint8_t, 10131ad) = 50;                                // MaxRoadProximityValue
TS2_OWNED_STATIC(float, 10131b0) = 320.0f;                              // HeightRangeForTemperatureDistribution
TS2_OWNED_STATIC(float, 10131b4) = 15.0f;                               // WaterDepthThresholdForPaint
TS2_OWNED_STATIC(cTSNHoodTerrainVec3, 10131e0){0.0f, 0.0f, 1.0f};       // default vertex normal
TS2_OWNED_STATIC(cRZString, 1013230)("Temperate");                      // default terrain type name (XC slot 222)
TS2_OWNED_STATIC(uint8_t, 10daad4) = 0;                                 // terrain types loaded flag
TS2_OWNED_STATIC(uint8_t, 10daad5) = 0;                                 // max paint type id
TS2_OWNED_STATIC(float, 10daad8) = 0.0f;                                // cos(CliffAngleMax)
TS2_OWNED_STATIC(float, 10daadc) = 0.0f;                                // cos(CliffAngleMin)
TS2_OWNED_STATIC(float, 10daae0) = 0.0f;                                // 1 / (cos(CliffAngleMin) - cos(CliffAngleMax))
TS2_OWNED_STATIC(cTSNHoodTerrainTypeVector, 10daae8){};                 // terrain type entries (XC slot 224)
TS2_OWNED_STATIC(cTSNHoodTerrainPaintMap, 10dab00){};                   // paint info map by id (XC slot 223)
TS2_OWNED_STATIC(uint8_t, 10daf34)[8]{}; // cTSObject::QueryNodePosition default position low 8 bytes (ts/cTSObjectSlots.cpp)
TS2_OWNED_STATIC(uint8_t, 10daf3c)[4]{}; // cTSObject::QueryNodePosition default position high 4 bytes (ts/cTSObjectSlots.cpp)
TS2_OWNED_STATIC(int32_t, 10dacf8){};    // cTSObject::ShowErrorReport reentrancy depth counter (ts/cTSObjectSlice13b.cpp)
TS2_OWNED_STATIC(ActionStatsTracker, 10dacc0){}; // cTSPerson::OnRunFinished action stats tracker (ts/cTSPersonSlice7.cpp)

// nTSSG::cNHoodTerrain tunable globals (src/sg/cNHoodTerrain.h).
TS2_OWNED_STATIC(uint8_t, 10d8e20) = 0;  // render tunables loaded flag
TS2_OWNED_STATIC(uint32_t, ffa400) = 4;  // TextureVariantGridSize (default 4)

// cTSPersistSystem / framework service cache globals (src/ts/cTSPersistSystem.h).
TS2_OWNED_STATIC(cTSDirectoryCache *, 10cc13c){}; // object-file references' directory cache
TS2_OWNED_STATIC(cITSStringPool *, 10cc140){};    // object-file references' string pool
// Action string interactions (src/simantics/ActionStringInteraction.h).
TS2_OWNED_STATIC(class cITSInteraction *, 10da968){}; // the interaction whose check tree is running
TS2_OWNED_STATIC(void *, 10f5194){};     // cached framework service pointer
TS2_OWNED_STATIC(void *, 10f51a8){};     // cached resource manager (the strings', src/ts/cTSString.h)
// cGZSndSys timer tick timestamp (src/gz/cGZSndSys.h).
TS2_OWNED_STATIC(uint32_t, 10fad88){};   // cGZSndSys::TimerTick last timestamp

// cChannelUberOutletAttribute pool globals (src/sg/cChannelUberOutletAttribute.h).
TS2_OWNED_STATIC(uint32_t, 10648f4) = 352;   // pool stride (0x160 = sizeof(cChannelUberOutletAttribute))
TS2_OWNED_STATIC(uint32_t, 10648f8) = 45056; // pool block bytes (128 * 352)
TS2_OWNED_STATIC(void *, 10648fc){};         // pool block list head
TS2_OWNED_STATIC(void *, 1064900){};         // pool free-list head

// cTSNeighborhoodConstants tuning globals (src/ts/cTSNeighborhoodConstants.h).
TS2_OWNED_STATIC(int32_t, 10daa30){}; // new family start hour
TS2_OWNED_STATIC(float, 10daa34){};   // perfect family friend count
TS2_OWNED_STATIC(float, 10daa38){};   // weight of lot size in overall score
TS2_OWNED_STATIC(int32_t, 10daa3c){}; // fill value for layout history
TS2_OWNED_STATIC(float, 10daa40){};   // yard score multiplier
TS2_OWNED_STATIC(int32_t, 10daa44){}; // upkeep penalty per dirty object
TS2_OWNED_STATIC(int32_t, 10daa48){}; // upkeep penalty per broken object

// Gimex JPEG alpha-marker flag (src/gz/GimexFormats.h).
TS2_OWNED_STATIC(uint32_t, 10e6944){}; // set to 1 when APP13 "GIMEXARGB" is seen

// Gimex IJL loader state cells (src/gz/GimexFormats.h).
TS2_OWNED_STATIC(void *, 10e6948){};  // HMODULE
TS2_OWNED_STATIC(void *, 10e694c){};  // ijlInit
TS2_OWNED_STATIC(void *, 10e6950){};  // ijlRead
TS2_OWNED_STATIC(void *, 10e6954){};  // ijlWrite
TS2_OWNED_STATIC(void *, 10e6958){};  // ijlFree
TS2_OWNED_STATIC(int32_t, 10e695c){}; // load state: 0 untried, 1 loaded, -1 failed

// cTSWinAnimationRecorder globals (src/ui/cTSWinAnimationRecorder.h).
TS2_OWNED_STATIC(nTSSG::cIAnimationRecorder *, 10dea58){};       // active recorder for AudioCallback
TS2_OWNED_STATIC(bool, 10dea12){};                                // slow-FPS warning already shown
TS2_OWNED_STATIC(winrec_detail::cIGZFontSysRecorder *, 10f51c0){}; // cached cIGZFontSys (0x9c59ad)

// cTSStringSetLoad current language cache (src/ts/cTSStringSetLoad.cpp).
TS2_OWNED_STATIC(signed char, ff275c){-1};

// COMDirectors globals (src/rz/COMDirectors.cpp).
TS2_OWNED_STATIC(int, 10118ac){6};
TS2_OWNED_STATIC(const char *, ff5f10){"TSAudio"};
TS2_OWNED_STATIC(comdir::AudioDirectorStorage, 10cc328){};
TS2_OWNED_STATIC(int, 10cc3d0){};
TS2_OWNED_STATIC(comdir::DirectorStorage<0>, 10fff78){};
TS2_OWNED_STATIC(comdir::DirectorStorage<1>, 10c9438){}; TS2_OWNED_STATIC(int, 10c949c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<2>, 10c9650){}; TS2_OWNED_STATIC(int, 10c96b4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<3>, 10caad8){}; TS2_OWNED_STATIC(int, 10cab3c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<4>, 10cad50){}; TS2_OWNED_STATIC(int, 10cadb4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<5>, 10cae30){}; TS2_OWNED_STATIC(int, 10cae94){};
TS2_OWNED_STATIC(comdir::DirectorStorage<6>, 10cb6c0){}; TS2_OWNED_STATIC(int, 10cb724){};
TS2_OWNED_STATIC(comdir::DirectorStorage<7>, 10cc098){}; TS2_OWNED_STATIC(int, 10cc0fc){};
TS2_OWNED_STATIC(comdir::DirectorStorage<8>, 10cc150){}; TS2_OWNED_STATIC(int, 10cc1b4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<9>, 10cc7d0){}; TS2_OWNED_STATIC(int, 10cc834){};
TS2_OWNED_STATIC(comdir::DirectorStorage<10>, 10da750){}; TS2_OWNED_STATIC(int, 10da7b4){};
// Prim21 / RankCompare shared float-table pointer (src/simantics/PrimMid.h, PrimMid.cpp, PrimMid2.cpp).
TS2_OWNED_STATIC(const float *, 10dbf50){nullptr};

TS2_OWNED_STATIC(comdir::DirectorStorage<11>, 10dbfe0){}; TS2_OWNED_STATIC(int, 10dc044){};
TS2_OWNED_STATIC(comdir::DirectorStorage<12>, 10df3c8){}; TS2_OWNED_STATIC(int, 10df42c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<13>, 10e67b8){}; TS2_OWNED_STATIC(int, 10e681c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<14>, 10e6828){}; TS2_OWNED_STATIC(int, 10e688c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<15>, 10e68b0){}; TS2_OWNED_STATIC(int, 10e6914){};
TS2_OWNED_STATIC(comdir::DirectorStorage<16>, 10ecc20){}; TS2_OWNED_STATIC(int, 10ecc84){};
TS2_OWNED_STATIC(comdir::DirectorStorage<17>, 10ecc98){}; TS2_OWNED_STATIC(int, 10eccfc){};
TS2_OWNED_STATIC(comdir::DirectorStorage<18>, 10f4d28){}; TS2_OWNED_STATIC(int, 10f4d8c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<19>, 10f4e20){}; TS2_OWNED_STATIC(int, 10f4e84){};
TS2_OWNED_STATIC(comdir::DirectorStorage<20>, 10f4f50){}; TS2_OWNED_STATIC(int, 10f4fb4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<21>, 10f5038){}; TS2_OWNED_STATIC(int, 10f509c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<22>, 10f50a0){}; TS2_OWNED_STATIC(int, 10f5104){};
TS2_OWNED_STATIC(comdir::DirectorStorage<23>, 10f5128){}; TS2_OWNED_STATIC(int, 10f518c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<24>, 10f5a40){}; TS2_OWNED_STATIC(int, 10f5aa4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<25>, 10f5ee8){}; TS2_OWNED_STATIC(int, 10f5f4c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<26>, 10faa78){}; TS2_OWNED_STATIC(int, 10faadc){};
TS2_OWNED_STATIC(comdir::DirectorStorage<27>, 10fab10){}; TS2_OWNED_STATIC(int, 10fab74){};
TS2_OWNED_STATIC(comdir::DirectorStorage<28>, 10fabc8){}; TS2_OWNED_STATIC(int, 10fac2c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<29>, 10faca8){}; TS2_OWNED_STATIC(int, 10fad0c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<30>, 10fad20){}; TS2_OWNED_STATIC(int, 10fad84){};
TS2_OWNED_STATIC(comdir::DirectorStorage<31>, 10fadb0){}; TS2_OWNED_STATIC(int, 10fae14){};
TS2_OWNED_STATIC(comdir::DirectorStorage<32>, 10faef8){}; TS2_OWNED_STATIC(int, 10faf5c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<33>, 10fc770){}; TS2_OWNED_STATIC(int, 10fc7d4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<34>, 10fd4f0){}; TS2_OWNED_STATIC(int, 10fd554){};
TS2_OWNED_STATIC(comdir::DirectorStorage<35>, 10fdf60){}; TS2_OWNED_STATIC(int, 10fdfc4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<36>, 11031e0){}; TS2_OWNED_STATIC(int, 1103244){};
TS2_OWNED_STATIC(comdir::DirectorStorage<37>, 1103260){}; TS2_OWNED_STATIC(int, 11032c4){};
TS2_OWNED_STATIC(comdir::DirectorStorage<38>, 1107528){}; TS2_OWNED_STATIC(int, 110758c){};
TS2_OWNED_STATIC(comdir::DirectorStorage<39>, 1107598){}; TS2_OWNED_STATIC(int, 11075fc){};
TS2_OWNED_STATIC(comdir::DirectorStorage<40>, 1107d78){}; TS2_OWNED_STATIC(int, 1107ddc){};
TS2_OWNED_STATIC(cEdithObjectTestSim *, 10da960){};
TS2_OWNED_STATIC(ServiceRefVector *, 10da964){};
TS2_OWNED_STATIC(uint8_t, 10ecd00){};         // the buffer font renderer's blend table is built
TS2_OWNED_STATIC(uint8_t, 10ecd10)[0x8000]{}; // ... and the table

// cLotImposterDisplay globals (src/sg/cLotImposterDisplay.h).
TS2_OWNED_STATIC(float, ffae00){1.0f};               // ImposterZOffset tunable
TS2_OWNED_STATIC(float, ffae28)[3]{0.0f, 0.0f, 1.0f}; // lot rotation axis

// nTSSG::cNHoodAutomata globals (src/ts/nTSSGNHoodAutomata.h): tracks loaded flag and 32-entry track table.
TS2_OWNED_STATIC(bool, 10d9110){};
TS2_OWNED_STATIC(nTSSG::AutomataTrackTable, 10d9114){};

// The category of a want that names none. A player may see it, so the game's wording stays in the game's image
// and an image-free program gets an empty one.
TS2_OWNED_STATIC(const char, dd85d4)[] = ""; // own text

// cLightSnowGeometryNode fill vertex globals (src/sg/cLightSnowGeometryBuild.cpp).
TS2_OWNED_STATIC(float, 10d978c)[2]{};
TS2_OWNED_STATIC(float, 10d9794){};

// appbase::ExceptionReporterObject (src/app/ExceptionReporter.size.cpp): the live reporter.
TS2_OWNED_STATIC(appbase::ExceptionReporterObject *, 10caff0){};
// Its unhandled-exception filter stub 0x1bd687 is code, not data, and not yet reimplemented (it answers 0 when the
// pointer above is null and otherwise jumps to Report, 0x1bd69a). An image-free program constructs no reporter, so
// nothing there can register or reach the filter: it is trapped.
extern "C" long __stdcall StandaloneExceptionFilter(void *) { std::abort(); }
#pragma comment(linker, "/alternatename:_ts2_rva_1bd687=_StandaloneExceptionFilter@4")

// The SimAntics interpreter's shared cells (src/simantics/TreeSimGlobals.h), with the values the image's
// .data holds for them before any code runs (read from the mapped image).
TS2_OWNED_STATIC(uint8_t, 1016910) = 1;
TS2_OWNED_STATIC(int32_t, 1016914) = 100000;
TS2_OWNED_STATIC(int32_t, 1016918) = 1000;
TS2_OWNED_STATIC(cIGZUnknown *, 10cc294){};

// nTSSG::cCameraFirstPersonController head-to-camera rotation (src/sg/cCameraFirstPersonController.h; StaticInitH5.cpp).
TS2_OWNED_STATIC(math::Quaternion, 10d9bbc){-3.09086232e-08f, 0.707106829f, 0.707106829f, -3.09086232e-08f};

// nGZSceneDBAnim::paths pools (src/sg/cWayPoint.cpp, cPathData.cpp, cLocoCycle.cpp).
TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 10656f0){0x48, 0x2400, nullptr, nullptr};
TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 1065ed0){0x70, 0x3800, nullptr, nullptr};
TS2_OWNED_STATIC(nGZSceneDBAnim::paths::Pool, 1067bcc){0xa8, 0x5400, nullptr, nullptr};

// Cached service pointers (src/rz/ServiceGetters.h, src/misc/UtilitiesC.size.cpp, src/rz/MiscHelpersB.size.cpp).
TS2_OWNED_STATIC(void *, 10c95dc){};
TS2_OWNED_STATIC(void *, 10cc648){};
TS2_OWNED_STATIC(void *, 10cc8ec){};
TS2_OWNED_STATIC(void *, 10f51ac){};
TS2_OWNED_STATIC(void *, 10f51b0){};
TS2_OWNED_STATIC(void *, 10faf70){};
TS2_OWNED_STATIC(void *, 10faf7c){};
TS2_OWNED_STATIC(void *, 10faf80){};
TS2_OWNED_STATIC(void *, 10faf8c){};
TS2_OWNED_STATIC(void *, 10fc684){};
TS2_OWNED_STATIC(void *, 10fc6bc){};
TS2_OWNED_STATIC(void *, 10fc6c0){};

// Connection-manager caches and missing-event attribute record (cGZEventReflector.size.cpp, cObjectTemplates.h, TSBehaviorCopies.h).
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cadc8){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10cca18){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10dc090){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10dc430){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10dc5a8){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10fb424){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 10fc5fc){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 1107858){};
TS2_OWNED_STATIC(nGZEvent::cIConnectionManager *, 1107a5c){};
TS2_OWNED_STATIC(const nGZEvent::cEventAttribute, ff2374) = {0, ts2_rva_d9b9d0, 0, 0, 0, 0};

// Particle random generator (src/ts/ParticleMath.h; XC slot 703 constructs with UINT32_MAX).
TS2_OWNED_STATIC(cRZRandom, 10fd138){};
namespace {
struct ParticleRandomInit {
    ParticleRandomInit() { ts2_rva_10fd138.Construct(UINT32_MAX); }
} gParticleRandomInit;
} // namespace

// cLotImposterDisplay static strings (src/app/StaticInitRZStrings.cpp slots 149-163).
TS2_OWNED_STATIC(cRZString, 10d8f68)("DefaultResidentialLotImposterMaterial");
TS2_OWNED_STATIC(cRZString, 10d8f88)("DefaultCommunityLotImposterMaterial");
TS2_OWNED_STATIC(cRZString, 10d8fa8)("fxNeighborhoodPlumbob");
TS2_OWNED_STATIC(cRZString, 10d8fc8)("EP3_NhoodPlumbobNoGlow");
TS2_OWNED_STATIC(cRZString, 10d8fe8)("EP3_NhoodSimoleanNoGlow");
TS2_OWNED_STATIC(cRZString, 10d9008)("EP3_NhoodSimolean");
TS2_OWNED_STATIC(cRZString, 10d9048)("EP6_fxNhoodSuitcaseNoGlow");
TS2_OWNED_STATIC(cRZString, 10d9088)("EP8_NhoodApartment");
TS2_OWNED_STATIC(cRZString, 10d90a8)("EP8_NhoodApartmentNoGlow");
TS2_OWNED_STATIC(cRZString, ffb1dc)("lotoutline-res");
TS2_OWNED_STATIC(cRZString, ffb1fc)("lotoutline-com");
TS2_OWNED_STATIC(cRZString, ffb21c)("lotoutline-dorm");
TS2_OWNED_STATIC(cRZString, ffb23c)("EP6_NhoodBed");

// cGZLegacyControl shared vocabulary and registration tables (src/gz/cGZLegacyControl.h).
TS2_OWNED_STATIC(cIGZScriptVocab *, 10e6890){};
TS2_OWNED_STATIC(LegacyHandlerMap, 10e6894){};
TS2_OWNED_STATIC(LegacyTypeMap, 10e689c){};

// WinApiTables lazy-loader cells (src/rz/WinApiTables.size.cpp).
TS2_OWNED_STATIC(HMODULE, 10caea4){};
TS2_OWNED_STATIC(rz::Proc, 10caeac){};
TS2_OWNED_STATIC(HMODULE, 10caeb0){};

// nTSCASCore::GetZeroResourceKey shared zero key (src/cas/cTSSkinBase.h).
TS2_OWNED_STATIC(cGZPersistResourceKey, 10d9f54){};

// LoadUIScript screen size and settings manager cache (src/gz/LoadUIScript.h).
TS2_OWNED_STATIC(uint32_t, 10fb340){};
TS2_OWNED_STATIC(uint32_t, 10fb344){};
TS2_OWNED_STATIC(cIGZPropertyManagerString *, 10fb348){};
TS2_OWNED_STATIC(int, 10fb34c){};

// cTSSimSystem owned statics (src/ts/cTSSimSystem.h): GetCachedWinMgr cell, SimDoNodeActionLog storage (see
// src/app/StaticInitHT.h), and fixed-money cheat names.
TS2_OWNED_STATIC(void *, 10cc2e4){};
TS2_OWNED_STATIC(SimActionLogStorage, 1014a18){};
TS2_OWNED_STATIC(const char, dc3b0c)[] = "kaChing";
TS2_OWNED_STATIC(const char, dc3b14)[] = "motherLode";

// Win32 import slots for cRZCursor and cGZWinMgrW32 (src/game/import_slots.h; slots shared with owned_graphics.cpp stay
// in the standalone programs that do not link owned_graphics.cpp).
TS2_OWNED_STATIC(void *, d9a094) = reinterpret_cast<void *>(::GetDIBits);
TS2_OWNED_STATIC(void *, d9a098) = reinterpret_cast<void *>(::GetObjectA);
TS2_OWNED_STATIC(void *, d9a09c) = reinterpret_cast<void *>(::CreateDIBSection);
TS2_OWNED_STATIC(void *, d9a0a4) = reinterpret_cast<void *>(::CreateCompatibleBitmap);
TS2_OWNED_STATIC(void *, d9a4b0) = reinterpret_cast<void *>(::ShowCursor);
TS2_OWNED_STATIC(void *, d9a4b4) = reinterpret_cast<void *>(::SetCursorPos);
TS2_OWNED_STATIC(void *, d9a4c0) = reinterpret_cast<void *>(::LoadCursorA);
TS2_OWNED_STATIC(void *, d9a4c4) = reinterpret_cast<void *>(::LoadImageA);
TS2_OWNED_STATIC(void *, d9a4cc) = reinterpret_cast<void *>(::LoadCursorFromFileA);
TS2_OWNED_STATIC(void *, d9a4d4) = reinterpret_cast<void *>(::GetCursorInfo);
TS2_OWNED_STATIC(void *, d9a584) = reinterpret_cast<void *>(::GetIconInfo);
TS2_OWNED_STATIC(void *, d9a5a8) = reinterpret_cast<void *>(::CreateIconIndirect);
TS2_OWNED_STATIC(void *, d9a5ac) = reinterpret_cast<void *>(::DestroyCursor);
TS2_OWNED_STATIC(void *, d9a5b0) = reinterpret_cast<void *>(::SetCursor);

// cTSBehavior breakpoint list (src/simantics/cTSBehavior.h).
TS2_OWNED_STATIC(cTSBehaviorBreakpoints, 10da9f4){};

// SimAntics execution trace log (src/simantics/SimTraceLog.h; 48-byte POD: mEnabled/mActive/mDepth/mSink are zero in
// the image while +0x08..+0x27 holds an embedded empty cRZString; zero-init disables trace logging cleanly in standalone).
TS2_OWNED_STATIC(SimTraceLog, 10149e8){};

// cTSMotives static curve-set table and BCON mood-cap caches (src/ts/cTSMotives.h; pure POD).
TS2_OWNED_STATIC(uint8_t, 10da800){};
TS2_OWNED_STATIC(uint8_t, 10da803){};
TS2_OWNED_STATIC(uint8_t, 10da808)[14 * 0x14]{};
TS2_OWNED_STATIC(int16_t, 10da92c)[5]{};
TS2_OWNED_STATIC(int16_t, 10da938)[5]{};

// System memory override globals (src/app/ReportFinish.h; BSS 0 in the image).
TS2_OWNED_STATIC(uint32_t, 10cb6a8){};
TS2_OWNED_STATIC(uint32_t, 10cb6ac){};

// Win32 / COM / registry import slots for cTSAppFW (src/ts/cTSAppFW.size.cpp).
TS2_OWNED_STATIC(void *, d9a024) = reinterpret_cast<void *>(::RegSetValueExA);
TS2_OWNED_STATIC(void *, d9a028) = reinterpret_cast<void *>(::RegOpenKeyExA);
TS2_OWNED_STATIC(void *, d9a02c) = reinterpret_cast<void *>(::RegCloseKey);
TS2_OWNED_STATIC(void *, d9a030) = reinterpret_cast<void *>(::RegCreateKeyExA);
TS2_OWNED_STATIC(void *, d9a054) = reinterpret_cast<void *>(::RegQueryValueExA);
TS2_OWNED_STATIC(void *, d9a3e0) = reinterpret_cast<void *>(::GetDiskFreeSpaceExA);
TS2_OWNED_STATIC(void *, d9a3e4) = reinterpret_cast<void *>(::OpenEventA);
TS2_OWNED_STATIC(void *, d9a4e4) = reinterpret_cast<void *>(::RegisterWindowMessageA);
TS2_OWNED_STATIC(void *, d9a6d4) = reinterpret_cast<void *>(::CoInitialize);
TS2_OWNED_STATIC(void *, d9a6e8) = reinterpret_cast<void *>(::CoUninitialize);

// Experimental Find Best Action flag toggled by cFBACheat::Execute (src/ts/cFBACheat.h).
TS2_OWNED_STATIC(uint8_t, 1014414) = 1;

// cTSUIServiceManager globals (src/ui/cTSUIServiceManager.h).
TS2_OWNED_STATIC(void *, 10de488){}; // cIGZWinToolTipMgr * (0x7436b1 / 0x744844)
TS2_OWNED_STATIC(void *, 10de470){}; // cIGZScriptVocab * for font styles (0x740422 / 0x73fafc)
TS2_OWNED_STATIC(void *, 10cc2e0){}; // cached cIGZWinCtrlMgr * (0x20e05c)

// ReportWrite / ReportFinish statics and Win32 import slots (src/app/ReportWrite.h, src/app/ReportFinish.h).
TS2_OWNED_STATIC(uint8_t, 10caffd) = 0; // LoadSymbolModulesOnce flag
TS2_OWNED_STATIC(void *, d9a1b4) = reinterpret_cast<void *>(::SetUnhandledExceptionFilter);
TS2_OWNED_STATIC(void *, d9a1c8) = reinterpret_cast<void *>(::GetLocalTime);
TS2_OWNED_STATIC(void *, d9a1d0) = reinterpret_cast<void *>(::IsBadReadPtr);
TS2_OWNED_STATIC(void *, d9a1d4) = reinterpret_cast<void *>(::IsBadWritePtr);
TS2_OWNED_STATIC(void *, d9a268) = reinterpret_cast<void *>(::VerSetConditionMask);
TS2_OWNED_STATIC(void *, d9a26c) = reinterpret_cast<void *>(::GlobalMemoryStatusEx);
TS2_OWNED_STATIC(void *, d9a270) = reinterpret_cast<void *>(::GetComputerNameA);
TS2_OWNED_STATIC(void *, d9a274) = reinterpret_cast<void *>(::VerifyVersionInfoW);
TS2_OWNED_STATIC(void *, d9a5bc) = reinterpret_cast<void *>(::wsprintfA);

// cTSAudioListener globals (src/audio/cTSAudioListener.h).
TS2_OWNED_STATIC(uint32_t, 10cc414){};             // screen margin left (percent, BSS 0)
TS2_OWNED_STATIC(uint32_t, 10cc418){};             // screen margin top (percent, BSS 0)
TS2_OWNED_STATIC(uint32_t, 10cc41c){};             // screen margin right (percent, BSS 0)
TS2_OWNED_STATIC(uint32_t, 10cc420){};             // screen margin bottom (percent, BSS 0)
TS2_OWNED_STATIC(uint32_t, 10cc428) = 0xffd94c49; // "Listener" tuning key lo (XC slot 115)
TS2_OWNED_STATIC(uint32_t, 10cc42c) = 0x104f8c8a; // "Listener" tuning key hi (XC slot 115)
TS2_OWNED_STATIC(float, 10cc430)[3]{};             // initial last camera pos (BSS 0)
TS2_OWNED_STATIC(float, ff394c)[3] = {0.0f, 1.0f, 0.0f}; // default forward vector (.data)
TS2_OWNED_STATIC(float, ff3958)[3] = {0.0f, 0.0f, 1.0f}; // default up vector (.data)

// cEMObjectQualityEffect / cEventModifierBase globals (src/audio/cEMObjectQualityEffect.h).
TS2_OWNED_STATIC(uint32_t, ff6cb0) = 1;            // alternating quality toggle (.data)
TS2_OWNED_STATIC(uint32_t, 10cc6e0) = 0xff07c660; // "shoetypes" key lo (XC slot 129)
TS2_OWNED_STATIC(uint32_t, 10cc6e4) = 0xe814bd6d; // "shoetypes" key hi (XC slot 129)
TS2_OWNED_STATIC(uint32_t, 10cc6e8) = 0xff8cc86f; // "stringRanges" key lo (XC slot 130)
TS2_OWNED_STATIC(uint32_t, 10cc6ec) = 0x6e18156d; // "stringRanges" key hi (XC slot 130)

// cTSUserToolUndoManager UI sound keys (src/ts/cTSUserToolUndoManager.h; zero-fill tail of .data).
TS2_OWNED_STATIC(uint32_t, 10de544) = 0xffb06c9d; // "ui_undo" sound key
TS2_OWNED_STATIC(uint32_t, 10de548) = 0xffbaacf8; // "ui_redo" sound key
TS2_OWNED_STATIC(uint32_t, 10de5d4) = 0xfff7f535; // "ui_object_buy" sound key
TS2_OWNED_STATIC(uint32_t, 10de5d8) = 0xff6e04d0; // "ui_object_sell" sound key

// cTSUserToolBuyBuild / cTSUserToolPlaceLotBase globals (src/ts/UserTools.h, src/ts/cTSUserToolPlaceLotBase.h).
TS2_OWNED_STATIC(const char *, 1047b18) = "CT - Apartment - Current Family Apartment Door"; // .data read-only ptr (0x78e28f)
TS2_OWNED_STATIC(float, 1049aa8) = 0.5f;           // .data tan(MaxLotSlope * 3.14f / 180.0f) (0x7ac206)
TS2_OWNED_STATIC(float, 1049aac) = 3.0f;           // .data HighlightOffsetAboveTerrain (0x7ac206)
TS2_OWNED_STATIC(float, 1049ad8) = 0.0f;           // .data preview arrow rotation axis X (0x7abfed)
TS2_OWNED_STATIC(float, 1049adc) = 0.0f;           // .data preview arrow rotation axis Y (0x7abfed)
TS2_OWNED_STATIC(float, 1049ae0) = 1.0f;           // .data preview arrow rotation axis Z (0x7abfed)
TS2_OWNED_STATIC(uint32_t, 10dec68){};             // .bss error tooltip style word (0x78e766)
TS2_OWNED_STATIC(bool, 10deef0){};                 // .bss LotPlopTunables loaded flag (0x7aa103 / 0x7ac206)

// cTSUIToolHotKeyFilter Alt+Enter auto-repeat guard (src/ui/cTSUIToolHotKeyFilter.h; zero-fill tail of .data).
TS2_OWNED_STATIC(bool, 10dbfd8){};                 // gAltEnterDown (0x5b639f)

// cTSUserToolPlaceNewLot smoothing tunables (src/ts/cTSUserToolPlaceNewLot.h; verified in Sims2EP9.exe .data/.bss).
TS2_OWNED_STATIC(bool, 10dd190){};                 // .bss: false — loaded flag (0x6ac568)
TS2_OWNED_STATIC(float, 102a558) = 2.0f;           // .data: 0x40000000 — SmoothingSlopeRatio (0x6ac568)
TS2_OWNED_STATIC(uint32_t, 102a55c) = 8u;          // .data: 8 — SmoothingStepCount (0x6ac568)

// cTSPerson immediate-interaction globals (src/ts/cTSPerson.h; verified .data BSS zero-fill in Sims2EP9.exe).
TS2_OWNED_STATIC(cITSInteraction *, 10daca8){};    // interaction running immediately, one at a time (0x512120)
TS2_OWNED_STATIC(void *, 10dacac){};               // the cITSPerson running it (0x512120)

// cTSUserToolPlopNeighborhoodObject UI sound keys (src/ts/cTSUserToolPlopNeighborhoodObject.h; verified .data BSS 0).
TS2_OWNED_STATIC(uint32_t, 10de540) = 0xfff2f120; // "ui_error" sound key
TS2_OWNED_STATIC(uint32_t, 10de604) = 0xffff2f08; // "ui_build_garden_plop" sound key

// cTSPerson ctor option-mask guard + cTSLearnedBehaviors pet-command GUID map (zero-filled tail of .data in Sims2EP9.exe).
TS2_OWNED_STATIC(uint8_t, 10dac28){};              // whether a person has fetched option mask 0x1014408 (ts/cTSPersonCtor.cpp)
using CommandGuids = std::map<int32_t, uint32_t>;
TS2_OWNED_STATIC(CommandGuids, 10db07c){};         // pet command number -> object GUID (ts/cTSLearnedBehavior.cpp; XC 286, 0x13c4b0)

// cTSWinPieMenu sound keys (StaticInit.cpp slots 388-389) and default text colors (StaticInitValues.cpp slots 320-322).
// All five lie in the zero-filled tail of .data in Sims2EP9.exe (past section raw size).
TS2_OWNED_STATIC(uint32_t, 10de530) = 0xff01c03c; // "ui_piemenu_primary" sound key (ui/cTSWinPieMenu.h)
TS2_OWNED_STATIC(uint32_t, 10de534) = 0xffe4a0a6; // "ui_piemenu_secondary" sound key (ui/cTSWinPieMenu.h)
TS2_OWNED_STATIC(uint32_t, 10dc100) = 0xffdee8e3; // kPieMenuTextColorNormal (ui/cTSWinPieMenu.h)
TS2_OWNED_STATIC(uint32_t, 10dc104) = 0xffdee8e3; // kPieMenuTextColorDisabled (ui/cTSWinPieMenu.h)
TS2_OWNED_STATIC(uint32_t, 10dc108) = 0xffdee8e3; // kPieMenuTextColorHighlited (ui/cTSWinPieMenu.h)

// cTSAudioSoundInstance pool/lock (XC slots 125-126) and cached audio service cells (all zero in Sims2EP9.exe .bss).
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSAudioSoundInstance>, 10cc5dc){}; // cTSAudioSoundInstance pool
TS2_OWNED_STATIC(cRZCriticalSection, 10cc5e8){};                                      // cTSAudioSoundInstance pool lock
TS2_OWNED_STATIC(cITSAudioListener *, 10cc644){};        // GetCachedAudioListener's cell
TS2_OWNED_STATIC(cITSAudioAmbienceSystem *, 10cc650){};  // GetCachedAudioAmbienceSystem's cell
TS2_OWNED_STATIC(cITSAudioResourceManager *, 10cc654){}; // GetCachedAudioResourceManager's cell

// cGZWinGrid cell-content/style pools (XC slots 509/511: 0x13e21d, 0x13e205) and UpdateLayout re-entrancy depth (0 in .bss).
TS2_OWNED_STATIC(wingrid::Pool, 106222c){{0x1c, 0xe00, nullptr}, nullptr};
TS2_OWNED_STATIC(wingrid::Pool, 106220c){{0x24, 0x1200, nullptr}, nullptr};
TS2_OWNED_STATIC(int32_t, 10f4e14){};
