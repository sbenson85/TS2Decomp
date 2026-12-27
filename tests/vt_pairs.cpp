// The vtable pairs (tests/vt_pairs.h): the one place a class whose objects store our vtable is registered.
// To add a class: one line in kPairs below (its name, the game table's RVA, our table's address) and a line in
// docs/lane/test/shape-classes.md, "Vtable pairs".
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/RenderStates.h"
#include "gz/LightingCommands.h"
#include "sg/LightAttributeCommands.h"
#include "sg/cDisplayListDynamicRenderStrategy.h"
#include "sg/cAnimEventCB.h"
#include "sg/cSharedChannelCubicKeys.h"
#include "sg/cSharedChannelFunctionHair.h"
#include "sg/cSharedChannelUniformFrames.h"
#include "sg/nTSSGChannelFunction.h"
#include "sg/cTSCameraParserState.h"
#include "sg/cTSRenderSurface.h"
#include "misc/SmallVirtuals.h"
#include "ts/cTSUserToolTerrainBrush.h"
#include "ts/cTSAnimTable.h"
#include "ts/cTSConfigDevice.h"
#include "ts/cTSConfigurationChangeManager.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSBusinessInfo.h"
#include "ts/cTSWeatherInfo.h"
#include "ts/cTSWantInstance.h"
extern "C" const uint8_t ts2_cTSWantInstance_want_vftable;
extern "C" const uint8_t ts2_cTSWantInstance_serializable_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSWantInstance_want_vftable=??_7cTSWantInstance@@6BcITSWantInstance@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWantInstance_serializable_vftable=??_7cTSWantInstance@@6BcIGZSerializable@@@")
extern "C" const uint8_t ts2_cTSNHoodOccupant_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSNHoodOccupant_vftable=??_7cTSNHoodOccupant@@6B@")
#include "ts/nTSSGNHoodAutomata.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeStack.h"
#include "simantics/cEdithObject.h"
#include "ts/cTSObject.h"
extern "C" const uint8_t ts2_cTSObject_vftable;
extern "C" const uint8_t ts2_cTSObject_treesim_vftable;
extern "C" const uint8_t ts2_cTSObject_unknown_vftable;
extern "C" const uint8_t ts2_cTSObject_edith_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSObject_vftable=??_7cTSObject@@6BcITSObject@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSObject_treesim_vftable=??_7cTSObject@@6BcITSTreeSim@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSObject_unknown_vftable=??_7cTSObject@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSObject_edith_vftable=??_7cTSObject@@6BcEdithObject@@@")
extern "C" const uint8_t ts2_cTSTreeStack_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSTreeStack_vftable=??_7cTSTreeStack@@6B@")
extern "C" const uint8_t ts2_cTSTreeSim_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSTreeSim_vftable=??_7cTSTreeSim@@6BcITSTreeSim@@@")
extern "C" const uint8_t ts2_cTSTreeSim_unknown_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSTreeSim_unknown_vftable=??_7cTSTreeSim@@6BcRZUnknown@@@")
extern "C" const uint8_t ts2_cEdithObject_vftable;
#pragma comment(linker, "/alternatename:_ts2_cEdithObject_vftable=??_7cEdithObject@@6BcITSTreeSim@@@")
extern "C" const uint8_t ts2_cEdithObject_unknown_vftable;
#pragma comment(linker, "/alternatename:_ts2_cEdithObject_unknown_vftable=??_7cEdithObject@@6BcRZUnknown@@@")
extern "C" const uint8_t ts2_cEdithObject_edith_vftable;
#pragma comment(linker, "/alternatename:_ts2_cEdithObject_edith_vftable=??_7cEdithObject@@6B@")
#include "simantics/cTSInteraction.h"
#include "ts/cTSDirectoryCache.h"
#include "ts/cTSFamilyDataImportExportContext.h"
#include "ts/cTSNeighborhoodDataImportExportContext.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSArchiveReader.h"
#include "ts/cTSArchiveWriter.h"
#include "ts/cTSArchiveXMLHandler.h"
#include "ts/cTSStartupControllerManifest.h"
#include "ts/cTSSaveGameInfo.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cRZWinKeyAcceleratorRes.h"
#include "ui/cTSUIToolHotKeyFilter.h"
extern "C" const uint8_t ts2_cTSUIToolHotKeyFilter_filter_vftable;
extern "C" const uint8_t ts2_cTSUIToolHotKeyFilter_refcount_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSUIToolHotKeyFilter_filter_vftable=??_7cTSUIToolHotKeyFilter@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIToolHotKeyFilter_refcount_vftable=??_7cTSUIToolHotKeyFilter@@6BcRZRefCount@@@")
extern "C" const uint8_t ts2_cTSArchiveReader_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveReader_vftable=??_7cTSArchiveReader@@6B@")
extern "C" const uint8_t ts2_cTSArchiveWriter_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveWriter_vftable=??_7cTSArchiveWriter@@6B@")
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_content_vftable;
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_comment_vftable;
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_default_vftable;
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_dtd_vftable;
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_extentity_vftable;
extern "C" const uint8_t ts2_cTSArchiveXMLHandler_pi_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_content_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatContentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_comment_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatCommentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_default_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatDefaultHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_dtd_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatDtdHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_extentity_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatExternalEntityReferenceHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSArchiveXMLHandler_pi_vftable=??_7cTSArchiveXMLHandler@@6BcIGZExpatProcessingInstructionHandler@@@")
extern "C" const uint8_t ts2_cManifestXMLHandler_content_vftable;
extern "C" const uint8_t ts2_cManifestXMLHandler_comment_vftable;
extern "C" const uint8_t ts2_cManifestXMLHandler_default_vftable;
extern "C" const uint8_t ts2_cManifestXMLHandler_dtd_vftable;
extern "C" const uint8_t ts2_cManifestXMLHandler_extentity_vftable;
extern "C" const uint8_t ts2_cManifestXMLHandler_pi_vftable;
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_content_vftable=??_7cManifestXMLHandler@@6BcIGZExpatContentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_comment_vftable=??_7cManifestXMLHandler@@6BcIGZExpatCommentHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_default_vftable=??_7cManifestXMLHandler@@6BcIGZExpatDefaultHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_dtd_vftable=??_7cManifestXMLHandler@@6BcIGZExpatDtdHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_extentity_vftable=??_7cManifestXMLHandler@@6BcIGZExpatExternalEntityReferenceHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cManifestXMLHandler_pi_vftable=??_7cManifestXMLHandler@@6BcIGZExpatProcessingInstructionHandler@@@")
extern "C" const uint8_t ts2_cTSSaveGameInfo_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSSaveGameInfo_vftable=??_7cTSSaveGameInfo@@6B@")
extern "C" const uint8_t ts2_cTSObjectFileRef_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSObjectFileRef_vftable=??_7cTSObjectFileRef@@6B@")
extern "C" const uint8_t ts2_cTSDirectoryCache_vftable;
extern "C" const uint8_t ts2_cTSUserToolTerrainBrush_vftable;
extern "C" const uint8_t ts2_cTSUISimCtrl_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSDirectoryCache_vftable=??_7cTSDirectoryCache@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUserToolTerrainBrush_vftable=??_7cTSUserToolTerrainBrush@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUISimCtrl_vftable=??_7cTSUISimCtrl@@6B@")
#include "gz/cGZSndEa3d.h"
extern "C" const uint8_t ts2_cGZSndEa_snd_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_snd_vftable=??_7cGZSndEa@@6BcIGZSnd@@@")
extern "C" const uint8_t ts2_cGZSndEa_update_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_update_vftable=??_7cGZSndEa@@6BcIGZSndUpdateTarget@@@")
extern "C" const uint8_t ts2_cGZSndEa_source_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_source_vftable=??_7cGZSndEa@@6BcIGZSndDataSourceHolder@@@")
extern "C" const uint8_t ts2_cGZSndEa_effects_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_effects_vftable=??_7cGZSndEa@@6BcIGZSndEaEffects@@@")
extern "C" const uint8_t ts2_cGZSndEa_elapsed_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_elapsed_vftable=??_7cGZSndEa@@6BcIGZSndGetElapsedTime@@@")
extern "C" const uint8_t ts2_cGZSndEa_streamed_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_streamed_vftable=??_7cGZSndEa@@6BcIGZSndStreamed@@@")
extern "C" const uint8_t ts2_cGZSndEa_completion_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa_completion_vftable=??_7cGZSndEa@@6BcIGZSndCompletionNotification@gzsnd@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_snd_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_snd_vftable=??_7cGZSndEa3d@@6BcIGZSnd@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_update_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_update_vftable=??_7cGZSndEa3d@@6BcIGZSndUpdateTarget@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_source_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_source_vftable=??_7cGZSndEa3d@@6BcIGZSndDataSourceHolder@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_effects_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_effects_vftable=??_7cGZSndEa3d@@6BcIGZSndEaEffects@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_elapsed_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_elapsed_vftable=??_7cGZSndEa3d@@6BcIGZSndGetElapsedTime@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_streamed_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_streamed_vftable=??_7cGZSndEa3d@@6BcIGZSndStreamed@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_completion_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_completion_vftable=??_7cGZSndEa3d@@6BcIGZSndCompletionNotification@gzsnd@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_place_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_place_vftable=??_7cGZSndEa3d@@6BcIGZSnd3D@gzsnd@@@")
extern "C" const uint8_t ts2_cGZSndEa3d_extent_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEa3d_extent_vftable=??_7cGZSndEa3d@@6BcIGZSndEa3d@@@")
extern "C" const uint8_t ts2_cGZSndEaPacket_own_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZSndEaPacket_own_vftable=??_7cGZSndEaPacket@@6B@")
#include "rz/cRZThread.h"
#include "app/ReportText.h"

extern "C" const uint8_t ts2_cRZDate_vftable;
extern "C" const uint8_t ts2_cGZClipboardManagerClipboardData_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZClipboardManagerClipboardData_vftable=??_7cGZClipboardManagerClipboardData@@6B@")
extern "C" const uint8_t ts2_cRZMemoryHook_vftable;
#pragma comment(linker, "/alternatename:_ts2_cRZMemoryHook_vftable=??_7cRZMemoryHook@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZDate_vftable=??_7cRZDate@appbase@@6B@")
#include "ts/cTSLotCatalog.h"
#include "gz/cGZMessageQueueManager2.h"
#include "rz/cRZMemoryReport.h"
#include "rz/cRZNameLookup.h"
extern "C" const uint8_t ts2_cTSLotCatalogEntry_vftable;
extern "C" const uint8_t ts2_cRZMemoryReport_vftable;
#pragma comment(linker, "/alternatename:_ts2_cRZMemoryReport_vftable=??_7cRZMemoryReport@@6B@")
extern "C" const uint8_t ts2_cRZNameLookup_vftable;
#pragma comment(linker, "/alternatename:_ts2_cRZNameLookup_vftable=??_7cRZNameLookup@@6B@")
extern "C" const uint8_t ts2_cGZMessageQueueManager2_vftable;
extern "C" const uint8_t ts2_cGZMessageQueueManager2_sys_vftable;
extern "C" const uint8_t ts2_cGZMessageQueueManager2_unk_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZMessageQueueManager2_vftable=??_7cGZMessageQueueManager2@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZMessageQueueManager2_sys_vftable=??_7cGZMessageQueueManager2@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZMessageQueueManager2_unk_vftable=??_7cGZMessageQueueManager2@@6BcRZUnknownMT@@@")
extern "C" const uint8_t ts2_cTSLotCatalogEntry_entry_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSLotCatalogEntry_vftable=??_7cTSLotCatalogEntry@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLotCatalogEntry_entry_vftable=??_7cTSLotCatalogEntry@@6BcITSLotCatalogEntry@@@")

extern "C" const uint8_t ts2_cRZThread_vftable;
extern "C" const uint8_t ts2_cRZCallbackThread_vftable;
extern "C" const uint8_t ts2_cRZCallbackThread_startable_vftable;
#pragma comment(linker, "/alternatename:_ts2_cRZThread_vftable=??_7cRZThread@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cRZCallbackThread_vftable=??_7cRZCallbackThread@@6BcIGZCallbackThread@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZCallbackThread_startable_vftable=??_7cRZCallbackThread@@6BcIGZThreadStartable@@@")
#include "sg/cFrameCache.h"
#include "gz/CommandParser.h"
#include "gz/ParserFunctions.h"
#include "gz/PropCommands.h"
#include "gz/GraphicsError.h"
#include "gz/cGZPropertySet.h"
#include "gz/MacroDefinition.h"
#include "gz/cConnectionManager.h"
#include "gz/cGZFadeTmpWin.h"
#include "gz/cGZSndEventStd.h"
#include "gz/cGZWin.h"
#include "gz/cIEventHeader.h"
#include "gz/cCanvasEvents.h"
#include "gz/cFloatEvents.h"
#include "gz/cVectorEvent.h"
#include "gz/cEventFaces.h"
#include "gz/cVector4fEvent.h"
#include "ui/cGZWinBMP.h"
#include "ui/cGZWinFolderRow.h"
#include "ui/cGZWinFolders.h"
#include "ui/cGZWinTreeView.h"
#include "ui/cGZWinCombo.h"
#include "ui/cGZWinLineInput.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinOptGrp.h"
#include "ui/cGZWinPieMenu.h"
#include "ui/cGZWinScrollbar.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinSlider.h"
#include "ui/cGZWinSpinner.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinDlg.h"
#include "ui/cGZWinFlatRect.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinGenTitleBar.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cGZWinText.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cGZWinToolTip.h"
#include "ui/cGZWinToolTipMgr.h"
#include "gz/PixelFormat.h"
#include "gz/PixelFormatsManager.h"
#include "rz/COMDirectors.h"
#include "rz/cRZCmdLine.h"
#include "rz/RZBlockPool.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZWinProc4.h"
#include "rz/cRZCriticalSection.h"
#include "gz/cAttributeIDIterator.h"
#include "rz/cRZFastCompression3.h"
#include "rz/cRZLock.h"
#include "rz/MiscHelpersA.h" // cRZStd, cTSAudioAmbienceGlobalPrimitiveBase
#include "rz/cRZRefCount.h"
#include "rz/cRZTextFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZIStream.h"
#include "rz/cRZNullStreams.h"
#include "rz/cRZOStream.h"
#include "rz/RZFileStreams.h"
#include "rz/cDebugStream.h"
#include "rz/nGZLog.h"
#include "gz/cBaseParser.h"
#include "sg/cConfigParserState.h"
#include "gz/cGZBufferResource.h"
#include "gz/cGZBufferResourceFactory.h"
#include "gz/cGZDBRecordBitmapRes.h"
#include "gz/cGZPersistBufferResourceFactory.h"
#include "gz/cGZPersistResourceFactory.h"
#include "rz/cRZCursorResource.h"
#include "rz/cRZCursorResourceFactory.h"
#include "rz/cRZStringResourceFactory.h"
#include "gz/cSLTokenField.h"
#include "gz/cSLTokenRecord.h"
#include "gz/cSLTokenResourceFactory.h"
#include "gz/cSLTokenSerialRecordIO.h"
#include "ts/cTSPersistContext.h"
#include "world/cTSPatternBase.h"
#include "world/cTSTerrainPaintEntry.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistDBSegmentDirectoryFilesT.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
#include "ts/cTSStringSet.h"
#include "sg/cLODLevels.h"
#include "sg/cLotSkirt.h"
#include "sg/cLightRigAndCameraParserState.h"
#include "sg/cLotImposterManager.h"
#include "ts/nTSSGNHoodOccupantManager.h"
#include "sg/cMergedGeometryNode.h"
#include "sg/cNHoodFloraGeometryNode.h"
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt0;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt8;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt20;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt64;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt332;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vt340;
extern "C" const uint8_t ts2_cNHoodFloraGeometryNode_vbtable;
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt0=??_7cNHoodFloraGeometryNode@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIGeometryNode@nGZSceneGraph@@UcGeometryNodeBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt8=??_7cNHoodFloraGeometryNode@nTSSG@@6BcIGZPersistSerializableReferent@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt20=??_7cNHoodFloraGeometryNode@nTSSG@@6BcGZPersistResource@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt64=??_7cNHoodFloraGeometryNode@nTSSG@@6BcBaseGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt332=??_7cNHoodFloraGeometryNode@nTSSG@@6BcINHoodFloraGeometryNode@1@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vt340=??_7cNHoodFloraGeometryNode@nTSSG@@6BcISGResource@nGZSceneGraph@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodFloraGeometryNode_vbtable=??_8cNHoodFloraGeometryNode@nTSSG@@7B@")
#include "sg/cLightingParserState.h"
#include "sg/cMaterialParser.h"
#include "ts/cTSEffectsParser.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "rz/cRZStringResource.h"
#include "rz/cRZThreadSignal.h"
#include "rz/cRZVariant.h"
#include "rz/cTSIniFile.h"
#include "rz/cRZSerializableStream.h"
#include "ts/cTSEffectCurve.h"
#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"
#include "ts/cTSPersistCacheStrategyGenerational.h"
#include "ts/cTSPersistDBRecord.h"
#include "ts/cTSPersistDBSegmentInfo.h"
#include "gz/cGZPersistResourceKeyFilter.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "ts/cTSPersistResourceKeyFilterIgnoreDuplicates.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSPersistSpeculativeLoader.h"
#include "ts/cTSResourceFactoryString.h"
#include "sg/cCustomStatisticsTraversal.h"
#include "sg/cChoreoHandlerEvent.h"
#include "ts/cTSStringPool.h"
#include "world/cWorldOutsideSupport.h"
#include "misc/ClassesRound4.h"

extern "C" const uint8_t ts2_cTSPersistSpeculativeLoaderPhysicalLayer_vftable;
extern "C" const uint8_t ts2_cTSPersistSpeculativeLoader_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPersistSpeculativeLoaderPhysicalLayer_vftable=??_7cTSPersistSpeculativeLoaderPhysicalLayer@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistSpeculativeLoader_vftable=??_7cTSPersistSpeculativeLoader@@6B@")
#include "gz/cGZAny.h"
#include "gz/cGZExpatXmlParser.h"
#include "gz/cGZDBReadRecord.h"
#include "gz/cGZDBWriteRecordPackedFile.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistBinaryWriter.h"
#include "gz/cGZPersistSurveyorWriter.h"
#include "gz/cGZPersistDirectoryWatcher.h"
#include "ts/cTSArchiver.h"
#include "ts/cTSArchiveDesc.h"
#include "ts/cTSPersistGroupIDTranslation.h"
#include "gz/cGZPersistBinaryResource.h"
#include "gz/cGZPersistBinaryResourceFactory.h"
#include "ts/cTSNeighborGeneticDataTable.h"
#include "ts/cTSPersistResourceFactoryNeighborGeneticDataTable.h"
#include "ts/cTSStartupController.h"
#include "gz/cGZPersistDBRecord.h"
#include "gz/cGZPersistDBSegment.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDBSDFRecord.h"
#include "gz/cGZPersistDBSerialRecord.h"
#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "ts/cPreloadedRecord.h"
#include "ts/cRAMShadowRecord.h"
#include "gz/cRAMWriteRecord.h"
#include "simantics/cTSPersistResourceFactoryTreeTable.h"
#include "simantics/cTSTreeTable.h"

