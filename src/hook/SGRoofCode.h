#pragma once

#define SG_CODE(name, symbol)                                                                                             __pragma(comment(linker, "/alternatename:_sgcode_" #name "=" symbol)) extern "C" void sgcode_##name()
#define SG_LIFETIME(name, tail)                                                                                           SG_CODE(name##Ctor, "??0" #name "@nTSSG@@QAE@IABUtRoofCorner@nTSWorld@@0E" tail "@Z");                                 SG_CODE(name##Dtor, "??1" #name "@nTSSG@@UAE@XZ");                                                                  SG_CODE(name##Delete, "??_G" #name "@nTSSG@@UAEPAXI@Z")

SG_CODE(cBaseSGRoofCtor, "??0cBaseSGRoof@nTSSG@@QAE@XZ");
SG_CODE(cBaseSGRoofSnowCtor, "??0cBaseSGRoofSnow@nTSSG@@QAE@XZ");
SG_CODE(cBaseSGRoofDelete, "??_GcBaseSGRoof@nTSSG@@UAEPAXI@Z");
SG_LIFETIME(cGlassGableRoof, "");
SG_LIFETIME(cConicalRoof, "");
SG_LIFETIME(cConicalRoofSnow, "");
SG_LIFETIME(cDiagonalGableRoof, "H");
SG_LIFETIME(cDiagonalGableRoofSnow, "H");
SG_LIFETIME(cDiagonalHalfGableRoof, "H");
SG_LIFETIME(cDiagonalHalfGableRoofSnow, "H");
SG_LIFETIME(cDiagonalHalfHippedRoof, "");
SG_LIFETIME(cDiagonalHalfHippedRoofSnow, "");
SG_LIFETIME(cDiagonalHippedRoof, "H");
SG_LIFETIME(cDiagonalHippedRoofSnow, "H");
SG_LIFETIME(cDiagonalPagodaGableRoof, "");
SG_LIFETIME(cDiagonalPagodaHalfGableRoof, "");
SG_LIFETIME(cDiagonalPagodaHippedRoof, "");
SG_LIFETIME(cDiagonalPagodaHippedRoofSnow, "");
SG_LIFETIME(cDiagonalTallGableRoof, "");
SG_LIFETIME(cDiagonalTallGableRoofSnow, "");
SG_LIFETIME(cDomeRoof, "");
SG_LIFETIME(cDomeRoofSnow, "");
SG_LIFETIME(cGableRoof, "H");
SG_LIFETIME(cGableRoofSnow, "H");
SG_LIFETIME(cHalfGableRoof, "H");
SG_LIFETIME(cHalfGableRoofSnow, "H");
SG_LIFETIME(cHalfHippedRoof, "");
SG_LIFETIME(cHalfHippedRoofSnow, "");
SG_LIFETIME(cHippedRoof, "H");
SG_LIFETIME(cHippedRoofSnow, "H");
SG_LIFETIME(cMansardRoof, "");
SG_LIFETIME(cMansardRoofSnow, "");
SG_LIFETIME(cOctogonalRoof, "H");
SG_LIFETIME(cOctogonalRoofSnow, "H");
SG_LIFETIME(cPagodaGableRoof, "");
SG_LIFETIME(cPagodaGableRoofSnow, "");
SG_LIFETIME(cPagodaHalfGableRoof, "");
SG_LIFETIME(cPagodaHalfGableRoofSnow, "");
SG_LIFETIME(cPagodaHippedRoof, "");
SG_LIFETIME(cPagodaHippedRoofSnow, "");
SG_LIFETIME(cTallGableRoof, "");
SG_LIFETIME(cTallGableRoofSnow, "");

SG_CODE(cBaseSGRoofCreateParts, "?CreateParts@cBaseSGRoof@nTSSG@@UAEIXZ");
SG_CODE(cBaseSGRoofAddBuilders, "?AddBuilders@cBaseSGRoof@nTSSG@@UAEXXZ");
SG_CODE(cBaseSGRoofClearParts, "?ClearParts@cBaseSGRoof@nTSSG@@UAEXXZ");
SG_CODE(cBaseSGRoofAddGridPositions, "?AddGridPositions@cBaseSGRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@MMM@Z");
SG_CODE(cBaseSGRoofAddDiagonalGridPositions, "?AddDiagonalGridPositions@cBaseSGRoof@nTSSG@@UAEXPBVcBaseRoofType@nTSWorld@@PAVcIIndexedMeshBuilder@nGZSceneGraph@@MMM@Z");
SG_CODE(cBaseSGRoofAddGridTexCoords, "?AddGridTexCoords@cBaseSGRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@@Z");
SG_CODE(cBaseSGRoofAddEdgeFaces, "?AddEdgeFaces@cBaseSGRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@III@Z");
SG_CODE(cBaseSGRoofAddDiagonalEdgeFaces, "?AddDiagonalEdgeFaces@cBaseSGRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@IIIPBM@Z");
SG_CODE(cBaseSGRoofDetachShape, "?DetachShape@cBaseSGRoof@nTSSG@@UAEXXZ");
SG_CODE(cGableRoofAddTopFaces, "?AddTopFaces@cGableRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@II@Z");
SG_CODE(cGableRoofBuildMesh, "?BuildMesh@cGableRoof@nTSSG@@UAEXPAVcIIndexedMeshBuilder@nGZSceneGraph@@@Z");
SG_CODE(cGableRoofRebuild, "?Rebuild@cGableRoof@nTSSG@@UAEXXZ");

#undef SG_LIFETIME
#undef SG_CODE