#include <windows.h>

#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// cBaseParser's compiler tables under C names: the primary, the two faces' and the two virtual base tables (the
// vbtables are paired too: our objects store them where the original stores the image's).
// The string property set's base built alone by the hooked 0x1bec45 (src/gz/cGZPropertySet.size.cpp).
#pragma comment(linker, "/alternatename:_ts2_cGZPropertySetStringBaseShell_vftable=??_7cGZPropertySetStringBaseShell@@6B@")
extern "C" const uint8_t ts2_cGZPropertySetStringBaseShell_vftable;
// nGZSceneGraph::cFrameCache's (lane 261206f).
#pragma comment(linker, "/alternatename:_ts2_cFrameCache_vftable=??_7cFrameCache@nGZSceneGraph@@6B@")
extern "C" const uint8_t ts2_cFrameCache_vftable;
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_vftable=??_7cBaseParser@nGZCommandParser@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_unknown_vftable=??_7cBaseParser@nGZCommandParser@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_parser_vftable=??_7cBaseParser@nGZCommandParser@@6BcIBaseParser@1@@")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_vbtable=??_8cBaseParser@nGZCommandParser@@7B01@@")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_parser_vbtable=??_8cBaseParser@nGZCommandParser@@7BcIBaseParser@1@@")
extern "C" const uint8_t ts2_cBaseParser_vftable, ts2_cBaseParser_unknown_vftable, ts2_cBaseParser_parser_vftable,
    ts2_cBaseParser_vbtable, ts2_cBaseParser_parser_vbtable;
// nTSSG::cConfigParserState's (lane 261201s), the same five.
#pragma comment(linker, "/alternatename:_ts2_cConfigParserState_vftable=??_7cConfigParserState@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cConfigParserState_unknown_vftable=??_7cConfigParserState@nTSSG@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cConfigParserState_parser_vftable=??_7cConfigParserState@nTSSG@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cConfigParserState_vbtable=??_8cConfigParserState@nTSSG@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cConfigParserState_parser_vbtable=??_8cConfigParserState@nTSSG@@7BcIBaseParser@nGZCommandParser@@@")
// cGZRESIDtoExtensionMap's (lane 261205c): the class has no OwnVTable, its only objects being cGZDBSegmentDirectoryFiles
// members.
#pragma comment(linker, "/alternatename:_ts2_cGZRESIDtoExtensionMap_vftable=??_7cGZRESIDtoExtensionMap@@6B@")
extern "C" const uint8_t ts2_cGZRESIDtoExtensionMap_vftable;
extern "C" const uint8_t ts2_cConfigParserState_vftable, ts2_cConfigParserState_unknown_vftable,
    ts2_cConfigParserState_parser_vftable, ts2_cConfigParserState_vbtable, ts2_cConfigParserState_parser_vbtable;
// nGZSceneGraph::cLODLevelsTable's (lane 261202a), the same five.
#pragma comment(linker, "/alternatename:_ts2_cLODLevelsTable_vftable=??_7cLODLevelsTable@nGZSceneGraph@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLODLevelsTable_unknown_vftable=??_7cLODLevelsTable@nGZSceneGraph@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cLODLevelsTable_parser_vftable=??_7cLODLevelsTable@nGZSceneGraph@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLODLevelsTable_vbtable=??_8cLODLevelsTable@nGZSceneGraph@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLODLevelsTable_parser_vbtable=??_8cLODLevelsTable@nGZSceneGraph@@7BcIBaseParser@nGZCommandParser@@@")
extern "C" const uint8_t ts2_cLODLevelsTable_vftable, ts2_cLODLevelsTable_unknown_vftable, ts2_cLODLevelsTable_parser_vftable,
    ts2_cLODLevelsTable_vbtable, ts2_cLODLevelsTable_parser_vbtable;
// cTSFamilyDataImportExportContext's (lane 261214v): cITSFamilyDataImportExportContext at +0, cIGZSerializable at +4.
#pragma comment(linker, "/alternatename:_ts2_cTSFamilyDataImportExportContext_vftable=??_7cTSFamilyDataImportExportContext@@6BcITSFamilyDataImportExportContext@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSFamilyDataImportExportContext_serial_vftable=??_7cTSFamilyDataImportExportContext@@6BcIGZSerializable@@@")
extern "C" const uint8_t ts2_cTSFamilyDataImportExportContext_vftable, ts2_cTSFamilyDataImportExportContext_serial_vftable;
// cTSNeighborhoodDataImportExportContext's (lane 261214v): +0, +8, +0xc, +0x10, +0x14.
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborhoodDataImportExportContext_vftable=??_7cTSNeighborhoodDataImportExportContext@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborhoodDataImportExportContext_hood_vftable=??_7cTSNeighborhoodDataImportExportContext@@6BcITSNeighborhoodDataImportExportContext@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborhoodDataImportExportContext_family_vftable=??_7cTSNeighborhoodDataImportExportContext@@6BcITSFamilyDataImportExportContext@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborhoodDataImportExportContext_neighbor_vftable=??_7cTSNeighborhoodDataImportExportContext@@6BcITSNeighborDataImportExportContext@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSNeighborhoodDataImportExportContext_serial_vftable=??_7cTSNeighborhoodDataImportExportContext@@6BcIGZSerializable@@@")
extern "C" const uint8_t ts2_cTSNeighborhoodDataImportExportContext_vftable, ts2_cTSNeighborhoodDataImportExportContext_hood_vftable,
    ts2_cTSNeighborhoodDataImportExportContext_family_vftable, ts2_cTSNeighborhoodDataImportExportContext_neighbor_vftable,
    ts2_cTSNeighborhoodDataImportExportContext_serial_vftable;
// nTSSG::cLotImposterManager's (lane 261213z): cILotImposterManager at +0, cIGZMessageTarget2 at +4.
#pragma comment(linker, "/alternatename:_ts2_cLotImposterManager_vftable=??_7cLotImposterManager@nTSSG@@6BcILotImposterManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cLotImposterManager_message_vftable=??_7cLotImposterManager@nTSSG@@6BcIGZMessageTarget2@@@")
extern "C" const uint8_t ts2_cLotImposterManager_vftable, ts2_cLotImposterManager_message_vftable;
// nTSSG::cNHoodOccupantManager's (lane 261216c): rz::cRZUnknown at +0, cINHoodOccupantManager at +8, cIGZMessageTarget2 at +0xc.
#pragma comment(linker, "/alternatename:_ts2_cNHoodOccupantManager_vftable=??_7cNHoodOccupantManager@nTSSG@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodOccupantManager_scene_vftable=??_7cNHoodOccupantManager@nTSSG@@6BcINHoodOccupantManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_cNHoodOccupantManager_message_vftable=??_7cNHoodOccupantManager@nTSSG@@6BcIGZMessageTarget2@@@")
extern "C" const uint8_t ts2_cNHoodOccupantManager_vftable, ts2_cNHoodOccupantManager_scene_vftable, ts2_cNHoodOccupantManager_message_vftable;
// nTSSG::cLightRigAndCameraParserState's (lane 261202a), the same five.
#pragma comment(linker, "/alternatename:_ts2_cLightRigAndCameraParserState_vftable=??_7cLightRigAndCameraParserState@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLightRigAndCameraParserState_unknown_vftable=??_7cLightRigAndCameraParserState@nTSSG@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightRigAndCameraParserState_parser_vftable=??_7cLightRigAndCameraParserState@nTSSG@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightRigAndCameraParserState_vbtable=??_8cLightRigAndCameraParserState@nTSSG@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightRigAndCameraParserState_parser_vbtable=??_8cLightRigAndCameraParserState@nTSSG@@7BcIBaseParser@nGZCommandParser@@@")
extern "C" const uint8_t ts2_cLightRigAndCameraParserState_vftable, ts2_cLightRigAndCameraParserState_unknown_vftable,
    ts2_cLightRigAndCameraParserState_parser_vftable, ts2_cLightRigAndCameraParserState_vbtable,
    ts2_cLightRigAndCameraParserState_parser_vbtable;
// cTSLightingParserState's and nTSSG::cLightingParserState's (lane 261202a), the same five each.
#pragma comment(linker, "/alternatename:_ts2_cTSLightingParserState_vftable=??_7cTSLightingParserState@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSLightingParserState_unknown_vftable=??_7cTSLightingParserState@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLightingParserState_parser_vftable=??_7cTSLightingParserState@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLightingParserState_vbtable=??_8cTSLightingParserState@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLightingParserState_parser_vbtable=??_8cTSLightingParserState@@7BcIBaseParser@nGZCommandParser@@@")
extern "C" const uint8_t ts2_cTSLightingParserState_vftable, ts2_cTSLightingParserState_unknown_vftable,
    ts2_cTSLightingParserState_parser_vftable, ts2_cTSLightingParserState_vbtable, ts2_cTSLightingParserState_parser_vbtable;
#pragma comment(linker, "/alternatename:_ts2_cLightingParserState_vftable=??_7cLightingParserState@nTSSG@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cLightingParserState_unknown_vftable=??_7cLightingParserState@nTSSG@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightingParserState_parser_vftable=??_7cLightingParserState@nTSSG@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightingParserState_vbtable=??_8cLightingParserState@nTSSG@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cLightingParserState_parser_vbtable=??_8cLightingParserState@nTSSG@@7BcIBaseParser@nGZCommandParser@@@")
extern "C" const uint8_t ts2_cLightingParserState_vftable, ts2_cLightingParserState_unknown_vftable,
    ts2_cLightingParserState_parser_vftable, ts2_cLightingParserState_vbtable, ts2_cLightingParserState_parser_vbtable;

// nGZSceneGraph::cMaterialParser's (lane 261202a): the primary, the three faces' and the three virtual base tables.
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_vftable=??_7cMaterialParser@nGZSceneGraph@@6BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_unknown_vftable=??_7cMaterialParser@nGZSceneGraph@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_parser_vftable=??_7cMaterialParser@nGZSceneGraph@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_material_vftable=??_7cMaterialParser@nGZSceneGraph@@6BcIMaterialParser@1@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_vbtable=??_8cMaterialParser@nGZSceneGraph@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_parser_vbtable=??_8cMaterialParser@nGZSceneGraph@@7BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cMaterialParser_material_vbtable=??_8cMaterialParser@nGZSceneGraph@@7BcIMaterialParser@1@@")
extern "C" const uint8_t ts2_cMaterialParser_vftable, ts2_cMaterialParser_unknown_vftable, ts2_cMaterialParser_parser_vftable, ts2_cMaterialParser_material_vftable, ts2_cMaterialParser_vbtable, ts2_cMaterialParser_parser_vbtable, ts2_cMaterialParser_material_vbtable;
// cTSEffectsParser's (lane 261202a): the primary, the three faces' and the three virtual base tables.
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_vftable=??_7cTSEffectsParser@@6BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_unknown_vftable=??_7cTSEffectsParser@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_parser_vftable=??_7cTSEffectsParser@@6BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_effects_vftable=??_7cTSEffectsParser@@6BcITSEffectsParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_vbtable=??_8cTSEffectsParser@@7BcBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_parser_vbtable=??_8cTSEffectsParser@@7BcIBaseParser@nGZCommandParser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSEffectsParser_effects_vbtable=??_8cTSEffectsParser@@7BcITSEffectsParser@@@")
extern "C" const uint8_t ts2_cTSEffectsParser_vftable, ts2_cTSEffectsParser_unknown_vftable, ts2_cTSEffectsParser_parser_vftable, ts2_cTSEffectsParser_effects_vftable, ts2_cTSEffectsParser_vbtable, ts2_cTSEffectsParser_parser_vbtable, ts2_cTSEffectsParser_effects_vbtable;

#pragma comment(linker, "/alternatename:_ts2_cOStreamStringBehaviourAdaptor_vftable=??_7cOStreamStringBehaviourAdaptor@@6B@")
extern "C" const uint8_t ts2_cOStreamStringBehaviourAdaptor_vftable;
#pragma comment(linker, "/alternatename:_ts2_cIStreamStringBehaviourAdaptor_vftable=??_7cIStreamStringBehaviourAdaptor@@6B@")
extern "C" const uint8_t ts2_cIStreamStringBehaviourAdaptor_vftable;

// gzexpr::cExpressionFunction's two tables (lane 261204f): what its destructor leaves.
#pragma comment(linker, "/alternatename:_ts2_gzexpr_cExpressionFunction_vftable=??_7cExpressionFunction@gzexpr@@6BcFunction@1@@")
#pragma comment(linker, "/alternatename:_ts2_gzexpr_cExpressionFunction_face_vftable=??_7cExpressionFunction@gzexpr@@6BcIExpressionFunction@1@@")
extern "C" const uint8_t ts2_gzexpr_cExpressionFunction_vftable, ts2_gzexpr_cExpressionFunction_face_vftable;

// cTSBusinessInfo's three tables (lane 261218h): its constructor calls GZCOM(), so none is made here.
#pragma comment(linker, "/alternatename:_ts2_cTSBusinessInfo_vftable=??_7cTSBusinessInfo@@6BcITSBusinessInfo@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSBusinessInfo_serial_vftable=??_7cTSBusinessInfo@@6BcIGZSerializable@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSBusinessInfo_unknown_vftable=??_7cTSBusinessInfo@@6BcRZUnknown@@@")
extern "C" const uint8_t ts2_cTSBusinessInfo_vftable, ts2_cTSBusinessInfo_serial_vftable,
    ts2_cTSBusinessInfo_unknown_vftable;

// cTSWeatherInfo's four tables (lane 261216k): its constructor asks the tuning tables, so none is made here.
#pragma comment(linker, "/alternatename:_ts2_cTSWeatherInfo_vftable=??_7cTSWeatherInfo@@6BcITSWeatherInfo@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWeatherInfo_serial_vftable=??_7cTSWeatherInfo@@6BcIGZSerializable@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWeatherInfo_describe_vftable=??_7cTSWeatherInfo@@6BcIGZSelfDescribing@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWeatherInfo_unknown_vftable=??_7cTSWeatherInfo@@6BcRZUnknown@@@")
extern "C" const uint8_t ts2_cTSWeatherInfo_vftable, ts2_cTSWeatherInfo_serial_vftable, ts2_cTSWeatherInfo_describe_vftable,
    ts2_cTSWeatherInfo_unknown_vftable;

// cGZWinDragAndDropManager's five vtables (lane 261216q): +0, +4, +8, +12, +36.
#pragma comment(linker, "/alternatename:_ts2_cGZWinDragAndDropManager_vt0=??_7cGZWinDragAndDropManager@@6BcIGZWinDragAndDropManager@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDragAndDropManager_vt4=??_7cGZWinDragAndDropManager@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDragAndDropManager_vt8=??_7cGZWinDragAndDropManager@@6BcIGZSystemService@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDragAndDropManager_vt12=??_7cGZWinDragAndDropManager@@6BcRZUnknownMT@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinDragAndDropManager_vt36=??_7cGZWinDragAndDropManager@@6BcGZWin@@@")
extern "C" const uint8_t ts2_cGZWinDragAndDropManager_vt0, ts2_cGZWinDragAndDropManager_vt4,
    ts2_cGZWinDragAndDropManager_vt8, ts2_cGZWinDragAndDropManager_vt12, ts2_cGZWinDragAndDropManager_vt36;

namespace vtpair {
namespace {

// The vtable our compiler gave a parser command or key filter class: the word a made object holds at +0 (they are cheap
// to make and have no other face).
template <class T, class... Args> const void *CommandVTable(Args... args)
{
    static const void *const table = [&] {
        T command(args...);
        const void *word;
        std::memcpy(&word, &command, sizeof(word));
        return word;
    }();
    return table;
}

// The vtable word at `offset` in an object of the parser's expression function T (+0 the function's, +4 the face's).
template <class T, unsigned Offset> const void *FunctionVTable()
{
    static const void *const table = [] {
        T function;
        const void *word;
        std::memcpy(&word, reinterpret_cast<const char *>(&function) + Offset, sizeof(word));
        return word;
    }();
    return table;
}

// cStateHeader's own table (it is abstract: no object of it alone is made). Read while it is the object's table: in the
// constructor of a second base, which runs after cStateHeader's and before the derived class's table is stored.
const void *StateHeaderVTable()
{
    static const void *const table = [] {
        struct Capture {
            explicit Capture(const void *header) { std::memcpy(&word, header, sizeof(word)); }
            const void *word;
        };
        struct Probe : nGZGraphic4::cStateHeader, Capture {
            Probe() : Capture(static_cast<const nGZGraphic4::cStateHeader *>(this)) {}
            void CloneInto(void *) const override {}
        };
        return Probe().word;
    }();
    return table;
}

extern "C" const uint8_t ts2_cGZPersistResourceFactory_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistResourceFactory_vftable=??_7cGZPersistResourceFactory@@6B@")
const void *cGZPersistResourceFactoryTable() { return &ts2_cGZPersistResourceFactory_vftable; }
extern "C" const uint8_t ts2_cGZPersistBufferResourceFactory_vftable;
extern "C" const uint8_t ts2_cGZPersistBufferResourceFactory_face_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBufferResourceFactory_vftable=??_7cGZPersistBufferResourceFactory@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZPersistBufferResourceFactory_face_vftable=??_7cGZPersistBufferResourceFactory@@6BcIGZPersistBufferResourceFactory@@@")
const void *cGZPersistBufferResourceFactoryTable() { return &ts2_cGZPersistBufferResourceFactory_vftable; }
const void *cGZPersistBufferResourceFactoryFaceTable() { return &ts2_cGZPersistBufferResourceFactory_face_vftable; }

extern "C" const uint8_t ts2_cTSResourceFactoryForIGZSerializable_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSResourceFactoryForIGZSerializable_vftable=??_7cTSResourceFactoryForIGZSerializable@@6B@")
const void *cTSResourceFactoryForIGZSerializableTable() { return &ts2_cTSResourceFactoryForIGZSerializable_vftable; }
extern "C" const uint8_t ts2_cTSResourceFactoryStringSet_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSResourceFactoryStringSet_vftable=??_7cTSResourceFactoryStringSet@@6B@")
const void *cTSResourceFactoryStringSetTable() { return &ts2_cTSResourceFactoryStringSet_vftable; }
extern "C" const uint8_t ts2_cTSStringSet_vftable, ts2_cTSStringSet_persist_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSStringSet_vftable=??_7cTSStringSet@@6BcITSStringSet@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSStringSet_persist_vftable=??_7cTSStringSet@@6BcIGZPersistResource@@@")
const void *cTSStringSetTable() { return &ts2_cTSStringSet_vftable; }
const void *cTSStringSetPersistTable() { return &ts2_cTSStringSet_persist_vftable; }
extern "C" const uint8_t ts2_cTSPersistContext_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPersistContext_vftable=??_7cTSPersistContext@@6BcITSPersistContext@@@")
const void *cTSPersistContextTable() { return &ts2_cTSPersistContext_vftable; }

// nTSSG::cLightingManager's compiler tables (lane 261209i): the manager's (+0, cILightingManager) and the message
// target face's (+4).
extern "C" const uint8_t ts2_nTSSG_cLightingManager_vftable, ts2_nTSSG_cLightingManager_target_vftable;
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cLightingManager_vftable=??_7cLightingManager@nTSSG@@6BcILightingManager@1@@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cLightingManager_target_vftable=??_7cLightingManager@nTSSG@@6BcIGZMessageTarget2@@@")

// nTSSG::cTSSGSystem's compiler tables (lane 261210a): the system's (+0, through the behaviour template), the message
// target face's (+8) and the system service face's (+0xc).
extern "C" const uint8_t ts2_nTSSG_cTSSGSystem_vftable, ts2_nTSSG_cTSSGSystem_target_vftable,
    ts2_nTSSG_cTSSGSystem_service_vftable;
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cTSSGSystem_vftable=??_7cTSSGSystem@nTSSG@@6B?$cAbstractBehaviorTypeMT@VcITSSGSystem@nTSSG@@UcTSSGSystemBehaviorTraits@2@@nGZEvent@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cTSSGSystem_target_vftable=??_7cTSSGSystem@nTSSG@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSSG_cTSSGSystem_service_vftable=??_7cTSSGSystem@nTSSG@@6BcIGZSystemService@@@")

// The animation targets' compiler tables (lane 261210f).
extern "C" const uint8_t ts2_nGZSceneDBAnim_cAnimTargetConstProxy_vftable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cAnimTargetConstProxy_vftable=??_7cAnimTargetConstProxy@nGZSceneDBAnim@@6B@")
extern "C" const uint8_t ts2_nGZSceneDBAnim_cAnimTarget_vftable, ts2_nGZSceneDBAnim_cAnimTarget_vftable_face,
    ts2_nGZSceneDBAnim_cAnimTarget_vbtable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cAnimTarget_vftable=??_7cAnimTarget@nGZSceneDBAnim@@6B01@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cAnimTarget_vftable_face=??_7cAnimTarget@nGZSceneDBAnim@@6BcIAnimTarget@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cAnimTarget_vbtable=??_8cAnimTarget@nGZSceneDBAnim@@7B@")
extern "C" const uint8_t ts2_nGZSceneDBAnim_cPath_vftable, ts2_nGZSceneDBAnim_cPath_vftable_unknown,
    ts2_nGZSceneDBAnim_cPath_vftable_face, ts2_nGZSceneDBAnim_cPath_vbtable, ts2_nGZSceneDBAnim_cPath_vbtable_face;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cPath_vftable=??_7cPath@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cPath_vftable_unknown=??_7cPath@nGZSceneDBAnim@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cPath_vftable_face=??_7cPath@nGZSceneDBAnim@@6BcIPath@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cPath_vbtable=??_8cPath@nGZSceneDBAnim@@7B01@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cPath_vbtable_face=??_8cPath@nGZSceneDBAnim@@7BcIPath@1@@")
// nGZSceneDBAnim::cLocoCycle's compiler tables (lane 261214zh).
extern "C" const uint8_t ts2_nGZSceneDBAnim_cLocoCycle_vftable, ts2_nGZSceneDBAnim_cLocoCycle_vftable_unknown,
    ts2_nGZSceneDBAnim_cLocoCycle_vftable_face, ts2_nGZSceneDBAnim_cLocoCycle_vbtable,
    ts2_nGZSceneDBAnim_cLocoCycle_vbtable_face;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cLocoCycle_vftable=??_7cLocoCycle@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cLocoCycle_vftable_unknown=??_7cLocoCycle@nGZSceneDBAnim@@6BcIGZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cLocoCycle_vftable_face=??_7cLocoCycle@nGZSceneDBAnim@@6BcILocoCycle@1@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cLocoCycle_vbtable=??_8cLocoCycle@nGZSceneDBAnim@@7B01@@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cLocoCycle_vbtable_face=??_8cLocoCycle@nGZSceneDBAnim@@7BcILocoCycle@1@@")

// Uber channels and cEventKeyConst compiler tables (lane 261214zf).
extern "C" const uint8_t ts2_nGZSceneDBAnim_cChannelUber_vftable, ts2_nGZSceneDBAnim_cChannelUberQ_vftable,
    ts2_nGZSceneDBAnim_cChannelUberXYZ_vftable, ts2_nGZSceneDBAnim_cChannelUberAttribute_vftable,
    ts2_nGZSceneDBAnim_cEventKeyConst_vftable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cChannelUber_vftable=??_7cChannelUber@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cChannelUberQ_vftable=??_7cChannelUberQ@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cChannelUberXYZ_vftable=??_7cChannelUberXYZ@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cChannelUberAttribute_vftable=??_7cChannelUberAttribute@nGZSceneDBAnim@@6B@")
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cEventKeyConst_vftable=??_7cEventKeyConst@nGZSceneDBAnim@@6B@")

extern "C" const uint8_t ts2_cTSRoutingObjectAggregate_vftable, ts2_cTSRoutingObjectAggregate_vftable_face,
    ts2_cTSRoutingObjectAggregate_vbtable;
#pragma comment(linker, "/alternatename:_ts2_cTSRoutingObjectAggregate_vftable=??_7cTSRoutingObjectAggregate@@6BcITSRoutingObjectAggregate@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSRoutingObjectAggregate_vftable_face=??_7cTSRoutingObjectAggregate@@6BcIEdithObjectAggregate@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSRoutingObjectAggregate_vbtable=??_8cTSRoutingObjectAggregate@@7B@")

extern "C" const uint8_t ts2_nGZSceneDBAnim_cIKTargetConstProxy_vftable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cIKTargetConstProxy_vftable=??_7cIKTargetConstProxy@nGZSceneDBAnim@@6B@")
extern "C" const uint8_t ts2_nGZSceneDBAnim_cIKChainConstProxy_vftable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cIKChainConstProxy_vftable=??_7cIKChainConstProxy@nGZSceneDBAnim@@6B@")
extern "C" const uint8_t ts2_nGZSceneDBAnim_cEventChannelConstProxy_vftable;
#pragma comment(linker, "/alternatename:_ts2_nGZSceneDBAnim_cEventChannelConstProxy_vftable=??_7cEventChannelConstProxy@nGZSceneDBAnim@@6B@")
const Entry kPairs[] = {
    {"cGZSndEa@snd", 0xe800e4, [] { return static_cast<const void *>(&ts2_cGZSndEa_snd_vftable); }},
    {"cGZSndEa@update", 0xe801a8, [] { return static_cast<const void *>(&ts2_cGZSndEa_update_vftable); }},
    {"cGZSndEa@source", 0xe801bc, [] { return static_cast<const void *>(&ts2_cGZSndEa_source_vftable); }},
    {"cGZSndEa@effects", 0xe801d4, [] { return static_cast<const void *>(&ts2_cGZSndEa_effects_vftable); }},
    {"cGZSndEa@elapsed", 0xe80208, [] { return static_cast<const void *>(&ts2_cGZSndEa_elapsed_vftable); }},
    {"cGZSndEa@streamed", 0xe8021c, [] { return static_cast<const void *>(&ts2_cGZSndEa_streamed_vftable); }},
    {"cGZSndEa@completion", 0xe80234, [] { return static_cast<const void *>(&ts2_cGZSndEa_completion_vftable); }},
    {"cGZSndEa3d@snd", 0xe80264, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_snd_vftable); }},
    {"cGZSndEa3d@update", 0xe80328, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_update_vftable); }},
    {"cGZSndEa3d@source", 0xe8033c, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_source_vftable); }},
    {"cGZSndEa3d@effects", 0xe80354, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_effects_vftable); }},
    {"cGZSndEa3d@elapsed", 0xe80388, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_elapsed_vftable); }},
    {"cGZSndEa3d@streamed", 0xe8039c, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_streamed_vftable); }},
    {"cGZSndEa3d@completion", 0xe803b4, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_completion_vftable); }},
    {"cGZSndEa3d@place", 0xe803d0, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_place_vftable); }},
    {"cGZSndEa3d@extent", 0xe80418, [] { return static_cast<const void *>(&ts2_cGZSndEa3d_extent_vftable); }},
    {"cGZSndEaPacket@own", 0xe80450, [] { return static_cast<const void *>(&ts2_cGZSndEaPacket_own_vftable); }},
    {"cTSTreeStack", cTSTreeStack::kVTable, [] { return static_cast<const void *>(&ts2_cTSTreeStack_vftable); }},
    {"cTSTreeSim", cTSTreeSim::kVTable, [] { return static_cast<const void *>(&ts2_cTSTreeSim_vftable); }},
    {"cTSTreeSim@cRZUnknown", cTSTreeSim::kUnknownVTable, [] { return static_cast<const void *>(&ts2_cTSTreeSim_unknown_vftable); }},
    {"cEdithObject", cEdithObject::kVTable, [] { return static_cast<const void *>(&ts2_cEdithObject_vftable); }},
    {"cEdithObject@cRZUnknown", cEdithObject::kUnknownVTable, [] { return static_cast<const void *>(&ts2_cEdithObject_unknown_vftable); }},
    {"cEdithObject@cIEdithObject", cEdithObject::kEdithVTable, [] { return static_cast<const void *>(&ts2_cEdithObject_edith_vftable); }},
    {"cTSObject", cTSObject::kVTablePrimary, [] { return static_cast<const void *>(&ts2_cTSObject_vftable); }},
    {"cTSObject@cITSTreeSim", cTSObject::kVTableTreeSim, [] { return static_cast<const void *>(&ts2_cTSObject_treesim_vftable); }},
    {"cTSObject@cRZUnknown", cTSObject::kVTableUnknown, [] { return static_cast<const void *>(&ts2_cTSObject_unknown_vftable); }},
    {"cTSObject@cIEdithObject", cTSObject::kVTableEdith, [] { return static_cast<const void *>(&ts2_cTSObject_edith_vftable); }},
    {"cRZWinKeyAccelerator", cRZWinKeyAccelerator::kOriginalVTable, [] { return cRZWinKeyAccelerator::OwnVTable(); }},
    {"cRZWinKeyAcceleratorRes", cRZWinKeyAcceleratorRes::kOriginalVTable,
     [] { return cRZWinKeyAcceleratorRes::OwnVTable(); }},
    {"cRZWinKeyAcceleratorRes@cGZPersistResource", cRZWinKeyAcceleratorRes::kOriginalResourceVTable,
     [] { return cRZWinKeyAcceleratorRes::OwnResourceVTable(); }},
    {"cTSUIToolHotKeyFilter (+0 cIGZWinMessageFilter)", cTSUIToolHotKeyFilter::kFilterVTable,
     [] { return static_cast<const void *>(&ts2_cTSUIToolHotKeyFilter_filter_vftable); }},
    {"cTSUIToolHotKeyFilter (+4 cRZRefCount)", cTSUIToolHotKeyFilter::kRefCountVTable,
     [] { return static_cast<const void *>(&ts2_cTSUIToolHotKeyFilter_refcount_vftable); }},
    {"nGZSceneDBAnim::cChannelUber", 0xe67c44u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cChannelUber_vftable); }},
    {"nGZSceneDBAnim::cChannelUberQ", 0xe6431cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cChannelUberQ_vftable); }},
    {"nGZSceneDBAnim::cChannelUberXYZ", 0xe64354u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cChannelUberXYZ_vftable); }},
    {"nGZSceneDBAnim::cChannelUberAttribute", 0xe6438cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cChannelUberAttribute_vftable); }},
    {"nGZSceneDBAnim::cEventKeyConst", 0xe67f00u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cEventKeyConst_vftable); }},
    {"nGZSceneDBAnim::cIKTargetConstProxy", 0xe68504u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cIKTargetConstProxy_vftable); }},
    {"nGZSceneDBAnim::cIKChainConstProxy", 0xe685a4u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cIKChainConstProxy_vftable); }},
    {"nGZSceneDBAnim::cEventChannelConstProxy", 0xe67f50u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cEventChannelConstProxy_vftable); }},
    {"nGZSceneDBAnim::cAnimTargetConstProxy", 0xe68444u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cAnimTargetConstProxy_vftable); }},
    {"nGZSceneDBAnim::cAnimTarget", 0xe65c38u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cAnimTarget_vftable); }},
    {"nGZSceneDBAnim::cAnimTarget (cIAnimTarget face)", 0xe65c40u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cAnimTarget_vftable_face); }},
    {"nGZSceneDBAnim::cAnimTarget (vbtable)", 0xe65cd4u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cAnimTarget_vbtable); }},
    {"nGZSceneDBAnim::cPath", 0xe64854u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cPath_vftable); }},
    {"nGZSceneDBAnim::cPath (cIGZUnknown)", 0xe6485cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cPath_vftable_unknown); }},
    {"nGZSceneDBAnim::cPath (cIPath face)", 0xe6486cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cPath_vftable_face); }},
    {"nGZSceneDBAnim::cPath (vbtable)", 0xe648d0u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cPath_vbtable); }},
    {"nGZSceneDBAnim::cPath (cIPath vbtable)", 0xe648dcu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cPath_vbtable_face); }},
    {"nGZSceneDBAnim::cLocoCycle", 0xe65980u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cLocoCycle_vftable); }},
    {"nGZSceneDBAnim::cLocoCycle (cIGZUnknown)", 0xe6598cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cLocoCycle_vftable_unknown); }},
    {"nGZSceneDBAnim::cLocoCycle (cILocoCycle face)", 0xe6599cu,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cLocoCycle_vftable_face); }},
    {"nGZSceneDBAnim::cLocoCycle (vbtable)", 0xe65a94u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cLocoCycle_vbtable); }},
    {"nGZSceneDBAnim::cLocoCycle (cILocoCycle vbtable)", 0xe65aa0u,
     [] { return static_cast<const void *>(&ts2_nGZSceneDBAnim_cLocoCycle_vbtable_face); }},
    {"nTSSG::cTSSGSystem", 0xdae264u, [] { return static_cast<const void *>(&ts2_nTSSG_cTSSGSystem_vftable); }},
    {"nTSSG::cTSSGSystem (message target face)", 0xdae3f8u,
     [] { return static_cast<const void *>(&ts2_nTSSG_cTSSGSystem_target_vftable); }},
    {"nTSSG::cTSSGSystem (system service face)", 0xdae40cu,
     [] { return static_cast<const void *>(&ts2_nTSSG_cTSSGSystem_service_vftable); }},
    {"nTSSG::cLightingManager", 0xdb5e90u,
     [] { return static_cast<const void *>(&ts2_nTSSG_cLightingManager_vftable); }},
    {"nTSSG::cLightingManager (message target face)", 0xdb5f4cu,
     [] { return static_cast<const void *>(&ts2_nTSSG_cLightingManager_target_vftable); }},
    {"cGZPersistResourceFactory", cGZPersistResourceFactory::kVTable, &cGZPersistResourceFactoryTable},
    {"cGZPersistBufferResourceFactory", cGZPersistBufferResourceFactory::kVTable, &cGZPersistBufferResourceFactoryTable},
    {"cGZPersistBufferResourceFactory (face)", cGZPersistBufferResourceFactory::kFaceVTable,
     &cGZPersistBufferResourceFactoryFaceTable},
    {"cTSPersistContext", cTSPersistContext::kVTable, &cTSPersistContextTable},
    {"cTSResourceFactoryForIGZSerializable", cTSResourceFactoryForIGZSerializable::kVTable,
     &cTSResourceFactoryForIGZSerializableTable},
    {"cTSResourceFactoryStringSet", cTSResourceFactoryStringSet::kVTable, &cTSResourceFactoryStringSetTable},
    {"cTSStringSet", cTSStringSet::kVTable, &cTSStringSetTable},
    {"cTSStringSet +4", cTSStringSet::kPersistVTable, &cTSStringSetPersistTable},
    {"cTSPersistCacheStrategyGenerational", cTSPersistCacheStrategyGenerational::kVTable,
     &cTSPersistCacheStrategyGenerational::OwnVTable},
    {"cTSPersistCacheStrategyGenerational +4", cTSPersistCacheStrategyGenerational::kSubVTable,
     &cTSPersistCacheStrategyGenerational::OwnSubVTable},
    {"cGZPersistDBSegmentMultiPackedFiles", cGZPersistDBSegmentMultiPackedFiles::kVTable,
     &cGZPersistDBSegmentMultiPackedFiles::OwnVTable},
    {"cGZPersistDBSegmentMultiPackedFiles +0x18", cGZPersistDBSegmentMultiPackedFiles::kSubVTable,
     &cGZPersistDBSegmentMultiPackedFiles::OwnSubVTable},
    {"cGZPersistBinaryReader", cGZPersistBinaryReader::kVTable, &cGZPersistBinaryReader::OwnVTable},
    {"cGZPersistBinaryWriter", cGZPersistBinaryWriter::kVTable, &cGZPersistBinaryWriter::OwnVTable},
    {"cGZPersistSurveyorWriter", cGZPersistSurveyorWriter::kVTable, &cGZPersistSurveyorWriter::OwnVTable},
    {"cGZPersistDirectoryWatcher", cGZPersistDirectoryWatcher::kVTable, &cGZPersistDirectoryWatcher::OwnVTable},
    {"cTSArchiver", cTSArchiver::kVTable, &cTSArchiver::OwnVTable},
    {"cTSArchiver::cITSArchiver", cTSArchiver::kArchiverVTable, &cTSArchiver::OwnArchiverVTable},
    {"cTSArchiveDesc", cTSArchiveDesc::kVTable, &cTSArchiveDesc::OwnVTable},
    {"cTSArchiveDesc::cITSArchiveDesc", cTSArchiveDesc::kArchiveDescVTable, &cTSArchiveDesc::OwnArchiveDescVTable},
    {"cTSPersistGroupIDTranslation", cTSPersistGroupIDTranslation::kVTable, &cTSPersistGroupIDTranslation::OwnVTable},
    {"cTSPersistGroupIDTranslation::cITSPersistGroupIDTranslation", cTSPersistGroupIDTranslation::kGroupTranslationVTable,
     &cTSPersistGroupIDTranslation::OwnGroupTranslationVTable},
    {"cTSPersistGroupIDTranslation::cITSPersistKeyTranslation", cTSPersistGroupIDTranslation::kKeyTranslationVTable,
     &cTSPersistGroupIDTranslation::OwnKeyTranslationVTable},
    {"cGZPersistBinaryResource", cGZPersistBinaryResource::kVTable, &cGZPersistBinaryResource::OwnVTable},
    {"cGZPersistBinaryResource::cIGZPersistBinaryResource", cGZPersistBinaryResource::kBinaryFaceVTable,
     &cGZPersistBinaryResource::OwnBinaryFaceVTable},
    {"cGZPersistBinaryResourceFactory", cGZPersistBinaryResourceFactory::kVTable, &cGZPersistBinaryResourceFactory::OwnVTable},
    {"cTSNeighborGeneticDataTable", cTSNeighborGeneticDataTable::kVTable, &cTSNeighborGeneticDataTable::OwnVTable},
    {"cTSNeighborGeneticDataTable::cITSDataContainer", cTSNeighborGeneticDataTable::kContainerVTable, &cTSNeighborGeneticDataTable::OwnContainerVTable},
    {"cTSNeighborGeneticDataTable::cIGZPersistResource", cTSNeighborGeneticDataTable::kPersistVTable, &cTSNeighborGeneticDataTable::OwnPersistVTable},
    {"cTSPersistResourceFactoryNeighborGeneticDataTable", cTSPersistResourceFactoryNeighborGeneticDataTable::kVTable,
     &cTSPersistResourceFactoryNeighborGeneticDataTable::OwnVTable},
    {"cTSStartupController", cTSStartupController::kVTable, &cTSStartupController::OwnVTable},
    {"appbase::cRZDate", appbase::cRZDate::kVTable, [] { return static_cast<const void *>(&ts2_cRZDate_vftable); }},
    {"cTSLotCatalogEntry", cTSLotCatalogEntry::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSLotCatalogEntry_vftable); }},
    {"cTSLotCatalogEntry (entry face)", cTSLotCatalogEntry::kOriginalEntryVTable,
     [] { return static_cast<const void *>(&ts2_cTSLotCatalogEntry_entry_vftable); }},
    {"cRZThread", cRZThread::kVTable, [] { return static_cast<const void *>(&ts2_cRZThread_vftable); }},
    {"cRZCallbackThread", cRZCallbackThread::kVTable,
     [] { return static_cast<const void *>(&ts2_cRZCallbackThread_vftable); }},
    {"cRZCallbackThread (startable face)", cRZCallbackThread::kStartableVTable,
     [] { return static_cast<const void *>(&ts2_cRZCallbackThread_startable_vftable); }},
    {"nGZSceneGraph::cFrameCache", nGZSceneGraph::cFrameCache::kVTable,
     [] { return static_cast<const void *>(&ts2_cFrameCache_vftable); }},
    {"cRZString", cRZString::kVTable, &cRZString::OwnVTable},
    {"cRZCmdLine", cRZCmdLine::kVTable, &cRZCmdLine::OwnVTable},
    {"cGZPropertySetT<string traits> (built alone, 0x1bec45)", cGZPropertySetStringBase::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cGZPropertySetStringBaseShell_vftable); }},
    {"cTSPersistDBSegmentInfo", cTSPersistDBSegmentInfo::kVTable, &cTSPersistDBSegmentInfo::OwnVTable},
    {"cTSPersistDBSegmentInfo (cRZUnknown face)", cTSPersistDBSegmentInfo::kUnknownVTable, &cTSPersistDBSegmentInfo::OwnUnknownVTable},
    {"nGZCommandParser::cError", nGZCommandParser::cError::kVTable, &nGZCommandParser::cError::OwnVTable},
    {"nGZGraphic4::cError", nGZGraphic4::cError::kVTable, &nGZGraphic4::cError::OwnVTable},
    {"cTSCurveError", cTSCurveError::kVTable, &cTSCurveError::OwnVTable},
    {"cRZCriticalSection", cRZCriticalSection::kVTable, &cRZCriticalSection::OwnVTable},
    {"cRZLock", cRZLock::kVTable, &cRZLock::OwnVTable},
    {"cRZStd", cRZStd::kVTable, &cRZStd::OwnVTable},
    {"cTSAudioAmbienceGlobalPrimitiveBase", cTSAudioAmbienceGlobalPrimitiveBase::kVTable, &cTSAudioAmbienceGlobalPrimitiveBase::OwnVTable},
    {"cRZUnknown", cRZUnknown::kVTable, &cRZUnknown::OwnVTable},
    {"cGZWin", cGZWin::kVTable, &cGZWin::OwnVTable},
    {"cGZSndEventStd", cGZSndEventStd::kVTable, &cGZSndEventStd::OwnVTable},
    {"cGZSndEventStd (cIGZSndEventStd)", cGZSndEventStd::kEventVTable, &cGZSndEventStd::OwnEventVTable},
    {"cGZFadeTmpWin", cGZFadeTmpWin::kVTable, &cGZFadeTmpWin::OwnVTable},
    {"cGZWinBtn", cGZWinBtn::kVTable, &cGZWinBtn::OwnVTable},
    {"cGZWinBtn (cGZWin)", cGZWinBtn::kWinVTable, &cGZWinBtn::OwnWinVTable},
    {"cGZWinText", cGZWinText::kVTable, &cGZWinText::OwnVTable},
    {"cGZWinText (cIGZWinText)", cGZWinText::kTextVTable, &cGZWinText::OwnTextVTable},
    {"cGZWinTextEdit", cGZWinTextEdit::kVTable, &cGZWinTextEdit::OwnVTable},
    {"cGZWinTextEdit (cIGZWinTextEdit)", cGZWinTextEdit::kTextEditVTable, &cGZWinTextEdit::OwnTextEditVTable},
    {"cGZWinDlg", cGZWinDlg::kVTable, &cGZWinDlg::OwnVTable},
    {"cGZWinDlg (cIGZWinDlg)", cGZWinDlg::kDlgVTable, &cGZWinDlg::OwnDlgVTable},
    {"cGZWinFlatRect", cGZWinFlatRect::kVTable, &cGZWinFlatRect::OwnVTable},
    {"cGZWinFlatRect (cIGZWinFlatRect)", cGZWinFlatRect::kFlatRectVTable, &cGZWinFlatRect::OwnFlatRectVTable},
    {"cGZWinGen", cGZWinGen::kVTable, &cGZWinGen::OwnVTable},
    {"cGZWinGen (cIGZWinGen)", cGZWinGen::kGenVTable, &cGZWinGen::OwnGenVTable},
    {"cGZWinGenTitleBar", cGZWinGenTitleBar::kVTable, &cGZWinGenTitleBar::OwnVTable},
    {"cGZWinGenTitleBar (cIGZWinFlatRect)", cGZWinGenTitleBar::kFlatRectVTable, &cGZWinGenTitleBar::OwnFlatRectVTable},
    {"cGZWinGenTitleBar (cIGZWinGenTitleBar)", cGZWinGenTitleBar::kTitleBarVTable, &cGZWinGenTitleBar::OwnTitleBarVTable},
    {"cGZWinMsgBox", cGZWinMsgBox::kVTable, &cGZWinMsgBox::OwnVTable},
    {"cGZWinMsgBox (cIGZWinDlg)", cGZWinMsgBox::kDlgVTable, &cGZWinMsgBox::OwnDlgVTable},
    {"cGZWinMsgBox (cIGZWinMsgBox)", cGZWinMsgBox::kMsgBoxVTable, &cGZWinMsgBox::OwnMsgBoxVTable},
    {"cGZWinToolTip", cGZWinToolTip::kVTable, &cGZWinToolTip::OwnVTable},
    {"cGZWinToolTip (cIGZWinToolTip)", cGZWinToolTip::kToolTipVTable, &cGZWinToolTip::OwnToolTipVTable},
    {"cGZWinToolTipMgr", cGZWinToolTipMgr::kVTable, &cGZWinToolTipMgr::OwnVTable},
    {"cGZWinBMP", cGZWinBMP::kVTable, &cGZWinBMP::OwnVTable},
    {"cGZWinBMP (cIGZWinBitmap)", cGZWinBMP::kFaceVTable, &cGZWinBMP::OwnFaceVTable},
    {"cGZWinFolderRow (cIGZWinFolderRow)", cGZWinFolderRow::kFaceVTable, &cGZWinFolderRow::OwnFaceVTable},
    {"cGZWinFolderRow", cGZWinFolderRow::kVTable, &cGZWinFolderRow::OwnVTable},
    {"cGZWinFolders (cIGZWinFolders)", cGZWinFolders::kFaceVTable, &cGZWinFolders::OwnFaceVTable},
    {"cGZWinFolders", cGZWinFolders::kVTable, &cGZWinFolders::OwnVTable},
    {"cGZWinTreeView (cIGZWinTreeView)", cGZWinTreeView::kFaceVTable, &cGZWinTreeView::OwnFaceVTable},
    {"cGZWinTreeView", cGZWinTreeView::kVTable, &cGZWinTreeView::OwnVTable},
    {"cGZWinTreeViewDrag", cGZWinTreeViewDrag::kVTable, &cGZWinTreeViewDrag::OwnVTable},
    {"cGZWinLineInput", cGZWinLineInput::kVTable, &cGZWinLineInput::OwnVTable},
    {"cGZWinLineInput (cIGZWinLineInput)", cGZWinLineInput::kLineInputVTable, &cGZWinLineInput::OwnLineInputVTable},
    {"cGZWinCombo", cGZWinCombo::kVTable, &cGZWinCombo::OwnVTable},
    {"cGZWinCombo (cIGZWinCombo)", cGZWinCombo::kComboVTable, &cGZWinCombo::OwnComboVTable},
    {"cGZWinListBox", cGZWinListBox::kVTable, &cGZWinListBox::OwnVTable},
    {"cGZWinListBox (cIGZWinListBox)", cGZWinListBox::kListBoxVTable, &cGZWinListBox::OwnListBoxVTable},
    {"cGZWinOptGrp", cGZWinOptGrp::kVTable, &cGZWinOptGrp::OwnVTable},
    {"cGZWinOptGrp (cIGZWinOptGrp)", cGZWinOptGrp::kOptGrpVTable, &cGZWinOptGrp::OwnOptGrpVTable},
    {"cGZWinPieMenu", cGZWinPieMenu::kVTable, &cGZWinPieMenu::OwnVTable},
    {"cGZWinPieMenu (cIGZWinPieMenu)", cGZWinPieMenu::kPieMenuVTable, &cGZWinPieMenu::OwnPieMenuVTable},
    {"cGZWinScrollbar", cGZWinScrollbar::kVTable, &cGZWinScrollbar::OwnVTable},
    {"cGZWinScrollbar (cIGZWinSlider)", cGZWinScrollbar::kSliderVTable, &cGZWinScrollbar::OwnSliderVTable},
    {"cGZWinScrollbar (cIGZWinScrollbar)", cGZWinScrollbar::kScrollbarVTable, &cGZWinScrollbar::OwnScrollbarVTable},
    {"cGZWinScrollbar2", cGZWinScrollbar2::kVTable, &cGZWinScrollbar2::OwnVTable},
    {"cGZWinScrollbar2 (cIGZWinScrollbar2)", cGZWinScrollbar2::kBarVTable, &cGZWinScrollbar2::OwnBarVTable},
    {"cGZWinSlider", cGZWinSlider::kVTable, &cGZWinSlider::OwnVTable},
    {"cGZWinSlider (cIGZWinSlider)", cGZWinSlider::kSliderVTable, &cGZWinSlider::OwnSliderVTable},
    {"cGZWinSpinner", cGZWinSpinner::kVTable, &cGZWinSpinner::OwnVTable},
    {"cGZWinSpinner (cIGZWinSpinner)", cGZWinSpinner::kSpinnerVTable, &cGZWinSpinner::OwnSpinnerVTable},
    {"cRZRefCount", cRZRefCount::kVTable, &cRZRefCount::OwnVTable},
    {"cMacroDefinition", nGZCommandParser::cMacroDefinition::kVTable, &nGZCommandParser::cMacroDefinition::OwnVTable},
    {"cRZUnknownMT", cRZUnknownMT::kVTable, &cRZUnknownMT::OwnVTable},
    {"cRZRefCountMT", cRZRefCountMT::kVTable, &cRZRefCountMT::OwnVTable},
    {"nGZEvent::cIEventHeader", nGZEvent::cIEventHeader::kOriginalVTable, &nGZEvent::cIEventHeader::OwnVTable},
    {"nGZEvent::cFloatEvent", nGZEvent::cFloatEvent::kGameVTable, &nGZEvent::cFloatEvent::OwnVTable},
    {"nGZEvent::cVector2fEvent", nGZEvent::cVector2fEvent::kGameVTable, &nGZEvent::cVector2fEvent::OwnVTable},
    {"nGZEvent::cVector3fEvent", nGZEvent::cVector3fEvent::kGameVTable, &nGZEvent::cVector3fEvent::OwnVTable},
    {"rzface::cNullEvent", 0xd9ca78, &nGZEvent::OwnNullEventVTable},
    {"rzface::cScalarEvent<unsigned long>", 0xd9cb2c, &nGZEvent::OwnScalarEventVTable},
    {"nGZEvent::cVectorEvent", nGZEvent::cVectorEvent::kGameVTable, &nGZEvent::cVectorEvent::OwnVTable},
    {"nGZEvent::cVector4fEvent", nGZEvent::cVector4fEvent::kGameVTable, &nGZEvent::cVector4fEvent::OwnVTable},
    {"nGZGraphic4::cCanvasEvent", nGZGraphic4::cCanvasEvent::kGameVTable, &nGZGraphic4::cCanvasEvent::OwnVTable},
    {"nGZGraphic4::cCanvasSizeMoveEvent", nGZGraphic4::cCanvasSizeMoveEvent::kGameVTable, &nGZGraphic4::cCanvasSizeMoveEvent::OwnVTable},
    {"nGZGraphic4::cMouseEvent", nGZGraphic4::cMouseEvent::kGameVTable, &nGZGraphic4::cMouseEvent::OwnVTable},
    {"nGZGraphic4::cKeyEvent", nGZGraphic4::cKeyEvent::kGameVTable, &nGZGraphic4::cKeyEvent::OwnVTable},
    {"cIGZAny", cIGZAny::kGameVTable, &cIGZAny::OwnVTable},
    {"gz::AnyUint32", gz::AnyUint32::kGameVTable, &gz::AnyUint32::OwnVTable},
    {"gz::AnyBoolean", gz::AnyBoolean::kGameVTable, &gz::AnyBoolean::OwnVTable},
    {"gz::AnySint32", gz::AnySint32::kGameVTable, &gz::AnySint32::OwnVTable},
    {"gz::AnyFloat32", gz::AnyFloat32::kGameVTable, &gz::AnyFloat32::OwnVTable},
    {"gz::AnyString", gz::AnyString::kGameVTable, &gz::AnyString::OwnVTable},
    {"gz::AnyAny", gz::AnyAny::kGameVTable, &gz::AnyAny::OwnVTable},
    {"gz::AnyStringSet", gz::AnyStringSet::kGameVTable, &gz::AnyStringSet::OwnVTable},
    {"nGZEvent::cConnectionChangedEvent", nGZEvent::cConnectionChangedEvent::kVTable, &nGZEvent::cConnectionChangedEvent::OwnVTable},
    {"cRZFastCompression3", cRZFastCompression3::kVTable, &cRZFastCompression3::OwnVTable},
    {"nGZEvent::cAttributeIDIterator", nGZEvent::cAttributeIDIterator::kVTable, &nGZEvent::cAttributeIDIterator::OwnVTable},
    {"cRZFile", cRZFile::kVTable, &cRZFile::OwnVTable},
    {"cRZTextFile", cRZTextFile::kVTable, &cRZTextFile::OwnVTable},
    {"nGZGraphic4::cPixelFormat", nGZGraphic4::cPixelFormat::kVTable, &nGZGraphic4::cPixelFormat::OwnVTable},
    {"nGZGraphic4::cPixelFormatABGRFloat", nGZGraphic4::cPixelFormatABGRFloat::kVTable, &nGZGraphic4::cPixelFormatABGRFloat::OwnVTable},
    {"nGZGraphic4::cPixelFormatARGB", nGZGraphic4::cPixelFormatARGB::kVTable, &nGZGraphic4::cPixelFormatARGB::OwnVTable},
    {"nGZGraphic4::cPixelFormatAlphaLuminance", nGZGraphic4::cPixelFormatAlphaLuminance::kVTable, &nGZGraphic4::cPixelFormatAlphaLuminance::OwnVTable},
    {"nGZGraphic4::cPixelFormatDXT", nGZGraphic4::cPixelFormatDXT::kVTable, &nGZGraphic4::cPixelFormatDXT::OwnVTable},
    {"nGZGraphic4::cPixelFormatDepthStencil", nGZGraphic4::cPixelFormatDepthStencil::kVTable, &nGZGraphic4::cPixelFormatDepthStencil::OwnVTable},
    {"nGZGraphic4::cPixelFormatUnknown", nGZGraphic4::cPixelFormatUnknown::kVTable, &nGZGraphic4::cPixelFormatUnknown::OwnVTable},
    {"nGZGraphic4::cPixelFormatYUV", nGZGraphic4::cPixelFormatYUV::kVTable, &nGZGraphic4::cPixelFormatYUV::OwnVTable},
    {"nGZGraphic4::cPixelFormatsManagerDX", nGZGraphic4::cPixelFormatsManagerDX::kVTable, &nGZGraphic4::cPixelFormatsManagerDX::OwnVTable},
    {"cRZSlabAllocator<14,16>", kRZSlabAllocatorLargeBaseVTable, &cRZSlabAllocatorAdapters::LargeBaseVTable},
    {"cRZSlabAllocatorLarge", kRZSlabAllocatorLargeVTable, &cRZSlabAllocatorAdapters::LargeVTable},
    {"cRZSlabAllocator<9,14>", kRZSlabAllocatorSmallBaseVTable, &cRZSlabAllocatorAdapters::SmallBaseVTable},
    {"cRZSlabAllocatorSmall", kRZSlabAllocatorSmallVTable, &cRZSlabAllocatorAdapters::SmallVTable},
    {"cRZOStream", cRZOStream::kVTable, &cRZOStream::OwnVTable},
    {"gzexpr::cExpressionFunction", 0xe7d7c4, [] { return static_cast<const void *>(&ts2_gzexpr_cExpressionFunction_vftable); }},
    {"gzexpr::cExpressionFunction (cIExpressionFunction)", 0xe7d7d0, [] { return static_cast<const void *>(&ts2_gzexpr_cExpressionFunction_face_vftable); }},
    {"nGZCommandParser::cVarExistsFunction", 0xe7ef1c, &FunctionVTable<nGZCommandParser::cVarExistsFunction, 0>},
    {"nGZCommandParser::cVarExistsFunction (cIExpressionFunction)", 0xe7ef28, &FunctionVTable<nGZCommandParser::cVarExistsFunction, 4>},
    {"nGZCommandParser::cDefinitionExistsFunction", 0xe7ef90, &FunctionVTable<nGZCommandParser::cDefinitionExistsFunction, 0>},
    {"nGZCommandParser::cDefinitionExistsFunction (cIExpressionFunction)", 0xe7ef9c, &FunctionVTable<nGZCommandParser::cDefinitionExistsFunction, 4>},
    {"nGZCommandParser::cCommandExistsFunction", 0xe7f000, &FunctionVTable<nGZCommandParser::cCommandExistsFunction, 0>},
    {"nGZCommandParser::cCommandExistsFunction (cIExpressionFunction)", 0xe7f00c, &FunctionVTable<nGZCommandParser::cCommandExistsFunction, 4>},
    {"nGZCommandParser::cMinVersionFunction", 0xe7f068, &FunctionVTable<nGZCommandParser::cMinVersionFunction, 0>},
    {"nGZCommandParser::cMinVersionFunction (cIExpressionFunction)", 0xe7f074, &FunctionVTable<nGZCommandParser::cMinVersionFunction, 4>},
    {"nGZCommandParser::cMaxVersionFunction", 0xe7f0dc, &FunctionVTable<nGZCommandParser::cMaxVersionFunction, 0>},
    {"nGZCommandParser::cMaxVersionFunction (cIExpressionFunction)", 0xe7f0e8, &FunctionVTable<nGZCommandParser::cMaxVersionFunction, 4>},
    {"nGZCommandParser::cMatchFunction", 0xe7f150, &FunctionVTable<nGZCommandParser::cMatchFunction, 0>},
    {"nGZCommandParser::cMatchFunction (cIExpressionFunction)", 0xe7f15c, &FunctionVTable<nGZCommandParser::cMatchFunction, 4>},
    {"nGZCommandParser::cBoolPropFunction", 0xe83e6c, &FunctionVTable<nGZCommandParser::cBoolPropFunction, 0>},
    {"nGZCommandParser::cBoolPropFunction (cIExpressionFunction)", 0xe83e78, &FunctionVTable<nGZCommandParser::cBoolPropFunction, 4>},
    {"nGZCommandParser::cIntPropFunction", 0xe83f0c, &FunctionVTable<nGZCommandParser::cIntPropFunction, 0>},
    {"nGZCommandParser::cIntPropFunction (cIExpressionFunction)", 0xe83f18, &FunctionVTable<nGZCommandParser::cIntPropFunction, 4>},
    {"nGZCommandParser::cUintPropFunction", 0xe83f54, &FunctionVTable<nGZCommandParser::cUintPropFunction, 0>},
    {"nGZCommandParser::cUintPropFunction (cIExpressionFunction)", 0xe83f60, &FunctionVTable<nGZCommandParser::cUintPropFunction, 4>},
    {"nGZCommandParser::cSintPropFunction", 0xe83f80, &FunctionVTable<nGZCommandParser::cSintPropFunction, 0>},
    {"nGZCommandParser::cSintPropFunction (cIExpressionFunction)", 0xe83f8c, &FunctionVTable<nGZCommandParser::cSintPropFunction, 4>},
    {"nGZCommandParser::cFloatPropFunction", 0xe83fac, &FunctionVTable<nGZCommandParser::cFloatPropFunction, 0>},
    {"nGZCommandParser::cFloatPropFunction (cIExpressionFunction)", 0xe83fb8, &FunctionVTable<nGZCommandParser::cFloatPropFunction, 4>},
    {"nGZCommandParser::cPropExistsFunction", 0xe83ff4, &FunctionVTable<nGZCommandParser::cPropExistsFunction, 0>},
    {"nGZCommandParser::cPropExistsFunction (cIExpressionFunction)", 0xe84000, &FunctionVTable<nGZCommandParser::cPropExistsFunction, 4>},
    {"nGZCommandParser::cBoolPropCommand", 0xe83ce4, [] { return CommandVTable<nGZCommandParser::cBoolPropCommand>(); }},
    {"nGZCommandParser::cIntPropCommand", 0xe83de0, [] { return CommandVTable<nGZCommandParser::cIntPropCommand>(); }},
    {"nGZCommandParser::cUintPropCommand", 0xe83d8c, [] { return CommandVTable<nGZCommandParser::cUintPropCommand>(); }},
    {"nGZCommandParser::cSintPropCommand", 0xe83d38, [] { return CommandVTable<nGZCommandParser::cSintPropCommand>(); }},
    {"nGZCommandParser::cFloatPropCommand", 0xe83e14, [] { return CommandVTable<nGZCommandParser::cFloatPropCommand>(); }},
    {"nGZCommandParser::cStringPropCommand", 0xe83c8c, [] { return CommandVTable<nGZCommandParser::cStringPropCommand>(); }},
    {"nGZCommandParser::cListPropsCommand", 0xe83bcc, [] { return CommandVTable<nGZCommandParser::cListPropsCommand>(); }},
    {"nGZCommandParser::cListPropNamesCommand", 0xe83b6c, [] { return CommandVTable<nGZCommandParser::cListPropNamesCommand>(); }},
    {"gzcmd::cCommand", 0xe7d72c, [] { return static_cast<const void *>(&ts2_gzcmd_cCommand_vftable); }},
    {"gzcmd::cBlockCommand", 0xe7d758, [] { return static_cast<const void *>(&ts2_gzcmd_cBlockCommand_vftable); }},
    {"gzcmd::cMetaCommand", 0xe7d790, [] { return static_cast<const void *>(&ts2_gzcmd_cMetaCommand_vftable); }},
    {"nRZSTD::cNotificationHelp1", nRZSTD::cNotificationHelp1::kVTable, [] { return CommandVTable<nRZSTD::cNotificationHelp1>(); }},
    {"nGZCommandParser::cIncludeCommand", 0xe7dc6c, [] { return CommandVTable<nGZCommandParser::cIncludeCommand>(); }},
    {"nGZCommandParser::cSincludeCommand", 0xe7dcbc, [] { return CommandVTable<nGZCommandParser::cSincludeCommand>(); }},
    {"nGZCommandParser::cWildIncludeCommand", 0xe7dd38, [] { return CommandVTable<nGZCommandParser::cWildIncludeCommand>(); }},
    {"nGZCommandParser::cEndCommand", 0xe7dde8, [] { return CommandVTable<nGZCommandParser::cEndCommand>(); }},
    {"nGZCommandParser::cIgnoreErrorsCommand", 0xe7de38, [] { return CommandVTable<nGZCommandParser::cIgnoreErrorsCommand>(); }},
    {"nGZCommandParser::cListCommandsCommand", 0xe7dea0, [] { return CommandVTable<nGZCommandParser::cListCommandsCommand>(); }},
    {"nGZCommandParser::cEvalCommand", 0xe7df1c, [] { return CommandVTable<nGZCommandParser::cEvalCommand>(); }},
    {"nGZCommandParser::cAssertCommand", 0xe7df78, [] { return CommandVTable<nGZCommandParser::cAssertCommand>(); }},
    {"nGZCommandParser::cSetCommand", 0xe7e004, [] { return CommandVTable<nGZCommandParser::cSetCommand>(); }},
    {"nGZCommandParser::cSetECommand", 0xe7e054, [] { return CommandVTable<nGZCommandParser::cSetECommand>(); }},
    {"nGZCommandParser::cSetBCommand", 0xe7e0e0, [] { return CommandVTable<nGZCommandParser::cSetBCommand>(); }},
    {"nGZCommandParser::cSetICommand", 0xe7e13c, [] { return CommandVTable<nGZCommandParser::cSetICommand>(); }},
    {"nGZCommandParser::cSetFCommand", 0xe7e1b0, [] { return CommandVTable<nGZCommandParser::cSetFCommand>(); }},
    {"nGZCommandParser::cSetCCommand", 0xe7e230, [] { return CommandVTable<nGZCommandParser::cSetCCommand>(); }},
    {"nGZCommandParser::cSetV2Command", 0xe7e294, [] { return CommandVTable<nGZCommandParser::cSetV2Command>(); }},
    {"nGZCommandParser::cSetV3Command", 0xe7e304, [] { return CommandVTable<nGZCommandParser::cSetV3Command>(); }},
    {"nGZCommandParser::cSetV4Command", 0xe7e378, [] { return CommandVTable<nGZCommandParser::cSetV4Command>(); }},
    {"nGZCommandParser::cNamespaceCommand", 0xe7e3e0, [] { return CommandVTable<nGZCommandParser::cNamespaceCommand>(); }},
    {"nGZCommandParser::cPurgeCommand", 0xe7e444, [] { return CommandVTable<nGZCommandParser::cPurgeCommand>(); }},
    {"nGZCommandParser::cIfCommand", 0xe7e4d0, [] { return CommandVTable<nGZCommandParser::cIfCommand>(); }},
    {"nGZCommandParser::cElseIfCommand", 0xe7e540, [] { return CommandVTable<nGZCommandParser::cElseIfCommand>(); }},
    {"nGZCommandParser::cElseCommand", 0xe7e5d4, [] { return CommandVTable<nGZCommandParser::cElseCommand>(); }},
    {"nGZCommandParser::cEndIfCommand", 0xe7e658, [] { return CommandVTable<nGZCommandParser::cEndIfCommand>(); }},
    {"nGZCommandParser::cDefineCommand", 0xe7e6c8, [] { return CommandVTable<nGZCommandParser::cDefineCommand>(); }},
    {"nGZCommandParser::cEndDefCommand", 0xe7e748, [] { return CommandVTable<nGZCommandParser::cEndDefCommand>(); }},
    {"nGZCommandParser::cUndefineCommand", 0xe7e7bc, [] { return CommandVTable<nGZCommandParser::cUndefineCommand>(); }},
    {"nGZCommandParser::cCreateCommand", 0xe7e850, [] { return CommandVTable<nGZCommandParser::cCreateCommand>(); }},
    {"nGZCommandParser::cArrayCreateCommand", 0xe7e980, [] { return CommandVTable<nGZCommandParser::cArrayCreateCommand>(); }},
    {"nGZCommandParser::cDumpParserStateCommand", 0xe7ea90, [] { return CommandVTable<nGZCommandParser::cDumpParserStateCommand>(); }},
    {"nGZCommandParser::cDebugParserCommand", 0xe7eb20, [] { return CommandVTable<nGZCommandParser::cDebugParserCommand>(); }},
    {"nGZCommandParser::cShowArgumentsCommand", 0xe7eba8, [] { return CommandVTable<nGZCommandParser::cShowArgumentsCommand>(); }},
    {"nGZCommandParser::cDebuggerBreakCommand", 0xe7ec18, [] { return CommandVTable<nGZCommandParser::cDebuggerBreakCommand>(); }},
    {"nGZCommandParser::cVersionCommand", 0xe7ec70, [] { return CommandVTable<nGZCommandParser::cVersionCommand>(); }},
    {"nGZCommandParser::cTraceCommand", 0xe7ea04, [] { return CommandVTable<nGZCommandParser::cTraceCommand>(); }},
    {"nGZCommandParser::cLogCommand", 0xe7ea4c, [] { return CommandVTable<nGZCommandParser::cLogCommand>(); }},
    {"nGZCommandParser::cAliasCommand", 0xe7ed78, [] { return CommandVTable<nGZCommandParser::cAliasCommand>(); }},
    {"nTSCameraParser::cDefCameraCommand", nTSCameraParser::cDefCameraCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cDefCameraCommand>(); }},
    {"nTSCameraParser::cTypeCommand", nTSCameraParser::cTypeCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cTypeCommand>(); }},
    {"nTSCameraParser::cZoomCommand", nTSCameraParser::cZoomCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cZoomCommand>(); }},
    {"nTSCameraParser::cFOVCommand", nTSCameraParser::cFOVCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cFOVCommand>(); }},
    {"nTSCameraParser::cClipCommand", nTSCameraParser::cClipCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cClipCommand>(); }},
    {"nTSCameraParser::cPitchCommand", nTSCameraParser::cPitchCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cPitchCommand>(); }},
    {"nTSCameraParser::cOrientationCommand", nTSCameraParser::cOrientationCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cOrientationCommand>(); }},
    {"nTSCameraParser::cSmoothingCommand", nTSCameraParser::cSmoothingCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cSmoothingCommand>(); }},
    {"nTSCameraParser::cSlopeCommand", nTSCameraParser::cSlopeCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cSlopeCommand>(); }},
    {"nTSCameraParser::cWheelCommand", nTSCameraParser::cWheelCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cWheelCommand>(); }},
    {"nTSCameraParser::cConstrainCommand", nTSCameraParser::cConstrainCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cConstrainCommand>(); }},
    {"nTSCameraParser::cSetParamCommand", nTSCameraParser::cSetParamCommand::kVTable, [] { return CommandVTable<nTSCameraParser::cSetParamCommand>(); }},
    {"nGZCommandParser::cAliasStubCommand", 0xe7ed4c, [] { return CommandVTable<nGZCommandParser::cAliasStubCommand>("", "", "", ""); }},
    {"cOStreamStringBehaviourAdaptor", 0xe6c5e4, [] { return static_cast<const void *>(&ts2_cOStreamStringBehaviourAdaptor_vftable); }},
    {"cIStreamStringBehaviourAdaptor", 0xe6c648, [] { return static_cast<const void *>(&ts2_cIStreamStringBehaviourAdaptor_vftable); }},
    {"cRZIStream", cRZIStream::kVTable, &cRZIStream::OwnVTable},
    {"cRZIFStream", cRZIFStream::kVTable, &cRZIFStream::OwnVTable},
    {"cRZNullIStream", cRZNullIStream::kVTable, &cRZNullIStream::OwnVTable},
    {"cRZNullOStream", cRZNullOStream::kVTable, &cRZNullOStream::OwnVTable},
    {"cRZSerializableStream", cRZSerializableStream::kVTable, &cRZSerializableStream::OwnVTable},
    {"cRZSerializableStream (cRZIStream face)", cRZSerializableStream::kVTableIStream, &cRZSerializableStream::OwnIStreamVTable},
    {"cRZSerializableStream (cIGZSerializableStream face)", cRZSerializableStream::kVTableSerializable, &cRZSerializableStream::OwnSerializableVTable},
    {"cTSPersistDBRecord", cTSPersistDBRecord::kVTable, &cTSPersistDBRecord::OwnVTable},
    {"cTSPersistDBRecord (cRZIStream face)", cTSPersistDBRecord::kVTableIStream, &cTSPersistDBRecord::OwnIStreamVTable},
    {"cTSPersistDBRecord (cIGZSerializableStream face)", cTSPersistDBRecord::kVTableSerializable, &cTSPersistDBRecord::OwnSerializableVTable},
    {"cTSPersistDBRecord (cITSPersistDBRecord face)", cTSPersistDBRecord::kVTableRecord, &cTSPersistDBRecord::OwnRecordVTable},
    {"cTSPersistDBRecord (cIGZPersistDBRecord face)", cTSPersistDBRecord::kVTableGZRecord, &cTSPersistDBRecord::OwnGZRecordVTable},
    {"cGZPersistDBRecord", cGZPersistDBRecord::kVTable, &cGZPersistDBRecord::OwnVTable},
    {"cGZPersistDBSegment", cGZPersistDBSegment::kVTable, &cGZPersistDBSegment::OwnVTable},
    {"cGZDBSegmentDirectoryFiles", cGZDBSegmentDirectoryFiles::kVTable, &cGZDBSegmentDirectoryFiles::OwnVTable},
    {"cGZDBSegmentDirectoryFiles (cGZPersistDBSegment face)", cGZDBSegmentDirectoryFiles::kSubVTable, &cGZDBSegmentDirectoryFiles::OwnSegmentVTable},
    {"cGZRESIDtoExtensionMap", 0xe5ed38, [] { return static_cast<const void *>(&ts2_cGZRESIDtoExtensionMap_vftable); }},
    {"cGZDBSegmentPackedFile", cGZDBSegmentPackedFile::kVTable, &cGZDBSegmentPackedFile::OwnVTable},
    {"cGZDBSegmentPackedFile (cGZPersistDBSegment face)", cGZDBSegmentPackedFile::kSubVTable, &cGZDBSegmentPackedFile::OwnSegmentVTable},
    {"cGZPersistDBSerialRecord", cGZPersistDBSerialRecord::kVTable, &cGZPersistDBSerialRecord::OwnVTable},
    {"cGZPersistDBSerialRecord (+4 cGZPersistDBRecord face)", cGZPersistDBSerialRecord::kRecordVTable, &cGZPersistDBSerialRecord::OwnRecordVTable},
    {"cGZPersistDBSerialRecord (+0x20 cRZOStream face)", cGZPersistDBSerialRecord::kOStreamVTable, &cGZPersistDBSerialRecord::OwnOStreamVTable},
    {"cGZPersistDBSerialRecord (+0x30 cRZIStream face)", cGZPersistDBSerialRecord::kIStreamVTable, &cGZPersistDBSerialRecord::OwnIStreamVTable},
    {"cGZDBSDFRecord", cGZDBSDFRecord::kVTable, &cGZDBSDFRecord::OwnVTable},
    {"cGZDBSDFRecord (+4 cGZPersistDBSerialRecord face)", cGZDBSDFRecord::kSerialVTable, &cGZDBSDFRecord::OwnSerialVTable},
    {"cGZDBSDFRecord (+8 cGZPersistDBRecord face)", cGZDBSDFRecord::kRecordVTable, &cGZDBSDFRecord::OwnRecordVTable},
    {"cGZDBSDFRecord (+0x24 cRZOStream face)", cGZDBSDFRecord::kOStreamVTable, &cGZDBSDFRecord::OwnOStreamVTable},
    {"cGZDBSDFRecord (+0x34 cRZIStream face)", cGZDBSDFRecord::kIStreamVTable, &cGZDBSDFRecord::OwnIStreamVTable},
    {"cGZDBReadRecordPackedFile", cGZDBReadRecordPackedFile::kVTable, &cGZDBReadRecordPackedFile::OwnVTable},
    {"cGZDBReadRecordPackedFile (+4 cGZPersistDBRecord face)", cGZDBReadRecordPackedFile::kRecordVTable, &cGZDBReadRecordPackedFile::OwnRecordVTable},
    {"cGZDBReadRecordPackedFile (+0x20 cRZOStream face)", cGZDBReadRecordPackedFile::kOStreamVTable, &cGZDBReadRecordPackedFile::OwnOStreamVTable},
    {"cGZDBReadRecordPackedFile (+0x30 cRZIStream face)", cGZDBReadRecordPackedFile::kIStreamVTable, &cGZDBReadRecordPackedFile::OwnIStreamVTable},
    {"cGZDBReadRecordRAM", cGZDBReadRecordRAM::kVTable, &cGZDBReadRecordRAM::OwnVTable},
    {"cGZDBReadRecordRAM (+4 cGZPersistDBRecord face)", cGZDBReadRecordRAM::kRecordVTable, &cGZDBReadRecordRAM::OwnRecordVTable},
    {"cGZDBReadRecordRAM (+0x20 cRZOStream face)", cGZDBReadRecordRAM::kOStreamVTable, &cGZDBReadRecordRAM::OwnOStreamVTable},
    {"cGZDBReadRecordRAM (+0x30 cRZIStream face)", cGZDBReadRecordRAM::kIStreamVTable, &cGZDBReadRecordRAM::OwnIStreamVTable},
    {"cGZDBWriteRecordPackedFile", cGZDBWriteRecordPackedFile::kVTable, &cGZDBWriteRecordPackedFile::OwnVTable},
    {"cGZDBWriteRecordPackedFile (+4 cGZPersistDBRecord face)", cGZDBWriteRecordPackedFile::kRecordVTable, &cGZDBWriteRecordPackedFile::OwnRecordVTable},
    {"cGZDBWriteRecordPackedFile (+0x20 cRZOStream face)", cGZDBWriteRecordPackedFile::kOStreamVTable, &cGZDBWriteRecordPackedFile::OwnOStreamVTable},
    {"cGZDBWriteRecordPackedFile (+0x30 cRZIStream face)", cGZDBWriteRecordPackedFile::kIStreamVTable, &cGZDBWriteRecordPackedFile::OwnIStreamVTable},
    {"cGZDBSerialRecordAsIGZFile", cGZDBSerialRecordAsIGZFile::kVTable, &cGZDBSerialRecordAsIGZFile::OwnVTable},
    {"cGZDBSerialRecordAsIGZFile (+4 cIGZFile face)", cGZDBSerialRecordAsIGZFile::kFileVTable, &cGZDBSerialRecordAsIGZFile::OwnFileVTable},
    {"cPreloadedRecord", cPreloadedRecord::kVTable, &cPreloadedRecord::OwnVTable},
    {"cPreloadedRecord (+4 cGZPersistDBRecord face)", cPreloadedRecord::kRecordVTable, &cPreloadedRecord::OwnRecordVTable},
    {"cPreloadedRecord (+0x20 cRZOStream face)", cPreloadedRecord::kOStreamVTable, &cPreloadedRecord::OwnOStreamVTable},
    {"cPreloadedRecord (+0x30 cRZIStream face)", cPreloadedRecord::kIStreamVTable, &cPreloadedRecord::OwnIStreamVTable},
    {"cRAMShadowRecord", cRAMShadowRecord::kVTable, &cRAMShadowRecord::OwnVTable},
    {"cRAMShadowRecord (+4 cGZPersistDBRecord face)", cRAMShadowRecord::kRecordVTable, &cRAMShadowRecord::OwnRecordVTable},
    {"cRAMShadowRecord (+0x20 cRZOStream face)", cRAMShadowRecord::kOStreamVTable, &cRAMShadowRecord::OwnOStreamVTable},
    {"cRAMShadowRecord (+0x30 cRZIStream face)", cRAMShadowRecord::kIStreamVTable, &cRAMShadowRecord::OwnIStreamVTable},
    {"cRAMWriteRecord", cRAMWriteRecord::kVTable, &cRAMWriteRecord::OwnVTable},
    {"cRAMWriteRecord (+4 cGZPersistDBRecord face)", cRAMWriteRecord::kRecordVTable, &cRAMWriteRecord::OwnRecordVTable},
    {"cRAMWriteRecord (+0x20 cRZOStream face)", cRAMWriteRecord::kOStreamVTable, &cRAMWriteRecord::OwnOStreamVTable},
    {"cRAMWriteRecord (+0x30 cRZIStream face)", cRAMWriteRecord::kIStreamVTable, &cRAMWriteRecord::OwnIStreamVTable},
    {"cTSPersistResourceFactoryTreeTable", cTSPersistResourceFactoryTreeTable::kOriginalVTable,
     &cTSPersistResourceFactoryTreeTable::OwnVTable},
    {"cTSTreeTable", cTSTreeTable::kVTable, &cTSTreeTable::OwnVTable},
    {"cTSTreeTable (+4 cIGZPersistResource face)", cTSTreeTable::kResourceVTable, &cTSTreeTable::OwnResourceVTable},
    {"cRZTextOStream", cRZTextOStream::kVTable, &cRZTextOStream::OwnVTable},
    {"cRZTextODSStream", cRZTextODSStream::kVTable, &cRZTextODSStream::OwnVTable},
    {"nGZLog::cRZStdAdapter", nGZLog::cRZStdAdapter::kVTable, &nGZLog::cRZStdAdapter::OwnVTable},
    {"cRZOFStream", cRZOFStream::kVTable, &cRZOFStream::OwnVTable},
    {"cDebugStream", cDebugStream::kVTable, &cDebugStream::OwnVTable},
    {"cRZVariant", cRZVariant::kVTable, &cRZVariant::OwnVTable},
    {"cRZStringResource", cRZStringResource::kStringVTable, &cRZStringResource::OwnVTable},
    {"cRZStringResource (resource face)", cRZStringResource::kResourceVTable, &cRZStringResource::OwnResourceVTable},
    {"cGZClipboardManagerClipboardData", 0xe9ed84,
     [] { return static_cast<const void *>(&ts2_cGZClipboardManagerClipboardData_vftable); }},
    {"cRZMemoryHook", 0xe9e7ac, [] { return static_cast<const void *>(&ts2_cRZMemoryHook_vftable); }},
    {"cRZCallbackTimer", cRZCallbackTimer::kVTable, &cRZCallbackTimer::OwnVTable},
    {"cRZWinProc4", cRZWinProc4::kVTable, &cRZWinProc4::OwnVTable},
    {"cRZThreadSignal", cRZThreadSignal::kVTable, &cRZThreadSignal::OwnVTable},
    {"cRZMessage2Standard", cRZMessage2Standard::kVTable, &cRZMessage2Standard::OwnVTable},
    {"cRZIniFile", cRZIniFile::kVTable, &cRZIniFile::OwnVTable},
    {"cTSIniFile", cTSIniFile::kVTable, &cTSIniFile::OwnVTable},
    {"rz::cRZCOMDllDirector", rz::cRZCOMDllDirector::kVTable, &rz::cRZCOMDllDirector::OwnVTable},
    {"rz::cRZCOMDllDirector hooks", rz::cRZCOMDllDirector::kHooksVTable, &rz::cRZCOMDllDirector::OwnHooksVTable},
    {"rz::cGZCOMDirector", rz::cGZCOMDirector::kVTable, &rz::cGZCOMDirector::OwnVTable},
    {"rz::cGZCOMDirector hooks", rz::cGZCOMDirector::kHooksVTable, &rz::cGZCOMDirector::OwnHooksVTable},
    {"comdir::AudioDirector", comdir::AudioDirector::kVTable, &comdir::AudioDirector::OwnVTable},
    {"comdir::AudioDirector hooks", comdir::AudioDirector::kVTableAt4, &comdir::AudioDirector::OwnHooksVTable},
    {"comdir::AudioDirector message target", comdir::AudioDirector::kVTableAt64, &comdir::AudioDirector::OwnMessageTargetVTable},
    {"cBaseParser", nGZCommandParser::cBaseParser::kVTable, [] { return static_cast<const void *>(&ts2_cBaseParser_vftable); }},
    {"cBaseParser cIGZUnknown", nGZCommandParser::cBaseParser::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cBaseParser_unknown_vftable); }},
    {"cBaseParser cIBaseParser", nGZCommandParser::cBaseParser::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cBaseParser_parser_vftable); }},
    {"cBaseParser vbtable", nGZCommandParser::cBaseParser::kVbTable, [] { return static_cast<const void *>(&ts2_cBaseParser_vbtable); }},
    {"cBaseParser cIBaseParser vbtable", nGZCommandParser::cBaseParser::kParserFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cBaseParser_parser_vbtable); }},
    {"cConfigParserState", nTSSG::cConfigParserState::kVTable, [] { return static_cast<const void *>(&ts2_cConfigParserState_vftable); }},
    {"cConfigParserState cIGZUnknown", nTSSG::cConfigParserState::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cConfigParserState_unknown_vftable); }},
    {"cConfigParserState cIBaseParser", nTSSG::cConfigParserState::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cConfigParserState_parser_vftable); }},
    {"cConfigParserState vbtable", nTSSG::cConfigParserState::kVbTable,
     [] { return static_cast<const void *>(&ts2_cConfigParserState_vbtable); }},
    {"cConfigParserState cIBaseParser vbtable", nTSSG::cConfigParserState::kFace2VbTable,
     [] { return static_cast<const void *>(&ts2_cConfigParserState_parser_vbtable); }},
    {"cLODLevelsTable", nGZSceneGraph::cLODLevelsTable::kVTable, [] { return static_cast<const void *>(&ts2_cLODLevelsTable_vftable); }},
    {"cLODLevelsTable cIGZUnknown", nGZSceneGraph::cLODLevelsTable::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cLODLevelsTable_unknown_vftable); }},
    {"cLODLevelsTable cIBaseParser", nGZSceneGraph::cLODLevelsTable::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cLODLevelsTable_parser_vftable); }},
    {"cLODLevelsTable vbtable", nGZSceneGraph::cLODLevelsTable::kVbTable,
     [] { return static_cast<const void *>(&ts2_cLODLevelsTable_vbtable); }},
    {"cLODLevelsTable cIBaseParser vbtable", nGZSceneGraph::cLODLevelsTable::kParserFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cLODLevelsTable_parser_vbtable); }},
    {"cTSFamilyDataImportExportContext", cTSFamilyDataImportExportContext::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSFamilyDataImportExportContext_vftable); }},
    {"cTSFamilyDataImportExportContext cIGZSerializable", cTSFamilyDataImportExportContext::kOriginalSerialVTable,
     [] { return static_cast<const void *>(&ts2_cTSFamilyDataImportExportContext_serial_vftable); }},
    {"cTSNeighborhoodDataImportExportContext", cTSNeighborhoodDataImportExportContext::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSNeighborhoodDataImportExportContext_vftable); }},
    {"cTSNeighborhoodDataImportExportContext cITSNeighborhoodDataImportExportContext",
     cTSNeighborhoodDataImportExportContext::kOriginalHoodVTable,
     [] { return static_cast<const void *>(&ts2_cTSNeighborhoodDataImportExportContext_hood_vftable); }},
    {"cTSNeighborhoodDataImportExportContext cITSFamilyDataImportExportContext",
     cTSNeighborhoodDataImportExportContext::kOriginalFamilyVTable,
     [] { return static_cast<const void *>(&ts2_cTSNeighborhoodDataImportExportContext_family_vftable); }},
    {"cTSNeighborhoodDataImportExportContext cITSNeighborDataImportExportContext",
     cTSNeighborhoodDataImportExportContext::kOriginalNeighborVTable,
     [] { return static_cast<const void *>(&ts2_cTSNeighborhoodDataImportExportContext_neighbor_vftable); }},
    {"cTSNeighborhoodDataImportExportContext cIGZSerializable", cTSNeighborhoodDataImportExportContext::kOriginalSerialVTable,
     [] { return static_cast<const void *>(&ts2_cTSNeighborhoodDataImportExportContext_serial_vftable); }},
    {"nTSSG::cLotImposterManager", nTSSG::cLotImposterManager::kVTable,
     [] { return static_cast<const void *>(&ts2_cLotImposterManager_vftable); }},
    {"nTSSG::cLotImposterManager cIGZMessageTarget2", nTSSG::cLotImposterManager::kMessageVTable,
     [] { return static_cast<const void *>(&ts2_cLotImposterManager_message_vftable); }},
    {"nTSSG::cNHoodOccupantManager", nTSSG::cNHoodOccupantManager::kVTable,
     [] { return static_cast<const void *>(&ts2_cNHoodOccupantManager_vftable); }},
    {"nTSSG::cNHoodOccupantManager cINHoodOccupantManager", nTSSG::cNHoodOccupantManager::kSceneVTable,
     [] { return static_cast<const void *>(&ts2_cNHoodOccupantManager_scene_vftable); }},
    {"nTSSG::cNHoodOccupantManager cIGZMessageTarget2", nTSSG::cNHoodOccupantManager::kMessageVTable,
     [] { return static_cast<const void *>(&ts2_cNHoodOccupantManager_message_vftable); }},
    {"cLightRigAndCameraParserState", nTSSG::cLightRigAndCameraParserState::kVTable,
     [] { return static_cast<const void *>(&ts2_cLightRigAndCameraParserState_vftable); }},
    {"cLightRigAndCameraParserState cIGZUnknown", nTSSG::cLightRigAndCameraParserState::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cLightRigAndCameraParserState_unknown_vftable); }},
    {"cLightRigAndCameraParserState cIBaseParser", nTSSG::cLightRigAndCameraParserState::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cLightRigAndCameraParserState_parser_vftable); }},
    {"cLightRigAndCameraParserState vbtable", nTSSG::cLightRigAndCameraParserState::kVbTable,
     [] { return static_cast<const void *>(&ts2_cLightRigAndCameraParserState_vbtable); }},
    {"cLightRigAndCameraParserState cIBaseParser vbtable", nTSSG::cLightRigAndCameraParserState::kFace2VbTable,
     [] { return static_cast<const void *>(&ts2_cLightRigAndCameraParserState_parser_vbtable); }},
    {"cTSLightingParserState", cTSLightingParserState::kVTable, [] { return static_cast<const void *>(&ts2_cTSLightingParserState_vftable); }},
    {"cTSLightingParserState cIGZUnknown", cTSLightingParserState::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cTSLightingParserState_unknown_vftable); }},
    {"cTSLightingParserState cIBaseParser", cTSLightingParserState::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cTSLightingParserState_parser_vftable); }},
    {"cTSLightingParserState vbtable", cTSLightingParserState::kVbTable,
     [] { return static_cast<const void *>(&ts2_cTSLightingParserState_vbtable); }},
    {"cTSLightingParserState cIBaseParser vbtable", cTSLightingParserState::kParserFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cTSLightingParserState_parser_vbtable); }},
    {"nTSSG::cLightingParserState", nTSSG::cLightingParserState::kVTable,
     [] { return static_cast<const void *>(&ts2_cLightingParserState_vftable); }},
    {"nTSSG::cLightingParserState cIGZUnknown", nTSSG::cLightingParserState::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cLightingParserState_unknown_vftable); }},
    {"nTSSG::cLightingParserState cIBaseParser", nTSSG::cLightingParserState::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cLightingParserState_parser_vftable); }},
    {"nTSSG::cLightingParserState vbtable", nTSSG::cLightingParserState::kVbTable,
     [] { return static_cast<const void *>(&ts2_cLightingParserState_vbtable); }},
    {"nTSSG::cLightingParserState cIBaseParser vbtable", nTSSG::cLightingParserState::kParserFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cLightingParserState_parser_vbtable); }},
    {"nGZSceneGraph::cMaterialParser", nGZSceneGraph::cMaterialParser::kVTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_vftable); }},
    {"nGZSceneGraph::cMaterialParser cIGZUnknown", nGZSceneGraph::cMaterialParser::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_unknown_vftable); }},
    {"nGZSceneGraph::cMaterialParser cIBaseParser", nGZSceneGraph::cMaterialParser::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_parser_vftable); }},
    {"nGZSceneGraph::cMaterialParser cIMaterialParser", nGZSceneGraph::cMaterialParser::kMaterialVTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_material_vftable); }},
    {"nGZSceneGraph::cMaterialParser vbtable", nGZSceneGraph::cMaterialParser::kVbTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_vbtable); }},
    {"nGZSceneGraph::cMaterialParser cIBaseParser vbtable", nGZSceneGraph::cMaterialParser::kFace2VbTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_parser_vbtable); }},
    {"nGZSceneGraph::cMaterialParser cIMaterialParser vbtable", nGZSceneGraph::cMaterialParser::kMaterialFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cMaterialParser_material_vbtable); }},
    {"cTSEffectsParser", cTSEffectsParser::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_vftable); }},
    {"cTSEffectsParser cIGZUnknown", cTSEffectsParser::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_unknown_vftable); }},
    {"cTSEffectsParser cIBaseParser", cTSEffectsParser::kParserVTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_parser_vftable); }},
    {"cTSEffectsParser cITSEffectsParser", cTSEffectsParser::kEffectsVTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_effects_vftable); }},
    {"cTSEffectsParser vbtable", cTSEffectsParser::kVbTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_vbtable); }},
    {"cTSEffectsParser cIBaseParser vbtable", cTSEffectsParser::kFace2VbTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_parser_vbtable); }},
    {"cTSEffectsParser cITSEffectsParser vbtable", cTSEffectsParser::kEffectsFaceVbTable,
     [] { return static_cast<const void *>(&ts2_cTSEffectsParser_effects_vbtable); }},
    {"cGZExpatXmlParser", 0xda25a0,
     [] {
         static const void *const table = [] {
             cGZExpatXmlParser parser;
             const void *word;
             std::memcpy(&word, &parser, sizeof(word));
             return word;
         }();
         return table;
     }},
    // The device state commands (gz/RenderStates.h) and the three derived ones two owners keep.
    {"nGZGraphic4::cStateHeader", nGZGraphic4::cStateHeader::kVTable, &StateHeaderVTable},
    {"nGZGraphic4::cAlphaBlendState", nGZGraphic4::cAlphaBlendState::kVTable, [] { return CommandVTable<nGZGraphic4::cAlphaBlendState>(); }},
    {"nGZGraphic4::cAlphaTestFunction", nGZGraphic4::cAlphaTestFunction::kVTable, [] { return CommandVTable<nGZGraphic4::cAlphaTestFunction>(); }},
    {"nGZGraphic4::cAlphaTestState", nGZGraphic4::cAlphaTestState::kVTable, [] { return CommandVTable<nGZGraphic4::cAlphaTestState>(); }},
    {"nGZGraphic4::cClippingState", nGZGraphic4::cClippingState::kVTable, [] { return CommandVTable<nGZGraphic4::cClippingState>(); }},
    {"nGZGraphic4::cColorScalarState", nGZGraphic4::cColorScalarState::kVTable, [] { return CommandVTable<nGZGraphic4::cColorScalarState>(); }},
    {"nGZGraphic4::cColorWriteEnableState", nGZGraphic4::cColorWriteEnableState::kVTable, [] { return CommandVTable<nGZGraphic4::cColorWriteEnableState>(); }},
    {"nGZGraphic4::cCullModeState", nGZGraphic4::cCullModeState::kVTable, [] { return CommandVTable<nGZGraphic4::cCullModeState>(); }},
    {"nGZGraphic4::cDepthTestFunction", nGZGraphic4::cDepthTestFunction::kVTable, [] { return CommandVTable<nGZGraphic4::cDepthTestFunction>(); }},
    {"nGZGraphic4::cDepthTestState", nGZGraphic4::cDepthTestState::kVTable, [] { return CommandVTable<nGZGraphic4::cDepthTestState>(); }},
    {"nGZGraphic4::cFFLightingState", nGZGraphic4::cFFLightingState::kVTable, [] { return CommandVTable<nGZGraphic4::cFFLightingState>(); }},
    {"nGZGraphic4::cFillModeState", nGZGraphic4::cFillModeState::kVTable, [] { return CommandVTable<nGZGraphic4::cFillModeState>(); }},
    {"nGZGraphic4::cShadingState", nGZGraphic4::cShadingState::kVTable, [] { return CommandVTable<nGZGraphic4::cShadingState>(); }},
    {"nGZGraphic4::cSpecularAddState", nGZGraphic4::cSpecularAddState::kVTable, [] { return CommandVTable<nGZGraphic4::cSpecularAddState>(); }},
    {"nGZGraphic4::cStencilOperationState", nGZGraphic4::cStencilOperationState::kVTable, [] { return CommandVTable<nGZGraphic4::cStencilOperationState>(); }},
    {"nGZGraphic4::cTexCoordInterpolationState", nGZGraphic4::cTexCoordInterpolationState::kVTable, [] { return CommandVTable<nGZGraphic4::cTexCoordInterpolationState>(); }},
    {"nGZGraphic4::cDepthRangeState", nGZGraphic4::cDepthRangeState::kVTable, [] { return CommandVTable<nGZGraphic4::cDepthRangeState>(); }},
    {"nGZGraphic4::cFFPerVertexColorState", nGZGraphic4::cFFPerVertexColorState::kVTable, [] { return CommandVTable<nGZGraphic4::cFFPerVertexColorState>(); }},
    {"nGZGraphic4::cFFTextureCoordsSourceState", nGZGraphic4::cFFTextureCoordsSourceState::kVTable, [] { return CommandVTable<nGZGraphic4::cFFTextureCoordsSourceState>(); }},
    {"nGZGraphic4::cFFTextureTransformTypeState", nGZGraphic4::cFFTextureTransformTypeState::kVTable, [] { return CommandVTable<nGZGraphic4::cFFTextureTransformTypeState>(); }},
    {"nGZGraphic4::cStencilState", nGZGraphic4::cStencilState::kVTable, [] { return CommandVTable<nGZGraphic4::cStencilState>(); }},
    {"nGZGraphic4::cTextureAddressingState", nGZGraphic4::cTextureAddressingState::kVTable, [] { return CommandVTable<nGZGraphic4::cTextureAddressingState>(); }},
    {"nGZGraphic4::cStencilFunctionState", nGZGraphic4::cStencilFunctionState::kVTable, [] { return CommandVTable<nGZGraphic4::cStencilFunctionState>(); }},
    {"nGZGraphic4::cTextureFilterState", nGZGraphic4::cTextureFilterState::kVTable, [] { return CommandVTable<nGZGraphic4::cTextureFilterState>(); }},
    {"nGZGraphic4::cTextureMipFilterState", nGZGraphic4::cTextureMipFilterState::kVTable, [] { return CommandVTable<nGZGraphic4::cTextureMipFilterState>(); }},
    {"nGZGraphic4::cFFEnabledLights", nGZGraphic4::cFFEnabledLights::kVTable, [] { return CommandVTable<nGZGraphic4::cFFEnabledLights>(); }},
    {"nGZGraphic4::cTextureBlendState", nGZGraphic4::cTextureBlendState::kVTable, [] { return CommandVTable<nGZGraphic4::cTextureBlendState>(); }},
    {"nGZGraphic4::cRenderTargetsState", nGZGraphic4::cRenderTargetsState::kVTable, [] { return CommandVTable<nGZGraphic4::cRenderTargetsState>(); }},
    {"nGZGraphic4::cScissorTestState", nGZGraphic4::cScissorTestState::kVTable, [] { return CommandVTable<nGZGraphic4::cScissorTestState>(); }},
    {"nGZGraphic4::cViewportState", nGZGraphic4::cViewportState::kVTable, [] { return CommandVTable<nGZGraphic4::cViewportState>(); }},
    {"nGZGraphic4::cFogState", nGZGraphic4::cFogState::kVTable, [] { return CommandVTable<nGZGraphic4::cFogState>(); }},
    {"nGZGraphic4::cFFMaterial", nGZGraphic4::cFFMaterial::kVTable, [] { return CommandVTable<nGZGraphic4::cFFMaterial>(); }},
    {"nGZGraphic4::cFFTextureMatrixState", nGZGraphic4::cFFTextureMatrixState::kVTable, [] { return CommandVTable<nGZGraphic4::cFFTextureMatrixState>(); }},
    {"nGZGraphic4::cFFLight", nGZGraphic4::cFFLight::kVTable, [] { return CommandVTable<nGZGraphic4::cFFLight>(); }},
    {"cTargetsCommand", nGZGraphic4::cRenderTargetsState::kVTable, [] { return CommandVTable<nTSSG::cTargetsCommand>(); }},
    {"DynamicScissor", nGZGraphic4::cScissorTestState::kVTable, [] { return CommandVTable<nTSSG::DynamicScissor>(); }},
    {"DynamicViewport", nGZGraphic4::cViewportState::kVTable, [] { return CommandVTable<nTSSG::DynamicViewport>(); }},
    // The lighting script's commands (gz/LightingCommands.h) and the light attributes block's attribute command.
    {"cControlCommand", cControlCommand::kVTable, [] { return CommandVTable<cControlCommand>(); }},
    {"cDiffusionParamCommand", cDiffusionParamCommand::kVTable, [] { return CommandVTable<cDiffusionParamCommand>(); }},
    {"cEnvironmentShadeCommand", cEnvironmentShadeCommand::kVTable, [] { return CommandVTable<cEnvironmentShadeCommand>(); }},
    {"cFlatShadeCommand", cFlatShadeCommand::kVTable, [] { return CommandVTable<cFlatShadeCommand>(); }},
    {"cFogCommand", cFogCommand::kVTable, [] { return CommandVTable<cFogCommand>(); }},
    {"cLightCommand", cLightCommand::kVTable, [] { return CommandVTable<cLightCommand>(); }},
    {"cLightMapCommand", cLightMapCommand::kVTable, [] { return CommandVTable<cLightMapCommand>(); }},
    {"cLightingModifiersCommand", cLightingModifiersCommand::kVTable, [] { return CommandVTable<cLightingModifiersCommand>(); }},
    {"cObjectLightThresholdCommand", cObjectLightThresholdCommand::kVTable, [] { return CommandVTable<cObjectLightThresholdCommand>(); }},
    {"cParticleShadeCommand", cParticleShadeCommand::kVTable, [] { return CommandVTable<cParticleShadeCommand>(); }},
    {"cPortalSaturationCommand", cPortalSaturationCommand::kVTable, [] { return CommandVTable<cPortalSaturationCommand>(); }},
    {"cProjectiveShadowStrengthCommand", cProjectiveShadowStrengthCommand::kVTable, [] { return CommandVTable<cProjectiveShadowStrengthCommand>(); }},
    {"cSkylightShadeCommand", cSkylightShadeCommand::kVTable, [] { return CommandVTable<cSkylightShadeCommand>(); }},
    {"cTransitionTimesCommand", cTransitionTimesCommand::kVTable, [] { return CommandVTable<cTransitionTimesCommand>(); }},
    {"cUIShadeCommand", cUIShadeCommand::kVTable, [] { return CommandVTable<cUIShadeCommand>(); }},
    {"cUnlitRoomColorCommand", cUnlitRoomColorCommand::kVTable, [] { return CommandVTable<cUnlitRoomColorCommand>(); }},
    // The light rig script's commands (sg/cLightRigAndCameraParserState.h, lane 261213z).
    {"nTSSG::cLightRigCommand", nTSSG::cLightRigCommand::kVTable, [] { return CommandVTable<nTSSG::cLightRigCommand>(); }},
    {"nTSSG::cLightRigResNameCommand", nTSSG::cLightRigResNameCommand::kVTable, [] { return CommandVTable<nTSSG::cLightRigResNameCommand>(); }},
    {"nTSSG::cRootTagCommand", nTSSG::cRootTagCommand::kVTable, [] { return CommandVTable<nTSSG::cRootTagCommand>(); }},
    {"nTSSG::cAnimNameCommand", nTSSG::cAnimNameCommand::kVTable, [] { return CommandVTable<nTSSG::cAnimNameCommand>(); }},
    {"nTSSG::cAutoRigCommand", nTSSG::cAutoRigCommand::kVTable, [] { return CommandVTable<nTSSG::cAutoRigCommand>(); }},
    {"nTSSG::cLightAttributeCommand", nTSSG::cLightAttributeCommand::kVTable, [] { return CommandVTable<nTSSG::cLightAttributeCommand>(); }},
    {"nTSSG::cPreloadAnimCommand", 0xdbd180, [] { return CommandVTable<nTSSG::cPreloadAnimCommand>(); }},
    {"nTSSG::cPreloadTextureCommand", 0xdbd1b8, [] { return CommandVTable<nTSSG::cPreloadTextureCommand>(); }},
    {"nRZSceneGraph::cBranchNodesIIDFilter", 0xe7cf54, [] { return CommandVTable<nRZSceneGraph::cBranchNodesIIDFilter>(0u); }},
    {"nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter", 0xe7cf60,
     [] { return CommandVTable<nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter>(0u, 0u); }},
    {"nGZEvent::cNullEvent", nGZEvent::cNullEvent::kVTable, [] { return CommandVTable<nGZEvent::cNullEvent>(); }},
    {"nTSSG::cObjectImposterFilter", nTSSG::cObjectImposterFilter::kVTable, [] { return CommandVTable<nTSSG::cObjectImposterFilter>(); }},
    {"cTSDirectoryCache", cTSDirectoryCache::kVTable, []() -> const void * { return &ts2_cTSDirectoryCache_vftable; }},
    {"cTSObjectFileRef", cTSObjectFileRef::kVTable, []() -> const void * { return &ts2_cTSObjectFileRef_vftable; }},
    {"cTSAnchorFilter", cTSAnchorFilter::kVTable, [] { return CommandVTable<cTSAnchorFilter>(); }},
    {"cTSUserToolTerrainBrush", cTSUserToolTerrainBrush::kVTable,
     []() -> const void * { return &ts2_cTSUserToolTerrainBrush_vftable; }},
    {"cRZSocketError", cRZSocketError::kVTable, [] { return CommandVTable<cRZSocketError>(); }},
    {"cGameTipFilter", cGameTipFilter::kVTable, [] { return CommandVTable<cGameTipFilter>(); }},
    {"cTSUISimCtrl", cTSUISimCtrl::kVTable, []() -> const void * { return &ts2_cTSUISimCtrl_vftable; }},
    {"nTSSG::cPreloadSkinCommand", 0xdbd1f4, [] { return CommandVTable<nTSSG::cPreloadSkinCommand>(); }},
    {"nTSSG::cPreCompositeSkinsForUserCommand", 0xdbd22c, [] { return CommandVTable<nTSSG::cPreCompositeSkinsForUserCommand>(); }},
    {"cLightingStateCommand", cLightingStateCommand::kVTable, [] { return CommandVTable<cLightingStateCommand>(); }},
    {"nTSSG::cTimeOfDayCommand", nTSSG::cTimeOfDayCommand::kVTable, [] { return CommandVTable<nTSSG::cTimeOfDayCommand>(); }},
    {"nTSSG::cLightAttribOverrideCommand", nTSSG::cLightAttribOverrideCommand::kVTable, [] { return CommandVTable<nTSSG::cLightAttribOverrideCommand>(); }},
    {"nTSSG::cLightAttributesCommand", nTSSG::cLightAttributesCommand::kVTable, [] { return CommandVTable<nTSSG::cLightAttributesCommand>(); }},
    {"cGZPersistResourceKeyFilter", cGZPersistResourceKeyFilter::kVTable, [] { return CommandVTable<cGZPersistResourceKeyFilter>(); }},
    {"cGZPersistResourceKeyFilterByType", 0xda5cf0, []() -> const void * { cGZPersistResourceKeyFilterByType f(0); return *reinterpret_cast<const void *const *>(&f); }},
    {"cTSPersistResourceKeyFilterIgnoreDuplicates", 0xda62d4, []() -> const void * { cTSPersistResourceKeyFilterIgnoreDuplicates f; return *reinterpret_cast<const void *const *>(&f); }},
    {"ts::SmallObjectKeyFilter", 0xda5d20, [] { return CommandVTable<ts::SmallObjectKeyFilter>(); }},
    {"ts::LongTermObjectKeyFilter", 0xda5d38, [] { return CommandVTable<ts::LongTermObjectKeyFilter>(); }},
    {"ts::SimKeyFilter", 0xda5d50, [] { return CommandVTable<ts::SimKeyFilter>(); }},
    {"ts::TypeGroupKeyFilter", 0xda5d08, []() -> const void * { ts::TypeGroupKeyFilter f(0, 0); return *reinterpret_cast<const void *const *>(&f); }},
    {"cTSPersistSpeculativeLoaderQueue", cTSPersistSpeculativeLoaderQueue::kVTable, []() -> const void * { cTSPersistSpeculativeLoaderQueue q; return *reinterpret_cast<const void *const *>(&q); }},
    {"cTSPersistSpeculativeLoaderPool", cTSPersistSpeculativeLoaderPool::kVTable, []() -> const void * { cTSPersistSpeculativeLoaderPool p; return *reinterpret_cast<const void *const *>(&p); }},
    {"cTSPersistSpeculativeLoaderLayer", cTSPersistSpeculativeLoaderLayer::kVTable, []() -> const void * { cTSPersistSpeculativeLoaderLayer l; return *reinterpret_cast<const void *const *>(&l); }},
    {"cTSPersistSpeculativeLoaderPhysicalLayer", cTSPersistSpeculativeLoaderPhysicalLayer::kVTable, []() -> const void * { return &ts2_cTSPersistSpeculativeLoaderPhysicalLayer_vftable; }},
    {"cTSPersistSpeculativeLoaderLogicalLayer", cTSPersistSpeculativeLoaderLogicalLayer::kVTable, []() -> const void * { cTSPersistSpeculativeLoaderLogicalLayer l; return *reinterpret_cast<const void *const *>(&l); }},
    {"cTSPersistSpeculativeLoader", cTSPersistSpeculativeLoader::kVTable, []() -> const void * { return &ts2_cTSPersistSpeculativeLoader_vftable; }},
    {"nTSSG::cLotSkirt", nTSSG::cLotSkirt::kVTable, &nTSSG::cLotSkirt::OwnVTable},
    {"nTSSG::cLotSkirt (cILotSkirt)", nTSSG::cLotSkirt::kSkirtVTable, &nTSSG::cLotSkirt::OwnSkirtVTable},
    {"nTSSG::cLotSkirt (cIGZMessageTarget2)", nTSSG::cLotSkirt::kTargetVTable, &nTSSG::cLotSkirt::OwnTargetVTable},
    {"cTSRoutingObjectAggregate", 0xdc8b0cu, [] { return static_cast<const void *>(&ts2_cTSRoutingObjectAggregate_vftable); }},
    {"cTSRoutingObjectAggregate (cIEdithObjectAggregate face)", 0xdc8ba0u,
     [] { return static_cast<const void *>(&ts2_cTSRoutingObjectAggregate_vftable_face); }},
    {"cTSRoutingObjectAggregate (vbtable)", 0xdc8bf0u, [] { return static_cast<const void *>(&ts2_cTSRoutingObjectAggregate_vbtable); }},
    {"cTSSaveGameInfo", 0xeb9e08u, [] { return static_cast<const void *>(&ts2_cTSSaveGameInfo_vftable); }},
    {"cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>>",
     cTSPersistDBSegmentPackedFile::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentPackedFile_vftable); }},
    {"cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>> (+4)",
     cTSPersistDBSegmentPackedFile::kSegmentVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentPackedFile_segment_vftable); }},
    {"cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>> (+440)",
     cTSPersistDBSegmentPackedFile::kRollbackVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentPackedFile_rollback_vftable); }},
    {"cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>> (+448)",
     cTSPersistDBSegmentPackedFile::kTsSegmentVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentPackedFile_tssegment_vftable); }},
    {"cTSPersistDBSegmentT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentPackedFile>> (+452)",
     cTSPersistDBSegmentPackedFile::kNamespaceVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentPackedFile_namespace_vftable); }},
    {"cTSAnimTable", cTSAnimTable::kVTable, &cTSAnimTable::OwnVTable},
    {"cTSAnimTable (persist face)", cTSAnimTable::kFaceVTable, &cTSAnimTable::OwnFaceVTable},
    {"cTSTreeStackElem", cTSTreeStackElem::kVTable, &cTSTreeStackElem::OwnVTable},
    {"cTSInteraction", cTSInteraction::kOriginalVTable, &cTSInteraction::OwnVTable},
    {"cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>",
     cTSPersistDBSegmentDirectoryFilesRollback::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFilesRollback_vftable); }},
    {"cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> (+4)",
     cTSPersistDBSegmentDirectoryFilesRollback::kSegmentVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFilesRollback_segment_vftable); }},
    {"cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles> (+248)",
     cTSPersistDBSegmentDirectoryFilesRollback::kRollbackVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFilesRollback_rollback_vftable); }},
    {"cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>>",
     cTSPersistDBSegmentDirectoryFiles::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFiles_vftable); }},
    {"cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>> (+4)",
     cTSPersistDBSegmentDirectoryFiles::kSegmentVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFiles_segment_vftable); }},
    {"cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>> (+248)",
     cTSPersistDBSegmentDirectoryFiles::kRollbackVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFiles_rollback_vftable); }},
    {"cTSPersistDBSegmentDirectoryFilesT<cTSPersistDBSegmentWithRollbackT<cGZDBSegmentDirectoryFiles>> (+272)",
     cTSPersistDBSegmentDirectoryFiles::kTsSegmentVTable,
     [] { return static_cast<const void *>(&ts2_cTSPersistDBSegmentDirectoryFiles_tssegment_vftable); }},
    {"cTSArchiveReader", cTSArchiveReader::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSArchiveReader_vftable); }},
    {"cTSArchiveWriter", cTSArchiveWriter::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSArchiveWriter_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatContentHandler)", cTSArchiveXMLHandler::kVTableContent,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_content_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatCommentHandler)", cTSArchiveXMLHandler::kVTableComment,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_comment_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatDefaultHandler)", cTSArchiveXMLHandler::kVTableDefault,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_default_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatDtdHandler)", cTSArchiveXMLHandler::kVTableDtd,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_dtd_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatExternalEntityReferenceHandler)", cTSArchiveXMLHandler::kVTableExtEntity,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_extentity_vftable); }},
    {"cTSArchiveXMLHandler (cIGZExpatProcessingInstructionHandler)", cTSArchiveXMLHandler::kVTablePI,
     [] { return static_cast<const void *>(&ts2_cTSArchiveXMLHandler_pi_vftable); }},
    {"cManifestXMLHandler (cIGZExpatContentHandler)", cManifestXMLHandler::kVTableContent,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_content_vftable); }},
    {"cManifestXMLHandler (cIGZExpatCommentHandler)", cManifestXMLHandler::kVTableComment,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_comment_vftable); }},
    {"cManifestXMLHandler (cIGZExpatDefaultHandler)", cManifestXMLHandler::kVTableDefault,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_default_vftable); }},
    {"cManifestXMLHandler (cIGZExpatDtdHandler)", cManifestXMLHandler::kVTableDtd,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_dtd_vftable); }},
    {"cManifestXMLHandler (cIGZExpatExternalEntityReferenceHandler)", cManifestXMLHandler::kVTableExternalEntity,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_extentity_vftable); }},
    {"cManifestXMLHandler (cIGZExpatProcessingInstructionHandler)", cManifestXMLHandler::kVTableProcessingInstruction,
     [] { return static_cast<const void *>(&ts2_cManifestXMLHandler_pi_vftable); }},
    {"cGZBufferResource", cGZBufferResource::kVTable, &cGZBufferResource::OwnVTable},
    {"cGZBufferResource (+28)", cGZBufferResource::kBufferFaceVTable, &cGZBufferResource::OwnBufferFaceVTable},
    {"cGZBufferResourceFactory", cGZBufferResourceFactory::kVTable, &cGZBufferResourceFactory::OwnVTable},
    {"cGZBufferResourceFactory (+16)", cGZBufferResourceFactory::kFactoryFaceVTable,
     &cGZBufferResourceFactory::OwnFactoryFaceVTable},
    {"cGZDBRecordBitmapRes", cGZDBRecordBitmapRes::kVTable, &cGZDBRecordBitmapRes::OwnVTable},
    {"cGZDBRecordBitmapRes (+4)", cGZDBRecordBitmapRes::kRecordVTable, &cGZDBRecordBitmapRes::OwnRecordVTable},
    {"cGZDBRecordBitmapRes (+32)", cGZDBRecordBitmapRes::kOStreamVTable, &cGZDBRecordBitmapRes::OwnOStreamVTable},
    {"cGZDBRecordBitmapRes (+48)", cGZDBRecordBitmapRes::kIStreamVTable, &cGZDBRecordBitmapRes::OwnIStreamVTable},
    {"cRZCursorResource", cRZCursorResource::kVTable, &cRZCursorResource::OwnVTable},
    {"cRZCursorResource (+28)", cRZCursorResource::kCursorFaceVTable, &cRZCursorResource::OwnCursorFaceVTable},
    {"cRZCursorResourceFactory", cRZCursorResourceFactory::kVTable, &cRZCursorResourceFactory::OwnVTable},
    {"cRZCursorResourceFactory (+16)", cRZCursorResourceFactory::kFactoryFaceVTable,
     &cRZCursorResourceFactory::OwnFactoryFaceVTable},
    {"cTSPatternBase", cTSPatternBase::kVTable, &cTSPatternBase::OwnVTable},
    {"cTSTerrainPaintEntry", cTSTerrainPaintEntry::kVTable, &cTSTerrainPaintEntry::OwnVTable},
    {"cTSTerrainPaintEntry (+120)", cTSTerrainPaintEntry::kPaintFaceVTable, &cTSTerrainPaintEntry::OwnPaintFaceVTable},
    {"cRZStringResourceFactory", cRZStringResourceFactory::kVTable, &cRZStringResourceFactory::OwnVTable},
    {"cSLTokenFieldBase", cSLTokenFieldBase::kVTable, &cSLTokenFieldBase::OwnVTable},
    {"cSLTokenField<int8_t>", 0xe60b48, &cSLTokenField<int8_t>::OwnVTable},
    {"cSLTokenField<uint8_t>", 0xe6087c, &cSLTokenField<uint8_t>::OwnVTable},
    {"cSLTokenField<int16_t>", 0xe60ba0, &cSLTokenField<int16_t>::OwnVTable},
    {"cSLTokenField<uint16_t>", 0xe608d4, &cSLTokenField<uint16_t>::OwnVTable},
    {"cSLTokenField<int32_t>", 0xe60984, &cSLTokenField<int32_t>::OwnVTable},
    {"cSLTokenField<uint32_t>", 0xe6092c, &cSLTokenField<uint32_t>::OwnVTable},
    {"cSLTokenField<int64_t>", 0xe609dc, &cSLTokenField<int64_t>::OwnVTable},
    {"cSLTokenField<uint64_t>", 0xe60bf8, &cSLTokenField<uint64_t>::OwnVTable},
    {"cSLTokenField<float>", 0xe60a34, &cSLTokenField<float>::OwnVTable},
    {"cSLTokenField<double>", 0xe60c50, &cSLTokenField<double>::OwnVTable},
    {"cSLTokenField<cGZPersistResourceKey>", 0xe60a8c, &cSLTokenField<cGZPersistResourceKey>::OwnVTable},
    {"cSLTokenField<cRZString>", 0xe60ae4, &cSLTokenField<cRZString>::OwnVTable},
    {"cSLTokenRecord", cSLTokenRecord::kVTable, &cSLTokenRecord::OwnVTable},
    {"cSLTokenResourceFactory", cSLTokenResourceFactory::kVTable, &cSLTokenResourceFactory::OwnVTable},
    {"cSLTokenSerialRecordIO", cSLTokenSerialRecordIO::kVTable, &cSLTokenSerialRecordIO::OwnVTable},
    {"cSLTokenSerialRecordIO_Text", cSLTokenSerialRecordIO_Text::kVTable, &cSLTokenSerialRecordIO_Text::OwnVTable},
    {"cGZMessageQueueManager2", cGZMessageQueueManager2::kVTable,
     [] { return static_cast<const void *>(&ts2_cGZMessageQueueManager2_vftable); }},
    {"cGZMessageQueueManager2 (+4)", cGZMessageQueueManager2::kSystemVTable,
     [] { return static_cast<const void *>(&ts2_cGZMessageQueueManager2_sys_vftable); }},
    {"cGZMessageQueueManager2 (+8)", cGZMessageQueueManager2::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cGZMessageQueueManager2_unk_vftable); }},
    {"cRZNameLookup", cRZNameLookup::kVTable,
     [] { return static_cast<const void *>(&ts2_cRZNameLookup_vftable); }},
    {"cRZMemoryReport", cRZMemoryReport::kVTable,
     [] { return static_cast<const void *>(&ts2_cRZMemoryReport_vftable); }},
    {"nTSSG::cMergedGeometryPiece", nTSSG::cMergedGeometryPiece::kVTable,
     &CommandVTable<nTSSG::cMergedGeometryPiece>},
    {"cGZBufferFontRenderer", cGZBufferFontRenderer::kVTable, &CommandVTable<cGZBufferFontRenderer>},
    {"cTSResourceFactoryString", cTSResourceFactoryString::kVTable, &CommandVTable<cTSResourceFactoryString>},
    {"cTSResourceFactoryStringDescription", cTSResourceFactoryStringDescription::kVTable,
     &CommandVTable<cTSResourceFactoryStringDescription>},
    {"nTSSG::cCustomStatisticsTraversal", nTSSG::cCustomStatisticsTraversal::kVTable,
     &CommandVTable<nTSSG::cCustomStatisticsTraversal>},
    {"cTSStringPool", cTSStringPool::kVTable, &FunctionVTable<cTSStringPool, 0>},
    {"cTSStringPool (cRZUnknown)", cTSStringPool::kUnknownVTable, &FunctionVTable<cTSStringPool, 4>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent", 0xe67938u, &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 0>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent (vbtable)", 0xe67994u,
     &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 4>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent (cIGZUnknown)", 0xe67944u,
     &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 0x30>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent (cIChoreoHandler)", 0xe67954u,
     &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 0x38>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent (cIChoreoHandler vbtable)", 0xe679a4u,
     &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 0x3c>},
    {"nGZSceneDBAnim::cChoreoHandlerEvent (cIChoreoHandlerEvent vbtable)", 0xe679acu,
     &FunctionVTable<nGZSceneDBAnim::cChoreoHandlerEvent, 0x40>},
    {"nTSWorld::cWorldOutsideSupport", 0xe05270u, &FunctionVTable<nTSWorld::cWorldOutsideSupport, 0>},
    {"nTSWorld::cWorldOutsideSupport (cIWorldOutsideSupport)", 0xe0528cu,
     &FunctionVTable<nTSWorld::cWorldOutsideSupport, 8>},
    {"nTSSG::cAnimEventCB", nTSSG::cAnimEventCB::kVTable, &FunctionVTable<nTSSG::cAnimEventCB, 0>},
    {"nGZSceneDBAnim::cSharedChannelCubicKeys", 0xe630ecu,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelCubicKeys, 0>},
    {"nGZSceneDBAnim::cSharedChannelCubicKeys (cISharedChannelCubicKeys)", 0xe63100u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelCubicKeys, 0x9c>},
    {"nGZSceneDBAnim::cSharedChannelCubicKeys (cISharedChannel)", 0xe631e8u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelCubicKeys, 0xa4>},
    {"nGZSceneDBAnim::cSharedChannelUniformFrames", 0xe6339cu,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelUniformFrames, 0>},
    {"nGZSceneDBAnim::cSharedChannelUniformFrames (cISharedChannel)", 0xe633acu,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelUniformFrames, 0x94>},
    {"nGZSceneDBAnim::cSharedChannelUniformFrames (cISharedChannelUniformFrames)", 0xe63424u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelUniformFrames, 0x9c>},
    {"nGZSceneDBAnim::cSharedChannelFunctionHair", 0xe63560u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelFunctionHair, 0>},
    {"nGZSceneDBAnim::cSharedChannelFunctionHair (cISharedChannel)", 0xe63570u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelFunctionHair, 0xec>},
    {"nGZSceneDBAnim::cSharedChannelFunctionHair (cISharedChannelFunction)", 0xe635e8u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelFunctionHair, 0xf4>},
    {"nGZSceneDBAnim::cSharedChannelFunctionHair (cISharedChannelFunctionHair)", 0xe635f0u,
     &FunctionVTable<nGZSceneDBAnim::cSharedChannelFunctionHair, 0x100>},
    {"nTSSG::cSharedChannelFunction", 0xdb5258u, &FunctionVTable<nTSSG::cSharedChannelFunction, 0>},
    {"nTSSG::cSharedChannelFunction (cISharedChannel)", 0xdb5268u,
     &FunctionVTable<nTSSG::cSharedChannelFunction, 0x8c>},
    {"nTSSG::cSharedChannelFunction (cISharedChannelFunction)", 0xdb52e0u,
     &FunctionVTable<nTSSG::cSharedChannelFunction, 0x94>},
    {"nTSSG::cSharedChannelFunction (nTSSG::cISharedChannelFunction)", 0xdb52e8u,
     &FunctionVTable<nTSSG::cSharedChannelFunction, 0xa0>},
    {"cTSNHoodOccupant", cTSNHoodOccupant::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSNHoodOccupant_vftable); }},
    {"cTSNHoodFloraOccupant", cTSNHoodFloraOccupant::kVTable, &FunctionVTable<cTSNHoodFloraOccupant, 0>},
    {"cTSNHoodFloraOccupant (cITSNHoodFloraOccupant)", cTSNHoodFloraOccupant::kFaceVTable,
     &FunctionVTable<cTSNHoodFloraOccupant, 0x28>},
    {"cTSNHoodPropOccupant", cTSNHoodPropOccupant::kVTable, &FunctionVTable<cTSNHoodPropOccupant, 0>},
    {"cTSNHoodPropOccupant (cITSNHoodPropOccupant)", cTSNHoodPropOccupant::kFaceVTable,
     &FunctionVTable<cTSNHoodPropOccupant, 0x28>},
    {"nTSSG::cNHoodAutomata", nTSSG::cNHoodAutomata::kVTable, &FunctionVTable<nTSSG::cNHoodAutomata, 0>},
    {"nTSSG::cNHoodAutomata (cINHoodAutomata)", nTSSG::cNHoodAutomata::kAutomataVTable,
     &FunctionVTable<nTSSG::cNHoodAutomata, 8>},
    {"nTSSG::cNHoodAutomata (cIGZMessageTarget2)", nTSSG::cNHoodAutomata::kMessageVTable,
     &FunctionVTable<nTSSG::cNHoodAutomata, 0xc>},
    {"cTSNHoodRoadOccupant", cTSNHoodRoadOccupant::kVTable, &FunctionVTable<cTSNHoodRoadOccupant, 0>},
    {"cTSNHoodRoadOccupant (cITSNHoodRoadOccupant)", cTSNHoodRoadOccupant::kFaceVTable,
     &FunctionVTable<cTSNHoodRoadOccupant, 0x28>},
    {"cTSNHoodRoadOccupantWithModel", cTSNHoodRoadOccupantWithModel::kVTable,
     &FunctionVTable<cTSNHoodRoadOccupantWithModel, 0>},
    {"cTSNHoodRoadOccupantWithModel (cITSNHoodRoadOccupant)", cTSNHoodRoadOccupantWithModel::kRoadFaceVTable,
     &FunctionVTable<cTSNHoodRoadOccupantWithModel, 0x28>},
    {"cTSNHoodRoadOccupantWithModel (cITSNHoodRoadOccupantWithModel)", cTSNHoodRoadOccupantWithModel::kModelFaceVTable,
     &FunctionVTable<cTSNHoodRoadOccupantWithModel, 0x98>},
    {"cTSBusinessInfo", cTSBusinessInfo::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSBusinessInfo_vftable); }},
    {"cTSBusinessInfo (cIGZSerializable)", cTSBusinessInfo::kSerialVTable,
     [] { return static_cast<const void *>(&ts2_cTSBusinessInfo_serial_vftable); }},
    {"cTSBusinessInfo (cRZUnknown)", cTSBusinessInfo::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cTSBusinessInfo_unknown_vftable); }},
    {"cTSWeatherInfo", cTSWeatherInfo::kVTable,
     [] { return static_cast<const void *>(&ts2_cTSWeatherInfo_vftable); }},
    {"cTSWeatherInfo (cIGZSerializable)", cTSWeatherInfo::kSerialVTable,
     [] { return static_cast<const void *>(&ts2_cTSWeatherInfo_serial_vftable); }},
    {"cTSWeatherInfo (cIGZSelfDescribing)", cTSWeatherInfo::kDescribeVTable,
     [] { return static_cast<const void *>(&ts2_cTSWeatherInfo_describe_vftable); }},
    {"cTSWeatherInfo (cRZUnknown)", cTSWeatherInfo::kUnknownVTable,
     [] { return static_cast<const void *>(&ts2_cTSWeatherInfo_unknown_vftable); }},
    {"nTSSG::cNHoodFloraOccPiece", nTSSG::cNHoodFloraOccPiece::kVTable, &CommandVTable<nTSSG::cNHoodFloraOccPiece>},
    {"nTSSG::cNHoodFloraGeometryNode (+0)", 0xdb9bc4u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt0); }},
    {"nTSSG::cNHoodFloraGeometryNode (+8)", 0xdb9ca8u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt8); }},
    {"nTSSG::cNHoodFloraGeometryNode (+20)", 0xdb9cc8u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt20); }},
    {"nTSSG::cNHoodFloraGeometryNode (+64)", 0xdb9d00u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt64); }},
    {"nTSSG::cNHoodFloraGeometryNode (+332)", 0xdb9d28u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt332); }},
    {"nTSSG::cNHoodFloraGeometryNode (+340)", 0xdb9d48u,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vt340); }},
    {"nTSSG::cNHoodFloraGeometryNode (vbtable)", 0xdb9dacu,
     [] { return static_cast<const void *>(&ts2_cNHoodFloraGeometryNode_vbtable); }},
    {"cGZWinDragAndDropManager (+0 cIGZWinDragAndDropManager)", 0xe5ad74u,
     [] { return static_cast<const void *>(&ts2_cGZWinDragAndDropManager_vt0); }},
    {"cGZWinDragAndDropManager (+4 cIGZWinMessageFilter)", 0xe5adb0u,
     [] { return static_cast<const void *>(&ts2_cGZWinDragAndDropManager_vt4); }},
    {"cGZWinDragAndDropManager (+8 cRZSystemService)", 0xe5adc4u,
     [] { return static_cast<const void *>(&ts2_cGZWinDragAndDropManager_vt8); }},
    {"cGZWinDragAndDropManager (+12 cRZUnknownMT)", 0xe5adfcu,
     [] { return static_cast<const void *>(&ts2_cGZWinDragAndDropManager_vt12); }},
    {"cGZWinDragAndDropManager (+36 cGZWin)", 0xe5ae18u,
     [] { return static_cast<const void *>(&ts2_cGZWinDragAndDropManager_vt36); }},
    {"cTSConfigDevice", cTSConfigDevice::kVTable, &cTSConfigDevice::OwnVTable},
    {"cTSConfigurationChangeManager", cTSConfigurationChangeManager::kVTable, &cTSConfigurationChangeManager::OwnVTable},
    {"cTSWantInstance (+0 cITSWantInstance)", 0xdd405cu,
     [] { return static_cast<const void *>(&ts2_cTSWantInstance_want_vftable); }},
    {"cTSWantInstance (+4 cIGZSerializable)", 0xdd4108u,
     [] { return static_cast<const void *>(&ts2_cTSWantInstance_serializable_vftable); }},
};
constexpr size_t kBaseCount = sizeof(kPairs) / sizeof(kPairs[0]);

struct Span {
    const Entry *entries;
    size_t count;
};

std::vector<Span> &ExtraSpans()
{
    static std::vector<Span> spans;
    return spans;
}

std::vector<Pair> gPairs;
std::unordered_map<uint32_t, uint32_t> gOursToGame;
std::unordered_set<uint64_t> gOursPairs;
std::unordered_set<uint64_t> gGamePairs;
std::unordered_map<uint32_t, void **> gRvaToOurs;
std::once_flag gOnce;

inline uint64_t PairKey(uint32_t gameRva, uint32_t word)
{
    return (static_cast<uint64_t>(gameRva) << 32) | word;
}

const Pair *Resolve(size_t &count)
{
    std::call_once(gOnce, [] {
        size_t total = kBaseCount;
        for (const Span &s : ExtraSpans()) total += s.count;
        gPairs.reserve(total);
        gOursToGame.reserve(total * 2);
        gOursPairs.reserve(total * 2);
        gGamePairs.reserve(total * 2);
        gRvaToOurs.reserve(total * 2);
        auto append = [](const Entry *e, size_t n) {
            for (size_t i = 0; i < n; ++i) {
                const uint32_t ours = uint32_t(reinterpret_cast<uintptr_t>(e[i].ours()));
                const uint32_t game = uint32_t(reinterpret_cast<uintptr_t>(GameAddress(e[i].gameRva)));
                gPairs.push_back({e[i].name, e[i].gameRva, ours, game});
                gOursToGame.emplace(ours, game);
                gOursPairs.insert(PairKey(e[i].gameRva, ours));
                gGamePairs.insert(PairKey(e[i].gameRva, game));
                gRvaToOurs.emplace(e[i].gameRva, reinterpret_cast<void **>(uintptr_t(ours)));
            }
        };
        append(kPairs, kBaseCount);
        for (const Span &s : ExtraSpans()) append(s.entries, s.count);
    });
    count = gPairs.size();
    return gPairs.data();
}

} // namespace

void RegisterPairs(const Entry *entries, size_t count)
{
    ExtraSpans().push_back({entries, count});
}

const Pair *Pairs(size_t &count)
{
    return Resolve(count);
}

uint32_t ToGame(uint32_t ours)
{
    size_t n = 0;
    Resolve(n);
    const auto it = gOursToGame.find(ours);
    return it != gOursToGame.end() ? it->second : ours;
}

bool IsTableOf(uint32_t word, Side side, uint32_t gameRva)
{
    size_t n = 0;
    Resolve(n);
    const uint64_t key = PairKey(gameRva, word);
    return side == Side::Ours ? gOursPairs.count(key) != 0 : gGamePairs.count(key) != 0;
}

bool IsTable(uint32_t word, uint32_t gameRva)
{
    return IsTableOf(word, Side::Original, gameRva) || IsTableOf(word, Side::Ours, gameRva);
}

void **OurTable(uint32_t gameRva)
{
    size_t n = 0;
    Resolve(n);
    const auto it = gRvaToOurs.find(gameRva);
    return it != gRvaToOurs.end() ? it->second : nullptr;
}

MirrorSlots::MirrorSlots(uint32_t gameRva, void *const *image, std::initializer_list<unsigned> slots)
    : mImage(image), mGameRva(gameRva)
{
    for (unsigned slot : slots) Mirror(slot);
}

void MirrorSlots::Mirror(unsigned slot)
{
    if (!mImage) return;
    size_t n = 0;
    const Pair *p = Resolve(n);
    for (size_t i = 0; i < n; ++i) {
        if (p[i].gameRva != mGameRva || mCount == sizeof(mWords) / sizeof(mWords[0])) continue;
        void **word = reinterpret_cast<void **>(uintptr_t(p[i].ours)) + slot;
        DWORD old;
        VirtualProtect(word, sizeof(void *), PAGE_READWRITE, &old);
        mWords[mCount] = word;
        mSaved[mCount++] = *word;
        *word = mImage[slot];
    }
}

MirrorSlots::~MirrorSlots()
{
    while (mCount) {
        --mCount;
        *mWords[mCount] = mSaved[mCount];
    }
}

} // namespace vtpair
